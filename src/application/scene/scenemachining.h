#pragma once

#include "statusmessage.h"

#include "scenemodel.h"
#include "sceneendeffectors.h"
#include "sceneplayback.h"
#include "viewport/occcontroller.h"
#include <QFileSystemWatcher>
#include <QTimer>
#include <future>

class SceneCadPlacement;
class WorkspaceController;

class SceneMachining : public QObject
{
  Q_OBJECT
  Q_PROPERTY(SceneMachiningSettings settings READ settings WRITE setSettings NOTIFY settingsChanged FINAL)
  Q_PROPERTY(quint32 inputId READ inputId WRITE setInputId NOTIFY inputChanged FINAL)
  Q_PROPERTY(QString cadEdgeLabel READ cadEdgeLabel NOTIFY inputChanged FINAL)
  Q_PROPERTY(bool hasCadEdge READ hasCadEdge NOTIFY inputChanged FINAL)
  Q_PROPERTY(bool hasGenerationInput READ hasGenerationInput NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(bool canGenerate READ canGenerate NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(QString unavailableReason READ unavailableReason NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(StatusMessage availabilityStatus READ availabilityStatus NOTIFY availabilityChanged FINAL)
  Q_PROPERTY(QString error READ error NOTIFY errorChanged FINAL)
  Q_PROPERTY(bool calculating READ calculating NOTIFY calculatingChanged FINAL)
public:
  SceneMachining(SceneModel* scene, SceneEndEffectors* effectors, ScenePlayback* playback);
  void attachPlacement(const SceneCadPlacement& placement, WorkspaceController* workspace);
  SceneMachiningSettings settings() const { return m_settings; }
  void setSettings(const SceneMachiningSettings& settings);
  quint32 inputId() const { return m_inputId; }
  void setInputId(quint32 id);
  void setInput(quint32 id, std::shared_ptr<const RoboCrap3D::DrawingEdge> edge);
  QString cadEdgeLabel() const;
  bool hasCadEdge() const { return bool(m_edge); }
  bool hasGenerationInput() const;
  Q_INVOKABLE bool openEditor();
  Q_INVOKABLE void closeEditor();
  bool canGenerate() const { return unavailableReason().isEmpty(); }
  StatusMessage availabilityStatus() const;
  QString unavailableReason() const { return availabilityStatus().text; }
  QString error() const { return m_error; }
  Q_INVOKABLE void generate();
  bool calculating() const { return m_calculationTimer.isActive(); }
  // Stops the playback only while a machining path owns it.
  void stopDryRun();
  // The saved machining path of scene object id, or null.
  const SceneMachiningPath* machiningPath(quint32 id) const;
  void updateCompatibility(SceneObject* object);
  QString compatibilityError(const SceneMachiningData& data) const;

signals:
  void draftAxisChanged(const std::optional<RoboCrap3D::DrawingAxis>& axis);
  void settingsChanged();
  void inputChanged();
  void availabilityChanged();
  void errorChanged();
  void machiningPathAccepted(quint32 objectId);
  void calculatingChanged();

private:
  std::optional<ChamferPathParameters> sourceParameters() const;
  QString admitEdge();
  void synchronizeDraftAxis();
  void updateEdgePreview();
  QString coverageError(const ChamferPath& path) const;
  bool ownsPlayback() const;
  void applyRobotModel();
  void robotSetupChanged();
  void refreshCompatibility();
  void updateSourceWatches();
  QString placementError(quint32 target) const;
  QString edgeSourceError(const RoboCrap3D::DrawingEdge& edge, const QJsonObject& placement) const;
  QString calculationError() const;
  void onObjectAdded(SceneObject* object);
  void onObjectRemoved(quint32 id);
  void setError(const QString& error);
  void finishCalculation();
  QString acceptCalculation(ChamferMotionResult result);

  SceneModel* m_scene;
  SceneEndEffectors* m_effectors;
  ScenePlayback* m_playback;
  QPointer<const SceneCadPlacement> m_placement;
  WorkspaceController* m_workspace = nullptr;
  QFileSystemWatcher m_sourceWatches;
  SceneMachiningSettings m_settings;
  std::optional<SceneMachiningSettings> m_originalSettings;
  quint64 m_revision = 0;
  quint32 m_inputId = 0;
  quint32 m_pathId = 0;
  std::shared_ptr<const RoboCrap3D::DrawingEdge> m_edge, m_calculationEdge;
  std::optional<RoboCrap3D::ChamferEdgeSource> m_admitted;
  QString m_draftSourceError;
  QJsonObject m_calculationPlacement;
  QString m_error;
  QString m_calculationError;
  QTimer m_calculationTimer;
  std::future<ChamferMotionResult> m_calculation;
  quint32 m_calculationInputId = 0;
  quint64 m_calculationRevision = 0;
  quint64 m_submittedAction = 0;
};
