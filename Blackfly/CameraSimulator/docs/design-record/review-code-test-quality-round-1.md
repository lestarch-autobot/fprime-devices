# Code review record: test-quality, round 1

- Under review: `lestarch-autobot/fprime-devices` `campaign/CamSim` @ d28f2c23d0f31d88190d8a42287c705f8c39faff, `Blackfly/CameraSimulator/` only; base 28425ba3f0ae108f30559369fa54b175659cda06.
- Intent: `docs/sdd.md` (REQ-CamSim-001..042), `docs/ledger.md` (P23..P32).
- Procedure: `lestarch-autobot/fprime` `system-campaign-skills` @ 5b5e110 (review contract, registry, phase-review-loop). Local only; nothing posted.
- Round 1 of 3. [V] verified (read = by reading the code at the lines given; run = by running the program), [I] inference.
- Paths are relative to `Blackfly/CameraSimulator/`.

Result: 5 must fix, 5 could fix.

## Must fix

### `test-quality:StopEndsFrames/harness-does-not-pump-on-ack`
- Severity: **must fix**
- Where: `test/ut/StreamTests.cpp:182-209; test/ut/CoreHarness.cpp:35-40`
- What: [V, read] `StopEndsFrames` is the only test of REQ-CamSim-016. `CoreHarness::sendAck` stores the acknowledgement; the real `Simulator::sendAck` pumps stream records. The test reads the queue only after `handleCommand` has returned, so it cannot see correctness:CameraCore::handleCommand/leader-after-stop-ack. No process test checks record order around the stop.
- Why: REQ-CamSim-016 verification is by unit test; the test passes on code that breaks the requirement.
- Fix: Make `CoreHarness::sendAck` take stream records the way `Simulator::sendAck` does (or add a process test that stops with frames waiting and asserts no leader after the stop acknowledgement on the wire).

### `test-quality:NoAnswerTable/read-count-row-not-tested`
- Severity: **must fix**
- Where: `test/ut/CoreTests.cpp:326-351; docs/sdd.md:115`
- What: [V, read] `NoAnswerTable` has seven silent cases; none is a READMEM with count above 1012, the second half of the Table 3 row. No other test sends one.
- Why: SDD unit-test list: the no-answer table is tested. The untested row is the one the code does not follow.
- Fix: Add counts 1013, 1024 and 1025 (and 1012 as the answered neighbour) once the rule of correctness:RegisterModel::read/read-count-above-1012-answered is settled.

### `test-quality:StreamTests/trigger-on-and-long-frame-untested`
- Severity: **must fix**
- Where: `test/ut/StreamTests.cpp:314-361; test/ut/LoadTests.cpp`
- What: [V, read] `SoftwareTrigger` and `LineTrigger` switch TriggerMode on before `AcquisitionStart`; the off-to-on change while acquiring is never tested. No process test sends a frame of more than 64 stream records.
- Why: REQ-CamSim-035, -036, -013: two measured defects pass all 41 tests.
- Fix: Add the two tests named in the correctness fixes; they must fail on d28f2c2.

### `test-quality:LoadTests/five-hz-and-nine-instances-not-as-specified`
- Severity: **must fix**
- Where: `test/ut/LoadTests.cpp:257-276, 278-345, 112-121; docs/sdd.md:429-431`
- What: [V, read] The SDD says both tests pin the instances and their reading clients to four hardware threads and check the mean leader interval within 2 percent. `ProcessFiveHz` pins nothing (`instance.start(1)`, cpu -1) and checks only a frame count of 295 and no drop/late; `ProcessNineInstances` pins the simulators (`i % 4`) but not the reader, and checks counts, not intervals. `cpuMhz()` reads the first `cpu MHz` line of `/proc/cpuinfo`; above 1.9 GHz it only prints `not for record`.
- Why: REQ-CamSim-039, -040 and the SDD test description; the load evidence is weaker than the approved text states. (Separate from the known 12.5 ms CPU figure.)
- Fix: Pin the test process too (`sched_setaffinity` on itself to the same four threads), compute the mean leader spacing per instance and assert 2 percent, or correct SDD l.429-431 through a ledger proposal.

### `test-quality:SlotsDiffer/not-full-size-per-format`
- Severity: **must fix**
- Where: `test/ut/ImageTests.cpp:303-342; docs/sdd.md:39, 395`
- What: [V, read] The test compares the 45 pairs at 1920x1200 for every format and at full size only for BayerRG8 (comment l.306). The SDD row says full size, per format.
- Why: REQ-CamSim-020 is about full-size images; approved unit-test list l.395.
- Fix: Run all six formats at full size (or record the reduced set and its reason in the SDD and ledger).

## Could fix

### `test-quality:ProcessHarness/setup-returns-ignored`
- Severity: **could fix**
- Where: `test/ut/ProcessHarness.cpp:96, 103, 110`
- What: [V, read] `setrlimit` and `sched_setaffinity` results are cast to void in the child. [I] If pinning fails the load test still passes and is read as pinned.
- Why: Evidence for REQ-CamSim-031 (refused memory) and REQ-CamSim-040 depends on these calls.
- Fix: `_exit` with a distinct status when either fails, and have the test assert on it.

### `test-quality:ProcessSlowClient/gaps-bounded-not-equal`
- Severity: **could fix**
- Where: `test/ut/LoadTests.cpp:249-253; docs/sdd.md:393`
- What: [V, read] The test asserts `overflow >= gaps` and `overflow - gaps <= 10`; the SDD row says gaps equal the overflow count.
- Why: REQ-CamSim-018; the comment gives a good reason, the SDD does not carry it.
- Fix: Reword the SDD row to the bound the test proves, or read the overflow count before the stop so equality holds.

### `test-quality:camsim_checks.count_frames/counts-dropped-and-abandoned`
- Severity: **could fix**
- Where: `test/int/camsim_checks.py:44-46`
- What: [V, read] `count_frames` counts every `FRAME` line without ` LATE `, so `DROPPED` and `ABANDONED` lines count as frames sent whole.
- Why: `WireComparison`'s at-least-one-frame check can pass on a run that delivered none.
- Fix: Count only lines without a keyword after the status field; add an offline case.

### `test-quality:camsim_checks.read_stamp/height-by-construction`
- Severity: **could fix**
- Where: `test/int/camsim_checks.py:203-226; test/int/camsim_integration_test.py:169`
- What: [V, read] `read_stamp` returns the character height as `7 * dot` computed from the width, not measured in the image; the 64-pixel check of `ImageContent` cannot fail.
- Why: REQ-CamSim-022 (stamp size) integration evidence is tautological.
- Fix: Measure the lit run height in the decoded image, as `ImageTests.cpp` `StampHeight` does.

### `test-quality:ProcessFrameRate/highest-rate-not-run-shows-pass`
- Severity: **could fix**
- Where: `test/ut/LoadTests.cpp:142-146`
- What: [V, read] Without `CAMSIM_UT_BINARY` the highest-rate case prints `[ NOT RUN  ]` and the test passes (P29).
- Why: REQ-CamSim-015 at the highest rate has no evidence in a plain `ctest` run that shows green.
- Fix: Report it as a gtest skip (`GTEST_SKIP`) for that case, or split the highest rate into its own test that skips visibly.

