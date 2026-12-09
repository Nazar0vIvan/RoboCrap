# Workflow experiment: Qt 6.8.3 review

**Scope:** the on-disk contents of `src/` and `qml/` on `experiment/workflow-preparation` (base `62bcf21`), including uncommitted changes. This is a whole-tree review, not a list of regressions introduced by the experiment. No production files were changed.

**Start with these findings:**

1. **RSI silence detection:** the PC checks a 20 ms gap on arrival, but checks *complete* silence on a 250 ms housekeeping timer. This is not a measurement of controller or spindle stopping time (D-001).
2. **Calibration evidence:** finite measured joint angles outside the saved model’s limits reach the fit; the sibling Scan path rejects them (D-002).
3. **Fixture placement:** if EG22 CAD is still loading, the preview can discard the operator’s chosen measurement file and substitute the saved/default source before Apply (D-025).
4. **Operator feedback:** a connected PLC can still have stale I/O; the dashboard does not distinguish it. The force monitor can also print the graphic’s limit in place of the received measurement (D-026, D-027).

| Scope | Files | Physical lines | Python lint diagnostics | Qt 6.8.3 qmllint diagnostics | Distinct deep findings |
|---|---:|---:|---:|---:|---:|
| C++ (61 implementations, 79 headers) | 140 | 23,120 | 304 | — | 24 |
| QML (application, Components and Styles) | 44 | 5,813 | 385 | 41 | 9 |
| **Total** | **184** | **28,933** | **689** | **41** | **33** |

**How to read the counts:** 730 tool diagnostics are preserved by rule and source location below; they are **not** 730 demonstrated defects. The deep findings are separate, deduplicated source traces, including conditional failures, performance costs and one palette mismatch. Confidence describes the evidence, not the severity or frequency. A single runtime defect can affect several files without being counted repeatedly.

**Method and limits.** The installed C++ 3.1 and QML 2.0 skill entry points, their Python lint scripts, and the C++ analyser helper were inspected before execution. Both linters ran in explicit-file `--summary` mode, not diff mode. Each exited 1 (diagnostics found, not a tool failure). We checked the local kit’s `QtCore/qconfig.h` and `qmllint.exe` file version (6.8.3). The existing MinGW Debug cache names this checkout and Qt kit; hot reload is OFF. The QML run passed the kit’s binary explicitly, `-I build/Desktop_Qt_6_8_3_MinGW_64_bit-Debug/qml`, and the build’s generated module/resource map files. Inputs were **source** QML, not copied QML from the build directory.

**Incomplete checks:** No production source files were omitted from lint or shard review. Cross-shard ownership, roles, IDs and signal wiring were traced where relevant, not exhaustively across every possible interaction. Existing generated QML metadata was used as-is, not regenerated; the 16 `QQmlPropertyMap` diagnostics limit static type coverage of device values. Optional C++ `analyse` and framework modes were not requested. No configure, compile, app launch, Felgo hot reload, runtime/fault-injection test, profiling, or hardware checks were performed. Bounds and timing examples below come from source; none is a hardware measurement.

## Qt Code Review Report

**Scope**: files: all `.cpp` and `.h` under `src/` (both requested roots searched; no `.hpp` or other production C++ suffixes found)

**Files reviewed**: 140

**Issues found**: 328 (304 from lint, 0 from optional analysers, 24 from deep analysis)

**Agents**: 10 read-only shard reviewers; A1–A6 applied in each shard; cross-shard checks best effort.

**Framework mode**: off (application review).

**Analysers**: clang-tidy and clazy not requested; no analyser diagnostics.

---

### Lint findings

Locations in **this lint table** are relative to `src/`, as in the tool summary. The Qt 6.8.3 kit’s `qstring.h:290` defines multi-string `arg`; counting call expressions is not counting substituted strings. The 72 `HDR-3` matches are Windows macro-portability prompts, not 72 observed build failures.

<details>
<summary>All 304 diagnostics: 20 rules, locations and Qt 6.8.3 assessment</summary>

