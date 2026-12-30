# RoboCrap — subsystem contracts

Area-specific requirements referenced by [AGENTS.md](../../AGENTS.md). Read the sections required for
the task before changing behavior; verify implementation claims against current code/callers. User
instructions and the root mandatory rules still apply. Hardware, design notes and open questions are
in [ARCHITECTURE.md](ARCHITECTURE.md); this file states only constraints.

## Build and modules

- Root CMakeLists.txt owns project/options, dependency discovery, target subdirectories and
  installation. src/application/CMakeLists.txt declares robocrap and owns all application
  C++/QML/resources; it links Geometry, Kinematics, Trajectories, Devices, Viewport and the existing
  Qt/QML dependencies. RSI XML uses QtCore. Application has no public include directory; no target
  uses the legacy src include directory.
- RoboCrapGeometry (surfaces/math), RoboCrapKinematics (KR10 numerics) and RoboCrapTrajectories
  (animation and RSI sampling) are owned by src/{geometry,kinematics,trajectories}/CMakeLists.txt.
  Kinematics publicly links Geometry; Trajectories publicly links Kinematics. Each library exports only
  include/<capability>; Geometry also exports Eigen.
- RoboCrapDevices (src/devices, including src/devices/rsi) links QtNetwork, privately ws2_32 for the
  PLC RST close (`SO_LINGER`), and publicly links Geometry for the RSI stream values, numbered
  Search timing, wire rounding and contact evidence; no
  Trajectories dependency, QML registration or QQmlPropertyMap; its metatype metadata is extracted for
  consumers. DeviceHub, DeviceRunner and DeviceProfileModel are private Application code.
  PlcMessageManager is a Q_GADGET value held by PlcDevice, with dictionary APIs and a published
  header for the protocol enums; it has no QML registration.
- RoboCrap3D (src/viewport, URI RoboCrap.Viewport3D) requires bundled OCCT 8.0.0 and a Windows
  64-bit MinGW Qt kit; it publicly links Geometry and QtCore/Gui/Qml, privately OCCT, and has no
  Application/Trajectories dependency. It exports only include/viewport, including the singleton
  wrapper used by Application's instance wiring.
- RoboCrap3D and tools/cadstep2brep privately link TKDESTEP. robocrap_deploy_occt (cmake/DeployOcct.cmake)
  converts each resources/deploy/cad/**/*.stp through cmake/ConvertStep.cmake into
  <build>/generated/cad/<name>.brep only when inputs are newer; a failed conversion leaves no BREP.
  robocrap depends on that target and lists the BREPs in LINK_DEPENDS, so a changed BREP relinks it
  and reruns the POST_BUILD deployment. No STEP file is deployed.
- Viewport privately links TKPrim, TKBO and TKOffset for native extrusion/revolution, strip coverage and fixed-binormal bevel sweeps. Include these toolkits among the deployment roots.
- Trajectories publishes the central-motion, arc-length and path values held by saved motions.
  chamferpath.h exposes the shared path factory for ellipses and native CAD edges, phase bounds and entry/exit staging poses.
- Preserve URIs robocrap_qml_module, RoboCrap.Viewport3D, Components and Styles. The retired
  RoboCrap.Backend element names are registered by Application's backendqmltypes.h. Main uses App;
  other QML may keep Backend as the application-URI alias. RDTResponse stays the same queued
  Q_GADGET, with rdtResponse registered by an Application foreign wrapper.
- Application singletons (Machining, JobController, Playback, Measuring, EndEffectors, Scene,
  Hub, WorkspaceController) return main()-owned instances through create() and claimQmlSingleton:
  qFatal on a null instance, wrong thread or second live engine, then CppOwnership.
  QQmlEngine::setExternalSingletonInstance (Qt 6.12) is unavailable at the Qt 6.8 minimum.
  RobotController is not a QML type. main constructs ScenePlayback after the document and before
  machining and measuring, and the workspace after its document, machining and end-effector owners.
  Add no diagnostic context properties.
- Both hot-reload branches declare the same application module; QML_OPTIONS holds build flags only.
  Application QML/config live in src/application/qml; paths relative to Application keep the qml/...
  resource paths and the ON branch's /qml/config.json. Root hot_reload_config.json selects
  src/application/qml/Main.qml and mirrors src/application/qml; keep its qml entry (Main's cached
  qml/Modules import path) and the Components/Styles mappings. Reusable modules stay in qml/Modules.
  robocrap outputs to the build root (plus the configuration suffix); preserve explicit
  CMAKE_RUNTIME_OUTPUT_DIRECTORY overrides.
- Application, the executable's declaring directory, attaches the OCCT POST_BUILD deployment helper;
  root owns deployment setup and installation. Deployed CAD/resources stay beside the executable.
  File/type moves require owning source-list/import updates. Export `Icons` as a Styles 1.0
  singleton in both CMake and the source qmldir.
- Post-build and install seed missing `resources/icons/*.svg` beside the executable from
  `resources/deploy/icons/`, preserving local replacements. Discover SVGs at deployment only;
  never embed them, track them as configure inputs or add compile/link dependencies.
  In both hot-reload modes, before loading QML, main supplies `deployedIconDirectory` as the
  encoded local file URL of `applicationDirPath()/resources/icons/` including the trailing slash.
  Read only deployed icons at runtime. A same-name replacement requires just an application restart.
- Source layout: resources/qrc/ holds the compiled fonts (fonts.qrc → qrc:/fonts/).
  Post-build and install copy `resources/deploy/config/devices.json` beside the executable
  only if `devices.json` is absent there; never compile it into the application. resources/deploy/ holds what deployment copies
  beside the executable (cad/robot/kr10 BREPs, cad/**/*.stp converted to BREP); controller/
  holds KR C4 files (krl/R1/cell.src, krl/R1/Program/RSI/ programs, krl/R1/Program/UTILS/ helpers, templates/, rsi_config/, read-only
  snapshots/<date>/ copies of controller files); data/ holds input data that the application does not
  produce (probe point files, workpiece models). The executable-side layout (resources/cad,
  resources/icons and resources/occt) does not change with the source layout.
- `ROBOCRAP_RECORDS_DIR` is the CMake cache path for records (default `<repository>/records`,
  git-ignored). `SessionRecorder` writes a folder per recorded run. Manual FTS logs go directly
  under the records root. See [RECORDS_FORMAT.md](RECORDS_FORMAT.md).
- Provision [unversioned installation state](APPLICATION_STATE_FORMAT.md) under `ROBOCRAP_SETTINGS_DIR`. Assume one process; no concurrent-launch detection. Preserve in-process synchronization, operation exclusion and controller job ownership.
  Parse once with Qt, without duplicate-member rescanning. Require exactly table, spindle, measuring, sphere, endGauge and workpiece. Restore tools, attach the viewport, install the table and restore placements before constructing devices or opening the desktop. On state error show path and reason, await acknowledgement and exit. Never migrate on launch or restore desktop selection, motion, device or execution state.
- Producers check new inputs. SceneModel::commitSections merges changed sections into its latest accepted JSON root, skips identical content and installs it only after atomic write success. No save-time validation pass. CAD byte/revision and controller working-file checks remain independent. Stored references use `@cad/` for deployed CAD, `@source/` for the source root, ordinary relative paths for the settings directory, or absolute paths.

## Viewport and CAD

- The public controller header defines concrete drawing values without OCCT math types or
  scene/machining objects. SceneObject supplies analytic patches/curves/spheres, saved FK TCP
  phase/segment polylines and bounded diagnostics; SceneMachining supplies the normalized signed draft
  axis and length. Preserve 256 markers/128 normal positions, 64 ellipse markers and one edge-centre
  normal. SceneModel requests drawing acceptance before publishing; failed installation keeps the old
  object and accepted drawing cache. main attaches the empty document first.
- SPH25 and EG22 measured markers already use BASE coordinates. Never apply the CAD transform or a centre shift to them. Count all active readings even when drawing at most 256. Apply the mounting transform once to separate model-local Planar editor grids only. Neither display makes a preview a mounted owner.
- OccController owns the accepted DrawingDocument and DrawingPose; its window borrows both read-only
  and is destroyed first. OccController calls the window's OccViewport directly (looked up per call,
  null without a native surface) for document, selection, draft-axis and tool-frame updates and
  re-applies selection after insert/remove/visibility changes. Replay follows stable ID order, restores
  visibility/diagnostics/selection/draft axis, never reallocates IDs, and needs no application QObject
  pointer, curve resampling or FK.
- RobotController supplies DrawingPose with BASE-relative links, spindleModelInBase, probeModelInBase
  and optional toolTcpInBase (active tool) and erInBase (spindle only). For the probe multiply the
  current flange transform matrix by measuringTcpFrame() only when present and visible. Never use
  the CAD origin or a playback substitute. Cache frames without a surface; on recreation select the
  active tool before setRobot renders the cached pose. Renderer setters take absolute frames and
  compose no transforms. OccRobotAdapter converts to gp_Trsf; OccScene/OccPart keep OCCT types. OccPart applies style/transform at
  creation and keeps its AIS shape/selection/topmost state. World/TCP/ER axes are separate
  OccWorldAxes objects. Reuse one TCP axis set across tools; an absent frame hides its axes.
- OccScene stores only live parts keyed by PartId; its optional increasing counter starts at zero,
  permits the final representable ID, stays exhausted afterward and is never reset by removal. Erase a
  part only after OCCT removal succeeds; OccSceneAdapter keeps the IDs of application-object parts whose
  removal threw, retries them at its next removal and reports failures through OccController::message.
  Track selected visible part IDs (curves included) and keep
  unchanged outlines; equal application IDs can resolve to hidden/replaced parts. Keep unfinished
  outline handles/completion state through external failures; remove selection before hiding/deleting.
  Preserve selection styling and decorative picking/fit exclusion. A part without face boundaries
  (DrawingSphere: seam and pole edges not drawn) gets no outline; a hidden DrawingPart is not
  installed; a transparent part gets its own Selected/LocalDynamic style copies with its transparency.
