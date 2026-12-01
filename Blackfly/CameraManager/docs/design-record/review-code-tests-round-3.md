# CameraManager test review, round 3 of 3 (last)

Reviewed: `lestarch-autobot/fprime-devices`, branch `campaign/CamMgr`, commit `0a8ecdaef0fd516f911ba6dff072025e281bb593` (code and test change `9c7d6db`). Round 2 read `0cf1954`.
Local review only. Nothing was posted to GitHub. The component in the checkout was not edited.
[V] is a fact I checked. [I] is an inference.

## What was run

- [V] The unit-test executable built from `0a8ecda`. The compile and link lines carry `-fsanitize=address,undefined,leak`.
- [V] One full run: 88 tests passed, 2 disabled.
- [V] 150 runs each of `RandomCapture`, `DropReportResent`, `StartSlices`, `PendingAckInBudget`: 0 failures.
- [V] Full suite repeats: 15 runs, 0 failures.
- [V] One mutation, built outside the checkout: a copy of `CameraManager.cpp` with the new clock condition of the slice loop removed (`elapsedUs < START_SLICE_MS * 1000` made always true), compiled to its own object and linked in front of the component library. The linker reported the mutated definition as the one used.
- Not run: a thread sanitizer, the coverage script, the two disabled bench tests (no camera).

## 1. test-quality-review

### 1.1 Round-2 must-fix findings

| finding | state | evidence |
| --- | --- | --- |
| `c0d902da8cfc` `StartSlices` | **flight code fixed; test still open** | [V] The slice loop now also ends on 250 ms by the clock (`CameraManager.cpp`, `startStep_internalInterfaceHandler`). [V] With that condition removed, `StartSlices` still passed 3 of 3 runs. So the test does not show the bound it was changed to show. See 1.3. |
| `4858dcd5fcf2` checklist 3.38 | closed | [V] The code now agrees with SDD 3.10 by reading. The stop bound is shown by `StopBounded`. [I] The row's stated basis ("the two timing tests") is half right until `StartSlices` can fail. |

### 1.2 Round-2 disagreements and declined could-fix findings

| finding | verdict | reason |
| --- | --- | --- |
| `4cd49be490c6` `FaultedUntilStart` | closed | [V] The SDD row names the five kinds the test runs. |
| `cf837ef6718a` `PendingAckInBudget` | closed | [V] Each of the four answers waits 249 ms (996 ms of 1000). [V] 150 runs passed. Small residue in 1.3. |
| `9cb0b96a7d71` same value for enumeration rows (declined) | accept | [I] A cross-wired register of the same kind shows in the write tests and in `ReadBackChannels`. |
| `c51504e7476d` expected value from `fromRaw` (closed by wording) | accept | [V] The SDD row now says what the test does. `Conversions` holds the literal values. |
| `c36ded52c811` `python3` (closed by wording) | accept | [V] The SDD row states the need. |

### 1.3 Findings at this commit

| finding key | must fix / could fix | file:line | what is wrong | suggested fix |
| --- | --- | --- | --- | --- |
| `c0d902da8cfc` test-tautological-assertion | must fix | `test/ut/ComponentTestsA.cpp:51-97` (StartSlices) | [V] The mutant without the clock condition passes the test (3 of 3). [I] Reason: a slice of seven slow writes with 40 ms answers adds to 980 ms, under the 1350 ms limit, so only the slice with the late answer can exceed it, and where that answer falls in its slice is not controlled. [V] The only late answer is on `Height`; nothing asserts that it meets slow writes. | Make the test fail on the mutant. For example: assert that during the slow writes no `startStep` message makes more than three control writes (count them in `onControl` per message), or place the late answer after at least two slow writes in its slice and assert that. Rerun the mutation. |
| `c0d902da8cfc` (wording) | could fix | `docs/sdd.md:218` | [V] The `startStep` paragraph of 3.6 still says "at most `START_SLICE_MS` plus one acknowledgement wait (1250 ms)". Section 3.10 and row `StartSlices` say 1350 ms. The response says they agree. | Change line 218 to 1350 ms with the one more write. |
| `cf837ef6718a` test-count-only-without-payload | could fix | `test/ut/ComponentTestsA.cpp:372-380` | [V] The wait is asserted as "at least 249 ms" on the largest single wait. The total of 996 ms is not asserted. | Assert the sum of the reported waits of the exchange equals 996 ms. |

Totals: 1 must fix / 2 could fix / 0 open disagreements.

## 2. system-test-review (Mode B; no system plan, those checks skipped)

| finding | verdict | reason |
| --- | --- | --- |
| `8adc347ba057` row 4.4 | closed | [V] The build carries the address and leak sanitizers and every run here passed with no report. Row 4.4 is YES with that reason, overridden by the reviewer and marked so. |
| `2523ffb67505` usbmon fixture not from a kernel capture | agreed, stays open as could fix | Needs a camera. The checker fails safe on a line it cannot read. |

No change was made to `test/component/` or `BenchTests.cpp` in this round. No new finding.

Totals: 0 must fix / 1 could fix / 0 open disagreements.

## State at the end of three rounds

- Closed by evidence: 16 of the 17 round-1 must-fix findings.
- Open: `StartSlices` cannot fail on the fault it guards (test only; the flight code is fixed by reading).
- Shown by reading only, waiting for a camera: CM-1 bus-against-trace check, `BenchCapture` assertions, the 57 register addresses not in the snapshot.

## Totals

| agent | must fix | could fix | open disagreements |
| --- | --- | --- | --- |
| test-quality-review | 1 | 2 | 0 |
| system-test-review | 0 | 1 | 0 |
