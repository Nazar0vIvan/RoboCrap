# Archived PLC compatibility audit

**Decision — retain the archive as the v1 interface baseline. Do not approve unchanged operation across the requested failure cases.** No PLC protocol, PGNO or X1.1 change is needed for the nominal cycles. The archived PLC has no spindle shutdown on loss of the PC, no running-program abort and no program-3 Resume prohibition. The PC supplies some of these controls only while it receives and acts on feedback. The current default configuration also blocks Chamfer Start.

| Operation | Source-level verdict | Limit that matters |
|---|---|---|
| Calibration and Scan | Compatible selection, numbered Searches, eligible Passive STOP/Resume and completion | Probe permission can survive stale feedback or a stop with the interpreter still active. E-STOP recovery depends on the observed signal sequence. |
| External straight Chamfer | Compatible selection, masked Y2.0 commands and stream ordering after commissioning | The default spin-up delay is zero. Normal PC completion also depends on a final RSI packet that KRL does not explicitly wait for. |
| Interrupted Chamfer | The PC fails an observed interruption, requests OFF when connected and prohibits Resume | A lost connection, missed interruption or in-flight ON can leave the command high. Failure of the PC attempt does not cancel executing KRL. |

**Meaning of confirmation.** A matching WRITE_IO reply confirms the PLC's calculated output image, including bit Y2.0. A subsequent snapshot can show the current image. Neither proves the terminal voltage, drive acceptance, spindle speed or standstill. The delay after ON is elapsed time. There is no speed check before cutting or standstill check before retreat.

## Evidence and reproducibility

Audit date 2026-12-03. Compared the archived native project with the **working tree** at HEAD `6ebbbb2`, including pre-existing edits in 21 tracked files. The working native project, earlier patches, archived C++ and plan progress notes were not used as implementation evidence. The acceptance criteria are in `plans/CHAMFER_AUT_EXT_EXECPLAN.md:74–91,103–110,125–160`.

| Item | SHA-256 |
|---|---|
| `RoboCrap-snapshot-20261201-205036813.zip` | `b6f320c3aae0f4c25f1b457271c5e6f772e214157c67e4f84cde04577ba80357` |
| Archived `isp/RoboCrapPLC/RoboCrapPLC.isp` file | `6de20fc2a56b6d89f0ecf304a51510aaee6877b616e9cb9fe383bb71d657c6af` |
| Exporter's `source_sha256` | `29ce3d0183f8be614c4664918c05fb3e6a791d523876e3ef48528415913c23c8` |

All 21 archive entries under the native directory were extracted together outside the repository. The bridge exported 115 source files. Its status reported no native or text changes and no conflict. To reproduce from the repository root, set `$audit` to an empty directory outside the repository and run the following commands per `isp/ISPSoft.md`.

```powershell
tar -xf RoboCrap-snapshot-20261201-205036813.zip -C $audit isp/RoboCrapPLC
python -B isp/ispsoft.py export "$audit/isp/RoboCrapPLC" "$audit/export"
python -B isp/ispsoft.py status "$audit/isp/RoboCrapPLC" "$audit/export"
```

### Source reference key

Line numbers are one-based. PLC references are relative to the **exported** `export/src/`. A PLC block named `FB_Name` means `FunctionBlocks/FB_Name/FB_Name.st`. A program named `RobotIo` or `PCHandler` means `Programs/<name>/<name>.st`. SFC means `Programs/RobotHandler/SFC-Nodes.txt`. Each named transition is line 1 of `Programs/RobotHandler/Transitions/<name>.st`.

| Short reference | Repository file |
|---|---|
| Wire / Wire.h | `src/devices/plc/plcmessagemanager.cpp` / `src/devices/include/devices/plc/plcmessagemanager.h` |
| PLC / RSI | `src/devices/plc/plcdevice.cpp` / `src/devices/rsi/rsidevice.cpp` |
| Run / Prep / Scan | `src/application/scene/proberun.cpp` / `scenemachiningpreparation.cpp` / `scenescan.cpp` in the same directory |
| Recorder / Runner / Main | `src/application/records/sessionrecorder.cpp` / `src/application/devices/devicerunner.cpp` / `src/application/main.cpp` |
| CELL | `controller/krl/R1/cell.src` |
| K1 / K2 / K3 | `controller/krl/R1/Program/RSI/RSI_Probe_Calibration.src` / `RSI_Probe_Scan.src` / `RSI_Chamfer.src` in that directory |
| Probe XML / Chamfer XML / Ethernet | `controller/rsi_config/RSI_ProbeMotion.rsi.xml` / `RSI_ChamferMotion.rsi.xml` / `RSI_EthernetConfig.xml` in that directory |

