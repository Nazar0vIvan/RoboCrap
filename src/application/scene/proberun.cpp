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
          {"spindle_command", data.value("y2").toList().value(0).toBool()},
          {"robot_step", data.value("robotStep").toInt()}, {"robot_program", data.value("robotProgram").toInt()},
          {"robot_result", data.value("robotResult").toInt()}, {"program_state", data.value("robotProgramState").toInt()}};
}

const QString MarkerPath = QStringLiteral(ROBOCRAP_SETTINGS_DIR "/scan_in_progress");

} // namespace

ProbeRun::ProbeRun()
{
  m_deadline.setSingleShot(true);
  m_deadline.setInterval(41000); // PLC start sequence plus two snapshots.
  connect(&m_deadline, &QTimer::timeout, this, &ProbeRun::onCommandTimeout);
  QFile marker(MarkerPath);
  if (marker.exists()) {
    m_phase = Phase::Recovering;
    m_attempt.kind = SessionKind::TestLin; // An unreadable marker cannot prove a recoverable probe run.
    if (marker.open(QIODevice::ReadOnly)) {
      const auto bytes = marker.readAll().trimmed();
      const auto fields = QJsonDocument::fromJson(bytes).object();
      const int selected = fields.value("operation").toInt();
      if (selected >= 1 && selected <= 3) {
        m_attempt = {static_cast<SessionKind>(selected), fields.value("job_id").toString(),
                     QUuid(fields.value("execution_uuid").toString())};
        if (m_attempt.jobId.isEmpty() || m_attempt.executionId.isNull()) m_attempt.kind = SessionKind::TestLin;
      } else if (bytes.startsWith("calibration_") || bytes.startsWith("scan_")) {
        m_attempt.kind = bytes.startsWith("scan_") ? SessionKind::Scan : SessionKind::Calibration;
      }
    }
    m_error = tr("Previous robot program awaits recovery.");
  }
}

