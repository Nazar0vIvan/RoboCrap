import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import robocrap_qml_module 1.0 as App
import Components 1.0
import Styles 1.0

QxPropertiesPanel {
  id: root
  required property bool combinedPreset
  required property App.SceneObject target
  required property bool pickingTarget
  required property bool generationAvailable
  signal pickRequested()
  signal generateRequested(real searchFeed)
  signal cancelRequested()

  function restoreSearchFeed(value: real) {
    scanFields.feedText = String(value)
  }

  title: root.combinedPreset ? qsTr("Calibration Path") : qsTr("Scan Path")

  component Field: QxTextInput {
    Layout.fillWidth: true
    Layout.minimumWidth: 0
  }

  component PickButton: QxToolButton {
    implicitWidth: imageSize
    implicitHeight: imageSize
    imageSource: Icons.pick
    imageSize: Metrics.sz24
    padding: Metrics.sp0
  }

  component FieldLabel: Label {
    Layout.column: 0
    Layout.rightMargin: Metrics.sp20
    color: Colors.foreground.high
    font: Fonts.body
  }

  component Fields: GridLayout {
    id: grid
    required property App.SceneObject target
    required property bool pickingTarget
    property bool combinedPreset: false
    property int labelColumnWidth: 0
    property int trailingColumnWidth: 0
    signal pickRequested()
    property alias feedText: searchFeed.text
    readonly property bool feedAcceptable: searchFeed.acceptableInput && isFinite(grid.feedValue) && grid.feedValue > 0
    readonly property real feedValue: Number(searchFeed.text)

    Layout.fillWidth: true
    Layout.maximumWidth: implicitWidth
    Layout.alignment: Qt.AlignLeft
    columns: 3
    columnSpacing: 0
    rowSpacing: Metrics.sp12

    FieldLabel {
      id: targetLabel
      Layout.row: 0
      text: qsTr("Target")
    }
    Field {
      Layout.row: 0
      Layout.column: 1
      Layout.preferredWidth: Metrics.w200
      readOnly: true
      text: grid.combinedPreset ? "SPH25 + EG22" : grid.target?.name ?? ""
      Accessible.name: targetLabel.text
    }
    PickButton {
      Layout.row: 0
      Layout.column: 2
      Layout.leftMargin: Metrics.sp6
      visible: !grid.combinedPreset
      checked: grid.pickingTarget
      Accessible.name: qsTr("Pick scan target")
      onClicked: grid.pickRequested()
    }
    FieldLabel {
      Layout.row: 1
      visible: !grid.combinedPreset
      text: qsTr("Group")
    }
    FieldLabel {
      id: feedLabel
      Layout.rightMargin: grid.labelColumnWidth > 0 ? Metrics.sp10 : Metrics.sp20
      Layout.preferredWidth: Math.max(implicitWidth, grid.labelColumnWidth - Layout.rightMargin)
      Layout.row: grid.combinedPreset ? 1 : 2
      text: qsTr("Search feed")
    }
    Field {
      id: searchFeed
      Layout.row: feedLabel.Layout.row
      Layout.column: 1
      Layout.preferredWidth: 0
      Accessible.name: qsTr("Search feed, mm/s")
      validator: DoubleValidator { locale: "C"; bottom: 0 }
    }
    Label {
      Layout.row: feedLabel.Layout.row
      Layout.column: 2
      Layout.leftMargin: Metrics.sp6
      Layout.preferredWidth: Math.max(implicitWidth, grid.trailingColumnWidth - Metrics.sp6)
      text: qsTr("mm/s")
      color: Colors.foreground.high
      font: Fonts.body
    }
  }

  Fields {
    id: scanFields
    target: root.target
    pickingTarget: root.pickingTarget
    combinedPreset: root.combinedPreset
    onPickRequested: root.pickRequested()
    feedText: "1.0"
    Field {
      Layout.row: 1
      Layout.column: 1
      visible: !root.combinedPreset
      readOnly: true
      text: "G1 + G2"
      Accessible.name: qsTr("Group")
    }
  }
  QxButton.ActionRow {
    QxButton {
      text: qsTr("Generate")
      enabled: root.generationAvailable && scanFields.feedAcceptable
      onClicked: root.generateRequested(scanFields.feedValue)
    }
    QxButton {
      text: qsTr("Cancel")
      neutral: true
      onClicked: root.cancelRequested()
    }
  }
  Item { Layout.fillHeight: true }
}
