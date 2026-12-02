# Scan BlankHoles and machine one straight External edge in AUT EXT


The operator will scan the mounted BlankHoles workpiece, Reassign the three-plane fit to that instance, and sample one straight External Chamfer. **Start Machining** will run program 3 once. The spindle stays off during approach, runs through Lead-in, cutting and Lead-out, and is commanded off before retreat. Acceptance requires a complete return to HOME and inspection of the finished edge.

Maintain this living ExecPlan under `PLANS.md` and `AGENTS.md`. Paths start at the repository root unless stated otherwise. This revision changes only the plan. Implementation, deployment and physical trials are separate work.

## Progress


- [x] 2026-12-01. M1 accepted. The operator applied the combined Calibration result from 20:19:40. The earlier EG22 Scan demonstrated fit and same-instance Reassign.
- [x] 2026-12-02. Located the pre-M2 reference and compared its PC sources and documented PLC commands with the current integration.
- [ ] M2. Restore the snapshot PLC protocol and Start/Resume behavior, preserving current job ownership and fresh completion.
- [x] 2026-12-02. M3 controller sources retained. The operator saved both fixed contexts in RSI Visual 3.3. Static review found the models, layouts, runtime exports and callers consistent.
- [ ] M3. Verify the restored PC against the retained controller interfaces and identify the versions installed at the cell.
- [x] 2026-12-02. M4 preparation partially evidenced. The 18:51:14 BlankHoles G2 archive contains a sampled job. The saved placement is still measured Rough.
- [ ] M4. Review the mounted route, run Scan and Reassign the accepted fit to the same BlankHoles instance.
- [ ] M5. Generate, preview and sample one straight External edge on the measured Precise placement. Confirm publication and installation.
- [ ] M6. Adapt the spindle exchange to the existing PLC commands, resolve the commissioning issues below, run the reviewed cycle and inspect the edge.

## Surprises & Discoveries


The reference is [the pre-M2 snapshot](../RoboCrap-snapshot-20261201-205036813.zip), relative to this plan. Its repository-root name is `RoboCrap-snapshot-20261201-205036813.zip`. The SHA-256 of the archived `isp/RoboCrapPLC/RoboCrapPLC.isp` is `6de20fc2a56b6d89f0ecf304a51510aaee6877b616e9cb9fe383bb71d657c6af`. The working copy has different bytes. Neither file identifies what is installed.

The snapshot’s `docs/plc_project_snapshot/ISPSoft project.md` shows that `FB_RunSetVar` accepts program numbers 1–4 and `RobotIo` presents the number minus one. `FB_RunWriteIo` accepts masked writes to module 2 and returns its output image. The normal cycle needs no new PLC command or program selection logic.

The current PC expects protocol 3 and PLC fields absent from the snapshot. Two independent PC checks also block the trial. `SceneMachiningPreparation::physicalRouteStatus()` requires an empty `BlankHolesLimits` qualification. `commissionedSpinUp()` requires a workpiece and two file hashes in `settings/chamfer_execution.json`, whose identifiers are empty and whose `spin_up_s` is zero. The timing value for the installed spindle must come from the workplace. Zero is not an established delay.

## Decision Log


2026-12-02, operator. Use the pre-M2 native PLC and version 1 wire protocol. Remove dependencies on PLC motion permission, the watchdog and program qualification. Keep the current robot programs, RSI contexts, shared job format and completion signal. The snapshot supplies the PLC and Start/Resume baseline only.

2026-12-02, operator. Limit the trial to one mounted workpiece and one straight External edge. Use `RUN_PROG` and `WRITE_IO`. Keep Calibration and Scan Resume. Chamfer has no Resume. Internal holes remain offline. Defer the wider implementation review until the first edge has been machined, inspected and accepted.

2026-12-02, plan revision. Use the existing job and execution identifiers to match replies and captures locally. Read completion from X1.1 and spindle commands from the returned Y2 output image. These signals already travel in version 1. Keep the established spin-up setting independent of job hashes. Preserve the separate checks that the sampled source, live bytes and installed table still match.

## Outcomes & Retrospective


The measuring setup, fixed RSI exports and a sampled BlankHoles G2 route are available. Earlier operator-confirmed Debug builds, startup, Rough-placement rejection and offline ISPSoft compilation covered the previous integration. They do not verify the restored PC/PLC pair. No completed BlankHoles Scan, Precise Reassign or accepted cut is established by the available records.

