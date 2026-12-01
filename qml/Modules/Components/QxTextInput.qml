import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Basic

import Styles 1.0

TextField {
  id: control

  property alias placeholder: defaultTxt.text
  property int radius: Metrics.r4

  leftPadding: Metrics.sp12
  rightPadding: Metrics.sp12
  topPadding: Metrics.sp8
  bottomPadding: Metrics.sp8
  color: control.readOnly ? Colors.foreground.medium : Colors.foreground.high
  font: Fonts.body

  selectionColor: Colors.primary.highlight
  selectedTextColor: Colors.foreground.high
  selectByMouse: true

  readOnly: false
  verticalAlignment: TextInput.AlignVCenter

  background: Rectangle {
    color: !control.enabled ? "transparent"
         : control.readOnly ? Colors.background.dp04 : Colors.background.dp00
    radius: control.radius
    border {
      width: Metrics.w1
      color: control.readOnly ? Colors.background.dp24
           : control.activeFocus ? Colors.primary.base
           : control.enabled ? Colors.background.dp12 : Colors.background.dp24
    }
  }

  onFocusChanged: if (focus) selectAll()

  Text {
    id: defaultTxt

    // Inside the field's padding, where typed text starts.
    anchors {
      fill: parent
      leftMargin: control.leftPadding
      rightMargin: control.rightPadding
      topMargin: control.topPadding
      bottomMargin: control.bottomPadding
    }
    verticalAlignment: Text.AlignVCenter
    color: Colors.foreground.medium
    font: Fonts.body
    visible: !(control.activeFocus || control.text)
  }
}
