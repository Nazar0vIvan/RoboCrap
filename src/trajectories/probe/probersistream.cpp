#include "trajectories/probersistream.h"

#include "../motion/rsicoordinates.h"
#include "../motion/tcpsolver.h"
#include "geometry/utils.h"
#include "geometry/endgaugefit.h"
#include "kinematics/kr10kinematics.h"

#include <QDateTime>
#include <QStringList>
#include <QUuid>

#include <algorithm>
#include <utility>

namespace {

using namespace RoboCrap3D;

constexpr qsizetype StepLimit = 600; // Array size in RSI_Probe_Calibration.dat.

QString csvPose(const M4d& pose)
{
  QStringList fields;
  for (int axis = 0; axis < 3; ++axis) fields.append(QString::number(pose(axis, 3), 'f', 9));
  for (double angle : principalEulerDegrees(pose.block<3, 3>(0, 0))) fields.append(QString::number(angle, 'f', 9));
  return fields.join(QLatin1Char(';'));
}

class CalibrationJobSampler
{
public:
  // The saved motion outlives this worker-local sampler.
  explicit CalibrationJobSampler(const ProbeTouchMotion& motion, QStringList scanFaceNames = {})
    : m_motion(motion), m_solver(motion.robot()), m_scanFaceNames(std::move(scanFaceNames)) {}

  ProbeCalibrationRsiResult run()
  {
    const auto steps = probeMotionSteps(m_motion.plan());
    const auto& phases = m_motion.timed().phases();
    if (steps.size() != phases.size())
      return {{}, QStringLiteral("The probe path has %1 phases for %2 motion steps. Generate it again.")
                      .arg(phases.size()).arg(steps.size())};
    if (steps.size() > StepLimit)
      return {{}, QStringLiteral("%1 steps exceed the controller DAT limit of %2.")
                      .arg(steps.size()).arg(StepLimit)};
    const auto tool = wirePose(m_motion.robot().flangeToTcp);
    if (!tool) return {{}, QStringLiteral("Cannot represent the measuring flange-to-TCP transform at six decimal places.")};
    m_job.toolCoordinates = *tool;
    const bool scan = m_motion.plan().passes.front().purpose == ProbeTouchPurpose::Scan;
    m_job.diagnosticId = scan ? QStringLiteral("scan_") + QUuid::createUuid().toString(QUuid::WithoutBraces)
        : QStringLiteral("calibration_")
        + QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMdd_HHmmss_zzz"));
    for (qsizetype index = 0; index < steps.size(); ++index) {
      const QString error = appendStep(steps[index], phases[index]);
      if (!error.isEmpty()) return {{}, steps[index].phase.text(m_motion.plan()) + QStringLiteral(": ") + error};
    }
    m_job.touchCount = static_cast<int>(m_job.profiles.size());
    m_job.plan = (QStringLiteral("touch;search_step;purpose;group;repetition;pass_touch;tilt_deg;roll_deg;normal_x;"
                                 "normal_y;normal_z;start_x_mm;start_y_mm;start_z_mm;start_a_deg;start_b_deg;start_c_deg;"
                                 "contact_x_mm;contact_y_mm;contact_z_mm;contact_a_deg;contact_b_deg;contact_c_deg;"
                                 "start_s;start_t;face;face_point")
                  + (!m_scanFaceNames.isEmpty() ? QStringLiteral(";pass;role;source_face;u;v;local_x_mm;local_y_mm;local_z_mm;"
                                           "direction_x;direction_y;direction_z;search_mm;overtravel_mm") : QString{})
                  + QLatin1Char('\n')
                  + m_planRows).toUtf8();
    return {std::move(m_job), {}};
  }

private:
  QString prepareStream(const ProbeMotionPhase& phase, const ChamferJointPoint& start,
                        Kr10Kinematics::IkSolution seed) const
  {
    const auto& profile = m_job.profiles.constLast();
    const int cycles = profile.timing.cycles;
    SearchSample previous;
    for (int cycle = 1; cycle <= cycles + 1; ++cycle) {
      auto next = previous;
      if (cycle <= cycles) next = profile.sample(profile.timing, cycle, previous);
      else next.increment.setZero(); // Include the transition into settle.
      if (!profile.bounded(previous, next)
          || (next.increment - previous.increment).norm() > m_motion.robot().timing.cartesianAcceleration
              * RsiCyclePeriod * RsiCyclePeriod * (1.0 + RateTolerance))
        return QStringLiteral("Search correction exceeds direction, feed or acceleration bound at cycle %1.").arg(cycle);
      if (!next.increment.isZero(0.0)) {
        M4d target = start.tcp;
        target.topRightCorner<3, 1>() += next.offset.head<3>();
        const auto solved = m_solver.solveTcp(target, seed);
        if (!solved.solution) return solved.error;
        const auto gaps = phase.clearanceAt(m_motion.plan(), solved.actualTcp.topRightCorner<3, 1>());
        if (const auto* error = std::get_if<QString>(&gaps)) return *error;
        // Check this wire interval and traversal of the same chord at the plan feed.
        const double seconds = std::min(RsiCyclePeriod, next.increment.norm() / profile.feed);
        const auto error = chamferJointSpeedError((solved.solution->q - seed.q) / seconds, m_motion.robot().timing.jointSpeed);
        if (!error.isEmpty()) return error;
        seed = *solved.solution;
      }
      previous = next;
    }
    if ((previous.offset.head<3>() - profile.distance * profile.inward).norm() > Kr10PosEps)
      return QStringLiteral("Rounded Search endpoint exceeds position tolerance.");
    return {};
  }

