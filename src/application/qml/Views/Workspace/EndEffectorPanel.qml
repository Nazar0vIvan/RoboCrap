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
  signal tcpVisibilityRequested(bool visible)
  signal colletVisibilityRequested(bool visible)

  readonly property int axisLabelWidth: 15
  readonly property int inputWidth: Math.max(0, Math.min(72,
      Math.floor((scroll.availableWidth - 3 * root.axisLabelWidth - 2 * Metrics.sp8) / 3)))
  property list<string> drafts: []
  readonly property bool validDraft: root.drafts.length === 6
      && root.drafts.every(value => value.trim().length > 0 && isFinite(Number(value)))

  function formatReal(value) {
    if (value === undefined) return ""
    return (Math.abs(value) < 0.00005 ? 0 : value).toFixed(4)
  }
  function loadTcpDraft() {
    root.drafts = root.measuring ? [] : root.tcp.map(value => root.formatReal(value))
  }
  function editValue(index, value) {
    const values = root.drafts.slice()
    values[index] = value
    root.drafts = values
  }
  onTcpChanged: root.loadTcpDraft()
  // Reopening discards any unapplied spindle edits.
  onVisibleChanged: if (root.visible) root.loadTcpDraft()
  Component.onCompleted: root.loadTcpDraft()
  title: root.measuring ? qsTr("Probe End Effector") : qsTr("Spindle End Effector")
  implicitHeight: fields.implicitHeight + topPadding + bottomPadding

  DoubleValidator {
    id: tcpValidator
    locale: "C"
    decimals: 4
    notation: DoubleValidator.StandardNotation
  }

  component Divider: Rectangle {
    Layout.fillWidth: true
    implicitHeight: Metrics.w1
    color: Colors.background.dp24
  }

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
          spacing: 0
          Label {
            Layout.fillWidth: true
            text: measurement.modelData
            clip: true
            font: Fonts.body
            color: Colors.foreground.medium
          }
          Label {
            Layout.fillWidth: true
            text: measurement.index === 0 ? root.measuringName
                  : root.formatReal(measurement.index === 1 ? root.ballDiameter : root.stylusLength)
            textFormat: Text.PlainText
            maximumLineCount: 1
            clip: true
            font: Fonts.body
            color: Colors.foreground.high
          }
        }
      }
      Divider { visible: root.measuring }
      Repeater {
        model: root.measuring ? 1 : 2
        delegate: ColumnLayout {
          id: pose
          required property int index
          readonly property bool collet: !root.measuring && pose.index === 0
          readonly property string frame: pose.collet ? qsTr("ER") : root.measuring ? qsTr("Probe TCP") : qsTr("Spindle TCP")
          Layout.fillWidth: true
          spacing: Metrics.sp10

          Label {
            Layout.fillWidth: true
            text: pose.collet ? qsTr("ER collet pose relative to flange")
                  : root.measuring ? qsTr("Ruby ball centre relative to flange") : qsTr("TCP pose relative to ER")
            textFormat: Text.PlainText
            clip: true
            font: Fonts.subtitle
            color: Colors.foreground.medium
          }
          GridLayout {
            Layout.fillWidth: false
            Layout.alignment: Qt.AlignLeft
            columns: 3
            columnSpacing: Metrics.sp8
            rowSpacing: Metrics.sp10
            Repeater {
              model: root.measuring ? 3 : 6
              delegate: QxHField {
                id: coordinate
                required property int index
                fixedLabelWidth: true
                labelWidth: root.axisLabelWidth
                labelText: "XYZABC"[coordinate.index]
                spacing: 0

                QxTextInput {
                  id: input
                  Layout.minimumWidth: root.inputWidth
                  Layout.preferredWidth: root.inputWidth
                  Layout.maximumWidth: root.inputWidth
                  readOnly: pose.collet || root.measuring
                  text: pose.collet ? root.formatReal(root.colletPose[coordinate.index])
                        : root.measuring ? root.formatReal(root.tcp[coordinate.index])
                        : root.drafts[coordinate.index] ?? ""
                  Accessible.name: qsTr("%1 %2, %3").arg(pose.frame).arg(coordinate.labelText)
                                   .arg(coordinate.index < 3 ? qsTr("mm") : qsTr("deg"))
                  validator: input.readOnly ? null : tcpValidator
                  onTextEdited: root.editValue(coordinate.index, input.text)
                  onEditingFinished: {
                    if (!input.readOnly && input.acceptableInput)
                      root.editValue(coordinate.index, root.formatReal(Number(input.text)))
                  }
                }
              }
            }
          }
          QxHField {
            Layout.fillWidth: false
            Layout.alignment: Qt.AlignLeft
            labelText: qsTr("Visible")
            QxCheckBox {
              enabled: pose.collet || root.tcp.length === 6
              checked: enabled && (pose.collet ? root.colletVisible : root.tcpVisible)
              opacity: enabled ? 1 : Colors.states.disabled
              Accessible.name: qsTr("%1 frame visible").arg(pose.frame)
              onClicked: {
                if (pose.collet) root.colletVisibilityRequested(checked)
                else root.tcpVisibilityRequested(checked)
              }
            }
          }
          Divider {}
        }
      }
      QxButton.ActionRow {
        Layout.topMargin: Metrics.sp12
        QxButton {
          text: qsTr("Apply")
          enabled: root.measuring || (root.applyAvailable && root.validDraft)
          onClicked: {
            if (root.measuring) {
              root.closeRequested()
              return
            }
            const values = root.drafts.map((value, index) => {
              const entered = Number(value)
              return index < root.tcp.length && entered === Number(root.formatReal(root.tcp[index]))
                  ? root.tcp[index] : entered
            })
            // ER fields are read-only: display rounding must not alter the stored ER transform.
            root.posesRequested(root.colletPose, values)
          }
        }
        QxButton {
          text: qsTr("Cancel")
          neutral: true
          onClicked: root.closeRequested()
        }
      }
    }
  }
}
