# External Chamfer: dynamics at the two RSI lead junctions

**Decision: retain the existing checks. No additional numerical rejection threshold for these junctions is established by the available evidence.** The angular velocity of the prescribed tool centre point (TCP) frame can change abruptly. That warrants examining the rounded commands, particularly the changes in joint velocity. It does **not** establish a violation of the KUKA programmed orientation acceleration limit. Nor does passing Sampling establish physical feasibility.

This assessment concerns the KR10 R1420, KR C4 smallsize-2, KSS 8.3.31 and RobotSensorInterface (RSI) 3.3, program 3 in Automatic External mode (`docs/code_context/ARCHITECTURE.md:11–17`). It is a source and manual review, not a controller trace, a test of a particular workpiece or a release for motion. The example below is calculated, not measured.

## 1. Which motion reaches the controller?

`controller/krl/R1/Program/RSI/RSI_Chamfer.src:20–81,119–123` reads the job, visits HOME, sets `$BASE=$NULLFRAME`, assigns the saved `$TOOL`, selects `$ORI_TYPE=#VAR` and sets transfer `$VEL.CP` and `$ACC.CP`. It commands point-to-point (PTP) motion to PsIn and linear motion (LIN) to LeadStart. **One** `RSI_ON(#RELATIVE)` / `RSI_MOVECORR()` interval covers Lead-in, Machining and Lead-out. After successful completion and `RSI_OFF()` the robot travels by LIN to PsOut and PTP to HOME. Neither internal junction is a KRL motion command, a stop, a blend or the start of a new RSI context.

