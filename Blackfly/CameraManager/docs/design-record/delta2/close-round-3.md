# Delta 2 design campaign: author's close of review round 3 (last; bound of 3 reached)

review rounds: 3 (source: prompt). Reviewed commit 9e3ca88. Verdicts of round 3: requirements review-passing (0 must-fix, 0 could-fix, 2 low-confidence); design go (0, 0, 1); architecture go (0, 0, 0); design principles review-passing (0, 2 of which one a disagreement, 1); test design approved (0, 0, 0). No must-fix was raised after round 1.

The changes below were made after round 3 and are NOT verified by a reviewer (the bound is reached); they are carried to the approver as open.

| Key | Reviewer | Tag | Disposition after the last round |
|---|---|---|---|
| jpl:DR-4.11.4.13:handover-late-give; design-under-scoped:sdd-3.2-reader-semaphore-late-give | design principles, design | could-fix, low-confidence | reviewer's sentence taken in 3.2 and `OpenWaitBounded`; unverified. |
| jpl:DR-4.11.4.14:stop-before-ARM | design principles | low-confidence | reviewer's wording taken in 3.6 and `TicksBeforeArmNotCounted`; unverified. |
| req-unclear:REQ-CamMgr-018-arm-resend | requirements | low-confidence | reviewer's wording taken in REQ-CamMgr-018; unverified. |
| req-unclear:IMAGE_TIMEOUT-unit | requirements | low-confidence | open for the approver: `IMAGE_TIMEOUT` stays in ms; author and reviewer agree. |
| jpl:DR-4.4.6.4:CameraOpenFailed | design principles | could-fix | open disagreement, for the approver. |

## Disagreement log

- jpl:DR-4.4.6.4:CameraOpenFailed. Reviewer: add `NOT_FOUND` to `ControlStatus`, so telemetry alone tells a slot with no camera from a camera that fails to open; one enumerator, cheaper now than after implementation. Author: a change of a type shared with CameraSimulator and the dictionary, not asked for by the request; the fit list tells them apart. Positions unchanged since round 1.
