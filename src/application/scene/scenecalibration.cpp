#include "scenecalibration.h"

#include "geometry/spherefit.h"
#include "geometry/utils.h"
#include "viewport/assetpaths.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>

#include <chrono>
#include <cmath>
#include <limits>
#include <memory>
#include <optional>
#include <utility>

using namespace ProbeSettingsIo;
using RoboCrap3D::encodeSettingsPath;
using RoboCrap3D::resolveSettingsPath;

namespace {

const QString SettingsPath = QStringLiteral(ROBOCRAP_SETTINGS_DIR "/probe_calibration.json");

const QString SpherePath = QStringLiteral(ROBOCRAP_SETTINGS_DIR "/SPH25_rough.json");

struct ProbeSettingsResult
{
  ProbeSettings settings;
  QString error;
  QJsonObject document;
};

struct SphereFileResult
{
  std::optional<SceneSphere> sphere;
  QString error;
};

// A nonnegative integer.
std::optional<int> countValue(const QJsonObject& object, const QString& key)
{
  const double value = object.value(key).toDouble(-1.0);
  if (value < 0.0 || value > std::numeric_limits<int>::max() || value != std::floor(value)) return std::nullopt;
  return static_cast<int>(value);
}

QString vectorText(const V3d& value)
{
  return QStringLiteral("[%1; %2; %3]").arg(value.x(), 0, 'f', 4).arg(value.y(), 0, 'f', 4).arg(value.z(), 0, 'f', 4);
}

QVariantMap resultRow(const QString& label, const QString& value)
{
  return {{QStringLiteral("label"), label}, {QStringLiteral("value"), value}};
}

int setsOutsideBound(const ProbeCalibrationFit& fit)
{
  int count = 0;
  for (const ProbeResidualSet& set : fit.residualSets)
    if (std::abs(set.mean) > set.bound) ++count;
  return count;
}

// Sphere-only summaries predate the reference radius and the EG22 block.
std::optional<CalibrationSummary> calibrationSummary(const QJsonObject& object)
{
  const QString id = object.value(QStringLiteral("id")).toString();
  const auto ball = vectorValue(object.value(QStringLiteral("ballCentreF")));
  const auto sphere = vectorValue(object.value(QStringLiteral("sphereCentreB")));
  const auto verification = vectorValue(object.value(QStringLiteral("verificationSphereCentreB")));
  const auto vertical = positiveNumber(object, QStringLiteral("contactVertical"));
  const auto horizontal = positiveNumber(object, QStringLiteral("contactHorizontal"));
  const auto quantile = positiveNumber(object, QStringLiteral("quantile95"));
  const auto repeatability = positiveNumber(object, QStringLiteral("repeatability"));
  const auto singularValue = positiveNumber(object, QStringLiteral("smallestSingularValue"));
  const auto calibrationTouches = countValue(object, QStringLiteral("calibrationTouches"));
  const auto verificationTouches = countValue(object, QStringLiteral("verificationTouches"));
  const auto outside = countValue(object, QStringLiteral("setsOutsideBound"));
  const auto sets = countValue(object, QStringLiteral("setCount"));
  const double radius = object.value("referenceSphereRadiusMm").toDouble(12.5);
  const auto gauge = GaugeCalibration::read(object.value("gauge"), id);
  if ((object.contains("referenceSphereRadiusMm") && !positiveNumber(object, "referenceSphereRadiusMm"))
      || (object.contains("gauge") && (!gauge || !object.contains("referenceSphereRadiusMm")))
      || id.isEmpty() || !ball || !sphere || !verification || !vertical || !horizontal || !quantile || !repeatability
      || !singularValue || !calibrationTouches || !verificationTouches || !outside || !sets)
    return std::nullopt;
  return CalibrationSummary{id, *ball, *sphere, *verification, *vertical, *horizontal, *quantile, *repeatability,
                            *singularValue, *calibrationTouches, *verificationTouches, *outside, *sets, radius, gauge};
}

QJsonObject summaryObject(const CalibrationSummary& summary)
{
  QJsonObject result{{"referenceSphereRadiusMm", summary.referenceRadius}, {QStringLiteral("id"), summary.id},
          {QStringLiteral("ballCentreF"), vectorArray(summary.ballCentre)},
          {QStringLiteral("sphereCentreB"), vectorArray(summary.sphereCentre)},
          {QStringLiteral("verificationSphereCentreB"), vectorArray(summary.verificationSphereCentre)},
          {QStringLiteral("contactVertical"), summary.contactVertical},
          {QStringLiteral("contactHorizontal"), summary.contactHorizontal},
          {QStringLiteral("quantile95"), summary.quantile95},
          {QStringLiteral("repeatability"), summary.repeatability},
          {QStringLiteral("smallestSingularValue"), summary.smallestSingularValue},
          {QStringLiteral("calibrationTouches"), summary.calibrationTouches},
          {QStringLiteral("verificationTouches"), summary.verificationTouches},
          {QStringLiteral("setsOutsideBound"), summary.setsOutsideBound},
          {QStringLiteral("setCount"), summary.setCount}};
  if (summary.gauge) result.insert("gauge", summary.gauge->object());
  return result;
}

// Only the saved values; an absent key keeps its built-in default.
QJsonObject primaryObject(const PrimaryCentres& primary)
{
  QJsonObject result;
  if (!primary.source.isEmpty()) result.insert(QStringLiteral("source"), primary.source);
  if (primary.ballCentre) result.insert(QStringLiteral("ballCentreF"), vectorArray(*primary.ballCentre));
  if (primary.sphereCentre) result.insert(QStringLiteral("sphereCentreB"), vectorArray(*primary.sphereCentre));
  if (primary.contactVertical) result.insert(QStringLiteral("contactVertical"), *primary.contactVertical);
  if (primary.contactHorizontal) result.insert(QStringLiteral("contactHorizontal"), *primary.contactHorizontal);
  if (primary.contactVertical || primary.contactHorizontal) result.insert("referenceSphereRadiusMm", primary.referenceRadius);
  if (primary.gauge) result.insert("gauge", primary.gauge->object());
  return result;
}

ProbeSettingsResult readProbeSettings()
{
  if (!QFile::exists(SettingsPath)) return {};
  const QString prefix = SceneCalibration::tr("Probe settings file %1: ").arg(QDir::toNativeSeparators(SettingsPath));
  const auto [root, error] = readObjectFile(SettingsPath);
  if (!error.isEmpty()) return {{}, prefix + error};
  const int version = root.value(QStringLiteral("version")).toInt();
  if (version < 1 || version > 4)
    return {{}, prefix + SceneCalibration::tr("version must be 1, 2, 3 or 4.")};
  const QJsonValue primaryValue = root.value(QStringLiteral("primary"));
  const QJsonValue lastValue = root.value(QStringLiteral("lastCalibration"));
  if (!(primaryValue.isUndefined() || primaryValue.isObject()) || !(lastValue.isUndefined() || lastValue.isObject()))
    return {{}, prefix + SceneCalibration::tr("primary and lastCalibration must be objects.")};
  const QJsonObject primary = primaryValue.toObject();
  const auto ball = vectorValue(primary.value(QStringLiteral("ballCentreF")));
  const auto sphere = vectorValue(primary.value(QStringLiteral("sphereCentreB")));
  const auto vertical = positiveNumber(primary, QStringLiteral("contactVertical"));
  const auto horizontal = positiveNumber(primary, QStringLiteral("contactHorizontal"));
  if (primary.contains("referenceSphereRadiusMm") && !positiveNumber(primary, "referenceSphereRadiusMm"))
    return {{}, prefix + SceneCalibration::tr("referenceSphereRadiusMm must be finite and positive.")};
  if ((primary.contains(QStringLiteral("ballCentreF")) && !ball)
      || (primary.contains(QStringLiteral("sphereCentreB")) && !sphere)
      || (primary.contains(QStringLiteral("contactVertical")) && !vertical)
      || (primary.contains(QStringLiteral("contactHorizontal")) && !horizontal))
    return {{}, prefix + SceneCalibration::tr("primary ballCentreF and sphereCentreB need three finite numbers, "
                                              "contactVertical and contactHorizontal finite positive numbers.")};
  const auto source = primary.value("source").toString();
  const auto gauge = GaugeCalibration::read(primary.value("gauge"), source);
  if (primary.contains("gauge") && (!gauge
      || !ball || !sphere || !vertical || !horizontal || !primary.contains("referenceSphereRadiusMm")))
    return {{}, prefix + SceneCalibration::tr("Incomplete applied EG22 calibration or provenance.")};
  ProbeSettings settings{{source, ball, sphere, vertical, horizontal,
                          primary.value("referenceSphereRadiusMm").toDouble(12.5), gauge}, {}};
  if (version == 1 && (settings.primary.source.trimmed().isEmpty() || settings.primary.source == QStringLiteral("manual"))) {
    settings.primary.contactVertical.reset();
    settings.primary.contactHorizontal.reset();
  }
  if (lastValue.isObject()) {
    settings.last = calibrationSummary(lastValue.toObject());
    if (!settings.last)
      return {{}, prefix + SceneCalibration::tr("lastCalibration needs id, three centres, five finite positive "
                                                "numbers, four nonnegative integer counts and a complete EG22 block when present.")};
  }
  return {settings, {}, root};
}

// Parse either the original E6POS objects or version 2 BASE triples, also used for replay.
SphereFileResult fitSphereObservations(const QJsonObject& root)
{
  const int version = root.value("version").toInt();
  const double ballRadius = version == 1 ? 1.5 : root.value("ballRadiusMm").toDouble();
  if (version != 1 && (version != 2 || root.value("model") != "SPH25"
      || (root.value("source") != "measured" && root.value("source") != "synthetic") || !positiveFinite(ballRadius)))
    return {{}, SceneCalibration::tr("Expected SPH25 version 2, a measured or synthetic source, and a positive ball radius.")};
  const auto diameter = positiveNumber(root, QStringLiteral("sphereDiameter"));
  const auto strutDiameter = positiveNumber(root, QStringLiteral("strutDiameter"));
  const auto strutRecess = positiveNumber(root, QStringLiteral("strutRecess"));
  if (!diameter || !strutDiameter || !strutRecess)
    return {{}, SceneCalibration::tr("sphereDiameter, strutDiameter and strutRecess must be finite positive numbers.")};
  if (*strutRecess >= *diameter)
    return {{}, SceneCalibration::tr("strutRecess must be smaller than sphereDiameter.")};
  QList<V3d> points;
  const auto entries = root.value("roughPoints").toArray();
  for (const auto& entry : entries) {
    const auto point = version == 1 ? roughPoint(entry) : vectorValue(entry);
    if (!point) return {{}, SceneCalibration::tr("Each sphere observation needs three finite BASE coordinates in mm.")};
    points.append(*point);
  }
  if (points.size() < 4) return {{}, SceneCalibration::tr("At least four sphere observations are required.")};
  const auto fit = fitSphere(points);
  if (!fit)
    return {{}, SceneCalibration::tr("roughPoints do not determine a sphere (coplanar or degenerate).")};
  const double compensatedRadius = fit->radius - ballRadius;
  if (!(compensatedRadius > 0.0))
    return {{}, SceneCalibration::tr("the ball-center radius %1 mm does not exceed the ruby ball radius %2 mm.")
                    .arg(fit->radius, 0, 'f', 4).arg(ballRadius, 0, 'f', 4)};
  return {SceneSphere{fit->center, fit->center, *diameter / 2.0, fit->radius, compensatedRadius, fit->rms, points,
                      *strutDiameter / 2.0, *strutRecess}, {}};
}

} // namespace

