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

### Component tests CM-1 to CM-3 (the "needs bench" list)

Run on the LDC bench, CPUs capped at 1.9 GHz, unit-test build of the development clone at cb87bfd, camera 01908168 after a `DeviceReset`, one simulator (sha256 cca20fb8…4331) on `/tmp/blackfly-camsim-1.sock`; script `~/comp/CameraManager/fth/cm.sh`, output `~/comp/CameraManager/cmout`, `fth/cm2.out`.

| Test | Result | Evidence |
|---|---|---|
| CM-1, traces | PASS [V] | `cm_check.py traces`: 188 entries of the USB3 slot and 188 of the socket slot agree in command, address, length and status. `cm_check.py selftest`: 12 fixtures, pass. |
| CM-1, bytes on the bus | NOT RUN, open [V] | The bench kernel is in lockdown (`/sys/kernel/security/lockdown`: `[integrity]`): reading `/sys/kernel/debug/usb/usbmon/2u` as root gives "Operation not permitted". The capture needs a kernel without lockdown (Secure Boot off) or a hardware analyser; neither is in this lane's reach. REQ-CamMgr-002 and REQ-CamMgr-032 stay shown by unit tests and by the trace comparison only. |
| CM-2 | PASS [V] | Five images of the socket slot (blocks 0 to 4), each byte-equal to the image the simulator renders again from slot, block id and leader time of its log (`blackfly-camsim --render`, as the project's `simulator_logs` action does). |
| CM-3 | PASS [V] | USB3 slot at 15 frames/s, 45 images: start 720 ms (limit 10000), 45 stored in 3985 ms, 0 dropped, 0 discarded, resident 97800 kB before `configure` and 129100 kB capturing, 40.3 ms of processor time per image (with the test's buffer handling). Socket slot at 1 frame/s, 5 images: start 214 ms, 0 dropped, resident 97552 to 126588 kB, 90.2 ms per image. |

- CM-F1 (test defect, fixed in `test/ut/BenchTests.cpp`, commit cb87bfd) [V]: the first six runs of the USB3 slot failed `m_dropped == 0` with 3 to 6 drops (3, 3, 3 uncapped; 6, 6, 5 capped) while `figures_usb3.txt` showed 0 dropped at the 45th image. The test wrote the 45 image files (24 MB each) before it stopped the capture and served no buffer request meanwhile; the camera's frames of those seconds were counted as dropped at the stop. The test now stops the capture before it writes the files. No flight code changed; the pass rule is unchanged.
- The open could-fix items of code review round 3 that named the bench: "usbmon fixture not from a kernel capture" stays open with CM-1 (lockdown). "Early end with transfers queued": not seen in the final and the 6 earlier USB3 runs (each ended IDLE, `CaptureStopFailed` 0) [V]; no dedicated test was written.

### Component system-test package

`test/system` (README there): plan of 12 tests (the L rows of SDD section 9 and the identity test L0-1), each the project's system test of the same id with markers from 800; 7 planted faults; `tests/ldc.py` and the KATs are the project's (59 pass). Decisions:

- CM-D1: `image_version` is `required` with `harness_in_image: false`, as in TimeSync's lane: the image carries the describe strings of the project, F Prime and this library, not of the harness.
- CM-D2: `fth vectors` cannot judge this plan (checks live in the test functions); `vectors/check_vectors.py` is the project's stand-in.
- CM-D3: the development image is built from the development clone (project 5fc2c8a with this library at the lane's commit), so its sha256 is not the system image's (rule change of the project campaign).
- Dry run c1 [V] (capped 1.9 GHz, 4 GB scope, development clone with this library at 5d6d046, image sha256 1c1c99ba…f47f, not a record): 12 of 12 PASS; `fth audit --tests` ok, replay equal to the runner.

### Review (system-test reviewer, separate session 58e9705f4c8444c5a7777c90b11ec3f5, Mode B with step 3b, local only)

Round 1 on 5d6d046: not passed; 5 must fix, 5 could fix, 2 notes. CS-A4 confirmed on condition of its records. `StartSlices` (the unreviewed rewrite of development): the reviewer built the mutant without the clock condition; the test fails it (`worstSlowWrites` 7 for 3) and is sound [V: reviewer's run]. `Control.PriorityAvailability` and `PowerUpFlagsOfUnsnapshottedFeatures` fail without their fixes [V: reviewer's run]. Record: `docs/design-record/review-system-round-1.md`. Answers (commit cb87bfd unless said):

| Finding | Answer |
|---|---|
| R1-1 must: no vectors of this package | Recorded: see "Vectors" below. |
| R1-2 must: CameraSimulator vectors stale | Re-recorded with the fixed simulator: see "Vectors" below. |
| R1-3 must: L0-1 covers REQ-CamMgr-001 | Taken off; L0-1 covers no requirement (identity entry). REQ-CamMgr-001 stays on L2-1 and L2-3. |
| R1-4 must: L2-6 covers REQ-CamMgr-007 | Taken off in plan, test and SDD section 9: every set of L2-6 is sent with capture stopped. REQ-CamMgr-007 is shown by unit test `ParameterDuringCapture`. A plan change for the human gate (CM-A1). |
| R1-5 must: CS-A4 and CS-F5 in no ledger | Entered in both ledgers; simulator SDD names the five values as a limit; SDD row and plan purpose agree. |
| R1-6 could: 2 s check for the 1500 ms of REQ-CamMgr-043 | SDD row L2-1 says what the system test shows (2 s at the coordinator) and that unit test `StopBounded` shows 1500 ms. No check added: the project's test is kept as it is. |
| R1-7 could: REQ-CamMgr-023 on L2-3 | Moved to L7-1 in plan, tests and SDD (CM-A2). |
| R1-8 could: REQ-CamMgr-046 by a 30 s check | SDD row L3-2 marks it partial; the budget is shown by unit test `StartBudget` and measured by CM-3 (720 ms USB3, 214 ms socket). |
| R1-9 could: L2-6 read-back passes on a second run with the write missing | Not changed; open. The planted fault `gain_three` shows the read-back check of slot 4 fails when the set is wrong. |
| R1-10 could: unit test comment and SDD rows | Comment corrected; SDD rows for `PowerUpFlagsOfUnsnapshottedFeatures` and `SelectorEntryRegisters` added. No test of the reciprocal branch added: open. |
| R1-11 note | SDD row L5-2 says how REQ-CamMgr-017 is shown. |
| R1-12 note | No change. |

Amendments of this lane, for the human gate: CM-A1 (REQ-CamMgr-007 off L2-6), CM-A2 (REQ-CamMgr-023 from L2-3 to L7-1), CS-A4 (CameraSimulator L2-2 sends 32 of 69 values).

### Vectors (gate G5; answers R1-1 and R1-2)

Development runs on the capped bench (1.9 GHz, 4 GB scope), development clone with this library at cb87bfd (image sha256 20297549…96cf, simulator cca20fb8…4331), each one test of the plan with its planted fault (`fth.run.run` with `--fth-allow-partial -k`, unsealed; not records). Records without `raw/` are under `test/system/vectors`; the baseline is dry run c1.

| Vector | Test | Checks that failed [V] |
|---|---|---|
| mask_one_short | L2-1 | product files stored by slots == 10; last EnabledMask == 0x3FF (0x1FF); ten slots CAPTURING; collateral: packet ids of slot 9 absent |
| rate_four | L2-2 | mean capture interval of slot 3: 0.2499 s for 0.2000 s |
| rate_fourteen | L2-3 | slot 0: 841 products in 60 s for 900; interval 0.0714 s for 0.0667 s |
| gain_three | L2-6 | last camera4.Gain 3.00 for 6.0 |
| saved_gain_one | L3-1 | W2: last camera5.Gain 1.00 for 3.0 |
| ack_timeout_long | L5-2 | ControlFailed count 0 for 1; SlotFaulted(slot 0) 1 for 2; slot 0 stored 63 products in sequence 1 |
| final_one_slot_off | L7-1 | product files by slots == 10; RequestDone(sent=20); ground files 18 of 20; regenerated images 16; collateral: channels of slot 9 absent |

`python3 test/system/vectors/check_vectors.py`: baseline and 7 single-fault vectors ok, exit 0 [V]. The two collateral checks are those of the project's vectors of the same faults, with the same reason (slot 9 never captures in a run of the one test alone).

CameraSimulator package, re-recorded after CS-A4 and the simulator fixes: baseline = dry run d7; `simulator_not_captured` (L2-1: 10 checks fail, trace of slot 1 has 0 exchanges for 188), `parameters_not_started` (L2-2: 5 checks fail, no AcquisitionStart in the log of slot 1), `slot_nine_disabled` (L2-3: 5 checks fail, products of slot 9 missing). Its `check_vectors.py`: 4 ok, exit 0 [V].

Round 2 on e65e6d7: not passed; 2 must fix, 2 could fix; the five must-fix findings of round 1 closed; CM-A1 confirmed on condition R2-2, CM-A2 confirmed, CS-A4 confirmed. Record: `docs/design-record/review-system-round-2.md`. Answers:

| Finding | Answer |
|---|---|
| R2-1 must: two compiled Python files committed under `test/system`; `fth verify-plan` refuses the checkout | Taken out (99507c6); `test/.gitignore` names `__pycache__/` and `.pytest_cache/`. `fth verify-plan` on the committed files: 12 MATCH, exit 0 [V]. |
| R2-2 must: REQ-CamMgr-007 still "Unit Test, Integration Test" in SDD section 3 | Now "Unit Test" (part of CM-A1, for the human gate). |
| R2-3 could: the packet-id check of L2-1 fails with `mask_one_short` also in a whole run (finding H1 of the project's rehearsal reh2) | Declared: the check is the fourth entry of the fault's `fails`; menu re-generated; the vector no longer names it collateral. `check_vectors.py`: 8 ok [V]. |
| R2-4 could: two notes of the plan | Corrected in `gen_plan.py` (`ParameterDuringCapture`; REQ-CamMgr-023 by L7-1); plan re-rendered. |
| R1-9, R1-10 | Stay open, could fix. |

Round 3 on dc47444: PASSED, no must fix open; CM-A1, CM-A2 and CS-A4 confirmed (each a change of an approved test table, for the human gate). Open, could fix: R1-9, R1-10. Record: `docs/design-record/review-system-round-3.md`. Three rounds used.

### Exit gate (bench, capped at 1.9 GHz, 4 GB scope; development clone = project 5fc2c8a with this library at dc47444)

Image `Ldc_Deployment` sha256 90a0c045e6648626a6a0f641d61f09e53d9361199d303488e18e958e057b89fd (not the system image: the simulator fixes and the library's version string are in it; rule change of the project campaign). Simulator sha256 cca20fb800dbd0bd566607234f9c954f007638bef4297d350b375c0565f24331. Manifest sha256 907fc3bfcfdc877d5c73f1f9f6711600106f09d568db43ba064838802ab0af16 (same for both runs; tests pinned by file hash, tests directory sha256 e9c0c744543e…).

| Gate | Result [V] |
|---|---|
| `fth verify-plan` | exit 0: 12 tests MATCH, 49 requirement ids in the SDD, 124 named checks, 33 commands in the dictionary |
| KATs | 59 pass |
| Vectors | baseline and 7 single-fault vectors ok (`check_vectors.py` exit 0) |
| Clean capped dry run c3 (`~/comp/CameraManager/fth/runs/c3`, record d0633249; not a record) | 12 of 12 PASS; `fth run` exit 0 |
| `fth audit --tests` of c3 | exit 0; every row OK; runner == replay; no DIVERGENCE |
| Rehearsal r1 with a THROWAWAY seed (`~/comp/CameraManager/fth/rfr/r1`, seal 2fb1483d, record 7db1116f; not a record): draw, run, audit, unseal | each exit 0. 11 PASS, 1 FAIL: L3-1, the drawn planted fault, detected. Audit: every row OK, runner == replay, no DIVERGENCE. Unseal: 0 human triggers. The seed was made on the bench from `/dev/urandom` and deleted by `fth unseal`. |

| Test | c3 | r1 |
|---|---|---|
| L0-1, L0-2, L2-1, L2-2, L2-3, L2-6, L3-2, L3-4, L5-1, L5-2, L7-1 | PASS | PASS |
| L3-1 | PASS | FAIL (planted fault detected) |

No test failed because of the limits. Note of the audit, both runs: "reboot: 6" (the plan's restarts) and time-reordered records (16 and 9), informational.

### Not delivered, by instruction

`fth deliver` was not run (it pins only tests whose commit is in the image; the project re-freezes once). Commands for the project campaign, from a campaign directory holding `uut` (the project clone at the re-frozen commit, built) and `harness` (fprime-testing-harness 6446a47), with S = `uut/lib/fprime-devices/Blackfly/CameraManager/test/system`:

```
fth manifest --uut uut --harness harness --repo fprime=uut/lib/fprime --repo fprime-devices=uut/lib/fprime-devices \
  --plan $S/plan.json --menu $S/faults-menu.json --bench $S/bench.json --tests $S/tests \
  --image Ldc_Deployment=uut/build-artifacts/Linux/Ldc_Deployment/bin/Ldc_Deployment -o manifest.json
fth deliver --uut uut --harness harness --repo fprime=uut/lib/fprime --repo fprime-devices=uut/lib/fprime-devices \
  --plan $S/plan.json --menu $S/faults-menu.json --bench $S/bench.json --tests $S/tests \
  --image Ldc_Deployment=uut/build-artifacts/Linux/Ldc_Deployment/bin/Ldc_Deployment \
  --rebuild-cmd 'sh -c ". $HOME/ldc-venv/bin/activate && fprime-util purge -f && fprime-util generate && fprime-util build -j8"' \
  --toolchain-json toolchain.json --sdd uut/lib/fprime-devices/Blackfly/CameraManager/docs/sdd.md \
  --dictionary uut/build-artifacts/Linux/Ldc_Deployment/dict/LdcTopologyDictionary.json \
  --ut-coverage uut/lib/fprime-devices/Blackfly/CameraManager/docs/coverage --dev-evidence dev-evidence -o rfr-input
```

Run for record, by the runner, in the delivered package's directory (seed from the human only): `fth draw --manifest manifest.json --seed-file <seed> --run-dir rfr/<id>`, then `fth run`, `fth audit`, each with `--run-dir rfr/<id> --manifest manifest.json --plan $S/plan.json --bench $S/bench.json --tests $S/tests`, then `fth unseal --plan $S/plan.json --run-dir rfr/<id> --manifest manifest.json --seed-file <kept seed>` (script of the rehearsal: `~/comp/CameraManager/fth/reh.sh`). Before each run: `flight-limits.sh cap`; after: `uncap`; the camera of slot 0 is reset by `camreset.sh` there.

### Findings of the lane

- Fixed, simulator source (allowed by the rule change): CS-F1, two commits (26ef1ba power-up values of the registers the first snapshot does not hold; 5d6d046 availability of `AutoExposureControlPriority`), each with a unit test and the SDD in step.
- Fixed, test only: CM-F1 (`BenchCapture`, cb87bfd). Amended with the reviewer's confirmation: CS-A4 (925173f), CM-A1, CM-A2.
- Open: CS-F5 (five values the camera takes and the simulator does not, with the others set); CM-1 bytes on the bus not captured (kernel lockdown of the bench); R1-9, R1-10 (could fix).
- No defect of CameraManager flight code found. CS-F2 and CS-F4 are properties of the camera (features locked or refused in its state), reported by the manager as designed.
- Scope: `git diff 9706f37 -- Blackfly` outside `test/` and `docs/` is four simulator files of CS-F1 (`CameraSimulator/RegisterModel.cpp`, `RegisterTable.cpp`, `tools/gen_registers.py`, `tools/regsnap-power-up-01908168.txt`); nothing of CameraManager.

### Bench left [V]

No deployment, simulator, ground or `fth` process; `ldc-fsw.scope` inactive; 8 threads uncapped (4.2 GHz); `~/ldc-project` clean at 5fc2c8a, image sha256 87764174…; `~/fth-campaign/rfr-input*` and `/mnt/sata/ldc-logs` not touched. Processes of the lane are in `~/comp/CameraManager/fth/pids.log`; killed by pid: 233502, 238043 (TERM) and 238143 (INT), the dry run c2 stopped for the round-2 changes; all others ended by themselves.
- 2026-12-03 RE-FREEZE: SDD Tests table regenerated between `fth:tests` markers by `fth render-sdd-tests` (12 tests, `--check` agrees); CM-1 to CM-3 stay in a hand-maintained table below it.

## Delta 2 design campaign (DESIGN lane only), 2026-12-10

- Campaign: `CameraManager`, child of the LDC project campaign "Delta 2"; approver `project-campaign`. Lane: DESIGN only; stops at the Approve SDD request. Session `devin-954be3a85c754492ab7dddd496fc1d43`.
- Skills source: lestarch-autobot/fprime `system-campaign-skills` @ 90bc32288f9c74bd11fd44349d9f40eb469e23ef. Project: lestarch-autobot/ldc-project `devel` @ 3a9c0cc9b17dd2b75d1c9575b08dbee77f8b5221. F Prime pin 433db6e24b6509130ff50ebf7d27920ab60b04e8. Base: `blackfly-design` @ 4ff9422eaa48abb45daa4290b598c99262f2acb9. Branch: `delta2/CameraManager`. Harness: fprime-testing-harness v0.1.29 (fb09828).
- The ask: `docs/ask.md` of the project, whole file with "Delta 2 to the ask". Task: twelve instances; tick at 10 Hz instead of 1 Hz with timeouts and start steps keeping their durations; an unfitted slot must not fail the deployment.
- Review bound: 3 rounds (source: prompt). Reviewers: requirements-review, design-review, architecture-review, design-principles-review, system-test-review Mode A; one separate session each. Records: `docs/design-record/delta2/` (reviews and the author's close of each round).
- Everything above this section is the record of earlier campaigns (ten slots, 1 s tick) and is not evidence for Delta 2.

### Changes of the design

- Requirements: changed REQ-CamMgr-013 (trace REQ-LDC-103), -018 (fault between `IMAGE_TIMEOUT` and two tick periods more, counted from the `ARM` step), -020 (Integration Test, trace REQ-LDC-112), -043 (while capturing, of receipt; trace REQ-LDC-103), -048 (within 1500 ms; trace REQ-LDC-103), -049 (Integration Test). Added REQ-CamMgr-050 (no camera: startup completes, idle, no event), -051 (slot number 0 to 11 reported), -052 (018 at every tick period), -053 (ticks do not cause a refused capture request or buffer), -054 (start the same at every tick period), -055 (open not completed in `OPEN_WAIT_MAX_MS` faults the slot). None removed.
- Model: no port, command, event, channel, parameter or record added or changed; comments only (slot range 0 to 11 in `CameraManagerTypes.fpp`; tick period on `schedIn`). `docs/design-record/sketch/check.sh` of the project against the pin: `fpp-check ok`.
- SDD: 3.2 (open and clear-halt made by the reader task, awaited at most `OPEN_WAIT_MAX_MS`), 3.5 (`MAX_SLOT` 11, `OPEN_WAIT_MAX_MS`, queue size rule asserted by `configure`, `tickPeriodMs`), 3.6 (`schedIn`: fault at tick N + 1), 3.7 (`ARM` step), 3.10, new 3.11 (slot without a camera) and 3.12 (tick period), section 7, tests.
- Test design: unit tests `ImageTimeoutAtTickPeriods`, `TicksBeforeArmNotCounted`, `StartIndependentOfTicks`, `TickFloodWhileBusy`, `OpenWaitBounded`, `ConfigureAsserts`, `UnfittedSlotStartup`, `UnfittedSlotStart`, `SlotRange` added to the list; `ImageTimeout` changed. Plan: 15 tests (L2-1 and L7-1 from the project's twelve-slot tests; L2-19, L2-21, L5-9 added; L5-2 judges the time of the image timeout), 10 planted faults; `fth verify-plan --sdd` ok, `fth render-sdd-tests --check` agrees.
- Not done in this lane (implementation, after approval): `CameraManagerCfg.hpp` `MAX_SLOT` 11 and `OPEN_WAIT_MAX_MS`; the `ARM` step, the fault at tick N + 1, the open and clear-halt in the reader task, the queue assertion of `configure`; the deployment's queue size 32 and `CAMERA_TICK_PERIOD_MS` 100; the unit tests of the list; test functions, `ldc.py`, known-answer tests and vectors of the plan; the checklist's design-stage pass (`fprime-checklist-design` runs after the SDD is approved; `docs/checklist.md` is that of the earlier campaign).

### Findings of the designer (for the project campaign)

- D2-1 conflict: the sketch gives each camera instance `queue size 10`; at a 100 ms tick the design needs 32 (SDD 3.12), because `captureIn` and `productRecvIn` assert on a full queue and up to 16 ticks arrive in a 1500 ms start slice or stop.
- D2-2 conflict: project tests L2-21 and L5-9 check an event `camera<n>.SlotFaulted`; CameraManager has no such event (the open failure is `CameraOpenFailed`, the slot fault event is `cameraCoordinator.SlotFaulted`). The component plan uses those.
- D2-3: REQ-LDC-112 (cameras on any subset of slots) is allocated to no element in `allocation.md`; REQ-CamMgr-020 and -050 are this component's part and trace to REQ-LDC-026 and REQ-LDC-017.
- D2-4: the allocation's "Delta 2" notes say the tick period changes from 1000 ms to 100 ms; `ACK_TIMEOUT`, the start budget and the stop limit are transport waits in milliseconds, not tick counts, so only the image timeout depends on the tick (SDD 3.12). `interface-rulings.md` says "timeouts and settle windows are tick counts"; for CameraManager that holds for `IMAGE_TIMEOUT` only.
- D2-5: the time of a failed USB3 open with no device is not bounded by the component (libusb enumeration); measured by `CM-3` in development.
- D2-6: REQ-CamMgr-020 and -050 trace to REQ-LDC-112, which `allocation.md` gives to no element.
- D2-7: the coordinator must send one slot at most four capture requests in 1500 ms (SDD 3.12); no interface ruling states it.
- D2-8: the component plan's L7-1 runs slot 0 at 1 frame/s (294 MB/s); the project's L7-1 keeps 3 frames/s, 343 MB/s with twelve slots, above the 300 MB/s of amendment A17. L2-1 (project's rates) is 431 MB/s, not measured.

### Delta 2 reviews

Reviewer sessions (one per agent, reused for the three rounds): requirements-review 64cbb4eee7cb40fb90673fc29c56c420; design-review d1e012a7d1ba4cff93819025ff52d5e9; architecture-review 7d534bc4f25244b58d429ff42a3dae07; design-principles-review c8d7b2758cb347c3982a1041c152f285; system-test-review (Mode A) 2ff477bfcd864c978daa1ea5a3e9067e.

| Round | Commit | Requirements | Design | Architecture | Design principles | Test design |
|---|---|---|---|---|---|---|
| 1 | 8468c42 | 5 must-fix | 2 must-fix | no-go, 2 must-fix | 1 must-fix | changes required, 5 must-fix |
| 2 | ae161a6 | passing, 0 | go, 0 | go, 0 | passing, 0 | approved with comments, 0 |
| 3 | 9e3ca88 | passing, 0 | go, 0 | go, 0 | passing, 0 | approved, 0 |

Open at the end of the loop (`docs/design-record/delta2/close-round-3.md`): one disagreement (`NOT_FOUND` status), one item for the approver (`IMAGE_TIMEOUT` in ms), three texts changed after round 3 and not verified by a reviewer.

### Delta 2, project gate 1 (rulings R-17 to R-37, ldc-project devel @f65568f)

The gate did not approve at 0b4367c and asked for one revision pass. fprime-devices `blackfly-design` is unchanged at 4ff9422 and ldc-project devel pins it there, so there is nothing to merge into `delta2/CameraManager`.

| Ruling | Effect on this component |
|---|---|
| R-17 | `MAX_SLOT` 11: as designed. |
| R-18 | no change: the model holds no stand-in of an `Ldc` type; its shared types are `Blackfly` types of its own (R-1). The model is checked with the project's `docs/design-record/sketch/check.sh`. |
| R-19, R-20 | CameraManager is not a critical component and gets no `stopIn`. SDD section 7: the shutdown command does not end the process and does not reach `stopReader`; row for a camera switched off while idle. |
| R-21 | queue size 32 set by the project: closes D2-1 once the topology carries it (`sketch/Capture.fpp` still has `queue size 10` at f65568f). |
| R-22 | the limit of four capture requests per 1500 ms is the coordinator's: closes D2-7; `captureIn` unchanged. |
| R-31 | no `NOT_FOUND` (closes the disagreement jpl:DR-4.4.6.4); `IMAGE_TIMEOUT` in ms; P1 to P4 accepted. The project corrects L2-21 and L5-9 and allocates REQ-LDC-112: closes D2-2, D2-3, D2-6 once done (not yet in `test/system/plan.json` and `allocation.md` at f65568f). |

Still open after the rulings: D2-8 (load of the project's L7-1 and L2-1; no ruling names it), the unmeasured open time of a fitted camera against `OPEN_WAIT_MAX_MS`.

Gate-1 review loop (records and closes in `docs/design-record/delta2/`, files `*gate1-round-*.md`, `close-gate1-round-*.md`):
round 1 at 2b4408c (five reviewers; the three texts changed after round 3 read by all), round 2 at ba7a6a2 (four reviewers), round 3 on the commit after this entry.
Changed by the loop: 3.2 hand-over made under the `m_reader` mutex; 3.4 `m_reader` row; section 7 idle-off row names both events; unit test `CameraLostWhileIdle` added, `OpenWaitBounded` edge case, `StartStepResent` traces to REQ-CamMgr-018; REQ-CamMgr-055 reworded (result not received when the wait ends).
Round 3 at 6144a15 (requirements, design, system test): no finding open in any lane (`close-gate1-round-3.md`).
Design-stage checklist pass (fprime-auto-checklist 0.2.15, clang-tidy analyzer) at 4626a2c: `docs/checklist.md` and `docs/checklist.json`; rows 1.1 to 1.6 decided YES, nothing left queued at the design stage. The tool's rows 1.7, 2.3, 2.10, 2.14, 2.16 led to three table-layout changes in the SDD (4626a2c), confirmed layout-only by the design reviewer (`review-design-design-review-gate1-verify.md`). Rows of sections 3 to 5 answered NO or UNCHECKED concern the existing C++ and the unit tests and are for the DEVELOPMENT lane.

Approve SDD gate, Delta 2: APPROVED at the delegated gate by the approver project-campaign (second project ruling, 2026-12-10), for the design at 524ed45. The design-needs-human-adjudication items are carried by the project to the human Approve SSDD gate. DEVELOPMENT is not started until the project session says so.
Rulings R-38 to R-41 (ldc-project devel 6efc122) read: none binds CameraManager (R-38 and R-39 concern `stopIn` of critical components and SystemManager, R-40 CameraCoordinator and ImageCatalog, R-41 the topology); CameraManager has no `stopIn`. The project-side items listed in the gate request (`Ldc/Types`, `NumSlots` 12, queue sizes, packets, plan corrections) belong to the base deployment.

## Twelve slots and the approved design, implemented (2026-12-11)

Asked by the project campaign after the human approved the unified SSDD (ldc-project devel a7f299b); integration found `Cfg::MAX_SLOT` 9 (project ledger P-29). The design pass of 2026-12-10 said twelve slots needed no code change: wrong, `MAX_SLOT` and the assertion of `configure` had to change.

- 9682307 [V]: `MAX_SLOT` 11; unit test `SlotBounds` (slot 11 captures, slot 12 asserts).
- 83727b0 [V]: the approved design that was not yet code: the `ARM` step (ticks queued during a start are not counted), image timeout raised by tick N + 1, `open()` and `streamRecover()` run in the reader task with a wait of `OPEN_WAIT_MAX_MS`, the reader closes the transport of a call the component gave up, `configure` asserts the queue depth of SDD 3.5. Unit tests of the SDD list added (99 in all).
- No port, command, event, channel, parameter or record changed. Slot masks are the coordinator's (U16, twelve bits used); this component holds none. The design has no mode flag and no session port for this component; none was added.
- Decided, not asked: `RandomCapture` modelled the timeout at tick N; it failed 2 of 75 runs with a time seed (five ticks in a row). The model now faults at tick N + 1, as the design says; the two failing seeds (389898, 386905) pass.
- Unit tests [V]: 99 passed, 0 skipped, gcc 11, project unit-test build. Coverage (`docs/coverage`): lines 97.6 % (2432/2493), functions 100 % (137/137), branches 79.5 % (1924/2419).
- Not run: CM-1 to CM-3 and every system test (no bench in this stretch). `OPEN_WAIT_MAX_MS` 1000 ms against the open time of a fitted camera is still unmeasured.
- Plan: history wording removed from titles and scope; tests unchanged. `verify-plan` reports no stimulus file for L2-19, L2-21 and L5-9: they are the project's tests and the project's harness holds them.

### Implementation reviews (separate sessions, bound 3 rounds)

Code review, session `e87b47ac4fa54f4598f913266fc9cb8a`; unit-test review, session `3bd020c220da4c8da8601bf0ffe7c8e9`. Both local only.

- Code round 1 (29f9b0c) [V]: No-Go, 2 must fix, 1 suggestion, 2 could fix. Fixed at b537b91: the clear-halt of the `RESET` step is alone in its message (CM-RESET-BUSY-BOUND: one message could take 2200 ms); `stopReader` waits `STOP_MAX_MS` for a handed call and then joins, and the destructor keeps the holding area of a reader it did not join (CM-STOPREADER-UNJOINED). The wall-clock deadline of the semaphore wait is stated in SDD 3.2 (CM-OPENWAIT-REALTIME).
- Code round 2 (b537b91) [V]: Go. One new could fix (CM-DTOR-UNJOINED-MEMBERS): answered by the sentence in SDD section 7 that the object must then outlive the process.
- Open, declined as could fix (decided, not asked): CM-WAITHOOK-FLIGHT (the unit-test call-back `m_waitHook` is a member of the flight class, null in flight); CM-ARM-STALE-SEQ (`ARM` is told from a step by `armPending` and the sequence, which increments at every start).
- Unit-test round 1 (29f9b0c) [V]: changes required, 1 must fix, 5 suggestions, 2 could fix, 1 future work. UT-R1-01 fixed: `RandomCapture` runs with `IMAGE_TIMEOUT` 2000 ms and half of its steps ticks, and asserts that the fixed seed reaches a timeout and a tick at the limit; with the tick-N defect planted it fails 5 of 5 runs. UT-R1-02: a guard releases the held calls when a block of `OpenWaitBounded` is left. UT-R1-03: the row says "after the wait". UT-R1-04: the USB case of `UnfittedSlotStart` asserts its one outcome and the row says it. UT-R1-05: `StampReadBack` reads every slot at every size. UT-R1-06: the renderer and the register model are tested at slot 11 and 12 in `SlotsDiffer`. Not done (could fix): UT-R1-07 death-test text and style, UT-R1-08 wall-clock upper limits. UT-R1-09 is recorded: `ProcessElevenInstances` passed with the optimized program on the development machine.
- Coverage after the fixes [V]: lines 97.5 % (2448/2511), functions 100 % (137/137), branches 79.6 % (1953/2453); 99 tests passed.
- Unit-test round 2 (341f1e3) [V]: changes required, 1 must fix, 1 could fix; every round-1 finding resolved or accepted as declined. UT-R2-01 fixed: `OpenWaitBounded` dispatches the start one message at a time and asserts that the message that calls `streamRecover()` makes no control write and no `streamReset()` and takes between `OPEN_WAIT_MAX_MS` and `BUSY_MAX_MS`; with the slice end removed from the code the test fails. UT-R2-02 fixed: `CameraManagerTestMain.cpp` written again from the SDD rows.
- Unit-test round 3 (c49ab33) [V]: approved with comments, no must fix open, no new finding; review closed. Open, declined as could fix: UT-R1-07 (death tests accept any death), UT-R1-08 (wall-clock upper limits in `OpenWaitBounded`); future work: UT-R1-09 (load tests skip without `CAMSIM_UT_BINARY`). Reviewer session `3bd020c220da4c8da8601bf0ffe7c8e9`. Coverage figures are those of 341f1e3: the flight code has not changed since.

## Release lane, twelve slots (2026-12-12): system-test package, off the bench

Asked by the project campaign: the package of the approved plan beside the component, verified off the bench, one Mode B review child, stop before the seed at "ready for bench". No bench use, no seed, no `fth deliver` in this section.

- Bases [V]: fprime-devices `release/CameraManager` from `blackfly-design` 4ac01eb; ldc-project `release/CameraManager` from `system-harness-final`. Skills lestarch-autobot/fprime `system-campaign-skills` 90bc322; F Prime 433db6e; `fth` of fprime-testing-harness ae6ae68 (v0.1.29-4-gae6ae68), the revision of the project's system harness.
- Decided, not asked: the package is generated from `system-harness-final` 7bf57d1, not 8bf6862. The branch moved while the package was built (`tests/ldc.py`, fault declarations, vectors); 7bf57d1 contains 8bf6862, its flight source is the same (the diff is `test/system` and `docs` only), and a package from the older harness would differ from the project's test functions it reuses (`test_helper_is_the_projects` fails). The first package (42d95b2, 8b84f45) and review round 1 were on 8bf6862.
- Package [V] (`test/system`): `plan.json` (15 tests: L0-1, L0-2, L2-1, L2-2, L2-3, L2-6, L2-19, L2-21, L3-1, L3-2, L3-4, L5-1, L5-2, L5-9, L7-1), ten planted faults (`mask_one_short`, `rate_four`, `rate_fourteen`, `gain_three`, `stop_one_slot_only`, `unfitted_not_enabled`, `saved_gain_one`, `ack_timeout_long`, `none_one_not_enabled`, `final_one_slot_off`), `bench.json` (the project's, naming its bench scripts; none copied). Every test is the project's test function of the same id, written by `gen_plan.py` with this plan's requirement marks; L2-21, L5-9 and L5-2 carry the added checks of the approved plan (`tests/cammgr.py`, six functions). No second test function was written.
- Flight defects [V]: none found; no flight source changed (`git diff 4ac01eb` outside `test/` and `docs/` is empty). Amendments to the approved plan: none.

### Off the bench [V unless marked]

Development machine, twelve simulators (`run-fsw.sh -n 12`), co-located ground system, limited profile. Two edits of `ldc_bench.py` were needed there and are in no pushed commit: `-n 12` for `-u 01908168`, and the read of `cpufreq` (absent on the machine).

| Check | Result |
|---|---|
| `fth verify-plan --tests --bench --sdd` | ok: 15 tests, 10 planted faults, 55 requirement rows; stimulus MATCH for every test |
| `fth render-sdd-tests --check` | agrees (15 tests) |
| Known-answer tests (`kat`) | 45 passed, none skipped |
| Dry run `d3` (package at e187364 on 7bf57d1) | 12 PASS, 3 FAIL: L3-2, L5-1, L5-2 |
| pytest == replay | equal for the 15 tests (verdict, failed list, declared checks) |
| `fth audit --tests` | no DIVERGENCE; replay sent exactly the recorded commands; the audit as a whole FAILED on flash provenance only (the machine is not the bench) |
| Mutation vectors (`vectors/check_vectors.py`) | 8 of 10 accepted; baseline refused (3 FAIL); exit 1 |
| Unit tests at this head | 99 passed; coverage lines 97.5 % (2448/2511), functions 100 % (137/137), branches 79.6 % (1953/2453), `docs/coverage` regenerated |

The three failures of the dry run, none of them a verdict on the unit:
- L5-2, `event camera0.ControlFailed count == 1`: with `ACK_TIMEOUT` 1 ms a simulator in slot 0 answers the first exchange in time and the start fails later (`CaptureStartNotAcknowledged`); the second sequence faults with `ImageTimeout` inside 4.9 to 5.3 s as planned. Needs the camera [I: that the camera yields `ControlFailed` is the approved plan's expectation from the earlier bench campaign].
- L5-1: its action puts the broken camera on slot 1; the fault bench only.
- L3-2: the product rows before and after the mode change differ by six files (2945 against 2939) and one sequence starts after SAFE to COMMAND [I: the store deletes products on the small disk of the machine while the test lists them; not looked at further, repeat on the bench].

Vectors: `fth vectors` cannot judge a plan whose checks live in the test functions, so `check_vectors.py` is the stand-in. Accepted (target FAIL with exactly its declared checks, each declared check holding in the baseline): `mask_one_short`, `rate_four`, `gain_three`, `stop_one_slot_only`, `unfitted_not_enabled`, `saved_gain_one`, `none_one_not_enabled`, `final_one_slot_off`. Not accepted:
- `ack_timeout_long`: its declared check `ControlFailed` already fails in the baseline of the machine, so no vector is stored (the planted run was made: L5-2 FAIL).
- `rate_fourteen`: L2-3 fails its two declared checks and also `slot 0 camera block ids continuous`, in two recordings (one and five breaks of the block id; `ImagesDropped` 0). At 15 frames/s the baseline has no break. [V] the simulator of slot 0 logged exactly the missing frames `LATE` with 0 bytes (`camsim-0.log`: 493, 567, 570 to 572, 575 to 576, 623 to 624) and did not send them, so the unit did not lose them. [I] why the simulator was late (the machine, or the unit reading slowly at this rate) is not known; to settle on the bench with the camera before the check is declared or the vector accepted. The vector is stored as recorded and the checker refuses it.
Both wait for the camera in slot 0 on the bench. The baseline is `d3`; the eight accepted vectors were recorded on 8bf6862 with the first package and replay to the same verdicts with the present test functions.

### Review, Mode B with step 3b (session `c9f02ae0d0c94ff4b34ad5ab8921fbf3`, local only)

- Round 1 (8b84f45) [V]: changes required, 4 must fix, 9 could fix. M-01 no vector: recorded as above. M-02 `unfitted_not_enabled` and `none_one_not_enabled` did not declare `SlotStates before START_CAPTURE: twelve slots IDLE`, which they fail (a slot out of the mask is DISABLED): declared; the vectors now show it. M-03 `cammgr.severity` read the name table: it reads the severity of the event rows of the record (`WARNING_HI`), with known-answer cases of a wrong and a mixed severity. M-04 `check_vectors.py`: the baseline must hold every plan test, a declared check must hold in the baseline, `collateral` removed, any failed check beyond the declared set refuses the vector.
- Could fix taken: C-03 (README), C-04 (the known-answer tests fail, not skip, outside the project clone or without `fth`), C-07 (DISABLED case), C-08 (tool revision above), C-09 (regenerated from 7bf57d1). Declined, plan matter of the approved plan, decided not asked: C-01 (lower limit 4.9 s of L5-2; the unit tests hold the tick-N defect), C-02 (REQ-CamMgr-050 judged on `CameraOpenFailed` only), C-05 (L5-2 does not set `IMAGE_TIMEOUT`; it is the project's test function), C-06 (fault bodies that do not test `test_id`; the plugin applies a fault to its drawn test only).

- Round 2 (277bb88) [V]: pass with must fix; M-02, M-03, M-04 fixed, nothing broken; acceptable as "ready for bench". Open: M-01 (the two vectors, bench) and M-05, new: the checker accepted a baseline with failed tests. Fixed: a baseline test that is not PASS refuses the baseline, so the stored one (L3-2, L5-1, L5-2 FAIL off the bench) is refused and the checker stays at exit 1 until the bench baseline passes fifteen of fifteen. The reviewer's objection to "the simulator skips": answered with the simulator log above.
- Round 3 (1710f4d) [V]: pass with must fix, ready for bench; the review bound is used. M-05 fixed. Open: M-01, bench only (below). New could fix, declined: C-13, `check_vectors.py <name>` exits 0 beside a refused baseline; only the run without names is the gate. The reviewer could not see the simulator log; the frames it names are the block ids missing in the stored record.
- Gates before any seed or draw, on the bench: baseline 15 of 15 PASS; the ten vectors recorded there against that baseline (the eight of the development machine are replaced), `check_vectors.py` exit 0; the cause of the late frames at 14 frames/s settled.

### Checklist and close-out

Implementation stage carried forward unchanged (52 YES, 13 NO, 3 N/A, 5 UNCHECKED); no close-out pass in this lane.

### Needs the bench (asked 180 minutes, granted budget 120) [I for the minutes]

Build and capped dry run of the fifteen tests (45 min); L5-2, L3-2 and L5-1 on the camera and the fault bench (in the dry run); the ten vectors against the bench baseline, with the cause of the late frames at 14 frames/s (45 min); CM-1 to CM-3, the open time of the fitted camera against `OPEN_WAIT_MAX_MS` 1000 ms and the twelve-instance load under the flight limits (30 min); rehearsal with a throwaway seed: draw, run, audit, unseal (60 min).

### Commands for the project (not run here)

In a campaign directory holding `uut` (the project clone) and `harness`, with `S=uut/lib/fprime-devices/Blackfly/CameraManager/test/system`:

```
fth manifest --uut uut --harness harness --repo fprime=uut/lib/fprime --repo fprime-devices=uut/lib/fprime-devices \
  --plan $S/plan.json --menu $S/faults-menu.json --bench $S/bench.json --tests $S/tests \
  --image Ldc_Deployment=uut/build-artifacts/Linux/Ldc_Deployment/bin/Ldc_Deployment -o manifest.json
fth deliver --uut uut --harness harness --repo fprime=uut/lib/fprime --repo fprime-devices=uut/lib/fprime-devices \
  --plan $S/plan.json --menu $S/faults-menu.json --bench $S/bench.json --tests $S/tests \
  --image Ldc_Deployment=uut/build-artifacts/Linux/Ldc_Deployment/bin/Ldc_Deployment \
  --rebuild-cmd 'sh -c ". $HOME/ldc-venv/bin/activate && fprime-util purge -f && fprime-util generate && fprime-util build -j8"' \
  --toolchain-json toolchain.json --sdd uut/lib/fprime-devices/Blackfly/CameraManager/docs/sdd.md \
  --dictionary uut/build-artifacts/Linux/Ldc_Deployment/dict/LdcTopologyDictionary.json \
  --ut-coverage uut/lib/fprime-devices/Blackfly/CameraManager/docs/coverage --dev-evidence dev-evidence -o rfr-input
```

Regenerated on `system-harness-final` 909aaca (`python3 gen_plan.py`, `fth planted-faults-menu`, `fth render-plan`) [V]: `plan.json`, `plan.md`, `faults-menu.json`, the fifteen test files, `cammgr.py` and `planted_faults.py` are byte-identical; the copy of `tests/ldc.py` gains helpers of project tests only (`thumbnails_held`, `video_spans`, `empty_span`, `frames_known`; `lost_unchanged` and `deleted_in_order` changed), none called by a test of this plan; `bench.json` gains the `thumbnails` action. `fth verify-plan` and `verify-stimulus` pass, known-answer tests 45 passed, `check_vectors.py` as before (8 of 10, baseline refused, exit 1). No dry run was repeated on this head [V]. If the project head moves again before the freeze, the same regeneration applies; the known-answer test `test_helper_is_the_projects` enforces it.

Bench budget set by the project session: 120 minutes, not 180. Decided: incremental build in an existing build directory of the box; the rehearsal starts as soon as the baseline is 15 of 15 and the ten vectors are accepted; the late frames at 14 frames/s are judged from L2-3 of the capped baseline record, with extra runs only if it fails there; CM-1 to CM-3 and the load figures come from the same runs where they can.

Bench state: not touched in this section.

### Bench (2026-12-13 01:27 to 03:28 UTC, 122 minutes of the 120 granted)

Tested head [V]: `ldc-project` e9cea52 with `fprime-devices` 16ec892, harness tool ae6ae68, private clone `~/comp/CameraManager/ldc-project` (sources carried as git bundles; no token on the box), incremental build, image sha256 e68a5a65e7151cc294ff0e9094b15a71f4948c417765312dbd09b2eb150441d1, manifest c4110519. CPU cap set with `sudo -S` and read back as 1,900,000 on the 8 threads before the first launch; rmem 33,554,432 left as found.

- Capped dry run `b1` (camera 01908168 in slot 0, simulators in 1 to 11, limited profile, 4 GB scope) [V]: 15 of 15 PASS; audit exit 0, runner == replay, no DIVERGENCE, flash provenance OK. L3-2: first product 0.51 s after process start, 6 of 6 ground files identical. L5-1: slots 1 and 2 FAULTED, slots 0 and 3 at 1.000 s with no gap. L5-2: one `ControlFailed`, `ImageTimeout` 5.053 s after `CaptureStarted` (window 4.9 to 5.3 s).
- Vectors [V]: ten of ten recorded on the bench (`v_<fault>`, one test each), each failing exactly its declared checks; with the baseline of `b1` `check_vectors.py` exits 0. They replace the development-machine vectors in `test/system/vectors`. M-01 of the Mode B review is closed by this.
- Late frames at 14 frames/s [V]: L2-3 of `b1` holds 900 products in the first 60 s, interval 0.0667 s, 939 block ids with no break; `rate_fourteen` fails its two declared checks only. [I] The losses seen off the bench were the slot-0 simulator of the development machine, not the unit. No extra run made.
- Rehearsal `h1` with a THROWAWAY seed (full profile; manifest, draw, run, audit, unseal, each exit 0) [V]: seal-id 866cdfa1, record 00e15fac; 14 PASS, 1 FAIL (L2-2), shown by the unseal as the planted fault detected; no DIVERGENCE, no human trigger. The seed was deleted. Not a record.
- Limits [V]: flight software's own memory peak 0.64 GB over the 10 boots of `b1` and of `h1`, no OOM kill (the scope's figure reaches the 4 GB limit by page cache); no `comQueue` drop. Camera 0 reported `CaptureStarted` 0.33 to 0.46 s after the coordinator's event over 15 starts, [I] so the open of the fitted camera is under 0.46 s against `OPEN_WAIT_MAX_MS` 1000 ms; the open alone was not timed. CM-1 to CM-3 were not run as separate runs (budget).
- Correction [V]: `fth manifest` refuses `--harness harness` (the tool's version is not in the image); the commands are `--harness uut/lib/fprime-devices --repo fprime=uut/lib/fprime --repo ldc-project=uut`, the rest as given above.
- Bench state left [V]: no flight software, simulator or ground process; CPUs at 4,200,000; rmem unchanged; the 12 run directories on `/mnt/nvme/blackfly-dp` and 12 on `/mnt/sata/blackfly-dp-alt` of this lane removed (584 GB free as at the start); bundles and temporary files removed; no `fth deliver`.
