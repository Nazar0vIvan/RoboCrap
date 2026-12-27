import QtQuick
import QtQuick.Layouts
import Styles 1.0

RowLayout {
  id: iconRow
  required property url iconSource
  property int iconAlignment: Qt.AlignHCenter
  Layout.fillWidth: true
  spacing: Metrics.sp8

  Image {
    Layout.preferredWidth: Metrics.sz20
    Layout.preferredHeight: Metrics.sz20
    Layout.alignment: iconRow.iconAlignment
    source: iconRow.iconSource
    fillMode: Image.PreserveAspectFit
  }
}