SceneCalibration::SceneCalibration(WorkspaceController* workspace, SceneEndEffectors* effectors, ScenePlayback* playback)
  : m_scene(workspace->scene()), m_effectors(effectors), m_playback(playback), m_workspace(workspace),
    m_placement(m_scene), m_scan(this, m_scene, playback)
{
  connect(workspace, &WorkspaceController::measuringWorkspaceChanged, this, &SceneCalibration::changeWorkspace);
  connect(workspace, &WorkspaceController::selectionChanged, this, &SceneCalibration::selectionChanged);
  connect(workspace, &WorkspaceController::toolSelectedChanged, this, &SceneCalibration::selectionChanged);
  auto loaded = readProbeSettings();
  m_settings = std::move(loaded.settings);
  m_settingsDocument = std::move(loaded.document);
  m_settingsReadError = loaded.error;
  setSettingsError(loaded.error);
  // Applied before the save connection below, so the start load writes nothing.
  if (m_settings.primary.ballCentre) applyBallCentre(*m_settings.primary.ballCentre);
  connect(&m_placement, &SceneEndGaugePlacement::workpieceLocated, this, &SceneCalibration::workpieceLocated);
  connect(&m_placement, &SceneEndGaugePlacement::workpiecePreviewChanged, this, &SceneCalibration::workpiecePreviewChanged);
  connect(&m_placement, &SceneEndGaugePlacement::invalidated, this, &SceneCalibration::invalidatePath);
  connect(m_scene, &SceneModel::cadLoadFinished, this, &SceneCalibration::onPlacementCadLoaded);
  connect(&m_scan, &SceneScan::availabilityChanged, this, &SceneCalibration::availabilityChanged);
  connect(&m_scan, &SceneScan::generated, this, &SceneCalibration::scanGenerated);
  connect(&m_scan, &SceneScan::samplingRequested, this, &SceneCalibration::scanSamplingRequested);
  connect(m_scene, &SceneModel::objectRemoved, this, &SceneCalibration::onObjectRemoved);
  connect(m_scene, &SceneModel::objectAdded, this, &SceneCalibration::onObjectAdded);
  connect(effectors, &SceneEndEffectors::measuringTcpChanged, this, &SceneCalibration::invalidateProbeMotions);
  connect(effectors, &SceneEndEffectors::activeToolChanged, &m_scan, &SceneScan::invalidatePending);
  connect(effectors, &SceneEndEffectors::measuringBallCentreChanged, this, &SceneCalibration::onMeasuringTcpChanged);
  connect(playback, &ScenePlayback::robotModelChanged, this, &SceneCalibration::invalidateProbeMotions);
  connect(playback, &ScenePlayback::robotAvailabilityChanged, this, &SceneCalibration::availabilityChanged);
  connect(playback, &ScenePlayback::stateChanged, this, &SceneCalibration::availabilityChanged);
  connect(playback, &ScenePlayback::failed, this, &SceneCalibration::onPlaybackFailed);
  m_calculationTimer.setInterval(30);
  connect(&m_calculationTimer, &QTimer::timeout, this, &SceneCalibration::finishCalculation);
}

