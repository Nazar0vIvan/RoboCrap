# Locate SPH25, EG22 and BlankHoles from rough observations


## Purpose / Big Picture


An operator can locate a calibration sphere, an end gauge or a STEP workpiece from measured probe-ball centres, inspect the proposed position in the viewport, and accept or cancel it. Repeating Locate updates the same object. Restart restores the accepted placement. A Refine Job on unchanged CAD still identifies its faces after a move, and any path calculated using the old position requires regeneration.

This plan covers disconnected operation. Its four milestones can be accepted separately. Universal Scan execution, the free-transfer probe/workpiece intersection study, and completion of combined calibration belong to later stages. Maintain this living document under repository-root `PLANS.md` and the working rules in `AGENTS.md`.

## Progress


- [x] (2026-11-29) Recorded the approved geometry, operator workflow, migration rules, implementation boundaries and offline acceptance examples.
- [x] (2026-11-29) M1 source implementation. Locate/Apply/Cancel, sphere restoration, reference-radius persistence, EG22 sampling and historical precise replay.
- [x] M1 offline acceptance passed. The archived EG22 G1 run and accepted parameters are recorded below. Physical calibration Reassign remains pending.
- [x] (2026-11-30) M2 source implementation and static review. Locate EG22, active mounting migration, registration and Refine Job compatibility.
- [x] (2026-11-30) M2 offline acceptance passed, as confirmed by the operator. Archive evidence is recorded under M2.
- [x] (2026-11-30) M3 source implementation and static review. Geometry can locate, reopen, retry and reimport external STEP instances.
- [ ] M3 disconnected operator acceptance with the EG22 STEP as an external instance, including restart and same-path retry/replacement.
- [x] (2026-11-30) The operator exercised the M3 UI and elected to proceed to M4. Individual M3 acceptance cases remain open pending explicit results.
- [x] (2026-11-30) M4 data integration. Copied both supplier files, converted the 15 measured positions and checked the signed datum planes in the supplied STEP text.
- [ ] M4 operator acceptance through Locate Workpiece, including the independent EG22 and probe checks below.

## Surprises & Discoveries


`src/application/scene/scenecalibration.cpp` already fits the SPH25 centre, records the fitted radius and subtracts the physical ruby radius. Two separate operations currently move the sphere to a calibration centre. The assignment in `activate()` runs on mode entry. The assignment in `reassignPrimaryCentres()` follows explicit acceptance. Only the latter should publish a calibration-derived placement.

Before M2, `src/application/scene/sceneendgaugeplacement.cpp` selected `settings/EG22_precise.json` whenever that path exists. Its fallback reader required version 1, model `GE-22` and an array with face labels. The checked-in working input `settings/EG22_rough.json` has version 2, model `EG22` and three arrays. Removing the precise file would expose a parse failure and lose the historical evidence.

Before M3, `src/viewport/occcontroller.cpp` cached both successful and failed imports by path. Its `insertObject()` can accept a drawing while skipping an unloaded model. Neither that return value nor a file selection proves that the candidate solid and its datum faces are available. A Locate draft needs the completed CAD result.

## Decision Log


2026-11-29, user. All current rough XYZ values are uncompensated ball centres in robot BASE coordinates, in mm. Use the nominal 1.5 mm ruby radius. Effective radii for stylus orientations G1/G2 come from subsequent combined calibration. Choose Z primary and X secondary, complete Y by the right-hand rule, and intersect all three compensated planes. Infer signs from the observations and the native CAD faces. Report unresolved signs in the editor.

2026-11-29, user. Geometry gains a separate Locate Workpiece tool. Calibration gains a Placement group with Locate SPH25 and Locate EG22. Use one three-plane editor and placement mechanism for EG22 and BlankHoles. The written fields govern each editor variant. The attached drawings guide layout only.

2026-11-29, user. Activate the supplied synthetic EG22 rough placement, preserve the old precise data as history and retire the old gauge stand permanently. Keep explicit calibration-result reassignment of SPH25. Preserve the identities of placed objects and compatible Refine Jobs.

2026-11-29, plan design. Deliver the sphere and built-in gauge as working vertical slices before external STEP import. Use the repository's EG22 STEP source to exercise the external importer before BlankHoles arrives. Only the final milestone depends on the two user-supplied files.

2026-11-29, M1 implementation. Use a scene-owned staged sphere drawing to preview and validate installation without publishing geometry to motion consumers. Keep the parsed sphere candidate and its source document until Apply or Cancel. The existing path and settings owners cannot represent that unaccepted state. Keep a calibration reference radius with the fit and applied primary, since the optional live sphere can have a different radius or be absent.

2026-11-30, M3 implementation. Deployed BREP loads retain their path cache. Each STEP browse queues a numbered request. The scene retains the accepted native solid under the workpiece UUID, so another instance can import different bytes from the same path. At startup the saved row exists before CAD verification, which lets the operator repair a missing or changed source on the original UUID.

2026-11-30, operator. Proceed with M4 data integration after exercising the M3 UI. The operator retains functional acceptance for the supplied workpiece.

## Outcomes & Retrospective


M1 and M2 passed offline acceptance. The operator exercised the implemented M3 UI. The detailed M3 cases remain unconfirmed. M4 inputs are ready for operator acceptance. Physical calibration Reassign remains pending.

## Context and Orientation


