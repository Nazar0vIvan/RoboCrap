# Scan BlankHoles and machine one straight External edge in AUT EXT


The operator will scan the mounted BlankHoles workpiece, Reassign the three-plane fit to that instance, and sample one straight External Chamfer. **Start Machining** will run program 3 once. The spindle stays off during approach, runs through Lead-in, cutting and Lead-out, and is commanded off before retreat. Acceptance requires a complete return to HOME and inspection of the finished edge.

Maintain this living ExecPlan under `PLANS.md` and `AGENTS.md`. Paths start at the repository root unless stated otherwise. Source implementation and installed acceptance are tracked separately.

## Progress


- [x] 2026-12-01. M1 accepted. The operator applied the combined Calibration result from 20:19:40. The earlier EG22 Scan demonstrated fit and same-instance Reassign.
- [x] 2026-12-02. Located the pre-M2 reference and compared its PC sources and documented PLC commands with the current integration.
- [x] 2026-12-02. M2 source implementation and static review. Restored version 1, Start, probe Resume and local X1.1 evidence.
- [x] 2026-12-03. The operator confirmed M2 offline acceptance of the restored version 1 integration.
- [x] 2026-12-03. Implemented F1–F3 and statically reviewed the separate PLC copy and PC stop handling.
- [ ] Accept the F1 copy in ISPSoft Offline and verify F1–F3 on the installed cell under separate authorization.
- [ ] M2 installed acceptance during M4 and M6. Probe Resume remains unobserved.
- [x] 2026-12-02. M3 controller sources retained. The operator saved both fixed contexts in RSI Visual 3.3. Static review found the models, layouts, runtime exports and callers consistent.
- [x] 2026-12-03. ChatGPT completed the M3 source compatibility review of the restored PC against the retained CELL, KRL readers, RSI contexts and shared job formats.
- [ ] M3. Identify installed versions and verify context selection and fresh X1.1 completion during M4 and M6.
- [x] 2026-12-02. M4 preparation partially evidenced. The 18:51:14 BlankHoles G2 archive contains a sampled job. The saved placement is still measured Rough.
- [x] 2026-12-03. M4 software implemented and statically reviewed. BlankHoles Start and Resume use the same route checks.
- [x] 2026-12-03. The operator confirmed M4 offline acceptance.
- [ ] M4. Review the mounted route, run Scan and Reassign the accepted fit to the same BlankHoles instance.
- [ ] M5. Generate, preview and sample one straight External edge on the measured Precise placement. Confirm publication and installation.
- [x] 2026-12-02. M6 protocol change. Confirm both spindle commands from matched WRITE_IO replies.
- [x] 2026-12-03. M6 software implemented and statically reviewed. Spindle timing is independent of the workpiece and job digests.
- [ ] M6. Verify that the selected Lead-in provides enough acceleration time before first possible material contact, resolve the commissioning issues below, run the reviewed cycle and inspect the edge.

## Surprises & Discoveries


The reference is [the pre-M2 snapshot](../RoboCrap-snapshot-20261201-205036813.zip), relative to this plan. Its repository-root name is `RoboCrap-snapshot-20261201-205036813.zip`. The SHA-256 of the archived `isp/RoboCrapPLC/RoboCrapPLC.isp` is `6de20fc2a56b6d89f0ecf304a51510aaee6877b616e9cb9fe383bb71d657c6af`. The working copy has different bytes. Neither file identifies what is installed.

Extract the entire archived `isp/RoboCrapPLC/` into a separate directory. From the repository root, export that copy to a new sibling workspace as described in [isp/ISPSoft.md](../isp/ISPSoft.md). The following paths are relative to the export's `src/`. Each named function block is in `FunctionBlocks/<name>/<name>.st`.

    python.exe isp/ispsoft.py export "<copy>/isp/RoboCrapPLC" "<workspace>"

`Programs/PCHandler/PCHandler.st`, `FB_CmdMonitor` and `FB_WriteTxHeader` specify 32-byte replies and version 1. `FB_RunSnapShot` and `FB_IOMonitor` send the same seven state bytes in payloads of nine and eight bytes respectively. `FB_RunSetVar` accepts programs 1–4, sets JobPgno to 0 on Resume and refuses abort at idle. `Programs/RobotIo/RobotIo.st`, `Programs/RobotHandler/Transitions/` and `DUT/E_RSTEP.st` and `DUT/E_RRESULT.st` define the sequence, program minus one on the PGNO outputs, mode-change refusal and result codes.