void SceneCalibration::selectionChanged()
{
  if (calculating()) invalidateGeneration();
  setError({});
  emit availabilityChanged();
}

void SceneCalibration::changeWorkspace()
{
  if (calculating()) invalidateGeneration();
  setError({});
  m_placement.cancel();
  cancelSpherePlacement();
  if (ownsPlayback()) m_playback->stop();
  if (m_workspace->calibrationActive() && !m_scan.holdsRunOrReview()) m_placement.reload();
  for (auto* object : m_scene->objectList()) onObjectAdded(object);
  emit availabilityChanged();
}

const SceneSphere* SceneCalibration::sphere() const
{
  const auto* object = m_scene->findObject(m_sphereId);
  return object ? object->sphere() : nullptr;
}

QString SceneCalibration::spherePlacementError(const QJsonObject& placement, std::optional<quint32> target) const
{
  if (!m_sphereError.isEmpty()) return m_sphereError;
  if (!sphere() || (target && m_sphereId != *target) || spherePlacement() != placement)
    return tr("The accepted SPH25 placement changed. Generate again.");
  const auto disk = readProbeSettings();
  if (!disk.error.isEmpty()) return disk.error;
  if (disk.document.value("spherePlacement") != placement)
    return tr("The accepted SPH25 placement changed on disk.");
  return {};
}

