review rounds: 3 (source: prompt) — round 3 (last) — artifact lestarch-autobot/fprime-devices `delta2/CameraManager` @ 9e3ca88d16fd7cc08cf6459030c3f15ce97c5cc8, `Blackfly/CameraManager` (`CameraManager.fpp`, `CameraManagerTypes.fpp`, `docs/sdd.md` design sections); change since round 2: `git diff ae161a6 9e3ca88 -- Blackfly/CameraManager`

# Design review — F Prime Architecture Reviewer — round 3

Reviewer file and rules as in rounds 1 and 2 (`.github/agents/architecture-review.agent.md` of lestarch-autobot/fprime @ 90bc32288, `_shared/phase-review-loop.md`, review-contract §0, §1/§1a, §8). Separate session, local only, nothing posted, artifact not edited. Read: the diff, the SDD design sections in their round 3 state, and `docs/design-record/delta2/close-round-2.md`. The C++ was not reviewed.

## Step 1 — classification of the model as a whole (re-run)

Unchanged: `active`; `captureIn` async (assert), `schedIn` async `Svc.Sched` drop, `pingIn` async drop, `productRecvIn` async product recv (assert); internal ports `startStep` hook, `frameReceived` block, `framesDropped` drop, `streamFailed` block; `DUMP_CONTROL_TRACE` async hook; no sync or guarded input; no `priority`. Event-driven with the Cyclic Notification hybrid. The model files have no change since round 2 (`git diff ae161a6 9e3ca88 -- '*.fpp'` is empty), so the `fpp-check` pass of round 2 (pin 433db6e, project `Ldc/Config`) stands.

## Categories (re-run on the whole artifact)

| # | Category | Result |
|---|---|---|
| 1 | Sync port on event-driven component | pass |
| 2 | Async port on passive component | n/a |
| 3 | Kind / port-kind incoherence | pass |
| 4 | Rate-group wiring | deferred to the topology phase |
| 5 | Unclassifiable | pass |
| 6 | Primitive misuse | pass: both round 2 findings closed |
| 7 | Undocumented departure | pass: reader task, mutex, and now the counting semaphore each carry their rationale in SDD 3.2 |

## Findings

| Key | Tag | Status | Class | Site | Finding | Rewrite |
|---|---|---|---|---|---|---|
| `arch-primitive-misuse:schedIn-queued-ticks-as-time` | must-fix | closed in round 2 (verified); still closed | arch-primitive-misuse | SDD 3.6, 3.7 `ARM`, 3.12 | No change against it in this round; the `ARM` text was made tighter (see the last row). | — |
| `arch-primitive-misuse:captureIn-productRecvIn-assert-behind-drop-ticks` | must-fix | closed in round 2 (verified); still closed | arch-primitive-misuse | SDD 3.2, 3.10, 3.12 | The bound of 1500 ms now rests on a wait the pin provides (next row). | — |
| `arch-primitive-misuse:schedIn-annotation-deployment-value` | could-fix | closed in round 2 (verified); still closed | arch-primitive-misuse | `CameraManager.fpp`, `CameraManagerTypes.fpp` | Model unchanged since round 2. | — |
| `arch-primitive-misuse:sdd-3.2-reader-call-handoff` | could-fix | closed (verified) | arch-primitive-misuse | SDD 3.2 operations paragraph; 3.7 fault-path note; 3.10 row "Open of a fitted camera"; section 7; test `OpenWaitBounded` | Both points are stated. (1) The wait is named: "an `Os::CountingSemaphore` the reader gives, with `waitTimeout` of `OPEN_WAIT_MAX_MS`"; the pin has that call (`Os/CountingSemaphore.hpp`), so the limit is the primitive's own and not a count of delays. (2) Ownership of the transport after a timeout: "the component thread makes no transport call and does not wait for the reader: it marks the transport as the reader's to close", "the reader ... closes the transport and parks", and the general fault-path rule of 3.7 carries the exception. The same holds for the clear-halt, where the transport was open before the call. `OpenWaitBounded` checks both. Verified. | — |
| `arch-primitive-misuse:startStep-ARM-message` | could-fix | closed (verified) | arch-primitive-misuse | SDD 3.4 (`m_armed`, `m_ticksSinceImage`), 3.6 `startStep`, 3.7 `ARM` row; tests `StartStepResent`, `TicksBeforeArmNotCounted` | 3.6: "The start counts as running until `ARM` is handled, so an `ARM` message refused by a full queue is sent again by the next tick"; this makes the unchanged first sentence of `schedIn` ("While a start is running and no `startStep` message is waiting, it sends one") cover `ARM`. 3.4 has `m_armed`, "cleared at every capture start, stop and fault". 3.7: `ARM` "ignored unless the slot is `CAPTURING` in the message's sequence". Both tests carry the new cases (refused `ARM` sent again and the fault at tick N + 1 after it; a stop between the capturing report and `ARM`). Verified. | — |

No new finding in this round.

## Totals

| Tag | Open | Closed this round | New this round |
|---|---|---|---|
| must-fix | 0 | 0 | 0 |
| could-fix | 0 | 2 | 0 |
| low-confidence | 0 | 0 | 0 |
| routed | 0 | 0 | 0 |

Over the three rounds: 2 must-fix and 3 could-fix raised, all closed and verified. Open-finding list: empty.

## Verdict

Go for the design gate from the architecture lens: no finding open. The component kind and port-kind profile are coherent and were not changed by Delta 2; the two consequences of the tenfold tick rate (queued ticks counted as time, asserting ports behind a queue that an unbounded call could fill) are closed in the design.

## Checked, not a finding

- Changed items of this round outside my findings: REQ-CamMgr-050 wording; 3.10 row "Open of a fitted camera" (the 1000 ms limit now also applies to a fitted camera; stated as not measured, CM-3 pass limit 500 ms); `stopReader` returning without a join after `STOP_MAX_MS` (section 7). None changes a port, the queue arithmetic or the thread model. The last is a shutdown path with its owner named; the design-principles reviewer raised it.
- Note for the implementation, not a finding of the design: a semaphore given by the reader after the component thread has timed out stays counted. 3.2 already forbids a start until the reader has parked and passes the result through the `m_reader` record; the next wait must not be satisfied by that late give (drain it when the reader parks, or check the record's request number after the wait).
- First in, first out order on which `ARM` rests: still no `priority` in the model.

## Carried to the topology phase (category 4 deferred, not findings)

- `sketch/Capture.fpp` gives each `cameraN` `queue size 10`; the SDD requires at least 32 at 100 ms and `configure` asserts below it.
- `tickPeriodMs` and the rate-group divider from one constant (3.5).
- The limit of four capture requests to one slot in any 1500 ms is a duty of the coordinator, not yet in an interface ruling (3.12, section 7).

## Disagreement log

None of mine in any round. The one disagreement open in `close-round-2.md` (`jpl:DR-4.4.6.4:CameraOpenFailed`, design principles, left to the approver) is another reviewer's.
