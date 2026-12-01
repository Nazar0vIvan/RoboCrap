# Merge the measuring workflows into Geometry and group the workspace toolbar


Completed 2026-11-29 under `PLANS.md` and `AGENTS.md`. Paths are relative to the repository root.

## Purpose / Big Picture


An operator can import a plane and cylinder, intersect them, configure a workpiece scan, and preview its path in one Measuring / Geometry session. If the operator selects the resulting edge and switches to Machining, the chamfer editor can use that edge immediately. Calibration remains a separate measuring submode. A single toolbar above the workspace groups the available actions by purpose and scrolls horizontally on smaller windows.

## Progress


- [x] 2026-11-29 03:02 MSK. Traced the current activation, selection, scene and toolbar paths. Recorded the accepted Machining handoff and separate Refine Jobs group.
- [x] 2026-11-29. Captured M1 entry counts against the working tree, including untracked scan source and pre-existing contract edits.
- [x] 2026-11-29. M1 implemented and reviewed in source. The operator subsequently reported that M1 GUI acceptance passed.
- [x] 2026-11-29. M2 implementation and source/Git review complete. The workspace header contains the grouped toolbar. Scene row backgrounds span the scrollbar gutter.
- [x] 2026-11-29. Implemented the operator's M2 corrections to the group frames, Import Geometry arrow and menu, overflow height and Scan Path Properties.
- [x] 2026-11-29. The operator reported that M2 GUI acceptance passed after the five corrections and the Scene row gutter fix.

## Surprises & Discoveries


At M1 entry, `WorkspaceController::synchronizeCalibration()` used Rough as both the startup value and the effective submode in Machining. Its equality check skipped all notifications and selection clearing when those values matched. This preserved a Rough edge on entry to Machining. Renaming both values to Geometry would also have skipped the first scan activation and the scan deactivation on entry to Machining.

`main.cpp` calls `restorePlacement()` before QML startup. That restores the end gauge hidden. The later measuring activation reloads placement with visibility enabled. Selecting the Geometry button visually is insufficient to make a mounted workpiece available at startup.

In the assessed working tree, `SceneScan` is an untracked source file pair used by the application. Also, `src/application/scene/scenemachiningpreparation.cpp` sets `ScanCommissioned` to true, while the subsystem contract describes a closed gate. Read the current source for the actual Start and Resume conditions. Changing the commissioning setting is outside this UI change.

## Decision Log


2026-11-29, operator. Geometry replaces the two measuring submodes Rough and Precise. Rough and Precise remain object classifications. Keep Refine Jobs as its own Scene group, exactly as defined by `ScenePanel.qml`. The image guides toolbar organization only.

2026-11-29, operator. On a direct switch from Geometry to Machining, carry exactly one selected Edge or Machining Path into Machining as its input. Clear all other selections on that transition. The exception applies in that direction only. Clear selection on other changes of effective measurement state, including the return to Geometry. Re-selecting an already active mode leaves the current selection alone.

2026-11-29, plan author. Reuse the controller's remembered submode and its existing active-measurement member. Represent the latter as an optional submode: an empty value means that neither measuring backend is active. This supplies the missing third state without a new public mode, owner or independent flags. Keep the connected C++ activation signals and slots. QML uses the controller's exported enum values.

2026-11-29, plan author. Use one inline QML `SubToolBar` inside `ModeToolBar.qml`. All groups belong to that file and already share one styled button and one scrolling area. This keeps the component reusable across modes without adding a module export or resource.

2026-11-29, M1. Replace the private machining input setter helper with an ID-returning selection query so both the handoff and the existing setters use the same eligibility rule. A reset signal connected to the existing playback owner stops even a paused scan on a same-Geometry reset. The machining-only stop and the submode deactivation signals cannot cover that case without forcing a fixture reload.

2026-11-29, operator. Include full-width Scene group hover and object hover/selection in M2. Retain the existing horizontal positions of the row controls when the vertical scrollbar fades or becomes necessary.

2026-11-29, operator. Frame each group, place the import arrow beside the caption and style the popup like QxComboBox. Reserve scrollbar height only while the tools overflow. Remove the unconditional Scan Path Clearance row from Properties.