BASE is the fixed robot coordinate system. Native coordinates are the coordinates stored in the CAD model. A placement is the rigid transform matrix that maps a native point into BASE, in mm. For SPH25, the observations determine the centre and the existing model defines the vertical strut. For EG22 and the specified BlankHoles solid, the native datum origin is the intersection of three physical planar faces. The X=0 face points out of the solid toward native −X, Y=0 toward +Y, and Z=0 toward +Z. For EG22 these are the wide, end and top faces. These directions describe the CAD model at any orientation in BASE.

`src/application/qml/Views/Workspace/ModeToolBar.qml` supplies the existing Tool and SubToolBar components. `src/application/qml/Main.qml` connects their signals to editors in the right Properties area. Follow `src/application/qml/Views/Workspace/ScanPathPanel.qml` for a QxPanel editor and `RefineFramePanel.qml` in the same directory for a draft with Apply/Cancel. `ScenePanel.qml` currently groups the sphere under Calibration and puts EG22 under Precise Geometry in Geometry mode irrespective of its observation source.

`src/application/scene/scenemodel.cpp` owns scene objects and saved Refine Jobs. A Refine Job stores the native CAD faces and the contact grid to be used for refinement. Its UUID is persistent. A scene row's numeric ID lasts for one application session. `src/application/scene/scenegeometry.h` describes sphere, gauge mounting and generated path values. `src/application/scene/sceneobject.cpp` turns them into drawings. `src/application/main.cpp` attaches the viewport and restores the gauge. `SceneCalibration` and `SceneEndGaugePlacement` currently own parts of placement restoration and replacement. Refactor these existing paths into the scene's common placement operation rather than maintaining parallel authoritative objects.

The numerical producers are `src/geometry/plane.cpp`, `src/geometry/spherefit.cpp`, `src/geometry/endgaugefit.cpp` and `src/geometry/utils.cpp`. The viewport reads CAD in `src/viewport/occt/cadloadworker.cpp`, keeps shape and face-map results behind its public interface, and applies `DrawingModel::modelInBase` in `src/viewport/adapters/occsceneadapter.cpp`. The build-time STEP reader is in `tools/cadstep2brep/main.cpp`. The underlying compensation, datum-frame construction and native face identity are explained in sections 4–6 of `docs/studies/workpiece_reference/WORKPIECE_REFERENCE_DESIGN.md`. The working tree determines current behavior.

## Plan of Work


### M1. Locate SPH25 and restore the accepted centre


In Calibration, open Locate SPH25 from the new Placement group. Add its signal to `ModeToolBar.qml` and host a Locate editor in the same fixed Properties region in `Main.qml`. Register the editor beside the existing panels in `src/application/CMakeLists.txt`. Use the existing QxPanel, QxTextInput, QxButton, Colors, Fonts and Metrics. Use icons already listed in `resources/qrc/icons.qrc`, for example `sphere.svg` for the sphere and `folder_full.svg` for Browse. Keep the current toolbar groups and horizontal scrolling. Reserve space for status, counts, residuals and buttons so a long filename or a loading/error message leaves the viewport and controls in place.

Read the version 1 SPH25 records by their named X/Y/Z fields for compatibility. Convert the supplied `settings/SPH25_rough.json` to a version 2 object with model `SPH25`, measured source, `ballRadiusMm`, the existing `sphereDiameter`, `strutDiameter` and `strutRecess`, and one flat `roughPoints` array of XYZ triples. Preserve all ten triples at their recorded precision and in input order. Reuse `ProbeSettingsIo::vectorValue()` for triples. Require finite positive dimensions, recess below diameter and at least four noncoplanar points. Reuse `fitSphere()`. Keep the raw points, fitted centre, fitted ball-centre radius, estimated surface radius (fitted radius minus ruby radius), nominal radius, strut dimensions and root-mean-square (RMS) radial residual. Reject a nonpositive estimated surface radius.

Show rough JSON selection, point count, RMS in mm, nominal sphere diameter, ball radius and Apply/Cancel. Calculate and display the preview when the JSON is valid. Separate the draft drawing from the accepted scene object and from all motion inputs. Apply updates an existing sphere under its stable ID or installs the initial one. Cancel, leaving the mode or replacing the draft removes its preview and restores the previous display and selection. Use these same draft and commit rules in M2 and M3.

Remove restoration from `primary.sphereCentreB` in `SceneCalibration::activate()`. Load the accepted placement at startup and use the fitted rough centre at first migration. Re-entry only changes visibility. Retain the sphere and strut geometry for display and route consumers. Persist the current centre and its origin (rough fit or explicitly accepted calibration result) separately from the rough diagnostics and historical calibration centre. Editing the sphere placement leaves the applied flange-relative probe-ball centre, tool orientation, accepted contact distances and last calibration result intact.

Keep `reassignPrimaryCentres()` as the explicit action accepting the calibration result's probe parameters and sphere centre. Route the centre through the same accepted-placement operation. Preserve the source run ID and the original rough observations. For this coupled action, use one atomic settings replacement: store the sphere placement as a separately owned member in the versioned probe settings document alongside `primary` and `lastCalibration`. Have the existing settings writer merge the owned changes under lock and preserve the other members on subsequent writes. Accept versions 1 and 2 on read. Read the placement member independently so an invalid sphere placement can be reported without discarding valid primary parameters. Stage the drawing and values before commit, publish changes together, and keep the result window and draft on failure. Ordinary Locate writes only the placement change. Other workpieces use the placement store described under M2.

