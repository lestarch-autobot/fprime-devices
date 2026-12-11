review rounds: 3 (source: prompt) — gate-1 loop, round 2 — artifact lestarch-autobot/fprime-devices `delta2/CameraManager` @ ba7a6a27e87867863a9c52553bae6ef5ed4b5883, `Blackfly/CameraManager` (`CameraManager.fpp`, `CameraManagerTypes.fpp`, `docs/sdd.md` design sections, unit-test list and ledger for contradictions only); change since round 1 of this loop: `git diff 2b4408c ba7a6a2 -- Blackfly/CameraManager`; rulings and SSDD: lestarch-autobot/ldc-project `devel` @ f65568f

# Design review — F Prime Architecture Reviewer — gate-1 loop, round 2

Reviewer file and rules as before (`.github/agents/architecture-review.agent.md` of lestarch-autobot/fprime @ 90bc32288, `_shared/phase-review-loop.md`, review-contract §0, §1/§1a, §8). Separate session, local only, nothing posted, artifact not edited. Read: the diff, the changed SDD passages in place (3.2, section 7, unit-test list), `docs/design-record/delta2/close-gate1-round-1.md`. The C++ was not reviewed.

## Step 1 — classification of the model as a whole (re-run)

Unchanged: `active`; `captureIn` async (assert), `schedIn` async `Svc.Sched` drop, `pingIn` async drop, `productRecvIn` async product recv (assert); internal ports `startStep` hook, `frameReceived` block, `framesDropped` drop, `streamFailed` block; `DUMP_CONTROL_TRACE` async hook; no sync or guarded input; no `priority`. Event-driven with the Cyclic Notification hybrid. The model files have no change (`git diff ae161a6 ba7a6a2 -- '*.fpp'` is empty); the earlier `fpp-check` pass stands.

## Categories (re-run on the whole artifact)

| # | Category | Result |
|---|---|---|
| 1 | Sync port on event-driven component | pass |
| 2 | Async port on passive component | n/a |
| 3 | Kind / port-kind incoherence | pass |
| 4 | Rate-group wiring | deferred to the topology phase |
| 5 | Unclassifiable | pass |
| 6 | Primitive misuse | pass: the one open finding is closed |
| 7 | Undocumented departure | pass |

## Rulings binding CameraManager (re-checked)

R-17, R-21, R-22, R-31 applied and R-19/R-20 reflected, as recorded in round 1 of this loop; the change of this round touches none of those texts except the ledger row of R-21, which now says D2-1 closes "once the topology carries it" (the sketch still has `queue size 10`). Nothing in the changed text contradicts a ruling or the SSDD at f65568f.

## Findings

| Key | Tag | Status | Class | Site | Finding | Rewrite |
|---|---|---|---|---|---|---|
| `arch-primitive-misuse:schedIn-queued-ticks-as-time` | must-fix | closed (first loop, round 2); still closed | arch-primitive-misuse | SDD 3.6, 3.7, 3.12 | `StartStepResent` now also traces to REQ-CamMgr-018; no change of behaviour. | — |
| `arch-primitive-misuse:captureIn-productRecvIn-assert-behind-drop-ticks` | must-fix | closed (first loop, round 2); still closed | arch-primitive-misuse | SDD 3.2, 3.10, 3.12 | No change against it. The hand-over rule of this round adds no wait to the component thread: after a timed-out wait it takes a mutex the reader holds only for a test, a store and a give (3.2: the reader never holds it during a transport or port call), so the 1350 ms terms of 3.10 stand. | — |
| `arch-primitive-misuse:schedIn-annotation-deployment-value` | could-fix | closed (first loop, round 2); still closed | arch-primitive-misuse | model annotations | Model unchanged. | — |
| `arch-primitive-misuse:startStep-ARM-message` | could-fix | closed (first loop, round 3); still closed | arch-primitive-misuse | SDD 3.4, 3.6, 3.7 | No change against it. | — |
| `arch-primitive-misuse:sdd-3.2-reader-call-handoff` | could-fix | closed (verified) | arch-primitive-misuse | SDD 3.2 operations paragraph; test `OpenWaitBounded` | The rewrite was taken as written. 3.2 now says the reader tests for a waiting component thread, stores the result and gives the semaphore under the `m_reader` mutex, and the component thread, after a timed-out wait, takes the mutex and either finds the result (takes the semaphore, goes on) or withdraws the wait and hands the transport to the reader, under the same mutex. Both orders at the 1000 ms edge now end in one agreed owner of the transport and a count of zero when the reader parks. `OpenWaitBounded` has the edge case (the stand-in released after `waitTimeout` has returned and before the mutex is taken; either outcome, count zero). Verified. | — |

No new finding in this round.

## Totals

| Tag | Open | Closed this round | New this round |
|---|---|---|---|
| must-fix | 0 | 0 | 0 |
| could-fix | 0 | 1 | 0 |
| low-confidence | 0 | 0 | 0 |
| routed | 0 | 0 | 0 |

Open-finding list: empty.

## Verdict

Go for the design gate from the architecture lens: no finding open.

## Checked, not a finding

- New text outside my finding. Section 7 idle-off row now names the event by transport state (`ControlFailed` when the transport was open, `CameraOpenFailed` when not): agrees with 3.7 `OPEN` ("when it is not open") and REQ-CamMgr-020/-040. New unit test `CameraLostWhileIdle` (ticks while idle raise nothing; the next start faults with `ControlFailed`, closes the transport; a second start opens and captures): agrees with that row and makes no call from an idle slot, so nothing is added to the tick handler.
- Mutex with semaphore: the semaphore is given while the mutex is held and taken by the component thread while it holds the mutex only when the result is already stored (count one), so that take cannot block; no lock-order pair is formed. Note for the implementation: use a take that cannot wait there (`waitTimeout` of zero or the try form).
- First in, first out order on which `ARM` rests: still no `priority` in the model.

## Carried to the topology phase and the project session (category 4 deferred, not findings)

- `docs/design-record/sketch/Capture.fpp` at f65568f gives each `cameraN` `queue size 10`; R-21 says 32 (now also stated in the ledger).
- `tickPeriodMs` and the rate-group divider from one constant (SDD 3.5).
- R-31's project part (L2-21, L5-9 in the project plan; REQ-LDC-112 in `allocation.md`) not yet in the project files at f65568f.

## Disagreement log

None. `close-gate1-round-1.md` records no open disagreement.
