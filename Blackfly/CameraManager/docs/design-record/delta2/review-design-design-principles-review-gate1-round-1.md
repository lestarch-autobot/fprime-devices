review rounds: 3 (source: prompt) — gate-1 loop, round 1 — artifact lestarch-autobot/fprime-devices `delta2/CameraManager` @ 2b4408c7a345566c7f1733302b9dc54e6ca33a24, `Blackfly/CameraManager` (`CameraManager.fpp`, `CameraManagerTypes.fpp`, `docs/sdd.md` design sections); diffs reviewed: (a) `git diff 9e3ca88 0b4367c`, (b) `git diff 0b4367c 2b4408c`

# Design Principles review, gate-1 loop round 1 — Blackfly::CameraManager, Delta 2

- Reviewer: `design-principles-review.agent.md` and `_shared/phase-review-loop.md` of lestarch-autobot/fprime `system-campaign-skills` @ 90bc32288f9c74bd11fd44349d9f40eb469e23ef. Same reviewer session as rounds 1 to 3 of the first loop. Nothing posted to GitHub; artifact not edited; C++ not read.
- Read this round: both diffs (SDD, ledger, `test/system/plan.md`), `docs/design-record/delta2/close-round-3.md`; from lestarch-autobot/ldc-project `devel` @ f65568fa09213a3d8dcffb0839f034a9ccc4f1bc: `docs/design-record/interface-rulings.md` section "Delta 2, component gate 1" (R-17 to R-37), the changes of `docs/ssdd.md` and of `docs/design-record/sketch/` since 3a9c0cc9.
- Model check [V]: the three `.fpp` files are unchanged since 9e3ca88; `fpp-check` with the `.fpp` of nasa/fprime 433db6e24b6509130ff50ebf7d27920ab60b04e8: no error.
- [V] = read in the artifact or run here; [I] = inferred.

## Rulings binding CameraManager

| Ruling | Applied in the artifact | Result |
|---|---|---|
| R-17: `MAX_SLOT` is 11; a slot without a camera is idle until enabled and faults only itself | SDD 3.5 `MAX_SLOT = 11`; 3.11 (startup `IDLE`, no event; own threads and transport); REQ-CamMgr-050, -051 | applied [V]; no contradiction |
| R-21: queue of each camera manager 32, set by the project in the topology; 10 Hz tick | SDD 3.5 (32 at 100 ms, `configure` asserts a smaller queue), 3.12 ("The queue size of 32 is set by the project in the topology (R-21)") | applied [V]; no contradiction |
| R-22: the coordinator sends at most 4 capture requests per 1500 ms and no further stop while one is unanswered; `captureIn` unchanged | SDD 3.12 names R-22 as the source of the limit; section 7 row "More than four capture requests"; `captureIn` in the model unchanged | applied [V]; the 3.12 count of 4 equals the ruling |
| R-31: no `NOT_FOUND`; `IMAGE_TIMEOUT` in ms; P1 to P4 accepted; L2-21 and L5-9 judged on `cameraCoordinator.SlotFaulted` and `camera<n>.CameraOpenFailed` | `ControlStatus` unchanged; `IMAGE_TIMEOUT` in ms (5.2, 3.6); plan note 5 names R-31; L2-21 and L5-9 check those two events | applied [V] |
| R-19, R-20 (context): shutdown does not end the process; CameraManager is not a critical component and gets no `stopIn` | SDD section 7: `stopReader` is reached at the teardown of the deployment only; new rows "The system's shutdown command (REQ-LDC-096)" and "Camera switched off while the slot is idle"; no stop port in the model | applied [V]; "the process exit ends that task" is gone; the new rows agree with the SSDD (REQ-LDC-096, -144, -161, "Camera power is a stub") |

No text of the SDD, the model, the plan or the unit-test list was found to contradict R-17 to R-37 or the SSDD at f65568f [V] (searched: process exit, `NOT_FOUND`, 1 Hz, queue size, `stopReader`, shutdown).

## Ledger (whole artifact, re-walked)

Skipped (other reviewers): DR-6.3.5.3, DR-4.11.6.3, DR-4.11.4.2, DR-4.11.4.5, DR-4.11.4.6, DR-4.9.1.2.

| Rule | Round 3 | This round | Basis for a change |
|---|---|---|---|
| DR-4.11.1.1.1, DR-4.11.1.1.2, DR-4.11.1.3, DR-4.11.1.4 | pass | pass | the two limits on the deployment (queue 32, four requests) now rest on rulings R-21 and R-22 |
| DR-4.11.2.1, DR-4.11.2.2, DR-4.11.3.1, DR-4.11.3.3 | pass | pass | — |
| DR-4.11.1.5, DR-4.11.2.4, DR-4.11.4.11 | n/a (needs implementation) | same | — |
| DR-4.11.2.3, DR-4.11.4.3 | n/a | n/a | — |
| DR-4.11.4.7 use of time-outs | pass | pass | `stopReader` limit kept; it no longer leans on a process exit |
| DR-4.11.4.12 | pass | pass | — |
| DR-4.11.4.13 thread-safe operations | n/a (needs implementation), finding | n/a (needs implementation); design statement complete | 3.2: the reader gives only for a call still waited for |
| DR-4.11.4.14 managed state transitions | pass, low-confidence finding | pass | 3.6: second stop branch only when not `CAPTURING` |
| DR-4.11.5.2, DR-4.11.5.4 | pass | pass | — |
| DR-4.11.6.1, DR-4.11.6.2, DR-4.4.6.1, DR-4.4.6.8 | pass | pass | — |
| DR-4.4.6.4 visibility of state | fail (disagreement) | closed by ruling R-31 | the project accepts the fit list as the means to tell the two causes apart |
| DR-4.4.7.1, DR-4.9.3.1 | pass | pass | — |
| P-2.3.1, P-2.3.2, P-2.3.3, P-2.3.6, P-2.3.7 | pass | pass | section 7 states what an idle instance does after the shutdown command and after its camera is switched off: no event while idle, fault at the next start, recovery at a later start |

