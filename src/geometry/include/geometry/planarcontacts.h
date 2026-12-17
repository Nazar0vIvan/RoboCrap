#pragma once

#include "mathtypes.h"
#include <QList>
#include <QPoint>
#include <QString>
#include <array>
#include <variant>

namespace RoboCrap3D {

struct PlanarContact {
  QPoint index; // Original 1-based (U,V).
  V3d position = V3d::Zero(); // Material point in workpiece coordinates, mm.
};

struct PlanarFaceContacts {
  QString role;
  int faceIndex = 0;
  V3d normal = V3d::Zero(); // Unit approach-side normal in workpiece coordinates.
  QList<PlanarContact> points;
};

using PlanarContactsResult = std::variant<std::array<PlanarFaceContacts, 3>, QString>;

} // namespace RoboCrap3D