| Rule | Count | Locations | Mitigation / assessment |
|---|---:|---|---|
| DEP-10 · Container length | 3 | `devices/include/devices/recordclock.h:12`<br>`geometry/surfaceintersection.cpp:59`<br>`trajectories/chamfer/chamfercentralmotion.cpp:71` | Identify the receiver first. A chrono duration’s `count()` returns ticks and both geometry call sites compute lengths; none is a Qt container element count. |
| DEP-11 · Local timestamps | 2 | `application/records/sessionrecorder.cpp:124`<br>`devices/fts/ftsdevice.cpp:445` | Keep local time where it defines operator-facing folder names; use UTC only for fields whose format permits it. The scanner did not time either call. |
| DEP-13 · QChar value | 1 | `devices/rsi/rsidevice.cpp:43` | Keep `QChar` at Qt string/formatting boundaries; `char16_t` is appropriate for a raw UTF-16 code unit. |
| DEP-5 · QPair spelling | 4 | `application/records/sessionfiles.cpp:178`<br>`application/records/sessionfiles.h:12,40`<br>`devices/include/devices/plc/plcdevice.h:90` | In Qt 6.8.3 `QPair` aliases `std::pair`; choosing one spelling is not a compatibility fix. |
| ENM-2 · Enum representation | 9 | `application/devices/deviceprofilemodel.h:15,28`<br>`application/scene/sceneendeffectors.h:25`<br>`application/scene/scenemachiningpreparation.h:45`<br>`application/scene/sceneobject.h:39,41`<br>`application/scene/statusmessage.h:10`<br>`application/workspacecontroller.h:34,36` | Pin the representation only where persistence or a public binary interface requires it; preserve QML enum values. |
| ENM-9 · Boolean parameters and call sites | 17 | `application/scene/scenemodel.cpp:610,701`<br>`application/scene/scenemodel.h:60,62`<br>`application/scene/sceneobject.cpp:232,240`<br>`application/scene/sceneobject.h:102,103`<br>`application/workspacecontroller.cpp:98`<br>`application/workspacecontroller.h:58`<br>`viewport/include/viewport/occcontroller.h:223,260`<br>`viewport/occcontroller.cpp:175`<br>`viewport/occt/cadloadworker.cpp:150`<br>`viewport/occt/occviewport.cpp:198`<br>`viewport/occt/occviewwindow.cpp:203`<br>`viewport/occt/occviewwindow.h:36` | Use named arguments at the call site or meaningful enum values where distinct flags are easy to swap; preserve external signatures. |
| ERR-2 · JSON parse result | 1 | `application/scene/sceneendgaugeplacement.cpp:294` | The caller compares the parsed object to observations already required to have version 1. Invalid JSON cannot pass that comparison; add parse diagnostics only if needed. |
| ERR-6 · QString placeholder count | 6 | `application/scene/sceneendeffectors.cpp:94`<br>`application/scene/scenemachiningpreparation.cpp:591,714`<br>`application/scene/sceneobject.cpp:47`<br>`devices/abstractdevice.cpp:129`<br>`trajectories/motion/motionbuilder.cpp:22` | Count substituted strings, not calls. The six matches use multi-argument or continued substitutions; do not rewrite them solely for this warning. |
| HDR-3 · Windows min/max macros | 72 | `application/records/sessionfiles.cpp:135`<br>`application/scene/scenecalibration.cpp:49`<br>`application/scene/sceneendgaugeplacement.cpp:284`<br>`application/scene/scenemodel.cpp:276,277,342,343,421`<br>`application/scene/sceneobject.cpp:345`<br>`application/scene/sceneplayback.cpp:79`<br>`application/scene/scenescan.cpp:370`<br>`devices/plc/plcmessagemanager.cpp:10,46`<br>`geometry/boundedcylinder.cpp:85,128,142,144,152,198,216,217,221`<br>`geometry/boundedplane.cpp:38,39,40,41`<br>`geometry/endgaugefit.cpp:60,73,74,137`<br>`geometry/searchprofile.cpp:49,53,55,57,62,83`<br>`geometry/surfaceintersection.cpp:21,59,65,78`<br>`trajectories/chamfer/chamferarclength.cpp:157,214,215`<br>`trajectories/chamfer/chamfercentralvalidation.cpp:42,45`<br>`trajectories/chamfer/chamferpath.cpp:85,87,106,140,510`<br>`trajectories/chamfer/chamferrsistream.cpp:48,144,146`<br>`trajectories/motion/jointsegments.cpp:17,215,217,270`<br>`trajectories/motion/motionbuilder.cpp:71`<br>`trajectories/probe/probersistream.cpp:91`<br>`trajectories/probe/probetouchmotion.cpp:132,154,155,197`<br>`trajectories/probe/probetouchplan.cpp:173`<br>`viewport/occt/occscene.cpp:197`<br>`viewport/occt/occviewport.cpp:132,143`<br>`viewport/occt/straightedge.cpp:67,72,98,118,128` | Use macro-safe syntax where Windows macros are actually visible; the scanner does not preprocess the translation units. |
| LCY-3 · Calls inside Q_ASSERT | 20 | `application/devices/devicehub.cpp:28,60,61`<br>`application/devices/devicerunner.cpp:33`<br>`application/robot/robotcontroller.cpp:19,102,184`<br>`application/scene/proberun.cpp:68`<br>`application/scene/scenemachiningpreparation.cpp:221,449,698,725`<br>`application/scene/sceneplayback.cpp:122`<br>`application/workspacecontroller.cpp:15`<br>`devices/abstractdevice.cpp:28,39,48,102`<br>`viewport/occcontroller.cpp:617,711` | All 20 flagged expressions query thread identity; none performs the operation being guarded. Keep required mutations outside assertions. |
| LCY-4 · Debug-only null check | 3 | `application/devices/devicehub.cpp:24`<br>`application/scene/scenemodel.cpp:690`<br>`devices/abstractdevice.cpp:101` | Validate nullable input at its public boundary; distinguish constructor/wiring invariants from a reachable null. These rows alone do not prove a Release crash. |
| LCY-5 · Growing collections | 8 | `application/devices/deviceprofilemodel.cpp:173`<br>`application/records/sessionrecorder.cpp:221,229`<br>`application/scene/scenecalibration.cpp:616`<br>`application/scene/scenemodel.cpp:548`<br>`devices/plc/plcdevice.cpp:261`<br>`trajectories/chamfer/chamfercentralvalidation.cpp:95`<br>`viewport/adapters/occsceneadapter.cpp:126` | Check ownership, pruning and request limits for each collection. Do not cap the document model or drop outstanding writes or OCCT cleanup IDs to silence a pattern. |
| PAT-10 · Move in return | 5 | `application/scene/sceneobject.h:97`<br>`trajectories/chamfer/chamferarclength.cpp:141,145,150`<br>`viewport/occt/cadloadworker.cpp:97` | All five expressions move a **member**, not an NRVO-eligible local. Keep the move when transferring ownership. |
| PAT-12 · Mutable range reference | 1 | `geometry/endgaugefit.cpp:86` | Use a const range/reference only when the loop does not modify its elements. |
| PAT-2 · Default-constructed optional | 80 | `application/records/sessionrecorder.h:88,89,90`<br>`application/scene/scenecalibration.cpp:41`<br>`application/scene/scenecalibration.h:22,23,24,25,27,47,54`<br>`application/scene/sceneendeffectors.h:66,67,73`<br>`application/scene/sceneendgaugeplacement.h:59,64`<br>`application/scene/scenemachining.cpp:257`<br>`application/scene/scenemachining.h:84,88`<br>`application/scene/scenemachiningpreparation.cpp:454`<br>`application/scene/scenemachiningpreparation.h:154,157,165`<br>`application/scene/scenemodel.h:91`<br>`application/scene/sceneplayback.h:65`<br>`application/scene/scenescan.h:66,80,82`<br>`application/scene/scenesurfaceimporter.cpp:20`<br>`application/workspacecontroller.h:91`<br>`devices/fts/ftsdevice.cpp:127`<br>`devices/include/devices/abstractdevice.h:20`<br>`devices/include/devices/fts/ftsdevice.h:83`<br>`devices/include/devices/plc/plcdevice.h:92`<br>`devices/include/devices/rsi/rsidevice.h:51,52,97,108,159,173,180,181`<br>`devices/rsi/rsidevice.cpp:319`<br>`geometry/boundedcylinder.cpp:201`<br>`geometry/include/geometry/endgaugefit.h:22`<br>`geometry/include/geometry/surfaceintersection.h:36`<br>`trajectories/chamfer/chamferarclength.cpp:237,238`<br>`trajectories/chamfer/chamfercentralvalidation.h:34`<br>`trajectories/chamfer/chamfermotion.cpp:24,131`<br>`trajectories/include/trajectories/chamferarclength.h:40`<br>`trajectories/include/trajectories/chamfercentralmotion.h:67`<br>`trajectories/include/trajectories/chamfermotion.h:48`<br>`trajectories/include/trajectories/chamferpath.h:59,137`<br>`trajectories/include/trajectories/chamferrsistream.h:31`<br>`trajectories/include/trajectories/probecalibrationfit.h:68`<br>`trajectories/include/trajectories/probersistream.h:35`<br>`trajectories/include/trajectories/probetouchmotion.h:66,101,111,112`<br>`trajectories/include/trajectories/probetouchplan.h:89,92,103`<br>`trajectories/motion/jointsegments.h:33`<br>`trajectories/motion/tcpsolver.h:26`<br>`trajectories/probe/probecalibrationfit.cpp:55`<br>`trajectories/probe/probetouchmotion.cpp:18`<br>`viewport/adapters/occrobotadapter.h:32,33`<br>`viewport/include/viewport/occcontroller.h:142,168,171,178,179,288`<br>`viewport/occt/occviewport.cpp:372`<br>`viewport/occt/occviewwindow.h:63` | An empty `std::optional` is defined in C++17; add `std::nullopt` only where it improves clarity or addresses a demonstrated compiler warning. |
| PAT-3 · Variant discrimination | 5 | `application/scene/scenemachiningpreparation.cpp:564`<br>`application/scene/scenemodel.cpp:581,637`<br>`application/scene/scenescan.cpp:134`<br>`viewport/adapters/occsceneadapter.cpp:155` | Keep `holds_alternative` for a predicate; use `get_if` when the caller also needs the stored value. |
| PAT-7 · QMap use | 1 | `viewport/include/viewport/occcontroller.h:166` | Choose based on required ordering, API and sharing. No binary size or timing was measured. |
| TMO-1 · Integer duration | 7 | `devices/fts/ftsdevice.cpp:35`<br>`devices/plc/plcdevice.cpp:14`<br>`devices/rsi/rsidevice.cpp:27`<br>`trajectories/chamfer/chamferarclength.cpp:11`<br>`trajectories/chamfer/chamfercentralvalidation.cpp:52`<br>`trajectories/chamfer/chamfercentralvalidation.h:10`<br>`trajectories/motion/motionbuilder.cpp:71` | State units and check the permitted range at the API boundary. Convert to chrono only where the actual Qt 6.8.3 overload supports it. |
| VAL-5 · qSwap | 1 | `devices/plc/plcdevice.cpp:581` | Prefer the concrete type’s swap where useful; do not treat a spelling preference as a runtime defect. |
| VAR-3 · Brace initialization | 58 | `application/records/sessionfiles.cpp:81,96,107,120,159`<br>`application/records/sessionrecorder.cpp:190`<br>`application/robot/robotcontroller.cpp:71`<br>`application/scene/scenecalibration.cpp:100,162,656,683`<br>`application/scene/sceneendgaugeplacement.cpp:285,497`<br>`application/scene/scenemachining.cpp:378`<br>`application/scene/scenemachiningpreparation.cpp:84,127,541,608`<br>`application/scene/sceneobject.cpp:121,150,251`<br>`application/scene/scenescan.cpp:71,196,350`<br>`devices/common/socketconfigutils.h:35`<br>`devices/fts/ftsdevice.cpp:455`<br>`devices/include/devices/fts/ftsdevice.h:76`<br>`devices/plc/plcdevice.cpp:362,531`<br>`devices/plc/plcmessagemanager.cpp:245,346`<br>`geometry/include/geometry/boundedcylinder.h:29,30,31,32`<br>`geometry/include/geometry/boundedplane.h:32,33,34,35`<br>`geometry/include/geometry/mathtypes.h:24,25,26,30,31,32`<br>`geometry/include/geometry/plane.h:10`<br>`geometry/searchprofile.cpp:48`<br>`geometry/spherefit.cpp:34`<br>`kinematics/include/kinematics/kr10kinematicmodel.h:21,45`<br>`trajectories/chamfer/chamferarclength.cpp:33`<br>`trajectories/motion/motionbuilder.cpp:141`<br>`trajectories/probe/probecalibrationfit.cpp:136`<br>`trajectories/probe/probersistream.cpp:157`<br>`trajectories/probe/probetouchmotion.cpp:191`<br>`trajectories/probe/probetouchplan.cpp:159,169,247` | Keep initialization that supplies required values and selects the intended constructor; no behavior change follows from this pattern alone. |

</details>

---

### Deep analysis findings

#### [D-001] Complete RSI silence is checked on a 250 ms timer against a 20 ms threshold

