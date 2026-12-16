import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Basic

import Styles 1.0

TextField {
  id: control

  property alias placeholder: defaultTxt.text
  property int radius: Metrics.r4

  implicitWidth: Metrics.w120
  implicitHeight: Metrics.h24
  leftPadding: Metrics.sp6
  rightPadding: Metrics.sp6
  topPadding: Metrics.sp4
  bottomPadding: Metrics.sp4
  clip: true
  color: control.readOnly ? Colors.foreground.medium : Colors.foreground.high
  font: Fonts.caption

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

  // Reveal the beginning on assignment, without binding the caret during editing or selection.
  onTextChanged: if (readOnly || !activeFocus) cursorPosition = 0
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
    font: control.font
    clip: true
    visible: !(control.activeFocus || control.text)
  }
}