`FB_RunWriteIo` and `FB_WriteModuleIoMask` return the applied image. For module 2, AND 254 clears bit 0 and OR 1 sets it for ON. OR 0 leaves it cleared for OFF. The other seven bits survive. `FB_IOMonitor` can suppress the corresponding change event. In the archived baseline, `Programs/onLostConnection/LD-Networks.txt` calls `FB_RunShutdown`, which leaves the spindle output unchanged.

In the 2026-12-03 implementation the supplied spindle delay was zero. Sampling could archive and install an eligible External job, but Start required a positive delay and fresh Sampling.

## Decision Log


2026-12-02, operator. Use the pre-M2 native PLC and version 1 wire protocol. Remove dependencies on PLC motion permission, the watchdog and program qualification. Keep the current robot programs, RSI contexts, shared job format and completion signal. The snapshot supplies the PLC and Start/Resume baseline only.

2026-12-02, operator. Limit the trial to one mounted workpiece and one straight External edge. Use `RUN_PROG` and `WRITE_IO`. Keep Calibration and Scan Resume. Chamfer has no Resume. Internal holes remain offline. Defer the wider implementation review until the first edge has been machined, inspected and accepted.

2026-12-02, plan revision. Use the existing job and execution identifiers to match replies and captures locally. Read completion from X1.1 and spindle commands from the returned Y2 output image. These signals already travel in version 1. Keep the established spin-up setting independent of job hashes. Preserve the separate checks that the sampled source, live bytes and installed table still match.

2026-12-02, implementation. Keep the local dispatch stamp for Start, Resume and ON. Send zero wire flags. An OFF request can proceed with stale inputs. A failure retires queued commands, requests OFF for an active Chamfer before ROBOT_ABORT and requires fresh inputs for recovery. An idle abort refusal leaves the PLC connection available.

## Outcomes & Retrospective


The operator accepted M2 and M4 offline. M3 source review and M6 software implementation are complete. Installed versions, BlankHoles Scan, Precise Reassign, spindle timing and the cut still need cell evidence.

## Context and orientation


AUT EXT is KUKA Automatic External mode. The PC sends a numbered request to the Delta programmable logic controller (PLC). `controller/krl/R1/cell.src` dispatches binary program number (PGNO) 0, 1 or 2 to Calibration, Scan or Chamfer respectively. KRL is the robot programming language. The three programs in `controller/krl/R1/Program/RSI/` clear robot output `$OUT[2]` at entry and set it after normal final HOME. The PLC reads that output at X1.1.

KUKA RobotSensorInterface (RSI) exchanges a request and reply every 4 ms during sensor-guided motion. The PC echoes the controller cycle counter (IPOC) and supplies six relative Cartesian corrections. KRL moves to and from the stream endpoints outside RSI. The PC owns the sampled job and a unique execution ID for each attempt. Installing a table alone cannot start motion.

## Plan of work and milestone acceptance


### M1. Keep the applied measuring setup


`records/2026-12-01_20-19-40_calibration` records program 1 at 1 mm/s, 124 touches, 393 commands and termination at HOME. `settings/probe_calibration.json` identifies that execution as the applied primary. The saved EG22 effective radius for probe orientation group G2 is 1.3675143900367246 mm. `records/2026-12-01_15-42-46_scan` covers the earlier EG22 fit and Reassign. Reuse this evidence while the setup remains current. No repeat Calibration or EG22 route is part of the trial.

### M2. Restore version 1 and the existing AUT EXT sequence


Work from a separate copy of the snapshot’s complete `isp/RoboCrapPLC/` native project. Preserve the working project and its companion files separately. Do not apply the M2 or M6 PLC patches or mix native files from different revisions. Use `isp/RoboCrapPLC-F1/RoboCrapPLC.isp` for offline acceptance. The normally closed TCP_CONNECTED contact calls `FB_RunShutdown` every disconnected scan. It clears Y2.0, the four lamps and the receive byte count `Rx[0]` before reopening a closed socket. `PCHandler` inhibits disconnected grants and drops unsent replies. `FB_CmdMonitor` reads the header and payload only on a connected grant with a nonzero count. Clearing that count cancels even a request waiting for the transmit buffer. Inspect these four POUs in ISPSoft Offline, compile with Ctrl+F7 and save the copy. The bridge preserves the old compilation cache.

