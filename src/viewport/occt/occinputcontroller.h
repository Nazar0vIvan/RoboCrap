#pragma once

#include <QPoint>
#include <Qt>

#include <Standard_Handle.hxx>

class AIS_InteractiveContext;
class V3d_View;

namespace RoboCrap3D {

struct OccInputResult
{
  bool accepted = false;
  bool needsRedraw = false;
  bool cameraScaleChanged = false;
  bool selectionChanged = false;
};

class OccInputController final
{
public:
  OccInputController(const Handle(AIS_InteractiveContext)& context, const Handle(V3d_View)& view);

  bool isValid() const;

  OccInputResult mousePress(const QPoint& pos, Qt::MouseButton button, bool pickingPoints);
  OccInputResult mouseMove(const QPoint& pos);
  void mouseRelease(Qt::MouseButton button);
  OccInputResult wheel(const QPoint& pos, int angleDeltaY);
  bool dragging() const { return m_gesture != Qt::NoButton; }
  void cancelGesture();

private:
  OccInputResult handleLeftButtonPress(const QPoint& pos, bool pickingPoints);

  Handle(AIS_InteractiveContext) m_context;
  Handle(V3d_View) m_view;

  QPoint m_lastMousePos;
  Qt::MouseButton m_gesture = Qt::NoButton;
  // Zoom pixels not yet applied; precision devices send fractions of a notch.
  double m_wheelPixels = 0.0;
};

} // namespace RoboCrap3D
