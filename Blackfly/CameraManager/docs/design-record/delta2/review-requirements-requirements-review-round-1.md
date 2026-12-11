review rounds: 3 (source: prompt) — round 1 — artifact lestarch-autobot/fprime-devices `delta2/CameraManager` @ 8468c427fdf33eba9b8c211ddaee6512c82c4984, `Blackfly/CameraManager/docs/sdd.md` section 2 "Requirements" (REQ-CamMgr-001 to -053)

# Requirements review, CameraManager Delta 2, round 1

- Reviewer: `requirements-review.agent.md` and `fprime-requirements-review` skill, read from lestarch-autobot/fprime `system-campaign-skills` @ 90bc32288f9c74bd11fd44349d9f40eb469e23ef. Separate session, not inline.
- Intent input: lestarch-autobot/ldc-project `devel` @ 3a9c0cc9b17dd2b75d1c9575b08dbee77f8b5221, `docs/ask.md` (whole file), and the task given to the author.
- Context read (read-only): `docs/ssdd.md`, `docs/design-record/allocation.md`, `interface-rulings.md`, `sketch/Capture.fpp` of the same project commit.
- Delta reviewed: `git diff 4ff9422e 8468c427 -- Blackfly/CameraManager`. C++ not read. The FPP model was opened only for its Delta 2 diff (comments only).
- RQ-1..4 run on all 53 rows (round 1); RS-1..4 run on the whole set.
- Nothing was posted to GitHub. The artifact was not edited.

## Request elements (RS-1)

Original ask, CameraManager's part:

1. "control 10 FLIR blackfly cameras to capture imagery at different rates"; "must support independently configured imaging rates"
2. "critical properties exposed as parameters, such that they can be configured by command and persisted"
3. "use GenICam to control these cameras"; answer 5 "Pull the XML, and consume it to make a staticly configured thing"
4. "flight-grade, well tested"
5. "the same manager runs with the USB3 backend or the simulated backed"; answer 4 "If libusb is a standard library, use it"
6. "saved to disk as data products (one-per-image) directly as RAW images"
7. Selection downstream by "indexes into the capture" and "range of time": each image carries index and time
8. Answer 9 "Support full rates for now"

Delta 2 and the author's task:

9. "Need up-to 12 cameras"; ruling 3 "Yes, allow up to 12 cameras."
10. Ruling 3 "Don't fail if the project only has 10."; task "an unfitted slot must not fail the deployment"
11. Held ruling "YEs move to 10Hz"; task "tick at 10 Hz instead of 1 Hz"
12. Task "timeouts ... counted in ticks must keep their durations"
13. Task "start steps counted in ticks must keep their durations"
14. Item 5 "stop capturing on selected cameras or on all of them"
15. Item 2 shutdown "ports for critical components (cameras, compressor, etc, etc, to close/stop power-off)"
16. Task "Never commit vendor XML, guides or SDK material."

## Per-requirement

| ID | RQ-1 | RQ-2 | RQ-3 | RQ-4 |
|---|---|---|---|---|
| REQ-CamMgr-013 (trace changed) | pass | pass | pass | pass |
| REQ-CamMgr-018 (changed) | pass | fail → req-unclear:REQ-CamMgr-018 | pass | pass |
| REQ-CamMgr-020 (verification changed) | pass | pass | fail → req-no-rationale:REQ-CamMgr-050 (same trace defect) | pass |
| REQ-CamMgr-043 (trace changed) | fail → req-set-inconsistent:REQ-CamMgr-043+REQ-CamMgr-049 | pass | pass | pass |
| REQ-CamMgr-050 (added) | pass | fail → req-unclear:REQ-CamMgr-050 | fail → req-no-rationale:REQ-CamMgr-050 | pass |
| REQ-CamMgr-051 (added) | pass | fail → req-unclear:REQ-CamMgr-051 | pass | pass |
| REQ-CamMgr-052 (added) | fail → req-not-verifiable:REQ-CamMgr-052 | pass | pass | pass |
| REQ-CamMgr-053 (added) | fail → req-not-verifiable:REQ-CamMgr-053 | fail → req-not-verifiable:REQ-CamMgr-053 | pass | pass |
| REQ-CamMgr-038 (unchanged) | pass | pass | pass | pass |
| REQ-CamMgr-044 (unchanged) | pass | pass | pass | pass |
| REQ-CamMgr-046 (unchanged) | pass | pass | pass | pass |
| REQ-CamMgr-049 (unchanged) | pass | pass | pass | fail → req-no-verification:REQ-CamMgr-049 |

