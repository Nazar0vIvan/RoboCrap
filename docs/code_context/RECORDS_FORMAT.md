# RoboCrap run records

RoboCrap writes run records under `ROBOCRAP_RECORDS_DIR` (CMake cache path, default `records/` in the repository). Read CSV columns by header. Historical records and converted PLC logs can omit X1.1.

## Terms

- A calibration session covers one **Start Calibration** request, including interruptions and resumes. Historical Test LIN captures formed standalone sessions. Historical executed Chamfer records use the same capture boundaries.
- **RSI Sampling** archives a confirmed supported job only: Combined Calibration on two Precise fixtures, G1+G2 Sphere Scan, single-group Planar Scan (G1 or G2) or measured Precise External Straight, Arc or Spline Chamfer. Sampling does not open an execution session.
- `job_id` in `session.json` identifies the sampled correction table (`diagnosticId`, a kind-prefixed UUID for new jobs; historical Calibration and Test LIN records use a prefixed UTC timestamp). A sample and its execution share that ID. Resume keeps the execution UUID; a new physical attempt requires fresh Sampling.
- Newly recorded placement revisions are **session-local** to the running application: `inputs.placement_revision` for Planar Scan and Combined Calibration, `inputs.placement_record.revision` for External Chamfer. Each owner's counter starts at 1 on first placement or restore and can repeat after restart. Never order placements across launches by this number or use it alone to identify an owner. Historical revisions retain their recorded meaning. The archives still include the applicable STEP byte digest and model digest independently of installation state.
- The controller sends an XML request every 4 ms while RSI is on. The PC answers the newest valid request it read. IPOC is the controller's millisecond counter, normally increasing by 4 per cycle.
- The PC timestamps requests, replies and PLC observations with `recordClockNs()`, using `std::chrono::steady_clock`.

## Session start, end and writing

**Sampling record.** Calibration sampling writes `plan.csv`, `shared_data.txt` (first row `4;1` for Calibration, followed by the serialized step table) and `session.json` with `outcome` set to `sampled`. The local start timestamp marks the save and `duration_s` is zero. Detections, PLC observations, RSI packets and fitted results belong to an executed session. All three operations export the exact live bytes,
confirm the typed table without permission and verify the source and digest before writing the sampled record.
The writer commits the manifest last in the reserved `.sampling-pending` directory; renaming that directory to
the final collision-safe name publishes the completed archive. Failed cleanup names the staging path; completed
sibling archives are never cleanup targets.

**External Chamfer Sampling.** The `chamfer` folder contains the checked plan and exact v3 file with independent entry and exit staging poses. Previous offline hole archives remain readable.

**Planar Scan Sampling.** A `scan` folder contains the confirmed file (first row `4;2`), numbered plan and sampled manifest. `inputs.shared_data_sha256` identifies those bytes, and `job_id` identifies the numbered Search profiles. Inputs include the accepted `planar` definition (historical records instead carry the original Refine Job UUID/revision), physical owner, placement revision, mounting pose, CAD revision and applicable file SHA-256, robot, TCP, applied probe setup and timing. A sample has no measured contacts.

Historical v1 probe jobs use `calibration_data.txt` or `scan_data.txt` and the corresponding `inputs.calibration_data_sha256` or `inputs.scan_data_sha256`. Interpret those archives with their original filenames, bytes and manifest keys.

**Sphere RSI Sampling.** Historical offline samples remain readable. Live samples archive the confirmed operation-2 job. Inputs identify `target` (SPH25), `target_scene_id`, the full accepted `sphere_placement`, and the nominal fixture dimensions and BASE centre in `live_sphere`. The arrays `groups` and `contact_distances_mm` give G1 and G2 and their fixed centre-to-centre distances, in that order. Each distance is the current nominal SPH25 radius plus the applied EG22 effective radius for that group. Earlier records keep the distances actually used, even where obtained from a sphere fit.

