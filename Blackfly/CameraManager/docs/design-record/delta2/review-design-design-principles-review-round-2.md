review rounds: 3 (source: prompt) — round 2 — artifact lestarch-autobot/fprime-devices `delta2/CameraManager` @ ae161a6661c44ba4259803ca2394243fb1e79917, `Blackfly/CameraManager` (`CameraManager.fpp`, `CameraManagerTypes.fpp`, `docs/sdd.md` design sections); change since round 1: `git diff 8468c427 ae161a6 -- Blackfly/CameraManager`

# Design Principles review, round 2 — Blackfly::CameraManager, Delta 2

- Reviewer: `design-principles-review.agent.md` and `_shared/phase-review-loop.md` of lestarch-autobot/fprime `system-campaign-skills` @ 90bc32288f9c74bd11fd44349d9f40eb469e23ef. Same reviewer session as round 1. Nothing posted to GitHub; artifact not edited; C++ not read.
- Read this round: the diff above (model, SDD, `test/system/plan.md` where a finding names it), the author's `docs/design-record/delta2/close-round-1.md`. Intent input and project context unchanged from round 1 (ldc-project @ 3a9c0cc9).
- Model check [V]: `fpp-check` of the three component `.fpp` files with the `.fpp` of nasa/fprime 433db6e24b6509130ff50ebf7d27920ab60b04e8: no error. The model change of this round is annotation text only.
- [V] = read in the artifact or run here; [I] = inferred.

## Ledger (whole artifact, re-walked)

Skipped (other reviewers): DR-6.3.5.3, DR-4.11.6.3, DR-4.11.4.2, DR-4.11.4.5, DR-4.11.4.6, DR-4.9.1.2.

| Rule | Round 1 | Round 2 | Basis for a change |
|---|---|---|---|
| DR-4.11.1.1.1, DR-4.11.1.1.2 | pass | pass | 3.10 gains the tick-load row, marked as an estimate |
| DR-4.11.1.3 semantics of data interfaces | fail | pass | 3.5: `configure` asserts a queue below the rule; `ConfigureAsserts` (31/32 at 100 ms, 18/19 at 1000 ms) |
| DR-4.11.1.4, DR-4.11.2.1, DR-4.11.2.2, DR-4.11.3.1, DR-4.11.3.3 | pass | pass | — |
| DR-4.11.1.5, DR-4.11.2.4, DR-4.11.4.11 | n/a (needs implementation) | same | — |
| DR-4.11.2.3, DR-4.11.4.3 | n/a | n/a | — |
| DR-4.11.4.7 use of time-outs | fail | pass for the component thread; → jpl:DR-4.11.4.7:stopReader (low-confidence) | 3.2: `open()` and `streamRecover()` handed to the reader, awaited at most `OPEN_WAIT_MAX_MS`; the one wait left without a limit is `stopReader` at shutdown (section 7) |
| DR-4.11.4.12 data set consistency | n/a, low-confidence finding | pass | 3.6: limit computed at each tick from the value then held, which the event reports; test case in `ImageTimeoutAtTickPeriods` |
| DR-4.11.4.13 thread-safe operations | n/a (needs implementation) | n/a (needs implementation) → jpl:DR-4.11.4.14:streamRecover-timeout | the reader now makes transport calls for the component thread; one path of the hand-over is not stated |
| DR-4.11.4.14 managed state transitions | pass | fail → jpl:DR-4.11.4.14:streamRecover-timeout, jpl:DR-4.11.4.14:ARM | two transitions added this round are not fully stated |
| DR-4.11.5.2 incremental verification | pass | pass | `OpenWaitBounded` with a stand-in that does not return |
| DR-4.11.5.4 stress behaviour | fail | pass | every term of the 1500 ms is a wait the component limits (3.10); a call that never returns faults the slot, no assertion (section 7 row) |
| DR-4.11.6.1, DR-4.11.6.2, DR-4.4.6.1, DR-4.4.6.8 | pass | pass | — |
| DR-4.4.6.4 visibility of state | fail | fail → jpl:DR-4.4.6.4:CameraOpenFailed (declined by the author: disagreement) | unchanged |
| DR-4.4.7.1 rollover | n/a with finding | pass | 3.6: quotient plus one when the remainder is not zero; count stops at its largest value; test with 4294967295 |
| DR-4.9.3.1, P-2.3.1 | pass | pass | — |
| P-2.3.2 unambiguous | fail | pass | 3.5 one constant; plan L5-2 check `t(ImageTimeout) - t(CaptureStarted)` within [5.0, 5.3] s; section 7 owner row |
| P-2.3.3 fault avoidance | fail | pass | as DR-4.11.5.4 |
| P-2.3.6, P-2.3.7 | pass | pass | a call that never returns: slot stays faulted, others unaffected (3.11); recovery of that slot needs a restart, stated in section 7 |

