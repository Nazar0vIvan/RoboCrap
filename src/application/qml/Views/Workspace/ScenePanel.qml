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
  required property bool preciseScanning

  signal selectionRequested(double objectId, bool additive)
  signal visibilityRequested(Backend.SceneObject object, bool visible)
  signal editPlanarRequested(double target)
  signal renameRequested(Backend.SceneObject object, string name)

  // Groups and expansion are browser state, not properties of scene objects.
  ListModel {
    id: groups
    ListElement { name: qsTr("Rough Geometry"); kind: "rough"; badge: "R"; expanded: true }
    ListElement { name: qsTr("Precise Geometry"); kind: "precise"; badge: "P"; expanded: true }
    ListElement { name: qsTr("Edges"); kind: "edges"; badge: ""; expanded: true }
    ListElement { name: qsTr("Scan Paths"); kind: "scanPaths"; badge: ""; expanded: true }
    ListElement { name: qsTr("Machining Paths"); kind: "machiningPaths"; badge: ""; expanded: true }
    ListElement { name: qsTr("Calibration"); kind: "calibration"; badge: ""; expanded: true }
  }

  function objectsForGroup(kind: string): var {
    return root.sceneModel.objects.filter(object => {
      if (root.sceneModel.calibrationObject(object) !== root.calibration) return false
      switch (kind) {
      case "rough": return object.kind !== Backend.SceneObject.Edge && object.classification === Backend.SceneObject.Rough
      case "precise": return object.kind !== Backend.SceneObject.Edge && object.classification === Backend.SceneObject.Precise
      case "edges": return object.kind === Backend.SceneObject.Edge
      case "scanPaths": return object.kind === Backend.SceneObject.ScanPath
      case "machiningPaths": return object.kind === Backend.SceneObject.MachiningPath
      case "calibration": return object.kind === Backend.SceneObject.Sphere
                                 || object.kind === Backend.SceneObject.EndGauge
                                 || object.kind === Backend.SceneObject.CalibrationPath
      default: return false
      }
    })
  }

  function objectIcon(kind: int): url {
    switch (kind) {
    case Backend.SceneObject.Plane: return "qrc:/icons/plane.svg"
    case Backend.SceneObject.Cylinder: return "qrc:/icons/cylinder.svg"
    case Backend.SceneObject.Cone: return "qrc:/icons/cone.svg"
    case Backend.SceneObject.Edge: return "qrc:/icons/edge.svg"
    case Backend.SceneObject.Sphere: return "qrc:/icons/sphere.svg"
    case Backend.SceneObject.Workpiece: return "qrc:/icons/rough.svg"
    case Backend.SceneObject.EndGauge: return "qrc:/icons/measuring.svg"
    case Backend.SceneObject.ScanPath:
    case Backend.SceneObject.MachiningPath:
    case Backend.SceneObject.CalibrationPath: return "qrc:/icons/path.svg"
    default: return ""
    }
  }

  title: qsTr("Scene")
  leftPadding: Metrics.w1
  rightPadding: Metrics.w1
  bottomPadding: Metrics.sp4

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
          required property string badge
          readonly property list<Backend.SceneObject> objects: root.objectsForGroup(group.kind)

          readonly property color objectColor: group.kind === "rough" ? Colors.secondary.base
                                              : group.kind === "precise" ? Colors.primary.base
                                              : group.kind === "edges" ? "#00C5C5"
                                              : Colors.minColor

          width: scroll.availableWidth
          visible: group.kind === "scanPaths" ? root.preciseScanning
                   : (group.kind === "calibration") === root.calibration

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
                source: "qrc:/icons/arrow_dropdown.svg"
                fillMode: Image.PreserveAspectFit
                rotation: group.expanded ? 0 : -90
              }

              Image {
                Layout.preferredWidth: Metrics.sz16
                Layout.preferredHeight: Metrics.sz16
                source: "qrc:/icons/folder_full.svg"
                fillMode: Image.PreserveAspectFit
              }

              Label {
                Layout.fillWidth: true
                text: group.name
                color: Colors.foreground.high
                font: Fonts.caption
                elide: Text.ElideRight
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
                readonly property string badge: objectRow.modelData.kind !== Backend.SceneObject.Edge ? group.badge
                                                : objectRow.modelData.classification === Backend.SceneObject.Rough ? "R"
                                                : objectRow.modelData.classification === Backend.SceneObject.Precise ? "P" : ""
                readonly property color iconColor: objectRow.badge === "R" ? Colors.secondary.base
                                                   : objectRow.badge === "P" ? Colors.primary.base : group.objectColor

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
                    text: objectRow.editing ? "" : objectRow.modelData.name
                    font: Fonts.caption
                    spacing: Metrics.sp8
                    display: AbstractButton.TextBesideIcon
                    icon.source: root.objectIcon(objectRow.modelData.kind)
                    icon.width: Metrics.sz16
                    icon.height: Metrics.sz16
                    // The sphere icon keeps its own colors.
                    icon.color: objectRow.modelData.kind === Backend.SceneObject.Sphere ? "transparent" : objectRow.iconColor
                    palette.text: objectRow.modelData.visible ? Colors.foreground.high : Colors.foreground.disabled

                    QxTextInput {
                      id: nameEditor
                      objectName: "sceneNameEditor"

                      anchors.left: parent.left
                      anchors.leftMargin: objectButton.leftPadding + Metrics.sz16 + objectButton.spacing
                      anchors.right: parent.right
                      anchors.rightMargin: objectButton.rightPadding
                      anchors.verticalCenter: parent.verticalCenter
                      visible: objectRow.editing
                      leftPadding: Metrics.sp4
                      rightPadding: Metrics.sp4
                      topPadding: Metrics.sp4
                      bottomPadding: Metrics.sp4
                      font: Fonts.caption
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

                  Label {
                    Layout.rightMargin: 4

                    text: objectRow.badge
                    color: objectRow.iconColor
                    font: Fonts.caption
                  }

                  ToolButton {
                    visible: objectRow.modelData.planarTarget !== 0
                    Layout.preferredWidth: Metrics.sz24
                    Layout.fillHeight: true
                    padding: Metrics.sp4
                    icon.source: "qrc:/icons/refine_frame.svg"
                    icon.width: Metrics.sz16
                    icon.height: Metrics.sz16
                    Accessible.name: qsTr("Edit %1").arg(objectRow.modelData.name)
                    onClicked: root.editPlanarRequested(objectRow.modelData.planarTarget)
                  }
                  ToolButton {
                    id: visibilityButton
                    objectName: "sceneVisibilityButton"

                    Layout.preferredWidth: Metrics.sz24
                    Layout.fillHeight: true
                    padding: Metrics.sp4
                    icon.source: "qrc:/icons/eye.svg"
                    icon.width: Metrics.sz16
                    icon.height: Metrics.sz16
                    icon.color: visibilityButton.down || !objectRow.modelData.visible
                                ? Colors.foreground.disabled : Colors.foreground.high
                    opacity: visibilityButton.hovered && !visibilityButton.down ? 0.75 : 1.0
                    Accessible.name: (objectRow.modelData.visible ? qsTr("Hide %1") : qsTr("Show %1")).arg(objectRow.modelData.name)

                    background: Rectangle {
                      color: "transparent"
                      border.width: visibilityButton.visualFocus ? Metrics.w1 : 0
                      border.color: Colors.primary.base
                    }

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
