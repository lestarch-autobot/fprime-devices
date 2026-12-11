review rounds: 3 (source: prompt) — round 1 — artifact lestarch-autobot/fprime-devices `delta2/CameraManager` @ 8468c427fdf33eba9b8c211ddaee6512c82c4984, `Blackfly/CameraManager` (`CameraManager.fpp`, `CameraManagerTypes.fpp`, `docs/sdd.md` design sections); Delta 2 diff from 4ff9422eaa48abb45daa4290b598c99262f2acb9

# Design review — F Prime Architecture Reviewer — round 1

Reviewer file: `.github/agents/architecture-review.agent.md` of lestarch-autobot/fprime `system-campaign-skills` @ 90bc32288f9c74bd11fd44349d9f40eb469e23ef, with `_shared/phase-review-loop.md`, `_shared/review-contract.md` §0, §1/§1a, §8, and `docs/user-manual/framework/component-and-port-selection.md` of the same checkout. Separate session, local only, nothing posted. The C++ was not reviewed; it was read at two places only to confirm what the SDD text says about tick counting.

Intent input read: SDD section 2 (requirements table); `docs/ask.md` of lestarch-autobot/ldc-project @ 3a9c0cc (whole, with "Delta 2 to the ask"); the author's task; `docs/ssdd.md`, `docs/design-record/allocation.md`, `sketch/`, `interface-rulings.md` as context.

## Step 1 — classification of the model as a whole

| Item | Value |
|---|---|
| Component kind | `active` |
| Input ports | `captureIn` async (assert on full); `schedIn` async `Svc.Sched` drop; `pingIn` async drop; `productRecvIn` async product recv (assert on full) |
| Internal ports | `startStep` hook; `frameReceived` block; `framesDropped` drop; `streamFailed` block |
| Commands | `DUMP_CONTROL_TRACE` async, hook |
| Sync / guarded inputs | none |
| Pattern | Event-driven, with the Cyclic Notification hybrid (`async` `Svc.Sched` on an active component). Classified cleanly. |

Delta 2 changes no port, command, kind or queue-full behaviour in the model (comments only). `fpp-check` of the two model files with `CameraFeatureTypes.fpp`, against nasa/fprime 433db6e and the project's `Ldc/Config` constants: passes. Step 2 (erosion) n/a per preamble.

## Categories

| # | Category | Result |
|---|---|---|
| 1 | Sync port on event-driven component | pass: no sync or guarded input |
| 2 | Async port on passive component | n/a: active |
| 3 | Kind / port-kind incoherence | pass: active, every input async |
| 4 | Rate-group wiring | deferred to the topology phase (see "Carried to the topology phase") |
| 5 | Unclassifiable | pass |
| 6 | Primitive misuse | two findings (below); the stream reader task and its mutex are checked and not a finding (below) |
| 7 | Undocumented departure | pass: the departures (own reader task, raw mutex with condition variable) carry their rationale in SDD 3.2 |

## Findings

