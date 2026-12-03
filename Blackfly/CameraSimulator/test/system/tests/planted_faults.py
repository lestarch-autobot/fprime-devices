"""Planted-fault bodies of the CameraSimulator component plan (fth draws from them; the menu is generated)."""
from fth.registry import planted_fault

MASK = "cameraCoordinator.SET_ENABLE_MASK"
T_FILE = "control trace of slot 1 == start-stop.trace of the reference camera"
T_LIVE = "control trace of slot 1 == control trace of the camera of slot 0 in this test"
FRAME = "simulator log of slot 1: at least one FRAME line"
LEADER = "simulator log of slot 1: no LEADER line after the AcquisitionStop acknowledgement"
START = "simulator log of slot 1: AcquisitionStart write answered with success"
STARTED = "event camera1.CaptureStarted count == 1"
STOPPED = "event camera1.CaptureStopped count == 1"
PRODUCTS = "first and last stored product of each of slots 0 to 9 read"
STAMPS = "stamp read from each picture == product slot, block ID and camera timestamp in ms"
HEIGHT = "stamp characters 64 pixels high or more"
CLEAN = "simulator log of slot 1: no REJECTED, UNMODELLED, late-frame, FAULT or CLIENT BACKLOG line"  # also: one message or more
CLEAN10 = "simulator logs of slots 0 to 9: no REJECTED, UNMODELLED, late-frame, FAULT or CLIENT BACKLOG line"
PAIRS = "first pictures of every pair of slots differ in 25 percent of pixels or more outside the stamp box"


@planted_fault("simulator_not_captured", applies_to=["L2-1"],
               fails={"L2-1": [STARTED, STOPPED, T_FILE, T_LIVE, CLEAN, FRAME, LEADER]},
               cls="stimulus", mechanism="the enable mask of the simulator's capture names slot 2 instead of slot 1, so the "
                                         "simulator of slot 1 is never started or stopped")
def simulator_not_captured(test_id, command_name, args):
    if command_name == MASK and args[0] == 0x002:
        return [0x004]
    return None


@planted_fault("parameters_not_started", applies_to=["L2-2"], fails={"L2-2": [STARTED, CLEAN, START]},
               cls="stimulus", mechanism="the enable mask names slot 2 instead of slot 1, so the simulator holding the "
                                         "changed parameters gets no AcquisitionStart")
def parameters_not_started(test_id, command_name, args):
    if command_name == MASK:
        return [0x004]
    return None


@planted_fault("slot_nine_disabled", applies_to=["L2-3"], fails={"L2-3": [PRODUCTS, STAMPS, HEIGHT, PAIRS, CLEAN10]},
               cls="uut-state", kind="insert",
               mechanism="slot 9 disabled after the mask command, so the simulator of slot 9 is not started and stores no product")
def slot_nine_disabled(test_id, command_name, args):
    if command_name == MASK:
        return [(command_name, list(args)), ("cameraCoordinator.ENABLE_SLOT", [9, False])]
    return None