Separate calibration-route prerequisites from measuring-tool prerequisites in `scanInputError()`, `probeSetupError()` and their callers. A combined route consumes the active sphere and gauge. An ordinary workpiece scan consumes its target, robot and accepted measuring setup. Its compensation uses the reference-sphere radius associated with the accepted calibration, independent of the live SPH25 centre. For existing calibration data, preserve the method's nominal 12.5 mm reference radius and its provenance. Preserve the existing manual TCP edit rules. Where an existing path used a sphere/strut as a clearance obstacle, record that dependency and invalidate that path on a relevant geometry change. Keep existing sampling/record formats readable, including their historical calibration centre. Limit edits in `src/application/scene/scenescan.cpp` and `scenemachiningpreparation.cpp` to these placement dependencies and existing consumers.

**Offline acceptance.** Locate the supplied sphere, see ten points, the calculated RMS, 25 mm nominal diameter and 1.5 mm ruby radius. Cancel restores the prior drawing. Apply and restart restore the fitted centre even with an older `primary.sphereCentreB` present. The sphere retains its 17.8 mm strut diameter and 2 mm recess. An invalid or coplanar input gives a reason and disables Apply. For changed-placement acceptance, in disposable offline settings keep the existing accepted EG22 precise file, its matching deployed BREP, the saved three-face job and the historical primary. Apply a second SPH25 observation file with all ten points shifted together (for example, +1 mm in BASE X). Verify the active centre moves by the chosen shift, the primary and last result stay unchanged, and reopening the mode and restarting retain the new centre. The operator completed Generate Path and RSI Sampling in G1 after changing the sphere placement. The archive `records/2026-11-29_23-46-47_scan/2026-11-29_23-46-47_scan.zip` contains plan.csv, scan_data.txt and session.json. Its 31 touches, 100 steps and 1 mm/s search used the unchanged accepted parameters from `2026-11-21_19-32-00_calibration`. The vertical contact distance of 13.841089815564333 mm minus the 12.5 mm reference radius gave the unchanged compensation radius of 1.3410898155643327 mm.

Physical calibration acceptance will verify Reassign against a newly completed calibration and a restart, including that an unsuccessful save leaves the result window open. The debugger-based Reassign check is deferred to that stage. No calibration run is needed for M1 offline acceptance.

### M1 implementation evidence, 2026-11-29


**Declarations.** In `src/application/scene/scenemodel.h:24` the staging, restoration and publication methods operate on a scene-owned preview. They return their result directly. `src/application/scene/scenecalibration.h:79` exposes Apply and Cancel while `recordCalibrationResult()` receives the sampled radius explicitly. The new and changed operations use at most three parameters. No new project template, exception type, C++ lambda or test target was added.

**Bodies.** In `src/application/scene/scenemodel.cpp:573` staging uses an unpublished drawing and preserves the accepted ID. In `scenecalibration.cpp:428` Apply copies the staged value before updating the drawing. The locked settings writer compares owned members before atomic replacement, and a failed commit restores the prior drawing. Review removed the redundant whole-sphere equality operator and a second invalidation loop. Existing path invalidation already covers the combined path and all current EG22 scans, which check the sphere when present. Only changes to centre, nominal radius, strut radius or recess invalidate these motions on placement Apply.

**Callers and compatibility.** In `src/application/scene/scenescan.cpp:116` compensation reads the applied calibration radius and the motion's physical scan-ball radius. In `finishMeasurements()` the fitted record uses the sampling snapshot. `src/application/scene/scenemachiningpreparation.cpp:173` separates the optional live obstacle from the applied primary. `src/application/scene/sceneendgaugeplacement.cpp:77` distinguishes the historical version 1 reference checks from the version 2 record. In `src/application/qml/Main.qml` the result window closes only after successful Reassign. In `LocateSpherePanel.qml` review replaced the text-only QxButton browse control with QxToolButton, which renders the existing folder icon.

Counts compare the working files at the start and finish of M1. Existing unrelated working-tree edits are included in both baselines. Physical and nonblank totals cover touched files only.

| Category | Files before / after | Physical lines before / after | Nonblank lines before / after |
| --- | ---: | ---: | ---: |
| C++ | 8 / 8 | 2964 / 3136 | 2724 / 2886 |
| QML | 2 / 3 | 994 / 1130 | 878 / 1008 |
| Build inputs | 1 / 1 | 142 / 143 | 137 / 138 |
| Settings | 1 / 1 | 18 / 21 | 18 / 21 |
| Subsystem documentation | 3 / 3 | 931 / 930 | 843 / 842 |

The added C++ retains a candidate drawing across Apply/Cancel, protects accepted settings from concurrent replacement, and separates the two record versions. Writing a new centre directly to the existing scene object would publish draft geometry to path generation and lose the accepted drawing on failure. The new QML panel supplies the requested Properties workflow using existing controls and icons. Tooling and build targets added: zero. This plan is counted separately from implementation sources.

**Validation state.** Reviewed declarations, bodies, callers, the historical version 1 input and the ten migrated SPH25 triples. Git whitespace checks cover tracked changes and new M1 files. Configure, build, lint, application launch and runtime sampling were not executed. The subsequent operator acceptance and archived G1 result above close offline sign-off. No controller connection or physical check was performed.

### M2. Locate EG22, migrate the mounting and preserve Refine Job ownership


