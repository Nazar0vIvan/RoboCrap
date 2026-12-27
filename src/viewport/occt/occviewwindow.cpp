#include "occviewwindow.h"

#include "occviewport.h"

#include <QCursor>
#include <QExposeEvent>
#include <QGuiApplication>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QPlatformSurfaceEvent>
#include <QResizeEvent>
#include <QWheelEvent>

#include <Standard_Failure.hxx>

#include <cmath>
#include <utility>

namespace RoboCrap3D {

OccViewWindow::OccViewWindow(const DrawingDocument& document, const DrawingPose& pose)
  : m_document(document), m_pose(pose)
{
  setSurfaceType(QSurface::OpenGLSurface);
  setCursor(Qt::ArrowCursor); // Do not inherit the Quick window's SplitView cursor.
  qGuiApp->installEventFilter(this);
  QObject::connect(this, &QWindow::screenChanged, this, &OccViewWindow::resizeViewport);
}

// Connected to QWindow::screenChanged, outside the protection of event().
void OccViewWindow::resizeViewport()
{
  try {
    if (m_viewport) m_viewport->resize();
  } catch (const Standard_Failure& failure) {
    failSurface(QStringLiteral("Viewport resize failed: %1").arg(QString::fromUtf8(failure.what())));
  }
}

void OccViewWindow::failSurface(const QString& error)
{
  releaseSurface();
  m_presentationFailed = true;
  emit errorOccurred(error);
}

OccViewWindow::~OccViewWindow() = default;

void OccViewWindow::setScene(const RobotVisualModel& visuals,
                              std::shared_ptr<const CadLoadResult> shapes)
{
  if (m_shapes) return;
  m_visuals = visuals;
  m_shapes = std::move(shapes);
  if (m_viewport)
    attachRobot();
  else if (isExposed())
    initializeViewport();
}

ViewportOperationResult OccViewWindow::applyTransforms(const DrawingPose& pose)
{
  if (!isReady()) return {false, QStringLiteral("Robot preview is unavailable.")};
  auto result = m_viewport->applyTransforms(pose);
  if (result.accepted) return result;
  // m_pose is still the controller's last accepted pose: it commits only after acceptance.
  QString error = QStringLiteral("Robot pose update: ") + result.error;
  const auto restored = m_viewport->applyTransforms(m_pose);
  if (!restored.accepted) {
    error += QStringLiteral("; Robot pose restoration: ") + restored.error;
    m_presentationFailed = true;
    emit readyChanged();
  }
  return {false, error};
}

void OccViewWindow::setActiveTool(RobotTool active)
{
  m_activeTool = active;
  attachActiveTool();
}

void OccViewWindow::attachActiveTool()
{
  if (!m_viewport) return;
  if (const auto shown = m_viewport->setActiveTool(m_activeTool); !shown.accepted) emit errorOccurred(shown.error);
}

bool OccViewWindow::isReady() const
{
  return !m_presentationFailed && m_viewport && m_viewport->isRobotReady();
}

bool OccViewWindow::isViewportReady() const
{
  return m_viewport && m_viewport->isValid();
}

void OccViewWindow::releaseSurface()
{
  const bool wasReady = isReady();
  const bool wasViewportReady = isViewportReady();
  m_viewport.reset();
  m_presentationFailed = false;
  if (wasReady) emit readyChanged();
  if (wasViewportReady) emit viewportReadyChanged();
}

bool OccViewWindow::eventFilter(QObject* watched, QEvent* event)
{
  // WindowContainer returns keyboard focus to its host after a viewport click.
  if ((event->type() != QEvent::KeyPress && event->type() != QEvent::KeyRelease)
      || (watched != this && watched != parent())) return false;
  const auto* key = static_cast<QKeyEvent*>(event);
  if (key->key() != Qt::Key_Control || key->isAutoRepeat() || !isViewportReady()
      || !isExposed() || QGuiApplication::mouseButtons() != Qt::NoButton) return false;
  const auto pos = mapFromGlobal(QCursor::pos());
  if (!QRect(QPoint{}, size()).contains(pos)) return false;
  try {
    m_viewport->setPickModifiers(event->type() == QEvent::KeyPress ? Qt::ControlModifier : Qt::NoModifier);
    m_viewport->mouseMove(nativePosition(pos));
  } catch (const Standard_Failure& failure) {
    failSurface(QStringLiteral("Viewport hover failed: %1").arg(QString::fromUtf8(failure.what())));
  }
  return false;
}

bool OccViewWindow::event(QEvent* event)
{
  try {
    if (event->type() == QEvent::PlatformSurface) {
      const auto* surface = static_cast<QPlatformSurfaceEvent*>(event);
      if (surface->surfaceEventType() == QPlatformSurfaceEvent::SurfaceAboutToBeDestroyed) {
        releaseSurface();
      }
    } else if (event->type() == QEvent::Leave && m_viewport) {
      m_viewport->clearHover();
    } else if (event->type() == QEvent::DevicePixelRatioChange) {
      resizeViewport();
    } else if (event->type() == QEvent::FocusOut || event->type() == QEvent::UngrabMouse
               || event->type() == QEvent::Hide) {
      if (m_viewport) {
        m_viewport->cancelGesture();
        if (event->type() == QEvent::Hide) m_viewport->setExposed(false);
      }
    }
    return QWindow::event(event);
  } catch (const Standard_Failure& failure) {
    failSurface(QStringLiteral("Viewport operation failed: %1").arg(QString::fromUtf8(failure.what())));
    return true;
  }
}

// A new viewport is already exposed by initializeViewport, which returns while the window is hidden.
void OccViewWindow::exposeEvent(QExposeEvent*)
{
  if (!m_viewport) initializeViewport();
  else m_viewport->setExposed(isExposed());
}

void OccViewWindow::resizeEvent(QResizeEvent*)
{
  resizeViewport();
}

void OccViewWindow::mousePressEvent(QMouseEvent* event)
{
  if (!isViewportReady()) return;
  const auto pos = nativePosition(event->position());
  m_viewport->setPickModifiers(event->modifiers());
  const auto picked = m_viewport->mousePress(pos, event->button());
  if (m_document.face.pickingPoints && event->button() == Qt::LeftButton) {
    emit gridPointPicked(picked ? m_viewport->pickedGridPoint(pos).first : QPoint{});
  } else if (picked && m_document.face.picking) {
    const auto [index, error] = m_viewport->pickedFaceIndex(picked->objectId);
    emit facePicked(index, error);
  } else if (picked && picked->tool) emit toolSelectionRequested();
  else if (picked) emit applicationSelectionRequested(picked->objectId,
                                                       event->modifiers().testFlag(Qt::ControlModifier), picked->edge);
  event->accept();
}

void OccViewWindow::mouseMoveEvent(QMouseEvent* event)
{
  if (!isViewportReady()) return;
  if (event->buttons() == Qt::NoButton) m_viewport->cancelGesture();
  m_viewport->setPickModifiers(event->modifiers());
  m_viewport->mouseMove(nativePosition(event->position()));
  event->accept();
}

void OccViewWindow::mouseReleaseEvent(QMouseEvent* event)
{
  if (!isViewportReady()) return;
  m_viewport->mouseRelease(event->button());
  if (parent()) parent()->requestActivate();
  event->accept();
}

void OccViewWindow::keyPressEvent(QKeyEvent* event)
{
  if (!m_document.face.target
      && event->key() == Qt::Key_Escape && event->modifiers() == Qt::NoModifier) {
    if (!event->isAutoRepeat()) emit applicationSelectionRequested(0, false, false);
    event->accept();
    return;
  }
  if (m_document.face.pickingPoints && (event->key() == Qt::Key_Escape || event->key() == Qt::Key_Delete)) {
    if (!event->isAutoRepeat() && event->modifiers() == Qt::NoModifier) emit gridEditKeyPressed(event->key());
    event->accept();
    return;
  }
  if (event->key() == Qt::Key_Delete && event->modifiers() == Qt::NoModifier) {
    if (!event->isAutoRepeat()) emit deleteSelectionRequested();
    event->accept();
    return;
  }
  QWindow::keyPressEvent(event);
}

void OccViewWindow::wheelEvent(QWheelEvent* event)
{
  if (!isViewportReady()) return;
  m_viewport->wheel(nativePosition(event->position()), event->angleDelta().y());
  event->accept();
}

void OccViewWindow::initializeViewport()
{
  if (m_viewport || m_presentationFailed || !isExposed()) return;
  try {
    auto viewport = std::make_unique<OccViewport>(reinterpret_cast<Aspect_Handle>(winId()), m_document);
    if (!viewport->isValid()) {
      m_presentationFailed = true;
      emit errorOccurred(QStringLiteral("Cannot create the OCCT viewport."));
      return;
    }
    m_viewport = std::move(viewport);
    const auto axis = m_viewport->setDraftAxis(m_document.axis);
    if (!axis.accepted) emit errorOccurred(axis.error);
    if (const auto selection = m_viewport->setSelection(); !selection.accepted)
      emit errorOccurred(selection.error);
    m_viewport->setExposed(true);
  } catch (const Standard_Failure& failure) {
    failSurface(QStringLiteral("Cannot initialize the viewport: %1").arg(QString::fromUtf8(failure.what())));
    return;
  }
  // Robot failures must not enter the viewport teardown path above.
  attachRobot();
  emit viewportReadyChanged();
}

void OccViewWindow::attachRobot()
{
  if (!isViewportReady() || !m_visuals || !m_shapes || isReady() || m_presentationFailed) return;
  try {
    // setRobot renders the cached pose, including its tool axes, before returning.
    attachActiveTool();
    const auto result = m_viewport->setRobot(*m_visuals, *m_shapes, m_pose);
    m_presentationFailed = !result.accepted;
    if (m_presentationFailed) {
      emit errorOccurred(result.error);
    } else {
      // The end-effector part exists only now; a recreated surface restores its selection.
      if (const auto selection = m_viewport->setSelection(); !selection.accepted)
        emit errorOccurred(selection.error);
    }
  } catch (const Standard_Failure& failure) {
    m_presentationFailed = true;
    emit errorOccurred(QStringLiteral("Robot installation: %1").arg(QString::fromUtf8(failure.what())));
  }
  emit readyChanged();
}

QPoint OccViewWindow::nativePosition(const QPointF& position) const
{
  return {static_cast<int>(std::lround(position.x() * devicePixelRatio())),
          static_cast<int>(std::lround(position.y() * devicePixelRatio()))};
}

} // namespace RoboCrap3D
