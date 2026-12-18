# Campaign ledger — CamSim (CameraSimulator)

Campaign: `fprime-development-campaign`, id `CamSim`, child of the LDC project campaign. Approver: `project-campaign`. Lane: DESIGN only. Review bound: 3 rounds (campaign prompt). Reviews are inline and local.

Marks: [V] verified in a file or by a command in this session; [I] inference.

## Inputs

- [V] Skills: lestarch-autobot/fprime `system-campaign-skills` @ d488d245.
- [V] Ask and SSDD: lestarch-autobot/ldc-project `devel` @ aa3b9df3. Allocated: REQ-LDC-028, 029, 030, 031.
- [V] Base: lestarch-autobot/fprime-devices `blackfly-pathfinder` @ ad7ce9fb; pathfinder report, traces and generated register table read.
- [V] `campaign/CamMgr` did not exist on the remote when this lane ran. The CameraManager SDD was not read.
- [V] No bench access. No vendor file committed.

## Steps

| Step | Result |
|---|---|
| Requirements | 38 rows `REQ-CamSim-001` to `038` in `docs/sdd.md`; 001 to 004 are top-level and trace to the request, the others refine them |
| FPP design | not applied: ground-support executable, no FPP model (SSDD Inventory and Red flags) |
| Design | `## Design` of `docs/sdd.md`: process, socket protocol, control, stream, image, log |
| Test design | 33 unit tests in `### Unit-test list`; `## Tests` holds the module's integration tests WireComparison and ImageContent |
| Design-stage checklist | not created: `fprime-auto-checklist` works from an FPP module; none exists here (P10) |
| Language | C++14 in the F Prime style |

## Trace

Top-level rows REQ-CamSim-001 to 004 trace to the original request. They restate what the SSDD carried as REQ-LDC-028 to 031 until SSDD review iteration 2.

| Top-level requirement | Refined by |
|---|---|
| REQ-CamSim-001 accept every message | REQ-CamSim-005, 006, 012, 013, 014, 015, 016, 017, 018, 026, 027, 028, 029, 030, 032, 033, 034, 035, 036, 038 |
| REQ-CamSim-002 acknowledgements match | REQ-CamSim-007, 008, 009, 010, 011 |
| REQ-CamSim-003 unique image | REQ-CamSim-019, 020, 024, 025, 031, 037 |
| REQ-CamSim-004 slot, index, time visible | REQ-CamSim-021, 022, 023, 024, 025 |

## Review loops

| Loop | Reviewer | Rounds | must fix / could fix / open disagreements, by round | Final |
|---|---|---|---|---|
| Requirements | requirements-review, inline | 3 | 5/4/0, 1/1/0, 0/1/0 | 0 / 1 / 0 |
| Design | design-review, architecture-review, design-principles-review, inline, on the SDD design text (no FPP model) | 3 | 3/3/0, 2/1/0, 0/1/0 | 0 / 1 / 0 |
| Test design | system-test-review Mode A, inline | 3 | 3/1/0, 1/1/0, 0/1/0 | 0 / 1 / 0 |

SSDD review iteration 2 (re-review of what changed; inline, see below):

| Loop | Rounds | must fix / could fix / open disagreements, by round | Final |
|---|---|---|---|
| Requirements | 2 | 2/3/0, 0/0/0 | 0 / 0 / 0 |
| Design | 1 | 0/3/0 | 0 / 3 / 0 |
| Test design | 2 | 2/2/0, 0/0/0 | 0 / 0 / 0 |

The iteration asked for a reviewer distinct from the author where the campaign allows. This campaign's prompt forbids child sessions, so the reviews stayed inline.

Records: `docs/design-record/review-<phase>-<reviewer>-round-N.md`. All must-fix findings are closed in the SDD. Limit of an inline review: the author and the reviewer are one session; [I] an independent reviewer may find more.

## Proposals for the project gate

P1 to P13 are of the first DESIGN pass and use its row numbers and wording (add 4 to a REQ-CamSim number). Their state after SSDD review iteration 2 is in the next section.

| # | Proposal | Basis |
|---|---|---|
| P1 | The socket record format in `### Socket protocol` (8-byte header: magic, channel, kind, length; one record per USB transfer; RESET and HELLO records; Unix stream socket, default `/tmp/blackfly-camsim-N.sock`) is the socket side of CameraManager's transport interface. CameraManager's SDD adopts it, or the project gate names the differences and this SDD follows. | [V] SSDD: CameraManager's SDD defines the interface; [V] that SDD was not available |
| P2 | Simulator serial numbers are `9990000N`. All other identity values equal the capped camera's. | [I] CameraManager may select a device by serial |
| P3 | "Image index" in the stamp is the leader's block ID. It restarts at 0 when the stream is enabled again and has gaps after dropped frames, so it can differ from the product's image index. | [V] pathfinder report on block ID |
| P4 | "Capture time" in the stamp is the simulator's device clock (leader timestamp), not the product's capture time, which is system time at arrival (REQ-LDC-034). L2-5 and L7-1 read the time from the stamp. To compute an image again, the auditor reads slot, index and time from the stamp and takes format and geometry from the product. | [V] REQ-LDC-034; [I] the simulator cannot know the arrival time |
| P5 | Stamp characters are 70 pixels high or more, so images under 800 by 256 pixels cannot hold the stamp. System tests of simulator slots keep the image at or above that size. | [V] REQ-LDC-031 needs 64 pixels |
| P6 | Two slot images differ in at least 25 percent of pixels. The system requirement gives no number. | [I] |
| P7 | Nine simulators at full resolution and full rate move about 3.4 GB/s through sockets and render on nine cores. The plan's rates on simulator slots should be checked against the LDC box in BASE DEPLOYMENT. Not a simulator requirement. | [I] 9 × 15.75 × 24.5 MB |
| P8 | With `TriggerMode` on and a line source the simulator sends no frame. A slot faulted by "a trigger source that never fires" can therefore be shown on a simulator too. | [V] SSDD bench note uses the capped camera for this |
| P9 | REQ-CamSim-029 (no allocation after startup) traces to REQ-LDC-028 for want of a better parent; its source is the catalog coding rule. | [V] campaign prompt |
| P10 | No design-stage checklist file. The requirements and design rows that do not need an FPP model were covered by the three review loops. | [V] SSDD Inventory: checklist rows tied to an FPP model not applied |
| P11 | The device description zip is served only when a local copy is given with `--genicam-zip`. Without it, reads of the file are answered INVALID_ADDRESS and logged `UNMODELLED`, not `REJECTED`. CameraManager uses the static table and should not read the file. | [V] human ruling: static table, no vendor file committed |
| P12 | A valid command for an unmodelled address is logged `UNMODELLED`. For REQ-LDC-028 evidence, the project should count `UNMODELLED` lines with `REJECTED` lines: both must be zero in L2-4. | [I] |
| P13 | Rounded read-back of accepted values (for example exposure 1000 read as 997) is not modelled: the simulator reads back the written value. REQ-LDC-029 compares status and length only. | [V] pathfinder report |

## SSDD review iteration 2 (ldc-project devel @ 52d6573)

- [V] REQ-LDC-028 to 031 are removed from the SSDD; this SDD owns their content as REQ-CamSim-001 to 004. All earlier rows moved by +4.
- [V] No REQ-LDC id, bench host, mount, camera serial number, "capped" or "broken" remains in the SDD. The reference camera is named as the truth source.
- [V] The CameraManager SDD (`campaign/CamMgr` @ 6c9a15b) uses this SDD's socket record format: P1 is closed.
- [V] Its product metadata holds `blockId` and `cameraTimestamp`. ImageContent compares the stamp with them: P3 and P4 are settled inside this component. P12 is now the pass rule of both integration tests.
- [V] The register table now holds every exposed feature (`campaign/regtable`); the feature count left Table 1.

| # | Proposal | Basis |
|---|---|---|
| P14 | `test/int/reference/start-stop.trace`, CameraManager's control trace of one capture start to stop on the reference camera, is recorded once in DEVELOPMENT and committed as test data. Until then REQ-CamSim-002 is checked against the earlier recorded traces only. | [V] no such trace exists; [I] it needs CameraManager built and bench time |
| P15 | The two integration tests run in a test deployment with CameraManager instances. The project names that deployment; this module supplies the tests and the stamp reader. | [I] |
| P16 | Rows of the system plan that still start, kill or read simulators use this SDD's startup arguments, log verdicts and stamp; the system plan no longer verifies any REQ-CamSim row. | [V] SSDD `## Tests` at 52d6573 still cites removed ids for L2-4 to L2-6 |

## Plan names

The simulator has no commands, events or channels. No name of the system plan was changed. The former system tests L2-4 and L2-5 are this module's WireComparison and ImageContent.

## Gate

Approve SDD: handed to the project campaign. DEVELOPMENT not started.

## Independent review, round 1 of 3

