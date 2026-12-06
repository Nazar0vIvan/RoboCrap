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
- Viewport privately links TKBO for full-length trim subtraction. Include TKBO among the deployment roots.
- Trajectories publishes the central-motion, arc-length and path values held by saved motions.
  chamferpath.h exposes the shared hole and straight-path factory, phase bounds and entry/exit staging poses.
- Preserve URIs robocrap_qml_module, RoboCrap.Viewport3D, Components and Styles. The retired
  RoboCrap.Backend element names are registered by Application's backendqmltypes.h. Main uses App;
  other QML may keep Backend as the application-URI alias. RDTResponse stays the same queued
  Q_GADGET, with rdtResponse registered by an Application foreign wrapper.
- Application singletons (Machining, MachiningPreparation, Playback, Calibration, EndEffectors, Scene,
  Hub, WorkspaceController) return main()-owned instances through create() and claimQmlSingleton:
  qFatal on a null instance, wrong thread or second live engine, then CppOwnership.
  QQmlEngine::setExternalSingletonInstance (Qt 6.12) is unavailable at the Qt 6.8 minimum.
  RobotController is not a QML type. main constructs ScenePlayback after the document and before
  machining and calibration, and the workspace after its document, machining and end-effector owners.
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
  File/type moves require owning source-list/import updates; asset moves require resource-URL updates.
- Source layout: resources/qrc/ holds the compiled resources (icons.qrc → qrc:/icons/, fonts.qrc →
  qrc:/fonts/, config.qrc → :/config/db.json); resources/deploy/ holds what the deployment copies
  beside the executable (cad/robot/kr10 BREPs, cad/**/*.stp converted to BREP); controller/
  holds KR C4 files (krl/R1/cell.src, krl/R1/Program/RSI/ programs, krl/R1/Program/UTILS/ helpers, templates/, rsi_config/, read-only
  snapshots/<date>/ copies of controller files); data/ holds input data that the application does not
  produce (probe point files, workpiece models). The executable-side layout (resources/cad and
  resources/occt) does not change with the source layout.
- `ROBOCRAP_RECORDS_DIR` is the CMake cache path for records (default `<repository>/records`,
  git-ignored). `SessionRecorder` writes a folder per recorded run. Manual FTS logs go directly
  under the records root. See [RECORDS_FORMAT.md](RECORDS_FORMAT.md).
- The probe settings file probe_calibration.json (primary ball centre in {F}, sphere centre in {B},
  contact distances, last calibration result) is in the root cache path ROBOCRAP_SETTINGS_DIR
  (default <repository>/settings, tracked by git so the values move between computers), passed to
  every target as a compile definition; only SceneCalibration reads and writes it. The same directory
  supplies initial fixture observations. Locate SPH25 can import another rough JSON file.
- Placement and Refine Job file paths use `@cad/` for deployed `resources/cad`, plain relative paths
  for `ROBOCRAP_SETTINGS_DIR`, and `@source/` for other files under `ROBOCRAP_SOURCE_DIR`
  (`PROJECT_SOURCE_DIR`). Other files keep absolute paths. The built-in EG22 placement keeps its
  `EG22.brep` model identifier. Compare resolved file paths for associations and retain the accepted
  JSON for locked disk comparisons.
- SceneEndEffectors owns `spindle_ee.json` in ROBOCRAP_SETTINGS_DIR. Version 1 stores the complete
  `erInFlange` and `tcpInEr` pair as full-precision XYZABC arrays (mm and degrees).
- SceneModel restores Refine Job definitions from version 1 of `planar_probe_scans.json` in the
  same settings directory. Hold the file lock across read, comparison of the previous UUID record
  and atomic replacement. A conflict, read, format, lock or write failure preserves the file and draft.

## Viewport and CAD

- The public controller header defines concrete drawing values without OCCT math types or
  scene/machining objects. SceneObject supplies analytic patches/curves/spheres, saved FK TCP
  phase/segment polylines and bounded diagnostics; SceneMachining supplies the normalized signed draft
  axis and length. Preserve 256 markers/128 normal positions, 64 ellipse markers and one edge-centre
  normal. SceneModel requests drawing acceptance before publishing; failed installation keeps the old
  object and accepted drawing cache. main attaches the empty document first.
- OccController owns the accepted DrawingDocument and DrawingPose; its window borrows both read-only
  and is destroyed first. OccController calls the window's OccViewport directly (looked up per call,
  null without a native surface) for document, selection, draft-axis and spindle-frame updates and
  re-applies selection after insert/remove/visibility changes. Replay follows stable ID order, restores
  visibility/diagnostics/selection/draft axis, never reallocates IDs, and needs no application QObject
  pointer, curve resampling or FK.
- RobotController supplies DrawingPose with BASE-relative link, tool (spindle model), measuringTool
  (probe model) and composed TCP/collet matrices;
  renderer axis setters take those absolute frames and compose no tool transforms. OccRobotAdapter
  converts matrices to gp_Trsf; OccScene/OccPart keep OCCT types. OccPart applies style/transform at
  creation and keeps its AIS shape/selection/topmost state. World/TCP/ER axes are separate
  OccWorldAxes objects.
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
- RobotViewport.qml hosts a native QWindow; no Qt Quick item draws over it; busy state goes to the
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
  the measuring TCP position minus that point; an applied measuring TCP redraws the current pose.
  Only the displayed end-effector part is pickable (as a whole; links are not): a left click on it
  gives OccController::toolSelectionRequested, and DrawingDocument::toolSelected highlights it in
  the same OccScene selection as the selected objects.
- Deployed DrawingModel BREP assets load once per path. A completed load redraws its users and keeps
  the original SHA-256 of its file bytes. Each external STEP selection queues a fresh request, including
  a retry at the same path. Only the requesting draft or startup instance consumes its completion.
  Read and hash the same bytes, transfer in mm and retain one solid with its native locations.
  The STEP revision includes the source digest, OCCT version, import convention and serialized topology.
  Rendering, datum lookup, face picks and grids use the accepted import's indexed native faces.
  Set the AIS object's transform once. Drawings and face selections retain their immutable import.
