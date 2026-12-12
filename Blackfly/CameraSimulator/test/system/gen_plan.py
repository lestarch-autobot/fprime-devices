#!/usr/bin/env python3
"""Writes plan.json of the CameraSimulator component plan (this table is the source; plan.md is rendered by fth).

The three tests WireComparison, AllParameters and ImageContent are those of the SDD (docs/sdd.md, Integration tests);
L0-1 is the identity entry every plan carries.
"""
import json

SETUP = "Test setup: Ldc deployment running on the LDC box, remote connection up, capture stopped."
m = [700]
LOG = "SDD pass criterion of the test: simulator log without a REJECTED or UNMODELLED line; late-frame, FAULT and CLIENT BACKLOG lines are the simulator's other fault reports (REQ-CamSim-026)"
ONE = "simulator log of slot 1: no REJECTED, UNMODELLED, late-frame, FAULT or CLIENT BACKLOG line"
CHECKS = {  # named checks the test functions declare, with the source of each
 "L0-1": [("version events == manifest describe strings", "plan entry L0-1; the describe strings are read by the bench from the checkout the image was built from"),
          ("LibraryVersions event == describe string of the fprime-devices checkout", "the simulator and CameraManager are built from one fprime-devices checkout; the bench reads its describe string"),
          ("simulator program of slots 1 to 11 == simulator file of uut == SIMULATOR_SHA256 of tests/camsim_sys.py", "UUT identity: the sha256 of the program file of each running simulator process and of the simulator file of the checkout against SIMULATOR_SHA256 of tests/camsim_sys.py (the simulator built at the frozen SHA; the manifest pins the file)"),
          ("simulator logs of slots 1 to 11 begin with the START line of this restart", "the bench configuration: eleven simulator processes stand in for the cameras of slots 1 to 11; the START line is the first line each writes and holds its wall clock time, which is not older than 15 s before the start of the flight software; the process is running"),
          ("simulator logs of slots 1 to 11: no REJECTED, UNMODELLED, late-frame, FAULT or CLIENT BACKLOG line", "REQ-CamSim-001 for the messages of CameraManager's start-up (bootstrap reads and configuration); " + LOG)],
 "L2-1": [("control trace of slot 1 == start-stop.trace of the reference camera", "REQ-CamSim-002, REQ-CamSim-007: SDD pass criterion `same request sequence as start-stop.trace, each acknowledgement equal in status and length`; exact, every field is an integer of the trace file"),
          ("control trace of slot 1 == control trace of the camera of slot 0 in this test", "REQ-CamSim-002: the camera of slot 0 is the reference camera, driven by the same image in the same boot; exact"),
          (ONE, LOG),
          ("simulator log of slot 1: one MSG line or more", "the flight software spoke to the simulator of the test: without a message the log check above is empty"),
          ("AcquisitionStart of slot 1 in its control trace: pending, then success within 250 ms", "REQ-CamSim-011; the waited time and pending count CameraManager wrote for the write to AcquisitionStart"),
          ("first and last stored product of slot 1: pixel bytes == width x height x bits of the pixel format / 8", "REQ-CamSim-013, REQ-CamSim-014: CameraManager stores a product from a frame it received whole (leader, PayloadSize bytes, trailer); read from the product file, outside the simulator's own log"),
          ("first stored product of slot 0 and of slot 1: one width and height", "the reference camera of the trace comparison is in the simulator's power-up geometry (entry gate): a camera left in another configuration is not the reference"),
          ("simulator log of slot 1: at least one FRAME line", "SDD pass criterion of WireComparison (REQ-CamSim-013, REQ-CamSim-014: a FRAME line is written for a frame sent whole, leader, PayloadSize bytes, trailer)"),
          ("simulator log of slot 1: no LEADER line after the AcquisitionStop acknowledgement", "REQ-CamSim-016; SDD pass criterion of WireComparison")],
 "L2-2": [(ONE, LOG),
          ("simulator log of slot 1: one MSG line or more", "the flight software spoke to the simulator of the test: without a message the log check above is empty"),
          ("simulator log of slot 1: no FRAME and no LEADER line", "the values turn the trigger mode on with a line source and no trigger is given: REQ-CamSim-006 for TriggerMode, a simulator that ignores it sends frames"),
          ("simulator log of slot 1: AcquisitionStart write answered with success", "SDD pass criterion of AllParameters: the AcquisitionStart write is logged accepted")],
 "L2-3": [("simulator logs of slots 0 to 11 begin with the START line of this restart", "the test's configuration: twelve simulator processes started by this test, so every product of the test is a simulator's"),
          ("first and last stored product of each of slots 0 to 11 read", "SDD procedure of ImageContent: the first and last stored product of each slot"),
          ("stamp read from each picture == product slot, block ID and camera timestamp in ms", "REQ-CamSim-021, REQ-CamSim-023; exact, the stamp is decimal digits"),
          ("stamp characters measured in each picture 64 pixels high or more", "REQ-CamSim-004; the height is the run of rows of the first text line that hold a light pixel, measured in the stored picture"),
          ("first pictures of every pair of slots differ in 25 percent of pixels or more outside the stamp box", "REQ-CamSim-020"),
          ("simulator logs of slots 0 to 11: no REJECTED, UNMODELLED, late-frame, FAULT or CLIENT BACKLOG line", LOG),
          ("simulator logs of slots 0 to 11: one MSG line or more", "the flight software spoke to each of the twelve simulators")],
}


