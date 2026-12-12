#include "occviewport.h"
#include "cadloadresult.h"
#include "geometry/utils.h"

#include <AIS_InteractiveContext.hxx>
#include <BRepAdaptor_Curve.hxx>
#include <BRepAlgoAPI_Cut.hxx>
#include <BRepAlgoAPI_Common.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepAdaptor_Curve2d.hxx>
#include <BRepLib_CheckCurveOnSurface.hxx>
#include <BRepBuilderAPI_MakeWire.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <BRepPrimAPI_MakeRevol.hxx>
#include <GeomAdaptor.hxx>
#include <GeomAPI.hxx>
#include <Geom2dAPI_InterCurveCurve.hxx>
#include <GeomConvert.hxx>
#include <GeomConvert_BSplineCurveToBezierCurve.hxx>
#include <gp_Pln.hxx>
#include <Geom_BSplineCurve.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRepOffsetAPI_MakePipeShell.hxx>
#include <Geom_OffsetCurve.hxx>
#include <TopoDS_Wire.hxx>
#include <limits>
#include <mutex>
#include <gp_Circ.hxx>
#include <Geom_TrimmedCurve.hxx>
#include <gp_Cylinder.hxx>
#include <GC_MakeArcOfCircle.hxx>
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

V3d nativeVector(const gp_XYZ& xyz)
{
  return {xyz.X(), xyz.Y(), xyz.Z()};
}

QString coverageError(const TopoDS_Shape& strip, const NCollection_List<TopoDS_Shape>& supports)
{
  BRepAlgoAPI_Cut outside;
  outside.SetNonDestructive(true);
  outside.SetArguments({strip});
  outside.SetTools(supports);
  outside.Build();
  if (!outside.IsDone() || outside.HasErrors() || outside.HasWarnings() || outside.Shape().IsNull())
    return QObject::tr("Cannot establish full-length support coverage.");
  if (TopExp_Explorer(outside.Shape(), strip.ShapeType() == TopAbs_EDGE ? TopAbs_EDGE : TopAbs_FACE).More())
    return QObject::tr("The support does not cover the full trim.");
  return {};
}

QString wallSupportError(const TopoDS_Edge& edge, const TopoDS_Shape& wall, const V3d& depth)
{
  // Use only the coincident faces. An intersection consisting of the sharp edge
  // alone is not evidence that the wall follows the normal extrusion.
  const auto ribbon = BRepPrimAPI_MakePrism(edge, gp_Vec(depth.x(), depth.y(), depth.z())).Shape();
  BRepAlgoAPI_Common common;
  common.SetNonDestructive(true);
  common.SetArguments({ribbon});
  common.SetTools({wall});
  common.Build();
  if (!common.IsDone() || common.HasErrors() || common.HasWarnings() || common.Shape().IsNull())
    return QObject::tr("Cannot resolve the perpendicular wall along the spline.");
  NCollection_List<TopoDS_Shape> patches;
  for (TopExp_Explorer face(common.Shape(), TopAbs_FACE); face.More(); face.Next())
    patches.Append(face.Current());
  if (patches.IsEmpty()) return QObject::tr("The wall does not coincide with a perpendicular extrusion.");
  return coverageError(edge, patches);
}

class OcctChamferCurve final : public ChamferCurve
{
public:
  OcctChamferCurve(const BRepAdaptor_Curve& edge, bool reversed, const V3d& normal)
    : m_normal(normal)
  {
    const auto basis = edge.Is3DCurve() ? edge.Curve().Curve() : GeomAdaptor::MakeCurve(edge);
    m_curve = new Geom_TrimmedCurve(basis, edge.FirstParameter(), edge.LastParameter(), true, false);
    if (edge.Is3DCurve()) m_curve->Transform(edge.Trsf());
    if (reversed) m_curve->Reverse();
  }

