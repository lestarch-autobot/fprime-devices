# System-test review, round 3 (last) — CameraManager component package (fprime-devices `blackfly-design` @ dc47444; round 2 on e65e6d7)

Mode B with step 3b. Local only; nothing edited, committed or posted. [V] = verified by me from files or by running; [I] = inferred.

**Overall: PASSED** — no must-fix open. Stage 2 of this package is closed on my side: step 3b is on file (rounds 1 and 2; unchanged here) and no gate fails.

- **CM-A1** (REQ-CamMgr-007 off L2-6): **CONFIRMED**; its condition R2-2 is met.
- **CM-A2** (REQ-CamMgr-023 from L2-3 to L7-1): **CONFIRMED**.
- **CS-A4** (CameraSimulator L2-2 sends 32 of 69 values): **CONFIRMED**.

All three change the approved test tables and go to the human as plan-change diffs (contract §2).

## Gates run at dc47444, clean checkout, harness 6446a47 [V]

| Gate | Result |
|---|---|
| `fth verify-plan plan.json --tests tests --bench bench.json --sdd ../../docs/sdd.md` (CameraManager) | exit 0: plan ok, 49 requirement ids in the SDD table, stimulus 12 MATCH, 0 FAIL |
| `vectors/check_vectors.py` (CameraManager) | exit 0: baseline and 7 single-fault vectors ok |
| `vectors/check_vectors.py` (CameraSimulator) | exit 0: 4 ok |
| KATs | CameraManager 59 pass; CameraSimulator 15 pass, 9 skipped (need the simulator binary) |

## Round-2 findings

| Finding | State |
|---|---|
| R2-1 must | Closed [V]: no compiled file is tracked; `test/.gitignore` added; `verify-plan` exits 0 on the committed tree. |
| R2-2 must | Closed [V]: `sdd.md:24` gives REQ-CamMgr-007 as "Unit Test". |
| R2-3 could | Closed [V]: the packet-id check is the fourth entry of `fails` of `mask_one_short` in `planted_faults.py` and `faults-menu.json`; the vector names no collateral and still passes the gate. |
| R2-4 could | Closed [V]: both notes corrected in `gen_plan.py` and `plan.md`. |

## Open, could-fix (none blocks)

| # | What |
|---|---|
| R1-9 | L2-6: the read-back of `camera0.ExposureTime` can be stale on a lone rerun, because the reference camera keeps its values [I]. |
| R1-10 | `gen_registers.py`: the reciprocal branch has no unit test. |

## Notes for the human gate

- CM-1 bus capture was not run (bench kernel lockdown); SDD row CM-1 still says the captured USB bytes parse. The ledger records it open.
- CS-F5 is open: five values the camera takes and the simulator does not.
- The ledger's round-2 table says "SDD section 3" for the Requirements table; it is section 2. Wording only.
- Not verified by me in any round: the bench measurements, that `RegisterTable.cpp` regenerates from `gen_registers.py`, and `BenchTests.cpp` on the camera.
