# Place the work table in robot base coordinates

Maintain this ExecPlan according to `PLANS.md`.

## Purpose and acceptance

The table should stay visible in every workspace mode and stay at the same height when the operator reassigns the calibration sphere. A generated Scan Path checks the physical ruby against that same finite rectangle even with the sphere absent. Editable text fields should be visually distinct from read-only and disabled ones.

## Progress

- [x] 2026-11-29. Traced startup, scene IDs, drawing replay, probe clearance and text field overrides. Captured source counts.
- [x] 2026-11-29. Installed the independent table and removed sphere-relative placement.
- [x] 2026-11-29. Passed the table bounds and the physical ruby radius to scan generation.
- [x] 2026-11-29. Applied the shared field fill, updated descriptions and reviewed the changes.

## Context and implementation

In `src/application/main.cpp`, load the table after attaching the viewport and connecting its diagnostic output. In `src/application/scene/scenemodel.cpp`, read `settings/table.json` once. Its three-element `centerB` is in robot base coordinates. Its positive `lengthX` and `widthY` are in millimetres. Use the existing settings readers, scene ID counter and decorative plane. The scene tree lists scene objects separately from viewport drawings.

Remove the table parser, offsets and drawing part from the calibration sphere. In `SceneScan::generate`, copy the scene rectangle into the worker. In `RefineScan::solve`, carry the validated physical ruby radius into the touch plan. Check ball-surface distance at the existing scan points, preserving sphere, strut and calibration checks.

Use the background in `qml/Modules/Components/QxTextInput.qml` for all its callers. Verify the settings, viewport insertion, worker and field bindings by source review and run `git diff --check` from the repository root.

## Surprises & Discoveries

The drawing and scan generation independently calculated sphere-relative placement. The existing viewport already caches decorative drawings for replay, excludes them from picking and omits them from fit bounds.

## Decision Log

2026-11-29. Store the rectangle in SceneModel as the same axis-aligned box the scan worker consumes. A startup installation method and read accessor are needed because calibration and the tree have separate lifetimes. Reuse the existing finite vector reader for both the table centre and calibration settings. Carry the validated scan radius with the plan because the optional sphere cannot supply it on a sphere-free scan.

## Outcomes & Retrospective

Declarations and callers: `src/application/scene/scenemodel.h` lines 23–24 expose the startup operation and a const view of the bounds. The sole installer call at `src/application/main.cpp` line 156 reports its returned diagnostic. The scan worker receives a value copy at `src/application/scene/scenescan.cpp` line 79. An unavailable rectangle prevents generation because the table clearance cannot be checked.

Bodies and ownership: `src/application/scene/scenemodel.cpp` lines 163–165 publish bounds after drawing acceptance. `src/trajectories/probe/probetouchplan.cpp` line 237 stores the validated scan radius. In `src/trajectories/probe/probetouchmotion.cpp` lines 117–123 the table check precedes the optional sphere check. The sphere stand remains at its sphere centre in `src/application/scene/sceneobject.cpp` line 230. The owning QML control applies the fill without changing layout or font bindings.

Counts for the touched files, measured against the working tree at task start (physical/nonblank lines): 11 C++ files, 3059/2766 to 3051/2760. Four QML files, 1363/1247 to 1345/1230. One settings file, 19/19 to 18/18. Four reference documents, 1470/1260 to 1482/1272, plus this new ExecPlan. Build inputs and tooling were untouched. The added startup operation replaces the old sphere parser and duplicate placement calculations.

Static source review and `git diff --check` passed. Compilation, GUI checks and robot operation were outside the authorized validation scope.