- RobotViewport.qml hosts a native QWindow with its own arrow cursor. Leave cursor handling and drag
  grabs on both splitters to SplitView. No Qt Quick item draws over the viewport; busy state goes to the
  status bar (docs/solutions/OCCT_SCENE_OVERLAY.md records the verified overlay method). CadLoadWorker parses
  CAD; robot state, QML properties and OCCT presentation stay on the GUI thread. viewportReady means
  viewer initialization; ready means robot-preview readiness for kinematics.
- main.cpp requests the single robot load once after console wiring; QML recreation does not. There
  is no robot replacement or link deletion. Missing startup graphics data means wait, not clear. A
  failed link/tool insertion or initial HOME transform reports its stage and removes only that
  installation's parts; readiness requires complete success including both end-effector parts.
  Cleanup keeps part IDs until removal succeeds and reports failures without retrying.
- After initialization, a failed playback transform reports a console error and reapplies the last
  accepted matrices once to existing links, tools and axes, without deleting/recreating links,
  reloading CAD or running FK/IK; reject the candidate and stop playback without advancing elapsed
  time/phase. If restoration fails, report it and disable robot readiness; never claim restoration.
- Native-surface recreation may install cached graphics in the new empty scene without reloading
  assets or republishing the model; it is not movement-error recovery. Preserve application
  presentations. End-effector models are fixed:
  no tool CAD selection, Browse or Retry. Initial camera fitting stops after a gesture on that
  surface. Decorative parts (axes, markers, normals, work table and fixture stands) are non-selectable
  and excluded from fit bounds: OccScene marks their presentation structures infinite after display
  (OccPartProps::fitExcluded), never their AIS objects, because AIS_Shape computes an infinite
  object's shaded presentation as wireframe.
- RobotDefinition::kr10() builds the model and ordered link filenames/RGB without OCCT; robot geometry
  changes mean editing its constant table. RobotController's
  HOME/FK check and Generate's validRobot guard the values. robotgraphics.h supplies neutral graphics
  and the two tool paths in RobotTool order; adapters construct OCCT values; renderer link count comes
  from the supplied graphics.
- CadLoadWorker accepts absolute BREP and external STEP paths and returns ordered shapes/errors (CadLoadResult is
  worker-independent); OCCT parsing is serialized. One robot job loads seven links, then
  EE_WP-500.brep (measuring) and EE_GDZ-65-800A.brep (spindle); OccRobotAdapter installs them together
  and shows only the active tool. The spindle model sits at the flange matrix. The probe model keeps
  its CAD frame (ball centre at (0, 0, 127.7) mm) and sits at the flange matrix times the translation by
  the accepted ruby ball centre minus that point. On a changed centre update the model and axes
  at the current pose, or retain the new placement and frames for installation if not ready.
  Only the displayed end-effector part is pickable (as a whole; links are not): a left click on it
  gives OccController::toolSelectionRequested, and DrawingDocument::toolSelected highlights it in
  the same OccScene selection as the selected objects.
- Deployed DrawingModel BREP assets load once per path. A completed load redraws its users and keeps
  the original SHA-256 of its file bytes. Each external STEP selection queues a fresh request, including
  a retry at the same path. Only the matching Locate draft, startup instance or Browse request consumes its completion.
  Read and hash the same bytes, transfer in mm and retain one solid with its native locations.
  The STEP revision includes the source digest, OCCT version, import convention and serialized topology.
  Rendering, datum lookup, face picks and grids use the accepted import's indexed native faces.
  Set the AIS object's transform once. Drawings and face selections retain their immutable import.
- Ordinary Measuring and Machining picks use the mounted AIS instance and the same detection for blue hover
  and orange selection. Activate whole-solid and edge owners only for mounted workpieces admitted
  in the active workspace. A Rough workpiece remains inspectable in Geometry, not in Machining. A face interior targets
  the whole object. Ctrl targets whole objects. Planar face picking uses only
  face owners on its assigned solid. In Instances to Skip, bypass CAD hover and use the same active-grid
  pixel tolerance, clipping and depth tie-break for hover and click. Return the hit index and position
  for both included and excluded points. Only manual exclusions can be toggled.
  Keep transient feedback out of the drawing document. Invalidate projected pixels on grid, placement,
  camera or viewport size changes. Do not rebuild grid geometry on pointer movement.
  Restore the active face on that mounted instance even before the first interactive
  face pick. Resolve the matching native face owner, not just a registered object. Retain normal
  whole-object and permitted edge modes outside face Pick; never hide genuine selection failures.
- Index edges, their distinct incident faces and vertices on the loaded CAD shape. Before accepting an
  edge verify the instance, native shape and source file digest. Return its curve type, trimmed curve length,
  adjacent face indices and available native endpoints with the instance, revision and placement. Replay
  the selected owner on that instance. CAD-edge admission requires distinct native endpoints, two oriented manifold supports and inside/outside material classification.
  A line needs two planes; a circular trim needs its plane and coaxial cylindrical wall. For a planar spline, coincident areas of the wall and a normal extrusion must cover the sharp edge. Check curved trims against both face parameterizations.
  The native solid stays with the CAD owner; workers evaluate a detached OCCT curve over its directed trim. Serialize access to its geometric evaluator; no shared topology adaptor. The absolute dot product must
  be at most 1e-9 for both the pair of outward unit normals and the pair of inward section directions. Resolve the saved index
  on command. At Generate, skip strip construction only for exactly zero setback. For positive setbacks,
  require both setback and bevel width to exceed the CAD tolerance. Subtract each trimmed face from its full setback strip and the solid from the full
  bevel strip using non-destructive OCCT booleans. Reject an unresolved operation or any uncovered area.
- RobotController owns the stable model/solver and accepted pose. Keep the checked initial HOME
  candidate unpublished until graphics acceptance; publish the model to ScenePlayback once; commit
  later poses only after transform acceptance. Surfaces/windows are restored from drawing values/CAD
  results without a robot-state/model pointer or model revision change.
- The `RoboCrap3D` target owns `assetpaths.h/.cpp`, which select the deployed CAD and OCCT resource directories. `main` passes the
  OCCT resource directory to OccController at construction. initializeOcct keeps resource checks,
  environment variables and external Font_FontMgr failure handling.
- Built-in BREP assets come from applicationDirPath()/resources/cad. Locate Workpiece reads the
  selected external STEP directly. cmake/DeployOcct.cmake stages OCCT runtime dependencies including
  TKDESTEP, resources, robot link BREPs and generated BREPs beside the executable and at installation.

## Devices and protocols

Before device/UI integration changes, read src/application/devices/{devicehub,devicerunner}.{h,cpp},
src/devices/abstractdevice.cpp, src/devices/include/devices/abstractdevice.h and
src/application/main.cpp; for QML registration also Build and modules.

- Hub.device(key) returns a DeviceRunner on the QML thread; keep its QQmlPropertyMap there.
  DeviceHub::add takes a parentless AbstractDevice and moves it to I/O. FTS/RSI share ControlIO and
  PLC uses GeneralIO.
- The runner queues startReq, stopReq and invokeReq. Never call device methods from QML's thread;
  AbstractDevice's internal direct meta-call already runs on its I/O thread.
- Create/use/destroy sockets and timers on their I/O thread via startDevice/stopDevice. Preserve
  thread-finished/deleteLater cleanup, finish device stops before quitting/joining I/O threads, and
  keep shutdown order and repeat-call safety. stopAll uses BlockingQueuedConnection from outside both
  I/O threads; calling it inside the receiving thread deadlocks.
- Publish values through stateReady → DeviceRunner::onStateReady → data, socket state through
  socketStateReady → onSockState → socketState. Preserve QML-consumed keys/notifications; mutate
  QML-facing models only on their owning thread.
- Log device diagnostics with qInfo().noquote() on the device thread with category label, device name
  and text; main.cpp configures timestamps. No logging singleton, message type or GUI-thread relay.
- `DeviceProfileModel` reads only `devices.json` beside the executable. The seed contains
  `plc` (AS332T-A), `rsi` (RSI 3.3) and `fts` (SI-660-60). Show endpoints read-only. Left-click
  selection affects only the row highlight. Each Action button uses its own row's validated
  `device(row)` and runner, never the selection. Disable invalid or unsupported rows and
  transitional states; allow Connect when disconnected and Disconnect when connected or bound.
  Reserve both captions without changing row size. Never restore connection state or endpoints from runner data.
  PLC and FTS require a peer port; RSI learns it from valid controller traffic, never from disk.
- `FtsDevice` saves copied data asynchronously and joins saves at shutdown. Only normal Stop
  processes the last recording batch. On disconnect or receive timeout discard an active
  recording before processing that batch and show the reason. Keep completed logs.
  PLC and RSI devices send records to the GUI-thread `SessionRecorder` through queued signals.
- DeviceRunner::invoke(name, args) dispatches public Q_INVOKABLE methods of AbstractDevice subclasses
  returning void with zero arguments or one QVariantMap. Names must be unique (buildApi indexes names,
  not signatures); inspect string call sites. Socket devices expose connectDevice/disconnectDevice,
  never connect/disconnect, which would hide QObject's, and parse their configuration with
  parseSocketEndpoints into one SocketEndpoints value (struct in abstractdevice.h).
- Keep device/protocol processing and substantial numerics in C++; never block the GUI or ControlIO
  receive callbacks. Single-file helpers/constants go in an unnamed namespace; match the edited file's
  naming, braces and indentation.
- Protocol changes preserve or explicitly update framing, byte order, state keys and endpoint
  validation with their consumers; validate with offline inputs or local simulation. The root
  hardware-authorization rule applies.
