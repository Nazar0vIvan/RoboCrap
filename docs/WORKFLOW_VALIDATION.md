# Workflow validation

Only outstanding checks for the current implementation are listed below. Perform the software-only checks on an isolated offline installation and remove them after acceptance. Keep hardware-dependent checks until the corresponding cell validation is complete. Do not retain checks of removed features, previous file formats or one-time conversions. Record actual results, not inferred passes. Live outputs, motion and fault trials require separate cell-operator authorization and an appropriate safe procedure.

## Confirmed results

Existing equipment evidence limits the scope of retesting; it does not qualify subsequent revisions or different routes.

- **Combined Calibration (program 1).** Six 1 December 2026 executions passed the C++/Python sphere and gauge fit comparisons: 48 calibration, 44 verification and 32 EG22 contacts, 393 commands. Cancel and Reassign were exercised. The snapshot settings identify `2026-12-12_16-56-25_calibration` as the current applied calibration. Resume on the current combined route remains unqualified.

- **Planar Scan.** EG22 G2 acquisition and Reassign passed. `2026-12-05_18-05-24_scan` acquired 20 G2 contacts (9/5/6), at 1 mm/s, and supplied the measured Precise BlankHoles placement. Scan Passive STOP/Resume and E-STOP were exercised. G1 remains unqualified. The accepted Sphere Scan `2026-12-12_15-37-01_scan` supplied 46 measured SPH25 points; the owner confirmed their restoration and Show Points. This evidence does not qualify the current physical Sphere Scan route.
- **External Chamfer (program 3).** Zero-setback executions on 4 and 5 December completed. `2026-12-05_18-50-36_chamfer`, BlankHoles edge 28, requested 0.2 mm, surface offset 0.25 mm, TCP radius 3.25 mm: observed approximately 0.4 mm, with no established cause or dimensional tolerance. The capture records matched spindle ON/OFF, final Start-low, fresh completion and HOME. E-STOP stopped the robot and spindle without Resume; PC disconnect cleared Y2.0. Chamfer Passive STOP and reconnect behavior remain open.
- Stale PLC feedback and an unknown Search phase have terminated physical attempts. These observations establish failure, not a root cause or comprehensive fault qualification.

## Software-only checks — complete offline


### Offline numerical validation

Use the production algorithms and an independent numerical reference, not a replay of obsolete file formats. These are software tasks; missing data must be obtained or the case resolved, not treated as an indefinite hardware-only check.

- **Combined Calibration fit.** Compare the production sphere and EG22 fits, contact distances, effective radii and residual statistics with independent calculations on the same six 1 December executions described above (`python/calibration/calibration_fit.py` and the `gauge` command of `python/calibration/calibration_analysis.py`). Use full-precision values; reject incomplete or degenerate observations without changing the accepted result.
- **Chamfer geometry.** On eligible Precise CAD-bound Straight, Arc and Spline paths, check TCP orientation at directed joins, unequal tangent leads, staging offsets and clearance; compare arc length with offset radius times actual sweep, and spline tangent/frame continuity through internal knots. Check Reverse/Flip and rejection of invalid geometry without replacing a valid path. Intersection-derived paths remain offline. On that workpiece also complete the Machining Path Edit (restore the bound source and settings), ordinary row selection (show Properties) and eye-button visibility (change drawing visibility only) checks. Use an existing valid Precise workpiece if available; otherwise acquire one during authorized Scan.

## Common regression checks

The remaining sections concern installed equipment and actual device feedback. Record installed revision, sampled job ID, execution UUID and actual archive folder for each run. Use the existing route and safety contracts. Do not infer physical standstill from PC state or a PLC bit.

### Shared job readers and deployment

- On KR C4 / KSS 8.3.31, check the actual `READ_JOB()` paths and shared helpers using an authorized isolated non-motion entry. Do not start CELL or a production program merely to test reading. Calibration commands HOME before reading. Without a safe reader-only context, leave these checks pending.
- Verify current writer-format fixtures: exactly `1\r\n` (Combined), `2\r\n` (Sphere and Planar), `3\r\n` (Straight, Arc and Spline Chamfer). Compare decoded fields, pose XYZABC/S/T, command order, rates and counts (Calibration 1–600, Scan 6–600), retracts, Sphere passes, and four independent Chamfer poses including the full exit row. Accept EOF or CR/LF-only tails; reject other operations, malformed fields, incomplete payloads, invalid sequences, excess data or failed closure without using partial job data. Check Logbuch and closure after each successful open; distinguish EOF (`MSG_NO=-4`) from other read failures. Do not disrupt the share to force faults.
- With separate deployment authorization and no active/resumable attempt, deploy and verify the matched desktop, three RSI SRC/DAT pairs and shared UTILS. Record actual WorkVisual syntax result and installed identity. Suspend Sampling/Start until the set is consistent; retire stale working files, not execution archives. Require fresh Sampling after deployment.

