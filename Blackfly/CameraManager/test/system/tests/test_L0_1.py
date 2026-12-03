"""L0-1 of the CameraManager component plan (../plan.json; the project's system test of this id, markers and requirements changed): Image identity and command round trip."""
import pytest

import ldc
from ldc import bracket


@pytest.mark.req("REQ-CamMgr-001")
def test_L0_1(window, send, bench, check, require):
    with window(800, 801):
        require("STD")
        require("ground packet rows: no gap in the per-APID sequence counts since the test began", ldc.no_sequence_gap)
        bench.action("provenance")
        bracket(bench)
        send("version.VERSION", ["ALL"])
        bench.wait(12)
        bracket(bench)
        bench.action("ground_packets")
        check("version events == manifest describe strings", ldc.versions)
        check("provenance row: Linux x86_64", ldc.provenance_platform)
        check("every packet id received is in the packet list", ldc.packet_ids_listed)
        check("ground decode errors == 0", ldc.decode_errors)
        check("event cmdDisp.OpCodeError count == 0")
        check("ABS")