void ProbeRun::attachDevices(DeviceRunner* plc, DeviceRunner* rsi)
{
  Q_ASSERT(plc && !m_plc && plc->thread() == thread());
  m_plc = plc;
  m_rsi = rsi;
  if (rsi) {
    connect(rsi, &DeviceRunner::dataUpdated, this, &ProbeRun::observeRsi);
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

bool ProbeRun::controllerIdle() const
{
  return m_plc && m_plc->isConnected() && m_plc->data()->value("plcIoCurrent").toBool()
      && !m_plc->data()->value("y2").toList().value(0).toBool()
      && !hardwareBusy(true);
}

bool ProbeRun::plcReady() const
{
  if (!m_plc || !m_plc->isConnected() || !m_plc->data()->value("plcIoCurrent").toBool()) return false;
  const QVariantList x1 = m_plc->data()->value(QStringLiteral("x1")).toList();
  if (!m_recorder || !m_recorder->armedJob()) return false;
  const int program = static_cast<int>(m_recorder->armedJob()->kind);
  if (program < 1 || program > 3) return false;
  return !m_plc->data()->value("y2").toList().value(0).toBool()
      && m_plc->data()->value(QStringLiteral("robotStep")).toInt() == 0 && x1.value(X1AutExt).toBool()
      && x1.value(X1InHome).toBool() && !x1.value(X1ApplRun).toBool();
}

bool ProbeRun::rsiConnected() const
{
  return m_rsi && m_rsi->isConnected();
}

bool ProbeRun::installed(const ProbeAttempt& table) const
{
  const auto* held = m_recorder ? m_recorder->armedJob() : nullptr;
  if (active() && (!held || held->jobId != table.jobId || held->kind != table.kind || m_attempt.kind != table.kind)) return false;
  return rsiConnected() && !table.jobId.isEmpty() && m_rsi->data()->value("rsiDiagnosticId").toString() == table.jobId
      && m_rsi->data()->value("rsiOperation").toInt() == static_cast<int>(table.kind);
}

bool ProbeRun::canResume() const
{
  if (!m_attempt.numbered() || m_phase != Phase::Paused || !m_plc || !m_plc->isConnected() || !installed(m_attempt)) return false;
  const auto& data = *m_plc->data();
  const auto x1 = data.value("x1").toList();
  return data.value("plcIoCurrent").toBool() && data.value("robotProgramState").toInt() == ProgramInterrupted
      && data.value("robotProgram").toInt() == m_expectedProgram
      && data.value("robotStep").toInt() == 0 && x1.value(X1AutExt).toBool() && x1.value(X1PeriRdy).toBool()
      && x1.value(X1ApplRun).toBool() && !x1.value(X1ProAct).toBool() && !x1.value(X1StopMess).toBool();
}

StatusMessage ProbeRun::interruptionStatus() const
{
  if (m_phase == Phase::Resuming || m_phase == Phase::ResumeStarting) return {tr("Resuming…")};
  if (m_phase != Phase::Paused) return {};
  const auto x1 = m_plc->data()->value("x1").toList();
  const QString state = x1.value(X1StopMess).toBool() ? tr("Interrupted · acknowledge the message on the smartPAD")
      : tr("Interrupted · press Resume");
  if (!m_resumeError.isEmpty()) return {m_resumeError + QStringLiteral(" · ") + state, Status::Error};
  return {state, Status::Guidance};
}

bool ProbeRun::open(const std::shared_ptr<const ProbeTouchMotion>& motion, int touchCount)
{
  if (active() || !m_recorder || !m_recorder->armedJob() || !m_plc) return false;
  const bool machining = m_recorder->armedJob()->kind == SessionKind::Chamfer;
  if (machining ? (motion || touchCount != 0) : (!motion || touchCount <= 0)) return false;
  const auto attempt = m_recorder->openAttempt();
  if (!attempt) return false;
  m_attempt = *attempt;
  m_motion = motion;
  m_touchCount = touchCount;
  m_phase = Phase::Requested;
  m_pending = Command::None;
  m_error.clear();
  m_resumeError.clear();
  m_detections.clear();
  m_expectedProgram = -1;
  m_low = false;
  m_high = false;
  m_terminated = false;
  m_machiningPhase = MachiningRunPhase::Approach;
  m_spindleOn = false;
  m_spindleOffConfirmed = false;
  m_terminal = probePlcState(*m_plc->data());
  const QJsonObject marker{{"operation", program()}, {"job_id", m_attempt.jobId},
                           {"execution_uuid", m_attempt.executionId.toString(QUuid::WithoutBraces)}};
  if (const auto error = saveJobFile(MarkerPath, QJsonDocument(marker).toJson(QJsonDocument::Compact)); !error.isEmpty()) {
    m_terminated = true;
    fail(error);
    return false;
  }
  if (machining) {
    m_deadline.start(2000);
    emit changed();
  }
  return true;
}

void ProbeRun::start(const QString& preflightError)
{
  if (m_phase != Phase::Requested || m_pending != Command::None) return;
  QString error = preflightError;
  if (error.isEmpty() && (!plcReady() || !installed(m_attempt)))
    error = tr("Program %1 requires a ready PLC and the matching installed RSI job.").arg(program());
  if (!error.isEmpty()) {
    m_terminated = true; // No program request was sent.
    fail(error);
    return;
  }
  m_phase = Phase::AwaitingStart;
  m_pending = Command::Start;
  m_deadline.start(41000);
  m_plc->invoke(QStringLiteral("runRobotProgram"), {{"program", program()}, {"executionId", m_attempt.executionId}, {"jobId", m_attempt.jobId},
                {"plcCommandStamp", m_plc->data()->value("plcCommandStamp")}});
  emit changed();
}

void ProbeRun::resume()
{
  if (!canResume()) return;
  m_resumeError.clear();
  m_phase = Phase::Resuming;
  m_pending = Command::Resume;
  m_deadline.start();
  m_plc->invoke(QStringLiteral("resumeRobot"), {{"program", program()}, {"executionId", m_attempt.executionId}, {"jobId", m_attempt.jobId},
                {"plcCommandStamp", m_plc->data()->value("plcCommandStamp")}});
  emit changed();
}

void ProbeRun::recordTouch(const QString& id, const QUuid& attempt, const ProbeTouchDetection& detection)
{
  if (!m_attempt.numbered() || !m_motion || id != m_attempt.jobId || attempt != m_attempt.executionId) return;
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
      m_terminated = true; // A matched refusal or a request refused before transmission.
      fail(tr("PLC refused robot program %1.").arg(program()));
      return;
    }
    m_deadline.stop();
    m_phase = Phase::Paused;
    m_resumeError = tr("PLC refused Resume. Check the stop acknowledgement.");
    emit changed();
  } else if (command == Command::Resume) {
    m_expectedProgram = 0;
  }
}