### Sample, publish and own one job

- On each eligible operation, compare actual shared file and sampled copy byte for byte, SHA-256, armed sampled ID and installed numbered Search profiles or single Chamfer stream. Ready status requires confirmed installation, not merely file creation.
- Check refusal before Sampling admission (preserve an otherwise valid idle Sampled Job) versus failure after admission (never restore the previous job). If clearing the old working file or RSI table fails, report the reason and block new live publication until resolved; ordinary editing, Generate and Dry Run must remain available when preparation has ended. Check refusal of stale source, wrong operation/ID or replaced file before Start. Disconnect during preparation or while an idle job is armed: clear the invalid file/table/ID without losing archived evidence; reconnect must not rearm the job. A late reply must not revive it. Replacement must not bypass outstanding review, capture or recovery. No correction before the relevant acknowledgement or after revocation.
- With RSI available, verify that playing or paused Dry Run blocks RSI Sampling and that pending Sampling blocks Dry Run start and resume until preparation ends.

### Complete, capture and archive the same attempt

- Match program acknowledgement, sampled ID, execution UUID, ordered detections or stream, fresh X1.1 low then high, termination, HOME and final capture. Last touch, stale high, early CELL return or premature HOME alone cannot establish completion. Chamfer also requires its spindle handshake.
- Check actual ordering of terminal PLC/RSI feedback and acquisition drain, including late/missing final capture. Incomplete or mismatched capture must fail without exposing a successful result; retain available data. Retry a failed Calibration/Scan archive write only with the same captured data, without motion or refitting; Cancel retains the prior accepted state. A consumed attempt requires fresh Sampling.
- After Chamfer acquisition and release finish, a pending archive write must not block preparation or Start of the next eligible job. If writes overlap during normal operation, verify that each outcome retains its own job, execution UUID and archive folder or error, without altering the next job. Do not induce writer delays.

### Interrupted attempts and recovery

- Check stale PLC feedback before confirmed handover and actual PLC/RSI communication loss. The immediate SNAPSHOT retry uses a new transaction ID and 1 s deadline; expired replies cannot restore freshness. Recovery feedback cannot revive the failed attempt. Two failures without intervening valid I/O disconnect PLC.
- During a real owned attempt, check that applying edits/deleting inputs or changing mode cannot bypass ownership. Match Resume to the original operation, job and UUID; no Resume after terminal failure or restart. Require fresh Sampling after restart.
- Verify capture closure, acquisition drain and fresh idle feedback before release/replacement, using the operation-specific conditions below. Independently establish physical standstill. A released failed record stays failed.

### Numbered Search motion and packet handling

- On the installed Combined, Planar and Sphere routes, check numbered Search order, actual commanded corrections and eligible detection phase. Verify zero corrections during hold, bounded Resume from the interrupted phase, retained index, endpoint and settling count. Exercise repeated hold/Resume where safe; no lost or repeated touches.
- Check missed or pre-active probe, invalid/late/missing detection and communication loss. Only a qualified full-feed interval contributes to a successful fit. Retain the first observation and failure reason. Unanswered requests must not consume a step or borrow a later reply.

## End Effector panels

After the next authorized Combined Reassign that changes the flange-relative ball centre, check updated Probe XYZ, model and enabled TCP axes at the current flange pose, preserved ABC and invalidation of dependent probe motion. This checks propagation of a new physical calibration, not the already accepted panel layout, Apply/Cancel or independent Visible controls.

## Measurement result windows

Use the next separately authorized reviews for each result kind. Record the build, display scale and observed result for each check. An offline restart does not open a pending review. Leave unobserved cases pending.

