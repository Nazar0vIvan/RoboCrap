# RoboCrap Big Review — Stage 1: baseline inventory

**Stage 1 is complete. Stage 2 has not started.** The pinned Git tree contains **9,900 paths**; all have exactly one inventory disposition. The native PLC project decodes to **115 additional source/structure files**, recorded separately. No finding, deletion candidate, implementation priority or measured saving follows from these counts.

Use the [methodology](BIG_REVIEW_PREPARATION.md) for the five-stage procedure and [BIG_REVIEW_INVENTORY.tsv](BIG_REVIEW_INVENTORY.tsv) for path-level evidence. The inventory is the coverage record; subsequent packets should reference its keys, not reproduce it.

## What was measured

| Input | Actual identity and boundary |
|---|---|
| Git | `pre-big-review` tag object `063e319f0bf5766f438a6e0026b5788b1118f476`; peeled commit `5c9e84ad9053cd25e73b0c80d698d2ac90ba3082`; tree `904d2846c4634c076d99e2b605dae07ee51fcb98`. Local `master`/HEAD matches. No implementation overlay was selected. At Stage 1 entry only the untracked preparation document was reported. Neither that document nor either Stage 1 output is in the denominator. |
| PLC | Native Git tree `9f8b563e917798ed96c5d18649535820d56ab2cf`; pinned bridge blob `4cdabcd9c56d26e6e4520026e180cdbaf6925d8e`. All 17 native paths were materialized from blob bytes in a new temporary directory. The bridge hashes 15 native inputs; the two excluded backups are still inventory members. Packed ISP SHA-256 `44d58d59b746edaef7fc3a6ef00950b792d1936d84ec967884e994e5762e7421`; decompressed source SHA-256 `7030e4bda7feb64293b2b374e3eb230c867e267338d0005f1ff2ea54c061b0fb`. |
| Export identity | `%TEMP%/RoboCrap-stage1-6e39rl3d/decoded`, schema `ispsoft-bridge-v2`. All 115 file hashes equal `state.json`; all 15 native hashes equal the corresponding Git blob contents' SHA-256. Bridge status: no native/text changes or conflict. The preparation export has **identical decoded hashes**. Six checkout companions (`logfile.txt`, `.dlhw`, `.etg`, `.ex`, `.ini`, `.tag`) had CRLF where Git stores LF; removing CR before LF reproduced each blob exactly. This is a byte-level difference despite clean Git status, not a PLC logic difference. |
| Sources outside the pin | Accepted correction source supplied as `D:/BIG_REVIEW_PREPARATION_REVIEW.md` (the supplied filename has no “(1)”); SHA-256 `5f66ea22e7bde0edaeea2646ea279d18755fcbb5677c5aa2f16f52463846804f`. [KRL I/O notes](../../manuals/KUKA/KRL_IO_NOTES.md), KSS 8.3.31, SHA-256 `583ff8575409d515696d6dcb61a1bfae60ec190af2ceab60f80c5ec618d407a4`. No installed image or ignored execution archive was used as source-size or equivalence evidence. |

### Coverage ledger

The UTF-8 TSV uses `(origin, path)` as its key. A `git-blob` row identifies one file by Git object ID; a `git-tree` row identifies **every descendant** by subtree ID, count and the sum of uncompressed blob sizes per path. A `plc-src` row uses a path relative to the export's `src/` and SHA-256 of its bytes. Sorted path order within Git, then within PLC, keeps repeat comparisons stable. `packet` is initial ownership; `interfaces` lists packets to consult, **not** verified dependencies, required edits or a claim that review has begun. A dash in a line column means **not measured as source**, not zero lines.

**Coverage equation:** 301 individual Git paths + 9,599 descendants of 15 disjoint grouped prefixes = **9,900 files / 294,317,501 bytes**. The 316 Git rows plus 115 decoded rows produce 431 ledger rows. Git path counts, including both IDE suffix files and the root-level `.md`, reconcile to `git ls-tree`. No repository path was inferred from the independent review's ZIP.

