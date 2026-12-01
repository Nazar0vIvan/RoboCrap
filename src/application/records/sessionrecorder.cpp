#include "sessionrecorder.h"

#include "devices/recordclock.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QStringList>

#include <chrono>
#include <cmath>
#include <utility>

namespace {

constexpr qint64 CaptureWaitNs = 2'000'000'000; // A closing session is written without its capture after this.
constexpr int PollMs = 250;

// Folder kind and KRL program of each SessionKind.
const QStringList KindNames{QStringLiteral("calibration"), QStringLiteral("chamfer"), QStringLiteral("test-lin"), QStringLiteral("scan")};
const QStringList KrlPrograms{QStringLiteral("RSI_Probe_Calibration"), QStringLiteral("RSI_Chamfer_Hole"),
                              QStringLiteral("RSI_Probe_Check"), QStringLiteral("RSI_Probe_Scan")};

} // namespace

SessionRecorder::SessionRecorder()
{
  m_timer.setInterval(PollMs);
  connect(&m_timer, &QTimer::timeout, this, &SessionRecorder::onTimer);
}

void SessionRecorder::arm(const SessionJob& job)
{
  m_job = job;
}

void SessionRecorder::disarm()
{
  if (m_job && (m_job->kind == SessionKind::Chamfer || m_job->kind == SessionKind::TestLin))
    m_retiring.append(std::move(*m_job));
  m_job.reset();
}

void SessionRecorder::onTableRetired(const QString& jobId, qint64 endNs)
{
  if (!m_retiring.isEmpty() && m_retiring.constFirst().jobId == jobId) m_retiring.removeFirst();
  if (m_session) return;
  qsizetype discard = 0;
  while (discard + 1 < m_plcRows.size() && m_plcRows.at(discard + 1).timeNs <= endNs) ++discard;
  if (discard) m_plcRows.remove(0, discard);
}

void SessionRecorder::openCalibration()
{
  if (!m_job || (m_job->kind != SessionKind::Calibration && m_job->kind != SessionKind::Scan)) return;
  if (m_session) writeCalibration(tr("RSI capture not received."));
  m_session = createSession(*m_job, recordClockNs());
  m_session->attempt = {m_job->kind, m_job->jobId, QUuid::createUuid()};
}

void SessionRecorder::addFile(const RecordFile& file)
{
  if (m_session) m_session->files.append(file);
}

void SessionRecorder::setResult(const QJsonObject& result)
{
  if (m_session) m_session->result = result;
}

void SessionRecorder::closeCalibration(const QString& error)
{
  if (!m_session || m_session->state != CaptureState::Open) return;
  m_session->error = error;
  m_session->endNs = recordClockNs();
  m_session->state = CaptureState::AwaitingFlush;
  m_timer.start();
  emit captureRequested(m_session->attempt.jobId, m_session->attempt.executionId);
}

void SessionRecorder::shutdown()
{
  // The event loop has ended: deliver the captures and PLC rows that DeviceHub::stopAll produced.
  QCoreApplication::sendPostedEvents(this, QEvent::MetaCall);
  if (m_session) {
    if (m_session->state == CaptureState::Open) m_session->endNs = recordClockNs();
    writeCalibration(tr("RSI capture not received."));
  }
  reportWrites(true);
  m_timer.stop();
}

