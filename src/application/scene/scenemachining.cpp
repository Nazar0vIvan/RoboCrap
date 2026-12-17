#include "scenemachining.h"
#include "scenecadplacement.h"
#include "workspacecontroller.h"

#include "geometry/utils.h"
#include <utility>
#include <QDebug>
#include <QFileInfo>
#include <QSet>
#include <algorithm>
#include <chrono>
#include <exception>

SceneMachiningSettings SceneMachiningSettings::fromMotion(const ChamferMotion& motion)
{
  SceneMachiningSettings result;
  const auto& path = motion.parameters();
  const auto& timing = motion.robot().timing;
  result.chamferSize = path.chamferSize;
  result.chamferAngle = path.chamferAngleDegrees;
  result.stagingDistance = path.stagingDistance;
  result.flipAxis = path.flipAxis;
  if (path.native) {
    result.reverseTravel = path.native->reverseTravel;
    result.leadInMm = path.native->leadInMm;
    result.leadOutMm = path.native->leadOutMm;
  }
  result.leadInClearance = path.leadIn.clearance;
  result.leadOutClearance = path.leadOut.clearance;
  result.leadInSpanDeg = path.leadIn.spanDegrees;
  result.leadOutSpanDeg = path.leadOut.spanDegrees;
  result.machiningFeed = timing.machiningFeed;
  result.accelerationDistanceFraction = timing.accelerationDistanceFraction;
  result.transferFeed = timing.transferFeed;
  result.transferAcceleration = timing.transferAcceleration;
  result.cartesianAccelerationLimit = timing.cartesianAcceleration;
  result.ptpPreviewScale = timing.ptpPreviewScale;
  for (int i = 0; i < 6; ++i) {
    result.jointSpeed[i] = timing.jointSpeed[i];
    result.jointAcceleration[i] = timing.jointAcceleration[i];
  }
  return result;
}

ChamferPathParameters SceneMachiningSettings::applyTo(ChamferPathParameters parameters) const
{
  parameters.chamferSize = chamferSize;
  parameters.stagingDistance = stagingDistance;
  parameters.flipAxis = flipAxis;
  if (parameters.native) {
    parameters.native->reverseTravel = reverseTravel;
    parameters.native->leadInMm = leadInMm;
    parameters.native->leadOutMm = leadOutMm;
    return parameters;
  }
  parameters.chamferAngleDegrees = chamferAngle;
  parameters.leadIn.clearance = leadInClearance;
  parameters.leadOut.clearance = leadOutClearance;
  parameters.leadIn.spanDegrees = leadInSpanDeg;
  parameters.leadOut.spanDegrees = leadOutSpanDeg;
  return parameters;
}

std::optional<MotionTimingParameters> SceneMachiningSettings::timing() const
{
  if (jointSpeed.size() != 6 || jointAcceleration.size() != 6) return std::nullopt;
  MotionTimingParameters result;
  result.machiningFeed = machiningFeed;
  result.accelerationDistanceFraction = accelerationDistanceFraction;
  result.transferFeed = transferFeed;
  result.transferAcceleration = transferAcceleration;
  result.cartesianAcceleration = cartesianAccelerationLimit;
  result.ptpPreviewScale = ptpPreviewScale;
  for (int i = 0; i < 6; ++i) {
    result.jointSpeed[i] = jointSpeed[i];
    result.jointAcceleration[i] = jointAcceleration[i];
  }
  return result;
}