Compare these source pairs with the same entries in the ZIP. Restore the relevant operations selectively so later job handling survives.

1. In `src/devices/include/devices/plc/plcmessagemanager.h` and `src/devices/plc/plcmessagemanager.cpp`, restore version `0x01`, the six-byte header, 32-byte response frames and ordinary `SNAPSHOT` request. Decode the seven state bytes in snapshots and I/O change frames in order as X1, Y1, X2, Y2, robot step, program and result. Keep request/reply validation. Remove the additional selection, completion, motion-state and qualification bytes.
2. In `src/devices/include/devices/plc/plcdevice.h` and `src/devices/plc/plcdevice.cpp`, restore ordinary polling, current-I/O tracking, program-state inference and matched `SET_VAR` replies. Remove owner-tagged polls, watchdog renewal, inhibit handling and qualification checks. Retain local attempt matching, PLC capture and the masked spindle writes described in M6. Remove unavailable PLC fields from new rows in `src/application/records/sessionfiles.cpp` without rewriting historical records.
3. In `src/application/scene/proberun.h` and `src/application/scene/proberun.cpp`, restore the snapshot’s readiness, Start, pause and Resume logic. Keep the current typed RSI job, capture and recovery owner. Remove Y1.5, PLC ownership and qualification conditions from readiness, observation, failure and release. Update callers only where they still require those fields or report an inhibit.

**Start.** Require a connected PLC with current inputs, idle start sequence, AUT EXT active, HOME and application running (APPL_RUN) low. Require the matching installed job. Send `SET_VAR/RUN_PROG` with 1 for Calibration, 2 for Scan or 3 for Chamfer. Match the reply and observe the requested program, start sequence and application takeover with the next-program request (PGNO_REQ) low. Permit the matching PC stream only for the acknowledged running attempt.

**Resume.** For an interrupted Calibration or Scan keep the same job, execution and remaining Search distance. From takeover, `$STOPMESS` high or `$PRO_ACT` low pauses corrections while APPL_RUN and `$PERI_RDY` stay high. Repeated stop frames keep the pause. Require drives ready, current AUT EXT, idle sequence, APPL_RUN high, interpreter active (`$PRO_ACT`) low and stop message cleared. Preserve the PLC’s refusal after a mode change. Send `ROBOT_RESUME` and require the matched acknowledgement, a non-idle Resume step, RESUMED and running feedback with drives ready and `$STOPMESS` clear before restoring corrections. Version 1 reports program 0 for Resume. Keep the original program identity locally even while subsequent frames report 0. Never dispatch Resume for program 3.

**Completion.** Extend the snapshot’s Scan observation to all three programs. Reset the low/high observations on each new Start. Observe X1.1 low for the acknowledged attempt and then high, retaining those observations across a probe Resume. Require high at normal CELL handover with the sequence idle, APPL_RUN low, `$PRO_ACT` and PGNO_REQ high, program finished and HOME. Require drives ready and no stop message. P00 (`controller/snapshots/2026-11-14/R1/TP/p00.src:148–187`) clears APPL_RUN before raising PGNO_REQ. Wait with both low only if all other handover checks except Finished pass. Recheck every condition on the final frame. Reject an inherited high, early return or missing transition. Store the observed levels in `ProbeRun::completionEvidence()`. A complete touch count or exhausted stream alone cannot close the attempt successfully.

**Acceptance.** Trace Start and probe Resume against the snapshot and the retained PC attempt. Verify that an ordinary seven-byte state update suffices, a wrong program or stale reply cannot admit the stream, and a HOME return without fresh completion fails. Use the M4 and M6 runs for normal installed evidence. Record probe Resume as unobserved if no interruption occurs. Check drive preparation before takeover, drive loss at takeover, repeated stop with `$PRO_ACT` high, unrequested continuation and Resume with a stop still present. Verify failure on stale feedback and on a stop coinciding with handover. Check both direct and two-frame CELL return.

