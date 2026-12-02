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
  property string samplingReason: ""
  property bool preparationAvailable: false
  property bool preparing: false
  property bool machiningStartAvailable: false
  property bool scanAvailable: false
  signal scanRequested()
  signal machiningRequested()
  property bool calibrationStartAvailable: false
  property bool calibrationResumeAvailable: false
  property bool playbackAvailable: false
  property bool playing: false
  property bool playbackActive: false
  signal pauseRequested()
  signal dryRunRequested()
  signal stopRequested()

  signal planeImportRequested()
  signal cylinderImportRequested()
  signal intersectionRequested()
  signal generationRequested()
  signal preparationRequested()
  signal calibrationStartRequested()
  signal calibrationResumeRequested()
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

          captionRow: Row {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Metrics.sp8
            spacing: Metrics.sp8

            Label {
              text: importTool.text
              font: Fonts.caption
              color: importTool.available ? "white" : Colors.foreground.disabled
            }
            Image {
              anchors.verticalCenter: parent.verticalCenter
              width: Metrics.sz12
              height: Metrics.sp6
              source: "qrc:/icons/arrow_dropdown.svg"
              opacity: importTool.available ? 1 : 0.4
            }
          }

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
          text: qsTr("Refine Frame")
          iconSource: "qrc:/icons/refine_frame.svg"
          available: true
          onTriggered: root.refineFrameRequested()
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
          text: root.playing ? qsTr("Pause") : qsTr("Dry Run")
          reservedText: root.playing ? qsTr("Dry Run") : qsTr("Pause")
          iconSource: root.playing ? "qrc:/icons/pause.svg" : "qrc:/icons/dry.svg"
          preserveIconColors: true
          available: root.playing || root.playbackAvailable
          unavailableReason: root.measuring ? qsTr("Dry Run requires a generated path, an available robot preview and no physical run or open placement editor.") : ""
          onTriggered: root.playing ? root.pauseRequested() : root.dryRunRequested()
        }

        Tool {
          text: qsTr("Stop")
          iconSource: "qrc:/icons/stop.svg"
          preserveIconColors: true
          available: root.playbackActive
          onTriggered: root.stopRequested()
        }
      }

      SubToolBar {
        title: qsTr("Execution")

        Tool {
          text: root.preparing ? qsTr("Sampling…") : qsTr("RSI Sampling")
          reservedText: root.preparing ? qsTr("RSI Sampling") : qsTr("Sampling…")
          iconSource: "qrc:/icons/rsi_sampling.svg"
          available: root.preparationAvailable
          unavailableReason: root.samplingReason
          onTriggered: root.preparationRequested()
        }

        Tool {
          visible: root.calibration
          text: qsTr("Start Calibration")
          iconSource: "qrc:/icons/run.svg"
          preserveIconColors: true
          available: root.calibrationStartAvailable
          unavailableReason: App.MachiningPreparation.calibrationStartReason
          onTriggered: root.calibrationStartRequested()
        }

        Tool {
          readonly property var preparation: App.MachiningPreparation
          text: root.measuring ? qsTr("Start Scan")
                               : preparation.canRecoverMachining ? qsTr("Release job")
                               : preparation.machiningRunning ? qsTr("Stop machining")
                               : preparation.machiningArchiveFailed ? qsTr("Retry archive") : qsTr("Start Machining")
          reservedText: qsTr("Start Machining")
          FontMetrics { id: executionFont; font: Fonts.caption }
          implicitWidth: Math.max(100, executionFont.advanceWidth(qsTr("Start Machining")),
                                  executionFont.advanceWidth(qsTr("Stop machining")), executionFont.advanceWidth(qsTr("Retry archive")),
                                  executionFont.advanceWidth(qsTr("Release job")), executionFont.advanceWidth(qsTr("Start Scan"))) + 2 * Metrics.sp8
          iconSource: root.measuring ? "qrc:/icons/scan.svg" : "qrc:/icons/run.svg"
          available: root.measuring ? root.scanAvailable : preparation.canRecoverMachining || preparation.machiningRunning
                     || preparation.machiningArchiveFailed || root.machiningStartAvailable
          unavailableReason: root.measuring ? App.MachiningPreparation.scanStartReason
                                            : hovered ? App.MachiningPreparation.machiningStartReason : ""
          onTriggered: root.measuring ? root.scanRequested() : root.machiningRequested()
          preserveIconColors: true
        }

        Tool {
          visible: root.measuring
          text: qsTr("Resume")
          iconSource: "qrc:/icons/run.svg"
          preserveIconColors: true
          available: root.calibrationResumeAvailable
          unavailableReason: App.MachiningPreparation.calibrationInterruption || qsTr("Resume requires an interrupted probe run and current PLC and RSI feedback.")
          onTriggered: root.calibrationResumeRequested()
        }
      }
    }
  }
}
