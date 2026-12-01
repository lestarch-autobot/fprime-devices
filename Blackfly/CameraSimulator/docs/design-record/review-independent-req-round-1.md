# review-req-round-1 — CameraSimulator (campaign CamSim)

review rounds: 3 (source: prompt) — round 1 — reviewer: separate session (not inline), LOCAL ONLY
Artifact: lestarch-autobot/fprime-devices `blackfly-design` @ 2c1a25a, `Blackfly/CameraSimulator/docs/sdd.md` (+ `docs/ledger.md`). No FPP model (test-support executable).
Intent: ldc-project `devel` @ d73d731 `docs/ask.md`, `docs/ssdd.md`. Rules: lestarch-autobot/fprime `system-campaign-skills` @ 5b5e110.
Marks: [V] checked in a file or by arithmetic in this session; [I] inference.

Request elements were listed from `ask.md` and the SSDD before the requirements table was read. The SSDD allocates no REQ-LDC row to CameraSimulator [V]; its `### Fault detection and response` assigns it no fault [V]; `## Red flags` says its requirements live in its own SDD (human ruling, not a finding).

## Per-requirement
| ID | RQ-1 | RQ-2 | RQ-3 | RQ-4 |
|---|---|---|---|---|
| REQ-CamSim-001 | fail → req-not-verifiable:REQ-CamSim-001 | pass | pass | pass |
| REQ-CamSim-002 | pass | pass | pass | pass |
| REQ-CamSim-003 | pass | pass | pass | pass |
| REQ-CamSim-004 | pass | fail → req-set-inconsistent:REQ-CamSim-004+REQ-CamSim-022 | pass | pass |
| REQ-CamSim-005 | pass | pass | pass | pass |
| REQ-CamSim-006 | pass | pass | pass | pass |
| REQ-CamSim-007 | pass | pass | pass | pass |
| REQ-CamSim-008 | pass | pass | pass | pass |
| REQ-CamSim-009 | pass | pass | pass | pass |
| REQ-CamSim-010 | pass | pass | pass | pass |
| REQ-CamSim-011 | pass | pass | pass | pass |
| REQ-CamSim-012 | pass | pass | pass | pass |
| REQ-CamSim-013 | pass | pass | pass | pass |
| REQ-CamSim-014 | pass | pass | pass | pass |
| REQ-CamSim-015 | fail → req-not-verifiable:REQ-CamSim-015 | pass | pass | pass |
| REQ-CamSim-016 | pass | pass | pass | pass |
| REQ-CamSim-017 | pass | pass | pass | pass |
| REQ-CamSim-018 | pass | pass | pass | pass |
| REQ-CamSim-019 | pass | pass | pass | pass |
| REQ-CamSim-020 | fail → req-set-inconsistent:REQ-CamSim-020+REQ-CamSim-021 | pass | pass | pass |
| REQ-CamSim-021 | pass | pass | pass | pass |
| REQ-CamSim-022 | pass | pass | pass | pass |
| REQ-CamSim-023 | pass | fail → req-unclear:REQ-CamSim-023 | pass | pass |
| REQ-CamSim-024 | pass | pass | pass | pass |
| REQ-CamSim-025 | pass | pass | pass | pass |
| REQ-CamSim-026 | pass | pass | pass | pass |
| REQ-CamSim-027 | pass | pass | pass | pass |
| REQ-CamSim-028 | pass | pass | pass | pass |
| REQ-CamSim-029 | pass | pass | pass | pass |
| REQ-CamSim-030 | pass | pass | pass | pass |
| REQ-CamSim-031 | pass | pass | pass | pass |
| REQ-CamSim-032 | pass | pass | pass | pass |
| REQ-CamSim-033 | pass | pass | pass | pass (see req-set-out-of-scope:REQ-CamSim-033) |
| REQ-CamSim-034 | pass | pass | pass | pass |
| REQ-CamSim-035 | pass | pass | pass | pass |
| REQ-CamSim-036 | pass | pass | pass | pass |
| REQ-CamSim-037 | pass | pass | pass | pass |
| REQ-CamSim-038 | pass | pass | pass | pass |

