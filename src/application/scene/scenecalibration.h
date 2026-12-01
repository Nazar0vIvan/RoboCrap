#pragma once

#include "sceneendgaugeplacement.h"
#include "scenescan.h"
#include "workspacecontroller.h"
#include "sceneendeffectors.h"
#include "sceneplayback.h"
#include "probesettingsio.h"

#include <QList>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <future>
#include <optional>

// Accepted probe model and its historical calibration centre.
struct PrimaryCentres
{
  QString source; // Optional provenance of the applied primary parameters.
  std::optional<V3d> ballCentre; // {F}, mm.
  std::optional<V3d> sphereCentre; // {B}, mm.
  std::optional<double> contactVertical; // mm, stylus down.
  std::optional<double> contactHorizontal; // mm, stylus horizontal.
  double referenceRadius = 12.5; // mm, nominal SPH25 radius for legacy calibration records.
  std::optional<ProbeSettingsIo::GaugeCalibration> gauge;
};

// The most recent successful calibration fit (ProbeCalibrationFit without its residual sets).
struct CalibrationSummary
{
  QString id;
  V3d ballCentre = V3d::Zero(); // {F}, mm.
  V3d sphereCentre = V3d::Zero(); // {B}, mm.
  V3d verificationSphereCentre = V3d::Zero(); // {B}, mm.
  double contactVertical = 0.0; // mm.
  double contactHorizontal = 0.0; // mm.
  double quantile95 = 0.0; // mm.
  double repeatability = 0.0; // mm.
  double smallestSingularValue = 0.0;
  int calibrationTouches = 0;
  int verificationTouches = 0;
  int setsOutsideBound = 0;
  int setCount = 0;
  double referenceRadius = 12.5;
  std::optional<ProbeSettingsIo::GaugeCalibration> gauge;
};

// Contents of ROBOCRAP_SETTINGS_DIR/probe_calibration.json.
struct ProbeSettings
{
  PrimaryCentres primary;
  std::optional<CalibrationSummary> last;
};

