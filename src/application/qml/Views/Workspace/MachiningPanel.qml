pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import robocrap_qml_module 1.0 as Backend
import Components 1.0
import Styles 1.0

QxPropertiesPanel {
  id: root
  required property Backend.Machining coordinator
  required property string inputName
  property Backend.MachiningPath savedPath: null
  signal generateRequested()
  signal cancelRequested()
  readonly property bool external: root.coordinator.edgeName.length > 0
  property bool draftFlipAxis: false
  property var drafts: ({})
  readonly property var fields: ([
    {key: "chamferSize", label: qsTr("Chamfer size, mm"), min: 0},
    {key: "chamferAngle", label: qsTr("Chamfer angle, deg"), min: 0.000001, max: 89.999999, readOnly: root.external},
    {key: "stagingDistance", label: root.external ? qsTr("Staging clearance, mm") : qsTr("Axial distance from the hole, mm"), min: 0.000001}
  ].concat(root.external ? [
    {key: "leadInMm", label: qsTr("Lead-in span, mm"), min: 0.000001},
    {key: "leadOutMm", label: qsTr("Lead-out span, mm"), min: 0.000001}
  ] : [
    {key: "leadInClearance", label: qsTr("Lead-in axial clearance, mm"), min: 0.000001},
    {key: "leadOutClearance", label: qsTr("Lead-out axial clearance, mm"), min: 0.000001},
    {key: "leadInSpan", label: qsTr("Lead-in span, deg"), min: 0.000001, max: 360},
    {key: "leadOutSpan", label: qsTr("Lead-out span, deg"), min: 0.000001, max: 360}
  ], [
    {key: "machiningFeed", label: qsTr("Machining speed, mm/s"), min: 0.000001},
    {key: "accelerationDistanceFraction", label: qsTr("Acceleration/deceleration distance, %"), min: 0.0001, max: 100},
    {key: "transferFeed", label: qsTr("$VEL.CP, mm/s"), min: 0.000001},
    {key: "transferAcceleration", label: qsTr("$ACC.CP, mm/s²"), min: 0.000001},
    {key: "auxiliaryScale", label: qsTr("HOME PTP simulation, %"), min: 0.0001, max: 100}
  ]))
  readonly property bool validDraft: root.fields.every(field => {
    const text = root.drafts[field.key]
    const value = Number(text)
    return text !== undefined && String(text).trim().length > 0 && isFinite(value)
        && value >= field.min && (field.max === undefined || value <= field.max)
  })
  readonly property Backend.statusMessage status: {
    if (root.coordinator.error) return {text: root.coordinator.error, kind: Backend.Status.Error}
    const reason = root.coordinator.availabilityStatus
    if (reason.text) return reason
    if (!root.external && root.savedPath?.incompatibility)
      return {text: root.savedPath.incompatibility, kind: Backend.Status.Error}
    if (!root.validDraft) return {text: qsTr("Enter valid values in all fields."), kind: Backend.Status.Error}
    return {text: ""}
  }
  readonly property string message: root.status.text
  function isPercentage(key) {
    return key === "auxiliaryScale" || key === "accelerationDistanceFraction"
  }
  function beginEditing() {
    const values = {}
    for (const field of root.fields) {
      if (field.readOnly) { values[field.key] = "45"; continue }
      const value = root.coordinator.settings[field.key]
      // 8 decimals as the validator allows; drops the floating-point tail of value * 100 (7.000000000000001).
      values[field.key] = root.isPercentage(field.key) ? String(Number((value * 100).toFixed(8))) : String(value)
    }
    root.drafts = values
    root.draftFlipAxis = root.coordinator.settings.flipAxis
  }
  function edit(key, text) {
    const values = Object.assign({}, root.drafts)
    values[key] = text
    root.drafts = values
  }
  function updateSetting(key, value) {
    let settings = root.coordinator.settings
    settings[key] = value
    root.coordinator.settings = settings
  }
  function commitDraft() {
    if (!root.validDraft) return false
    let settings = root.coordinator.settings
    for (const field of root.fields) {
      if (field.readOnly) continue
      const value = Number(root.drafts[field.key])
      settings[field.key] = root.isPercentage(field.key) ? value / 100 : value
    }
    if (!root.external) settings.flipAxis = root.draftFlipAxis
    root.coordinator.settings = settings
    return true
  }
  function generateDraft() {
    if (root.commitDraft()) root.generateRequested()
  }
  function cancelEditing() {
    root.coordinator.closeEditor()
    root.cancelRequested()
  }
  function focusEditor() {
    scroll.contentItem.contentY = 0
    if (root.external) reverseTravelSwitch.forceActiveFocus()
    else fieldsRepeater.itemAt(0).focusEditor()
  }
  title: root.external ? qsTr("External chamfer") : qsTr("Internal chamfer")
  implicitHeight: 460
  ScrollView {
    id: scroll
    enabled: !root.external || !root.coordinator.calculating
    Layout.minimumHeight: 0
    Layout.fillWidth: true
    Layout.fillHeight: true
    clip: true
    Component.onCompleted: (contentItem as Flickable).boundsBehavior = Flickable.StopAtBounds
    contentWidth: availableWidth
    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
    ColumnLayout {
      id: fieldsColumn
      width: scroll.availableWidth
      spacing: Metrics.sp8
      Label {
        Layout.fillWidth: true
        text: root.external ? root.coordinator.edgeName : root.inputName.length ? root.inputName : qsTr("Select one hole edge or machining path.")
        textFormat: Text.PlainText
        maximumLineCount: 1
        clip: true
        color: Colors.foreground.high
        font: Fonts.body
      }
      RowLayout {
        Layout.fillWidth: true
        visible: root.external
        Label {
          Layout.fillWidth: true
          text: qsTr("Reverse travel direction")
          clip: true
          color: Colors.foreground.high
          font: Fonts.body
        }
        QxSwitch {
          id: reverseTravelSwitch
          isOn: root.coordinator.settings.reverseTravel
          Accessible.name: qsTr("Reverse travel direction")
          onClicked: root.updateSetting("reverseTravel", !isOn)
        }
      }
      RowLayout {
        Layout.fillWidth: true
        Label {
          Layout.fillWidth: true
          text: root.external ? qsTr("Flip tool axis") : qsTr("Flip outward direction")
          clip: true
          color: Colors.foreground.high
          font: Fonts.body
        }
        QxSwitch {
          isOn: root.external ? root.coordinator.settings.flipAxis : root.draftFlipAxis
          Accessible.name: root.external ? qsTr("Flip tool axis") : qsTr("Flip outward direction")
          onClicked: {
            if (root.external) root.updateSetting("flipAxis", !isOn)
            else root.draftFlipAxis = !root.draftFlipAxis
          }
        }
      }
      Repeater {
        id: fieldsRepeater
        model: root.fields
        delegate: ColumnLayout {
          id: field
          required property var modelData
          function focusEditor() { editor.forceActiveFocus() }
          Layout.fillWidth: true
          spacing: Metrics.sp4
          Label {
            Layout.fillWidth: true
            text: field.modelData.label
            clip: true
            color: Colors.foreground.medium
            font: Fonts.body
          }
          QxTextInput {
            id: editor
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            readOnly: field.modelData.readOnly === true
            text: root.drafts[field.modelData.key] ?? ""
            Accessible.name: field.modelData.label
            validator: DoubleValidator { locale: "C"; decimals: 8 }
            onTextEdited: root.edit(field.modelData.key, editor.text)
          }
        }
      }
      Label {
        Layout.fillWidth: true
        // Reserve both duration lines so the internal action row stays in place.
        Layout.preferredHeight: Metrics.h40
        text: root.savedPath ? qsTr("Dry Run: %1 s\nCentral path: %2 s")
              .arg(root.savedPath.duration.toFixed(3)).arg(root.savedPath.centralDuration.toFixed(3)) : ""
        clip: true
        color: Colors.foreground.medium
        font: Fonts.body
      }
    }
  }
  QxButton.ActionRow {
    parent: root.external ? scroll.parent : fieldsColumn
    QxButton {
      text: qsTr("Generate")
      enabled: root.coordinator.canGenerate && root.validDraft
      onClicked: root.generateDraft()
    }
    QxButton {
      text: qsTr("Cancel")
      neutral: true
      onClicked: root.cancelEditing()
    }
  }
}