Add Locate EG22 to the Calibration Placement group. Make this the first consumer of the shared three-plane editor. Show the rough JSON chooser, XPlane/YPlane/ZPlane counts and RMS residuals in mm, ball radius and Apply/Cancel. An optional read-only model label can identify the built-in EG22. Omit CAD selection and datum correspondence in this variant. Use the existing measuring or rough geometry icon. Use the built-in deployed `EG22.brep` and the shared CAD placement described below. Geometry must still show the accepted gauge and allow an existing Refine Job to select it. In Geometry, classify the gauge by active placement state so a synthetic rough mounting appears as rough.

Use exactly the version 2 three-plane shape in `settings/EG22_rough.json`: `model`, `source` (`synthetic` or `measured`), positive `ballRadiusMm` and `roughPoints` with X, Y and Z arrays. Every element is exactly three finite JSON numbers in BASE mm. Require at least three noncollinear observations per group. Use the recorded nominal radius of 1.5 mm for the current inputs. Keep the source, original observations and CAD association together. Fit the three planes and compute registration as described in **Shared registration** below.

Use one scene-side placement record per solid. Generalize the existing mounting data in `scenegeometry.h` and route the gauge reader, installer and existing precise-result publisher in `sceneendgaugeplacement.cpp` through the same acceptance operation. Provide the combined calibration and existing EG22 refinement callers with the gauge mounting they already consume. Draw the accepted solid using its native model and rigid placement. Preserve its axes. Permanently remove the EG22 stand from its drawing and the retired clamp restrictions from placement and sampling. Keep fixed scene fixtures independently placed.

Use a versioned placement document in the configured settings directory, for example `settings/workpiece_placements.json`, with one active record keyed by persistent workpiece ID. Each record carries model designation, CAD source and immutable CAD revision, active placement revision/state, native datum correspondence, accepted transform, observation source and data needed to replay the fit. Preserve raw precision. For the gauge use the existing key `fixture:end-gauge`. Keep rough inputs as inputs and retain provenance from a later accepted refinement. A changed accepted rough dataset supersedes any active refinement even if the numerical transform happens to agree. An unchanged reapply of an already active rough record leaves dependencies valid.

When the gauge record has never been migrated, seed its active placement from the supplied synthetic version 2 input. Preserve `settings/EG22_precise.json` and its archive references intact as the previous measured result. Subsequent accepted placements use the active record. Remove filename precedence from startup, mode changes, agreement checks and the existing precise commit path. Repeated startup must respect the active revision even if the old precise file exists. Read historical `GE-22` and `wide/end/top` (X/Y/Z), the original mounting digests and LF/CRLF variants where older jobs require them. Use EG22 in new labels and placement data. Preserve legacy record formats for replay. A corrupt existing store or an unreadable CAD revision gives a recovery error and must never trigger first-run migration.

In `src/application/scene/scenemodel.cpp`, update `resolveJobWorkpiece()`, `previewRefineJob()`, `refineScanError()`, and insertion/removal/refresh callers to use the placed object's identity and CAD revision. A Refine Job owns the job UUID, definition revision and native face/grid definitions. A generated path additionally owns the accepted placement revision and the measuring inputs used to generate it. Before publishing an asynchronous calculation or accepting a refinement, compare these captured revisions with the current object. Preserving a scene ID alone would make the old pointer/ID checks insufficient. Apply a changed placement to the same scene row, keep name, selection and visibility, recalculate marker positions and invalidate dependent generated paths, sampled preparations, pending results and combined paths. Use existing path removal and preparation cleanup signals. Keep unrelated jobs and paths. The existing EG22 Reassign action commits through this operation after its existing provenance and archive checks. A changed CAD revision leaves the saved definition visible for reassociation and prevents old face indices from being used.

**M2 implementation decisions.** Share the staged drawing lifecycle and publication under a stable ID. Keep sphere display toggles in the sphere branch. A native datum result carries the three supporting planes, CAD tolerance and revision from the loaded solid. A placement record and a separate draft are needed to compare the previous accepted revision under lock and discard preview without changing paths.

**Offline acceptance.** With both original gauge files present, startup selects the synthetic rough placement. Locate EG22 shows five points and 0.0000 mm RMS per plane at four displayed decimals. Its native origin and axes match the numerical reference below, and only the EG22 solid and its three axes are drawn. Restart twice and confirm the precise file still contains the previous measured job. In Geometry, open the existing Refine Job with UUID `17c12137-9b2b-46bf-86dc-55a84888f88b` on the unchanged deployed CAD. The same definition revision and native cells appear on the relocated gauge. Cancel a reposition and retain its previous path. Apply a real change and observe that only dependent paths require regeneration. Accepted probe values remain identical.

### Shared registration for the two solids


Resolve the supporting plane of each signed native datum from the accepted model's oriented planar faces, accounting for each face's local location and material side. For this Native XYZ workflow, match X=0, Y=0 and Z=0 within CAD tolerance and check their supplied outward directions. Require one solid with an unambiguous supporting plane for each role. Coplanar pieces with consistent outward direction can identify the same supporting plane. Holes bound the finite face used later for picking or grid classification. The calculation of a plane intersection uses the infinite supporting planes. Return native plane information to Geometry as ordinary numerical values. Keep OCCT shapes and face ordinals owned by the viewport revision.

Fit each measured group independently with `Plane::fromPoints()`. Compute its signed perpendicular residuals and RMS, the square root of the mean of their squares, in mm. The numerical normal sign supplied by that function has no material-side meaning. For each group, compare the other two groups with its fitted centre plane. For the approved solids the CAD material and the other face interiors lie on the inward side of each supporting face. In the synthetic gauge, all Y and Z samples have larger BASE X than the X group. This identifies the inward side there and the opposite side as outward. Use signed perpendicular distances for this comparison at every orientation.