def T(id, title, purpose, covers, procedure, reset=True, metrics=(), knobs=(), evidence=""):
    a = m[0]; m[0] += 10
    return dict(id=id, title=title, purpose=purpose, covers=["REQ-CamSim-%03d" % c for c in covers], setup=SETUP,
                procedure=["MARK(%d)" % a] + list(procedure) + ["MARK(%d)" % (a + 1)],
                windows=[dict(name="W", start_id=a, end_id=a + 1, reset=reset)],
                metrics=list(metrics), rationale=[dict(pred=p, text=t) for p, t in CHECKS.get(id, [])], knobs=list(knobs), evidence=evidence)


PARAMETERS = json.load(open("../int/all_parameters.json"))["parameters"]  # made by tools/gen_all_parameters.py
# CS-A1: three "next entries" of the file are refused by the simulator as the SDD says it shall (Table 3, Limits):
# BayerGB8 is not rendered; TestPattern Increment and SensorShutterMode Rolling are not available at power-up. The
# test sends the next entry of the enumeration that the simulator accepts; for the shutter mode that is the default,
# the only entry available (the rule of P27 for a range of one value).
AMENDED = {("PIXEL_FORMAT", "BayerGB8"): "Mono8", ("TEST_PATTERN", "Increment"): "SensorTestPattern",
           ("SHUTTER_MODE", "Rolling"): "Global"}
