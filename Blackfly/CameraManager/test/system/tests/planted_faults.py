"""Planted-fault bodies of the CameraManager component plan (fth draws from them; the menu is generated)."""
from fth.registry import planted_fault

MASK = "cameraCoordinator.SET_ENABLE_MASK"
INTERVAL = "per slot: mean capture interval within 5 percent of 1/rate"
L2_1 = ["product files stored by slots == 12", "last(cameraCoordinator.EnabledMask) == 0xFFF",
        "cameraCoordinator.SlotStates: twelve slots CAPTURING before the stop and IDLE after it",
        "every packet id of the packet list received, and no other id"]  # slot 11 never captures: no packet of its camera
L7_1 = ["product files stored by slots == 12", "event imageSender.RequestDone(sent=24, failed=0) count == 1",
        "ground files == stored products of the selection, byte-identical",
        "final state: each sent simulator product equals the image regenerated from its slot, index and simulator-log time",
        "every dictionary channel of the packet list has a ground sample"]  # slot 11 never captures after the restart


@planted_fault("mask_one_short", applies_to=["L2-1"], fails={"L2-1": L2_1},
               cls="stimulus", mechanism="SET_ENABLE_MASK sent with bit 11 cleared")
def mask_one_short(test_id, command_name, args):
    if command_name == MASK:
        return [args[0] & 0x7FF]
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
               mechanism="slot 11 disabled after the mask command, so the final sequence holds eleven slots")
def final_one_slot_off(test_id, command_name, args):
    if command_name == MASK:
        return [(command_name, list(args)), ("cameraCoordinator.ENABLE_SLOT", [11, False])]
    return None


L2_19 = ["slots 1 and 3: newest capture time <= t(STOP_SLOTS dispatched) + 2 s",
         "cameraCoordinator.SlotStates: slots 1 and 3 IDLE within 2 s of STOP_SLOTS, the other ten CAPTURING until STOP_CAPTURE"]
# a slot left out of the mask is DISABLED, not IDLE, in the sample before the start
BEFORE = "W1: cameraCoordinator.SlotStates before START_CAPTURE: twelve slots IDLE"
L2_21 = ["W1: event camera10.CameraOpenFailed count == 1 and event camera11.CameraOpenFailed count == 1",
         "W1: event cameraCoordinator.SlotFaulted count == 2, slots 10 and 11, severity WARNING_HI",
         "W1: event camera10.CameraOpenFailed and event camera11.CameraOpenFailed severity WARNING_HI",
         "W1: last(camera10.State) == FAULTED and last(camera11.State) == FAULTED",
         "W1: cameraCoordinator.SlotStates: slots 10 and 11 FAULTED, slots 0 to 9 CAPTURING before the stop",
         BEFORE]
L5_9 = ["W1: events camera0.CameraOpenFailed to camera11.CameraOpenFailed count == 1 each",
        "W1: event cameraCoordinator.SlotFaulted count == 12, one per slot",
        "W1: events camera0.CameraOpenFailed to camera11.CameraOpenFailed severity WARNING_HI",
        "W1: last(camera0.State) to last(camera11.State) == FAULTED",
        "W1: cameraCoordinator.SlotStates: twelve slots FAULTED",
        BEFORE]


@planted_fault("stop_one_slot_only", applies_to=["L2-19"], fails={"L2-19": L2_19},
               cls="stimulus", mechanism="cameraCoordinator.STOP_SLOTS sent with mask 0x002 instead of 0x00A, so slot 3 goes on capturing")
def stop_one_slot_only(test_id, command_name, args):
    if test_id == "L2-19" and command_name == "cameraCoordinator.STOP_SLOTS":
        return [args[0] & 0x002]
    return None


@planted_fault("unfitted_not_enabled", applies_to=["L2-21"], fails={"L2-21": L2_21},
               cls="stimulus", mechanism="SET_ENABLE_MASK sent with bits 10 and 11 cleared, so the slots without a camera are never started")
def unfitted_not_enabled(test_id, command_name, args):
    if test_id == "L2-21" and command_name == MASK:
        return [args[0] & 0x3FF]
    return None


@planted_fault("none_one_not_enabled", applies_to=["L5-9"], fails={"L5-9": L5_9},
               cls="stimulus", mechanism="SET_ENABLE_MASK sent with bit 0 cleared, so slot 0 is never started and is not faulted")
def none_one_not_enabled(test_id, command_name, args):
    if test_id == "L5-9" and command_name == MASK:
        return [args[0] & 0xFFE]
    return None
