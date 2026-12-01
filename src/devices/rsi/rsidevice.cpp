#include "devices/rsi/rsidevice.h"
#include "../common/socketconfigutils.h"
#include "devices/recordclock.h"

#include <QAbstractEventDispatcher>
#include <QDebug>
#include <QNetworkDatagram>
#include <QTimer>
#include <QUdpSocket>
#include <QVarLengthArray>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

namespace {

// Reserved at connect: a full calibration run stores about 133,000 requests of about 430 bytes.
constexpr qsizetype CaptureRecords = 262144; // About 17 min of continuous RSI.
constexpr qsizetype CaptureXmlBytes = 128 * 1024 * 1024;
constexpr qint64 CaptureSilenceNs = 1'000'000'000; // A capture ends after this long without a request.
constexpr int CaptureCheckMs = 250;

bool validInitialProfile(const ProbeSearchProfile& profile)
{
  if (!(std::abs(profile.inward.norm() - 1.0) < 1e-9)) return false;
  const auto initial = profile.fromRest(0.0);
  const auto& timing = profile.timing;
  return initial && timing.origin == 0.0 && timing.cruise > 0.0
      && timing.length == initial->length && timing.peak == initial->peak
      && timing.ramp == initial->ramp && timing.cruise == initial->cruise && timing.cycles == initial->cycles;
}

bool isDigits(const QString& text)
{
  if (text.isEmpty()) return false;
  for (const QChar character : text)
    if (character < QLatin1Char('0') || character > QLatin1Char('9')) return false;
  return true;
}

// Attributes A1-A6 of <AIPos>, deg; empty when one is missing or not a finite number.
std::optional<V6d> decodeAxes(const QXmlStreamAttributes& attributes)
{
  V6d joints;
  for (int axis = 0; axis < 6; ++axis) {
    bool ok = false;
    joints[axis] = attributes.value(QStringLiteral("A%1").arg(axis + 1)).toDouble(&ok);
    if (!ok || !std::isfinite(joints[axis])) return std::nullopt;
  }
  return joints;
}

// Requires exactly one IPOC, Start (0/1) and Result (LONG) in a well-formed <Rob> document.
// An optional single TouchIndex is a decimal index or, from an unconnected input, "not linked:<n>" (0).
// Touch is on only for "1", so contexts without the probe input stay valid; AIPos gives the angles.
std::optional<RsiDevice::Request> decodeRequest(const QByteArray& datagram)
{
  QXmlStreamReader xml(datagram);
  if (!xml.readNextStartElement() || xml.name() != QLatin1String("Rob")) return std::nullopt;
  RsiDevice::Request request;
  bool hasIpoc = false;
  bool hasStart = false;
  bool hasResult = false;
  bool hasTouchIndex = false;
  while (xml.readNextStartElement()) {
    if (xml.name() == QLatin1String("IPOC")) {
      const QString text = xml.readElementText().trimmed();
      bool ok = false;
      request.ipoc = text.toULongLong(&ok);
      if (hasIpoc || !isDigits(text) || !ok) return std::nullopt;
      hasIpoc = true;
    } else if (xml.name() == QLatin1String("Start")) {
      const QString text = xml.readElementText().trimmed();
      if (hasStart || (text != QLatin1String("0") && text != QLatin1String("1"))) return std::nullopt;
      request.start = text == QLatin1String("1");
      hasStart = true;
    } else if (xml.name() == QLatin1String("Result")) {
      bool ok = false;
      request.result = xml.readElementText().trimmed().toLongLong(&ok);
      if (hasResult || !ok) return std::nullopt;
      hasResult = true;
    } else if (xml.name() == QLatin1String("TouchIndex")) {
      const QString text = xml.readElementText().trimmed();
      bool ok = text.startsWith(QLatin1String("not linked:"));
      if (!ok && isDigits(text)) request.touchIndex = text.toLongLong(&ok);
      if (hasTouchIndex || !ok) return std::nullopt;
      hasTouchIndex = true;
    } else if (xml.name() == QLatin1String("Touch")) {
      request.touch = xml.readElementText().trimmed() == QLatin1String("1");
    } else if (xml.name() == QLatin1String("Delay")) {
      request.delayed = xml.attributes().value(QStringLiteral("D")) != QLatin1String("0");
      xml.skipCurrentElement();
    } else if (xml.name() == QLatin1String("AIPos")) {
      request.joints = decodeAxes(xml.attributes());
      xml.skipCurrentElement();
    } else {
      xml.skipCurrentElement();
    }
  }
  // Reading only through </Rob> misses truncated documents and trailing garbage.
  while (!xml.atEnd()) xml.readNext();
  if (xml.hasError() || !hasIpoc || !hasStart || !hasResult) return std::nullopt;
  return request;
}

// Fixed notation: no exponent text such as 1e-05 reaches the controller.
QByteArray encodeReply(const RsiDevice::Reply& reply)
{
  static const char* const axes[6] = {"X", "Y", "Z", "A", "B", "C"};
  QByteArray datagram;
  QXmlStreamWriter xml(&datagram);
  xml.writeStartElement(QStringLiteral("Sen"));
  xml.writeAttribute(QStringLiteral("Type"), QStringLiteral("ImFree"));
  xml.writeEmptyElement(QStringLiteral("RKorr"));
  for (int axis = 0; axis < 6; ++axis)
    xml.writeAttribute(QLatin1String(axes[axis]), QString::number(reply.correction[axis], 'f', 6));
  xml.writeTextElement(QStringLiteral("Stop"), reply.stop ? QStringLiteral("1") : QStringLiteral("0"));
  xml.writeTextElement(QStringLiteral("Result"), QString::number(reply.result));
  xml.writeTextElement(QStringLiteral("IPOC"), QString::number(reply.ipoc));
  xml.writeEndElement();
  return datagram;
}

} // namespace

