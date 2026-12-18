# Blackfly CameraManager — component plan

## 0 Scope
- UUT: `Blackfly.CameraManager`, SHAs in the manifest, as the twelve camera instances of the Ldc deployment, on its 10 Hz capture rate group.
- Bench: the LDC box as the system plan sets it up: slot 0 the working, lens-capped camera (serial 01908168) over USB3, slots 1 to 11 CameraSimulator processes over local sockets. L2-21 restarts the bench without the simulators of slots 10 and 11, L5-9 with no simulator and the USB port of slot 0's camera unbound (the project's bench actions `restart_no_camera_10_11` and `restart_no_camera_all`). Fault bench (L5-1 only): slot 1 on the broken camera.
- Flight-like limits: those of the system plan (4 GB scope, all threads capped at 1.9 GHz).
- Out of scope: every requirement the SDD verifies by unit test, component test (CM-1 to CM-3) or inspection only.

## 1 Entry gates
- The image boots on the LDC box and the marker command returns through the ground system (system plan, L0).
- The component's unit tests pass at the manifest SHA.
- Image, simulator and dictionary built from the manifest SHAs.

## 2 Test levels
L0 provenance and feasibility · L2 functional · L3 persistence and reboot · L5 fault paths · L7 final state. No L4 (load is L2-3 and the system plan's) and no L6 of its own (a refused command is the command dispatcher's; refused parameter values are unit-tested).

## 3 Test entries

Window rule: rows from the **last** `cmdDisp.NoOpStringReceived(id=START)` row that precedes the first `cmdDisp.NoOpStringReceived(id=END)` row following it, through that END row plus the END `CdhCore.cmdDisp.CMD_NO_OP_STRING` command's own `cmdDisp` rows (at most two), inclusive; ordering key `t = epoch·1e6 + fsw`, archive index on ties. Channel rows are those with `t` between the first and last window event. `commands_sent` = commands from the matching START sending (its last sending if re-sent) through the END sending, inclusive.

Standard `complete` block (STD): both markers present; commands_sent == count(event cmdDisp.OpCodeDispatched); Health samples >= 2; event comQueue.QueueOverflow count == 0.
Standard absence block (ABS): event health.HLTH_PING_LATE count == 0; event health.HLTH_PING_WRONG_KEY count == 0.
Packets (named channel sets for `<packet> samples >= n`): Health = cmdDisp.CommandsDispatched, imageCatalog.ProductCount, imageCatalog.FreeBytes.

ID:        L0-1
Title:     Image identity and command round trip
Purpose:   The built image runs and exchanges commands, events and telemetry packets over TCP, each decoded with the dictionary.
Covers:    —
Setup:     Normal bench: slot 0 capped camera 01908168, slots 1-11 simulators; capture stopped. The test sets every parameter it relies on and restores what it saved.
Procedure: MARK(100); action: provenance; bracket (2 Health samples); version.VERSION(ALL); wait 12 s; bracket (2 Health samples); action: ground_packets; MARK(101).
Window:    Marker(id=100) … Marker(id=101)
Pass rule: named checks declared in the integration test (test_L0_1).
Evidence:  Requires: STD; ground packet rows: no gap in the per-APID sequence counts since the test began. Checks: version events == manifest describe strings; provenance row: Linux x86_64; every packet id received is in the packet list; ground decode errors == 0; event cmdDisp.OpCodeError count == 0; ABS.
Planted faults:none

ID:        L0-2
Title:     Deployment provenance
Purpose:   The deployment loads only libusb 1.0 and the C and C++ standard libraries and stores products under its startup directory.
Covers:    REQ-CamMgr-022
Setup:     Normal bench: slot 0 capped camera 01908168, slots 1-11 simulators; capture stopped. The test sets every parameter it relies on and restores what it saved.
Procedure: MARK(110); action: provenance; cameraCoordinator.SET_ENABLE_MASK(0x004); cameraCoordinator.START_CAPTURE(); wait 5 s; cameraCoordinator.STOP_CAPTURE(); action: products; MARK(111).
Window:    Marker(id=110) … Marker(id=111)
Pass rule: named checks declared in the integration test (test_L0_2).
Evidence:  Requires: STD. Checks: provenance row: Linux x86_64; provenance row: NEEDED entries of the binary (readelf -d) are a subset of libusb-1.0, libstdc++, libgcc_s, libm, libc; provenance row: every library in /proc/<pid>/maps is one of those, the loader, the vdso, or in the ldd closure of libusb-1.0; every new product file is under the startup directory; event cmdDisp.OpCodeError count == 0; ABS.
Planted faults:none

