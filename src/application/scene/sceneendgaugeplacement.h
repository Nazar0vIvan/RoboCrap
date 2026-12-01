#pragma once

#include "statusmessage.h"

#include "scenemodel.h"

class SceneCalibration;

class SceneEndGaugePlacement final : public QObject
{
  Q_OBJECT

public:
  static const QString StorePath;
  explicit SceneEndGaugePlacement(SceneModel* scene);
  quint32 objectId() const { return m_endGaugeId; }
  const SceneWorkpiece* mount(quint32 target) const;
  QString reload();
  QVariantMap preview(const QUrl& url);
  QString apply();
  void cancel();
  QVariantMap openWorkpiece(quint32 target);
  QVariantMap selectWorkpieceCad(const QUrl& url);
  bool editingExternal() const { return m_external.has_value(); }
  void restoreExternal();
  static QString removeExternal(const SceneWorkpiece& mount);
  ThreePlaneFit fitPlacement(const SceneWorkpiece& target, const EndGaugeObservations& observations) const;
  StatusMessage recordStatus(quint32 target) const;
  QString recordError(quint32 target) const { return recordStatus(target).text; }
  QString commit(quint32 target, const QJsonObject& document, const SceneCalibration& calibration);

signals:
  void invalidated();
  void workpieceLocated(quint32 id);
  void workpiecePreviewChanged(const QVariantMap& preview);

private:
  void onRemoved(quint32 id);
  struct Candidate {
    SceneWorkpiece mount;
    QJsonObject previous; // Expected disk record when applying this draft.
    QVariantList planes;
    double radiusMm = 0.0;
  };
  struct RoughDraft {
    SceneWorkpiece source;
    quint32 target = 0;
    quint64 request = 0;
    QJsonObject observations;
    QString roughFile;
    QString inputError;
  };
  SceneWorkpiece gaugeSource() const;
  std::variant<Candidate, QString> locate(QJsonObject record, SceneWorkpiece source) const;
  QString publish(const Candidate& candidate, bool save, quint32 target);
  QVariantMap stagePreview(const RoughDraft& draft);
  void finishRestore(quint32 target, const RoboCrap3D::StepImport& imported);
  void onStepLoaded(quint64 request, const RoboCrap3D::StepImport& imported);
  std::optional<RoughDraft> m_external;
  QHash<quint64, quint32> m_restoring;
  QString restore();
  NativeXyzDatums m_datums;
  QJsonObject m_record;
  std::optional<Candidate> m_draft;
  SceneModel* m_scene;
  quint32 m_endGaugeId = 0;
  QString m_gaugeError;
};
