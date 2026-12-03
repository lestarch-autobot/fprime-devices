# Campaign ledger — CamMgr (CameraManager)

- Campaign: `CamMgr`, component `Blackfly.CameraManager`, child of the LDC project campaign. Approver: `project-campaign`.
- Lane: DESIGN only. Stops at the Approve SDD hand-off. No implementation, no unit tests, no bench use.
- Inputs: ldc-project `devel` @ abc81c8 (ask, SSDD, plan; earlier iterations used aa3b9df and 52d6573); fprime-devices `blackfly-design` @ 2c1a25a (142-feature register table; iteration 1 used `blackfly-pathfinder` @ ad7ce9f); skills lestarch-autobot/fprime @ d488d24; catalog nasa/fprime @ 433db6e.
- Marks: [V] verified in this lane, [I] inference.

## Deliverables

| Item | Path |
|---|---|
| SDD | `docs/sdd.md` |
| Model | `CameraManager.fpp`, `CameraManagerTypes.fpp`, generated `CameraFeatureTypes.fpp`, `CameraParams.fppi`, `CameraReadBack.fppi` |
| Generator of the parameter model | `docs/design-record/gen_model.py` (input: the pathfinder `blackfly_regtable.json`) |
| Review records | `docs/design-record/review-*.md` |
| Checklist, design stage | `docs/checklist.md` |

## Checks

- [V] `fpp-check` of the model with the catalog's `Fw`, `Svc.Sched`, `Svc.Ping` and default configuration models: exit 0 (fprime-fpp 4.0.0a2).
- [V] All 24 allocated REQ-LDC rows (001-009, 015-017, 021-024, 026, 027, 033, 034, 036, 040, 041, 077) are in the `Traces to` column. No row traces to a removed system requirement.
- [V] Checklist, design stage: rows 1.1 to 1.6 decided YES; tool NO rows 2.5, 2.6 (no implementation yet) and 5.3 (hardware run) belong to later stages. The clang-tidy plugin was not built: static-analysis rows are UNCHECKED.
- Not done: no code generation or build of the component (DEVELOPMENT lane).

## Review loops (bound 3, source: prompt; all reviews inline, the prompt forbids child sessions)

| Loop | Reviewer | Round 1 | Round 2 | Round 3 (final) |
|---|---|---|---|---|
| Requirements | requirements-review | 7 / 4 / 0 | 2 / 0 / 0 | 0 / 0 / 0 |
| Design | design-review | 4 / 3 / 0 | 1 / 3 / 0 | 1 / 0 / 0 |
| Design | architecture-review | 1 / 1 / 0 | 0 / 1 / 0 | 0 / 0 / 0 |
| Design | design-principles-review | 0 / 3 / 0 | 0 / 0 / 0 | 0 / 0 / 0 |
| Test design | system-test-review Mode A | 6 / 6 / 0 | 1 / 1 / 0 | 0 / 1 / 0 |

Counts are must fix / could fix / open disagreements.

Iteration 2 (SSDD @ 52d6573), on what changed, inline:

| Loop | Reviewer | Round 1 | Round 2 |
|---|---|---|---|
| Requirements | requirements-review | 0 / 1 / 0 | — |
| Design | design-review | 3 / 1 / 0 | 0 / 0 / 0 |
| Test design | system-test-review Mode A | 0 / 0 / 0 | — |

The reviewer is not distinct from the author: the campaign prompt forbids child sessions. Architecture and design-principles reviews were not re-run: no port, thread, state or layer changed.

Independent review, round 1 of 3 (separate reviewer session; records `review-independent-*-round-1.md`):

| Pass | must fix / could fix | Author response |
|---|---|---|
| Requirements | 5 / 7 | 5 closed; 6 could fix taken, 1 declined |
| Design | 3 / 10 | 3 closed; 10 could fix taken |
| Test design | 4 / 8 | 4 closed; 7 could fix taken, 1 proposed to the project plan |