Reviewer: a separate session. Records: `design-record/review-independent-req-round-1.md`,
`review-independent-design-round-1.md`, `review-independent-plan-round-1.md`. Totals (must fix /
could fix): requirements 6 / 6, design 5 / 6 and one routed, test design 6 / 6. Requirements are
now REQ-CamSim-001 to 042.

| Finding key | Answer | What changed |
|---|---|---|
| req-set-inconsistent:REQ-CamSim-020+REQ-CamSim-021 | closed | 020 holds at full size, outside the stamp box; small sizes in the out-of-scope table |
| req-not-verifiable:REQ-CamSim-015 | closed | 015 names leaders leaving, with no frame waiting |
| req-set-gap:"stand-in for the cameras" | closed | new 039, 040 and Table 9 (5 frames/s; nine instances 0.4 to 2.0 frames/s) |
| req-set-no-fault-coverage:socket/ack-backlog | closed | new 041: four unsent acknowledgements, then the connection closes |
| req-set-no-fault-coverage:startup/os-error | closed | 031 and 025 extended |
| req-set-no-fault-coverage:control/length | closed | Table 3 rows: length mismatch answered as recorded; over-long gives no answer (P18) |
| req-not-verifiable:REQ-CamSim-001 | closed | 001 names control messages and the reset record; test AllParameters |
| req-unclear:REQ-CamSim-023 | closed | whole milliseconds; Integration Test added |
| req-set-inconsistent:REQ-CamSim-004+REQ-CamSim-022 | declined | 004 is the owned top-level text; 022 is its measurable part |
| req-set-out-of-scope:REQ-CamSim-033 | declined | row kept; memory is stated in the Resources table |
| req-unclear:Introduction/datasheet | declined | vendor guide is not cited in this public repository; model and firmware are named |
| req-set-gap:"mirroring the existing hardware behavior" | closed | waiver cites the request clause |
| design-intent-mismatch:Image/stamp-width | closed | line 2 has nine index digits: 13 characters, 780 pixels; margins stated |
| design-intent-mismatch:Image/slot-difference | closed | 020 at full size; mascot path clear of the stamp box |
| design-margin-erosion:Process/cpu-budget | closed | Resources table with targets and measurement; per-frame copy removed; `LATE` log line |
| design-intent-mismatch:Socket server/output-queue | closed | queue of four acknowledgements; worst delay one record |
| design-intent-mismatch:Stream/in-flight-frame | closed | RESET abandons the frame at the next record boundary; 042 |
| design-margin-erosion:Process/memory | closed | one buffer; Resources table; outside the flight software's memory group |
| design-intent-mismatch:Image/recompute-time | closed | time reaches pixels through the stamp text; `cameraTimestamp` is the source |
| design-intent-mismatch:Socket server/second-client | closed | accepted and closed, no HELLO |
| design-fprime-anti-pattern:Socket server/sigpipe | closed | `MSG_NOSIGNAL`; `EPIPE` is a disconnect |
| design-scope-creep:Startup arguments/tmp | declined | default kept: CameraManager's SDD uses it; `--socket` overrides it |
| design-intent-mismatch:External References/pins | closed | pinned to `blackfly-design` @ 2c1a25a and skills @ 5b5e110 |
| design-needs-human-adjudication:CameraSimulator | proposal P17 | |
| plan-by-construction:ProcessFrameRate | closed | leader arrivals on the client's clock; 1, 5 and the highest rate |
| plan-wrong-fail:WireComparison/frame-after-stop | closed | `LEADER` log line; the rule forbids a leader after the stop acknowledgement |
| plan-gap:throughput | closed | ProcessFiveHz, ProcessNineInstances |
| plan-gap:in-flight-frame | closed | StopMidFrameRestart |
| plan-deployment:test/int | closed | the `Ldc` deployment, all slots on the socket transport; command names listed (P15 revised) |
| plan-constants:sizes | closed | three Test sizes named; reference images looked at by a person before checksums are stored |
| plan-unverified:WireComparison/trace-absent | closed | not run and reported unverified; recording parameters stated |
| plan-gap:REQ-CamSim-001/all-parameters | closed | integration test AllParameters |
| plan-gap:ImageContent/slot-0 | closed | ten instances, slots 0 to 9 |
| plan-gap:ProcessSlowClient/nine | closed | nine frames and whole frames asserted |
| plan-constants:ProcessLogFailure | closed | `/dev/full`; missing directory and over-long path |
| plan-no-fault-menu:test/int | declined | proposal P19 |

Proposals added:

- P15 (revised): the integration tests run in the `Ldc` deployment with all ten slots on the socket transport. The project builds it.
- P17: CameraSimulator stays a process and not a component, as the SSDD rules. The design as a whole is for the gate.
- P18: a command longer than 1024 bytes, or a read count above 1012, gets no answer. The reference camera was not measured for these.
- P19: no planted-fault menu for the integration tests of a test-support program.
- P20: Table 9 takes its rates from the system plan (0.4 to 2.0 frames/s on nine slots, 5 frames/s on one). The processor and memory figures in the Resources table are targets, measured and reported in DEVELOPMENT; they do not stop development.
- P21: the stamp's index is the block ID modulo 10^9.

## Independent review, round 2 of 3

Records: `design-record/review-independent-{req,design,plan}-round-2.md`, against `06b434a`.
Totals (must fix / could fix): requirements 0 / 6, design 1 / 3 and one routed, test design 2 / 4.

| Finding key | Answer | What changed |
|---|---|---|
| design-intent-mismatch:Image/slot-difference | closed | 037 and MascotPresent hold from 1920 by 1200; `k` and box height stated; out-of-scope row corrected |
| plan-wrong-fail:AckBacklog | closed | stream write blocked first; four commands stay open, the fifth closes |
| plan-wrong-fail:StopMidFrameRestart/block-id | closed | the stream enable bit is cleared and set before the start |
| req-not-verifiable:REQ-CamSim-015/window | closed | mean over 10 s |
| req-set-inconsistent:REQ-CamSim-023+Table 7 | closed | block ID modulo 10^9 |
| req-not-verifiable:REQ-CamSim-025 | closed | nonzero only if the file cannot be written |
| design-intent-mismatch:Socket server/unsent-ack | closed | "unsent" defined |
| design-intent-mismatch:Stream/late-vs-camera | closed | `LATE` is a simulator fault; the run is not valid evidence |
| plan-constants:AllParameters | closed | rule: default plus one increment, next enumerated value |
| plan-constants:ProcessFrameRate/duration | closed | 10 s, mean, highest rate read back |
| plan-environment:ProcessNineInstances/1.9GHz | closed | frequency limit recorded; above 1.9 GHz not for record |
| req-set-inconsistent:REQ-CamSim-004+REQ-CamSim-022, req-set-out-of-scope:REQ-CamSim-033, req-unclear:Introduction/datasheet, design-scope-creep:Startup arguments/tmp, plan-no-fault-menu:test/int | declined | as in round 1 |
| design-needs-human-adjudication:CameraSimulator | proposal P17 | unchanged |

- P22: the whole mascot is required only in images of 1920 by 1200 or larger.

## DEVELOPMENT lane, desk part

Gate 1 passed by the project campaign. Skills read at `system-campaign-skills` @ 5b5e110.
Built and tested on the development machine against nasa/fprime 433db6e. Nothing ran on the
bench. No seed was requested and nothing ran for record.

### Results

| Item | Result |
|---|---|
| Unit tests | 44 of 44 pass with the optimized program (`CAMSIM_UT_BINARY`): the 38 of the approved list plus `ReferenceImages`, `AcquisitionModes`, `QueueDrops`, `StopAckOrder`, `TriggerModeOnWhileAcquiring`, `ProcessLongFrame`. The sanitizer build alone: 42 pass, the 2 load tests skipped |
| Coverage | 96 percent of lines (1341 of 1394), 75 percent of branches (1128 of 1496); target 95 percent of lines. `docs/coverage/` |
| Static memory, default configuration | 78.7 MB address space at startup (73.4 MB image buffer); 4.0 MB resident before a client connects; program file 344 kB |
| Resident memory, full-size BayerRG8 | 27.9 MB an instance, 251 MB for nine |
| Processor-heavy path | sending one full-size frame: 12.5 ms on a 2400 MHz virtual processor |
| Processor share | 6.3 percent of one thread at 5 frames/s; 14.3 percent of one thread for nine instances at the Table 9 load |
| Integration tests | written in `test/int/`; their checks pass offline (`test_checks_offline.py`); not run: they need the `Ldc` deployment |

The coverage figures are of the sanitizer build, which runs every test but the highest rate
of `ProcessFrameRate`. The measurements are of the optimized build. The machine reports
2400 MHz, above the 1.9 GHz of Table 9: the figures are not for record.

### Design changes made in DEVELOPMENT, proposals for the project gate

- P23: the Table 9 rates of nine instances (0.4 to 2.0 frames/s) are below the 1 frame/s
  minimum of the reference camera's `AcquisitionFrameRate`. The simulator keeps the camera's
  limit. `ProcessNineInstances` sends one software trigger per frame. CameraManager must do
  the same, or use `ExposureTime`, to reach those rates on the real camera too. For the project.
