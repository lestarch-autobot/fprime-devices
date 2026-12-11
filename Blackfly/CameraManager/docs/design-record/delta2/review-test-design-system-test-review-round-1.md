review rounds: 3 (source: prompt) — round 1, Mode A (plan review), lestarch-autobot/fprime-devices `delta2/CameraManager` at 8468c427fdf33eba9b8c211ddaee6512c82c4984, `Blackfly/CameraManager`

# System-test design review, CameraManager Delta 2, round 1

Reviewer: system-test-review (agent file at lestarch-autobot/fprime 90bc322). Local review only; nothing posted; artifact not edited.
Context read: `docs/ask.md` (with "Delta 2 to the ask"), `docs/ssdd.md`, `allocation.md`, `interface-rulings.md` of ldc-project 3a9c0cc; the project plan of the same commit for the tests this plan copies.
Not reviewed (per prompt): C++, `tests/test_*.py`, `ldc.py`, `kat/`, `vectors/` (the ten-slot vectors were read only as evidence of how a declared fault behaved).

## Tool results (fth v0.1.29, fb09828)

| Check | Result |
|---|---|
| `fth verify-plan test/system/plan.json --sdd docs/sdd.md` | plan ok: 15 tests, 10 planted faults, 35 waived requirements, 53 requirement ids in the SDD; 6 warnings (single covering test: REQ-CamMgr-016, 017, 018, 019, 023, 046) |
| `fth render-sdd-tests --check test/system/plan.json docs/sdd.md` | Tests table agrees with the plan (15 tests) |
| `gen_plan.py` rerun in a scratch directory | `plan.json` byte-identical |
| `fth render-plan` | `plan.md` identical |
| `fth planted-faults-menu` | `faults-menu.json` identical; `max_count` 2, 10 tests covered (>= 4), one `uut-state` fault |
| `fails` predicates against evidence lines | all verbatim |
| SDD verification column against unit-test list and `covers` | every "Unit Test" requirement has a unit test; REQ-CamMgr-002 and 032 "Integration Test" are CM-1 (stated in the plan) |

## Findings

