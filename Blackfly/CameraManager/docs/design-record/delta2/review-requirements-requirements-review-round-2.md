review rounds: 3 (source: prompt) — round 2 — artifact lestarch-autobot/fprime-devices `delta2/CameraManager` @ ae161a6661c44ba4259803ca2394243fb1e79917, `Blackfly/CameraManager/docs/sdd.md` section 2 "Requirements" (REQ-CamMgr-001 to -055)

# Requirements review, CameraManager Delta 2, round 2

- Reviewer: `requirements-review.agent.md` and `fprime-requirements-review` skill of lestarch-autobot/fprime `system-campaign-skills` @ 90bc32288f9c74bd11fd44349d9f40eb469e23ef. Same session as round 1.
- Change reviewed: `git diff 8468c427 ae161a6 -- Blackfly/CameraManager`; author's dispositions read from `docs/design-record/delta2/close-round-1.md`.
- RQ-1..4 re-run on the rows changed since round 1 (018, 020, 043, 048, 049, 050, 051, 052, 053) and the added rows (054, 055). RS-1..4 re-run on all 55 rows. Design text and test lists read only to verify what the rows claim.
- C++ not read. Nothing was posted to GitHub. The artifact was not edited.

## Per-requirement (changed and added rows)

| ID | RQ-1 | RQ-2 | RQ-3 | RQ-4 |
|---|---|---|---|---|
| REQ-CamMgr-018 (changed) | pass | pass | pass | pass |
| REQ-CamMgr-020 (trace changed) | pass | pass | pass | pass |
| REQ-CamMgr-043 (changed) | pass | pass | pass | pass |
| REQ-CamMgr-048 (changed) | pass | pass | pass | pass; see req-weak-verification:REQ-CamMgr-048 (low-confidence) |
| REQ-CamMgr-049 (verification changed) | pass | pass | pass | pass |
| REQ-CamMgr-050 (changed) | pass | fail → req-unclear:REQ-CamMgr-050 | pass | pass |
| REQ-CamMgr-051 (changed) | pass | pass | pass | pass |
| REQ-CamMgr-052 (changed) | pass | pass | pass | pass |
| REQ-CamMgr-053 (changed) | pass | pass | pass | pass |
| REQ-CamMgr-054 (added) | pass | pass | pass | pass |
| REQ-CamMgr-055 (added) | pass | pass | pass | pass |

## Request trace (RS-1), elements that failed or were conditional in round 1

| Request element (quoted) | REQ-IDs | Covered? |
|---|---|---|
| 10 "Don't fail if the project only has 10", "unfitted slot must not fail the deployment" | 050, 020, 021, 015, 055 | pass (the failed open is now bounded by 055) |
| 11 "move to 10Hz" | 018, 044, 052, 053 | pass |
| 12 "timeouts ... must keep their durations" | 018, 052, 045 | pass |
| 13 "start steps ... must keep their durations" | 054 | pass |

Elements 1 to 9 and 14 to 16: unchanged, pass as in round 1.

## Fault scenarios (RS-2), rows that failed in round 1 and new rows

| Interface / input / resource | Scenario | REQ-ID or owner | Covered? |
|---|---|---|---|
| Scheduler tick | ticks arrive while inputs are not serviced | 053 (bounded: queue size of 3.5, 1500 ms) | pass |
| Capture request, image buffer | full queue while a transport open does not return | 049, 053, 055 | pass |
| Transport | open that does not complete | 055 | pass |
| Transport | clear-halt that does not complete | 040 (a failed control exchange of a capture start); design 3.2 | pass |
| Startup configuration | slot above `MAX_SLOT`, tick period or largest image zero, queue too small | owner line in SDD §7: the deployment; `configure` asserts | pass (waived) |
| Capture request | more than four requests to one slot in 1500 ms | owner: the coordinator (SDD 3.12, §7); reported by the author to the project | pass (waived) |

All other rows: unchanged, pass as in round 1.

## Consistency (RS-3)

- IDs unique, 001 to 055, no gaps.
- 018 and 044: 018 now carries the discarded-tick term. Consistent.
- 018 and 052: 052 is 018 at every period. No restatement left.
- 043, 048, 049: 043 is limited to a capturing slot; 048 bounds the stop during a start at 1500 ms of receipt, which is stricter than 049 plus handling and is met by the design's 1350 ms slice. Consistent with the 2 s of REQ-LDC-016 and REQ-LDC-103.
- 049 and 055: `OPEN_WAIT_MAX_MS` (1000 ms) is below 1500 ms. Consistent.
- 020 and 055: 055 adds the time limit to the open of 020. No conflict.
- 050 against 016 and unit test `UnfittedSlotStartup`: → req-unclear:REQ-CamMgr-050.

## Scope (RS-4)

- No row names the bench, a host or a product.
- [V] Unchanged from round 1: the project sketch gives each camera instance `queue size 10`; 053 holds only with the 32 of section 3.5. The author reports it to the project (D2-1). For the approver, not a finding on the table.
- [V] REQ-LDC-112, now the parent of 020, 050 and 055, is allocated to no element by the project; the author reports it. For the approver.

## Findings