Concretely, for each of the two possible normal directions evaluate the signed distances of the other groups to the centre plane (positive means toward the proposed exterior). Allow a band for the ruby offset, the observed plane-fit scatter and CAD numerical tolerance. One conservative rule for these perpendicular datums is to use the rough radius plus the maximum absolute fit residual across the three groups plus the CAD length tolerance as the band in mm. Require evidence beyond the band on the material side from each other group, with no point clearly on the opposite side. A group entirely inside the band gives insufficient evidence. Reject conflicting or insufficient evidence with the named datum, involved groups and their signed distance ranges. Record the band actually used. Its purpose is deciding a sign for these rough observations, not certifying measurement accuracy. Do not choose a sign using a BASE axis, the previous pose, or an operator switch.

Once oriented, subtract the observation compensation radius from each outward unit-normal plane offset, expressed in the convention “normal dotted with point equals offset”. Reverse both normal and offset when flipping a fit. Use the three compensated equations for a rank-revealing solve of their single intersection. Preserve finite, conditioning and angle checks appropriate to the nominal orthogonal datums. The old EG22 fitter checks a singular-value ratio of 0.1 and 85–95° inter-plane angles. Preserve those safeguards for the two orthogonal models and report the measured values on rejection. Remove the 15° constraint against fixed BASE axes. Keep signed residuals on the original centre planes.

For each triple, construct a frame at its intersection. Set positive Z along the Z-face outward normal. For these solids positive native X is opposite the X-face outward normal. Project that positive-X direction into the plane perpendicular to Z and normalize it. Set positive Y to Z crossed with X. Check that positive Y agrees with the measured outward Y side and the frame is finite, orthonormal and right-handed. Apply the same convention to the native and measured triples. Compose the measured datum-frame transform matrix with the rigid inverse of the native datum-frame transform matrix. Use `prjUnitOnPlane()`, `isBasis()`, `makeTransform()` and `inverseRigidTransform()` once their preconditions hold. The result is the native-model-to-BASE transform matrix. The tertiary Y plane locates the origin along the primary/secondary intersection line. It does not tilt the chosen axes.

The common registration returns the signed plane residuals and transform. EG22 separately checks the finite native face extents. The retired stand and its clamp exclusion play no part in the new mounting. Preserve the historical precise reader's required checks and observed compensation radius. Factor the common signed-plane-to-placement calculation so later refinement can supply measured centres, its own side evidence and its accepted effective radius. Rough Locate has no dependency on those later radii.

**Numerical acceptance reference.** The synthetic centre planes have BASE X = 1048.169011, Y = −119.459376 and Z = 377.735885 mm. Moving from probe centre to material adds 1.5 mm to X and subtracts 1.5 mm from Y and Z. The expected native origin in BASE is **(1049.669011, −120.959376, 376.235885) mm**, with identity rotation. A useful second offline case is a rigidly rotated copy of these observations. For a hypothetical +90° rotation about BASE Z around the BASE origin, replace each triple (x, y, z) by (−y, x, z). The expected origin is (120.959376, 1049.669011, 376.235885) mm, native positive X points along BASE positive Y, and all three counts and RMS values are unchanged. This acceptance example detects accidental reuse of the BASE sign rule.

### M2 implementation evidence, 2026-11-30


**Declarations and ownership.** `ThreePlaneObservations::fit()` takes the three signed native CAD planes and returns the fit, residuals and side diagnostics. `EndGaugeObservations::fitGauge()` adds the physical gauge face bounds. At `src/application/scene/scenemodel.cpp:590`, both fixture editors stage by target, shape and preview flag. Restore and publication share the scene ID and object lifecycle. Sphere display toggles and sphere calibration-centre acceptance remain sphere-specific. The two fixture kinds can hold separate drawings during asynchronous startup. No changed operation needs more than three parameters.

**Bodies and callers.** At `src/viewport/occt/cadloadworker.cpp:25` the native data comes from the one loaded solid, including face location, surface handedness and face orientation. At `src/geometry/endgaugefit.cpp:33` the measured sign comes from both other point groups. The compact JSON observation digest, placement revision and CAD SHA-256 are distinct. At `src/application/scene/sceneendgaugeplacement.cpp:304` rough Apply and precise Reassign compare the expected prior disk record under lock. Review corrected the conflict check to use the draft's captured record and retained LF/CRLF legacy identifiers as individual digest strings. Failure can restore the prior drawing. Reapplying equivalent data preserves paths. At `src/application/scene/scenemodel.cpp:441` a generated motion must still match the active revision. Reopening and saving an unchanged native job grid preserves its definition revision across relocation.

**Drawing and contact checks.** At `src/application/scene/sceneobject.cpp:230` the sphere keeps its stand. The EG22 branch emits one solid and three axes. Review removed the former clamp limits from gauge registration, native scan sampling and the combined gauge route's radius check. Sampling still checks trimmed material points, native planes and outward sides. Contact coordinates and search routes of the combined calibration procedure remain as before.

**Size accounting.** Counts use the working files at the start and end of M2, including pre-existing edits in both baselines. No new source files, build inputs, tools or CAD assets were required.

| Category | Files | Physical lines before / after | Nonblank lines before / after |
| --- | ---: | ---: | ---: |
| C++ | 24 | 5862 / 6201 | 5319 / 5647 |
| QML | 4 | 1454 / 1487 | 1284 / 1317 |
| Subsystem documentation | 4 | 1171 / 1164 | 1045 / 1038 |

