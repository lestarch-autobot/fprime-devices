#!/usr/bin/env python3
"""Writes plan.json of the CameraManager component plan (this table is the source; plan.md is rendered by fth).

The tests are the L tests of the SDD's test table (docs/sdd.md, section 9) and L0-1, the identity entry every plan
carries. Each is the project's system test of the same id (ldc-project test/system, plan at 3a9c0cc, the Delta 2 plan) with its
procedure, windows, checks and rationale unchanged; markers are 800 and up, `covers` are the requirements the SDD
gives the test, and ten tests carry a planted fault of this plan. CM-1 to CM-3 of the SDD are component tests
(test/component), not tests of this plan.
"""
import json

TOP = {'deployment': "Ldc, the project's system deployment, on the LDC box; no harness component",
 'markers': {'command': 'CdhCore.cmdDisp.CMD_NO_OP_STRING', 'event': 'cmdDisp.NoOpStringReceived', 'arg': 'id', 'reserved_min': 4294901760},
 'event_patterns': {'cmdDisp.NoOpStringReceived': 'Received a NO-OP string=(?P<id>\\d+)$'},
 'packets': {'Health': ['cmdDisp.CommandsDispatched', 'imageCatalog.ProductCount', 'imageCatalog.FreeBytes']},
 'std_complete': ['both markers present',
                  'commands_sent == count(event cmdDisp.OpCodeDispatched)',
                  'Health samples >= 2',
                  'event comQueue.QueueOverflow count == 0'],
 'abs': {'ABS': ['event health.HLTH_PING_LATE count == 0', 'event health.HLTH_PING_WRONG_KEY count == 0']},
 'helpers_module': 'tests/planted_faults.py',
 'helpers': [],
 'reboot_min_backstep_s': 5,
 'event_reorder_s': 0.01,
 'image_version': {'policy': 'required', 'harness_in_image': False}}

