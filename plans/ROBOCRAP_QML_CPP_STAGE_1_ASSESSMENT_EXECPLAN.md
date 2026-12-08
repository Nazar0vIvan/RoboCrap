# Choose QML/C++ module boundaries from operator tasks and UI transitions

## Purpose / Big Picture

Stage 1 should tell the team which desktop code can disappear while operators retain the required results and a stable UI. Its deliverable is an independent architecture assessment, not a refactor. A reader should be able to pick an operator action, see who owns the affected data in the proposed design, and check why the proposal removes work rather than passing it to another module.

Keep the actual operator transitions in Request 1, V1 as documented in study 08, and the target graph approved after Request 2 distinct. For the target, use the individual decisions in the Decision Log and study 11; preserve other behavior. The user also requires executable preset Sphere Scan, selectable Search Feed for executable planar Scan, and a real programmatic Stop Machining. Do not treat these additions as architectural savings. Present new product choices separately for approval. Stage 2, not this plan, changes the implementation.

This is a living ExecPlan governed by repository-root `PLANS.md` and `AGENTS.md`. The latter governs authorization. Maintain Progress, Surprises & Discoveries, Decision Log and Outcomes & Retrospective at each handoff.

## Progress

- [x] (2026-12-08 17:18Z) Wrote the assessment plan. No assessment milestone has been executed.
- [x] (2026-12-08 17:35Z) Request 1: recorded T01–T24 in study 11; indexed all nine modules, 25 directed pairs, 39 internal entries and Q1–Q6. Current source, explicit rules and named run observations are distinguished.
- [x] (2026-12-08 19:19Z) Request 2: compared Q1–Q6 against the source, added eight operator decisions (D1–D8) to study 11 and separated them from behavior-preserving alternatives. No option approved.
- [x] (2026-12-09 MSK) Request 3: recorded approved transitions and deferred routes, the common Sampling lifecycle, all nine responsibilities and 39 contract entries, dispositions for study 10, competing allocations and two new product choices in study 11.
- [x] (2026-12-09 MSK) Request 4: applied D15B and D16C to the target, reconciled both comparisons in study 11's reduction ledger, separated the three functional additions and recommended the Stage 2 boundaries. Stage 1 is complete.

## Surprises & Discoveries

The actual research filename is `docs/studies/modular_architecture/01_MODULAR_ARCHITECTURE_RESEARCH.md` (one `.md`). Documents 09 and 10 describe a dated source snapshot; their counts and observations are useful evidence, not measurements of the current working tree.

Request 1: the source distinguishes two event orders that “Sampling versus Dry Run” obscures. Active playback blocks Sampling; after Sampling starts, the Measuring playback binding does not test the preparation flag that the Machining binding tests. This is a source finding, not evidence that concurrent playback succeeded. See study 11, T09. T11 separately traces the explicit selection-loss rule to the first-error check before archive publication.

Request 2: Machining re-enables Dry Run after the worker finishes, before the External table necessarily has confirmation. Playing at confirmation can retire the job; playing only after confirmation need not. For a paused planar Scan, the QML contract says Resume is independent of selection, while the actual route check requires the interrupted path to be selected. The reported Resume run does not distinguish those cases. Study 11, D2 and D6, gives the source and both event orders.

Request 3: the Scan editor and both planners already use the selected Search Feed; the 1 mm/s equality and “Physical Sphere Scan is unavailable” are in `SceneMachiningPreparation::physicalRouteStatus`. In contrast, the current Stop implementation has no running-program stop acknowledgement: `stopMachining()` calls `ProbeRun::fail` and ROBOT_ABORT cancels only a start sequence. The Test LIN enum value also serves as the unknown recovery marker in `ProbeRun::ProbeRun`; its future removal must leave unknown ownership explicit. These findings distinguish code that can disappear from device capabilities that must be added.

Request 4: Chamfer's Generate completion changes the machining input before QML selects the result (`SceneMachining::finishCalculation`, `Main.qml::onGenerated`). Guarding only the QML call would leave B displayed with the wrong machining input. Separately, `SessionRecorder::reportWrites` emits the writer result only for attempts in the retry map. Removing Chamfer from that map without an independent reply would leave the next Start blocked. See study 11, D15B/D16C and ledger B4/B5.

