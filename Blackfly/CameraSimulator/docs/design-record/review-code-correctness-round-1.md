# Code review record: correctness, round 1

- Under review: `lestarch-autobot/fprime-devices` `campaign/CamSim` @ d28f2c23d0f31d88190d8a42287c705f8c39faff, `Blackfly/CameraSimulator/` only; base 28425ba3f0ae108f30559369fa54b175659cda06.
- Intent: `docs/sdd.md` (REQ-CamSim-001..042), `docs/ledger.md` (P23..P32).
- Procedure: `lestarch-autobot/fprime` `system-campaign-skills` @ 5b5e110 (review contract, registry, phase-review-loop). Local only; nothing posted.
- Round 1 of 3. [V] verified (read = by reading the code at the lines given; run = by running the program), [I] inference.
- Paths are relative to `Blackfly/CameraSimulator/`.

Result: 4 must fix, 5 could fix.

## Must fix

### `correctness:CameraCore::afterWrite/trigger-mode-on-while-acquiring`
- Severity: **must fix**
- Where: `CameraCore.cpp:209-212, 301`
- What: [V, run] Writing `TriggerMode`=1 while acquiring is acknowledged 0x0000 but free-running frames continue: 3 whole frames arrived in the next 1.5 s with no `TriggerSoftware`. `afterWrite` handles only the on-to-off change (l.209-212); nothing sets `m_nextFrameNs = NO_DEADLINE` on off-to-on, and `service()` (l.301) queues frames without looking at `TriggerMode`. `TriggerMode` is not in the locked-while-acquiring list (RegisterModel.cpp:55-58), so the write is legal.
- Why: REQ-CamSim-035 (each `TriggerSoftware` one frame) and REQ-CamSim-036 (other source: no frame) hold only if TriggerMode was on before `AcquisitionStart`.
- Fix: In `afterWrite`, when the written address is `Addr::TRIGGER_MODE`, the value is non-zero and `m_acquiring`, set `m_nextFrameNs = NO_DEADLINE`. Add a unit test: start free-running, write TriggerMode=1, advance 2 s, expect no leader; then one `TriggerSoftware`, expect one frame.