  QString qualifySpline(const gp_Pln& plane, double tolerance)
  {
    auto spline = GeomConvert::CurveToBSplineCurve(m_curve);
    for (int i = 1; i <= spline->NbPoles(); ++i)
      if (plane.Distance(spline->Pole(i)) > tolerance)
        return QObject::tr("The trimmed spline departs from its supporting plane.");
    // Remove only the proven CAD-tolerance normal residual, preserving weights and parameters.
    const auto planar = GeomAPI::To2d(spline, plane);
    const Geom2dAPI_InterCurveCurve crossing(planar, tolerance);
    if (!crossing.Intersector().IsDone() || crossing.NbPoints() || crossing.NbSegments())
      return QObject::tr("The planar trim self-intersects or cannot be resolved.");
    spline = Handle(Geom_BSplineCurve)::DownCast(GeomAPI::To3d(planar, plane));
    if (spline.IsNull()) return QObject::tr("Cannot retain the planar spline parameterization.");
    m_curve = spline;
    const double start = spline->FirstParameter(), width = spline->LastParameter() - start;
    for (int k = spline->FirstUKnotIndex() + 1; k < spline->LastUKnotIndex(); ++k)
      breaks.push_back((spline->Knot(k) - start) / width);
    for (int i = 0; i < static_cast<int>(breaks.size()); ++i) {
      const auto left = section(breaks[i], i), right = section(breaks[i], i + 1);
      if (!left.frame.col(0).isApprox(right.frame.col(0), GeomConst::Eps)
          || (left.frame.col(3) - right.frame.col(3)).norm() > tolerance || !positiveFinite(left.speed)
          || !positiveFinite(right.speed) || !nearlyEqual(left.turn / left.speed, right.turn / right.speed, GeomConst::Eps))
        return QObject::tr("The spline tangent or frame rotation per millimetre changes discontinuously at a knot.");
    }
    return {};
  }

  ChamferSection section(double fraction, int span = -1) const override
  {
    const std::lock_guard lock(m_access);
    const double start = m_curve->FirstParameter(), width = m_curve->LastParameter() - start;
    const double u = fraction == 1.0 ? m_curve->LastParameter() : start + fraction * width;
    Geom_Curve::ResD3 p;
    if (const auto spline = Handle(Geom_BSplineCurve)::DownCast(m_curve)) {
      if (span < 0)
        span = static_cast<int>(std::upper_bound(breaks.begin(), breaks.end(), fraction) - breaks.begin());
      const int k = spline->FirstUKnotIndex() + span;
      spline->LocalD3(std::clamp(u, spline->Knot(k), spline->Knot(k + 1)), k, k + 1, p.Point, p.D1, p.D2, p.D3);
    } else p = m_curve->EvalD3(u);
    const V3d d = nativeVector(p.D1.XYZ()), dd = nativeVector(p.D2.XYZ());
    const double speed = d.norm();
    const V3d x = d / speed, y = m_normal.cross(x);
    const double tangential = x.dot(dd), turn = y.dot(dd) / speed;
    return {makeTransform(basis2rot({x, y, m_normal}), nativeVector(p.Point.XYZ())),
            width * speed, width * width * tangential, width * turn,
            width * width * (y.dot(nativeVector(p.D3.XYZ())) - 2.0 * turn * tangential) / speed};
  }

  std::optional<double> cutCurvatureBound(double midpointOffset) const override try
  {
    if (const auto spline = Handle(Geom_BSplineCurve)::DownCast(m_curve)) {
      const std::lock_guard lock(m_access);
      GeomConvert_BSplineCurveToBezierCurve spans(spline);
      double maximum = 0.0;
      for (int i = 1; i <= spans.NbArcs(); ++i) {
        const auto bound = spanCurvatureBound(spans.Arc(i), midpointOffset);
        if (!bound) return {};
        maximum = std::max(maximum, *bound);
      }
      return maximum;
    }
    const auto middle = section(0.5);
    const double curvature = middle.turn / middle.speed;
    if (2.0 * midpointOffset * curvature >= 1.0) return {};
    return std::abs(curvature / (1.0 - midpointOffset * curvature));
  } catch (const Standard_Failure&) {
    return {};
  }