ID:        L2-1
Title:     Twelve-slot capture
Purpose:   With all twelve slots enabled by mask, one capture sequence stores RAW products from every slot, each at its commanded frame rate (slots 10 and 11 at 1.1 images/s, the others at 1) within 5 percent, and stops on command.
Covers:    REQ-CamMgr-001, REQ-CamMgr-012, REQ-CamMgr-013, REQ-CamMgr-016, REQ-CamMgr-022, REQ-CamMgr-043, REQ-CamMgr-051
Setup:     Normal bench: slot 0 capped camera 01908168, slots 1-11 simulators; capture stopped. The test sets every parameter it relies on and restores what it saved.
Procedure: MARK(120); camera0.FRAME_RATE_PRM_SET(1.0); camera1.FRAME_RATE_PRM_SET(1.0); camera2.FRAME_RATE_PRM_SET(1.0); camera3.FRAME_RATE_PRM_SET(1.0); camera4.FRAME_RATE_PRM_SET(1.0); camera5.FRAME_RATE_PRM_SET(1.0); camera6.FRAME_RATE_PRM_SET(1.0); camera7.FRAME_RATE_PRM_SET(1.0); camera8.FRAME_RATE_PRM_SET(1.0); camera9.FRAME_RATE_PRM_SET(1.0); camera10.FRAME_RATE_PRM_SET(1.1); camera11.FRAME_RATE_PRM_SET(1.1); cameraCoordinator.SET_ENABLE_MASK(0xFFF); cameraCoordinator.START_CAPTURE(); wait 62 s; cameraCoordinator.STOP_CAPTURE(); bracket (2 Health samples); action: products; action: ground_packets; action: memory_peak; camera0.FRAME_RATE_PRM_SET(1.0); camera1.FRAME_RATE_PRM_SET(1.0); camera2.FRAME_RATE_PRM_SET(1.0); camera3.FRAME_RATE_PRM_SET(1.0); camera4.FRAME_RATE_PRM_SET(1.0); camera5.FRAME_RATE_PRM_SET(1.0); camera6.FRAME_RATE_PRM_SET(1.0); camera7.FRAME_RATE_PRM_SET(1.0); camera8.FRAME_RATE_PRM_SET(1.0); camera9.FRAME_RATE_PRM_SET(1.0); camera10.FRAME_RATE_PRM_SET(1.0); camera11.FRAME_RATE_PRM_SET(1.0); MARK(121).
Window:    Marker(id=120) … Marker(id=121)
Pass rule: named checks declared in the integration test (test_L2_1). metrics: t(event cameraCoordinator.CaptureStopped) - t(cameraCoordinator.STOP_CAPTURE sent) <= 2 s.
Evidence:  Requires: STD; ground packet rows: no gap in the per-APID sequence counts since the test began. Checks: product files stored by slots == 12; last(cameraCoordinator.EnabledMask) == 0xFFF; event cameraCoordinator.CaptureStarted count == 1; cameraCoordinator.SlotStates: twelve slots CAPTURING before the stop and IDLE after it; per slot: mean capture interval within 5 percent of 1/rate; per slot: image indexes 0..n-1 with no gap; per slot: newest capture time <= t(STOP_CAPTURE dispatched) + 2 s; event cameraCoordinator.StopTimeout count == 0; event cameraCoordinator.CaptureStopped reason == ALL_REPORTED; every packet id of the packet list received, and no other id; provenance row: VmHWM of the flight software process <= 4000000000 bytes and oom_kill of its control group == 0, in every boot since the bench started; t(event cameraCoordinator.CaptureStopped) - t(cameraCoordinator.STOP_CAPTURE sent) <= 2 s; event cmdDisp.OpCodeError count == 0; ABS.
Planted faults:mask_one_short

ID:        L2-2
Title:     Independent rates on two slots
Purpose:   Two slots enabled one by one store images at their own frame rates within 5 percent over 60 s.
Covers:    REQ-CamMgr-006, REQ-CamMgr-034
Setup:     Normal bench: slot 0 capped camera 01908168, slots 1-11 simulators; capture stopped. The test sets every parameter it relies on and restores what it saved.
Procedure: MARK(130); cameraCoordinator.SET_ENABLE_MASK(0x000); cameraCoordinator.ENABLE_SLOT(0, True); cameraCoordinator.ENABLE_SLOT(3, True); camera0.FRAME_RATE_PRM_SET(2.0); camera3.FRAME_RATE_PRM_SET(5.0); cameraCoordinator.START_CAPTURE(); wait 62 s; cameraCoordinator.STOP_CAPTURE(); action: products; camera0.FRAME_RATE_PRM_SET(1.0); camera3.FRAME_RATE_PRM_SET(1.0); MARK(131).
Window:    Marker(id=130) … Marker(id=131)
Pass rule: named checks declared in the integration test (test_L2_2). metrics: t(event cameraCoordinator.CaptureStopped) - t(cameraCoordinator.STOP_CAPTURE sent) <= 2 s.
Evidence:  Requires: STD. Checks: last(cameraCoordinator.EnabledMask) == 0x009; product files stored by slots == 2 (slots 0 and 3); per slot: mean capture interval within 5 percent of 1/rate; per slot: newest capture time <= t(STOP_CAPTURE dispatched) + 2 s; event cameraCoordinator.StopTimeout count == 0; event cameraCoordinator.CaptureStopped reason == ALL_REPORTED; cameraCoordinator.SlotStates: slots 0 and 3 IDLE after the stop; t(event cameraCoordinator.CaptureStopped) - t(cameraCoordinator.STOP_CAPTURE sent) <= 2 s; event cmdDisp.OpCodeError count == 0; ABS.
Planted faults:rate_four

ID:        L2-3
Title:     Full rate on the USB3 slot
Purpose:   With its frame-rate parameter at 15, the USB3 slot stores every full-resolution BayerRG8 image for 60 s.
Covers:    REQ-CamMgr-001, REQ-CamMgr-034
Setup:     Normal bench: slot 0 capped camera 01908168, slots 1-11 simulators; capture stopped. The test sets every parameter it relies on and restores what it saved.
Procedure: MARK(140); cameraCoordinator.SET_ENABLE_MASK(0x001); camera0.FRAME_RATE_PRM_SET(15.0); cameraCoordinator.START_CAPTURE(); wait 62 s; cameraCoordinator.STOP_CAPTURE(); action: products; camera0.FRAME_RATE_PRM_SET(1.0); MARK(141).
Window:    Marker(id=140) … Marker(id=141)
Pass rule: named checks declared in the integration test (test_L2_3).
Evidence:  Requires: STD. Checks: slot 0 products in the first 60 s >= 900; per slot: mean capture interval within 5 percent of 1/rate; slot 0 camera block ids continuous; delta(camera0.ImagesDropped) == 0; every slot 0 product is 5320 x 4600 BayerRG8; event cmdDisp.OpCodeError count == 0; ABS.
Planted faults:rate_fourteen

