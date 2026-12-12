#!/usr/bin/env python3
"""Generates the system-test package of the CameraManager component plan from the project's system harness.

Every test of this plan is the project's system test of the same id (ldc-project `test/system`): the test function
is the project's, taken as it is, with the requirement marks of this component and, for three tests, the checks
this plan has beyond the project's (ADDED below, inserted at a named line). The check functions (`tests/ldc.py`),
the name table (`tests/names.py`), the profile (`tests/profile.py`) and the bench description (`bench.json`) are
the project's files, copied unchanged; `kat/test_cammgr_kat.py` fails when a copy or a test function differs from
what this generator writes. The bench scripts are not copied: `bench.json` names them in the project clone.

Run in the project clone: `python3 gen_plan.py` (then `fth planted-faults-menu`, `fth render-plan`, README).
"""
import json
import os
import re
import shutil
from pathlib import Path

HERE = Path(__file__).resolve().parent
PROJECT = Path(os.environ.get("LDC_SYSTEM", HERE.parents[5] / "test" / "system"))
COPIED = ("ldc.py", "names.py", "profile.py")

COVERS = {
 "L0-1": [],
 "L0-2": ["REQ-CamMgr-022"],
 "L2-1": ["REQ-CamMgr-001", "REQ-CamMgr-012", "REQ-CamMgr-013", "REQ-CamMgr-016", "REQ-CamMgr-022", "REQ-CamMgr-043", "REQ-CamMgr-051"],
 "L2-2": ["REQ-CamMgr-006", "REQ-CamMgr-034"],
 "L2-3": ["REQ-CamMgr-001", "REQ-CamMgr-034"],
 "L2-6": ["REQ-CamMgr-006", "REQ-CamMgr-008"],
 "L2-19": ["REQ-CamMgr-013", "REQ-CamMgr-016", "REQ-CamMgr-043"],
 "L2-21": ["REQ-CamMgr-016", "REQ-CamMgr-020", "REQ-CamMgr-046", "REQ-CamMgr-050"],
 "L3-1": ["REQ-CamMgr-006", "REQ-CamMgr-008"],
 "L3-2": ["REQ-CamMgr-012", "REQ-CamMgr-046"],
 "L3-4": ["REQ-CamMgr-012"],
 "L5-1": ["REQ-CamMgr-019", "REQ-CamMgr-021"],
 "L5-2": ["REQ-CamMgr-017", "REQ-CamMgr-018", "REQ-CamMgr-021"],
 "L5-9": ["REQ-CamMgr-016", "REQ-CamMgr-020", "REQ-CamMgr-050"],
 "L7-1": ["REQ-CamMgr-012", "REQ-CamMgr-022", "REQ-CamMgr-023", "REQ-CamMgr-051"],
}
KNOBS = {"L2-1": ["mask_one_short"], "L2-2": ["rate_four"], "L2-3": ["rate_fourteen"], "L2-6": ["gain_three"],
         "L2-19": ["stop_one_slot_only"], "L2-21": ["unfitted_not_enabled"], "L3-1": ["saved_gain_one"],
         "L5-2": ["ack_timeout_long"], "L5-9": ["none_one_not_enabled"], "L7-1": ["final_one_slot_off"]}

START = 'send("cameraCoordinator.START_CAPTURE", [])'
R31 = ("Interface ruling R-31 of the project: the open failure of a slot without a camera is `CameraOpenFailed` of the camera "
       "instance (SDD 3.11), severity WARNING_HI; the slot fault event is the coordinator's `SlotFaulted(slot)`, which the "
       "project's check of this test judges.")
BEFORE = ("A slot without a camera stays idle and silent until it is enabled and started (REQ-CamMgr-050): judged on the last "
          "`SlotStates` sample between the dispatch of `SET_ENABLE_MASK` and of `START_CAPTURE` (the two Health samples "
          "waited for before the start give the sample time to arrive) and on the events before that dispatch.")
