# RSI_Probe_Check test run: controller/PC contract

A hard-coded RSI LIN for testing the WP-500 stop: from HOME and a PTP to `TestStart`, the PC streams a constant
+0.004 mm per 4 ms cycle along WORLD X (1 mm/s) for 100 mm, followed by 50 zero cycles. The
historical context stops on `$IN[8]` or PC Stop. After `RSI_MOVECORR()` returns, KRL clears Start. If `RSI_OFF()` succeeds, KRL commands `PTP XHOME` directly, without a separate retract or Result check. Reset, create, already-active input 8, enable or disable failure returns before that final PTP. Until 2026-11-11 the
program, its context and this contract were named `RSI_Probe_Lin` (folder `WP-500_test/`); the
application retains the **RSI test LIN** button, `prepareTestLin` and the `test_lin_` job ID prefix.

The repository stores the SRC/DAT in `controller/krl/R1/Program/RSI/` and the Ethernet
configuration in `controller/rsi_config/`.
- `RSI_Probe_Check.src` and `RSI_Probe_Check.dat` (module `RSI_Probe_Check`).
- `RSI_CREATE("RSI_Probe_Check.rsi")` requires a separate legacy context. Its model, runtime XML and diagram are absent from this repository. The installed ProbeMotion and ChamferMotion contexts are for numbered jobs.
- `RSI_EthernetConfig.xml` defines five inputs. For Test LIN the PC permits missing TouchIndex, Touch and Operation. When present they must read `not linked:3`, `not linked:4` and `not linked:5`, respectively (`src/devices/rsi/rsidevice.cpp`).

On the Network page, **RSI test LIN** calls `SceneMachiningPreparation::prepareTestLin`, clears
the previous corrections and exported jobs, and installs the test increments in `RsiDevice`.
Preparation arms the recorder with the test inputs. A matching capture produces
`records/yyyy-MM-dd_HH-mm-ss_test-lin/` with `rsi.csv`, `rsi_timing.csv`, `session.json` and,
when PLC rows exist, `plc.csv`. The test uses no sampled plan or shared KRL job file.
An exchange ending before the controller echoes completion gets `_failed`.
See the [record format](../code_context/RECORDS_FORMAT.md).

## Frames and motion

KRL: `$BASE=$NULLFRAME`, `$TOOL=TOOL_DATA[5]` (WP-500, X −0.048, Y −0.097, Z 127 mm, A=B=C=0),
`$IPO_MODE=#BASE`. HOME (A1…A6 = 0, −90, 90, 0, 0, 0 deg) has A5 = 0, a wrist singularity in which
A4 and A6 are collinear; the first run, which started the RSI motion there, stopped with an
excessive motor current error. The program therefore moves PTP from HOME to `TestStart`
(A1…A6 = 0, −90, 90, 0, 35, 0 deg, in the DAT). There the TCP is at about X 979.6, Y −0.1,
Z 961.3 mm with the stylus pointing forward and 35° downward; the motion moves it to
X ≈ 1079.6 mm, where A5 is about 35.7° (scratch model estimate, not controller values).
The constant speed has no ramp. Numbered Calibration searches use a separate acceleration-limited profile.

## Historical RSI Visual context

The 2026-11-11 report describes DIGIN1 on input 8 and OR1 combining contact with Ethernet Stop at STOP1 (ExitMoveCorr). The reported capture used Precision 6. Current connections, edge behavior, correction limits and compatibility with the five-input Ethernet configuration cannot be checked without the legacy export.

## Touch signal

`$IN[8]` is TRUE while the WP-500 is deflected: the PLC copies X2.0 to Y1.7, which is wired to
EL1809 input 8 (`docs/code_context/ARCHITECTURE.md`, "Additional hardware and Delta I/O wiring"). Datasheet
delays and PLC scan time give a historical estimate of 15 ms, or 0.015 mm of travel at 1 mm/s.
This estimate excludes braking and does not establish total stopping distance.

## Historical controller results

- The operator reported a stop on `$IN[8]` on 2026-11-11 and earlier verification of `$IN[11]` before 2026-11-06.
- The run with the extended `RSI_EthernetConfig.xml` and Precision 6 (capture
  `rsi_packets_test_lin_20261111_115130_773.csv`): 6759 packets, every one answered, Delay 0;
  AIPos and RIst with six decimals; 6757 increments of +0.004 mm, after which RSI_MOVECORR ended
  without a PC Stop, consistent with the stop on `$IN[8]`; RIst X advanced 26.94 mm.
- The renamed program `RSI_Probe_Check` (module, DAT and context `RSI_Probe_Check.rsi`) compiles and
  runs on the controller (user, 2026-11-11).

## Not yet verified on the controller

- Braking distance after ExitMoveCorr at 1 mm/s.
- That the POSCORR1 limits accept the 100 mm X correction.
