review rounds: 3 (source: prompt) — gate-1 loop, round 1 — artifact lestarch-autobot/fprime-devices `delta2/CameraManager` @ 2b4408c7a345566c7f1733302b9dc54e6ca33a24, `Blackfly/CameraManager` (`CameraManager.fpp`, `CameraManagerTypes.fpp`, `docs/sdd.md` design sections, plan and unit-test list for contradictions only); diffs reviewed: (a) `git diff 9e3ca88 0b4367c`, (b) `git diff 0b4367c 2b4408c`; rulings and SSDD: lestarch-autobot/ldc-project `devel` @ f65568f

# Design review — F Prime Architecture Reviewer — gate-1 loop, round 1

Reviewer file and rules as in the first loop (`.github/agents/architecture-review.agent.md` of lestarch-autobot/fprime @ 90bc32288, `_shared/phase-review-loop.md`, review-contract §0, §1/§1a, §8). Separate session, local only, nothing posted, artifact not edited. Read: both diffs, `docs/design-record/delta2/close-round-3.md`, the ledger section "Delta 2, project gate 1", `docs/design-record/interface-rulings.md` section "Delta 2, component gate 1" (R-17 to R-37) and `docs/ssdd.md` (REQ-LDC-096, -103, -112, -144 to -149, -161; "Idiosyncrasies" rows Shutdown, Parked until restart, Camera power is a stub) at f65568f. The C++ was not reviewed.

## Step 1 — classification of the model as a whole (re-run)

Unchanged: `active`; `captureIn` async (assert), `schedIn` async `Svc.Sched` drop, `pingIn` async drop, `productRecvIn` async product recv (assert); internal ports `startStep` hook, `frameReceived` block, `framesDropped` drop, `streamFailed` block; `DUMP_CONTROL_TRACE` async hook; no sync or guarded input; no `priority`. Event-driven with the Cyclic Notification hybrid. The model files have no change since round 2 of the first loop (`git diff ae161a6 2b4408c -- '*.fpp'` is empty), so the `fpp-check` pass of that round stands. No ruling asks for a model change of CameraManager: R-20 gives it no `stopIn` (it is not a critical component), R-22 says "`captureIn` is unchanged", R-18 names no `Blackfly` type.

## Categories (re-run on the whole artifact)

| # | Category | Result |
|---|---|---|
| 1 | Sync port on event-driven component | pass |
| 2 | Async port on passive component | n/a |
| 3 | Kind / port-kind incoherence | pass |
| 4 | Rate-group wiring | deferred to the topology phase; R-21 now fixes the values |
| 5 | Unclassifiable | pass |
| 6 | Primitive misuse | one could-fix on the text added after round 3 (below) |
| 7 | Undocumented departure | pass |

## Rulings binding CameraManager

| Ruling | Applied | Where; contradiction check |
|---|---|---|
| R-17 (`NumSlots` 12, `MAX_SLOT` 11; a slot without a camera is idle until enabled and faults only itself) | yes | REQ-CamMgr-050, -051, SDD 3.11, model annotations "0 to MAX_SLOT". Nothing in the SDD, plan or test list says ten slots or 0 to 9. |
| R-21 (queue 32 per camera manager, set by the project; 10 Hz tick) | yes | SDD 3.5 rule (32 at 100 ms, `configure` asserts below), 3.12 "set by the project in the topology (R-21)". The value of the ruling equals the lower limit of the rule: no spare beyond the four of the 3.12 table, as designed. |
| R-22 (coordinator: no further stop while one is unanswered, at most 4 capture requests per 1500 ms; `captureIn` unchanged) | yes | SDD 3.12 names R-22; section 7 row "More than four capture requests to one slot in 1500 ms: the coordinator"; `captureIn` unchanged in the model. This closes the assumption carried in the first loop. |
| R-31 (no `NOT_FOUND`; `IMAGE_TIMEOUT` in ms; P1 to P4 accepted; L2-21 and L5-9 corrected; REQ-LDC-112 allocated) | yes | `ControlStatus` has no `NOT_FOUND`; REQ-CamMgr-018 and 3.6 keep milliseconds; plan note 5 cites R-31. The project's part (its plan and `allocation.md`) is not yet done at f65568f; the ledger says so. Not an artifact defect. |
| R-19, R-20 (context: shutdown parks, no process exit; `stopIn` of the critical components) | yes | Section 7: the row on a call that never returns no longer rests on a process exit ("at the teardown of the deployment"); new rows for the shutdown command and for a camera switched off while idle. No text in the SDD, plan or test list has the process end at shutdown. CameraManager's part of REQ-LDC-096 is the capture stop of REQ-CamMgr-043 (1500 ms), inside the 2 s of R-20 for the coordinator. |

## Findings