# Per test: stimulus lines put before the first line that equals `before`, and checks (name, expression, rationale)
# put after the last check of window `window` (0 = the first `with window`).
ADDED = {
 "L2-21": {"stimulus": [(START, "bracket(bench)", "bracket (2 Health samples)", "cameraCoordinator.START_CAPTURE()")],
           "import": "from ldc import bracket",
           "checks": [
  ("W1: cameraCoordinator.SlotStates before START_CAPTURE: twelve slots IDLE", "cammgr.idle_before_start()", BEFORE),
  ("W1: events camera0.CameraOpenFailed to camera11.CameraOpenFailed count == 0 before START_CAPTURE dispatched",
   "cammgr.none_before_start(range(12))", None),
  ("W1: event camera10.CameraOpenFailed and event camera11.CameraOpenFailed severity WARNING_HI",
   'cammgr.severity(["camera10.CameraOpenFailed", "camera11.CameraOpenFailed"], "warning high")', R31),
  ("W1: last(camera10.State) == FAULTED and last(camera11.State) == FAULTED", 'cammgr.camera_states([10, 11], "FAULTED")', None),
  ("W1: event camera10.CaptureStarted count == 0 and event camera11.CaptureStarted count == 0",
   "cammgr.none_started([10, 11])", None)]},
 "L5-9": {"stimulus": [(START, "bracket(bench)", "bracket (2 Health samples)", "cameraCoordinator.START_CAPTURE()")],
          "import": "from ldc import bracket",
          "checks": [
  ("W1: cameraCoordinator.SlotStates before START_CAPTURE: twelve slots IDLE", "cammgr.idle_before_start()", BEFORE),
  ("W1: events camera0.CameraOpenFailed to camera11.CameraOpenFailed count == 0 before START_CAPTURE dispatched",
   "cammgr.none_before_start(range(12))", None),
  ("W1: events camera0.CameraOpenFailed to camera11.CameraOpenFailed severity WARNING_HI",
   'cammgr.severity(["camera%d.CameraOpenFailed" % slot for slot in range(12)], "warning high")',
   "As L2-21 (ruling R-31). Slot 0 is a USB3 slot with no device of its serial on the bus; the eleven others are socket "
   "slots with no far end. The wait of 15 s after the start: a socket open fails within 1 s and a USB3 open is given up "
   "after `OPEN_WAIT_MAX_MS`, 1000 ms (SDD 3.2, 3.11), so every slot has reported within 1.5 s."),
  ("W1: last(camera0.State) to last(camera11.State) == FAULTED", 'cammgr.camera_states(range(12), "FAULTED")', None),
  ("W1: event health.HLTH_PING_LATE count == 0", 'ldc.event_count("health.HLTH_PING_LATE", 0)',
   "Twelve failing opens in one start, one of them the USB3 open bounded by `OPEN_WAIT_MAX_MS`, leave every ping "
   "answered in time (REQ-CamMgr-049 is verified by CM-3 and unit test; this is the system's view of it).")]},
 "L5-2": {"checks": [
  ("t(event camera0.ImageTimeout) - t(event camera0.CaptureStarted of the second sequence) within [4.9, 5.3] s",
   "cammgr.timeout_after_start(0, 4.9, 5.3)",
   "`IMAGE_TIMEOUT` is 5000 ms and the deployment ticks the camera managers every 100 ms: the fault is raised by tick 51 "
   "after the `ARM` step, 5.0 to 5.1 s after `CaptureStarted` (SDD 3.12); 0.1 s below for the jitter of the 10 Hz timer, "
   "and 0.2 s above for the time between `CaptureStarted` and the `ARM` step and for late ticks. A timeout counted at a "
   "wrong tick period (0.5 s or 50 s) fails. Both times are the event time tags of the flight software.")]},
}


def test_source(test_id, text):
    """The project's test file with this plan's requirement marks and added lines."""
    lines = text.split("\n")
    title = lines[0].strip('"').split(": ", 1)[1]
    lines[0] = f'"""{test_id} of the CameraManager component plan (generated by ../gen_plan.py from the project\'s system test of this id; never edited by hand): {title}"""'
    marks = [i for i, line in enumerate(lines) if line.startswith("@pytest.mark.req(")]
    assert len(marks) == 1, test_id
    lines[marks[0]] = "@pytest.mark.req(%s)" % ", ".join('"%s"' % r for r in COVERS[test_id])
    added = ADDED.get(test_id)
    if added:
        at = max(i for i, line in enumerate(lines) if line.startswith("import ldc") or line.startswith("from ldc import"))
        new = ["import cammgr"] + ([added["import"]] if "import" in added and added["import"] not in lines else [])
        lines[at + 1:at + 1] = new
        for before, statement, _, _ in added.get("stimulus", []):
            at = next(i for i, line in enumerate(lines) if line.strip() == before)
            lines.insert(at, " " * (len(lines[at]) - len(lines[at].lstrip())) + statement)
        withs = [i for i, line in enumerate(lines) if line.strip().startswith("with window(")]
        end = withs[1] if len(withs) > 1 else len(lines)
        at = max(i for i in range(withs[0], end) if lines[i].strip()) + 1
        lines[at:at] = ["        check(%s,\n              %s)" % (json.dumps(name), expression) for name, expression, _ in added["checks"]]
    return "\n".join(lines)


