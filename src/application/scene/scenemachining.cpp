#include "scenemachining.h"
#include "sceneendgaugeplacement.h"

#include <utility>
#include <QDebug>
#include <QFileInfo>
#include <QSet>
#include <algorithm>
#include <chrono>

SceneMachiningSettings SceneMachiningSettings::fromMotion(const ChamferMotion& motion)
{
  SceneMachiningSettings result;
  const auto& path = motion.parameters();
  const auto& timing = motion.robot().timing;
  result.chamferSize = path.chamferSize;
  result.chamferAngle = path.chamferAngleDegrees;
  result.stagingDistance = path.stagingDistance;
  result.flipAxis = path.flipAxis;
  if (path.straight) {
    result.reverseTravel = path.straight->reverseTravel;
    result.leadInMm = path.straight->leadInMm;
    result.leadOutMm = path.straight->leadOutMm;
  }
  result.leadInClearance = path.leadIn.clearance;
  result.leadOutClearance = path.leadOut.clearance;
  result.leadInSpan = path.leadIn.spanDegrees;
  result.leadOutSpan = path.leadOut.spanDegrees;
  result.machiningFeed = timing.machiningFeed;
  result.accelerationDistanceFraction = timing.accelerationDistanceFraction;
  result.transferFeed = timing.transferFeed;
  result.transferAcceleration = timing.transferAcceleration;
  result.acceleration = timing.cartesianAcceleration;
  result.auxiliaryScale = timing.auxiliaryScale;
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
  if (parameters.straight) {
    parameters.straight->reverseTravel = reverseTravel;
    parameters.straight->leadInMm = leadInMm;
    parameters.straight->leadOutMm = leadOutMm;
    return parameters;
  }
  parameters.chamferAngleDegrees = chamferAngle;
  parameters.leadIn.clearance = leadInClearance;
  parameters.leadOut.clearance = leadOutClearance;
  parameters.leadIn.spanDegrees = leadInSpan;
  parameters.leadOut.spanDegrees = leadOutSpan;
  return parameters;
}

std::optional<ChamferTimingParameters> SceneMachiningSettings::timing() const
{
  if (jointSpeed.size() != 6 || jointAcceleration.size() != 6) return std::nullopt;
  ChamferTimingParameters result;
  result.machiningFeed = machiningFeed;
  result.accelerationDistanceFraction = accelerationDistanceFraction;
  result.transferFeed = transferFeed;
  result.transferAcceleration = transferAcceleration;
  result.cartesianAcceleration = acceleration;
  result.auxiliaryScale = auxiliaryScale;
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
  connect(playback, &ScenePlayback::failed, this, &SceneMachining::onPlaybackFailed);
  connect(playback, &ScenePlayback::robotModelChanged, this, &SceneMachining::applyRobotModel);
  connect(playback, &ScenePlayback::robotAvailabilityChanged, this, &SceneMachining::refreshCompatibility);
}

void SceneMachining::attachPlacement(const SceneEndGaugePlacement& placement)
{
  m_placement = &placement;
  connect(&placement, &SceneEndGaugePlacement::invalidated, this, &SceneMachining::refreshCompatibility);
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
  if (m_calculation.valid() && m_calculationError.isEmpty())
    m_calculationError = tr("The selected machining input changed during Generate. Generate again.");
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
    // Current workpiece convention: the opening points toward negative scene X.
    auto settings = m_settings;
    settings.flipAxis = source->cylinderAxis.x() > 0.0;
    setSettings(settings);
  }
  setError({});
  emit inputChanged();
  emit availabilityChanged();
}

QString SceneMachining::edgeName() const
{
  if (!m_edge) return {};
  const auto* object = m_scene->findObject(m_edge->target);
  return tr("%1 · Edge %2").arg(object ? object->name() : m_edge->workpieceId).arg(m_edge->index);
}

QString SceneMachining::placementError(quint32 target) const
{
  const auto* mount = m_placement ? m_placement->mount(target) : nullptr;
  if (!mount) return tr("The source workpiece was removed.");
  if (!mount->refined || mount->source != QStringLiteral("measured"))
    return tr("Machining requires a measured Precise placement for this workpiece.");
  return m_placement->recordError(target);
}

