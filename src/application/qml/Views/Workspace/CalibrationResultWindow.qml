pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

import Components 1.0
import Styles 1.0

Window {
  id: root

  required property bool scan
  required property string error
  property var rows: [] // {label, value} for Combined
  // Snapshot before show(): Reassign and native close clear the backend during dismissal.
  property string targetName
  property var fitted: []
  property var displacement: []
  readonly property bool sphere: scan && fitted.length === 3

  signal reassignRequested()
  signal dismissed()

  function present() {
    show()
    raise()
    requestActivate()
  }

  onClosing: root.dismissed()
  title: scan ? qsTr("Scan complete") : qsTr("Calibration complete")
  modality: Qt.ApplicationModal
  flags: Qt.Dialog
  color: Colors.background.dp00
  width: minimumWidth
  height: minimumHeight
  minimumWidth: 514
  minimumHeight: !scan ? 415 : sphere ? 322 : 406
  maximumWidth: minimumWidth
  maximumHeight: minimumHeight

  component ResultText: Label {
    textFormat: Text.PlainText
    color: Colors.foreground.high
    font.family: Fonts.body.family
    font.pixelSize: 18
  }

  ColumnLayout {
    anchors.fill: parent
    anchors.margins: Metrics.sp20
    spacing: Metrics.sp0

    ResultText {
      visible: root.scan
      Layout.fillWidth: true
      Layout.minimumWidth: 0
      Layout.preferredHeight: 37
      text: root.sphere ? qsTr("%1 centre in {B}").arg(root.targetName)
                        : qsTr("%1 frame in {B}").arg(root.targetName)
      font.bold: true
      elide: Text.ElideMiddle
      Accessible.name: text
    }

    Rectangle {
      visible: root.scan
      Layout.fillWidth: true
      Layout.preferredHeight: Metrics.w1
      color: Colors.background.dp24
    }

    RowLayout {
      visible: root.scan
      Layout.fillWidth: true
      Layout.fillHeight: true
      uniformCellSizes: true
      spacing: Metrics.sp0

      Repeater {
        model: root.scan ? 2 : 0
        delegate: Column {
          id: section
          required property int index
          readonly property bool relative: index === 1
          Layout.fillWidth: true
          Layout.preferredWidth: 0
          Layout.alignment: Qt.AlignBottom

          ResultText {
            id: columnTitle
            width: section.width
            height: 35
            text: section.relative
                  ? (root.sphere ? qsTr("Displacement in {B}") : qsTr("Displacement in previous {W}"))
                  : (root.sphere ? qsTr("Fitted centre") : qsTr("Fitted frame in {B}"))
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: Fonts.subtitle.pixelSize
          }

          Repeater {
            model: section.relative ? root.displacement : root.fitted
            delegate: QxHField {
              id: axisRow
              required property int index
              required property real modelData
              width: section.width
              height: 28
              fixedLabelWidth: true
              labelWidth: section.relative ? Metrics.sp40 : Metrics.w24
              labelText: (section.relative ? "Δ" : "") + "XYZABC"[axisRow.index]
              labelFont: columnTitle.font

              ResultText {
                Layout.fillWidth: true
                rightPadding: Metrics.sp24
                horizontalAlignment: Text.AlignRight
                text: (axisRow.modelData >= 0 ? "+" : "") + axisRow.modelData.toFixed(4)
                      + (axisRow.index < 3 ? " mm" : "°")
              }
            }
          }
        }
      }
    }

    ListView {
      id: calibrationRows
      visible: !root.scan
      Layout.fillWidth: true
      Layout.fillHeight: true
      Layout.minimumHeight: 0
      clip: true
      boundsBehavior: Flickable.StopAtBounds
      ScrollBar.vertical: ScrollBar { id: rowScroll }
      model: root.rows
      delegate: RowLayout {
        id: resultRow
        required property var modelData
        width: calibrationRows.width - rowScroll.implicitWidth
        height: Math.max(28, implicitHeight)
        spacing: Metrics.sp4

        ResultText {
          text: resultRow.modelData.label + ":"
          textFormat: Text.RichText
          Layout.alignment: Qt.AlignBaseline
        }

        ResultText {
          Layout.fillWidth: true
          Layout.minimumWidth: 0
          Layout.alignment: Qt.AlignBaseline
          text: resultRow.modelData.value
          fontSizeMode: Text.HorizontalFit
          minimumPixelSize: Fonts.title.pixelSize
          wrapMode: Text.Wrap
        }
      }
    }

    Flickable {
      id: errorView
      Layout.fillWidth: true
      Layout.preferredHeight: root.scan ? Metrics.h32 : Metrics.sp20
      contentHeight: errorText.implicitHeight
      boundsBehavior: Flickable.StopAtBounds
      clip: true
      ScrollBar.vertical: ScrollBar { id: errorScroll }

      Label {
        id: errorText
        width: errorView.width - errorScroll.implicitWidth
        text: root.error
        textFormat: Text.PlainText
        color: Colors.maxColor
        font: Fonts.body
        wrapMode: Text.Wrap
        onTextChanged: errorView.contentY = 0
      }
    }

    ResultText {
      Layout.fillWidth: true
      Layout.preferredHeight: root.scan ? Metrics.h24 : 2 * Metrics.h24
      text: !root.scan ? qsTr("Reassign the ball centre, sphere centre and effective radii based on the calibration results?")
                       : root.sphere ? qsTr("Apply this centre and recalculate affected Planar paths?")
                                     : qsTr("Apply this frame and recalculate affected Planar paths?")
      wrapMode: Text.WordWrap
    }

    RowLayout {
      Layout.fillWidth: false
      Layout.fillHeight: false
      Layout.alignment: Qt.AlignHCenter
      Layout.topMargin: Metrics.sp16
      spacing: Metrics.sp16

      QxButton {
        Layout.preferredWidth: 96
        Layout.preferredHeight: 39
        text: qsTr("Reassign")
        onClicked: root.reassignRequested()
      }

      QxButton {
        Layout.preferredWidth: 73
        Layout.preferredHeight: 39
        text: qsTr("Cancel")
        neutral: true
        onClicked: root.close()
      }
    }
  }
}