| Key | Tag | Class | Site | Finding | Rewrite |
|---|---|---|---|---|---|
| `arch-primitive-misuse:schedIn-queued-ticks-as-time` | must-fix | arch-primitive-misuse | SDD 3.12 (table row "Image timeout" and the paragraph after the queue table), 3.6 `schedIn`, 3.4 `m_ticksSinceImage`; REQ-CamMgr-018, -052 | `schedIn` is `async`: a tick is a queued notification, handled "roughly at the cycle interval" (selection guide, Cyclic Notification Pattern), not at it. The design counts handled ticks as elapsed time. During a start slice the thread is busy up to 1350 ms (3.10); at 100 ms up to 14 ticks wait in the queue (3.12 says so). The `START` step zeroes the count and the slot becomes `CAPTURING` in that same slice; the waiting ticks are then handled "one after the other; each counts toward the image timeout" (3.12). They are ticks of time before the capture began. So the timeout for the first image is short by the length of the last start slice: up to about 1.3 s at 100 ms, against at most about one period at 1000 ms. This makes two SDD statements false: "the fault comes between `IMAGE_TIMEOUT` and `IMAGE_TIMEOUT` plus one period ... at every period" and REQ-CamMgr-052's "the same at every configured tick period, within one tick period" (the request: "timeouts ... counted in ticks must keep their durations"). With `IMAGE_TIMEOUT` set by command to 1300 ms or less the slot can fault at capture start with no capture time elapsed. Tagged must-fix under contract §1a (a documented claim the change makes false). The test list has no case for it: `ImageTimeoutAtTickPeriods` drives ticks one by one, and `TickFloodWhileBusy` ends the start with a stop. | Make the tick the notification and the clock the measure: record the time of capture start and of each frame (the component has `timeGetOut`), and on each tick fault when now minus that time is at least `IMAGE_TIMEOUT`. `tickPeriodMs` then only sets the resolution, and the 3.5 hazard "a wrong value scales the image timeout" goes away. Or keep the count and discard the ticks that were queued before the capture began (`Svc.Sched` carries no time, so the design must name the marker it uses, for example: ignore ticks after `START` until one is handled with no tick queued behind it); in either form state the early bound in 3.12 and REQ-CamMgr-052, and add a unit test: 14 ticks queued during the last start slice, then no frame; the fault comes at `IMAGE_TIMEOUT` after `CaptureStarted`, not before. This touches REQ-CamMgr-018/-052 wording (elicitation if the requirement text changes). |
| `arch-primitive-misuse:captureIn-productRecvIn-assert-behind-drop-ticks` | must-fix | arch-primitive-misuse | `CameraManager.fpp` `captureIn`, `productRecvIn` (default queue-full behaviour: assert) with `schedIn ... drop` on the same queue; SDD 3.3 last paragraph, 3.5 queue rule, 3.12 queue table, 3.2 and 3.11 (USB `open()` "no limit set by the component"); REQ-CamMgr-053, -050 | The design's protection against the two asserting ports is queue depth: "the ticks and pings alone cannot fill it within 1500 ms". `drop` reserves nothing: ticks are dropped only when the whole queue is full, so the rows "Capture requests 4", "Buffer answer 1", "Spare 4" of 3.12 are free slots only while the busy time stays under 1500 ms. The SDD itself says the busy time has no bound in two calls: USB `open()` and `streamRecover()` (3.2, 3.10, 3.11), and the first is exactly the Delta 2 case, an enabled USB3 slot with no camera, on every capture start. The 1500 ms there is a figure CM-3 "must show", measured on one bus, not a limit of the design. At 100 ms a busy thread fills a 32-message queue with ticks in about 3 s (ten times sooner than at the 1 s tick of the base design); the next `captureIn` call (a stop from the coordinator, by command) or `productRecvIn` then hits the framework's queue-full assert and takes the deployment down. That is a reachable assertion on a path the request names ("an unfitted slot must not fail the deployment", ruling 3 "Don't fail if the project only has 10"), and it contradicts 3.3 "which the queue size of 3.5 keeps from happening". Tagged must-fix under §1a (reachable `FW_ASSERT`; documented claim false). | Do not rest the asserting ports on depth. Either (a) give both ports a queue-full behaviour the component handles: `async input port captureIn: CaptureControl hook` and `async product recv port productRecvIn hook`, the hooks being short and safe in the caller's thread (stop: set the stop flag the start slices already read, and report on the next tick; buffer: return it on `bufferReturnOut`), with the hooks described in 3.3/3.6 and a unit test that fills the queue with ticks and then sends a stop and a buffer; or (b) keep assert and make 1500 ms a bound of the design, not a measurement: a time limit the component enforces on the USB open and clear-halt (for example the open done by the reader task with the component thread waiting at most a slice), stated in 3.2 and REQ-CamMgr-049. Then correct the 3.12 table: "dropped once the queue is full", not at a count of 16. If neither is wanted, state in 3.3 and 3.11 that a USB open longer than about 3 s asserts the deployment and carry it to the gate as a known hazard (this would be a disagreement, not a close). |
| `arch-primitive-misuse:schedIn-annotation-deployment-value` | could-fix | arch-primitive-misuse | `CameraManager.fpp` lines 8, 23–24 (annotations of the component and of `schedIn`) | The model of a library component (fprime-devices; interface ruling R-1: ldc-project depends on it, never the reverse) now names one deployment's wiring: "100 ms on a 10 Hz rate group" and "slots 0 to 11". The period is a `configure` argument and the slot limit is `MAX_SLOT` of `CameraManagerCfg.hpp`; the annotation goes stale when either changes and appears in the generated dictionary and code comments. Minor; no behaviour. | `@ Periodic tick at the period given to configure: image timeout, buffer retry, start-step resend, telemetry` and `@ One instance per camera slot (0 to MAX_SLOT of CameraManagerCfg.hpp)`; keep "100 ms in the LDC deployment" in the SDD, where it already is. |

## Totals

| Tag | Count |
|---|---|
| must-fix | 2 |
| could-fix | 1 |
| low-confidence | 0 |
| routed | 0 |

Open-finding list after round 1: the three keys above.

## Verdict

No-Go for the design gate: 2 must-fix open. The component kind and port-kind profile are coherent and unchanged by Delta 2; both must-fixes are consequences of raising the rate of an `async` `Svc.Sched` tick tenfold on a component whose handlers hold the thread for up to 1.5 s (or longer on a USB open).

## Checked, not a finding

- Stream reader as an own `Os::Task` with `Os::Mutex` and `Os::ConditionVariable` (category 6 lists bespoke threads and raw mutexes). The SDD gives the rationale (3.2: blocking stream reads of 100 ms and 24.5 MB per image; a guarded port cannot wait with a time limit), names the framework precedent (`Drv.LinuxUartDriver`, `Drv.TcpClient`), and the reader reaches component state only through internal ports and one locked record. Unchanged by Delta 2. Judged a justified, documented departure; with twelve instances it is 24 tasks, counted in 3.10.
- `schedIn` at 10 Hz on twelve instances plus the coordinator: every member port is `async`, so the rate-group thread only enqueues; no handler work moves onto the rate group.
- Queue arithmetic of 3.5 against 3.12: 1500/100 + 1 = 16 ticks, + 16 = 32; 1500/1000 rounded up + 1 = 3, + 16 = 19; the table sums to 32. Consistent (the reading of what `drop` reserves is the second finding).
- `pingIn` drop, `framesDropped` drop, `startStep` hook with resend on the next tick, `frameReceived` / `streamFailed` block from the reader task (not from another component's thread): coherent with an active component.
- `SlotState.DISABLED` never reported by CameraManager: stated in the type and in ruling R-7; unchanged.

## Carried to the topology phase (category 4 deferred, not findings)

- `docs/design-record/sketch/Capture.fpp` gives each `cameraN` `queue size 10` (marked placeholder); SDD 3.5 requires at least 32 at 100 ms.
- `tickPeriodMs` given to `configure` must equal the period of the rate group that drives `schedIn` (timer 10 Hz, divisor 1); nothing in the model ties the two.

## Disagreement log

None (round 1; no author response yet).