## Context and orientation


AUT EXT is KUKA Automatic External mode. The PC sends a numbered request to the Delta programmable logic controller (PLC). `controller/krl/R1/cell.src` dispatches binary program number (PGNO) 0, 1 or 2 to Calibration, Scan or Chamfer respectively. KRL is the robot programming language. The three programs in `controller/krl/R1/Program/RSI/` clear robot output `$OUT[2]` at entry and set it after normal final HOME. The PLC reads that output at X1.1.

KUKA RobotSensorInterface (RSI) exchanges a request and reply every 4 ms during sensor-guided motion. The PC echoes the controller cycle counter (IPOC) and supplies six relative Cartesian corrections. KRL moves to and from the stream endpoints outside RSI. The PC owns the sampled job and a unique execution ID for each attempt. Installing a table alone cannot start motion.

## Plan of work and milestone acceptance


### M1. Keep the applied measuring setup


`records/2026-12-01_20-19-40_calibration` records program 1 at 1 mm/s, 124 touches, 393 commands and termination at HOME. `settings/probe_calibration.json` identifies that execution as the applied primary. The saved EG22 effective radius for probe orientation group G2 is 1.3675143900367246 mm. `records/2026-12-01_15-42-46_scan` covers the earlier EG22 fit and Reassign. Reuse this evidence while the setup remains current. No repeat Calibration or EG22 route is part of the trial.

### M2. Restore version 1 and the existing AUT EXT sequence


Work from a separate copy of the snapshot’s complete `isp/RoboCrapPLC/` native project. Preserve the working project and its companion files separately. Do not apply the M2 or M6 PLC patches or mix native files from different revisions. Plan no PLC edits for the normal cycle. If an installed discrepancy prevents this cycle, record the specific failing command or output before proposing the smallest change to the pre-M2 project.

Compare these source pairs with the same entries in the ZIP. Restore the relevant operations selectively so later job handling survives.

1. In `src/devices/include/devices/plc/plcmessagemanager.h` and `src/devices/plc/plcmessagemanager.cpp`, restore version `0x01`, the six-byte header, 32-byte response frames and ordinary `SNAPSHOT` request. Decode the seven state bytes in snapshots and I/O change frames in order as X1, Y1, X2, Y2, robot step, program and result. Keep request/reply validation. Remove the additional selection, completion, motion-state and qualification bytes.
2. In `src/devices/include/devices/plc/plcdevice.h` and `src/devices/plc/plcdevice.cpp`, restore ordinary polling, current-I/O tracking, program-state inference and matched `SET_VAR` replies. Remove owner-tagged polls, watchdog renewal, inhibit handling and qualification checks. Retain local attempt matching, PLC capture and the masked spindle writes described in M6. Remove unavailable PLC fields from new rows in `src/application/records/sessionfiles.cpp` without rewriting historical records.
3. In `src/application/scene/proberun.h` and `src/application/scene/proberun.cpp`, restore the snapshot’s readiness, Start, pause and Resume logic. Keep the current typed RSI job, capture and recovery owner. Remove Y1.5, PLC ownership and qualification conditions from readiness, observation, failure and release. Update callers only where they still require those fields or report an inhibit.

**Start.** Require a connected PLC with current inputs, idle start sequence, AUT EXT active, HOME and application running (APPL_RUN) low. Require the matching installed job. Send `SET_VAR/RUN_PROG` with 1 for Calibration, 2 for Scan or 3 for Chamfer. Match the reply and observe the requested program, start sequence and application takeover with the next-program request (PGNO_REQ) low. Permit the matching PC stream only for the acknowledged running attempt.

**Resume.** For an interrupted Calibration or Scan keep the same job, execution and remaining Search distance. Require current AUT EXT, idle sequence, APPL_RUN high, interpreter active (`$PRO_ACT`) low and stop message cleared. Preserve the PLC’s refusal after a mode change. Send `ROBOT_RESUME` and observe the resumed running state. Version 1 reports program 0 for Resume. Keep the original program identity locally even while subsequent frames report 0. Never dispatch Resume for program 3.