**Scan execution.** Program 2 admits the bound SPH25 or eligible measured Planar target under the [Scan route checks](../controller/RSI_Probe_Scan_CONTRACT.md). Scan opens a second session with the sampled job ID before the export digest check and program-2 request. Resume continues that session. After a controller start, the recorder keeps available captures and ordered detections until normal completion or failure requests final capture. The requested capture for that ID closes acquisition after earlier touch events. A missing final capture, dropped capture rows, incomplete touch sequence, missing success levels or controller failure produces a failed session. A failed digest check produces a failed attempt before motion. A new start requires a new sample. An abort record can close before the job is released. After capture closure, a fresh PLC I/O frame and connected idle RSI must confirm idle hardware with no pending start or resume. No execution session or recovery permission is reconstructed on restart.

**Calibration run.** The session opens before the live file digest check and program 1 request. A Passive STOP and acknowledged Resume share the session. The PC records the last PLC observation at closure. A successful terminal observation follows Start acknowledgement and shows the attempt running with no pending command, Finished, CELL active and requesting a program, application inactive, step IDLE and robot at HOME. The PC saves the original program, X1.1 low and subsequent high observations and terminal PLC state for all three programs. Historical Calibration records predate this requirement.

**Numbered probe capture.** Terminal return or failure revokes corrections and requests the final capture for the sampled job ID and execution UUID. The recorder accepts earlier queued detections before sealing on that reply. An empty matching reply is valid when earlier captures contain the request rows. Missing RSI data, dropped rows or a missing reply after the 2 s wait fails the session. Each stream has its own RSI Result handshake. For Calibration, fitting also requires current sampled sources and every expected detection in sequence with finite joint angles. Failure retains available PLC, RSI and joint rows. A released attempt requires fresh Sampling.

**AUT EXT Chamfer.** One explicit Start creates an execution UUID before program 3 is requested. Its folder includes the sampled files and inputs, `machining_completion.json` with the terminal PLC image, last phase, confirmed spindle OFF and first failure, and PLC events from Start through terminal feedback. The PLC rows timestamp command requests and confirmations using the same clock as RSI. New RSI rows append `machining_phase` and `phase_deadline_s` relative to execution start. A stream index of −1 identifies an exchange without a table entry. Success requires each index through the settling tail, the fresh Result/Stop exchange, both acquisition acknowledgements and normal CELL handover at HOME. A refusal before RSI starts can produce a failed record with no RSI CSV. After capture and release, the next job does not wait for this folder. The footer reports the writer’s actual folder or error with the original job and execution UUID; no Machining retry copy is kept. The manifest is committed last.

**Historical Test LIN and Chamfer captures (no new standalone records).** The recorded interval runs from the first to the last stored request. `RsiDevice` flushes after at least 1 s since the last stored request (checked every 250 ms), on table replacement, disconnect or shutdown. The recorder matches each nonempty capture to its job ID. On replacement it keeps the outgoing job and its PLC rows until ControlIO delivers the final capture and retires that table. Another exchange using the same job can produce another folder. Approach and retreat outside RSI are outside the recorded interval.

**Writing.** `RsiDevice` stores accepted-peer XML before decoding only when both the job ID and execution UUID are set. Chamfer capture is armed before dispatch; numbered probes acquire the UUID on permission. Installing a table alone does not open capture. Each capture can hold 262,144 requests and 128 MiB of request XML. Excess requests increment `rsi.dropped`. The receive callback performs protocol decoding and reply encoding. After close, a separate worker decodes stored XML for the CSVs and commits files individually with `QSaveFile`, `session.json` last. A write error can leave a partial folder. Data still held in memory can be lost on abnormal exit.

Each opened attempt receives an execution UUID. New execution manifests store `execution_uuid` and numeric `operation` (1 Calibration, 2 Scan, 3 Chamfer). Historical Test LIN and sampled-only manifests retain their original fields. The recorder matches ordinary and final live capture chunks to the execution UUID and job ID. Writer launch, worker and file errors belong to the original attempt. Only a successful Scan or Calibration acquisition with a fit retains a snapshot for archive Retry. Retry writes that snapshot to a newly allocated folder without repeating motion. Cancel releases it. Only a matching successful write (kind, sampled job ID, execution UUID) supplies the actual folder for review. A failed Reassign keeps the archive and previous accepted state intact.

