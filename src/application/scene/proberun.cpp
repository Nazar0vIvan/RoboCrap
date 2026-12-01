#include "proberun.h"

#include "devices/devicerunner.h"
#include "records/sessionrecorder.h"

#include <QDebug>
#include <QFile>
#include <QJsonDocument>
#include <utility>

namespace {

// PlcDevice state values (src/devices/plc/plcdevice.cpp): robotProgramState and robotResult.
constexpr int ProgramRunning = 1;
constexpr int ProgramFinished = 2;
constexpr int ProgramInterrupted = 3;
constexpr int StartResultResumed = 2;
// PLC inputs X1.n: KUKA Automatic External outputs (docs/hardware context/HARDWARE_SETUP.md).
constexpr int X1AutExt = 0; // $I_O_ACTCONF
constexpr int X1PeriRdy = 2; // drives on; an EMERGENCY STOP drops it, the smartPAD STOP key does not
constexpr int X1StopMess = 3;
constexpr int X1ProAct = 4;
constexpr int X1ApplRun = 6;
constexpr int X1InHome = 7;
// robotResult names of the PLC's E_RRESULT.
const QStringList StartResultNames{QStringLiteral("-"), QStringLiteral("STARTED"), QStringLiteral("RESUMED"),
                                   QStringLiteral("TIMEOUT"), QStringLiteral("ABORTED"), QStringLiteral("AUT EXT LOST")};

QJsonObject probePlcState(const QQmlPropertyMap& data)
{
  return {{"x1", QJsonArray::fromVariantList(data.value("x1").toList())},
          {"robot_step", data.value("robotStep").toInt()}, {"robot_program", data.value("robotProgram").toInt()},
          {"robot_result", data.value("robotResult").toInt()}, {"program_state", data.value("robotProgramState").toInt()}};
}

} // namespace

const QString ProbeRun::MarkerPath = QStringLiteral(ROBOCRAP_SETTINGS_DIR "/scan_in_progress");

ProbeRun::ProbeRun()
{
  m_deadline.setSingleShot(true);
  m_deadline.setInterval(41000); // PLC start sequence plus two snapshots.
  connect(&m_deadline, &QTimer::timeout, this, &ProbeRun::onCommandTimeout);
  QFile marker(MarkerPath);
  if (marker.exists()) {
    m_phase = Phase::Recovering;
    m_kind = marker.open(QIODevice::ReadOnly) && marker.readLine().startsWith("calibration_")
        ? SessionKind::Calibration : SessionKind::Scan;
    m_error = tr("Previous probe run awaits idle PLC and RSI feedback.");
  }
}

void ProbeRun::attachDevices(DeviceRunner* plc, DeviceRunner* rsi)
{
  Q_ASSERT(plc && !m_plc && plc->thread() == thread());
  m_plc = plc;
  m_rsi = rsi;
  if (rsi) {
    connect(rsi, &DeviceRunner::dataUpdated, this, &ProbeRun::onRsiState);
    connect(rsi, &DeviceRunner::socketStateChanged, this, &ProbeRun::onRsiState);
  }
  connect(plc, &DeviceRunner::dataUpdated, this, &ProbeRun::observePlc);
  connect(plc, &DeviceRunner::socketStateChanged, this, &ProbeRun::onPlcSocket);
  emit availabilityChanged();
}

void ProbeRun::attachRecorder(SessionRecorder* recorder)
{
  m_recorder = recorder;
  connect(recorder, &SessionRecorder::probeTouch, this, &ProbeRun::recordTouch);
  connect(recorder, &SessionRecorder::scanSearchFailed, this, &ProbeRun::onSearchFailure);
  connect(recorder, &SessionRecorder::probeClosing, this, &ProbeRun::finishRecord);
  connect(recorder, &SessionRecorder::probeClosed, this, &ProbeRun::captureClosed);
}

bool ProbeRun::hardwareBusy(bool requireRsiFeedback) const
{
  if (m_plc && m_plc->isConnected()) {
    const auto& data = *m_plc->data();
    const int program = data.value("robotProgramState").toInt();
    const auto x1 = data.value("x1").toList();
    if (data.value("robotStep").toInt() != 0 || x1.value(X1ApplRun).toBool()
        || (!x1.value(X1AutExt).toBool() && x1.value(X1ProAct).toBool())
        || program == ProgramRunning || program == ProgramInterrupted) return true;
  }
  if (!rsiConnected()) return requireRsiFeedback;
  const auto state = m_rsi->data()->value("rsiState").toString();
  return state.isEmpty() ? requireRsiFeedback : state != QStringLiteral("idle");
}

