#pragma once

#include "sceneobject.h"
#include "geometry/endgaugefit.h"
#include "viewport/refinecontacts.h"
#include <QHash>
#include <QList>
#include <QJsonArray>
#include <QQmlListProperty>
#include <QPointer>

namespace RoboCrap3D { class OccController; }

class SceneModel : public QObject
{
  Q_OBJECT
  Q_PROPERTY(QQmlListProperty<SceneObject> objects READ objects NOTIFY objectsChanged FINAL)

public:
  explicit SceneModel(QJsonObject state);
  inline static const QString StatePath = QStringLiteral(ROBOCRAP_SETTINGS_DIR "/application_state.json");
  QJsonObject section(const QString& name) const { return m_state.value(name).toObject(); }
  QString commitSections(const QJsonObject& changes);
  static QString planarError(const QJsonObject& definition, const QString& revision);
  static QString stateError(const QJsonObject& state);

  void setViewport(RoboCrap3D::OccController* viewport);
  RoboCrap3D::OccController* viewport() const;
  QString installTable();
  NativeXyzDatums nativeXyzDatums(const QString& path);
  quint64 requestStep(const QString& path);
  SceneObject* addUnavailableWorkpiece(SceneWorkpiece mount);
  QString stagePlacement(quint32 target, SceneObject::Shape shape, bool preview);
  QString restorePlacementDrawing(const QString& key, bool keepDraft = false);
  SceneObject* acceptStagedPlacement(const QString& key);
  const SceneObject* stagedPlacement(const QString& key) const { return m_staged.value(key); }
  const std::optional<Eigen::AlignedBox3d>& tableTop() const { return m_tableTop; }
  void showSelection(const QList<quint32>& ids, std::shared_ptr<const RoboCrap3D::DrawingEdge> edge = {});
  QQmlListProperty<SceneObject> objects();
  const QList<SceneObject*>& objectList() const { return m_objects; }
  void protectPath(const SceneObject* path) { m_ownedPath = path; }
  const SceneObject* ownedPath() const { return m_ownedPath; }
  bool ownsInput(quint32 id) const;
  Q_INVOKABLE SceneObject* findObject(quint32 objectId) const;
  void deleteObjects(const QList<quint32>& ids);
  void removeObjects(const QList<quint32>& ids);
  std::optional<std::array<const SceneObject*, 2>> intersectionPair(const QList<quint32>& ids) const;
  Q_INVOKABLE bool canIntersect(const QList<quint32>& selectedIds) const;
  Q_INVOKABLE QList<quint32> intersect(const QList<quint32>& selectedIds);
  Q_INVOKABLE bool calibrationObject(SceneObject* object) const;
  Q_INVOKABLE QJsonObject planarDefinition(quint32 target) const;
  QString refineScanError(const RefineScanSource& source, const ProbeTouchPlan& plan) const;
  QString workpieceRevisionError(quint32 target, const QString& expected) const;
  void removePlacementPaths(quint32 target);
  QList<quint32> refinePathIds(quint32 target = 0) const;
  std::pair<quint32, QString> publishRefineScan(const RefineScanSource& source, ProbeTouchMotion motion, bool fromSaved);
  SceneObject* addMachiningPath(SceneMachiningData data, const QString& name);
	SceneObject* addBoundedPlane(const QUrl& sourceUrl, const QString& name, BoundedPlane plane);
	SceneObject* addBoundedCylinder(const QUrl& sourceUrl, const QString& name, BoundedCylinder cylinder);
  // A calibration sphere or calibration path; the shape decides the kind.
  SceneObject* addCalibrationObject(SceneObject::Shape shape, const QString& name);
  Q_INVOKABLE bool renameObject(SceneObject* object, const QString& name);
  Q_INVOKABLE bool setObjectVisible(SceneObject* object, bool visible);
  Q_INVOKABLE bool setObjectDiagnosticOverlays(SceneObject* object, bool showPoints, bool showNormals);
  // Reinstalls the sphere drawing with the requested spheres; keeps the old state on failure.
  Q_INVOKABLE bool setSphereDisplay(SceneObject* object, bool ballCenter, bool compensated);

signals:
  void stepLoaded(quint64 request, const RoboCrap3D::StepImport& imported);
  void cadLoadFinished(const QString& path);
  void sceneError(const QString& error);
  void intersectionFailed(const QString& message);
  void objectsChanged();
  void objectAdded(SceneObject* object);
  void objectRemoved(quint32 objectId);
  void objectVisibilityChanged(SceneObject* object);
  void objectDiagnosticOverlaysChanged(SceneObject* object);

private:
  static qsizetype objectCount(QQmlListProperty<SceneObject>* list);
  static SceneObject* objectAt(QQmlListProperty<SceneObject>* list, qsizetype index);
  SceneObject* appendObject(SceneObject* object);
  SceneObject* publishObject(SceneObject* object);
  SceneObject* createObject(SceneObject::Description description);
  void onObjectVisibilityChanged();
  void onObjectDiagnosticOverlaysChanged();

  QJsonObject m_state;
  QPointer<RoboCrap3D::OccController> m_viewport;
  std::optional<Eigen::AlignedBox3d> m_tableTop;
  QHash<QString, SceneObject*> m_staged; // Scene-owned, outside the published object list.
  QList<SceneObject*> m_objects;
  const SceneObject* m_ownedPath = nullptr; // Scene-owned; removal is refused until release.
  QHash<quint32, SceneObject*> m_objectsById;
  quint32 m_nextId = 1; // Zero is never allocated, including after exhaustion.
  quint64 m_nextEdgeNumber = 1;
  quint64 m_nextMachiningPathNumber = 1;
};
