# review-design-design-review-round-1 — CameraSimulator (campaign CamSim)

review rounds: 3 (source: prompt) — round 1 — reviewer: separate session (not inline), LOCAL ONLY
Artifact: lestarch-autobot/fprime-devices `blackfly-design` @ 2c1a25a, `Blackfly/CameraSimulator/docs/sdd.md` (+ `docs/ledger.md`). No FPP model (test-support executable).
Intent: ldc-project `devel` @ d73d731 `docs/ask.md`, `docs/ssdd.md`. Rules: lestarch-autobot/fprime `system-campaign-skills` @ 5b5e110.
Marks: [V] checked in a file or by arithmetic in this session; [I] inference.

Covers design-review categories 1, 3, 4, 6, 7, 9 (2, 5, 8 n/a: no implementation), the architecture whole-model reading, design principles (bounded memory and time), and `fprime-system-decomposition` §5 SD-2/SD-3. FPP-only checks skipped.

## Intent elements (listed before the design was read)
1. One process stands in for one camera under CameraManager's socket transport (SSDD Elements; ask).
2. Same bytes as on the USB3 wire; reference camera is truth (ask).
3. Unique, whimsical, identifiable image per instance with index and time stamp (ask).
4. Rates set per slot; nine instances run beside the flight software in the system tests (SSDD `## Tests`).
5. SSDD assigns CameraSimulator no fault response [V].
6. REQ-LDC-094 (4 GB) and the 4-CPU, 1.9 GHz test condition: the plan @ d73d731 puts the simulators outside the flight software's control group, on CPUs 4–7, the sibling threads of its four cores [V `test/system/plan.md` §0].
7. The approved requirements REQ-CamSim-001..038.

## Checks run
- `fpp-check` over the model list of `docs/design-record/sketch/render.sh` (ldc-project @ d73d731, submodules at the pins): no error [V]. CameraSimulator adds no model.
- Peer interface, CameraManager SDD in the artifact tree: record header (magic 0x4253, channel, kind, 4-byte length, 1 MiB limit), HELLO first after connect, RESET on the stream channel, manifest SHA-1, 1024-byte maximum, 1 MiB payload transfers, serial `9990000N` within `CameraSerial` U32: all agree [V].
- SD-2/SD-3: no bench host, mount, camera serial, bench-unit state or ground product in the SDD [V].

## Routed (not counted)
| Key | Tag | Note |
|---|---|---|
| design-needs-human-adjudication:CameraSimulator | routed | New element. It is a process, not a component (SSDD red flag, human ruling); the gate adjudicates the design as a whole. |

