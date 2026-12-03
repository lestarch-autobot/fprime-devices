# System-test review, round 2 — CameraManager component package (fprime-devices `blackfly-design` @ e65e6d7; round 1 on 5d6d046)

Mode B with step 3b. Local only; nothing edited, committed or posted. [V] = verified by me from files or by running; [I] = inferred.

**Overall: NOT PASSED** — 2 must-fix, both small (R2-1 a gate that fails on the committed tree, R2-2 a false statement in the SDD). All five round-1 must-fix findings are closed.

- **CM-A1** (REQ-CamMgr-007 off L2-6): **CONFIRMED**, on condition R2-2.
- **CM-A2** (REQ-CamMgr-023 from L2-3 to L7-1): **CONFIRMED**.
- **CS-A4** (CameraSimulator L2-2 sends 32 of 69 values): **CONFIRMED**; the round-1 conditions are met.

What I ran at e65e6d7 [V], harness 6446a47: KATs (CameraManager 59 pass; CameraSimulator 15 pass, 9 skipped); `vectors/check_vectors.py` of both packages (CameraManager baseline + 7 ok; CameraSimulator 4 ok); `fth verify-plan --sdd` of the CameraManager plan. Not run: anything on the bench, `BenchTests.cpp` (needs the camera).

## Must-fix

| # | Where | What is wrong / evidence | What satisfies me |
|---|---|---|---|
| R2-1 | `CameraManager/test/system/tests/__pycache__/ldc.cpython-312.pyc`, `kat/__pycache__/test_ldc_kat.cpython-312-pytest-9.2.0.pyc` (both tracked) | On a clean checkout `fth verify-plan plan.json --tests tests --bench bench.json` exits 1: `stimulus: __pycache__ under tests is refused (delete it)` [V]. A copy of the directory without the two files exits 0 with 12 MATCH [V]. `fth run` repeats this pre-flight, so the README's commands stop here. | `git rm` both files (and ignore `__pycache__`); `verify-plan` exits 0 on the committed tree. |
| R2-2 | `CameraManager/docs/sdd.md:24` | After CM-A1 no test of section 9 covers REQ-CamMgr-007 (not L2-6, not CM-1 to CM-3) [V], but the Requirements table still gives its verification as "Unit Test, Integration Test". The plan (plan.md:166) already says "waived: unit test". | The cell reads "Unit Test", shown to the human as part of the CM-A1 diff. |

## Could-fix

| # | Where | What / evidence | Suggestion |
|---|---|---|---|
| R2-3 | `tests/planted_faults.py` `mask_one_short`; `vectors/mask_one_short/vector.json` | The collateral check `every packet id of the packet list received, and no other id` is a true consequence of the fault, not of the single-test run alone: in plan order no test before L2-1 starts slot 9 (L0-1 none, L0-2 slot 2), so in a run for record with this fault drawn it fails too [I], and unseal sends the extra check to human triage. | Add it to `fails` of `mask_one_short` (a failed set inside `fails` is accepted at unseal). `final_one_slot_off` needs nothing: its collateral reads the whole record, where slot 9 has samples from earlier tests [V, `ldc.packet_channels`]. |
| R2-4 | `test/system/plan.md:166`, `:182` (source `gen_plan.py`) | The note of 007 names unit test `ParameterSetDuringCapture`; the test is `ParameterDuringCapture` (`test/ut/names.txt:22`) [V]. The note of 023 still describes L2-3 as its system test. | Correct both notes. |
| R1-9 | `tests/test_L2_6.py` | Open as the ledger says. `gain_three` shows the check fails for a wrong set on slot 4; it does not show the stale read-back of slot 0 on a lone rerun. | Stays could-fix. |
| R1-10 | `CameraSimulator/tools/gen_registers.py:143-147` | Comment and SDD rows are corrected [V]; the reciprocal branch still has no test. | Stays could-fix. |

None of R1-6, R1-8, R1-9, R1-10 must be fixed. R1-6 and R1-8 are answered by SDD wording that says what the system test shows and which unit test shows the rest [V]; R1-11 likewise.

## Round-1 findings

| Finding | State |
|---|---|
| R1-1 | Closed [V]: baseline and 7 single-fault vectors; gate exits 0; every declared check fails in its vector. |
| R1-2 | Closed [V]: 4 ok. |
| R1-3 | Closed [V]: L0-1 covers nothing; 001 on L2-1 and L2-3. |
| R1-4 | Closed by CM-A1 [V], with R2-2. |
| R1-5 | Closed [V]: CS-A4 and CS-F5 in both ledgers; simulator SDD names the five values; SDD row and plan purpose agree. |
| R1-7 | Closed by CM-A2 [V]. |

## The two collateral checks — acceptable for the vector gate

Each is named in `vector.json` with its reason, the gate still demands that every declared check fails and that nothing else fails beyond baseline and the named one, and the project's vectors of the same two faults do the same [V]. The failure mode is a human triage row at unseal, not a false pass. R2-3 removes it for `mask_one_short`.

## Amendments

- **CM-A1 — CONFIRMED on R2-2.** L2-6 never sets a parameter during a sequence, so 007 on it was untrue; unit test `ParameterDuringCapture` is in the SDD's list for 007 [V]. The cost is that 007 has no system-level evidence, which the SDD must say (R2-2).
- **CM-A2 — CONFIRMED.** L7-1's check `final state: each sent simulator product equals the image regenerated…` compares bytes for the 18 products of slots 1 to 9 and is failed by `final_one_slot_off` in its vector [V]. It does not show 023 for the USB3 slot; CM-2 and the unit tests stay as they were.
- **CS-A4 — CONFIRMED.** Reasons as in round 1; records are now on file and the re-recorded baseline passes L2-2 with `ParameterLocked == 0` [V].

## New since round 1

- `BenchTests.cpp` (CM-F1): the stop is moved before the file writes; the assertions on dropped and discarded images are the same lines, still after the stop [V, diff]. The change is to the test only and the reason is sound [I]; images dropped during the 45 stored frames are still counted.
- CM-1 bus capture not run: the SDD row CM-1 still says the captured USB bytes parse as GenCP and USB3 Vision. The ledger records it open; the human should see it at the gate. Note, not a finding of this package's system plan.

## Step 3b (changes only)

Tautology, swallowed status, fault reach, helper KATs, blindness to the draw: unchanged, clean; the test files differ from round 1 in requirement marks only [V, diff]. Cross-test state: R1-9 open. The vector records contain no fault name [V, grep].
