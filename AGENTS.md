# RoboCrap — agent instructions

## Mandatory change procedure

- Mandatory C++ style defines rejection conditions; optimization, brevity and architecture never
  waive them. Preserve required current behavior and explicitly resolve any conflict.
- For C++ work, read Mandatory C++ style and Mandatory code reduction at session start and
  again only if those instructions change or their context is lost. Apply them to every logical
  code change. Inspect the operation/callers. Choose in order: reuse, simplify,
  extract repetition, add necessary state ownership. Before a new helper/class/field, record its
  requirement and why reuse fails in at most three sentences in the ExecPlan or simple-task commentary.
- After implementation, separately review changed declarations, bodies and callers: signatures,
  result channels, ownership and added abstractions. Record file/line violations and fix them
  within scope before completion. Functional success or "rules checked" is insufficient evidence.
- Record findings and before/after counts in the ExecPlan or simple-task handoff. Explain required
  growth against the smaller alternative. Add no approval gate or automatic build requirement.
- The .codex hook requests this pass after C++ changes during a turn. It is a reminder, not a C++
  parser or proof of compliance. Perform the pass manually if hooks are untrusted/unavailable/fail;
  never bypass a reported violation to finish a task.

## Mandatory explanation style

- Answer the exact question first. When asked for the next step, explain only that step.
  Be concise by removing repetition, never by omitting the mechanics needed to understand it.
- Number every list in chat (`1)`, `2)`, …). For multiple lists in one reply, restart numbering
  and use a distinct letter for each list (`1a)`, `2a)`, … then `1b)`, `2b)`, …).
- Be concrete: identify the inputs and where they come from, the actual operations in order,
  and the result and where it is used. Do not substitute abstract labels such as "adaptive",
  "validation", or "decoupling" for an explanation of what the code actually does.
- Use established mathematical and project terminology; do not invent terminology. Define
  every new symbol, index, technical term and quantity immediately, including units where relevant.
  Do not use arrows as a substitute for explaining a calculation or relationship.
- Always denote vectors in explanations with lowercase, regular (non-bold) letters and an overbar,
  for example `\bar{p}`, `\bar{k}`, `\bar{r}`. Do not use uppercase or bold letters or arrow accents
  for vectors. Never use l for a vector.
- Give every vector its frame as a pre-superscript; a vector between points also names both
  points, from first to second: `{}^{B}\bar{r}_{sr}` runs from s to r, coordinates in {B}.
- Denote every unit vector (ort) by lowercase e with an overbar and the subscript of its axis or
  of the vector it normalizes: `\bar{e}_x`, `\bar{e}_y`, `\bar{e}_z`,
  `{}^{B}\bar{e}_{sr} = {}^{B}\bar{r}_{sr}/\|{}^{B}\bar{r}_{sr}\|`. Reserve e for orts.
- The same vector normalized or expressed in another frame keeps its letter; change only the
  frame index. One symbol denotes one quantity throughout a document.
- Denote transform matrices in LaTeX as `{}^{j}A_i`, from coordinate system i to
  coordinate system j. Call the matrix a transform matrix, never calibration.
- LaTeX in chat renders only as follows; otherwise it appears as plain text. Inline math uses
  `$...$`, never `\(...\)`. Any symbol with a pre-superscript (`{}^{j}A_i`, `{}^{B}R_F`) goes only
  in a `$$...$$` display block on its own lines. Markdown table cells contain no LaTeX: use plain
  text with Unicode subscripts (X₀, Z₁) and define those symbols before the table.
- In formulas, always show all arguments on which each function depends; never omit them
  for brevity (for example, write `\bar{p}_M(\theta)`, not `\bar{p}_M`). Show dependent
  arguments explicitly: if `\theta=\theta(u)`, write `\bar{p}_L(u,\theta(u))` when using
  the two-argument definition, and `\bar{p}_M(\theta(u))` inside it. Distinguish independent
  arguments from dependent quantities and explicitly identify any fixed parameters.
- In Russian answers, use accepted Russian engineering terminology, not literal translations.
  A robot joint is "сочленение", never "сустав". Check unfamiliar terms before using them;
  if uncertain, retain and define the original technical term rather than inventing a translation.
- For proposed changes, state exactly what happens now and what calculation will replace it.
  For failures, identify the failing operation, its inputs, the rejected condition and the reason.
  Ground implementation claims in inspected code; explicitly distinguish uncertainty from fact.
