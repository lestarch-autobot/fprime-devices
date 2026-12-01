review rounds: 3 (source: prompt). This is round 2. Mode: local only, nothing posted to GitHub.

# CameraManager flight code review, round 2

- Artifact: `lestarch-autobot/fprime-devices`, branch `campaign/CamMgr`, commit `0cf1954733bc6ddc25d5ab56b864b06ff760e031` (code change `b6778b1`); round 1 read `37478cf`.
- Author's answers: `docs/design-record/review-code-response-round-1.md`; ledger P28 to P32; SDD 3.6, 3.7, 3.10, section 8.
- Agent files and skills read again from `lestarch-autobot/fprime` `system-campaign-skills`: same commit as round 1 (`5b5e110`), no change [V].
- Method: reading the diff `37478cf..0cf1954` of the flight files and the code around it. The unit tests were not built or run by me; the author's test results are the author's [V], not mine.
- Paths relative to `Blackfly/CameraManager/`. `CM.cpp` = `CameraManager.cpp`. [V] verified by reading, [I] inference.

## 1. Round-1 must-fix findings

| Finding key (agents) | Round 2 | Evidence |
|---|---|---|
| `correctness-contract-violation:UsbTransport::controlRead:waitedMs` (Correctness); `design-code-mismatch:SDD-3.2:controlRead-time-waited` (Design) | closed | [V] `UsbTransport.cpp:198-211`: elapsed time by `Os::RawTime` on every outcome; no clock charges the whole limit. |
| `correctness-concurrency:UsbTransport::drain:completed-transfer-discarded` (Correctness) | closed | [V] `UsbTransport.cpp:349-375`: after the drain, transfers that ended `COMPLETED`, or cancelled with data, are counted in order and a `TIMEOUT` becomes `OK` when everything asked for arrived. A leader that lands during the cancel is delivered. [I] on `libusb` behaviour, as in round 1. |
| `correctness-concurrency:usbTransferDone:unsynchronised-fields` (Correctness); `jpl:DR-4.11.4.13:UsbTransfer` (Principles) | closed | [V] `UsbCalls.hpp:27`, `UsbCallsLibusb.cpp:112-133`, `UsbTransport.cpp:229-238`: callback and reader take `m_transferLock`. The write of `pending` in `usbSubmitTransfer` is before the submit, so no callback can run beside it. |
| `correctness-state-machine:captureIn_handler:abandon-close-unparked` (Correctness); `design-code-mismatch:SDD-3.7:close-only-after-park` (Design); `jpl:DR-4.11.4.13:captureIn_handler:close` (Principles) | closed | [V] `CM.cpp:371-380`: close only when `not m_reader.release`, else `m_closePending`; `stepOpen` closes later. |
| `correctness-nontermination:SocketTransport::open:connect` (Correctness); `jpl:DR-4.11.4.7:SocketTransport::open` (Principles) | closed | [V] `SocketTransport.cpp:96-102`: `SO_SNDTIMEO` of 1000 ms before `connect`. [I] Linux applies the send timeout to a Unix stream connect. |
| `correctness-substitution:stepStream:fail-address` (Correctness) | closed | [V] `CM.cpp:1101-1159`: `sirm + offset` with the register offset of the value read. |
| `design-fault-handling-gap:schedIn:image-timeout-counts-dropped-frames-as-none` (Design) | closed | [V] `CM.cpp:431-432`, `512`: drops reported before the count and set it to zero. P29 goes to the gate as a reading of REQ-CamMgr-018. |
| `cpp-silent-truncation:traceDirectory-and-file-name` (Principles) | closed | [V] `CM.cpp:193-195` assert at `configure`; `CM.cpp:559-568` a name that does not fit fails the command with `ControlTraceDumpFailed`. |
| `design-needs-human-adjudication:Blackfly.CameraManager` (Design) | routed, decided by ledger P22 | Not counted. |
| `design-code-mismatch:SDD-3.6:time-bounds-leave-out-blocking-calls` (Design) | **still open, in part** | Closed parts [V]: control write 100 ms on both transports, socket reset send 100 ms, reader wait 200 ms, `static_assert` on the sums (`CM.cpp:615-619`), open ends its slice (`CM.cpp:758`). What is still wrong is in the next table. |

What is still wrong in `design-code-mismatch:SDD-3.6:time-bounds-leave-out-blocking-calls`:

| Part | File:line | What is wrong | Suggested fix |
|---|---|---|---|
| Socket open | `SocketTransport.cpp:96-102`, `121-126`; `docs/sdd.md:292` | [V] `open()` can wait 1000 ms in `connect` and then 1000 ms for the HELLO record: 2000 ms in one `startStep` message. SDD 3.10 now says "at most 1000 ms for a socket", and REQ-CamMgr-049 says 1500 ms. | Use one 1000 ms limit for connect and HELLO together (start the clock before `connect`), or state 2000 ms and take it to the gate. |
| USB stream reset | `UsbTransport.cpp:406-415`; `CameraManagerCfg.hpp` `STREAM_RESET_MAX_MS` | [V] `STREAM_RESET_MAX_MS` limits only the wait for the stream read to end. `clearHalt` follows with no limit given by the component. [I] `libusb_clear_halt` is a blocking control request whose time limit is the library's or the kernel's (seconds), so a camera that has stopped answering makes the stop longer than `STOP_MAX_MS`. The `static_assert` proves the constants, not this call. | Skip `clearHalt` in the stop path when the stop was not acknowledged (the transport is closed anyway), or do it in the reader; or measure it on the bench and put the figure in SDD 3.6. |
| USB open | `UsbTransport.cpp:72-142`; `docs/sdd.md:292` | [V] SDD 3.10 gives a figure for the socket open only. The USB open (device list, open and serial string of each `1e10:4000` device, claims) has no stated limit; round-1 could-fix `UsbTransport::open:enumeration-time` was declined with "measured by CM-3". | State the USB open time as measured-on-bench in SDD 3.10 and name CM-3 as the proof, so REQ-CamMgr-049 is not claimed from the unit test for USB. |

