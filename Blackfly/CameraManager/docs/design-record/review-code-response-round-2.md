# Code review round 2: author's response

Reviewed commit `0cf1954`. Records: `review-code-flight-round-2.md`, `review-code-tests-round-2.md`. Totals of the records (must fix / could fix / open disagreements): flight code 1 / 5 / 3, tests 2 / 4 / 3. Design changes: ledger P33, P34.

## Flight code

| Finding | Response | What changed |
|---|---|---|
| `design-code-mismatch:SDD-3.6:time-bounds-leave-out-blocking-calls`, socket open | closed | One clock for connect and HELLO: at most `SOCKET_HELLO_WAIT_MS` together (`SocketTransport::open`). |
| same, USB stream reset | closed | `streamReset()` makes no call into the device. The clear-halt is the new `streamRecover()`, called in the `RESET` step of a capture start only, where it ends its slice. A stop makes no clear-halt. Test `UsbStreamReset` asserts both. |
| same, USB open | closed | SDD 3.2 and 3.10 state that the USB open and the USB clear-halt have no limit set by the component, are each a slice of their own, and are measured by CM-3. REQ-CamMgr-049 is not claimed from the unit test for these two calls (P33). |
| `correctness-other:UsbTransport::runStream:partial-cancel-reported-as-early-end` | closed | A transfer cancelled or timed out with part of its data is counted and ends the count, and the status stays `TIMEOUT`. Only a completed short transfer is an early end. |
| `design-code-mismatch:SDD-3.6:waits-counted-in-sleeps` | closed | `waitParked` and the USB reset wait end by `Os::RawTime`. |
| D3 `correctness-ignored-status:streamReset:result-and-partial-send` | closed | A RESET record not sent whole sets `m_broken`; test `SocketConnectBounded` asserts the status. |
| D1 `correctness-other:UsbTransport::runStream:early-end-with-queue` | agreed, open | The reviewer is right: data in transfers queued behind a short one is not looked at. Left as could fix: the camera sends a payload in transfers of the size it announces, so a short transfer is the last one [I]. To check on the bench (CM-1). |
| D2 `design-code-mismatch:SDD-3.2-3.4:unused-parked-and-info` (`info()`) | agreed, open | The reviewer is right: no flight caller. Kept because the SDD interface table and two unit tests name it; putting the text into `CameraOpenFailed` is a model change for the gate. |

## Tests

| Finding | Response | What changed |
|---|---|---|
| `c0d902da8cfc` `StartSlices` | closed, flight code changed | The reviewer's case was real: with slow writes one slice ran up to 64 writes. The slice loop now also ends on 250 ms by the clock (P34). The test makes the first 40 writes take 100 ms each and asserts that no `startStep` message takes more than 1350 ms (reported answer waits plus real time). SDD row and 3.6 agree with 3.10. |
| `4858dcd5fcf2` checklist 3.38 | closed | Decided again at this commit on the two timing tests. |
| `4cd49be490c6` `FaultedUntilStart` | closed | The SDD row names the five kinds tested. |
| `cf837ef6718a` `PendingAckInBudget` | closed | Each of the four answers waits 249 ms, so the total is just under the 1000 ms wait; the wait is asserted. |
| `8adc347ba057` row 4.4 | closed | The response and the row disagreed. The unit-test build compiles and links with `-fsanitize=address` [V: `compile_commands.json`], which runs the leak check at exit on Linux; row 4.4 is decided on that. |
| `9cb0b96a7d71` same value for enumeration rows | declined | A row wired to a neighbour of the same kind is caught by `ReadBackChannels`, whose registers differ row by row. |
| `c51504e7476d` expected value from `fromRaw` | closed by wording | `fromRaw` has its own test with literal values measured on the camera (`Conversions`); the SDD row now says the expected value is that conversion of the register. |
| `c36ded52c811` `python3` output discarded | closed by wording | The SDD row says `python3` is needed. The output is not kept. |
| `2523ffb67505` usbmon fixture not from a kernel capture | agreed, open | Needs a camera: listed with CM-1 as needs bench. |
