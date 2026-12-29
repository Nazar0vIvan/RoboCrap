#pragma once

#include "statusmessage.h"

#include "scenemodel.h"

class SceneCadPlacement final : public QObject
{
  Q_OBJECT

public:
  explicit SceneCadPlacement(SceneModel* scene);
  quint32 endGaugeId() const { return m_endGaugeId; }
  const SceneCadOwner* mount(quint32 target) const;
  QString reload();
  QString checkCadChange(const SceneCadOwner& value);
  QVariantMap preview(const QUrl& url);
  QString apply();
  void cancel();
  QVariantMap openWorkpiece(quint32 target);
  QVariantMap selectWorkpieceCad(const QUrl& url);
  QString recoverWorkpieceCad(quint32 target, const QUrl& url);
  bool editingWorkpiece() const { return m_workpieceDraft.has_value(); }
  QString restoreOwners();
  ThreePlaneFit fitPlacement(const SceneCadOwner& target, const PlanarObservations& observations) const;
  StatusMessage recordStatus(quint32 target) const;
  QString recordError(quint32 target) const { return recordStatus(target).text; }
  QString commit(quint32 target, SceneCadOwner value, const QString& folder);

signals:
  void invalidated();
  void placementChanged(quint32 target);
  void restoreFailed(const QString& reason);
  void workpieceLocated(quint32 id);
  void workpiecePreviewChanged(const QVariantMap& preview);

private:
  void onRemoved(quint32 id);
  struct Candidate {
    SceneCadOwner mount;
    quint32 target = 0;
    QJsonObject roughInput;
    enum Action { Install, Unchanged, Recover } action = Install;
  };
  struct RoughDraft {
    SceneCadOwner source;
    quint32 target = 0;
    quint64 request = 0;
    QJsonObject roughInput;
    QString inputError;
  };
  QString publish(Candidate candidate, const QString& folder = {});
  std::optional<SceneCadOwner> m_loadingGauge;
  QVariantMap stagePreview(const RoughDraft& draft);
  struct StepRequest {
    quint64 request = 0;
    quint32 target = 0;
    int revision = 0;
    QString candidatePath;
  };
  void finishRestore(StepRequest pending, const RoboCrap3D::StepImport& imported);
  void onStepLoaded(quint64 request, const RoboCrap3D::StepImport& imported);
  std::optional<RoughDraft> m_workpieceDraft;
  QJsonObject m_waitingGaugeInput;
  StepRequest m_restoring;
  QString changedCad(const QString& section);
  QString restore();
  NativeXyzDatums m_datums;
  std::optional<Candidate> m_draft;
  SceneModel* m_scene;
  quint32 m_endGaugeId = 0;
  QString m_gaugeError;
};