Manual references use the local `../manuals/` tree. Delta's `Delta/ISPSoft User Manual.pdf`, §5.3.2, p. 5-11 (PDF 348), establishes program order within a task. P. 14-24 (PDF 704) defines STEP.X as the active step and STEP.T as elapsed milliseconds. KUKA's `KUKA/KUKA KSS 8.3. Operating and Programming Instructions for SI [ENG].pdf`, pp. 193–197, defines the external signals. `KUKA/KUKA RobotSensorInterface 3.3. KSS 8.3 and 8.4.pdf`, pp. 45, 51, 77, covers context restart, late replies and the positive Stop edge. These definitions do not verify installed parameters or timing.

The companion data files declare 600 step slots in `controller/krl/R1/Program/RSI/RSI_Probe_Calibration.dat:21–24` and `RSI_Probe_Scan.dat:16–19`, and four separate positions in `RSI_Chamfer.dat:15–18`. The bridge checks lossless reassembly and hashes the decoded native content separately from the `.isp` file (`isp/ispsoft.py:337–342`).

## 1. PLC interface and selection

The active task runs PCHandler, onLostConnection, ProbeMap, RobotIo and RobotHandler in that order (`Sections/TASK.txt:1–15`). The PC can receive live input bits with a previously calculated sequence step/result. The configured cycle field of 20 is not a measured scan time. PCHandler opens socket 1 in mode 2, arbitrates one transmit buffer and issues SSEND. Commands have priority over I/O changes (PCHandler:17–49, FB_TxArbiter:1–17). D100 holds 16 transmit words. D200 begins with a receive byte count, followed by the request (`Sections/GLOBAL_VAR.txt:42–97`, FB_CmdMonitor:3–23).

| v1 transaction | PC request payload, bytes | PLC reply payload, bytes |
|---|---|---|
| SET_VAR 0xBC | 4, command, zero, variable, attribute | 4, command, zero, echoed variable and attribute |
| WRITE_IO 0xB5 | 8, command, zero, Y word 0x0059, zero, module, AND mask, OR mask | 6, command, zero, Y word, module, new image |
| SNAPSHOT 0xBA | 2, command and zero | 9, command, zero, seven state bytes |
| Unsolicited I/O change | None | 8, subtype 0xD0 and seven state bytes |
| Error | Applicable request | 4, command, error, 16-bit code |

The logical six-byte header contains magic 0xAA55, version 1, type, an 8-bit transaction ID and payload length. Types are 0xA0 request, 0xA3 success, 0xAC error and 0xAF change. The PC swaps adjacent bytes of big-endian words on send and receive. It sends 10, 14 or 8 bytes for the three requests above and consumes fixed 32-byte PLC frames. The seven state bytes are X1, Y1, X2, Y2, step, requested program and sequence result. Bit zero is least significant. X1.1 travels in the raw X1 byte without a dedicated PLC symbol. No execution UUID, confirmed robot program number, source timestamp or transition counter travels in this image.

Evidence — Wire.h:20,46–91,124–126, Wire:50–69,111–205,217–305,311–364,389–417, PLC:245–274,414–457,555–563. PLC export — `DUT/E_CMD.st:5–9`, `E_TYPE.st:3–6`, `E_VARTYPE.st:3–5`, `E_CHGTYPE.st:3`, `E_DEV.st:3–5`, FB_ReadRxHeader:1–5, FB_ReadRxByte:3–10, FB_WriteTxHeader:1–5, FB_WriteTxByte:3–11, FB_ReadRxWord:3, FB_WriteTxWord:3, FB_CmdMonitor:14–47, FB_WriteTxRespErr:1–4, FB_RunSnapShot:1–19, FB_ReadModuleIo:2–12,20–30, FB_IOMonitor:5–52.

### Start sequence common to all three operations

