#include "sceneendeffectors.h"
#include "geometry/utils.h"
#include "probesettingsio.h"

#include <cmath>
#include <filesystem>

namespace {

const QString SpindleSettingsPath = QStringLiteral(ROBOCRAP_SETTINGS_DIR "/spindle_ee.json");

QList<double> readPose(const QJsonValue& entry)
{
  const QJsonArray array = entry.toArray();
  if (array.size() != 6) return {};
  QList<double> pose;
  for (const auto value : array) {
    if (!value.isDouble()) return {};
    pose.append(value.toDouble());
  }
  return pose;
}

QJsonArray poseArray(const QList<double>& pose)
{
  QJsonArray array;
  for (double value : pose) array.append(value);
  return array;
}

// Normalizes the axis columns; rejects a nonorthogonal basis or a nonfinite origin.
std::optional<M4d> frameTransform(const M3d& axes, const V3d& origin)
{
  if (!origin.allFinite()) return std::nullopt;
  const auto basis = vecs2basis(axes.col(0), axes.col(1), axes.col(2));
  if (!basis) return std::nullopt;
  return makeTransform(basis2rot(*basis), origin);
}

std::optional<M4d> spindleColletTransform()
{
  const auto y = normalize(V3d{0.999995, -0.000312, -0.003129});
  if (!y) return std::nullopt;
  // Provisional roll: ER Z is the flange's positive Z projected perpendicular to ER Y.
  const auto z = prjUnitOnPlane(V3d::UnitZ(), *y);
  if (!z) return std::nullopt;
  M3d axes;
  axes << y->cross(*z), *y, *z;
  return frameTransform(axes, V3d{142.187099, -0.182323, 122.895995});
}

std::optional<M4d> poseTransform(const QList<double>& pose)
{
  if (pose.size() != 6) return std::nullopt;
  for (double value : pose)
    if (!std::isfinite(value)) return std::nullopt;
  const M4d transform = makeTransform(euler2rot(pose[3], pose[4], pose[5]),
                                      V3d{pose[0], pose[1], pose[2]});
  return transform.allFinite() ? std::optional<M4d>{transform} : std::nullopt;
}

QList<double> transformPose(const M4d& transform)
{
  if (!transform.allFinite()) return {};
  const EulerSolution angles = rot2euler(transform.block<3, 3>(0, 0));
  const QList<double> pose{transform(0, 3), transform(1, 3), transform(2, 3),
                          angles.A1, angles.B1, angles.C1};
  for (double value : pose)
    if (!std::isfinite(value)) return {};
  return pose;
}

bool matchesTransform(const std::optional<M4d>& current, const M4d& candidate)
{
  return current && (candidate - *current).cwiseAbs().maxCoeff() <= GeomConst::Eps;
}

} // namespace

SceneEndEffectors::SceneEndEffectors(QObject* parent)
    : QObject(parent), m_spindleColletFrame(spindleColletTransform()),
      m_spindleColletPose(m_spindleColletFrame ? transformPose(*m_spindleColletFrame) : QList<double>{}),
      m_measuringTcpFrame(poseTransform(m_measuringTcp))
{
  std::error_code statusError;
  const auto status = std::filesystem::symlink_status(SpindleSettingsPath.toStdWString(), statusError);
  if (status.type() == std::filesystem::file_type::not_found) return;
  const auto [root, error] = ProbeSettingsIo::readObjectFile(SpindleSettingsPath);
  if (!error.isEmpty()) m_spindleSettingsError = error;
  else if (root.value("version") != 1) m_spindleSettingsError = tr("Expected spindle settings version 1.");
  else
    m_spindleSettingsError = updateSpindlePoses(readPose(root.value("erInFlange")), readPose(root.value("tcpInEr")), false);
  if (!m_spindleSettingsError.isEmpty())
    m_spindleSettingsError = tr("%1: %2").arg(QDir::toNativeSeparators(SpindleSettingsPath), m_spindleSettingsError);
}

bool SceneEndEffectors::applyMeasuringTcp(const QList<double>& pose)
{
  if (m_measuringTcpFrame && m_measuringTcp == pose) return true;
  const auto frame = poseTransform(pose);
  if (!frame) return false;
  const bool centreChanged = pose[0] != m_measuringTcp[0] || pose[1] != m_measuringTcp[1] || pose[2] != m_measuringTcp[2];
  m_measuringTcp = pose;
  m_measuringTcpFrame = frame;
  emit measuringTcpChanged();
  if (centreChanged) emit measuringBallCentreChanged();
  return true;
}

std::optional<M4d> SceneEndEffectors::spindleTcpInErFrame() const
{
  return poseTransform(m_spindleTcpInCollet);
}

bool SceneEndEffectors::applySpindlePoses(const QList<double>& colletPose, const QList<double>& tcpInCollet)
{
  m_spindleSettingsError = updateSpindlePoses(colletPose, tcpInCollet, true);
  return m_spindleSettingsError.isEmpty();
}

QString SceneEndEffectors::updateSpindlePoses(const QList<double>& colletPose, const QList<double>& tcpInCollet, bool save)
{
  const auto flangeToCollet = poseTransform(colletPose);
  const auto colletToTcp = poseTransform(tcpInCollet);
  if (!flangeToCollet) return tr("erInFlange requires six finite XYZABC numbers.");
  if (!colletToTcp) return tr("tcpInEr requires six finite XYZABC numbers.");

  const bool colletChanged = !m_spindleColletFrame
      || (colletPose != m_spindleColletPose && (!save || !matchesTransform(m_spindleColletFrame, *flangeToCollet)));
  if (!colletChanged && tcpInCollet == m_spindleTcpInCollet) return {};

  // Keep the exact committed ER matrix when only TCP changes.
  const M4d flangeToTcp = (colletChanged ? *flangeToCollet : *m_spindleColletFrame) * *colletToTcp;
  const QList<double> flangePose = transformPose(flangeToTcp);
  if (flangePose.isEmpty()) return tr("Cannot express the spindle TCP relative to the flange.");
  const bool tcpChanged = flangePose != m_spindleTcp && !matchesTransform(m_spindleTcpFrame, flangeToTcp);
  if (!colletChanged && !tcpChanged) return {};

  const auto acceptedTcpFrame = tcpChanged ? poseTransform(flangePose) : m_spindleTcpFrame;
  if (!acceptedTcpFrame) return tr("Cannot reconstruct the flange-relative spindle TCP.");

  if (save) {
    const QJsonObject document{{"version", 1},
                               {"erInFlange", poseArray(colletChanged ? colletPose : m_spindleColletPose)},
                               {"tcpInEr", poseArray(tcpInCollet)}};
    if (const auto error = ProbeSettingsIo::writeSettingsDocument(SpindleSettingsPath, document); !error.isEmpty())
      return error;
  }

  // ER changes redefine the TCP conversion; commit both before either notification.
  if (colletChanged) {
    m_spindleColletFrame = flangeToCollet;
    m_spindleColletPose = colletPose;
  }
  m_spindleTcpInCollet = tcpInCollet;
  if (tcpChanged) {
    m_spindleTcp = flangePose;
    m_spindleTcpFrame = acceptedTcpFrame;
  }
  if (save) {
    if (colletChanged) emit spindleColletChanged();
    emit spindleTcpChanged();
  }
  return {};
}

bool SceneEndEffectors::setActiveTool(Tool tool)
{
  if (tool != Measuring && tool != Spindle) return false;
  if (m_activeTool == tool) return true;
  m_activeTool = tool;
  emit activeToolChanged();
  return true;
}
