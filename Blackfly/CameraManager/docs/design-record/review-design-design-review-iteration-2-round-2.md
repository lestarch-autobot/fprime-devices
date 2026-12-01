review rounds: 3 (source: prompt) — iteration 2 (SSDD @ 52d6573) — design phase, review 2 of 3 — inline
Inline review by the campaign session: the campaign prompt forbids child sessions, so the reviewer is not distinct from the author. Scope: what changed since 6c9a15b.

## Closed from round 1 (verified)
| Key | Evidence |
|---|---|
| sdd-model-mismatch:parameter-defaults | SDD 5.2 rows read 1.0, 1000.0, 0.0; equal to CameraParams.fppi. |
| design-intent-mismatch:ExposureActiveMode | Enumeration reads Line1, AnyPixels, AllPixels. The generator stops if a feature is absent, not writable or of another type. |
| sdd-incomplete:socket-record | Table in 3.2: magic, channel, kind, length. |
| sdd-style:bench-detail | No serial number, bench name, mount path or simulator in the SDD. |

## Checks
| Check | Result |
|---|---|
| fpp-check against nasa/fprime @ 433db6e | exit 0 |
| SDD tables against the model (checklist tool D7, D8) | pass |
| Rules (a) to (d) of the SSDD review | pass; 3.2, 4 and 7 each hold tables of different subjects |

## Findings
| Key | Tag | Class | Site | Finding | Rewrite |
|---|---|---|---|---|---|

## Totals
must fix: 0   could fix: 0   open disagreements: 0

## Disagreement log
| Round | Key | Author position | Reviewer position | Status |
|---|---|---|---|---|

Still routed, not counted: design-needs-human-adjudication:CameraManager.
