review rounds: 3 (source: prompt) — gate-1 loop round 1, Mode A (plan review), lestarch-autobot/fprime-devices `delta2/CameraManager` at 2b4408c7a345566c7f1733302b9dc54e6ca33a24, `Blackfly/CameraManager`

# System-test design review, CameraManager Delta 2, gate-1 loop, round 1

Reviewer: system-test-review. Local review only; nothing posted; artifact not edited. C++, `tests/test_*.py`, `ldc.py`, `kat/`, `vectors/` not reviewed.
Input: (a) `git diff 9e3ca88 0b4367c`, with `docs/design-record/delta2/close-round-3.md`; (b) `git diff 0b4367c 2b4408c`; rulings R-17 to R-37 and the SSDD of lestarch-autobot/ldc-project `devel` at f65568f.

## Tool results (fth v0.1.29, fb09828), whole artifact at 2b4408c

| Check | Result |
|---|---|
| `fth verify-plan test/system/plan.json --sdd docs/sdd.md` | plan ok: 15 tests, 10 planted faults, 37 waived requirements, 55 requirement ids in the SDD (55 rows); 4 warnings (single covering test: REQ-CamMgr-017, 018, 019, 023, each waived in the skill's form) |
| `fth render-sdd-tests --check test/system/plan.json docs/sdd.md` | Tests table agrees with the plan (15 tests) |
| `gen_plan.py` rerun in a scratch directory | `plan.json` identical |
| `fth render-plan` | `plan.md` identical |
| `fth planted-faults-menu` | `faults-menu.json` identical (unchanged since ae161a6); `max_count` 2, 10 tests, one `uut-state` fault |
| `fails` predicates against evidence lines | all verbatim |
| SDD verification column against section 8 and `covers` | every "Unit Test" requirement is named by a unit test; every "Integration Test" requirement is in a `covers` list or a CM row |

## Rulings binding CameraManager

| Ruling | Applied | Where; contradiction found |
|---|---|---|
| R-17 (`MAX_SLOT` 11; a slot without a camera idle, faults only itself) | yes | Model and SDD unchanged and in agreement; `SlotRange`, `UnfittedSlotStartup`, `UnfittedSlotStart`, L2-21, L5-9. None. |
| R-21 (queue 32, set by the project; 10 Hz) | yes | SDD 3.5, 3.10, 3.12; `ConfigureAsserts` (31 asserts, 32 does not, at 100 ms). None. |
| R-22 (coordinator: at most 4 capture requests per 1500 ms, no second stop while one is unanswered; `captureIn` unchanged) | yes | SDD 3.12 cites the ruling; model unchanged. None. |
| R-31 (no `NOT_FOUND`; `IMAGE_TIMEOUT` in ms; P1 to P4; L2-21 and L5-9 by `CameraOpenFailed` and `cameraCoordinator.SlotFaulted`; REQ-LDC-112) | yes | No `NOT_FOUND` in model or SDD. Plan rationales of L2-21 and L5-9 and decision 5 cite the ruling; the checks were already those the ruling names. The project's own plan and `allocation.md` do not yet carry the correction at f65568f (SSDD still gives REQ-LDC-112 to "system"); that is the project's action and is recorded in the ledger. None. |
| R-19, R-20 (context: shutdown does not end the process; `stopIn` on critical components only) | yes | No `stopIn` in the model. SDD section 7: three rows. No test, check or rationale of the plan depends on a process exit at shutdown; no unit test names one. See GATE-IDLE-OFF for the new third row. |

## Findings

| Key | Tag | Status | Class | Site | Finding | Rewrite |
|---|---|---|---|---|---|---|
| RED-SINGLE, TICK-L52, FAULT-L71-COLLATERAL, L71-LOAD, UT-CONFIG-ASSERT | must-fix | closed (round 2), unchanged | — | — | No change to the sites in either diff. | — |
| L21-LOAD, REQ050-IDLE, L59-WAIT, SDD-TWO-L-TABLES, TRACE-TEXT, TRACE-SECTION | could-fix | closed (rounds 2, 3), unchanged | — | — | No change to the sites. L21-LOAD stays a stated risk: the ledger lists D2-8 as open, no ruling names it. | — |
| PKT-ORDER, REQ050-TRACE, TICK-L52-EDGE | low-confidence | closed (rounds 2, 3), unchanged | — | — | REQ050-TRACE is confirmed by R-31. | — |
| GATE-ARM-TRACE | could-fix | new, diff (a) | unit-test traceability | `docs/sdd.md` REQ-CamMgr-018 ("or refused arming message adding one period"); section 8 `StartStepResent` | The new clause of REQ-018 is verified by the `ARM` half of `StartStepResent` ("the same for the `ARM` message: with no frame the slot then faults at tick N + 1 after the `ARM` step"), which traces to REQ-CamMgr-046 only. No test that names REQ-018 or 052 covers a refused arming message. | Add REQ-CamMgr-018 to the Requirements cell of `StartStepResent`. |
| GATE-IDLE-OFF | could-fix | new, diff (b) | unit-test list: named failure path | `docs/sdd.md` section 7, row "Camera switched off while the slot is idle" | The row is a new named failure path with no unit test. By 3.6 and 3.7 a stop leaves the transport open and the `OPEN` step opens only "when it is not open", so after a capture the next start of a switched-off camera does not fail in `OPEN`: the first exchange fails, with `ControlFailed`. The row cites REQ-CamMgr-020 ("cannot be opened"), which holds only for a slot that has not captured since startup. `FaultedUntilStart` and `DisconnectDuringCapture` lose the camera while capturing; `UnfittedSlotStart` has no open transport. Not blocking: the power ports are a stub in this system. | Add unit test `CameraLostWhileIdle`: "After a capture and a stop, the transport stand-in reports disconnected on the next call; ticks raise no event and no report; a start request raises `ControlFailed`, reports faulted, sends no product and closes the transport; after the stand-in is restored a second start opens and captures." REQ-CamMgr-010, REQ-CamMgr-021. Reword the row: "the next capture start faults the slot (`ControlFailed` when the transport was open, `CameraOpenFailed` when not)". |

## The three unverified texts of diff (a)

| Text | Result |
|---|---|
| Semaphore late-give rule, SDD 3.2 and `OpenWaitBounded` | Verified. The added clause of the test (third `open()` held 200 ms, no exchange before it returns) fails on a design that leaves a stale count, so the rule is testable as written. |
| Stop before `ARM`, SDD 3.6 and `TicksBeforeArmNotCounted` | Verified. 3.6 ("while a start is running and the slot is not `CAPTURING`" for the abandon branch) and the test (`CaptureStopped`, not `CaptureStartAbandoned`) agree. |
| "refused arming message" in REQ-CamMgr-018 | Verified against 3.6 and against L5-2: one more period stays inside [4.9, 5.3] s. Trace gap: GATE-ARM-TRACE. |

## Totals

| Tag | Open | New this round | Closed before |
|---|---|---|---|
| must-fix | 0 | 0 | 5 |
| could-fix | 2 (GATE-ARM-TRACE, GATE-IDLE-OFF) | 2 | 6 |
| low-confidence | 0 | 0 | 3 |

## Verdict

APPROVED WITH COMMENTS. No must-fix finding. Every ruling that binds CameraManager is applied, and nothing in the SDD, model, plan or unit-test list contradicts the rulings or the SSDD at f65568f. Two could-fix findings on the unit-test list are open.

## Disagreement log

| Key | Reviewer position | Author position | State |
|---|---|---|---|
| L21-LOAD | State a measured store rate, or lower two rates. | Keep the project's rates; state the load as not measured and report it. | Resolved in round 2: author's position accepted. Not decided by a ruling (D2-8 open at the project). |

No disagreement is open in this lane.

## Open findings carried to the next round

could-fix: GATE-ARM-TRACE, GATE-IDLE-OFF.
