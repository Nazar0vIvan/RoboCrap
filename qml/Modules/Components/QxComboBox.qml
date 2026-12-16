pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic

import Styles 1.0

ComboBox {
  id: root
  implicitWidth: Metrics.w120
  implicitHeight: Metrics.h24
  font: Fonts.caption
  leftPadding: Metrics.sp6
  rightPadding: Metrics.sp6 + indicator.width + Metrics.sp6
  verticalPadding: Metrics.sp4

  contentItem: Text {
    text: root.displayText
    clip: true
    font: root.font
    color: Colors.foreground.high
    verticalAlignment: Text.AlignVCenter
  }

  indicator: Image {
    anchors {
      right: parent.right
      rightMargin: Metrics.sp6
      verticalCenter: parent.verticalCenter
    }

    width: Metrics.sz12
    height: width
    source: "qrc:/icons/arrow_dropdown.svg"
    fillMode: Image.PreserveAspectFit
    rotation: root.popup.visible ? -90 : 0
    smooth: true
    mipmap: true

    Behavior on rotation {
      NumberAnimation {
        duration: Metrics.animationNormal
        easing.type: Easing.OutCubic
      }
    }
  }

  background: Rectangle {
    color: Colors.background.dp00
    border.width: Metrics.w1
    border.color: Colors.background.dp24
    radius: Metrics.r4
  }

  delegate: ItemDelegate {
    id: delegate

    required property int index

    width: ListView.view.width
    implicitHeight: Metrics.h24
    horizontalPadding: Metrics.sp6
    verticalPadding: Metrics.sp4

    text: root.textAt(delegate.index)
    highlighted: root.highlightedIndex === delegate.index

    contentItem: Text {
      text: delegate.text
      clip: true
      font: root.font
      color: Colors.foreground.high
      verticalAlignment: Text.AlignVCenter
    }

    background: Rectangle {
      color: delegate.highlighted ? Colors.primary.highlight : "transparent"
      radius: Metrics.r4
    }
  }

  popup: Popup {
    id: popup

    y: root.height + Metrics.sp4
    width: root.width
    implicitHeight: contentItem.implicitHeight + 2 * padding
    padding: Metrics.sp8

    contentItem: ListView {
      clip: true
      boundsBehavior: Flickable.StopAtBounds
      implicitHeight: contentHeight
      model: root.popup.visible ? root.delegateModel : null
      currentIndex: root.highlightedIndex
      ScrollIndicator.vertical: ScrollIndicator { }
    }

    background: Rectangle {
      radius: Metrics.r4
      color: Colors.background.dp01
      border {
        width: Metrics.w1
        color: Colors.background.dp24
      }
    }
  }
}
