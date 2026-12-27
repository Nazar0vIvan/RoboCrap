import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Basic
import QtQuick.Layouts

import Styles 1.0

Control {
  id: root

  property string title: ""
  property color panelColor: "transparent"
  property color headerColor: Colors.background.dp01
  default property alias panelContent: body.data

  spacing: Metrics.sp12

  topPadding: header.implicitHeight + Metrics.sp12
  bottomPadding: Metrics.sp10
  leftPadding: Metrics.sp10
  rightPadding: Metrics.sp10

  contentItem: ColumnLayout {
    id: body

    spacing: root.spacing
  }

  background: Rectangle {
    implicitWidth: header.implicitWidth
    color: root.panelColor
    border {
      width: Metrics.w1
      color: Colors.background.dp12
    }
  }

  Label {
    id: header

    anchors {
      left: parent.left
      right: parent.right
      top: parent.top
    }

    leftPadding: Metrics.sp10
    rightPadding: Metrics.sp10
    topPadding: Metrics.sp4
    bottomPadding: Metrics.sp4

    text: root.title
    clip: true
    opacity: root.enabled ? 1.0 : Colors.states.disabled
    textFormat: Text.RichText
    color: Colors.foreground.medium
    font: Fonts.subtitle

    background: Rectangle {
      color: root.headerColor
      border {
        width: Metrics.w1
        color: Colors.background.dp12
      }
    }
  }
}