- PLC: keep one request in flight with the reply timeout and the idle SNAPSHOT heartbeat (below the
  PLC socket keep-alive), and send nothing at connect. The PC builds and decodes only WRITE_IO,
  SET_VAR and SNAPSHOT requests; writeMessage is private. The IO change frame and the SNAPSHOT reply both
  use protocol v1 and carry X1, Y1, X2, Y2, start-sequence step, program and result. Match the
  version-1 framing of `isp/RoboCrapPLC/`, exported per `isp/ISPSoft.md`.
  `WhileDisconnected` calls `FB_HandleDisconnected`, which clears Y2.0 and discards pending requests on every disconnected scan before reopening the socket.
  Start and probe Resume repeat the applicable checks in FB_RunSetVar. The panel never drives module 1 or starts a program.
  Start, Resume and spindle ON carry the GUI's local PLC state stamp through queued dispatch.
  Match SET_VAR by transaction, variable and attribute, and spindle WRITE_IO by transaction, device Y, module 2 and bit 0.
  Bind replies to the local job and execution. Record the returned output image. ROBOT_ABORT only cancels a start sequence.
  The PC clears the latched robotProgramState to Unknown when AUT EXT, APPL_RUN and PRO_ACT are all off.
  A SNAPSHOT timeout or matched error marks PLC I/O stale and queues one immediate SNAPSHOT with a new
  transaction ID and the same 1 s reply timeout. Append the retry if a spindle or ROBOT_ABORT request heads the queue, otherwise prepend it. A valid I/O change frame or matched SNAPSHOT success
  restores freshness and resets the retry allowance. The first stale frame before confirmed completion fails programs 1–3 and revokes corrections. Fresh feedback cannot revive the attempt. A second failure without intervening valid I/O
  disconnects the PLC. All Start actions and probe Resume require current I/O. SET_VAR commands are never retried.
