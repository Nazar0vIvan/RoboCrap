#include "scenemachiningpreparation.h"

#include "probesettingsio.h"
#include "geometry/utils.h"
#include "kinematics/kr10kinematics.h"
#include "records/sessionrecorder.h"
#include "trajectories/chamferrsistream.h"
#include "trajectories/probersistream.h"

#include <QCryptographicHash>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStringList>
#include <QThread>
#include <array>
#include <chrono>
#include <exception>
#include <filesystem>
#include <utility>

namespace {

// Job files in the folder that KRL mounts as /RoboCrapJobs.
const QString JobsDirectory = QStringLiteral("C:/RoboCrapJobs/");

QString number(double value)
{
  return QString::number(value, 'f', 6);
}

QString jobFileError(const SessionJob& job)
{
  const auto& name = job.files.constLast().name;
  QFile file(JobsDirectory + name);
  QCryptographicHash digest(QCryptographicHash::Sha256);
  if (!file.open(QIODevice::ReadOnly) || !digest.addData(&file) || file.error() != QFileDevice::NoError)
    return SceneMachiningPreparation::tr("Cannot read %1: %2").arg(file.fileName(), file.errorString());
  const auto expected = job.inputs.value(QFileInfo(name).completeBaseName() + QStringLiteral("_sha256"));
  if (digest.result().toHex() != expected.toString().toLatin1())
    return SceneMachiningPreparation::tr("%1 differs from the sampled job. Run RSI Sampling again.").arg(name);
  return {};
}

// One KRL POS row: six-decimal XYZABC and the step's S/T.
QString poseRow(const V6d& coordinates, const ProbeRsiStep& step)
{
  return recordFrameRow(coordinates) + QStringLiteral(";%1;%2\r\n").arg(step.status).arg(step.turn);
}

// After version;operation: ToolFrame, transfer $VEL.CP in m/s and $ACC.CP in m/s^2, the
// step count, then per step "kind;touch" and the target row (PTP, LIN), the auxiliary and target
// rows (CIRC) or no row (Search, HOME).
QByteArray calibrationData(const ProbeCalibrationRsi& job, const ChamferTimingParameters& timing, SessionKind kind)
{
  QString contents = QStringLiteral("4;%1\r\n").arg(static_cast<int>(kind)) + recordFrameRow(job.toolCoordinates) + QStringLiteral("\r\n")
      + number(timing.transferFeed / 1000.0) + QStringLiteral("\r\n")
      + number(timing.transferAcceleration / 1000.0) + QStringLiteral("\r\n")
      + QString::number(job.steps.size()) + QStringLiteral("\r\n");
  for (const ProbeRsiStep& step : job.steps) {
    contents += QStringLiteral("%1;%2\r\n").arg(static_cast<int>(step.kind)).arg(step.touch);
    if (step.kind == ProbeRsiStepKind::Circ) contents += poseRow(step.auxiliary, step);
    if (step.kind != ProbeRsiStepKind::Search && step.kind != ProbeRsiStepKind::Home)
      contents += poseRow(step.target, step);
  }
  return contents.toLatin1();
}

QJsonObject chamferInputs(const ChamferRsiStream& stream, const SceneMachiningData& data)
{
  using ProbeSettingsIo::frameRows;
  using ProbeSettingsIo::vectorArray;
  const auto& motion = *data.motion;
  const auto& path = motion.parameters();
  const auto& external = *path.external;
  const auto& edge = external.edge;
  const auto& robot = motion.robot();
  const auto& timing = robot.timing;
  const auto& times = motion.centralMotion().phaseTimes();
  QJsonArray joints;
  for (const auto& joint : robot.model.joints)
    joints.append(QJsonObject{{"axis", vectorArray(joint.axis)}, {"local_transform", frameRows(joint.localTransform)},
                              {"min_deg", joint.qMin}, {"max_deg", joint.qMax},
                              {"rated_speed_deg_s", joint.ratedPayloadSpeedDegreesPerSecond}});
  const auto& ik = robot.model.ik;
  using Kind = RoboCrap3D::NativeChamferEdge::Kind;
  const QString kind = edge.kind == Kind::Arc ? QStringLiteral("arc")
      : edge.kind == Kind::Spline ? QStringLiteral("spline") : QStringLiteral("straight");
  QJsonObject inputs{
      {"source_kind", kind}, {"tool_xyzabc", vectorArray(stream.toolCoordinates)},
      {"er_in_flange", frameRows(path.erInFlange)}, {"tcp_in_er", frameRows(path.tcpInEr)},
      {"tcp_in_flange", frameRows(robot.flangeToTcp)},
      {"mount_assumption", "Spindle mounting flange coincides with robot flange"},
      {"nominal_cutter_radius_mm", ChamferPathParameters::NominalRadiusMm}, {"chamfer_size_mm", path.chamferSize},
      {"chamfer_angle_deg", path.chamferAngleDegrees}, {"flip_axis", path.flipAxis},
      {"staging_distance_mm", path.stagingDistance}, {"robot_model", "KUKA KR10 R1420"},
      {"robot_joints", joints}, {"ik_mm", QJsonObject{{"sx", ik.sx}, {"sz", ik.sz}, {"a", ik.a},
                                                    {"bx", ik.bx}, {"by", ik.by}, {"dF", ik.dF}}},
      {"home_joints_deg", vectorArray(robot.model.qHome)}, {"machining_feed_mm_s", timing.machiningFeed},
      {"acceleration_distance_fraction", timing.accelerationDistanceFraction},
      {"transfer_feed_mm_s", timing.transferFeed}, {"transfer_acceleration_mm_s2", timing.transferAcceleration},
      {"cartesian_acceleration_limit_mm_s2", timing.cartesianAcceleration}, {"auxiliary_scale", timing.auxiliaryScale},
      {"joint_speed_limits_deg_s", vectorArray(timing.jointSpeed)},
      {"home_joint_acceleration_deg_s2", vectorArray(timing.jointAcceleration)},
      {"staging_joints_deg", recordArray(motion.points()[motion.boundary(ChamferBoundary::StagingIn)].joints.data(), 6)},
      {"phase_end_times_s", recordArray(times.data() + 1, 3)}, {"cycle_s", RsiCyclePeriod},
      {"settle_zero_cycles", static_cast<qint64>(stream.increments.size() - stream.motionCycles)}};
  const auto& binding = *data.cadEdge;
  QJsonArray ends, sides;
  for (const auto& end : edge.ends)
    ends.append(QJsonObject{{"vertex", end.vertex}, {"point_mm", vectorArray(end.point)}});
  for (const auto& side : edge.sides)
    sides.append(QJsonObject{{"face", side.face}, {"normal", vectorArray(side.normal)}, {"inward", vectorArray(side.inward)}});
  inputs.insert("cad_edge", QJsonObject{{"workpiece_id", binding.workpieceId}, {"scene_id", qint64(binding.target)},
      {"path", binding.path}, {"file_sha256", QString::fromLatin1(binding.fileSha256.toHex())},
      {"model_sha256", binding.revision}, {"edge_index", binding.index}, {"ends", ends}, {"sides", sides},
      {"tolerance_mm", edge.toleranceMm}, {"model_in_base", frameRows(binding.modelInBase)}});
  if (edge.kind != Kind::Straight) {
    const auto middle = edge.curve->section(0.5);
    QJsonObject profile{{"mid_frame", frameRows(middle.frame)}, {"sharp_length_mm", edge.lengthMm}};
    if (edge.kind == Kind::Arc) profile.insert("sweep_rad", middle.turn);
    inputs.insert(kind, profile);
  }
  inputs.insert("placement_record", data.placementRecord);
  inputs.insert("reverse_travel", external.reverseTravel);
  inputs.insert("lead_in_span_mm", external.leadInMm);
  inputs.insert("lead_out_span_mm", external.leadOutMm);
  inputs.insert("tcp_radius_mm", path.tcpRadiusMm());
  inputs.insert("surface_offset_mm", path.nominalSeparationMm());
  return inputs;
}

// session.json "inputs" of a calibration session (docs/code context/RECORDS_FORMAT.md).
QJsonObject calibrationInputs(const ProbeCalibrationRsi& job, const ProbeTouchMotion& motion, bool scan)
{
  const ChamferTimingParameters& timing = motion.robot().timing;
  QJsonObject inputs{
          {QStringLiteral("tool_xyzabc"), recordArray(job.toolCoordinates.data(), 6)},
          {QStringLiteral("search_feed_mm_s"), motion.plan().searchFeed()},
          {QStringLiteral("search_profile_version"), 1},
          {QStringLiteral("cycle_s"), RsiCyclePeriod},
          {QStringLiteral("search_acceleration_mm_s2"), SearchAcceleration},
          {QStringLiteral("transfer_feed_mm_s"), recordNumber(timing.transferFeed)},
          {QStringLiteral("transfer_acceleration_mm_s2"), recordNumber(timing.transferAcceleration)},
          {QStringLiteral("touches"), job.touchCount},
          {QStringLiteral("steps"), static_cast<qint64>(job.steps.size())}};
  if (const auto& mount = motion.plan().gauge) {
    inputs.insert("placement_revision", mount->placementRevision);
    inputs.insert("workpiece_id", mount->workpieceId);
    const auto placement = ProbeSettingsIo::frameRows(mount->workpieceInBase);
    if (scan) {
      inputs.insert("mounting", QJsonObject{{"source", "measured"}, {"workpiece_in_base", placement}});
    } else {
      inputs.insert("gauge_source", "measured");
      inputs.insert("gauge_workpiece_in_base", placement);
    }
  }
  if (const auto& sphere = motion.plan().sphere) {
    if (scan) {
      inputs.insert("live_sphere", QJsonObject{
          {"centre_b_mm", QJsonArray{sphere->sphereCentre.x(), sphere->sphereCentre.y(), sphere->sphereCentre.z()}},
          {"radius_mm", sphere->sphereRadius}, {"strut_radius_mm", sphere->strutRadius}, {"strut_recess_mm", sphere->strutRecess}});
      return inputs;
    }
    inputs.insert("sphere_centre_b_mm", recordArray(sphere->sphereCentre.data(), 3));
    inputs.insert("sphere_radius_mm", sphere->sphereRadius);
    inputs.insert("ball_radius_mm", recordNumber(sphere->ballRadius));
    inputs.insert("strut_radius_mm", recordNumber(sphere->strutRadius));
    inputs.insert("strut_recess_mm", recordNumber(sphere->strutRecess));
  }
  return inputs;
}

// session.json "result" of a successful calibration session.
QJsonObject resultObject(const ProbeCalibrationFit& fit)
{
  QJsonArray groups;
  for (const auto& group : fit.gauge.groups) {
    groups.append(QJsonObject{{"group", group.group}, {"face_a_count", group.faceACount},
        {"face_b_count", group.faceBCount}, {"ball_centre_plane_distance_mm", group.planeDistance},
        {"plane_distance_std_mm", group.planeDistanceStd}, {"gauge_effective_ball_radius_mm", group.gaugeEffectiveRadius},
        {"sphere_effective_ball_radius_mm", group.sphereEffectiveRadius}, {"measured_length_mm", group.measuredLength},
        {"length_error_mm", group.lengthError}, {"exceeds_three_std", group.exceedsThreeStd}});
  }
  return {{QStringLiteral("ball_centre_f_mm"), recordArray(fit.ballCentre.data(), 3)},
          {QStringLiteral("sphere_centre_b_mm"), recordArray(fit.sphereCentre.data(), 3)},
          {QStringLiteral("verification_sphere_centre_b_mm"), recordArray(fit.verificationSphereCentre.data(), 3)},
          {QStringLiteral("contact_vertical_mm"), recordNumber(fit.contactVertical)},
          {QStringLiteral("contact_horizontal_mm"), recordNumber(fit.contactHorizontal)},
          {QStringLiteral("quantile95_mm"), recordNumber(fit.quantile95)},
          {QStringLiteral("repeatability_mm"), recordNumber(fit.repeatability)},
          {QStringLiteral("smallest_singular_value"), recordNumber(fit.smallestSingularValue)},
          {QStringLiteral("calibration_touches"), fit.calibrationTouches},
          {QStringLiteral("verification_touches"), fit.verificationTouches},
          {"gauge", QJsonObject{{"reference_length_mm", fit.gauge.reference.length},
                                {"reference", fit.gauge.reference.source}, {"groups", groups}}}};
}

// residual_sets.csv: the step K7 sets of the fit.
QByteArray residualSetsCsv(const ProbeCalibrationFit& fit)
{
  QString contents = QStringLiteral("set;group;value_deg;mean_mm;bound_mm;count\n");
  for (const ProbeResidualSet& set : fit.residualSets)
    contents += QStringList{set.ring ? QStringLiteral("ring") : QStringLiteral("roll"), QString::number(set.group),
                            number(set.value), number(set.mean), number(set.bound), QString::number(set.count)}
                    .join(QLatin1Char(';'))
                + QLatin1Char('\n');
  return contents.toUtf8();
}

QByteArray touchesCsv(const QVector<ProbeTouchDetection>& detections)
{
  QByteArray contents = TouchColumns + '\n';
  for (const auto& detection : detections) contents += recordTouchRow(detection) + '\n';
  return contents;
}

} // namespace