// Owns calibration settings, the accepted sphere placement and probe path generation.
class SceneCalibration : public QObject
{
  Q_OBJECT
  Q_PROPERTY(SceneObject* sphereScanTarget READ sphereScanTarget NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(QString error READ error NOTIFY errorChanged FINAL)
  // Read or write error of the probe settings file; empty after a successful write.
  Q_PROPERTY(QString settingsError READ settingsError NOTIFY settingsErrorChanged FINAL)
  // Rows {label, value} of the last successful calibration fit; empty without one.
  Q_PROPERTY(QVariantList lastCalibrationRows READ lastCalibrationRows NOTIFY lastCalibrationChanged FINAL)
  Q_PROPERTY(bool canGenerate READ canGenerate NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(QString unavailableReason READ unavailableReason NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(StatusMessage availabilityStatus READ availabilityStatus NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(bool calculating READ calculating NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(bool ownsPlayback READ ownsPlayback NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(bool canPlay READ canPlay NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(bool canPrepareScan READ canPrepareScan NOTIFY availabilityChanged FINAL)
public:
  SceneCalibration(WorkspaceController* workspace, SceneEndEffectors* effectors, ScenePlayback* playback);
  QString error() const { return m_error; }
  QString settingsError() const { return m_settingsError; }
  SceneScan& scan() { return m_scan; }
  const SceneEndGaugePlacement& placement() const { return m_placement; }
  StatusMessage gaugeStatus() const;
  QString gaugeUseError() const { return gaugeStatus().text; }
  QString savedPrimaryError(const QJsonObject& sampled) const;
  void restorePlacement();
  Q_INVOKABLE QVariantMap previewSphereFile(const QUrl& url);
  Q_INVOKABLE QString applySpherePlacement();
  Q_INVOKABLE void cancelSpherePlacement();
  Q_INVOKABLE QVariantMap openWorkpiece(quint32 target) { return geometryActive() ? m_placement.openWorkpiece(target) : QVariantMap{}; }
  Q_INVOKABLE QVariantMap selectWorkpieceCad(const QUrl& url) { return geometryActive() ? m_placement.selectWorkpieceCad(url) : QVariantMap{}; }
  Q_INVOKABLE QVariantMap previewGaugeFile(const QUrl& url) { return placementEditing() ? m_placement.preview(url) : QVariantMap{}; }
  Q_INVOKABLE QString applyGaugePlacement() { return placementEditing() ? m_placement.apply() : tr("Open a placement editor."); }
  Q_INVOKABLE void cancelGaugePlacement() { m_placement.cancel(); }
  void shutdown();
  bool applyScanObservations(quint32 target, const QJsonObject& document);
  QVariantList lastCalibrationRows() const;
  // Saves the archived fit under its actual folder name. A rejection leaves the prior result in place
  // and reports settingsError.
  QString recordCalibrationResult(const ProbeCalibrationFit& fit, const QString& id, const QString& jobId, double referenceRadius);
  // Makes the centres, contact distances and optional gauge radii of the last result primary, applies
  // the ball centre (A, B, C kept) and, in the submode, moves the sphere. False without a last
  // result or when the file cannot be written (settingsError).
  Q_INVOKABLE bool reassignPrimaryCentres();
  SceneObject* selectedObject() const
  {
    auto* object = m_workspace->selectedObject();
    return m_workspace->mode() == WorkspaceController::Measuring && m_workspace->acceptsObject(object) ? object : nullptr;
  }
  SceneObject* sphereScanTarget() const { return m_workspace->calibrationActive() ? m_scene->findObject(m_sphereId) : nullptr; }
  bool selectedCombined() const;
  bool previewActive() const { return m_playback->active(); }
  QJsonObject spherePlacement() const { return m_settingsDocument.value("spherePlacement").toObject(); }
  QString spherePlacementError(const QJsonObject& placement, std::optional<quint32> target = {}) const;
  bool ownsPlayback() const;
  bool canGenerate() const { return unavailableReason().isEmpty(); }
  StatusMessage availabilityStatus() const;
  QString unavailableReason() const { return availabilityStatus().text; }
  bool calculating() const { return m_calculation.valid(); }
  Q_INVOKABLE void generate(double searchFeed);
  Q_INVOKABLE void generateScan(quint32 jobId, int group, double searchFeed) { m_scan.generate(jobId, group, searchFeed); }
  bool canPlay() const;
  // Resumes the paused calibration playback or starts the calibration path from HOME.
  Q_INVOKABLE void dryRun();
  Q_INVOKABLE void playProbePath(quint32 pathId);
  bool canPrepareScan() const { return m_scan.preparationError().isEmpty(); }
  quint32 selectedScanId() const { return m_scan.selectedPath(); }
  QJsonObject scanProbeInputs() const;
  Q_INVOKABLE void prepareScan() { m_scan.prepare(); }
  // The generated calibration path, or null.
  const SceneTouchPath* path() const;

signals:
  void workpieceLocated(quint32 id);
  void workpiecePreviewChanged(const QVariantMap& preview);
  void scanGenerated(quint32 objectId);
  void combinedGenerated(quint32 objectId);
  void scanSamplingRequested(quint32 pathId);
  void errorChanged();
  // Also emitted for a repeated failure with the same text, so every failed write is reported.
  void settingsErrorChanged();
  // Emitted only by recordCalibrationResult, that is after a successful fit the reader accepts.
  void lastCalibrationChanged();
  void availabilityChanged();

private:
  friend class SceneScan; // Uses the shared generation worker and applied probe settings through their methods.
  bool geometryActive() const { return m_workspace->mode() == WorkspaceController::Measuring && !m_workspace->calibrationActive(); }
  bool placementEditing() const { return m_placement.editingExternal() ? geometryActive() : m_workspace->calibrationActive(); }
  StatusMessage scanInputStatus(bool forGeneration = false) const;
  double ballRadiusMm() const { return m_effectors->rubyBallDiameter() / 2.0; }
  ChamferRobotSetup robotSetup() const;
  void onPlacementCadLoaded(const QString& path);
  void changeWorkspace();
  void selectionChanged();
  const SceneSphere* sphere() const;
  void onObjectRemoved(quint32 id);
  void onPlaybackFailed(quint32 ownerId, const QString& error);
  QString acceptSpherePlacement(SceneSphere sphere, const QJsonObject& placement, const std::optional<PrimaryCentres>& primary = {});
  // A changed sphere, measuring TCP or robot model makes the calibration path invalid.
  void invalidatePath();
  void invalidateGeneration() { ++m_revision; }
  void invalidateProbeMotions();
  StatusMessage probeSetupStatus() const;
  void trackCalculation(std::future<ProbeTouchMotionResult> calculation);
  void finishCalculation();
  void onObjectAdded(SceneObject* object);
  void setError(const QString& error);
  // Saves X, Y, Z of a changed measuring TCP as the manual primary ball centre.
  void onMeasuringTcpChanged();
  // Replaces X, Y, Z of the measuring TCP by the ball centre; A, B, C stay.
  void applyBallCentre(const V3d& ball);
  void setSettingsError(const QString& error);
  // Compare and merge only the supplied settings members under the file lock.
  QString saveSettings(QJsonObject changes);

  SceneModel* m_scene;
  SceneEndEffectors* m_effectors;
  ScenePlayback* m_playback;
  WorkspaceController* m_workspace;
  SceneEndGaugePlacement m_placement;
  SceneScan m_scan;
  quint32 m_sphereId = 0;
  quint32 m_pathId = 0; // Combined sphere and gauge path.
  QList<quint32> m_hiddenIds; // Objects hidden on entry, shown again on exit.
  QString m_error;
  QString m_sphereError; // Sphere restoration or drawing error for calibration.
  QJsonObject m_settingsDocument; // Last observed values for per-member conflict detection.
  QJsonObject m_sphereDraft; // Observations and file provenance of the staged drawing.
  ProbeSettings m_settings; // Empty when the file is missing or invalid.
  QString m_settingsError;
  QString m_settingsReadError; // The start read's error; while set, nothing is written to the settings file.
  quint64 m_revision = 0; // Increased by invalidatePath.
  quint64 m_calculationRevision = 0;
  QTimer m_calculationTimer;
  std::future<ProbeTouchMotionResult> m_calculation;
};