The C++ growth covers signed CAD extraction, ambiguity diagnostics, record migration and revision-checked acceptance. Reusing the existing staged object and panel removed the need for a second scene transaction or a second panel layout. The old gauge replacement/selection handoff was removed. Source size measures implementation, not calculation time.

**Offline acceptance passed, 2026-11-30.** The operator confirmed the M2 workflow and unchanged native grid. The archive `records/2026-11-30_00-18-08_scan/2026-11-30_00-18-08_scan.zip` contains plan.csv, scan_data.txt and session.json. The sampled synthetic EG22 has identity rotation and origin (1049.669011, −120.959376, 376.235885) mm in BASE. Refine Job `17c12137-9b2b-46bf-86dc-55a84888f88b` retained revision 3. The archive records 31 touches, 100 steps, G1 and a search feed of 1 mm/s. The applied probe parameters still come from `2026-11-21_19-32-00_calibration`. The nominal ball radius is 1.5 mm and the G1 compensation radius is 1.3410898155643327 mm. Physical calibration Reassign remains pending.

### M3. Locate and reimport an external STEP workpiece


In the Geometry group of `ModeToolBar.qml`, add Locate Workpiece as a separate Tool and preserve the Import Geometry menu and its existing actions. Open the same three-plane Properties editor as EG22, with a STEP file selector and the read-only row “Datum correspondence” displaying “Native XYZ”. With a single external workpiece selected, reopen its accepted inputs for repositioning. With no such target, start a new workpiece draft. Give a newly accepted instance its own persistent UUID even if another object uses identical CAD bytes. The Calibration actions always target their named built-in fixture. File browse accepts selecting the same file again, which explicitly requests reimport or retry. A partial input can show its counts, residuals or CAD loading status. Enable Apply only when both current inputs yield a valid complete preview.

Extend the serialized worker in `src/viewport/occt/cadloadworker.cpp` to read user `.stp` and `.step`. Reuse the existing converter's STEP transfer logic (read, transfer roots, obtain one shape, reject failed or empty transfer) through a small private shared implementation if it removes duplication. The bundled OCCT 8.0.0 reader supports `ReadStream`. Read through QFile for Windows paths, parse and hash the same bytes, establish mm length units, and preserve the STEP model's native origin, orientation and internal placements. Check that the requested workpiece is one supported solid and its signed planar datums resolve before accepting it. No recentring, bounding-box frame or refitting of CAD geometry. Keep the robot/deployed BREP loader and build-time converter working. Add the private STEP reader dependency `TKDESTEP` to `src/viewport/CMakeLists.txt` and the OCCT runtime dependency roots in `cmake/DeployOcct.cmake`. Preserve the OCCT, Qt and CMake minimums, packaging and hot reload behavior.

In `OccController::insertObject()`, `startModelLoad()`, `finishModelLoad()` and workpiece face/revision lookups, distinguish the file locator, the immutable accepted import and the outstanding request. A model revision identifies the parsed content and the native face map under the importer settings/version. Preserve existing BREP digest compatibility. A reused path can return different content or a previously failed import can succeed. Pin each accepted drawing and its users to their accepted revision. Publish worker results only for a still-current draft/request. Applying one of two workpieces sharing the same path must not replace the other's accepted model. Use the same indexed native topology for rendering, picking and datum lookup. Apply `DrawingModel::modelInBase` once on the displayed solid and keep its subshape locations. Restore a model only when the loaded content and face map agree with the saved revision. If the source changed externally, report it and allow explicit reimport. Never silently use fresh ordinals for an old face definition.

**Offline acceptance.** Before BlankHoles is supplied, use `resources/deploy/cad/fixtures/EG22.stp` with the synthetic EG22 triples as a separate external instance. The external and built-in solids must yield the same expected placement. Verify that the toolbar actions, fields and Cancel behavior differ only as specified. Use disposable input copies for the same-path cases: a failed import followed by valid content must succeed through the same selector, while a changed valid revision requires explicit reassociation of existing faces. A byte-identical compatible reimport retains them. A late completion after Cancel, a second selection or target removal cannot republish the first preview. Existing instances sharing the path retain their own accepted revisions and report external source mismatch where relevant.

### M3 implementation evidence, 2026-11-30


**Declarations.** `src/viewport/include/viewport/stepimport.h:11` carries the immutable native source, signed datums and digest of the imported bytes. `src/application/scene/sceneendgaugeplacement.h:41` holds the two input selections, target and outstanding CAD request while the operator edits. A filename cannot identify which of two reads completed or keep the earlier solid available. New and changed functions take at most three parameters and return their results directly.

**Bodies.** `src/application/scene/sceneendgaugeplacement.cpp:297` uses the common three-plane fit for external solids and the gauge fit for EG22. At line 360, Apply checks the CAD bytes and compares the captured prior placement under the settings lock. At line 572, startup checks the stored model revision and transform before installing the drawing. `src/viewport/occt/cadloadworker.cpp:121` transfers the file bytes in mm, unwraps a single solid with its locations, and indexes its native faces. The STEP revision hashes source bytes by digest, the importer convention and the serialized native topology. Deployed BREP revisions keep their historical digest.

