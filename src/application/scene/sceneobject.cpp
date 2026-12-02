#include "sceneobject.h"
#include "viewport/assetpaths.h"
#include "geometry/utils.h"
#include "viewport/occcontroller.h"

#include <QDir>
#include <QVariantMap>

#include <algorithm>
#include <cmath>

#include <utility>

namespace {

// Four decimals; magnitudes below half the last digit show as zero, never "-0.0000".
QString formatReal(double value)
{
  return QString::number(std::abs(value) < 0.00005 ? 0.0 : value, 'f', 4);
}

QString formatVector(const std::array<double, 3>& value)
{
  return QStringLiteral("[%1; %2; %3]")
      .arg(formatReal(value[0]), formatReal(value[1]), formatReal(value[2]));
}

QVariant propertyRow(const QString& label, const QString& value)
{
  return QVariantMap{{QStringLiteral("label"), label}, {QStringLiteral("value"), value}};
}

// A 1 px line between groups of rows.
QVariant separatorRow()
{
  return QVariantMap{{QStringLiteral("separator"), true}};
}

// A group heading with a check box bound to the named SceneObject visibility property.
QVariant toggleRow(const QString& label, const QString& property)
{
  return QVariantMap{{QStringLiteral("label"), label}, {QStringLiteral("toggle"), property}};
}

QString radiusDiameter(double radius)
{
  return QStringLiteral("%1 / %2").arg(formatReal(radius), formatReal(2 * radius));
}

RoboCrap3D::DrawingPart calibrationStand(const QString& fileName, const V3d& origin)
{
  const QDir cad(RoboCrap3D::ViewportAssets::applicationAssets().cadDirectory);
  return {RoboCrap3D::DrawingModel{cad.filePath(fileName), makeTranslation(origin)}, {{140, 140, 140}, 0.0, true}};
}

// Strokes of machining and calibration paths: the working move (machining turn, probe Approach)
// green and wider, PTP purple, the other LIN/CIRC moves blue.
constexpr RoboCrap3D::DrawingStyle WorkingStroke{{30, 130, 45}, 3.0};
constexpr RoboCrap3D::DrawingStyle PtpStroke{{90, 65, 130}, 2.0};
constexpr RoboCrap3D::DrawingStyle TransferStroke{{0, 100, 210}, 2.0};

// TCP positions of points[first..last], without repeated positions.
QList<V3d> tcpPolyline(const QVector<ChamferJointPoint>& points, qsizetype first, qsizetype last)
{
  QList<V3d> positions;
  for (qsizetype i = first; i <= last; ++i) {
    const V3d position = points[i].tcp.block<3, 1>(0, 3);
    if (positions.isEmpty() || (position - positions.back()).squaredNorm() > 1e-14)
      positions.append(position);
  }
  return positions;
}

} // namespace

SceneObject::SceneObject(quint32 objectId, const Description& description, QObject* parent)
  : QObject(parent), m_objectId(objectId), m_name(description.name), m_kind(description.kind),
    m_classification(description.classification), m_sourceUrl(description.sourceUrl)
{}

QJsonObject SceneObject::refineJob() const
{
  const auto* job = std::get_if<QJsonObject>(&m_shape);
  return job ? *job : QJsonObject{};
}

void SceneObject::setRefineJob(const QJsonObject& job, quint32 target)
{
  m_shape = job;
  m_refineTarget = target;
  emit refineJobChanged();
  emit propertiesChanged();
}

QString SceneWorkpiece::endGaugeCadPath()
{
  return QDir(RoboCrap3D::ViewportAssets::applicationAssets().cadDirectory).filePath(QStringLiteral("EG22.brep"));
}

void SceneObject::setWorkpieceError(const QString& error)
{
  if (auto* mount = std::get_if<SceneWorkpiece>(&m_shape)) {
    mount->imported = {};
    mount->imported.datums.error = error;
    emit propertiesChanged();
  }
}

void SceneObject::setScanSamplingInput(const QJsonObject& input)
{
  if (!isRefineScan()) return;
  std::get<SceneTouchPath>(m_shape).samplingInput = input;
  emit propertiesChanged();
}

