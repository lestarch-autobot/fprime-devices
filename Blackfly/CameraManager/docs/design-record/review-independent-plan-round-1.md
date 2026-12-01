review rounds: 3 (source: prompt) — round 1 — test-design pass (system-test-review Mode A) — separate session (not inline)

# Test-design review, round 1 — Blackfly::CameraManager (campaign CamMgr)

- Artifact: `lestarch-autobot/fprime-devices` `blackfly-design` @ 2c1a25a, `Blackfly/CameraManager/docs/sdd.md` section 8 (unit-test list, 70 rows) and section 9 (system tests that exercise the component). The component has no `test/system/plan.md` and no `faults-menu.json` (ledger proposal P9).
- Intent: SDD section 2 (44 requirements), the FPP model, and `lestarch-autobot/ldc-project` `devel` @ d73d731: `docs/ssdd.md`, `test/system/plan.md`, `test/system/delegated.json`.
- Rules: `lestarch-autobot/fprime` `system-campaign-skills` @ 5b5e110, `system-test-review.agent.md` Mode A, `fprime-component-unit-test`, `fprime-system-test-design`.
- Marks: [V] checked in the named file; [I] inference.

## Intent elements (listed before reading the test sections)

- 14 system requirements are delegated to this campaign's tests and have no system test (`delegated.json`, plan section 7) [V]: REQ-LDC-002, 003, 004, 005, 007, 008, 022, 023, 024, 027, 034, 036, 041, 077.
- Observables the SSDD names for them: slot connection channel and products from a USB3 slot and a socket slot (002); the control trace and a capture of the USB bytes, against the standards (003); the register table compared with the device description (004); the parameter list in the dictionary (005); read-back channels (007, 077); WARNING_HI, state, no product (008); warning and state (022 to 024); discard and drop counters (027, 041); product header and metadata (034, 036).
- Interface elements of the model: 1 command, 19 events, 12 + 72 channels, 74 parameters, 3 internal ports, product ports, `bufferReturnOut`, ping.
- Failure paths the SDD names: each start step, refusal, locked, timeouts, pending and ignored acknowledgement limits, stalled and out-of-step stream, disconnect, reader not parked, bad socket record, holding area full, no HELLO, trace file not written, full queue, counter limit, request ID wrap, a timeout parameter of zero.

## Mode A questions

| # | Question | Answer |
|---|---|---|
| 1 | Pass rule sound, or passes by construction? | Two rows pass by construction: `RegisterTableAddresses`, `ParameterTableComplete`. `RandomCapture` names no rule. See findings. |
| 2 | Which requirement is unmet if every test passes? Which has no test? | REQ-LDC-003 on the USB bytes and REQ-CamMgr-002, 032 at integration level have no test: L2-4 and L2-5 do not exist. `UsbTransport` behaviour on any failure. REQ-CamMgr-042 is inspection only. |
| 3 | Evidence outside the UUT's own reporting; constants cite a source? | Yes for the unit tests: the scripted transport's record of calls, and bytes from the camera traces of the pathfinder. |
| 4 | Fault menu | No menu for the component. The project menu (plan section 6) has no planted fault aimed at CameraManager [V]. See could fix. |
| 5 | Deployment | n/a at component level; section 9 names the project's plan. |
| 6 | Every unit-test requirement, interface element and named failure path has a row with values? | Every REQ-CamMgr row with Unit Test has a row [V]. Four named failure paths have none. See findings. |

## Requirement to test (rows with a problem only)

| Requirement | Tests named | Problem |
|---|---|---|
| REQ-CamMgr-001 | BackendChannel, Socket*, L2-1, L2-3, "UsbTransport (gap)" | USB3 half rests on system tests only, one of them (L2-4) absent |
| REQ-CamMgr-002 | GenCpFraming, StreamFraming, StreamRegisters, L2-4 | L2-4 absent |
| REQ-CamMgr-003 | RegisterTableAddresses, inspection | test compares the generator with itself |
| REQ-CamMgr-005 | ParametersWritten, ParameterTableComplete, NonZeroBaseId | no comparison with SSDD Table 1 |
| REQ-CamMgr-023 | ImageProduct, L2-3, L2-5 | L2-5 absent |
| REQ-CamMgr-032 | DumpControlTrace, L2-4 | L2-4 absent |
| REQ-CamMgr-043 | StopBounded, L2-1 | unit bound 300 ms, requirement 500 ms |

## Findings

