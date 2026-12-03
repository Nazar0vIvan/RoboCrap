# RSI_Chamfer nominal run: controller/PC contract

The application archives nominal hole and straight-edge jobs. The repository reader accepts job versions 2 and 3. The T1 exchange below describes historical operation.
The KRL sequence is HOME, PTP PsIn, LIN LeadStart, lead-in / machining / lead-out
under RSI, LIN PsOut and HOME. Only completed RSI permits return. Force correction is disabled.

The repository stores the SRC/DAT in `controller/krl/R1/Program/RSI/`, the Ethernet configuration
in `controller/rsi_config/` and the shared KRL helpers in `controller/krl/R1/Program/UTILS/`.
- `RSI_Chamfer.src` and `RSI_Chamfer.dat`: the KRL program (module `RSI_Chamfer`)
  with its local `READ_JOB()` file reader.
- After a successful RSI_RESET, Chamfer clears `$SEN_PINT[4]`, writes 3 to `$SEN_PINT[5]` and creates only `RSI_ChamferMotion.rsi`. Before RSI_ON and on return from MOVECORR it requires operation 3 in register 5 and TouchIndex 0 in register 3. The Chamfer runtime export passed static review. The operator confirms the installed program and context match the repository. Equipment acceptance remains separate (see [hardware setup](../hardware_context/HARDWARE_SETUP.md)).
- `RSI_EthernetConfig.xml`: the Ethernet configuration.
- `REMOUNT_SHARE.src`, `READ_POS.src` and `READ_FRAME.src`:
  together with `INIT_PTP_VEL.src`, shared KRL helpers required as separate SRC files on the controller. The first routine of
  an SRC file is global without the `GLOBAL` keyword. The current program does not call
  `CLOSE_FILES.src`.

PC side:
- `src/trajectories/chamfer/chamferrsistream.cpp`: computes the corrections.
- `src/application/scene/scenemachiningpreparation.cpp`: RSI Sampling and the archived v3 job.
- `src/devices/rsi/rsidevice.cpp`: the UDP partner.

## Frames

KRL sets `$BASE=$NULLFRAME`, so BASE coincides with WORLD. The application's numerical
poses are robot-base-relative; using them unchanged also requires robot-base/WORLD alignment.
This SRC does not set or read `$ROBROOT`; it does not establish that additional alignment.
KRL sets `$TOOL` from ToolFrame:
the flange-to-TCP transform saved with the sampled path (the collet frame combined
with the TCP), not a `TOOL_DATA` entry. `$LOAD` is not set by the program; the load
data already active on the controller stays in effect. XYZ are in mm.
ABC are Z-Y-X Euler angles in degrees. POSCORR1 uses RefCorrSys = World. Each relative
A/B/C offset defines a rotation in WORLD axes at the TCP. Compose its rotation matrix
before the preceding TCP rotation matrix; do not add the offset to absolute TCP Euler angles.

## Historical T1 signals

ETHERNET1 exchanges these signals with the PC at 172.31.1.47:5555 (sensor type
ImFree). The KR C4 RSI interface is 172.31.1.147/24 on the KLI, cabled directly to the PC's
USB network adapter ("KRC4-Direct"); no switch may be in this path: the D-Link DGS-1005P held
requests for up to 19 ms in historical measurements. The PC captures the request XML, decodes AIPos and checks Delay for program 3. The [specialized context](../../controller/rsi_config/RSI_Motion.md) gates corrections on local Start and connects all five Ethernet inputs.

| Direction | Port | XML | Connection |
| --- | --- | --- | --- |
| Controller → PC | In1 | `Start`, BOOL | SEN_PINT1 reads `$SEN_PINT[1]` |
| Controller → PC | In2 | `Result`, LONG | SEN_PINT2 reads `$SEN_PINT[2]` |
| Controller → PC | In3, In4, In5 | `TouchIndex`, `Touch`, `Operation` | Register 3 (0), raw input 8 (telemetry only), register 5 (3) |
| PC → controller | Out1..6 | `RKorr.X/Y/Z/A/B/C`, DOUBLE, HOLDON 0 | Six Start-controlled switches feed POSCORR1 CorrX..CorrC |
| PC → controller | Out7 | `Stop`, BOOL, HOLDON 1 | STOP1, Mode ExitMoveCorr |
| PC → controller | Out8 | `Result`, LONG, HOLDON 1 | MAP2SEN_PINT1 writes `$SEN_PINT[2]` |

