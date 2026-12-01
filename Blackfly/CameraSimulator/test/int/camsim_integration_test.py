"""Integration tests of the CameraSimulator (SDD, section Tests).

They run in the `Ldc` deployment of lestarch-autobot/ldc-project with every camera slot on the
socket transport, one simulator per slot, no camera connected. The F Prime GDS is running and
connected (fixture `fprime_test_api`). The tests start and end the simulators themselves.

Environment:
  CAMSIM_BINARY       path of blackfly-camsim                               (required)
  CAMSIM_SOCKET       socket path with {slot}, as the deployment is set up  (default /tmp/blackfly-camsim-{slot}.sock)
  LDC_TRACE_DIR       directory CameraManager writes ControlTrace_slot<N>_seq<S>.txt to (required: WireComparison)
  LDC_PRODUCT_DIR     directory of the stored image products                (required: ImageContent)
  CAMSIM_REFERENCE_TRACE  start-stop.trace of the reference camera          (default ./reference/start-stop.trace)
  CAMSIM_GENICAM_ZIP  local copy of the device description file             (optional; never committed)

Run: pytest camsim_integration_test.py --dictionary <Ldc dictionary> (see docs/sdd.md, Tests)
"""
import glob
import json
import os
import signal
import subprocess
import time

import pytest

import camsim_checks as checks

HERE = os.path.dirname(os.path.abspath(__file__))
BINARY = os.environ.get("CAMSIM_BINARY")
SOCKET = os.environ.get("CAMSIM_SOCKET", "/tmp/blackfly-camsim-{slot}.sock")
TRACE_DIR = os.environ.get("LDC_TRACE_DIR")
PRODUCT_DIR = os.environ.get("LDC_PRODUCT_DIR")
REFERENCE_TRACE = os.environ.get("CAMSIM_REFERENCE_TRACE", os.path.join(HERE, "reference", "start-stop.trace"))
GENICAM_ZIP = os.environ.get("CAMSIM_GENICAM_ZIP")
CAPTURE_SECONDS = 5
EVENT_TIMEOUT_S = 30

pytestmark = pytest.mark.skipif(not BINARY, reason="CAMSIM_BINARY not set")


class Simulators:
    """The simulator processes of one test, each with its log."""

    def __init__(self, directory):
        self.directory = str(directory)
        self.processes = {}

    def log_path(self, slot):
        return os.path.join(self.directory, "camsim-%d.log" % slot)

    def start(self, slot):
        arguments = [BINARY, "--slot", str(slot), "--socket", SOCKET.format(slot=slot), "--log", self.log_path(slot)]
        if GENICAM_ZIP:
            arguments += ["--genicam-zip", GENICAM_ZIP]
        self.processes[slot] = subprocess.Popen(arguments)
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            if os.path.exists(self.log_path(slot)) and any(
                    text == "LISTENING" for _, text in checks.read_log(self.log_path(slot))):
                return
            time.sleep(0.05)
        raise AssertionError("simulator of slot %d did not start" % slot)

    def stop(self):
        """SIGTERM to every simulator; each must end with status 0. Returns the logs by slot."""
        logs = {}
        for slot, process in self.processes.items():
            process.send_signal(signal.SIGTERM)
            assert process.wait(timeout=5) == 0, "simulator of slot %d" % slot
            logs[slot] = checks.read_log(self.log_path(slot))
        self.processes = {}
        return logs

    def kill(self):
        for process in self.processes.values():
            process.kill()
            process.wait()


@pytest.fixture
def simulators(tmp_path):
    group = Simulators(tmp_path)
    yield group
    group.kill()


def capture(api, slots, seconds=CAPTURE_SECONDS):
    """Enable the slots, start a capture, wait, stop it. Every slot must report start and stop."""
    mask = 0
    for slot in slots:
        mask |= 1 << slot
    api.clear_histories()
    api.send_and_assert_command("cameraCoordinator.SET_ENABLE_MASK", [mask], timeout=EVENT_TIMEOUT_S)
    api.send_and_assert_command("cameraCoordinator.START_CAPTURE", timeout=EVENT_TIMEOUT_S)
    for slot in slots:
        api.await_event("camera%d.CaptureStarted" % slot, timeout=EVENT_TIMEOUT_S)
    time.sleep(seconds)
    api.send_and_assert_command("cameraCoordinator.STOP_CAPTURE", timeout=EVENT_TIMEOUT_S)
    for slot in slots:
        api.assert_event("camera%d.CaptureStopped" % slot, timeout=EVENT_TIMEOUT_S)