Rows 001 to 012, 014 to 017, 019, 021 to 037, 039 to 042, 045, 047, 048 (unchanged by Delta 2): pass on RQ-1..4, no finding. Camera identity: REQ-CamMgr-004 present, Unit Test.

## Request trace (RS-1)

| Request element (quoted) | REQ-IDs | Covered? |
|---|---|---|
| 1 "capture imagery at different rates", "independently configured imaging rates" | 005, 006, 034 | pass |
| 2 "configured by command and persisted" | 005, 006, 007, 008 | pass |
| 3 "use GenICam", "staticly configured thing" | 002, 003, 004 | pass |
| 4 "flight-grade, well tested" | 042; process | pass |
| 5 "USB3 backend or the simulated backed" | 001 | pass |
| 6 "data products (one-per-image) directly as RAW" | 022, 023 | pass |
| 7 index and time per image | 024, 025, 026, 030 | pass |
| 8 "Support full rates" | 034 | pass |
| 9 "up-to 12 cameras" | 051 | pass |
| 10 "Don't fail if the project only has 10", "unfitted slot must not fail the deployment" | 050, 020, 021, 015 | pass (bound of the failed open: see req-no-verification:REQ-CamMgr-049) |
| 11 "move to 10Hz" | 018, 044, 052, 053 | pass (rows need the fixes below) |
| 12 "timeouts ... must keep their durations" | 018, 052, 045 | fail → req-not-verifiable:REQ-CamMgr-052 |
| 13 "start steps ... must keep their durations" | none (046 bounds transport waits only) | fail → req-set-gap:"start steps counted in ticks must keep their durations" |
| 14 "stop capturing on selected cameras" | 013, 015, 043 | pass |
| 15 shutdown stop of the cameras | 013, 043 (the SSDD stops slots through CameraCoordinator, REQ-LDC-096) | pass |
| 16 "Never commit vendor XML, guides or SDK material" | process rule, no row (RS-4); External References say "never committed" | pass |

## Fault scenarios (RS-2)

| Interface / input / resource | Scenario | REQ-ID or owner | Covered? |
|---|---|---|---|
| Scheduler tick | tick not accepted (full queue) | 044 | pass |
| Scheduler tick | ticks arrive while inputs are not serviced | 053 | fail → req-not-verifiable:REQ-CamMgr-053 |
| Scheduler tick | period differs from the configured one | owner: the deployment (SDD §7) | pass (waived) |
| Capture request, image buffer | full queue while a transport open has no time limit (unfitted USB3 slot, 100 ms tick) | 049, 053 | fail → req-no-verification:REQ-CamMgr-049 |
| Camera | not fitted at startup | 038, 050 | pass |
| Camera | not fitted at capture start | 020, 010 | pass |
| Camera | fitted after a failed start | 021 | pass |
| Camera | stop request on a slot without a camera | 015 | pass |
| Camera | no acknowledgement, refused value, wrong identity | 017, 009, 004, 040, 041 | pass |
| Camera | no image, disconnect, wrong-size or out-of-step transfer | 018, 019, 027, 037 | pass |
| Startup configuration | slot above 11, tick period zero | none; the `configure` text of the SDD says it asserts | fail → req-set-no-fault-coverage:configure/out-of-range |
| Image buffer | none available, request refused | 028, 029 | pass |
| Capture request | start while capturing, stop while idle, stop during start | 014, 015, 048 | pass |
| Trace file | cannot be written | 033 | pass |
| `IMAGE_TIMEOUT`, `ACK_TIMEOUT` | zero | owner line in SDD §7 (017, 018) | pass (waived) |

## Consistency (RS-3)

- IDs unique, 001 to 053, no gaps.
- 044 and 052 cannot both be met when a tick is discarded: → req-set-inconsistent:REQ-CamMgr-044+REQ-CamMgr-052.
- 052 restates 018 (same outcome, 018 without a bound): handled in req-not-verifiable:REQ-CamMgr-052.
- 050 overlaps 038: handled in req-unclear:REQ-CamMgr-050.
- 043 against 048 and 049: → req-set-inconsistent:REQ-CamMgr-043+REQ-CamMgr-049.
- "fault" names a slot state in most rows, an event in 050 ("raising no fault") and a transition in 052 ("the `IMAGE_TIMEOUT` fault"): handled in the rewrites.