## Outcomes & Retrospective


Both milestones are complete. The operator reported GUI acceptance for M1 and the revised M2. Geometry combines import and scan preparation, with the single-edge or machining-path handoff to Machining. The accepted M2 layout includes the framed toolbar groups, styled import popup with inline arrow, scrollbar space only on overflow, full-width Scene row backgrounds and revised Scan Path Properties.

## Context and Orientation


`src/application/workspacecontroller.h` and `.cpp` own the workflow mode, the remembered measuring submode, the effective measuring state and the selected scene object IDs. `selectedObject()` returns an object only for a single selection. `selectedMachiningInputId()` supplies the selected edge or machining path ID in Machining and zero otherwise. `SceneMachining::setInputId()` loads the saved path settings or the edge's machining defaults. `setSelection()` first notifies QML so it can close or cancel the old editor before new input settings apply.

`src/application/main.cpp` connects `calibrationActiveChanged` to `SceneCalibration::setActive()` and `preciseActiveChanged` to `SceneCalibration::setPreciseActive()`. The latter deactivates the outgoing scene while it can still identify its playback, calls `SceneScan::setActive()`, and activates the incoming scene when requested. Scan deactivation invalidates pending scan generation. Selection changes reach both the viewport through `SceneModel::showSelection()` and the scan backend through `SceneScan::select()`. See `src/application/scene/scenecalibration.cpp`, `scenescan.cpp` and `scenemachining.cpp` for the receiving operations.

`src/application/qml/Main.qml` owns the two JSON file dialogs, Properties editors, status bar and toolbar action bindings. `src/application/qml/Views/Workspace/WorkflowPanel.qml` uses the controller's exported enum values. In the same folder, `ScenePanel.qml` groups objects by kind or classification, and `ModeToolBar.qml` supplies a local `Tool` built on Qt Quick Controls' `ToolButton`. A Refine Job saves the workpiece faces and points to scan. Generate Path uses that job to create a Scan Path. Dry Run plays the path in the viewport. RSI Sampling prepares the robot sensor interface data for the selected path. Start and Resume are separate physical execution requests.

## Plan of Work


### M1. Make Geometry a complete measuring submode


Expose Geometry and Calibration from `WorkspaceController::Submode`. Keep the current mode/submode properties, requests and notifications. Replace Rough in the default and reset paths with Geometry. Initialize the effective state as inactive so the first `Main.qml` reset, after the signal connections exist, activates Geometry exactly once. Inspect a repeated reset as well: return to Measuring / Geometry with empty selection, the measuring tool and stopped workspace playback, including when scan playback already owns the preview. Keep existing Stop-to-HOME behavior. Avoid toggling Calibration or reloading fixtures merely to trigger a notification.

In `synchronizeCalibration()`, derive the next effective state from the top-level mode and remembered submode. Before clearing selection, use the outgoing and incoming states to recognize the accepted Geometry-to-Machining handoff. Use the same single-object kind check as `synchronizeMachiningInput()` for eligibility. Preserve the actual selected ID, tree highlight and Properties selection throughout a valid handoff. Let the existing final machining input synchronization pass that ID to the editor. An empty, multiple, deleted or ineligible selection yields no machining input. The end-effector model selection still clears on a mode change. Leaving a measuring state always sends its deactivation, even when an edge is retained. Deliver the old state's deactivation before activating the new measuring state and before changing the end effector. Preserve the existing QML editor-cancellation notification before input settings change.

In `WorkflowPanel.qml`, show Calibration and Geometry and keep the submode row disabled in Machining. Replace duplicate workflow enum references in this file, `Main.qml` and `ModeToolBar.qml` with the registered controller values. In `Main.qml`, derive the Geometry predicate from **both** Measuring and Geometry. Use it for Refine Frame teardown, the selected Refine Job and Scan Path editor, Scene group filtering, status text and tooltip, and all scan action bindings. Leave Calibration's separate scene visibility, Delete protection, last-result Properties and run reporting in place. Close Refine Frame on leaving Geometry. Within Geometry, preserve its existing object and face picking. Close the Scan Path editor when its selected Refine Job changes or becomes ineligible. Update the obsolete “Select Measuring / Precise” message in `SceneScan::generate()`.

