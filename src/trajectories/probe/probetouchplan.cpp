#include "trajectories/probetouchmotion.h"

#include "geometry/utils.h"
#include "../motion/jointsegments.h"

#include <QSpan>
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace {

constexpr double EntryDistance = 60.0; // mm from the sphere centre along the first normal...
constexpr double EntryRise = 80.0; // ...and this much higher.
constexpr double ExitDistance = 42.0; // mm from the sphere centre along the last normal.

// Fixed probe orientation of a group, KUKA A, B, C in deg: G1 stylus down, G2 stylus along +X (as at
// HOME), G3 stylus down with the flange turned 180 deg about it. G1 and G2 are the workpiece
// orientations; G3 adds the turn about another axis without which the ball centre is not determined.
struct GroupOrientation
{
  double a;
  double b;
  double c;
};

constexpr std::array<GroupOrientation, 3> Groups{{{180.0, 0.0, 180.0}, {0.0, 90.0, 0.0}, {0.0, 0.0, 180.0}}};

// Approach direction in the probe frame: tilt from the stylus and roll about it, deg.
struct Direction
{
  double tilt;
  double roll;
};

// Traversal order matters for strut clearance along the G2 transfer arcs.
constexpr std::array<Direction, 6> OutwardDirections{{
    {90, 60}, {30, 120}, {30, 0}, {30, 240}, {90, 300}, {90, 180}}};
constexpr std::array<Direction, 10> ReturnDirections{{
    {90, 180}, {30, 180}, {30, 120}, {90, 60}, {30, 60},
    {30, 0}, {30, 300}, {90, 300}, {30, 240}, {0, 0}}};

// Rolls offset by 30 deg from the calibration rings; touches unreachable in a group are skipped.
// Tilt 0, the tilt-15 ring, then meridians up and down; without the rolls 30 and 330, which G2
// skips at tilt 45 and above, the order stays a chain of neighbours.
constexpr std::array<Direction, 25> VerificationDirections{{
    {0, 0},
    {15, 30}, {15, 330}, {15, 270}, {15, 210}, {15, 150}, {15, 90},
    {45, 90}, {75, 90}, {90, 90}, {90, 150}, {75, 150}, {45, 150},
    {45, 210}, {75, 210}, {90, 210}, {90, 270}, {75, 270}, {45, 270},
    {45, 330}, {75, 330}, {90, 330}, {90, 30}, {75, 30}, {45, 30}}};

struct PassRow
{
  ProbeTouchPurpose purpose;
  int group;
  int repetition;
};

constexpr std::array<PassRow, 8> Passes{{{ProbeTouchPurpose::Calibration, 1, 1},
                                         {ProbeTouchPurpose::Calibration, 2, 1},
                                         {ProbeTouchPurpose::Calibration, 3, 1},
                                         {ProbeTouchPurpose::Calibration, 3, 2},
                                         {ProbeTouchPurpose::Calibration, 2, 2},
                                         {ProbeTouchPurpose::Calibration, 1, 2},
                                         {ProbeTouchPurpose::Verification, 1, 1},
                                         {ProbeTouchPurpose::Verification, 2, 1}}};

QSpan<const Direction> passDirections(const PassRow& row)
{
  if (row.purpose == ProbeTouchPurpose::Verification) return VerificationDirections;
  if (row.repetition == 1) return OutwardDirections;
  return ReturnDirections;
}

// The approach direction e = (-sin tilt cos roll, sin tilt sin roll, cos tilt) in the probe frame
// gives the outward normal n = -R e; the contact lies on n at the contact distance.
ProbeTouch makeTouch(const SphereTouchParameters& parameters, const M3d& rotation, const Direction& direction)
{
  const double tilt = direction.tilt * GeomConst::DegToRad;
  const double roll = direction.roll * GeomConst::DegToRad;
  const V3d approach(-std::sin(tilt) * std::cos(roll), std::sin(tilt) * std::sin(roll), std::cos(tilt));
  const V3d normal = -(rotation * approach);
  const V3d& centre = parameters.sphereCentre;
  const double contact = parameters.contactDistance();
  return {makeTransform(rotation, centre + (contact + ProbeApproachGap) * normal),
          makeTransform(rotation, centre + contact * normal), normal, direction.tilt, direction.roll};
}

// Both poses are offsets from a material point, expressed in BASE.
ProbeTouch planarTouchOffset(int group, const V3d& normal, double radius)
{
  const auto& angles = Groups[group - 1];
  const M3d rotation = euler2rot(angles.a, angles.b, angles.c);
  const V3d approach = -rotation.transpose() * normal;
  const double tilt = std::acos(std::clamp(approach.z(), -1.0, 1.0)) * GeomConst::RadToDeg;
  const double roll = std::atan2(approach.y(), -approach.x()) * GeomConst::RadToDeg;
  return {makeTransform(rotation, (radius + ProbeApproachGap) * normal),
          makeTransform(rotation, radius * normal), normal, tilt, roll < 0.0 ? roll + 360.0 : roll};
}

ProbeTouch atMaterialPoint(ProbeTouch touch, const V3d& material)
{
  touch.start.topRightCorner<3, 1>() += material;
  touch.contact.topRightCorner<3, 1>() += material;
  return touch;
}

} // namespace

