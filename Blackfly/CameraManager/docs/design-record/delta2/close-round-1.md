# Delta 2 design campaign: author's close of review round 1

review rounds: 3 (source: prompt). Reviewed commit 8468c42. Totals of round 1: requirements 5 must-fix, 5 could-fix, 2 low-confidence; design 2, 4, 2; architecture 2, 1, 0; design principles 1, 4, 1; test design 5, 5, 2. Every close below is unverified until round 2.

| Key | Reviewer | Tag | Class of close | Disposition |
|---|---|---|---|---|
| arch-primitive-misuse:schedIn-queued-ticks-as-time | architecture | must-fix | elicitation (writer's proposal P1) | Count kept (interface ruling: timeouts are tick counts). New `ARM` step: a message of its own behind the ticks queued during the last start slice; the timeout is armed there, so those ticks are not counted. Unit test `TicksBeforeArmNotCounted`. SDD 3.6, 3.7, 3.12. |
| design-intent-mismatch:sdd-3.12-image-timeout-interval | design | must-fix | elicitation (P1) | Rewrite (a): fault when the count is above N, at tick N + 1; never before `IMAGE_TIMEOUT`. REQ-CamMgr-018 reworded; tests moved to ticks 51/50, 6/5, 52/51. |
| req-not-verifiable:REQ-CamMgr-052, req-set-inconsistent:044+052 | requirements | must-fix | editorial | 018 and 052 rewritten as proposed; the upper bound is two tick periods, because the limit is rounded up and the fault is at tick N + 1. |
| arch-primitive-misuse:captureIn-productRecvIn-assert-behind-drop-ticks; design-intent-mismatch:sdd-3.11-failed-usb-open; jpl:DR-4.11.5.4:schedIn | architecture, design, design principles | must-fix | elicitation (P2) | Rewrite (b), no model change: `open()` and `streamRecover()` are made by the reader task and awaited at most `OPEN_WAIT_MAX_MS` (1000 ms); a longer call faults the slot with status `TIMEOUT`. New REQ-CamMgr-055, unit test `OpenWaitBounded`, CM-3 pass limits. 1500 ms is now a bound of the design. 3.12 table says ticks are dropped only when the queue is full. |
| req-not-verifiable:REQ-CamMgr-053 | requirements | must-fix | editorial | Rewritten as proposed. |
| req-no-verification:REQ-CamMgr-049 | requirements | must-fix | editorial | Integration Test added; CM-3 traces to it with pass limits. |
| req-set-gap:start steps | requirements | must-fix | elicitation (P3) | New REQ-CamMgr-054 as proposed; `StartIndependentOfTicks` retraced. |
| RED-SINGLE | test design | must-fix | editorial | 016 added to L2-19, L2-21, L5-9; 046 to L2-21; 017, 018, 019, 023 waived in the skill's form. |
| TICK-L52 | test design | must-fix | editorial | L5-2 check of the fault time, 5.0 to 5.3 s after `CaptureStarted`. |
| FAULT-L71-COLLATERAL | test design | must-fix | editorial | Predicate added to `final_one_slot_off`. |
| L71-LOAD | test design | must-fix | editorial | L7-1 runs slot 0 at 1 frame/s (294 MB/s), bound >= 19; differs from the project's test, reported. |
| UT-CONFIG-ASSERT | test design | must-fix | editorial | Unit test `ConfigureAsserts`. |
| req-set-inconsistent:043+049 | requirements | could-fix | fixed | 043 "while capturing ... of receipt"; 048 "within 1500 ms of receipt". |
| req-unclear:REQ-CamMgr-018 | requirements | could-fix | fixed | "stored, dropped or discarded". |
| req-unclear:REQ-CamMgr-050, req-no-rationale:REQ-CamMgr-050 | requirements | could-fix | fixed | Rewritten; 050 and 020 trace to REQ-LDC-112 (not allocated to CameraManager by the project: reported). |
| req-unclear:REQ-CamMgr-051 | requirements | could-fix | fixed | Rewritten as proposed. |
| req-unclear:section-2-form | requirements | could-fix | fixed | Sentence and "(3.11)" removed. |
| req-set-no-fault-coverage:configure/out-of-range | requirements | low-confidence | fixed | Owner line in section 7. |
| req-unclear:IMAGE_TIMEOUT-unit | requirements | low-confidence | for the approver | `IMAGE_TIMEOUT` stays in ms (ruling R-8, "keep their durations"). |
| design-behavioral-regression:sdd-3.12-ticks-queued-at-start | design | could-fix | fixed | With the `ARM` step. |
| design-behavioral-regression:sdd-3.5-queue-rule | design | could-fix | fixed | Sentence on the change at 1000 ms; `configure` asserts the queue depth. |
| design-margin-erosion:sdd-3.10-tick-load | design | could-fix | fixed | 3.10 row "Tick load at 100 ms" (estimate). |
| design-fprime-anti-pattern:model-comments-deployment-values; arch-primitive-misuse:schedIn-annotation-deployment-value | design, architecture | could-fix | fixed | Annotations name `MAX_SLOT` and "the period given to configure". |
| design-fprime-anti-pattern:captureIn-overflow-assert | design | low-confidence | fixed | 3.12 and section 7: a limit on the coordinator; reported to the project campaign. |
| design-fprime-anti-pattern:configure-tickPeriodMs; jpl:P-2.3.2:tickPeriodMs | design, design principles | low-confidence, could-fix | fixed | 3.5: one constant; L5-2 judges the time. No new channel. |
| jpl:DR-4.4.7.1:IMAGE_TIMEOUT | design principles | could-fix | fixed | Rounding stated; test with 4294967295. |
| jpl:DR-4.11.1.3:configure-queue-size | design principles | could-fix | fixed | `configure` asserts; `ConfigureAsserts`. |
| jpl:DR-4.4.6.4:CameraOpenFailed | design principles | could-fix | declined | A new `ControlStatus` value `NOT_FOUND` changes a type shared with CameraSimulator and the dictionary and is not asked for by the request; the fit list tells an unfitted slot from a failed camera. Left to the approver. |
| jpl:DR-4.11.4.12:IMAGE_TIMEOUT | design principles | low-confidence | fixed | 3.6: the limit is computed at each tick. |
| L21-LOAD | test design | could-fix | declined, stated | L2-1 keeps the project's rates; load 431 MB/s stated in its rationale as not measured; reported. |
| REQ050-IDLE, L59-WAIT, SDD-TWO-L-TABLES, TRACE-TEXT | test design | could-fix | fixed | Idle checks before the start; rationale of the 15 s; one generated L table in section 9; texts corrected. |
| PKT-ORDER | test design | low-confidence | fixed | Span stated in L2-1 rationale. |
| REQ050-TRACE | test design | low-confidence | fixed | See REQ-CamMgr-050. |

## Writer's proposals for the approver (elicitation answered by the writer)

- P1 (REQ-CamMgr-018, -052): the image-timeout fault is raised at tick N + 1 (N = `IMAGE_TIMEOUT` / period, rounded up), counted from the `ARM` step or the last image: never early, at most two periods late. The earlier revision raised it at tick N, up to one period early.
- P2 (REQ-CamMgr-055, `OPEN_WAIT_MAX_MS` 1000 ms): transport open and clear-halt are made by the reader task and given up after 1000 ms with the slot faulted.
- P3 (REQ-CamMgr-054): a capture start makes the same exchanges and ends at the same time at every tick period.
- P4 (REQ-CamMgr-050, -053, -051 rewrites; REQ-CamMgr-020, -050 traced to REQ-LDC-112).

## Disagreement log

- jpl:DR-4.4.6.4:CameraOpenFailed. Reviewer: add `NOT_FOUND` so the event tells an unfitted slot from a failed camera. Author: declined as an interface change outside the request; left to the approver.
- L21-LOAD. Reviewer: state a measured store rate or lower two rates. Author: keeps the project's procedure and states the load as not measured.
