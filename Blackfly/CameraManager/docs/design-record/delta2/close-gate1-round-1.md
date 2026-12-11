# Close of gate-1 loop round 1 — CameraManager, Delta 2

Reviewed commit: 2b4408c (diff (a) 9e3ca88..0b4367c, the three texts changed after round 3; diff (b) 0b4367c..2b4408c, rulings R-17 to R-37 applied).

| Reviewer (session) | Verdict | Open after the round |
|---|---|---|
| requirements (64cbb4ee) | passing | 1 low-confidence |
| design (d1e012a7) | Go | 1 could-fix |
| architecture (7d534bc4) | Go | 1 could-fix (reopened) |
| design principles (c8d7b275) | passing | none; `jpl:DR-4.4.6.4:CameraOpenFailed` closed by R-31 |
| system-test Mode A (2ff477bf) | approved with comments | 2 could-fix |

The three texts changed after round 3 were read by every reviewer: stop-before-`ARM` and the refused arming message of REQ-CamMgr-018 verified; the late give verified by three and found one sentence short by architecture.

| Key | Tag | Disposition |
|---|---|---|
| `arch-primitive-misuse:sdd-3.2-reader-call-handoff` | could-fix | taken: 3.2 says the test-and-give and the giving-up are made under the `m_reader` mutex; `OpenWaitBounded` has the edge case |
| `design-under-scoped:ledger-R-21-closes-D2-1` | could-fix | taken: ledger row qualified |
| `GATE-ARM-TRACE`, `req-weak-verification:REQ-CamMgr-018-arm-resend-trace` | could-fix, low-confidence | taken: `StartStepResent` traces to REQ-CamMgr-018 |
| `GATE-IDLE-OFF` | could-fix | taken: unit test `CameraLostWhileIdle`; section 7 row names both events |

No disagreement open.