void SessionRecorder::addRsiCapture(const RsiCapture& capture)
{
  if (m_session && capture.diagnosticId == m_session->job.jobId) {
    const bool requested = !capture.flushExecutionId.isNull();
    if (m_session->state == CaptureState::Finalizing
        || (requested && (m_session->state != CaptureState::AwaitingFlush
                          || capture.flushExecutionId != m_session->attempt.executionId))) return;
    if (!capture.records.isEmpty() || capture.dropped > 0) m_session->captures.append(capture);
    if (requested) writeCalibration({});
    return;
  }
  if (capture.records.isEmpty()) return;
  const auto* job = armedJob();
  if (!m_retiring.isEmpty() && m_retiring.constFirst().jobId == capture.diagnosticId)
    job = &m_retiring.constFirst();
  if (!job || job->jobId != capture.diagnosticId) return;
  if (job->kind == SessionKind::Calibration || job->kind == SessionKind::Scan) {
    qInfo().noquote() << "[ERROR] Records: RSI exchange of" << capture.diagnosticId
                      << "outside a probe run was not recorded.";
    return;
  }
  // Chamfer and test LIN: the programs start on the smartPAD, so the capture is the session.
  OpenSession session = createSession(*job, capture.records.constFirst().receivedNs);
  session.endNs = capture.records.constLast().receivedNs;
  session.captures = {capture};
  if (!capture.completed) session.error = tr("RSI exchange ended before the stream finished.");
  writeSession(session);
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

RecordWriteResult SessionRecorder::saveSampledPlan(const SessionJob& job) const
{
  return writeSessionFolder(recordFor(createSession(job, recordClockNs()), QStringLiteral("sampled")));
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
  if (!failed && !session.result.isEmpty())
    record.session.append(qMakePair(QStringLiteral("result"), QJsonValue(session.result)));
  return record;
}

void SessionRecorder::writeSession(const OpenSession& session)
{
  const QString outcome = session.error.isEmpty() ? QStringLiteral("ok") : QStringLiteral("failed");
  auto record = recordFor(session, outcome);
  if (!session.result.isEmpty() && session.error.isEmpty())
    m_probeArchive = record;
  m_writes.push_back(std::async(std::launch::async, &writeSessionFolder, std::move(record)));
  m_timer.start();
}

void SessionRecorder::retryProbeArchive(const ProbeAttempt& attempt)
{
  if (!m_probeArchive || !(m_probeArchive->attempt == attempt)) return;
  m_writes.push_back(std::async(std::launch::async, &writeSessionFolder, *m_probeArchive));
  m_timer.start();
}

void SessionRecorder::discardProbeArchive(const ProbeAttempt& attempt)
{
  if (m_probeArchive && m_probeArchive->attempt == attempt) m_probeArchive.reset();
}

void SessionRecorder::writeCalibration(const QString& note)
{
  if (m_session->state == CaptureState::Finalizing) return;
  m_session->state = CaptureState::Finalizing;
  if (!note.isEmpty()) m_session->error = m_session->error.isEmpty() ? note : m_session->error + QLatin1Char(' ') + note;
  if (m_session->captures.isEmpty()) failProbe(tr("No probe RSI capture."));
  for (const auto& capture : std::as_const(m_session->captures))
    if (capture.dropped) { failProbe(tr("Incomplete probe RSI capture.")); break; }
  emit probeClosing(m_session->job.jobId, m_session->error);
  OpenSession session = std::move(*m_session);
  m_session.reset();
  writeSession(session);
  emit probeClosed(session.job.jobId);
}

void SessionRecorder::failProbe(const QString& error)
{
  if (m_session && m_session->error.isEmpty())
    m_session->error = error;
}

void SessionRecorder::onTimer()
{
  if (m_session && m_session->state == CaptureState::AwaitingFlush && recordClockNs() - m_session->endNs > CaptureWaitNs)
    writeCalibration(tr("RSI capture not received."));
  reportWrites(false);
  if (m_writes.empty() && !(m_session && m_session->state == CaptureState::AwaitingFlush)) m_timer.stop();
}

void SessionRecorder::reportWrites(bool wait)
{
  for (std::size_t index = 0; index < m_writes.size();) {
    auto write = m_writes.begin() + index;
    if (!wait && write->wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
      ++index;
      continue;
    }
    const auto result = write->get();
    m_writes.erase(write);
    if (!result.error.isEmpty()) qInfo().noquote() << "[ERROR] Records:" << result.error;
    if (m_probeArchive && result.attempt == m_probeArchive->attempt) {
      if (result.error.isEmpty()) m_probeArchive.reset();
      emit probeArchiveWritten(result);
    }
  }
}
