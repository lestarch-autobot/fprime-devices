"""L2-3 of the CameraManager component plan (../plan.json; the project's system test of this id, markers and requirements changed): Full rate on the USB3 slot."""
import pytest

import ldc
from ldc import bracket


@pytest.mark.req("REQ-CamMgr-001", "REQ-CamMgr-023", "REQ-CamMgr-034")
def test_L2_3(window, send, bench, check, require):
    with window(840, 841):
        require("STD")
        send("cameraCoordinator.SET_ENABLE_MASK", [0x001])
        send("camera0.FRAME_RATE_PRM_SET", [15.0])
        send("cameraCoordinator.START_CAPTURE", [])
        bench.wait(62)
        send("cameraCoordinator.STOP_CAPTURE", [])
        bench.action("products")
        send("camera0.FRAME_RATE_PRM_SET", [1.0])
        check("slot 0 products in the first 60 s >= 900", ldc.products_in_first(0, 60, 900))
        check("per slot: mean capture interval within 5 percent of 1/rate", ldc.interval({0: 15.0}, stored_only=True))
        check("slot 0 camera block ids continuous", ldc.block_ids_continuous(0))
        check("delta(camera0.ImagesDropped) == 0")
        check("every slot 0 product is 5320 x 4600 BayerRG8", ldc.geometry(0))
        check("event cmdDisp.OpCodeError count == 0")
        check("ABS")