SceneMachiningPreparation::SceneMachiningPreparation(WorkspaceController* workspace, SceneMachining* machining,
                                                     SceneCalibration* calibration)
  : m_workspace(workspace), m_playback(calibration->playback()), m_machining(machining), m_calibration(calibration), m_scan(calibration->scan())
{
  Q_ASSERT(workspace && machining && calibration);
  Q_ASSERT(workspace->thread() == thread() && machining->thread() == thread() && calibration->thread() == thread());
  // SceneMachining emits this after selection, removal and compatibility updates.
  connect(machining, &SceneMachining::availabilityChanged, this,
          &SceneMachiningPreparation::onSourceChanged);
  // SceneCalibration emits this when its path is inserted, replaced or removed.
  connect(calibration, &SceneCalibration::availabilityChanged, this,
          &SceneMachiningPreparation::onSourceChanged);
  connect(&m_playback, &ScenePlayback::failed, this, &SceneMachiningPreparation::setError);
  connect(workspace->scene(), &SceneModel::objectsChanged, this, &SceneMachiningPreparation::onSourceChanged);
  connect(&m_scan, &SceneScan::resultChanged, this, &SceneMachiningPreparation::scanResultChanged);
  connect(&m_scan, &SceneScan::diagnostic, this, &SceneMachiningPreparation::setError);
  connect(&m_scan, &SceneScan::resultChanged, m_calibration, &SceneCalibration::availabilityChanged);
  connect(&m_timer, &QTimer::timeout, this, &SceneMachiningPreparation::finishPreparation);
  connect(&m_run, &ProbeRun::changed, this, &SceneMachiningPreparation::calibrationRunChanged);
  connect(&m_run, &ProbeRun::changed, this, &SceneMachiningPreparation::availabilityChanged);
  connect(&m_run, &ProbeRun::availabilityChanged, this, &SceneMachiningPreparation::onControllerChanged);
  connect(&m_run, &ProbeRun::diagnostic, this, &SceneMachiningPreparation::setError);
  connect(&m_run, &ProbeRun::machiningCaptureArmed, this, &SceneMachiningPreparation::dispatchMachining);
  connect(&m_run, &ProbeRun::motionPermission, this, &SceneMachiningPreparation::motionPermission);
  connect(&m_run, &ProbeRun::finalizeMeasurements, this, &SceneMachiningPreparation::finishProbeMeasurements);
  connect(&m_run, &ProbeRun::released, this, &SceneMachiningPreparation::onRunReleased);
  connect(&m_run, &ProbeRun::released, m_calibration, &SceneCalibration::availabilityChanged);
  connect(&m_run, &ProbeRun::calibrationFailed, this, &SceneMachiningPreparation::calibrationRunFinished);
}

