#pragma once

#include "sessionfiles.h"

#include <QDateTime>
#include <QObject>
#include <QTimer>

#include <future>
#include <optional>
#include <vector>

// Session records (docs/code context/RECORDS_FORMAT.md) on the GUI thread: the job of the installed
// stream table, the open calibration session, the PLC rows since the job was armed and the workers
// that write finished sessions. Sampled plans are separate from the armed job and its captures.
class SessionRecorder final : public QObject
{
  Q_OBJECT

public:
  SessionRecorder();
  // The job of the stream table just installed.
  void arm(const SessionJob& job);
  RecordWriteResult saveSampledPlan(const SessionJob& job) const;
  // The table was dropped; an open calibration session keeps its own copy of the job.
  void disarm();
  // Opens an explicit probe session for the armed calibration or scan job.
  void openCalibration();
  const SessionJob* armedJob() const { return m_job ? &*m_job : nullptr; }
  QJsonObject sessionInputs() const { return m_session ? m_session->job.inputs : QJsonObject{}; }
  void failProbe(const QString& error);
  ProbeAttempt sessionAttempt() const { return m_session->attempt; } // During probeClosing.
  void addFile(const RecordFile& file);
  void setResult(const QJsonObject& result);
  void retryProbeArchive(const ProbeAttempt& attempt);
  void discardProbeArchive(const ProbeAttempt& attempt);
  // Ends the calibration session; it is written when RsiDevice has returned its remaining requests.
  void closeCalibration(const QString& error);
  // After DeviceHub::stopAll: takes the devices' last signals, writes a closing session, waits for every write.
  void shutdown();

public slots:
  void addRsiCapture(const RsiCapture& capture);
  void onTableRetired(const QString& jobId, qint64 endNs);
  void addPlcRecord(const PlcIoRecord& record);

signals:
  // RsiDevice::flushCapture: the remaining requests of the closing calibration session.
  void captureRequested(const QString& jobId, const QUuid& executionId);
  void probeClosing(const QString& jobId, const QString& error);
  void probeClosed(const QString& jobId);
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
  // The PLC state at the session start (event "state") and every row until its end.
  QVector<PlcIoRecord> plcRows(const OpenSession& session) const;
  SessionRecord recordFor(const OpenSession& session, const QString& outcome) const;
  void writeSession(const OpenSession& session);
  // Writes the calibration session; note (a missing capture) is added to its error.
  void writeCalibration(const QString& note);
  void onTimer();
  // Prints the errors of finished writes, of all writes when wait is true, and drops them.
  void reportWrites(bool wait);

  std::optional<SessionJob> m_job;
  QList<SessionJob> m_retiring; // Disarmed smartPAD jobs awaiting their ordered ControlIO handoff.
  std::optional<OpenSession> m_session;
  QVector<PlcIoRecord> m_plcRows; // Keep the PLC state preceding the oldest outstanding capture.
  std::vector<std::future<RecordWriteResult>> m_writes;
  std::optional<SessionRecord> m_probeArchive;
  QTimer m_timer; // Capture wait of a closing session and finished writes.
};