void ProbeRun::observePlc(const QVariantHash& values)
{
  if (active()) {
    const bool matches = values.value("executionId").toUuid() == m_attempt.executionId
        && values.value("jobId").toString() == m_attempt.jobId;
    if (matches && machining() && values.contains("spindleReply")) {
      const bool on = values.value("spindleOn").toBool();
      const bool confirmed = values.value("spindleReply").toBool();
      if (m_pending == Command::Abort) {
        if (!on) m_spindleOffConfirmed = confirmed;
        emit changed();
      } else if (m_phase == Phase::Running) {
        m_terminal = probePlcState(*m_plc->data());
        if (m_pending != (on ? Command::SpindleOn : Command::SpindleOff) || !confirmed) {
          fail(tr("PLC did not confirm spindle %1.").arg(on ? "ON" : "OFF"));
          return;
        }
        m_pending = Command::None;
        m_spindleOn = on;
        m_spindleOffConfirmed = !on;
        m_rsi->invoke(QStringLiteral("confirmSpindle"), {{"executionId", m_attempt.executionId}, {"jobId", m_attempt.jobId}, {"on", on}});
      }
    } else if (!m_terminated && values.contains("plcIoCurrent") && !values.value("plcIoCurrent").toBool()) {
      fail(tr("PLC feedback is stale during program %1.").arg(program()));
    } else if (matches && values.contains("programStartReply") && values.value("startProgram").toInt() == program())
      observeReply(Command::Start, values.value("programStartReply"));
    else if (matches && values.contains("resumeReply")) observeReply(Command::Resume, values.value("resumeReply"));
    else if (matches && values.contains("abortReply")) observeReply(Command::Abort, values.value("abortReply"));
    else if (machining() && m_phase != Phase::Closing && m_phase != Phase::Recovering && values.contains("y2")
             && m_pending != Command::SpindleOn && m_pending != Command::SpindleOff
             && values.value("y2").toList().value(0).toBool() != m_spindleOn) {
      m_terminal = probePlcState(*m_plc->data());
      fail(tr("Spindle command changed outside its acknowledged transition."));
    } else if (m_plc->isConnected() && values.value("plcIoCurrent").toBool()
             && values.value("x1").toList().size() == 8 && values.contains("robotStep")) observeIo(values);
  }
  emit availabilityChanged();
}

