# Author's answers to code review round 1

Answers to `review-code-flight-round-1.md` and `review-code-tests-round-1.md`. [V] verified by a test run on the development computer; [I] inferred.

## Flight code, must fix

| Finding key | Answer | What changed |
|---|---|---|
| `correctness-contract-violation:UsbTransport::controlRead:waitedMs`, `design-code-mismatch:SDD-3.2:controlRead-time-waited` | closed | `controlRead` measures the time of every outcome with `Os::RawTime`. Test `UsbControl`: a 30 ms answer reports at least 29 ms [V]. |
| `correctness-concurrency:UsbTransport::drain:completed-transfer-discarded` | closed | After the cancel, transfers that ended with data are counted in order. Test `UsbPayload` [V]. |
| `correctness-concurrency:usbTransferDone:unsynchronised-fields`, `jpl:DR-4.11.4.13:UsbTransfer` | closed | `UsbTransfer::lock`, taken by the callback and by `UsbTransport::ended`. Ledger P31. The callback itself is not unit tested (`UsbCallsLibusb.cpp`). |
| `correctness-state-machine:captureIn_handler:abandon-close-unparked`, `design-code-mismatch:SDD-3.7:close-only-after-park`, `jpl:DR-4.11.4.13:captureIn_handler:close` | closed | The stop during a start closes only when the reader has parked; otherwise the next start closes. Test `StartAbandonedReaderBusy` [V]. |
| `correctness-nontermination:SocketTransport::open:connect`, `jpl:DR-4.11.4.7:SocketTransport::open` | closed | `SO_SNDTIMEO` of 1000 ms set before `connect`. Test `SocketConnectBounded` [V]. |
| `correctness-substitution:stepStream:fail-address` | closed | The address reported is the register read. |
| `design-code-mismatch:SDD-3.6:time-bounds-leave-out-blocking-calls` | closed | Ledger P28: write and reset limited to 100 ms, reader wait 200 ms, `static_assert` on the sums; SDD 3.6 and 3.10. Test `StopBounded` runs the four waits [V]. |
| `design-fault-handling-gap:schedIn:image-timeout-counts-dropped-frames-as-none` | closed | Ledger P29. Test `DropsHoldTimeout` [V]. |
| `cpp-silent-truncation:traceDirectory-and-file-name` | closed | `configure` asserts the directory length; the file-name format result is checked and a cut name fails the dump. |
| `design-needs-human-adjudication:Blackfly.CameraManager` | decided | Ledger P22 (design lane): the new component is kept. |

## Flight code, could fix

| Finding key | Answer |
|---|---|
| `readerLoop:release-cleared-at-first-pass` | taken |
| `stepReadBack:frame-geometry-not-read` | taken: ledger P30, test `GeometryNotRead` |
| `readFrame:payload-size-report` | taken |
| `stepBootstrap:serial` | taken: the value stops at the largest `U32` |
| `failStart:timeout-argument` | taken |
| `SDD-3.2-3.4:unused-parked-and-info` | taken for `parked` (removed); `info()` kept, it is in the open event |
| `startStep:duplicate-chain` | declined: the message carries the sequence and a stale one is passed over; the same sequence twice needs a coordinator fault [I] |
| `GenCpControl::writeMemory:length-written` | declined: the status is checked; the camera's written length adds no decision |
| `streamReset:result-and-partial-send` | declined: a failed reset shows as a reader that does not park, which faults the slot |
| `shutStream:kept-until-next-start`, `jpl:DR-4.4.6.8:reader-not-parked-invisible` | declined: `CaptureStopFailed` already reports the stop; a channel is a model change for the project gate |
| `UsbTransport::runStream:idle-count`, `runStream:early-end-with-queue` | declined: the idle count is an upper figure; the early end is covered by the drain |
| `SocketTransport::pump:control-hold-blocks-stream` | declined: no control traffic during capture (SDD 3.6) |
| `stepParameters:pair-compare-different-aux` | declined, low confidence in the finding |
| `SDD-3.8:payload-wait`, `SDD-3.5:reader-task-priority-stack` | declined: wording, left for the release lane |
| `dpRecv_Image_handler:unusable-buffer-silent` | declined: the frame is then dropped and counted (`ImagesDroppedNoBuffer`) |
| `UsbTransport::open:enumeration-time` | declined: ten devices at most; measured on the bench by CM-3 `start_ms` |
| `Cfg::PAYLOAD_TRANSFER_SIZE:assert-from-camera-value` | declined: the value is checked before the assertion [I] |
| `SocketTransport:clock-and-sleep` | declined: `poll` needs the POSIX clock; the file is Linux only (REQ-LDC-074) |
| `cpp-event-not-uniquely-traceable`, `cpp-command-without-event`, `cpp-ignored-return-value`, `cpp-dynamic-memory-post-init`, `cpp-reinterpret-or-const-cast-unjustified`, `cpp-magic-number-replacing-constant`, `cpp-bool-status-where-enum-fits`, `cpp-unbounded-loop`, `cpp-uninitialized-variable` | declined in this round; listed with the static-analysis rows of `docs/checklist.md` |