- Ordinary Measuring and Machining picks use the mounted AIS instance and the same detection for blue hover
  and orange selection. Activate whole-solid and edge owners for mounted workpieces. A face interior targets
  the whole object. Ctrl and the Refine Object picker target whole objects. Refine face picking uses only
  face owners on its assigned solid. Grid-point picking retains its screen-space hit test.
- Index edges, their distinct incident faces and vertices on the loaded CAD shape. Before accepting an
  edge verify the instance, native shape and source file digest. Return its curve type, trimmed curve length,
  adjacent face indices and available native endpoints with the instance, revision and placement. Replay
  the selected owner on that instance. Straight-chamfer admission separately checks two distinct vertices,
  two planar trimmed faces and the inside/outside material classification. The absolute dot product must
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
- `FtsDevice` retains its manual JSON recording, saves copied data asynchronously and joins saves at
  shutdown. PLC and RSI devices send records to the GUI-thread `SessionRecorder` through queued signals.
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
  `onLostConnection` calls `FB_RunShutdown`, which clears Y2.0 and discards pending requests on every disconnected scan before reopening the socket.
  Start and probe Resume repeat the applicable checks in FB_RunSetVar. The panel never drives module 1 or starts a program.
  Start, Resume and spindle ON carry the GUI's local PLC state stamp through queued dispatch.
  Match SET_VAR by transaction, variable and attribute, and spindle WRITE_IO by transaction, device Y, module 2 and bit 0.
  Bind replies to the local job and execution. Record the returned output image. ROBOT_ABORT only cancels a start sequence.
  The PC clears the latched robotProgramState to Unknown when AUT EXT, APPL_RUN and PRO_ACT are all off.
  A SNAPSHOT timeout or matched error marks PLC I/O stale and queues one immediate SNAPSHOT with a new
  transaction ID and the same 1 s reply timeout. Append the retry if a spindle or ROBOT_ABORT request heads the queue, otherwise prepend it. A valid I/O change frame or matched SNAPSHOT success
  restores freshness and resets the retry allowance. The first stale frame before confirmed completion fails programs 1–3 and revokes corrections. Fresh feedback cannot revive the attempt. A second failure without intervening valid I/O
  disconnects the PLC. All Start actions and probe Resume require current I/O. SET_VAR commands are never retried.
- RSI: the typed sampled job selects the operation. Calibration and Scan profile tables and Chamfer stream zero enter Prepared on installation. Program 3 requires the matching execution and installed External job. At Start verify the current source and live file digest against the sampled job. Hold the stream cursor at zero until the matched spindle ON confirmation. Send entry zero on the first eligible RSI request after confirmation. The selected Lead-in parameters must allow the spindle to reach operating speed before first possible material contact. Test LIN uses the standalone legacy packet contract.
  A malformed payload clears the installed ID and enters Revoked. A Start-high request in Prepared
  or Revoked receives zero corrections and Result 0. Stop is 1 unless a machining Result may already be held. In that case revoke corrections and wait for a fresh zero echo before the failure Stop. Only permission for the installed ID on a
  bound socket can admit a prepared table. Bind this permission to the recorder's execution UUID.
  Combined calibration preparation grants no permission.
  With permission, `RsiDevice` evaluates `profiles[TouchIndex - 1]` from the first Start = 1
  request after Idle; a Start = 1 request with another TouchIndex while not Idle first ends the run
  as Start = 0 does (consecutive searches may send no Start = 0 packet). Shared live packets require one numeric Operation equal to the installed and PLC-admitted job, a positive index for a probe or zero for Chamfer, and one binary Touch. Invalid fields during an admitted Search revoke permission. Only a numbered Search with Start high, Touch high and six finite actual axes emits
  `touchDetected(diagnosticId, attempt, detection)` after the send attempt and capture bookkeeping.
  For numbered jobs snapshot the detecting request's IPOC, joints, touch-local progress and preceding
  commanded interval before processing any later request. Only a full cruise interval on consecutive
  IPOCs with a known preceding write qualifies. Preserve unqualified observations on failure. `RsiDevice` stores
  accepted-peer requests under the installed table, including unanswered ones, up to each buffer's
  limits. `captureReady` passes a capture to the recorder. An installed Chamfer table stays in Prepared until the PLC acknowledges the running program and the matching attempt receives motion permission.
  Test LIN and numbered probe jobs retain their table and capture lifetimes. Protocol details are in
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
- SceneEndEffectors owns accepted tool XYZABC and its optional reconstructed transform on the GUI
  thread. Robot presentation and hole IK reuse spindleTcpFrame. Straight IK uses the product of the accepted ER/TCP pair.
  Generate snapshots both tool matrices in the path. Reconstruct spindleTcpFrame from accepted coordinates,
  not the raw Apply product or rounded display values; compose FLANGE_ER * ER_TCP in that order.
  Commit coupled list/frame values before notifications; unchanged values must not invalidate paths;
  a collet change still emits the TCP notification even when the TCP is equivalent.
  Restore both spindle poses at construction without writing. Missing or invalid settings leave
  the fallback ER and an unconfigured TCP. Report invalid settings and let the next valid Apply
  replace them. A changed Apply atomically writes both accepted poses before updating live frames.
  A write failure preserves the previous frames and file and leaves the draft available for retry.
  Preserve the flange-based Kr10Kinematics FK/IK APIs; there is no manual FK/IK command. The measuring TCP (TOOL_DATA[5]
  by default) is applied with applyMeasuringTcp and reconstructed as measuringTcpFrame; an unchanged
  value emits nothing. SceneCalibration persists only its X, Y, Z: its constructor applies a saved
  primary ball centre (A, B, C kept) before connecting its save slot, which saves a changed X, Y, Z
  with source "manual" and clears both contact distances and the applied EG22 block. The sphere centre and last calibration
  survive the edit. Changing only A, B or C leaves the probe settings file alone.
  Read probe settings versions 1 through 4. After validating version 1, discard primary contact distances
  in memory for manual or empty provenance because an earlier TCP edit could have retained them.
  Sphere-only migration writes version 3. The first saved EG22 block advances the file to version 4.
  Under the file lock compare the affected members,
  preserve unrelated settings and atomically replace the document.
