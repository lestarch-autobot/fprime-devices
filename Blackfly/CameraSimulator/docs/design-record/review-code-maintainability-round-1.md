# Code review record: maintainability, round 1

- Under review: `lestarch-autobot/fprime-devices` `campaign/CamSim` @ d28f2c23d0f31d88190d8a42287c705f8c39faff, `Blackfly/CameraSimulator/` only; base 28425ba3f0ae108f30559369fa54b175659cda06.
- Intent: `docs/sdd.md` (REQ-CamSim-001..042), `docs/ledger.md` (P23..P32).
- Procedure: `lestarch-autobot/fprime` `system-campaign-skills` @ 5b5e110 (review contract, registry, phase-review-loop). Local only; nothing posted.
- Round 1 of 3. [V] verified (read = by reading the code at the lines given; run = by running the program), [I] inference.
- Paths are relative to `Blackfly/CameraSimulator/`.

Result: 1 must fix, 3 could fix.

## Must fix

### `maintainability:gen_registers.py/default-input-does-not-reproduce-table`
- Severity: **must fix**
- Where: `tools/gen_registers.py:33, 143`
- What: [V, run] Run as written, the generator reads `pathfinder/genicam/blackfly_regtable.json` of this branch and produces a `RegisterTable.cpp` that differs from the committed one. The committed table is reproduced byte for byte only from the 142-feature JSON of branch `campaign/regtable` @ bf327cd, which is not in this branch and not named in the generator, the generated header, or the SDD.
- Why: The two generated files are the register model (P26). The next person to run the documented generator silently replaces the 142-feature table with a smaller one; nothing detects it.
- Fix: Commit the 142-feature input beside the generator (or pin its path and SHA-256 in the generator and fail on mismatch), write the input's hash into the generated headers, and add a test or CI step that regenerates and diffs.

## Could fix

### `maintainability:gen_registers.py/side-effects-and-no-checks`
- Severity: **could fix**
- Where: `tools/gen_registers.py:31-143`
- What: [V, read] One 110-line `main` writes `RegisterAddresses.hpp` into the tree as a side effect while printing the table to standard output; files are opened without `with`; duplicate generated symbol names are not checked.
- Why: Generator is the reviewed source of two C++ files.
- Fix: Write both outputs explicitly (`--out-dir`), fail on a duplicate name, close files.

### `maintainability:CameraCore.cpp/duplicated-constants-and-helpers`
- Severity: **could fix**
- Where: `CameraCore.cpp:20-26, 34-46, 388-401, 413-417; RegisterModel.cpp:27-39, 55-58, 288-289; RegisterModel.hpp:39-44; Simulator.hpp`
- What: [V, read] SIRM addresses are defined in `CameraCore.cpp` and `RegisterModel.hpp`; the 1 MiB record limit three times (`MAX_RECORD_BYTES`, `RECORD_MAX_BYTES`, `MAX_TRANSFER_BYTES`); little-endian load/store helpers twice; the locked-while-acquiring list twice; the transfer-size choice twice; `TRIGGER_SOURCE_SOFTWARE = 31` in `CameraCore.cpp:26`, `StreamTests.cpp:16`, `LoadTests.cpp:281` instead of from the generator (P31).
- Why: One change needs edits in several places; two of the copies already feed correctness:CameraCore::streamRecord/sirm-sizes-read-live-mid-frame.
- Fix: One definition each; emit enumeration values used by code from `gen_registers.py`.

### `maintainability:Simulator.cpp/long-functions-and-unused-parameters`
- Severity: **could fix**
- Where: `Simulator.cpp:252-353, 438-511; CameraCore.cpp:111-184, 186, 75, 237, 331`
- What: [V, read] `Simulator::start` is about 100 lines, `readClient` 73 with the header decoded in three places, `handleCommand` about 75. `afterWrite(requestId)`, `powerUp(nowNs)`, `streamReset(nowNs)`, `streamRecord(nowNs)` take parameters they do not use.
- Why: Readability; unused parameters suggest behaviour that is not there.
- Fix: Split start-up into log / memory / signals / socket steps; drop the unused parameters.

