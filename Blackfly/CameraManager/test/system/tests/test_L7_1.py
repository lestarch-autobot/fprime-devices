"""L7-1 of the CameraManager component plan (../plan.json; the project's system test of this id, markers and requirements changed): Final state for independent check."""
import pytest

import ldc
from ldc import bracket


@pytest.mark.req("REQ-CamMgr-012", "REQ-CamMgr-022", "REQ-CamMgr-023")
def test_L7_1(window, send, bench, check, require):
    with window(910, 911):
        require("both markers present")
        bench.action("restart")
        check("the flight software booted once in this window", ldc.booted_once)

    with window(911, 912):
        require("STD")
        require("ground packet rows: no gap in the per-APID sequence counts since the test began", ldc.no_sequence_gap)
        bench.action("provenance")
        send("jpegGenerator.AUTO_PRM_SET", [True])
        send("cameraCoordinator.SET_ENABLE_MASK", [0x3FF])
        send("camera0.FRAME_RATE_PRM_SET", [3.0])
        send("cameraCoordinator.START_CAPTURE", [])
        bench.wait(20)
        send("cameraCoordinator.STOP_CAPTURE", [])
        bench.wait_channel("jpegGenerator.Backlog", 0, 1800)
        send("jpegGenerator.AUTO_PRM_SET", [False])
        send("camera0.FRAME_RATE_PRM_SET", [1.0])
        seq = ldc.sequence_of(bench.action("products"))
        send("imageSender.SEND_BY_INDEX", ["RAW", 0x3FF, seq, 0, 1])
        bench.wait_event("imageSender.RequestDone", 600)
        bench.action("simulator_logs")
        bench.action("ground_files")
        bench.action("ground_packets")
        bench.action("memory_peak")
        check("product files stored by slots == 10", ldc.stored_slots(range(10)))
        check("slot 0 products in the first 20 s >= 57", ldc.products_in_first(0, 20, 57))
        check("provenance row: VmHWM of the flight software process <= 4000000000 bytes and oom_kill of its control group == 0, in every boot since the bench started", ldc.memory_peak)
        check("JPEG files + delta(jpegGenerator.Skipped) == RAW files of the sequence", ldc.jpeg_plus_skipped)
        check("event imageSender.RequestDone(sent=20, failed=0) count == 1",
              ldc.event_count("imageSender.RequestDone", 1, sent=20, failed=0))
        check("ground files == stored products of the selection, byte-identical", ldc.ground_identical(count=20, slots=list(range(10)), indexes=(0, 1)))
        check("provenance row: NEEDED entries of the binary (readelf -d) are a subset of libusb-1.0, libstdc++, libgcc_s, libm, libc",
              ldc.provenance_needed)
        check("provenance row: every library in /proc/<pid>/maps is one of those, the loader, the vdso, or in the ldd closure of libusb-1.0",
              ldc.provenance_maps)
        check("every dictionary channel of the packet list has a ground sample", ldc.packet_channels)
        check("final state: each sent simulator product equals the image regenerated from its slot, index and simulator-log time",
              ldc.simulator_regenerated(18))
        check("event cmdDisp.OpCodeError count == 0", ldc.no_opcode_error)
        check("ABS")
