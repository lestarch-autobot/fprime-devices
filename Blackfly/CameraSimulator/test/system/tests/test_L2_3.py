"""L2-3 ImageContent of the CameraSimulator component plan (../plan.json); needs the assembled Ldc deployment."""
import pytest

from camsim_sys import (CAPTURE_S, STOP_S, bracket, characters_high, logs_clean, pairs_differ, products_of, simulators_ran,
                        stamps_read)

SLOTS = list(range(10))


@pytest.mark.req("REQ-CamSim-001", "REQ-CamSim-003", "REQ-CamSim-004", "REQ-CamSim-020", "REQ-CamSim-021",
                 "REQ-CamSim-023", "REQ-CamSim-026")
def test_L2_3(window, send, bench, check, require):
    with window(730, 731):
        require("STD")
        bench.action("restart_ten_simulators")
        send("cameraCoordinator.SET_ENABLE_MASK", [0x3FF])
        send("cameraCoordinator.START_CAPTURE", [])
        bench.wait(CAPTURE_S)
        send("cameraCoordinator.STOP_CAPTURE", [])
        bench.wait(STOP_S)
        bracket(bench)
        bench.action("camsim_products")
        bench.action("camsim_logs")
        check("ABS")
        check("event cameraCoordinator.SlotFaulted count == 0")
        check("event cameraCoordinator.CaptureStarted count == 1")
        check("simulator logs of slots 0 to 9 begin with their START line", simulators_ran(SLOTS))
        check("first and last stored product of each of slots 0 to 9 read", products_of(SLOTS))
        check("stamp read from each picture == product slot, block ID and camera timestamp in ms", stamps_read(SLOTS))
        check("stamp characters 64 pixels high or more", characters_high(SLOTS))
        check("first pictures of every pair of slots differ in 25 percent of pixels or more outside the stamp box",
              pairs_differ(SLOTS))
        check("simulator logs of slots 0 to 9: no REJECTED, UNMODELLED, late-frame, FAULT or CLIENT BACKLOG line",
              logs_clean(SLOTS))