**Callers and corrections from review.** `src/application/qml/Views/Workspace/ModeToolBar.qml:259` opens the existing Locate panel in Geometry. Source review traced empty, loading, failed and complete inputs through the fixed Properties region. Selecting the same STEP queues a fresh request. At `src/application/scene/sceneendgaugeplacement.cpp:594` superseded requests cannot stage geometry. At `src/application/scene/sceneobject.cpp:246` a preview carries the display shape but supplies no accepted mounting to Refine Job lookup. SceneModel stages, restores and accepts by placement key, including when independent instances restore during editing. At `src/application/scene/scenescan.cpp:58` an external selection receives an EG22-only generation diagnostic before probe or fixture checks. The published instance stays selectable for native Refine Jobs.

**Size accounting.** Physical and nonblank lines compare the working files at M3 entry and handoff, including previous edits in both baselines. The two new headers share STEP transfer with the converter and expose its opaque import result to the scene. Growth in placement code covers partial input, overlapping requests, restart recovery and per-instance record comparison. The editor, fit and placement transaction are shared.

| Category | Files before / after | Physical lines before / after | Nonblank lines before / after |
| --- | ---: | ---: | ---: |
| Application and viewport C++ including shared reader | 16 / 18 | 5081 / 5476 | 4672 / 5042 |
| Build-time converter C++ | 1 / 1 | 76 / 45 | 68 / 40 |
| QML | 5 / 5 | 1889 / 1992 | 1667 / 1768 |
| CMake inputs | 3 / 3 | 188 / 190 | 178 / 180 |
| Contract and operator documentation | 2 / 2 | 785 / 797 | 752 / 763 |
| This ExecPlan | 1 / 1 | 223 / 250 | 112 / 129 |

**Acceptance status.** The operator exercised the UI and authorized M4. Individual outcomes for packaged STEP loading, same-path retry, stale completion, independent instances and compatible face restoration remain unconfirmed.

### M4. Integrate BlankHoles and accept the offline workflow


At this milestone the user supplies `BlankHoles.stp` and `blankholes_rough.txt`. Keep the supplied originals intact. Place the workpiece source assets under `data/workpieces/blankholes/` and its converted rough input beside them as `blankholes_rough.json`. Read the physical X/Y/Z face grouping in the text file, extract only the BASE X/Y/Z coordinates from each E6POS, preserve order and precision within each group, and produce the M2 version 2 schema with model `BlankHoles`, measured source and `ballRadiusMm` 1.5. Retain the originals for traceability. The approved input contains five observations for each of three planes. Report an absent group, invalid coordinate or inconsistent source count before conversion is accepted. ABC, status and turn are outside this rough Cartesian format. This is a data conversion for the supplied file, without a new general KRL parser or import workflow.

Use the actual STEP revision to confirm one solid, native datum intersection at (0, 0, 0) mm and outward faces −X, +Y and +Z. Report any mismatch against the supplied revision and keep Apply unavailable for that pairing. Do not substitute coordinates or face numbers from an earlier export. Load the converted file through Locate Workpiece. Add no BlankHoles branch to the registration code or editor.

**Offline acceptance.** Preview all three groups with five points each, their actual calculated RMS values, a 1.500 mm ball radius and Native XYZ correspondence. Compare the result with the imported solid, signed native faces and compensated datum intersection. Apply, reopen Locate, cancel another draft and restart. The same workpiece, revision and transform must return. Select an unchanged-CAD Refine Job and inspect its native faces and grid on the moved object. Confirm the synthetic EG22 placement and accepted probe parameters survive the independent BlankHoles operation. Record actual input digests, accepted transform and observed residuals in this plan when available. If the supplier files are pending, M1–M3 can be accepted and M4 stays open.

### M4 data evidence, 2026-11-30


All three files are in `data/workpieces/blankholes/`. The two supplier copies match the desktop originals by SHA-256. Git attributes preserve their original bytes and the converted JSON line endings across checkouts.

| File | SHA-256 of file bytes |
| --- | --- |
| `BlankHoles.stp` | `4f9665e6d60f24b9bbf2ef85088514187cbde93352dabc9080b37d4946c2dbc0` |
| `blankholes_rough.txt` | `753e723f1effe48a533c31145e4c392ece2330b0cbbf7c6ebd349134cb972eb7` |
| `blankholes_rough.json` | `619d3a2282aa71b1ddd90df2bbdb939ab8b6949e558ce82ed427a79d5fe39220` |

The E6POS names identify the physical face. XX1–XX5 supply X, XY1–XY5 supply Y and XZ1–XZ5 supply Z. Each array contains the five BASE XYZ triples in acquisition order for that face, with the recorded decimal precision. The version 2 JSON specifies model `BlankHoles`, source `measured` and ball radius 1.5 mm.

Static inspection of the millimetre STEP representation #24 found one solid #13 with closed shell #14. Face #48 reverses plane #74 at X=0, giving outward −X. Face #58 follows plane #168 toward +Y and face #57 follows plane #161 toward +Z. The three planes intersect at native (0, 0, 0) mm within the file's 0.00001 mm uncertainty. These identifiers refer to STEP entities in this file.

**Operator evidence pending.** Select the STEP and JSON in Geometry → Locate Workpiece and perform the offline acceptance above. Record the three displayed RMS values in mm, the application's imported CAD revision and the accepted transform matrix after Apply. These values require operator observations.

## Interfaces and Dependencies


Keep C++ numerical geometry independent of Qt Quick, settings files, object IDs and OCCT shape ownership. One registration operation receives the three native datum planes and the measured observations with their compensation and side evidence, and returns either a diagnostic or one rigid placement with per-plane counts, residuals and side diagnostics. Reuse the existing fitter and mounting result types where their semantics match. The sphere uses its existing independent fit. Application owns the Locate draft, persistent IDs, active revision and Apply/Cancel. Viewport owns immutable shapes, native face maps, applied drawing transforms and request completion. QML issues actions and displays returned values. Store only one authoritative accepted value for each object.

