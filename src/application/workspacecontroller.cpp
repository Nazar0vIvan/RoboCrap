#include "workspacecontroller.h"

#include "backendqmltypes.h"
#include "scene/scenemodel.h"
#include "scene/scenemachining.h"
#include "viewport/occcontroller.h"

#include <utility>

WorkspaceController::WorkspaceController(SceneModel* scene, SceneMachining* machining,
                                         SceneEndEffectors* effectors)
  : m_scene(scene), m_machining(machining), m_effectors(effectors)
{
  Q_ASSERT(scene && machining && effectors && !s_instance);
  Q_ASSERT(scene->thread() == thread() && machining->thread() == thread() && effectors->thread() == thread());
  s_instance = this;
  connect(scene, &SceneModel::objectsChanged, this, &WorkspaceController::pruneSelection);
}

WorkspaceController* WorkspaceController::create(QQmlEngine*, QJSEngine* engine)
{
  return static_cast<WorkspaceController*>(claimQmlSingleton(s_instance.data(), engine));
}

void WorkspaceController::setMode(Mode mode)
{
  if (m_scene->ownedPath() || (mode != Measuring && mode != Machining) || mode == m_mode) return;
  ++m_selectionAction;
  m_mode = mode;
  synchronizeMode();
}

void WorkspaceController::synchronizeMode()
{
  // The mode shows the other end-effector model.
  setToolSelected(false);
  if (m_mode != Machining) m_machining->stopDryRun();
  // QML cancels the old editor before tool/input settings change.
  emit modeChanged();
  synchronizeCalibration();
  m_effectors->setActiveTool(m_mode == Machining ? SceneEndEffectors::Spindle : SceneEndEffectors::Measuring);
  m_machining->setInput(selectedMachiningInputId(), m_mode == Machining ? m_edge : nullptr);
}

void WorkspaceController::setSubmode(Submode submode)
{
  if (m_scene->ownedPath() || (submode != Geometry && submode != Calibration) || submode == m_submode) return;
  ++m_selectionAction;
  m_submode = submode;
  emit submodeChanged();
  synchronizeCalibration();
}

void WorkspaceController::synchronizeCalibration()
{
  const auto next = m_mode == Measuring ? std::optional{m_submode} : std::nullopt;
  if (next == m_activeMeasurement) return;
  const auto previous = std::exchange(m_activeMeasurement, next);
  emit measuringWorkspaceChanged();
  const auto* object = selectedObject();
  if (previous != Geometry || m_mode != Machining || !object || !object->edge()) clearSelection();
  setToolSelected(false);
}

SceneObject* WorkspaceController::selectedObject() const
{
  return m_selectedIds.size() == 1 ? m_scene->findObject(m_selectedIds.front()) : nullptr;
}

bool WorkspaceController::intersectionAvailable() const
{
  return m_scene->canIntersect(m_selectedIds);
}

QVariantList WorkspaceController::edgeProperties() const
{
  const auto* object = m_edge ? m_scene->findObject(m_edge->target) : nullptr;
  return object ? object->edgeProperties(*m_edge) : QVariantList{};
}

bool WorkspaceController::acceptsObject(SceneObject* object) const
{
  if (!object || m_scene->belongsToCalibrationWorkspace(object) != calibrationActive()) return false;
  if (m_mode == Measuring) return object->kind() != SceneObject::MachiningPath;
  if (object->kind() == SceneObject::Edge) return object->edge() != nullptr;
  return object->kind() != SceneObject::ScanPath && object->classification() != SceneObject::Rough;
}

void WorkspaceController::selectObject(quint32 id, bool additive)
{
  auto* object = m_scene->findObject(id);
  if (id && !acceptsObject(object)) return;
  ++m_selectionAction;
  setToolSelected(false);
  auto ids = additive ? m_selectedIds : QList<quint32>{};
  if (!id) ids.clear();
  else if (!ids.removeOne(id)) ids.append(id);
  setSelection(std::move(ids));
}

