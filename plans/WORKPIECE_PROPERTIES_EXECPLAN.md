# Show Workpiece Properties at 230–330 px and recover a missing STEP file

This ExecPlan is a living document. Maintain it in accordance with repository-root `PLANS.md`. Update Progress, Surprises & Discoveries, Decision Log and Outcomes & Retrospective at each stopping point.

## Purpose / Big Picture

An operator can inspect a measured workpiece even when its external STEP solid cannot be loaded. Properties shows the saved file path, placement and Rough or Precise qualification. If the file is missing, Browse can restore the same model from another location without locating the part again, losing its measurements or restarting RoboCrap. A rejected selection changes neither the workpiece nor installation state. A successful recovery automatically recalculates the saved Planar Scan Path when ready.

The right side of the main window has one shared width. Only Workpiece Properties receives the new field layout. The other editors must still be usable with the splitter dragged to 230 logical pixels (px).

## Progress

- [x] (2026-12-29 15:52Z) Codex inspected both repository SVGs, all six right-hand panel types, the STEP import and placement code, the state writer and automatic Planar calculation. Recorded the owner's shared-width decision. No implementation or runtime acceptance performed.
- [x] (2026-12-29 16:38Z) Codex narrowed presence checks and owner acceptance, retained static failure checks and clarified the two CAD identity cases for §2.4. Plan only.
- [x] (2026-12-29 16:50Z) M1 implementation and WP1-C01/C02 source and Git checks complete on the working tree based on `03f96e01`. Stopped before M2 as requested.
- [x] (2026-12-29 17:09Z) Owner confirmed M1 Build & Launch PASS and WP1-O01, WP1-O02 and WP1-O03 PASS for available scenarios. Unavailable conditional scenarios skipped.
- [x] (2026-12-29 17:15Z) M2 implemented; WP2-C01 and WP2-C02 PASS (source and Git) on the working tree based on `03f96e01`. Stopped before M3.
- [x] (2026-12-29 17:26Z) Owner confirmed M2 Build & Launch PASS and WP2-O01 and WP2-O02 PASS for available scenarios. Unavailable conditional scenarios skipped.
- [x] (2026-12-29 17:36Z) M3 implemented. WP3-C01, WP3-C02 and WP3-C03 PASS by source review and Git checks on the working tree based on `03f96e01`.
- [ ] M3 owner Build & Launch and WP3-O01–O03 pending.

## Surprises & Discoveries

Before M1 the sole right-hand `SplitView` child in `src/application/qml/Main.qml:748–854` used minimum 280, preferred 350 and maximum 350 px. Its children fill the same space. Changing limits on selection would move the viewport. The SVGs under `docs/ui_mockups/` are present as untracked owner files at planning time. They contain outlined text; do not regenerate or modify them.

At 230 px the original Planar margins left only 169 px for 176 px of tools and gaps, and about 22 px for spin-box digits. Properties used a clipped `TextEdit` with no horizontal scrolling; the outer ScrollView scrolls only vertically. Even a fixture radius/diameter pair can exceed the remaining 70 px.

`SceneCadPlacement::restoreOwners` reads the accepted matrix and evidence before STEP loading. Before M2, `SceneObject::properties` nevertheless returned only a message without a solid. `step().datums.error` also carries loading guidance for other callers. Do not remove the backend guard against using unavailable geometry just to hide a loading line.

`SceneCadPlacement::changedCad` removes the saved `planar` member. The startup mismatch branch calls it; a wrong Browse selection is not evidence that the accepted CAD changed. Also, `publish` currently couples writing state with making a new placement. Neither operation is correct unchanged for Browse.

M2: `changedCad` can combine a revision mismatch and a state-write failure. The STEP reader embeds the path inside some errors, not just at the end (`src/viewport/occt/stepreader.h:31–38`). A single backend string cannot identify what belongs below Z Axis.

M3: `CadMount::operator==` compares the physical owner, revision, matrix and CAD digest, not the file path. A Planar calculation already running at recovery could otherwise pass that check. Also, `OccController::removeObject` forwarded removal errors to the console only, so rollback to an absent drawing could not report a failure in the footer.

## Decision Log

**2026-12-29, owner:** Apply 230/330/330 px minimum/preferred/maximum once to the shared right-hand container. Preserve other panel designs and correct only concrete usability failures at the new minimum. These decisions and the Workpiece requirements below supersede conflicting documentation.

**2026-12-29, Codex:** Reuse the current Properties controls, the scene object's formatted values and the existing collapsible section. One layout covers both SVGs. A second panel would duplicate editing, selection and visibility handling.

**2026-12-29, Codex:** Keep Browse separate from Locate but share the existing request, import, stage, write, accept and calculation operations. Locate fits measurements and can replace a placement; recovery must keep that placement. Only the pending request needs to remember the proposed path and which accepted placement it belongs to. No second loader, digest, persisted field, migration, file copy, scan worker or new module.

**2026-12-29, owner:** Check the saved STEP when presenting Properties and handling Browse. Live detection of external deletion or restoration while the panel stays open is out of scope. Leave existing CAD watches unchanged. Keep exceptional write and stale-request cases in source review; use available offline workpieces without requiring a new Precise placement.

**2026-12-29, Codex (M1):** Share one read-only `gridRightMargin` across the two directions, paddings and skipped indices. The fixed `pickColumn` still has to hold Pick and mm/s above; shrinking it there would misalign those controls. Let the Planes row release only its own shortfall.

**2026-12-29, Codex (M1):** Move the existing unframed `ValueText` to `QxPropertiesPanel` for Properties, Locate and Chamfer. Use read-only `TextInput` for selection and horizontal scrolling: a clipped Label cannot expose the suffix and `QxTextInput` would add a frame, padding and height. No new file or module export.

**2026-12-29, Codex (M2):** Keep one transient STEP cause on the CAD owner, separate from the full unavailable reason needed for Locate and motion admission. Reusing the latter would expose loading, write or drawing errors or require parsing translated messages. Supply the native path and optional diagnostic together on the first row, leaving the five ordinary values to the existing formatter.

**2026-12-29, Codex (M2):** Share the repeated fixed-label settings in one local field type. A workpiece selection binding and value color alias let the same general fields serve both layouts; the existing value type cannot color its text through the label color. Reuse the collapsible section only for workpieces, not a second Properties form.

**2026-12-29, Codex (M2 review):** A wrapped last child changes the section's implicit height. Use a fixed end spacer as the diagnostic's anchor and count the visible text in the existing ScrollView, avoiding a second scroll area or a fixed message limit.

**2026-12-29, Codex (M3):** Replace the startup request pair with one pending STEP request carrying the original placement revision and optional candidate path; the pair cannot distinguish recovery or reject a newer placement on the same ID. Replace Candidate's unchanged flag with an action so recovery can save without creating a placement. A separate Measuring call delegates to placement because Locate requires an editor and fits measurements.

