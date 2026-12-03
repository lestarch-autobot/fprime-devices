"""L2-6 of the CameraManager component plan (../plan.json; the project's system test of this id, markers and requirements changed): Camera parameters by command."""
import pytest

import ldc
from ldc import bracket


@pytest.mark.req("REQ-CamMgr-006", "REQ-CamMgr-007", "REQ-CamMgr-008")
def test_L2_6(window, send, bench, check, require):
    with window(850, 851):
        require("STD")
        send("camera0.EXPOSURE_TIME_PRM_SET", [20000.0])
        send("camera4.EXPOSURE_TIME_PRM_SET", [20000.0])
        send("camera0.GAIN_PRM_SET", [6.0])
        send("camera4.GAIN_PRM_SET", [6.0])
        send("cameraCoordinator.SET_ENABLE_MASK", [0x011])
        send("cameraCoordinator.START_CAPTURE", [])
        bench.wait(5)
        send("cameraCoordinator.STOP_CAPTURE", [])
        bench.action("products")
        bracket(bench)
        send("camera4.EXPOSURE_TIME_PRM_SET", [1000.0])
        send("camera0.GAIN_PRM_SET", [0.0])
        send("camera0.EXPOSURE_TIME_PRM_SET", [1000.0])
        send("camera4.GAIN_PRM_SET", [0.0])
        check("last(camera0.ExposureTime) within 1 percent of 20000.0", ldc.last_within("camera0.ExposureTime", 20000.0, 200.0))
        check("last(camera4.Gain) within 0.1 of 6.0", ldc.last_within("camera4.Gain", 6.0, 0.1))
        check("cameraCoordinator.SlotStates: slots 0 and 4 CAPTURING, all others DISABLED", ldc.slot_states_during({0, 4}))
        check("event cmdDisp.OpCodeError count == 0")
        check("ABS")