## Decision Log

2026-12-08, plan author: use four requests rather than the original three. First establish what operators need and what currently happens. Give competing state graphs their own comparison **before** assigning ownership: a selection change that cancels preparation needs a different contract from a selection change that merely changes what is displayed. Assess boundary alternatives next. Reconcile estimates last, when alternatives and shared deletions are known. Recording the deciding evidence once costs less than independently tracing selection, preparation and notification in each request.

2026-12-08, plan author: use one cumulative study, not four reports. Use the existing operation identifiers from 08 and references into 09–10 instead of copying their inventories. Keep unresolved behavior changes conditional; their existence need not block an assessment under the current rules.

2026-12-08, user direction: base Requests 3 and 4 on the current graph as amended by state changes the user explicitly approves after Request 2. Record each approval against its transition. Unapproved alternatives remain conditional, not requirements or savings in the recommended architecture. This changes the selection rule, not the historical current-to-V1 comparison.

2026-12-08, Request 2: treat contract wording as a description or prescription for the baseline, not evidence that the operator wants that transition. Use the actual clicked command, recipient and resulting archive, table or attempt to distinguish necessity from policy. In particular, keep browsing during Sampling (D1) independent of selection at physical Resume (D6); neither choice authorizes the other.

2026-12-09, user approval: D1B and D11B bind Sampling and Generate to the original path/source, independent of browsing. D2B excludes Dry Run and Sampling in both orders, including paused playback and pending installation. D3C requires a connected RSI socket; there is no archive-only Sampling. D4A/D13B retire the previous idle job at admission for Calibration, Scan and Chamfer. D8C makes preparation all-or-nothing through publication and confirmation; failed preparation leaves no new job or successful sampled archive, even if cleanup itself fails. D12B retires an idle prepared job on disconnect, preserves its completed archive and requires new Sampling after reconnect.

2026-12-09, user approval: D5C removes dedicated source monitoring and persistent error latching during modal Scan review, retaining target identity and placement-commit checks. D6B identifies and resumes the original interrupted attempt independently of selection. D10B blocks mode/submode switches and modifications to executing inputs, including during pause, not browsing. D7C removes the dedicated RSI test LIN implementation, UI, contracts and active `RSI_Probe_Check.src/.dat` in the target; retain production mechanisms. D14 requires programmatic stopping of actual robot motion and correct termination, not only revocation of RSI corrections.

2026-12-09, user approval: D9C makes successful Sampling mean prepared for execution, subject to current device conditions and continued job validity. Check preparation facts when available and mutable conditions at dispatch; do not retain a second trajectory-category or parameter filter for supported jobs. Calibration requires previously measured SPH25 and EG22 placements. Internal/External Chamfer concerns TCP orientation relative to the local edge frame, not edge shape or Intersect Selected. Physical machining of intersection-derived edges and planar G1 Scan remain deferred. Support executable Sphere Scan with its predefined trajectory and selectable Search Feed, without picking contact points; support selectable Search Feed for executable planar Scan as for Calibration.

2026-12-09, Request 3 assessment: retain V1's nine logical responsibilities, not nine new targets. Give Job Control one preparation/attempt owner; keep device confirmation, archive commit, actual target placement commit and UI selection with their respective owners. D15 and D16 were open at that handoff. The current completion action and retry policy remain comparators for the approvals below.

2026-12-09, user approval: D15B keeps any subsequent operator selection when Generate completes; without a later selection, select the accepted path. W owns this choice, not P or M. D16C blocks the next Machining Start until the preceding execution writer finishes. On failure R discards the failed record; W reports the error in the Status Bar and ordinary eligibility resumes. Remove Machining retry, its stored snapshots, API, UI states and dependencies. Keep probe archive Retry/Cancel, failed Sampling cleanup and unconfirmed robot termination/release independent.

2026-12-09, Request 4 assessment: recommend the revised nine logical owners and one cross-workflow preparation/attempt owner, without new build targets. Price V1 as documented, charge shared preparation and each deletion only once, and leave the installed stop interface unpriced rather than claiming that removing a desktop guard delivers it.

