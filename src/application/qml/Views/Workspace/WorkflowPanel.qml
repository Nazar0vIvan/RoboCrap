import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

import Components 1.0
import Styles 1.0
import robocrap_qml_module 1.0 as App

QxPanel {
  id: root

  required property int mode
  required property int submode
  required property bool measuringEnabled

  signal modeRequested(int mode)
  signal submodeRequested(int submode)

  title: qsTr("Workflow")
  spacing: Metrics.sp8

  component ModeButton: Button {
    id: control

    readonly property color foregroundColor: !control.enabled ? Colors.foreground.disabled
                                             : control.checked ? "black" : "white"

    checkable: true
    autoExclusive: true
    padding: Metrics.sp8
    leftPadding: Metrics.sp6
    rightPadding: Metrics.sp6
    font: Fonts.caption
    spacing: Metrics.sp6
    display: AbstractButton.TextBesideIcon
    icon.width: Metrics.sz20
    icon.height: Metrics.sz20
    icon.color: control.foregroundColor
    palette.buttonText: control.foregroundColor
    // Basic.Button uses brightText for checked buttons.
    palette.brightText: control.foregroundColor
    palette.disabled.buttonText: Colors.foreground.disabled
    palette.disabled.brightText: Colors.foreground.disabled

    Layout.fillWidth: true
    Layout.preferredWidth: 1
    Layout.minimumWidth: implicitWidth
    Layout.minimumHeight: Metrics.h40

    background: Rectangle {
      radius: Metrics.r4
      color: !control.enabled ? Colors.background.dp04
             : control.checked ? Colors.secondary.base
             : control.down ? Colors.background.dp12
             : control.hovered ? Colors.background.dp08
             : Colors.background.dp04
      border.width: control.enabled && (control.checked || control.visualFocus)
                    ? Metrics.w2 : Metrics.w1
      border.color: control.visualFocus ? Colors.primary.light
                    : control.checked && control.enabled ? Colors.secondary.dark
                    : Colors.background.dp12
    }
  }

  Label {
    text: qsTr("Mode")
    color: Colors.foreground.medium
    font: Fonts.caption
  }

  RowLayout {
    Layout.fillWidth: true
    spacing: Metrics.sp8

    ModeButton {
      text: qsTr("Measuring")
      icon.source: "qrc:/icons/measuring.svg"
      enabled: root.measuringEnabled
      checked: root.mode === App.WorkspaceController.Measuring
      onClicked: root.modeRequested(App.WorkspaceController.Measuring)
    }

    ModeButton {
      text: qsTr("Machining")
      icon.source: "qrc:/icons/machining.svg"
      checked: root.mode === App.WorkspaceController.Machining
      onClicked: root.modeRequested(App.WorkspaceController.Machining)
    }
  }

  ColumnLayout {
    Layout.fillWidth: true
    spacing: Metrics.sp8

    Label {
      text: qsTr("Submode")
      color: Colors.foreground.medium
      font: Fonts.caption
    }

    RowLayout {
      Layout.fillWidth: true
      enabled: root.mode === App.WorkspaceController.Measuring
      spacing: Metrics.sp8

      ModeButton {
        text: qsTr("Calibration")
        icon.source: "qrc:/icons/calibration.svg"
        checked: root.submode === App.WorkspaceController.Calibration
        onClicked: root.submodeRequested(App.WorkspaceController.Calibration)
      }

      ModeButton {
        text: qsTr("Geometry")
        icon.source: "qrc:/icons/rough.svg"
        checked: root.submode === App.WorkspaceController.Geometry
        onClicked: root.submodeRequested(App.WorkspaceController.Geometry)
      }
    }

    Label {
      Layout.fillWidth: true
      text: qsTr("Not available in machining")
      color: Colors.foreground.medium
      font: Fonts.caption
      wrapMode: Text.WordWrap
      // Keep this row in the layout in both modes to prevent vertical movement.
      opacity: root.mode === App.WorkspaceController.Machining ? 1 : 0
    }
  }
}
