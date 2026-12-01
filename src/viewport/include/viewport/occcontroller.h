#pragma once


#include "robotgraphics.h"
#include "refinecontacts.h"
#include "stepimport.h"
#include "geometry/straightedge.h"

#include <QObject>
#include <QHash>
#include <QMap>
#include <QJsonArray>
#include <QJsonObject>
#include <variant>
#include <QPointer>
#include <QList>
#include <QSizeF>
#include <QSet>
#include <QVariantMap>
#include <QWindow>

#include <memory>
#include <array>

namespace RoboCrap3D {

struct DrawingPlane {
  V3d origin = V3d::Zero();
  V3d normal = V3d::UnitZ();
  V3d axisU = V3d::UnitX();
  double width = 0.0;
  double height = 0.0;
};

struct DrawingCylinder {
  V3d origin = V3d::Zero();
  V3d axis = V3d::UnitZ();
  double radius = 0.0;
  double length = 0.0;
};

struct DrawingCurve {
  V3d center = V3d::Zero();
  V3d normal = V3d::UnitZ();
  V3d majorAxis = V3d::UnitX();
  double majorRadius = 0.0;
  double minorRadius = 0.0;
};

struct DrawingSphere {
  V3d center = V3d::Zero();
  double radius = 0.0;
};

struct DrawingModel {
  QString path; // Absolute source locator.
  M4d modelInBase = M4d::Identity(); // Rigid placement of the native CAD frame in {B}, mm.
  QString mountingId = {}; // Empty for models that are not mounted workpieces.
  QString workpieceId = {};
  QString alternateLineEndingSha256 = {}; // Recognize legacy mounting IDs across LF/CRLF deployments.
  CadSource imported = {}; // Pins the selected STEP topology independently of the source path.
  CadSource source(const QHash<QString, CadSource>& deployed) const {
    return imported ? imported : deployed.value(path);
  }
};

struct DrawingStyle {
  std::array<int, 3> color{80, 157, 253};
  double lineWidth = 0.0;
  bool decoration = false;
  double transparency = 0.0; // 0 opaque, 1 invisible.
  bool topmost = false;
};

struct DrawingPart {
  std::variant<DrawingPlane, DrawingCylinder, DrawingCurve, DrawingSphere, DrawingModel,
               QList<V3d>, QList<std::array<V3d, 2>>> geometry;
  DrawingStyle style;
  bool visible = true; // A hidden part is not installed; the object's visibility applies to the rest.
};

struct DrawingDiagnostics {
  QList<V3d> markers;
  QList<std::array<V3d, 2>> normalLines;
  QList<V3d> redMarkers; // Outside the trim or explicitly skipped.
  QList<V3d> highlightedMarkers;
};

struct DrawingObject {
  quint32 id = 0;
  QList<DrawingPart> parts;
  bool visible = true;
  DrawingDiagnostics diagnostics;
};

struct DrawingAxis {
  V3d center = V3d::Zero();
  V3d direction = V3d::UnitZ();
  double length = 0.0;
  QList<std::array<V3d, 2>> arrowLines() const;
};

struct DrawingGrid {
  QList<V3d> points; // Local positions with U varying fastest.
  int columns = 0;
  bool fits = false;
  QSet<int> invalid;
  QSet<QPoint> skipped;
  V3d normal = V3d::Zero(); // Oriented CAD face normal, before approach-side reversal.
  QPoint indexAt(int offset) const { return {1 + offset % columns, 1 + offset / columns}; }
};

struct DrawingGridPreview {
  DrawingGrid grid;
  QString status;
  QSizeF spacing = {}; // Millimetres actually used for the points.
};

struct DrawingFaceSelection {
  quint32 target = 0;
  QString path;
  std::shared_ptr<const CadLoadResult> source; // Immutable trimmed faces and BREP revision for all slots.
  int index = 0; // 1-based source face, zero for whole-workpiece selection.
  bool reversed = false;
  bool picking = false;
  QHash<int, DrawingGrid> grids; // Keyed by the assigned source face index.
  bool showAllPoints = false;
  QPoint highlighted;
  bool pickingPoints = false;
  QString revisionError() const;
  DrawingDiagnostics markers() const;
  DrawingGridPreview preview(QSize counts, QSizeF spacing, const QStringList& margins) const;
};

struct DrawingEdge {
  quint32 target = 0;
  QString workpieceId, path, revision;
  QByteArray fileSha256;
  M4d modelInBase = M4d::Identity();
  int index = 0;
  QString type;
  std::optional<double> lengthMm;
  QList<int> faces;
  std::array<std::optional<V3d>, 2> ends; // Native trim endpoints when available.
};

struct DrawingChamferPreview {
  std::shared_ptr<const DrawingEdge> edge;
  DrawingAxis travel, tool;
};

struct StraightEdgeSource {
  CadSource solid;
  NativeChamferEdge edge;
  QString trimError(double setback) const;
};

using EdgePick = std::variant<DrawingEdge, QString>;

struct DrawingDocument {
  const DrawingModel* workpieceModel(quint32 id) const;
  DrawingFaceSelection workpieceFaces(quint32 id) const;
  DrawingFaceSelection face;
  DrawingChamferPreview chamfer;
  std::shared_ptr<const DrawingEdge> edge;
  QMap<quint32, DrawingObject> objects;
  QList<quint32> selected;
  std::optional<DrawingDiagnostics> selectedContacts; // Present while displaying a saved job, including a missing target.
  bool pickingWorkpiece = false; // Refine Object picker takes whole-solid hits.
  bool toolSelected = false; // The displayed end-effector model is selected.
  std::optional<DrawingAxis> axis;
  QHash<QString, std::shared_ptr<const CadLoadResult>> models; // Finished DrawingModel loads, failures included.
};

struct DrawingPose {
  QList<M4d> links;
  M4d tool = M4d::Identity(); // Flange; places the spindle model.
  std::optional<M4d> tcp;
  std::optional<M4d> collet;
  M4d measuringTool = M4d::Identity(); // Places the measuring model.
};

class CadLoadWorker;
class OccViewWindow;
class OccViewport;

class OccController final : public QObject
{
  Q_OBJECT
  Q_PROPERTY(QWindow* viewWindow READ viewWindow NOTIFY viewWindowChanged FINAL)
  Q_PROPERTY(bool ready READ isReady NOTIFY readyChanged FINAL)
  Q_PROPERTY(bool showSpindleTcp READ showSpindleTcp WRITE setShowSpindleTcp NOTIFY showSpindleTcpChanged FINAL)
  Q_PROPERTY(bool showSpindleCollet READ showSpindleCollet WRITE setShowSpindleCollet NOTIFY showSpindleColletChanged FINAL)
  Q_PROPERTY(bool viewportReady READ isViewportReady NOTIFY viewportReadyChanged FINAL)
  Q_PROPERTY(bool loading READ isLoading NOTIFY loadingChanged FINAL)
  Q_PROPERTY(QString errorString READ errorString NOTIFY errorStringChanged FINAL)

public:
  // Retain the selected OCCT runtime directory and the existing QObject lifetime owner.
  explicit OccController(QString occtResources, QObject* parent = nullptr);
  ~OccController() override;
  Q_DISABLE_COPY_MOVE(OccController)

