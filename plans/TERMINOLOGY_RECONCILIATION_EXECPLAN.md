# Reconcile RoboCrap terminology across measurement, machining and controller jobs

This is a living ExecPlan governed by repository-root `PLANS.md` and `AGENTS.md`. Maintain `Progress`, `Surprises & Discoveries`, `Decision Log` and `Outcomes & Retrospective` at each stopping point. End every revision with a dated note explaining what changed and why.

## Purpose / Big Picture

Operators should see whether a label means a probe input, a mapped output or program completion. Developers should be able to follow a path from the physical object to a prepared job, an attempt and its saved record. Offline search analysis must use a recorded feed. Each controller program must accept only its own operation in row 1 of `shared_data.txt`, with no format version. Existing archives remain untouched.

**Scope.** The original planning authorization covered only `AGENTS.md`, this plan and `docs/ROBOCRAP_TERMINOLOGY_REGISTER_207.md`. The owner separately authorized and accepted M01–M12 and reported partial acceptance of M13, M14 and M16. The owner accepted M15 (#209) after independent documentation review. For M17 the owner completed offline acceptance and manual integration, then requested documentation and acceptance subject to the restored INI hash check. The register defines the implementation scope; the project-wide rule against backward compatibility does not initiate a legacy-code audit. Implementation, running checks beyond document/source and Git review, changing installations and integrating a PLC project are not authorized by drafting this plan. Each milestone has a separate implementation and acceptance record.

## Progress

- [x] (2026-12-16 22:41Z) Inspected the working tree, register, project rules, active source and contract anchors.
- [x] (2026-12-16 22:49Z) Drafted the initial 17-milestone plan; no implementation started.
- [x] (2026-12-16 23:54Z) Applied the owner's planning review: 214 positions, 208 active, six excluded. Split session handoffs, scoped evidence and native integration. No implementation or acceptance claimed.
- [x] (2026-12-17 00:29Z) Extended #214 to both desktop serializers and all three readers. Reconciled M08, M16 and M15 with the pre-release policy and updated KRL I/O rules. Planning only.
- [x] (2026-12-17 00:44Z) M01 implemented shared CAD owner and fitting names (#38–46, #163–164).
- [x] (2026-12-17 00:44Z) M01 source review: checked owner identity, both fits, callers and scoped diff.
- [x] (2026-12-17 00:56Z) M01 accepted: owner reported independent source review, Debug build and launch passed.
- [x] (2026-12-17 00:58Z) M02 implemented Locate, model identity and selection names (#32–37, #47–48, #157–162, #165–168).
- [x] (2026-12-17 00:59Z) M02 source review: checked all three Locate routes, retained IDs, picking, stale sources and placement.
- [x] (2026-12-17 01:12Z) M02 accepted: owner reported independent source review, Debug build and launch passed.
- [x] (2026-12-17 01:14Z) M03 implemented Planar editor, contacts and resource changes (#1–20, #190–191, #193).
- [x] (2026-12-17 01:15Z) M03 source review: corrected the point-picking guard and checked editor, contact, motion and resource references.
- [x] (2026-12-17 01:31Z) M03 accepted: independent source review, owner Debug build, launch and Planar editor opening passed. Both error-message branches were verified statically.
- [x] (2026-12-17 01:32Z) M04 implemented Scan publication, the shared probe editor and Combined-only insertion (#21–31, #57–58, #93–95, #189, #192, #212).
- [x] (2026-12-17 01:32Z) M04 source review: checked replacement and rollback, selection signals, workspace filtering, presets and Planar field uses.
- [x] (2026-12-17 01:44Z) M04 accepted: independent source review, owner Debug build, launch, Sphere Scan and Combined Calibration editor checks and Combined Calibration Path replacement passed.
- [x] (2026-12-17 01:46Z) M05 implemented Measuring, Combined review, JSON I/O, sampled setup and SPH25 documentation (#49–55, #59–60, #76–81, #99, #195, #208).
- [x] (2026-12-17 01:46Z) M05 source review: checked registration, both snapshot states, Scan compensation, review, rollback and SPH25 evidence.
- [x] (2026-12-17 01:54Z) M05 accepted: owner reported independent source review, Debug build and launch passed.
- [x] (2026-12-17 01:57Z) M06 implemented shared motion and tool-frame names (#138–147, #150–155, #188).
- [x] (2026-12-17 01:57Z) M06 source review: checked solver, transfer timing, sampling, drawing frames, properties and notifications.
- [x] (2026-12-17 02:09Z) M06 accepted: independent source review, owner Debug build and launch passed.
- [x] (2026-12-17 02:11Z) M07 implemented machining and import names and binding-based editor selection (#92, #98, #101, #127–137, #148–149, #170, #201).
- [x] (2026-12-17 02:11Z) M07 source review: checked both imports, saved paths, admission, editor branches, timing, archive keys and playback ownership.
- [x] (2026-12-17 03:09Z) M07 #201 corrected the editor, path names, diagnostics and contracts to match Q37. Reviewed the six renamed locals and all consumers. Updated wording only for M08, M15 and M16.
- [x] (2026-12-17 03:17Z) M07 accepted: independent source review, owner Debug build, launch, both Chamfer editor checks, HOME PTP preview and Cancel passed.
- [x] (2026-12-17 03:20Z) M08 implemented sampled jobs, identity, queued payloads and sphere plan names (#82–84, #105–114, #196).
- [x] (2026-12-17 03:21Z) M08 source review: checked identity matching, probe sampling, both serializers and capture ownership for all three operations.
- [x] (2026-12-17 03:31Z) M08 accepted: independent source review, owner Debug build of `robocrap` and launch passed.
- [x] (2026-12-17 03:32Z) M09 implemented the job controller, attempt status, probe Resume and machining release names (#61–75, #102–104).
- [x] (2026-12-17 03:33Z) M09 source review: checked startup, admission, status, outcomes, interrupted ownership and release guards across C++ and QML.
- [x] (2026-12-17 03:40Z, owner report) M09 accepted: independent source review, owner Debug build of `robocrap` and launch passed.
- [x] (2026-12-17 03:40Z) M10 implemented correction permission, capture, archive and footer notice names (#56, #85–91, #96–97, #120–126).
- [x] (2026-12-17 03:41Z) M10 source review: checked both stream confirmations, identity filters, first failure, event order, both archive listeners, Retry and notice timing.
- [x] (2026-12-17 03:54Z) M10 accepted: independent source review, owner Debug build of `robocrap` and launch passed.
- [x] (2026-12-17 03:56Z) M11 implemented the X1.1 label, completion checks, start cancellation and shared Start reply (#115–117, #197–198, #210–211).
- [x] (2026-12-17 03:56Z) M11 source review: checked the completion sequence, dispatch, reply matching, recovery feedback and disabled Stop Machining.
- [x] (2026-12-17 04:05Z, owner report) M11 accepted: independent source review, owner Debug build, launch and X1.1 PROG_DONE label check passed.
- [x] (2026-12-17 04:05Z) M12 implemented the two probe tags, countsPerUnit and QxBipolarBar (#118, #156, #169). Y2.0 FRW MOT unchanged.
- [x] (2026-12-17 04:06Z) M12 source review: checked bit indices, display-only flags, sizing, units, log metadata, exports and all six bindings.
- [x] (2026-12-17 04:17Z) M12 owner-requested correction: set Fx to ±660 N and Fz to ±1980 N. Reviewed the bounds and shared label width.
- [x] (2026-12-17 04:22Z, owner report) M12 accepted: independent source review, owner Debug build, launch, PLC label checks and all six FTS indicators passed.
- [x] (2026-12-17 04:25Z) M13 implemented the three-profile seed, deployment, loader, Dashboard titles and current documentation (#202–206).
- [x] (2026-12-17 04:26Z) M13 source review: compared retained fields by driver, both deployment paths, diagnostics, row actions and panel sizing.
- [x] (2026-12-17 04:43Z, owner report) M13 independent source review, home configuration comparison and Network and Dashboard UI checks passed.
- [ ] M13 deployment verification pending: fresh seed, closed-app edit, relaunch without rebuild and non-overwriting redeployment using the owner Debug build.
- [ ] M13 work installation acceptance pending, independent of the home comparison.
- [x] (2026-12-17 04:45Z) M14 implemented offline tool terminology, corrected record references, deleted the retired converter and removed the assumed search feed (#179, #183–187, #207, #213).
- [x] (2026-12-17 04:45Z) M14 source review: checked all three reader calls, feed handling before packet processing, unchanged metrics, Delay matching, replay and force units.
- [x] (2026-12-17 09:13Z) M14 independent source review passed, reported by the owner.
- [ ] M14 execution on actual archives remains unverified, including recorded-feed and missing-feed behavior.
- [x] (2026-12-17 09:14Z) M16 #176–178 edited and reviewed CELL comments separately: three replacements, no executable changes.
- [x] (2026-12-17 09:22Z) M16 #214 implemented both desktop writers, all three local readers, shared I/O checks, current contracts and pending checks.
- [x] (2026-12-17 09:22Z) M16 source review: compared row layouts, digest and publication paths, reader order, rejection, cleanup and diagnostics.
- [x] (2026-12-17 09:36Z, owner report) M16 independent source review, owner Debug build of `robocrap` and launch passed.
- [ ] M16 deferred: offline WorkVisual 4.0 checks for the matched modules and helpers.
- [ ] M16 deferred: validate all three readers without motion on the target using valid and malformed fixtures under separate authorization.
- [ ] M16 deferred: coordinate and verify matching desktop/controller deployment under separate authorization; record fresh publication evidence separately.
- [x] (2026-12-17 09:43Z) M15 #209 documented current format-1 records, operation-only jobs and offline search in `docs/code_context/RECORDS_FORMAT.md`.
- [x] (2026-12-17 09:43Z) M15 documentation review passed: compared both serializers, three KRL readers, record writers and offline analysis, including partial acquisition.
- [x] (2026-12-17 09:50Z, owner report) M15 accepted: independent documentation review passed.
- [x] (2026-12-17 09:52Z) M17 #171–175, #199–200: checked references and addresses, then edited only the separate export.
- [x] (2026-12-17 09:53Z) M17 bridge status and build passed for the separate output recorded below.
- [x] (Recorded 2026-12-17 10:56Z, owner report) M17 offline acceptance: the owner inspected, successfully compiled, saved and closed the project in ISPSoft Offline.
- [x] (Recorded 2026-12-17 10:56Z, owner report) M17 integration: the owner personally integrated the saved project into `isp/RoboCrapPLC/`. No delegated replacement was needed.
- [x] (2026-12-17 10:56Z) M17 accepted: independent review confirmed all seven changes in snapshot `20261217-131203717`. The restored INI hash matched and all three active documents now use the integrated names.

## Surprises & Discoveries

M17: ISPSoft reallocated three internal WORD addresses during compilation. The reviewed post-compilation allocation is `RequestedProgram = W5001` (formerly W5003), `StartSequenceStep = W5002` (formerly W5004) and `StartSequenceResult = W5003` (formerly W5005). The independent review found no change to PLC logic, physical I/O or communication addresses.

M17: `RobotHandler/Transitions/TR_Request.st:1` also tests the requested program. The old `FB_IOMonitor.st:17` comment attributed all three fields to RobotIo, but `FB_RunSetVar.st:15,28` writes the program. The PLC and `src/devices/plc/plcmessagemanager.cpp:96–101` allow 1–4, including placeholder 4. The three active jobs do not define the protocol limit.

M15: A Scan execution without detections still writes both CSV headers (`scenescan.cpp:400–401,430–431,445–446,475,507`). Calibration skips `touches.csv` in that case, but can retain `residual_sets.csv` if a computed fit fails later statistics checks (`scenejobcontroller.cpp:745–773`). File presence alone does not establish a successful fit.

M16: The existing Scan tail check used a little-endian byte cast. KSS 8.3 SI §11.13.3 permits comparisons of CHAR with numeric ASCII codes. CREAD/CWRITE §6.16.3 documents binary read mode `rb`. Use both for exact CRLF checks without host text translation or a byte-order assumption. The incoming Calibration DAT also had a stale header comment at line 19; only that comment changed.

M14: The current job controller already used `docs/code_context/RECORDS_FORMAT.md` at `scenejobcontroller.cpp:134`. Only five headers and two Python docstrings still needed the path correction.

M13: The obsolete inverter appeared not only in the open question but also in the switch and adapter descriptions at `ARCHITECTURE.md:25,35`. Removed that network assumption, not the physical H100 or its Y2.0 wiring. The pending Network check at `WORKFLOW_VALIDATION.md:152` also cited superseded 8/4 px padding; the action now inherits QxButton's 8/6 px padding.

M12: The original display ranges in `FtsBars.qml:23–25` assigned ±1980 N to Fx and ±660 N to Fz, opposite to `docs/code_context/ARCHITECTURE.md:75`. The initial rename preserved those ranges. The owner-requested correction now matches the hardware table.

M12: The PLC window is not fixed independently of the tags. `DeltaModuleInput.qml:16` and `DeltaModuleOutput.qml:20` take the row's implicit width. Both columns contribute to `plcPanel.implicitWidth`, which sets both window width limits in `Main.qml:378–380`. A wider X2.0 row could shift the Y2 column. No rendered width or clipping was measured.

M11: The two probe Start aliases had no desktop readers. `RobotProgramRun::observePlc` already matched all three programs using the common reply, program number, job ID and execution UUID.

M10: The old comment at `rsidevice.h:67` described only the probe echo. Chamfer enters Stopping on the echo but confirms exit only on a subsequent Start 0 before the deadline. The recorder checks this flag for Chamfer only. The old flush comment at `sessionrecorder.h:52` sat above the Chamfer arming signal and described only Calibration. Corrected both descriptions without changing either check.

M09: The old Resume comment in the controller header at :89 named only program 1. The run actually accepts both numbered operations when paused. The Scan contract described this without using the old identifier; the pending motion check in `plans/CALIBRATION_SCAN_EXECPLAN.md:467` still named the old method.

M08: `probetouchplan.cpp:133–141,166–170` reuses Verification directions but sets the pass purpose to Scan when a sphere feed is supplied. The old Sampling error named the directions rather than the required pass purpose. The Combined caller now lives in `scenemeasuring.cpp:435`.

M07 #201: `scenemachining.cpp:217–237` supplies the ellipse and cylinder axis, not evidence that the cylinder bounds a hole. `sceneobject.cpp:175` tests the workpiece owner, not the path source.

M07: `scenemodel.cpp:129,235,339` also reads the machining child for attempt ownership, dependent path removal and QML ownership. The similarly named `DrawingPart::geometry` is separate. The editor has a transfer acceleration field but no dynamic key for the Cartesian limit.

M06: `src/viewport/occcontroller.cpp:438–439` caches both optional frames even without a native surface. `src/viewport/occt/occviewwindow.cpp:240` reads them when recreating the viewport. Both uses belong to the DrawingPose rename, not just the adapter that applies a new pose.

M05: `docs/WORKFLOW_VALIDATION.md:86` also checked the former snapshot key. Updated that path for #195, separately from the obsolete Standalone SPH25 cases at :127–129 (#208). The `measuring_setup.primary` example at `RECORDS_FORMAT.md:119` describes historical v2 observations, not the current reader.

M04: `src/application/scene/sceneobject.cpp:147` also uses the Scan predicate for Properties. Updated this caller so Sphere and Planar retain their contact and orientation rows and Combined stays outside that branch.

M03: `PlanarScanPanel.qml:168` checks the target independently of the face-pick button. Leaving the former property here would reject point picking even with an assigned face. Changed the guard to `!root.target || !slot.faceIndex` and checked all remaining accesses.

M02: `src/viewport/occcontroller.cpp:617–637` returns after a numbered STEP completion. Only deployed loads emit both `modelLoadFinished(path)` and `cadModelsChanged()`, in that order, including on failure. The path filter in `scenecalibration.cpp:189` limits reload to EG22.

M01: `src/viewport/occt/straightedge.cpp:498,591` and `occviewport.cpp:374` use both IDs in the same expressions. Edge picking copies the drawing's persistent owner ID into the edge; binding checks and selection replay compare them.

At initial planning, branch `dev` at `bcf8e279a6673ff1fe9f4deca5eacf667158c455` had two untracked inputs: the register and `docs/studies/TERMINOLOGY_RECONCILIATION.md`. A checkout of that commit alone would omit both. This is historical context, not the starting diff for a later milestone.

The register's locations are hints, not replacement ranges. In `src/application/scene/sceneobject.cpp:174,273`, renaming both the pointer and the function gives a self-shadowing initializer; use `const auto* cadOwner = this->cadOwner()`. In `src/application/qml/Views/Workspace/ScanPathPanel.qml:33,89` the nested `Fields.targetName` already exists; the right hand side must be `root.targetName`. In `src/application/scene/proberun.cpp:65` a receiver already has the desired recorder signal name `captureClosed`; qualify the two different classes. These are resolvable scope collisions, not reasons to change the reviewed names.

At `src/application/scene/scenecalibration.cpp:510` the only call to `addCalibrationObject` already passes a `SceneTouchPath` with a motion and default source. In `src/application/scene/scenemachining.cpp:408–409` selection is attempted but publication is announced unconditionally afterwards. In `src/application/scene/scenescan.cpp:162–165` the signal requires editor origin and successful selection. No matching machining signal subscriber was found in the baseline; do not manufacture one.

The application starts with job cleanup, not just a window. `src/application/scene/scenemachiningpreparation.cpp:636–650,690–694` retires corrections, attempts to remove three working files and cleans the provisional recording directory. `cmake/DeployOcct.cmake:103–108` seeds a missing configuration during deployment, potentially **before launch**. Account for both facts in owner acceptance.

At the planning baseline, `src/application/scene/scenemachiningpreparation.cpp:55–57,505–547,612` emitted `4;1` or `4;2`; Chamfer already emitted `3` as a version. The latter bytes cannot distinguish the former version from operation 3. In `controller/krl/R1/Program/RSI/`, `RSI_Probe_Calibration.src:42–44` calls `READ_JOB()` after initial HOME, unlike `RSI_Probe_Scan.src:33` and `RSI_Chamfer.src:29`. Only Scan checked the tail through EOF before M16.

Open boundaries: M17 acceptance covers the integrated project, not external PLC clients or the installed PLC revision. The two deployed configurations and unknown external users of renamed APIs, map keys or records are not established by this tree. No further desktop naming conflict requiring a different target is known. If an actual dependency would require another behavior, alias, external change or migration, record the affected ID, file, conflicting input and required decision here; hold that change for the owner, not unrelated work.

The existing `build/Desktop_Qt_6_8_3_MinGW_64_bit-Debug/CMakeCache.txt` identifies this checkout, Qt 6.8.3 `mingw_64`, MinGW 13.1.0 64-bit, Ninja, Debug, `USE_HOT_RELOAD=OFF` and `FAST_QML_BUILD=ON`. Its settings and records paths point to this repository. No build was run. The native project includes tracked companions and backups, not just one `.isp`; the bridge does not carry all backups to its output.

## Decision Log

- Decision: Accept the owner-integrated M17 project on the independent snapshot review and the verified restored INI, not byte identity with the pre-compile bridge output.
  Rationale: The owner performed the integration directly. Compilation changed internal W allocations, not PLC logic, physical I/O or communication addresses. Rebuilding the export would not reproduce the saved project.
  Date/Author: 2026-12-17, owner and Codex, M17.

- Decision: Preserve the full program range, the local instance `runShutdown` and its LD device link. Change the FB type and its references, not the instance identity.
  Rationale: #173 changes a name, not request admission. #175 changes the definition used by the existing instance. Neither requires changing a value or reconnecting a network.
  Date/Author: 2026-12-17, Codex, M17.

- Decision: Describe publication, attempt outcome and fit availability separately in #209.
  Rationale: A failed attempt can have a complete manifest and partial measurements. A failed write can instead leave files without a manifest. Neither an installed table nor the sampled archive proves controller acceptance.
  Date/Author: 2026-12-17, Codex, M15.

- Decision: Share binary open, exact header and tail/close handling in REMOUNT_SHARE, rate reads with READ_FRAME, and the bounded probe command loop between the existing probe modules. Keep route-specific checks and the choice of operation local.
  Rationale: Scan's incoming tail and rate checks were local and its reads could continue after failure. The common operations need first-error diagnostics, including CHAR codes and checked formatting; reusing only the existing pose readers would duplicate those checks across three programs.
  Date/Author: 2026-12-17, Codex, M16.

- Decision: Keep the recorded-feed requirement in `search`, not in `read_probe_session`.
  Rationale: Only search metrics use the feed. A shared guard would also reject otherwise usable Calibration records in `sessions` and `gauge`.
  Date/Author: 2026-12-17, Codex, M14.
- Decision: Change the seed and deployment path together. Retain the generic loader and row dispatch without a three-driver filter.
  Rationale: The seed and each owner's file supply three profiles. Filtering in the loader would hide unsupported rows instead of displaying them with disabled actions.
  Date/Author: 2026-12-17, Codex, M13.
- Decision: Correct only the Fx and Fz display limits and identify Fz in the width comment.
  Rationale: The owner confirmed the documented ranges. The largest magnitude remains 1980.0, so neither the shared label width nor the axis bindings need to change.
  Date/Author: 2026-12-17, owner, M12.
- Decision: Keep the approved tags and existing layout bindings. Rename the bar file and export without changing its contents.
  Rationale: The tags identify the bits without changing control permissions. The existing Qt ProgressBar already draws signed values from the centre. A fit conflict requires reporting, not a layout change.
  Date/Author: 2026-12-17, Codex, M12.
- Decision: Rename only the desktop cancellation API, pending command and reply. Keep the wire name and recorded abort events.
  Rationale: The PLC cancels a start sequence, not running KRL. Changing the protocol or event text would change the controller or record contract.
  Date/Author: 2026-12-17, Codex, M11.
- Decision: Keep one archive result signal with two subscribers and retain the separate Scan completion getter and placement key.
  Rationale: Scan and Combined each match a retained fit to the writer's attempt. Chamfer reports the writer's own IDs even after release. Scan completion describes a run, while saved `scanEvidence` qualifies a placement.
  Date/Author: 2026-12-17, Codex, M10.
- Decision: Keep the Recovering phase and `recoveringMachining()` distinct from permission to release the job.
  Rationale: A recovering attempt can still have a pending PLC command or incomplete acquisition. The toolbar and invocation must both check release conditions, not just the phase.
  Date/Author: 2026-12-17, Codex, M09.
- Decision: Keep installation matching separate from execution matching. Rename the existing payload and state key without adding an alias or another ID.
  Rationale: A prepared table has no execution UUID. Start and Resume check that same table by operation and job ID, but capture and review must distinguish executions.
  Date/Author: 2026-12-17, Codex, M08.
- Decision: Under #201, use `hasCadEdge` for the binding and `native` for the optional native curve parameters. Title both editors `Chamfer`.
  Rationale: Q37 defines Internal/External by tool arrangement relative to the edge. Neither the edge source nor reversing travel determines that arrangement.
  Date/Author: 2026-12-17, Codex, M07 correction.
- Decision: Expose the presence of the existing CAD edge through one read-only getter and `inputChanged`.
  Rationale: The label is display text. A nonzero intersection ID enables Generate without a CAD binding, while a Rough CAD edge has a binding but cannot generate. Neither existing property identifies the editor branch. Refreshing a saved binding changes only the pose, not the branch.
  Date/Author: 2026-12-17, Codex, M07.
- Decision: Rename the shared motion types and the existing pose members in place, keeping the panel inputs and matrix accessors distinct.
  Rationale: The panel needs six coordinates per spindle pose. The viewport needs two model matrices and two optional axis matrices. Neither needs another copy or conversion. The timed point's `tcp` is the saved tool pose for either operation, not a spindle-only drawing frame.
  Date/Author: 2026-12-17, Codex, M06.
- Decision: Keep one setup snapshot for both routes and keep the two result window instances distinct.
  Rationale: Combined accepts a ball centre without an applied calibration; only Scan reads compensation. The existing snapshot supports both. The Combined window binds review rows, whereas Scan copies fitted values and displacement before showing the window.
  Date/Author: 2026-12-17, Codex, M05.
- Decision: Keep Combined insertion on `appendObject`, separate from `publishScanPath`.
  Rationale: Combined has no target or saved grid. Scan checks a target and predecessor, and an editor-generated Planar path must roll back its drawing if saving fails. Sharing that operation would require special cases.
  Date/Author: 2026-12-17, Codex, M04.
- Decision: Keep the accepted reader and draft builder separate; use the same contact calculation for generation and Sampling.
  Rationale: `makePlanarDefinition` needs the current editor selection to convert margin text. `SceneModel::planarDefinition` reads accepted JSON without an editor. Both inputs already work with `planarContacts`; no new state or forwarding API is needed.
  Date/Author: 2026-12-17, Codex, M03.
- Decision: Keep the scene binding check, viewport model comparison and source file check separate in M02.
  Rationale: `cadloadworker.cpp:149–162` uses BREP file bytes for EG22, but STEP model identity also depends on the import convention, OCCT version and serialized topology. Neither digest identifies the placement.
  Date/Author: 2026-12-17, Codex, M02.
- Decision: Rename the shared drawing and mount IDs in place, not the edge field or the measured-file key.
  Rationale: `DrawingEdge::workpieceId` names a workpiece binding, while the literal `workpieceId` at `sceneendgaugeplacement.cpp:317` is part of the standalone measurement format.
  Date/Author: 2026-12-17, Codex, M01.
- Decision: Assign each active register position to one milestone. Change a producer, all its uses and its current documentation in the same milestone; later edits use the then-current names.
  Rationale: A half-renamed Qt type, runtime string or source list can fail even when a text search looks clean. Shared files are not permission to implement later rows.
  Date/Author: 2026-12-17, Codex.
- Decision: Reuse the existing CAD-edge binding for a read-only property and narrow the existing Combined insertion function in place. Introduce no second owner, method wrapper, compatibility alias or duplicate flag.
  Rationale: A label is not a type predicate and the existing input-availability getter also admits intersections. The sole Combined caller already owns the exact path value; general shape dispatch adds no required behavior.
  Date/Author: 2026-12-17, Codex.
- Decision: Resume from the selected milestone and limit Git review to its changes. Use only the existing owner Debug build for desktop work; add practical evidence only for the specific cases in the milestone.
  Rationale: Separate sessions may share files with earlier work. Repeating unrelated builds or live workflows does not prove a rename.
  Date/Author: 2026-12-17, owner review.
- Decision: Keep FRW MOT and require the recorded feed for offline search.
  Rationale: Probe labels distinguish two bits without a Dashboard redesign. Search analysis must not invent a feed.
  Date/Author: 2026-12-17, owner review.
- Decision: Replace all job headers with one operation identifier (#214). Change the desktop and controller together in M16; document the resulting formats in M15 after M14 and M16 implementation.
  Rationale: Before first release RoboCrap supports current interfaces and formats only. The existing SessionKind values identify the intended reader. No version dispatch, exit reconstruction or runtime migration is needed.
  Date/Author: 2026-12-17, owner review.
- Decision: Separate offline PLC acceptance from authorized integration of the complete saved native project. Both are required for M17.
  Rationale: The bridge checks structure, not compilation. ISPSoft can change companion files during compile and save. An accepted external copy alone leaves the repository unchanged.
  Date/Author: 2026-12-17, owner review.

## Outcomes & Retrospective

M01–M12 are accepted (183 of 208 positions, including the Q37 and FTS corrections). M13 adds five positions. Independent source review, home configuration comparison and UI checks passed; deployment verification and work installation acceptance remain pending. M14 adds eight positions. Independent source review passed; execution on actual archives remains unverified. M16 adds four positions. Independent source review, owner Debug build and launch passed. WorkVisual checks, non-motion reader validation and coordinated deployment are deferred; fresh publication remains unverified. M15 adds one accepted position after independent documentation review.

M17 adds seven accepted positions after offline compilation, manual integration by the owner, independent snapshot review and verification of the restored INI. The working tree covers all 208 active positions. Only M13, M14 and M16 still have pending checks. M17 acceptance does not establish PLC deployment.

## Context and Orientation

Use the repository root as the PowerShell working directory. Paths below are repository-relative. Paired `.{h,cpp}` means both the header and implementation with that stem. When a paragraph names a directory, its local filenames are relative to that directory. A rename means replace the named entity, including its definition, forward declarations, constructors, includes, qualified uses, string lookups and build inputs where applicable, not arbitrary equal words. For a component rename change the `.qml` filename and exported type together. No generated files are inputs.

`src/application/main.cpp` constructs the desktop objects. `src/application/backendqmltypes.h` exposes C++ objects to QML, the language of the desktop views. A singleton is the one existing object shared by those views. `Q_PROPERTY` exposes a property, `READ` selects its getter and `NOTIFY` names the signal that refreshes bindings. `Q_INVOKABLE` makes a method callable through Qt. A queued call transfers an argument to the receiving thread; Qt needs the correct registered type name, also called a metatype. `src/application/qml/Main.qml` uses `App` and other views also use `Backend` for the same application module. `src/application/CMakeLists.txt` owns its C++ files and embedded QML list. Hot reload loads source QML through `hot_reload_config.json` and `src/application/qml/config.json`. Shared controls use both `qml/Modules/Components/CMakeLists.txt` and `qml/Modules/Components/qmldir`.

In `src/application/scene/` the scene model owns objects. SPH25 is the sphere fixture; EG22 is the end gauge. EG22 and the machining workpiece own CAD (solid model) placements; the workpiece uses an external STEP model and EG22 a deployed BREP solid. A digest is a SHA-256 fingerprint. The source bytes, imported model, placement revision, temporary scene number and persistent owner ID are not interchangeable. Rough means a placement without accepted Scan evidence; Precise requires that evidence. Combined Calibration uses both Precise fixtures. Sphere Scan uses SPH25; a Planar Scan measures three datum faces of one CAD owner. G1 and G2 are probe orientations. A Scan Path has a nonzero target scene number; Combined has no Scan target.

Generate computes immutable motion. Dry Run plays it locally. Sampling prepares a controller job, confirms its installed table and commits the sampled archive; it does not permit motion. The programmable logic controller (PLC) coordinates program start. KUKA RobotSensorInterface (RSI) exchanges corrections. Programs 1, 2 and 3 mean Combined Calibration, Scan and Chamfer respectively. Numbered SEARCH steps belong to the probe programs; Chamfer has one stream at index zero. A job ID identifies prepared data. An execution UUID is a separate unique identifier assigned to an attempt, retained through probe Resume. Capture means acquiring records, not completing the physical program or saving a folder. KRL is the robot program language. ISPSoft edits the native PLC project; neither is part of the desktop build.

## Plan of Work

### Allocation and execution order

This is the sole assignment ledger. Inclusive ranges cover 168 active positions in 1–170, 16 in 171–189 and 24 in 190–214: 208 active plus six exclusions equals 214. Later references describe dependencies, not additional assignments.

| Milestone | Register IDs owned | Count | Ordering for shared edits |
| --- | --- | ---: | --- |
| M01 | #38–46, #163–164 | 11 | Start with the shared value types |
| M02 | #32–37, #47–48, #157–162, #165–168 | 18 | After M01, follow both CAD owners |
| M03 | #1–20, #190–191, #193 | 23 | After M02, use the renamed viewport accessors |
| M04 | #21–31, #57–58, #93–95, #189, #192, #212 | 19 | After M01–M03, separate Scan and Combined |
| M05 | #49–55, #59–60, #76–81, #99, #195, #208 | 18 | After M04, change the shared measurement facade |
| M06 | #138–147, #150–155, #188 | 17 | Before M07–M08 timing consumers |
| M07 | #92, #98, #101, #127–137, #148–149, #170, #201 | 18 | After M02 and M06 |
| M08 | #82–84, #105–114, #196 | 14 | After M05–M07, before lifecycle renames |
| M09 | #61–75, #102–104 | 18 | After M08, move the controller and run owners once |
| M10 | #56, #85–91, #96–97, #120–126 | 17 | After M09, follow both archive listeners |
| M11 | #115–117, #197–198, #210–211 | 7 | After M09–M10, keep the PLC wire protocol fixed |
| M12 | #118, #156, #169 | 3 | After M11 in the same Dashboard; Y2.0 unchanged |
| M13 | #202–206 | 5 | After M05 and M12; plan cutover before deployment |
| M14 | #179, #183–187, #207, #213 | 8 | Use the current controller filename after M09; before M15 |
| M16 | #176–178, #214 | 4 | After M08–M09 writer renames; change both serializers and all three readers together before M15 |
| M15 | #209 | 1 | After M05, M07–M11, M14 and M16; document resulting formats |
| M17 | #171–175, #199–200 | 7 | Separate native workspace, offline acceptance and authorized repository integration |

Excluded: #100 keeps the `StopMachining` enum and disabled command. Do not design a physical stop. #119 leaves `FRW MOT` at Y2.0 unchanged. #180, #181 and #182 require no edits: deletion of the completed converter supersedes them. #194 keeps `rough.svg`, `intersec.svg` and `amount` unchanged. Do not redesign icons, clean unused Colors/Fonts/Metrics properties, implement the UI Package 1 correction queue or change UI-16.

UI-02 remains future work: use an eligible selected object, otherwise leave Target empty for Pick, never pick the first eligible object silently, and use the same assigned object's name and ID for ordinary Scan. Combined stays fixed. **Do not implement this here.** In particular retain the current `Main.qml` Planar request's mode-based `objects.find` lookup and the current Sphere preset behavior.

For the full sequence use M01–M14, M16, M15, M17. The IDs remain stable. M15 must reflect the implemented M14 and M16 reader decisions; do not describe an unimplemented format change as current. M17 is independent of the desktop and KRL edits. Other ordering notes identify shared names and files: use the actual spelling in the incoming tree if an earlier rename has not landed. Never implement another row to make a focused milestone look complete.

A new Codex session starts with the selected ledger row, its Progress and handoff, the milestone text and relevant dependencies, then the applicable instructions in Concrete Steps. Perform only the authorized unit. Record what changed, what was verified and what remains, so an acceptance-only session can resume without repeating implementation. No Git commit or blanket reread is a prerequisite.

### M01 — Name shared CAD owners and three-plane fitting

In `src/trajectories/include/trajectories/probetouchplan.h` rename `ProbeGaugeMount` to `CadMount`, its `workpieceId` to `cadOwnerId`, `external()` to `isWorkpiece()` and only `ProbeTouchPlan::gauge` to `cadMount`. Keep the optional value, `GaugeKey`, nonempty ID test against `fixture:end-gauge`, positive placement revision, model digest and exact pose equality. Use the same ID name on `DrawingModel` in `src/viewport/include/viewport/occcontroller.h`, not on `DrawingEdge`. Follow aggregate construction and comparisons through `src/viewport/occcontroller.cpp`, `src/viewport/adapters/occsceneadapter.cpp`, placement, Scan, machining, probe planning, fitting, sampling and archive inputs. Keep the serialized `gauge`, `workpiece`, `workpiece_id` and related keys.

In `src/application/scene/scenegeometry.h`, `sceneobject.{h,cpp}` and `scenemodel.{h,cpp}` rename `SceneWorkpiece` to `SceneCadOwner` and `SceneObject::workpiece()` to `cadOwner()`. Use the qualified initializer recorded above in `properties` and `drawing` only; retain the EG22-only `gauge` in `fixturePoints`, the `Workpiece` kind and the `endGauge` and `workpiece` sections. Update `sceneendgaugeplacement`, `scenecalibration`, `scenescan`, `scenemachining` and `scenemachiningpreparation` consumers, including the shape variant and its type tests.

Rename `src/geometry/include/geometry/endgaugefit.h` and `src/geometry/endgaugefit.cpp` to `threeplanefit.h` and `threeplanefit.cpp` in place. Update `src/geometry/CMakeLists.txt`, all includes including `src/viewport/include/viewport/stepimport.h`, `src/viewport/occt/cadloadresult.h` and `src/trajectories/probe/probersistream.cpp`. Rename `EndGaugeObservations` to `PlanarObservations` and its static `FaceNames` to `EndGaugeFaceNames`. Retain `ThreePlaneObservations::fit`, `fitGauge` and the actual `wide/end/top` versus `XPlane/YPlane/ZPlane` labels.

Proof: run `rg -n 'ProbeGaugeMount|SceneWorkpiece|endgaugefit|EndGaugeObservations|cadOwnerId|workpieceId|this->cadOwner' src`. Review the receiver of each retained ID, the unchanged mount equality and the two fitting calls. A missing STEP still leaves a workpiece; EG22 alone applies its extent checks. Source review and owner Debug build suffice.

### M02 — Distinguish Locate, loaded model and file checks

In `src/application/scene/` rename `sceneendgaugeplacement.{h,cpp}` and `SceneEndGaugePlacement` to `scenecadplacement.{h,cpp}` and `SceneCadPlacement`. Change only this controller's `objectId()` to `endGaugeId()`, `editingExternal()` to `editingWorkpiece()` and optional rough draft `m_external` to `m_workpieceDraft`. Preserve the EG22 reload and independent workpiece draft. Update `scenecalibration.{h,cpp}`, `scenemachining.{h,cpp}`, all other callers and Application CMake. Rename `previewGaugeFile`, `applyGaugePlacement` and `cancelGaugePlacement` to `previewThreePlaneFile`, `applyThreePlanePlacement` and `cancelThreePlanePlacement`. In `src/application/qml/Views/Workspace/` rename `LocateSpherePanel` to `LocatePanel`; update `Main.qml` and CMake. Keep sphere preview, Apply and Cancel separate.

Rename only `NativeXyzDatums::revision` and `DrawingEdge::revision` to `modelSha256`. Trace `src/viewport/occt/cadloadworker.cpp` (hex from the existing model digest), `straightedge.cpp`, `occviewport.cpp`, placement restore, edge checks and the archive producer. In `src/viewport/include/viewport/occcontroller.h` and `src/viewport/occcontroller.cpp` use `cadModelSha256()` for `workpieceModelRevision()`, `cadOwnerModel()` for both `workpieceModel()` accessors, `cadOwnerFaceSelection()` for `DrawingDocument::workpieceFaces()`, `sourceFileDigestError()` for `DrawingFaceSelection::revisionError()` and `cadSourceError()` for both `OccController::workpieceRevisionError()` overloads. Use `SceneModel::cadBindingError()` for the scene version. Change `workpieceModelsChanged` to `cadModelsChanged` through `main.cpp`; keep error emissions and separate `modelLoadFinished(path)`. Update `Main.qml` and all viewport users. Do not replace file-byte checks with model checks.

In `src/viewport/occt/occpartprops.h`, `occscene.cpp` and `src/viewport/adapters/occsceneadapter.cpp` rename `OccSelectionMode::Workpiece` to `CadOwner` in the same enum slot. Rename `pickedPlane()` to `pickedFaceIndex()` in `src/viewport/occt/occviewport.{h,cpp}` and `occviewwindow.cpp`. It returns the face index or error; a later check still establishes planarity.

Proof: run `rg -n 'SceneEndGaugePlacement|LocateSpherePanel|workpieceRevisionError|cadBindingError|cadSourceError|pickedFaceIndex|fileSha256|modelSha256' src`. Trace all three Locate bindings, Apply/Cancel routing, retained object IDs, face pick before datum validation and separate rejection of stale file bytes and changed placement. Accept by source review and owner Debug build.

### M03 — Carry Planar terminology from the editor to contact generation

In `src/geometry/include/geometry/` rename `refinecontacts.h` to `planarcontacts.h` with `PlanarContact`, `PlanarFaceContacts` and `PlanarContactsResult` replacing `RefineContact`, `RefinePlaneContacts` and `RefineContacts`. Keep the result as three face groups or an error. Point `src/trajectories/include/trajectories/probetouchmotion.h`, `src/viewport/include/viewport/occcontroller.h` (currently a relative include) and `src/application/scene/scenemodel.h` directly at `geometry/planarcontacts.h`. Remove `src/viewport/include/viewport/refinecontacts.h` and its entry in `src/viewport/CMakeLists.txt` together with updating `src/geometry/CMakeLists.txt`. Viewport already links Geometry publicly.

In the viewport controller header and implementation rename `setRefineTarget`, `showRefineFace`, `restoreRefineGrids`, `updateRefineGrid`, `refineContacts` and the candidate builder `planarDefinition` respectively to `setPlanarScanTarget`, `showPlanarFace`, `restorePlanarGrids`, `updatePlanarGrid`, `planarContacts` and `makePlanarDefinition`. Rename the two grid JSON parameters `job` to `definition`. Keep `SceneModel::planarDefinition` as the accepted reader. Follow both generation and rechecks in `src/application/scene/scenescan.cpp`. In the probe headers and `src/trajectories/probe/{probetouchplan,probetouchmotion,probersistream}.cpp` use `PlanarScan` for `RefineScan`, `ProbeFace::PlanarDatum` for `ProbeFace::Refine` and `betweenPlanarFaces` for `betweenRefineFaces`. Do not change enum values, traversal, transfer conditions or exported role text.

In `src/application/qml/Views/Workspace/` rename `RefineFramePanel` to `PlanarScanPanel` and `RefineFrameIconRow` to `PlanarGridIconRow`. Update Application CMake, `ModeToolBar.qml` signal `planarScanRequested`, `Main.qml` handler `onPlanarScanRequested`, loader `planarScanEditor`, all casts, focus and deactivation paths. Only this panel's required `workpiece` becomes `target`; use `root.target` without changing `Connections.target` or Locate's boolean. Use `restoreFaces(definition)`. Only in `openPlanar` change the missing-owner message to `Locate the object first.` and the missing-model message to `Object CAD is unavailable.` Remove only `resources/qrc/icons/refine_frame.svg` and its `resources/qrc/icons.qrc` entry.

Proof: run `rg -n 'refinecontacts|refine_frame|RefineFrame|refineEditor|planarDefinition|makePlanarDefinition|PlanarDatum' src qml resources/qrc -g '!*.svg'`. Check direct includes, embedded type names, saved grid restoration, point exclusions and both unchanged target guards by source. After the owner Debug build, open Planar and check the editor loads. For an absent owner or unavailable CAD verify the corresponding revised message where that state is available; otherwise trace the exact branch. No scan execution.

### M04 — Separate Scan paths, shared probe editing and Combined publication

In `src/application/scene/{scenegeometry.h,sceneobject.h,scenemodel.h,scenemodel.cpp,scenescan.h,scenescan.cpp}` and their calibration and preparation callers, replace `RefineScanSource`, `isRefineScan`, `refinePathIds`, `publishRefineScan` and `refineScanError` with `ScanPathSource`, `isScanPath`, `scanPathIds`, `publishScanPath` and `planarMountError`. Keep nonzero target for either Scan, `spherePlacement` for Sphere, zero target for Combined, and the Planar-only mounting checks. Preserve predecessor, drawing installation, state commit, rollback and old-path retirement order. Change `calibrationObject` to `belongsToCalibrationWorkspace` through `src/application/workspacecontroller.cpp` and `src/application/qml/Views/Workspace/ScenePanel.qml`; rename the `preciseScanning` flag to `showScanPaths` there and in `Main.qml`. Classification still follows the target, not precision.

Replace `SceneModel::addCalibrationObject(SceneObject::Shape shape, const QString& name)` with `SceneObject* SceneModel::addCombinedCalibrationPath(SceneTouchPath path, const QString& name)`. Change the sole `finishCombined` call in `src/application/scene/scenecalibration.cpp`. Preserve its prior result, fixture and mount checks and its empty-source path construction. Reject null motion, create `{name, SceneObject::CalibrationPath, SceneObject::Unclassified, {}}`, return null on creation failure, call `setShape(std::move(path))` and return `appendObject(object)`. Remove the unused Sphere, EndGauge, Workpiece and ScanPath dispatch, not their independent creation routes. Only after insertion succeeds remove the preceding Combined path, update its ID and try selection. Keep the existing insertion error.

Rename `SceneScan::generated` to `generatedPathSelected`, relayed `scanGenerated` to `generatedScanPathSelected`, and `combinedGenerated` to `generatedCombinedPathSelected`. Update connections and `Main.qml` handlers `onGeneratedScanPathSelected` and `onGeneratedCombinedPathSelected`. Keep the editor-origin and selection-success checks and their distinct close actions.

In `src/application/qml/Views/Workspace/` rename `ScanPathPanel` to `ProbePathPanel` including all `Field` and `Fields` uses by the Planar editor. Update Application CMake and `Main.qml`. Use `probePathEditor`, `sphereScanTarget`, `targetName`, `openProbePathEditor` and `closeProbePathEditor` in place of `scanEditor`, `scanJob`, `jobName`, `openScan` and `closeScan`. Keep the facade getter separate from `root.sphereScanTarget`. Null on open still selects Combined. Generate still passes the Sphere object's `objectId`. Replace the former third name fallback exactly:

    targetName: combinedPreset ? "SPH25 + EG22" : spherePreset ? "SPH25" : ""

In `docs/code_context/AGENT_CONTRACTS.md` describe the Combined Calibration editor (title: Calibration Path), not a new caption. Keep the Generate Path button.

Proof: run `rg -n 'addCalibrationObject|addCombinedCalibrationPath|publishScanPath|ProbePathPanel|generated.*Selected|onGenerated|sphereScanTarget' src`. Review null-motion rejection, replacement only after insertion, selection guards and no generated-selection signal on automatic restoration. After the owner Debug build, open Sphere (SPH25, G1 + G2) and Combined (fixed pair, no group), cancel and reopen. Check the preset text and no stale name during teardown. With an eligible existing setup, Generate a replacement Combined path locally; it stays out of Scan Paths. Do not acquire measurements for this check.

### M05 — Name the measurement facade, review and sampled probe setup

In `src/application/scene/` rename `scenecalibration.{h,cpp}` and `SceneCalibration` to `scenemeasuring.{h,cpp}` and `SceneMeasuring`. Update `scenescan`, preparation, Application CMake, `src/application/main.cpp` and `src/application/backendqmltypes.h`: `SceneMeasuringQml` replaces `SceneCalibrationQml`, `QML_NAMED_ELEMENT(Measuring)` replaces the Calibration singleton and the existing instance still supplies `create`. Change only singleton references in `Main.qml`, `ModeToolBar.qml`, `LocatePanel.qml` and `PlanarScanPanel.qml`. Keep `WorkspaceController.Measuring`, `WorkspaceController.Calibration`, `SceneEndEffectors.Measuring`, session kinds and real calibration terms. Rename only this facade's `generate(double)`, `canGenerate()` and `path()` to `generateCombinedCalibration(double)`, `canGenerateCombinedCalibration()` and `combinedPath()` with existing return types, invocability and `availabilityChanged`. Preserve `generateScan` and machining generation. In `finishCombined` change the `Probe calibration preparation` log prefix to `Combined Calibration motion calculation` without changing measurements or Sampling logs.

Rename `src/application/scene/probesettingsio.h` to `jsondocumentio.h`, namespace `ProbeSettingsIo` to `JsonDocumentIo` and `writeSettingsDocument` to `writeObjectFile`. Update Application CMake, `main.cpp`, `src/application/devices/deviceprofilemodel.cpp`, `SceneModel::commitSections`, all includes, using declarations and qualified readers. Preserve atomic saves, error returns and the installation state schema.

Use `calibrationReviewError`, `setCalibrationReviewError`, `m_calibrationReviewError`, `calibrationReviewErrorChanged` and `onCalibrationReviewErrorChanged` for the `settingsError` chain. Repeated nonempty failures still notify. Rename `reassignPrimaryCentres` to `reassignCombinedCalibration` and `SceneScan::hasGaugeCalibration` to `hasAppliedCombinedCalibration` without changing the object-presence predicate. In `src/application/qml/Main.qml` use `Calibration result` only for the previous `Probe settings` error heading, `measurementFailureDialog` for `calibrationFailedDialog` and `MeasurementResultWindow` for both `CalibrationResultWindow` instances. Rename that Workspace file and its CMake entry. Keep the three result layouts, review restoration, Retry/Cancel and failed-write behavior.

Rename `scanProbeInputs()` to `probeSetupSnapshot()` in the facade, `sampledToolError`, `SceneScan::samplingSource` and preparation. Replace `primary` with `calibration_and_ball_centre` inside the generated `measuring_setup` and omit `settings_error`. Copy `measuring.appliedCalibration` without `statistics`, insert the same `ballCentreF` even when no calibration has been applied, and retain `probe`, `ball_radius_mm` and `stylus_length_mm` alongside it. In `ProbeSamplingSource::compensationInputs` in `src/application/scene/scenescan.cpp` read that new nested object, align local names and the snapshot-specific ball-centre diagnostic. Keep `source`, `gauge`, TCP equality, group checks and compensation arithmetic. Change the current description in `docs/code_context/RECORDS_FORMAT.md` now; do not make a dual reader, edit old records or remove genuine primary-fit terminology.

Correct only the obsolete positive cases under Standalone SPH25 in `docs/WORKFLOW_VALIDATION.md`. Compare `restorePlacement`, `pointList`, `measuredFixtureStatus` and `docs/code_context/APPLICATION_STATE_FORMAT.md`. A `scan` or `calibration` centre requires a nonblank Scan session folder and nonempty finite measured BASE triples. Missing evidence or null observations cause rejection, not Rough fallback. A `roughFit` centre has no Scan evidence. Combined requires both Precise fixtures, not a prior applied calibration; its Reassign changes the centre and removes fit fields but preserves Scan points, folder and Precise status. Retain all other checks.

Proof: run `rg -n 'SceneCalibration|ProbeSettingsIo|settingsError|probeSetupSnapshot|calibration_and_ball_centre|settings_error|measuring_setup' src docs/code_context/RECORDS_FORMAT.md`. Inspect residual dialog IDs by meaning. Compare Combined without applied data (nested ball centre only) and with data; for Scan trace G1/G2 nominal sphere radius plus the corresponding effective radius, versus one selected EG22 radius for Planar. Review the repeated-error signal, commit and retry branches against the corrected SPH25 cases. Accept by source review and owner Debug build. No live review, artificial failure, edited installation state or new archive is needed.

### M06 — Name shared motion calculations and distinguish tool frames

In `src/trajectories/include/trajectories/timedmotion.h` rename `ChamferRobotSetup`, `ChamferTimingParameters` and `ChamferJointPoint` to `MotionRobotSetup`, `MotionTimingParameters` and `TimedJointPoint`. Carry these through `chamfermotion.h`, `chamfercentralmotion.h`, `probetouchmotion.h`, motion storage, central validation, both generators, samplers and Application scene consumers. Preserve field order, initialization, joint winding, seconds, units and machining-specific fields. In `src/trajectories/motion/tcpsolver.h` use `TcpSolver`, `TcpIkResult` and `jointSpeedError` for the Chamfer-prefixed names. Rename `chamferJointPositionError` to `jointPositionError` in `jointsegments.{h,cpp}` and callers. Keep the solver's borrowed robot lifetime, inverse kinematics (joint solution for a desired pose), forward reconstruction, configuration, limit checks and separate flange and tool tolerances.

In `src/trajectories/motion/{jointsegments,motionbuilder}.{h,cpp}` and all probe and Chamfer uses rename `LinearProfile`, `LinearPath`, `LinearSchedule` and `linearSchedule` to `TransferProfile`, `TransferPath`, `TransferSchedule` and `transferSchedule`. The types cover straight (LIN) and circular (CIRC) transfers. Keep `linearProfile`, `circularProfile`, `MotionInterpolation::JointLinear`, the schedule and spline algorithms.

In `src/viewport/include/viewport/occcontroller.h` change `DrawingPose` members `tool`, `measuringTool`, `tcp`, `collet` respectively to `spindleModelInBase`, `probeModelInBase`, `spindleTcpInBase`, `erInBase`. Trace `src/application/robot/robotcontroller.cpp`, `src/viewport/adapters/occrobotadapter.cpp` and all pose updates. BASE is the fixed robot coordinate system; TCP is the tool centre point; ER denotes the collet frame. In `src/application/scene/sceneendeffectors.{h,cpp}` and `Main.qml` rename the six-coordinate list properties, getters and backing members `spindleColletPose` and `spindleTcpInCollet` to `erInFlange` and `tcpInEr` (members `m_erInFlange`, `m_tcpInEr`). Keep `spindleColletChanged`, `spindleTcpChanged`, the existing state keys, optional frames and composed flange-relative `spindleTcp`. Use the existing caption `Spindle EE` (end effector) in `docs/code_context/AGENT_CONTRACTS.md`, not `Machining EE`.

Proof: run `rg -n 'ChamferRobotSetup|ChamferJointPoint|ChamferTimingParameters|ChamferTcp|LinearSchedule|transferSchedule|spindleModelInBase|tcpInEr' src`. Compare solver inputs, limits, time calculations, pose composition order, optional drawing frames and notification conditions in the changed lines. A type rename must leave each expression and return channel equivalent. Source review and owner Debug build suffice; no playback comparison.

### M07 — Select Chamfer fields by CAD binding and name the path inputs

Rename `src/geometry/include/geometry/straightedge.h` to `nativechamferedge.h` and `src/viewport/occt/straightedge.cpp` to `cadedge.cpp`. Update both module CMake lists, `chamferpath.h`, `occcontroller.h` and `cadloadresult.h` includes. Retain `Kind::Straight` and straight-only calculations. In `src/application/scene/scenemachining.{h,cpp}` rename `edgeName` to `cadEdgeLabel` including its property and getter. The label is display text only. Add the following interface on `SceneMachining` because neither the label nor `hasGenerationInput` identifies the presence of the binding for every input:

Place the property beside `cadEdgeLabel` and the getter in the existing public section. Keep `inputChanged` on both properties. Bind the displayed edge text to `root.coordinator.cadEdgeLabel`.

    Q_PROPERTY(bool hasCadEdge READ hasCadEdge NOTIFY inputChanged FINAL)
    bool hasCadEdge() const { return bool(m_edge); }

Inspect `setInput` (including saved paths), `admitEdge` and each assignment. Refreshing a non-null binding keeps the CAD-edge fields. Use `readonly property bool hasCadEdge: root.coordinator.hasCadEdge` in `src/application/qml/Views/Workspace/MachiningPanel.qml` instead of testing label length. Title both variants `Chamfer`. Keep all existing branches. In `src/application/scene/scenegeometry.h` change `SceneMachiningData::sourceEdgeId` and its `SceneMachiningPath` property/getter and `acceptCalculation` read to `intersectionEdgeId`. A CAD-bound path still uses zero there. Rename `SceneObject::geometry` property/getter to `machiningPathData` in `sceneobject.h` and the `Main.qml` cast, not drawing geometry. In `PropertiesPanel.qml` rename `geometryRows` to `propertyRows` including label sizing and display.

Under #201 use `updateEdgePreview` and `edgeSourceError` in `SceneMachining`. In `chamferpath.{h,cpp}` use `NativePathParameters`, `ChamferPathParameters::native`, `initializeNative` and `nativeSample`. Use `native` for the six related locals in `scenemachiningpreparation.cpp`, `chamferarclength.cpp` and `chamferpath.cpp`. Update the saved path rows in `sceneobject.cpp` and keep `MaxPreviewStepMm` at 4.0 in `chamfercentralvalidation.cpp`. Use cylinder, plane, ellipse and CAD-edge terminology in comments, diagnostics (including `cadedge.cpp`) and active contracts. Keep `Axial staging distance, mm` for the intersection path. Do not infer the tool arrangement or change trajectory calculations, layout, serialized data or admission.

Change `SceneMachiningSettings` fields and Qt metadata `leadInSpan`, `leadOutSpan`, `acceleration`, `auxiliaryScale` to `leadInSpanDeg`, `leadOutSpanDeg`, `cartesianAccelerationLimit`, `ptpPreviewScale`. Update both conversions in `scenemachining.cpp`, existing dynamic QML keys including percentage detection, and the timing `auxiliaryScale` field through `timedmotion.h`, `jointsegments.{h,cpp}` and archive construction. Keep `timing.cartesianAcceleration`, other accelerations, `leadInMm`, `leadOutMm` and archive `auxiliary_scale`. Use `HOME PTP preview, %` (PTP means point-to-point). In `src/trajectories/include/trajectories/chamferpath.h` and all uses rename `tcpRadiusMm()` to `tcpDistanceFromErYAxisMm()`. Keep the hypotenuse of TCP X and Z in ER, in millimetres, separate from nominal cutter radius and the unchanged `tcp_radius_mm` key.

Rename `SceneMachining::generated` to `machiningPathAccepted`, retaining emission after publication regardless of selection. Replace `Chamfer preparation` with `Chamfer motion calculation` in both calculation log prefixes only. Rename `SceneMachining::stop` to `stopDryRun` including `src/application/workspacecontroller.cpp` and internal calls; keep the playback-owner guard and toolbar `App.Playback.stop()`. In `src/application/backendqmltypes.h` export `SurfaceImporter` instead of `PlaneImporter`. Rename `SceneSurfaceImporter::load` in `src/application/scene/scenesurfaceimporter.{h,cpp}` and `Main.qml` to `loadPlane(const QUrl&, SceneModel*)`; preserve `loadCylinder`.

Proof: run `rg -n 'edgeName|cadEdgeLabel|hasCadEdge|NativePathParameters|MaxPreviewStepMm|intersectionEdgeId|ptpPreviewScale|auxiliary_scale|stopDryRun|SurfaceImporter' src`. Review saved-path binding, both import calls, admission, percentage conversion (50 percent remains 0.5) and the local playback guard. After the owner Debug build, compare an intersection input with an eligible measured Precise CAD edge or saved CAD-edge path. Both titles read `Chamfer`. The former shows degrees and an editable angle; the latter shows millimetres and read-only 45 degrees independently of label text. Check the HOME preview caption and Cancel. No Sampling or motion.

### M08 — Carry one sampled job identity across threads

In `src/devices/include/devices/rsi/rsidevice.h` rename `ProbeAttempt` to `ControllerJobIdentity` and `numbered()` to `usesNumberedSearches()`. Preserve kind, job ID, execution UUID, field order and equality. Calibration and Scan alone are numbered. Update `src/application/main.cpp` to register `qRegisterMetaType<ControllerJobIdentity>("ControllerJobIdentity")`. Update all signatures, queued and blocking connections, aggregate initializers and stored payloads in `src/devices/rsi/rsidevice.cpp`, `src/application/records/sessionfiles.h`, `sessionrecorder.{h,cpp}` and `src/application/scene/{proberun,scenescan,scenemachiningpreparation}.{h,cpp}`. Keep the installation UUID null and `openAttempt` creation of a new UUID distinct.

Rename Sampling `diagnosticId` fields, parameters and corresponding local references to `jobId` on both streams, captures and device signals. Existing `SessionJob::jobId` and identity `jobId` stay single fields. Preserve genuine diagnostic IDs, kind prefixes, `job_id`, `execution_uuid` and wire data. Replace internal map key `rsiDiagnosticId` with `rsiJobId` in the RSI state publisher and `ProbeRun::installed` together. Update the record terminology and device contract now.

In `src/trajectories/include/trajectories/{probersistream,chamferrsistream}.h` and `src/trajectories/{probe/probersistream,chamfer/chamferrsistream}.cpp` follow ID construction. Rename `ProbeCalibrationRsi`, `ProbeCalibrationRsiResult`, `CalibrationJobSampler` and `prepareStream` to `ProbeRsiJob`, `ProbeRsiJobResult`, `ProbeJobSampler` and `checkSearchProfile`. Keep the optional job/error result, both `sampleProbeCalibrationRsi` and `sampleProbeScanRsi`, and temporary profile checks without saving every increment. In the preparation source rename `calibrationData` and `calibrationInputs` to `probeJobBytes` and `probeJobInputs`. Preserve the incoming bytes, including step order, precision and line endings. Only M16 (#214) changes the job header.

In `src/trajectories/include/trajectories/probetouchplan.h` and `src/trajectories/probe/probetouchplan.cpp` use `createSphereTouchPlan(const SphereTouchParameters& parameters, std::optional<double> sphereScanFeed = {})` for `createProbeTouchPlan`, `ProbeTouchPlanParameters` and its optional `scanFeed`. Update scene geometry, generation, motion and `src/trajectories/probe/probecalibrationfit.cpp`. Keep Combined's later gauge append and actual Verification passes. In `sampleProbeScanRsi` use the reviewed error `Sphere Scan requires G1 and G2 Scan passes in order` for the same rejection.

Proof: run `rg -n 'ProbeAttempt|diagnosticId|rsiDiagnosticId|rsiJobId|ControllerJobIdentity|usesNumberedSearches|ProbeRsiJob|checkSearchProfile' src`. Trace each kind from creation through installation, acknowledgement and capture. Wrong kind or ID cannot confirm installation; wrong execution cannot supply an attempt's capture. Compare both serializers for all three operations with the incoming layout by source review, including the probe headers and independent Chamfer entry/exit poses. Do not prescribe an old header when reviewing this rename after M16. Accept by source review of the producers, metatype registration and consumers plus the owner Debug build. Do not install a stream or infer live operation from compilation.

### M09 — Expose job preparation, attempt status and release

In `src/application/scene/` rename `SceneMachiningPreparation` and `scenemachiningpreparation.{h,cpp}` to `SceneJobController` and `scenejobcontroller.{h,cpp}`, and `ProbeRun` and `proberun.{h,cpp}` to `RobotProgramRun` and `robotprogramrun.{h,cpp}`. Update Application CMake, includes, forward declarations, destructor, `scenescan`, `src/application/main.cpp` and `src/application/backendqmltypes.h`. Use `SceneJobControllerQml` and `JobController` for the registration wrapper and singleton. Update `App` and `Backend` references, typed properties, enum qualifications and handlers in `Main.qml`, `ModeToolBar.qml` and `PropertiesPanel.qml`. Keep the Machining workspace. Rename `attachPlc` to `attachControllers` with both runners, the default RSI argument and `setError(clearPrepared())` intact. Rename `probePlcState` to `plcSnapshot` without changing its output keys.

In `SceneScan` rename `holdsRunOrReview` to `attemptActiveOrScanReviewPending`; preserve separate Combined review checks. Replace `calibrationRunning`, `calibrationRunChanged`, `calibrationRunError`, `calibrationDetected` and `calibrationTouchCount` with `attemptActive`, `attemptChanged`, `attemptError`, `detectedTouchCount` and `plannedTouchCount`. Update getters, properties, connections and QML. Active still includes Closing and Recovering. Keep `attemptChanged` driven by the run's `changed` signal for activity, error and detections, `preparedChanged` for planned count, and terminal error before Resume error. Use `canResumeProbeAttempt` and `resumeProbeAttempt` for `canResumeCalibration` and `resumeCalibration` with unchanged `availabilityChanged` and interrupted probe ownership. Rename `calibrationRunFinished` to `calibrationOutcomeReady` including failure relay, successful archived review and `onCalibrationOutcomeReady`.

In the run owner and command selection replace `canRecoverMachining`, `machiningRecoveryBlocker`, `recoverMachining` with `canReleaseMachiningJob`, `machiningReleaseBlocker`, `releaseMachiningJob`. Preserve the recovery phase, first blocker and release-only semantics. Update active references including `docs/code_context/ARCHITECTURE.md`, `docs/WORKFLOW_VALIDATION.md` and the three RSI contracts under `docs/controller/`.

Proof: run `rg -n 'SceneMachiningPreparation|ProbeRun|attachControllers|attemptChanged|plannedTouchCount|calibrationOutcomeReady|ReleaseMachining|StopMachining' src`. Check controller getters and all toolbar/footer bindings. Review the inactive startup state, disconnected admission and outcome signal conditions in source. Trace in source an interrupted probe retaining its job, and a recovering Chamfer with any pending command, stale feedback, missing automatic external mode or HOME, busy controller, spindle command on or incomplete capture drains: release must remain unavailable. Passing all guards only relinquishes ownership, never resumes, stops or starts the robot. Source review and owner Debug build suffice.

### M10 — Separate correction permission, capture closure and archive outcome

In `src/devices/include/devices/rsi/rsidevice.h` and `src/devices/rsi/rsidevice.cpp` rename `ScanAccess`, `m_scanAccess`, `m_scanSearch` and `m_scanStartHigh` to `CorrectionAccess`, `m_correctionAccess`, `m_lastSearchNumber` and `m_searchStartHigh`. Keep Prepared, Running, Paused and Revoked independent of `RunState`, and numbered SEARCH independent of the Chamfer cursor. Change `scanSearchFailed` on both `RsiDevice` and `SessionRecorder` to `rsiExecutionFailed` through `src/application/main.cpp` and the run connection; rename `onSearchFailure` to `onRsiExecutionFailure` with the same job and execution filter and reason. Rename `RsiCapture::completed` to `streamCompletionConfirmed`, including aggregate copying, resetting, and recording. Probe confirmation requires Finished and a Result 1 echo; Chamfer requires Stopping followed by Start 0 before its deadline. Neither is CELL handover.

In `src/application/records/sessionrecorder.{h,cpp}` rename `failProbe` to `failAttempt`, `machiningCaptureRequested` to `armChamferCaptureRequested` and `captureRequested` to `rsiFlushRequested`. Update `main.cpp` queued connections to `armMachiningCapture` and `flushCapture`; keep `plcCaptureRequested`. Change `probeClosing`, `probeClosed` and `probeArchiveWritten` to `captureFinalizing`, `captureClosed` and `executionArchiveWritten`. In `src/application/scene/robotprogramrun.{h,cpp}` keep `finishRecord` and its existing `captureClosed` receiver. Change `scanEvidence()` to `scanCompletionEvidence()` through `scenescan.cpp`, not the persisted measurement field `scanEvidence`.

Update both connect and disconnect paths in `scenejobcontroller.{h,cpp}` and `scenescan.cpp`. Rename `onCalibrationArchiveWritten` to `onExecutionArchiveWritten` for Chamfer and Combined only. Keep `SceneScan::onArchiveWritten` separate. In `src/application/qml/Main.qml` rename `archiveNotice` to `footerNotice` and `archiveDwell` to `noticeDwell` for both Planar and archive messages. Keep the 5000 ms dwell and queue order.

Proof: run `rg -n 'captureFinalizing|captureClosed|executionArchiveWritten|streamCompletionConfirmed|rsiExecutionFailed|footerNotice|noticeDwell' src`. Trace one matching and one mismatched identity through failure and capture. The first failure survives. Finalizing precedes record construction, the session detaches and schedules writing before closure, and only the writer's later result reports a folder or error. Probe Retry retains the same acquisition, Scan review waits for release and a successful archive, and a late Chamfer result reports its original IDs without a retry or ownership of the next job. Verify both notice producers and the timer by source. Accept by source review and owner Debug build without generating captures, forcing errors or awaiting a live event.

### M11 — Name program completion and cancellation of a pending start

In `src/application/qml/Views/Dashboard/DeltaPanel/DeltaPanel.qml` replace only X1.1 `SCAN_DONE` with `PROG_DONE`. In `src/application/scene/robotprogramrun.h` and `robotprogramrun.cpp` use `completionLowSeen` and `completionHighAfterLow` for `m_low` and `m_high`, including initialization, reset and evidence. Add `constexpr int X1Completion = 1;` next to `X1AutExt` and replace only the three completion reads `x1.at(1)` with `x1.at(X1Completion)`. Keep `observed_low` and `observed_high_after_low`. A high level alone is insufficient: observe low during the active application, then high, still high at handover. Preserve the remaining HOME, state, pending-command, fresh-input and Chamfer-specific checks.

In `src/devices/include/devices/plc/plcdevice.h` and `src/devices/plc/plcdevice.cpp` replace `abortRobot` with `Q_INVOKABLE void cancelStartSequence(const QVariantMap& args)`. In the run owner update `Command::Abort` to `Command::CancelStartSequence` in its declaration, assignments and comparisons, including the spindle-reply branch, and invoke the exact string `cancelStartSequence`. Replace `abortReply` with `cancelStartSequenceReply` on both sides. Retain the command stamp removal, unsent queue clearing, in-flight completion, conditional spindle OFF, recorded events, `ROBOT_ABORT` (0xC5, attribute zero), stale-I/O publication before reply, and fresh feedback required afterwards. This command cannot stop running KRL.

In the RUN_PROG reply delete only the two insertions of `calibrationStartReply` and `scanStartReply`. Keep `programStartReply`, `startProgram`, `executionId`, `jobId`, acceptance value and one state publication. `observePlc` must still check both identifiers and the program. Preserve Resume and unrelated keys.

Proof: run `rg -n 'abortRobot|abortReply|Command::Abort|calibrationStartReply|scanStartReply|cancelStartSequence|programStartReply|X1Completion|PROG_DONE|ROBOT_ABORT' src`. Old command/alias uses must be gone and the wire constant unchanged. Compare the three reads and the failed handover case with low never observed. Follow programs 1, 2 and 3, rejected or stale replies and a mismatched UUID by source review. Check disabled Stop Machining by source. After the owner Debug build verify only the visible X1.1 label on the disconnected Dashboard; report any fit conflict without redesign. Do not send a command.

### M12 — Identify Dashboard bits and bipolar force readings

In `src/application/qml/Views/Dashboard/DeltaPanel/DeltaPanel.qml` change only X2.0 `WP-500` to `PROBE_IN` and Y1.7 `PROBE` to `PROBE_OUT`. Leave Y2.0 `FRW MOT` unchanged. Keep the module indices, tag order, plug masks, display-only flags, ProbeMap and control geometry. Inspect the text-dependent sizes in `DeltaModuleAP.qml`, `DeltaModuleInput.qml` and `DeltaModuleOutput.qml`. If a label clips, moves a control or changes the available bounds, report the exact label, location and observed conflict. Do not abbreviate the approved labels or redesign, resize or reposition Dashboard controls.

In `src/devices/fts/ftsdevice.cpp` change `kCount` to `countsPerUnit` throughout, keeping one million counts per unit and the `counts_per_unit` archive key. Rename `qml/Modules/Components/QxProgressBar.qml` and its type to `QxBipolarBar`, update the Components CMake list and `qmldir` version 1.0, and the delegate in `src/application/qml/Views/Dashboard/FtsPanel/FtsBars.qml`. Set Fx to ±660 N and Fz to ±1980 N. Name Fz in the comment above `widestValue` and keep 1980.0. Retain the internal Qt `ProgressBar`, all other ranges, labels, bindings and layout. FTS means force/torque sensor.

Proof: run `rg -n 'PROBE_IN|PROBE_OUT|FRW MOT|QxProgressBar|QxBipolarBar|countsPerUnit|counts_per_unit' src qml`. Check the coefficient, mappings and exports in source. After the owner Debug build inspect label fit at the three bit positions and confirm the six bars load in the disconnected panel. Record any unresolved fit issue rather than accepting a workaround. No streaming, output switch or sensor bias.

### M13 — Preserve each installation while replacing the device seed

Move `resources/qrc/config/db.json` to `resources/deploy/config/devices.json`. Keep the `devices` array and order of retained rows. Match by `driver`, not row number or title: `plc` uses `AS332T-A`, `rsi` uses `RSI 3.3`, `fts` uses `SI-660-60`. Delete just the obsolete `vfd` row for ATV320U40N4C. Do not add a network profile for the real H100-1.5S2-1B inverter; spindle command remains PLC Y2.0. Preserve the endpoint values, protocol, driver, openMode and JSON value types. The seed retains the RSI placeholder `"-"`; the loader omits the RSI peer port so the table shows `Learned`.

In `cmake/DeployOcct.cmake` point both source and destination and the `NOT EXISTS` guard at the new file for post-build and install. In `src/application/devices/deviceprofilemodel.cpp` change the executable-relative `load()` path and the invalid-endpoints diagnostic in `device()`. Do not compile the file into a resource, read the old path, merge, or migrate at runtime. In `src/application/qml/Main.qml` shorten the PLC and FTS panel titles; no new RSI panel. Keep `PLC_AS332T`, `FTS_Delta`, `KRC4_RSI` logging IDs in `main.cpp`. In `docs/ROBOCRAP_FUNCTIONAL_REQUIREMENTS.md` sections 1 and 8, `docs/WORKFLOW_VALIDATION.md`, `docs/code_context/{APP_DESCRIPTION,ARCHITECTURE,AGENT_CONTRACTS}.md` and affected pending acceptance instructions update deployment, remove obsolete ATV320 endpoint/support assumptions and VFD-specific cases, and keep generic unsupported-device handling. Retain accurate full hardware identification and wiring. `controller/rsi_config/RSI_Motion.md` already cites 3.3; do not edit correct citations or KSS 8.3.31.

**Owner procedure, independently at home and at work.** Before the first new build/install targeting an existing executable directory, and always before its first new launch, close RoboCrap. Locate the actual executable used by that installation, including any build configuration subdirectory or runtime override. Inspect that directory, not the repository seed or settings folder. With `$bin` set to that executable's parent:

    Get-ChildItem -LiteralPath $bin -Force -Name
    Get-Content -Raw -LiteralPath (Join-Path $bin 'db.json')

Read the second command only in the old-only case. If both files exist, leave both intact and have the owner identify the authoritative local file; never overwrite or merge. If neither exists at an existing installation, locate its real configuration or recover its own backup first. If only `devices.json` exists, compare with that installation's prior backup and verify the completed changes, not another installation or the sample seed. A genuinely fresh destination with neither file can receive the new seed.

For an old-only installation copy its original file to a unique, unused backup outside deployment, record both paths, and verify identical bytes. Rename the local original to `devices.json` without overwriting. With the app closed edit only the three display names by driver and remove only the obsolete row. Preserve all retained fields and types including `localAddress`, `localPort`, `peerAddress`, `peerPort` (including absence or placeholder for RSI), `protocol`, `driver` and `openMode`. Do not write a learned port. If missing, duplicate or unexpected drivers prevent that exact transformation, preserve the original and resolve the discrepancy locally. Never copy one site's configuration to the other.

Owner proof: use the following read-only comparisons with `$backup` the actual local backup. Before the rename compare its hash with the local original. After editing require parseable JSON, exactly one of each retained driver, correct names and all remaining values identical by driver. Record the edited file hash, redeploy to the same destination and verify that hash is unchanged.

    Get-Content -Raw -LiteralPath $backup | ConvertFrom-Json | Select-Object -ExpandProperty devices | Format-List *
    Get-Content -Raw -LiteralPath (Join-Path $bin 'devices.json') | ConvertFrom-Json | Select-Object -ExpandProperty devices | Format-List *
    Get-FileHash -LiteralPath (Join-Path $bin 'devices.json') -Algorithm SHA256

Run `rg -n 'db\.json|devices\.json|ATV320|AS332T-A|SI-660-60|RSI 3\.3' cmake src resources/deploy docs/code_context`. Use the owner's existing Debug build and the same build's install step below. For a fresh deployment compare the new file with the seed; also check a closed-app local edit survives redeployment and relaunch without rebuild on a disposable installation. The owner verifies three read-only rows, local endpoints, Learned, short Dashboard titles, row selection and copying, modal bounds and stable action sizes in `src/application/qml/Views/Network/{Network,ConnectionsTable}.qml`. Inspect invalid/unsupported and per-row runner routing without connecting. Record home and work separately; one site's proof cannot close the other.

### M14 — Require the recorded search feed and reconcile offline tools

Deletion of `python/records/convert_records.py` is the entire converter change. Never execute, fix or modernize it. Do not touch records. In `tools/convert_application_state.py` change only the description to `Prepare unversioned application_state.json from original version-1 state`. Do not run that converter either. In `python/calibration/calibration_analysis.py` use `Offline analysis of format-1 probe calibration and Scan records` in the description and `read_probe_session(folder, kinds=("calibration",))` instead of `read_calibration` at the definition and all three calls. Keep `sessions` and `gauge` calibration-only; `search` explicitly allows calibration and scan. Preserve format checks and outputs.

In `search(folder, reference_ball)` in that same file remove only the historical `converted_from` conditional and its assumed `feed = 1.0` at baseline lines 189–190. Keep `feed = metadata["inputs"].get("search_feed_mm_s")` and the following missing, nonfinite or nonpositive feed validation for both kinds. Keep the existing `missing or invalid recorded search feed` error, ball-centre selection and all calculations for valid feeds. A recorded 1.0 mm/s remains valid; absence is no longer equivalent to 1.0. Do not modify session files.

In `python/rsi/rsi_packet_timing.py` rename the `rejected` collection to `replies_followed_by_delay`. Align docstring, printed counts, indices, missing-Delay case and replay labels. A positive Delay in the request at the reply's controller timestamp plus one cycle is an observation, not proof the reply was rejected. Describe omitting those corrections as hypothetical. Keep matching, thresholds, filtering and calculations unchanged. In `python/forces/forces_analysis.py` change only the coefficient `scale` to `counts_per_unit` and its uses, still 1,000,000.

Correct `docs/code context/RECORDS_FORMAT.md` to `docs/code_context/RECORDS_FORMAT.md` only in maintained comments and docstrings. Baseline hits include `src/application/records/{sessionfiles,sessionrecorder}.h`, the job controller source, `src/devices/include/devices/recordclock.h`, `src/trajectories/include/trajectories/{chamferrsistream,probersistream}.h`, `python/calibration/calibration_fit.py` and `python/rsi/rsi_packet_timing.py`. No path repair in the deleted file.

Proof: run `rg -n 'docs/code context/RECORDS_FORMAT|converted_from|search_feed_mm_s|read_calibration\(|read_probe_session\(|replies_followed_by_delay|counts_per_unit' src python/calibration/calibration_analysis.py python/calibration/calibration_fit.py python/rsi/rsi_packet_timing.py python/forces/forces_analysis.py` and `git diff --name-status -- python/records/convert_records.py`. Expect the new names, no stale maintained paths, and only deletion for the retired script. Review the feed check before packet processing. An otherwise readable converted Calibration session with a valid centre but no feed must reach the same error as an ordinary session without a feed. Zero, negative and nonfinite feeds still fail; positive recorded values reach `search_metrics` unchanged. Compare remaining calculations by diff. Use the focused offline examples in Concrete Steps where suitable records exist; no desktop build, conversion, plots or archive edits.

### M15 — Document the supported record and job formats after M14 and M16

After M14 and M16 implementation, read `../manuals/KUKA/KRL_IO_NOTES.md` before KRL review. Compare `python/calibration/calibration_analysis.py` and the three local `READ_JOB()` functions named in M16 with the actual record and job writers, including `probeJobBytes()` and `sampleChamfer()`. Edit only the current technical description in `docs/code_context/RECORDS_FORMAT.md` for this row. Compare `src/application/records/sessionrecorder.cpp` (`recordFor`, staging and closure), `sessionfiles.cpp` (file and column writers), `src/application/scene/{scenejobcontroller,robotprogramrun,scenescan}.cpp`, `src/trajectories/probe/{probersistream,probecalibrationfit}.cpp` and `src/trajectories/chamfer/chamferrsistream.cpp`. Follow actual file additions, success/failure conditions and optional data rather than copying an old archive.

Remove historical-only Test LIN, retired files, conversion recipes, old timestamps, aliases, obsolete field variants and standalone capture descriptions throughout, including examples, header notes and tables. Use current kind-prefixed UUID examples. Distinguish the format-1 `session.json` manifest from unversioned `shared_data.txt`. Show one operation on row 1: `1` for Combined Calibration, `2` for Sphere and Planar Scan, `3` for Chamfer on straight, circular-arc and planar spline CAD edges. Document the probe step table and eight Chamfer rows, including a complete independent PsOut. Intersection-derived paths support Generate and Dry Run only. Identify `inputs.shared_data_sha256` as the digest of the exact published bytes including the operation row. State that offline `search` uses `inputs.search_feed_mm_s` in mm/s and requires a finite positive value for either probe kind; no inferred speed for converted records. This is not a new restriction on opening every format-1 record or on other subcommands. Keep `staging_joints_deg` as the six joint angles in degrees at `ChamferBoundary::StagingIn`, not obsolete and not the exit angles. `boundary_poses` has independent PsIn, LeadStart, LeadEnd and PsOut values. Keep `auxiliary_scale`, `tcp_radius_mm`, the new setup object, actual digest keys, sample versus execution identity, current PLC and RSI rows, probe fit evidence, completion files and manifest-last publication.

Proof: run `rg -n -i 'test[- ]lin|both geometries|historical|legacy|converted_from|search_feed_mm_s|4;[12]|v[234]|job version|shared_data|staging_joints_deg|boundary_poses|calibration_and_ball_centre' docs/code_context/RECORDS_FORMAT.md src/application/scene`. Review hits by meaning. Trace a sample with no execution UUID, a successful execution and a failed acquisition with partial data. Check each claimed file and field against a writer or supported reader, including both Scan routes. Check the recorded feed against offline search. Match each header, payload order, field count and units to its writer and KRL reader; do not describe a job version, fallback or reconstructed exit. Acceptance is a documentation review, not a request to change code, generate jobs or rewrite archives.

### M16 — Correct CELL comments and identify each shared job by operation only

Before reviewing or editing KRL read `../manuals/KUKA/KRL_IO_NOTES.md`, the controller constraints in `docs/hardware_context/HARDWARE_SETUP.md` and `docs/controller/{RSI_Probe_Calibration,RSI_Probe_Scan,RSI_Chamfer}_CONTRACT.md`. Keep the CELL comment diff independent of the coordinated desktop and KRL change. Preserve native KRL file headers, encoding and line endings throughout.

**CELL comments.** In `controller/krl/R1/cell.src` change only the ASCII descriptions after the semicolons on the three call lines. Retain program numbers and whitespace before comments. Expected comment text:

    ; program 1: Combined Calibration (SPH25 + EG22)
    ; program 2: Sphere or Planar Scan (SPH25, EG22 or workpiece)
    ; program 3: Chamfer (straight, arc or spline)

Proof: run `git diff --unified=0 -- controller/krl/R1/cell.src` and `git diff --numstat -- controller/krl/R1/cell.src`. Expect three replaced lines only (3 added, 3 removed), CASE 0, 1 and 2 still calling `RSI_Probe_Calibration`, `RSI_Probe_Scan` and `RSI_Chamfer` respectively. All executable text and CASE 3 are unchanged. The similar C++ comment is not a fourth CELL change.

**Desktop writers (#214).** In `src/application/scene/scenejobcontroller.cpp`, change `probeJobBytes()` and the serializer in `sampleChamfer()` together. Use the existing `SessionKind` in `src/devices/include/devices/rsi/rsidevice.h`, not another numbering table. Serialize the decimal value of the `kind` passed by `sampleProbe()` without the `4;` prefix. Replace the literal version in `sampleChamfer()` with the value of `SessionKind::Chamfer`. Write one digit followed by carriage return and line feed (CRLF), no separator or version. Update the format comment.

| Operation | Exact first row including terminator | Local reader under `controller/krl/R1/Program/RSI/` |
| --- | --- | --- |
| Combined Calibration | `1\r\n` | `RSI_Probe_Calibration.src` |
| Sphere or Planar Scan | `2\r\n` | `RSI_Probe_Scan.src` |
| Chamfer | `3\r\n` | `RSI_Chamfer.src` |

For identical inputs preserve every byte after row 1: CRLF, semicolons between fields, six-decimal real values, integer fields, row order and units. XYZ is in mm, ABC in degrees. ToolFrame has six coordinates; each full pose adds the integer status S (0–7) and turn T (0–63). Transfer velocity is in m/s and acceleration in m/s², each converted from the corresponding millimetre unit by division by 1000. Keep one byte array per job for the atomic working file, archived copy and `inputs.shared_data_sha256`. Trace `finishPreparation()`, `confirmInstallation()`, `jobFileError()` and `commitSampledJob()`: retain matching installation, source and digest checks before archive publication and the existing Start/Resume checks. Only probe bytes and their digests change for fixed inputs.

**All three readers.** In each local `READ_JOB()`, remove `Version`, its initialization, conversion, comparisons, branches and version diagnostics. Require a successful read of exactly the operation listed for that program before reading payload data. Check the first-row boundary separately: a lone `%d` conversion can accept a prefix. For example, read the single operation digit and CRLF with checked `krl_fgetc` calls, comparing CHAR values with the expected digit and line terminators. Reject an empty, mismatched, extra-field or incomplete header and proceed only to cleanup. Do not select another reader from the file or infer an old format.

For Calibration and Scan read ToolFrame, velocity, acceleration, then StepCount. Check bounds before indexing: Calibration 1–600, Scan 6–600. Each `kind;touch` selects PTP (1) or LIN (2) with one target, CIRC (3) with auxiliary then target, or SEARCH (4) or HOME (5) with no pose. Require consecutive SEARCH indices from 1, zero for other commands and exactly one final HOME. Keep Scan's `VALID_ROUTE()`, including matching start/retract poses, Planar transfers and both Sphere passes. Check transfer parameters independently of conversion: positive velocity and acceleration within `$VEL_MA.CP` and `$ACC_MA.CP` respectively. At the incoming baseline Scan and Chamfer checked those limits; Calibration checked only read status. Apply the range checks in the reader, without changing any commanded value.

For Chamfer retain eight rows. Read rows 2–5 with `READ_POS(File,Ok)` in order: PsIn, LeadStart, LeadEnd, PsOut. Remove the PsIn copy, LeadEnd angle substitution and separate S/T read. Row 5 alone supplies the complete exit pose. Read ToolFrame with `READ_FRAME`, then velocity and acceleration. Do not change DAT motion data, program dispatch, HOME placement, RSI exchanges or motion instructions. On failure each caller returns before `RSI_CREATE` or use of job data; only Scan and Chamfer return before initial HOME.

**I/O and failure handling.** Inspect `controller/krl/R1/Program/UTILS/{REMOUNT_SHARE,READ_FRAME,READ_POS,JOB_IO_STATUS,JOB_NOTIFY}.src` with the three callers. Reuse these operations; limit helper corrections to what these readers require. Do not remount or call `krl_fclose_all` while another operation uses the share. Use synchronous `CWRITE($FCT_CALL,State,Mode,...)` with `Mode=#SYNC` and lowercase `krl_*` names. Initialize each destination before reading, including repeated command fields. Use `krl_fscanf` for numeric payloads with matching plain `%d` and `%f` fields, at most eight destinations per call. Do not substitute `SREAD`. Check `State.RET1==#DATA_OK` immediately after each operation, never `HITS`, `LENGTH` or initialized defaults as proof of conversion. Check pose fields, S/T, ranges and route constraints separately. Formatted success alone does not establish exact record boundaries.

Keep `Ok` cumulative across the caller, helpers, route checks, tail and close. Stop consuming payload at the first failure; never execute partially updated data. After a valid payload use Scan's `krl_fgetc` loop in all three readers. On success allow only CR or LF and continue. Only a **non-success** from this tail read with `State.MSG_NO==-4` means end of file (EOF). Reject any other read error, unexpected character or premature EOF. Close each successfully opened handle exactly once on every path, including header rejection. Check `krl_fclose` independently: failed close rejects an otherwise valid file; successful cleanup cannot restore success.

Distinguish mount, open, header, payload field/step, route, tail and close errors. Before another operation overwrites status, report the failed operation, `RET1`, available `MSG_NO` and relevant observed/expected values. Log cleanup errors separately. Guard possibly uninitialized fields with `VARSTATE`; do not present stale fields as current. Keep the standalone primary `DEF` layout of `JOB_IO_STATUS` and `JOB_NOTIFY` and persistent `#Notify` messages with `LOG_TO_DB TRUE`; the Boolean result, not a notification, rejects the job. For each independent `SWRITE`, zero the entire destination using `StrDeclLen`, reset the offset, bound the message and check a separate `FormatState.RET1==#CMD_OK` after each write. Preserve the offset only for intentional appends. Format a CHAR code with `%d`, not an implicit CHAR-to-INT argument. Keep diagnostics out of motion and RSI timing paths.

**Current documentation.** Update all three RSI contracts, `docs/code_context/{AGENT_CONTRACTS,APP_DESCRIPTION}.md`, `docs/ROBOCRAP_FUNCTIONAL_REQUIREMENTS.md`, `docs/WORKFLOW_VALIDATION.md` and directly affected unfinished instructions. Replace version-based examples, reader promises and acceptance cases with the operation rows, payload checks, failure behavior, paired deployment and reader-only procedure below. Cover both Scan routes and all eligible CAD-edge geometries. Remove claims of reconstructed PsOut or historical v2 job support; keep intersection-derived paths offline. Preserve historical observations and completed evidence; do not imply the new readers are installed. M15 owns `RECORDS_FORMAT.md`.

    rg -n 'SessionKind|probeJobBytes|sampleChamfer|shared_data_sha256|boundary_poses' src/application/scene src/devices/include/devices/rsi/rsidevice.h
    rg -n 'READ_JOB|Version|Operation|READ_POS|READ_FRAME|PsOut|VALID_ROUTE|krl_f(getc|scanf|close)|JOB_IO_STATUS|RETURN Ok' controller/krl/R1/Program/RSI controller/krl/R1/Program/UTILS
    git diff -- src/application/scene controller/krl/R1/Program/RSI controller/krl/R1/Program/UTILS

Proof: compare both writers with each reader field by field. Trace wrong-operation and first-error paths through cleanup and the caller. Check that only command headers still use `%d;%d` here, not the operation row. Record CELL review separately from #214. Use the owner Debug build and the M16 procedure in Concrete Steps; neither source agreement nor compilation establishes controller acceptance.

### M17 — Prepare, accept offline and integrate the complete native PLC project

**Accepted 2026-12-17.** The procedure below documents the original workflow, not outstanding work. The owner performed integration directly. See the M17 acceptance record under Artifacts and Notes for the reviewed snapshot and restored INI. Do not repeat export, compilation or integration.

**Preparation.** The native baseline is the complete saved, closed `isp/RoboCrapPLC/` directory with `RoboCrapPLC.isp` and companions, not a text tree named PLC export. Read `isp/ISPSoft.md` and the relevant controller notes in `docs/code_context/ARCHITECTURE.md` and `docs/hardware_context/HARDWARE_SETUP.md`. Confirm the native project is current, saved and closed; record its initial contents and any prior changes for the later integration comparison. Use the existing `isp/ispsoft.py` bridge only for these rows when specifically authorized. In PowerShell from the repository root, use new nonexisting sibling destinations outside the native directory and each other; the example names must be unused. If not, choose a fresh pair. Only export once per unchanged base unless verification or recovery needs a new extraction.

    $native = (Resolve-Path -LiteralPath 'isp/RoboCrapPLC').Path
    $workspace = Join-Path $env:TEMP 'RoboCrap-terms-PLC-source'
    $output = Join-Path $env:TEMP 'RoboCrap-terms-PLC-output'
    python.exe isp/ispsoft.py export "$native" "$workspace"
    rg -n -i 'RobotStep|RobotResult|JobPgno|onLostConnection|FB_RunShutdown|CmdStartCell|CmdSfyOk|W5000|W5001|StartSequenceStep|StartSequenceResult|RequestedProgram|WhileDisconnected|FB_HandleDisconnected' "$workspace/src"

Inspect the extracted `src/Sections/GLOBAL_VAR.txt`, declarations, tasks, structured text (ST), ladder diagram networks (LD), sequence actions and transitions where referenced, indexes, symbol aliases, address ranges, word/bit and indirect addressing and relevant cross-references. Search alone cannot rule out indirect use. Confirm each exact name/address pair `CmdStartCell` at `W5000.0` and `CmdSfyOk` at `W5001.0` is unused before deleting only its declaration. If either is live, ambiguous or differently assigned, record the affected row and hold deletion for resolution. Do not infer a safety function or change safety logic. Confirm replacement names are free in the corresponding scopes.

Edit only affected text under the workspace's `src/`. Rename `RobotStep` to `StartSequenceStep`, `RobotResult` to `StartSequenceResult` and `JobPgno` to `RequestedProgram` in globals and all references, including `FunctionBlocks/FB_IOMonitor`, `FB_RunSetVar`, `FB_RunSnapShot`, `Programs/RobotIo` and the other actual callers. These are Start/Resume phases, results and requested program (1–3, zero for Resume), not motion or encoded program bits. Preserve types, values, assigned addresses, conversion and wire bytes; do not rename desktop `robotStep`, `robotResult` or archive keys.

A program organization unit (POU) is a named program or function block (FB). Rename `Programs/onLostConnection` to `Programs/WhileDisconnected` and `FunctionBlocks/FB_RunShutdown` to `FunctionBlocks/FB_HandleDisconnected`. Update matching filenames, `Definition.txt` names and section markers, `LocalSymbols.txt` instance types, ST and LD links, `Sections/POUOrder.txt`, `ProgramFolder.txt`, `FBFolder.txt` and program `T_PName` in `TASK.txt`. Keep all existing relative positions; do not register an FB as a task. Preserve the cyclic disconnected reset and socket reopen, all network links, program order, values and hardware configuration. Keep workspace UTF-8 and existing line endings, native CP1252-compatible names. Do not edit the bridge, `state.json`, compiler caches, instance tables or unknown fields.

    python.exe isp/ispsoft.py status "$native" "$workspace"

Proceed only if `native_changed` is false and `text` matches the scoped changes. A refusal requires reconciliation, not a bypass.

    python.exe isp/ispsoft.py build "$native" "$workspace" "$output"
    Get-ChildItem -LiteralPath $output -Filter '*.isp' | Select-Object FullName

**Offline acceptance.** Require no `REFUSED`, matching `changed_text` and successful structural, re-extraction and checksum checks. Hand off the full path to the separate output. The bridge carries previous compilation data; it is not a compiler. The owner opens only that output in ISPSoft Offline, inspects cross-references, affected diagrams, declarations, address allocations and task order, compiles successfully with Ctrl+F7 (Alt+F7 also for changed unused POUs), saves and closes. Record diagnostics, approval of the offline result and the exact closed output directory. If compilation fails, correct the affected source, rebuild from the appropriate current base and repeat offline acceptance. Do not integrate a failed, open or unsaved project.

**Repository integration is a separate step.** After offline acceptance obtain explicit owner authorization to replace `isp/RoboCrapPLC/` with that specific complete saved output. Approval to prepare, compile or review is not approval to integrate. Until authorization is recorded leave the repository project unchanged and M17 incomplete. A later session must recover the actual saved output path from the handoff, not regenerate it from the pre-compile workspace.

Once authorized, recheck both directories are closed, distinct, non-nested and match the accepted output and the original baseline. If the repository project has changed, preserve both sets and reconcile against a fresh export per `isp/ISPSoft.md`; never overwrite intervening work. Preserve a complete recoverable copy of the pre-integration native directory outside the repository. Integrate the whole post-save directory as one coherent set, including subdirectories and IDE-written companions such as `.ini`, `.inivals` and `.pnt`. Do not copy just the `.isp`, mix old companions into new ones, rebuild the saved output, or import bridge workspace files. Account explicitly for obsolete files and for backups omitted by the bridge (`*.bak`, `*.~bak` and temporary lock files); preserve originals in the backup and resolve any unrelated files before replacement.

**Integration acceptance.** Compare relative paths and file contents to the closed output, including added, removed, hidden and untracked companions. For a resumed session set `$output` to the approved saved project and `$native` to the repository destination. From the repository root:

    git diff --no-index --stat -- "$output" "$native"
    git status --short --untracked-files=all -- isp/RoboCrapPLC
    git diff --stat -- isp/RoboCrapPLC

The first comparison should show no differences between the accepted and integrated project sets. Account for all differences from the incoming repository version in the other two reports, including compiler-generated changes. Verify the approved symbols, addresses, calls and task order against the offline evidence. Align the active PLC references in `docs/code_context/{AGENT_CONTRACTS,ARCHITECTURE}.md` and `docs/hardware_context/HARDWARE_SETUP.md` at integration, not while the repository still contains the original. Mark M17 complete only when offline acceptance, explicit authorization, full integration and verification are recorded. Repository integration does not mean staging, committing or deployment. No PLC connection, download, live operation or output changes.

## Concrete Steps

### Start or resume one milestone

Follow repository-root `AGENTS.md`, including the C++ session-start rules when applicable. Read the selected milestone, its ledger row, Progress and latest handoff, the affected parts of its dependencies, the corresponding register rows and coupled decisions, and the applicable contracts. Use `PLANS.md` to maintain the living plan; neither it nor the whole register is a required full reread before every milestone. No prior conversation or repeat of the terminology study is needed.

From the repository root in PowerShell, use the following M12 example, substituting the selected IDs and files. Include all affected producers, consumers, documentation, new paths and old paths of moves in `$paths`. Expand the list when a reference is discovered. `rg` is ripgrep, a text search. Inspect actual declarations, bodies, callers and literal strings, not just counts.

    $plan = 'plans/TERMINOLOGY_RECONCILIATION_EXECPLAN.md'
    $register = 'docs/ROBOCRAP_TERMINOLOGY_REGISTER_207.md'
    Select-String -Path $plan -Pattern '^### M12 |^\| M12 |^- \[.\] M12 ' -Context 0,7
    Select-String -Path $register -Pattern '^\| (118|119|156|169) \||#118'
    rg -n 'WP-500|PROBE|FRW MOT|kCount|QxProgressBar|QxBipolarBar' src qml
    $paths = @($plan, 'src/application/qml/Views/Dashboard/DeltaPanel/DeltaPanel.qml', 'src/devices/fts/ftsdevice.cpp', 'src/application/qml/Views/Dashboard/FtsPanel/FtsBars.qml', 'qml/Modules/Components/QxProgressBar.qml', 'qml/Modules/Components/QxBipolarBar.qml', 'qml/Modules/Components/CMakeLists.txt', 'qml/Modules/Components/qmldir')
    git status --short --untracked-files=all -- $paths
    git diff -- $paths
    git diff --cached -- $paths

Record the starting tree for these paths, including pre-existing staged, unstaged and untracked content. Read a shared or untracked file's relevant starting content directly; HEAD may not represent the previous milestone. In an acceptance-only session use the recorded pre-step evidence and current scoped changes. If the milestone has since been committed, use the recorded before and after revisions with the same path filter; do not assume the last commit belongs to it.

Use the matching sections of `docs/code_context/AGENT_CONTRACTS.md` before each review: Build and modules for files/exports, Viewport and CAD for rendering and selection, Geometry and scene plus Machining and playback for paths, Devices and protocols for devices, QML for views. Inspect the affected producers and consumers identified there. For geometry include `src/geometry/include/geometry/mathtypes.h` and `src/geometry/utils.cpp`. For devices include `src/application/devices/{devicehub,devicerunner}.{h,cpp}`, `src/devices/include/devices/abstractdevice.h`, `src/devices/abstractdevice.cpp` and `src/application/main.cpp`. For RSI read `docs/controller/{RSI_Chamfer,RSI_Probe_Calibration,RSI_Probe_Scan}_CONTRACT.md` and the current job owner and stream sources. For QML read each changed type, its base and uses, including `qml/Modules/Components/{QxPropertiesPanel,QxPanel,QxButton}.qml` as applicable, required properties, signals, default content, implicit sizes and layout ownership. Exclude build, libs, python and old-prefixed paths from routine inspection; M14 targets only the named Python inputs. Do not review KRL before reading the specified manual notes.

Fix the file set for this step, including callers, registrations and docs. For each file, with `$path` set to its repository-relative name, count physical and nonblank lines before editing and after finishing. Use zero for an absent side; pair moved files rather than treating a move as a reduction.

    (Get-Content -LiteralPath $path -Encoding UTF8).Count
    (Select-String -LiteralPath $path -Pattern '\S' -Encoding UTF8).Count

Record file totals, physical/nonblank totals and added/deleted helpers by category: C++, QML, build inputs, tooling, controller text, documentation and assets. Report binary artifacts by file, not text lines. Record the need and failed reuse option before adding any helper, class or field; prefer the existing owner and avoid extra state. Apply the mandatory C++ rules from `AGENTS.md`: no lambdas, project templates, exceptions created by the project, output parameters or project test targets. Use return values, preserve resource lifetimes and external-library error handling, access private state through methods and keep functions at most four parameters. Document why a four-argument signature cannot be reduced to three or fewer. Review declarations, bodies and callers separately after implementation. Record concrete file/line findings, corrections, first-failure preservation and reasons for necessary growth versus the smaller alternative.

Update only current constraints and unfinished instructions that actually reference the selected change. Search the relevant parts of `docs/ROBOCRAP_FUNCTIONAL_REQUIREMENTS.md`, `docs/WORKFLOW_VALIDATION.md`, the owning contract and pending plan references by affected name. Preserve completed evidence, histories, the register, studies, logs, controller snapshots and measured results. Record legitimate surviving names by meaning.

At the boundary inspect only the changes introduced by this milestone. Use the same path list, including any newly discovered files:

    git status --short --untracked-files=all -- $paths
    git diff --name-status -- $paths
    git diff --check -- $paths
    git diff -- $paths

Separate already-present hunks and diagnostics from the milestone delta using the starting content, especially in shared files. Inspect new untracked text with `Get-Content -Raw -Encoding UTF8 -LiteralPath $path`; compare moved destinations against the incoming source. For files Git omits, use the milestone's actual before/after content rather than treating an empty diff as proof. Expect no new whitespace issues, unexplained files, duplicate exports or stale scoped references. Never stage, commit, switch branches, stash, reset or discard unrelated changes.

### Owner desktop build and selected practical checks

For M01–M13 and M16 the owner builds the changed desktop code using only the existing **Qt 6.8.3 MinGW64 Debug** kit. No alternate configuration, cache mode change, Hot Reload verification, lint or additional test project is required. Preserve Hot Reload support in source. Codex does source review, counts and focused Git checks, not builds, script runs, tests or launches without specific authorization.

Use the existing Qt Creator Debug build or its configured kit terminal from the repository root. Before reuse check the cache against this checkout and the kit recorded in Surprises & Discoveries. If the expected configuration is unavailable or points elsewhere, record the missing owner build; do not create another configuration. For M13 complete the closed-app file procedure before building into an existing installation.

    $b = 'build/Desktop_Qt_6_8_3_MinGW_64_bit-Debug'
    Select-String -Path (Join-Path $b 'CMakeCache.txt') -Pattern '^(CMAKE_HOME_DIRECTORY|CMAKE_CXX_COMPILER|Qt6_DIR|CMAKE_BUILD_TYPE|CMAKE_GENERATOR|FAST_QML_BUILD|USE_HOT_RELOAD|ROBOCRAP_SETTINGS_DIR|ROBOCRAP_RECORDS_DIR):'
    cmake --build "$b" --target robocrap

Expect a successful Debug build including changed dependencies. For M13 alone use the same build to verify deployment, with `$prefix` an owner-selected disposable install destination. Repeat installation there after a local edit to check the file is retained; no second build configuration.

    cmake --install "$b" --prefix "$prefix"

Launch only for the specific UI checks named by M03, M04, M07, M11, M12 or M13, using the existing Debug run environment. The owner needs a disconnected desktop and valid provisioned settings. Verify no active jobs or provisional records must be preserved: startup cleanup can affect the fixed controller working directory and `.sampling-pending`. Never change live settings or archives to manufacture a scenario.

    & (Join-Path $b 'robocrap.exe')

### Owner offline search evidence for M14

Use existing read-only records where available. Set `$combined` and `$scan` to valid format-1 executions with recorded feeds and `$missingFeed` to an otherwise readable converted Calibration session with a valid fitted centre but no recorded feed. Earlier validation must pass to exercise the feed guard. Use the existing analysis environment. These are owner examples, not permission to run scripts.

    python.exe python/calibration/calibration_analysis.py search "$combined"
    python.exe python/calibration/calibration_analysis.py search "$scan"
    python.exe python/calibration/calibration_analysis.py search "$missingFeed"

Expect unchanged metrics and the recorded `search_feed_mm_s` for the first two, then exit 1 with `missing or invalid recorded search feed` instead of assumed 1.0 mm/s. If an appropriate record is unavailable, trace the matching branch in source and state the limit of the evidence. Do not edit records, create artificial sessions or run either converter.

### Owner reader validation and coordinated deployment for M16

These are future owner steps, not authorization for controller access, fixture execution, deployment, live I/O or motion. Identify the exact desktop build, all three KRL modules and their matching UTILS dependencies. Check the KRL set offline in WorkVisual 4.0. Keep syntax results separate from runtime results.

With separate authorization, validate the actual reader logic on the target KR C4 (KSS 8.3.31) in an isolated reader-only context with no motion, RSI session, output changes or concurrent share user. The readers are local functions: use only an authorized non-motion entry that exercises the same reader and helpers, never CELL or the production program entry points. Do not edit an active job or an archive. Use isolated fixtures, not a live Sampling run. If that context is unavailable, record target validation as pending.

1. For each matching reader, supply valid writer-format files for Combined, Sphere Scan, Planar Scan and Chamfer on a CAD edge. Check success, decoded fields, counts and command order against the inputs. Use distinct entry and exit XYZABC and S/T for Chamfer and check all eight row-5 fields. Accept immediate EOF after the payload and CR/LF-only tails. Compare fixed-input desktop bytes and SHA-256 with the M16 expectations; a matching Chamfer file headed `3` must succeed.
2. Keep the payload fixed and change only the header: try each other operation, unknown or missing operation, nonnumeric or extra fields and the old `4;1` and `4;2` headers. Require rejection before payload use. Also supply a former Chamfer file headed `2`: Chamfer must reject the operation and Scan must reject the incompatible payload despite the matching digit. With `3` and only the old S/T pair on row 5, Chamfer must reject the incomplete exit pose.
3. Vary one payload condition at a time: truncate a required field, corrupt a frame or pose, exceed S/T bounds, use zero or excessive rates, invalid counts, command kinds, SEARCH numbering, HOME order or Scan retract/pass order. Try an early failed read followed by otherwise valid data, extra payload, trailing space and non-CR/LF garbage. Expect rejection even if cleanup succeeds. Follow a valid job with a malformed one to expose stale values. Record any malformed input accepted by formatted reads as a finding, not a pass.
4. Check Logbuch against the failing operation, status and values. Verify handle closure and distinguish non-EOF read errors and close failures from normal EOF. Trace mount/open failure, read plus cleanup failure and close-only failure in source; record any fault not safely observable on target as untested. Do not disrupt a live share to force errors. Record each input, expected and actual result, target revision and diagnostic evidence. Reader success is not motion acceptance.

For separately authorized deployment, confirm no attempt is active or resumable and suspend Sampling and Start. Back up the matched installed set. Deploy the desktop and all three readers with required helpers in one maintenance window. Verify the installed files against the reader-tested set before resuming use. Retire stale working jobs and test fixtures, not archives. Require fresh Sampling with the matched pair before any subsequent authorized Start; compare the exact working and sampled bytes, digest and installed operation/job identity. Never mix revisions, convert an old job or reuse a prepared table. Track deployment and subsequent publication evidence separately from non-motion acceptance.

## Validation and Acceptance

For the selected milestone record the IDs, affected files, incoming baseline, review findings, counts and scoped Git results. Record acceptance separately: reviewer, date, exact tree or output, applicable proof, observed result and remaining issues. Use pending, failed or accepted explicitly. For a partial handoff split completed and remaining work with timestamps. If an owner build or named practical check remains outstanding, identify that specific item, not an unrelated runtime checklist.

M01, M02, M05, M06 and M08–M10 use source review and owner Debug build only. M03, M04, M07 and M11–M13 additionally use just their named presentation, editor or deployment checks. Preserve layout stability and no tooltips. M14 uses script review and targeted feed evidence. M16 requires separate CELL review, desktop writer and reader comparison, owner Debug build, offline KRL review and authorized non-motion target evidence. Report deployment separately. M15 compares documentation with the implemented formats without claiming deployment. M17 uses bridge evidence, offline ISPSoft acceptance and verified repository integration. M14, M15 and M17 need no desktop build. Do not require motion, unrelated hardware runs or replay of unchanged workflows.

At final reconciliation, not at every milestone, compare the ledger against the register: 168 + 16 + 24 active, six excluded, 214 total. Verify dependencies and unresolved decisions. Do not close M17 with a separate compiled copy alone.

## Idempotence and Recovery

On resumption compare the selected files, scoped status and recorded progress before editing. Confirm an existing target's meaning and callers before counting it complete. Do not overwrite another file or add a duplicate wrapper. Complete a partially renamed chain within the authorized scope, preserving prior work. Fix stale references at the source, not generated outputs. Record semantic conflicts against the affected ID; request a decision only where the approved contract cannot be preserved.

For an incomplete M16 deployment or failed reader check, keep job use suspended. Correct and recheck the matching set, or restore the complete verified desktop and controller backup together under the deployment authorization. Never add a compatibility reader or restore a stale working file to recover.

For configuration failures keep the application closed. Preserve the suspect file separately, recover the original from that site's verified backup under the name expected by the matching executable and repeat the comparison before use. Never fall back to another site's seed. For a bridge refusal or changed native base, retain the edited workspace, re-export the current closed complete project to a fresh directory, reconcile only the approved edits and build to another unused output. Never rebuild a saved ISPSoft revision from its stale workspace. Do not use the removed converter as a recovery tool or change existing archives. If integration fails, keep the approved offline set and original backup separately, leave M17 open, and restore the complete previous native set from its verified backup within the authorized replacement scope rather than mixing revisions. Reconcile any intervening changes before retry.

## Artifacts and Notes

**M01 implementation | 2026-12-17 00:44Z, Codex.** Incoming `dev` at `bcf8e279a6673ff1fe9f4deca5eacf667158c455`: clean index and tracked M01 paths; this plan already untracked. Unrelated `AGENTS.md` edits and untracked register and study untouched. Scope: M01 files above, including `scenescan.h`, `probetouchmotion.h`, `probetouchplan.cpp`, the two OCCT consumers noted in Discoveries, `docs/code_context/AGENT_CONTRACTS.md:328` and this plan.

**Counts | physical/nonblank.** Before and after: 26 C++ files 8,197/7,561 (two moves paired), one CMake input 26/26, no helpers added or removed. No QML, tooling, controller text or assets changed. Two documents: 1,254/1,035 before, 1,270/1,045 after; growth is the required handoff, not a second implementation description.

**Review | declarations and bodies.** In `probetouchplan.h:69–88` the optional mount retains its position and defaults. Equality requires the same nonempty ID, digest, positive revision and exact pose. A nonempty ID other than `fixture:end-gauge` identifies a workpiece even before STEP loads. In `sceneobject.cpp:174,273` qualified `this->cadOwner()` avoids local self-shadowing; :129 retains the EG22-only pointer. No new state, signature arity, output channel or ownership change. In `sceneendgaugeplacement.cpp:286,369` and `scenescan.cpp:484`, Locate and Scan use STEP datums for `fit`; EG22 calls `fitGauge`, which returns the first fit failure before checking extents.

**M01 callers | source review at implementation.** Planar aggregate initialization at `probetouchplan.cpp:247` and Combined assignment at `scenecalibration.cpp:442` retain the mount; Sphere Scan excludes it. Sampling and acquisition use the same face labels at `probersistream.cpp:233` and `scenescan.cpp:439`. Preview IDs stay empty. Remaining `workpieceId` uses are edge fields or input keys; calibration results and JSON retain `gauge`, and `scenemachiningpreparation.cpp:150` retains `workpiece_id`. Scoped status, diff and `git diff --check` passed; compared both untracked geometry destinations directly with their incoming blobs. No stale M01 symbols in active source. Only source and Git checks authorized.

**M01 acceptance | recorded 2026-12-17 00:56Z.** The owner accepted the M01 working tree described above, before M02 edits. The owner reported that independent source review, the Qt 6.8.3 MinGW64 Debug build of `robocrap` and launch all passed. No outstanding M01 issue reported.

**M02 implementation | 2026-12-17 00:58Z, Codex.** Incoming `dev` at `bcf8e279a6673ff1fe9f4deca5eacf667158c455`, clean index with M01 in the working tree. Compared against the incoming contents of 13 modified tracked files, untracked `threeplanefit.h` and this untracked plan. Scope: the 18 IDs and files in M02 above, including `scenemodel.{h,cpp}`, `scenemachiningpreparation.cpp`, `src/geometry/include/geometry/threeplanefit.h` and `docs/code_context/APPLICATION_STATE_FORMAT.md:7`.

**Counts | physical/nonblank.** Before and after: 21 C++ files 7,144/6,545, two QML files 1,003/918, one CMake input 141/136. Three moves paired; no helpers added or removed. No tooling, controller text or assets changed. Two documents: 625/387 before, 645/399 after. Only the required acceptance and review record grew.

**Declarations and ownership.** `scenecadplacement.h:12–22,56` retains the EG22 scene ID and the optional workpiece draft. `scenecalibration.h:131` owns the controller; `scenemachining.h:85` still observes it through `QPointer<const SceneCadPlacement>`. The digest fields remain QString at `threeplanefit.h:16` and `occcontroller.h:135`. No new abstraction, output parameter, arity change or C++ violation found.

**Bodies and failure order.** `scenemodel.cpp:248–265` checks the submitted mount, then the drawing's persistent owner ID, path, pose and STEP import. `occcontroller.cpp:134–139` rejects missing or different models before `occviewport.cpp:298–307` reads and hashes current bytes against `fileSha256`. `scenemachining.cpp:464–466` retains the separate placement revision and `scenemachiningpreparation.cpp:115–117` retains both archive keys. Local hash variables and the contact function's revision argument are not the renamed fields.

**Callers and acceptance | pending owner Debug build.** `Main.qml:36–39,615–616,730–735` and `LocatePanel.qml:22–40,177–188` route SPH25 separately from EG22 and Workpiece. STEP replies still match restore or draft requests (`scenecadplacement.cpp:442–477`); replacement retains the scene ID (`scenemodel.cpp:480–484`). `CadOwner` stays in the second enum slot. `occviewport.cpp:309–330` returns the face index or error; `RefineFramePanel.qml:240–252` calls display before assignment, where `localFaceAxis` rejects curved faces. Scoped status, diff and `git diff --check` passed. Compared all three moved files and the untracked header against incoming contents. No stale scoped names in active source. No M02 build or launch run.

**M02 acceptance | recorded 2026-12-17 01:12Z.** The owner accepted the M02 working tree described above, before M03 edits. The owner reported that independent source review, the Qt 6.8.3 MinGW64 Debug build of `robocrap` and launch all passed. No outstanding M02 issue reported.

**M03 implementation | 2026-12-17 01:14Z, Codex.** Incoming `dev` at `bcf8e279a6673ff1fe9f4deca5eacf667158c455`, clean scoped index, 11 tracked paths already modified by M01/M02 and this plan untracked. Scope: the M03 files above, `docs/code_context/ARCHITECTURE.md:176`, the pending UI comparison reference in `plans/UI_PACKAGE_1_EXECPLAN.md:27` and this plan. Retained completed review evidence.

**Counts | physical/nonblank.** Three moves paired. C++: 11 files 2,786/2,541 before, 10 files 2,784/2,539 after removing the forwarding header. Four QML files 1,842/1,666 unchanged. Four build inputs (three CMake lists and one QRC) 290/280 before, 288/278 after. One SVG 12/12 removed. No helpers added or removed; no tooling or controller changes. Three documents 915/630 before, 939/644 after, including the required handoff and revision notes.

**Declarations and ownership.** `planarcontacts.h:12–24` returns three face groups or a QString error through the variant. All three headers include Geometry directly. `occcontroller.h:219–224` retains four QML invokables; all six methods take at most three inputs. `probetouchmotion.h:106–113` and `scenescan.cpp:127–139` retain worker-owned values, motion/error return and pending-source reset on launch failure. No new abstraction, output parameter or C++ violation found.

**Bodies and callers.** `occcontroller.cpp:181–232,258–346` still checks source, revision, datums and grid before alternating row direction and omitting skipped cells. Restore retains the stale-face error; refresh retains exclusions. `scenescan.cpp:108,127,266–288` builds the draft, generates contacts and rechecks accepted cells and positions. `probetouchplan.h:16` keeps PlanarDatum fourth. `probetouchmotion.cpp:216–230,254–260` retains same-group transfers and cell labels; `probersistream.cpp:155–163,225–233` keeps the CSV fields and owner-specific face names.

**Editor and Git review.** `Main.qml:104–117,629–630,695–724` keeps mode lookup, path editing and reset on close. A missing owner reports “Locate the object first.”; an empty CAD digest reports “Object CAD is unavailable.” `PlanarScanPanel.qml:110–143,265–273,588–594` restores the saved grids, group and feed and submits the same target. Focus, Connections targets, Locate flag and fixed footer are unchanged. Checked embedded filenames, source imports, all three moved files against incoming blobs, scoped status, diff and `git diff --check`. No stale M03 references in active source. Scan publication names belong to M04.

**M03 acceptance | recorded 2026-12-17 01:31Z.** The owner accepted the M03 working tree described above, before M04 edits. Independent source review, the owner's Qt 6.8.3 MinGW64 Debug build of `robocrap`, launch and opening Create Scan / Planar passed. Both error-message branches above were verified statically, not by triggering the errors in the UI.

**M04 implementation | 2026-12-17 01:32Z, Codex.** Incoming `dev` at `bcf8e279a6673ff1fe9f4deca5eacf667158c455`, clean scoped index, 14 already modified tracked files, untracked `PlanarScanPanel.qml` and this plan. Scope: M04 files above including `sceneobject.cpp`, `scenecalibration.{h,cpp}`, `scenemachiningpreparation.cpp` and the pending comparison in `plans/UI_PACKAGE_1_EXECPLAN.md:27`. Preserved earlier evidence.

**Counts | physical/nonblank.** Eleven C++ files 3,860/3,564 before, 3,851/3,555 after. Four QML files 1,862/1,687 (one move paired) and one CMake input 141/136 unchanged in size. No helpers added or removed, no tooling, controller or asset changes. Three documents 1,412/1,136 before, 1,436/1,150 after; only the required handoff and revision notes grew.

**Declarations and ownership.** `scenegeometry.h:151–164` keeps the default zero target and immutable shared motion. `sceneobject.h:62–63` requires a nonzero target for either Scan and excludes Sphere from Planar by its saved placement. `scenemodel.h:48–58` retains the invokable workspace predicate, default ID filter and ID/error return. The two-input Combined method takes the path by value. No new state, output parameter, four-input signature or C++ violation found.

**Bodies.** `scenemodel.cpp:248–265,268–299` checks the Planar mount and CAD separately from publication. Publication checks target, saved definition when restoring and predecessor before installing the drawing. A failed Planar write removes the new drawing and object. Success publishes before retiring the old IDs. At :369–376 null motion or failed allocation of an ID returns null; otherwise the unclassified CalibrationPath takes the moved path and uses the existing drawing and scene ownership code.

**Callers.** `scenecalibration.cpp:504–516` checks motion, Precise fixtures and EG22 mount, submits an empty source and keeps the previous path on insertion failure. Success removes the old path, stores the new ID and signals only after selection. `scenescan.cpp:158–167` signals only for editor selection, never for restore or TCP recalculation. `workspacecontroller.cpp:80–85,162–168` preserves workspace and intervening-action checks. Dry Run and release still guard mount checks by planarTarget at `scenemachiningpreparation.cpp:287–290,836–838`.

**Editor and Git review.** `Main.qml:121–136,202–206,627–633,762–775` stores the facade's Sphere object for Generate, uses null for Combined and shows an empty target between presets. Only the Scan selection handler also closes Planar. `ProbePathPanel.qml:33,89` binds the nested alias to `root.targetName`. Checked all three Planar uses, unchanged panel sizing, Scene group visibility, CMake and source imports. Reviewed scoped status and diff, the moved panel against its original blob and untracked changes separately. Scoped `git diff --check` passed. No stale M04 names in active source; Machining's `generated` is separate.

**M04 acceptance | recorded 2026-12-17 01:44Z.** The owner accepted the M04 working tree described above, before M05 edits. The owner reported that independent source review, the Debug build of `robocrap`, launch, Sphere Scan and Combined Calibration editor checks and Combined Calibration Path replacement all passed. No outstanding M04 issue reported.

**M05 implementation | 2026-12-17 01:46Z, Codex.** Incoming `dev` at `bcf8e279a6673ff1fe9f4deca5eacf667158c455`, clean scoped index, 13 already modified tracked files and four untracked inputs: this plan, `scenecadplacement.cpp`, `LocatePanel.qml` and `PlanarScanPanel.qml`. Scope: M05 files above, including `scenemachiningpreparation.{h,cpp}`, JSON users `sceneendeffectors.cpp` and `scenecadplacement.cpp`, and current references in `docs/code_context/{AGENT_CONTRACTS,ARCHITECTURE,APPLICATION_STATE_FORMAT}.md`.

**Counts | physical/nonblank.** Before and after: 13 C++ files 4,346/3,981, five QML files 2,216/2,014 and one CMake input 141/136. Four moves paired. No helpers added or removed; no tooling, controller or asset changes. Six documents 2,050/1,599 before, 2,072/1,612 after; only this required handoff grew.

**Declarations and ownership.** `backendqmltypes.h:58–67` returns the same GUI-thread instance created at `main.cpp:103–105` through the single-engine C++ ownership check. Scan and preparation borrow it. `scenemeasuring.h:24–34,60,72–82,91` retains const getters, notifications, invokability and the borrowed Combined path. No new state, output channel, four-input signature or C++ violation found.

**Snapshot and callers.** `scenemeasuring.cpp:118–133,176–185` compares the full TCP and copied setup. With null calibration the nested object holds only `ballCentreF`; otherwise the copy retains source, sphere centre and gauge but drops statistics. `scenemachiningpreparation.cpp:414–418,468–471,621` checks Combined motion identity and records the same setup for either route. `scenescan.cpp:26–29,186–229,290–295` keeps the object-presence test, rejects a missing gauge before checking the ball centre, then checks physical radius and feed. Sphere adds each G1/G2 effective radius to the nominal radius; Planar takes one group radius for all three passes. Both retain stylus checks.

**Review and failure order.** `scenemeasuring.cpp:205–220,418–427` and `jsondocumentio.h:46–67` require Scan evidence for scan/calibration centres, reject empty or invalid readings and exclude evidence for roughFit. Combined requires both Precise fixtures, not a prior applied result. At `scenemeasuring.cpp:318–358,607–641` Reassign replaces the centre without fit fields, preserving Scan points and folder. A failed stage or write restores the drawing and keeps the review. `scenemodel.cpp:32–39` installs changes only after atomic write success. Repeated nonempty failures still notify.

**QML and Git review.** `Main.qml:181–210,245–314` restores archive failures or pending results, routes Retry/Cancel by operation and closes on successful Reassign. The Combined-only ID `calibrationResultWindow` remains distinct from `scanResultWindow`. The shared window moved unchanged; no layout changes. Checked source imports, embedded files, Generate branches at :624–633,772–773,807, scoped status, diff and `git diff --check`. Compared all four destinations and three previously untracked source files against incoming contents. No stale scoped names in active source. Machining retains its own Generate API; Calibration remains a submode and session kind.

**M05 acceptance | recorded 2026-12-17 01:54Z.** The owner accepted the M05 working tree described above, before M06 edits. The owner reported that independent source review, the Debug build of `robocrap` and launch all passed. No outstanding M05 issue reported.

**M06 implementation | 2026-12-17 01:57Z, Codex.** Incoming `dev` at `bcf8e279a6673ff1fe9f4deca5eacf667158c455`, clean scoped index, 15 already modified tracked files and three untracked inputs: this plan and `scenemeasuring.{h,cpp}`. Scope: M06 above, including `probetouchplan.cpp`, `scenegeometry.h`, `scenemachining.cpp`, `scenemachiningpreparation.cpp`, `sceneobject.cpp`, both viewport callers in Discoveries and `docs/code_context/{AGENT_CONTRACTS,ARCHITECTURE}.md`.

**Counts | physical/nonblank.** Before and after: 30 C++ files 7,261/6,616 and one QML file 812/731. No helpers added or removed; no build input, tooling, controller or asset changes. Three documents 1,613/1,315 before, 1,635/1,328 after. Only the required plan record grew.

**Declarations and ownership.** `timedmotion.h:11–42,68–91` retains the model, identity tool transform, timing defaults, continuous joint angles in degrees, FK TCP, progress and seconds in order. TimedMotion owns the setup; `tcpsolver.h:34–40,70` borrows it from the worker or saved motion. Both motion getters retain const references. No new state, output parameter, four-input signature or C++ violation found.

**Bodies.** `tcpsolver.h:45–60` retains seeded flange IK, joint limits, one FK, separate flange and TCP checks (0.0001 mm and 0.000001 per rotation entry), then configuration from that FK. `jointsegments.cpp:175–188,223–289` retains rated speeds, straight length or radius times angle and the 0.01 mm schedule criterion. `motionbuilder.cpp:105–159` checks start, timestamps, targets, IK and interval speeds before grouped rates and splines. Failure still returns before storing the segment.

**Motion callers.** `chamfermotion.cpp:111–124` retains straight staging and separate central timing. `probetouchmotion.cpp:102–115` retains JointLinear Search and spline transfers via linearProfile and circularProfile. Combined overrides Scan defaults of 10 mm/s and 20 mm/s² with 15 mm/s and 100 mm/s² (`scenemeasuring.cpp:392–395,443–453`). Speed checks still use 4 ms for Chamfer and the shorter of 4 ms and chord length divided by feed for probe increments (`chamferrsistream.cpp:136–137`, `probersistream.cpp:91–92`). Job bytes and archive fields unchanged.

**Frames, QML and Git review.** `robotcontroller.cpp:64–89` keeps the spindle at the flange and translates the probe model by the ball offset. Only visible spindle axes receive the checked or composed TCP and ER frames; `occrobotadapter.cpp:91–99` applies no extra composition. `sceneendeffectors.cpp:130–171` composes ER in flange times TCP in ER, retains both state keys and commits before notifying. Unchanged poses stay silent; a saved ER change still emits both signals. `Main.qml:787–788` supplies the two lists without layout changes. `ModeToolBar.qml:227` already says Spindle EE. Reviewed scoped status, diff and untracked changes against incoming contents. Scoped `git diff --check` passed. No stale scoped names in active source.

**M06 acceptance | recorded 2026-12-17 02:09Z.** The owner accepted the M06 working tree described above, before M07 edits. Independent source review, the owner's Debug build of `robocrap` and launch passed.

**M07 implementation | 2026-12-17 02:11Z, Codex.** Incoming `dev` at `bcf8e279a6673ff1fe9f4deca5eacf667158c455`, clean scoped index, 18 already modified tracked files and this plan untracked. Scope: M07 above, including `scenemodel.cpp`, `scenemachiningpreparation.cpp` and `docs/code_context/{AGENT_CONTRACTS,APP_DESCRIPTION}.md`. Retained historical review anchors and completed implementation evidence.

**Counts | physical/nonblank.** Two moves paired. C++: 18 files 4,505/4,133 before, 4,507/4,135 after. The two lines expose the property and its getter, without another field. No helpers removed. Three QML files 1,441/1,304 and two CMake inputs 103/98 unchanged in size. No tooling, controller or asset changes. Three documents 1,498/1,208 before, 1,521/1,222 after for the editor constraint and plan record.

**Declarations and ownership.** `scenemachining.h:21–22,37–38` exposes the label and binding presence with the same notification. `scenegeometry.h:33–40,53–60,72–94` keeps field order, defaults and the immutable motion owner. `sceneobject.h:34,82` still returns the borrowed child; `scenemodel.cpp:339` now reads it once to set C++ ownership. No new output channel, four-input signature or C++ violation found.

**Bodies.** `scenemachining.cpp:120–145,155–188` restores the saved binding before comparing inputs. Only setInput can change its presence; admission checks Precise placement and the viewport before replacing a non-null binding with a non-null one. At :386–409 a CAD path records zero, a regenerated ellipse path retains the intersection ID. Stale, failed or incompatible results return before machiningPathAccepted; successful publication emits even if selection changed.

**Timing and editor.** `MachiningPanel.qml:17–37,55–96,121,204–214` uses the label only for display. The intersection editor uses angular spans and an editable angle; the CAD-edge editor uses mm and skips writing the fixed 45°. Cancel restores the draft's original settings and clears the preview. The HOME field displays 0.5 as 50 and commits 50 / 100. `jointsegments.cpp:135–136,210–219` still scales both HOME limits. `chamferpath.h:55–57` keeps the X/Z hypotenuse separate from the 3 mm cutter radius. `scenemachiningpreparation.cpp:103,129` retains auxiliary_scale and tcp_radius_mm.

**Callers and Git review.** `Main.qml:213–236,799–808` uses the single SurfaceImporter export and the renamed machining child. `scenesurfaceimporter.cpp:66–103` routes each URL and scene to the respective fit, preserving busy, file, sample, fit and insertion failures. `workspacecontroller.cpp:37` calls stopDryRun; `scenemachining.cpp:538–546` requires active machining playback. `ModeToolBar.qml:354` still calls Playback.stop(). Property row sizing and display share the same list; panel layout unchanged. Reviewed scoped status, diff, untracked contents and both CMake lists. Move hashes match the incoming files. Scoped `git diff --check` passed. No stale scoped names in active source; Kind::Straight and transfer acceleration remain distinct.

**M07 #201 correction | 2026-12-17 03:09Z, Codex.** Same `dev` baseline. The scoped index was clean; 13 tracked files already had edits. Reviewed `cadedge.cpp`, the register and this plan separately as untracked files.

**Declarations.** `scenemachining.h:22,38,66–76` returns the existing binding flag with `inputChanged`; `chamferpath.h:32–52,112–113` retains the optional value, defaults and returned error/sample. No new state, output channel, abstraction or four-parameter signature.

**Bodies.** `chamferpath.cpp:175–267,375–379,455–468` retains the cylinder checks, 45° native cut, travel sign and lead extensions. `chamferarclength.cpp:140–150` keeps span order and `chamfercentralvalidation.cpp:44–48` keeps the native-only 4 mm limit. `cadedge.cpp:332–490` changes only five messages, not the first failing condition.

**Callers.** `MachiningPanel.qml:17–24,103–130,193–204` preserves field units, focus, reserved height and action row placement. At `sceneobject.cpp:142` the saved path reads `native`; corrected an overbroad rename at :175–183 by retaining the unrelated workpiece flag. `scenemachining.cpp:458–495` keeps the CAD and placement checks. `scenemachiningpreparation.cpp:317–344,453–478` still refuses a missing binding or missing native parameters before retiring the job. At :76–130 and :515–546 the record keys and independent staging poses are unchanged.

**Correction counts | physical/nonblank.** Nine C++ files 3,660/3,415 and one QML file 216/214 before and after. No helpers added or removed; no build input, tooling, controller or asset changes. Eleven documents 3,215/2,598 before, 3,235/2,610 after. The added lines record the Q37 decision, scope and review in this plan. No stale Chamfer names in active source. `git diff --check` passed.

**M07 acceptance | recorded 2026-12-17 03:17Z.** The owner accepted the M07 working tree including the #201 correction, before M08 edits. The owner reported that independent source review, the Debug build of `robocrap`, launch, both Chamfer editor checks (intersection and CAD edge), HOME PTP preview and Cancel passed.

**M08 implementation | 2026-12-17 03:20Z, Codex.** Incoming `dev` at `bcf8e279a6673ff1fe9f4deca5eacf667158c455`, clean scoped index, 13 already modified tracked files and two untracked inputs: this plan and `scenemeasuring.cpp`. Scope: M08 above, including `scenegeometry.h`, `probetouchmotion.h` and `docs/code_context/{AGENT_CONTRACTS,RECORDS_FORMAT}.md`. Updated the pending M16 writer reference only.

**Counts | physical/nonblank.** Twenty-two C++ files 6,207/5,687 before, 6,206/5,686 after. The shared step comment replaces two calibration-only lines. No helpers added or removed; no QML, build input, tooling, controller or asset changes. Three documents 1,618/1,256 before, 1,642/1,271 after for the device constraint and plan record.

**Declarations and ownership.** `rsidevice.h:21–31,63,126–141` keeps kind, job ID and execution UUID in order, compares all three and numbers Calibration and Scan only. `main.cpp:83,135–163` registers the exact type name before queued installation, acknowledgement, Chamfer arming and capture; permission remains blocking. `probersistream.h:20–40` retains one optional job and an error. No new state, output channel, four-input signature or C++ violation found.

**Bodies.** `probersistream.cpp:36–55,69–101,135–155,204–233` retains the phase and 600-step checks, then checks each temporary increment through the first settle zero, including seeded IK, clearance and speed for moving intervals. A failure returns before the Search row is added. Only profiles are retained for corrections. Fixed the G1/G2 message at :217 without changing the predicate. `scenescan.cpp:97` supplies the feed; `scenemeasuring.cpp:435–442` omits it, retains Verification and appends EG22. `probecalibrationfit.cpp:323–341` still separates those observations.

**Installation and capture callers.** `scenemachiningpreparation.cpp:578–595` submits a null UUID and ignores a different kind or job ID. `rsidevice.cpp:220–250,725–726` validates numbered profiles or one Chamfer stream and publishes rsiOperation and rsiJobId before acknowledgement. `proberun.cpp:107–112` checks both values. Refusal or lost installation prevents archive commit. `sessionrecorder.cpp:46–55,93–112,213–221` assigns a fresh UUID on open, rejects a different job or execution for ordinary and final captures and preserves job_id and execution_uuid. Resume reuses the attempt. Scan and Combined compare the full writer identity at `scenescan.cpp:580` and `scenemachiningpreparation.cpp:801`.

**Bytes and Git review.** Compared incoming and final writers by source. At `scenemachiningpreparation.cpp:55–68,515–546,608–621` Calibration and Scan keep `4;1` and `4;2`, tool, rates, count and ordered steps (CIRC auxiliary first, no poses for SEARCH or HOME). Chamfer keeps `3`, independent PsIn, LeadStart, LeadEnd and PsOut with their own S/T, tool and rates. Both keep six decimals, CRLF and the hash of the exported bytes. Job prefixes remain `calibration_`, `scan_` and `chamfer_`. No stale scoped names in active source. Reviewed scoped status, diff and both untracked files against incoming contents. Scoped `git diff --check` passed. Git warned of future CRLF conversion for `probecalibrationfit.cpp`; its incoming LF endings were retained.

**M08 acceptance | recorded 2026-12-17 03:31Z.** The owner accepted the M08 working tree described above, before M09 edits. Independent source review, the owner's Debug build of `robocrap` and launch passed.

**M09 implementation | 2026-12-17 03:32Z, Codex.** Incoming `dev` at `bcf8e279a6673ff1fe9f4deca5eacf667158c455`, clean scoped index, 17 already modified tracked files and two untracked inputs: this plan and `scenemeasuring.cpp`. Scope: M09 above, including `scenemeasuring.cpp`, `docs/code_context/AGENT_CONTRACTS.md`, the pending M6.2 trace and the M16 writer path. Preserved historical anchors.

**Counts | physical/nonblank.** Four moves paired. Nine C++ files 3,437/3,158 before, 3,436/3,157 after consolidating the Resume comments. Three QML files 1,634/1,445 and one CMake input 141/136 unchanged in size. No helpers added or removed; no tooling, controller or asset changes. Eight documents 2,799/2,107 before, 2,824/2,122 after for the release constraint and plan records.

**Declarations and ownership.** `backendqmltypes.h:70–79` exposes one JobController from `main.cpp:144–165`, retaining C++ ownership, queued installation, blocking retirement and permission, and shutdown order. `scenejobcontroller.h:38–43,67,83–89,167` owns the run; Scan borrows it. Activity, detections and errors use attemptChanged; a terminal error takes priority over a Resume error. The planned count uses preparedChanged and Resume uses availabilityChanged. No new state, output channel, four-input signature or C++ violation found.

**Bodies and admission.** `robotprogramrun.h:24–39,81` starts Idle; Closing and Recovering remain active. `scenejobcontroller.cpp:314–357,397–400,690–694` attaches both runners and clears the job, reports zero planned touches without a job, refuses disconnected RSI before replacement and requires current PLC feedback for Start. At :719–735 Resume checks the paused probe, current source and live digest. `robotprogramrun.cpp:28–34,115–129,191–201` retains all snapshot keys and sends resumeRobot with the original job ID and execution UUID, without reopening the session.

**Release and outcome.** `robotprogramrun.cpp:389–423,523–543` keeps the first blocker: pending command, stale/disconnected PLC, incomplete I/O, spindle ON, missing RSI feedback, missing AUT EXT, busy PLC or RSI, missing HOME, then either missing drain for that UUID. `scenejobcontroller.cpp:359–369,830–840` rechecks the command; release clears protection and the job without motion. At :239–248,680,801–809 Combined failure is relayed until shutdown; success requires a matching archive and a fit ready for review, not Reassign. Writer failure retains Retry instead.

**Callers and Git review.** `scenescan.cpp:511–527` and `scenemeasuring.cpp:99,400` keep Scan review and the separate Combined check. `Main.qml:295–314,473–484,524–525` routes outcomes and shows machining status before probe progress. `ModeToolBar.qml:17,379–405` keeps StopMachining disabled and Resume independent of selection. `PropertiesPanel.qml:49` reads the selected job. No layout changes. Reviewed scoped status, diff, CMake inputs, all four destinations and both incoming untracked files. No stale scoped names in active source. `git diff --check` passed.

**M09 acceptance | recorded 2026-12-17 03:40Z.** The owner accepted the M09 working tree described above, before M10 edits. Independent source review, the owner's Debug build of `robocrap` and launch passed.

**M10 implementation | 2026-12-17 03:40Z, Codex.** Incoming `dev` at `bcf8e279a6673ff1fe9f4deca5eacf667158c455`, clean scoped index. The seven tracked M10 files already had edits. Both `robotprogramrun.{h,cpp}` and `scenejobcontroller.{h,cpp}` and this plan were untracked. Scope: M10 above only.

**Counts | physical/nonblank.** Ten C++ files 3,867/3,568 and one QML file 812/731 before and after. The capture initializer wraps one more line; removed the misplaced flush comment. No helpers added or removed. No build input, tooling, controller or asset changes. One document 734/449 before, 758/463 after for the required plan record.

**Declarations and ownership.** `rsidevice.h:61–69,136,190–194` retains capture field order and defaults, the three failure arguments and separate permission and exchange states. `sessionrecorder.h:34,52–60`, `robotprogramrun.h:41,72,76` and `scenejobcontroller.h:118` keep input types, const getter by value and GUI ownership. No new state, output channel, four-input signature or C++ violation found.

**Device bodies.** `rsidevice.cpp:226–232,274–290,338–371,409–439` retains Prepared, Running, Paused and Revoked. Chamfer bypasses numbered SEARCH admission and advances its own stream on timely writes. At :587–610 and :643–646 only timely Start 0 in Stopping for Chamfer or Result 1 in Finished for probes sets the flag. At :514–523 the device copies it before reset. Neither condition replaces CELL handover at `robotprogramrun.cpp:335–354`.

**Failure and capture callers.** `main.cpp:135–163` queues Chamfer arming, PLC and RSI drains and the failure relay. For the open job and UUID, `robotprogramrun.cpp:457–495` keeps the first nonempty failure and requests closure; a first failure during closure reaches failAttempt. A different UUID for the same job or another job is ignored there and for ordinary and final captures at `sessionrecorder.cpp:93–125`. Chamfer requires both drains; a timeout appends a note rather than replacing the first error.

**Closure and archive.** At `sessionrecorder.cpp:252–287` captureFinalizing invokes finishRecord (`robotprogramrun.cpp:506–521`) before record construction. The recorder detaches the session and schedules writing before captureClosed. Only reportWrites (`sessionrecorder.cpp:298–320`) publishes the execution folder or error. Probe Retry at :240–245 reuses the retained record. `scenescan.cpp:516–536,578–595` and `scenejobcontroller.cpp:681–703,790–818` connect and disconnect separately. Both Scan and Combined match kind, job ID and UUID. Scan review requires release and a successful write with a nonempty folder. Late Chamfer results report the original IDs without Retry or changing the next job.

**QML and Git review.** `Main.qml:210,298,580–600` queues Planar and machining notices in arrival order with push/shift and a 5000 ms timer in the same fixed footer. No geometry changes. Reviewed scoped status, diff and untracked changes against incoming contents. Scoped `git diff --check` passed. No stale scoped identifiers in active source. Kept the placement key at `scenescan.cpp:618` and historical M4 references in `plans/CALIBRATION_SCAN_EXECPLAN.md:291,311`.

**M10 acceptance | recorded 2026-12-17 03:54Z.** The owner accepted the M10 working tree described above, before M11 edits. Independent source review, the owner's Debug build of `robocrap` and launch passed.

**M11 implementation | 2026-12-17 03:56Z, Codex.** Incoming `dev` at `bcf8e279a6673ff1fe9f4deca5eacf667158c455`, clean scoped index and three clean tracked files. Both `robotprogramrun.{h,cpp}` and this plan were untracked. Scope: M11 above only.

**Counts | physical/nonblank.** Four C++ files 1,312/1,172 before, 1,313/1,173 after. The named bit adds one line; wrapping both sides of the longer reply offsets the two deleted alias insertions. One QML file 90/72 unchanged in size. No helpers added or removed; no build input, tooling, controller or asset changes. One document 758/463 before, 782/477 after for this plan record.

**Declarations and dispatch.** `plcdevice.h:42` exposes `cancelStartSequence` as a unique public void invokable taking a const input map. `robotprogramrun.cpp:489–490` sends its exact name through `devicerunner.cpp:13–15,31–36` to the GeneralIO lookup in `abstractdevice.cpp:66–116`. `robotprogramrun.h:60,91–92` preserves enum order and both false defaults. No added state, output channel, four-input signature or C++ violation found.

**Completion.** `robotprogramrun.cpp:19,159–160,273–274,315–353,504` resets both observations on open. For programs 1–3, constant high never qualifies: only low during the acknowledged application allows a later high, and low at CELL handover still fails. Current inputs, drives, AUT EXT, PRO_ACT, STOPMESS, idle step, running phase, HOME, no pending command, PGNO_REQ and Finished still gate success. Chamfer also requires confirmed spindle OFF and Retreat. Both evidence keys are unchanged.

**Cancellation.** `plcdevice.cpp:175–184,199,270–279,355–360` clears the stamp and unsent queue. For a matching Chamfer execution it queues spindle OFF before ROBOT_ABORT (0xC5, attribute zero). Transmission waits for the in-flight request. Recorded events remain unchanged. I/O becomes stale before the reply; only a new change frame or matched snapshot restores freshness (:500–518). At `robotprogramrun.cpp:247–249,266–267,480–493` an OFF reply cannot clear the pending cancellation or replace the first failure.

**Reply callers.** `plcdevice.cpp:224–230,347–354,364–394` publishes one Start reply for Calibration (1), Scan (2) or Chamfer (3). A stale stamp refuses transmission; a wrong transaction, command or successful reply with wrong variable or attribute cannot acknowledge Start. At `robotprogramrun.cpp:217–235,241–267` a different UUID, job, program or pending command cannot consume that reply. Refusal fails Start, an unknown outcome requires recovery and Resume keeps its own reply.

**QML and Git review.** `DeltaPanel.qml:61` changes only module 1 input index 1. `DeltaModuleAP.qml:41–54` retains the same tag and state index; connection changes do not replace the label. `ModeToolBar.qml:81,379–394` disables Stop Machining and `scenejobcontroller.cpp:359–369` dispatches no Stop. Reviewed scoped status, tracked diff and untracked changes against incoming contents. Scoped `git diff --check` passed. No stale scoped names in active source.

**M11 acceptance | recorded 2026-12-17 04:05Z.** The owner accepted the M11 working tree described above, before M12 edits. Independent source review, the owner's Debug build of `robocrap`, launch and the X1.1 `PROG_DONE` label check passed.

**M12 implementation | 2026-12-17 04:05Z, Codex.** Incoming `dev` at `bcf8e279a6673ff1fe9f4deca5eacf667158c455`, clean scoped index. Only `DeltaPanel.qml:61` already differed from HEAD (M11); this plan was untracked. Scope: M12 above only.

**Counts | physical/nonblank.** One C++ file 531/438, three QML files 225/183 (one move paired) and two build inputs 57/51 before and after. No helpers added or removed; no tooling, controller or asset changes. One document 782/477 before, 806/491 after for the acceptance and review record.

**Declarations and ownership.** `ftsdevice.cpp:28,44–48,324,449` keeps one file-local constexpr double. The function changedAxis takes two signed counts and returns an optional count. Publication takes a const sample and the asynchronous writer takes its own copy and returns LogSaveResult. No new state, output channel, four-input signature or C++ violation found.

**Bodies and callers.** `ftsdevice.cpp:331–351,375–385` divides the last sample's six signed counts by 1,000,000 on first publication. Later updates require a difference of at least 0.05 × 1,000,000 = 50,000 counts from the last published value for that axis. At :444–509 the log keeps raw counts, `meta.counts_per_unit` and the first directory, open, write or commit error. The coefficient is a code assumption, not a sensor measurement.

**Mapping and layout.** `plcmessagemanager.cpp:389–412` expands each byte from bit zero. `plcdevice.cpp:514–524` publishes the same lists. `DeltaPanel.qml:57–86` and `DeltaModuleAP.qml:42–53,70–83` pair each state and tag by index. X2.0 is PROBE_IN; Y1.7 remains the display-only ProbeMap output PROBE_OUT. Y2.0 stays FRW MOT. Masks, dimensions and disconnected fallback states are unchanged. Connection status does not replace tags.

**Exports and Git review.** Components CMake :22 and qmldir :12 export QxBipolarBar 1.0 once each. The initial rename in `FtsBars.qml:21–47` retained all six ranges, three decimals and zero without streaming. Reviewed the scoped diff and both untracked files. The bar matches the original Git blob `f6aab370`. No stale scoped names in active source; WP-500 still names the physical probe and its CAD asset. Scoped `git diff --check` passed.

**M12 correction | 2026-12-17 04:17Z, Codex.** Compared with the M12 rename above, only `FtsBars.qml:16,23,25` changed in source. Fx and Fy now span ±660 N, Fz ±1980 N and all torques ±60 N·m. Lines 39–47 still bind each axis to its own data and limits. `QxBipolarBar.qml:71,83` still reserves the width of −1980.000. One QML file 50/39 physical/nonblank before and after; no helpers or other source changes. This untracked plan grew from 806/491 to 814/497 for the correction record. Scoped `git diff --check` passed.

**M12 acceptance | recorded 2026-12-17 04:22Z.** The owner accepted the corrected M12 working tree before M13 edits. Independent source review, the owner's Debug build, launch, PLC label checks (X2.0 PROBE_IN, Y1.7 PROBE_OUT and Y2.0 FRW MOT) and all six FTS indicators passed.

**M13 implementation | 2026-12-17 04:25Z, Codex.** Incoming `dev` at `bcf8e279a6673ff1fe9f4deca5eacf667158c455`, clean scoped index. The model, Main and five current documents already had edits. The seed, deployment script and `plans/FUNCTIONAL_REQUIREMENTS_EXECPLAN.md` were clean; this plan was untracked. Scope: M13 above and pending M9 Network checks only.

**Counts | physical/nonblank.** One C++ file 106/93, one QML file 812/731 and one CMake input 119/114 before and after. One JSON asset 44/44 before, 34/34 after pairing the move. No helpers added or removed; no tooling or controller changes. Seven documents 2,905/2,124 before, 2,934/2,141 after for current constraints, owner checks and plan evidence.

**Seed and deployment.** Compared `resources/deploy/config/devices.json:3–32` with the incoming seed. Only the obsolete row and one trailing tab were removed; the three names changed. Driver order, addresses, ports, protocols, open modes and types match, including the RSI string dash. `DeployOcct.cmake:62–74,103–108` uses the target directory after linking and the install binary directory on install. Both copy only if devices.json is absent. No compiled profile or fallback.

**Declarations and ownership.** `deviceprofilemodel.h:32,42–44` retains a const lookup taking one row index and returning a map by value. The private loader populates the model's own rows. No new state, output channel, four-input signature or C++ violation found.

**Bodies.** At `deviceprofilemodel.cpp:68–105` invalid indices return an empty map. Invalid required ports or noncanonical IPv4 addresses log the new filename and return an empty map. A file or JSON object error logs the path beside the executable and the reason, then returns without loading rows. Non-object entries remain skipped.

**Callers.** `deviceprofilemodel.cpp:34,101–103` omits the RSI peer port so the table displays Learned. PLC and FTS still require ports. `main.cpp:119–127` preserves all three log IDs and hub keys. `ConnectionsTable.qml:99–106,152–174` uses the button's row and driver, not the highlight. Invalid maps, absent runners and transitional sockets disable actions. Connected or bound enables Disconnect for a valid row. Dispatch stays queued.

**Layout and Git review.** `Main.qml:366–435` changes only two group titles. No new panel or sizing bindings. The table body now requests three 40 px rows at creation; status, highlighting and the reserved Disconnect caption do not change row sizes. Reviewed scoped status, diff, untracked seed and plan changes. Scoped `git diff --check` passed. Old names remain in historical §10 and M9 evidence, register and cutover instructions; VFD still denotes the physical inverter in the hardware and wiring tables.

**M13 acceptance | partial, recorded 2026-12-17 04:43Z.** The owner reported that independent source review, home configuration comparison and Network and Dashboard UI checks passed on M13 before M14 edits. Deployment verification (fresh seed comparison, closed-app edit, relaunch without rebuilding and unchanged hash after redeployment) and work installation acceptance remain pending. No separate Debug build result was reported. Follow the site-specific procedure above before targeting an existing installation.

**M14 implementation | 2026-12-17 04:45Z, Codex.** Incoming `dev` at `bcf8e279a6673ff1fe9f4deca5eacf667158c455`, clean scoped index. Four headers already had edits; `recordclock.h` and all six scripts were clean. This plan and the unchanged `scenejobcontroller.cpp` were untracked. Scope: M14 above only.

**Counts | physical/nonblank.** Five C++ headers 254/221 before and after. Tooling: six files 2,004/1,723 before, five 1,633/1,395 after. Deleted 16 converter helpers and its main, added none. Removing the fallback saves two lines; the RSI explanation and wrapped output add three. No QML, build, controller or asset changes. One document 838/511 before, 859/523 after for the acceptance and review record.

**Declarations and callers.** At `calibration_analysis.py:25–35,109,179,246` the renamed reader still checks format 1, allowed kinds, plan availability and unique touch numbers, returning metadata, plan and joints. Only search admits Scan. The state converter changed only at line 1. C++ changes at `sessionfiles.h:17`, `sessionrecorder.h:14`, `recordclock.h:8`, `chamferrsistream.h:21` and `probersistream.h:27` correct comments only. No changed C++ declarations, bodies, callers, result channels or ownership; no new abstractions or violations.

**Search body, static evidence.** `scenejobcontroller.cpp:140,615` supplies the motion's feed for both kinds; `sessionrecorder.cpp:214` retains the inputs. At `calibration_analysis.py:178–195` centre selection and its error still come first. With a valid centre, even a converted Calibration record with only a touch count in inputs now reaches `missing or invalid recorded search feed` before packet reading. Missing, null, nonfinite, zero and negative feeds take the same exit 1 path at :303. A recorded 1.0 mm/s or any other finite positive feed passes unchanged to the original metrics and JSON at :223,239.

**Timing and forces.** `rsi_packet_timing.py:189–206,231–238` still looks up the request at the reply's IPOC plus 4 ms and retains the same Delay test and stream-index filter. The report lists observations, reports unknown without Delay values and labels omission as hypothetical. Both pose calculations and all thresholds are unchanged. `forces_analysis.py:19,37–39` still divides Fx, Fy and Fz by 1,000,000.

**Git review.** Inspected the scoped diff and incoming untracked content. Only deletion for `python/records/convert_records.py`. No stale maintained paths, old reader calls, rejection labels or converted-feed branch in scope. Scoped `git diff --check` passed; Git reported future LF-to-CRLF conversion for `calibration_analysis.py`, which already used LF.

**M14 acceptance | partial, recorded 2026-12-17 09:13Z.** The owner reported independent source review passed before M16. Execution on actual archives remains unverified, including the Combined, Scan and missing-feed examples above. No records or installations changed.

**M16 implementation | 2026-12-17 09:22Z, Codex.** Incoming `dev` at `bcf8e279a6673ff1fe9f4deca5eacf667158c455`, clean scoped index. This plan and `src/application/scene/scenejobcontroller.cpp` were untracked. The nine controller files, hardware setup and experiment plan were clean. All other scoped documents had earlier edits. No M15 or M17 changes.

**Counts | physical/nonblank.** One C++ file 840/783 unchanged in size, no helpers added or removed. Nine KRL files 873/815 before, 960/889 after. Nine KRL helpers added, one removed (SCAN_RATE_OK). The increase covers byte checks, status handling, pose and rate checks and separate failure diagnostics. Sharing the probe loop and common file operations avoids three copies of cleanup and two command parsers. Twelve documents 3,914/2,767 before, 3,976/2,807 after. No QML, build, tooling or asset changes.

**CELL only (#176–178).** Zero-context diff and numstat for `controller/krl/R1/cell.src:55,59,63`: 3 added, 3 removed. CASE 0, 1 and 2 still call Calibration, Scan and Chamfer with the original spacing before each semicolon. CASE 3 unchanged.

**C++ declarations and bodies (#214).** `scenejobcontroller.h:126–129` retains const input references and by-value job/error results. At `scenejobcontroller.cpp:52–67,505–551` only the format comment and two header expressions changed. No new state, ownership change, output channel, four-argument signature or C++ violation. From `rsidevice.h:16`, Combined and both Scan routes now write ASCII 1 or 2 followed by CRLF (two bytes shorter); Chamfer still writes 3 and CRLF. Fixed inputs retain all bytes after row 1 and the entire Chamfer digest. Source comparison only, not generated files.

**Callers and publication.** `scenescan.cpp:290` and `scenejobcontroller.cpp:468,493–495,540–548,612–620` bind the submitted operation, exact bytes and SHA-256. At :553–597 the atomic write precedes queued installation; matching kind/ID, acceptance, installed state, source and digest precede commit. `sessionfiles.cpp:188–192,214–220,238–256` preserves six decimals and writes the supplied bytes, manifest last. `sessionrecorder.cpp:175–218` publishes the staged folder before arming. Start and probe Resume still check the live file at :386,393,732 in the job controller.

**Reader bodies and callers.** Under `controller/krl/R1/Program/RSI/`, `RSI_Probe_Calibration.src:133–223` and `RSI_Probe_Scan.src:98–212` require headers 1 and 2, ToolFrame, velocity and acceleration (mm-based writer values divided by 1000), then 1–600 or 6–600 commands. Only command pairs use the two-integer format. The common loop resets kind and touch, checks conversion, kind, final HOME and touch order before poses, then reads auxiliary before target for CIRC, target only for PTP/LIN and neither for SEARCH/HOME. Scan alone checks matching retracts, Planar transfers and two Sphere passes. `RSI_Chamfer.src:84–123` requires 3 and reads all four complete XYZABCST poses, then ToolFrame and both rates. No exit reconstruction. Failure returns before job use or RSI_CREATE, after initial HOME only for Calibration (:42–44 versus Scan :33 and Chamfer :29).

**First error and cleanup.** In UTILS, `REMOUNT_SHARE.src:6–125` distinguishes mount/open, checks digit, CR and LF separately, skips the tail on any earlier failure, accepts only CR/LF until failed fgetc with initialized MSG_NO −4, and checks one close per open. A bad second header byte, failed auxiliary pose or failed rate cannot consume another payload field or be repaired by close. `READ_FRAME.src:11–86` and `READ_POS.src:11–29` check status, principal angles from `src/trajectories/motion/rsicoordinates.h`, S/T where present and positive rates within live CP limits. `JOB_IO_STATUS.src:4–40` drops unreliable hit counts, guards MSG_NO and provides full buffer clearing. All formatting uses a separate checked status. The unchanged JOB_NOTIFY persists messages; no notification controls acceptance.

**Git and documentation.** Compared scoped tracked changes and both untracked files with incoming content. Native endings retained: plain `git diff --check` flags carriage returns on changed lines in the two CRLF, -text files RSI_Chamfer.src and READ_POS.src. Removed an extra final blank line in Scan. Scoped `git -c core.whitespace=cr-at-eol diff --check` passes. Current RSI contracts, application constraints and description, functional requirements, hardware setup, workflow checks and pending Calibration/Scan, functional and experiment instructions distinguish source from deployment. Old job formats remain in dated evidence, negative fixtures and the separate M15 document, not production readers.

**M16 acceptance | partial, recorded 2026-12-17 09:36Z.** The owner reported independent source review, the owner's Debug build of `robocrap` and launch passed on the M16 working tree before M15. WorkVisual checks, non-motion reader validation and coordinated deployment are deferred. Numeric conversion status does not establish exact payload row boundaries. The installed pair, fresh Sampling and byte/hash measurements remain unverified. Use the separate reader and deployment procedure above.

**M15 implementation | 2026-12-17 09:43Z, Codex.** Incoming `dev` at `bcf8e279a6673ff1fe9f4deca5eacf667158c455`, clean scoped index. Updated only the already modified `docs/code_context/RECORDS_FORMAT.md` (#209) and this untracked plan. Retained the incoming setup change. Removed retired formats, aliases and capture descriptions, including the timestamp job ID at incoming line 83.

**Counts | physical/nonblank.** Two documents: format reference 197/121 to 270/164, plan 888/540 to 908/551. The extra lines specify both job layouts, conditional files, route-specific columns and review evidence rather than just changing header examples. No C++, QML, build, tooling, controller, helper, asset or archive changes.

**Publication and identity.** `scenejobcontroller.cpp:505–632`, `sessionrecorder.cpp:45–55,175–225` and `sessionfiles.cpp:238–256`: one sampled job, exact bytes and SHA-256 including row 1, manifest last, rename before arming, no execution UUID. Start reuses the plan and job, not the sample folder. `probersistream.cpp:50–64,140–174` and `chamferrsistream.cpp:65–93,155–165` supply UUID prefixes and distinct plan rows. Only Chamfer hashes its plan and counts settling in stream entries.

**Readers.** Compared `probeJobBytes` at `scenejobcontroller.cpp:55–67` and `sampleChamfer` at :505–551 with the local RSI Calibration :133–223, Scan :98–212 and Chamfer :84–123 readers and shared helpers. Checked the three digit/CRLF headers, rate units, command counts, CIRC order, both Scan routes and eight Chamfer rows. Row 5 supplies PsOut XYZABCST; :106 records StagingIn joints. `calibration_analysis.py:25–35,178–195,223` checks the centre then recorded feed only for search, before packet iteration.

**Execution and failure.** Traced a successful Combined attempt through `robotprogramrun.cpp:204–215,328–355,501–524`, `sessionrecorder.cpp:252–282` and `scenejobcontroller.cpp:737–789`: terminal evidence, final capture, qualified detections, fit and result. Compared both fits in `probecalibrationfit.cpp:287–354`. A partial Scan at `scenescan.cpp:349–508` keeps joints and reconstructible observations without a successful result. Checked packet, timing and PLC headers against `sessionfiles.cpp:17–39,105–166` and Chamfer index, exit and drain requirements against the recorder.

**M15 acceptance | passed, 2026-12-17 09:43Z, Codex documentation review.** Inspected scoped status, tracked diff and untracked plan edits against incoming text. Scoped `git diff --check` passed. The prescribed search found current keys and unrelated V3d types; the extra filenames at `scenejobcontroller.cpp:642` are cleanup targets, not published files. No build, execution, job generation or deployment required for M15. M17 untouched.

**M15 acceptance | accepted, recorded 2026-12-17 09:50Z.** The owner reported that independent documentation review passed. No further M15 changes.

**M17 pre-compile handoff | 2026-12-17 09:53Z, Codex.** The project handed off for ISPSoft Offline was `C:\Users\vano8\AppData\Local\Temp\RoboCrap-terms-PLC-output\RoboCrapPLC.isp`. The edited export was `C:\Users\vano8\AppData\Local\Temp\RoboCrap-terms-PLC-source`. Neither directory existed before this step. Do not rebuild over an IDE save.

**Baseline.** Incoming `dev` at `bcf8e279a6673ff1fe9f4deca5eacf667158c455`, plan untracked, `isp/` clean. The accepted project identified at `docs/hardware_context/HARDWARE_SETUP.md:140` matched Git tree `199915dcb7bedc2a9c9e77248373853d18d0bd87` under `isp/RoboCrapPLC/`. No ISPSoft process, lock, subdirectory or extra file. The closed-project header and lossless export passed (115 source files). Saved `RoboCrapPLC.isp` SHA-256: `69129B68EAD24403616D451B59058AE29BE3A4A3B54CA7EED2915E61538C2FA3`.

**Inventory.** Of 20 tracked files, the bridge included `logfile.txt` and `RoboCrapPLC` with extensions `.isp`, `.dlhw`, `.ecam`, `.eiptag`, `.etg`, `.ex`, `.hwc`, `.ini`, `.inivals`, `.opcuatag`, `.pnt`, `.SRbitExistedInProg` and `.tag`. It omitted `RoboCrapPLC.bak` and five `RoboCrapPLC_2026-12-14-18-*.~bak` files (24, 29, 34, 39 and 44 minutes, all at second 26). All six remained in the repository at handoff.

**Declarations (#199–200).** Before editing, only `Sections/GLOBAL_VAR.txt:146–161` declared CmdStartCell at W5000.0 and CmdSfyOk at W5001.0, both BOOL FALSE. No alias, word or bit access, overlapping range or consumer in declarations, ST, LD or the six RobotHandler transitions; no actions. Remaining explicit W allocations start at W5002.0. Tx and Rx each span 16 D words from D100 and D200. Indexed register access in FB_RunReadReg, FB_RunWriteReg and FB_RunWriteRaw uses D0@E0 or D300@E0, not W. Removed only the two declaration blocks.

**Writers and readers (#171–173).** All five new names were free. Before compilation, `GLOBAL_VAR.txt:252–269` kept RequestedProgram, StartSequenceStep and StartSequenceResult as WORD at W5003, W5004 and W5005 respectively. FB_RunSetVar retains the request attribute or zero for Resume. RobotIo :14–55 keeps result and step values; :66–69 still masks program minus one with 1 and 2. Updated TR_Request and corrected the writer comment. FB_IOMonitor :39–41 and FB_RunSnapShot :17–19 send step, program and result at bytes 11–13 and 12–14 respectively. Desktop keys and archive fields unchanged.

**Calls (#174–175).** `POUOrder.txt:4,12`, both folders, definitions and ST marker agree. `TASK.txt:10–14` still schedules PCHandler, WhileDisconnected, ProbeMap, RobotIo and RobotHandler in that order. `WhileDisconnected/LocalSymbols.txt:3` and `LD-Networks.txt:15–24` bind the normally closed TCP_CONNECTED contact to the existing instance of FB_HandleDisconnected. On every disconnected scan its unchanged body clears Y2.0, Rx[0] and the green/red lamps. Only TCP_CLOSED triggers SOPEN(1,1,2) after the reset. No FB task or network change.

**Bridge and review.** Status: `native_changed=false`, `conflict=false`. Build exited 0 without REFUSED; `changed_text` matched status: six paired moves, five modified ST files and five modified Sections files. Structure, exact source re-extraction, container and CRC checks passed; `source_crc32=36ABE059`, `opaque_preserved=true`. Pre-compile output .isp SHA-256: `275C04F0C880D2FD90EE4FB6B41F021E54A550A6250735548BCFB3A025AD9A4C`. Reviewed the paired diffs; no old scoped identifiers or deleted addresses remain in the export. Scoped `git diff --check` passed and the repository PLC project stayed clean; the three current PLC references still describe that project until integration.

**Counts at handoff.** Controller source: 16 files, 828/767 to 812/753 physical/nonblank. No helpers added or removed. One document, this plan, 908/551 to 935/566 for acceptance and the separate-project handoff. No desktop, build input, tooling or repository asset changes. The 14-file output still carried previous compilation data. Offline acceptance and integration had not yet occurred.

**M17 acceptance | accepted, recorded 2026-12-17 10:56Z.** The owner inspected the separate project in ISPSoft Offline, compiled it successfully, saved it, closed it and manually integrated it into `isp/RoboCrapPLC/`. Independent review of snapshot `20261217-131203717` confirmed the three WORD renames (#171–173), `WhileDisconnected` and `FB_HandleDisconnected` (#174–175), and removal of `CmdStartCell` and `CmdSfyOk` (#199–200). PLC logic, physical I/O and communication addresses were unchanged. The internal W reallocations are recorded under Surprises & Discoveries.

**Repository verification.** Relative to the baseline, Git shows changes to `.isp`, `.inivals`, `.pnt` and `.bak` and removal of the five dated `.~bak` files. The integrated `.isp` SHA-256 is `2b1e87b0815cef0ccd3217fcaba1daca16c34b7086d771086839a7a6207f10a6`. Running `Get-FileHash -Algorithm SHA256 -LiteralPath 'isp/RoboCrapPLC/RoboCrapPLC.ini'` returned `293e48a2b610fde828c714cd37169e0d7d18969849739acf443630ed88610f76` for the restored INI, matching the owner's expected digest.

**Documentation.** Updated the disconnected-scan caller and block in `docs/code_context/AGENT_CONTRACTS.md:219` and `docs/hardware_context/HARDWARE_SETUP.md:138`, and the task name in `docs/code_context/ARCHITECTURE.md:120`. The three documents stayed at 1151/1065 physical/nonblank lines; this plan grew from 935/566 to 952/575 to distinguish the accepted project from the pre-compile handoff. No export, compilation or integration was repeated.

Keep evidence here in the living plan, not in new tracking files. At implementation time append a short entry per milestone using the following structure. The sample below describes fields, not observed results.

    Mxx implementation | UTC time, tree, IDs, files, counts by category, focused diff and residual hits
    Review | declarations, bodies, callers; file:line finding, impact, fix; Git checks
    Mxx acceptance | reviewer, UTC time, exact build/output, inputs, expected versus observed
    Remaining | unverified behavior, reason, decision or retry; pending/failed/accepted

Keep concise excerpts only. For M13 distinguish seed, fresh install, home and work; keep local endpoint and backup details local. For M16 identify both sides of the deployed pair, fixture outcomes and remaining unverified checks separately from source review. For M17 hand off the actual output location, bridge result, offline inspection, successful compile/save/close evidence, explicit authorization for that set and the integrated project comparison as distinct facts. Preserve historical acceptance evidence.

## Interfaces and Dependencies

Keep the existing targets `RoboCrapGeometry`, `RoboCrapKinematics`, `RoboCrapTrajectories`, `RoboCrapDevices`, `RoboCrap3D`, `Components`, `Styles` and `robocrap`. Preserve module names `robocrap_qml_module`, `RoboCrap.Viewport3D`, `Components` and `Styles`, both hot-reload branches, `FAST_QML_BUILD` behavior and the single-engine C++ ownership checks. Keep `DeviceRunner::invoke` dispatch unique by name, device work on its existing I/O thread and scene changes on the GUI thread. Preserve shutdown order: end playback, stop job and measurement workers, stop and join device threads, drain and join recorder writes. Do not add a dependency, adapter, fallback, controller operation or replacement state store.

Unless expressly changed, retain argument and return types, defaults, overloads, signal timing, enum values, application state, capture formats and controller logic. The specified setup snapshot, internal keys and device seed remain in scope. Remove the offline search-feed fallback in M14. M16 replaces only the `shared_data.txt` header contract and associated reader handling, not `SessionKind` values, manifest or search-profile versions, standalone measurement formats, PLC commands or live RSI fields. M17 includes the approved complete native repository project, not a PLC download. Do not change physical addresses, robot motion, unrelated APIs, existing archives or completed evidence.

Revision note — 2026-12-17, Codex: Created the planning-only baseline from the reviewed register and current worktree. Separated implementation from acceptance for each milestone so that an individual change, local installation or offline PLC result can be reviewed without implying completion of another.

Revision note — 2026-12-17, Codex, owner review: Scoped session reading, Git checks and owner Debug evidence by milestone. Excluded #119 and added #213 and #214, so M15 follows both reader changes. Made verified integration of the complete saved PLC project a separate required M17 outcome after offline acceptance and explicit authorization.

Revision note — 2026-12-17, Codex, owner decision: Extended #214 in place because the desktop and KRL must agree on one operation-only header without backward compatibility. Updated M08 byte checks, M16 I/O, deployment and reader acceptance, and M15 documentation coverage. No implementation or deployment performed.

Revision note — 2026-12-17, Codex: Recorded M01 implementation and source evidence separately so the owner can complete Debug acceptance without repeating the rename.

Revision note — 2026-12-17, Codex: Recorded the owner's M01 acceptance and M02 source evidence separately so M02 can resume at the owner Debug build.

Revision note — 2026-12-17, Codex: Recorded owner acceptance of M02 and M03 implementation and review separately so the remaining desktop checks apply only to M03.

Revision note — 2026-12-17, Codex: Recorded M03 acceptance with static evidence for both messages and M04 source review separately so only the M04 desktop checks remain pending for this handoff.

Revision note — 2026-12-17, Codex: Recorded owner acceptance of M04 and the M05 implementation and source review separately so the remaining Debug build applies only to M05.

Revision note — 2026-12-17, Codex: Recorded owner acceptance of M05 and M06 implementation and source review separately so the pending Debug build applies only to M06.

Revision note — 2026-12-17, Codex: Recorded M06 acceptance and M07 implementation and source review separately so the pending Debug build and editor checks apply only to M07.

Revision note — 2026-12-17, Codex: Corrected #201 under Q37 because CAD binding selects fields, not tool arrangement. Kept the M07 acceptance checks pending and aligned future instructions without implementing them.

Revision note — 2026-12-17, Codex: Recorded owner acceptance of corrected M07 and M08 implementation and source review separately so the pending owner build applies only to M08.

Revision note — 2026-12-17, Codex: Recorded M08 acceptance and M09 implementation and source review separately so the pending owner Debug build applies only to M09.

Revision note — 2026-12-17, Codex: Recorded M09 acceptance and M10 implementation and source review separately so the pending owner Debug build applies only to M10.

Revision note — 2026-12-17, Codex: Recorded M10 acceptance separately from M11 implementation and source review so only the M11 owner Debug build and disconnected X1.1 check remain pending for this handoff.

Revision note — 2026-12-17, Codex: Recorded M11 acceptance and M12 source evidence separately so the owner can check the three labels and six bars on the M12 Debug build without repeating the rename.

Revision note — 2026-12-17, Codex: Updated M12 to reflect the owner's correction of the Fx and Fz display limits to match the hardware table without changing label sizing.

Revision note — 2026-12-17, Codex: Recorded corrected M12 acceptance and M13 source review separately from deployment so a fresh seed cannot be mistaken for either installation's verified configuration.

Revision note — 2026-12-17, Codex: Recorded partial M13 acceptance by site and M14 implementation with static feed evidence, keeping deployment, work installation and offline acceptance distinct.

Revision note — 2026-12-17, Codex: Recorded M14 independent source review without archive execution and M16 implementation separately from owner build, offline syntax, non-motion reader checks, paired deployment and fresh publication.

Revision note — 2026-12-17, Codex: Recorded the owner's M16 passes separately from deferred controller checks and deployment. Documented and reviewed M15 against current sources without treating a record description as evidence of deployment or archive execution.

Revision note — 2026-12-17, Codex: Recorded independent M15 acceptance and the separate M17 output, baseline and bridge evidence so offline review can resume without regenerating the project or assuming compilation.

Revision note — 2026-12-17, Codex: Closed M17 on the owner's offline acceptance and manual integration, independent snapshot review and matching restored INI hash. Distinguished compiled W addresses from the bridge output and retained the open M13, M14 and M16 checks.
