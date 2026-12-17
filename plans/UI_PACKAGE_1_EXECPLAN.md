# Apply shared QML styles without moving controls

Maintain this ExecPlan under PLANS.md. It covers only UI-13–15 and UI-19–20 in docs/UI_REQUIREMENTS.md.

## Purpose / Big Picture

Operators should see compact action pairs, the beginning of a long path, and stable controls when preview data, errors, playback and connection states change. A clipped value means only the part outside its allotted rectangle is hidden; copying must still use the full string.

## Progress

- [x] 2026-12-16 15:29Z: Inspect shared controls, callers, Planar reference, device data flow and layout constraints; record initial source counts.
- [x] 2026-12-16 15:35Z: Apply shared dimensions, state colors and action arrangement.
- [x] 2026-12-16 15:39Z: Reconcile overflow and fixed layout regions in the affected views and documents.
- [x] 2026-12-16 15:40Z: Review declarations, bindings and callers; check Git changes and record final counts.
- [ ] Runtime acceptance remains separate and pending.

## Surprises & Discoveries

The incoming working tree already supplies Roboto 14 in qml/Modules/Styles/Fonts.qml and an untracked docs/UI_REQUIREMENTS.md. Locate Workpiece originally stripped the directory. Settings already derives both fixed dimensions from Network and its table. Qt Basic ItemDelegate uses an internal icon/text label, so long dynamic delegate captions need explicit clipped text.

## Decision Log

2026-12-16, Codex: Share the Planar row through an inline layout in QxButton.qml. The existing button controls its own padding and state, not the gap or side margins between siblings. Keep action handlers at their existing call sites and center only modal pairs. Use the existing read-only text control to position new paths once, not a permanent cursor binding.

## Context and Orientation

The shared controls live in qml/Modules/Components. Under src/application/qml, Main.qml owns the split workspace, status bar and Settings window. Views/Workspace/PlanarScanPanel.qml is the Planar reference. ProbePathPanel.qml supplies the shared Search feed fields. Views/Network/ConnectionsTable.qml selects rows outside action bounds and resolves a validated profile per row. Do not edit device calls, geometry, accepted data, validation or availability.

## Plan of Work

Milestone 1: In QxButton, QxTextInput, QxSpinBox and QxComboBox set the agreed font, spacing and padding. Use the shared row for Locate, Scan, machining, End Effector and result actions. Verify the 8 px gap and side margins, left or centered alignment, and unchanged action conditions at each use.

Milestone 2: Remove automatic fitting, elision and ordinary wrapping at affected consumers. Keep selectable values, the full-width STEP diagnostic, a fixed scrolling result error area and fixed confirmation lines. Inspect fixed Network columns, status regions and dynamic captions. Update only the affected requirements in docs/ROBOCRAP_FUNCTIONAL_REQUIREMENTS.md, docs/code_context/AGENT_CONTRACTS.md and the package status in docs/UI_REQUIREMENTS.md.

## Concrete Steps

From the repository root inspect git status --short, git diff and git diff --check. Read untracked documents directly. For each changed path count Get-Content lines and lines matching \S before and after. Review layout constraints separately from signal and property bindings.

## Validation and Acceptance

The authorized checks are source review, counts and Git checks only. For later authorized desktop acceptance, open Locate SPH25 and EG22, choose a long file path, select and copy it, then check Apply and Cancel states against Planar Generate and Cancel. Resize Properties and switch between ordinary, loading, failed STEP and Last calibration data. Check long names, invalid input and status changes do not move adjacent controls. Inspect Settings for all rows, selection and copy; inspect result review for scrolling errors and a stationary footer. No hardware action is authorized by this plan.

## Idempotence and Recovery

Recheck existing bindings before editing. Repeat the source checks after corrections. Preserve incoming edits and correct individual hunks in place; no generated outputs, migration or Git reset.

## Artifacts and Notes

Counts are relative to the starting working tree, including the untracked UI register. The pre-existing Fonts.qml change is not part of this delta (28 physical, 26 nonblank, unchanged during the package). No C++, build, tooling or asset changes.

