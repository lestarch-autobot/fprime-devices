"""L3-4 of the CameraManager component plan (../plan.json; the project's system test of this id, markers and requirements changed): Power-off during capture and transmit."""
import pytest

import ldc
from ldc import bracket


@pytest.mark.req("REQ-CamMgr-012")
def test_L3_4(window, send, bench, check, require):
    with window(880, 881):
        require("STD")
        send("cameraCoordinator.SET_ENABLE_MASK", [0x001])
        send("cameraCoordinator.ENABLED_MASK_PRM_SAVE", [])
        send("cameraCoordinator.CAPTURE_ON_BOOT_PRM_SET", [True])
        send("cameraCoordinator.CAPTURE_ON_BOOT_PRM_SAVE", [])
        send("prmDb.PRM_SAVE_FILE", [])
        send("camera0.FRAME_RATE_PRM_SET", [15.0])
        send("cameraCoordinator.START_CAPTURE", [])
        bench.wait(5)
        seq = ldc.sequence_of(bench.action("products"))
        send("imageSender.SEND_BY_INDEX", ["RAW", 0x001, seq, 0, 50])
        check("no command of this window answered with an error", ldc.window_clean)

    with window(881, 882):
        require("both markers present")
        bench.action("kill")
        bench.action("restart")
        check("the flight software booted once in this window", ldc.booted_once)

    with window(882, 883):
        require("STD")
        require("kill row: at least one product file op" "en for writing in /proc/<pid>/fd", ldc.kill_had_open("RAW"))
        bench.wait(40)
        send("cameraCoordinator.STOP_CAPTURE", [])
        send("cameraCoordinator.CAPTURE_ON_BOOT_PRM_SET", [False])
        send("cameraCoordinator.CAPTURE_ON_BOOT_PRM_SAVE", [])
        send("cameraCoordinator.SET_ENABLE_MASK", [0x000])
        send("cameraCoordinator.ENABLED_MASK_PRM_SAVE", [])
        send("prmDb.PRM_SAVE_FILE", [])
        bench.action("products")
        check("each file op" "en for writing at the kill is absent after startup", ldc.killed_files_absent)
        check("every file of this boot's directory at the kill that the journal of ImageCatalog held is present after startup with the same hash",
              ldc.killed_journaled_same)
        check("files of this boot's directory removed at startup <= files op" "en at the kill + files closed in its last 1.0 s, and == removed of the one event imageCatalog.StoreOpened of R",
              ldc.killed_removed_bounded("R"))
        check("W2: event imageSender.ProductSent count == 0", ldc.event_count("imageSender.ProductSent", 0))
        check("R: event cameraCoordinator.CaptureStarted count == 1 with no START_CAPTURE dispatched",
              ldc.restart_started_capture("R", "W2"))
        check("W2: sequence > sequence of W1", ldc.sequence_after("W1", ["R", "W2"]))
        check("first product file modification time - process start time of the restart row <= 30 s",
              ldc.first_product_within(30))
        check("event cmdDisp.OpCodeError count == 0", ldc.no_opcode_error)
        check("ABS")