TESTS = [{'id': 'L0-1',
  'title': 'Image identity and command round trip',
  'purpose': 'The built image runs and exchanges commands, events and telemetry packets over TCP, each decoded with the dictionary.',
  'covers': [],
  'setup': 'Normal bench: slot 0 capped camera 01908168, slots 1-11 simulators; capture stopped. The test sets every parameter it relies on and '
           'restores what it saved.',
  'procedure': ['MARK(800)',
                'action: provenance',
                'bracket (2 Health samples)',
                'version.VERSION(ALL)',
                'wait 12 s',
                'bracket (2 Health samples)',
                'action: ground_packets',
                'MARK(801)'],
  'windows': [{'name': 'W', 'start_id': 800, 'end_id': 801, 'reset': False}],
  'metrics': [],
  'rationale': [],
  'knobs': [],
  'evidence': 'Requires: STD; ground packet rows: no gap in the per-APID sequence counts since the test began. Checks: version events == manifest '
              'describe strings; provenance row: Linux x86_64; every packet id received is in the packet list; ground decode errors == 0; event '
              'cmdDisp.OpCodeError count == 0; ABS.'},
 {'id': 'L0-2',
  'title': 'Deployment provenance',
  'purpose': 'The deployment loads only libusb 1.0 and the C and C++ standard libraries and stores products under its startup directory.',
  'covers': ['REQ-CamMgr-022'],
  'setup': 'Normal bench: slot 0 capped camera 01908168, slots 1-11 simulators; capture stopped. The test sets every parameter it relies on and '
           'restores what it saved.',
  'procedure': ['MARK(810)',
                'action: provenance',
                'cameraCoordinator.SET_ENABLE_MASK(0x004)',
                'cameraCoordinator.START_CAPTURE()',
                'wait 5 s',
                'cameraCoordinator.STOP_CAPTURE()',
                'action: products',
                'MARK(811)'],
  'windows': [{'name': 'W', 'start_id': 810, 'end_id': 811, 'reset': False}],
  'metrics': [],
  'rationale': [],
  'knobs': [],
  'evidence': 'Requires: STD. Checks: provenance row: Linux x86_64; provenance row: NEEDED entries of the binary (readelf -d) are a subset of '
              'libusb-1.0, libstdc++, libgcc_s, libm, libc; provenance row: every library in /proc/<pid>/maps is one of those, the loader, the vdso, '
              'or in the ldd closure of libusb-1.0; every new product file is under the startup directory; event cmdDisp.OpCodeError count == 0; '
              'ABS.'},
 {'id': 'L2-1',
  'title': 'Twelve-slot capture at twelve rates',
  'purpose': 'With all twelve slots enabled by mask, one capture sequence stores RAW products from every slot, each at its own frame rate within 5 '
             'percent, and stops on command.',
  'covers': ['REQ-CamMgr-001', 'REQ-CamMgr-012', 'REQ-CamMgr-013', 'REQ-CamMgr-016', 'REQ-CamMgr-022', 'REQ-CamMgr-043', 'REQ-CamMgr-051'],
  'setup': 'Normal bench: slot 0 capped camera 01908168, slots 1-11 simulators; capture stopped. The test sets every parameter it relies on and '
           'restores what it saved.',
  'procedure': ['MARK(820)',
                'camera0.FRAME_RATE_PRM_SET(1.0)',
                'camera1.FRAME_RATE_PRM_SET(1.0)',
                'camera2.FRAME_RATE_PRM_SET(1.0)',
                'camera3.FRAME_RATE_PRM_SET(1.0)',
                'camera4.FRAME_RATE_PRM_SET(1.0)',
                'camera5.FRAME_RATE_PRM_SET(1.2)',
                'camera6.FRAME_RATE_PRM_SET(1.4)',
                'camera7.FRAME_RATE_PRM_SET(1.6)',
                'camera8.FRAME_RATE_PRM_SET(1.8)',
                'camera9.FRAME_RATE_PRM_SET(2.0)',
                'camera10.FRAME_RATE_PRM_SET(2.2)',
                'camera11.FRAME_RATE_PRM_SET(2.4)',
                'cameraCoordinator.SET_ENABLE_MASK(0xFFF)',
                'cameraCoordinator.START_CAPTURE()',
                'wait 62 s',
                'cameraCoordinator.STOP_CAPTURE()',
                'bracket (2 Health samples)',
                'action: products',
                'action: ground_packets',
                'action: memory_peak',
                'camera0.FRAME_RATE_PRM_SET(1.0)',
                'camera1.FRAME_RATE_PRM_SET(1.0)',
                'camera2.FRAME_RATE_PRM_SET(1.0)',
                'camera3.FRAME_RATE_PRM_SET(1.0)',
                'camera4.FRAME_RATE_PRM_SET(1.0)',
                'camera5.FRAME_RATE_PRM_SET(1.0)',
                'camera6.FRAME_RATE_PRM_SET(1.0)',
                'camera7.FRAME_RATE_PRM_SET(1.0)',
                'camera8.FRAME_RATE_PRM_SET(1.0)',
                'camera9.FRAME_RATE_PRM_SET(1.0)',
                'camera10.FRAME_RATE_PRM_SET(1.0)',
                'camera11.FRAME_RATE_PRM_SET(1.0)',
                'MARK(821)'],
  'windows': [{'name': 'W', 'start_id': 820, 'end_id': 821, 'reset': False}],
  'metrics': ['t(event cameraCoordinator.CaptureStopped) - t(cameraCoordinator.STOP_CAPTURE sent) <= 2 s'],
  'rationale': [{'pred': 'per slot: image indexes 0..n-1 with no gap',
                 'text': "The twelve rates are those of the project's test of this id and sum to 17.6 images/s, 431 MB/s. No measured write rate of "
                         'the store with twelve slots exists (SSDD red flag "Twelve slots: memory and storage rate"); a gap that comes from the '
                         'store and not from CameraManager would show as `ImagesDropped` of the slot, and is reported to the project campaign as a '
                         'risk of this test.'},
                {'pred': 'every packet id of the packet list received, and no other id',
                 'text': 'Judged over the window W of this test only, so the result does not depend on the tests run before it.'}],
  'knobs': ['mask_one_short'],
  'evidence': 'Requires: STD; ground packet rows: no gap in the per-APID sequence counts since the test began. Checks: product files stored by slots '
              '== 12; last(cameraCoordinator.EnabledMask) == 0xFFF; event cameraCoordinator.CaptureStarted count == 1; cameraCoordinator.SlotStates: '
              'twelve slots CAPTURING before the stop and IDLE after it; per slot: mean capture interval within 5 percent of 1/rate; per slot: image '
              'indexes 0..n-1 with no gap; per slot: newest capture time <= t(STOP_CAPTURE dispatched) + 2 s; event cameraCoordinator.StopTimeout '
              'count == 0; event cameraCoordinator.CaptureStopped reason == ALL_REPORTED; every packet id of the packet list received, and no other '
              'id; provenance row: VmHWM of the flight software process <= 4000000000 bytes and oom_kill of its control group == 0, in every boot '
              'since the bench started; t(event cameraCoordinator.CaptureStopped) - t(cameraCoordinator.STOP_CAPTURE sent) <= 2 s; event '
              'cmdDisp.OpCodeError count == 0; ABS.'},
 {'id': 'L2-2',
  'title': 'Independent rates on two slots',
  'purpose': 'Two slots enabled one by one store images at their own frame rates within 5 percent over 60 s.',
  'covers': ['REQ-CamMgr-006', 'REQ-CamMgr-034'],
  'setup': 'Normal bench: slot 0 capped camera 01908168, slots 1-11 simulators; capture stopped. The test sets every parameter it relies on and '
           'restores what it saved.',
  'procedure': ['MARK(830)',
                'cameraCoordinator.SET_ENABLE_MASK(0x000)',
                'cameraCoordinator.ENABLE_SLOT(0, True)',
                'cameraCoordinator.ENABLE_SLOT(3, True)',
                'camera0.FRAME_RATE_PRM_SET(2.0)',
                'camera3.FRAME_RATE_PRM_SET(5.0)',
                'cameraCoordinator.START_CAPTURE()',
                'wait 62 s',
                'cameraCoordinator.STOP_CAPTURE()',
                'action: products',
                'camera0.FRAME_RATE_PRM_SET(1.0)',
                'camera3.FRAME_RATE_PRM_SET(1.0)',
                'MARK(831)'],
  'windows': [{'name': 'W', 'start_id': 830, 'end_id': 831, 'reset': False}],
  'metrics': ['t(event cameraCoordinator.CaptureStopped) - t(cameraCoordinator.STOP_CAPTURE sent) <= 2 s'],
  'rationale': [],
  'knobs': ['rate_four'],
  'evidence': 'Requires: STD. Checks: last(cameraCoordinator.EnabledMask) == 0x009; product files stored by slots == 2 (slots 0 and 3); per slot: '
              'mean capture interval within 5 percent of 1/rate; per slot: newest capture time <= t(STOP_CAPTURE dispatched) + 2 s; event '
              'cameraCoordinator.StopTimeout count == 0; event cameraCoordinator.CaptureStopped reason == ALL_REPORTED; '
              'cameraCoordinator.SlotStates: slots 0 and 3 IDLE after the stop; t(event cameraCoordinator.CaptureStopped) - '
              't(cameraCoordinator.STOP_CAPTURE sent) <= 2 s; event cmdDisp.OpCodeError count == 0; ABS.'},
 {'id': 'L2-3',
  'title': 'Full rate on the USB3 slot',
  'purpose': 'With its frame-rate parameter at 15, the USB3 slot stores every full-resolution BayerRG8 image for 60 s.',
  'covers': ['REQ-CamMgr-001', 'REQ-CamMgr-034'],
  'setup': 'Normal bench: slot 0 capped camera 01908168, slots 1-11 simulators; capture stopped. The test sets every parameter it relies on and '
           'restores what it saved.',
  'procedure': ['MARK(840)',
                'cameraCoordinator.SET_ENABLE_MASK(0x001)',
                'camera0.FRAME_RATE_PRM_SET(15.0)',
                'cameraCoordinator.START_CAPTURE()',
                'wait 62 s',
                'cameraCoordinator.STOP_CAPTURE()',
                'action: products',
                'camera0.FRAME_RATE_PRM_SET(1.0)',
                'MARK(841)'],
  'windows': [{'name': 'W', 'start_id': 840, 'end_id': 841, 'reset': False}],
  'metrics': [],
  'rationale': [{'pred': 'slot 0 products in the first 60 s >= 900',
                 'text': '15 frames/s x 60 s; the pathfinder measured 15.75 frames/s at full resolution on this camera.'}],
  'knobs': ['rate_fourteen'],
  'evidence': 'Requires: STD. Checks: slot 0 products in the first 60 s >= 900; per slot: mean capture interval within 5 percent of 1/rate; slot 0 '
              'camera block ids continuous; delta(camera0.ImagesDropped) == 0; every slot 0 product is 5320 x 4600 BayerRG8; event '
              'cmdDisp.OpCodeError count == 0; ABS.'},
 {'id': 'L2-6',
  'title': 'Camera parameters by command',
  'purpose': 'A camera parameter set by command is reported back by the camera after the next capture start.',
  'covers': ['REQ-CamMgr-006', 'REQ-CamMgr-008'],
  'setup': 'Normal bench: slot 0 capped camera 01908168, slots 1-11 simulators; capture stopped. The test sets every parameter it relies on and '
           'restores what it saved.',
  'procedure': ['MARK(850)',
                'camera0.EXPOSURE_TIME_PRM_SET(20000.0)',
                'camera4.EXPOSURE_TIME_PRM_SET(20000.0)',
                'camera0.GAIN_PRM_SET(6.0)',
                'camera4.GAIN_PRM_SET(6.0)',
                'cameraCoordinator.SET_ENABLE_MASK(0x011)',
                'cameraCoordinator.START_CAPTURE()',
                'wait 5 s',
                'cameraCoordinator.STOP_CAPTURE()',
                'action: products',
                'bracket (2 Health samples)',
                'camera4.EXPOSURE_TIME_PRM_SET(1000.0)',
                'camera0.GAIN_PRM_SET(0.0)',
                'camera0.EXPOSURE_TIME_PRM_SET(1000.0)',
                'camera4.GAIN_PRM_SET(0.0)',
                'MARK(851)'],
  'windows': [{'name': 'W', 'start_id': 850, 'end_id': 851, 'reset': False}],
  'metrics': [],
  'rationale': [],
  'knobs': ['gain_three'],
  'evidence': 'Requires: STD. Checks: last(camera0.ExposureTime) within 1 percent of 20000.0; last(camera4.Gain) within 0.1 of 6.0; '
              'cameraCoordinator.SlotStates: slots 0 and 4 CAPTURING, all others DISABLED; event cmdDisp.OpCodeError count == 0; ABS.'},
 {'id': 'L2-19',
  'title': 'Delta 2: stop of selected slots',
  'purpose': 'A stop of selected slots ends capture on those slots within 2 s while the other slots keep their rates and indexes.',
  'covers': ['REQ-CamMgr-013', 'REQ-CamMgr-016', 'REQ-CamMgr-043'],
  'setup': 'Normal bench: slot 0 capped camera 01908168, slots 1-11 simulators; capture stopped. The test sets every parameter it relies on and '
           'restores what it saved.',
  'procedure': ['MARK(920)',
                'camera0.FRAME_RATE_PRM_SET(1.0)',
                'camera1.FRAME_RATE_PRM_SET(1.0)',
                'camera2.FRAME_RATE_PRM_SET(1.0)',
                'camera3.FRAME_RATE_PRM_SET(1.0)',
                'camera4.FRAME_RATE_PRM_SET(1.0)',
                'camera5.FRAME_RATE_PRM_SET(1.0)',
                'camera6.FRAME_RATE_PRM_SET(1.0)',
                'camera7.FRAME_RATE_PRM_SET(1.0)',
                'camera8.FRAME_RATE_PRM_SET(1.0)',
                'camera9.FRAME_RATE_PRM_SET(1.0)',
                'camera10.FRAME_RATE_PRM_SET(1.0)',
                'camera11.FRAME_RATE_PRM_SET(1.0)',
                'cameraCoordinator.SET_ENABLE_MASK(0xFFF)',
                'cameraCoordinator.START_CAPTURE()',
                'wait 10 s',
                'cameraCoordinator.STOP_SLOTS(0x00A)',
                'wait 62 s',
                'cameraCoordinator.STOP_CAPTURE()',
                'action: products',
                'MARK(921)'],
  'windows': [{'name': 'W', 'start_id': 920, 'end_id': 921, 'reset': False}],
  'metrics': ['t(event cameraCoordinator.CaptureStopped) - t(cameraCoordinator.STOP_CAPTURE sent) <= 2 s'],
  'rationale': [],
  'knobs': ['stop_one_slot_only'],
  'evidence': 'Requires: STD. Checks: slots 1 and 3: newest capture time <= t(STOP_SLOTS dispatched) + 2 s; cameraCoordinator.SlotStates: slots 1 '
              'and 3 IDLE within 2 s of STOP_SLOTS, the other ten CAPTURING until STOP_CAPTURE; each other slot: mean capture interval over the 60 s '
              'after STOP_SLOTS within 5 percent of 1/rate; each other slot: image indexes 0..n-1 with no gap; event '
              'cameraCoordinator.CaptureStarted count == 1; t(event cameraCoordinator.CaptureStopped) - t(cameraCoordinator.STOP_CAPTURE sent) <= 2 '
              's; event cmdDisp.OpCodeError count == 0; ABS.'},
 {'id': 'L2-21',
  'title': 'Delta 2: twelve slots enabled, ten cameras',
  'purpose': 'With no camera on slots 10 and 11 the system starts, the two slots become faulted at capture start and the ten others keep their rates '
             'and indexes.',
  'covers': ['REQ-CamMgr-016', 'REQ-CamMgr-020', 'REQ-CamMgr-046', 'REQ-CamMgr-050'],
  'setup': 'Normal bench restarted by the test without the simulators of slots 10 and 11; window W2 restores the normal bench.',
  'procedure': ['MARK(930)',
                'action: restart_no_camera_10_11',
                'version.VERSION(ALL)',
                'camera0.FRAME_RATE_PRM_SET(1.0)',
                'camera1.FRAME_RATE_PRM_SET(1.0)',
                'camera2.FRAME_RATE_PRM_SET(1.0)',
                'camera3.FRAME_RATE_PRM_SET(1.0)',
                'camera4.FRAME_RATE_PRM_SET(1.0)',
                'camera5.FRAME_RATE_PRM_SET(1.0)',
                'camera6.FRAME_RATE_PRM_SET(1.0)',
                'camera7.FRAME_RATE_PRM_SET(1.0)',
                'camera8.FRAME_RATE_PRM_SET(1.0)',
                'camera9.FRAME_RATE_PRM_SET(1.0)',
                'camera10.FRAME_RATE_PRM_SET(1.0)',
                'camera11.FRAME_RATE_PRM_SET(1.0)',
                'cameraCoordinator.SET_ENABLE_MASK(0xFFF)',
                'bracket (2 Health samples)',
                'cameraCoordinator.START_CAPTURE()',
                'wait 62 s',
                'cameraCoordinator.STOP_CAPTURE()',
                'action: products',
                'MARK(931)',
                'action: restart',
                'MARK(932)'],
  'windows': [{'name': 'W1', 'start_id': 930, 'end_id': 931, 'reset': True}, {'name': 'W2', 'start_id': 931, 'end_id': 932, 'reset': True}],
  'metrics': [],
  'rationale': [{'pred': 'W1: event camera10.CameraOpenFailed count == 1 and event camera11.CameraOpenFailed count == 1, severity WARNING_HI',
                 'text': "Interface ruling R-31 of the project: the checks are `camera<n>.CameraOpenFailed` and `cameraCoordinator.SlotFaulted`; CameraManager has no `SlotFaulted` event. The open failure of a slot "
                         "without a camera is `CameraOpenFailed` (SDD 3.11) and the slot fault event is the coordinator's `SlotFaulted(slot)`."}],
  'knobs': ['unfitted_not_enabled'],
  'evidence': 'Requires: STD. Checks: W1: cameraCoordinator.SlotStates before START_CAPTURE: twelve slots IDLE; W1: events camera0.CameraOpenFailed '
              'to camera11.CameraOpenFailed count == 0 before START_CAPTURE dispatched; W1: version.VERSION completed; W1: event '
              'camera10.CameraOpenFailed count == 1 and event camera11.CameraOpenFailed count == 1, severity WARNING_HI; W1: event '
              'cameraCoordinator.SlotFaulted(slot=10) count == 1 and event cameraCoordinator.SlotFaulted(slot=11) count == 1; W1: '
              'last(camera10.State) == FAULTED and last(camera11.State) == FAULTED; W1: event camera10.CaptureStarted count == 0 and event '
              'camera11.CaptureStarted count == 0; W1: cameraCoordinator.SlotStates: slots 10 and 11 FAULTED, slots 0 to 9 CAPTURING before the '
              'stop; W1: product files stored by slots == 10; W1: per slot: mean capture interval within 5 percent of 1/rate; W1: per slot: image '
              'indexes 0..n-1 with no gap; each restart window: the flight software booted once in this window; each other window without a check of '
              'its own: no command of this window answered with an error; event cmdDisp.OpCodeError count == 0; ABS.'},
 {'id': 'L3-1',
  'title': 'Parameters across reboot',
  'purpose': 'Saved camera parameters and the saved enabled-slot set are restored after reboot, with time tags back in boot time.',
  'covers': ['REQ-CamMgr-006', 'REQ-CamMgr-008'],
  'setup': 'Normal bench: slot 0 capped camera 01908168, slots 1-11 simulators; capture stopped. The test sets every parameter it relies on and '
           'restores what it saved.',
  'procedure': ['MARK(860)',
                'camera5.GAIN_PRM_SET(3.0)',
                'camera5.GAIN_PRM_SAVE()',
                'cameraCoordinator.SET_ENABLE_MASK(0x120)',
                'cameraCoordinator.ENABLED_MASK_PRM_SAVE()',
                'prmDb.PRM_SAVE_FILE()',
                'action: ground_time',
                'timeSync.TIME_SYNC($now_s, $now_us)',
                'cmdDisp.CMD_NO_OP()',
                'MARK(861)',
                'action: restart',
                'MARK(862)',
                'bracket (2 Health samples)',
                'cameraCoordinator.START_CAPTURE()',
                'wait 5 s',
                'cameraCoordinator.STOP_CAPTURE()',
                'bracket (2 Health samples)',
                'camera5.GAIN_PRM_SET(0.0)',
                'camera5.GAIN_PRM_SAVE()',
                'cameraCoordinator.SET_ENABLE_MASK(0x000)',
                'cameraCoordinator.ENABLED_MASK_PRM_SAVE()',
                'prmDb.PRM_SAVE_FILE()',
                'MARK(863)'],
  'windows': [{'name': 'W1', 'start_id': 860, 'end_id': 861, 'reset': False},
              {'name': 'R', 'start_id': 861, 'end_id': 862, 'reset': True},
              {'name': 'W2', 'start_id': 862, 'end_id': 863, 'reset': False}],
  'metrics': [],
  'rationale': [],
  'knobs': ['saved_gain_one'],
  'evidence': 'Requires: STD. Checks: W1: event time tags == J2000 time of the ground_time row + time since it, within 1 s; W2: every event time tag '
              'is in the boot time base; W2: first(cameraCoordinator.EnabledMask) == 0x120; W2: last(camera5.Gain) within 0.1 of 3.0; W2: '
              'cameraCoordinator.SlotStates: slots 5 and 8 CAPTURING, all others DISABLED; each restart window: the flight software booted once in '
              'this window; each other window without a check of its own: no command of this window answered with an error; event '
              'cmdDisp.OpCodeError count == 0; ABS.'},
 {'id': 'L3-2',
  'title': 'Capture on boot',
  'purpose': 'With capture-on-boot saved true and slots enabled, capture begins within 30 s of startup without a command, in boot time, in a new '
             'higher sequence.',
  'covers': ['REQ-CamMgr-012', 'REQ-CamMgr-046'],
  'setup': 'Normal bench: slot 0 capped camera 01908168, slots 1-11 simulators; capture stopped. The test sets every parameter it relies on and '
           'restores what it saved.',
  'procedure': ['MARK(870)',
                'cameraCoordinator.SET_ENABLE_MASK(0x003)',
                'cameraCoordinator.START_CAPTURE()',
                'wait 5 s',
                'cameraCoordinator.STOP_CAPTURE()',
                'action: products',
                'cameraCoordinator.ENABLED_MASK_PRM_SAVE()',
                'cameraCoordinator.CAPTURE_ON_BOOT_PRM_SET(True)',
                'cameraCoordinator.CAPTURE_ON_BOOT_PRM_SAVE()',
                'prmDb.PRM_SAVE_FILE()',
                'action: ground_time',
                'timeSync.TIME_SYNC($now_s, $now_us)',
                'MARK(871)',
                'action: restart',
                'MARK(872)',
                'wait 40 s',
                'cameraCoordinator.STOP_CAPTURE()',
                'action: products',
                'imageSender.SEND_BY_INDEX(RAW, 0x003, $seq, 0, 2)',
                'wait for imageSender.RequestDone (timeout 300 s)',
                'cameraCoordinator.CAPTURE_ON_BOOT_PRM_SET(False)',
                'cameraCoordinator.CAPTURE_ON_BOOT_PRM_SAVE()',
                'cameraCoordinator.SET_ENABLE_MASK(0x000)',
                'cameraCoordinator.ENABLED_MASK_PRM_SAVE()',
                'prmDb.PRM_SAVE_FILE()',
                'action: ground_files',
                'MARK(873)'],
  'windows': [{'name': 'W1', 'start_id': 870, 'end_id': 871, 'reset': False},
              {'name': 'R', 'start_id': 871, 'end_id': 872, 'reset': True},
              {'name': 'W2', 'start_id': 872, 'end_id': 873, 'reset': False}],
  'metrics': [],
  'rationale': [{'pred': 'first product file modification time - process start time of the restart row <= 30 s',
                 'text': "REQ-LDC-017's bound; the 40 s wait is the bound plus 10 s."}],
  'knobs': [],
  'evidence': 'Requires: STD. Checks: R: event cameraCoordinator.CaptureStarted count == 1 with no START_CAPTURE dispatched; first product file '
              'modification time - process start time of the restart row <= 30 s; W2: every event time tag is in the boot time base; W2: sequence > '
              'sequence of W1; W2: ground file count == 6; W2: ground files == stored products of the selection, byte-identical; each restart '
              'window: the flight software booted once in this window; each other window without a check of its own: no command of this window '
              'answered with an error; event cmdDisp.OpCodeError count == 0; ABS.'},
 {'id': 'L3-4',
  'title': 'Power-off during capture and transmit',
  'purpose': 'After the process is killed during capture and transmit, the incomplete product is gone at startup, the products ImageCatalog had '
             'recorded remain, the transmit does not resume, and capture-on-boot starts capture again.',
  'covers': ['REQ-CamMgr-012'],
  'setup': 'Normal bench: slot 0 capped camera 01908168, slots 1-11 simulators; capture stopped. The test sets every parameter it relies on and '
           'restores what it saved.',
  'procedure': ['MARK(880)',
                'cameraCoordinator.SET_ENABLE_MASK(0x001)',
                'cameraCoordinator.ENABLED_MASK_PRM_SAVE()',
                'cameraCoordinator.CAPTURE_ON_BOOT_PRM_SET(True)',
                'cameraCoordinator.CAPTURE_ON_BOOT_PRM_SAVE()',
                'prmDb.PRM_SAVE_FILE()',
                'camera0.FRAME_RATE_PRM_SET(15.0)',
                'cameraCoordinator.START_CAPTURE()',
                'wait 5 s',
                'action: products',
                'imageSender.SEND_BY_INDEX(RAW, 0x001, $seq, 0, 50)',
                'MARK(881)',
                'action: kill',
                'action: restart',
                'MARK(882)',
                'wait 40 s',
                'cameraCoordinator.STOP_CAPTURE()',
                'cameraCoordinator.CAPTURE_ON_BOOT_PRM_SET(False)',
                'cameraCoordinator.CAPTURE_ON_BOOT_PRM_SAVE()',
                'cameraCoordinator.SET_ENABLE_MASK(0x000)',
                'cameraCoordinator.ENABLED_MASK_PRM_SAVE()',
                'prmDb.PRM_SAVE_FILE()',
                'action: products',
                'MARK(883)'],
  'windows': [{'name': 'W1', 'start_id': 880, 'end_id': 881, 'reset': False},
              {'name': 'R', 'start_id': 881, 'end_id': 882, 'reset': True},
              {'name': 'W2', 'start_id': 882, 'end_id': 883, 'reset': False}],
  'metrics': [],
  'rationale': [],
  'knobs': [],
  'evidence': 'Requires: STD; kill row: at least one product file open for writing in /proc/<pid>/fd. Checks: each file open for writing at the kill '
              "is absent after startup; every file of this boot's directory at the kill that the journal of ImageCatalog held is present after "
              "startup with the same hash; files of this boot's directory removed at startup <= files open at the kill + files closed in its last "
              '1.0 s, and == removed of the one event imageCatalog.StoreOpened of R; W2: event imageSender.ProductSent count == 0; R: event '
              'cameraCoordinator.CaptureStarted count == 1 with no START_CAPTURE dispatched; W2: sequence > sequence of W1; first product file '
              'modification time - process start time of the restart row <= 30 s; each restart window: the flight software booted once in this '
              'window; each other window without a check of its own: no command of this window answered with an error; event cmdDisp.OpCodeError '
              'count == 0; ABS.'},
 {'id': 'L5-1',
  'title': 'Slot fault isolation',
  'purpose': 'A camera that disconnects and a camera that fails to start fault only their slots, the other slots keep their rates and indexes, and '
             'the next capture start tries the faulted slots again.',
  'covers': ['REQ-CamMgr-019', 'REQ-CamMgr-021'],
  'setup': 'Fault bench, set by the first step: as the normal bench, but slot 1 on the broken camera 017F4EC3. Time tags are boot time. The last '
           'step returns to the normal bench.',
  'procedure': ['MARK(890)',
                'action: restart_fault_bench',
                'MARK(891)',
                'cameraCoordinator.SET_ENABLE_MASK(0x00F)',
                'cameraCoordinator.START_CAPTURE()',
                'wait 10 s',
                'action: simulator_kill_2',
                'wait 62 s',
                'cameraCoordinator.STOP_CAPTURE()',
                'action: simulator_start_2',
                'cameraCoordinator.START_CAPTURE()',
                'wait 10 s',
                'cameraCoordinator.STOP_CAPTURE()',
                'bracket (2 Health samples)',
                'action: products',
                'MARK(892)',
                'action: restart',
                'MARK(893)'],
  'windows': [{'name': 'R1', 'start_id': 890, 'end_id': 891, 'reset': True},
              {'name': 'W', 'start_id': 891, 'end_id': 892, 'reset': False},
              {'name': 'R2', 'start_id': 892, 'end_id': 893, 'reset': True}],
  'metrics': [],
  'rationale': [],
  'knobs': [],
  'evidence': 'Requires: STD. Checks: event cameraCoordinator.SlotFaulted(slot=1) count >= 1; event camera2.CameraDisconnected count == 1; event '
              'cameraCoordinator.SlotFaulted(slot=2) count == 1; cameraCoordinator.SlotStates: slots 1 and 2 FAULTED in the first sequence; slots 0 '
              'and 3: mean capture interval within 5 percent of 1/rate; slots 0 and 3: image indexes 0..n-1 with no gap; slot 2 stores products in '
              'the second sequence; slot 1 state in the second sequence is CAPTURING, or FAULTED with a new cameraCoordinator.SlotFaulted(slot=1) '
              'event; each restart window: the flight software booted once in this window; each other window without a check of its own: no command '
              'of this window answered with an error; event cmdDisp.OpCodeError count == 0; ABS.'},
 {'id': 'L5-2',
  'title': 'Camera does not acknowledge or stays silent',
  'purpose': 'On the USB3 slot a start not acknowledged in time and a stream with no image each fault the slot with a warning, the second 4.9 to 5.3 '
             's after the start, the other slot keeps its rate, and the next start recovers the slot.',
  'covers': ['REQ-CamMgr-017', 'REQ-CamMgr-018', 'REQ-CamMgr-021'],
  'setup': 'Normal bench: slot 0 capped camera 01908168, slots 1-11 simulators; capture stopped. The test sets every parameter it relies on and '
           'restores what it saved.',
  'procedure': ['MARK(900)',
                'cameraCoordinator.SET_ENABLE_MASK(0x009)',
                'camera0.ACK_TIMEOUT_PRM_SET(1)',
                'cameraCoordinator.START_CAPTURE()',
                'wait 62 s',
                'cameraCoordinator.STOP_CAPTURE()',
                'camera0.ACK_TIMEOUT_PRM_SET(1000)',
                'camera0.TRIGGER_MODE_PRM_SET(On)',
                'camera0.TRIGGER_SOURCE_PRM_SET(Line0)',
                'cameraCoordinator.START_CAPTURE()',
                'wait 62 s',
                'cameraCoordinator.STOP_CAPTURE()',
                'camera0.TRIGGER_MODE_PRM_SET(Off)',
                'camera0.TRIGGER_SOURCE_PRM_SET(Software)',
                'cameraCoordinator.START_CAPTURE()',
                'wait 5 s',
                'cameraCoordinator.STOP_CAPTURE()',
                'action: products',
                'MARK(901)'],
  'windows': [{'name': 'W', 'start_id': 900, 'end_id': 901, 'reset': False}],
  'metrics': [],
  'rationale': [{'pred': 'event camera0.ControlFailed count == 1',
                 'text': '`ACK_TIMEOUT` is set to 1 ms, shorter than any answer of the camera, so the first control exchange of the start (step '
                         'FIXED, before `AcquisitionStart`) times out: CameraManager reports that as `ControlFailed` with status TIMEOUT and faults '
                         'the slot (amendment A10; `CaptureStartNotAcknowledged` is raised for the `AcquisitionStart` write alone, which the ground '
                         'cannot delay by itself). Line0 has no signal on this bench.'},
                {'pred': 't(event camera0.ImageTimeout) - t(event camera0.CaptureStarted of the second sequence) within [4.9, 5.3] s',
                 'text': '`IMAGE_TIMEOUT` is 5000 ms and the deployment ticks the camera managers every 100 ms: the fault is raised by tick 51 after '
                         'the `ARM` step, 5.0 to 5.1 s after `CaptureStarted` (SDD 3.12); 0.1 s below for the jitter of the 10 Hz timer, and 0.2 s above for the time between `CaptureStarted` and '
                         'the `ARM` step and for late ticks. A timeout counted at a wrong tick period (0.5 s or 50 s) fails. Both times are the '
                         'event time tags of the flight software.'}],
  'knobs': ['ack_timeout_long'],
  'evidence': 'Requires: STD. Checks: event camera0.ControlFailed count == 1; event camera0.ImageTimeout count == 1; t(event camera0.ImageTimeout) - '
              't(event camera0.CaptureStarted of the second sequence) within [4.9, 5.3] s; event cameraCoordinator.SlotFaulted(slot=0) count == 2; '
              'slot 0 stores no product in the first two sequences; slot 3: mean capture interval within 5 percent of 1/rate in each sequence; slot '
              '0 stores products in the third sequence; event cmdDisp.OpCodeError count == 0; ABS.'},
 {'id': 'L5-9',
  'title': 'Delta 2: no camera on any slot',
  'purpose': 'With no camera on any slot the system starts and answers commands, and every enabled slot becomes faulted at capture start.',
  'covers': ['REQ-CamMgr-016', 'REQ-CamMgr-020', 'REQ-CamMgr-050'],
  'setup': 'Normal bench restarted by the test with no simulator and the USB port of the camera of slot 0 unbound; window W2 restores the normal '
           'bench.',
  'procedure': ['MARK(940)',
                'action: restart_no_camera_all',
                'version.VERSION(ALL)',
                'cameraCoordinator.SET_ENABLE_MASK(0xFFF)',
                'bracket (2 Health samples)',
                'cameraCoordinator.START_CAPTURE()',
                'wait 15 s',
                'cameraCoordinator.STOP_CAPTURE()',
                'action: products',
                'version.VERSION(ALL)',
                'MARK(941)',
                'action: restart',
                'MARK(942)'],
  'windows': [{'name': 'W1', 'start_id': 940, 'end_id': 941, 'reset': True}, {'name': 'W2', 'start_id': 941, 'end_id': 942, 'reset': True}],
  'metrics': [],
  'rationale': [{'pred': 'W1: events camera0.CameraOpenFailed to camera11.CameraOpenFailed count == 1 each, severity WARNING_HI',
                 'text': "As L2-21 (ruling R-31): `CameraOpenFailed` of the camera instance and `SlotFaulted` of the coordinator. Slot 0 is a "
                         'USB3 slot with no device of its serial on the bus; the eleven others are socket slots with no far end.'},
                {'pred': 'W1: events cameraCoordinator.SlotFaulted(slot=0) to (slot=11) count == 1 each',
                 'text': 'The wait of 15 s after the start: a socket open fails within 1 s and a USB3 open is given up after `OPEN_WAIT_MAX_MS`, '
                         '1000 ms (SDD 3.2, 3.11), so every slot has reported within 1.5 s; 15 s leaves the coordinator and the ground link ten '
                         'times that.'}],
  'knobs': ['none_one_not_enabled'],
  'evidence': 'Requires: STD. Checks: W1: cameraCoordinator.SlotStates before START_CAPTURE: twelve slots IDLE; W1: events camera0.CameraOpenFailed '
              'to camera11.CameraOpenFailed count == 0 before START_CAPTURE dispatched; W1: version.VERSION completed twice; W1: events '
              'camera0.CameraOpenFailed to camera11.CameraOpenFailed count == 1 each, severity WARNING_HI; W1: events '
              'cameraCoordinator.SlotFaulted(slot=0) to (slot=11) count == 1 each; W1: last(camera0.State) to last(camera11.State) == FAULTED; W1: '
              'event health.HLTH_PING_LATE count == 0; W1: cameraCoordinator.SlotStates: twelve slots FAULTED; W1: product files stored by slots == '
              '0; each restart window: the flight software booted once in this window; each other window without a check of its own: no command of '
              'this window answered with an error; event cmdDisp.OpCodeError count == 0; ABS.'},
 {'id': 'L7-1',
  'title': 'Final state for independent check',
  'purpose': 'A last twelve-slot sequence with automatic JPEG is stored, and its RAW products are received by index, byte-identical.',
  'covers': ['REQ-CamMgr-012', 'REQ-CamMgr-022', 'REQ-CamMgr-023', 'REQ-CamMgr-051'],
  'setup': 'Normal bench: slot 0 capped camera 01908168, slots 1-11 simulators; capture stopped. The test sets every parameter it relies on and '
           'restores what it saved.',
  'procedure': ['MARK(910)',
                'action: restart',
                'MARK(911)',
                'action: provenance',
                'jpegGenerator.AUTO_PRM_SET(True)',
                'cameraCoordinator.SET_ENABLE_MASK(0xFFF)',
                'camera0.FRAME_RATE_PRM_SET(1.0)',
                'cameraCoordinator.START_CAPTURE()',
                'wait 20 s',
                'cameraCoordinator.STOP_CAPTURE()',
                'wait for jpegGenerator.Backlog == 0 (timeout 1800 s)',
                'jpegGenerator.AUTO_PRM_SET(False)',
                'camera0.FRAME_RATE_PRM_SET(1.0)',
                'action: products',
                'imageSender.SEND_BY_INDEX(RAW, 0xFFF, $seq, 0, 1, 0)',
                'wait for imageSender.RequestDone (timeout 600 s)',
                'action: simulator_logs',
                'action: ground_files',
                'action: ground_packets',
                'action: memory_peak',
                'MARK(912)'],
  'windows': [{'name': 'R', 'start_id': 910, 'end_id': 911, 'reset': True}, {'name': 'W', 'start_id': 911, 'end_id': 912, 'reset': False}],
  'metrics': [],
  'rationale': [{'pred': 'slot 0 products in the first 20 s >= 19',
                 'text': '1 frame/s x 20 s less 5 percent. Every slot runs at 1 frame/s, so the load of this test is 12 images/s of 24.5 MB, 294 '
                         "MB/s, at or below the 300 MB/s of the project's amendment A17. The project's test of this id keeps slot 0 at 3 frames/s, "
                         'which with twelve slots is 14 images/s, 343 MB/s, above that figure; the component plan does not take that load, and the '
                         'full rate of one slot is L2-3.'}],
  'knobs': ['final_one_slot_off'],
  'evidence': 'Requires: STD; ground packet rows: no gap in the per-APID sequence counts since the test began. Checks: product files stored by slots '
              '== 12; slot 0 products in the first 20 s >= 19; provenance row: VmHWM of the flight software process <= 4000000000 bytes and oom_kill '
              'of its control group == 0, in every boot since the bench started; JPEG files + delta(jpegGenerator.Skipped) == RAW files of the '
              'sequence; event imageSender.RequestDone(sent=24, failed=0) count == 1; ground files == stored products of the selection, '
              'byte-identical; provenance row: NEEDED entries of the binary (readelf -d) are a subset of libusb-1.0, libstdc++, libgcc_s, libm, '
              'libc; provenance row: every library in /proc/<pid>/maps is one of those, the loader, the vdso, or in the ldd closure of libusb-1.0; '
              'every dictionary channel of the packet list has a ground sample; final state: each sent simulator product equals the image '
              'regenerated from its slot, index and simulator-log time; each restart window: the flight software booted once in this window; each '
              'other window without a check of its own: no command of this window answered with an error; event cmdDisp.OpCodeError count == 0; '
              'ABS.'}]