1. Prep publishes the sampled file to `C:/RoboCrapJobs/shared_data.txt`, arms the recorder and installs the matching typed RSI table. It checks the current source and live file SHA-256 before dispatch. KRL remounts the share and reads `/RoboCrapJobs/shared_data.txt`. Neither KRL nor PLC echoes the digest or execution UUID. The share must remain unchanged through the KRL read (Prep:25,49–60,348–368,675–706,875–889, `controller/krl/R1/Program/UTILS/REMOUNT_SHARE.src:19`).
2. Run requires connected, current PLC feedback, spindle OFF, step IDLE, AUT EXT and HOME high, APPL_RUN low and the matching installed job. It creates a local attempt and recovery marker, resets completion observations and sends RUN_PROG 0xC0 with a 41 s deadline. Chamfer first waits up to 2 s for capture arming. The PLC checks range 1–4, IDLE, AUT EXT, HOME and APPL_RUN low. It sets JobPgno and CmdRun. Its acceptance only acknowledges the request (Run:111–134,161–215,431–436,468–473, Recorder:53–60, FB_RunSetVar:1–18,41–49).
3. IDLE (0) enters PREP (1). RobotIo clears the one-shot flags and prior result, commands drives ON below 200 ms and acknowledgement from 300 to below 500 ms. At or after 500 ms it requires drives ready and no stop message. START (2) presents the number and asserts external Start after 100 ms if the interpreter is inactive. An active interpreter requesting a number leads to SELECT (3), with a new edge after 100 ms. An already accepted application can finish START directly. SELECT finishes when APPL_RUN is high and PGNO_REQ low. The sequencer returns to IDLE **while KRL can still be moving**.
4. The PREP, START and SELECT thresholds are 5, 30 and 2 s. Results 0–5 mean none, started, resumed, timeout, aborted and AUT EXT lost. These are start-sequence results. The PC waits for the matching accepted reply, observation of the requested non-idle sequence, APPL_RUN high, PGNO_REQ low and an active or interrupted interpreter. It can admit with result 0 or 1 before IDLE. A probe already interrupted receives paused permission. A wrong active program, unknown step/result, failed start or missing sequence evidence prevents normal admission (Run:242–262,288–298,319–356).
5. CELL clears APPL_RUN at initialization, executes HOME, initializes external mode and loops through P00 number request and acknowledgement at 100% override. The archived PLC presents JobPgno minus one. No selection bit Y1.5 is required (CELL:8–23,26–72).

| PC program / RSI Operation | Y1.4 Y1.3 | CELL PGNO | KRL call |
|---|---|---|---|
| 1 | 0 0 | 0 | RSI_Probe_Calibration |
| 2 | 0 1 | 1 | RSI_Probe_Scan |
| 3 | 1 0 | 2 | RSI_Chamfer |

Program 4 is a CELL wait placeholder. `RSI_Probe_Check.src:38–54` is a standalone test outside this dispatch. PLC JobPgno 0 on Resume means continue the held interpreter. It is distinct from CELL PGNO 0 on a new selection.

Sequence evidence — RobotIo:10–69, SFC:1–138, TR_Run, TR_Prepared, TR_Running, TR_Request, TR_Acked, TR_Fail, `DUT/E_RSTEP.st:3–6`, `DUT/E_RRESULT.st:3–8`. Wiring assumptions — `Sections/GLOBAL_VAR.txt:170–325`, `docs/code_context/ARCHITECTURE.md:91–108`, `docs/hardware_context/HARDWARE_SETUP.md:92–119`. X1 bits 0–7 represent AUT EXT, completion, drives ready, stop message, interpreter active, number request, application active and HOME. Y1 bits 0–4 command external Start, drives ON, acknowledgement and the two number bits. Binary PGNO starts at robot input 4, length 2, parity disabled, VALID 0. KSS evaluates the rising Start edge. With reflection disabled, the reported program is the PLC request.

## 2. Calibration and Scan

**Preparation and execution.** Calibration requires measured SPH25 and EG22 placements. Physical Scan requires the selected measured EG22 or verified BlankHoles route, three G2 passes at 1 mm/s and valid compensation. Prep checks the installed table and writes version 4 with operation 1 or 2 (Prep:72–84,632–637,805–888). K1:11,24–95,147–195 and K2:9,23–91,110–165,168–225 clear robot output 2, set register 4 to the operation, read the appropriate job and run PTP, LIN, CIRC and sequential Searches. K1 accepts at most 600 steps and raises completion only for the full sequence ending at HOME. `RSI_Probe_Calibration.dat:17` sets StepLimit to 0. K2 validates the route and executes the final HOME separately.

