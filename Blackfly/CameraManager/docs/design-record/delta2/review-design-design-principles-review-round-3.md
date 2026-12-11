review rounds: 3 (source: prompt) — round 3 (last) — artifact lestarch-autobot/fprime-devices `delta2/CameraManager` @ 9e3ca88d16fd7cc08cf6459030c3f15ce97c5cc8, `Blackfly/CameraManager` (`CameraManager.fpp`, `CameraManagerTypes.fpp`, `docs/sdd.md` design sections); change since round 2: `git diff ae161a6 9e3ca88 -- Blackfly/CameraManager`

# Design Principles review, round 3 — Blackfly::CameraManager, Delta 2

- Reviewer: `design-principles-review.agent.md` and `_shared/phase-review-loop.md` of lestarch-autobot/fprime `system-campaign-skills` @ 90bc32288f9c74bd11fd44349d9f40eb469e23ef. Same reviewer session as rounds 1 and 2. Nothing posted to GitHub; artifact not edited; C++ not read.
- Read this round: the diff above (SDD; the model is unchanged since round 2), the author's `docs/design-record/delta2/close-round-2.md`. Intent input and project context unchanged (ldc-project @ 3a9c0cc9).
- Model check [V]: `fpp-check` of the three component `.fpp` files with the `.fpp` of nasa/fprime 433db6e24b6509130ff50ebf7d27920ab60b04e8: no error. [V] `Os::CountingSemaphore::waitTimeout`, which 3.2 now names, exists at that pin (`Os/CountingSemaphore.hpp`).
- [V] = read in the artifact or run here; [I] = inferred.

## Ledger (whole artifact, re-walked)

Skipped (other reviewers): DR-6.3.5.3, DR-4.11.6.3, DR-4.11.4.2, DR-4.11.4.5, DR-4.11.4.6, DR-4.9.1.2.

| Rule | Round 2 | Round 3 | Basis for a change |
|---|---|---|---|
| DR-4.11.1.1.1, DR-4.11.1.1.2, DR-4.11.1.3, DR-4.11.1.4 | pass | pass | 3.10 gains the row "Open of a fitted camera", stated as not measured, with a CM-3 pass limit (500 ms) |
| DR-4.11.2.1, DR-4.11.2.2, DR-4.11.3.1, DR-4.11.3.3 | pass | pass | — |
| DR-4.11.1.5, DR-4.11.2.4, DR-4.11.4.11 | n/a (needs implementation) | same | — |
| DR-4.11.2.3, DR-4.11.4.3 | n/a | n/a | — |
| DR-4.11.4.7 use of time-outs | pass, low-confidence finding | pass | section 7: `stopReader` waits at most `STOP_MAX_MS` and returns without joining; no wait of the design is now without a limit |
| DR-4.11.4.12 | pass | pass | — |
| DR-4.11.4.13 thread-safe operations | n/a (needs implementation) | n/a (needs implementation) → jpl:DR-4.11.4.13:handover-late-give | the hand-over now names a counting semaphore; what happens to a give that follows a timeout is not stated |
| DR-4.11.4.14 managed state transitions | fail (2 findings) | pass → jpl:DR-4.11.4.14:stop-before-ARM (low-confidence) | both round 2 findings closed; one overlap of two handler conditions is left to the order of the text |
| DR-4.11.5.2, DR-4.11.5.4 | pass | pass | — |
| DR-4.11.6.1, DR-4.11.6.2, DR-4.4.6.1, DR-4.4.6.8 | pass | pass | — |
| DR-4.4.6.4 visibility of state | fail (disagreement) | fail → jpl:DR-4.4.6.4:CameraOpenFailed (disagreement, unchanged) | — |
| DR-4.4.7.1, DR-4.9.3.1 | pass | pass | — |
| P-2.3.1, P-2.3.2, P-2.3.3, P-2.3.6, P-2.3.7 | pass | pass | L5-2 bound is now 4.9 to 5.3 s; a tick period wrong by ten still fails it (0.6 s or about 50 s) |

