#pragma once

#include "geometry/surfaceintersection.h"
#include "geometry/straightedge.h"

#include <QString>
#include <array>
#include <cmath>
#include <utility>
#include <optional>

struct ChamferLeadParameters
{
  double clearance = 5.0; // Axial clearance at the free endpoint, mm.
  double spanDegrees = 30.0; // Ellipse-parameter span, (0, 360] degrees.
};

enum class ChamferPhase { LeadIn, Machining, LeadOut };
constexpr std::array<ChamferPhase, 3> ChamferPhases{ChamferPhase::LeadIn, ChamferPhase::Machining, ChamferPhase::LeadOut};

// "Lead-in", "Machining" or "Lead-out"; the playback status and error texts show these.
inline QString chamferPhaseLabel(ChamferPhase phase)
{
  switch (phase) {
  case ChamferPhase::LeadIn: return QStringLiteral("Lead-in");
  case ChamferPhase::Machining: return QStringLiteral("Machining");
  case ChamferPhase::LeadOut: return QStringLiteral("Lead-out");
  }
  return {};
}

struct StraightChamferSection
{
  V3d midpoint = V3d::Zero(); // Offset from the sharp corner, native mm.
  V3d axis = V3d::Zero(), outward = V3d::Zero(); // Native unit directions.
};

struct StraightChamferParameters
{
  RoboCrap3D::NativeChamferEdge edge;
  M4d modelInBase = M4d::Identity();
  bool reverseTravel = false;
  double leadInMm = 5.0;
  double leadOutMm = 5.0;
  std::optional<StraightChamferSection> section(double setback) const;
};

struct ChamferPathParameters
{
  EdgeGeometry::Ellipse edge;
  V3d cylinderOrigin = V3d::Zero();
  V3d cylinderAxis = V3d::UnitZ();
  bool flipAxis = false;
  double chamferSize = 0.5; // Setback along the end plane in the longitudinal section, mm.
  double chamferAngleDegrees = 45.0; // Diagonal angle from the hole axis, in (0, 90).
  ChamferLeadParameters leadIn;
  ChamferLeadParameters leadOut;
  double stagingDistance = 10.0;
  std::optional<StraightChamferParameters> straight;
  M4d erInFlange = M4d::Identity();
  M4d tcpInEr = M4d::Identity();
  static constexpr double NominalRadiusMm = 3.0;
  double tcpRadiusMm() const { return std::hypot(tcpInEr(0, 3), tcpInEr(2, 3)); }
  double nominalSeparationMm() const { return tcpRadiusMm() - NominalRadiusMm; }
};

struct ChamferPathSample
{
  // Leads follow the current machining parameter for edge point and radial normal.
  V3d edgePoint = V3d::Zero();
  V3d radialNormal = V3d::Zero();
  // BASE-relative TCP with X/Y/Z columns and origin. On machining, origin is
  // the chamfer-section midpoint and rotation is local frame * Rx(180 degrees).
  M4d tcp = M4d::Identity();
};

struct ChamferArcDifferential
{
  double speed = 0.0; // norm(d TCP origin / d progress), mm per unit progress.
  double speedDerivative = 0.0; // d speed / d progress, mm per progress squared.
};

struct ChamferPathResult;

// Owns the numerical hole or external straight-edge path.
class ChamferPath
{
public:
  static ChamferPathResult create(ChamferPathParameters parameters);
  const ChamferPathParameters& parameters() const { return m_parameters; }
  const V3d& outwardAxis() const { return m_outwardAxis; }
  V3d stagingPoint() const;
  // Copies the selected free lead endpoint orientation to P_s.
  // A hole shares one staging position. A straight edge offsets each free end outward.
  std::optional<M4d> stagingPose(ChamferPhase lead) const;
  // Ellipse parameter in radians, not arc length or cylinder azimuth.
  // Zero starts at the major-axis endpoint; increasing values follow the
  // chosen outward axis.
  std::optional<ChamferPathSample> evaluate(double angleRad) const;
  // Hole progress parameterizes its ellipse or spatial lead. Straight progress is a fraction of phase length.
  std::optional<ChamferPathSample> evaluatePhase(ChamferPhase phase, double progress) const;
  // Analytical TCP-origin derivatives only; no quaternion or joint calculations.
  std::optional<ChamferArcDifferential> phaseArcDifferential(ChamferPhase phase,
                                                           double progress) const;
  // Finite nonnegative TCP curvature bounds (1/mm), in ChamferPhases order.
  std::optional<std::array<double, 3>> phaseCurvatureBounds() const;

private:
  struct PositionDerivatives
  {
    V3d first = V3d::Zero(); // Per radian of machining parameter.
    V3d second = V3d::Zero(); // Per radian squared.
  };

  explicit ChamferPath(ChamferPathParameters parameters);
  std::optional<PositionDerivatives> machiningDerivatives(double angleRad) const;
  std::optional<ChamferPathSample> machiningSample(double angleRad, bool includeOrientation) const;
  QString initializeLeadFrames();
  QString initializeStraight();
  std::optional<std::pair<double, double>> straightSpan(ChamferPhase phase) const; // Start station and length, mm.

  V3d m_travel = V3d::Zero();
  double m_edgeLength = 0.0;

  ChamferPathParameters m_parameters;
  V3d m_outwardAxis = V3d::UnitZ();
  double m_direction = 1.0;
  double m_chamferSine = 0.0;
  double m_chamferCosine = 1.0;
  double m_chamferTangent = 0.0;
  ChamferPathSample m_leadIn;
  ChamferPathSample m_leadOut;
};

struct ChamferPathResult
{
  std::optional<ChamferPath> path;
  QString error;
};