## Findings

| Key | Tag | Class | Site | Finding | Rewrite | Status |
|---|---|---|---|---|---|---|
| jpl:DR-4.11.5.4:schedIn | must-fix | jpl-DR-4.11.5.4 (also DR-4.11.4.7, P-2.3.3) | SDD 3.2, 3.5, 3.7 `OPEN`/`RESET`, 3.10, 3.11, 3.12, section 7; REQ-CamMgr-055; `OpenWaitBounded`; CM-3 | Round 1: an unbounded USB open let 10 Hz ticks fill the queue and a capture request assert. | Round 1 rewrite (b). | **closed, verified** [V]: 3.2 hands `open()` and `streamRecover()` to the reader task with a wait of at most `OPEN_WAIT_MAX_MS` (1000 ms) and a `TIMEOUT` fault; "no limit set by the component" is gone from 3.2, 3.10, 3.11; 3.10 states each term as an enforced limit (1350 ms slice, 1400 ms stop, open a slice of its own); `OpenWaitBounded` holds the call open with a stop request, a ping and 40 ticks handled; CM-3 has a pass limit (failed open and ping within 1500 ms, every other bench camera on the bus). Residue is the new finding jpl:DR-4.11.4.14:streamRecover-timeout. |
| jpl:P-2.3.2:tickPeriodMs | could-fix | jpl-P-2.3.2 | SDD 3.5, section 7; plan L5-2, note 6 | Round 1: a wrong `tickPeriodMs` was not visible and passed every test. | Round 1 rewrite, no interface change. | **closed, verified** [V]: 3.5 "one constant, never two literals"; L5-2 judges 5.0 to 5.3 s, which a period wrong by ten fails (0.6 s or about 50 s). |
| jpl:DR-4.4.7.1:IMAGE_TIMEOUT | could-fix | jpl-DR-4.4.7.1 | SDD 3.6 `schedIn`; `ImageTimeoutAtTickPeriods` | Round 1: rounding up could wrap near the top of `U32`. | Round 1 rewrite. | **closed, verified** [V]: text and test as proposed. |
| jpl:DR-4.11.1.3:configure-queue-size | could-fix | jpl-DR-4.11.1.3 | SDD 3.5; `ConfigureAsserts`; section 7 | Round 1: the queue rule was prose nothing checked. | Round 1 rewrite. | **closed, verified** [V]: `configure` asserts; test at 31/32 and 18/19; 3.5 tells a deployment of the earlier revision that it must raise the size. |
| jpl:DR-4.4.6.4:CameraOpenFailed | could-fix | jpl-DR-4.4.6.4 (also P-2.3.2) | `CameraManagerTypes.fpp` `ControlStatus`; `CameraOpenFailed(backend, status)`; SDD 3.2, 3.11 | Unchanged from round 1: `CameraOpenFailed` cannot tell "no device with this serial string / no socket at this path" from a present camera that fails to open. [V] This round adds a third cause under the same event (`TIMEOUT` of the hand-over), which narrows the gap for a hung bus but not for the unfitted slot, whose status is still `ERROR`. | As round 1 (`NOT_FOUND` in `ControlStatus`). An alternative that changes no shared type: none found; the status is the only argument that can carry it. | **open — disagreement** (author declined; see log). Could-fix: does not block. |
| jpl:DR-4.11.4.12:IMAGE_TIMEOUT | low-confidence | jpl-DR-4.11.4.12 | SDD 3.6 `schedIn` | Round 1: moment a changed `IMAGE_TIMEOUT` takes effect not stated. | — | **closed, verified** [V]: "computed at each tick from the value `IMAGE_TIMEOUT` then holds"; test case "set to 1000 at tick 20". |
| jpl:DR-4.11.4.14:streamRecover-timeout | could-fix | jpl-DR-4.11.4.14 (also DR-4.11.4.13) | SDD 3.2 ("the reader stays in the call until it returns, then closes what the call opened and parks"; "`close()` is called only after the reader has parked"), 3.6 `startStep` ("The first failure closes the transport"), 3.7 ("Every fault path sets the stop flag, calls `streamReset()`, waits for the reader to park, then closes the transport"), 3.10 busy row; `OpenWaitBounded` | New with the round 1 fix. [V] When the awaited `streamRecover()` times out, the transport is already open and the reader is inside a clear-halt on it. Three sentences then disagree: the fault path closes the transport after waiting for the reader to park (no limit stated for that wait on a fault path; the reader cannot park); 3.2 lets `close()` be called only after the reader has parked; and "closes what the call opened" names nothing for `streamRecover()`, which opens nothing. Read one way the component thread waits past the 1500 ms bound (350 + 1000 ms, plus the park wait: 1550 ms with the 200 ms of the stop); read another it closes a handle the reader is using; read the third the transport stays open after the fault. The same holds for a timed-out `open()` as to who calls `streamReset()`. [I] The implementation can satisfy it; the SDD must say which. | SDD 3.2, replace "then closes what the call opened and parks" with: "then closes the transport and parks. On this timeout the component thread makes no transport call and does not wait for the reader: it marks the transport as the reader's to close, raises the event and reports `FAULTED`." 3.7 fault-path bullet, add: "except after a timeout of a call handed to the reader (3.2), where the reader closes the transport when the call returns." `OpenWaitBounded`, add: "the faulted report follows the request within 1500 ms and no `close()` or `streamReset()` is called before the stand-in's call returns." |
| jpl:DR-4.11.4.14:ARM | could-fix | jpl-DR-4.11.4.14 (also DR-4.11.4.7) | SDD 3.3 last paragraph (`startStep` refused by a full queue), 3.6 `startStep` ("success reports `CAPTURING` … and sends one more `startStep` message, the `ARM` step"), 3.6 `schedIn` ("While a start is running and no `startStep` message is waiting, it sends one"), 3.7 `ARM`; `StartStepResent` | New with the `ARM` step. [V] `ARM` is a `startStep` message; a refused `startStep` is sent again by the next tick only "while a start is running". The SDD does not say whether the start is still running between the `CAPTURING` report and `ARM`. If it is not, an `ARM` refused by a full queue is never sent again, the timeout is never armed, and a camera that then stays silent is never faulted: the timeout is lost without any report. The queue cannot fill inside the 1500 ms bound, but frames are queued from `START` on and `imageStoredOut` is a synchronous call whose time is the receiver's. | SDD 3.6 `startStep`, after "the `ARM` step of 3.7": "The start counts as running until `ARM` is handled, so a refused `ARM` message is sent again by the next tick (3.3); a stop or a fault before `ARM` ends the start and the late `ARM` is ignored by its sequence." `StartStepResent`, add: "the same for the `ARM` message: with no frame the slot then faults at tick N + 1 after the `ARM` step." |
| jpl:DR-4.11.4.7:stopReader | low-confidence | jpl-DR-4.11.4.7 | SDD section 7 row "A `libusb` open or clear-halt that never returns" ("`stopReader` at shutdown waits for the reader task") | New with the round 1 fix. [V] The one wait left without a limit: after a hung `libusb` call the shutdown of the deployment joins a task that never returns. Low confidence because shutdown is outside the capture function and the design states it openly; it matters to an orderly restart commanded from the ground and to test teardown (`OpenWaitBounded` must release its stand-in). | Section 7 row, add: "The deployment's shutdown must therefore not depend on this join: `stopReader` waits at most `STOP_MAX_MS` for the reader and returns without joining when it has not parked" — or state that a process exit without the join is the accepted path. |