## Scope (RS-4)

- No row names the bench, a host or a product. 053 can be met only with a queue size the deployment sets; the rewrite states that condition.
- [V] The project sketch gives each camera instance `queue size 10` (`sketch/Capture.fpp` lines 10 to 21); the SDD needs 32 at a 100 ms tick. The designer already reports this to the project as D2-1 (ledger). Not a finding on the table; the approver must see it.

## Findings

| Key | Tag | Class | Site | Finding | Rewrite |
|---|---|---|---|---|---|
| req-not-verifiable:REQ-CamMgr-052 | must-fix | req-not-verifiable | REQ-CamMgr-052, REQ-CamMgr-018 | 052 compares configurations only ("the same at every configured tick period"). A component that faults at twice `IMAGE_TIMEOUT` at every period passes it, and 018 gives no latest time. "The last image" is undefined when no image has arrived since the start, which is the case system test L5-2 uses. | 018: "A capturing slot shall become faulted, with a `WARNING_HI` event, between `IMAGE_TIMEOUT` and `IMAGE_TIMEOUT` plus one tick period after its last image or, with none, its capturing report." 052: "REQ-CamMgr-018 shall hold at every tick period given at startup configuration." |
| req-set-inconsistent:REQ-CamMgr-044+REQ-CamMgr-052 | must-fix | req-set-inconsistent | REQ-CamMgr-044, REQ-CamMgr-052 | 044 lets a tick be discarded with capture continuing; SDD 3.12 says a dropped tick adds one period. 052 then cannot hold "within one tick period". | Add to the 018 rewrite: "..., each discarded scheduler tick (REQ-CamMgr-044) adding one period." |
| req-not-verifiable:REQ-CamMgr-053 | must-fix | req-not-verifiable | REQ-CamMgr-053 | No bound in the row: how long "busy", at what tick period, with what queue size. As written it is unconditional, but SDD 3.12 meets it only for 1500 ms without service and a queue of 32. "Component thread" is design wording. The failure it guards is an assertion, which the row does not name. | "With the queue size of section 3.5, scheduler ticks at the configured period shall not cause a capture request or image buffer to be refused while the component services no input for up to 1500 ms." If the author means it unconditionally, drop the last clause and show how ticks cannot fill the queue. |
| req-no-verification:REQ-CamMgr-049 | must-fix | req-no-verification | REQ-CamMgr-049 | Verification is `Unit Test` only. SDD 3.2, 3.10 and 3.11 say the USB3 open and clear-halt have no limit set by the component and are measured by CM-3. Delta 2 makes the failed USB3 open a normal case (unfitted slot) and makes the 1500 ms the basis of 053: a longer open at a 100 ms tick fills the queue, and a capture request then asserts, which fails the deployment. CM-3 traces to 020 and 046, not to 049. | Verification "Unit Test, Integration Test". CM-3 traces to REQ-CamMgr-049 with its pass limits (open with no device under 1500 ms, clear-halt under 150 ms). |
| req-set-gap:"start steps counted in ticks must keep their durations" | must-fix | req-set-gap | section 2 (no row) | No row's observable is "a capture start takes the same time at 100 ms as at 1000 ms". 046 bounds transport waits only, so a start that waits one tick between steps passes every row. Unit test `StartIndependentOfTicks` traces to 046 and 052, neither of which states this. | New row: "A capture start shall make the same exchanges and end within one tick period of the same time at every configured tick period." Unit Test. Traces to REQ-LDC-017. Retrace `StartIndependentOfTicks` to it. |
| req-set-inconsistent:REQ-CamMgr-043+REQ-CamMgr-049 | could-fix | req-set-inconsistent | REQ-CamMgr-043, -048, -049, -015 | 043 reads "a capture stop request", in any state, "within 1500 ms". A stop that arrives during a capture start may wait 1500 ms to be accepted (049) and 048 gives its end no time, so the set allows more than the 2 s of REQ-LDC-016 and REQ-LDC-103 that 043 now traces to. For a stop while idle, 015 and 016 give no report, yet 043 asks for one. | 043: "A capture stop request received while capturing shall be answered with an idle or faulted report within 1500 ms of receipt." 048: add "within 1500 ms of acceptance", or state the sum the coordinator must allow. |
| req-unclear:REQ-CamMgr-018 | could-fix | req-unclear | REQ-CamMgr-018 | "Receiving no image" does not say whether a dropped or discarded image counts (the SDD's `schedIn` text: frames dropped for lack of a buffer set the count to zero). 28 words against the 15-word form. | In the 018 rewrite above, say "image, stored, dropped or discarded" (or which of them). |
| req-unclear:REQ-CamMgr-050 | could-fix | req-unclear | REQ-CamMgr-050, REQ-CamMgr-038 | "Raising no fault" uses "fault" for an event. The row does not say startup configuration completes, which is the request's outcome ("Don't fail"). The idle part repeats 038. | "With no camera present on its configured transport, the component shall complete startup configuration, report the slot idle and raise no event." |
| req-no-rationale:REQ-CamMgr-050 | could-fix | req-no-rationale | REQ-CamMgr-050, REQ-CamMgr-020, paragraph below the table | 050 traces to REQ-LDC-017 and REQ-LDC-026, which do not justify it; the real parent, REQ-LDC-112, is named only in a paragraph below the table. Tagged could-fix, not must-fix, because the parent is stated in the section. | Traces to: `REQ-LDC-112` for 050 and added to 020; delete the sentence below the table. |
| req-unclear:REQ-CamMgr-051 | could-fix | req-unclear | REQ-CamMgr-051 | "Accept" names no observable; a component that takes 11 and reports another slot passes. | "The component shall report the slot number, 0 to 11, given at startup configuration in its slot status, image notice and image metadata." |
| req-unclear:section-2-form | could-fix | req-unclear | section 1 and the paragraph below the table | Standing form: no paragraph in the Requirements section and no references in the Introduction. Delta 2 adds a sentence to the paragraph and "(3.11)" to the Introduction. | Move the REQ-LDC-112 sentence into the trace column; drop "(3.11)". |
| req-set-no-fault-coverage:configure/out-of-range | low-confidence | req-set-no-fault-coverage | section 2, SDD §7 owner table | Slot above 11 and tick period zero at startup configuration have no row and no owner line in §7; the SDD's `configure` text says it asserts. | Owner line in §7: "Startup configuration value out of range: the deployment; `configure` asserts." |
| req-unclear:IMAGE_TIMEOUT-unit | low-confidence | req-contains-design | REQ-CamMgr-018, parameter `IMAGE_TIMEOUT` | Standing directive: timeouts are tick counts of the component's tick port. `IMAGE_TIMEOUT` is in ms with the period given at startup. Interface ruling R-8 gives it as 5000 ms and the Delta 2 task ("keep their durations") is met only by the ms form, so I do not ask for a change; it is for the approver to confirm. | None proposed. If the directive wins: `IMAGE_TIMEOUT_TICKS`, default 50, and the deployment owns the duration. |

## Totals

must fix: 5   could fix: 6   low-confidence: 2   open disagreements: 0

## Verdict

Not review-passing: 5 must-fix open. All five are editorial (wording, verification method, one added row whose behaviour the design text already states); none needs a requester's answer. The request is otherwise covered: twelve slots, the unfitted slot and the 10 Hz tick each have rows.

## Disagreement log

| Round | Key | Author position | Reviewer position | Status |
|---|---|---|---|---|
| 1 | — | — | — | none yet |

## Open-finding list carried to round 2

must-fix: req-not-verifiable:REQ-CamMgr-052; req-set-inconsistent:REQ-CamMgr-044+REQ-CamMgr-052; req-not-verifiable:REQ-CamMgr-053; req-no-verification:REQ-CamMgr-049; req-set-gap:"start steps counted in ticks must keep their durations".
could-fix: req-set-inconsistent:REQ-CamMgr-043+REQ-CamMgr-049; req-unclear:REQ-CamMgr-018; req-unclear:REQ-CamMgr-050; req-no-rationale:REQ-CamMgr-050; req-unclear:REQ-CamMgr-051; req-unclear:section-2-form.
low-confidence: req-set-no-fault-coverage:configure/out-of-range; req-unclear:IMAGE_TIMEOUT-unit.

must fix: 5  could fix: 6  open disagreements: 0