ID:        L2-6
Title:     Camera parameters by command
Purpose:   A camera parameter set by command is reported back by the camera after the next capture start.
Covers:    REQ-CamMgr-006, REQ-CamMgr-008
Setup:     Normal bench: slot 0 capped camera 01908168, slots 1-11 simulators; capture stopped. The test sets every parameter it relies on and restores what it saved.
Procedure: MARK(150); camera0.EXPOSURE_TIME_PRM_SET(20000.0); camera4.EXPOSURE_TIME_PRM_SET(20000.0); camera0.GAIN_PRM_SET(6.0); camera4.GAIN_PRM_SET(6.0); cameraCoordinator.SET_ENABLE_MASK(0x011); cameraCoordinator.START_CAPTURE(); wait 5 s; cameraCoordinator.STOP_CAPTURE(); action: products; bracket (2 Health samples); camera4.EXPOSURE_TIME_PRM_SET(1000.0); camera0.GAIN_PRM_SET(0.0); camera0.EXPOSURE_TIME_PRM_SET(1000.0); camera4.GAIN_PRM_SET(0.0); MARK(151).
Window:    Marker(id=150) … Marker(id=151)
Pass rule: named checks declared in the integration test (test_L2_6).
Evidence:  Requires: STD. Checks: last(camera0.ExposureTime) within 1 percent of 20000.0; last(camera4.Gain) within 0.1 of 6.0; cameraCoordinator.SlotStates: slots 0 and 4 CAPTURING, all others DISABLED; event cmdDisp.OpCodeError count == 0; ABS.
Planted faults:gain_three

ID:        L2-19
Title:     Stop of selected slots
Purpose:   A stop of selected slots ends capture on those slots within 2 s while the other slots keep their rates and indexes.
Covers:    REQ-CamMgr-013, REQ-CamMgr-016, REQ-CamMgr-043
Setup:     Normal bench: slot 0 capped camera 01908168, slots 1-11 simulators; capture stopped. The test sets every parameter it relies on and restores what it saved.
Procedure: MARK(430); camera0.FRAME_RATE_PRM_SET(1.0); camera1.FRAME_RATE_PRM_SET(1.0); camera2.FRAME_RATE_PRM_SET(1.0); camera3.FRAME_RATE_PRM_SET(1.0); camera4.FRAME_RATE_PRM_SET(1.0); camera5.FRAME_RATE_PRM_SET(1.0); camera6.FRAME_RATE_PRM_SET(1.0); camera7.FRAME_RATE_PRM_SET(1.0); camera8.FRAME_RATE_PRM_SET(1.0); camera9.FRAME_RATE_PRM_SET(1.0); camera10.FRAME_RATE_PRM_SET(1.0); camera11.FRAME_RATE_PRM_SET(1.0); cameraCoordinator.SET_ENABLE_MASK(0xFFF); cameraCoordinator.START_CAPTURE(); wait 10 s; cameraCoordinator.STOP_SLOTS(0x00A); wait 62 s; cameraCoordinator.STOP_CAPTURE(); action: products; MARK(431).
Window:    Marker(id=430) … Marker(id=431)
Pass rule: named checks declared in the integration test (test_L2_19). metrics: t(event cameraCoordinator.CaptureStopped) - t(cameraCoordinator.STOP_CAPTURE sent) <= 2 s.
Evidence:  Requires: STD. Checks: slots 1 and 3: newest capture time <= t(STOP_SLOTS dispatched) + 2 s; cameraCoordinator.SlotStates: slots 1 and 3 IDLE within 2 s of STOP_SLOTS, the other ten CAPTURING until STOP_CAPTURE; each other slot: mean capture interval over the 60 s after STOP_SLOTS within 5 percent of 1/rate; each other slot: image indexes 0..n-1 with no gap; event cameraCoordinator.CaptureStarted count == 1; t(event cameraCoordinator.CaptureStopped) - t(cameraCoordinator.STOP_CAPTURE sent) <= 2 s; event cmdDisp.OpCodeError count == 0; ABS.
Planted faults:stop_one_slot_only

