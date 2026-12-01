# CameraManager test review, round 2 of 3

Reviewed: `lestarch-autobot/fprime-devices`, branch `campaign/CamMgr`, commit `0cf1954733bc6ddc25d5ab56b864b06ff760e031` (code and test change `b6778b1`). Round 1 reviewed `37478cf`.
Local review only. Nothing was posted to GitHub. The component was not edited.
[V] is a fact I checked. [I] is an inference.

## What was run

- [V] The unit-test executable built from a clean checkout of `0cf1954` (same standalone project as round 1).
- [V] One full run: 88 tests passed, 2 disabled.
- [V] `RandomCapture` 150 times: 0 failures (round 1: 19 of 150).
- [V] `DropReportResent` 150 times: 0 failures.
- [V] The full suite 15 more times: 0 failures.
- Not run: mutations, a thread sanitizer, the coverage script, the two disabled bench tests (no camera).

## 1. test-quality-review

### 1.1 Round-1 must-fix findings

| finding | state | evidence |
| --- | --- | --- |
| `RandomCapture` model and reader race | closed | [V] 0 of 150 failed. The model counts ticks since the last frame and expects FAULTED at 5. Both seeds are printed. |
| `RegisterTableAddresses` 85 of 142 | closed | [V] The count is exact (85). The other 57 are named in the test. SDD row 614 says they are left to CM-1. [I] Those 57 addresses stay unverified until a camera run. |
| `StreamStalled` | closed | [V] Two cases. The second reaches the component's wait for the trailer. |
| `FailedStartStoresNothing` | closed | [V] A frame is queued after the failed start, so the no-product assertion can fail. |
| `StopBounded` | closed | [V] One stop with a 100 ms write, no acknowledgement, a 100 ms reset and a reader that does not park. The delays are set during the stop (ComponentTestsC.cpp:477-484). The sum is asserted at most 1500 ms. |
| `StartSlices` (`c0d902da8cfc`) | **open** | See table 1.3. |
| `ParameterTableComplete` | closed | [V] All 72 rows set and read back through typed cases. One weakness: `9cb0b96a7d71`. |
| `ReadBackChannels` | closed | [V] All 72 channels asserted. One weakness: `c51504e7476d`. |
| `CaptureTime` | closed | [V] The time moves before the frame message is dispatched. |
| `ImageProduct` | closed | [V] The container is parsed record by record. |
| `MismatchedAck` | closed | [V] Stray acknowledgements carry a refusal status and the extra reads are counted. |
| Checklist 4.3 | closed | [V] The row is NO with its list. |
| Checklist 3.38 (`4858dcd5fcf2`) | **open** | See table 1.3. The stop bound is now shown. The start-slice bound is not. |
| Coverage exclusions | closed | [V] `lines.txt` names the two files not counted and gives 97.0 percent without the generated parameter file. Both figures are above 95. I did not rerun the script. |

### 1.2 Declined could-fix findings

The response gives no reason for the declines ("All 14 declined in this round"), so I judged each one myself.

| finding | verdict | reason |
| --- | --- | --- |
| `64160e471988` failure paths in the trace dump | accept | Lines are few and the coverage figure states them. |
| `4cd49be490c6` `FaultedUntilStart` | **disagree** | [V] SDD row 582 still says "each fault kind". The test was not changed in `b6778b1`. Round 1 counted five kinds of twelve. Check: count the kinds in ComponentTestsB.cpp:302 against the fault list. Fix the row or the test. |
| `28f9b2dd5716` update on change | accept | The behaviour is the framework's generated code, not this component's. |
| `1888ac9a39c7` wall-clock bounds | accept | [V] 16 full runs passed here. The risk is a loaded machine only. |
| `989e6fc377f9` unlocked reads | accept | [V] The parked check now takes the reader lock. |
| `505df4ab2107` disabled tests without a reference | accept | Ledger P26 explains them. |
| `46bbef4d00ea` count only | accept | Small. |
| `c0a4b04a44f5` oracles from the unit under test | accept | `StartSlices` no longer uses `m_start.waitedMs`. The rest are small. |
| `cf837ef6718a` `PendingAckInBudget` | **disagree** | [V] Row 578 says "inside the timeout". The stand-in can now report a wait per answer (`totalWaitMs`). [I] The test still gives pending answers no wait, so the timeout is not approached. Check: assert `totalWaitMs` just under the timeout. |

### 1.3 Findings at this commit