QString SceneCalibration::savedPrimaryError(const QJsonObject& sampled) const
{
  const auto settings = readProbeSettings();
  if (!settings.error.isEmpty()) return settings.error;
  if (primaryObject(settings.settings.primary) != sampled || primaryObject(m_settings.primary) != sampled)
    return tr("The applied primary differs from the sampled probe settings.");
  return {};
}

bool SceneCalibration::applyScanObservations(quint32 target, const QJsonObject& document)
{
  QString error;
  if (target == m_sphereId && sphere()) {
    const auto inputs = document.value("inputs").toObject();
    auto placement = spherePlacement();
    const auto centre = vectorValue(document.value("sphere_centre_b_mm"));
    const QJsonObject scan{{"job_id", document.value("job_id")}, {"session_folder", document.value("session_folder")}};
    if (!centre || scan.value("job_id").toString().isEmpty() || scan.value("session_folder").toString().isEmpty())
      error = tr("Sphere Reassign requires an archived fitted centre.");
    else if (inputs.value("sphere_placement") != placement || inputs.value("measuring_setup") != scanProbeInputs())
      error = tr("The sampled SPH25 placement or probe setup changed.");
    else {
      placement.remove("calibrationId");
      placement.insert("scan", scan);
      placement.insert("centerB", vectorArray(*centre));
      SceneSphere candidate = *sphere();
      candidate.center = *centre;
      error = acceptSpherePlacement(candidate, placement);
    }
  } else error = m_placement.commit(target, document, *this);
  setError(error);
  emit availabilityChanged();
  return error.isEmpty();
}

StatusMessage SceneCalibration::gaugeStatus() const
{
  const auto target = m_placement.objectId();
  if (const auto reason = m_placement.recordStatus(target); !reason.text.isEmpty()) return reason;
  return {m_scene->workpieceRevisionError(target, m_placement.mount(target)->modelSha256), Status::Error};
}

const SceneTouchPath* SceneCalibration::path() const
{
  const auto* object = m_scene->findObject(m_pathId);
  return object ? object->touchPath() : nullptr;
}

bool SceneCalibration::selectedCombined() const
{
  const auto* object = selectedObject();
  return object && object->objectId() == m_pathId;
}

bool SceneCalibration::ownsPlayback() const
{
  if (!m_playback->active()) return false;
  const auto* owner = m_scene->findObject(m_playback->ownerId());
  return owner && (owner->objectId() == m_pathId || owner->isRefineScan());
}

void SceneCalibration::onPlaybackFailed(quint32 ownerId, const QString& error)
{
  const auto* owner = m_scene->findObject(ownerId);
  if (owner && (ownerId == m_pathId || owner->isRefineScan())) setError(error);
}

bool SceneCalibration::canPlay() const
{
  return !m_scan.holdsRunOrReview() && !calculating() && m_playback->canPlay(ownsPlayback(), selectedCombined() || selectedScanId());
}

void SceneCalibration::dryRun()
{
  const auto* selected = selectedObject();
  playProbePath(m_playback->active() ? m_playback->ownerId() : selected ? selected->objectId() : 0);
}

void SceneCalibration::playProbePath(quint32 pathId)
{
  if (!canPlay() || (m_playback->active() ? pathId != m_playback->ownerId() : selectedObject()->objectId() != pathId)) {
    setError(tr("Select a generated probe path for Dry Run."));
    return;
  }
  setError({});
  if (m_playback->active()) { m_playback->resume(); return; }
  const auto& motion = m_scene->findObject(pathId)->touchPath()->motion;
  // Aliasing handle: points at the stored timed motion and keeps the path's motion alive.
  m_playback->start(std::shared_ptr<const TimedMotion>(motion, &motion->timed()), pathId);
}

StatusMessage SceneCalibration::scanInputStatus(bool forGeneration) const
{
  if (m_effectors->activeTool() != SceneEndEffectors::Measuring) return {tr("Select the measuring tool."), Status::Guidance};
  return forGeneration ? probeSetupStatus() : StatusMessage{};
}

QJsonObject SceneCalibration::scanProbeInputs() const
{
  return {{"primary", primaryObject(m_settings.primary)}, {"settings_error", m_settingsError},
          {"probe", m_effectors->measuringName()}, {"ball_radius_mm", ballRadiusMm()},
          {"stylus_length_mm", m_effectors->stylusLength()}};
}

