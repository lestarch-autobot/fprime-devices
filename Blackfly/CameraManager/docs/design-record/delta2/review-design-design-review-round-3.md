review rounds: 3 (source: prompt) — round 3 (last) — commit reviewed: lestarch-autobot/fprime-devices `delta2/CameraManager` @ 9e3ca88d16fd7cc08cf6459030c3f15ce97c5cc8, `Blackfly/CameraManager` (`CameraManager.fpp`, `CameraManagerTypes.fpp`, `docs/sdd.md` design sections); change since round 2: `git diff ae161a6 9e3ca88 -- Blackfly/CameraManager`

# Design review — CameraManager, Delta 2 — design-review, round 3

Same reviewer, rules and intent input as rounds 1 and 2. Local only: nothing posted to GitHub, artifact not edited, C++ not reviewed. Read for this round: the diff, the changed sections of `docs/sdd.md` at 9e3ca88 (2, 3.2, 3.4, 3.6, 3.7, 3.10, 7, 8, 9) and `docs/design-record/delta2/close-round-2.md`.

Set-level checks re-run on the whole artifact:

| Check | Result |
|---|---|
| `fpp-check` of `Blackfly/CameraManager/*.fpp` against nasa/fprime 433db6e2 | no error; the model is unchanged since round 2 |
| Intent: twelve instances | pass, unchanged |
| Intent: unfitted slot must not fail the deployment | pass: no camera call at `configure`; failed open limited to `OPEN_WAIT_MAX_MS`; after a timeout the component thread makes no transport call |
| Intent: 10 Hz tick, timeouts and start steps keep their durations | pass, unchanged; `ARM` loss now covered |
| Intent: no vendor XML, guide or SDK material | pass: none in the diff |
| Scope (category 4) | pass: every change of this round answers a round 2 finding; no requirement added, REQ-CamMgr-050 reworded only |
| Missed reuse (category 9) | pass: the bounded wait uses `Os::CountingSemaphore::waitTimeout`, which exists at the pin |

`design-needs-human-adjudication`: not raised.

## Findings

Round 1 keys, all closed and verified in round 2, are listed for the record; none is reopened by the round 3 change.

