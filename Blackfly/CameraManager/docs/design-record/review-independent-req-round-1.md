review rounds: 3 (source: prompt) — round 1 — requirements pass — separate session (not inline)

# Requirements review, round 1 — Blackfly::CameraManager (campaign CamMgr)

- Artifact: `lestarch-autobot/fprime-devices` `blackfly-design` @ 2c1a25a, `Blackfly/CameraManager/docs/sdd.md` section 2 (44 rows) and its waiver table (section 7, "Out-of-scope failure").
- Intent: `lestarch-autobot/ldc-project` `devel` @ d73d731 `docs/ssdd.md` (24 rows allocated to CameraManager, Table 1, `### Fault detection and response`, `## Red flags`) and `docs/ask.md`.
- Rules: `lestarch-autobot/fprime` `system-campaign-skills` @ 5b5e110, `requirements-review.agent.md`, `fprime-requirements-review/SKILL.md`.
- Marks: [V] checked in the named file; [I] inference.
- Human rulings applied as non-findings: no `Svc.DpCatalog`; TimeSync kept; one image pool; orphan scan of the previous boot; simulator requirements in the CameraSimulator SDD; three extra commands.

## Request elements (listed before reading the rows)

| # | Element | Source |
|---|---|---|
| E1 | All ten slots store images in one sequence | REQ-LDC-001 |
| E2 | Connection selected at startup: USB3, or local socket with the same USB3 Vision messages | REQ-LDC-002, ask "same manager runs with the USB3 backend or the simulated backend" |
| E3 | Control and streaming comply with USB3 Vision 1.0 and GenCP 1.0 | REQ-LDC-003, ask "GenICam" |
| E4 | Feature addresses equal the device description | REQ-LDC-004 |
| E5 | Each slot has the Table 1 parameters | REQ-LDC-005 |
| E6 | Each parameter settable by command, restored after reboot once saved | REQ-LDC-006 |
| E7 | Read-back values in telemetry after capture start | REQ-LDC-007 |
| E8 | Refused parameter value: WARNING_HI, slot faulted, no capture | REQ-LDC-008, F-1 |
| E9 | Frame rate within 5 percent over 60 s while nothing is dropped | REQ-LDC-009, ask "independently configured imaging rates" |
| E10 | START starts every enabled slot | REQ-LDC-015 |
| E11 | STOP ends the sequence on every slot within 2 s | REQ-LDC-016 |
| E12 | Capture-on-boot begins within 30 s of startup | REQ-LDC-017 |
| E13 | Slot state disabled, idle, capturing, faulted in telemetry | REQ-LDC-021 |
| E14 | Start not acknowledged within the timeout parameter: fault and warning | REQ-LDC-022, F-5 |
| E15 | No image for the timeout parameter: fault and warning | REQ-LDC-023, F-5 |
| E16 | Connection lost during capture: fault and warning | REQ-LDC-024, F-6 |
| E17 | Faulted until the next capture start, which retries | REQ-LDC-026, F-4, F-7 |
| E18 | Wrong-size image discarded and counted per slot | REQ-LDC-027, F-8 |
| E19 | One RAW product per image holding camera pixel data | REQ-LDC-033 |
| E20 | Product records slot, sequence, index, capture time, width, height, pixel format | REQ-LDC-034 |
| E21 | Index from zero, plus one per stored image | REQ-LDC-036 |
| E22 | Image that cannot be stored: warning, lost count per slot, capture continues | REQ-LDC-040 (shared) |
| E23 | Images faster than storage dropped and counted per slot | REQ-LDC-041, F-11 |
| E24 | Parameter change during capture applies at the next start | REQ-LDC-077 |

## Per-requirement

Rows not listed pass RQ-1 to RQ-4.

| ID | RQ-1 | RQ-2 | RQ-3 | RQ-4 |
|---|---|---|---|---|
| REQ-CamMgr-001 | pass | pass | pass | fail → req-weak-verification:REQ-CamMgr-001 |
| REQ-CamMgr-006 | pass | pass | pass | pass (see RS-3) |
| REQ-CamMgr-008 | pass | fail → req-unclear:REQ-CamMgr-008 | pass | pass |
| REQ-CamMgr-030 | pass | fail → req-unclear:REQ-CamMgr-030 | pass | pass |
| REQ-CamMgr-031 | pass | fail → req-unclear:REQ-CamMgr-031 | pass | pass |
| REQ-CamMgr-042 | pass | pass | pass | pass (see RS-4) |
| REQ-CamMgr-043 | pass | pass | pass | pass (see RS-1, E11) |
| REQ-CamMgr-044 | pass | fail → req-contains-design:REQ-CamMgr-044 | pass | pass |
| all other rows (001-041 less the above) | pass | pass | pass | pass |

Hardware-manager identity: section 3.9 names the identity registers and expected replies, and External References names the datasheet and device description by revision and hash [V]. Pass.

## Request trace (RS-1)