1. **Window and footer.** Check the current client sizes (Sphere 404 × 248 px, Planar 416 × 308 px, Calibration 400 × 328 px), excluding native window decorations, and the `Scan complete` or `Calibration complete` title. Verify application modality, no resizing, 20 px margins, visible separators and complete confirmations. Compare the empty footer with short and multiline errors. Scroll the red diagnostic to its end; a changed message starts at the top. Window bounds, results, confirmation and both right-hand buttons must stay in the same positions.
2. **Scan.** Check both Scan kinds in succession. Expect the original target alone above two equal columns, signed values to four decimals and no negative zero. Check the headings `Fitted centre in {B}` and `Displacement in previous {S}` for Sphere; `Fitted frame in {B}` and `Displacement in previous {W}` for Planar. For Sphere compare three XYZ rows in mm with the fitted BASE centre and fitted minus sampled centre in {S}. For Planar compare six XYZABC rows in mm and degrees with the fit and the relative transform in {W}. Check that a long target clips on the right without moving the headings. Verify the respective confirmations: `Apply this centre and recalculate affected Planar Scan paths?` and `Apply this frame and recalculate its Planar Scan path, if saved?`.
3. **Calibration.** Check all nine rows are visible at once, followed by the two-line confirmation `Reassign the ball centre, sphere centre and effective radii based on the calibration results?`, breaking after “radii”. Check the EG22 length and source, distinct G1/G2 radii, subscripts on χ<sub>95</sub> and s<sub>rep</sub>, and `Model check - sets outside bound` with integer counts. Compare Last calibration before and after acceptance; a pending or cancelled result must not replace it.
4. **Failure and retry.** On an observed rejected Reassign, check the original review remains open and the accepted state is unchanged. For Combined, dismiss the additional native error dialog and check the inline reason. After a retryable cause clears, retry the same review without refitting. Distinguish archive failure: no review before matching archive success and, for Scan, release.
5. **Dismissal and success.** On separate results, check Cancel and native close preserve the archive and applied state. Successful Reassign closes once and applies the full-precision candidate to the original target. Check the route-specific effects below, including restart and dependent paths.

## Calibration-specific checks

- **Physical acquisition and fit.** Match numbered contacts to the current Combined plan and actual execution; verify both sphere fits, EG22 groups, residuals and accepted effective radii. Compare with independent numerical results on the same inputs. Missing or invalid observations must not change accepted calibration.
- **Review and acceptance.** On a new measurement, verify Cancel retains prior settings; Reassign applies the original eligible result, updates the compensation and dependent paths, and retains the actual execution source. Combined Reassign changes the sphere centre but preserves previously accepted Sphere Scan points, their source and Precise qualification. Later Locate or Scan of either fixture must not change Last calibration. For Combined Calibration and both Scan types, Apply/Reassign, retry of a failed save and restart must not repeat measurement fits. Compare the full-precision accepted values after reload. No stale sampled setup may be applied.
- **Delivery and completion.** Verify eligible two-Precise-fixture Sampling with the current TCP and feed, sampled compensation/source when available, installed program 1, ordered contacts, fresh completion and final capture. Absence of applied calibration alone must not block Combined Calibration if all other conditions hold; physical Planar and Sphere Scan require applied calibration. Check normal and refused Resume on the current combined route, actual drive loss/E-STOP or unexplained APPL_RUN loss where safely testable, missed search and early return. Release only after the common recovery conditions hold.

## Scan-specific checks

### Planar Start, Resume and release

- **G1 equipment acceptance (EG22 and external STEP).** Check stylus-down clearance, overtravel, face transfers and both HOME moves. Compare the sampled operation-2 file, actual contacts and G1 compensation, program 2 takeover, fresh completion and capture. Check Passive STOP/acknowledged Resume on the original attempt and Reassign to the original instance. G2 results do not qualify G1. Include an eligible external STEP/feed distinct from the existing BlankHoles G2 run.

### Selection, review and placement

- On the next necessary Locate and physical Scan of fixtures or workpiece, verify qualification transitions: Locate establishes Rough; successful acquisition alone does not establish Precise; accepting a valid Scan moves the original object to Precise. Check the matching Scene Panel group and Properties State, no duplicate fixture rows, and workpiece eligibility in Machining. Do not disturb accepted placements solely for this check.
- For a new physical Planar result, verify fitted frame and displacement in the previous object frame, Cancel and Reassign, retained owner and recalculation of only the target's saved Planar path, if present. If recalculation fails after a successful Reassign, the committed placement remains accepted and the invalid path is unavailable. Compare accepted placement after restart and prevent stale physical-owner or sampled-setup acceptance.

### Takeover, interruption and release

- Check drive preparation, refused/accepted Resume with original identity, lost acknowledgement, probe/RSI enable or disable failure, early CELL return and feedback loss. Revoked Start-high must command zero increments, Stop 1, Result 0 without advancing; valid low clears local activity without restoring permission. Failed Scan release needs closed capture, drained acquisition, fresh connected idle PLC/RSI, APPL_RUN off, no pending command and program neither Running nor Interrupted. Outside AUT EXT require PRO_ACT off. In AUT EXT check actual PRO_ACT/PGNO_REQ conditions and Unknown program state. Verify release without reconnect.

### Standalone SPH25

- Execute an authorized physical Sphere Scan with current calibration and the placed SPH25; verify G1/G2 compensation, ordered passes, matching CIRC/retracts, transfer and HOME, numbered contacts and final capture. Verify eligibility with EG22 absent; missing calibration, stale target or invalid source must refuse Sampling.
- Compare the current centre-only fit with independent calculation, signed displacement in the previous sphere frame and pooled RMS. Cancel retains the accepted placement; Reassign updates the original sphere centre and Scan evidence without changing accepted probe calibration or Last calibration. Check that obsolete Sphere motion is removed, not regenerated, and affected saved Planar definitions recalculate when eligible. Verify accepted placement and points after restart.

