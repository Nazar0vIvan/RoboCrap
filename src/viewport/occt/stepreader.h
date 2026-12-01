#pragma once

#include <STEPControl_Reader.hxx>
#include <TopoDS_Shape.hxx>
#include <istream>
#include <string>

namespace RoboCrap3D {

struct StepReadResult {
  TopoDS_Shape shape;
  std::string error;
};

inline const char* stepStatusName(IFSelect_ReturnStatus status)
{
  switch (status) {
    case IFSelect_RetVoid: return "IFSelect_RetVoid";
    case IFSelect_RetDone: return "IFSelect_RetDone";
    case IFSelect_RetError: return "IFSelect_RetError";
    case IFSelect_RetFail: return "IFSelect_RetFail";
    case IFSelect_RetStop: return "IFSelect_RetStop";
  }
  return "unknown status";
}

inline StepReadResult readStep(const char* name, std::istream* stream = nullptr)
{
  STEPControl_Reader reader;
  const auto status = stream ? reader.ReadStream(name, *stream) : reader.ReadFile(name);
  if (status != IFSelect_RetDone) return {{}, std::string("cannot read ") + name + ": " + stepStatusName(status)};
  reader.SetSystemLengthUnit(1.0); // Transfer all file length units to millimetres.
  const int roots = reader.NbRootsForTransfer();
  const int transferred = reader.TransferRoots();
  if (!transferred) return {{}, std::string("no transferable roots in ") + name};
  if (stream && transferred != roots) return {{}, std::string("incomplete STEP root transfer in ") + name};
  auto shape = reader.OneShape();
  if (shape.IsNull()) return {{}, std::string("empty shape in ") + name};
  return {shape, {}};
}

} // namespace RoboCrap3D
