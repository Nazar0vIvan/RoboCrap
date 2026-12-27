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
  minimumWidth: !scan ? 400 : sphere ? 404 : 416
  minimumHeight: !scan ? 328 : sphere ? 248 : 308
  maximumWidth: minimumWidth
  maximumHeight: minimumHeight

  component ResultText: Label {
    textFormat: Text.PlainText
    color: Colors.foreground.high
    font: Fonts.body
    clip: true
  }

  component Divider: Rectangle {
    Layout.fillWidth: true
    implicitHeight: Metrics.w1
    color: Colors.background.dp24
  }

  ColumnLayout {
    anchors.fill: parent
    anchors.margins: Metrics.sp20
    spacing: Metrics.sp0

    ResultText {
      visible: root.scan
      Layout.fillWidth: true
      Layout.minimumWidth: 0
      Layout.preferredHeight: Metrics.h24
      text: root.targetName
      font: Fonts.subtitle
      Accessible.name: text
    }

    Divider { visible: root.scan }

    RowLayout {
      visible: root.scan
      Layout.fillWidth: true
      Layout.fillHeight: false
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

          ResultText {
            font: Fonts.subtitle
            width: section.width
            height: Metrics.sp36
            verticalAlignment: Text.AlignVCenter
            text: section.relative
                  ? (root.sphere ? qsTr("Displacement in previous {S}") : qsTr("Displacement in previous {W}"))
                  : (root.sphere ? qsTr("Fitted centre in {B}") : qsTr("Fitted frame in {B}"))
          }

          Repeater {
            model: section.relative ? root.displacement : root.fitted
            delegate: QxHField {
              id: axisRow
              required property int index
              required property real modelData
              width: section.width
              height: Metrics.sp20
              fixedLabelWidth: true
              labelWidth: Metrics.w24
              labelText: (section.relative ? "Δ" : "") + "XYZABC"[axisRow.index]

              ResultText {
                Layout.fillWidth: true
                rightPadding: Metrics.sp36
                horizontalAlignment: implicitWidth > width ? Text.AlignLeft : Text.AlignRight
                text: {
                  const value = Math.abs(axisRow.modelData) < 0.00005 ? 0 : axisRow.modelData
                  return (value >= 0 ? "+" : "") + value.toFixed(4) + (axisRow.index < 3 ? " mm" : "°")
                }
              }
            }
          }
        }
      }
    }

    Column {
      id: calibrationRows
      visible: !root.scan
      Layout.fillWidth: true
      Layout.preferredWidth: 0
      Layout.preferredHeight: 9 * Metrics.sp20

      Repeater {
        model: root.rows
        delegate: RowLayout {
          id: resultRow
          required property var modelData
          width: calibrationRows.width
          height: Metrics.sp20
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
          }
        }
      }
    }

    Divider { Layout.topMargin: Metrics.sp8 }

    ResultText {
      Layout.fillWidth: true
      Layout.fillHeight: true
      Layout.topMargin: Metrics.sp10
      verticalAlignment: Text.AlignTop
      text: !root.scan ? qsTr("Reassign the ball centre, sphere centre and effective radii\nbased on the calibration results?")
                       : root.sphere ? qsTr("Apply this centre and recalculate affected Planar Scan paths?")
                                     : qsTr("Apply this frame and recalculate its Planar Scan path, if saved?")
    }

    QxButton.ActionRow {
      Layout.fillWidth: true
      Layout.fillHeight: false

      Flickable {
        id: errorView
        Layout.fillWidth: true
        Layout.preferredHeight: reassign.implicitHeight
        contentWidth: width
        contentHeight: errorText.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        ScrollBar.vertical: ScrollBar { id: errorScroll }

        ResultText {
          id: errorText
          width: Math.max(0, errorView.width - errorScroll.implicitWidth)
          text: root.error
          color: Colors.maxColor
          wrapMode: Text.Wrap
          onTextChanged: errorView.contentY = 0
        }
      }

      QxButton {
        id: reassign
        text: qsTr("Reassign")
        onClicked: root.reassignRequested()
      }

      QxButton {
        text: qsTr("Cancel")
        neutral: true
        onClicked: root.close()
      }
    }
  }
}
