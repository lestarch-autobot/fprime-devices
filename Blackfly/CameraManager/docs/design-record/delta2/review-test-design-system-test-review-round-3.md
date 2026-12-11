review rounds: 3 (source: prompt) — round 3 (last), Mode A (plan review), lestarch-autobot/fprime-devices `delta2/CameraManager` at 9e3ca88d16fd7cc08cf6459030c3f15ce97c5cc8, `Blackfly/CameraManager`

# System-test design review, CameraManager Delta 2, round 3

Reviewer: system-test-review. Local review only; nothing posted; artifact not edited. C++, `tests/test_*.py`, `ldc.py`, `kat/`, `vectors/` not reviewed.
Input: `git diff ae161a6 9e3ca88 -- Blackfly/CameraManager` and the author's `docs/design-record/delta2/close-round-2.md`.

## Tool results (fth v0.1.29, fb09828), whole artifact

| Check | Result |
|---|---|
| `fth verify-plan test/system/plan.json --sdd docs/sdd.md` | plan ok: 15 tests, 10 planted faults, 37 waived requirements, 55 requirement ids in the SDD (55 rows); 4 warnings (single covering test: REQ-CamMgr-017, 018, 019, 023, each waived in the skill's form) |
| `fth render-sdd-tests --check test/system/plan.json docs/sdd.md` | Tests table agrees with the plan (15 tests) |
| `gen_plan.py` rerun in a scratch directory | `plan.json` identical |
| `fth render-plan` | `plan.md` identical |
| `fth planted-faults-menu` | `faults-menu.json` identical (unchanged since round 2); `max_count` 2, 10 tests, one `uut-state` fault |
| `fails` predicates against evidence lines | all verbatim, including the changed L5-2 line (no fault names it) |
| SDD verification column against section 8 and `covers` | every "Unit Test" requirement is named by a unit test; every "Integration Test" requirement is in a `covers` list or a CM row |

## Findings

| Key | Tag | Status | Class | Site | Finding | Rewrite |
|---|---|---|---|---|---|---|
| RED-SINGLE | must-fix | closed in round 2 | redundancy | `plan.json` `requirements` | Unchanged. | — |
| TICK-L52 | must-fix | closed in round 2 | pass by construction | L5-2 | Unchanged but for the bound of TICK-L52-EDGE. | — |
| FAULT-L71-COLLATERAL | must-fix | closed in round 2 | fault menu honesty | `planted_faults.py`, menu | Unchanged. | — |
| L71-LOAD | must-fix | closed in round 2 | constant source | L7-1 | Unchanged. | — |
| UT-CONFIG-ASSERT | must-fix | closed in round 2 | unit-test list | `docs/sdd.md` section 8 | Unchanged. | — |
| L21-LOAD | could-fix | closed in round 2 (author's position accepted) | constant source | L2-1 rationale | Unchanged. | — |
| REQ050-IDLE | could-fix | closed in round 2 | assertion strength | L2-21, L5-9 | Unchanged. The round 2 rewording of REQ-CamMgr-050 ("leave the slot idle") agrees with the check `SlotStates before START_CAPTURE: twelve slots IDLE`. | — |
| L59-WAIT | could-fix | closed in round 2 | constant source | L5-9 | Unchanged. | — |
| SDD-TWO-L-TABLES | could-fix | closed in round 2 | SDD test table | `docs/sdd.md` section 9 | Unchanged. | — |
| TRACE-TEXT | could-fix | closed in round 2 | traceability wording | REQ-034, REQ-007 | Unchanged. | — |
| PKT-ORDER | low-confidence | closed in round 2 | fault menu determinism | L2-1 | Unchanged. | — |
| REQ050-TRACE | low-confidence | closed in round 2 | traceability | REQ-050 | Unchanged. | — |
| TICK-L52-EDGE | low-confidence | closed, verified | bound without margin | L5-2 | Bound is `[4.9, 5.3] s` in the check, the rationale ("0.1 s below for the jitter of the 10 Hz timer"), the purpose, decision 6 and the SDD section 9 row. 0.5 s and 50 s still fail. The new rule that a refused `ARM` message is sent again at the next tick (SDD 3.6) adds at most one period and stays inside the 0.2 s above. | — |
| TRACE-SECTION | could-fix | closed, verified | traceability wording | `gen_plan.py` `UNIT` | "unit test (SDD section 8)" in every waived entry; no "section 9" left in a `verification`. REQ-002, 032, 049, 055 keep the unit-test text and name their CM test in the note; accepted. | — |

## Totals

| Tag | Open | Closed this round | Closed in all |
|---|---|---|---|
| must-fix | 0 | 0 | 5 |
| could-fix | 0 | 1 | 6 |
| low-confidence | 0 | 1 | 3 |

## Verdict

APPROVED. No finding is open. The test design (plan, rendered plan, fault menu and declarations, unit-test list and test tables of the SDD) is fit for the Delta 2 harness work.

## Changed items reviewed

- `StartStepResent` (the `ARM` message sent again), `TicksBeforeArmNotCounted` (a stop before `ARM`), `StopDuringStart` (1500 ms), `OpenWaitBounded` (`stopReader` within `STOP_MAX_MS`): each new clause is a checkable statement, and each traced requirement is one the test did or does verify.
- CM-3: the open of the fitted camera under 500 ms added to its pass rule, against `OPEN_WAIT_MAX_MS` 1000 ms.
- No change to procedures, windows, `covers`, the fault declarations or the menu.

## Carried to the approver and the harness work (not findings)

- L2-1 runs at 431 MB/s with no measured store rate for twelve slots (SSDD red flag); L7-1 differs from the project's test of the same id (slot 0 at 1 frame/s). Both are stated in the plan and reported to the project campaign.
- The 0.1 s jitter allowance of L5-2 is an estimate; the first run on the bench gives the figure.
- The test functions, `ldc.py`, `kat/` and `vectors/` are still those of the ten-slot plan and were not reviewed.

## Disagreement log

| Key | Reviewer position | Author position | State |
|---|---|---|---|
| L21-LOAD | State a measured store rate, or lower two rates. | Keep the project's rates; state the load as not measured and report it. | Resolved in round 2: author's position accepted. |

No disagreement is open in this lane.