For this milestone the existing toolbar row can expose the import buttons and scanning actions together. The file dialogs still call `surfaceImporter.load()` for a plane and `loadCylinder()` for a cylinder. Imports select the resulting Rough object. `intersectSelected()` still requires one fitted plane and one fitted cylinder. Preserve `ScenePanel.qml`'s group model and order: Rough Geometry, Precise Geometry, Edges, Refine Jobs, Scan Paths and Machining Paths in Geometry. The mounted end gauge appears in Precise Geometry. Refine Jobs appears as a sibling group. Calibration shows only its Calibration group. Keep object classification badges, Properties labels, stored files and selection IDs intact.

With one eligible saved Refine Job selected, Generate Path opens the Scan Path editor, whose confirmation calls `App.Calibration.generateScan(jobId, group)`. With the resulting Scan Path selected, Dry Run calls `playProbePath(objectId)`, RSI Sampling calls `App.Calibration.prepareScan()` subject to `canPrepareScan`, and Start Scan calls `startScan()` subject to `canStartScan`. Preserve the existing busy, playback ownership and connection conditions. The shared Resume action requires `canResumeCalibration`, a connected RSI device and a match between the active measuring workflow and the interrupted run kind. Keep physical run progress visible across mode switches. Update only the affected startup, submode and group descriptions in `docs/code_context/AGENT_CONTRACTS.md`.

M1 is independently verifiable with the existing toolbar layout. Trace startup, both directions between Geometry and Calibration, and entry to and return from Machining with each remembered submode. Use the selection and editor scenarios under Validation and Acceptance.

### M2. Move and group the toolbar


In `Main.qml`, place `modeTools` in a full-width row between the menu bar and the existing horizontal `SplitView`. Stack the toolbar and split view vertically. Keep Workflow and Scene in the left pane, the native robot viewport in the expanding centre pane, Properties on the right, and the status bar in the footer. Keep the split handles, pane width limits and viewport's ability to resize. Keep the existing `modeTools` bindings and ID used by the footer and editors.

In `ModeToolBar.qml`, put each horizontal button row and its centred title in a single padded Frame with a transparent background, a `Metrics.w1` border in `Colors.background.dp12` and `Metrics.r4` corners. Size it to its contents. Keep the outer row in one horizontal `Flickable` with stopped bounds and reset its scroll position on mode changes. Add one scrollbar height below the titles only when content width exceeds the visible width. Keep the 60 px button height, 100 px minimum width, typography, icons and handlers. Reserve the width of both captions for Dry Run/Pause and RSI Sampling/Sampling….

Geometry's group order and contents are **Tool** (Measuring EE), **Geometry** (Import Geometry, Intersect Selected), **Path** (Refine Frame, Generate Path), **Simulation** (Dry Run/Pause, Stop), and **Execution** (RSI Sampling, Start Scan, Resume). Import Geometry opens a Plane, Cylinder, Cone menu. Bind Plane and Cylinder individually to their existing availability and request signals. Cone stays visibly disabled. Use the existing `rough.svg` for the button icon and place `arrow_dropdown.svg` immediately after its text in a centred caption row and the existing shape icons for the menu items in `resources/qrc/icons/`. Follow `src/application/qml/MenuBar/MainMenuBar.qml`'s `Popup.Window` pattern: the list must remain usable when it extends over the native `WindowContainer` in `src/application/qml/Views/Viewport3D/RobotViewport.qml`.

Calibration uses **Tool** (Measuring EE), **Path** (Generate Path), **Simulation** (Dry Run/Pause, Stop), and **Execution** (RSI Sampling, Start Calibration, Resume). Generate calls `App.Calibration.generate()` directly. Machining uses **Tool** (Spindle EE), **Path** (Generate Path, which opens the chamfer editor), **Simulation** (Dry Run/Pause, Stop), and **Execution** (RSI Sampling, Start Machining). Start Machining retains its existing disabled state. Share common button declarations across modes where the current handlers already dispatch by mode. Omit empty groups. Existing icons cover all actions.