  QString appendStep(const ProbeMotionStep& step, const MotionPhaseRange& range)
  {
    const auto& points = m_motion.points();
    const auto kind = step.kind;
    if (range.first < 0 || range.last < range.first || range.last >= points.size()
        || range.label != step.phase.text(m_motion.plan())) return QStringLiteral("saved phase mismatch.");
    if (kind != ProbeRsiStepKind::Home && !samePose(points[range.last].tcp, step.target))
      return QStringLiteral("saved animation endpoint differs from the step target.");
    if (kind == ProbeRsiStepKind::Home) {
      m_job.steps.append(ProbeRsiStep{ProbeRsiStepKind::Home});
      return {};
    }
    if (kind == ProbeRsiStepKind::Search) {
      return appendSearch(step.phase, points[range.first]);
    }
    auto exported = poseStep(kind, points[range.last]);
    if (!exported) return QStringLiteral("the end pose cannot be represented at six decimal places.");
    if (kind == ProbeRsiStepKind::Circ) {
      const auto auxiliary = arcMidpoint(points[range.first], points[range.last]);
      if (!auxiliary) return QStringLiteral("no CIRC auxiliary point (arc of 180 degrees or rounding).");
      exported->auxiliary = *auxiliary;
    }
    m_job.steps.append(*exported);
    return {};
  }

  // The touch's profile, Search step and plan.csv row share one global touch number.
  QString appendSearch(const ProbeMotionPhase& phase, const ChamferJointPoint& start)
  {
    const ProbeTouchPlan& plan = m_motion.plan();
    const ProbeTouchPass& pass = plan.passes[phase.pass];
    const ProbeTouch& touch = pass.touches[phase.touch - 1];
    const auto profile = probeSearchProfile(touch, plan.searchFeed());
    if (const auto* error = std::get_if<QString>(&profile)) return *error;
    if (!samePose(start.tcp, touch.start)) return QStringLiteral("Search start differs from the saved approach.");
    const auto& robot = m_solver.kinematics();
    const auto configuration = robot.configuration(start.joints, robot.solveFK(start.joints));
    m_job.profiles.append(std::get<ProbeSearchProfile>(profile));
    if (const auto error = prepareStream(phase, start, configuration); !error.isEmpty()) return error;
    const int number = static_cast<int>(m_job.profiles.size());
    m_job.steps.append(ProbeRsiStep{ProbeRsiStepKind::Search, number});
    const SampledProbeSearch search{m_job.steps.size(), phase.pass, phase.touch};
    static const std::array<const char*, 4> purposes{"calibration", "verification", "gauge", "scan"};
    const QString purpose = QString::fromLatin1(purposes.at(static_cast<std::size_t>(pass.purpose)));
    m_planRows += QStringList{QString::number(number), QString::number(search.step), purpose,
                              QString::number(pass.group), QString::number(pass.repetition),
                              QString::number(search.passTouch), QString::number(touch.tilt, 'f', 6),
                              QString::number(touch.roll, 'f', 6), QString::number(touch.normal.x(), 'f', 9),
                              QString::number(touch.normal.y(), 'f', 9), QString::number(touch.normal.z(), 'f', 9),
                              csvPose(touch.start), csvPose(touch.contact), QString::number(configuration.status),
                              QString::number(configuration.turn)}.join(QLatin1Char(';'))
                  + QLatin1Char(';');
    if (pass.purpose == ProbeTouchPurpose::Scan) m_job.scanSearches.append(search);
    if (!m_scanFaceNames.isEmpty()) {
      QStringList fields{m_scanFaceNames.at(search.pass), QString{}, QString::number(search.pass + 1), pass.role,
                         QString::number(pass.sourceFace), QString::number(touch.cell.x()), QString::number(touch.cell.y())};
      for (double value : touch.localMaterialPoint) fields.append(QString::number(value, 'g', 17));
      for (double value : touch.normal) fields.append(QString::number(-value, 'f', 9));
      fields << QString::number(touch.searchDistance(), 'g', 17) << QString::number(touch.overtravel, 'g', 17);
      m_planRows += fields.join(QLatin1Char(';'));
    } else if (pass.face == ProbeFace::Sphere) {
      m_planRows += QLatin1Char(';');
    } else {
      m_planRows += QStringLiteral("%1;%2").arg(pass.face == ProbeFace::A ? "A" : "B").arg(touch.facePoint);
    }
    m_planRows += QLatin1Char('\n');
    return {};
  }