RsiDevice::RsiDevice(const QString& name, QObject* parent) : AbstractDevice(name, parent) {}

void RsiDevice::startDevice()
{
  Q_ASSERT(!m_sock);
  m_captureTimer = new QTimer(this);
  m_captureTimer->setInterval(CaptureCheckMs);
  QObject::connect(m_captureTimer, &QTimer::timeout, this, &RsiDevice::onCaptureTimer);
  m_sock = new QUdpSocket(this);
  attachSocket(m_sock);
  QObject::connect(m_sock, &QUdpSocket::readyRead, this, &RsiDevice::onReadyRead);
  // Sleep/wake times of this thread's event loop show why a request was read late.
  // Unique: a restarted device must not record twice per event.
  if (auto* dispatcher = QAbstractEventDispatcher::instance()) {
    QObject::connect(dispatcher, &QAbstractEventDispatcher::aboutToBlock,
                     this, &RsiDevice::onDispatcherAboutToBlock, Qt::UniqueConnection);
    QObject::connect(dispatcher, &QAbstractEventDispatcher::awake,
                     this, &RsiDevice::onDispatcherAwake, Qt::UniqueConnection);
  }
  publishState();
}

void RsiDevice::stopDevice()
{
  if (!m_sock) return;
  disconnectDevice();
  delete std::exchange(m_captureTimer, nullptr);
  delete std::exchange(m_sock, nullptr);
}

// Reached only through AbstractDevice::invoke, which refuses calls while the device is stopped.
void RsiDevice::connectDevice(const QVariantMap& config)
{
  if (!config.isEmpty()) {
    auto parsed = parseSocketEndpoints(config);
    if (!parsed) {
      qInfo().noquote() << "[ERROR]" << objectName() + ":" << "Invalid socket configuration";
      return;
    }
    parsed->peerPort.reset(); // Learned from the controller (m_pp), never configured.
    m_endpoints = parsed;
  }
  if (!m_endpoints) {
    qInfo().noquote() << "[ERROR]" << objectName() + ":" << "Socket configuration is incomplete";
    return;
  }
  const SocketEndpoints& endpoints = *m_endpoints;
  if (m_sock->state() != QAbstractSocket::UnconnectedState) disconnectDevice();
  emit stateReady({{"connectionConfig", connectionConfigMap(endpoints)}});
  // Allocate before peer traffic can start; emitCapture keeps the capacity.
  m_capture.records.reserve(CaptureRecords);
  m_capture.requestXml.reserve(CaptureXmlBytes);
  if (!m_sock->bind(endpoints.localAddress, endpoints.localPort)) {
    qInfo().noquote() << "[ERROR]" << objectName() + ":" << QString("Bind failed: %1").arg(m_sock->errorString());
    return;
  }
  qInfo().noquote() << "[OK]" << objectName() + ":"
      << QString("Socket connected: %1:%2").arg(endpoints.localAddress.toString()).arg(endpoints.localPort);
}