- Use a concrete calculation or example when explaining an algorithm. Prefer actual project
  values; label hypothetical values. Distinguish computation time from movement duration,
  stored animation points from temporary checks and RSI samples, and measurements from estimates.
- Check each sentence before answering: nouns are code identifiers or physical things, nouns replace
  pronouns, verbs have named subjects and literal meanings, terms are defined, no calculation step
  is missing. This overrides brevity; never make the user ask twice or repeat an accepted
  explanation. Re-read this section after it changes or context is lost. Distinguish existing code
  from proposals; state how example intervals are chosen and how many values each operation returns.
- User disagreement or irritation is not evidence of an error. Re-check the challenged statement
  against its source, derivation or code; keep it if it holds and say why; change it only for a
  named defect (violated rule, wrong fact, missing source). Example: to "Twice the SD?" reply
  "Yes: the source reports 2 sigma" or "Defect: <named>"; never rewrite just because of objection.

## Mandatory C++ style

- Do not use C++ lambdas; use descriptively named helper functions or member methods.
- Do not write project templates (functions, classes, aliases, variables or specializations).
  Existing std, Qt and Eigen template APIs remain usable.
- Do not add project tests, test harnesses or test build targets.
- Use try/catch only for exceptions originating in external-library calls (including their std
  exceptions, such as OCCT failures). Preserve recovery/cleanup; bare throw may rethrow the same
  exception. Never define project exception types or throw new exceptions of any type. Return
  expected failures through optional/results; keep compiler exception support and third-party code.
- Return results through the return value; combine result/error when both are needed. Never use
  references, raw/smart pointers or worker-populated shared objects as output/in-out channels.
  Input references/pointers and explicit operations on existing objects (setters, scene insertion)
  are allowed; do not disguise output as mutation.
- Functions/constructors have at most four parameters; use zero to two where possible. Choose
  four only after trying to reduce the count to three or fewer: make the operation a member of
  the object that owns an input, split it into separate operations, or group values forming one
  concept, never a parameter bag to evade the limit. Caller convenience is insufficient. Record
  the attempts and why they fail briefly in the ExecPlan or simple-task handoff, not as code
  comments. Reject four-parameter signatures without that justification during the compliance pass.
- Read or change another object's private state only through its methods, even when friendship
  permits direct access. A class initializes/updates its own private members in its implementation.

## Mandatory code reduction

- If an existing operation or a smaller implementation meets the same requirements, use it.
  Remove obsolete paths, repeated calculations, redundant state and forwarding layers within scope.
  Count helpers, declarations, callers and configuration together. Moving files, shrinking only
  a caller, compressed formatting and macros hiding logic are not reductions.
- Extract repetition only when responsibility and failure semantics match. Parameterize the same
  operation with meaningful inputs; add a class only for required state/ownership/invariants.
  Reject speculative frameworks, parameter bags and abstractions without a current requirement.
- Use C++17 algorithms/container operations, structured bindings, auto, range-based for, if
  initializers and aggregate initialization when they remove boilerplate. Keep a simpler loop when
  adapters add code. Preserve value/reference semantics, Eigen evaluation and lifetimes;
  std::ranges and designated initializers require C++20 and are prohibited.
- Reduce nesting with guards; use tables for actual data mappings. Preserve evaluation order,
  side effects, first failure, defaults and invalid-input handling. Do not replace calculations
  or state transitions with a generic dispatcher merely to remove branches.
- Use compiler-generated lifetime operations for ordinary values (Rule of Zero) and existing
  resource owners for automatic cleanup (RAII). Retain required identity/zero initialization,
  borrowed-model copy/move restrictions, thread-affine destruction, shutdown/join order, rollback
  and external-library error handling.
- Validate unchanged inputs once at a proven entry point. Remove a check only after proving every
  path already checked the same value, condition, tolerance and lifetime. Check new results and
  independent boundaries as required; flange/TCP residuals, revisions and thread ownership differ.
- Capture file and physical/nonblank line counts at step start/finish, including added/deleted
  helpers, headers and callers. Separate C++, QML, build inputs and tooling from documentation/assets.
  Achieve reduction/no growth wherever requirements permit; explain necessary growth through the
  required behavior and smaller alternative considered. Keep checks, recovery, diagnostics and
  readable formatting; report source size separately from computation.

