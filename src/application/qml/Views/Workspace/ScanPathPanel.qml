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
  signal generateRequested(int group, real searchFeed)
  signal cancelRequested()
  onSpherePresetChanged: {
    if (searchFeed) searchFeed.text = "1.0"
    if (groupBox) groupBox.currentIndex = 0
  }

  title: root.combinedPreset ? qsTr("Calibration Path") : qsTr("Scan Path")

  component ReadOnlyField: QxTextInput {
    Layout.fillWidth: true
    Layout.minimumWidth: 0
    Layout.preferredHeight: Metrics.h24
    readOnly: true
    font: Fonts.caption
    leftPadding: Metrics.sp6
    topPadding: Metrics.sp4
    bottomPadding: Metrics.sp4
  }

  component PanelButton: QxButton {
    leftPadding: Metrics.sp8
    rightPadding: Metrics.sp8
    topPadding: Metrics.sp6
    bottomPadding: Metrics.sp6
  }

  GridLayout {
    Layout.fillWidth: true
    Layout.maximumWidth: 292
    Layout.alignment: Qt.AlignLeft
    columns: 2
    columnSpacing: Metrics.sp8
    rowSpacing: Metrics.sp12

    Label {
      id: targetLabel
      text: root.combinedPreset || root.spherePreset ? qsTr("Target") : qsTr("Refine Job")
      color: Colors.foreground.high
      font: Fonts.body
    }
    ReadOnlyField {
      text: root.jobName
      Accessible.name: targetLabel.text
    }
    Label {
      visible: !root.combinedPreset
      text: qsTr("Group")
      color: Colors.foreground.high
      font: Fonts.body
    }
    ReadOnlyField {
      visible: root.spherePreset
      text: "G1 + G2"
      Accessible.name: qsTr("Group")
    }
    QxComboBox {
      id: groupBox
      visible: !root.combinedPreset && !root.spherePreset
      Layout.fillWidth: true
      Layout.minimumWidth: 0
      Layout.preferredHeight: Metrics.h24
      font: Fonts.caption
      leftPadding: Metrics.sp6
      topPadding: Metrics.sp4
      bottomPadding: Metrics.sp4
      model: ["G1", "G2"]
      currentIndex: 0
      Accessible.name: qsTr("Group")
    }
    Label {
      id: searchFeedLabel
      text: qsTr("Search feed, mm/s")
      color: Colors.foreground.high
      font: Fonts.body
    }
    QxTextInput {
      id: searchFeed
      readonly property real value: Number(text)
      Layout.fillWidth: true
      Layout.minimumWidth: 0
      Layout.preferredHeight: Metrics.h24
      font: Fonts.caption
      leftPadding: Metrics.sp6
      topPadding: Metrics.sp4
      bottomPadding: Metrics.sp4
      text: "1.0"
      Accessible.name: searchFeedLabel.text
      validator: DoubleValidator { locale: "C"; bottom: 0 }
    }
  }
  RowLayout {
    Layout.topMargin: Metrics.sp6
    spacing: Metrics.sp12
    PanelButton {
      text: qsTr("Generate")
      enabled: root.generationAvailable && searchFeed.acceptableInput && isFinite(searchFeed.value) && searchFeed.value > 0
      onClicked: root.generateRequested(groupBox.currentIndex + 1, searchFeed.value)
    }
    PanelButton {
      text: qsTr("Cancel")
      neutral: true
      onClicked: root.cancelRequested()
    }
  }
  Item { Layout.fillHeight: true }
}
