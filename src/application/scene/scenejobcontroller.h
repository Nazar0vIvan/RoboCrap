#pragma once

#include "robotprogramrun.h"
#include "scenemeasuring.h"
#include "scenemachining.h"

#include <QTimer>
#include <future>
#include <memory>
#include <optional>
#include <variant>

class DeviceRunner;
class SessionRecorder;

// Coordinates Sampling and execution of one Combined, Scan or Chamfer job.
class SceneJobController final : public QObject
{
  Q_OBJECT
  Q_PROPERTY(StatusMessage dryRunStatus READ dryRunStatus NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(StatusMessage samplingStatus READ samplingStatus NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(StatusMessage startStatus READ startStatus NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(QString selectedJobId READ selectedJobId NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(bool preparing READ preparing NOTIFY preparingChanged FINAL)
  Q_PROPERTY(QString error READ error NOTIFY errorChanged FINAL)
  Q_PROPERTY(QString summary READ summary NOTIFY preparedChanged FINAL)
  Q_PROPERTY(StatusMessage machiningArchive READ machiningArchive NOTIFY machiningArchiveChanged FINAL)
  Q_PROPERTY(QString machiningStatus READ machiningStatus NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(bool machiningActive READ machiningActive NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(MachiningCommand machiningCommand READ machiningCommand NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(bool scanRunning READ scanRunning NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(QVariantList scanFittedCentre READ scanFittedCentre NOTIFY scanResultChanged FINAL)
  Q_PROPERTY(QVariantList scanFittedFrame READ scanFittedFrame NOTIFY scanResultChanged FINAL)
  Q_PROPERTY(QString scanTargetName READ scanTargetName NOTIFY scanResultChanged FINAL)
  Q_PROPERTY(QVariantList scanDisplacement READ scanDisplacement NOTIFY scanResultChanged FINAL)
  Q_PROPERTY(bool scanArchiveFailed READ scanArchiveFailed NOTIFY scanResultChanged FINAL)
  Q_PROPERTY(QString calibrationArchiveError READ calibrationArchiveError NOTIFY calibrationArchiveErrorChanged FINAL)
  Q_PROPERTY(bool canResumeProbeAttempt READ canResumeProbeAttempt NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(StatusMessage interruptionStatus READ interruptionStatus NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(bool attemptActive READ attemptActive NOTIFY attemptChanged FINAL)
  Q_PROPERTY(int detectedTouchCount READ detectedTouchCount NOTIFY attemptChanged FINAL)
  Q_PROPERTY(int plannedTouchCount READ plannedTouchCount NOTIFY preparedChanged FINAL)
  Q_PROPERTY(QString attemptError READ attemptError NOTIFY attemptChanged FINAL)

public:
  enum MachiningCommand { StartMachining, StopMachining, ReleaseMachining };
  Q_ENUM(MachiningCommand)
  SceneJobController(WorkspaceController* workspace, SceneMachining* machining, SceneMeasuring* measuring);
  ~SceneJobController() override;
  StatusMessage dryRunStatus() const;
  Q_INVOKABLE void dryRun();
  StatusMessage samplingStatus() const;
  StatusMessage startStatus() const;
  QString selectedJobId() const;
  bool preparing() const { return m_timer.isActive(); }
  QString error() const { return m_error; }
  QString summary() const { return preparing() ? QString{} : m_summary; }
  StatusMessage machiningArchive() const { return m_machiningArchive; }
  QString machiningStatus() const { return m_run.machiningStatus(); }
  bool machiningActive() const { return m_run.machining(); }
  MachiningCommand machiningCommand() const;
  Q_INVOKABLE void executeMachining(MachiningCommand expected);
  Q_INVOKABLE void start(SceneObject::Kind expected);
  Q_INVOKABLE void prepare();
  void shutdown();
  // GUI-thread runners supply the current controller program and RSI exchange state.
  void attachControllers(DeviceRunner* plc, DeviceRunner* rsi = nullptr);
  // The recorder for sampled plans and executed sessions, attached once after construction.
  void attachRecorder(SessionRecorder* recorder);
  void confirmInstallation(const ControllerJobIdentity& table, bool accepted);
  bool scanRunning() const { return m_run.scan(); }
  QVariantList scanFittedCentre() const { return m_scan.fittedCentre(); }
  QVariantList scanFittedFrame() const { return m_scan.fittedFrame(); }
  QString scanTargetName() const { return m_scan.targetName(); }
  QVariantList scanDisplacement() const { return m_scan.displacement(); }
  bool scanArchiveFailed() const { return m_scan.archiveFailed(); }
  Q_INVOKABLE bool reassignScan() { return !m_shuttingDown && m_scan.reassign(); }
  Q_INVOKABLE void discardScanResult() { m_scan.discard(); }
  Q_INVOKABLE void retryScanArchive() { if (!m_shuttingDown) m_scan.retryArchive(); }
  QString calibrationArchiveError() const { return m_candidate ? m_candidate->archiveError : QString{}; }
  Q_INVOKABLE void retryCalibrationArchive();
  Q_INVOKABLE void discardCalibrationArchive();
  bool attemptActive() const { return m_run.active(); }
  int detectedTouchCount() const { return static_cast<int>(m_run.detections().size()); }
  int plannedTouchCount() const;
  QString attemptError() const { return m_run.statusError(); }
  // Resume keeps the interrupted Combined or Scan attempt, regardless of selection.
  bool canResumeProbeAttempt() const;
  Q_INVOKABLE void resumeProbeAttempt();
  // Status-bar line while this run's program is interrupted or resuming; empty otherwise.
  StatusMessage interruptionStatus() const;

signals:
  void machiningArchiveChanged();
  void availabilityChanged();
  void preparingChanged();
  void preparedChanged();
  void errorChanged();
  bool retireCorrections();
  // Install numbered Search profiles or stream zero with the job ID.
  void correctionsReady(const QVector<QVector<V6d>>& streams, const ControllerJobIdentity& job,
                        const QVector<ProbeSearchProfile>& profiles = {});
  void motionPermission(const ControllerJobIdentity& attempt, bool paused);
  void scanResultChanged();
  void attemptChanged();
  void calibrationArchiveErrorChanged();
  // The Combined attempt failed, or its archived fit is ready for review.
  void calibrationOutcomeReady(const QString& error);

private:
  struct CalibrationCandidate
  {
    ControllerJobIdentity attempt;
    QJsonObject changes;
    ProbeSamplingSource source;
    QString archiveError;
  };
  void onExecutionArchiveWritten(const RecordWriteResult& result);
  struct SampledJob
  {
    SessionJob record;
    QVector<QVector<V6d>> streams;
    QString summary;
    QVector<ProbeSearchProfile> profiles;
  };
  using SamplingResult = std::variant<SampledJob, QString>;

  static SamplingResult sampleChamfer(const SceneMachiningData& data);
  static SamplingResult sampleProbe(const ProbeSamplingSource& source);

  void finishProbeMeasurements(const ProbeTouchMotion& motion);
  void onRunReleased();
  SceneObject* selectedPath() const;
  SceneObject* previewPath() const;
  quint32 boundPathId() const;
  QString sourceError() const;
  QString calibrationSourceError(const ProbeSamplingSource& source) const;
  void dispatchMachining();
  StatusMessage commandStatus() const;
  StatusMessage deviceStatus(bool chamfer) const;
  void onSourceChanged();
  void onControllerChanged();
  void invalidatePrepared(const QString& reason);
  void finishPreparation();
  // Retire the table/files and append any cleanup failures to the original diagnostic.
  QString clearPrepared(const QString& reason = {});
  void setError(const QString& error);

  WorkspaceController* m_workspace;
  ScenePlayback& m_playback;
  SceneMachining* m_machining;
  SceneMeasuring* m_measuring;
  SceneScan& m_scan;
  QTimer m_timer;
  std::future<SamplingResult> m_future;
  std::optional<ProbeSamplingSource> m_source;
  quint32 m_chamferId = 0;
  QString m_pathName;
  std::optional<SessionJob> m_installing;
  StatusMessage m_machiningArchive;
  QString m_summary;
  QString m_pendingSamplingError;
  QString m_error;
  bool m_shuttingDown = false;
  SessionRecorder* m_recorder = nullptr;
  std::optional<CalibrationCandidate> m_candidate;
  RobotProgramRun m_run;
};
