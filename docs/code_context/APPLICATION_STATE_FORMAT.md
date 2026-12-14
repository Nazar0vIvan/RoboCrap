# Installation state: application_state.json

`ROBOCRAP_SETTINGS_DIR/application_state.json` is one externally provisioned UTF-8 JSON object for one installation. This contract describes the unversioned reader and writers, not the deployment status of any installation. The original installation file and intermediate versioned output are not startup formats for this reader.

## Read and write boundaries

`main` parses the file once with Qt and checks the six sections below, without a second scan for duplicate members. `SceneEndEffectors::restoreTools` constructs the tool poses. After viewport attachment, `SceneModel::installTable` installs the rectangle and `SceneCalibration::restorePlacement` restores SPH25 and calls `SceneEndGaugePlacement::restoreOwners`. An unreadable file or invalid required value stops startup with the path and reason before device construction. External CAD availability is a separate check.

Read the accepted centre or transform matrix directly. Decode only active fixture points for display, not unused Rough inputs. Do not open original measurement files or records, replay compensation, fit observations, recompute statistics or write unchanged state. Explicit Locate uses embedded Rough inputs unless the operator chooses a new file. A new measurement produces one result for review; Apply or Reassign uses that full-precision result, not a reconstruction from an archive or display text.

The running application owns the file. Producers check new inputs and recheck the original target and predecessor before acceptance. Stage affected drawings first. `SceneModel::commitSections` merges changed sections into the latest root, skips identical content and uses `QSaveFile` without rereading or revalidating the document. Publish only after success; on failure keep the old state and restore the accepted drawing, reporting any restoration error. No session UI, motion, device settings, pending review, prepared job or execution permission belongs here.

## Six required sections

Omit absent optional keys. Only the explicit null cases below use JSON `null`. Coordinates and lengths are finite numbers in mm; a triple is an array of three numbers. A pose is [X,Y,Z,A,B,C] with A/B/C in degrees about Z/Y/X. BASE is the robot base frame. Keep unrounded values.

| Key | Contents |
| --- | --- |
| `table` | `centerB` (BASE triple), positive `lengthX` and `widthY`. For drawing and clearance use centre X and Y plus/minus half the respective span at centre Z. |
| `spindle` | Poses `erInFlange` and `tcpInEr`. Multiply their transform matrices in that order for the flange-relative tool centre point (TCP). |
| `measuring` | `ballCentreF` (TCP triple in the flange frame), `orientationAbcDeg` (A/B/C triple or null for unknown, not zero) and `appliedCalibration` (null or the complete object below). Unknown orientation supplies no motion frame. |
| `sphere` | Null or SPH25 dimensions and `roughInput`, with `centre` when placed and `scanEvidence` when qualified. |
| `endGauge` | Null or EG22 `roughInput`; a placed gauge also has `cad`, `placement` and optionally `planar`. |
| `workpiece` | Null for an empty slot, otherwise one physical UUID `id`, `cad`, `roughInput`, `placement` and optionally `planar`. Identical STEP files do not identify the same blank. |

## Applied calibration

`measuring.appliedCalibration` is null when none applies. Otherwise require all four fields from one accepted Combined result. Neither block may be null or partial.

| Key | Value |
| --- | --- |
| `source` | Sole calibration ID: actual successful execution folder basename including any collision suffix. Its local start prefix supplies Date. |
| `sphereCentreB` | Calibration-time BASE triple, independent of later fixture positions. The matching flange ball centre is `measuring.ballCentreF`. |
| `gauge` | Positive effective radii `radiusG1Mm`, `radiusG2Mm`, positive `referenceLengthMm` and nonblank length source `reference`. |
| `statistics` | Positive `quantile95` and `repeatability` in mm, nonnegative integer `setsOutsideBound` and positive integer `setCount` (outside and total residual sets, not point counts). |

Combined Reassign commits both centres, radii, reference and statistics together, preserving ABC. Manual XYZ changes clear the entire calibration without moving SPH25; ABC-only changes retain it. Last calibration uses these accepted values, not the current fixture or a pending result. Contact distances, verification values, touch totals, gauge job ID and residual sets are not applied fields.

## Rough inputs and Scan evidence

Null fixtures have no first-use readings. A sphere without `centre` or gauge with only `roughInput` offers first-use inputs, not placement. `roughInput` retains `file`, positive physical ruby `ballRadiusMm` and `points` even after Scan. Points are measured BASE ball-centre triples: one array for SPH25, or an object of arrays `X`, `Y`, `Z` by native datum plane for both Planar owners. Resolve ordinary relative paths from settings, `@source/` from the source root, `@cad/` from deployed CAD; preserve absolute paths.

A placed owner is Precise exactly when it has `scanEvidence`; otherwise it is Rough. Accepting a new Rough placement removes that evidence. The only execution reference is the nonblank original `session_folder` path including any suffix. Job ID and execution UUID belong to live matching and [records](RECORDS_FORMAT.md), not this file.

