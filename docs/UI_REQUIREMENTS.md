# RoboCrap — UI Requirements

**Status:** Open working register; initial batch agreed on 16 December 2026. Package 1 is implemented; runtime acceptance is pending. Packages 2–6 are pending.
**Reference baseline:** `RoboCrap-snapshot-20261216-144656007.zip`.
**Roadmap:** Stage 1 — refine and freeze the functional requirements.

## Use and maintenance

This register consolidates the owner's original 21 UI requests, subsequent clarifications and accepted mockups. It is an incremental working document, not a freeze of the application's functional requirements.

- Keep the existing UI-01–UI-21 identifiers. Append new requirements with the next unused identifier; amend existing requirements when the owner clarifies them. Record further owner decisions rather than inferring them from implementation.
- Implement the agreed packages separately. Update the affected functional requirements and relevant contracts when applying each package. Preserve unrelated functionality, geometry, controller admission, execution safety, archive evidence and accepted state.
- A later explicit owner decision supersedes an earlier conflicting requirement. The rest of `docs/ROBOCRAP_FUNCTIONAL_REQUIREMENTS.md` remains applicable. Do not treat historical findings as new requirements.
- Mockups describe intended composition, contents and controls, not pixel-exact measurements. Use the existing Components, Styles, Fonts, Metrics and Colors as the basis, with the agreed shared dimensions below. Do not add independent component implementations merely to match individual mockups.
- Keep layout stable: ordinary changes in text, selection, errors and control state must not cause unrelated controls or panels to jump. Reuse shared components; remove conflicting local style overrides. General codebase reduction and architectural redesign remain outside this stage.
- Track implementation and acceptance separately. Static review is not runtime or hardware acceptance. Add evidence and relevant snapshot/commit references as packages are accepted. New owner requests may extend this register until Stage 1 is explicitly frozen.

## A. Scene Panel and workspace behavior

### UI-01 — Calibration geometry qualification

In Calibration submode, group SPH25 and EG22 under `Rough Geometry` and `Precise Geometry`, using their existing accepted placement qualification. Show the same R/P indicators beside the visibility control as for the machining workpiece. Successful Locate / Apply establishes Rough; successful Scan / Reassign establishes Precise and moves the object to the corresponding group. Merely finishing an acquisition does not change qualification. Preserve accepted Scan evidence and the existing Combined Calibration rules. Use the existing qualification rather than a separate UI or persistent flag.

### UI-02 — Create Scan and explicit target selection

Use the `Create Scan` dropdown in Calibration for `Planar` and `Sphere`. Remove the separate top-level Sphere Scan creation button. In Geometry, retain Planar under Create Scan.

Provide a `Pick` button beside Target in the Scan editor. The operator explicitly picks the eligible target: SPH25 for Sphere in Calibration, EG22 for Planar in Calibration, and the workpiece for Planar in Geometry. Apply the same target-assignment interaction to all three cases. Do not silently choose the first eligible object or interpret an arbitrary typed name as a target. Display the chosen object's name. Preserve the fixed two-fixture target for Combined Calibration, which is not an ordinary Scan.

For editing an existing Scan Path, restore its bound target and accepted inputs. Preserve the previous accepted definition and path until a valid replacement is generated and accepted. A target selection does not bypass any existing generation or physical-execution prerequisites.

### UI-03 — Edit Machining Path

Add an Edit icon to Machining Path rows in Machining mode, analogous to the Scan Path Edit icon. Open the existing machining editor with that path's inputs. Ordinary selection continues to display Properties; visibility and editing are separate actions. Retain the current Generate and valid-predecessor replacement rules. Do not make machining definitions persistent across restarts.

### UI-04 — Hide Machining Paths in Geometry

Machining Paths are not displayed in either the Scene Panel or Viewport in Geometry submode. They must not be selectable there. This is workspace filtering, not deletion or invalidation of otherwise valid paths, and must not overwrite the user's ordinary visibility settings.

### UI-05 — Rough workpiece grouping in Geometry

Place a Rough workpiece in `Rough Geometry`, and a Precise workpiece in `Precise Geometry`, in Geometry submode. Retain the R/P indicator. Verify existing behavior before changing code; no new qualification mechanism is needed.

### UI-06 — Exclude Rough geometry from Machining

