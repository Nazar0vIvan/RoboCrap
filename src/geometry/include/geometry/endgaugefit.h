#pragma once

#include "mathtypes.h"

#include <QStringList>
#include <QVector>

#include <array>
#include <optional>

struct NativeXyzDatums
{
  M3d normals = M3d::Zero(); // Outward unit normals in rows X, Y, Z of the native model.
  V3d offsets = V3d::Zero(); // Signed dot products in mm.
  double toleranceMm = 0.0;
  QString revision;
  QString error;
};

struct ThreePlaneFit
{
  std::optional<M4d> workpieceInBase;
  QString diagnostic; // Fit statistics on success, reason on failure.
  std::array<QVector<double>, 3> planeResidualsMm; // Outward signed distances in input order.
  M3d outwardNormals = M3d::Zero();
};

struct ThreePlaneObservations
{
  // Indexed by the CAD coordinate held constant on the face: X, Y, Z.
  std::array<QVector<V3d>, 3> ballCentres;
  double compensationRadiusMm = 0.0;
  double physicalBallRadiusMm = 0.0;

  ThreePlaneFit fit(const NativeXyzDatums& cad) const;
  // Without CAD the corner follows outward X and Z, not the workpiece axes.
  ThreePlaneFit fitCorner(double toleranceMm, const std::optional<V3d>& signs = {}) const;
};

struct EndGaugeObservations : ThreePlaneObservations
{
  static const QStringList FaceNames; // Legacy archive labels.
  static const QStringList& scanFaceNames(bool external);
  ThreePlaneFit fitGauge(const NativeXyzDatums& cad) const;
  ThreePlaneFit checkGauge(ThreePlaneFit result) const;
};