UNIT = "unit test (SDD section 8)"
SYSTEM_REQS = {}
for t in TESTS:
    for c in t["covers"]:
        SYSTEM_REQS.setdefault(c, []).append(t["id"])
NOTES = {
 "REQ-CamMgr-002": "Integration test CM-1 (test/component: the captured USB bytes parse as GenCP 1.0 and USB3 Vision 1.0); no system test reads the bus.",
 "REQ-CamMgr-032": "Integration test CM-1 (test/component) and the CameraSimulator plan's L2-1, which dumps and compares the control trace.",
 "REQ-CamMgr-007": "No system test: L2-6 sets the values while capture is stopped; the set during a sequence is the unit test `ParameterDuringCapture`.",
 "REQ-CamMgr-013": "L2-1 checks the stop of twelve slots, L2-19 the stop of two slots while ten go on; the unit tests cover the cases.",
 "REQ-CamMgr-016": "L2-1 reads the slot states before and after the stop, L2-19 after a stop of two slots, L2-21 and L5-9 the faulted state of slots without a camera.",
 "REQ-CamMgr-017": "Waiver of the second system test: a start that is not acknowledged can be made on this bench by `ACK_TIMEOUT` of 1 ms only, which is L5-2 (supplementary evidence). The ground cannot delay `AcquisitionStart` alone, so the time-out seen is that of the first control exchange (`ControlFailed`, project amendment A10); the `AcquisitionStart` case is a unit test.",
 "REQ-CamMgr-018": "Waiver of the second system test: a stream with no image can be made on this bench by trigger mode without a trigger only, which is L5-2 (supplementary evidence, with the time of the fault); the tick counts are the unit tests `ImageTimeoutAtTickPeriods` and `TicksBeforeArmNotCounted`.",
 "REQ-CamMgr-019": "Waiver of the second system test: a disconnect during capture is made by killing a simulator, which is L5-1 (supplementary evidence); the camera of slot 0 is not unplugged in a run. Read errors are unit tests.",
 "REQ-CamMgr-023": "Waiver of the second system test: byte equality needs the image the simulator made, which the final-state check of L7-1 alone regenerates (supplementary evidence). L7-1 compares each transmitted simulator product with the image the simulator made; L2-3 checks size and format of every product of the camera; byte equality at the component is CM-2 (test/component).",
 "REQ-CamMgr-043": "L2-1, stop answered within 2 s by all twelve slots at the coordinator; L2-19, by the two slots of a stop of selected slots (the 1500 ms of one slot is the unit test).",
 "REQ-CamMgr-020": "L2-21 (slots 10 and 11 without a simulator) and L5-9 (no camera on any slot, the USB3 slot included): `CameraOpenFailed` and the slot faulted.",
 "REQ-CamMgr-050": "L2-21 and L5-9: the deployment starts and answers commands with slots that have no camera; the slot idle at startup is the unit test `UnfittedSlotStartup`.",
 "REQ-CamMgr-051": "L2-1 and L7-1: slots 10 and 11 store products that carry their slot numbers.",
 "REQ-CamMgr-046": "L3-2, first product within 30 s of the process start; L2-21, capturing and faulted reports of twelve slots after one start; the budget of waits is unit-tested and CM-3 measures the start time.",
 "REQ-CamMgr-049": "Integration test CM-3 (test/component): a ping answered within 1500 ms during a failed USB3 open; no system test times one slot.",
 "REQ-CamMgr-055": "Integration test CM-3 (test/component) and unit test `OpenWaitBounded`; on the bench a failed open returns at once, so no system test reaches the wait limit.",
}
requirements = {}
WAIVED = {"REQ-CamMgr-017", "REQ-CamMgr-018", "REQ-CamMgr-019", "REQ-CamMgr-023"}
for i in range(1, 56):
    r = "REQ-CamMgr-%03d" % i
    tests = SYSTEM_REQS.get(r, [])
    requirements[r] = {"tests": tests, "verification": (", ".join(tests) + " + unit test") if (tests and r not in WAIVED) else UNIT,
                       "note": NOTES.get(r, "" if tests else "Verified by unit test, component test or inspection in the SDD; no system test.")}
