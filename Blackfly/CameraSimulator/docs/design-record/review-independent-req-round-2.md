# review-req-round-2 — CameraSimulator (campaign CamSim)

review rounds: 3 (source: prompt) — round 2 — reviewer: separate session (not inline), LOCAL ONLY
Artifact: lestarch-autobot/fprime-devices `campaign/CamSim` @ 06b434a, `Blackfly/CameraSimulator/docs/sdd.md`, `docs/ledger.md` (diff against 2c1a25a read in full).
Intent and rules as round 1. Scope of this round: each round-1 finding closed or not; must-fix items the fixes introduced.
Marks: [V] checked in a file or by arithmetic in this session; [I] inference.

## Round-1 findings
| Key | Round-1 tag | Author | Verified |
|---|---|---|---|
| req-set-inconsistent:REQ-CamSim-020+REQ-CamSim-021 | must fix | closed | closed [V]: 020 is full size, outside the stamp box; out-of-scope row added |
| req-not-verifiable:REQ-CamSim-015 | must fix | closed | closed [V]: observable and condition named (see new could-fix on the window) |
| req-set-gap:"stand-in for the cameras" | must fix | closed | closed [V]: 039, 040, Table 9; rates equal the system plan's (10.8 frames/s) |
| req-set-no-fault-coverage:socket/ack-backlog | must fix | closed | closed [V]: 041 |
| req-set-no-fault-coverage:startup/os-error | must fix | closed | closed [V]: 031, 025 |
| req-set-no-fault-coverage:control/length | must fix | closed | closed [V]: Table 3 rows agree with `truth/03b-gencp-malformed-01908168.txt` (length mismatch and reserved field answered SUCCESS); over-long is ledger P18, marked not measured |
| req-not-verifiable:REQ-CamSim-001 | could fix | closed | closed [V] |
| req-unclear:REQ-CamSim-023 | could fix | closed | closed [V] |
| req-set-inconsistent:REQ-CamSim-004+REQ-CamSim-022 | could fix | declined | stays could fix; no disagreement raised |
| req-set-out-of-scope:REQ-CamSim-033 | could fix | declined | stays could fix |
| req-unclear:Introduction/datasheet | could fix | declined | stays could fix |
| req-set-gap:"mirroring the existing hardware behavior" | could fix | closed | closed [V] |

## New rows REQ-CamSim-039 to 042 (RQ-1..RQ-4)
| ID | RQ-1 | RQ-2 | RQ-3 | RQ-4 |
|---|---|---|---|---|
| REQ-CamSim-039 | pass | pass | pass | pass |
| REQ-CamSim-040 | pass | pass | pass | pass |
| REQ-CamSim-041 | pass | pass ("unsent" is defined only by the design: see design record) | pass | pass |
| REQ-CamSim-042 | pass | pass | pass | pass |

## Findings introduced by the fixes
| Key | Tag | Class | Row | Finding | Rewrite |
|---|---|---|---|---|---|
| req-not-verifiable:REQ-CamSim-015/window | **could fix** | req-not-verifiable (crisp) | 015 | "over 10 s" was dropped: it is no longer said whether 2 percent holds for each interval or for the mean. | "…one period apart within 2 percent, as the mean over 10 s." |
| req-set-inconsistent:REQ-CamSim-023+Table 7 | **could fix** | req-set-inconsistent | 023, Table 7 | The stamp shows the block ID modulo 10^9; 023 says it equals the block ID. | "…the leader's block ID modulo 10^9…" |
| req-not-verifiable:REQ-CamSim-025 | **could fix** | req-not-verifiable (crisp) | 025 | "or exit nonzero" is met by a program that always exits nonzero. | "…shall write that image; if the file cannot be written it shall exit nonzero." |

REQ-CamSim-037 against the stamp box at the smallest stamped size is counted once, in the design record (`design-intent-mismatch:Image/slot-difference`).

## Totals
must fix: 0   could fix: 6   open disagreements: 0

## Disagreement log
| Round | Key | Author position | Reviewer position | Status |
|---|---|---|---|---|
