review rounds: 3 (source: prompt). This is round 3, the last. Mode: local only, nothing posted to GitHub.

# CameraManager flight code review, round 3

- Artifact: `lestarch-autobot/fprime-devices`, branch `campaign/CamMgr`, commit `0a8ecdaef0fd516f911ba6dff072025e281bb593` (code change `9c7d6db`); round 2 read `0cf1954`.
- Author's answers: `docs/design-record/review-code-response-round-2.md`; ledger P33, P34; SDD 3.2, 3.6, 3.10.
- Agent files and skills read again from `lestarch-autobot/fprime` `system-campaign-skills`: still commit `5b5e110`, no change [V].
- Method: reading the diff `0cf1954..0a8ecda` of the flight files and the code around it. The unit tests were not built or run by me.
- Paths relative to `Blackfly/CameraManager/`. `CM.cpp` = `CameraManager.cpp`. [V] verified by reading, [I] inference.

## 1. The open must-fix

`design-code-mismatch:SDD-3.6:time-bounds-leave-out-blocking-calls` (Design): **closed**.

| Part | Round 3 | Evidence |
|---|---|---|
| Socket open | closed | [V] `SocketTransport.cpp:95-131`: the clock starts before `connect`; the HELLO loop tests the same clock before each 10 ms pump. Connect is limited by `SO_SNDTIMEO` of 1000 ms [I: Linux applies it to a Unix stream connect]. Worst case 1000 ms plus one pump. |
| USB stream reset | closed | [V] `UsbTransport.cpp:400-421`: `streamReset()` makes no call into the device and its wait ends by `Os::RawTime`. [V] `clearHalt` has one caller, `streamRecover()` (`UsbTransport.cpp:423-428`), and `streamRecover()` has one caller, the `RESET` step (`CM.cpp:882`). The three stop and fault paths (`CM.cpp:231`, `304`, `398`) call `streamReset()` only. The `static_assert` on `STOP_MAX_MS` now covers every call of a stop. |
| USB open | closed by the SDD | [V] SDD 3.2 and 3.10 say the USB open and the USB clear-halt have no limit set by the component and are shown by CM-3. This narrows how REQ-CamMgr-049 is verified for USB3 (unit test to bench). P33 records it; it is a decision for the gate, not a code defect. |

## 2. Round-2 could-fix findings and disagreements

| Finding key | Round 3 | Evidence |
|---|---|---|
| `correctness-other:UsbTransport::runStream:partial-cancel-reported-as-early-end` | closed | [V] `UsbTransport.cpp:353-376`: a transfer not `COMPLETED` sets `cut`, ends the count and keeps `TIMEOUT`. The payload caller then reports `STALLED` at once (`CM.cpp:1352-1355`). See N3 for one side effect. |
| `design-code-mismatch:SDD-3.6:waits-counted-in-sleeps` | closed | [V] `CM.cpp:278-296` and `UsbTransport.cpp:408-420`: both waits end by `Os::RawTime`. With no clock both fail safe: `waitParked` returns "not parked" after one look, the reset wait returns `TIMEOUT`. |
| D3 `correctness-ignored-status:streamReset:result-and-partial-send` | closed | [V] `SocketTransport.cpp:460-467`: a RESET record not sent whole sets `m_broken` under the read lock; the next start closes and opens again. |
| D1 `correctness-other:UsbTransport::runStream:early-end-with-queue` | agreed, stays could fix | The author agrees with the fact. Needs the bench (CM-1). No longer a disagreement. |
| D2 `design-code-mismatch:SDD-3.2-3.4:unused-parked-and-info` (`info()`) | agreed, stays could fix | The author agrees with the fact; the fix is a model change for the gate. No longer a disagreement. |

Also read, from the test review: the start slice now ends on 250 ms by the clock (`CM.cpp:552-568`, P34). [V] With no clock a slice is one operation. [V] The loop is still bounded by `MAX_OPS_PER_SLICE`. Sound.

## 3. New findings in the changed code

| # | Agent | Finding key | Tag | File:line | What is wrong | Suggested fix |
|---|---|---|---|---|---|---|
| N1 | Design | `design-code-mismatch:SDD-3.6:startStep-says-1250` | could fix | `docs/sdd.md:218` against `docs/sdd.md:293` and `CM.cpp:639` | [V] The `startStep` paragraph of 3.6 still says "at most `START_SLICE_MS` plus one acknowledgement wait (1250 ms)". 3.10, the `StartSlices` row and the `static_assert` say 1350 ms (slice, one write, one wait). The response says 3.6 agrees with 3.10; it does not. | Change the sentence in 3.6 to 1350 ms with the control write named. |
| N2 | Design | `design-code-mismatch:SDD-3.10:clear-halt-not-a-slice-of-its-own` | could fix | `CM.cpp:876-889`; `docs/sdd.md:293` | [V] `streamRecover()` ends its slice but does not begin one. In the same operation, before it, come the write of the stream control register and its acknowledgement wait (up to 1100 ms), and before that up to 250 ms of the slice. So the `startStep` message that holds the USB clear-halt can take 1350 ms plus the clear-halt, not the clear-halt alone as 3.2 and 3.10 say ("each a slice of their own"). What CM-3 must show is then that the clear-halt takes under 150 ms, not under 1500 ms. | Give `streamRecover()` its own position in `stepReset` and set `sliceEnd` before it, so the clear-halt is the first and only call of its message. Or say in 3.10 what the message really holds. |
| N3 | Correctness | `correctness-other:UsbTransport::runStream:cancelled-with-all-data-kept-as-timeout` | could fix | `UsbTransport.cpp:366-373`; `CM.cpp:1282-1286` | [V] `cut` is set for every transfer that did not end `COMPLETED`, also when `actual == asked`. The status stays `TIMEOUT` with the full length. The leader loop does `continue` on `TIMEOUT` and drops the bytes; the next read takes payload as a leader and the slot faults `OUT_OF_STEP`. In round 2 this case was delivered. [I] Low confidence: `libusb` normally reports a transfer that received everything as completed, so the case may not occur. | `cut = (end != COMPLETED) && (actual < asked)`. |
| | Design principles | none | | | | |

Checked in the changed code and found sound [V]: `streamRecover()` is pure virtual and both transports define it; it is called only when `streamReset()` returned `OK`, and a failure raises `ControlFailed` with the stream control register; `m_broken` is written under `m_readLock`, never with the lock held across a send; the new loops keep their pass bounds; no allocation, no new cast.

## 4. Totals, round 3 (last)

| Agent | must fix | could fix | open disagreements |
|---|---|---|---|
| Correctness | 0 | 2 (N3 new; D1 standing, agreed) | 0 |
| Design | 0 | 3 (N1, N2 new; D2 standing, agreed) | 0 |
| Design principles | 0 | 0 | 0 |
| All | 0 | 5 | 0 |

For the gate, not counted: P33 moves the proof of REQ-CamMgr-049 for the USB open and the USB clear-halt from unit test to CM-3; the round-1 could-fix findings declined with an accepted reason stay as recorded in round 2.