  QString stripError(const std::array<V3d, 2>& offsets, double tolerance, const TopoDS_Shape& support) const
  {
    const std::lock_guard lock(m_access);
    const auto swept = strip(offsets, tolerance);
    if (const auto* error = std::get_if<QString>(&swept)) return *error;
    const auto& shape = std::get<TopoDS_Shape>(swept);
    if (shape.IsNull() || !TopExp_Explorer(shape, TopAbs_FACE).More())
      return QObject::tr("Cannot construct a full-length face.");
    return coverageError(shape, {support});
  }

private:
  std::variant<TopoDS_Shape, QString> strip(const std::array<V3d, 2>& offsets, double tolerance) const
  {
    const V3d corner = nativeVector(m_curve->StartPoint().XYZ());
    const auto a = toOccPoint(corner + offsets[0]), b = toOccPoint(corner + offsets[1]);
    const TopoDS_Edge sectionEdge = BRepBuilderAPI_MakeEdge(a, b);
    const GeomAdaptor_Curve curve(m_curve);
    if (curve.GetType() == GeomAbs_Line)
      return BRepPrimAPI_MakePrism(sectionEdge, gp_Vec(m_curve->StartPoint(), m_curve->EndPoint())).Shape();
    const gp_Dir normal(m_normal.x(), m_normal.y(), m_normal.z());
    if (curve.GetType() == GeomAbs_Circle) {
      const gp_Ax1 axis(curve.Circle().Location(), normal);
      if (std::min(gp_Lin(axis).Distance(a), gp_Lin(axis).Distance(b)) <= tolerance)
        return QObject::tr("The setback collapses a circular shoulder at CAD tolerance.");
      return BRepPrimAPI_MakeRevol(sectionEdge, axis, curve.LastParameter() - curve.FirstParameter(), true).Shape();
    }

    const TopoDS_Edge spine = BRepBuilderAPI_MakeEdge(m_curve);
    if (offsets[0].isZero(0.0)) {
      // A face strip starts at the sharp edge; its admitted ray is either axial or planar.
      const auto& ray = offsets[1];
      const gp_Vec across(ray.x(), ray.y(), ray.z());
      if (std::abs(ray.dot(m_normal)) > 0.5 * ray.norm())
        return BRepPrimAPI_MakePrism(spine, across).Shape();
      // The boundary must be simple in physical plane coordinates, not just in sweep UV.
      const gp_Pln plane(a, normal);
      const auto d = m_curve->EvalD1(m_curve->FirstParameter());
      const double offset = across.Dot(gp_Dir(d.D1.Crossed(normal)));
      const Handle(Geom_OffsetCurve) shoulder = new Geom_OffsetCurve(m_curve, offset, normal, true);
      const TopoDS_Edge outer = BRepBuilderAPI_MakeEdge(shoulder);
      const TopoDS_Edge end = BRepBuilderAPI_MakeEdge(TopExp::LastVertex(spine), TopExp::LastVertex(outer));
      const TopoDS_Edge begin = BRepBuilderAPI_MakeEdge(TopExp::FirstVertex(outer), TopExp::FirstVertex(spine));
      BRepBuilderAPI_MakeWire wire(spine, end, TopoDS::Edge(outer.Reversed()), begin);
      if (!wire.IsDone()) return QObject::tr("Cannot close the full setback boundary.");
      BRepBuilderAPI_MakeFace band(plane, wire.Wire(), true);
      if (!band.IsDone() || !BRepCheck_Analyzer(band.Face(), true, false, true).IsValid())
        return QObject::tr("The setback strip has a self-intersection or invalid boundary.");
      return band.Shape();
    }
    BRepOffsetAPI_MakePipeShell sweep(BRepBuilderAPI_MakeWire(spine).Wire());
    sweep.SetMode(normal);
    sweep.SetTolerance(tolerance);
    sweep.Add(BRepBuilderAPI_MakeWire(sectionEdge).Wire(), TopExp::FirstVertex(spine));
    sweep.Build();
    if (!sweep.IsDone() || !(sweep.ErrorOnSurface() >= 0.0 && sweep.ErrorOnSurface() <= tolerance))
      return QObject::tr("Cannot sweep the bevel within the source CAD tolerance.");
    return sweep.Shape();
  }