| Key | Tag | Class | Site | Status | Finding | Rewrite |
|---|---|---|---|---|---|---|
| req-not-verifiable:REQ-CamMgr-052 | must-fix | req-not-verifiable | REQ-CamMgr-052, REQ-CamMgr-018 | closed (verified) | 018 now gives both bounds (`IMAGE_TIMEOUT` to `IMAGE_TIMEOUT` plus two tick periods) and the start of the interval with no image; 052 points at 018. The two-period bound, instead of my one, follows from the rounding up and the fault at tick N + 1 (SDD 3.12) and is accepted. `ImageTimeoutAtTickPeriods` checks ticks 51/50, 6/5, 52/51. | — |
| req-set-inconsistent:REQ-CamMgr-044+REQ-CamMgr-052 | must-fix | req-set-inconsistent | REQ-CamMgr-044, REQ-CamMgr-018 | closed (verified) | 018: "each discarded scheduler tick (REQ-CamMgr-044) adding one period". | — |
| req-not-verifiable:REQ-CamMgr-053 | must-fix | req-not-verifiable | REQ-CamMgr-053 | closed (verified) | Row states queue size, period and 1500 ms. `TickFloodWhileBusy` and `ConfigureAsserts` trace to it. | — |
| req-no-verification:REQ-CamMgr-049 | must-fix | req-no-verification | REQ-CamMgr-049 | closed (verified) | "Unit Test, Integration Test"; CM-3 traces to 049 with pass limits (1500 ms, 150 ms). The open and clear-halt are now limited by the component (055, `OPEN_WAIT_MAX_MS`). | — |
| req-set-gap:"start steps counted in ticks must keep their durations" | must-fix | req-set-gap | REQ-CamMgr-054 | closed (verified) | 054 added; `StartIndependentOfTicks` traces to it and runs at 100 ms and 1000 ms. | — |
| req-set-inconsistent:REQ-CamMgr-043+REQ-CamMgr-049 | could-fix | req-set-inconsistent | REQ-CamMgr-043, -048 | closed (verified) | 043 "received while capturing ... of receipt"; 048 "within 1500 ms of receipt". | — |
| req-unclear:REQ-CamMgr-018 | could-fix | req-unclear | REQ-CamMgr-018 | closed (verified) | "(stored, dropped or discarded)". | — |
| req-unclear:REQ-CamMgr-050 | could-fix | req-unclear | REQ-CamMgr-050 | reopened (my round 1 wording) | "Report the slot idle" reads as a slot status report. Unit test `UnfittedSlotStartup` expects "no state report, `State` idle", and 016 reports at a change only. The row and its test disagree on one word. | "With no camera present on its configured transport, the component shall complete startup configuration, leave the slot idle and raise no event." |
| req-no-rationale:REQ-CamMgr-050 | could-fix | req-no-rationale | REQ-CamMgr-050, REQ-CamMgr-020 | closed (verified) | Both trace to REQ-LDC-112; the sentence below the table is gone. | — |
| req-unclear:REQ-CamMgr-051 | could-fix | req-unclear | REQ-CamMgr-051 | closed (verified) | Rewritten; `SlotRange` checks slots 0 and 11 in the three places. | — |
| req-unclear:section-2-form | could-fix | req-unclear | section 1, paragraph below the table | closed (verified) | REQ-LDC-112 sentence and "(3.11)" removed. | — |
| req-set-no-fault-coverage:configure/out-of-range | low-confidence | req-set-no-fault-coverage | SDD §7 owner table | closed (verified) | Owner line present; `ConfigureAsserts` added. | — |
| req-unclear:IMAGE_TIMEOUT-unit | low-confidence | req-contains-design | REQ-CamMgr-018, `IMAGE_TIMEOUT` | open, for the approver | Author keeps ms (ruling R-8, "keep their durations"). I agree; this is not a disagreement. The standing directive (timeouts as tick counts) is waived here only if the approver says so. | None. |
| req-weak-verification:REQ-CamMgr-048 | low-confidence | req-weak-verification | REQ-CamMgr-048 (new in round 2) | open | 048 gained "within 1500 ms of receipt", but neither test traced to it (`StopDuringStart`, `StartAbandonedReaderBusy`) states a time. Low-confidence because the method (Unit Test) is right and the test text belongs to the test-design review. | Add to `StopDuringStart`: "with the stop sent at the start of a slice of 1350 ms, the idle report comes within 1500 ms of the request". |

## Totals

must fix: 0   could fix: 1   low-confidence: 2   open disagreements: 0

Round 1 findings: 13. Closed and verified: 11. Reopened: 1 (could-fix). Open for the approver: 1 (low-confidence). New: 1 (low-confidence).

## Verdict

Review-passing: no must-fix open. One could-fix (one word in 050) and two low-confidence items remain; none blocks approval.

Two points the approver should see, both already reported by the author: the sketch's `queue size 10` against the 32 that 053 needs, and REQ-LDC-112 allocated to no element.

## Disagreement log

| Round | Key | Author position | Reviewer position | Status |
|---|---|---|---|---|
| 2 | — | — | — | none |

## Open-finding list carried to round 3

could-fix: req-unclear:REQ-CamMgr-050 (reopened).
low-confidence: req-unclear:IMAGE_TIMEOUT-unit (for the approver); req-weak-verification:REQ-CamMgr-048.

must fix: 0  could fix: 1  open disagreements: 0