Do not display any Rough-qualified object or the Rough Geometry group in Machining mode, in either Scene Panel or Viewport. Hidden Rough objects and their CAD edges are not selectable for machining. Retain their accepted placement and other data for the Measuring workspace. Keep the existing Precise-placement and backend admission checks for workpiece-bound machining. Preserve the approved offline intersection-derived geometry workflow.

This supersedes the earlier requirement #34 clause permitting CAD-edge selection on a Rough workpiece in Machining.

## B. Planar Scan editor and grid definition

### UI-07 — Restore selected CAD face when editing

When opening the editor from a Scan Path Edit icon, restore the assigned faces and active datum control. If XPlane is active, select and highlight the workpiece's assigned XPlane face, not the whole workpiece. Apply the same correspondence to the other datum controls. Maintain the correct association between active datum, selected face and displayed grid.

### UI-08 — Automatic approach normal

Remove the manual Reverse side control beside Show Points and the corresponding manual normal-reversal option. Determine the outward approach normal from the bound CAD solid, independently for each assigned datum. Keep the existing Native XYZ geometry, right-handed placement, inward-approach and motion/clearance validation. Do not substitute an unchecked default normal.

### UI-09 — Automatically exclude off-face points

Automatically omit proposed grid points outside the selected bounded CAD face, including points in holes. Do not require manual exclusion of these points before Generate. Manual exclusion of otherwise valid points remains available. Only points belonging to the selected face and not manually excluded are eligible for the planned measurement. Recompute geometric exclusions from the actual grid and CAD; do not save redundant automatic exclusion lists. Preserve the minimum-point, non-collinearity, geometric, reachability, clearance and physical Scan admission checks.

### UI-10 — Grid point appearance

Draw included grid points as solid green markers. Draw both automatically excluded off-face points and manually excluded points as solid red markers. Do not change the meaning or appearance of recorded JOG or Scan observations as part of this grid-only requirement.

### UI-11 — Margin controls

Replace Planar Scan margin text fields with numeric SpinBox controls. Retain four independently editable margins per face and use the common field dimensions and existing numeric control conventions. Validate the admissible margin range against the selected face and resulting grid. The exact stepping and validation implementation should follow the existing numeric input conventions; no new arbitrary fixed upper limit is approved.

### UI-12 — Bounded, count-driven UV grid

Use the selected face's bounding rectangle in its existing U/V directions, reduced by the four inward margins. The operator edits the U and V point counts and margins, not the inter-point distances. Distribute the requested points evenly over the available extent along each axis, with the outer rows/columns at the margin-defined bounds. For an axis with at least two points, its pitch is the usable extent divided by count minus one. Retain applicable handling and validation of degenerate grids; do not weaken the existing minimum usable measurement requirements.

Display the computed U/V distances as read-only values. No point may extend outside the margin-defined rectangle. Apply UI-09 within that rectangle, including for non-rectangular faces. Preserve Group, Search Feed, datum binding and manual exclusions, subject to their applicability to the resulting grid.

Persist only the accepted inputs needed to regenerate the grid. Remove the obsolete manually specified pitch and reversal inputs; do not persist a computed pitch as an independent setting.

Perform one-time external conversion of each installation's own `application_state.json` after the new format is agreed. Preserve accepted placements, calibration, references, CAD bindings, face assignments, counts, margins, groups and feeds. Recalculate grid geometry with the new rule. Review the correspondence of old manual exclusions to the new points: do not silently assume an unchanged index denotes the same physical point. Report any exclusions that require reassignment. Keep a backup. Do not add a runtime legacy-format branch, launch-time migration or invented measurements. Retain the existing distinction between accepted definitions and transient motion, and the deferred handling of failed automatic regeneration following successful Reassign.

## C. Shared UI components

### UI-13 — Locate action rows

For Locate SPH25 and Locate EG22, use compact Apply / Cancel buttons rather than stretching them across the entire panel. Follow the Planar Scan action-row style. Retain the existing Locate preview, validation, Apply and Cancel semantics.

### UI-14 — Consistent text-button pairs

Unify affirmative/neutral pairs such as Generate / Cancel, Reassign / Cancel and Apply / Cancel (or Close where that action remains applicable). Use the existing shared button style and the Planar Scan action-row arrangement as the reference for gaps and margins. Size buttons by their content, not by stretching them across the panel. Keep appropriate alignment for panel rows and modal footers.

Both affirmative and neutral buttons must have visible, consistent normal, hover, pressed and disabled states. In particular, Cancel must visibly respond to hover. Use the existing palette and retain action meaning and enabled conditions. State changes must not change button geometry. Use UI-20 for text and internal padding.