**F1–F3 review, 2026-12-03.** `proberun.h:37–38,54,66–67` retains value results, input-only feedback and the existing permission signal. `proberun.cpp:143,283,317–399` fixes the missing drive gate, stale probe feedback and stop precedence. Drive loss takes priority even if AUT EXT drops in the same frame. `scenemachiningpreparation.cpp:273,783–794`, `main.cpp:122–123` and `rsidevice.cpp:284–303` retain the same attempt and blocking permission update. No added signatures, fields, helpers or ownership changes. One C++ file grew from 553/512 to 557/516 physical/nonblank lines to distinguish a valid intermediate handover from application loss without duplicating final checks. Four PLC sources changed from 136/124 to 135/125. Bridge status reported the native input unchanged and build reported source CRC32 `844E6734`. The separate native kit adds 14 files. Six Markdown files changed from 1,571/1,353 to 1,578/1,358. QML, build inputs and tooling are unchanged.

**Source review, 2026-12-02.** Compared the six PC files with the ZIP and exported 115 native source files. No PLC edits, patch application, build, launch or hardware checks. The native project in the working tree remains separate and unchanged. Installed acceptance is open.

Declarations in `plcdevice.h:26–42` drop the four unavailable fields and replace inhibit/service with one abort invocation. `proberun.h:61–92` separates capture arming from Start and retains two observations because a single PLC image cannot establish a transition. The existing attempt owns the original program. No new class, output parameter or four-argument signature was needed.

Body review found that a WRITE_IO image could reach the dashboard without updating the logged image. `plcdevice.cpp:375–405,493–502` now matches the transaction and endpoint before publishing and logging the image and confirming the requested bit. `proberun.cpp:267–297` matches both local IDs and freezes the latest output at failure. A recovery reply cannot resume RSI. In `proberun.cpp:308–393` a different program fails, program 0 persists after acknowledged Resume, and an inherited high at HOME fails without a low in this application.

Caller review found that the pre-dispatch capture wait shared the Start phase. `proberun.cpp:209,309` excludes pre-dispatch feedback. `scenemachiningpreparation.cpp:383` and its header at line 80 no longer claim PLC qualification or a physical stop. `rsidevice.cpp:579–625` holds the cursor until spin-up expires and withholds Result 1 until confirmed OFF. `sessionfiles.cpp:25,163` retains raw X1.1. No outstanding signature, result-channel or ownership violations found in the changes.

Physical/nonblank lines across 11 C++ files including headers and callers fell from 4,388/3,969 to 4,312/3,901. Nine documentation files including this plan changed from 2,102/1,770 to 2,124/1,782. Documentation growth records the decoded sources, decisions and review. No QML, build inputs, tooling or assets changed.

### M3. Retain the controller and job interfaces


Leave CELL, the current KRL readers and `controller/rsi_config/` unchanged. Programs 1 and 2 select `RSI_ProbeMotion.rsi` with numbered Searches and local contact stop. Program 3 selects `RSI_ChamferMotion.rsi` with operation 3 and touch index 0. Contact is telemetry during machining. Both contexts output zero correction when local Start differs from 1. Keep the common Ethernet schema, operation/index checks and Result/Stop exchange.

Keep `shared_data.txt` in live jobs and archives. Calibration starts with `4;1`, Scan with `4;2`, and External Chamfer with `3` and independent entry and exit staging poses PsIn and PsOut. Preserve the v2 Chamfer reader and `inputs.shared_data_sha256`. Do not restore older filenames or graphs from the ZIP.

**Acceptance.** Compare the installed CELL, KRL, contexts and file location with these sources. Confirm that the PC admits only the matching operation, job and execution. Use the Scan and Chamfer traces to verify context selection and fresh X1.1 completion. No graph regeneration is planned.

### M4. Prepare, scan and Reassign BlankHoles


**Software review, 2026-12-03.** In `src/application/scene/scenemachiningpreparation.cpp`, deleted the private `BlankHolesLimits` type, its route checker and separate Resume flag (previously lines 42–91 and 902–907). The declaration in `scenemachiningpreparation.h:176` still returns `StatusMessage` by value. The body at lines 809–857 checks the selected job, measured mounting, STEP and topology digests, three G2 passes at 1 mm/s, applied EG22 G2 compensation and installed table. The built-in EG22 rule is unchanged. Resume and Start at lines 787–806 and 864–892 recheck the source and live bytes. Sampling enforces the 600-command limit in `src/trajectories/probe/probersistream.cpp:20,44`. No new signatures, state, output channels or ownership changes were needed.

