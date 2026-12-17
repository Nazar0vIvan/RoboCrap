#include "sessionrecorder.h"

#include "devices/recordclock.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLockFile>
#include <QStringList>

#include <chrono>
#include <cmath>
#include <utility>

namespace {

constexpr qint64 CaptureWaitNs = 2'000'000'000; // A closing session is written without its capture after this.
constexpr int PollMs = 250;

// Indexed by wire operation; zero means no installed job.
const QStringList KindNames{QString{}, QStringLiteral("calibration"), QStringLiteral("scan"), QStringLiteral("chamfer")};
const QStringList KrlPrograms{QString{}, QStringLiteral("RSI_Probe_Calibration"),
                              QStringLiteral("RSI_Probe_Scan"), QStringLiteral("RSI_Chamfer")};

// Only this reserved directory is provisional; completed records are its siblings.
const QString SamplingStage = QStringLiteral(ROBOCRAP_RECORDS_DIR "/.sampling-pending");

} // namespace

SessionRecorder::SessionRecorder()
{
  m_timer.setInterval(PollMs);
  connect(&m_timer, &QTimer::timeout, this, &SessionRecorder::onTimer);
}

void SessionRecorder::onTableRetired(const QString&, qint64 endNs)
{
  if (m_session) return;
  qsizetype discard = 0;
  while (discard + 1 < m_plcRows.size() && m_plcRows.at(discard + 1).timeNs <= endNs) ++discard;
  if (discard) m_plcRows.remove(0, discard);
}

std::optional<ControllerJobIdentity> SessionRecorder::openAttempt()
{
  if (!m_job || m_session) return std::nullopt;
  m_session = createSession(*m_job, recordClockNs());
  m_session->attempt = {m_job->kind, m_job->jobId, QUuid::createUuid()};
  m_closingAttempt = {};
  m_rsiDrained = false;
  m_plcDrained = false;
  if (m_job->kind == SessionKind::Chamfer) emit armChamferCaptureRequested(m_session->attempt);
  return m_session->attempt;
}

void SessionRecorder::addFile(const RecordFile& file)
{
  if (m_session) m_session->files.append(file);
}

void SessionRecorder::setResult(const QJsonObject& result)
{
  if (m_session) m_session->result = result;
}

void SessionRecorder::closeAttempt(const QString& error)
{
  if (!m_session || m_session->state != CaptureState::Open) return;
  m_session->error = error;
  m_session->endNs = recordClockNs();
  m_session->state = CaptureState::AwaitingFlush;
  m_closingAttempt = m_session->attempt;
  m_plcDrained = m_closingAttempt.kind != SessionKind::Chamfer;
  m_timer.start();
  if (!m_plcDrained) emit plcCaptureRequested(m_closingAttempt.jobId, m_closingAttempt.executionId);
  emit rsiFlushRequested(m_closingAttempt.jobId, m_closingAttempt.executionId);
}

void SessionRecorder::shutdown()
{
  // The event loop has ended: deliver the captures and PLC rows that DeviceHub::stopAll produced.
  QCoreApplication::sendPostedEvents(this, QEvent::MetaCall);
  if (m_session) {
    if (m_session->state == CaptureState::Open) m_session->endNs = recordClockNs();
    writeAttempt(tr("RSI capture not received."));
  }
  reportWrites(true);
  m_timer.stop();
}

bool SessionRecorder::matchesClosingAttempt(const QString& jobId, const QUuid& executionId) const
{
  return !executionId.isNull() && executionId == m_closingAttempt.executionId && jobId == m_closingAttempt.jobId
      && (!m_session || m_session->state == CaptureState::AwaitingFlush);
}

void SessionRecorder::addRsiCapture(const RsiCapture& capture)
{
  if (m_rsiDrained) return;
  if (capture.finalFlush) {
    if (!matchesClosingAttempt(capture.jobId, capture.executionId)) return;
    m_rsiDrained = true;
    if (!m_session) {
      emit acquisitionDrainChanged();
      return;
    }
  } else if (!m_session || m_session->state == CaptureState::Finalizing
             || capture.jobId != m_session->job.jobId || capture.executionId != m_session->attempt.executionId) return;
  if (!capture.records.isEmpty() || capture.dropped > 0) m_session->captures.append(capture);
  if (m_rsiDrained && m_plcDrained) writeAttempt({});
}

void SessionRecorder::plcCaptureDrained(const QString& jobId, const QUuid& executionId, qint64 endNs)
{
  if (m_plcDrained || !matchesClosingAttempt(jobId, executionId)) return;
  m_plcDrained = true;
  if (!m_session) {
    emit acquisitionDrainChanged();
    return;
  }
  if (!m_session->error.isEmpty()) m_session->endNs = endNs;
  if (m_rsiDrained) writeAttempt({});
}

