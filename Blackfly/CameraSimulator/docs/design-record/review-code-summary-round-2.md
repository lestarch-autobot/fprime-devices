# Code review summary: CamSim, round 2

- Under review: `lestarch-autobot/fprime-devices` `campaign/CamSim` @ 4fb20f1519630dfb11d115c20aa5051807bdb899 (fix commit f5557c7 on the round-1 target d28f2c2; 4fb20f1 regenerates the checklist), `Blackfly/CameraSimulator/` only.
- Intent: `docs/sdd.md`, `docs/ledger.md` (P33..P36 and the section "Code review, round 1 of 3").
- Round 2 of 3. Local only; nothing posted. Same finding keys as round 1. [V] verified (read / run), [I] inference. Paths relative to `Blackfly/CameraSimulator/`.

## Per-reviewer results (open findings)

| Reviewer | must fix | could fix |
|---|---|---|
| security | 0 | 0 |
| supply-chain | 0 | 2 |
| fprime-code | 0 | 1 |
| stale-documentation | 0 | 2 |
| design | 0 | 2 |
| design-principles | 0 | 0 |
| architecture | 0 | 0 |
| test-quality | 0 | 5 |
| correctness | 0 | 5 |
| operational-consequences | 0 | 4 |
| maintainability | 0 | 4 |
| **total** | **0** | **25** |

## Round-1 must fix

| Key | State |
|---|---|
| `correctness:CameraCore::afterWrite/trigger-mode-on-while-acquiring` | closed |
| `correctness:Simulator::pump/frame-stalls-after-64-records` | closed |
| `correctness:CameraCore::handleCommand/leader-after-stop-ack` | closed |
| `correctness:RegisterModel::read/read-count-above-1012-answered` | closed (design change accepted) |
| `operational:Simulator::run/poll-failure-exits-zero` | closed |
| `test-quality:StopEndsFrames/harness-does-not-pump-on-ack` | closed |
| `test-quality:NoAnswerTable/read-count-row-not-tested` | closed |
| `test-quality:StreamTests/trigger-on-and-long-frame-untested` | closed |
| `test-quality:LoadTests/five-hz-and-nine-instances-not-as-specified` | closed |
| `test-quality:SlotsDiffer/not-full-size-per-format` | closed |
| `stale-doc:sdd/startup-probe-logged-refused` | closed |
| `maintainability:gen_registers.py/default-input-does-not-reproduce-table` | closed |

## Outstanding must-fix items

None. No new must fix in the changed code.

## New could fix (5)

- `stale-doc:sdd/table3-read-count-row-cites-wrong-trace` (docs/sdd.md:116-117)
- `test-quality:NoAnswerTable/read-count-cut-not-asserted` (test/ut/CoreTests.cpp:339-349)
- `test-quality:ProcessNineInstances/interval-follows-test-triggers` (test/ut/LoadTests.cpp:370-422)
- `operational:Simulator::run/exit-status-4-untested` (Simulator.cpp:626-630, 652-655)
- `maintainability:test/int/__pycache__/compiled-files-committed` (test/int/__pycache__/*.pyc)

## Catastrophic

None.

## Verdict

Ready from this review: no must fix open. 25 could fix open (20 carried from round 1 and declined in the ledger, 5 new); 6 round-1 could fix were taken and are closed.

## What was run

- Fix diff d28f2c2..4fb20f1 read in full (sources, tests, generator, SDD, ledger).
- Built at pinned `nasa/fprime` 433db6e2: optimized program (no sanitizer) and sanitizer test executable.
- Round-1 reproductions re-run against the optimized program: all three correctness defects gone.
- Generator run against the pinned input (output equals the committed files) and the in-branch input (refused).
- Reference trace searched for READMEM counts above 1012: the camera answers 1013 with 1012 bytes and 4000 with 0x8002.
- Unit tests: 44 of 44 pass here with `CAMSIM_UT_BINARY` set to the optimized program (sanitizer test executable), load tests included; this machine is not the 1.9 GHz reference, so the load figures are not for record.

## Not covered

`ppoll` failure path (exit 4) judged by reading; `StopAckOrder` not run against the old code; integration tests not run (known).
