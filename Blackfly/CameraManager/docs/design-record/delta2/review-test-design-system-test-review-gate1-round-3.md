review rounds: 3 (source: prompt) — gate-1 loop round 3 (last), Mode A (plan review), lestarch-autobot/fprime-devices `delta2/CameraManager` at 6144a159c0e5fc0e577866333feb9ca1b276a092, `Blackfly/CameraManager`

# System-test design review, CameraManager Delta 2, gate-1 loop, round 3

Reviewer: system-test-review. Local review only; nothing posted; artifact not edited. C++, `tests/test_*.py`, `ldc.py`, `kat/`, `vectors/` not reviewed.
Input: `git diff ba7a6a2 6144a15 -- Blackfly/CameraManager` and the author's `docs/design-record/delta2/close-gate1-round-2.md`. Rulings and SSDD: ldc-project `devel` at f65568f, as in round 1.

## Tool results (fth v0.1.29, fb09828), whole artifact at 6144a15

| Check | Result |
|---|---|
| `fth verify-plan test/system/plan.json --sdd docs/sdd.md` | plan ok: 15 tests, 10 planted faults, 37 waived requirements, 55 requirement ids in the SDD (55 rows); 4 warnings (single covering test: REQ-CamMgr-017, 018, 019, 023, each waived in the skill's form) |
| `fth render-sdd-tests --check test/system/plan.json docs/sdd.md` | Tests table agrees with the plan (15 tests) |
| `gen_plan.py` rerun in a scratch directory | `plan.json` identical |
| `fth render-plan` | `plan.md` identical |
| `fth planted-faults-menu` | `faults-menu.json` identical; `max_count` 2, 10 tests, one `uut-state` fault |
| SDD verification column against section 8 and `covers` | 55 rows: every "Unit Test" requirement is named by a unit test; every "Integration Test" requirement is in a `covers` list or a CM row |

The diff touches `docs/sdd.md` (REQ-CamMgr-055, the `m_reader` row of 3.4, the `OpenWaitBounded` row of section 8) and the ledger. The model, the plan, the menu and the fault declarations are unchanged, so the ruling check of round 1 stands.

## Findings

| Key | Tag | Status | Class | Site | Finding | Rewrite |
|---|---|---|---|---|---|---|
| RED-SINGLE, TICK-L52, FAULT-L71-COLLATERAL, L71-LOAD, UT-CONFIG-ASSERT | must-fix | closed (round 2), unchanged | — | — | Sites not changed. | — |
| L21-LOAD, REQ050-IDLE, L59-WAIT, SDD-TWO-L-TABLES, TRACE-TEXT, TRACE-SECTION | could-fix | closed (rounds 2, 3), unchanged | — | — | Sites not changed. | — |
| PKT-ORDER, REQ050-TRACE, TICK-L52-EDGE | low-confidence | closed (rounds 2, 3), unchanged | — | — | Sites not changed. | — |
| GATE-ARM-TRACE, GATE-IDLE-OFF | could-fix | closed (gate-1 round 2), unchanged | — | — | Sites not changed. | — |
| GATE-OPEN-EDGE | low-confidence | closed, verified | assertion that cannot be observed as written | section 8 `OpenWaitBounded`, last sentence | The row names the hook (the stand-in semaphore of the test build calls the test back when `waitTimeout` returns; the test releases the `open()` there), runs both orders of the reader and the component thread at the mutex, and observes by a following start that makes no exchange before its own `open()`, held 200 ms, returns. The private count is no longer named. | — |

## Totals

| Tag | Open | New this round | Closed this round | Closed in all |
|---|---|---|---|---|
| must-fix | 0 | 0 | 0 | 5 |
| could-fix | 0 | 0 | 0 | 8 |
| low-confidence | 0 | 0 | 1 | 4 |

## Verdict

APPROVED. No finding is open. Every ruling that binds CameraManager (R-17, R-21, R-22, R-31; R-19 and R-20 as context) is applied, and nothing in the SDD, model, plan or unit-test list contradicts the rulings or the SSDD at f65568f.

## Changed items reviewed

- REQ-CamMgr-055 as reworded ("whose result the component has not received when its wait of `OPEN_WAIT_MAX_MS` ends"): both outcomes of the `OpenWaitBounded` edge case agree with it; CM-3 and the plan's waiver entry do not depend on the old wording.
- 3.4 `m_reader` row: a list of fields, no test consequence.

## Carried to the approver and the harness work (not findings)

- L2-1 at 431 MB/s with no measured store rate for twelve slots, and the component's L7-1 differing from the project's (D2-8): open at the project, no ruling names it.
- The project's `test/system/plan.json`, `allocation.md` and `sketch/Capture.fpp` do not yet carry R-31 and R-21 at f65568f (ledger).
- The 0.1 s jitter allowance of L5-2 and the open time of a fitted camera against `OPEN_WAIT_MAX_MS` are not measured.
- The test functions, `ldc.py`, `kat/` and `vectors/` are still those of the ten-slot plan and were not reviewed.

## Disagreement log

| Key | Reviewer position | Author position | State |
|---|---|---|---|
| L21-LOAD | State a measured store rate, or lower two rates. | Keep the project's rates; state the load as not measured and report it. | Resolved in round 2 of the first loop: author's position accepted. |

No disagreement is open in this lane.
