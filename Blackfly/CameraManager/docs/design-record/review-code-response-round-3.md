# Code review round 3 (last): author's response

Reviewed commit `0a8ecda`. Records: `review-code-flight-round-3.md` (0 must fix / 5 could fix / 0 disagreements), `review-code-tests-round-3.md` (1 / 3 / 0). The round bound is used: no reviewer has read the changes below.

| Finding | Response | What changed |
|---|---|---|
| `c0d902da8cfc` `StartSlices` passes a mutant without the clock condition (must fix) | fixed, not re-reviewed | The test counts the control writes of each `startStep` message while the writes are slow and asserts the most is 3. With the clock condition removed the count is 7 and the test fails [V: author's mutation run, `ComponentTestsA.cpp:97`]. |
| `c0d902da8cfc` wording, and flight N1 `startStep-says-1250` | closed | SDD 3.6 says 1350 ms with the control write; the queue note of 3.5 points to 3.10. |
| `cf837ef6718a` total of the waits | closed | `PendingAckInBudget` asserts the waits of the exchange add up to 996 ms. |
| Flight N2 `clear-halt-not-a-slice-of-its-own` | closed by wording | SDD 3.2 and 3.10 say the clear-halt ends its slice after up to 1350 ms of exchanges, and that CM-3 must show a clear-halt under 150 ms. |
| Flight N3 `cancelled-with-all-data-kept-as-timeout` | closed | `cut` is set only when the transfer is short. |
| D1 early end with transfers queued | open, could fix | Needs the bench (CM-1). |
| D2 `info()` without a flight caller | open, could fix | Model change for the gate. |
| `2523ffb67505` usbmon fixture | open, could fix | Needs a camera. |