SceneMachiningPreparation::~SceneMachiningPreparation()
{
  shutdown();
}

SceneObject* SceneMachiningPreparation::selectedPath() const
{
  auto* object = m_workspace->selectedObject();
  if (!object || !m_workspace->acceptsObject(object)) return nullptr;
  if (m_workspace->mode() == WorkspaceController::Machining) return object->machiningPath() ? object : nullptr;
  return object->isRefineScan() || m_calibration->selectedCombined() ? object : nullptr;
}

SceneObject* SceneMachiningPreparation::previewPath() const
{
  return m_playback.active() ? m_workspace->scene()->findObject(m_playback.ownerId()) : selectedPath();
}

StatusMessage SceneMachiningPreparation::dryRunStatus() const
{
  if (preparing()) return {tr("Finish RSI Sampling before Dry Run."), Status::Guidance};
  if (m_shuttingDown || m_run.active() || m_scan.reviewing() || m_calibration->reviewingCalibration())
    return {tr("Finish the current run or review first."), Status::Guidance};
  if (m_playback.playing() || m_calibration->calculating() || m_machining->calculating())
    return {tr("Trajectory calculation or playback in progress.")};
  if (!m_playback.robotAvailable()) return {tr("Robot preview is not ready."), Status::Guidance};
  const auto* path = previewPath();
  if (!path) return {tr("Select a generated path."), Status::Guidance};
  if (const auto* chamfer = m_machining->machiningPath(path->objectId())) return {chamfer->incompatibility(), Status::Error};
  return {};
}

