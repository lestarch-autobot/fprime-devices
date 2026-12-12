"""L0-1 of the CameraSimulator component plan (../plan.json); needs the assembled Ldc deployment."""
import pytest

from camsim_sys import bracket, library_version, logs_clean, simulator_binaries, simulators_ran, versions

SIMULATORS = list(range(1, 12))


@pytest.mark.req("REQ-CamSim-001", "REQ-CamSim-026")
def test_L0_1(window, send, bench, check, require):
    with window(700, 701):
        require("STD")
        bench.action("restart")
        bench.action("provenance")
        send("version.VERSION", ["ALL"])
        bracket(bench)
        bench.action("camsim_provenance")
        bench.action("camsim_logs")
        check("ABS")
        check("version events == manifest describe strings", versions)
        check("LibraryVersions event == describe string of the fprime-devices checkout", library_version)
        check("simulator program of slots 1 to 11 == simulator file of uut == SIMULATOR_SHA256 of tests/camsim_sys.py", simulator_binaries(SIMULATORS))
        check("simulator logs of slots 1 to 11 begin with the START line of this restart", simulators_ran(SIMULATORS))
        check("simulator logs of slots 1 to 11: no REJECTED, UNMODELLED, late-frame, FAULT or CLIENT BACKLOG line",
              logs_clean(SIMULATORS))
