review rounds: 3 (source: prompt) — gate-1 loop, round 1 — commit reviewed: lestarch-autobot/fprime-devices `delta2/CameraManager` @ 2b4408c7a345566c7f1733302b9dc54e6ca33a24, `Blackfly/CameraManager`; diffs reviewed: (a) `git diff 9e3ca88 0b4367c`, (b) `git diff 0b4367c 2b4408c`; rulings and SSDD: lestarch-autobot/ldc-project `devel` @ f65568fa09213a3d8dcffb0839f034a9ccc4f1bc

# Design review — CameraManager, Delta 2 — design-review, gate-1 loop, round 1

Same reviewer and rules as the first loop. Local only: nothing posted to GitHub, artifact not edited, C++ not reviewed. Read for this round: both diffs in full; `docs/design-record/delta2/close-round-3.md`; `docs/ledger.md` section "Delta 2, project gate 1"; in ldc-project @ f65568f `docs/design-record/interface-rulings.md` section "Delta 2, component gate 1" (R-17 to R-37), the SSDD change since 3a9c0cc (shutdown, parked components, red flags, L2-17, L3-6), `docs/design-record/allocation.md` and `sketch/Capture.fpp`.

## Rulings binding CameraManager

| Ruling | What it asks of CameraManager | Where applied at 2b4408c | Result |
|---|---|---|---|
| R-17 | `MAX_SLOT` 11; a slot without a camera is idle and faults only itself | 3.5 `MAX_SLOT = 11`; REQ-CamMgr-050, -051; 3.11; model annotations name `MAX_SLOT` | applied (already in the design) |
| R-21 | queue of each camera manager 32, set by the project; 10 Hz tick | 3.5 (32 at 100 ms, `configure` asserts below it); 3.12 names R-21; `TickFloodWhileBusy`, `ConfigureAsserts` use 32 | applied |
| R-22 | at most 4 capture requests per 1500 ms from the coordinator, no further stop while one is unanswered; `captureIn` unchanged | 3.12 names R-22 and drops "not yet in an interface ruling"; section 7 row "More than four capture requests…"; model `captureIn` unchanged (no model diff) | applied |
| R-31 | no `NOT_FOUND`; `IMAGE_TIMEOUT` in ms; P1 to P4 accepted; L2-21 and L5-9 check `camera<n>.CameraOpenFailed` and `cameraCoordinator.SlotFaulted` | no `NOT_FOUND` in model or SDD; `IMAGE_TIMEOUT` a `U32` in ms; REQ-CamMgr-018, -052, -054, -055, -050, -051, -053 stand as proposed; plan notes of L2-21 and L5-9 cite R-31 | applied |
| R-19, R-20 (context) | shutdown does not end the process; critical components get `stopIn` | CameraManager is not a critical component (SSDD lists five; none is CameraManager) and has no `stopIn`; section 7: the "process exit ends that task" text is gone, new rows for the shutdown command and for a camera switched off while idle | consistent |
| R-18 (context) | no own copy of an `Ldc` type | the model uses `Blackfly` types only | consistent |

No text of the SDD, model, component plan or unit-test list at 2b4408c says the process ends at a shutdown, names `NOT_FOUND`, gives a queue other than 32 at 100 ms, or gives another slot limit (searched).

## Set-level checks re-run

| Check | Result |
|---|---|
| `fpp-check` of `Blackfly/CameraManager/*.fpp` against nasa/fprime 433db6e2 | no error; no model change in (a) or (b) |
| Intent: twelve instances; unfitted slot; 10 Hz with durations kept; no vendor material | pass, unchanged |
| Scope (category 4) | pass: (a) changes three texts asked for in round 3; (b) changes one paragraph of 3.12, three rows of section 7, three plan notes and the ledger; no requirement, port, command, event, channel or parameter is added |
| Regression (category 6) | pass: the stop-before-`ARM` branch is the stop of a capturing slot, as before the `ARM` step existed |
| Missed reuse (category 9) | pass, unchanged |

`design-needs-human-adjudication`: not raised.

## Findings

All ten keys closed in the first loop stay closed; none is touched by (a) or (b) except as listed.