QString SceneMachining::admitStraightEdge()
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
  m_admitted = std::get<RoboCrap3D::StraightEdgeSource>(std::move(result));
  m_edge = std::move(binding);
  return {};
}

bool SceneMachining::openEditor()
{
  if (m_calculating) return false;
  if (m_originalSettings) return true;
  if (!m_inputId && !m_edge) return false;
  m_draftSourceError = m_edge ? admitStraightEdge() : QString{};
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
  if (m_calculation.valid() && m_calculationError.isEmpty())
    m_calculationError = tr("The machining editor closed during Generate. Generate again.");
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
    auto& straight = parameters.straight.emplace();
    straight.edge = m_admitted->edge;
    straight.modelInBase = m_edge->modelInBase;
    return parameters;
  }
  const auto* object = m_scene->findObject(m_inputId);
  if (!object) return std::nullopt;
  if (const auto* motion = object->machiningPath()) return motion->parameters();
  const auto* edge = object->edge();
  if (!edge) return std::nullopt;
  const BoundedCylinder* cylinder = nullptr;
  bool hasPlane = false;
  for (quint32 id : edge->sources) {
    const auto* source = m_scene->findObject(id);
    if (!source) return std::nullopt;
    if (source->plane()) hasPlane = true;
    if (source->cylinder()) cylinder = source->cylinder();
  }
  if (!hasPlane || !cylinder) return std::nullopt;
  ChamferPathParameters parameters;
  parameters.edge = edge->edge.ellipse();
  const auto& origin = cylinder->origin();
  const auto& axis = cylinder->axis();
  parameters.cylinderOrigin = V3d{origin[0], origin[1], origin[2]};
  parameters.cylinderAxis = V3d{axis[0], axis[1], axis[2]};
  return parameters;
}

