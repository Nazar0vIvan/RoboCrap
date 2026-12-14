pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

import Components 1.0
import Styles 1.0
import robocrap_qml_module 1.0 as Backend

QxPropertiesPanel {
  id: root

  required property int selectionCount
  required property Backend.SceneObject selectedObject
  required property var edgeRows
  required property bool showPoints
  required property bool showNormals
  required property bool calibrationActive
  // Rows {label, value} of the last calibration result.
  required property var calibrationRows
  readonly property bool calibrationShown: root.calibrationActive && root.selectionCount === 0 && !root.edgeRows.length
  readonly property bool fixture: root.selectedObject !== null
      && (root.selectedObject.kind === Backend.SceneObject.Sphere || root.selectedObject.kind === Backend.SceneObject.EndGauge)
  readonly property int labelColumnWidth: {
    if (root.fixture) return 132
    const labels = root.selectedObject ? [qsTr("Name"), qsTr("Type"), qsTr("State"), qsTr("Source"),
        qsTr("Visible"), qsTr("Show Points"), qsTr("Show Normals")] : []
    for (const row of root.geometryRows)
      if (row.value !== undefined) labels.push(row.label)
    const measured = Math.max(root.selectedObject ? Metrics.w120 : Metrics.w80,
        ...labels.map(label => Math.ceil(labelMetrics.advanceWidth(label))))
    return Math.max(0, Math.min(measured, propertiesScroll.availableWidth - Metrics.sp8 - Metrics.w80))
  }

  FontMetrics {
    id: labelMetrics
    font: Fonts.body
  }
  readonly property bool diagnosticControlsVisible: root.selectedObject !== null
      && (root.selectedObject.kind === Backend.SceneObject.Plane
          || root.selectedObject.kind === Backend.SceneObject.Cylinder
          || root.selectedObject.kind === Backend.SceneObject.Cone
          || root.selectedObject.kind === Backend.SceneObject.Edge)
  // Rows built by the selected object: {label, value}, {message}, {separator} or {label, toggle}, where
  // toggle names the object's showBallCenterSphere or showCompensatedSphere property.
  readonly property var geometryRows: {
    if (!root.selectedObject) return root.edgeRows
    const rows = root.selectedObject.properties
    const job = Backend.MachiningPreparation.selectedJobId
    return root.selectedObject.kind === Backend.SceneObject.ScanPath && job
           ? [...rows, {label: qsTr("Sampled job"), value: job}] : rows
  }

  signal renameRequested(Backend.SceneObject object, string name)
  signal visibilityRequested(Backend.SceneObject object, bool visible)
  signal sphereDisplayRequested(Backend.SceneObject object, bool ballCenter, bool compensated)
  signal pointsToggled(bool checked)
  signal normalsToggled(bool checked)

  function typeLabel(kind: int): string {
    switch (kind) {
      case Backend.SceneObject.Plane: return qsTr("Plane")
      case Backend.SceneObject.Cylinder: return qsTr("Cylinder")
      case Backend.SceneObject.Cone: return qsTr("Cone")
      case Backend.SceneObject.Edge: return qsTr("Edge")
      case Backend.SceneObject.ScanPath: return qsTr("Scan path")
      case Backend.SceneObject.MachiningPath: return qsTr("Machining path")
      case Backend.SceneObject.Workpiece: return qsTr("STEP workpiece")
      case Backend.SceneObject.CalibrationPath: return qsTr("Calibration path")
      default: return ""
    }
  }

  // Selectable plain text, single-line by default.
  component ValueText: TextEdit {
    Layout.fillWidth: true
    Layout.minimumWidth: 0
    clip: true
    readOnly: true
    selectByMouse: true
    textFormat: TextEdit.PlainText
    wrapMode: TextEdit.NoWrap
    selectionColor: Colors.primary.highlight
    selectedTextColor: Colors.foreground.high
    color: Colors.foreground.high
    font: Fonts.body
  }

  component PropertyValue: QxHField {
    property alias valueText: valueLabel.text

    Layout.fillWidth: true
    labelWidth: root.labelColumnWidth
    fixedLabelWidth: true
    labelElide: Text.ElideRight

    ValueText {
      id: valueLabel
      Layout.minimumHeight: root.fixture ? Metrics.sz16 : 0
      font: root.fixture && labelMetrics.advanceWidth(valueLabel.text)
            > propertiesScroll.availableWidth - root.labelColumnWidth - Metrics.sp8
            ? Fonts.caption : Fonts.body
      wrapMode: root.fixture ? TextEdit.WordWrap : TextEdit.NoWrap
    }
  }

  title: qsTr("Properties")

  // Commit any pending edit to its original object before displaying another.
  onSelectedObjectChanged: {
    if (nameInput)
      nameInput.focus = false
  }
  onSelectionCountChanged: {
    if (nameInput && root.selectionCount !== 1)
      nameInput.focus = false
  }

  Label {
    Layout.fillWidth: true
    visible: !root.selectedObject && root.selectionCount > 1
    text: qsTr("%1 objects selected.").arg(root.selectionCount)
    color: Colors.foreground.medium
    font: Fonts.body
    wrapMode: Text.NoWrap
  }

  ScrollView {
    id: propertiesScroll
    objectName: "propertiesScroll"
    Layout.fillWidth: true
    Layout.fillHeight: true
    clip: true
    Component.onCompleted: (contentItem as Flickable).boundsBehavior = Flickable.StopAtBounds
    contentWidth: availableWidth
    contentHeight: propertiesContent.visible ? propertiesContent.implicitHeight
                   : root.calibrationShown ? calibrationContent.implicitHeight : 0
    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
    ScrollBar.vertical.policy: propertiesContent.visible || root.calibrationShown ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff

    // Label above value: the result labels are too long for the label column.
    ColumnLayout {
      id: calibrationContent
      width: propertiesScroll.contentWidth
      visible: root.calibrationShown
      spacing: Metrics.sp8

      Label {
        Layout.fillWidth: true
        text: root.calibrationRows.length > 0 ? qsTr("Last calibration") : qsTr("No calibration result.")
        color: Colors.foreground.medium
        font: Fonts.body
      }

      Repeater {
        model: root.calibrationRows
        delegate: ColumnLayout {
          id: calibrationRow
          required property var modelData

          Layout.fillWidth: true
          spacing: Metrics.sp0

          Label {
            Layout.fillWidth: true
            text: calibrationRow.modelData.label
            textFormat: Text.RichText
            color: Colors.foreground.medium
            font: Fonts.body
            wrapMode: Text.Wrap
          }

          ValueText {
            text: calibrationRow.modelData.value
          }
        }
      }
    }

    ColumnLayout {
      id: propertiesContent
      width: propertiesScroll.contentWidth
      visible: root.selectedObject !== null || root.edgeRows.length > 0
      spacing: Metrics.sp8

      // General object properties.
      QxHField {
        Layout.fillWidth: true
        labelWidth: root.labelColumnWidth
        fixedLabelWidth: true
        labelText: qsTr("Name")
        visible: root.selectedObject !== null

        QxTextInput {
          id: nameInput
          objectName: "objectNameEditor"

          property Backend.SceneObject editObject: null
          property string draftName: ""
          property bool modified: false

          Layout.fillWidth: true
          Layout.minimumWidth: 0
          Layout.preferredWidth: Metrics.w120
          clip: true
          leftPadding: Metrics.sp6
          rightPadding: Metrics.sp6
          topPadding: Metrics.sp4
          bottomPadding: Metrics.sp4
          Accessible.name: qsTr("Object name")

          function commit() {
            if (!nameInput.modified)
              return
            nameInput.modified = false
            const name = nameInput.draftName.trim()
            if (name.length > 0)
              root.renameRequested(nameInput.editObject, name)
          }

          Binding {
            target: nameInput
            property: "text"
            value: root.selectedObject ? root.selectedObject.name : ""
            when: !nameInput.activeFocus
            restoreMode: Binding.RestoreNone
          }

          onTextEdited: {
            nameInput.editObject = root.selectedObject
            nameInput.draftName = nameInput.text
            nameInput.modified = true
          }
          onAccepted: {
            nameInput.commit()
            nameInput.focus = false
          }
          onEditingFinished: nameInput.commit()
          Keys.onEscapePressed: {
            nameInput.modified = false
            nameInput.focus = false
          }
        }
      }

      QxHField {
        Layout.fillWidth: true
        labelWidth: root.labelColumnWidth
        fixedLabelWidth: true
        labelText: qsTr("Type")
        visible: root.selectedObject !== null && !root.fixture

        Label {
          Layout.fillWidth: true
          Layout.minimumWidth: 0
          elide: Text.ElideRight
          text: root.selectedObject ? root.typeLabel(root.selectedObject.kind) : ""
          color: Colors.foreground.high
          font: Fonts.body
          wrapMode: Text.NoWrap
        }
      }

      QxHField {
        Layout.fillWidth: true
        labelWidth: root.labelColumnWidth
        fixedLabelWidth: true
        labelText: qsTr("State")
        visible: root.selectedObject !== null

        Label {
          Layout.fillWidth: true
          Layout.minimumWidth: 0
          elide: Text.ElideRight
          text: !root.selectedObject ? ""
                : root.selectedObject.classification === Backend.SceneObject.Rough ? qsTr("Rough")
                : root.selectedObject.classification === Backend.SceneObject.Precise ? qsTr("Precise")
                : qsTr("Not applicable")
          color: Colors.foreground.high
          font: Fonts.body
        }
      }

      QxHField {
        Layout.fillWidth: true
        visible: root.selectedObject !== null && !root.fixture && root.selectedObject.sourceUrl.toString().length > 0
        labelWidth: root.labelColumnWidth
        fixedLabelWidth: true
        labelText: qsTr("Source")

        QxTextInput {
          objectName: "objectSourceField"
          Layout.fillWidth: true
          Layout.minimumWidth: 0
          Layout.preferredWidth: Metrics.w120
          clip: true
          readOnly: true
          leftPadding: Metrics.sp6
          rightPadding: Metrics.sp6
          topPadding: Metrics.sp4
          bottomPadding: Metrics.sp4
          text: root.selectedObject ? root.selectedObject.sourceUrl.toString() : ""
          Accessible.name: qsTr("Source JSON")
        }
      }

      QxHField {
        Layout.fillWidth: true
        labelWidth: root.labelColumnWidth
        fixedLabelWidth: true
        labelText: qsTr("Visible")
        visible: root.selectedObject !== null

        QxCheckBox {
          objectName: "objectVisibilityCheckBox"
          checked: root.selectedObject ? root.selectedObject.visible : false
          padding: Metrics.sp0
          Accessible.name: qsTr("Object visible")

          onClicked: root.visibilityRequested(root.selectedObject, checked)
        }

        Item { Layout.fillWidth: true }
      }

      QxHField {
        Layout.fillWidth: true
        visible: root.diagnosticControlsVisible || root.fixture
        labelWidth: root.labelColumnWidth
        fixedLabelWidth: true
        labelText: qsTr("Show Points")

        QxCheckBox {
          objectName: "showPointsCheckBox"
          enabled: !root.fixture || root.selectedObject.fixturePointCount > 0
          opacity: enabled ? 1 : Colors.overlays.disabled
          checked: root.showPoints
          Accessible.name: qsTr("Show Points")
          onClicked: root.pointsToggled(checked)
        }

        Item { Layout.fillWidth: true }
      }

      QxHField {
        Layout.fillWidth: true
        visible: root.diagnosticControlsVisible
        labelWidth: root.labelColumnWidth
        fixedLabelWidth: true
        labelText: qsTr("Show Normals")

        QxCheckBox {
          objectName: "showNormalsCheckBox"
          checked: root.showNormals
          Accessible.name: qsTr("Show Normals")
          onClicked: root.normalsToggled(checked)
        }

        Item { Layout.fillWidth: true }
      }

      Label {
        Layout.fillWidth: true
        Layout.topMargin: Metrics.sp8
        visible: root.selectedObject !== null && root.geometryRows.length > 0
        text: qsTr("Geometry")
        color: Colors.foreground.medium
        font: Fonts.body
      }

      Repeater {
        model: root.geometryRows
        delegate: ColumnLayout {
          id: geometryRow
          required property var modelData
          readonly property bool separator: geometryRow.modelData.separator === true
          readonly property string toggle: geometryRow.modelData.toggle ?? ""

          Layout.fillWidth: true
          spacing: Metrics.sp0

          Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: Metrics.w1
            visible: geometryRow.separator
            color: Colors.background.dp12
          }

          Label {
            visible: !!geometryRow.modelData.heading
            text: geometryRow.modelData.heading ?? ""
            color: Colors.foreground.medium
            font: Fonts.body
          }

          QxHField {
            Layout.fillWidth: true
            visible: geometryRow.toggle.length > 0
            labelWidth: root.labelColumnWidth
            fixedLabelWidth: true
            labelText: geometryRow.modelData.label ?? ""

            QxCheckBox {
              checked: root.selectedObject !== null
                       && (geometryRow.toggle === "showBallCenterSphere" ? root.selectedObject.showBallCenterSphere
                                                                         : root.selectedObject.showCompensatedSphere)
              padding: Metrics.sp0
              Accessible.name: qsTr("%1 visible").arg(geometryRow.modelData.label ?? "")
              onClicked: root.sphereDisplayRequested(root.selectedObject,
                  geometryRow.toggle === "showBallCenterSphere" ? checked : root.selectedObject.showBallCenterSphere,
                  geometryRow.toggle === "showCompensatedSphere" ? checked : root.selectedObject.showCompensatedSphere)
            }

            Item { Layout.fillWidth: true }
          }

          ValueText {
            visible: geometryRow.modelData.message !== undefined
            text: geometryRow.modelData.message ?? ""
            color: Colors.maxColor
            wrapMode: TextEdit.Wrap
          }

          PropertyValue {
            visible: geometryRow.modelData.value !== undefined
            labelText: geometryRow.modelData.label ?? ""
            valueText: geometryRow.modelData.value ?? ""
          }
        }
      }
    }
  }
}