Physical/nonblank lines fell from 1,037/968 to 980/913 in one C++ file. Three Markdown files grew from 990/875 to 997/880 to record acceptance and the review. No QML, build inputs, tooling or assets changed. Review tool and fixture clearance on the mounted route at the cell, including overtravel, face transfers and travel to and from HOME.

In Measuring, select the measured Rough instance of `data/workpieces/blankholes/BlankHoles.stp`. Check the mounting and X/Y/Z datum faces against `settings/workpiece_placements.json` and `settings/planar_probe_scans.json`. Preview contacts, overtravel and transfers. Sample the current Scan Path and verify the applied primary and G2 radius. Regenerate and resample if the source changed.

`records/2026-12-02_18-51-14_scan` identifies instance `39becfd0-9611-4138-a4db-a384e89b7134`, G2, 1 mm/s, 26 touches and 85 commands. Its `4;2` file matches the manifest digest. These counts describe that sample only.

**Acceptance.** Run program 2. In `src/application/scene/scenescan.cpp` follow the existing review of ordered contacts and the compensated three-plane fit. After normal completion, explicitly **Reassign**. Verify that `src/application/scene/sceneendgaugeplacement.cpp` saves measured Precise with a new revision and Scan provenance on the same instance. A partial or failed Scan leaves the placement unchanged.

### M5. Sample one straight External Chamfer


Keep the workpiece fixed when changing to the spindle. Verify the cutter, tool centre point, load and clearance. Select one straight External CAD edge on the reassigned instance. For the preliminary positioning trial, set **Chamfer size, mm** to **0**. Use **Generate** and **Dry Run** to check that the TCP follows the original edge between its endpoints at the intended cutter orientation. Use **RSI Sampling** and verify `chamfer_size_mm` is zero in the archived plan. Reuse `src/application/scene/scenemachining.cpp` and `src/application/scene/scenemachiningpreparation.cpp`. Workpiece-bound machining requires current measured Precise placement throughout.

**Acceptance.** Review PsIn, LeadStart, LeadEnd and PsOut. With idle connected equipment, archive the selected plan and v3 job, publish the same bytes and confirm installation of one matching stream. Keep the job ID, digest and stream entry count. A stale placement, changed tool/path, offline sample or failed installation cannot enable Start.

### M6. Run program 3 once


**Historical software review, 2026-12-03 (before the Lead-in change).** In `src/application/scene/scenemachiningpreparation.cpp:42–47`, `commissionedSpinUp()` takes no job argument and returns seconds by value. It reuses `ProbeSettingsIo::positiveNumber()` and retains the RSI limit of 86,400 s. An unreadable file or a missing, nonnumeric, nonfinite or out-of-range delay yields zero. No state, output parameter or public API changed.

Eligible External Sampling records the delay before archiving (line 677). Start rejects a nonpositive sample (lines 329–330). After capture arming, dispatch checks the installed job, current source and live file digest, then rereads the delay (lines 334–368). A mismatch prevents `RUN_PROG` and requires fresh Sampling. Both digests remain in the job (lines 580–584). Physical/nonblank lines fell from 980/913 to 976/909 in one C++ file and from 6/6 to 3/3 in one JSON setting file. Four Markdown files grew from 1,307/1,148 to 1,313/1,152 to record acceptance and review. No QML, build inputs, tooling or assets changed. Ordinary polling continues independently of spindle confirmation.

1. With Y2.0 off, arm capture for the installed job and issue `RUN_PROG` with program 3. CELL selects PGNO 2. KRL moves through PsIn to LeadStart with the spindle off.
2. At the first matching Start-high request with Result 0, send `WRITE_IO` for Y module 2, bit 0 ON. Preserve all other bits. Match the transaction, device, module, returned bit and active attempt. Reply with zero corrections and keep the cursor at zero while waiting for matched ON confirmation.
3. Send entry zero on the first eligible RSI request after confirmation. Execute the sampled Lead-in, straight cut and Lead-out in order, including the saved settling entries. Advance the cursor once per successful, timely stream reply.
4. After the final entry at LeadEnd, send the same masked `WRITE_IO` for OFF. Hold zero corrections and Result 0 until the matching reply confirms bit 0 low. Then send Result 1, wait for its fresh echo and issue the Stop edge. KRL clears Start, ends RSI, retreats to PsOut and returns HOME.
5. Require normal RSI exit, confirmed OFF, fresh X1.1 and CELL handover at HOME. Drain both PLC and RSI captures. `src/application/records/sessionrecorder.cpp` checks the complete ordered stream before sealing the execution.

