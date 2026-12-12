import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Components 1.0
import Styles 1.0

QxPropertiesPanel {
  id: root
  property bool combinedPreset: false
  required property bool spherePreset
  required property string jobName
  required property bool generationAvailable
  signal generateRequested(real searchFeed)
  signal cancelRequested()
  onSpherePresetChanged: if (scanFields) scanFields.feedText = "1.0"

  title: root.combinedPreset ? qsTr("Calibration Path") : qsTr("Scan Path")

  component Field: QxTextInput {
    Layout.fillWidth: true
    Layout.minimumWidth: 0
    Layout.preferredHeight: Metrics.h24
    font: Fonts.caption
    leftPadding: Metrics.sp6
    rightPadding: Metrics.sp6
    topPadding: Metrics.sp4
    bottomPadding: Metrics.sp4
  }

  component PanelButton: QxButton {
    leftPadding: Metrics.sp8
    rightPadding: Metrics.sp8
    topPadding: Metrics.sp6
    bottomPadding: Metrics.sp6
  }

  component FieldLabel: Label {
    Layout.column: 0
    Layout.rightMargin: Metrics.sp20
    color: Colors.foreground.high
    font: Fonts.body
  }

  component Fields: GridLayout {
    id: grid
    property alias targetName: target.text
    property alias feedText: searchFeed.text
    readonly property bool feedAcceptable: searchFeed.acceptableInput
    readonly property real feedValue: Number(searchFeed.text)
    property bool showGroup: true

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
      id: target
      Layout.row: 0
      Layout.column: 1
      Layout.preferredWidth: Metrics.w200
      readOnly: true
      Accessible.name: targetLabel.text
    }
    FieldLabel {
      Layout.row: 1
      visible: grid.showGroup
      text: qsTr("Group")
    }
    FieldLabel {
      id: feedLabel
      Layout.row: grid.showGroup ? 2 : 1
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
      text: qsTr("mm/s")
      color: Colors.foreground.high
      font: Fonts.body
    }
  }

  Fields {
    id: scanFields
    targetName: root.jobName
    showGroup: !root.combinedPreset
    feedText: "1.0"
    Field {
      Layout.row: 1
      Layout.column: 1
      visible: root.spherePreset
      readOnly: true
      text: "G1 + G2"
      Accessible.name: qsTr("Group")
    }
  }
  RowLayout {
    Layout.topMargin: Metrics.sp6
    spacing: Metrics.sp12
    PanelButton {
      text: qsTr("Generate")
      enabled: root.generationAvailable && scanFields.feedAcceptable && isFinite(scanFields.feedValue) && scanFields.feedValue > 0
      onClicked: root.generateRequested(scanFields.feedValue)
    }
    PanelButton {
      text: qsTr("Cancel")
      neutral: true
      onClicked: root.cancelRequested()
    }
  }
  Item { Layout.fillHeight: true }
}
