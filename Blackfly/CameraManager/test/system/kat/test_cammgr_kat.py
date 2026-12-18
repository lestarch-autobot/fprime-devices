"""Known-answer tests of the CameraManager system-test package: `python3 -m pytest kat -q -p no:cacheprovider`.

* the package is what `gen_plan.py` writes from the project's harness (plan, test functions, copied files);
* each check function of `tests/cammgr.py` on a hand-built record: a case that holds and cases that do not;
* each planted fault changes the commands of its test as its mechanism says, and only those.

The hand-built record is the project's (`test/system/kat/record.py`); the tests need the project clone around the
component (the component is built and run there)."""
import json
import runpy
import sys
from pathlib import Path

import pytest

SYSTEM = Path(__file__).resolve().parents[1]
PROJECT = SYSTEM.parents[5] / "test" / "system"
if not (PROJECT / "kat" / "record.py").is_file():  # a skip would read as a pass: outside the project clone this fails
    raise RuntimeError("these tests need the ldc-project clone around the component (lib/fprime-devices of it)")
sys.path[:0] = [str(SYSTEM / "tests"), str(PROJECT / "kat")]

import cammgr  # noqa: E402
import names  # noqa: E402
from record import BASE, Ctx, Window, holds  # noqa: E402


def keyed(window, epoch=1):
    """The ordering key `t` of the exported record on every row of a hand-built window (one boot)."""
    for row in window.ev + [r for rows in window.samples.values() for r in rows]:
        row.epoch, row.t = epoch, epoch * 1e6 + row.fsw
    for rows in window.samples.values():
        for row in rows:
            del row.recv  # a channel row of the exported record has no receive time
    return window

GEN = runpy.run_path(str(SYSTEM / "gen_plan.py"), run_name="gen_plan")
IDLE, FAULTED = ["IDLE"] * 12, ["FAULTED"] * 12


# ---------------------------------------------------------------- the package is the generator's

def test_plan_is_generated():
    assert (SYSTEM / "plan.json").read_text() == GEN["TEXT"]


@pytest.mark.parametrize("name", GEN["COPIED"])
def test_helper_is_the_projects(name):
    assert (SYSTEM / "tests" / name).read_bytes() == (PROJECT / "tests" / name).read_bytes()


def test_bench_description_is_the_projects():
    assert (SYSTEM / "bench.json").read_bytes() == (PROJECT / "bench.json").read_bytes()


@pytest.mark.parametrize("test_id", list(GEN["COVERS"]))
def test_function_is_the_projects(test_id):
    name = GEN["file_name"](test_id)
    project = (PROJECT / "tests" / name).read_text()
    ours = (SYSTEM / "tests" / name).read_text()
    assert ours == GEN["test_source"](test_id, project)
    # line by line: only the first line, the requirement marks and the lines ADDED names differ from the project's
    added = GEN["ADDED"].get(test_id, {})
    allowed = {"import cammgr", added.get("import", "import cammgr")} | {s for _, s, _, _ in added.get("stimulus", [])}
    extra = [line for line in ours.split("\n")[1:] if line not in project.split("\n")]
    for line in extra:
        text = line.strip()
        assert text.startswith("@pytest.mark.req(") or text in allowed or text.startswith("cammgr.") or \
            text.startswith('ldc.event_count("health.HLTH_PING_LATE"') or \
            any(text == "check(%s," % json.dumps(n) for n, _, _ in added.get("checks", [])), line
    assert [line for line in project.split("\n")[1:] if line not in ours.split("\n") and not line.startswith("@pytest.mark.req(")] == []


def test_every_test_of_the_plan_has_a_file_and_no_other():
    assert sorted(p.name for p in (SYSTEM / "tests").glob("test_*.py")) == sorted(GEN["file_name"](t) for t in GEN["COVERS"])


# ---------------------------------------------------------------- check functions

def started(states=IDLE, early=None, late=False):
    """A restart window: mask, a SlotStates sample, the start."""
    w = Window()
    w.s("cameraCoordinator.SlotStates", str(["DISABLED"] * 12))
    w.c("SET_ENABLE_MASK", [0xFFF])
    if late:
        w.c("START_CAPTURE")
    if early is not None:
        w.e(f"camera{early}.CameraOpenFailed", "x")
    if states is not None:
        w.s("cameraCoordinator.SlotStates", str(states), 0.5)
    if not late:
        w.c("START_CAPTURE")
    return keyed(w)


