# Code review record: stale-documentation, round 2

- Under review: `lestarch-autobot/fprime-devices` `campaign/CamSim` @ 4fb20f1519630dfb11d115c20aa5051807bdb899 (fix commit f5557c7 on the round-1 target d28f2c2; 4fb20f1 regenerates the checklist), `Blackfly/CameraSimulator/` only.
- Intent: `docs/sdd.md`, `docs/ledger.md` (P33..P36 and the section "Code review, round 1 of 3").
- Round 2 of 3. Local only; nothing posted. Same finding keys as round 1. [V] verified (read / run), [I] inference. Paths relative to `Blackfly/CameraSimulator/`.

Result: 0 must fix open, 2 could fix open (1 new).

## Round-1 must fix, re-reviewed

### `stale-doc:sdd/startup-probe-logged-refused`
- State: **closed**
- Evidence: [V, read] SDD l.269 states both cases, as measured in round 1.

## New must fix

None.

## New could fix

### `stale-doc:sdd/table3-read-count-row-cites-wrong-trace`
- Severity: **could fix**
- Where: `docs/sdd.md:116-117`
- What: [V] The row says the 1013-1024 behaviour is recorded in `03b-gencp-malformed`; the reads are in `03-gencp-status-01908168.trace`. Only counts 1013 and 4000 were recorded; the 1024/1025 boundary is the simulator's choice, not a measurement.
- Why: Table 3 is the design of record; its source should be checkable.
- Fix: Name `03-gencp-status` and say which counts were measured.

## Round-1 could fix, taken and closed [V, read]

- `stale-doc:sdd/slotsdiffer-versus-referenceimages`
- `stale-doc:test/project/CMakeLists.txt/configure-command-incomplete`
- `stale-doc:sdd/exit-status-table-incomplete`

## Round-1 could fix, still open (declined in the ledger; unchanged severity)

- `stale-doc:checklist/stamped-at-base-and-undispositioned` (narrowed: now stamped at f5557c7 and the NO rows are ruled in the ledger; rows 4.4 and 4.5 still read UNCHECKED although coverage is delivered)