void ProbeRun::observeIo(const QVariantHash& values)
{
  if (m_phase == Phase::Recovering) {
    if (m_attempt.numbered() && m_pending == Command::None && !hardwareBusy(true)) release();
    return;
  }
  if (m_phase == Phase::Closing || m_phase == Phase::Requested) return;
  const auto x1 = values.value("x1").toList();
  const int step = values.value("robotStep").toInt();
  const int sequenceProgram = values.value("robotProgram").toInt();
  const int result = values.value("robotResult").toInt();
  const int state = m_plc->data()->value("robotProgramState").toInt();
  const bool applicationActive = x1.at(X1ApplRun).toBool();
  const bool programActive = x1.at(X1ProAct).toBool();
  const bool stopped = !programActive || x1.at(X1StopMess).toBool();
  const bool cellRequestsProgram = x1.at(5).toBool();
  const int selected = program();
  m_terminal = probePlcState(*m_plc->data());
  if ((applicationActive || m_expectedProgram >= 0) && !x1.at(X1PeriRdy).toBool()) {
    fail(tr("Drives not ready ($PERI_RDY off). Recover in T1 and return CELL to HOME."));
    return;
  }
  if (!x1.at(X1AutExt).toBool()) {
    fail(tr("AUT EXT was left during program %1.").arg(selected));
    return;
  }

  if (step > 3 || result >= StartResultNames.size()) {
    fail(tr("Unknown PLC sequence step %1 or result %2.").arg(step).arg(result));
    return;
  }
  if (machining() && applicationActive && stopped) {
    fail(tr("Machining interrupted."));
    return;
  }
  const bool resuming = m_phase == Phase::Resuming || m_phase == Phase::ResumeStarting;
  if (m_expectedProgram < 0) {
    if (sequenceProgram != selected) {
      if (m_phase == Phase::Starting || step != 0 || applicationActive) fail(tr("The PLC selected a different robot program."));
      return;
    }
    if (step != 0) m_phase = Phase::Starting;
    if (m_pending != Command::None) return;
    const bool starting = m_phase == Phase::Starting;
    if (starting && (result >= StartResultResumed || (step == 0 && !applicationActive))) {
      fail(tr("Program %1 did not start: %2.").arg(selected).arg(StartResultNames.value(result, QString::number(result))));
      return;
    }
    if (!starting || !applicationActive || cellRequestsProgram || (!programActive && state != ProgramInterrupted)) return;
    m_expectedProgram = selected;
    m_phase = stopped ? Phase::Paused : Phase::Running;
    m_deadline.stop();
    emit motionPermission(m_attempt, m_phase == Phase::Paused);
    emit changed();
  } else if (sequenceProgram != m_expectedProgram && !(resuming && sequenceProgram == 0)) {
    fail(tr("The PLC selected a different robot program."));
    return;
  }

  if (applicationActive && !x1.at(1).toBool()) m_low = true;
  if (m_low && x1.at(1).toBool()) m_high = true;
  if (!applicationActive) {
    if (stopped || step != 0 || m_phase != Phase::Running || !x1.at(X1InHome).toBool())
      fail(tr("APPL_RUN lost outside normal CELL handover. Recover in T1 and return CELL to HOME."));
    else if (m_pending != Command::None) fail(tr("CELL returned with a robot command still pending."));
    else if (!m_high || !x1.at(1).toBool())
      fail(tr("CELL returned without fresh PLC completion evidence."));
    else if (machining() && (!m_spindleOffConfirmed || m_spindleOn || m_machiningPhase != MachiningRunPhase::Retreat))
      fail(tr("CELL returned without confirmed spindle OFF and normal RSI exit."));
    // P00 clears APPL_RUN before raising PGNO_REQ. Only the latter confirms Finished.
    else if (!cellRequestsProgram) return;
    else if (state != ProgramFinished) fail(tr("CELL requested a program without confirming completion."));
    else {
      m_terminated = true;
      close();
    }
    return;
  }

  if (stopped && m_phase == Phase::Running) {
    m_phase = Phase::Paused;
    emit motionPermission(m_attempt, true);
    emit changed();
  } else if (resuming && sequenceProgram == 0) {
    if (step != 0) m_phase = Phase::ResumeStarting;
    if (m_pending != Command::None) return;
    if (m_phase == Phase::ResumeStarting && result == StartResultResumed
        && state == ProgramRunning && !stopped && !cellRequestsProgram) {
      m_phase = Phase::Running;
      m_deadline.stop();
      emit motionPermission(m_attempt);
      emit changed();
    } else if (m_phase == Phase::ResumeStarting && step == 0 && result != StartResultResumed) {
      m_phase = Phase::Paused;
      m_deadline.stop();
      m_resumeError = tr("Resume failed: %1.").arg(StartResultNames.value(result, QString::number(result)));
      emit changed();
    }
  } else if (!stopped && m_phase == Phase::Paused) {
    fail(tr("Probe program continued without its acknowledged Resume."));
  }
}

