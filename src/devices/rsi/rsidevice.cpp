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
constexpr qint64 SpindleCommandNs = 3'000'000'000LL; // WRITE_IO and its subsequent SNAPSHOT.
constexpr qint64 EchoTimeoutNs = 1'000'000'000;
constexpr qint64 RequestSilenceNs = 20'000'000;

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
// Only the standalone Probe Check uses the legacy unconnected Ethernet inputs.
std::optional<RsiDevice::Request> decodeRequest(const QByteArray& datagram, SessionKind kind)
{
  QXmlStreamReader xml(datagram);
  if (!xml.readNextStartElement() || xml.name() != QLatin1String("Rob")) return std::nullopt;
  RsiDevice::Request request;
  bool hasIpoc = false;
  bool hasStart = false;
  bool hasResult = false;
  const bool legacy = kind == SessionKind::TestLin;
  bool hasTouchIndex = false;
  bool hasTouch = false;
  bool hasOperation = false;
  bool hasDelay = false;
  bool valid = true;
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
      bool ok = legacy && text == QLatin1String("not linked:3");
      if (!legacy && isDigits(text)) request.touchIndex = text.toLongLong(&ok);
      valid = valid && !hasTouchIndex && ok;
      hasTouchIndex = true;
    } else if (xml.name() == QLatin1String("Touch")) {
      const QString text = xml.readElementText().trimmed();
      request.touch = text == QLatin1String("1");
      valid = valid && !hasTouch && (legacy ? text == QLatin1String("not linked:4") : request.touch || text == QLatin1String("0"));
      hasTouch = true;
    } else if (xml.name() == QLatin1String("Operation")) {
      const QString text = xml.readElementText().trimmed();
      bool ok = false;
      const int operation = text.toInt(&ok);
      valid = valid && !hasOperation && (legacy ? text == QLatin1String("not linked:5")
                                                : ok && operation == static_cast<int>(kind));
      hasOperation = true;
    } else if (xml.name() == QLatin1String("Delay")) {
      if (kind == SessionKind::Chamfer && hasDelay) valid = false;
      hasDelay = true;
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
  const bool indexMatches = kind == SessionKind::Chamfer ? request.touchIndex == 0 : request.touchIndex > 0;
  request.validSignals = valid && (kind != SessionKind::Chamfer || hasDelay) && (legacy || (hasOperation && hasTouch && hasTouchIndex && indexMatches));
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

void RsiDevice::setCorrections(const QVector<QVector<V6d>>& streams, const ProbeAttempt& job,
                               const QVector<ProbeSearchProfile>& profiles)
{
  // Capture buffered requests under the outgoing job ID.
  while (m_sock && m_sock->hasPendingDatagrams()) {
    const QNetworkDatagram datagram = m_sock->receiveDatagram();
    if (acceptsSender(datagram)) storeRequest(datagram.data(), recordClockNs());
  }
  emitCapture();
  emit tableRetired(m_attempt.jobId, recordClockNs());
  const auto& diagnosticId = job.jobId;
  const bool streamZero = streams.size() == 1 && !streams.constFirst().isEmpty();
  const bool valid = job.numbered() && !diagnosticId.isEmpty()
      ? streams.isEmpty() && !profiles.isEmpty() && std::all_of(profiles.cbegin(), profiles.cend(), validInitialProfile)
      : profiles.isEmpty() && (diagnosticId.isEmpty() ? streams.isEmpty() : streamZero);
  m_scanAccess = job.kind == SessionKind::TestLin ? ScanAccess::LegacyTest : ScanAccess::Prepared;
  m_chamferPhase = MachiningRunPhase::Approach;
  m_lastRequestNs = -1;
  m_phaseDeadlineNs = -1;
  m_clearResultIpoc.reset();
  m_scanSearch = 0;
  m_scanStartHigh = false;
  m_streams = valid ? streams : QVector<QVector<V6d>>{};
  m_profiles = valid ? profiles : QVector<ProbeSearchProfile>{};
  m_attempt = {job.kind, valid ? diagnosticId : QString{}, {}};
  m_cursor = {};
  m_previousReplyIpoc.reset();
  m_highestSearchIpoc.reset();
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

void RsiDevice::armMachiningCapture(const ProbeAttempt& attempt)
{
  const bool accepted = m_sock && m_sock->state() == QAbstractSocket::BoundState && m_scanAccess == ScanAccess::Prepared
      && m_attempt.kind == SessionKind::Chamfer && attempt.kind == m_attempt.kind && attempt.jobId == m_attempt.jobId
      && !attempt.executionId.isNull() && m_attempt.executionId.isNull();
  if (accepted) {
    if (m_sock->hasPendingDatagrams()) onReadyRead();
    m_attempt = attempt;
  }
  emit stateReady({{"machiningCaptureArmed", accepted}, {"jobId", attempt.jobId}, {"executionId", attempt.executionId}});
}

void RsiDevice::permitMotion(const ProbeAttempt& attempt, bool paused)
{
  if (m_scanAccess == ScanAccess::LegacyTest || m_scanAccess == ScanAccess::Revoked) return;
  if (!m_attempt.executionId.isNull() && attempt.executionId != m_attempt.executionId) return;
  const bool invalidChamfer = m_attempt.kind == SessionKind::Chamfer && (paused || !(attempt.spinUpSeconds > 0.0)
      || !std::isfinite(attempt.spinUpSeconds) || attempt.spinUpSeconds > 86400.0);
  if (invalidChamfer || (m_attempt.kind == SessionKind::Chamfer && m_attempt.executionId.isNull())
      || attempt.kind != m_attempt.kind || attempt.jobId.isEmpty() || attempt.jobId != m_attempt.jobId || attempt.executionId.isNull()
      || !m_sock || m_sock->state() != QAbstractSocket::BoundState) {
    revoke();
    return;
  }
  const auto access = paused ? ScanAccess::Paused : ScanAccess::Running;
  if (access == m_scanAccess) return;
  if (m_scanAccess == ScanAccess::Prepared && m_sock->hasPendingDatagrams()) onReadyRead();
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
    const bool queued = newest.has_value();
    const auto preceding = std::exchange(m_previousReplyIpoc, std::nullopt);
    const auto request = decodeRequest(datagram.data(), m_attempt.kind);
    newestIsLast = request.has_value();
    if ((!request || !request->validSignals) && (m_scanAccess == ScanAccess::Running || m_scanAccess == ScanAccess::Paused)) {
      failure = "malformed request or operation/index mismatch";
      revoke();
    }
    if (!request) continue;
    replyPort = datagram.senderPort();
    newest = request;
    newestRecord = record;
    if (!request->validSignals) continue;
    if (m_scanAccess == ScanAccess::LegacyTest || m_scanAccess == ScanAccess::Running) m_pp = replyPort;
    if (m_scanAccess == ScanAccess::LegacyTest || m_scanAccess == ScanAccess::Prepared) continue;
    const auto previousIpoc = m_highestSearchIpoc;
    stale = m_highestSearchIpoc && request->ipoc <= *m_highestSearchIpoc;
    if (!stale) m_highestSearchIpoc = request->ipoc;
    if (m_scanAccess == ScanAccess::Revoked) continue;
    if (m_attempt.kind == SessionKind::Chamfer) {
      const bool exchanging = m_chamferPhase != MachiningRunPhase::Approach || request->start;
      if (stale || (exchanging && (request->delayed || queued || record < 0
          || (previousIpoc && request->ipoc - *previousIpoc != 4)
          || (m_lastRequestNs >= 0 && entryNs - m_lastRequestNs > RequestSilenceNs)))) {
        failure = "missing, late, duplicate or unrecorded machining request";
        revoke();
      }
      m_lastRequestNs = entryNs;
      continue;
    }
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
    const bool eligible = !stale || (m_scanStartHigh && request->touchIndex == m_scanSearch);
    if (eligible && reportsTouch(*request)) {
      const bool same = request->touchIndex == m_activeStream && m_state != RunState::Idle;
      const bool consecutive = same && preceding && request->ipoc > *preceding && request->ipoc - *preceding == 4;
      const auto phase = consecutive && !stale && !request->delayed ? m_cursor.last.phase : SearchPhase::Unknown;
      detections.append({static_cast<int>(request->touchIndex), *request->joints, request->ipoc,
                         phase, same ? m_cursor.last.distance : 0.0});
      m_reportedTouch = request->touchIndex;
      if (record >= 0) m_capture.records[record].detectionPhase = phase;
      if (phase != SearchPhase::Cruise) revoke();
    }
    if (stale) revoke();
  }
  if (!newest) {
    if (failure) emit scanSearchFailed(m_attempt.jobId, m_attempt.executionId, tr("Malformed RSI request."));
    return;
  }
  const qsizetype index = newest->touchIndex == m_activeStream && m_state != RunState::Idle ? m_index : 0;
  const auto access = m_scanAccess;
  const double previousProgress = newest->touchIndex == m_activeStream ? m_cursor.last.distance : 0.0;
  Reply reply;
  const bool machining = m_attempt.kind == SessionKind::Chamfer;
  const bool heldResult = machining && m_chamferPhase >= MachiningRunPhase::SendingResult;
  if (stale || !newest->validSignals) reply.stop = newest->start && !heldResult; // Zero correction. A stale Start-low cannot report fresh idle.
  else if (machining && access == ScanAccess::Running) reply = chamferReply(*newest);
  else if (heldResult && access == ScanAccess::Revoked) {
    reply.stop = newest->start && newestIsLast && !newest->delayed && newest->result == 0
        && m_clearResultIpoc && newest->ipoc - *m_clearResultIpoc == 4;
    if (!newest->start) setState(RunState::Idle);
  }
  else reply = advance(*newest);
  reply.ipoc = newest->ipoc;
  const QByteArray encoded = encodeReply(reply);
  const qint64 sentNs = recordClockNs();
  // A reply follows an accepted request, so the endpoints exist.
  const qint64 written = m_sock->writeDatagram(encoded, m_endpoints->peerAddress, replyPort);
  const qint64 writeNs = recordClockNs() - sentNs;
  const bool writtenOk = written == encoded.size();
  const bool numbered = m_attempt.numbered() && (access == ScanAccess::Running || access == ScanAccess::Paused);
  const bool cutting = machining && access == ScanAccess::Running && m_scanAccess == ScanAccess::Running
      && m_chamferPhase == MachiningRunPhase::Cutting;
  const char* phaseName = machining ? machiningRunPhaseName(m_chamferPhase) : nullptr;
  const auto deadline = m_phaseDeadlineNs;
  if (machining && access == ScanAccess::Running) {
    if (!writtenOk || writeNs + sentNs - entryNs >= 4'000'000) {
      failure = "late or incomplete machining UDP write";
      revoke();
    } else if (cutting && ++m_index == activeStreamSize()) {
      setMachiningRunPhase(MachiningRunPhase::WaitingOff, sentNs + SpindleCommandNs);
    } else if (m_scanAccess == ScanAccess::Running && m_chamferPhase == MachiningRunPhase::SendingResult) {
      setMachiningRunPhase(MachiningRunPhase::WaitingEcho, sentNs + EchoTimeoutNs);
    }
  }
  if (heldResult && access == ScanAccess::Revoked && writtenOk && !reply.result && !stale && newest->validSignals)
    m_clearResultIpoc = newest->ipoc;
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
    stored.streamIndex = machining && !cutting ? -1 : index;
    if (machining) {
      stored.machiningPhase = phaseName;
      stored.deadlineNs = deadline;
    }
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
  for (const auto& detection : std::as_const(detections))
    emit touchDetected(m_attempt.jobId, m_attempt.executionId, detection);
  if (failure) emit scanSearchFailed(m_attempt.jobId, m_attempt.executionId,
                                     tr("RSI stream %1 failed: %2.").arg(failedTouch).arg(QString::fromLatin1(failure)));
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
  if (m_attempt.jobId.isEmpty() || (m_scanAccess != ScanAccess::LegacyTest && m_attempt.executionId.isNull())) return -1;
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
  const RsiCapture capture{m_attempt.jobId,
                           QVector<RsiCaptureRecord>(m_capture.records.cbegin(), m_capture.records.cend()),
                           QByteArray(m_capture.requestXml.constData(), m_capture.requestXml.size()),
                           m_capture.dropped, m_capture.completed, executionId.isNull() ? m_attempt.executionId : executionId, !executionId.isNull()};
  m_capture.records.resize(0);
  m_capture.requestXml.truncate(0);
  m_capture.dropped = 0;
  m_capture.completed = false;
  emit captureReady(capture);
}

void RsiDevice::flushCapture(const QString& jobId, const QUuid& executionId)
{
  if (m_attempt.kind != SessionKind::TestLin && jobId == m_attempt.jobId && !executionId.isNull()
      && (m_attempt.executionId.isNull() || m_attempt.executionId == executionId)) {
    if (m_sock && m_sock->hasPendingDatagrams()) onReadyRead();
    emitCapture(executionId);
    if (m_attempt.kind == SessionKind::Chamfer) m_attempt.executionId = QUuid{};
  }
}

void RsiDevice::onCaptureTimer()
{
  if (m_attempt.kind == SessionKind::Chamfer && m_scanAccess == ScanAccess::Running
      && m_chamferPhase > MachiningRunPhase::Approach && m_chamferPhase < MachiningRunPhase::Retreat
      && recordClockNs() - m_lastRequestNs > RequestSilenceNs)
    failChamfer(tr("Machining RSI requests stopped."));
  if (!m_capture.records.isEmpty() && recordClockNs() - m_capture.records.constLast().receivedNs >= CaptureSilenceNs)
    emitCapture();
}

const char* machiningRunPhaseName(MachiningRunPhase phase)
{
  static constexpr const char* names[] = {"approach", "waiting for spindle ON", "spin-up", "checking spindle ON", "cutting",
      "waiting for spindle OFF", "sending Result", "waiting for Result echo", "stopping RSI", "waiting for HOME"};
  return names[static_cast<int>(phase)];
}

void RsiDevice::setMachiningRunPhase(MachiningRunPhase phase, qint64 deadlineNs)
{
  m_chamferPhase = phase;
  m_phaseDeadlineNs = deadlineNs;
  emit stateReady({{"machiningPhase", static_cast<int>(phase)}, {"executionId", m_attempt.executionId},
                   {"jobId", m_attempt.jobId}});
}

void RsiDevice::failChamfer(const QString& reason)
{
  revoke();
  emit scanSearchFailed(m_attempt.jobId, m_attempt.executionId, reason);
}

void RsiDevice::confirmSpindle(const QVariantMap& confirmation)
{
  if (m_scanAccess != ScanAccess::Running || m_attempt.kind != SessionKind::Chamfer
      || confirmation.value("executionId").toUuid() != m_attempt.executionId || confirmation.value("jobId").toString() != m_attempt.jobId) return;
  const bool on = confirmation.value("on").toBool();
  const auto now = recordClockNs();
  const bool checking = confirmation.value("verify").toBool();
  const auto expected = checking ? MachiningRunPhase::CheckingOn : on ? MachiningRunPhase::WaitingOn : MachiningRunPhase::WaitingOff;
  if (m_chamferPhase != expected || now >= m_phaseDeadlineNs) {
    failChamfer(tr("Unexpected or expired spindle confirmation."));
    return;
  }
  if (checking) setMachiningRunPhase(MachiningRunPhase::Cutting);
  else if (on) setMachiningRunPhase(MachiningRunPhase::SpinUp, now + qint64(std::ceil(m_attempt.spinUpSeconds * 1e9)));
  else setMachiningRunPhase(MachiningRunPhase::SendingResult, now + EchoTimeoutNs);
}

RsiDevice::Reply RsiDevice::chamferReply(const Request& request)
{
  Reply reply;
  const auto now = recordClockNs();
  if (m_chamferPhase == MachiningRunPhase::Approach && !request.start && request.result == 0) return reply;
  if (m_chamferPhase == MachiningRunPhase::Stopping && !request.start && now < m_phaseDeadlineNs) {
    setMachiningRunPhase(MachiningRunPhase::Retreat);
    m_capture.completed = true;
    setState(RunState::Idle);
    return reply;
  }
  if (m_chamferPhase == MachiningRunPhase::Retreat && !request.start) return reply;
  if (!request.start || m_chamferPhase == MachiningRunPhase::Retreat
      || (m_phaseDeadlineNs >= 0 && now >= m_phaseDeadlineNs && m_chamferPhase != MachiningRunPhase::SpinUp)
      || (m_chamferPhase < MachiningRunPhase::WaitingEcho && request.result != 0)
      || (m_chamferPhase == MachiningRunPhase::Stopping && request.result != 1)
      || (request.result != 0 && request.result != 1)) {
    failChamfer(tr("Unexpected machining Start/Result or expired transition deadline."));
    reply.stop = request.start && m_chamferPhase < MachiningRunPhase::SendingResult;
    return reply;
  }
  if (m_chamferPhase == MachiningRunPhase::Approach) {
    setState(RunState::Streaming);
    setMachiningRunPhase(MachiningRunPhase::WaitingOn, now + SpindleCommandNs);
  } else if (m_chamferPhase == MachiningRunPhase::SpinUp && now >= m_phaseDeadlineNs) {
    setMachiningRunPhase(MachiningRunPhase::CheckingOn, now + SpindleCommandNs);
  }
  if (m_chamferPhase == MachiningRunPhase::Cutting) reply.correction = m_streams.constFirst().at(m_index);
  if (m_chamferPhase == MachiningRunPhase::WaitingEcho && request.result == 1)
    setMachiningRunPhase(MachiningRunPhase::Stopping, now + EchoTimeoutNs);
  reply.result = m_chamferPhase >= MachiningRunPhase::SendingResult;
  reply.stop = m_chamferPhase == MachiningRunPhase::Stopping;
  return reply;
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
  emit stateReady({{"rsiState", QString::fromLatin1(name)}, {"rsiOperation", m_attempt.jobId.isEmpty() ? 0 : static_cast<int>(m_attempt.kind)},
                   {"rsiCorrections", activeStreamSize()}, {"rsiDiagnosticId", m_attempt.jobId}});
}
