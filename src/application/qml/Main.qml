import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtQuick.Controls.Basic
import QtQuick.Dialogs as Dialogs
import robocrap_qml_module 1.0 as App
import RoboCrap.Viewport3D 1.0 as Viewport3D

import "MenuBar"
import "Views/Dashboard/DeltaPanel"
import "Views/Dashboard/FtsPanel"
import "Views/Network"
import "Views/Viewport3D"
import "Views/Workspace"

import Styles 1.0
import Components 1.0

ApplicationWindow {
  id: root

  readonly property int workflowMode: App.WorkspaceController.mode
  readonly property int measurementSubmode: App.WorkspaceController.submode
  readonly property bool measuring: root.workflowMode === App.WorkspaceController.Measuring
  readonly property bool calibrationActive: root.measuring && root.measurementSubmode === App.WorkspaceController.Calibration
  readonly property bool geometryActive: root.measuring && root.measurementSubmode === App.WorkspaceController.Geometry

  onWorkflowModeChanged: {
    root.toolSetupOpen = false
    if (root.chamferEditorOpen) machiningPanel.cancelEditing()
  }

  property string locateModel: ""
  function closeLocate() {
    if (root.locateModel === "EG22" || root.locateModel === "Workpiece") App.Calibration.cancelGaugePlacement()
    else if (root.locateModel === "SPH25") App.Calibration.cancelSpherePlacement()
    root.locateModel = ""
  }


  function openLocate(model: string) {
    if (root.locateModel === model) return
    root.closeLocate()
    root.toolSetupOpen = false
    root.closeScan()
    refineEditor.active = false
    root.locateModel = model
  }

  function openToolSetup() {
    root.closeLocate()
    root.closeScan()
    refineEditor.active = false
    if (root.chamferEditorOpen) machiningPanel.cancelEditing()
    root.toolSetupOpen = true
  }

  // Closing the panel of a selected end-effector model also deselects the model.
  function closeToolSetup() {
    root.toolSetupOpen = false
    if (App.WorkspaceController.toolSelected) App.WorkspaceController.selectObject(0, false)
  }

  // A picked end-effector model opens its panel as the Measuring EE and Spindle EE buttons do.
  Connections {
    target: App.WorkspaceController
    function onMeasuringWorkspaceChanged() {
      root.closeScan()
      refineEditor.active = false
      root.toolSetupOpen = false
      root.locateModel = ""
    }
    function onSelectionDetailsChanged() {
      if (!App.WorkspaceController.edgeSelected) return
      if (root.locateModel) root.closeLocate()
      root.toolSetupOpen = false
      root.closeScan()
    }
    function onToolSelectedChanged(selected) {
      if (selected) root.openToolSetup()
      else root.toolSetupOpen = false
    }
  }

  // Editor state stays local; application selection belongs to WorkspaceController.
  property bool chamferEditorOpen: false
  property bool toolSetupOpen: false
  readonly property list<real> selectedObjectIds: App.WorkspaceController.selectedObjectIds
  readonly property App.SceneObject selectedSceneObject: App.WorkspaceController.selectedObject
  readonly property App.SceneObject selectedRefineJob: root.measuring && !App.Scene.refineSelectionError
                                                      && root.selectedSceneObject?.kind === App.SceneObject.RefineJob
                                                      ? root.selectedSceneObject : null
  readonly property bool scanPathSelected: root.measuring && root.selectedSceneObject?.kind === App.SceneObject.ScanPath
  readonly property bool combinedPathSelected: root.calibrationActive && root.selectedSceneObject?.kind === App.SceneObject.CalibrationPath
  property App.SceneObject scanJob: null
  property bool combinedEditor: false
  readonly property bool sphereScanEditor: root.scanJob?.kind === App.SceneObject.Sphere
  onSelectedRefineJobChanged: root.scanJob = null

  function closeScan() {
    root.combinedEditor = false
    root.scanJob = null
  }

  function openScan(source: App.SceneObject) {
    root.closeLocate()
    root.toolSetupOpen = false
    refineEditor.active = false
    root.scanJob = source
    root.combinedEditor = !source
  }

  TapHandler {
    parent: root.contentItem.Window.contentItem
    enabled: !!(refineEditor.item as RefineFramePanel)?.pickingPoints
    onPressedChanged: if (pressed) (refineEditor.item as RefineFramePanel).outsidePointField(point.scenePosition)
  }

  Shortcut {
    sequence: "Esc"
    autoRepeat: false
    enabled: !refineEditor.active && (root.selectedObjectIds.length > 0 || App.WorkspaceController.edgeSelected
             || App.WorkspaceController.toolSelected || App.WorkspaceController.edgeError.length > 0)
             && !((root.activeFocusItem instanceof TextInput || root.activeFocusItem instanceof TextEdit)
                  && !root.activeFocusItem.readOnly)
    onActivated: App.WorkspaceController.selectObject(0, false)
  }

  Shortcut {
    sequence: "Del"
    context: Qt.WindowShortcut
    autoRepeat: false
    enabled: !refineEditor.activeFocus && !(refineEditor.item as RefineFramePanel)?.pickingPoints
             && root.selectedObjectIds.length > 0
             && !(root.activeFocusItem instanceof TextInput)
             && !(root.activeFocusItem instanceof TextEdit)
    onActivated: App.WorkspaceController.deleteSelected()
  }

  onSelectedObjectIdsChanged: {
    if (root.locateModel) root.closeLocate()
    if (root.combinedEditor && root.selectedObjectIds.length && !root.combinedPathSelected) root.closeScan()
  }
  onSelectedSceneObjectChanged: {
    if (root.sphereScanEditor) root.scanJob = null
    root.toolSetupOpen = false
  }

  Connections {
    target: App.Machining
    function onInputChanged() { root.chamferEditorOpen = false }
    function onGenerated(objectId) {
      root.chamferEditorOpen = false
      App.WorkspaceController.selectObject(objectId, false)
    }
  }
  Component.onCompleted: {
    App.WorkspaceController.reset()
    if (App.MachiningPreparation.machiningActive) App.WorkspaceController.mode = App.WorkspaceController.Machining
    App.Scene.loadRefineJobs()
    // The settings file is read before this window exists.
    if (App.Calibration.settingsError.length > 0) settingsErrorDialog.open()
    const spindleError = App.EndEffectors.spindleSettingsError()
    if (spindleError.length > 0) sceneError.showMessage(qsTr("Spindle settings"), spindleError)
    if (calibrationFailedDialog.archive) calibrationFailedDialog.open()
    else if (App.MachiningPreparation.scanDisplacement.length > 0) scanResultWindow.present()
  }

  // Native dialog: a separate window, so it neither hides behind the viewport nor moves the layout.
  Dialogs.MessageDialog {
    id: settingsErrorDialog
    title: qsTr("Probe settings")
    text: App.Calibration.settingsError
    buttons: Dialogs.MessageDialog.Ok
  }

  Connections {
    target: App.Calibration
    function onWorkpieceLocated(objectId) {
      App.WorkspaceController.selectObject(objectId, false)
    }
    function onCombinedGenerated(objectId) {
      root.closeScan()
      App.WorkspaceController.selectObject(objectId, false)
    }
    function onScanGenerated(objectId) {
      root.closeScan()
      App.WorkspaceController.selectObject(objectId, false)
    }
    function onSettingsErrorChanged() {
      if (App.Calibration.settingsError.length > 0) settingsErrorDialog.open()
    }
  }

  App.PlaneImporter {
    id: surfaceImporter

    onLoaded: object => App.WorkspaceController.selectObject(object.objectId, false)
    onFailed: message => {
      importError.text = message
      importError.open()
    }
  }

  Dialogs.FileDialog {
    id: planeFileDialog
    title: qsTr("Import rough plane")
    fileMode: Dialogs.FileDialog.OpenFile
    nameFilters: [qsTr("JSON point files (*.json)")]
    onAccepted: surfaceImporter.load(planeFileDialog.selectedFile, root.sceneModel)
  }

  Dialogs.FileDialog {
    id: cylinderFileDialog
    title: qsTr("Import rough cylinder")
    fileMode: Dialogs.FileDialog.OpenFile
    nameFilters: [qsTr("JSON point files (*.json)")]
    onAccepted: surfaceImporter.loadCylinder(cylinderFileDialog.selectedFile, root.sceneModel)
  }

  Dialogs.MessageDialog {
    id: importError
    title: qsTr("Geometry import failed")
    buttons: Dialogs.MessageDialog.Ok
  }

  Dialogs.MessageDialog {
    id: calibrationFailedDialog
    readonly property bool scanArchive: App.MachiningPreparation.scanArchiveFailed
    readonly property string calibrationArchiveError: App.MachiningPreparation.calibrationArchiveError
    readonly property bool archive: scanArchive || calibrationArchiveError.length > 0
    property string runError: ""
    title: scanArchive ? qsTr("Scan archive failed") : archive ? qsTr("Calibration archive failed") : qsTr("Calibration failed")
    text: scanArchive ? App.MachiningPreparation.error : calibrationArchiveError || runError
    buttons: archive ? Dialogs.MessageDialog.Retry | Dialogs.MessageDialog.Cancel : Dialogs.MessageDialog.Ok
    onButtonClicked: function(button, role) {
      if (button !== Dialogs.MessageDialog.Retry) return
      if (scanArchive) App.MachiningPreparation.retryScanArchive()
      else if (archive) App.MachiningPreparation.retryCalibrationArchive()
    }
    onRejected: {
      if (scanArchive) App.MachiningPreparation.discardScanResult()
      else if (archive) App.MachiningPreparation.discardCalibrationArchive()
    }
  }

  CalibrationResultWindow {
    id: calibrationResultWindow
    transientParent: root
    scan: false
    rows: App.Calibration.lastCalibrationRows
    fittedCentre: []
    displacement: []
    error: App.Calibration.settingsError || App.MachiningPreparation.calibrationRunError
    onReassignRequested: if (App.Calibration.reassignPrimaryCentres()) close()
  }

  CalibrationResultWindow {
    id: scanResultWindow
    transientParent: root
    scan: true
    rows: []
    fittedCentre: App.MachiningPreparation.scanFittedCentre
    displacement: App.MachiningPreparation.scanDisplacement
    error: App.MachiningPreparation.error
    onScanDismissed: App.MachiningPreparation.discardScanResult()
    onReassignRequested: if (App.MachiningPreparation.reassignScan()) close()
  }

  Connections {
    target: App.MachiningPreparation
    function onScanResultChanged() {
      if (App.MachiningPreparation.scanArchiveFailed) calibrationFailedDialog.open()
      else if (App.MachiningPreparation.scanDisplacement.length > 0) scanResultWindow.present()
    }
    function onCalibrationArchiveErrorChanged() {
      if (App.MachiningPreparation.calibrationArchiveError.length > 0) calibrationFailedDialog.open()
    }
    function onCalibrationRunFinished(error) {
      if (error.length === 0) calibrationResultWindow.present()
      else {
        calibrationFailedDialog.runError = error
        calibrationFailedDialog.open()
      }
    }
  }

  readonly property bool geometryImportAvailable: !planeFileDialog.visible
                                                 && !cylinderFileDialog.visible
  readonly property App.SceneModel sceneModel: App.Scene
  readonly property bool intersectionAvailable: App.WorkspaceController.intersectionAvailable

  Connections {
    target: root.sceneModel
    function onIntersectionFailed(message) {
      sceneError.showMessage(qsTr("Surface intersection failed"), message)
    }
    function onRefineJobError(message) {
      sceneError.showMessage(qsTr("Refine Jobs"), message)
    }
  }

  Dialogs.MessageDialog {
    id: sceneError
    function showMessage(caption: string, message: string) {
      title = caption
      text = message
      open()
    }
    buttons: Dialogs.MessageDialog.Ok
  }

  width: 1366
  height: 768
  minimumWidth: 960
  minimumHeight: 600
  visible: true
  title: qsTr("RoboCrap")
  color: Colors.background.dp00

  menuBar: MainMenuBar {
    id: mainMenuBar
    onQuitRequested: Qt.quit()
    onSettingsRequested: {
      settingsWindow.show()
      settingsWindow.raise()
      settingsWindow.requestActivate()
    }
    onPlcPanelRequested: {
      plcPanelWindow.show()
      plcPanelWindow.raise()
      plcPanelWindow.requestActivate()
    }
    onFtsPanelRequested: {
      ftsPanelWindow.show()
      ftsPanelWindow.raise()
      ftsPanelWindow.requestActivate()
    }
  }

  Window {
    id: plcPanelWindow

    title: qsTr("PLC Panel")
    transientParent: root
    flags: Qt.Tool
    color: Colors.background.dp00
    width: minimumWidth
    height: minimumHeight
    minimumWidth: plcPanel.implicitWidth + 2 * Metrics.sp16
    minimumHeight: plcPanel.implicitHeight + 2 * Metrics.sp16
    maximumWidth: minimumWidth
    maximumHeight: minimumHeight

    DeltaPanel {
      id: plcPanel

      anchors.fill: parent
      anchors.margins: Metrics.sp16
      title: qsTr("PLC AS332T-A")
    }
  }

  Window {
    id: ftsPanelWindow

    title: qsTr("FTS Panel")
    transientParent: root
    flags: Qt.Tool
    color: Colors.background.dp00
    width: minimumWidth
    height: minimumHeight
    minimumWidth: ftsPanel.implicitWidth + 2 * Metrics.sp16
    minimumHeight: ftsPanel.implicitHeight + 2 * Metrics.sp16
    maximumWidth: minimumWidth
    maximumHeight: minimumHeight

    FtsPanel {
      id: ftsPanel

      anchors.fill: parent
      anchors.margins: Metrics.sp16
      title: qsTr("FTS Delta-IP68-SI-660-60")
    }
  }

  Window {
    id: settingsWindow

    title: qsTr("Settings")
    transientParent: root
    flags: Qt.Tool
    color: Colors.background.dp00
    width: Math.ceil(networkSettings.contentWidth)
    height: Math.ceil(networkSettings.contentHeight)
    minimumWidth: 640
    minimumHeight: 360

    Network {
      id: networkSettings

      anchors.fill: parent
    }
  }


  footer: ToolBar {
    id: statusBar

    readonly property App.DeviceRunner rsi: App.Hub.device("rsi")
    readonly property App.DeviceRunner plc: App.Hub.device("plc")
    // X1.0 $I_O_ACTCONF: the controller's Automatic External interface is active.
    readonly property bool autExt: !!statusBar.plc && statusBar.plc.isConnected
                                   && !!statusBar.plc.data.x1 && !!statusBar.plc.data.x1[0]
    // Until the robot is shown; OccController.loading covers only CAD parsing.
    readonly property bool sceneLoading: !Viewport3D.OccController.ready
                                         && Viewport3D.OccController.errorString.length === 0
    readonly property bool busy: App.Machining.calculating || App.Calibration.calculating
                                 || App.MachiningPreparation.preparing || statusBar.sceneLoading
    readonly property App.statusMessage status: {
      const preparation = App.MachiningPreparation
      if (preparation.machiningStatus) return {text: preparation.machiningStatus}
      if (preparation.calibrationRunning) {
        if (preparation.scanRunning && preparation.error) return {text: preparation.error, kind: App.Status.Error}
        const detected = preparation.calibrationDetected
        const count = preparation.calibrationTouchCount
        const progress = (preparation.scanRunning ? qsTr("Scan: %1 % · %2/%3 touches")
                                                  : qsTr("Calibration run: %1 % · %2/%3 touches"))
                         .arg(count > 0 ? Math.floor(100 * detected / count) : 0).arg(detected).arg(count)
        const interruption = preparation.interruptionStatus
        return {text: interruption.text ? progress + "\n" + interruption.text : progress, kind: interruption.kind}
      }
      if (root.measuring && App.Scene.refineSelectionError)
        return {text: App.Scene.refineSelectionError, kind: App.Status.Error}
      if (App.Machining.calculating || App.Calibration.calculating) return {text: qsTr("Calculating trajectory…")}
      if (preparation.preparing) return {text: qsTr("RSI Sampling…")}
      if (statusBar.sceneLoading) return {text: qsTr("Loading…")}
      if (modeTools.playbackActive && (root.measuring || root.chamferEditorOpen))
        return {text: qsTr("%1 · %2 · %3 / %4 s").arg(App.Playback.playing ? qsTr("Playing") : qsTr("Paused"))
                     .arg(App.Playback.phase).arg(App.Playback.elapsed.toFixed(2)).arg(App.Playback.duration.toFixed(2))}
      if (root.chamferEditorOpen) return machiningPanel.status
      if (refineEditor.active) return (refineEditor.item as RefineFramePanel)?.status ?? {text: ""}
      if (root.measuring) {
        const error = App.Calibration.error || preparation.error
        if (error) {
          const archive = root.combinedPathSelected ? preparation.lastCalibrationRecord : ""
          return {text: archive ? qsTr("%1 · Sampling record: %2").arg(error).arg(archive) : error, kind: App.Status.Error}
        }
        if (root.sphereScanEditor) return {text: qsTr("Sphere Scan · SPH25 · G1 + G2")}
        if (root.scanPathSelected) {
          const summary = preparation.sampledScanId === root.selectedSceneObject.objectId ? preparation.summary : ""
          const reason = preparation.scanStartStatus
          return {text: [root.selectedSceneObject.name, summary, reason.text].filter(Boolean).join(" · "), kind: reason.kind}
        }
        if (root.combinedPathSelected) {
          const record = preparation.lastCalibrationRecord
          const summary = record ? (preparation.calibrationPrepared ? qsTr("Live job prepared · %1").arg(preparation.summary)
                                                                    : qsTr("Archive only")) : qsTr("Ready for RSI Sampling.")
          const reason = preparation.calibrationAvailabilityStatus
          return {text: [root.selectedSceneObject.name, reason.text || summary,
                         record ? qsTr("Sampling record: %1").arg(record) : ""].filter(Boolean).join(" · "),
                  kind: reason.text ? reason.kind : App.Status.Info}
        }
        if (root.selectedRefineJob) return {text: root.selectedRefineJob.name}
        if (root.calibrationActive && !root.selectedObjectIds.length && !App.WorkspaceController.toolSelected
            && !App.WorkspaceController.edgeSelected) {
          const reason = App.Calibration.availabilityStatus
          return reason.text ? reason : {text: qsTr("Ready to generate the combined Calibration Path.")}
        }
        return {text: qsTr("Select a Refine Job or a generated path."), kind: App.Status.Guidance}
      }
      if (App.Machining.error)
        return {text: App.Machining.error, kind: App.Status.Error}
      let result
      if (preparation.error)
        result = {text: [preparation.error, preparation.chamferSample.text].filter(Boolean).join(" · "), kind: App.Status.Error}
      else if (preparation.chamferSample.text) result = preparation.chamferSample
      else if (preparation.summary) result = {text: preparation.summary}
      else {
        const reason = preparation.availabilityStatus
        result = reason.text ? reason : {text: qsTr("Ready for RSI Sampling.")}
      }
      return statusBar.rsi && statusBar.rsi.isConnected
             ? {text: result.text + "\n" + qsTr("Controller: %1").arg(statusBar.rsi.data.rsiState ?? "idle"), kind: result.kind ?? App.Status.Info}
             : result
    }
    readonly property string message: [App.WorkspaceController.edgeError, statusBar.status.text].filter(Boolean).join("\n")

    padding: Metrics.sp8
    implicitHeight: Metrics.h40

    background: Rectangle {
      color: Colors.background.dp01
      border.color: Colors.background.dp12
      border.width: Metrics.w1
    }

    contentItem: QxHField {
      spacing: Metrics.sp16
      fixedLabelWidth: true
      labelWidth: Metrics.w200
      color: Colors.foreground.medium
      labelText: root.measuring ? qsTr("Mode: Measuring / %1").arg(root.geometryActive ? qsTr("Geometry") : qsTr("Calibration"))
                                : qsTr("Mode: Machining")

      // Constant content, so its width never changes with the controller state.
      Row {
        Layout.alignment: Qt.AlignVCenter
        spacing: Metrics.sp6

        QxLed {
          anchors.verticalCenter: parent.verticalCenter
          diameter: Metrics.sz20
          isOn: true
          ledColor: statusBar.autExt ? "green" : "gray"
        }

        Text {
          anchors.verticalCenter: parent.verticalCenter
          text: qsTr("AUT EXT")
          color: Colors.foreground.medium
          font: Fonts.body
        }
      }

      Label {
        id: statusMessage

        Layout.fillWidth: true
        Layout.minimumWidth: 0
        // The message never widens the bar or squeezes the AUT EXT indicator.
        Layout.preferredWidth: 0
        // Constant room for the busy indicator, so an elided message never runs under it.
        leftPadding: busyIndicator.width + Metrics.sp6
        text: statusBar.message.replace(/[\r\n]+/g, " · ")
        textFormat: Text.PlainText
        horizontalAlignment: Text.AlignRight
        elide: Text.ElideRight
        color: App.WorkspaceController.edgeError || statusBar.status.kind === App.Status.Error ? Colors.maxColor
               : statusBar.status.kind === App.Status.Guidance ? Colors.minColor : Colors.foreground.medium
        font: Fonts.body
        Accessible.name: statusBar.message
        HoverHandler { id: statusHover }
        ToolTip.visible: statusMessage.truncated && statusHover.hovered
        ToolTip.text: statusBar.message

        // Inline before the right-aligned text; not part of the layout, so nothing moves.
        QxBusyIndicator {
          id: busyIndicator

          x: statusMessage.width - statusMessage.contentWidth - busyIndicator.width - Metrics.sp6
          anchors.verticalCenter: statusMessage.verticalCenter
          diameter: Metrics.sz20
          running: statusBar.busy
        }
      }
    }
  }

  header: ModeToolBar {
    id: modeTools

    placementAvailable: !App.Calibration.calculating && !App.Playback.active && !App.MachiningPreparation.preparing
                        && !App.MachiningPreparation.calibrationRunning && !App.MachiningPreparation.scanRunning
                        && !calibrationResultWindow.visible && !scanResultWindow.visible
    onLocateRequested: gauge => root.openLocate(gauge ? "EG22" : "SPH25")
    onLocateWorkpieceRequested: root.openLocate("Workpiece")
    mode: root.workflowMode
    submode: root.measurementSubmode
    planeImportAvailable: root.geometryImportAvailable
    cylinderImportAvailable: root.geometryImportAvailable
    playbackAvailable: !root.locateModel && !App.MachiningPreparation.calibrationRunning
                       && (root.measuring ? App.Calibration.canPlay : !App.MachiningPreparation.preparing && App.Machining.canPlay)
    playing: modeTools.playbackActive && App.Playback.playing
    playbackActive: root.measuring ? App.Calibration.ownsPlayback : App.Machining.ownsPlayback
    preparationAvailable: !root.locateModel && !root.chamferEditorOpen
                          && (root.scanPathSelected ? App.MachiningPreparation.canPrepareScan
                              : root.measuring ? root.combinedPathSelected && App.MachiningPreparation.canPrepareCalibration
                              : App.MachiningPreparation.canPrepare)
    samplingReason: root.locateModel ? qsTr("Close the placement editor before sampling.")
                    : root.scanPathSelected ? App.MachiningPreparation.scanSamplingReason
                    : root.measuring && !root.combinedPathSelected ? qsTr("Select a generated probe path.")
                    : root.combinedPathSelected ? App.MachiningPreparation.calibrationUnavailableReason
                    : App.MachiningPreparation.unavailableReason
    preparing: App.MachiningPreparation.preparing
    // A live calibration run requires the RSI socket.
    calibrationStartAvailable: !root.locateModel && App.MachiningPreparation.canStartCalibration
                               && !!statusBar.rsi && statusBar.rsi.isConnected
    onCalibrationStartRequested: App.MachiningPreparation.startCalibration()
    machiningStartAvailable: !root.locateModel && !root.chamferEditorOpen && !App.MachiningPreparation.machiningStartReason
    scanAvailable: !root.locateModel && App.MachiningPreparation.canStartScan
    onScanRequested: App.MachiningPreparation.startScan()
    onMachiningRequested: {
      const preparation = App.MachiningPreparation
      if (preparation.canRecoverMachining) preparation.recoverMachining()
      else if (preparation.machiningRunning) preparation.stopMachining()
      else if (preparation.machiningArchiveFailed) preparation.retryMachiningArchive()
      else preparation.startMachining()
    }
    calibrationResumeAvailable: root.measuring
                                && App.MachiningPreparation.canResumeCalibration
                                && !!statusBar.rsi && statusBar.rsi.isConnected
    onCalibrationResumeRequested: App.MachiningPreparation.resumeCalibration()
    onPreparationRequested: {
      if (root.scanPathSelected) App.Calibration.prepareScan()
      else if (root.combinedPathSelected) App.MachiningPreparation.prepareCalibration()
      else if (!root.measuring) App.MachiningPreparation.prepare()
    }
    onPauseRequested: App.Playback.pause()
    onDryRunRequested: {
      if (root.measuring) App.Calibration.dryRun()
      else App.Machining.dryRun()
    }
    onStopRequested: App.Playback.stop()
    generationAvailable: root.measuring ? !root.locateModel && !App.MachiningPreparation.calibrationRunning
                         && !calibrationResultWindow.visible && !scanResultWindow.visible && (root.selectedRefineJob
                         ? !App.Calibration.calculating && !App.Playback.active : App.Calibration.canGenerate)
                         : !App.MachiningPreparation.preparing && !App.Playback.active && !App.Machining.calculating
                         && (App.Machining.inputId !== 0 || App.WorkspaceController.edgeSelected)
    generationReason: root.locateModel ? qsTr("Close the placement editor before generating a path.")
                      : App.Scene.refineSelectionError || (root.selectedRefineJob
                        ? qsTr("Finish the current calculation, playback or probe run and close its result.") : root.calibrationActive
                        ? App.Calibration.unavailableReason : qsTr("Select a compatible Refine Job."))
    onSphereScanRequested: root.openScan(App.Calibration.sphereScanTarget)
    onToolSetupRequested: root.openToolSetup()
    onRefineFrameRequested: {
      root.closeLocate()
      root.closeScan()
      refineEditor.active = true
    }
    onGenerationRequested: {
      if (root.measuring) {
        if (root.selectedRefineJob) root.openScan(root.selectedRefineJob)
        else if (App.Calibration.canGenerate) root.openScan(null)
        return
      }
      root.toolSetupOpen = false
      if (!root.chamferEditorOpen) {
        if (!App.Machining.openEditor()) return
        machiningPanel.beginEditing()
      }
      root.chamferEditorOpen = true
      machiningPanel.focusEditor()
    }
    intersectionAvailable: root.intersectionAvailable
    onIntersectionRequested: App.WorkspaceController.intersectSelected()
    onPlaneImportRequested: { root.closeLocate(); planeFileDialog.open() }
    onCylinderImportRequested: { root.closeLocate(); cylinderFileDialog.open() }
  }

  SplitView {
    id: workspace

    anchors.fill: parent
    anchors.margins: Metrics.sp4
    orientation: Qt.Horizontal

    handle: Rectangle {
      implicitWidth: Metrics.sp4
      color: SplitHandle.pressed ? Colors.primary.base
             : SplitHandle.hovered ? Colors.background.dp12
             : Colors.background.dp00
    }

    ColumnLayout {
      SplitView.preferredWidth: 265
      SplitView.minimumWidth: Math.max(200, workflowPanel.implicitWidth)

      spacing: Metrics.sp4

      WorkflowPanel {
        id: workflowPanel

        Layout.fillWidth: true
        Layout.preferredHeight: Math.max(194, implicitHeight)

        mode: root.workflowMode
        submode: root.measurementSubmode
        measuringEnabled: !App.MachiningPreparation.machiningActive
        onModeRequested: mode => App.WorkspaceController.mode = mode
        onSubmodeRequested: submode => App.WorkspaceController.submode = submode
      }

      ScenePanel {
        Layout.fillWidth: true
        Layout.fillHeight: true

        sceneModel: root.sceneModel
        selectedObjectIds: root.selectedObjectIds
        calibration: root.calibrationActive
        preciseScanning: root.measuring
        onSelectionRequested: (objectId, additive) => App.WorkspaceController.selectObject(objectId, additive)
        onVisibilityRequested: (object, visible) => root.sceneModel.setObjectVisible(object, visible)
        onRenameRequested: (object, name) => root.sceneModel.renameObject(object, name)
      }
    }

    RobotViewport {
      id: viewport
      SplitView.fillWidth: true
      SplitView.minimumWidth: 400
    }

    Item {
      // 350 px keeps a fitted sphere center such as [1054.1403; -331.9692; 454.2727] on one line.
      SplitView.preferredWidth: 350
      SplitView.minimumWidth: 280
      SplitView.maximumWidth: 350
      Loader {
        id: refineEditor
        anchors.fill: parent
        active: false
        visible: active
        focus: active
        sourceComponent: RefineFramePanel {
          onCancelRequested: refineEditor.active = false
        }
      }
      Loader {
        anchors.fill: parent
        sourceComponent: root.locateModel === "Workpiece" ? workpieceEditor : root.locateModel === "EG22" ? gaugeEditor : root.locateModel === "SPH25" ? sphereEditor : null
        Component {
          id: workpieceEditor
          LocateSpherePanel {
            workpiece: true
            targetId: root.selectedSceneObject?.objectId ?? 0
            onClosed: root.closeLocate()
          }
        }
        Component { id: gaugeEditor; LocateSpherePanel { gauge: true; onClosed: root.closeLocate() } }
        Component { id: sphereEditor; LocateSpherePanel { gauge: false; onClosed: root.closeLocate() } }
      }
      PropertiesPanel {
        anchors.fill: parent
        visible: !root.locateModel && !root.chamferEditorOpen && !root.toolSetupOpen && !refineEditor.active && !scanEditor.active
        selectionCount: root.selectedObjectIds.length
        selectedObject: root.selectedSceneObject
        edgeRows: App.WorkspaceController.edgeProperties
        calibrationActive: root.calibrationActive
        showPoints: root.selectedSceneObject ? root.selectedSceneObject.showPoints : false
        showNormals: root.selectedSceneObject ? root.selectedSceneObject.showNormals : false
        calibrationRows: App.Calibration.lastCalibrationRows
        onPointsToggled: checked => {
          if (root.selectedSceneObject)
            root.sceneModel.setObjectDiagnosticOverlays(root.selectedSceneObject, checked, root.selectedSceneObject.showNormals)
        }
        onNormalsToggled: checked => {
          if (root.selectedSceneObject)
            root.sceneModel.setObjectDiagnosticOverlays(root.selectedSceneObject, root.selectedSceneObject.showPoints, checked)
        }
        onRenameRequested: (object, name) => root.sceneModel.renameObject(object, name)
        onVisibilityRequested: (object, visible) => root.sceneModel.setObjectVisible(object, visible)
        onSphereDisplayRequested: (object, ballCenter, compensated) =>
            root.sceneModel.setSphereDisplay(object, ballCenter, compensated)
      }
      Loader {
        id: scanEditor
        anchors.fill: parent
        active: root.combinedEditor || !!root.scanJob
        sourceComponent: ScanPathPanel {
          combinedPreset: root.combinedEditor
          spherePreset: root.sphereScanEditor
          jobName: combinedPreset ? "SPH25 + EG22" : spherePreset ? "SPH25" : root.scanJob?.name ?? ""
          enabled: !App.Calibration.calculating
          generationAvailable: spherePreset ? modeTools.placementAvailable : modeTools.generationAvailable
          onGenerateRequested: (group, searchFeed) => {
            if (combinedPreset) App.Calibration.generate(searchFeed)
            else App.Calibration.generateScan(root.scanJob.objectId, group, searchFeed)
          }
          onCancelRequested: root.closeScan()
        }
      }
      EndEffectorPanel {
        anchors.fill: parent
        visible: root.toolSetupOpen && !refineEditor.active
        onCloseRequested: root.closeToolSetup()
        measuring: root.measuring
        measuringName: App.EndEffectors.measuringName
        ballDiameter: App.EndEffectors.rubyBallDiameter
        stylusLength: App.EndEffectors.stylusLength
        colletPose: App.EndEffectors.spindleColletPose
        tcp: measuring ? App.EndEffectors.measuringTcp : App.EndEffectors.spindleTcpInCollet
        tcpVisible: !measuring && Viewport3D.OccController.showSpindleTcp
        colletVisible: !measuring && Viewport3D.OccController.showSpindleCollet
        onMeasuringTcpRequested: values => App.EndEffectors.applyMeasuringTcp(values)
        onTcpVisibilityRequested: visible => Viewport3D.OccController.showSpindleTcp = visible
        onColletVisibilityRequested: visible => Viewport3D.OccController.showSpindleCollet = visible
        onPosesRequested: (colletValues, tcpValues) => {
          if (App.EndEffectors.applySpindlePoses(colletValues, tcpValues))
            Viewport3D.OccController.showSpindleTcp = true
          else
            sceneError.showMessage(qsTr("Spindle settings"), App.EndEffectors.spindleSettingsError())
        }
      }
      MachiningPanel {
        id: machiningPanel
        anchors.fill: parent
        visible: root.chamferEditorOpen
        coordinator: App.Machining
        inputName: root.selectedSceneObject ? root.selectedSceneObject.name : ""
        savedPath: root.selectedSceneObject && root.selectedSceneObject.kind === App.SceneObject.MachiningPath
                   ? root.selectedSceneObject.geometry as App.MachiningPath : null
        onGenerateRequested: App.Machining.generate()
        onCancelRequested: root.chamferEditorOpen = false
      }
    }
  }
}