QVariantList SceneObject::edgeProperties(const RoboCrap3D::DrawingEdge& edge) const
{
  QStringList faces;
  for (int face : edge.faces) faces.append(QString::number(face));
  QVariantList rows{propertyRow(tr("Workpiece"), name()), propertyRow(tr("Object ID"), QString::number(objectId())),
                    propertyRow(tr("Type"), edge.type), propertyRow(tr("Edge"), QString::number(edge.index)),
                    propertyRow(tr("Length, mm"), edge.lengthMm ? formatReal(*edge.lengthMm) : tr("Unavailable")),
                    propertyRow(tr("Adjacent faces"), faces.isEmpty() ? tr("None") : faces.join(", "))};
  for (bool base : {false, true}) {
    rows.append(separatorRow());
    rows.append(QVariantMap{{"heading", base ? tr("Endpoints in BASE, mm") : tr("Endpoints in CAD, mm")}});
    for (size_t i = 0; i < edge.ends.size(); ++i) {
      QString value = tr("Unavailable");
      if (edge.ends[i]) {
        V3d point = *edge.ends[i];
        if (base) point = edge.modelInBase.topRows<3>() * edge.ends[i]->homogeneous();
        value = formatVector({point.x(), point.y(), point.z()});
      }
      rows.append(propertyRow(i == 0 ? tr("Start") : tr("End"), value));
    }
  }
  return rows;
}

QVariantList SceneObject::properties() const
{
  if (const auto* motion = machiningPath(); motion && motion->parameters().straight) {
    const auto& path = motion->parameters();
    return {propertyRow(tr("Cutter radius, mm"), formatReal(ChamferPathParameters::NominalRadiusMm)),
            propertyRow(tr("Surface offset, mm"), formatReal(path.nominalSeparationMm()))};
  }
  if (const auto* path = touchPath(); path && isRefineScan()) {
    const auto& plan = path->motion->plan();
    QVariantList rows{propertyRow(tr("Included contacts"), QString::number(plan.touchCount(ProbeTouchPurpose::Scan))),
            propertyRow(tr("Probe orientation"), path->source.sphereScan() ? QStringLiteral("G1 + G2")
                                                                          : QStringLiteral("G%1").arg(plan.passes.front().group))};
    if (path->source.sphereScan()) rows.append(propertyRow(tr("Target"), QStringLiteral("SPH25")));
    else {
      rows.append(propertyRow(tr("Job ID"), path->source.uuid));
      rows.append(propertyRow(tr("Job revision"), QString::number(path->source.revision)));
    }
    if (!path->samplingInput.isEmpty())
      rows.append(propertyRow(tr("Sampled job"), path->samplingInput.value("job_id").toString()));
    return rows;
  }
  if (const auto* job = std::get_if<QJsonObject>(&m_shape))
    return {propertyRow(tr("Object"), job->value("workpieceName").toString()),
            propertyRow(tr("Method"), tr("By 3 Planes")),
            propertyRow(tr("Included contacts"), QString::number(job->value("includedCount").toInt())),
            propertyRow(tr("Revision"), QString::number(job->value("revision").toInt())),
            propertyRow(tr("Job ID"), job->value("id").toString())};
  if (const auto* value = plane()) {
    const auto& normal = value->coefficients();
    return {propertyRow(tr("Normal"), formatVector({normal[0], normal[1], normal[2]})),
            propertyRow(tr("Origin"), formatVector(value->origin())),
            propertyRow(tr("Width"), formatReal(value->width())),
            propertyRow(tr("Height"), formatReal(value->height())),
            propertyRow(tr("Points"), QString::number(value->points().size())),
            propertyRow(tr("Offset (d)"), formatReal(normal[3]))};
  }
  if (const auto* value = cylinder()) {
    return {propertyRow(tr("Origin"), formatVector(value->origin())),
            propertyRow(tr("Axis"), formatVector(value->axis())),
            propertyRow(tr("Radius"), formatReal(value->radius())),
            propertyRow(tr("Diameter"), formatReal(2 * value->radius())),
            propertyRow(tr("Length"), formatReal(value->length())),
            propertyRow(tr("Points"), QString::number(value->points().size()))};
  }
  if (const auto* gauge = workpiece()) {
    if (gauge->external() && !gauge->imported.source)
      return {propertyRow(tr("CAD model"), gauge->modelPath), propertyRow(tr("Status"), gauge->imported.datums.error)};
    const auto& frame = gauge->workpieceInBase;
    return {propertyRow(tr("Observations"), gauge->source),
            propertyRow(tr("Origin in {B}, mm"), formatVector(toArray(frame.col(3).head<3>()))),
            propertyRow(tr("X of {W} in {B}"), formatVector(toArray(frame.col(0).head<3>()))),
            propertyRow(tr("Y of {W} in {B}"), formatVector(toArray(frame.col(1).head<3>()))),
            propertyRow(tr("Z of {W} in {B}"), formatVector(toArray(frame.col(2).head<3>())))};
  }
  if (const auto* value = sphere()) {
    const V3d& center = value->center;
    const V3d& rough = value->roughCenter;
    return {propertyRow(tr("Nominal radius"), formatReal(value->radius)),
            propertyRow(tr("Nominal diameter"), formatReal(2 * value->radius)),
            separatorRow(),
            toggleRow(tr("Ball-center sphere"), QStringLiteral("showBallCenterSphere")),
            propertyRow(tr("Radius/Diameter"), radiusDiameter(value->ballCenterRadius)),
            separatorRow(),
            toggleRow(tr("Compensated sphere"), QStringLiteral("showCompensatedSphere")),
            propertyRow(tr("Radius/Diameter"), radiusDiameter(value->compensatedRadius)),
            separatorRow(),
            propertyRow(tr("Center"), formatVector({center.x(), center.y(), center.z()})),
            propertyRow(tr("Fitted center (jog)"), formatVector({rough.x(), rough.y(), rough.z()})),
            propertyRow(tr("Fit RMS"), formatReal(value->rms)),
            propertyRow(tr("Points"), QString::number(value->roughPoints.size()))};
  }
  return {};
}