## Folder name

`yyyy-MM-dd_HH-mm-ss_<kind>`, followed by `_failed` when the session failed, for example `2026-11-20_16-58-26_calibration` or `2026-11-21_10-04-51_chamfer_failed`. The time is the local time of the session start; `<kind>` is `calibration`, `scan`, `chamfer` or `test-lin`. When a folder of that name exists, `_2`, `_3`, … is appended. Calibration failures include a failed start, PLC disconnect, missing final capture or RSI data, dropped rows, missing touches and fit errors. For standalone Test LIN and historical Chamfer captures, a missing terminal Result 1 echo marks an incomplete stream. For current AUT EXT Chamfer that echo alone is insufficient: the PC also requires the complete stream, confirmed spindle OFF, normal RSI exit (Stop followed by Start low), fresh X1.1 low then high, normal CELL handover at HOME and both capture drains.

## Files

| File | Kinds | Content |
| --- | --- | --- |
| `session.json` | all | what, when, outcome, inputs, result, RSI summary |
| `plan.csv` | calibration, scan, chamfer | One row per planned touch, or the initial pose and one row per chamfer motion increment |
| `shared_data.txt` | calibration / scan / chamfer | Serialized job bytes for the sampled or executed job |
| `rsi.csv` | with a capture | One row per stored request, with reply fields when a send was attempted |
| `rsi_timing.csv` | with a capture | PC timing for the same requests in the same order |
| `plc.csv` | with PLC rows | Available state at session start and observations through session end |
| `machining_completion.json` | AUT EXT Chamfer attempt | X1.1 low/high evidence, terminal PLC image, spindle OFF confirmation, last phase and error |
| `touches.csv` | calibration with detections, executed scan | Actual AIPos joint angles in detection order. Planar Scan appends `search_step;pass;role;source_face;u;v` using the same sampled SEARCH and Approach as `plan.csv`. Detections with failed pose reconstruction retain their joint and identity fields. Zero detections retain the header. |
| `observations.csv` | executed scan | One row per reconstructible TCP. Planar rows include touch, search step, pass, role, CAD face, U/V cell, face name, base X/Y/Z in mm, axial travel, lateral and angular deviation, and signed plane residual in mm when available. |
| `scan_completion.json` | executed scan | Program acknowledgement, observed low and subsequent high, termination evidence and last PLC I/O at the terminal decision, and failure reason. Later recovery feedback can release the job independently of this evidence. |
| `calibration_completion.json` | executed calibration | Acknowledgement, known termination, last PLC I/O through closure and first run error. The raw X1 levels include HOME. |
| `residual_sets.csv` | calibration with a computed fit | Step-K7 residual sets |

Manual force sensor logs (`fts_*.json`) go directly under the records root. Save requires a nonempty stopped recording, a bound socket and the end of the stream and receive timer. Timeout or disconnect during recording discards the incomplete samples without creating a file or Retry snapshot. Idle loss does not erase a stopped log or previously saved files.

## CSV conventions

CSV files use UTF-8 without a BOM, a semicolon separator, a decimal point and a single header. In pandas use `sep=";"`. Units appear in column names (`_s`, `_mm`, `_deg`, `_us`). Flags generated by the writer use `0` or `1`. Native `t_s` is signed elapsed PC time in seconds from session start, printed to six decimals. Cartesian A, B, C are principal Z-Y-X Euler angles and may wrap. Compare rotation matrices for orientation.

## session.json