ID:        L2-21
Title:     Twelve slots enabled, ten cameras
Purpose:   With no camera on slots 10 and 11 the system starts, the two slots become faulted at capture start and the ten others keep their rates and indexes.
Covers:    REQ-CamMgr-016, REQ-CamMgr-020, REQ-CamMgr-046, REQ-CamMgr-050
Setup:     Normal bench restarted by the test without the simulators of slots 10 and 11; window W2 restores the normal bench.
Procedure: MARK(450); action: restart_no_camera_10_11; version.VERSION(ALL); camera0.FRAME_RATE_PRM_SET(1.0); camera1.FRAME_RATE_PRM_SET(1.0); camera2.FRAME_RATE_PRM_SET(1.0); camera3.FRAME_RATE_PRM_SET(1.0); camera4.FRAME_RATE_PRM_SET(1.0); camera5.FRAME_RATE_PRM_SET(1.0); camera6.FRAME_RATE_PRM_SET(1.0); camera7.FRAME_RATE_PRM_SET(1.0); camera8.FRAME_RATE_PRM_SET(1.0); camera9.FRAME_RATE_PRM_SET(1.0); camera10.FRAME_RATE_PRM_SET(1.0); camera11.FRAME_RATE_PRM_SET(1.0); cameraCoordinator.SET_ENABLE_MASK(0xFFF); bracket (2 Health samples); cameraCoordinator.START_CAPTURE(); wait 62 s; cameraCoordinator.STOP_CAPTURE(); action: products; MARK(451); action: restart; MARK(452).
Window:    W1 = Marker(id=450) … Marker(id=451) (reset window); W2 = Marker(id=451) … Marker(id=452) (reset window)
Pass rule: named checks declared in the integration test (test_L2_21).
Evidence:  Requires: STD. Checks: W1: version.VERSION completed; W1: event camera10.CameraOpenFailed count == 1 and event camera11.CameraOpenFailed count == 1; W1: event cameraCoordinator.SlotFaulted count == 2, slots 10 and 11, severity WARNING_HI; W1: cameraCoordinator.SlotStates: slots 10 and 11 FAULTED, slots 0 to 9 CAPTURING before the stop; W1: product files stored by slots == 10; W1: per slot: mean capture interval within 5 percent of 1/rate; W1: per slot: image indexes 0..n-1 with no gap; W1: cameraCoordinator.SlotStates before START_CAPTURE: twelve slots IDLE; W1: events camera0.CameraOpenFailed to camera11.CameraOpenFailed count == 0 before START_CAPTURE dispatched; W1: event camera10.CameraOpenFailed and event camera11.CameraOpenFailed severity WARNING_HI; W1: last(camera10.State) == FAULTED and last(camera11.State) == FAULTED; W1: event camera10.CaptureStarted count == 0 and event camera11.CaptureStarted count == 0; each restart window: the flight software booted once in this window; each other window without a check of its own: no command of this window answered with an error; event cmdDisp.OpCodeError count == 0; ABS.
Planted faults:unfitted_not_enabled

ID:        L3-1
Title:     Parameters across reboot
Purpose:   Saved camera parameters and the saved enabled-slot set are restored after reboot, with time tags back in boot time.
Covers:    REQ-CamMgr-006, REQ-CamMgr-008
Setup:     Normal bench: slot 0 capped camera 01908168, slots 1-11 simulators; capture stopped. The test sets every parameter it relies on and restores what it saved.
Procedure: MARK(240); camera5.GAIN_PRM_SET(3.0); camera5.GAIN_PRM_SAVE(); cameraCoordinator.SET_ENABLE_MASK(0x120); cameraCoordinator.ENABLED_MASK_PRM_SAVE(); prmDb.PRM_SAVE_FILE(); action: ground_time; timeSync.TIME_SYNC($now_s, $now_us); cmdDisp.CMD_NO_OP(); MARK(241); action: restart; MARK(242); bracket (2 Health samples); cameraCoordinator.START_CAPTURE(); wait 5 s; cameraCoordinator.STOP_CAPTURE(); bracket (2 Health samples); camera5.GAIN_PRM_SET(0.0); camera5.GAIN_PRM_SAVE(); cameraCoordinator.SET_ENABLE_MASK(0x000); cameraCoordinator.ENABLED_MASK_PRM_SAVE(); prmDb.PRM_SAVE_FILE(); MARK(243).
Window:    W1 = Marker(id=240) … Marker(id=241); R = Marker(id=241) … Marker(id=242) (reset window); W2 = Marker(id=242) … Marker(id=243)
Pass rule: named checks declared in the integration test (test_L3_1).
Evidence:  Requires: STD. Checks: W1: event time tags == J2000 time of the ground_time row + time since it, within 1 s; W2: every event time tag is in the boot time base; W2: first(cameraCoordinator.EnabledMask) == 0x120; W2: last(camera5.Gain) within 0.1 of 3.0; W2: cameraCoordinator.SlotStates: slots 5 and 8 CAPTURING, all others DISABLED; each restart window: the flight software booted once in this window; each other window without a check of its own: no command of this window answered with an error; event cmdDisp.OpCodeError count == 0; ABS.
Planted faults:saved_gain_one

