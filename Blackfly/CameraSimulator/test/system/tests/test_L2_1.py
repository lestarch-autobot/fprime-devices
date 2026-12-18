"""L2-1 WireComparison of the CameraSimulator component plan (../plan.json); needs the assembled Ldc deployment."""
import pytest

from camsim_sys import (CAPTURE_S, STOP_S, bracket, frames_sent, logs_clean, no_leader_after_stop, products_whole,
                        same_size, spoken_to, start_within, trace_equals_file, trace_equals_slot)


@pytest.mark.req("REQ-CamSim-001", "REQ-CamSim-002", "REQ-CamSim-005", "REQ-CamSim-006", "REQ-CamSim-007",
                 "REQ-CamSim-011", "REQ-CamSim-013", "REQ-CamSim-014", "REQ-CamSim-016", "REQ-CamSim-026")
def test_L2_1(window, send, bench, check, require):
    with window(710, 711):
        require("STD")
        bench.action("restart")
        send("cameraCoordinator.SET_ENABLE_MASK", [0x002])
        send("cameraCoordinator.START_CAPTURE", [])
        bench.wait(CAPTURE_S)
        send("cameraCoordinator.STOP_CAPTURE", [])
        bench.wait(STOP_S)
        send("camera1.DUMP_CONTROL_TRACE", [])
        send("cameraCoordinator.SET_ENABLE_MASK", [0x001])
        send("cameraCoordinator.START_CAPTURE", [])
        bench.wait(CAPTURE_S)
        send("cameraCoordinator.STOP_CAPTURE", [])
        bench.wait(STOP_S)
        send("camera0.DUMP_CONTROL_TRACE", [])
        bracket(bench)
        bench.action("control_traces")
        bench.action("camsim_logs")
        bench.action("camsim_products")
        check("ABS")
        check("control trace of slot 1 == start-stop.trace of the reference camera", trace_equals_file(1))
        check("control trace of slot 1 == control trace of the camera of slot 0 in this test", trace_equals_slot(1, 0))
        check("simulator log of slot 1: no REJECTED, UNMODELLED, late-frame, FAULT or CLIENT BACKLOG line", logs_clean([1]))
        check("simulator log of slot 1: one MSG line or more", spoken_to([1]))
        check("AcquisitionStart of slot 1 in its control trace: pending, then success within 250 ms", start_within(1))
        check("first and last stored product of slot 1: pixel bytes == width x height x bits of the pixel format / 8",
              products_whole(1))
        check("first stored product of slot 0 and of slot 1: one width and height", same_size(0, 1))
        check("simulator log of slot 1: at least one FRAME line", frames_sent(1))
        check("simulator log of slot 1: no LEADER line after the AcquisitionStop acknowledgement", no_leader_after_stop(1))