## Outcomes & Retrospective

Requests 1–4 complete. The [approved graph and module map](../docs/studies/modular_architecture/11_ROBOCRAP_QML_CPP_STAGE_1_ASSESSMENT.md#request-3--approved-target-graph) identify the owners and failure behavior. The [Request 4 ledger and recommendation](../docs/studies/modular_architecture/11_ROBOCRAP_QML_CPP_STAGE_1_ASSESSMENT.md#request-4--reduction-estimates-and-recommendation) separate the two baselines. For the priced portions only: tree to V1 ranges from 4 C++ lines of growth to 22 saved (QML unchanged); same-behavior V1 revisions range from 3 C++ and 2 QML lines of growth to 25 C++ and 4 QML lines saved. Approved product removals are separate, not an architectural dividend. Neither comparison establishes a positive whole-product reduction. The unpriced costs are chiefly the V1 interfaces, restart/cleanup and edit protection, and the actual program-stop/termination exchange. Normal completion, a later selection, disk failure and unconfirmed termination distinguish the recommended owners without operating the cell.

Request 3 changed two existing Markdown files only. At entry and handoff, respectively, study 11 has 174/128 and 281/206 physical/nonblank lines; this plan has 127/69 and 141/76. These are documentation counts, not architectural savings. No production, build, tooling or controller file changed.

Request 4 updated the same two Markdown files: study 11 grew from 281/206 to 332/242 physical/nonblank lines; this plan from 141/76 to 151/81. The added text records the decisions, the reduction ledger and its evidence. C++, QML, build inputs, controller files and tooling are unchanged. Static source and Git diff review only; no build, run or hardware check.

## Context and Orientation

The working directory is the RoboCrap repository root. The product includes a desktop application, an ISPSoft programmable logic controller (PLC) program and KUKA controller programs written in KRL. Assess production C++ and headers under `src/` and QML under both `qml/` and `src/`, including `src/application/qml/`. Inspect PLC/KRL interfaces only when an external consumer, file, command, acknowledgement or timing rule constrains a desktop choice. Do not redesign either controller. Before reviewing any KRL code, read `../manuals/KUKA/KRL_IO_NOTES.md`.

A *capability* is a result the operator needs, such as identifying the prepared job for a selected Scan path. Storing that job number on the path is one implementation, not the capability. A *UI state graph* describes distinguishable situations and how a user action or system event changes them. “Prepared” must say **what** is prepared, **for which path**, what the operator can see or do, and what remains true after failure. Do not represent every combination of unrelated switches. Include an internal distinction when it changes a command, visible result, external effect or required exchange between modules.

Use the following repository sources for different purposes:

1. `docs/studies/modular_architecture/01_MODULAR_ARCHITECTURE_RESEARCH.md`: use the fixed definition in §2. A module is an identifiable unit of implementation at the chosen scale with coherent responsibilities, capabilities it provides and conditions it relies on. Apply §§3–4 and 8–9: identify who owns each changeable decision, what clients must know, and what a change costs on the same scenarios. A directory, CMake target, sequence of calls or diagram arrow does not determine the answer.
2. `docs/studies/modular_architecture/08_ROBOCRAP_QML_CPP_VARIANT_1_SNAPSHOT.md`: V1 is a **proposal** for nine modules: Operator Workspace, Workcell Model, CAD & Visualization, Motion Planning, Job Control, Device I/O, Run Records, Geometry and Robot Kinematics. Its matrix identifies 25 directed internal client/provider pairs and 39 entries for operations, events or types. Use the matrix, operator walkthroughs and Q1–Q6; the older F-numbered flow list uses a different counting convention.
3. `docs/studies/modular_architecture/09_ROBOCRAP_QML_CPP_VARIANT_1_BOUNDARY_REVIEW.md` supplies traces for individual contracts. `docs/studies/modular_architecture/10_ROBOCRAP_QML_CPP_VARIANT_1_FINAL_REVIEW.md` supplies recommendations and competing explanations to test, not conclusions to adopt. Reuse an uncontested trace by reference. Verify claims about today's implementation at the current producer and consumer; follow additional writers, failure paths and UI bindings where they can change a judgment. Distinguish “reported in snapshot”, “verified in tree” and “observed in a documented run”.
4. `AGENTS.md` supplies explicit constraints. Use `docs/code_context/APP_DESCRIPTION.md` for the operator workflow and `docs/WORKFLOW_VALIDATION.md` for observations, distinguishing confirmed runs from regression scenarios and deferred questions. Read the relevant sections of `docs/code_context/AGENT_CONTRACTS.md` or `docs/code_context/ARCHITECTURE.md` for a specific constraint or dependency. Existing class ownership, call order and control availability alone do not establish product intent. The older BIG_REVIEW documents are optional.

The historical graph archives both current Chamfer geometries; that rule is **not** the target. For a supported workpiece-bound cut, retain current measured Precise placement, the exact v3 job, independent entry and exit staging poses (PsIn/PsOut), one confirmed prepared stream, v2 reader compatibility and physical Start at stage 9 M6 in AUT EXT (Automatic External mode). Do not classify Internal/External from a straight edge, a hole or its acquisition command. Keep offline geometry, generation and preview distinct from connected executable Sampling. No successful archive-only outcome for a deferred route. Tool calibration and force correction remain outside stages 7–8. Preserve stable panel, control and viewport layout under ordinary state changes. PLC/KRL traces constrain desktop contracts; D7C and D14 describe a required removal and external capability, not authorization to edit or operate a controller in Stage 1.

## Plan of Work

### Request 1 — Establish the baseline without rebuilding 08–10

Create `docs/studies/modular_architecture/11_ROBOCRAP_QML_CPP_STAGE_1_ASSESSMENT.md`. Begin with a scope and evidence note, a capability and transition register, and an index into 08–10. Record the source revision and relevant uncommitted inputs; a Git revision alone does not identify a dirty working tree. Map the documented operator workflows to needed results before assigning modules: include workspace selection and editing, device status, path generation and preview, preparation, supported execution, result review and recovery. Distinguish Calibration, planar and sphere Scan, internal and external Chamfer, and controller-initiated capture where their outcomes differ.

Give each consequential transition a stable reference in the study. Record the operator's goal, starting state and selected object, action or system event, conditions, next state, visible outcome and persistent or device effect. Show relevant rejection, interruption and recovery paths, not just success. Distinguish a required result or explicit rule from an observed interaction, an implementation-only step and unresolved intent; cite the basis for each distinction. Follow QML availability, text and selection through C++ guards and notifications where the apparent UI state might not describe what execution accepts. Inspect component definitions and their custom bases when appearance or sizing is at issue.

**Handoff and acceptance:** every V1 module and Q1–Q6 has a route to a capability, transition or non-UI consumer. Index the 25 pairs using 08/09 identifiers, marking where a source recheck is needed and why; do not produce 39 duplicate narratives. A reader can trace, for example, choosing path A, starting Sampling, selecting B and selecting A again, and tell which evidence establishes the outcome versus which establishes a requirement. A gap in evidence is a recorded gap, not an invented transition.

### Request 2 — Compare current and alternative UI state graphs

Extend the same transition register with alternatives. Start with Q1–Q6 but also examine the workflow for **incorrect, inconsistent, redundant, unnecessarily complex or missing** states or transitions that affect desktop ownership, data exchange or code size. Look for an enabled command the receiver rejects, states that differ only by a copied flag, and failures with no way to recover. These are search questions, not assumed defects. Check whether a proposed action is actually possible: for example, a modal result window and a background file change permit different events. Do not mistake absence from a particular run for an impossible transition.

For each material finding, use the same starting state and event sequence to show the current outcome and a concrete alternative graph, as changed rows rather than a second full inventory. Say which states or transitions are merged, split, added or removed; which distinctions and checks remain; who would no longer need to know about an event; and exactly what changes on screen, on disk or at a device. Compare both orders when actions overlap. For example, contrast a change that only removes duplicated selection tracking with one that lets Sampling of A continue while the operator inspects B. The second may change the result of the same clicks even if every control looks identical.

**Handoff and acceptance:** each consequential finding has a cited event sequence, its impact on a boundary or implementation, and a disposition: preserve, simplify with the same observations, or propose a product decision. Where the intended result is unclear, give the precise decision, competing observable outcomes and affected consumer. Carry a behavior-preserving choice forward for comparison. Record where a suspected problem was ruled out rather than requiring a finding in every category.

### Request 3 — Test the boundaries and the recommendations

Start from Request 1's graph and apply the approvals in the Decision Log. Record the transition IDs, before/after outcome, prerequisites, deferred routes and three required functional additions in the study. Use the resulting graph as the basis for the recommended architecture, not a side option. Keep unapproved alternatives conditional; never let their assumed effects remove an owner, check or exchange from the recommendation.

Use the capability and transition references to assess all nine V1 modules against 01. For each disputed data item, trace who creates it, who may change or invalidate it, who reads it, and how readers learn of changes. Distinguish a command from a returned value, notification or shared type. Compare the smallest credible alternatives on the **same** operator tasks and failure cases. Keep, merge, split, remove or reassign a responsibility as the evidence warrants; neither nine modules nor one module per workflow is a target.

Give every substantive recommendation in 10 a source-backed disposition: accept, revise, reject or conditional, with a reason. Cover the body as well as the opening table: prepared job versus displayed path; job execution versus collection, archive closure and retry; Refine Job matching and legacy data; grid checks and persistence; Generate replacement; Dry Run dispatch and mode differences; execution permission versus button state; live file integrity versus archive and protocol types; geometry and kinematics; Q1–Q6 and the proposed overall partition. Assess compound recommendations separately when the evidence or verdict differs.

Independently look beyond those recommendations. Use the graph to find repeated decisions across QML and C++, duplicated ownership and notifications, forwarding-only interfaces, or an entire exchange that the operator result does not require. Compare a credible different partition or allocation against V1, including what it would duplicate or make harder. For each candidate, identify the production code that could disappear and the replacement work on **both** sides now, while the trace is open. Do not estimate savings merely from a shorter path in a diagram.

**Handoff and acceptance:** the study contains a proposed module and data-flow map, the alternatives considered, and the 10 recommendation index with reasons and source anchors. The map names each owner's responsibility and each consequential exchange's producer, consumer, data, trigger and failure behavior. Every V1 entry is retained by reference, changed, removed or identified as unresolved; do not lose non-UI or external consumers. Trace every approved change to the map, including a reason when it needs no contract change. Show unapproved options separately against their Request 2 transitions. A reader can explain why a proposed boundary survives an error or retry, not only why it serves the successful case.

### Request 4 — Reconcile savings and recommend the Stage 1 design

Use one reduction table in the study. Keep two explicit comparisons: **current working tree to V1**, then **V1 to each proposed revision**. In each row identify the baseline, candidate, source spans or symbols, work removed, work retained or moved, and work added on each side. Include declarations, helpers, adapters, callers, QML bindings, notification and error/recovery paths. Keep C++ and QML quantities visible separately; do not credit documentation, build-target reshuffling or future Stage 2 cleanup. Report changed build inputs separately if a design requires them.

Define positive net saving as removed production lines minus added production lines under one stated counting convention. Distinguish measured existing physical/nonblank lines from estimated replacement lines; state whether comments count. Use a defensible range when endpoints have a basis. When V1 leaves an interface unspecified, explain which implementation choices bound the result or why the sign or size is unknown. A call-site count or the whole length of a touched function is not a deletion count. Mark shared code once, identify mutually exclusive options, and sum only compatible, non-overlapping changes. Separate unconditional savings from those requiring a product decision.

**Handoff and acceptance:** recommend boundaries for the approved graph, including D15B focus and D16C execution-archive completion without Machining Retry. Keep current-to-V1 priced against V1 as documented. For V1-to-revision, distinguish (1) architectural savings for the same behavior, (2) removal/replacement and necessary costs of approved graph changes, and (3) **separate functional-addition rows** for executable preset Sphere Scan with Search Feed, selectable Search Feed for executable planar Scan, and D14 programmatic Stop Machining/termination. Count shared preparation code once; do not credit deleting a PC guard as delivery of an unimplemented device capability. Separate external controller/PLC work or unknown cost from desktop C++/QML. Keep unapproved alternatives outside totals. Give the best supported net reduction or its limits for both comparisons. Explain why the preferred design beats the strongest alternative or why evidence does not distinguish them. Demonstrate the result on a normal sequence and a distinguishing refusal, interruption or recovery. Leave Stage 2 with decisions and uncertainties, not an implementation patch or a promise of measured savings.

## Concrete Steps

Run each request from the repository root. Read this plan and the existing portions of the study first. Examples of read-only commands for locating existing evidence are:

    git rev-parse HEAD
    git status --short --untracked-files=all
    rg -n '^#{2,4} ' docs/studies/modular_architecture/08_ROBOCRAP_QML_CPP_VARIANT_1_SNAPSHOT.md docs/studies/modular_architecture/10_ROBOCRAP_QML_CPP_VARIANT_1_FINAL_REVIEW.md
    rg -n 'setScanSamplingInput|samplingInput|Sampled job|geometryRows' src qml

The last search is a starting point for the sampled-job example: it should locate path storage and writes, construction of the Properties row and the QML consumer. Follow references to actual declarations, callers and notification paths before assigning savings. For other cases use their own symbols from 08–10. Apply repository search exclusions for build, libs, python and old-prefixed directories. Do not count generated or vendored files.

At the end of each request update the study and this plan's living sections. Record the completed section, unresolved questions and their affected rows. Use `git diff --check` and `git diff -- <path>` for tracked changes, and read new files directly because ordinary Git diffs omit them. No staging, commits, source edits, builds, tests, simulations, launches or live hardware operations are part of this assessment.

## Validation and Acceptance

Validate the **assessment**, not the running application. A reader must be able to start with a proposed saving, find its comparison baseline, inspect the disappearing and replacement work, and follow its transition back to a required operator result or conditional product choice. In the reverse direction, a reader starting with a required result must find its owner, normal and relevant failure behavior, and the UI or external consumer that receives it. An alternative that removes the “Sampled job” row is observably different from one that changes where the displayed number comes from; the study must not give them the same verdict. Each milestone's acceptance above is independently reviewable before the next request.

## Idempotence and Recovery

All four assessment requests are complete. For Stage 2 use the approved graph and Request 4 ledger as design inputs; this assessment does not authorize implementation. Extend existing entries by their references rather than creating duplicate traces or totals. If the tree has changed, recheck only the evidence and conclusions affected by that drift; record which links changed. If evidence conflicts, retain both sources, identify what the difference changes and continue with explicit alternatives. Do not silently decide product intent or pause unrelated work for a product decision.

## Artifacts and Notes

The only new assessment artifact during execution is `docs/studies/modular_architecture/11_ROBOCRAP_QML_CPP_STAGE_1_ASSESSMENT.md`. Keep state and boundary evidence, recommendation verdicts, estimates and the final design in that study. This file under `plans/` carries the execution sequence and handoff status. Leave 01 and 08–10 unchanged.

## Interfaces and Dependencies

Stage 1 adds no C++ or QML API, build target, tool or controller dependency. The handoff between requests is the study itself: Request 2 annotates Request 1's transition references; Request 3 cites those references in its contract decisions; Request 4 prices those decisions without charging a second time for the same deletion. If a later trace disproves an earlier premise, correct the original entry and its dependents rather than writing a competing account.

Revision note (2026-12-08): initial plan. The separate state-graph comparison makes changes to operator behavior visible before module selection and code-reduction estimates.

Revision note (2026-12-08): updated Requests 3 and 4 to use explicitly approved graph changes in the recommendation and its estimate; recorded the Request 1 baseline and stopped before the alternatives comparison.

Revision note (2026-12-08): recorded the Request 2 evidence and decision handoff. Left the operator choices open rather than settling disagreements between the contracts and the source on the user's behalf.

Revision note (2026-12-09): recorded the user's target graph and completed Request 3. Replaced conflicting archive-only, route and retirement assumptions for the target without rewriting the historical comparison. Reserved separate accounting for the three required functional additions at that handoff.

Revision note (2026-12-09): recorded D15B/D16C, updated the affected target contracts and completed Request 4. Study 11 now owns the two-baseline estimate, its limits and the Stage 2 recommendation.