- **File**: [src/devices/rsi/rsidevice.cpp:157](../../src/devices/rsi/rsidevice.cpp#L157)
- **Category**: A5 · Error Handling & Validation
- **Confidence**: 99/100
- **Finding**: During the monitored machining phases, a late packet immediately triggers the gap check. If packets stop entirely, the PC can leave the attempt and its spindle command pending until the next capture timer tick. This is a PC-side detection delay, not a measured stopping time.
- **Trace**: `RequestSilenceNs` is 20 ms; `CaptureCheckMs` is 250 ms. `onReadyRead` checks inter-arrival time at lines 350–358. Without another datagram, only `onCaptureTimer` at lines 547–554 compares elapsed time and calls `failChamfer`. A tick just before the threshold leaves nearly another timer interval before detection.
- **Mitigation**: Schedule the silence check against its own monotonic deadline rather than the archive housekeeping interval. Preserve independent controller protection; a Qt event loop cannot guarantee a physical stopping time.

#### [D-002] Calibration accepts measured joint angles outside the saved model’s limits

- **File**: [src/trajectories/probe/probecalibrationfit.cpp:99](../../src/trajectories/probe/probecalibrationfit.cpp#L99)
- **Category**: A5 · Error Handling & Validation
- **Confidence**: 98/100
- **Finding**: A finite but out-of-range RSI joint angle can contribute to the calibration fit. Adding a full turn to a joint can preserve the reconstructed flange pose, so pose residuals cannot substitute for a joint-limit check.
- **Trace**: `ProbeRun::recordTouch` checks numbering, phase and finiteness (`proberun.cpp:228–235`). `fitTouches` runs forward kinematics at lines 99–105 without testing limits. The sibling Scan path applies `chamferJointPositionError` to the measurements (`probetouchmotion.cpp:272`).
- **Mitigation**: Check each measurement against the sampled robot model’s travel limits before fitting. Preserve raw evidence and report the touch number and rejected axis.

#### [D-003] An unchanged measuring TCP cannot retry a failed settings write

- **File**: [src/application/scene/sceneendeffectors.cpp:99](../../src/application/scene/sceneendeffectors.cpp#L99)
- **Category**: A5 · Error Handling & Validation
- **Confidence**: 98/100
- **Finding**: If saving a new probe ball centre fails, pressing Apply again with the same six coordinates returns success without retrying the write. Restart can restore the old centre.
- **Trace**: `EndEffectorPanel.qml:204` submits the pose. `applyMeasuringTcp` changes the in-memory pose and emits `measuringBallCentreChanged`. `SceneCalibration::onMeasuringTcpChanged` updates `m_settings.primary` before `saveSettings` (`scenecalibration.cpp:633–639`). After a lock or write failure the equality guard returns before the signal.
- **Mitigation**: Track the failed write or commit the persisted centre before reporting success. Retry the pending save on Apply without re-emitting a pose change for an already-saved pose.

#### [D-004] A receive timeout makes the buffered FTS recording inaccessible from the dashboard

- **File**: [src/devices/fts/ftsdevice.cpp:310](../../src/devices/fts/ftsdevice.cpp#L310)
- **Category**: A5 · Error Handling & Validation
- **Confidence**: 99/100
- **Finding**: After the force stream times out without a successful Stop request, samples remain in memory but Save stays disabled. Starting a new recording clears that buffer.
- **Trace**: `onRxTimeout` (lines 278–293) ends recording and clears `m_streaming` but does not set `m_stopRequested`, which `canSave` requires. `FtsPanel.qml:46–50,67–70` offers Start rather than Stop once streaming is false and gates Save on `canSave`; `startLogRecording` clears previous data at line 404.
- **Mitigation**: Separate a sealed recording’s availability from confirmation that the remote sensor stopped. Allow saving the retained samples after timeout without claiming the sensor is stopped.

#### [D-005] A late force sample can give the log a timestamp several days in the future

- **File**: [src/devices/fts/ftsdevice.cpp:266](../../src/devices/fts/ftsdevice.cpp#L266)
- **Category**: A5 · Error Handling & Validation
- **Confidence**: 99/100
- **Finding**: A packet one count before the first accepted sequence number yields 4,294,967,295 ticks by unsigned subtraction. At the code’s assumed 7,000 Hz this is about 613,567 seconds. Ordinary reordering can also move time backward.
- **Trace**: `onReadyRead` stores the first sequence at line 255 and timestamps arrivals at line 266. `processBatch` selects the last arrival for the low-frequency record (383–389); `writeLogFile` serializes its timestamp at line 473. No previous-sequence check separates a late packet from forward wrap.
- **Mitigation**: Track forward sequence progress with wrap-aware arithmetic. Skip or mark late/duplicate samples and preserve elapsed-time continuity across a normal counter rollover.

#### [D-006] Recording workers can bypass the archive failure and retry channels

- **File**: [src/application/records/sessionrecorder.cpp:221](../../src/application/records/sessionrecorder.cpp#L221)
- **Category**: A5 · Error Handling & Validation
- **Confidence**: 97/100
- **Finding**: A failure to start an archive writer or an exception from its worker escapes the Qt slot instead of returning a failed archive result. In the attempt-closing path the live session has already been moved and cleared before the launch.
- **Trace**: `writeAttempt` clears `m_session` before `writeSession`; both the initial write and `retryProbeArchive` launch `std::async` without handling launch errors (lines 221,229). `reportWrites` calls `write->get()` before erasing the future or notifying consumers. The manual FTS saver has the same unhandled launch/get boundaries (`ftsdevice.cpp:448,523`). Ordinary file failures returned as result values are already handled.
- **Mitigation**: Convert standard-library launch/retrieval failures to the existing per-attempt archive error result or FTS diagnostic. Retain the identity and eligible retry data, clear the busy state and retire each failed future exactly once.

#### [D-007] Generate can let worker exceptions escape a Qt callback

- **File**: [src/application/scene/scenemachining.cpp:337](../../src/application/scene/scenemachining.cpp#L337)
- **Category**: A5 · Error Handling & Validation
- **Confidence**: 97/100
- **Finding**: If the standard library cannot start the worker, Generate throws from the GUI call. If the worker throws, polling rethrows before the operation restores its idle state or reports an error.
- **Trace**: `SceneMachining::finishCalculation` calls `get()` at line 355. Combined Calibration launches and retrieves the same way (`scenecalibration.cpp:558,574`); Scan sets pending state before launching (`scenescan.cpp:61,76`) and shares the Calibration result callback. By contrast Sampling handles both failure boundaries (`scenemachiningpreparation.cpp:486–491,557–560`).
- **Mitigation**: Handle external-library exceptions at launch and retrieval. Clear the appropriate pending/calculating state, preserve the last accepted path, and report a Generate error through the existing result channel.

#### [D-008] XML field text can change the shape of two archive tables

- **File**: [src/application/records/sessionfiles.cpp:128](../../src/application/records/sessionfiles.cpp#L128)
- **Category**: A5 · Error Handling & Validation
- **Confidence**: 99/100
- **Finding**: A semicolon or interior newline in a well-formed XML field can create extra CSV columns or records. Affected IPOC text also changes the shape of the timing table.
- **Trace**: `RsiDevice::storeRequest` preserves the received bytes. `xmlValues` returns element/attribute text; `rsiTables` inserts it at lines 121 and 125 and joins cells with `;`. `timingRow` includes the same IPOC at lines 96–101. XML need not be malformed, so the unreadable-XML fallback does not apply.
- **Mitigation**: Encode variable cells for semicolon-delimited CSV in both tables: quote delimiters and line breaks and double internal quotes. Preserve the existing column order and input text.

#### [D-009] A failed active-tool switch can leave picking keyed to the wrong part

- **File**: [src/viewport/adapters/occrobotadapter.cpp:132](../../src/viewport/adapters/occrobotadapter.cpp#L132)
- **Category**: A5 · Error Handling & Validation
- **Confidence**: 98/100
- **Finding**: The adapter publishes the new active tool before both visibility operations succeed. After an OCCT failure, picking and the visible tool can disagree; asking for the same tool need not retry.
- **Trace**: `showActiveTool` changes the parts individually (151–154); failure does not restore their visibility or `m_activeTool`. `activeToolPart` uses that value and `OccViewport` uses the result for highlighting and clicks (`occviewport.cpp:403,495`). `OccController::setActiveTool` caches the request and ignores unchanged values (`occcontroller.cpp:479`). `OccViewWindow::attachActiveTool` only emits an error and `isReady()` can still report true (`occviewwindow.cpp:85,90`).
- **Mitigation**: Publish the new active tool only after both visibility changes succeed. Restore the old presentation on partial failure; if restoration fails, disable picking for the inconsistent state and permit a retry. Withdraw preview readiness if the previous display cannot be restored.

#### [D-010] A failed visibility change leaves the scene tree and viewport disagreeing

- **File**: [src/viewport/adapters/occsceneadapter.cpp:242](../../src/viewport/adapters/occsceneadapter.cpp#L242)
- **Category**: A5 · Error Handling & Validation
- **Confidence**: 99/100
- **Finding**: If changing visibility succeeds for one part and fails for the next, the first part keeps its new visibility. The replay document retains the old value while the tree already shows the new one.
- **Trace**: `SceneModel::setObjectVisible` updates `SceneObject` and returns true (`scenemodel.cpp:733–737`). Its notification calls `OccController::setObjectVisible`, which updates its replay document only after acceptance (`occcontroller.cpp:429–439`). The adapter returns on failure without restoring changed parts. `SceneObject::setVisible` ignores an unchanged request.
- **Mitigation**: Apply the presentation change before publishing the flag. Restore already-changed parts on failure and report an inconsistent presentation if rollback fails. Make a same-value retry possible.

#### [D-011] Idle PLC event history has no steady-state bound

- **File**: [src/application/records/sessionrecorder.cpp:115](../../src/application/records/sessionrecorder.cpp#L115)
- **Category**: A6 · Performance & Code Quality
- **Confidence**: 98/100
- **Finding**: A long idle monitoring session with changing I/O retains every PLC event until table retirement; only the latest pre-start observation is needed by the next attempt.
- **Trace**: `main.cpp:103` queues events to `addPlcRecord`. `onTableRetired` at lines 38–43 prunes the vector only on a table retirement outside a session. `plcRows` at lines 129–140 scans the entire history and repeatedly replaces the pre-start baseline.
- **Mitigation**: Keep the latest baseline outside acquisition and every ordered in-window event while an attempt is open or closing. Compact after the capture is sealed.

#### [D-012] Handing off an RSI capture copies both buffers on the shared I/O thread

- **File**: [src/devices/rsi/rsidevice.cpp:526](../../src/devices/rsi/rsidevice.cpp#L526)
- **Category**: A6 · Performance & Code Quality
- **Confidence**: 98/100
- **Finding**: Finishing one capture can synchronously copy up to 262,144 records and 128 MiB of XML before the RSI/FTS event loop can dispatch its next socket callback. Those numbers are capacities, not typical sizes or measured latency.
- **Trace**: `storeRequest` fills the reserved containers. Before emitting queued `captureReady`, `emitCapture` constructs a new vector from iterators and byte array from raw bytes (lines 525–534). Timer expiry, table replacement and explicit flush all reach this operation.
- **Mitigation**: Hand off ownership of completed buffers and prepare replacement capacity outside this callback. Preserve capture bounds, attempt IDs and flush ordering; avoid moving the same large allocation or detach onto the next receive.

#### [D-013] Locate reads and fits measurement files without size limits

- **File**: [src/application/scene/probesettingsio.h:25](../../src/application/scene/probesettingsio.h#L25)
- **Category**: A5 · Error Handling & Validation
- **Confidence**: 99/100
- **Finding**: A large user-selected measurement file can consume memory and block the GUI before the preview returns. Neither the byte stream nor the observation count is bounded on these paths.
- **Trace**: `LocateSpherePanel.qml:22` requests a synchronous preview. Both `previewSphereFile` and `SceneEndGaugePlacement::preview` reach `readAll()`. Sphere fitting allocates a matrix with one row per point (`spherefit.cpp:17`); plane groups collect all input entries (`sceneendgaugeplacement.cpp:186–189`). The separate surface importer checks both bytes and sample count.
- **Mitigation**: Reject oversize input before reading or fitting, using limits that accommodate valid captures. Report the reason, preserve the accepted placement, and do not silently truncate.

#### [D-014] A growing surface file can bypass the 4 MiB import limit

- **File**: [src/application/scene/scenesurfaceimporter.cpp:36](../../src/application/scene/scenesurfaceimporter.cpp#L36)
- **Category**: A5 · Error Handling & Validation
- **Confidence**: 96/100
- **Finding**: If a selected JSON file grows between the initial size check and the read, the importer can parse more than its advertised limit on the GUI thread.
- **Trace**: `readSamples` checks `file.size()` once (35), calls unbounded `readAll()` (36), then parses the returned bytes before validating the sample count (38–41). Opening a file does not freeze its contents.
- **Mitigation**: Read at most the allowed bytes plus one and reject oversized input before parsing. Retain the file-error and sample-count checks.

#### [D-015] STEP import materializes unbounded source and topology buffers

- **File**: [src/viewport/occt/cadloadworker.cpp:116](../../src/viewport/occt/cadloadworker.cpp#L116)
- **Category**: A5 · Error Handling & Validation
- **Confidence**: 98/100
- **Finding**: The worker reads an external STEP file completely, copies it to a C++ stream, transfers it to OCCT and serializes the topology into another stream for hashing. A large import can exhaust process memory despite running off the GUI thread.
- **Trace**: The placement draft queues the selected path (`sceneendgaugeplacement.cpp:567`). `CadLoadWorker::run` reads it at 116–117; lines 149–159 materialize the serialized topology and convert it again for the revision digest.
- **Mitigation**: Bound the accepted source bytes, including files that grow during the read. Stream the revision digest where possible without changing its byte sequence, and parse and hash the same source bytes.

#### [D-016] Importing a cylinder runs the full iterative fit on the GUI thread

- **File**: [src/geometry/boundedcylinder.cpp:206](../../src/geometry/boundedcylinder.cpp#L206)
- **Category**: A6 · Performance & Code Quality
- **Confidence**: 99/100
- **Finding**: A permitted 10,000-point cylinder import prevents input and repaint processing until six starting-axis fits finish. Each fit can perform up to 200 iterations with five full sample passes just for the numerical Jacobian per iteration. No elapsed time was measured.
- **Trace**: `Main.qml:218` calls `loadCylinder` from the acceptance handler. `SceneSurfaceImporter::importSurface` calls `BoundedCylinder::fromSamples` synchronously at `scenesurfaceimporter.cpp:95`. `fromPoints` tries six initial axes at lines 202–207; the iteration and Jacobian loops are at 115 and 83–94.
- **Mitigation**: Move the numerical fit, with owned sample data, off the GUI thread. Recheck destination lifetime when the result is delivered; keep scene insertion and notifications on the GUI thread.

#### [D-017] External chamfer Generate runs three CAD boolean operations on the GUI thread

- **File**: [src/viewport/occt/straightedge.cpp:184](../../src/viewport/occt/straightedge.cpp#L184)
- **Category**: A6 · Performance & Code Quality
- **Confidence**: 99/100
- **Finding**: For a positive setback that passes the geometry checks, Generate subtracts each trimmed face from its shoulder strip and the complete solid from the bevel strip before the trajectory worker starts. Input and repaint processing wait for those operations.
- **Trace**: `Main.qml:754` calls `App.Machining.generate()`. `SceneMachining::generate` invokes `trimError` at `scenemachining.cpp:324`, before launching the worker at line 337. `StraightEdgeSource::trimError` calls `stripCoverageError` twice in its loop and once for the bevel (lines 202–213). Each call executes `BRepAlgoAPI_Cut::Build()` synchronously.
- **Mitigation**: Perform the coverage checks in background Generate work against a retained, thread-safe CAD snapshot. Preserve the existing failure order and validate the source revision before publishing. Keep scene changes on the GUI thread.

#### [D-018] STEP completion traverses the solid on the GUI thread

- **File**: [src/viewport/occcontroller.cpp:687](../../src/viewport/occcontroller.cpp#L687)
- **Category**: A6 · Performance & Code Quality
- **Confidence**: 98/100
- **Finding**: Finishing a STEP import can block input and repainting while the application maps the solid and checks every native face. Cost depends on CAD complexity; no duration was measured.
- **Trace**: The worker’s `finished` signal queues `finishModelLoad` on the GUI controller (`occcontroller.cpp:674–675`). `CadLoadResult::nativeXyzDatums` maps topology and constructs a surface adaptor for every face (`cadloadworker.cpp:35–59`). `refineContacts` requests the same immutable data again (`occcontroller.cpp:241`).
- **Mitigation**: Compute and retain the datum result, including errors, with the immutable import in the worker. Use that result for both completion and later native-face checks; keep independent checks of current source bytes.

#### [D-019] Calibration and Resume status bindings perform synchronous file I/O

- **File**: [src/application/scene/scenecalibration.cpp:523](../../src/application/scene/scenecalibration.cpp#L523)
- **Category**: A6 · Performance & Code Quality
- **Confidence**: 96/100
- **Finding**: Reevaluating display state can reparse placement/settings files and hash CAD on the GUI thread. Multiple bindings read the same underlying status; a paused, Resume-eligible run also repeats checks on PLC updates. No duration was measured.
- **Trace**: `Main.qml:568,574` uses `canGenerate` and `unavailableReason`; both reach `availabilityStatus`, then `gaugeStatus`, `recordStatus` and `DrawingFaceSelection::revisionError` (`occviewport.cpp:300`). Separately, `ProbeRun::observePlc` emits `availabilityChanged` (`proberun.cpp:297`); preparation relays it to `Main.qml:430` and `ModeToolBar.qml:384`. Both `interruptionStatus` and `canResumeCalibration` call `sourceError` (`scenemachiningpreparation.cpp:711,720`) when Resume is eligible.
- **Mitigation**: Publish one display result per relevant source change. Keep fresh disk checks at the actual Generate, Sampling, Start and Resume boundaries; a cached UI result must never authorize motion.

#### [D-020] Normalization can return a successful zero direction for finite input

- **File**: [src/geometry/utils.cpp:128](../../src/geometry/utils.cpp#L128)
- **Category**: A5 · Error Handling & Validation
- **Confidence**: 99/100
- **Finding**: A finite component such as `1e200` passes `allFinite()`, but squaring it exceeds the range of `double`. The squared norm is infinite; division by its square root returns zero in an engaged optional.
- **Trace**: `normalize` at lines 124–132 tests finiteness of the input, not its squared length. `ChamferPath::initializeStraight` uses the result to construct a basis (`chamferpath.cpp:253–260`); the subsequent basis check rejects it. This traced path fails closed, not with accepted invalid motion.
- **Mitigation**: Use a scale-safe norm and reject a nonfinite or too-small length. Return success only for a valid unit direction.

#### [D-021] The selected CAD edge label can keep its old workpiece name

- **File**: [src/application/scene/scenemachining.cpp:149](../../src/application/scene/scenemachining.cpp#L149)
- **Category**: A4 · API, Naming & C++ Correctness
- **Confidence**: 93/100
- **Finding**: Renaming a workpiece changes the value returned by `edgeName`, but need not update an open Machining panel.
- **Trace**: `edgeName` reads the mutable target name; its declared notifier is `inputChanged` (`scenemachining.h:20`). `renameObject` calls `setName` and emits the object’s `nameChanged`, not the machining notifier. `MachiningPanel.qml:121` binds the label to `edgeName`.
- **Mitigation**: Notify the label on both target rename and input replacement. Do not repurpose `inputChanged` for a rename: `Main.qml:151` closes the editor on that signal.

#### [D-022] Appending a motion segment makes an extra copy of its preview points

- **File**: [src/trajectories/motion/motionbuilder.cpp:148](../../src/trajectories/motion/motionbuilder.cpp#L148)
- **Category**: A6 · Performance & Code Quality
- **Confidence**: 100/100
- **Finding**: The successful append creates an intermediate array of all but the first point. Every point includes six joint coordinates and a 4×4 matrix.
- **Trace**: `appendPath` builds and checks `points` at lines 108–132 and passes `points.mid(1)` to append at line 148. Qt 6.8.3’s `QtCore/qlist.h:980` allocates and copies a partial `mid` range; the same header exposes iterator-range `append`.
- **Mitigation**: Append the iterator range starting at the second point directly after validation. Keep the shared phase-boundary point and the all-or-nothing append.

#### [D-023] Generate expands the same central timestamps for each IK retry

- **File**: [src/trajectories/chamfer/chamfercentralvalidation.cpp:103](../../src/trajectories/chamfer/chamfercentralvalidation.cpp#L103)
- **Category**: A6 · Performance & Code Quality
- **Confidence**: 99/100
- **Finding**: If more than one inverse-kinematics candidate reaches the central path, Generate reallocates and fills the same time and phase arrays for each candidate, even if a candidate fails at the first pose. The permitted schedule can contain 199,999 timestamps.
- **Trace**: `ChamferMotion::create` retries candidates (`chamfermotion.cpp:147–150`). `appendCentral` reuses `ChamferCentralPreparation`, but each `MotionBuilder::appendPath` calls `CentralPath::schedule` (`motionbuilder.cpp:97`); lines 103–110 expand the cached spans independently of the candidate.
- **Mitigation**: Materialize the immutable schedule when the first candidate needs it and share it with subsequent candidates. Preserve per-candidate joint solves, checks and failure order.

#### [D-024] The network profile model rebuilds an invariant role table

- **File**: [src/application/devices/deviceprofilemodel.cpp:94](../../src/application/devices/deviceprofilemodel.cpp#L94)
- **Category**: A1 · Model Contracts
- **Confidence**: 99/100
- **Finding**: Each `roleNames()` query copies the default role hash and inserts the same `driver` role. This is avoidable allocation, not missing model data.
- **Trace**: `DeviceProfileModel::roleNames` at lines 92–97 performs the same insertion each time. `DriverRole` is constant and `data()` handles it at line 35; Network and ConnectionsTable consume this model.
- **Mitigation**: Construct the default-plus-driver role table once and return the implicitly shared hash. No timing benefit was measured.

---

### Investigation targets (human verification needed)

No additional 60–79/100 targets retained. The unmeasured runtime effects and omitted checks above are not counted as findings.

---

### Summary

| Category | Lint | Deep | Investigate | Total |
|---|---:|---:|---:|---:|
| Python pattern rules | 304 | 0 | 0 | 304 |
| A1 · Model Contracts | 0 | 1 | 0 | 1 |
| A2 · Ownership & Lifecycle | 0 | 0 | 0 | 0 |
| A3 · Thread Safety | 0 | 0 | 0 | 0 |
| A4 · API, Naming & C++ Correctness | 0 | 1 | 0 | 1 |
| A5 · Error Handling & Validation | 0 | 14 | 0 | 14 |
| A6 · Performance & Code Quality | 0 | 8 | 0 | 8 |
| **Total** | **304** | **24** | **0** | **328** |

Findings below confidence 60 are suppressed.

## QML Code Review Report

**Scope**: files: `src/application/qml/` and `qml/Modules/` (all `.qml` under both requested roots)

**Files reviewed**: 44

**Issues found**: 435 (426 from lint, 41 from qmllint within that count, 9 from deep analysis)

**Agents**: 4 read-only shard reviewers; A1–A7 applied in each shard; cross-shard checks best effort.

**qmllint**: ran on all 44 files; exact tool status: `qmllint: ran (D:/Qt/6.8.3/mingw_64/bin\qmllint.EXE)`

---

### Lint findings

Locations are repository-relative. `QL:` rows are from the Qt 6.8.3 executable; all other rows are from the Python scanner. The [Qt 6.8 SpinBox API](https://doc.qt.io/qt-6.8/qml-qtquick-controls-spinbox.html) defines the two conversion callbacks, and [QQmlPropertyMap](https://doc.qt.io/qt-6.8/qqmlpropertymap.html) intentionally exposes dynamic keys.

<details>
<summary>All 426 diagnostics: 19 rules, locations and Qt 6.8.3 assessment</summary>

| Rule | Count | Locations | Mitigation / assessment |
|---|---:|---|---|
| QL:incompatible-type · Selection ID list types disagree | 1 | `src/application/qml/Main.qml:88` | `WorkspaceController` exposes `QList<quint32>` but Main advertises `list<real>` and forwards it to ScenePanel. Preserve the source sequence type (for example via inference or `var` at both boundaries) rather than implicitly converting every ID. Selection highlighting and action enablement consume it; runtime behavior was not tested. |
| QL:missing-property · Static type lacks member | 3 | `src/application/qml/Views/Workspace/RefineFramePanel.qml:167,338,495` | `planes` is a JSON key, and `Repeater.itemAt()` returns an `Item` even when its delegate adds `valid`. Check shape/readiness and use a typed interface where possible; these warnings alone do not prove the members are absent at runtime. |
| QL:unqualified · Unqualified names | 18 | `src/application/qml/Main.qml:667,677,678,681,682,712,713,714,716,719,721`<br>`src/application/qml/Views/Workspace/CalibrationResultWindow.qml:65,75,78,85,88,113,114` | Qualify the intended owner or explicitly supply the required delegate property. Check actual lexical scope before renaming. |
| QL:unresolved-type · QQmlPropertyMap unavailable to type analysis | 16 | `src/application/qml/Main.qml:414`<br>`src/application/qml/Views/Dashboard/DeltaPanel/DeltaModuleAP.qml:88`<br>`src/application/qml/Views/Dashboard/DeltaPanel/DeltaPanel.qml:15,16,17,18`<br>`src/application/qml/Views/Dashboard/FtsPanel/FtsBars.qml:45`<br>`src/application/qml/Views/Dashboard/FtsPanel/FtsPanel.qml:14,15,16,17,18,58,66`<br>`src/application/qml/Views/Network/ConnectionsTable.qml:113`<br>`src/application/qml/Views/Network/Network.qml:28` | The runner exposes a live property map. Check registration and type metadata; static lint cannot prove the types or availability of its dynamic keys. Do not infer failed device I/O from these warnings. |
| QL:unused-imports · Unused import | 1 | `src/application/qml/Views/Workspace/RefineFrameIconRow.qml:2` | Remove the import if no type or attached property depends on it. |
| QL:use-proper-function · SpinBox conversion callbacks | 2 | `qml/Modules/Components/QxSpinBox.qml:19`<br>`src/application/qml/Views/Workspace/RefineFramePanel.qml:545` | `textFromValue` and `valueFromText` are documented callable properties of SpinBox. Preserve callback semantics; the static warning is not evidence that the callback is missing. |
| BND-1 · Dynamically typed properties | 23 | `src/application/qml/Views/Dashboard/DeltaPanel/DeltaModuleAP.qml:15,16,17,18,20,24,25`<br>`src/application/qml/Views/Dashboard/DeltaPanel/LedsPanel.qml:12`<br>`src/application/qml/Views/Network/ConnectionsTable.qml:33,72,107`<br>`src/application/qml/Views/Workspace/CalibrationResultWindow.qml:12,14,16,111`<br>`src/application/qml/Views/Workspace/LocateSpherePanel.qml:18`<br>`src/application/qml/Views/Workspace/MachiningPanel.qml:19,167`<br>`src/application/qml/Views/Workspace/PropertiesPanel.qml:15,20,157,371`<br>`src/application/qml/Views/Workspace/RefineFramePanel.qml:684` | Use concrete types for stable interfaces. Retain `var` for genuinely heterogeneous values or dynamic property maps. |
| BND-2 · Imperative property writes | 15 | `src/application/qml/Main.qml:46,53,69,108,200,306,307,580`<br>`src/application/qml/Views/Network/Network.qml:30,31,32,33`<br>`src/application/qml/Views/Viewport3D/RobotViewport.qml:28`<br>`src/application/qml/Views/Workspace/RefineFramePanel.qml:95`<br>`src/application/qml/Views/Workspace/ScenePanel.qml:187` | Identify a live binding that must survive each write. Closing an editor, clearing a window during destruction or populating editable fields can intentionally replace a value. |
| BND-5 · List change notification | 10 | `src/application/qml/Main.qml:88`<br>`src/application/qml/Views/Workspace/EndEffectorPanel.qml:14,15,24`<br>`src/application/qml/Views/Workspace/RefineFramePanel.qml:27,67,68,72`<br>`src/application/qml/Views/Workspace/ScenePanel.qml:16,102` | Check whether the code mutates a list in place or replaces the property. Use a model only if consumers need per-item notifications. |
| IMG-1 · Image decode size | 9 | `qml/Modules/Components/QxCollapsibleSection.qml:30`<br>`qml/Modules/Components/QxSpinBox.qml:44`<br>`qml/Modules/Components/QxSwitch.qml:44`<br>`src/application/qml/MenuBar/MainMenuBar.qml:49`<br>`src/application/qml/Views/Workspace/LocateSpherePanel.qml:92`<br>`src/application/qml/Views/Workspace/ModeToolBar.qml:200`<br>`src/application/qml/Views/Workspace/RefineFrameIconRow.qml:13`<br>`src/application/qml/Views/Workspace/ScenePanel.qml:125,133` | Specify an appropriate rasterization size for reusable SVGs when beneficial; preserve device-pixel-ratio quality. No GPU usage was measured. |
| IMP-2 · Versioned imports | 78 | `qml/Modules/Components/QxBusyIndicator.qml:5`<br>`qml/Modules/Components/QxButton.qml:5`<br>`qml/Modules/Components/QxCheckBox.qml:4`<br>`qml/Modules/Components/QxCollapsibleSection.qml:4`<br>`qml/Modules/Components/QxComboBox.qml:6`<br>`qml/Modules/Components/QxGroupBox.qml:5`<br>`qml/Modules/Components/QxHField.qml:5`<br>`qml/Modules/Components/QxLed.qml:3`<br>`qml/Modules/Components/QxPanel.qml:6`<br>`qml/Modules/Components/QxProgressBar.qml:6`<br>`qml/Modules/Components/QxPropertiesPanel.qml:1`<br>`qml/Modules/Components/QxScrollView.qml:5`<br>`qml/Modules/Components/QxSpinBox.qml:4`<br>`qml/Modules/Components/QxSwitch.qml:5`<br>`qml/Modules/Components/QxTextInput.qml:5`<br>`qml/Modules/Components/QxToolButton.qml:5`<br>`qml/Modules/Components/QxVField.qml:5`<br>`qml/Modules/Styles/Colors.qml:3`<br>`qml/Modules/Styles/Fonts.qml:3`<br>`src/application/qml/Main.qml:6,7,16,17`<br>`src/application/qml/MenuBar/MainMenuBar.qml:4`<br>`src/application/qml/Views/Dashboard/DeltaPanel/DeltaModuleAP.qml:6,7,9`<br>`src/application/qml/Views/Dashboard/DeltaPanel/DeltaModuleInput.qml:4,5`<br>`src/application/qml/Views/Dashboard/DeltaPanel/DeltaModuleOutput.qml:4,5`<br>`src/application/qml/Views/Dashboard/DeltaPanel/DeltaPanel.qml:4,5,7`<br>`src/application/qml/Views/Dashboard/DeltaPanel/LedsPanel.qml:6,7`<br>`src/application/qml/Views/Dashboard/FtsPanel/FtsBars.qml:5,6,8`<br>`src/application/qml/Views/Dashboard/FtsPanel/FtsPanel.qml:4,5,7`<br>`src/application/qml/Views/Network/ConnectionsTable.qml:7,8`<br>`src/application/qml/Views/Network/Network.qml:5,6,8`<br>`src/application/qml/Views/Network/NetworkPanel.qml:5`<br>`src/application/qml/Views/Viewport3D/RobotViewport.qml:3,4`<br>`src/application/qml/Views/Workspace/CalibrationResultWindow.qml:5,6`<br>`src/application/qml/Views/Workspace/EndEffectorPanel.qml:5,6`<br>`src/application/qml/Views/Workspace/LocateSpherePanel.qml:6,7,8`<br>`src/application/qml/Views/Workspace/MachiningPanel.qml:6,7,8`<br>`src/application/qml/Views/Workspace/ModeToolBar.qml:4,5`<br>`src/application/qml/Views/Workspace/PropertiesPanel.qml:6,7,8`<br>`src/application/qml/Views/Workspace/RefineFrameIconRow.qml:4`<br>`src/application/qml/Views/Workspace/RefineFramePanel.qml:6,7,8,9`<br>`src/application/qml/Views/Workspace/ScanPathPanel.qml:4,5`<br>`src/application/qml/Views/Workspace/ScenePanel.qml:8,9,10`<br>`src/application/qml/Views/Workspace/WorkflowPanel.qml:5,6,7` | A versioned import is legal in 6.8.3. Preserve a deliberate project module version; dropping it changes which revisions may be visible. |
| IMP-3 · Controls style | 10 | `qml/Modules/Components/QxButton.qml:2`<br>`qml/Modules/Components/QxGroupBox.qml:2`<br>`qml/Modules/Components/QxPanel.qml:2`<br>`qml/Modules/Components/QxProgressBar.qml:2`<br>`qml/Modules/Components/QxScrollView.qml:2`<br>`qml/Modules/Components/QxSwitch.qml:2`<br>`qml/Modules/Components/QxTextInput.qml:2`<br>`qml/Modules/Components/QxToolButton.qml:2`<br>`src/application/qml/Main.qml:3`<br>`src/application/qml/Views/Network/NetworkPanel.qml:2` | Check the concrete control and imported style before changing it; several components already explicitly import Basic. |
| ORD-1 · Member ordering | 189 | `qml/Modules/Components/QxBusyIndicator.qml:22,49`<br>`qml/Modules/Components/QxCollapsibleSection.qml:16,26,33,49`<br>`qml/Modules/Components/QxComboBox.qml:31,55,79`<br>`qml/Modules/Components/QxGroupBox.qml:34`<br>`qml/Modules/Components/QxHField.qml:28`<br>`qml/Modules/Components/QxPanel.qml:24,47`<br>`qml/Modules/Components/QxProgressBar.qml:31,49,72`<br>`qml/Modules/Components/QxScrollView.qml:16,25`<br>`qml/Modules/Components/QxSpinBox.qml:38`<br>`qml/Modules/Components/QxSwitch.qml:13`<br>`qml/Modules/Components/QxTextInput.qml:52`<br>`qml/Modules/Components/QxVField.qml:29,37`<br>`src/application/qml/Main.qml:86,281,322,408,501,526,553,620,628,639,728`<br>`src/application/qml/MenuBar/MainMenuBar.qml:15,27,58`<br>`src/application/qml/Views/Dashboard/DeltaPanel/DeltaModuleAP.qml:45,73`<br>`src/application/qml/Views/Dashboard/DeltaPanel/DeltaModuleInput.qml:34`<br>`src/application/qml/Views/Dashboard/DeltaPanel/DeltaPanel.qml:29,41`<br>`src/application/qml/Views/Dashboard/DeltaPanel/LedsPanel.qml:30`<br>`src/application/qml/Views/Dashboard/FtsPanel/FtsBars.qml:32`<br>`src/application/qml/Views/Dashboard/FtsPanel/FtsPanel.qml:27`<br>`src/application/qml/Views/Network/ConnectionsTable.qml:28,31,47,61,88,103,148,171,211`<br>`src/application/qml/Views/Network/Network.qml:36,61,73,125,138,168,173`<br>`src/application/qml/Views/Network/NetworkPanel.qml:25,49`<br>`src/application/qml/Views/Workspace/CalibrationResultWindow.qml:55,60,73,84,104,110,130,144,153,160`<br>`src/application/qml/Views/Workspace/EndEffectorPanel.qml:24,56,67,74,81,92,101,111,125,141,149,159,178`<br>`src/application/qml/Views/Workspace/LocateSpherePanel.qml:17,61,69,87,97,106,155,167,180`<br>`src/application/qml/Views/Workspace/MachiningPanel.qml:18,111,121,130,133,148,166,173,182,192`<br>`src/application/qml/Views/Workspace/ModeToolBar.qml:27,53,113,129,148,158,224,367`<br>`src/application/qml/Views/Workspace/PropertiesPanel.qml:54,79,93,119,131,148,156,164,186,195,245,253,263,271,283,293,306,325,343,361,370,381,395`<br>`src/application/qml/Views/Workspace/RefineFrameIconRow.qml:11,17`<br>`src/application/qml/Views/Workspace/RefineFramePanel.qml:47,54,77,300,423,428,439,446,465,472,481,487,503,519,558,572,588,593,604,609,613,666,675,682,702,705,711,731,733,764`<br>`src/application/qml/Views/Workspace/ScanPathPanel.qml:23,34,44,75,95,106`<br>`src/application/qml/Views/Workspace/ScenePanel.qml:71,82,95,128,136,142,166,213,287,299`<br>`src/application/qml/Views/Workspace/WorkflowPanel.qml:23,73,93,103,123` | Treat as a source-order convention, not a layout failure. Only reorder where initialization and default child/stacking order are preserved. |
| PRF-1 · Transparent rectangles | 12 | `qml/Modules/Components/QxComboBox.qml:73`<br>`qml/Modules/Components/QxScrollView.qml:23`<br>`qml/Modules/Components/QxTextInput.qml:28`<br>`src/application/qml/Views/Network/ConnectionsTable.qml:37`<br>`src/application/qml/Views/Network/NetworkPanel.qml:32`<br>`src/application/qml/Views/Workspace/ModeToolBar.qml:100,122,231`<br>`src/application/qml/Views/Workspace/ScenePanel.qml:150,165,257,309` | Keep rectangles that draw a border or change color in another state. Replace with `Item` only when there is no drawing to preserve. |
| PRF-3 · Clipping | 16 | `qml/Modules/Components/QxComboBox.qml:87`<br>`qml/Modules/Components/QxScrollView.qml:14`<br>`qml/Modules/Components/QxSpinBox.qml:29`<br>`src/application/qml/Views/Network/ConnectionsTable.qml:97,152`<br>`src/application/qml/Views/Workspace/CalibrationResultWindow.qml:104`<br>`src/application/qml/Views/Workspace/EndEffectorPanel.qml:56`<br>`src/application/qml/Views/Workspace/MachiningPanel.qml:111`<br>`src/application/qml/Views/Workspace/ModeToolBar.qml:150`<br>`src/application/qml/Views/Workspace/PropertiesPanel.qml:81,131,202,293`<br>`src/application/qml/Views/Workspace/RefineFramePanel.qml:558,718`<br>`src/application/qml/Views/Workspace/ScenePanel.qml:82` | Retain clipping that prevents content from bleeding outside its viewport. Profile before removing clipping for batching. |
| PRF-5 · Rich text | 4 | `qml/Modules/Components/QxGroupBox.qml:17`<br>`qml/Modules/Components/QxPanel.qml:54`<br>`src/application/qml/Views/Dashboard/DeltaPanel/DeltaModuleAP.qml:36,64` | Use plain text only for content that does not require markup. Do not remove intended formatting. |
| STY-1 · Root ID convention | 8 | `qml/Modules/Components/QxButton.qml:7`<br>`qml/Modules/Components/QxGroupBox.qml:7`<br>`qml/Modules/Components/QxPropertiesPanel.qml:3`<br>`qml/Modules/Components/QxTextInput.qml:7`<br>`qml/Modules/Styles/Colors.qml:5`<br>`qml/Modules/Styles/Fonts.qml:5`<br>`qml/Modules/Styles/Metrics.qml:5`<br>`src/application/qml/Views/Workspace/RefineFrameIconRow.qml:6` | Use a root ID where children need an explicit reference; this is not a Qt 6.8.3 load requirement. |
| STY-3 · Grouped property notation | 10 | `qml/Modules/Components/QxSpinBox.qml:14`<br>`src/application/qml/Main.qml:657`<br>`src/application/qml/Views/Workspace/ModeToolBar.qml:93,96,190`<br>`src/application/qml/Views/Workspace/ScenePanel.qml:223,234,300`<br>`src/application/qml/Views/Workspace/WorkflowPanel.qml:36,39` | Group related attached/subproperties for readability when binding semantics remain the same. |
| STY-6 · ID naming | 1 | `src/application/qml/Views/Dashboard/DeltaPanel/DeltaPanel.qml:72` | Prefer lower camel case when renaming the ID and all of its references. |

</details>

---

### Deep analysis findings

#### [D-025] EG22 can replace the operator’s selected measurements while CAD loads

- **File**: [src/application/qml/Views/Workspace/LocateSpherePanel.qml:38](../../src/application/qml/Views/Workspace/LocateSpherePanel.qml#L38)
- **Category**: A7 · Logic & Wiring
- **Confidence**: 99/100
- **Finding**: If the operator selects a rough-measurement file before EG22 CAD finishes loading, the preview can switch to previously saved or default measurements. Apply then uses that replacement preview.
- **Trace**: The file dialog passes `selectedFile` to `loadFile` at line 46. `SceneEndGaugePlacement::preview` reads those measurements into a local fixture draft and returns `waiting` when the CAD revision is missing (`sceneendgaugeplacement.cpp:474–488,501–505`). CAD completion emits `availabilityChanged` (`scenecalibration.cpp:356–361`). The QML handler calls `loadFile("")`, which reconstructs the draft from the saved/default source instead of the selected URL.
- **Mitigation**: Retain the selected measurement URL or parsed fixture draft across CAD loading. Retry that same input when the CAD becomes available; use the default only if the operator did not select another file.

#### [D-026] PLC indicators keep showing stale I/O as current

- **File**: [src/application/qml/Views/Dashboard/DeltaPanel/DeltaPanel.qml:20](../../src/application/qml/Views/Dashboard/DeltaPanel/DeltaPanel.qml#L20)
- **Category**: A7 · Logic & Wiring
- **Confidence**: 99/100
- **Finding**: After a failed SNAPSHOT, the PLC panel still renders the previous inputs and outputs as live, and leaves manual switches enabled. The main footer can also keep its green AUT EXT indication. A connected socket does not establish that the displayed I/O is current.
- **Trace**: `PlcDevice::snapshotFailed` at `plcdevice.cpp:313` publishes `plcIoCurrent=false` without clearing the last values or disconnecting during the first retry. `DeltaPanel.qml:15–20` considers only socket connectivity; `Main.qml:413–414` combines the same connectivity with the retained X1.0 bit. Backend motion guards remain separate.
- **Mitigation**: Distinguish socket connectivity from current I/O in the visual state. Show stale values as unavailable or explicitly last-known, avoid a green AUT EXT indication without fresh feedback, and distinguish commands that require current state from deliberately available stop actions.

**Contract distinction:** The footer currently implements the documented “connected and X1.0” color rule. The observed gap is that retained feedback looks current, not that Start bypasses its freshness guard. Distinguishing stale state in the footer would also require updating the display contract; the dashboard and backend are separate.

#### [D-027] The force monitor prints the bar limit instead of an out-of-range reading

- **File**: [qml/Modules/Components/QxProgressBar.qml:73](../../qml/Modules/Components/QxProgressBar.qml#L73)
- **Category**: A7 · Logic & Wiring
- **Confidence**: 100/100
- **Finding**: The numeric readout silently saturates with the graphic. For example, a hypothetical published Fy of 700 N shows `660.000`, indistinguishable from an actual 660 N reading.
- **Trace**: `FtsDevice` publishes force counts divided by one million without a display-range clamp (`ftsdevice.cpp:335–340`). `FtsBars.qml:23–30,45–47` supplies the measured value and the per-axis range. `QxProgressBar.qml:15` aliases the input to `pb.value`; [Qt 6.8.3’s `QQuickProgressBar::setValue`](https://github.com/qt/qtdeclarative/blob/v6.8.3/src/quicktemplates/qquickprogressbar.cpp#L129-L141) clamps that property before line 73 formats it.
- **Mitigation**: Keep the measured value separately, bind the bounded bar to it and format the numeric label from the unclamped reading. Preserve the reserved label width.

#### [D-028] Restarting force streaming briefly exposes the previous session’s values

- **File**: [src/application/qml/Views/Dashboard/FtsPanel/FtsBars.qml:45](../../src/application/qml/Views/Dashboard/FtsPanel/FtsBars.qml#L45)
- **Category**: A7 · Logic & Wiring
- **Confidence**: 98/100
- **Finding**: After restarting a stream, the monitor can present the previous session’s six values as new measurements until the first new batch is published. If no further packet arrives after the first, the old readings can remain until reception times out.
- **Trace**: `FtsDevice::onReadyRead` publishes `streaming=true` before appending the first sample; axis values are published through `processBatch` only once the 16 ms batch threshold is reached (`ftsdevice.cpp:255–273`). `publishControlState` does not replace the axes, and `DeviceRunner::onStateReady` retains keys absent from the incoming update. The QML binding uses `streaming` as its sole sample-readiness test.
- **Mitigation**: Publish a coherent first measurement together with the ready state, or track whether the current stream has published a sample. Display unavailable rather than the previous session’s readings in the interim.

#### [D-029] A transient workpiece placement save failure disables retry

- **File**: [src/application/qml/Views/Workspace/LocateSpherePanel.qml:173](../../src/application/qml/Views/Workspace/LocateSpherePanel.qml#L173)
- **Category**: A7 · Logic & Wiring
- **Confidence**: 99/100
- **Finding**: If another process temporarily holds the placement-store lock, Apply reports the error and disables itself. Releasing the lock does not re-enable Apply; the operator must browse for an input again to retry an otherwise valid placement.
- **Trace**: Apply is enabled by `preview.ready` at line 168. Every workpiece failure sets that flag false at line 173. `replaceRecord` can fail solely because `tryLock(0)` fails (`sceneendgaugeplacement.cpp:55–59`); `SceneEndGaugePlacement::apply` retains `m_draft` on failure (lines 630–640). There is no readiness notification when the lock becomes available.
- **Mitigation**: Keep the valid draft retryable after a transient lock or write failure. Distinguish that outcome from invalidated source data that actually require a new preview; retain the backend’s source and revision checks on every Apply.

#### [D-030] Selecting an exclusion ignores a rejected picking transition

- **File**: [src/application/qml/Views/Workspace/RefineFramePanel.qml:244](../../src/application/qml/Views/Workspace/RefineFramePanel.qml#L244)
- **Category**: A7 · Logic & Wiring
- **Confidence**: 97/100
- **Finding**: Selecting a skipped row updates its selected index and viewport highlight even when entering point-pick mode failed. The editor can therefore show a new selected exclusion without establishing the corresponding picking state.
- **Trace**: `selectSkip` calls `beginPointPicking`, then unconditionally sets `selectedSkip` and calls `syncGridSelection`. `beginPointPicking` returns early when `showFace` fails at line 235. `OccController::showRefineFace` restores the previous face and returns the presentation error at `occcontroller.cpp:184–189`.
- **Mitigation**: Return whether the picking transition succeeded and update the row selection and highlight only on success. Keep the prior selection and display the existing error after rejection.

#### [D-031] A margin keystroke synchronously rebuilds up to 10,000 grid points

- **File**: [src/application/qml/Views/Workspace/RefineFramePanel.qml:692](../../src/application/qml/Views/Workspace/RefineFramePanel.qml#L692)
- **Category**: A6 · Performance & Code Quality
- **Confidence**: 99/100
- **Finding**: Each accepted text edit to a margin can run a complete CAD preview before the GUI handles the next input. Typing several digits repeats the operation for intermediate values the operator does not keep.
- **Trace**: `onTextEdited` calls `refreshGrid`, which calls `OccController::updateRefineGrid` at line 140. The controller runs `face.preview` and updates the viewport synchronously (`occcontroller.cpp:381–390`). Preview computes face bounds and classifies every grid point against the trimmed face (`occviewport.cpp:169–171,196–198,232–241`).
- **Mitigation**: Keep draft text immediate, coalesce preview requests, and compute the numerical result away from the GUI thread using a safe CAD snapshot. Apply only the latest matching draft result on the GUI thread. Preserve the final validation on Save.

#### [D-032] Hidden scene groups filter the entire document and instantiate collapsed rows

- **File**: [src/application/qml/Views/Workspace/ScenePanel.qml:163](../../src/application/qml/Views/Workspace/ScenePanel.qml#L163)
- **Category**: A4 · ListView & Delegates
- **Confidence**: 99/100
- **Finding**: Collapsing a group hides its column but does not stop its `Repeater` from creating every object row. Groups hidden by the current workspace still filter the document and can still instantiate rows.
- **Trace**: All seven group delegates bind `objects` to `objectsForGroup` at line 102. That function filters `sceneModel.objects` and calls the C++ `calibrationObject` predicate for each entry at lines 36–51. Group and column visibility change at lines 110 and 160; the delegate model remains `group.objects` unconditionally. `SceneModel::publishObject` and `removeObjects` notify the full collection.
- **Mitigation**: Give hidden or collapsed groups an empty model and evaluate their filter only when opened. Keep expansion and object selection independent of the lifetime of row delegates.

#### [D-033] All Properties panels use a different body color from the shared palette

- **File**: [qml/Modules/Components/QxPropertiesPanel.qml:4](../../qml/Modules/Components/QxPropertiesPanel.qml#L4)
- **Category**: A7 · Logic & Wiring
- **Confidence**: 100/100
- **Finding**: The common panel body is `#181818`, although its comment and the QML contract specify `Colors.background.dp01`, which is `#1E1E1E`. All six right-hand panel types inherit the mismatch.
- **Trace**: `Colors.qml:8` defines `dp01`; `QxPanel.qml:31` paints `panelColor`. The Properties, Locate, Refine Frame, Scan Path, Machining and End Effector panels derive from `QxPropertiesPanel` without overriding that color.
- **Mitigation**: Bind the common body color to the existing `Colors.background.dp01` palette entry, just as the header uses its shared palette entry.

---

### Investigation targets (human verification needed)

No additional 60–79/100 targets retained. The unmeasured runtime effects and omitted checks above are not counted as findings.

---

### Summary

| Category | Lint | Deep | Investigate | Total |
|---|---:|---:|---:|---:|
| Python pattern rules | 385 | 0 | 0 | 385 |
| Qt 6.8.3 qmllint | 41 | 0 | 0 | 41 |
| A1 · Bindings & Properties | 0 | 0 | 0 | 0 |
| A2 · Layout & Anchoring | 0 | 0 | 0 | 0 |
| A3 · Component Loading & Lifecycle | 0 | 0 | 0 | 0 |
| A4 · ListView & Delegates | 0 | 1 | 0 | 1 |
| A5 · States, Transitions & Migration | 0 | 0 | 0 | 0 |
| A6 · Performance & Code Quality | 0 | 1 | 0 | 1 |
| A7 · Logic & Wiring | 0 | 7 | 0 | 7 |
| **Total** | **426** | **9** | **0** | **435** |

Findings below confidence 60 are suppressed.

## Coverage ledger

Files were sorted by repository path within each language and split into contiguous, approximately line-balanced shards. Each range is inclusive in that language’s inventory; paired headers and implementations were kept together where adjacent. Up to three reviewers ran at a time.

| Shard | First file | Last file | Files | Physical lines |
|---|---|---|---:|---:|
| cpp1 | `src/application/backendqmltypes.h` | `src/application/scene/proberun.h` | 18 | 2,571 |
| cpp2 | `src/application/scene/probesettingsio.h` | `src/application/scene/scenegeometry.h` | 8 | 2,241 |
| cpp3 | `src/application/scene/scenemachining.cpp` | `src/application/scene/scenemodel.h` | 6 | 2,436 |
| cpp4 | `src/application/scene/sceneobject.cpp` | `src/devices/fts/ftsdevice.cpp` | 14 | 2,415 |
| cpp5 | `src/devices/include/devices/abstractdevice.h` | `src/devices/rsi/rsidevice.cpp` | 10 | 2,367 |
| cpp6 | `src/geometry/boundedcylinder.cpp` | `src/trajectories/chamfer/chamferarclength.cpp` | 23 | 2,269 |
| cpp7 | `src/trajectories/chamfer/chamfercentralmotion.cpp` | `src/trajectories/include/trajectories/timedmotion.h` | 16 | 2,020 |
| cpp8 | `src/trajectories/motion/jointsegments.cpp` | `src/viewport/adapters/occrobotadapter.h` | 13 | 2,274 |
| cpp9 | `src/viewport/adapters/occsceneadapter.cpp` | `src/viewport/occt/occpartprops.h` | 18 | 2,196 |
| cpp10 | `src/viewport/occt/occscene.cpp` | `src/viewport/occt/straightedge.cpp` | 14 | 2,331 |
| qml1 | `qml/Modules/Components/QxBusyIndicator.qml` | `src/application/qml/Main.qml` | 21 | 1,741 |
| qml2 | `src/application/qml/MenuBar/MainMenuBar.qml` | `src/application/qml/Views/Workspace/CalibrationResultWindow.qml` | 13 | 1,253 |
| qml3 | `src/application/qml/Views/Workspace/EndEffectorPanel.qml` | `src/application/qml/Views/Workspace/PropertiesPanel.qml` | 5 | 1,441 |
| qml4 | `src/application/qml/Views/Workspace/RefineFrameIconRow.qml` | `src/application/qml/Views/Workspace/WorkflowPanel.qml` | 5 | 1,378 |