- P24: an `AcquisitionStart` within 100 ms of the `AcquisitionStop` that ended an acquisition
  is acknowledged 60 ms later. Taken from the reference camera's start-stop-ordering trace;
  `TraceReplay` fails without it. The two numbers are fitted to one trace [I].
- P25: `AcquisitionMode` `SingleFrame` and `MultiFrame` end the acquisition by themselves.
  The SDD did not say so; the register is in the generated table and CameraManager can set it.
- P26: the register table is now the 142-feature one of branch `campaign/regtable` @ bf327cd,
  which CameraManager's model is generated from. The table on `blackfly-pathfinder` has 109;
  with it 34 CameraManager parameters would be `UNMODELLED`. 33 features have no measured
  power-up value: they power up as zero with no range check. A register snapshot of the
  reference camera for them is needed before `WireComparison` can cover them. For the project.
- P27: `AllParameters` no longer asks for a `FRAME` line. Its rule (every enumeration to the
  next entry) turns the trigger mode on with a line source, so no frame comes. It asks for an
  accepted `AcquisitionStart` instead. Three parameters keep their default because their range
  holds one value: `BANDWIDTH_RESERVE`, `OFFSET_X`, `OFFSET_Y`.
- P28: the processor budgets of the Resources table are exceeded (12.5 ms a frame against 10;
  14.3 percent against 11). The cost is the copy of 24.5 MB into the socket. No frame was late
  or dropped. Budgets kept, measurement reported, as the human ruled.
- P29: the tests are built with the address sanitizer, whose program is several times slower.
  Timing tests take the optimized program from `CAMSIM_UT_BINARY`. Without it the highest rate
  of `ProcessFrameRate` is reported as not run.
- P30: the `EXIT` log line counts records refused at the socket (bad header, cut short) in
  `rejected`, with the refused commands.
- P31: the trigger source enumeration values are the table's: `Software` 31, `Line0` 0.
- P32: the reference pictures of `ReferenceImages` were looked at by the author only. A person
  should look at `test/ut/reference/slot-N.png` before they count as approved.
- P33: `ProcessFiveHz` and `ProcessNineInstances` are skipped without `CAMSIM_UT_BINARY`. A
  sanitizer run of `ProcessFiveHz` logged one `LATE` frame; a load measurement of that build is
  no evidence. The unit-test result of record is the run with the optimized program.
- P34: A read count of 1013 to 1024 bytes is answered with 1012 bytes, and above 1024 with
  0x8002. The approved Table 3 said "no answer; not measured". Making the code follow that row
  broke `TraceReplay`: the reference camera's recorded trace answers such reads. Table 3 and
  `NoAnswerTable` now follow the trace. This answers code-review finding
  `correctness:RegisterModel::read/read-count-above-1012-answered` by a design change, not a
  code change.
- P35: New exit status 4 for a failed wait on the sockets (it was 0). A write takes effect
  before its acknowledgement is queued, so no leader follows the acknowledgement of a stop.
  TriggerMode set during an acquisition ends the free-running frames. An output pass that
  ends at its 64-record limit is continued without waiting for input. New unit tests
  `StopAckOrder`, `TriggerModeOnWhileAcquiring`, `ProcessLongFrame` (44 in all).
  The loop serves the connected client before it accepts: a client that leaves and connects
  again at once is not refused as a second client (`BadRecord` failed once that way).
- P36: `tools/gen_registers.py` refuses any input but the register table of
  `campaign/regtable` @ bf327cd, by SHA-256; the checksum is in the generated file's header.
  The JSON itself is not copied into this directory.

## Code review, round 1 of 3 (separate reviewer session, local only)

Reviewed commit d28f2c2 against 28425ba. Records: `design-record/review-code-*-round-1.md`.
Totals: 12 must fix, 26 could fix, nothing catastrophic.

| Finding key | Answer | What changed |
|---|---|---|
| correctness:CameraCore::afterWrite/trigger-mode-on-while-acquiring | closed | TriggerMode set ends the free-running frames; test `TriggerModeOnWhileAcquiring` |
| correctness:Simulator::pump/frame-stalls-after-64-records | closed | a pass that ends at its record limit is continued without waiting; test `ProcessLongFrame` fails without the fix (stopped after 109 records) |
| correctness:CameraCore::handleCommand/leader-after-stop-ack | closed | the write takes effect before its acknowledgement is queued |
| correctness:RegisterModel::read/read-count-above-1012-answered | disagree, SDD changed | the recorded trace answers such reads (`TraceReplay` fails otherwise); Table 3 corrected (P34) |
| operational:Simulator::run/poll-failure-exits-zero | closed | exit status 4 (P35) |
| test-quality:StopEndsFrames/harness-does-not-pump-on-ack | closed | harness takes stream records right after each acknowledgement; test `StopAckOrder` |
| test-quality:NoAnswerTable/read-count-row-not-tested | closed | counts 1012, 1013, 1024, 1025 tested against the corrected Table 3 |
| test-quality:StreamTests/trigger-on-and-long-frame-untested | closed | the two tests above |
| test-quality:LoadTests/five-hz-and-nine-instances-not-as-specified | closed | reader pinned to threads 0 to 3, instances pinned, mean leader interval within 2 percent checked; a failed pin ends the child with status 126 |
| test-quality:SlotsDiffer/not-full-size-per-format | closed | all six formats at full size |
| stale-doc:sdd/startup-probe-logged-refused | closed | SDD sentence corrected |
| maintainability:gen_registers.py/default-input-does-not-reproduce-table | closed | input pinned by SHA-256 (P36); regeneration gives the committed table |

Could-fix taken: exit-status causes in the SDD; `ReferenceImages`
named in the SDD; `-DFPRIME_PROJECT_ROOT` in the build comment; `count_frames` ignores
DROPPED and ABANDONED lines; the reason for the function-static objects in `Main.cpp`;
checked `setrlimit` and `sched_setaffinity` in the test harness. The other could-fix items
are declined for this delivery: none changes behaviour CameraManager sees. Decimal-only
arguments are declined: `--pixel-format` takes the hexadecimal PFNC code.

## Checklist rows the tool marks NO (implementation stage)

The analyzer judges the code as an F Prime component. Each row was read; what stays is stated.

| Row | Finding | Disposition |
|---|---|---|
| 2.7, 5.4 | no sequence diagram, no typed ports, no dictionary | not an F Prime component (P17); the SDD has the message sequence as text and tables |
| 3.3 | six loops without a fixed counter | each is bounded and says so in a comment: a binary search over 437 rows, copies that advance by at least one byte, a skip of at most two transfers |
| 3.7 | `simulator` and `options` function-static in `main` | kept: the 73 MB image buffer and the state must not be on the stack; one instance for the process |
| 3.16 | `rgb` not checked in `inkColour` | fixed: `FW_ASSERT` added; the row is YES at f5557c7 |
| 3.17 | functions over 10 lines without an assertion | kept: they return a status or a bool to the caller |
| 3.27 | divisors `periodNs`, `period` | `periodNs` is `FW_MAX(.., 1)`; `period` is 96 + 16 × slot, assertion added |
| 3.28 | indexes `m_queueHead`, `rowPhase`, `powerUpOffset` | `m_queueHead` is kept modulo the depth; `rowPhase` is 0 or 1; `powerUpOffset` comes from the generated table, whose size the constructor asserts |
| 3.34 | numbers in the leader and trailer layout | kept: byte offsets of the USB3 Vision leader and trailer, each beside its field name |
| 3.35, 5.1 | `snprintf` | kept: it formats the message log into a fixed buffer; a host process has no F Prime events |
| 3.36 | `char`, `int` in `main`, `argv` and text | kept: the types the C library and `main` fix |
| 3.37 | static analysis | the sum of the rows above |
| 5.3 | hardware run | close-out stage; the simulator runs on the host only |

## Code review, round 2 of 3 (separate reviewer session, local only)

Reviewed at 4fb20f1 by the same separate session. Result: 0 must fix, 25 could fix (20 carried
from round 1 and declined above, 5 new), nothing catastrophic. All 12 round-1 must fix are
verified closed; the read-count design change (P34) is accepted. The review loop ends here;
round 3 is not needed. Records: `docs/design-record/review-code-*-round-2.md`.

| New could fix | Answer | What changed |
|---|---|---|
| stale-doc:sdd/table3-read-count-row-cites-wrong-trace | closed | Table 3 names `03-gencp-status`, the counts measured (1013, 4000), and the 1024 boundary as a design choice |
| maintainability:test/int/__pycache__/compiled-files-committed | closed | files removed; `test/int/.gitignore` added |
| test-quality:NoAnswerTable/read-count-cut-not-asserted | declined | `TraceReplay` compares the 1013 answer byte for byte; 1024 is not measured |
| test-quality:ProcessNineInstances/interval-follows-test-triggers | declined | rates below 1 frame/s need software triggers (P28); CPU time per frame and `LATE` lines are the simulator's own measures |
| operational:Simulator::run/exit-status-4-untested | declined | a `ppoll` failure cannot be caused from outside the process without a test seam; judged by reading |