void SessionRecorder::addPlcRecord(const PlcIoRecord& record)
{
  m_plcRows.append(record);
}

SessionRecorder::OpenSession SessionRecorder::createSession(const SessionJob& job, qint64 startNs)
{
  OpenSession session;
  session.job = job;
  session.startNs = startNs;
  session.endNs = startNs;
  session.start = QDateTime::currentDateTime().addMSecs(-(recordClockNs() - startNs) / 1'000'000);
  session.name = session.start.toString(QStringLiteral("yyyy-MM-dd_HH-mm-ss_")) + KindNames[static_cast<int>(job.kind)];
  return session;
}

QVector<PlcIoRecord> SessionRecorder::plcRows(const OpenSession& session) const
{
  QVector<PlcIoRecord> rows;
  for (const PlcIoRecord& row : m_plcRows) {
    if (row.timeNs <= session.startNs) {
      rows = {row};
      rows.first().event = QStringLiteral("state");
      rows.first().timeNs = session.startNs;
    } else if (row.timeNs <= session.endNs) {
      rows.append(row);
    }
  }
  return rows;
}

QString SessionRecorder::cleanSamplingStage()
{
  const QFileInfo stage(SamplingStage);
  if (!stage.exists() && !stage.isSymLink() && !stage.isJunction()) return {};
  QLockFile lock(SamplingStage + QStringLiteral(".lock"));
  if (!lock.tryLock(0)) return tr("Sampling archive is in use: %1").arg(SamplingStage);
  if (!stage.isDir() || stage.isSymLink() || stage.isJunction()) return tr("Unexpected staging path: %1").arg(SamplingStage);
  const QDir folder(SamplingStage);
  // QSaveFile may leave a six-character temporary suffix after an unclean process exit.
  const QStringList names{"plan.csv", "shared_data.txt", "session.json", "plan.csv.??????", "shared_data.txt.??????", "session.json.??????"};
  for (const auto& name : folder.entryList(names, QDir::Files | QDir::Hidden | QDir::System)) {
    QFile file(folder.filePath(name));
    if (!file.remove()) return tr("Cannot remove %1: %2").arg(file.fileName(), file.errorString());
  }
  return QDir().rmdir(SamplingStage) ? QString{} : tr("Cannot remove incomplete sampling directory: %1").arg(SamplingStage);
}

RecordWriteResult SessionRecorder::commitSampledJob(SessionJob job)
{
  auto record = recordFor(createSession(job, recordClockNs()), QStringLiteral("sampled"));
  const QFileInfo destination(record.folder);
  const QDir records = destination.dir();
  if (!records.mkpath(QStringLiteral("."))) return {{}, tr("Cannot create %1.").arg(records.path()), {}};
  QLockFile lock(SamplingStage + QStringLiteral(".lock"));
  if (!lock.tryLock(0) || !records.mkdir(QFileInfo(SamplingStage).fileName()))
    return {{}, tr("Sampling archive is in use or incomplete: %1").arg(SamplingStage), {}};
  const QString name = destination.fileName();
  record.folder = SamplingStage;
  auto saved = writeSessionContents(std::move(record));
  if (!saved.error.isEmpty()) return saved;
  QString finalName = name;
  for (int copy = 2; !QDir().rename(saved.folder, records.filePath(finalName)); ++copy) {
    if (!records.exists(finalName)) return {{}, tr("Cannot publish sampling archive %1.").arg(saved.folder), {}};
    finalName = name + QStringLiteral("_%1").arg(copy);
  }
  saved.folder = records.filePath(finalName);
  m_job = std::move(job);
  return saved;
}

SessionRecord SessionRecorder::recordFor(const OpenSession& session, const QString& outcome) const
{
  const bool failed = !session.error.isEmpty();
  const QString name = session.name + (failed ? QStringLiteral("_failed") : QString());
  const QDir records(QStringLiteral(ROBOCRAP_RECORDS_DIR));
  const int kind = static_cast<int>(session.job.kind);
  SessionRecord record{
      records.filePath(name),
      {{QStringLiteral("format"), 1},
       {QStringLiteral("kind"), KindNames[kind]},
       {QStringLiteral("krl_program"), KrlPrograms[kind]},
       {QStringLiteral("start"), session.start.toOffsetFromUtc(session.start.offsetFromUtc()).toString(Qt::ISODateWithMs)},
       {QStringLiteral("duration_s"), std::round((session.endNs - session.startNs) / 1e6) / 1e3},
       {QStringLiteral("outcome"), outcome},
       {QStringLiteral("error"), session.error},
       {QStringLiteral("job_id"), session.job.jobId},
       {QStringLiteral("inputs"), session.job.inputs}},
      session.startNs,
      session.captures,
      outcome == QStringLiteral("sampled") ? QVector<PlcIoRecord>{} : plcRows(session),
      session.job.files + session.files, session.attempt};
  if (!session.attempt.executionId.isNull()) {
    record.session.append(qMakePair(QStringLiteral("operation"), QJsonValue(kind)));
    record.session.append(qMakePair(QStringLiteral("execution_uuid"), QJsonValue(session.attempt.executionId.toString(QUuid::WithoutBraces))));
  }
  if (!failed && !session.result.isEmpty())
    record.session.append(qMakePair(QStringLiteral("result"), QJsonValue(session.result)));
  return record;
}

