#pragma once

#include <QObject>
#include <QJsonObject>
#include <QString>
#include <QUrl>
#include <QVariantList>
#include <variant>
#include "scenegeometry.h"

namespace RoboCrap3D {
struct DrawingEdge;
struct DrawingObject;
struct DrawingDiagnostics;
}

class SceneModel;

class SceneObject final : public QObject
{
  Q_OBJECT
  Q_PROPERTY(quint32 objectId READ objectId CONSTANT FINAL)
  Q_PROPERTY(QString name READ name NOTIFY nameChanged FINAL)
  Q_PROPERTY(Kind kind READ kind CONSTANT FINAL)
  Q_PROPERTY(Classification classification READ classification NOTIFY propertiesChanged FINAL)
  Q_PROPERTY(bool visible READ visible NOTIFY visibleChanged FINAL)
  Q_PROPERTY(bool showPoints READ showPoints NOTIFY diagnosticOverlaysChanged FINAL)
  Q_PROPERTY(bool showNormals READ showNormals NOTIFY diagnosticOverlaysChanged FINAL)
  Q_PROPERTY(bool showBallCenterSphere READ showBallCenterSphere NOTIFY sphereDisplayChanged FINAL)
  Q_PROPERTY(bool showCompensatedSphere READ showCompensatedSphere NOTIFY sphereDisplayChanged FINAL)
  Q_PROPERTY(QUrl sourceUrl READ sourceUrl CONSTANT FINAL)
  Q_PROPERTY(quint32 scanTarget READ scanTarget CONSTANT FINAL)
  Q_PROPERTY(double scanSearchFeed READ scanSearchFeed CONSTANT FINAL)
  // The saved machining path's QObject; null for every other kind.
  Q_PROPERTY(QObject* machiningPathData READ machiningPathData CONSTANT FINAL)
  // Formatted Properties rows, including the workpiece's read-only CAD field.
  Q_PROPERTY(QVariantList properties READ properties NOTIFY propertiesChanged FINAL)

public:
  enum Kind { Plane, Cylinder, Cone, Edge, ScanPath, MachiningPath, Sphere, CalibrationPath, EndGauge, Workpiece };
  Q_ENUM(Kind)
  enum Classification { Unclassified, Rough, Precise };
  Q_ENUM(Classification)
  using Shape = std::variant<std::monostate, BoundedPlane, BoundedCylinder, SceneEdge, SceneSphere, SceneTouchPath, SceneCadOwner>;

  std::optional<RoboCrap3D::DrawingObject> drawing(bool placementPreview = false) const;
  RoboCrap3D::DrawingDiagnostics drawingDiagnostics() const;
  quint32 objectId() const { return m_objectId; }
  struct Description {
    QString name;
    Kind kind = Plane;
    Classification classification = Unclassified;
    QUrl sourceUrl;
  };

  const BoundedPlane* plane() const { return std::get_if<BoundedPlane>(&m_shape); }
  const BoundedCylinder* cylinder() const { return std::get_if<BoundedCylinder>(&m_shape); }
  const SceneEdge* edge() const { return std::get_if<SceneEdge>(&m_shape); }
  const SceneSphere* sphere() const { return std::get_if<SceneSphere>(&m_shape); }
  const SceneCadOwner* cadOwner() const { return std::get_if<SceneCadOwner>(&m_shape); }
  const SceneTouchPath* touchPath() const { return std::get_if<SceneTouchPath>(&m_shape); }
  void setWorkpieceError(const QString& error, const QString& stepFailure);
  quint32 planarTarget() const { return isScanPath() && !touchPath()->source.sphereScan() ? touchPath()->source.target : 0; }
  bool isScanPath() const { return touchPath() && touchPath()->source.target != 0; }
  quint32 scanTarget() const { return isScanPath() ? touchPath()->source.target : 0; }
  double scanSearchFeed() const { return isScanPath() ? touchPath()->motion->plan().searchFeed() : 0.0; }
  const ChamferMotion* machiningPath() const { return m_machiningPath ? &m_machiningPath->motion() : nullptr; }
  std::shared_ptr<const TimedMotion> playbackMotion() const;
  QVariantList properties() const;
  QVariantList edgeProperties(const RoboCrap3D::DrawingEdge& edge) const;
  QString name() const { return m_name; }
  Kind kind() const { return m_kind; }
  Classification classification() const {
    if (const auto* ball = sphere()) return ball->scanFolder.isEmpty() ? Rough : Precise;
    if (const auto* part = cadOwner()) return part->precise() ? Precise : Rough;
    return m_classification;
  }
  bool visible() const { return m_visible; }
  bool showPoints() const { return m_showPoints; }
  bool showNormals() const { return m_showNormals; }
  int fixturePointCount() const;
  bool showBallCenterSphere() const { return m_showBallCenterSphere; }
  bool showCompensatedSphere() const { return m_showCompensatedSphere; }
  QUrl sourceUrl() const { return m_sourceUrl; }
  QObject* machiningPathData() const { return m_machiningPath; }

signals:
  void propertiesChanged();
  void nameChanged();
  void visibleChanged();
  void diagnosticOverlaysChanged();
  void sphereDisplayChanged();

private:
  friend class SceneModel;
  SceneObject(quint32 objectId, const Description& description, QObject* parent);
  const QList<V3d>* fixturePoints() const;
  Shape takeShape() { return std::move(m_shape); }
  void setShape(Shape shape) { m_shape = std::move(shape); }
  void setMachiningPath(SceneMachiningData data);
  void setName(const QString& name);
  void setVisible(bool visible);
  void setDiagnosticOverlays(bool showPoints, bool showNormals);
  void setSphereDisplay(bool ballCenter, bool compensated);

  const quint32 m_objectId;
  QString m_name;
  const Kind m_kind;
  const Classification m_classification;
  bool m_visible = true;
  bool m_showPoints = false;
  bool m_showNormals = false;
  bool m_showBallCenterSphere = true;
  bool m_showCompensatedSphere = true;
  const QUrl m_sourceUrl;
  Shape m_shape;
  SceneMachiningPath* m_machiningPath = nullptr;
};
