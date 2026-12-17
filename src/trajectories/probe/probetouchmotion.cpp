#include "trajectories/probetouchmotion.h"

#include "../motion/motionbuilder.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

using namespace RoboCrap3D;

namespace {

constexpr double ClearanceTolerance = 0.001; // mm; covers the 1e-4 mm FK reconstruction of stored poses.

struct BuildResult
{
  std::optional<TimedMotion> motion;
  ProbeClearances clearances;
  QString error;
};

// Segments inside the start shell, exempt from the sphere clearance check.
bool touchSegment(ProbeSegment segment)
{
  return segment == ProbeSegment::Approach || segment == ProbeSegment::Retract;
}

// Only the nominal prefix of the full Search belongs to playback.
class SearchPath final : public TimedPath
{
public:
  SearchPath(const ProbeTouch& touch, const ProbeSearchProfile& search, const QString& label)
    : m_touch(touch), m_search(search), m_label(label) {}

  PathSchedule schedule() const override
  {
    PathSchedule result;
    const auto& law = m_search.timing;
    const double end = law.cruiseTime(law.length - m_touch.overtravel);
    const int rampCycles = static_cast<int>(std::round(law.ramp / RsiCyclePeriod));
    if (rampCycles >= MaximumScheduledPoints) return {{}, {}, QStringLiteral("Search ramp exceeds preview capacity.")};
    for (int cycle = 1; cycle <= rampCycles; ++cycle) result.times.append(cycle * RsiCyclePeriod);
    if (result.times.isEmpty() || end > result.times.back()) result.times.append(end);
    result.phases.append({result.times.size(), m_label});
    return result;
  }

  std::optional<PathTarget> target(qsizetype, double seconds) const override
  {
    const auto& law = m_search.timing;
    const double gap = law.length - m_touch.overtravel;
    if (seconds >= law.cruiseTime(gap)) return PathTarget{m_touch.contact, 1.0};
    const double distance = law.length * law.progress(seconds);
    M4d pose = m_touch.start;
    pose.topRightCorner<3, 1>() += distance * m_search.inward;
    return PathTarget{pose, distance / gap};
  }

private:
  const ProbeTouch& m_touch;
  const ProbeSearchProfile& m_search;
  const QString& m_label;
};

// Builds the timed points of one touch plan; borrows the plan and the worker-owned robot setup.
class TouchMotionBuilder
{
public:
  TouchMotionBuilder(const ProbeTouchPlan& plan, const MotionRobotSetup& robot)
    : m_plan(plan), m_robot(robot), m_motion(robot) {}

  BuildResult build()
  {
    for (const auto& step : probeMotionSteps(m_plan)) {
      const qsizetype first = m_motion.points().size() - 1;
      QString error = append(step);
      if (error.isEmpty() && step.kind == ProbeRsiStepKind::Ptp) {
        const auto& plane = m_plan.passes[step.phase.pass].entryClearancePlane;
        if (plane) error = entryClearanceError(*plane, first);
      }
      if (error.isEmpty()) error = clearanceError(step.phase, first);
      if (error.isEmpty()) continue;
      // MotionBuilder errors already start with the phase text.
      const QString label = step.phase.text(m_plan);
      return {std::nullopt, {}, error.startsWith(label) ? error : label + QStringLiteral(": ") + error};
    }
    return {m_motion.finish(), m_clearances, {}};
  }

private:
  QString append(const ProbeMotionStep& step)
  {
    const QString label = step.phase.text(m_plan);
    if (step.kind == ProbeRsiStepKind::Home) return m_motion.appendPtp(m_motion.home(), label);
    if (step.kind == ProbeRsiStepKind::Ptp) {
      const auto solved = m_motion.solver().solveTcp(step.target, m_motion.seed());
      if (!solved.solution) return solved.error;
      return m_motion.appendPtp(*solved.solution, label);
    }
    const auto& timing = m_robot.timing;
    if (step.kind == ProbeRsiStepKind::Search) {
      const auto& touch = m_plan.passes[step.phase.pass].touches[step.phase.touch - 1];
      const auto search = probeSearchProfile(touch, m_plan.searchFeed());
      if (const auto* error = std::get_if<QString>(&search)) return *error;
      return m_motion.appendPath(SearchPath(touch, std::get<ProbeSearchProfile>(search), label),
                                 MotionInterpolation::JointLinear);
    }
    const LinearLimits limits{timing.transferFeed, timing.transferAcceleration};
    auto profile = linearProfile(m_motion.points().back().tcp, step.target, limits);
    // Transfers are CIRC arcs on the start shell around the sphere centre.
    if (profile && step.kind == ProbeRsiStepKind::Circ)
      profile = circularProfile(*profile, m_plan.sphere->sphereCentre);
    if (!profile) return QStringLiteral("Invalid or degenerate LIN or CIRC profile.");
    return m_motion.appendPath(TransferPath(*profile, label), MotionInterpolation::Spline);
  }

