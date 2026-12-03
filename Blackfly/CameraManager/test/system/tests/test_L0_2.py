"""L0-2 of the CameraManager component plan (../plan.json; the project's system test of this id, markers and requirements changed): Deployment provenance."""
import pytest

import ldc
from ldc import bracket


@pytest.mark.req("REQ-CamMgr-022")
def test_L0_2(window, send, bench, check, require):
    with window(810, 811):
        require("STD")
        bench.action("provenance")
        send("cameraCoordinator.SET_ENABLE_MASK", [0x004])
        send("cameraCoordinator.START_CAPTURE", [])
        bench.wait(5)
        send("cameraCoordinator.STOP_CAPTURE", [])
        bench.action("products")
        check("provenance row: Linux x86_64", ldc.provenance_platform)
        check("provenance row: NEEDED entries of the binary (readelf -d) are a subset of libusb-1.0, libstdc++, libgcc_s, libm, libc",
              ldc.provenance_needed)
        check("provenance row: every library in /proc/<pid>/maps is one of those, the loader, the vdso, or in the ldd closure of libusb-1.0",
              ldc.provenance_maps)
        check("every new product file is under the startup directory", ldc.new_files_under("root"))
        check("event cmdDisp.OpCodeError count == 0")
        check("ABS")
