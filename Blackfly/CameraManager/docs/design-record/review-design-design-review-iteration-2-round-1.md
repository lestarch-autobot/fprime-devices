review rounds: 3 (source: prompt) — iteration 2 (SSDD @ 52d6573) — design phase, review 1 of 3 — inline
Inline review by the campaign session: the campaign prompt forbids child sessions, so the reviewer is not distinct from the author. Scope: what changed since 6c9a15b.
Reviewers: design-review (categories 1, 3, 4, 6, 7, 9). Architecture and design-principles reviews were not re-run: no port, thread, state or layer changed.

## Changed
- Model: enumerations and parameter types now all come from the 142-feature register table (blackfly-design @ 4cc6d16). No feature is provisional.
- SDD: introduction and examples carry no camera serial; the socket transport is described by its own record table, with no reference to a simulator; one parameter table; section 5 renamed; External References updated.

## Carried from the first iteration (now verified)
| Key | Result |
|---|---|
| design-intent-mismatch:SocketTransport | closed: SDD 3.2 states that a stream record met by a control read is discarded while the stop flag is set or the reader is parked; unit test SocketStopDiscards covers it. |

## Findings
| Key | Tag | Class | Site | Finding | Rewrite |
|---|---|---|---|---|---|
| sdd-model-mismatch:parameter-defaults | **must fix** | sdd-model-mismatch | SDD 5.2 | `FRAME_RATE`, `EXPOSURE_TIME` and `GAIN` showed default 0; the model has 1.0, 1000.0 and 0.0. The generator cut the value at the decimal point. | Generator fixed; table regenerated. |
| design-intent-mismatch:ExposureActiveMode | **must fix** | design-intent-mismatch | CameraFeatureTypes.fpp | Entry `EveryPixel` is not in the device description; the entry is `AllPixels`. | Entries taken from the register table. |
| sdd-incomplete:socket-record | **must fix** | sdd-incomplete | SDD 3.2 | With the reference to the simulator's SDD removed, the record format was defined nowhere. | Record table added to 3.2, with the error status for a bad record. |
| sdd-style:bench-detail | **could fix** | sdd-style | SDD 1, 3.5, 7 | Camera serial numbers and a socket path of the test setup in the text. | Removed. |

## Totals
must fix: 3   could fix: 1   open disagreements: 0

## Disagreement log
| Round | Key | Author position | Reviewer position | Status |
|---|---|---|---|---|

## Close (author)
All four fixed.