double SphereTouchParameters::strutClearance(const V3d& ball) const
{
  const V3d offset = ball - sphereCentre;
  const double outside = std::hypot(offset.x(), offset.y()) - strutRadius;
  const double above = offset.z() + sphereRadius - strutRecess;
  const double distance = outside <= 0.0 ? above : (above <= 0.0 ? outside : std::hypot(outside, above));
  return distance - ballRadius;
}

QString ProbeTouchPass::label() const
{
  if (purpose == ProbeTouchPurpose::Scan && face == ProbeFace::Sphere) return QStringLiteral("Sphere Scan G%1").arg(group);
  if (face == ProbeFace::PlanarDatum)
    return QStringLiteral("%1 face %2 G%3").arg(role).arg(sourceFace).arg(group);
  if (purpose == ProbeTouchPurpose::Gauge)
    return QStringLiteral("EG22 face %1 G%2 pass %3").arg(face == ProbeFace::A ? "A" : "B").arg(group).arg(repetition);
  const QString name = purpose == ProbeTouchPurpose::Calibration ? QStringLiteral("Calibration")
                                                                 : QStringLiteral("Verification");
  return QStringLiteral("%1 G%2 pass %3").arg(name).arg(group).arg(repetition);
}

bool ProbeTouchPlan::sphereScan() const
{
  if (!sphere || cadMount || passes.size() != 2) return false;
  for (int group : {1, 2}) {
    const auto& pass = passes[group - 1];
    if (pass.group != group || pass.face != ProbeFace::Sphere || pass.purpose != ProbeTouchPurpose::Scan
        || pass.touches.isEmpty()) return false;
  }
  return true;
}

int ProbeTouchPlan::touchCount(ProbeTouchPurpose purpose) const
{
  qsizetype count = 0;
  for (const ProbeTouchPass& pass : passes)
    if (pass.purpose == purpose) count += pass.touches.size();
  return static_cast<int>(count);
}

ProbeTouchPlanResult createSphereTouchPlan(const SphereTouchParameters& parameters, std::optional<double> sphereScanFeed)
{
  if (!parameters.sphereCentre.allFinite() || !positiveFinite(parameters.sphereRadius)
      || !positiveFinite(parameters.ballRadius) || !positiveFinite(parameters.strutRadius)
      || !positiveFinite(parameters.strutRecess) || parameters.strutRecess >= 2.0 * parameters.sphereRadius)
    return {{}, QStringLiteral("Invalid sphere centre, radii or strut recess.")};
  const V3d& centre = parameters.sphereCentre;
  ProbeTouchPlan plan{parameters, {}};
  if (sphereScanFeed) {
    if (!positiveFinite(*sphereScanFeed)) return {{}, QStringLiteral("Search feed must be finite and greater than zero.")};
    plan.searchFeedMmPerSecond = *sphereScanFeed;
    plan.scanBallRadius = parameters.ballRadius;
  }
  for (const PassRow& row : Passes) {
    if (sphereScanFeed && row.purpose != ProbeTouchPurpose::Verification) continue;
    const GroupOrientation& group = Groups[static_cast<std::size_t>(row.group - 1)];
    const M3d rotation = euler2rot(group.a, group.b, group.c);
    ProbeTouchPass pass{sphereScanFeed ? ProbeTouchPurpose::Scan : row.purpose, row.group, row.repetition, M4d::Identity(), {}, M4d::Identity()};
    const auto directions = passDirections(row);
    for (qsizetype index = 0; index < directions.size(); ++index) {
      const ProbeTouch touch = makeTouch(parameters, rotation, directions[index]);
      const double clearance = std::min(parameters.strutClearance(touch.start.block<3, 1>(0, 3)),
                                        parameters.strutClearance(touch.contact.block<3, 1>(0, 3)));
      if (clearance >= ProbeApproachGap) pass.touches.append(touch);
      // Calibration directions must be the same in every group; verification keeps the reachable ones.
      else if (row.purpose == ProbeTouchPurpose::Calibration)
        return {{}, QStringLiteral("%1, touch %2/%3: strut clearance %4 mm is below %5 mm.")
                        .arg(pass.label()).arg(index + 1).arg(directions.size())
                        .arg(clearance, 0, 'f', 4).arg(ProbeApproachGap)};
    }
    if (pass.touches.isEmpty()) return {{}, pass.label() + QStringLiteral(": no reachable touch.")};
    pass.entry = makeTransform(rotation, centre + EntryDistance * pass.touches.front().normal + EntryRise * V3d::UnitZ());
    pass.exit = makeTransform(rotation, centre + ExitDistance * pass.touches.back().normal);
    plan.passes.append(std::move(pass));
  }
  return {std::move(plan), {}};
}