// The PLC's own Run checks (FB_RunSetVar): step IDLE, AUT EXT, $IN_HOME, APPL_RUN off.
bool ProbeRun::plcReady() const
{
  if (!m_plc || !m_plc->isConnected() || !m_plc->data()->value("plcIoCurrent").toBool()) return false;
  const QVariantList x1 = m_plc->data()->value(QStringLiteral("x1")).toList();
  return m_plc->data()->value(QStringLiteral("robotStep")).toInt() == 0 && x1.value(X1AutExt).toBool()
      && x1.value(X1InHome).toBool() && !x1.value(X1ApplRun).toBool();
}

bool ProbeRun::rsiConnected() const
{
  return m_rsi && m_rsi->isConnected();
}

bool ProbeRun::installed(const QString& id) const
{
  return rsiConnected() && m_rsi->data()->value("rsiDiagnosticId").toString() == id;
}

bool ProbeRun::canResume() const
{
  if (m_phase != Phase::Paused || !m_plc || !m_plc->isConnected() || !installed(m_id)
      || !m_recorder->armedJob() || m_recorder->armedJob()->jobId != m_id) return false;
  const auto& data = *m_plc->data();
  const auto x1 = data.value("x1").toList();
  return data.value("plcIoCurrent").toBool() && data.value("robotProgramState").toInt() == ProgramInterrupted
      && data.value("robotStep").toInt() == 0 && x1.value(X1AutExt).toBool()
      && x1.value(X1ApplRun).toBool() && !x1.value(X1ProAct).toBool() && !x1.value(X1StopMess).toBool();
}

StatusMessage ProbeRun::interruptionStatus() const
{
  if (m_phase == Phase::Resuming || m_phase == Phase::ResumeStarting) return {tr("Resuming…")};
  if (m_phase != Phase::Paused) return {};
  const auto x1 = m_plc->data()->value("x1").toList();
  const bool emergencyStop = !x1.value(X1PeriRdy).toBool();
  const QString state = emergencyStop ? tr("E-STOP · switch to T1 to end the run")
      : !x1.value(X1ApplRun).toBool() ? tr("Interrupted · switch to T1 to end the run")
      : x1.value(X1StopMess).toBool() ? tr("Interrupted · acknowledge the message on the smartPAD")
      : tr("Interrupted · press Resume");
  if (!m_resumeError.isEmpty()) return {m_resumeError + QStringLiteral(" · ") + state, Status::Error};
  return {state, emergencyStop ? Status::Error : Status::Guidance};
}

void ProbeRun::open(const std::shared_ptr<const ProbeTouchMotion>& motion, int touchCount)
{
  Q_ASSERT(!active() && motion && m_recorder->armedJob());
  const auto& job = *m_recorder->armedJob();
  m_kind = job.kind;
  m_id = job.jobId;
  m_motion = motion;
  m_touchCount = touchCount;
  m_phase = Phase::Requested;
  m_pending = Command::None;
  m_error.clear();
  m_resumeError.clear();
  m_detections.clear();
  m_acknowledgedProgram = -1;
  m_low = m_high = m_terminated = false;
  m_terminal = probePlcState(*m_plc->data());
  m_recorder->openCalibration();
  m_attempt = m_recorder->sessionAttempt().executionId;
}

void ProbeRun::start(const QString& preflightError)
{
  if (m_phase != Phase::Requested) return;
  if (!preflightError.isEmpty()) {
    m_terminated = true; // No program request was sent.
    fail(preflightError);
    return;
  }
  m_pending = Command::Start;
  m_deadline.start();
  m_plc->invoke(QStringLiteral("runRobotProgram"), {{"program", scan() ? 2 : 1}});
  emit changed();
}

void ProbeRun::resume()
{
  m_resumeError.clear();
  m_phase = Phase::Resuming;
  m_pending = Command::Resume;
  m_deadline.start();
  m_plc->invoke(QStringLiteral("resumeRobot"));
  emit changed();
}

void ProbeRun::recordTouch(const QString& id, const QUuid& attempt, const ProbeTouchDetection& detection)
{
  if (!m_motion || id != m_id || attempt != m_attempt) return;
  m_detections.append(detection);
  const int touch = detection.touch;
  if (touch != m_detections.size() || touch > m_touchCount || !detection.joints.allFinite())
    fail(tr("Invalid probe detection %1 at row %2.").arg(touch).arg(m_detections.size()));
  else if (detection.phase != SearchPhase::Cruise)
    fail(tr("Touch %1 at IPOC %2 occurred during %3. A full-feed interval is required.")
             .arg(touch).arg(detection.ipoc).arg(QString::fromLatin1(searchPhaseName(detection.phase))));
  emit changed();
}