**Search.** The shared PROBE_SEARCH checks the operation and positive touch number, clears Result, sets register 3, enables relative RSI, waits 12 ms, checks contact is absent, raises Start and calls RSI_MOVECORR. ProbeMap copies X2.0 to Y1.7, wired to robot input 8. In the probe graph local contact OR PC Stop exits MOVECORR. KRL accepts input 8 high as contact. Result 1 without contact means the search distance was exhausted. KRL retracts to the Search start in that case and returns early without completion. Other errors can return without that retract (K1:72–83,97–130, K2:66–77, `Programs/ProbeMap/LD-Networks.txt:15–22`, Probe XML:45–99).

The PC uses profile number TouchIndex minus one, progresses on successful replies and checks ordered, finite six-axis detections. A qualifying touch needs a preceding full-feed reply, consecutive interpolation counters (IPOC difference 4) and no reported delay. Duplicate/older counters, invalid indices, missing detections and contacts outside cruise cannot produce a successful measurement. Probe traffic is not subject to the same every-packet continuity rule as Chamfer (RSI:327–395,438–491,628–716, Run:229–240).

**Passive STOP and Resume.** With APPL_RUN high and PRO_ACT low the PC infers Interrupted and pauses the same attempt. Paused replies carry zero increments. If Start stays high in the same Search, Resume uses the remaining distance from the last committed sample and regenerates the motion from rest. Start low resets the cursor. Continuation of the same Search after such a reset is not guaranteed. A new Search must have the next index. The PC retains the detections and X1.1 observations across Resume (RSI:284–304,361–394,628–650,674–697,727–733).

The documented KSS01370 Passive STOP needs smartPAD acknowledgement. Run requires a paused numbered job, current matching PLC state, IDLE, AUT EXT, APPL_RUN high, PRO_ACT and STOPMESS low. Prep rechecks source and file. The PLC additionally refuses after AUT EXT dropped while APPL_RUN stayed high. ROBOT_RESUME 0xC3 with attribute 0 sets JobPgno to 0, uses PREP/START and skips number selection. The PC retains operation 1 or 2 locally, expects PLC program 0 after acceptance and requires an observed non-idle sequence, RESUMED and running takeover. Refusal or an observed unsuccessful return to IDLE leaves the attempt paused with an error. Unknown outcome, deadline expiry or unrequested continuation fails it (Prep:783–803, Run:136–159,217–227,242–262,353–396, PLC:198–220,537–552, FB_RunSetVar:19–31, RobotIo:1–8,35–43, `docs/hardware_context/HARDWARE_SETUP.md:144–154`).

**E-STOP and T1.** If APPL_RUN falls with PRO_ACT low after running, the PC infers Interrupted and both sides refuse Resume while APPL_RUN is low. Leaving AUT EXT fails the attempt. The documented recovery is to verify the cell state, release the emergency condition under the cell procedure, use T1 and smartPAD acknowledgement, reselect CELL and complete its block coincidence (BCO) run to HOME. CELL initialization clears APPL_RUN. Return to AUT EXT and prepare a new attempt. The PC has no dedicated T1 or E-STOP input. See findings F2 and F5 for cases where the software does not enforce this sequence.

## 3. External Chamfer

**Blocking setting.** `settings/chamfer_execution.json:2` contains `"spin_up_s": 0`. This is the default settings directory (`CMakeLists.txt:56–58`). A sampled zero blocks Start. An older positive sample also fails the dispatch comparison against zero. Establish the delay on the installed drive, configure a finite positive value no greater than 86,400 s in the active settings directory and repeat RSI Sampling. The capture capacity imposes a much shorter practical limit on an uninterrupted exchange (RSI:22–28,503–518). No delay was guessed or changed.