ID:        L3-2
Title:     Capture on boot
Purpose:   With capture-on-boot saved true and slots enabled, capture begins within 30 s of startup without a command, on the entry to COMMAND, in boot time, in a new higher sequence; a later entry to COMMAND starts no capture.
Covers:    REQ-CamMgr-012, REQ-CamMgr-046
Setup:     Normal bench: slot 0 capped camera 01908168, slots 1-11 simulators; capture stopped. The test sets every parameter it relies on and restores what it saved.
Procedure: MARK(250); cameraCoordinator.SET_ENABLE_MASK(0x003); cameraCoordinator.START_CAPTURE(); wait 5 s; cameraCoordinator.STOP_CAPTURE(); action: products; cameraCoordinator.ENABLED_MASK_PRM_SAVE(); cameraCoordinator.CAPTURE_ON_BOOT_PRM_SET(True); cameraCoordinator.CAPTURE_ON_BOOT_PRM_SAVE(); prmDb.PRM_SAVE_FILE(); action: ground_time; timeSync.TIME_SYNC($now_s, $now_us); MARK(251); action: restart; MARK(252); wait 40 s; cameraCoordinator.STOP_CAPTURE(); action: products; imageSender.SEND_BY_INDEX(RAW, 0x003, $seq, 0, 2, 0); wait for imageSender.RequestDone (timeout 300 s); action: ground_files; systemManager.SAFE(); wait for event systemManager.ModeChanged(from=SAFING, to=SAFE) (the stimulus waits on the arguments; timeout 12 s); systemManager.COMMAND(); wait 15 s; action: products; cameraCoordinator.CAPTURE_ON_BOOT_PRM_SET(False); cameraCoordinator.CAPTURE_ON_BOOT_PRM_SAVE(); cameraCoordinator.SET_ENABLE_MASK(0x000); cameraCoordinator.ENABLED_MASK_PRM_SAVE(); prmDb.PRM_SAVE_FILE(); MARK(253).
Window:    W1 = Marker(id=250) … Marker(id=251); R = Marker(id=251) … Marker(id=252) (reset window); W2 = Marker(id=252) … Marker(id=253)
Pass rule: named checks declared in the integration test (test_L3_2).
Evidence:  Requires: STD. Checks: R: event cameraCoordinator.CaptureStarted count == 1 with no START_CAPTURE dispatched; R: event cameraCoordinator.CaptureStarted is later than event systemManager.ModeChanged(from=START, to=COMMAND) of this boot, and no product has an earlier capture time; W2: no event cameraCoordinator.CaptureStarted after event systemManager.ModeChanged(from=SAFE, to=COMMAND) and products row 2 == products row 1; first product file modification time - process start time of the restart row <= 30 s; W2: every event time tag is in the boot time base; W2: sequence > sequence of W1; W2: ground file count == 6; W2: ground files == stored products of the selection, byte-identical; each restart window: the flight software booted once in this window; each other window without a check of its own: no command of this window answered with an error; event cmdDisp.OpCodeError count == 0; ABS.
Planted faults:none

ID:        L3-4
Title:     Power-off during capture and transmit
Purpose:   After the process is killed during capture and transmit, the incomplete product is gone at startup, the products ImageCatalog had recorded remain, the transmit does not resume, and capture-on-boot starts capture again on the entry to COMMAND.
Covers:    REQ-CamMgr-012
Setup:     Normal bench: slot 0 capped camera 01908168, slots 1-11 simulators; capture stopped. The test sets every parameter it relies on and restores what it saved.
Procedure: MARK(270); cameraCoordinator.SET_ENABLE_MASK(0x001); cameraCoordinator.ENABLED_MASK_PRM_SAVE(); cameraCoordinator.CAPTURE_ON_BOOT_PRM_SET(True); cameraCoordinator.CAPTURE_ON_BOOT_PRM_SAVE(); prmDb.PRM_SAVE_FILE(); camera0.FRAME_RATE_PRM_SET(15.0); cameraCoordinator.START_CAPTURE(); wait 5 s; action: products; imageSender.SEND_BY_INDEX(RAW, 0x001, $seq, 0, 50, 0); MARK(271); action: kill; action: restart; MARK(272); wait 40 s; cameraCoordinator.STOP_CAPTURE(); cameraCoordinator.CAPTURE_ON_BOOT_PRM_SET(False); cameraCoordinator.CAPTURE_ON_BOOT_PRM_SAVE(); cameraCoordinator.SET_ENABLE_MASK(0x000); cameraCoordinator.ENABLED_MASK_PRM_SAVE(); prmDb.PRM_SAVE_FILE(); action: products; MARK(273).
Window:    W1 = Marker(id=270) … Marker(id=271); R = Marker(id=271) … Marker(id=272) (reset window); W2 = Marker(id=272) … Marker(id=273)
Pass rule: named checks declared in the integration test (test_L3_4).
Evidence:  Requires: STD; kill row: at least one product file open for writing in /proc/<pid>/fd. Checks: each file open for writing at the kill is absent after startup; every file of this boot's directory at the kill that the journal of ImageCatalog held is present after startup with the same hash; files of this boot's directory removed at startup <= files open at the kill + files closed in its last 1.0 s, and == removed of the one event imageCatalog.StoreOpened of R; W2: event imageSender.ProductSent count == 0; R: event cameraCoordinator.CaptureStarted count == 1 with no START_CAPTURE dispatched; W2: sequence > sequence of W1; R: event cameraCoordinator.CaptureStarted is later than event systemManager.ModeChanged(from=START, to=COMMAND) of this boot, and no product of this boot has an earlier capture time; first product file modification time - process start time of the restart row <= 30 s; each restart window: the flight software booted once in this window; each other window without a check of its own: no command of this window answered with an error; event cmdDisp.OpCodeError count == 0; ABS.
Planted faults:none

ID:        L5-1
Title:     Slot fault isolation
Purpose:   A camera that disconnects and a camera that fails to start fault only their slots, the other slots keep their rates and indexes, and the next capture start tries the faulted slots again.
Covers:    REQ-CamMgr-019, REQ-CamMgr-021
Setup:     Fault bench, set by the first step: as the normal bench, but slot 1 on the broken camera 017F4EC3. Time tags are boot time. The last step returns to the normal bench.
Procedure: MARK(290); action: restart_fault_bench; MARK(291); cameraCoordinator.SET_ENABLE_MASK(0x00F); cameraCoordinator.START_CAPTURE(); wait 10 s; action: simulator_kill_2; wait 62 s; cameraCoordinator.STOP_CAPTURE(); action: simulator_start_2; cameraCoordinator.START_CAPTURE(); wait 10 s; cameraCoordinator.STOP_CAPTURE(); bracket (2 Health samples); action: products; MARK(292); action: restart; MARK(293).
Window:    R1 = Marker(id=290) … Marker(id=291) (reset window); W = Marker(id=291) … Marker(id=292); R2 = Marker(id=292) … Marker(id=293) (reset window)
Pass rule: named checks declared in the integration test (test_L5_1).
Evidence:  Requires: STD. Checks: event cameraCoordinator.SlotFaulted(slot=1) count >= 1; event camera2.CameraDisconnected count == 1; event cameraCoordinator.SlotFaulted(slot=2) count == 1; cameraCoordinator.SlotStates: slots 1 and 2 FAULTED in the first sequence; slots 0 and 3: mean capture interval within 5 percent of 1/rate; slots 0 and 3: image indexes 0..n-1 with no gap; slot 2 stores products in the second sequence; slot 1 state in the second sequence is CAPTURING, or FAULTED with a new cameraCoordinator.SlotFaulted(slot=1) event; each restart window: the flight software booted once in this window; each other window without a check of its own: no command of this window answered with an error; event cmdDisp.OpCodeError count == 0; ABS.
Planted faults:none