| finding key | must fix / could fix | file:line | what is wrong | suggested fix |
| --- | --- | --- | --- | --- |
| `c0d902da8cfc` test-tautological-assertion | must fix | `test/ut/ComponentTestsA.cpp:51` (StartSlices); `CameraManager.cpp:544-545` | [V] The slice loop ends on `m_start.waitedMs`, which counts acknowledgement waits only (`GenCpControl.cpp` adds only the wait of `controlRead`). [V] The time of `controlWrite` (up to `CONTROL_WRITE_MAX_MS`, 100 ms) is not counted, and up to 64 operations run in one slice. [I] With slow writes and fast answers one slice can hold the thread for 64 x 100 ms. [V] The test sets no write delay and measures acknowledgement waits only. [V] SDD row 551 says 1250 ms; SDD 3.10 (line 292) and ledger P28 say 1350 ms. So the test does not show the bound the design states. | Run the start with `writeDelayMs` at its limit and measure real time plus reported waits per `startStep` message. Assert at most 1350 ms. Make row 551 agree with 3.10. If the test fails, the flight loop must count write time. |
| `4858dcd5fcf2` checklist | must fix | `docs/checklist.md:row-3.38` | [V] YES rests on the timing tests. The start-slice bound is not shown (finding above). | Decide the row after `StartSlices` shows the 1350 ms bound. |
| `9cb0b96a7d71` test-tautological-assertion | could fix | `test/ut/gen_params.py` / `test/ut/ParameterCases.cpp` | [I] Enumeration and boolean rows are all set to the value 1. A row wired to another row of the same kind reads the same value and passes. | Give neighbouring rows of one kind different values where the type allows, or set and check one row at a time from a reset state. |
| `c51504e7476d` test-tautological-assertion | could fix | `test/ut/ComponentTestsB.cpp:189` | [V] The expected value comes from `RegisterTable::fromRaw`, which is code under test. SDD row 567 says "worked out in the test". A wrong conversion passes. | Write the conversion in the test for each feature kind, or add literal expected values for one row of each kind. |
| `c36ded52c811` test-weakening | could fix | `test/ut/ReviewTests.cpp:12-18` | [V] The test runs `python3` through `std::system` and discards the output. A machine without `python3` fails with no reason shown. | Keep the output on failure, and say in the SDD row that `python3` is needed. |

Totals: 2 must fix / 3 could fix / 2 open disagreements.

## 2. system-test-review (Mode B; no system plan, those checks skipped)

### 2.1 Round-1 must-fix findings

| finding | state | evidence |
| --- | --- | --- |
| No known-answer tests for `cm_check.py` | closed | [V] 12 fixtures. `CheckerFixtures` runs `selftest` and passed in every run. Each checker has a good case and at least two bad ones. |
| CM-1 compares two traces from the same code | closed by reading | [V] `usbmon` now compares the commands on the bus with the trace and fails on a line it cannot read. [I] It has not met a real capture. See `2523ffb67505`. |
| `BenchCapture` swallowed statuses | closed by reading | [V] Start time, counts, events, command response and indices are asserted. [V] The test is disabled and was not run. |

### 2.2 Declined could-fix findings

| finding | verdict | reason |
| --- | --- | --- |
| `eeb48c0c518b` CM-2 sent image not defined | accept | [V] README line 45 says so plainly. It is the project's to define. |
| `ee41d8d099ba` CM-1 starting state | accept | To settle when a camera is on the bench. |
| `9110516db68b` CM-3 limits | accept | [V] The README now states the pass rule. |
| `ff66974d2f95` row 3.33 local names | accept | YES stays right. |
| `8adc347ba057` row 4.4 | **disagree** | [V] The response says the tests run under LeakSanitizer in every run. [V] `docs/checklist.md` row 4.4 at `b6778b1` says the leak check "has not been run". Both are in the same commit range. Check: line 119 of the checklist. Run the tool's leak step or correct the response. |

### 2.3 Findings at this commit

| finding key | must fix / could fix | file:line | what is wrong | suggested fix |
| --- | --- | --- | --- | --- |
| `2523ffb67505` oracle-independence | could fix | `test/component/cm_check.py:usbmon`; `fixtures/usbmon_good.txt` | [I] The usbmon fixtures were written by the author of the parser, not taken from a kernel capture. If the real line format differs, the checker fails safe ("not a usbmon line"), so it cannot pass wrongly, but CM-1 may not run first time. [V] The bus is compared with the trace on command and address only, not length or status. | Replace the good fixture with a real capture when a camera is first on the bench. Compare the length field too. |

Totals: 0 must fix / 1 could fix / 1 open disagreement.

## Totals

| agent | must fix | could fix | open disagreements |
| --- | --- | --- | --- |
| test-quality-review | 2 | 3 | 2 |
| system-test-review | 0 | 1 | 1 |
