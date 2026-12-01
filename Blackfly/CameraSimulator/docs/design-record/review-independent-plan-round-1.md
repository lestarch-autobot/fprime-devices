# review-plan-round-1 (test design, system-test-review Mode A) — CameraSimulator (campaign CamSim)

review rounds: 3 (source: prompt) — round 1 — reviewer: separate session (not inline), LOCAL ONLY
Artifact: lestarch-autobot/fprime-devices `blackfly-design` @ 2c1a25a, `Blackfly/CameraSimulator/docs/sdd.md` (+ `docs/ledger.md`). No FPP model (test-support executable).
Intent: ldc-project `devel` @ d73d731 `docs/ask.md`, `docs/ssdd.md`. Rules: lestarch-autobot/fprime `system-campaign-skills` @ 5b5e110.
Marks: [V] checked in a file or by arithmetic in this session; [I] inference.

Artifact parts: `### Unit-test list` (33 rows) and `## Tests` (WireComparison, ImageContent). No `test/` directory, plan file or `faults-menu.json` exists for this module at 2c1a25a [V].

## Intent elements (listed before the test design was read)
1. Each REQ-CamSim row has a test of its stated method whose assertion names values.
2. Acknowledgements equal the reference camera's (REQ-002): needs evidence from the camera, outside the simulator.
3. Images unique per slot, stamped with index and time: evidence read by a checker that does not share the renderer.
4. Frame rate, drop, stop and reset behaviour observed at the socket, on the test's clock.
5. Named failure paths: bad record, second client, disconnect, log failure, stale socket, bad arguments.
6. The stand-in works under CameraManager in a named deployment.

## Mode A answers
| Question | Result |
|---|---|
| 1 pass by construction | fail → plan-by-construction:ProcessFrameRate; fail → plan-wrong-fail:WireComparison/frame-after-stop |
| 2 requirement unmet though tests pass; REQ without test | fail → plan-gap:throughput; fail → plan-gap:in-flight-frame; all 38 rows have a test or inspection [V] |
| 3 evidence outside the UUT; constants cited | pass for the stamp reader (own font) and the reference trace; fail → plan-constants:sizes |
| 4 planted faults | no menu → plan-no-fault-menu (low-confidence) |
| 5 deployment | fail → plan-deployment:test/int |
| 6 unit-test list | values named in most rows; gaps in the findings |

## Findings
| Key | Tag | Class | Site | Finding | Rewrite |
|---|---|---|---|---|---|
| plan-by-construction:ProcessFrameRate | **must fix** | pass by construction | ProcessFrameRate (REQ-015) | "Frame starts" is not tied to an observable. Read from leader timestamps it is the simulator's own schedule and passes whatever is sent. Rates and sizes are "three rates". | "The client records the arrival of each leader on its own monotonic clock for 10 s at full-size BayerRG8, 1, 5 and the highest `AcquisitionResultingFrameRate`; mean interval within 2 percent of the period; overflow count 0." |
| plan-wrong-fail:WireComparison/frame-after-stop | **must fix** | fails while the UUT is right | WireComparison pass rule | "No `FRAME` line after the stop acknowledgement" contradicts the design: a frame already begun is finished after `AcquisitionStop`, and a `FRAME` line carries the trailer status, so it is written after the stop [I: the SDD does not say when the line is written]. REQ-016 forbids a further leader only. | "No `FRAME` line whose block ID is above that of the frame in flight at the stop acknowledgement"; or log a `LEADER` line and forbid that. State in `### Message log` when `FRAME` is written. |
| plan-gap:throughput | **must fix** | requirement unmet though tests pass | no test | No test runs more than one instance under load or at the system plan's rates. A simulator too slow for L2-1 or L2-2 is first found in the system tests, as dropped frames charged to the flight software. | `ProcessNineInstances`: nine instances, nine draining clients pinned to four hardware threads, full-size BayerRG8 at 0.4 to 2.0 frames/s for 60 s; every block ID present, overflow count 0, mean interval within 2 percent. `ProcessFiveHz`: one instance, 5 frames/s, same checks. |
| plan-gap:in-flight-frame | **must fix** | named failure path without a test | StopEndsFrames, StreamReset | Both check queued frames. Neither stops or resets in the middle of a payload with a client that has stopped reading, then starts again — the sequence CameraManager performs at every stop and start. | `StopMidFrameRestart`: read the leader and one payload transfer, write `AcquisitionStop`, send RESET, read nothing, enable the stream, write `AcquisitionStart`; the first stream record after its success acknowledgement is a leader with block ID 0 and no record of the old frame follows. |
| plan-deployment:test/int | **must fix** | deployment not named | `## Tests` | "A test deployment that holds CameraManager instances" is not named, not in this module and not a human-approved reduction (ledger P15 leaves it to the project). As written the two integration tests cannot be built. | Name it: the path of the deployment (in `fprime-devices` with CameraManager, or the `Ldc` deployment with a stated reduction), who builds it, and the command and channel names the procedures use. |
| plan-constants:sizes | **must fix** | constants without value or source | SlotsDiffer, StampReadBack, StampHeight, MascotPresent, PayloadSize, ImageContent | Image sizes are "three sizes", "smallest and largest", or absent. Without the smallest stamped size (800 by 256) in StampReadBack and SlotsDiffer, the tests pass while REQ-020 and REQ-021 fail there (design findings stamp-width and slot-difference). The "ten stored image checksums" have no stated source: taken from the renderer under test they prove only that it has not changed. | Name the sizes in each row: 800 by 256 (or the corrected bound), 1920 by 1200, 5320 by 4600; with offsets and both reverse flags once. State how the ten reference images were checked (by eye, committed as picture files) before their checksums were stored. |
| plan-unverified:WireComparison/trace-absent | **could fix** | completeness | WireComparison, TraceReplay | `start-stop.trace` does not exist [V]; "same parameters" names none. The note covers TraceReplay only. | "Without `start-stop.trace` WireComparison is not run and REQ-002 is reported unverified"; list the parameter values of the recording. |
| plan-gap:REQ-CamSim-001/all-parameters | **could fix** | weaker than it should be | WireComparison | One start with default parameters; a parameter CameraManager writes only when set could be `UNMODELLED` and pass. RegisterWriteAll covers Table 1, built from the same generated table. | Second run with every Parameters-table parameter set to a non-default value; same log rule. |
| plan-gap:ImageContent/slot-0 | **could fix** | weaker than it should be | ImageContent | Slots 1 to 9 only; slot 0's image is never stored through CameraManager. | Ten instances, or nine including slot 0. |
| plan-gap:ProcessSlowClient/nine | **could fix** | weaker than it should be | ProcessSlowClient (REQ-018) | Does not assert the number nine or that delivered frames are whole. | Add: "the first gap follows exactly nine queued frames after reading resumes; every delivered frame has trailer status 0x0000 and full payload." |
| plan-constants:ProcessLogFailure | **could fix** | stimulus not named | ProcessLogFailure, ProcessBadSocketPath | How the log write is made to fail, and which path is unusable, is not said. | "`--log /dev/full`"; "socket path in a directory that does not exist, and one longer than `sun_path`". |
| plan-no-fault-menu:test/int | **could fix** (low-confidence) | Mode A question 4 | `## Tests` | No planted-fault menu for the two integration tests, so nothing shows they can fail. The approver may hold that a test-support program needs none. | Two planted faults: one acknowledgement length changed in the simulator build; two slots given the same picture. |

## Totals
must fix: 6   could fix: 6   open disagreements: 0

## Disagreement log
| Round | Key | Author position | Reviewer position | Status |
|---|---|---|---|---|
