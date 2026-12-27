#include "occinputcontroller.h"

#include <AIS_InteractiveContext.hxx>
#include <AIS_ViewCube.hxx>

#include <V3d_View.hxx>

namespace RoboCrap3D {

OccInputController::OccInputController(const Handle(AIS_InteractiveContext)& context, const Handle(V3d_View)& view) : m_context(context), m_view(view)
{}

bool OccInputController::isValid() const
{
  return !m_context.IsNull() && !m_view.IsNull();
}

void OccInputController::cancelGesture()
{
  m_gesture = Qt::NoButton;
}

OccInputResult OccInputController::mousePress(const QPoint& pos, Qt::MouseButton button, bool pickingPoints)
{
  if (!isValid()) return {};

  m_lastMousePos = pos;

  if (button == Qt::LeftButton) return handleLeftButtonPress(pos, pickingPoints);
  if (button != Qt::RightButton && button != Qt::MiddleButton) return {};
  m_gesture = button;
  if (button == Qt::RightButton) m_view->StartRotation(pos.x(), pos.y());
  return {true};
}

OccInputResult OccInputController::mouseMove(const QPoint& pos)
{
  if (!isValid()) return {};
  if (!dragging()) {
    m_context->MoveTo(pos.x(), pos.y(), m_view, false);
  } else if (m_gesture == Qt::RightButton) {
    m_view->Rotation(pos.x(), pos.y());
  } else {
    const QPoint delta = pos - m_lastMousePos;
    m_view->Pan(delta.x(), -delta.y());
  }
  m_lastMousePos = pos;
  return {true, true};
}

void OccInputController::mouseRelease(Qt::MouseButton button)
{
  if (button == m_gesture) cancelGesture();
}

OccInputResult OccInputController::wheel(const QPoint& pos, const int angleDeltaY)
{
  if (!isValid()) return {};
  if (angleDeltaY == 0) return {};

  // One standard wheel notch = 120 units. Scale pixel offset proportionally.
  constexpr double kNotch = 120.0;
  constexpr double kPixelsPerNotch = 10.0;
  // Precision touchpads and high-resolution wheels send fractions of a notch: keep the
  // unapplied part, but drop it when the scroll direction reverses.
  if ((angleDeltaY > 0) != (m_wheelPixels > 0.0)) m_wheelPixels = 0.0;
  m_wheelPixels += angleDeltaY / kNotch * kPixelsPerNotch;
  const int delta = static_cast<int>(m_wheelPixels); // Truncates toward zero.
  m_wheelPixels -= delta;
  if (delta == 0) return {};

  m_view->Zoom(pos.x(), pos.y(), pos.x() + delta, pos.y() + delta);

  return {true, true, true};
}

OccInputResult OccInputController::handleLeftButtonPress(const QPoint& pos, bool pickingPoints)
{
  Handle(SelectMgr_EntityOwner) hit;
  if (pickingPoints) {
    // Keep ViewCube clicks without MoveTo highlighting the solid beneath a grid point.
    const auto& selector = m_context->MainSelector();
    selector->Pick(pos.x(), pos.y(), m_view);
    hit = selector->OnePicked();
  } else {
    m_context->MoveTo(pos.x(), pos.y(), m_view, false);
    hit = m_context->DetectedOwner();
  }
  const auto owner = Handle(AIS_ViewCubeOwner)::DownCast(hit);
  if (owner.IsNull()) {
    OccInputResult result{true, !pickingPoints};
    result.selectionChanged = true;
    return result;
  }
  const auto cube = Handle(AIS_ViewCube)::DownCast(owner->Selectable());
  if (cube.IsNull()) return {};
  cube->HandleClick(owner);
  return {true, true, true};
}

} // namespace RoboCrap3D