PARAMETERS = [[n, AMENDED.get((n, v), v)] for n, v in PARAMETERS]
# CS-A4: the list is one the reference camera takes whole. 37 of the 69 values are not sent (tests/l2_2_not_sent.json,
# by reason): the camera refuses 8 and reports 23 locked with the other values of the list, ExposureMode TriggerWidth
# locks three others on it, and 5 are taken by the camera but not by the simulator (finding CS-F5).
NOT_SENT = [n for names in json.load(open("tests/l2_2_not_sent.json"))["not_sent"].values() for n in names]
PARAMETERS = [[n, v] for n, v in PARAMETERS if n not in NOT_SENT]
assert len(PARAMETERS) == 32 and len(NOT_SENT) == 37
CC = "cameraCoordinator"
CAPTURE = [CC + ".SET_ENABLE_MASK(%s)", CC + ".START_CAPTURE()", "wait 5 s", CC + ".STOP_CAPTURE()", "wait 3 s"]
HEALTH = "wait 3 s (the Health sample of the last command)"
tests = [
 T("L0-1", "Image identity and simulator start", "The built image answers with its version strings while eleven simulator processes stand in for the cameras of slots 1 to 11.",
   [1, 26], ["action: restart", "action: provenance", "version.VERSION(ALL)", HEALTH, "action: camsim_provenance", "action: camsim_logs"],
   metrics=["event cameraCoordinator.SlotFaulted count == 0"],
   evidence="Version events equal the describe strings of the checkouts; the program file of each simulator process has the pinned sha256; each simulator log begins with the START line of this restart and holds no problem line (the flight software opens a camera at capture start, so no message is asked for here)."),
 T("L2-1", "WireComparison", "One capture start to stop on a simulator gives the reference camera's control trace; no message rejected.",
   [1, 2, 5, 6, 7, 11, 13, 14, 16, 26],
   ["action: restart"] + [c % "0x002" if "%s" in c else c for c in CAPTURE] + ["camera1.DUMP_CONTROL_TRACE()"]
   + [c % "0x001" if "%s" in c else c for c in CAPTURE] + ["camera0.DUMP_CONTROL_TRACE()", HEALTH, "action: control_traces", "action: camsim_logs", "action: camsim_products"],
   knobs=["simulator_not_captured"],
   metrics=["event cameraCoordinator.SlotFaulted count == 0", "event camera1.CaptureStarted count == 1", "event camera1.CaptureStopped count == 1",
            "event camera1.ControlTraceDumped count == 1", "event camera0.ControlTraceDumped count == 1",
            "event camera1.ImageTimeout count == 0"],
   evidence="Control trace file of slot 1 (simulator) against bench/reference/start-stop.trace and against the trace file of slot 0 (the reference camera, same boot, same commands); simulator log of slot 1; first and last stored product of slot 1."),
 T("L2-2", "AllParameters", "A start with the 32 parameter values the reference camera takes together, each off its default but the shutter mode, is fully accepted (CS-A4).",
   [1, 6, 26],
   ["action: restart"] + ["camera1.%s_PRM_SET(%s)" % (name, value) for name, value in PARAMETERS]
   + [c % "0x002" if "%s" in c else c.replace("wait 5 s", "wait 8 s") for c in CAPTURE] + [HEALTH, "action: camsim_logs"],
   knobs=["parameters_not_started"],
   # CS-A2: with the trigger mode on and no trigger no frame comes, so the image timeout of the flight software
   # (5000 ms) faults the slot once, as it shall. ParameterLocked: a value CameraManager does not write is not set.
   metrics=["event camera1.ParameterRefused count == 0", "event camera1.ParameterLocked count == 0",
            "event camera1.CaptureStarted count == 1", "event camera1.ImageTimeout count == 1",
            "event cameraCoordinator.SlotFaulted count == 1"],
   evidence="Events: no value refused, none left unwritten (locked or unavailable), capture started. Simulator log of slot 1: every message accepted, AcquisitionStart answered with success, no frame begun. Expected fault: the values turn the trigger mode on with a line source and the test gives no trigger, so no frame is sent and the flight software reports one image timeout and one slot fault within the wait of 8 s."),
 T("L2-3", "ImageContent", "Twelve instances' stored images differ pairwise and show slot, index and capture time.",
   [1, 3, 4, 20, 21, 23, 26],
   ["action: restart_twelve_simulators"] + [c % "0xFFF" if "%s" in c else c for c in CAPTURE] + [HEALTH, "action: camsim_products", "action: camsim_logs"],
   knobs=["slot_nine_disabled"],
   metrics=["event cameraCoordinator.SlotFaulted count == 0", "event cameraCoordinator.CaptureStarted count == 1"],
   evidence="First and last stored RAW product of each slot of the capture: header fields, stamp read from the pixels, and the share of differing pixels of each of the 66 pairs of first pictures; twelve simulator logs."),
]

covered = {}
for t in tests:
    for c in t["covers"]:
        covered.setdefault(c, []).append(t["id"])
ONE_TEST = "One system test: the SDD's test table gives this requirement one integration test; the unit tests named in the SDD cover its cases."
NOTE = {2: "One system test: the comparison needs the reference camera; `TraceReplay` (unit) replays the recorded trace.",
        5: ONE_TEST, 7: ONE_TEST, 11: ONE_TEST, 13: ONE_TEST, 14: ONE_TEST, 16: ONE_TEST, 3: ONE_TEST, 4: ONE_TEST,
        20: ONE_TEST, 21: ONE_TEST, 23: ONE_TEST}
reqs = {}
for n in (1, 2, 3, 4, 5, 6, 7, 11, 13, 14, 16, 20, 21, 23, 26):
    rid = "REQ-CamSim-%03d" % n
    ts = covered[rid]
    assert len(ts) >= 2 or n in NOTE, (rid, ts)
    reqs[rid] = dict(tests=ts, verification=", ".join(ts) + (" + unit test" if n not in (1, 2) else ""), note=NOTE.get(n, "") if len(ts) < 2 else "")

