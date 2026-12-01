#pragma once

#include "trajectories/probetouchmotion.h"

#include <QString>
#include <QVector>
#include <array>
#include <optional>

// Ball-centre calibration of the measuring probe from the touches of one RSI_Probe_Calibration run:
// base model of docs/calibration/ROBOT_PROBE_SPHERE_CALIBRATION_METHOD_RU.md, section 5.

// Mean calibration residual of the touches of one group with one tilt or one roll (method step K7).
struct ProbeResidualSet
{
  int group = 0;
  bool ring = true; // true: value is the tilt of a tilt ring; false: value is the roll.
  double value = 0.0; // deg
  double mean = 0.0; // mm
  double bound = 0.0; // 3 * repeatability / sqrt(count), mm
  int count = 0;
};

struct ProbeGaugeReference
{
  double length = 0.0; // mm
  QString source;
};

struct ProbeGaugeGroupFit
{
  int group = 0;
  qsizetype faceACount = 0;
  qsizetype faceBCount = 0;
  double planeDistance = 0.0; // All lengths in mm.
  double planeDistanceStd = 0.0;
  double gaugeEffectiveRadius = 0.0;
  double sphereEffectiveRadius = 0.0;
  double measuredLength = 0.0;
  double lengthError = 0.0;
  bool exceedsThreeStd = false;
};

struct ProbeGaugeFit
{
  ProbeGaugeReference reference;
  QVector<ProbeGaugeGroupFit> groups; // G2 then G1.
};

struct ProbeCalibrationFit
{
  V3d ballCentre = V3d::Zero(); // {F}, mm
  V3d sphereCentre = V3d::Zero(); // {B}, mm
  double contactVertical = 0.0; // Contact distance of groups 1 and 3 (stylus down), mm.
  double contactHorizontal = 0.0; // Contact distance of group 2 (stylus horizontal), mm.
  double repeatability = 0.0; // s_rep from the twice-touched calibration directions, mm.
  double smallestSingularValue = 0.0; // Of the calibration Jacobian at the estimate.
  V3d verificationSphereCentre = V3d::Zero(); // {B}, fitted from the verification touches, mm.
  double quantile95 = 0.0; // chi95 of the absolute verification residuals, mm.
  int calibrationTouches = 0;
  int verificationTouches = 0;
  QVector<ProbeResidualSet> residualSets;
  ProbeGaugeFit gauge;
};

struct ProbeCalibrationFitResult
{
  std::optional<ProbeCalibrationFit> fit;
  QString error;
};

struct ProbeSphereScanFit
{
  V3d centre = V3d::Zero(); // BASE, mm.
  QVector<double> residuals; // Signed radial errors in detection order, mm.
  double quantile95 = 0.0;
};

std::variant<ProbeSphereScanFit, QString> fitProbeSphereScan(const ProbeTouchPlan& plan,
    const QVector<ProbeScanObservation>& rows, const std::array<double, 2>& contactDistances);

// Requires one detection per planned touch and the length reference of the sampled combined job.
ProbeCalibrationFitResult fitProbeCalibration(const ProbeTouchMotion& motion,
                                              const QVector<ProbeTouchDetection>& detections,
                                              const ProbeGaugeReference& reference);
