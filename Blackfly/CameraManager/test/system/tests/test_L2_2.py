"""L2-2 of the CameraManager component plan (../plan.json; the project's system test of this id, markers and requirements changed): Independent rates on two slots."""
import pytest

import ldc
from ldc import bracket


@pytest.mark.req("REQ-CamMgr-006", "REQ-CamMgr-034")
def test_L2_2(window, send, bench, check, require):
    with window(830, 831):
        require("STD")
        send("cameraCoordinator.SET_ENABLE_MASK", [0x000])
        send("cameraCoordinator.ENABLE_SLOT", [0, True])
        send("cameraCoordinator.ENABLE_SLOT", [3, True])
        send("camera0.FRAME_RATE_PRM_SET", [2.0])
        send("camera3.FRAME_RATE_PRM_SET", [5.0])
        send("cameraCoordinator.START_CAPTURE", [])
        bench.wait(62)
        send("cameraCoordinator.STOP_CAPTURE", [])
        bench.action("products")
        send("camera0.FRAME_RATE_PRM_SET", [1.0])
        send("camera3.FRAME_RATE_PRM_SET", [1.0])
        check("last(cameraCoordinator.EnabledMask) == 0x009")
        check("product files stored by slots == 2 (slots 0 and 3)", ldc.stored_slots([0, 3]))
        check("per slot: mean capture interval within 5 percent of 1/rate", ldc.interval({0: 2.0, 3: 5.0}, stored_only=True))
        check("per slot: newest capture time <= t(STOP_CAPTURE dispatched) + 2 s", ldc.newest_before_stop([0, 3], stored_only=True))
        check("event cameraCoordinator.StopTimeout count == 0")
        check("event cameraCoordinator.CaptureStopped reason == ALL_REPORTED", ldc.stop_reason())
        check("cameraCoordinator.SlotStates: slots 0 and 3 IDLE after the stop", ldc.slots_last([0, 3], "IDLE"))
        check("t(event cameraCoordinator.CaptureStopped) - t(cameraCoordinator.STOP_CAPTURE sent) <= 2 s")
        check("event cmdDisp.OpCodeError count == 0")
        check("ABS")