SceneMachining::SceneMachining(SceneModel* scene, SceneEndEffectors* effectors, ScenePlayback* playback)
  : m_scene(scene), m_effectors(effectors), m_playback(playback)
{
  connect(effectors, &SceneEndEffectors::spindleTcpChanged, this, &SceneMachining::robotSetupChanged);
  connect(scene, &SceneModel::objectRemoved, this, &SceneMachining::onObjectRemoved);
  connect(scene, &SceneModel::objectAdded, this, &SceneMachining::onObjectAdded);
  connect(scene, &SceneModel::cadLoadFinished, this, &SceneMachining::refreshCompatibility);
  connect(&m_sourceWatches, &QFileSystemWatcher::fileChanged, this, &SceneMachining::refreshCompatibility);
  connect(&m_sourceWatches, &QFileSystemWatcher::directoryChanged, this, &SceneMachining::refreshCompatibility);
  connect(scene, &SceneModel::objectVisibilityChanged, this, &SceneMachining::synchronizeDraftAxis);
  connect(this, &SceneMachining::settingsChanged, this, &SceneMachining::synchronizeDraftAxis);
  connect(this, &SceneMachining::inputChanged, this, &SceneMachining::synchronizeDraftAxis);
  connect(this, &SceneMachining::availabilityChanged, this, &SceneMachining::synchronizeDraftAxis);
  m_calculationTimer.setInterval(30);
  connect(&m_calculationTimer, &QTimer::timeout, this, &SceneMachining::finishCalculation);
  connect(playback, &ScenePlayback::stateChanged, this, &SceneMachining::availabilityChanged);
  connect(playback, &ScenePlayback::robotModelChanged, this, &SceneMachining::applyRobotModel);
  connect(playback, &ScenePlayback::robotAvailabilityChanged, this, &SceneMachining::refreshCompatibility);
}

void SceneMachining::attachPlacement(const SceneCadPlacement& placement, WorkspaceController* workspace)
{
  m_workspace = workspace;
  m_placement = &placement;
  connect(&placement, &SceneCadPlacement::invalidated, this, &SceneMachining::refreshCompatibility);
}

void SceneMachining::setSettings(const SceneMachiningSettings& settings)
{
  m_settings = settings;
  setError({});
  emit settingsChanged();
}

void SceneMachining::setInputId(quint32 id)
{
  setInput(id, {});
}

void SceneMachining::setInput(quint32 id, std::shared_ptr<const RoboCrap3D::DrawingEdge> edge)
{
  const auto* saved = machiningPath(id);
  if (saved) edge = saved->data().cadEdge;
  if (id == m_inputId && (saved || edge == m_edge)) return;
  closeEditor();
  m_inputId = id;
  m_edge = std::move(edge);
  updateSourceWatches();
  if (saved) {
    updateCompatibility(m_scene->findObject(id));
    setSettings(saved->settings());
  } else if (m_edge) {
    auto settings = m_settings;
    settings.flipAxis = false;
    settings.reverseTravel = false;
    setSettings(settings);
  } else if (const auto source = sourceParameters()) {
    // For intersection paths, prefer an outward axis toward negative scene X.
    auto settings = m_settings;
    settings.flipAxis = source->cylinderAxis.x() > 0.0;
    setSettings(settings);
  }
  setError({});
  emit inputChanged();
  emit availabilityChanged();
}

QString SceneMachining::cadEdgeLabel() const
{
  if (!m_edge) return {};
  const auto* object = m_scene->findObject(m_edge->target);
  return tr("%1 · Edge %2").arg(object ? object->name() : m_edge->workpieceId).arg(m_edge->index);
}

bool SceneMachining::hasGenerationInput() const
{
  if (!m_edge) return m_inputId != 0;
  const auto* mount = m_placement ? m_placement->mount(m_edge->target) : nullptr;
  return mount && mount->precise();
}

QString SceneMachining::placementError(quint32 target) const
{
  const auto* mount = m_placement ? m_placement->mount(target) : nullptr;
  if (!mount) return tr("The source workpiece was removed.");
  if (!mount->isWorkpiece() || !mount->precise())
    return tr("Machining requires a measured Precise placement for this workpiece.");
  return m_placement->recordError(target);
}

QString SceneMachining::admitEdge()
{
  if (const auto error = placementError(m_edge->target); !error.isEmpty()) return error;
  const auto* mount = m_placement->mount(m_edge->target);
  auto* viewport = m_scene->viewport();
  if (!viewport) return tr("Workpiece CAD is unavailable.");
  auto binding = m_edge;
  if (machiningPath(m_inputId) && binding->modelInBase != mount->workpieceInBase) {
    auto placed = std::make_shared<RoboCrap3D::DrawingEdge>(*binding);
    placed->modelInBase = mount->workpieceInBase;
    binding = std::move(placed);
  }
  auto result = viewport->chamferEdge(*binding);
  if (const auto* error = std::get_if<QString>(&result)) return *error;
  m_admitted = std::get<RoboCrap3D::ChamferEdgeSource>(std::move(result));
  m_edge = std::move(binding);
  return {};
}