ID:        L5-2
Title:     Camera does not acknowledge or stays silent
Purpose:   On the USB3 slot a start not acknowledged in time and a stream with no image each fault the slot with a warning, the other slot keeps its rate, and the next start recovers the slot.
Covers:    REQ-CamMgr-017, REQ-CamMgr-018, REQ-CamMgr-021
Setup:     Normal bench: slot 0 capped camera 01908168, slots 1-11 simulators; capture stopped. The test sets every parameter it relies on and restores what it saved.
Procedure: MARK(300); cameraCoordinator.SET_ENABLE_MASK(0x009); camera0.ACK_TIMEOUT_PRM_SET(1); cameraCoordinator.START_CAPTURE(); wait 62 s; cameraCoordinator.STOP_CAPTURE(); camera0.ACK_TIMEOUT_PRM_SET(1000); camera0.TRIGGER_MODE_PRM_SET(On); camera0.TRIGGER_SOURCE_PRM_SET(Line0); cameraCoordinator.START_CAPTURE(); wait 62 s; cameraCoordinator.STOP_CAPTURE(); camera0.TRIGGER_MODE_PRM_SET(Off); camera0.TRIGGER_SOURCE_PRM_SET(Software); cameraCoordinator.START_CAPTURE(); wait 5 s; cameraCoordinator.STOP_CAPTURE(); action: products; MARK(301).
Window:    Marker(id=300) … Marker(id=301)
Pass rule: named checks declared in the integration test (test_L5_2).
Evidence:  Requires: STD. Checks: event camera0.ControlFailed count == 1; event camera0.ImageTimeout count == 1; event cameraCoordinator.SlotFaulted(slot=0) count == 2; slot 0 stores no product in the first two sequences; slot 3: mean capture interval within 5 percent of 1/rate in each sequence; slot 0 stores products in the third sequence; t(event camera0.ImageTimeout) - t(event camera0.CaptureStarted of the second sequence) within [4.9, 5.3] s; event cmdDisp.OpCodeError count == 0; ABS.
Planted faults:ack_timeout_long

ID:        L5-9
Title:     No camera on any slot
Purpose:   With no camera on any slot the system starts and answers commands, and every enabled slot becomes faulted at capture start.
Covers:    REQ-CamMgr-016, REQ-CamMgr-020, REQ-CamMgr-050
Setup:     Normal bench restarted by the test with no simulator and the USB port of the camera of slot 0 unbound; window W2 restores the normal bench.
Procedure: MARK(460); action: restart_no_camera_all; version.VERSION(ALL); cameraCoordinator.SET_ENABLE_MASK(0xFFF); bracket (2 Health samples); cameraCoordinator.START_CAPTURE(); wait 15 s; cameraCoordinator.STOP_CAPTURE(); action: products; version.VERSION(ALL); MARK(461); action: restart; MARK(462).
Window:    W1 = Marker(id=460) … Marker(id=461) (reset window); W2 = Marker(id=461) … Marker(id=462) (reset window)
Pass rule: named checks declared in the integration test (test_L5_9).
Evidence:  Requires: STD. Checks: W1: version.VERSION completed twice; W1: events camera0.CameraOpenFailed to camera11.CameraOpenFailed count == 1 each; W1: event cameraCoordinator.SlotFaulted count == 12, one per slot; W1: cameraCoordinator.SlotStates: twelve slots FAULTED; W1: product files stored by slots == 0; W1: cameraCoordinator.SlotStates before START_CAPTURE: twelve slots IDLE; W1: events camera0.CameraOpenFailed to camera11.CameraOpenFailed count == 0 before START_CAPTURE dispatched; W1: events camera0.CameraOpenFailed to camera11.CameraOpenFailed severity WARNING_HI; W1: last(camera0.State) to last(camera11.State) == FAULTED; W1: event health.HLTH_PING_LATE count == 0; each restart window: the flight software booted once in this window; each other window without a check of its own: no command of this window answered with an error; event cmdDisp.OpCodeError count == 0; ABS.
Planted faults:none_one_not_enabled