void ProbeRun::observeReply(Command command, const QVariant& reply)
{
  if (m_pending != command) return;
  m_pending = Command::None;
  if (m_phase == Phase::Closing || m_phase == Phase::Recovering) return;
  if (!reply.isValid()) {
    fail(tr("PLC command outcome is unknown. Controller recovery is required."));
  } else if (!reply.toBool()) {
    if (command == Command::Start) {
      fail(scan() ? tr("PLC refused scan program 2.") : tr("PLC refused calibration program 1."));
      return;
    }
    m_deadline.stop();
    m_phase = Phase::Paused;
    m_resumeError = tr("PLC refused Resume. Check the stop acknowledgement.");
    emit changed();
  }
}

void ProbeRun::observePlc(const QVariantHash& values)
{
  if (active()) {
    const auto startReply = values.constFind(scan() ? QStringLiteral("scanStartReply") : QStringLiteral("calibrationStartReply"));
    if (startReply != values.cend()) observeReply(Command::Start, startReply.value());
    else if (values.contains("resumeReply")) observeReply(Command::Resume, values.value("resumeReply"));
    else if (m_plc->isConnected() && values.value("plcIoCurrent").toBool()
             && values.value("x1").toList().size() == 8 && values.contains("robotStep")) observeIo(values);
  }
  emit availabilityChanged();
}

void ProbeRun::observeIo(const QVariantHash& values)
{
  if (m_phase == Phase::Recovering) {
    if (m_pending == Command::None && !hardwareBusy(true)) release();
    return;
  }
  if (m_phase == Phase::Closing) return;
  const auto x1 = values.value("x1").toList();
  const int step = values.value("robotStep").toInt();
  const int program = values.value("robotProgram").toInt();
  const int result = values.value("robotResult").toInt();
  const int state = m_plc->data()->value("robotProgramState").toInt();
  const bool applicationActive = x1.at(X1ApplRun).toBool();
  const bool programActive = x1.at(X1ProAct).toBool();
  const bool cellRequestsProgram = x1.at(5).toBool();
  const int selected = scan() ? 2 : 1;
  m_terminal = probePlcState(*m_plc->data());
  if (!x1.at(X1AutExt).toBool()) {
    fail(scan() ? tr("AUT EXT was left during the scan.") : tr("AUT EXT was left during the calibration run."));
    return;
  }

  const bool resuming = m_phase == Phase::Resuming || m_phase == Phase::ResumeStarting;
  if (m_acknowledgedProgram < 0) {
    if (program != selected) {
      if (step != 0 || applicationActive) fail(tr("The PLC selected a different probe program."));
      return;
    }
    if (step != 0) m_phase = Phase::Starting;
    if (m_pending != Command::None) return;
    const bool starting = m_phase == Phase::Starting;
    if (starting && (result > StartResultResumed || (step == 0 && !applicationActive))) {
      fail(tr("Program %1 did not start: %2.").arg(selected).arg(StartResultNames.value(result, QString::number(result))));
      return;
    }
    if (!starting || !applicationActive || cellRequestsProgram || (!programActive && state != ProgramInterrupted)) return;
    m_acknowledgedProgram = program;
    m_phase = state == ProgramInterrupted ? Phase::Paused : Phase::Running;
    m_deadline.stop();
    emit scanPermission(m_id, m_attempt, m_phase == Phase::Paused);
    emit changed();
  } else if (program != m_acknowledgedProgram && !(resuming && program == 0)) {
    fail(tr("The PLC selected a different probe program."));
    return;
  }

  if (scan() && applicationActive && !x1.at(1).toBool()) m_low = true;
  if (m_low && x1.at(1).toBool()) m_high = true;
  if (!applicationActive && programActive && cellRequestsProgram && step == 0) {
    m_terminated = true;
    if (m_pending != Command::None) fail(tr("CELL returned with a probe command still pending."));
    else if (m_phase != Phase::Running || !x1.at(X1InHome).toBool() || state != ProgramFinished)
      fail(tr("CELL returned without a running probe program finishing at HOME."));
    else if (scan() && (!m_low || !m_high || !x1.at(1).toBool()))
      fail(tr("CELL returned without the scan completion signal."));
    else close();
    return;
  }

  if (state == ProgramInterrupted && m_phase == Phase::Running) {
    m_phase = Phase::Paused;
    emit scanPermission(m_id, m_attempt, true);
    emit changed();
  } else if (resuming && program == 0) {
    if (step != 0) m_phase = Phase::ResumeStarting;
    if (m_pending != Command::None) return;
    m_acknowledgedProgram = program;
    if (m_phase == Phase::ResumeStarting && result == StartResultResumed
        && state == ProgramRunning && applicationActive && programActive && !cellRequestsProgram) {
      m_phase = Phase::Running;
      m_deadline.stop();
      emit scanPermission(m_id, m_attempt);
      emit changed();
    } else if (m_phase == Phase::ResumeStarting && step == 0 && result != StartResultResumed) {
      m_phase = Phase::Paused;
      m_deadline.stop();
      m_resumeError = tr("Resume failed: %1.").arg(StartResultNames.value(result, QString::number(result)));
      emit changed();
    }
  } else if (state == ProgramRunning && m_phase == Phase::Paused) {
    fail(tr("Probe program continued without its acknowledged Resume."));
  }
}

