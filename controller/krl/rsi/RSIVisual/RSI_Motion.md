# Validate and export RSI_Motion in RSI Visual 3.3

**Current status: incomplete source pair.** Codex prepared the partial `RSI_Motion.rsi` (model) and `RSI_Motion.rsi.diagram` (layout) using the Calibration export as the base. Both files include Operation on ETHERNET1.In5, the two additional OR objects and the constant-zero SOURCE. The five object types EQUAL, GREATER, AND, NOT and SIGNALSWITCH still need verified 3.3 definitions. The local contact and invalid-operation stop branches and all six POSCORR1 inputs are disconnected. At the workplace, complete both files in RSI Visual 3.3 using the installed object definitions, then validate and export the graph.

## Source and signal mapping

The reference pair is under `controller/krl/rsi/calibration/RSIVisual/`. The authoritative network configuration is `controller/rsi_config/RSI_EthernetConfig.xml`. ETHERNET1 refers to it by basename, with Timeout 10, Flag −1 and Precision 6. DIGIN1 reads one bit at digital input 8. POSCORR1 uses World with X/Y/Z limits −1000 to +1000 mm and MaxRotAngle 3600°. POSCORRMON1 retains MaxTrans 1000 mm and MaxRotAngle 3600°.

| ETHERNET1 input | Source | Controller request |
|---|---|---|
| In1 | SEN_PINT index 1 | Start, BOOL |
| In2 | SEN_PINT index 2 | Result echo, LONG |
| In3 | SEN_PINT index 3 | TouchIndex, LONG |
| In4 | DIGIN1, unchanged raw input | Touch, BOOL |
| In5 | SEN_PINT index 4 | Operation, LONG |

The authoritative Ethernet XML already declares Operation as SEND index 5. It retains actual pose, actual axes, motor currents and Delay as INTERNAL fields, the automatically generated IPOC, sensor type ImFree, two-way UDP and PC endpoint 172.31.1.47:5555.

## Required wiring for source completion and operator review

1. Compare Operation (SEN_PINT4.Out1) with 1, 2 and 3 using three EQUAL objects in constant-comparison mode. Join the first two outputs at OR2 to identify a probe operation. The third identifies Chamfer.
2. Compare TouchIndex (SEN_PINT3.Out1) with 0 using GREATER for a positive Search number and EQUAL for stream zero. AND the positive-index output with OR2.Out1. AND the zero-index output with the Chamfer comparison. Join the two AND outputs at OR3. OR3.Out1 means the operation and index agree.
3. AND raw DIGIN1.Out1 with OR2.Out1 for the local probe stop at OR1.In2. Keep DIGIN1.Out1 connected directly to ETHERNET1.In4 for raw Touch. Keep ETHERNET1.Out7 connected directly to OR1.In1 for unconditional PC Stop.
4. Compare Start (SEN_PINT1.Out1) with 1 using EQUAL. AND this result with NOT OR3.Out1 and connect it to OR1.In3. OR1.Out1 drives STOP1.In1 in ExitMoveCorr mode, Channel 0. ETHERNET1.Out8 supplies Result to MAP2SEN_PINT1, Index 2.
5. AND the Start comparison with OR3.Out1 to control six SIGNALSWITCH objects. At each switch, control false must select SOURCE1.Out1 (constant zero), and control true must select the corresponding ETHERNET1 output. Connect the six switch outputs to POSCORR1.CorrX, CorrY, CorrZ, CorrA, CorrB and CorrC in Ethernet channel order 1–6. The 3.3 manual describes signal selection but omits numbered port polarity. Check the selected inputs in the workplace 3.3 object definition before connecting them.

| Start high, PC Stop low | Local contact stop | Six correction channels |
|---|---|---|
| Operation 1 or 2, positive index | Input 8 | Pass corresponding PC increments |
| Operation 3, index 0 | Off; raw input 8 still sent | Pass corresponding PC increments; M3 PC keeps machining closed |
| Operation 0, any other operation, or wrong index for the operation | Invalid combination requests exit | All zero |

In the completed graph, Start low must select zero on all six channels. With PC Stop high, OR1 is high regardless of mode, contact or Start. The manual defines STOP as a rising-edge action. A level already high supplies no second edge. KRL checks the expected operation and index before activation, and the graph keeps invalid corrections at zero independently of that edge. The PC rejects a mode that disagrees with the selected attempt even when the graph recognizes the mode number.

## Workplace procedure

1. On the offline workplace PC, keep the partial source pair together. In RSI Visual 3.3 choose **File > Open > File…** and select `RSI_Motion.rsi` in this directory. Complete the wiring above and its layout.
2. Validate the graph against the two tables above. Inspect the constant values, the comparison tolerance and hysteresis for integer inputs, the switch control polarity on all six axes, both stop branches and the independent PC Stop input. Check World, correction limits, Precision and ExitMoveCorr against the settings above. Correct discrepancies before export.
3. Choose **File > Save RSI_Motion.rsi**. RSI Visual writes the matching `RSI_Motion.rsi.xml` for the controller. Reopen the saved model and compare the generated XML with the diagram: five Ethernet inputs, raw Touch, six gated corrections in X/Y/Z/A/B/C order, Stop through OR1 to STOP1, and Result to sensor integer 2.
4. Supply the model, diagram and runtime XML from that save together for review with `controller/rsi_config/RSI_EthernetConfig.xml`. Its RECEIVE indices 1–6 use HOLDON 0 so a late reply resets the increments. Indices 7–8 use HOLDON 1 to retain Stop and Result. Controller transfer to `C:\KRC\Roboter\Config\User\Common\SensorInterface`, KRL compilation and installed qualification are separate steps. Installed checks include exclusive use of sensor integer 4, local stop, Result echo, wire precision, packet size and 4 ms timing.

## Manual basis

KUKA.RobotSensorInterface 3.3, KSS 8.3/8.4, issued 17 June 2016, V4. Sections 6.1.2 and 6.1.4–7 (pp. 34–35) describe wiring, properties, opening and the three-file save. Sections 11.2.1–2, 11.2.4, 11.2.6 and 11.2.9–10 (pp. 73–77) define the monitoring, input, comparison, logic, signal selection and stop objects. Section 7.4 (pp. 47–50) defines Ethernet direction, consecutive indices and HOLDON. The 3.3 manual lists the block functions. For SOURCE1, the public RSI model supplies type ID 45, Out1 and the four typed parameter entries, and the accompanying object reference identifies the Const setting. [Source model](https://github.com/otherworld-dev/rsi-pi/blob/dev/src/RSIPI/contexts/RSIPI_Basic.rsi) and [object reference](https://rsipi.otherworld.dev/rsi-objects/#8-signal-processing).

Sections 7.1.2, 7.1.4–6, 7.1.9 and 7.2.2 (pp. 39–45) define the KRL lifecycle. RESET deletes existing signal processing and its objects. CREATE takes the model name with the `.rsi` extension and enables the new container by default. ON starts processing across the created containers; RELATIVE accumulates increments, and the default IPO_FAST period is 4 ms. MOVECORR has no return value. OFF returns a processing status and a subsequent ON restarts the context. KRL uses a single created context per program and starts/stops processing for each probe Search. Probe Check continues to load its own model.