  std::optional<ProbeRsiStep> poseStep(ProbeRsiStepKind kind, const ChamferJointPoint& point) const
  {
    const auto coordinates = wirePose(point.tcp);
    if (!coordinates) return std::nullopt;
    const auto& robot = m_solver.kinematics();
    const auto configuration = robot.configuration(point.joints, robot.solveFK(point.joints));
    return ProbeRsiStep{kind, 0, *coordinates, V6d::Zero(), configuration.status, configuration.turn};
  }

  // Start-shell point halfway along the transfer arc about the sphere centre, with the target's
  // orientation; the plan's arcs are shorter than 180 degrees.
  std::optional<V6d> arcMidpoint(const ChamferJointPoint& start, const ChamferJointPoint& end) const
  {
    const auto& timing = m_motion.robot().timing;
    const auto chord = linearProfile(start.tcp, end.tcp, {timing.transferFeed, timing.transferAcceleration});
    if (!chord) return {};
    const auto arc = circularProfile(*chord, m_motion.plan().sphere->sphereCentre);
    if (!arc) return {};
    M4d pose = end.tcp;
    pose.col(3) = arc->target(arc->duration() / 2.0).col(3);
    return wirePose(pose);
  }

  const ProbeTouchMotion& m_motion;
  ChamferTcpSolver m_solver;
  QStringList m_scanFaceNames;
  ProbeCalibrationRsi m_job;
  QString m_planRows;
};

} // namespace

ProbeCalibrationRsiResult sampleProbeCalibrationRsi(const ProbeTouchMotion& motion)
{
  const auto& plan = motion.plan();
  if (!plan.sphere || !plan.gauge || !plan.touchCount(ProbeTouchPurpose::Calibration)
      || !plan.touchCount(ProbeTouchPurpose::Verification) || !plan.touchCount(ProbeTouchPurpose::Gauge))
    return {{}, QStringLiteral("Generate the combined sphere and EG22 calibration path.")};
  return CalibrationJobSampler(motion).run();
}

ProbeCalibrationRsiResult sampleProbeScanRsi(const ProbeTouchMotion& motion)
{
  const auto& plan = motion.plan();
  if (!plan.gauge) {
    if (!plan.sphereScan()) return {{}, QStringLiteral("Sphere Scan requires the G1 and G2 Verification passes in order.")};
    return CalibrationJobSampler(motion).run();
  }
  if (plan.passes.size() != 3)
    return {{}, QStringLiteral("Generate the three-plane Scan Path.")};
  const int group = plan.passes.front().group;
  for (int face = 0; face < 3; ++face) {
    const auto& pass = plan.passes[face];
    if (pass.purpose != ProbeTouchPurpose::Scan || pass.face != ProbeFace::Refine
        || pass.group != group || (group != 1 && group != 2))
      return {{}, QStringLiteral("The three scan passes must use the same G1 or G2 orientation.")};
    const QString role = QStringLiteral("%1Plane").arg(QStringLiteral("XYZ").at(face));
    if (pass.role != role || pass.sourceFace < 1 || pass.sourceFace == plan.passes[(face + 1) % 3].sourceFace
        || pass.touches.size() < 3)
      return {{}, QStringLiteral("%1 requires a distinct CAD face and at least three planned touches.").arg(role)};
  }
  return CalibrationJobSampler(motion, EndGaugeObservations::scanFaceNames(plan.gauge->external())).run();
}