  // PTP traverses a straight line in joint coordinates. Over one stored interval, using joint
  // fraction 0..1, each rotated link's second derivative is bounded by its length times the
  // square of the sum of absolute joint rotations (radians). The chord error is at most M/8
  // for a second derivative bounded by M. This also bounds the error in signed plane height.
  QString entryClearanceError(const V4d& plane, qsizetype first) const
  {
    double length = m_robot.flangeToTcp.topRightCorner<3, 1>().norm();
    for (const auto& joint : m_robot.model.joints)
      length += joint.localTransform.topRightCorner<3, 1>().norm();
    const auto& points = m_motion.points();
    double previous = plane.dot(points[first].tcp.col(3));
    for (qsizetype i = first + 1; i < points.size(); ++i) {
      const double height = plane.dot(points[i].tcp.col(3));
      const double angle = (points[i].joints - points[i - 1].joints).cwiseAbs().sum() * GeomConst::DegToRad;
      const double margin = std::min(previous, height) - length * angle * angle / 8.0;
      if (!(margin >= 0.0))
        return QStringLiteral("Cannot maintain the required ball clearance above the gauge top "
                              "during reorientation at %1 to %2 s (clearance margin %3 mm).")
            .arg(points[i - 1].time).arg(points[i].time).arg(margin, 0, 'f', 3);
      previous = height;
    }
    return {};
  }

  // The final HOME move belongs to the last fixture. The move to a new fixture belongs to its entry pass.
  QString clearanceError(const ProbeMotionPhase& phase, qsizetype first)
  {
    const auto& pass = phase.pass < 0 ? m_plan.passes.back() : m_plan.passes[phase.pass];
    const bool scan = pass.purpose == ProbeTouchPurpose::Scan;
    if (!scan && pass.face != ProbeFace::Sphere) return {};
    const auto& points = m_motion.points();
    for (qsizetype i = first + (scan ? 0 : 1); i < points.size(); ++i) {
      const auto& point = points[i];
      const auto checked = phase.clearanceAt(m_plan, point.tcp.topRightCorner<3, 1>());
      if (const auto* error = std::get_if<QString>(&checked)) return *error + QStringLiteral(" at %1 s").arg(point.time);
      const auto& gaps = std::get<ProbeClearances>(checked);
      m_clearances.strut = std::min(m_clearances.strut, gaps.strut);
      m_clearances.transfer = std::min(m_clearances.transfer, gaps.transfer);
    }
    return {};
  }

  const ProbeTouchPlan& m_plan;
  const MotionRobotSetup& m_robot;
  MotionBuilder m_motion;
  ProbeClearances m_clearances;
};

} // namespace

std::variant<ProbeClearances, QString> ProbeMotionPhase::clearanceAt(const ProbeTouchPlan& plan, const V3d& ball) const
{
  const auto& owner = pass < 0 ? plan.passes.back() : plan.passes[pass];
  const bool scan = owner.purpose == ProbeTouchPurpose::Scan;
  ProbeClearances gaps;
  const double required = ProbeApproachGap - ClearanceTolerance;
  if (scan && plan.tableTop) {
    const double gap = plan.tableTop->exteriorDistance(ball) - plan.scanBallRadius;
    if (!(gap >= required)) return QStringLiteral("Ball clearance to table top %1 mm is below %2 mm.").arg(gap).arg(required);
  }
  if (!plan.sphere || (!scan && owner.face != ProbeFace::Sphere)) return gaps;
  gaps.strut = plan.sphere->strutClearance(ball);
  if (!(gaps.strut >= required)) return QStringLiteral("Strut clearance %1 mm is below %2 mm.").arg(gaps.strut).arg(required);
  if (owner.face == ProbeFace::Sphere && touchSegment(segment)) return gaps;
  gaps.transfer = (ball - plan.sphere->sphereCentre).norm() - plan.sphere->contactDistance();
  if (!(gaps.transfer >= required)) return QStringLiteral("Sphere clearance %1 mm is below %2 mm.").arg(gaps.transfer).arg(required);
  return gaps;
}

