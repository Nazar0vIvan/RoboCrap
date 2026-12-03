# RSI_Probe_Calibration run: controller/PC contract

The probe sphere calibration session on the robot: HOME, then the steps of the calibration path
generated in the Calibration submode (48 sphere calibration, 44 sphere verification and 32 EG22 touches for the reference fixtures),
executed by KRL as PTP, LIN and CIRC transfers and RSI searches for WP-500 contact (`$IN[8]`) on both fixtures.

The repository stores the calibration SRC/DAT in `controller/krl/R1/Program/RSI/`, the Ethernet
configuration in `controller/rsi_config/` and the shared KRL helpers in `controller/krl/R1/Program/UTILS/`.
- `RSI_Probe_Calibration.src` and `RSI_Probe_Calibration.dat` (module `RSI_Probe_Calibration`) with
  the shared `PROBE_SEARCH()` and local `READ_JOB()`.
- The caller creates only `RSI_ProbeMotion.rsi`. The Probe runtime export passed static review. The operator confirms the installed program and context match the repository. Equipment acceptance remains separate (see [hardware setup](../hardware_context/HARDWARE_SETUP.md)).
- `REMOUNT_SHARE.src`, `READ_POS.src` and `READ_FRAME.src`: the helpers of
  `RSI_Chamfer`.

PC side: "RSI Sampling" in Measuring mode, Calibration submode, calls
`SceneMachiningPreparation::prepareCalibration` (`src/application/scene/scenemachiningpreparation.cpp`),
which runs `sampleProbeCalibrationRsi` (`src/trajectories/probe/probersistream.cpp`) on the saved
calibration path and archives its plan and controller file. With current measured SPH25 and EG22
placements and a connected RSI socket, preparation atomically writes the archived bytes to
`C:\RoboCrapJobs\shared_data.txt`, arms the same job and queues its numbered table and ID for
`RsiDevice`. Synthetic or disconnected sampling ends after archiving.

## AUT EXT start

*Start Calibration* requires the selected, current measured combined job, its installed RSI table and current PLC Run conditions.
Preparation opens the execution session, writes the operation, job ID and execution UUID to `scan_in_progress` and checks the live file against its sampled SHA-256 before requesting program 1.
After a Passive STOP, acknowledge the message on the smartPAD before using
*Resume*. The PLC sends PGNO 0 and `CELL.SRC` calls `RSI_Probe_Calibration ( )` in CASE 0 (`controller/krl/R1/cell.src`).
A new start requires `$IN_HOME`, because the program
begins with `PTP HOME` and in AUT EXT there is no BCO run; after a `StepLimit` end or a missed search
the robot can stand near the sphere or gauge (at the search start after a missed touch), so jog it clear in T1, select CELL and
make its BCO run to HOME before the next Run. CELL runs the program at override 100 %; the PTP velocity comes from
`INIT_PTP_VEL` (10 % in AUT EXT) and the transfers from the job file. RSI Sampling must run in the same
RoboCrap session before Run (the PC deletes the job file at start-up; without it the program returns
after HOME). The archived sphere-only session (485 steps) took 16 min 41 s in AUT EXT and needs the PC power settings
of `docs/hardware_context/HARDWARE_SETUP.md` "Power settings for RSI".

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

Each search starts at the touch's start pose, 3 mm outside the nominal contact on the outward
sphere normal. At 1 mm/s the PC commands 13 rising 4 ms intervals over 0.026 mm, then full feed through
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

The PC uses the RSI exchange described in `RSI_Chamfer_CONTRACT.md`. The combined job holds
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

The controller reads `/RoboCrapJobs/shared_data.txt` after `REMOUNT_SHARE()`, from the PC share `C:/RoboCrapJobs/`. The sampled record stores the SHA-256 of the serialized file in `inputs.shared_data_sha256`. Live export uses the same byte array. A failed export leaves the sample folder available and the recorder unarmed. Version 4, CRLF rows, `;`
separators, six-decimal floats and decimal integer S/T:

1. `4;1` identifies job format 4 and operation 1 (Calibration).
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

`READ_JOB()` reads the first row with `%d;%d` and requires `#DATA_OK`, `State.HITS==2` and `4;1`. On failure it closes the file and returns before reading ToolFrame. Deploy the PC writer and both KRL readers together and repeat Sampling.

The payload requires a step count of 1–600, kinds 1–5, `#DATA_OK`,
the exact formatted conversion count (1 per scalar, 2 per command, 6 per FRAME and 8 per POS),
and S in 0–7 / T in 0–63 for every POS row (`READ_POS`). Each command read starts with kind 0 and touch −1.
SEARCH indices must be consecutive from 1. Other kinds require touch 0. HOME occurs exactly once as the last command. Every
input failure returns after HOME and before `RSI_CREATE`. The file is closed before `READ_JOB`
returns; the next run's `REMOUNT_SHARE` closes a file left open.

