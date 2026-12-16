import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Basic
import QtQuick.Layouts

import Styles 1.0

Button {
  id: control

  // The longest caption of a button whose text toggles; the button keeps that width in every state.
  property string reservedText: ""
  property bool neutral: false

  component ActionRow: RowLayout {
    Layout.fillWidth: false
    Layout.alignment: Qt.AlignLeft
    Layout.leftMargin: Metrics.sp8
    Layout.rightMargin: Metrics.sp8
    spacing: Metrics.sp8
  }

  checkable: false
  hoverEnabled: true
  font: Fonts.body
  horizontalPadding: Metrics.sp8
  verticalPadding: Metrics.sp6
  opacity: enabled ? 1 : Colors.overlays.disabled
  implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                          Math.max(implicitContentWidth, Math.ceil(reservedMetrics.advanceWidth))
                          + leftPadding + rightPadding)

  background: Rectangle {
    radius: control.neutral ? Metrics.r4 : Metrics.r6
    color: control.neutral || control.checked
           ? (control.down ? Colors.background.dp00 : control.hovered ? Colors.primary.transparent
              : control.checked ? Colors.background.dp04 : Colors.background.dp16)
           : control.down ? Colors.secondary.dark : control.hovered ? Colors.secondary.light : Colors.secondary.base
    border.color: control.visualFocus ? Colors.primary.light
                  : control.neutral || control.checked ? Colors.foreground.high : Colors.secondary.dark
  }
  contentItem: Text {
    text: control.text
    clip: true
    color: control.neutral || control.checked ? Colors.foreground.high : Colors.background.dp00
    horizontalAlignment: implicitWidth > width ? Text.AlignLeft : Text.AlignHCenter
    verticalAlignment: Text.AlignVCenter
    font: control.font
  }

  TextMetrics {
    id: reservedMetrics
    font: control.font
    text: control.reservedText
  }
}