## Chamfer-specific checks

- **Path and publication.** On an eligible measured Precise workpiece, compare physical setup and the sampled Straight, Arc or Spline path, tool geometry and clearance at staging, Lead-in, edge and Lead-out. Verify operation-3 file and installed stream; refuse stale setup or changed file. Intersection-derived paths cannot execute physically.
- **First correction and spindle command.** Require zero corrections and cursor zero until matched spindle ON confirmation; stream entry zero on the next eligible request. Wrong/stale acknowledgement cannot release motion. Missing ON prevents Lead-in; missing OFF withholds Result 1. Compare plan, RSI and timing capture in the same execution. Confirm measured run-up before possible contact.
- **Completion and handover.** Check loss after Result 1 before echo/Stop or during retreat, missing Start-low, stale completion and premature HOME. Verify direct CELL return and the two-frame APPL_RUN/PGNO_REQ transition; coincident stop takes precedence. Unknown motion or unconfirmed spindle OFF cannot establish completion.
- **Interruption and recovery.** Chamfer Passive STOP must terminate without Resume. Check drive loss, STOPMESS/PRO_ACT loss, leaving AUT EXT and stale feedback where safe. ROBOT_ABORT is not confirmation of physical stop. Check disabled Stop machining action sends no command. Verify explicit Release job only after matching capture/drain, fresh connected idle PLC/RSI, no pending command, program neither Running nor Interrupted, AUT EXT and IN_HOME true, APPL_RUN/Y2.0 low and independent physical standstill. Preserve failed archive; require fresh Sampling before Start.

## Network, recording and production-only RSI checks

- Verify actual installed PLC/RSI/FTS endpoints, device-specific Connect/Disconnect and connected-state UI locks, including the lock icon and non-interactive behavior of connected display-only PLC outputs. Verify Connect/Disconnect caption changes do not resize the controls. Check RSI peer-port relearning; reconnect cannot revive an invalidated job or spindle command.
- With FTS connected, distinguish normal Stop/Save from actual timeout or disconnect while recording. Loss reports the reason, discards the incomplete recording and offers neither Save nor Retry for it. Preserve completed logs across idle loss/reconnect. Check monitoring, Bias and stream controls.
- With installed production routes, verify operation, Touch/TouchIndex, execution-linked capture, PLC history at retirement and drain on shutdown. Malformed/unlinked signals or a merely installed table must not create a successful execution capture.

## Deferred hardware and metrological checks

The first three checks are immediate cell priorities. Live connections, outputs, motion and physical trials each need specific operator authorization.

1. **Mounted load and PTP dynamics.** Identify the spindle, collet, burr, projection, cables and mounting. Determine assembly mass, centre of mass relative to flange, principal-axis orientation and principal moments of inertia about the centre of mass. Record configured controller load, KSS32006, affected PTP segment and dynamics; resolve the load/dynamics with the cell operator before accepting the segment.
2. **TCP and spindle run-up.** Verify mechanical mounting, measure burr diameter at several sections/orientations and actual radial direction and axial seating. Set TCP from the measured radius; the archived TCP (0, 28, 3.25) mm relative to ER is not a measured radius. Measure time from ON to operating speed and compare with Lead-in time to first possible contact. Y2.0 is a command, not speed or standstill.
3. **Finished size on edge 28.** Identify mounted setup and measured placement, compare actual burr/TCP, seating, requested setback and archived path. Establish inspection method, locations and tolerance before accepting another cut. Do not infer a compensating setting from the single approximately +0.2 mm discrepancy.
4. **Disconnect, installed context and clearances.** Verify queued/in-flight ON cannot recur on reconnect, Y2.0 stays low and the spindle physically stops on PC communication loss. Record actual PLC project/ISPSoft acceptance, installed CELL/RSI context, exclusive X1.1 mapping, ready state, wiring and physical clearances.
5. **Probe motion, timing and traceability.** Measure Search overtravel, braking distance after ExitMoveCorr, missed-search retract and Calibration PTP velocity/axis acceleration persistence across RSI calls. Measure actual contact feed from joint-derived projected displacement over the last 4 ms and contiguous 100 ms before detection; report gaps/pauses/misses. Compare sphere, gauge and total execution durations on comparable routes. Establish traceable EG22 reference length, uncertainty and rigid mounting (the reported mounting deflected). Fit scatter and nominal-length agreement do not establish absolute accuracy.

If stale SNAPSHOT failures recur, use the [PLC timeout study](studies/PLC_SNAPSHOT_TIMEOUT_DIAGNOSTICS.md) and actual attempt captures to investigate; do not treat earlier termination evidence as a diagnosis.
