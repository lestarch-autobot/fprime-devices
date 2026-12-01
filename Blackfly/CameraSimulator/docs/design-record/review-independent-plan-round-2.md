# review-plan-round-2 (test design, system-test-review Mode A) — CameraSimulator (campaign CamSim)

review rounds: 3 (source: prompt) — round 2 — reviewer: separate session (not inline), LOCAL ONLY
Artifact: lestarch-autobot/fprime-devices `campaign/CamSim` @ 06b434a, `Blackfly/CameraSimulator/docs/sdd.md`, `docs/ledger.md` (diff against 2c1a25a read in full).
Intent and rules as round 1. Scope of this round: each round-1 finding closed or not; must-fix items the fixes introduced.
Marks: [V] checked in a file or by arithmetic in this session; [I] inference.

## Round-1 findings
| Key | Round-1 tag | Author | Verified |
|---|---|---|---|
| plan-by-construction:ProcessFrameRate | must fix | closed | closed [V]: client clock, rates named, overflow 0 |
| plan-wrong-fail:WireComparison/frame-after-stop | must fix | closed | closed [V]: `LEADER` line, rule matches REQ-016 |
| plan-gap:throughput | must fix | closed | closed [V]: ProcessFiveHz, ProcessNineInstances on four hardware threads |
| plan-gap:in-flight-frame | must fix | closed | closed [V]: StopMidFrameRestart exists; its pass rule is a new finding below |
| plan-deployment:test/int | must fix | closed | closed [V]: `Ldc` deployment; `camera0`–`camera9`, `cameraCoordinator`, `SET_ENABLE_MASK`, `START_CAPTURE`, `STOP_CAPTURE`, `DUMP_CONTROL_TRACE` exist in the models @ d73d731; socket selection per slot at startup is REQ-LDC-002 |
| plan-constants:sizes | must fix | closed | closed [V]: three Test sizes; reference pictures looked at before checksums are stored |
| plan-unverified:WireComparison/trace-absent | could fix | closed | closed [V] |
| plan-gap:REQ-CamSim-001/all-parameters | could fix | closed | closed [V] (values: new could-fix) |
| plan-gap:ImageContent/slot-0 | could fix | closed | closed [V] |
| plan-gap:ProcessSlowClient/nine | could fix | closed | closed [V] |
| plan-constants:ProcessLogFailure | could fix | closed | closed [V] |
| plan-no-fault-menu:test/int | could fix (low-confidence) | declined (P19) | stays could fix; for the gate |

## Findings introduced by the fixes
| Key | Tag | Class | Site | Finding | Rewrite |
|---|---|---|---|---|---|
| plan-wrong-fail:AckBacklog | **must fix** | fails while the UUT is right | AckBacklog (REQ-041) | "Five commands sent with nothing read": with no stream data in the way, each acknowledgement (at most 1024 bytes) is written at once into the 2 MiB send buffer, so none is unsent and a correct simulator does not close the connection. The test fails, or passes only on a simulator that counts unread instead of unsent. | "Start acquisition at full size and read nothing until the simulator's stream write blocks (no further `LEADER` line for 2 periods). Send four read commands: connection open. Send a fifth: the connection closes and the log has `CLIENT BACKLOG`." |
| plan-wrong-fail:StopMidFrameRestart/block-id | **must fix** | fails while the UUT is right | StopMidFrameRestart (REQ-042) | "then start: … a leader with block ID 0". The design says the block ID continues over stop and start while the stream stays enabled and restarts only when the stream is enabled again. The row does not disable and enable the stream, so a simulator that follows the design sends a block ID above 0. | "…send RESET, read nothing, clear and set the stream enable bit, write `AcquisitionStart`: the first stream record after its success acknowledgement is a leader with block ID 0, and no record of the old frame follows." (or assert "a leader", without the number) |
| plan-constants:AllParameters | **could fix** | constants not named | AllParameters | "a value off its default that the register limits allow" names no values. | List parameter and value in a table, or name the rule (default plus one increment). |
| plan-constants:ProcessFrameRate/duration | **could fix** | constants not named | ProcessFrameRate | Duration and mean-or-each are no longer stated; "the highest rate" has no number. | "for 10 s; mean interval within 2 percent; highest = the `AcquisitionFrameRate` maximum read back at full-size BayerRG8." |
| plan-environment:ProcessNineInstances/1.9GHz | **could fix** | condition not established | ProcessFiveHz, ProcessNineInstances | Table 9 says 1.9 GHz; the tests pin to four hardware threads but do not say how the frequency is held or recorded. On a faster host a pass does not show 039/040. | "The test records the processor frequency limit; above 1.9 GHz the result is reported as not for record." |

MascotPresent at 800 by 256 follows the design record's open finding and is not counted again here.

## Totals
must fix: 2   could fix: 4   open disagreements: 0

## Disagreement log
| Round | Key | Author position | Reviewer position | Status |
|---|---|---|---|---|