requirements["REQ-CamMgr-042"]["verification"] = "inspection"
requirements["REQ-CamMgr-034"]["verification"] = "L2-2, L2-3"

plan = dict(
 name="Blackfly CameraManager — component plan",
 uut="Blackfly.CameraManager (lestarch-autobot/fprime-devices, Blackfly/CameraManager), twelve instances camera0 to camera11 of the Ldc deployment, ticked at 100 ms",
 **TOP,
 coverage={"ut": {"lines_min": 95}, "system": {"lines_min": 75},
           "not_covered_ack": ["Error branches of the USB3 transport that need a bus fault (unit tests with a transport stub cover them).",
                               "Unit-test lines below the 95 percent of the plan: named in docs/ledger.md (release lane)."],
           "rationale": "Baselines of the test design skill, as in the system plan. The system figure is over this component's sources as built into the Ldc deployment."},
 scope=["- UUT: `Blackfly.CameraManager`, SHAs in the manifest, as the twelve camera instances of the Ldc deployment (Delta 2), on its 10 Hz capture rate group.",
        "- Bench: the LDC box as the system plan sets it up: slot 0 the working, lens-capped camera (serial 01908168) over USB3, slots 1 to 11 CameraSimulator processes over local sockets. L2-21 restarts the bench without the simulators of slots 10 and 11, L5-9 with no simulator and the USB port of slot 0's camera unbound (the project's bench actions `restart_no_camera_10_11` and `restart_no_camera_all`). Fault bench (L5-1 only): slot 1 on the broken camera.",
        "- Flight-like limits: those of the system plan (4 GB scope, all threads capped at 1.9 GHz).",
        "- Out of scope: every requirement the SDD verifies by unit test, component test (CM-1 to CM-3) or inspection only."],
 entry_gates=["- The image boots on the LDC box and the marker command returns through the ground system (system plan, L0).",
              "- The component's unit tests pass at the manifest SHA.",
              "- Image, simulator and dictionary built from the manifest SHAs."],
 levels=["L0 provenance and feasibility · L2 functional · L3 persistence and reboot · L5 fault paths · L7 final state. No L4 (load is L2-3 and the system plan's) and no L6 of its own (a refused command is the command dispatcher's; refused parameter values are unit-tested)."],
 final_state={"accepted_evidence": "L7-1: stored product files on the image drive and their copies in the ground system's directory",
              "rationale": "Read from the file system, outside the component's telemetry."},
 requirements=requirements,
 not_covered=["- Two or more hardware cameras streaming at once: one camera streams on this bench.",
              "- Requirements verified by unit test, component test or inspection only in the SDD."],
 decision_log=["1. designer — the system tests of this component are the L tests of its SDD, which are tests of the system plan; markers, restart actions and ground system are those of the system plan.",
               "2. release lane — each test keeps the procedure and every check of the project's test of the same id, so a check of another component's behaviour in it (storage, transmission, JPEG) is kept and not weakened.",
               "3. release lane — the named checks a test function declares are listed in the evidence line of its entry, with the source of a tolerance in its rationale lines.",
               "4. release lane — planted faults of this plan change a command to a CameraManager instance or the enable mask; one vector per fault.",
               "5. designer, Delta 2 — L2-1 and L7-1 are the project's twelve-slot tests; L2-19, L2-21 and L5-9 are added. In L2-21 and L5-9 the project's check of an event `SlotFaulted` on the camera instances is replaced by `CameraOpenFailed` of the camera and `SlotFaulted(slot)` of the coordinator, because CameraManager has no `SlotFaulted` event; confirmed by interface ruling R-31 of the project.",
               "6. designer, Delta 2 — the tick period of 100 ms: L5-2 judges the time of the image timeout on the 10 Hz rate group (`ImageTimeout` 4.9 to 5.3 s after `CaptureStarted` with `IMAGE_TIMEOUT` 5000 ms), so a timeout counted at another period fails; the unit tests `ImageTimeoutAtTickPeriods`, `TicksBeforeArmNotCounted` and `TickFloodWhileBusy` judge the tick count and the queue.",
               "7. designer, Delta 2, review round 1 — REQ-CamMgr-017, -018, -019 and -023 carry the waiver of the second system test in the form of the design skill (`verification` names no test; the one system test is supplementary). L7-1 runs every slot at 1 frame/s (294 MB/s) where the project's test runs slot 0 at 3 frames/s (343 MB/s with twelve slots). L2-1 keeps the project's twelve rates; its load is stated in its rationale and not measured. `final_one_slot_off` declares the packet-list predicate it fails."],
 tests=TESTS)
json.dump(plan, open("plan.json", "w"), indent=1, ensure_ascii=False); open("plan.json", "a").write("\n")
print(len(TESTS), "tests")
