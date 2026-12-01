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
  property var preview: ({})
  property string error: ""

  function loadFile(file: url) {
    setPreview(threePlanes ? App.Calibration.previewGaugeFile(file) : App.Calibration.previewSphereFile(file))
  }
  function setPreview(result: var) {
    preview = result
    error = result.error ?? ""
  }
  Component.onCompleted: {
    if (workpiece) setPreview(App.Calibration.openWorkpiece(targetId))
    else loadFile("")
  }
  Connections {
    target: App.Calibration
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
    onAccepted: root.setPreview(App.Calibration.selectWorkpieceCad(selectedFile))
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
      text: root.workpiece ? field.path.substring(field.path.lastIndexOf("/") + 1) : field.path
      Accessible.name: field.label
      ToolTip.visible: hovered && field.path.length > 0
      ToolTip.text: field.path
    }
    QxToolButton {
      imageSource: "qrc:/icons/folder_full.svg"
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
    Label { text: row.label; font: Fonts.body; color: Colors.foreground.high }
    Item { Layout.fillWidth: true }
    Label { text: row.value; font: Fonts.caption; color: Colors.foreground.medium }
  }
  Repeater {
    model: root.threePlanes ? ["XPlane", "YPlane", "ZPlane"] : []
    delegate: ValueRow {
      required property int index
      required property string modelData
      readonly property var plane: root.preview.planes?.[index]
      iconSource: root.workpiece ? "qrc:/icons/" + modelData.toLowerCase() + ".svg" : ""
      label: qsTr("%1 · %2 points").arg(modelData).arg(plane?.count ?? 0)
      value: plane?.rms !== undefined ? qsTr("RMS %1 mm").arg(plane.rms.toFixed(4)) : "—"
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
    Layout.fillWidth: true
    Layout.minimumWidth: 0
    Layout.preferredHeight: metrics.height
    FontMetrics { id: metrics; font: Fonts.caption }
    text: root.error
    color: Colors.maxColor
    font: Fonts.caption
    elide: Text.ElideRight
    ToolTip.visible: hover.hovered && truncated
    ToolTip.text: text
    HoverHandler { id: hover }
  }
  RowLayout {
    Layout.fillWidth: true
    QxButton {
      Layout.fillWidth: true
      text: qsTr("Apply")
      enabled: root.threePlanes ? !!root.preview.ready : !!root.preview.count
      onClicked: {
        const failure = root.threePlanes ? App.Calibration.applyGaugePlacement() : App.Calibration.applySpherePlacement()
        if (!failure) root.closed()
        else {
          if (root.workpiece) root.preview = Object.assign({}, root.preview, { ready: false })
          root.error = failure
        }
      }
    }
    QxButton {
      Layout.fillWidth: true
      id: cancelButton
      text: qsTr("Cancel")
      background: Rectangle {
        radius: Metrics.r6
        color: cancelButton.down ? Colors.background.dp04 : Colors.background.dp01
        border.color: cancelButton.visualFocus ? Colors.primary.light : Colors.background.dp24
      }
      contentItem: Label {
        text: cancelButton.text
        font: cancelButton.font
        color: Colors.foreground.high
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
      }
      onClicked: root.closed()
    }
  }
  Item { Layout.fillHeight: true }
}
