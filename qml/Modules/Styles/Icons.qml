pragma Singleton

import QtQml

QtObject {
  readonly property string directory: deployedIconDirectory

  readonly property url logo: directory + "logo.svg"
  readonly property url dropdown: directory + "arrow_dropdown.svg"
  readonly property url lock: directory + "lock.svg"
  readonly property url probeEE: directory + "probe_ee.svg"
  readonly property url spindleEE: directory + "spindle_ee.svg"
  readonly property url folder: directory + "folder_full.svg"
  readonly property url edit: directory + "edit.svg"
  readonly property url visibility: directory + "eye.svg"

  readonly property url measuringMode: directory + "measuring_mode.svg"
  readonly property url machiningMode: directory + "machining_mode.svg"
  readonly property url calibration: directory + "calibration.svg"
  readonly property url geo: directory + "geo.svg"
  readonly property url importGeo: directory + "import_geo.svg"
  readonly property url plane: directory + "plane.svg"
  readonly property url cylinder: directory + "cylinder.svg"
  readonly property url cone: directory + "cone.svg"
  readonly property url edge: directory + "edge.svg"
  readonly property url sphere: directory + "sphere.svg"
  readonly property url path: directory + "path.svg"
  readonly property url pick: directory + "pick.svg"
  readonly property url intersect: directory + "intersec.svg"

  readonly property url createScan: directory + "create_scan.svg"
  readonly property url generatePath: directory + "generate_path.svg"
  readonly property url dryRun: directory + "dry.svg"
  readonly property url pause: directory + "pause.svg"
  readonly property url stop: directory + "stop.svg"
  readonly property url rsiSampling: directory + "rsi_sampling.svg"
  readonly property url run: directory + "run.svg"
  readonly property url startScan: directory + "start_scan.svg"

  readonly property url showPoints: directory + "show_points.svg"
  readonly property url gridSpacing: directory + "distance.svg"
  readonly property url gridCount: directory + "amount.svg"
  readonly property url paddingLeft: directory + "padding_left.svg"
  readonly property url paddingTop: directory + "padding_top.svg"
  readonly property url paddingBottom: directory + "padding_bottom.svg"
  readonly property url paddingRight: directory + "padding_right.svg"
  readonly property url skipInstance: directory + "skip_instance.svg"

  function datumPlane(axis: string): url {
    switch (axis) {
    case "X": return directory + "xplane.svg"
    case "Y": return directory + "yplane.svg"
    case "Z": return directory + "zplane.svg"
    default: return ""
    }
  }
}
