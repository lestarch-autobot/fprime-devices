# Blackfly CameraSimulator — component plan

## 0 Scope
- UUT: `blackfly-camsim`, the camera simulator of `Blackfly/CameraSimulator`, SHAs in the manifest. It is test support, not flight software: this package qualifies it as the stand-in for the camera.
- Bench: the LDC box as the system plan sets it up: slot 0 the working, lens-capped camera (serial 01908168, the reference camera), slots 1 to 9 nine simulators. L2-3 restarts the flight software with ten simulators, slots 0 to 9, and no camera.
- Evidence beside the event record: the simulator logs, CameraManager's control trace files and the stored products, read by bench actions (`bench/camsim_bench.py`) into `evidence.jsonl`.
- Out of scope: every requirement the SDD verifies by unit test or inspection only; rates and loads (REQ-CamSim-015, 039, 040), which the unit tests measure and the system plan exercises.

## 1 Entry gates
- The image boots on the LDC box and the marker command returns through the ground system (system plan, L0).
- `bench/reference/start-stop.trace` is the control trace of the reference camera for the procedure of L2-1, recorded on the bench (ledger).
- The simulator's unit tests pass at the manifest SHA.
- The reference camera of slot 0 is in its power-up configuration (power-cycled, or every value a development run changed written back and read back equal to the simulator's); L2-1 checks its image size against the simulator's.
- Image, simulator and dictionary built from the manifest SHAs.

## 2 Test levels
L0 provenance and feasibility · L2 functional. No L3 (the simulator keeps nothing across a restart), no L4 and L5 (its load and fault requirements are unit-tested), no L6 (it refuses nothing CameraManager sends) and no L7 (it has no final state; the stored products of L2-3 are the evidence outside its own reporting path).

## 3 Test entries

Window rule: rows from the **last** `cmdDisp.NoOpStringReceived(id=START)` row that precedes the first `cmdDisp.NoOpStringReceived(id=END)` row following it, through that END row plus the END `CdhCore.cmdDisp.CMD_NO_OP_STRING` command's own `cmdDisp` rows (at most two), inclusive; ordering key `t = epoch·1e6 + fsw`, archive index on ties. Channel rows are those with `t` between the first and last window event. `commands_sent` = commands from the matching START sending (its last sending if re-sent) through the END sending, inclusive.

Standard `complete` block (STD): both markers present; commands_sent == count(event cmdDisp.OpCodeDispatched); Health samples >= 1; event comQueue.QueueOverflow count == 0.
Standard absence block (ABS): event health.HLTH_PING_LATE count == 0; event camera1.ControlTraceDumpFailed count == 0; event camera0.ControlTraceDumpFailed count == 0; event camera0.ControlFailed count == 0; event camera1.ControlFailed count == 0; event camera2.ControlFailed count == 0; event camera3.ControlFailed count == 0; event camera4.ControlFailed count == 0; event camera5.ControlFailed count == 0; event camera6.ControlFailed count == 0; event camera7.ControlFailed count == 0; event camera8.ControlFailed count == 0; event camera9.ControlFailed count == 0.
Packets (named channel sets for `<packet> samples >= n`): Health = cmdDisp.CommandsDispatched.

ID:        L0-1
Title:     Image identity and simulator start
Purpose:   The built image answers with its version strings while nine simulator processes stand in for the cameras of slots 1 to 9.
Covers:    REQ-CamSim-001, REQ-CamSim-026
Setup:     Test setup: Ldc deployment running on the LDC box, remote connection up, capture stopped.
Procedure: MARK(700); action: restart; action: provenance; version.VERSION(ALL); wait: 1 Health sample; action: camsim_provenance; action: camsim_logs; MARK(701).
Window:    Marker(id=700) … Marker(id=701)
Pass rule: named checks declared in the integration test (test_L0_1). metrics: event cameraCoordinator.SlotFaulted count == 0.
Evidence:  Version events equal the describe strings of the checkouts; the program file of each simulator process has the pinned sha256; each simulator log begins with the START line of this restart and holds no problem line (the flight software opens a camera at capture start, so no message is asked for here).
Planted faults:none

ID:        L2-1
Title:     WireComparison
Purpose:   One capture start to stop on a simulator gives the reference camera's control trace; no message rejected.
Covers:    REQ-CamSim-001, REQ-CamSim-002, REQ-CamSim-005, REQ-CamSim-006, REQ-CamSim-007, REQ-CamSim-011, REQ-CamSim-013, REQ-CamSim-014, REQ-CamSim-016, REQ-CamSim-026
Setup:     Test setup: Ldc deployment running on the LDC box, remote connection up, capture stopped.
Procedure: MARK(710); action: restart; cameraCoordinator.SET_ENABLE_MASK(0x002); cameraCoordinator.START_CAPTURE(); wait 5 s; cameraCoordinator.STOP_CAPTURE(); wait 3 s; camera1.DUMP_CONTROL_TRACE(); cameraCoordinator.SET_ENABLE_MASK(0x001); cameraCoordinator.START_CAPTURE(); wait 5 s; cameraCoordinator.STOP_CAPTURE(); wait 3 s; camera0.DUMP_CONTROL_TRACE(); wait: 1 Health sample; action: control_traces; action: camsim_logs; action: camsim_products; MARK(711).
Window:    Marker(id=710) … Marker(id=711)
Pass rule: named checks declared in the integration test (test_L2_1). metrics: event cameraCoordinator.SlotFaulted count == 0; event camera1.CaptureStarted count == 1; event camera1.CaptureStopped count == 1; event camera1.ControlTraceDumped count == 1; event camera0.ControlTraceDumped count == 1; event camera1.ImageTimeout count == 0.
Evidence:  Control trace file of slot 1 (simulator) against bench/reference/start-stop.trace and against the trace file of slot 0 (the reference camera, same boot, same commands); simulator log of slot 1; first and last stored product of slot 1.
Planted faults:simulator_not_captured

ID:        L2-2
Title:     AllParameters
Purpose:   A start with every camera parameter set off its default is fully accepted.
Covers:    REQ-CamSim-001, REQ-CamSim-006, REQ-CamSim-026
Setup:     Test setup: Ldc deployment running on the LDC box, remote connection up, capture stopped.
Procedure: MARK(720); action: restart; camera1.THROUGHPUT_LIMIT_PRM_SET(43000001); camera1.INDICATOR_MODE_PRM_SET(ErrorStatus); camera1.PIXEL_FORMAT_PRM_SET(Mono8); camera1.ADC_BIT_DEPTH_PRM_SET(Bit10); camera1.ISP_ENABLE_PRM_SET(True); camera1.BINNING_HORIZONTAL_MODE_PRM_SET(Average); camera1.BINNING_VERTICAL_MODE_PRM_SET(Average); camera1.BINNING_HORIZONTAL_PRM_SET(2); camera1.BINNING_VERTICAL_PRM_SET(2); camera1.DECIMATION_HORIZONTAL_PRM_SET(2); camera1.DECIMATION_VERTICAL_PRM_SET(2); camera1.WIDTH_PRM_SET(5316); camera1.HEIGHT_PRM_SET(4598); camera1.REVERSE_X_PRM_SET(True); camera1.REVERSE_Y_PRM_SET(True); camera1.TEST_PATTERN_PRM_SET(SensorTestPattern); camera1.EXPOSURE_MODE_PRM_SET(TriggerWidth); camera1.SHUTTER_MODE_PRM_SET(Global); camera1.EXPOSURE_AUTO_PRM_SET(Off); camera1.EXPOSURE_TIME_PRM_SET(998.0); camera1.TRIGGER_MODE_PRM_SET(On); camera1.TRIGGER_SOURCE_PRM_SET(Line0); camera1.TRIGGER_ACTIVATION_PRM_SET(AnyEdge); camera1.TRIGGER_OVERLAP_PRM_SET(ReadOut); camera1.TRIGGER_DELAY_PRM_SET(56.0); camera1.GAIN_AUTO_PRM_SET(Off); camera1.GAIN_PRM_SET(0.0003674682564086914); camera1.BLACK_LEVEL_PRM_SET(5.9604644775390625e-06); camera1.BLACK_LEVEL_CLAMPING_ENABLE_PRM_SET(False); camera1.GAMMA_ENABLE_PRM_SET(False); camera1.GAMMA_PRM_SET(0.8001708984375); camera1.BALANCE_WHITE_AUTO_PRM_SET(Off); camera1.BALANCE_RATIO_RED_PRM_SET(1.0987548828125); camera1.BALANCE_RATIO_BLUE_PRM_SET(1.0); camera1.AUTO_EXPOSURE_TARGET_GREY_VALUE_AUTO_PRM_SET(Continuous); camera1.AUTO_EXPOSURE_TARGET_GREY_VALUE_PRM_SET(1.0); camera1.AUTO_EXPOSURE_LIGHTING_MODE_PRM_SET(Backlight); camera1.AUTO_EXPOSURE_METERING_MODE_PRM_SET(Spot); camera1.AUTO_EXPOSURE_EXPOSURE_TIME_LOWER_LIMIT_PRM_SET(1.0); camera1.AUTO_EXPOSURE_EXPOSURE_TIME_UPPER_LIMIT_PRM_SET(1.0); camera1.AUTO_EXPOSURE_GAIN_LOWER_LIMIT_PRM_SET(1.0); camera1.AUTO_EXPOSURE_GAIN_UPPER_LIMIT_PRM_SET(1.0); camera1.AUTO_EXPOSURE_GREY_VALUE_LOWER_LIMIT_PRM_SET(1.0); camera1.AUTO_EXPOSURE_GREY_VALUE_UPPER_LIMIT_PRM_SET(1.0); camera1.AUTO_EXPOSURE_EV_COMPENSATION_PRM_SET(1.0); camera1.AUTO_EXPOSURE_CONTROL_LOOP_DAMPING_PRM_SET(1.0); camera1.AUTO_EXPOSURE_CONTROL_PRIORITY_PRM_SET(ExposureTime); camera1.AAS_ROI_ENABLE_PRM_SET(True); camera1.AAS_ROI_OFFSET_X_PRM_SET(1); camera1.AAS_ROI_OFFSET_Y_PRM_SET(1); camera1.AAS_ROI_WIDTH_PRM_SET(1); camera1.AAS_ROI_HEIGHT_PRM_SET(1); camera1.BALANCE_WHITE_AUTO_PROFILE_PRM_SET(Outdoor); camera1.BALANCE_WHITE_AUTO_DAMPING_PRM_SET(1.0); camera1.BALANCE_WHITE_AUTO_LOWER_LIMIT_PRM_SET(1.0); camera1.BALANCE_WHITE_AUTO_UPPER_LIMIT_PRM_SET(1.0); camera1.EXPOSURE_ACTIVE_MODE_PRM_SET(AnyPixels); camera1.COLOR_TRANSFORMATION_ENABLE_PRM_SET(True); camera1.RGB_TRANSFORM_LIGHT_SOURCE_PRM_SET(Tungsten2800K); camera1.SATURATION_ENABLE_PRM_SET(True); camera1.SATURATION_PRM_SET(1.0); camera1.SHARPENING_ENABLE_PRM_SET(True); camera1.SHARPENING_AUTO_PRM_SET(True); camera1.SHARPENING_PRM_SET(1.0); camera1.SHARPENING_THRESHOLD_PRM_SET(1.0); camera1.DEFECT_CORRECT_STATIC_ENABLE_PRM_SET(True); camera1.DEFECT_CORRECTION_MODE_PRM_SET(Highlight); camera1.FRAME_RATE_ENABLE_PRM_SET(True); camera1.FRAME_RATE_PRM_SET(1.7566358641270545); cameraCoordinator.SET_ENABLE_MASK(0x002); cameraCoordinator.START_CAPTURE(); wait 8 s; cameraCoordinator.STOP_CAPTURE(); wait 3 s; wait: 1 Health sample; action: camsim_logs; MARK(721).
Window:    Marker(id=720) … Marker(id=721)
Pass rule: named checks declared in the integration test (test_L2_2). metrics: event camera1.ParameterRefused count == 0; event camera1.ParameterLocked count == 0; event camera1.CaptureStarted count == 1; event camera1.ImageTimeout count == 1; event cameraCoordinator.SlotFaulted count == 1.
Evidence:  Events: no value refused, none left unwritten (locked or unavailable), capture started. Simulator log of slot 1: every message accepted, AcquisitionStart answered with success, no frame begun. Expected fault: the values turn the trigger mode on with a line source and the test gives no trigger, so no frame is sent and the flight software reports one image timeout and one slot fault within the wait of 8 s.
Planted faults:parameters_not_started

ID:        L2-3
Title:     ImageContent
Purpose:   Ten instances' stored images differ pairwise and show slot, index and capture time.
Covers:    REQ-CamSim-001, REQ-CamSim-003, REQ-CamSim-004, REQ-CamSim-020, REQ-CamSim-021, REQ-CamSim-023, REQ-CamSim-026
Setup:     Test setup: Ldc deployment running on the LDC box, remote connection up, capture stopped.
Procedure: MARK(730); action: restart_ten_simulators; cameraCoordinator.SET_ENABLE_MASK(0x3FF); cameraCoordinator.START_CAPTURE(); wait 5 s; cameraCoordinator.STOP_CAPTURE(); wait 3 s; wait: 1 Health sample; action: camsim_products; action: camsim_logs; MARK(731).
Window:    Marker(id=730) … Marker(id=731)
Pass rule: named checks declared in the integration test (test_L2_3). metrics: event cameraCoordinator.SlotFaulted count == 0; event cameraCoordinator.CaptureStarted count == 1.
Evidence:  First and last stored RAW product of each slot of the capture: header fields, stamp read from the pixels, and the share of differing pixels of each of the 45 pairs of first pictures; ten simulator logs.
Planted faults:slot_nine_disabled

## 4 Traceability
| REQ | Tests | Note |
|---|---|---|
| REQ-CamSim-001 | L0-1, L2-1, L2-2, L2-3 |  |
| REQ-CamSim-002 | L2-1 | One system test: the comparison needs the reference camera; `TraceReplay` (unit) replays the recorded trace. |
| REQ-CamSim-003 | L2-3 + unit test | One system test: the SDD's test table gives this requirement one integration test; the unit tests named in the SDD cover its cases. |
| REQ-CamSim-004 | L2-3 + unit test | One system test: the SDD's test table gives this requirement one integration test; the unit tests named in the SDD cover its cases. |
| REQ-CamSim-005 | L2-1 + unit test | One system test: the SDD's test table gives this requirement one integration test; the unit tests named in the SDD cover its cases. |
| REQ-CamSim-006 | L2-1, L2-2 + unit test |  |
| REQ-CamSim-007 | L2-1 + unit test | One system test: the SDD's test table gives this requirement one integration test; the unit tests named in the SDD cover its cases. |
| REQ-CamSim-011 | L2-1 + unit test | One system test: the SDD's test table gives this requirement one integration test; the unit tests named in the SDD cover its cases. |
| REQ-CamSim-013 | L2-1 + unit test | One system test: the SDD's test table gives this requirement one integration test; the unit tests named in the SDD cover its cases. |
| REQ-CamSim-014 | L2-1 + unit test | One system test: the SDD's test table gives this requirement one integration test; the unit tests named in the SDD cover its cases. |
| REQ-CamSim-016 | L2-1 + unit test | One system test: the SDD's test table gives this requirement one integration test; the unit tests named in the SDD cover its cases. |
| REQ-CamSim-020 | L2-3 + unit test | One system test: the SDD's test table gives this requirement one integration test; the unit tests named in the SDD cover its cases. |
| REQ-CamSim-021 | L2-3 + unit test | One system test: the SDD's test table gives this requirement one integration test; the unit tests named in the SDD cover its cases. |
| REQ-CamSim-023 | L2-3 + unit test | One system test: the SDD's test table gives this requirement one integration test; the unit tests named in the SDD cover its cases. |
| REQ-CamSim-026 | L0-1, L2-1, L2-2, L2-3 + unit test |  |

## 5 Metrics
- L0-1: event cameraCoordinator.SlotFaulted count == 0
- L2-1: event cameraCoordinator.SlotFaulted count == 0; event camera1.CaptureStarted count == 1; event camera1.CaptureStopped count == 1; event camera1.ControlTraceDumped count == 1; event camera0.ControlTraceDumped count == 1; event camera1.ImageTimeout count == 0
- L2-2: event camera1.ParameterRefused count == 0; event camera1.ParameterLocked count == 0; event camera1.CaptureStarted count == 1; event camera1.ImageTimeout count == 1; event cameraCoordinator.SlotFaulted count == 1
- L2-3: event cameraCoordinator.SlotFaulted count == 0; event cameraCoordinator.CaptureStarted count == 1

## 6 Fault menu
Generated from `tests/planted_faults.py` planted fault declarations (`fth planted-faults-menu`): parameters_not_started (stimulus; L2-2); simulator_not_captured (stimulus; L2-1); slot_nine_disabled (uut-state; L2-3).

## 7 Not covered
- Requirements verified by unit test or inspection only in the SDD (REQ-CamSim-008 to 010, 012, 015, 017 to 019, 022, 024, 025, 027 to 042).
- The stream side of the comparison: frames of the simulator are checked through its log and the stored products, not against the reference camera's frames.

## 8 Decision log
1. designer — the three tests are the SDD's integration tests WireComparison, AllParameters and ImageContent, run on the project's bench through `fth`; marker, restart action and ground system are those of the system plan.
2. release lane — WireComparison compares the simulator of slot 1 with the committed trace of the reference camera and, in the same boot, with the reference camera itself in slot 0 driven by the same commands.
3. release lane — a control trace is compared in command, address, length, status, GenCP status and pending count of every exchange; the waited time is a measured time and is not compared.
4. release lane — every test begins with a restart, so no test depends on the parameters, enable mask or simulator state another left; tests run in any order.
5. release lane — the named checks a test function declares beside the metrics are listed, with the source of each, in the rationale lines of its entry.
