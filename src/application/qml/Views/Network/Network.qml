import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import Components 1.0
import Styles 1.0

import robocrap_qml_module 1.0 as Backend

ColumnLayout {
  spacing: Metrics.sp16

  Label {
    text: qsTr("Network")
    font: Fonts.subtitle
    color: Colors.foreground.high
  }

  NetworkPanel {
    Layout.fillWidth: true
    title: qsTr("Connections")
    contentVerticalMargin: Metrics.sp12

    ConnectionsTable {
      Layout.fillWidth: true
      model: Backend.DeviceProfileModel {}
    }
  }
}