// Callers run while the device is started (stopDevice, connectDevice, invoke), so m_sock exists.
void RsiDevice::disconnectDevice()
{
  if (m_scanAccess == ScanAccess::Running || m_scanAccess == ScanAccess::Paused) revoke();
  m_sock->close();
  // The controller peer port is learned again from the next connection.
  m_pp = 0;
  resetRun();
  emitCapture();
  qInfo().noquote() << "[OK]" << objectName() + ":" << "Socket disconnected";
}

void RsiDevice::setCorrections(const QVector<QVector<V6d>>& streams, const QString& diagnosticId,
                               const QVector<ProbeSearchProfile>& profiles)
{
  // Capture buffered requests under the outgoing job ID.
  while (m_sock && m_sock->hasPendingDatagrams()) {
    const QNetworkDatagram datagram = m_sock->receiveDatagram();
    if (acceptsSender(datagram)) storeRequest(datagram.data(), recordClockNs());
  }
  emitCapture();
  emit tableRetired(m_capture.diagnosticId, recordClockNs());
  const bool numberedProbe = diagnosticId.startsWith(QStringLiteral("scan_")) || diagnosticId.startsWith(QStringLiteral("calibration_"));
  const bool streamZero = streams.size() == 1 && !streams.constFirst().isEmpty();
  const bool valid = numberedProbe
      ? streams.isEmpty() && !profiles.isEmpty() && std::all_of(profiles.cbegin(), profiles.cend(), validInitialProfile)
      : profiles.isEmpty() && (diagnosticId.isEmpty() ? streams.isEmpty() : streamZero);
  m_scanAccess = numberedProbe ? ScanAccess::Prepared : ScanAccess::OtherJob;
  m_scanSearch = 0;
  m_scanStartHigh = false;
  m_streams = valid ? streams : QVector<QVector<V6d>>{};
  m_profiles = valid ? profiles : QVector<ProbeSearchProfile>{};
  m_attempt = QUuid{};
  m_cursor = {};
  m_previousReplyIpoc.reset();
  m_highestSearchIpoc.reset();
  m_capture.diagnosticId = valid ? diagnosticId : QString{};
  m_activeStream = 0;
  m_index = 0;
  m_reportedTouch = 0;
  m_state = RunState::Idle;
  m_pp = 0;
  if (valid) {
    qInfo().noquote() << "[INFO]" << objectName() + ": RSI corrections installed:" << diagnosticId;
  } else {
    m_scanAccess = ScanAccess::Revoked;
    qInfo().noquote() << "[ERROR]" << objectName() + ": Invalid RSI correction payload for job" << diagnosticId;
  }
  publishState();
}

void RsiDevice::revoke()
{
  m_scanAccess = ScanAccess::Revoked;
  m_cursor = {};
  m_previousReplyIpoc.reset();
}

void RsiDevice::permitScan(const QString& diagnosticId, const QUuid& attempt, bool paused)
{
  if (m_scanAccess == ScanAccess::OtherJob || m_scanAccess == ScanAccess::Revoked) return;
  if (diagnosticId != m_capture.diagnosticId || attempt.isNull() || (!m_attempt.isNull() && attempt != m_attempt)
      || !m_sock || m_sock->state() != QAbstractSocket::BoundState) {
    revoke();
    return;
  }
  const auto access = paused ? ScanAccess::Paused : ScanAccess::Running;
  if (access == m_scanAccess) return;
  if (m_scanAccess == ScanAccess::Paused && m_state == RunState::Streaming && m_scanStartHigh)
    m_cursor.restart = true;
  m_previousReplyIpoc.reset(); // Buffered packets cannot establish which side of STOP they came from.
  m_scanAccess = access;
  m_attempt = attempt;
}

bool RsiDevice::acceptsSender(const QNetworkDatagram& datagram) const
{
  return m_endpoints && datagram.senderAddress() == m_endpoints->peerAddress && datagram.senderPort() > 0
      && (m_pp == 0 || datagram.senderPort() == m_pp);
}

