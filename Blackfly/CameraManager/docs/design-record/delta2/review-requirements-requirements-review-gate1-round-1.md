review rounds: 3 (source: prompt) — gate-1 loop, round 1 — artifact lestarch-autobot/fprime-devices `delta2/CameraManager` @ 2b4408c7a345566c7f1733302b9dc54e6ca33a24, `Blackfly/CameraManager/docs/sdd.md` section 2 "Requirements" (REQ-CamMgr-001 to -055)

# Requirements review, CameraManager Delta 2, gate-1 loop, round 1

- Reviewer: `requirements-review.agent.md` and `fprime-requirements-review` skill of lestarch-autobot/fprime `system-campaign-skills` @ 90bc32288f9c74bd11fd44349d9f40eb469e23ef. Same session as rounds 1 to 3.
- Diffs reviewed under `Blackfly/CameraManager`: (a) `git diff 9e3ca88 0b4367c`, with `docs/design-record/delta2/close-round-3.md`; (b) `git diff 0b4367c 2b4408c`.
- Project context: lestarch-autobot/ldc-project `devel` @ f65568f: `docs/design-record/interface-rulings.md` section "Delta 2, component gate 1" (R-17 to R-37), `docs/ssdd.md`, `docs/ask.md` (item 10 added), `docs/design-record/allocation.md`, `sketch/Capture.fpp`.
- In the requirements table one row changed since round 3: REQ-CamMgr-018 (diff a). Diff (b) changes no row. Neither diff changes the FPP model. RQ-1..4 re-run on 018; RS-1..4 re-run on all 55 rows, with SDD 3.2, 3.6, 3.12, section 7, the unit-test list and the plan read to check what the rows claim.
- C++ not read. Nothing was posted to GitHub. The artifact was not edited.

## Per-requirement (changed row)

| ID | RQ-1 | RQ-2 | RQ-3 | RQ-4 |
|---|---|---|---|---|
| REQ-CamMgr-018 (changed) | pass | pass | pass | pass; see req-weak-verification:REQ-CamMgr-018-arm-resend-trace (low-confidence) |

The other two texts of diff (a), as far as they touch the table:

- Semaphore late-give rule (3.2, `OpenWaitBounded`): design detail under REQ-CamMgr-055 and -021; the test now shows that a start after a timed-out open waits for its own open. No row changes; consistent with 055 and 021.
- Stop before `ARM` (3.6, `TicksBeforeArmNotCounted`): the slot is `CAPTURING` after its capturing report, so the stop is that of REQ-CamMgr-043 (`CaptureStopped`), not of 048 (`CaptureStartAbandoned`). 3.6 now says "while a start is running and the slot is not `CAPTURING`" for the 048 branch. Rows 043 and 048 and the text agree.

## Rulings binding CameraManager

| Ruling | Applied at 2b4408c | Contradiction found |
|---|---|---|
| R-17 (`MAX_SLOT` 11; a slot without a camera is idle until enabled and faults only itself) | REQ-CamMgr-051 (0 to 11), 050 (idle, no event), 020 and 055 (faults at capture start), 3.5, 3.11 | none |
| R-21 (queue 32 per camera manager, 10 Hz tick) | REQ-CamMgr-053 with 3.5 (32 at 100 ms, asserted by `configure`), 3.12 names R-21 | none in the artifact; see "For the approver" for the project sketch |
| R-22 (at most 4 capture requests per 1500 ms, no further stop while one is unanswered; `captureIn` unchanged) | 3.12 names R-22; section 7 owner row; model unchanged | none |
| R-31 (no `NOT_FOUND`; `IMAGE_TIMEOUT` in ms; L2-21 and L5-9 judge `camera<n>.CameraOpenFailed` and `cameraCoordinator.SlotFaulted`; REQ-LDC-112 allocated to CameraManager) | no `NOT_FOUND` in SDD, model or plan; 018 and the parameter in ms; plan rationales of L2-21, L5-9 and note 5 name R-31; 020, 050, 055 trace to REQ-LDC-112 | none |
| R-19, R-20 (context: no process exit; `stopIn` of the critical components) | section 7: the shutdown command does not reach `stopReader`, the instance is idle and runs on; CameraManager has no `stopIn` (model checked for the port name only) | none |