## Findings
| Key | Tag | Class | Site | Finding | Rewrite |
|---|---|---|---|---|---|
| design-intent-mismatch:Image/stamp-width | **must fix** | design-intent-mismatch | `### Image`, Table 7, REQ-CamSim-021 | Line 2 `IDX nnnnnnnnnn` is 14 characters: 14 × 6 × 10 = 840 pixels at `k` = 10 [V arithmetic]. The SDD says the stamp needs 780 (that is line 3, 13 characters). An image 800 wide, which REQ-021 says carries the stamp, cuts line 2. | Shorten line 2 to 13 characters (nine index digits or `IX`), or raise the bound in REQ-021 and the out-of-scope row to 848 by 256; state box margins. |
| design-intent-mismatch:Image/slot-difference | **must fix** | design-intent-mismatch | `### Image`, REQ-CamSim-020, 037 | The stamp stays at the window's top left at a fixed minimum size, so at small images it covers most of the frame (91 percent at 800 by 256) and the design cannot give 25 percent differing pixels there; the mascot (a quarter of the height, moving) can lie under the stamp. | State the image size from which REQ-020 holds and compute the stamp's share there; keep the mascot path clear of the stamp box, or draw the stamp box in the slot's colours. |
| design-margin-erosion:Process/cpu-budget | **must fix** | design-margin-erosion | `### Process`, `### Image` Cost | No time budget. One thread renders (one 24 MB copy plus mascot and stamp) and writes 24.5 MB to the socket inline, per frame. The system plan runs nine instances and the ground system on four sibling hardware threads of the flight software's 1.9 GHz cores [V], and asks 10.8 frames/s (264 MB/s) of the simulators in L2-1 and 5 frames/s of one in L2-2 [V]. The ledger (P7) itself counts "nine cores" for full rate. A slow instance drops frames exactly as a slow client does, so REQ-LDC-009's "no image dropped" and the index-continuity checks fail for a reason outside the flight software, and its load slows the flight software's own cores [I]. | Add a budget table: CPU time per frame by size and format (measured in DEVELOPMENT, target stated now), the highest rate one instance and nine instances sustain on four hardware threads, and what the simulator reports when it falls behind (a log line distinct from a client-caused drop). Cut the per-frame copy: draw only the mascot's old and new rectangles and the stamp box into a kept frame. |
| design-intent-mismatch:Socket server/output-queue | **must fix** | design-intent-mismatch (bounded memory) | `### Process`, `### Socket protocol` | "Queues output" has no stated bound: memory is one 1024-byte control buffer. What happens to a second acknowledgement (pending then success, or BUSY) while the first cannot be written is not said. "Control messages are answered while a frame is on its way" holds only at record boundaries and only while the client reads: one stream connection carries both, so an acknowledgement waits for the rest of a record of up to 1 MiB. | State the acknowledgement queue depth and the action when it is full; state the worst acknowledgement delay (one record) and that it is zero only if the client drains the stream. |
| design-intent-mismatch:Stream/in-flight-frame | **must fix** | design-intent-mismatch (peer interface) | `### Stream behaviour`, RESET record | "A frame already begun is finished" after `AcquisitionStop`; the RESET record "drops queued frames". CameraManager's stop sets the reader's stop flag, writes `AcquisitionStop`, sends RESET and parks the reader, so nobody reads the rest of the frame (up to 24.5 MB). The design does not say whether RESET abandons that frame. If it does not, its payload and trailer records are sent whenever the client reads again; CameraManager discards stream records only when a control read meets them, and treats an unexpected transfer after START as `streamFailed` [V CameraManager SDD §3.2, §3.8]. | "A RESET record abandons the frame being sent at the next record boundary. No stream record of an earlier acquisition is sent after the acknowledgement of the first command that follows the RESET." Add the matching unit test. |
| design-margin-erosion:Process/memory | **could fix** | design-margin-erosion | `### Process` | Two buffers of 5320 × 4600 × 3 = 73.4 MB each: 147 MB an instance, 1.32 GB for nine [V arithmetic]; touched pages are about 49 MB an instance for full-size BayerRG8 [I]. The plan keeps the simulators outside the 4 GB control group [V], so REQ-LDC-094's measurement is not affected, but the SDD states neither the footprint nor that condition, and socket send buffers add to it. | Add a Resources table: bytes taken at startup, resident bytes per format, socket buffer size set; say the instances must run outside the flight software's memory group. Dropping the second buffer (previous row's rewrite) halves it. |
| design-intent-mismatch:Image/recompute-time | **could fix** | design-intent-mismatch | `### Image`, Table 5 | Table 5 makes pixels depend on the leader timestamp in nanoseconds; the recompute procedure reads the time from the stamp (milliseconds); the system plan reads it from the simulator log [V]. | State that the timestamp reaches pixels only through the stamp text, and name the product's `cameraTimestamp` as the source for `--timestamp-ns`. |
| design-intent-mismatch:Socket server/second-client | **could fix** | design-intent-mismatch | `### Socket protocol` | How a second client is refused (accepted and closed with no HELLO, or not accepted) is not said; the startup probe of another instance is itself a client and is logged `CONNECTED`/`DISCONNECTED` or `REFUSED`. | "Accepted and closed at once, no HELLO"; note the probe in the log table. |
| design-fprime-anti-pattern:Socket server/sigpipe | **could fix** | design-fprime-anti-pattern (low-confidence) | `### Process` | A client killed while a frame is written (system tests L3-4, L5-1) raises SIGPIPE on the next write; the design names only SIGTERM. | "Writes use `MSG_NOSIGNAL`; `EPIPE` is a client disconnect." |
| design-scope-creep:Startup arguments/tmp | **could fix** | design-scope-creep (low-confidence) | `### Startup arguments` | Default socket path in `/tmp`, a directory any user can write: another user's file blocks or impersonates an instance. | No default (path required), or `$XDG_RUNTIME_DIR`. |
| design-intent-mismatch:External References/pins | **could fix** | design-intent-mismatch | `## External References` | Pins are stale or missing: skills @ d488d24 (rules are now @ 5b5e110), CameraManager SDD `campaign/CamMgr` @ 6c9a15b (the artifact tree holds it at 2c1a25a), reference record on a branch name with no commit. | Pin each to the commit under review. |

## Totals
must fix: 5   could fix: 6   routed: 1   open disagreements: 0

Catastrophic: none. `design-margin-erosion:Process/cpu-budget` is the one that can stop the system tests; it is closed by a budget, a cheaper frame path and plan rates, not by a new architecture [I].

## Disagreement log
| Round | Key | Author position | Reviewer position | Status |
|---|---|---|---|---|
