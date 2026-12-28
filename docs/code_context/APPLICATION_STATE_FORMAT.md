# application_state.json

**Proposed format — not implemented.**

File: `ROBOCRAP_SETTINGS_DIR/application_state.json` (UTF-8 JSON).

The root object has exactly the six members shown below. All fields are required unless marked optional or conditional. Optional fields are absent when unused. `null` is valid only where specified. All numbers are finite and unrounded.

## Data types

- XYZ: `[X, Y, Z]` in mm. ABC: `[A, B, C]` in degrees about Z, Y, X, respectively. Pose: `[X, Y, Z, A, B, C]`.
- BASE: robot base frame. Lengths and positions use mm; angles use degrees; linear speeds use mm/s. Counts and indices have no unit.
- Points: nonempty array of measured ball-centre XYZ in BASE, in acquisition order.
- Transform: 4 × 4 rigid transform matrix. Rotation is right-handed and orthonormal; translation is in the last column; last row is `[0, 0, 0, 1]`.
- Path: nonblank absolute path, path relative to the settings directory, `@source/` path relative to the source root, or `@cad/` path relative to deployed CAD.
- SHA-256: 64 lowercase hexadecimal characters.

## Structure

JSONC shows the field hierarchy, including conditional fields. Values are examples, not installation data. The state file is JSON without comments.

```jsonc
{
  "table": {
    "centre": [0, 0, 0], // horizontal table centre, XYZ in BASE
    "length": 740, // X dimension > 0
    "width": 935 // Y dimension > 0
  },
  "spindle": {
    "colletInFlange": [0, 0, 0, 0, 0, 0], // ER collet pose in flange
    "tcpInCollet": [0, 0, 0, 0, 0, 0] // spindle TCP pose in ER collet
  },
  "probe": {
    "ballCentre": [0, 0, 0], // XYZ in flange; from the accepted calibration if present
    "orientation": [0, 0, 0], // ABC in flange; null = unknown, [0, 0, 0] = known zero angles
    "calibration": { // complete accepted Combined Calibration result; null = none
      "session": "<sessionName>", // name of the successful Combined Calibration record folder, including any suffix; starts with yyyy-MM-dd_HH-mm-ss (local start)
      "sphereCentre": [0, 0, 0], // XYZ in BASE at the time of calibration
      "gauge": {
        "radiusG1": 1.4, // effective radius, number > 0
        "radiusG2": 1.4, // effective radius, number > 0
        "referenceLength": 22, // number > 0
        "referenceSource": "nominal" // nonblank reference length source
      },
      "statistics": {
        "quantile95": 0.08, // 95% quantile, number > 0
        "repeatability": 0.01, // number > 0
        "setsOutsideBound": 1, // integer >= 0, residual sets outside bound
        "setCount": 27 // integer > 0, total residual sets
      }
    }
  },
  "sphere": { // SPH25; null = no accepted placement
    "radius": 12.5, // nominal radius, number > 0
    "strutRadius": 5, // number > 0
    "strutRecess": 1, // number > 0 and < 2 * radius
    "roughInput": { // original JOG measurements, retained after Scan
      "file": "SPH25_rough.json", // original JOG file, Path
      "ballRadius": 1.5, // physical ruby radius at measurement, number > 0
      "points": [[0, 0, 0]] // Points
    },
    "centre": { // accepted sphere centre
      "position": [0, 0, 0], // accepted XYZ in BASE
      "source": "scan", // method used to determine the accepted centre; see SPH25 field combinations
      "ballCentreRadii": [13.9, 13.9], // conditional; positive radii; for source = scan: nominal sphere radius + effective probe radius used in each pass (G1, G2)
      "fitRms": 0.01 // conditional; RMS of all radial residuals >= 0
    },
    "scan": { // conditional; data from the last accepted Sphere Scan, including when centre.source = calibration
      "recordPath": "<path>", // nonblank path to the accepted Sphere Scan record folder, including any suffix
      "points": [[0, 0, 0]] // Points
    }
  },
  "endGauge": { // EG22; null = no accepted placement
    "roughInput": { // original JOG measurements, retained after Scan
      "file": "EG22_rough.json", // original JOG file, Path
      "ballRadius": 1.5, // physical ruby radius at measurement, number > 0
      "pointsByPlane": { // exactly X, Y, Z native datum planes
        "X": [[0, 0, 0]], // Points
        "Y": [[0, 0, 0]],
        "Z": [[0, 0, 0]]
      }
    },
    "cad": {
      "sha256": "<sha256>" // SHA-256 of the deployed BREP file bytes
    },
    "placement": {
      "transform": [ // native CAD frame in BASE, Transform
        [1, 0, 0, 0],
        [0, 1, 0, 0],
        [0, 0, 1, 0],
        [0, 0, 0, 1]
      ],
      "scan": { // optional; accepted Planar Scan data
        "recordPath": "<path>", // nonblank path to the accepted EG22 Planar Scan record folder, including any suffix
        "points": [[0, 0, 0]] // Points
      }
    },
    "planar": { // optional; accepted Planar Scan Path parameters
      "group": 2, // integer: 1 = G1, 2 = G2
      "searchFeed": 1, // number > 0
      "planes": [ // exactly three planes: X, Y, Z
        {
          "faceIndex": 1, // one-based face index of the bound native CAD solid
          "counts": [3, 4], // U,V integers >= 2; product <= 10000
          "paddings": [2, 3, 6, 10], // four numbers >= 0: top, right, bottom, left (+V,+U,-V,-U)
          "skippedPoints": [[1, 2]] // unique manual [U,V] pairs; positive one-based integers; indices beyond counts are valid
        },
        { "faceIndex": 2, "counts": [3, 4], "paddings": [2, 3, 6, 10], "skippedPoints": [] },
        { "faceIndex": 3, "counts": [3, 4], "paddings": [2, 3, 6, 10], "skippedPoints": [] }
      ]
    }
  },
  "workpiece": { // Workpiece; null = no accepted placement
    "id": "<uuid>", // non-null UUID of the physical workpiece, independent of CAD identity
    "cad": {
      "file": "Blank.stp", // STEP Path (.stp or .step)
      "sha256": "<sha256>" // SHA-256 of native import revision: STEP bytes, OCCT version, import convention and serialized native topology
    },
    "roughInput": { // same structure as endGauge.roughInput
      "file": "Blank_rough.json",
      "ballRadius": 1.5,
      "pointsByPlane": { "X": [[0, 0, 0]], "Y": [[0, 0, 0]], "Z": [[0, 0, 0]] }
    },
    "placement": {
      "transform": [ // native CAD frame in BASE, Transform
        [1, 0, 0, 0],
        [0, 1, 0, 0],
        [0, 0, 1, 0],
        [0, 0, 0, 1]
      ],
      "scan": { // optional; accepted Planar Scan data
        "recordPath": "<path>" // nonblank path to the accepted Workpiece Planar Scan record folder, including any suffix
      }
    },
    "planar": { // optional; same structure as endGauge.planar
      "group": 2,
      "searchFeed": 1,
      "planes": [
        { "faceIndex": 1, "counts": [3, 4], "paddings": [2, 3, 6, 10], "skippedPoints": [] },
        { "faceIndex": 2, "counts": [3, 4], "paddings": [2, 3, 6, 10], "skippedPoints": [] },
        { "faceIndex": 3, "counts": [3, 4], "paddings": [2, 3, 6, 10], "skippedPoints": [] }
      ]
    }
  }
}
```