RSI §§2.4.1–2.4.3, pp. 16–19 and §§7.1.4–7.1.6, pp. 40–42 distinguish a correction superposed on a programmed path from this purely sensor-guided motion. The latter has no programmed destination during the exchange. Relative corrections accumulate. The default `#IPO_FAST` period is **4 ms**; 12 ms with `$FILTER` describes `#IPO`. Neither the latter filter nor a particular drive response can be assumed here. The default `#RSIBRAKE` concerns termination, not a lead junction. The [KUKA RSI overview](https://www.kuka.com/en-gb/products/robotics-system/software/hub-technologies/kuka_robotsensorinterface) also describes 4 ms processing; the versioned manuals below determine applicability.

The loaded export is `controller/rsi_config/RSI_ChamferMotion.rsi`, not the probe graph. Lines 4–110, 152–165 and the six `SIGNALSWITCH` objects route Ethernet XYZABC through the local Start selection to `POSCORR1` in WORLD, otherwise selecting zero. No explicit smoothing block intervenes. The correction frame is at the TCP; the rotation does not orbit the WORLD origin. The desktop assumes robot base and WORLD coincide. Archived `$ROBROOT` is zero (M:98); assigning `$BASE` alone does not prove live alignment.

## 2. Limits and what they actually constrain

Manual abbreviations and archive paths are defined in §6. These are repository settings and an archived snapshot, not readback from a running controller.

| Quantity | Value and source | Applicability |
| --- | --- | --- |
| Programmed continuous-path (CP) velocity and acceleration | M:274–277, `$VEL_MA`: CP 3 m/s, ORI1 and ORI2 400°/s each. `$ACC_MA`: CP 10 m/s², ORI1 and ORI2 1,000°/s² each. SV §§3.4–3.5, 3.226–3.228, pp. 14, 112–113; KRL pp. 10–12; SI §9.6, p. 280. | CP limits programmed path motion, ORI1 swivel and ORI2 rotation. The reader checks the two CP transfer values. There is no documented comparison of a WORLD angular-velocity difference during MOVECORR to either ORI field. Neither field is an Euler coordinate or a bound on the norm of a 3D angular acceleration. `$ACC_OV` describes override changes. |
| Programmed axis motion | SV §§3.6–7, pp. 14–15 and §§3.229–231, pp. 113–114. `controller/krl/R1/Program/UTILS/INIT_PTP_VEL.src:8–16` sets `$VEL_AXIS` to 10% outside T1. | PTP percentages are not scalings of the RSI stream. With dynamic planning, `$ACC_AXIS` is a percentage of torque available for acceleration; the `$RAISE_TIME` fallback is for no dynamic model. Neither yields a fixed acceleration in °/s² here. |
| Programmed spline jerk (rate of change of acceleration) | M:275 `$JERK_MA`: CP 500 m/s³, ORI 50,000°/s³, A1–A6 1,000°/s³ each. SV §§3.87–88, p. 49; §§3.66–67, pp. 39–40; §§3.194–195, pp. 95–96. | SV marks legacy `$JERK` irrelevant from KSS 8.2. `$GEAR_JERK` is a percentage of dynamic-model data; higher-profile spline restrictions concern KSS planning. A CAD spline and a desktop playback spline are not KRL SPLINE instructions. |
| Individual RSI correction | `POSCORR1` lines 94–108: LowerLim/UpperLim X, Y, Z each −1,000 to +1,000 mm; MaxRotAngle 3,600°. RSI §3.1, p. 23 and §11.2.10, p. 77. | The object limits correction and processing continues on clipping. Applied motion can then differ from the PC reconstruction. These are amounts, not rates. |
| Overall RSI correction | `POSCORRMON1` lines 152–165: MaxTrans 1,000 mm, MaxRotAngle 3,600°. RSI §3.1, p. 23 and §11.2.1, p. 73. | Exceeding the overall limit stops signal processing and requires program reset. The manual defaults (individual ±5 mm or 5°, overall ±6 mm or 6°) are not these configured values. Neither value specifies a limit per second or per second squared. |
| Cartesian acceleration monitoring | M:197–199: `$ACC_CAR_TOOL` zero, `$ACC_CAR_STOP=FALSE`, `$ACC_CAR_LIMIT` all zero. SV §§3.8–9, pp. 15–16. | Monitoring is disabled in this snapshot. When enabled the documented comparison concerns X, Y, Z and their resultant; A/B/C acceleration is not evaluated. Zero is not a zero-motion threshold. |

The desktop reports the largest **single absolute XYZ component** relative to LeadStart and the largest **shortest rotation angle** from the initial frame (0–180°). Neither is a dynamic check. For example, hypothetical offsets of 800 mm in X and 800 mm in Y give an 800 mm component maximum but a 1,131 mm resultant. A whole revolution can finish at zero shortest angle. Do not equate these summaries to both monitor algorithms or divide 3,600° by 4 ms. The cited RSI text does not specify enough about the internal accumulation, rotation representation and comparison to certify the monitor results from those summaries. Correction-range verification is separate from the boundary dynamics question.

### Physical axes and drive data

M:100–119 gives motor-to-axis ratios and rated motor speeds in revolutions/minute, **not** degrees/second. For a single uncoupled axis with a known ratio, multiplying rated rpm by 6 and dividing by motor revolutions per axis revolution converts to nominal °/s (360° per revolution, 60 s per minute). A1 gives 4,777.14307 × 6 × 7 / 912 ≈ 220°/s. A3 gives 4,900.99805 × 6 / 109 ≈ 269.78°/s, not exactly the model's 270. A5/A6 have a nonzero coupling entry `$COUP_COMP[5,6]` of −43/2200 (M:22–52). Independent joint limits are not a complete motor-speed calculation.

| Axis | Position range (°) | Desktop rated speed (°/s) | Nominal travel in 4 ms at that speed (°) | Archived `$AXIS_JERK` (°/s³) |
| --- | ---: | ---: | ---: | ---: |
| A1 | −170 to 170 | 220 | 0.880 | 153170.547 |
| A2 | −185 to 65 | 210 | 0.840 | 105772.289 |
| A3 | −137 to 163 | 270 | 1.080 | 66455.1563 |
| A4 | −185 to 185 | 381 | 1.524 | 582760.500 |
| A5 | −120 to 120 | 311 | 1.244 | 597124.0 |
| A6 | −350 to 350 | 492 | 1.968 | 1087536.38 |

Sources: `src/application/robot/robotdefinition.cpp:19–26`; M:351–370, 625–631. The displacement column is speed × 0.004 s before numerical tolerance. **The final column is not an RSI rejection table.** The archive labels permitted axis jerk but does not establish that the controller compares these values with the third difference of unfiltered 4 ms desktop inverse-kinematics angles. A jerk value is not an acceleration limit.

M:139–145, 302–306, 337–350 also records `$VEL_MOT_MON` = 136 on each robot axis, `$GEARTORQ_MON=TRUE`, `$ACC_ACT_MA` = 250%, `$VEL_ACT_MA` = 110%, `$ILLEGAL_SPEED` = 200% with pre-filter monitoring enabled, and `$COM_VAL_MI` = 150% with `$TL_COM_VAL` = 50 ms. The comments identify setpoint or motor monitoring, not a conversion from raw corrections to permitted acceleration. In particular **250% of an unspecified reference is not 250°/s² or 2.5 times ORI1**. The protected quantity, reference, filtering, duration and applicability to this RSI mode must be known. `STEU/Mada/$custom.dat:111–112` selects `$CP_VEL_TYPE=#VAR_T1`; do not assume automatic retiming in AUT EXT.

R:7–30 identifies the KR10, `$ADAP_ACC=#STEP2`, `$OPT_MOVE=#STEP2`, model-based control, torque monitoring, default loads and `$DYN_DAT`. SI §6.14, pp. 180–181 identifies non-`#NONE` acceleration adaptation; it does not prescribe a MOVECORR acceleration law. R:932–940 describes emergency stopping, not working torque limits. Holding torque depends on posture and load; achievable motor torque depends on speed (SV §3.68, p. 40 and §§3.222–223, pp. 110–111). Joint acceleration also depends on inertia, coupling and process forces. The archive is not an identified inverse-dynamics calculation for this cut.

The program assigns `$TOOL`, not an explicit spindle `$LOAD`. The 10 kg default in R:23 is not evidence of the active or mounted load. SI §§5.11–5.11.4, pp. 148–149 and SV §§3.99–100, pp. 53–54 distinguish tool geometry from mass, flange-relative centre of mass, principal-axis orientation, moments of inertia and supplementary loads. The open KSS32006 PTP observation in `docs/WORKFLOW_VALIDATION.md` under “Mounted load and PTP dynamics” is not a measured RSI boundary limit.

## 3. Where the angular velocity changes

`src/trajectories/chamfer/chamferpath.cpp:220–275,299–311,371–380,450–470` combines the native section frame with the fixed TCP pose in that section. The lead changes only the edge and TCP origins along the endpoint tangent. The machining portion still uses the native frame at each cut fraction. Reverse evaluates one minus the directed cut fraction and negates the tangent extension. Flip reverses the tool reference frame's Y axis (ER Y), not the direction into the material.

| Reverse | Flip | Entry free end | Exit free end | ER Y compared with unflipped at each end |
| --- | --- | --- | --- | --- |
| Off | Off | Native 0, negative entry length | Native 1, positive exit length | Same |
| Off | On | Native 0, negative entry length | Native 1, positive exit length | Opposite |
| On | Off | Native 1, positive entry length | Native 0, negative exit length | Same |
| On | On | Native 1, positive entry length | Native 0, negative exit length | Opposite |

**Staging and clearance, by source inspection.** At zero extension the complete pose equals the adjoining cut pose. For each free end `stagingPose()` copies that end's orientation and subtracts staging distance times the held inward radial normal from the TCP origin. `SceneMachining::coverageError()` (`src/application/scene/scenemachining.cpp:283–300,330–332`) takes the same free end, converts it to native coordinates and uses the negative of that normal as outward. The band centre is the free TCP shifted outward by the applied TCP radius. The axis is ER Y recovered from the TCP rotation and inverse TCP-in-ER rotation. The nominal radius is 3 mm; the centred length is √2 times the setback. The sweep displacement is the same outward staging offset, traversed in reverse on entry.

`src/viewport/occt/straightedge.cpp:543–568` constructs the swept circular face as a slot and extrudes it axially for positive length. Flip exchanges the two axial ends without changing the ideal centred volume. At zero setback the slot remains. An unresolved distance, inner solution or distance not strictly above the edge tolerance rejects Generate. This covers the two staging LINs, not the entire cutter, lead travel, fixtures or robot. On a curved edge the revised lead normal can change staging positions and clearance; both are recalculated. No particular solid was tested.

### One-sided rates

Fix the selected edge, mounting, setback and tool. Let $u$ be canonical trim fraction, $s(u)$ sharp-edge distance in mm and $\theta(u)$ signed tangent angle in radians about the fixed section normal. Let $d$ be the signed section-Y offset of the TCP midpoint in mm. Primes mean differentiation with respect to $u$. For the regular offset, define $g(u)$ as TCP distance per unit trim fraction and $\kappa(u)$ as signed turn per mm of TCP travel in canonical order:

$$
g(u)=s'(u)-d\,\theta'(u)>0,\qquad
\kappa(u)=\frac{\theta'(u)}{g(u)}.
$$

These are `section.offsetSpeed(d)` and `section.turn / section.offsetSpeed(d)`, not sharp-edge curvature and not the whole-cut absolute bound. See `src/geometry/include/geometry/straightedge.h:10–24`, `src/viewport/occt/straightedge.cpp:123–175` and `src/trajectories/chamfer/chamferarclength.cpp:139–156`. At internal spline knots the code compares the one-sided point, tangent and signed sharp-edge turn per mm. With fixed offset and a regular denominator, matching sharp-edge curvature gives matching offset curvature. It need not give continuous curvature derivative.

Let $v$ be the positive machining feed in mm/s, $\sigma$ be +1 forward or −1 reversed, and $W$ denote WORLD. The unit vector on the right is the fixed section Z axis expressed in WORLD. The left side is the prescribed angular velocity of the TCP frame in WORLD (rad/s), excluding spindle motor rotation. The section rotates by the signed turn per mm times the distance travelled; the TCP has a fixed orientation relative to that section.

$$
{}^{W}\bar{\omega}_{\mathrm{cut}}(u)=\sigma v\,\kappa(u)\,{}^{W}\bar{e}_z.
$$

Both leads have zero analytical angular velocity. The entry change is the cut value at the directed start; the exit change is **minus** the cut value at the directed end. Flip changes a fixed rotation relative to the section, which cancels from the WORLD rotation difference, but can change the joint solution. Straight gives zero; an arc gives magnitude $v/r$ for offset TCP radius $r$ in mm about the **arc centre**, not cutter radius. A spline needs the respective one-sided endpoint curvatures; zero endpoint curvature removes that particular rate jump, not all acceleration or jerk. A nonzero ideal step has no finite classical angular acceleration at the join. The finite differences below describe sampled commands, not that derivative or a measured drive peak.

## 4. How to evaluate the actual command sequence

Use `src/trajectories/chamfer/chamferrsistream.cpp:36–93,97–175`, `src/trajectories/motion/rsicoordinates.h:12–41` and `src/geometry/include/geometry/searchprofile.h:8–14`. For a saved job, use matching `session.json` inputs, `shared_data.txt` and `plan.csv` (`src/application/scene/scenemachiningpreparation.cpp:69–130,511–554`). Do not use the Dry Run spline or differences of the absolute `target_a_deg`, `target_b_deg` and `target_c_deg` columns.

1. **Place the junctions on the clock.** Set $h=0.004$ s. The first two entries of `phase_end_times_s` give the junction times from the start of Lead-in, the third gives total analytical duration $T$ in seconds. Index $k=0$ denotes rounded LeadStart, not a transmitted increment. For $k=1,\ldots,N$, with $N=\lceil T/h\rceil$ corrected for floating-point roundoff, the analytical target time is $t_k=\min(kh,T)$. The final target can be clamped to $T$; its command still occupies **one full cycle**. Include the preceding stationary state and 50 trailing zero cycles (0.200 s), which are not extra moving rows of `plan.csv`.
2. **Reconstruct each pose.** Start from the six-decimal LeadStart row of the v3 file. For each moving row take its six rounded `increment_*` fields. Add XYZ in mm independently to the previous position. For rotation let $R_k$ be the rotation matrix from TCP frame $k$ to WORLD and $D_k$ the WORLD correction rotation. Let $a_k,b_k,c_k$ be that row's relative A, B, C in degrees converted to radians; $R_z,R_y,R_x$ denote right-handed rotations about the corresponding axes. The sampler multiplies the desired rotation by the transpose of the preceding reconstructed rotation, extracts principal Z-Y-X angles and rounds them in degrees. Use the same `euler2rot` convention for the initial frame and every increment.

$$
D_k=R_z(a_k)R_y(b_k)R_x(c_k),\qquad R_k=D_k R_{k-1}.
$$

3. **Compute angular velocity and acceleration.** The spatial relative rotation is $D_k=R_k R_{k-1}^{\mathsf T}$ up to numerical precision. Define $\phi_k$ as its principal angle in radians and the unit vector below as its axis in WORLD. For a proper rotation, $\phi_k=\arccos(\operatorname{clamp}((\operatorname{tr}(D_k)-1)/2,-1,1))$, where the trace sums diagonal entries and clamp confines roundoff to the valid cosine range. The rotation vector is the principal rotation logarithm in vector form, zero for identity. Divide by $h$ for the equivalent constant angular velocity over that interval. Subtract consecutive velocities in the **same frame** and divide by $h$ for angular acceleration in rad/s² centred at sample $k$.

$$
{}^{W}\bar{\rho}_k=\phi_k\,{}^{W}\bar{e}_{\rho_k},\qquad
{}^{W}\bar{\omega}_{k-1/2}=\frac{{}^{W}\bar{\rho}_k}{h},\qquad
{}^{W}\bar{\alpha}_k=
\frac{{}^{W}\bar{\omega}_{k+1/2}-{}^{W}\bar{\omega}_{k-1/2}}{h}.
$$

Use a stable angle-axis extraction (for example a normalized quaternion with nonnegative scalar part); a half-turn needs branch resolution and a sampled orientation alone cannot reveal extra revolutions. Multiply by $180/\pi$ to report degrees instead of radians. Compare **vectors before taking norms**: equally fast opposite turns do not cancel the change. A change of absolute A from +179° to −179° at fixed B and C represents a 2° shortest turn, not −358°. Even unwrapped Z-Y-X rates act about different axes; the A and C axes coincide up to sign at pitch ±90°. Neither differencing absolute Euler components per second nor dividing the norm of a relative Euler triple by the period generally gives the physical angular speed.

4. **Compute joint demand.** Let $q_{i,k}$ be the continuously wound angle in degrees of robot axis $i$ (1 through 6) from the seeded inverse kinematics (IK) of the reconstructed pose. Use the checked `a1_deg` through `a6_deg` columns for archive review, not angles re-wrapped at ±180°. Let $w$, $\alpha$ and $j$ below denote joint speed (°/s, signed), acceleration (°/s²) and jerk (°/s³), respectively.

$$
w_{i,k-1/2}=\frac{q_{i,k}-q_{i,k-1}}{h},\qquad
\alpha_{i,k}=\frac{w_{i,k+1/2}-w_{i,k-1/2}}{h},\qquad
j_{i,k+1/2}=\frac{\alpha_{i,k+1}-\alpha_{i,k}}{h}.
$$

5. **Keep the intervals on both sides.** For junction time $t_b$, let $m=\lfloor t_b/h\rfloor$. Inspect intervals ending at $m$, $m+1$ and $m+2$ and both adjacent rate differences; include a further interval on each side for jerk. Retain the signed components, peaks, axis, sample index and time. Scan the full sequence too. Do not insert a fictitious boundary sample, split a tick, restart the previous velocity or compare only the magnitudes. Use full-precision reconstructed IK in the sampler; differentiation amplifies rounding and measurement noise. A one-unit change in a six-decimal degree increment about a single axis changes the rate by 0.00025°/s and one acceleration difference by 0.0625°/s².

For example, hypothetical consecutive A4 increments of 0.004° and 0.008° give 1 and 2°/s, both below 381°/s. The change is 1°/s over 0.004 s, or 250°/s². Passing the speed check does not evaluate that acceleration. The 60°/s² HOME parameter discussed below is not its limit.

### Worked example: why clock alignment matters

Use the defaults $v=5$ mm/s, Lead-in length 5 mm and ramp fraction 0.30 (`src/application/scene/scenegeometry.h:48–58`). Choose a **hypothetical** offset arc radius of 50 mm and sweep of 0.5002 rad so one junction is on a tick and the other halfway between ticks. Assume positive rotation and ignore rounding here.

- Lead-in takes twice the ramp distance divided by feed plus cruise distance divided by feed: $(2\times1.5+3.5)/5=1.300$ s, exactly 325 cycles. The following full cut tick turns by $(5/50)\times0.004=0.0004$ rad (0.02292°). The angular rate changes from zero to 0.1 rad/s. The discrete acceleration magnitude is $0.1/0.004=25$ rad/s², about **1,432°/s²**. The cut's TCP normal acceleration is only $5^2/50=0.5$ mm/s².
- The cut lasts $50\times0.5002/5=5.002$ s. Exit at 6.302 s falls inside the 6.300–6.304 s interval. The rates over the last full cut interval, mixed interval and first full lead interval are 0.1, 0.05 and 0 rad/s. The two differences each give −12.5 rad/s², about **−716°/s²**. The analytical step magnitude is identical at both ends.

A comparison to 1,000°/s² would flag only entry in this example. The alignment effect is real for sampled commands; the cited manuals do not identify this finite difference as the quantity limited by ORI1 or ORI2. The example predicts neither a controller fault nor a safe cut.

## 5. What already rejects a path, and where a new check would belong

**Generate and Dry Run.** `src/trajectories/chamfer/chamfercentralmotion.cpp:65–106,137–175` uses separate lead lengths, ramp fraction, cut distance and feed. At a junction it selects the next phase; the shared pose is exact. The central time law is unchanged. Staging LIN distances and transfer settings are unchanged; new staging IK can change HOME joint travel and therefore PTP preview duration. `chamfermotion.cpp:11–20,66–86,119–134` in the same directory builds the two LINs and one central joint spline. `chamfercentralvalidation.cpp:9–66` controls preview spacing using the 0.01 mm chord criterion, 4 mm External spacing and quadrant bound on cut turning. None is an angular acceleration test.

`src/trajectories/motion/motionbuilder.cpp:10–35,104–187` checks seeded solutions, interval and grouped joint speeds and the norm of the change in prescribed XYZ velocity divided by the time between interval midpoints. Grouped intervals are at least 0.0001 s; rest applies at the ends of the central path, not at each join. Joint acceleration must be finite but its magnitude is not limited. `jointsegments.cpp:38–70,176–188,210–220,291 onwards` in the same directory bounds joint spline positions and speeds at extrema. The default 60°/s² joint parameter is for HOME PTP animation timing (`src/trajectories/include/trajectories/timedmotion.h:12–26`). Dry Run evaluates stored joint polynomials (`src/trajectories/motion/timedmotion.cpp:8–43`); smooth playback guarantees neither exact lead orientation between knots nor smooth 4 ms commands.

**RSI Sampling.** `RsiStreamSampler::run` requires the shortest saved central interval to be at least 4 ms for the position chord argument and limits moving cycles to 200,000. It samples the analytical path, not those preview polynomials. `startCycle` and `appendCycle` use the rounded reconstruction and preceding accepted joint configuration. `src/trajectories/motion/tcpsolver.h:13–65` checks IK, position limits and forward kinematics (FK) at flange and TCP. Reconstruction tolerances are 0.0001 mm in position norm and 0.000001 per rotation entry. Sampling limits each absolute joint secant speed to the model rating and the norm of successive reconstructed XYZ velocity differences divided by 0.004 s to the configured Cartesian bound (default 10,000 mm/s²), including rest at start and stop. Relative tolerance is 0.000001 (`src/trajectories/motion/jointsegments.h:19`). The endpoint must retain Status and differ by less than 180° on each saved joint. Sampling does not check joint acceleration magnitude, joint jerk, TCP angular velocity or acceleration, or available motor torque.

**Why existing checks are not a proof.** Even if translational speed is continuous, changing frame rotation changes the required motion of the offset flange. The same change can demand very different joint rates depending on posture, branch and tool. SI §9.11, pp. 304–305 explains why small Cartesian movements can require large joint movements near singularities. A speed limit alone does not bound the change of speed tightly enough to establish dynamic feasibility. RSI §2.4, p. 16 explicitly assigns responsibility for preparing correction signals to avoid mechanical damage, including vibration.

**Decision point.** If a documented bound becomes available for this mode, evaluate the specified quantity on the specified signal, not a surrogate. For example, a limit on per-axis commanded velocity change over successive 4 ms intervals would use the signed joint secants in §4 and the specified per-axis limit, not the programmed swivel acceleration. A torque envelope would require a validated dynamics and drive model, not just another difference. For a command-side test, the proper location is `RsiStreamSampler::appendCycle` after rounded reconstruction and checked IK, before accepting the increment or replacing the previous seed. Keep history across both junctions, include initial rest and trailing zeros in `run` and report the first violating cycle. This belongs before publication, not in the geometry evaluator, playback, or UDP callback. **No such rejection, retiming or controller change is made here.**

### Evidence still needed

1. A KUKA definition for this KSS/RSI build and KR10 of the applicable motion quantity, reference frame, units, numerical limit, time window, interpolation/filtering, coupling and any load dependence during relative Cartesian `#IPO_FAST` MOVECORR. Specifically establish the meaning of `$AXIS_JERK` and the reference for `$ACC_ACT_MA` at the relevant point in the controller. A documented physical envelope plus a validated mapping from commands to that envelope could also support a criterion.
2. Actual mounted and configured loads, active tool and controller revision, drive characteristics and relevant process forces. A TCP transform or a previous successful job does not supply these.
3. For physical assessment, time-aligned controller setpoints, actual axes, tracking error, currents/torques and diagnostics across both joins. Compare contiguous controller cycles with the matching stream indices, allowing for measured command-to-response delay. Separate cycle loss, clipping and holds from intended commands. `controller/rsi_config/RSI_EthernetConfig.xml:9–31` requests RIst, AIPos, MACur and Delay, not RSol/ASPos setpoints (RSI §7.4.5, p. 52). Actual-position differences are noisy estimates; currents are not directly joint torques. Traces can demonstrate response in the measured case, not define a universal threshold.

RSI §2.3.2, pp. 13–15 and §7.4.3, pp. 49–50 require timely replies with matching IPOC (controller cycle timestamp). The configured `HOLDON=0` resets late correction outputs. `src/devices/rsi/rsidevice.cpp:333–346,407–423,581–610` checks request continuity, delay and local write completion and advances the stream in the cutting state. A timely local write is not confirmation of the controller's resulting motion. A missing command can introduce a different rate change from the one calculated above.

## 6. Source key

Page numbers refer to the printed English editions under `../manuals/KUKA/`.

- **RSI** — `KUKA RobotSensorInterface 3.3. KSS 8.3 and 8.4.pdf`, KST RSI 3.3 V4, 17 June 2016.
- **SI** — `KUKA KSS 8.3. Operating and Programming Instructions for SI [ENG].pdf`, KSS 8.3 SI V4, 14 January 2015.
- **SV** — `KUKA System Variables 8.1, 8.2 and 8.3.pdf`, Systemvariablen V2 en, 16 August 2012.
- **KRL** — `KUKA KRL-Syntax 8.x.pdf`, Quickguide, “Motion programming”, pp. 10–12.
- **M** and **R** — `controller/snapshots/2026-11-14/R1/Mada/$machine.dat` and `controller/snapshots/2026-11-14/R1/Mada/$robcor.dat` respectively. STEU paths use the same snapshot root. Numbers after colons are source lines. The controller/PC frame and archive conventions are in `docs/controller/RSI_Chamfer_CONTRACT.md`, “Frames”, “Sampling and correction tables” and “Run records”.