| Phase | Implemented operation and evidence |
|---|---|
| Prepare | Only an eligible straight External path can install stream zero. Internal holes remain offline. Prep checks the selected path, source, current placement compatibility, idle devices, armed job, table, file digest and unchanged sampled delay. The PC writes version 3 with independent PsIn and PsOut. KRL retains version 2 reading. Prep:42–60,323–382,490,550–595,675–706. K3:84–126. |
| Approach | PC verifies Y2.0 low. KRL clears completion, resets RSI, sets register 5 to 3 and touch index to 0, reads the job, goes HOME, creates the Chamfer context, executes PTP PsIn and LIN LeadStart, enables relative RSI and sets Start high. KRL does not itself check Y2.0. K3:7–63. |
| ON and spin-up | The first admitted Start-high, Result-zero request enters WaitingOn. Run requests Y module 2 with AND 0xFE and OR 0x01. PLC dispatch checks program 3, current stamp, AUT EXT, APPL_RUN, PRO_ACT, PERI_RDY, no PGNO_REQ and no STOPMESS. The reply must match transaction, endpoint, local job and execution, and bit high. RSI accepts the matching confirmation only in WaitingOn before its 3 s deadline. The spin-up clock starts at confirmation. Corrections and Result stay zero and the cursor stays fixed until the delay expires. Run:264–298,438–450. PLC:187–196,222–244,372–405. RSI:578–625. |
| Lead-in, cut and Lead-out | One ordered stream covers all three phases under the PC phase named Cutting. The sampler uses 4 ms intervals, includes the endpoint, then adds 50 zero entries (200 ms nominal). The cursor advances once per timely complete UDP write. No separate PGNO or spindle transition occurs at the cut boundaries. `src/trajectories/chamfer/chamferpath.cpp:274–276`, `chamfercentralmotion.cpp:142–162`, `chamferrsistream.cpp:43–90,129–145`, `src/geometry/include/geometry/searchprofile.h:9`, RSI:418–434,614–625. |
| OFF at LeadEnd | After the final entry the PC requests AND 0xFE, OR 0x00. WaitingOff holds zero corrections and Result 0. Only a matching reply with bit low, accepted in time, enables Result 1. The 1 s PLC reply timeout applies independently of the 3 s RSI phase deadline. No second snapshot is required. PLC:13–16,187–196,294–303,395–405,491–503. RSI:24–28,430–434,578–625. |
| Exit and retreat | The PC sends Result 1, waits for a fresh echo of 1, then asserts Stop. KRL samples Result, operation and index after MOVECORR, clears Start and calls RSI_OFF. A failed check returns before the normal retreat. Success executes LIN PsOut, PTP HOME, WAIT SEC 0 and raises output 2. The PC requires Start low in Stopping to enter Retreat. K3:62–82. RSI:432–434,593–625. See F4. |

FB_RunWriteIo:1–21 rejects module 1. FB_WriteModuleIoMask:3–15 calculates the new byte and assigns each output. For example, a hypothetical Y2 image 0x18 becomes 0x19 on ON and 0x18 on OFF, preserving the other seven bits. The reply returns that calculated byte. FB_CmdMonitor:29–31 and FB_IOMonitor:11–15 suppress a redundant change notification for the commanded output. A later unsolicited high or low alone cannot acknowledge the pending command. Outside a pending transition, an unexpected Y2.0 change fails the active Chamfer attempt (Run:292–298).

### Shared RSI interface

Ethernet:3–32 defines two-way ImFree UDP to 172.31.1.47:5555. Both contexts send Start, Result echo, TouchIndex, raw Touch and Operation. **Ethernet field 5 is sourced from register 4 in Probe and register 5 in Chamfer.** Both match KRL. The PC checks operation, positive probe index or zero machining index, binary Start/Touch, numeric Result and IPOC. It requires Delay for Chamfer, checks the peer address and learns the port. Replies contain six relative increments, Stop, Result and the request IPOC. The installed job and execution are local identities (RSI:62–146,182–208,223–309,327–359).

Both graphs pass the six increments only when local Start equals 1. Late increments reset to zero, while Stop and Result retain the last valid value. Ethernet output 8 writes register 2. STOP mode 4 on channel 0 exits MOVECORR on a rising edge. Chamfer uses PC Stop alone and sends contact as telemetry. The contexts specify Timeout 10. These controls do not govern ordinary PTP/LIN moves (Probe XML:3–26,45–159, Chamfer XML:3–26,45–153, `controller/rsi_config/RSI_ProbeMotion.rsi:4–28,111–125,175–205`, `RSI_ChamferMotion.rsi:4–28,111–125,183–188`, `RSI_Motion.md:23–27`). Runtime XML is the evidence for connections. Diagram appearance does not establish deployed behavior.

### Passive STOP, E-STOP and operator Stop during Chamfer

