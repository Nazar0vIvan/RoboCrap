#include "scenemachiningpreparation.h"

#include "probesettingsio.h"
#include "kinematics/kr10kinematics.h"
#include "records/sessionrecorder.h"
#include "trajectories/chamferrsistream.h"
#include "trajectories/probersistream.h"

#include <QDateTime>
#include <QCryptographicHash>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStringList>
#include <QThread>
#include <array>
#include <chrono>
#include <filesystem>
#include <utility>

namespace {

// Job files in the folder that KRL mounts as /RoboCrapJobs.
const QString JobsDirectory = QStringLiteral("C:/RoboCrapJobs/");

// RSI_Probe_Check (controller/krl/rsi/probe_check/RSI_Probe_Check_CONTRACT.md): constant WORLD X increments.
constexpr double TestLinStep = 0.004; // mm per cycle: 1 mm/s.
constexpr int TestLinCycles = 25000; // 100 mm.
constexpr int TestLinSettleCycles = 50; // Zero corrections before Result = 1, as for Sampling.

QString number(double value)
{
  return QString::number(value, 'f', 6);
}

bool measuredCalibration(const SessionJob& job)
{
  return job.inputs.value("sphere_source") == "measured" && job.inputs.value("gauge_source") == "measured";
}

struct BlankHolesLimits
{
  ProbeGaugeMount mounting;
  QString probeName;
  double stylusLengthMm = 0.0;
  double ballRadiusMm = 0.0;
  M4d flangeToTcp = M4d::Identity();
  std::array<int, 3> faceIndices{};
  std::array<Eigen::AlignedBox3d, 3> materialRegions; // mm in native XYZ, in pass order.
  std::array<Eigen::AlignedBox3d, 3> faceTravel; // Clearance-reviewed TCP regions in BASE, mm.
  std::array<Eigen::AlignedBox3d, 2> betweenFaces; // LIN from one pass exit to the next entry.
  std::array<Eigen::AlignedBox<double, 6>, 2> homeTravel; // Reviewed joint ranges in degrees, out and back.
  bool resumeQualified = false;