- RSI: the typed sampled job selects Calibration (1), Scan (2) or Chamfer (3). Calibration and Scan profile tables and Chamfer stream zero enter Prepared on installation. Program 3 requires the matching execution and installed Chamfer job. At Start verify the current source and live file digest against the sampled job. Hold the stream cursor at zero until the matched spindle ON confirmation. Send entry zero on the first eligible RSI request after confirmation. The selected Lead-in parameters must allow the spindle to reach operating speed before first possible material contact.
  Queue `ControllerJobIdentity` with a null execution UUID for installation. Match `rsiOperation` and
  `rsiJobId` to the submitted kind and job ID. Only `SessionRecorder::openAttempt` assigns a fresh execution UUID.
  A malformed payload clears the installed ID and enters Revoked. A Start-high request in Prepared
  or Revoked receives zero corrections and Result 0. Stop is 1 unless a machining Result may already be held. In that case revoke corrections and wait for a fresh zero echo before the failure Stop. Only permission for the installed ID on a
  bound socket can admit a prepared table. Bind this permission to the recorder's execution UUID.
  Combined calibration preparation grants no permission.
  With permission, `RsiDevice` evaluates `profiles[TouchIndex - 1]` from the first Start = 1
  request after Idle; a Start = 1 request with another TouchIndex while not Idle first ends the run
  as Start = 0 does (consecutive searches may send no Start = 0 packet). Shared live packets require one numeric Operation equal to the installed and PLC-admitted job, a positive index for a probe or zero for Chamfer, and one binary Touch. Invalid fields during an admitted Search revoke permission. Only a numbered Search with Start high, Touch high and six finite actual axes emits
  `touchDetected(jobId, attempt, detection)` after the send attempt and capture bookkeeping.
  For numbered jobs snapshot the detecting request's IPOC, joints, touch-local progress and preceding
  commanded interval before processing any later request. Only a full cruise interval on consecutive
  IPOCs with a known preceding write qualifies. Preserve unqualified observations on failure. `RsiDevice` stores
  accepted-peer requests only with a job ID and execution UUID, including unanswered ones, up to each buffer's
  limits. `captureReady` passes a capture to the recorder. An installed Chamfer table stays in Prepared until the PLC acknowledges the running program and the matching attempt receives motion permission.
  Numbered probe jobs retain their table and capture lifetimes. Protocol details are in
  [Program 3 in AUT EXT](../controller/RSI_Chamfer_CONTRACT.md#program-3-in-aut-ext), the
  [Calibration contract](../controller/RSI_Probe_Calibration_CONTRACT.md) and the [Scan contract](../controller/RSI_Probe_Scan_CONTRACT.md).

## Geometry and scene

For numerical geometry/path changes, read geometry/mathtypes.h, geometry/utils.cpp and the affected
producer/consumer; for OCCT adapters or robot presentation also Viewport and CAD.

- Preserve X/Y/Z/A/B/C order, degree-based Euler APIs, Z-Y-X composition, units, tolerances,
  optional/error results and trajectory timing unless the task changes them. Check failed optionals
  before use; validate finite/degenerate inputs. Initialize Eigen transforms to identity and persistent
  vectors to zero.
- Joint rotations use arbitrary-axis makeRotation without small-component cleanup; keep cleanup in
  the principal-axis overload used by trajectories. inverseRigidTransform assumes orthonormal rotation
  without scale/shear. KR10 tolerances: 1e-4 mm position, 1e-6 rotation entries; wrist singularity
  threshold GeomConst::Eps (1e-9).
- Angle-only calculateIK returns angles/Status/Turn from accepted Status and preceding angles and
  computes only the three-joint transform needed for the wrist. Callers run full FK and flange/TCP
  checks and derive the accepted configuration from those frames. IkSolution has no FK frames; there
  is no angles-only checked IK; callers carry the accepted IkSolution as seed.
- SceneEndEffectors owns accepted tool coordinates and their reconstructed transform matrices on the GUI
  thread. Robot presentation and ellipse-path IK reuse spindleTcpFrame. Native-edge IK uses the product of the accepted ER/TCP pair.
  Generate snapshots both tool matrices in the path. Reconstruct spindleTcpFrame from accepted coordinates,
  not the raw Apply product or rounded display values; compose FLANGE_ER * ER_TCP in that order.
  Commit coupled list/frame values before notifications; unchanged values must not invalidate paths;
  a collet change still emits the TCP notification even when the TCP is equivalent.
  Restore both spindle poses and the probe centre with recorded ABC, if present, in restoreTools
  without writing. Null orientation yields XYZ only and no measuringTcpFrame for drawing or motion.
  Spindle Apply commits the complete pair before changing live frames. On rejection keep the old
  values and draft and report the failure in the Status Bar.
  Require null or one complete applied Combined calibration, including both EG22 radii, reference
  and matching statistics. Only after Combined Reassign commits a changed flange ball centre call
  acceptBallCentre(). Preserve ABC; measuringTcpChanged refreshes the drawing, invalidates dependent
  probe motion and queues affected Planar recalculation. No manual probe write from the panel.
  Preserve the flange-based Kr10Kinematics FK/IK APIs; there is no manual FK/IK command.
- SceneModel owns SceneObject; QML changes scene state through model methods. SceneObject holds a
  plane, cylinder, intersection edge (with its two source IDs), EG22 or external STEP placement, calibration sphere or generated probe path
  (the shared immutable ProbeTouchMotion) by value in a std::variant; only a machining path has a child
  QObject (exposed as machiningPathData). Its properties list supplies the {label, value} rows of the
  Properties panel. Preserve stable scene-allocated IDs (0 = none), shared references and GUI-thread
  mutations. Numerical fitting/intersection belongs to Geometry; OCCT presentation to adapters.
  Decorative points/normals/axes take no part in picking or fit bounds. The sphere stand
  (`CALIBRATION_STAND_SPH25.brep`) shares sphere placement and visibility through diagnostic overlay updates.
- After viewport attachment, SceneModel decodes and installs the state table. Three finite `centerB` coordinates
  and positive finite `lengthX` and `widthY` define a horizontal rectangle in BASE, in mm.
  The table has its own decorative drawing ID outside the scene tree and stays visible across modes.
- EG22 and the one machining workpiece each own an optional Planar definition. Use
  only the [current fields](APPLICATION_STATE_FORMAT.md#package-4-planar-definition). Check keys, types
  and array shapes at restore; no conversion, compatibility branch or automatic deletion.
  Generate checks numeric limits, three distinct trimmed native datum faces and independently
  derived outward sides. Use the same grid for preview, Generate, automatic regeneration and Sampling.
  Classify against all trims, including holes. Keep inside and boundary cells unless manually skipped.
  A geometry failure is not an exclusion. Preserve each positive unique one-based manual pair even
  outside the current counts; only an existing cell can affect motion. Never save automatic exclusions.
  Require at least three distinct noncollinear included points per face and independent planes.
  Preserve alternating row order, source face and original cell. The selected group and positive
  search feed belong to the definition and immutable motion.
  Check table clearance at every stored motion point (physical ruby radius and at least 2.999 mm clearance); check sphere and strut when present. Tool-body and mounting clearance still need visual review. Accept against the submitted owner, placement, CAD revision/bytes, setup and predecessor path, independently of selection or editor lifetime. Stage the drawing before the state write; on rejection retain the accepted definition and path. Only select the replacement if no later operator selection intervened. Internal invalidation keeps the definition (grid handling after failed automatic recalculation following successful Reassign remains deferred); explicit Scan Path deletion removes it.
  At startup and after relevant changes, wait for applied probe calibration before automatically calculating a saved Planar definition. The motion uses the physical ruby radius, native grid, mounting, robot, measuring TCP and clearance geometry. A compensation-only change invalidates obsolete Sampling, not this motion: the selected group's effective radius is used for the measured fit. Relocating one owner does not invalidate the other's placement; moving SPH25 changes clearance for both. Publish only successful automatic calculations without saving, selecting, Sampling or Start. Do not restore Sphere or Combined paths.

- Before import/intersection changes read the geometry factories and SceneSurfaceImporter/SceneModel
  callers; preserve units and probe-compensation semantics. BoundedPlane/BoundedCylinder accept points
  or decoded ProbeSamples, without file factories; SceneSurfaceImporter reads/decodes plane and
  cylinder inputs; there is no circle import. SceneSurfaceImporter refuses files above 4 MiB before
  reading them, and decodeProbeSamples refuses more than MaximumProbeSamples (10,000) points.
- fitSphere rejects fewer than four or nonfinite points, a smallest singular value below 1e-9 of the
  largest, and a nonpositive squared radius. Run fitSphere only for an explicit Locate, not to restore a placement at startup, on Apply or when CAD loads.
  Unplaced fixture readings are first-use inputs, not placements. Reopen Locate from compact roughInput; only an explicit file choice imports standalone measured version 2 data.
  Restore the accepted centre and stored fit values directly. Decode only active display points: Rough JOG (EG22 concatenates X/Y/Z) or the ordered fixture Scan list. Never open records or substitute JOG for missing Scan readings.
  Sphere Scan pins the accepted SPH25 scene ID and placement document. Its passes reuse the G1 and G2
  Verification directions and strut filtering. Sphere approaches and retracts may enter the start shell.
  Transfers on the shell use CIRC, with a PTP reorientation between passes. All Scan routes check table clearance.
  Locate SPH25 previews a drawing without changing path inputs. Apply retains the scene ID. Cancel restores the drawing.
  Apply accepts the preview against its original predecessor. A new Rough placement removes Scan evidence. Sphere Scan Reassign accepts the fitted BASE centre, both fixed distances, pooled RMS and measured points. Keep the Rough inputs for Locate.
  For every placed owner derive Precise from accepted `scanEvidence`, Rough from its absence. Store only the actual `session_folder` as execution reference. Fixture Scan evidence also requires a nonempty flat list of measured BASE triples in acquisition order.
  SPH25 requires accepted Sphere Scan evidence for both `scan` and `calibration` centres and none for `roughFit`. Combined Reassign replaces the centre and removes fit fields, preserving Precise qualification, the Scan folder and all prior Scan coordinates. Neither Scan nor Locate updates the calibration-time centre.
  Calibration shows the sphere, gauge and combined path; Scan Paths follow their target. Only Scan Paths can be deleted in Calibration. Hidden fixtures still supply clearance.
- Apply the same workspace rules to Scene Panel rows, Viewport drawings and WorkspaceController
  selection, including picks, retained selections and generated results. Geometry excludes Machining
  Paths. Machining excludes Scan Paths, Rough workpieces and their native edges, and Rough source
  surfaces. Preserve accepted data, valid paths and user visibility across workspace changes.
  Do not filter by classification alone: the analytical intersection Edge inherits Rough from a
  Rough plane and cylinder. Keep that Edge selectable in Machining and its hidden sources resolvable
  by ID for offline Generate and Dry Run only. Never treat it as a Precise placement or native CAD edge.
- Locate and precise Reassign update the existing physical owner. Workpiece Locate reopens an occupied slot regardless of selection. Keep the UUID across restart and relocation; issue a new UUID on Locate after deletion even for identical STEP bytes. Restore an unavailable STEP as a selectable owner with its measured placement and grid but without native geometry. Store only `cad.modelSha256` as the CAD digest: BREP bytes for EG22, source bytes and native import topology for STEP. Match the request, original scene ID and model digest; independently check current STEP bytes against the import's in-memory file digest. Relocation on unchanged CAD retains the grid; only a confirmed change at the saved path or accepting different CAD in Locate clears it. Geometry and EG22 use the same planar acquisition and Reassign. Locate reopens the original rough measurements after a precise placement.
- Browse must match the original placement revision and current owner, respect attempt ownership and yield to Workpiece Locate. Reject import and datum errors before comparing identity. Never invalidate accepted CAD for a rejected candidate. Stage the drawing, commit only `workpiece.cad.file` in the latest state, then accept without advancing the placement revision. Roll back the drawing on failure and report cleanup errors. Retire obsolete motions and pending results; queue the saved Planar definition once through placementChanged.

- WorkspaceController owns either the whole-object IDs or a native CAD-edge binding. An edge binds its
  parent scene ID, persistent workpiece ID, path, CAD revision, placement and native index. Changing edges
  on the same instance notifies selection consumers. Parent operations, Delete and the analytical machining
  input use whole-object IDs. An ordinary miss or Esc clears selection. Ctrl+click toggles the whole
  object in multiple selection. Selecting a tree row restores whole-object selection. An actual edge
  inspection error preserves the preceding selection. Analytical intersection Edges remain scene objects.
  Machining receives the edge binding alongside the ordinary input ID. Saved CAD-edge paths pin the binding,
  native end and face data, placement record, measured ER and manual TCP with the numerical motion.
  The two native face indices in increasing order define the unflipped tool-axis sign. A saved CAD-edge
  motion requires its original instance, file digest, imported topology revision, accepted measured Precise placement
  revision and BASE transform. At Generate add the live revision to the submitted placement copy for source checks and the Chamfer archive, not to installation state. Regeneration after a placement change copies the binding with the current
  accepted transform and resolves the original native index on the verified solid. A changed CAD file
  or topology requires a fresh edge selection.
- Native XYZ is shared by EG22 and the machining workpiece. Read the outward sides of the
  solid's X=0, Y=0 and Z=0 planes independently (all eight combinations). Reject missing
  or conflicting datums. Generate and Sampling check manual face roles and outward approaches.
  Orient each fitted ball-centre plane using both other groups, allowing physical radius,
  scatter and CAD tolerance. Reject ambiguous sides. Subtract the compensation radius from
  each outward offset before solving the intersection. In both frames use each CAD sign to
  recover the positive axis from its outward normal. Keep positive Z, project positive X
  perpendicular to Z and form Y by the right-hand rule; reject disagreement with positive Y.
  Apply the measured frame times inverse native frame. Check EG22 extents inward from the
  corner; preserve Combined Calibration geometry. Draw the gauge solid and native axes without a stand.
  Fit new Locate and Scan measurements against signed datums once. On restore decode the accepted rigid four-row transform matrix directly, using the same layout as archives. No unsigned or signed restart fit. Hold EG22 until matching BREP completion; missing STEP retains the owner and matrix without motion.
  Match CadMount by physical owner, positive session-local placement revision, CAD revision and pose, never an observation digest. First placement and restore start at 1. Check the live predecessor and advance once per new placement, including an equal pose, but not on unchanged Rough Apply. Verify the scene target, mounted drawing, STEP import where applicable and current CAD bytes independently. Stage before saving and roll back drawing failures without publishing the replacement.

## Machining and playback

Apply Geometry and scene to numerical changes.

- SceneMachining exposes SceneMachiningSettings as settings; Main calls App.Machining.generate()
  (SceneMachining::generate), separate from dryRun, which only plays a prepared immutable
  ChamferMotion. Spindle Apply is separate.
- Animation code lives in src/trajectories/{chamfer,probe} on the motion module src/trajectories/motion,
  with published values in src/trajectories/include/trajectories, and calls no scene/device APIs.
  Inspect the relevant producer/consumer among chamferpath, chamferarclength, chamfercentralmotion,
  chamfercentralvalidation, chamfermotion, probetouchmotion and motion/{timedmotion,motionbuilder,
  tcpsolver,jointsegments}.
- Keep geometric parameter, traveled distance and physical time distinct. Recover TCP pose by
  evaluating the analytical curve at the inverse arc-length parameter; never substitute stored XYZ/ABC
  interpolation without explicit redesign. Inverse-map knots, animation points and RSI cycles are
  different data.
- For each of LeadIn, Machining and LeadOut, pass progress from 0 through 1 to the path's
  evaluatePhase and phaseArcDifferential. Progress 1 evaluates that phase's own endpoint.
  Request stagingPose separately for entry and exit. The intersection path owns the angular wrap,
  ellipse and lead calculations, and coincident staging origins.
  Straight phases extend the trimmed line by independent mm spans at fixed orientation with zero curvature.
  Arc cuts turn the section through the actual native sweep, with TCP length equal to midpoint radius times sweep in radians.
  Native-edge leads translate along the endpoint tangent only. Hold the analytical TCP orientation and radial normal at the directed cut start throughout Lead-in and at the directed cut end throughout Lead-out. Match the complete pose, not necessarily angular velocity, at each junction.
  Within the spline cut, preserve tangent and signed frame rotation per millimetre across knots. Use native one-sided derivatives in the same cut distance map. Bound signed curvature over full spans and reject a folded or self-intersecting setback band.
  At both free ends check the nominal cylindrical cutting band over the whole staging LIN against the mounted solid. This is not a shank, fixture or robot collision check.
  Apply the same finite, nonnegative setback to both incident faces. For a positive setback the TCP
  follows the midpoint between shoulders of the 45° bevel. At zero it follows the original CAD edge.
  In both cases, orient ER Y before flipping along the higher-index face's inward direction minus the
  lower-index face's inward direction. Point the TCP radial direction opposite the
  outward normal. Offset each free end outward for its own staging pose. Chamfer Sampling reads each saved staging TCP and its own joints.
- Lead evaluation may skip overwritten machining transform composition only after the existing
  axis-sign/basis, positive-depth and finite-position checks. Preserve the final lead basis checks and
  exact complete junction poses. Fixed chamfer trigonometry belongs to each immutable path; keep
  tangent division/reciprocal and copy the cache with its owned parameters.
- Preserve the piecewise quintic Hermite inverse, all nine inverse-check fractions and endpoint
  derivative conditions. Reuse accepted endpoint differentials and the original integral/error; keep
  stored-distance rounding checks. The per-phase 800000 limit counts original logical differential
  calls, including reused work, rejects the phase when exceeded and is not exported. Charge only
  reached work at the original check positions.
- Fix central points/times before IK using the path's three finite nonnegative curvature bounds
  (1/mm, in ChamferPhases order). At zero curvature, constant feed gives one geometric interval.
  During a ramp the tangential acceleration still determines the count at the 0.01 mm chord tolerance.
  For native-edge lead-in, cut and lead-out preview spans, also require at least ceil(peak speed in mm/s
  × span duration in s / 4 mm) intervals. Space times evenly within each span and share its exact
  endpoints with adjacent spans. On a curved CAD-edge cut, bound the absolute tangent rotation in each time interval to a quadrant, including across inflections. Ellipse previews and staging LIN transfers use their existing schedules.
  Keep the positive arc-speed, duration, time-resolution and point-count checks. Within one Generate worker share three
  central arc-length maps, timing and schedule, constructed only when a candidate reaches the curve
  (ChamferCentralPreparation::prepare). Cache analytical targets/failures only at reached scheduled
  indices (CentralPath::target); solve/check joints anew for each seed.
- MotionBuilder builds every motion from HOME with appendPtp (joint steps ≤ 2°, ptpDuration, quintic
  smoothstep) and appendPath for a TimedPath (TransferPath for LIN/CIRC, CentralPath for the chamfer
  curve). appendPath checks in order: path start against the preceding stored TCP (0.0001 mm,
  0.000001 rotation entries); per scheduled point seeded TcpSolver::solveTcp and the new
  interval's joint speed; the grouped rate inspection (secants ≥ 1e-4 s from rest to rest: grouped
  joint speeds, XYZ acceleration of prescribed targets, the stop at the segment end); the segment's
  spline. A segment is stored only after all checks pass. Errors read
  "<phase label>: <message> (t=<path-local s> s)"; the first failure is the first failing point in
  point order (user decision, 2026-10-26).
- ScenePlayback owns Dry Run, the robot model copy and availability. It plays a
  std::shared_ptr<const TimedMotion> aliasing the timed() motion of a saved ChamferMotion or
  ProbeTouchMotion, keeping the owner alive. TimedMotion::evaluateJoints(seconds) returns optional
  angles and the phase index without FK (smoothstep on PTP, stored cubics on splines, joint-linear on
  constant-speed segments, exact knots; a point shared by two segments/phases belongs to the ending
  one). ScenePlayback calls RobotController::applyPlayback with those angles and the saved tool
  transform; main attaches this collaborator after both exist. present keeps a local copy of the motion
  handle because callbacks may release the active motion. The coordinator owning the path starts/resumes
  it; stateChanged reports start/resume/pause/end, playbackChanged each presented time,
  failed(ownerId, error) a failure. RobotController runs one FK, checks all link matrices and the
  saved-tool TCP even with hidden axes. Only spindle drawing reuses the checked playback TCP;
  probe axes use the current flange and accepted probe frame. Commit the pose only after
  drawing acceptance; advance elapsed/phase only after success while playback stays active. Numerical
  errors use the robot console path; drawing errors the renderer path.
- Saved animation points are nodal joint angles with timestamps, no velocity field. Keep FK-derived
  TCP for accepted LIN/central nodes and reuse it when storing them; keep analytical targets separate
  for central XYZ acceleration; FK of interpolated playback angles is separate. Check HOME derivatives
  locally with the existing timing error.
- LIN also fixes points before IK: N = max(1, ceil(T·sqrt(a/(8·0.01 mm)))) per constant-acceleration
  span (T in s, a in mm/s²); cruise has one interval; acceleration 0 is constant-speed LIN without ramps
  (one interval). CIRC (circularProfile: arc about a centre with rotation slerp, used for the probe
  transfers on the start shell) adds peak²/radius to a of every span, so its cruise is subdivided too.
  No recursive subdivision, quarter-time IK checks, added central points or automatic retiming after
  IK/rate failures. The position criterion bounds neither orientation nor actual TCP error after joint
  interpolation. Keep exact shared phase endpoints and continuous joint winding; never wrap saved
  angles modulo 360°.
- During Generate prepare one clamped joint spline per LIN/CIRC and one shared central spline, with
  zero endpoint joint velocities; the probe Approach stores each rising 4 ms knot and plays
  joint-linearly. Check polynomial position/speed extrema and write checked intervals into the
  candidate's final coefficient array; discard the candidate on failure without adding points or
  retiming. Dry Run performs no IK, integration, inverse-map/spline construction or preparation pauses.
  Displayed TCP between saved points is approximate; spline smoothness gives no exact Cartesian error
  guarantee.
- Rated joint speeds come from the robot model (equal to KR C4 machine data), without simulation caps.
  ChamferMotion::create and ProbeTouchMotion::create take model/tool/timing once through
  ratedRobotSetup and resolve jointSpeed before IK or splines; inner candidates reuse that setup. Path
  and RSI speeds share jointSpeedError. The grouped inspection skips adjacent speed comparisons
  already accepted while appending but rechecks grouped intervals. The XYZ bound defaults to
  $ACC_MA.CP = 10000 mm/s² (KSS ceiling for programmed CP acceleration; not monitored for RSI). The
  controller has no fixed joint-acceleration value (dynamic model), so joint-acceleration magnitude
  rejection stays disabled in path rate inspection (terminal stops included), spline checks and RSI
  Sampling; do not restore it without a user request. Keep acceleration finiteness, joint
  position/speed and XYZ acceleration checks. HOME timing still uses configured joint acceleration.
- Generate workers own copied inputs and return cohesive results through futures. Accept results and
  insert scene objects on the GUI thread; reject stale source/model/TCP revisions; publish only
  complete motions; insert a replacement before removing its old object, keeping name/visibility. Wait
  for remaining workers at shutdown. For Generate, check the submitted source and setup;
  browsing and closing its editor do not invalidate them. Select the result only without a later
  operator selection action. Internal row pruning is not such an action. A successful Machining
  replacement retires the previous path even when generated from a different edge.
  Recheck the accepted placement in memory and current CAD bytes before accepting a CAD-edge motion and
  before starting or resuming its Dry Run. Watch the external CAD file for changes and end an invalidated
  CAD-edge motion through its playback owner. Removing or relocating a workpiece removes its dependent motion.
- Saved paths own immutable geometry/model/TCP/settings snapshots; workpiece-bound motion does not survive replacement of its placement. Robot
  model or TCP changes invalidate playback until regeneration; a sphere replacement, measuring TCP
  change or robot model change removes the calibration path. Preserve pause/resume, Stop-to-HOME,
  completion at HOME and cleanup on readiness loss, mode change or path deletion. Selection cannot
  replace running motion; block generation during playback.
- Generate has no profiling command or statistics output. After a worker finishes, SceneMachining logs
  one line (point count and movement seconds, or the error); SceneMeasuring logs calibration and
  verification touch counts, points, movement seconds and minimum transfer/strut clearances, or the
  error. The candidate's last error
  string remains the UI error. MotionBuilder, the chamfer start search and RSI sampling share
  TcpSolver::solveTcp.
- Calibration Generate calls createSphereTouchPlan with the sphere parameters alone to retain the Calibration and Verification passes.
  The combined plan stores one finite positive Search feed (default 1.0 mm/s) for every Calibration, Verification and Gauge touch.
  The sphere centre, radii, strut and placed gauge define the geometry.
  Each pass keeps a fixed probe orientation. G1 is stylus down
  (A 180, B 0, C 180), G2 stylus along +X (A 0, B 90, C 0), G3 stylus down turned 180° (A 0, B 0,
  C 180); calibration visits G1, G2, G3 with six directions each, then G3, G2, G1 with ten each in
  the specified return order. Each group repeats its six outward directions. Verification uses G1 and G2 on 25 directions, unreachable ones
  skipped. An unreachable calibration direction is an error. The motion: PTP HOME to the first entry,
  LIN descend; per touch a CIRC transfer on the start shell, a feed-limited straight Approach and
  a LIN Retract with the transfer limits; between passes of different groups LIN retreat, PTP to the next entry and LIN
  descend, between passes of one group a transfer (none when the next pass starts at the last start);
  finally LIN retreat and PTP HOME. During sphere passes each stored point keeps the ball ≥ 3 mm from the strut, and every
  point outside Approach/Retract ≥ 3 mm from the sphere (0.001 mm tolerance). Errors start with the
  phase text ("Calibration G2 pass 1, touch 2/6: transfer: ..."), also shown by Dry Run.
  Calibration Generate sets non-search LIN/CIRC limits on its own robot setup (15 mm/s, 100 mm/s²).
  Both Scan branches use the shared setup defaults (10 mm/s, 20 mm/s²). Calibration RSI Sampling
  takes the plan and transfer limits from the saved ProbeTouchMotion for the job file and session record.
  Combined Calibration requires the placed gauge. Generate appends eight four-point gauge passes after sphere verification. Each probe orientation (G2 then G1) visits A, B, B reversed and A reversed.
  Stage face or orientation changes through exit and entry. Each motion step carries its own
  movement kind. Gauge transfers are straight and sphere transfers are circular. Draw and play
  the saved timed joints with the same ScenePlayback and robot as Calibration. Both orientation-change
  waypoints lie 50 mm above the local gauge top. Generation requires at least 20 mm between
  the ruby surface and the top plane throughout the previewed joint turn. The operator reviews the move from the
  sphere exit to the first gauge entry in Dry Run. Calibration Generate and Sampling require scan-qualified Precise placements of both SPH25 and EG22. The sampled inputs retain the measuring setup, accepted SPH25 placement
  and EG22 identity, pose, placement revision and CAD revision. Replacing either fixture or the measuring TCP invalidates the combined path.
- RSI: before edits read the Chamfer contract ([Program 3 in AUT EXT](../controller/RSI_Chamfer_CONTRACT.md#program-3-in-aut-ext), frames, signals, offset reconstruction, diagnostics and the job reader).
  For numbered jobs also read the applicable [Calibration](../controller/RSI_Probe_Calibration_CONTRACT.md) or
  [Scan](../controller/RSI_Probe_Scan_CONTRACT.md) contract for search streams, job files, KRL flow and records. Then read chamferrsistream, probersistream, scenejobcontroller
  and devices/rsi/rsidevice. The constraints below are not repeated there:
  - Sampling success, a bound socket or a delivered reply is not controller readiness and never grants
    permission to move the robot. No operation archives a disconnected sample.
  - sampleChamferRsiStream targets come only from ChamferCentralMotion::evaluate (inverse quintic arc
    map), never from interpolated stored poses. The chord bound relies on every saved central Generate
    interval being ≥ 4 ms. Keep composed TCP feedback separate from FK residual checking.
  - ChamferMotion::create rejects transfer speed above $VEL_MA.CP and acceleration above
    cartesianAcceleration. The Chamfer reader checks both positive values against the live KRL limits before the first HOME.
  - SceneJobController admits one selected generated path. Refusal preserves the previous live job.
    Once admitted, retire the outgoing table synchronously on ControlIO, then remove the working and legacy files.
    Pin the submitted path ID, name and immutable motion/setup independently of tree selection. Playing or paused
    preview excludes Sampling; Sampling excludes starting or resuming Dry Run through installation and archive commit.
    Keep the first observed source/device failure even if conditions recover while the worker is running.
  - Require a connected RSI socket for all routes. Chamfer also requires continuous idle PLC/RSI feedback,
    the accepted measured Precise placement, actual CAD binding and the saved tool/model revision.
    Intersection-derived paths support Generate and Dry Run only. Classify each rounded staging/lead target using its saved joints.
    Generate still captures the full ER-in-flange and TCP-in-ER transforms for both geometries.
  - Row 1 of `shared_data.txt` is one ASCII SessionKind digit followed by CRLF: Combined Calibration 1,
    Sphere or Planar Scan 2, eligible CAD-edge Chamfer 3. No version or compatibility reader.
    Require that exact row before the payload, independent full PsIn and PsOut for Chamfer, and
    validated command order for probes. Reject failed reads, invalid poses, out-of-range CP rates,
    non-CR/LF tails, non-EOF errors and failed close. Never use partial data. Follow the
    [reader-only checks and paired deployment](../WORKFLOW_VALIDATION.md#shared-job-readers-and-deployment).
  - Write the exact shared_data.txt atomically; queue the typed table without permission. Wait up to two seconds
    for ControlIO's matching operation, job ID and acceptance, not controller motion or KRL file-read acknowledgement.
    Recheck the bound source and live digest; only then publish the staged sampled folder and arm the recorder.
    An idle disconnect or actual source invalidation clears the table, working file and displayed job ID, not a
    completed archive. Reconnection alone does not rearm. Report and retry failed cleanup before live publication.
    Active execution and recovery retain their in-session owner. Restart requires fresh Sampling.
  - Planar RSI Sampling accepts the saved three-face motion after checking its accepted definition, mounted
    CAD and placement revisions, native face planes, signed approach sides and included material points.
    The shared probe sampler numbers each Approach once for plan.csv and the profile table. Scan Path Properties shows the sampled job ID.
    The sampled archive contains the confirmed shared_data.txt (first row `2`) and its `inputs.shared_data_sha256`.
    Physical Scan requires the complete applied Combined result and matching TCP. Bind the applied source and EG22 pair, not calibration contact distances. No historical fallback. A changed source or pair invalidates Sampling even at unchanged TCP.
    For either Planar owner take the selected group's EG22 radius for plane offsets. Optional live sphere and strut geometry supplies clearance only.
    Sphere Sampling binds the original SPH25 scene ID and accepted placement. Add each effective radius to the current nominal sphere radius for the fixed G1 and G2 distances. No mounted EG22 or grid is required.
    Physical Planar Scan requires three passes in one group (G1 or G2) on the measured mounting at the selected Search Feed; each Search must attain that feed at contact.
    Bind the precise source and compensation during Sampling; new Start addresses the selected prepared path.
    Resume addresses the interrupted attempt independently of selection. Both check current evidence.
    At Sampling compare regenerated native contacts with the saved motion, including cell order and exclusions. Start and Resume retain the submitted CAD revision, actual file digest, mounting and probe setup. The sampled commands must fit the controller arrays. The operator reviews clearance for Search overtravel, face transfers and travel to and from HOME.
    Installing a scan table grants no correction permission. ControlIO requires the admitted job ID and
    acknowledged program 2. Passive STOP freezes commanded progress and remaining settle entries.
    Acknowledged Resume restarts the remaining distance from zero speed on the same touch and execution. Abort or invalidation revokes permission
    synchronously. A revoked table answers Start-high with zero corrections, Stop 1 and Result 0.
    Start-low resets the local exchange to idle and keeps the table revoked. Failure requests final capture.
    Release a failed in-session probe attempt on fresh PLC I/O after
    capture closure with no pending Start/Resume, connected idle RSI, step IDLE, APPL_RUN off and program state
    neither Running nor Interrupted. Outside AUT EXT, PRO_ACT must also be off. Both Sampling actions use the
    same controller availability checks in either mode. Start Scan additionally requires plcReady().
    Do not reconstruct a physical attempt at startup. Keep its path, bound inputs, tool and workspace
    protected from mutation through in-session interruption, capture closure and required release.
    A recovering, identified Chamfer requires explicit Release job. Require no pending command, connected PLC with current I/O, idle PLC sequence, connected idle RSI, program state neither Running nor Interrupted, AUT EXT and IN_HOME high, and APPL_RUN and Y2.0 low. An attempt opened in this process also requires both acquisition drains for its execution UUID. PRO_ACT, PGNO_REQ and PERI_RDY may each be high or low at release. Y2.0 reports the spindle command. See the scan module contract
    for recovery and the completion levels at X1.1.
    At capture closure, resolve each detected touch through the installed job's in-memory SEARCH
    table. The sampler uses the same command, pass and local touch numbers for plan.csv. Reconstruct
    the ball centre with the sampled robot and TCP. External observations use XPlane, YPlane and ZPlane.
    EG22 retains wide, end and top and checks the finite extents of those faces.
    Keep actual joints and identity even if pose reconstruction fails.
    Record signed inward travel, perpendicular distance and the smallest rotation angle
    as diagnostics. Non-finite values fail the run. Fit raw centres only after complete acquisition,
    current inputs and successful pose reconstruction. The scan record retains available
    centres and signed residuals on failure. The fitted frame belongs to the execution record.
    WorkspaceController owns the selection. SceneScan retains the generation source and the fitted candidate.
    Planar generation pins the resolved target and the saved CAD digest. Selection changes do not invalidate
    pending Planar generation. Calibration and Geometry share one generation future and playback gate.
    Hold the ready scene value with its sampled source, target, name and attempt. Block Start during archival and review. Expose Scan results and allow Reassign only after matching writer success and release.
    At each press recheck the original instance, sampled TCP, compensation, placement, clearance and applicable CAD, not selection, path row or grid. Stage the drawing and commit the reviewed centre or matrix before invalidating old motion. No refit. Failure stays retryable; success, Cancel or close releases the candidate.
    Sphere fitting uses acquired BASE ball centres and fixed group distances in the three-coordinate Verification solve. Pool squared radial residuals over all readings for RMS. Archive the centre, signed BASE displacement and signed residuals, not a new Scan quantile. Planar archives retain the matrix, labelled measurements and available signed residuals, not plane summaries. Workpiece Scan points stay in records only.
    Scan and Calibration archive replies must match the run kind, sampled job ID and execution UUID.
    Retry writes the same acquisition. Cancel releases the failed archive and its candidate.
  - Combined Generate and RSI Sampling require current Precise SPH25 (accepted scan evidence, regardless of centre source) and EG22 (accepted Planar Scan). Neither checks for a previous applied calibration. Sampling of the selected combined path
    runs sampleProbeCalibrationRsi on the saved ProbeTouchMotion: probeMotionSteps pairs one to one
    with the timed phases (PTP to entry, LIN descend/retract/retreat, CIRC transfer, Search for each
    Approach, HOME); targets are the saved end-point TCPs at six decimals within 0.0001 mm and
    0.000001 rotation entries, S/T from the saved joints; at most 600 steps (the KRL DAT arrays). A
    standard Search covers 5 mm using the plan feed, 4 ms ticks and a 20 mm/s² acceleration ceiling,
    followed by 50 settle zeros. Generate stores the nominal prefix. Sampling checks six-decimal
    cumulative WORLD differences, speeds, adjacent changes, seeded IK/FK and fixture clearances through overtravel.
    The worker discards each checked increment. ControlIO evaluates the same profile on each moving reply.
    Recheck the submitted motion, measuring setup, accepted sphere placement,
    and current EG22 mounting, placement record and CAD. Use the common confirmation and archive sequence
    for the numbered profiles and shared_data.txt (first row `1`). Calibration and Scan share session opening
    and live file checks before sending the selected program.
  - RobotProgramRun owns one selected program, sampled job and execution UUID. Programs 1 and 2 retain the sampled probe motion through final capture. Program 3 uses the same recorder and PLC handover with spindle OFF and a completed RSI exchange. Program 3 cannot enter Resume or dispatch probe measurements.
    Start requires step IDLE, X1.0 and X1.7 on and X1.6 off. DeviceRunner::dataUpdated delivers the
    matched PLC reply and fresh I/O. After observing the requested program's non-idle start sequence,
    grant correction permission only with the reply accepted, APPL_RUN on, PGNO_REQ off and execution
    running with X1.2 on and X1.3 off. For probes, X1.3 on or X1.4 off holds the stream position even at takeover. Repeated stops keep the hold. Chamfer fails on either stop. Unrequested continuation fails the attempt.
    The recorder receives first-contact joint angles in order. Missing, restarted, skipped or non-finite
    detections fail acquisition. Terminal success for programs 1–3 requires a subsequent fresh frame with no
    pending command, running phase, Finished, PRO_ACT and PGNO_REQ on, APPL_RUN off, step IDLE, IN_HOME, X1.2 on and X1.3 off. With APPL_RUN low, wait for PGNO_REQ and Finished only if all other handover checks pass. Recheck them at PGNO_REQ.
    All three programs require the PC to observe X1.1 low during the acknowledged application, then high and still high at CELL handover. Resume reports program 0 and retains the original probe identity and observations locally. Freeze terminal evidence before recovery.
    A failed start, disconnect, invalidation or leaving AUT EXT revokes permission and requests final capture.
    A failed attempt holds its job through capture closure and the recovery conditions for its operation.
    Every released job requires fresh Sampling. resumeProbeAttempt sends PLC
    resumeRobot only when canResumeProbeAttempt holds (program interrupted, step IDLE, X1.0, X1.2, X1.6 on,
    X1.4 and X1.3 off). After a Passive STOP the operator acknowledges the message on the smartPAD
    before Resume. An observed resume sequence returning to IDLE without success keeps the same run
    and shows its error. Only a matched Resume, non-idle step and RESUMED with running feedback and X1.3 clear restore motion. From takeover, loss of X1.2 or unexplained APPL_RUN loss fails the attempt and requires T1 recovery.
    Leaving AUT EXT closes the session. When detections exist, the recorder retains `touches.csv`
    even on failure. A final capture matching both the job ID and execution UUID seals touch admission
    after earlier queued detections. With current sampled sources and all expected finite, ordered detections, fitProbeCalibration
    runs on the GUI thread while SessionRecorder still owns the session. A missing flush, absent RSI data or dropped rows fail the record.
    A fit supplies `residual_sets.csv` and the execution's `result`, including contact distances and verification. SceneJobController holds the full-precision changes, attempt and sampled source through archive Retry/Cancel, blocking Start and job replacement. Hardware release follows capture closure.
    Only matching writer success supplies the actual execution folder basename to SceneMeasuring::recordCalibrationResult. Keep job ID and UUID for live matching and records, not in application state.
    Reassign rechecks both Precise fixtures, mounting, CAD and probe setup. Commit the primary ball and sphere centres, both EG22 effective radii, length and source, matching statistics and folder ID together before publishing. Preserve ABC. Never substitute the Verification centre or rounded archive values. A failed write retains the old values and review. Success removes the calibration path, not sampling records.
  - ControlIO timestamps and stores requests, decodes them for the live protocol, and encodes the
    reply. File formatting, disk writes and waiting for writers stay off the receive path. Replacing
    a table flushes its capture before installing the new table. The recorder associates captures
    by job ID and execution UUID with the open session. No unsolicited pendant capture creates a record.
    Keep the PLC history boundary on table retirement. On shutdown SceneJobController retains the
    job until the recorder drains queued captures after DeviceHub::stopAll. A worker decodes the
    stored XML for both RSI tables and commits the session files individually, `session.json` last.

## QML

Inspect changed components and their custom base types (properties, signals, default content,
sizing). Read device/scene contracts when UI changes touch those APIs, and Build and modules for
registration, module names or resources.

- Settings is application-modal and non-resizable. Fit the full Network page, including its
  margins, panel, header and all rows. Use the same column widths and row height for layout
  and content size. A left tap on text, the indicator or blank cell space highlights one row;
  exclude the Action button bounds. Preserve mouse selection and copying. Reserve Disconnect
  for both captions and use the shared QxButton dimensions for Connect and Disconnect.
- Reuse qml/Modules/Components controls and Styles Colors/Fonts/Metrics. No explanatory/tutorial
  labels: concise field names, units, statuses and actionable errors; explanations go to docs/chat.
- Only `qml/Modules/Styles/Icons.qml` combines `deployedIconDirectory` with SVG filenames. Select named icons or an
  empty source in consumers; never construct filenames from labels, model roles or axes.
  Locate and Planar share `Icons.datumPlane(axis)`. Pass complete URLs to `PlanarGridIconRow.iconSource`.
  Keep action and state selection, sizing, tint, opacity and rotation in the controls.
- Use Roboto Fonts.subtitle (13 px, Font.Medium) for panel, section, group and table headings,
  Fonts.body (13 px Regular) for names, labels, information, fields, units, text buttons, menus,
  popups and diagnostics, and Fonts.caption (12 px Regular) for compact PLC channel
  indicators, auxiliary explanations and Toolbar captions. Match display, editing and measurement
  fonts. Preserve CheckBox glyph and ViewCube fonts, Metrics, padding, spacing and fixed sizes.
- QxButton uses native implicit sizing with Fonts.body, 8 px horizontal and 6 px vertical padding.
  Reserve changing captions. Use QxButton.ActionRow for compact pairs with an 8 px gap. Align the
  first button with ordinary content above in every right panel, without corrective offsets.
  Preserve the separate Workflow ModeButton toggle, left icon and checked style.
- Colors.states (StateFactors) supplies hovered (1.15 lightening) and disabled (0.38 opacity,
  including QxToolButton and ModeToolBar dropdown arrows). QxToolButton lightens only the
  unchecked dp01 fill on enabled, unpressed hover. Checked uses Colors.secondary.transparent
  without the dp16 border. Visual focus always shows the primary.light border.
  QxButton uses the same base when normal or pressed. Only enabled, unpressed hover applies
  Qt.lighter(baseColor, Colors.states.hovered). Disabled uses the base at reduced overall opacity.
  Keep focus, text, borders, neutral and externally checked bases without extra layers or state colors.
- QxTextInput, QxSpinBox and QxComboBox use Metrics.h24, Fonts.body,
  6 px horizontal and 4 px vertical padding plus indicator space. Keep validation and caret
  behavior. Show newly assigned paths from the beginning without shortening the data.
- Keep fixed fonts and stable layout through state, selection, playback and message changes.
  Clip ordinary text on the right without ellipses, shrinking or wrapping. Preserve selection
  and copying. In Workpiece Properties keep the native path in CAD and the saved Base frame and
  axes visible even without a solid. Only the current STEP failure wraps below Z Axis inside
  collapsible Geometry (full body width, plain text, Colors.red, no path or loading message).
  Check the resolved path on presentation and Browse. Enable the folder button only for a missing file,
  even with cached geometry. Keep the original target through the dialog. Browse failures use the Status Bar only.
  Allow wrapping inside fixed-height scrollable result errors. Keep the Calibration confirmation on fixed lines.
- Panels in the right-hand Properties area inherit QxPropertiesPanel. It sets the QxPanel body to
  Colors.background.dp01 and the header to Colors.background.dp08. Use Fonts.body
  for ordinary labels and informational values. Keep values bright and unframed, including Last calibration.
- Enabled editable QxTextInput fields use Colors.background.dp00, Colors.foreground.high text and a
  Colors.background.dp12 border that changes to Colors.primary.base on focus. Enabled read-only fields
  use Colors.background.dp04, Colors.foreground.medium text and a Colors.background.dp24 border even
  on focus. Preserve field dimensions, mouse selection and copying, including for ER coordinates.
  Disabled fields retain a transparent fill.
- Probe End Effector and Spindle End Effector share left-aligned three-column rows in Properties.
  Set all input widths to floor((scroll.availableWidth - 61) / 3) clamped to 0–72 px (three
  15 px labels and two 8 px gaps). Show four decimals. Keep probe XYZ and spindle ER XYZABC
  read-only. Only spindle TCP relative to ER accepts edits, at most four fractional digits.
  Apply passes unchanged ER and each original TCP coordinate when the entry equals its displayed
  numeric value. Close via closeToolSetup() on an empty applySpindlePoses() result, even without
  a TCP change. Otherwise report the error and keep the panel open with the draft intact.
  Cancel discards the draft. Probe Apply and Cancel only close the panel.
  Bind Visible to independent OccController preferences showProbeTcp, showSpindleTcp and
  showSpindleCollet. Disable probe Visible without ABC; keep XYZ readable and the preference intact.
  Update the drawing immediately. Never emit measuringTcpChanged, write state or invalidate paths on a toggle.
- Use implicitWidth/implicitHeight for natural size and keep useful inherited sizing. Before
  overriding styled Controls inspect contentItem/background sizes, padding and insets; Item wrappers
  may need their own implicit size.
- A Qt Quick Layout owns its immediate children's geometry: use Layout.* and implicit sizes, not
  concurrent x/y/width/height or anchors. Anchors on a layout are valid when its parent is not a
  layout. Check parent/child size dependencies for binding cycles.
- Scrollable views never spring past their ends: ListView/Flickable set boundsBehavior:
  Flickable.StopAtBounds, a ScrollView sets it on its Flickable at completion
  ((contentItem as Flickable).boundsBehavior).
- The workspace header scrolls its framed button groups together at their natural widths. Reserve
  height below the group titles for the scrollbar only on overflow and width for both playback and sampling captions.
- Scene group hover and object hover/selection backgrounds span the full inner panel width.
  Reserve the vertical scrollbar gutter inside row contents so names, Edit and visibility stay aligned.
  Group SPH25 and EG22 in Calibration and the workpiece in Geometry under Rough Geometry or
  Precise Geometry by SceneObject.classification. Keep State in Properties. No R/P indicators on
  any row, including Edges. Keep paths separate from placed objects. Hide Machining Paths in
  Geometry and Rough Geometry in Machining; retain the intersection Edge under Edges.
- Ordinary path selection shows Properties; the eye changes visibility only. Machining Path Edit
  in Machining opens the same Chamfer editor as Generate Path for that path's source and settings.
  Preserve the session-only path and valid-predecessor replacement rules.
- In Machining, Generate Path uses `App.Machining.hasGenerationInput` for input availability.
  For a CAD-bound input, keep Generate Path disabled unless
  the target's current placement is Precise from an accepted Scan. For non-CAD inputs, retain the
  nonzero input ID check so intersection-derived edges can generate offline.
  On invocation, retain backend CAD edge admission and report any rejection in the fixed footer.
  Choose the `Chamfer` editor fields by `hasCadEdge` (CAD edge binding), never by `cadEdgeLabel` or Generate availability.
  A CAD binding selects a read-only 45° angle; intersection paths retain an editable angle. Neither source identifies the tool arrangement.
  Keep the selected CAD edge highlighted. Show both travel and ER Y arrows on open, reverse each with its own switch
  and remove both on close. Generate and Cancel stay below the scrolling fields.
  On a saved CAD-edge path, show the nominal cutter radius as “Cutter radius, mm” and its signed surface
  separation as “Surface offset, mm”. Size the label column from the displayed labels and reserve room for values.
- The existing Properties panel displays read-only CAD-edge rows for the workpiece name and ID, curve type,
  edge index, length in mm, adjacent face indices and start/end coordinates in CAD and BASE in mm.
  Apply the bound placement once. A shared endpoint may appear in both rows and a missing endpoint is
  marked unavailable. Whole objects retain their properties and multiple selection displays the object count.
  Individual CAD edges have no Scene Tree rows. Keep geometry out of the Status Bar.
  Normal messages and inspection errors use the fixed footer. Selection changes preserve the panel and viewport size.
- WorkspaceController owns mode/submode, selected IDs and toolSelected (the displayed end-effector
  model; exclusive with selected IDs, cleared by any object selection or mode change). Picking that
  model outside Target Pick opens its panel like Probe EE or Spindle EE; closing deselects the tool.
  Main reads workspace state and sends selection/delete/intersection/mode requests. C++ connects viewport picks/Delete and selection
  drawing notifications. SceneMachining restores the original draft settings before applying the next
  input's settings. Main hides the editor on machining input changes. Explicit Cancel and mode exit
  discard the active draft. Generate does not redirect an intervening choice. Main creation
  normally resets to Measuring / Geometry with empty selection and stops preview playback at HOME.
  During an owned attempt, reset and mode/submode switches leave the workspace unchanged.
  Geometry offers separate Import Geometry and Locate Workpiece tools. Locate opens the shared
  three-plane editor on the occupied workpiece regardless of selection, or starts a blank only in an empty slot. Keep the two
  file selectors, per-plane counts and RMS, ball radius, Native XYZ and Apply/Cancel in Properties.
  Enable Apply only for a complete preview. Calibration Locate actions target their named fixtures.
  Geometry enables rough surface import and scan preparation together. In Machining both measuring
  backends are inactive. Only a direct switch from Geometry to Machining retains a single selected
  analytical intersection Edge as machining input. Other changes of effective measuring state clear selection.
- Keep one Create Scan button and menu in Calibration and Geometry. Declare two permanent,
  enabled, text-only actions in order: Planar and Sphere. Preserve the button's placementAvailable
  binding. Both methods use the same Target and adjacent Pick interaction. On Create, prefill
  from WorkspaceController.selectedObject only when eligible: SPH25 for Calibration / Sphere,
  EG22 for Calibration / Planar, workpiece for Geometry / Planar. Otherwise open unassigned with
  Pick active. Geometry / Sphere has no eligible Target, so Generate stays disabled.
  Pick assigns an eligible SceneObject, not a face or grid point. Display its name;
  pass its objectId to generateScan. No first-match fallback, name lookup or separate target manager.
  Require a valid assignment without bypassing existing admission checks. Scan Path Edit restores
  the bound target and accepted inputs, including the session path's Search Feed for Sphere.
  Do not persist Sphere paths or change the fixed Combined target.
- Package 4 (UI-07–12): Create Scan / Planar and Planar row Edit always open on XPlane.
  Keep XPlane current while awaiting Target Pick. Load all three assigned faces and inputs when available.
  Same-target Pick within an open editor retains the draft and active slot. In face Pick only faces of
  the target solid are active on that solid. Keep its whole-object selection orange and face hover
  blue. Outside face Pick highlight only the active assigned face and draw its outward approach arrow.
  Slot indices share the target’s source path and loaded revision. Reject changed source CAD bytes on a pick.
  Derive the approach from the solid, without Reverse side. Keep the oriented source face's metric U/V
  directions independent of the camera. Use count SpinBoxes and four independent padding SpinBoxes
  in mm (1 mm step, 0.001 mm input resolution). Preserve unedited numeric paddings. Reject invalid edits before switching or submitting.
  Require at least two points per direction, at most 10,000 per face before exclusions and positive extents after paddings. Divide each inset extent by count minus one without rounding; include
  both exact endpoints. Show both distances read-only. No clamped overflow preview or manual pitch.
  Apply the mounting transform once. Included points are solid green; excluded points are solid red.
  During Instances to Skip, show the hovered active-grid point in yellow, including manual and
  automatic exclusions. Hover never changes membership. Restore the current fill on leave or mode exit.
  Do not recolor measured points. Keep markers nonselectable
  and excluded from camera fitting. Hit-test only the active grid in native pixels; report one-based
  U/V indices. Retain manual pairs on count or padding edits, not coordinates. Indicate inactive
  out-of-range rows without markers and keep the geometry reason on skipped off-face rows.
  With an assigned face, the first click anywhere in the exclusion field starts picking, even
  immediately after Edit. A row click also selects it. Preserve selection on blank space and
  keep scrolling distinct from clicks. Delete removes a manual exclusion, never a trim restriction.
  Esc, a native left-click miss or a click outside the exclusion field ends picking.
  The Show points eye toggles all assigned grids. The active
  slot alone supplies the pickable indices, selected-row ring, selected face and approach arrow.
  Releasing the editor restores ordinary picking and removes its face presentation.
  Generate submits all three drafts, group and search feed together. Failed Generate retains the open draft and reports the reason in the Status Bar; Cancel discards only unsubmitted edits.
- Both measuring workspaces expose Create Scan, Start Scan and Resume. The selected generated path chooses Dry Run
  and RSI Sampling. Paused playback retains its owner. Physical Resume uses the interrupted job independently of selection.
  Start Calibration reflects admission for the selected combined path. The existing status line reports the confirmed job and actual archive folder, or the preparation error. In Calibration, Generate Path with an empty selection
  or the combined path selected opens the Combined Calibration editor (title: Calibration Path). The target is fixed at SPH25 + EG22,
  Group is hidden and Search feed is the only editable field. Cancel discards the draft. Failure retains the draft and previous path for retry.
  Successful generation closes the editor and selects the replacement if no later selection intervened. An incompatible selection, workspace change or another editor closes the draft.
  Sphere Scan uses the same panel (title: Scan Path) with Target assignment as above, fixed G1 + G2
  and editable Search Feed. Combined Calibration has no Target Pick.
  Fixture Properties: Name, State, Visible, Show Points, Geometry. Points counts all active readings; Show Points draws markers from the same list. No workpiece Scan point display. EG22 shows nominal length, BASE origin and native axes. SPH25 shows nominal dimensions and one BASE origin.
  Rough JOG and Sphere Scan centres show stored Fit RMS, radius/diameter pairs and independent Ball-center and Compensated switches. JOG uses one shell and its radius minus the Rough ruby radius. Scan uses one switch for both saved G1/G2 shells and the nominal sphere for compensation. Calibration centres show only nominal geometry, without fit rows or switches. Keep Points and Show Points for the accepted Scan. Preserve fixture visibility and switches across staged replacement.
  Delete in Calibration is restricted to Scan Paths.
  The status bar keeps a fixed "AUT EXT" indicator after the mode label (green while the PLC is
  connected and X1.0 is on, gray otherwise) and shows the machining status or probe attempt progress
  first in its existing label in every mode. The condition that supplies the displayed text also determines its color.
  Use `Colors.red` for errors (including invalid input, incompatible paths and E-STOP),
  `Colors.green` for operator guidance, and `Colors.foreground.medium` for normal information and progress.
  An interruption or grid error displayed alongside progress or a picking prompt determines the line color.
  For Combined, calibrationOutcomeReady reports an attempt failure or opens MeasurementResultWindow after matching archive success and review preparation. Main restores pending reviews on component recreation; snapshot Scan values before opening. Share MeasurementResultWindow across Combined, Sphere and Planar reviews. Fix the application-modal client size by result kind, with 20 px margins. Keep the scrollable diagnostic on the left of the fixed footer, independent of message length, and Reassign / Cancel on the right. Keep the dark neutral Cancel style here, on Scan Path and in the Planar editor.
  Calibration review and Last calibration share nine rows: local Date from folder prefix, flange ball centre, calibration-time BASE sphere centre, G1 and G2 effective radii separately, EG22 reference, quantile χ<sub>95</sub>, repeatability s<sub>rep</sub> and sets outside bound out of total. Render trusted labels separately from plain values. lastCalibrationChanged refreshes accepted rows only.
  Scan complete names the original target above equal columns for signed fit in BASE {B} and signed displacement. For Sphere, subtract sampled XYZ from fitted XYZ; the previous sphere frame {S} has BASE-parallel axes. For Planar, extract XYZABC from the fitted matrix and from inverse sampled matrix times fitted matrix in the previous object frame {W}, using principal angles. Confirm affected Planar recalculation before Reassign. Format lengths and angles only for display, to four decimals without negative zero.
  Retain the OK-only Calibration failed dialog for capture or fit errors and native archive Retry/Cancel for either route. Keep failed commits retryable with inline errors. Cancel or native close leaves the archive and accepted values intact. Combined result errors also use
  the native “Calibration result” dialog. Parameter Apply errors belong in the Status Bar.
  With nothing selected,
  Properties shows the last calibration rows (muted label above each bright, unframed value) or "No calibration result." in
  Measuring / Calibration and stays empty in other modes. Otherwise the label shows the playback status while calibration
  playback runs without an error, or while Dry Run plays or pauses with the chamfer editor open;
  otherwise the calibration error or the reason Generate is unavailable. The open chamfer editor reports its
  Generate errors, path incompatibility or invalid fields in this label. With the editor closed, Machining shows
  the Chamfer archive folder, job ID and archive or installation status. Start Machining availability reads the cached path status, installed operation/ID and current PLC readiness. Installation confirmation and Start check the current source and live file digest. The same toolbar slot shows a disabled Stop during execution and enables Release when recovery permits it. After capture and release, outstanding Machining writes gate neither Sampling nor Start. Report each original job, execution UUID and saved folder or error in the fixed footer independently of the current selection and run; no Machining archive retry.
  Report Generate failures even after an earlier preparation error. Keep distinct cleanup
  failures visible. Queue actual TCP recalculation outcomes and Machining archive notices
  separately from current-job text. Fixed-height clipped labels expose their full accessible names.
  When connected, the label also shows the controller state. WorkspaceController signals an effective measuring workspace change before switching the displayed tool.
- Keep selected input, captured Generate source and active playback separate; UI drafts, focus, panel
  visibility and group expansion stay in QML. Cached renderer replay already restores selection.
- Reusable components take explicit inputs, not caller IDs/context. Use known concrete QML types;
  keep var for heterogeneous data. Require inputs without a valid default and update all creators.
- Delegates with required properties declare every consumed role/view value (index/model/modelData,
  or TableView row/column) and qualify access through IDs. Persistent state lives in models/backend,
  not disposable delegates.
- Qualify root properties from children (root.title); declare handler parameters
  (onActivated: index => ...). Keep simple handlers inline, named functions for reused/substantial
  logic. Preserve bindings on state updates.
- Components/Styles exports update both module CMakeLists.txt and the source qmldir (maintained
  hot-reload inputs). Keep pragma Singleton, QT_QML_SINGLETON_TYPE and qmldir consistent.