bool SceneMachining::openEditor()
{
  if (calculating()) return false;
  if (m_originalSettings) return true;
  if (!m_inputId && !m_edge) return false;
  m_draftSourceError = m_edge ? admitEdge() : QString{};
  if (!m_draftSourceError.isEmpty() && !machiningPath(m_inputId)) {
    setError(m_draftSourceError);
    return false;
  }
  m_originalSettings = m_settings;
  setError({});
  emit availabilityChanged();
  return true;
}

void SceneMachining::closeEditor()
{
  if (!m_originalSettings) return;
  if (m_admitted) {
    m_admitted.reset();
    if (auto* viewport = m_scene->viewport()) viewport->setChamferPreview({});
  }
  setSettings(*std::exchange(m_originalSettings, std::nullopt));
  emit availabilityChanged();
}

std::optional<ChamferPathParameters> SceneMachining::sourceParameters() const
{
  if (m_edge) {
    if (!m_admitted) return std::nullopt;
    ChamferPathParameters parameters;
    parameters.native = NativePathParameters{m_admitted->edge, m_edge->modelInBase};
    return parameters;
  }
  const auto* object = m_scene->findObject(m_inputId);
  if (!object) return std::nullopt;
  if (const auto* motion = object->machiningPath()) return motion->parameters();
  const auto* edge = object->edge();
  if (!edge) return std::nullopt;
  const auto pair = m_scene->intersectionPair({edge->sources[0], edge->sources[1]});
  if (!pair) return std::nullopt;
  const auto* cylinder = (*pair)[1]->cylinder();
  ChamferPathParameters parameters;
  parameters.edge = edge->edge.ellipse();
  parameters.cylinderOrigin = toV3d(cylinder->origin());
  parameters.cylinderAxis = toV3d(cylinder->axis());
  return parameters;
}

StatusMessage SceneMachining::availabilityStatus() const
{
  if (m_scene->ownedPath()) return {tr("The current robot attempt owns the job."), Status::Guidance};
  if (calculating()) return {tr("Calculating trajectory…")};
  if (m_playback->active()) return {tr("Stop Dry Run before generating a trajectory."), Status::Guidance};
  if (!m_playback->robotModel() || !m_playback->robotAvailable()) return {tr("Robot preview is not ready."), Status::Error};
  if (!m_effectors->spindleTcpFrame()) return {tr("Apply the spindle TCP first."), Status::Guidance};
  if (m_originalSettings && !m_draftSourceError.isEmpty()) return {m_draftSourceError, Status::Error};
  if (m_edge && !m_admitted) return {tr("Open Generate Path to inspect the selected CAD edge."), Status::Guidance};
  if (!sourceParameters()) return {tr("Select an intersection edge with its source plane and cylinder, or a generated machining path."), Status::Guidance};
  return {};
}

void SceneMachining::synchronizeDraftAxis()
{
  std::optional<RoboCrap3D::DrawingAxis> axis;
  const auto* object = m_scene->findObject(m_inputId);
  if (m_edge) {
    emit draftAxisChanged({});
    if (m_admitted && m_draftSourceError.isEmpty()) updateEdgePreview();
    else if (m_admitted && m_scene->viewport()) m_scene->viewport()->setChamferPreview({});
    return;
  }
  const auto source = object && object->visible() ? sourceParameters() : std::nullopt;
  if (source) {
    V3d direction = source->cylinderAxis;
    const double norm = direction.stableNorm();
    if (direction.allFinite() && norm > GeomConst::Eps) {
      direction /= norm;
      if (m_settings.flipAxis) direction = -direction;
      axis = RoboCrap3D::DrawingAxis{source->edge.center, direction,
                                    std::clamp(source->edge.minorRadius, 5.0, 40.0)};
    }
  }
  emit draftAxisChanged(axis);
}

