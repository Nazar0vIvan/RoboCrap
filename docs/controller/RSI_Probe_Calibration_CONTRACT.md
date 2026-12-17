# RSI_Probe_Calibration run: controller/PC contract

The combined probe calibration session on the robot: HOME, then the steps of the calibration path
generated in the Calibration submode (48 sphere calibration, 44 sphere verification and 32 EG22 touches for the reference fixtures),
executed by KRL as PTP, LIN and CIRC transfers and RSI searches for WP-500 contact (`$IN[8]`) on both fixtures.

The repository stores the calibration SRC/DAT in `controller/krl/R1/Program/RSI/`, the Ethernet
configuration in `controller/rsi_config/` and the shared KRL helpers in `controller/krl/R1/Program/UTILS/`.
- `RSI_Probe_Calibration.src` and `RSI_Probe_Calibration.dat` (module `RSI_Probe_Calibration`) with
  the shared `PROBE_SEARCH()` and local `READ_JOB()`.
- The caller creates only `RSI_ProbeMotion.rsi`. The Probe runtime export passed static review. The operator's earlier confirmation covered the then-current program and context, not deployment of the operation-only reader. Equipment acceptance remains separate (see [hardware setup](../hardware_context/HARDWARE_SETUP.md)).
- All three programs share `REMOUNT_SHARE.src`, `READ_POS.src`, `READ_FRAME.src`, `JOB_IO_STATUS.src` and `JOB_NOTIFY.src`. Both probe programs also use `READ_PROBE_STEPS()` in the Calibration SRC.

PC side: Combined Generate and Sampling require current scan-qualified Precise placements of both SPH25 and EG22, the measuring TCP and the selected Search Feed. Neither Rough placement nor a calibration-derived sphere centre alone qualifies. There is no separate requirement for an applied calibration record. Sampling binds the generated combined path, measuring setup, SPH25 instance and accepted placement, and EG22 owner, session-local placement revision, transform matrix and current CAD. A replacement at the same pose is not the sampled mounting.
The worker runs `sampleProbeCalibrationRsi` on the submitted motion. With RSI connected, the PC writes
`C:/RoboCrapJobs/shared_data.txt`, installs the numbered profiles without permission, checks the matching
operation/job acknowledgement, current fixture and tool inputs and live file digest, then publishes the sampled archive and arms the record. This local confirmation is not a KRL read or motion permission.

## AUT EXT start