**2026-12-29, Codex (M3):** Reuse the file-presence check for a missing flag on the CAD row; an error string or a cached solid cannot decide eligibility. Capture the ID on a panel-owned native dialog because selection may change and the Locate loader is absent. Return the existing removal error to the rollback caller without changing console reporting; reuse the current pending Scan and queue rather than creating another worker.

**2026-12-29, Codex (M3 review):** Share one SceneCadOwner::stepMissing check across presentation, submission and acceptance. A false QFileInfo::exists cannot distinguish missing metadata from access denied; require the filesystem's explicit not_found result, following the distinction in scenejobcontroller.cpp:646–649.

## Outcomes & Retrospective

### M1 — 2026-12-29, working tree based on 03f96e01

**WP1-C01 — pass (source).** Expected one resizable column, usable at 230 px without changing the wide layout. `src/application/qml/Main.qml:748–854` now sets minimum/preferred/maximum to 230/330/330 instead of 280/350/350 px. Nothing resets a drag. The window minimum remains 960 × 600, the left preference 265, the viewport minimum 400 and the two handles 4 each (384–387, 685–746). At the initial 1366 px, subtracting 8 outer, 8 handles, 265 left and 330 right leaves 755 for the viewport. The following figures are logical px from source, not measurements. Panel files are under `src/application/qml/Views/Workspace/`; controls are under `qml/Modules/Components/`.

**Planar.** `PlanarScanPanel.qml:328–365,449–529` removes panel side padding; `QxCollapsibleSection.qml:46–53` takes 10 left and 12 right. At 230, four 34 px tools plus four 10 px gaps including the spacer require 176. Line 498 caps the old 39 px reservation at the space left after the row's implicit width: 208 − 176 = 32, so 169 becomes 176. At 280 and 330 the row keeps 219 and 269. The face field gets 208 − 42 label − 8 gap − 41 for gap, Pick and margin = 117 at minimum.

`PlanarScanPanel.qml:42,427,547,579` spends only width above 230 on the grid margin, up to 41 at 271. At 230, (208 − 2 left − 8 gap − 41 right) / 2 = 78.5 per cell before, 99 after. Subtract 20 + 8 for `PlanarGridIconRow.qml:9–17` and 6 + 6 + 16 for `QxSpinBox.qml:9–32,40–57`: about 22.5 becomes 43 for digits (e.g. 12.345), versus 47.5 at 280 and 72.5 at 330 unchanged. Distance text gets 99 − 28 − 12 = 59. The skipped-index field grows from 137 to 178 before borders and row padding; its clipped, vertically scrollable delegates keep the original click and Delete handling.

**Probe paths.** `ProbePathPanel.qml:24–131` and `PlanarScanPanel.qml:468–490` keep zero field minima. Planar Target, Group and feed share 208 − 82 label − 41 trailing = 85 at 230, 135 at 280 and 185 at 330. Sphere and Combined use 210/260/310 minus Search feed with 20 margin and the larger of the visible 24 Pick or mm/s with 6 gap, capped at 200 for the target column. Estimating 70 and 32 for the captions gives 82/132/182. Combined hides Group and Pick, not the units. No column change needed.

**Properties and Locate.** `QxPanel.qml:14–27` leaves 210/260/310 at 230/280/330. `PropertiesPanel.qml:21–38,74–82,105–116,218–231,360–371` and `QxHField.qml:17–31` leave 70/120/170 after the fixture's 132 label and 8 gap, enough for a 20 checkbox. Other measured labels leave at least 80. Empty, calibration, multiple, native edge, fixture and generated path branches retain their row sources. `LocatePanel.qml:61–107,157–164` leaves 181/231/281 for each path after the nominal 24 folder and 5 gap. Each plane preview cell gets (210 − 16 − 10) / 2 = 92 at minimum, versus 117/142; without the icon each gets 102.5 at minimum. Clipping alone hid parts of coordinate triples, “Datum correspondence” and long errors. The same widths now allow text selection and scrolling; the error keeps its reserved line.

**End effectors and Chamfer.** `EndEffectorPanel.qml:24–26,63–74,122–201` retains floor((210 − 3 × 15 − 2 × 8) / 3) = 49 per input, 66 at 280 and capped at 72 at 330. After padding, 37/54/60 remain. Probe and ER stay read-only, only spindle TCP edits the draft. `MachiningPanel.qml:105–205` leaves 169/219/269 for switch labels after 36 + 5 and 198/248/298 for field text after padding. Lines 119 and 166 expose clipped edge names and units such as the trailing % in “Acceleration/deceleration distance, %” without adding a line. CAD calculation still disables its fields; the duration block stays 40 high.

**Actions.** `QxButton.qml:15–47` takes the two caption widths plus 4 × 8 padding and an 8 gap. Estimating Apply/Generate/Cancel at 33/53/40 gives 113 or 133 against at least 208 now, 258 at the old minimum and 308 at 330. Disabled opacity does not affect width. Locate:164, ProbePath:132, PlanarScan:647, EndEffector:177 and Machining:194 retain left alignment; the end-effector and intersection pairs scroll with their fields, the Planar and CAD Chamfer pairs stay outside the scroll area.

**WP1-C02 — pass (source and Git).** `Main.qml:752–853` fills one Item with three loaders (Planar, Locate, Sphere/Combined) and three persistent panels (Properties, End Effector, Chamfer). Only editor state controls activation and visibility. Resizing does not unload drafts, transfer focus or change selection. The 40 px footer (482–494, 575–576) absorbs errors, loading and playback. Basic ScrollView overlays its vertical bar (up to 10 px from 6 + 2 × 2 padding), not a changing width deduction. Planar's 12 px inset clears it. Other scroll views retain vertical access with horizontal view scrolling off; check the rightmost coordinate and switch hit areas with the bar active on desktop.

Declaration and caller review: `QxPropertiesPanel.qml:9–20` owns the existing value display, now a read-only, zero-minimum TextInput with mouse selection, automatic scrolling and caret reset on assignment, not on resize. Only the existing diagnostic wraps. Type and State reuse PropertyValue. Name still commits the captured object on focus loss (`PropertiesPanel.qml:86–94,172–215`). `QxTextInput.qml:13–44` keeps file and coordinate selection. Planar's read-only margin depends on available width, not text or validation; the row uses natural tool width, not its assigned width. The 16 px spin indicators, literal pending edits, validation and plane focus guards remain intact (PlanarScan:374–414,508–511). No new signals, result/error paths, asynchronous work or ownership changes.

