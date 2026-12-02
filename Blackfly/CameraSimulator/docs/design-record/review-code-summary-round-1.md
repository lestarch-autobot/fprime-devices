# Code review summary: CamSim, round 1

- Under review: `lestarch-autobot/fprime-devices` `campaign/CamSim` @ d28f2c23d0f31d88190d8a42287c705f8c39faff, `Blackfly/CameraSimulator/` only; base 28425ba3f0ae108f30559369fa54b175659cda06.
- Intent: `docs/sdd.md` (REQ-CamSim-001..042), `docs/ledger.md` (P23..P32).
- Procedure: `lestarch-autobot/fprime` `system-campaign-skills` @ 5b5e110 (review contract, registry, phase-review-loop). Local only; nothing posted.
- Round 1 of 3. [V] verified (read = by reading the code at the lines given; run = by running the program), [I] inference.
- Paths are relative to `Blackfly/CameraSimulator/`.

## Per-reviewer results

| Reviewer | must fix | could fix |
|---|---|---|
| security | 0 | 0 |
| supply-chain | 0 | 2 |
| fprime-code | 0 | 2 |
| stale-documentation | 1 | 4 |
| design | 0 | 2 |
| design-principles | 0 | 0 |
| architecture | 0 | 0 |
| test-quality | 5 | 5 |
| correctness | 4 | 5 |
| operational-consequences | 1 | 3 |
| maintainability | 1 | 3 |
| **total** | **12** | **26** |

## Outstanding must-fix items

- `correctness:CameraCore::afterWrite/trigger-mode-on-while-acquiring` (CameraCore.cpp:209-212, 301) — TriggerMode switched on during acquisition does not stop free-running frames (REQ-035/036; measured).
- `correctness:Simulator::pump/frame-stalls-after-64-records` (Simulator.cpp:27, 514, 603; CameraCore.cpp:320-329) — A frame of more than 62 transfers stops after 64 records until the next input (REQ-013; measured).
- `correctness:CameraCore::handleCommand/leader-after-stop-ack` (CameraCore.cpp:180-182; Simulator.cpp:365-377) — Stop acknowledgement is sent before the stop takes effect; up to nine leaders can follow it (REQ-016; measured).
- `correctness:RegisterModel::read/read-count-above-1012-answered` (RegisterModel.cpp:121-125; docs/sdd.md:115) — Read count above 1012 is answered; SDD Table 3 says no answer (measured).
- `operational:Simulator::run/poll-failure-exits-zero` (Simulator.cpp:617-620, 639) — A `ppoll` fault ends the program with status 0.
- `test-quality:StopEndsFrames/harness-does-not-pump-on-ack` (test/ut/StreamTests.cpp:182-209; test/ut/CoreHarness.cpp:35-40) — The only REQ-016 test cannot see the stop-order defect.
- `test-quality:NoAnswerTable/read-count-row-not-tested` (test/ut/CoreTests.cpp:326-351; docs/sdd.md:115) — The read-count half of the Table 3 no-answer row has no test.
- `test-quality:StreamTests/trigger-on-and-long-frame-untested` (test/ut/StreamTests.cpp:314-361; test/ut/LoadTests.cpp) — No test for TriggerMode on while acquiring or for frames over 64 records.
- `test-quality:LoadTests/five-hz-and-nine-instances-not-as-specified` (test/ut/LoadTests.cpp:257-276, 278-345, 112-121; docs/sdd.md:429-431) — Load tests do not pin the reader or check the 2 percent interval the SDD says they do.
- `test-quality:SlotsDiffer/not-full-size-per-format` (test/ut/ImageTests.cpp:303-342; docs/sdd.md:39, 395) — `SlotsDiffer` runs full size for one format only; SDD says all (REQ-020).
- `stale-doc:sdd/startup-probe-logged-refused` (docs/sdd.md:267; Simulator.cpp:379-408) — SDD says a startup probe logs REFUSED; it logs CONNECTED/DISCONNECTED (measured).
- `maintainability:gen_registers.py/default-input-does-not-reproduce-table` (tools/gen_registers.py:33, 143) — The generator as written does not reproduce the committed register table; its real input is on another branch.

## Catastrophic

None. The program is a ground test tool; no finding loses data or harms hardware. The three measured correctness defects make the simulator a wrong stand-in for the camera in specific cases (TriggerMode switched on mid-acquisition, frames of more than 62 transfers, stop while frames wait), which can hide or invent CameraManager faults.

## Verdict

Not ready: must-fix items open. Findings were de-duplicated across lenses; each is recorded once under the lens that owns it, and other lenses name the key.

## What was run

- Read in full: all production sources, the generator and tools, all unit, process and integration tests, SDD, ledger, checklist.
- Built at pinned `nasa/fprime` 433db6e2 (stand-alone project, `-DFPRIME_PROJECT_ROOT`). 39 of 41 unit tests run (the two 60 s load tests not run): 37 pass. `ProcessStartupFailure` and the highest rate of `ProcessFrameRate` failed here because this build of the program carried the address sanitizer (F Prime's default with `BUILD_TESTING=ON`): an artefact of this build, not a finding.
- Three correctness defects and four smaller ones reproduced with a socket client against the built program ([V, run] in the records).
- Generator run against both inputs and compared with the committed table.

## Not raised again (known)

CPU 12.5 ms per frame against 10 ms (P28); `test/int` not run; reference trace for REQ-CamSim-002 not recorded; `LATE` in `ProcessFiveHz` under the sanitizer; P32 second-person inspection of reference images (on the ledger).

## Not covered

No fuzzing; `ppoll` failure and receive-error paths judged by reading only; generated rows not reviewed (generator reviewed); the two 60 s load tests and the integration tests not run.
