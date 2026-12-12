pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import Components 1.0
import Styles 1.0
import robocrap_qml_module 1.0 as Backend

Item {
  id: root

  required property Backend.DeviceProfileModel model
  property int selectedRow: 0
  readonly property real bodyHeight: root.model.rowCount() * table.rowHeight

  implicitWidth: table.contentWidth
  implicitHeight: header.implicitHeight + root.bodyHeight

  component Divider: Rectangle {
    anchors.bottom: parent.bottom
    width: parent.width
    height: Metrics.w1
    color: Colors.background.dp24
  }

  ColumnLayout {
    anchors.fill: parent
    spacing: 0

    HorizontalHeaderView {
      id: header

      Layout.fillWidth: true

      syncView: table
      implicitHeight: Metrics.h32
      rowHeightProvider: () => header.implicitHeight

      delegate: Text {
        id: headerCell

        required property var display
        required property int column

        leftPadding: headerCell.column === Backend.DeviceProfileModel.DeviceColumn ? Metrics.sp16 : 0
        text: headerCell.display
        font: Fonts.body
        color: Colors.foreground.medium
        verticalAlignment: Text.AlignVCenter

        Divider {}
      }
    }

    TableView {
      id: table

      // Edit these during Hot Reload. onColumnWidthsChanged -> forceLayout()
      // covers the case where only the array literal changes.
      property var columnWidths: [
        194, // Device
        130, // Local Address
        90,  // Local Port
        130, // Peer Address
        90,  // Peer Port
        100, // Protocol
        100, // Open Mode
        150, // Status
        100  // Action
      ]

      property int rowHeight: Metrics.h40

      onColumnWidthsChanged: forceLayout()
      onRowHeightChanged: forceLayout()

      columnWidthProvider: column => columnWidths[column] ?? -1
      rowHeightProvider: row => rowHeight
      contentWidth: columnWidths.reduce((sum, width) => sum + width, 0)
      contentHeight: root.bodyHeight

      Layout.fillWidth: true
      Layout.preferredHeight: root.bodyHeight

      model: root.model

      interactive: false
      pointerNavigationEnabled: false
      clip: true

      delegate: Rectangle {
        id: cell

        required property int row
        required property int column
        required property var display
        required property string driver

        readonly property bool statusCell: cell.column === Backend.DeviceProfileModel.StatusColumn
        readonly property Backend.DeviceRunner runner: cell.statusCell || action.active
                                                       ? Backend.Hub.device(cell.driver) : null
        readonly property bool connected: cell.runner?.isConnected ?? false

        color: cell.row === root.selectedRow ? Colors.background.dp12 : "transparent"

        Rectangle {
          id: indicator
          visible: cell.statusCell
          anchors.verticalCenter: parent.verticalCenter
          width: Metrics.sz12
          height: width
          radius: width / 2
          color: cell.connected ? Colors.minColor : Colors.maxColor
        }

        TextInput {
          id: valueText

          visible: !action.active
          anchors.fill: parent
          leftPadding: cell.column === Backend.DeviceProfileModel.DeviceColumn ? Metrics.sp16
                       : cell.statusCell ? indicator.width + Metrics.sp8 : 0

          text: !cell.statusCell ? (cell.display ?? "")
              : cell.connected ? qsTr("Connected")
              : !cell.runner || cell.runner.isDisconnected ? qsTr("Disconnected")
              : qsTr("Connecting / closing")

          readOnly: true
          selectByMouse: true
          clip: true

          font: Fonts.body
          color: Colors.foreground.high

          selectionColor: Colors.primary.highlight
          selectedTextColor: Colors.foreground.high

          verticalAlignment: TextInput.AlignVCenter
        }

        Loader {
          id: action

          active: cell.column === Backend.DeviceProfileModel.ActionColumn
          anchors.verticalCenter: parent.verticalCenter

          sourceComponent: QxButton {
            readonly property var profile: root.model.device(cell.row)

            leftPadding: Metrics.sp8
            rightPadding: Metrics.sp8
            topPadding: Metrics.sp4
            bottomPadding: Metrics.sp4
            checked: cell.connected
            text: checked ? qsTr("Disconnect") : qsTr("Connect")
            reservedText: qsTr("Disconnect")
            enabled: !!profile.driver && (checked || (cell.runner?.isDisconnected ?? false))

            onClicked: {
              if (cell.connected)
                cell.runner.invoke("disconnectDevice")
              else
                cell.runner.invoke("connectDevice", profile)
            }
          }
        }

        TapHandler {
          parent: action.active ? cell : valueText
          acceptedButtons: Qt.LeftButton
          onTapped: eventPoint => {
            if (!action.active || !action.contains(action.mapFromItem(null, eventPoint.scenePosition)))
              root.selectedRow = cell.row
          }
        }

        Divider {}
      }
    }
  }
}
