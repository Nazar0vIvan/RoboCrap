# Chamfer geometry and path construction

This study derives the tool centre point (TCP) pose for a cylindrical cutter on a convex straight edge. The derivation allows different face and bevel angles. The numerical examples describe nominal geometry and motion.

## 1. Discretization at zero curvature

For a span lasting $T$ seconds, let $v$ be the profile peak speed in mm/s, $k$ the phase curvature bound in 1/mm and $a_t$ the tangential acceleration bound in mm/s². The Cartesian acceleration bound is $a=\sqrt{a_t^2+(v^2k)^2}$. Schedule $\max(1,\lceil T\sqrt{a/(8\epsilon)}\rceil)$ intervals for a chord tolerance of $\epsilon=0.01$ mm. A constant-feed straight span has $a=0$ and exactly one geometric interval. A straight ramp still subdivides for tangential acceleration. Reject negative/nonfinite bounds, zero arc speed, nonpositive length or time, excessive counts and intervals below time resolution. Keep the 4 ms sampling admission check separate.

A zero chord error describes the prescribed Cartesian path. A long straight span with only its endpoints stored can still show TCP deviation between knots during joint-spline playback. The RSI sampler performs a fresh seeded IK/FK check at every cycle. Dry Run alone cannot establish that the rounded stream passes or that the interpolated cutter stays within a machining tolerance. A separate playback accuracy requirement would need an explicit tolerance and sampling policy.

For comparison, the hole run in `records/2026-11-21_20-37-59_chamfer/` used a 0.5 mm chamfer at 45°, a 1 mm/s feed and symmetric leads of 30° and 10 mm clearance. Its three recorded phase end times were 15.001092, 63.278787 and 78.279879 s. The last planned time of 78.279878547 s corresponds to 19,570 motion increments at 4 ms and was followed by 50 settling cycles. These counts describe the sampled stream. The archive supplies neither the full source geometry nor a measure of cutter deviation during joint-spline playback.

## 2. Trimmed edge and convex material side

