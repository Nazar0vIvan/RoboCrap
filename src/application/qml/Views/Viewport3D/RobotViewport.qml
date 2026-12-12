import QtQuick

import Styles 1.0
import RoboCrap.Viewport3D 1.0 as Viewport3D

Item {
  id: root

  Rectangle {
    id: frame
    anchors.fill: parent

    color: Colors.background.dp01
    border.color: Colors.background.dp12
    border.width: Metrics.w1

    WindowContainer {
      id: container

      x: frame.border.width
      y: frame.border.width
      width: Math.max(0, frame.width - 2 * frame.border.width)
      height: Math.max(0, frame.height - 2 * frame.border.width)

      focus: false
      activeFocusOnTab: false
      window: Viewport3D.OccController.viewWindow

      Component.onDestruction: {
        Viewport3D.OccController.detachViewWindow(container.window)
        container.window = null
      }
    }
  }
}
