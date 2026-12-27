pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Dialogs as Dialogs
import robocrap_qml_module 1.0 as App
import Components 1.0
import Styles 1.0

QxPropertiesPanel {
  id: root
  property bool gauge: false
  property bool workpiece: false
  property double targetId: 0
  readonly property bool threePlanes: gauge || workpiece
  title: workpiece ? qsTr("Locate Workpiece") : gauge ? qsTr("Locate EG22") : qsTr("Locate SPH25")
  signal closed()
  signal applyFailed(string reason)
  property var preview: ({})
  property string error: ""

  function loadFile(file: url) {
    setPreview(threePlanes ? App.Measuring.previewThreePlaneFile(file) : App.Measuring.previewSphereFile(file))
  }
  function setPreview(result: var) {
    preview = result
    error = result.error ?? ""
  }
  Component.onCompleted: {
    if (workpiece) setPreview(App.Measuring.openWorkpiece(targetId))
    else loadFile("")
  }
  Connections {
    target: App.Measuring
    function onWorkpiecePreviewChanged(result) {
      if (root.workpiece) root.setPreview(result)
    }
    function onAvailabilityChanged() {
      if (root.preview.waiting && root.gauge) root.loadFile("")
    }
  }

  Dialogs.FileDialog {
    id: browse
    title: root.workpiece ? qsTr("Workpiece rough measurements") : root.gauge ? qsTr("EG22 rough measurements") : qsTr("SPH25 rough measurements")
    nameFilters: [qsTr("JSON measurements (*.json)")]
    onAccepted: root.loadFile(selectedFile)
  }
  Dialogs.FileDialog {
    id: cadBrowse
    title: qsTr("Workpiece CAD model")
    nameFilters: [qsTr("STEP models (*.stp *.step *.STP *.STEP)")]
    onAccepted: root.setPreview(App.Measuring.selectWorkpieceCad(selectedFile))
  }

  Label {
    text: qsTr("Rough measurements")
    color: Colors.foreground.high
    font: Fonts.body
  }
  component FileRow: RowLayout {
    id: field
    required property string path
    required property string label
    signal browseRequested()
    Layout.fillWidth: true
    QxTextInput {
      Layout.fillWidth: true
      Layout.minimumWidth: 0
      readOnly: true
      text: field.path
      Accessible.name: field.label
    }
    QxToolButton {
      imageSource: Icons.folder
      Accessible.name: qsTr("Browse %1").arg(field.label)
      onClicked: field.browseRequested()
    }
  }
  FileRow {
    path: root.preview.file ?? ""
    label: qsTr("Rough measurements")
    onBrowseRequested: browse.open()
  }
  component ValueRow: RowLayout {
    id: row
    required property string label
    required property string value
    property url iconSource: ""
    Layout.fillWidth: true
    Image {
      visible: row.iconSource.toString().length > 0
      source: row.iconSource
      Layout.preferredWidth: Metrics.sz16
      Layout.preferredHeight: Metrics.sz16
      fillMode: Image.PreserveAspectFit
    }
    Label {
      Layout.fillWidth: true
      Layout.preferredWidth: 1
      text: row.label
      clip: true
      font: Fonts.body
      color: Colors.foreground.high
    }
    Label {
      Layout.fillWidth: true
      Layout.preferredWidth: 1
      text: row.value
      clip: true
      horizontalAlignment: implicitWidth > width ? Text.AlignLeft : Text.AlignRight
      font: Fonts.body
      color: Colors.foreground.medium
    }
  }
  Repeater {
    model: root.threePlanes ? ["X", "Y", "Z"] : []
    delegate: ValueRow {
      id: datum
      required property int index
      required property string modelData
      readonly property var plane: root.preview.planes?.[datum.index]
      iconSource: root.workpiece ? Icons.datumPlane(datum.modelData) : ""
      label: qsTr("%1 · %2 points").arg(datum.modelData + "Plane").arg(datum.plane?.count ?? 0)
      value: datum.plane?.rms !== undefined ? qsTr("RMS %1 mm").arg(datum.plane.rms.toFixed(4)) : "—"
    }
  }
  ValueRow {
    visible: !root.threePlanes
    label: qsTr("Sphere · %1 points").arg(root.preview.count ?? 0)
    value: root.preview.count ? qsTr("RMS %1 mm").arg(root.preview.rms.toFixed(4)) : "—"
  }
  ValueRow {
    visible: !root.threePlanes
    label: qsTr("Sphere diameter")
    value: root.preview.count ? qsTr("%1 mm").arg(root.preview.diameter.toFixed(2)) : "—"
  }
  ValueRow {
    label: qsTr("Ball radius")
    value: root.preview.ballRadius ? qsTr("%1 mm").arg(root.preview.ballRadius.toFixed(3)) : "—"
  }
  ValueRow {
    visible: root.gauge
    label: qsTr("CAD model")
    value: qsTr("EG22 (built-in)")
  }
  Label {
    visible: root.workpiece
    text: qsTr("CAD model")
    color: Colors.foreground.high
    font: Fonts.body
  }
  FileRow {
    visible: root.workpiece
    path: root.preview.cadFile ?? ""
    label: qsTr("CAD model")
    onBrowseRequested: cadBrowse.open()
  }
  ValueRow {
    visible: root.workpiece
    label: qsTr("Datum correspondence")
    value: qsTr("Native XYZ")
  }
  Label {
    id: errorLabel
    Layout.fillWidth: true
    Layout.minimumWidth: 0
    Layout.preferredHeight: metrics.height
    FontMetrics { id: metrics; font: errorLabel.font }
    text: root.error
    textFormat: Text.PlainText
    color: Colors.maxColor
    font: Fonts.body
    clip: true
  }
  QxButton.ActionRow {
    QxButton {
      text: qsTr("Apply")
      enabled: root.threePlanes ? !!root.preview.ready : !!root.preview.count
      onClicked: {
        const failure = root.threePlanes ? App.Measuring.applyThreePlanePlacement() : App.Measuring.applySpherePlacement()
        if (!failure) root.closed()
        else root.applyFailed(failure)
      }
    }
    QxButton {
      text: qsTr("Cancel")
      neutral: true
      onClicked: root.closed()
    }
  }
  Item { Layout.fillHeight: true }
}
