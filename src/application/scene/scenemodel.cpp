#include "scenemodel.h"
#include "probesettingsio.h"
#include "scenecalibration.h"
#include <QFileInfo>
#include "viewport/occcontroller.h"

#include <utility>
#include <limits>

#include <QJSEngine>

#include <array>
#include <algorithm>

namespace {

bool validStoredPlane(const QJsonObject& plane, int role)
{
  const auto counts = plane.value("countsUV").toArray();
  const auto spacing = plane.value("spacingMmUV").toArray();
  const auto automatic = plane.value("autoSpacingUV").toArray();
  const auto margins = plane.value("marginsMmLeftTopBottomRight").toArray();
  if (plane.value("role").toString() != QStringLiteral("%1Plane").arg(QStringLiteral("XYZ").at(role))
      || plane.value("faceIndex").toInt() < 1 || !plane.value("reversed").isBool()
      || counts.size() != 2 || spacing.size() != 2 || automatic.size() != 2 || margins.size() != 4
      || !plane.value("skippedUV").isArray()) return false;
  for (int i = 0; i < 2; ++i)
    if (counts.at(i).toInt() < 2 || spacing.at(i).toDouble() <= 0 || !automatic.at(i).isBool()) return false;
  for (const auto& margin : margins)
    if (margin.toDouble(-1) < 0) return false;
  QSet<QPoint> cells;
  for (const auto& value : plane.value("skippedUV").toArray()) {
    const auto pair = value.toArray();
    const QPoint cell(pair.at(0).toInt(), pair.at(1).toInt());
    if (pair.size() != 2 || cells.contains(cell) || cell.x() < 1 || cell.x() > counts[0].toInt()
        || cell.y() < 1 || cell.y() > counts[1].toInt()) return false;
    cells.insert(cell);
  }
  return qint64(counts[0].toInt()) * counts[1].toInt() - cells.size() >= 3;
}

QString intersectionMessage(IntersectionStatus status)
{
  switch (status) {
    case IntersectionStatus::ParallelCylinderAxis:
      return SceneModel::tr("A plane parallel to the cylinder axis is not supported.");
    case IntersectionStatus::InvalidGeometry:
    case IntersectionStatus::Success:
      return SceneModel::tr("Cannot calculate a valid intersection for these surfaces.");
  }
  return SceneModel::tr("Cannot calculate a valid intersection for these surfaces.");
}

} // namespace

SceneModel::SceneModel(QJsonObject state) : m_state(std::move(state))
{}

QString SceneModel::stateError(const QJsonObject& state)
{
  if (state.value("version") != 1) return tr("Expected installation state version 1.");
  if (state.size() != 7) return tr("Expected version, table, spindle, measuring, sphere, endGauge and workpiece.");
  const auto table = state.value("table").toObject();
  const auto center = ProbeSettingsIo::vectorValue(table.value("centerB"));
  if (!center) return tr("Invalid table centre.");
  for (int axis = 0; axis < 2; ++axis) {
    const auto span = ProbeSettingsIo::positiveNumber(table, axis ? "widthY" : "lengthX");
    if (!span) return tr("Invalid table span.");
    const double low = (*center)[axis] - *span / 2, high = (*center)[axis] + *span / 2;
    if (!std::isfinite(low) || !std::isfinite(high) || low >= high) return tr("Invalid table bounds.");
  }
  if (const auto error = SceneCalibration::stateError(state); !error.isEmpty()) return error;
  for (const QString section : {QStringLiteral("endGauge"), QStringLiteral("workpiece")}) {
    const bool external = section == "workpiece";
    const auto value = state.value(section);
    if (external && value.isNull()) continue;
    const auto owner = value.toObject();
    if (const auto error = SceneEndGaugePlacement::stateError(owner, external); !error.isEmpty()) return section + ": " + error;
    if (!external && !owner.contains("placement") && !owner.contains("planar")) continue;
    if (owner.value("planar").isNull()) continue;
    const auto definition = owner.value("planar").toObject();
    if (const auto error = planarError(definition, owner.value("cad").toObject().value("modelSha256").toString()); !error.isEmpty())
      return section + ": " + error;
  }
  return {};
}

