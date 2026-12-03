"""L3-1 of the CameraManager component plan (../plan.json; the project's system test of this id, markers and requirements changed): Parameters across reboot."""
import pytest

import ldc
from ldc import bracket


@pytest.mark.req("REQ-CamMgr-006", "REQ-CamMgr-008")
def test_L3_1(window, send, bench, check, require):
    with window(860, 861):
        require("STD")
        send("camera5.GAIN_PRM_SET", [3.0])
        send("camera5.GAIN_PRM_SAVE", [])
        send("cameraCoordinator.SET_ENABLE_MASK", [0x120])
        send("cameraCoordinator.ENABLED_MASK_PRM_SAVE", [])
        send("prmDb.PRM_SAVE_FILE", [])
        now = bench.action("ground_time")
        send("timeSync.TIME_SYNC", [ldc.first(now, "now_s"), ldc.first(now, "now_us")])
        send("cmdDisp.CMD_NO_OP", [])
        check("W1: event time tags == J2000 time of the ground_time row + time since it, within 1 s",
              ldc.time_follows_ground(0))
    with window(861, 862):
        require("both markers present")
        bench.action("restart")
        check("the flight software booted once in this window", ldc.booted_once)

    with window(862, 863):
        require("STD")
        bracket(bench)
        send("cameraCoordinator.START_CAPTURE", [])
        bench.wait(5)
        send("cameraCoordinator.STOP_CAPTURE", [])
        bracket(bench)
        send("camera5.GAIN_PRM_SET", [0.0])
        send("camera5.GAIN_PRM_SAVE", [])
        send("cameraCoordinator.SET_ENABLE_MASK", [0x000])
        send("cameraCoordinator.ENABLED_MASK_PRM_SAVE", [])
        send("prmDb.PRM_SAVE_FILE", [])
        check("W2: every event time tag is in the boot time base", ldc.time_base(1))
        check("W2: first(cameraCoordinator.EnabledMask) == 0x120", ldc.first_equals("cameraCoordinator.EnabledMask", 0x120))
        check("W2: last(camera5.Gain) within 0.1 of 3.0", ldc.last_within("camera5.Gain", 3.0, 0.1))
        check("W2: cameraCoordinator.SlotStates: slots 5 and 8 CAPTURING, all others DISABLED", ldc.slot_states_during({5, 8}))
        check("event cmdDisp.OpCodeError count == 0", ldc.no_opcode_error)
        check("ABS")
