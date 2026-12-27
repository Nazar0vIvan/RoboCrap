# RoboCrap run records

RoboCrap writes session folders under `ROBOCRAP_RECORDS_DIR` (CMake cache path, default `records/` in the repository). Read `session.json` first. Its `format: 1` describes the manifest. The controller job `shared_data.txt` is unversioned: **row 1 contains only the operation digit followed by CRLF**.

| Operation | Manifest `kind` | `krl_program` | Eligible sampled path |
| --- | --- | --- | --- |
| 1 | `calibration` | `RSI_Probe_Calibration` | Combined Calibration on scan-qualified Precise SPH25 (sphere) and EG22 (end gauge) |
| 2 | `scan` | `RSI_Probe_Scan` | Sphere Scan on SPH25, groups G1 then G2; or Planar Scan on EG22 or a STEP workpiece, three faces in one group (G1 or G2) |
| 3 | `chamfer` | `RSI_Chamfer` | Straight, circular-arc or planar spline CAD edge on a workpiece with a measured Precise placement |

Intersection-derived paths support Generate and Dry Run only. Internal and External describe tool arrangement, not the edge geometry. These formats describe the repository writers and readers, not installation status. See [reader checks and paired deployment](../WORKFLOW_VALIDATION.md#shared-job-readers-and-deployment).

## Session start, end and writing

**Sampling.** Sampling requires connected RSI; Chamfer also requires idle PLC and RSI feedback. The PC atomically writes `C:/RoboCrapJobs/shared_data.txt` and queues the numbered probe profiles or single Chamfer stream without motion permission. The local RSI device must confirm the operation and job ID within 2 s. The PC rechecks the sampled source and working file digest, writes the sample under the reserved `.sampling-pending` directory and commits `session.json` last. Renaming that directory publishes the sample; only then does the recorder arm the job. Failure after admission leaves no new armed job and does not remove completed sibling archives. Local confirmation does not mean KRL read the file.

**Execution.** An admitted Start opens a separate attempt before the live digest check and PLC program request. The attempt inherits the job ID, inputs, plan and job bytes. A file mismatch can therefore produce a failed record without sending a program request or receiving RSI data. A Passive STOP and acknowledged probe Resume keep the execution UUID and detections; Resume rechecks the file. Chamfer has no Resume. A new attempt requires fresh Sampling.

**Capture.** The RSI device stores accepted-peer requests before decoding only with a job ID and execution UUID. Chamfer arms capture before dispatch; probes acquire the UUID on permission. Each capture holds up to 262,144 requests and 128 MiB of XML. Excess requests increment `rsi.dropped`. At closure the recorder accepts queued detections before the final RSI capture matching both identifiers. Chamfer also requires acknowledgement that the PLC device has delivered its remaining records. An empty final chunk can acknowledge earlier data. Missing capture data, dropped rows or an outstanding acknowledgement after the 2 s wait fails acquisition.

**Publication.** An execution writer creates its own folder, decodes stored XML and commits each file individually with `QSaveFile`, manifest last. A write error can leave a partial folder without a manifest. This differs from a recorded attempt with `outcome: "failed"`. Only a successful probe acquisition with a fit retains a snapshot for archive Retry. Retry allocates a folder for the same attempt without motion; Cancel releases the snapshot. Chamfer reports the writer's folder or error against the original attempt without retaining a Retry copy.

## Folder name

`yyyy-MM-dd_HH-mm-ss_<kind>` uses local session start time. A failed attempt adds `_failed`. Name collisions append `_2`, `_3`, … after any failure suffix. For example, `2026-12-17_10-20-00_scan_failed_2` identifies a second allocation of that failed Scan folder name, not a Resume count.

## Files

Every published sample contains exactly `plan.csv`, `shared_data.txt` and `session.json`. An execution contains the same plan and job bytes, its own manifest and the following files as applicable, even on failure.

| Execution file | When written | Content |
| --- | --- | --- |
| `rsi.csv`, `rsi_timing.csv` | At least one capture with stored or dropped requests | Paired request and PC timing rows; also adds the manifest's `rsi` summary |
| `plc.csv` | PLC rows available | Initial state if known and events through the recording boundary |
| `calibration_completion.json` | Combined Calibration | Program and terminal PLC evidence |
| `scan_completion.json` | Either Scan | Program and terminal PLC evidence; available failed-fit data |
| `machining_completion.json` | Chamfer | Program and terminal PLC evidence, spindle OFF confirmation and phase |
| `touches.csv` | Calibration with detections; every Scan | First detected joint angles and qualification per touch |
| `observations.csv` | Every Scan | Reconstructed ball centres, diagnostics and available signed residuals |
| `residual_sets.csv` | Calibration once the fit returns a value | Grouped residuals, even if a subsequent statistics check fails |

Manual force sensor logs (`fts_*.json`) go directly under the records root. Save requires a nonempty stopped recording, a bound socket and the end of the stream and receive timer. Timeout or disconnect during recording discards the incomplete samples without creating a file or Retry snapshot. Idle loss does not erase a stopped log or previously saved files.

## session.json

The writer emits these top-level keys in order. The example is an illustrative successful Combined execution; nested objects are abbreviated.

    {
        "format": 1,
        "kind": "calibration",
        "krl_program": "RSI_Probe_Calibration",
        "start": "2026-12-17T10:20:00.297+03:00",
        "duration_s": 722.175,
        "outcome": "ok",
        "error": "",
        "job_id": "calibration_e093f081-54ca-4636-8a8b-33f046b2e874",
        "inputs": { ... },
        "operation": 1,
        "execution_uuid": "f72fb74d-1640-4c50-84a1-53023b53aaf7",
        "result": { ... },
        "rsi": {"delayed": 2, "dropped": 0, "max_delay": 1, "requests": 108331, "unanswered": 1, "unreadable": 0}
    }

`job_id` is the kind, an underscore and a UUID without braces. Other examples: `scan_740825de-2f46-42da-96bd-e7de74d5f922` and `chamfer_635f850c-b726-47ef-aea4-c38c6b55f97e`. Only executions add numeric `operation` and a separate `execution_uuid`.

| `outcome` | Time and error | Optional objects |
| --- | --- | --- |
| `sampled` | Local save time, zero duration, empty error | Neither `result` nor `rsi` |
| `ok` | Attempt start, recorded duration, empty error | `result` for Calibration and Scan only; `rsi` for all three |
| `failed` | Attempt start, recorded duration, failure text | No `result`; `rsi` only with capture data |

`start` includes milliseconds and the local UTC offset. `duration_s` is elapsed PC time rounded to milliseconds, not planned movement time or the interval between RSI packets. The recorder takes the end time at closure; on a failed Chamfer attempt the PLC drain can update it.

`rsi` is present when the writer receives capture data. `requests` counts stored requests. `unanswered` counts rows without a send attempt, including requests superseded in the same receive batch. `delayed` counts positive controller Delay D values and `max_delay` is the largest observed value (zero when none is positive). `unreadable` counts requests whose XML yields no decoded elements. `dropped` counts requests omitted by the capture limits.

### Shared inputs

`inputs.path_id` and `path_name` identify the submitted path in the current scene. **`inputs.shared_data_sha256` hashes the exact published bytes of `shared_data.txt`, including the operation row and every CRLF.** The digest is hexadecimal. Only Chamfer also stores `inputs.plan_sha256` for the bytes of `plan.csv`.

All jobs record `robot_model`, six `home_joints_deg`, the exported flange-to-tool-centre-point (TCP) pose `tool_xyzabc`, `transfer_feed_mm_s`, `transfer_acceleration_mm_s2` and `cycle_s` (0.004 s). Transform matrices use four rows of four numbers, translation in mm and final row [0, 0, 0, 1].

Placement revisions are local to the running application: `inputs.placement_revision` for Combined and Planar, `inputs.placement_record.revision` for Chamfer. Each owner's counter starts at 1 on first placement or restore. Match the physical owner, mounting and CAD digests; a revision alone cannot identify an owner or order placements across launches.

### Probe inputs

Combined Calibration and both Scan routes store `touches` (SEARCH count), `steps` (command count), physical `ball_radius_mm`, `search_feed_mm_s`, `search_acceleration_mm_s2` (20) and `search_profile_version` (1). The profile computes XYZ increments from successive six-decimal cumulative WORLD offsets, with zero ABC and 50 settling cycles. The profile number does not appear in the job header.

`inputs.measuring_setup` has four fields: `probe`, `ball_radius_mm` (physical ruby radius), `stylus_length_mm` and `calibration_and_ball_centre`. The nested object always contains `ballCentreF`. With an applied calibration it also contains `source`, `sphereCentreB` and `gauge` (`radiusG1Mm`, `radiusG2Mm`, `referenceLengthMm`, `reference`), not `statistics`. Without one, Combined records only `ballCentreF` in the nested object. This snapshot precedes the execution's fit.

**Combined Calibration.** `target_scene_id` identifies SPH25. The inputs include `sphere_placement`, `sphere_source: "measured"`, `sphere_centre_b_mm` (BASE XYZ), `sphere_radius_mm`, `strut_radius_mm` and `strut_recess_mm`. EG22 supplies `workpiece_id: "fixture:end-gauge"`, `placement_revision`, `gauge_source: "measured"`, `gauge_workpiece_in_base`, `gauge_model_sha256` (BREP bytes), `gauge_length_mm` (22) and `gauge_reference: "nominal"`.

**Both Scan routes** require an applied Combined calibration and matching measuring TCP. The inputs include `joint_speed_limits_deg_s`, `calibration_id` from the applied source and `compensation_basis: "EG22"`. When present, `live_sphere` holds `centre_b_mm`, `radius_mm`, `strut_radius_mm` and `strut_recess_mm`.

- **Sphere:** `target: "SPH25"`, `target_scene_id`, `sphere_placement`, `live_sphere`, `groups: [1, 2]` and `contact_distances_mm`. Each fixed distance equals the nominal SPH25 radius plus that group's EG22 effective radius, not the contact distance fitted during Calibration.
- **Planar:** `planar` is the accepted three-face grid definition. `group` (1 or 2) selects the EG22 `compensation_radius_mm` for all three planes. Optional `live_sphere` supplies clearance geometry only. `workpiece_model` is the display name, `workpiece_id` is `fixture:end-gauge` or the physical workpiece UUID. The sampled `mounting` contains `source: "measured"` and full-precision `workpiece_in_base`. Alongside `placement_revision`, `model_sha256` identifies the BREP bytes or STEP import revision. Only STEP adds `step_file_sha256` for the source bytes.

For new Planar Scan jobs, `inputs.planar` copies the [accepted definition](APPLICATION_STATE_FORMAT.md#package-4-planar-definition), including `paddingsMmLeftTopBottomRight` and manual one-based pairs outside the current counts, without reversal, pitch or an automatic exclusion list. The plan rows identify only actual planned contacts, with their original face and cell numbers. Earlier archives keep their original definitions and rows unchanged. Editing an installation definition never modifies a sampled or execution record.

### Chamfer inputs

`source_kind` is `straight`, `arc` or `spline`. The `cad_edge` object records `workpiece_id`, `scene_id`, source `path`, STEP `file_sha256`, imported `model_sha256`, native `edge_index`, `tolerance_mm` and `model_in_base`. Ordered `ends` contain `vertex` and native `point_mm`; `sides` contain `face`, outward `normal` and `inward` direction at mid-trim. The accepted `placement_record` includes `revision`, `workpieceInBase` and `scanEvidence.session_folder`.

Curved edges add an `arc` or `spline` object with native `mid_frame` and `sharp_length_mm`. Only `arc` includes `sweep_rad`, the positive sweep in canonical end order. `reverse_travel` and `flip_axis` independently reverse travel and tool axis. The lead spans `lead_in_span_mm` and `lead_out_span_mm` are independent. `chamfer_size_mm` is the setback on both faces; `chamfer_angle_deg` is 45.

`mount_assumption` states that the spindle mounting flange coincides with the robot flange. The full-precision transform matrices `er_in_flange`, `tcp_in_er` and `tcp_in_flange` describe the collet (ER), TCP relative to ER and TCP used for inverse kinematics. `tcp_radius_mm` is the perpendicular distance from the TCP to the ER Y axis. Subtract `nominal_cutter_radius_mm` to obtain `surface_offset_mm`.

`boundary_poses` contains four independent entries: `PsIn`, `LeadStart`, `LeadEnd` and `PsOut`. Each stores exported `xyzabc`, saved `joints_deg` and integer `s` and `t` from those joints. **`staging_joints_deg` stores the six joint angles in degrees at `ChamferBoundary::StagingIn`**, rounded to six decimal places. Exit angles are in `boundary_poses.PsOut.joints_deg`.

The six `robot_joints` give `axis`, `local_transform`, `min_deg`, `max_deg` and `rated_speed_deg_s`. The inverse kinematics dimensions in `ik_mm` are `sx`, `sz`, `a`, `bx`, `by` and `dF`. Motion inputs include `staging_distance_mm`, `machining_feed_mm_s`, `acceleration_distance_fraction`, `joint_speed_limits_deg_s`, `cartesian_acceleration_limit_mm_s2`, `home_joint_acceleration_deg_s2` and `auxiliary_scale` (HOME preview joint-limit scale). The three `phase_end_times_s` end lead-in, machining and lead-out. `stream_entries` counts all motion increments plus `settle_zero_cycles` (50).

## shared_data.txt

The PC writes ASCII with CRLF after every row, semicolon separators, decimal integers and six fixed decimal places for reals. Each repository `READ_JOB()` opens `/RoboCrapJobs/shared_data.txt` through the shared KRL helpers. The reader checks its own digit, CR and LF byte by byte before reading the payload.

- **Pose:** `X;Y;Z;A;B;C;S;T` (8 fields). XYZ are TCP coordinates in mm in BASE. ABC are principal Z-Y-X Euler angles in degrees, within ±180°, ±90°, ±180° respectively. Status S is 0–7 and Turn T is 0–63.
- **ToolFrame:** `X;Y;Z;A;B;C` (6 fields), the TCP relative to the flange in mm and degrees.
- **Transfer rates:** one real per row. Divide the motion's transfer feed in mm/s and acceleration in mm/s² by 1000 for m/s and m/s². Both must be positive and no greater than the controller's respective `$VEL_MA.CP` and `$ACC_MA.CP` limits. These are not the Search or machining feed.

### Combined Calibration and Scan

| Row | Fields | Content |
| --- | ---: | --- |
| 1 | 1 | `1` for Combined Calibration or `2` for either Scan route |
| 2 | 6 | ToolFrame |
| 3 | 1 | Transfer velocity (m/s) |
| 4 | 1 | Transfer acceleration (m/s²) |
| 5 | 1 | Number of commands: 1–600 for Calibration, 6–600 for Scan |

Starting at row 6, each command begins with two integers, `kind;touch`. Here `kind` is the command code, not the manifest kind. Pose rows do not count as commands. SEARCH numbers run consecutively from 1 across all passes. All other commands carry touch 0. HOME occurs exactly once, last.

| Command | Header | Following rows |
| --- | --- | --- |
| PTP | `1;0` | One target pose |
| LIN | `2;0` | One target pose |
| CIRC | `3;0` | Auxiliary pose, then target pose; both use the target's S/T |
| SEARCH | `4;touch` | None; the touch number selects the PC profile |
| HOME | `5;0` | None |

Scan starts with PTP. Each SEARCH follows a LIN or CIRC target and has a LIN retract to that exact target, including S/T. The last retract is followed by LIN retreat and HOME. Planar uses only LIN transfers after entry. Sphere has two passes: PTP entry, LIN to the first start, SEARCH and LIN retract, then CIRC, SEARCH and LIN retract for each further touch, ending with LIN retreat. The poses encode orientation; the file has no separate group field.

### Chamfer

| Row | Fields | Content |
| --- | ---: | --- |
| 1 | 1 | `3` |
| 2 | 8 | PsIn, saved entry staging pose |
| 3 | 8 | LeadStart, initial RSI pose |
| 4 | 8 | LeadEnd, final TCP pose after composing the rounded corrections |
| 5 | 8 | PsOut, independent saved exit staging pose with its own XYZABC and S/T |
| 6 | 6 | ToolFrame |
| 7 | 1 | Transfer velocity (m/s) |
| 8 | 1 | Transfer acceleration (m/s²) |

Each of rows 2–5 is a complete pose. The writer checks each exported pose against the saved TCP and classifies its own saved joints. The reader obtains all eight PsOut fields from row 5 alone.

**Reader rejection.** A wrong header or failed numeric conversion stops payload processing. The readers also check angle, S/T and transfer limits, probe command counts and ordering, and the Scan route where applicable. Numeric conversion status alone does not establish exact payload row boundaries. After a valid payload the reader accepts immediate end of file or only CR/LF until end of file. Any other byte or read error rejects the job. Each opened file must close successfully; cleanup cannot erase a prior error. Rejection prevents job use. Calibration reads after initial HOME; Scan and Chamfer read before it.

## CSV conventions

Read columns by header. CSV files use UTF-8 without a BOM, a semicolon separator, a decimal point and a single header. Writer-generated flags use `0` or `1`. The PC uses `recordClockNs()` (steady clock) for PLC observations and RSI requests and replies. `t_s` is signed elapsed PC time from session start, in seconds to six decimals. Cartesian ABC may wrap; compare rotation matrices for orientation.

## plan.csv

**Probe jobs:** one row per planned SEARCH, not one row per correction. Combined Calibration and Sphere Scan use this header:

    touch;search_step;purpose;group;repetition;pass_touch;tilt_deg;roll_deg;normal_x;normal_y;normal_z;start_x_mm;start_y_mm;start_z_mm;start_a_deg;start_b_deg;start_c_deg;contact_x_mm;contact_y_mm;contact_z_mm;contact_a_deg;contact_b_deg;contact_c_deg;start_s;start_t;face;face_point

`touch` is the global RSI TouchIndex. `search_step` is the one-based command index, not a file line number. For example, after a PTP and a LIN, the first SEARCH has `touch=1` and `search_step=3`. `purpose` is `calibration`, `verification` or `gauge` for Combined and `scan` for both Scan routes. `group` identifies stylus orientation (G1 down, G2 along BASE +X, G3 down turned 180°), `repetition` the pass repetition and `pass_touch` the touch within the pass.

`tilt_deg` and `roll_deg` describe sphere directions. `normal_*` is the outward normal in BASE. `start_*` and `contact_*` are nominal ball-centre poses, with `start_s` and `start_t` from the saved start joints. Sphere rows leave `face` and `face_point` empty. Gauge rows identify face A or B and point 1–4.

**Planar Scan** appends the following columns to the probe header:

    pass;role;source_face;u;v;local_x_mm;local_y_mm;local_z_mm;direction_x;direction_y;direction_z;search_mm;overtravel_mm

`pass` is one-based. The roles are XPlane, YPlane and ZPlane; `face` gives wide, end and top for EG22 or the role name for a workpiece. `face_point` is empty. `source_face` identifies the native CAD face and `u;v` its one-based grid cell. The remaining fields give the native material point, inward direction in BASE, total permitted travel and overtravel.

**Chamfer:** data row zero is the initial pose with zero increment. Motion increment zero starts on data row one. Settling zeros are counted in the manifest but have no plan rows.

    time_s;target_x_mm;target_y_mm;target_z_mm;target_a_deg;target_b_deg;target_c_deg;a1_deg;a2_deg;a3_deg;a4_deg;a5_deg;a6_deg;increment_x_mm;increment_y_mm;increment_z_mm;increment_a_deg;increment_b_deg;increment_c_deg

`time_s` is planned time from LeadStart in 4 ms steps, with the last row at the exact motion duration. `target_*` is the analytical TCP target, `a*_deg` the joints calculated for the TCP reconstructed from rounded corrections, and `increment_*` the planned WORLD correction. The plan does not establish that a reply was sent.

## rsi.csv

One row per stored request in receive order:

    t_s;ipoc;start;result;touch_index;touch;delay;rist_x_mm;rist_y_mm;rist_z_mm;rist_a_deg;rist_b_deg;rist_c_deg;a1_deg;a2_deg;a3_deg;a4_deg;a5_deg;a6_deg;stream_index;corr_x_mm;corr_y_mm;corr_z_mm;corr_a_deg;corr_b_deg;corr_c_deg;stop;reply_result;write_ok;reply_phase;progress_mm;restart;detection_phase;xml_base64;operation;machining_phase;phase_deadline_s

The controller normally increments its millisecond counter `ipoc` by 4 per cycle. The PC replies only to the newest decodable request in a receive batch. `ipoc` through `a6_deg` and `operation` come from request XML, not the manifest. `touch_index` identifies the numbered SEARCH or stream zero for Chamfer. `touch` is the probe signal, not the touch number. If XML decoding yields no elements, the request fields are empty and `xml_base64` preserves the bytes. A positive `delay` reports controller Delay D, not proof of a rejected reply.

Without a send attempt, `stream_index` through `restart` are empty. Otherwise the writer records the zero-based cursor before processing, six-decimal `corr_*`, `stop`, `reply_result` and `write_ok` (complete local UDP write, not controller acceptance). Chamfer uses −1 outside table delivery. `machining_phase` and `phase_deadline_s` give the recorded Chamfer phase and deadline relative to execution start when set.

For an active numbered SEARCH, `reply_phase` describes the outgoing interval, `progress_mm` is commanded distance from the original start after the write and `restart=1` marks the first written resumed increment. The index advances on successful movement and settling writes and continues across same-touch Resume. `detection_phase` records the preceding commanded interval on the incoming first-detection row, even without a reply. Possible phases are `initial_acceleration`, `cruise`, `resumed_acceleration`, `braking`, `transitional`, `held`, `settling` and `unknown`. Only a full `cruise` interval qualifies. Actual joints come from AIPos, not the command history.

## rsi_timing.csv

The same rows in the same order:

    ipoc;t_s;entry_us;sleep_us;wake_us;prev_done_us;reply_us;write_us;write_bytes

All `_us` columns except `write_us` are offsets in microseconds (one decimal) from the row's receive time `t_s`, negative when earlier: `entry_us` start of the receive handler, `sleep_us` and `wake_us` the last sleep and wake of the `ControlIO` event loop before the handler, `prev_done_us` the end of the previous replying handler, `reply_us` the call of `writeDatagram`. `write_us` is the duration of that call and `write_bytes` its result (−1 on failure). The handler columns are filled only on send attempts, with missing timestamps left empty. Receive times are the moments the application dequeued the datagram, not network arrival times.

## plc.csv

    t_s;event;x1_0_aut_ext;x1_2_peri_rdy;x1_3_stopmess;x1_4_pro_act;x1_5_pgno_req;x1_6_appl_run;x1_7_in_home;y1_0_ext_start;y1_1_drives_on;y1_2_conf_mess;y1_3_pgno0;y1_4_pgno1;y1_7_probe;y2_0_spindle;step;program;result;x1_1_completion

The latest available observation at or before session start becomes a `state` row at `t_s` zero. Later observations through session end retain their PC timestamps. An `io` row reports a change in X1, Y1, Y2, step, program or result. Unchanged heartbeat snapshots add no rows. Transient edges between observations can be missed.

Events include `run <n>`, `program <n> Start accepted` (also refused or unknown), `resume`, start-sequence abort and spindle requests and outcomes, `PLC disconnected`, `reply timeout <transaction>`, `read error <code> frame <hex>`, `unmatched reply <transaction>` and `error cmd=<command> code=<code>`.

X1 inputs report robot outputs. The last column, `x1_1_completion`, is raw X1.1 (PROG_DONE). Y1.0–Y1.4 drive Automatic External inputs. `y1_7_probe` records Y1.7 (PROBE_OUT), the mapped probe output, not raw X2.0. `y2_0_spindle` is the inverter command, not measured speed. `step` encodes IDLE, PREP, START or SELECT. `program` is the PLC program number, including 0 after Resume. `result` encodes `-`, STARTED, RESUMED, TIMEOUT, ABORTED or AUT_EXT_LOST. Unknown step and result codes are written as numbers.

## Completion evidence

All three completion files preserve the original `program`, `acknowledged` (application takeover), `terminated` (acknowledged and known terminated), `observed_low`, `observed_high_after_low`, `terminal_plc` and the run's first `error`. The PLC snapshot contains `x1`, `spindle_command`, `robot_step`, `robot_program`, `robot_result` and `program_state`. Later recovery does not replace this evidence. The manifest can additionally report an acquisition timeout.

**Normal return** requires fresh PLC feedback: X1.1 low during the acknowledged application, then high and still high at CELL handover. The attempt must be running with no pending command, step IDLE, program state Finished, AUT EXT, drives ready, PRO_ACT, PGNO_REQ and IN_HOME on, APPL_RUN and STOPMESS off. A completed handover does not by itself prove a successful acquisition or fit.

**Chamfer** adds `phase` and `spindle_off_confirmed`. Success requires PLC rows, successful consecutive writes from index zero through all `stream_entries` including settling, confirmed spindle OFF, Result 1 followed by its echo, Stop and Start low, normal return and both capture acknowledgements.

**Probe jobs** require current sampled sources, all expected finite detections in order at full feed and a successful fit. For example, if acquisition ends after only two of the planned Scan detections, the failed folder retains those joint rows, any reconstructible centres and available PLC and RSI data. The recorder writes `scan_completion.json` with the error and omits the manifest's `result`.

## touches.csv and residual_sets.csv

Calibration and both Scan routes share this prefix in `touches.csv`:

    touch;a1_deg;a2_deg;a3_deg;a4_deg;a5_deg;a6_deg;ipoc;detection_phase;progress_mm

Each detection records the first admitted Start 1, Touch 1 request's AIPos angles in degrees to six decimals, controller timestamp, preceding commanded phase and last written progress at receipt. Calibration uses only the prefix. Sphere Scan appends `search_step;pass;group;pass_touch;tilt_deg;roll_deg`. Planar Scan appends `search_step;pass;role;source_face;u;v`. The sampled SEARCH table supplies the labels. Missing or mismatched SEARCH identity leaves labels empty. A pose reconstruction failure does not erase the detected joints or known labels.

`residual_sets.csv`: `set;group;value_deg;mean_mm;bound_mm;count`, one row per step-K7 set of `docs/calibration/ROBOT_PROBE_SPHERE_CALIBRATION_METHOD_RU.md`: `set` is `ring` (equal tilt) or `roll` (equal roll), `value_deg` that tilt or roll, `mean_mm` the mean calibration residual, `bound_mm` = 3·repeatability/√count.

### Combined Calibration result

`result` stores `ball_centre_f_mm` (flange XYZ), `sphere_centre_b_mm` and `verification_sphere_centre_b_mm` (BASE XYZ), `contact_vertical_mm` (G1/G3), `contact_horizontal_mm` (G2), `quantile95_mm` (absolute verification residuals), `repeatability_mm`, `smallest_singular_value`, `calibration_touches` and `verification_touches`. Non-integer values here are rounded to six decimal places. Verification fits only the sphere centre, holding the ball centre and contact distances fixed.

`result.gauge` retains double precision. Its `reference_length_mm` and `reference` come from `inputs.gauge_length_mm` and `inputs.gauge_reference`. The `groups` array contains G2 followed by G1. Each entry records `group`, `face_a_count` and `face_b_count` (eight each).

For each group, `ball_centre_plane_distance_mm` is the separation of the two fitted parallel planes and `plane_distance_std_mm` is its standard error from the scatter of the 16 touches. `gauge_effective_ball_radius_mm` is half the separation minus half the reference length. `sphere_effective_ball_radius_mm` is the fitted group contact distance minus the sampled sphere radius. Subtracting twice that sphere-derived radius from the separation gives `measured_length_mm`. Subtracting the reference length from the measured length gives `length_error_mm`. `exceeds_three_std` is true when the absolute length error exceeds three standard errors. Both flag values are valid. If either group fails, the session keeps available detections and omits the entire result.

## observations.csv and Scan results

Every Scan execution writes both touch and observation headers, even with no detections. Only reconstructible ball centres get observation rows. The writer uses the sampled robot and TCP with the measured joints, not the current tool settings.

Sphere Scan:

    touch;search_step;pass;group;pass_touch;tilt_deg;roll_deg;x_mm;y_mm;z_mm;axial_mm;lateral_mm;angular_deg;radial_residual_mm

Planar Scan:

    touch;search_step;pass;role;source_face;u;v;face;x_mm;y_mm;z_mm;axial_mm;lateral_mm;angular_deg;plane_residual_mm

XYZ are measured BASE coordinates in mm. `axial_mm` is signed travel from the planned start along the inward search direction, `lateral_mm` the perpendicular distance to that line and `angular_deg` the smallest rotation from the planned TCP orientation. Unresolved SEARCH labels leave these diagnostics empty. Non-finite deviations fail acquisition. Residual cells stay empty until the fit supplies values.

**Sphere.** The fit solves for the sphere centre with the two sampled group distances fixed. `radial_residual_mm` is the measured distance to the fitted centre minus the corresponding fixed distance. The result contains `sphere_centre_b_mm` and `displacement_b_mm` (fitted minus sampled centre). The pooled root mean square of the residuals belongs to the accepted fixture state, not the execution result.

**Planar.** `plane_residual_mm` is the signed deviation from the fitted ball-centre plane. The fit offsets each plane by the selected compensation radius to locate the material faces. The result contains the transform matrix `workpiece_in_base` and any nonempty `diagnostic`. Available plane residuals survive a later fit failure. If a failed Scan has a nonempty fit report, the writer puts it in `scan_completion.json` under `fit`, not in the manifest.

### Accepted state

Only a successful write matching kind, sampled job ID and execution UUID supplies the execution folder for review. Archiving does not apply the result to [installation state](APPLICATION_STATE_FORMAT.md). Combined Reassign commits full-precision centres, applied gauge and statistics with the actual folder basename. Scan Reassign stores the execution folder path as `scanEvidence.session_folder`, not the sample folder or either ID. Only SPH25 and EG22 copy ordered measured BASE triples for display. Workpiece readings remain in the archive. Restart does not refit from archives.

## Offline probe analysis

`python/calibration/calibration_analysis.py` reads a format-1 manifest, a nonempty `plan.csv` with unique touch numbers and detected joints from `touches.csv` when present. Only `search` admits both `calibration` and `scan`. It reads matching `ipoc` and `t_s` rows from `rsi.csv` and `rsi_timing.csv` to match detections to joint rows and compare measured approach speed with the recorded feed.

1. `search` first resolves three finite flange coordinates in mm: explicit `--ball-centre X Y Z`, otherwise `result.ball_centre_f_mm`, or for Scan without that field the first three values of `inputs.tool_xyzabc`. Supply the explicit centre for a partial Calibration without a fit.
2. Before reading packets, `search` requires a **finite, positive recorded `inputs.search_feed_mm_s` in mm/s** for either probe kind. A missing, null, non-finite, zero or negative feed gives `missing or invalid recorded search feed`. No speed is inferred, including for converted records.
3. The feed check applies only to `search`, not to opening a format-1 record or to `sessions` and `gauge`. The latter commands analyse Calibration sessions and the Combined EG22 measurements respectively.

`python/calibration/calibration_fit.py` independently recomputes the sphere fit and residual sets from the plan and detected joint angles for comparison with the archived values.