## 2. Round-1 could-fix findings

Taken by the author and verified closed [V]: `readerLoop:release-cleared-at-first-pass` (`CM.cpp:1218-1222`), `stepReadBack:frame-geometry-not-read` (`CM.cpp:1007-1013`, P30), `readFrame:payload-size-report`, `stepBootstrap:serial`, `failStart:timeout-argument`, and the `parked` half of `SDD-3.2-3.4:unused-parked-and-info`.

Declined, reason accepted:

| Finding key | Ruling |
|---|---|
| `startStep:duplicate-chain` | Accepted. Needs the coordinator to repeat a sequence; effect is queue use only. |
| `GenCpControl::writeMemory:length-written` | Accepted. |
| `shutStream:kept-until-next-start`, `jpl:DR-4.4.6.8:reader-not-parked-invisible` | Accepted as a model change for the gate. Note: the unparked reader after `ImageTimeout` or `StreamFailed` raises no `CaptureStopFailed`; only the fault event shows. |
| `UsbTransport::runStream:idle-count` | Accepted. |
| `SocketTransport::pump:control-hold-blocks-stream` | Accepted (low confidence). |
| `stepParameters:pair-compare-different-aux` | Accepted (low confidence); check on the bench. |
| `SDD-3.8:payload-wait` | Accepted for the release lane. |
| `SDD-3.5:reader-task-priority-stack` | Accepted for the release lane. Note: this is code, not wording: `configure` has no argument for the reader's priority or stack. |
| `dpRecv_Image_handler:unusable-buffer-silent` | Accepted. |
| `UsbTransport::open:enumeration-time` | Accepted; it now lives in the open must-fix above as the USB open figure. |
| `Cfg::PAYLOAD_TRANSFER_SIZE:assert-from-camera-value` | Accepted. True at the default configuration only: the check is against the literal 20, not the constant. |
| `SocketTransport:clock-and-sleep` | Accepted. |
| The nine `cpp-*` could-fix findings | Accepted as deferred to the checklist rows. |

Declined, reason not accepted (disagreement log):

| # | Finding key | Author's reason | Reviewer's position, checkable |
|---|---|---|---|
| D1 | `correctness-other:UsbTransport::runStream:early-end-with-queue` | "the early end is covered by the drain" | [V] It is not. `UsbTransport.cpp:352`: the post-drain count runs only when `not ended`. After a short transfer `ended` is true, so data that reached the later queued transfers is not looked at. The finding stays could fix, low confidence: whether a camera ends a payload early this way needs the bench. |
| D2 | `design-code-mismatch:SDD-3.2-3.4:unused-parked-and-info` (the `info()` half) | "`info()` kept, it is in the open event" | [V] `info()` has no caller in the flight code (`grep "info()"` gives only the declarations and the two definitions). `CameraOpenFailed` carries `backend` and `status`. The text is built and never read. |
| D3 | `correctness-ignored-status:streamReset:result-and-partial-send` | "a failed reset shows as a reader that does not park, which faults the slot" | [V] Not on the socket: `SocketTransport::streamReset` sets `m_streamAborted` before it sends, so the reader parks whether or not the RESET record was sent. A record sent in part leaves the far end out of step and the stop still reports `IDLE` (`CM.cpp:389-399`). Could fix stands: set `m_broken` after a partial send. |

## 3. New findings in the changed code

| Agent | Finding key | Tag | File:line | What is wrong | Suggested fix |
|---|---|---|---|---|---|
| Correctness | `correctness-other:UsbTransport::runStream:partial-cancel-reported-as-early-end` | could fix | `UsbTransport.cpp:357-375` | [V] A transfer cancelled with some data is counted and sets `ended`, so a wait that ran out (`TIMEOUT`) is returned as `OK` with a short length. On a stalled payload the reader then waits 50 more polls for a trailer before it reports; the fault comes 5 s later and can be `OUT_OF_STEP` instead of `STALLED`. | Turn `TIMEOUT` into `OK` only when a transfer ended `COMPLETED`; keep `TIMEOUT` when the last counted transfer was cancelled short. |
| Design | `design-code-mismatch:SDD-3.6:waits-counted-in-sleeps` | could fix | `CM.cpp:279-286`; `UsbTransport.cpp:406-411`; `CM.cpp:615-619` | [V] The reader wait and the USB reset wait count passes of a 1 ms sleep, not time. [I] A 1 ms sleep takes longer than 1 ms, so 200 passes exceed 200 ms. P28's proof by `static_assert` rests on these two figures; the margin to 1500 ms is 100 ms. | Bound both loops by `Os::RawTime`, as `controlRead` now does. |
| Design principles | none | | | | |

Checked in the changed code and found sound [V]: the release is cleared after `readFrames` under the lock; `reportDrops` before the timeout count; the geometry check runs after all 72 read-backs and before `payloadSize` is taken; the transfer lock is never held across a library call; the trace-name failure answers the command with an event.

## 4. Totals, round 2

| Agent | must fix | could fix | open disagreements |
|---|---|---|---|
| Correctness | 0 | 3 (1 new; D1 and D3 standing) | 2 (D1, D3) |
| Design | 1 (time bounds, open in part) | 2 (1 new; D2 standing) | 1 (D2) |
| Design principles | 0 | 0 | 0 |
| All | 1 | 5 | 3 |

Could-fix findings declined with an accepted reason are not counted.