- SceneModel owns SceneObject; QML changes scene state through model methods. SceneObject holds a
  plane, cylinder, intersection edge (with its two source IDs), EG22 or external STEP placement, calibration sphere or generated probe path
  (the shared immutable ProbeTouchMotion) by value in a std::variant; only a machining path has a child
  QObject (exposed as geometry). Its properties list supplies the {label, value} rows of the
  Properties panel. Preserve stable scene-allocated IDs (0 = none), shared references and GUI-thread
  mutations. Numerical fitting/intersection belongs to Geometry; OCCT presentation to adapters.
  Decorative points/normals/axes take no part in picking or fit bounds. The sphere stand
  (`CALIBRATION_STAND_SPH25.brep`) shares sphere placement and visibility through diagnostic overlay updates.
- After viewport attachment, SceneModel loads `settings/table.json` once. Three finite `centerB` coordinates
  and positive finite `lengthX` and `widthY` define a horizontal rectangle in BASE, in mm.
  The table has its own decorative drawing ID outside the scene tree and stays visible across modes.
  Startup reports invalid settings through the viewport log.
- A Refine Job owns the saved definition as scene metadata. Publish it after the file commit.
  Creation checks the current CAD revision, three independent trimmed planes and each role's
  included contacts. Skipping a point can resolve a trim error but cannot make an oversized span fit.
  Creation leaves the placement and existing motion untouched.
  An applied edit keeps the job UUID and scene object, advances its definition revision and removes
  only Scan Paths carrying its UUID. Cancel and an unchanged save preserve the revision and paths.
  Resolve the saved workpieceId across restarts. The built-in end gauge uses fixture:end-gauge
  unless the fixture definition supplies its own workpieceId. For a legacy job, match the mounting
  observations (LF and CRLF are equivalent) and CAD revision to exactly one workpiece. Save the
  resulting key under the existing file lock, keeping the job revision. Recheck the loaded revision and on-disk CAD bytes before restoring
  face indices. A moved mounting retains model-local points and needs fresh clearance checks at generation.
- In either measuring submode, Generate Path opens Scan Path in Properties for the selected compatible Refine Job.
  Generate uses the chosen group (G1 by default, or G2) and a finite positive search feed (default 1.0 mm/s)
  for all three passes. The immutable path owns the feed used for Dry Run, RSI SEARCH and archived job inputs.
  Failure keeps both fields for retry. Cancel discards the draft. A changed or invalid selection or leaving
  its owning workspace closes the editor. Each point keeps its saved
  face and grid cell. Scan generation requires the scene's table rectangle. At every stored scan motion point,
  subtract the physical ruby radius from the distance to that rectangle and require at least 2.999 mm
  (3 mm clearance with 0.001 mm tolerance). Check the sphere and strut when present.
  Tool-body and mounting clearance need visual review.
  Publish and select the new Scan Path only after rechecking the job revision, target, placement,
  imported CAD revision and on-disk file bytes. Replace the previous linked path only after scene insertion succeeds.
  Selecting a job keeps its tree row selected, reveals and highlights its workpiece, and draws its
  included material contacts on all three faces. A missing or ambiguous target clears the preview,
  displays the reason in red in the Status Bar and disables Generate Path. Refresh after CAD loading
  or workpiece insertion/removal. Selecting another row clears the saved-job markers.
- Before import/intersection changes read the geometry factories and SceneSurfaceImporter/SceneModel
  callers; preserve units and probe-compensation semantics. BoundedPlane/BoundedCylinder accept points
  or decoded ProbeSamples, without file factories; SceneSurfaceImporter reads/decodes plane and
  cylinder inputs; there is no circle import. SceneSurfaceImporter refuses files above 4 MiB before
  reading them, and decodeProbeSamples refuses more than MaximumProbeSamples (10,000) points.
- fitSphere rejects fewer than four or nonfinite points, a smallest singular value below 1e-9 of the
  largest, and a nonpositive squared radius. Restore the accepted spherePlacement observations and centre at startup.
  With no saved placement, fit SPH25_rough.json. Version 1 supplies named XYZ observations and a 1.5 mm ruby.
  Version 2 supplies BASE triples, model, source and ballRadiusMm. Both retain the nominal sphere and strut dimensions.
  Sphere Scan pins the accepted SPH25 scene ID and placement document. Its passes reuse the G1 and G2
  Verification directions and strut filtering. Sphere approaches and retracts may enter the start shell.
  Transfers on the shell use CIRC, with a PTP reorientation between passes. All Scan routes check table clearance.
  Locate SPH25 previews a drawing without changing path inputs. Apply retains the scene ID. Cancel restores the drawing.
  Sphere Scan Reassign stores the fitted BASE centre with its archived job ID and folder. Under the settings
  lock, check the placement and applied primary before writing. Retain rough observations, primary and lastCalibration.
  Restore the accepted scan or calibration centre at startup. Accepting rough placement clears either provenance.
  Changing sphere placement or its provenance invalidates combined and Scan paths. While
  Calibration is active the sphere, end gauge and combined path form the Calibration group. Separate Refine Jobs
  and Scan Paths groups follow the source target. Geometry lists external instances, including failed restores.
  Restore visibility only for objects hidden by the workspace filter. Hidden fixtures still supply clearance.
  Delete is disabled in Calibration.