## Findings

| Key | Tag | Class | Site | Finding | Rewrite | Status |
|---|---|---|---|---|---|---|
| jpl:DR-4.11.5.4:schedIn | must-fix | jpl-DR-4.11.5.4 | SDD 3.2, 3.10, 3.11, 3.12 | Round 1: an unbounded USB open let 10 Hz ticks fill the queue and a capture request assert. | — | closed, verified in round 2; still holds at 9e3ca88 [V] |
| jpl:P-2.3.2:tickPeriodMs | could-fix | jpl-P-2.3.2 | SDD 3.5; plan L5-2 | Round 1: a wrong `tickPeriodMs` was not visible. | — | closed, verified in round 2; still holds with the bound of 4.9 to 5.3 s [V] |
| jpl:DR-4.4.7.1:IMAGE_TIMEOUT | could-fix | jpl-DR-4.4.7.1 | SDD 3.6 `schedIn` | Round 1: rounding could wrap. | — | closed, verified in round 2 |
| jpl:DR-4.11.1.3:configure-queue-size | could-fix | jpl-DR-4.11.1.3 | SDD 3.5 | Round 1: queue rule not checked. | — | closed, verified in round 2 |
| jpl:DR-4.11.4.12:IMAGE_TIMEOUT | low-confidence | jpl-DR-4.11.4.12 | SDD 3.6 `schedIn` | Round 1: moment of effect not stated. | — | closed, verified in round 2 |
| jpl:DR-4.11.4.14:streamRecover-timeout | could-fix | jpl-DR-4.11.4.14 | SDD 3.2, 3.7 fault-path bullet; `OpenWaitBounded` | Round 2: three sentences disagreed on who closes the transport after a timed-out hand-over and whether the thread waits. | — | **closed, verified** [V]: 3.2 "On this timeout the component thread makes no transport call and does not wait for the reader: it marks the transport as the reader's to close"; the reader "closes the transport and parks"; 3.7 carries the exception; `OpenWaitBounded` checks no transport call after the timeout. The 1350 ms of the `RESET` slice therefore stands. |
| jpl:DR-4.11.4.14:ARM | could-fix | jpl-DR-4.11.4.14 | SDD 3.4 `m_armed`, 3.6 `startStep`, 3.7 `ARM`; `StartStepResent`, `TicksBeforeArmNotCounted` | Round 2: a refused `ARM` message might never be sent again. | — | **closed, verified** [V]: "The start counts as running until `ARM` is handled, so an `ARM` message refused by a full queue is sent again by the next tick"; `m_armed` cleared at every start, stop and fault; `ARM` ignored unless `CAPTURING` in its sequence; both tests extended. Residue: jpl:DR-4.11.4.14:stop-before-ARM. |
| jpl:DR-4.11.4.7:stopReader | low-confidence | jpl-DR-4.11.4.7 | SDD section 7; `OpenWaitBounded` | Round 2: shutdown joined a reader that may never return. | — | **closed, verified** [V]: `stopReader` waits at most `STOP_MAX_MS` (1400 ms) and returns without joining; test line added. |
| jpl:DR-4.4.6.4:CameraOpenFailed | could-fix | jpl-DR-4.4.6.4 (also P-2.3.2) | `CameraManagerTypes.fpp` `ControlStatus`; `CameraOpenFailed(backend, status)`; SDD 3.2, 3.11 | Unchanged: `CameraOpenFailed` cannot tell a slot with no camera from a present camera that fails to open. | `ControlStatus`: add `NOT_FOUND @< No device with the configured serial string, or no socket at the configured path`; SDD 3.2, 3.11 and `UnfittedSlotStart` as in round 1. | **open — disagreement**, for the approver (see log). Does not block. |
| jpl:DR-4.11.4.13:handover-late-give | could-fix | jpl-DR-4.11.4.13 (also DR-4.11.4.14) | SDD 3.2 ("waits for its result on an `Os::CountingSemaphore` the reader gives, with `waitTimeout` of `OPEN_WAIT_MAX_MS`"; "the reader stays in the call until it returns, then closes the transport and parks") | New with the round 2 close. [V] A counting semaphore keeps a give. The SDD does not say whether the reader gives after a call that returns past the timeout. [I] If it does, the count stays at one, and the wait of the next hand-over (the next capture start once the reader has parked, which the SDD and `OpenWaitBounded` expect to open and capture) returns at once, before that call has returned: the component thread then reads a result that is not there and goes on while the reader is inside `open()`. The implementation can avoid it; the SDD names the primitive and so must state the rule. | SDD 3.2, after "marks the transport as the reader's to close, raises the event and reports `FAULTED`": "The reader gives the semaphore only for a call the component thread still waits for: a call that returns after its timeout gives nothing, so the count is zero when the reader parks and the next hand-over waits for its own result." `OpenWaitBounded`, at "a third start opens and captures", add: "and waits for that open: with the stand-in holding the third `open()` for 200 ms, no exchange is made before it returns." | **new, open** |
| jpl:DR-4.11.4.14:stop-before-ARM | low-confidence | jpl-DR-4.11.4.14 | SDD 3.6 `captureIn`, stop ("While `CAPTURING`: …" / "While a start is running: … closes the transport … `CaptureStartAbandoned`"), 3.6 `startStep` ("The start counts as running until `ARM` is handled") | New with the round 2 close. [V] Between the `CAPTURING` report and `ARM` the slot is now both `CAPTURING` and "a start is running", so both branches of the stop handler apply. Only the first is right there (the reader is reading: stop flag, `AcquisitionStop`, `streamReset()`, park, `CaptureStopped`); the second would close the transport under a reading reader and report `CaptureStartAbandoned` after `CaptureStarted`. The order of the sentences and the test ("a stop between the capturing report and the `ARM` step leaves the slot idle") suggest the first; neither says it. Low confidence: likely read as intended. | SDD 3.6 `captureIn`, stop: change "While a start is running:" to "While a start is running and the slot is not `CAPTURING`:". `TicksBeforeArmNotCounted`: "…leaves the slot idle with `CaptureStopped`, not `CaptureStartAbandoned`…". | **new, open** |