void ProbeRun::onPlcSocket()
{
  if (active() && !m_plc->isConnected()) {
    m_pending = Command::None; // The disconnected device retires its queue.
    fail(scan() ? tr("PLC disconnected during the scan.") : tr("PLC disconnected during the calibration run."));
  }
  emit availabilityChanged();
}

void ProbeRun::onRsiState()
{
  if (running() && !installed(m_id))
    fail(scan() ? tr("Scan RSI connection or installed job was lost.") : tr("Calibration RSI connection or installed job was lost."));
  emit availabilityChanged();
}

void ProbeRun::onSearchFailure(const QString& id, const QUuid& attempt, const QString& reason)
{
  if (id == m_id && attempt == m_attempt) fail(reason);
}

void ProbeRun::onCommandTimeout()
{
  fail(tr("The PLC did not confirm the probe command."));
}

void ProbeRun::close()
{
  m_phase = Phase::Closing;
  m_deadline.stop();
  emit scanPermission({}, m_attempt);
  m_recorder->closeCalibration(m_error);
  emit changed();
}

void ProbeRun::fail(const QString& reason)
{
  if (!running() || m_phase == Phase::Recovering || reason.isEmpty() || !m_error.isEmpty()) return;
  m_error = reason;
  if (m_phase != Phase::Closing) close();
  else {
    m_recorder->failProbe(reason);
    emit changed();
  }
  if (scan()) emit diagnostic(reason);
}

QJsonObject ProbeRun::completionEvidence() const
{
  return {{"acknowledged", m_acknowledgedProgram >= 0}, {"terminated", m_terminated},
          {"terminal_plc", m_terminal}, {"error", m_error}};
}

QJsonObject ProbeRun::scanEvidence() const
{
  auto evidence = completionEvidence();
  evidence.insert("observed_low", m_low);
  evidence.insert("observed_high_after_low", m_high);
  return evidence;
}

void ProbeRun::finishRecord(const QString& id, const QString& error)
{
  if (m_phase != Phase::Closing || id != m_id || !m_motion) return;
  const auto motion = std::move(m_motion); // Seal touch admission before notifying result observers.
  fail(error);
  emit finalizeMeasurements(*motion);
  if (!scan()) m_recorder->addFile({"calibration_completion.json", QJsonDocument(completionEvidence()).toJson()});
}

void ProbeRun::captureClosed(const QString& id)
{
  if (m_phase != Phase::Closing || id != m_id) return;
  const QString calibrationError = scan() ? QString{} : m_error;
  m_phase = Phase::Recovering;
  if (m_terminated && m_pending == Command::None && m_error.isEmpty()) release();
  if (!calibrationError.isEmpty()) {
    qInfo().noquote() << "Probe calibration run:" << calibrationError;
    emit calibrationFailed(calibrationError);
  }
}

void ProbeRun::release()
{
  if (QFile::exists(MarkerPath) && !QFile::remove(MarkerPath)) {
    emit diagnostic(tr("Cannot release %1.").arg(MarkerPath));
    return;
  }
  if (m_id.isEmpty()) m_error.clear(); // The previous process's marker has now been recovered.
  m_phase = Phase::Idle;
  m_id.clear();
  emit released(m_kind);
  emit changed();
}
