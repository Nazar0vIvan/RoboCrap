#include "cadloadworker.h"
#include "viewport/stepimport.h"
#include "stepreader.h"
#include <Standard_Version.hxx>
#include <TopoDS_Iterator.hxx>

#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QMutexLocker>
#include <BRep_Builder.hxx>
#include <BRepTools.hxx>
#include <TopExp.hxx>
#include <TopoDS.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <Precision.hxx>
#include <gp_Pln.hxx>
#include <Standard_Failure.hxx>

#include <cmath>
#include <exception>
#include <sstream>
#include <string>
#include <utility>

namespace RoboCrap3D {

NativeXyzDatums nativeXyzConvention()
{
  NativeXyzDatums datums;
  datums.normals = M3d::Identity();
  datums.normals(0, 0) = -1;
  datums.toleranceMm = Precision::Confusion();
  return datums;
}

NativeXyzDatums CadLoadResult::nativeXyzDatums() const
{
  const auto nominal = nativeXyzConvention();
  auto result = nominal;
  result.error = error;
  if (!error.isEmpty()) return result;
  try {
    NCollection_IndexedMap<TopoDS_Shape, TopTools_ShapeMapHasher> solids;
    if (shapes.size() == 1) TopExp::MapShapes(shapes.front(), TopAbs_SOLID, solids);
    if (solids.Extent() != 1) {
      result.error = QStringLiteral("Native XYZ placement requires one solid.");
      return result;
    }
    NCollection_IndexedMap<TopoDS_Shape, TopTools_ShapeMapHasher> solidFaces;
    TopExp::MapShapes(solids(1), TopAbs_FACE, solidFaces);
    if (solidFaces.Extent() != faces.Extent()) {
      result.error = QStringLiteral("The model contains faces outside the datum solid.");
      return result;
    }
    std::array<bool, 3> found{};
    for (int index = 1; index <= faces.Extent(); ++index) {
      const auto face = TopoDS::Face(faces(index));
      const BRepAdaptor_Surface surface(face);
      if (surface.GetType() != GeomAbs_Plane) continue;
      const auto plane = surface.Plane();
      auto direction = plane.Axis().Direction();
      if (!plane.Position().Direct()) direction.Reverse();
      if (face.Orientation() == TopAbs_REVERSED) direction.Reverse();
      const V3d normal{direction.X(), direction.Y(), direction.Z()};
      const auto& point = plane.Location();
      const double offset = normal.dot(V3d{point.X(), point.Y(), point.Z()});
      if (std::abs(offset) > result.toleranceMm) continue;
      for (int axis = 0; axis < 3; ++axis) {
        const V3d expected = nominal.normals.row(axis).transpose();
        if ((normal + expected).norm() <= Precision::Angular()) {
          result.error = QStringLiteral("Native %1=0 datum has the wrong outward side.").arg(QStringLiteral("XYZ")[axis]);
          return result;
        }
        if ((normal - expected).norm() > Precision::Angular()) continue;
        if (found[axis] && std::abs(offset - result.offsets[axis]) > result.toleranceMm) {
          result.error = QStringLiteral("Conflicting native datum planes.");
          return result;
        }
        found[axis] = true;
        result.normals.row(axis) = normal.transpose();
        result.offsets[axis] = offset;
      }
    }
    for (int axis = 0; axis < 3; ++axis)
      if (!found[axis]) {
        result.error = QStringLiteral("Missing signed native %1=0 datum.").arg(QStringLiteral("XYZ")[axis]);
        return result;
      }
    result.revision = QString::fromLatin1(modelSha256.toHex());
  } catch (const Standard_Failure& failure) {
    result.error = QString::fromUtf8(failure.what());
  }
  return result;
}

CadLoadWorker::CadLoadWorker(QStringList sourcePaths)
  : m_sourcePaths(std::move(sourcePaths))
{
  setObjectName(QStringLiteral("CadLoader"));
}

CadLoadResult CadLoadWorker::takeResult()
{
  Q_ASSERT(isFinished());
  return std::move(m_result);
}

void CadLoadWorker::run()
{
  // Independent requests retain the original serialized OCCT parsing.
  static QMutex importMutex;
  const QMutexLocker lock(&importMutex);
  try {
    for (const QString& path : std::as_const(m_sourcePaths)) {
      if (isInterruptionRequested()) return;
      if (!QFileInfo(path).isAbsolute()) {
        m_result.error = QStringLiteral("CAD source must be an absolute file path: %1").arg(path);
        return;
      }
      // Read through QFile so non-ASCII Windows paths reach OCCT as bytes.
      QFile file(path);
      TopoDS_Shape shape;
      if (file.open(QIODevice::ReadOnly)) {
        const QByteArray bytes = file.readAll();
        std::istringstream stream(std::string(bytes.constData(), static_cast<std::size_t>(bytes.size())));
        const auto suffix = QFileInfo(path).suffix().toLower();
        const bool step = suffix == "stp" || suffix == "step";
        if (step) {
          auto imported = readStep(path.toUtf8().constData(), &stream);
          if (!imported.error.empty()) {
            m_result.error = QString::fromStdString(imported.error);
            return;
          }
          shape = imported.shape;
          while (shape.ShapeType() == TopAbs_COMPOUND || shape.ShapeType() == TopAbs_COMPSOLID) {
            TopoDS_Iterator children(shape);
            if (!children.More()) break;
            const auto child = children.Value();
            children.Next();
            if (children.More()) break;
            shape = child; // Iterator composes the parent orientation and location.
          }
          if (shape.ShapeType() != TopAbs_SOLID) {
            m_result.error = QStringLiteral("Locate Workpiece requires a single STEP solid: %1").arg(path);
            return;
          }
        } else {
          BRep_Builder builder;
          BRepTools::Read(shape, stream, builder);
          if (stream.fail()) shape.Nullify();
        }
        if (file.error() != QFileDevice::NoError) shape.Nullify();
        if (!shape.IsNull() && m_sourcePaths.size() == 1) {
          m_result.fileSha256 = QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
          m_result.modelSha256 = m_result.fileSha256;
          if (step) {
            std::ostringstream topology;
            BRepTools::Write(shape, topology, false, false, TopTools_FormatVersion_CURRENT);
            if (!topology) {
              m_result.error = QStringLiteral("Cannot identify the native STEP topology.");
              return;
            }
            QCryptographicHash revision(QCryptographicHash::Sha256);
            revision.addData(QByteArrayLiteral("STEP/" OCC_VERSION_COMPLETE "/mm/TopExp-v1"));
            revision.addData(m_result.fileSha256);
            revision.addData(QByteArray::fromStdString(topology.str()));
            m_result.modelSha256 = revision.result();
          }
          TopExp::MapShapes(shape, TopAbs_FACE, m_result.faces);
          TopExp::MapShapesAndUniqueAncestors(shape, TopAbs_EDGE, TopAbs_FACE, m_result.edgeFaces);
          TopExp::MapShapes(shape, TopAbs_VERTEX, m_result.vertices);
        }
      }
      if (isInterruptionRequested()) return;
      if (shape.IsNull()) {
        m_result.error = QStringLiteral("Cannot read CAD file: %1").arg(path);
        return;
      }
      m_result.shapes.append(shape);
    }
  } catch (const Standard_Failure& failure) {
    m_result.error = QStringLiteral("CAD loading failed: %1").arg(QString::fromUtf8(failure.what()));
  } catch (const std::exception& failure) {
    m_result.error = QStringLiteral("CAD loading failed: %1").arg(QString::fromUtf8(failure.what()));
  }
}

} // namespace RoboCrap3D
