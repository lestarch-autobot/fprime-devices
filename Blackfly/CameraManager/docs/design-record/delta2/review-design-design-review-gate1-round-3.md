review rounds: 3 (source: prompt) — gate-1 loop, round 3 (last) — commit reviewed: lestarch-autobot/fprime-devices `delta2/CameraManager` @ 6144a159c0e5fc0e577866333feb9ca1b276a092, `Blackfly/CameraManager`; change since round 2 of this loop: `git diff ba7a6a2 6144a15 -- Blackfly/CameraManager`; rulings and SSDD: lestarch-autobot/ldc-project `devel` @ f65568fa09213a3d8dcffb0839f034a9ccc4f1bc

# Design review — CameraManager, Delta 2 — design-review, gate-1 loop, round 3

Same reviewer and rules. Local only: nothing posted to GitHub, artifact not edited, C++ not reviewed. Read for this round: the diff in full (REQ-CamMgr-055, 3.4 row `m_reader`, unit test `OpenWaitBounded`, ledger), `docs/design-record/delta2/close-gate1-round-2.md`, and every place of the SDD and plan that names REQ-CamMgr-055 (3.2, 3.11, section 8, CM-3, plan waiver).

## Set-level checks re-run

| Check | Result |
|---|---|
| `fpp-check` of `Blackfly/CameraManager/*.fpp` against nasa/fprime 433db6e2 | no error; no model change in the diff |
| Rulings binding CameraManager (R-17, R-21, R-22, R-31; R-19, R-20 as context) | still applied; the diff touches none of the texts that carry them. R-31 accepted proposals P1 to P4, of which REQ-CamMgr-055 is one: the rewording narrows the edge (a result that arrives as the wait ends) and does not change what was accepted (a limit of `OPEN_WAIT_MAX_MS`, fault with `WARNING_HI`) |
| Intent: twelve instances; unfitted slot; 10 Hz with durations kept; no vendor material | pass, unchanged |
| Scope (category 4) | pass: three texts changed, each for a round 2 finding of this loop; no requirement, port, command, event, channel or parameter added |
| Regression (category 6) | pass: no behaviour changed; the requirement now says what 3.2 already did |
| Missed reuse (category 9) | pass, unchanged |

`design-needs-human-adjudication`: not raised.

## Findings

All keys closed earlier stay closed; none is reopened by the change.

| Key | Tag | Class | Site | Finding | Rewrite | Status |
|---|---|---|---|---|---|---|
| `design-under-scoped:sdd-3.4-m_reader-row` | low-confidence | design-under-scoped | `docs/sdd.md` 3.4 variables table, row `m_reader` | Round 2 of this loop: the row did not list what 3.2 now puts under the mutex. | Taken, my wording. | **closed, verified** in the diff: "…; handed call, waiting mark, result of the call, transport to be closed by the reader (3.2)". |
| `design-under-scoped:sdd-3.2-reader-semaphore-late-give` | low-confidence | design-under-scoped | REQ-CamMgr-055; `OpenWaitBounded` | Closed in round 1 of this loop; texts on the same item changed again (findings of the requirements and system-test reviewers). | — | closed, and the changed texts **verified** in my lens: REQ-CamMgr-055 ("result the component has not received when its wait … ends") agrees with both branches of 3.2 (result found under the mutex: the start goes on; not found: fault). `OpenWaitBounded` now judges the edge case by a following start that must wait for its own `open()`, which is the observable effect of a left-over count, in both orders at the mutex. |

No new finding. Checked: the other places that cite REQ-CamMgr-055 (3.2, 3.11 row "Capture start request", CM-3, the plan's waiver row) do not restate the old wording and need no change.

## Totals

Open before this round: 1 (low-confidence), closed and verified 1, reopened 0.
Open after this round — must fix: 0   could fix: 0   low-confidence: 0   routed (`design-needs-human-adjudication`): 0   open disagreements: 0
Over the gate-1 loop: 2 new findings of this reviewer (1 could-fix, 1 low-confidence) and 1 carried from the first loop (low-confidence); all 3 closed and verified. Over both loops: 13 findings, 13 closed.

## Verdict

Go from this reviewer: no open finding, no disagreement; every ruling binding CameraManager is applied and nothing in the SDD, model, plan or unit-test list contradicts the rulings or the SSDD at f65568f. Still open and not for a reviewer to close: the open time of a fitted camera against `OPEN_WAIT_MAX_MS` (CM-3, L2-1), and on the project side at f65568f `sketch/Capture.fpp` `queue size 10` against R-21, REQ-LDC-112 not yet allocated to CameraManager (R-31), and the SSDD red-flag wording "timeouts and start steps in ticks".

## Disagreement log

| Round | Key | Author position | Reviewer position | Status |
|---|---|---|---|---|
| gate-1, 2 | `design-under-scoped:sdd-3.4-m_reader-row` | taken (`close-gate1-round-2.md`) | verified | no disagreement |
