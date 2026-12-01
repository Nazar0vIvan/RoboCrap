// Build-time converter: cadstep2brep <input.stp> <output.brep>.
#include <BRepTools.hxx>
#include "stepreader.h"
#include <Standard_Failure.hxx>
#include <TopoDS_Shape.hxx>

#include <exception>
#include <fstream>
#include <iostream>
#include <string>

namespace {

std::string writeBrep(const TopoDS_Shape& shape, const char* path)
{
  std::ofstream stream(path, std::ios::binary | std::ios::trunc);
  BRepTools::Write(shape, stream);
  stream.flush();
  return stream ? std::string() : std::string("cannot write ") + path;
}

} // namespace

int main(int argc, char* argv[])
{
  if (argc != 3) {
    std::cerr << "usage: cadstep2brep <input.stp> <output.brep>\n";
    return 2;
  }
  std::string error;
  try {
    const auto read = RoboCrap3D::readStep(argv[1]);
    error = read.error.empty() ? writeBrep(read.shape, argv[2]) : read.error;
  } catch (const Standard_Failure& failure) {
    error = failure.what();
  } catch (const std::exception& failure) {
    error = failure.what();
  }
  if (!error.empty()) {
    std::cerr << "cadstep2brep: " << error << '\n';
    return 1;
  }
  std::cout << "cadstep2brep: " << argv[1] << " -> " << argv[2] << '\n';
  return 0;
}