def test_entry(entry):
    """The project's plan entry with this plan's requirements, planted faults and added lines."""
    test_id = entry["id"]
    entry = json.loads(json.dumps(entry))
    entry["purpose"] = entry["purpose"].replace("Cross-cutting system test. ", "")
    entry["covers"], entry["knobs"] = COVERS[test_id], KNOBS.get(test_id, [])
    added = ADDED.get(test_id, {})
    for _, _, step, before in added.get("stimulus", []):
        entry["procedure"].insert(entry["procedure"].index(before), step)
    if added:
        names = "; ".join(name for name, _, _ in added["checks"])
        anchor = "; each restart window:" if "; each restart window:" in entry["evidence"] else "; event cmdDisp.OpCodeError count == 0; ABS."
        assert entry["evidence"].count(anchor) == 1, test_id
        entry["evidence"] = entry["evidence"].replace(anchor, "; " + names + anchor)
        entry["rationale"] += [{"pred": name, "text": text} for name, _, text in added["checks"] if text]
    return entry


project = json.load(open(PROJECT / "plan.json"))
by_id = {t["id"]: t for t in project["tests"]}
TESTS = [test_entry(by_id[test_id]) for test_id in COVERS]
TOP = {key: project[key] for key in ("deployment", "markers", "event_patterns", "packets", "std_complete", "abs", "helpers_module",
                                     "helpers", "reboot_min_backstep_s", "event_reorder_s", "image_version")}


def file_name(test_id):
    return "test_" + test_id.replace("-", "_") + ".py"


if __name__ == "__main__":
    for name in COPIED:
        shutil.copyfile(PROJECT / "tests" / name, HERE / "tests" / name)
    shutil.copyfile(PROJECT / "bench.json", HERE / "bench.json")
    for test_id in COVERS:
        (HERE / "tests" / file_name(test_id)).write_text(test_source(test_id, (PROJECT / "tests" / file_name(test_id)).read_text()))

UNIT = "unit test (SDD section 8)"
SYSTEM_REQS = {}
for t in TESTS:
    for c in t["covers"]:
        SYSTEM_REQS.setdefault(c, []).append(t["id"])
