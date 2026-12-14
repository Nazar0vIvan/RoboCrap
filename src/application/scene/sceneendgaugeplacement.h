#pragma once

#include "statusmessage.h"

#include "scenemodel.h"

class SceneEndGaugePlacement final : public QObject
{
  Q_OBJECT

public:
  explicit SceneEndGaugePlacement(SceneModel* scene);
  quint32 objectId() const { return m_endGaugeId; }
  const SceneWorkpiece* mount(quint32 target) const;
  QString reload();
  QString checkCadChange(const SceneWorkpiece& value);
  QVariantMap preview(const QUrl& url);
  QString apply();
  void cancel();
  QVariantMap openWorkpiece(quint32 target);
  QVariantMap selectWorkpieceCad(const QUrl& url);
  bool editingExternal() const { return m_external.has_value(); }
  QString restoreOwners();
  ThreePlaneFit fitPlacement(const SceneWorkpiece& target, const EndGaugeObservations& observations) const;
  StatusMessage recordStatus(quint32 target) const;
  QString recordError(quint32 target) const { return recordStatus(target).text; }
  QString commit(quint32 target, SceneWorkpiece value, const QString& folder);

signals:
  void invalidated();
  void placementChanged(quint32 target);
  void restoreFailed(const QString& reason);
  void workpieceLocated(quint32 id);
  void workpiecePreviewChanged(const QVariantMap& preview);

private:
  void onRemoved(quint32 id);
  struct Candidate {
    SceneWorkpiece mount;
    quint32 target = 0;
    QJsonObject roughInput;
    bool unchanged = false;
  };
  struct RoughDraft {
    SceneWorkpiece source;
    quint32 target = 0;
    quint64 request = 0;
    QJsonObject roughInput;
    QString inputError;
  };
  QString publish(Candidate candidate, const QString& folder = {});
  std::optional<SceneWorkpiece> m_loadingGauge;
  QVariantMap stagePreview(const RoughDraft& draft);
  void finishRestore(quint32 target, const RoboCrap3D::StepImport& imported);
  void onStepLoaded(quint64 request, const RoboCrap3D::StepImport& imported);
  std::optional<RoughDraft> m_external;
  QJsonObject m_waitingGaugeInput;
  std::pair<quint64, quint32> m_restoring{}; // Request and original scene ID.
  QString changedCad(const QString& section);
  QString restore();
  NativeXyzDatums m_datums;
  std::optional<Candidate> m_draft;
  SceneModel* m_scene;
  quint32 m_endGaugeId = 0;
  QString m_gaugeError;
};