| Key | Tag | Class | Site | Finding | Rewrite | Status |
|---|---|---|---|---|---|---|
| `design-intent-mismatch:sdd-3.12-image-timeout-interval` | must-fix | design-intent-mismatch | `docs/sdd.md` 3.6, 3.12, REQ-CamMgr-018 | Round 1: fault up to one period early. | — | closed, verified (round 2); unchanged |
| `design-intent-mismatch:sdd-3.11-failed-usb-open` | must-fix | design-intent-mismatch | `docs/sdd.md` 3.2, 3.10, 3.11, REQ-CamMgr-055 | Round 1: busy time not limited for the USB open. | — | closed, verified (round 2); the round 3 change keeps the limit (wait named, no transport call after the timeout) |
| `design-fprime-anti-pattern:captureIn-overflow-assert` | low-confidence | design-fprime-anti-pattern | `docs/sdd.md` 3.12, section 7 | Round 1: caller's rate an assumption. | — | closed, verified (round 2); unchanged |
| `design-behavioral-regression:sdd-3.12-ticks-queued-at-start` | could-fix | design-behavioral-regression | `docs/sdd.md` 3.6, 3.7 `ARM` | Round 1: queued ticks counted. | — | closed, verified (round 2) |
| `design-behavioral-regression:sdd-3.5-queue-rule` | could-fix | design-behavioral-regression | `docs/sdd.md` 3.5 | Round 1: queue rule change. | — | closed, verified (round 2); unchanged |
| `design-margin-erosion:sdd-3.10-tick-load` | could-fix | design-margin-erosion | `docs/sdd.md` 3.10 | Round 1: no tick-load figure. | — | closed, verified (round 2); unchanged |
| `design-fprime-anti-pattern:model-comments-deployment-values` | could-fix | design-fprime-anti-pattern | model annotations | Round 1: deployment values in the model. | — | closed, verified (round 2); unchanged |
| `design-fprime-anti-pattern:configure-tickPeriodMs` | low-confidence | design-fprime-anti-pattern | `docs/sdd.md` 3.5, L5-2 | Round 1: wrong period silent. | — | closed, verified (round 2); L5-2's bound is now 4.9 to 5.3 s, which a factor-ten error still fails |
| `design-under-scoped:sdd-3.7-ARM-message-lost` | could-fix | design-under-scoped | `docs/sdd.md` 3.4, 3.6 `startStep`, 3.7 `ARM`, `StartStepResent`, `TicksBeforeArmNotCounted` | Round 2: a refused `ARM` message was not sent again; no armed flag. | Taken. | **closed, verified**: 3.6 says the start counts as running until `ARM` is handled, so the resend rule of `schedIn` covers it; `m_armed` is in 3.4 with where it is set and cleared and the `m_ticksSinceImage` row is corrected; `ARM` is ignored unless capturing in its sequence; both tests carry the case. |
| `design-margin-erosion:sdd-3.2-OPEN_WAIT_MAX_MS` | could-fix | design-margin-erosion | `docs/sdd.md` 3.2, 3.10 row "Open of a fitted camera", CM-3 | Round 2: no figure for the open of a fitted camera against 1000 ms. | Taken in part. | **closed, verified** as far as the design lane can: 3.2 and 3.10 state that the limit now applies to a fitted camera and that no time is measured; CM-3 passes under 500 ms (half the limit) with every bench camera on the bus; twelve opens are assigned to L2-1. The figure itself needs the bench and stays open for the run; I accept the author's "fixed in part", no disagreement. |
| `design-under-scoped:sdd-3.2-reader-semaphore-late-give` | low-confidence | design-under-scoped | `docs/sdd.md` 3.2 ("waits for its result on an `Os::CountingSemaphore` the reader gives, with `waitTimeout`") | New in round 3 (changed item). After a timeout the reader is still in the call and gives the semaphore when the call returns, with nobody waiting. A counting semaphore keeps that count, so the wait of the next handed call (the third start of `OpenWaitBounded`) would return at once, before its open has ended, unless the count is cleared or the result is matched to the call. 3.2 does not say which. Low confidence: this is one sentence from an implementation detail, and `OpenWaitBounded` ("a third start opens and captures") would show the fault in unit test. | Add to 3.2 one sentence: the reader does not give the semaphore for a call the component thread has given up (or: each handed call carries a number, and a result with another number is discarded and the wait repeated within the same limit). |

## Totals

Round 2 open findings: 2, of which closed and verified 2, reopened 0, in disagreement 0.
Open after round 3 — must fix: 0   could fix: 0   low-confidence: 1 (new)   routed (`design-needs-human-adjudication`): 0   open disagreements: 0
Over three rounds: 11 findings (2 must-fix, 6 could-fix, 3 low-confidence); 10 closed and verified.

## Verdict

Go from this reviewer for the design gate: no open must-fix, no disagreement. One low-confidence item is left for the author or the implementation (`design-under-scoped:sdd-3.2-reader-semaphore-late-give`). For the approver: the author's proposals P1 to P3 (REQ-CamMgr-018, -052, -054, -055) change requirements, and the open time of a fitted camera against `OPEN_WAIT_MAX_MS` is not measured until CM-3 and L2-1 run.

## Disagreement log

| Round | Key | Author position | Reviewer position | Status |
|---|---|---|---|---|
| 1 | eight round 1 keys | fixed (`close-round-1.md`) | verified in round 2 | no disagreement |
| 2 | `design-under-scoped:sdd-3.7-ARM-message-lost` | fixed | verified | no disagreement |
| 2 | `design-margin-erosion:sdd-3.2-OPEN_WAIT_MAX_MS` | fixed in part: no figure exists without the bench | accepted; the figure is left to CM-3 and L2-1 | no disagreement |

The disagreement in the author's log (`jpl:DR-4.4.6.4:CameraOpenFailed`) belongs to the design-principles reviewer and is not judged here.
