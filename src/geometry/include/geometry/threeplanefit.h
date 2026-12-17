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
  QString modelSha256;
  QString error;
};

struct ThreePlaneFit
{
  std::optional<M4d> workpieceInBase;
  QString diagnostic; // Empty on success, reason on failure.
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
};

struct PlanarObservations : ThreePlaneObservations
{
  static const QStringList EndGaugeFaceNames; // EG22 Scan archive labels.
  static const QStringList& scanFaceNames(bool external);
  ThreePlaneFit fitGauge(const NativeXyzDatums& cad) const;
};
