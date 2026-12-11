review rounds: 3 (source: prompt) — round 1 — artifact lestarch-autobot/fprime-devices `delta2/CameraManager` @ 8468c427fdf33eba9b8c211ddaee6512c82c4984, `Blackfly/CameraManager` (`CameraManager.fpp`, `CameraManagerTypes.fpp`, `docs/sdd.md` design sections); Delta 2 diff from 4ff9422eaa48abb45daa4290b598c99262f2acb9

# Design Principles review, round 1 — Blackfly::CameraManager, Delta 2

- Reviewer: `design-principles-review.agent.md` and `_shared/phase-review-loop.md` of lestarch-autobot/fprime `system-campaign-skills` @ 90bc32288f9c74bd11fd44349d9f40eb469e23ef; rule source `.github/skills/jpl-design-principles/SKILL.md` of the same commit. Separate session, not inline. Nothing posted to GitHub; artifact not edited.
- Intent input read: SDD section 2 (requirements table), `docs/ask.md` of lestarch-autobot/ldc-project @ 3a9c0cc9b17dd2b75d1c9575b08dbee77f8b5221 (whole file, with "Delta 2 to the ask"), the author's task text; context: `docs/ssdd.md`, `docs/design-record/allocation.md`, `sketch/`, `interface-rulings.md` of that commit.
- Not read: the C++, the earlier review records under `docs/design-record/`, the drafting session's reasoning.
- Model check [V]: `fpp-check CameraManager.fpp CameraManagerTypes.fpp CameraFeatureTypes.fpp` with the `.fpp` of `Fw Svc Drv Os CFDP default/config Utils cmake/platform/unix Fpp` of nasa/fprime 433db6e24b6509130ff50ebf7d27920ab60b04e8: no error.
- Scope: the Delta 2 state as a whole; rows the Delta touches (tick period, twelve slots, slot without a camera) walked in full, the other rows re-walked against the unchanged text.
- [V] = read in the artifact or run here; [I] = inferred.

## Ledger

Skipped (covered by `design-review.agent.md` categories 7 and 8): DR-6.3.5.3, DR-4.11.6.3, DR-4.11.4.2, DR-4.11.4.5, DR-4.11.4.6, DR-4.9.1.2.

