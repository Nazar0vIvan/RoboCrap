#pragma once

#include "proberun.h"
#include "scenecalibration.h"
#include "scenemachining.h"

#include <QTimer>
#include <future>
#include <memory>
#include <optional>
#include <variant>

class DeviceRunner;
class SessionRecorder;

// External machining and measured Calibration may promote a successful sample to a live job.
class SceneMachiningPreparation final : public QObject
{
  Q_OBJECT
  Q_PROPERTY(bool canPrepare READ canPrepare NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(QString unavailableReason READ unavailableReason NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(StatusMessage availabilityStatus READ availabilityStatus NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(bool canPrepareScan READ canPrepareScan NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(bool canPrepareCalibration READ canPrepareCalibration NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(QString calibrationUnavailableReason READ calibrationUnavailableReason NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(StatusMessage calibrationAvailabilityStatus READ calibrationAvailabilityStatus NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(bool preparing READ preparing NOTIFY preparingChanged FINAL)
  Q_PROPERTY(QString error READ error NOTIFY errorChanged FINAL)
  Q_PROPERTY(QString lastCalibrationRecord READ lastCalibrationRecord NOTIFY preparingChanged FINAL)
  Q_PROPERTY(bool calibrationPrepared READ calibrationPrepared NOTIFY preparedChanged FINAL)
  Q_PROPERTY(QString summary READ summary NOTIFY preparedChanged FINAL)
  Q_PROPERTY(StatusMessage chamferSample READ chamferSample NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(QString machiningStatus READ machiningStatus NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(bool machiningActive READ machiningActive NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(bool machiningRunning READ machiningRunning NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(bool canRecoverMachining READ canRecoverMachining NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(bool machiningArchiveFailed READ machiningArchiveFailed NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(QString machiningStartReason READ machiningStartReason NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(quint32 sampledScanId READ sampledScanId NOTIFY preparedChanged FINAL)
  Q_PROPERTY(QString scanStartReason READ scanStartReason NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(StatusMessage scanStartStatus READ scanStartStatus NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(QString scanSamplingReason READ scanSamplingReason NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(QString calibrationStartReason READ calibrationStartReason NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(bool canStartScan READ canStartScan NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(bool scanRunning READ scanRunning NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(QVariantList scanFittedCentre READ scanFittedCentre NOTIFY scanResultChanged FINAL)
  Q_PROPERTY(QVariantList scanDisplacement READ scanDisplacement NOTIFY scanResultChanged FINAL)
  Q_PROPERTY(bool scanArchiveFailed READ scanArchiveFailed NOTIFY scanResultChanged FINAL)
  Q_PROPERTY(QString calibrationArchiveError READ calibrationArchiveError NOTIFY calibrationArchiveErrorChanged FINAL)
  Q_PROPERTY(bool canStartCalibration READ canStartCalibration NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(bool canResumeCalibration READ canResumeCalibration NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(QString calibrationInterruption READ calibrationInterruption NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(StatusMessage interruptionStatus READ interruptionStatus NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(bool calibrationRunning READ calibrationRunning NOTIFY calibrationRunChanged FINAL)
  Q_PROPERTY(int calibrationDetected READ calibrationDetected NOTIFY calibrationRunChanged FINAL)
  Q_PROPERTY(int calibrationTouchCount READ calibrationTouchCount NOTIFY preparedChanged FINAL)
  Q_PROPERTY(QString calibrationRunError READ calibrationRunError NOTIFY calibrationRunChanged FINAL)

public:
  SceneMachiningPreparation(SceneModel* scene, SceneMachining* machining, SceneCalibration* calibration);
  ~SceneMachiningPreparation() override;
  bool canPrepare() const { return unavailableReason().isEmpty(); }
  StatusMessage availabilityStatus() const;
  QString unavailableReason() const { return availabilityStatus().text; }
  QString scanSamplingReason() const { return scanSamplingStatus().text; }
  bool canPrepareScan() const { return scanSamplingReason().isEmpty(); }
  bool canPrepareCalibration() const { return calibrationUnavailableReason().isEmpty(); }
  StatusMessage calibrationAvailabilityStatus() const;
  QString calibrationUnavailableReason() const { return calibrationAvailabilityStatus().text; }
  bool preparing() const { return m_preparing; }
  QString error() const { return m_error; }
  QString summary() const { return m_summary; }
  StatusMessage chamferSample() const { return m_chamferSample; }
  QString machiningStartReason() const;
  QString machiningStatus() const { return m_run.machiningStatus(); }
  bool machiningActive() const { return m_run.machining(); }
  bool machiningRunning() const { return m_run.canStopMachining(); }
  bool canRecoverMachining() const { return m_run.canRecoverMachining(); }
  bool machiningArchiveFailed() const { return !m_failedArchives.isEmpty(); }
  Q_INVOKABLE void stopMachining() { if (machiningRunning()) m_run.fail(tr("Operator stopped machining.")); }
  Q_INVOKABLE void recoverMachining() { m_run.recoverMachining(); }
  Q_INVOKABLE void retryMachiningArchive();
  Q_INVOKABLE void startMachining();
  Q_INVOKABLE void prepare();
  // Samples the generated calibration path for RSI_Probe_Calibration.
  Q_INVOKABLE void prepareCalibration();
  QString lastCalibrationRecord() const { return m_lastCalibrationRecord; }
  bool calibrationPrepared() const;
  // Hard-coded RSI_Probe_Check stream: WORLD +X at 1 mm/s for 100 mm; replaces a held stream and file.
  Q_INVOKABLE void prepareTestLin();
  void shutdown();
  // GUI-thread runners supply the current controller program and RSI exchange state.
  void attachPlc(DeviceRunner* plc, DeviceRunner* rsi = nullptr);
  // The recorder for sampled plans and executed sessions, attached once after construction.
  void attachRecorder(SessionRecorder* recorder);
  QString calibrationStartReason() const { return probeStartStatus(SessionKind::Calibration).text; }
  quint32 sampledScanId() const;
  StatusMessage scanStartStatus() const { return probeStartStatus(SessionKind::Scan); }
  QString scanStartReason() const { return scanStartStatus().text; }
  bool canStartCalibration() const { return calibrationStartReason().isEmpty(); }
  bool canStartScan() const { return scanStartReason().isEmpty(); }
  bool scanRunning() const { return m_run.scan(); }
  Q_INVOKABLE void startScan() { startProbe(SessionKind::Scan); }
  QVariantList scanFittedCentre() const { return m_scan.fittedCentre(); }
  QVariantList scanDisplacement() const { return m_scan.displacement(); }
  bool scanArchiveFailed() const { return m_scan.archiveFailed(); }
  Q_INVOKABLE bool reassignScan() { return !m_shuttingDown && m_scan.reassign(); }
  Q_INVOKABLE void discardScanResult() { m_scan.discard(); }
  Q_INVOKABLE void retryScanArchive() { if (!m_shuttingDown) m_scan.retryArchive(); }
  QString calibrationArchiveError() const { return m_candidate ? m_candidate->archiveError : QString{}; }
  Q_INVOKABLE void retryCalibrationArchive();
  Q_INVOKABLE void discardCalibrationArchive();
  bool calibrationRunning() const { return m_run.running(); }
  int calibrationDetected() const { return static_cast<int>(m_run.detections().size()); }
  int calibrationTouchCount() const;
  QString calibrationRunError() const { return m_run.statusError(); }
  Q_INVOKABLE void startCalibration() { startProbe(SessionKind::Calibration); }
  // This run's program is interrupted by the smartPAD STOP key and its message acknowledged.
  bool canResumeCalibration() const;
  // Continues the interrupted program 1 through the PLC.
  Q_INVOKABLE void resumeCalibration();
  // Status-bar line while this run's program is interrupted or resuming; empty otherwise.
  StatusMessage interruptionStatus() const;
  QString calibrationInterruption() const { return interruptionStatus().text; }

signals:
  void availabilityChanged();
  void preparingChanged();
  void preparedChanged();
  void errorChanged();
  void retireCorrections();
  // Install numbered Search profiles or stream zero with the job ID.
  void correctionsReady(const QVector<QVector<V6d>>& streams, const ProbeAttempt& job,
                        const QVector<ProbeSearchProfile>& profiles = {});
  void motionPermission(const ProbeAttempt& attempt, bool paused);
  void scanResultChanged();
  void calibrationRunChanged();
  void calibrationArchiveErrorChanged();
  // A capture failed, or its archived fit is now the saved last calibration.
  void calibrationRunFinished(const QString& error);

private:
  struct CalibrationCandidate
  {
    ProbeAttempt attempt;
    ProbeCalibrationFit fit;
    QJsonObject inputs; // Includes the sampled motion's full-precision sphere_radius_mm.
    QString archiveError;
  };
  QList<ProbeAttempt> m_failedArchives;
  void onCalibrationArchiveWritten(const RecordWriteResult& result);
  struct SampledJob
  {
    SessionJob record;
    QVector<QVector<V6d>> streams;
    QString summary;
    QVector<ProbeSearchProfile> profiles;
    static SampledJob testLin();
  };
  using SamplingResult = std::variant<SampledJob, QString>;

  struct ChamferSource
  {
    quint32 pathId;
    SceneMachiningData data;
    bool promote;
    SamplingResult sample(const QString& pathName) const;
  };

  static SamplingResult sampleProbe(const ProbeSamplingSource& source);

  void finishProbeMeasurements(const ProbeTouchMotion& motion);
  void onRunReleased();
  StatusMessage probeStartStatus(SessionKind kind) const;
  void startProbe(SessionKind kind);
  StatusMessage physicalRouteStatus() const;
  QString sourceError() const;
  StatusMessage chamferPathStatus(bool verifySource) const;
  void dispatchMachining();
  QString installedChamferReason() const;
  QString chamferJobError() const;
  StatusMessage replacementStatus() const;
  StatusMessage busyStatus() const;
  StatusMessage scanSamplingStatus() const;
  void onSourceChanged();
  void onControllerChanged();
  void invalidatePrepared(const QString& reason);
  bool beginPreparation(const QString& unavailable);
  void prepareScan(quint32 pathId);
  void startSampling();
  void endPreparation(const QString& error);
  void finishPreparation();
  QString publishSampling(SamplingResult result);
  // Drops the held table and job files; returns the text of failed removals, empty when none remain.
  QString clearPrepared();
  void setError(const QString& error);

  SceneModel* m_scene;
  SceneMachining* m_machining;
  SceneCalibration* m_calibration;
  SceneScan& m_scan;
  QTimer m_timer;
  QTimer m_installDeadline;
  std::future<SamplingResult> m_future;
  std::optional<ProbeSamplingSource> m_source;
  std::optional<ChamferSource> m_archive;
  StatusMessage m_chamferSample;
  QString m_summary;
  QString m_lastCalibrationRecord;
  QString m_pendingSamplingError;
  QString m_error;
  bool m_preparing = false;
  bool m_shuttingDown = false;
  SessionRecorder* m_recorder = nullptr;
  std::optional<CalibrationCandidate> m_candidate;
  ProbeRun m_run;
};