JSON indented by 4 spaces, top-level keys in this order, keys inside `inputs`, `result` and `rsi` in alphabetical order (the `//` remarks explain the example and are not part of the file):

    {
      "format": 1,
      "kind": "calibration",                       // calibration, scan, chamfer or test-lin
      "krl_program": "RSI_Probe_Calibration",
      "start": "2026-12-05T17:21:23.297+03:00",    // local time of t_s = 0 with UTC offset
      "duration_s": 722.175,
      "outcome": "ok",                             // sampled, ok or failed
      "error": "",                                 // the run error when failed
      "job_id": "calibration_20261205_142101_236",
      "inputs": { ... },
      "operation": 1,                              // explicit Start only; 1 Calibration, 2 Scan, 3 Chamfer
      "execution_uuid": "f72fb74d-1640-4c50-84a1-53023b53aaf7",
      "result": { ... },                           // fitted scan or calibration with outcome ok
      "rsi": {"delayed": 2, "dropped": 0, "max_delay": 1, "requests": 108331, "unanswered": 1, "unreadable": 0}
    }

`rsi` is present when the writer receives capture data. `requests` counts stored requests. `unanswered` counts rows without a send attempt, including superseded or protocol-invalid requests. `delayed` counts positive controller Delay D values and `max_delay` is the largest observed value (zero when none is positive). `unreadable` counts requests whose XML yields no decoded elements. `dropped` counts requests omitted by the capture limits.

`inputs` of a calibration session: `tool_xyzabc` (flange-to-TCP X, Y, Z in mm and A, B, C in deg, as sent to KRL), `sphere_centre_b_mm` (3 values), `sphere_radius_mm`, `ball_radius_mm`, `strut_radius_mm`, `strut_recess_mm`, `search_feed_mm_s`, `transfer_feed_mm_s`, `transfer_acceleration_mm_s2`, `touches`, `steps`.

Chamfer `inputs` identify the saved path by `path_name` and the archived job bytes by `shared_data_sha256`. Current samples also store `path_id`, the immutable machining path's ID in the current scene. Live promotion uses the same job ID and bytes. New jobs use eight CRLF rows with field counts 1, 8, 8, 8, 8, 6, 1, 1. The manifest format version is independent of the job version. Historical hole archives retain their v2 bytes and original inputs.

For both geometries, `er_in_flange` and `tcp_in_er` are full-precision 4 × 4 transform matrices in row order. `tcp_in_flange` retains the exact matrix used by the saved motion for IK. `mount_assumption` identifies the coincident spindle and robot mounting flanges. `tool_xyzabc` is the six-decimal flange-relative tool in the job. `boundary_poses` holds PsIn, LeadStart, LeadEnd and PsOut. Each entry contains the exported `xyzabc` (mm and degrees), its saved `joints_deg`, and integer `s` and `t`. The legacy `staging_joints_deg` gives the entry staging joints.

`source_kind` selects the geometry. A `hole` stores its scene `source_edge_id`, BASE `ellipse` centre, both axes and radii, `cylinder_origin_b_mm` and `cylinder_axis_b`. The two leads have axial clearances in mm and angular spans in degrees. A `straight`, `arc` or `spline` stores `cad_edge` with the instance and scene IDs, source path, file and topology SHA-256, native edge index, ordered vertex indices and endpoints, incident face indices with outward normals and inward directions, source tolerance and model-in-BASE transform. Curved-profile face directions are evaluated at mid-trim. The `spline` object records its directed native `mid_frame` and `sharp_length_mm`; the CAD digest and index identify the profile without a duplicate pole or sample table. The `arc` object records `mid_frame` in the native model (X along canonical travel, Y toward the circle centre, Z along the positive rotation axis), `sharp_length_mm` and the positive `sweep_rad` from the first ordered end to the second. These distinguish a major from a minor arc independently of reverse travel. `placement_record` snapshots the accepted placement for that instance: `revision`, `workpieceInBase` and `scanEvidence.session_folder` for new External jobs. Older snapshots can include full measurement documents. Interpret each as captured, never against a later placement. `lead_in_span_mm` and `lead_out_span_mm` are independent. `reverse_travel` reverses travel, and `flip_axis` reverses the tool axis independently. `chamfer_size_mm` is the common External setback and `chamfer_angle_deg` is 45 for External paths. Holes retain their editable size, angle and axis flip. Both record `nominal_cutter_radius_mm`. External paths also record `tcp_radius_mm`, the transverse distance from ER Y, and `surface_offset_mm`, that distance minus nominal cutter radius.

