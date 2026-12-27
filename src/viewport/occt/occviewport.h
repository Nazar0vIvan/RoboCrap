#pragma once

#include "occinputcontroller.h"
#include "occviewer.h"
#include "viewport/occcontroller.h"
#include "adapters/occrobotadapter.h"
#include "adapters/occsceneadapter.h"

#include <Graphic3d_WorldViewProjState.hxx>
#include <QString>
#include <QList>
#include <QTimer>

#include <optional>

class AIS_Point;
class StdSelect_BRepOwner;
class TopoDS_Face;

namespace RoboCrap3D {

std::pair<std::optional<DrawingAxis>, QString> localFaceAxis(const TopoDS_Face& face);

// A left click: an application object (0 clears the selection) or the displayed end-effector model.
struct OccPick
{
  quint32 objectId = 0;
  bool tool = false;
  bool edge = false;
};

class OccViewport final
{
public:
  OccViewport(Aspect_Handle handle, const DrawingDocument& document);
  OccViewport(const OccViewport&) = delete;
  OccViewport& operator=(const OccViewport&) = delete;

  bool isValid() const;
  bool isRobotReady() const { return isValid() && m_robot.isLoaded(); }
  ViewportOperationResult setRobot(const RobotVisualModel& visuals, const CadLoadResult& shapes,
                const DrawingPose& pose);
  ViewportOperationResult applyTransforms(const DrawingPose& pose);
  // BASE-relative drawing frames; absent values hide the corresponding axes.
  ViewportOperationResult setToolFrames(const std::optional<M4d>& tcp, const std::optional<M4d>& collet);
  ViewportOperationResult setActiveTool(RobotTool active);
  ViewportOperationResult insertObject(const DrawingObject& object);
  ViewportOperationResult removeObject(quint32 id);
  ViewportOperationResult setObjectVisible(quint32 id, bool visible);
  ViewportOperationResult setObjectDiagnostics(quint32 id, const DrawingDiagnostics& diagnostics);
  ViewportOperationResult setSelection();

  std::pair<QPoint, std::optional<gp_Pnt>> pickedGridPoint(QPoint pos);
  std::pair<int, QString> pickedFaceIndex(quint32 objectId) const;
  EdgePick pickedEdge(quint32 target) const;
  ViewportOperationResult setDraftAxis(const std::optional<DrawingAxis>& axis);
  void setExposed(bool exposed);
  void resize();
  std::optional<OccPick> mousePress(const QPoint& pos, Qt::MouseButton button);
  void clearHover();
  void setPickModifiers(Qt::KeyboardModifiers modifiers);
  void mouseMove(const QPoint& pos);
  void mouseRelease(Qt::MouseButton button);
  void wheel(const QPoint& pos, int delta);
  void cancelGesture();

private:
  ViewportOperationResult displaySelection();
  void setFacePickShape(const Handle(AIS_Shape)& shape);
  void setGridHover(const std::optional<gp_Pnt>& point);
  void applyInput(const OccInputResult& input);
  void fitInitialCamera();
  void requestRender();
  void flushRender();

  const DrawingDocument& m_document;
  OccViewer m_viewer;
  OccScene m_scene;
  OccRobotAdapter m_robot;
  OccSceneAdapter m_application;
  OccInputController m_input;
  Handle(AIS_Shape) m_facePickShape;
  Handle(StdSelect_BRepOwner) m_selectedSubshape;
  Handle(AIS_Point) m_gridHover;
  Graphic3d_WorldViewProjState m_gridCamera;
  QList<std::pair<QPoint, double>> m_gridPixels;
  QTimer m_timer;
  bool m_cameraAdjusted = false;
  bool m_exposed = false;
};

} // namespace RoboCrap3D
