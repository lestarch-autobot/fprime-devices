# System-test review, round 1 — CameraManager component package (fprime-devices `blackfly-design` @ 5d6d046, base 87dc9c4)

Mode B with step 3b. Local only; nothing edited, committed or posted. [V] = verified by me from files or by running; [I] = inferred.

**Overall: NOT PASSED** (5 must-fix: R1-1 to R1-5). **CS-A4: CONFIRMED**, on condition R1-5. **`StartSlices`: kills the mutant, sound.**

What I ran [V]: `pytest kat` (CameraManager 59 pass; CameraSimulator 15 pass, 9 skipped), `fth verify-plan --sdd` (plan ok, 49 ids in the SDD table), both `vectors/check_vectors.py`, and a unit-test build of both components at 5d6d046 (fprime 433db6e) with three mutants. Not verified: every bench measurement quoted to me, and that `RegisterTable.cpp` regenerates from `gen_registers.py` (its input is on another branch).

## Findings

| # | Sev | Where | What is wrong / evidence | What satisfies me |
|---|---|---|---|---|
| R1-1 | must-fix | `CameraManager/test/system/vectors/` (README.md:16, 50) | The directory holds `check_vectors.py` only. `python3 vectors/check_vectors.py` → `FAIL no vector for planted fault(s): ack_timeout_long, final_one_slot_off, gain_three, mask_one_short, rate_four, rate_fourteen, saved_gain_one` [V]. README says a baseline and one vector per fault exist. Five of the seven faults are new to this plan, so "fails exactly the declared checks" has no record behind it; markers 800+ mean the project's vectors cannot stand in. | Baseline + 7 single-fault records, `check_vectors.py` green, one ledger line with the run ids. |
| R1-2 | must-fix | `CameraSimulator/test/system/vectors/{baseline,parameters_not_started}` | Stale after this lane: `check_vectors.py` → `FAIL baseline`, `FAIL parameters_not_started` (L2-2 `recorded-not-sent` for the 37 removed commands; L0-1 fails the `SIMULATOR_SHA256` check, expected-verdicts still hold L2-2 FAIL on `ParameterLocked`) [V]. The vectors were not touched in 87dc9c4..5d6d046. Ledger :382 still says "4 ok". | Re-record baseline and the L2-2 vector with the new simulator; 4 ok; ledger corrected. |
| R1-3 | must-fix | `gen_plan.py:27-30`, `tests/test_L0_1.py:8`, plan.md §4 | L0-1 `covers` REQ-CamMgr-001 (control the camera through USB3 or socket). The test sends `version.VERSION` only; no camera is commanded and no check reads a camera [V]. L0-1 is also not a row of SDD §9 [V]. | Remove REQ-CamMgr-001 from L0-1 (traceability of 001 = L2-1, L2-3, which do show it), or drop L0-1 from this plan and keep it as the entry gate of §1. |
| R1-4 | must-fix | `tests/test_L2_6.py:8-21`, SDD §9 row L2-6 | `covers` REQ-CamMgr-007 (a parameter set **during** a capture sequence reaches the camera at the next start). Every set is sent before `START_CAPTURE` or after `STOP_CAPTURE`; no second start follows [V]. The plan note admits it. The test would pass with 007 broken. | Either add the case (set `camera4.GAIN` during the sequence, stop, start again, check the read-back of the second start), or take 007 off L2-6 in plan and SDD §9 (the SDD edit is a plan-change diff for the human). |
| R1-5 | must-fix | CS-A4 records | `CS-A4` and `CS-F5` appear in no ledger and not in the SDD: only in `plan.md:51`, `gen_plan.py:58-60`, `l2_2_not_sent.json` [V, grep]. Five values the camera takes and the simulator does not are removed from the test with no finding on file; SDD Limits does not name `AutoExposureExposureTimeLowerLimit` or `AasRoi*` [V]. SDD row says "each off its default", plan says "but the shutter mode". | Ledger entries CS-A4 and CS-F5 (open, with the five names); SDD Limits names the five; SDD row and plan purpose say the same; the changed purpose goes to the human as a plan-change diff (contract §2). |
| R1-6 | could-fix | `tests/test_L2_1.py` metric, plan.md §5 | REQ-CamMgr-043 is 1500 ms; the only check is `<= 2 s` at the coordinator. A slot answering at 1.9 s passes. | Add `<= 1.5 s` as a check of this plan, or state in the SDD row that the system test shows 2 s only. |
| R1-7 | could-fix | `tests/test_L2_3.py:8` | REQ-CamMgr-023 (pixel bytes unchanged) is mapped to L2-3, whose check is size and format only. L7-1's `final state: each sent simulator product equals the image regenerated…` does show it for slots 1-9, and a planted fault fails it. | Map 023 to L7-1 (keep L2-3 as size/format). |
| R1-8 | could-fix | `tests/test_L3_2.py:8` | REQ-CamMgr-046 is 10 s of transport waits per start (`START_BUDGET_MS`); the check is first product file <= 30 s after process start. A 25 s start passes. | Check t(slot CAPTURING) − t(`CaptureStarted`) <= 10 s, or mark the row partial. |
| R1-9 | could-fix | `tests/test_L2_6.py:23`, 3b (4) | Read-back of `camera0.ExposureTime` 20000: the reference camera keeps values across flight-software restarts (CameraSimulator ledger :370) and the restore to 1000 reaches the camera only at a later start of slot 0. A second run of L2-6 alone passes with the write missing [I]. | Start slot 0 once with a different value first, or end the test with a start after the restore. |
| R1-10 | could-fix | `CameraSimulator/test/ut/CoreTests.cpp:317-337` | `PowerUpFlagsOfUnsnapshottedFeatures` checks the flags register of 10 features; its comment says flags, value and limits. The new `reciprocal` branch of `gen_registers.py:143-147` has no test. The SDD unit-test table has no row for this test [V, grep] (`SelectorEntryRegisters` has none either, from before this lane). | Add one value and one limit row, one row for a reciprocal feature, and the SDD row; or correct the comment and add the SDD row. |
| R1-11 | note | `tests/test_L5_2.py`, plan.md §4 | REQ-CamMgr-017 is shown through `ControlFailed` of the first exchange (the REQ-040 path), as the plan note says; SDD §9 row L5-2 does not say so. | One clause in the SDD row at the next SDD change. |
| R1-12 | note | `CameraManager/test/ut/ComponentTestsA.cpp:51-106` | `StartSlices` fixes the clock limit only to (200, 300] ms; the no-clock branch (`CameraManager.cpp:566-570`) has no test [I, grep of `test/ut`]; answer waits of the stand-in are not on the clock, so the 1350 ms bound mixes two time bases. | None needed for this lane. |