def assert_accepted(log, slot):
    assert checks.log_faults(log) == [], "simulator log of slot %d" % slot
    assert checks.count_frames(log) >= 1, "no FRAME line in the log of slot %d" % slot


def test_wire_comparison(fprime_test_api, simulators):
    """WireComparison: one capture start to stop gives the reference camera's control trace."""
    if not os.path.exists(REFERENCE_TRACE):
        pytest.skip("start-stop.trace is not recorded: REQ-CamSim-002 is unverified")
    assert TRACE_DIR, "LDC_TRACE_DIR not set"
    slot = 1
    simulators.start(slot)
    before = set(glob.glob(os.path.join(TRACE_DIR, "ControlTrace_slot%d_seq*.txt" % slot)))
    capture(fprime_test_api, [slot])
    fprime_test_api.send_and_assert_command("camera%d.DUMP_CONTROL_TRACE" % slot, timeout=EVENT_TIMEOUT_S)
    fprime_test_api.assert_event("camera%d.ControlTraceDumped" % slot, timeout=EVENT_TIMEOUT_S)
    log = simulators.stop()[slot]
    dumped = sorted(set(glob.glob(os.path.join(TRACE_DIR, "ControlTrace_slot%d_seq*.txt" % slot))) - before)
    assert len(dumped) == 1, dumped
    reference = checks.read_reference_trace(REFERENCE_TRACE)
    measured = checks.read_reference_trace(dumped[0])
    assert reference, "empty reference trace"
    assert checks.compare_traces(reference, measured) == []
    assert_accepted(log, slot)
    assert checks.leaders_after_stop(log) == []


def test_all_parameters(fprime_test_api, simulators):
    """AllParameters: a start with every camera parameter set off its default is fully accepted."""
    with open(os.path.join(HERE, "all_parameters.json"), "r", encoding="ascii") as handle:
        values = json.load(handle)["parameters"]
    slot = 1
    simulators.start(slot)
    for name, value in values:
        fprime_test_api.send_and_assert_command("camera%d.%s_PRM_SET" % (slot, name), [value], timeout=EVENT_TIMEOUT_S)
    capture(fprime_test_api, [slot])
    # no frame is asked for: the values turn the trigger mode on with a line source
    log = simulators.stop()[slot]
    assert checks.log_faults(log) == [], "simulator log of slot %d" % slot
    assert checks.starts_accepted(log) >= 1, "no accepted AcquisitionStart in the log of slot %d" % slot


def test_image_content(fprime_test_api, simulators):
    """ImageContent: ten instances' stored images differ pairwise and show slot, index and time."""
    assert PRODUCT_DIR, "LDC_PRODUCT_DIR not set"
    slots = list(range(10))
    for slot in slots:
        simulators.start(slot)
    before = set(glob.glob(os.path.join(PRODUCT_DIR, "**", "*.fdp"), recursive=True))
    capture(fprime_test_api, slots)
    logs = simulators.stop()
    products = {}
    for path in sorted(set(glob.glob(os.path.join(PRODUCT_DIR, "**", "*.fdp"), recursive=True)) - before):
        with open(path, "rb") as handle:
            info, pixels = checks.read_product(handle.read())
        products.setdefault(info["slot"], []).append((info, pixels))
    first = {}
    for slot in slots:
        assert_accepted(logs[slot], slot)
        assert slot in products, "no stored product of slot %d" % slot
        ordered = sorted(products[slot], key=lambda item: item[0]["imageIndex"])
        for info, pixels in (ordered[0], ordered[-1]):
            levels = checks.to_levels(pixels, info["pixelFormatCode"], info["width"], info["height"])
            lines, character_height = checks.read_stamp(levels, info["width"], info["height"])
            assert lines == checks.expected_stamp(info["slot"], info["blockId"], info["cameraTimestamp"])
            assert info["slot"] == slot
            assert character_height >= 64
        info, pixels = ordered[0]
        first[slot] = (info, checks.to_levels(pixels, info["pixelFormatCode"], info["width"], info["height"]))
    for a in slots:
        for b in slots[a + 1:]:
            assert (first[a][0]["width"], first[a][0]["height"]) == (first[b][0]["width"], first[b][0]["height"])
            fraction = checks.fraction_different(first[a][1], first[b][1], first[a][0]["width"], first[a][0]["height"])
            assert fraction >= 0.25, "slots %d and %d differ in %.1f percent" % (a, b, 100 * fraction)