## Totals

- Round 1 findings (6): closed and verified 5 (1 must-fix, 3 could-fix, 1 low-confidence); open 1 (could-fix, disagreement).
- New in round 2 (3): could-fix 2, low-confidence 1; all three on text added by the round 1 close.
- Open now: must-fix 0, could-fix 3 (one a disagreement), low-confidence 1.

## Verdict

Review-passing for this reviewer: no must-fix open. The round 1 must-fix is closed by a verified design change. Three could-fix stay open, two of them statements the SDD needs about paths the fix added (who closes the transport after a timed-out `streamRecover()`; whether a refused `ARM` is sent again); the third is the disagreement below, left to the approver.

## Disagreement log

| Key | Reviewer | Author (close-round-1.md) | State |
|---|---|---|---|
| jpl:DR-4.4.6.4:CameraOpenFailed | Delta 2 makes "no camera on this slot" a normal condition and the request asks that it not fail the deployment; the one event raised for it cannot be told from a failed camera (DR-4.4.6.4). `NOT_FOUND` is one added enumerator; adding it after implementation costs more than now. Could-fix, because the fit list keeps the state knowable. | Declined: a new `ControlStatus` value changes a type shared with CameraSimulator and the dictionary and is not asked for by the request; the fit list tells an unfitted slot from a failed camera. Left to the approver. | Open, round 2 of 3. Both agree the fit list resolves it on the ground; the difference is whether the telemetry alone should. For the approver. |

must fix: 0  could fix: 3  open disagreements: 1
