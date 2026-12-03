"""L5-1 of the CameraManager component plan (../plan.json; the project's system test of this id, markers and requirements changed): Slot fault isolation."""
import pytest

import ldc
from ldc import bracket


@pytest.mark.req("REQ-CamMgr-019", "REQ-CamMgr-021")
def test_L5_1(window, send, bench, check, require):
    with window(890, 891):
        require("both markers present")
        bench.action("restart_fault_bench")
        check("the flight software booted once in this window", ldc.booted_once)

    with window(891, 892):
        require("STD")
        send("cameraCoordinator.SET_ENABLE_MASK", [0x00F])
        send("cameraCoordinator.START_CAPTURE", [])
        bench.wait(10)
        bench.action("simulator_kill_2")
        bench.wait(62)
        send("cameraCoordinator.STOP_CAPTURE", [])
        bench.action("simulator_start_2")
        send("cameraCoordinator.START_CAPTURE", [])
        bench.wait(10)
        send("cameraCoordinator.STOP_CAPTURE", [])
        bracket(bench)
        bench.action("products")
        check("event cameraCoordinator.SlotFaulted(slot=1) count >= 1",
              ldc.event_count("cameraCoordinator.SlotFaulted", 1, ">=", slot=1))
        check("event camera2.CameraDisconnected count == 1")
        check("event cameraCoordinator.SlotFaulted(slot=2) count == 1", ldc.event_count("cameraCoordinator.SlotFaulted", 1, slot=2))
        check("cameraCoordinator.SlotStates: slots 1 and 2 FAULTED in the first sequence", ldc.faulted_in_first([1, 2]))
        check("slots 0 and 3: mean capture interval within 5 percent of 1/rate", ldc.interval({0: 1.0, 3: 1.0}, nth=0))
        check("slots 0 and 3: image indexes 0..n-1 with no gap", ldc.no_gap([0, 3], nth=0))
        check("slot 2 stores products in the second sequence", ldc.slot_stores(2, nth=1))
        check("slot 1 state in the second sequence is CAPTURING, or FAULTED with a new cameraCoordinator.SlotFaulted(slot=1) event",
              ldc.slot1_second_sequence)
        check("event cmdDisp.OpCodeError count == 0")
        check("ABS")
    with window(892, 893):
        require("both markers present")
        bench.action("restart")
        check("the flight software booted once in this window", ldc.booted_once)