Style the import popup and its shared menu-item delegate from `qml/Modules/Components/QxComboBox.qml`. Keep the Plane, Cylinder and Cone icons, disabled Cone and window popup. In `src/application/scene/sceneobject.cpp`, remove the unconditional Clearance description from `SceneObject::properties()` for generated Scan Paths. Keep all calculated clearance errors in their existing generation and sampling paths.

M2 is independently verifiable at the normal 1366 × 768 and minimum 960 × 600 window sizes. At minimum width, the ten Geometry buttons alone require at least 1,000 px. The operator must be able to scroll from Measuring EE through Resume while each group and its title travel together.

In `src/application/qml/Views/Workspace/ScenePanel.qml`, let the scroll viewport and group and object backgrounds use the full inner panel width. Reserve the vertical scrollbar's width plus the existing spacing inside the group and object contents. The scrollbar draws above the row background and keeps its own pointer interaction.

## Concrete Steps


Work from the repository root. At implementation entry run the following read-only commands. The last command locates active consumers, including any added since this plan was written.

    git status --short --branch
    git diff --stat
    rg -n 'WorkflowPanel\.|preciseActive|preciseScanning|synchronizeCalibration|m_activeMeasurement|setPreciseActive' src/application

Read the affected Geometry and scene, Machining and playback, QML and Viewport and CAD sections of `docs/code_context/AGENT_CONTRACTS.md`. Consult Build and modules for QML registration. Inspect the above producers, consumers and custom controls before editing. Before each logical C++ change, reread Mandatory C++ style and Mandatory code reduction in `AGENTS.md`. Capture file counts and physical/nonblank line counts before and after each milestone for its affected C++, QML, build inputs and documentation separately. Record why any new helper is necessary before adding it.

Finish M1 before M2. At milestone close review changed declarations, function bodies and callers separately. Record file/line findings, corrections, counts and any necessary growth here. From the root run `git diff --check`, `git diff -- <affected tracked paths>` and `git status --short`. Read new files in full because the ordinary diff omits them.

## Validation and Acceptance


**Source review.** Trace the first reset after the connections in `main.cpp`, a same-state reset, each effective-state transition, and the selection signal order. Confirm the old workflow enum comparisons are gone from QML and the Rough/Precise object-classification comparisons are still present. Trace each displayed tool from its availability predicate to its existing handler. Compare Geometry and Calibration Resume with the run-kind check and verify Machining cannot dispatch Start Scan. Record source findings separately from observed behavior.

**Selection and editors.** In an authorized offline GUI session, start in Geometry with no selection. Import `data/probe_points/edge_cyl_plane/XP.json` as Plane and `XC.json` from the same folder as Cylinder. Both appear under Rough Geometry. Ctrl-select the pair, intersect them and switch directly to Machining with the resulting edge selected. The same edge stays highlighted, Properties identifies it, and Generate Path opens the chamfer editor for it without reselection. Repeat with one existing Machining Path and confirm the editor loads its saved settings. Repeat with one surface, a multiple selection, a Refine Job and a Scan Path: each yields empty selection and unavailable machining generation. Returning to Geometry restores the measuring tool and clears the machining selection.

**Measuring workflows.** With mounted gauge data and a saved Refine Job, open the separate Refine Jobs group, select a job and open Generate Path. Confirm the editor produces and selects a Scan Path in Scan Paths and its Dry Run/Pause/Stop controls work with the probe preview. Changing selection during pending generation must reject the stale result. Switch away during probe playback and check the outgoing preview stops, obsolete editors close and the incoming tool is correct. Re-enter Geometry and verify import still works. Enter Calibration, confirm its single group and distinct Generate action, and return through Machining to the remembered Calibration submode. With missing scan prerequisites, import remains usable and scan readiness follows the backend. Assess Start and Resume by source and disconnected UI state unless a specific physical action is separately authorized.

**Toolbar GUI acceptance.** In Geometry, Calibration and Machining, inspect every visible group. One rounded border must enclose its buttons and the centred title. Compare Import Geometry with its neighbours: its icon stays above the caption, its arrow sits directly after the text and its button remains 60 px high. Open the menu over the viewport and compare it with a QxComboBox popup. Check the dark fill, rounded border, 8 px padding, body font and rounded primary highlight with both mouse and keyboard. Plane and Cylinder must retain their icons and open their corresponding dialogs. Cone must show its icon and remain disabled.