void WorkspaceController::pickObject(quint32 id, bool additive, bool edge)
{
  if (edge && !additive && acceptsObject(m_scene->findObject(id)) && m_scene->viewport()) {
    ++m_selectionAction;
    auto pick = m_scene->viewport()->pickedEdge(id);
    if (const auto* error = std::get_if<QString>(&pick)) {
      m_edgeError = *error;
      emit edgeErrorChanged();
      return;
    }
    setToolSelected(false);
    auto selected = std::get<RoboCrap3D::DrawingEdge>(std::move(pick));
    setSelection({}, std::make_shared<const RoboCrap3D::DrawingEdge>(std::move(selected)));
    return;
  }
  selectObject(id, additive);
  if (edge || additive || !id) return;
  if (auto* object = selectedObject(); object && object->objectId() == id) emit objectPicked(object);
}

void WorkspaceController::selectTool()
{
  // Objects first, so QML closes their panels before the end-effector panel opens.
  ++m_selectionAction;
  setSelection({});
  setToolSelected(true);
}

void WorkspaceController::setToolSelected(bool selected)
{
  if (m_toolSelected == selected) return;
  m_toolSelected = selected;
  emit toolSelectedChanged(selected);
}

void WorkspaceController::setSelection(QList<quint32> ids, std::shared_ptr<const RoboCrap3D::DrawingEdge> edge)
{
  if (!m_edgeError.isEmpty()) {
    m_edgeError.clear();
    emit edgeErrorChanged();
  }
  if (edge == m_edge && ids == m_selectedIds) return;
  if (auto* object = m_edge ? m_scene->findObject(m_edge->target) : nullptr) {
    disconnect(object, &SceneObject::propertiesChanged, this, &WorkspaceController::clearSelection);
    disconnect(object, &SceneObject::nameChanged, this, &WorkspaceController::selectionDetailsChanged);
  }
  m_selectedIds = std::move(ids);
  m_edge = std::move(edge);
  if (m_edge) {
    auto* object = m_scene->findObject(m_edge->target);
    connect(object, &SceneObject::propertiesChanged, this, &WorkspaceController::clearSelection);
    connect(object, &SceneObject::nameChanged, this, &WorkspaceController::selectionDetailsChanged);
  }
  emit selectionDetailsChanged();
  m_machining->setInput(selectedMachiningInputId(), m_mode == Machining ? m_edge : nullptr);
  m_scene->showSelection(m_selectedIds, m_edge);
  emit selectionChanged(m_selectedIds);
}

void WorkspaceController::clearSelection()
{
  setSelection({});
}

bool WorkspaceController::selectGenerated(quint32 id, quint64 submittedAction)
{
  if (submittedAction != m_selectionAction || !acceptsObject(m_scene->findObject(id))) return false;
  setToolSelected(false);
  setSelection({id});
  return true;
}

void WorkspaceController::pruneSelection()
{
  if (m_edge && !acceptsObject(m_scene->findObject(m_edge->target))) return clearSelection();
  auto ids = m_selectedIds;
  for (quint32 id : std::as_const(m_selectedIds))
    if (!acceptsObject(m_scene->findObject(id))) ids.removeOne(id);
  if (ids != m_selectedIds) setSelection(std::move(ids));
}

quint32 WorkspaceController::selectedMachiningInputId() const
{
  if (m_mode != Machining) return 0;
  const auto* object = selectedObject();
  return object && (object->kind() == SceneObject::Edge || object->kind() == SceneObject::MachiningPath)
      ? object->objectId() : 0;
}

void WorkspaceController::deleteSelected()
{
  // The calibration sphere and path cannot be deleted; other objects are hidden there.
  if (m_edge) return;
  if (calibrationActive())
    for (const auto id : m_selectedIds) {
      const auto* object = m_scene->findObject(id);
      if (!object || object->kind() != SceneObject::ScanPath) return;
    }
  const auto ids = m_selectedIds;
  m_scene->deleteObjects(ids);
}

void WorkspaceController::intersectSelected()
{
  auto ids = m_scene->intersect(m_selectedIds);
  if (!ids.isEmpty()) selectObject(ids.first(), false);
}

void WorkspaceController::reset()
{
  if (m_scene->ownedPath()) return;
  ++m_selectionAction;
  emit resetRequested();
  m_mode = Measuring;
  if (m_submode != Geometry) {
    m_submode = Geometry;
    emit submodeChanged();
  }
  synchronizeMode();
  setSelection({});
}