SSDD at f65568f: every REQ-LDC id in the trace column exists in its table. REQ-LDC-096 (reworded: process running on) is not allocated to CameraManager; its part is the stop of REQ-CamMgr-043 through the coordinator. No text in the SDD, plan or unit-test list speaks of a process exit or exit status any more.

## Request trace (RS-1)

All 16 elements of rounds 1 to 3 covered as before. Added by `docs/ask.md` item 10 at f65568f:

| Request element (quoted) | REQ-IDs | Covered? |
|---|---|---|
| 17 "park components and toggle power to cameras and close files within 10S. Don't kill FSW" | CameraManager's part: 013, 043 (stop through the coordinator); no row ends the process; section 7 owner rows | pass |
| 18 "Stop stops active capture no name." | 013, 043 (the request carries no name) | pass |

## Fault scenarios (RS-2)

Rows of round 3 unchanged, all pass or waived with an owner. Added by the rulings:

| Interface / input / resource | Scenario | REQ-ID or owner | Covered? |
|---|---|---|---|
| Capture request | start request after the system's shutdown | owner: the coordinator (REQ-LDC-144; section 7) | pass (waived) |
| Camera | switched off while the slot is idle | 010, 020, 021; section 7 row | pass |
| Camera | switched off while capturing (real switch; the coordinator stops first) | 019 | pass |
| Capture request | more than four requests in 1500 ms, second stop while one is unanswered | owner: the coordinator, now by R-22 | pass (waived) |
| Component queue | arming message refused by a full queue | 018 | pass |

## Consistency (RS-3)

- IDs unique, 001 to 055, no gaps.
- 018 against 3.6 (`ARM` message refused by a full queue is sent again by the next tick) and 044: consistent.
- 043 and 048 against the stop-before-`ARM` branch: consistent (above).
- 053 against R-21: same number, 32.
- No other pair changed.

## Scope (RS-4)

- No row names the bench, a host or a product. The shutdown is the system's and the coordinator's; no row takes it into the component.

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
| req-unclear:IMAGE_TIMEOUT-unit | low-confidence | req-contains-design | REQ-CamMgr-018, `IMAGE_TIMEOUT` | closed by ruling R-31 | "`IMAGE_TIMEOUT` stays in milliseconds." The row and the parameter are in ms. | — |
| req-unclear:REQ-CamMgr-018-arm-resend | low-confidence | req-unclear | REQ-CamMgr-018 | closed (verified gate-1 round 1) | Row now ends "each discarded scheduler tick (REQ-CamMgr-044) or refused arming message adding one period"; agrees with 3.6. | — |
| req-weak-verification:REQ-CamMgr-018-arm-resend-trace | low-confidence | req-weak-verification | REQ-CamMgr-018, unit test `StartStepResent` (new) | open | The one test of the new clause is `StartStepResent` ("the same for the `ARM` message: with no frame the slot then faults at tick N + 1 after the `ARM` step"); it traces to REQ-CamMgr-046 only, so the clause of 018 has no test traced to it. Low-confidence: the test exists and the method is right; only the trace is missing. | Trace `StartStepResent` to "REQ-CamMgr-046, REQ-CamMgr-018". |

## Totals

must fix: 0   could fix: 0   low-confidence: 1   open disagreements: 0

Open findings carried in: 2. Closed: 2 (one verified, one by ruling R-31). New: 1 (low-confidence).

## Verdict

Review-passing. Every ruling binding CameraManager (R-17, R-21, R-22, R-31) is applied, and nothing in the requirements table, the SDD text read, the model, the plan or the unit-test list contradicts the rulings or the SSDD at f65568f.

For the approver, two items on the project side (not findings on this artifact; the author's ledger states the second):

- `sketch/Capture.fpp` at f65568f still gives `camera0` to `camera11` `queue size 10`; R-21 says 32 (the coordinator's 48 is in). The ledger's "closes D2-1" holds once the topology carries 32; `configure` asserts otherwise.
- `allocation.md` at f65568f does not yet give REQ-LDC-112 to CameraManager, and the project's L2-21 and L5-9 are not yet corrected, as R-31 says they will be.

## Disagreement log

| Round | Key | Author position | Reviewer position | Status |
|---|---|---|---|---|
| gate-1 round 1 | — | — | — | none |

must fix: 0  could fix: 0  open disagreements: 0