1. A fresh non-AUT EXT frame, an inferred Interrupted state, or APPL_RUN high with PERI_RDY low or STOPMESS high fails the attempt. Operator Stop also calls fail. No program-3 pause is offered. Run requires numbered probes for Resume, the PLC device rejects a machining Resume and RSI rejects paused Chamfer permission (Run:136–145,319–334, `src/application/scene/scenemachiningpreparation.h:80–81`, `src/devices/include/devices/rsi/rsidevice.h:16–27`, PLC:214–221, RSI:284–295).
2. Run freezes the failure, warns that robot motion is unknown, queues abort if the PLC is connected and revokes RSI permission by sending the same execution with an empty job ID. The PLC device clears unsent commands, queues masked OFF for the owned machining attempt, then sends ROBOT_ABORT 0xC5. It cannot withdraw a transmitted ON. A recovery OFF reply updates confirmation only and cannot restart the stream (Run:267–285,408–415,475–510, PLC:283–303,342–369, Main:118–126).
3. With continued traffic, revoked RSI sends zero corrections and failure Result 0. If a success Result may already be held, the PC waits for a fresh, consecutive zero echo before asserting failure Stop. It cannot retract a Result KRL already consumed or force a retreat to stop (RSI:265–270,403–437,628–642, K3:63–81).
4. The failed attempt remains in recovery. Passive STOP requires acknowledgement on the smartPAD. Restoring the cell after E-STOP or abandoning the held program requires the site's recovery procedure, including T1/CELL BCO where applicable. **Do not resume the failed cut.** Explicit machining release requires the captures drained for the live attempt, no pending command, current low Y2.0, idle RSI and PLC sequence, AUT EXT, PRO_ACT, PGNO_REQ and HOME high, APPL_RUN low. Recovery can use a fresh low image even if the OFF transaction was unconfirmed. Verify physical standstill separately (Run:89–109,417–429,529–552).

## 4. Completion, refusal and loss of feedback

### Fresh X1.1 completion for all three programs

1. KRL clears `$OUT[2]` at entry and sets it after final HOME and WAIT SEC 0 on the successful path only (K1:11,84–94, K2:9,80–91, K3:7,64–81). CELL requests the next number after the call returns, including early returns. A number request alone cannot prove success.
2. Run clears both observations on each new Start. Only after admission does it count low while APPL_RUN is high. It then records high, possibly first seen in the handover frame. It requires high in the terminal frame. A retained high without observed low, a missing high or a low terminal frame fails. The two flags survive probe Resume. They do not prove uninterrupted high, the exact edge time or which device drove the wire (Run:175–183,297–298,335–373).
3. Normal handover requires current AUT EXT feedback, matching program, APPL_RUN low, PRO_ACT and PGNO_REQ high, IDLE, HOME, inferred Finished, Run still Running and no pending command. Chamfer also requires confirmed OFF, no active spindle command and Retreat. Finished is inferred from prior Running/Interrupted and incoming X1 levels. It is distinct from PLC result STARTED (PLC:506–552, Run:358–373).
4. Run closes permission and freezes terminal PLC evidence. Finalization checks probe counts and measurement errors, or the exact ordered machining write count, completed RSI exchange and presence of PLC records. Missing RSI capture, dropped rows or final flush timeout fail the record. Chamfer waits for both device drains. Probe completion uses the final RSI flush. The completion files are `calibration_completion.json`, `scan_completion.json` and `machining_completion.json`. Archive retry uses saved data. Release retires the table, removes live files and requires fresh sampling (Run:475–552, Scan:221–239, Prep:712–739,891–909,966–970, Recorder:16,72–82,96–126,195–258, Main:99–126).

### Failure handling matrix

| Event | PC response | Residual limit |
|---|---|---|
| Local refusal or matched PLC error | Reject a stale queued Start/Resume/ON. Native errors include BUSY 0xEE09, BAD_VALUE 0xEE0A and NOT_ALLOWED 0xEE0B. Refused Start closes as failed without assuming execution. Refused probe Resume stays paused. Unconfirmed spindle transition fails machining. | Success matches transaction and command plus variable/attribute or device/module. Error frames carry only transaction, command and error fields. |
| Malformed, late or unmatched reply | Ignore invalid/unmatched frames. A transmitted command with no match after 1 s has unknown outcome. No automatic SET_VAR retry. Failure OFF is a separate request. A partial TCP write disconnects. | The PLC may have acted. The 8-bit transaction ID wraps. No wire-level attempt identity exists. |
| Stale PLC feedback | Idle heartbeat every 2 s. A failed snapshot invalidates the stamp and current flag and schedules one retry. A valid change or matched snapshot restores freshness. A second failure without valid I/O disconnects. Chamfer fails on the first stale indication. | Active probes retain permission on the first failure. A busy queue can defer polling. “Current” is a PC flag, without a maximum image age or PLC scan counter. |
| TCP loss or PC exit | Disconnect retires the queue and pending requests, clears local state, fails the attempt and invalidates feedback. Orderly application shutdown calls failure before stopping devices. | Cleared UI bits are unknown. No OFF delivery guarantee or automatic replay on reconnect. See F1. |
| RSI loss, mismatch or delay | Loss of installed job/socket fails Run. Malformed admitted packets revoke permission. During Chamfer exchange, queued, delayed, unrecorded, nonconsecutive or stale requests, a write taking at least 4 ms or incomplete write, and request silence over 20 ms fail the stream. | Silence is checked on traffic and a 250 ms capture timer, not a guaranteed 20 ms stop. No equivalent probe silence trip or post-admission approach/retreat deadline. Bound UDP does not establish peer health. |
| Missing transition or interrupted return | A missing non-idle Start/Resume observation can expire the 41 s deadline. Missing fresh X1.1 fails at recognized CELL handover. | Images can omit intermediate levels. If no handover or other failure is observed after admission, the attempt can remain open. |

