# RoboCrap: application description

RoboCrap is a Windows desktop application for preparing and visually checking robotic edge
machining with a KUKA KR 10 R1420 on a KR C4 controller (KSS 8.3, RobotSensorInterface (RSI) 3.3).
Machining supports Dry Run for plane–cylinder intersection edges and eligible CAD edges. Only straight, circular-arc and planar spline CAD-edge paths can be sampled for execution.
Hardware and design notes are in [ARCHITECTURE.md](ARCHITECTURE.md), and
the controller/PC protocol is in
[RSI_Chamfer_CONTRACT.md](../controller/RSI_Chamfer_CONTRACT.md).

The first row of `shared_data.txt` contains only the operation digit followed by CRLF, not a version.
The selected controller program checks that row before loading the payload. A rejected file does
not start RSI motion. Calibration reads after initial HOME; Scan and Chamfer read before it.
Use the [matched desktop and controller set](../WORKFLOW_VALIDATION.md#shared-job-readers-and-deployment)
and repeat Sampling after deployment.

Terms used below: TCP is the tool center point. PTP is a synchronized joint motion to a target;
LIN is a straight Cartesian motion; CIRC is a circular-arc Cartesian motion. PsIn and PsOut are
the entry and exit staging poses. For an intersection-derived path, both origins lie at the same point on the cylinder axis.

## Fixed equipment and editable settings

- The robot model and both end-effector models (measuring tool MEE and spindle tool SEE) are fixed
  by the application. They cannot be loaded or replaced from the UI.
- **Spindle End Effector** (Machining, **Spindle EE**) shows the ER collet pose relative to the flange
  and the tool centre point (TCP) pose relative to ER, each as XYZ and ABC rows. Only the second pose
  is editable. Apply closes the panel after saving a change or accepting an unchanged TCP. Only a
  changed TCP invalidates dependent machining paths until regeneration. On failure the panel stays
  open with the draft and the Status Bar shows the reason. Cancel discards edits and closes.
- **Probe End Effector** (Measuring, **Probe EE**) shows the name, ruby ball diameter, stylus length
  and one read-only XYZ row for the accepted ruby ball centre relative to the flange. Apply and Cancel
  only close the panel. Combined Calibration Reassign updates the centre, preserving orientation.
- **Visible** switches the corresponding axes immediately, not the model. Probe TCP, spindle TCP and
  ER have independent session settings. The probe axes follow the flange at the accepted ball centre.
  With unknown orientation, XYZ remains readable but Visible is disabled and no probe frame is available
  for display or motion. Hiding axes never changes calibration, compensation or paths.
- Intersection edges come from measured plane and cylinder point files (JSON). Native CAD edges come from a placed STEP solid. Internal and External describe the tool arrangement relative to the edge, not its source.
- The [unversioned installation state](APPLICATION_STATE_FORMAT.md) restores tool poses, accepted centres and transform matrices directly, without opening records or original measurement files. A missing or invalid required state stops startup with the path and reason. External CAD is checked separately.
- For each placed owner, the application saves one CAD digest, `modelSha256`, for the EG22 BREP bytes or the workpiece STEP bytes and imported topology. The raw STEP digest and placement revision stay in memory. Each owner's revision starts at 1 on first placement or restore. A new placement, even at the same pose, invalidates work submitted against the previous revision.
- At startup the viewport draws the work table from the installation state. Its centre is given in
  robot base coordinates, with its sides along base X and Y. The table stays visible in every mode.
  Scan Path generation checks the ruby ball against the finite table surface, including its edges.

## Workflow

1. **Prepare, animate and run the probe calibration (Measuring mode, Calibration submode).**
   **Placement / Locate SPH25** previews a fit of measured JOG ball centres in robot base coordinates (BASE). Apply accepts the preview as Rough; Cancel restores the accepted drawing. Locate reopens embedded Rough readings, including provisioned first-use readings for an unplaced fixture. A new Rough placement removes that fixture's Scan qualification.
   Select **SPH25** to see nominal dimensions and the accepted origin. For a JOG fit, switch the ball-centre sphere and compensated sphere independently. The compensated radius is the fitted radius minus the JOG ruby radius. **Fit RMS** shows the stored root mean square error.
   **Placement / Locate EG22** previews counts and RMS for three measured faces. Apply places the gauge and axes. **EG22** Properties shows the nominal 22 mm length, origin and three axis directions in BASE. For either fixture, **Points** counts all active measured positions and **Show Points** draws them in BASE: JOG when Rough, Scan when Precise.

   With both SPH25 and EG22 Precise from accepted Scans and a usable measuring TCP, clear the selection or select the combined Calibration Path. A previous applied calibration is not required. *Generate Path* opens **Calibration Path** for **SPH25 + EG22**.
   Set **Search feed** (default 1.0 mm/s) and choose **Generate** to compute one motion from HOME back to HOME. It includes 48
   calibration touches in six passes, 44 verification touches in two passes and 32 end-gauge touches. Each pass
   keeps one probe orientation: G1 stylus down, G2 stylus along +X (as at HOME), G3 stylus down
   with the flange turned 180°; calibration runs G1, G2, G3, G3, G2, G1 and verification G1, G2.
   Each LIN approach starts 3 mm from the predicted contact and reaches the selected Search feed before contact. LIN retracts use the transfer
   limits (15 mm/s, 100 mm/s²). Sphere touches are joined by CIRC
   transfers 3 mm above the sphere surface, and passes of different orientations by a retreat, a
   PTP turn of the probe and a descent. *Dry Run* animates the generated path.

   Select the generated Calibration Path for *Dry Run* or *RSI Sampling*. Combined sampling archives one
   124-touch job for the reference fixtures in `shared_data.txt` with first row `1`. The sampled plan lists the actual command number for each search. *Start Calibration* requires a live job prepared from both Precise placements,
   its installed RSI table and a ready PLC. Repeat Start requires fresh Sampling.
   **Calibration complete** shows execution date and time, flange ball centre, BASE sphere centre, G1 and G2 effective radii, EG22 reference, 95th percentile χ<sub>95</sub>, repeatability s<sub>rep</sub> and **Model check - sets outside bound** with the count out of the total. With nothing selected, **Last calibration** shows the same nine rows for the applied result only, or “No calibration result.”
   **Reassign** accepts both centres, radii, reference and statistics together, keeping measuring ABC. The nominal sphere and stand move to the new centre. SPH25 stays Precise and keeps the accepted Sphere Scan folder and readings. Fit rows and switches disappear, but **Points** and **Show Points** still use the original BASE positions. A later Locate or Scan does not rewrite Last calibration. See the [Calibration contract](../controller/RSI_Probe_Calibration_CONTRACT.md).

   **Path / Sphere Scan** opens the SPH25 preset with fixed G1 + G2 groups. Set the search feed (default 1.0 mm/s)
   and choose **Generate**. *Dry Run* and physical Sphere Scan do not require a mounted EG22. Physical Scan requires complete applied Combined calibration. Sampling adds each group's EG22 effective radius to the current nominal SPH25 radius. Start and Resume use that prepared job.
   **Scan complete** names the target and shows the fitted BASE centre beside the signed XYZ displacement in mm in the previous sphere frame {S}. Its origin is the sampled centre and its axes are parallel to BASE, so the displacement is fitted minus sampled XYZ. After **Reassign**, SPH25 is Precise. Obsolete Sphere motion is removed and eligible affected Planar paths recalculate. One switch controls both saved G1/G2 ball-centre shells, the other the nominal sphere. Fit RMS covers both passes together.
   Restart restores the accepted centre, points and applicable fit values directly from installation state without opening archives. Both Sphere Scan and Combined Calibration centres require the accepted Sphere Scan folder reference and measured readings. Incomplete evidence stops startup.

   Open **Create Scan / Planar** to edit the EG22 grid. Generate a G1 or G2 path and select it for
   *Dry Run*. With a connected RSI device, an eligible planar path also supports *RSI Sampling*. For both Sphere and Planar Scan the PC exports the numbered job (first row `2`), confirms its installed profiles and live file, then commits the sampled archive.
   For EG22, *Start Scan* requires a measured mounting, the actual CAD digest, three passes in the same group (G1 or G2) at an attainable selected Search Feed, that group's effective radius from the applied Combined result, a matching installed RSI job, verified file bytes
   and fresh PLC feedback for Automatic External, idle and HOME. *Resume* follows the interrupted run from either
   measuring workspace. The status bar shows its progress and the result window presents the archived fit.
   For EG22 or a workpiece, **Scan complete** shows the target's fitted XYZABC in BASE beside displacement in its previous frame {W}. Reassign accepts the reviewed transform matrix and recalculates the target's Planar path if saved and eligible.
   Probe reviews require a matching successful execution archive; Scan also waits for release. Archive **Retry** saves the same measurements. Review errors scroll on the left of the footer, with **Reassign** and **Cancel** fixed on the right. Cancel or native close leaves accepted values alone. A failed Reassign keeps the result available for retry on the original target.
   See the [Scan contract](../controller/RSI_Probe_Scan_CONTRACT.md).

2. **Load measured geometry (Measuring mode, Geometry submode).**
   Open *Import Geometry* and choose *Plane* for the planar surface or *Cylinder* for the cylindrical surface.
   Each file is fitted and compensated for the probe ball radius. Select both surfaces and run
   *Intersect Selected* to create their intersection edge. An oblique plane cuts the cylinder in an ellipse;
   the intersection alone does not identify a hole. The *Cone* menu item is disabled.

   **Locate Workpiece** opens the three-plane placement editor. Select the rough measurements JSON
   and one STEP solid with native X=0, Y=0 and Z=0 datum faces. Inspect the counts, RMS values and
   ball radius, then Apply to save the workpiece. Locate reopens this physical blank regardless of selection. Restart and relocation retain its UUID. Delete the blank before locating another; the next Locate assigns a new UUID. Repositioning on the same import retains its grid; a confirmed CAD revision change clears the face assignments. A missing STEP leaves its measured placement and input definition intact.

   **Create Scan / Planar** or the edit icon beside a Planar Scan Path opens the owner's grid, group and search feed. Assign the three zero faces manually using the solid's outward sides. Generate replaces the definition and path only after successful calculation and storage. Startup calculates a new path from each saved definition when CAD, robot, TCP, applied calibration and clearance geometry are ready. It does not repeat Locate, select a path or prepare a job. Deleting the path deletes its definition, not the placement.

   **For both EG22 and the workpiece.** Each opening starts on XPlane. The active assigned face alone is highlighted and its arrow points outward automatically. Set U/V counts and the four inward offsets under **Paddings · mm** with SpinBoxes; the read-only fields show the resulting distances between points.

   Click anywhere in **Instances to Skip** to start picking on the assigned face. Both included (green) and excluded (red) points on the active grid turn yellow under the pointer. Move away to see the current color. Click a point to add or remove a manual exclusion. Points outside the face or inside holes remain excluded even if you remove a manual exclusion. A manually excluded one-based (U,V) index beyond the counts stays saved but has no effect until the cell returns. These markers are not measurements. Before the updated launch, the owner [renames the padding key](APPLICATION_STATE_FORMAT.md#package-4-owner-preparation-before-launch) without discarding count-driven grids. Only older grids with reversal and pitch need recreation through Generate.

   Select the path for *Dry Run* or *RSI Sampling*. Both fixtures may be absent. For an eligible external STEP, Sampling, Start and Resume bind the measured instance, actual bytes and native revision, probe setup, three passes in one group (G1 or G2) at the selected Search Feed and that group's applied EG22 radius.
   Reassign advances the session-local placement revision and retains the actual execution folder as Scan evidence. Workpiece Scan readings stay in [records](RECORDS_FORMAT.md), not Properties or installation state. Only included grid points become planned contacts. Grid markers are not acquired readings. Locate Workpiece still reopens the original Rough readings.

3. **Generate the animation trajectory (Machining mode).**
   Select the plane–cylinder intersection edge and open *Generate Path*. In *Chamfer*,
   set the size (mm), angle from the cylinder axis (degrees), outward direction and axial staging distance (mm).
   Each lead has an axial clearance (mm) and an angular span (degrees of the ellipse parameter).

   For a CAD-edge path, pick a convex straight edge between perpendicular planes, an open circular arc with a coaxial cylindrical wall, or an open planar spline with a perpendicular wall, on the mounted
   workpiece with a measured Precise placement and open *Generate Path*. In *Chamfer*, set one setback (mm) for both faces of the
   fixed 45° bevel, each lead span (mm) and the outward staging clearance (mm). The two switches reverse
   travel and flip the tool axis independently. Exactly zero setback follows the original edge without constructing strips or a bevel. The tool orientation, leads and placement checks still apply. For positive setback, Generate checks both face strips and the bevel along the full edge.

   Both editors set machining speed (mm/s), ramp distance (% of each lead), LIN transfer speed (mm/s)
   and acceleration (mm/s²), and *HOME PTP preview, %*. *Generate* saves the checked motion as a
   machining path. From HOME the robot preview travels by PTP to PsIn, then by LIN to the lead-in start.
   It follows the lead-in, one circuit of the ellipse or the offset path along the selected CAD trim, and the lead-out.
   It returns by LIN to PsOut, then by PTP to HOME. Each CAD-edge staging pose is offset outward from its
   own free lead end. On an Arc or Spline the two leads follow the tangents to the TCP path, and the spindle turns with the section. Generate checks both staging transfers for clearance of the nominal cutting band against the workpiece. The central motion accelerates and decelerates over the chosen part of each lead. Generation
   fails, without retiming, if inverse kinematics (joint angles for a TCP pose) has no solution,
   or if joint limits, rated joint speeds or the Cartesian acceleration bound (10000 mm/s², the
   controller's `$ACC_MA.CP`) are violated.

4. **Inspect and play (Dry Run).**
   The path is drawn in the 3D scene; the Scene and Properties panels select objects, control
   visibility and show saved path settings. *Dry Run* plays the saved joint motion without
   computing new points. Pause/resume keeps the current position; *Stop* returns the preview to
   HOME. Generation is blocked during playback.

5. **Prepare a straight, circular-arc or planar spline CAD-edge path (RSI Sampling).**
   Select its generated path with Dry Run stopped. With connected, idle PLC and RSI feedback, Sampling checks
   the central motion at 4 ms and includes 50 settling cycles. The eight-row job starts with `3` and retains independent full PsIn and PsOut.
   The status bar reports success only after table confirmation, source and digest checks and archive commit.
   Browsing another path does not transfer or retire this job. A rejected request leaves it intact; an admitted
   replacement retires it first. Disconnecting an idle prepared job requires fresh Sampling, not a reconnect.
   Close Locate Workpiece and the chamfer editor. Start Machining requires no busy operation, connected idle PLC and RSI, APPL_RUN low, the current measured Precise placement, matching path, live file and installed table, current AUT EXT inputs at HOME and spindle command off. Choose the Lead-in span and machining speed so the spindle can reach operating speed before the cutter can first touch material. The first eligible RSI request after the matched spindle ON confirmation starts the sampled Lead-in. During an attempt the same slot displays a disabled Stop machining button. The PC does not provide an all-phase motion stop. After failure inspect the edge and use Release job once the cell returns to idle at HOME. After capture and release, earlier Machining archive writes do not block Sampling or Start. The status bar reports each saved folder or error for its original job and execution UUID, without Retry.
   See the [record format](RECORDS_FORMAT.md).

## Device panels

Edit `devices.json` beside the executable with RoboCrap closed. Deployment supplies the file only if absent. On the next launch, **Settings** shows three read-only Connections rows: **AS332T-A** (PLC), **RSI 3.3** (robot controller) and **SI-660-60** (force/torque sensor). The RSI peer port reads **Learned** because RoboCrap obtains it from controller traffic.

The fixed Settings window blocks the other windows until closed. Click outside the row button to highlight the row. Drag to select text and use Ctrl+C to copy. Use **Connect** or **Disconnect** on the device's own row without changing the highlight. The PLC and FTS panels are labelled **AS332T-A** and **SI-660-60** respectively.

The FTS panel monitors forces and torques. Start the stream to use Bias or Record. Stop finishes a recording for Save. Disconnect or receive timeout during recording discards that recording and displays the reason, without deleting saved files.