| Initial owner | Git paths represented | Accountability |
|---|---:|---|
| P1 — composition, UI and registration | 110 | Main, QML, CMake/source lists, module registration and resource mappings. Consult P4 for Dashboard commands and P2 for CAD deployment. |
| P2 — scene, CAD and placement | 78 | Scene/viewport, CAD reader and converter, geometry inputs and deployed assets. Hand off generation or persistence symbols to P3/P5. |
| P3 — numerics, generation and playback | 60 | Geometry, kinematics, trajectories and application-side generation/robot playback. P4 owns acceptance of a prepared execution. |
| P4 — devices and execution | 24 | Device implementations/runners, preparation, execution and configuration. P1 owns the UI binding; P5 owns recording. |
| P5 — persistence and offline tools | 33 | Settings, archives, analysis and conversion scripts, 14 force datasets and PLC decoder tooling. |
| PLC / K — controller packets | 17 / 34 | PLC owns the native set **plus** the 115 separate decoded rows. K owns 15 active KRL files, 8 RSI-directory files, 2 templates and 9 historical snapshot files. |
| REF / X — evidence / excluded | 43 / 9,501 | REF: documents and figures, not runtime code. X: 9,492 vendor paths, 5 retired QML files, 2 agent-tooling files, 2 IDE files. Vendor source is not reviewed; project-owned integration is. |

The TSV groups datasets, fonts, icons, CAD assets and historical snapshots because their payloads do not need per-file architectural judgments. The owning packet still reviews the source of their names, layouts and use. **Packaging exception:** `resources/qrc/icons/create_edge.svg` belongs to the icons subtree but is not in the QRC list. Do not remove it or count it a second time. Ignored builds, records and local settings outside the Git tree do not enlarge the pin; a later claim that depends on one must identify its actual version/hash.

## Baseline measurements

Counts are physical lines / nonblank lines, comments included. Sizes come from **blob or export bytes**, not a PowerShell display or a checkout with converted line endings. Count each path once, even when two paths have identical content. The TSV stores bytes as well as both line counts for each measured file.

| Git role | Files | Physical | Nonblank |
|---|---:|---:|---:|
| PC C++ implementation / headers | 61 / 79 | 17,756 / 5,638 | 15,904 / 4,841 |
| Application QML / reusable module QML | 24 / 20 | 4,917 / 982 | 4,347 / 814 |
| CAD converter C++ | 1 | 45 | 40 |
| Analysis and conversion Python / ISP bridge | 5 / 1 | 1,555 / 392 | 1,329 / 305 |
| CMake / QRC and qmldir manifests | 12 / 5 | 582 / 81 | 545 / 77 |
| Settings / device defaults / hot-reload config / Git rules | 8 / 1 / 2 / 2 | 2,002 / 44 / 29 / 15 | 2,002 / 44 / 29 / 14 |
| Active KRL SRC / DAT | 11 / 4 | 954 / 79 | 886 / 73 |
| Editable RSI models / Ethernet field configuration | 2 / 1 | 734 / 34 | 734 / 34 |
| **Above: implementation, tools and inputs** | **239** | **35,839** | **32,018** |
| KRL template files / RSI layout files / generated RSI runtime XML | 2 / 2 / 2 | 50 / 1,320 / 312 | 45 / 1,320 / 312 |
| Reference documents | 37 | 11,102 | 8,351 |

In all, 282 Git text inputs were line-counted (48,623 physical / 42,046 nonblank). The remaining 9,618 paths account for 290,936,054 bytes of vendor, native, asset, data, historical or local material. Their bytes and counts remain in the ledger, not in application source lines. The 17 native PLC files alone account for 259,460 bytes; that is **not** a measure of program complexity.

### Decoded PLC and controller graphs

