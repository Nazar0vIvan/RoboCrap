#pragma once

#include "geometry/boundedplane.h"
#include "viewport/stepimport.h"
#include "geometry/boundedcylinder.h"
#include "geometry/surfaceintersection.h"
#include "trajectories/chamfermotion.h"
#include "trajectories/probetouchmotion.h"
#include <memory>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QStringList>
#include <optional>
#include <utility>
#include <variant>

namespace RoboCrap3D { struct DrawingEdge; }

// Value-type draft settings; geometry, robot model and tool transform are supplied by C++.
struct SceneMachiningSettings
{
  Q_GADGET
  Q_PROPERTY(double chamferSize MEMBER chamferSize FINAL)
  Q_PROPERTY(double chamferAngle MEMBER chamferAngle FINAL)
  Q_PROPERTY(double stagingDistance MEMBER stagingDistance FINAL)
  Q_PROPERTY(bool flipAxis MEMBER flipAxis FINAL)
  Q_PROPERTY(bool reverseTravel MEMBER reverseTravel FINAL)
  Q_PROPERTY(double leadInMm MEMBER leadInMm FINAL)
  Q_PROPERTY(double leadOutMm MEMBER leadOutMm FINAL)
  Q_PROPERTY(double leadInClearance MEMBER leadInClearance FINAL)
  Q_PROPERTY(double leadOutClearance MEMBER leadOutClearance FINAL)
  Q_PROPERTY(double leadInSpanDeg MEMBER leadInSpanDeg FINAL)
  Q_PROPERTY(double leadOutSpanDeg MEMBER leadOutSpanDeg FINAL)
  Q_PROPERTY(double machiningFeed MEMBER machiningFeed FINAL)
  Q_PROPERTY(double accelerationDistanceFraction MEMBER accelerationDistanceFraction FINAL)
  Q_PROPERTY(double transferFeed MEMBER transferFeed FINAL)
  Q_PROPERTY(double transferAcceleration MEMBER transferAcceleration FINAL)
  Q_PROPERTY(double cartesianAccelerationLimit MEMBER cartesianAccelerationLimit FINAL)
  Q_PROPERTY(double ptpPreviewScale MEMBER ptpPreviewScale FINAL)
  Q_PROPERTY(QList<double> jointSpeed MEMBER jointSpeed FINAL)
  Q_PROPERTY(QList<double> jointAcceleration MEMBER jointAcceleration FINAL)
public:
  double chamferSize = 0.5;
  double chamferAngle = 45.0;
  double stagingDistance = 10.0;
  bool flipAxis = false;
  bool reverseTravel = false;
  double leadInMm = 5.0;
  double leadOutMm = 5.0;
  double leadInClearance = 5.0; // mm
  double leadOutClearance = 5.0; // mm
  double leadInSpanDeg = 30.0;
  double leadOutSpanDeg = 30.0;
  double machiningFeed = 5.0;
  double accelerationDistanceFraction = 0.30;
  double transferFeed = 10.0; // mm/s, shared staging-transfer setting.
  double transferAcceleration = 20.0; // mm/s^2, requested transfer setting.
  double cartesianAccelerationLimit = 10000.0; // mm/s^2, maximum programmable CP path acceleration $ACC_MA.CP.
  double ptpPreviewScale = 1.0;
  QList<double> jointSpeed{0, 0, 0, 0, 0, 0}; // Model-derived snapshot; unresolved before model loading.
  QList<double> jointAcceleration{60, 60, 60, 60, 60, 60};

  static SceneMachiningSettings fromMotion(const ChamferMotion& motion);
  ChamferPathParameters applyTo(ChamferPathParameters parameters) const;
  std::optional<MotionTimingParameters> timing() const;
};

struct SceneMachiningData
{
  std::shared_ptr<const ChamferMotion> motion;
  quint32 intersectionEdgeId = 0;
  quint64 robotSetupRevision = 0;
  std::shared_ptr<const RoboCrap3D::DrawingEdge> cadEdge;
  QJsonObject placementRecord;
};

