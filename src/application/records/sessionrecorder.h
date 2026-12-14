#pragma once

#include "sessionfiles.h"

#include <QDateTime>
#include <QObject>
#include <QTimer>

#include <future>
#include <optional>
#include <utility>
#include <vector>

// Session records (docs/code context/RECORDS_FORMAT.md) on the GUI thread: the job of the installed
// stream table, the open calibration session, the PLC rows since the job was armed and the workers
// that write finished sessions. Sampled plans are separate from the armed job and its captures.
class SessionRecorder final : public QObject
{
  Q_OBJECT

public:
  SessionRecorder();
  bool acquisitionDrained(const QUuid& executionId) const
  {
    return executionId == m_closingAttempt.executionId && m_rsiDrained && m_plcDrained;
  }
  RecordWriteResult commitSampledJob(SessionJob job);
  static QString cleanSamplingStage();
  void disarm() { m_job.reset(); }
  // Claims the armed physical job and assigns its execution identity once.
  std::optional<ProbeAttempt> openAttempt();
  const SessionJob* armedJob() const { return m_job ? &*m_job : nullptr; }
  QJsonObject sessionInputs() const { return m_session ? m_session->job.inputs : QJsonObject{}; }
  void failProbe(const QString& error);
  ProbeAttempt sessionAttempt() const { return m_session->attempt; } // While the acquisition is open, including pause and closure.
  void addFile(const RecordFile& file);
  void setResult(const QJsonObject& result);
  void retryProbeArchive(const ProbeAttempt& attempt);
  void discardProbeArchive(const ProbeAttempt& attempt);
  // Ends the calibration session; it is written when RsiDevice has returned its remaining requests.
  void closeAttempt(const QString& error);
  // After DeviceHub::stopAll: takes the devices' last signals, writes a closing session, waits for every write.
  void shutdown();

public slots:
  void addRsiCapture(const RsiCapture& capture);
  void onTableRetired(const QString& jobId, qint64 endNs);
  void plcCaptureDrained(const QString& jobId, const QUuid& executionId, qint64 endNs);
  void addPlcRecord(const PlcIoRecord& record);

signals:
  // RsiDevice::flushCapture: the remaining requests of the closing calibration session.
  void machiningCaptureRequested(const ProbeAttempt& attempt);
  void plcCaptureRequested(const QString& jobId, const QUuid& executionId);
  void captureRequested(const QString& jobId, const QUuid& executionId);
  void probeClosing(const QString& jobId, const QString& error);
  void probeClosed(const QString& jobId);
  void acquisitionDrainChanged();
  void probeArchiveWritten(const RecordWriteResult& result);
  void probeTouch(const QString& jobId, const QUuid& attempt, const ProbeTouchDetection& detection);
  void scanSearchFailed(const QString& jobId, const QUuid& attempt, const QString& reason);

private:
  enum class CaptureState { Open, AwaitingFlush, Finalizing };
  struct OpenSession
  {
    SessionJob job;
    ProbeAttempt attempt;
    qint64 startNs = 0; // recordClockNs()
    qint64 endNs = 0;
    QDateTime start; // Local time of startNs.
    QString name; // yyyy-MM-dd_HH-mm-ss_<kind>
    QVector<RsiCapture> captures;
    QVector<RecordFile> files;
    QJsonObject result;
    QString error;
    CaptureState state = CaptureState::Open;
  };

  static OpenSession createSession(const SessionJob& job, qint64 startNs);
  bool matchesClosingAttempt(const QString& jobId, const QUuid& executionId) const;
  // The PLC state at the session start (event "state") and every row until its end.
  QVector<PlcIoRecord> plcRows(const OpenSession& session) const;
  SessionRecord recordFor(const OpenSession& session, const QString& outcome) const;
  void writeSession(const SessionRecord& record);
  // Writes the calibration session; note (a missing capture) is added to its error.
  void writeAttempt(const QString& note);
  void onTimer();
  // Prints the errors of finished writes, of all writes when wait is true, and drops them.
  void reportWrites(bool wait);

  std::optional<SessionJob> m_job;
  std::optional<OpenSession> m_session;
  QVector<PlcIoRecord> m_plcRows; // Keep the PLC state preceding the oldest outstanding capture.
  std::vector<std::pair<RecordWriteResult, std::future<RecordWriteResult>>> m_writes;
  QHash<QUuid, SessionRecord> m_archives;
  ProbeAttempt m_closingAttempt; // Keep matching late acknowledgements after a capture timeout.
  bool m_rsiDrained = false;
  bool m_plcDrained = false;
  QTimer m_timer; // Capture wait of a closing session and finished writes.
};