### UI-15 — Consistent single-line input controls

Use the Search Feed field in the current Scan panel as the sizing reference:

| Property | Value |
|---|---|
| Field height | 24 px (`Metrics.h24`) |
| Font | Roboto 12 px (`Fonts.caption`) |
| Left/right padding | 6 px |
| Top/bottom padding | 4 px |

Unify ordinary single-line text fields, read-only fields, SpinBox and ComboBox controls accordingly, allowing for their arrow/button areas. Preserve input validation, selection, copying and read-only semantics, including no active editing border for read-only values. Apply the shared defaults instead of duplicating per-panel overrides. Informational labels and Last calibration rows are not input controls and must retain their information-oriented presentation.

### UI-16 — Central icon references

Centralize application icon references so replacing an icon does not require searching scattered QML code for resource paths. Prefer a simple semantic icon registry using the existing QML module/Qt resource infrastructure. Evaluate a Styles singleton such as `Icons.qml` against stable resource aliases; choose the simpler solution that satisfies the centralized-reference objective. Do not add a separate C++ manager, runtime icon loader or new architecture merely for this task. Preserve approved SVG assets, sizes, colors and action associations; this requirement does not authorize an icon redesign.

### UI-19 — Fixed typography and stable text overflow

Use explicit, consistent font sizes; remove `fontSizeMode: Text.HorizontalFit` and other automatic font shrinking, including conditional switches to a smaller font to fit available width. Use the appropriate fixed shared font for each kind of control. In ordinary Properties labels and informational values, use `Fonts.body` (Roboto 14 px) rather than shrinking long names or coordinates.

- Do not use ellipses or automatic wrapping for ordinary labels, values and single-line fields. Clip overflowing text at the available right edge, showing its beginning. Preserve the underlying complete text and existing selection/copy operations. Keep row heights and panel layout stable regardless of text length.
- Display a path in a single-line text field initially from the beginning of the path, not its trailing end. Preserve normal user-controlled selection, caret movement and horizontal scrolling; do not truncate the stored path.
- Preserve the existing red, full-width STEP loading-failure diagnostic outside a text field in Geometry; wrapping is explicitly permitted there. Show the path once.
- Preserve wrapping for result-dialog errors only inside their fixed-height scrollable diagnostic area. It must not move action buttons or resize the dialog. The intentionally fixed multiline confirmation text in the Calibration mockup is not automatic content-dependent wrapping.

### UI-20 — Text-button font and padding

Use `Fonts.body` (Roboto 14 px) for ordinary text buttons, with 8 px left/right and 6 px top/bottom padding. Include Network Connect/Disconnect, replacing the former 4 px vertical padding. Preserve equal Connect/Disconnect dimensions, row selection behavior, connection state and endpoint validation. Adjust the Settings dialog's fixed size if needed to fit the complete content. Keep dedicated icon-only controls in Toolbar and Scene Panel at their appropriate existing sizes.

## D. End Effector panels

### UI-17 — Spindle End Effector

Follow the accepted `Spindle End Effector panel.svg` composition. Show the read-only ER pose relative to the flange and the editable TCP pose relative to ER, each as two rows of three coordinates (XYZ and ABC). Use four decimal places for display and the shared input style. Omit repeated unit labels next to each field. Include the separate Visible checkbox in each pose block and the mockup's separators.

Use Apply / Cancel. Apply accepts valid edited TCP values through the existing commit and invalidation mechanism. Cancel closes the panel and discards unaccepted edits. The visibility controls act immediately and independently of Apply/Cancel. Preserve the full underlying accepted values, read-only ER and existing execution ownership restrictions; display rounding must not rewrite unedited accepted values.

### UI-18 — Measuring End Effector

Follow the accepted `Measuring End Effector panel(1).svg` composition. Show Name, Ruby ball diameter and Stylus length, followed by the measuring TCP centre relative to the flange, in one XYZ row. Display XYZ read-only to four decimal places. Do not display ABC or add an orientation editor. Preserve the complete internal pose and its existing calibration/state semantics.

Both Apply and Cancel simply close this panel; neither changes accepted TCP or calibration. Manual editing of the measuring TCP remains deferred. Visible independently controls display of the measuring TCP coordinate frame at the ruby ball centre, not the entire probe model or a point-only marker. Apply its visibility change immediately, without accepting or modifying the pose.

## E. Result windows

### UI-21 — Sphere Scan, Planar Scan and Combined Calibration complete

