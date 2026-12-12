#include "scenecalibration.h"

#include "probesettingsio.h"

#include "geometry/spherefit.h"
#include "geometry/utils.h"
#include "viewport/assetpaths.h"

#include <QDebug>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QStringList>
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

QString fourDecimals(const QJsonValue& number)
{
  return QString::number(number.toDouble(), 'f', 4);
}

QString vectorText(const QJsonValue& vector)
{
  QStringList coordinates;
  for (const auto& coordinate : vector.toArray()) coordinates.append(fourDecimals(coordinate));
  return QStringLiteral("[%1]").arg(coordinates.join("; "));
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

bool validCalibration(const QJsonObject& applied)
{
  const auto id = applied.value("source").toString();
  const double radius = applied.value("referenceSphereRadiusMm").toDouble();
  if (id.trimmed().isEmpty() || id == "manual" || !vectorValue(applied.value("sphereCentreB"))
      || std::holds_alternative<QString>(scanCompensation(applied, radius, 1))) return false;
  if (!applied.contains("statistics")) return true;
  const auto stats = applied.value("statistics").toObject();
  const auto outside = countValue(stats, "setsOutsideBound");
  const auto sets = countValue(stats, "setCount");
  return outside && sets && *outside <= *sets && countValue(stats, "calibrationTouches")
      && countValue(stats, "verificationTouches") && vectorValue(stats.value("verificationSphereCentreB"))
      && positiveNumber(stats, "quantile95") && positiveNumber(stats, "repeatability")
      && positiveNumber(stats, "smallestSingularValue");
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
  return {SceneSphere{fit->center, *diameter / 2.0, fit->radius, compensatedRadius, fit->rms, std::move(points),
                      *strutDiameter / 2.0, *strutRecess}, {}};
}

} // namespace

