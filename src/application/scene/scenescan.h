#pragma once

#include "statusmessage.h"

#include "scenemodel.h"
#include "records/sessionfiles.h"

#include <QFileSystemWatcher>
#include <QMap>
#include <variant>

class SceneCalibration;
class SessionRecorder;
class ProbeRun;

struct ProbeSamplingSource
{
  SessionKind kind;
  std::shared_ptr<const ProbeTouchMotion> motion;
  quint32 pathId = 0;
  QJsonObject probeInputs;
  QJsonObject inputs; // Accepted fixture or owner-bound Planar grid and compensation fields for the archive.
  std::variant<QJsonObject, QString> compensationInputs() const;
};

class SceneScan final : public QObject
{
  Q_OBJECT

public:
  SceneScan(SceneCalibration* calibration, SceneModel* scene);
  void generate(quint32 target, const QJsonObject& draft);
  bool generating() const { return m_pending.has_value(); }
  void finishGeneration(ProbeTouchMotionResult result, bool current);
  void invalidatePaths(bool updatedTcp = false);
  void placementChanged(quint32 target);
  StatusMessage routeStatus(const SceneTouchPath& path) const;
  std::variant<ProbeSamplingSource, QString> samplingSource(const SceneObject& object) const;
  bool watchSource(const RefineScanSource& source);
  QString sourceError(const ProbeSamplingSource& source) const;
  void attachRecorder(SessionRecorder* recorder, ProbeRun* run);
  void stopReviewNotifications();
  void finishMeasurements(const ProbeSamplingSource& source);
  bool holdsRunOrReview() const;
  bool reviewing() const { return m_candidate.has_value(); }
  bool resultArchived() const { return m_candidate && !m_candidate->folder.isEmpty(); }
  bool archiveFailed() const { return m_candidate && m_candidate->archiveFailed; }
  QVariantList displacement() const;
  QVariantList fittedCentre() const;
  QVariantList fittedFrame() const;
  QString targetName() const;
  void retryArchive();
  bool reassign();
  void discard();

signals:
  void availabilityChanged();
  void generated(quint32 id);
  void resultChanged();
  void diagnostic(const QString& error);

private:
  struct Candidate
  {
    ProbeAttempt attempt;
    ProbeSamplingSource probe;
    quint32 target;
    QString targetName;
    std::variant<SceneSphere, SceneWorkpiece> result;
    QString folder;
    bool archiveFailed = false;
  };
  QString pathError(quint32 target, const QJsonObject& spherePlacement, const ProbeTouchPlan& plan) const;
  QJsonObject finishPlanarMeasurements(const ProbeSamplingSource& source, const QVector<ProbeScanObservation>& rows);
  QJsonObject finishSphereMeasurements(const ProbeSamplingSource& source, const QVector<ProbeScanObservation>& rows);
  enum class Origin { Editor, Restore, UpdatedTcp };
  bool hasGaugeCalibration() const;
  void queuePlanar(quint32 target, Origin origin);
  void recalculateNext();
  QString startPlanar(RefineScanSource source, Origin origin);
  void cadChanged(const QString& path);
  void updateCadWatches();
  bool reviewReady() const;
  void onRunReleased();
  void onArchiveWritten(const RecordWriteResult& result);
  SceneCalibration* m_calibration;
  SceneModel* m_scene;
  SessionRecorder* m_recorder = nullptr;
  ProbeRun* m_run = nullptr;
  std::optional<RefineScanSource> m_pending;
  Origin m_origin = Origin::Editor;
  QMap<quint32, Origin> m_queue;
  QFileSystemWatcher m_scanCad;
  std::optional<Candidate> m_candidate;
};