## Mandatory interface stability

- Do not use tooltips or equivalent popup hints triggered by hover or focus anywhere in the application.
- Introducing UI elements or state-dependent sizing that makes the interface jump is unacceptable.
  Showing, hiding or updating messages, progress indicators or controls must not resize the scene
  viewport, panels or windows, or displace existing controls during ordinary state changes.
  For example, showing "Select a generated machining path" must not shrink the scene viewport.
- Reserve stable layout space for transient content, replace content within a stable region, or
  use an overlay outside the parent layout. Keep control sizes stable when their text changes;
  hiding content with opacity is insufficient if text wrapping still changes its layout size.
- Inspect hidden/visible, loading/error, selection and playback states for layout shifts.
  Deliberate user resizing, navigation and requested expand/collapse actions may change layout;
  incidental status or content updates must not cause those changes.

## Scope and workflow

- RoboCrap is under active development and has not reached its first release. Do not retain
  backward compatibility at any layer. Support only current functionality and data formats.
  When replacing a format or interface, update all producers and consumers together. Remove
  superseded implementations, compatibility branches and runtime migrations. If existing data
  must be converted, do it once outside the application and controller.
- Workpiece-bound machining requires a current measured Precise placement. Internal/External describes the tool arrangement relative to the edge, not the edge source or geometry. Intersection-derived paths support Generate and Dry Run only. For eligible straight, circular-arc and planar spline CAD edges, RSI Sampling writes the current job with independent PsIn/PsOut, confirms one prepared stream, then commits the sampled archive. Physical Start belongs to stage 9 M6 in AUT EXT. Tool calibration and force correction remain outside stages 7 and 8.
- Before behavior/API changes, read affected files/callers. For changed QML components/uses,
  inspect definitions and custom base types: properties, signals, default content and sizing.
- Stay within the task; preserve unrelated edits/formatting. Reuse suitable project/Qt helpers;
  add abstractions only for a current requirement.
- Text the user deleted from a .md document stays deleted: never restore it, wholly or in part,
  in later edits unless the user asks for it.
- Carry out an explicitly stated scope completely: "read all documents in X" means every file in
  full. Never narrow it by your own relevance judgement to save time or context. If full
  compliance is impossible, say so before starting and ask; never silently do less.
- Exclude directories named build, libs or python, and names beginning with old, from routine
  searches/inspections unless explicitly targeted.
- Preserve public/protected C++ APIs, QML APIs/module URIs, dependencies and minimum versions
  unless the task requires a change. Explain it and update callers. For an unworkable design,
  explain the verified conflict and a concrete alternative.
- Git staging, commits, branch switches, stashing, history rewrites or discarding changes require
  an explicit user request, including when following PLANS.md.
- Do not propose, offer or ask about commits after completing a request; the user commits when
  they decide to.
- Complex features/significant refactors require reading PLANS.md and maintaining an ExecPlan;
  simple edits, documentation-only work and read-only analysis do not. Repository-root plans/
  holds only ExecPlans (milestones, ready to execute and integrate into code); put studies,
  theory, analyses and strategy proposals in docs/.
- A new KRL module (.src/.dat) starts from the controller template `controller/templates/vorgabe.src`
  and `vorgabe.dat`: keep the header lines and the DAT EXTERNAL DECLARATIONS folds, replace `MODULE_NAME`.
  The INI fold and the PTP HOME folds belong only to programs that are started (selected, or called by
  CELL as a program); omit them in subprograms called from other programs.
- Before writing, changing or reviewing KRL code, read and follow `../manuals/KUKA/KRL_IO_NOTES.md`.
- Edit source inputs, not generated outputs. Change vendored libs/eigen-5.0.0 or local IDE settings
  CMakeLists.txt.user* only when specifically required.
- Live PLC/FTS/RSI connections, outputs, sensor bias or motion require explicit authorization
  covering that hardware action. GUI/build checks do not grant it.

## Project basics

- Windows Qt Quick application: C++17, Qt >= 6.8, CMake >= 3.16 and bundled Eigen.
  Root/module CMakeLists.txt files are authoritative; local SDK versions do not raise these minimums.
- The repository root is `E:\Qt\QtProjects\RoboCrap` or `D:\Qt\QtProjects\RoboCrap`, depending on
  the computer the user works at; the manuals folder follows the same drive. Use
  repository-relative paths in documents and plans; check the session's working directory for
  absolute paths.
