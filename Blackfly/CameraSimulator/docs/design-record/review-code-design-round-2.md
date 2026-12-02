# Code review record: design, round 2

- Under review: `lestarch-autobot/fprime-devices` `campaign/CamSim` @ 4fb20f1519630dfb11d115c20aa5051807bdb899 (fix commit f5557c7 on the round-1 target d28f2c2; 4fb20f1 regenerates the checklist), `Blackfly/CameraSimulator/` only.
- Intent: `docs/sdd.md`, `docs/ledger.md` (P33..P36 and the section "Code review, round 1 of 3").
- Round 2 of 3. Local only; nothing posted. Same finding keys as round 1. [V] verified (read / run), [I] inference. Paths relative to `Blackfly/CameraSimulator/`.

Result: 0 must fix open, 2 could fix open (0 new).

## Notes

Proposals judged: P33 (load tests skipped without the optimized program) sound, and visible as skips. P34 (Table 3 follows the trace) sound; verified against the trace. P35 (exit status 4; write before acknowledgement; TriggerMode; continued output pass; client before accept) sound. [V, read] Serving and closing the client before `accept` cannot hand stale poll results to a new client: `readClient` uses `m_clientFd` only. P36 (input pinned by SHA-256) sound; the JSON stays on another branch, which the generator now states.

## New must fix

None.

## Round-1 could fix, still open (declined in the ledger; unchanged severity)

- `design:library.cmake/camsim-not-in-library-build`
- `design:P27/all-parameters-run-yields-no-frame`