def test_idle_before_start():
    assert holds(cammgr.idle_before_start()(Ctx(started())))
    assert not holds(cammgr.idle_before_start()(Ctx(started(IDLE[:11] + ["FAULTED"]))))   # one slot not idle
    assert not holds(cammgr.idle_before_start()(Ctx(started(IDLE[:10] + ["DISABLED"] * 2))))  # slots left out of the mask
    assert not holds(cammgr.idle_before_start()(Ctx(started(None))))                       # only the sample before the mask
    assert not holds(cammgr.idle_before_start()(Ctx(started(late=True))))                  # the sample came after the start
    old = started()
    old.samples["cameraCoordinator.SlotStates"][0].fsw = 0.15                              # a sample of the boot before:
    old.samples["cameraCoordinator.SlotStates"][0].value = str(IDLE)                       # flight time in range, epoch not
    old.samples["cameraCoordinator.SlotStates"].pop()
    first = old.samples["cameraCoordinator.SlotStates"][0]
    first.epoch, first.t = 0, first.fsw
    assert not holds(cammgr.idle_before_start()(Ctx(old)))


def test_none_before_start():
    assert holds(cammgr.none_before_start(range(12))(Ctx(started())))
    assert not holds(cammgr.none_before_start(range(12))(Ctx(started(early=11))))
    after = started().e("camera11.CameraOpenFailed", "x")                                   # after the start: allowed
    assert holds(cammgr.none_before_start(range(12))(Ctx(after)))


def with_severity(window, severity="WARNING_HI"):
    """The severity field of the exported event rows (the hand-built rows of the project have none)."""
    for row in window.ev:
        row.severity = severity
    return window


def test_severity():
    both = ["camera10.CameraOpenFailed", "camera11.CameraOpenFailed"]
    seen = with_severity(Window().e("camera10.CameraOpenFailed", "x").e("camera11.CameraOpenFailed", "x"))
    assert holds(cammgr.severity(both, "WARNING_HI")(Ctx(seen)))
    assert not holds(cammgr.severity(both, "WARNING_LO")(Ctx(seen)))
    low = with_severity(Window().e("camera10.CameraOpenFailed", "x").e("camera11.CameraOpenFailed", "x"), "WARNING_LO")
    assert not holds(cammgr.severity(both, "WARNING_HI")(Ctx(low)))                         # the unit sent another severity
    mixed = with_severity(Window().e("camera10.CameraOpenFailed", "x").e("camera11.CameraOpenFailed", "x"))
    mixed.e("camera11.CameraOpenFailed", "x").ev[-1].severity = "ACTIVITY_HI"
    assert not holds(cammgr.severity(both, "WARNING_HI")(Ctx(mixed)))                       # one of two rows differs
    assert not holds(cammgr.severity(both, "WARNING_HI")(Ctx(with_severity(Window().e("camera10.CameraOpenFailed", "x")))))  # one unseen


def test_camera_states():
    w = Window().s("camera10.State", "IDLE").s("camera10.State", "Blackfly.SlotState.FAULTED", 1).s("camera11.State", "FAULTED")
    assert holds(cammgr.camera_states([10, 11], "FAULTED")(Ctx(w)))
    assert not holds(cammgr.camera_states([10, 11], "IDLE")(Ctx(w)))
    assert not holds(cammgr.camera_states([9, 10], "FAULTED")(Ctx(w)))                     # no sample of slot 9
    w.s("camera11.State", "IDLE", 1)
    assert not holds(cammgr.camera_states([10, 11], "FAULTED")(Ctx(w)))                    # the last sample counts


def test_none_started():
    w = Window().e("camera9.CaptureStarted", "x")
    assert holds(cammgr.none_started([10, 11])(Ctx(w)))
    assert not holds(cammgr.none_started([9, 10])(Ctx(w)))


@pytest.mark.parametrize("took,expected", [(5.05, True), (4.9, True), (5.3, True), (4.85, False), (5.35, False), (0.5, False), (50.0, False)])
def test_timeout_after_start(took, expected):
    w = Window().at(100.0).e("camera0.CaptureStarted", "x").e("camera0.ImageTimeout", "x", took).e("camera0.CaptureStarted", "x", 20)
    assert holds(cammgr.timeout_after_start(0, 4.9, 5.3)(Ctx(w))) is expected