## Findings

| Key | Tag | Class | Site | Finding | Status |
|---|---|---|---|---|---|
| jpl:DR-4.11.5.4:schedIn | must-fix | jpl-DR-4.11.5.4 | SDD 3.2, 3.10, 3.11, 3.12 | First loop round 1: an unbounded USB open let 10 Hz ticks fill the queue. | closed, verified (first loop round 2); still holds at 2b4408c [V] |
| jpl:P-2.3.2:tickPeriodMs | could-fix | jpl-P-2.3.2 | SDD 3.5; plan L5-2 | Wrong `tickPeriodMs` not visible. | closed, verified (round 2); still holds |
| jpl:DR-4.4.7.1:IMAGE_TIMEOUT | could-fix | jpl-DR-4.4.7.1 | SDD 3.6 | Rounding could wrap. | closed, verified (round 2) |
| jpl:DR-4.11.1.3:configure-queue-size | could-fix | jpl-DR-4.11.1.3 | SDD 3.5 | Queue rule not checked. | closed, verified (round 2); agrees with R-21 |
| jpl:DR-4.11.4.12:IMAGE_TIMEOUT | low-confidence | jpl-DR-4.11.4.12 | SDD 3.6 | Moment of effect not stated. | closed, verified (round 2) |
| jpl:DR-4.11.4.14:streamRecover-timeout | could-fix | jpl-DR-4.11.4.14 | SDD 3.2, 3.7 | Who closes the transport after a timed-out hand-over. | closed, verified (round 3) |
| jpl:DR-4.11.4.14:ARM | could-fix | jpl-DR-4.11.4.14 | SDD 3.4, 3.6, 3.7 | A refused `ARM` message might not be sent again. | closed, verified (round 3); REQ-CamMgr-018 now names the refused arming message, which agrees with 3.6 [V] |
| jpl:DR-4.11.4.7:stopReader | low-confidence | jpl-DR-4.11.4.7 | SDD section 7 | Shutdown joined a reader that may never return. | closed, verified (round 3); re-verified under R-19 [V]: the wait limit stays and the text no longer relies on a process exit |
| jpl:DR-4.4.6.4:CameraOpenFailed | could-fix | jpl-DR-4.4.6.4 | `ControlStatus`; `CameraOpenFailed` | `CameraOpenFailed` cannot tell a slot with no camera from a camera that fails to open. | **closed by ruling R-31** (no `NOT_FOUND`); not reopened. The disagreement ends. |
| jpl:DR-4.11.4.13:handover-late-give | could-fix | jpl-DR-4.11.4.13 | SDD 3.2; `OpenWaitBounded` | A give kept by the counting semaphore after a timeout would end the next hand-over's wait at once. | **closed, verified** [V] in diff (a): 3.2 "The reader gives the semaphore only for a call the component thread still waits for: a call that returns after its timeout gives nothing, so the count is zero when the reader parks and the next hand-over waits for its own result"; `OpenWaitBounded` holds the third `open()` for 200 ms and expects no exchange before it returns. |
| jpl:DR-4.11.4.14:stop-before-ARM | low-confidence | jpl-DR-4.11.4.14 | SDD 3.6 `captureIn`, stop; `TicksBeforeArmNotCounted` | Both stop branches applied between the capturing report and `ARM`. | **closed, verified** [V] in diff (a): "While a start is running and the slot is not `CAPTURING`"; the test expects `CaptureStopped`, not `CaptureStartAbandoned`. |

New findings this round: none.

Observations for the project session (outside the artifact, no finding against it):

- [V] `docs/design-record/sketch/Capture.fpp` at f65568f still declares each camera manager with `queue size 10` (its header calls the sizes placeholders). R-21 sets 32 in the topology, and with 10 the `configure` of this design asserts at startup, so the base deployment must carry 32.
- [V] REQ-LDC-112 is allocated to "system" in `docs/ssdd.md` and does not appear in `docs/design-record/allocation.md` at f65568f; R-31 says the project allocates it to CameraManager and CameraCoordinator. REQ-CamMgr-020, -050 and -055 already trace to it. The component ledger records this as not yet done.

## Totals

- All findings of this reviewer (11): closed and verified 10 (1 must-fix, 6 could-fix, 3 low-confidence); closed by ruling 1 (could-fix).
- Open: must-fix 0, could-fix 0, low-confidence 0.
- New this round: 0.

## Verdict

Review-passing at 2b4408c: nothing open for this reviewer. The three texts changed after round 3 that concern this lane are verified, every ruling binding CameraManager (R-17, R-21, R-22, R-31, with R-19 and R-20 as context) is applied, and no contradiction with the rulings or the SSDD at f65568f was found. No further round is needed for this lane.

## Disagreement log

| Key | State |
|---|---|
| jpl:DR-4.4.6.4:CameraOpenFailed | Closed by interface ruling R-31 of the project (writer's position: no `NOT_FOUND` in `ControlStatus`). The reviewer accepts the ruling. |

must fix: 0  could fix: 0  open disagreements: 0