The saved robot supplies `robot_model`, the six `robot_joints` (axis, local transform, position limits and rated speed), `ik_mm` and `home_joints_deg`. Timing includes `staging_distance_mm`, `machining_feed_mm_s`, `acceleration_distance_fraction`, `transfer_feed_mm_s`, `transfer_acceleration_mm_s2`, resolved `joint_speed_limits_deg_s`, `cartesian_acceleration_limit_mm_s2`, `home_joint_acceleration_deg_s2` and HOME `auxiliary_scale`. The three `phase_end_times_s` end lead-in, machining and lead-out. `cycle_s` is 0.004 and `settle_zero_cycles` is 50.

`inputs` of a test LIN session: `direction` ("WORLD +X"), `step_mm` (0.004), `cycles` (25000), `settle_zero_cycles` (50).

`result` of a successful calibration session: `ball_centre_f_mm` (3 values, ruby ball centre in the flange frame {F}), `sphere_centre_b_mm` (3, sphere centre in the base frame {B}), `verification_sphere_centre_b_mm` (3), `contact_vertical_mm`, `contact_horizontal_mm`, `quantile95_mm`, `repeatability_mm`, `smallest_singular_value`, `calibration_touches`, `verification_touches`, with floating-point results rounded to six decimal places. The applied calibration source in installation state stores the committed execution folder name including any collision suffix. Historical settings may contain the requested base name.

Successful combined executions add `result.gauge`. Its `reference_length_mm` and `reference` come from the executing job's `inputs.gauge_length_mm` and `inputs.gauge_reference`. The `groups` array contains G2 followed by G1. Each row records `group`, `face_a_count` and `face_b_count` (eight each). Historical sphere-only results omit `gauge`.

For each group, `ball_centre_plane_distance_mm` is the separation of the two fitted parallel planes and `plane_distance_std_mm` is its standard error from the scatter of the 16 touches. `gauge_effective_ball_radius_mm` is half the separation minus half the reference length. `sphere_effective_ball_radius_mm` is the fitted group contact distance minus the sampled sphere radius. Subtracting twice that sphere-derived radius from the separation gives `measured_length_mm`. Subtracting the reference length from the measured length gives `length_error_mm`. `exceeds_three_std` is true when the absolute length error exceeds three standard errors. Both flag values are valid. The gauge calculation and its JSON numbers retain double precision. If either group fails, the session keeps available detections and omits the entire result.

A converted session (made from records older than this format) adds `"converted_from": "<old folder name>"` and `"clock": "rsi and plc times have separate origins"`, and its `inputs` contain only `touches` (the other inputs were not recorded). Its session start is the PLC `run` row of that run, its `rsi.csv` and `rsi_timing.csv` count `t_s` from the first stored request, and `duration_s` is the time from the first to the last request; `y1_7_probe` and `y2_0_spindle` are empty (not in the old PLC logs). The converter has no original KRL job bytes to archive. Successful converted sessions can have `null` in `error`.

### Sampled probe inputs and accepted state

Combined Calibration and Scan record `inputs.tool_xyzabc` and the physical ruby radius in `inputs.measuring_setup.ball_radius_mm`. The sampled `measuring_setup.primary` contains `ballCentreF` and, when applied, `source`, `sphereCentreB` and `gauge` (`radiusG1Mm`, `radiusG2Mm`, `referenceLengthMm`, `reference`), not statistics. Without applied calibration, Combined records only `ballCentreF` in the primary. This snapshot precedes the execution's fit.

Both Scan routes record `calibration_id` from the applied source and `compensation_basis: "EG22"`. Planar `group` (1 or 2) selects `compensation_radius_mm` from that pair for all three passes on either owner. Optional `live_sphere` describes clearance. Sphere uses both `contact_distances_mm` as described above. These distances are not the Combined result's `contact_vertical_mm` and `contact_horizontal_mm`.

