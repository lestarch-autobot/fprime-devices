# review-design-design-review-round-2 — CameraSimulator (campaign CamSim)

review rounds: 3 (source: prompt) — round 2 — reviewer: separate session (not inline), LOCAL ONLY
Artifact: lestarch-autobot/fprime-devices `campaign/CamSim` @ 06b434a, `Blackfly/CameraSimulator/docs/sdd.md`, `docs/ledger.md` (diff against 2c1a25a read in full).
Intent and rules as round 1. Scope of this round: each round-1 finding closed or not; must-fix items the fixes introduced.
Marks: [V] checked in a file or by arithmetic in this session; [I] inference.

## Round-1 findings
| Key | Round-1 tag | Author | Verified |
|---|---|---|---|
| design-intent-mismatch:Image/stamp-width | must fix | closed | closed [V]: 13 × 6 × 10 = 780, plus 2 × 8 = 796 ≤ 800; 240 + 16 = 256 |
| design-intent-mismatch:Image/slot-difference | must fix | closed | **open, narrowed** — see below |
| design-margin-erosion:Process/cpu-budget | must fix | closed | closed [V]: Resources table, three-rectangle redraw, `LATE` line, tests that report the figures. 10.8 frames/s × 10 ms = 11 percent of one thread [V arithmetic]. The 8 ms target for a 24.5 MB socket write (3 GB/s at 1.9 GHz) is optimistic [I]; it is a target measured in DEVELOPMENT (P20), and at three times that the nine-instance load is still a third of one thread. |
| design-intent-mismatch:Socket server/output-queue | must fix | closed | closed [V]: four acknowledgements, worst delay one record |
| design-intent-mismatch:Stream/in-flight-frame | must fix | closed | closed [V]: agrees with CameraManager stop (`AcquisitionStop`, `streamReset()`) and its `RESET` start step |
| design-margin-erosion:Process/memory | could fix | closed | closed [V]: one buffer, 73.4 MB taken, 26 MB resident, 234 MB for nine |
| design-intent-mismatch:Image/recompute-time | could fix | closed | closed [V] |
| design-intent-mismatch:Socket server/second-client | could fix | closed | closed [V] |
| design-fprime-anti-pattern:Socket server/sigpipe | could fix | closed | closed [V] |
| design-scope-creep:Startup arguments/tmp | could fix | declined | stays could fix (low-confidence) |
| design-intent-mismatch:External References/pins | could fix | closed | closed [V] |
| design-needs-human-adjudication:CameraSimulator | routed | P17 | routed, not counted |

## Open and introduced findings
| Key | Tag | Class | Site | Finding | Rewrite |
|---|---|---|---|---|---|
| design-intent-mismatch:Image/slot-difference | **must fix** | design-intent-mismatch | `### Image` ("The mascot's path stays clear of the stamp box"), REQ-CamSim-037, MascotPresent | The slot-difference half is closed. The mascot half is not: at 800 by 256 the stamp box is 796 by 256 and the mascot is 64 pixels square (a quarter of the height), so no path clear of the box exists: 4 columns remain [V arithmetic]. REQ-037 has no size condition and 800 by 256 is a named Test size, so the design cannot meet 037 there, and the out-of-scope row ("the mascot and background still differ") does not hold. | State the smallest image in which the mascot is shown whole (for example: width ≥ box width + mascot side, or height ≥ box height + mascot side), put that condition in REQ-037 and MascotPresent, and correct the out-of-scope row for smaller images. |
| design-intent-mismatch:Socket server/unsent-ack | **could fix** | design-intent-mismatch | `### Process`, REQ-CamSim-041 | "Unsent" is not defined. With a 2 MiB send buffer an acknowledgement is unsent only while stream data fills the socket; the design should say so, since the test depends on it (plan record). | "An acknowledgement is unsent while its write to the socket would block." |
| design-intent-mismatch:Stream/late-vs-camera | **could fix** (low-confidence) | design-intent-mismatch | `### Stream behaviour` | A `LATE` frame leaves a block ID gap with overflow count unchanged, which the reference camera never shows; CameraManager's drop accounting (gap against counter) may flag it. Acceptable as a visible simulator fault; say so. | Add one sentence: "`LATE` is a simulator fault; a run with a `LATE` line is not valid evidence." |

## Totals
must fix: 1   could fix: 3   routed: 1   open disagreements: 0

Catastrophic: none.

## Disagreement log
| Round | Key | Author position | Reviewer position | Status |
|---|---|---|---|---|