def test_timeout_after_start_refuses_none_two_and_no_start():
    check = cammgr.timeout_after_start(0, 4.9, 5.3)
    assert not holds(check(Ctx(Window().e("camera0.CaptureStarted", "x"))))
    assert not holds(check(Ctx(Window().e("camera0.ImageTimeout", "x"))))
    two = Window().e("camera0.CaptureStarted", "x").e("camera0.ImageTimeout", "x", 5).e("camera0.CaptureStarted", "x").e("camera0.ImageTimeout", "x", 5)
    assert not holds(check(Ctx(two)))
    other = Window().e("camera3.CaptureStarted", "x").e("camera0.ImageTimeout", "x", 5)    # the start of another slot
    assert not holds(check(Ctx(other)))
    assert BASE > 0


# ---------------------------------------------------------------- planted faults

MENU = json.loads((SYSTEM / "faults-menu.json").read_text())["knobs"]
PLAN = json.loads((SYSTEM / "plan.json").read_text())
MASK = "cameraCoordinator.SET_ENABLE_MASK"
# fault: (its test, the commands it changes in order: (command, arguments in the plan, what the body returns))
EXPECTED = {
 "mask_one_short": ("L2-1", [(MASK, [0xFFF], [0x7FF])]),
 "rate_four": ("L2-2", [("camera3.FRAME_RATE_PRM_SET", [5.0], [4.0])]),
 "rate_fourteen": ("L2-3", [("camera0.FRAME_RATE_PRM_SET", [15.0], [14.0])]),
 "gain_three": ("L2-6", [("camera4.GAIN_PRM_SET", [6.0], [3.0])]),
 "stop_one_slot_only": ("L2-19", [("cameraCoordinator.STOP_SLOTS", [0x00A], [0x002])]),
 "unfitted_not_enabled": ("L2-21", [(MASK, [0xFFF], [0x3FF])]),
 "saved_gain_one": ("L3-1", [("camera5.GAIN_PRM_SET", [3.0], [1.0])]),
 "ack_timeout_long": ("L5-2", [("camera0.ACK_TIMEOUT_PRM_SET", [1], [1000])]),
 "none_one_not_enabled": ("L5-9", [(MASK, [0xFFF], [0xFFE])]),
 "final_one_slot_off": ("L7-1", [(MASK, [0xFFF], [(MASK, [0xFFF]), ("cameraCoordinator.ENABLE_SLOT", [11, False])])]),
}


def bodies():
    import fth.registry as fth  # no skip: the known-answer tests need fprime-testing-harness installed
    return fth.load_helpers_module(SYSTEM / "tests" / "planted_faults.py").planted_faults


def sent(test_id):
    """(command, arguments) of each send of the test function, in order, from a run with recording stand-ins."""
    import contextlib
    import importlib
    out = []
    module = importlib.import_module("test_" + test_id.replace("-", "_"))

    class Bench:
        def __getattr__(self, name):
            return lambda *a, **k: [] if name == "action" else None

    @contextlib.contextmanager
    def window(*a):
        yield

    def send(command, args=None, **k):
        out.append((command, list(args or [])))
    function = getattr(module, "test_" + test_id.replace("-", "_"))
    function(window, send, Bench(), lambda *a, **k: None, lambda *a, **k: None)
    return out


def test_menu_is_generated_and_names_ten_faults():
    faults = bodies()
    assert sorted(faults) == sorted(k["name"] for k in MENU) == sorted(EXPECTED) and len(faults) == 10
    for knob in MENU:
        assert faults[knob["name"]].menu_entry() == knob, knob["name"]
    assert {t["id"]: t["knobs"] for t in PLAN["tests"] if t["knobs"]} == {test: [fault] for fault, (test, _) in EXPECTED.items()}


@pytest.mark.parametrize("name", sorted(EXPECTED))
def test_planted_fault_changes_what_its_mechanism_says(name):
    fault, (test_id, expected) = bodies()[name], EXPECTED[name]
    changed = [(command, args, got) for command, args in sent(test_id)
               for got in [fault.apply(test_id, command, list(args))] if got is not None and got != args]
    assert changed == expected
