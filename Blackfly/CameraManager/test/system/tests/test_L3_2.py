"""L3-2 of the CameraManager component plan (../plan.json; the project's system test of this id, markers and requirements changed): Capture on boot."""
import pytest

import ldc
from ldc import bracket


@pytest.mark.req("REQ-CamMgr-012", "REQ-CamMgr-046")
def test_L3_2(window, send, bench, check, require):
    with window(870, 871):
        require("STD")
        send("cameraCoordinator.SET_ENABLE_MASK", [0x003])
        send("cameraCoordinator.START_CAPTURE", [])
        bench.wait(5)
        send("cameraCoordinator.STOP_CAPTURE", [])
        bench.action("products")
        send("cameraCoordinator.ENABLED_MASK_PRM_SAVE", [])
        send("cameraCoordinator.CAPTURE_ON_BOOT_PRM_SET", [True])
        send("cameraCoordinator.CAPTURE_ON_BOOT_PRM_SAVE", [])
        send("prmDb.PRM_SAVE_FILE", [])
        now = bench.action("ground_time")
        send("timeSync.TIME_SYNC", [ldc.first(now, "now_s"), ldc.first(now, "now_us")])
        check("no command of this window answered with an error", ldc.window_clean)

    with window(871, 872):
        require("both markers present")
        bench.action("restart")
        check("the flight software booted once in this window", ldc.booted_once)

    with window(872, 873):
        require("STD")
        bench.wait(40)
        send("cameraCoordinator.STOP_CAPTURE", [])
        seq = ldc.sequence_of(bench.action("products"))
        send("imageSender.SEND_BY_INDEX", ["RAW", 0x003, seq, 0, 2])
        bench.wait_event("imageSender.RequestDone", 300)
        send("cameraCoordinator.CAPTURE_ON_BOOT_PRM_SET", [False])
        send("cameraCoordinator.CAPTURE_ON_BOOT_PRM_SAVE", [])
        send("cameraCoordinator.SET_ENABLE_MASK", [0x000])
        send("cameraCoordinator.ENABLED_MASK_PRM_SAVE", [])
        send("prmDb.PRM_SAVE_FILE", [])
        bench.action("ground_files")
        check("R: event cameraCoordinator.CaptureStarted count == 1 with no START_CAPTURE dispatched",
              ldc.restart_started_capture("R", "W2"))
        check("first product file modification time - process start time of the restart row <= 30 s",
              ldc.first_product_within(30))
        check("W2: every event time tag is in the boot time base", ldc.time_base(1))
        check("W2: sequence > sequence of W1", ldc.sequence_after("W1", ["R", "W2"]))
        check("W2: ground file count == 6", ldc.ground_count(6))
        check("W2: ground files == stored products of the selection, byte-identical", ldc.ground_identical(slots=[0, 1], indexes=(0, 2)))
        check("event cmdDisp.OpCodeError count == 0", ldc.no_opcode_error)
        check("ABS")
