# Code review record: security, round 1

- Under review: `lestarch-autobot/fprime-devices` `campaign/CamSim` @ d28f2c23d0f31d88190d8a42287c705f8c39faff, `Blackfly/CameraSimulator/` only; base 28425ba3f0ae108f30559369fa54b175659cda06.
- Intent: `docs/sdd.md` (REQ-CamSim-001..042), `docs/ledger.md` (P23..P32).
- Procedure: `lestarch-autobot/fprime` `system-campaign-skills` @ 5b5e110 (review contract, registry, phase-review-loop). Local only; nothing posted.
- Round 1 of 3. [V] verified (read = by reading the code at the lines given; run = by running the program), [I] inference.
- Paths are relative to `Blackfly/CameraSimulator/`.

Result: 0 must fix, 0 could fix.

## Notes

Untrusted input: client bytes on the socket, `argv`, the `--genicam-zip` file. Traced to their sinks [V, read; not fuzzed]:
- record length -> `m_in` (Simulator.cpp:442-481): bounded, oversize payload skipped through a 256-byte scratch.
- command length -> rejected before use (CameraCore.cpp:114-117).
- read count -> copy capped at 1012 (RegisterModel.cpp:125); write data -> 1004 bytes at most, asserted 1024.
- SIRM sizes -> capped at 1 MiB on write and by the payload left on send.
- Width/Height/Offset -> range-checked against recomputed limits before the renderer.
- `FW_ASSERT` in `handleRecord` (Simulator.cpp:433): header validated first (l.490-492), not reachable.
No client-reachable assertion, out-of-range index or unbounded copy found. The default `/tmp` socket path was ruled on in the design review and is not raised again. See correctness:CameraCore::streamRecord/sirm-sizes-read-live-mid-frame for a client-driven record flood (availability of a test tool only).

## Findings

None.