void SceneCalibration::onPlacementCadLoaded(const QString& path)
{
  if (path != SceneWorkpiece::endGaugeCadPath()) return;
  const auto error = m_placement.reload();
  if (m_workspace->calibrationActive()) setError(error);
  emit availabilityChanged();
}

void SceneCalibration::restorePlacement()
{
  m_placement.restoreExternal();
  const auto gaugeError = m_placement.reload();
  const bool saved = m_settingsDocument.contains("spherePlacement");
  auto placement = m_settingsDocument.value("spherePlacement").toObject();
  if (!saved && QFile::exists(SpherePath)) {
    const auto [observations, error] = readObjectFile(SpherePath);
    m_sphereError = error;
    placement = {{"file", encodeSettingsPath(SpherePath)}, {"observations", observations}};
  }
  if ((saved || !placement.isEmpty()) && m_sphereError.isEmpty()) {
    auto fit = fitSphereObservations(placement.value("observations").toObject());
    m_sphereError = fit.error;
    if (fit.sphere && (placement.contains("scan") || placement.contains("calibrationId"))) {
      const auto scan = placement.value("scan").toObject();
      const bool validSource = placement.contains("scan")
          ? !placement.contains("calibrationId") && !scan.value("job_id").toString().isEmpty()
              && !scan.value("session_folder").toString().isEmpty()
          : !placement.value("calibrationId").toString().isEmpty();
      const auto centre = vectorValue(placement.value("centerB"));
      if (!centre || !validSource) m_sphereError = tr("Invalid accepted sphere centre or provenance.");
      else fit.sphere->center = *centre;
    }
    if (fit.sphere && m_sphereError.isEmpty())
      m_sphereError = acceptSpherePlacement(*fit.sphere, placement);
  }
  setError(gaugeError.isEmpty() ? m_sphereError : gaugeError);
}

QVariantMap SceneCalibration::previewSphereFile(const QUrl& url)
{
  m_sphereDraft = {};
  const auto restoreError = m_scene->restorePlacementDrawing(SceneSphere::PlacementKey);
  if (!restoreError.isEmpty()) return {{"error", restoreError}};
  if (!m_workspace->calibrationActive()) return {{"error", tr("Select Calibration to locate SPH25.")}};
  QJsonObject placement = m_settingsDocument.value("spherePlacement").toObject();
  const QString acceptedFile = resolveSettingsPath(placement.value("file").toString(SpherePath));
  const QString file = url.isEmpty() ? acceptedFile : resolveSettingsPath(url.toLocalFile());
  if (!url.isEmpty() || placement.isEmpty()) {
    const auto [observations, error] = readObjectFile(file);
    if (!error.isEmpty()) return {{"file", file}, {"error", error}};
    if (placement.value("observations") != observations || file != acceptedFile)
      placement = {{"file", encodeSettingsPath(file)}, {"observations", observations}};
  }
  placement.remove("calibrationId");
  placement.remove("scan");
  placement.remove("centerB");
  const auto observations = placement.value("observations").toObject();
  const auto fit = fitSphereObservations(observations);
  if (!fit.sphere) return {{"file", file}, {"error", fit.error}};
  const auto& candidate = *fit.sphere;
  const auto error = m_scene->stagePlacement(m_sphereId, candidate, true);
  if (!error.isEmpty()) return {{"file", file}, {"error", error}};
  m_sphereDraft = placement;
  return {{"file", file}, {"count", candidate.roughPoints.size()}, {"rms", candidate.rms},
          {"diameter", 2.0 * candidate.radius}, {"ballRadius", observations.value("ballRadiusMm").toDouble(1.5)}};
}

QString SceneCalibration::applySpherePlacement()
{
  const auto* staged = m_scene->stagedPlacement(SceneSphere::PlacementKey);
  if (!m_workspace->calibrationActive() || !staged || m_sphereDraft.isEmpty()) return tr("Select a valid rough measurements file.");
  return acceptSpherePlacement(*staged->sphere(), m_sphereDraft);
}

void SceneCalibration::cancelSpherePlacement()
{
  m_sphereDraft = {};
  if (const auto error = m_scene->restorePlacementDrawing(SceneSphere::PlacementKey); !error.isEmpty()) {
    m_sphereError = error;
    setError(error);
  }
}