| Evidence location | Fields |
| --- | --- |
| `sphere.scanEvidence` | `session_folder`, `observations` (nonempty flat array of measured BASE triples in acquisition order, or null only for unavailable historical readings from external preparation). |
| `endGauge.placement.scanEvidence` | `session_folder`, `observations` (nonempty flat array in the same format, never null). |
| `workpiece.placement.scanEvidence` | `session_folder` only. Workpiece Scan readings stay in the execution archive; no observations key or count. |

Fixture Points and Show Points use the Scan array when qualified, otherwise the Rough readings. Null observations mean Unavailable, never a substitution of Rough points. A new accepted fixture Scan supplies all readings.

## SPH25

Store positive `radiusMm`, `strutRadiusMm` and `strutRecessMm` once on `sphere`. The recess must be smaller than the sphere diameter. The accepted `centre` contains `centerB` (BASE triple) and `source`. The source determines whether the following fit fields are present:

| Source | Fit and presentation |
| --- | --- |
| `roughFit` | No Scan evidence. `ballCenterRadiiMm` contains one fitted radius. Subtract the Rough ruby radius for the compensated sphere. `fitRmsMm` is the stored root mean square (RMS) error. |
| `scan` | Requires Scan evidence. With readings, `ballCenterRadiiMm` contains the two fixed distances in G1, G2 order. Sampling adds each effective radius to the current nominal sphere radius. Store `fitRmsMm` as the square root of the mean squared radial residual across all readings. The compensated sphere is nominal. With null readings omit both fit fields. |
| `calibration` | No fit fields. Move the nominal sphere and stand, preserving any prior Scan folder and measured positions. Without Scan evidence the fixture remains Rough. |

## Planar placement, CAD and next path

`placement` contains `workpieceInBase` and optional `scanEvidence`. The accepted transform matrix uses the same four rows of four numbers as the archive: right-handed orthonormal rotation, translation in the last column and final row [0,0,0,1]. Keep the workpiece UUID across restart and relocation. After deletion, Locate assigns a new UUID even for identical STEP bytes.

EG22 `cad` contains only `modelSha256` for the deployed BREP bytes. Hold its decoded placement until matching CAD loads. STEP `cad` contains `file` and `modelSha256` (native import revision including source bytes, OCCT version, convention and topology). Match the original request, owner and model digest. Compare current STEP bytes with the raw digest held by the import, not a second stored digest. Missing STEP retains the slot, pose, qualification and grid without usable geometry or motion. A confirmed model change clears the grid and requires new face assignments. CAD completion uses the saved matrix without fitting.

The placement revision is session-local, not a JSON field. First placement or restore starts each owner at 1. Reapplying unchanged Rough inputs to the same Rough mounting does nothing. Each new acceptance advances the revision once, even at the same pose. Match submitted work and acquired results to the original owner, revision, matrix and CAD. [Records](RECORDS_FORMAT.md) retain the sampled values, not a counter to resume on restart.

`planar`, when present, defines the next path, not the acquisition that placed the owner. It contains `group` (1 or 2), positive `searchFeedMmS` (mm/s) and `planes` in X, Y, Z order. Each plane stores one-based `faceIndex`, boolean `reversed`, `countsUV` (two integers of at least 2), `spacingMmUV` (one entry per axis, null for automatic or a positive manual pitch), `marginsMmLeftTopBottomRight` (four nonnegative margins in that order) and `skippedUV` (array of one-based U/V index pairs). U and V are the grid axes. Store no fitted automatic pitch or separate flags.

Startup reads the editor types and array shapes. Automatic Generate waits for matching CAD, robot, TCP, applied calibration and clearance inputs. Generate checks limits, faces, grid and motion and calculates automatic pitches from CAD, not measured points. It does not locate the owner, save or select the generated path, sample or start it. Calculation failure retains the definition and placement; explicit path deletion removes the definition.

## External preparation on authorized copies

Use the original single version 1 file of the stopped installation, not an intermediate conversion, another installation or the latest archive. Use Python 3.11+. The external tool needs NumPy only for an active original SPH25 `roughFit` lacking the fit. Example with optional matching copied records:

    py -3.11 tools/convert_application_state.py --from-state .\copy\settings\application_state.json --records .\copy\records --output .\converted\settings\application_state.json

Preserve the workpiece UUID and each Planar matrix, model digest, Rough input and next grid, including independent automatic axes. Validate each original placement revision. For Precise, match the embedded Scan owner and CAD and require the sampled revision plus one to equal the accepted revision. Check available STEP byte digests for valid format and agreement. Do not copy either placement revision or the raw STEP digest. Extract EG22 triples in order; retain only the workpiece Scan folder. Reject partial applied results and competing claims on one Scan folder.

Only an already accepted SPH25 Scan permits lookup by its exact folder basename. Check the original job, successful SPH25 manifest, ordered G1/G2 touches and signed residuals against the archived centre and distances. Import the points, retaining radii and pooled RMS only for an active Scan centre. Missing records, manifest or CSV can leave observations null; invalid or conflicting evidence stops publication. Never infer acceptance from an archive.

The tool flushes a temporary file beside the destination and publishes without overwriting an existing name. Keep the original file and executable together. Preparation alone does not establish runtime compatibility or deployment.