Responses, by finding key:

| Key | Response | Change |
|---|---|---|
| req-set-gap:"within 2 s" | closed | REQ-CamMgr-043 is 1500 ms; REQ-CamMgr-045 caps every acknowledgement wait at 1000 ms |
| req-set-gap:"within 30 s of startup" | closed | REQ-CamMgr-046 bounds a start at `START_BUDGET_MS` (10 s) |
| req-set-no-fault-coverage:image buffer/payload larger than buffer | closed | REQ-CamMgr-047, `maxPayloadBytes`, event `PayloadTooLarge` |
| req-set-inconsistent:REQ-CamMgr-006+REQ-CamMgr-011 | closed | REQ-CamMgr-006 reworded |
| req-contains-design:REQ-CamMgr-044 | closed | reworded |
| req-unclear:REQ-CamMgr-008, 030, 031 | closed | reworded as proposed |
| req-weak-verification:REQ-CamMgr-001 | closed | Integration Test first |
| req-set-no-fault-coverage:IMAGE_TIMEOUT/shorter than frame period | closed | waiver line in section 7, note in 5.2 |
| req-set-inconsistent:REQ-CamMgr-013+REQ-CamMgr-041 | closed | REQ-CamMgr-013 reworded |
| req-set-out-of-scope:REQ-CamMgr-042 | declined | kept: it is the only row that bounds memory after startup, and checklist row 1.4 rests on it |
| design-intent-mismatch:captureIn-stop | closed | stop waits at most 1000 ms for the acknowledgement, 1300 ms in all; a stop during a start ends the start (REQ-CamMgr-048) |
| design-fault-handling-gap:captureIn-start | closed | the start runs in slices on a self-sent `startStep` port; the thread is busy at most 1250 ms (REQ-CamMgr-049) |
| design-fault-handling-gap:PayloadSize | closed | `READ_BACK` fails when `PayloadSize` exceeds `maxPayloadBytes` |
| design-margin-erosion:3.10 | closed | 3.10 rewritten: checksum in the product writer, memory per slot in bytes, measured by CM-3 |
| design-margin-erosion:UsbTransport.streamReadPayload | closed | 8 transfers queued, 8 MiB of kernel USB memory per USB3 slot |
| design-fprime-anti-pattern:queue-overflow | closed | `pingIn` drop; command queue-full hook answers `BUSY` |
| design-code-mismatch:instance | closed | instance line removed; least queue depth 10 stated |
| design-intent-mismatch:parameter-order | closed | limit pairs written widest first (3.7) |
| jpl:DR-4.4.6.4:ParameterLocked | closed | `WARNING_LO` |
| design-fault-handling-gap:IMAGE_TIMEOUT | closed | note in 5.2 |
| design-missed-reuse:Pixels-record | closed | stated in 3.8 |
| sdd-scope:peers-and-bench | closed | role names; `libusb` 1.0 |
| design-intent-mismatch:imageStoredOut | closed | line in 3.6 |
| trace:absent-system-test:L2-4+L2-5 | closed | component tests CM-1 and CM-2 in section 9; L2-4 and L2-5 removed |
| untested:UsbTransport | closed | `UsbCalls` call table; unit tests UsbOpen, UsbControl, UsbPayload, UsbStreamReset; inside the 95 percent |
| tautology:RegisterTableAddresses | closed | compared with the pathfinder register snapshot and traces |
| ut-missing-row:named-failure-paths | closed | SocketHoldingFull, DropReportResent, TimeoutZero, RequestIdWrap |
| mechanics:ParameterTableComplete | closed | names compared with Table 1 written out in the test |
| oracle:RandomCapture | closed | invariants named |
| wording:FailedStartStoresNothing | closed | reworded |
| bound:StopBounded | closed | 1300 ms in the test, 1500 ms in the requirement (the margin is the thread's own time) |
| menu:none | proposed | P18: a planted fault for the project plan; the menu is the project's |
| coverage:targets | closed | on-target figure and the uncovered part stated |
| measure:resources | closed | component test CM-3 |
| determinism:reader-task | closed | one transfer released per test step |

Open at the gate:
1. Round 2 of the independent review has not yet read these changes.
2. System-test-review questions 1, 3, 4, 5 concern the system plan and were not asked here.

Closed in iteration 2: `design-intent-mismatch:SocketTransport` and `test-weak:ImagesStored` of iteration 1 (verified in the iteration-2 records).

## Decisions and proposals for the project gate

| # | Proposal | Basis |
|---|---|---|
| P1 | Only the capture-defining parameters have defaults and are always written: `THROUGHPUT_LIMIT` 500000000, `PIXEL_FORMAT` BayerRG8, `EXPOSURE_AUTO` Off, `EXPOSURE_TIME` 1000 us, `GAIN_AUTO` Off, `GAIN` 0 dB, `FRAME_RATE_ENABLE` true, `FRAME_RATE` 1 Hz. Every other parameter has no default and is written only once set; the camera keeps its own value. Alternative: a default for all 72. | [I] the pathfinder's full-rate configuration; the camera powers up with automatic modes on |
| P2 | Two timeout parameters, `ACK_TIMEOUT` (ms, 1000) and `IMAGE_TIMEOUT` (ms, 5000). | [V] REQ-LDC-022 and 023 each name a timeout parameter; the plan uses `ACK_TIMEOUT` |
| P3 | A feature the camera reports locked or unavailable is skipped, counted and reported with `ParameterLocked`; it is not a refusal (REQ-CamMgr-011). | [V] pathfinder: `ExposureTime` is locked while `ExposureAuto` is Continuous |
| P4 | A camera whose device-description SHA-1 differs from the pinned one is refused (`CameraIdentityMismatch`). | [I] the static table is only right for that description |
| P5 | `SlotStatus.slotState` is the enum `Blackfly.SlotState` {DISABLED, IDLE, CAPTURING, FAULTED}; the sketch had `U8`. CameraManager never reports DISABLED. | change to the sketch's port shape |
| P6 | New output port `bufferReturnOut: Fw.BufferSend` returns an image buffer that will hold no product. ImageStore must expose its buffer manager's return port. | new connection in the topology |
| P7 | Resolved in iteration 2: all 72 camera parameters are in the 142-feature register table; types and enumeration entries are generated from it [V]. The SSDD's Table 1 counts 14 `AutoExposure*` features; the register table has 13, and the design has those 13. The SSDD count should read 13. | [V] `blackfly_regtable.json` @ 4cc6d16 |
| P8 | No control traffic between `AcquisitionStart` and the stop request; a parameter set during capture is stored only. | REQ-LDC-077; keeps the control trace deterministic |
| P9 | No component-level system plan. `## 9. Tests` lists the system tests that exercise the component; the component's own evidence is the unit-test list. | the system plan delegates component rows to unit tests |
| P10 | Capture time is the system time read by the stream reader when the trailer arrives. | REQ-LDC-034 "system time at image arrival" |
| P11 | REQ-CamMgr-042 covers the component's own code; `libusb` allocates inside its calls. | [V] `libusb` 1.0.27 allocates transfers internally |
| P12 | `AasRoi*` parameters use the automatic-exposure selector entry only; `TEST_PATTERN` uses the sensor generator. | [I] |
| P13 | A capture start is limited to 10 s of transport waits (`START_BUDGET_MS`); beyond it the start fails with `ControlFailed` `TIMEOUT`. The health ping period must be longer, or the budget lowered. | design review round 1 |
| P14 | REQ-CamMgr-043: a stop is answered within `ACK_TIMEOUT` plus 500 ms (1.5 s at the default, inside the system's 2 s). An `ACK_TIMEOUT` above 1500 ms breaks REQ-LDC-016. | requirements review round 1 |
| P15 | The socket transport's record format is defined in SDD 3.2: 8-byte header (magic, channel, kind, length), one record per transfer, HELLO, RESET. The socket path is a `configure` argument. The SDD places no requirement on the far end. | iteration 2 ruling |

## Proposals from the independent review, round 1

| # | Proposal | Basis |
|---|---|---|
| P16 | A start runs in slices of 250 ms of waits on a self-sent internal port; the slot state stays `IDLE` or `FAULTED` until the start ends. The thread is busy at most 1250 ms in a start and 1300 ms in a stop. The coordinator's stop timeout (`STOP_TIMEOUT_TICKS` 2, which is 1 to 2 s) must cover 1500 ms: 3 ticks. | [V] REQ-CamMgr-043, 049; coordinator model @ abc81c8 |
| P17 | `configure` takes `maxPayloadBytes`. With the store's 25 MiB buffers only 8-bit formats fit at full size (24.5 MB); 16-bit and RGB formats at full size fault the slot with `PayloadTooLarge`, and fit only with a smaller region. | [V] store model `BUFFER_SIZE`; [I] 49 MB and 73.5 MB |
| P18 | Project plan: add one planted fault on a camera slot, for example `frame_rate_param_wrong`, so that L2-2 is shown able to fail. | test-design review `menu:none` |
| P19 | `ACK_TIMEOUT` above 1000 ms acts as 1000 ms (REQ-CamMgr-045). This supersedes P13 and P14. | REQ-LDC-016 |
| P20 | Component tests CM-1, CM-2 and CM-3 (section 9) are run by this campaign in development and need one slot with a camera. They replace the plan rows L2-4 and L2-5, which the plan no longer has. | [V] plan @ abc81c8 |
| P21 | The deployment gives each instance a queue of at least 10 messages. | SDD 3.5 |
| P22 | Routed adjudication `design-needs-human-adjudication:CameraManager` (new component): decided keep. The component is one slot's device manager; no framework component drives a USB3 Vision camera. | [V] catalog @ 433db6e |

## Observations for the project campaign

- Plan L5-2 sets `TRIGGER_SOURCE` to a source that never fires. The camera only waits for a trigger when `TRIGGER_MODE` is On [I]. The procedure also needs `TRIGGER_MODE_PRM_SET(On)`. No name is changed.
- The product checksum is computed by the product writer, one thread for all slots; its cost at the full rate belongs to the store's budget [V: reviewer, design round 1].
- No plan name was changed: `DUMP_CONTROL_TRACE`, `FRAME_RATE`, `EXPOSURE_TIME`, `GAIN`, `TRIGGER_SOURCE`, `ACK_TIMEOUT` are as in the plan.
- Vendor material: none committed. The device description is named by hash only.

## Iteration 2 changes (SSDD @ 52d6573)

- Traces to REQ-LDC-028 and 029 removed; REQ-CamMgr-001, 002, 031, 032, 033 re-traced to REQ-LDC-002 and 003. No requirement dropped or reworded.
- SDD: no camera serial, bench or simulator wording; socket record table in 3.2; one parameter table; section 5 renamed.
- Model: enumerations regenerated from the register table (`ExposureActiveMode` entry `AllPixels` corrected). Ports, commands, events and channels unchanged.
- Unit-test list unchanged (70 rows). Section 9 rows reworded.

## Changes to the sketch

| Sketch | Now | Why |
|---|---|---|
| `SlotStatus(slot: U8, slotState: U8)` | `SlotStatus(slot: U8, slotState: SlotState)` | typed state (P5) |
| — | `bufferReturnOut` | unused buffer (P6) |
| element boundaries | unchanged | — |

## Development lane (desk part)

Built and run on the development computer against nasa/fprime @ 433db6e. The bench was not used.

| Item | Result |
|---|---|
| Unit tests | 88 of 88 pass (SDD section 8), sanitizers on (address, undefined, leak); 8 full runs and 30 more runs of `RandomCapture` without a failure |
| Coverage | lines 97.3 percent (2343 of 2407), 97.0 percent (1903 of 1961) without the generated `CameraManagerParams.cpp`; branches 79.4 percent (1842 of 2321); every unit at or above 95 percent of lines; `docs/coverage/` |
| Not in the coverage figure | `UsbCallsLibusb.cpp` (188 lines, hand-written calls into `libusb`, 0 percent unit coverage, needs a camera: CM-1) and `RegisterTableData.cpp` (generated constant data) |
| Static memory, one instance | 1 079 192 bytes; socket slot adds 1 048 576 at `configure`; register table 57 296 bytes shared (SDD 3.10) |
| Processor-heavy path | pixel copy into the product buffer: 47 ms per full-size image with the scripted transport (SDD 3.10) |
| Static analysis | clang-tidy 15 with the checklist plugin; see `docs/checklist.md` and the table below |
| Component tests CM-1 to CM-3 | written and built (`test/ut/BenchTests.cpp`, `test/component/`); not run: they need the cameras |

Design changes made in development, proposed to the project gate:

| Proposal | Change | Why |
|---|---|---|
| P23 | Model: internal port `startStep` is `hook`, not `drop`. The overflow hook notes the lost message and the next tick sends it again. | With `drop` the component cannot know the message was lost; REQ-CamMgr-046 needs the start to go on. SDD 3.3 and test `StartStepResent` updated. |
| P24 | `UsbTransport` and `SocketTransport` are both members of every instance; `configure` selects one. The socket holding area (1 MiB) is the component's only allocation, made in `configure` for a socket slot. | No allocation after startup; a USB3 slot pays 1 448 bytes for the unused socket object. |
| P25 | A GenCP exchange that ends with neither an answer nor a transport error (too many acknowledgements of other requests) reports `MALFORMED`. | The SDD named the limit but not the status. |
| P26 | Component tests CM-1 to CM-3 are one disabled test of the unit-test executable (`BenchCapture`) plus `cm_check.py`, not tests of a deployment. CM-2 needs the file of the image the camera process sent; that file is not defined yet. | They can be run on one slot without the assembled deployment. |
| P27 | The 95 percent target is a line target. Branch coverage is 79.4 percent; the branches not taken are mostly assertion and defensive paths [I]. No branch target is set. | SDD section 8 names lines only. |
| P28 | Time limits of SDD 3.6 now count every blocking call. Stop: control write 100 ms + acknowledgement 1000 ms + stream reset 100 ms + reader wait 200 ms = 1400 ms (`STOP_MAX_MS`; was 1300 ms with write and reset uncounted and a 300 ms reader wait). Start slice: 250 + 100 + 1000 = 1350 ms (was 1250). Both stay under the 1500 ms of REQ-CamMgr-043 and 049; the build fails otherwise. A socket connect is limited to 1000 ms. A stop during a start closes the transport only when the reader has parked; otherwise the next start closes it. | Code review round 1: the limits left out the write, the reset and the connect; a close with the reader running is a race. No requirement text changed. |
| P29 | Frames dropped for lack of a buffer set the image-timeout count to zero. `ImageTimeout` means the camera delivers nothing. | Code review round 1: a full store looked like a dead camera and faulted the slot. Reading of REQ-CamMgr-018 ("receiving no image"); the project gate may rule the other way. |
| P30 | The `READ_BACK` step fails (`ControlFailed`, `MALFORMED`, address of the feature) when width, height or pixel format was not read back. | Code review round 1: frames were checked against a geometry of zero and every image discarded. |
| P31 | `UsbTransfer` carries a lock; the completion callback and the reader take it. A payload transfer that ends with data while its cancel is in flight is counted. | Code review round 1: unsynchronised fields; a frame part thrown away at each 100 ms poll. |
| P32 | Test `StartSlices` answers each exchange after 40 ms, not 100 ms. | The start makes 206 exchanges; at 100 ms each it runs past the 10 s budget of REQ-CamMgr-046. Observation for the gate [I]: a camera slower than 48 ms per exchange cannot start inside the budget. |
| P33 | New transport operation `streamRecover()`: the USB clear-halt moved out of `streamReset()` into the `RESET` step of a capture start. The USB open and this clear-halt have no time limit set by the component; CM-3 measures them. A socket open is one 1000 ms limit for connect and HELLO together. | Code review round 2: a clear-halt to a camera that stopped answering made the stop longer than `STOP_MAX_MS`. REQ-CamMgr-049 for these two USB3 calls is shown on the bench, not by unit test [I: their time is seconds at worst]. |
| P34 | A start slice ends on 250 ms of acknowledgement waits or 250 ms by the clock, whichever comes first. | Code review round 2: control writes were not counted, so one slice could hold the thread for 64 writes. `StartSlices` now shows 1350 ms with 100 ms writes. |

Code review (separate reviewer sessions, local only; records in `docs/design-record/review-code-*-round-N.md`, answers in `review-code-response-round-N.md`):

| Round | Flight code: must fix / could fix | Tests: must fix / could fix |
|---|---|---|
| 1 | 14 / 30 | 17 / 14 |
| 2 | 1 / 5, 3 disagreements | 2 / 4, 3 disagreements |
| 3 (last) | 0 / 5, 0 disagreements | 1 / 3, 0 disagreements |

After round 3: the one test must-fix (`StartSlices` passed a mutant without the clock condition) is fixed and the mutant now fails the test [V: author's run]; no reviewer has read that fix, because the three rounds are used. Flight could-fix N1 to N3 of round 3 are taken. Open could-fix: early end with transfers queued (bench), `info()` without a flight caller (model change), usbmon fixture not from a kernel capture (bench). Answers: `review-code-response-round-3.md`.

Static-analysis findings left open (flight code, 150 of them `magic-numbers`): see the notes of rows 3.3 to 3.37 in `docs/checklist.md`. Fixed in development: direct call of an internal port handler, unused `format` results, `snprintf`, pointer parameters without assertion, a divisor without assertion.

## Gate

Gate 1 (Approve SDD): iteration 2 handed to the project campaign with the final message of this session. Not approved until the project campaign says so.

## System bench (LDC stage 2)

- [V] 2026-12-02, LDC bench (fallback installation), project `ldc-project` at 51b5f4b with this library at 6ebe5f0, capped dry run d8 (1.9 GHz, 4 GB scope; not a record): slot 0 on the real Blackfly S 01908168 over USB3 (lens capped) and slots 1 to 9 on CameraSimulator processes. The project tests that drive this component PASS: L2-1 (ten slots, each at its own rate), L2-2 (rate changes), L2-3 (slot 0 at 15 images/s for 60 s, 900 products, block ids continuous, no drop), L2-6, L5-1 and L5-2 (slot faults; the broken camera 017F4EC3 is the fault stimulus of L5-1).
- Open finding F2 of the project ledger: the first capture start after a test-pattern change faulted the USB slot. Not worked on, not re-tested.
- Not run on the bench: this component's own plan and unit tests (unit tests ran on the development computer: lines 92.8 %, branches 81.5 %).

## Release lane (component system-test package, LDC bench)

Lane of the project campaign, 2026-12-03. Bench: LDC box, slot 0 = camera 01908168 (lens capped), slots 1 to 9 = simulators; development clone `~/comp/CameraManager/ldc-project`, campaign directory `~/comp/CameraManager/fth` (pids of everything launched: `pids.log` there). `~/ldc-project` and `~/fth-campaign/rfr-input*` not touched. Rule in force: defects exposed in flight or simulator source may be fixed before the re-freeze (project ledger).

### The three findings of the CameraSimulator lane, with the camera as truth

Method [V]: the reference camera was read whole after a `DeviceReset` (`probe/u3vprobe`, 511 registers: `CameraSimulator/tools/regsnap-power-up-01908168.txt`) and after a CameraManager start; the 69 values of `CameraSimulator/test/int/all_parameters.json` were sent through CameraManager to slot 0 (camera) and slot 1 (simulator) in one deployment, the first refused value removed and the run repeated (runs t1 to t8, u1 to u3, w1; event files in the campaign directory).

| Finding | Wrong | Evidence [V] | Outcome |
|---|---|---|---|
| CS-F1: simulator trace 162 exchanges, camera 188 | simulator | The 26 missing reads are value reads CameraManager makes only when the feature's flags register reports it available. The simulator's power-up table held zero for every register the first snapshot did not hold, so 33 features read as not available. One more difference appeared after that fix (189 against 188): on the camera `AutoExposureControlPriority` is available (flags bit 30) only while `ExposureAuto` and `GainAuto` are both not Off (0xC8000005 at power-up; 0x88000005 with either Off; back with both automatic). | Fixed in the simulator: 26ef1ba (power-up values from the full read; generator, generated table; unit tests `Control.PowerUpFlagsOfUnsnapshottedFeatures`, `Control.SelectorEntryRegisters` with the camera's unequal balance ratios) and 5d6d046 (`RegisterModel::recompute`; unit test `Control.PriorityAvailability`); SDD in step. Dry run d7: L2-1 PASS, 188 exchanges equal to the stored trace and to slot 0 of the same boot. |
| CS-F2: 36 of 69 values `ParameterLocked` on the simulator | the test's list, and the simulator for part | On the camera the same list gives `ParameterLocked` for 26 values (automatic exposure, white balance, ISP, colour transformation, sharpening, saturation, defect correction; `ExposureTime`, `TriggerMode`, `TriggerOverlap` under `ExposureMode` TriggerWidth): the manager is right not to write a feature the device reports locked or unavailable (REQ-CamMgr-006). The simulator added the features it reported unavailable for want of power-up values (CS-F1). | Simulator fixed as CS-F1. List amended (CS-A4 below). CameraManager: no defect. |
| CS-F4: the camera refuses `DecimationHorizontal` 2 | the test's list | The camera refuses, one after another, `DecimationHorizontal` 2, `DecimationVertical` 2, `Width`, `Height`, `TriggerActivation`, `TriggerDelay`, `AutoExposureControlLoopDamping` and, with those removed, `AutoExposureExposureTimeUpperLimit` (GenCP 0x8002 each): "every parameter one step off its default" is not a state the device has. The manager stops and faults the slot, as REQ-CamMgr-006 says. The simulator takes these values: it has no rule between features (its SDD, Limits). | List amended (CS-A4). No source change. |

- CS-A4 (amendment of CameraSimulator L2-2, for the reviewer's confirmation): L2-2 sends the 32 values of the file that camera and simulator both write with no `ParameterLocked` and no `ParameterRefused`; the 37 others are named by reason in `CameraSimulator/test/system/tests/l2_2_not_sent.json`; the checks of L2-2 are unchanged; `kat/test_all_parameters.py` holds file, exclusions and test equal. Commit 925173f.
- CS-F5 (new finding, simulator, not fixed): five values the camera takes are not taken by the simulator with the rest of the list: `AutoExposureExposureTimeLowerLimit` (refused, 0x8002: the range registers of a feature from the full read keep their power-up values and the camera's range moves with the mode) and `AasRoiOffsetX/Y`, `AasRoiWidth/Height` of entry Ae (reported locked). Modelling them needs the camera's rules between the automatic modes and these ranges, which were not measured; the simulator's SDD lists it under Limits. They are among the 37 values not sent.
- The simulator program changed, so its pinned sha256 in `CameraSimulator/test/system/tests/camsim_sys.py` is the bench build of this commit: cca20fb8…4331.