Historical settings and acquisitions retain their original meanings. Version 4 probe settings used `lastCalibration.gauge` and `primary.gauge`. Earlier primaries can carry `contactVertical`, `contactHorizontal`, `referenceSphereRadiusMm` and gauge job/touch fields. For historical `sphere-derived` Planar evidence subtract the recorded reference radius from the corresponding group distance. Untagged v1 observations used `inputs.sphere_radius_mm` and `sphere_centre_b_mm`; v2 used `measuring_setup.primary.referenceSphereRadiusMm`. Preserve original aliases such as `GE-22` for EG22, absent or empty source IDs and offline `scan_setup_error` where present. None is a live compensation fallback.

Archiving does not apply the result to [installation state](APPLICATION_STATE_FORMAT.md). On Reassign, Combined commits the full-precision centres, applied gauge and statistics with the actual folder basename. Scan commits the accepted centre or transform matrix with the original execution folder path as `session_folder`, not the sampled folder, `job_id` or `execution_uuid`. Only SPH25 and EG22 copy ordered measured BASE triples for display. Workpiece Scan rows remain in the archive. No restart reads these files to restore an accepted result.

In `observations.csv`, `axial_mm` is signed travel from the start along the inward search direction. `lateral_mm` is distance from the search line and `angular_deg` is the smallest rotation from the planned TCP orientation. All three values are diagnostic. A non-finite value fails the run. The residual column stays empty until the applicable fit supplies residuals.

A successful Planar Scan stores `result.workpiece_in_base` in the same four-row 4 × 4 layout as state, with translation in mm and final row [0,0,0,1]. A nonempty fit report supplies `diagnostic`; available failed-fit information goes under `fit` in `scan_completion.json`. Keep available signed `plane_residual_mm` values in `observations.csv` even on failure. Only historical records may include `plane_residuals` summaries (`count`, `rms_mm`, `max_abs_mm` by face).

For SPH25, `touches.csv` and `observations.csv` identify SEARCH step, pass, group, local touch, tilt and roll. The observation row carries the BASE ball centre and `radial_residual_mm`, the measured centre-to-centre distance minus the sampled group distance. The result stores `sphere_centre_b_mm` and `displacement_b_mm` (fitted minus sampled). The Sphere Scan `quantile95_mm` is historical; Combined still reports its own quantile. The accepted Scan's pooled RMS belongs to fixture state, not the execution result.

New Planar inputs store `workpiece_model` (display name), `workpiece_id` (`fixture:end-gauge` or physical UUID), `placement_revision`, `model_sha256` and `mounting` with `source: "measured"` and full-precision `workpiece_in_base`. STEP additionally records `step_file_sha256` for the bytes, distinct from the native import revision. These identify the sampled mounting, not its successor after Reassign.

Historical `mounting.observations_sha256`, `rough_mounting_sha256` and `gauge_observations_sha256` describe the original measurements or mounting. Older placement snapshots can also carry `legacyMountings` aliases. Earlier EG22 scans can use top-level `gauge_source` and `gauge_workpiece_in_base`. Do not require old hashes for new records, recompute them from current state or rewrite older labels, Refine Job references or placement snapshots.

## plan.csv

Calibration, one row per touch:

    touch;search_step;purpose;group;repetition;pass_touch;tilt_deg;roll_deg;normal_x;normal_y;normal_z;start_x_mm;start_y_mm;start_z_mm;start_a_deg;start_b_deg;start_c_deg;contact_x_mm;contact_y_mm;contact_z_mm;contact_a_deg;contact_b_deg;contact_c_deg;start_s;start_t;face;face_point

`touch` is the global touch number (the RSI TouchIndex), `search_step` the 1-based step of the search in the archived probe job file, `purpose` `calibration`, `verification` or `gauge`, `group` the probe orientation (1 stylus down, 2 stylus along +X, 3 stylus down turned 180°), `repetition` the pass of that group, `pass_touch` the touch within the pass, `tilt_deg`/`roll_deg` the touch direction, `normal_*` the outward surface normal at the contact, `start_*` and `contact_*` the nominal ball-centre poses at the search start and at contact, `start_s`/`start_t` the KUKA Status/Turn at the search start. Combined sessions append `face` (A or B) and `face_point` (1–4) for gauge rows. Sphere rows leave both fields empty. Earlier sphere-only sessions omit these two columns.

