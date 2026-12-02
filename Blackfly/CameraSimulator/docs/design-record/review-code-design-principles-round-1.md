# Code review record: design-principles, round 1

- Under review: `lestarch-autobot/fprime-devices` `campaign/CamSim` @ d28f2c23d0f31d88190d8a42287c705f8c39faff, `Blackfly/CameraSimulator/` only; base 28425ba3f0ae108f30559369fa54b175659cda06.
- Intent: `docs/sdd.md` (REQ-CamSim-001..042), `docs/ledger.md` (P23..P32).
- Procedure: `lestarch-autobot/fprime` `system-campaign-skills` @ 5b5e110 (review contract, registry, phase-review-loop). Local only; nothing posted.
- Round 1 of 3. [V] verified (read = by reading the code at the lines given; run = by running the program), [I] inference.
- Paths are relative to `Blackfly/CameraSimulator/`.

Result: 0 must fix, 0 could fix.

## Notes

Checked against `jpl-design-principles`: bounded resources (fixed queues of 4 and 9, no allocation after start), single thread, fail-visible log, margins (known P28 CPU figure, not raised again). No finding of its own. It concurs with, and does not repeat: correctness:Simulator::pump/frame-stalls-after-64-records (a bounded loop without a guarantee of progress), operational:Simulator::run/poll-failure-exits-zero (a fault reported as success), test-quality:LoadTests/five-hz-and-nine-instances-not-as-specified (margin evidence).

## Findings

None.
