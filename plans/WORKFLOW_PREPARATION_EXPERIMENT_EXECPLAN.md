# Replace the three preparation routes in one isolated experiment

Maintain this living ExecPlan in accordance with repository-root PLANS.md.

## Purpose / Big Picture

An operator should be able to sample supported path A, browse B while A is being prepared, and return to A to see its confirmed job. Sampling should mean the same thing for every operation: the exact controller file and table were prepared for that path and the sample was archived. It does not mean the robot moved or even that the PLC is ready to start. Measure the complete replacement rather than extrapolating from a short caller.

## Progress

- [x] 2026-12-09: Verified the clean original checkout and live published SHA. Created and attached the sibling worktree.
- [x] Traced the three command routes, immutable geometry, offline archive ordering, recorder, ControlIO feedback, Start/Resume and UI consumers; captured baseline file sizes.
- [x] 2026-12-09: Replaced admission, source binding, installation, archive commit and cleanup. Production Start is not called by Sampling.
- [x] 2026-12-09: Replaced Dry Run and Sampling receivers, toolbar bindings and Scan Properties identity; reconciled affected contracts.
- [x] 2026-12-09: Reviewed declarations, bodies and callers; applied corrections, measured complete source files and recorded manual checks (not executed).

## Surprises & Discoveries

The clean original checkout calls its local branch master, not main. HEAD, refs/remotes/origin/main and git ls-remote origin refs/heads/main all gave 62bcf21d78952dca16dd6d2c2a146f1ebeda3a0e. No local branch was renamed. The experiment branch is experiment/workflow-preparation in ../RoboCrap-WorkflowExperiment.

The device already installs typed tables without permission and reports their operation and ID. main.cpp already uses a blocking queued connection to retire an old table on ControlIO, the RSI socket thread. A GUI worker finishing, successful file replacement, table confirmation, archive commit, and PLC admission are separate events.

## Decision Log

Decision (2026-12-09, Codex): reuse SceneMachiningPreparation for the lifecycle and SessionRecorder's existing armed record as the only ready payload. A provisional record is needed across asynchronous installation; arming early or using a second ready flag would advertise an unconfirmed job. The source binding pins a path independently of UI selection; the immutable motion and actual setup, not the current tree row, determine invalidation.

Decision (2026-12-09, Codex): use a single selected-path sample command and a shared Start check. Read playback and sampling exclusion at the two command receivers, dryRun() and prepare(), rather than mirroring a toolbar Boolean. Keep the existing execution object, profiles, serializers and controller reader. Move existing commissioned Scan restrictions to preparation: lifting fixture, group or feed restrictions would implement an explicitly excluded capability.

Decision (2026-12-09, Codex): D1–4, D8–9, D12–13 govern preparation. D6 applies at the selected Start versus owned Resume boundary; D16 applies to the next Machining Start. Remove the standalone desktop Test LIN producer competing for the same job (D7); do not change installed controller programs or the RSI execution protocol. Generate completion, post-run result review, hardware execution, physical Sphere Scan, expanded planar Scan and physical Stop are outside this slice.

## Context and Orientation

In src/application/scene, scenemachiningpreparation.cpp schedules immutable motion calculations on a worker; scenescan.cpp owns scan geometry checks. scenegeometry.h defines SceneTouchPath. The old Scan command crossed SceneCalibration and SceneScan by signal, wrote duplicated job ID/digest into the scene object, and used that copy at Start. scenecalibration.cpp and scenemachining.cpp both use ScenePlayback. src/application/main.cpp connects the recorder, device and preparation on their owning threads. src/application/qml/Main.qml combines workspace/editor state with commands; Views/Workspace/ModeToolBar.qml displays the controls. The original controller file, PLC handover, access checks and execution IDs must keep their meaning.

## Plan of Work and Milestones

First admit only a generated, currently supported path, with no preview (paused counts), outstanding attempt/review or conflicting device state. At admission retire the former job, never restore it. Bind the original source; sample on the worker; write the exact bytes provisionally, queue the table without permission, confirm operation and ID with a bounded wait, verify bytes and source, then commit a successful archive and arm once. Clear provisional resources and report failures, retaining completed archives.

Next remove forwarded commands, duplicate Scan job state and per-mode QML admission. Keep local editor state in QML and preserve control positions and reserved sizes. The Properties row must read the authoritative job for that path. Reuse the existing execution entry after current source, live digest, installed identity and PLC readiness checks.

Finally review the failure paths and measure the union of all affected production files, not just the requested entry files. Keep documentation and controller assets out of the C++/QML counts. Attribute independently identifiable policy removals separately; do not pretend mixed hunks have a unique counterfactual.

## Concrete Steps

