import QtQuick
import QtQuick.Layouts
import Styles 1.0

QxPanel {
  panelColor: Colors.background.dp01 // "#181818"
  headerColor: Colors.background.dp08

  component ValueText: TextInput {
    Layout.fillWidth: true
    Layout.minimumWidth: 0
    clip: true
    readOnly: true
    selectByMouse: true
    onTextChanged: cursorPosition = 0
    selectionColor: Colors.primary.highlight
    selectedTextColor: Colors.foreground.high
    color: Colors.foreground.high
    font: Fonts.body
  }
}