class SceneMachiningPath final : public QObject
{
  Q_OBJECT
  Q_PROPERTY(double duration READ duration CONSTANT FINAL)
  Q_PROPERTY(double centralDuration READ centralDuration CONSTANT FINAL)
  Q_PROPERTY(quint32 intersectionEdgeId READ intersectionEdgeId CONSTANT FINAL)
  Q_PROPERTY(SceneMachiningSettings settings READ settings CONSTANT FINAL)
  Q_PROPERTY(QString incompatibility READ incompatibility NOTIFY compatibilityChanged FINAL)
  Q_PROPERTY(bool compatible READ compatible NOTIFY compatibilityChanged FINAL)
public:
  SceneMachiningPath(SceneMachiningData data, QObject* parent)
    : QObject(parent), m_data(std::move(data)) {}
  const ChamferMotion& motion() const { return *m_data.motion; }
  const SceneMachiningData& data() const { return m_data; }
  double duration() const { return motion().duration(); }
  double centralDuration() const { return motion().centralMotion().duration(); }
  quint32 intersectionEdgeId() const { return m_data.intersectionEdgeId; }
  SceneMachiningSettings settings() const { return SceneMachiningSettings::fromMotion(motion()); }
  QString incompatibility() const { return m_incompatibility; }
  bool compatible() const { return m_incompatibility.isEmpty(); }
  void setIncompatibility(const QString& reason)
  {
    if (reason == m_incompatibility) return;
    m_incompatibility = reason;
    emit compatibilityChanged();
  }
signals:
  void compatibilityChanged();
private:
  const SceneMachiningData m_data;
  QString m_incompatibility;
};

// Intersection curve with the two source object IDs, smaller ID first.
struct SceneEdge
{
  EdgeGeometry edge;
  std::array<quint32, 2> sources{};
};

// Accepted SPH25 geometry and the active measured ball centres in BASE.
struct SceneSphere
{
  inline static const QString PlacementKey = QStringLiteral("fixture:sphere");
  V3d center = V3d::Zero(); // BASE, mm.
  double radius = 0.0; // mm, nominal: half the sphere file's diameter.
  double ballCenterRadius = 0.0; // mm, sphere through the ball centers.
  double compensatedRadius = 0.0; // mm, JOG radius after ruby compensation or nominal Scan radius.
  double rms = 0.0; // mm, fit residual.
  QList<V3d> points;
  double ballCenterRadiusG2 = 0.0; // Second shell only for an active Scan fit.
  double strutRadius = 0.0; // mm, vertical strut under the sphere.
  double strutRecess = 0.0; // mm, strut top above the lowest sphere point.
  enum Source { JogFit, Scan, Calibration } source = JogFit;
  QString scanFolder; // Qualification is independent of the current centre source.

  bool hasFit() const { return source != Calibration; }
  SphereTouchParameters touchParameters(double ballRadius) const
  { return {center, radius, ballRadius, strutRadius, strutRecess}; }
};

struct SceneCadOwner : CadMount
{
  QJsonObject placementRecord; // The accepted placement, independent of the Planar definition.
  std::variant<QList<V3d>, RoboCrap3D::StepImport> data; // EG22 points or the external solid.
  const RoboCrap3D::StepImport& step() const { return std::get<RoboCrap3D::StepImport>(data); }
  bool stepMissing() const;
  QString sectionName() const { return isWorkpiece() ? QStringLiteral("workpiece") : QStringLiteral("endGauge"); }
  QString modelPath;
  QString stepFailure; // Saved STEP only, not loading guidance or placement errors.
  bool precise() const { return placementRecord.contains("scanEvidence"); }
  QJsonObject nextPlacementRecord(const QString& folder = {}) const;
  static QString endGaugeCadPath();
};

struct ScanPathSource
{
  quint32 target = 0;
  quint32 predecessor = 0;
  QJsonObject definition;
  QJsonObject spherePlacement; // Accepted SPH25 geometry, observations and provenance for Sphere Scan.
  bool sphereScan() const { return !spherePlacement.isEmpty(); }
};

// Generated probe calibration motion, shared with playback.
struct SceneTouchPath
{
  std::shared_ptr<const ProbeTouchMotion> motion;
  ScanPathSource source; // Target is zero for combined calibration.
};
