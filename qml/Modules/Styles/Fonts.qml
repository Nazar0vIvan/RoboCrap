pragma Singleton

import QtQuick 2.12

QtObject {
  readonly property font subtitle:
    Qt.font({
      "family": "Roboto",
      "pixelSize": 13,
      "weight": Font.Medium
    })
  readonly property font body:
    Qt.font({
      "family": "Roboto",
      "pixelSize": 13,
      "weight": Font.Normal
    })
  readonly property font caption:
    Qt.font({
      "family": "Roboto",
      "pixelSize": 12,
      "weight": Font.Normal
    })
}