void SceneMachiningPreparation::dryRun()
{
  if (const auto status = dryRunStatus(); !status.text.isEmpty()) { setError(status.text); return; }
  auto* path = previewPath();
  if (path->planarTarget()) {
    const auto& scan = *path->touchPath();
    const auto error = m_workspace->scene()->refineScanError(scan.source.target, scan.motion->plan());
    if (!error.isEmpty()) { setError(error); return; }
  } else if (path->machiningPath()) {
    m_machining->updateCompatibility(path);
    if (const auto* chamfer = m_machining->machiningPath(path->objectId()); chamfer && !chamfer->compatible()) {
      setError(chamfer->incompatibility()); return;
    }
  }
  setError({});
  if (m_playback.active()) m_playback.resume();
  else m_playback.start(path->playbackMotion(), path->objectId());
}

quint32 SceneMachiningPreparation::boundPathId() const
{
  return m_source ? m_source->pathId : m_chamferId;
}

QString SceneMachiningPreparation::selectedJobId() const
{
  const auto* job = m_recorder ? m_recorder->armedJob() : nullptr;
  const auto* selected = selectedPath();
  return job && selected && selected->objectId() == boundPathId() ? job->jobId : QString{};
}

StatusMessage SceneMachiningPreparation::deviceStatus(bool chamfer) const
{
  if (!m_run.rsiConnected()) return {tr("Connect RSI before Sampling."), Status::Guidance};
  if (chamfer && !m_run.controllerIdle()) return {tr("External Chamfer requires connected, idle PLC and RSI feedback."), Status::Guidance};
  if (m_run.hardwareBusy(false)) return {tr("Controller program in progress.")};
  return {};
}

StatusMessage SceneMachiningPreparation::commandStatus() const
{
  if (m_shuttingDown || !m_recorder) return {tr("Preparation unavailable.")};
  if (preparing()) return {tr("RSI Sampling…")};
  if (m_scan.reviewing() || m_candidate || m_calibration->reviewingCalibration())
    return {tr("Finish the current result review or archive first."), Status::Guidance};
  if (m_run.active()) return {tr("The current robot attempt owns the job.")};
  if (m_playback.active()) return {tr("Stop Dry Run before RSI Sampling."), Status::Guidance};
  if (m_machining->calculating() || m_calibration->calculating()) return {tr("Calculating trajectory…")};
  const auto* path = selectedPath();
  if (!path) return {tr("Select a generated path."), Status::Guidance};
  return deviceStatus(path->kind() == SceneObject::MachiningPath);
}

StatusMessage SceneMachiningPreparation::samplingStatus() const
{
  if (const auto status = commandStatus(); !status.text.isEmpty()) return status;
  const auto* path = selectedPath();
  if (path->kind() == SceneObject::MachiningPath) {
    const auto* geometry = m_machining->machiningPath(path->objectId());
    if (!geometry->data().cadEdge || !geometry->motion().parameters().external)
      return {tr("Only External CAD-edge paths support live Sampling."), Status::Guidance};
    return {geometry->incompatibility(), Status::Error};
  }
  return path->isRefineScan() ? m_scan.routeStatus(*path->touchPath()) : m_calibration->measuredFixtureStatus();
}

StatusMessage SceneMachiningPreparation::startStatus() const
{
  if (const auto status = commandStatus(); !status.text.isEmpty()) return status;
  if (selectedJobId().isEmpty()) return {tr("Run RSI Sampling for the selected path."), Status::Guidance};
  const auto& job = *m_recorder->armedJob();
  if (!m_run.installed({job.kind, job.jobId, {}})) return {tr("The prepared table is not installed."), Status::Error};
  if (!m_run.plcReady()) return {tr("Start requires current PLC feedback, idle sequence, AUT EXT, HOME and spindle OFF."), Status::Guidance};
  return {};
}

SceneMachiningPreparation::MachiningCommand SceneMachiningPreparation::machiningCommand() const
{
  if (m_run.canRecoverMachining()) return ReleaseMachining;
  return m_run.machining() ? StopMachining : StartMachining;
}

void SceneMachiningPreparation::executeMachining(MachiningCommand expected)
{
  if (expected != machiningCommand()) return;
  if (expected == ReleaseMachining) m_run.recoverMachining();
  else if (expected == StartMachining) start(SceneObject::MachiningPath);
}

void SceneMachiningPreparation::start(SceneObject::Kind expected)
{
  if (const auto status = startStatus(); !status.text.isEmpty()) { setError(status.text); return; }
  const auto* path = selectedPath();
  if (path->kind() != expected) { setError(tr("Select the prepared path for this Start command.")); return; }
  const auto& job = *m_recorder->armedJob();
  if (const auto error = sourceError(); !error.isEmpty()) { invalidatePrepared(error); return; }
  m_workspace->scene()->protectPath(path);
  if (!m_run.open(m_source ? m_source->motion : nullptr, calibrationTouchCount())) {
    m_workspace->scene()->protectPath(nullptr);
    setError(tr("Cannot open the physical attempt for the prepared job."));
    return;
  }
  setError({});
  if (m_source) m_run.start(jobFileError(job));
}

