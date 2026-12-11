review rounds: 3 (source: prompt) — round 2 — commit reviewed: lestarch-autobot/fprime-devices `delta2/CameraManager` @ ae161a6661c44ba4259803ca2394243fb1e79917, `Blackfly/CameraManager` (`CameraManager.fpp`, `CameraManagerTypes.fpp`, `docs/sdd.md` design sections); change since round 1: `git diff 8468c427 ae161a6 -- Blackfly/CameraManager`

# Design review — CameraManager, Delta 2 — design-review, round 2

Same reviewer, rules and intent input as round 1. Local only: nothing posted to GitHub, artifact not edited, C++ not reviewed. Read for this round: the diff, the whole of `docs/sdd.md` sections 2, 3.2 to 3.12, 7, 8, 9 at ae161a6, and `docs/design-record/delta2/close-round-1.md`.

Set-level checks re-run on the whole artifact:

| Check | Result |
|---|---|
| `fpp-check` of `Blackfly/CameraManager/*.fpp` against nasa/fprime 433db6e2 | no error; the model change is annotations only (verified in the diff) |
| Intent: twelve instances | pass (REQ-CamMgr-051, `MAX_SLOT` 11, 3.10 memory) |
| Intent: unfitted slot must not fail the deployment | pass: `configure` makes no camera call (3.5, 3.11); the failed open is now limited to `OPEN_WAIT_MAX_MS` (3.2, REQ-CamMgr-055) |
| Intent: 10 Hz tick, timeouts and start steps keep their durations | pass: REQ-CamMgr-018, -052, -054; 3.6, 3.7 `ARM`, 3.12 |
| Intent: no vendor XML, guide or SDK material | pass: none in the diff |
| Scope (category 4) | pass: REQ-CamMgr-054, -055, the `ARM` step and the reader-made open each answer a round 1 finding; no port, command, event, channel or parameter is added |
| Missed reuse (category 9) | pass: the queue check uses `Os::Queue::getDepth()` of the pinned F Prime; nothing new is built where a framework part exists |

`design-needs-human-adjudication`: not raised. The requirement changes (REQ-CamMgr-018, -052, -054, -055; proposals P1 to P3 of the close) are for the approver at the gate and are listed there by the author.

## Findings