| Key | Tag | Class | Site | Finding | Rewrite |
|---|---|---|---|---|---|
| trace:absent-system-test:L2-4+L2-5 | **must fix** | traceability | SDD section 9 rows L2-4, L2-5; section 8 row "UsbTransport (gap)"; REQ-LDC-002, 003 | [V] The plan at d73d731 has no L2-4 and no L2-5 (its ids: L0-1, L0-2, L2-1 to L2-3, L2-6 to L2-12, L2-14, L2-15, L3-1 to L3-5, L5-1 to L5-8, L6-1, L7-1). No test in it dumps a control trace or captures USB bytes. [V] The plan waives REQ-LDC-002 and 003 as "verified by its campaign's unit and component tests", and this SDD hands the USB3 side back to the system plan. The delegation is circular: the SSDD observable of REQ-LDC-003 ("a capture of the USB bytes, against the standards") has no test anywhere. | Add a component test section to this SDD (run by this campaign on a slot with a camera): CM-1 "Control traces of a USB3 slot and a socket slot agree in command, address, status and length, and the captured USB bytes of the USB3 slot parse as GenCP 1.0 and USB3 Vision 1.0" (REQ-CamMgr-001, 002, 032; REQ-LDC-002, 003); CM-2 "Each socket slot's stored image equals the image sent" (REQ-CamMgr-023). Remove L2-4 and L2-5 from section 9. |
| untested:UsbTransport | **must fix** | coverage | SDD section 8, last row and coverage paragraph | [V] The only flight transport has no unit test, and the 95 percent target leaves it out. Its failure paths (device not found by serial, claim refused, transfer error, short transfer, halt and clear-halt, cancel on `streamReset()`, disconnect) are met only if L5-1 or L5-2 happens to hit them on the bench; the plan says the broken camera's fault "varies from run to run". | Put the `libusb` calls behind a thin call table; add rows: `UsbOpen` (found by serial, interfaces 0 to 2 claimed; not found and claim refused give the error status), `UsbControl` (bulk OUT 0x02 and IN 0x82 with the scripted bytes; timeout, error, no-device map to timeout, error, disconnected), `UsbPayload` (transfers fill consecutive parts; a short or failed transfer gives its status), `UsbStreamReset` (transfers cancelled, halt cleared on 0x81). Include `UsbTransport` in the 95 percent. |
| tautology:RegisterTableAddresses | **must fix** | oracle | SDD section 8 `RegisterTableAddresses`; REQ-LDC-004 | [V] "Compiled table addresses equal the generator's output": the table is the generator's output, so the test passes whatever the generator got wrong. REQ-LDC-004 is delegated here and has no other run-time check. | "Compiled table addresses equal, feature by feature, the addresses in the camera register snapshot and control traces of the pathfinder (`truth/regsnap-final-*.txt`, `truth/05-readback-*.trace`)", an input the generator does not read; or a second, independent reading of the device description. |
| ut-missing-row:named-failure-paths | **must fix** | coverage | SDD section 8 against 3.2, 3.3, 3.7, section 7 | [V] Named in the SDD, no row: (a) the socket holding area full, the reader waits within its time limit (3.2); (b) a drop report lost at a full queue is sent again (3.3); (c) `ACK_TIMEOUT` or `IMAGE_TIMEOUT` of zero "faults the slot at the first wait" (section 7 waiver); (d) request ID 65535 is followed by 1 (3.7). | Rows: `SocketHoldingFull` "A control read with the stream holding area full waits no longer than its limit and loses no record"; `DropReportResent` "A drop report refused by a full queue is counted in the next report"; `TimeoutZero` "With either timeout at zero the first start or first tick faults the slot with its event"; `RequestIdWrap` "The exchange after request ID 65535 uses 1 and its acknowledgement completes it". |
| mechanics:ParameterTableComplete | **could fix** | oracle | `ParameterTableComplete`; REQ-LDC-005 | [V] It checks the model against itself (parameter, table feature, channel exist). Nothing compares the dictionary with SSDD Table 1. | "The dictionary's parameter names equal the list of SSDD Table 1, written out in the test." |
| oracle:RandomCapture | **could fix** | oracle | `RandomCapture` | [V] "keep state, index and buffer rules" names no value. | Name the invariants: state follows the diagram of 3.4; index equals products sent in the sequence; at most one buffer armed and one requested; every buffer received is sent or returned. |
| wording:FailedStartStoresNothing | **could fix** | oracle | `FailedStartStoresNothing` | [V] "after each kind of failed start the transport saw no `AcquisitionStart` write" is false for the `START` step, whose failure follows that write. | "... no product was sent, and no `AcquisitionStart` write for a failure before the `START` step." |
| bound:StopBounded | **could fix** | oracle | `StopBounded`; REQ-CamMgr-043 | [V] The test bounds the waits at `ACK_TIMEOUT` plus 300 ms; the requirement says plus 500 ms. | One number in both, after the stop finding of the design pass is closed. |
| menu:none | **could fix** | fault menu | section 9; plan section 6 | [V] No planted fault tells a CameraManager defect apart in the record: none of the eight in the project menu changes a camera parameter, a frame size or a transport. | Propose to the project plan one `uut-state` planted fault on a camera slot (for example `frame_rate_param_wrong`, fails L2-2's rate check) so that L2-2 or L2-6 is shown able to fail. |
| coverage:targets | **could fix** | design-coverage-targets | section 8 coverage paragraph | [V] Unit target 95 percent is stated; the on-target baseline and the list of paths not covered are not. | Add "on target: 75 percent of `UsbTransport` lines in CM-1 and the system tests; not covered: ..." |
| measure:resources | **could fix** | coverage | SDD 3.10 "Estimates, to be measured in development" | [V] No row measures them. Start time, memory per slot and component thread load bear on the health ping, REQ-LDC-094 and the 4-processor bench. | Row `ResourceFigures` (component test): "Start time, resident memory per slot and processor time per image are recorded for a USB3 slot at 15 frames/s and a socket slot at 1 frame/s." |
| determinism:reader-task | **could fix** | oracle | section 8 preamble | [I] The list does not say whether the unit tests run the reader as a real task. With a real task, orderings such as `DropNoBuffer` and `StaleFrame` depend on scheduling. | "The scripted transport releases one transfer per test step, so the reader's progress is set by the test." |

## Totals
must fix: 4   could fix: 8   open disagreements: 0

## Disagreement log
| Round | Key | Author position | Reviewer position | Status |
|---|---|---|---|---|
| — | — | — | — | none |

must fix: 4  could fix: 8  open disagreements: 0