Sphere Scan uses purpose `scan` and the common touch columns, including G1/G2, local touch, tilt and roll. `search_step` indexes the archived probe job file.

Planar Scan rows use purpose `scan`, the EG22 face (`wide`, `end`, `top`) or external role (`XPlane`, `YPlane`, `ZPlane`), and an empty `face_point`. Additional columns give the 1-based pass, role, native CAD face index, 1-based U/V cell, material point in native CAD mm, inward search unit direction in robot base coordinates, total permitted travel and overtravel in mm. `search_step` indexes the archived probe job file.

Combined sessions store `gauge_length_mm`, `gauge_reference` (currently 22 mm, nominal), `gauge_source` (`measured`) and `gauge_workpiece_in_base` (four matrix rows, translation in mm) in `session.json` inputs. New samples also identify the setup through `measuring_setup`, `sphere_source` (`measured`), `target_scene_id`, the accepted `sphere_placement`, EG22 `workpiece_id`, `placement_revision` and `gauge_model_sha256`, plus `robot_model`, `home_joints_deg` and `tool_xyzabc`. The execution inherits the sampled inputs and `job_id`. On a combined execution, `python python/calibration/calibration_analysis.py gauge <session folder>` computes the independent per-group report.

Chamfer starts with the initial pose at `time_s` 0 and a zero increment. Motion increment `i` belongs to row `i + 1` when counting from row zero. The settling zeros are specified in `inputs.settle_zero_cycles` and have no plan rows.

    time_s;target_x_mm;target_y_mm;target_z_mm;target_a_deg;target_b_deg;target_c_deg;a1_deg;a2_deg;a3_deg;a4_deg;a5_deg;a6_deg;increment_x_mm;increment_y_mm;increment_z_mm;increment_a_deg;increment_b_deg;increment_c_deg

`time_s` is the plan's time since the lead-in start (planned, not the record clock); `target_*` is the analytical TCP target, `a*_deg` the joint angles of the TCP reconstructed from the rounded increments, `increment_*` the correction sent in that cycle.

## rsi.csv

Numbered jobs archive `search_profile_version` (1), `search_feed_mm_s`, `cycle_s` and
`search_acceleration_mm_s2` in the sampled and executed job inputs. Version 1 differences
six-decimal cumulative WORLD offsets and retains 50 settle entries.

One row per stored request in receive order:

    t_s;ipoc;start;result;touch_index;touch;delay;rist_x_mm;rist_y_mm;rist_z_mm;rist_a_deg;rist_b_deg;rist_c_deg;a1_deg;a2_deg;a3_deg;a4_deg;a5_deg;a6_deg;stream_index;corr_x_mm;corr_y_mm;corr_z_mm;corr_a_deg;corr_b_deg;corr_c_deg;stop;reply_result;write_ok;reply_phase;progress_mm;restart;detection_phase;xml_base64;operation;machining_phase;phase_deadline_s

The appended `operation` column preserves the request field as received. Older captures omit the column; legacy requests can leave it empty or report an unconnected input. Live admission rules apply only to incoming traffic. `machining_phase` names the recorded phase when present. `phase_deadline_s` is the deadline in seconds from session start, empty when unset. Older CSV headers can omit both fields.

`ipoc` through `a6_deg` contain decoded XML values, including literal controller text such as `not linked:3`. When there is a send attempt, `stream_index` is the device index before processing the request, the six `corr_*` values use six decimals, and `stop` and `reply_result` are integers. For numbered Search, the counter advances on successful movement and settle writes and continues across a same-touch Resume. Without a send attempt these columns are empty. When XML decoding returns no elements, request fields are empty and `xml_base64` preserves the request bytes. Other XML elements, including `MACur`, have no CSV columns.