Use the trimmed line segment from one solid, with two distinct endpoints and exactly two distinct incident planar faces. Two infinite planes give an intersection line but do not identify its endpoints, the face trims or the material side. A boundary edge, seam, nonmanifold edge, coplanar split, curved edge, nonplanar neighbor or degenerate segment falls outside this construction. Account for native subshape locations and apply the workpiece placement once when expressing the geometry in the robot base frame. [Open CASCADE ancestor mapping](https://dev.opencascade.org/sites/default/files/documents/release_notes_7.2.0.pdf)

Establish **convex material side** at the edge interior. Use each face in its solid orientation, including reversed faces. In a section normal to the edge, identify each ray from the edge into its trimmed face. Verify that the sector between the rays with angle less than 180° lies inside the solid. A local point inside that sector and exterior-side probes outside it distinguish a convex ridge from a concave groove. Choose offsets above local classification tolerance and below distances to other trims. Reject ambiguous classification. Two unsigned normals, their acute angle, camera direction or traversal order cannot establish this result.

Choose the reference face independently of the order of the start and end vertices. Reversing travel keeps the removed material and tool side fixed. Swapping the reference face at a nonsymmetric bevel angle generally changes the cut.

## 3. From chamfer size to cutter pose

### Chamfer size and angle

For a straight edge, **size** $c>0$ is the setback in mm on the selected reference face, perpendicular to the edge. **Angle** $\alpha$ is the angle in that same normal section between the bevel and the reference face, measured at the setback point toward the original edge. For a hole, the setback is measured on the end plane and the angle from the hole axis. A 45° example alone cannot distinguish the conventions.

At any station on the sharp edge, name the original corner O. Mark U at distance $c$ along the reference-face ray and V at distance $b$ along the other face ray. Let $\beta$ be the **interior material angle** between the rays. The section triangle OUV has angles $\beta$ at O, $\alpha$ at U and $180°-\beta-\alpha$ at V. The sine rule gives

$$
b(c,\alpha,\beta)=\frac{c\sin\alpha}{\sin(\beta+\alpha)},\qquad
w(c,\alpha,\beta)=\frac{c\sin\beta}{\sin(\beta+\alpha)} .
$$

Here $w$ is the length of UV in mm. Require positive angles whose sum at O and U is strictly below 180°, a well-conditioned triangle, finite distances, and shoulders that fit the trimmed faces over the intended cut. A crossing trim or third face can invalidate part of an otherwise valid straight edge. Report an unsupported source instead of silently shortening it. For a right-angle corner, $b=c\tan\alpha$. At $c=0.5$ mm and $\alpha=30°$, $b=0.288675$ mm and $w=0.577350$ mm. Extruding UV along the edge defines the chamfer plane. Its outward normal points toward the side containing O. Retained material lies on the other side. The midpoint M of UV fixes the chosen contact station.

### Spindle pose and contact

Use {B} for robot base, {F} for robot flange, {F_S} for spindle assembly mounting flange, {ER} for the measured collet/shank-axis frame and {T} for the manual cutting TCP. The CMM scanned the clamped burr shank. ER Y gives its measured direction relative to {F_S}. Treat the cylindrical cutting envelope as concentric with that line and treat {F_S} and {F} as coincident after mounting. Record both assumptions. Projecting flange Z onto the plane normal to ER Y fixes a provisional roll convention. Spindle rotation makes individual tooth phase irrelevant. The ER coordinate convention still matters because the editable TCP translation and orientation are expressed in it.

Let E be the ER origin, H the orthogonal projection of T onto ER Y, and M the intended contact point. Let $r=3$ mm be the nominal radius. In {ER} the vector from E to T is the translation of the actual ER-relative TCP transform matrix. Its X/Z part runs from H to T. With $x_T,y_T,z_T$ the accepted TCP coordinates in ER, in mm, the radial distance $\rho$ and radial unit vector are

$$
{}^{ER}\bar r_{ht}=(x_T,0,z_T)^\mathsf{T},\qquad
\rho=\|{}^{ER}\bar r_{ht}\|,\qquad
{}^{ER}\bar e_{ht}={}^{ER}\bar r_{ht}/\rho .
$$

Require a finite, nonzero $\rho$ consistent with $r$ under the agreed tool tolerance. Report both radii on a mismatch. Do not silently rescale the manual TCP or change the diameter to fit it. A tolerance that admits a discrepancy must retain that discrepancy as nominal contact uncertainty.

Choose the desired ER Y direction along UV, perpendicular to travel and within the bevel plane. This makes the tangent generator of the cylinder cover the bevel width in one pass as the tool travels along the edge. Tangency alone leaves infinitely many in-plane axis directions. The choice of UV fixes that freedom. Choose its sign from the identified tip/holder direction and accessible side, independently of travel. Let the following BASE unit vectors denote the chosen shank direction and the outward bevel normal respectively:

$$
{}^{B}\bar e_y,\qquad {}^{B}\bar e_n .
$$

Construct the proper rotation from {ER} to {B} that maps ER Y onto the chosen shank direction and the measured radial unit vector onto the **negative** outward normal (axis to contact). The cross products of the two perpendicular unit directions complete the respective right-handed bases. This fixes roll even when $x_T$ and $z_T$ are both nonzero. Place T at M by subtracting the rotated E-to-T translation from the desired contact position. With base origin B and ER rotation as above,

$$
{}^{B}\bar r_{be}={}^B\bar r_{bm}-{}^{B}R_{ER}\,{}^{ER}\bar r_{et}.
$$

Build the ER transform matrix from this origin and rotation. Compose with the full accepted ER-relative TCP pose, including its ABC, and use the accepted flange-relative TCP transform matrix in the existing IK solver:

$$
{}^{B}A_T={}^BA_{ER}\,{}^{ER}A_T,\qquad
{}^FA_T={}^FA_{ER}\,{}^{ER}A_T,\qquad
{}^BA_F={}^BA_T\,({}^FA_T)^{-1}.
$$

Each transform matrix maps coordinates from its subscript frame to its pre-superscript frame. This gives one target TCP pose per station. For an exactly consistent nominal model, the cutter axis passes through a point $r$ outward from M, the TCP origin is M, and the axis is parallel to the plane. These three quantities can be reconstructed independently from the flange pose and tool data. Adding another 3 mm to the TCP target would offset the bevel. Changing only manual TCP ABC rotates the reported TCP axes while the reconstructed ER axis, contact and physical flange pose stay fixed for the same selected physical setup.

**Remaining physical inputs.** Identify the usable cutting length and its two axial limits in ER, the accepted axial contact station $y_T$, which sign of ER Y leads toward the holder, and which orientation leaves the holder accessible. With M at the middle of the bevel there must be usable cylindrical cutting length of at least $w/2$ on each side of that station. Shank/holder clearance, tip rounding, runout and mounting error limit what the nominal model establishes. Where limits are unknown, label the result as nominal and record the assumptions. The ER pose pair and CAD drawing do not establish cutting length, cutting-envelope coaxiality or flange coincidence.

### Leads, staging and motion

Use constant tool orientation along the straight cut. Let station $s$ be distance in mm along the ordered edge, zero at its entry vertex and $L$ at its exit vertex. For positive entry and exit spans $h_i,h_o$ in mm, translate the contact pose along the edge from $s=-h_i$ to 0 for lead-in, 0 to $L$ for machining, and $L$ to $L+h_o$ for lead-out. Each phase has an affine station law over its own progress from 0 to 1. Its TCP-origin differential is (phase length, 0), its curvature bound is zero, and its junction pose and direction match exactly. Reverse travel moves the entry span to the other endpoint. This convention measures each span from its respective **CAD endpoint** along the edge extension. The parallel contact line has the same station. It does not interpret the span as angular travel, vertical clearance or a fraction of edge length.

Retain a positive staging clearance $d$ in mm for this source. From each free lead pose displace the TCP by $d$ along the outward bevel normal, keeping that side's orientation. These give separate PsIn and PsOut. The two LIN transfers move between these staging poses and their respective free endpoints. The existing HOME PTPs complete the route. Entry/exit lengths are independent; one common clearance setting suffices. Neighboring material or a fixture can occupy an extension. Lead length alone establishes no collision clearance. Assess available space for the finite cutter at the selected endpoints; whole-robot collision certification is outside the evidence of this workflow.

For example, on a hypothetical 40 mm edge with 6 mm entry, 10 mm exit, feed 5 mm/s and ramp fraction 0.30, the phase intervals in mm are [−6, 0], [0, 40] and [40, 50]. The existing profile accelerates over the first 1.8 mm, cruises through the cut and decelerates over the last 3 mm. Movement times are 1.56, 8.00 and 2.60 s, totaling 12.16 s before settling or either staging transfer. Both staging poses are displaced outward from their free endpoints; they are 56 mm apart along travel.