void SceneObject::setName(const QString& name)
{
  if (m_name == name) return;
  m_name = name;
  emit nameChanged();
}

void SceneObject::setMachiningPath(SceneMachiningData data)
{
  m_machiningPath = new SceneMachiningPath(std::move(data), this);
}

void SceneObject::setVisible(bool visible)
{
  if (m_visible == visible) return;
  m_visible = visible;
  emit visibleChanged();
}

void SceneObject::setDiagnosticOverlays(bool showPoints, bool showNormals)
{
  if (m_showPoints == showPoints && m_showNormals == showNormals) return;
  m_showPoints = showPoints;
  m_showNormals = showNormals;
  emit diagnosticOverlaysChanged();
}

void SceneObject::setSphereDisplay(bool ballCenter, bool compensated)
{
  if (m_showBallCenterSphere == ballCenter && m_showCompensatedSphere == compensated) return;
  m_showBallCenterSphere = ballCenter;
  m_showCompensatedSphere = compensated;
  emit sphereDisplayChanged();
}

std::optional<RoboCrap3D::DrawingObject> SceneObject::drawing(bool placementPreview) const
{
  using namespace RoboCrap3D;
  DrawingObject result{objectId(), {}, visible(), drawingDiagnostics()};
  if (const auto* value = plane()) {
    const auto& origin = value->origin();
    const auto& normal = value->coefficients();
    const auto& axis = value->axisU();
    result.parts.append({DrawingPlane{{origin[0], origin[1], origin[2]},
        {normal[0], normal[1], normal[2]}, {axis[0], axis[1], axis[2]},
        value->width(), value->height()}, {}});
  } else if (const auto* value = cylinder()) {
    const auto& origin = value->origin();
    const auto& axis = value->axis();
    result.parts.append({DrawingCylinder{{origin[0], origin[1], origin[2]},
        {axis[0], axis[1], axis[2]}, value->radius(), value->length()}, {}});
  } else if (const auto* value = edge()) {
    const auto& ellipse = value->edge.ellipse();
    result.parts.append({DrawingCurve{ellipse.center, ellipse.majorAxis.cross(ellipse.minorAxis),
        ellipse.majorAxis, ellipse.majorRadius, ellipse.minorRadius}, {{0, 197, 197}, 2.0}});
  } else if (const auto* value = sphere()) {
    result.parts.append({DrawingSphere{value->center, value->compensatedRadius}, {}, showCompensatedSphere()});
    // Translucent, so the compensated sphere inside it stays visible.
    result.parts.append({DrawingSphere{value->center, value->ballCenterRadius},
                         {{200, 200, 200}, 0.0, false, 0.8}, showBallCenterSphere()});
    result.parts.append(calibrationStand(QStringLiteral("CALIBRATION_STAND_SPH25.brep"), value->center));
  } else if (const auto* gauge = workpiece()) {
    const auto& frame = gauge->workpieceInBase;
    if (gauge->external() && !gauge->imported.source) return std::nullopt;
    const QString& model = gauge->modelPath;
    result.parts.append({DrawingModel{model, frame, placementPreview ? QString{} : gauge->observationsSha256,
                                      gauge->workpieceId, {}, gauge->imported.source}, {{160, 165, 170}}});
    constexpr DrawingStyle axes[] = {{{255, 0, 0}, 2.0, true}, {{0, 180, 0}, 2.0, true}, {{0, 0, 255}, 2.0, true}};
    const V3d origin = frame.col(3).head<3>();
    for (int axis = 0; axis < 3; ++axis) {
      const V3d tip = origin + 15.0 * frame.col(axis).head<3>();
      result.parts.append({QList<V3d>{origin, tip}, axes[axis]});
    }
  } else if (const auto* motion = machiningPath()) {
    // Phase i runs from boundary i to boundary i + 1.
    for (qsizetype phase = 0; phase < ChamferPhaseCount; ++phase) {
      const auto from = static_cast<ChamferBoundary>(phase);
      auto positions = tcpPolyline(motion->points(), motion->boundary(from),
                                   motion->boundary(static_cast<ChamferBoundary>(phase + 1)));
      if (positions.size() < 2) continue; // A stationary HOME phase has no line.
      const auto& style = from == ChamferBoundary::MachiningStart ? WorkingStroke
          : from == ChamferBoundary::HomeStart || from == ChamferBoundary::StagingOut ? PtpStroke : TransferStroke;
      result.parts.append({std::move(positions), style});
    }
  } else if (const auto* value = touchPath()) {
    // The constant-speed Approach is the working move; the Retract retraces it as a LIN.
    for (const auto& segment : value->motion->timed().segments()) {
      auto positions = tcpPolyline(value->motion->points(), segment.first, segment.last);
      if (positions.size() < 2) continue;
      const auto& style = segment.interpolation == MotionInterpolation::JointLinear ? WorkingStroke
          : segment.interpolation == MotionInterpolation::Smoothstep ? PtpStroke : TransferStroke;
      result.parts.append({std::move(positions), style});
    }
  } else return std::nullopt; // Metadata-only objects have no drawing.
  return result;
}