**Completion.** Extend the snapshot’s Scan observation to all three programs. Reset the low/high observations on each new Start. Observe X1.1 low for the acknowledged attempt and then high, retaining those observations across a probe Resume. Require high at normal CELL handover with the sequence idle, APPL_RUN low, `$PRO_ACT` and PGNO_REQ high, program finished and HOME. Reject an inherited high, early return or missing transition. Store the observed levels in `ProbeRun::completionEvidence()`. A complete touch count or exhausted stream alone cannot close the attempt successfully.

**Acceptance.** Trace Start and probe Resume against the snapshot and the retained PC attempt. Verify that an ordinary seven-byte state update suffices, a wrong program or stale reply cannot admit the stream, and a HOME return without fresh completion fails. Use the M4 and M6 runs for normal installed evidence. Record probe Resume as unobserved if no interruption occurs.

### M3. Retain the controller and job interfaces


Leave CELL, the current KRL readers and `controller/rsi_config/` unchanged. Programs 1 and 2 select `RSI_ProbeMotion.rsi` with numbered Searches and local contact stop. Program 3 selects `RSI_ChamferMotion.rsi` with operation 3 and touch index 0. Contact is telemetry during machining. Both contexts output zero correction when local Start differs from 1. Keep the common Ethernet schema, operation/index checks and Result/Stop exchange.

Keep `shared_data.txt` in live jobs and archives. Calibration starts with `4;1`, Scan with `4;2`, and External Chamfer with `3` and independent entry and exit staging poses PsIn and PsOut. Preserve the v2 Chamfer reader and `inputs.shared_data_sha256`. Do not restore older filenames or graphs from the ZIP.

**Acceptance.** Compare the installed CELL, KRL, contexts and file location with these sources. Confirm that the PC admits only the matching operation, job and execution. Use the Scan and Chamfer traces to verify context selection and fresh X1.1 completion. No graph regeneration is planned.

### M4. Prepare, scan and Reassign BlankHoles


In `src/application/scene/scenemachiningpreparation.cpp`, remove the empty `BlankHolesLimits` requirement and its separate Resume flag. Keep the existing current-source, mounting, CAD, three-pass G2, 1 mm/s, compensation and controller-capacity checks for Start and Resume. Review clearance for the actual route at the cell. Leave the EG22 rule unchanged.

In Measuring, select the measured Rough instance of `data/workpieces/blankholes/BlankHoles.stp`. Check the mounting and X/Y/Z datum faces against `settings/workpiece_placements.json` and `settings/planar_probe_scans.json`. Preview contacts, overtravel and transfers. Sample the current Scan Path and verify the applied primary and G2 radius. Regenerate and resample if the source changed.

`records/2026-12-02_18-51-14_scan` identifies instance `39becfd0-9611-4138-a4db-a384e89b7134`, G2, 1 mm/s, 26 touches and 85 commands. Its `4;2` file matches the manifest digest. These counts describe that sample only.

**Acceptance.** Run program 2. In `src/application/scene/scenescan.cpp` follow the existing review of ordered contacts and the compensated three-plane fit. After normal completion, explicitly **Reassign**. Verify that `src/application/scene/sceneendgaugeplacement.cpp` saves measured Precise with a new revision and Scan provenance on the same instance. A partial or failed Scan leaves the placement unchanged.

### M5. Sample one straight External Chamfer


Keep the workpiece fixed when changing to the spindle. Verify the cutter, tool centre point, load and clearance. Select one straight External CAD edge on the reassigned instance. Use **Generate**, **Dry Run** and **RSI Sampling**. Reuse `src/application/scene/scenemachining.cpp` and `src/application/scene/scenemachiningpreparation.cpp`. Workpiece-bound machining requires current measured Precise placement throughout.

**Acceptance.** Review PsIn, LeadStart, LeadEnd and PsOut. With idle connected equipment, archive the selected plan and v3 job, publish the same bytes and confirm installation of one matching stream. Keep the job ID, digest and stream entry count. A stale placement, changed tool/path, offline sample or failed installation cannot enable Start.

### M6. Run program 3 once


In `src/application/scene/scenemachiningpreparation.cpp`, replace the workpiece/hash allowlist in `commissionedSpinUp()` with the existing positive finite `spin_up_s` setting in seconds. Record the established value with the sample and recheck it at Start. Keep the live-file digest and current-source checks. Remove the extra confirmation snapshots and `CheckingOn` phase from the PLC, `ProbeRun` and `src/devices/rsi/rsidevice.cpp` and its header. Reuse the existing wait phases, deadlines and recorder.

