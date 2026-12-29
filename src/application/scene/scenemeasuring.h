#pragma once

#include "scenecadplacement.h"
#include "scenescan.h"
#include "workspacecontroller.h"
#include "sceneendeffectors.h"
#include "sceneplayback.h"

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <future>
#include <optional>

// Coordinates fixture and workpiece placement, probe paths and Combined Calibration review.
class SceneMeasuring : public QObject
{
  Q_OBJECT
  Q_PROPERTY(SceneObject* sphereScanTarget READ sphereScanTarget NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(QString error READ error NOTIFY errorChanged FINAL)
  // Failure to prepare or apply the Combined Calibration review.
  Q_PROPERTY(QString calibrationReviewError READ calibrationReviewError NOTIFY calibrationReviewErrorChanged FINAL)
  // Properties shows only the applied calibration. The result window uses reviewRows.
  Q_PROPERTY(QVariantList lastCalibrationRows READ lastCalibrationRows NOTIFY lastCalibrationChanged FINAL)
  Q_PROPERTY(QVariantList reviewRows READ reviewRows NOTIFY reviewChanged FINAL)
  Q_PROPERTY(bool canGenerateCombinedCalibration READ canGenerateCombinedCalibration NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(StatusMessage availabilityStatus READ availabilityStatus NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(bool calculating READ calculating NOTIFY availabilityChanged FINAL)
public:
  SceneMeasuring(WorkspaceController* workspace, SceneEndEffectors* effectors, ScenePlayback* playback);
  QString error() const { return m_error; }
  QString calibrationReviewError() const { return m_calibrationReviewError; }
  SceneScan& scan() { return m_scan; }
  SceneCadPlacement& placement() { return m_placement; }
  const SceneCadPlacement& placement() const { return m_placement; }
  StatusMessage gaugeStatus() const;
  StatusMessage measuredFixtureStatus() const;
  QString gaugeUseError(const std::optional<CadMount>& held) const;
  QString restorePlacement();
  quint32 sphereId() const { return m_sphereId; }
  Q_INVOKABLE QVariantMap previewSphereFile(const QUrl& url);
  Q_INVOKABLE QString applySpherePlacement();
  Q_INVOKABLE void cancelSpherePlacement();
  Q_INVOKABLE QVariantMap openWorkpiece(quint32 target) { return geometryActive() ? m_placement.openWorkpiece(target) : QVariantMap{}; }
  Q_INVOKABLE QVariantMap selectWorkpieceCad(const QUrl& url) { return geometryActive() ? m_placement.selectWorkpieceCad(url) : QVariantMap{}; }
  Q_INVOKABLE void recoverWorkpieceCad(quint32 target, const QUrl& url) { setError(m_placement.recoverWorkpieceCad(target, url)); }
  Q_INVOKABLE QVariantMap previewThreePlaneFile(const QUrl& url) { return placementEditing() ? m_placement.preview(url) : QVariantMap{}; }
  Q_INVOKABLE QString applyThreePlanePlacement() { return placementEditing() ? m_placement.apply() : tr("Open a placement editor."); }
  Q_INVOKABLE void cancelThreePlanePlacement() { m_placement.cancel(); }
  void shutdown();
  QVariantList lastCalibrationRows() const;
  // Holds the archived fit for review under its actual folder name. A rejection keeps the previous result
  // and reports calibrationReviewError.
  QString recordCalibrationResult(QJsonObject changes, const RecordWriteResult& archive, const ProbeSamplingSource& source);
  QVariantList reviewRows() const;
  bool reviewingCalibration() const { return m_review.has_value(); }
  Q_INVOKABLE void discardCalibrationResult();
  // Commit only the archived review candidate, retaining measuring ABC and the sphere's scan evidence.
  Q_INVOKABLE bool reassignCombinedCalibration();
  SceneObject* selectedObject() const
  {
    auto* object = m_workspace->selectedObject();
    return m_workspace->mode() == WorkspaceController::Measuring && m_workspace->acceptsObject(object) ? object : nullptr;
  }
  SceneObject* sphereScanTarget() const { return m_workspace->calibrationActive() ? m_scene->findObject(m_sphereId) : nullptr; }
  bool selectedCombined() const;
  ScenePlayback& playback() const { return *m_playback; }
  QJsonObject spherePlacement() const { return m_scene->section("sphere"); }
  QString spherePlacementError(const QJsonObject& placement, quint32 target) const;
  bool ownsPlayback() const;
  bool canGenerateCombinedCalibration() const { return unavailableReason().isEmpty(); }
  StatusMessage availabilityStatus() const;
  QString unavailableReason() const { return availabilityStatus().text; }
  bool calculating() const { return m_calculationTimer.isActive(); }
  Q_INVOKABLE void generateCombinedCalibration(double searchFeed);
  Q_INVOKABLE void generateScan(quint32 target, const QJsonObject& draft) { m_scan.generate(target, draft); }
  QJsonObject probeSetupSnapshot() const;
  QString combinedSourceError(const ProbeSamplingSource& source) const;
  QString sampledToolError(const ProbeSamplingSource& source) const;
  // The generated Combined Calibration path, or null.
  const SceneTouchPath* combinedPath() const;

signals:
  void workpieceLocated(quint32 id);
  void workpiecePreviewChanged(const QVariantMap& preview);
  void generatedScanPathSelected(quint32 objectId);
  void generatedCombinedPathSelected(quint32 objectId);
  void errorChanged();
  // Also emitted for a repeated failure with the same text, so every failed write is reported.
  void calibrationReviewErrorChanged();
  void reviewChanged();
  void planarNotice(const StatusMessage& notice);
  void lastCalibrationChanged();
  void availabilityChanged();

private:
  friend class SceneScan; // Uses the shared generation worker and applied probe settings through their methods.
  bool geometryActive() const { return m_workspace->mode() == WorkspaceController::Measuring && !m_workspace->calibrationActive(); }
  bool placementEditing() const { return m_placement.editingWorkpiece() ? geometryActive() : m_workspace->calibrationActive(); }
  StatusMessage scanInputStatus(bool forGeneration = false) const;
  double ballRadiusMm() const { return m_effectors->rubyBallDiameter() / 2.0; }
  MotionRobotSetup robotSetup() const;
  void onPlacementCadLoaded(const QString& path);
  void changeWorkspace();
  void selectionChanged();
  const SceneSphere* sphere() const;
  void onObjectRemoved(quint32 id);
  QString acceptSpherePlacement(SceneSphere sphere, const QJsonObject& placement, QJsonObject measuringChanges = {});
  QString clearanceError() const { return m_sphereError; }
  static QVariantList calibrationRows(const QJsonObject& measuring);
  // A changed sphere, measuring TCP or robot model makes the calibration path invalid.
  void invalidatePath();
  void invalidateGeneration() { m_inputsChanged = true; }
  void invalidateProbeMotions();
  StatusMessage probeSetupStatus() const;
  void trackCalculation(std::future<ProbeTouchMotionResult> calculation);
  bool startMotion(ProbeTouchPlan plan, MotionRobotSetup robot);
  bool selectGenerated(quint32 id) { return m_workspace->selectGenerated(id, m_submittedAction); }
  void finishCalculation();
  void finishCombined(ProbeTouchMotionResult result);
  void synchronizeVisibility(SceneObject* object);
  void setError(const QString& error);
  void onMeasuringTcpChanged();
  void setCalibrationReviewError(const QString& error);

  SceneModel* m_scene;
  SceneEndEffectors* m_effectors;
  ScenePlayback* m_playback;
  WorkspaceController* m_workspace;
  SceneCadPlacement m_placement;
  SceneScan m_scan;
  quint32 m_sphereId = 0;
  quint32 m_pathId = 0; // Combined sphere and gauge path.
  QString m_error;
  QString m_sphereError; // Sphere restoration or drawing error for calibration.
  QJsonObject m_sphereDraft;
  QJsonObject m_spherePredecessor;
  struct CalibrationReview {
    QJsonObject measuringChanges;
    ProbeSamplingSource source;
  };
  std::optional<CalibrationReview> m_review;
  QString m_calibrationReviewError;
  bool m_inputsChanged = false;
  bool m_shuttingDown = false;
  quint64 m_submittedAction = 0;
  quint32 m_submittedPath = 0;
  QTimer m_calculationTimer;
  std::future<ProbeTouchMotionResult> m_calculation;
};