| Key | Tag | Status | Class | Site | Finding | Rewrite |
|---|---|---|---|---|---|---|
| `arch-primitive-misuse:schedIn-queued-ticks-as-time` | must-fix | closed (first loop, round 2); still closed | arch-primitive-misuse | SDD 3.6, 3.7, 3.12 | Diff (a) adds "or refused arming message adding one period" to REQ-CamMgr-018: consistent with 3.6 (a refused `ARM` is sent again by the next tick). Verified. | — |
| `arch-primitive-misuse:captureIn-productRecvIn-assert-behind-drop-ticks` | must-fix | closed (first loop, round 2); still closed | arch-primitive-misuse | SDD 3.2, 3.10, 3.12 | The two things the close rested on outside the component are now rulings: queue 32 (R-21), at most four capture requests per 1500 ms (R-22). | — |
| `arch-primitive-misuse:schedIn-annotation-deployment-value` | could-fix | closed (first loop, round 2); still closed | arch-primitive-misuse | model annotations | Model unchanged. | — |
| `arch-primitive-misuse:startStep-ARM-message` | could-fix | closed (first loop, round 3); still closed | arch-primitive-misuse | SDD 3.6 `captureIn` stop, `startStep`; test `TicksBeforeArmNotCounted` | Diff (a): the stop branch for a running start now reads "While a start is running and the slot is not `CAPTURING`". Since the start counts as running until `ARM`, the earlier text had two branches true for a stop between the capturing report and `ARM`; now that stop takes the `CAPTURING` branch (`AcquisitionStop`, `CaptureStopped`), which is the right one for a camera that streams. It agrees with 3.4 (`m_armed` cleared at stop), 3.6 `startStep` (a stop before `ARM` ends the start, the late `ARM` is ignored) and the test ("idle with `CaptureStopped`, not `CaptureStartAbandoned`"). Verified. | — |
| `arch-primitive-misuse:sdd-3.2-reader-call-handoff` | could-fix | reopened on the text added after round 3 | arch-primitive-misuse | SDD 3.2: "The reader gives the semaphore only for a call the component thread still waits for: a call that returns after its timeout gives nothing, so the count is zero when the reader parks"; test `OpenWaitBounded` | The rule is the right one, and it answers my implementation note of round 3. As written it does not give its conclusion. "Still waits" is read by the reader and changed by the component thread, and 3.2 does not say that the reader's test-and-give and the component thread's giving-up are made under the `m_reader` mutex. Without that there is one interleaving at the 1000 ms edge: `waitTimeout` returns timeout; the reader, whose call has just returned, still sees a waiter and gives; the component thread then marks the transport "the reader's to close" and faults the slot. The reader takes the result as handed over, does not close, and parks with a count of one. The next start finds the reader parked, the transport state not what either side holds, and its first hand-over is satisfied by the late give, which is the case the sentence says cannot happen. The window is short and needs a call that ends at the limit, so could-fix; the loss is one start (or an open transport taken for closed), not the deployment. The test holds the third `open()` for 200 ms after a call that returned long after its timeout; it does not reach this edge. | Add to 3.2 after the quoted sentence: "The reader tests for a waiting component thread, stores the result and gives the semaphore while it holds the `m_reader` mutex. After a wait that timed out the component thread takes the mutex: when the result is there it takes the semaphore (the count is zero again) and goes on with the result; otherwise it withdraws the wait and marks the transport as the reader's to close, under the same mutex." Test line for `OpenWaitBounded`: "with the stand-in's `open()` returning as the wait ends (the test releases it after `waitTimeout` has returned and before the component thread takes the mutex), the start either goes on with the open result or faults with the reader closing the transport; in both cases the semaphore count is zero when the reader parks." |

## Totals

| Tag | Open | Closed (verified) | New this round |
|---|---|---|---|
| must-fix | 0 | 2 | 0 |
| could-fix | 1 (reopened) | 2 | 0 |
| low-confidence | 0 | 0 | 0 |
| routed | 0 | 0 | 0 |

Open-finding list: `arch-primitive-misuse:sdd-3.2-reader-call-handoff` (could-fix).

## Verdict

Go for the design gate from the architecture lens: 0 must-fix open, 1 could-fix. Every ruling that binds CameraManager (R-17, R-21, R-22, R-31) is applied, R-19/R-20 are reflected in section 7, and nothing in the SDD, the model, the plan or the unit-test list contradicts the rulings or the SSDD at f65568f. Of the three texts changed after round 3, two are verified; the third (semaphore late give) is sound in intent and one sentence short.

## Checked, not a finding

- Shutdown without process exit (R-19): a reader task held in a `libusb` call now lives as long as the process. The design already covers it: the slot stays faulted, every later start ends at once with `CameraOpenFailed` `TIMEOUT`, no other slot shares the task or the transport (section 7, 3.11). The parked system refuses capture starts at the coordinator (REQ-LDC-144), so CameraManager needs no parked state and no `stopIn`.
- Camera switched off while idle (section 7 new row): no exchange is made while idle, the next start faults the slot. Consistent with the SSDD row "Camera power is a stub" and R-30.
- R-21 against the queue rule: 16 ticks + 2 pings + 5 own messages + 4 capture requests (R-22) + 1 buffer answer + 4 spare = 32. The ruling's 32 is the minimum; `ConfigureAsserts` holds the deployment to it.
- Ledger: R-18 (no stand-in of an `Ldc` type in the model) agrees with the model files.

## Carried to the topology phase and the project session (category 4 deferred, not findings)

- `docs/design-record/sketch/Capture.fpp` at f65568f still gives each `cameraN` `queue size 10` (file header: placeholders); R-21 says 32. The project's file, to be set when the topology is written; with 10 `configure` asserts at startup.
- `tickPeriodMs` and the rate-group divider from one constant (SDD 3.5).
- R-31's project part (L2-21, L5-9 in the project plan; REQ-LDC-112 in `allocation.md`) is not yet in the project files at f65568f.

## Disagreement log

None of mine. `jpl:DR-4.4.6.4:CameraOpenFailed` (design principles, `NOT_FOUND`) and `req-unclear:IMAGE_TIMEOUT-unit` are decided by R-31 and are closed by ruling.