**Acceptance.** In an authorized non-cutting check, verify that the cursor stays at zero until ON confirmation and the first eligible RSI request then sends entry zero. Verify that the time from the start of Lead-in to first possible cutter contact covers the measured time to operating speed. Check that the PC sees terminal Start low before RSI packets cease. A missing ON confirmation must prevent Lead-in. A missing OFF confirmation must withhold Result 1. Before machining, run the M5 zero-setback job as a separately authorized positioning trial in AUT EXT. Program 3 still commands the spindle ON. Zero setback provides no clearance and does not guarantee zero material removal. Check cutter alignment along the original edge and inspect the edge for unintended cutting. Proceed only after the trial passes. Repeat M5 with the required positive setback and confirm the newly installed job ID. Run M6 on one authorized edge and record the inspected dimensions against the agreed requirement. Y2.0 reports the spindle command only. It measures neither speed nor standstill.

## Open commissioning issues and recovery


**ROBOT_ABORT cannot stop an executing program.** In the pre-M2 `FB_RunSetVar`, `ROBOT_ABORT` cancels a pending start sequence and returns `NOT_ALLOWED` when the sequence is idle. The sequence can already be idle while KRL is moving. PC Stop and RSI Stop cannot be assumed to halt approach or retreat, including after Result 1 has reached KRL. Keep this limitation visible to the operator. No replacement stop architecture is planned.

M6 requires installed evidence that the F1 shutdown holds Y2.0 OFF throughout disconnect and that a pending ON cannot execute on reconnect. Check spindle standstill separately. The archived baseline lacks this shutdown. Before motion, verify the existing cell stop and spindle shutdown procedures with the operator, including loss of PC communication. Confirm installed AUT EXT wiring, exclusive X1.1 use, the available acceleration time during Lead-in and route clearance. Leave the trial pending if safe stopping or spindle shutdown is unresolved.

