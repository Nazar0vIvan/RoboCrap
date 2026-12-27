#include "occrobotadapter.h"

#include <QStringList>
#include <Standard_Failure.hxx>

namespace RoboCrap3D {

ViewportOperationResult OccRobotAdapter::load(const RobotVisualModel& visuals, const CadLoadResult& shapes, const DrawingPose& pose)
{
  if (m_loaded) return {true, {}};
  const qsizetype linkCount = visuals.links.size();
  if (!m_scene.isValid() || visuals.links.isEmpty() || !m_partIds.isEmpty()
      || visuals.tools.size() != RobotToolCount || shapes.shapes.size() != linkCount + RobotToolCount)
    return {false, QStringLiteral("Robot installation: invalid graphics or unfinished installation.")};

  QString operation;
  QString error;
  try {
    for (qsizetype i = 0; i < shapes.shapes.size(); ++i) {
      const bool link = i < linkCount;
      operation = link ? QStringLiteral("Robot link %1 creation").arg(i + 1)
                       : QStringLiteral("Robot tool %1 creation").arg(i - linkCount + 1);
      OccPartProps props;
      if (link) {
        const auto& color = visuals.links[i].color;
        props.color = rgb(color[0], color[1], color[2]);
      } else {
        props.selectionMode = OccSelectionMode::PartOnly; // A tool is picked as a whole; links are not.
      }
      const auto id = m_scene.createShapePart(shapes.shapes[i], props);
      if (!id) { error = operation + QStringLiteral(" failed."); break; }
      m_partIds.append(*id);
      // Tools stay hidden until the HOME transforms place them on the flange.
      if (link && !m_scene.setPartVisible(*id, true)) {
        error = operation + QStringLiteral(" display failed.");
        break;
      }
    }
    if (error.isEmpty()) {
      operation = QStringLiteral("Robot initial HOME transforms");
      // Readiness is published only after this entire installation returns success.
      m_loaded = true;
      const auto applied = applyTransforms(pose);
      if (!applied.accepted) error = operation + QStringLiteral(": ") + applied.error;
      operation = QStringLiteral("Robot initial tool display");
      if (error.isEmpty() && !showActiveTool()) error = operation + QStringLiteral(" failed.");
    }
  } catch (const Standard_Failure& failure) {
    error = operation + QStringLiteral(": ") + QString::fromUtf8(failure.what());
  }
  if (error.isEmpty()) return {true, {}};
  if (const QString cleanup = clear(); !cleanup.isEmpty())
    error += QStringLiteral("; Robot installation cleanup: ") + cleanup;
  return {false, error};
}

QString OccRobotAdapter::clear()
{
  m_loaded = false;
  QStringList errors;
  if (const auto frames = setToolFrames({}, {}); !frames.accepted) errors.append(frames.error);
  for (qsizetype i = m_partIds.size(); i > 0; --i) {
    const auto id = m_partIds[i - 1];
    try {
      if (m_scene.removePart(id)) m_partIds.removeAt(i - 1);
      else errors.append(QStringLiteral("cannot remove part %1").arg(id));
    } catch (const Standard_Failure& failure) {
      errors.append(QStringLiteral("part %1: %2").arg(id).arg(QString::fromUtf8(failure.what())));
    }
  }
  return errors.join(QStringLiteral("; "));
}

ViewportOperationResult OccRobotAdapter::applyTransforms(const DrawingPose& pose)
{
  const qsizetype linkCount = pose.links.size();
  if (linkCount == 0 || m_partIds.size() != linkCount + RobotToolCount)
    return {false, QStringLiteral("Robot transform count does not match installed links.")};
  QString operation = QStringLiteral("link transform");
  qsizetype link = 0;
  try {
    for (; link < linkCount; ++link) {
      if (!m_scene.setPartTransform(m_partIds[link], toOccTransform(pose.links[link])))
        return {false, QStringLiteral("link %1 transform rejected").arg(link + 1)};
    }
    operation = QStringLiteral("tool transform");
    for (qsizetype i = linkCount; i < m_partIds.size(); ++i) {
      const bool measuring = i - linkCount == static_cast<qsizetype>(RobotTool::Measuring);
      if (!m_scene.setPartTransform(m_partIds[i], toOccTransform(measuring ? pose.probeModelInBase : pose.spindleModelInBase)))
        return {false, operation + QStringLiteral(" rejected")};
    }
  } catch (const Standard_Failure& failure) {
    if (link < linkCount) operation += QStringLiteral(" %1").arg(link + 1);
    return {false, operation + QStringLiteral(": ") + QString::fromUtf8(failure.what())};
  }
  return setToolFrames(pose.toolTcpInBase, pose.erInBase);
}

ViewportOperationResult OccRobotAdapter::setToolFrames(const std::optional<M4d>& tcp,
                                                       const std::optional<M4d>& collet)
{
  try {
    m_scene.setToolTcpFrame(m_loaded && tcp ? std::optional<gp_Trsf>{toOccTransform(*tcp)} : std::nullopt);
    m_scene.setSpindleColletFrame(m_loaded && collet ? std::optional<gp_Trsf>{toOccTransform(*collet)} : std::nullopt);
  } catch (const Standard_Failure& failure) {
    return {false, QStringLiteral("Tool axes: %1").arg(QString::fromUtf8(failure.what()))};
  }
  return {true, {}};
}

ViewportOperationResult OccRobotAdapter::setActiveTool(RobotTool active)
{
  const QString rejected = QStringLiteral("Cannot update the end-effector presentation.");
  if (active != RobotTool::Measuring && active != RobotTool::Spindle) return {false, rejected};
  m_activeTool = active;
  try {
    if (!showActiveTool()) return {false, rejected};
  } catch (const Standard_Failure& failure) {
    return {false, QStringLiteral("End-effector display: %1").arg(QString::fromUtf8(failure.what()))};
  }
  return {true, {}};
}

std::optional<OccScene::PartId> OccRobotAdapter::activeToolPart() const
{
  if (!m_loaded) return std::nullopt;
  return m_partIds[m_partIds.size() - RobotToolCount + static_cast<qsizetype>(m_activeTool)];
}

bool OccRobotAdapter::showActiveTool()
{
  if (!m_loaded) return true; // Installation displays the active tool after HOME.
  bool success = true;
  const qsizetype firstTool = m_partIds.size() - RobotToolCount;
  for (qsizetype i = 0; i < RobotToolCount; ++i)
    success = m_scene.setPartVisible(m_partIds[firstTool + i],
        i == static_cast<qsizetype>(m_activeTool)) && success;
  return success;
}

} // namespace RoboCrap3D