**Overflow GUI acceptance.** At fixed mode, widen the window until all groups fit. No scrollbar or scrollbar-height gap should appear below the group titles. Narrow it until the row overflows and drag the horizontal scrollbar from the first group to the last. All group titles and borders must remain visible above the scrollbar. Widen the window again and confirm the extra height disappears. Playback, sampling and error status updates must keep the layout steady at a fixed width.

**Scan Path Properties GUI acceptance.** Select a generated Scan Path and check for Included contacts, Probe orientation, Job ID and Job revision. The unconditional Clearance row must be absent. Selecting an already sampled Scan Path must also show its Sampled job ID.

**Scene row GUI acceptance.** At fixed panel width, hover a group, hover an unselected object, then select that object and move the pointer away. Each background must reach the inside of the right panel border, including the scrollbar gutter. Expand and collapse another group to make the vertical scrollbar appear and disappear with the same object still visible. Its icon, name, classification badge and visibility button must keep their horizontal positions. With overflow, drag the scrollbar and verify the list scrolls and the selection stays on the same object.

**Execution of checks.** An implementation request covers source review and Git checks. Configure, build, lint, launch and hardware operations follow the separate authorization rules in `AGENTS.md`. For an authorized build, identify the installed matching Qt/compiler kit and verify the source, compiler, Qt paths and build options in the selected directory's `CMakeCache.txt`. From the root use `cmake --build <verified-build-directory> --target robocrap`. For authorized application QML lint, verify the target exists in a hot-reload-off build and use `cmake --build <verified-build-directory> --target robocrap_qmllint`. Substitute the verified path and retain the build's existing configuration. For authorized GUI acceptance, start that build's robocrap executable using its matching Qt environment on an offline setup. Record the actual commands and outcomes. The visual checks require no live device connection, sampling export, Start or Resume command.

## Idempotence and Recovery


Reapplying an active mode or submode must not clear selection, repeat activation or reopen editors. Treat reset separately because it explicitly restores startup state. On a failed import, keep the existing import error dialog and allow another choice. Preserve pending-generation and pending-sampling invalidation when the operator changes selection or leaves Geometry. Keep existing prepared-job, interrupted-run and archive ownership with their backend owners. If work stops between milestones, record the actual working-tree state and pending checks in Progress. Preserve unrelated edits and untracked sources.

## Artifacts and Notes


**M1 declarations and bodies.** In `src/application/workspacecontroller.h:32` the QML enum exposes Geometry and Calibration. The optional at line 82 replaces the previous active-state field. The private query at line 75 returns the selected ID by value with zero arguments. In `src/application/workspacecontroller.cpp:51`, the empty startup state makes the first reset emit scan activation. The equality guard skips repeated activation. At line 56 the handoff can retain an ID only when the outgoing state is Geometry and the query at line 139 resolves a single live Edge or Machining Path in Machining. Otherwise selection clears. The previous backend deactivates before the next one activates. The reset signal at line 164 reaches the playback owner's existing stop at `src/application/main.cpp:131`, including when a paused scan survives QML recreation.

**M1 callers.** In `src/application/workspacecontroller.cpp:37`, QML receives the mode change before deactivation, tool selection and applying the machining input. At line 117 the selection-details notification still precedes applying new input settings. A retained ID skips deselection and still reaches the final setter at line 40. In `src/application/qml/Main.qml:488` Geometry drives the existing end-gauge and Refine Jobs filters. At line 526 Resume checks Measuring, run kind, existing resume eligibility and RSI connectivity. At line 542 Machining's Generate action uses the applied input ID. In `src/application/scene/scenescan.cpp:70` the inactive-scan diagnostic names Geometry. The classification checks and the Scene group's model were inspected in place. The changed C++ declarations, bodies and call sites introduced no output parameters, four-parameter signatures, new owners, project templates or lambdas.