- Locate EG22 and precise EG22 Reassign update the same scene ID. Restore from
  `workpiece_placements.json`, keyed by `fixture:end-gauge`. First migration fits the version 2
  synthetic `EG22_rough.json` and retains the previous precise file as history. Compare the
  expected record under lock before atomic replacement. New data advances the placement revision.
  A placement-only change preserves Refine Job definitions on the same CAD and removes dependent paths.
- External STEP instances use independent UUID keys in the same placement store. An unavailable saved
  revision retains its selectable row and observations for explicit reimport. A new CAD revision requires
  face reassociation. The saved STEP model revision includes the raw file digest, OCCT import convention and native topology. Compare live bytes against the import's raw file digest. Geometry uses the same planar Scan Path, acquisition and Reassign operations as EG22.
  Reassign compares the sampled instance's accepted record under the placement-store lock. Locate
  opens the retained rough input after a precise placement. Calibration hides external solids with the other geometry.
- WorkspaceController owns either the whole-object IDs or a native CAD-edge binding. An edge binds its
  parent scene ID, persistent workpiece ID, path, CAD revision, placement and native index. Changing edges
  on the same instance notifies selection consumers. Parent operations, Delete and the analytical machining
  input use whole-object IDs. An ordinary miss or Esc clears selection. Ctrl+click toggles the whole
  object in multiple selection. Selecting a tree row restores whole-object selection. An actual edge
  inspection error preserves the preceding selection. Analytical intersection Edges remain scene objects.
  Machining receives the edge binding alongside the ordinary input ID. Saved straight paths pin the binding,
  native end and face data, placement record, measured ER and manual TCP with the numerical motion.
  The two native face indices in increasing order define the unflipped tool-axis sign. A saved straight
  motion requires its original instance, file digest, imported topology revision, accepted measured Precise placement
  record and BASE transform. Regeneration after a placement change copies the binding with the current
  accepted transform and resolves the original native index on the verified solid. A changed CAD file
  or topology requires a fresh edge selection.
- Check the loaded solid's native X=0, Y=0 and Z=0 planes and outward sides −X, +Y, +Z. Fit
  the corresponding observed ball-centre planes. Orient each using both other groups relative
  to the fitted plane, allowing the physical radius, fit scatter and CAD tolerance. Reject
  ambiguous sides. Shift each outward offset inward by the observation compensation radius.
  Solve the three-plane intersection, retain top Z, project positive X into that plane and
  complete positive Y by the right-hand rule. Apply the measured frame times inverse native frame.
  EG22 checks its finite face dimensions. Draw only the gauge solid and native axes.

## Machining and playback

Apply Geometry and scene to numerical changes.

- SceneMachining exposes SceneMachiningSettings as settings; Main calls App.Machining.generate()
  (SceneMachining::generate), separate from dryRun, which only plays a prepared immutable
  ChamferMotion. End-effector Apply actions are separate.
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
  Request stagingPose separately for entry and exit. The hole geometry owns the angular wrap,
  ellipse and lead calculations, and coincident staging origins. Historical v2 jobs take both staging origins from the entry row.
  Straight phases extend the trimmed line by independent mm spans at fixed orientation with zero curvature.
  Apply the same finite, nonnegative setback to both incident faces. For a positive setback the TCP
  follows the midpoint between shoulders of the 45° bevel. At zero it follows the original CAD edge.
  In both cases, orient ER Y before flipping along the higher-index face's inward direction minus the
  lower-index face's inward direction. Point the TCP radial direction opposite the
  outward normal. Offset each free end outward for its own staging pose. V3 Sampling reads each saved staging TCP and its own joints for either geometry.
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
  For straight lead-in, cut and lead-out preview spans, also require at least ceil(peak speed in mm/s
  × span duration in s / 4 mm) intervals. Space times evenly within each span and share its exact
  endpoints with adjacent spans. Hole previews and staging LIN transfers use their existing schedules.
  Keep the positive arc-speed, duration, time-resolution and point-count checks. Within one Generate worker share three
  central arc-length maps, timing and schedule, constructed only when a candidate reaches the curve
  (ChamferCentralPreparation::prepare). Cache analytical targets/failures only at reached scheduled
  indices (CentralPath::target); solve/check joints anew for each seed.
- MotionBuilder builds every motion from HOME with appendPtp (joint steps ≤ 2°, ptpDuration, quintic
  smoothstep) and appendPath for a TimedPath (LinearPath for LIN/CIRC, CentralPath for the chamfer
  curve). appendPath checks in order: path start against the preceding stored TCP (0.0001 mm,
  0.000001 rotation entries); per scheduled point seeded ChamferTcpSolver::solveTcp and the new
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
  saved-tool TCP even with hidden axes, and reuses that TCP in drawing. Commit the pose only after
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
  and RSI speeds share chamferJointSpeedError. The grouped inspection skips adjacent speed comparisons
  already accepted while appending but rechecks grouped intervals. The XYZ bound defaults to
  $ACC_MA.CP = 10000 mm/s² (KSS ceiling for programmed CP acceleration; not monitored for RSI). The
  controller has no fixed joint-acceleration value (dynamic model), so joint-acceleration magnitude
  rejection stays disabled in path rate inspection (terminal stops included), spline checks and RSI
  Sampling; do not restore it without a user request. Keep acceleration finiteness, joint
  position/speed and XYZ acceleration checks. HOME timing still uses configured joint acceleration.
- Generate workers own copied inputs and return cohesive results through futures. Accept results and
  insert scene objects on the GUI thread; reject stale source/model/TCP revisions; publish only
  complete motions; insert a replacement before removing its old object, keeping name/visibility. Wait
  for remaining workers at shutdown. During Generate, retain the first input, editor, source or robot
  invalidation through worker completion, including a switch away from and back to the same input.
  Recheck the accepted placement on disk and current CAD bytes before accepting a straight motion and
  before starting or resuming its Dry Run. Watch the bound files for changes and end an invalidated
  straight motion through its playback owner. A removed workpiece leaves the saved settings inspectable.
