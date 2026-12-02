# Code review record: fprime-code, round 1

- Under review: `lestarch-autobot/fprime-devices` `campaign/CamSim` @ d28f2c23d0f31d88190d8a42287c705f8c39faff, `Blackfly/CameraSimulator/` only; base 28425ba3f0ae108f30559369fa54b175659cda06.
- Intent: `docs/sdd.md` (REQ-CamSim-001..042), `docs/ledger.md` (P23..P32).
- Procedure: `lestarch-autobot/fprime` `system-campaign-skills` @ 5b5e110 (review contract, registry, phase-review-loop). Local only; nothing posted.
- Round 1 of 3. [V] verified (read = by reading the code at the lines given; run = by running the program), [I] inference.
- Paths are relative to `Blackfly/CameraSimulator/`.

Result: 0 must fix, 2 could fix.

## Could fix

### `fprime-code:Simulator::start/unchecked-returns`
- Severity: **could fix**
- Where: `Simulator.cpp:300-302, 288, close() calls`
- What: [V, read] `sigemptyset`, `sigaddset` and most `close` results are cast to void without a stated reason; `strncpy` relies on a prior length check (l.132, 319).
- Why: Checked-returns rule of `fprime-cpp-design` (every return checked or the discard justified).
- Fix: Assert on the signal-set calls; add a one-line reason at each deliberate discard.

### `fprime-code:Main.cpp/function-static-mutable-objects`
- Severity: **could fix**
- Where: `Main.cpp:11-12`
- What: [V, read] `simulator` and `options` are function-static mutable objects (checklist row 3.7 flags them, no ruling).
- Why: `fprime-cpp-design` mutable-global rule; the reason (size, kept off the stack) is sound but unwritten.
- Fix: Add the reason as a comment and rule the checklist row.

