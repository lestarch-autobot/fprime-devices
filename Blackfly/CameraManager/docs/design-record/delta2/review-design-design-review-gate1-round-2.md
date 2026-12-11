review rounds: 3 (source: prompt) — gate-1 loop, round 2 — commit reviewed: lestarch-autobot/fprime-devices `delta2/CameraManager` @ ba7a6a27e87867863a9c52553bae6ef5ed4b5883, `Blackfly/CameraManager`; change since round 1 of this loop: `git diff 2b4408c ba7a6a2 -- Blackfly/CameraManager`; rulings and SSDD: lestarch-autobot/ldc-project `devel` @ f65568fa09213a3d8dcffb0839f034a9ccc4f1bc

# Design review — CameraManager, Delta 2 — design-review, gate-1 loop, round 2

Same reviewer and rules. Local only: nothing posted to GitHub, artifact not edited, C++ not reviewed. Read for this round: the diff in full (SDD 3.2, section 7 idle-off row, unit tests `StartStepResent`, `OpenWaitBounded`, `CameraLostWhileIdle`; ledger row R-21), `docs/design-record/delta2/close-gate1-round-1.md`, and the SDD text the new sentences rest on (3.2 reader paragraph, 3.4 `m_reader`, 3.7 `OPEN`, REQ-CamMgr-010, -020, -021, -040).

## Set-level checks re-run

| Check | Result |
|---|---|
| `fpp-check` of `Blackfly/CameraManager/*.fpp` against nasa/fprime 433db6e2 | no error; no model change in the diff |
| Rulings binding CameraManager (R-17, R-21, R-22, R-31; R-19, R-20 as context) | still applied; the diff touches none of the texts that carry them, except the ledger row R-21 (below) |
| Intent: twelve instances; unfitted slot; 10 Hz with durations kept; no vendor material | pass, unchanged |
| Scope (category 4) | pass: every change answers a round 1 finding of this loop; no requirement, port, command, event, channel or parameter is added; one unit test added |
| Regression (category 6) | pass: the hand-over text adds no wait to the component thread (the reader never holds the mutex during a transport or port call, 3.2), so the 1500 ms busy limit of 3.10 stands |
| Missed reuse (category 9) | pass: the hand-over uses the existing `m_reader` mutex and `Os::CountingSemaphore`; nothing new is built |

`design-needs-human-adjudication`: not raised.

## Findings

All keys closed in the first loop and in round 1 of this loop stay closed; none is reopened by the change.

| Key | Tag | Class | Site | Finding | Rewrite | Status |
|---|---|---|---|---|---|---|
| `design-under-scoped:ledger-R-21-closes-D2-1` | could-fix | design-under-scoped | `docs/ledger.md` section "Delta 2, project gate 1", row R-21 | Round 1 of this loop: the row said D2-1 closed while the sketch still has `queue size 10`. | Taken, my wording. | **closed, verified** in the diff: "closes D2-1 once the topology carries it (`sketch/Capture.fpp` still has `queue size 10` at f65568f)". |
| `design-under-scoped:sdd-3.2-reader-semaphore-late-give` | low-confidence | design-under-scoped | `docs/sdd.md` 3.2; `OpenWaitBounded` | Closed in round 1 of this loop; the text is changed again (architecture reviewer's finding). | — | closed, and the new text **verified** in my lens: the reader tests for a waiter, stores the result and gives under the `m_reader` mutex; after a timed-out wait the component thread, under the same mutex, either finds the result and takes the semaphore, or withdraws the wait. In both branches the count is zero afterwards, so the case I raised cannot occur in the window between the timeout and the giving-up either. The test's edge case states both allowed outcomes and the count. |
| `design-under-scoped:sdd-3.7-ARM-message-lost` | could-fix | design-under-scoped | `StartStepResent` | Closed in round 3 of the first loop. | — | closed; the test now also traces to REQ-CamMgr-018, which agrees with the "refused arming message" clause of that requirement. |
| `design-under-scoped:sdd-3.4-m_reader-row` | low-confidence | design-under-scoped | `docs/sdd.md` 3.4 variables table, row `m_reader` ("parked, reading, armed buffer, stop flag") | New (changed item). 3.2 now puts more under the `m_reader` mutex: the handed call, the mark that the component thread waits, the stored result, and the mark that the transport is the reader's to close. The 3.4 row, which lists what the record holds, does not have them. Low confidence: a list in a table, the behaviour is fully stated in 3.2. | Row `m_reader`: "parked, reading, armed buffer, stop flag; handed call, waiting mark, result of the call, transport to be closed by the reader (3.2)". |

Checked and found consistent, no finding:

- Section 7 idle-off row: `ControlFailed` when the transport was open, `CameraOpenFailed` when not. The transport stays open after a stop (3.7 `OPEN`: "open the transport, when it is not open"), so the first exchange of the next start fails as a control exchange (REQ-CamMgr-040); after a fault the transport is closed and the next start fails in the open (REQ-CamMgr-020). Both named events exist in the model.
- `CameraLostWhileIdle`: agrees with that row and with REQ-CamMgr-010 (no product), -021 (second start tries again), -040.

## Totals

Open before this round: 1 (could-fix), closed and verified 1, reopened 0.
Open after this round — must fix: 0   could fix: 0   low-confidence: 1 (new)   routed (`design-needs-human-adjudication`): 0   open disagreements: 0

## Verdict

Go from this reviewer: no open must-fix or could-fix, no disagreement, the binding rulings are applied and nothing contradicts them or the SSDD at f65568f. One low-confidence item on a table row. Still open and not for a reviewer to close: the open time of a fitted camera against `OPEN_WAIT_MAX_MS` (CM-3, L2-1), and the project-side items listed in round 1 of this loop (sketch queue size, REQ-LDC-112 allocation, SSDD red-flag wording).

## Disagreement log

| Round | Key | Author position | Reviewer position | Status |
|---|---|---|---|---|
| gate-1, 1 | `design-under-scoped:ledger-R-21-closes-D2-1` | taken (`close-gate1-round-1.md`) | verified | no disagreement |
