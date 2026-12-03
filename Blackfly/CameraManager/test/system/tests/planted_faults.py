"""Planted-fault bodies of the CameraManager component plan (fth draws from them; the menu is generated)."""
from fth.registry import planted_fault

MASK = "cameraCoordinator.SET_ENABLE_MASK"
INTERVAL = "per slot: mean capture interval within 5 percent of 1/rate"
L2_1 = ["product files stored by slots == 10", "last(cameraCoordinator.EnabledMask) == 0x3FF",
        "cameraCoordinator.SlotStates: ten slots CAPTURING before the stop and IDLE after it",
        "every packet id of the packet list received, and no other id"]  # slot 9 never captures: no packet of its camera
L7_1 = ["product files stored by slots == 10", "event imageSender.RequestDone(sent=20, failed=0) count == 1",
        "ground files == stored products of the selection, byte-identical",
        "final state: each sent simulator product equals the image regenerated from its slot, index and simulator-log time"]


@planted_fault("mask_one_short", applies_to=["L2-1"], fails={"L2-1": L2_1},
               cls="stimulus", mechanism="SET_ENABLE_MASK sent with bit 9 cleared")
def mask_one_short(test_id, command_name, args):
    if command_name == MASK:
        return [args[0] & 0x1FF]
    return None


@planted_fault("rate_four", applies_to=["L2-2"], fails={"L2-2": [INTERVAL]},
               cls="stimulus", mechanism="camera3.FRAME_RATE_PRM_SET sent with 4.0 instead of 5.0")
def rate_four(test_id, command_name, args):
    if command_name == "camera3.FRAME_RATE_PRM_SET" and args[0] == 5.0:
        return [4.0]
    return None


@planted_fault("rate_fourteen", applies_to=["L2-3"], fails={"L2-3": ["slot 0 products in the first 60 s >= 900", INTERVAL]},
               cls="stimulus", mechanism="camera0.FRAME_RATE_PRM_SET sent with 14.0 instead of 15.0")
def rate_fourteen(test_id, command_name, args):
    if command_name == "camera0.FRAME_RATE_PRM_SET" and args[0] == 15.0:
        return [14.0]
    return None


@planted_fault("gain_three", applies_to=["L2-6"], fails={"L2-6": ["last(camera4.Gain) within 0.1 of 6.0"]},
               cls="stimulus", mechanism="camera4.GAIN_PRM_SET sent with 3.0 instead of 6.0")
def gain_three(test_id, command_name, args):
    if command_name == "camera4.GAIN_PRM_SET" and args[0] == 6.0:
        return [3.0]
    return None


@planted_fault("saved_gain_one", applies_to=["L3-1"], fails={"L3-1": ["W2: last(camera5.Gain) within 0.1 of 3.0"]},
               cls="stimulus", mechanism="camera5.GAIN_PRM_SET sent with 1.0 instead of 3.0 before the save")
def saved_gain_one(test_id, command_name, args):
    if command_name == "camera5.GAIN_PRM_SET" and args[0] == 3.0:
        return [1.0]
    return None


@planted_fault("ack_timeout_long", applies_to=["L5-2"],
               fails={"L5-2": ["event camera0.ControlFailed count == 1", "event cameraCoordinator.SlotFaulted(slot=0) count == 2",
                               "slot 0 stores no product in the first two sequences"]},
               cls="stimulus", mechanism="camera0.ACK_TIMEOUT_PRM_SET sent with 1000 ms instead of 1 ms, so the first start is acknowledged")
def ack_timeout_long(test_id, command_name, args):
    if command_name == "camera0.ACK_TIMEOUT_PRM_SET" and args[0] == 1:
        return [1000]
    return None


@planted_fault("final_one_slot_off", applies_to=["L7-1"], fails={"L7-1": L7_1},
               cls="uut-state", kind="insert",
               mechanism="slot 9 disabled after the mask command, so the final sequence holds nine slots")
def final_one_slot_off(test_id, command_name, args):
    if command_name == MASK:
        return [(command_name, list(args)), ("cameraCoordinator.ENABLE_SLOT", [9, False])]
    return None
