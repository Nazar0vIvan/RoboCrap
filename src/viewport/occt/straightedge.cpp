#include "occviewport.h"
#include "cadloadresult.h"

#include <AIS_InteractiveContext.hxx>
#include <BRepAdaptor_Curve.hxx>
#include <BRepAlgoAPI_Cut.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepBuilderAPI_MakeVertex.hxx>
#include <BRepClass3d_SolidClassifier.hxx>
#include <BRepClass_FaceClassifier.hxx>
#include <BRepExtrema_DistShapeShape.hxx>
#include <BRep_Tool.hxx>
#include <GCPnts_AbscissaPoint.hxx>
#include <Precision.hxx>
#include <Standard_Failure.hxx>
#include <StdSelect_BRepOwner.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Vertex.hxx>
#include <gp_Lin.hxx>
#include <algorithm>
#include <cmath>

namespace RoboCrap3D {
namespace {

bool boundaryOrientation(TopAbs_Orientation orientation)
{
  return orientation == TopAbs_FORWARD || orientation == TopAbs_REVERSED;
}

QString curveType(GeomAbs_CurveType type)
{
  switch (type) {
    case GeomAbs_Line: return QObject::tr("Straight edge");
    case GeomAbs_Circle: return QObject::tr("Circular edge");
    case GeomAbs_Ellipse: return QObject::tr("Elliptical edge");
    case GeomAbs_Hyperbola: return QObject::tr("Hyperbolic edge");
    case GeomAbs_Parabola: return QObject::tr("Parabolic edge");
    case GeomAbs_BezierCurve: return QObject::tr("Bézier edge");
    case GeomAbs_BSplineCurve: return QObject::tr("B-spline edge");
    case GeomAbs_OffsetCurve: return QObject::tr("Offset curve");
    default: return QObject::tr("Other curve");
  }
}

} // namespace

// Evaluate the section on the solid's own oriented faces, before applying the AIS placement.
std::variant<NativeChamferEdge, QString> CadLoadResult::nativeEdge(int index) const try
{
  if (index < 1 || index > edgeFaces.Extent() || shapes.size() != 1 || shapes.front().ShapeType() != TopAbs_SOLID)
    return QStringLiteral("Select an indexed edge of a single solid.");
  const auto edge = TopoDS::Edge(edgeFaces.FindKey(index));
  if (BRep_Tool::Degenerated(edge)) return QStringLiteral("The picked edge is degenerate.");
  const BRepAdaptor_Curve curve(edge);
  if (curve.GetType() != GeomAbs_Line) return QStringLiteral("The picked edge is curved. Pick a straight edge.");
  const auto first = curve.FirstParameter(), last = curve.LastParameter();
  if (!std::isfinite(first) || !std::isfinite(last) || Precision::IsInfinite(first)
      || Precision::IsInfinite(last) || last <= first || edge.NbChildren() != 2)
    return QStringLiteral("The edge needs a finite line trim with two vertices.");

  NativeChamferEdge result;
  double tolerance = std::max(Precision::Confusion(), BRep_Tool::Tolerance(edge));
  const std::array trimVertices{TopExp::FirstVertex(edge), TopExp::LastVertex(edge)};
  for (int i = 0; i < 2; ++i) {
    const auto& vertex = trimVertices[i];
    if (vertex.IsNull()) return QStringLiteral("The edge has no distinct start and end vertices.");
    tolerance = std::max(tolerance, BRep_Tool::Tolerance(vertex));
    const auto p = BRep_Tool::Pnt(vertex);
    auto& end = result.ends[i];
    end = {vertices.FindIndex(vertex), {p.X(), p.Y(), p.Z()}};
    if (!end.vertex || !end.point.allFinite() || p.Distance(curve.Value(i ? last : first)) > tolerance)
      return QStringLiteral("The native vertex does not match the trimmed line endpoint.");
  }
  auto& [start, finish] = result.ends;
  if (start.vertex == finish.vertex || (start.point - finish.point).norm() <= tolerance)
    return QStringLiteral("The trimmed edge has coincident endpoints.");
  if (std::lexicographical_compare(finish.point.data(), finish.point.data() + 3,
                                   start.point.data(), start.point.data() + 3)) std::swap(start, finish);

  const auto& neighbors = edgeFaces.FindFromIndex(index);
  if (neighbors.Size() != 2) return QStringLiteral("A straight external edge needs two distinct incident faces.");
  const auto middle = curve.Value(first + 0.5 * (last - first));
  const auto station = BRepBuilderAPI_MakeVertex(middle).Vertex();
  const V3d center{middle.X(), middle.Y(), middle.Z()};
  const auto direction = curve.Line().Direction();
  const V3d tangent{direction.X(), direction.Y(), direction.Z()};
  double clearance = 0.5 * (last - first);
  int sideIndex = 0;
  for (const auto& neighbor : neighbors) {
    const auto face = TopoDS::Face(neighbor);
    if (BRep_Tool::IsClosed(edge, face)) return QStringLiteral("A seam cannot define a straight external edge.");
    if (!boundaryOrientation(face.Orientation())) return QStringLiteral("The face has ambiguous material orientation.");
    tolerance = std::max(tolerance, BRep_Tool::Tolerance(face));
    auto& side = result.sides[sideIndex++];
    side.face = faces.FindIndex(face);
    const auto [axis, error] = localFaceAxis(face);
    if (!axis) return QStringLiteral("Cannot use incident face %1: %2").arg(side.face).arg(error);
    side.normal = axis->direction;
    if (std::abs(side.normal.dot(tangent)) * (last - first) > 2.0 * tolerance)
      return QStringLiteral("The trimmed line departs from its incident plane.");
    int occurrences = 0;
    for (TopExp_Explorer trim(face, TopAbs_EDGE); trim.More(); trim.Next()) {
      const auto& boundary = trim.Current();
      if (boundary.IsSame(edge)) {
        ++occurrences;
        if (!boundaryOrientation(boundary.Orientation()))
          return QStringLiteral("The edge is not an oriented boundary of the face.");
        side.inward = side.normal.cross(tangent).normalized();
        if (boundary.Orientation() == TopAbs_REVERSED) side.inward = -side.inward;
      } else {
        const BRepExtrema_DistShapeShape distance(station, boundary);
        if (!distance.IsDone()) return QStringLiteral("Cannot measure the distance to the adjacent trim.");
        clearance = std::min(clearance, distance.Value());
      }
    }
    if (!side.face || occurrences != 1) return QStringLiteral("The edge must bound each native face exactly once.");
  }
  auto& [firstSide, secondSide] = result.sides;
  if (firstSide.face > secondSide.face) std::swap(firstSide, secondSide);
  if (!result.hasPerpendicularFaces())
    return QStringLiteral("External chamfer requires two perpendicular planar faces.");
  const V3d bisector = (firstSide.inward + secondSide.inward).normalized();
  const double incidence = -std::max(firstSide.normal.dot(bisector), secondSide.normal.dot(bisector));
  if (incidence <= 0.0) return QStringLiteral("The smaller sector is outside the material at this concave edge.");
  const double offset = 8.0 * tolerance / incidence;
  if (!std::isfinite(offset) || offset >= 0.5 * clearance)
    return QStringLiteral("The local trim is too narrow to classify the material side at CAD tolerance.");
  for (const auto& side : result.sides) {
    const auto face = TopoDS::Face(faces(side.face).Oriented(TopAbs_FORWARD));
    if (BRepClass_FaceClassifier(face, toOccPoint(center + offset * side.inward), tolerance).State() != TopAbs_IN)
      return QStringLiteral("The section ray does not enter the trimmed face.");
  }
  BRepClass3d_SolidClassifier material(shapes.front());
  material.Perform(toOccPoint(center + offset * bisector), tolerance);
  if (material.State() != TopAbs_IN) return QStringLiteral("The smaller sector is not inside the solid.");
  material.Perform(toOccPoint(center - offset * bisector), tolerance);
  if (material.State() != TopAbs_OUT) return QStringLiteral("The outward side is not clear of the solid.");
  result.toleranceMm = tolerance;
  return result;
} catch (const Standard_Failure& failure) {
  return QStringLiteral("Cannot inspect the straight chamfer section: %1").arg(QString::fromUtf8(failure.what()));
}

QString OccController::chamferBindingError(const DrawingEdge& binding) const
{
  const auto* model = m_document.workpieceModel(binding.target);
  const auto faces = m_document.workpieceFaces(binding.target);
  if (!model || !faces.source) return tr("The mounted workpiece CAD is unavailable.");
  if (model->workpieceId != binding.workpieceId || model->path != binding.path
      || faces.source->fileSha256 != binding.fileSha256)
    return tr("The source workpiece or CAD file changed. Select its edge again.");
  if (model->modelInBase != binding.modelInBase)
    return tr("The workpiece placement changed. Reopen Generate Path.");
  return workpieceRevisionError(binding.target, binding.revision, tr("The workpiece topology changed. Select its edge again."));
}

std::variant<StraightEdgeSource, QString> OccController::chamferEdge(const DrawingEdge& binding) const
{
  if (const auto error = chamferBindingError(binding); !error.isEmpty()) return error;
  const auto faces = m_document.workpieceFaces(binding.target);
  auto result = faces.source->nativeEdge(binding.index);
  if (const auto* error = std::get_if<QString>(&result)) return *error;
  return StraightEdgeSource{faces.source, std::get<NativeChamferEdge>(result)};
}

namespace {

QString stripCoverageError(const std::array<V3d, 4>& corners, const TopoDS_Shape& support, const QString& label)
{
  BRepBuilderAPI_MakePolygon boundary(toOccPoint(corners[0]), toOccPoint(corners[1]),
                                      toOccPoint(corners[2]), toOccPoint(corners[3]), true);
  if (!boundary.IsDone()) return QObject::tr("Cannot construct the boundary of %1.").arg(label);
  BRepBuilderAPI_MakeFace strip(boundary.Wire(), true);
  if (!strip.IsDone()) return QObject::tr("Cannot construct the plane of %1.").arg(label);
  BRepAlgoAPI_Cut outside;
  outside.SetNonDestructive(true);
  outside.SetArguments({strip.Face()});
  outside.SetTools({support});
  outside.Build();
  if (!outside.IsDone() || outside.HasErrors() || outside.HasWarnings() || outside.Shape().IsNull())
    return QObject::tr("Cannot establish full-length coverage of %1.").arg(label);
  if (TopExp_Explorer(outside.Shape(), TopAbs_FACE).More())
    return QObject::tr("A workpiece trim crosses %1.").arg(label);
  return {};
}

} // namespace

QString StraightEdgeSource::trimError(double setback) const try
{
  if (setback == 0.0) return {};
  const auto& start = edge.ends[0].point;
  const auto& finish = edge.ends[1].point;
  if (setback <= edge.toleranceMm)
    return QObject::tr("The setback is within the CAD tolerance of %1 mm.").arg(edge.toleranceMm);
  std::array<V3d, 2> offsets;
  for (size_t i = 0; i < edge.sides.size(); ++i) {
    const auto& side = edge.sides[i];
    offsets[i] = setback * side.inward;
    const auto label = QObject::tr("the %1 mm setback on face %2").arg(setback).arg(side.face);
    const auto error = stripCoverageError({start, finish, finish + offsets[i], start + offsets[i]},
                                          solid->faces(side.face), label);
    if (!error.isEmpty()) return error;
  }
  if ((offsets[1] - offsets[0]).norm() <= edge.toleranceMm)
    return QObject::tr("The bevel width is within the CAD tolerance of %1 mm.").arg(edge.toleranceMm);
  // An internal opening can cross the bevel between two fully supported shoulders.
  return stripCoverageError({start + offsets[0], finish + offsets[0], finish + offsets[1], start + offsets[1]},
                            solid->shapes.front(), QObject::tr("the bevel between the shoulders"));
} catch (const Standard_Failure& failure) {
  return QObject::tr("Cannot check the chamfer against the face trims: %1").arg(QString::fromUtf8(failure.what()));
}

EdgePick OccViewport::pickedEdge(quint32 target) const
{
  const auto* model = m_document.workpieceModel(target);
  const auto faces = m_document.workpieceFaces(target);
  if (!model || !faces.source || faces.source->shapes.size() != 1)
    return QStringLiteral("Pick an applied workpiece solid.");
  try {
    const auto& context = m_viewer.context();
    const auto owner = Handle(StdSelect_BRepOwner)::DownCast(context->DetectedOwner());
    const auto ais = Handle(AIS_Shape)::DownCast(context->DetectedInteractive());
    if (ais.IsNull() || owner.IsNull() || owner->Selectable() != ais || !owner->HasShape()
        || m_application.objectIdFor(ais) != target || !ais->Shape().IsSame(faces.source->shapes.front()))
      return QStringLiteral("The hit does not belong to this mounted solid.");
    if (owner->Shape().ShapeType() != TopAbs_EDGE) return QStringLiteral("Pick the interior of a workpiece edge.");
    const int index = faces.source->edgeFaces.FindIndex(owner->Shape());
    if (!index) return QStringLiteral("The edge does not belong to the indexed source solid.");
    if (const auto error = faces.revisionError(); !error.isEmpty()) return error;
    const auto edge = TopoDS::Edge(owner->Shape());
    DrawingEdge result;
    result.target = target;
    result.workpieceId = model->workpieceId;
    result.path = model->path;
    result.revision = QString::fromLatin1(faces.source->modelSha256.toHex());
    result.fileSha256 = faces.source->fileSha256;
    result.modelInBase = model->modelInBase;
    result.index = index;
    const std::array vertices{TopExp::FirstVertex(edge), TopExp::LastVertex(edge)};
    for (size_t i = 0; i < vertices.size(); ++i) {
      if (vertices[i].IsNull()) continue;
      const auto p = BRep_Tool::Pnt(vertices[i]);
      result.ends[i] = V3d{p.X(), p.Y(), p.Z()};
    }
    if (BRep_Tool::Degenerated(edge)) {
      result.type = QObject::tr("Degenerate edge");
      result.lengthMm = 0.0;
    } else {
      const BRepAdaptor_Curve curve(edge);
      result.type = curveType(curve.GetType());
      const std::array trim{curve.FirstParameter(), curve.LastParameter()};
      bool bounded = true;
      for (size_t i = 0; i < trim.size(); ++i) {
        if (!std::isfinite(trim[i]) || Precision::IsInfinite(trim[i])) {
          bounded = false;
        } else if (!result.ends[i]) {
          const auto p = curve.Value(trim[i]);
          result.ends[i] = V3d{p.X(), p.Y(), p.Z()};
        }
      }
      if (bounded) {
        const double length = GCPnts_AbscissaPoint::Length(curve, Precision::Confusion());
        if (std::isfinite(length) && length >= 0.0) result.lengthMm = length;
      }
    }
    if (BRep_Tool::IsClosed(edge)) result.type = QObject::tr("%1 (closed)").arg(result.type);
    for (const auto& face : faces.source->edgeFaces.FindFromIndex(index))
      result.faces.append(faces.source->faces.FindIndex(face));
    std::sort(result.faces.begin(), result.faces.end());
    return result;
  } catch (const Standard_Failure& failure) {
    return QStringLiteral("Cannot inspect the workpiece edge: %1").arg(QString::fromUtf8(failure.what()));
  }
}

} // namespace RoboCrap3D
