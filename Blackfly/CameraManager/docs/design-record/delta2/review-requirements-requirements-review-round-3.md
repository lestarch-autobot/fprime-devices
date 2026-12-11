review rounds: 3 (source: prompt) — round 3 (last) — artifact lestarch-autobot/fprime-devices `delta2/CameraManager` @ 9e3ca88d16fd7cc08cf6459030c3f15ce97c5cc8, `Blackfly/CameraManager/docs/sdd.md` section 2 "Requirements" (REQ-CamMgr-001 to -055)

# Requirements review, CameraManager Delta 2, round 3

- Reviewer: `requirements-review.agent.md` and `fprime-requirements-review` skill of lestarch-autobot/fprime `system-campaign-skills` @ 90bc32288f9c74bd11fd44349d9f40eb469e23ef. Same session as rounds 1 and 2.
- Change reviewed: `git diff ae161a6 9e3ca88 -- Blackfly/CameraManager`; author's dispositions read from `docs/design-record/delta2/close-round-2.md`.
- In the requirements table one row changed since round 2: REQ-CamMgr-050. RQ-1..4 re-run on it. RS-1..4 re-run on all 55 rows, with the changed design text (3.2, 3.4, 3.6, 3.7, 3.10, §7) and test lists read only to check what the rows claim.
- C++ not read. Nothing was posted to GitHub. The artifact was not edited.

## Per-requirement (changed row)

| ID | RQ-1 | RQ-2 | RQ-3 | RQ-4 |
|---|---|---|---|---|
| REQ-CamMgr-050 (changed) | pass | pass | pass | pass |

## Request trace (RS-1)

All 16 request elements covered, as in round 2. No row removed; no element lost its row.

## Fault scenarios (RS-2)

As in round 2, all rows pass or are waived with an owner. Changed design text adds one case:

| Interface / input / resource | Scenario | REQ-ID or owner | Covered? |
|---|---|---|---|
| Component queue | the message that arms the image timeout is refused by a full queue and sent again at the next tick | 018 (bound), 044 | pass, with the remark of req-unclear:REQ-CamMgr-018-arm-resend |

## Consistency (RS-3)

- IDs unique, 001 to 055, no gaps.
- 050 against 016, 038 and unit test `UnfittedSlotStartup` ("no state report, `State` idle"): consistent with "leave the slot idle".
- 018 against the new resend of the arming message: → req-unclear:REQ-CamMgr-018-arm-resend (low-confidence).
- No other pair changed since round 2.

## Scope (RS-4)

- No row names the bench, a host or a product.
- [V] For the approver, unchanged and reported by the author to the project: the sketch's `queue size 10` against the 32 that 053 needs; REQ-LDC-112 (parent of 020, 050, 055) allocated to no element.

## Findings

| Key | Tag | Class | Site | Status | Finding | Rewrite |
|---|---|---|---|---|---|---|
| req-not-verifiable:REQ-CamMgr-052 | must-fix | req-not-verifiable | REQ-CamMgr-052, -018 | closed (verified round 2) | — | — |
| req-set-inconsistent:REQ-CamMgr-044+REQ-CamMgr-052 | must-fix | req-set-inconsistent | REQ-CamMgr-044, -018 | closed (verified round 2) | — | — |
| req-not-verifiable:REQ-CamMgr-053 | must-fix | req-not-verifiable | REQ-CamMgr-053 | closed (verified round 2) | — | — |
| req-no-verification:REQ-CamMgr-049 | must-fix | req-no-verification | REQ-CamMgr-049 | closed (verified round 2) | — | — |
| req-set-gap:"start steps counted in ticks must keep their durations" | must-fix | req-set-gap | REQ-CamMgr-054 | closed (verified round 2) | — | — |
| req-set-inconsistent:REQ-CamMgr-043+REQ-CamMgr-049 | could-fix | req-set-inconsistent | REQ-CamMgr-043, -048 | closed (verified round 2) | — | — |
| req-unclear:REQ-CamMgr-018 | could-fix | req-unclear | REQ-CamMgr-018 | closed (verified round 2) | — | — |
| req-unclear:REQ-CamMgr-050 | could-fix | req-unclear | REQ-CamMgr-050 | closed (verified round 3) | Row now reads "leave the slot idle"; agrees with `UnfittedSlotStartup` and 016. | — |
| req-no-rationale:REQ-CamMgr-050 | could-fix | req-no-rationale | REQ-CamMgr-050, -020 | closed (verified round 2) | — | — |
| req-unclear:REQ-CamMgr-051 | could-fix | req-unclear | REQ-CamMgr-051 | closed (verified round 2) | — | — |
| req-unclear:section-2-form | could-fix | req-unclear | section 1, paragraph below the table | closed (verified round 2) | — | — |
| req-set-no-fault-coverage:configure/out-of-range | low-confidence | req-set-no-fault-coverage | SDD §7 | closed (verified round 2) | — | — |
| req-weak-verification:REQ-CamMgr-048 | low-confidence | req-weak-verification | REQ-CamMgr-048 | closed (verified round 3) | `StopDuringStart` now states: stop sent at the beginning of a 1350 ms slice, idle report within 1500 ms of the request. | — |
| req-unclear:IMAGE_TIMEOUT-unit | low-confidence | req-contains-design | REQ-CamMgr-018, `IMAGE_TIMEOUT` | open, for the approver | Author and reviewer agree on ms (ruling R-8; "keep their durations"). The standing directive (timeouts as tick counts) needs the approver's word to be set aside here. Not a disagreement. | None. |
| req-unclear:REQ-CamMgr-018-arm-resend | low-confidence | req-unclear | REQ-CamMgr-018 (new in round 3) | open | 018 counts from "its capturing report" when no image has come. The design counts from the arming message, which round 3 lets be refused by a full queue and sent again at the next tick; the upper bound of 018 then grows by one period without a tick of 044 necessarily being discarded. Low-confidence: it needs a full queue of 32, where ticks are discarded too, and no test can tell the two apart. | In 018: "each discarded scheduler tick or refused arming message adding one period", or leave as is and accept the corner. |

## Totals

must fix: 0   could fix: 0   low-confidence: 2   open disagreements: 0

Over three rounds: 15 findings (5 must-fix, 6 could-fix, 4 low-confidence). Closed and verified: 13. Open: 2 low-confidence, one of them for the approver.

## Verdict

Review-passing. No must-fix or could-fix open, no disagreement. The requirements table of commit 9e3ca88 is fit to go to the approver.

For the approver, three items:

- `IMAGE_TIMEOUT` stays in milliseconds against the standing tick-count directive (author and reviewer agree it should).
- The project sketch gives the camera instances `queue size 10`; REQ-CamMgr-053 needs 32.
- REQ-LDC-112 is allocated to no element by the project.

## Disagreement log

| Round | Key | Author position | Reviewer position | Status |
|---|---|---|---|---|
| 1 to 3 | — | — | — | none |

must fix: 0  could fix: 0  open disagreements: 0
