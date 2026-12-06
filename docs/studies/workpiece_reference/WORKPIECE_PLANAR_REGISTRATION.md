# Workpiece planar registration

Rough manual contacts and refined probe triggers give two estimates of the same rigid placement of a CAD workpiece in the robot base. This study derives the measurement and registration calculations, then identifies the information needed to plan the probing motion and assess its accuracy. A primary, secondary and tertiary plane determine the datum frame in that order. The primary plane retains its orientation when the measured angles differ from CAD. Accessible patches of a plane may be disconnected.

The [BlankHoles STEP inspection](WORKPIECE_STEP_INSPECTION.md) supplies a worked part geometry. The [industrial research](WORKPIECE_REFERENCE_RESEARCH.md) compares probing and datum conventions. The derivation allows nominal plane angles and coordinate origins other than those of the example.

## 1. Registration assumptions

1. Keep nominal CAD geometry permanently in its native workpiece frame {W}. Estimate one rigid
   transform matrix placing that frame in robot base {B}; rough and refined results estimate the
   same frame definition.
2. Use three ordered datum groups. Each group contains one supporting plane and one or more
   associated coplanar CAD faces. Fit measured planes by least squares,
   then construct the ordered registration described in section 4.
3. Treat that construction as an engineering registration convention. It is not a simulation
   of physical datum contact or an assertion of ISO/ASME compliance. A least-squares plane through
   measurements differs from an external plane tangent to material high points; the
   [research](WORKPIECE_REFERENCE_RESEARCH.md#42-datum-precedence-and-global-best-fit-are-different-choices)
   records that distinction.
4. Interpret workpiece scanning as repeated discrete touch-trigger searches. Continuous-contact
   scanning and force correction are outside this study.
5. Preserve raw actual-angle measurements and fitted measurement planes in {B}. Moving the nominal
   CAD must not move those measurements.
6. For work prepared in robot-base coordinates, assume null KUKA BASE and WORLD aligned with the robot base.
   Convert workpiece-local geometry into {B} before robot-motion preparation.
7. Keep numerical construction, acceptance against specified requirements and independent accuracy
   evidence distinct. No machining tolerance follows from a successful plane fit.

## 2. Frames, units and the order of the operator's work

{B} is the project's robot-base frame. {W} is the native CAD frame, with file length units converted
to millimetres (mm) without recentering or rotating the part. {F} is the flange frame. {P} is the
probe frame at the calculated ruby centre, with axes parallel to {F} as required by the present
sphere method. {T} is the machining tool centre point (TCP) frame.

{D_N} is a temporary datum frame constructed from nominal CAD planes. {D_R} and {D_P} are the
corresponding temporary frames from rough and refined measured planes. Their origins are virtual
plane intersections, not necessarily accessible material points. {W_R} and {W_P} denote estimates
of the placement of {W}; they do not introduce different nominal geometry.

Translations and contact distances use mm. Joint angles and KUKA A/B/C use degrees; A/B/C retain
the project's Z-Y-X composition. Calculations retain full numerical values, not formatted UI text.
A transform matrix from frame {i} to frame {j} is written:

$$
{}^{j}A_i
$$

### Order of datum association and measurement

Rough touches may be recorded before loading CAD. Those touches can determine {D_R}, but cannot
determine the CAD origin and axes without the nominal datum correspondence and offsets.
Therefore, finalize {W_R} only after CAD has been loaded and its datum groups associated.
Do not call a measured corner frame {W_R} and silently place the CAD origin at that corner.

The resulting operator sequence is:

1. Create a workpiece entry. Load CAD and define the three ordered datum groups, or import earlier
   rough measurements first and complete that CAD association afterward.
2. Obtain/import rough T1 contact observations for each group and identify the probing side.
   Calculate a rough candidate using sections 3–4. Display a preliminary {D_R} if useful, but label
   the CAD unregistered until both nominal and measured definitions exist.
3. Accept the rough placement for visualization and probing preparation. Place CAD using {W_R};
   its original coordinates remain unchanged.
4. In the placed CAD, select accessible planar patches, contact distribution, probe orientation,
   search bounds and transfer routes. Prepare and preview a complete probing job.
5. Execute the separately authorized probing job. Preserve detections and failures. Fit the
   measured planes after the run; if the search directions need refinement, prepare another pass.
6. Compare the refined candidate with the specified acceptance requirements. Apply an acceptable
   refined placement after the run has ended, then regenerate dependent robot motion.

Loading unregistered CAD may show an explicitly labeled selection preview at its native origin.
That preview is not an accepted physical placement and supplies no executable robot targets.
No CAD origin convention is inferred from the example workpiece.

## 3. Measurement inputs and probe compensation

### 3.1 Coupled measuring model

Let $\mathcal Q$ denote the measuring model used to interpret one set of contacts. It includes the fitted flange-relative ruby centre, orientation-specific contact distances, reference-sphere radius, robot and probe mounting identities, search feed, lead-in conditions, orientation definitions, measured direction sets and fit diagnostics. The fitted centre and compensation values must belong to the same setup. Changing the measuring TCP, mounting or model invalidates that association. A usable model requires finite parameters, positive radii and the assumed alignment of the probe and flange axes. The sphere fit does not estimate an arbitrary probe rotation.

For orientation class o, let rho_o be the fitted contact distance in mm, r_s the sphere radius
used by the method, and r_eff,o the effective radius in mm. These quantities belong to the
accepted measuring model:

$$
r_{\mathrm{eff},o}(\mathcal Q)=\rho_o(\mathcal Q)-r_s(\mathcal Q)
$$

The present method uses nominal r_s=12.5 mm. Preserve that value and its provenance; substituting
a different radius later changes the measurement model. The effective radius includes the model's
mean detection/pretravel effects and need not equal the nominal physical ruby radius, 1.5 mm.
See `docs/calibration/ROBOT_PROBE_SPHERE_CALIBRATION_METHOD_RU.md:211-243`.

Keep each datum pass at one accepted probe orientation/class and search feed.
The sphere method uses 1 mm/s and verifies G1/G2 orientations; its probe axes are parallel to the
flange axes. G1 has A=180, B=0, C=180 degrees; G2 has A=0, B=90, C=0 degrees in that convention.
Do not rotate those orientations with {W} or treat arbitrary measuring-TCP ABC as equivalent.
Choose a supported base-relative probe orientation separately from the transformed contact position.

The finite sphere direction sets do not establish a continuous angular accuracy envelope.
In particular, two fitted scalar radii do not verify every workpiece normal or flange roll.
Retain the actual coverage and diagnostics. Additional orientation/direction coverage or a numerical
accuracy claim requires evidence beyond matching the label G1 or G2.

Retain the calibration's approach/lead-in conditions as part of that evidence. The sphere procedure
uses a 3 mm nominal approach at constant search feed; its method also assumes settled motion before
contact (`docs/calibration/ROBOT_PROBE_SPHERE_CALIBRATION_METHOD_RU.md:401`).
Workpiece preparation must allow enough travel before the earliest plausible contact for the
accepted response model to apply, or supply evidence of equivalent response. Equal commanded feed
alone is insufficient. The 3 mm value is not a universally verified minimum clearance or lead-in.

### 3.2 Raw observations

For rough input, record the datum group, actual joint-angle snapshot, probing side,
tool/model identity and acquisition method. A stopped manually jogged contact is an approximate
observation, not the first-trigger measurement used by the precise RSI procedure.

Six actual joint angles from an identified source, such as a stopped `$AXIS_ACT_MEAS` reading, and the physical probing side identify a rough observation. Reconstruct the centre with the robot model used for registration. Controller Cartesian coordinates depend on the controller's kinematic corrections as well as BASE and TOOL. [Probe measurement method](../../calibration/ROBOT_PROBE_SPHERE_CALIBRATION_METHOD_RU.md)

For these manually held rough contacts, use the stated nominal physical tip radius, initially
1.5 mm, for the approximate plane offset. A stopped jog observation need not have the calibrated
search feed, lead-in or trigger timing, so it must not silently inherit the refined effective-radius
claim. Record this approximation and use the result only as an initial placement estimate.

Record the side containing the probe before contact and associate it with the nominal CAD face's free-space side.

For an automated workpiece attempt, retain:

- A unique job/attempt identifier, immutable plan and workpiece/model/placement revisions.
- A map from each touch number to its datum/CAD face, nominal contact, probe orientation/class,
  search direction/feed, permitted travel, and transfer/retract route.
- Actual six-axis `AIPos` values at the first valid trigger packet for that touch.
- Missing/failed touches and explicit repetitions, with their own identities.
- The robot/probe model snapshots and raw packet-capture reference.

Associate each detection and any partial record with the measured attempt and its touch number. Retain repeated observations separately. When timing is needed, use the associated packet timestamp and controller cycle counter (IPOC). Touch order and animation time cannot establish detection time.

### 3.3 Reconstruct centres, fit, then compensate

Let $\mathcal A_j$ denote the tuple of six scalar joint-angle readings for touch j, in degrees;
it is not a Cartesian vector. Let $\mathcal K$ be the saved robot model. The robot model and accepted
measuring model are fixed for the session. Points b, f and c_j are respectively the base origin,
flange origin and calculated ruby centre at touch j.
The forward-kinematics operation supplies the flange rotation and position:

$$
{}^{B}\bar r_{bc_j}(\mathcal A_j;\mathcal K,\mathcal Q)
=
{}^{B}\bar r_{bf}(\mathcal A_j;\mathcal K)
+{}^{B}R_F(\mathcal A_j;\mathcal K)\,{}^{F}\bar r_{fc_j}(\mathcal Q)
$$

This is the calculation already used inside `fitProbeCalibration`; neither nominal contact
targets nor interpolated animation poses are measurements.

For each datum, fit its calculated centres with `Plane::fromPoints`. Require finite observations
and at least three noncollinear positions; refined acquisition uses more than three contacts
so the plane fit has redundant observations. More contacts alone do not establish accuracy.
Use deliberate spatial distribution across the available patches, keeping one equal-weight
observation per planned contact. Retain and report every observation; no automatic outlier removal
is part of this design.

Orient the fitted normal toward the recorded free-space side. When a numerical normal is reversed,
reverse its signed plane offset too. The fitter's largest-component sign is not a material-side
rule. Reject an ambiguous/grazing side indication; do not guess a 180-degree placement.
For an automated pass, choose the fitted sign whose dot product with the commanded inward search
direction is negative, then check that its angular disagreement with the planned outward normal
meets the specified limit. The planned side and CAD association remain recorded inputs.

For a unit outward normal, let h_c be the fitted centre-plane offset and h the compensated
material-plane offset, both in mm. For the refined pass's accepted orientation class:

$$
h=h_c-r_{\mathrm{eff},o}(\mathcal Q)
$$

Keep the centre plane, compensated plane and raw centres as distinct results. The existing
`BoundedPlane::fromSamples` can express a constant-radius shift once its numerical sign has been
resolved. One uniform-radius input cannot represent a mixture of orientation-class radii unchanged.

For per-contact diagnostics, let $\mathcal P_i$ be the compensated plane for datum i, with its
fitted outward unit normal; class o is fixed for that datum pass.
The corresponding surface-position estimate p_j is:

$$
{}^{B}\bar r_{bp_j}(\mathcal A_j;\mathcal K,\mathcal Q,\mathcal P_i)
=
{}^{B}\bar r_{bc_j}(\mathcal A_j;\mathcal K,\mathcal Q)
-r_{\mathrm{eff},o}(\mathcal Q)\,{}^{B}\bar e_{n_i}(\mathcal P_i)
$$

This is a model-based estimate derived from the raw touch, not an independently measured surface
point. Use these same estimates when reporting distances to the placed nominal CAD planes.

The current effective-radius derivation assumes travel along the actual surface normal.
A search normal to roughly placed CAD can be oblique to the physical plane. Fit the resulting
centres to estimate the plane normal, compare that normal with the commanded search, and reprepare/
remeasure if the mismatch exceeds an established limit. Until that limit and directional response
are supported, the compensated offset is a model-based estimate. Fitting the normal afterward
does not retrospectively make an oblique trigger measurement exact.

## 4. Ordered three-plane registration

### 4.1 One construction applied to both data sets

The construction applies the same geometric rule to the nominal and measured triples. Nominal and measured inter-plane angles need not be 90 degrees.

Let $\mathcal P$ be one ordered set of three signed planes in frame {f}; i=1,2,3 identifies primary,
secondary and tertiary. Its inputs are unit normals and signed offsets h_i in mm.
Point o_f is the origin of {f}, and q is a point on plane i:

$$
\left({}^{f}\bar e_{n_i}(\mathcal P)\right)^T{}^{f}\bar r_{o_fq}=h_i(\mathcal P)
$$

The coefficient matrix $H(\mathcal P)$ has the three unit-normal transposes as rows. Solve the following
system for the virtual intersection d, using a rank-revealing numerical solve, not a stored inverse:

$$
H(\mathcal P)\,{}^{f}\bar r_{o_fd}(\mathcal P)=
\begin{bmatrix}h_1(\mathcal P)\\h_2(\mathcal P)\\h_3(\mathcal P)\end{bmatrix}
$$

Require rank three. Report the smallest singular value and condition number, defined as the
largest singular value divided by the smallest. Pairwise nonparallel planes alone are insufficient.
For example, X=0, Y=0 and X+Y=0 share a line and must be rejected.

Construct the temporary datum axes in order:

$$
{}^{f}\bar e_z(\mathcal P)={}^{f}\bar e_{n_1}(\mathcal P)
$$

$$
{}^{f}\bar u(\mathcal P)=
{}^{f}\bar e_{n_2}(\mathcal P)
-\left[\left({}^{f}\bar e_{n_2}(\mathcal P)\right)^T{}^{f}\bar e_z(\mathcal P)\right]{}^{f}\bar e_z(\mathcal P)
$$

$$
{}^{f}\bar e_x(\mathcal P)=\frac{{}^{f}\bar u(\mathcal P)}{\|{}^{f}\bar u(\mathcal P)\|},
\qquad
{}^{f}\bar e_y(\mathcal P)={}^{f}\bar e_z(\mathcal P)\times{}^{f}\bar e_x(\mathcal P)
$$

The projected secondary normal is perpendicular to the primary normal.
Reject a zero or numerically unreliable projection. Its length is the sine of the angle between
the first two normals, so nearly parallel planes also amplify orientation error.
Place the three unit axes in X/Y/Z columns and the intersection in the translation column to
obtain the temporary frame's transform matrix.

Let $\mathcal P_N$ be the nominal CAD triple in {W}, and $\mathcal P_s$ the measured triple in {B},
where s=R for rough data or s=P for refined data. Their temporary frames are {D_N} and {D_s}.
The registration assigns equal coordinates to corresponding points of these temporary frames;
their corresponding-coordinate transform matrix is the identity matrix. The workpiece placement is:

$$
{}^{B}A_W(\mathcal P_s,\mathcal P_N)=
{}^{B}A_{D_s}(\mathcal P_s)\,
{}^{D_s}A_{D_N}\,
\left[{}^{W}A_{D_N}(\mathcal P_N)\right]^{-1}
$$

The middle identity expresses the chosen registration correspondence; it is not an independently
measured transform. In code, multiply the measured temporary-frame matrix by the inverse nominal
temporary-frame matrix.

Construct {W_R} and {W_P} with exactly this calculation and the same
datum roles/signs. Their difference is the acquisition/model evidence, not an origin convention.
Validate a finite, orthonormal, right-handed result before calling the rigid-inverse helper.

This construction maps the primary plane exactly and maps the primary/secondary intersection line
exactly. The tertiary plane determines the point along that line. If measured angles differ from
nominal angles, the complete secondary and tertiary planes generally do not coincide after placement.
Report their discrepancies; do not average them back into the primary orientation.
No rigid transform can simultaneously preserve different inter-plane angles.

The tertiary plane has no rotational influence in this construction. Position along the
primary/secondary intersection line follows the independently fitted tertiary plane's intersection,
not a constrained fit to a physical datum simulator. A later requirement for drawing-datum simulation
would require a different, explicitly specified surface-association operation.

Three independent measured planes always intersect; a zero intersection residual is therefore
not a redundant check of measurement quality.

### 4.2 Numerical example, independent of the supplied STEP

This hypothetical example deliberately includes a nonorthogonal secondary plane.
All coordinates and constants in the table use mm. Nominal coordinates are X/Y/Z in {W};
measured coordinates are X/Y/Z in {B}. Signed normals follow the equations as written.

| Role | Nominal equation | Measured equation |
| --- | --- | --- |
| Primary | Z = 20 | Z = 320 |
| Secondary | X + Z = 30 | Y + Z = 530 |
| Tertiary | Y = 30 | −X = −70 |

Normalize both sides of each secondary equation by the square root of 2 before using unit-normal
offsets. The nominal intersection is (10,30,20); the measured intersection is (70,210,320).
Projection of the secondary normal gives positive X in {W} and positive Y in {B}; the construction
therefore gives a 90-degree rotation about positive Z. Rotating (10,30,20) gives (−30,10,20).
Subtracting that result from (70,210,320) gives translation (100,200,300).

The CAD origin is placed at (100,200,300), not at the measured intersection. The primary/secondary
normal angle is 45 degrees; perpendicular datum planes were not required.
These are exact synthetic inputs, not a robot measurement or an accuracy estimate.

## 5. CAD, datum identity and accessible regions

### 5.1 Native coordinates and face references

Preserve the model's native placements and convert length units to mm. Recentering on a bounding box or fitting a scale to the measured part would change the registration problem. The [OCCT STEP guide](https://occt3d.com/dev/doc/overview/html/occt_user_guides__step.html) describes unit conversion and assembly translation.

Identify each datum face within one workpiece and one import of its model. A change of placement preserves the native face. Changed CAD content or topology requires reassociation. A filename, transient display handle or STEP entity number alone cannot identify the corresponding physical face across exports.

### 5.2 Datum groups and patches

For each of the three roles, store associated planar faces, their nominal signed supporting plane
and the chosen free-space side. Several coplanar faces may describe one datum; compare their
planes using CAD tolerances before accepting the grouping. Preserve face locations and orientation.
An open surface without an unambiguous material side needs an explicit side selection.

Keep three different geometries:

- The infinite supporting plane used by registration.
- The finite trimmed CAD faces, including every inner hole boundary.
- Operator-selected usable patches and transfer geometry for the clamped setup.

Rectangular patches in fixed plane coordinates can describe allowed contact regions. Intersect their union with the trimmed faces to retain disconnected regions and exclude holes. An enclosing rectangle or convex hull can include empty space.

Use one selected reference face's stored plane origin and native in-plane direction to define the
datum's patch coordinates. Keep that direction as the first axis; cross the chosen outward normal
with the first axis to obtain the second axis in right-handed order. Retain the reference face and
these native-{W} coordinates when workpiece placement changes. Patch coordinates and grid spacings are in mm.
Generate a uniform grid anchored in those coordinates: integer multiples of the two positive
spacings inside the selected rectangles. Remove duplicates from overlapping rectangles.
Keep only points classified inside an associated trimmed face and satisfying the selected boundary
margin. Allow explicit added/removed contacts; retain their identities and apply the same region,
trim and margin checks to manually added contacts.

Report the generated and discarded counts. Reject an insufficient or effectively collinear set,
even if several patches were selected. No universal grid spacing, boundary inset or minimum useful
patch span is supplied by the research. The boundary margin must account for initial-placement
error and probe/setup geometry; CAD representation tolerance is not that margin.

## 6. Probing motion and search bounds

### 6.1 Inputs and local search geometry

Each datum pass needs a supported base-relative probe orientation, search feed, approach distance,
overtravel, retract distance, contact pattern and entry/exit/transfer routes.
The approach distance must also satisfy the accepted lead-in conditions after allowing for rough
position error toward the probe; otherwise an earlier-than-expected contact can occur before
settled search motion.
Transform each nominal material contact and outward normal from {W} using the accepted rough pose.
Construct the expected ball-centre contact by adding the accepted effective radius along that normal.
Start outside that centre by the approach distance; search toward material along the negative normal.
Maximum travel is the approach distance plus overtravel.

The probe orientation is selected in {B} under section 3.1; it does not follow CAD rotation merely
because contact positions do. Check tool/stylus access and robot inverse kinematics for that orientation.

Generate separate retract and transfer segments. A default straight transfer between retracted
starts is only a candidate. Permit explicit clearance waypoints and bypasses; never connect contacts
by continuous motion on a surface across holes. Sphere-centred CIRC transfers and sphere/strut
clearance calculations do not apply to a vice.

Regions and routes attached to the part use {W}; fixed fixture geometry and fixture-relative
waypoints use {B}. Resolve both into {B} for one immutable preparation snapshot.
The setup input must identify which frame owns a waypoint.
For unknown fixtures, require explicit routes/corridors rather than claiming automatic avoidance.
CAD contact membership does not establish probe-body or robot-link clearance; the current application
has no complete workpiece/vice collision calculation. Report the scope of the geometric checks.

### 6.2 Maximum search, detection and recovery

Check reachability, joint limits and relevant known geometry over the complete permitted search
and retract envelope, including the part beyond nominal contact. Treat intended probe deflection
separately from an unrelated-body collision; the permissible overtravel/stop budget remains a
physical input.

Nominal playback represents expected contact. Any extra search-envelope calculations are temporary
checks/diagnostic geometry, not measured points or additional claimed animation accuracy.
Braking distance, signal delay and permissible probe deflection must support the chosen search speed and overtravel.

For a 4 ms cycle and a search feed of 1 mm/s, each full-cycle increment advances 0.004 mm. Shorten the final increment as needed to reach the permitted search length. Round cumulative offsets to wire precision, difference consecutive rounded offsets, and check the represented endpoint against the search bound.

Retain the first valid trigger's actual angles. A completed stream without a trigger is a missed
search, never a surface point. Reject a pre-triggered probe. Missing detections, job mismatch,
RSI errors, disconnect or interrupted execution retain partial data and leave the accepted pose
unchanged. An incomplete three-plane data set cannot publish {W_P}.

Require evidence of normal completion for the same attempt as well as complete valid touches. The last trigger can precede a failure during retraction or return. A full touch count alone cannot establish that the robot reached its terminal pose.

Begin motion only from an established initial state with a checked route. Retract from the actual stopped state along the checked search corridor to a known clearance pose. A planned return HOME does not establish a safe recovery path from an arbitrary pose or a missed search.

## 7. Refinement and acceptance

Fit the completed pass, recompute the ordered registration and report:

- Contact counts, repeats and missing/failed observations by datum.
- Plane-fit root mean square (RMS) and maximum absolute residuals in mm; point spans and
  noncollinearity/conditioning diagnostics.
- Nominal/measured inter-plane angles and their differences in degrees.
- Search-direction versus fitted-normal mismatch and model coverage.
- Distances of measured surface estimates to the transformed nominal planes, including the
  secondary/tertiary disagreement that the ordered construction does not eliminate.
- Translation/rotation change from the rough result and displacement at selected part/task locations.

Compare these quantities with explicit task requirements. Numerical rank tolerances merely detect
an unusable calculation; they are not machining tolerances.
If the normal mismatch requires another pass, regenerate searches from the completed fit and inspect
the new routes/envelopes. Do not change a running job or correct contact motion continuously.
Repeat passes use fresh job identities and retain their earlier results.

A candidate can be calculated and inspected before accuracy requirements are supplied.
An acceptable refined registration additionally needs specified criteria and evidence that the
measurement model applies. A missing limit must remain "not specified", not count as a pass.
Do not assign the Precise classification solely because a procedure returned finite numbers.

Independent accuracy checks need known reference quantities with stated uncertainty, covering the
part region and robot/tool configurations used by the task. Extra touches from the same measuring
chain can reveal inconsistency but can miss shared systematic errors.
The sphere statistic chi95, the empirical 95th percentile of absolute verification residuals,
does not supply an absolute workpiece-registration tolerance. Its nominal sphere-radius uncertainty
also remains relevant to effective-radius compensation.
See the [research accuracy discussion](WORKPIECE_REFERENCE_RESEARCH.md#62-residuals-do-not-establish-downstream-machining-accuracy).

## 8. Placement changes and machining coordinates

Retain the nominal machining geometry and settings in {W} with their workpiece and CAD identity. Apply the accepted placement to points by rotation and translation, and to directions by rotation alone. Lengths and radii are invariant. Define the material side in workpiece coordinates. Observations acquired in {B} stay fixed when the nominal CAD moves. Registration does not deform CAD to reproduce measured form.

For a machining TCP target, composition gives:

$$
{}^{B}A_T = {}^{B}A_W\,{}^{W}A_T,
\qquad
{}^{B}A_F = {}^{B}A_W\,{}^{W}A_T\,\left({}^{F}A_T\right)^{-1}
$$

Here the flange-to-tool transform is the accepted machining tool model, distinct from the probe.
The current KRL/RSI route still requires its documented robot-base/WORLD alignment and null BASE.
Do not set KUKA BASE to the part frame while leaving base-relative targets/World increments unchanged.
A noncoincident WORLD configuration requires a separate consistent conversion of all targets and
correction directions; this design does not silently claim it is already supported.

A changed placement requires transforming the native targets into {B}, solving the robot motion again and resampling the resulting trajectory. Old joint angles, captures and correction tables still describe the earlier placement. Changing a datum, probe model, tool or route also requires checking which results depended on that input.

Preserve the accepted placement if a candidate fails. A live job, including transfers between searches, must finish or reach a known recovery state before a new placement can take effect. An idle RSI exchange, a cleared stream or a lost connection alone cannot establish physical completion. A controller-readable job from the old placement must be retired before another dependent start.

## 9. Outstanding measurement and motion requirements

The example STEP geometry and the sphere fit leave the following quantities and conditions open:

- Required workpiece/machining position and orientation errors, relevant task locations, and
  independent reference quantities/uncertainties.
- Accepted probe-model evidence, usable direction/orientation coverage, and permissible actual
  normal mismatch for the class-specific compensation model.
- Contact spacing, useful spatial span, allowable form/angle disagreement and conditioning limits.
- Rough-placement bounds, boundary margins, search/overtravel/retract values and stopping budget.
- Fixture/vice geometry or explicit permissible transfer routes, and the scope of collision checks.
- Verified start conditions, search capacity, terminal evidence and recovery for the intended physical job.

These are explicit inputs or commissioning results, not favorable defaults. Their absence does
not prevent offline construction/visualization, but does prevent claiming an executable, accurate
procedure for an arbitrary clamped part.