void ProbeRun::onPlcSocket()
{
  if (active() && !m_plc->isConnected()) {
    m_pending = Command::None; // The disconnected device retires its queue.
    fail(tr("PLC disconnected during program %1.").arg(program()));
  }
  emit availabilityChanged();
}

QString ProbeRun::machiningStatus() const
{
  if (!machining()) return {};
  if (recoveringMachining()) {
    if (const auto blocker = machiningRecoveryBlocker(); !blocker.isEmpty()) return blocker;
    return tr("Previous machining job awaits release. Press Release job.");
  }
  if (!m_error.isEmpty() && !m_terminated && !m_spindleOffConfirmed) return tr("Spindle OFF unconfirmed. %1").arg(m_error);
  if (!m_error.isEmpty()) return tr("Machining recovery · %1").arg(m_error);
  if (m_phase == Phase::Closing) return tr("Closing machining capture.");
  return tr("Machining · %1 · PC Stop cannot halt running KRL.").arg(QString::fromLatin1(machiningRunPhaseName(m_machiningPhase)));
}

QString ProbeRun::machiningRecoveryBlocker() const
{
  if (m_pending != Command::None) return tr("Waiting for the pending PLC command.");
  if (!m_plc || !m_plc->isConnected() || !m_plc->data()->value("plcIoCurrent").toBool())
    return tr("Waiting for current PLC feedback.");
  const auto& data = *m_plc->data();
  const auto x1 = data.value("x1").toList();
  const auto y2 = data.value("y2").toList();
  if (x1.size() != 8 || y2.isEmpty()) return tr("PLC I/O feedback is incomplete.");
  if (y2.first().toBool()) return tr("Spindle command Y2.0 is ON.");
  if (!rsiConnected() || m_rsi->data()->value("rsiState").toString().isEmpty()) return tr("Waiting for RSI feedback.");
  if (!x1.at(X1AutExt).toBool()) return tr("Select AUT EXT to release the machining job.");
  if (hardwareBusy(true)) return tr("Waiting for the PLC program, start sequence and RSI to be idle.");
  if (!x1.at(X1InHome).toBool()) return tr("Waiting for the robot to reach HOME.");
  if (running() && !m_recorder->acquisitionDrained(m_attempt.executionId)) return tr("Waiting for PLC and RSI acquisition to finish.");
  return {};
}

void ProbeRun::recoverMachining()
{
  if (canRecoverMachining()) release();
}

void ProbeRun::observeRsi(const QVariantHash& values)
{
  if (machining() && m_phase == Phase::Requested && m_pending == Command::None && values.contains("machiningCaptureArmed")
      && values.value("executionId").toUuid() == m_attempt.executionId && values.value("jobId").toString() == m_attempt.jobId) {
    if (values.value("machiningCaptureArmed").toBool()) emit machiningCaptureArmed();
    else start(tr("ControlIO did not arm this machining execution."));
  }
  if (machining() && m_phase == Phase::Running && values.contains("machiningPhase")
      && values.value("executionId").toUuid() == m_attempt.executionId && values.value("jobId").toString() == m_attempt.jobId) {
    m_machiningPhase = static_cast<MachiningRunPhase>(values.value("machiningPhase").toInt());
    const bool on = m_machiningPhase == MachiningRunPhase::WaitingOn;
    if (on || m_machiningPhase == MachiningRunPhase::WaitingOff) {
      if (m_pending != Command::None || m_spindleOn == on || m_spindleOffConfirmed) {
        fail(tr("Unexpected spindle command order."));
        return;
      }
      m_pending = on ? Command::SpindleOn : Command::SpindleOff;
      m_plc->invoke(QStringLiteral("commandSpindle"), {{"on", on}, {"jobId", m_attempt.jobId}, {"executionId", m_attempt.executionId},
                    {"plcCommandStamp", m_plc->data()->value("plcCommandStamp")}});
    }
    emit changed();
  }
  onRsiState();
}