ID:        L7-1
Title:     Final state for independent check
Purpose:   A last twelve-slot sequence with automatic JPEG is stored, and its RAW products are received by index, byte-identical.
Covers:    REQ-CamMgr-012, REQ-CamMgr-022, REQ-CamMgr-023, REQ-CamMgr-051
Setup:     Normal bench: slot 0 capped camera 01908168, slots 1-11 simulators; capture stopped. The test sets every parameter it relies on and restores what it saved.
Procedure: MARK(380); action: restart; MARK(381); action: provenance; jpegGenerator.AUTO_PRM_SET(True); cameraCoordinator.SET_ENABLE_MASK(0xFFF); cameraCoordinator.START_CAPTURE(); wait 20 s; cameraCoordinator.STOP_CAPTURE(); wait for jpegGenerator.Backlog == 0 (timeout 1800 s); jpegGenerator.AUTO_PRM_SET(False); action: products; imageSender.SEND_BY_INDEX(RAW, 0xFFF, $seq, 0, 1, 0); wait for imageSender.RequestDone (timeout 600 s); action: simulator_logs; action: ground_files; action: ground_packets; action: memory_peak; MARK(382).
Window:    R = Marker(id=380) … Marker(id=381) (reset window); W = Marker(id=381) … Marker(id=382)
Pass rule: named checks declared in the integration test (test_L7_1).
Evidence:  Requires: STD; ground packet rows: no gap in the per-APID sequence counts since the test began. Checks: product files stored by slots == 12; slot 0 products in the first 20 s >= 19; provenance row: VmHWM of the flight software process <= 4000000000 bytes and oom_kill of its control group == 0, in every boot since the bench started; JPEG files + delta(jpegGenerator.Skipped) == RAW files of the sequence; event imageSender.RequestDone(sent=24, failed=0) count == 1; ground files == stored products of the selection, byte-identical; provenance row: NEEDED entries of the binary (readelf -d) are a subset of libusb-1.0, libstdc++, libgcc_s, libm, libc; provenance row: every library in /proc/<pid>/maps is one of those, the loader, the vdso, or in the ldd closure of libusb-1.0; every dictionary channel of the packet list has a ground sample; final state: each sent simulator product equals the image regenerated from its slot, index and simulator-log time; each restart window: the flight software booted once in this window; each other window without a check of its own: no command of this window answered with an error; event cmdDisp.OpCodeError count == 0; ABS.
Planted faults:final_one_slot_off

## 4 Traceability
| REQ | Tests | Note |
|---|---|---|
| REQ-CamMgr-001 | L2-1, L2-3 + unit test |  |
| REQ-CamMgr-002 | waived: unit test (SDD section 8) | Integration test CM-1 (test/component: the captured USB bytes parse as GenCP 1.0 and USB3 Vision 1.0); no system test reads the bus. |
| REQ-CamMgr-003 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-004 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-005 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-006 | L2-2, L2-6, L3-1 + unit test |  |
| REQ-CamMgr-007 | waived: unit test (SDD section 8) | No system test: L2-6 sets the values while capture is stopped; the set during a sequence is the unit test `ParameterDuringCapture`. |
| REQ-CamMgr-008 | L2-6, L3-1 + unit test |  |
| REQ-CamMgr-009 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-010 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-011 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-012 | L2-1, L3-2, L3-4, L7-1 + unit test |  |
| REQ-CamMgr-013 | L2-1, L2-19 + unit test | L2-1 checks the stop of twelve slots, L2-19 the stop of two slots while ten go on; the unit tests cover the cases. |
| REQ-CamMgr-014 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-015 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-016 | L2-1, L2-19, L2-21, L5-9 + unit test | L2-1 reads the slot states before and after the stop, L2-19 after a stop of two slots, L2-21 and L5-9 the faulted state of slots without a camera. |
| REQ-CamMgr-017 | unit test (SDD section 8) | Waiver of the second system test: a start that is not acknowledged can be made on this bench by `ACK_TIMEOUT` of 1 ms only, which is L5-2 (supplementary evidence). The ground cannot delay `AcquisitionStart` alone, so the time-out seen is that of the first control exchange (`ControlFailed`, project amendment A10); the `AcquisitionStart` case is a unit test. |
| REQ-CamMgr-018 | unit test (SDD section 8) | Waiver of the second system test: a stream with no image can be made on this bench by trigger mode without a trigger only, which is L5-2 (supplementary evidence, with the time of the fault); the tick counts are the unit tests `ImageTimeoutAtTickPeriods` and `TicksBeforeArmNotCounted`. |
| REQ-CamMgr-019 | unit test (SDD section 8) | Waiver of the second system test: a disconnect during capture is made by killing a simulator, which is L5-1 (supplementary evidence); the camera of slot 0 is not unplugged in a run. Read errors are unit tests. |
| REQ-CamMgr-020 | L2-21, L5-9 + unit test | L2-21 (slots 10 and 11 without a simulator) and L5-9 (no camera on any slot, the USB3 slot included): `CameraOpenFailed` and the slot faulted. |
| REQ-CamMgr-021 | L5-1, L5-2 + unit test |  |
| REQ-CamMgr-022 | L0-2, L2-1, L7-1 + unit test |  |
| REQ-CamMgr-023 | unit test (SDD section 8) | Waiver of the second system test: byte equality needs the image the simulator made, which the final-state check of L7-1 alone regenerates (supplementary evidence). L7-1 compares each transmitted simulator product with the image the simulator made; L2-3 checks size and format of every product of the camera; byte equality at the component is CM-2 (test/component). |
| REQ-CamMgr-024 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-025 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-026 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-027 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-028 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-029 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-030 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-031 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-032 | waived: unit test (SDD section 8) | Integration test CM-1 (test/component) and the CameraSimulator plan's L2-1, which dumps and compares the control trace. |
| REQ-CamMgr-033 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-034 | L2-2, L2-3 |  |
| REQ-CamMgr-035 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-036 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-037 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-038 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-039 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-040 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-041 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-042 | waived: inspection | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-043 | L2-1, L2-19 + unit test | L2-1, stop answered within 2 s by all twelve slots at the coordinator; L2-19, by the two slots of a stop of selected slots (the 1500 ms of one slot is the unit test). |
| REQ-CamMgr-044 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-045 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-046 | L2-21, L3-2 + unit test | L3-2, first product within 30 s of the process start; L2-21, capturing and faulted reports of twelve slots after one start; the budget of waits is unit-tested and CM-3 measures the start time. |
| REQ-CamMgr-047 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-048 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-049 | waived: unit test (SDD section 8) | Integration test CM-3 (test/component): a ping answered within 1500 ms during a failed USB3 open; no system test times one slot. |
| REQ-CamMgr-050 | L2-21, L5-9 + unit test | L2-21 and L5-9: the deployment starts and answers commands with slots that have no camera; the slot idle at startup is the unit test `UnfittedSlotStartup`. |
| REQ-CamMgr-051 | L2-1, L7-1 + unit test | L2-1 and L7-1: slots 10 and 11 store products that carry their slot numbers. |
| REQ-CamMgr-052 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-053 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-054 | waived: unit test (SDD section 8) | Verified by unit test, component test or inspection in the SDD; no system test. |
| REQ-CamMgr-055 | waived: unit test (SDD section 8) | Integration test CM-3 (test/component) and unit test `OpenWaitBounded`; on the bench a failed open returns at once, so no system test reaches the wait limit. |

