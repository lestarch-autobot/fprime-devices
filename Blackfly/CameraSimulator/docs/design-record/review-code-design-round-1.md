# Code review record: design, round 1

- Under review: `lestarch-autobot/fprime-devices` `campaign/CamSim` @ d28f2c23d0f31d88190d8a42287c705f8c39faff, `Blackfly/CameraSimulator/` only; base 28425ba3f0ae108f30559369fa54b175659cda06.
- Intent: `docs/sdd.md` (REQ-CamSim-001..042), `docs/ledger.md` (P23..P32).
- Procedure: `lestarch-autobot/fprime` `system-campaign-skills` @ 5b5e110 (review contract, registry, phase-review-loop). Local only; nothing posted.
- Round 1 of 3. [V] verified (read = by reading the code at the lines given; run = by running the program), [I] inference.
- Paths are relative to `Blackfly/CameraSimulator/`.

Result: 0 must fix, 2 could fix.

## Notes

Ledger proposals judged:
| Proposal | Judgement |
|---|---|
| P23 software triggers below 1 Hz | Sound; follows the 1 Hz register minimum. |
| P24 restart timing | [I] Fitted to one trace; acceptable, stated as such. |
| P25 SingleFrame / MultiFrame | Sound; frame count minimum 2 [V]. |
| P26 142-feature table | Sound, but see maintainability:gen_registers.py/default-input-does-not-reproduce-table. |
| P27 AllParameters | Weakens evidence; finding below. |
| P28 CPU budget | Known, ruled by the human; not raised. |
| P29 optimized program for timing | Sound; see test-quality:ProcessFrameRate/highest-rate-not-run-shows-pass. |
| P30 rejected records in EXIT counts | Sound. |
| P31 trigger-source values | Sound; value 31 is hand-copied (maintainability). |
| P32 reference images seen by the author only | Open: the checksums come from the renderer under test; they prove no change, not correctness, until a second person looks. Already on the ledger. |
The stop, trigger and long-frame defects are design-relevant (acknowledge-then-act order; no wake-up for unsent records) and are recorded once, under correctness.

## Could fix

### `design:library.cmake/camsim-not-in-library-build`
- Severity: **could fix**
- Where: `library.cmake (repo root); CMakeLists.txt`
- What: [V, grep] Nothing outside the directory adds `Blackfly/CameraSimulator`; only `test/project` builds it. [I] A deployment that includes `fprime-devices` does not build `blackfly-camsim`.
- Why: The integration tests need the program beside `Ldc`; the SDD does not say how it is built for that.
- Fix: Say in the SDD how the program is built for integration (stand-alone project), or register the directory.

### `design:P27/all-parameters-run-yields-no-frame`
- Severity: **could fix**
- Where: `docs/ledger.md (P27); test/int/camsim_integration_test.py`
- What: [V, read] With every parameter set the trigger mode leaves the simulator with no frame; `AllParameters` checks accepted start only.
- Why: No evidence that a frame is delivered under the full parameter set.
- Fix: Add a second pass with the trigger parameters at defaults and require one frame.

