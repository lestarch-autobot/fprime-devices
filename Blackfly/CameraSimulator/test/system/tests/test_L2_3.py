"""L2-3 ImageContent of the CameraSimulator component plan (../plan.json); needs the assembled Ldc deployment."""
import pytest

from camsim_sys import (CAPTURE_S, STOP_S, bracket, characters_high, logs_clean, pairs_differ, products_of, simulators_ran,
                        spoken_to, stamps_read)

SLOTS = list(range(12))


@pytest.mark.req("REQ-CamSim-001", "REQ-CamSim-003", "REQ-CamSim-004", "REQ-CamSim-020", "REQ-CamSim-021",
                 "REQ-CamSim-023", "REQ-CamSim-026")
def test_L2_3(window, send, bench, check, require):
    with window(730, 731):
        require("STD")
        bench.action("restart_twelve_simulators")
        send("cameraCoordinator.SET_ENABLE_MASK", [0xFFF])
        send("cameraCoordinator.START_CAPTURE", [])
        bench.wait(CAPTURE_S)
        send("cameraCoordinator.STOP_CAPTURE", [])
        bench.wait(STOP_S)
        bracket(bench)
        bench.action("camsim_products")
        bench.action("camsim_logs")
        check("ABS")
        check("simulator logs of slots 0 to 11 begin with the START line of this restart",
              simulators_ran(SLOTS, "restart_twelve_simulators"))
        check("first and last stored product of each of slots 0 to 11 read", products_of(SLOTS))
        check("stamp read from each picture == product slot, block ID and camera timestamp in ms", stamps_read(SLOTS))
        check("stamp characters measured in each picture 64 pixels high or more", characters_high(SLOTS))
        check("first pictures of every pair of slots differ in 25 percent of pixels or more outside the stamp box",
              pairs_differ(SLOTS))
        check("simulator logs of slots 0 to 11: no REJECTED, UNMODELLED, late-frame, FAULT or CLIENT BACKLOG line",
              logs_clean(SLOTS))
        check("simulator logs of slots 0 to 11: one MSG line or more", spoken_to(SLOTS))