The PC removes the file with the other released controller exports at startup, accepted job replacement
(chamfer, Scan, Calibration or test LIN), source invalidation and orderly shutdown. Recovery retains ownership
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
Leaving AUT EXT or the first stale PLC feedback before confirmed completion fails the session and revokes corrections. Fresh feedback cannot resume a failed attempt. Fresh Start permits drive preparation. From takeover, drive loss or unexplained APPL_RUN loss requires T1 recovery and a new attempt. ProbeRun must be in its running phase with no command pending when a subsequent PLC I/O frame
shows PGNO_REQ and PRO_ACT on, APPL_RUN off, step IDLE and IN_HOME on, with `$PERI_RDY` high, `$STOPMESS` clear and the PLC runner reporting Finished. P00 can clear APPL_RUN before raising PGNO_REQ. Wait through that frame only if every other handover condition except Finished holds. Recheck all conditions at PGNO_REQ. The PC must observe X1.1 low during the acknowledged application, then high and still high at CELL handover. Resume reports program 0 and preserves the original program 1 and both observations locally. A shortened StepLimit never sets output 2. The KRL program clears it before INI and sets it only after executing the validated final HOME and WAIT SEC 0.
`calibration_completion.json` preserves the PLC evidence. The fit requires the complete ordered finite detection
sequence, current sampled sources and the final capture acknowledgement for the same job and execution UUID.

After the run ends, the recorder requests the remaining RSI capture and writes the session under
`records/yyyy-MM-dd_HH-mm-ss_calibration`, with `_failed` on error. The folder contains the
sampled plan, a copy of the exported job and `session.json`. `plc.csv` contains available PLC
rows. When there is a capture, `rsi.csv` and `rsi_timing.csv` cover the individual searches.
A failed start can produce a session before any RSI traffic or touch.

After failure, hold the file, table and marker until capture closure and a fresh connected PLC frame with
no pending command, step IDLE, APPL_RUN off and state neither Running nor Interrupted. RSI must be connected and idle.
Outside AUT EXT, PRO_ACT must also be off. Startup honors the same marker. Release clears the job. Repeat Start requires fresh Sampling.

`touches.csv` keeps the first reported joint angles per detected touch, including on failure.
A computed fit supplies `residual_sets.csv`. A successful session also stores the fitted values
in `session.json`. `python -I python/calibration/calibration_fit.py records/<folder>` repeats
the fit from the plan and touch angles. See the [record format](../code_context/RECORDS_FORMAT.md).

## Verified on the controller

Runs of 2026-11-11 with `StepLimit` = 10 (plan id `20261111_150029_843`, touches 1–3) and 58
(`20261111_152601_386`, the first pass G1, touches 1–19), user-authorized:
- The SRC and DAT compile and run, including the 600-element DAT arrays, `$POS_ACT` into E6POS,
  the PTP/LIN/CIRC steps with `$ORI_TYPE=#CONSTANT` and the `StepLimit` end with `LIN SearchStart`.
- All 22 searches stopped on `$IN[8]`; `Touch` arrives as 0/1 through DIGIN1.Out1, which also feeds
  OR1.
- Every search is preceded by exactly 3 Start = 0 packets (the 12 ms wait), and each search played
  its own stream.
- Detection 781–846 cycles after the search start; every touch was found in the capture.

The context uses large POSCORR1 limits (user, 2026-11-11), so these runs do not show whether
POSCORR1 starts every search from zero; with those limits it does not matter.

Full session in AUT EXT, 2026-11-14 (plan id `20261114_170013_165`, started from RoboCrap through
the PLC, PTP 5 %, transfers 10 mm/s, override 100 %): 485 steps in 16 min 41 s, 158 searches all
stopped on `$IN[8]`, touch numbers 1–158 once each, detection 770–863 cycles after the search start.

## Not yet verified on the controller

- Combined execution and recovery. An early return at the last SEARCH can provide all
  planned detections before the final retract, retreat and HOME. Commissioning must establish that terminal HOME feedback
  plus the recorded X1.1 transition distinguishes that return. Verify full route and last-Search cutoff with the installed revisions.
- That the `INIT_PTP_VEL` velocity and `$ACC_AXIS` = 20 % are kept through the RSI calls for the PTP
  moves between passes (the first pass has no such PTP after a search); the full AUT EXT session of
  2026-11-14 showed no visible difference, nothing was measured.
- Sampling checks the rounded Search extension through the 2 mm overtravel with seeded IK, joint speeds
  and applicable fixture clearances. Dry Run shows only the prefix through nominal contact.
- Braking distance after ExitMoveCorr at 1 mm/s.
- A missed search and its `LIN SearchStart` exit (no search missed so far).