| Rule | Result | Basis |
|---|---|---|
| DR-4.11.1.1.1 architecture documented | pass | SDD 3.1 to 3.3, 3.6, 3.11, 3.12: elements, ports, layers, constraints on the deployment (queue size, `tickPeriodMs`) |
| DR-4.11.1.1.2 quality-attribute views | pass | 3.10 (resources, busy times), 3.12 (queue budget), 3.4 state diagram, section 6 sequence |
| DR-4.11.1.3 semantics of data interfaces | fail → jpl:DR-4.11.1.3:configure-queue-size | units and ranges are stated (`ms`, slot 0 to 11, `Hz`); the queue-size rule of 3.5 and `tickPeriodMs` are prose constraints on the deployment that nothing checks (see also P-2.3.2 row) |
| DR-4.11.1.4 COTS platform | pass | Linux, `libusb`, socket transport runs the same code above the transport (3.2) |
| DR-4.11.1.5 demonstrable correctness | n/a (needs implementation) | build-time check of the stop constants is stated (3.6); static analysis is an implementation matter |
| DR-4.11.2.1 nominal initialization | pass | 3.5 `configure`: all memory, reader parked, no camera call; 3.11 startup row: `IDLE`, no event (REQ-CamMgr-038, -050) |
| DR-4.11.2.2 multiple restart | pass | no preserved state other than parameters; `RESET` step stops an acquisition left running (REQ-CamMgr-039) |
| DR-4.11.2.3 minimalist boot | n/a | not a boot element |
| DR-4.11.2.4 initialization trace | n/a (needs implementation) | deployment-level; `configure` asserts are the only startup outcome. The SDD already says startup raises no event |
| DR-4.11.3.1 use of standards | pass | USB3 Vision 1.0, GenCP 1.0, F Prime data product container (External References) |
| DR-4.11.3.3 parameter and argument attributes | pass | 5.2 table: type, unit, default; `ACK_TIMEOUT`, `IMAGE_TIMEOUT` in ms in model and SDD; `tickPeriodMs` unit in its name |
| DR-4.11.4.3 unintended modification | n/a | no in-flight code modification by this component |
| DR-4.11.4.7 use of time-outs | fail → jpl:DR-4.11.5.4:schedIn (same finding) | every wait has a limit except the USB `open()` and `streamRecover()` (3.2, 3.11: "which the component does not limit"); Delta 2 makes the failed USB open a normal path |
| DR-4.11.4.11 memory use | n/a (needs implementation) | — |
| DR-4.11.4.12 data set consistency | n/a (needs implementation) → jpl:DR-4.11.4.12:IMAGE_TIMEOUT (low-confidence) | camera parameters: "values are those held when the `PARAMETERS` step reads them" (3.7), pass; the moment a changed `IMAGE_TIMEOUT` enters the tick count is not stated |
| DR-4.11.4.13 thread-safe operations | n/a (needs implementation) | design states one mutex and condition variable, no lock held in a transport or port call (3.2); demonstration needs the code |
| DR-4.11.4.14 managed state transitions | pass | 3.4, 3.6, 3.7: start in slices with sequence check, `CaptureStartAbandoned`, every fault path parks the reader then closes; 3.11 adds no state |
| DR-4.11.5.2 incremental verification | pass | scripted transport, `UsbCalls` table, tick period is a `configure` argument so both periods are unit-testable (`ImageTimeoutAtTickPeriods`) |
| DR-4.11.5.4 stress behaviour | fail → jpl:DR-4.11.5.4:schedIn | beyond the 1500 ms busy bound the 10 Hz ticks fill the queue and `captureIn` / `productRecvIn` assert (3.3, 3.12) |
| DR-4.11.6.1 self-test | pass | `DUMP_CONTROL_TRACE`, admitted in every state, no camera exchange |
| DR-4.11.6.2 fault diagnostics | pass | control trace, read-back channels, `ControlFailed` step/address/status |
| DR-4.4.6.1 visibility of status | pass | `State`, counters, `CameraOpenFailed` per capture start of a slot without a camera (3.11) |
| DR-4.4.6.4 visibility of state | fail → jpl:DR-4.4.6.4:CameraOpenFailed | a slot with no camera and a camera that is present but cannot be claimed raise the same event with a status that does not tell them apart |
| DR-4.4.6.8 reconstruct faults | pass | fault events carry cause; trace file per sequence; `ImagesDropped` channel carries the count once the throttle is reached (3.12 last paragraph) |
| DR-4.4.7.1 rollover | n/a (needs implementation) → jpl:DR-4.4.7.1:IMAGE_TIMEOUT | counters saturate, request ID wraps 65535 to 1, image index argued (3.7, 3.8): pass. New in Delta 2: `IMAGE_TIMEOUT` divided by the period "rounded up" over the full `U32` range |
| DR-4.9.3.1 in-flight commandability | pass | `ACK_TIMEOUT`, `IMAGE_TIMEOUT` are parameters in ms, unchanged by the tick period |
| P-2.3.1 design for ops | pass | timeouts keep their meaning in ms at any period (3.12); no new calibration; no per-slot "unfitted" setting to maintain (3.11) |
| P-2.3.2 unambiguous | fail → jpl:P-2.3.2:tickPeriodMs | a wrong `tickPeriodMs` "scales the image timeout by the error" (3.5) and no channel, event or test shows the period in use |
| P-2.3.3 fault avoidance | fail → jpl:DR-4.11.5.4:schedIn (same finding) | a known assertion path is left in, held off only by a deployment-set queue size and an unmeasured USB open time |
| P-2.3.6 graceful degradation | pass, except the path of jpl:DR-4.11.5.4:schedIn | a slot without a camera faults alone; own thread and transport per instance (3.11) |
| P-2.3.7 fault recovery | pass | `FAULTED` until the next start, which tries again; a camera fitted later captures (3.11, REQ-CamMgr-021) |

## Findings