void SceneMachining::updateEdgePreview()
{
  const auto& edge = m_admitted->edge;
  const M4d middle = edge.curve->frame(0.5);
  const auto rotation = m_edge->modelInBase.topLeftCorner<3, 3>();
  const double length = std::clamp(0.3 * edge.lengthMm, 5.0, 40.0);
  const V3d origin = rotation * (middle.topRightCorner<3, 1>() + 0.2 * length * edge.outward())
      + m_edge->modelInBase.topRightCorner<3, 1>();
  m_scene->viewport()->setChamferPreview({m_edge,
      {origin, rotation * middle.col(0).head<3>() * (m_settings.reverseTravel ? -1.0 : 1.0), length},
      {origin, rotation * edge.axis() * (m_settings.flipAxis ? -1.0 : 1.0), length}});
}

QString SceneMachining::coverageError(const ChamferPath& path) const
{
  const auto& parameters = path.parameters();
  if (const auto error = m_admitted->trimError(parameters.chamferSize); !error.isEmpty()) return error;
  const M4d toNative = inverseRigidTransform(parameters.native->modelInBase);
  const M3d erInTcp = parameters.tcpInEr.topLeftCorner<3, 3>().transpose();
  for (const auto side : {ChamferPhase::LeadIn, ChamferPhase::LeadOut}) {
    const auto end = path.evaluatePhase(side, side == ChamferPhase::LeadIn ? 0.0 : 1.0);
    if (!end) return tr("Cannot evaluate the free lead endpoint.");
    const M4d tcp = toNative * end->tcp;
    const V3d outward = toNative.topLeftCorner<3, 3>() * -end->radialNormal;
    const V3d center = tcp.topRightCorner<3, 1>() + parameters.tcpDistanceFromErYAxisMm() * outward;
    const RoboCrap3D::DrawingCylinder band{center, tcp.topLeftCorner<3, 3>() * erInTcp.col(1),
        ChamferPathParameters::NominalRadiusMm, std::sqrt(2.0) * parameters.chamferSize};
    const auto error = m_admitted->stagingError(band, parameters.stagingDistance * outward);
    if (!error.isEmpty()) return chamferPhaseLabel(side) + ": " + error;
  }
  return {};
}

void SceneMachining::generate()
{
  if (calculating()) return;
  const QString reason = unavailableReason();
  if (!reason.isEmpty()) { setError(reason); return; }
  auto source = sourceParameters();
  const auto timing = m_settings.timing();
  if (!source || !timing) { setError(tr("Six joint speed and acceleration limits are required.")); return; }
  m_calculationPlacement = {};
  if (m_edge) {
    m_draftSourceError = edgeSourceError(*m_edge, {});
    if (!m_draftSourceError.isEmpty()) {
      setError(m_draftSourceError);
      emit availabilityChanged();
      return;
    }
    const auto* mount = m_placement->mount(m_edge->target);
    m_calculationPlacement = mount->placementRecord;
    m_calculationPlacement.insert("revision", mount->placementRevision);
  }
  const auto& er = m_effectors->spindleColletFrame();
  const auto tcp = m_effectors->spindleTcpInErFrame();
  if (!er || !tcp) { setError(tr("Apply the spindle ER and TCP first.")); return; }
  source->erInFlange = *er;
  source->tcpInEr = *tcp;
  const auto path = ChamferPath::create(m_settings.applyTo(*source));
  if (!path.path) { setError(path.error); return; }
  MotionRobotSetup robot;
  robot.model = *m_playback->robotModel();
  if (source->native) {
    if (const auto error = coverageError(*path.path); !error.isEmpty()) { setError(error); return; }
    robot.flangeToTcp = source->erInFlange * source->tcpInEr;
  } else {
    // Ellipse-path regression records use the flange-relative XYZABC reconstructed at Apply.
    robot.flangeToTcp = *m_effectors->spindleTcpFrame();
  }
  robot.timing = *timing;
  m_calculationInputId = m_inputId;
  m_submittedAction = m_workspace->selectionAction();
  m_calculationEdge = m_edge;
  m_calculationRevision = m_revision;
  m_calculationError.clear();
  setError({});
  // The worker shares only the immutable curve, not the CAD solid or editor.
  try {
    m_calculation = std::async(std::launch::async, &ChamferMotion::create, *path.path, std::move(robot));
  } catch (const std::exception& failure) {
    setError(tr("Cannot start Generate: %1").arg(QString::fromLocal8Bit(failure.what())));
    return;
  }
  m_calculationTimer.start();
  emit calculatingChanged();
  emit availabilityChanged();
}