*Start Calibration* requires the selected, current measured combined job, its installed RSI table and current PLC Run conditions.
SceneJobController opens the attempt through RobotProgramRun, which retains the operation, sampled job ID and execution UUID. SceneJobController checks the live file against its sampled SHA-256 before RobotProgramRun requests program 1.
For a new Start, the PLC sends PGNO 0 and `CELL.SRC` calls `RSI_Probe_Calibration ( )` in CASE 0 (`controller/krl/R1/cell.src`). After a Passive STOP, acknowledge the message on the smartPAD before using *Resume* to continue the same attempt.
A new start requires `$IN_HOME`, because the program
begins with `PTP HOME` and in AUT EXT there is no BCO run; after a `StepLimit` end or a missed search
the robot can stand near the sphere or gauge (at the search start after a missed touch), so jog it clear in T1, select CELL and
make its BCO run to HOME before the next Run. CELL runs the program at override 100 %; the PTP velocity comes from
`INIT_PTP_VEL` (10 % in AUT EXT) and the transfers from the job file. RSI Sampling must run in the same
RoboCrap session before a new Run. A file retained for recovery is not a prepared job for a new Start. Without the file the program returns after the initial HOME. Use the [RSI power settings](../hardware_context/HARDWARE_SETUP.md#power-settings-for-rsi).

## Frames and motion

KRL: `$BASE=$NULLFRAME` (BASE = WORLD; `$ROBROOT` is zero in the archived machine data),
`$TOOL=ToolFrame` from the job file (the measuring flange-to-TCP transform of the sampled path, not a
`TOOL_DATA` entry), `$IPO_MODE=#BASE`, `$ORI_TYPE=#CONSTANT` (the probe orientation is fixed within
each pass), `$VEL.CP`/`$ACC.CP` from the job file (0.015 m/s and 0.100 m/s² for non-search LIN/CIRC
in the combined Calibration job), `$ACC_AXIS[1..6]` = 20 % for every PTP of the session. The PTP
velocity comes from `INIT_PTP_VEL ( )` (standalone `controller/krl/R1/Program/UTILS/INIT_PTP_VEL.src`),
called after `BAS (#PTP_PARAMS,20 )` of the first `PTP HOME`, which is plain KRL, not an inline form:
`$VEL_AXIS[1..6]` = 100 % in T1 (limited by the controller to 250 mm/s) and the local `PtpVelAuto` (10 %) in
AUT EXT, AUT and T2. Every later PTP, including the final `PTP XHOME`, keeps it. In AUT EXT CELL sets
the program override to 100 %, so `$VEL.CP` specifies the commanded transfer feed (15 mm/s for the current combined job).
XYZ are mm; ABC are principal Z-Y-X Euler angles in
degrees. POSCORR1 uses RefCorrSys = World; a search stream carries only X/Y/Z increments.

Each Search moves inward from a start pose 3 mm outside the nominal ball-centre contact pose.
On SPH25 the outward normal runs radially from the sphere centre to the contact. On EG22 it
points along the mounted gauge’s negative Y axis for face A and positive Y axis for face B.
The planned ball centre at contact is one physical ball radius outward from the selected face point. At 1 mm/s the PC commands 13 rising 4 ms intervals over 0.026 mm, then full feed through
nominal contact. On a miss it brakes over the last 0.026 mm of the 5 mm line and sends 50 settle zeros.
Each XYZ increment differences consecutive six-decimal WORLD offsets. ABC remain zero.

## Probe RSI context

After a successful RSI_RESET, Calibration writes 1 to `$SEN_PINT[4]` and 0 to `$SEN_PINT[5]`. Scan writes 2 and 0 respectively. Both pass their expected operation to PROBE_SEARCH. The reviewed Probe graph sends raw input 8 on Ethernet input 4 and operation register 4 on Ethernet input 5. Either contact or PC Stop must end MOVECORR independently of Start.

KRL clears `$SEN_PINT[1..3]` at the start of the program. Each search reads `$POS_ACT` (which
triggers an advance run stop, so the robot stands at the search start), ends the program if `$IN[8]`
is already TRUE, writes the touch number to `$SEN_PINT[3]`, calls `RSI_ON(#RELATIVE)`, waits
`WAIT SEC 0.012` with `$SEN_PINT[1]=0` (one 12 ms interpolation cycle, the wait resolution of
KSS 8.3), checks the expected mode, touch number and inactive input again, sets `$SEN_PINT[1]=1`, calls `RSI_MOVECORR()`, reads `$IN[8]`, clears `$SEN_PINT[1]` and
calls `RSI_OFF()`. Without the wait the controller sends no Start = 0 packet between `RSI_ON` and
`$SEN_PINT[1]=1` (`RSI_Probe_Check` capture, 2026-11-11). Value assignments and `IF` conditions run in
the advance run (KUKA Robot Programming 1, "Computer advance run"); the `$POS_ACT` read makes the
`$IN[8]` check independent of how far the advance run got with `$ADVANCE=0`.

## PC behavior

For the common RSI lifecycle and 4 ms cycle timing, see [RSI Motion](../../controller/rsi_config/RSI_Motion.md#context-lifecycle-and-cycle-timing). The combined job holds
one Search profile per sampled touch. For the M5 reference route, 1–48 are Calibration, 49–92 Verification and 93–124 EG22. Older jobs retain the numbering in their own `plan.csv`.

- Probe packets require the selected Operation, a positive decimal TouchIndex and a single Touch of 0 or 1. A contact also requires finite actual axes A1–A6.
- Installing the typed Calibration table enters Prepared. Start high receives zero increments, Stop 1 and Result 0 until the GUI has the matching PLC Start reply and running feedback for program 1. Permission binds the installed operation and ID to the recorder UUID.
  With APPL_RUN and `$PERI_RDY` high, `$STOPMESS` high or `$PRO_ACT` low holds the stream position, including at takeover. Repeated stop feedback keeps the hold. After acknowledgement on the smartPAD, Resume requires fresh I/O, step IDLE, `$PRO_ACT` low and `$STOPMESS` clear. Resume restores permission after the matching reply, a non-idle
  PLC Resume step and RESUMED for program 0 with APPL_RUN, `$PRO_ACT` and `$PERI_RDY` high, PGNO_REQ low and `$STOPMESS` clear. Unrequested continuation fails the attempt. For the same unfinished SEARCH the PC starts
  from rest over the distance remaining after its last successful write. A short remainder uses a triangle.
  A detected touch gets no further inward travel. Holds consume no travel or settle entries.
  Closure revokes the table. Start = 0 keeps a revoked table revoked.
- With run permission, a moving reply uses `profiles[TouchIndex - 1]` for both initial and resumed Search.
  The logical size is the initial moving cycle count plus 50 settle cycles. An invalid Search number or
  malformed installation gives zero correction, Stop 1 and Result 0 on Start-high.
- The guarded table admits SEARCH numbers in order, starting at 1. The next SEARCH requires a
  detection for the previous one. A repeated or skipped SEARCH revokes permission.
- After replying, the device reports the first Start 1, Touch 1 detection with `AIPos` for each
  admitted SEARCH through `RsiDevice::touchDetected`. It records the phase of the preceding successful
  reply on that touch when the IPOCs are consecutive and the packet reports no delay. An unanswered
  interval or ambiguous STOP boundary yields unknown. Only a whole cruise interval qualifies for fitting.
  A failed attempt retains its available detections and capture. Prepared tables emit no detections.

## shared_data.txt

The controller reads `/RoboCrapJobs/shared_data.txt` after `REMOUNT_SHARE()`, from the PC share `C:/RoboCrapJobs/`. The sampled record stores the SHA-256 of the serialized file in `inputs.shared_data_sha256`. Live export uses the same byte array. A failed export publishes no new sampled folder and leaves the recorder unarmed. Earlier completed archives survive. The PC also checks the working bytes on Resume; continuation of the loaded step loop is not a fresh program entry. The PC writes CRLF rows, `;` separators, six-decimal reals (XYZ in mm, ABC in degrees) and decimal integer S/T:

1. `1` alone identifies Combined Calibration. There is no format version.
2. ToolFrame: flange-to-TCP XYZABC, without S/T.
3. `$VEL.CP` in m/s: the Generate transfer feed (mm/s) / 1000.
4. `$ACC.CP` in m/s²: the Generate transfer acceleration (mm/s²) / 1000.
5. The sampled step count M, 1–600.
6. M steps, each a row `kind;touch` followed by:
   - kind 1 PTP and kind 2 LIN: one row `X;Y;Z;A;B;C;S;T`, the target;
   - kind 3 CIRC: the auxiliary point row, then the target row, both with the target's S/T;
   - kind 4 SEARCH: no further row; touch is the one-based global touch number from the sampled plan;
   - kind 5 HOME: no further row.

   touch is 0 for every kind except 4.

Every target is the saved animation TCP of the step's end point, reproduced within 0.0001 mm and
0.000001 in the rotation entries after six-decimal rounding; S/T come from its saved joints. The
CIRC auxiliary point lies on the start shell (sphere of radius contact distance + 3 mm) halfway
along the arc, with the target's orientation.

After initial HOME, `READ_JOB()` requires exactly `1\r\n` before ToolFrame. Both rates must
be positive and within `$VEL_MA.CP` and `$ACC_MA.CP` respectively. The reader checks 1–600
steps before indexing, kinds 1–5, consecutive SEARCH numbers from 1, touch 0 otherwise
and exactly one final HOME. A failure returns before applying job data or calling `RSI_CREATE`.

### Shared reader checks

With exclusive file access, `OPEN_JOB` remounts the share and opens the file in binary read mode.
`JOB_HEADER` checks the program's own ASCII digit, CR and LF separately with synchronous
`krl_fgetc`. A failed read or different byte rejects the header without reading payload.
Every numeric `krl_fscanf` requires `RET1==#DATA_OK`, not a hit count. Check principal ABC
(absolute limits 180°, 90°, 180°), S in 0–7 and T in 0–63 for poses with S/T.
Conversion status alone does not establish exact payload row boundaries.

Stop reading on failure. Only a valid payload proceeds to the tail: accept CR or LF until a
non-successful `krl_fgetc` reports `MSG_NO=-4`. Reject any other byte or error. Close each
opened handle once, including on header rejection. A close error fails the job independently.
Log the failing operation and available status in Logbuch before cleanup; notifications never
authorize motion. Follow the [reader-only checks and paired deployment](../WORKFLOW_VALIDATION.md#shared-job-readers-and-deployment)
for the desktop, all three modules and helpers. Repeat Sampling before use.

The PC removes the file with the other released controller exports at startup, accepted job replacement
(Chamfer, Planar or Sphere Scan or Calibration), source invalidation and orderly shutdown. Recovery retains ownership
until release. A removal failure is reported and blocks replacement. With the file absent KRL stops after HOME.

## KRL flow and failures

After HOME and `READ_JOB`, the program executes steps 1 to M, or 1 to `StepLimit` when the DAT value
`StepLimit` is between 1 and M−1 (set it on the smartPAD; 0 executes all steps):
- `$IN[8]` already TRUE at a search start (the rising-edge STOP could not detect the touch): the
  program ends without moving.
- A clean miss after successful `RSI_OFF` retracts by LIN to the saved search start and returns.
- A failed `RSI_ON` or `RSI_OFF` returns immediately without another motion command.
- When `StepLimit` ends the loop right after a search, the program executes the same LIN back to
  the search start and ends.
- Neither end commands a return HOME. After a missed touch the robot stands at the search start near the active fixture: jog it
  clear in T1 before the next start, because the program begins with `PTP HOME`.

The archived `plan.csv` lists the search step of each touch in `search_step`. In the exported job,
a search step plus one includes its retract. For a limited first pass, read the last intended
touch's `search_step` from that job's plan and include its retract. The M5 first pass contains six touches.

## Plan, packet and touch files

Calibration RSI Sampling saves `plan.csv`, `shared_data.txt` and format-1 `session.json` with outcome `sampled` in its own timestamped calibration folder.
Each **Start Calibration** opens one execution session. Passive STOP and Resume belong to that session.
Leaving AUT EXT or the first stale PLC feedback before confirmed completion fails the session and revokes corrections. Fresh feedback cannot resume a failed attempt. Fresh Start permits drive preparation. From takeover, drive loss or unexplained APPL_RUN loss requires T1 recovery and a new attempt. RobotProgramRun must be in its running phase with no command pending when a subsequent PLC I/O frame
shows PGNO_REQ and PRO_ACT on, APPL_RUN off, step IDLE and IN_HOME on, with `$PERI_RDY` high, `$STOPMESS` clear and the PLC runner reporting Finished. P00 can clear APPL_RUN before raising PGNO_REQ. Wait through that frame only if every other handover condition except Finished holds. Recheck all conditions at PGNO_REQ. The PC must observe X1.1 low during the acknowledged application, then high and still high at CELL handover. Resume reports program 0 and preserves the original program 1 and both observations locally. A shortened StepLimit never sets output 2. The KRL program clears it before INI and sets it only after executing the validated final HOME and WAIT SEC 0.
`calibration_completion.json` preserves the PLC evidence. The fit requires the complete ordered finite detection
sequence, current sampled sources and the final capture acknowledgement for the same job and execution UUID.

After the run ends, the recorder requests the remaining RSI capture and writes the session under
`records/yyyy-MM-dd_HH-mm-ss_calibration`, with `_failed` on error. The folder contains the
sampled plan, a copy of the exported job and `session.json`. `plc.csv` contains available PLC
rows. When there is a capture, `rsi.csv` and `rsi_timing.csv` cover the individual searches.
A failed start can produce a session before any RSI traffic or touch.

After failure, hold the file and table until capture closure and a fresh connected PLC frame with
no pending command, step IDLE, APPL_RUN off and state neither Running nor Interrupted. RSI must be connected and idle.
Outside AUT EXT, PRO_ACT must also be off. Release clears the job; startup does not reconstruct the interrupted attempt. Repeat Start requires fresh Sampling.

`touches.csv` keeps the first reported joint angles per detected touch, including on failure.
A computed fit supplies `residual_sets.csv`. A successful session stores the result, including verification and both fitted contact distances, in `session.json`. Review requires a successful archive write matching kind, sampled job ID and execution UUID. Retry uses the same acquisition.

Reassign rechecks the sampled measuring setup and both Precise fixtures, including EG22 mounting and CAD. Commit the reviewed flange ball centre, calibration-time sphere centre, G1/G2 effective radii, length reference and statistics together with the actual execution folder basename. Preserve measuring ABC. Move SPH25 without changing its prior Scan qualification or measured points. Do not refit or use rounded archive values. Cancel or failed commit leaves the accepted calibration unchanged.

`python -I python/calibration/calibration_fit.py records/<folder>` is the independent analysis entry point for the plan and touch angles. See the [record format](../code_context/RECORDS_FORMAT.md).

## Controller evidence and outstanding cases

See [Confirmed results](../WORKFLOW_VALIDATION.md#confirmed-results) for the normal combined
execution. All detections can be present after the last SEARCH but before the final retract,
retreat and HOME. Check that this
early return cannot pass the terminal HOME and fresh X1.1 requirements.

- Whether POSCORR1 starts each search from zero is unresolved; operation with large limits did not establish this.
- Persistence of the `INIT_PTP_VEL` velocity and `$ACC_AXIS` = 20 % across RSI calls for PTP moves between passes remains unmeasured.
- Sampling checks the rounded Search extension through the 2 mm overtravel with seeded IK, joint speeds
  and applicable fixture clearances. Dry Run shows only the prefix through nominal contact; physical overtravel remains unverified.
- Braking distance after ExitMoveCorr at 1 mm/s.
- Retraction to `SearchStart` after a missed search on the installed revision.