StatusMessage SceneMachining::availabilityStatus() const
{
  if (m_calculating) return {tr("Calculating trajectory…")};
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
    if (m_admitted && m_draftSourceError.isEmpty()) synchronizeStraightPreview();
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

void SceneMachining::synchronizeStraightPreview()
{
  const StraightChamferParameters straight{m_admitted->edge};
  // Both direction indicators belong to the sharp edge, even before a valid size is entered.
  const auto section = straight.section(0.0);
  if (!section) { m_scene->viewport()->setChamferPreview({}); return; }
  const auto& ends = straight.edge.ends;
  const V3d delta = ends[1].point - ends[0].point;
  const auto rotation = m_edge->modelInBase.topLeftCorner<3, 3>();
  const double length = std::clamp(0.3 * delta.norm(), 5.0, 40.0);
  const V3d origin = rotation * (ends[0].point + 0.5 * delta + 0.2 * length * section->outward)
      + m_edge->modelInBase.topRightCorner<3, 1>();
  m_scene->viewport()->setChamferPreview({m_edge,
      {origin, rotation * delta.normalized() * (m_settings.reverseTravel ? -1.0 : 1.0), length},
      {origin, rotation * section->axis * (m_settings.flipAxis ? -1.0 : 1.0), length}});
}

void SceneMachining::generate()
{
  if (m_calculating) return;
  const QString reason = unavailableReason();
  if (!reason.isEmpty()) { setError(reason); return; }
  auto source = sourceParameters();
  const auto timing = m_settings.timing();
  if (!source || !timing) { setError(tr("Six joint speed and acceleration limits are required.")); return; }
  m_calculationPlacement = {};
  if (m_edge) {
    m_draftSourceError = straightSourceError(*m_edge, {});
    if (!m_draftSourceError.isEmpty()) {
      setError(m_draftSourceError);
      emit availabilityChanged();
      return;
    }
    m_calculationPlacement = m_placement->mount(m_edge->target)->placementRecord;
  }
  const auto& er = m_effectors->spindleColletFrame();
  const auto tcp = m_effectors->spindleTcpInErFrame();
  if (!er || !tcp) { setError(tr("Apply the spindle ER and TCP first.")); return; }
  source->erInFlange = *er;
  source->tcpInEr = *tcp;
  const auto path = ChamferPath::create(m_settings.applyTo(*source));
  if (!path.path) { setError(path.error); return; }
  ChamferRobotSetup robot;
  robot.model = *m_playback->robotModel();
  if (source->straight) {
    if (const auto error = m_admitted->trimError(path.path->parameters().chamferSize); !error.isEmpty()) { setError(error); return; }
    robot.flangeToTcp = source->erInFlange * source->tcpInEr;
  } else {
    // Hole regression records use the flange-relative XYZABC reconstructed at Apply.
    robot.flangeToTcp = *m_effectors->spindleTcpFrame();
  }
  robot.timing = *timing;
  m_calculationInputId = m_inputId;
  m_calculationEdge = m_edge;
  m_calculationRevision = m_revision;
  m_calculationError.clear();
  setError({});
  // The worker owns numerical copies only; its result returns through the future.
  m_calculation = std::async(std::launch::async, &ChamferMotion::create, *path.path, std::move(robot));
  setCalculating(true);
  m_calculationTimer.start();
}

void SceneMachining::setCalculating(bool calculating)
{
  if (m_calculating == calculating) return;
  m_calculating = calculating;
  emit calculatingChanged();
  emit availabilityChanged();
}

void SceneMachining::finishCalculation()
{
  if (!m_calculation.valid()) return;
  if (m_calculation.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
  m_calculationTimer.stop();
  auto result = m_calculation.get();
  if (result.motion)
    qInfo().noquote() << QStringLiteral("Chamfer preparation: %1 points, %2 s movement")
                             .arg(result.motion->points().size()).arg(result.motion->duration(), 0, 'g', 12);
  else
    qInfo().noquote() << "Chamfer preparation failed:" << result.error;
  if (const auto error = calculationError(); !error.isEmpty()) {
    setError(error);
    setCalculating(false);
    return;
  }
  if (!result.motion) {
    setError(result.error);
    setCalculating(false);
    return;
  }
  const auto binding = std::exchange(m_calculationEdge, {});
  const auto* previous = m_scene->findObject(m_calculationInputId ? m_calculationInputId : binding->target);
  const auto* saved = qobject_cast<const SceneMachiningPath*>(previous->geometry());
  const quint32 replaceId = saved ? previous->objectId() : 0;
  const quint32 sourceId = binding ? 0 : saved ? saved->sourceEdgeId() : previous->objectId();
  const QString name = saved ? previous->name() : QString{};
  const bool visible = previous->visible();
  SceneMachiningData data{std::make_shared<const ChamferMotion>(std::move(*result.motion)), sourceId, m_calculationRevision,
                          binding, std::move(m_calculationPlacement)};
  auto* inserted = m_scene->addMachiningPath(std::move(data), name);
  if (!inserted) {
    setError(tr("Cannot insert trajectory: scene IDs or drawing installation failed."));
    setCalculating(false);
    return;
  }
  const quint32 id = inserted->objectId();
  if (const auto* path = machiningPath(id); !path->compatible()) {
    const auto error = path->incompatibility();
    m_scene->removeObjects({id});
    setError(error);
    setCalculating(false);
    return;
  }
  if (replaceId) {
    m_scene->setObjectVisible(inserted, visible);
    m_scene->removeObjects({replaceId});
  }
  setInputId(id);
  setError({});
  emit generated(id);
  setCalculating(false);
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
  if (m_admitted) m_draftSourceError = straightSourceError(*m_edge, {});
  for (auto* object : m_scene->objectList()) updateCompatibility(object);
  emit availabilityChanged();
}

void SceneMachining::updateSourceWatches()
{
  QSet<QString> files;
  if (m_edge) files.insert(m_edge->path);
  for (const auto* object : m_scene->objectList()) {
    const auto* path = qobject_cast<const SceneMachiningPath*>(object->geometry());
    if (path && path->data().cadEdge) files.insert(path->data().cadEdge->path);
  }
  if (!files.isEmpty()) files.insert(SceneEndGaugePlacement::StorePath);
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

QString SceneMachining::straightSourceError(const RoboCrap3D::DrawingEdge& edge, const QJsonObject& placement) const
{
  if (const auto error = placementError(edge.target); !error.isEmpty()) return error;
  const auto* mount = m_placement->mount(edge.target);
  if (!m_scene->viewport()) return tr("Workpiece CAD is unavailable.");
  if (const auto error = m_scene->viewport()->chamferBindingError(edge); !error.isEmpty()) return error;
  if (mount->workpieceInBase != edge.modelInBase || (!placement.isEmpty() && mount->placementRecord != placement))
    return tr("The workpiece placement changed. Reopen Generate Path.");
  const auto watched = m_sourceWatches.files();
  if (!watched.contains(edge.path) || !watched.contains(SceneEndGaugePlacement::StorePath))
    return tr("Cannot monitor the workpiece CAD or its accepted placement.");
  return {};
}

QString SceneMachining::calculationError() const
{
  if (!m_calculationError.isEmpty()) return m_calculationError;
  if (m_inputId != m_calculationInputId || m_edge != m_calculationEdge)
    return tr("The selected machining input changed during Generate. Generate again.");
  if (m_revision != m_calculationRevision || !m_playback->robotAvailable())
    return tr("The robot model, TCP or preview readiness changed. Generate again.");
  if (!sourceParameters()) return tr("The machining source is unavailable. Generate again.");
  if (m_calculationEdge) return straightSourceError(*m_calculationEdge, m_calculationPlacement);
  return {};
}

QString SceneMachining::compatibilityError(const SceneMachiningData& data) const
{
  if (data.robotSetupRevision != m_revision) return tr("Robot model or TCP changed. Regenerate this trajectory.");
  if (!m_playback->robotAvailable()) return tr("Robot preview is not ready.");
  if (!data.cadEdge && data.placementRecord.isEmpty() && !data.motion->parameters().straight) return {};
  if (!data.cadEdge || data.placementRecord.isEmpty()) return tr("The saved path has no complete CAD binding and placement.");
  return straightSourceError(*data.cadEdge, data.placementRecord);
}

void SceneMachining::updateCompatibility(SceneObject* object)
{
  auto* path = qobject_cast<SceneMachiningPath*>(object->geometry());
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
  if (object->workpiece())
    connect(object, &SceneObject::propertiesChanged, this, &SceneMachining::refreshCompatibility);
  updateCompatibility(object);
  emit availabilityChanged();
}

void SceneMachining::onObjectRemoved(quint32 id)
{
  if (m_inputId == id) setInputId(0);
  refreshCompatibility();
}

void SceneMachining::setError(const QString& error)
{
  if (m_error == error) return;
  m_error = error;
  emit errorChanged();
}

const SceneMachiningPath* SceneMachining::machiningPath(quint32 id) const
{
  const auto* object = m_scene->findObject(id);
  return object ? qobject_cast<const SceneMachiningPath*>(object->geometry()) : nullptr;
}

bool SceneMachining::ownsPlayback() const
{
  return m_playback->active() && machiningPath(m_playback->ownerId());
}

void SceneMachining::onPlaybackFailed(quint32 ownerId, const QString& error)
{
  if (machiningPath(ownerId)) setError(error);
}

bool SceneMachining::canPlay() const
{
  const auto* path = machiningPath(m_inputId);
  return !m_calculating && m_playback->canPlay(ownsPlayback(), path && path->compatible());
}

void SceneMachining::dryRun()
{
  auto* object = m_scene->findObject(m_playback->active() ? m_playback->ownerId() : m_inputId);
  if (object) {
    updateCompatibility(object);
    const auto* path = machiningPath(object->objectId());
    if (path && !path->compatible()) {
      setError(path->incompatibility());
      emit availabilityChanged();
      return;
    }
  }
  if (!canPlay()) { setError(tr("Select a compatible machining path before Dry Run.")); return; }
  if (m_playback->active()) { m_playback->resume(); return; }
  setError({});
  const auto& motion = machiningPath(m_inputId)->data().motion;
  // Aliasing handle: points at the stored timed motion and keeps the saved path's motion alive.
  m_playback->start(std::shared_ptr<const TimedMotion>(motion, &motion->timed()), m_inputId);
}

void SceneMachining::stop()
{
  if (ownsPlayback()) m_playback->stop();
}