  StatusMessage routeStatus(const ProbeSamplingSource& source) const
  {
    const auto& motion = *source.motion;
    const auto& plan = motion.plan();
    if (!(mounting == *plan.gauge))
      return {QObject::tr("The BlankHoles instance or mounting differs from the qualified mounting."), Status::Error};
    if (source.probeInputs.value("probe") != probeName || source.probeInputs.value("stylus_length_mm") != stylusLengthMm
        || plan.scanBallRadius != ballRadiusMm || motion.robot().flangeToTcp != flangeToTcp)
      return {QObject::tr("The measuring tool differs from the tool used to qualify BlankHoles clearance."), Status::Error};
    for (size_t i = 0; i < faceIndices.size(); ++i) {
      const auto& pass = plan.passes[i];
      const auto& travel = faceTravel[i];
      if (pass.sourceFace != faceIndices[i] || !travel.contains(pass.entry.topRightCorner<3, 1>())
          || !travel.contains(pass.exit.topRightCorner<3, 1>()))
        return {QObject::tr("%1 face, entry or exit is outside the BlankHoles qualification.").arg(pass.role), Status::Error};
      for (const auto& touch : pass.touches) {
        const V3d end = touch.contact.topRightCorner<3, 1>() - touch.overtravel * touch.normal;
        if (!materialRegions[i].contains(touch.localMaterialPoint) || !travel.contains(touch.start.topRightCorner<3, 1>())
            || !travel.contains(end))
          return {QObject::tr("%1 cell (%2,%3) is outside the reviewed contact or Search limits.")
                      .arg(pass.role).arg(touch.cell.x()).arg(touch.cell.y()), Status::Error};
      }
      if (i > 0 && (!betweenFaces[i - 1].contains(plan.passes[i - 1].exit.topRightCorner<3, 1>())
                    || !betweenFaces[i - 1].contains(pass.entry.topRightCorner<3, 1>())))
        return {QObject::tr("The transfer to %1 leaves its reviewed clearance region.").arg(pass.role), Status::Error};
    }
    const auto& phases = motion.timed().phases();
    const auto& points = motion.points();
    if (!homeTravel.front().contains(points[phases.front().first].joints)
        || !homeTravel.front().contains(points[phases.front().last].joints)
        || !homeTravel.back().contains(points[phases.back().first].joints)
        || !homeTravel.back().contains(points[phases.back().last].joints))
      return {QObject::tr("BlankHoles HOME travel exceeds the reviewed joint ranges."), Status::Error};
    return {};
  }
};

double commissionedSpinUp(const SessionJob& job)
{
  const auto [settings, error] = ProbeSettingsIo::readObjectFile(QStringLiteral(ROBOCRAP_SETTINGS_DIR "/chamfer_execution.json"));
  const auto seconds = ProbeSettingsIo::positiveNumber(settings, QStringLiteral("spin_up_s"));
  if (!error.isEmpty() || !seconds || *seconds > 86400.0
      || settings.value("workpiece_id") != job.inputs.value("cad_edge").toObject().value("workpiece_id")
      || settings.value("plan_sha256") != job.inputs.value("plan_sha256")
      || settings.value("shared_data_sha256") != job.inputs.value("shared_data_sha256")) return 0.0;
  return *seconds;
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

// Version 1 (RSI_Probe_Calibration): ToolFrame, transfer $VEL.CP in m/s and $ACC.CP in m/s^2, the
// step count, then per step "kind;touch" and the target row (PTP, LIN), the auxiliary and target
// rows (CIRC) or no row (Search, HOME).
QByteArray calibrationData(const ProbeCalibrationRsi& job, const ChamferTimingParameters& timing)
{
  QString contents = QStringLiteral("1\r\n") + recordFrameRow(job.toolCoordinates) + QStringLiteral("\r\n")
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
  const auto& robot = motion.robot();
  const auto& timing = robot.timing;
  const auto& times = motion.centralMotion().phaseTimes();
  QJsonArray joints;
  for (const auto& joint : robot.model.joints)
    joints.append(QJsonObject{{"axis", vectorArray(joint.axis)}, {"local_transform", frameRows(joint.localTransform)},
                              {"min_deg", joint.qMin}, {"max_deg", joint.qMax},
                              {"rated_speed_deg_s", joint.ratedPayloadSpeedDegreesPerSecond}});
  const auto& ik = robot.model.ik;
  QJsonObject inputs{
      {"source_kind", path.straight ? "straight" : "hole"}, {"tool_xyzabc", vectorArray(stream.toolCoordinates)},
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
  if (const auto& straight = path.straight) {
    const auto& binding = *data.cadEdge;
    QJsonArray ends, sides;
    for (const auto& end : straight->edge.ends)
      ends.append(QJsonObject{{"vertex", end.vertex}, {"point_mm", vectorArray(end.point)}});
    for (const auto& side : straight->edge.sides)
      sides.append(QJsonObject{{"face", side.face}, {"normal", vectorArray(side.normal)}, {"inward", vectorArray(side.inward)}});
    inputs.insert("cad_edge", QJsonObject{{"workpiece_id", binding.workpieceId}, {"scene_id", qint64(binding.target)},
        {"path", binding.path}, {"file_sha256", QString::fromLatin1(binding.fileSha256.toHex())},
        {"model_sha256", binding.revision}, {"edge_index", binding.index}, {"ends", ends}, {"sides", sides},
        {"tolerance_mm", straight->edge.toleranceMm}, {"model_in_base", frameRows(binding.modelInBase)}});
    inputs.insert("placement_record", data.placementRecord);
    inputs.insert("reverse_travel", straight->reverseTravel);
    inputs.insert("lead_in_span_mm", straight->leadInMm);
    inputs.insert("lead_out_span_mm", straight->leadOutMm);
    inputs.insert("tcp_radius_mm", path.tcpRadiusMm());
    inputs.insert("surface_offset_mm", path.nominalSeparationMm());
  } else {
    inputs.insert("source_edge_id", qint64(data.sourceEdgeId));
    inputs.insert("ellipse", QJsonObject{{"center_b_mm", vectorArray(path.edge.center)},
        {"major_axis_b", vectorArray(path.edge.majorAxis)}, {"minor_axis_b", vectorArray(path.edge.minorAxis)},
        {"major_radius_mm", path.edge.majorRadius}, {"minor_radius_mm", path.edge.minorRadius}});
    inputs.insert("cylinder_origin_b_mm", vectorArray(path.cylinderOrigin));
    inputs.insert("cylinder_axis_b", vectorArray(path.cylinderAxis));
    inputs.insert("lead_in_clearance_mm", path.leadIn.clearance);
    inputs.insert("lead_in_span_deg", path.leadIn.spanDegrees);
    inputs.insert("lead_out_clearance_mm", path.leadOut.clearance);
    inputs.insert("lead_out_span_deg", path.leadOut.spanDegrees);
  }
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
    if (scan) {
      inputs.insert("mounting", QJsonObject{{"source", mount->source}, {"observations_sha256", mount->observationsSha256},
                                           {"workpiece_in_base", ProbeSettingsIo::frameRows(mount->workpieceInBase)}});
    } else {
      QJsonArray placement;
      for (int row = 0; row < 4; ++row) {
        const V4d values = mount->workpieceInBase.row(row).transpose();
        placement.append(recordArray(values.data(), 4));
      }
      inputs.insert("gauge_source", mount->source);
      inputs.insert("gauge_observations_sha256", mount->observationsSha256);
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

SceneMachiningPreparation::SceneMachiningPreparation(SceneModel* scene, SceneMachining* machining,
                                                     SceneCalibration* calibration)
  : m_scene(scene), m_machining(machining), m_calibration(calibration), m_scan(calibration->scan())
{
  Q_ASSERT(scene && machining && calibration);
  Q_ASSERT(scene->thread() == thread() && machining->thread() == thread() && calibration->thread() == thread());
  // SceneMachining emits this after selection, removal and compatibility updates.
  connect(machining, &SceneMachining::availabilityChanged, this,
          &SceneMachiningPreparation::onSourceChanged);
  // SceneCalibration emits this when its path is inserted, replaced or removed.
  connect(calibration, &SceneCalibration::availabilityChanged, this,
          &SceneMachiningPreparation::onSourceChanged);
  connect(calibration, &SceneCalibration::settingsErrorChanged, this, &SceneMachiningPreparation::onSourceChanged);
  connect(calibration, &SceneCalibration::scanSamplingRequested, this, &SceneMachiningPreparation::prepareScan);
  connect(scene, &SceneModel::objectsChanged, this, &SceneMachiningPreparation::onSourceChanged);
  connect(&m_scan, &SceneScan::resultChanged, this, &SceneMachiningPreparation::scanResultChanged);
  connect(&m_scan, &SceneScan::diagnostic, this, &SceneMachiningPreparation::setError);
  connect(&m_scan, &SceneScan::resultChanged, m_calibration, &SceneCalibration::availabilityChanged);
  connect(&m_run, &ProbeRun::released, m_calibration, &SceneCalibration::availabilityChanged);
  m_timer.setInterval(30);
  connect(&m_timer, &QTimer::timeout, this, &SceneMachiningPreparation::finishPreparation);
  connect(&m_run, &ProbeRun::changed, this, &SceneMachiningPreparation::calibrationRunChanged);
  connect(&m_run, &ProbeRun::changed, this, &SceneMachiningPreparation::availabilityChanged);
  m_installDeadline.setSingleShot(true);
  connect(&m_installDeadline, &QTimer::timeout, this, &SceneMachiningPreparation::onControllerChanged);
  connect(&m_run, &ProbeRun::availabilityChanged, this, &SceneMachiningPreparation::onControllerChanged);
  connect(&m_run, &ProbeRun::diagnostic, this, &SceneMachiningPreparation::setError);
  connect(&m_run, &ProbeRun::machiningCaptureArmed, this, &SceneMachiningPreparation::dispatchMachining);
  connect(&m_run, &ProbeRun::motionPermission, this, &SceneMachiningPreparation::motionPermission);
  connect(&m_run, &ProbeRun::finalizeMeasurements, this, &SceneMachiningPreparation::finishProbeMeasurements);
  connect(&m_run, &ProbeRun::released, this, &SceneMachiningPreparation::onRunReleased);
  connect(&m_run, &ProbeRun::calibrationFailed, this, &SceneMachiningPreparation::calibrationRunFinished);
  setError(m_run.active() ? m_run.error() : clearPrepared());
}

SceneMachiningPreparation::~SceneMachiningPreparation()
{
  shutdown();
}

StatusMessage SceneMachiningPreparation::replacementStatus() const
{
  if (m_shuttingDown) return {tr("Application is shutting down.")};
  if (m_installDeadline.isActive()) return {tr("Waiting for RSI to confirm the Chamfer table.")};
  if (m_scan.reviewing()) return {tr("Scan result awaiting archive or operator acceptance."),
                                 m_scan.resultArchived() ? Status::Guidance : Status::Info};
  if (m_candidate) return {tr("Calibration result awaiting archive.")};
  if (m_run.active() || m_run.hardwareBusy(false)) return {tr("Controller program in progress.")};
  if (!m_recorder) return {tr("RSI recorder unavailable."), Status::Error};
  return {};
}

StatusMessage SceneMachiningPreparation::busyStatus() const
{
  return m_preparing ? StatusMessage{tr("RSI Sampling…")} : replacementStatus();
}

StatusMessage SceneMachiningPreparation::calibrationAvailabilityStatus() const
{
  if (const auto reason = busyStatus(); !reason.text.isEmpty()) return reason;
  if (m_calibration->calculating()) return {tr("Calculating trajectory…")};
  if (!m_calibration->selectedCombined()) return {tr("Select the generated Calibration Path."), Status::Guidance};
  if (m_calibration->previewActive()) return {tr("Stop Dry Run before RSI Sampling."), Status::Guidance};
  return m_calibration->gaugeStatus();
}

StatusMessage SceneMachiningPreparation::scanSamplingStatus() const
{
  if (const auto reason = busyStatus(); !reason.text.isEmpty()) return reason;
  return m_scan.preparationStatus();
}

StatusMessage SceneMachiningPreparation::availabilityStatus() const
{
  if (const auto reason = busyStatus(); !reason.text.isEmpty()) return reason;
  return chamferPathStatus(false);
}

QString SceneMachiningPreparation::machiningStartReason() const
{
  if (const auto status = busyStatus(); !status.text.isEmpty()) return status.text;
  if (!m_failedArchives.isEmpty()) return tr("Retry the previous machining archive.");
  if (const auto error = installedChamferReason(); !error.isEmpty()) return error;
  if (!m_run.plcReady()) return tr("Program 3 requires a qualified PLC at HOME in AUT EXT.");
  if (!(m_recorder->armedJob()->inputs.value("spin_up_s").toDouble() > 0.0))
    return tr("The sampled route and spindle spin-up time await qualification.");
  return {};
}

QString SceneMachiningPreparation::installedChamferReason() const
{
  if (const auto status = chamferPathStatus(false); !status.text.isEmpty()) return status.text;
  const auto id = m_machining->inputId();
  if (!m_machining->machiningPath(id)->motion().parameters().straight)
    return tr("Internal chamfers support offline sampling only.");
  if (!m_run.controllerIdle()) return tr("Start requires connected, idle PLC and RSI devices.");
  const auto* job = m_recorder->armedJob();
  if (!job || job->kind != SessionKind::Chamfer || job->inputs.value("path_id").toInteger() != id)
    return tr("Run RSI Sampling for the selected External path.");
  if (!m_run.installed(job->jobId)) return tr("The selected Chamfer table is not installed.");
  return {};
}

QString SceneMachiningPreparation::chamferJobError() const
{
  if (const auto error = installedChamferReason(); !error.isEmpty()) return error;
  if (const auto status = chamferPathStatus(true); !status.text.isEmpty()) return status.text;
  return jobFileError(*m_recorder->armedJob());
}

void SceneMachiningPreparation::startMachining()
{
  if (const auto error = machiningStartReason(); !error.isEmpty()) { setError(error); return; }
  setError({});
  m_run.open({}, 0);
}

void SceneMachiningPreparation::dispatchMachining()
{
  const auto& job = *m_recorder->armedJob();
  auto error = chamferJobError();
  if (error.isEmpty() && commissionedSpinUp(job) != job.inputs.value("spin_up_s").toDouble())
    error = tr("Machining qualification changed. Run RSI Sampling again.");
  m_run.start(error);
}

StatusMessage SceneMachiningPreparation::chamferPathStatus(bool verifySource) const
{
  if (m_machining->calculating() || m_calibration->calculating()) return {tr("Calculating trajectory…")};
  if (m_calibration->previewActive()) return {tr("Stop Dry Run before RSI Sampling."), Status::Guidance};
  const auto* path = m_machining->machiningPath(m_machining->inputId());
  if (m_archive && (m_machining->inputId() != m_archive->pathId || !path || path->data().motion != m_archive->data.motion))
    return {tr("The sampled path changed. Run RSI Sampling again."), Status::Error};
  if (!path) return {tr("Select a generated machining path."), Status::Guidance};
  const auto reason = verifySource ? m_machining->compatibilityError(m_archive ? m_archive->data : path->data())
                                   : path->incompatibility();
  if (!reason.isEmpty()) return {reason, Status::Error};
  return {};
}

int SceneMachiningPreparation::calibrationTouchCount() const
{
  const auto* job = m_recorder ? m_recorder->armedJob() : nullptr;
  return job ? job->inputs.value("touches").toInt() : 0;
}

QString SceneMachiningPreparation::sourceError() const
{
  const auto* job = m_recorder ? m_recorder->armedJob() : nullptr;
  if (job && job->kind == SessionKind::Chamfer) {
    const auto id = quint32(job->inputs.value("path_id").toInteger());
    if (m_installDeadline.isActive() && m_machining->inputId() != id)
      return tr("The selected machining path changed during table installation.");
    const auto* path = m_machining->machiningPath(id);
    return path ? path->incompatibility() : tr("The prepared machining path was removed.");
  }
  if (!m_source) return {};
  if (m_preparing && !m_archive && !m_recorder->armedJob()) {
    if (m_source->kind == SessionKind::Scan ? m_calibration->selectedScanId() != m_source->scanPathId
                                            : !m_calibration->selectedCombined())
      return tr("The selected path changed during RSI Sampling. Run RSI Sampling again.");
  }
  if (m_source->kind == SessionKind::Scan) return m_scan.sourceError(*m_source);
  const auto* path = m_calibration->path();
  if (!path || path->motion != m_source->motion) return tr("The calibration path changed. Run RSI Sampling again.");
  if (m_source->probeInputs != m_calibration->scanProbeInputs()) return tr("The sampled measuring setup changed.");
  if (const auto error = m_calibration->spherePlacementError(m_source->spherePlacement); !error.isEmpty()) return error;
  if (const auto error = m_calibration->gaugeUseError(); !error.isEmpty()) return error;
  const auto& held = m_source->motion->plan().gauge;
  const auto& placement = m_calibration->placement();
  if (!held || !(*held == *placement.mount(placement.objectId())))
    return tr("The EG22 mounting differs from the calibration path. Generate again.");
  return {};
}

void SceneMachiningPreparation::onSourceChanged()
{
  if (m_archive) {
    if (m_pendingSamplingError.isEmpty()) m_pendingSamplingError = chamferPathStatus(true).text;
  } else if (m_chamferSample.kind != Status::Error) m_chamferSample = {};
  if (m_preparing && !m_archive && m_recorder && !m_recorder->armedJob()) {
    if (m_pendingSamplingError.isEmpty()) m_pendingSamplingError = sourceError();
  } else if (const QString reason = sourceError(); !reason.isEmpty()) {
    invalidatePrepared(reason);
  }
  emit availabilityChanged();
}

void SceneMachiningPreparation::invalidatePrepared(const QString& reason)
{
  if (m_run.active()) { m_run.fail(reason); return; }
  const auto* job = m_recorder->armedJob();
  QString diagnostic = reason;
  if (job && job->kind == SessionKind::Chamfer) {
    diagnostic += QLatin1Char(' ') + m_summary;
    m_chamferSample = {};
  }
  if (const auto cleanup = clearPrepared(); !cleanup.isEmpty()) diagnostic += QLatin1Char(' ') + cleanup;
  setError(diagnostic);
}

void SceneMachiningPreparation::onControllerChanged()
{
  if (m_shuttingDown) return;
  if (m_archive) {
    if (!m_run.controllerIdle()) m_archive->promote = false;
    if (m_pendingSamplingError.isEmpty()) m_pendingSamplingError = replacementStatus().text;
  }
  const auto* job = m_recorder ? m_recorder->armedJob() : nullptr;
  if (job && job->kind == SessionKind::Chamfer && !m_run.active()) {
    if (!m_run.controllerIdle())
      invalidatePrepared(tr("Idle PLC and RSI feedback was lost. Run RSI Sampling again."));
    else if (!m_run.installed(job->jobId)) {
      if (!m_installDeadline.isActive())
        invalidatePrepared(tr("RSI did not confirm the sampled Chamfer table. Run RSI Sampling again."));
    } else if (m_installDeadline.isActive()) {
      m_installDeadline.stop();
      if (const auto error = chamferJobError(); !error.isEmpty()) invalidatePrepared(error);
      else m_chamferSample = {tr("External table installed · %1").arg(m_summary)};
    }
  }
  emit availabilityChanged();
}

bool SceneMachiningPreparation::beginPreparation(const QString& unavailable)
{
  Q_ASSERT(QThread::currentThread() == thread());
  if (!unavailable.isEmpty()) { setError(unavailable); return false; }
  m_pendingSamplingError.clear();
  m_preparing = true;
  m_chamferSample = {};
  const QString cleanup = clearPrepared();
  if (!cleanup.isEmpty()) { endPreparation(cleanup); return false; }
  setError({});
  return true;
}

void SceneMachiningPreparation::prepare()
{
  Q_ASSERT(QThread::currentThread() == thread());
  m_chamferSample = busyStatus();
  if (m_chamferSample.text.isEmpty()) m_chamferSample = chamferPathStatus(true);
  if (!m_chamferSample.text.isEmpty()) { emit availabilityChanged(); return; }
  const quint32 id = m_machining->inputId();
  const auto& data = m_machining->machiningPath(id)->data();
  m_archive = ChamferSource{id, data, data.motion->parameters().straight.has_value() && m_run.controllerIdle()};
  setError({});
  m_pendingSamplingError.clear();
  m_preparing = true;
  startSampling();
}

void SceneMachiningPreparation::prepareCalibration()
{
  if (!beginPreparation(calibrationUnavailableReason())) return;
  m_lastCalibrationRecord.clear();
  const auto* path = m_calibration->path();
  if (!path) { endPreparation(tr("Generate the calibration path first.")); return; }
  m_source = ProbeSamplingSource{SessionKind::Calibration, path->motion, 0, m_calibration->scanProbeInputs(),
                                 m_calibration->spherePlacement()};
  if (const auto error = sourceError(); !error.isEmpty()) { endPreparation(error); return; }
  startSampling();
}

void SceneMachiningPreparation::prepareScan(quint32 pathId)
{
  const auto reason = pathId == m_calibration->selectedScanId() ? scanSamplingReason() : tr("Select the generated Scan Path.");
  if (!beginPreparation(reason)) return;
  auto source = m_scan.samplingSource(pathId);
  if (const auto* error = std::get_if<QString>(&source)) { endPreparation(*error); return; }
  m_source = std::get<ProbeSamplingSource>(std::move(source));
  startSampling();
}

void SceneMachiningPreparation::startSampling()
{
  if (m_archive)
    m_future = std::async(std::launch::async, &ChamferSource::sample, *m_archive, m_scene->findObject(m_archive->pathId)->name());
  else
    m_future = std::async(std::launch::async, &SceneMachiningPreparation::sampleProbe, *m_source);
  m_timer.start();
  emit preparingChanged();
  emit availabilityChanged();
}

void SceneMachiningPreparation::prepareTestLin()
{
  if (beginPreparation(busyStatus().text)) endPreparation(publishSampling(SampledJob::testLin()));
}

SceneMachiningPreparation::SampledJob SceneMachiningPreparation::SampledJob::testLin()
{
  QVector<V6d> increments(TestLinCycles + TestLinSettleCycles, V6d::Zero());
  for (int cycle = 0; cycle < TestLinCycles; ++cycle) increments[cycle][0] = TestLinStep;
  const QString id = QStringLiteral("test_lin_")
      + QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMdd_HHmmss_zzz"));
  return {{SessionKind::TestLin, id, {}, {{"direction", QStringLiteral("WORLD +X")}, {"step_mm", TestLinStep},
                                           {"cycles", TestLinCycles}, {"settle_zero_cycles", TestLinSettleCycles}}},
          {increments}, tr("RSI test LIN: WORLD +X %1 mm at %2 mm/s · %3 cycles")
              .arg(TestLinCycles * TestLinStep).arg(TestLinStep / RsiCyclePeriod).arg(increments.size())};
}

SceneMachiningPreparation::SamplingResult SceneMachiningPreparation::ChamferSource::sample(const QString& pathName) const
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
  inputs.insert("path_name", pathName);
  inputs.insert("path_id", qint64(pathId));
  inputs.insert("shared_data_sha256", QString::fromLatin1(QCryptographicHash::hash(contents, QCryptographicHash::Sha256).toHex()));
  // One line for the footer status bar. One multi-argument substitution keeps a
  // '%' in the user-editable path name literal.
  const QString summary = tr("RSI: %1 · %2 cycles · %3 s · offset up to %4 mm, %5°")
      .arg(pathName, QString::number(stream.increments.size()),
           QString::number(stream.duration, 'f', 3),
           QString::number(stream.maximumTranslationOffset, 'f', 3),
           QString::number(stream.maximumRotationOffset, 'f', 3));
  SampledJob job{{SessionKind::Chamfer, stream.diagnosticId,
                  {{"plan.csv", std::move(stream.plan)}, {"shared_data.txt", std::move(contents)}}, std::move(inputs)},
                 {}, summary};
  if (promote) job.streams.append(std::move(stream.increments));
  return job;
}

void SceneMachiningPreparation::finishPreparation()
{
  if (!m_future.valid() || m_future.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
  m_timer.stop();
  endPreparation(publishSampling(m_future.get()));
}

void SceneMachiningPreparation::endPreparation(const QString& error)
{
  if (m_archive) {
    m_archive.reset();
    if (!error.isEmpty()) m_chamferSample = {(m_chamferSample.text + QLatin1Char(' ') + error).trimmed(), Status::Error};
  } else {
    if (!m_recorder->armedJob()) {
      m_source.reset();
      m_scan.releaseSampling();
    }
    setError(error);
  }
  m_preparing = false;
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
  const QByteArray bytes = calibrationData(job, motion->robot().timing);
  SessionJob record{source.kind, job.diagnosticId,
                    {{"plan.csv", std::move(job.plan)}, {scan ? QStringLiteral("scan_data.txt") : QStringLiteral("calibration_data.txt"), bytes}},
                    calibrationInputs(job, *motion, scan), std::move(job.scanSearches)};
  record.inputs.insert("robot_model", QStringLiteral("KUKA KR10 R1420"));
  record.inputs.insert("home_joints_deg", recordArray(motion->robot().model.qHome.data(), 6));
  const auto digest = QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex();
  record.inputs.insert(scan ? "scan_data_sha256" : "calibration_data_sha256", QString::fromLatin1(digest));
  record.inputs.insert("measuring_setup", source.probeInputs);
  if (!scan) {
    record.inputs.insert("sphere_placement", source.spherePlacement);
    record.inputs.insert("sphere_source", source.spherePlacement.value("observations").toObject().value("source"));
    record.inputs.insert("gauge_model_sha256", motion->plan().gauge->modelSha256);
    record.inputs.insert("gauge_length_mm", 22.0);
    record.inputs.insert("gauge_reference", QStringLiteral("nominal"));
  } else {
    record.inputs.insert("ball_radius_mm", motion->plan().scanBallRadius);
    record.inputs.insert("joint_speed_limits_deg_s", recordArray(motion->robot().timing.jointSpeed.data(), 6));
    if (motion->plan().gauge) record.inputs.insert("group", motion->plan().passes.front().group);
    const auto compensation = source.compensationInputs();
    if (const auto* error = std::get_if<QString>(&compensation)) {
      if (!motion->plan().gauge) return *error;
      record.inputs.insert("scan_setup_error", *error);
    } else {
      const auto& fields = std::get<QJsonObject>(compensation);
      for (auto it = fields.begin(); it != fields.end(); ++it) record.inputs.insert(it.key(), it.value());
    }
  }
  return SampledJob{std::move(record), {},
                    tr("RSI Sampling: %1 touches · %2 steps").arg(job.touchCount).arg(job.steps.size()), std::move(job.profiles)};
}

QString SceneMachiningPreparation::publishSampling(SamplingResult result)
{
  if (!m_pendingSamplingError.isEmpty()) return m_pendingSamplingError;
  if (const QString error = m_archive ? chamferPathStatus(true).text : sourceError(); !error.isEmpty()) return error;
  if (const auto status = replacementStatus(); !status.text.isEmpty()) return status.text;
  if (const auto* error = std::get_if<QString>(&result)) return *error;
  auto& job = std::get<SampledJob>(result);
  auto& record = job.record;
  SceneObject* object = nullptr;
  if (record.kind == SessionKind::Scan) {
    object = m_scene->findObject(m_source->scanPathId);
    record.inputs = m_scan.samplingInputs(object->touchPath()->source, std::move(record.inputs));
  }
  if (record.kind != SessionKind::TestLin) {
    if (!m_archive) record.inputs.insert("path_name", m_calibration->selectedObject()->name());
    if (record.kind == SessionKind::Chamfer && m_archive->promote) record.inputs.insert("spin_up_s", commissionedSpinUp(record));
    const auto saved = m_recorder->saveSampledPlan(record);
    if (!saved.error.isEmpty()) return saved.error;
    const QString folder = QDir::toNativeSeparators(saved.folder);
    if (record.kind == SessionKind::Chamfer) {
      m_chamferSample = {tr("Sampling record: %1 · %2 · %3").arg(folder, record.jobId, job.summary)};
      if (!m_archive->promote || !m_run.controllerIdle()) {
        m_chamferSample.text = tr("Archive only · %1").arg(m_chamferSample.text);
        return {};
      }
      if (const auto status = replacementStatus(); !status.text.isEmpty()) return status.text;
      if (const auto status = chamferPathStatus(true); !status.text.isEmpty()) return status.text;
      if (const auto error = clearPrepared(); !error.isEmpty()) return error;
      if (!m_pendingSamplingError.isEmpty()) return m_pendingSamplingError;
      job.summary = m_chamferSample.text;
    }
    if (record.kind == SessionKind::Calibration) {
      m_lastCalibrationRecord = folder;
      if (!measuredCalibration(record) || !m_run.rsiConnected()) return {};
    }
    const auto& file = record.files.constLast();
    if (const QString error = saveJobFile(JobsDirectory + file.name, file.contents); !error.isEmpty()) return error;
  }
  m_summary = std::move(job.summary);
  m_recorder->arm(record);
  if (record.kind == SessionKind::Chamfer) {
    m_chamferSample.text = tr("Waiting for RSI table confirmation · %1").arg(m_summary);
    m_installDeadline.start(2000);
  }
  emit correctionsReady(job.streams, {record.kind, record.jobId, {}}, job.profiles);
  if (object) object->setScanSamplingInput({{"job_id", record.jobId}, {"scan_data_sha256", record.inputs.value("scan_data_sha256")}});
  emit preparedChanged();
  return {};
}

QString SceneMachiningPreparation::clearPrepared()
{
  if (m_run.active()) return tr("The previous probe run still owns the controller job.");
  m_installDeadline.stop();
  emit retireCorrections();
  // Without a stream KRL must not find frames from another or older path.
  QStringList errors;
  for (const auto name : {"shared_data.txt", "scan_data.txt", "calibration_data.txt"}) {
    const QString path = JobsDirectory + QLatin1String(name);
    QFile file(path);
    if (file.remove()) continue;
    // A failed metadata lookup (for example access denied) cannot establish that the file is absent.
    std::error_code statusError;
    if (std::filesystem::symlink_status(path.toStdWString(), statusError).type() != std::filesystem::file_type::not_found)
      errors.append(tr("Cannot remove %1: %2").arg(QDir::toNativeSeparators(path), file.errorString()));
  }
  const QString error = errors.join(QLatin1Char(' '));
  if (!error.isEmpty()) qInfo().noquote() << "[ERROR] RSI Sampling:" << error;
  m_scan.releaseSampling();
  auto* scan = m_source && m_source->kind == SessionKind::Scan ? m_scene->findObject(m_source->scanPathId) : nullptr;
  const bool wasPrepared = m_recorder && m_recorder->armedJob();
  m_source = {};
  m_summary.clear();
  // At shutdown the recorder still needs the job to write the RSI device's final capture.
  if (m_recorder && !m_shuttingDown) m_recorder->disarm();
  if (scan) scan->setScanSamplingInput({});
  if (wasPrepared) emit preparedChanged();
  return error;
}

void SceneMachiningPreparation::setError(const QString& error)
{
  if (m_error == error) return;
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
  m_archive.reset();
  m_preparing = false;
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
}

void SceneMachiningPreparation::attachRecorder(SessionRecorder* recorder)
{
  Q_ASSERT(recorder && !m_recorder && recorder->thread() == thread());
  m_recorder = recorder;
  m_run.attachRecorder(recorder);
  m_scan.attachRecorder(recorder, &m_run);
  connect(recorder, &SessionRecorder::probeArchiveWritten, this, &SceneMachiningPreparation::onCalibrationArchiveWritten);
}

StatusMessage SceneMachiningPreparation::interruptionStatus() const
{
  if (m_run.canResume()) {
    if (const auto reason = physicalRouteStatus(); !reason.text.isEmpty()) return {reason.text, Status::Error};
    if (const auto reason = sourceError(); !reason.isEmpty()) return {reason, Status::Error};
  }
  return m_run.interruptionStatus();
}

bool SceneMachiningPreparation::canResumeCalibration() const
{
  return !m_scan.reviewing() && m_run.canResume() && physicalRouteStatus().text.isEmpty() && sourceError().isEmpty();
}

void SceneMachiningPreparation::resumeCalibration()
{
  Q_ASSERT(QThread::currentThread() == thread());
  if (!canResumeCalibration()) return;
  if (const auto error = jobFileError(*m_recorder->armedJob()); !error.isEmpty()) { setError(error); return; }
  m_run.resume();
}

StatusMessage SceneMachiningPreparation::physicalRouteStatus() const
{
  const auto& probe = m_source;
  const auto* job = m_recorder ? m_recorder->armedJob() : nullptr;
  if (!job || !probe || job->kind != probe->kind || !probe->motion)
    return {tr("The sampled probe job is unavailable."), Status::Error};
  const auto& plan = probe->motion->plan();
  if (job->kind == SessionKind::Scan && !plan.gauge)
    return {tr("Physical Sphere Scan is unavailable."), Status::Error};
  if (!plan.gauge || plan.gauge->source != QStringLiteral("measured"))
    return {tr("Physical motion requires a measured workpiece placement."), Status::Guidance};
  if (job->kind == SessionKind::Calibration) {
    if (!plan.sphere || plan.gauge->workpieceId != ProbeGaugeMount::GaugeKey || !measuredCalibration(*job))
      return {tr("Physical calibration requires measured SPH25 and EG22 placements."), Status::Guidance};
  } else {
    const auto* object = m_scene->findObject(probe->scanPathId);
    const auto* path = object ? object->touchPath() : nullptr;
    if (!path || probe->scanPathId != m_calibration->selectedScanId() || path->motion != probe->motion
        || path->samplingInput.value("job_id").toString() != job->jobId
        || job->inputs.value("workpiece_id") != plan.gauge->workpieceId
        || path->samplingInput.value("scan_data_sha256") != job->inputs.value("scan_data_sha256"))
      return {tr("Select the Scan Path belonging to the armed job."), Status::Error};
    // The Scan sampler checked all three native roles, distinct faces, common group and DAT capacity.
    if (plan.passes.size() != 3 || plan.passes.front().group != 2 || plan.searchFeed() != 1.0)
      return {tr("Physical Scan requires three G2 planar passes at 1 mm/s."), Status::Error};
    if (!job->inputs.contains("compensation_radius_mm"))
      return {job->inputs.value("scan_setup_error").toString(tr("Invalid probe compensation.")), Status::Error};
    if (plan.gauge->external()) {
      const auto* mount = m_calibration->placement().mount(path->source.target);
      if (!mount || !(*mount == *plan.gauge) || mount->placementRecord.value("model") != "BlankHoles"
          || path->source.modelSha256 != QStringLiteral("8398f6931d4cebb33a198763bb7d3647766f5a6335bbca87c7d5d96c704e578f")
          || mount->imported.fileSha256 != QStringLiteral("c8967f0f12a97198a1078c01914e80f5b4d897515207e6fb579252abd2e35c2f"))
        return {tr("Physical external Scan requires the verified BlankHoles STEP and mounted instance."), Status::Error};
      const auto primary = probe->probeInputs.value("primary").toObject();
      const auto compensation = ProbeSettingsIo::scanCompensation(primary, primary.value("referenceSphereRadiusMm").toDouble(), 2);
      if (const auto* error = std::get_if<QString>(&compensation)) return {*error, Status::Error};
      const auto expected = m_scan.samplingInputs(path->source, std::get<QJsonObject>(compensation));
      if (expected.value("compensation_basis") != "EG22")
        return {tr("Physical BlankHoles Scan requires the applied EG22 G2 radius."), Status::Error};
      for (auto it = expected.begin(); it != expected.end(); ++it)
        if (job->inputs.value(it.key()) != it.value())
          return {tr("BlankHoles sampled input %1 changed. Run RSI Sampling again.").arg(it.key()), Status::Error};
      static const std::optional<BlankHolesLimits> qualified; // Populated only from workplace qualification.
      if (!qualified)
        return {tr("BlankHoles mounting, face regions and travel clearances await physical qualification."), Status::Guidance};
      if (m_run.active() && !qualified->resumeQualified)
        return {tr("BlankHoles Resume awaits qualification for this mounting."), Status::Guidance};
      if (const auto status = qualified->routeStatus(*probe); !status.text.isEmpty()) return status;
    } else if (path->source.target != m_calibration->placement().objectId() || plan.gauge->workpieceId != SceneWorkpiece::GaugeKey
               || path->source.modelSha256 != QStringLiteral("79641b3d7e872f541faec374c214a54008db0667a305e145c513baa32e227271"))
      return {tr("Physical fixture Scan requires the commissioned built-in EG22."), Status::Error};
  }
  if (!m_run.installed(job->jobId)) return {tr("The sampled probe stream is not installed on the connected RSI device."), Status::Error};
  return {};
}

quint32 SceneMachiningPreparation::sampledScanId() const
{
  return m_source && m_source->kind == SessionKind::Scan && m_recorder->armedJob() ? m_source->scanPathId : 0;
}

StatusMessage SceneMachiningPreparation::probeStartStatus(SessionKind kind) const
{
  if (kind == SessionKind::Calibration) {
    if (const auto reason = calibrationAvailabilityStatus(); !reason.text.isEmpty()) return reason;
    if (!calibrationPrepared()) return {tr("No live calibration job is prepared."), Status::Guidance};
  } else {
    if (const auto reason = scanSamplingStatus(); !reason.text.isEmpty()) return reason;
    if (sampledScanId() != m_calibration->selectedScanId())
      return {tr("Run RSI Sampling for the selected Scan Path."), Status::Guidance};
  }
  if (const auto reason = physicalRouteStatus(); !reason.text.isEmpty()) return reason;
  if (!m_run.plcReady()) return {tr("The PLC is not ready to start the probe program."), Status::Guidance};
  return {};
}

void SceneMachiningPreparation::startProbe(SessionKind kind)
{
  Q_ASSERT(QThread::currentThread() == thread());
  if (const auto reason = probeStartStatus(kind); !reason.text.isEmpty()) { setError(reason.text); return; }
  const QString stale = sourceError();
  if (!stale.isEmpty()) {
    const QString cleanup = clearPrepared();
    setError(stale + QLatin1Char(' ') + cleanup);
    return;
  }
  const SessionJob& job = *m_recorder->armedJob();
  if (!m_run.open(m_source->motion, calibrationTouchCount())) return;
  setError({});
  m_run.start(jobFileError(job));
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
  m_recorder->addFile({"residual_sets.csv", residualSetsCsv(*result.fit)});
  m_recorder->setResult(resultObject(*result.fit));
  m_candidate = CalibrationCandidate{m_recorder->sessionAttempt(), std::move(*result.fit), inputs, {}};
}

void SceneMachiningPreparation::onCalibrationArchiveWritten(const RecordWriteResult& result)
{
  if (result.attempt.kind == SessionKind::Chamfer) {
    if (result.error.isEmpty()) {
      m_chamferSample = {tr("Machining record: %1").arg(QDir::toNativeSeparators(result.folder))};
    } else {
      m_failedArchives.append(result.attempt);
      m_chamferSample = {tr("Machining archive failed: %1").arg(result.error), Status::Error};
    }
    emit availabilityChanged();
    return;
  }
  if (!m_candidate || !(m_candidate->attempt == result.attempt) || !m_candidate->archiveError.isEmpty()) return;
  if (!result.error.isEmpty()) {
    m_candidate->archiveError = result.error;
    emit calibrationArchiveErrorChanged();
    return;
  }
  const auto candidate = std::exchange(m_candidate, std::nullopt);
  const QString error = m_calibration->recordCalibrationResult(candidate->fit, QFileInfo(result.folder).fileName(),
                                                               candidate->attempt.jobId, candidate->inputs.value("sphere_radius_mm").toDouble());
  if (error.isEmpty()) emit calibrationRunFinished({});
  emit availabilityChanged();
}

void SceneMachiningPreparation::retryMachiningArchive()
{
  if (m_shuttingDown || m_failedArchives.isEmpty()) return;
  m_recorder->retryProbeArchive(m_failedArchives.takeFirst());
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
  const QString cleanup = clearPrepared();
  setError(cleanup.isEmpty() ? m_run.error() : (m_run.error() + QLatin1Char(' ') + cleanup).trimmed());
}

bool SceneMachiningPreparation::calibrationPrepared() const
{
  const auto* job = m_recorder ? m_recorder->armedJob() : nullptr;
  return job && job->kind == SessionKind::Calibration;
}
