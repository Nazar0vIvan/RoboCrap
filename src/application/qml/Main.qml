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
    if (root.locateModel === "EG22" || root.locateModel === "Workpiece") App.Measuring.cancelThreePlanePlacement()
    else if (root.locateModel === "SPH25") App.Measuring.cancelSpherePlacement()
    root.locateModel = ""
  }


  function openLocate(model: string) {
    if (root.locateModel === model) return
    root.closeLocate()
    root.toolSetupOpen = false
    root.closeProbePathEditor()
    planarScanEditor.active = false
    root.locateModel = model
  }

  function openToolSetup() {
    root.closeLocate()
    root.closeProbePathEditor()
    planarScanEditor.active = false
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
      root.closeProbePathEditor()
      planarScanEditor.active = false
      root.toolSetupOpen = false
      root.locateModel = ""
    }
    function onSelectionDetailsChanged() {
      if (!App.WorkspaceController.edgeSelected) return
      planarScanEditor.active = false
      if (root.locateModel) root.closeLocate()
      root.toolSetupOpen = false
      root.closeProbePathEditor()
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
    if (!owner || !Viewport3D.OccController.cadModelSha256(owner.objectId)) {
      root.reportApply(owner ? qsTr("Object CAD is unavailable.") : qsTr("Locate the object first."), false)
      return
    }
    planarScanEditor.active = false
    root.closeLocate()
    root.closeProbePathEditor()
    root.toolSetupOpen = false
    root.reportApply("", false)
    root.planarOwner = owner
    root.sceneModel.setObjectVisible(owner, true)
    App.WorkspaceController.selectObject(owner.objectId, false)
    planarScanEditor.active = true
  }
  readonly property bool scanPathSelected: root.measuring && root.selectedSceneObject?.kind === App.SceneObject.ScanPath
  readonly property bool combinedPathSelected: root.calibrationActive && root.selectedSceneObject?.kind === App.SceneObject.CalibrationPath
  property App.SceneObject sphereScanTarget: null
  property bool combinedEditor: false
  readonly property bool sphereScanEditor: root.sphereScanTarget?.kind === App.SceneObject.Sphere

  function closeProbePathEditor() {
    root.combinedEditor = false
    root.sphereScanTarget = null
  }

  function openProbePathEditor(source: App.SceneObject) {
    root.closeLocate()
    root.toolSetupOpen = false
    planarScanEditor.active = false
    root.sphereScanTarget = source
    root.combinedEditor = !source
  }

  TapHandler {
    parent: root.contentItem.Window.contentItem
    enabled: !!(planarScanEditor.item as PlanarScanPanel)?.pickingPoints
    onPressedChanged: if (pressed) (planarScanEditor.item as PlanarScanPanel).outsidePointField(point.scenePosition)
  }

  Shortcut {
    sequence: "Esc"
    autoRepeat: false
    enabled: !planarScanEditor.active && (root.selectedObjectIds.length > 0 || App.WorkspaceController.edgeSelected
             || App.WorkspaceController.toolSelected || App.WorkspaceController.edgeError.length > 0)
             && !((root.activeFocusItem instanceof TextInput || root.activeFocusItem instanceof TextEdit)
                  && !root.activeFocusItem.readOnly)
    onActivated: App.WorkspaceController.selectObject(0, false)
  }

  Shortcut {
    sequence: "Del"
    context: Qt.WindowShortcut
    autoRepeat: false
    enabled: !planarScanEditor.activeFocus && !(planarScanEditor.item as PlanarScanPanel)?.pickingPoints
             && root.selectedObjectIds.length > 0
             && !(root.activeFocusItem instanceof TextInput)
             && !(root.activeFocusItem instanceof TextEdit)
    onActivated: App.WorkspaceController.deleteSelected()
  }

  onSelectedObjectIdsChanged: {
    if (root.locateModel) root.closeLocate()
    if (root.combinedEditor && root.selectedObjectIds.length && !root.combinedPathSelected) root.closeProbePathEditor()
  }
  onSelectedSceneObjectChanged: {
    if (root.selectedSceneObject !== root.planarOwner) planarScanEditor.active = false
    root.reportApply("", false)
    if (root.sphereScanEditor) root.sphereScanTarget = null
    root.toolSetupOpen = false
  }

  Connections {
    target: App.Machining
    function onErrorChanged() { statusBar.reportError("machining", App.Machining.error) }
    function onInputChanged() { root.chamferEditorOpen = false }
  }
  Component.onCompleted: {
    App.WorkspaceController.reset()
    if (measurementFailureDialog.archive) measurementFailureDialog.open()
    else if (calibrationResultWindow.rows.length) calibrationResultWindow.present()
    else root.presentScanResult()
  }

  // Native dialog: a separate window, so it neither hides behind the viewport nor moves the layout.
  Dialogs.MessageDialog {
    id: calibrationReviewErrorDialog
    title: qsTr("Calibration result")
    text: App.Measuring.calibrationReviewError
    buttons: Dialogs.MessageDialog.Ok
  }

  Connections {
    target: App.Measuring
    function onErrorChanged() { statusBar.reportError("calibration", App.Measuring.error) }
    function onWorkpieceLocated(objectId) {
      App.WorkspaceController.selectObject(objectId, false)
    }
    function onGeneratedCombinedPathSelected() { root.closeProbePathEditor() }
    function onGeneratedScanPathSelected(objectId) {
      root.closeProbePathEditor()
      planarScanEditor.active = false
    }
    function onCalibrationReviewErrorChanged() {
      if (App.Measuring.calibrationReviewError.length > 0) calibrationReviewErrorDialog.open()
    }
    function onPlanarNotice(notice) { footerNotice.enqueue(notice) }
  }

  App.SurfaceImporter {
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
    onAccepted: surfaceImporter.loadPlane(planeFileDialog.selectedFile, root.sceneModel)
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
    id: measurementFailureDialog
    readonly property bool scanArchive: App.JobController.scanArchiveFailed
    readonly property string calibrationArchiveError: App.JobController.calibrationArchiveError
    readonly property bool archive: scanArchive || calibrationArchiveError.length > 0
    property string runError: ""
    title: scanArchive ? qsTr("Scan archive failed") : archive ? qsTr("Calibration archive failed") : qsTr("Calibration failed")
    text: scanArchive ? App.JobController.error : calibrationArchiveError || runError
    buttons: archive ? Dialogs.MessageDialog.Retry | Dialogs.MessageDialog.Cancel : Dialogs.MessageDialog.Ok
    onButtonClicked: function(button, role) {
      if (button !== Dialogs.MessageDialog.Retry) return
      if (scanArchive) App.JobController.retryScanArchive()
      else if (archive) App.JobController.retryCalibrationArchive()
    }
    onRejected: {
      if (scanArchive) App.JobController.discardScanResult()
      else if (archive) App.JobController.discardCalibrationArchive()
    }
  }

  MeasurementResultWindow {
    id: calibrationResultWindow
    transientParent: root
    scan: false
    rows: App.Measuring.reviewRows
    error: App.Measuring.calibrationReviewError || App.JobController.attemptError
    onDismissed: App.Measuring.discardCalibrationResult()
    onReassignRequested: if (App.Measuring.reassignCombinedCalibration()) close()
  }

  function presentScanResult() {
    const delta = App.JobController.scanDisplacement.slice()
    if (!delta.length) return
    scanResultWindow.fitted = delta.length === 3 ? App.JobController.scanFittedCentre.slice()
                                                : App.JobController.scanFittedFrame.slice()
    scanResultWindow.displacement = delta
    scanResultWindow.targetName = App.JobController.scanTargetName
    scanResultWindow.present()
  }

  MeasurementResultWindow {
    id: scanResultWindow
    transientParent: root
    scan: true
    error: App.JobController.error
    onDismissed: App.JobController.discardScanResult()
    onReassignRequested: if (App.JobController.reassignScan()) close()
  }

  Connections {
    target: App.JobController
    function onErrorChanged() { statusBar.reportError("preparation", App.JobController.error) }
    function onMachiningArchiveChanged() {
      footerNotice.enqueue(App.JobController.machiningArchive)
    }
    function onScanResultChanged() {
      if (App.JobController.scanArchiveFailed) measurementFailureDialog.open()
      else root.presentScanResult()
    }
    function onCalibrationArchiveErrorChanged() {
      if (App.JobController.calibrationArchiveError.length > 0) measurementFailureDialog.open()
    }
    function onCalibrationOutcomeReady(error) {
      if (error.length === 0) calibrationResultWindow.present()
      else {
        measurementFailureDialog.runError = error
        measurementFailureDialog.open()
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
      title: qsTr("AS332T-A")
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
      title: qsTr("SI-660-60")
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
    Layout.preferredHeight: Metrics.h24
    text: message.replace(/[\r\n]+/g, " · ")
    textFormat: Text.PlainText
    verticalAlignment: Text.AlignVCenter
    clip: true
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
    readonly property bool busy: App.Machining.calculating || App.Measuring.calculating
                                 || App.JobController.preparing || statusBar.sceneLoading
    // Include diagnostics already present when Main is created. Only reports change the order.
    property list<string> errorOrder: ["preparation", "machining", "calibration", "edge", "apply"]
    function reportError(source: string, reason: string) {
      if (reason) errorOrder = [source, ...errorOrder.filter(other => other !== source)]
    }

    readonly property App.statusMessage status: {
      const preparation = App.JobController
      if (preparation.machiningStatus) return {text: preparation.machiningStatus}
      if (preparation.attemptActive) {
        const detected = preparation.detectedTouchCount
        const count = preparation.plannedTouchCount
        const progress = (preparation.scanRunning ? qsTr("Scan: %1 % · %2/%3 touches")
                                                  : qsTr("Calibration run: %1 % · %2/%3 touches"))
                         .arg(count > 0 ? Math.floor(100 * detected / count) : 0).arg(detected).arg(count)
        const interruption = preparation.interruptionStatus
        return {text: [preparation.error, interruption.text || preparation.attemptError, progress].filter(Boolean).join("\n"),
                kind: preparation.error || preparation.attemptError ? App.Status.Error : interruption.kind}
      }
      if (App.Machining.calculating || App.Measuring.calculating) return {text: qsTr("Calculating trajectory")}
      if (preparation.preparing) return {text: qsTr("RSI Sampling")}
      const errors = {preparation: preparation.error, machining: App.Machining.error,
                      calibration: App.Measuring.error, edge: App.WorkspaceController.edgeError, apply: root.applyError}
      const error = statusBar.errorOrder.map(source => errors[source])
                    .filter((text, index, messages) => text && messages.indexOf(text) === index).join("\n")
      if (error) return {text: error, kind: App.Status.Error}
      if (statusBar.sceneLoading) return {text: qsTr("Loading")}
      if (App.Playback.active && (root.measuring || root.chamferEditorOpen))
        return {text: qsTr("%1 · %2 · %3 / %4 s").arg(App.Playback.playing ? qsTr("Playing") : qsTr("Paused"))
                     .arg(App.Playback.phase).arg(App.Playback.elapsed.toFixed(2)).arg(App.Playback.duration.toFixed(2))}
      if (root.chamferEditorOpen) return machiningPanel.status
      if (planarScanEditor.active) return (planarScanEditor.item as PlanarScanPanel)?.status ?? {text: ""}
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
          const reason = App.Measuring.availabilityStatus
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
      !App.JobController.selectedJobId && !App.JobController.attemptActive && App.JobController.summary
      ? qsTr("Prepared: %1").arg(App.JobController.summary) : ""].filter(Boolean).join("\n")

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
        leftPadding: busyIndicator.width + Metrics.sp6
        color: statusBar.status.kind === App.Status.Error ? Colors.maxColor
               : statusBar.status.kind === App.Status.Guidance ? Colors.minColor : Colors.foreground.medium

        QxBusyIndicator {
          id: busyIndicator
          anchors.left: parent.left
          anchors.verticalCenter: statusMessage.verticalCenter
          diameter: Metrics.sz20
          running: statusBar.busy
        }
      }

      FooterMessage {
        id: footerNotice
        property App.statusMessage notice: App.JobController.machiningArchive
        readonly property var waiting: []
        message: notice.text
        color: notice.kind === App.Status.Error ? Colors.maxColor : Colors.foreground.medium

        function enqueue(result) {
          waiting.push({text: result.text, kind: result.kind})
          if (!noticeDwell.running) showNext()
        }
        function showNext() {
          if (!waiting.length) return
          notice = waiting.shift()
          noticeDwell.restart()
        }
        Timer {
          id: noticeDwell
          interval: 5000
          onTriggered: footerNotice.showNext()
        }
      }
    }
  }

  ModeToolBar {
    id: modeTools

    anchors.top: parent.top
    anchors.left: workspace.left
    anchors.right: workspace.right

    placementAvailable: !App.Measuring.calculating && !App.Playback.active && !App.JobController.preparing
                        && !App.JobController.attemptActive && !App.JobController.scanRunning
                        && !calibrationResultWindow.visible && !scanResultWindow.visible
    onLocateRequested: gauge => root.openLocate(gauge ? "EG22" : "SPH25")
    onLocateWorkpieceRequested: root.openLocate("Workpiece")
    mode: root.workflowMode
    submode: root.measurementSubmode
    planeImportAvailable: root.geometryImportAvailable
    cylinderImportAvailable: root.geometryImportAvailable
    placementOpen: !!root.locateModel
    editorBlocksPreparation: !!root.locateModel || root.chamferEditorOpen
    generationAvailable: root.measuring ? !root.locateModel && !App.JobController.attemptActive
                         && !calibrationResultWindow.visible && !scanResultWindow.visible && App.Measuring.canGenerateCombinedCalibration
                         : !App.JobController.preparing && !App.Playback.active && !App.Machining.calculating
                         && App.Machining.hasGenerationInput
    onSphereScanRequested: root.openProbePathEditor(App.Measuring.sphereScanTarget)
    onToolSetupRequested: root.openToolSetup()
    onPlanarScanRequested: root.openPlanar(App.Scene.objects.find(object =>
        object.kind === (root.calibrationActive ? App.SceneObject.EndGauge : App.SceneObject.Workpiece)) ?? null)
    onGenerationRequested: {
      if (root.measuring) {
        if (App.Measuring.canGenerateCombinedCalibration) root.openProbePathEditor(null)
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
        enabled: !App.JobController.attemptActive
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
        showScanPaths: root.measuring
        onEditPlanarRequested: target => root.openPlanar(App.Scene.findObject(target))
        onSelectionRequested: (objectId, additive) => {
          planarScanEditor.active = false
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
      SplitView.preferredWidth: 350
      SplitView.minimumWidth: 280
      SplitView.maximumWidth: 350
      Loader {
        id: planarScanEditor
        onActiveChanged: if (!active) Viewport3D.OccController.setPlanarScanTarget(0)
        anchors.fill: parent
        active: false
        visible: active
        focus: active
        sourceComponent: PlanarScanPanel {
          target: root.planarOwner
          onCancelRequested: planarScanEditor.active = false
        }
      }
      Loader {
        anchors.fill: parent
        active: !!root.locateModel
        sourceComponent: LocatePanel {
          workpiece: root.locateModel === "Workpiece"
          gauge: root.locateModel === "EG22"
          targetId: root.selectedSceneObject?.objectId ?? 0
          onApplyFailed: reason => root.reportApply(reason, true)
          onClosed: root.closeLocate()
        }
      }
      PropertiesPanel {
        anchors.fill: parent
        visible: !root.locateModel && !root.chamferEditorOpen && !root.toolSetupOpen && !planarScanEditor.active && !probePathEditor.active
        selectionCount: root.selectedObjectIds.length
        selectedObject: root.selectedSceneObject
        edgeRows: App.WorkspaceController.edgeProperties
        calibrationActive: root.calibrationActive
        showPoints: root.selectedSceneObject ? root.selectedSceneObject.showPoints : false
        showNormals: root.selectedSceneObject ? root.selectedSceneObject.showNormals : false
        calibrationRows: App.Measuring.lastCalibrationRows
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
        id: probePathEditor
        anchors.fill: parent
        active: root.combinedEditor || !!root.sphereScanTarget
        sourceComponent: ProbePathPanel {
          combinedPreset: root.combinedEditor
          spherePreset: root.sphereScanEditor
          targetName: combinedPreset ? "SPH25 + EG22" : spherePreset ? "SPH25" : ""
          enabled: combinedPreset || spherePreset || !App.Measuring.calculating
          generationAvailable: !App.Measuring.calculating && (spherePreset ? modeTools.placementAvailable : modeTools.generationAvailable)
          onGenerateRequested: searchFeed => {
            if (combinedPreset) App.Measuring.generateCombinedCalibration(searchFeed)
            else App.Measuring.generateScan(root.sphereScanTarget.objectId, {searchFeedMmS: searchFeed})
          }
          onCancelRequested: root.closeProbePathEditor()
        }
      }
      EndEffectorPanel {
        anchors.fill: parent
        applyAvailable: !App.JobController.attemptActive
        visible: root.toolSetupOpen && !planarScanEditor.active
        onCloseRequested: root.closeToolSetup()
        measuring: root.measuring
        measuringName: App.EndEffectors.measuringName
        ballDiameter: App.EndEffectors.rubyBallDiameter
        stylusLength: App.EndEffectors.stylusLength
        colletPose: App.EndEffectors.erInFlange
        tcp: measuring ? App.EndEffectors.measuringTcp : App.EndEffectors.tcpInEr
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
                   ? root.selectedSceneObject.machiningPathData as App.MachiningPath : null
        onGenerateRequested: App.Machining.generate()
        onCancelRequested: root.chamferEditorOpen = false
      }
    }
  }
}