**M1 counts and checks.** Counts are physical/nonblank lines against the working tree at milestone entry. Four C++ files went from 825/721 to 829/725. The four added lines cover the explicit optional include and reset signal declaration, emission and connection. One private query replaced one private helper. Three QML files went from 1,062/931 to 1,040/912. Build inputs, tooling and assets had zero delta. The subsystem contract went from 641/624 to 644/627. This plan's counts are recorded below. Source review and Git whitespace checks covered the tracked changes and the affected untracked files. Build, lint, launch and hardware operations were outside the authorization for M1.

**M2 source review.** `src/application/qml/Main.qml:449` retains the toolbar in the window header and the viewport's 400 px minimum width. `ModeToolBar.qml` sizes each frame to its button row and title, adds scrollbar height only during overflow, and uses one action delegate for the import menu. Plane and Cylinder call the original import handlers. Cone stays disabled. The other toolbar handlers and their M1 availability bindings are unchanged.

**M2 Scene review.** In `src/application/qml/Views/Workspace/ScenePanel.qml:79`, the gutter uses the vertical scrollbar's implicit width plus 4 px. The scroll viewport fills the panel inside its border. The group delegate reserves the gutter in its content padding at line 119. The object rectangle paints the entire row at line 179, and only its child layout takes the right margin at line 204. Both insets are independent of row selection and list overflow. Qt Quick Controls Basic positions its scrollbar at the scroll control's right edge.

**Initial M2 counts and checks (before the five corrections).** The three QML files went from 1,233/1,077 physical/nonblank lines to 1,270/1,110. Main lost its centre-column wrapper. The net growth supplies the titled group, dropdown, alternate-caption measurement and Scene content insets. The subsystem contract went from 644/627 to 648/631. The operator overview now names the Geometry submode and import menu at the same 128/112 lines. M2 changed no C++, build inputs, tooling or assets. The scoped diff and Git whitespace checks were reviewed. Build, lint and GUI launch were outside the implementation authorization.

**M2 correction review.** The declaration at `src/application/scene/sceneobject.h:64` still returns the property list by value. In `src/application/scene/sceneobject.cpp:107` the scan branch removes one literal row and retains the conditional sampled job. `src/application/qml/Views/Workspace/PropertiesPanel.qml:363` iterates that list without positional assumptions. These edits touch no clearance calculation or rejection path. In `ModeToolBar.qml:112` one frame encloses the row and title. The import button uses its existing indicator slot for a measured caption and arrow, and the same MenuItem delegate draws all three actions. Scrollbar policy and reserved height use the same width comparison.

**Correction counts.** One C++ file went from 341/314 to 340/313 physical/nonblank lines. One QML file went from 295/249 to 343/293. The QML growth supplies frame padding and border, caption layout and the popup and item styling absent from the Basic defaults. The contract remains 648/631. This plan went from 148/70 to 163/78. Source and Git whitespace review are complete. The operator subsequently confirmed GUI acceptance. No separate build or lint result was recorded for these corrections.

## Interfaces and Dependencies


The intentional interface change is the controller's public measuring submode values and their QML consumers. Keep the existing mode and selection request interfaces, toolbar action signals, probe generation/sampling/playback methods, Scene object classifications, and file formats. The local QML group has two inputs: a title and button children. It owns their layout only. The existing toolbar owns scrolling, Main owns action dispatch, and the C++ backends decide which paths and physical operations are available.

Revision 2026-11-29. Created the dedicated implementation plan with the approved one-way Machining selection handoff and the existing separate Refine Jobs group.

Revision 2026-11-29. Recorded M1 source completion, reset ownership, review evidence and pending GUI acceptance. ExecPlan size at M1 entry and close, in physical/nonblank lines: 125/58 and 134/63.

Revision 2026-11-29. Recorded operator acceptance of M1, added the Scene gutter criterion, and completed M2 source work. ExecPlan size at M2 entry and close, in physical/nonblank lines: 134/63 and 148/70.

Revision 2026-11-29. Updated M2 and its GUI acceptance after operator review of the toolbar and Scan Path Properties.

Revision 2026-11-29. Closed the plan after the operator confirmed M2 GUI acceptance. Updated the operator guide to describe when Start Scan is available for the selected EG22 Scan Path.
