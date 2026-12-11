#include "scenecalibration.h"

#include "geometry/spherefit.h"
#include "geometry/utils.h"
#include "viewport/assetpaths.h"

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUuid>

#include <chrono>
#include <cmath>
#include <exception>
#include <limits>
#include <memory>
#include <optional>
#include <utility>

using namespace ProbeSettingsIo;
using RoboCrap3D::encodeSettingsPath;
using RoboCrap3D::resolveSettingsPath;

namespace {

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
      || !vertical || !horizontal || *vertical <= radius || *horizontal <= radius
      || (outside && sets && *outside > *sets) || id.isEmpty() || !ball || !sphere || !verification || !quantile || !repeatability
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

ProbeSettings probeSettings(const QJsonObject& measuring)
{
  const auto applied = measuring.value("appliedCalibration").toObject();
  const auto source = applied.value("source").toString(measuring.value("tcpSource").toString());
  PrimaryCentres primary{source, vectorValue(measuring.value("ballCentreF")), vectorValue(applied.value("sphereCentreB")),
                         positiveNumber(applied, "contactVertical"), positiveNumber(applied, "contactHorizontal"),
                         applied.value("referenceSphereRadiusMm").toDouble(), GaugeCalibration::read(applied.value("gauge"), source)};
  auto summary = applied.value("statistics").toObject();
  if (summary.isEmpty()) return {primary, {}};
  const auto fields = primaryObject(primary);
  for (auto it = fields.begin(); it != fields.end(); ++it) summary.insert(it.key(), it.value());
  summary.insert("id", source);
  return {primary, calibrationSummary(summary)};
}

// Parse either the original E6POS objects or version 2 BASE triples, also used for replay.
SphereFileResult fitSphereObservations(const QJsonObject& root)
{
  const int version = root.value("version").toInt();
  const double ballRadius = version == 1 ? 1.5 : root.value("ballRadiusMm").toDouble();
  if (root.value("source") != "measured" || (version != 1 && (version != 2 || root.value("model") != "SPH25" || !positiveFinite(ballRadius))))
    return {{}, SceneCalibration::tr("Expected SPH25 version 2, a measured source, and a positive ball radius.")};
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

QString SceneCalibration::stateError(const QJsonObject& state)
{
  const auto measuring = state.value("measuring").toObject();
  const auto settings = probeSettings(measuring);
  const auto& primary = settings.primary;
  const auto applied = measuring.value("appliedCalibration");
  const auto angles = measuring.value("orientationAbcDeg");
  if ((measuring.contains("tcpSource") && measuring.value("tcpSource").toString().trimmed().isEmpty()) || !primary.ballCentre || (!angles.isNull() && !vectorValue(angles))) return tr("Invalid measuring TCP.");
  if (!applied.isNull()) {
    const auto calibration = applied.toObject();
    if (calibration.value("source").toString().trimmed().isEmpty() || primary.source == "manual" || !primary.sphereCentre
        || !positiveNumber(calibration, "referenceSphereRadiusMm") || !primary.contactVertical || !primary.contactHorizontal
        || *primary.contactVertical <= primary.referenceRadius || *primary.contactHorizontal <= primary.referenceRadius
        || (calibration.contains("gauge") && !primary.gauge)
        || (calibration.contains("statistics") && (!settings.last || settings.last->setsOutsideBound > settings.last->setCount)))
      return tr("Invalid measuring.appliedCalibration or its statistics.");
  }
  const auto sphere = state.value("sphere").toObject();
  if (sphere.value("id") != SceneSphere::PlacementKey) return tr("Invalid sphere identity.");
  const bool placed = sphere.contains("roughInput");
  const auto input = sphere.value(placed ? "roughInput" : "firstUse");
  if (placed == sphere.contains("firstUse") || (!placed && (sphere.contains("centre") || sphere.contains("scanEvidence"))))
    return tr("Conflicting sphere placement and first-use inputs.");
  if (!placed && input.isNull()) return {};
  if (input.toObject().value("file").toString().trimmed().isEmpty()) return tr("Missing sphere observation reference.");
  const auto fit = fitSphereObservations(input.toObject().value("observations").toObject());
  if (!fit.error.isEmpty() || !placed) return fit.error;
  const auto centre = sphere.value("centre").toObject();
  const auto source = centre.value("source");
  const auto evidence = sphere.value("scanEvidence");
  if (!evidence.isNull()) {
    const auto scan = evidence.toObject();
    const auto id = scan.value("job_id").toString();
    if (!id.startsWith("scan_") || QUuid(id.mid(5)).isNull() || scan.value("session_folder").toString().trimmed().isEmpty())
      return tr("Invalid sphere scan evidence.");
  }
  if (source == "roughFit" && evidence.isNull() && !centre.contains("centerB") && !centre.contains("calibrationId")) return {};
  if (source == "calibration" && centre.value("calibrationId") == applied.toObject().value("source")
      && centre.value("centerB") != applied.toObject().value("sphereCentreB"))
    return tr("Sphere centre disagrees with its applied calibration.");
  if (vectorValue(centre.value("centerB")) && ((source == "scan" && evidence.isObject())
      || (source == "calibration" && !centre.value("calibrationId").toString().trimmed().isEmpty()))) return {};
  return tr("Invalid sphere centre or centre source.");
}

SceneCalibration::SceneCalibration(WorkspaceController* workspace, SceneEndEffectors* effectors, ScenePlayback* playback)
  : m_scene(workspace->scene()), m_effectors(effectors), m_playback(playback), m_workspace(workspace),
    m_placement(m_scene), m_scan(this, m_scene)
{
  connect(workspace, &WorkspaceController::measuringWorkspaceChanged, this, &SceneCalibration::changeWorkspace);
  connect(workspace, &WorkspaceController::selectionChanged, this, &SceneCalibration::selectionChanged);
  connect(workspace, &WorkspaceController::toolSelectedChanged, this, &SceneCalibration::selectionChanged);
  m_settings = probeSettings(m_scene->section("measuring"));
  connect(&m_placement, &SceneEndGaugePlacement::workpieceLocated, this, &SceneCalibration::workpieceLocated);
  connect(&m_placement, &SceneEndGaugePlacement::workpiecePreviewChanged, this, &SceneCalibration::workpiecePreviewChanged);
  connect(&m_placement, &SceneEndGaugePlacement::restoreFailed, this, &SceneCalibration::setError);
  connect(&m_placement, &SceneEndGaugePlacement::invalidated, this, &SceneCalibration::invalidatePath);
  connect(m_scene, &SceneModel::cadLoadFinished, this, &SceneCalibration::onPlacementCadLoaded);
  connect(&m_scan, &SceneScan::availabilityChanged, this, &SceneCalibration::availabilityChanged);
  connect(&m_scan, &SceneScan::generated, this, &SceneCalibration::scanGenerated);
  connect(m_scene, &SceneModel::objectRemoved, this, &SceneCalibration::onObjectRemoved);
  connect(m_scene, &SceneModel::objectAdded, this, &SceneCalibration::onObjectAdded);
  connect(effectors, &SceneEndEffectors::measuringTcpChanged, this, &SceneCalibration::invalidateProbeMotions);
  connect(effectors, &SceneEndEffectors::activeToolChanged, this, &SceneCalibration::selectionChanged);
  connect(effectors, &SceneEndEffectors::measuringBallCentreChanged, this, &SceneCalibration::onMeasuringTcpChanged);
  connect(playback, &ScenePlayback::robotModelChanged, this, &SceneCalibration::invalidateProbeMotions);
  connect(playback, &ScenePlayback::robotAvailabilityChanged, this, &SceneCalibration::availabilityChanged);
  connect(playback, &ScenePlayback::stateChanged, this, &SceneCalibration::availabilityChanged);
  m_calculationTimer.setInterval(30);
  connect(&m_calculationTimer, &QTimer::timeout, this, &SceneCalibration::finishCalculation);
}

void SceneCalibration::selectionChanged()
{
  setError({});
  emit availabilityChanged();
}

void SceneCalibration::changeWorkspace()
{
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
  return {};
}

QString SceneCalibration::savedPrimaryError(const QJsonObject& sampled) const
{
  if (primaryObject(m_settings.primary) != sampled)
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
      placement.insert("centre", QJsonObject{{"source", "scan"}, {"centerB", vectorArray(*centre)}});
      placement.insert("scanEvidence", scan);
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

QString SceneCalibration::gaugeUseError(const std::optional<ProbeGaugeMount>& held) const
{
  if (const auto status = gaugeStatus(); !status.text.isEmpty()) return status.text;
  if (!held || !(*held == *m_placement.mount(m_placement.objectId())))
    return tr("The EG22 mounting differs from the calibration path. Generate again.");
  return {};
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
  const auto placement = spherePlacement();
  if (placement.contains("roughInput")) {
    auto fit = fitSphereObservations(placement.value("roughInput").toObject().value("observations").toObject());
    m_sphereError = fit.error;
    if (fit.sphere) {
      if (auto centre = vectorValue(placement.value("centre").toObject().value("centerB"))) fit.sphere->center = *centre;
      m_sphereError = acceptSpherePlacement(*fit.sphere, placement);
    }
  }
  setError(gaugeError.isEmpty() ? m_sphereError : gaugeError);
}

QVariantMap SceneCalibration::previewSphereFile(const QUrl& url)
{
  if (m_scene->ownsInput(m_sphereId)) return {{"error", tr("The current robot attempt owns SPH25.")}};
  m_sphereDraft = {};
  const auto restoreError = m_scene->restorePlacementDrawing(SceneSphere::PlacementKey);
  if (!restoreError.isEmpty()) return {{"error", restoreError}};
  if (!m_workspace->calibrationActive()) return {{"error", tr("Select Calibration to locate SPH25.")}};
  const auto accepted = spherePlacement();
  auto input = accepted.value(accepted.contains("roughInput") ? "roughInput" : "firstUse").toObject();
  QString file = resolveSettingsPath(input.value("file").toString());
  if (!url.isEmpty()) {
    file = resolveSettingsPath(url.toLocalFile());
    const auto [observations, error] = readObjectFile(file);
    if (!error.isEmpty()) return {{"file", file}, {"error", error}};
    input = {{"file", encodeSettingsPath(file)}, {"observations", observations}};
  }
  const QJsonObject placement{{"id", SceneSphere::PlacementKey}, {"roughInput", input},
                              {"centre", QJsonObject{{"source", "roughFit"}}}, {"scanEvidence", QJsonValue::Null}};
  const auto observations = input.value("observations").toObject();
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
  if (m_scene->ownsInput(m_sphereId)) return tr("The current robot attempt owns SPH25.");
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
  if (placementChanged) changes.insert("sphere", placement);
  if (primary) {
    auto measuring = m_scene->section("measuring");
    auto applied = primaryObject(*primary);
    measuring.insert("ballCentreF", applied.take("ballCentreF"));
    measuring.insert("tcpSource", primary->source);
    auto statistics = summaryObject(*m_settings.last);
    for (const auto& key : applied.keys()) statistics.remove(key);
    statistics.remove("ballCentreF");
    statistics.remove("id");
    applied.insert("statistics", statistics);
    measuring.insert("appliedCalibration", applied);
    changes.insert("measuring", measuring);
  }
  const auto error = stageError.isEmpty() ? m_scene->commitSections(changes) : stageError;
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
    m_effectors->loadMeasuringTcp();
    setSettingsError({});
  }
  // Every current planar scan used this fixture for clearance, or was planned with it absent.
  if (moved || placementChanged || primary) invalidateProbeMotions();
  setError({});
  emit availabilityChanged();
  return {};
}

void SceneCalibration::invalidateProbeMotions()
{
  invalidateGeneration();
  m_scan.invalidatePaths();
  invalidatePath();
}

void SceneCalibration::invalidatePath()
{
  if (!m_scan.generating()) invalidateGeneration();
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
  } else if (id == m_pathId) {
    if (m_calculation.valid() && id == m_submittedPath) invalidateGeneration();
    m_pathId = 0;
  } else return;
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
  return measuredFixtureStatus();
}

StatusMessage SceneCalibration::measuredFixtureStatus() const
{
  const auto* gauge = m_placement.mount(m_placement.objectId());
  if (!gauge || gauge->source != QStringLiteral("measured")
      || gauge->workpieceId != ProbeGaugeMount::GaugeKey
      || spherePlacement().value("roughInput").toObject().value("observations").toObject().value("source") != "measured")
    return {tr("Calibration requires measured SPH25 and EG22 placements."), Status::Guidance};
  return {};
}

void SceneCalibration::generate(double searchFeed)
{
  const QString reason = unavailableReason();
  if (!reason.isEmpty()) { setError(reason); return; }
  if (!positiveFinite(searchFeed)) { setError(tr("Search feed must be finite and greater than zero.")); return; }
  if (const auto error = spherePlacementError(spherePlacement()); !error.isEmpty()) { setError(error); return; }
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
  startMotion(std::move(*plan.plan), std::move(robot));
}

bool SceneCalibration::startMotion(ProbeTouchPlan plan, ChamferRobotSetup robot)
{
  std::future<ProbeTouchMotionResult> calculation;
  try {
    calculation = std::async(std::launch::async, &ProbeTouchMotion::create, std::move(plan), std::move(robot));
  } catch (const std::exception& failure) {
    setError(tr("Cannot start Generate: %1").arg(QString::fromLocal8Bit(failure.what())));
    return false;
  }
  trackCalculation(std::move(calculation));
  return true;
}

void SceneCalibration::trackCalculation(std::future<ProbeTouchMotionResult> calculation)
{
  m_submittedAction = m_workspace->selectionAction();
  m_submittedPath = !m_scan.generating() && selectedCombined() ? m_pathId : 0;
  m_inputsChanged = false;
  m_calculation = std::move(calculation);
  m_calculationTimer.start();
  setError({});
  emit availabilityChanged();
}

void SceneCalibration::finishCalculation()
{
  if (!m_calculation.valid() || m_calculation.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
  ProbeTouchMotionResult result;
  try {
    result = m_calculation.get();
  } catch (const std::exception& failure) {
    result.error = QString::fromLocal8Bit(failure.what());
  }
  if (m_scan.generating()) m_scan.finishGeneration(std::move(result), !m_inputsChanged);
  else if (m_inputsChanged || !m_playback->robotAvailable()) setError(tr("Calibration inputs changed. Generate again."));
  else finishCombined(std::move(result));
  m_calculationTimer.stop();
  emit availabilityChanged();
}

void SceneCalibration::finishCombined(ProbeTouchMotionResult result)
{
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
    setError(result.error);
  } else if (const auto sphereError = spherePlacementError(spherePlacement()); !sphereError.isEmpty()) {
    setError(sphereError);
  } else if (const auto gaugeError = gaugeUseError(result.motion->plan().gauge); !gaugeError.isEmpty()) {
    setError(gaugeError);
  } else if (auto* inserted = m_scene->addCalibrationObject(
               SceneTouchPath{std::make_shared<const ProbeTouchMotion>(std::move(*result.motion))},
               tr("Calibration path"))) {
    m_scene->removeObjects({m_pathId});
    m_pathId = inserted->objectId();
    if (selectGenerated(m_pathId)) emit combinedGenerated(m_pathId);
  } else setError(tr("Cannot insert the probe path: scene IDs or drawing installation failed."));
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
  m_settings.primary = probeSettings(m_scene->section("measuring")).primary;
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

QString SceneCalibration::recordCalibrationResult(const ProbeCalibrationFit& fit, const RecordWriteResult& archive,
                                                 double referenceRadius)
{
  const auto id = QFileInfo(archive.folder).fileName();
  GaugeCalibration gauge{fit.gauge.reference, archive.attempt.jobId};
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
  const QString error = fit.gauge.groups.size() == 2 && calibrationSummary(document) ? QString{}
      : tr("Invalid calibration fit, EG22 radii or archive provenance.");
  setSettingsError(error.isEmpty() ? QString{} : tr("Calibration archived in %1. Result not saved: %2").arg(id, error));
  if (!m_settingsError.isEmpty()) return m_settingsError;
  m_settings.last = summary;
  emit lastCalibrationChanged();
  return m_settingsError;
}

bool SceneCalibration::reassignPrimaryCentres()
{
  if (m_scene->ownsInput(m_sphereId)) { setError(tr("The current robot attempt owns SPH25.")); return false; }
  const auto* current = sphere();
  if (!m_settings.last || !current) {
    setSettingsError(tr("A saved calibration result and placed sphere are required."));
    return false;
  }
  const auto& last = *m_settings.last;
  auto placement = spherePlacement();
  placement.insert("centre", QJsonObject{{"source", "calibration"}, {"calibrationId", last.id}, {"centerB", vectorArray(last.sphereCentre)}});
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

void SceneCalibration::shutdown()
{
  m_calculationTimer.stop();
  if (m_calculation.valid()) m_calculation.wait();
  m_calculation = {};
}