Work exclusively from the experiment worktree. Inspect git status --short --branch, git diff --name-status HEAD and git diff --check. For every changed production path compare lines of git show HEAD:<path> with the complete working file; count every physical line and every line containing a non-whitespace character. Include headers and both ends of signal connections. Inspect untracked files separately. Do not configure, build, launch, run an auxiliary simulation or operate hardware in this request.

## Validation and Acceptance

These are manual checks to run on a separately authorized build with isolated settings, records and live-job storage. A second worktree alone does **not** isolate the absolute Windows jobs directory. Do not use a production share for fault injection. No Start press or robot motion is needed to inspect eligibility.

**Preview and presentation.** In Measuring / Calibration, select a generated combined path. Play, pause, browse another row, and resume: the same path and elapsed position should continue. While playing or paused, RSI Sampling must be unavailable; Stop restores eligibility if the other conditions hold. Repeat with a planar Scan and an External Chamfer. During Sampling the Dry Run button cannot start or resume playback, including while awaiting installation. Compare the viewport, header groups and footer bounds before, during and after; only text, enabled state and the reserved indicator change.

**Admission and replacement.** Use measured SPH25 + EG22 for Calibration; for planar Scan use the commissioned EG22 or BlankHoles, three G2 passes at 1 mm/s and applicable compensation; for External Chamfer use the measured Precise placement and a supported straight CAD edge. Prepare A. Select a sphere preset Scan, planar G1, an uncommissioned feed/model or an Internal hole as B: no sample archive, export or Start for B. Return to A: the original ID must still be there. Separately try one synthetic Calibration fixture; Generate is unavailable. A disconnected RSI socket cannot initiate Sampling. Internal/Sphere paths may still play offline.

**Identity, confirmation and contents.** Admit B, browse C during calculation or the installation wait, then return to B. The old A job must have retired at admission. C must never display B's job ID or enable Start for B. An accepted B must have exactly one published sampled folder with B's submitted name and ID, not C's. In the actual folder compare `Get-FileHash -Algorithm SHA256 shared_data.txt` with the live file hash and `(Get-Content -Raw session.json | ConvertFrom-Json).inputs.shared_data_sha256`. For checks on the current tree, require one digit and CRLF: Combined Calibration `1`, Sphere or Planar Scan `2`, CAD-edge Chamfer `3` with full independent entry and exit poses. Do not pair the earlier experiment build with these readers. Profiles or the single stream must have the same kind and job ID; no execution UUID/permission or PLC Start request is issued by Sampling. With PLC not ready the sample stays valid (for Chamfer maintain idle device eligibility), but Start stays unavailable. With current dispatch conditions only the Start for the selected prepared path is available.

**Failure and restart.** In an isolated validation setup, change B's real source during calculation, interrupt RSI before confirmation, withhold its reply beyond the two-second deadline, or reject B's exact install. Deliver a delayed A reply: none may publish B. Independently deny the live write or the rename of the staged directory. Check for no new final sampled folder, no ready ID, no old-job restoration and no residual live export unless removal itself failed. Hold a file against deletion: the error must name the remaining path, Start stays unavailable, and a fresh eligible Sampling must retry cleanup before new work. Release the file and retry. Restart with incomplete staging; only known staged files may be removed, never a completed sibling. Repeat disconnect **after** success: keep B's completed folder, drop its idle ID/table/file, and require fresh Sampling after reconnect. A startup execution marker belongs to recovery, not idle cleanup.

**Writer and recovery boundary.** With separately authorized attempt evidence, hold the preceding Machining writer reply after capture closes. Sampling another eligible job may finish, but Start Machining must remain blocked until the matching write result. A failed write must be visible even from Measuring alongside any recovery status; no Machining Retry and no automatic Start. Probe archive Retry/Cancel remains separate. With a paused numbered probe attempt, browse another row and inspect the Resume status: the name, job ID and execution UUID belong to the interrupted attempt. Do not infer motion or controller qualification from a button or archived folder.

## Idempotence and Recovery

The original checkout stays clean. Review or discard the experiment independently; no commit, merge or deployment is part of this plan. No retry may restore a prior ready job. Reconnection is not resampling. An existing execution marker must retain its recovery owner; never clear it merely to rerun an experiment.

## Interfaces and Dependencies

Use Qt's existing queued device signals, GUI-thread timer and SessionRecorder. No new library, QML module, protocol, test target or execution program. Archive and job formats remain readable; historical calibration and Scan execution records are not rewritten.

## Outcomes & Retrospective

**Result.** The bounded implementation removes 360 physical lines and 337 nonblank lines across 27 changed production files, with no production file added or deleted. That is **4.2% of the affected nonblank implementation**. Across all tracked production C++ and QML under `src/` and `qml/`, the same reduction is 1.3%. This establishes an actual local saving, not substantial project-wide or architecture-only reduction. No runtime, motion-duration or development-time saving was measured.