void SceneMachiningPreparation::dispatchMachining()
{
  QString error = sourceError();
  if (error.isEmpty() && !m_run.controllerIdle()) error = tr("Idle PLC or RSI feedback was lost.");
  if (error.isEmpty()) error = jobFileError(*m_recorder->armedJob());
  m_run.start(error);
}

int SceneMachiningPreparation::calibrationTouchCount() const
{
  const auto* job = m_recorder ? m_recorder->armedJob() : nullptr;
  return job ? job->inputs.value("touches").toInt() : 0;
}

QString SceneMachiningPreparation::sourceError() const
{
  if (!m_source) {
    if (!m_chamferId) return {};
    const auto* path = m_machining->machiningPath(m_chamferId);
    return path ? m_machining->compatibilityError(path->data()) : tr("The sampled machining path was removed.");
  }
  if (m_source->kind == SessionKind::Scan) return m_scan.sourceError(*m_source);
  return calibrationSourceError(*m_source);
}

QString SceneMachiningPreparation::calibrationSourceError(const ProbeSamplingSource& source) const
{
  const auto* path = m_calibration->path();
  if (!path || path->motion != source.motion) return tr("The sampled Calibration Path changed.");
  return m_calibration->combinedSourceError(source);
}

void SceneMachiningPreparation::onSourceChanged()
{
  if (const auto error = sourceError(); !error.isEmpty()) invalidatePrepared(error);
  emit availabilityChanged();
}

void SceneMachiningPreparation::invalidatePrepared(const QString& reason)
{
  if (m_run.active()) { m_run.fail(reason); return; }
  if (m_future.valid()) {
    if (m_pendingSamplingError.isEmpty()) m_pendingSamplingError = reason;
    return;
  }
  setError(clearPrepared(reason));
  m_timer.stop();
  emit preparingChanged();
  emit availabilityChanged();
}

void SceneMachiningPreparation::onControllerChanged()
{
  if (!m_shuttingDown && !m_run.active() && boundPathId()) {
    const auto* job = m_recorder->armedJob();
    if (const auto status = deviceStatus(m_chamferId != 0); !status.text.isEmpty()
        && (preparing() || m_chamferId || !m_run.rsiConnected()))
      invalidatePrepared(status.text);
    else if (job && !m_run.installed({job->kind, job->jobId, {}}))
      invalidatePrepared(tr("The prepared RSI table was lost. Run RSI Sampling again."));
  }
  emit availabilityChanged();
}

void SceneMachiningPreparation::prepare()
{
  Q_ASSERT(QThread::currentThread() == thread());
  if (const auto status = samplingStatus(); !status.text.isEmpty()) { setError(status.text); return; }
  const auto* path = selectedPath();
  const auto id = path->objectId();
  const auto* chamfer = m_machining->machiningPath(id);
  std::optional<ProbeSamplingSource> probe;
  if (chamfer) {
    if (const auto error = m_machining->compatibilityError(chamfer->data()); !error.isEmpty()) { setError(error); return; }
  } else if (path->isRefineScan()) {
    auto source = m_scan.samplingSource(*path);
    if (const auto* error = std::get_if<QString>(&source)) { setError(*error); return; }
    probe = std::get<ProbeSamplingSource>(std::move(source));
  } else {
    probe = ProbeSamplingSource{SessionKind::Calibration, path->touchPath()->motion, id,
                                m_calibration->scanProbeInputs(), {{"sphere_placement", m_calibration->spherePlacement()},
                                                                   {"target_scene_id", qint64(m_calibration->sphereId())}}};
    if (const auto error = calibrationSourceError(*probe); !error.isEmpty()) { setError(error); return; }
  }

  const auto motion = chamfer ? std::optional{chamfer->data()} : std::nullopt;
  m_pathName = path->name();
  m_timer.start(30);
  m_pendingSamplingError.clear();
  const auto cleanup = clearPrepared();
  if (!cleanup.isEmpty()) {
    m_timer.stop();
    setError(cleanup);
    emit preparingChanged();
    emit availabilityChanged();
    return;
  }
  m_chamferId = chamfer ? id : 0;
  m_source = std::move(probe);
  if (path->planarTarget() && !m_scan.watchSource(path->touchPath()->source)) {
    invalidatePrepared(tr("Cannot monitor the sampled workpiece CAD.")); return;
  }
  try {
    if (motion)
      m_future = std::async(std::launch::async, &SceneMachiningPreparation::sampleChamfer, *motion);
    else
      m_future = std::async(std::launch::async, &SceneMachiningPreparation::sampleProbe, *m_source);
  } catch (const std::exception& failure) {
    invalidatePrepared(tr("Cannot start Sampling: %1").arg(QString::fromLocal8Bit(failure.what())));
    return;
  }
  setError({});
  emit preparingChanged();
  emit availabilityChanged();
}