QString SceneModel::planarError(const QJsonObject& definition, const QString& revision)
{
  const auto planes = definition.value("planes").toArray();
  const auto group = definition.value("group").toInt();
  if (definition.value("method") != "planar" || (group != 1 && group != 2)
      || planes.size() != 3 || !ProbeSettingsIo::positiveNumber(definition, "searchFeedMmS")
      || definition.value("modelSha256") != revision)
    return tr("Invalid Planar definition.");
  QSet<int> assigned;
  for (int role = 0; role < 3; ++role) {
    const auto plane = planes[role].toObject();
    const int face = plane.value("faceIndex").toInt();
    if (assigned.contains(face) || !validStoredPlane(plane, role)) return tr("Invalid Planar face %1.").arg(role + 1);
    assigned.insert(face);
  }
  return {};
}

QString SceneModel::commitSections(const QJsonObject& changes)
{
  auto candidate = m_state;
  for (auto it = changes.begin(); it != changes.end(); ++it) candidate.insert(it.key(), it.value());
  if (candidate == m_state) return {};
  const auto error = ProbeSettingsIo::writeSettingsDocument(StatePath, candidate);
  if (error.isEmpty()) m_state = std::move(candidate);
  return error;
}

RoboCrap3D::OccController* SceneModel::viewport() const
{
  return m_viewport;
}

void SceneModel::setViewport(RoboCrap3D::OccController* viewport)
{
  Q_ASSERT(m_objects.isEmpty()); // main attaches the document before imports.
  m_viewport = viewport;
  connect(viewport, &RoboCrap3D::OccController::stepLoaded, this, &SceneModel::stepLoaded);
  connect(viewport, &RoboCrap3D::OccController::modelLoadFinished, this, &SceneModel::cadLoadFinished);
}

QString SceneModel::installTable()
{
  if (m_tableTop) return {};
  const auto root = section("table");
  const auto center = ProbeSettingsIo::vectorValue(root.value("centerB"));
  const auto length = ProbeSettingsIo::positiveNumber(root, QStringLiteral("lengthX"));
  const auto width = ProbeSettingsIo::positiveNumber(root, QStringLiteral("widthY"));
  const V3d halfSize(*length / 2, *width / 2, 0);
  const Eigen::AlignedBox3d bounds(*center - halfSize, *center + halfSize);
  if (!m_viewport) return tr("Cannot install the table before viewport attachment.");
  if (!m_nextId) return tr("Scene object IDs are exhausted.");
  const RoboCrap3D::DrawingPlane plane{*center, V3d::UnitZ(), V3d::UnitX(), *length, *width};
  const RoboCrap3D::DrawingPart table{plane, {{190, 190, 190}, 0.0, true}};
  const auto result = m_viewport->insertObject({m_nextId++, {table}});
  if (!result.accepted) return tr("Cannot install the table from %1: %2").arg(StatePath, result.error);
  m_tableTop = bounds;
  return {};
}

void SceneModel::showSelection(const QList<quint32>& ids, std::shared_ptr<const RoboCrap3D::DrawingEdge> edge)
{
  if (!m_viewport) return;
  if (edge) m_viewport->setSelectedEdge(std::move(edge));
  else m_viewport->setSelectedObjects(ids);
}

QQmlListProperty<SceneObject> SceneModel::objects()
{
  // No append/clear/replace callbacks: QML cannot take over collection ownership.
  return {this, this, &SceneModel::objectCount, &SceneModel::objectAt};
}

qsizetype SceneModel::objectCount(QQmlListProperty<SceneObject>* list)
{
  return static_cast<SceneModel*>(list->data)->objectList().size();
}

SceneObject* SceneModel::objectAt(QQmlListProperty<SceneObject>* list, qsizetype index)
{
  return static_cast<SceneModel*>(list->data)->objectList().value(index);
}

SceneObject* SceneModel::findObject(quint32 objectId) const
{
  return m_objectsById.value(objectId, nullptr);
}

std::optional<std::array<const SceneObject*, 2>> SceneModel::intersectionPair(
    const QList<quint32>& ids) const
{
  if (ids.size() != 2 || ids[0] == ids[1]) return std::nullopt;
  const SceneObject* first = findObject(std::min(ids[0], ids[1]));
  const SceneObject* second = findObject(std::max(ids[0], ids[1]));
  if (!first || !second) return std::nullopt;
  // Keep the plane first regardless of selection order.
  if (!first->plane()) std::swap(first, second);
  if (!first->plane() || !second->cylinder()) return std::nullopt;
  return std::array<const SceneObject*, 2>{first, second};
}

