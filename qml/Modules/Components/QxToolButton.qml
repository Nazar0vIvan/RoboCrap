import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Basic

import Styles 1.0

ToolButton {
  id: root

  required property string imageSource

  property int imageSize: Metrics.sz16
  property int radius: Metrics.r4

  hoverEnabled: true
  padding: Metrics.sp4
  opacity: enabled ? 1 : Colors.states.disabled

  contentItem: Image {
    sourceSize.width: root.imageSize
    sourceSize.height: root.imageSize
    fillMode: Image.PreserveAspectFit
    source: root.imageSource
    mipmap: true
    smooth: true
  }
  background: Rectangle {
    color: root.checked ? Colors.secondary.transparent
           : root.enabled && root.hovered && !root.pressed
             ? Qt.lighter(Colors.background.dp01, Colors.states.hovered) : Colors.background.dp01
    radius: root.radius
    border.width: root.visualFocus || !root.checked ? Metrics.w1 : 0
    border.color: root.visualFocus ? Colors.primary.light : Colors.background.dp16
  }
}