  QWindow* viewWindow() const;
  bool isReady() const;
  bool isViewportReady() const;
  bool isLoading() const { return m_loading; }
  QString errorString() const { return m_error; }
  ViewportOperationResult insertObject(const DrawingObject& object);
  quint64 requestStep(const QString& path);
  NativeXyzDatums nativeXyzDatums(const QString& path);
  void removeObject(quint32 id);
  void setObjectVisible(quint32 id, bool visible);
  void setObjectDiagnostics(quint32 id, const DrawingDiagnostics& diagnostics);
  void setDraftAxis(const std::optional<DrawingAxis>& axis);
  bool showSpindleTcp() const { return m_showSpindleTcp; }
  void setShowSpindleTcp(bool visible);
  bool showSpindleCollet() const { return m_showSpindleCollet; }
  void setShowSpindleCollet(bool visible);
  void setActiveTool(RobotTool tool);
  void setSpindleFrames(const std::optional<M4d>& tcp, const std::optional<M4d>& collet);
  Q_INVOKABLE void setRefineTarget(quint32 objectId);
  Q_INVOKABLE QString showRefineFace(int index, bool reversed, bool picking);
  std::pair<quint32, QString> resolveRefineTarget(const QJsonObject& job) const;
  QString showRefineContacts(const QJsonObject& job, quint32 target);
  RefineContacts refineContacts(const QJsonObject& job, quint32 liveTarget, bool checkNativeXyz = false) const;
  Q_INVOKABLE QVariantMap restoreRefineGrids(const QJsonObject& job, const QJsonArray& planes);
  std::pair<QJsonObject, QString> refineJobDefinition(quint32 target, const QJsonArray& planes) const;
  Q_INVOKABLE QVariantMap updateRefineGrid(QSize counts, QSizeF spacing, const QStringList& margins);
  Q_INVOKABLE void setGridVisibility(bool showAll, const QList<int>& assignedFaces);
  Q_INVOKABLE void setGridSelection(const QList<QPoint>& skipped, QPoint highlighted, bool picking);
  Q_INVOKABLE QString workpieceModelRevision(quint32 objectId) const;
  QString workpieceRevisionError(quint32 id) const { return m_document.workpieceFaces(id).revisionError(); }
  QString workpieceRevisionError(quint32 id, const QString& expected, const QString& changedMessage) const;
  Q_INVOKABLE void setSelectedObjects(const QList<quint32>& ids);
  void setPickingWorkpiece(bool picking) { m_document.pickingWorkpiece = picking; }
  EdgePick pickedEdge(quint32 target);
  QString chamferBindingError(const DrawingEdge& binding) const;
  std::variant<StraightEdgeSource, QString> chamferEdge(const DrawingEdge& binding) const;
  void setChamferPreview(DrawingChamferPreview preview);
  void setSelectedEdge(std::shared_ptr<const DrawingEdge> edge);
  void setToolSelected(bool selected);

