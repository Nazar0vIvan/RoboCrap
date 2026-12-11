import QtQuick
import QtQuick.Controls.Basic

import Styles 1.0
import robocrap_qml_module 1.0 as App

ToolBar {
  id: root

  required property int mode
  required property int submode
  property bool planeImportAvailable: false
  property bool cylinderImportAvailable: false
  property bool intersectionAvailable: false
  property bool generationAvailable: false
  property string generationReason: ""
  required property bool editorBlocksPreparation
  readonly property App.MachiningPreparation preparation: App.MachiningPreparation
  readonly property bool startAvailable: !root.editorBlocksPreparation && !root.preparation.startStatus.text
  readonly property int pathKind: App.WorkspaceController.selectedObject?.kind ?? -1
  required property bool placementOpen

  signal planeImportRequested()
  signal cylinderImportRequested()
  signal intersectionRequested()
  signal generationRequested()
  property bool placementAvailable: false
  signal locateRequested(bool gauge)
  signal locateWorkpieceRequested()
  signal toolSetupRequested()
  signal refineFrameRequested()
  signal sphereScanRequested()

  readonly property bool measuring: root.mode === App.WorkspaceController.Measuring
  readonly property bool geometryActive: root.measuring && root.submode === App.WorkspaceController.Geometry
  readonly property bool calibration: root.measuring && root.submode === App.WorkspaceController.Calibration

  implicitHeight: topPadding + toolRow.implicitHeight + bottomPadding
                  + (tools.contentWidth > tools.width ? toolScrollBar.implicitHeight : 0)
  padding: Metrics.sp8

  onModeChanged: tools.contentX = 0
  onSubmodeChanged: tools.contentX = 0

  background: Rectangle {
    color: Colors.background.dp01
    radius: Metrics.r4
    border.width: Metrics.w1
    border.color: Colors.background.dp12
  }

  component Tool: Item {
    id: tool

    property alias text: button.text
    property alias iconSource: button.icon.source
    property alias captionRow: button.indicator
    property alias reservedText: reservedCaption.text
    property string unavailableReason: ""
    property bool available: false
    HoverHandler { id: hover }
    readonly property bool hovered: hover.hovered
    ToolTip.visible: hover.hovered && !tool.available && tool.unavailableReason.length > 0
    ToolTip.text: tool.unavailableReason
    property bool preserveIconColors: false

    signal triggered()

    implicitWidth: Math.max(100, button.implicitWidth,
                            Math.max(Math.ceil(reservedCaption.advanceWidth), button.implicitIndicatorWidth)
                            + button.leftPadding + button.rightPadding)
    implicitHeight: 60
    width: implicitWidth
    height: implicitHeight

    TextMetrics {
      id: reservedCaption
      font: button.font
    }

    ToolButton {
      id: button

      readonly property color foregroundColor: button.enabled ? "white" : Colors.foreground.disabled

      anchors.fill: parent
      enabled: tool.available
      padding: Metrics.sp8
      bottomPadding: indicator ? padding + implicitIndicatorHeight + spacing : padding
      spacing: Metrics.sp6
      font: Fonts.caption
      display: indicator ? AbstractButton.IconOnly : AbstractButton.TextUnderIcon
      icon.width: Metrics.sz24
      icon.height: Metrics.sz24
      icon.color: button.enabled && tool.preserveIconColors ? "transparent" : button.foregroundColor
      palette.buttonText: button.foregroundColor
      palette.highlight: button.foregroundColor
      palette.disabled.buttonText: Colors.foreground.disabled

      background: Rectangle {
        radius: Metrics.r4
        color: button.down ? Colors.background.dp12
               : button.hovered ? Colors.background.dp04 : "transparent"
        border.width: button.visualFocus ? Metrics.w2 : Metrics.w1
        border.color: button.visualFocus ? Colors.primary.light : Colors.background.dp12
      }

      onClicked: tool.triggered()
    }
  }

  component MenuCaption: Row {
    id: caption
    required property Tool owner
    anchors.horizontalCenter: parent.horizontalCenter
    anchors.bottom: parent.bottom
    anchors.bottomMargin: Metrics.sp8
    spacing: Metrics.sp8

    Label {
      text: caption.owner.text
      font: Fonts.caption
      color: caption.owner.available ? "white" : Colors.foreground.disabled
    }
    Image {
      anchors.verticalCenter: parent.verticalCenter
      width: Metrics.sz12
      height: Metrics.sp6
      source: "qrc:/icons/arrow_dropdown.svg"
      opacity: caption.owner.available ? 1 : 0.4
    }
  }

  component SubToolBar: Frame {
    id: group

    required property string title
    default property alias tools: buttons.data
    padding: Metrics.sp4
    contentWidth: contents.implicitWidth
    contentHeight: contents.implicitHeight

    background: Rectangle {
      color: "transparent"
      border.color: Colors.background.dp12
      border.width: Metrics.w1
      radius: Metrics.r4
    }

    contentItem: Column {
      id: contents
      spacing: Metrics.sp4

      Row {
        id: buttons
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: Metrics.sp6
      }

      Label {
        anchors.horizontalCenter: parent.horizontalCenter
        text: group.title
        color: Colors.foreground.medium
        font: Fonts.caption
      }
    }
  }

  contentItem: Flickable {
    id: tools

    clip: true
    contentWidth: toolRow.implicitWidth
    contentHeight: height
    flickableDirection: Flickable.HorizontalFlick
    boundsBehavior: Flickable.StopAtBounds
    interactive: contentWidth > width

    ScrollBar.horizontal: ScrollBar {
      id: toolScrollBar
      policy: tools.interactive ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
    }

    Row {
      id: toolRow

      spacing: Metrics.sp10

      SubToolBar {
        title: qsTr("Tool")

        Tool {
          text: root.measuring ? qsTr("Measuring EE") : qsTr("Spindle EE")
          iconSource: "qrc:/icons/settings.svg"
          available: true
          onTriggered: root.toolSetupRequested()
        }
      }

      SubToolBar {
        title: qsTr("Geometry")
        visible: root.geometryActive

        Tool {
          id: importTool
          text: qsTr("Import Geometry")
          iconSource: "qrc:/icons/rough.svg"
          available: root.planeImportAvailable || root.cylinderImportAvailable
          onTriggered: importMenu.open()

          captionRow: MenuCaption { owner: importTool }

          Menu {
            id: importMenu
            parent: importTool
            y: importTool.height + Metrics.sp4
            width: importTool.width
            popupType: Popup.Window
            padding: Metrics.sp8

            background: Rectangle {
              radius: Metrics.r4
              color: Colors.background.dp01
              border.width: Metrics.w1
              border.color: Colors.background.dp24
            }
            delegate: MenuItem {
              id: menuItem
              padding: Metrics.sp8
              font: Fonts.body
              palette.windowText: Colors.foreground.high
              palette.disabled.windowText: Colors.foreground.disabled
              background: Rectangle {
                radius: Metrics.r4
                color: menuItem.enabled && menuItem.highlighted ? Colors.primary.highlight : "transparent"
              }
            }

            Action {
              text: qsTr("Plane")
              icon.source: "qrc:/icons/plane.svg"
              enabled: root.planeImportAvailable
              onTriggered: root.planeImportRequested()
            }
            Action {
              text: qsTr("Cylinder")
              icon.source: "qrc:/icons/cylinder.svg"
              enabled: root.cylinderImportAvailable
              onTriggered: root.cylinderImportRequested()
            }
            Action {
              text: qsTr("Cone")
              icon.source: "qrc:/icons/cone.svg"
              enabled: false
            }
          }
        }

        Tool {
          text: qsTr("Locate Workpiece")
          iconSource: "qrc:/icons/pick.svg"
          available: root.placementAvailable
          onTriggered: root.locateWorkpieceRequested()
        }
        Tool {
          text: qsTr("Intersect Selected")
          iconSource: "qrc:/icons/intersec.svg"
          available: root.intersectionAvailable
          onTriggered: root.intersectionRequested()
        }
      }

      SubToolBar {
        title: qsTr("Placement")
        visible: root.calibration

        Tool {
          text: qsTr("Locate SPH25")
          iconSource: "qrc:/icons/sphere.svg"
          available: root.placementAvailable
          onTriggered: root.locateRequested(false)
        }
        Tool {
          text: qsTr("Locate EG22")
          iconSource: "qrc:/icons/measuring.svg"
          available: root.placementAvailable
          onTriggered: root.locateRequested(true)
        }
      }

      SubToolBar {
        title: qsTr("Path")

        Tool {
          visible: root.measuring
          id: createScan
          text: qsTr("Create Scan")
          captionRow: MenuCaption { owner: createScan }
          iconSource: "qrc:/icons/refine_frame.svg"
          available: root.placementAvailable
          onTriggered: methodMenu.open()
          Menu {
            id: methodMenu
            parent: createScan
            y: createScan.height
            width: createScan.width
            Action { text: qsTr("Planar"); onTriggered: root.refineFrameRequested() }
          }
        }

        Tool {
          visible: root.calibration
          text: qsTr("Sphere Scan")
          iconSource: "qrc:/icons/sphere.svg"
          available: root.placementAvailable && !!App.Calibration.sphereScanTarget
          unavailableReason: App.Calibration.sphereScanTarget ? "" : qsTr("Locate SPH25 first.")
          onTriggered: root.sphereScanRequested()
        }
        Tool {
          visible: !root.geometryActive
          text: qsTr("Generate Path")
          iconSource: "qrc:/icons/generate_path.svg"
          available: root.generationAvailable
          unavailableReason: root.measuring ? root.generationReason : ""
          onTriggered: root.generationRequested()
        }
      }

      SubToolBar {
        title: qsTr("Simulation")

        Tool {
          text: App.Playback.playing ? qsTr("Pause") : qsTr("Dry Run")
          reservedText: App.Playback.playing ? qsTr("Dry Run") : qsTr("Pause")
          iconSource: App.Playback.playing ? "qrc:/icons/pause.svg" : "qrc:/icons/dry.svg"
          preserveIconColors: true
          available: App.Playback.playing || (!root.placementOpen && !root.preparation.dryRunStatus.text)
          unavailableReason: root.placementOpen ? qsTr("Close the placement editor before Dry Run.") : root.preparation.dryRunStatus.text
          onTriggered: App.Playback.playing ? App.Playback.pause() : root.preparation.dryRun()
        }

        Tool {
          text: qsTr("Stop")
          iconSource: "qrc:/icons/stop.svg"
          preserveIconColors: true
          available: App.Playback.active
          onTriggered: App.Playback.stop()
        }
      }

      SubToolBar {
        title: qsTr("Execution")

        Tool {
          text: root.preparation.preparing ? qsTr("Sampling…") : qsTr("RSI Sampling")
          reservedText: root.preparation.preparing ? qsTr("RSI Sampling") : qsTr("Sampling…")
          iconSource: "qrc:/icons/rsi_sampling.svg"
          available: !root.editorBlocksPreparation && !root.preparation.samplingStatus.text
          unavailableReason: root.editorBlocksPreparation ? qsTr("Close the editor before Sampling.") : root.preparation.samplingStatus.text
          onTriggered: root.preparation.prepare()
        }

        Tool {
          visible: root.calibration
          text: qsTr("Start Calibration")
          iconSource: "qrc:/icons/run.svg"
          preserveIconColors: true
          available: root.startAvailable && root.pathKind === App.SceneObject.CalibrationPath
          unavailableReason: root.pathKind === App.SceneObject.CalibrationPath ? root.preparation.startStatus.text : qsTr("Select the prepared Calibration Path.")
          onTriggered: root.preparation.start(App.SceneObject.CalibrationPath)
        }

        Tool {
          id: executionTool
          readonly property int command: root.preparation.machiningCommand
          text: root.measuring ? qsTr("Start Scan")
                               : executionTool.command === App.MachiningPreparation.ReleaseMachining ? qsTr("Release job")
                               : executionTool.command === App.MachiningPreparation.StopMachining ? qsTr("Stop machining") : qsTr("Start Machining")
          reservedText: qsTr("Start Machining")
          FontMetrics { id: executionFont; font: Fonts.caption }
          implicitWidth: Math.max(100, executionFont.advanceWidth(qsTr("Start Machining")),
                                  executionFont.advanceWidth(qsTr("Stop machining")),
                                  executionFont.advanceWidth(qsTr("Release job")), executionFont.advanceWidth(qsTr("Start Scan"))) + 2 * Metrics.sp8
          iconSource: root.measuring ? "qrc:/icons/scan.svg" : "qrc:/icons/run.svg"
          available: root.measuring ? root.startAvailable && root.pathKind === App.SceneObject.ScanPath
                     : executionTool.command === App.MachiningPreparation.ReleaseMachining
                       || (executionTool.command === App.MachiningPreparation.StartMachining
                           && root.startAvailable && root.pathKind === App.SceneObject.MachiningPath)
          unavailableReason: root.measuring && root.pathKind !== App.SceneObject.ScanPath ? qsTr("Select the prepared Scan Path.") : root.preparation.startStatus.text
          onTriggered: root.measuring ? root.preparation.start(App.SceneObject.ScanPath) : root.preparation.executeMachining(executionTool.command)
          preserveIconColors: true
        }

        Tool {
          visible: root.measuring
          text: qsTr("Resume")
          iconSource: "qrc:/icons/run.svg"
          preserveIconColors: true
          available: root.preparation.canResumeCalibration
          unavailableReason: App.MachiningPreparation.calibrationInterruption || qsTr("Resume requires an interrupted probe run and current PLC and RSI feedback.")
          onTriggered: root.preparation.resumeCalibration()
        }
      }
    }
  }
}
