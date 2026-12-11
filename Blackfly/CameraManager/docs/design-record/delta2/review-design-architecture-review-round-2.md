review rounds: 3 (source: prompt) — round 2 — artifact lestarch-autobot/fprime-devices `delta2/CameraManager` @ ae161a6661c44ba4259803ca2394243fb1e79917, `Blackfly/CameraManager` (`CameraManager.fpp`, `CameraManagerTypes.fpp`, `docs/sdd.md` design sections); change since round 1: `git diff 8468c427 ae161a6 -- Blackfly/CameraManager`

# Design review — F Prime Architecture Reviewer — round 2

Reviewer file and rules as in round 1 (`.github/agents/architecture-review.agent.md` of lestarch-autobot/fprime @ 90bc32288, `_shared/phase-review-loop.md`, review-contract §0, §1/§1a, §8). Separate session, local only, nothing posted, artifact not edited. Read: the diff, the Delta 2 state of the two model files and the SDD design sections, and `docs/design-record/delta2/close-round-1.md`. The C++ was not reviewed; the F Prime pin (nasa/fprime 433db6e, `Os/ConditionVariableInterface.hpp`, `Os/CountingSemaphore.hpp`) was read to check one primitive the SDD names.

## Step 1 — classification of the model as a whole (re-run)

Unchanged: `active`; `captureIn` async (assert), `schedIn` async `Svc.Sched` drop, `pingIn` async drop, `productRecvIn` async product recv (assert); internal ports `startStep` hook, `frameReceived` block, `framesDropped` drop, `streamFailed` block; `DUMP_CONTROL_TRACE` async hook; no sync or guarded input. Event-driven with the Cyclic Notification hybrid. The change since round 1 touches annotations only in the model; no port, kind, priority or queue-full behaviour changed. `fpp-check` of the three model files against the pin and the project's `Ldc/Config`: passes.

## Categories (re-run on the whole artifact)

| # | Category | Result |
|---|---|---|
| 1 | Sync port on event-driven component | pass |
| 2 | Async port on passive component | n/a |
| 3 | Kind / port-kind incoherence | pass |
| 4 | Rate-group wiring | deferred to the topology phase |
| 5 | Unclassifiable | pass |
| 6 | Primitive misuse | round 1 findings closed; two new could-fix on the changed text (below) |
| 7 | Undocumented departure | pass: the new use of the reader task for `open()` and `streamRecover()` carries its rationale in SDD 3.2 |

## Findings