| File | Physical before | Physical after | Nonblank before | Nonblank after |
|---|---:|---:|---:|---:|
| qml/Modules/Components/QxButton.qml | 44 | 56 | 37 | 49 |
| qml/Modules/Components/QxCollapsibleSection.qml | 52 | 53 | 47 | 48 |
| qml/Modules/Components/QxComboBox.qml | 104 | 108 | 85 | 90 |
| qml/Modules/Components/QxHField.qml | 32 | 33 | 25 | 26 |
| qml/Modules/Components/QxPanel.qml | 66 | 67 | 53 | 54 |
| qml/Modules/Components/QxSpinBox.qml | 55 | 58 | 51 | 54 |
| qml/Modules/Components/QxTextInput.qml | 57 | 63 | 47 | 53 |
| src/application/qml/Main.qml | 816 | 812 | 734 | 731 |
| src/application/qml/Views/Dashboard/DeltaPanel/DeltaPanel.qml | 90 | 90 | 72 | 72 |
| src/application/qml/Views/Dashboard/FtsPanel/FtsPanel.qml | 74 | 76 | 61 | 63 |
| src/application/qml/Views/Network/ConnectionsTable.qml | 184 | 181 | 143 | 140 |
| src/application/qml/Views/Workspace/CalibrationResultWindow.qml | 215 | 202 | 191 | 178 |
| src/application/qml/Views/Workspace/EndEffectorPanel.qml | 217 | 214 | 213 | 210 |
| src/application/qml/Views/Workspace/LocateSpherePanel.qml | 191 | 191 | 187 | 187 |
| src/application/qml/Views/Workspace/MachiningPanel.qml | 214 | 216 | 212 | 214 |
| src/application/qml/Views/Workspace/ModeToolBar.qml | 409 | 409 | 355 | 355 |
| src/application/qml/Views/Workspace/PropertiesPanel.qml | 431 | 413 | 377 | 359 |
| src/application/qml/Views/Workspace/RefineFramePanel.qml | 606 | 602 | 567 | 563 |
| src/application/qml/Views/Workspace/ScanPathPanel.qml | 129 | 114 | 120 | 106 |
| src/application/qml/Views/Workspace/ScenePanel.qml | 328 | 334 | 282 | 287 |
| src/application/qml/Views/Workspace/WorkflowPanel.qml | 131 | 131 | 111 | 111 |
| **QML (21 files)** | 4445 | 4423 | 3970 | 3950 |
| docs/ROBOCRAP_FUNCTIONAL_REQUIREMENTS.md | 157 | 159 | 117 | 119 |
| docs/code_context/AGENT_CONTRACTS.md | 718 | 730 | 699 | 711 |
| docs/UI_REQUIREMENTS.md | 196 | 196 | 116 | 116 |
| **Requirements and contracts (3 files)** | 1071 | 1085 | 932 | 946 |

The new plan itself is separate from application and requirements counts.

## Interfaces and Dependencies

Keep the existing Components and Styles modules and Qt 6.8 imports. No new build inputs or C++ interfaces.

## Outcomes & Retrospective

Source implementation complete. QML decreased by 22 physical and 20 nonblank lines. The shared action row replaces the repeated Planar arrangement; ScanPathPanel no longer needs its local PanelButton. The small additions to delegates avoid the default caption renderer's overflow behavior. Clipping the parent alone cannot prevent an internal text renderer from inserting ellipses.

Static review of declarations: QxButton.qml:15–31 owns layout, padding, state-independent caption sizing and the shared font. QxTextInput.qml:13–44 fixes field dimensions and sets the caret only on assignment outside active editing, not when moving or selecting. The SpinBox still provides a TextInput to RefineFramePanel, with its validator, conversion and commit handlers intact. No controller API, persistent state or module registration changed.

Static review of layout and corrected findings: LocateSpherePanel.qml:71 now displays the complete supplied path; :174–189 removes stretching and the local Cancel rendering. PropertiesPanel.qml:75–98 keeps selectable body text at one height instead of switching fonts, with :397–402 retaining the wrapped STEP message. ScenePanel.qml:244–265 uses the same rectangle for the clipped name and rename input. Main.qml:439–450,564–600 reserves space for the spinner and archive notice. MachiningPanel.qml:191–203 reserves the duration lines rather than moving internal buttons when saved data appears. CalibrationResultWindow.qml:156–198 bounds the error view independently of its content and keeps the original fixed window sizes and review actions.

Caller review: the six action-row sites retain their enabled conditions, validation, focus, Apply/Generate/Reassign, Cancel and Close handlers. End Effector precision, editable measuring TCP and visibility controls are unchanged. ConnectionsTable.qml:60–85,148–176 retains 40 px rows, reserves Disconnect, dispatches against the row profile and excludes the loaded button from selection. The column widths sum to 1130 px; Main.qml adds 40 px of margins for a fixed 1170 px Settings content window. This is a source calculation, not a rendered measurement.

Git diff --check passed (Git warned about line endings in the incoming Fonts.qml). Both untracked documents were reviewed separately. No unresolved source finding. Lint, compilation, launch, runtime verification and hardware actions were not authorized or performed; rendered fit, pointer and caret behavior, and error scrolling remain pending.

Revision 2026-12-16: Record the Planar baseline, shared sizing decisions, static corrections and per-file counts to separate implementation from pending runtime acceptance.

Revision 2026-12-17: Point pending runtime comparisons at the renamed Planar editor; preserve the original review and counts.

Revision 2026-12-17: Point pending Search feed comparisons at ProbePathPanel.qml; preserve the original review and counts.
