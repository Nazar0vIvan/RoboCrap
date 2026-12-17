#pragma once

#include "geometry/threeplanefit.h"
#include <memory>

namespace RoboCrap3D {

struct CadLoadResult;
using CadSource = std::shared_ptr<const CadLoadResult>;

double nativeXyzToleranceMm();

struct StepImport {
  CadSource source;
  NativeXyzDatums datums;
  QString fileSha256;
};

} // namespace RoboCrap3D