void RsiDevice::onReadyRead()
{
  // Replies to older queued packets would arrive late and be rejected, losing
  // their corrections; answer only the newest so the path is delayed, not cut.
  // No console output, file work or allocation on this path: it can delay the reply past the
  // controller cycle. Malformed and unanswered requests remain in the capture.
  const qint64 entryNs = recordClockNs();
  std::optional<Request> newest;
  quint16 replyPort = 0;
  qsizetype newestRecord = -1; // Capture record of newest.
  QVarLengthArray<ProbeTouchDetection, 2> detections;
  const char* failure = nullptr;
  qsizetype failedTouch = 0;
  bool newestIsLast = false;
  bool stale = false; // Describes the selected decodable request, even if malformed XML follows it.
  while (m_sock && m_sock->hasPendingDatagrams()) {
    const QNetworkDatagram datagram = m_sock->receiveDatagram();
    if (!acceptsSender(datagram)) continue;
    const qsizetype record = storeRequest(datagram.data(), recordClockNs());
    const auto preceding = std::exchange(m_previousReplyIpoc, std::nullopt);
    const auto request = decodeRequest(datagram.data());
    newestIsLast = request.has_value();
    if (!request) continue;
    replyPort = datagram.senderPort();
    if (m_scanAccess == ScanAccess::OtherJob || m_scanAccess == ScanAccess::Running) m_pp = replyPort;
    newest = request;
    newestRecord = record;
    if (m_scanAccess != ScanAccess::OtherJob) {
      if (m_scanAccess == ScanAccess::Prepared) continue;
      stale = m_highestSearchIpoc && request->ipoc <= *m_highestSearchIpoc;
      if (!stale) m_highestSearchIpoc = request->ipoc;
      if (m_scanAccess == ScanAccess::Revoked) continue;
      if (stale) {
        failedTouch = request->touchIndex;
        failure = "duplicate or older IPOC";
      } else {
        if (m_scanAccess == ScanAccess::Paused) {
          if (!request->start) m_scanStartHigh = false;
          // A queued contact in the interrupted SEARCH still belongs to this attempt.
          if (!m_scanStartHigh || request->touchIndex != m_scanSearch) continue;
        }
        if (request->start) {
          const bool newSearch = !m_scanStartHigh || request->touchIndex != m_scanSearch;
          if ((newSearch && (request->touchIndex != m_scanSearch + 1 || m_reportedTouch != m_scanSearch))
              || request->touchIndex < 1 || request->touchIndex > m_profiles.size() || (request->touch && !request->joints)) {
            failedTouch = request->touchIndex;
            failure = request->touch && !request->joints ? "missing or invalid AIPos" : "unexpected Search number or Start edge";
            revoke();
            continue;
          }
          m_scanSearch = request->touchIndex;
        }
        m_scanStartHigh = request->start;
      }
    } else if (!request->start) m_reportedTouch = 0; // KRL sends Start = 0 before every search.
    const bool eligible = !stale || (m_scanStartHigh && request->touchIndex == m_scanSearch);
    if (eligible && (m_scanAccess != ScanAccess::OtherJob || detections.empty()) && reportsTouch(*request)) {
      const bool same = request->touchIndex == m_activeStream && m_state != RunState::Idle;
      const bool consecutive = same && preceding && request->ipoc > *preceding && request->ipoc - *preceding == 4;
      const auto phase = consecutive && !stale && !request->delayed ? m_cursor.last.phase : SearchPhase::Unknown;
      detections.append({static_cast<int>(request->touchIndex), *request->joints, request->ipoc,
                         phase, same ? m_cursor.last.distance : 0.0});
      if (m_scanAccess != ScanAccess::OtherJob) {
        m_reportedTouch = request->touchIndex;
        if (record >= 0) m_capture.records[record].detectionPhase = phase;
        if (phase != SearchPhase::Cruise) {
          revoke();
          continue;
        }
      }
    }
    if (stale) revoke();
  }
  if (!newest) return;
  const qsizetype index = newest->touchIndex == m_activeStream && m_state != RunState::Idle ? m_index : 0;
  const auto access = m_scanAccess;
  const double previousProgress = newest->touchIndex == m_activeStream ? m_cursor.last.distance : 0.0;
  Reply reply;
  if (stale) reply.stop = newest->start; // Zero correction. A stale Start-low cannot report fresh idle.
  else reply = advance(*newest);
  reply.ipoc = newest->ipoc;
  const QByteArray encoded = encodeReply(reply);
  const qint64 sentNs = recordClockNs();
  // A reply follows an accepted request, so the endpoints exist.
  const qint64 written = m_sock->writeDatagram(encoded, m_endpoints->peerAddress, replyPort);
  const qint64 writeNs = recordClockNs() - sentNs;
  const bool writtenOk = written == encoded.size();
  const bool numbered = access == ScanAccess::Running || access == ScanAccess::Paused;
  if (numbered && (!writtenOk || m_scanAccess == ScanAccess::Revoked
                   || (reply.stop && m_reportedTouch != m_scanSearch))) {
    failedTouch = newest->touchIndex;
    failure = !writtenOk ? "incomplete UDP write" : m_scanAccess == ScanAccess::Revoked
        ? "invalid remaining profile or correction bound" : "end reached without a detection";
    revoke();
  } else if (numbered && newest->start && newest->touchIndex == m_activeStream) {
    if (reply.cursor) {
      m_cursor = *reply.cursor;
      ++m_index;
      if (m_cursor.settle == 0) setState(RunState::Finished);
    } else {
      m_cursor.last.increment.setZero();
      m_cursor.last.phase = access == ScanAccess::Paused ? SearchPhase::Held : SearchPhase::Settling;
    }
    if (newestIsLast) m_previousReplyIpoc = newest->ipoc;
  }
  if (newestRecord >= 0) {
    RsiCaptureRecord& stored = m_capture.records[newestRecord]; // Unshared: no detach.
    stored.entryNs = entryNs;
    stored.sleepNs = m_sleepNs;
    stored.wakeNs = m_wakeNs;
    stored.previousDoneNs = m_handlerDoneNs;
    stored.replyNs = sentNs;
    stored.writeNs = writeNs;
    stored.written = written;
    stored.streamIndex = index;
    stored.correction = reply.correction;
    stored.stop = reply.stop;
    stored.result = reply.result;
    stored.writeOk = writtenOk;
    if (numbered && newest->start && newest->touchIndex == m_activeStream) {
      stored.replyPhase = writtenOk && m_scanAccess != ScanAccess::Revoked ? m_cursor.last.phase : SearchPhase::Unknown;
      stored.progress = m_scanAccess == ScanAccess::Revoked ? previousProgress : m_cursor.last.distance;
      stored.restart = reply.restart && writtenOk;
    }
  }
  m_handlerDoneNs = recordClockNs();
  // After the reply: the queued signal must not delay it.
  for (const auto& detection : std::as_const(detections)) {
    if (m_scanAccess == ScanAccess::OtherJob) m_reportedTouch = detection.touch;
    emit touchDetected(m_capture.diagnosticId, m_attempt, detection);
  }
  if (failure) emit scanSearchFailed(m_capture.diagnosticId, m_attempt,
                                     tr("Probe SEARCH %1 failed: %2.").arg(failedTouch).arg(QString::fromLatin1(failure)));
}