## 5 Metrics
- L2-1: t(event cameraCoordinator.CaptureStopped) - t(cameraCoordinator.STOP_CAPTURE sent) <= 2 s
- L2-2: t(event cameraCoordinator.CaptureStopped) - t(cameraCoordinator.STOP_CAPTURE sent) <= 2 s
- L2-19: t(event cameraCoordinator.CaptureStopped) - t(cameraCoordinator.STOP_CAPTURE sent) <= 2 s

## 6 Fault menu
Generated from `tests/planted_faults.py` planted fault declarations (`fth planted-faults-menu`): ack_timeout_long (stimulus; L5-2); final_one_slot_off (uut-state; L7-1); gain_three (stimulus; L2-6); mask_one_short (stimulus; L2-1); none_one_not_enabled (stimulus; L5-9); rate_four (stimulus; L2-2); rate_fourteen (stimulus; L2-3); saved_gain_one (stimulus; L3-1); stop_one_slot_only (stimulus; L2-19); unfitted_not_enabled (stimulus; L2-21).

## 7 Not covered
- Two or more hardware cameras streaming at once: one camera streams on this bench.
- Requirements verified by unit test, component test or inspection only in the SDD.

## 8 Decision log
1. designer — the system tests of this component are the L tests of its SDD, which are tests of the system plan; markers, restart actions and ground system are those of the system plan.
2. release lane — each test is the project's test function of the same id (project plan and tests at ldc-project 8bf6862), taken unchanged by `gen_plan.py` with its markers, procedure and every check, so a check of another component's behaviour in it (storage, transmission, JPEG, modes) is kept and not weakened. Only the requirement marks are this component's.
3. release lane — the checks this plan has beyond the project's are added to L2-21, L5-9 (a slot without a camera is idle and silent before it is started, `CameraOpenFailed` is WARNING_HI, the camera's own `State` is FAULTED, a faulted slot reports no `CaptureStarted`, no late ping) and L5-2 (time of the image timeout); their functions are `tests/cammgr.py`. L2-21 and L5-9 wait for two Health samples before the start so that the `SlotStates` sample they judge has arrived.
4. release lane — planted faults of this plan change a command to a CameraManager instance or the enable mask; one vector per fault.
5. designer — in L2-21 and L5-9 the events judged are `CameraOpenFailed` of the camera and `SlotFaulted(slot)` of the coordinator, because CameraManager has no `SlotFaulted` event; interface ruling R-31 of the project. The project's tests carry these checks since.
6. designer — the tick period of 100 ms: L5-2 judges the time of the image timeout on the 10 Hz rate group (`ImageTimeout` 4.9 to 5.3 s after `CaptureStarted` with `IMAGE_TIMEOUT` 5000 ms), so a timeout counted at another period fails; the unit tests `ImageTimeoutAtTickPeriods`, `TicksBeforeArmNotCounted` and `TickFloodWhileBusy` judge the tick count and the queue.
7. designer, review round 1 — REQ-CamMgr-017, -018, -019 and -023 carry the waiver of the second system test in the form of the design skill (`verification` names no test; the one system test is supplementary). `final_one_slot_off` declares the packet-list predicate it fails.
8. release lane, amendment — L2-1 runs the project's rates (slots 0 to 9 at 1.0, slots 10 and 11 at 1.1 images/s, 12.2 images/s) where the design named twelve rates up to 2.4 images/s (17.6 images/s, 431 MB/s, above the 300 MB/s the project measured for the store, amendment A17). Each slot at its own rate within 5 percent is still judged per slot; two different rates on separate slots are also L2-2 (1 and 5 images/s) and L2-3 (15 images/s).
9. release lane, amendment — L7-1 is the project's test, which since amendment A17 runs every slot at 1 image/s (294 MB/s); the two `camera0.FRAME_RATE_PRM_SET(1.0)` steps the design added for that are not needed. L3-2 and L3-4 take the project's later steps and checks (capture on boot begins on the entry to COMMAND; the priority argument of `SEND_BY_INDEX`).
10. release lane, amendment — the designed check `SlotFaulted(slot=n) count == 1` per slot of L2-21 and L5-9 is the project's check `SlotFaulted count == 2, slots 10 and 11, severity WARNING_HI` (L5-9: `count == 12, one per slot`), which also refuses a fault of another slot; it is not declared twice.
