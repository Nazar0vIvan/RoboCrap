#pragma once

#include "geometry/endgaugefit.h"
#include <memory>

namespace RoboCrap3D {

struct CadLoadResult;
using CadSource = std::shared_ptr<const CadLoadResult>;

NativeXyzDatums nativeXyzConvention();

struct StepImport {
  CadSource source;
  NativeXyzDatums datums;
  QString fileSha256;
};

} // namespace RoboCrap3D