RoboCrap3D::DrawingDiagnostics SceneObject::drawingDiagnostics() const
{
  RoboCrap3D::DrawingDiagnostics result;
  const auto* plane = this->plane();
  const auto* cylinder = this->cylinder();
  const auto* sceneEdge = this->edge();
  const EdgeGeometry* edge = sceneEdge ? &sceneEdge->edge : nullptr;
  for (const bool normals : {false, true}) {
    if (!(normals ? showNormals() : showPoints())) continue;
    const QVector<V3d>* samples = nullptr;
    QVector<V3d> edgeSamples;
    if (plane) samples = &plane->points();
    else if (cylinder) samples = &cylinder->points();
    else if (edge) {
      const auto& ellipse = edge->ellipse();
      if (normals) edgeSamples.append(ellipse.center);
      else {
        constexpr int count = 64;
        const double fullTurn = 2.0 * std::acos(-1.0);
        for (int i = 0; i < count; ++i) {
          const double angle = fullTurn * i / count;
          edgeSamples.append(ellipse.center
              + ellipse.majorRadius * std::cos(angle) * ellipse.majorAxis
              + ellipse.minorRadius * std::sin(angle) * ellipse.minorAxis);
        }
      }
      samples = &edgeSamples;
    } else if (const auto* sphere = this->sphere(); sphere && !normals) samples = &sphere->roughPoints;
    else continue; // Sphere readings have no normal lines.
    if (samples->isEmpty()) continue;
    const qsizetype limit = normals ? 128 : 256;
    const qsizetype count = samples->size();
    const qsizetype stride = 1 + (count - 1) / limit;
    const double radius = cylinder ? cylinder->radius() : edge ? edge->ellipse().minorRadius : 0.0;
    const double length = plane
        ? std::clamp(0.05 * std::min(plane->width(), plane->height()), 1.0, 20.0)
        : std::clamp(0.25 * radius, 1.0, 20.0);
    for (qsizetype i = 0; i < count; i += stride) {
      const V3d& position = (*samples)[i];
      if (!normals) { result.markers.append(position); continue; }
      V3d normal = V3d::Zero();
      if (plane) {
        const auto& coefficients = plane->coefficients();
        normal = {coefficients[0], coefficients[1], coefficients[2]};
      } else if (edge) normal = edge->ellipse().majorAxis.cross(edge->ellipse().minorAxis).normalized();
      else {
        const auto& origin = cylinder->origin();
        const auto& axis = cylinder->axis();
        double axial = 0.0;
        for (int j = 0; j < 3; ++j) axial += (position[j] - origin[j]) * axis[j];
        for (int j = 0; j < 3; ++j) normal[j] = position[j] - origin[j] - axial * axis[j];
        const double norm2 = normal.squaredNorm();
        if (!std::isfinite(norm2) || norm2 <= 1e-18) continue;
        normal /= std::sqrt(norm2);
      }
      V3d tangent = std::abs(normal.x()) < 0.9 ? V3d::UnitX().eval() : V3d::UnitY().eval();
      tangent -= (std::abs(normal.x()) < 0.9 ? normal.x() : normal.y()) * normal;
      const double norm2 = tangent.squaredNorm();
      if (norm2 <= 1e-18) continue;
      tangent /= std::sqrt(norm2);
      const V3d tip = position + length * normal;
      result.normalLines.append({position, tip});
      result.normalLines.append({tip, tip - 0.25 * length * normal + 0.12 * length * tangent});
      result.normalLines.append({tip, tip - 0.25 * length * normal - 0.12 * length * tangent});
    }
  }
  return result;
}