## System bench (LDC stage 2)

- Found on the LDC bench: `CameraManager` raised `ParameterLocked` for ExposureTime, Gain and AcquisitionFrameRate on every simulator start, because the simulator's flags registers kept their power-up locked bit. Fixed in `RegisterModel::recompute` (lock follows ExposureAuto, GainAuto, AcquisitionFrameRateEnable); unit test `Control.ModeLocks`; SDD in step. 44 unit tests pass on the bench host.
- [V] 2026-12-02, LDC bench (fallback installation), project `ldc-project` at 51b5f4b with this library at 6ebe5f0, capped dry run d8 (1.9 GHz, 4 GB scope; not a record): nine simulator processes on slots 1 to 9 through the 29 project tests (28 PASS; L7-1 FAIL on storage load and the memory check, project findings F1 and F3, not on the simulator). Unit tests on the development computer: lines 96.6 %, branches 77.4 %.

## Component system-test package (RELEASE lane, LDC bench, 2026-12-03)

Package: `test/system` (plan `plan.json`/`plan.md` from `gen_plan.py`, `bench.json`, `tests/`, `bench/`, `kat/`, `vectors/`, README). Unit under test of the manifest: `ldc-project` at 5fc2c8a (this library at 9706f37), image `Ldc_Deployment` sha256 87764174…1077 (the system image), `blackfly-camsim` sha256 4f6dce50…f028. Tooling `fth` 6446a47. Campaign directory on the bench `~/comp/CameraSimulator/fth` (`uut` = copy of `~/ldc-project`, `comp` = clone with these tests, `harness`). No flight or simulator source changed.

Decisions [V unless marked]:
- CS-D1: the plan has four tests: L0-1 (image identity, nine simulators start) and the three integration tests of the SDD as L2-1 WireComparison, L2-2 AllParameters, L2-3 ImageContent. The file checks of `test/int` (`camsim_checks.py`, its offline tests) moved to `test/system/bench` and `test/system/kat`; `test/int/camsim_integration_test.py` is replaced by the tests of the plan; `test/int/all_parameters.json` stays the list of the 69 values.
- CS-D2: needs-bench item P14 done: `test/system/bench/reference/start-stop.trace` is CameraManager's control trace of one capture start to stop on the reference camera (USB, serial 01908168, slot 0), 188 exchanges, sha256 d72d1340…8466. The SDD still names `test/int/reference/`; the file is where the package reads it. L2-1 compares the simulator against this file and against the trace of slot 0 dumped in the same test.
- CS-D3: the trace comparison keeps command, address, length, status, GenCP status and pending count of each exchange; the measured wait is not compared.
- CS-D4: every simulator of one run appends to one log per slot. The log checks read from the last `START` line on (the simulator of this boot); known-answer test `test_last_start_keeps_newest_process_only`.
- CS-D5: L0-1 does not ask for a message in the simulator logs: the flight software opens a camera at capture start, so a started simulator that was not captured has none. The other three tests ask for one message or more.
- CS-D6: the stored product holds `Blackfly.PixelFormat` in 4 bytes; `read_product` reads 4 (it read 1 in `test/int`, which gave pixel counts of 1099511627777). Known-answer test in step.
- CS-D7: `fth planted-faults-menu --max-count 1`: three tests carry a planted fault and the tool wants four for two.
- CS-D8: `fth vectors` cannot judge this plan (checks live in the test functions); `vectors/check_vectors.py` is the project's stand-in.

Amendments (to the reviewer for confirmation):
- CS-A1 (L2-2 stimulus): three of the 69 "next entry" values of `all_parameters.json` are refused by the simulator, as its SDD says (Table 3, Limits), GenCP status 0x8002: `PIXEL_FORMAT BayerGB8` (not one of the six rendered formats), `TEST_PATTERN Increment` and `SHUTTER_MODE Rolling` (not available at power-up). The test sends `Mono8`, `SensorTestPattern` and `Global` (the default, the only entry). `kat/test_all_parameters.py` holds the test equal to the file but for these three.
- CS-A2 (L2-2 checks): `event cameraCoordinator.SlotFaulted count == 0` is not a check of L2-2. The 69 values turn the trigger mode on with a line source, so the simulator sends no frame (P8) and the flight software faults the slot after its image timeout (run d3: `ImageTimeout: No image for 5000 ms after 0 images`, `SlotFaulted` 1), as it shall. The check stays in L0-1, L2-1 and L2-3. Added to L2-2: `event camera1.ParameterRefused count == 0`.
- CS-A3: the planted faults declare the log check (`... no REJECTED ... line`, which also asks for one message) among their failing checks: a simulator that is not captured gets no message.

Findings (not fixed: the simulator and the flight software are frozen at 5fc2c8a):
- CS-F1 [V], REQ-CamSim-002, L2-1 FAIL: on the same request sequence the reference camera gets 188 exchanges and the simulator 162 (run d3, both dumped in one test; the committed file gives the same result). The 162 exchanges of the simulator are all in the camera's trace, in order, each equal in command, address, length, status and GenCP status. The camera's trace holds 26 more reads, each the value register that follows a flags register (0x000C24A8, 2408, 2428, 28E4, 2904, 2924, 2944, 24C8 twice, 2504, 2524, 2468, 2484, 2814, 2804, 3024; 0x00108408, 8434, 8424, 8554, 8544, 8574, 8564; 0x000B0488; 0x002A0004, 0028). [I] the simulator answers these flags registers as not available or locked where the camera answers available, so CameraManager skips the value read. The two trace checks are kept and fail; no message is rejected and the capture runs (6 frames).
- CS-F2 [V], L2-2: of the 69 values, 36 are not written to the simulator: CameraManager reports `ParameterLocked` ("feature locked or unavailable") 36 times in the test (TriggerActivation, BalanceRatio, the AutoExposure limits, ColorTransformation, Saturation, Sharpening, DefectCorrection and others). No parameter is refused, the AcquisitionStart is accepted and no log line is a fault, so L2-2 passes by its SDD criterion; "every parameter set off its default" reached the simulator for 33 values only. [I] partly the same cause as CS-F1, partly real dependencies (automatic-exposure limits with ExposureAuto off). Not measured on the reference camera.
- CS-F3 [V]: `AcquisitionFrameRate` at the fixture's value was refused (0x8002) in runs before CS-A1 was complete; not seen in d3.

Bench facts [V]: 4 GB scope, 8 threads at 1.9 GHz while testing. Unit tests re-run on the development computer at 5fc2c8a (library 9706f37, sanitizer build): 42 pass, 2 load tests skipped (they need the optimized program); lines 1346/1394 (96.6 %), functions 86/89, branches 1087/1391 (78.1 %).

### Review round 1 (system-test reviewer, Mode B with step 3b, local) and the changes it caused

Verdict of round 1 on 424f2ed: not ready; 6 must fix, 6 should fix, 3 could fix. The four vector replays matched; no divergence. Changes [V], all in `test/system`:

