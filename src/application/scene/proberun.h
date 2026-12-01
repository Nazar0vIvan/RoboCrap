#pragma once

#include "statusmessage.h"

#include "records/sessionfiles.h"
#include "trajectories/probecalibrationfit.h"

#include <QObject>
#include <QTimer>
#include <memory>

class DeviceRunner;
class SessionRecorder;

// GUI-thread owner of one physical probe attempt, including final capture and failed-job recovery.
class ProbeRun final : public QObject
{
  Q_OBJECT

public:
  ProbeRun();
  static const QString MarkerPath;
  void attachDevices(DeviceRunner* plc, DeviceRunner* rsi);
  void attachRecorder(SessionRecorder* recorder);
  bool active() const { return m_phase != Phase::Idle; }
  bool scan() const { return active() && m_kind == SessionKind::Scan; }
  bool running() const { return active() && !m_id.isEmpty(); }
  bool hardwareBusy(bool requireRsiFeedback) const;
  bool plcReady() const;
  bool rsiConnected() const;
  bool installed(const QString& id) const;
  bool canResume() const;
  StatusMessage interruptionStatus() const;
  QString interruption() const { return interruptionStatus().text; }
  const QString& error() const { return m_error; }
  const QString& statusError() const { return m_error.isEmpty() ? m_resumeError : m_error; }
  const QVector<ProbeTouchDetection>& detections() const { return m_detections; }
  QJsonObject scanEvidence() const;
  void open(const std::shared_ptr<const ProbeTouchMotion>& motion, int touchCount);
  void start(const QString& preflightError = {});
  void resume();
  void fail(const QString& reason);
  void recordTouch(const QString& id, const QUuid& attempt, const ProbeTouchDetection& detection);

signals:
  void changed();
  void availabilityChanged();
  void scanPermission(const QString& id, const QUuid& attempt, bool paused = false);
  void diagnostic(const QString& reason);
  void finalizeMeasurements(const ProbeTouchMotion& motion);
  void released(SessionKind kind);
  void calibrationFailed(const QString& error);

private:
  enum class Phase { Idle, Requested, Starting, Running, Paused, Resuming, ResumeStarting, Closing, Recovering };
  enum class Command { None, Start, Resume };
  void close();
  void release();
  void observePlc(const QVariantHash& values);
  void observeIo(const QVariantHash& values);
  void observeReply(Command command, const QVariant& reply);
  void onPlcSocket();
  void onRsiState();
  void onSearchFailure(const QString& id, const QUuid& attempt, const QString& reason);
  void onCommandTimeout();
  void finishRecord(const QString& id, const QString& error);
  QJsonObject completionEvidence() const;
  void captureClosed(const QString& id);

  DeviceRunner* m_plc = nullptr;
  DeviceRunner* m_rsi = nullptr;
  SessionRecorder* m_recorder = nullptr;
  Phase m_phase = Phase::Idle;
  Command m_pending = Command::None;
  SessionKind m_kind = SessionKind::Calibration;
  QString m_id;
  QUuid m_attempt;
  QString m_error; // First terminal failure; kept for the result dialog after release.
  QString m_resumeError;
  std::shared_ptr<const ProbeTouchMotion> m_motion;
  int m_touchCount = 0;
  QVector<ProbeTouchDetection> m_detections;
  QTimer m_deadline;
  int m_acknowledgedProgram = -1; // PLC JobPgno: 1/2 on Start, 0 for Resume.
  bool m_low = false;
  bool m_high = false;
  bool m_terminated = false; // Evidence at closure; recovery feedback never rewrites it.
  QJsonObject m_terminal;
};