- Saved paths own immutable geometry/model/TCP/settings snapshots and survive source deletion. Robot
  model or TCP changes invalidate playback until regeneration; a sphere replacement, measuring TCP
  change or robot model change removes the calibration path. Preserve pause/resume, Stop-to-HOME,
  completion at HOME and cleanup on readiness loss, mode change or path deletion. Selection cannot
  replace running motion; block generation during playback.
- Generate has no profiling command or statistics output. After a worker finishes, SceneMachining logs
  one line (point count and movement seconds, or the error); SceneCalibration logs calibration and
  verification touch counts, points, movement seconds and minimum transfer/strut clearances, or the
  error. The candidate's last error
  string remains the UI error. MotionBuilder, the chamfer start search and RSI sampling share
  ChamferTcpSolver::solveTcp.
- Calibration Generate calls createProbeTouchPlan with the sphere parameters alone to retain the Calibration and Verification passes.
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
  Calibration requires the placed gauge. Its single Generate Path appends eight four-point gauge passes after sphere verification. Each probe orientation (G2 then G1) visits A, B, B reversed and A reversed.
  Stage face or orientation changes through exit and entry. Each motion step carries its own
  movement kind. Gauge transfers are straight and sphere transfers are circular. Draw and play
  the saved timed joints with the same ScenePlayback and robot as Calibration. Both orientation-change
  waypoints lie 50 mm above the local gauge top. Generation requires at least 20 mm between
  the ruby surface and the top plane throughout the previewed joint turn. The operator reviews the move from the
  sphere exit to the first gauge entry in Dry Run. Calibration RSI Sampling automatically saves the combined plan in the configured records directory
  for synthetic and measured placements. The sampled inputs retain the measuring setup, accepted SPH25 placement
  and EG22 pose, placement revision, observation digest and CAD revision. Replacing either fixture or the measuring TCP invalidates the combined path.