| Key | Tag | Class | Site | Finding | Rewrite | Status |
|---|---|---|---|---|---|---|
| `design-intent-mismatch:sdd-3.12-image-timeout-interval` | must-fix | design-intent-mismatch | `docs/sdd.md` 3.6 `schedIn`, 3.12 row "Image timeout", REQ-CamMgr-018, `ImageTimeoutAtTickPeriods` | Round 1: the fault could come up to one period before `IMAGE_TIMEOUT`. | Rewrite (a) taken. | **closed, verified**: 3.6 faults when the count is above N; with the first tick δ after the image, 0 < δ ≤ period, the fault is at N × period + δ, so never before `IMAGE_TIMEOUT` and at most two periods after (one when it is a whole number of periods); 3.12, REQ-CamMgr-018 and the test ticks (51/50, 6/5, 52/51) agree with each other. |
| `design-intent-mismatch:sdd-3.11-failed-usb-open` | must-fix | design-intent-mismatch | `docs/sdd.md` 3.2, 3.7 `OPEN` and `RESET`, 3.10, 3.11, 3.12, section 7, REQ-CamMgr-055, `OpenWaitBounded`, CM-3 | Round 1: the 1500 ms the queue rule rests on was not a limit for the USB open. | Rewrite (a) taken, with the pass bound of (b) in CM-3. | **closed, verified**: the open and the clear-halt are made by the reader task and awaited at most 1000 ms; every term of the busy time in 3.10 is now a limit of the component (open slice 1000 ms; `RESET` 350 ms + 1000 ms; others 1350 and 1400 ms), all at or under 1500 ms; CM-3 has a pass limit; a call that never returns has an owner line in section 7. |
| `design-fprime-anti-pattern:captureIn-overflow-assert` | low-confidence | design-fprime-anti-pattern | `docs/sdd.md` 3.12, section 7 row "More than four capture requests…" | Round 1: the caller's rate was an assumption. | First rewrite taken. | **closed, verified** in this artifact: 3.12 states it as a limit on the caller with the number and section 7 names the owner. The interface ruling itself is outside this artifact; the SDD says it is reported to the project campaign, which I cannot verify from here. |
| `design-behavioral-regression:sdd-3.12-ticks-queued-at-start` | could-fix | design-behavioral-regression | `docs/sdd.md` 3.6 `startStep`, 3.7 `ARM`, 3.12, `TicksBeforeArmNotCounted` | Round 1: ticks queued in the last start slice counted toward the timeout. | Second rewrite taken (`ARM` step). | **closed, verified**: the `ARM` message is sent after the capturing report and is behind the queued ticks; counting starts there. See the new finding on the `ARM` message below. |
| `design-behavioral-regression:sdd-3.5-queue-rule` | could-fix | design-behavioral-regression | `docs/sdd.md` 3.5, section 7, `ConfigureAsserts` | Round 1: the change from 10 to 19 at 1000 ms was not explained or checked. | Both rewrites taken. | **closed, verified**: 3.5 states what changed and `configure` asserts the depth; `Os::Queue::getDepth()` exists at the pin and the queue is created by `init` before `configure`. |
| `design-margin-erosion:sdd-3.10-tick-load` | could-fix | design-margin-erosion | `docs/sdd.md` 3.10 row "Tick load at 100 ms" | Round 1: no figure for the load at 10 Hz. | First rewrite taken. | **closed, verified**: 60 writes per second per slot and 720 for twelve, marked as an estimate, with where it is measured. The six channels named are those of the model that change during capture. |
| `design-fprime-anti-pattern:model-comments-deployment-values` | could-fix | design-fprime-anti-pattern | `CameraManager.fpp`, `CameraManagerTypes.fpp` annotations | Round 1: annotations carried one deployment's values. | Taken. | **closed, verified** in the diff: five annotations changed, no "0 to 11" or "100 ms" remains in the model. |
| `design-fprime-anti-pattern:configure-tickPeriodMs` | low-confidence | design-fprime-anti-pattern | `docs/sdd.md` 3.5, section 7, L5-2 | Round 1: a wrong period was silent. | Second rewrite taken. | **closed, verified**: 3.5 requires one constant; L5-2 judges the fault time 5.0 to 5.3 s after the start, which a factor-ten error fails. |
| `design-under-scoped:sdd-3.7-ARM-message-lost` | could-fix | design-under-scoped | `docs/sdd.md` 3.3 (line "a `startStep` message that meets a full queue…"), 3.4 variables table (`m_ticksSinceImage`), 3.6 `schedIn` first sentence, 3.7 `ARM` | New in round 2 (changed item). The `ARM` step is a `startStep` message, whose overflow behaviour is `hook`. The resend rule of 3.6 is "while a start is running and no `startStep` message is waiting"; the SDD does not say whether a start is still "running" after the capturing report. If it is not, an `ARM` message that meets a full queue is never sent again and the image timeout stays unarmed for the whole sequence, with no event. Also the variables table has no armed flag and still describes `m_ticksSinceImage` as "ticks since capture start". Could-fix, not must-fix: with the caller limit of 3.12 at most about 22 messages can wait at that moment against a queue of 32, so I found no way to reach it. [Inference: the count of 22.] | In 3.6 `schedIn`: "While a start is running, or the slot is capturing and not armed, and no `startStep` message is waiting, it sends one." Add the armed flag to the 3.4 table and correct the `m_ticksSinceImage` row ("since the `ARM` step or the last frame"). Add to `TicksBeforeArmNotCounted`: an `ARM` message refused by a full queue is sent by the next tick. |
| `design-margin-erosion:sdd-3.2-OPEN_WAIT_MAX_MS` | could-fix | design-margin-erosion | `docs/sdd.md` 3.2, 3.5 `OPEN_WAIT_MAX_MS`, 3.10, CM-3 | New in round 2 (changed item). The 1000 ms limit also applies to the open of a *fitted* camera, which until now had no limit and so could not fail by time. The open lists the devices and reads the serial string of each `1e10:4000` device until it finds its own, then makes three claims; at a capture start twelve instances do this at the same time on the same bus. 3.10 gives no measured or estimated open time against the 1000 ms, and CM-3's pass limit is for the failed open on the bench, with the bench's cameras. A fitted slot whose open takes longer is faulted with `TIMEOUT` at every start. No threshold is shown as passed, hence could-fix. | Add to 3.10 the open time measured on the bench camera (per device read) and the figure this gives for twelve devices, with the margin to 1000 ms; add to CM-3 that the successful open of the fitted camera is recorded with every bench camera on the bus and passes under a stated share of `OPEN_WAIT_MAX_MS`; state that twelve concurrent opens are shown by the system plan (L2-1) and not by CM-3. |

## Totals

Round 1 findings: 8, of which closed and verified 8, reopened 0, in disagreement 0.
Open after round 2 — must fix: 0   could fix: 2 (new)   low-confidence: 0   routed (`design-needs-human-adjudication`): 0   open disagreements: 0

## Verdict

Go from this reviewer for the design gate: no open must-fix. Two new could-fix on the items changed in round 1 (`ARM` message, `OPEN_WAIT_MAX_MS` margin); neither blocks. The approver has to rule on the author's proposals P1 to P3, which change requirements.

## Disagreement log

| Round | Key | Author position | Reviewer position | Status |
|---|---|---|---|---|
| 1 | (all eight keys of this reviewer) | fixed, per `close-round-1.md` | change verified in the artifact | no disagreement |

The two disagreements in the author's log (`jpl:DR-4.4.6.4:CameraOpenFailed`, `L21-LOAD`) belong to other reviewers and are not judged here.