Reviewed `git diff`, `git status --short --untracked-files=all`, the untracked plan and both owner SVGs separately. `git diff --check` produced no diagnostics. Only the six QML files and this plan changed beyond the initial inventory. Codex did not build, lint, launch, test or operate hardware.

**M1 owner acceptance — 2026-12-29.** Build & Launch: PASS. WP1-O01, WP1-O02 and WP1-O03: PASS for available scenarios, as reported by the owner. Conditional cases lacking the required setup are skipped, not inferred passes. No separate desktop measurements or Precise-specific results were supplied.

Physical/nonblank counts before and after: Main 856/770 unchanged; PlanarScanPanel 666/626 to 667/627; QxPropertiesPanel 6/5 to 21/19; PropertiesPanel 414/360 to 376/325; LocatePanel 193/189 to 181/177; MachiningPanel 216/214 to 207/205. Six QML files total 2351/2164 to 2308/2123 (−43/−41). One shared display replaces repeated labels. C++, build inputs, tooling and assets: zero files changed by M1. Documentation: one ExecPlan, 196/110 to 225/125 (+29/+15) for the required evidence.

### M2 — 2026-12-29, working tree based on 03f96e01

**WP2-C01 — PASS (source).** Expected the same six Geometry rows and qualification with or without a solid. In `src/application/scene/`, `scenecadplacement.cpp:89–99,142–149` restores the accepted matrix, evidence and resolved path before requesting STEP. `scenemodel.cpp:408–414` publishes that owner with an empty source URL. `scenegeometry.h:139–147` and `sceneobject.h:73–76` derive Precise only from scanEvidence. Loading sets the backend error, not stepFailure.

**Rows and notification.** The former early return at `sceneobject.cpp:181–182` hid the stored data. Lines 183–201 now return the native path and message, Base, translation column 3 in mm, then columns 0, 1, 2 with the same four-decimal axis formatting (17–32). `scenecadplacement.cpp:442–481` matches the request, finds the original object and ignores a removed or already loaded target. Success publishes a copy with the import, not a new fit or saved placement (189–241). `scenemodel.cpp:467–478` replaces the shape and emits propertiesChanged. Failure updates the existing owner and emits the same notification without changing its matrix or evidence.

**Failures.** `src/viewport/occt/cadloadworker.cpp:34–40,123–140,170–180` and `stepreader.h:27–39` supply read, transfer, solid or datum errors. At presentation an absent path gives exactly “STEP file not found.”, even for cached geometry. For a present file `sceneobject.cpp:92–100,186–190` uses only the saved STEP cause: “Cannot read CAD file: <path>” becomes “Cannot read CAD file.”; an embedded path becomes “STEP file”, retaining the reader status. A confirmed revision mismatch still calls changedCad (260–267), but the Geometry message excludes any write error. A byte change during mismatch checking retains its distinct reason. Loading, successful import, drawing errors and Planar notices supply no inline text.

**Declarations, ownership and callers.** `sceneobject.h:25,37,62` retains both notification bindings. The sole setWorkpieceError caller (placement:459) supplies two input strings rather than one combined string: the backend reason and the independent STEP cause. The setter owns the update; no output parameter, new worker, persisted key or new QML API. Locate clears the copied cause when selecting another file (placement:432–434). The nonempty backend error still blocks recordStatus and Locate (288–295,333–350), Scan (`scenescan.cpp:34,105,126,242`) and Machining (`scenemachining.cpp:164–168`). The unavailable drawing guard remains at `sceneobject.cpp:292`.

**Other selections.** `sceneobject.cpp:112–134,152–182,191–220` retains edge endpoints, path and analytical rows, EG22 nominal length and original frame labels, SPH25 fit switches and fixture Points. Workpieces return before Points. `src/application/workspacecontroller.cpp:65–78,101–114,143–155` returns one object only for one ID; a native edge has no selected IDs. In `src/application/qml/Views/Workspace/PropertiesPanel.qml:21–54,274–300,347–407` only fixtures and analytical selections get point controls. Other geometry retains the flat heading and original delegate; only Scan Path reads the sampled job.

**WP2-C02 — PASS (source, not rendered).** Both 450 px SVG views show Name at x=98 and Geometry translated by −1 px at y=157. PropertiesPanel:76–91,166–177,302–328 removes panel side padding only for workpieces. General fields and the inset section each take 10 left, 80 label, 8 gap and 12 right once. Name and ordinary values get 230 − 110 = 120 or 330 − 110 = 220 px. CAD reserves 6 + 24, leaving 90 or 190. The full-width section aligns CAD at x=98 rather than shifting its left edge to x=97 with the SVG translation. No button or dialog yet.

**Height and styling.** With estimated 15–16 px lines, QxPanel header plus padding takes 35–36; add Name 24, two text lines, Visible 20, four gaps of 10 and 6 extra to reach y=155–158. QxCollapsibleSection:13–53 adds 26 and 10, putting CAD at y=191–194 (SVG 193). Roboto 13 px Medium headings and Regular text use the existing Styles. Body/header #1E1E1E/#2F2F2F, CAD #272727 with #383838 border and #A0A0A0 text, Rough #FDB050 and error #FF3A31 match the mockups. Only workpiece State switches to #509DFD for Precise (234–242).

**Review correction.** A direct wrapped child at PropertiesPanel:329 would have resized the section. Lines 112–124,330–344 now add only the visible diagnostic height to the scroll extent below a fixed spacer. Unchecking the header hides the body, including the diagnostic. Reopening the panel rereads Properties; resizing does not. QxTextInput:13–44 and QxPropertiesPanel:9–20 keep complete selectable strings and reset the caret on assignment. PropertiesPanel:93–101,179–226 retains the original edited object on focus loss; Main.qml:779–798 forwards it to scenemodel.cpp:500–514, which checks identity. Visibility uses the same live object.

**Common checks.** Reviewed tracked changes and untracked plan and SVG inputs separately; git diff --check clean. Initial M1 files, datum icons, owner mockups, unrelated prompt and image preserved. No build, lint, launch, tests or hardware access authorized or performed by Codex.

**Physical/nonblank lines.** Four C++ files: scenegeometry.h 165/153 to 166/154, sceneobject.h 118/108 unchanged, sceneobject.cpp 380/351 to 392/363, scenecadplacement.cpp 506/472 to 511/477; total 1169/1084 to 1187/1102 (+18/+18). One QML file: PropertiesPanel 376/325 to 410/354 (+34/+29). One transient cause avoids parsing combined backend messages; shared aligned fields and one axis loop offset the new CAD row, collapsible body and stable error space. No new files, build inputs, tooling or asset changes. Three documents: requirements 202/158 unchanged, contracts 832/813 to 834/815, plan 225/125 to 260/143; total 1259/1096 to 1296/1116 (+37/+20) for rules and evidence.

