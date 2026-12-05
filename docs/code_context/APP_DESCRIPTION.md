# RoboCrap: application description

RoboCrap is a Windows desktop application for preparing and visually checking robotic edge
machining with a KUKA KR 10 R1420 on a KR C4 controller (KSS 8.3, RobotSensorInterface (RSI) 3.3).
Machining prepares hole chamfers and straight external CAD-edge chamfers for Dry Run and RSI Sampling.
Hardware and design notes are in [ARCHITECTURE.md](ARCHITECTURE.md), and
the controller/PC protocol is in
[RSI_Chamfer_CONTRACT.md](../controller/RSI_Chamfer_CONTRACT.md).

Terms used below: TCP is the tool center point. PTP is a synchronized joint motion to a target;
LIN is a straight Cartesian motion; CIRC is a circular-arc Cartesian motion. PsIn and PsOut are
the entry and exit staging poses. For a hole, both origins lie at the same point on the hole axis.

## Fixed equipment and editable settings

- The robot model and both end-effector models (measuring tool MEE and spindle tool SEE) are fixed
  by the application. They cannot be loaded or replaced from the UI.
- Spindle EE (Properties panel, Machining mode): the ER collet pose relative to the flange is
  displayed read-only. The TCP pose relative to the ER collet is edited and committed with Apply.
  Changing the spindle TCP invalidates saved machining paths until they are regenerated.
- Measuring EE (Measuring mode): name, ruby ball diameter and stylus length are displayed
  read-only. The ruby ball centre relative to the flange (default: controller TOOL_DATA[5]) is
  edited and committed with Apply; its X, Y, Z are saved in `settings/probe_calibration.json` in
  the repository (A, B, C are not) and loaded at the next start, and the probe model is drawn with
  its ball at this point. Changing it removes the calibration path.
- Hole geometry comes from measured plane and cylinder point files (JSON). External edges come from a placed STEP solid.
- At startup the viewport draws the work table from `settings/table.json`. Its centre is given in
  robot base coordinates, with its sides along base X and Y. The table stays visible in every mode.
  Scan Path generation checks the ruby ball against the finite table surface, including its edges.
- `QxTextInput` uses dp00 fill for editable fields, dp04 fill with medium-contrast text and a dp24 border for read-only fields, and transparent fill when disabled.

## Workflow

1. **Prepare, animate and run the probe calibration (Measuring mode, Calibration submode).**
   **Placement / Locate SPH25** previews rough JSON observations in BASE and displays the fitted count and RMS.
   Apply saves the placement and raw observations. Cancel restores the accepted drawing. Startup restores the
   accepted sphere and strut, initially fitting `SPH25_rough.json` in `ROBOCRAP_SETTINGS_DIR`.
   Explicit calibration-result *Reassign* updates the sphere centre and accepted probe parameters together. **Placement / Locate EG22** shows the point count and RMS for each of the three measured faces.
   Apply places the built-in EG22 solid and axes. Calibration owns the gauge and its Refine Jobs and Scan Paths.
   The active mounting is restored from `workpiece_placements.json`. The initial synthetic mounting
   comes from `EG22_rough.json`. Select **EG22** to inspect the observation source, origin and axes in robot base coordinates.
   With the selection empty or the combined Calibration Path selected, *Generate Path* opens **Calibration Path** for the fixed target **SPH25 + EG22**.
   Set **Search feed** (default 1.0 mm/s) and choose **Generate** to compute one motion from HOME back to HOME. It includes 48
   calibration touches in six passes, 44 verification touches in two passes and 32 end-gauge touches. Each pass
   keeps one probe orientation: G1 stylus down, G2 stylus along +X (as at HOME), G3 stylus down
   with the flange turned 180°; calibration runs G1, G2, G3, G3, G2, G1 and verification G1, G2.
   Each LIN approach starts 3 mm from the predicted contact and reaches the selected Search feed before contact. LIN retracts use the transfer
   limits (15 mm/s, 100 mm/s²). Sphere touches are joined by CIRC
   transfers 3 mm above the sphere surface, and passes of different orientations by a retreat, a
   PTP turn of the probe and a descent. *Dry Run* animates the generated path.

   Select the generated Calibration Path for *Dry Run* or *RSI Sampling*. Combined sampling archives one
   124-touch job for the reference fixtures in `shared_data.txt` with first row `4;1`. The sampled plan lists the actual command number for each search. *Start Calibration* requires a live job prepared from measured placements,
   its installed RSI table and a ready PLC. Repeat Start requires fresh Sampling. With nothing selected,
   Properties displays the last calibration result.

   **Path / Sphere Scan** opens the SPH25 preset with fixed G1 + G2 groups. Set the search feed (default 1.0 mm/s)
   and choose **Generate**. The selected path supports *Dry Run* and offline *RSI Sampling* with EG22 absent.
   The results window shows the archived fitted centre and signed XYZ displacement in BASE mm. Physical Sphere Scan
   Start and Resume remain unavailable.

   Select a compatible EG22 Refine Job to open the Scan Path editor. Generate a G1 or G2 path and select it for
   *Dry Run* or *RSI Sampling*. Sampling saves the numbered searches and exports the archived `shared_data.txt` bytes to `C:/RoboCrapJobs/shared_data.txt` with first row `4;2`.
   For EG22, *Start Scan* requires a measured mounting, the verified CAD digest, the current job and three G2 passes at 1 mm/s, matching installed RSI job, verified file bytes
   and fresh PLC feedback for Automatic External, idle and HOME. *Resume* follows the interrupted run from either
   measuring workspace. The status bar shows its progress and the result window presents the archived fit.
   See the [calibration contract](../controller/RSI_Probe_Calibration_CONTRACT.md).