KRL owns `$SEN_PINT[1]`:
- It is cleared at the start of the program.
- It is set to 1 immediately before `RSI_MOVECORR`.
- It is cleared after `Completed` has been read.

`$SEN_PINT[2]` is written every cycle by the PC's Result through
MAP2SEN_PINT1. It keeps its value after the program ends, so KRL clears it at the start
of the program; a previous run's Result 1 cannot then count as completion.
Only Result 1 with Operation 3 and TouchIndex 0 and a successful `RSI_OFF()` allow LIN PsOut
and the return HOME.

RSI calls use the documented defaults: `RSI_CREATE` activates the container, `RSI_ON(#RELATIVE)`
runs in `#IPO_FAST` and `RSI_MOVECORR()` stops with `#RSIBRAKE`. There is no container ID or
`RSI_DELETE`: `RSI_RESET()` at program start deletes every container left by an earlier run.
`RSI_ON`/`RSI_OFF` act on all created containers, so any other RSI program on this controller
must also start with `RSI_RESET()`.

## Program 3 in AUT EXT

CELL acknowledges binary PGNO 2 and calls `RSI_Chamfer`. The program clears normal completion at entry, checks the complete job before HOME, applies `INIT_PTP_VEL` after BAS for each HOME, and sets completion only after exact final HOME and `WAIT SEC 0`. The PC keeps Y2.0 off through the approach. Program 3 requires the matching installed External job, current measured Precise placement and AUT EXT Start conditions. Eligible External Sampling records `spin_up_s` from `settings/chamfer_execution.json` in the sampled inputs. The delay must be finite, positive and at most 86,400 s. Zero disables Start. Before requesting program 3, the PC rechecks the source and live `shared_data.txt` digest and rereads the delay. A changed or invalid delay blocks dispatch and requires fresh Sampling.

At LeadStart, Start high with Operation 3, TouchIndex 0 and Result 0 requests spindle ON. Each masked Y2.0 write requires the matching version-1 WRITE_IO reply for the active attempt with the requested bit. Spin-up starts on confirmed ON. The first eligible request after expiry consumes entry zero. During either transition the table index stays fixed. Complete UDP writes consume the archived increments and all settling zeros once. At the end, confirmed OFF precedes Result 1, a later Result 1 echo precedes Stop, and Start falling closes the exchange. A 3 s transition deadline and 1 s echo/exit deadline bound the waits. Missing or late cycles fail the attempt. After success may have reached the graph, failure revokes PC corrections and requires a fresh zero echo before a failure Stop. Program 3 has no Resume. From takeover, drive loss, `$STOPMESS`, loss of `$PRO_ACT` or unexplained APPL_RUN loss fails the attempt even at HOME. The first stale PLC feedback before confirmed completion also fails it. With APPL_RUN low, wait for PGNO_REQ and Finished only if all other handover checks already pass, including fresh X1.1, confirmed OFF and normal RSI exit. Recheck them at PGNO_REQ. The native `isp/RoboCrapPLC/` project clears Y2.0 and discards pending requests while disconnected. An output image records the command to the H100. Installed spindle response, braking, loss and retreat require commissioning.

## Historical stream-zero PC behavior

The PC excludes Chamfer from the standalone Test LIN sender. An eligible External sample installs a typed Chamfer table in Prepared. The following handshake describes the archived T1 exchange.

The controller sends one `<Rob>` packet per 4 ms cycle. The PC echoes the IPOC of the newest
valid request read in each receive callback. A reply can miss the controller's deadline.
For numbered probe jobs the capture additionally identifies successful writes, Search progress, restart replies
and the phase preceding a first detection. The Calibration and Scan contracts define those fields for numbered SEARCH.
The receive/reply path writes no console output. The 2026-10-21 captures
showed log lines delaying replies past the controller's acceptance time, so the controller
used zero while the PC had already advanced to the next correction.

- **Start = 0:** zero corrections, Stop 0, Result 0, and the stream index returns to the first correction.
- **Start = 1 with a stream:** one correction per packet, Result 0, Stop 0. The stream ends with 50 zero corrections so the robot settles.
- **After the last correction:** zero corrections with Result 1, until a packet echoes Result = 1.
- **Then:** zero corrections with Result 1 and Stop 1, until Start returns to 0.
- **Start = 1 without a stream:** zero corrections with Stop 1 and Result 0. RSI_MOVECORR ends, and KRL performs no return motion.