plan = dict(
 name="Blackfly CameraSimulator — component plan",
 uut="blackfly-camsim (lestarch-autobot/fprime-devices, Blackfly/CameraSimulator): the host program that stands in for a camera, as started by the bench of the Ldc deployment",
 deployment="Ldc, the project's system deployment, on the LDC box; no harness component",
 markers={"command": "CdhCore.cmdDisp.CMD_NO_OP_STRING", "event": "cmdDisp.NoOpStringReceived", "arg": "id", "reserved_min": 4294901760},
 event_patterns={"cmdDisp.NoOpStringReceived": r"Received a NO-OP string=(?P<id>\d+)$"},
 packets={"Health": ["cmdDisp.CommandsDispatched"]},
 std_complete=["both markers present", "commands_sent == count(event cmdDisp.OpCodeDispatched)", "Health samples >= 1",
               "event comQueue.QueueOverflow count == 0"],
 abs={"ABS": ["event health.HLTH_PING_LATE count == 0", "event camera1.ControlTraceDumpFailed count == 0",
              "event camera0.ControlTraceDumpFailed count == 0"]
             + ["event camera%d.ControlFailed count == 0" % n for n in range(12)]},
 helpers_module="tests/planted_faults.py", helpers=[],
 reboot_min_backstep_s=5, event_reorder_s=0.01, image_version={"policy": "required", "harness_in_image": False},
 coverage={"ut": {"lines_min": 90}, "system": {"lines_min": 60},
           "not_covered_ack": ["Refusals, no-answer conditions, bad socket records, queue drops, client reconnect and startup failures (REQ-CamSim-008 to 010, 017, 018, 027 to 031, 041): CameraManager never sends them in a capture; unit tests.",
                               "The render-to-file arguments (REQ-CamSim-025) and SIGTERM handling beyond the bench's stop: unit tests.",
                               "System coverage is not measured: the simulator is a separate host program and the project's instrumented image does not hold it; the unit report is the coverage input."],
           "rationale": "Unit: the measured line coverage of the unit tests at the frozen SHA (ledger) with a margin for the host-failure branches. System: no instrumented simulator binary exists; the threshold is nominal and reported not measured."},
 scope=["- UUT: `blackfly-camsim`, the camera simulator of `Blackfly/CameraSimulator`, SHAs in the manifest. It is test support, not flight software: this package qualifies it as the stand-in for the camera.",
        "- Bench: the LDC box as the system plan sets it up: slot 0 the working, lens-capped camera (serial 01908168, the reference camera), slots 1 to 11 eleven simulators. L2-3 restarts the flight software with twelve simulators, slots 0 to 11, and no camera.",
        "- Evidence beside the event record: the simulator logs, CameraManager's control trace files and the stored products, read by bench actions (`bench/camsim_bench.py`) into `evidence.jsonl`.",
        "- Out of scope: every requirement the SDD verifies by unit test or inspection only; rates and loads (REQ-CamSim-015, 039, 040), which the unit tests measure and the system plan exercises."],
 entry_gates=["- The image boots on the LDC box and the marker command returns through the ground system (system plan, L0).",
              "- `bench/reference/start-stop.trace` is the control trace of the reference camera for the procedure of L2-1, recorded on the bench (ledger).",
              "- The simulator's unit tests pass at the manifest SHA.",
              "- The reference camera of slot 0 is in its power-up configuration (power-cycled, or every value a development run changed written back and read back equal to the simulator's); L2-1 checks its image size against the simulator's.",
              "- Image, simulator and dictionary built from the manifest SHAs."],
 levels=["L0 provenance and feasibility · L2 functional. No L3 (the simulator keeps nothing across a restart), no L4 and L5 (its load and fault requirements are unit-tested), no L6 (it refuses nothing CameraManager sends) and no L7 (it has no final state; the stored products of L2-3 are the evidence outside its own reporting path)."],
 final_state={"accepted_evidence": "L2-3: the stored product files, read by the bench, and L2-1: the control trace file CameraManager writes",
              "rationale": "Both are written by the flight software, outside the simulator's own log."},
 requirements=reqs,
 not_covered=["- Requirements verified by unit test or inspection only in the SDD (REQ-CamSim-008 to 010, 012, 015, 017 to 019, 022, 024, 025, 027 to 042).",
              "- The stream side of the comparison: frames of the simulator are checked through its log and the stored products, not against the reference camera's frames."],
 decision_log=["1. designer — the three tests are the SDD's integration tests WireComparison, AllParameters and ImageContent, run on the project's bench through `fth`; marker, restart action and ground system are those of the system plan.",
               "2. release lane — WireComparison compares the simulator of slot 1 with the committed trace of the reference camera and, in the same boot, with the reference camera itself in slot 0 driven by the same commands.",
               "3. release lane — a control trace is compared in command, address, length, status, GenCP status and pending count of every exchange; the waited time is a measured time and is not compared.",
               "4. release lane — every test begins with a restart, so no test depends on the parameters, enable mask or simulator state another left; tests run in any order.",
               "5. release lane — the named checks a test function declares beside the metrics are listed, with the source of each, in the rationale lines of its entry."],
 tests=tests)
json.dump(plan, open("plan.json", "w"), indent=1, ensure_ascii=False); open("plan.json", "a").write("\n")
print(len(tests), "tests")