The existing `SceneScan::generate()`, `finishMeasurements()` and `reassign()` are integration points for placement staleness and the current EG22 publisher. Keep the existing EG22 acquisition, archive checks, route types and physical admission rules. A newly saved generic three-plane Refine Job can own faces and grids without being eligible for the existing EG22 sampler. Make unsupported execution explicit. The later Scan plan will generalize measurement acquisition consumers, use the same registration operation, and reuse spherical routes and the fixed-probe Verification solve in `src/trajectories/probe/probecalibrationfit.cpp`. It will assess intersection along free transfers around the isolated workpiece. Combined calibration will obtain effective G1/G2 radii later. None of these later operations is an acceptance criterion here.

## Concrete Steps


Work from the repository root. Before each implementation milestone, inspect the current working tree, including untracked scene sources. Read the affected sections of `docs/code_context/AGENT_CONTRACTS.md` (Build and modules, Viewport and CAD, Geometry and scene, Machining and playback, QML), then the producers and consumers named above. Update the owning contracts during implementation where this plan changes their guarantees. Before each logical C++ change reread the mandatory style and reduction sections of `AGENTS.md`. Record before/after file and physical/nonblank line counts by source category, necessity of new ownership, and a separate file/line review of declarations, bodies and callers here. Keep unrelated work intact.

    git status --short
    rg -n "readSphereFile|readEndGaugeFile|endGaugePath|reassignPrimaryCentres|scanInputError|probeSetupError" src/application/scene
    rg -n "resolveJobWorkpiece|previewRefineJob|refineScanError|workpieceModelRevision|finishModelLoad" src/application src/viewport
    git diff --stat
    git diff --check

Review new files separately, since ordinary diffs omit them. For a specifically authorized offline build, use the matching installed Qt/MinGW kit. From the repository root, with PowerShell variable `$kitBuild` set to the verified build directory, use `cmake --build "$kitBuild" --target RoboCrapGeometry RoboCrap3D robocrap`. Check the source directory, compiler, Qt paths and build mode in CMakeCache.txt first. If application QML lint is separately requested, use the available `robocrap_qmllint` target with hot reload off. Offline launch uses the resulting robocrap executable with devices disconnected and disposable settings/input copies for the failure and migration cases. Apply the specific validation permissions in `AGENTS.md`. No new project test target is required.

## Validation and Acceptance


Use the operator observations in M1–M4 as milestone evidence. Check the normal action sequence from the toolbar, including switching editors, loading, error, valid preview, Apply, Cancel and restart. The Properties panel and scene viewport retain their dimensions through transient state changes. To exercise sign ambiguity, use offline groups whose other-face observations lack a clear common inward side for a named plane. Expect a plane-specific diagnostic, disabled Apply and an intact accepted scene. A rotated mounting with decisive relative evidence must succeed. Use observed residuals at full precision for acceptance calculations and round only the displayed values.

For persistence, record the workpiece key, CAD revision, placement revision and saved job UUID/revision before and after a placement-only change, a CAD change, an unchanged Apply and a Cancel. Only an actual accepted change should supersede refinement or invalidate dependent paths. Verify both disk restoration and mode re-entry. Synthetic input remains labelled synthetic and offline. Report static checks separately from any executed UI/build checks, with missing acceptance evidence marked pending.

## Idempotence and Recovery


Copy input evidence and verify the candidate before publishing. Reuse `QLockFile`, the per-record comparison in `src/application/scene/scenemodel.cpp::writeRefineJob()`, and atomic `QSaveFile` replacement. Under the lock, reread the current record, compare the revision captured on opening the draft, preserve independent records and reject conflicts. Validate the drawing before the durable commit and retain the old drawing for rollback if the write fails. Publish the accepted scene values and invalidate old dependencies only after successful commit. On restart after a successful write, the committed record controls restoration. Report any failed drawing restoration and block use of the inconsistent target until it is restored. Apply the same rule to explicit sphere reassignment, including its probe values.

Keep the accepted raw triples and fit inputs in the placement record, so replacing or losing an import JSON cannot silently relocate the object on restart. Persist a portable source locator where available plus the CAD revision. A missing or changed STEP produces an unavailable/stale model diagnostic and a route back to the Locate selector. A failed import leaves the previous committed model and evidence intact. Stale or missing CAD continues to block operations that require verified topology. Keep legacy precise evidence in place without a history browser, rotation policy or automatic fallback.

## Artifacts and Notes


The deliverable of this planning task is this file alone. During implementation, record each milestone's observed operator result, source changes, size accounting and remaining validation next to its progress entry. Keep source checks, observations and measured results distinguishable from the expected numerical examples.

Revision 2026-11-29. Initial plan incorporates the approved toolbar separation, automatic side determination, explicit SPH25 calibration reassignment and staged delivery of the BlankHoles inputs.

Revision 2026-11-30. Recorded the accepted M1 G1 archive and M2 implementation. The EG22 stand and old clamp exclusion are permanently retired.

Revision 2026-11-30. Recorded the operator's M2 acceptance and archive, implemented M3 external STEP placement, and left M3 offline acceptance and M4 open.

Revision 2026-11-30. Integrated the supplied M4 data and recorded its provenance and native geometry. Functional acceptance remains with the operator.