Chamfer Sampling retains the checked nominal increments for eligible External promotion. Internal and disconnected samples leave the idle sender and its recorder in place.
For an independently installed test LIN table, the first accepted Start = 1 request sends increments[0].
Subsequent requests send successive increments. While empty, Start = 1 sends Stop 1 and Result 0.
Before clearing/installing, the device discards requests already buffered in its socket without
replying or advancing either stream; outgoing accepted-peer rows remain in the outgoing capture.
It resets the learned UDP source port, learning it again from a
subsequent valid request. Configured addresses and the bound socket remain available.
A prepared Chamfer table without motion permission answers Start-high with zero correction, Stop 1 and Result 0.

Offsets are written with six fixed decimal places. Initialize reconstruction from the
six-decimal exported LeadStart XYZABC. Subtract the preceding reconstructed position from
the desired position. Multiply the desired rotation by the preceding reconstructed rotation's
transpose, then extract Z-Y-X ABC from that relative rotation. Round all six offsets,
add XYZ to the preceding position and compose the rounded offset rotation before the
preceding rotation. Reject a nonfinite result or a TCP residual above 0.0001 mm / 0.000001
rotation entries before appending the offset. Use the composed pose for the next offset.

Run the existing checked TCP IK/FK on the rounded initial pose and every reconstructed
pose. Check joint positions, rated joint speeds and XYZ acceleration over 0.004 s,
including the transition to zero velocity. Retain the composed pose for the next
offset and the checked joint configuration for the next IK. At the endpoint require
the saved LeadEnd Status and nearest 360-degree joint representatives (each angle
difference below 180 degrees); TCP accuracy uses the residual checks above.
Turn encodes angle signs, so it is not compared as a revolution count.

The summary's mm value is the maximum absolute X, Y or Z displacement from LeadStart.
Its degree value is the maximum shortest rotation angle from LeadStart, in [0, 180].
It is an orientation diagnostic; it neither counts full revolutions nor specifies MaxRotAngle.

## Run records

A successful sample writes `plan.csv`, the exact v3 `shared_data.txt` and finally `session.json` in a
collision-safe `yyyy-MM-dd_HH-mm-ss_chamfer` folder under `ROBOCRAP_RECORDS_DIR` (default `records/`).
The manifest records the job ID, the job byte digest, outcome `sampled` and zero recording duration.
The worker retains the selected motion and its source snapshot. Before publication the application rechecks the selection,
robot/tool revision and, for straight jobs, the bound CAD file and accepted placement. The first pending invalidation rejects the archive.

`plan.csv` starts with the time-zero TCP and joints. Each motion row gives the analytical target,
joints checked against the pose reconstructed from rounded corrections, and the increment.
The final 50 settling cycles are counted in `session.json`. Historical executed sessions additionally contain
`rsi.csv`, `rsi_timing.csv` and available PLC rows. Their recording interval spans the first and last stored
RSI requests. A capture ending before the Result 1 echo has outcome `failed`. See the [record format](../code_context/RECORDS_FORMAT.md).

Example request and reply (values illustrative):

    <Rob TYPE="KUKA"> ... <Start>1</Start><Result>0</Result><IPOC>123456</IPOC></Rob>
    <Sen Type="ImFree"><RKorr X="0.020000" Y="-0.000312" Z="0.001000" A="0.000000"
      B="0.000000" C="0.012000" /><Stop>0</Stop><Result>0</Result><IPOC>123456</IPOC></Sen>

## shared_data.txt

Chamfer Sampling writes this file in the archive. Eligible External promotion atomically writes the same bytes to `C:/RoboCrapJobs/shared_data.txt` before queuing the checked stream at index zero. The KRL reader uses its own share. Before file access, `REMOUNT_SHARE()`
closes all KRL files from both the robot and submit interpreters (`krl_fclose_all`, `-99`),
removes `/RoboCrapJobs` and reconnects it to `//192.168.2.100/RoboCrapJobs` (KR C4 Windows
interface 192.168.2.200) using the
configured share credentials. Unmount error `-2` permits a fresh mount attempt; other
cleanup errors abort. The helper returns TRUE only when the final mount reports
`#DATA_OK`; only then does `READ_JOB()` open `/RoboCrapJobs/shared_data.txt`.
The application writes version 3 for both geometries using eight CRLF rows, `;` separators, six-decimal
floats and decimal integer S/T. XYZ is mm; ABC is principal Z-Y-X in degrees.