NOTES = {
 "REQ-CamMgr-002": "Integration test CM-1 (test/component: the captured USB bytes parse as GenCP 1.0 and USB3 Vision 1.0); no system test reads the bus.",
 "REQ-CamMgr-032": "Integration test CM-1 (test/component) and the CameraSimulator plan's L2-1, which dumps and compares the control trace.",
 "REQ-CamMgr-007": "No system test: L2-6 sets the values while capture is stopped; the set during a sequence is the unit test `ParameterDuringCapture`.",
 "REQ-CamMgr-013": "L2-1 checks the stop of twelve slots, L2-19 the stop of two slots while ten go on; the unit tests cover the cases.",
 "REQ-CamMgr-016": "L2-1 reads the slot states before and after the stop, L2-19 after a stop of two slots, L2-21 and L5-9 the faulted state of slots without a camera.",
 "REQ-CamMgr-017": "Waiver of the second system test: a start that is not acknowledged can be made on this bench by `ACK_TIMEOUT` of 1 ms only, which is L5-2 (supplementary evidence). The ground cannot delay `AcquisitionStart` alone, so the time-out seen is that of the first control exchange (`ControlFailed`, project amendment A10); the `AcquisitionStart` case is a unit test.",
 "REQ-CamMgr-018": "Waiver of the second system test: a stream with no image can be made on this bench by trigger mode without a trigger only, which is L5-2 (supplementary evidence, with the time of the fault); the tick counts are the unit tests `ImageTimeoutAtTickPeriods` and `TicksBeforeArmNotCounted`.",
 "REQ-CamMgr-019": "Waiver of the second system test: a disconnect during capture is made by killing a simulator, which is L5-1 (supplementary evidence); the camera of slot 0 is not unplugged in a run. Read errors are unit tests.",
 "REQ-CamMgr-023": "Waiver of the second system test: byte equality needs the image the simulator made, which the final-state check of L7-1 alone regenerates (supplementary evidence). L7-1 compares each transmitted simulator product with the image the simulator made; L2-3 checks size and format of every product of the camera; byte equality at the component is CM-2 (test/component).",
 "REQ-CamMgr-043": "L2-1, stop answered within 2 s by all twelve slots at the coordinator; L2-19, by the two slots of a stop of selected slots (the 1500 ms of one slot is the unit test).",
 "REQ-CamMgr-020": "L2-21 (slots 10 and 11 without a simulator) and L5-9 (no camera on any slot, the USB3 slot included): `CameraOpenFailed` and the slot faulted.",
 "REQ-CamMgr-050": "L2-21 and L5-9: the deployment starts and answers commands with slots that have no camera; the slot idle at startup is the unit test `UnfittedSlotStartup`.",
 "REQ-CamMgr-051": "L2-1 and L7-1: slots 10 and 11 store products that carry their slot numbers.",
 "REQ-CamMgr-046": "L3-2, first product within 30 s of the process start; L2-21, capturing and faulted reports of twelve slots after one start; the budget of waits is unit-tested and CM-3 measures the start time.",
 "REQ-CamMgr-049": "Integration test CM-3 (test/component): a ping answered within 1500 ms during a failed USB3 open; no system test times one slot.",
 "REQ-CamMgr-055": "Integration test CM-3 (test/component) and unit test `OpenWaitBounded`; on the bench a failed open returns at once, so no system test reaches the wait limit.",
}
requirements = {}
WAIVED = {"REQ-CamMgr-017", "REQ-CamMgr-018", "REQ-CamMgr-019", "REQ-CamMgr-023"}
for i in range(1, 56):
    r = "REQ-CamMgr-%03d" % i
    tests = SYSTEM_REQS.get(r, [])
    requirements[r] = {"tests": tests, "verification": (", ".join(tests) + " + unit test") if (tests and r not in WAIVED) else UNIT,
                       "note": NOTES.get(r, "" if tests else "Verified by unit test, component test or inspection in the SDD; no system test.")}
requirements["REQ-CamMgr-042"]["verification"] = "inspection"
requirements["REQ-CamMgr-034"]["verification"] = "L2-2, L2-3"