## Tests, must fix

| Finding key | Answer | What changed |
|---|---|---|
| `cb746cada7e5` RandomCapture fails by itself | closed | The model counts timeout ticks; the reader's message is waited for; fixed and time seeds printed. 30 runs, no failure [V]. |
| `fac118dbc916` RegisterTableAddresses | closed | Exactly 85 of 142 addresses compared with the snapshot; the other 57 named in the test and left to CM-1. |
| `5bfc905c36ed` StreamStalled | closed | Two cases with exact wait counts. |
| `268a5df37979` FailedStartStoresNothing | closed | A frame is queued after the failed start; no product. |
| `e5b8c3341238` StopBounded | closed | Real write, acknowledgement, reset and park waits; bound 1500 ms. |
| `c0d902da8cfc` StartSlices | closed | Waits measured in the stand-in; 40 ms per answer (ledger P32). |
| `d1507d3f4da2` ParameterTableComplete | closed | Typed set and read-back of each of the 72 rows, generated by `test/ut/gen_params.py`. |
| `abd422686832` ReadBackChannels | closed | All 72 channels asserted. |
| `750941a4bd69` CaptureTime | closed | Time moved on before the frame message is dispatched. |
| `279c36c46364` ImageProduct | closed | Container read record by record. |
| `bffb9afe0db5` MismatchedAck | closed | Strays carry a refusal status and the extra reads are counted. |
| `ed7e81ea3b28` checklist 4.3 | closed as NO | Row 4.3 is NO with the list of limits not tested (slot 9 / 10, device name 108, stall 49 / 50 as one-past only, leader and trailer minimum sizes, alignment shift, payload size 0, start budget at the exact value, equal limit pair). Image timeout at the exact tick is tested (`DropsHoldTimeout`, `RandomCapture`). |
| `4858dcd5fcf2` checklist 3.38 | closed | Checklist run again at the code commit; 3.38 decided after `StopBounded` and `StartSlices` measure the waits. The slice test measures acknowledgement waits only; the write wait is in `StopBounded`. |
| `d69e6c27beee` coverage exclusions | closed | `lines.txt` starts with the files left out and the figure without `CameraManagerParams.cpp`; SDD section 8. |
| `0cba01639bbd` checker known answers | closed | 12 fixtures, `cm_check.py selftest`, unit test `CheckerFixtures` [V]. |
| `d07e7da256f2` CM-1 tautology | closed | `usbmon` compares the bytes on the bus with the trace and rejects lines it cannot read. The fixture format is the kernel's text format as documented; it has not met a real capture [I]. |
| `7937b16ffc1c` BenchCapture swallowed status | closed | Start time, counts, events, command response and indices asserted. Built, not run (needs bench). |

## Tests, could fix

All 14 declined in this round, except `989e6fc377f9` in part (the tester's parked check takes the reader lock). `8adc347ba057`: the unit tests run under LeakSanitizer in every run; row 4.4 is the tool's.