std::variant<ProbeSearchProfile, QString> probeSearchProfile(const ProbeTouch& touch, double feed)
{
  const V3d delta = (touch.start - touch.contact).topRightCorner<3, 1>();
  const double gap = delta.norm();
  ProbeSearchProfile profile{-touch.normal, gap + touch.overtravel, feed, {}};
  const auto timing = profile.fromRest(0.0);
  if (!timing || !rigid(touch.start) || !rigid(touch.contact)
      || (touch.start - touch.contact).topLeftCorner<3, 3>().cwiseAbs().maxCoeff() > Kr10RotEps
      || !(gap > 0.0 && touch.overtravel >= 0.0 && std::abs(touch.normal.norm() - 1.0) < 1e-9)
      || !((delta - gap * touch.normal).norm() <= Kr10PosEps)
      || timing->cruise <= 0.0 || 0.5 * timing->peak * timing->ramp > std::min(gap, touch.overtravel)
      || timing->phase(static_cast<int>(std::ceil(timing->cruiseTime(gap) / RsiCyclePeriod))) != SearchPhase::Cruise)
    return QStringLiteral("Cannot prepare a full-feed contact at %1 mm/s with gap %2 mm and overtravel %3 mm.")
        .arg(feed).arg(gap).arg(touch.overtravel);
  profile.timing = *timing;
  return profile;
}

QVector<ProbeMotionStep> probeMotionSteps(const ProbeTouchPlan& plan)
{
  QVector<ProbeMotionStep> steps;
  for (int index = 0; index < plan.passes.size(); ++index) {
    const ProbeTouchPass& pass = plan.passes[index];
    const auto* previous = index > 0 ? &plan.passes[index - 1] : nullptr;
    const M4d& first = pass.touches.front().start;
    const auto transfer = pass.face == ProbeFace::Sphere ? ProbeRsiStepKind::Circ : ProbeRsiStepKind::Lin;
    if (!previous || pass.group != previous->group || pass.face != previous->face || pass.sourceFace != previous->sourceFace) {
      if (previous)
        steps.append(ProbeMotionStep{{index - 1, 0, ProbeSegment::Retreat}, ProbeRsiStepKind::Lin, previous->exit});
      const auto toEntry = previous && pass.face == ProbeFace::PlanarDatum
          ? ProbeRsiStepKind::Lin : ProbeRsiStepKind::Ptp;
      const ProbeMotionPhase entryPhase{index, 0, ProbeSegment::ToEntry};
      const bool betweenPlanarFaces = previous && pass.face == ProbeFace::PlanarDatum
          && previous->face == pass.face && previous->group == pass.group;
      if (betweenPlanarFaces) {
        const V3d& normal = previous->touches.back().normal;
        const V3d entryToExit = (previous->exit - pass.entry).topRightCorner<3, 1>();
        M4d intermediate = pass.entry;
        intermediate.topRightCorner<3, 1>() += normal * normal.dot(entryToExit);
        if (!samePose(previous->exit, intermediate) && !samePose(intermediate, pass.entry))
          steps.append(ProbeMotionStep{entryPhase, ProbeRsiStepKind::Lin, intermediate});
      }
      if (!betweenPlanarFaces || !samePose(steps.constLast().target, pass.entry))
        steps.append(ProbeMotionStep{entryPhase, toEntry, pass.entry});
      steps.append(ProbeMotionStep{{index, 0, ProbeSegment::Descend}, ProbeRsiStepKind::Lin, first});
    } else if (first != previous->touches.back().start) {
      steps.append(ProbeMotionStep{{index, 1, ProbeSegment::Transfer}, transfer, first});
    }
    int number = 0;
    for (const ProbeTouch& touch : pass.touches) {
      ++number;
      if (number > 1) steps.append(ProbeMotionStep{{index, number, ProbeSegment::Transfer}, transfer, touch.start});
      steps.append(ProbeMotionStep{{index, number, ProbeSegment::Approach}, ProbeRsiStepKind::Search, touch.contact});
      steps.append(ProbeMotionStep{{index, number, ProbeSegment::Retract}, ProbeRsiStepKind::Lin, touch.start});
    }
  }
  steps.append(ProbeMotionStep{{static_cast<int>(plan.passes.size()) - 1, 0, ProbeSegment::Retreat}, ProbeRsiStepKind::Lin,
                               plan.passes.back().exit});
  steps.append(ProbeMotionStep{{-1, 0, ProbeSegment::ReturnHome}, ProbeRsiStepKind::Home, M4d::Identity()});
  return steps;
}

QString ProbeMotionPhase::text(const ProbeTouchPlan& plan) const
{
  static const std::array<const char*, 7> names{"to entry", "descend", "transfer", "approach", "retract",
                                                "retreat", "return HOME"};
  const QString name = QString::fromLatin1(names[static_cast<std::size_t>(segment)]);
  if (pass < 0 && (plan.passes.isEmpty() || plan.passes.back().face != ProbeFace::PlanarDatum))
    return QStringLiteral("Exit: ") + name;
  const ProbeTouchPass& owner = pass < 0 ? plan.passes.back() : plan.passes[pass];
  if (owner.face == ProbeFace::PlanarDatum) {
    const bool leaving = segment == ProbeSegment::Retreat || segment == ProbeSegment::ReturnHome;
    const auto cell = touch > 0 ? owner.touches[touch - 1].cell : (leaving ? owner.touches.back() : owner.touches.front()).cell;
    return QStringLiteral("%1 (%2,%3): %4").arg(owner.label()).arg(cell.x()).arg(cell.y()).arg(name);
  }
  if (touch > 0 && owner.purpose == ProbeTouchPurpose::Gauge)
    return QStringLiteral("%1, point %2: %3").arg(owner.label()).arg(owner.touches[touch - 1].facePoint).arg(name);
  if (touch > 0)
    return QStringLiteral("%1, touch %2/%3: %4").arg(owner.label()).arg(touch).arg(owner.touches.size()).arg(name);
  return owner.label() + QStringLiteral(": ") + name;
}

