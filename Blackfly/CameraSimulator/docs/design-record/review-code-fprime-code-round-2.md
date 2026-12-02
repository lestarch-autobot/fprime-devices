# Code review record: fprime-code, round 2

- Under review: `lestarch-autobot/fprime-devices` `campaign/CamSim` @ 4fb20f1519630dfb11d115c20aa5051807bdb899 (fix commit f5557c7 on the round-1 target d28f2c2; 4fb20f1 regenerates the checklist), `Blackfly/CameraSimulator/` only.
- Intent: `docs/sdd.md`, `docs/ledger.md` (P33..P36 and the section "Code review, round 1 of 3").
- Round 2 of 3. Local only; nothing posted. Same finding keys as round 1. [V] verified (read / run), [I] inference. Paths relative to `Blackfly/CameraSimulator/`.

Result: 0 must fix open, 1 could fix open (0 new).

## Notes

[V, read] `FW_ASSERT(rgb != nullptr)` and the period assertion added in `ImageRenderer.cpp:93, 127`; both hold for every caller.

## New must fix

None.

## Round-1 could fix, taken and closed [V, read]

- `fprime-code:Main.cpp/function-static-mutable-objects`

## Round-1 could fix, still open (declined in the ledger; unchanged severity)

- `fprime-code:Simulator::start/unchecked-returns`

