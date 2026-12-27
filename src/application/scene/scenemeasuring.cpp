#include "scenemeasuring.h"

#include "jsondocumentio.h"

#include "geometry/spherefit.h"
#include "geometry/utils.h"
#include "viewport/assetpaths.h"
#include "viewport/occcontroller.h"

#include <QDebug>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QStringList>

#include <chrono>
#include <cmath>
#include <exception>
#include <memory>
#include <optional>
#include <utility>

using namespace JsonDocumentIo;
using RoboCrap3D::encodeSettingsPath;
using RoboCrap3D::resolveSettingsPath;

namespace {

QString fourDecimals(const QJsonValue& number)
{
  const double value = number.toDouble();
  return QString::number(std::abs(value) < 0.00005 ? 0.0 : value, 'f', 4);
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

std::pair<std::optional<SceneSphere>, QString> sphereGeometry(const QJsonObject& placement)
{
  const auto radius = positiveNumber(placement, "radiusMm");
  const auto strut = positiveNumber(placement, "strutRadiusMm");
  const auto recess = positiveNumber(placement, "strutRecessMm");
  if (!radius || !strut || !recess || *recess >= 2.0 * *radius)
    return {std::nullopt, SceneMeasuring::tr("Invalid sphere or strut dimensions.")};
  SceneSphere value;
  value.radius = *radius;
  value.strutRadius = *strut;
  value.strutRecess = *recess;
  return {std::move(value), QString{}};
}

} // namespace

SceneMeasuring::SceneMeasuring(WorkspaceController* workspace, SceneEndEffectors* effectors, ScenePlayback* playback)
  : m_scene(workspace->scene()), m_effectors(effectors), m_playback(playback), m_workspace(workspace),
    m_placement(m_scene), m_scan(this, m_scene)
{
  connect(workspace, &WorkspaceController::measuringWorkspaceChanged, this, &SceneMeasuring::changeWorkspace);
  connect(workspace, &WorkspaceController::selectionChanged, this, &SceneMeasuring::selectionChanged);
  connect(workspace, &WorkspaceController::toolSelectedChanged, this, &SceneMeasuring::selectionChanged);
  connect(&m_placement, &SceneCadPlacement::workpieceLocated, this, &SceneMeasuring::workpieceLocated);
  connect(&m_placement, &SceneCadPlacement::workpiecePreviewChanged, this, &SceneMeasuring::workpiecePreviewChanged);
  connect(&m_placement, &SceneCadPlacement::restoreFailed, this, &SceneMeasuring::setError);
  connect(&m_placement, &SceneCadPlacement::invalidated, this, &SceneMeasuring::invalidatePath);
  connect(&m_placement, &SceneCadPlacement::placementChanged, &m_scan, &SceneScan::placementChanged);
  connect(m_scene, &SceneModel::cadLoadFinished, this, &SceneMeasuring::onPlacementCadLoaded);
  connect(&m_scan, &SceneScan::availabilityChanged, this, &SceneMeasuring::availabilityChanged);
  connect(&m_scan, &SceneScan::generatedPathSelected, this, &SceneMeasuring::generatedScanPathSelected);
  connect(m_scene, &SceneModel::objectRemoved, this, &SceneMeasuring::onObjectRemoved);
  connect(m_scene, &SceneModel::objectAdded, this, &SceneMeasuring::synchronizeVisibility);
  connect(m_scene, &SceneModel::objectVisibilityChanged, this, &SceneMeasuring::synchronizeVisibility);
  connect(effectors, &SceneEndEffectors::measuringTcpChanged, this, &SceneMeasuring::onMeasuringTcpChanged);
  connect(effectors, &SceneEndEffectors::activeToolChanged, this, &SceneMeasuring::selectionChanged);
  connect(playback, &ScenePlayback::robotModelChanged, this, &SceneMeasuring::invalidateProbeMotions);
  connect(playback, &ScenePlayback::robotAvailabilityChanged, this, &SceneMeasuring::availabilityChanged);
  connect(playback, &ScenePlayback::stateChanged, this, &SceneMeasuring::availabilityChanged);
  m_calculationTimer.setInterval(30);
  connect(&m_calculationTimer, &QTimer::timeout, this, &SceneMeasuring::finishCalculation);
}

void SceneMeasuring::selectionChanged()
{
  setError({});
  emit availabilityChanged();
}

void SceneMeasuring::changeWorkspace()
{
  setError({});
  m_placement.cancel();
  cancelSpherePlacement();
  if (ownsPlayback()) m_playback->stop();
  if (m_workspace->calibrationActive() && !m_scan.attemptActiveOrScanReviewPending()) m_placement.reload();
  for (auto* object : m_scene->objectList()) synchronizeVisibility(object);
  emit availabilityChanged();
}

const SceneSphere* SceneMeasuring::sphere() const
{
  const auto* object = m_scene->findObject(m_sphereId);
  return object ? object->sphere() : nullptr;
}

QString SceneMeasuring::spherePlacementError(const QJsonObject& placement, quint32 target) const
{
  if (!m_sphereError.isEmpty()) return m_sphereError;
  if (!sphere() || m_sphereId != target || spherePlacement() != placement)
    return tr("The accepted SPH25 placement changed. Generate again.");
  return {};
}

QString SceneMeasuring::sampledToolError(const ProbeSamplingSource& source) const
{
  const auto& tcp = m_effectors->measuringTcpFrame();
  if (!tcp || *tcp != source.motion->robot().flangeToTcp || source.probeInputs != probeSetupSnapshot())
    return tr("The measuring TCP or applied probe settings differ from the sampled setup.");
  return {};
}

QString SceneMeasuring::combinedSourceError(const ProbeSamplingSource& sampled) const
{
  if (const auto error = sampledToolError(sampled); !error.isEmpty()) return error;
  const auto id = quint32(sampled.inputs.value("target_scene_id").toInteger());
  if (const auto error = spherePlacementError(sampled.inputs.value("sphere_placement").toObject(), id); !error.isEmpty())
    return error;
  if (const auto status = measuredFixtureStatus(); !status.text.isEmpty()) return status.text;
  return gaugeUseError(sampled.motion->plan().cadMount);
}

StatusMessage SceneMeasuring::gaugeStatus() const
{
  const auto target = m_placement.endGaugeId();
  if (const auto reason = m_placement.recordStatus(target); !reason.text.isEmpty()) return reason;
  return {m_scene->cadBindingError(target, m_placement.mount(target)->modelSha256), Status::Error};
}

QString SceneMeasuring::gaugeUseError(const std::optional<CadMount>& held) const
{
  if (const auto status = gaugeStatus(); !status.text.isEmpty()) return status.text;
  if (!held || !(*held == *m_placement.mount(m_placement.endGaugeId())))
    return tr("The EG22 mounting differs from the calibration path. Generate again.");
  return {};
}

const SceneTouchPath* SceneMeasuring::combinedPath() const
{
  const auto* object = m_scene->findObject(m_pathId);
  return object ? object->touchPath() : nullptr;
}

bool SceneMeasuring::selectedCombined() const
{
  const auto* object = selectedObject();
  return object && object->objectId() == m_pathId;
}

bool SceneMeasuring::ownsPlayback() const
{
  if (!m_playback->active()) return false;
  const auto* owner = m_scene->findObject(m_playback->ownerId());
  return owner && (owner->objectId() == m_pathId || owner->isScanPath());
}

StatusMessage SceneMeasuring::scanInputStatus(bool forGeneration) const
{
  if (m_effectors->activeTool() != SceneEndEffectors::Measuring) return {tr("Select the measuring tool."), Status::Guidance};
  return forGeneration ? probeSetupStatus() : StatusMessage{};
}

QJsonObject SceneMeasuring::probeSetupSnapshot() const
{
  const auto measuring = m_scene->section("measuring");
  auto calibrationAndBallCentre = measuring.value("appliedCalibration").toObject();
  calibrationAndBallCentre.remove("statistics");
  calibrationAndBallCentre.insert("ballCentreF", measuring.value("ballCentreF"));
  return {{"calibration_and_ball_centre", calibrationAndBallCentre},
          {"probe", m_effectors->measuringName()}, {"ball_radius_mm", ballRadiusMm()},
          {"stylus_length_mm", m_effectors->stylusLength()}};
}

void SceneMeasuring::onPlacementCadLoaded(const QString& path)
{
  if (path != SceneCadOwner::endGaugeCadPath()) return;
  const auto error = m_placement.reload();
  if (m_workspace->calibrationActive()) setError(error);
  emit availabilityChanged();
}

QString SceneMeasuring::restorePlacement()
{
  const auto placement = spherePlacement();
  if (!placement.isEmpty()) {
    auto [input, error] = sphereGeometry(placement);
    if (!input) return error;
    if (placement.contains("centre")) {
      auto& value = *input;
      const auto centre = placement.value("centre").toObject();
      const auto source = centre.value("source");
      const auto center = vectorValue(centre.value("centerB"));
      const bool jog = source == "roughFit";
      const bool scanned = source == "scan" || source == "calibration";
      if (!center || (!jog && !scanned) || scanned != placement.contains("scanEvidence"))
        return tr("Invalid sphere.centre coordinates, source or Scan qualification.");
      value.center = *center;
      const auto measurements = placement.value(scanned ? "scanEvidence" : "roughInput").toObject();
      if (scanned) {
        value.scanFolder = measurements.value("session_folder").toString();
        if (value.scanFolder.trimmed().isEmpty())
          return tr("Missing sphere.scanEvidence.session_folder.");
      }
      auto points = pointList(measurements.value(scanned ? "observations" : "points"));
      if (!points) return scanned ? tr("Invalid sphere.scanEvidence.observations.")
                                  : tr("sphere.roughInput.points requires finite BASE XYZ triples.");
      value.points = std::move(*points);
      value.source = jog ? SceneSphere::JogFit : source == "scan" ? SceneSphere::Scan : SceneSphere::Calibration;
      if (value.hasFit()) {
        const auto radii = centre.value("ballCenterRadiiMm").toArray();
        value.rms = centre.value("fitRmsMm").toDouble(-1);
        if (radii.size() != (jog ? 1 : 2) || !positiveFinite(radii.at(0).toDouble())
            || (!jog && !positiveFinite(radii.at(1).toDouble())) || value.rms < 0 || !std::isfinite(value.rms))
          return tr("Invalid sphere.centre.ballCenterRadiiMm or fitRmsMm.");
        value.ballCenterRadius = radii.at(0).toDouble();
        if (jog) {
          const auto ball = positiveNumber(measurements, "ballRadiusMm");
          if (!ball) return tr("sphere.roughInput requires a positive ballRadiusMm.");
          value.compensatedRadius = value.ballCenterRadius - *ball;
          if (!positiveFinite(value.compensatedRadius)) return tr("Invalid compensated Rough sphere radius.");
        } else {
          value.ballCenterRadiusG2 = radii.at(1).toDouble();
          value.compensatedRadius = value.radius;
        }
      } else if (centre.contains("ballCenterRadiiMm") || centre.contains("fitRmsMm"))
        return tr("Unexpected fit for the accepted sphere centre.");

      error = m_scene->stagePlacement(0, std::move(value), false);
      if (!error.isEmpty()) return error;
      m_sphereId = m_scene->acceptStagedPlacement(SceneSphere::PlacementKey)->objectId();
    } else if (placement.contains("scanEvidence")) return tr("Unplaced sphere cannot have Scan evidence.");
  }
  if (const auto error = m_placement.restoreOwners(); !error.isEmpty()) return error;
  m_placement.reload();
  return {};
}

QVariantMap SceneMeasuring::previewSphereFile(const QUrl& url)
{
  if (m_scene->ownsInput(m_sphereId)) return {{"error", tr("The current robot attempt owns SPH25.")}};
  m_sphereDraft = {};
  const auto restoreError = m_scene->restorePlacementDrawing(SceneSphere::PlacementKey);
  if (!restoreError.isEmpty()) return {{"error", restoreError}};
  if (!m_workspace->calibrationActive()) return {{"error", tr("Select Calibration to locate SPH25.")}};
  m_spherePredecessor = spherePlacement();
  auto placement = m_spherePredecessor;
  auto rough = placement.value("roughInput").toObject();
  const auto file = resolveSettingsPath(url.isEmpty() ? rough.value("file").toString() : url.toLocalFile());
  if (!url.isEmpty()) {
    const auto [input, error] = readObjectFile(file);
    if (!error.isEmpty()) return {{"file", file}, {"error", error}};
    if (input.value("version") != 2 || input.value("source") != "measured" || input.value("model") != "SPH25"
        || (input.contains("workpieceId") && input.value("workpieceId") != SceneSphere::PlacementKey))
      return {{"file", file}, {"error", tr("Expected measured version 2 SPH25 observations.")}};
    rough = {{"file", encodeSettingsPath(file)}, {"points", input.value("roughPoints")},
             {"ballRadiusMm", input.value("ballRadiusMm")}};
    placement = {{"radiusMm", input.value("sphereDiameter").toDouble() / 2.0},
                 {"strutRadiusMm", input.value("strutDiameter").toDouble() / 2.0},
                 {"strutRecessMm", input.value("strutRecess")}, {"roughInput", rough}};
  }
  if (placement.isEmpty()) return {};
  auto [candidate, error] = sphereGeometry(placement);
  if (!candidate) return {{"file", file}, {"error", error}};
  const auto ball = positiveNumber(rough, "ballRadiusMm");
  if (rough.value("file").toString().trimmed().isEmpty() || !ball)
    return {{"file", file}, {"error", tr("sphere.roughInput requires a file and a positive ballRadiusMm.")}};
  auto points = pointList(rough.value("points"));
  if (!points) return {{"file", file}, {"error", tr("sphere.roughInput.points requires finite BASE XYZ triples.")}};
  const auto fit = fitSphere(*points);
  if (!fit) return {{"file", file}, {"error", tr("At least four noncoplanar sphere observations are required.")}};
  if (fit->radius <= *ball)
    return {{"file", file}, {"error", tr("The fitted radius must exceed the ruby ball radius.")}};
  candidate->points = std::move(*points);
  candidate->center = fit->center;
  candidate->ballCenterRadius = fit->radius;
  candidate->compensatedRadius = fit->radius - *ball;
  candidate->rms = fit->rms;
  error = m_scene->stagePlacement(m_sphereId, *candidate, true);
  if (!error.isEmpty()) return {{"file", file}, {"error", error}};
  placement.remove("scanEvidence");
  placement.insert("centre", QJsonObject{{"source", "roughFit"}, {"centerB", vectorArray(fit->center)},
                                         {"ballCenterRadiiMm", QJsonArray{fit->radius}}, {"fitRmsMm", fit->rms}});
  m_sphereDraft = std::move(placement);
  return {{"file", file}, {"count", candidate->points.size()}, {"rms", fit->rms},
          {"diameter", 2.0 * candidate->radius}, {"ballRadius", *ball}};
}

QString SceneMeasuring::applySpherePlacement()
{
  if (m_scene->ownsInput(m_sphereId)) return tr("The current robot attempt owns SPH25.");
  const auto* staged = m_scene->stagedPlacement(SceneSphere::PlacementKey);
  if (!m_workspace->calibrationActive() || !staged || m_sphereDraft.isEmpty()) return tr("Select a valid rough measurements file.");
  if (m_spherePredecessor != spherePlacement()) return tr("The sphere placement changed. Reopen Locate.");
  return acceptSpherePlacement(*staged->sphere(), m_sphereDraft);
}

void SceneMeasuring::cancelSpherePlacement()
{
  m_sphereDraft = {};
  m_spherePredecessor = {};
  m_sphereError = m_scene->restorePlacementDrawing(SceneSphere::PlacementKey);
  if (!m_sphereError.isEmpty()) setError(m_sphereError);
}

QString SceneMeasuring::acceptSpherePlacement(SceneSphere candidate, const QJsonObject& placement,
                                              QJsonObject measuringChanges)
{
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
  m_spherePredecessor = {};
  m_sphereError.clear();
  if (!measuringChanges.isEmpty() && previousMeasuring.value("ballCentreF") != measuringChanges.value("ballCentreF")) {
    m_effectors->acceptBallCentre(measuringChanges.value("ballCentreF").toArray()); // The TCP notification invalidates all probe motion.
  } else {
    if (!measuringChanges.isEmpty()) emit lastCalibrationChanged();
    if (moved) invalidateProbeMotions();
    else {
      if (placementChanged) m_scene->removeObjects(m_scene->scanPathIds(m_sphereId));
      if (placementChanged || !measuringChanges.isEmpty()) invalidatePath();
    }
  }
  setError({});
  emit availabilityChanged();
  return {};
}

void SceneMeasuring::invalidateProbeMotions()
{
  invalidateGeneration();
  m_scan.invalidatePaths();
  invalidatePath();
}

void SceneMeasuring::invalidatePath()
{
  if (!m_scan.generating()) invalidateGeneration();
  m_scene->removeObjects({m_pathId});
  emit availabilityChanged();
}

void SceneMeasuring::onObjectRemoved(quint32 id)
{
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

MotionRobotSetup SceneMeasuring::robotSetup() const
{
  return {*m_playback->robotModel(), *m_effectors->measuringTcpFrame(), {}};
}

StatusMessage SceneMeasuring::probeSetupStatus() const
{
  if (m_shuttingDown) return {tr("Application is closing.")};
  if (m_scan.attemptActiveOrScanReviewPending() || m_review) return {tr("Finish the probe run and result review first."), Status::Guidance};
  if (calculating()) return {tr("Calculating trajectory…")};
  if (m_playback->active()) return {tr("Stop Dry Run before generating a trajectory."), Status::Guidance};
  if (!m_playback->robotModel() || !m_playback->robotAvailable()) return {tr("Robot preview is not ready."), Status::Error};
  if (!m_effectors->measuringTcpFrame()) return {tr("Probe TCP orientation is unavailable."), Status::Guidance};
  return {};
}

StatusMessage SceneMeasuring::availabilityStatus() const
{
  if (!m_workspace->calibrationActive() || m_workspace->toolSelected() || m_workspace->edgeSelected()
      || (!m_workspace->selectedObjectIds().isEmpty() && !selectedCombined()))
    return {tr("Clear the selection or select the combined Calibration Path."), Status::Guidance};
  if (const auto reason = probeSetupStatus(); !reason.text.isEmpty()) return reason;
  if (const auto reason = gaugeStatus(); !reason.text.isEmpty()) return reason;
  return measuredFixtureStatus();
}

StatusMessage SceneMeasuring::measuredFixtureStatus() const
{
  if (!m_sphereError.isEmpty()) return {m_sphereError, Status::Error};
  if (!sphere() || sphere()->scanFolder.isEmpty())
    return {tr("Combined Calibration requires a Precise SPH25 placement from Sphere Scan."), Status::Guidance};
  const auto* gauge = m_placement.mount(m_placement.endGaugeId());
  if (!gauge || !gauge->precise())
    return {tr("Combined Calibration requires a Precise EG22 placement from Planar Scan."), Status::Guidance};
  return {};
}

void SceneMeasuring::generateCombinedCalibration(double searchFeed)
{
  const QString reason = unavailableReason();
  if (!reason.isEmpty()) { setError(reason); return; }
  if (!positiveFinite(searchFeed)) { setError(tr("Search feed must be finite and greater than zero.")); return; }
  const double ballRadius = ballRadiusMm();
  auto plan = createSphereTouchPlan(sphere()->touchParameters(ballRadius));
  if (!plan.plan) { setError(plan.error); return; }
  plan.plan->searchFeedMmPerSecond = searchFeed;
  const auto& mount = *m_placement.mount(m_placement.endGaugeId());
  auto gauge = createGaugeTouchPlan(mount.workpieceInBase, ballRadius);
  if (!gauge.plan) { setError(gauge.error); return; }
  plan.plan->passes.append(std::move(gauge.plan->passes));
  plan.plan->cadMount = mount;
  auto robot = robotSetup();
  robot.timing.transferFeed = 15.0;
  robot.timing.transferAcceleration = 100.0;
  startMotion(std::move(*plan.plan), std::move(robot));
}

bool SceneMeasuring::startMotion(ProbeTouchPlan plan, MotionRobotSetup robot)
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

void SceneMeasuring::trackCalculation(std::future<ProbeTouchMotionResult> calculation)
{
  m_submittedAction = m_workspace->selectionAction();
  m_submittedPath = !m_scan.generating() && selectedCombined() ? m_pathId : 0;
  m_inputsChanged = false;
  m_calculation = std::move(calculation);
  m_calculationTimer.start();
  emit availabilityChanged();
}

void SceneMeasuring::finishCalculation()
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

void SceneMeasuring::finishCombined(ProbeTouchMotionResult result)
{
  if (result.motion)
    qInfo().noquote() << QStringLiteral("Combined Calibration motion calculation: %1 calibration and %2 verification touches, %7 gauge touches, "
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
  } else if (const auto gaugeError = gaugeUseError(result.motion->plan().cadMount); !gaugeError.isEmpty()) {
    setError(gaugeError);
  } else if (auto* inserted = m_scene->addCombinedCalibrationPath(
               SceneTouchPath{std::make_shared<const ProbeTouchMotion>(std::move(*result.motion))},
               tr("Calibration path"))) {
    if (const auto* previous = m_scene->findObject(m_pathId)) m_scene->setObjectVisible(inserted, previous->visible());
    m_scene->removeObjects({m_pathId});
    m_pathId = inserted->objectId();
    if (selectGenerated(m_pathId)) emit generatedCombinedPathSelected(m_pathId);
  } else setError(tr("Cannot insert the probe path: scene IDs or drawing installation failed."));
}

void SceneMeasuring::synchronizeVisibility(SceneObject* object)
{
  if (auto* viewport = m_scene->viewport())
    viewport->setObjectVisible(object->objectId(), object->visible() && m_workspace->acceptsObject(object));
}

void SceneMeasuring::setError(const QString& error)
{
  if (error.isEmpty() && m_error.isEmpty()) return;
  m_error = error;
  emit errorChanged();
}

void SceneMeasuring::onMeasuringTcpChanged()
{
  emit lastCalibrationChanged();
  invalidateGeneration();
  m_scan.invalidatePaths(true);
  invalidatePath();
}

QVariantList SceneMeasuring::calibrationRows(const QJsonObject& measuring)
{
  const auto calibration = measuring.value("appliedCalibration");
  if (calibration.isNull()) return {};
  const auto applied = calibration.toObject();
  const auto source = applied.value("source").toString();
  const QString date = source.left(10) + ' ' + source.mid(11, 8).replace('-', ':');
  const auto gauge = applied.value("gauge").toObject();
  const auto stats = applied.value("statistics").toObject();
  const auto length = fourDecimals(gauge.value("referenceLengthMm"));
  const auto outside = tr("%1 of %2").arg(stats.value("setsOutsideBound").toInt()).arg(stats.value("setCount").toInt());
  return {
    resultRow(tr("Date"), date),
    resultRow(tr("Ball centre in {F}, mm"), vectorText(measuring.value("ballCentreF"))),
    resultRow(tr("Sphere centre in {B}, mm"), vectorText(applied.value("sphereCentreB"))),
    resultRow(tr("Effective radius G1, mm"), fourDecimals(gauge.value("radiusG1Mm"))),
    resultRow(tr("Effective radius G2, mm"), fourDecimals(gauge.value("radiusG2Mm"))),
    resultRow(tr("End Gauge reference"), tr("EG22, %1 mm %2").arg(length, gauge.value("reference").toString())),
    resultRow(tr("Quantile χ<sub>95</sub>, mm"), fourDecimals(stats.value("quantile95"))),
    resultRow(tr("Repeatability s<sub>rep</sub>, mm"), fourDecimals(stats.value("repeatability"))),
    resultRow(tr("Model check - sets outside bound"), outside)
  };
}

QVariantList SceneMeasuring::lastCalibrationRows() const
{
  return calibrationRows(m_scene->section("measuring"));
}

QVariantList SceneMeasuring::reviewRows() const
{
  return m_review ? calibrationRows(m_review->measuringChanges) : QVariantList{};
}

void SceneMeasuring::discardCalibrationResult()
{
  if (!m_review) return;
  m_review.reset();
  setCalibrationReviewError({});
  emit reviewChanged();
  emit availabilityChanged();
}

QString SceneMeasuring::recordCalibrationResult(QJsonObject changes, const RecordWriteResult& archive,
                                                const ProbeSamplingSource& source)
{
  const auto id = QFileInfo(archive.folder).fileName();
  if (id.trimmed().isEmpty()) {
    setCalibrationReviewError(tr("Missing calibration execution folder."));
    return m_calibrationReviewError;
  }
  auto applied = changes.value("appliedCalibration").toObject();
  applied.insert("source", id);
  changes.insert("appliedCalibration", applied);
  m_review = CalibrationReview{std::move(changes), source};
  setCalibrationReviewError({});
  emit reviewChanged();
  emit availabilityChanged();
  return m_calibrationReviewError;
}

bool SceneMeasuring::reassignCombinedCalibration()
{
  if (m_scene->ownsInput(m_sphereId)) { setCalibrationReviewError(tr("The current robot attempt owns SPH25.")); return false; }
  const auto* current = sphere();
  if (!m_review || !current) {
    setCalibrationReviewError(tr("A saved calibration result and placed sphere are required."));
    return false;
  }
  if (!m_sphereError.isEmpty()) cancelSpherePlacement();
  if (const auto reason = combinedSourceError(m_review->source); !reason.isEmpty()) {
    setCalibrationReviewError(reason);
    return false;
  }
  auto placement = spherePlacement();
  const auto& measuring = m_review->measuringChanges;
  const auto applied = measuring.value("appliedCalibration").toObject();
  const auto centre = applied.value("sphereCentreB");
  placement.insert("centre", QJsonObject{{"source", "calibration"}, {"centerB", centre}});
  SceneSphere candidate = *current;
  candidate.source = SceneSphere::Calibration;
  const auto xyz = centre.toArray();
  candidate.center = V3d{xyz.at(0).toDouble(), xyz.at(1).toDouble(), xyz.at(2).toDouble()};
  candidate.ballCenterRadius = candidate.ballCenterRadiusG2 = candidate.compensatedRadius = candidate.rms = 0.0;
  const auto error = acceptSpherePlacement(candidate, placement, measuring);
  if (!error.isEmpty()) setCalibrationReviewError(error);
  else discardCalibrationResult();
  return error.isEmpty();
}

void SceneMeasuring::setCalibrationReviewError(const QString& error)
{
  if (m_calibrationReviewError == error && error.isEmpty()) return;
  m_calibrationReviewError = error;
  if (!error.isEmpty()) qInfo().noquote() << "[ERROR]" << error;
  emit calibrationReviewErrorChanged();
}

void SceneMeasuring::shutdown()
{
  m_shuttingDown = true;
  m_calculationTimer.stop();
  if (m_calculation.valid()) m_calculation.wait();
  m_calculation = {};
}
