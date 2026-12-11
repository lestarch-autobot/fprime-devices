review rounds: 3 (source: prompt) — gate-1 loop round 2, Mode A (plan review), lestarch-autobot/fprime-devices `delta2/CameraManager` at ba7a6a27e87867863a9c52553bae6ef5ed4b5883, `Blackfly/CameraManager`

# System-test design review, CameraManager Delta 2, gate-1 loop, round 2

Reviewer: system-test-review. Local review only; nothing posted; artifact not edited. C++, `tests/test_*.py`, `ldc.py`, `kat/`, `vectors/` not reviewed.
Input: `git diff 2b4408c ba7a6a2 -- Blackfly/CameraManager` and the author's `docs/design-record/delta2/close-gate1-round-1.md`. Rulings and SSDD: ldc-project `devel` at f65568f, as in round 1.

## Tool results (fth v0.1.29, fb09828), whole artifact at ba7a6a2

| Check | Result |
|---|---|
| `fth verify-plan test/system/plan.json --sdd docs/sdd.md` | plan ok: 15 tests, 10 planted faults, 37 waived requirements, 55 requirement ids in the SDD (55 rows); 4 warnings (single covering test: REQ-CamMgr-017, 018, 019, 023, each waived in the skill's form) |
| `fth render-sdd-tests --check test/system/plan.json docs/sdd.md` | Tests table agrees with the plan (15 tests) |
| `gen_plan.py` rerun in a scratch directory | `plan.json` identical |
| `fth render-plan` | `plan.md` identical |
| `fth planted-faults-menu` | `faults-menu.json` identical; `max_count` 2, 10 tests, one `uut-state` fault |
| SDD verification column against section 8 and `covers` | 55 rows: every "Unit Test" requirement is named by a unit test; every "Integration Test" requirement is in a `covers` list or a CM row |

The diff touches `docs/sdd.md` (3.2, section 7, three rows of section 8) and one ledger row. The model, the plan, the menu and the fault declarations are unchanged, so the ruling check of round 1 stands.

## Findings

| Key | Tag | Status | Class | Site | Finding | Rewrite |
|---|---|---|---|---|---|---|
| RED-SINGLE, TICK-L52, FAULT-L71-COLLATERAL, L71-LOAD, UT-CONFIG-ASSERT | must-fix | closed (round 2), unchanged | — | — | Sites not changed. | — |
| L21-LOAD, REQ050-IDLE, L59-WAIT, SDD-TWO-L-TABLES, TRACE-TEXT, TRACE-SECTION | could-fix | closed (rounds 2, 3), unchanged | — | — | Sites not changed. | — |
| PKT-ORDER, REQ050-TRACE, TICK-L52-EDGE | low-confidence | closed (rounds 2, 3), unchanged | — | — | Sites not changed. | — |
| GATE-ARM-TRACE | could-fix | closed, verified | unit-test traceability | section 8 `StartStepResent` | The row traces to REQ-CamMgr-046 and REQ-CamMgr-018. | — |
| GATE-IDLE-OFF | could-fix | closed, verified | unit-test list: named failure path | section 7 row; section 8 `CameraLostWhileIdle` | The unit test is in the list with the proposed text. The row names both events (`ControlFailed` when the transport was open, `CameraOpenFailed` when not). The added trace to REQ-CamMgr-040 is right: the failing exchange of that start is a control exchange that is neither a parameter write nor `AcquisitionStart`. | — |
| GATE-OPEN-EDGE | low-confidence | new | assertion that cannot be observed as written | section 8 `OpenWaitBounded`, last sentence (new) | Two points. (1) "The semaphore count is zero when the reader parks" names a private count; the row gives no observation. The earlier clause of the same test has one: the next start waits for its own `open()` (held 200 ms, no exchange before it returns). (2) The release point "after `waitTimeout` has returned and before the component thread takes the mutex" is inside the component; the row does not say how the test reaches it. Without a named hook the release is by timing, either outcome passes, and the test cannot show that the edge was hit. | Replace the last clause by: "in both cases a following start, with the stand-in holding its `open()` for 200 ms, makes no exchange before that call returns." Name the hook, for example: "the stand-in semaphore of the test build calls the test back when `waitTimeout` returns", or state that the release is by timing and the test is run for both orders. |

## Totals

| Tag | Open | New this round | Closed this round | Closed before |
|---|---|---|---|---|
| must-fix | 0 | 0 | 0 | 5 |
| could-fix | 0 | 0 | 2 | 6 |
| low-confidence | 1 (GATE-OPEN-EDGE) | 1 | 0 | 3 |

## Verdict

APPROVED WITH COMMENTS. No must-fix and no could-fix finding is open. GATE-OPEN-EDGE does not block the design; it should be settled before the unit test is written.

## Changed items reviewed

- SDD 3.2, hand-over under the `m_reader` mutex: agrees with both outcomes the new `OpenWaitBounded` sentence allows. No system test depends on it.
- Ledger R-21 row: D2-1 closes "once the topology carries it"; a project action, no effect on the plan.

## Disagreement log

| Key | Reviewer position | Author position | State |
|---|---|---|---|
| L21-LOAD | State a measured store rate, or lower two rates. | Keep the project's rates; state the load as not measured and report it. | Resolved in round 2 of the first loop: author's position accepted. |

No disagreement is open in this lane.

## Open findings carried to the next round

low-confidence: GATE-OPEN-EDGE.
