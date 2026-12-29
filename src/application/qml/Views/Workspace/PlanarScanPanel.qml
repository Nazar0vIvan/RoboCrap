pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import robocrap_qml_module 1.0 as App
import RoboCrap.Viewport3D 1.0 as Viewport3D
import Components 1.0
import Styles 1.0

QxPropertiesPanel {
  id: root

  required property App.SceneObject target
  required property bool pickingTarget
  required property bool generationAvailable
  readonly property var savedDefinition: root.target ? App.Scene.planarDefinition(root.target.objectId) : ({})
  property string draftRevision: ""
  property bool cadReady: false
  readonly property bool gridEnabled: !!root.target && root.cadReady && !root.pickingTarget
  property App.statusMessage placementStatus
  property App.statusMessage pickStatus
  property alias placementMessage: root.placementStatus.text
  property alias pickError: root.pickStatus.text
  property string gridMessage: ""
  property bool pickingFace: false
  property bool pickingPoints: false
  property list<int> invalidOffsets: []
  readonly property App.statusMessage status: {
    if (root.pickError) return root.pickStatus
    if (root.invalidPlane) return {text: qsTr("%1Plane: %2").arg(root.invalidPlane.axis).arg(root.invalidPlane.inputError),
                                   kind: App.Status.Error}
    if (root.pickingFace) return {text: qsTr("Pick a planar face for %1Plane.").arg(root.activePlane.axis), kind: App.Status.Guidance}
    if (root.pickingPoints) {
      const prompt = qsTr("Pick points to skip or restore · Esc to finish")
      return root.gridMessage ? {text: prompt + " · " + root.gridMessage, kind: App.Status.Error}
                              : {text: prompt, kind: App.Status.Guidance}
    }
    return root.gridMessage ? {text: root.gridMessage, kind: App.Status.Error} : root.placementStatus
  }
  readonly property string message: root.status.text
  readonly property int pickColumn: Metrics.sp40 + Metrics.w1
  readonly property int gridRightMargin: Math.min(root.pickColumn, Math.max(0, scroll.availableWidth - 230))
  signal pickRequested()
  signal generateRequested(var draft)
  signal cancelRequested()

  readonly property int maxUnits: 2147483647
  readonly property int unitsPerMm: 1000
  function validAmount(amount: real, isPadding: bool): bool {
    return isPadding ? amount >= 0 && amount <= root.maxUnits / root.unitsPerMm
                    : Number.isInteger(amount) && amount >= 2 && amount <= root.maxUnits
  }

  component GridAxis: QtObject {
    property real spacing: 0
    property real count: 2
  }

  component PlaneDraft: QtObject {
    id: draft
    required property string axis
    property int faceIndex: 0
    property bool firstPickPending: true
    readonly property int defaultUCount: axis === "X" ? 4 : 2
    readonly property GridAxis u: GridAxis { count: draft.defaultUCount }
    readonly property GridAxis v: GridAxis {}
    property list<real> paddings: [0, 0, 0, 0]
    readonly property string inputError: {
      if (!root.validAmount(draft.u.count, false) || !root.validAmount(draft.v.count, false))
        return qsTr("Enter whole point counts from 2 to %1.").arg(root.maxUnits)
      if (!draft.paddings.every(mm => root.validAmount(mm, true)))
        return qsTr("Enter paddings from 0 to %1 mm with up to three decimals.").arg(String(root.maxUnits / root.unitsPerMm))
      return ""
    }
    property list<point> skipped: []
    property int selectedSkip: -1
  }

  readonly property list<PlaneDraft> planeDrafts: [
    PlaneDraft { id: xPlane; axis: "X" },
    PlaneDraft { axis: "Y" },
    PlaneDraft { axis: "Z" }
  ]
  property PlaneDraft activePlane: xPlane
  readonly property PlaneDraft invalidPlane: root.activePlane?.inputError ? root.activePlane
                                              : root.planeDrafts.find(slot => slot.inputError) ?? null

  function activatePlane(slot: PlaneDraft) {
    const startPicking = slot.faceIndex === 0 && slot.firstPickPending
    if (!root.showFace(slot.faceIndex, startPicking)) return
    if (startPicking) slot.firstPickPending = false
    root.activePlane = slot
    root.invalidOffsets = []
    root.syncGridSelection()
    Qt.callLater(root.refreshGrid)
  }

  function refreshGrid() {
    if (!root.gridEnabled) return
    const slot = root.activePlane
    if (!slot?.faceIndex) {
      root.gridMessage = ""
      return
    }
    const preview = root.previewGrid(slot)
    root.invalidOffsets = preview.invalid
    root.gridMessage = preview.message
  }

  function previewGrid(slot: PlaneDraft): var {
    const preview = Viewport3D.OccController.updatePlanarGrid(
        slot.inputError ? Qt.size(0, 0) : Qt.size(slot.u.count, slot.v.count), slot.inputError ? [] : slot.paddings.slice())
    slot.u.spacing = preview.spacing.width
    slot.v.spacing = preview.spacing.height
    return preview
  }

  function syncGridVisibility() {
    Viewport3D.OccController.setGridVisibility(showPoints.checked, root.planeDrafts.map(slot => slot.faceIndex))
  }

  function draftPlanes(): var {
    return root.planeDrafts.map(slot => ({
      faceIndex: slot.faceIndex,
      countsUV: [slot.u.count, slot.v.count],
      paddingsMmLeftTopBottomRight: slot.paddings.slice(),
      skippedUV: slot.skipped.map(point => [point.x, point.y])
    }))
  }

  function restoreFaces() {
    for (let i = 0; i < root.planeDrafts.length; ++i) {
      const slot = root.planeDrafts[i]
      const plane = root.savedDefinition.planes[i]
      slot.paddings = plane.paddingsMmLeftTopBottomRight
      slot.u.count = plane.countsUV[0]
      slot.v.count = plane.countsUV[1]
      slot.faceIndex = Number.isInteger(plane.faceIndex) && plane.faceIndex > 0 && plane.faceIndex <= root.maxUnits
                       ? plane.faceIndex : 0
      slot.skipped = plane.skippedUV.map(pair => Qt.point(pair[0], pair[1]))
    }
    const result = Viewport3D.OccController.restorePlanarGrids(root.savedDefinition)
    if (result.staleFaces) {
      root.cadReady = false
      Viewport3D.OccController.setPlanarScanTarget(0)
      for (const slot of root.planeDrafts) {
        slot.faceIndex = 0
        slot.skipped = []
      }
      root.pickStatus = {text: result.error, kind: App.Status.Error}
      return
    }
    if (result.error) root.placementStatus = {text: result.error, kind: App.Status.Error}
    else for (let i = 0; i < root.planeDrafts.length; ++i) {
      root.planeDrafts[i].u.spacing = result.spacing[i].width
      root.planeDrafts[i].v.spacing = result.spacing[i].height
    }
  }

  function showFace(index: int, picking: bool): bool {
    const wasPickingPoints = root.pickingPoints
    root.pickingPoints = false
    root.pickStatus = {text: Viewport3D.OccController.showPlanarFace(index, picking), kind: App.Status.Error}
    if (root.pickError.length > 0) {
      root.pickingPoints = wasPickingPoints
      return false
    }
    root.pickingFace = picking
    return true
  }

  function syncGridSelection() {
    const slot = root.activePlane
    const selected = slot.selectedSkip >= 0 ? slot.skipped[slot.selectedSkip] : Qt.point(0, 0)
    Viewport3D.OccController.setGridSelection(slot.skipped, selected, root.pickingPoints)
  }

  onPickingPointsChanged: root.syncGridSelection()

  function beginPointPicking(row: int) {
    const slot = root.activePlane
    if (!slot.faceIndex) {
      root.pickStatus = {text: qsTr("Assign a face before picking grid points."), kind: App.Status.Guidance}
      return
    }
    if (!root.pickingPoints && !root.showFace(slot.faceIndex, false)) return
    if (row >= 0 && row < slot.skipped.length && row !== slot.selectedSkip) {
      slot.selectedSkip = row
      if (root.pickingPoints) root.syncGridSelection()
    }
    root.pickingPoints = true
    exclusions.forceActiveFocus()
  }

  function removeSkip(row: int) {
    const slot = root.activePlane
    if (row < 0 || row >= slot.skipped.length) return
    if (slot.selectedSkip === row) slot.selectedSkip = -1
    else if (slot.selectedSkip > row) --slot.selectedSkip
    slot.skipped = slot.skipped.filter((point, index) => index !== row)
    root.syncGridSelection()
  }

  function outsidePointField(scenePos: point) {
    if (!exclusionField.visible || !scroll.contains(scroll.mapFromItem(null, scenePos))
        || !exclusionField.contains(exclusionField.mapFromItem(null, scenePos))) root.finishPointPicking()
  }

  function finishPointPicking() {
    root.pickStatus = {text: ""}
    root.pickingPoints = false
  }

  Shortcut {
    sequence: "Esc"
    enabled: root.pickingPoints
    autoRepeat: false
    onActivated: root.finishPointPicking()
  }
  Shortcut {
    sequence: "Del"
    enabled: root.pickingPoints && !(root.Window.window?.activeFocusItem instanceof TextInput)
    autoRepeat: false
    onActivated: root.removeSkip(root.activePlane.selectedSkip)
  }

  Connections {
    target: Viewport3D.OccController
    enabled: root.gridEnabled
    function onGridEditKeyPressed(key) {
      if (key === Qt.Key_Escape) root.finishPointPicking()
      else root.removeSkip(root.activePlane.selectedSkip)
    }
    function onGridPointPicked(index) {
      if (!root.pickingPoints) return
      if (index.x < 1) {
        root.finishPointPicking()
        return
      }
      root.pickStatus = {text: ""}
      const slot = root.activePlane
      const row = slot.skipped.findIndex(point => point.x === index.x && point.y === index.y)
      if (row >= 0) root.removeSkip(row)
      else {
        slot.skipped.push(index)
        root.syncGridSelection()
      }
    }
    function onFacePicked(index, error) {
      if (!root.pickingFace) return
      if (error.length > 0) {
        root.pickStatus = {text: error, kind: App.Status.Error}
        return
      }
      const slot = root.activePlane
      const other = root.planeDrafts.find(plane => plane !== slot && plane.faceIndex === index)
      if (other) {
        root.pickStatus = {text: qsTr("Face %1 is already assigned to %2Plane.").arg(index).arg(other.axis), kind: App.Status.Error}
        return
      }
      if (!root.showFace(index, false)) return
      if (slot.faceIndex !== index) {
        slot.selectedSkip = -1
        slot.skipped = []
        root.syncGridSelection()
      }
      slot.faceIndex = index
      root.syncGridVisibility()
      Qt.callLater(root.refreshGrid)
    }
  }

  function bindTarget() {
    if (!root.target || root.pickingTarget) return
    const objectId = root.target.objectId
    const revision = root.draftRevision || Viewport3D.OccController.cadModelSha256(objectId)
    const error = root.draftRevision ? App.Scene.cadBindingError(objectId, revision)
                  : revision ? "" : qsTr("Target CAD is unavailable. Pick again after loading.")
    root.cadReady = !error
    if (error) {
      root.pickStatus = {text: error, kind: App.Status.Error}
      return
    }
    App.Scene.setObjectVisible(root.target, true)
    Viewport3D.OccController.setPlanarScanTarget(objectId)
    let replayError = ""
    if (root.draftRevision) {
      // Pick released the viewport grids. The draft can still have unassigned faces.
      for (const slot of root.planeDrafts) {
        if (slot === root.activePlane || !slot.faceIndex) continue
        if (!root.showFace(slot.faceIndex, false)) {
          if (!replayError) replayError = root.pickError
          continue
        }
        Viewport3D.OccController.setGridSelection(slot.skipped, Qt.point(0, 0), false)
        const preview = root.previewGrid(slot)
        if (!replayError && preview.message) replayError = qsTr("%1Plane: %2").arg(slot.axis).arg(preview.message)
      }
    } else if (root.savedDefinition.planes) {
      root.restoreFaces()
      if (!root.cadReady) return
    }
    root.syncGridVisibility()
    root.activatePlane(root.activePlane)
    // A failed replay must not leave the last inactive grid's face selected.
    if (root.pickError && root.draftRevision) {
      const cleanup = Viewport3D.OccController.showPlanarFace(0, false)
      if (cleanup) root.pickError += " " + cleanup
    } else if (replayError) root.pickStatus = {text: replayError, kind: App.Status.Error}
    root.draftRevision = revision
  }

  Component.onCompleted: root.bindTarget()
  onPickingTargetChanged: {
    if (root.pickingTarget) {
      root.pickingFace = false
      root.pickingPoints = false
      Viewport3D.OccController.setPlanarScanTarget(0)
    } else root.bindTarget()
  }
  Connections {
    target: root.target
    function onPropertiesChanged() {
      if (!root.cadReady) root.bindTarget()
    }
  }

  title: qsTr("Planar Scan")
  leftPadding: Metrics.sp0
  rightPadding: Metrics.sp0
  spacing: Metrics.sp12 + Metrics.w2

  component Caption: Label {
    font: Fonts.subtitle
    color: Colors.foreground.medium
  }

  component PickRow: QxHField {
    id: pick
    Layout.fillWidth: true
    Layout.rightMargin: root.pickColumn - Metrics.sz24 - spacing
    fixedLabelWidth: true
    labelWidth: Metrics.sp40 + Metrics.w2
    required property string value
    required property string pickName
    property bool picking: false
    signal pickRequested()

    ProbePathPanel.Field {
      readOnly: true
      text: pick.value
      Accessible.name: pick.labelText
    }
    ProbePathPanel.PickButton {
      checked: pick.picking
      onClicked: pick.pickRequested()
      Accessible.name: pick.pickName
    }
  }

  component PlaneTool: QxToolButton {
    padding: Metrics.sp0
    radius: 0
    imageSize: Metrics.sz36 - 2 * Metrics.w1
    Accessible.name: text
  }

  component Divider: Rectangle {
    Layout.fillWidth: true
    implicitHeight: Metrics.w1
    color: Colors.background.dp24
  }

  component GridSpin: QxSpinBox {
    id: spin
    required property real amount
    property bool isPadding: false
    readonly property TextInput editor: spin.contentItem as TextInput
    // Keep the literal edit (including an empty field) while the numeric draft changes.
    property var pending: null
    readonly property bool inRange: root.validAmount(spin.amount, spin.isPadding)
    signal edited(real amount)

    Layout.fillWidth: true
    Layout.minimumWidth: 0
    locale: Qt.locale("C")
    from: spin.isPadding ? 0 : 2
    to: root.maxUnits
    stepSize: spin.isPadding ? root.unitsPerMm : 1
    value: spin.inRange ? Math.round(spin.amount * spin.stepSize) : spin.from
    live: false
    validator: null
    textFromValue: (value, locale) => spin.pending ?? String(spin.inRange ? value / spin.stepSize : spin.amount)
    // textEdited already updated the draft. Focus loss must not parse a rounded display back into it.
    valueFromText: (text, locale) => spin.value
    onValueModified: {
      spin.pending = null
      spin.edited(spin.value / spin.stepSize)
      Qt.callLater(root.refreshGrid)
    }
    Connections {
      target: spin.editor
      function onTextEdited() {
        const text = spin.editor.text
        spin.pending = text
        const complete = spin.isPadding ? /^(?:\d+|\d*\.\d{1,3})$/.test(text) : /^\d+$/.test(text)
        spin.edited(complete ? Number(text) : NaN)
        Qt.callLater(root.refreshGrid)
      }
      function onEditingFinished() {
        if (spin.inRange) spin.pending = null
      }
    }
  }

  component GridDirection: ColumnLayout {
    id: direction
    required property string axis
    required property GridAxis draft
    Layout.fillWidth: true
    spacing: Metrics.sp6

    Caption { text: qsTr("%1-direction · mm").arg(direction.axis) }
    RowLayout {
      Layout.fillWidth: true
      Layout.leftMargin: Metrics.w2
      Layout.rightMargin: root.gridRightMargin
      spacing: Metrics.sp8
      uniformCellSizes: true
      PlanarGridIconRow {
        iconSource: Icons.gridCount
        GridSpin {
          amount: direction.draft.count
          Accessible.name: qsTr("%1 point count").arg(direction.axis)
          onEdited: amount => direction.draft.count = amount
        }
      }
      PlanarGridIconRow {
        iconSource: Icons.gridSpacing
        ProbePathPanel.Field {
          readOnly: true
          text: direction.draft.spacing > 0 ? direction.draft.spacing.toFixed(4) : ""
          Accessible.name: qsTr("%1 distance in mm").arg(direction.axis)
        }
      }
    }
  }

  ScrollView {
    id: scroll
    Layout.fillWidth: true
    Layout.fillHeight: true
    Layout.minimumHeight: 0
    Layout.minimumWidth: 0
    Layout.preferredHeight: fields.implicitHeight
    Layout.maximumHeight: fields.implicitHeight
    clip: true
    contentWidth: availableWidth
    contentHeight: fields.implicitHeight
    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
    Component.onCompleted: (contentItem as Flickable).boundsBehavior = Flickable.StopAtBounds

    ColumnLayout {
      id: fields
      width: scroll.availableWidth
      spacing: Metrics.sp10

      ProbePathPanel.Fields {
        id: scanFields
        Layout.leftMargin: Metrics.sp10
        Layout.rightMargin: Metrics.sp12
        Layout.maximumWidth: Number.POSITIVE_INFINITY
        rowSpacing: Metrics.sp10
        labelColumnWidth: Metrics.w80 + Metrics.w2
        trailingColumnWidth: root.pickColumn
        target: root.target
        pickingTarget: root.pickingTarget
        onPickRequested: root.pickRequested()
        feedText: String(root.savedDefinition.searchFeedMmS ?? 1)
        QxComboBox {
          id: groupBox
          Layout.row: 1
          Layout.column: 1
          Layout.fillWidth: true
          Layout.minimumWidth: 0
          Accessible.name: qsTr("Group")
          model: ["G1", "G2"]
          currentIndex: [1, 2].indexOf(root.savedDefinition.group ?? 2)
        }
      }

      QxCollapsibleSection {
        Layout.fillWidth: true
        title: qsTr("Planes")
        enabled: root.gridEnabled
        RowLayout {
          Layout.fillWidth: true
          Layout.rightMargin: Math.min(root.pickColumn - Metrics.w2, Math.max(0, parent.width - implicitWidth))
          spacing: Metrics.sp10
          Repeater {
            model: root.planeDrafts
            delegate: PlaneTool {
              id: plane
              required property PlaneDraft modelData
              text: plane.modelData.axis + "Plane"
              imageSource: Icons.datumPlane(plane.modelData.axis)
              checked: root.activePlane === plane.modelData
              onClicked: {
                plane.forceActiveFocus()
                if (!root.activePlane.inputError) root.activatePlane(plane.modelData)
              }
            }
          }
          Item { Layout.fillWidth: true }
          PlaneTool {
            id: showPoints
            text: qsTr("Show points")
            imageSource: Icons.showPoints
            checkable: true
            onToggled: root.syncGridVisibility()
          }
        }
        PickRow {
          labelText: root.activePlane.axis + "Plane"
          value: root.activePlane.faceIndex ? qsTr("Face %1").arg(root.activePlane.faceIndex) : ""
          pickName: qsTr("Pick planar face")
          picking: root.pickingFace
          onPickRequested: root.showFace(root.activePlane.faceIndex, !root.pickingFace)
        }
      }

      QxCollapsibleSection {
        Layout.fillWidth: true
        title: qsTr("Scan grid")
        enabled: root.gridEnabled
        GridDirection { axis: "U"; draft: root.activePlane.u }
        Divider {}
        GridDirection { axis: "V"; draft: root.activePlane.v }
        Divider {}
        ColumnLayout {
          Layout.fillWidth: true
          spacing: Metrics.sp6
          Caption { text: qsTr("Paddings · mm") }
          GridLayout {
            Layout.fillWidth: true
            Layout.leftMargin: Metrics.w2
            Layout.rightMargin: root.gridRightMargin
            columns: 2
            uniformCellWidths: true
            columnSpacing: Metrics.sp8
            rowSpacing: Metrics.sp10
            Repeater {
              model: [{icon: Icons.paddingLeft, side: "−U"}, {icon: Icons.paddingTop, side: "+V"},
                      {icon: Icons.paddingBottom, side: "−V"}, {icon: Icons.paddingRight, side: "+U"}]
              delegate: PlanarGridIconRow {
                id: paddingRow
                required property int index
                required property var modelData
                iconSource: paddingRow.modelData.icon
                GridSpin {
                  isPadding: true
                  amount: root.activePlane.paddings[paddingRow.index]
                  Accessible.name: qsTr("%1 padding in mm").arg(paddingRow.modelData.side)
                  onEdited: amount => root.activePlane.paddings[paddingRow.index] = amount
                }
              }
            }
          }
        }
      }

      QxCollapsibleSection {
        Layout.fillWidth: true
        title: qsTr("Instances to Skip")
        enabled: root.gridEnabled
        spacing: Metrics.sp12
        PlanarGridIconRow {
          Layout.leftMargin: Metrics.w2
          Layout.rightMargin: root.gridRightMargin
          iconSource: Icons.skipInstance
          iconAlignment: Qt.AlignTop
          Rectangle {
            id: exclusionField
            Layout.fillWidth: true
            Layout.preferredHeight: Metrics.h24 * 4 + Metrics.sp4
            color: Colors.background.dp00
            radius: Metrics.r4
            border.color: root.pickingPoints ? Colors.primary.base : Colors.background.dp24
            TapHandler {
              enabled: !root.pickingPoints
              onTapped: root.beginPointPicking(-1)
            }
            ListView {
              id: exclusions
              anchors.fill: parent
              anchors.margins: Metrics.w1
              clip: true
              boundsBehavior: Flickable.StopAtBounds
              model: root.activePlane.skipped
              activeFocusOnTab: true
              currentIndex: root.activePlane.selectedSkip
              keyNavigationEnabled: false
              Keys.onUpPressed: if (exclusions.count) root.beginPointPicking(Math.max(0, root.activePlane.selectedSkip - 1))
              Keys.onDownPressed: if (exclusions.count) root.beginPointPicking(Math.min(exclusions.count - 1, root.activePlane.selectedSkip + 1))
              Keys.onDeletePressed: event => {
                if (!event.isAutoRepeat) root.removeSkip(root.activePlane.selectedSkip)
                event.accepted = true
              }
              Accessible.name: qsTr("Skipped grid indices")
              delegate: ItemDelegate {
                id: row
                required property point modelData
                required property int index
                width: ListView.view.width
                height: Metrics.h24
                padding: Metrics.sp4
                readonly property bool outOfRange: modelData.x > root.activePlane.u.count || modelData.y > root.activePlane.v.count
                readonly property bool offFace: !outOfRange && root.invalidOffsets.includes(
                    (modelData.y - 1) * root.activePlane.u.count + modelData.x - 1)
                text: "(%1,%2)".arg(modelData.x).arg(modelData.y)
                      + (outOfRange ? qsTr(" · outside grid counts") : offFace ? qsTr(" · off trimmed face") : "")
                font: Fonts.body
                contentItem: Text {
                  text: row.text
                  font: row.font
                  color: Colors.foreground.high
                  verticalAlignment: Text.AlignVCenter
                  clip: true
                }
                background: Rectangle {
                  color: row.index === root.activePlane.selectedSkip || row.hovered ? Colors.background.dp12 : Colors.background.dp00
                  border.color: row.visualFocus ? Colors.primary.base : color
                }
                onClicked: root.beginPointPicking(row.index)
              }
            }
          }
        }
      }
    }
  }

  Divider {
    Layout.leftMargin: Metrics.sp10
    Layout.rightMargin: Metrics.sp12
  }
  QxButton.ActionRow {
    contentRow: scanFields
    QxButton {
      text: qsTr("Generate")
      enabled: root.generationAvailable && root.gridEnabled && !root.invalidPlane && groupBox.currentIndex >= 0
               && scanFields.feedAcceptable
      onClicked: {
        forceActiveFocus()
        if (!enabled) return
        root.generateRequested({planes: root.draftPlanes(), group: groupBox.currentIndex + 1,
                                searchFeedMmS: scanFields.feedValue})
      }
    }
    QxButton {
      text: qsTr("Cancel")
      neutral: true
      onClicked: root.cancelRequested()
    }
  }
  Item { Layout.fillHeight: true; Layout.preferredHeight: 0 }
}