std::variant<M4d, QString> ProbeTouchMotion::measuredTcp(const V6d& joints) const
{
  const auto& setup = robot();
  const auto error = jointPositionError(joints, setup.model);
  if (!error.isEmpty()) return error;
  const M4d tcp = Kr10Kinematics(setup.model).solveFK(joints).back() * setup.flangeToTcp;
  if (!tcp.allFinite()) return QStringLiteral("Measured TCP pose is not finite.");
  return tcp;
}

QVector<ProbeScanObservation> ProbeTouchMotion::acquireScan(const QVector<SampledProbeSearch>& searches,
                                                          const QVector<ProbeTouchDetection>& detections) const
{
  QVector<ProbeScanObservation> rows;
  rows.reserve(detections.size());
  qsizetype previousStep = 0;
  int pass = 0, local = 1;
  for (const auto& detection : detections) {
    auto& row = rows.emplaceBack();
    row.detection = detection;
    const auto pose = measuredTcp(detection.joints);
    if (const auto* tcp = std::get_if<M4d>(&pose)) row.centre = tcp->topRightCorner<3, 1>();
    const auto search = searches.value(static_cast<qsizetype>(detection.touch) - 1);
    if (search.step < 1 || search.step > m_timed.phases().size() || search.pass < 0
        || search.pass >= m_plan.passes.size() || search.passTouch < 1
        || search.passTouch > m_plan.passes[search.pass].touches.size()) {
      row.error = QStringLiteral("No sampled Approach for touch %1.").arg(detection.touch);
      continue;
    }
    const ProbeMotionPhase approach{search.pass, search.passTouch, ProbeSegment::Approach};
    if (search.step <= previousStep || search.pass != pass || search.passTouch != local
        || m_timed.phases().at(search.step - 1).label != approach.text(m_plan)) {
      row.error = QStringLiteral("Mismatched SEARCH step or pass at touch %1.").arg(detection.touch);
      continue;
    }
    previousStep = search.step;
    if (++local > m_plan.passes[pass].touches.size()) {
      ++pass;
      local = 1;
    }
    row.search = search;
    if (const auto* error = std::get_if<QString>(&pose)) {
      row.error = QStringLiteral("Touch %1: %2").arg(detection.touch).arg(*error);
      continue;
    }
    const auto& tcp = std::get<M4d>(pose);
    const auto& touch = m_plan.passes[search.pass].touches[search.passTouch - 1];
    const V3d delta = *row.centre - touch.start.topRightCorner<3, 1>();
    row.axialMm = -touch.normal.dot(delta);
    row.lateralMm = (delta + row.axialMm * touch.normal).norm();
    const M3d relative = touch.start.topLeftCorner<3, 3>().transpose() * tcp.topLeftCorner<3, 3>();
    row.angularDeg = Eigen::AngleAxisd(relative).angle() * GeomConst::RadToDeg;
    if (!std::isfinite(row.axialMm) || !std::isfinite(row.lateralMm) || !std::isfinite(row.angularDeg))
      row.error = QStringLiteral("Non-finite measured pose deviation at touch %1.").arg(detection.touch);
  }
  return rows;
}

ProbeTouchMotionResult ProbeTouchMotion::create(const ProbeTouchPlan& plan, const MotionRobotSetup& robot)
{
  const auto rated = ratedRobotSetup(robot);
  if (!rated.robot) return {{}, rated.error};
  if (plan.passes.isEmpty()) return {{}, QStringLiteral("The touch plan has no passes.")};
  for (const ProbeTouchPass& pass : plan.passes) {
    if (pass.touches.isEmpty()) return {{}, pass.label() + QStringLiteral(": the pass has no touches.")};
    if (pass.face == ProbeFace::Sphere && !plan.sphere) return {{}, QStringLiteral("Sphere pass without a sphere fixture.")};
  }
  auto built = TouchMotionBuilder(plan, *rated.robot).build();
  if (!built.error.isEmpty()) return {{}, built.error};
  return {ProbeTouchMotion(std::move(*built.motion), plan, built.clearances), {}};
}