bool SceneModel::ownsInput(quint32 id) const
{
  if (!m_ownedPath || !id) return false;
  if (id == m_ownedPath->objectId()) return true;
  if (const auto* probe = m_ownedPath->touchPath()) {
    const auto* object = findObject(id);
    return id == probe->source.target ||
        (object && ((object->sphere() && probe->motion->plan().sphere) ||
                    (object->kind() == SceneObject::EndGauge && m_ownedPath->kind() == SceneObject::CalibrationPath)));
  }
  const auto* chamfer = qobject_cast<const SceneMachiningPath*>(m_ownedPath->geometry());
  return chamfer && chamfer->data().cadEdge && id == chamfer->data().cadEdge->target;
}

void SceneModel::deleteObjects(const QList<quint32>& ids)
{
  QJsonObject changes;
  for (const auto id : ids) {
    if (ownsInput(id)) { emit sceneError(tr("The current robot attempt owns the selected input.")); return; }
    const auto* object = findObject(id);
    if (!object) continue;
    if (object->kind() == SceneObject::Workpiece) changes.insert("workpiece", QJsonValue::Null);
    else if (object->isRefineScan() && !object->touchPath()->source.sphereScan()) {
      const auto* target = findObject(object->touchPath()->source.target);
      if (!target || !target->workpiece()) continue;
      const auto name = target->workpiece()->sectionName();
      if (changes.contains(name)) continue;
      auto owner = section(name);
      owner.insert("planar", QJsonValue::Null);
      changes.insert(name, owner);
    }
  }
  if (const auto error = commitSections(changes); !error.isEmpty()) { emit sceneError(error); return; }
  removeObjects(ids);
}

void SceneModel::removeObjects(const QList<quint32>& ids)
{
  for (const auto id : ids) {
    if (ownsInput(id)) {
      emit sceneError(tr("The current robot attempt owns the selected input."));
      return;
    }
  }
  bool changed = false;
  for (quint32 id : ids) {
    SceneObject* object = findObject(id);
    if (!object) continue;
    if (object->workpiece()) removePlacementPaths(id);
    m_objectsById.remove(id);
    m_objects.removeOne(object);
    disconnect(object, nullptr, this, nullptr);
    if (m_viewport) m_viewport->removeObject(id);
    emit objectRemoved(id);
    object->deleteLater();
    changed = true;
  }
  if (changed) emit objectsChanged();
}

bool SceneModel::canIntersect(const QList<quint32>& selectedIds) const
{
  return intersectionPair(selectedIds).has_value();
}

QList<quint32> SceneModel::intersect(const QList<quint32>& selectedIds)
{
  const auto pair = intersectionPair(selectedIds);
  if (!pair) {
    emit intersectionFailed(tr("Select one fitted plane and one fitted cylinder."));
    return {};
  }
  const SceneObject* first = (*pair)[0];
  const SceneObject* second = (*pair)[1];
  auto result = intersectSurfaces(*first->plane(), *second->cylinder());
  if (result.status != IntersectionStatus::Success || !result.edge) {
    emit intersectionFailed(intersectionMessage(result.status));
    return {};
  }
  const auto classification = first->classification() == second->classification()
      ? first->classification() : SceneObject::Unclassified;
  auto* object = createObject({tr("Edge %1").arg(m_nextEdgeNumber), SceneObject::Edge, classification, {}});
  if (!object) {
    emit intersectionFailed(tr("Cannot create an edge: scene object IDs are exhausted."));
    return {};
  }
  const std::array<quint32, 2> sources{std::min(first->objectId(), second->objectId()),
                                       std::max(first->objectId(), second->objectId())};
  object->setShape(SceneEdge{std::move(*result.edge), sources});
  ++m_nextEdgeNumber;
  if (!appendObject(object)) {
    emit intersectionFailed(tr("Cannot insert the intersection drawing."));
    return {};
  }
  return {object->objectId()};
}

SceneObject* SceneModel::createObject(SceneObject::Description description)
{
  if (m_nextId == 0) return nullptr;
  description.name = description.name.trimmed();
  return new SceneObject(m_nextId++, description, this);
}

