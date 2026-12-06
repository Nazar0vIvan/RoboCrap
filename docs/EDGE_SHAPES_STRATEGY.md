# Strategy draft: machining edges of different shapes

Research and open questions for edge types beyond the existing hole and straight-edge paths. Nothing here changes current code or contracts.

## 1. How CAM systems handle edge finishing

- **Geometry.** CAM works on a CAD boundary representation (B-rep): faces bounded by edges,
  with face adjacency. An edge is a curve shared by two faces; its curve is a line, circle,
  ellipse or B-spline/NURBS. Edge finishing needs, at every curve point, the position, the
  tangent and the two adjacent face normals.
- **Selection and chaining.** Edges are picked manually or detected automatically (Mastercam
  and BobCAD deburr: automatic edge detection with exclusions). Picked edges are chained end to
  end into open or closed contours with a direction and a start point. Corners between chained
  edges are joined round or mitred (FreeCAD CAM Deburr).
- **Toolpath.** A drive curve plus tool-axis control: the axis is derived from the two face
  normals (chamfer bisector), optionally with lead/lag, tilt and a tilt range. Chamfers are
  either constant width or constant depth (Autodesk Fusion deburr). Mastercam 2026 adds
  asymmetric edge breaking via tool-axis control.
- **Linking.** Lead-in/lead-out (tangent, arc, ramp), approach/retract to a clearance, links
  between passes, and gouge/collision checks against adjacent faces and fixtures.
- **Output.** A post-processor converts the toolpath into controller code. Robot CAM
  (RoboDK curve follow, SprutCAM X Robot chamfering, Robotmaster, PowerMill Robot) adds IK,
  configuration choice, singularity and joint-limit handling and uses the free rotation about a
  symmetric tool's axis; it writes KRL SRC/DAT with LIN/SPLINE blocks or streams to the robot.
  Large generated SRC files can exceed controller program memory (third-party reports).

## 2. A curve representation for additional edge types

The proposed curve abstraction supplies, for a parameter `t`, the edge point
and its first two derivatives, both face normals, and a curvature bound or estimate. Analytic
lines, arcs and ellipses and a fitted B-spline can all supply it.

## 3. Controller programs: generate code or generate data