ProbeTouchPlanResult createGaugeTouchPlan(const M4d& workpieceInBase, double ballRadius)
{
  if (!rigid(workpieceInBase) || !positiveFinite(ballRadius))
    return {{}, QStringLiteral("Invalid EG22 placement or physical ball radius.")};
  static constexpr std::array<double, 4> width{2.5, 6.5, 6.5, 2.5};
  static constexpr std::array<double, 4> depth{5.0, 5.0, 12.0, 12.0};
  const M3d axes = workpieceInBase.topLeftCorner<3, 3>();
  const V3d origin = workpieceInBase.topRightCorner<3, 1>();
  ProbeTouchPlan plan;
  plan.cadMount.emplace();
  plan.cadMount->workpieceInBase = workpieceInBase;
  for (int group : {2, 1}) {
    for (int sweep = 0; sweep < 4; ++sweep) {
      const bool faceA = sweep == 0 || sweep == 3;
      const double side = faceA ? -1.0 : 1.0;
      const double faceY = faceA ? -22.0 : 0.0;
      const V3d normal = side * axes.col(1);
      const auto offset = planarTouchOffset(group, normal, ballRadius);
      const M3d rotation = offset.start.topLeftCorner<3, 3>();
      ProbeTouchPass pass;
      pass.purpose = ProbeTouchPurpose::Gauge;
      pass.face = faceA ? ProbeFace::A : ProbeFace::B;
      pass.group = group;
      pass.repetition = sweep / 2 + 1;
      for (int number = 0; number < 4; ++number) {
        const int point = sweep < 2 ? number : 3 - number;
        auto touch = atMaterialPoint(offset, origin + axes * V3d(width[point], faceY, -depth[point]));
        touch.facePoint = point + 1;
        pass.touches.append(std::move(touch));
      }
      const double entryY = faceY + side * (ballRadius + ProbeApproachGap + 20.0);
      pass.entry = makeTransform(rotation, origin + axes * V3d(width[pass.touches.front().facePoint - 1], entryY, 20.0));
      pass.exit = makeTransform(rotation, origin + axes * V3d(width[pass.touches.back().facePoint - 1], entryY, 20.0));
      if (!plan.passes.isEmpty() && plan.passes.back().group != group) {
        // Raise both ends of the orientation change from 20 to 60 mm along workpiece Z.
        const V3d up = axes.col(2);
        plan.passes.back().exit.topRightCorner<3, 1>() += 40.0 * up;
        pass.entry.topRightCorner<3, 1>() += 40.0 * up;
        pass.entryClearancePlane = V4d(up.x(), up.y(), up.z(), -up.dot(origin) - ballRadius - 20.0);
      }
      plan.passes.append(std::move(pass));
    }
  }
  return {std::move(plan), {}};
}

ProbeTouchMotionResult PlanarScan::solve(const MotionRobotSetup& robot, int group, double searchFeed) const
{
  const auto& frame = mounting.workpieceInBase;
  if (!rigid(frame) || !positiveFinite(ballRadius))
    return {{}, QStringLiteral("Invalid workpiece placement or ruby radius.")};
  if (group != 1 && group != 2)
    return {{}, QStringLiteral("Select G1 or G2 for the Scan Path.")};
  if (!positiveFinite(searchFeed))
    return {{}, QStringLiteral("Search feed must be finite and greater than zero.")};
  const M3d axes = frame.topLeftCorner<3, 3>();
  const V3d origin = frame.topRightCorner<3, 1>();
  ProbeTouchPlan plan{sphere, {}, mounting, tableTop, searchFeed, ballRadius};
  for (const auto& plane : planes) {
    if (plane.points.isEmpty()) return {{}, plane.role + QStringLiteral(": empty grid.")};
    const V3d normal = axes * plane.normal;
    const auto offset = planarTouchOffset(group, normal, ballRadius);
    ProbeTouchPass pass;
    pass.group = group;
    pass.face = ProbeFace::PlanarDatum;
    pass.purpose = ProbeTouchPurpose::Scan;
    pass.sourceFace = plane.faceIndex;
    pass.role = plane.role;
    pass.touches.reserve(plane.points.size());
    for (const auto& point : plane.points) {
      auto touch = atMaterialPoint(offset, origin + axes * point.position);
      touch.cell = point.index;
      touch.localMaterialPoint = point.position;
      pass.touches.append(std::move(touch));
    }
    pass.entry = pass.touches.front().start;
    pass.exit = pass.touches.back().start;
    pass.entry.topRightCorner<3, 1>() += 20.0 * normal;
    pass.exit.topRightCorner<3, 1>() += 20.0 * normal;
    plan.passes.append(std::move(pass));
  }
  auto result = ProbeTouchMotion::create(plan, robot);
  if (!result.motion) result.error = QStringLiteral("G%1: %2").arg(group).arg(result.error);
  return result;
}