## Request trace (RS-1)
| Request element (quoted) | REQ-IDs | Covered? |
|---|---|---|
| "build a simulator of the camera based on the specs provided but mirroring the existing hardware behavior as truth" | 002, 007–012, 017, 018 | pass |
| "a stand-in for the cameras in all commands possible" | 001, 005, 006, 013–016, 034–036 | fail → req-set-gap:"stand-in for the cameras" |
| "attach underneath the manager" / "the same manager runs with the USB3 backend or the simulated backed" | 001, 028–030 | pass |
| "simulator interface should be the same commands seen over the USB3 wire" | 005, 006, 013, 014 | pass |
| "produce a unique image for each simulator instance" | 003, 019, 020, 037 | fail → req-set-inconsistent:REQ-CamSim-020+REQ-CamSim-021 |
| "Be whimsical but identifiable with the image" | 037 | pass |
| "the image contains an index and time stamp in the image frame so that it can be visually coordinated" | 004, 021–023 | pass |
| "capture imagery at different rates" / "independently configured imaging rates" (as it reaches the stand-in) | 015 | fail → req-not-verifiable:REQ-CamSim-015 |
| SSDD Elements: "serves the USB3 Vision bytes on a local socket; not part of the topology" | 001, 028–032, 038 | pass |

## Fault scenarios (RS-2)
| Interface / input / resource | Scenario | REQ-ID or waiver | Covered? |
|---|---|---|---|
| control command | out-of-range, wrong state, bad address, read-only | 008, 009 (Table 3) | pass |
| control command | wrong prefix, unknown ID, flag clear | 010 | pass |
| control command | length field disagrees with the record, command or requested read longer than 1024 bytes | none | fail → req-set-no-fault-coverage:control/length |
| control command | arrives while a pending command runs | 008 (BUSY) | pass |
| socket record | bad header, cut short | 030 | pass |
| socket client | disconnect, reconnect | 028 | pass |
| socket client | second client | 029 | pass |
| socket client | does not read the stream | 018; "Client that never reads" row | pass (waived) |
| socket client | does not read while it keeps sending commands (acknowledgements cannot be written) | none; the waiver names frames only | fail → req-set-no-fault-coverage:socket/ack-backlog |
| stream | payload longer than programmed transfers | 017 | pass |
| stream | stop, reset during acquisition | 016, 034 | pass |
| trigger | source that never fires | 036 | pass |
| startup arguments, socket path | invalid, unusable, stale file, same slot twice | 031, 038, out-of-scope row | pass |
| startup resources | memory cannot be taken; `--genicam-zip` unreadable; `--render` file cannot be written | none | fail → req-set-no-fault-coverage:startup/os-error |
| log file | write fails | 027 | pass |
| signal | SIGTERM | 032 | pass |
| camera faults | camera that does not start or stream | out-of-scope row: simulator imitates a working camera (SSDD assigns F-4..F-6 detection to CameraManager) | pass (waived) |

## Consistency (RS-3)
- REQ-CamSim-020 and REQ-CamSim-021 cannot both be met at the smallest stamped size: see finding.
- REQ-CamSim-004 and REQ-CamSim-022 state the same 64-pixel bound (duplicate wording).
- IDs unique [V]. RS-4: no bench host, mount, serial or ground product in any row [V]; REQ-CamSim-033 restates a coding rule.