SceneMachiningPreparation::SamplingResult SceneMachiningPreparation::sampleChamfer(const SceneMachiningData& data)
{
  const auto& motion = *data.motion;
  auto result = sampleChamferRsiStream(motion);
  if (!result.stream) {
    qInfo().noquote() << "RSI Sampling failed:" << result.error;
    return result.error;
  }
  auto& stream = *result.stream;
  qInfo().noquote() << QStringLiteral("RSI Sampling: %1 cycles, %2 s movement").arg(stream.increments.size()).arg(stream.duration);
  auto inputs = chamferInputs(stream, data);
  constexpr std::array<std::pair<ChamferBoundary, const char*>, 4> targets{{
      {ChamferBoundary::StagingIn, "PsIn"}, {ChamferBoundary::LeadStart, "LeadStart"},
      {ChamferBoundary::LeadEnd, "LeadEnd"}, {ChamferBoundary::StagingOut, "PsOut"}}};
  const RoboCrap3D::Kr10Kinematics kinematics(motion.robot().model);
  QByteArray contents("3\r\n");
  QJsonObject poses;
  for (const auto& [boundary, name] : targets) {
    const auto& point = motion.points()[motion.boundary(boundary)];
    const auto coordinates = stream.boundaryCoordinates(boundary, point.tcp);
    const auto key = QString::fromLatin1(name);
    if (!coordinates) return tr("Exported %1 does not match its saved animation TCP pose.").arg(key);
    const auto config = kinematics.configuration(point.joints, kinematics.solveFK(point.joints));
    contents += (recordFrameRow(*coordinates) + QStringLiteral(";%1;%2\r\n").arg(config.status).arg(config.turn)).toLatin1();
    poses.insert(key, QJsonObject{{"xyzabc", ProbeSettingsIo::vectorArray(*coordinates)},
                                 {"joints_deg", ProbeSettingsIo::vectorArray(point.joints)},
                                 {"s", config.status}, {"t", config.turn}});
  }
  const auto& timing = motion.robot().timing;
  contents += (recordFrameRow(stream.toolCoordinates) + QStringLiteral("\r\n")
               + number(timing.transferFeed / 1000.0) + QStringLiteral("\r\n")
               + number(timing.transferAcceleration / 1000.0) + QStringLiteral("\r\n")).toLatin1();
  inputs.insert("boundary_poses", poses);
  inputs.insert("plan_sha256", QString::fromLatin1(QCryptographicHash::hash(stream.plan, QCryptographicHash::Sha256).toHex()));
  inputs.insert("stream_entries", qint64(stream.increments.size()));
  inputs.insert("shared_data_sha256", QString::fromLatin1(QCryptographicHash::hash(contents, QCryptographicHash::Sha256).toHex()));
  const QString summary = tr("%1 cycles · %2 s · offset up to %3 mm, %4°")
      .arg(QString::number(stream.increments.size()),
           QString::number(stream.duration, 'f', 3),
           QString::number(stream.maximumTranslationOffset, 'f', 3),
           QString::number(stream.maximumRotationOffset, 'f', 3));
  SampledJob job{{SessionKind::Chamfer, stream.diagnosticId,
                  {{"plan.csv", std::move(stream.plan)}, {"shared_data.txt", std::move(contents)}}, std::move(inputs)},
                 {}, summary};
  job.streams.append(std::move(stream.increments));
  return job;
}