**M2 owner acceptance — 2026-12-29.** Build & Launch: PASS. WP2-O01 and WP2-O02: PASS for available scenarios, as reported by the owner. Conditional cases lacking prerequisites are skipped; no separate Precise result or desktop measurements were supplied.

### M3 — 2026-12-29, working tree based on 03f96e01

**WP3-C01 — PASS (source).** Expected only a missing saved file to enable Browse. In `src/application/scene/`, `scenegeometry.h:144` and `sceneobject.cpp:91–95,190–196` use explicit file-not-found status for both the message and the button. A cached solid does not hide absence; invalid contents, denied access and unknown status do not establish absence. `src/application/qml/Views/Workspace/PropertiesPanel.qml:47–55,104–110,311–341` refreshes on presentation, captures the original unsigned scene ID in a double and submits only on native dialog acceptance. Cancel makes no call. The same STEP filter as LocatePanel:49–54 serves Geometry and eligible Machining selections. The 24 px button and 6 px gap replace the reserved 30 px, leaving 90/190 px for the selectable field at 230/330. QxToolButton changes opacity, not size; the dialog is outside the repeater and the diagnostic remains below fixed rows.

**Requests and failures.** `scenemeasuring.h:47` sends the immediate QString result to setError, clearing the previous cause on successful submission. `scenecadplacement.cpp:414–418,449–485,507–515` rejects a missing owner, open Locate, owned input or present file. A nonlocal URL yields no local path; resolveSettingsPath preserves empty input and stepPath requires stp or step ignoring case. Another Browse supersedes the earlier candidate; opening Workpiece Locate drops it even if Locate is later cancelled. `src/viewport/occcontroller.cpp:107–113,593–613` queues each request and returns its import on the GUI thread. The handler consumes only the matching ID, looks up the original never-reused target and checks the captured placement revision. Selection is not consulted. The initial unavailable message at placement:146 now says “STEP not loaded” because an early Browse can supersede startup and then fail.

**Identity.** At placement:471–484 import and datum errors take precedence over a missing solid or model digest, then a different model and a reappearing original. Only a local owner copy changes. Failures reach `scenemeasuring.cpp:72,528–533` and the fixed Status Bar (`src/application/qml/Main.qml:239–253,528–534`), not setWorkpieceError, changedCad or a write. In contrast, startup:486–503 checks the current saved bytes before calling changedCad:266–273 on mismatch; EG22:275–285 keeps its own BREP check. See requirements §§2.4 and 2.9 and contracts:153,349–350,678–682.

**WP3-C02 — PASS (source).** `src/viewport/occt/cadloadworker.cpp:34–88,123–166` checks native datums and derives the model digest from STEP byte digest, OCCT version, import convention and serialized topology. Placement:189–231 rechecks ownership, UUID, revision, current bytes against fileSha256 and accepted digest against the latest section. A raw-byte failure returns before staging or rollback. Recovery inserts only file into that section's existing cad object using `src/viewport/assetpaths.cpp:25–51`. The placement, revision, evidence, roughInput, planar, UUID and all other section values are unchanged. Only Scan and Locate create a placement; unchanged Rough Apply restores the drawing. Successful startup restoration saves nothing. Reassign still checks the original import and passes the archive folder (placement:538–544; `scenescan.cpp:602–626`).

**Rollback.** Placement:232–247 stages before saving. `scenemodel.cpp:416–442` uses a separate scene-owned object with the existing ID and visibility. Lines 32–39 install the merged root only after `jsondocumentio.h:84–91` opens, writes all bytes and commits QSaveFile. On staging or write failure, model:445–466 reinstalls the accepted drawing or removes the candidate if there was none (sceneobject:298). Placement appends restoration errors to the first failure. `src/viewport/include/viewport/occcontroller.h:209` and `src/viewport/occcontroller.cpp:350–360` now return the removal diagnostic instead of losing it after logging; ordinary removals at model:171,291 still use the console. Failed cleanup remains reportable, not guaranteed successful. The request is already consumed and retryable. Only acceptance at model:469–482 replaces the existing shape, retaining name, visibility and identity and notifying Properties.

**WP3-C03 — PASS (source).** Placement:238–247 removes obsolete paths and emits placementChanged once, never workpieceLocated for recovery. `scenemodel.cpp:224–239` removes dependent Scan and native-edge paths without deleting the definition. `src/application/workspacecontroller.cpp:137–159` clears an obsolete edge on propertiesChanged. `scenemachining.cpp:431–488,510–523` checks the original path and binding. `sceneplayback.cpp:10,101–104` ends playback of a removed path. `scenejobcontroller.cpp:228–247,402–438,636–660` rechecks the original path, records a pending Sampling failure or retires the idle table; owned targets are refused before publication (model:119–132). No job is redirected.

**Automatic calculation.** `scenemeasuring.cpp:74–85,399–408,475–490` and `scenescan.cpp:20–47,58–74,119–171,340–351` queue only imported targets with definitions, keyed by scene ID. The queue waits for viewport, table, clearance, applied Combined calibration, robot preview, probe TCP and idle calculation, playback, attempt and review. Availability signals, including review/release at jobcontroller:237,247, resume the queue. Review found that `src/trajectories/include/trajectories/probetouchplan.h:69–82` omits the path from CadMount equality. Scan:45–46,150 now marks an older same-target calculation with ID zero and discards its result without cancelling the shared future or consuming the new queue entry. The accepted definition supplies contacts, group and feed. Only success publishes; model:268–300 skips the editor write and Scan:165–171 skips selection. Planar failure emits its own notice, retaining the repair. No Sampling or Start call.

**Separate declaration, body and caller review.** Placement header:22,39–43,55–65 stores request values, not a borrowed object or JSON snapshot. The zero-input presence method returns bool, the two-input admission returns QString, completion takes a consumed request and a const import, and removal returns QString for one ID. No new four-parameter function or output channel. The existing worker, object notification, rollback and queue avoid a second loader, persisted field, status API or scheduler. Git status, tracked diff and untracked plan and mockups inspected separately; git diff --check clean. Pre-existing unrelated edits preserved. No Codex build, lint, launch, test, simulation or hardware activity authorized or performed. WP3-O01–O03 remain pending, including actual rendering, byte comparisons, restart and deferred calculation.

**Physical/nonblank lines.** Nine C++ files: scenecadplacement.cpp 511/477 to 545/510, .h 66/60 to 73/67; scenemeasuring.h 150/144 to 151/145; scenegeometry.h 166/154 to 167/155; sceneobject.cpp 392/363 to 398/369; scenemodel.cpp 514/466 to 516/468; scenescan.cpp 638/600 to 641/603; occcontroller.cpp 645/583 to 648/586, .h 306/273 unchanged. Total 3388/3120 to 3445/3176 (+57/+56). One QML file: PropertiesPanel 410/354 to 433/376 (+23/+22). Growth covers admission, pending identity, rollback feedback, stale result rejection and the dialog and button. Reusing Locate unchanged would refit the workpiece; omitting the new checks could publish obsolete motion or silently lose cleanup errors. No new files, build inputs, tooling or asset changes.

