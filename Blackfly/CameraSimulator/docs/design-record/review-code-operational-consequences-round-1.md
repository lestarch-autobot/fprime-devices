# Code review record: operational-consequences, round 1

- Under review: `lestarch-autobot/fprime-devices` `campaign/CamSim` @ d28f2c23d0f31d88190d8a42287c705f8c39faff, `Blackfly/CameraSimulator/` only; base 28425ba3f0ae108f30559369fa54b175659cda06.
- Intent: `docs/sdd.md` (REQ-CamSim-001..042), `docs/ledger.md` (P23..P32).
- Procedure: `lestarch-autobot/fprime` `system-campaign-skills` @ 5b5e110 (review contract, registry, phase-review-loop). Local only; nothing posted.
- Round 1 of 3. [V] verified (read = by reading the code at the lines given; run = by running the program), [I] inference.
- Paths are relative to `Blackfly/CameraSimulator/`.

Result: 1 must fix, 3 could fix.

## Must fix

### `operational:Simulator::run/poll-failure-exits-zero`
- Severity: **must fix**
- Where: `Simulator.cpp:617-620, 639`
- What: [V, read; not run] When `ppoll` fails with anything but EINTR the loop logs `FAULT poll failed`, breaks, and `run()` returns `EXIT_OK` unless the log failed.
- Why: SDD l.235: status 0 means SIGTERM or a completed `--render`. A test script that checks the exit status sees a clean end. Contract: reporting success for an operation that failed.
- Fix: Return a non-zero status after this fault (add or reuse a status and list it in the SDD exit table).

## Could fix

### `operational:Simulator::start/silent-startup-failures`
- Severity: **could fix**
- Where: `Simulator.cpp:196-198, 304-306; Main.cpp:18-24`
- What: [V, read] Some startup failures end with status 2 and no message anywhere: `sigprocmask`/`signalfd` failure, `--render` file not creatable or not written, `--render` buffer refused.
- Why: REQ-CamSim-031 is met (non-zero), but the operator gets no cause; other startup faults log `FAULT ...`.
- Fix: Print one line to standard error (render) or the log (server) before each such return.

### `operational:Simulator::start/zip-read-single-call`
- Severity: **could fix**
- Where: `Simulator.cpp:288`
- What: [V, read] The device description file is read with one `read()` and refused unless it returns the whole size. [I] A short read (signal, network file system) refuses a good file as `cannot read the device description file`.
- Why: REQ-CamSim-031 names an unusable file, not a short read. Checked-returns rule.
- Fix: Read in a bounded loop until the size is reached or `read` returns 0 or an error.

### `operational:Simulator::logLine/blocking-log-write-in-frame-loop`
- Severity: **could fix**
- Where: `Simulator.cpp:53-68, 240-250`
- What: [V, read] Every log line is a blocking `write` on the only thread. [I] With the log on a pipe or slow disk a stalled reader stops frame service; the result shows as `LATE`.
- Why: REQ-CamSim-015 timing; the SDD default log is standard output.
- Fix: Say in the SDD that the log sink must not block (file or `/dev/null` for timing runs), or note the cause next to `LATE` in the log table.

