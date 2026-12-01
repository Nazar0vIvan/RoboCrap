#pragma once

#include "geometry/searchprofile.h"
#include "geometry/utils.h"
#include "kinematics/kr10kinematicmodel.h"

#include <cmath>
#include <optional>

// Coordinates written to the KR C4 (RSI corrections and KRL job files).

// Principal KUKA A, B, C (Z-Y-X, degrees) of a rotation: B in [-90, 90]; C = 0 at B = +/-90.
inline V3d principalEulerDegrees(const M3d& rotation)
{
  // atan2 retains pitch accuracy near +/-90 degrees, where asin can lose it.
  const double cosinePitch = std::hypot(rotation(0, 0), rotation(1, 0));
  if (cosinePitch <= GeomConst::Eps)
    return {std::atan2(-rotation(0, 1), rotation(1, 1)) * GeomConst::RadToDeg,
            std::copysign(90.0, -rotation(2, 0)), 0.0};
  return {std::atan2(rotation(1, 0), rotation(0, 0)) * GeomConst::RadToDeg,
          std::atan2(-rotation(2, 0), cosinePitch) * GeomConst::RadToDeg,
          std::atan2(rotation(2, 1), rotation(2, 2)) * GeomConst::RadToDeg};
}

// Compare the values the controller will read to the required pose.
inline std::optional<V6d> checkedWireCoordinates(const V6d& coordinates, const M4d& pose)
{
  const M3d rotation = euler2rot(coordinates[3], coordinates[4], coordinates[5]);
  if (!pose.allFinite() || !coordinates.allFinite()
      || (coordinates.head<3>() - pose.block<3, 1>(0, 3)).norm() > RoboCrap3D::Kr10PosEps
      || (rotation - pose.block<3, 3>(0, 0)).cwiseAbs().maxCoeff() > RoboCrap3D::Kr10RotEps)
    return std::nullopt;
  return coordinates;
}

inline std::optional<V6d> wirePose(const M4d& pose)
{
  V6d coordinates;
  coordinates << pose.block<3, 1>(0, 3), principalEulerDegrees(pose.block<3, 3>(0, 0));
  return checkedWireCoordinates(wireValues(coordinates), pose);
}