Follow the three accepted result-window mockups listed below. Use the shared typography (ordinary result text Roboto 14 px), compact layout, separators and standard Reassign / Cancel buttons. Keep each window non-resizable and its layout stable through error messages; reserve a fixed-height scrollable diagnostic area. Choose dimensions that accommodate the agreed captions and normal result values without automatic font fitting or dynamic resizing. Do not change result calculation, acquisition/archive admission, Reassign validation, failure/retry or Cancel semantics except for the explicitly agreed notation and presentation.

**Sphere Scan complete**

- Show the target name, `Fitted centre in {B}` and `Displacement in previous {S}` with XYZ and signed ΔXYZ in mm to four decimal places.
- Define the previous sphere frame {S} with its origin at the sampled SPH25 centre and axes parallel to BASE {B}. The current centre subtraction is already numerically correct for this frame; do not add a stored orientation or transform solely for the label.
- Confirmation: `Apply this centre and recalculate affected Planar Scan paths?`
- Preserve the existing behavior after Reassign: accept the centre, invalidate obsolete Sphere Scan motion and recalculate affected saved Planar definitions when their prerequisites hold. Do not add persistence or automatic regeneration of Sphere Scan Path itself.

**Planar Scan complete**

- Show the target name, `Fitted frame in {B}` and `Displacement in previous {W}` with XYZABC and signed ΔXYZABC, in mm and degrees to four decimal places.
- Preserve the relative-transform calculation in the sampled previous workpiece frame: inverse sampled transform multiplied by fitted transform; do not subtract Euler angles or change the displacement to BASE coordinates.
- Confirmation: `Apply this frame and recalculate its Planar Scan path, if saved?`

**Calibration complete**

- Preserve the existing nine information rows and their data sources, including the two effective radii, EG22 reference, quantile, repeatability and out-of-bound sets. Use the same row data as Last calibration; Last calibration still shows only committed values.
- Use the accepted compact mockup layout and fixed confirmation text. Preserve `Reassign the ball centre, sphere centre and effective radii based on the calibration results?` and the existing result acceptance logic.
- Preserve the distinction between newly acquired results and previously applied calibration. Do not alter the mathematical calibration procedure or store rounded display values.

Use the agreed British spelling `centre` in these user-facing captions. Do not rename internal code identifiers solely for spelling.

## Accepted visual references

Supply the relevant original SVGs to the implementation session when needed; do not assume earlier conversation attachments are available to Codex. These revisions supersede earlier drafts.

| Requirement | Accepted attachment |
|---|---|
| UI-17 | `Spindle End Effector panel.svg` |
| UI-18 | `Measuring End Effector panel(1).svg` |
| UI-21 — Sphere | `Sphere Scan complete(4).svg` |
| UI-21 — Planar | `Planar Scan complete(4).svg` |
| UI-21 — Calibration | `Calibration complete(2).svg` |

The agreed Planar confirmation wording above supersedes its minor remaining wording difference in the SVG. The written behavioral requirements take precedence over illustrative text, sample values and exact canvas dimensions.

## Initial implementation packages

This order establishes shared styles first and is extensible. It does not authorize unrelated cleanup or implementation of the next Roadmap stage.

| Package | Requirements | Status |
|---|---|---|
| 1 — Shared UI and stable layout | UI-13–15, UI-19–20 | Implemented 16 December 2026; runtime acceptance pending |
| 2 — Icon references | UI-16 | Pending |
| 3 — Scene Panel and target selection | UI-01–06 | Pending |
| 4 — Planar Scan | UI-07–12 | Pending |
| 5 — End Effector panels | UI-17–18 | Pending |
| 6 — Result windows | UI-21 | Pending |

At package review, reconcile the applicable active functional requirements: in particular Sections 1–3 (grid persistence, target selection and generation), Sections 4–5 (qualification, workspace visibility and editing), Section 7 (result-window presentation and coordinate notation), Section 8 (Network button dimensions), and the deferred manual measuring TCP edit in Section 9. Preserve the remaining requirements and existing safety checks. No functional requirement has yet been frozen by this register.

## Change record

- 16 December 2026 — Initial UI-01–21 register consolidates `UI reqs - v1.txt`, UI clarification questions Q01–Q13 and the later typography, overflow and result-caption decisions. All clarification questions from that batch are resolved. Further UI findings may be appended as UI-22 onward or recorded as explicit amendments to the affected existing requirement.
