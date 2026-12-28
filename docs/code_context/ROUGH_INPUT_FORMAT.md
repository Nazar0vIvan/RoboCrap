# Rough input format

**Proposed format — not implemented.**

UTF-8 JSON. All fields shown for each object type are required. Field names and data types match [APPLICATION_STATE_FORMAT.md](APPLICATION_STATE_FORMAT.md).

`roughInput.ballRadius` is the physical radius of the probe ball used for the JOG measurements (> 0). Each point is an XYZ triple of the measured probe ball centre in BASE. Point arrays follow the measurement order. All numbers are finite and use mm.

## SPH25

```json
{
  "radius": 12.5,
  "strutRadius": 5.0,
  "strutRecess": 1.044,
  "roughInput": {
    "ballRadius": 1.5,
    "points": [
      [1055.25, -313.105255, 470.456116],
      [1055.17969, -300.174622, 457.06],
      [1041.29175, -314.815491, 456.930084],
      [1054.98523, -327.803253, 456.930084],
      [1069.13867, -313.899353, 457.360535]
    ]
  }
}
```

| Field | Constraint |
| --- | --- |
| `radius` | Nominal sphere radius > 0 |
| `strutRadius` | Strut radius > 0 |
| `strutRecess` | Height of the strut top above the lowest point of the sphere; 0 < `strutRecess` < 2 × `radius` |
| `roughInput.points` | At least four noncoplanar XYZ points |

## EG22 and workpiece

```json
{
  "roughInput": {
    "ballRadius": 1.5,
    "pointsByPlane": {
      "X": [
        [972.440796, -226.528412, 354.663483],
        [972.355042, -210.359192, 354.663483],
        [972.766, -210.359192, 339.518921],
        [972.861389, -224.113724, 339.518921]
      ],
      "Y": [
        [975.325623, -205.793121, 355.876984],
        [980.248535, -205.788528, 355.876984],
        [980.248535, -206.127808, 336.797272],
        [975.869202, -206.129013, 336.797272]
      ],
      "Z": [
        [975.140381, -226.709381, 359.637878],
        [980.322632, -226.709381, 359.700867],
        [980.322632, -210.861679, 359.619598],
        [975.325623, -210.86058, 359.407104]
      ]
    }
  }
}
```

`pointsByPlane` contains exactly three arrays: `X`, `Y`, `Z`, for the corresponding native CAD datum planes X = 0, Y = 0 and Z = 0. Each array must contain at least three noncollinear XYZ points.

## Correspondence to application_state.json

The corresponding `sphere`, `endGauge` or `workpiece` object in `application_state.json` stores the input fields with unchanged values. Its `roughInput.file` contains the path to the selected input JSON file.