void SessionRecorder::writeSession(const SessionRecord& record)
{
  auto& [result, future] = m_writes.emplace_back();
  result.attempt = record.attempt;
  try {
    future = std::async(std::launch::async, &writeSessionFolder, record);
  } catch (const std::exception& failure) {
    result.error = tr("Cannot start archive writer: %1").arg(QString::fromLocal8Bit(failure.what()));
  }
  m_timer.start();
}

void SessionRecorder::retryProbeArchive(const ControllerJobIdentity& attempt)
{
  const auto archive = m_archives.constFind(attempt.executionId);
  if (archive == m_archives.cend() || !(archive->attempt == attempt)) return;
  writeSession(*archive);
}

void SessionRecorder::discardProbeArchive(const ControllerJobIdentity& attempt)
{
  m_archives.remove(attempt.executionId);
}

void SessionRecorder::writeAttempt(const QString& note)
{
  if (m_session->state == CaptureState::Finalizing) return;
  m_session->state = CaptureState::Finalizing;
  if (!note.isEmpty()) m_session->error = m_session->error.isEmpty() ? note : m_session->error + QLatin1Char(' ') + note;
  if (m_session->captures.isEmpty()) failAttempt(tr("No RSI capture."));
  for (const auto& capture : std::as_const(m_session->captures))
    if (capture.dropped) { failAttempt(tr("Incomplete RSI capture.")); break; }
  if (m_session->job.kind == SessionKind::Chamfer && m_session->error.isEmpty()) {
    qsizetype entries = 0;
    bool exited = false;
    for (const auto& capture : std::as_const(m_session->captures)) {
      exited |= capture.streamCompletionConfirmed;
      for (const auto& row : capture.records) {
        if (row.streamIndex < 0) continue;
        if (!row.writeOk || row.streamIndex != entries) failAttempt(tr("Incomplete machining increment sequence."));
        ++entries;
      }
    }
    if (!exited || entries != m_session->job.inputs.value("stream_entries").toInteger()
        || plcRows(*m_session).isEmpty()) failAttempt(tr("Missing machining stream, RSI exit or PLC evidence."));
  }
  emit captureFinalizing(m_session->job.jobId, m_session->error);
  const bool failed = !m_session->error.isEmpty();
  const auto record = recordFor(*m_session, failed ? QStringLiteral("failed") : QStringLiteral("ok"));
  if (!failed && record.attempt.usesNumberedSearches() && !m_session->result.isEmpty())
    m_archives.insert(record.attempt.executionId, record);
  m_session.reset();
  writeSession(record);
  emit captureClosed(record.attempt.jobId);
}

void SessionRecorder::failAttempt(const QString& error)
{
  if (m_session && m_session->error.isEmpty())
    m_session->error = error;
}

void SessionRecorder::onTimer()
{
  if (m_session && m_session->state == CaptureState::AwaitingFlush && recordClockNs() - m_session->endNs > CaptureWaitNs)
    writeAttempt(tr("Final acquisition acknowledgement timed out."));
  reportWrites(false);
  if (m_writes.empty() && !(m_session && m_session->state == CaptureState::AwaitingFlush)) m_timer.stop();
}

void SessionRecorder::reportWrites(bool wait)
{
  for (std::size_t index = 0; index < m_writes.size();) {
    auto& [pending, future] = m_writes[index];
    try {
      if (future.valid() && !wait && future.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
        ++index;
        continue;
      }
      if (future.valid()) pending = future.get();
    } catch (const std::exception& failure) {
      pending.error = tr("Archive writer failed: %1").arg(QString::fromLocal8Bit(failure.what()));
    } catch (...) {
      pending.error = tr("Archive writer failed with an unknown exception.");
    }
    const auto result = std::move(pending);
    m_writes.erase(m_writes.begin() + index);
    if (!result.error.isEmpty()) qInfo().noquote() << "[ERROR] Records:" << result.attempt.jobId << result.attempt.executionId << result.error;
    if (result.attempt.usesNumberedSearches()) {
      if (!m_archives.contains(result.attempt.executionId)) continue;
      if (result.error.isEmpty()) m_archives.remove(result.attempt.executionId);
    }
    emit executionArchiveWritten(result);
  }
}
