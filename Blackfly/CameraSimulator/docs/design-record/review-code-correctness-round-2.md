# Code review record: correctness, round 2

- Under review: `lestarch-autobot/fprime-devices` `campaign/CamSim` @ 4fb20f1519630dfb11d115c20aa5051807bdb899 (fix commit f5557c7 on the round-1 target d28f2c2; 4fb20f1 regenerates the checklist), `Blackfly/CameraSimulator/` only.
- Intent: `docs/sdd.md`, `docs/ledger.md` (P33..P36 and the section "Code review, round 1 of 3").
- Round 2 of 3. Local only; nothing posted. Same finding keys as round 1. [V] verified (read / run), [I] inference. Paths relative to `Blackfly/CameraSimulator/`.

Result: 0 must fix open, 5 could fix open (0 new).

## Round-1 must fix, re-reviewed

### `correctness:CameraCore::afterWrite/trigger-mode-on-while-acquiring`
- State: **closed**
- Evidence: [V, run] CameraCore.cpp:209-211 ends the free-running frames when TriggerMode is written non-zero. Round-1 reproduction against the optimized program: no frame in 1.5 s after the write (was 3). Test `Stream.TriggerModeOnWhileAcquiring` passes.

### `correctness:Simulator::pump/frame-stalls-after-64-records`
- State: **closed**
- Evidence: [V, run] `m_moreOutput` (Simulator.cpp:514, 565, 614) makes `run()` poll with a zero time-out after a pass that ended at the limit. Reproduction: 16384-byte transfers, SingleFrame: leader, 1494 transfers and trailer arrive with nothing sent (was 63 transfers). Inputs are still polled each pass; a full socket ends the pass with `m_moreOutput` false, so no spin [V, read]. Test `Process.ProcessLongFrame` passes.

### `correctness:CameraCore::handleCommand/leader-after-stop-ack`
- State: **closed**
- Evidence: [V, run] `afterWrite` now runs before `acknowledge` (CameraCore.cpp:180-184). Round-1 reproduction (frames waiting, simulator held, client caught up, stop): the acknowledgement is followed by the trailer of the frame in flight only, no leader (was nine). Same order for the stream-enable clear [V, read].

### `correctness:RegisterModel::read/read-count-above-1012-answered`
- State: **closed (design change accepted)**
- Evidence: [V] The Captain's reason checks out: `pathfinder/truth/03-gencp-status-01908168.trace` has READMEM at 0x60000000 with count 1013 answered OK with a 1024-byte acknowledgement (1012 data bytes, length field 1013), and count 4000 answered 0x8002. The code matches; SDD Table 3 (l.115-117) and P34 now say so. Two small errors in the new SDD text are a new could fix (stale-doc:sdd/table3-read-count-row-cites-wrong-trace).

## New must fix

None.

## Round-1 could fix, still open (declined in the ledger; unchanged severity)

- `correctness:CameraCore::streamRecord/sirm-sizes-read-live-mid-frame`
- `correctness:CameraCore::streamReset/pending-start-survives-reset`
- `correctness:Simulator::readClient/receive-error-not-logged-rejected`
- `correctness:parseNumber/octal-and-hex-accepted` (declined with reason: `--pixel-format` is hexadecimal; accepted)
- `correctness:parseArguments/long-socket-path-status-differs`

