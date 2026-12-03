"""L5-2 of the CameraManager component plan (../plan.json; the project's system test of this id, markers and requirements changed): Camera does not acknowledge or stays silent."""
import pytest

import ldc
from ldc import bracket


@pytest.mark.req("REQ-CamMgr-017", "REQ-CamMgr-018", "REQ-CamMgr-021")
def test_L5_2(window, send, bench, check, require):
    with window(900, 901):
        require("STD")
        send("cameraCoordinator.SET_ENABLE_MASK", [0x009])
        send("camera0.ACK_TIMEOUT_PRM_SET", [1])
        send("cameraCoordinator.START_CAPTURE", [])
        bench.wait(62)
        send("cameraCoordinator.STOP_CAPTURE", [])
        send("camera0.ACK_TIMEOUT_PRM_SET", [1000])
        send("camera0.TRIGGER_MODE_PRM_SET", ["On"])
        send("camera0.TRIGGER_SOURCE_PRM_SET", ["Line0"])
        send("cameraCoordinator.START_CAPTURE", [])
        bench.wait(62)
        send("cameraCoordinator.STOP_CAPTURE", [])
        send("camera0.TRIGGER_MODE_PRM_SET", ["Off"])
        send("camera0.TRIGGER_SOURCE_PRM_SET", ["Software"])
        send("cameraCoordinator.START_CAPTURE", [])
        bench.wait(5)
        send("cameraCoordinator.STOP_CAPTURE", [])
        bench.action("products")
        check("event camera0.ControlFailed count == 1")
        check("event camera0.ImageTimeout count == 1")
        check("event cameraCoordinator.SlotFaulted(slot=0) count == 2", ldc.event_count("cameraCoordinator.SlotFaulted", 2, slot=0))
        check("slot 0 stores no product in the first two sequences", ldc.slot_stores_none(0, [0, 1]))
        check("slot 3: mean capture interval within 5 percent of 1/rate in each sequence", ldc.interval_each({3: 1.0}, 3))
        check("slot 0 stores products in the third sequence", ldc.slot_stores(0, nth=2))
        check("event cmdDisp.OpCodeError count == 0")
        check("ABS")
