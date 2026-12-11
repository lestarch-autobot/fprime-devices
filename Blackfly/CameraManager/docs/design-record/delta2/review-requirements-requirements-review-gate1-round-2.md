review rounds: 3 (source: prompt) — gate-1 loop, round 2 — artifact lestarch-autobot/fprime-devices `delta2/CameraManager` @ ba7a6a27e87867863a9c52553bae6ef5ed4b5883, `Blackfly/CameraManager/docs/sdd.md` section 2 "Requirements" (REQ-CamMgr-001 to -055)

# Requirements review, CameraManager Delta 2, gate-1 loop, round 2

- Reviewer: `requirements-review.agent.md` and `fprime-requirements-review` skill of lestarch-autobot/fprime `system-campaign-skills` @ 90bc32288f9c74bd11fd44349d9f40eb469e23ef. Same session as rounds 1 to 3 and gate-1 round 1.
- Change reviewed: `git diff 2b4408c ba7a6a2 -- Blackfly/CameraManager`; author's dispositions read from `docs/design-record/delta2/close-gate1-round-1.md`.
- Project context unchanged: lestarch-autobot/ldc-project `devel` @ f65568f.
- The change touches no row of the requirements table (55 rows, as at 2b4408c) and no FPP file. RQ-1..4: no row to re-run; the rows the new text names (010, 018, 021, 040, 049, 055) were read against it. RS-1..4 re-run on all 55 rows.
- C++ not read. Nothing was posted to GitHub. The artifact was not edited.

## New text against the rows it names

| Text | Rows | Result |
|---|---|---|
| `StartStepResent` now traces to REQ-CamMgr-046 and REQ-CamMgr-018 | 018 | the "refused arming message" clause of 018 has a traced test. Pass. |
| Section 7 row "Camera switched off while the slot is idle": `ControlFailed` when the transport was open, `CameraOpenFailed` when not | 010, 020, 040, 021 | each event is that of the row named (040 for a failed control exchange, 020 for a failed open). Pass. |
| New unit test `CameraLostWhileIdle` | 010, 021, 040 | the three traces fit: no product (010), faulted with `ControlFailed` (040), second start captures (021). "Ticks raise no event and no report" agrees with 016 (report at a change only). Pass. |
| 3.2 hand-over under the `m_reader` mutex; `OpenWaitBounded` edge case | 049, 055, 021 | a result that arrives after the wait of `OPEN_WAIT_MAX_MS` has ended and before the component thread takes the mutex lets the start go on. See req-unclear:REQ-CamMgr-055-edge (low-confidence). |
| Ledger row R-21 qualified ("once the topology carries it") | — | agrees with the project sketch at f65568f. |

## Request trace (RS-1)

All 18 request elements covered, as in gate-1 round 1. No row added, removed or changed.

## Fault scenarios (RS-2)

As in gate-1 round 1, all rows pass or are waived with an owner. Changed:

| Interface / input / resource | Scenario | REQ-ID or owner | Covered? |
|---|---|---|---|
| Camera | switched off while the slot is idle, transport open | 010, 040, 021; unit test `CameraLostWhileIdle` | pass |
| Camera | switched off while the slot is idle, transport not open | 010, 020, 021; `UnfittedSlotStart` | pass |
| Transport | open that completes as its wait ends | 055, 049 | pass, with the remark of req-unclear:REQ-CamMgr-055-edge |

## Consistency (RS-3)

- IDs unique, 001 to 055, no gaps.
- 018 against `StartStepResent`: consistent.
- 055 against the new 3.2 sentence: → req-unclear:REQ-CamMgr-055-edge (low-confidence).
- No other pair changed.

## Scope (RS-4)

- No row names the bench, a host or a product. Unchanged.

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
| req-unclear:REQ-CamMgr-050 | could-fix | req-unclear | REQ-CamMgr-050 | closed (verified round 3) | — | — |
| req-no-rationale:REQ-CamMgr-050 | could-fix | req-no-rationale | REQ-CamMgr-050, -020 | closed (verified round 2) | — | — |
| req-unclear:REQ-CamMgr-051 | could-fix | req-unclear | REQ-CamMgr-051 | closed (verified round 2) | — | — |
| req-unclear:section-2-form | could-fix | req-unclear | section 1, section 2 | closed (verified round 2) | — | — |
| req-set-no-fault-coverage:configure/out-of-range | low-confidence | req-set-no-fault-coverage | SDD §7 | closed (verified round 2) | — | — |
| req-weak-verification:REQ-CamMgr-048 | low-confidence | req-weak-verification | REQ-CamMgr-048 | closed (verified round 3) | — | — |
| req-unclear:IMAGE_TIMEOUT-unit | low-confidence | req-contains-design | REQ-CamMgr-018, `IMAGE_TIMEOUT` | closed by ruling R-31 | — | — |
| req-unclear:REQ-CamMgr-018-arm-resend | low-confidence | req-unclear | REQ-CamMgr-018 | closed (verified gate-1 round 1) | — | — |
| req-weak-verification:REQ-CamMgr-018-arm-resend-trace | low-confidence | req-weak-verification | REQ-CamMgr-018, `StartStepResent` | closed (verified gate-1 round 2) | `StartStepResent` traces to "REQ-CamMgr-046, REQ-CamMgr-018". | — |
| req-unclear:REQ-CamMgr-055-edge | low-confidence | req-unclear | REQ-CamMgr-055, SDD 3.2, `OpenWaitBounded` (new) | open | 055 says an open "not completed within `OPEN_WAIT_MAX_MS` shall fault the slot". The new 3.2 text lets a start go on when the result arrives after the wait has ended and before the component thread takes the mutex, and `OpenWaitBounded` accepts either outcome there. Read to the letter, the row and the design differ for that window. Low-confidence: the window is one scheduling interval, below what a test can time, and going on with a good open is the better behaviour. | Leave the row and accept the corner, or in 055: "An open of the transport whose result the component has not received when its wait of `OPEN_WAIT_MAX_MS` ends shall fault the slot with a `WARNING_HI` event." |

## Totals

must fix: 0   could fix: 0   low-confidence: 1   open disagreements: 0

Open findings carried in: 1. Closed and verified: 1. New: 1 (low-confidence).

## Verdict

Review-passing. No must-fix or could-fix open, no disagreement. The change adds no row and contradicts no ruling binding CameraManager (R-17, R-21, R-22, R-31) and nothing in the SSDD at f65568f.

For the approver, unchanged and on the project side: `sketch/Capture.fpp` at f65568f gives the camera managers `queue size 10` against the 32 of R-21 (the ledger now says so); `allocation.md` does not yet give REQ-LDC-112 to CameraManager, and the project's L2-21 and L5-9 are not yet corrected as R-31 says.

## Disagreement log

| Round | Key | Author position | Reviewer position | Status |
|---|---|---|---|---|
| gate-1 round 2 | — | — | — | none |

must fix: 0  could fix: 0  open disagreements: 0