  // A rational Bezier arc has homogeneous coordinates H=(w*x,w*y,w). Its signed
  // curvature is det(H,H',H'') * w^3 / |w*(wx,wy)' - w'*(wx,wy)|^3.
  // Bernstein convex hulls enclose each factor over the entire native span.
  std::optional<double> spanCurvatureBound(const Handle(Geom_BezierCurve)& arc,
                                           double midpointOffset, int depth = 0) const
  {
    const int degree = arc->Degree();
    const V3d origin = nativeVector(arc->Pole(1).XYZ());
    const V3d x = nativeVector(arc->EvalD1(0.5).D1.XYZ()).normalized();
    if (!x.allFinite() || x.isZero()) return {};
    const V3d y = m_normal.cross(x);
    std::vector<V3d> poles, first, second;
    double maxWeight = 0.0;
    for (int i = 1; i <= degree + 1; ++i) {
      const V3d p = nativeVector(arc->Pole(i).XYZ()) - origin;
      const double w = arc->Weight(i);
      maxWeight = std::max(maxWeight, w);
      poles.emplace_back(w * p.dot(x), w * p.dot(y), w);
      if (i > 1) first.push_back(degree * (poles.back() - poles[i - 2]));
      if (i > 2) second.push_back((degree - 1) * (first.back() - first[i - 3]));
    }
    double forward = std::numeric_limits<double>::infinity(), low = 0.0, high = 0.0;
    for (const auto& p : poles)
      for (const auto& d : first) {
        const double projection = p.z() * d.x() - d.z() * p.x();
        if (!std::isfinite(projection)) return {};
        forward = std::min(forward, projection);
        const V3d cross = p.cross(d);
        for (const auto& dd : second) {
          const double determinant = cross.dot(dd);
          if (!std::isfinite(determinant)) return {};
          low = std::min(low, determinant);
          high = std::max(high, determinant);
        }
      }
    if (forward > 0.0) {
      const double scale = std::pow(maxWeight / forward, 3);
      low *= scale;
      high *= scale;
      // The full shoulder is twice as far from the edge as the TCP.
      if (std::isfinite(low) && std::isfinite(high)
          && 2.0 * std::max(midpointOffset * low, midpointOffset * high) < 1.0) {
        const double bound = std::max(-low / (1.0 - midpointOffset * low),
                                      high / (1.0 - midpointOffset * high));
        if (std::isfinite(bound)) return bound;
      }
    }
    if (depth == 20) return {};
    double maximum = 0.0;
    for (double start : {0.0, 0.5}) {
      const auto half = Handle(Geom_BezierCurve)::DownCast(arc->Copy());
      half->Segment(start, start + 0.5);
      const auto bound = spanCurvatureBound(half, midpointOffset, depth + 1);
      if (!bound) return {};
      maximum = std::max(maximum, *bound);
    }
    return maximum;
  }