| Key | Tag | Class | Site | Finding | Rewrite |
|---|---|---|---|---|---|
| RED-SINGLE | must-fix | redundancy | `plan.json` `requirements` REQ-CamMgr-016, 017, 018, 023 (also 019, 046); `gen_plan.py` | Six requirements have one system test and name it in `verification` ("L5-2 + unit test", note "One system test"). The design skill accepts one test only with a waiver whose `verification` names no test. For 016 (L2-1, `mask_one_short`), 017 and 018 (L5-2, `ack_timeout_long`) and 023 (L7-1, `final_one_slot_off`) the single test carries a planted fault, so a draw of that fault removes the only system verification; if the draw refuses these, the menu's only `uut-state` fault cannot be drawn. | REQ-016: add it to `covers` of L2-19, L2-21 and L5-9, which already check `State` and `SlotStates`. REQ-023: add a second test that compares a simulator product with the regenerated image (L3-2 already transmits six products), or waive in the skill's form. REQ-017, 018, 019, 046: give each a second planted-fault-disjoint test, or record the waiver in the skill's form with the reason now in the note. |
| TICK-L52 | must-fix | pass by construction | `plan.json` decision 6; L5-2 check `event camera0.ImageTimeout count == 1`; `docs/sdd.md` section 9 row L5-2 | Decision 6 and the SDD row say L5-2 "judges the image timeout on the 10 Hz rate group". The check is a count over a 62 s window with no trigger: a timeout counted as 5 ticks of 100 ms (0.5 s, the Delta 2 regression the task names) and one of 5 s both give exactly one event. No system check carries the duration. The SSDD red flag "Camera managers at 10 Hz" asks the campaign to show the timeouts unchanged. | Add to L5-2: `t(event camera0.ImageTimeout) - t(event camera0.CaptureStarted of the second sequence) within [5.0, 5.2] s` with rationale "`IMAGE_TIMEOUT` 5000 ms plus one 100 ms tick, SDD 3.12, plus event_reorder". Or strike the claim from decision 6 and the SDD row and state that the duration is shown by unit test `ImageTimeoutAtTickPeriods` only. |
| FAULT-L71-COLLATERAL | must-fix | fault menu honesty | `tests/planted_faults.py` `L7_1`; `faults-menu.json` `final_one_slot_off` | The ten-slot vector of this fault (`vectors/final_one_slot_off/expected-verdicts.json`) fails five predicates; `every dictionary channel of the packet list has a ground sample` is one and is recorded as "collateral" in `vector.json`, not in `fails`. The Delta 2 declaration keeps four. By the skill any failed predicate outside `fails` on a planted test is an unexplained failure and a human trigger at unseal. `mask_one_short` does declare its packet predicate, so the two are inconsistent. | Add `"every dictionary channel of the packet list has a ground sample"` to `L7_1` and regenerate the menu, or give in the plan the reason slot 11's channels are sampled although the slot never captures after the restart of L7-1. |
| L71-LOAD | must-fix | constant without valid source | `plan.json` L7-1 rationale for `slot 0 products in the first 20 s >= 57` | The rationale cites "12 images/s, 294 MB/s, at or below 300 MB/s" (amendment A17). That is the ten-slot figure (3 + 9). With twelve slots the procedure gives 3 + 11 = 14 images/s, which at the same 24.5 MB per image [I: 294/12] is 343 MB/s, above the 300 MB/s the rationale itself sets as the limit. The same text is in the project plan; this plan repeats it for a test it changed. | Recompute and state the twelve-slot load and the limit it is held against (A21 moved the store to the NVMe drive), or set `camera0.FRAME_RATE_PRM_SET(1.0)` so the load is 12 images/s and change the bound to `>= 19`. |
| UT-CONFIG-ASSERT | must-fix | unit-test list: named failure path | `docs/sdd.md` 3.5 (line 218) against section 8 `SlotRange` | 3.5 says `configure` asserts a slot above `MAX_SLOT`, a tick period of zero and a largest image of zero. Only the slot assertion has a unit test. The tick period is the divisor of the image-timeout count introduced for Delta 2. | Extend `SlotRange` or add `ConfigureAsserts`: "`configure` with `tickPeriodMs` 0 asserts; with `maxPayloadBytes` 0 asserts", REQ-CamMgr-052. |
| L21-LOAD | could-fix | constant without source | `plan.json` L2-1 procedure | Twelve rates sum to 17.6 images/s (ten-slot plan: 13.0). No rationale states the load or that the store holds it; the SSDD red flag "Twelve slots: memory and storage rate" says the write rate with twelve slots is not measured. A drop fails `per slot: image indexes 0..n-1 with no gap` for a reason that is not CameraManager's. | Add a rationale line with the load in MB/s and the measured store rate it is below, or lower the rates of slots 10 and 11 to 1.0. |
| REQ050-IDLE | could-fix | assertion strength | `plan.json` L2-21, L5-9; `requirements` REQ-CamMgr-050 | "No fault at startup" is shown only indirectly, by `CameraOpenFailed count == 1` over a window that holds the boot. "Slot idle" is not read before `START_CAPTURE` in either test. | After `SET_ENABLE_MASK(0xFFF)` add `bracket (2 Health samples)` and the check `W1: cameraCoordinator.SlotStates before START_CAPTURE: twelve slots IDLE` (L2-21 and L5-9), and `W1: event camera10.CameraOpenFailed count == 0 before START_CAPTURE dispatched`. |
| L59-WAIT | could-fix | constant without source | `plan.json` L5-9 `wait 15 s` | SDD 3.11 says the failed open of a USB3 slot is not limited by the component and is measured by CM-3. The 15 s that must hold twelve `SlotFaulted` events has no source. | Rationale line: "15 s: socket open fails within 1 s (3.11); USB3 open failure measured by CM-3 at <value> s", or replace the wait with `wait for cameraCoordinator.SlotFaulted(slot=0) (timeout 15 s)`. |
| SDD-TWO-L-TABLES | could-fix | SDD test table | `docs/sdd.md` section 8 (lines 598 to 618) and section 9 | The generated `fth:tests` table of L tests sits under "8. Unit-test list", and section 9 holds a second, hand-written L table with different descriptions and without L0-1. Two descriptions of one test can drift; only the first is checked by `fth render-sdd-tests --check`. | Move the `fth:tests` block to section 9 and delete the hand-written L rows there, keeping CM-1 to CM-3; keep the parenthetical limits (for example the 2 s of L2-1) in the plan's `purpose` or notes. |
| TRACE-TEXT | could-fix | traceability wording | `plan.json` `requirements` REQ-CamMgr-034, REQ-CamMgr-007 | REQ-034 reads "L2-2, L2-3 + unit test"; the SDD verifies it by Integration Test only and no unit test lists it. REQ-007 is waived to unit test but its note opens "One system test: L2-6". | REQ-034: `verification` "L2-2, L2-3". REQ-007 note: "No system test: L2-6 sets the values while capture is stopped; ...". |
| PKT-ORDER | low-confidence | fault menu determinism | `tests/planted_faults.py` `L2_1` (`every packet id of the packet list received, and no other id`) | The ten-slot vector note says the packet predicate fails "in a run of this test alone". Whether it fails under `mask_one_short` in a full run depends on whether a packet of camera11 was received earlier in the judged span. I could not settle this without the Delta 2 check functions. | State in the plan the span the predicate is judged over (the window of L2-1), so the declared failure does not depend on run order. |
| REQ050-TRACE | low-confidence | traceability (outside this lane) | `docs/sdd.md` REQ-CamMgr-050 "Traces to" | REQ-050 traces to REQ-LDC-017 and 026. The system requirement its two tests verify in the project plan is REQ-LDC-112, which `allocation.md` gives to "system", not to CameraManager. | For the requirements reviewer or the project campaign: trace REQ-CamMgr-050 to REQ-LDC-112, or record why not. |

