# Code review record: maintainability, round 2

- Under review: `lestarch-autobot/fprime-devices` `campaign/CamSim` @ 4fb20f1519630dfb11d115c20aa5051807bdb899 (fix commit f5557c7 on the round-1 target d28f2c2; 4fb20f1 regenerates the checklist), `Blackfly/CameraSimulator/` only.
- Intent: `docs/sdd.md`, `docs/ledger.md` (P33..P36 and the section "Code review, round 1 of 3").
- Round 2 of 3. Local only; nothing posted. Same finding keys as round 1. [V] verified (read / run), [I] inference. Paths relative to `Blackfly/CameraSimulator/`.

Result: 0 must fix open, 4 could fix open (1 new).

## Round-1 must fix, re-reviewed

### `maintainability:gen_registers.py/default-input-does-not-reproduce-table`
- State: **closed**
- Evidence: [V, run] With `git show bf327cd:Blackfly/pathfinder/genicam/blackfly_regtable.json` the generator output equals the committed `RegisterTable.cpp` and leaves `RegisterAddresses.hpp` unchanged; the in-branch JSON is refused with exit 1 (SHA-256 pin, tools/gen_registers.py:18, 41-42).

## New must fix

None.

## New could fix

### `maintainability:test/int/__pycache__/compiled-files-committed`
- Severity: **could fix**
- Where: `test/int/__pycache__/*.pyc`
- What: [V] f5557c7 commits two `.pyc` files.
- Why: Build products in the tree; they change with every Python version.
- Fix: Remove them and ignore `__pycache__/`.

## Round-1 could fix, still open (declined in the ledger; unchanged severity)

- `maintainability:gen_registers.py/side-effects-and-no-checks`
- `maintainability:CameraCore.cpp/duplicated-constants-and-helpers`
- `maintainability:Simulator.cpp/long-functions-and-unused-parameters` (narrowed: `afterWrite` parameter removed)