Evidence — `DUT/E_CODE.st:10–12`, FB_RunSetVar:7–49, PLC:13–16,147–159,208–333,342–405,414–552, Run:242–298,340–405,456–503, RSI:24–28,153–158,327–395,418–444,503–554, Runner:13–35,48–61, Prep:762–765, Main:127–130.

## 5. Findings and required corrections

### F1 — Loss of PC control can leave the spindle commanded ON and KRL active

**Confirmed PLC limitation.** The falling TCP_CONNECTED contact calls FB_RunShutdown. That block clears only Y2.4–Y2.7. Y2.0 and the start sequence are untouched. RobotIo has no TCP-loss or running-application spindle interlock. The generic masked write can energize Y2.0 without checking the program or stop inputs. The PC checks ON before transmission, so a stop between dispatch and PLC execution can still precede an ON write. ABORT at IDLE returns NOT_ALLOWED even with APPL_RUN high. The documented MOVE_ENABLE and DRIVES_OFF assignments give this PLC no running stop command.

Evidence — `Programs/onLostConnection/LD-Networks.txt:15–25`, `isp/ISPSoft.md` LD type 4, FB_RunShutdown:1–4, `Sections/GLOBAL_VAR.txt:4–37,60–61`, FB_RunWriteIo:1–21, FB_RunSetVar:32–38, RobotIo:21–69, PLC:222–244,283–292,459–488, Run:399–405,484–497, `docs/hardware_context/HARDWARE_SETUP.md:111–116`.

**Required before physical use.** Verify independent robot stopping and spindle shutdown, including PC crash, stalled feedback and connection loss. If the PLC must guarantee ordinary command OFF in these cases, the archive needs a local loss/stop interlock that clears Y2.0, rejects a racing ON and prevents automatic re-energization. Clearing the bit on the disconnect edge alone leaves the stalled-connection and late-write cases open. Ordinary PLC logic cannot certify a safety stop or standstill. No protocol change is needed merely to send the nominal OFF command.

### F2 — Probe pause and E-STOP recovery are conditional

**Confirmed PC/PLC gap.** With APPL_RUN and PRO_ACT high, PLC:545 returns Running even if STOPMESS is high or PERI_RDY low. Only Chamfer checks those two inputs directly. KSS pp. 196–197 allows PRO_ACT to remain high while processing an interrupt. With APPL_RUN high, PRO_ACT low, STOPMESS cleared and PERI_RDY low, the probe status directs the operator to T1, yet both Resume predicates can accept the request. PREP then commands drives ON. An observed APPL_RUN drop prevents Resume while low but is not latched as an irreversible probe failure. Neither a low drives-ready signal nor the text “E-STOP” uniquely identifies the stop cause.

**Correction.** Hold probe corrections on an observed stop even if PRO_ACT remains high. Block Resume and retain the recovery requirement after a drives-loss or application-loss interruption. Require drives ready for a resumable Passive STOP. Apply the same restriction in the PLC if it must enforce recovery independently. Preserve legitimate drives preparation for a fresh Start. Evidence — Run:136–159,329–351,375–396, PLC:537–552, FB_RunSetVar:19–31, RobotIo:1–8,61–64, TR_Prepared.

### F3 — An interruption can escape observation or fail to take priority

**Confirmed limits.** FB_IOMonitor remembers that a change is pending but transmits the latest levels. Polling cannot reconstruct a stop, AUT EXT excursion or X1.1 low that disappeared between images. Probe permission also survives the first stale snapshot. During Chamfer, if APPL_RUN drops while PRO_ACT remains high and PGNO_REQ is low, PLC:548–552 retains the previous state. Run:329–333 skips the direct stop checks with APPL_RUN low. Even at handover Run:360–371 does not separately require PERI_RDY high and STOPMESS low. A failure is therefore not guaranteed for every input ordering. In RobotIo:25–46 an independent success assignment can overwrite a simultaneous abort, timeout or mode-loss result.