bool RsiDevice::reportsTouch(const Request& request) const
{
  return request.start && request.touch && request.joints && request.touchIndex > 0
      && request.touchIndex != m_reportedTouch;
}

void RsiDevice::onDispatcherAboutToBlock()
{
  m_sleepNs = recordClockNs();
}

void RsiDevice::onDispatcherAwake()
{
  m_wakeNs = recordClockNs();
}

qsizetype RsiDevice::storeRequest(const QByteArray& xml, qint64 receivedNs)
{
  if (m_capture.diagnosticId.isEmpty() || m_scanAccess == ScanAccess::Prepared) return -1;
  QVector<RsiCaptureRecord>& records = m_capture.records;
  if (records.size() == CaptureRecords || xml.size() > CaptureXmlBytes - m_capture.requestXml.size()) {
    ++m_capture.dropped;
    return -1;
  }
  if (records.isEmpty()) m_captureTimer->start(); // Once per capture, never per request.
  RsiCaptureRecord record;
  record.receivedNs = receivedNs;
  record.xmlBegin = m_capture.requestXml.size();
  record.xmlSize = xml.size();
  m_capture.requestXml.append(xml);
  records.append(record);
  return records.size() - 1;
}

void RsiDevice::emitCapture(const QUuid& executionId)
{
  if (!m_captureTimer || (executionId.isNull() && m_capture.records.isEmpty())) return;
  m_captureTimer->stop();
  // Deep copies: the reserved members stay unshared, so clearing them keeps their capacity.
  const RsiCapture capture{m_capture.diagnosticId,
                           QVector<RsiCaptureRecord>(m_capture.records.cbegin(), m_capture.records.cend()),
                           QByteArray(m_capture.requestXml.constData(), m_capture.requestXml.size()),
                           m_capture.dropped, m_capture.completed, executionId};
  m_capture.records.resize(0);
  m_capture.requestXml.truncate(0);
  m_capture.dropped = 0;
  m_capture.completed = false;
  emit captureReady(capture);
}

void RsiDevice::flushCapture(const QString& jobId, const QUuid& executionId)
{
  if (jobId == m_capture.diagnosticId && !executionId.isNull() && (m_attempt.isNull() || m_attempt == executionId))
    emitCapture(executionId);
}

