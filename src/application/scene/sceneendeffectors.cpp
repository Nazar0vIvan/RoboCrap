#include "sceneendeffectors.h"
#include "scenemodel.h"
#include "geometry/utils.h"
#include "probesettingsio.h"

#include <cmath>

namespace {

QList<double> readPose(const QJsonValue& entry)
{
  const QJsonArray array = entry.toArray();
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
  if (!transform.allFinite()) return {}; // Reject overflow in composition.
  const EulerSolution angles = rot2euler(transform.block<3, 3>(0, 0));
  return {transform(0, 3), transform(1, 3), transform(2, 3), angles.A1, angles.B1, angles.C1};
}

bool matchesTransform(const std::optional<M4d>& current, const M4d& candidate)
{
  return current && (candidate - *current).cwiseAbs().maxCoeff() <= GeomConst::Eps;
}

} // namespace

SceneEndEffectors::SceneEndEffectors(SceneModel& scene) : m_scene(scene) {}

QString SceneEndEffectors::restoreTools()
{
  using namespace ProbeSettingsIo;
  const auto spindle = m_scene.section("spindle");
  const auto error = updateSpindlePoses(readPose(spindle.value("erInFlange")), readPose(spindle.value("tcpInEr")), false);
  if (!error.isEmpty()) return error;

  const auto measuring = m_scene.section("measuring");
  const auto ball = vectorValue(measuring.value("ballCentreF"));
  if (!ball) return tr("measuring.ballCentreF requires three finite numbers.");
  m_measuringTcp = {ball->x(), ball->y(), ball->z()};
  const auto angles = measuring.value("orientationAbcDeg");
  if (!angles.isNull()) {
    m_measuringTcp += readPose(angles);
    m_measuringTcpFrame = poseTransform(m_measuringTcp);
    if (!m_measuringTcpFrame) return tr("Invalid measuring.orientationAbcDeg.");
  }
  const auto value = measuring.value("appliedCalibration");
  if (value.isNull()) return {};
  const auto applied = value.toObject();
  if (applied.value("source").toString().trimmed().isEmpty() || !vectorValue(applied.value("sphereCentreB")))
    return tr("measuring.appliedCalibration requires source and sphereCentreB.");
  const auto gauge = applied.value("gauge").toObject();
  if (!positiveNumber(gauge, "radiusG1Mm") || !positiveNumber(gauge, "radiusG2Mm")
      || !positiveNumber(gauge, "referenceLengthMm") || gauge.value("reference").toString().trimmed().isEmpty())
    return tr("Invalid measuring.appliedCalibration.gauge: expected both radii, reference length and source.");
  const auto stats = applied.value("statistics").toObject();
  if (!positiveNumber(stats, "quantile95") || !positiveNumber(stats, "repeatability")
      || stats.value("setsOutsideBound").toInt(-1) < 0 || stats.value("setCount").toInt() < 1)
    return tr("Invalid measuring.appliedCalibration.statistics: expected quantile95, repeatability and both set counts.");
  return {};
}

void SceneEndEffectors::acceptBallCentre(const QJsonArray& centre)
{
  for (int i = 0; i < 3; ++i) {
    m_measuringTcp[i] = centre.at(i).toDouble();
    if (m_measuringTcpFrame) (*m_measuringTcpFrame)(i, 3) = m_measuringTcp[i];
  }
  emit measuringTcpChanged();
}

QString SceneEndEffectors::applyMeasuringTcp(const QList<double>& pose)
{
  if (pose == m_measuringTcp && m_measuringTcpFrame) return {};
  if (const auto* path = m_scene.ownedPath(); path && path->touchPath()) return tr("The probe attempt owns the measuring TCP.");
  const auto frame = poseTransform(pose);
  if (!frame) return tr("The measuring TCP requires six finite XYZABC values.");
  auto measuring = m_scene.section("measuring");
  const auto centre = poseArray(pose.mid(0, 3));
  if (measuring.value("ballCentreF") != centre) {
    measuring.insert("ballCentreF", centre);
    measuring.insert("appliedCalibration", QJsonValue::Null);
  }
  measuring.insert("orientationAbcDeg", poseArray(pose.mid(3)));
  const QString error = m_scene.commitSections({{"measuring", measuring}});
  if (error.isEmpty()) {
    m_measuringTcp = pose;
    m_measuringTcpFrame = frame;
    emit measuringTcpChanged();
  }
  return error;
}

std::optional<M4d> SceneEndEffectors::spindleTcpInErFrame() const
{
  return poseTransform(m_spindleTcpInCollet);
}

QString SceneEndEffectors::applySpindlePoses(const QList<double>& colletPose, const QList<double>& tcpInCollet)
{
  if (const auto* path = m_scene.ownedPath(); path && path->machiningPath())
    return tr("The machining attempt owns the spindle settings.");
  return updateSpindlePoses(colletPose, tcpInCollet, true);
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
    const QJsonObject document{{"erInFlange", poseArray(colletChanged ? colletPose : m_spindleColletPose)},
                               {"tcpInEr", poseArray(tcpInCollet)}};
    if (const auto error = m_scene.commitSections({{"spindle", document}}); !error.isEmpty())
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
  if (m_scene.ownedPath()) return false;
  m_activeTool = tool;
  emit activeToolChanged();
  return true;
}
