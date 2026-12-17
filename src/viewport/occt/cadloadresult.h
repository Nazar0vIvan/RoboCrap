#pragma once

#include "geometry/threeplanefit.h"
#include "geometry/nativechamferedge.h"
#include <variant>
#include <QByteArray>
#include <QList>
#include <QString>
#include <TopoDS_Shape.hxx>
#include <TopTools_ShapeMapHasher.hxx>
#include <NCollection_IndexedMap.hxx>
#include <NCollection_IndexedDataMap.hxx>
#include <NCollection_List.hxx>

namespace RoboCrap3D {

struct CadLoadResult
{
  NativeXyzDatums nativeXyzDatums() const;
  std::variant<NativeChamferEdge, QString> nativeEdge(int index) const;
  QList<TopoDS_Shape> shapes;
  QString error;
  NCollection_IndexedMap<TopoDS_Shape, TopTools_ShapeMapHasher> faces; // 1-based, in the source frame.
  NCollection_IndexedDataMap<TopoDS_Shape, NCollection_List<TopoDS_Shape>, TopTools_ShapeMapHasher> edgeFaces;
  NCollection_IndexedMap<TopoDS_Shape, TopTools_ShapeMapHasher> vertices;
  QByteArray fileSha256;
  QByteArray modelSha256; // Single DrawingModel loads only.
};

} // namespace RoboCrap3D