**Documentation.** Three documents: requirements 202/158 to 203/159, contracts 834/815 to 837/818, plan 260/143 to 295/161; total 1296/1116 to 1335/1138 (+39/+22) for the updated constraints and evidence.

## Context and Orientation

Run commands in PowerShell from the repository root. Read `AGENTS.md` and the Viewport and CAD, Geometry and scene, Machining and playback, and QML sections of `docs/code_context/AGENT_CONTRACTS.md` for the affected interfaces. Check Build and modules for any module or resource work. Preserve existing unrelated edits, including the three datum-plane icons. No Git staging, commit, reset, stash or branch changes without an explicit request.

`src/application/qml/Main.qml` chooses between Properties, Locate, Planar Scan, Sphere/Combined probe paths, end effectors and Chamfer. Their QML files live in `src/application/qml/Views/Workspace/`. The base types in `qml/Modules/Components/` are `QxPropertiesPanel.qml` and `QxPanel.qml`; the latter supplies a header and a padded column. `QxHField.qml` separates a fixed label and its control by 8 px. `QxCollapsibleSection.qml` already provides a 26 px checkable header, chevron and an initially expanded, inset body. Inspect those definitions and the controls used by each changed row before editing.

`src/application/scene/scenegeometry.h` defines `SceneCadOwner`, the accepted physical object with its resolved path, placement record, transform matrix and imported solid. The matrix expresses the workpiece frame in the robot Base frame. The saved physical identifier (UUID) survives relocation; a scene ID identifies one live object; a placement revision distinguishes successive placements in this process. Accepted `placement.scanEvidence` means Precise, otherwise Rough. Neither the file name nor successful import establishes qualification.

`src/application/scene/scenecadplacement.cpp` restores the single `workpiece` section. `src/application/scene/scenemodel.cpp` owns the current JSON, scene objects and staged drawings. A staged drawing is a proposed replacement that can be undone before the object changes. `src/application/scene/scenemeasuring.cpp` connects placement errors to the Status Bar and accepted placements to `src/application/scene/scenescan.cpp`. A saved `workpiece.planar` is the input definition (three indexed faces, counts, paddings, exclusions, group and search feed), not the generated motion.

## Plan of Work

### M1 — Set one stable right-hand width and keep every editor usable

In `src/application/qml/Main.qml` set the right-hand container's `SplitView.minimumWidth` to 230, `SplitView.preferredWidth` to 330 and `SplitView.maximumWidth` to 330. Use constants, not bindings to selection, editor, status text or loading. Keep the left side, viewport minimum, window limits and normal splitter behavior. A user drag may change width; switching panels must not. Do not force the preferred width back after a drag.

Inspect the following files in `src/application/qml/Views/Workspace/`: `PropertiesPanel.qml`, `LocatePanel.qml`, `PlanarScanPanel.qml`, `PlanarGridIconRow.qml`, `ProbePathPanel.qml`, `EndEffectorPanel.qml` and `MachiningPanel.qml`. Account for margins, implicit minima, fixed controls, scrollbars, long text and enabled/disabled states. Check `qml/Modules/Components/QxButton.qml` (ActionRow), `QxSpinBox.qml`, `QxToolButton.qml` and `QxTextInput.qml`. A clipped but selectable, scrollable value is acceptable; obscured actions, unusable editors or ambiguous controls are not.

Correct only demonstrated constraints. For the Planes row, first release the few missing pixels from its local trailing reservation, retaining button sizes. If number entry is unusable, let the two-column grid use spare trailing space at narrow widths before considering any larger change. Preserve wide layout, numeric limits, units, labels, actions, fonts and other panels' field order. Avoid a new compact panel variant. Run the M1 source and Git commands below and record the coverage by panel.

**WP1-C01 (Codex):** Trace the six children from the shared container. Show the three limits, absence of state-dependent changes and before/after width calculations for the Planes row, grid spin boxes, fixture values, feed/Pick row, coordinate fields and action pairs. Document any local corrections by file and line. For example, with 210 px available the end-effector formula gives floor((210 − 61) / 3) = 49 px per field.

**WP1-C02 (Codex):** Review the changed QML against its base types and callers, including hidden loaders, focus, clipping and scroll access. Record the common checks below. If desktop validation is authorized, repeat the owner scenarios at 230 and 330 px and record actual results independently; static arithmetic alone is not a GUI pass.

**WP1-O01 (owner):** In a sufficiently wide offline window, confirm the initial 330 px width. Drag to both limits and to 280 px. At 230 px switch selection, workspace and editor, trigger a field error and clear it. Neither the splitter nor viewport moves. Inspect empty, multiple, fixture, native-edge and generated-path Properties. Use Geometry for Rough native-edge inspection and a Scan Path for generated-path Properties. Only inspect a native edge or its path in Machining if a Precise workpiece is available. Rename an object, toggle visibility and copy a clipped value.

**WP1-O02 (owner):** At 230 px open Locate Workpiece, EG22 and SPH25. Reach each file chooser and cancel it. Check preview values and Apply/Cancel. Open Planar with a valid target; use target and face Pick, all three plane buttons, the eye, group, feed, counts, distances, four paddings and Instances to Skip. Edit a count and a three-decimal padding, use the arrows, scroll to the last row and cancel. Check Sphere and Combined target/feed rows and Generate/Cancel. No overlapping icons, inaccessible text, displaced buttons or lost edits on resizing.

**WP1-O03 (owner):** At 230 px open Probe and Spindle end effectors. Inspect all coordinate columns, select/copy a read-only coordinate, edit a spindle TCP coordinate and cancel. Open Chamfer for an analytical intersection. **Only if a Precise workpiece is available**, also open Chamfer for an eligible native edge. Reach the applicable switches, fields and actions, including by scrolling. Cancel and widen to 330 px. Confirm the original panel structures and normal spacing remain usable.

### M2 — Show the saved geometry regardless of STEP availability

In `src/application/scene/sceneobject.cpp` replace the workpiece-only early return in `SceneObject::properties()`. Reuse the current four-decimal formatting of translation in millimetres and the three rotation columns. Keep EG22 labels and fixture-only rows unchanged. Present the resolved path with native separators, not a file URL. Supply it as a distinct row with a `cadFile` key in the existing list, not the immutable general `sourceUrl`. This avoids a new path property and matching translated labels. Keep full underlying strings. Do not query the solid for the frame or invent fallback coordinates.