QList<quint32> SceneModel::refinePathIds(quint32 target) const
{
  QList<quint32> ids;
  for (const auto* object : m_objects)
    if (object->isRefineScan() && (!target || object->touchPath()->source.target == target)) ids.append(object->objectId());
  return ids;
}

void SceneModel::removePlacementPaths(quint32 target)
{
  auto ids = refinePathIds(target);
  for (const auto* row : m_objects) {
    const auto* path = qobject_cast<const SceneMachiningPath*>(row->geometry());
    if (path && path->data().cadEdge && path->data().cadEdge->target == target) ids.append(row->objectId());
  }
  removeObjects(ids);
}

QJsonObject SceneModel::planarDefinition(quint32 target) const
{
  const auto* object = findObject(target);
  if (!object || !object->workpiece()) return {};
  return section(object->workpiece()->sectionName()).value("planar").toObject();
}

QString SceneModel::refineScanError(const RefineScanSource& source, const ProbeTouchPlan& plan) const
{
  const auto* target = findObject(source.target);
  const auto* mount = target ? target->workpiece() : nullptr;
  if (!mount || !plan.gauge || !(*mount == *plan.gauge) || !m_viewport)
    return tr("The submitted physical placement changed. Generate again.");
  return workpieceRevisionError(source.target, source.definition.value("modelSha256").toString());
}

QString SceneModel::workpieceRevisionError(quint32 target, const QString& expected) const
{
  if (!m_viewport) return tr("Workpiece CAD is unavailable.");
  return m_viewport->workpieceRevisionError(target, expected, tr("The workpiece model has changed. Reassign the three faces."));
}

std::pair<quint32, QString> SceneModel::publishRefineScan(const RefineScanSource& source, ProbeTouchMotion motion, bool fromSaved)
{
  const auto* target = findObject(source.target);
  if (!target || ownsInput(source.target)) return {0, tr("The scan target is unavailable or owned by a robot attempt.")};
  if (fromSaved && planarDefinition(source.target) != source.definition)
    return {0, tr("The accepted Planar definition was deleted or replaced.")};
  const auto oldIds = refinePathIds(source.target);
  if (oldIds.value(0) != source.predecessor) return {0, tr("The submitted Scan Path was deleted or replaced.")};
  const auto* old = findObject(source.predecessor);
  const auto name = old ? old->name() : tr("Scan Path · %1").arg(target->name());
  auto* path = createObject({name, SceneObject::ScanPath, SceneObject::Unclassified, {}});
  if (!path) return {0, tr("Scene object IDs are exhausted.")};
  path->setShape(SceneTouchPath{std::make_shared<const ProbeTouchMotion>(std::move(motion)), source});
  if (old) path->setVisible(old->visible());
  const auto drawing = path->drawing();
  if (!drawing || !m_viewport) { delete path; return {0, tr("The Scan Path drawing is unavailable.")}; }
  const auto installed = m_viewport->insertObject(*drawing);
  if (!installed.accepted) { delete path; return {0, installed.error}; }
  if (!source.sphereScan() && !fromSaved) {
    const auto sectionName = target->workpiece()->sectionName();
    auto owner = section(sectionName);
    owner.insert("planar", source.definition);
    if (const auto error = commitSections({{sectionName, owner}}); !error.isEmpty()) {
      m_viewport->removeObject(path->objectId());
      delete path;
      return {0, error};
    }
  }
  publishObject(path);
  removeObjects(oldIds);
  return {path->objectId(), {}};
}

bool SceneModel::calibrationObject(SceneObject* object) const
{
  if (!object) return false;
  if (object->kind() == SceneObject::ScanPath) {
    const auto* target = findObject(object->touchPath()->source.target);
    return target && (target->kind() == SceneObject::EndGauge || target->kind() == SceneObject::Sphere);
  }
  return object->kind() == SceneObject::Sphere || object->kind() == SceneObject::EndGauge
      || object->kind() == SceneObject::CalibrationPath;
}

SceneObject* SceneModel::addMachiningPath(SceneMachiningData data, const QString& name)
{
  if (!data.motion) return nullptr;
  const bool automaticName = name.trimmed().isEmpty();
  auto* object = createObject({automaticName ? tr("Machining Path %1").arg(m_nextMachiningPathNumber) : name,
                              SceneObject::MachiningPath, SceneObject::Unclassified, {}});
  if (!object) return nullptr;
  object->setMachiningPath(std::move(data));
  if (automaticName) ++m_nextMachiningPathNumber;
  return appendObject(object);
}

