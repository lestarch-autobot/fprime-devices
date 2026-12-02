# Code review record: operational-consequences, round 2

- Under review: `lestarch-autobot/fprime-devices` `campaign/CamSim` @ 4fb20f1519630dfb11d115c20aa5051807bdb899 (fix commit f5557c7 on the round-1 target d28f2c2; 4fb20f1 regenerates the checklist), `Blackfly/CameraSimulator/` only.
- Intent: `docs/sdd.md`, `docs/ledger.md` (P33..P36 and the section "Code review, round 1 of 3").
- Round 2 of 3. Local only; nothing posted. Same finding keys as round 1. [V] verified (read / run), [I] inference. Paths relative to `Blackfly/CameraSimulator/`.

Result: 0 must fix open, 4 could fix open (1 new).

## Round-1 must fix, re-reviewed

### `operational:Simulator::run/poll-failure-exits-zero`
- State: **closed**
- Evidence: [V, read; not run] `failed` flag and `EXIT_FAULT = 4` (Simulator.cpp:599, 628, 652-655; Simulator.hpp:14); SDD l.237 lists status 4. No test (new could fix).

## New must fix

None.

## New could fix

### `operational:Simulator::run/exit-status-4-untested`
- Severity: **could fix**
- Where: `Simulator.cpp:626-630, 652-655`
- What: [V, grep] No test names `EXIT_FAULT`; the path is covered by no test.
- Why: New behaviour (P35) without evidence; hard to provoke from outside.
- Fix: Accept and say so in the SDD test section, or inject the failure through a seam.

## Round-1 could fix, still open (declined in the ledger; unchanged severity)

- `operational:Simulator::start/silent-startup-failures`
- `operational:Simulator::start/zip-read-single-call`
- `operational:Simulator::logLine/blocking-log-write-in-frame-loop`