1. With Y2.0 off, arm capture for the installed job and issue `RUN_PROG` with program 3. CELL selects PGNO 2. KRL moves through PsIn to LeadStart with the spindle off.
2. At the first matching Start-high request with Result 0, send `WRITE_IO` for Y module 2, bit 0 ON. Preserve all other bits. Match the transaction, device, module, returned bit and active attempt. From confirmed ON, wait the established spin-up time. Reply with zero corrections without advancing the stream during both waits.
3. Execute the sampled Lead-in, straight cut and Lead-out in order, including the saved settling entries. Advance the cursor once per successful, timely stream reply.
4. After the final entry at LeadEnd, send the same masked `WRITE_IO` for OFF. Hold zero corrections and Result 0 until the matching reply confirms bit 0 low. Then send Result 1, wait for its fresh echo and issue the Stop edge. KRL clears Start, ends RSI, retreats to PsOut and returns HOME.
5. Require normal RSI exit, confirmed OFF, fresh X1.1 and CELL handover at HOME. Drain both PLC and RSI captures. `src/application/records/sessionrecorder.cpp` checks the complete ordered stream before sealing the execution.

**Acceptance.** In an authorized non-cutting check, observe the command order, elapsed spin-up and unchanged cursor during waits. Check that the PC sees terminal Start low before RSI packets cease. A missing ON confirmation must prevent Lead-in. A missing OFF confirmation must withhold Result 1. Then machine one authorized edge and record the inspected dimensions against the agreed requirement. Y2.0 reports the spindle command only. It measures neither speed nor standstill.

## Open commissioning issues and recovery


**ROBOT_ABORT cannot stop an executing program.** In the pre-M2 `FB_RunSetVar`, `ROBOT_ABORT` cancels a pending start sequence and returns `NOT_ALLOWED` when the sequence is idle. The sequence can already be idle while KRL is moving. PC Stop and RSI Stop cannot be assumed to halt approach or retreat, including after Result 1 has reached KRL. Keep this limitation visible to the operator. No replacement stop architecture is planned.

The pre-M2 `FB_RunShutdown` clears four lamps and leaves Y2.0 unchanged on connection loss. Before motion, verify the existing cell stop and spindle shutdown procedures with the operator, including loss of PC communication. Confirm installed AUT EXT wiring, exclusive X1.1 use, the spindle delay and route clearance. Leave the trial pending if safe stopping or spindle shutdown is unresolved.

On failure, revoke the PC stream, cancel any pending ON and request OFF through `WRITE_IO` if communication permits. Report unconfirmed OFF or unknown motion explicitly. Preserve the failed attempt and recovery marker. Reconcile the actual robot and spindle state before release. Retry an archive write from captured data without repeating the cut. Preserve the working native project, settings and historical records for recovery.

## Concrete steps and evidence


Work from the repository root. Inspect the affected contracts and callers before implementation. Compare the three PC source pairs directly with the ZIP. Review declarations, bodies and callers separately after each logical change. Record file/line findings and physical/nonblank counts by file type under the relevant milestone. Inspect untracked changes separately.

    git status --short
    git diff --stat
    git diff --check

For a separately authorized build, verify the source root, compiler and Qt paths in the existing kit’s CMakeCache.txt. Set `$kitBuild` to that directory and preserve its build mode.

    cmake --build $kitBuild --target RoboCrapDevices robocrap

After an authorized launch, verify disconnected Start refusal and the existing Stop/Release controls for the active attempt. Compilation, launch, deployment, live I/O and motion each require applicable authorization. The plan grants none.

Keep sampled and executed folders distinct. Record the installed versions, workpiece and edge, job and execution IDs, Scan fit and Reassign, spindle setting and inspection result. For the cut retain `session.json`, `machining_completion.json`, `plc.csv`, `rsi.csv` and `rsi_timing.csv` with the sampled plan and shared-file digest. Missing evidence leaves the corresponding acceptance item open.

Revision 2026-12-02. Replaced the previous PLC implementation and qualification requirements throughout with the snapshot protocol and one BlankHoles trial. The existing commands cover program selection and spindle control. The current controller interfaces and fresh completion evidence remain in scope.
