# Code review record: test-quality, round 2

- Under review: `lestarch-autobot/fprime-devices` `campaign/CamSim` @ 4fb20f1519630dfb11d115c20aa5051807bdb899 (fix commit f5557c7 on the round-1 target d28f2c2; 4fb20f1 regenerates the checklist), `Blackfly/CameraSimulator/` only.
- Intent: `docs/sdd.md`, `docs/ledger.md` (P33..P36 and the section "Code review, round 1 of 3").
- Round 2 of 3. Local only; nothing posted. Same finding keys as round 1. [V] verified (read / run), [I] inference. Paths relative to `Blackfly/CameraSimulator/`.

Result: 0 must fix open, 5 could fix open (2 new).

## Round-1 must fix, re-reviewed

### `test-quality:StopEndsFrames/harness-does-not-pump-on-ack`
- State: **closed**
- Evidence: [V, read] `CoreHarness::sendAck` takes stream records after the acknowledgement when `pumpOnAck` (CoreHarness.cpp:40-45); `Stream.StopAckOrder` (StreamTests.cpp:314-334) asserts no leader for the stop and for the enable clear. By the order of calls it fails on d28f2c2 [I, not run on the old code].

### `test-quality:NoAnswerTable/read-count-row-not-tested`
- State: **closed**
- Evidence: [V, read] Counts 1012, 1013, 1024, 1025 are sent (CoreTests.cpp:339-349) and `TraceReplay` replays the recorded 1013 and 4000 reads. The new assertions are weak (new could fix).

### `test-quality:StreamTests/trigger-on-and-long-frame-untested`
- State: **closed**
- Evidence: [V, read + run] `Stream.TriggerModeOnWhileAcquiring`, `Process.ProcessLongFrame` (282 payload records).

### `test-quality:LoadTests/five-hz-and-nine-instances-not-as-specified`
- State: **closed**
- Evidence: [V, read] `FourThreads` pins the test to threads 0-3 and asserts it (LoadTests.cpp:27-48, 331-332, 363-364); instances pinned, a failed pin ends the child with 126 (ProcessHarness.cpp:113); `checkInterval` asserts the mean leader interval within 2 percent (l.70-76, 350, 422). Both tests skip visibly without `CAMSIM_UT_BINARY` (P33).

### `test-quality:SlotsDiffer/not-full-size-per-format`
- State: **closed**
- Evidence: [V, read] All six formats at 1920x1200 and at full size (ImageTests.cpp:313-316).

## New must fix

None.

## New could fix

### `test-quality:NoAnswerTable/read-count-cut-not-asserted`
- Severity: **could fix**
- Where: `test/ut/CoreTests.cpp:339-349`
- What: [V, read] For 1012, 1013 and 1024 the test asserts only that one acknowledgement came and is not longer than 1012 data bytes; an error acknowledgement of 12 bytes passes. Status, data length 1012 and the length field are not asserted. `TraceReplay` covers count 1013 only.
- Why: SDD Table 3 row 'answered with 1012 bytes; the length field names the count asked for'.
- Fix: Read at an address with 1024 readable bytes and assert status 0x0000, 1012 data bytes and the length field.

### `test-quality:ProcessNineInstances/interval-follows-test-triggers`
- Severity: **could fix**
- Where: `test/ut/LoadTests.cpp:370-422`
- What: [I] The frames follow software triggers the test sends on its own timer, so the mean leader interval mostly measures the test's pacing; a simulator delay shows only as jitter that averages out.
- Why: REQ-CamSim-040 evidence; the check is right but weak for triggered frames.
- Fix: Also bound the largest trigger-to-leader delay per instance.

## Round-1 could fix, taken and closed [V, read]

- `test-quality:ProcessHarness/setup-returns-ignored`
- `test-quality:camsim_checks.count_frames/counts-dropped-and-abandoned`

## Round-1 could fix, still open (declined in the ledger; unchanged severity)

- `test-quality:ProcessSlowClient/gaps-bounded-not-equal`
- `test-quality:camsim_checks.read_stamp/height-by-construction`
- `test-quality:ProcessFrameRate/highest-rate-not-run-shows-pass`