- RSI: before edits read the Chamfer contract ([Program 3 in AUT EXT](../controller/RSI_Chamfer_CONTRACT.md#program-3-in-aut-ext), frames, signals, offset reconstruction, diagnostics and the job reader).
  For numbered jobs also read the applicable [Calibration](../controller/RSI_Probe_Calibration_CONTRACT.md) or
  [Scan](../controller/RSI_Probe_Scan_CONTRACT.md) contract for search streams, job files, KRL flow and records. Then read chamferrsistream, probersistream, scenemachiningpreparation
  and devices/rsi/rsidevice. The constraints below are not repeated there:
  - Sampling success, a bound socket or a delivered reply is not controller readiness and never grants
    permission to move the robot. Chamfer Sampling and combined calibration can archive offline.
  - sampleChamferRsiStream targets come only from ChamferCentralMotion::evaluate (inverse quintic arc
    map), never from interpolated stored poses. The chord bound relies on every saved central Generate
    interval being ≥ 4 ms. Keep composed TCP feedback separate from FK residual checking.
  - ChamferMotion::create rejects transfer speed above $VEL_MA.CP and acceleration above
    cartesianAcceleration. The Chamfer reader checks both positive values against the live KRL limits before the first HOME.
  - Chamfer Sampling pins the selected path ID, saved motion, CAD binding and accepted placement record.
    At admission and before archive publication check selection, motion identity, tool/model revision and preview readiness.
    For straight paths compare the bound instance, topology, current CAD file digest and accepted placement, including the on-disk record.
    Retain the first source error during Sampling even if the operator restores the selection. A saved hole supplies its own ellipse and cylinder.
    Archive the analytical plan, exact v3 job bytes and their SHA-256. Classify each of the four rounded targets using its saved joints.
    Generate captures the full ER-in-flange and TCP-in-ER transforms for both geometries. The archive writer reads that pair from the motion.
    Internal and disconnected samples retain the idle live job. External promotion requires continuous eligibility from admission and current idle PLC/RSI feedback. After archive success recheck the selected source and ownership, retire the old table on ControlIO, remove obsolete files, atomically write the archived bytes, arm the record and queue its checked stream. A lost connection, invalid source or missing installation confirmation retires the idle job. An active attempt retains its files and recorder through release.
  - Deliver the live job ID and its corrections together through the queued main.cpp connection.
    External Chamfer and Test LIN each supply one stream at index 0. Calibration and Scan supply one validated profile per touch.
    Empty containers and an empty ID clear the installed job.
  - At most one live table and its job file are held. Preparing test LIN, Calibration or Scan first clears the released table
    and removes shared_data.txt and any legacy scan_data.txt and calibration_data.txt from the live jobs directory. A removed,
    incompatible or regenerated source path drops its table and file. A job file that cannot be removed
    is shown as the preparation error and stops that Sampling or test LIN request before sampling or
    installing a stream. Startup, invalidation and shutdown report cleanup failures. Each sampling
    worker owns its immutable motion until it returns. Before publishing a result, preparation
    checks the motion and controller again. A pending scan keeps its first source error, including
    loss of its selected path in either measuring workspace even if the operator selects the same path again. Combined sampling also retains its first source error.
  - Planar RSI Sampling accepts the saved three-face motion after checking its Refine Job, mounted
    CAD and placement revisions, native face planes, signed approach sides and included material points.
    The shared probe sampler numbers each Approach once for plan.csv and the profile table. Scan Path Properties shows the sampled job ID.
    Archive shared_data.txt with first row `4;2` and its `inputs.shared_data_sha256` before exporting the same bytes and installing the table.
    Sampling and precise-file loading require both primary centres and both contact distances for
    compensation. The primary stores the calibration reference radius (12.5 mm for historical settings).
    For planar scans, optional live sphere and strut geometry belongs to clearance. Both contact distances must exceed
    the reference radius. Select the applied EG22 radius by group. An absent EG22 block selects the historical
    subtraction of the reference radius from the G1 vertical or G2 horizontal distance. Reject an incomplete block.
    Precise-file loading repeats the selection against the archived primary and checks the stored value and provenance.
    Sphere sampling requires the target radius to equal the primary reference radius and checks both stylus
    orientations. Record the full G1/G2 contact distances for the centre-only fit. Use the same program 2
    export, CIRC auxiliary poses and one numbered profile per Approach. Physical Sphere Scan Start and Resume
    remain unavailable.
    Physical Scan requires the same selected path, applied primary, measured mounting, acknowledged table ID,
    connected devices, PLC Run conditions and a fresh SHA-256 of the live bytes. Program 2 Start and Resume admit
    regenerated paths on the measured built-in EG22 with the commissioned CAD digest and three G2 planar Scan passes
    at a search feed of 1 mm/s. Each path must match its current Refine Job UUID and revision. The historical job
    UUID, revision, touch count and command count describe the commissioning run only.
    For external Scan, check the on-disk primary and compare the regenerated native contacts with the saved motion at Sampling, including cell order and exclusions. Only BlankHoles is eligible. Start and Resume require the verified STEP digest and native revision, the same measured instance, mounting and probe setup, three G2 passes at 1 mm/s and the current applied EG22 G2 radius. The sampled commands must fit the controller arrays. The operator reviews tool and fixture clearance for the mounted route, including Search overtravel, face transfers and travel to and from HOME.
    Installing a scan table grants no correction permission. ControlIO requires the admitted job ID and
    acknowledged program 2. Passive STOP freezes commanded progress and remaining settle entries.
    Acknowledged Resume restarts the remaining distance from zero speed on the same touch and execution. Abort or invalidation revokes permission
    synchronously. A revoked table answers Start-high with zero corrections, Stop 1 and Result 0.
    Start-low resets the local exchange to idle and keeps the table revoked. Failure requests final capture.
    Release a failed scan or startup marker on fresh PLC I/O after
    capture closure with no pending Start/Resume, connected idle RSI, step IDLE, APPL_RUN off and program state
    neither Running nor Interrupted. Outside AUT EXT, PRO_ACT must also be off. Both Sampling actions use the
    same controller availability checks in either mode. Start Scan additionally requires plcReady().
    The owner writes operation, sampled job ID and execution UUID to scan_in_progress. Startup recognizes older job-ID-only probe markers. Only identified probes use automatic idle recovery and passive Resume. An unknown marker retains ownership.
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
    Planar generation pins the resolved target and the saved CAD digest. Selection changes invalidate
    pending scan generation. Calibration and Geometry share one generation future and playback gate.
    Keep the successful fit in memory until the matching session writer reports its actual folder.
    Block physical starts during archival and operator review. Reassign rechecks the sampled setup,
    Refine Job, CAD and mounting, then stages the drawing and commits precise observations to the sampled
    instance. Only a successful commit invalidates its old motions. Cancel and window close release the candidate. Restart loads committed
    observations only. Sphere fitting uses the acquired BASE ball centres and fixed group distances in the
    three-coordinate Verification solve. Archive the centre, signed BASE displacement and radial residuals.
    Scan and Calibration archive replies must match the run kind, sampled job ID and execution UUID.
    Retry writes the same acquisition. Cancel releases the failed archive and its candidate.
  - Calibration RSI Sampling (prepareCalibration, App.Calibration path present, no calculation)
    runs sampleProbeCalibrationRsi on the saved ProbeTouchMotion: probeMotionSteps pairs one to one
    with the timed phases (PTP to entry, LIN descend/retract/retreat, CIRC transfer, Search for each
    Approach, HOME); targets are the saved end-point TCPs at six decimals within 0.0001 mm and
    0.000001 rotation entries, S/T from the saved joints; at most 600 steps (the KRL DAT arrays). A
    standard Search covers 5 mm using the plan feed, 4 ms ticks and a 20 mm/s² acceleration ceiling,
    followed by 50 settle zeros. Generate stores the nominal prefix. Sampling checks six-decimal
    cumulative WORLD differences, speeds, adjacent changes, seeded IK/FK and fixture clearances through overtravel.
    The worker discards each checked increment. ControlIO evaluates the same profile on each moving reply.
    At worker completion, recheck the motion, selection, measuring setup, accepted sphere placement in memory
    and on disk, and the current EG22 mounting, placement record and CAD. Save plan.csv, shared_data.txt (first row `4;1`, digest in `inputs.shared_data_sha256`)
    and session.json under records with outcome sampled. With both placements measured and RSI connected, atomically
    publish the archived job bytes, arm that job, then queue its numbered table and ID. Otherwise retain only the archive.
    A live write failure retains the archive location. Direct Start checks the source, installed ID and live file digest.
    Calibration and Scan share session opening, marker creation and live file checks before sending the selected program.
  - The RSI test LIN (docs/controller/RSI_Probe_Check_CONTRACT.md)
    uses prepareTestLin, which drops any held stream and job file like a new request and queues 25000
    increments of +0.004 mm WORLD X plus 50 zeros with a `test_lin_` ID through the same link; a later
    probe or test LIN request, startup or shutdown drops it.
  - ProbeRun owns one selected program, sampled job and execution UUID. Programs 1 and 2 retain the sampled probe motion through final capture. Program 3 uses the same marker, recorder, and PLC handover with spindle OFF and a completed RSI exchange. Program 3 cannot enter Resume or dispatch probe measurements.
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
    Every released job requires fresh Sampling. resumeCalibration sends PLC
    resumeRobot only when canResumeCalibration holds (program interrupted, step IDLE, X1.0, X1.2, X1.6 on,
    X1.4 and X1.3 off). After a Passive STOP the operator acknowledges the message on the smartPAD
    before Resume. An observed resume sequence returning to IDLE without success keeps the same run
    and shows its error. Only a matched Resume, non-idle step and RESUMED with running feedback and X1.3 clear restore motion. From takeover, loss of X1.2 or unexplained APPL_RUN loss fails the attempt and requires T1 recovery.
    Leaving AUT EXT closes the session. When detections exist, the recorder retains `touches.csv`
    even on failure. A final capture matching both the job ID and execution UUID seals touch admission
    after earlier queued detections. With current sampled sources and all expected finite, ordered detections, fitProbeCalibration
    runs on the GUI thread while SessionRecorder still owns the session. A missing flush, absent RSI data or dropped rows fail the record.
    A fit supplies `residual_sets.csv` and the execution's `result`. Preparation holds the full fit and sampled inputs
    and blocks Start and job replacement while the archive is pending or awaiting Retry/Cancel. Hardware release follows capture closure.
    Only a matching writer success supplies the actual folder name and the candidate's sampled job ID to SceneCalibration::recordCalibrationResult.
    A settings rejection preserves the execution on disk, the previous lastCalibration and the primary.
    After a failed read of probe_calibration.json, SceneCalibration writes nothing to
    it in that session, and every refused save reports the read error through settingsError. Reassign
    (reassignPrimaryCentres) installs both contact distances and centres from the last result with source =
    its id. Copy the result's reference sphere radius and optional pair of EG22 radii with its sampled job and length reference.
    A sphere-only Reassign clears the previous pair. Commit the model and sphere placement before publishing the ball centre with A, B, C kept.
    A changed primary snapshot invalidates sampled Scan inputs even with identical TCP coordinates. The primary
    centres come only from the calibration touches, never from the verification refit. Reassign
    removes the calibration path. Saved sampling records remain available.
    `python/calibration/calibration_fit.py` repeats the fit from `plan.csv` and `touches.csv`.
  - ControlIO timestamps and stores requests, decodes them for the live protocol, and encodes the
    reply. File formatting, disk writes and waiting for writers stay off the receive path. Replacing
    a table flushes its capture before installing the new table. The recorder associates captures
    by ID with the open probe session or the matching smartPAD job. It keeps outgoing smartPAD job
    metadata and PLC rows through ControlIO's ordered table-retirement notification. On shutdown preparation retains the
    job until the recorder drains queued captures after DeviceHub::stopAll. A worker decodes the
    stored XML for both RSI tables and commits the session files individually, `session.json` last.

## QML

Inspect changed components and their custom base types (properties, signals, default content,
sizing). Read device/scene contracts when UI changes touch those APIs, and Build and modules for
registration, module names or resources.

- Reuse qml/Modules/Components controls and Styles Colors/Fonts/Metrics. No explanatory/tutorial
  labels: concise field names, units, statuses and actionable errors; explanations go to docs/chat.
- Panels in the right-hand Properties area inherit QxPropertiesPanel. It sets the QxPanel body to
  Colors.background.dp01 and the header to Colors.background.dp08. Keep informational values compact, bright and unframed.
- Enabled editable QxTextInput fields use Colors.background.dp00, Colors.foreground.high text and a
  Colors.background.dp12 border that changes to Colors.primary.base on focus. Enabled read-only fields
  use Colors.background.dp04, Colors.foreground.medium text and a Colors.background.dp24 border even
  on focus. Preserve field dimensions, mouse selection and copying, including for ER coordinates.
  Disabled fields retain a transparent fill.
- Measuring EE/Machining EE settings open in the right Properties area; Close restores object
  properties. Measuring EE edits the ruby ball centre TCP with Apply. End-effector numeric fields show
  four decimals and accept at most four fractional digits. Apply passes the original TCP coordinate
  whenever the entry equals its displayed numeric value. The read-only ER pose retains full precision.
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
  Reserve the vertical scrollbar gutter inside row contents so names, badges and visibility buttons stay aligned.
- In Machining, Generate Path admits the bound CAD edge on invocation and reports a rejection in the fixed footer.
  The External chamfer editor shows a read-only 45° angle in Properties. Internal chamfer retains its editable angle.
  Keep the selected CAD edge highlighted. Show both travel and ER Y arrows on open, reverse each with its own switch
  and remove both on close. Generate and Cancel stay below the scrolling fields.
  On a saved straight path, show the nominal cutter radius as “Cutter radius, mm” and its signed surface
  separation as “Surface offset, mm”. Size the label column from the displayed labels and reserve room for values.
- The existing Properties panel displays read-only CAD-edge rows for the workpiece name and ID, curve type,
  edge index, length in mm, adjacent face indices and start/end coordinates in CAD and BASE in mm.
  Apply the bound placement once. A shared endpoint may appear in both rows and a missing endpoint is
  marked unavailable. Whole objects retain their properties and multiple selection displays the object count.
  Individual CAD edges have no Scene Tree rows. Keep geometry out of the Status Bar and its tooltip.
  Normal messages and inspection errors use the fixed footer. Selection changes preserve the panel and viewport size.
- WorkspaceController owns mode/submode, selected IDs and toolSelected (the displayed end-effector
  model; exclusive with selected IDs, cleared by any object selection or mode change). Picking that
  model opens its EE settings as the toolbar button does; their Close deselects it. Main binds them
  read-only and sends selection/delete/intersection/mode requests. C++ connects viewport picks/Delete and selection
  drawing notifications. SceneMachining restores the original draft settings before applying the next
  input's settings. Main hides the editor on machining input changes. Explicit Cancel and mode exit
  discard the active draft. A successful Generate closes its editor before requesting selection. Main creation
  resets to Measuring / Geometry with empty selection and stops preview playback at HOME.
  If a physical Chamfer attempt is owned after reset, Main selects Machining. Measuring stays
  disabled until the attempt is released, including while capture closes and during recovery.
  Geometry offers separate Import Geometry and Locate Workpiece tools. Locate opens the shared
  three-plane editor on the sole selected external instance, or starts a new instance. Keep the two
  file selectors, per-plane counts and RMS, ball radius, Native XYZ and Apply/Cancel in Properties.
  Enable Apply only for a complete preview. Calibration Locate actions target their named fixtures.
  Geometry enables rough surface import and scan preparation together. In Machining both measuring
  backends are inactive. Only a direct switch from Geometry to Machining retains a single selected
  Edge or Machining Path as machining input. Other changes of effective measuring state clear selection.
- Refine Frame takes the single eligible scene selection once on opening. While its Object picker is
  active, native hits and misses go to the draft before ordinary object or tool selection. A change of
  configured target clears face bindings, side overrides and exclusions only after confirmation. The
  draft uses the live scene instance ID to distinguish copies sharing one BREP and mounting data.
  An accepted Object pick selects that instance in the Scene tree. In face-pick mode only faces of
  the target solid are active on that solid. Keep its whole-object selection orange and face hover
  blue. After acceptance, highlight only the active slot’s face and draw its signed approach arrow.
  Slot indices share the target’s source path and loaded revision. Reject changed source CAD bytes on a pick.
  Compute the active grid in metric workpiece coordinates from the oriented source face, independently
  of approach side and camera. Refit untouched pitches after count or margin changes using usable extent
  divided by interval count, rounded down to 0.001 mm. Keep a manually entered pitch until edited.
  When margins cannot fit that span, report the fit error and keep its ends within the physical bounds
  whenever the span fits the full axis. Display the pitch used to draw the grid.
  Classify against all trim wires. Apply the mounting transform once
  when displaying the marker groups. Markers are nonselectable AIS decorations and excluded from camera fitting.
  In point-pick mode, hit-test the active face’s displayed grid in native pixels and send its 1-based U/V index
  to the editor. Each slot retains its skipped indices through grid edits, including out-of-range rows.
  Use red dots for skipped or off-trim points and keep the geometry reason on skipped off-trim rows.
  Delete restores the selected exclusion. Esc, a native left-click miss or a click outside the exclusion
  field in the main window ends picking. The Show points eye toggles all assigned grids. The active
  slot alone supplies the pickable indices, selected-row ring, selected face and approach arrow.
  Releasing the editor restores ordinary picking and removes its face presentation.
  Create submits the three slot drafts together. On failure keep the fields and show the reason in
  the main status bar. On success select the saved object in the separate Refine Jobs group and close the editor.
  Opening Refine Frame on a selected job copies its three roles into the editor. Save Changes updates
  the selected job only after the file commit. Cancel discards the copy and reselects the job.
- Both measuring workspaces expose Refine Frame, Start Scan and Resume. The selected generated path chooses Dry Run
  and RSI Sampling. Paused playback retains its owner. Physical Resume uses the interrupted job independently of selection.
  Start Calibration reflects admission for the selected combined path. The existing status line distinguishes a prepared live job
  from an archive-only sample and retains the archive location on export failure. In Calibration, Generate Path with an empty selection
  or the combined path selected opens the shared editor titled Calibration Path. The target is fixed at SPH25 + EG22,
  Group is hidden and Search feed is the only editable field. Cancel discards the draft. Failure retains the draft and previous path for retry.
  Successful generation closes the editor and selects the replacement. An incompatible selection, workspace change or another editor closes the draft.
  A compatible selected Refine Job opens the shared Scan Path editor.
  Sphere Scan opens that editor for SPH25 and G1 + G2 with only the search feed editable.
  The archived sphere review shows fitted XYZ and signed displacement XYZ in BASE mm.
  Delete removes nothing in Calibration. The Settings "RSI test LIN" button (prepareTestLin) requires the RSI
  DeviceRunner's isConnected, no running Sampling and no active calibration run (calibrationRunning).
  The status bar keeps a fixed "AUT EXT" indicator after the mode label (green while the PLC is
  connected and X1.0 is on, gray otherwise) and shows the calibration run progress
  first in its existing label in every mode. The condition that supplies the displayed text also determines its color.
  Use `Colors.maxColor` for errors (including invalid input, incompatible paths and E-STOP),
  `Colors.minColor` for operator guidance, and `Colors.foreground.medium` for normal information and progress.
  An interruption or grid error displayed alongside progress or a picking prompt determines the line color.
  lastCalibrationChanged refreshes the result rows.
  After the matching archive and settings commits, calibrationRunFinished opens the fixed-size modal CalibrationResultWindow.
  The 620 × 440 Calibration view scrolls only the shared result rows. Combined results include G1/G2 radii, the gauge length
  and its source, and the three touch counts. Reserve space for errors and wrap the confirmation beside the buttons.
  Scan Path, Refine Frame and the result window use the dark Cancel style independently of button checked state.
  A capture or fit error opens the OK-only Calibration failed dialog. Scan and Calibration archive errors use
  the native Retry/Cancel dialog for the owning candidate. A separate 460 × 228 Scan instance of the same
  component presents archived scans. Each instance keeps its mode and size for its lifetime. Workpiece scans
  show signed XYZ and principal KUKA ABC in the previous workpiece frame. Reassign publishes the
  candidate. Cancel or native close leaves the archive and authoritative placement intact. A settings
  write error for probe calibration opens the native "Probe
  settings" dialog at start and on every failed write, never a status message. With nothing selected,
  Properties shows the last calibration rows (muted label above each bright, unframed value) or "No calibration result." in
  Measuring / Calibration and stays empty in other modes. Otherwise the label shows the playback status while calibration
  playback runs without an error, or while Dry Run plays or pauses with the chamfer editor open;
  otherwise the calibration error or the reason Generate is unavailable. The open chamfer editor reports its
  Generate errors, path incompatibility or invalid fields in this label. With the editor closed, Machining shows
  the Chamfer archive folder, job ID and archive or installation status. Start Machining availability reads the cached path status, installed operation/ID and current PLC readiness. Installation confirmation and Start check the current source and live file digest. The same toolbar slot handles functional stop, explicit release and archive retry.
  A live preparation diagnostic remains visible. The fixed, elided label exposes its full text on hover.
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