void RsiDevice::onCaptureTimer()
{
  if (!m_capture.records.isEmpty() && recordClockNs() - m_capture.records.constLast().receivedNs >= CaptureSilenceNs)
    emitCapture();
}

RsiDevice::Reply RsiDevice::advance(const Request& request)
{
  if (m_scanAccess == ScanAccess::Paused) {
    if (!request.start) resetRun();
    return {};
  }
  if (m_scanAccess == ScanAccess::Prepared || m_scanAccess == ScanAccess::Revoked) {
    if (m_scanAccess == ScanAccess::Revoked) {
      if (request.start) setState(RunState::Stopping);
      else resetRun();
    }
    Reply reply;
    reply.stop = request.start;
    return reply;
  }
  if (!request.start) {
    resetRun();
    return {};
  }
  // Consecutive searches may send no Start = 0 packet between them; another touch's
  // request must not continue this run's stream.
  if (m_state != RunState::Idle && request.touchIndex != m_activeStream) resetRun();
  if (m_state == RunState::Idle) {
    m_activeStream = request.touchIndex;
    setState(activeStreamSize() == 0 ? RunState::Stopping : RunState::Streaming);
  }
  if (m_state == RunState::Streaming) {
    if (m_scanAccess == ScanAccess::Running) return searchReply();
    Reply reply;
    // const access: no detach of the implicitly shared table inside the reply path.
    reply.correction = m_streams.at(m_activeStream).at(m_index++);
    if (m_index == activeStreamSize()) setState(RunState::Finished);
    return reply;
  }
  // Stop only after the controller echoes Result = 1, so KRL sees completion.
  if (m_state == RunState::Finished && request.result == 1) {
    setState(RunState::Stopping);
    m_capture.completed = true;
  }
  Reply reply;
  reply.stop = m_state == RunState::Stopping;
  // Stopping is reached only from Finished or from Start without a stream.
  reply.result = activeStreamSize() == 0 ? 0 : 1;
  return reply;
}

RsiDevice::Reply RsiDevice::searchReply()
{
  const auto& profile = m_profiles.at(m_activeStream - 1);
  auto cursor = m_cursor;
  if (m_index == 0) cursor.suffix = profile.timing;
  auto& previous = cursor.last;
  const bool contact = m_reportedTouch == m_activeStream;
  bool moving = !contact && cursor.cycle < cursor.suffix.cycles && cursor.settle == RsiSettleCycles;
  Reply reply;
  if (cursor.restart) {
    previous.increment.setZero(); // Passive STOP overrides the programmed braking ramp.
    moving = moving && previous.offset != profile.offset(profile.distance);
    if (moving) {
      const auto suffix = profile.fromRest(previous.distance);
      if (!suffix) {
        revoke();
        reply.stop = true;
        return reply;
      }
      cursor.suffix = *suffix;
      cursor.cycle = 0;
      reply.restart = true;
    }
    cursor.restart = false;
  }
  SearchSample next = previous;
  if (moving) {
    next = profile.sample(cursor.suffix, ++cursor.cycle, previous);
  } else {
    next.increment.setZero();
    next.phase = SearchPhase::Settling;
    --cursor.settle;
  }
  // Immediate contact STOP takes precedence over programmed deceleration.
  if (!contact && !profile.bounded(previous, next)) {
    revoke();
    reply.stop = true;
    return reply;
  }
  cursor.last = next;
  reply.cursor = cursor;
  reply.correction = next.increment;
  return reply;
}

qsizetype RsiDevice::activeStreamSize() const
{
  if (m_activeStream == 0) return m_streams.isEmpty() ? 0 : m_streams.constFirst().size();
  if (m_activeStream < 1 || m_activeStream > m_profiles.size()) return 0;
  return m_profiles.at(m_activeStream - 1).timing.cycles + RsiSettleCycles;
}

// Runs on every Start = 0 packet; publishes only an actual change.
void RsiDevice::resetRun()
{
  m_index = 0;
  m_cursor = {};
  m_previousReplyIpoc.reset();
  setState(RunState::Idle);
}

void RsiDevice::setState(RunState state)
{
  if (m_state == state) return;
  m_state = state;
  publishState();
}

void RsiDevice::publishState()
{
  static const char* const names[4] = {"idle", "streaming", "finished", "stopping"};
  const char* name = names[static_cast<int>(m_state)];
  emit stateReady({{"rsiState", QString::fromLatin1(name)},
                   {"rsiCorrections", activeStreamSize()}, {"rsiDiagnosticId", m_capture.diagnosticId}});
}