## Totals

| Tag | Count |
|---|---|
| must-fix | 5 |
| could-fix | 5 |
| low-confidence | 2 |

## Verdict

CHANGES REQUIRED. The plan is mechanically sound (fth checks pass, plan, rendering and menu regenerate identically, `fails` verbatim, system deployment, evidence outside the component's telemetry through product and ground files). Five points block approval: single-test requirements without the waiver form, three of them on fault-carrying tests; the 10 Hz timeout claim of L5-2 that the check cannot fail on; an undeclared failing predicate of the only `uut-state` fault; a ten-slot load figure in L7-1; two `configure` assertions without a unit test.

## Checked and found in order

- Deployment: `Ldc`, the system deployment, no harness component.
- Delta 2 scope: twelve slots (L2-1, L7-1, masks 0xFFF, `SlotRange`), unfitted slots (L2-21, L5-9, `UnfittedSlotStartup`, `UnfittedSlotStart`), tick period (`ImageTimeoutAtTickPeriods`, `StartIndependentOfTicks`, `TickFloodWhileBusy`).
- Startup events reach the record (ten-slot record holds events from 0.007 s of boot), so `count == 1` in L2-21 and L5-9 does see a fault raised at startup.
- The replacement of the project's `cameraN.SlotFaulted` by `CameraOpenFailed` plus the coordinator's `SlotFaulted(slot)` is stated with its reason (decision 5) and matches SDD 5.4.
- New faults `stop_one_slot_only`, `unfitted_not_enabled`, `none_one_not_enabled`: applicable by command rewrite, listed predicates fail and no other listed check does, no persistent state, `ripples_to` empty is honest.

## Disagreement log

Round 1: none (no author response yet).

## Open findings carried to round 2

must-fix: RED-SINGLE, TICK-L52, FAULT-L71-COLLATERAL, L71-LOAD, UT-CONFIG-ASSERT.
could-fix: L21-LOAD, REQ050-IDLE, L59-WAIT, SDD-TWO-L-TABLES, TRACE-TEXT.
low-confidence: PKT-ORDER, REQ050-TRACE.