void ProbeRun::onRsiState()
{
  if (running() && !installed(m_attempt))
    fail(tr("RSI connection or installed job was lost during program %1.").arg(program()));
  emit availabilityChanged();
}

void ProbeRun::onSearchFailure(const QString& id, const QUuid& attempt, const QString& reason)
{
  if (id == m_attempt.jobId && attempt == m_attempt.executionId) fail(reason);
}

void ProbeRun::onCommandTimeout()
{
  if (machining() && m_phase == Phase::Requested && m_pending == Command::None)
    start(tr("Machining capture acknowledgement timed out."));
  else fail(tr("The PLC did not confirm the robot command."));
}

void ProbeRun::close()
{
  m_phase = Phase::Closing;
  m_deadline.stop();
  emit motionPermission({m_attempt.kind, {}, m_attempt.executionId});
  m_recorder->closeAttempt(m_error);
  emit changed();
}

void ProbeRun::fail(const QString& reason)
{
  if (!running() || m_phase == Phase::Recovering || reason.isEmpty() || !m_error.isEmpty()) return;
  m_error = reason;
  if (m_phase == Phase::Requested) m_terminated = true;
  if (!m_terminated) {
    m_error += tr(" Robot motion unknown. PC Stop cannot halt running KRL. Use the cell stop.");
    m_spindleOffConfirmed = false;
    if (m_plc && m_plc->isConnected()) {
      m_pending = Command::Abort;
      m_plc->invoke(QStringLiteral("abortRobot"), {{"jobId", m_attempt.jobId}, {"executionId", m_attempt.executionId}});
    }
  }
  if (m_phase != Phase::Closing) close();
  else {
    m_recorder->failProbe(reason);
    emit changed();
  }
  if (scan()) emit diagnostic(m_error);
}

QJsonObject ProbeRun::completionEvidence() const
{
  return {{"program", program()}, {"acknowledged", m_expectedProgram >= 0}, {"terminated", m_expectedProgram >= 0 && m_terminated},
          {"observed_low", m_low}, {"observed_high_after_low", m_high},
          {"terminal_plc", m_terminal}, {"error", m_error}};
}

void ProbeRun::finishRecord(const QString& id, const QString& error)
{
  if (m_phase != Phase::Closing || id != m_attempt.jobId) return;
  if (machining()) {
    fail(error);
    auto evidence = completionEvidence();
    evidence.insert("spindle_off_confirmed", m_spindleOffConfirmed);
    evidence.insert("phase", QString::fromLatin1(machiningRunPhaseName(m_machiningPhase)));
    m_recorder->addFile({"machining_completion.json", QJsonDocument(evidence).toJson()});
    return;
  }
  const auto motion = std::move(m_motion); // Seal touch admission before notifying result observers.
  fail(error);
  emit finalizeMeasurements(*motion);
  if (!scan()) m_recorder->addFile({"calibration_completion.json", QJsonDocument(completionEvidence()).toJson()});
}

void ProbeRun::captureClosed(const QString& id)
{
  if (m_phase != Phase::Closing || id != m_attempt.jobId) return;
  const QString calibrationError = m_attempt.kind == SessionKind::Calibration ? m_error : QString{};
  m_phase = Phase::Recovering;
  if (m_terminated && m_pending == Command::None && m_error.isEmpty()) release();
  if (recoveringMachining()) emit changed();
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
  if (m_terminal.isEmpty()) m_error.clear(); // Recovery of a marker from the previous process.
  m_phase = Phase::Idle;
  const auto kind = m_attempt.kind;
  m_attempt = {};
  emit released(kind);
  emit changed();
}