## Totals

- All rounds: 11 findings. Closed and verified: 8 (1 must-fix, 5 could-fix, 2 low-confidence). Open: 3.
- Round 2 open list (4): closed and verified this round 3 (2 could-fix, 1 low-confidence); 1 could-fix stays a disagreement.
- New in round 3 (2): could-fix 1, low-confidence 1; both on text added by the round 2 close.
- Open at the end of the loop: must-fix 0, could-fix 2 (one a disagreement), low-confidence 1.

## Verdict

Review-passing for this reviewer at 9e3ca88: no must-fix open, and none was raised after round 1. The loop bound of three rounds is reached with three items open, none blocking, carried to the approver:

1. jpl:DR-4.4.6.4:CameraOpenFailed — disagreement, a decision on a shared type.
2. jpl:DR-4.11.4.13:handover-late-give — unverified by any later round; one sentence in 3.2 and one test line settle it, and the implementation review should check it in any case.
3. jpl:DR-4.11.4.14:stop-before-ARM — low-confidence wording.

## Disagreement log

| Key | Reviewer | Author (close-round-1.md, close-round-2.md) | State |
|---|---|---|---|
| jpl:DR-4.4.6.4:CameraOpenFailed | Delta 2 makes "no camera on this slot" a normal condition; the one event raised for it cannot be told from a failed camera (DR-4.4.6.4). `NOT_FOUND` is one added enumerator, cheaper now than after implementation. Could-fix, because the fit list keeps the state knowable. | Declined: a new `ControlStatus` value changes a type shared with CameraSimulator and the dictionary and is not asked for by the request; the fit list tells an unfitted slot from a failed camera. | Open at the end of round 3 of 3; positions unchanged since round 1. For the approver. |

must fix: 0  could fix: 2  open disagreements: 1
