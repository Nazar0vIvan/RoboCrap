import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Basic
import QtQuick.Layouts

import Styles 1.0

Button {
  id: control

  // The longest caption of a button whose text toggles; the button keeps that width in every state.
  property alias reservedText: reservedMetrics.text
  property bool neutral: false

  component ActionRow: RowLayout {
    property Item contentRow
    Layout.fillWidth: false
    Layout.alignment: Qt.AlignLeft
    Layout.leftMargin: contentRow ? contentRow.Layout.leftMargin : 0
    Layout.rightMargin: contentRow ? contentRow.Layout.rightMargin : 0
    spacing: Metrics.sp8
  }

  checkable: false
  hoverEnabled: true
  font: Fonts.body
  horizontalPadding: Metrics.sp8
  verticalPadding: Metrics.sp6
  opacity: enabled ? 1 : Colors.states.disabled

  background: Rectangle {
    readonly property color baseColor: control.checked ? Colors.background.dp04
                                       : control.neutral ? Colors.background.dp16 : Colors.secondary.base
    implicitWidth: Math.ceil(reservedMetrics.advanceWidth) + control.leftPadding + control.rightPadding
    radius: control.neutral ? Metrics.r4 : Metrics.r6
    color: control.enabled && control.hovered && !control.pressed
           ? Qt.lighter(baseColor, Colors.states.hovered) : baseColor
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
  }
}