plan = dict(
 name="Blackfly CameraManager — component plan",
 uut="Blackfly.CameraManager (lestarch-autobot/fprime-devices, Blackfly/CameraManager), twelve instances camera0 to camera11 of the Ldc deployment, ticked at 100 ms",
 **TOP,
 coverage={"ut": {"lines_min": 95}, "system": {"lines_min": 75},
           "not_covered_ack": ["Error branches of the USB3 transport that need a bus fault (unit tests with a transport stub cover them).",
                               "Unit-test lines below the 95 percent of the plan: named in docs/ledger.md (release lane)."],
           "rationale": "Baselines of the test design skill, as in the system plan. The system figure is over this component's sources as built into the Ldc deployment."},
 scope=["- UUT: `Blackfly.CameraManager`, SHAs in the manifest, as the twelve camera instances of the Ldc deployment, on its 10 Hz capture rate group.",
        "- Bench: the LDC box as the system plan sets it up: slot 0 the working, lens-capped camera (serial 01908168) over USB3, slots 1 to 11 CameraSimulator processes over local sockets. L2-21 restarts the bench without the simulators of slots 10 and 11, L5-9 with no simulator and the USB port of slot 0's camera unbound (the project's bench actions `restart_no_camera_10_11` and `restart_no_camera_all`). Fault bench (L5-1 only): slot 1 on the broken camera.",
        "- Flight-like limits: those of the system plan (4 GB scope, all threads capped at 1.9 GHz).",
        "- Out of scope: every requirement the SDD verifies by unit test, component test (CM-1 to CM-3) or inspection only."],
 entry_gates=["- The image boots on the LDC box and the marker command returns through the ground system (system plan, L0).",
              "- The component's unit tests pass at the manifest SHA.",
              "- Image, simulator and dictionary built from the manifest SHAs."],
 levels=["L0 provenance and feasibility · L2 functional · L3 persistence and reboot · L5 fault paths · L7 final state. No L4 (load is L2-3 and the system plan's) and no L6 of its own (a refused command is the command dispatcher's; refused parameter values are unit-tested)."],
 final_state={"accepted_evidence": "L7-1: stored product files on the image drive and their copies in the ground system's directory",
              "rationale": "Read from the file system, outside the component's telemetry."},
 requirements=requirements,
 not_covered=["- Two or more hardware cameras streaming at once: one camera streams on this bench.",
              "- Requirements verified by unit test, component test or inspection only in the SDD."],
 decision_log=["1. designer — the system tests of this component are the L tests of its SDD, which are tests of the system plan; markers, restart actions and ground system are those of the system plan.",
               "2. release lane — each test is the project's test function of the same id (project plan and tests at ldc-project 8bf6862), taken unchanged by `gen_plan.py` with its markers, procedure and every check, so a check of another component's behaviour in it (storage, transmission, JPEG, modes) is kept and not weakened. Only the requirement marks are this component's.",
               "3. release lane — the checks this plan has beyond the project's are added to L2-21, L5-9 (a slot without a camera is idle and silent before it is started, `CameraOpenFailed` is WARNING_HI, the camera's own `State` is FAULTED, a faulted slot reports no `CaptureStarted`, no late ping) and L5-2 (time of the image timeout); their functions are `tests/cammgr.py`. L2-21 and L5-9 wait for two Health samples before the start so that the `SlotStates` sample they judge has arrived.",
               "4. release lane — planted faults of this plan change a command to a CameraManager instance or the enable mask; one vector per fault.",
               "5. designer — in L2-21 and L5-9 the events judged are `CameraOpenFailed` of the camera and `SlotFaulted(slot)` of the coordinator, because CameraManager has no `SlotFaulted` event; interface ruling R-31 of the project. The project's tests carry these checks since.",
               "6. designer — the tick period of 100 ms: L5-2 judges the time of the image timeout on the 10 Hz rate group (`ImageTimeout` 4.9 to 5.3 s after `CaptureStarted` with `IMAGE_TIMEOUT` 5000 ms), so a timeout counted at another period fails; the unit tests `ImageTimeoutAtTickPeriods`, `TicksBeforeArmNotCounted` and `TickFloodWhileBusy` judge the tick count and the queue.",
               "7. designer, review round 1 — REQ-CamMgr-017, -018, -019 and -023 carry the waiver of the second system test in the form of the design skill (`verification` names no test; the one system test is supplementary). `final_one_slot_off` declares the packet-list predicate it fails.",
               "8. release lane, amendment — L2-1 runs the project's rates (slots 0 to 9 at 1.0, slots 10 and 11 at 1.1 images/s, 12.2 images/s) where the design named twelve rates up to 2.4 images/s (17.6 images/s, 431 MB/s, above the 300 MB/s the project measured for the store, amendment A17). Each slot at its own rate within 5 percent is still judged per slot; two different rates on separate slots are also L2-2 (1 and 5 images/s) and L2-3 (15 images/s).",
               "9. release lane, amendment — L7-1 is the project's test, which since amendment A17 runs every slot at 1 image/s (294 MB/s); the two `camera0.FRAME_RATE_PRM_SET(1.0)` steps the design added for that are not needed. L3-2 and L3-4 take the project's later steps and checks (capture on boot begins on the entry to COMMAND; the priority argument of `SEND_BY_INDEX`).",
               "10. release lane, amendment — the designed check `SlotFaulted(slot=n) count == 1` per slot of L2-21 and L5-9 is the project's check `SlotFaulted count == 2, slots 10 and 11, severity WARNING_HI` (L5-9: `count == 12, one per slot`), which also refuses a fault of another slot; it is not declared twice."],
 tests=TESTS)
TEXT = json.dumps(plan, indent=1, ensure_ascii=False) + "\n"
if __name__ == "__main__":
    (HERE / "plan.json").write_text(TEXT)
    print(len(TESTS), "tests")
