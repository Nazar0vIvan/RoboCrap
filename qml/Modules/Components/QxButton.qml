import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Basic

import Styles 1.0

Button {
  id: control

  // The longest caption of a button whose text toggles; the button keeps that width in every state.
  property string reservedText: ""
  property bool neutral: false

  checkable: false
  implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                          Math.max(implicitContentWidth, Math.ceil(reservedMetrics.advanceWidth))
                          + leftPadding + rightPadding)

  leftPadding: Metrics.sp12
  rightPadding: Metrics.sp12
  topPadding: Metrics.sp8
  bottomPadding: Metrics.sp8

  background: Rectangle {
    radius: control.neutral ? Metrics.r4 : Metrics.r6
    color: control.neutral ? (control.down ? Colors.background.dp04 : Colors.background.dp16)
                           : control.checked ? Colors.background.dp04 : Colors.secondary.base
    border.color: control.neutral || control.checked ? Colors.foreground.high : Colors.secondary.dark
    opacity: enabled ? (control.neutral || (control.hovered && !control.pressed) ? 1.0 : 0.9) : 0.4
  }
  contentItem: Text {
    text: control.text
    color: control.neutral || control.checked ? Colors.foreground.high : Colors.background.dp00
    horizontalAlignment: Text.AlignHCenter
    verticalAlignment: Text.AlignVCenter
    font: Fonts.body
  }

  TextMetrics {
    id: reservedMetrics
    font: Fonts.body
    text: control.reservedText
  }
}
