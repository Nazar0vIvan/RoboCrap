#pragma once

#include "mathtypes.h"
#include <array>
#include <memory>
#include <optional>
#include <vector>

namespace RoboCrap3D {

struct ChamferSection {
  M4d frame;
  double speed, speedDerivative; // Sharp-edge mm per trim fraction, and its derivative.
  double turn, turnDerivative; // Signed tangent rotation per trim fraction, and its derivative.
  double offsetSpeed(double offset) const { return speed - offset * turn; }
};

// Detached native geometry. Internal breaks are fractions in canonical travel order.
struct ChamferCurve {
  virtual ~ChamferCurve() = default;
  // A span index selects the one-sided derivatives at its endpoints.
  virtual ChamferSection section(double fraction, int span = -1) const = 0;
  M4d frame(double fraction) const { return section(fraction).frame; }
  virtual std::optional<double> cutCurvatureBound(double midpointOffset) const = 0;
  std::vector<double> breaks;
};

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
  std::shared_ptr<const ChamferCurve> curve;
  double lengthMm = 0.0;
  enum class Kind { Straight, Arc, Spline };
  Kind kind = Kind::Straight;
  double toleranceMm = 0.0; // Largest source edge, endpoint or incident face tolerance.
  std::array<End, 2> ends;   // Lexicographic native XYZ order.
  std::array<Side, 2> sides; // Increasing native face index fixes the positive ER Y direction.

  // Face directions are measured at the middle of the native trim.
  V3d axis() const { return (sides[1].inward - sides[0].inward).normalized(); }
  V3d outward() const { return -(sides[0].inward + sides[1].inward).normalized(); }
};

} // namespace RoboCrap3D
