pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs as Dialogs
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
  readonly property bool workpiece: root.selectedObject?.kind === Backend.SceneObject.Workpiece
  readonly property bool fixture: root.selectedObject !== null
      && (root.selectedObject.kind === Backend.SceneObject.Sphere || root.selectedObject.kind === Backend.SceneObject.EndGauge)
  readonly property int labelColumnWidth: {
    if (root.workpiece) return Metrics.w80
    if (root.fixture) return 132
    const labels = root.selectedObject ? [qsTr("Name"), qsTr("Type"), qsTr("State"), qsTr("Source"),
        qsTr("Visible"), qsTr("Show Points"), qsTr("Show Normals")] : []
    for (const row of root.propertyRows)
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
  // Workpieces start with {cadFile, missing, message}; refresh when the panel reopens.
  readonly property var propertyRows: {
    if (!root.selectedObject) return root.edgeRows
    if (root.workpiece && !root.visible) return []
    const rows = root.selectedObject.properties
    if (root.selectedObject.kind !== Backend.SceneObject.ScanPath) return rows
    const job = Backend.JobController.selectedJobId
    return job ? [...rows, {label: qsTr("Sampled job"), value: job}] : rows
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

  component PropertyField: QxHField {
    Layout.fillWidth: true
    labelWidth: root.labelColumnWidth
    fixedLabelWidth: true
  }

  component PropertyValue: PropertyField {
    property alias valueText: valueLabel.text
    property alias valueColor: valueLabel.color

    QxPropertiesPanel.ValueText { id: valueLabel }
  }

  title: qsTr("Properties")
  leftPadding: root.workpiece ? Metrics.sp0 : Metrics.sp10
  rightPadding: leftPadding

  // Commit any pending edit to its original object before displaying another.
  onSelectedObjectChanged: {
    if (nameInput)
      nameInput.focus = false
  }
  onSelectionCountChanged: {
    if (nameInput && root.selectionCount !== 1)
      nameInput.focus = false
  }

  Dialogs.FileDialog {
    id: cadBrowse
    property double targetId: 0
    title: qsTr("Workpiece CAD model")
    nameFilters: [qsTr("STEP models (*.stp *.step *.STP *.STEP)")]
    onAccepted: Backend.Measuring.recoverWorkpieceCad(cadBrowse.targetId, cadBrowse.selectedFile)
  }

  Label {
    Layout.fillWidth: true
    visible: !root.selectedObject && root.selectionCount > 1
    text: qsTr("%1 objects selected.").arg(root.selectionCount)
    color: Colors.foreground.medium
    font: Fonts.body
    clip: true
  }

  ScrollView {
    id: propertiesScroll
    objectName: "propertiesScroll"
    Layout.fillWidth: true
    Layout.fillHeight: true
    clip: true
    Component.onCompleted: (contentItem as Flickable).boundsBehavior = Flickable.StopAtBounds
    contentWidth: availableWidth
    contentHeight: propertiesContent.visible
                   ? propertiesContent.implicitHeight + (stepMessage.visible ? stepMessage.implicitHeight : 0)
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
        font: root.calibrationRows.length > 0 ? Fonts.subtitle : Fonts.body
        clip: true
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
            clip: true
          }

          QxPropertiesPanel.ValueText {
            text: calibrationRow.modelData.value
          }
        }
      }
    }

    ColumnLayout {
      id: propertiesContent
      width: propertiesScroll.contentWidth
      visible: root.selectedObject !== null || root.edgeRows.length > 0
      spacing: root.workpiece ? Metrics.sp10 : Metrics.sp8

      ColumnLayout {
        Layout.fillWidth: true
        Layout.leftMargin: root.workpiece ? Metrics.sp10 : Metrics.sp0
        Layout.rightMargin: root.workpiece ? Metrics.sp12 : Metrics.sp0
        spacing: propertiesContent.spacing
        visible: root.selectedObject !== null

        PropertyField {
          labelText: qsTr("Name")

          QxTextInput {
            id: nameInput
            objectName: "objectNameEditor"

            property Backend.SceneObject editObject: null
            property string draftName: ""
            property bool modified: false

            Layout.fillWidth: true
            Layout.minimumWidth: 0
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

        PropertyValue {
          labelText: qsTr("Type")
          visible: !root.fixture
          valueText: root.selectedObject ? root.typeLabel(root.selectedObject.kind) : ""
        }

        PropertyValue {
          labelText: qsTr("State")
          valueColor: !root.workpiece ? Colors.foreground.high
                      : root.selectedObject?.classification === Backend.SceneObject.Rough ? Colors.secondary.base : Colors.primary.base
          valueText: !root.selectedObject ? ""
                     : root.selectedObject.classification === Backend.SceneObject.Rough ? qsTr("Rough")
                     : root.selectedObject.classification === Backend.SceneObject.Precise ? qsTr("Precise")
                     : qsTr("Not applicable")
        }

        PropertyField {
          visible: root.selectedObject !== null && !root.fixture && root.selectedObject.sourceUrl.toString().length > 0
          labelText: qsTr("Source")

          QxTextInput {
            objectName: "objectSourceField"
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            readOnly: true
            text: root.selectedObject ? root.selectedObject.sourceUrl.toString() : ""
            Accessible.name: qsTr("Source JSON")
          }
        }

        PropertyField {
          labelText: qsTr("Visible")

          QxCheckBox {
            objectName: "objectVisibilityCheckBox"
            checked: root.selectedObject ? root.selectedObject.visible : false
            padding: Metrics.sp0
            Accessible.name: qsTr("Object visible")

            onClicked: root.visibilityRequested(root.selectedObject, checked)
          }

          Item { Layout.fillWidth: true }
        }
      }

      PropertyField {
        visible: root.diagnosticControlsVisible || root.fixture
        labelText: qsTr("Show Points")

        QxCheckBox {
          objectName: "showPointsCheckBox"
          checked: root.showPoints
          Accessible.name: qsTr("Show Points")
          onClicked: root.pointsToggled(checked)
        }

        Item { Layout.fillWidth: true }
      }

      PropertyField {
        visible: root.diagnosticControlsVisible
        labelText: qsTr("Show Normals")

        QxCheckBox {
          objectName: "showNormalsCheckBox"
          checked: root.showNormals
          Accessible.name: qsTr("Show Normals")
          onClicked: root.normalsToggled(checked)
        }

        Item { Layout.fillWidth: true }
      }

      QxCollapsibleSection {
        Layout.fillWidth: true
        Layout.topMargin: Metrics.sp6
        visible: root.workpiece
        title: qsTr("Geometry")

        PropertyField {
          labelText: qsTr("CAD")
          RowLayout {
            Layout.fillWidth: true
            spacing: Metrics.sp6
            QxTextInput {
              Layout.fillWidth: true
              Layout.minimumWidth: 0
              readOnly: true
              text: root.propertyRows[0]?.cadFile ?? ""
              Accessible.name: qsTr("CAD file")
            }
            QxToolButton {
              Layout.preferredWidth: Metrics.w24
              Layout.preferredHeight: Metrics.h24
              imageSource: Icons.folder
              Accessible.name: qsTr("Browse for missing STEP file")
              enabled: root.propertyRows[0]?.missing === true
              onClicked: {
                cadBrowse.targetId = root.selectedObject.objectId
                cadBrowse.open()
              }
            }
          }
        }

        Repeater {
          model: root.workpiece ? root.propertyRows.slice(1) : []
          delegate: PropertyValue {
            id: workpieceRow
            required property var modelData
            labelText: workpieceRow.modelData.label ?? ""
            valueText: workpieceRow.modelData.value ?? ""
          }
        }

        // Wrap into the scroll extent, not the section's layout height.
        Item {
          Layout.fillWidth: true
          implicitHeight: Metrics.sp6

          QxPropertiesPanel.ValueText {
            id: stepMessage
            anchors.top: parent.bottom
            width: parent.width
            text: root.propertyRows[0]?.message ?? ""
            visible: text.length > 0
            color: Colors.maxColor
            wrapMode: TextInput.Wrap
          }
        }
      }

      Label {
        Layout.fillWidth: true
        Layout.topMargin: Metrics.sp8
        visible: !root.workpiece && root.selectedObject !== null && root.propertyRows.length > 0
        text: qsTr("Geometry")
        color: Colors.foreground.medium
        font: Fonts.subtitle
      }

      Repeater {
        model: root.workpiece ? [] : root.propertyRows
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
            Layout.fillWidth: true
            clip: true
            visible: !!geometryRow.modelData.heading
            text: geometryRow.modelData.heading ?? ""
            color: Colors.foreground.medium
            font: Fonts.subtitle
          }

          PropertyField {
            visible: geometryRow.toggle.length > 0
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