In `src/application/qml/Views/Workspace/PropertiesPanel.qml` distinguish a single selected `SceneObject.Workpiece` from fixtures, CAD-edge rows and other selections. Reuse Name editing, Type (STEP workpiece), State and Visible. Set the workpiece label width to 80 px. Color only its State with `Colors.secondary.base` for Rough and `Colors.primary.base` for Precise. Reuse the existing property value delegate for Frame (Base), Origin • mm, X Axis, Y Axis and Z Axis. Keep other selections' Geometry heading and delegates unchanged. Avoid duplicating a second general form. Where useful extract the repeated aligned field settings locally rather than adding another module.

Match `docs/ui_mockups/Properties Panel - Blank - 230.svg` and `docs/ui_mockups/Properties Panel - Blank - 330.svg`. The top rows have a 10 px left inset, 8 px label gap and 12 px right inset. Name is 120 or 220 px wide and 24 px high. The Visible checkbox is 20 px. Geometry spans the full width beginning at about y = 157 px; remove double panel/body insets for this case. Put the read-only, selectable CAD field first, at about y = 193 px, 90 or 190 px wide, leaving 6 px and 24 px for M3's folder button. Do not expose a working-looking button without its action. The values grow by the same amount as the panel between the two widths. Use the SVGs' 450 px height as a comparison view, not a fixed height.

Show only a current saved STEP failure under Z Axis in full-width plain text using `Colors.maxColor`. Use “STEP file not found.” for an absent file. Remove the path from this diagnostic even if a lower-level error already included it. Keep loading, success, Browse rejection, state-write and Planar messages out of this row. Separate presentation from the nonempty loading/unavailable reason needed by `recordStatus` and Locate in `src/application/scene/scenecadplacement.cpp`; do not infer state by parsing translated messages. Keep wrapping inside the scrollable body below the fixed rows. Only an explicit Geometry toggle collapses the section, including the diagnostic.

Update the affected rules in `docs/ROBOCRAP_FUNCTIONAL_REQUIREMENTS.md` §§2.8, 4.4, 8.3 and 8.7 and the QML diagnostic rule in `docs/code_context/AGENT_CONTRACTS.md`. Describe the shared width separately from the workpiece-only layout. Run the M2 and common checks.

**WP2-C01 (Codex):** Trace restore before import, successful import, missing file, unreadable/invalid STEP and changed revision through the stored matrix and `propertiesChanged`. Verify the same frame and qualification, no loading text under Z, no duplicate path, no change to motion admission and no workpiece point controls. Check the original EG22, SPH25, CAD-edge and non-CAD branches by file and line.

**WP2-C02 (Codex):** Compare both SVGs against the layout arithmetic, fonts, colors and column positions, including collapsed, expanded and long-error states. Verify selection changes commit Name to its original object, read-only text starts at the beginning, and only the deliberate toggle changes section height. Record common checks and any unverified rendering.

**WP2-O01 (owner):** Compare a Rough workpiece at 230 and 330 px with the corresponding SVGs. Confirm actual Name, Type, orange Rough State, Visible, path, Base, origin and axes; examples in the SVGs are not defaults. Rename, toggle Visible, copy the complete clipped path and origin, and collapse/reopen Geometry. **Only if a Precise workpiece is available**, confirm its blue Precise State and unchanged layout. In M2 the Browse position is reserved; confirm the complete row in M3.

**WP2-O02 (owner):** Compare the same offline placement with the file present and absent across launches. The missing solid does not remove any fields or change qualification. Only the absent case shows the red missing-file sentence, without its path. Try an existing invalid STEP in a disposable copy. The cause replaces the sentence without shifting other controls. Verify fixtures and ordinary Properties retain their former layout.

### M3 — Recover only the path and recalculate from the saved definition

Add the folder `QxToolButton` using `Icons.folder` beside the read-only path in `PropertiesPanel.qml`. Use the STEP filter in `src/application/qml/Views/Workspace/LocatePanel.qml` for a native file dialog. Keep the dialog outside disposable row delegates and capture the workpiece ID when opening. Cancel does nothing. Forward the accepted local URL and original ID through the existing Measuring singleton. Support workpiece inspection in Geometry and Machining; do not route through the Geometry-only Locate editor. Preserve operation ownership checks. Disable repeat submission while pending or supersede the earlier request by request ID.

**Browse eligibility.** Check the resolved saved path in C++ when showing Workpiece Properties and before accepting a Browse request. Use the existing model notification to refresh the row after recovery. Only a missing saved file permits Browse; a present but unreadable, invalid or mismatching file does not. Do not infer absence from a null solid or error text. Keep the path copyable. No polling, activation hook or watcher extension is needed.

**Import and rejection.** In `src/application/scene/scenecadplacement.h` and `src/application/scene/scenecadplacement.cpp` reuse the pending startup request tracking and `onStepLoaded`. Distinguish a Browse request by its pending candidate path, not by whether the path differs. Check the local .stp/.step suffix case-insensitively and use `resolveSettingsPath`, `SceneModel::requestStep` and the existing queued worker. Retain the original scene ID and placement revision, not a borrowed object pointer or a copied JSON root. Ignore stale completions after deletion, replacement, another request or a conflicting Locate operation. A later selection alone must not redirect the result. Do not overwrite or roll back an unrelated staged Locate preview.

For a matching completion require a successful import including native datums and a nonempty `imported.datums.modelSha256` equal to the accepted `workpiece.cad.modelSha256`. Compare against the current owner, original placement and saved identity, not the filename. In `src/viewport/occt/cadloadworker.cpp` this digest covers the STEP byte digest, Open CASCADE (OCCT) version, import convention and serialized native topology. The raw `imported.fileSha256` is separate. Reuse the existing live file digest comparison in `publish` to reject a change during import. Do not save the raw digest. Check import errors before mismatch; an import result can have a source handle even on failure.

For Browse failures use the existing Measuring error channel in `src/application/scene/scenemeasuring.h` and `src/application/scene/scenemeasuring.cpp`, displayed by `Main.qml`. Report the actual cause, distinguishing import, identity mismatch, file changed during import, drawing and save errors. Clear obsolete recovery errors on retry/success. Do not call `changedCad`, `setWorkpieceError`, Locate Apply or any state writer for a rejected import. Preserve the existing startup policy for a confirmed change at the saved path. On reopening Properties, file presence, not a cached solid, determines Browse eligibility.

**Acceptance.** Copy the current accepted owner, substitute only its runtime model path and import, and reuse `SceneCadPlacement::publish`. Keep the existing new-placement condition (Scan or rough input) separate from the path-only write. For recovery take the latest workpiece section, change only its nested `cad.file` using `encodeSettingsPath` from `src/viewport/assetpaths.cpp`, and leave every other JSON value intact. Do not call `nextPlacementRecord`, increment the revision, refit, clear the grid or emit `workpieceLocated` as a new Locate. Retain the name, visibility, UUID, scene ID, placement, evidence and Rough inputs.

