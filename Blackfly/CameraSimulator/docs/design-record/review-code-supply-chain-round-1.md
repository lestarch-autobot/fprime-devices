# Code review record: supply-chain, round 1

- Under review: `lestarch-autobot/fprime-devices` `campaign/CamSim` @ d28f2c23d0f31d88190d8a42287c705f8c39faff, `Blackfly/CameraSimulator/` only; base 28425ba3f0ae108f30559369fa54b175659cda06.
- Intent: `docs/sdd.md` (REQ-CamSim-001..042), `docs/ledger.md` (P23..P32).
- Procedure: `lestarch-autobot/fprime` `system-campaign-skills` @ 5b5e110 (review contract, registry, phase-review-loop). Local only; nothing posted.
- Round 1 of 3. [V] verified (read = by reading the code at the lines given; run = by running the program), [I] inference.
- Paths are relative to `Blackfly/CameraSimulator/`.

Result: 0 must fix, 2 could fix.

## Could fix

### `supply-chain:test/ut/process-tests-spawn-and-write-tmp`
- Severity: **could fix**
- Where: `test/ut/ProcessHarness.cpp:74-122; test/ut/ProcessTests.cpp`
- What: [V, read] The unit tests fork and exec the program named by `CAMSIM_UT_BINARY`, write under `/tmp/camsim-ut-XXXXXX` and read `/proc`. No network, no new dependency, no workflow change.
- Why: `ci-test-runtime-policy`: subprocess spawn plus writes outside the tree are indicators that need a stated reason.
- Fix: State in the SDD test section that process tests exec the built program and use a private `mkdtemp` directory, removed after.

### `supply-chain:tools/gen_all_parameters.py/inputs-unpinned`
- Severity: **could fix**
- Where: `tools/gen_all_parameters.py; test/int/all_parameters.json`
- What: [V, read] `all_parameters.json` is generated from CameraManager sources of another branch; the output does not record their revision.
- Why: Reproducibility of a committed generated file.
- Fix: Write the source revision and file hashes into the JSON.

