Bound: 3 rounds (source: campaign prompt, default). SSDD review iteration 2 (ldc-project devel @ 52d6573). Reviewer run inline in the campaign session: the campaign prompt forbids child sessions, so the reviewer is not distinct from the author. Local only.

# Requirements review, iteration 2, round 1 (inline)

Changed: four top-level rows (REQ-CamSim-001 to 004) restate the content the SSDD no longer carries; former rows renumbered by +4 (005 to 038) and re-traced to rows 001 to 004; bench terms removed.

## Intent elements (listed before reading the draft)

E1 accept every USB3 Vision control and stream message CameraManager sends. E2 acknowledgements match the reference camera in status and length, capture start to stop. E3 unique image per instance. E4 slot, image index, capture time visible, characters 64 pixels or more. E5 hardware comparison is an integration test of this component. E6 no removed system requirement id, no bench or ground-system term.

## Findings

| Key | Tag | Class | Row | Finding | Rewrite |
|---|---|---|---|---|---|
| RQ-I2-1 | must fix | req-not-verifiable | 001 | "accept" has no observable | define: a message is accepted when its log verdict is `ACCEPTED` (Table 6) |
| RQ-I2-2 | must fix | req-no-verification | 003, 004 | Unit Test named, no unit test lists the rows | add the rows to SlotsDiffer, StampReadBack, StampHeight |
| RQ-I2-3 | could fix | req-unclear | 020, 032 | 16 words | shorten |
| RQ-I2-4 | could fix | req-not-verifiable | 002 | the reference trace of CameraManager's own sequence is not recorded yet | recorded in DEVELOPMENT; proposal P14 |
| RQ-I2-5 | could fix | req-no-rationale | 033 | no allocation after startup traces to 001 only nominally | kept; P9 |

E1 to E6 are each covered. No REQ-LDC id remains in the SDD.

Totals: must fix: 2 could fix: 3 open disagreements: 0