## Findings
| Key | Tag | Class | Row / element | Finding | Rewrite |
|---|---|---|---|---|---|
| req-set-inconsistent:REQ-CamSim-020+REQ-CamSim-021 | **must fix** | req-set-inconsistent | 020, 021, Table 7 | 020 has no size condition. At 800 by 256 the stamp box (780 by 240 by the SDD's own figure) covers 91 percent of the image [V: 187200/204800] and differs between slots only in one digit, so 25 percent of pixels cannot differ. | 020: "Two slots' images of the full sensor size, all else equal, shall differ in 25 percent of pixels or more outside the stamp box." (or state the smallest size at which it holds) |
| req-not-verifiable:REQ-CamSim-015 | **must fix** | req-not-verifiable | 015 | "Frames shall start" names no observable (leader timestamp, or the time the leader leaves) and no condition; with frames waiting the two differ, and the leader timestamp is the schedule itself. | "While no frame is waiting, consecutive leaders shall leave the simulator one `AcquisitionResultingFrameRate` period apart within 2 percent, averaged over 10 s." |
| req-set-gap:"stand-in for the cameras" | **must fix** | req-set-gap | request; no row | No row says what frame rate and size an instance sustains without dropping. A simulator that drops at 1 frame/s full size meets all 38 rows, and then cannot stand in for slots 1–9 in the system tests (L2-1: 0.4 to 2.0 frames/s full size on nine instances, 10.8 frames/s or 264 MB/s in total [V arithmetic]; L2-2: 5 frames/s on one). | New row: "With a client that reads without delay, an instance shall deliver full-size BayerRG8 frames at 5 frames/s for 60 s with `TransferQueueOverflowCount` 0." plus one for nine instances together at the rates the project names; Unit Test (process). Elicitation: the project gives the numbers. |
| req-set-no-fault-coverage:socket/ack-backlog | **must fix** | req-set-no-fault-coverage | socket | Nothing says what happens to acknowledgements when the client sends commands and does not read. The waiver row covers frames only. | Row or waiver: "A command received while an earlier acknowledgement is still unsent shall be …" (dropped and logged, or connection closed). |
| req-set-no-fault-coverage:startup/os-error | **must fix** | req-set-no-fault-coverage | startup | Failure to take memory at startup, an unreadable `--genicam-zip`, and a `--render` file that cannot be written have no row; 031 covers arguments and the socket path only. | Extend 031: "An invalid startup argument, an unusable socket path or input file, or memory that cannot be taken shall end the process with a nonzero status before a client is served."; add the `--render` write failure to 025. |
| req-set-no-fault-coverage:control/length | **must fix** | req-set-no-fault-coverage | Table 3 | Table 3 has no row for a command whose length field disagrees with the record, a command longer than the 1024-byte maximum, or a read longer than the maximum acknowledgement. | Add the rows with the reference camera's answers (traces `03-gencp-status`, `03b-gencp-malformed`), or a no-answer row. |
| req-not-verifiable:REQ-CamSim-001 | **could fix** | req-not-verifiable (crisp) | 001 | "every … message CameraManager sends" is bounded only by one default start-to-stop in its test; CameraManager sends no stream message but the reset record. | "…every control message of CameraManager's capture start steps and stop, for every Parameters-table parameter, and its stream reset record." |
| req-unclear:REQ-CamSim-023 | **could fix** | req-unclear (crisp) | 023 | "equal the … timestamp": the stamp shows milliseconds rounded down, the leader nanoseconds. ImageContent also checks it. | "…shall equal the leader's block ID and its timestamp rounded down to the millisecond."; add Integration Test. |
| req-set-inconsistent:REQ-CamSim-004+REQ-CamSim-022 | **could fix** | req-set-inconsistent (duplicate wording) | 004, 022 | Same bound stated twice. | Keep the number in 022; 004: "…in characters readable by eye in the stored image." or leave 004 and delete 022. |
| req-set-out-of-scope:REQ-CamSim-033 | **could fix** | req-set-out-of-scope | 033 | Restates a coding rule the campaign enforces (ledger P9 says so). | Replace by a boundary row: "An instance shall use at most N MB of memory." (see design record), Unit Test (process). |
| req-unclear:Introduction/datasheet | **could fix** | req-unclear | External References | Model and firmware are named; the camera technical reference (title, revision) the SSDD cites is not. | Add the SSDD's datasheet row. |
| req-set-gap:"mirroring the existing hardware behavior" | **could fix** | req-set-gap (low-confidence) | out-of-scope row | Rounded read-back is waived as "not needed by any allocated requirement"; the request's limit is "in all commands possible", and the reference record has the values. | Keep the waiver but cite the request clause, or model the recorded rounding. |

## Totals
must fix: 6   could fix: 6   open disagreements: 0

## Disagreement log
| Round | Key | Author position | Reviewer position | Status |
|---|---|---|---|---|