void SceneMachining::finishCalculation()
{
  if (!m_calculation.valid()) return;
  if (m_calculation.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
  ChamferMotionResult result;
  try {
    result = m_calculation.get();
  } catch (const std::exception& failure) {
    result.error = QString::fromLocal8Bit(failure.what());
  }
  setError(acceptCalculation(std::move(result)));
  m_calculationEdge.reset();
  m_calculationTimer.stop();
  updateSourceWatches();
  emit calculatingChanged();
  emit availabilityChanged();
}

QString SceneMachining::acceptCalculation(ChamferMotionResult result)
{
  if (result.motion)
    qInfo().noquote() << QStringLiteral("Chamfer motion calculation: %1 points, %2 s movement")
                             .arg(result.motion->points().size()).arg(result.motion->duration(), 0, 'g', 12);
  else
    qInfo().noquote() << "Chamfer motion calculation failed:" << result.error;
  if (const auto error = calculationError(); !error.isEmpty()) return error;
  if (!result.motion) return result.error;
  const auto* previous = m_scene->findObject(m_pathId);
  const auto* submitted = machiningPath(m_calculationInputId);
  const quint32 sourceId = m_calculationEdge ? 0 : submitted ? submitted->intersectionEdgeId() : m_calculationInputId;
  SceneMachiningData data{std::make_shared<const ChamferMotion>(std::move(*result.motion)), sourceId, m_calculationRevision,
                          m_calculationEdge, std::move(m_calculationPlacement)};
  auto* inserted = m_scene->addMachiningPath(std::move(data), previous ? previous->name() : QString{});
  if (!inserted) return tr("Cannot insert trajectory: scene IDs or drawing installation failed.");
  const quint32 id = inserted->objectId();
  if (const auto* path = machiningPath(id); !path->compatible()) {
    const auto error = path->incompatibility();
    m_scene->removeObjects({id});
    return error;
  }
  const auto replaced = std::exchange(m_pathId, id);
  if (previous && !previous->visible()) m_scene->setObjectVisible(inserted, false);
  m_scene->removeObjects({replaced});
  m_workspace->selectGenerated(id, m_submittedAction);
  emit machiningPathAccepted(id);
  return {};
}

void SceneMachining::applyRobotModel()
{
  auto settings = m_settings;
  settings.jointSpeed.clear();
  for (const auto& joint : m_playback->robotModel()->joints)
    settings.jointSpeed.append(joint.ratedPayloadSpeedDegreesPerSecond);
  if (m_originalSettings) m_originalSettings->jointSpeed = settings.jointSpeed;
  setSettings(settings);
  robotSetupChanged();
}

void SceneMachining::robotSetupChanged()
{
  if (ownsPlayback()) m_playback->end();
  ++m_revision;
  refreshCompatibility();
}

void SceneMachining::refreshCompatibility()
{
  updateSourceWatches();
  if (m_calculation.valid() && m_calculationError.isEmpty()) m_calculationError = calculationError();
  if (m_admitted) m_draftSourceError = edgeSourceError(*m_edge, {});
  if (auto* path = m_scene->findObject(m_pathId)) updateCompatibility(path);
  emit availabilityChanged();
}

void SceneMachining::updateSourceWatches()
{
  QSet<QString> files;
  if (m_edge) files.insert(m_edge->path);
  if (calculating() && m_calculationEdge) files.insert(m_calculationEdge->path);
  if (const auto* path = machiningPath(m_pathId); path && path->data().cadEdge) files.insert(path->data().cadEdge->path);
  QSet<QString> wanted;
  for (const auto& file : files) {
    const QFileInfo info(file);
    wanted.insert(info.absolutePath()); // Re-arm the file watch after replacement or recreation.
    if (info.exists()) wanted.insert(file);
  }
  const auto installed = m_sourceWatches.files() + m_sourceWatches.directories();
  for (const auto& path : installed)
    if (!wanted.remove(path)) m_sourceWatches.removePath(path);
  if (!wanted.isEmpty()) m_sourceWatches.addPaths(wanted.values());
}

QString SceneMachining::edgeSourceError(const RoboCrap3D::DrawingEdge& edge, const QJsonObject& placement) const
{
  if (const auto error = placementError(edge.target); !error.isEmpty()) return error;
  const auto* mount = m_placement->mount(edge.target);
  if (!m_scene->viewport()) return tr("Workpiece CAD is unavailable.");
  if (const auto error = m_scene->viewport()->chamferBindingError(edge); !error.isEmpty()) return error;
  if (mount->cadOwnerId != edge.workpieceId || mount->modelPath != edge.path || mount->modelSha256 != edge.modelSha256
      || mount->workpieceInBase != edge.modelInBase
      || (!placement.isEmpty() && mount->placementRevision != placement.value("revision").toInt()))
    return tr("The workpiece placement changed. Reopen Generate Path.");
  const auto watched = m_sourceWatches.files();
  if (!watched.contains(edge.path))
    return tr("Cannot monitor the workpiece CAD.");
  return {};
}

QString SceneMachining::calculationError() const
{
  if (!m_calculationError.isEmpty()) return m_calculationError;
  if (m_revision != m_calculationRevision || !m_playback->robotAvailable())
    return tr("The robot model, TCP or preview readiness changed. Generate again.");
  const auto* source = m_scene->findObject(m_calculationInputId);
  if (m_calculationInputId && !source) return tr("The submitted machining source was removed.");
  if (source && source->edge()) {
    for (const auto id : source->edge()->sources)
      if (!m_scene->findObject(id)) return tr("An intersection source was removed.");
  }
  if (m_calculationEdge) return edgeSourceError(*m_calculationEdge, m_calculationPlacement);
  return {};
}

QString SceneMachining::compatibilityError(const SceneMachiningData& data) const
{
  if (data.robotSetupRevision != m_revision) return tr("Robot model or TCP changed. Regenerate this trajectory.");
  if (!m_playback->robotAvailable()) return tr("Robot preview is not ready.");
  if (!data.cadEdge && data.placementRecord.isEmpty() && !data.motion->parameters().native) return {};
  if (!data.cadEdge || data.placementRecord.isEmpty()) return tr("The saved path has no complete CAD binding and placement.");
  return edgeSourceError(*data.cadEdge, data.placementRecord);
}

void SceneMachining::updateCompatibility(SceneObject* object)
{
  auto* path = qobject_cast<SceneMachiningPath*>(object->machiningPathData());
  if (!path) return;
  const QString reason = compatibilityError(path->data());
  path->setIncompatibility(reason);
  if (!reason.isEmpty() && object->objectId() == m_playback->ownerId()) {
    m_playback->end();
    setError(reason);
  }
}

void SceneMachining::onObjectAdded(SceneObject* object)
{
  if (object->cadOwner())
    connect(object, &SceneObject::propertiesChanged, this, &SceneMachining::refreshCompatibility);
  updateCompatibility(object);
  emit availabilityChanged();
}

void SceneMachining::onObjectRemoved(quint32 id)
{
  if (m_pathId == id) m_pathId = 0;
  if (m_inputId == id) setInputId(0);
  refreshCompatibility();
}

void SceneMachining::setError(const QString& error)
{
  if (error.isEmpty() && m_error.isEmpty()) return;
  m_error = error;
  emit errorChanged();
}

const SceneMachiningPath* SceneMachining::machiningPath(quint32 id) const
{
  const auto* object = m_scene->findObject(id);
  return object ? qobject_cast<const SceneMachiningPath*>(object->machiningPathData()) : nullptr;
}

bool SceneMachining::ownsPlayback() const
{
  return m_playback->active() && machiningPath(m_playback->ownerId());
}

void SceneMachining::stopDryRun()
{
  if (ownsPlayback()) m_playback->stop();
}