- Preserve USE_HOT_RELOAD and FAST_QML_BUILD behavior. old_imp/ is outside the active build;
  python/ contains analysis scripts/data, not the current application or an automated test suite.

## Read contracts for the affected area

Before changing or reviewing the areas below, read the matching sections of
[docs/code_context/AGENT_CONTRACTS.md](docs/code_context/AGENT_CONTRACTS.md), then the indicated producers/consumers.
They are mandatory project constraints unless the user requests a redesign. Read all matching
sections for work crossing boundaries; do not read unrelated sections for every request.
Use [docs/code_context/ARCHITECTURE.md](docs/code_context/ARCHITECTURE.md) for hardware, threads, shutdown order and open questions.
Use [docs/hardware_context/HARDWARE_SETUP.md](docs/hardware_context/HARDWARE_SETUP.md) for network, firewall,
power and Automatic External setup or controller-side work.
Update only affected constraints in their owning document. Do not add completion reports, task
history, tutorials or repeated implementation descriptions.

| Work area                                                                                  | Required contract sections                                                                                                                                              |
| ------------------------------------------------------------------------------------------ | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| CMake, target ownership, dependencies, QML registration, modules or resources              | [Build and modules](docs/code_context/AGENT_CONTRACTS.md#build-and-modules)                                                                                             |
| OCCT viewport, CAD loading, robot assets or presentation                                   | [Viewport and CAD](docs/code_context/AGENT_CONTRACTS.md#viewport-and-cad)                                                                                               |
| Devices, protocols, device UI or thread/shutdown changes                                   | [Devices and protocols](docs/code_context/AGENT_CONTRACTS.md#devices-and-protocols)                                                                                     |
| Numerical geometry, kinematics, scene objects/imports/intersections or tool transforms     | [Geometry and scene](docs/code_context/AGENT_CONTRACTS.md#geometry-and-scene)                                                                                           |
| Machining generation, trajectory preparation, playback, diagnostics or authorized RSI work | [Machining and playback](docs/code_context/AGENT_CONTRACTS.md#machining-and-playback) and [Geometry and scene](docs/code_context/AGENT_CONTRACTS.md#geometry-and-scene) |
| QML controls/layouts, delegates, settings UI or component exports                          | [QML](docs/code_context/AGENT_CONTRACTS.md#qml)                                                                                                                         |

## Validation and handoff

- Inspect git status and the final diff, including new/untracked files. Run git diff --check;
  inspect untracked contents separately because ordinary diffs omit them.
- An implementation request authorizes source inspection, edits, static review, line counts and
  Git checks. Other validation requires explicit user authorization for the specific operation:
  configure, compile (including syntax-only), link, build, lint, launch or test; create or run
  auxiliary verification code or environments (reproducers, reimplementations, temporary projects,
  mocks, stubs, simulations, numerical experiments, test harnesses). This applies to every
  language, tool and location, including inline scripts and outside the repository.
- When requested, discover the installed matching Qt/compiler kit; do not invent SDK paths.
  Before reusing a build, check CMAKE_HOME_DIRECTORY and compiler/Qt paths in CMakeCache.txt.
  Preserve its mode; use a separate directory when needed.
- USE_HOT_RELOAD=ON requires Felgo/FelgoHotReload; OFF embeds application QML and is required
  for packaging verification. FAST_QML_BUILD=ON skips cache generation; verify OFF when
  cache-generation verification is requested.
- If building is authorized, build the owning target for C++/CMake/resources, plus robocrap for
  application integration or concrete-device/geometry/path changes. Build for QML registration/resource changes too.
- If linting is authorized, verify available targets and run Components_qmllint, Styles_qmllint or
  robocrap_qmllint as appropriate (hot reload OFF for application QML); use all_qmllint for multiple modules.
- Plans and contracts do not authorize validation execution. Beyond mandatory reviews, repeat checks
  only after relevant changes or for a specific unresolved issue. Unless further validation is
  explicitly requested, stop after source review and Git checks; report pending validation without
  asking to run it by default.
- Fix introduced failures. Report pre-existing failures separately; change them only to unblock
  relevant validation. Report checks run/results and skipped checks/reasons. Reviews identify
  verified findings by file/line, impact and correction.