  Handle(Geom_BoundedCurve) m_curve;
  V3d m_normal;
  mutable std::mutex m_access; // A saved motion and the GUI can evaluate the same detached geometry.
};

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
  const bool arc = curve.GetType() == GeomAbs_Circle;
  const bool spline = curve.GetType() == GeomAbs_BSplineCurve || curve.GetType() == GeomAbs_BezierCurve;
  const bool curved = arc || spline;
  if (!curved && curve.GetType() != GeomAbs_Line)
    return QStringLiteral("External chamfer requires an open line, circular arc or planar spline.");
  const auto first = curve.FirstParameter(), last = curve.LastParameter();
  if (!std::isfinite(first) || !std::isfinite(last) || Precision::IsInfinite(first)
      || Precision::IsInfinite(last) || last <= first || (arc && last - first >= 2.0 * GeomConst::Pi) || edge.NbChildren() != 2)
    return QStringLiteral("The edge needs a finite open trim with two vertices.");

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
      return QStringLiteral("The native vertex does not match the trimmed curve endpoint.");
  }
  auto& [start, finish] = result.ends;
  if (start.vertex == finish.vertex || (start.point - finish.point).norm() <= tolerance)
    return QStringLiteral("The trimmed edge has coincident endpoints.");
  const bool reversed = std::lexicographical_compare(finish.point.data(), finish.point.data() + 3,
                                                     start.point.data(), start.point.data() + 3);
  if (reversed) std::swap(start, finish);
  using Kind = NativeChamferEdge::Kind;
  result.kind = spline ? Kind::Spline : arc ? Kind::Arc : Kind::Straight;
  result.lengthMm = GCPnts_AbscissaPoint::Length(curve, first, last, tolerance);
  if (!positiveFinite(result.lengthMm)) return QStringLiteral("The native trim has no finite length.");

  const auto& neighbors = edgeFaces.FindFromIndex(index);
  if (neighbors.Size() != 2) return QStringLiteral("An external edge needs two distinct incident faces.");
  const auto middle = curve.EvalD1(first + 0.5 * (last - first));
  const V3d center = nativeVector(middle.Point.XYZ());
  const auto station = BRepBuilderAPI_MakeVertex(toOccPoint(center)).Vertex();
  const V3d tangent = nativeVector(gp_Dir(middle.D1).XYZ());
  V3d normal = tangent.cross(referenceAxis(tangent)).normalized();
  if (arc) normal = nativeVector(curve.Circle().Axis().Direction().XYZ()) * (reversed ? -1.0 : 1.0);
  gp_Pln plane;
  double clearance = 0.5 * result.lengthMm;
  if (curved && (!BRep_Tool::SameParameter(edge) || !BRep_Tool::SameRange(edge)))
    return QStringLiteral("The curve and its face trims do not share a parameter range.");
  int wallSide = -1;
  V3d wallAxis = V3d::Zero();
  int sideIndex = 0;
  for (const auto& neighbor : neighbors) {
    const auto face = TopoDS::Face(neighbor);
    if (BRep_Tool::IsClosed(edge, face)) return QStringLiteral("A seam cannot define an external edge.");
    if (!boundaryOrientation(face.Orientation())) return QStringLiteral("The face has ambiguous material orientation.");
    tolerance = std::max(tolerance, BRep_Tool::Tolerance(face));
    auto& side = result.sides[sideIndex++];
    side.face = faces.FindIndex(face);
    if (curved) {
      BRepLib_CheckCurveOnSurface correspondence(edge, face);
      correspondence.Perform();
      if (!correspondence.IsDone() || !(correspondence.MaxDistance() <= tolerance))
        return QStringLiteral("The curve does not match the boundary of face %1 over its trim.").arg(side.face);
    }
    const BRepAdaptor_Surface surface(face);
    const auto [axis, error] = localFaceAxis(face);
    if (!axis && (spline || (arc && surface.GetType() == GeomAbs_Cylinder))) {
      if (wallSide >= 0) return QStringLiteral("A curved profile needs one planar support.");
      wallSide = sideIndex - 1;
      if (arc) {
        const auto cylinder = surface.Cylinder();
        const auto circle = curve.Circle();
        const gp_Lin cylinderAxis(cylinder.Axis());
        wallAxis = nativeVector(cylinderAxis.Direction().XYZ());
        const double tilt = wallAxis.cross(normal).norm();
        if (tilt > GeomConst::Eps || cylinderAxis.Distance(circle.Location())
            + std::abs(cylinder.Radius() - circle.Radius()) + circle.Radius() * tilt > tolerance)
          return QStringLiteral("The arc and cylindrical wall do not share an axis and radius at CAD tolerance.");
      }
      const auto uv = BRepAdaptor_Curve2d(edge, face).Value(first + 0.5 * (last - first));
      const auto sample = surface.EvalD1(uv.X(), uv.Y());
      side.normal = nativeVector(gp_Dir(sample.D1U.Crossed(sample.D1V)).XYZ());
      if (face.Orientation() == TopAbs_REVERSED) side.normal = -side.normal;
    } else {
      if (!axis) return QStringLiteral("Cannot use incident face %1: %2").arg(side.face).arg(error);
      side.normal = axis->direction;
      if (arc) {
        const auto circle = curve.Circle();
        const double tilt = side.normal.cross(normal).norm();
        if (tilt > GeomConst::Eps || std::abs(side.normal.dot(nativeVector(circle.Location().XYZ()) - axis->center))
            + circle.Radius() * tilt > tolerance)
          return QStringLiteral("The circle does not lie in the incident plane at CAD tolerance.");
      } else if (spline) {
        normal = side.normal;
        plane = gp_Pln(toOccPoint(axis->center), gp_Dir(normal.x(), normal.y(), normal.z()));
      } else if (std::abs(side.normal.dot(center - axis->center))
                 + 0.5 * result.lengthMm * std::abs(side.normal.dot(tangent)) > tolerance)
        return QStringLiteral("The trimmed line departs from its incident plane.");
    }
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
  if (arc && (wallSide < 0 || wallAxis.cross(result.sides[1 - wallSide].normal).norm() > GeomConst::Eps))
    return QStringLiteral("An arc needs a plane perpendicular to the cylindrical wall axis.");
  auto& [firstSide, secondSide] = result.sides;
  if (std::abs(firstSide.normal.dot(secondSide.normal)) > GeomConst::Eps
      || std::abs(firstSide.inward.dot(secondSide.inward)) > GeomConst::Eps)
    return QStringLiteral("External chamfer requires perpendicular incident faces.");
  const V3d bisector = -result.outward();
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
  auto geometry = std::make_shared<OcctChamferCurve>(curve, reversed, normal);
  if (spline) {
    if (const auto error = geometry->qualifySpline(plane, tolerance); !error.isEmpty()) return error;
    for (int i = 0; i < 2; ++i) {
      const auto end = geometry->section(i);
      if (!positiveFinite(end.speed) || !((end.frame.col(3).head<3>() - result.ends[i].point).norm() <= tolerance))
        return QStringLiteral("The planar spline has an unresolved trim endpoint.");
    }
    // A convex wall extends opposite the plane normal. With a line stored as a
    // spline between two planes, the last plane supplied the profile normal.
    const int wallIndex = std::max(0, wallSide);
    auto& wall = result.sides[wallIndex];
    auto& planar = result.sides[1 - wallIndex];
    const V3d lateral = geometry->frame(0.5).col(1).head<3>();
    if ((wall.inward + normal).norm() > GeomConst::Eps || planar.inward.cross(lateral).norm() > GeomConst::Eps)
      return QStringLiteral("The oriented face sections do not match the planar spline frame.");
    if (const auto error = wallSupportError(edge, faces(wall.face), -result.lengthMm * normal); !error.isEmpty())
      return error;
    wall.inward = -normal;
    planar.inward = std::copysign(1.0, planar.inward.dot(lateral)) * lateral;
  }
  result.curve = std::move(geometry);
  if (firstSide.face > secondSide.face) std::swap(firstSide, secondSide);
  result.toleranceMm = tolerance;
  return result;
} catch (const Standard_Failure& failure) {
  return QStringLiteral("Cannot inspect the external chamfer section: %1").arg(QString::fromUtf8(failure.what()));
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

std::variant<ChamferEdgeSource, QString> OccController::chamferEdge(const DrawingEdge& binding) const
{
  if (const auto error = chamferBindingError(binding); !error.isEmpty()) return error;
  const auto faces = m_document.workpieceFaces(binding.target);
  auto result = faces.source->nativeEdge(binding.index);
  if (const auto* error = std::get_if<QString>(&result)) return *error;
  return ChamferEdgeSource{faces.source, std::get<NativeChamferEdge>(std::move(result))};
}

QString ChamferEdgeSource::trimError(double setback) const try
{
  if (setback == 0.0) return {};
  if (setback <= edge.toleranceMm)
    return QObject::tr("The setback is within the CAD tolerance of %1 mm.").arg(edge.toleranceMm);
  const auto* geometry = dynamic_cast<const OcctChamferCurve*>(edge.curve.get());
  if (!geometry) return QObject::tr("Missing native CAD trim for setback verification.");
  const M4d start = geometry->frame(0.0), middle = geometry->frame(0.5);
  const M3d rotate = start.topLeftCorner<3, 3>() * middle.topLeftCorner<3, 3>().transpose();
  const std::array<V3d, 3> offsets{V3d::Zero(), setback * (rotate * edge.sides[0].inward),
                                   setback * (rotate * edge.sides[1].inward)};
  if ((offsets[1] - offsets[2]).norm() <= edge.toleranceMm)
    return QObject::tr("The bevel width is within the CAD tolerance of %1 mm.").arg(edge.toleranceMm);
  constexpr std::array<std::pair<int, int>, 3> sections{{{0, 1}, {0, 2}, {1, 2}}};
  for (size_t i = 0; i < sections.size(); ++i) {
    const bool bevel = i == edge.sides.size();
    const auto& support = bevel ? solid->shapes.front() : solid->faces(edge.sides[i].face);
    const auto label = bevel ? QObject::tr("the bevel between the shoulders")
        : QObject::tr("the %1 mm setback on face %2").arg(setback).arg(edge.sides[i].face);
    const auto [from, to] = sections[i];
    const auto error = geometry->stripError({offsets[from], offsets[to]}, edge.toleranceMm, support);
    if (!error.isEmpty()) return label + ": " + error;
  }
  return {};
} catch (const Standard_Failure& failure) {
  return QObject::tr("Cannot check the chamfer against the face trims: %1").arg(QString::fromUtf8(failure.what()));
}

QString ChamferEdgeSource::stagingError(const DrawingCylinder& band, const V3d& travel) const try
{
  // The moving circular end face sweeps a planar slot; extrude it over the nominal working length.
  const V3d along = travel.normalized();
  const V3d across = band.radius * band.axis.cross(along);
  const V3d start = band.origin - (0.5 * band.length) * band.axis;
  const V3d finish = start + travel;
  const auto a = toOccPoint(start + across), b = toOccPoint(start - across);
  const auto c = toOccPoint(finish - across), d = toOccPoint(finish + across);
  const auto entry = GC_MakeArcOfCircle(a, toOccPoint(start - band.radius * along), b);
  const auto exit = GC_MakeArcOfCircle(c, toOccPoint(finish + band.radius * along), d);
  if (!entry.IsDone() || !exit.IsDone()) return QObject::tr("Cannot construct the nominal cutter caps.");
  BRepBuilderAPI_MakeWire wire(BRepBuilderAPI_MakeEdge(entry.Value()).Edge(), BRepBuilderAPI_MakeEdge(b, c).Edge(),
                               BRepBuilderAPI_MakeEdge(exit.Value()).Edge(), BRepBuilderAPI_MakeEdge(d, a).Edge());
  BRepBuilderAPI_MakeFace slot(wire.Wire(), true);
  TopoDS_Shape sweep = slot.Face();
  if (band.length > 0.0) {
    const V3d width = band.length * band.axis;
    sweep = BRepPrimAPI_MakePrism(sweep, gp_Vec(width.x(), width.y(), width.z())).Shape();
  }
  const BRepExtrema_DistShapeShape distance(sweep, solid->shapes.front());
  if (!distance.IsDone() || distance.InnerSolution() || !(distance.Value() > edge.toleranceMm))
    return QObject::tr("Cannot establish nominal cutter clearance along the staging transfer.");
  return {};
} catch (const Standard_Failure& failure) {
  return QObject::tr("Cannot measure staging clearance: %1").arg(QString::fromUtf8(failure.what()));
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