## 1. CameraManager package

- Every SDD §9 `L` row has a test; the 12 test files equal the project's of the same id except docstring, markers and `req` marks; `ldc.py`, the KATs and `bench.json` actions are the project's [V, diff]. Nothing is weakened against the project.
- Honest `covers` [V by reading test and check function]: L0-2/022, L2-1/001, 012, 013, 016, 022, L2-2/006, 034, L2-3/001, 034, L2-6/006, 008, L3-1/006, 008, L3-2/012, L3-4/012, L5-1/019, 021, L5-2/018, 021, L7-1/012, 022. Not honest or weak: R1-3, R1-4, R1-6, R1-7, R1-8, R1-11.
- Planted faults, by reading [I until R1-1 is done]: each of the seven changes one command of its own test and I find no check outside the declared `fails` that it would fail; the `stored_only` forms keep `mask_one_short` and `final_one_slot_off` to their lists.

Step 3b:
1. Tautology — clean, except R1-9. Checks read product files, simulator logs, ground files and UUT events and channels; none reads what the harness wrote.
2. Swallowed status — clean: no tester component; `cmdDisp.OpCodeError == 0` in every window.
3. Planted fault reach — clean: bodies have no module state and match one command of the drawn test; `final_one_slot_off` leaves slot 9 off, and every test sets its own mask.
4. Cross-test state — should fix: R1-9. L5-1 sets and returns its own bench.
5. Helper KATs — clean: every check function the tests use has a KAT; 59 pass [V].
- Blind to the draw — clean: no test or helper reads the run directory or the draw [V, grep].

## 2. Amendment CS-A4 — CONFIRMED, on condition R1-5 (and R1-2)

- Not a weakening of REQ-CamSim-001/006/026 in effect: with 69 values 36 were never written, so 33 reached the simulator; now 32 are written and `ParameterLocked == 0` is a check that can pass instead of a standing FAIL (ledger :337, :362) [V from ledger; counts in `l2_2_not_sent.json` 8+23+1+5 = 37, KAT holds test, file and list equal — passes].
- The 32 values removed for the camera's own refusal or lock are right to remove: the camera is the truth and a list it refuses is a wrong stimulus [I, bench facts not verified by me]. Register write coverage of the others stays with unit test `RegisterWriteAll`.
- The five CS-F5 values are different: the list was cut there to fit the simulator. That is acceptable only as a recorded open finding, which today it is not (R1-5).
- SDD Tests rows `AllParameters` are in step with the test, apart from the wording in R1-5.

## 3. CS-F1 unit tests

- `Control.PriorityAvailability`: real oracle. With the seven lines of `RegisterModel::recompute` removed it fails and the other 13 `Control.*` tests pass [V]. It covers all four combinations of the two modes. Change is minimal (bit 30 of one register).
- `Control.PowerUpFlagsOfUnsnapshottedFeatures` and the changed `SelectorEntryRegisters`: both fail with `RegisterTable.cpp` of 87dc9c4 and pass at 5d6d046 [V]. The ten literals equal `regsnap-power-up-01908168.txt` [V]. Limits: R1-10.
- SDD in step for the power-up paragraph, the recompute sentence and the `PriorityAvailability` row [V]; not for the test list (R1-10).

## 4. `StartSlices` — kills the mutant, sound

- At 5d6d046 it passes, 3 runs of 3 [V]. With the clock condition removed from `CameraManager.cpp:560-562` it fails at `ComponentTestsA.cpp:97`: `worstSlowWrites` 7 for 3 [V]. The older bounds (lines 100-101) alone would still pass that mutant; line 97 is what kills it.
- Not flaky by construction: a 100 ms sleep is never shorter, so no slice holds more than 3 slow writes; one slice of about 13 needs two writes inside 250 ms. Limits in R1-12.
