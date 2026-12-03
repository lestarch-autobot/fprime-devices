"""L2-1 of the CameraManager component plan (../plan.json; the project's system test of this id, markers and requirements changed): Ten-slot capture at ten rates."""
import pytest

import ldc
from ldc import bracket


@pytest.mark.req("REQ-CamMgr-001", "REQ-CamMgr-012", "REQ-CamMgr-013", "REQ-CamMgr-016", "REQ-CamMgr-022", "REQ-CamMgr-043")
def test_L2_1(window, send, bench, check, require):
    rates = {0: 1.0, 1: 1.0, 2: 1.0, 3: 1.0, 4: 1.0, 5: 1.2, 6: 1.4, 7: 1.6, 8: 1.8, 9: 2.0}
    with window(820, 821):
        require("STD")
        require("ground packet rows: no gap in the per-APID sequence counts since the test began", ldc.no_sequence_gap)
        send("camera0.FRAME_RATE_PRM_SET", [1.0])
        send("camera1.FRAME_RATE_PRM_SET", [1.0])
        send("camera2.FRAME_RATE_PRM_SET", [1.0])
        send("camera3.FRAME_RATE_PRM_SET", [1.0])
        send("camera4.FRAME_RATE_PRM_SET", [1.0])
        send("camera5.FRAME_RATE_PRM_SET", [1.2])
        send("camera6.FRAME_RATE_PRM_SET", [1.4])
        send("camera7.FRAME_RATE_PRM_SET", [1.6])
        send("camera8.FRAME_RATE_PRM_SET", [1.8])
        send("camera9.FRAME_RATE_PRM_SET", [2.0])
        send("cameraCoordinator.SET_ENABLE_MASK", [0x3FF])
        send("cameraCoordinator.START_CAPTURE", [])
        bench.wait(62)
        send("cameraCoordinator.STOP_CAPTURE", [])
        bracket(bench)
        bench.action("products")
        bench.action("ground_packets")
        bench.action("memory_peak")
        send("camera0.FRAME_RATE_PRM_SET", [1.0])
        send("camera1.FRAME_RATE_PRM_SET", [1.0])
        send("camera2.FRAME_RATE_PRM_SET", [1.0])
        send("camera3.FRAME_RATE_PRM_SET", [1.0])
        send("camera4.FRAME_RATE_PRM_SET", [1.0])
        send("camera5.FRAME_RATE_PRM_SET", [1.0])
        send("camera6.FRAME_RATE_PRM_SET", [1.0])
        send("camera7.FRAME_RATE_PRM_SET", [1.0])
        send("camera8.FRAME_RATE_PRM_SET", [1.0])
        send("camera9.FRAME_RATE_PRM_SET", [1.0])
        check("product files stored by slots == 10", ldc.stored_slots(range(10)))
        check("last(cameraCoordinator.EnabledMask) == 0x3FF")
        check("event cameraCoordinator.CaptureStarted count == 1")
        check("cameraCoordinator.SlotStates: ten slots CAPTURING before the stop and IDLE after it",
              ldc.slot_states_during(set(range(10)), after="IDLE"))
        check("per slot: mean capture interval within 5 percent of 1/rate", ldc.interval(rates, stored_only=True))
        check("per slot: image indexes 0..n-1 with no gap", ldc.no_gap(range(10), stored_only=True))
        check("per slot: newest capture time <= t(STOP_CAPTURE dispatched) + 2 s", ldc.newest_before_stop(range(10), stored_only=True))
        check("event cameraCoordinator.StopTimeout count == 0")
        check("event cameraCoordinator.CaptureStopped reason == ALL_REPORTED", ldc.stop_reason())
        check("every packet id of the packet list received, and no other id", ldc.packet_ids)
        check("provenance row: VmHWM of the flight software process <= 4000000000 bytes and oom_kill of its control group == 0, in every boot since the bench started", ldc.memory_peak)
        check("t(event cameraCoordinator.CaptureStopped) - t(cameraCoordinator.STOP_CAPTURE sent) <= 2 s")
        check("event cmdDisp.OpCodeError count == 0")
        check("ABS")