  ViewportOperationResult loadRobot(const RobotVisualModel& visuals, const DrawingPose& pose);
  ViewportOperationResult applyRobotTransforms(const DrawingPose& pose);
  Q_INVOKABLE void detachViewWindow(QWindow* window);

signals:
  void workpieceModelsChanged();
  void stepLoaded(quint64 request, const RoboCrap3D::StepImport& result);
  void modelLoadFinished(const QString& path);
  void showSpindleTcpChanged();
  void showSpindleColletChanged();
  void viewWindowChanged();
  void readyChanged();
  void viewportReadyChanged();
  void loadingChanged();
  void errorStringChanged();
  void message(const QString& text, bool error);
  void applicationSelectionRequested(quint32 objectId, bool additive, bool edge);
  void toolSelectionRequested(); // The displayed end-effector model was clicked.
  void deleteSelectionRequested();
  void facePicked(int index, const QString& error);
  void gridPointPicked(QPoint index);
  void gridEditKeyPressed(int key);

private:
  struct CheckedRefineJob {
    QJsonObject definition;
    QString error;
    QHash<int, DrawingGrid> grids;
  };
  CheckedRefineJob checkRefineJob(quint32 target, const QJsonArray& planes, DrawingFaceSelection face) const;
  QString initializeOcct() const;
  void createWindow();
  void onViewWindowDestroyed();
  // The window's current OCCT viewer, or null without a native surface; looked up per call.
  OccViewport* viewport();
  // Re-applies the document selection to that viewer and reports an OCCT failure.
  void applySelection(OccViewport& drawing);
  void finishRobotLoad(quint64 generation);
  // One model path at a time, separate from the robot job, so a model failure never affects the robot.
  void startModelLoad();
  void finishModelLoad();
  void setError(const QString& error);

  const QString m_occtResources;
  std::optional<RobotVisualModel> m_visuals;
  DrawingPose m_pose;
  DrawingDocument m_document;
  RobotTool m_activeTool = RobotTool::Measuring;
  std::shared_ptr<const CadLoadResult> m_shapes;
  std::unique_ptr<CadLoadWorker> m_worker;
  QList<std::pair<QString, quint64>> m_modelQueue; // Request zero loads a deployed BREP once.
  quint64 m_nextRequest = 1;
  std::unique_ptr<CadLoadWorker> m_modelWorker;
  QPointer<OccViewWindow> m_window;
  QString m_error;
  quint64 m_generation = 0;
  bool m_loading = false;
  bool m_shuttingDown = false;
  bool m_occtInitialized = false;
  bool m_showSpindleTcp = true;
  bool m_showSpindleCollet = true;
};

} // namespace RoboCrap3D
