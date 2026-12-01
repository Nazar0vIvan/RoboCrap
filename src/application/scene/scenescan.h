#pragma once

#include "statusmessage.h"

#include "scenemodel.h"
#include "records/sessionfiles.h"

#include <QFileSystemWatcher>
#include <variant>

class SceneCalibration;
class ScenePlayback;
class SessionRecorder;
class ProbeRun;

struct ProbeSamplingSource
{
  SessionKind kind;
  std::shared_ptr<const ProbeTouchMotion> motion;
  quint32 scanPathId = 0;
  QJsonObject probeInputs;
  QJsonObject spherePlacement; // Accepted SPH25 input for combined Calibration.
  std::variant<QJsonObject, QString> compensationInputs() const;
};

class SceneScan final : public QObject
{
  Q_OBJECT

public:
  SceneScan(SceneCalibration* calibration, SceneModel* scene, ScenePlayback* playback);
  quint32 selectedPath() const;
  void generate(quint32 jobId, int group, double searchFeed);
  bool generating() const { return m_pending.has_value(); }
  void finishGeneration(ProbeTouchMotionResult result, bool current);
  void invalidatePending();
  void invalidatePaths();
  StatusMessage preparationStatus() const;
  QString preparationError() const { return preparationStatus().text; }
  void prepare();
  std::variant<ProbeSamplingSource, QString> samplingSource(quint32 pathId);
  QJsonObject samplingInputs(const RefineScanSource& source, QJsonObject inputs) const;
  QString sourceError(const ProbeSamplingSource& source) const;
  void releaseSampling();
  void attachRecorder(SessionRecorder* recorder, ProbeRun* run);
  void stopReviewNotifications();
  void finishMeasurements(const ProbeSamplingSource& source);
  bool holdsRunOrReview() const;
  bool reviewing() const { return m_candidate.has_value(); }
  bool resultArchived() const { return m_candidate && m_candidate->document.contains("session_folder"); }
  bool archiveFailed() const { return m_candidate && m_candidate->archiveFailed; }
  QVariantList displacement() const;
  QVariantList fittedCentre() const;
  void retryArchive();
  bool reassign();
  void discard();

signals:
  void availabilityChanged();
  void generated(quint32 id);
  void samplingRequested(quint32 id);
  void resultChanged();
  void diagnostic(const QString& error);

private:
  struct Candidate
  {
    ProbeAttempt attempt;
    ProbeSamplingSource probe;
    QJsonObject document;
    std::optional<M4d> fittedFrame; // Planar registration only.
    QString stale;
    bool archiveFailed = false;
  };
  QString pathError(const RefineScanSource& source, const ProbeTouchPlan& plan) const;
  QJsonObject finishPlanarMeasurements(const ProbeSamplingSource& source, const QVector<ProbeScanObservation>& rows);
  QJsonObject finishSphereMeasurements(const ProbeSamplingSource& source, const QVector<ProbeScanObservation>& rows);
  void checkCandidate();
  void onRunReleased();
  void onArchiveWritten(const RecordWriteResult& result);
  SceneCalibration* m_calibration;
  SceneModel* m_scene;
  ScenePlayback* m_playback;
  SessionRecorder* m_recorder = nullptr;
  ProbeRun* m_run = nullptr;
  std::optional<RefineScanSource> m_pending;
  QFileSystemWatcher m_scanCad;
  std::optional<Candidate> m_candidate;
};
