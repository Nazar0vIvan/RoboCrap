pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Components 1.0
import Styles 1.0

QxPropertiesPanel {
  id: root
  required property bool measuring
  property bool applyAvailable: true
  required property string measuringName
  required property real ballDiameter
  required property real stylusLength
  required property list<double> colletPose
  required property list<double> tcp
  required property bool tcpVisible
  required property bool colletVisible
  signal closeRequested()
  signal posesRequested(var colletValues, var tcpValues)
  signal measuringTcpRequested(var tcpValues)
  signal tcpVisibilityRequested(bool visible)
  signal colletVisibilityRequested(bool visible)

  property list<string> drafts: []
  readonly property bool validDraft: root.drafts.length === 6
      && root.drafts.every(value => value.trim().length > 0 && isFinite(Number(value)))

  function formatReal(value) {
    return (Math.abs(value) < 0.00005 ? 0 : value).toFixed(4)
  }
  function poseDraft(values) {
    const result = []
    for (let i = 0; i < 6; ++i)
      result.push(i < values.length ? root.formatReal(values[i]) : root.measuring ? "" : "0.0000")
    return result
  }
  function loadTcpDraft() {
    root.drafts = root.poseDraft(root.tcp)
  }
  function editValue(index, value) {
    const values = root.drafts.slice()
    values[index] = value
    root.drafts = values
  }
  onTcpChanged: root.loadTcpDraft()
  // Reopening shows the stored pose, not edits left unapplied at Close.
  onVisibleChanged: if (root.visible) root.loadTcpDraft()
  Component.onCompleted: root.loadTcpDraft()
  title: root.measuring ? qsTr("Measuring End Effector") : qsTr("Spindle End Effector")
  implicitHeight: fields.implicitHeight + topPadding + bottomPadding

  ScrollView {
    id: scroll
    Layout.fillWidth: true
    Layout.fillHeight: true
    clip: true
    Component.onCompleted: (contentItem as Flickable).boundsBehavior = Flickable.StopAtBounds
    contentWidth: availableWidth
    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
    ColumnLayout {
      id: fields
      width: scroll.availableWidth
      spacing: Metrics.sp8
      Repeater {
        model: root.measuring ? [qsTr("Name"), qsTr("Ruby ball diameter, mm"), qsTr("Stylus length, mm")] : []
        delegate: ColumnLayout {
          id: measurement
          required property int index
          required property string modelData
          Layout.fillWidth: true
          spacing: Metrics.sp4
          Label {
            Layout.fillWidth: true
            text: measurement.modelData
            wrapMode: Text.Wrap
            font: Fonts.caption
            color: Colors.foreground.medium
          }
          Label {
            Layout.fillWidth: true
            text: measurement.index === 0 ? root.measuringName
                  : root.formatReal(measurement.index === 1 ? root.ballDiameter : root.stylusLength)
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            font: Fonts.body
            color: Colors.foreground.high
          }
        }
      }
      Label {
        Layout.fillWidth: true
        visible: !root.measuring
        text: qsTr("ER collet pose relative to flange")
        wrapMode: Text.Wrap
        font: Fonts.caption
        color: Colors.foreground.medium
      }
      Repeater {
        model: 6
        delegate: QxHField {
          id: colletCoordinate
          required property int index
          Layout.fillWidth: true
          visible: !root.measuring
          labelWidth: Metrics.sp24
          labelText: ["X", "Y", "Z", "A", "B", "C"][colletCoordinate.index]
          QxTextInput {
            Layout.fillWidth: true
            Layout.preferredHeight: Metrics.h32
            Layout.minimumWidth: 0
            readOnly: true
            text: root.poseDraft(root.colletPose)[colletCoordinate.index]
            font: Fonts.caption
            Accessible.name: qsTr("ER %1").arg(colletCoordinate.labelText)
          }
          Label {
            text: colletCoordinate.index < 3 ? qsTr("mm") : qsTr("deg")
            font: Fonts.caption
            color: Colors.foreground.medium
          }
        }
      }
      QxHField {
        Layout.fillWidth: true
        visible: !root.measuring
        labelText: qsTr("ER trihedron")
        QxCheckBox {
          checked: root.colletVisible
          Accessible.name: qsTr("ER trihedron visible")
          onClicked: root.colletVisibilityRequested(checked)
        }
        Label {
          text: qsTr("Visible")
          color: Colors.foreground.high
          font: Fonts.body
        }
        Item { Layout.fillWidth: true }
      }
      Label {
        Layout.fillWidth: true
        text: root.measuring ? qsTr("Ruby ball centre relative to flange") : qsTr("TCP pose relative to ER")
        wrapMode: Text.Wrap
        font: Fonts.caption
        color: Colors.foreground.medium
      }
      Repeater {
        model: 6
        delegate: QxHField {
          id: coordinate
          required property int index
          Layout.fillWidth: true
          labelWidth: Metrics.sp24
          labelText: ["X", "Y", "Z", "A", "B", "C"][coordinate.index]
          QxTextInput {
            id: input
            Layout.fillWidth: true
            Layout.preferredHeight: Metrics.h32
            Layout.minimumWidth: 0
            text: root.drafts[coordinate.index] ?? ""
            font: Fonts.caption
            Accessible.name: qsTr("TCP %1").arg(coordinate.labelText)
            validator: DoubleValidator { locale: "C"; decimals: 4; notation: DoubleValidator.StandardNotation }
            onTextEdited: root.editValue(coordinate.index, input.text)
            onEditingFinished: {
              if (input.acceptableInput)
                root.editValue(coordinate.index, root.formatReal(Number(input.text)))
            }
          }
          Label {
            text: coordinate.index < 3 ? qsTr("mm") : qsTr("deg")
            font: Fonts.caption
            color: Colors.foreground.medium
          }
        }
      }
      QxHField {
        Layout.fillWidth: true
        visible: !root.measuring
        labelText: qsTr("TCP trihedron")
        QxCheckBox {
          checked: root.tcpVisible
          enabled: root.tcp.length === 6
          Accessible.name: qsTr("TCP trihedron visible")
          onClicked: root.tcpVisibilityRequested(checked)
        }
        Label {
          text: qsTr("Visible")
          color: Colors.foreground.high
          font: Fonts.body
        }
        Item { Layout.fillWidth: true }
      }
      RowLayout {
        Layout.fillWidth: true
        QxButton {
          text: qsTr("Apply")
          enabled: root.applyAvailable && root.validDraft
          onClicked: {
            const values = root.drafts.map((value, index) => {
              const entered = Number(value)
              return index < root.tcp.length && entered === Number(root.formatReal(root.tcp[index]))
                  ? root.tcp[index] : entered
            })
            if (root.measuring) root.measuringTcpRequested(values)
            // ER fields are read-only: display rounding must not alter the stored ER transform.
            else root.posesRequested(root.colletPose, values)
          }
        }
        QxButton {
          text: qsTr("Close")
          onClicked: root.closeRequested()
        }
      }
    }
  }
}