| Key | Tag | Class | Site | Finding | Rewrite | Status |
|---|---|---|---|---|---|---|
| `design-under-scoped:sdd-3.2-reader-semaphore-late-give` | low-confidence | design-under-scoped | `docs/sdd.md` 3.2; `OpenWaitBounded` | Round 3: a late give of the semaphore would let the next handed call return at once. | Taken. | **closed, verified**: 3.2 now says the reader gives only for a call the component thread still waits for, and that the count is zero when the reader parks; `OpenWaitBounded` holds the third `open()` for 200 ms and requires no exchange before it returns, which fails on a late give. |
| `design-fprime-anti-pattern:captureIn-overflow-assert` | low-confidence | design-fprime-anti-pattern | `docs/sdd.md` 3.12 | Round 2 left one part unverifiable: the caller's limit was "reported to the project campaign". | — | **closed by ruling R-22**, verified in `interface-rulings.md` @ f65568f and cited in 3.12. |
| `design-behavioral-regression:sdd-3.5-queue-rule` | could-fix | design-behavioral-regression | `docs/sdd.md` 3.5, 3.12 | Closed in round 2. | — | closed; the value 32 is now ruling R-21. See the new finding on the ledger line. |
| `design-under-scoped:sdd-3.7-ARM-message-lost` | could-fix | design-under-scoped | `docs/sdd.md` 3.6 `captureIn` stop, REQ-CamMgr-018, `TicksBeforeArmNotCounted` | Closed in round 3; (a) changes text on the same item (not my finding's rewrite, verified here because no reviewer had). | — | closed, and the changed texts **verified**: the stop branch "while a start is running *and the slot is not `CAPTURING`*" sends a stop between the capturing report and `ARM` to the capturing branch (`CaptureStopped`), which agrees with 3.6 `startStep` ("a stop … before `ARM` ends the start, and the late `ARM` is ignored") and with the test; "refused arming message adding one period" in REQ-CamMgr-018 agrees with the resend at the next tick. |
| `design-under-scoped:ledger-R-21-closes-D2-1` | could-fix | design-under-scoped | `docs/ledger.md` section "Delta 2, project gate 1", row R-21 | New (diff b). The row says R-21 "closes D2-1". At f65568f `sketch/Capture.fpp` still gives every camera instance `queue size 10`; R-21 says the project sets 32 in the topology, which is not yet done. The R-31 row of the same table is qualified ("once done (not yet in … at f65568f)"); the R-21 row is not. It matters because `configure` now asserts on a queue under 32: a topology built with the sketch's value stops at startup on all twelve instances. Could-fix: the SDD itself is right and the ruling exists; only the record of what is closed is ahead of the project. | "R-21: queue size 32 set by the project: closes D2-1 once the topology carries it (`sketch/Capture.fpp` still has `queue size 10` at f65568f)." |

Observations for the project session (ldc-project @ f65568f; not findings on this artifact, not counted):

- `sketch/Capture.fpp`: `queue size 10` on `camera0` to `camera11`, against R-21 (32).
- `allocation.md`, CameraManager row: REQ-LDC-112 is not in the list, and the SSDD row of REQ-LDC-112 names "system" as element, against R-31; REQ-CamMgr-020, -050 and -055 trace to it. The author's ledger says the same.
- SSDD red flag "Camera managers at 10 Hz" still reads "CameraManager counts its timeouts and start steps in ticks"; in the design only the image timeout is counted in ticks (3.12, REQ-CamMgr-054).

## Totals

Open before this round: 1 (low-confidence), closed and verified 1, reopened 0.
Open after this round — must fix: 0   could fix: 1 (new)   low-confidence: 0   routed (`design-needs-human-adjudication`): 0   open disagreements: 0
Rulings binding CameraManager: 4 of 4 applied (R-17, R-21, R-22, R-31); R-19 and R-20 not contradicted.

## Verdict

Go from this reviewer: no open must-fix, no disagreement, every binding ruling applied and nothing in the SDD, model, plan or unit-test list contradicts the rulings or the SSDD at f65568f. One could-fix on a ledger line. Still open and not for a reviewer to close: the open time of a fitted camera against `OPEN_WAIT_MAX_MS` (CM-3, L2-1), and the three project-side items above.

## Disagreement log

| Round | Key | Author position | Reviewer position | Status |
|---|---|---|---|---|
| first loop, 3 | `design-under-scoped:sdd-3.2-reader-semaphore-late-give` | reviewer's sentence taken (`close-round-3.md`) | verified | no disagreement |

`jpl:DR-4.4.6.4:CameraOpenFailed` (design-principles reviewer) is decided by ruling R-31 and is not judged here.
