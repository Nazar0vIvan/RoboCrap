#pragma once

#include "mathtypes.h"
#include <array>
#include <cmath>

namespace RoboCrap3D {

struct NativeChamferEdge {
  struct End {
    int vertex = 0;
    V3d point = V3d::Zero(); // Native trim endpoint, mm.
  };
  struct Side {
    int face = 0;
    V3d normal = V3d::Zero(); // Native outward normal.
    V3d inward = V3d::Zero(); // Unit direction into the trimmed face, perpendicular to the edge.
  };
  double toleranceMm = 0.0; // Largest source edge, endpoint or incident face tolerance.
  std::array<End, 2> ends;   // Lexicographic native XYZ order.
  std::array<Side, 2> sides; // Increasing native face index fixes the positive ER Y direction.

  bool hasPerpendicularFaces() const
  {
    return std::abs(sides[0].normal.dot(sides[1].normal)) <= GeomConst::Eps
        && std::abs(sides[0].inward.dot(sides[1].inward)) <= GeomConst::Eps;
  }
};

} // namespace RoboCrap3D
