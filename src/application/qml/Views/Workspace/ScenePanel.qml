pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQml.Models

import Components 1.0
import Styles 1.0
import robocrap_qml_module 1.0 as Backend

QxPanel {
  id: root

  required property Backend.SceneModel sceneModel
  required property list<real> selectedObjectIds
  required property bool calibration
  required property bool measuring
  required property bool pathEditAvailable

  signal selectionRequested(double objectId, bool additive)
  signal visibilityRequested(Backend.SceneObject object, bool visible)
  signal editPathRequested(Backend.SceneObject path)
  signal renameRequested(Backend.SceneObject object, string name)

  // Groups and expansion are browser state, not properties of scene objects.
  ListModel {
    id: groups
    ListElement { name: qsTr("Rough Geometry"); kind: "rough"; expanded: true }
    ListElement { name: qsTr("Precise Geometry"); kind: "precise"; expanded: true }
    ListElement { name: qsTr("Edges"); kind: "edges"; expanded: true }
    ListElement { name: qsTr("Scan Paths"); kind: "scanPaths"; expanded: true }
    ListElement { name: qsTr("Machining Paths"); kind: "machiningPaths"; expanded: true }
    ListElement { name: qsTr("Calibration"); kind: "calibration"; expanded: true }
  }

  // An empty list keeps the group header; an absent key hides the group.
  readonly property var objectsForGroup: {
    const rows = root.calibration ? { rough: [], precise: [], scanPaths: [], calibration: [] }
               : root.measuring ? { rough: [], precise: [], edges: [], scanPaths: [] }
               : { precise: [], edges: [], machiningPaths: [] }
    root.sceneModel.objects.forEach(object => {
      let group
      switch (object.kind) {
      case Backend.SceneObject.Edge: group = "edges"; break
      case Backend.SceneObject.ScanPath: group = "scanPaths"; break
      case Backend.SceneObject.MachiningPath: group = "machiningPaths"; break
      case Backend.SceneObject.CalibrationPath: group = "calibration"; break
      default:
        if (object.classification === Backend.SceneObject.Rough) group = "rough"
        else if (object.classification === Backend.SceneObject.Precise) group = "precise"
        else return
      }
      if (rows[group] && Backend.WorkspaceController.acceptsObject(object)) rows[group].push(object)
    })
    return rows
  }

  function objectIcon(kind: int): url {
    switch (kind) {
    case Backend.SceneObject.Plane: return Icons.plane
    case Backend.SceneObject.Cylinder: return Icons.cylinder
    case Backend.SceneObject.Cone: return Icons.cone
    case Backend.SceneObject.Edge: return Icons.edge
    case Backend.SceneObject.Sphere: return Icons.sphere
    case Backend.SceneObject.Workpiece: return Icons.geo
    case Backend.SceneObject.EndGauge: return Icons.measuringMode
    case Backend.SceneObject.ScanPath:
    case Backend.SceneObject.MachiningPath:
    case Backend.SceneObject.CalibrationPath: return Icons.path
    default: return ""
    }
  }

  title: qsTr("Scene")
  leftPadding: Metrics.w1
  rightPadding: Metrics.w1
  bottomPadding: Metrics.sp4

  component RowIconButton: ToolButton {
    id: button
    property bool dimmed: false
    Layout.preferredWidth: Metrics.sz24
    Layout.fillHeight: true
    padding: Metrics.sp4
    icon.width: Metrics.sz16
    icon.height: Metrics.sz16
    icon.color: button.down || button.dimmed ? Colors.foreground.disabled : Colors.foreground.high
    opacity: button.hovered && !button.down ? 0.75 : 1.0
    background: Rectangle {
      color: "transparent"
      border.width: button.visualFocus ? Metrics.w1 : 0
      border.color: Colors.primary.base
    }
  }

  ScrollView {
    id: scroll

    readonly property real rowGutter: scroll.ScrollBar.vertical.implicitWidth + Metrics.sp4
    Layout.fillWidth: true
    Layout.fillHeight: true
    clip: true
    Component.onCompleted: (contentItem as Flickable).boundsBehavior = Flickable.StopAtBounds
    rightPadding: 0
    contentWidth: availableWidth
    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

    Column {
      width: scroll.availableWidth

      Repeater {
        model: groups

        delegate: Column {
          id: group

          required property int index
          required property string name
          required property string kind
          required property bool expanded
          readonly property list<Backend.SceneObject> objects: root.objectsForGroup[group.kind] ?? []

          readonly property color objectColor: group.kind === "rough" ? Colors.secondary.base
                                              : group.kind === "precise" ? Colors.primary.base
                                              : group.kind === "edges" ? "#00C5C5"
                                              : Colors.minColor

          width: scroll.availableWidth
          visible: root.objectsForGroup[group.kind] !== undefined

          ItemDelegate {
            id: groupButton

            width: group.width
            height: Metrics.h32
            padding: Metrics.sp4
            rightPadding: padding + scroll.rowGutter
            Accessible.name: group.name

            contentItem: RowLayout {
              spacing: Metrics.sp6

              Image {
                Layout.preferredWidth: Metrics.sz12
                Layout.preferredHeight: Metrics.sz12
                source: Icons.dropdown
                fillMode: Image.PreserveAspectFit
                rotation: group.expanded ? 0 : -90
              }

              Image {
                Layout.preferredWidth: Metrics.sz16
                Layout.preferredHeight: Metrics.sz16
                source: Icons.folder
                fillMode: Image.PreserveAspectFit
              }

              Label {
                Layout.fillWidth: true
                text: group.name
                color: Colors.foreground.high
                font: Fonts.subtitle
                clip: true
              }
            }

            background: Rectangle {
              color: groupButton.hovered ? Colors.background.dp04 : "transparent"
              border.width: groupButton.visualFocus ? Metrics.w1 : 0
              border.color: Colors.primary.base
            }

            onClicked: groups.setProperty(group.index, "expanded", !group.expanded)
          }

          Column {
            width: group.width
            visible: group.expanded

            Repeater {
              model: group.objects

              delegate: Rectangle {
                id: objectRow

                required property Backend.SceneObject modelData
                objectName: "sceneObject-" + objectRow.modelData.objectId

                property bool editing: false
                readonly property bool selected: root.selectedObjectIds.indexOf(objectRow.modelData.objectId) >= 0

                width: group.width
                height: Metrics.h32
                color: objectRow.selected ? Colors.background.dp06
                       : rowHover.hovered ? Colors.background.dp04 : "transparent"

                HoverHandler { id: rowHover }

                function beginRename() {
                  nameEditor.text = objectRow.modelData.name
                  objectRow.editing = true
                  nameEditor.forceActiveFocus()
                  nameEditor.selectAll()
                }

                function finishRename() {
                  if (!objectRow.editing)
                    return
                  objectRow.editing = false
                  const name = nameEditor.text.trim()
                  if (name.length > 0 && name !== objectRow.modelData.name)
                    root.renameRequested(objectRow.modelData, name)
                }

                RowLayout {
                  anchors.fill: parent
                  anchors.rightMargin: scroll.rowGutter
                  spacing: Metrics.sp0

                  ItemDelegate {
                    id: objectButton

                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumWidth: 0
                    leftPadding: Metrics.sp32
                    rightPadding: Metrics.sp4
                    topPadding: Metrics.sp0
                    bottomPadding: Metrics.sp0
                    Accessible.name: objectRow.modelData.name
                    Accessible.selected: objectRow.selected
                    spacing: Metrics.sp8
                    display: AbstractButton.TextBesideIcon
                    icon.source: root.objectIcon(objectRow.modelData.kind)
                    icon.width: Metrics.sz16
                    icon.height: Metrics.sz16
                    // The sphere icon keeps its own colors.
                    icon.color: objectRow.modelData.kind === Backend.SceneObject.Sphere ? "transparent" : group.objectColor
                    palette.text: objectRow.modelData.visible ? Colors.foreground.high : Colors.foreground.disabled

                    Label {
                      id: nameLabel
                      anchors.left: parent.left
                      anchors.leftMargin: objectButton.leftPadding + objectButton.icon.width + objectButton.spacing
                      anchors.right: parent.right
                      anchors.rightMargin: objectButton.rightPadding
                      anchors.verticalCenter: parent.verticalCenter
                      height: nameEditor.implicitHeight
                      text: objectRow.editing ? "" : objectRow.modelData.name
                      textFormat: Text.PlainText
                      font: nameEditor.font
                      color: objectButton.palette.text
                      verticalAlignment: Text.AlignVCenter
                      clip: true
                    }

                    QxTextInput {
                      id: nameEditor
                      objectName: "sceneNameEditor"

                      anchors.fill: nameLabel
                      visible: objectRow.editing
                      onAccepted: {
                        objectRow.finishRename()
                        objectButton.forceActiveFocus()
                      }
                      onEditingFinished: objectRow.finishRename()
                      Keys.onEscapePressed: {
                        objectRow.editing = false
                        objectButton.forceActiveFocus()
                      }
                    }

                    background: Rectangle {
                      color: "transparent"
                      border.width: objectButton.visualFocus ? Metrics.w1 : 0
                      border.color: Colors.primary.base
                    }

                    onClicked: root.selectionRequested(objectRow.modelData.objectId, false)
                    Keys.onPressed: event => {
                      if (event.key === Qt.Key_F2) {
                        objectRow.beginRename()
                        event.accepted = true
                      } else if (event.key === Qt.Key_Space && (event.modifiers & Qt.ControlModifier)) {
                        root.selectionRequested(objectRow.modelData.objectId, true)
                        event.accepted = true
                      }
                    }

                    MouseArea {
                      anchors.fill: parent
                      visible: !objectRow.editing
                      onClicked: mouse => {
                        objectButton.forceActiveFocus()
                        root.selectionRequested(objectRow.modelData.objectId, (mouse.modifiers & Qt.ControlModifier) !== 0)
                      }
                      onDoubleClicked: objectRow.beginRename()
                    }
                  }

                  RowIconButton {
                    visible: objectRow.modelData.kind === Backend.SceneObject.ScanPath
                             || objectRow.modelData.kind === Backend.SceneObject.MachiningPath
                    enabled: root.pathEditAvailable
                    dimmed: !enabled
                    icon.source: Icons.edit
                    Accessible.name: qsTr("Edit %1").arg(objectRow.modelData.name)
                    onClicked: root.editPathRequested(objectRow.modelData)
                  }
                  RowIconButton {
                    objectName: "sceneVisibilityButton"
                    icon.source: Icons.visibility
                    dimmed: !objectRow.modelData.visible
                    Accessible.name: (objectRow.modelData.visible ? qsTr("Hide %1") : qsTr("Show %1")).arg(objectRow.modelData.name)
                    onClicked: root.visibilityRequested(objectRow.modelData, !objectRow.modelData.visible)
                  }
                }
              }
            }
          }
        }
      }
    }
  }
}