QString SceneCalibration::acceptSpherePlacement(SceneSphere candidate, const QJsonObject& placement,
                                               const std::optional<PrimaryCentres>& primary)
{
  const bool placementChanged = placement != spherePlacement();
  const auto* previous = sphere();
  const bool moved = !previous || previous->center != candidate.center || previous->radius != candidate.radius
      || previous->strutRadius != candidate.strutRadius || previous->strutRecess != candidate.strutRecess;
  const auto stageError = m_scene->stagePlacement(m_sphereId, candidate, false);
  QJsonObject changes;
  if (placementChanged || primary || !m_sphereDraft.isEmpty())
    changes.insert("spherePlacement", placement);
  if (primary) changes.insert("primary", primaryObject(*primary));
  const auto error = stageError.isEmpty() && !changes.isEmpty() ? saveSettings(changes) : stageError;
  if (!error.isEmpty()) {
    const auto restoreError = m_scene->restorePlacementDrawing(SceneSphere::PlacementKey, !m_sphereDraft.isEmpty());
    if (!restoreError.isEmpty()) {
      m_sphereError = restoreError;
      return error + QLatin1Char('\n') + restoreError;
    }
    return error;
  }
  auto* accepted = m_scene->acceptStagedPlacement(SceneSphere::PlacementKey);
  m_sphereId = accepted->objectId();
  m_sphereDraft = {};
  m_sphereError.clear();
  if (primary) {
    m_settings.primary = *primary;
    applyBallCentre(*primary->ballCentre);
    setSettingsError({});
  }
  // Every current planar scan used this fixture for clearance, or was planned with it absent.
  if (moved || placementChanged) invalidateProbeMotions();
  setError({});
  emit availabilityChanged();
  return {};
}

void SceneCalibration::invalidateProbeMotions()
{
  m_scan.invalidatePaths();
  invalidatePath();
}

void SceneCalibration::invalidatePath()
{
  invalidateGeneration();
  m_scene->removeObjects({m_pathId});
  emit availabilityChanged();
}

void SceneCalibration::onObjectRemoved(quint32 id)
{
  m_hiddenIds.removeOne(id);
  if (id == m_sphereId) {
    cancelSpherePlacement();
    m_sphereId = 0;
    invalidateProbeMotions();
    return;
  } else if (id == m_pathId) m_pathId = 0;
  else return;
  emit availabilityChanged();
}

ChamferRobotSetup SceneCalibration::robotSetup() const
{
  return {*m_playback->robotModel(), *m_effectors->measuringTcpFrame(), {}};
}

StatusMessage SceneCalibration::probeSetupStatus() const
{
  if (m_scan.holdsRunOrReview()) return {tr("Finish the probe run and result review first."), Status::Guidance};
  if (calculating()) return {tr("Calculating trajectory…")};
  if (m_playback->active()) return {tr("Stop Dry Run before generating a trajectory."), Status::Guidance};
  if (!m_playback->robotModel() || !m_playback->robotAvailable()) return {tr("Robot preview is not ready."), Status::Error};
  if (!m_effectors->measuringTcpFrame()) return {tr("Apply the measuring TCP first."), Status::Guidance};
  return {};
}

StatusMessage SceneCalibration::availabilityStatus() const
{
  if (!m_workspace->calibrationActive() || m_workspace->toolSelected() || m_workspace->edgeSelected()
      || (!m_workspace->selectedObjectIds().isEmpty() && !selectedCombined()))
    return {tr("Clear the selection or select the combined Calibration Path."), Status::Guidance};
  if (const auto reason = probeSetupStatus(); !reason.text.isEmpty()) return reason;
  if (const auto reason = gaugeStatus(); !reason.text.isEmpty()) return reason;
  if (!m_sphereError.isEmpty()) return {m_sphereError, Status::Error};
  if (!m_scene->findObject(m_placement.objectId())) return {tr("Load the EG22 end gauge first."), Status::Guidance};
  if (!sphere()) return {tr("The calibration sphere is missing: check the sphere file."), Status::Error};
  return {};
}

void SceneCalibration::generate(double searchFeed)
{
  const QString reason = unavailableReason();
  if (!reason.isEmpty()) { setError(reason); return; }
  if (!positiveFinite(searchFeed)) { setError(tr("Search feed must be finite and greater than zero.")); return; }
  const double ballRadius = ballRadiusMm();
  auto plan = createProbeTouchPlan(sphere()->touchParameters(ballRadius));
  if (!plan.plan) { setError(plan.error); return; }
  plan.plan->searchFeedMmPerSecond = searchFeed;
  const auto& mount = *m_placement.mount(m_placement.objectId());
  auto gauge = createGaugeTouchPlan(mount.workpieceInBase, ballRadius);
  if (!gauge.plan) { setError(gauge.error); return; }
  plan.plan->passes.append(std::move(gauge.plan->passes));
  plan.plan->gauge = mount;
  auto robot = robotSetup();
  robot.timing.transferFeed = 15.0;
  robot.timing.transferAcceleration = 100.0;
  trackCalculation(std::async(std::launch::async, &ProbeTouchMotion::create, std::move(*plan.plan), std::move(robot)));
}

void SceneCalibration::trackCalculation(std::future<ProbeTouchMotionResult> calculation)
{
  m_calculationRevision = m_revision;
  m_calculation = std::move(calculation);
  setError({});
  m_calculationTimer.start();
  emit availabilityChanged();
}

