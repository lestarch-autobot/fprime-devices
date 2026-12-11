# Delta 2 design campaign: author's close of review round 2

review rounds: 3 (source: prompt). Reviewed commit ae161a6. Verdicts of round 2: requirements review-passing (0 must-fix, 1 could-fix, 2 low-confidence); design go (0, 2, 0); architecture go (0, 2, 0); design principles review-passing (0, 3 of which one a disagreement, 1); test design approved with comments (0, 1, 1). Every round 1 must-fix was closed and verified by its reviewer.

| Key | Reviewer | Tag | Disposition |
|---|---|---|---|
| req-unclear:REQ-CamMgr-050 (reopened) | requirements | could-fix | fixed: "leave the slot idle". |
| req-weak-verification:REQ-CamMgr-048 | requirements | low-confidence | fixed: time added to `StopDuringStart`. |
| req-unclear:IMAGE_TIMEOUT-unit | requirements | low-confidence | open for the approver; no disagreement. |
| arch-primitive-misuse:sdd-3.2-reader-call-handoff; jpl:DR-4.11.4.14:streamRecover-timeout | architecture, design principles | could-fix | fixed: wait named (`Os::CountingSemaphore::waitTimeout`); after a timeout the component thread makes no transport call and the reader closes the transport (3.2, 3.7, `OpenWaitBounded`). |
| arch-primitive-misuse:startStep-ARM-message; design-under-scoped:sdd-3.7-ARM-message-lost; jpl:DR-4.11.4.14:ARM | architecture, design, design principles | could-fix | fixed: the start runs until `ARM` is handled, a refused `ARM` is sent again; `m_armed` in 3.4; `ARM` ignored unless capturing in its sequence; tests `StartStepResent`, `TicksBeforeArmNotCounted`. |
| design-margin-erosion:sdd-3.2-OPEN_WAIT_MAX_MS | design | could-fix | fixed in part: 3.10 row states the open of a fitted camera is not measured; CM-3 records it and passes under 500 ms; twelve opens are L2-1. No figure exists without the bench. |
| jpl:DR-4.11.4.7:stopReader | design principles | low-confidence | fixed: `stopReader` waits at most `STOP_MAX_MS` and returns without joining. |
| jpl:DR-4.4.6.4:CameraOpenFailed | design principles | could-fix | disagreement, unchanged: left to the approver. |
| TRACE-SECTION | test design | could-fix | fixed: "unit test (SDD section 8)". |
| TICK-L52-EDGE | test design | low-confidence | fixed: bound [4.9, 5.3] s. |

## Disagreement log

- jpl:DR-4.4.6.4:CameraOpenFailed. Reviewer: `NOT_FOUND` in `ControlStatus`, so telemetry alone tells an unfitted slot from a failed camera; cheaper now than after implementation. Author: a shared-type change outside the request; the fit list tells them apart. Open, for the approver.