**Correction.** After takeover, give observed stop/drive loss priority over completion, reject unexplained loss of the active application and withdraw probe permission on stale feedback. Keep normal PREP distinct from active execution. Bound the age of accepted I/O and time waiting for expected progress, allowing legitimate probe pauses and transfers. If every short interruption must be detected, latch it locally until acknowledged. Make native failure results take precedence over success when both conditions hold. Do not relax the fresh X1.1 requirement to compensate for a missed edge. Evidence — FB_IOMonitor:17–52, PLC:305–324,506–552, Run:286–298,319–396, RSI:547–554.

### F4 — KRL does not guarantee the final Chamfer Start-low packet

**Timing dependency, unverified on equipment.** K3:64–66 clears Start and immediately switches RSI off. There is no acknowledgement that the PC saw low. RSI:547–552,598–604 and Recorder:226–238 require the final exchange. KRL can already be retreating while the PC reports a silence failure or rejects CELL completion. The same ordering at K1:122–124 can leave the last probe RSI state non-idle after failure. Normal probe completion does not require that packet.

**Correction if delivery is unreliable.** Keep the controller exchange active until terminal Start-low delivery is acknowledged with a bounded failure path. Verify the transition before accepting the cell. A guessed sleep, HOME alone or dropping the PC exit check would not establish delivery. Also verify that Start permission arrives before the first Start-high packet. Prepared RSI responds to premature Start with Stop (RSI:298–303,634–642).

### F5 — Recovery and the no-Resume rule have different owners

**Confirmed scope.** The PC prohibits Resume for program 3. FB_RunSetVar:19–31 has no program exclusion and overwrites JobPgno with zero on accepted Resume. A different command source could resume a held Chamfer. Probe recovery releases automatically on a current image when no command remains and hardwareBusy is false. This can happen in T1 before HOME, with no check of Y2.0. The next Start separately requires AUT EXT, HOME and spindle OFF. Machining recovery is explicit and stricter. It additionally needs PRO_ACT and PGNO_REQ high, which the documented T1-to-HOME procedure alone does not prove. A missing final RSI idle image can keep either recovery blocked (Run:89–120,303–308,417–429,529–552, RSI:212–220,628–642,727–747).

**Correction.** If recovery must remain locked until the cell is restored, require current HOME, AUT EXT, spindle OFF and verified idle state before automatic probe release. Verify that the cell can reach the machining release conditions without starting another job. Retain the original operation and refuse program-3 Resume in native logic if the prohibition must apply beyond this PC. No additional PGNO bit is needed.

## 6. Equipment acceptance still open

| Check | Evidence needed before accepting unchanged native code |
|---|---|
| Installed projects and network | Confirm the actual PLC application and compiled task, AS332T module addresses, socket 1 buffers and 32-byte send length, configured peer and keep-alive. The documented endpoints are PLC 192.168.1.2:5051 and PC source port 1234 (`docs/code_context/ARCHITECTURE.md:18,35,156–161`). The archived INI COM_MAN port 502 is an engineering connection setting. The bridge export does not certify deployed HWCONFIG. Verify CELL, P00, DAT files, both RSI contexts, share contents and 4 ms operation. |
| Selection and measurement | Observe PGNO bits and edges, drives/acknowledgement timing, application takeover, exclusive output 2 wiring, low during each admitted run and high at HOME handover. Confirm the probe contact path, timing, search order and valid full-feed detections. Inspect early-return and inherited-high cases. |
| Interruptions and recovery | Establish the actual ordering of PERI_RDY, STOPMESS, PRO_ACT, APPL_RUN and PGNO_REQ for both stops. Confirm a held Search retains Start/index, the same operation resumes with PLC program 0, mode change blocks Resume and T1/CELL recovery reaches the required idle state. Verify no continuation of a failed cut. |
| Spindle and motion | Independently verify drive enable, speed at the end of spin-up, coast-down/standstill, stop functions and restart prevention during every phase and loss of communications. Verify tool, fixture clearance and the mounted route. Confirm ON/OFF replies, zero cursor advance during waits, complete stream, Result echo, Stop edge, final Start low, PsOut, HOME and inspected edge dimensions. |

This was a read-only source audit with an offline native export. No compilation, download, application launch, simulation, device connection, output actuation or motion was performed. No installed behavior or safety function is certified.