void SceneCalibration::finishCalculation()
{
  if (m_calculation.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
  m_calculationTimer.stop();
  auto result = m_calculation.get();
  if (m_scan.generating()) {
    m_scan.finishGeneration(std::move(result), m_revision == m_calculationRevision);
    emit availabilityChanged();
    return;
  }
  if (m_revision != m_calculationRevision) {
    if (m_workspace->calibrationActive()) setError(tr("Calibration inputs changed. Generate again."));
    emit availabilityChanged();
    return;
  }
  if (result.motion)
    qInfo().noquote() << QStringLiteral("Probe calibration preparation: %1 calibration and %2 verification touches, %7 gauge touches, "
                                        "%3 points, %4 s movement, minimum transfer clearance %5 mm, "
                                        "minimum strut clearance %6 mm")
                             .arg(result.motion->plan().touchCount(ProbeTouchPurpose::Calibration))
                             .arg(result.motion->plan().touchCount(ProbeTouchPurpose::Verification))
                             .arg(result.motion->points().size())
                             .arg(result.motion->duration(), 0, 'g', 12)
                             .arg(result.motion->minimumTransferClearance(), 0, 'f', 4)
                             .arg(result.motion->minimumStrutClearance(), 0, 'f', 4)
                             .arg(result.motion->plan().touchCount(ProbeTouchPurpose::Gauge));
  else
    qInfo().noquote() << "Probe path preparation failed:" << result.error;
  if (!result.motion) {
    if (m_workspace->calibrationActive()) setError(result.error);
  } else if (auto* inserted = m_scene->addCalibrationObject(
               SceneTouchPath{std::make_shared<const ProbeTouchMotion>(std::move(*result.motion))},
               tr("Calibration path"))) {
    m_scene->removeObjects({m_pathId});
    m_pathId = inserted->objectId();
    emit combinedGenerated(m_pathId);
  } else setError(tr("Cannot insert the probe path: scene IDs or drawing installation failed."));
  emit availabilityChanged();
}

void SceneCalibration::onObjectAdded(SceneObject* object)
{
  const auto id = object->objectId();
  if (m_workspace->acceptsObject(object)) {
    if (m_hiddenIds.removeOne(id)) m_scene->setObjectVisible(object, true);
  } else if (object->visible()) {
    m_hiddenIds.append(id);
    m_scene->setObjectVisible(object, false);
  }
}

void SceneCalibration::setError(const QString& error)
{
  if (m_error == error) return;
  m_error = error;
  emit errorChanged();
}

void SceneCalibration::onMeasuringTcpChanged()
{
  const QList<double>& pose = m_effectors->measuringTcp();
  const V3d ball{pose[0], pose[1], pose[2]};
  // Reassign installs the matching fitted distances before applying the centre.
  if (m_settings.primary.ballCentre == ball) return;
  m_settings.primary.ballCentre = ball;
  m_settings.primary.source = QStringLiteral("manual");
  m_settings.primary.contactVertical.reset();
  m_settings.primary.contactHorizontal.reset();
  m_settings.primary.gauge.reset();
  setSettingsError(saveSettings({{"primary", primaryObject(m_settings.primary)}}));
}

void SceneCalibration::applyBallCentre(const V3d& ball)
{
  QList<double> pose = m_effectors->measuringTcp();
  pose[0] = ball.x();
  pose[1] = ball.y();
  pose[2] = ball.z();
  m_effectors->applyMeasuringTcp(pose); // Finite values (file check or fit) are accepted.
}

// Four decimals like the Properties panel.
QVariantList SceneCalibration::lastCalibrationRows() const
{
  if (!m_settings.last) return {};
  const CalibrationSummary& last = *m_settings.last;
  QVariantList rows{
    resultRow(tr("Ball centre in {F}, mm"), vectorText(last.ballCentre)),
    resultRow(tr("Sphere centre in {B}, mm"), vectorText(last.sphereCentre)),
    resultRow(tr("Contact distance, stylus down, mm"), QString::number(last.contactVertical, 'f', 4)),
    resultRow(tr("Contact distance, stylus horizontal, mm"), QString::number(last.contactHorizontal, 'f', 4))};
  QString touchLabel = tr("Touches (calibration / verification)");
  QString touches = QStringLiteral("%1 / %2").arg(last.calibrationTouches).arg(last.verificationTouches);
  if (last.gauge) {
    const auto& gauge = *last.gauge;
    rows.append(resultRow(tr("Effective radius G1, mm"), QString::number(gauge.radiusG1, 'f', 4)));
    rows.append(resultRow(tr("Effective radius G2, mm"), QString::number(gauge.radiusG2, 'f', 4)));
    rows.append(resultRow(tr("Gauge reference"), tr("EG22, %1 mm %2").arg(QString::number(gauge.reference.length, 'g', 15), gauge.reference.source)));
    touchLabel = tr("Touches (calibration / verification / gauge)");
    touches += QStringLiteral(" / %1").arg(gauge.touches);
  }
  rows.append(resultRow(tr("Quantile χ95, mm"), QString::number(last.quantile95, 'f', 4)));
  rows.append(resultRow(tr("Repeatability s_rep, mm"), QString::number(last.repeatability, 'f', 4)));
  rows.append(resultRow(tr("Sphere centre from verification, mm"), vectorText(last.verificationSphereCentre)));
  rows.append(resultRow(tr("Smallest singular value"), QString::number(last.smallestSingularValue, 'f', 4)));
  rows.append(resultRow(touchLabel, touches));
  rows.append(resultRow(tr("Model check: sets outside 3·s_rep/√m"), tr("%1 of %2").arg(last.setsOutsideBound).arg(last.setCount)));
  return rows;
}

QString SceneCalibration::recordCalibrationResult(const ProbeCalibrationFit& fit, const QString& id,
                                                 const QString& jobId, double referenceRadius)
{
  GaugeCalibration gauge{fit.gauge.reference, jobId};
  for (const auto& group : fit.gauge.groups) {
    if (group.group == 1) gauge.radiusG1 = group.gaugeEffectiveRadius;
    if (group.group == 2) gauge.radiusG2 = group.gaugeEffectiveRadius;
    gauge.touches += group.faceACount + group.faceBCount;
  }
  const CalibrationSummary summary{id, fit.ballCentre, fit.sphereCentre, fit.verificationSphereCentre,
                                   fit.contactVertical, fit.contactHorizontal, fit.quantile95, fit.repeatability,
                                   fit.smallestSingularValue, fit.calibrationTouches, fit.verificationTouches,
                                   setsOutsideBound(fit), static_cast<int>(fit.residualSets.size()), referenceRadius, gauge};
  // The reader's own check: a result that would make the next start reject the file is not kept.
  const auto document = summaryObject(summary);
  const QString error = fit.gauge.groups.size() == 2 && calibrationSummary(document) ? saveSettings({{"lastCalibration", document}})
      : tr("Invalid calibration fit, EG22 radii or archive provenance.");
  setSettingsError(error.isEmpty() ? QString{} : tr("Calibration archived in %1. Result not saved: %2").arg(id, error));
  if (!m_settingsError.isEmpty()) return m_settingsError;
  m_settings.last = summary;
  emit lastCalibrationChanged();
  return m_settingsError;
}

bool SceneCalibration::reassignPrimaryCentres()
{
  const auto* current = sphere();
  if (!m_settings.last || !current) {
    setSettingsError(tr("A saved calibration result and placed sphere are required."));
    return false;
  }
  const auto& last = *m_settings.last;
  auto placement = m_settingsDocument.value("spherePlacement").toObject();
  placement.remove("scan");
  placement.insert("calibrationId", last.id);
  placement.insert("centerB", vectorArray(last.sphereCentre));
  SceneSphere candidate = *current;
  candidate.center = last.sphereCentre;
  const PrimaryCentres primary{last.id, last.ballCentre, last.sphereCentre, last.contactVertical,
                               last.contactHorizontal, last.referenceRadius, last.gauge};
  const auto error = acceptSpherePlacement(candidate, placement, primary);
  if (!error.isEmpty()) setSettingsError(error);
  return error.isEmpty();
}

void SceneCalibration::setSettingsError(const QString& error)
{
  if (m_settingsError == error && error.isEmpty()) return;
  m_settingsError = error;
  if (!error.isEmpty()) qInfo().noquote() << "[ERROR]" << error;
  emit settingsErrorChanged();
}

QString SceneCalibration::saveSettings(QJsonObject changes)
{
  if (!m_settingsReadError.isEmpty()) return m_settingsReadError;
  if (!QDir().mkpath(QStringLiteral(ROBOCRAP_SETTINGS_DIR))) return tr("Cannot create the probe settings directory.");
  QLockFile lock(SettingsPath + QStringLiteral(".lock"));
  if (!lock.tryLock(0)) return tr("Cannot lock %1 for writing.").arg(SettingsPath);
  auto disk = readProbeSettings();
  if (!disk.error.isEmpty()) return disk.error;
  // Reassign checked the sampled placement and primary against these in-memory values before staging.
  // The per-member loop below also checks the old spherePlacement under this same lock.
  if (changes.value("spherePlacement").toObject().contains("scan")
      && primaryObject(disk.settings.primary) != primaryObject(m_settings.primary))
    return tr("The sampled primary changed on disk. Generate and sample again.");
  if (changes.contains("primary") && changes.contains("spherePlacement")
      && disk.document.value("lastCalibration") != m_settingsDocument.value("lastCalibration"))
    return tr("The calibration result changed on disk. Restart before reassigning.");
  if (disk.document.value("version") == 1 && disk.document.contains("primary") && !changes.contains("primary"))
    changes.insert("primary", primaryObject(disk.settings.primary));
  for (auto it = changes.begin(); it != changes.end(); ++it) {
    if (disk.document.value(it.key()) != m_settingsDocument.value(it.key()))
      return tr("The saved %1 changed on disk. Restart before applying.").arg(it.key());
    disk.document.insert(it.key(), it.value());
  }
  const int version = disk.document.value("version").toInt() == 4
      || disk.document.value("lastCalibration").toObject().contains("gauge")
      || disk.document.value("primary").toObject().contains("gauge") ? 4 : 3;
  disk.document.insert("version", version);
  if (const auto error = writeSettingsDocument(SettingsPath, disk.document); !error.isEmpty()) return error;
  for (auto it = changes.begin(); it != changes.end(); ++it) m_settingsDocument.insert(it.key(), it.value());
  m_settingsDocument.insert("version", version);
  return {};
}

void SceneCalibration::shutdown()
{
  m_calculationTimer.stop();
  if (m_calculation.valid()) m_calculation.wait();
  m_calculation = {};
}