The current RSI architecture already makes the SRC shape-independent: KRL executes PTP PsIn,
LIN LeadStart, an RSI stream and LIN PsOut, and only the data and the stream depend on the edge.
The [Chamfer contract](controller/RSI_Chamfer_CONTRACT.md#shared_datatxt) specifies the v3 file with full, independent PsIn and PsOut poses and the v2 reader convention. A multi-edge job would additionally need a sequence of targets and a stream for each edge.

Generated SRC/DAT is needed only to run native KRL motion (LIN/SPLINE blocks) instead of RSI.
A middle option keeps one SRC and reads point arrays from the file, executing
`LIN P[i] C_DIS` in a loop. SPLINE blocks cannot be built from a loop, because a spline block
contains only spline segments.

Ways to get files onto a KR C4 without WorkVisual:

| Method | Source | Notes |
| --- | --- | --- |
| Navigator copy from USB or network, or File > Restore from the network archive path | KSS 8.3 SI 7.4, 7.10 | Manual operator step, Expert user group |
| Data file read at runtime (current: `krl_mount`, `krl_fscanf`) | CREAD/CWRITE 6.16 | No program transfer; already in use |
| `$CMD` `RUN/STOP/CANCEL` from a submit program | CREAD/CWRITE 7.2 | Selects existing programs; does not transfer files |
| C3 Bridge Interface Server on the controller (TCP 7000) | RoboDK docs, c3 project | Third-party; uploads/downloads programs, selects them, reads/writes variables |
| KukaVarProxy / OpenShowVar | GitHub projects | Third-party; global variables only |
| Windows share of the controller drive | Third-party reports | Unofficial; copying outside the HMI is discouraged; selection compiles |
| KUKA.DirectoryLoader | KUKA option, third-party reports | Licensed; reportedly AUT EXT only (unverified) |

Recommendation: keep generating data, not code, while RSI is the execution method. Revisit
code generation only if native KRL motion is chosen (question G1).

## 4. Candidate architecture (to be confirmed by the answers)

1. Scene: an Edge object owns a curve value (line, arc, ellipse, B-spline) plus its two
   source surfaces, its trimming endpoints and open/closed state.
2. Geometry: intersections per surface pair (plane x plane, plane x cylinder including the
   axis-parallel case, plane x cone, cylinder x cylinder as a fitted B-spline), or a curve fitted
   directly to probe points along the edge.
3. Path: `ChamferPath` takes the curve abstraction; leads become shape-independent (tangent
   extension or bisector approach). See the [Chamfer geometry and path study](studies/CHAMFER_GEOMETRY_AND_PATH_CONSTRUCTION.md) for the existing straight-edge construction.
4. Validation: replace ellipse-coefficient curvature bounds with a per-curve bound.
5. Multi-edge export: if several edges must share one run, define how the file orders their targets and streams.

## 5. Questions that decide the strategy

A. Edges and parts
1. Which edge types are needed next, beyond the existing hole and straight external edge? Give two or three real parts that require arcs, free-form splines or additional surface intersections.
2. Which surface pairs form them: plane x plane, plane x cylinder (axis tilted or parallel to
   the plane), plane x cone, cylinder x cylinder, free-form?
3. Open edges, closed loops, or both? Convex edges only, or concave (inside) edges too?
4. Operation: chamfer only, or also edge rounding/deburring? Size range and tolerance?

B. Geometry source
1. On a located STEP part, which features also need measurements near the edge? See the [local measurement study](studies/ROBOT_LOCAL_MEASUREMENT_ACCURACY.md).
2. How are free-form edges measured: points on both adjacent faces, or points along the edge?
3. How are the ends of an open edge defined: from the measured surface extents, by picking,
   or by probing the end faces?

C. Chains and corners
1. Must connected edges (for example a pocket outline of lines and arcs) be machined in one
   continuous pass, or edge by edge?
2. How should sharp corners be handled: stop and reorient, round join, or split into passes?

D. Tool
1. The same conical chamfer tool for all shapes? Is it rotationally symmetric, so rotation
   about its axis is free for reach and singularity avoidance?
2. Is the tool axis fixed by the chamfer angle (bisector), or are lead/lag/tilt settings needed?
3. Is the cutting direction fixed (climb or conventional)?

E. Leads and staging
1. For an open edge that ends at a wall, may the tool not overrun the end? Is a ramp-in along
   the edge acceptable?
2. Should PsIn/PsOut be per edge, or a common clearance plane for several edges?

F. Job
1. One edge per KRL run, or several edges per run? Who chooses the order?
2. Is collision checking against the workpiece and fixtures required, or does the operator
   verify clearance in T1?

G. Execution
1. Keep RSI streaming for every shape, or allow native KRL motion (generated or data-driven)?
2. Is a PC-in-the-loop 4 ms stream acceptable for long edges (minutes of motion)?
3. May third-party software (C3 Bridge) be installed on the controller? Which KUKA options are
   licensed besides RSI (EthernetKRL, DirectoryLoader)?

H. Scope
1. Does force correction stay out of scope? Contact-force following would keep RSI mandatory.

## Sources

- FreeCAD CAM Deburr: https://wiki.freecad.org/CAM_Deburr
- BobCAD deburring: https://bobcad.com/tech-tuesday-3-ways-to-deburr-parts-with-cad-cam/
- Mastercam 2026 asymmetric deburr: https://my.mastercam.com/whats-new-2026/whats-new-2026_asymmetricoptions/
- Fusion deburr forum thread: https://forums.autodesk.com/t5/fusion-manufacture-forum/5-axis-deburr-touching-faces/td-p/13969936
- SprutCAM robotic deburring: https://sprutcam.com/el/?p=192506
- RoboDK Curve Follow Project: https://robodk.com/doc/en/Robot-Machining-Curve-Follow-Project.html
- RoboDK KUKA driver (C3 Bridge): https://robodk.com/doc/en/Robots-KUKA-RoboDK-driver-KUKA.html
- KukaVarProxy message format: https://github.com/kyjanond/kukavarproxy-msg-format
- KRC4 program size report: https://industrialmonitordirect.com/blogs/knowledgebase/resolving-kuka-krl-program-file-size-errors-on-krc4
- DirectoryLoader report: https://industrialmonitordirect.com/blogs/knowledgebase/configuring-kuka-directoryloader-on-krc4-without-plc
- KRC4 program transfer without WorkVisual: https://industrialmonitordirect.com/blogs/knowledgebase/kuka-krc4-program-edit-without-workvisual-methods
- KUKA manuals in <manuals folder>/KUKA (E:/Qt/QtProjects/manuals on the first PC,
  D:/Qt/QtProjects/manuals on the second PC): KSS 8.3 SI 7.4/7.10, CREAD/CWRITE 6.16/7.2.