1. `3`: format version.
2. PsIn: saved entry staging FK pose XYZABC and its own S/T.
3. LeadStart: initial RSI XYZABC, then its own S/T.
4. LeadEnd: composed final TCP XYZABC, then its own S/T.
5. PsOut: saved exit staging FK pose XYZABC and its own S/T.
6. ToolFrame: saved flange-to-TCP XYZABC, without S/T.
7. `$VEL.CP` in m/s: Generate transfer speed (mm/s) / 1000.
8. `$ACC.CP` in m/s²: Generate transfer acceleration (mm/s²) / 1000.

Generate accepts only transfer speeds in (0, 3000] mm/s and accelerations in
(0, `cartesianAcceleration`] mm/s², that is at most `$VEL_MA.CP` = 3 m/s and `$ACC_MA.CP`
= 10 m/s² from the archived `$machine.dat`. The controller additionally rejects an
assignment above its live `$VEL_MA`/`$ACC_MA` ("Value assignment inadmissible") and stops.

S/T comes from saved animation joints at boundaries 1, 2, 5 and 6 respectively,
using the existing configuration classifier and one local FK per boundary. Turn
sets bits 0-5 for negative A1-A6. The writer checks all four exported
TCP poses against their saved boundary TCPs with 0.0001 mm / 0.000001 rotation-entry
tolerances before writing the archive. A rejected target returns its diagnostic.

`READ_JOB()` (local to the SRC) accepts versions 2 and 3 and accumulates one success flag:
READ_POS and READ_FRAME combine it with their own result (`Ok=Ok AND ...`).
READ_POS reads six REAL and two INT components into a POS initialized with S/T = -1;
#DATA_OK and S in 0-7 / T in 0-63 are required, so a truncated row fails. READ_FRAME
reads ToolFrame's six components. In v3 READ_POS reads all eight fields for each target, including PsOut.
In v2 PsOut copies PsIn XYZ, takes ABC from LeadEnd and reads its own S/T pair from row 5.
Both CP rows require #DATA_OK, one conversion, and a positive value within the corresponding live controller limit.
All four motion targets are POS in DAT. The file is closed before READ_JOB returns,
including after a wrong version; a failed `krl_fclose` also fails the job, and the next
run's REMOUNT_SHARE closes any file left open. Every input failure returns before the initial HOME and
before `RSI_CREATE`. `$VEL.CP`/`$ACC.CP` are assigned before PTP PsIn, so a controller
limit violation also stops before PsIn. A matching app export, SRC/DAT and UTILS
helpers are required together. S/T selects the configuration for PTP; LIN ignores these
fields. No live configuration comparison before RSI_ON is required.

Live-owner cleanup retires an obsolete shared job file at startup, live replacement, invalidation or shutdown,
subject to attempt ownership and recovery. Archive-only requests preserve the idle live job. Missing table confirmation or loss of idle device feedback revokes an idle External job and requires fresh Sampling.

For the historical T1 run, the operator confirmed on 2026-11-21 that the approach matched the preview and the robot retreated
through PsOut and returned to HOME. The RSI capture covers only the streamed part of that run.

## Not yet verified on the controller

- Both runtime exports specify Timeout 10 and Precision 6. Confirm timing and received correction resolution on the installed cell.
- Whether configured POSCORR1 limits cover the intended movement; the summary's shortest-angle excursion is not a MaxRotAngle bound.
- The BOOL spelling the controller sends for Start. The PC accepts `0`/`1` (the 2026-10-21 captures
  contain only these); a packet it cannot decode is kept in the packet capture and not answered.
- Whether a direct `$TOOL` assignment updates the smartPAD active-tool display (`$ACT_TOOL`); it does not affect motion.
- Releasing the T1 Start key during RSI_MOVECORR is not supported. Cancel the program and restart from HOME.
- Whether `krl_fscanf` reports a partially converted FRAME or REAL row as `#DATA_OK`
  (`STATE_T.HITS` would show the converted count), and that `$VEL.CP`/`$ACC.CP` keep their
  assigned values through the RSI calls up to LIN PsOut.