- M1 (the 69 values are not shown to reach the simulator): L2-2 has the check `event camera1.ParameterLocked count == 0`. It fails with 36 (run d4): finding CS-F2, now a FAIL of L2-2. No accepted list: see CS-F4 for what the reference camera does.
- M2 (identity of the simulator): new bench action `camsim_provenance` (program file of each simulator pid and its sha256, sha256 of the simulator file of `uut`, `git describe` of `uut/lib/fprime-devices`). L0-1 checks the `LibraryVersions` event against that describe string and the program files against `SIMULATOR_SHA256` of `tests/camsim_sys.py` (4f6dce50…f028). CS-D9: `fth manifest --image blackfly-camsim=…` is refused (the file carries no describe string, and `--no-version-check` would also drop the check of `Ldc_Deployment`), so the pin is the constant in the tests directory, which the manifest hashes. If the re-frozen build gives another file, the constant is changed with it (an amendment of that freeze).
- M3 (character height computed, not measured): `read_stamp` measures the run of rows of the first text line that hold a light pixel; known-answer tests draw pictures of full and half height. Measured on the bench: 224 pixels (5320 pixels wide, dot 32).
- M4 (CS-A2 left L2-2 without a check of the expected fault): L2-2 waits 8 s (image timeout of the flight software 5000 ms) and checks `event camera1.ImageTimeout count == 1`, `event cameraCoordinator.SlotFaulted count == 1` and `simulator log of slot 1: no FRAME and no LEADER line`. CS-A2 as amended: SlotFaulted is 1 in L2-2, 0 elsewhere. L2-1 has `event camera1.ImageTimeout count == 0`.
- M5 (frame structure claimed from the simulator's own log): L2-1 reads the first and last stored product of slot 1 (`camsim_products`) and checks pixel bytes == width x height x bits of the pixel format / 8 (24472000 = 24472000). [I] CameraManager stores a product only from a frame received whole; leader and trailer fields are not read apart by this package (unit tests of the simulator and of CameraManager hold them).
- M6 (named checks without known-answer tests): `kat/test_camsim_sys.py` tries every check of `tests/camsim_sys.py` with passing and failing rows; picture checks have tests that draw with the checker's font and need no simulator. 24 tests pass with `CAMSIM_BINARY`, 15 pass and 9 skip without.
- S1: the log check is two checks: no problem line; one MSG line or more (not in L0-1, CS-D5). CS-A3 withdrawn: the planted faults name the MSG check.
- S2: a log row holds the wall clock time of its `START` line and whether the pid runs; the START check wants the time not older than 15 s before the start of the flight software of this restart.
- S3: CS-A1 stays; SDD and `all_parameters.json` are not changed here (the library source and `test/int` fixture are frozen with the image; `SHUTTER_MODE Global` is the default, so 68 of 69 values are off default). For the re-freeze: bring the fixture and SDD Table 3 in step.
- S4: unreadable product files give an `unread` row and fail the product checks; a log line without a time (a crash message) is a problem line; the restart row holds the memory peak `stop-fsw.sh` printed (none = it stopped nothing).
- S5: each check is declared once (plan metric or `check`); expected verdicts regenerated.
- S6: ABS holds `ControlFailed == 0` of camera0 to camera9 and `ControlTraceDumpFailed == 0` of camera0 and camera1; L2-1 checks the AcquisitionStart of slot 1 from its control trace: pending once or more, success, waited 250 ms or less (179 ms in c0).
- C1 not done (budget): the three planted faults fail by absence; the known-answer tests hold the value branches. C2: version strings compared whole inside the brackets. C3: comment corrected.

Finding added:
- CS-F4 [V] (development run c0, capped, L2-2 sent to the reference camera, slot 0, instead of the simulator): the camera refuses `DecimationHorizontal` 2 (`ParameterRefused: REFUSED, GenCP status 8002`) after one `ParameterLocked` (IspEnable); CameraManager stops there, the capture does not start (`SlotFaulted`, `NO_SLOT_AWAITED`). The simulator on the same 69 values: 0 refused, 36 locked, capture started. So the simulator neither refuses what the camera refuses nor accepts what the camera would be written; the list of `all_parameters.json` cannot be applied whole to the camera it was read from. [I] binning 2 with decimation 2 is not a legal pair on the camera. Simulator source frozen: not fixed.
- CS-F2 restated [V]: L2-2 FAIL, `ParameterLocked` 36, 33 values written (d4). The other checks of L2-2 hold (0 refused, capture started, AcquisitionStart accepted, no frame, one image timeout, one slot fault).

Runs after the changes [V], capped at 1.9 GHz, 4 GB scope: d4 (all four tests): L0-1 PASS, L2-1 FAIL (CS-F1, two trace checks), L2-2 FAIL (CS-F2, one check), L2-3 PASS; `fth audit --tests`: ok, runner == replay, no DIVERGENCE. Mutation runs n1, n2, n3: each planted fault fails its target on every declared check; `vectors/check_vectors.py`: 4 ok.

### Review round 2 and the reference camera's state

Verdict of round 2 on b9ae6e3 [V]: ready for the human gate; 0 must fix, 2 should fix, 3 could fix. CS-A1, CS-A2 as amended, the withdrawal of CS-A3 and CS-D9 confirmed. Replays equal the expected verdicts, no divergence.

- N1 (should fix; done): in the baseline vector the reference camera stored 2660 x 2300 pictures (6118000 bytes), the simulator 5320 x 4600 (24472000 bytes). Cause [V]: development run c0 (CS-F4) sent the 69 values of L2-2 to the camera; it took the binning value before it refused the decimation, and the camera keeps values over a restart of the flight software (it is not power-cycled). Channels of camera0 against run d3: also `TriggerDelay` 172 for 55.
  - Restored [V] by development runs c2 (`ISP_ENABLE False`, `WIDTH 5320`, `HEIGHT 4600` to camera0, then a capture: 24472000 bytes per image) and c3 (`TRIGGER_DELAY 55.0`): every channel of camera0 then equals run d3 but the sequence number. Run c1 (width and height written without a capture after them) did not change the picture size. These commands are not in the package.
  - Plan: entry gate "the reference camera of slot 0 is in its power-up configuration"; L2-1 has the check `first stored product of slot 0 and of slot 1: one width and height` (`same_size`, known-answer tests). The planted fault of L2-1 names it.
  - CS-D10: no test of the package writes a parameter to the camera of slot 0; a development run that does restores it and shows it with L2-1.
  - The trace comparison did not depend on it: 188 exchanges with either geometry (d4, d5).
- R1 (should fix; for the re-freeze): SDD Table 3, `all_parameters.json` and the stimulus of L2-2 differ in the three values of CS-A1. Not changed here: the fixture and the SDD are frozen with the image.
- R2 (could fix; not done): 9 known-answer tests need `CAMSIM_BINARY` (the simulator program) and skip without it. On the bench with the program: all pass.
- R3 (could fix; not done, as C1): the planted faults fail by absence.
- R4 (could fix; done): `_bracketed` splits the bracketed list and asks for the value as a member; known-answer test with two libraries.

Runs after these changes [V], capped at 1.9 GHz, 4 GB scope: d5 (all four tests): L0-1 PASS, L2-1 FAIL (CS-F1: 188 against 162 exchanges, two trace checks; the size check holds, both 5320 x 4600), L2-2 FAIL (CS-F2: `ParameterLocked` 36), L2-3 PASS; `fth audit --tests` ok, runner == replay, no DIVERGENCE. Mutation runs p1, p2, p3 and the vectors: see the next entry.

Vectors [V]: baseline = d5, single-fault = p1, p2, p3; `vectors/check_vectors.py`: 4 ok (each planted fault fails its target on every declared check, the size check among those of L2-1). Known-answer tests on the bench with the simulator program of the frozen build (sha256 4f6dce50…f028): 24 pass.

### Review round 3, rehearsal and hand-off of the release lane

- Review round 3 on cf596e5 [V]: ready for the human gate; 0 must fix, 1 should fix (R1, for the re-freeze), 3 could fix (R2, R3, N2). The plan amendment of N1 (entry gate and size check) and CS-D10 confirmed; R4 closed. Three rounds, the limit.
  - N2 (could fix; not done): the size check does not see another drifted value of the reference camera (the `TriggerDelay` 172 of run c0). The entry gate names the whole configuration; a comparison of the configuration channels of camera0 and camera1 in L2-1 is the stronger check, for the re-freeze.
- Rehearsal r2 with a throwaway seed [V], capped at 1.9 GHz, 4 GB scope, in order `fth manifest`, `draw`, `run`, `audit`, `unseal` (`~/comp/CameraSimulator/fth/rfr/r2`, script `reh.sh`): manifest d68f8d98 (sha256 d68f8d98d500f72e17a59f2a88725c076a198815d3fbf89ac04de134019ed306), record 9cf54348, seal 9dad2559; `fth run` exit 0, `fth audit` ok (runner == replay, no DIVERGENCE), `fth unseal` exit 0, the seed file read and deleted.

  | Test | Expected | Runner | Auditor | Outcome |
  |---|---|---|---|---|
  | L0-1 | PASS | PASS | PASS | nominal |
  | L2-1 | PASS | FAIL | FAIL | not covered by the draw: CS-F1 (188 against 162 exchanges), human triage |
  | L2-2 | FAIL | FAIL | FAIL | planted fault `parameters_not_started` detected (5 checks) |
  | L2-3 | PASS | PASS | PASS | nominal |

  Without the planted fault L2-2 fails on `ParameterLocked == 0` (CS-F2, run d5). A run for record of this package gives two FAIL that need the human: CS-F1 and CS-F2, both of the frozen simulator.
- Image [V]: `Ldc_Deployment` sha256 87764174…1077 (the system image); simulator program sha256 4f6dce50…f028.
- Coverage [V]: unit tests at 5fc2c8a as above (lines 1346/1394, 96.6 %). System, from the project's instrumented run c2 of the system plan (not of this plan), the nine simulators' counters, sources `Blackfly/CameraSimulator/*.cpp, *.hpp`: lines 1098/1344 (81.7 %), functions 83/86, branches 676/1300 (52.0 %). `fth dev-campaign` not run for it (gcovr on the stored counter files).
- Checklist: state of `fprime-checklist-implementation` carried forward unchanged; close-out not run.
- Delivery: `fth deliver` not run (the tool pins tests only from a tree the image carries; the image is frozen at 5fc2c8a; see `Ldc/TimeSync/docs/ledger.md`). No package, so `fth verify-package` has nothing to verify (`rfr/r2` is a run directory: refused, as expected). After the re-freeze, from a campaign directory with `uut` = the project clone at the re-frozen commit (built), `harness` = fth 6446a47, `S=uut/lib/fprime-devices/Blackfly/CameraSimulator/test/system`:
  - `fth manifest --uut uut --harness harness --repo fprime=uut/lib/fprime --repo fprime-devices=uut/lib/fprime-devices --plan $S/plan.json --menu $S/faults-menu.json --bench $S/bench.json --tests $S/tests --image Ldc_Deployment=uut/build-artifacts/Linux/Ldc_Deployment/bin/Ldc_Deployment -o rfr-input/manifest.json`
  - `fth deliver --manifest rfr-input/manifest.json --plan $S/plan.json --menu $S/faults-menu.json --bench $S/bench.json --tests $S/tests -o rfr-input` then `fth verify-package rfr-input` (options of `deliver` as in the project's delivery; `bench.json` reads the tests from `comp/`: make `comp` a link to `uut`).
  - Runner: `sudo sh uut/test/system/bench/flight-limits.sh cap`; `fth draw --manifest rfr-input/manifest.json --seed-file <seed> --run-dir rfr/<id>`; `fth run --run-dir rfr/<id> --manifest rfr-input/manifest.json --plan $S/plan.json --bench $S/bench.json --tests $S/tests`; `fth audit` with the same arguments; `fth unseal --plan $S/plan.json --run-dir rfr/<id> --manifest rfr-input/manifest.json --seed-file <kept seed>`; `flight-limits.sh uncap`. Before it: `SIMULATOR_SHA256` of `tests/camsim_sys.py` equals the sha256 of the re-frozen `blackfly-camsim` (CS-D9), and the entry gate of the reference camera.
- Bench left [V]: no deployment, simulator, ground or `fth` process; `ldc-fsw.scope` inactive; 8 threads uncapped (4.2 GHz); `~/ldc-project` clean at 5fc2c8a, image sha256 unchanged; `~/fth-campaign/rfr-input*` and `/mnt/sata/ldc-logs` not touched. The reference camera is in its power-up values (d5). Processes of this lane are in `~/comp/CameraSimulator/fth/pids.log`; each ended by itself, none killed.

## CameraManager release lane, 2026-12-03: findings CS-F1, CS-F2, CS-F4 resolved

Full record with evidence: `Blackfly/CameraManager/docs/ledger.md`, section "Release lane". Summary:

- CS-F1 [V]: simulator defect, fixed (26ef1ba power-up values of the registers the first snapshot did not hold, from a full read of camera 01908168 after `DeviceReset`; 5d6d046 `AutoExposureControlPriority` availability follows `ExposureAuto` and `GainAuto`). Unit tests `Control.PowerUpFlagsOfUnsnapshottedFeatures`, `Control.SelectorEntryRegisters`, `Control.PriorityAvailability`; 14 of 14 `Control`/core tests pass.
- CS-F2 [V]: the camera itself locks 26 of the 69 values with the rest of the list set; the manager is right. The simulator's share went with CS-F1.
- CS-F4 [V]: the list is wrong for a real device: the camera refuses 8 of its values (GenCP 0x8002).
- CS-A4 (amendment of L2-2 AllParameters; confirmed by the system-test reviewer of the CameraManager lane, round 1, on condition of this record): the test sends the 32 values camera and simulator both write with no `ParameterLocked` and no `ParameterRefused`; the 37 others are named by reason in `test/system/tests/l2_2_not_sent.json`. Checks unchanged. Plan purpose and SDD Tests row changed to say so: a plan change for the human gate.
- CS-F5 (open, simulator): `AutoExposureExposureTimeLowerLimit` (refused by the simulator) and `AasRoiOffsetX`, `AasRoiOffsetY`, `AasRoiWidth`, `AasRoiHeight` of entry Ae (locked on the simulator) are taken by the camera with the list's other values. Not fixed: the camera's rules behind these ranges and locks were not measured. SDD section on the register table names them as a limit. They are not sent by L2-2.
- Pinned simulator sha256 (`tests/camsim_sys.py`): cca20fb800dbd0bd566607234f9c954f007638bef4297d350b375c0565f24331 (bench build of 5d6d046).
- Dry run d7 (capped 1.9 GHz, 4 GB scope, development clone at 5d6d046, not a record) [V]: L0-1 PASS, L2-1 PASS (188 exchanges, equal to the stored trace and to slot 0), L2-2 PASS, L2-3 PASS; audit ok, replay equal to pytest. This replaces the standing FAIL of L2-1 and L2-2 of the earlier runs.

### Vectors re-recorded (CameraManager lane, review finding R1-2)

The vectors recorded before CS-A4 and the fixes of CS-F1 no longer described the package (old parameter list, old simulator). All four are replaced: baseline = dry run d7 (L0-1, L2-1, L2-2, L2-3 PASS); `simulator_not_captured`, `parameters_not_started`, `slot_nine_disabled` from development runs n1 to n3 at fprime-devices cb87bfd (image sha256 20297549…96cf, simulator cca20fb8…4331, capped bench; not records). `check_vectors.py`: 4 ok, exit 0 [V]. This replaces the "4 ok" entry above, which held for the earlier list only. KATs: 15 pass, 9 skipped (need the simulator binary of a build) [V].
- 2026-12-03 RE-FREEZE: CS-F5 left OPEN (project ruling 4): the fix is not minimal, since the camera rules behind the range of `AutoExposureExposureTimeLowerLimit` and the lock of the four `AasRoi*` registers were not measured and a model-first change would encode a guess; no test sends these values. SDD Tests table generated between `fth:tests` markers (4 tests, `--check` agrees).
- 2026-12-04 RF-2 (project ledger, second freeze): the optimised build of the project (Release, `-O2`) gives another simulator program: sha256 293efd274256073f10537c01cbb535731fd8d5d98d1c15e51c85261b31677dc1 (two bench builds, equal). `SIMULATOR_SHA256` of `tests/camsim_sys.py` is that value now, and the four vectors are recorded again on the optimised image 9f1fbceb…5e98, capped: baseline = development run e1 (L0-1, L2-1, L2-2, L2-3 PASS, audit ok), `simulator_not_captured`, `parameters_not_started`, `slot_nine_disabled` = runs n1 to n3; expected verdicts unchanged; `check_vectors.py` 4 ok [V]. The run directory needs `comp` as a link to `uut` (as the delivery entry above says).
- 2026-12-05 FIFTH FREEZE (project ledger, same date, RF-4): `bracket` is a fixed wait of 3 s (sized to the 1 Hz tick of the Health packet), not a wait for one more Health sample: that sample could arrive while `send` returned and was then not counted (reviewer must-fix, same race as the project's L5-7). Plan step text changed; commands and checks unchanged. The `Health samples` check judges only that the packet flows. CONFIRMED in round 2.
- 2026-12-08 SEVENTH FREEZE (project ledger, same date, S7-1): the mascot's place shows time and index (requester's wish). SDD first: REQ-CamSim-043 (left edge = `floor(t · (W − S + 1) / 10000)`, `t` = leader timestamp in ms modulo 10000: one crossing per 10 s, wraps, the same for every slot) and REQ-CamSim-044 (top edge = `T + floor(n · (H − S − T) / 15)`, `n` = block ID modulo 16: one step down per image, wraps, below the stamp box); the image-content text and the unit-test table follow. Code: `ImageRenderer::mascotBox` takes the timestamp; the triangle path is gone; the dirty-rectangle redraw is unchanged in structure. Unit tests MascotTimePlace, MascotIndexPlace, MascotRedraw at 1920 x 1200 and 5320 x 4600; the ten reference images and `checksums.txt` regenerated (the mascot moved). No flight component changed. The simulator program changes, so `SIMULATOR_SHA256` of `tests/camsim_sys.py` and the four vectors still name the sixth-freeze program at this entry: they are renewed on the seventh-freeze build, in a later entry, before the package is delivered (until then the identity check of the package fails on the new simulator).
- 2026-12-08 measured, capped, project development run m1: a simulator at 5320 x 4600 BayerRG8 and 15 images/s delivered 941 frames in 62.7 s over its socket, 0 dropped, 1 late, 38 ms of processor time per frame. The rate holds at the simulator; the losses of that run were at the image drive (project ledger S7-2).
- 2026-12-08 work in progress pushed, the seventh freeze NOT made (project ledger S7-9, HOLD by the project campaign). `SIMULATOR_SHA256` of `tests/camsim_sys.py` = 78a4d6cf83da81b10b4739a1088bc3c8c7f717a0dfd55de1b80c0f6afe0f1c4e, the simulator of the optimised development build (bench scratch commit a410c83 of the project); the four vectors recorded again on it, capped: baseline = development run e7 (L0-1, L2-1, L2-2, L2-3 PASS, audit ok), `simulator_not_captured`, `parameters_not_started`, `slot_nine_disabled` = runs n1 to n3; expected verdicts unchanged; `check_vectors.py` 4 ok [V]. To be confirmed on the frozen clean-clone build (renewed if that program differs). Code review: round 2 PASS (session 9ca97abed03946c28fec1c43507187db).
- 2026-12-11 twelve slots (project ledger P-29; asked by the project campaign after the human approved the unified SSDD). 9682307: `SLOT_COUNT` 12, mascots and backgrounds of slots 10 (mushroom, crosses) and 11 (anchor, sawtooth), `--slot` 0 to 11, serial `999000NN` with a two-digit slot (slots 0 to 9 keep their serials). No broken-camera behaviour added. Then: SDD, load test `ProcessElevenInstances` (eleven simulators beside the camera of slot 0), system plan, bench action `restart_twelve_simulators` (`run-fsw.sh -n 12`), enable mask 0xFFF, 66 pairs in L2-3, known-answer tests over twelve slots.
- 2026-12-11 unit tests [V]: 49 passed, 2 skipped in the instrumented build (load tests); with the optimized program `ProcessElevenInstances` passed on the development machine (4 threads, 2.4 GHz, not for record): 13.9 to 15.4 ms of processor time per frame, mean spacing within 1 ms of each period. Coverage: lines 96.6 % (1353/1401), functions 85/86, branches 74.5 % (1154/1549). Known-answer tests 23 passed, 1 skipped.
- 2026-12-11 NOT done, for the release lane on the bench: `SIMULATOR_SHA256` of `tests/camsim_sys.py` is the hash of the ten-slot program and must be set to the program built on the bench; `vectors/baseline` and `vectors/slot_nine_disabled` were recorded with ten slots and fail `check_vectors.py` until recorded again; the reference pictures and the load figures of the SDD for eleven instances are not measured on the box.

## Release lane on the integrated head, 2026-12-12 (off the bench)

Project `release/CameraSimulator` from `system-harness-final` 8bf6862; fprime-devices `release/CameraSimulator` from `blackfly-design` 4ac01eb (the component branch held nothing more: no merge). Tooling: `fprime-testing-harness` ae6ae68 (the revision of the system harness). All of this ran on the development machine (8 threads, uncapped, no camera), the deployment started by `run-fsw.sh -n 12` with the co-located ground system: every slot a simulator, slot 0 included. The LDC box was not touched. Development runs, none a record.

- CS-D11 (decision): the package was already at twelve slots (29f9b0c); no test, check or planted fault changed. Changed: the pinned simulator program, the bench adapter's product listing, the vectors, the README.
- `SIMULATOR_SHA256` = 55dd576c76c82500b7afe9b62e8371e336386406be18f0e595fee583c29a508d, the program of the development machine's build (1a6885c). It is to be set to the program of the bench build before the rehearsal, and again at the freeze (CS-D9).
- Bench adapter (ab0fcc1): stored products are listed by the project's `ldc_bench.store_files` (session directories and staging) in place of the old `b*/Dp_*.fdp` pattern, which found no product on this head. Without it L2-1 and L2-3 failed on "no product" (run v1).
- `fth verify-plan` with tests, bench, SDD and dictionary [V]: ok, stimulus MATCH for the four tests (1, 8, 35, 3 sends), 39 plan commands resolve. Known-answer tests: 24 passed [V].
- Dry run v3 at fprime-devices 36f3c82 (image sha256 50eb5cfe…5f7c) [V]:

  | Test | Verdict | Note |
  |---|---|---|
  | L0-1 | PASS | |
  | L2-1 | FAIL | three checks that need the camera of slot 0, absent here: trace of slot 1 == trace of slot 0 (0 against 188 exchanges), one width and height of slots 0 and 1, `SlotFaulted` == 0 (1: slot 0 answers as a simulator, not as the camera of the test's configuration). The simulator's trace equals the stored `start-stop.trace` of the reference camera (188 exchanges). Needs the bench. |
  | L2-2 | PASS | |
  | L2-3 | PASS | twelve slots, 66 pairs |

  `fth audit --tests`: replay sent exactly the recorded commands, runner junit == replay per test, no DIVERGENCE. The audit as a whole reports FAILED on one line only: flash provenance, "debugger serial devin-box is not the bench serial devin-ldc" (`bench.json` names the box; not changed for the development machine).
- Vectors [V]: baseline = run v2 (verdicts as v3); `simulator_not_captured`, `parameters_not_started`, `slot_nine_disabled` = runs q1 to q3, each `fth run --plant` of the one target test at ab0fcc1. `check_vectors.py`: 4 ok, exit 0. Each planted fault fails every declared check, and none of the declared checks fails in the baseline. Limit of these vectors: the baseline holds the three L2-1 checks above as failing, so the L2-1 vector does not show that they pass without the fault; recorded again on the bench.
- Tooling deviation: `fth run` refuses `--fth-allow-partial` as a pass-through, so a single-test planted development run cannot be made with the CLI. Runs q1 to q3 used a wrapper outside the repository that calls `fth.cli.main` with the pass-through filter off (development only; the judged path, plugin and tests are unchanged, and `check_vectors.py` replays each record independently).
- Unit tests and coverage at this head [V]: 49 passed, 2 skipped (load tests, optimized program only); lines 1353/1401 (96.6 %), the figures of `docs/coverage` (unchanged, not regenerated). System coverage: not taken.
- Checklist: implementation stage carried forward unchanged; close-out not run.
- Needs the bench (hardware or flight limits): L2-1 against the camera of slot 0 and its entry gate; `SIMULATOR_SHA256` of the bench build; the four vectors capped; reference pictures and load figures of eleven instances (SDD); capped dry run; rehearsal with a throwaway seed.

### Review of the twelve-slot package, round 1 (separate reviewer, Mode B with step 3b), 2026-12-12

Verdict: stage 2 not closed, 2 must fix, 3 should fix, 3 could fix; no plan amendment required; harness mechanics sound (no tautological check, no swallowed status, slot mapping equal to `run-fsw.sh`, 24 products and 66 pairs in L2-3).

- T1 (must fix), CORRECTION of the section above: "every slot a simulator, slot 0 included" is wrong. Off the bench L0-1, L2-1 and L2-2 ran in the bench configuration: slot 0 configured as the USB camera 01908168, which is absent on the development machine (slot 0 faults, its control trace has 0 exchanges, no simulator in slot 0), simulators in slots 1 to 11. Only L2-3 ran twelve simulators. README and the `vector.json` sources say so now.
- T2 (must fix, needs the bench): the baseline holds three L2-1 checks as failing (trace of slot 1 == trace of slot 0, one width and height, `SlotFaulted` == 0), so the L2-1 vector cannot show that the fault introduces them. Not closable off the bench: the baseline and the three vectors are recorded again on the bench with the camera, first thing after the capped dry run. Open until then.
- T3, T4 (should fix), done: the three fault vectors are now runs of the whole plan by the CLI as it is, `fth run --plant TEST=FAULT` (development runs f1 to f3 at bcb8d4b), four tests each; the wrapper outside the repository is no longer used by anything committed. `check_vectors.py` compares the three untouched tests of each vector with the baseline: 4 ok [V]. In each vector only the target test differs from the baseline. `fth audit` of a planted development run reports the plant and a command difference (the replay of the audit carries no plant); such a run is never a record.
- T5 (should fix), done: the README's "known results" named CS-F1 and CS-F2, both closed on 2026-12-03; it now says none open and what fails off the bench.
- T6 (could fix), done: the comment of `SIMULATOR_SHA256` no longer says "built on the bench".
- T7 (could fix), CS-D12 (decision), not done: a provenance check of the simulator of slot 0 in L2-3 and a check on `DROPPED`/`ABANDONED` log lines would be plan amendments. The program of slot 0 is the same file the manifest pins and L0-1 checks for slots 1 to 11; lost frames are judged by the project's system tests. Left for the human gate.
- T8 (could fix), partly done: known-answer cases added for a product whose header names another slot and for one pair missing of three. Twelve-slot execution without `CAMSIM_BINARY` stays skipped where the program is absent.
- Dry run v4 after these changes, at fprime-devices 32b2b55 (image sha256 2fa1e68b…7ce8, simulator 55dd576c…508d unchanged) [V]: L0-1 PASS, L2-1 FAIL (the same three checks that need the camera of slot 0), L2-2 PASS, L2-3 PASS; `fth audit --tests`: replay sent exactly the recorded commands, runner junit == replay per test, no DIVERGENCE; FAILED on the flash provenance line only (development machine is not the box). Known-answer tests 24 passed [V].

### Review round 2, 2026-12-12 (same reviewer, at c7130a4): ready for the bench

T1, T3, T4, T5, T6 closed. T2 stays must fix and open, accepted by the reviewer as not blocking the stop before the bench: it closes when the bench baseline shows L2-1 with no failed check and `simulator_not_captured` is recorded against that baseline, before the manifest of the rehearsal. T7 open (CS-D12, human gate; the reviewer confirms both amendments if taken). T8 open in part. No new finding, no plan amendment. Remaining: 1 must fix (T2, bench), 0 should fix, 2 could fix.

Order on the bench once granted (about 120 minutes): clone and optimised build in `~/comp/CameraSimulator/ldc-project`; `SIMULATOR_SHA256` set to that build's `blackfly-camsim`; `flight-limits.sh cap`; clean capped dry run; baseline and three whole-plan vectors (T2); reference pictures and load figures of eleven instances; rehearsal with a throwaway seed (draw, run, audit, unseal); uncap, stop, remove the store directory on `/mnt/nvme`.

Delivery, by the project after its freeze, not run by this lane (campaign directory holding `uut` = the project clone, `harness` = fprime-testing-harness ae6ae68, `S=uut/lib/fprime-devices/Blackfly/CameraSimulator/test/system`):

```
fth manifest --uut uut --harness harness --repo fprime=uut/lib/fprime --repo fprime-devices=uut/lib/fprime-devices \
  --plan $S/plan.json --menu $S/faults-menu.json --bench $S/bench.json --tests $S/tests \
  --image Ldc_Deployment=uut/build-artifacts/Linux/Ldc_Deployment/bin/Ldc_Deployment -o rfr-input/manifest.json
fth deliver --manifest rfr-input/manifest.json --plan $S/plan.json --menu $S/faults-menu.json --bench $S/bench.json --tests $S/tests -o rfr-input
```

`SIMULATOR_SHA256` of `tests/camsim_sys.py` must equal the frozen build's `blackfly-camsim` before the manifest (CS-D9).

### Bench slot, 2026-12-12 22:03 to 22:39 UTC (granted by the project session; sole actor; 36 of 120 minutes)

- Set-up [V]: the directories of the first lane were moved aside inside this lane's directory (`ldc-project.5fc2c8a`, `fth.5fc2c8a`); own clone `~/comp/CameraSimulator/ldc-project` copied from the development machine (no token on the box), harness `ldc-channel-recv` @ ae6ae68 in `~/comp/CameraSimulator/fth/harness`, used with `PYTHONPATH` (the shared `~/ldc-venv` holds 6446a47 and was not changed). Build with `fprime-util generate -f`, `fprime-util build -j6` and the target `blackfly-camsim`.
- Simulator hash [V]: `blackfly-camsim` of the bench build is 9e93b9a4b31c707b86046a6add4a9b3fc72a7659ac2837374525dcbb16222ef2, the same in three builds (project ebbda00, 927d61b); `SIMULATOR_SHA256` set to it (ccbf8d5).
- Limits [V]: `flight-limits.sh cap` under `sudo -S`, read back 1900000 on 8 threads before the first run; 4 GB scope of `run-fsw.sh`. Every run below was capped.
- Store: decision. The project bench script names the store of a run (`/mnt/nvme/blackfly-dp/r<time>`, alternate `/mnt/sata/blackfly-dp-alt/z<..>`) and is not this lane's to change; the six directories of this lane's runs were listed as they appeared and removed by name afterwards (about 2 GB each; the six empty alternates with `rmdir`).
- T2 closed on the bench [V]: baseline b1 (project ebbda00, image 806391e0), camera 01908168 in slot 0: L0-1, L2-1, L2-2, L2-3 PASS, no failed check, audit ok (runner == replay, command parity, flash provenance OK). Whole-plan vectors m1 `L2-1=simulator_not_captured`, m2 `L2-2=parameters_not_started`, m3 `L2-3=slot_nine_disabled`: each fails its own test only (10, 5 and 5 checks), the other three pass. `simulator_not_captured` now flips both trace comparisons (reference trace and camera of slot 0) and the picture-size comparison with slot 0, against a baseline where they hold. `check_vectors.py`: 4 ok. Committed 0626d4e. The audit of a planted development run reports the plant and the command parity as FAILED, as it must.
- CS-F1 and CS-F2 of the first lane do not show at this head [V]: the control trace of the simulator equals the reference trace (188 exchanges) and L2-2 passes.
- Load figures of eleven instances, capped, optimised program of the bench build, unit-test executable of the development machine [V]: `ProcessFiveHz` passed, 300 frames, mean spacing 200043 us, 55.0 ms of processor time per frame, 27.7 MB resident; `ProcessElevenInstances` passed, mean spacing within 0.6 ms of each period (416.7 ms to 2.5 s), 36.8 to 47.7 ms of processor time per frame, 27.7 MB resident each. Not a limit finding: both tests pass. The reference pictures were not looked at by a person in this slot (P32 stays open for the human gate).
- Capped dry run d1 at the frozen tests (project 927d61b, fprime-devices 0626d4e, image 950e327db62b56664c20c37c704053f0c96ad2fd2c3e066a83ac3e2af84e33a7) [V]: four PASS, audit ok, 16 checks OK, no DIVERGENCE.
- Rehearsal t1 with a throwaway seed (16 bytes of `/dev/urandom`, deleted by the tool) [V]: manifest 19583986, sha256 1958398679c82a20e2315988c5835205f141d3393a3ec8f7941b1e1e0ca8c92f; seal-id 8d56e1fe; record 770283e2; draw, run, audit (ok, 16 OK), unseal: L0-1 PASS, L2-1 PASS, L2-2 FAIL = planted fault detected, L2-3 PASS; 0 human triggers. In `~/comp/CameraSimulator/fth/rfr/t1`.
- Limit findings: none. Flight defects: none.
- Pids recorded in `~/comp/CameraSimulator/fth/pids.log` (b1 315738, m1 317308, m2 318830, m3 320221, load test 321877, d1 322403, t1 323796); nothing was killed, every process ended by itself.
- Bench left [V]: uncapped (8 threads at 4200000), `ldc-fsw.scope` inactive, no process of this lane, ports 8090/50000/50010 closed, NVMe 37 % (333 G) as found, `rmem` values untouched.
- For the project after its freeze: `SIMULATOR_SHA256` must equal the `blackfly-camsim` of the frozen build (9e93b9a4… if built on the box as above); then the manifest and deliver lines above. The image path is `uut/build-artifacts/Linux/Ldc_Deployment/bin/Ldc_Deployment`.

### Review round 3, 2026-12-12 (same reviewer, at 69cf35d, off the bench): T2 closed

The reviewer confirmed T2 closed from the committed baseline and vectors (baseline: four PASS, slot 0 started as `usb:01908168`, its trace of 188 exchanges equal to slot 1's and to the reference; `simulator_not_captured`: 10 checks of L2-1 fail, the other tests pass; `check_vectors.py` 4 ok). No new finding, no plan amendment. Remaining: 0 must fix, 0 should fix, 2 could fix (T7 for the human gate, CS-D12; T8 remainder). The reviewer did not verify the bench runs themselves (d1, t1), which are not in the repository. Three rounds used.

### Project final freeze, 2026-12-13 (freeze child of the project campaign): simulator pin and vectors

- CS-F5 (finding, bench) [V]: the frozen build of the project (`freeze-final`, clean clone at `/home/devin/ldc-project.final`) gives `blackfly-camsim` sha256 a95e284fa8ff81db370c8851866b5f8b9c6fd14706a65f372e0cd379cdd914a6, not the release lane's 9e93b9a4…. The simulator source is the same: this library outside `test/` and `docs/` has no difference between 0626d4e (the lane's build) and the freeze (`git diff --name-only` empty; the 19 files of `Blackfly/CameraSimulator` outside `test/` and `docs/` plus `Blackfly/CMakeLists.txt` give the same `git ls-tree -r` listing, sha256 c8d57f72895ede891181b3c5b2e841629205e78b8c4a1cb9f4b1a238e7b0dcd0), and `lib/fprime` is 433db6e in both. Two causes: the clone path is in the program (42 places; the 15 lane clones under `~/comp/<Name>` give 15 different programs), and the bench compiler went from gcc 13.3.0-6ubuntu2~24.04.1 to ~24.04.2 on 2026-12-13 06:24Z (`/var/log/dpkg.log`), after this lane's build.
- CS-D12 (decision, ruling of the project campaign 2026-12-13): `SIMULATOR_SHA256` of `tests/camsim_sys.py` = a95e284f… (b19bff9). No other file of the tests, checks or planted faults changed. The pin holds only for a build at `/home/devin/ldc-project.final` with gcc 13.3.0-6ubuntu2~24.04.2 (packages on `apt-mark hold` on the bench for the campaign): the run for record runs in place there.
- Vectors recorded again on the bench [V], capped at 1.9 GHz, 4 GB scope, camera 01908168 in slot 0, project beaad45 (image bfc78b66…, simulator a95e284f…): baseline b1: L0-1, L2-1, L2-2, L2-3 PASS, no failed check, `fth audit --unsealed` ok; whole-plan runs m1 `L2-1=simulator_not_captured` (L2-1 FAIL, 10 checks, the others PASS), m2 `L2-2=parameters_not_started`, m3 `L2-3=slot_nine_disabled`; their audits fail as they must (a planted run). `check_vectors.py` with the unchanged `expected-verdicts.json` of all four: 4 ok, exit 0. Gates off the bench: `verify-plan`, `verify-stimulus`, known-answer tests, vectors exit 0.