QString SceneCalibration::stateError(const QJsonObject& state)
{
  const auto measuring = state.value("measuring").toObject();
  const auto applied = measuring.value("appliedCalibration");
  const auto angles = measuring.value("orientationAbcDeg");
  if (!vectorValue(measuring.value("ballCentreF")) || (!angles.isNull() && !vectorValue(angles))) return tr("Invalid measuring TCP.");
  if (!applied.isNull() && !validCalibration(applied.toObject()))
    return tr("Invalid measuring.appliedCalibration or its statistics.");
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
  connect(&m_placement, &SceneEndGaugePlacement::workpieceLocated, this, &SceneCalibration::workpieceLocated);
  connect(&m_placement, &SceneEndGaugePlacement::workpiecePreviewChanged, this, &SceneCalibration::workpiecePreviewChanged);
  connect(&m_placement, &SceneEndGaugePlacement::restoreFailed, this, &SceneCalibration::setError);
  connect(&m_placement, &SceneEndGaugePlacement::invalidated, this, &SceneCalibration::invalidatePath);
  connect(&m_placement, &SceneEndGaugePlacement::placementChanged, &m_scan, &SceneScan::placementChanged);
  connect(m_scene, &SceneModel::cadLoadFinished, this, &SceneCalibration::onPlacementCadLoaded);
  connect(&m_scan, &SceneScan::availabilityChanged, this, &SceneCalibration::availabilityChanged);
  connect(&m_scan, &SceneScan::generated, this, &SceneCalibration::scanGenerated);
  connect(m_scene, &SceneModel::objectRemoved, this, &SceneCalibration::onObjectRemoved);
  connect(m_scene, &SceneModel::objectAdded, this, &SceneCalibration::onObjectAdded);
  connect(effectors, &SceneEndEffectors::measuringTcpChanged, this, &SceneCalibration::onMeasuringTcpChanged);
  connect(effectors, &SceneEndEffectors::activeToolChanged, this, &SceneCalibration::selectionChanged);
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

QString SceneCalibration::sampledToolError(const ProbeSamplingSource& source) const
{
  const auto& tcp = m_effectors->measuringTcpFrame();
  if (!tcp || *tcp != source.motion->robot().flangeToTcp || source.probeInputs != scanProbeInputs())
    return tr("The measuring TCP or applied probe settings differ from the sampled setup.");
  return {};
}

QString SceneCalibration::applyScanObservations(quint32 target, const QJsonObject& document)
{
  if (!document.contains("sphere_centre_b_mm")) return m_placement.commit(target, document);
  auto placement = document.value("inputs").toObject().value("sphere_placement").toObject();
  const auto centre = vectorValue(document.value("sphere_centre_b_mm"));
  const QJsonObject scan{{"job_id", document.value("job_id")}, {"session_folder", document.value("session_folder")}};
  if (!centre || scan.value("job_id").toString().isEmpty() || scan.value("session_folder").toString().isEmpty())
    return tr("Sphere Reassign requires an archived fitted centre.");
  if (const auto error = spherePlacementError(placement, target); !error.isEmpty()) return error;
  placement.insert("centre", QJsonObject{{"source", "scan"}, {"centerB", vectorArray(*centre)}});
  placement.insert("scanEvidence", scan);
  SceneSphere candidate = *sphere();
  candidate.center = *centre;
  return acceptSpherePlacement(candidate, placement);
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
  const auto measuring = m_scene->section("measuring");
  auto primary = measuring.value("appliedCalibration").toObject();
  primary.remove("statistics");
  primary.insert("ballCentreF", measuring.value("ballCentreF"));
  return {{"primary", primary}, {"settings_error", QString{}},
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
                                               QJsonObject measuringChanges)
{
  candidate.placement = placement.value("scanEvidence").isObject() ? SceneSphere::ScanQualified
      : placement.value("centre").toObject().value("source") == "calibration" ? SceneSphere::CalibrationOnly
      : SceneSphere::JogFit;
  const bool placementChanged = placement != spherePlacement();
  const auto* previous = sphere();
  const bool moved = !previous || previous->center != candidate.center || previous->radius != candidate.radius
      || previous->strutRadius != candidate.strutRadius || previous->strutRecess != candidate.strutRecess;
  const auto stageError = m_scene->stagePlacement(m_sphereId, std::move(candidate), false);
  QJsonObject changes;
  if (placementChanged) changes.insert("sphere", placement);
  const auto previousMeasuring = m_scene->section("measuring");
  if (!measuringChanges.isEmpty()) {
    auto measuring = previousMeasuring;
    for (auto it = measuringChanges.begin(); it != measuringChanges.end(); ++it) measuring.insert(it.key(), it.value());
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
  if (!measuringChanges.isEmpty() && previousMeasuring.value("ballCentreF") != measuringChanges.value("ballCentreF")) {
    m_effectors->loadMeasuringTcp(); // The TCP notification invalidates all probe motion.
  } else {
    if (!measuringChanges.isEmpty()) emit lastCalibrationChanged();
    if (moved) invalidateProbeMotions();
    else if (placementChanged) {
      m_scene->removeObjects(m_scene->refinePathIds(m_sphereId));
      invalidatePath();
    }
  }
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
  if (m_shuttingDown) return {tr("Application is closing.")};
  if (m_scan.holdsRunOrReview() || m_review) return {tr("Finish the probe run and result review first."), Status::Guidance};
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
  return measuredFixtureStatus();
}

StatusMessage SceneCalibration::measuredFixtureStatus() const
{
  if (!m_sphereError.isEmpty()) return {m_sphereError, Status::Error};
  if (!sphere() || !spherePlacement().value("scanEvidence").isObject())
    return {tr("Combined Calibration requires a Precise SPH25 placement from Sphere Scan."), Status::Guidance};
  const auto* gauge = m_placement.mount(m_placement.objectId());
  if (!gauge || !gauge->refined)
    return {tr("Combined Calibration requires a Precise EG22 placement from Planar Scan."), Status::Guidance};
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
  setError({});
  return true;
}

void SceneCalibration::trackCalculation(std::future<ProbeTouchMotionResult> calculation)
{
  m_submittedAction = m_workspace->selectionAction();
  m_submittedPath = !m_scan.generating() && selectedCombined() ? m_pathId : 0;
  m_inputsChanged = false;
  m_calculation = std::move(calculation);
  m_calculationTimer.start();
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
  } else if (const auto status = measuredFixtureStatus(); !status.text.isEmpty()) {
    setError(status.text);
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
  emit lastCalibrationChanged();
  invalidateGeneration();
  m_scan.invalidatePaths(true);
  invalidatePath();
}

// Four decimals like the Properties panel.
QVariantList SceneCalibration::calibrationRows(const QJsonObject& measuring)
{
  const auto applied = measuring.value("appliedCalibration").toObject();
  const auto stats = applied.value("statistics").toObject();
  if (stats.isEmpty()) return {};
  QVariantList rows{
    resultRow(tr("Ball centre in {F}, mm"), vectorText(measuring.value("ballCentreF"))),
    resultRow(tr("Sphere centre in {B}, mm"), vectorText(applied.value("sphereCentreB"))),
    resultRow(tr("Contact distance, stylus down, mm"), fourDecimals(applied.value("contactVertical"))),
    resultRow(tr("Contact distance, stylus horizontal, mm"), fourDecimals(applied.value("contactHorizontal")))};
  QString touchLabel = tr("Touches (calibration / verification)");
  QString touches = QStringLiteral("%1 / %2").arg(stats.value("calibrationTouches").toInt())
                                            .arg(stats.value("verificationTouches").toInt());
  if (const auto gauge = applied.value("gauge").toObject(); !gauge.isEmpty()) {
    rows.append(resultRow(tr("Effective radius G1, mm"), fourDecimals(gauge.value("radiusG1Mm"))));
    rows.append(resultRow(tr("Effective radius G2, mm"), fourDecimals(gauge.value("radiusG2Mm"))));
    const auto length = QString::number(gauge.value("referenceLengthMm").toDouble(), 'g', 15);
    rows.append(resultRow(tr("Gauge reference"), tr("EG22, %1 mm %2").arg(length, gauge.value("reference").toString())));
    touchLabel = tr("Touches (calibration / verification / gauge)");
    touches += QStringLiteral(" / %1").arg(gauge.value("touches").toInteger());
  }
  rows.append(resultRow(tr("Quantile χ95, mm"), fourDecimals(stats.value("quantile95"))));
  rows.append(resultRow(tr("Repeatability s_rep, mm"), fourDecimals(stats.value("repeatability"))));
  rows.append(resultRow(tr("Sphere centre from verification, mm"), vectorText(stats.value("verificationSphereCentreB"))));
  rows.append(resultRow(tr("Smallest singular value"), fourDecimals(stats.value("smallestSingularValue"))));
  rows.append(resultRow(touchLabel, touches));
  const auto outside = tr("%1 of %2").arg(stats.value("setsOutsideBound").toInt()).arg(stats.value("setCount").toInt());
  rows.append(resultRow(tr("Model check: sets outside 3·s_rep/√m"), outside));
  return rows;
}

QVariantList SceneCalibration::lastCalibrationRows() const
{
  return calibrationRows(m_scene->section("measuring"));
}

QVariantList SceneCalibration::reviewRows() const
{
  return m_review ? calibrationRows(m_review->measuringChanges) : QVariantList{};
}

void SceneCalibration::discardCalibrationResult()
{
  if (!m_review) return;
  m_review.reset();
  setSettingsError({});
  emit reviewChanged();
  emit availabilityChanged();
}

QString SceneCalibration::recordCalibrationResult(const ProbeCalibrationFit& fit, const RecordWriteResult& archive,
                                                 const ProbeSamplingSource& source)
{
  const auto id = QFileInfo(archive.folder).fileName();
  const double referenceRadius = source.motion->plan().sphere->sphereRadius;
  GaugeCalibration gauge{fit.gauge.reference, archive.attempt.jobId};
  for (const auto& group : fit.gauge.groups) {
    if (group.group == 1) gauge.radiusG1 = group.gaugeEffectiveRadius;
    if (group.group == 2) gauge.radiusG2 = group.gaugeEffectiveRadius;
    gauge.touches += group.faceACount + group.faceBCount;
  }
  const QJsonObject stats{{"verificationSphereCentreB", vectorArray(fit.verificationSphereCentre)},
                          {"quantile95", fit.quantile95}, {"repeatability", fit.repeatability},
                          {"smallestSingularValue", fit.smallestSingularValue},
                          {"calibrationTouches", fit.calibrationTouches}, {"verificationTouches", fit.verificationTouches},
                          {"setsOutsideBound", setsOutsideBound(fit)}, {"setCount", fit.residualSets.size()}};
  const QJsonObject applied{{"source", id}, {"sphereCentreB", vectorArray(fit.sphereCentre)},
                            {"contactVertical", fit.contactVertical}, {"contactHorizontal", fit.contactHorizontal},
                            {"referenceSphereRadiusMm", referenceRadius}, {"gauge", gauge.object()}, {"statistics", stats}};
  if (fit.gauge.groups.size() != 2 || !fit.ballCentre.allFinite() || !validCalibration(applied)) {
    setSettingsError(tr("Calibration archived in %1. Result not saved: invalid fit, EG22 radii or archive provenance.").arg(id));
    return m_settingsError;
  }
  const QJsonObject measuringChanges{{"ballCentreF", vectorArray(fit.ballCentre)}, {"appliedCalibration", applied}};
  m_review = CalibrationReview{measuringChanges, source};
  setSettingsError({});
  emit reviewChanged();
  emit availabilityChanged();
  return m_settingsError;
}

bool SceneCalibration::reassignPrimaryCentres()
{
  if (m_scene->ownsInput(m_sphereId)) { setSettingsError(tr("The current robot attempt owns SPH25.")); return false; }
  const auto* current = sphere();
  if (!m_review || !current) {
    setSettingsError(tr("A saved calibration result and placed sphere are required."));
    return false;
  }
  const auto& sampled = m_review->source;
  auto placement = spherePlacement();
  QString reason = sampledToolError(sampled);
  if (reason.isEmpty() && placement != sampled.inputs.value("sphere_placement").toObject())
    reason = tr("The sampled SPH25 placement changed.");
  if (reason.isEmpty()) reason = gaugeUseError(sampled.motion->plan().gauge);
  if (!reason.isEmpty()) { setSettingsError(reason); return false; }
  const auto& measuring = m_review->measuringChanges;
  const auto applied = measuring.value("appliedCalibration").toObject();
  const auto centre = applied.value("sphereCentreB");
  placement.insert("centre", QJsonObject{{"source", "calibration"}, {"calibrationId", applied.value("source")}, {"centerB", centre}});
  SceneSphere candidate = *current;
  candidate.center = *vectorValue(centre);
  const auto error = acceptSpherePlacement(candidate, placement, measuring);
  if (!error.isEmpty()) setSettingsError(error);
  else discardCalibrationResult();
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
  m_shuttingDown = true;
  m_calculationTimer.stop();
  if (m_calculation.valid()) m_calculation.wait();
  m_calculation = {};
}
