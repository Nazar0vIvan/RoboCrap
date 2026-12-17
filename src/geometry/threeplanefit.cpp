#include "geometry/threeplanefit.h"
#include "geometry/plane.h"
#include "geometry/utils.h"

#include <Eigen/SVD>

#include <algorithm>
#include <cmath>
#include <limits>

const QStringList PlanarObservations::EndGaugeFaceNames{
    QStringLiteral("wide"), QStringLiteral("end"), QStringLiteral("top")};

const QStringList& PlanarObservations::scanFaceNames(bool external)
{
  static const QStringList roles{QStringLiteral("XPlane"), QStringLiteral("YPlane"), QStringLiteral("ZPlane")};
  return external ? roles : EndGaugeFaceNames;
}

namespace {

std::optional<M4d> datumFrame(const M3d& normals, const V3d& offsets, const V3d& signs)
{
  const Eigen::JacobiSVD<M3d, Eigen::ComputeFullU | Eigen::ComputeFullV> solve(normals);
  if (solve.info() != Eigen::Success || solve.singularValues().z() <= 0.0
      || solve.singularValues().z() < 0.1 * solve.singularValues().x()) return {};
  const V3d origin = solve.solve(offsets);
  const V3d z = signs.z() * normals.row(2).transpose();
  const auto x = prjUnitOnPlane(signs.x() * normals.row(0).transpose(), z);
  if (!x || !origin.allFinite()) return {};
  const V3d y = z.cross(*x);
  if (!isBasis(*x, y, z) || signs.y() * y.dot(normals.row(1)) <= 0.0) return {};
  return makeTransform(basis2rot({*x, y, z}), origin);
}

} // namespace

ThreePlaneFit ThreePlaneObservations::fit(const NativeXyzDatums& cad) const
{
  if (!cad.error.isEmpty()) return {{}, cad.error};
  const V3d signs = cad.normals.diagonal().array().sign().matrix();
  if (!positiveFinite(compensationRadiusMm) || !positiveFinite(physicalBallRadiusMm))
    return {{}, QStringLiteral("Compensation and physical ball radii must be finite and positive.")};
  ThreePlaneFit result;
  M3d& normals = result.outwardNormals;
  V3d offsets;
  double scatter = 0.0;
  const QString axes = QStringLiteral("XYZ");
  for (int face = 0; face < 3; ++face) {
    const auto plane = Plane::fromPoints(ballCentres[face]);
    if (!plane) {
      result.diagnostic = QStringLiteral("%1Plane needs at least three finite noncollinear ball centres.").arg(axes[face]);
      return result;
    }
    normals.row(face) = plane->normal().transpose();
    offsets[face] = -plane->coeffs.w();
    for (const auto& centre : ballCentres[face]) {
      const double residual = normals.row(face).dot(centre) - offsets[face];
      result.planeResidualsMm[face].append(residual);
      scatter = std::max(scatter, std::abs(residual));
    }
  }
  const double band = physicalBallRadiusMm + scatter + cad.toleranceMm;
  for (int face = 0; face < 3; ++face) {
    int sign = 0;
    for (int group = 0; group < 3; ++group) {
      if (group == face) continue;
      double low = std::numeric_limits<double>::infinity();
      double high = -low;
      for (const auto& centre : ballCentres[group]) {
        const double distance = normals.row(face).dot(centre) - offsets[face];
        low = std::min(low, distance);
        high = std::max(high, distance);
      }
      const int side = int(low < -band) - int(high > band);
      if (!side || (sign && side != sign)) {
        result.diagnostic = QStringLiteral("Ambiguous %1Plane outward side (band %2 mm): %3 group [%4, %5] mm")
                                .arg(axes[face]).arg(band).arg(axes[group]).arg(low).arg(high);
        return result;
      }
      sign = side;
    }
    normals.row(face) *= sign;
    offsets[face] = sign * offsets[face] - compensationRadiusMm;
    for (auto& residual : result.planeResidualsMm[face]) residual *= sign;
  }
  for (int face = 0; face < 3; ++face) {
    const int other = (face + 1) % 3;
    const double cosine = std::clamp(normals.row(face).dot(normals.row(other)), -1.0, 1.0);
    const double angle = std::acos(cosine) * GeomConst::RadToDeg;
    if (std::abs(angle - 90.0) > 5.0) {
      result.diagnostic = QStringLiteral("%1/%2 angle %3 deg is outside 85 to 95 deg.").arg(axes[face]).arg(axes[other]).arg(angle);
      return result;
    }
  }
  result.workpieceInBase = datumFrame(normals, offsets, signs);
  if (!result.workpieceInBase) {
    result.diagnostic = QStringLiteral("The compensated corner or signed datum frame is ill-conditioned or inconsistent.");
    return result;
  }
  const auto native = datumFrame(cad.normals, cad.offsets, signs);
  if (native) *result.workpieceInBase *= inverseRigidTransform(*native);
  if (!native || !result.workpieceInBase->allFinite()) {
    result.workpieceInBase.reset();
    result.diagnostic = QStringLiteral("Invalid native datum frame or placement transform.");
  }
  return result;
}

ThreePlaneFit PlanarObservations::fitGauge(const NativeXyzDatums& cad) const
{
  auto result = fit(cad);
  if (!result.workpieceInBase) return result;
  const auto& placement = *result.workpieceInBase;
  const V3d dimensions{9.0, 22.0, 35.0};
  constexpr double roundingMm = 0.0001;
  M3d inward = placement.topLeftCorner<3, 3>().transpose();
  for (int axis = 0; axis < 3; ++axis)
    if (inward.row(axis).dot(result.outwardNormals.row(axis)) > 0.0) inward.row(axis) *= -1.0;
  const V3d origin = placement.topRightCorner<3, 1>();
  for (int face = 0; face < 3; ++face) {
    const V3d normal = result.outwardNormals.row(face).transpose();
    V3d minimum = V3d::Constant(std::numeric_limits<double>::infinity());
    V3d maximum = -minimum;
    for (const auto& point : ballCentres[face]) {
      const V3d relative = point - origin;
      const V3d contact = inward * (relative - normal * normal.dot(relative));
      if (!contact.allFinite()) {
        result.workpieceInBase.reset();
        result.diagnostic = QStringLiteral("%1 contact projection is not finite.").arg(EndGaugeFaceNames[face]);
        return result;
      }
      minimum = minimum.cwiseMin(contact);
      maximum = maximum.cwiseMax(contact);
    }
    const int u = (face + 1) % 3;
    const int v = (face + 2) % 3;
    const double overEdge = std::max({0.0, -minimum[u], maximum[u] - dimensions[u],
                                      -minimum[v], maximum[v] - dimensions[v]});
    if (overEdge > roundingMm) {
      result.workpieceInBase.reset();
      result.diagnostic = QStringLiteral("%1 contact outside edge by %2 mm.").arg(EndGaugeFaceNames[face]).arg(overEdge);
      break;
    }
  }
  return result;
}
