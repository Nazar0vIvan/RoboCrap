# Planar and spherical Scan controller contract

The PC requests program 2. CELL acknowledges PGNO 1 and calls RSI_Probe_Scan. The successful 2026-11-28 scan records normal operation on measured EG22 with the three-plane G2 path, Refine Job 17c12137-9b2b-46bf-86dc-55a84888f88b revision 3, 31 searches at 1 mm/s and 100 commands.

The PC applies the same route checks at Start and Resume. Regenerated paths qualify on the measured built-in EG22 with the commissioned CAD digest and three G2 planar Scan passes at a search feed of 1 mm/s. The sampled source must match the current Refine Job UUID and revision. The historical UUID, revision and counts impose no additional restriction. External targets, SPH25 Scan, G1 and synthetic or unknown target placements remain physically ineligible. Physical acceptance of the regenerated revision 4 route and installed STOP/Resume, failure and recovery acceptance are pending.

Program 2 reads version 1 of `/RoboCrapJobs/scan_data.txt` using REMOUNT_SHARE, READ_FRAME and READ_POS. The header supplies ToolFrame, transfer velocity in m/s, transfer acceleration in m/s² and a count of 6–600 commands. Both rates must be positive and within the controller's CP limits. Each command starts with `kind;touch`. PTP (1) and LIN (2) have one target pose. CIRC (3) has an auxiliary pose followed by its target. Each pose contains XYZABC, status S (0–7) and turn T (0–63). SEARCH (4) and HOME (5) have no pose.

SEARCH numbers start at 1 and increase by one across the whole route. All other commands carry touch 0. Every SEARCH has a LIN retract whose XYZABC and S/T exactly match the preceding LIN or CIRC target. The final retract is followed by a LIN retreat and one terminal HOME.

A planar file begins with PTP and uses only LIN for subsequent transfers, including changes of face. A spherical file contains exactly two passes followed by HOME. Each pass begins with PTP entry, LIN to the first start, SEARCH and LIN retract. Each further touch in that pass uses CIRC to the next start, SEARCH and LIN retract. One LIN retreat ends each pass. The second entry is the only intermediate PTP.

Before the initial HOME, Scan checks the complete route, permits only CR/LF after the declared commands, requires EOF and closes the file successfully. The motion loop executes CIRC through the stored auxiliary pose to the stored target. Controller compilation and installed-cell commissioning of this revision are pending.

PROBE_SEARCH is a global function in RSI_Probe_Calibration.src. Both programs use the same relative RSI context, TouchIndex, input 8, Start-low delay and Stop/Result routing. A clean miss returns 0 after RSI_OFF and allows retraction to the saved search start. An RSI enable/disable failure ends the scan without commanding another move. Physical recovery follows the installed controller procedure.

The first executable instruction clears output 2. Only the normal path sets it after final HOME and WAIT SEC 0. It stays high through CELL return. The PC needs a fresh low during acknowledged execution, subsequent high, HOME, Finished, all ordered AIPos detections and a complete capture. A missed search, early return or an inherited high fails the attempt.

On closure the recorder requests the final RSI capture with the sampled job ID and execution UUID. Only the matching reply seals the attempt after queued touch events. The next Start requires a new sample.

Both Scan routes use the numbered Search profile and qualification specified in the Calibration contract. Sampling installs one validated profile per touch with its inward direction, total travel, feed and initial timing. The PC binds PLC permission to the attempt UUID and resumes only the remaining travel or settle cycles. Each first detection retains its IPOC and preceding commanded phase. Only a complete full-feed interval can contribute to a planar or spherical candidate. Alternative feeds and Sphere Scan remain offline-only.

Leaving AUT EXT fails the scan, revokes corrections and requests final capture. The PC retains the export, profile table and marker until capture closure. A failed scan or startup marker can then be released in either mode on fresh connected PLC feedback with step IDLE, APPL_RUN off, program state neither Running nor Interrupted, connected RSI reporting idle and no pending Start/Resume. Outside AUT EXT, PRO_ACT must also be off. In AUT EXT, recovery accepts either level of PRO_ACT and PGNO_REQ. Normal completion still requires the CELL and scan evidence above.

While the installed table is revoked, Start-high requests receive six zero corrections, Stop 1 and Result 0. Start-low resets the local exchange to idle and leaves permission revoked. An idle report describes the PC exchange. Controller-side termination of RSI motion requires separate controller evidence.

A single PLC SNAPSHOT timeout or matched error keeps the scan session open. Start and Resume are unavailable while PLC I/O is stale. The PC retries SNAPSHOT immediately with a new transaction ID and a 1 s deadline. Valid I/O feedback restores freshness. A second failure without intervening valid I/O disconnects the PLC and fails the scan through the existing disconnect handler.