| Key | Tag | Status | Class | Site | Finding | Rewrite |
|---|---|---|---|---|---|---|
| `arch-primitive-misuse:schedIn-queued-ticks-as-time` | must-fix | closed (verified) | arch-primitive-misuse | SDD 3.6 `startStep`, `schedIn`; 3.7 `ARM` row and note; 3.12 table row "Image timeout" and last paragraph; REQ-CamMgr-018, -052; test `TicksBeforeArmNotCounted` | The second rewrite of round 1 was taken: the count is kept and the stale ticks are discarded by a named marker. `START` reports `CAPTURING` and sends one more `startStep` message (`ARM`); `schedIn` counts only "while capturing and armed". No input port has a `priority`, so the queue is first in, first out: the ticks that arrived during the last slice are ahead of `ARM` and are handled unarmed; ticks behind it are time after the capturing report. 3.12 no longer says the waiting ticks count, REQ-CamMgr-018/-052 state the interval (never before `IMAGE_TIMEOUT`, at most two periods after), and the unit test asked for is in the list (14 ticks queued in the last slice, `IMAGE_TIMEOUT` 1000, fault by tick 11 after `ARM`, not 10). The claim "while capturing and armed each handler is short" was checked against 3.6: the long handlers are the start slices (before `ARM`) and the stop (ends the capture). Verified. | — |
| `arch-primitive-misuse:captureIn-productRecvIn-assert-behind-drop-ticks` | must-fix | closed (verified) | arch-primitive-misuse | SDD 3.2 (operations paragraph), 3.5 `OPEN_WAIT_MAX_MS` and `configure`, 3.7 `OPEN`, `RESET`, 3.10 row "Longest time the component thread is busy", 3.11, 3.12 queue table and text, section 7; REQ-CamMgr-049, -053, -055; tests `OpenWaitBounded`, `ConfigureAsserts`, CM-3 | Rewrite (b) of round 1 was taken: the ports keep assert and 1500 ms is made a bound of the design. The two calls without a limit are made by the reader task and the component thread gives up after `OPEN_WAIT_MAX_MS` (1000 ms) with the slot faulted; the terms now sum to at most 1350 ms (slice), 1350 ms (`RESET`: 350 ms + 1000 ms), 1400 ms (stop). 3.12 says `drop` reserves no place and the table rows are "that arrive in 1500 ms"; `configure` asserts a queue below the rule; a call that never returns is owned in section 7; the four-requests limit is stated as a limit on the coordinator and reported to the project. With the bound enforced, ticks and pings cannot fill 32 places between two services of the queue, so the assert is no longer reachable from an unfitted slot. Verified at design level; two details of the new hand-off are the could-fix below. | — |
| `arch-primitive-misuse:schedIn-annotation-deployment-value` | could-fix | closed (verified) | arch-primitive-misuse | `CameraManager.fpp` lines 7, 23–24; `CameraManagerTypes.fpp` lines 66, 88, 94 | Annotations now read "0 to MAX_SLOT of CameraManagerCfg.hpp" and "the period given to configure"; no deployment value is left in the model. | — |
| `arch-primitive-misuse:sdd-3.2-reader-call-handoff` | could-fix | new | arch-primitive-misuse | SDD 3.2 "waits for its result on the reader's condition variable for at most `OPEN_WAIT_MAX_MS`"; "the reader stays in the call until it returns, then closes what the call opened and parks"; "`close()` is called only after the reader has parked"; 3.6 `startStep` "The first failure closes the transport" | Two points of the new hand-off are not stated so that the bound of 1500 ms can be read from the text. (1) `Os::ConditionVariable` at the F Prime pin has `pend`, `wait`, `notify`, `notifyAll` and no wait with a time limit (`Os/ConditionVariableInterface.hpp`); the wait that carries REQ-CamMgr-055 is named with a primitive that cannot give it. The pin has `Os::CountingSemaphore::waitTimeout`; the SDD's own buffer wait of the reader is a timed wait of another kind. A wait built from counted delays is longer than its count (each delay overshoots), and the margin of `RESET` to 1500 ms is 150 ms. (2) After a `streamRecover()` that does not return, the transport is open and the reader is inside a call on it. The failure path of 3.6 closes the transport, 3.2 forbids `close()` before the reader has parked, and "closes what the call opened" names nothing for a clear-halt. Who closes it, and when, is not said; if nobody does, the next start skips `OPEN` ("when it is not open") on a transport in an unknown state. Could-fix: the design decision is sound, the text is short of it. | In 3.2: name the wait, for example "waits on an `Os::CountingSemaphore` the reader gives, `waitTimeout` of `OPEN_WAIT_MAX_MS`" (or "polls the `m_reader` record, the time taken from the clock, not from a count of delays"). And: "after a timed-out `open()` or `streamRecover()` the component thread makes no transport call; the reader, when the call returns, closes the transport (also when it was open before the call) and parks", with the same words in the failure sentence of 3.6. `OpenWaitBounded` already has the third start; add "the transport is closed once before it". |
| `arch-primitive-misuse:startStep-ARM-message` | could-fix | new | arch-primitive-misuse | SDD 3.3 last paragraph (`startStep` hook, "the next tick sends it again"), 3.4 state table, 3.6 `schedIn` first sentence "While a start is running and no `startStep` message is waiting, it sends one", 3.7 `ARM` | `ARM` is a `startStep` message, and `startStep` is `hook`: a message that meets a full queue is not queued and is sent again by a tick "while a start is running". 3.6 says `START` reports `CAPTURING` and then sends `ARM`; whether the start still counts as running between the report and `ARM` is not said. If it does not, a lost `ARM` is never sent again and the slot captures with the image timeout never armed, with no event: REQ-CamMgr-018 silently off. Within the 1500 ms bound the queue cannot be full at that moment, so this is not reachable in the design as bounded; it is the one message whose loss the text does not cover. Also the "armed" condition has no member in 3.4 and no statement of where it is cleared, so an `ARM` message handled after a stop or a fault that came between the report and it (ignored only when the sequence differs, 3.6) is not ruled out by the text. | 3.6 `schedIn`: "While a start is running, or the slot is capturing and not armed, and no `startStep` message is waiting, it sends one." 3.4: add `m_armed` (bool; set by `ARM`, cleared at every capture start, stop and fault). 3.7 `ARM` row: "ignored unless the slot is `CAPTURING` in the message's sequence". Optional test line in `TicksBeforeArmNotCounted`: a stop between the capturing report and `ARM` leaves the slot idle and a later tick raises nothing. |

## Totals

| Tag | Open | Closed this round | New this round |
|---|---|---|---|
| must-fix | 0 | 2 | 0 |
| could-fix | 2 | 1 | 2 |
| low-confidence | 0 | 0 | 0 |
| routed | 0 | 0 | 0 |

Open-finding list after round 2: `arch-primitive-misuse:sdd-3.2-reader-call-handoff` (could-fix), `arch-primitive-misuse:startStep-ARM-message` (could-fix).

## Verdict

Go for the design gate from the architecture lens: 0 must-fix open. Two could-fix remain on the text of the two mechanisms added in the close of round 1; neither changes the model or a requirement.

## Checked, not a finding

- First in, first out order on which `ARM` rests: no `priority` on any port or command of the model; a later `priority` on `schedIn` or `startStep` would break it. The topology cannot set one.
- Reader task making `open()` and `streamRecover()`: the reader is parked during a capture start (3.8), the result passes through the one locked `m_reader` record, the component thread makes no transport call while the reader is in one. A start request while the reader is still in a timed-out call ends at once with `CameraOpenFailed` `TIMEOUT` and makes no call; test `OpenWaitBounded` covers it. Category 7: rationale present in 3.2.
- Two long handlers in a row: a slice sends its next `startStep` behind the ticks already queued, and a stop arrives behind the ticks before it, so the ticks drain between long handlers; the 16 of the table is per busy time, as 3.12 reads.
- `configure` asserting the queue depth (3.5): a startup assert on a deployment constant, not a path reachable in flight.
- Fault at tick N + 1 (design reviewer's finding, P1): consistent between 3.6, 3.12, REQ-CamMgr-018 and the tests (51/50, 6/5, 52/51).

## Carried to the topology phase (category 4 deferred, not findings)

- `sketch/Capture.fpp` gives each `cameraN` `queue size 10`; the SDD requires at least 32 at 100 ms and `configure` now asserts below it.
- `tickPeriodMs` and the rate-group divider from one constant (3.5).
- The limit of four capture requests to one slot in any 1500 ms is a duty of the coordinator, not yet in an interface ruling (3.12, section 7).

## Disagreement log

None. The author took rewrite (b) for the second finding and the second form of the rewrite for the first; both were offered in round 1. The two disagreements in `close-round-1.md` (`jpl:DR-4.4.6.4:CameraOpenFailed`, `L21-LOAD`) belong to other reviewers.
