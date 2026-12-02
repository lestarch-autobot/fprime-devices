# Code review record: stale-documentation, round 1

- Under review: `lestarch-autobot/fprime-devices` `campaign/CamSim` @ d28f2c23d0f31d88190d8a42287c705f8c39faff, `Blackfly/CameraSimulator/` only; base 28425ba3f0ae108f30559369fa54b175659cda06.
- Intent: `docs/sdd.md` (REQ-CamSim-001..042), `docs/ledger.md` (P23..P32).
- Procedure: `lestarch-autobot/fprime` `system-campaign-skills` @ 5b5e110 (review contract, registry, phase-review-loop). Local only; nothing posted.
- Round 1 of 3. [V] verified (read = by reading the code at the lines given; run = by running the program), [I] inference.
- Paths are relative to `Blackfly/CameraSimulator/`.

Result: 1 must fix, 4 could fix.

## Must fix

### `stale-doc:sdd/startup-probe-logged-refused`
- Severity: **must fix**
- Where: `docs/sdd.md:267; Simulator.cpp:379-408`
- What: [V, run] The SDD says the startup probe of another instance appears as `CLIENT REFUSED`. With no client connected the serving instance logs `CLIENT CONNECTED sndbuf ...` then `CLIENT DISCONNECTED`; `REFUSED` appears only when a client is already connected.
- Why: False statement in the approved SDD (contract: a false SDD claim is must fix). A log reader counts a connection that never was a client.
- Fix: Correct the sentence to both cases (one line).

## Could fix

### `stale-doc:sdd/slotsdiffer-versus-referenceimages`
- Severity: **could fix**
- Where: `docs/sdd.md:425, 419, 442; tools/make_reference.py:2`
- What: [V, read] SDD l.425 and the `make_reference.py` docstring say `SlotsDiffer` compares the ten stored reference images; the test that does is `ReferenceImages` (ImageTests.cpp:344-360), as l.419 and l.442 say.
- Why: The SDD contradicts itself.
- Fix: Name `ReferenceImages` in both places.

### `stale-doc:test/project/CMakeLists.txt/configure-command-incomplete`
- Severity: **could fix**
- Where: `test/project/CMakeLists.txt:2`
- What: [V, run] The command in the comment fails at configure (`No build root found for: .../Blackfly/CameraSimulator`); it needs `-DFPRIME_PROJECT_ROOT=<fprime-devices>`.
- Why: The only build instruction in the directory does not work as written.
- Fix: Add the option to the comment.

### `stale-doc:sdd/exit-status-table-incomplete`
- Severity: **could fix**
- Where: `docs/sdd.md:235; Simulator.cpp:196-203, 259-263`
- What: [V, read] Status 2 is described as a socket error at startup; it is also returned for a refused buffer, an unreadable description file and a failed `--render` write. Status 3 is also returned when the log cannot be opened. SIGINT also ends with 0.
- Why: The exit table is the operator interface.
- Fix: List each cause under its status.

### `stale-doc:checklist/stamped-at-base-and-undispositioned`
- Severity: **could fix**
- Where: `docs/checklist.md:9, 57-129`
- What: [V, read] The checklist is stamped at the base commit 28425ba3f0ae. Rows 4.1, 4.4, 4.5 are UNCHECKED (`no coverage/summary.txt`) although `docs/coverage/` is delivered; 14 rows are NO with raw tool output and no ruling (e.g. 3.27 division guard at CameraCore.cpp:304 is guarded at l.302; 5.4 D7-D9 ask for FPP items of a program that has no model); owner and contributors are placeholders.
- Why: The delivered checklist does not describe the delivered code.
- Fix: Re-run at the head commit and rule on each NO row (fixed, accepted with reason, or not applicable: not a component).