### `correctness:Simulator::pump/frame-stalls-after-64-records`
- Severity: **must fix**
- Where: `Simulator.cpp:27, 514, 603; CameraCore.cpp:320-329`
- What: [V, run] `pump()` returns after `MAX_RECORDS_PER_PUMP` (64) records with `m_outActive == false`. `run()` asks for `POLLOUT` only when `m_outActive` (l.603) and `nextDeadlineNs()` knows nothing of unsent records, so nothing wakes the loop for the rest of the frame. Measured: SIRM transfer size 16384, SingleFrame, 2448x2048 (1494 transfers): the client, reading for 4 s, got the leader and 63 transfers, then nothing; each unrelated write released a further batch; the trailer never came. In Continuous mode the frame advances 64 records per frame period, so frames queue and drop. A frame of 62 payload transfers or fewer is not affected (CameraManager's 1 MiB transfers: 24).
- Why: REQ-CamSim-013 (each frame is leader, programmed transfers, trailer); REQ-CamSim-018 drops then come from the simulator, not a slow client. Any transfer size up to 1 MiB is accepted by the register model.
- Fix: Make the loop come back when the cap ends the pass: e.g. `pump()` returns whether work is left and `run()` then uses a zero `ppoll` time-out (or requests `POLLOUT`) for the next pass. Add a process test with a frame of more than 64 transfers.

### `correctness:CameraCore::handleCommand/leader-after-stop-ack`
- Severity: **must fix**
- Where: `CameraCore.cpp:180-182; Simulator.cpp:365-377`
- What: [V, run] `handleCommand` sends the WRITEMEM acknowledgement (l.180) before `afterWrite` (l.182) stops the acquisition and empties the queue. `Simulator::sendAck` calls `pump()` at once, which sends the acknowledgement and then goes on to queued frames. Measured: 640x480, client not reading for 3 s (nine frames waiting), simulator held with SIGSTOP while the client drained the socket and sent `AcquisitionStop`, then SIGCONT: the stop acknowledgement was followed by nine leaders (log: `LEADER 2` .. `LEADER 10` after the stop `MSG` line). [V] When the socket is still full at the stop, `pump()` hits EAGAIN and no leader follows; the fault needs frames waiting and a writable socket at the moment the stop is handled (a client that catches up while the simulator is descheduled, or the 64-record stall above). Same order applies to clearing the SIRM enable bit (l.196-199).
- Why: REQ-CamSim-016: after the AcquisitionStop acknowledgement no further leader. `test/int/camsim_checks.py:60-69` (`leaders_after_stop`) would fail `WireComparison` on exactly this log.
- Fix: Apply the state change before the acknowledgement leaves: call `afterWrite` (or at least `stopAcquisition`) before `acknowledge` for a successful write, or make `sendAck` only queue and let `run()` pump after `handleCommand` returns. Add a socket-level test (see test-quality:StopEndsFrames/harness-does-not-pump-on-ack).

### `correctness:RegisterModel::read/read-count-above-1012-answered`
- Severity: **must fix**
- Where: `RegisterModel.cpp:121-125; docs/sdd.md:115`
- What: [V, run] READMEM with count 1013 and 1024 is answered (count cut to 1012, l.125); count 1025 is answered with status 0x8002 (l.121). SDD Table 3 says a read count above 1012 bytes gets no answer.
- Why: Approved SDD Table 3 (l.115), REQ refusal/no-answer rules; the unit-test list says the no-answer rows are tested. Code and approved design disagree; one of them is wrong.
- Fix: Either reject the command in `CameraCore::handleCommand` before any acknowledgement when count > `MAX_READ_BYTES` (logged REJECTED), or change Table 3 through a ledger proposal stating what the simulator does and why. Test the boundary 1012 / 1013 either way.

## Could fix

### `correctness:CameraCore::streamRecord/sirm-sizes-read-live-mid-frame`
- Severity: **could fix**
- Where: `CameraCore.cpp:388-401, 413-417`
- What: [V, read] The SIRM transfer size/count registers are read when a record is offered and read again in `streamRecordSent` to advance `m_payloadSent`. [I] A SIRM write handled between the two (the record waits on a full socket while `readClient` runs) advances the payload by a different size than was sent: bytes repeated or skipped inside one frame. [I] Transfer size 0 with a large count makes one zero-length stream record per count step.
- Why: REQ-CamSim-013; the SIRM registers are not locked while the stream is enabled.
- Fix: Latch transfer size, count and final sizes at the leader and use the latched values for the whole frame; skip or refuse a zero transfer size with non-zero count.

### `correctness:CameraCore::streamReset/pending-start-survives-reset`
- Severity: **could fix**
- Where: `CameraCore.cpp:237-246, 277-284`
- What: [I] RESET during the 180 ms pending `AcquisitionStart` stops the acquisition but leaves `m_pending`; `finishPending` then starts the acquisition after the reset.
- Why: REQ-CamSim-034 (reset ends acquisition); the SDD does not say which wins. No reference measurement.
- Fix: Decide and record the rule in the SDD; if reset wins, clear the pending start in `streamReset` (still sending its final acknowledgement). Add a test.

### `correctness:Simulator::readClient/receive-error-not-logged-rejected`
- Severity: **could fix**
- Where: `Simulator.cpp:469-475`
- What: [V, read] A record cut short by a clean close is logged REJECTED (l.461-465); one cut short by a receive error (e.g. ECONNRESET) closes the client with no REJECTED line and no count.
- Why: REQ-CamSim-030: an incomplete record is logged as rejected and the connection closed.
- Fix: Apply the same `m_inBytes > 0` REJECTED line and counter on the error path (share one helper).

### `correctness:parseNumber/octal-and-hex-accepted`
- Severity: **could fix**
- Where: `Simulator.cpp:77`
- What: [V, run] `strtoull(text, &end, 0)`: `--slot 010` runs as slot 8, `--slot 0x9` as slot 9.
- Why: SDD argument table gives numbers without saying octal is accepted; `--timestamp-ns 0100` silently means 64. REQ-CamSim-031 (invalid argument refused).
- Fix: Use base 10, or state the accepted forms in the SDD and test them.

### `correctness:parseArguments/long-socket-path-status-differs`
- Severity: **could fix**
- Where: `Simulator.cpp:130, 315; docs/sdd.md:409`
- What: [V, run] A socket path of 120 characters ends with status 2 (`FAULT socket path too long`); one of 300 characters ends with status 1 (`bad argument --socket`).
- Why: SDD test list: a path longer than the socket limit ends with status 2. `ProcessBadSocketPath` tests only 120.
- Fix: Bound `--socket` by `sizeof sockaddr_un::sun_path` in one place and return one status; test both lengths.