Use `SceneModel::stagePlacement` before `commitSections`. The latter uses `QSaveFile` in `src/application/scene/jsondocumentio.h` and installs the new root only after a successful write. On failure restore the previous drawing, including no drawing if unavailable, and report any rollback error. Only after success call `acceptStagedPlacement` and emit the existing `placementChanged` once. Preserve invalidation of motions bound to obsolete paths; never redirect an old native edge, active job or prepared stream to new CAD.

**Automatic calculation.** Use `SceneScan::placementChanged`, `queuePlanar`, `recalculateNext` and `finishGeneration` unchanged wherever possible. The accepted import and a saved definition are needed to queue. Viewport, table and clearance inputs, applied Combined calibration, robot preview, probe tool-centre-point (TCP) frame and idle calculation/playback/review gates determine readiness. Existing availability notifications resume deferred work. Publish only successful motion through the saved-definition branch of `SceneModel::publishScanPath`, with no second save, forced selection, Sampling or Start. If calculation fails, retain the recovered CAD and definition and show the separate Planar notice. No definition means no invented path.

Update `docs/ROBOCRAP_FUNCTIONAL_REQUIREMENTS.md` §§2.4 and 2.9 together. In §2.4 distinguish a **confirmed CAD identity change at the saved path** from an **unaccepted Browse candidate**. For a confirmed change retain the existing Status Bar error, removal of the affected owner's `planar` definition and requirement for a new Locate and Scan to restore Precise status. Preserve EG22 behavior. An absent file is not a confirmed change. A Browse import failure or identity mismatch reports the cause in the Status Bar only; it changes neither the workpiece nor any JSON value, including `workpiece.planar`, and does not require a new Locate or Scan.

In §2.9 replace the restart-only/no-relink rule with missing-file Browse, path-only recovery and automatic recalculation when ready. Align only the affected STEP identity, restoration and status rules in `docs/code_context/AGENT_CONTRACTS.md`. The proposed format in `docs/code_context/APPLICATION_STATE_FORMAT.md` is explicitly not implemented; do not adopt its alternate field names. Run M3 and common checks.

**WP3-C01 (Codex, static):** Trace missing versus present-but-invalid eligibility, cancel, repeated Browse, an intervening Locate and an owned target. Follow a delayed completion across selection change, deletion or replacement: only the original, still-current owner can receive it. Cite the file and line where a failed or mismatching candidate reports its cause without reaching `changedCad`, a state write or any workpiece mutation. Contrast the confirmed saved-path mismatch branch with §2.4.

**WP3-C02 (Codex, static):** Trace the raw byte recheck, native identity and stage/write/rollback/accept order. Verify only `workpiece.cad.file` changes on success. On failed staging or state replacement, check that the accepted object and JSON remain unchanged, the old drawing or absence of one is restored, and retry remains possible. Trace separate reporting if rollback itself fails. Confirm startup, Locate and Reassign keep their former semantics. Review declarations, bodies, callers and counts using the common checks.

**WP3-C03 (Codex):** Trace the single accepted notification, queue and deferred wake-up, job/edge invalidation and saved-definition publication. Confirm no second state write, motion request, selection theft or stale error. Record any cases not observed at runtime as pending rather than simulated.

**WP3-O01 (owner):** Compare the completed CAD row with both SVGs. Browse is disabled for an existing valid or invalid file. With the saved file missing, cancel Browse, select an invalid STEP, then a different valid single solid. Expect no effect on cancel and distinct Status Bar causes on failure. After each rejection compare the state file byte-for-byte with the pre-attempt snapshot; the original path, missing diagnostic, selection, placement and scene remain unchanged. Retry without reopening Properties.

**WP3-O02 (owner):** Select an identical copy under a different name or directory. Without restarting, confirm the new path, disabled button, cleared error, same object and placement, and restored drawing respecting Visible. Compare parsed JSON: only `workpiece.cad.file` differs. With a known valid definition and ready setup, exactly one automatic Planar path appears, with no selection change or second JSON change. Reopen its editor to compare all faces, group, feed, counts, paddings and exclusions. Restart once to check persistence, not to make recovery work.

**WP3-O03 (owner):** Recover from a copy with no saved Planar definition. Confirm that CAD returns without creating a path. If recovery with a saved definition occurs while the robot preview is still loading, confirm calculation starts when the preview and other prerequisites are ready, without another Browse or Generate. Use the WP3-O02 run for this observation if possible; do not force a delay.

## Concrete Steps

Start in the repository root. Read the actual files and their callers before each milestone. These source-inspection commands are independent of any build:

    git status --short --untracked-files=all
    git diff --stat
    Get-ChildItem -LiteralPath docs/ui_mockups -Filter 'Properties Panel - Blank - *.svg'
    rg -n 'SplitView\.|Panel \{|pickColumn|uniformCell|inputWidth|ActionRow' src/application/qml/Main.qml src/application/qml/Views/Workspace
    rg -n 'labelColumnWidth|propertyRows|Geometry|Workpiece|propertiesChanged|setWorkpieceError' src/application/qml/Views/Workspace/PropertiesPanel.qml src/application/scene/sceneobject.cpp src/application/scene/sceneobject.h
    rg -n 'requestStep|finishRestore|changedCad|commitSections|stagePlacement|placementChanged|queuePlanar|recalculateNext|updateCadWatches|modelSha256|fileSha256' src/application/scene src/viewport

Use the first three commands for orientation, then the respective search for M1, M2 or M3. Before and after each implementation step count physical and nonblank lines for each affected file, including declarations, callers and added/deleted files. For example, replace the example path with each affected path:

    $lines = @(Get-Content -LiteralPath 'src/application/qml/Main.qml')
    $lines.Count
    ($lines | Where-Object { $_ -match '\S' } | Measure-Object).Count

Report per-step file counts, totals and deltas separately for C++, QML, build inputs, tooling and documentation/assets. Explain necessary growth against the smaller alternative, not in terms of execution time. Before adding any helper, class or field record its requirement and failed reuse alternative in at most three sentences in this plan. Reuse, simplify, extract genuine repetition, then add ownership only if needed. No C++ lambdas, project templates, output parameters, new throws or project test targets. Use return values and methods for another object's private state. Prefer zero to two parameters, never more than four; justify four by recording why three or fewer cannot work. After implementation review changed declarations, bodies and callers separately for signatures, result/error channels, ownership, stale requests and abstractions. Record file/line findings and corrections, not just a pass label.