| Decoded PLC role | Files | Physical | Nonblank | What is counted |
|---|---:|---:|---:|---|
| ST program/FB bodies / transition predicates | 24 / 6 | 508 / 6 | 462 / 6 | 2 ST programs, 22 ST function blocks (FBs); 6 distinct predicate bodies. No action bodies. |
| DUT / local symbol / global and system declaration files | 11 / 28 / 9 | 94 / 816 / 349 | 94 / 702 / 310 | 10 enum types, 1 structure. The global main table has 41 `VAR` records. Empty sections remain covered; system ranges are not executable ST. |
| Task definition | 1 | 15 | 15 | 1 active task, 5 scheduled program references. |
| LD network / SFC graph serializations | 3 / 1 | 126 / 139 | 122 / 139 | Serialized representation, not 265 lines of ST. Structural units below. |
| POU wrappers / ordering and folder indexes | 28 / 4 | 750 / 199 | 722 / 199 | Metadata used to reconcile program organization units (POUs), not additional program bodies. |
| **Decoded total** | **115** | **3,002** | **2,771** | **43,540 bytes**. Separate from Git and native totals. |

1. **PLC order and membership.** `Sections/POUOrder.txt` matches all 5 program and 23 FB definitions; each definition's section placeholders resolve exactly to its exported children. `DUTOrder.txt` matches all 11 DUT files. `TASK.txt` schedules **PCHandler, onLostConnection, ProbeMap, RobotIo, RobotHandler**, in that order. Being listed or scheduled is not proof every conditional path executes.
2. **Ladder diagram (LD).** Count literal `<NETWORK_START>` and `[LD_NODE]` records by POU. `FB_TRisingPulse`: 2 networks / 7 nodes; `ProbeMap`: 1 / 2; `onLostConnection`: 1 / 5. Total: **4 networks / 14 serialized nodes**. A node is not necessarily a branch or contact.
3. **Sequential function chart (SFC).** `RobotHandler`: **26 serialized nodes**, 4 distinct declared STEP symbols, **6 predicate definitions / 8 use sites**. Count `TRANS_NAME` definitions separately from nonempty `TRNA` records: `TR_Fail` is used 3 times, the other five once each. All uses resolve to exported predicate bodies. **0 action definitions / 0 bindings.** Jumps are not extra steps. No control-flow edge or branch count is asserted from unverified LD/SFC link codes; that interpretation belongs to the PLC packet.
4. **RSI graphs.** Namespace-aware XML counts from the editable `.rsi` models: **ProbeMotion 19 objects / 34 connections; ChamferMotion 18 / 32**. Count each `rSIElement` and each `rSIInPort/source/rSIOutPortMoniker` binding once. Runtime XML yields the same object-name sets and 34/32 input binding records; neither that count nor the diagrams prove signal, parameter or installed equivalence. Do not count the runtime graph as another authored model.

### Build, resources and named gaps