SceneObject* SceneModel::appendObject(SceneObject* object)
{
  if (m_viewport) {
    const auto drawing = object->drawing();
    if (drawing && !m_viewport->insertObject(*drawing).accepted) {
      delete object;
      return nullptr;
    }
  }
  return publishObject(object);
}

SceneObject* SceneModel::publishObject(SceneObject* object)
{
  QJSEngine::setObjectOwnership(object, QJSEngine::CppOwnership);
  if (object->geometry()) QJSEngine::setObjectOwnership(object->geometry(), QJSEngine::CppOwnership);
  m_objects.append(object);
  m_objectsById.insert(object->objectId(), object);
  connect(object, &SceneObject::visibleChanged, this, &SceneModel::onObjectVisibilityChanged);
  connect(object, &SceneObject::diagnosticOverlaysChanged, this, &SceneModel::onObjectDiagnosticOverlaysChanged);
  emit objectAdded(object);
  emit objectsChanged();
  return object;
}

SceneObject* SceneModel::addBoundedPlane(const QUrl& sourceUrl, const QString& name,
                                        BoundedPlane plane)
{
  auto* object = createObject({name.trimmed().isEmpty() ? tr("Plane") : name,
                               SceneObject::Plane, SceneObject::Rough, sourceUrl});
  if (!object) return nullptr;
  object->setShape(std::move(plane));
  return appendObject(object);
}

SceneObject* SceneModel::addBoundedCylinder(const QUrl& sourceUrl, const QString& name,
                                           BoundedCylinder cylinder)
{
  auto* object = createObject({name.trimmed().isEmpty() ? tr("Cylinder") : name,
                               SceneObject::Cylinder, SceneObject::Rough, sourceUrl});
  if (!object) return nullptr;
  object->setShape(std::move(cylinder));
  return appendObject(object);
}

SceneObject* SceneModel::addCalibrationObject(SceneObject::Shape shape, const QString& name)
{
  SceneObject::Kind kind;
  if (std::holds_alternative<SceneSphere>(shape)) kind = SceneObject::Sphere;
  else if (const auto* path = std::get_if<SceneTouchPath>(&shape)) {
    if (!path->motion) return nullptr;
    kind = path->source.target || path->motion->plan().passes.front().purpose == ProbeTouchPurpose::Gauge
        ? SceneObject::ScanPath : SceneObject::CalibrationPath;
  } else if (const auto* mount = std::get_if<SceneWorkpiece>(&shape)) {
    kind = mount->external() ? SceneObject::Workpiece : SceneObject::EndGauge;
  } else return nullptr;
  auto* object = createObject({name, kind, SceneObject::Unclassified, {}});
  if (!object) return nullptr;
  object->setShape(std::move(shape));
  return appendObject(object);
}

void SceneModel::onObjectVisibilityChanged()
{
  auto* object = qobject_cast<SceneObject*>(sender());
  if (m_viewport && object) m_viewport->setObjectVisible(object->objectId(), object->visible());
  emit objectVisibilityChanged(object);
}

void SceneModel::onObjectDiagnosticOverlaysChanged()
{
  auto* object = qobject_cast<SceneObject*>(sender());
  if (m_viewport && object)
    m_viewport->setObjectDiagnostics(object->objectId(), object->drawingDiagnostics());
  emit objectDiagnosticOverlaysChanged(object);
}

bool SceneModel::setObjectDiagnosticOverlays(SceneObject* object, bool showPoints, bool showNormals)
{
  if (!object || m_objectsById.value(object->objectId()) != object) return false;
  object->setDiagnosticOverlays(showPoints, showNormals);
  return true;
}

NativeXyzDatums SceneModel::nativeXyzDatums(const QString& path)
{
  return m_viewport->nativeXyzDatums(path);
}

quint64 SceneModel::requestStep(const QString& path)
{
  return m_viewport->requestStep(path);
}

SceneObject* SceneModel::addUnavailableWorkpiece(SceneWorkpiece mount)
{
  auto* object = createObject({QFileInfo(mount.modelPath).completeBaseName(), SceneObject::Workpiece, SceneObject::Rough, {}});
  if (!object) return nullptr;
  object->setShape(std::move(mount));
  return publishObject(object);
}