At each milestone inspect the actual diff and every untracked file in scope separately. Expected: only intended changes over the starting inventory, no whitespace diagnostics. Do not repair unrelated owner edits.

    git diff
    git diff --check
    git status --short --untracked-files=all
    Get-Content -Raw -LiteralPath plans/WORKPIECE_PROPERTIES_EXECPLAN.md

## Validation and Acceptance

The WP1, WP2 and WP3 IDs above identify Codex source checks (C) and owner desktop checks (O). Record date, revision, inputs, expected versus actual result, evidence and pass/fail/pending in Progress or Outcomes. Mark unavailable conditional portions as skipped with the reason, not failed or passed. Do not obtain a Precise placement solely for these checks. Reuse observations across IDs. Source review cannot certify rendered layout or installed recovery. Owner checks are not a new approval gate between code milestones.

No build, lint, launch, test, auxiliary verification code or environment creation is authorized by this plan. Codex stops after source review and Git checks unless the specific operation is explicitly authorized. Owner scenarios are offline, not physical procedures. No live PLC, force sensor or robot interface connections, outputs, bias, Sampling or motion. Use an isolated desktop installation with no access to cell equipment or production job files. `src/application/main.cpp` starts device runners; copying the executable alone does not isolate settings.

For an authorized build, discover the installed Windows 64-bit MinGW Qt 6.8 or newer kit matching the bundled OCCT 8.0.0 SDK. In its configured PowerShell environment, with Qt, MinGW, CMake and Ninja on PATH, use a fresh, dedicated directory. For an existing directory first check `CMAKE_HOME_DIRECTORY`, compiler, Qt, settings/records paths and build flags in its `CMakeCache.txt`; do not repurpose another installation. The following is one concrete single-configuration example, not commands to run during planning:

    Get-Command cmake, ninja, g++, qmake
    qmake -query QT_VERSION
    $qt = qmake -query QT_INSTALL_PREFIX
    $offline = Join-Path (Get-Location) 'build/workpiece-offline'
    cmake -S . -B "$offline" -G Ninja "-DCMAKE_PREFIX_PATH=$qt" -DCMAKE_BUILD_TYPE=Release -DUSE_HOT_RELOAD=OFF -DFAST_QML_BUILD=OFF "-DROBOCRAP_SETTINGS_DIR=$offline/settings" "-DROBOCRAP_RECORDS_DIR=$offline/records"
    cmake --build "$offline" --target robocrap
    cmake --build "$offline" --target help | Select-String 'qmllint'
    cmake --build "$offline" --target robocrap_qmllint

Build only when authorized; lint only when separately authorized and the target exists. Use `all_qmllint` if multiple QML modules change. Expect configuration and the owning application target to finish without new errors. There is no project test harness for these scenarios. For an existing offline installation use its matching executable and provisioned settings instead of reconfiguring it.

Before launch provision a disposable copy of a known working current-format `application_state.json` in the configured settings directory, with its referenced offline assets. Do not use the installation's originals for changes. Preserve a baseline per case. A Rough workpiece suffices for STEP recovery and Planar checks. Use a known working Planar definition and applied calibration for WP3-O02 and a copy without `workpiece.planar` for WP3-O03. Use an existing Precise example only for the conditional checks. Retain the matching STEP bytes in a second folder, a different importable workpiece and an invalid STEP. Point the disposable saved path at the controlled test location before taking the baseline. For Browse cases start with the saved file missing. Do not move an original referenced through an absolute path, `@source/` or `@cad/`. Use the same import build as the saved model. Launch only on the isolated installation:

    & "$offline/robocrap.exe"

Check for a loaded main window, not an invalid-installation-state dialog. Use Measuring / Geometry for a workpiece; use Calibration for fixtures and Combined, Machining for compatible native edges and Chamfer. Use the screenshot scale in logical pixels; record display scaling and compare both panel boundaries to the SVGs. Compare rejection snapshots using a binary file comparison and successful snapshots with a JSON-aware comparison ignoring object order and whitespace, not numeric changes. Never edit the open application's state externally to simulate a prerequisite.

## Idempotence and Recovery

Cancel and any failed candidate leave the old file reference available for retry. A successful recovery disables Browse while the new file exists. Restore a fresh disposable baseline with the application closed before repeating any case. If restoration of a drawing itself fails, report that separate cause and do not claim the drawing was restored. A subsequent Planar failure does not undo a successful path repair. Fix introduced failures before closing their IDs. Keep blocked or unobserved checks pending without altering production data.

## Artifacts and Notes

The only planning artifact is `plans/WORKPIECE_PROPERTIES_EXECPLAN.md`. At creation, `git status --short` already showed modified `resources/deploy/icons/xplane.svg`, `yplane.svg`, `zplane.svg` and both untracked mockups. Preserve them. Example evidence expected after implementation, not observed results:

    WP3-O01  different valid STEP: Status Bar reports model mismatch; state bytes identical
    WP3-O02  changed JSON member: workpiece.cad.file; one automatically generated Planar path
    git diff --check  [no output]

## Interfaces and Dependencies

Keep the existing QML module names, C++17, Qt minimum, OCCT importer and state format. No new dependency or build target. Reuse the Properties row model and `propertiesChanged` for display data. For M3 expose one `Q_INVOKABLE` operation on `SceneMeasuring`, `void recoverWorkpieceCad(quint32 target, const QUrl& url)`, delegating to `SceneCadPlacement` with the same two inputs. Use the existing error signal or return an immediate rejection string to Measuring; queued import completion already uses `stepLoaded(quint64, const RoboCrap3D::StepImport&)`. Keep `selectWorkpieceCad` for Locate. Reuse `Candidate`, `publish`, `SceneModel::commitSections` and `placementChanged(quint32)` rather than exposing state writes or scan scheduling to QML. Any refined interface choice must preserve the observable behavior and be recorded with its callers.

Revision note — 2026-12-29, Codex: Created the initial plan to separate shared sizing, workpiece presentation and path-only recovery, with individually identified source and desktop acceptance checks. No implementation started.

Revision note — 2026-12-29, Codex: Limited file-presence checks to presentation and Browse, reduced owner scenarios and made Precise-only coverage conditional. Kept failure handling in static review and added §2.4 to prevent a rejected candidate from invalidating accepted CAD data.

Revision note — 2026-12-29, Codex: Recorded M1 width, local margin and clipped-text fixes with source calculations and separate pending desktop acceptance. Stopped before M2 at the owner's request.

Revision note — 2026-12-29, Codex: Recorded M1 owner acceptance for available scenarios and M2 source and Git evidence. Kept desktop acceptance separate and deferred Browse to M3 as requested.

Revision note — 2026-12-29, Codex: Recorded M2 owner acceptance and M3 implementation and source checks, including explicit missing-file status, drawing cleanup errors and pending Planar invalidation. M3 desktop results remain separate.