In `rsi.csv`, `write_ok` reports a complete local UDP write. For a numbered Search,
`reply_phase` identifies the outgoing interval, `progress_mm` gives scalar distance commanded
from the original start after the write, and `restart=1` marks the first written suffix increment.
`detection_phase` belongs to the incoming first-detection packet, including an unanswered packet.
Values are `cruise`, `initial_acceleration`, `resumed_acceleration`, `braking`, `transitional`,
`held`, `settling` and `unknown`. Only `cruise` qualifies. A successful write records PC command
history. Physical travel and speed are reconstructed separately from AIPos. Older rows omit these fields.

## rsi_timing.csv

The same rows in the same order:

    ipoc;t_s;entry_us;sleep_us;wake_us;prev_done_us;reply_us;write_us;write_bytes

All `_us` columns except `write_us` are offsets in microseconds (one decimal) from the row's receive time `t_s`, negative when earlier: `entry_us` start of the receive handler, `sleep_us` and `wake_us` the last sleep and wake of the `ControlIO` event loop before the handler, `prev_done_us` the end of the previous replying handler, `reply_us` the call of `writeDatagram`. `write_us` is the duration of that call and `write_bytes` its result (−1 on failure). The handler columns are filled only on answered rows. Receive times are the moments the application dequeued the datagram, not network arrival times.

## plc.csv

    t_s;event;x1_0_aut_ext;x1_2_peri_rdy;x1_3_stopmess;x1_4_pro_act;x1_5_pgno_req;x1_6_appl_run;x1_7_in_home;y1_0_ext_start;y1_1_drives_on;y1_2_conf_mess;y1_3_pgno0;y1_4_pgno1;y1_7_probe;y2_0_spindle;step;program;result;x1_1_completion

When a PLC observation exists at or before session start, the recorder copies the latest one into a `state` row at `t_s` zero. It then includes observations through session end. `io` records a change in an X1, Y1 or Y2 mask, step, program number or result. Other native events include `run <n>`, `resume`, `reply timeout <transaction>`, `read error <code> frame <hex>`, `unmatched reply <transaction>` and `error cmd=<command> code=<code>`. Start sequence abort and spindle events record requests and outcomes. `x1_1_completion` is the raw input. The PLC reports program 0 after Resume. The completion JSON retains the original program. Historical version-3 logs may also contain PLC permission, selection, completion, motion state and qualification columns.

X1 inputs report KR C4 outputs. Y1.0–Y1.4 drive Automatic External inputs, Y1.5 connects to EL1809 channel 6 and has no dedicated CSV column, Y1.7 copies the probe signal to `$IN[8]`, and Y2.0 controls the spindle inverter. `step` encodes IDLE, PREP, START or SELECT, `program` is the requested number, and `result` encodes `-`, STARTED, RESUMED, TIMEOUT, ABORTED or AUT_EXT_LOST. Unknown step and result codes are written as numbers. PLC rows use the PC observation time. The 2 s heartbeat can recover the current state after a lost change frame. Transient edges between observations can be missed. See [ARCHITECTURE.md](ARCHITECTURE.md).

## touches.csv and residual_sets.csv

Calibration and both Scan writers use the common prefix `touch;a1_deg;a2_deg;a3_deg;a4_deg;a5_deg;a6_deg;ipoc;detection_phase;progress_mm`. Scan then appends the route-specific identity columns. Each row holds the first reported Start 1, Touch 1 detection for its admitted touch, including the six AIPos angles, controller timestamp, preceding commanded phase and last written progress at receipt. Failed runs retain available rows. Older rows contain the six angles without qualification evidence.

`residual_sets.csv`: `set;group;value_deg;mean_mm;bound_mm;count`, one row per step-K7 set of `docs/calibration/ROBOT_PROBE_SPHERE_CALIBRATION_METHOD_RU.md`: `set` is `ring` (equal tilt) or `roll` (equal roll), `value_deg` that tilt or roll, `mean_mm` the mean calibration residual, `bound_mm` = 3·repeatability/√count.

`python -I python/calibration/calibration_fit.py records/<folder>` recomputes the result from `plan.csv` and `touches.csv` and prints the differences to `session.json` "result" and `residual_sets.csv`.