| Request element (quoted) | REQ-IDs | Covered? |
|---|---|---|
| E1 "every slot shall store images during one capture sequence" | 012, 022 | pass |
| E2 "USB3, or a local socket carrying the same USB3 Vision messages" | 001 | pass |
| E3 "comply with USB3 Vision 1.0 and GenCP 1.0" | 002, 031-033, 036, 037 | pass |
| E4 "addresses shall equal those in the ... device description" | 003, 004 | pass |
| E5 "the camera parameters of Table 1" | 005 (72 features and 2 timeouts; compared with Table 1 group by group [V]) | pass |
| E6 "settable by command and restored after reboot once saved" | 005, 006 | pass |
| E7 "report its camera's read-back parameter values" | 008 | pass |
| E8 "refuses ... WARNING_HI event and fault the slot, preventing its capture" | 009, 010 | pass |
| E9 "frame-rate parameter within 5 percent over 60 s" | 034, 006, 035 | pass |
| E10 "start a capture sequence on every enabled slot" | 012 | pass |
| E11 "end the capture sequence on every slot within 2 s" | 013, 043 | fail → req-set-gap:"within 2 s" |
| E12 "capture shall begin within 30 s of startup" | 012, 038, 039 | fail → req-set-gap:"within 30 s of startup" |
| E13 "idle, capturing or faulted in telemetry" | 016 | pass (disabled is the coordinator's, ruling R-7) |
| E14 "does not acknowledge capture start ... within its timeout parameter" | 017 | pass |
| E15 "no image for its timeout parameter" | 018 | pass |
| E16 "connection is lost during capture" | 019 | pass |
| E17 "stay faulted until the next capture start, which tries it again" | 020, 021 | pass |
| E18 "size differs ... discarded and counted per slot" | 027 | pass |
| E19 "one RAW data product holding camera pixel data" | 022, 023 | pass |
| E20 "slot, sequence, image index, capture time ..., width, height and pixel format" | 024, 025 | pass |
| E21 "start at zero and increase by one per stored image" | 026 | pass |
| E22 "cannot be stored ... capture continuing" | 029, 030 | pass (count and event are ImageCatalog's) |
| E23 "faster than they can be stored shall be dropped and counted" | 028 | pass |
| E24 "apply from the next capture start" | 007 | pass |

## Fault scenarios (RS-2)

| Interface / input / resource | Scenario | REQ-ID or waiver | Covered? |
|---|---|---|---|
| capture request | start while capturing | 014 | pass |
| capture request | stop while not capturing | 015 | pass |
| capture request | full queue | waiver, section 7 (assertion, `Svc.FatalHandler`) | pass (waived) |
| camera | absent, cannot be opened | 020 | pass |
| camera | wrong identity | 004 | pass |
| camera | no acknowledgement, slow acknowledgement | 017, 040, 041 | pass |
| camera | acknowledgement for another command | 036 | pass |
| camera | parameter refused, feature locked | 009, 011 | pass |
| camera | left acquiring by an earlier process | 039 | pass |
| camera | no image | 018 | pass |
| camera | wrong-size image, bad trailer | 027 | pass |
| camera | out-of-step stream transfer | 037 | pass |
| camera | disconnect, read error | 019 | pass |
| camera | frames missing from block IDs | 035 | pass |
| image buffer | refused | 029 | pass |
| image buffer | none when an image arrives | 028 | pass |
| image buffer | image larger than any buffer the store can give (`PIXEL_FORMAT` 16-bit or RGB at full size) | none | fail → req-set-no-fault-coverage:image buffer/payload larger than buffer |
| parameters | value out of range | waiver, section 7 (camera refuses, 009) | pass (waived) |
| parameters | `ACK_TIMEOUT`, `IMAGE_TIMEOUT` zero | waiver, section 7 | pass (waived) |
| parameters | `ACK_TIMEOUT` above 1500 ms | none | fail → req-set-gap:"within 2 s" (same finding) |
| parameters | `IMAGE_TIMEOUT` shorter than the frame period | none | fail → req-set-no-fault-coverage:IMAGE_TIMEOUT/shorter than frame period |
| parameters | parameter file missing | waiver, section 7 (`Svc.PrmDb`) | pass (waived) |
| scheduler tick | full queue | 044 | pass |
| trace file | cannot be written | 033 | pass |
| component thread | not answering | waiver, section 7 (`Svc.Health`) | pass (waived) |

## Consistency (RS-3)

- Unique IDs [V].
- REQ-CamMgr-006 ("every parameter that holds a value") and REQ-CamMgr-011 (locked or unavailable parameter skipped) cannot both be met as written → req-set-inconsistent:REQ-CamMgr-006+REQ-CamMgr-011.
- REQ-CamMgr-013 ("report the slot idle") and REQ-CamMgr-041 (stop not acknowledged faults the slot) have the same shape → req-set-inconsistent:REQ-CamMgr-013+REQ-CamMgr-041 (could fix: one is the nominal case of the other).

## Scope (RS-4)

- REQ-CamMgr-042 restates a coding rule the campaign already enforces (no allocation after initialization) → req-set-out-of-scope:REQ-CamMgr-042.

## Findings

| Key | Tag | Class | Row / element | Finding | Rewrite |
|---|---|---|---|---|---|
| req-set-gap:"within 2 s" | **must fix** | req-set-gap | REQ-LDC-016; REQ-CamMgr-043; `ACK_TIMEOUT` | [V] REQ-CamMgr-043 bounds the stop answer at `ACK_TIMEOUT` plus 500 ms. `ACK_TIMEOUT` is any `U32`. Above 1500 ms the parent's 2 s is not met; the ledger (P14) says so. No row bounds the stop for every permitted parameter value. Elicitation: the bound is new behaviour. | REQ-CamMgr-043: "A capture stop request shall be answered with an idle or faulted report within 1500 ms." Add: "The wait for the acknowledgement of a capture stop shall be the smaller of `ACK_TIMEOUT` and 1000 ms." |
| req-set-gap:"within 30 s of startup" | **must fix** | req-set-gap | REQ-LDC-017; REQ-CamMgr-012 | [V] No row bounds how long a capture start takes. The design has a 10 s budget (`START_BUDGET_MS`) and a unit test for it (`StartBudget`, traced to REQ-CamMgr-040), with no requirement behind either. | Add: "A capture start request shall be answered with a capturing or faulted report within `START_BUDGET` of transport waits." State the value in the Configuration table. |
| req-set-no-fault-coverage:image buffer/payload larger than buffer | **must fix** | req-set-no-fault-coverage | image buffer | [V] `PIXEL_FORMAT` allows 16-bit and RGB formats (49 MB and 73.5 MB at full size [I]); the store's buffers are 25 MiB (`Ldc/ImageStore/ImageStore.fpp`). No row and no waiver says what the slot does when no buffer can ever hold the image. Elicitation. | Add: "A capture start whose read-back payload size exceeds the configured largest image shall fault the slot with a `WARNING_HI` event." |
| req-set-inconsistent:REQ-CamMgr-006+REQ-CamMgr-011 | **must fix** | req-set-inconsistent | REQ-CamMgr-006, 011 | [V] Contradiction in the letter: "every parameter that holds a value" against "shall be skipped". | REQ-CamMgr-006: "Each capture start shall write to the camera every parameter that holds a value and is not skipped under REQ-CamMgr-011." |
| req-contains-design:REQ-CamMgr-044 | **must fix** | req-contains-design | REQ-CamMgr-044 | [V] "arriving at a full queue" names the message queue. Editorial. | "A scheduler tick the component cannot accept shall be discarded, capture continuing." |
| req-unclear:REQ-CamMgr-008 | **could fix** | req-unclear | REQ-CamMgr-008 | [V] "every Parameters table feature", yet an unavailable feature is not read (section 3.7, test `ReadBackUnavailable`). | "... of every Parameters table feature the camera reports available." |
| req-unclear:REQ-CamMgr-030 | **could fix** | req-unclear | REQ-CamMgr-030 | [V] "shall send" has no receiver; the reader cannot tell a notice from the product itself. | "Before handing over each product, the component shall announce its slot, sequence, index and capture time on its image notice output." |
| req-unclear:REQ-CamMgr-031 | **could fix** | req-unclear | REQ-CamMgr-031 | [V] "1024" is the configuration constant `CONTROL_TRACE_CAPACITY` written as a literal. | "... of the first `CONTROL_TRACE_CAPACITY` control exchanges ..." with the value in the Configuration table. |
| req-weak-verification:REQ-CamMgr-001 | **could fix** | req-weak-verification | REQ-CamMgr-001 | [V] Unit Test is listed first, but no unit test can observe the USB3 transport (unit-test list, "UsbTransport (gap)"). | "Integration Test, Unit Test". |
| req-set-no-fault-coverage:IMAGE_TIMEOUT/shorter than frame period | **could fix** | req-set-no-fault-coverage | `IMAGE_TIMEOUT`, `FRAME_RATE` | [I] At the plan's lowest frame rate (0.2 Hz, period 5 s) the default `IMAGE_TIMEOUT` (5000 ms) faults a healthy slot. Tagged could fix: the response (fault) is defined; only the trap is undocumented. | Waiver line in section 7: "`IMAGE_TIMEOUT` not above the frame period: operations; the slot faults per REQ-CamMgr-018." |
| req-set-inconsistent:REQ-CamMgr-013+REQ-CamMgr-041 | **could fix** | req-set-inconsistent | REQ-CamMgr-013, 041 | [V] Same shape as 006+011, nominal against fault case. | REQ-CamMgr-013: "A capture stop request the camera acknowledges with success shall end acquisition and report the slot idle." |
| req-set-out-of-scope:REQ-CamMgr-042 | **could fix** | req-set-out-of-scope | REQ-CamMgr-042 | [V] Process rule restated as a requirement; verified only by inspection. | Delete the row, or keep it as a line of the checklist. |

## Totals
must fix: 5   could fix: 7   open disagreements: 0

## Disagreement log
| Round | Key | Author position | Reviewer position | Status |
|---|---|---|---|---|
| — | — | — | — | none |

must fix: 5  could fix: 7  open disagreements: 0