| Production scope | Files before / after | Physical before / after | Nonblank before / after |
| --- | ---: | ---: | ---: |
| Changed C++ including headers | 23 / 23 | 7,006 / 6,732 | 6,456 / 6,200 |
| Changed QML | 4 / 4 | 1,835 / 1,749 | 1,614 / 1,533 |
| Complete changed production implementation | 27 / 27 | 8,841 / 8,481 | 8,070 / 7,733 |
| All production C++ in both roots | 140 / 140 | 23,394 / 23,120 | 20,745 / 20,489 |
| All production QML in both roots | 44 / 44 | 5,899 / 5,813 | 5,161 / 5,080 |

**Attribution.** A behavior-preserving deletion is the Scan relay: baseline `scenescan.cpp:112–117`, `scenescan.h:40,61`, `scenecalibration.h:126,135`, `scenecalibration.cpp:233` and `scenemachiningpreparation.cpp:251` contain 12 nonblank C++ lines that have no relay counterpart. The common receiver still validates the source and reports errors. The three dedicated QML connection-check/comment lines at baseline `Main.qml:586,588,602` also disappear: Start/Resume already check the connected runner. The old Scan field, setter, update/clear calls and digest copies are gone, but deriving the same Properties row costs six net nonblank QML lines in PropertiesPanel.qml. In the preparation header, Q_PROPERTY declarations fell from 38 to 23 and Q_INVOKABLE declarations from 15 to 10; the toolbar's signal declarations fell from 17 to 9. These counts overlap the line totals; they are not extra savings.

The approved removal of the standalone desktop Test LIN route accounts for **at least 63 nonblank deletions** with no replacement: 25 in the Network panel and 38 in the former constants/generator/commands and implicit capture bookkeeping (baseline preparation .cpp:27–30,518–533; .h:89–90,158; recorder .cpp:39–40,46,109–120; .h:90). Do not count those as architecture. The removal of offline hole exports, browse vetoes and Machining Retry is also policy, while connected confirmation, archive staging, cleanup, and the writer barrier cost code. For example, the four records implementation/header files together grew by 25 physical and 24 nonblank lines even after the test-capture removal. The remaining 274 net nonblank lines after subtracting the 63 are **mixed**, not an architecture-only estimate. A same-behavior parallel implementation was not built.

**Unverified.** Source review and Git checks only. Compilation (including moc and QML registration), GUI layout/notification behavior, Windows file-lock and rename faults, device ordering under load and manual acceptance were not run. The two-second deadline is a GUI event-loop timeout, not a measured hard real-time bound. Archive writing/rename is synchronous with the GUI's commit decision; no claim is made that disk and the physical device form one atomic transaction. No functional addition, KRL or PLC execution change, build target, dependency or deployment.

## Mandatory static review

**Declarations and ownership.** `src/application/scene/scenemachiningpreparation.h:20` exposes one status for each command; the QML-facing commands now check the same admission used by their bindings. The single timer covers worker polling and installation timeout, replacing an independently maintained busy flag and a second timer. `m_installing` holds an unpublished record, not another ready job. `src/application/records/sessionrecorder.h:26` records a pending Machining writer by attempt, not a second archive snapshot. Changed functions have at most three parameters. The worker returns a value or diagnostic through its future; no mutable output parameter, new class, project template, C++ lambda, project exception or test was introduced. Both catches are restricted to standard-library async launch/result retrieval. SceneObject owns its shape and returns an aliasing shared pointer at `src/application/scene/sceneobject.cpp:109`, so a playing motion outlives a selection change.

**Bodies and failure boundaries.** Baseline preparation .cpp:384–394 and :664 used current selection during a pending job. The replacement captures the submitted ID/name and checks the real source. At `src/application/scene/scenemachiningpreparation.cpp:447` refusal precedes retirement, including the native Scan grid/compensation checks; the watch is installed only after retirement so a rejected B cannot detach A's watch. At :548 a thrown worker result, first invalidation, bad file write or timeout cannot commit a sample. At :579 the reply must match kind and ID, be accepted and installed on a connected device, and pass bound-source and on-disk digest checks. A wall-clock Calibration ID could repeat if the clock moved backwards: `src/trajectories/probe/probersistream.cpp:50` now uses the same UUID rule as Scan with the existing kind prefix. Legacy marker/file readers are unchanged.

The old archive-first sequence and an intermediate generic recursive staging cleanup were rejected. `src/application/records/sessionrecorder.cpp:144` confines cleanup to recognized filenames in the reserved, locked directory; a link, junction, inaccessible or unexpected remaining file prevents reuse rather than deleting an unrelated folder. At :161 the common serializer writes the staged manifest last, a collision-safe sibling rename publishes the directory, then and only then the recorder accepts the job. At :214 and :281 a matching Machining writer result releases its barrier on success **or** failure; probe Retry storage remains. The recovery marker prevents startup idle cleanup. Retirement runs before notifying calibration about a released attempt.