## Field combinations

The tables apply to non-null `sphere`, `endGauge` and `workpiece` objects. Field paths are relative to the object named in each heading.

| Term | Definition |
| --- | --- |
| Present | The field must be present with a valid non-null value. |
| Absent | The field must not be present. |
| Optional | The field may be absent. If present, its value must be valid and non-null. |

### SPH25 (`sphere`)

| `centre.source` | `centre.ballCentreRadii` | `centre.fitRms` | `scan` |
| --- | --- | --- | --- |
| `roughFit` (Locate) | Array of one fitted radius | Present | Absent |
| `scan` (Sphere Scan) | Array of two contact radii (G1, G2) | Present | Present |
| `calibration` (Combined Calibration) | Absent | Absent | Present |

- `roughFit`: `centre.ballCentreRadii[0] > roughInput.ballRadius`.

### EG22 and Workpiece (`endGauge`, `workpiece`)

| `roughInput` | `cad` | `placement` | `placement.scan` | `planar` |
| --- | --- | --- | --- | --- |
| Present | Present | Present | Absent | Optional |
| Present | Present | Present | Present | Optional |

## Placement qualification

| Object | Qualification field | Rough | Precise |
| --- | --- | --- | --- |
| SPH25 | `sphere.scan` | Absent | Present |
| EG22 | `endGauge.placement.scan` | Absent | Present |
| Workpiece | `workpiece.placement.scan` | Absent | Present |

The table applies to objects with an accepted placement. The Scan record folder referenced by `recordPath` does not need to exist. Workpiece Scan points are stored in the Scan record, not in the state file.
