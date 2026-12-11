review rounds: 3 (source: prompt) — round 2, Mode A (plan review), lestarch-autobot/fprime-devices `delta2/CameraManager` at ae161a6661c44ba4259803ca2394243fb1e79917, `Blackfly/CameraManager`

# System-test design review, CameraManager Delta 2, round 2

Reviewer: system-test-review. Local review only; nothing posted; artifact not edited. C++, `tests/test_*.py`, `ldc.py`, `kat/`, `vectors/` not reviewed.
Input: `git diff 8468c427 ae161a6 -- Blackfly/CameraManager` and the author's `docs/design-record/delta2/close-round-1.md`.

## Tool results (fth v0.1.29, fb09828), whole artifact

| Check | Result |
|---|---|
| `fth verify-plan test/system/plan.json --sdd docs/sdd.md` | plan ok: 15 tests, 10 planted faults, 37 waived requirements, 55 requirement ids in the SDD (55 rows); 4 warnings (single covering test: REQ-CamMgr-017, 018, 019, 023, each now waived) |
| `fth render-sdd-tests --check test/system/plan.json docs/sdd.md` | Tests table agrees with the plan (15 tests) |
| `gen_plan.py` rerun in a scratch directory | `plan.json` identical |
| `fth render-plan` | `plan.md` identical |
| `fth planted-faults-menu` | `faults-menu.json` identical; `max_count` 2, 10 tests, one `uut-state` fault |
| SDD verification column against section 8 and `covers` | every "Unit Test" requirement is named by a unit test; every "Integration Test" requirement is in a `covers` list or a CM row (new: 049 and 055 in CM-3, 054 in `StartIndependentOfTicks`, 053 in `ConfigureAsserts`) |

## Findings

| Key | Tag | Status | Class | Site | Finding | Rewrite |
|---|---|---|---|---|---|---|
| RED-SINGLE | must-fix | closed, verified | redundancy | `plan.json` `requirements` | REQ-016 is covered by L2-1, L2-19, L2-21, L5-9 (four different planted faults, `max_count` 2). REQ-046 by L3-2 (no fault) and L2-21. REQ-017, 018, 019, 023 have `verification` "unit test (...)", naming no test, and a note with the reason: the skill's waiver form. Decision 7 records it. | — |
| TICK-L52 | must-fix | closed, verified | pass by construction | L5-2 | Check `t(event camera0.ImageTimeout) - t(event camera0.CaptureStarted of the second sequence) within [5.0, 5.3] s` added with a rationale citing SDD 3.12; 0.5 s and 50 s both fail. It does not fail under `ack_timeout_long`, so that fault's `fails` list stays exact. See TICK-L52-EDGE for the lower bound. | — |
| FAULT-L71-COLLATERAL | must-fix | closed, verified | fault menu honesty | `planted_faults.py` `L7_1`, menu | Predicate added, verbatim; menu regenerates identically. | — |
| L71-LOAD | must-fix | closed, verified | constant source | L7-1 | Slot 0 at 1.0 frame/s, bound `>= 19` (20 less 5 percent), 294 MB/s against the 300 MB/s of A17; the difference from the project's test is stated in the rationale and decision 7. | — |
| UT-CONFIG-ASSERT | must-fix | closed, verified | unit-test list | `docs/sdd.md` section 8 | `ConfigureAsserts`: `tickPeriodMs` 0, `maxPayloadBytes` 0, and the queue depths; REQ-CamMgr-052, 053. | — |
| L21-LOAD | could-fix | closed (author declined the change; position accepted) | constant source | L2-1 rationale | The load (17.6 images/s, 431 MB/s) is now stated as not measured, with the sign that tells a store gap from a CameraManager gap (`ImagesDropped`) and a report to the project campaign. That meets the first half of the rewrite; the measured rate does not exist yet. Not blocking. | — |
| REQ050-IDLE | could-fix | closed, verified | assertion strength | L2-21, L5-9 | Bracket and two checks before `START_CAPTURE` in both tests. | — |
| L59-WAIT | could-fix | closed, verified | constant source | L5-9 rationale | 15 s sourced to `OPEN_WAIT_MAX_MS` (SDD 3.2, 3.11). | — |
| SDD-TWO-L-TABLES | could-fix | closed, verified | SDD test table | `docs/sdd.md` section 9 | One generated L table, in section 9; CM rows kept; limits moved to a paragraph. | — |
| TRACE-TEXT | could-fix | closed, verified | traceability wording | REQ-034, REQ-007 | Both texts corrected. | — |
| PKT-ORDER | low-confidence | closed, verified | fault menu determinism | L2-1 rationale | Span stated: window W of the test. | — |
| REQ050-TRACE | low-confidence | closed, verified | traceability | `docs/sdd.md` REQ-050 | Traces to REQ-LDC-112; the allocation gap is reported to the project. | — |
| TICK-L52-EDGE | low-confidence | new | bound without margin | L5-2, lower bound 5.0 s | The lower bound equals the nominal earliest time. By SDD 3.6 `CaptureStarted` and the `ARM` message are sent in the same handler, so the margin is one queue hop. Tick 1 after `ARM` can come any time in (0, 100] ms and tick 51 comes 5000 ms after it give or take the jitter of the rate-group timer; an early tick 51 after a tick 1 that came just after `ARM` gives 4.999 s and a FAIL on a correct build. I cannot measure the jitter without the bench. | `within [4.9, 5.3] s`, rationale "0.1 s below for the jitter of the 10 Hz timer; 0.5 s still fails", or cite the measured jitter of the rate group and keep 5.0. |
| TRACE-SECTION | could-fix | new (present in round 1, missed) | traceability wording | `gen_plan.py` `UNIT`; 37 waived entries, including the four waivers of RED-SINGLE | `verification` reads "unit test (SDD section 9)". The unit-test list is section 8; section 9 is "Tests" (CM and L). `test/system/README.md` line 5 uses section 9 correctly for the L table. | `UNIT = "unit test (SDD section 8)"`; for REQ-002, 032, 049, 055 "component test CM-n (SDD section 9)". |

## Totals

| Tag | Open | Closed this round |
|---|---|---|
| must-fix | 0 | 5 |
| could-fix | 1 (TRACE-SECTION) | 5 |
| low-confidence | 1 (TICK-L52-EDGE) | 2 |

## Verdict

APPROVED WITH COMMENTS. No must-fix finding is open. The two open items do not block; TICK-L52-EDGE should be settled before the harness work fixes the bound in a check function.

## Changed items reviewed

- New REQ-CamMgr-054 and 055 and the change of 049 to Integration Test: each has a unit test or CM-3; none needs a system test, and the plan says why (055: a failed open returns at once on the bench).
- `ImageTimeoutAtTickPeriods` (ticks 51/50, 6/5, 52/51) and `TicksBeforeArmNotCounted` agree with SDD 3.12 and with REQ-CamMgr-018 as reworded.
- L2-21 as second test of REQ-046 has no time bound of its own; its report must come within the 62 s wait. Accepted, as L3-2 carries the 30 s and `StartBudget` the 10 s.
- The fth warnings for 017, 018, 019, 023 remain because the tests still list them in `covers` as supplementary evidence; the waiver form is met.

## Disagreement log

| Key | Reviewer position | Author position | State |
|---|---|---|---|
| L21-LOAD | State a measured store rate, or lower two rates. | Keep the project's rates; state the load as not measured and report it. | Resolved in round 2: author's position accepted (could-fix, stated risk, owner is the project campaign). |

## Open findings carried to round 3

could-fix: TRACE-SECTION.
low-confidence: TICK-L52-EDGE.