**E-STOP during Chamfer.** Program 3 uses the existing [Calibration/Scan PLC feedback and T1 recovery procedure](../docs/hardware_context/HARDWARE_SETUP.md#L138-L154) and adds a spindle OFF request. An E-STOP drops `$PERI_RDY` (X1.2). If `APPL_RUN` (X1.6) falls, the PLC refuses Resume. After releasing the E-STOP and verifying the robot and spindle state, switch to T1, acknowledge the message on the smartPAD and complete the CELL BCO run to HOME. Return to AUT EXT with `$IN_HOME` ON and `APPL_RUN` OFF before starting a new attempt.

**Passive STOP during Chamfer terminates the attempt.** The smartPAD STOP key sets `$STOPMESS` (X1.3) while the drives remain on. The PLC's `$CONF_MESS` pulse cannot clear KSS01370. Acknowledge it on the smartPAD. Calibration/Scan can resume an eligible paused run after acknowledgement. Chamfer never enters a resumable pause.

**M2/M6 failure and recovery.** Fresh Start may prepare the drives. From application takeover, drive loss or unexplained APPL_RUN loss ends the attempt and requires T1 recovery as above. Drive loss alone does not identify an E-STOP. Leaving AUT EXT or the first stale SNAPSHOT before confirmed completion fails all three programs. A successful retry restores feedback for recovery only. Chamfer also fails on `$STOPMESS` high or `$PRO_ACT` low. These conditions take priority over completion. For active Chamfer with the PLC connected, `ProbeRun::fail()` invokes `PlcDevice::abortRobot()`, which discards unsent commands including spindle ON and queues a masked `WRITE_IO` for Y2.0 OFF before `ROBOT_ABORT`. An in-flight write must finish first. Even a confirmed Y2.0 OFF does not establish spindle standstill.

On failure, revoke the PC stream and report unconfirmed OFF or unknown motion explicitly. Preserve the failed attempt and recovery marker. Reconcile the actual robot and spindle state before release. Retry an archive write from captured data without repeating the cut. Preserve the working native project, settings and historical records for recovery.

**Release job after interruption or restart.** A Chamfer attempt opened in this process must finish capture and receive the PLC and RSI acquisition acknowledgements for its execution UUID. After restart, the marker identifies the Chamfer by operation, sampled job ID and execution UUID. Both paths retain ownership until the operator chooses Release job. Release requires no pending command, connected and current PLC feedback, idle PLC sequence and connected idle RSI, program state neither Running nor Interrupted, AUT EXT and IN_HOME high, and APPL_RUN and Y2.0 low. PRO_ACT, PGNO_REQ and PERI_RDY may each be high or low. Check physical spindle standstill separately.

The status shows the current blocker. When eligible it reads “Previous machining job awaits release. Press Release job.” The action rechecks eligibility, removes the marker and retires the prepared job. The next Start requires fresh RSI Sampling. Release preserves the recorded completion evidence and spindle acknowledgements.

## Concrete steps and evidence


Work from the repository root. Inspect the affected contracts and callers before implementation. Compare the three PC source pairs directly with the ZIP. Review declarations, bodies and callers separately after each logical change. Record file/line findings and physical/nonblank counts by file type under the relevant milestone. Inspect untracked changes separately.

    git status --short
    git diff --stat
    git diff --check

For a separately authorized build, verify the source root, compiler and Qt paths in the existing kit’s CMakeCache.txt. Set `$kitBuild` to that directory and preserve its build mode.

    cmake --build $kitBuild --target RoboCrapDevices robocrap

After an authorized launch, verify disconnected Start refusal and the existing Stop/Release controls for the active attempt. Compilation, launch, deployment, live I/O and motion each require applicable authorization. The plan grants none.

Keep sampled and executed folders distinct. Record the installed versions, workpiece and edge, job and execution IDs, Scan fit and Reassign, measured spindle acceleration time, selected Lead-in parameters and inspection result. For the cut retain `session.json`, `machining_completion.json`, `plc.csv`, `rsi.csv` and `rsi_timing.csv` with the sampled plan and shared-file digest. Missing evidence leaves the corresponding acceptance item open.

Revision 2026-12-02. Replaced the previous PLC implementation and qualification requirements throughout with the snapshot protocol and one BlankHoles trial. The existing commands cover program selection and spindle control. The current controller interfaces and fresh completion evidence remain in scope.

Revision 2026-12-02. Implemented M2 and the protocol-dependent M6 exchange against the decoded pre-M2 native sources. The route and spindle timing settings and installed acceptance remain pending.

Revision 2026-12-03. Recorded M2 offline acceptance and M3 source compatibility. Removed the unconditional BlankHoles refusal in M4 so the existing Scan checks apply to both Start and Resume. Installed acceptance remains open.

Revision 2026-12-03. Recorded M4 offline acceptance and removed the M6 workpiece and digest settings because the sampled job already binds the source and live bytes. The spindle delay remains unset.

Revision 2026-12-03. F1–F3 retain version 1 and normal drive preparation while preventing stale spindle requests and rejecting observed interruptions at handover. Earlier offline acceptance predates these corrections.

Revision 2026-12-04. M6 uses Lead-in for spindle acceleration. The matched ON reply clears the transition deadline and permits entry zero on the next eligible RSI request. Static review traced the three-field attempt from `sessionrecorder.cpp:57`, the eight phase names in `rsidevice.cpp:556`, and the timely-write cursor advance at line 429. Physical/nonblank lines across four C++ files fell from 2,199/2,041 to 2,181/2,024. The removed JSON setting occupied 3/3 lines. Six Markdown files changed from 1,949/1,580 to 1,951/1,581 to record this decision and update the operating instructions.

Revision 2026-12-05. Release now uses current PLC and RSI feedback because a restart marker carries no spindle acknowledgement and a failed attempt retains its original completion evidence. Static review traced marker restoration and capture closure to the shared blocker in `proberun.cpp:425`, the existing Release job caller in `Main.qml:587` and cleanup in `scenemachiningpreparation.cpp:954`. Capture closure and late drains now update availability without waiting for another PLC frame. The specific blocker messages and notifications increased five C++ files from 1,991/1,835 to 2,014/1,858 physical/nonblank lines. The two recovery documents changed from 986/878 to 993/882.
