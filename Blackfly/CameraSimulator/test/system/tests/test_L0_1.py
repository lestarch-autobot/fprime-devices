"""L0-1 of the CameraSimulator component plan (../plan.json); needs the assembled Ldc deployment."""
import pytest

from camsim_sys import bracket, logs_clean, simulators_ran, versions

SIMULATORS = list(range(1, 10))


@pytest.mark.req("REQ-CamSim-001", "REQ-CamSim-026")
def test_L0_1(window, send, bench, check, require):
    with window(700, 701):
        require("STD")
        bench.action("restart")
        bench.action("provenance")
        send("version.VERSION", ["ALL"])
        bracket(bench)
        bench.action("camsim_logs")
        check("ABS")
        check("event cameraCoordinator.SlotFaulted count == 0")
        check("version events == manifest describe strings", versions)
        check("simulator logs of slots 1 to 9 begin with their START line", simulators_ran(SIMULATORS))
        check("simulator logs of slots 1 to 9: no REJECTED, UNMODELLED, late-frame, FAULT or CLIENT BACKLOG line",
              logs_clean(SIMULATORS, idle=True))