**Callers and layout.** `src/application/main.cpp:113` retains blocking ControlIO retirement before working-file cleanup, queued installation and separately gated motion permission. The added signal at `src/devices/rsi/rsidevice.cpp:263` is emitted after publishing the device's actual table state, not from a packet/motion loop. `src/application/scene/proberun.cpp:128` compares the connected device's ID and operation and still requires the held record for an active attempt. The only production Dry Run receiver is at preparation .cpp:278; Start at :364 uses current selection and retains the original numbered-program file check/open-attempt order. `ModeToolBar.qml:323` and :344 bind to the same Dry Run/Sampling decisions; `PropertiesPanel.qml:46` derives the old Scan row from the ready ID. The status/scroll regions, reserved captions, controls, dimensions and delegates remain; the approved Test LIN panel and Machining Retry action are the intentional visible removals. Visual equivalence was not observed on screen.

## Artifacts and measurement ledger

The baseline is the exact SHA in Surprises & Discoveries. Counts use complete file contents, including comments, declarations, both sides of device signals, and operation-specific data serialization; a nonblank line contains at least one non-whitespace character. Blank lines count as physical lines. The independent all-roots census includes unchanged code. Build inputs/tooling, controller assets, and the ten modified instructions/contracts plus this untracked plan are outside production totals. All changed production paths exist on both sides.

| Repository-relative file | Baseline physical / nonblank | Experiment physical / nonblank |
| --- | ---: | ---: |
| src/application/main.cpp | 199 / 158 | 201 / 160 |
| src/application/qml/Main.qml | 808 / 734 | 759 / 685 |
| src/application/qml/Views/Network/Network.qml | 207 / 165 | 177 / 140 |
| src/application/qml/Views/Workspace/ModeToolBar.qml | 404 / 352 | 391 / 339 |
| src/application/qml/Views/Workspace/PropertiesPanel.qml | 416 / 363 | 422 / 369 |
| src/application/records/sessionfiles.cpp | 251 / 226 | 257 / 231 |
| src/application/records/sessionfiles.h | 64 / 55 | 65 / 56 |
| src/application/records/sessionrecorder.cpp | 281 / 251 | 300 / 270 |
| src/application/records/sessionrecorder.h | 98 / 88 | 97 / 87 |
| src/application/scene/proberun.cpp | 571 / 530 | 571 / 530 |
| src/application/scene/proberun.h | 100 / 91 | 100 / 91 |
| src/application/scene/scenecalibration.cpp | 792 / 731 | 771 / 713 |
| src/application/scene/scenecalibration.h | 194 / 185 | 183 / 174 |
| src/application/scene/scenegeometry.h | 164 / 151 | 163 / 150 |
| src/application/scene/scenemachining.cpp | 566 / 528 | 534 / 499 |
| src/application/scene/scenemachining.h | 103 / 96 | 98 / 91 |
| src/application/scene/scenemachiningpreparation.cpp | 964 / 898 | 799 / 743 |
| src/application/scene/scenemachiningpreparation.h | 217 / 206 | 167 / 157 |
| src/application/scene/sceneobject.cpp | 378 / 349 | 377 / 348 |
| src/application/scene/sceneobject.h | 118 / 108 | 118 / 108 |
| src/application/scene/sceneplayback.cpp | 125 / 111 | 124 / 110 |
| src/application/scene/sceneplayback.h | 79 / 72 | 76 / 69 |
| src/application/scene/scenescan.cpp | 475 / 443 | 470 / 440 |
| src/application/scene/scenescan.h | 89 / 80 | 83 / 74 |
| src/devices/include/devices/rsi/rsidevice.h | 197 / 175 | 198 / 176 |
| src/devices/rsi/rsidevice.cpp | 745 / 706 | 746 / 707 |
| src/trajectories/probe/probersistream.cpp | 236 / 218 | 234 / 216 |

Revision: initial plan after confirming baseline, ownership and commissioning restrictions.

Revision: use the existing workspace selection and one preparation-owned Dry Run command. The bound playback motion must survive browsing; SceneObject returns its existing immutable motion by an aliasing shared pointer. The provisional archive directory and writer ID are needed for crash cleanup and the D16 barrier; neither is a second ready job.

Revision: final review added correlated install acceptance, clock-independent job IDs, worker failure recovery, named staging cleanup and the per-file ledger. The original checkout was rechecked clean; no changes were staged.

Revision 2026-12-17: distinguish current M16 file checks from the historical experiment. For current route eligibility and reader checks use [workflow validation](../docs/WORKFLOW_VALIDATION.md#shared-job-readers-and-deployment).