| Key | Tag | Class | Site | Finding | Rewrite |
|---|---|---|---|---|---|
| jpl:DR-4.11.5.4:schedIn | must-fix | jpl-DR-4.11.5.4 (also DR-4.11.4.7, P-2.3.3) | `CameraManager.fpp` `schedIn` (`async ... drop`), `captureIn`, `productRecvIn`; SDD 3.3 last paragraph, 3.5 queue rule, 3.10 "Longest time the component thread is busy", 3.11 last-but-one paragraph, 3.12; REQ-CamMgr-053 | [V] A tick is dropped only once the queue is full, so ticks occupy queue places; 3.12 shows `captureIn` and `productRecvIn` always find room only while the thread is busy at most 1500 ms. [V] The SDD states two calls with "no limit set by the component": the USB `open()` and clear-halt (3.2), and 3.11 makes the failed USB open the normal path of a slot without a camera, with its time only "recorded" by CM-3 (no pass bound, bus population not stated; the fitted open has a 1500 ms bound). [V] At 100 ms and a queue of 32, ticks alone fill the queue after 3.2 s of one busy message (base design: queue of 10 at 1 s, about 10 s). A stop request to that slot then meets a full queue and asserts: one slot without a camera ends the deployment, against the Delta 2 task ("an unfitted slot must not fail the deployment") and REQ-CamMgr-053. [I] `libusb` reads each `1e10:4000` device's serial string with a control-transfer wait of its own (1 s per transfer), so two unresponsive cameras on a twelve-camera bus exceed 3.2 s. The design degrades by assertion when stressed past its bound, and the bound rests on a wait the design does not own. | Make the queue use of ticks independent of the busy time. Either (a) model: `guarded input port schedIn: Svc.Sched` plus `internal port tick(count: U32) drop`; the `schedIn` handler adds one to a pending-tick count and sends `tick` only when none is waiting; the `tick` handler takes the count and runs the 3.6 `schedIn` text once per tick counted. SDD 3.3: "`schedIn` guarded: counts the tick; at most one `tick` message waits, so ticks take one queue place at any period and any busy time". 3.5: queue rule becomes a constant (16 messages, no term in the tick period); 3.12 table: "Ticks 1". Or (b) no model change: bound the two calls — "the USB `open()` and clear-halt are made by the stream reader task; the component thread waits for them at most `OPEN_WAIT_MAX_MS` (1000) and ends the step as `TIMEOUT`", delete "no limit set by the component" in 3.2, 3.10, 3.11, and give CM-3 a pass bound for the failed open (under 1500 ms, with every other bench camera on the bus). With either, add to unit test `TickFloodWhileBusy` a hold longer than 3.2 s followed by a stop request, expecting no assertion. |
| jpl:P-2.3.2:tickPeriodMs | could-fix | jpl-P-2.3.2 (also DR-4.4.6.1) | SDD 3.5 (`configure`, "The component does not measure the period"), 3.12, section 7 row "`tickPeriodMs` that differs"; plan L5-2; plan note 6 | [V] The effective image timeout is `IMAGE_TIMEOUT` × (real period / `tickPeriodMs`). `ImageTimeout` reports the parameter value, not the time waited, and no channel carries the period. [V] L5-2 passes on "`ImageTimeout` count == 1" in a 62 s window, so a deployment that passes 1000 at a 100 ms tick (timeout 0.5 s instead of 5 s) or 100 at a 1 s tick (50 s) passes every listed test; plan note 6 says the period "is not judged by a test of its own". The state "timeout in force" cannot be known from the ground. | No interface change needed. SDD 3.5: "The deployment passes `tickPeriodMs` from the same constant that sets the divider of the capture rate group (`CAMERA_TICK_PERIOD_MS`), never a literal." Section 9, L5-2: "…the time from the last `CaptureStarted` to `ImageTimeout` of slot 0 is between `IMAGE_TIMEOUT` and `IMAGE_TIMEOUT` + 1 s." (Alternative with an interface change: `telemetry TickPeriod: U32 id 12 update on change @ Period of schedIn given at startup (ms)`.) |
| jpl:DR-4.4.7.1:IMAGE_TIMEOUT | could-fix | jpl-DR-4.4.7.1 | SDD 3.6 `schedIn` ("divided by the tick period, rounded up"), 3.12 first table row; section 7 row "`ACK_TIMEOUT` or `IMAGE_TIMEOUT` of zero … every `U32` value is a timeout" | n/a (needs implementation): the usual `(timeout + period - 1) / period` wraps for `IMAGE_TIMEOUT` above 4294967295 − (period − 1) and gives a count near zero, so the largest values would fault a healthy slot at once. The SDD claims every `U32` value is valid and does not say how the rounding is done. | SDD 3.6 `schedIn`, after "rounded up": "computed as the quotient plus one when the remainder is not zero, so no `U32` value of `IMAGE_TIMEOUT` wraps; the tick count stops at its largest value." Add to `ImageTimeoutAtTickPeriods`: "with `IMAGE_TIMEOUT` 4294967295 at 100 ms no fault at tick 100". |
| jpl:DR-4.11.1.3:configure-queue-size | could-fix | jpl-DR-4.11.1.3 (also P-2.3.3) | SDD 3.5 last paragraph (queue rule), section 7 row "Full queue on a capture request or buffer answer"; project `sketch/Capture.fpp` (`queue size 10`, placeholder) | [V] The queue rule (`ticksWhileBusy + 16`: 32 at 100 ms) is a prose constraint on the deployment; a deployment that keeps the earlier size at 10 Hz builds, starts and asserts at the first busy start. Nothing in the component checks it. [I] The depth is known to the component after `init` (`Os::Queue::getDepth()` on the base's queue), so the check can be made at startup. Moot if rewrite (a) of jpl:DR-4.11.5.4:schedIn is taken. | SDD 3.5, `configure` paragraph: "It asserts a queue depth below `ticksWhileBusy + 16` for the given `tickPeriodMs`." Unit test `SlotRange` or a new `QueueSizeChecked`: "`configure` with 100 ms and a queue of 31 asserts; 32 does not." |
| jpl:DR-4.4.6.4:CameraOpenFailed | could-fix | jpl-DR-4.4.6.4 (also P-2.3.2) | `CameraManagerTypes.fpp` `ControlStatus`; `CameraManager.fpp` `CameraOpenFailed(backend, status)`; SDD 3.2 ("Every operation returns a status: success, timeout, error or disconnected"), 3.11 | [V] Delta 2 makes "no camera on this slot" a normal condition, reported by the same `WARNING_HI` `CameraOpenFailed` as a fitted camera that cannot be claimed or a socket that refuses. `ControlStatus` has no value for "no device with this serial string / no socket at this path", so the event cannot tell an unfitted slot enabled by mistake from a failed camera. Could-fix because the operations model of 3.11 (do not enable an unfitted slot) keeps the state knowable; the diagnosis still costs a look at the fit list. | `ControlStatus`: add `NOT_FOUND @< No device with the configured serial string, or no socket at the configured path`. SDD 3.2: "…success, timeout, error, disconnected or not found (`open()` only)". 3.11 capture-start row: "`CameraOpenFailed` with status `NOT_FOUND`". `UnfittedSlotStart`: "…one `CameraOpenFailed` with its backend and status `NOT_FOUND`". |
| jpl:DR-4.11.4.12:IMAGE_TIMEOUT | low-confidence | jpl-DR-4.11.4.12 | SDD 3.6 `schedIn`, 3.7 first bullet ("A parameter set while capturing is only stored") | The SDD does not say when an `IMAGE_TIMEOUT` set during capture enters the tick threshold (each tick, or at the next capture start like the camera parameters). `ImageTimeout` reports "`IMAGE_TIMEOUT` in use", so the two readings give different event values. Pre-existing; the tick conversion of Delta 2 adds a second place where the value is read. | SDD 3.6 `schedIn`: "The tick threshold is computed from `IMAGE_TIMEOUT` once per capture start; a value set during capture applies from the next start (as REQ-CamMgr-007)." — or "at each tick", whichever is meant. |

## Totals

- must-fix: 1 (jpl:DR-4.11.5.4:schedIn)
- could-fix: 4
- low-confidence: 1
- Ledger: 31 rows walked; 6 rules skipped by the agent file; pass 17, n/a 8 (2 with a finding), fail 6 rows mapping to 4 findings.

Close classification suggested for the author: jpl:DR-4.11.5.4:schedIn is a design change inside the stated requirements (REQ-CamMgr-053 stands) — editorial if rewrite (b), FPP form if (a); jpl:DR-4.4.6.4:CameraOpenFailed adds event content — elicitation (writer's recorded proposal in a campaign).

## Verdict

Not review-passing: one must-fix. The Delta 2 model changes themselves (comments: slot range, tick period) are correct and `fpp-check` is clean; the open item is the consequence of the 10 Hz tick on the queue when a transport call runs past the busy bound.

## Disagreement log

None (round 1).

must fix: 1  could fix: 4  open disagreements: 0