QString SceneModel::stagePlacement(quint32 target, SceneObject::Shape shape, bool preview)
{
  if (ownsInput(target)) return tr("The current robot attempt owns this placement.");
  const bool sphere = std::holds_alternative<SceneSphere>(shape);
  const auto* mount = std::get_if<SceneWorkpiece>(&shape);
  if (!sphere && !mount) return tr("Invalid placement geometry.");
  const auto kind = sphere ? SceneObject::Sphere : mount->external() ? SceneObject::Workpiece : SceneObject::EndGauge;
  if (kind == SceneObject::Workpiece && !mount->imported.source) return tr("The STEP solid is unavailable.");
  const auto& key = sphere ? SceneSphere::PlacementKey : mount->workpieceId;
  const auto* current = findObject(target);
  if (!m_viewport || (target && (!current || current->kind() != kind))) return tr("Placement target is unavailable.");
  auto& staged = m_staged[key];
  if (!staged) {
    const QString name = sphere ? tr("Calibration sphere") : QFileInfo(mount->modelPath).completeBaseName();
    const SceneObject::Description description{name, kind, SceneObject::Unclassified, {}};
    staged = current ? new SceneObject(target, description, this) : createObject(description);
    if (!staged) return tr("Scene object IDs are exhausted.");
  }
  staged->setShape(std::move(shape));
  staged->setVisible(preview || !current || current->visible());
  if (sphere) {
    staged->setSphereDisplay(preview || !current || current->showBallCenterSphere(),
                             preview || !current || current->showCompensatedSphere());
    if (current) staged->setDiagnosticOverlays(current->showPoints(), current->showNormals());
  }
  const auto result = m_viewport->insertObject(*staged->drawing(preview));
  return result.accepted ? QString{} : tr("Cannot display placement. %1").arg(result.error);
}

QString SceneModel::restorePlacementDrawing(const QString& key, bool keepDraft)
{
  const auto* staged = m_staged.value(key);
  if (!staged) return {};
  const auto id = staged->objectId();
  auto* current = findObject(id);
  const auto drawing = current ? current->drawing() : std::nullopt;
  if (drawing) {
    const auto result = m_viewport->insertObject(*drawing);
    if (!result.accepted) {
      const auto error = tr("Cannot restore the accepted placement. %1").arg(result.error);
      if (current->kind() == SceneObject::Workpiece) {
        m_viewport->removeObject(id);
        current->setWorkpieceError(error);
      }
      return error;
    }
  } else {
    m_viewport->removeObject(id);
  }
  if (!keepDraft) delete m_staged.take(key);
  return {};
}

SceneObject* SceneModel::acceptStagedPlacement(const QString& key)
{
  auto* staged = m_staged.take(key);
  Q_ASSERT(staged);
  if (auto* current = findObject(staged->objectId())) {
    current->setShape(staged->takeShape());
    delete staged;
    emit current->propertiesChanged();
    return current;
  }
  return publishObject(staged);
}

bool SceneModel::setSphereDisplay(SceneObject* object, bool ballCenter, bool compensated)
{
  if (!object || m_objectsById.value(object->objectId()) != object || !object->sphere()) return false;
  const bool ballCenterBefore = object->showBallCenterSphere();
  const bool compensatedBefore = object->showCompensatedSphere();
  object->setSphereDisplay(ballCenter, compensated);
  if (!m_viewport) return true;
  // Inserting an installed id replaces its drawing only after the new one is accepted.
  const auto drawing = object->drawing();
  if (drawing && m_viewport->insertObject(*drawing).accepted) return true;
  object->setSphereDisplay(ballCenterBefore, compensatedBefore);
  return false;
}

bool SceneModel::renameObject(SceneObject* object, const QString& name)
{
  const QString trimmedName = name.trimmed();
  if (!object || m_objectsById.value(object->objectId()) != object || trimmedName.isEmpty()) return false;
  if (ownsInput(object->objectId())) return false;
  object->setName(trimmedName);
  return true;
}

bool SceneModel::setObjectVisible(SceneObject* object, bool visible)
{
  if (!object || m_objectsById.value(object->objectId()) != object) return false;
  object->setVisible(visible);
  return true;
}