void SceneMachiningPreparation::finishPreparation()
{
  if (m_installing) {
    invalidatePrepared(tr("RSI did not confirm table %1 before the installation deadline.").arg(m_installing->jobId));
    return;
  }
  if (!m_future.valid() || m_future.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
  SamplingResult result;
  try {
    result = m_future.get();
  } catch (const std::exception& failure) {
    result = tr("Sampling failed: %1").arg(QString::fromLocal8Bit(failure.what()));
  }
  QString error = m_pendingSamplingError;
  if (error.isEmpty()) error = deviceStatus(m_chamferId != 0).text;
  if (error.isEmpty()) error = sourceError();
  if (error.isEmpty() && std::holds_alternative<QString>(result)) error = std::get<QString>(result);
  if (!error.isEmpty()) { invalidatePrepared(error); return; }
  auto& job = std::get<SampledJob>(result);
  job.record.inputs.insert("path_id", qint64(boundPathId()));
  job.record.inputs.insert("path_name", m_pathName);
  const auto& file = job.record.files.constLast();
  if (const auto failure = saveJobFile(JobsDirectory + file.name, file.contents); !failure.isEmpty()) {
    invalidatePrepared(failure); return;
  }
  m_installing = std::move(job.record);
  m_summary = std::move(job.summary);
  m_timer.start(2000);
  emit correctionsReady(job.streams, {m_installing->kind, m_installing->jobId, {}}, job.profiles);
}

void SceneMachiningPreparation::confirmInstallation(const ProbeAttempt& table, bool accepted)
{
  if (!m_installing || table.kind != m_installing->kind || table.jobId != m_installing->jobId) return;
  if (!accepted || !m_run.installed(table)) {
    invalidatePrepared(tr("RSI rejected or lost table %1.").arg(table.jobId));
    return;
  }
  QString error = sourceError();
  if (error.isEmpty()) error = jobFileError(*m_installing);
  if (!error.isEmpty()) { invalidatePrepared(error); return; }
  const auto saved = m_recorder->commitSampledJob(std::move(*m_installing));
  if (!saved.error.isEmpty()) { invalidatePrepared(saved.error); return; }
  m_summary = tr("%1 · %2 · %3 · Sampling record: %4").arg(m_pathName, m_summary, table.jobId, QDir::toNativeSeparators(saved.folder));
  m_installing.reset();
  m_timer.stop();
  setError({});
  emit preparedChanged();
  emit preparingChanged();
  emit availabilityChanged();
}

SceneMachiningPreparation::SamplingResult SceneMachiningPreparation::sampleProbe(const ProbeSamplingSource& source)
{
  const auto& motion = source.motion;
  const bool scan = source.kind == SessionKind::Scan;
  auto result = scan ? sampleProbeScanRsi(*motion) : sampleProbeCalibrationRsi(*motion);
  if (!result.job) return result.error;
  auto& job = *result.job;
  const QByteArray bytes = calibrationData(job, motion->robot().timing, source.kind);
  SessionJob record{source.kind, job.diagnosticId,
                    {{"plan.csv", std::move(job.plan)}, {"shared_data.txt", bytes}},
                    calibrationInputs(job, *motion, scan), std::move(job.scanSearches)};
  for (auto it = source.inputs.begin(); it != source.inputs.end(); ++it) record.inputs.insert(it.key(), it.value());
  record.inputs.insert("robot_model", QStringLiteral("KUKA KR10 R1420"));
  record.inputs.insert("home_joints_deg", recordArray(motion->robot().model.qHome.data(), 6));
  const auto digest = QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex();
  record.inputs.insert("shared_data_sha256", QString::fromLatin1(digest));
  record.inputs.insert("measuring_setup", source.probeInputs);
  if (!scan) {
    record.inputs.insert("sphere_source", "measured");
    record.inputs.insert("gauge_model_sha256", motion->plan().gauge->modelSha256);
    record.inputs.insert("gauge_length_mm", 22.0);
    record.inputs.insert("gauge_reference", QStringLiteral("nominal"));
  } else {
    record.inputs.insert("ball_radius_mm", motion->plan().scanBallRadius);
    record.inputs.insert("joint_speed_limits_deg_s", recordArray(motion->robot().timing.jointSpeed.data(), 6));
    if (motion->plan().gauge) record.inputs.insert("group", motion->plan().passes.front().group);
  }
  return SampledJob{std::move(record), {},
                    tr("RSI Sampling: %1 touches · %2 steps").arg(job.touchCount).arg(job.steps.size()), std::move(job.profiles)};
}

QString SceneMachiningPreparation::clearPrepared(const QString& reason)
{
  if (m_run.active()) return tr("The previous probe run still owns the controller job.");
  // Without a stream KRL must not find frames from another or older path.
  QStringList errors;
  if (!emit retireCorrections()) errors.append(tr("RSI table retirement was not confirmed."));
  for (const auto name : {"shared_data.txt", "scan_data.txt", "calibration_data.txt"}) {
    const QString path = JobsDirectory + QLatin1String(name);
    QFile file(path);
    if (file.remove()) continue;
    // A failed metadata lookup (for example access denied) cannot establish that the file is absent.
    std::error_code statusError;
    if (std::filesystem::symlink_status(path.toStdWString(), statusError).type() != std::filesystem::file_type::not_found)
      errors.append(tr("Cannot remove %1: %2").arg(QDir::toNativeSeparators(path), file.errorString()));
  }
  if (const auto stage = SessionRecorder::cleanSamplingStage(); !stage.isEmpty()) errors.append(stage);
  const QString error = errors.join(QLatin1Char(' '));
  if (!error.isEmpty()) qInfo().noquote() << "[ERROR] RSI Sampling:" << error;
  m_installing.reset();
  m_chamferId = 0;
  const bool wasPrepared = m_recorder && m_recorder->armedJob();
  m_source = {};
  m_summary.clear();
  // At shutdown the recorder still needs the job to write the RSI device's final capture.
  if (m_recorder && !m_shuttingDown) m_recorder->disarm();
  if (wasPrepared) emit preparedChanged();
  return (reason + QLatin1Char(' ') + error).trimmed();
}

void SceneMachiningPreparation::setError(const QString& error)
{
  if (error.isEmpty() && m_error.isEmpty()) return;
  m_error = error;
  emit errorChanged();
}

void SceneMachiningPreparation::shutdown()
{
  if (m_shuttingDown) return;
  m_shuttingDown = true;
  m_scan.stopReviewNotifications();
  m_timer.stop();
  if (m_future.valid()) m_future.wait();
  m_future = {};
  disconnect(&m_run, &ProbeRun::calibrationFailed, this, &SceneMachiningPreparation::calibrationRunFinished);
  if (m_recorder) disconnect(m_recorder, &SessionRecorder::probeArchiveWritten, this,
                             &SceneMachiningPreparation::onCalibrationArchiveWritten);
  if (m_run.active())
    m_run.fail(tr("Application closed during the robot program."));
  else if (const QString cleanup = clearPrepared(); !cleanup.isEmpty()) setError(cleanup);
  emit preparingChanged();
  emit availabilityChanged();
}

void SceneMachiningPreparation::attachPlc(DeviceRunner* plc, DeviceRunner* rsi)
{
  m_run.attachDevices(plc, rsi);
  setError(clearPrepared());
}

void SceneMachiningPreparation::attachRecorder(SessionRecorder* recorder)
{
  Q_ASSERT(recorder && !m_recorder && recorder->thread() == thread());
  m_recorder = recorder;
  m_run.attachRecorder(recorder);
  m_scan.attachRecorder(recorder, &m_run);
  connect(recorder, &SessionRecorder::acquisitionDrainChanged, this, &SceneMachiningPreparation::availabilityChanged);
  connect(recorder, &SessionRecorder::probeArchiveWritten, this, &SceneMachiningPreparation::onCalibrationArchiveWritten);
}

StatusMessage SceneMachiningPreparation::interruptionStatus() const
{
  auto status = m_run.interruptionStatus();
  if (status.text.isEmpty()) return status;
  if (m_run.canResume()) {
    if (const auto reason = sourceError(); !reason.isEmpty()) status = {reason, Status::Error};
  }
  const auto attempt = m_recorder->sessionAttempt();
  status.text = tr("%1 · %2 · %3 · %4 · %5").arg(m_run.scan() ? tr("Scan") : tr("Calibration"),
      m_pathName, attempt.jobId, attempt.executionId.toString(QUuid::WithoutBraces), status.text);
  return status;
}

bool SceneMachiningPreparation::canResumeCalibration() const
{
  return !m_scan.reviewing() && m_run.canResume() && sourceError().isEmpty();
}

void SceneMachiningPreparation::resumeCalibration()
{
  Q_ASSERT(QThread::currentThread() == thread());
  if (!canResumeCalibration()) {
    const auto reason = interruptionStatus().text;
    setError(reason.isEmpty() ? tr("No resumable in-session probe attempt.") : reason);
    return;
  }
  if (const auto error = jobFileError(*m_recorder->armedJob()); !error.isEmpty()) { setError(error); return; }
  setError({});
  m_run.resume();
}

void SceneMachiningPreparation::finishProbeMeasurements(const ProbeTouchMotion& motion)
{
  if (m_run.scan()) {
    m_scan.finishMeasurements(*m_source);
    return;
  }

  const auto& detections = m_run.detections();
  if (!detections.isEmpty()) m_recorder->addFile({"touches.csv", touchesCsv(detections)});
  if (m_run.error().isEmpty()) m_run.fail(sourceError());
  const int expected = calibrationTouchCount();
  if (detections.size() != expected)
    m_run.fail(tr("Recorded %1 of %2 calibration detections.").arg(detections.size()).arg(expected));
  if (!m_run.error().isEmpty()) return;
  const auto inputs = m_recorder->sessionInputs();
  auto result = fitProbeCalibration(motion, detections,
      {inputs.value("gauge_length_mm").toDouble(), inputs.value("gauge_reference").toString()});
  if (!result.fit) {
    m_run.fail(result.error);
    return;
  }
  const auto& fit = *result.fit;
  m_recorder->addFile({"residual_sets.csv", residualSetsCsv(fit)});
  m_recorder->setResult(resultObject(fit));

  const double radius = motion.plan().sphere->sphereRadius;
  if (!fit.ballCentre.allFinite() || !fit.sphereCentre.allFinite() || !fit.verificationSphereCentre.allFinite()
      || !positiveFinite(fit.smallestSingularValue) || !positiveFinite(fit.quantile95) || !positiveFinite(fit.repeatability)
      || !std::isfinite(fit.contactVertical) || !std::isfinite(fit.contactHorizontal)
      || fit.contactVertical <= radius || fit.contactHorizontal <= radius || fit.residualSets.isEmpty()) {
    m_run.fail(tr("Invalid Combined centres, contact distances or statistics."));
    return;
  }
  int outside = 0;
  for (const auto& set : fit.residualSets) {
    if (set.count < 1 || set.group < 1 || set.group > 3 || !std::isfinite(set.value)
        || !std::isfinite(set.mean) || !positiveFinite(set.bound)) {
      m_run.fail(tr("Invalid calibration residual set."));
      return;
    }
    if (std::abs(set.mean) > set.bound) ++outside;
  }
  QJsonObject gauge{{"referenceLengthMm", fit.gauge.reference.length}, {"reference", fit.gauge.reference.source}};
  for (const auto& group : fit.gauge.groups)
    gauge.insert(group.group == 1 ? "radiusG1Mm" : "radiusG2Mm", group.gaugeEffectiveRadius);
  const QJsonObject stats{{"quantile95", fit.quantile95}, {"repeatability", fit.repeatability},
                          {"setsOutsideBound", outside}, {"setCount", fit.residualSets.size()}};
  const QJsonObject applied{{"sphereCentreB", ProbeSettingsIo::vectorArray(fit.sphereCentre)},
                            {"gauge", gauge}, {"statistics", stats}};
  QJsonObject changes{{"ballCentreF", ProbeSettingsIo::vectorArray(fit.ballCentre)}, {"appliedCalibration", applied}};
  m_candidate = CalibrationCandidate{m_recorder->sessionAttempt(), std::move(changes), *m_source, {}};
}

void SceneMachiningPreparation::onCalibrationArchiveWritten(const RecordWriteResult& result)
{
  if (result.attempt.kind == SessionKind::Chamfer) {
    const bool saved = result.error.isEmpty();
    const QString message = saved ? tr("Machining saved: %1").arg(QDir::toNativeSeparators(result.folder))
                                  : tr("Machining archive failed: %1").arg(result.error);
    m_machiningArchive = {tr("%1 · Job %2 · Attempt %3").arg(message, result.attempt.jobId,
        result.attempt.executionId.toString(QUuid::WithoutBraces)), saved ? Status::Info : Status::Error};
    emit machiningArchiveChanged();
    return;
  }
  if (!m_candidate || !(m_candidate->attempt == result.attempt) || !m_candidate->archiveError.isEmpty()) return;
  if (!result.error.isEmpty()) {
    m_candidate->archiveError = result.error;
    emit calibrationArchiveErrorChanged();
    return;
  }
  auto candidate = std::exchange(m_candidate, std::nullopt);
  const QString error = m_calibration->recordCalibrationResult(std::move(candidate->changes), result, candidate->source);
  if (error.isEmpty()) emit calibrationRunFinished({});
  emit availabilityChanged();
}

void SceneMachiningPreparation::retryCalibrationArchive()
{
  if (m_shuttingDown || calibrationArchiveError().isEmpty()) return;
  m_candidate->archiveError.clear();
  m_recorder->retryProbeArchive(m_candidate->attempt);
  emit calibrationArchiveErrorChanged();
}

void SceneMachiningPreparation::discardCalibrationArchive()
{
  if (m_shuttingDown || calibrationArchiveError().isEmpty()) return;
  m_recorder->discardProbeArchive(m_candidate->attempt);
  m_candidate.reset();
  emit calibrationArchiveErrorChanged();
  emit availabilityChanged();
}

void SceneMachiningPreparation::onRunReleased()
{
  auto* scene = m_workspace->scene();
  const auto id = boundPathId();
  scene->protectPath(nullptr);
  setError(clearPrepared(m_run.error()));
  if (const auto* held = scene->findObject(id); held && held->planarTarget()) {
    const auto& path = *held->touchPath();
    if (!scene->refineScanError(path.source.target, path.motion->plan()).isEmpty()) scene->removeObjects({id});
  }
}
