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
  onLocateModelChanged: if (!locateModel && locateApplyFailed) reportApply("", false)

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
    function onEdgeErrorChanged() { statusBar.reportError("edge", App.WorkspaceController.edgeError) }
    function onMeasuringWorkspaceChanged() {
      root.closeScan()
      refineEditor.active = false
      root.toolSetupOpen = false
      root.locateModel = ""
    }
    function onSelectionDetailsChanged() {
      if (!App.WorkspaceController.edgeSelected) return
      refineEditor.active = false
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
  property App.SceneObject planarOwner: null
  property string applyError: ""
  property bool locateApplyFailed: false

  function reportApply(error: string, fromLocate: bool) {
    root.applyError = error
    root.locateApplyFailed = fromLocate && !!error
    statusBar.reportError("apply", error)
  }

  function openPlanar(owner: App.SceneObject) {
    if (!owner || !Viewport3D.OccController.workpieceModelRevision(owner.objectId)) {
      root.reportApply(owner ? qsTr("Workpiece CAD is unavailable.") : qsTr("Locate the workpiece first."), false)
      return
    }
    refineEditor.active = false
    root.closeLocate()
    root.closeScan()
    root.toolSetupOpen = false
    root.reportApply("", false)
    root.planarOwner = owner
    root.sceneModel.setObjectVisible(owner, true)
    App.WorkspaceController.selectObject(owner.objectId, false)
    refineEditor.active = true
  }
  readonly property bool scanPathSelected: root.measuring && root.selectedSceneObject?.kind === App.SceneObject.ScanPath
  readonly property bool combinedPathSelected: root.calibrationActive && root.selectedSceneObject?.kind === App.SceneObject.CalibrationPath
  property App.SceneObject scanJob: null
  property bool combinedEditor: false
  readonly property bool sphereScanEditor: root.scanJob?.kind === App.SceneObject.Sphere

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
    if (root.selectedSceneObject !== root.planarOwner) refineEditor.active = false
    root.reportApply("", false)
    if (root.sphereScanEditor) root.scanJob = null
    root.toolSetupOpen = false
  }

  Connections {
    target: App.Machining
    function onErrorChanged() { statusBar.reportError("machining", App.Machining.error) }
    function onInputChanged() { root.chamferEditorOpen = false }
  }
  Component.onCompleted: {
    App.WorkspaceController.reset()
    if (calibrationFailedDialog.archive) calibrationFailedDialog.open()
    else if (calibrationResultWindow.rows.length) calibrationResultWindow.present()
    else root.presentScanResult()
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
    function onErrorChanged() { statusBar.reportError("calibration", App.Calibration.error) }
    function onWorkpieceLocated(objectId) {
      App.WorkspaceController.selectObject(objectId, false)
    }
    function onCombinedGenerated() { root.closeScan() }
    function onScanGenerated(objectId) {
      root.closeScan()
      refineEditor.active = false
    }
    function onSettingsErrorChanged() {
      if (App.Calibration.settingsError.length > 0) settingsErrorDialog.open()
    }
    function onPlanarNotice(notice) { archiveNotice.enqueue(notice) }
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
    rows: App.Calibration.reviewRows
    error: App.Calibration.settingsError || App.MachiningPreparation.calibrationRunError
    onDismissed: App.Calibration.discardCalibrationResult()
    onReassignRequested: if (App.Calibration.reassignPrimaryCentres()) close()
  }

  function presentScanResult() {
    const delta = App.MachiningPreparation.scanDisplacement.slice()
    if (!delta.length) return
    scanResultWindow.fitted = delta.length === 3 ? App.MachiningPreparation.scanFittedCentre.slice()
                                                : App.MachiningPreparation.scanFittedFrame.slice()
    scanResultWindow.displacement = delta
    scanResultWindow.targetName = App.MachiningPreparation.scanTargetName
    scanResultWindow.present()
  }

  CalibrationResultWindow {
    id: scanResultWindow
    transientParent: root
    scan: true
    error: App.MachiningPreparation.error
    onDismissed: App.MachiningPreparation.discardScanResult()
    onReassignRequested: if (App.MachiningPreparation.reassignScan()) close()
  }

  Connections {
    target: App.MachiningPreparation
    function onErrorChanged() { statusBar.reportError("preparation", App.MachiningPreparation.error) }
    function onMachiningArchiveChanged() {
      archiveNotice.enqueue(App.MachiningPreparation.machiningArchive)
    }
    function onScanResultChanged() {
      if (App.MachiningPreparation.scanArchiveFailed) calibrationFailedDialog.open()
      else root.presentScanResult()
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
    function onSceneError(message) {
      sceneError.showMessage(qsTr("Scene"), message)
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
    modality: Qt.ApplicationModal
    flags: Qt.Tool
    color: Colors.background.dp00
    width: minimumWidth
    height: minimumHeight
    minimumWidth: networkSettings.implicitWidth + 2 * Metrics.sp20
    minimumHeight: networkSettings.implicitHeight + 2 * Metrics.sp20
    maximumWidth: minimumWidth
    maximumHeight: minimumHeight

    Network {
      id: networkSettings

      anchors.fill: parent
      anchors.margins: Metrics.sp20
    }
  }


  component FooterMessage: Label {
    required property string message
    Layout.fillWidth: true
    Layout.minimumWidth: 0
    Layout.preferredWidth: 0
    text: message.replace(/[\r\n]+/g, " · ")
    textFormat: Text.PlainText
    elide: Text.ElideRight
    font: Fonts.body
    Accessible.name: message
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
    // Include diagnostics already present when Main is created. Only reports change the order.
    property list<string> errorOrder: ["preparation", "machining", "calibration", "edge", "apply"]
    function reportError(source: string, reason: string) {
      if (reason) errorOrder = [source, ...errorOrder.filter(other => other !== source)]
    }

    readonly property App.statusMessage status: {
      const preparation = App.MachiningPreparation
      if (preparation.machiningStatus) return {text: preparation.machiningStatus}
      if (preparation.calibrationRunning) {
        const detected = preparation.calibrationDetected
        const count = preparation.calibrationTouchCount
        const progress = (preparation.scanRunning ? qsTr("Scan: %1 % · %2/%3 touches")
                                                  : qsTr("Calibration run: %1 % · %2/%3 touches"))
                         .arg(count > 0 ? Math.floor(100 * detected / count) : 0).arg(detected).arg(count)
        const interruption = preparation.interruptionStatus
        return {text: [preparation.error, interruption.text || preparation.calibrationRunError, progress].filter(Boolean).join("\n"),
                kind: preparation.error || preparation.calibrationRunError ? App.Status.Error : interruption.kind}
      }
      if (App.Machining.calculating || App.Calibration.calculating) return {text: qsTr("Calculating trajectory…")}
      if (preparation.preparing) return {text: qsTr("RSI Sampling…")}
      const errors = {preparation: preparation.error, machining: App.Machining.error,
                      calibration: App.Calibration.error, edge: App.WorkspaceController.edgeError, apply: root.applyError}
      const error = statusBar.errorOrder.map(source => errors[source])
                    .filter((text, index, messages) => text && messages.indexOf(text) === index).join("\n")
      if (error) return {text: error, kind: App.Status.Error}
      if (statusBar.sceneLoading) return {text: qsTr("Loading…")}
      if (App.Playback.active && (root.measuring || root.chamferEditorOpen))
        return {text: qsTr("%1 · %2 · %3 / %4 s").arg(App.Playback.playing ? qsTr("Playing") : qsTr("Paused"))
                     .arg(App.Playback.phase).arg(App.Playback.elapsed.toFixed(2)).arg(App.Playback.duration.toFixed(2))}
      if (root.chamferEditorOpen) return machiningPanel.status
      if (refineEditor.active) return (refineEditor.item as RefineFramePanel)?.status ?? {text: ""}
      if (root.measuring) {
        if (root.sphereScanEditor) return {text: qsTr("Sphere Scan · SPH25 · G1 + G2")}
        if (root.scanPathSelected || root.combinedPathSelected) {
          const reason = preparation.selectedJobId ? preparation.startStatus : preparation.samplingStatus
          return {text: [preparation.selectedJobId ? preparation.summary : root.selectedSceneObject.name,
                         reason.text || (preparation.selectedJobId ? "" : qsTr("Ready for RSI Sampling."))].filter(Boolean).join(" · "),
                  kind: reason.kind}
        }
        if (root.calibrationActive && !root.selectedObjectIds.length && !App.WorkspaceController.toolSelected
            && !App.WorkspaceController.edgeSelected) {
          const reason = App.Calibration.availabilityStatus
          return reason.text ? reason : {text: qsTr("Ready to generate the combined Calibration Path.")}
        }
        return {text: qsTr("Create a Scan or select a generated path."), kind: App.Status.Guidance}
      }
      let result
      if (preparation.selectedJobId) result = {text: preparation.summary}
      else {
        const reason = preparation.samplingStatus
        result = reason.text ? reason : {text: qsTr("Ready for RSI Sampling.")}
      }
      return statusBar.rsi && statusBar.rsi.isConnected
             ? {text: result.text + "\n" + qsTr("Controller: %1").arg(statusBar.rsi.data.rsiState ?? "idle"), kind: result.kind ?? App.Status.Info}
             : result
    }
    readonly property string message: [statusBar.status.text,
      !App.MachiningPreparation.selectedJobId && !App.MachiningPreparation.calibrationRunning && App.MachiningPreparation.summary
      ? qsTr("Prepared: %1").arg(App.MachiningPreparation.summary) : ""].filter(Boolean).join("\n")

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

      FooterMessage {
        id: statusMessage
        message: statusBar.message
        // Constant room for the busy indicator, so an elided message never runs under it.
        leftPadding: busyIndicator.width + Metrics.sp6
        horizontalAlignment: Text.AlignRight
        color: statusBar.status.kind === App.Status.Error ? Colors.maxColor
               : statusBar.status.kind === App.Status.Guidance ? Colors.minColor : Colors.foreground.medium

        // Inline before the right-aligned text; not part of the layout, so nothing moves.
        QxBusyIndicator {
          id: busyIndicator

          x: statusMessage.width - statusMessage.contentWidth - busyIndicator.width - Metrics.sp6
          anchors.verticalCenter: statusMessage.verticalCenter
          diameter: Metrics.sz20
          running: statusBar.busy
        }
      }

      FooterMessage {
        id: archiveNotice
        property App.statusMessage notice: App.MachiningPreparation.machiningArchive
        readonly property var waiting: []
        message: notice.text
        visible: message.length > 0
        color: notice.kind === App.Status.Error ? Colors.maxColor : Colors.foreground.medium

        function enqueue(result) {
          waiting.push({text: result.text, kind: result.kind})
          if (!archiveDwell.running) showNext()
        }
        function showNext() {
          if (!waiting.length) return
          notice = waiting.shift()
          archiveDwell.restart()
        }
        Timer {
          id: archiveDwell
          interval: 5000
          onTriggered: archiveNotice.showNext()
        }
      }
    }
  }

  ModeToolBar {
    id: modeTools

    anchors.top: parent.top
    anchors.left: workspace.left
    anchors.right: workspace.right

    placementAvailable: !App.Calibration.calculating && !App.Playback.active && !App.MachiningPreparation.preparing
                        && !App.MachiningPreparation.calibrationRunning && !App.MachiningPreparation.scanRunning
                        && !calibrationResultWindow.visible && !scanResultWindow.visible
    onLocateRequested: gauge => root.openLocate(gauge ? "EG22" : "SPH25")
    onLocateWorkpieceRequested: root.openLocate("Workpiece")
    mode: root.workflowMode
    submode: root.measurementSubmode
    planeImportAvailable: root.geometryImportAvailable
    cylinderImportAvailable: root.geometryImportAvailable
    placementOpen: !!root.locateModel
    editorBlocksPreparation: !!root.locateModel || root.chamferEditorOpen
    generationAvailable: root.measuring ? !root.locateModel && !App.MachiningPreparation.calibrationRunning
                         && !calibrationResultWindow.visible && !scanResultWindow.visible && App.Calibration.canGenerate
                         : !App.MachiningPreparation.preparing && !App.Playback.active && !App.Machining.calculating
                         && App.Machining.hasGenerationInput
    onSphereScanRequested: root.openScan(App.Calibration.sphereScanTarget)
    onToolSetupRequested: root.openToolSetup()
    onRefineFrameRequested: root.openPlanar(App.Scene.objects.find(object =>
        object.kind === (root.calibrationActive ? App.SceneObject.EndGauge : App.SceneObject.Workpiece)) ?? null)
    onGenerationRequested: {
      if (root.measuring) {
        if (App.Calibration.canGenerate) root.openScan(null)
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

    anchors.top: modeTools.bottom
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.bottom: parent.bottom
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
        enabled: !App.MachiningPreparation.calibrationRunning
        measuringEnabled: enabled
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
        onEditPlanarRequested: target => root.openPlanar(App.Scene.findObject(target))
        onSelectionRequested: (objectId, additive) => {
          refineEditor.active = false
          App.WorkspaceController.selectObject(objectId, additive)
        }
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
        onActiveChanged: if (!active) Viewport3D.OccController.setRefineTarget(0)
        anchors.fill: parent
        active: false
        visible: active
        focus: active
        sourceComponent: RefineFramePanel {
          workpiece: root.planarOwner
          onCancelRequested: refineEditor.active = false
        }
      }
      Loader {
        anchors.fill: parent
        active: !!root.locateModel
        sourceComponent: LocateSpherePanel {
          workpiece: root.locateModel === "Workpiece"
          gauge: root.locateModel === "EG22"
          targetId: root.selectedSceneObject?.objectId ?? 0
          onApplyFailed: reason => root.reportApply(reason, true)
          onClosed: root.closeLocate()
        }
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
          enabled: combinedPreset || spherePreset || !App.Calibration.calculating
          generationAvailable: !App.Calibration.calculating && (spherePreset ? modeTools.placementAvailable : modeTools.generationAvailable)
          onGenerateRequested: searchFeed => {
            if (combinedPreset) App.Calibration.generate(searchFeed)
            else App.Calibration.generateScan(root.scanJob.objectId, {searchFeedMmS: searchFeed})
          }
          onCancelRequested: root.closeScan()
        }
      }
      EndEffectorPanel {
        anchors.fill: parent
        applyAvailable: !App.MachiningPreparation.calibrationRunning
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
        onMeasuringTcpRequested: values => root.reportApply(App.EndEffectors.applyMeasuringTcp(values), false)
        onTcpVisibilityRequested: visible => Viewport3D.OccController.showSpindleTcp = visible
        onColletVisibilityRequested: visible => Viewport3D.OccController.showSpindleCollet = visible
        onPosesRequested: (colletValues, tcpValues) => {
          root.reportApply(App.EndEffectors.applySpindlePoses(colletValues, tcpValues), false)
          if (!root.applyError) Viewport3D.OccController.showSpindleTcp = true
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