| Inventory reconciliation | Result; next owner where necessary |
|---|---|
| PC/CAD target source lists | 185 Git `.cpp`, `.h`, `.qml` files in `src/`, `qml/`, `tools/`; 183 distinct literal entries in their CMake source lists, all present. The two remaining headers are reached by includes: `stepimport.h` from `scenegeometry.h` and `occcontroller.h`; `stepreader.h` from `cadloadworker.cpp` and the converter's `main.cpp`. Included, not orphaned. P1/P2 confirm boundary behavior later. |
| QML and deployment | Both module `qmldir` files match their 17 Components and 3 Styles QML files. Application CMake lists 24 embedded application QML files; hot-reload config selects the same Main and declares the application and reusable module paths. Three QRC manifests resolve to 43 distinct payloads; the one unlisted icon is identified above. The deployment rules collect 5 STEP inputs for conversion and 7 robot BREPs for copy. This is static list coverage, not build/launch qualification. |
| Cross-packet obligations | **P1/P4/PLC:** manual Dashboard and program-3 access to Y2.0; distinguish their admission and handoff. **PLC/P4:** PC command encoders do not establish the external users of PLC READ_IO, READ_REG, WRITE_REG or WRITE_RAW. **P3/P5:** identify when numerical duplication is an independent regression reference. These are assigned questions, not findings. |
| Mixed ownership | `main.cpp`: P1 composition, P4 thread/shutdown, P5 final recorder drain. `scenemachiningpreparation.*`: P4 job admission/publication and P3 worker/source validity, P5 archive boundary, P1 notifications. `scenescan.*`: P2 instance/placement and P5 persistence. Stage 1 marked **no symbol reviewed**; later packets record inspected symbols and name the owner of the remainder. |
| Missing or external | Literal KRL context references reconcile as follows: two callers of ProbeMotion and one of ChamferMotion each resolve to a model, layout and runtime XML. K: the standalone Test LIN `RSI_Probe_Check.rsi` model/diagram/runtime set is absent; do not substitute a numbered context. K/PLC: installed versions, physical wiring exclusivity and actual machine behavior are not established. The mandatory EOF rule and the actual Calibration/Chamfer reader paths differ; the [reader-specific baseline](BIG_REVIEW_PREPARATION.md#chamfer-plc-krl-and-rsi) records the conflict. No controller change is authorized or implied. |

## Frozen development tasks

These are **counterfactual measurement tasks**, not change requests. The output of each card is a list of the edit sites, what must remain unchanged, and the observation sufficient to accept the edit. Stage 1 freezes that answer key by fact and evidence type. It deliberately does **not** freeze source ranges before the owning packet has established them.

| Card and fixed change | Required answer facts and sufficient evidence | Acceptance observation to identify, not perform |
|---|---|---|
| **T1 · local QML (P1).** Change only the result window's “Cancel” caption to “Keep current”. | Identify the translatable label and button base (binding and base definition); distinguish close/dismiss from Reassign (handler and owning caller); identify the geometry constraints in the containing control/window (layout and UI contract). No backend API or settings change is requested. | Both captions fit in the relevant result states without shifting other controls or the viewport. Dismiss still leaves the prior placement/settings intact; Reassign remains separate. Caption inspection alone is insufficient. |
| **T2 · shared STEP reader (P2 with P1).** Change the diagnostic when a STEP file transfers **zero roots**, in both CAD import and build conversion. | Locate the shared zero-root branch and result representation (reader body/declaration); distinguish filename input in the converter from stream input in the CAD worker (both call sites); find each failure consumer, success path, and the separate incomplete-transfer condition (callers/reader); identify the converter output rule (deployment CMake). | The same zero-root condition reaches each caller with the revised diagnostic, no usable shape or newly accepted BREP; successful input still imports/converts. Preserve distinct failures and cleanup. One caller's success/failure does not accept the other. |
| **T3 · execution/PLC/RSI (P4 with PLC/K).** Change only the operator diagnostic when program 3's spindle-ON reply does not confirm the requested output. | Identify the masked WRITE_IO request and TID reply (PC encoder and decoded PLC endpoint); locate the local attempt association and checked output (pending request and observer); identify which state releases or withholds stream progress (PC/RSI owner), and the terminal operator/capture evidence (workflow and archive owner). Identify unchanged peers; do not invent an execution UUID on the wire. | A matched negative/wrong-bit reply reports the new reason, does not release Lead-in, and remains tied to the same attempt. An old TID or wrong attempt cannot count as confirmation. The matched successful case still starts at the same stream entry. An output image does not establish physical spindle speed. |
| **T4 · archive compatibility (P5 with P3/P4).** Append an optional diagnostic column to the calibration touches record without changing the existing fit inputs. | Locate the emitting schema/row writer, column meaning and units (record format and production writer); identify legacy conversion and fit/analysis readers (reader bodies); locate the join of sampled plan to ordered execution touches and the independent numerical reference (production/reference inputs and workflow criterion). | Existing records without the column remain readable. For the same named input the joined observations and fit agree under the original criterion; rows with the new column preserve existing fields and carry the declared value. A successful fit on different contacts does not establish equivalence. |

**Measurement rule for all four cards.** Before evaluating alternatives in each relevant packet, enter the baseline revision, fact ID (card plus fact), sufficient source unit and exact range, including open cross-packet facts; finish the baseline key before comparing any implementation that affects it. Use a whole declaration/body, binding/handler, graph record or contract paragraph as appropriate. For behavior prefer its owner; for a promise prefer the governing contract. An equivalent source must prove the same version, condition, failure and acceptance fact. Among equally authoritative sufficient sets minimize normalized UTF-8 bytes of the union, then choose path/start-line order. Save the choice so a fresh session need not choose again.

Per card report unique files, whole-file nonblank lines, and the union of evidence ranges, separated into source versus docs/metadata; overlap counts once. Use LF and the same headings (`path:start-end`, then the selected lines) on both sides. Count UTF-8 bytes; report tokens only with a pinned tokenizer/version. Stop when every fact is supported or named as missing. A gap does not earn a smaller successful score. No context-size result, developer time, token bill or project-wide efficiency gain has yet been measured.

For later dependency counts use these edge kinds: build/register/deploy, call/invoke, notify/bind, own/lifetime, scheduled/queued work, state read/write, file/schema, protocol message, physical I/O. Count a directed owner pair once per kind, retaining distinct failure/order evidence under it. Freeze component IDs in their owning packet before comparison; map any later split/merge explicitly. The initial packet labels in the TSV are not a measured component graph.

## Reproduction and continuation

1. **Enumerate.** From repository root run `git ls-tree -r -l -z 5c9e84ad9053cd25e73b0c80d698d2ac90ba3082`. Parse NUL-terminated records; each has mode, type, object ID and byte size before a tab and path. Expand a TSV `git-tree` with that prefix strictly below its trailing slash. Check its tree ID with `git rev-parse <commit>:<directory>`. The union of expanded keys and `git-blob` keys must equal the Git set, without overlaps; sum bytes per path, not per unique object. Git used here: 2.52.0.windows.1.
2. **Count selected bytes.** Read individual inputs with `git cat-file blob <object-id>` (binary-safe stream). For rows with numeric line fields decode UTF-8, stripping a leading UTF-8 BOM; use Windows-1252 only for a native KRL file that is not UTF-8. Normalize CRLF and lone CR to LF; split on LF, discard only the synthetic last empty part. An empty file has zero lines; a line counts as nonblank if Python `str.strip()` leaves content. Sum by TSV role/packet. Generated and metadata roles stay separate. Do not count bodies, callers or predicates in application source at Stage 1 merely to populate later complexity fields.
3. **Reproduce the PLC view.** Materialize the native subtree and bridge from **raw Git blob bytes** to a temporary directory, retaining names. Run `python.exe <bridge> export <native> <new-workspace>`, then `python.exe <bridge> status <native> <new-workspace>`; no build. Use `src_sha256` in bridge state to match every `plc-src` key, apply the same line rule to exported UTF-8, and use the delimiters in the graph section above. Python used here: 3.14.6. For RSI, parse the two editable model blobs with XML namespace handling, not a search across model/diagram/runtime combined.
4. **Resume.** Stage 1 exit checks passed: Git universe and bytes reconciled; PLC orders, section references, hashes and structural units reconciled; CMake/QML/resource exceptions named; every inventory row assigned; task facts and measurement rules frozen. An independent replay of the saved TSV against raw Git objects and the exported bytes reproduced membership, identities, bytes and both line columns. Stages **2–5 remain unstarted**. At the next authorized review session open **P1** at `src/application/CMakeLists.txt` (application registration and QML sources), then `src/application/qml/Views/Workspace/CalibrationResultWindow.qml` for **T1**. Pin the evidence ranges for its facts before assessing any alternative. Carry the open packet boundaries above, not a copy of the inventory. No build, test, hardware check or refactoring was part of this stage.