2. **Load measured geometry (Measuring mode, Geometry submode).**
   Open *Import Geometry* and choose *Plane* for the workpiece end surface or *Cylinder* for the hole.
   Each file is fitted and compensated for the probe ball radius. Select both surfaces and run
   *Intersect Selected* to create their intersection edge: an ellipse when the end plane is
   inclined to the hole axis. The *Cone* menu item is disabled.

   **Locate Workpiece** opens the three-plane placement editor. Select the rough measurements JSON
   and one STEP solid with native X=0, Y=0 and Z=0 datum faces. Inspect the counts, RMS values and
   ball radius, then Apply to save the workpiece. Select that workpiece to reposition it. With no
   external workpiece selected, Apply creates a separate instance. Browse the CAD field again to
   reimport a changed file. Refine Jobs retain their native faces on compatible CAD revisions.

   *Refine Frame* creates or opens a planar Refine Job for the external instance. Select the job for
   *Generate Path*, then select its path for *Dry Run* or *RSI Sampling*. Both built-in fixtures may be absent.
   Only verified BlankHoles qualifies for external physical Scan. Start and Resume require the same measured mounting, current job and probe setup, applied EG22 G2 radius and three G2 passes at 1 mm/s. See the [Scan contract](../controller/RSI_Probe_Scan_CONTRACT.md). Reassign associates archived measurements with their original
   instance. Locate Workpiece reopens its retained rough observations.

3. **Generate the animation trajectory (Machining mode).**
   For a hole, select the plane/cylinder intersection edge and open *Generate Path*. In *Internal chamfer*,
   set the size (mm), angle from the hole axis (degrees), outward direction and axial staging distance (mm).
   Each lead has an axial clearance (mm) and an angular span (degrees of the ellipse parameter).

   For an external chamfer, pick a convex straight edge between two perpendicular planar faces on the mounted
   workpiece with a measured Precise placement and open *Generate Path*. In *External chamfer*, set one setback (mm) for both faces of the
   fixed 45° bevel, each lead span (mm) and the outward staging clearance (mm). The two switches reverse
   travel and flip the tool axis independently. Exactly zero setback follows the original edge without constructing strips or a bevel. The tool orientation, leads and placement checks still apply. For positive setback, Generate checks both face strips and the bevel along the full edge.

   Both editors set machining speed (mm/s), ramp distance (% of each lead), LIN transfer speed (mm/s)
   and acceleration (mm/s²), and HOME PTP simulation speed (%). *Generate* saves the checked motion as a
   machining path. From HOME the robot preview travels by PTP to PsIn, then by LIN to the lead-in start.
   It follows the lead-in, one circuit of the hole or the length of the straight edge, and the lead-out.
   It returns by LIN to PsOut, then by PTP to HOME. Each straight staging pose is offset outward from its
   own free lead end. The central motion accelerates and decelerates over the chosen part of each lead. Generation
   fails, without retiming, if inverse kinematics (joint angles for a TCP pose) has no solution,
   or if joint limits, rated joint speeds or the Cartesian acceleration bound (10000 mm/s², the
   controller's `$ACC_MA.CP`) are violated.

4. **Inspect and play (Dry Run).**
   The path is drawn in the 3D scene; the Scene and Properties panels select objects, control
   visibility and show saved path settings. *Dry Run* plays the saved joint motion without
   computing new points. Pause/resume keeps the current position; *Stop* returns the preview to
   HOME. Generation is blocked during playback.

5. **Archive a nominal hole or straight-edge path (RSI Sampling).**
   Select a compatible generated machining path with Dry Run stopped. With the RSI socket disconnected
   or connected and idle, *RSI Sampling* checks the central motion at 4 ms and accounts for 50 settling cycles.
   The status bar reports the archive folder. It contains `plan.csv`, the v3 `shared_data.txt` with
   complete PsIn and PsOut poses, and `session.json` with the saved inputs and job digest. Internal jobs and disconnected samples end here.
   With connected idle PLC and RSI feedback throughout an eligible External sample, the application publishes the archived bytes and reports the RSI table confirmation. Close Locate Workpiece and the chamfer editor. Start Machining requires no busy operation or outstanding failed archive, connected idle PLC and RSI, APPL_RUN low, the current measured Precise placement, matching path, live file and installed table, current AUT EXT inputs at HOME and spindle command off. Choose the Lead-in span and machining speed so the spindle can reach operating speed before the cutter can first touch material. The first eligible RSI request after the matched spindle ON confirmation starts the sampled Lead-in. During an attempt the same slot offers Stop machining. This revokes PC corrections and requests spindle OFF. It cannot halt running KRL. After failure inspect the edge and use Release job once the cell returns to idle at HOME. Retry archive writes the captured attempt again. The KRL reader also accepts historical v2 hole jobs.
   See the [record format](RECORDS_FORMAT.md).

## Scope and status

- Physical Chamfer execution belongs to stage 9 in AUT EXT. Probe calibration retains its separate program 1 workflow.
- Two complete calibration sessions (158 touches each) ran in Automatic External on 2026-11-14 and
  2026-11-17 (historical operator runs with the earlier route).
- The operator reported matching preview and physical motion with the former T1 Chamfer publication on 2026-10-24.
- Device panels (PLC, force/torque sensor, network settings) show and control the connected
  devices; the Network page prepares the *RSI test LIN* probe-stop test
  ([RSI_Probe_Check_CONTRACT.md](../controller/RSI_Probe_Check_CONTRACT.md)).
