# Campaign ledger — CamSim (CameraSimulator)

Campaign: `fprime-development-campaign`, id `CamSim`, child of the LDC project campaign. Approver: `project-campaign`. Lane: DESIGN only. Review bound: 3 rounds (campaign prompt). Reviews are inline and local.

Marks: [V] verified in a file or by a command in this session; [I] inference.

## Inputs

- [V] Skills: lestarch-autobot/fprime `system-campaign-skills` @ d488d245.
- [V] Ask and SSDD: lestarch-autobot/ldc-project `devel` @ aa3b9df3. Allocated: REQ-LDC-028, 029, 030, 031.
- [V] Base: lestarch-autobot/fprime-devices `blackfly-pathfinder` @ ad7ce9fb; pathfinder report, traces and generated register table read.
- [V] `campaign/CamMgr` did not exist on the remote when this lane ran. The CameraManager SDD was not read.
- [V] No bench access. No vendor file committed.

## Steps

| Step | Result |
|---|---|
| Requirements | 38 rows `REQ-CamSim-001` to `038` in `docs/sdd.md`; 001 to 004 are top-level and trace to the request, the others refine them |
| FPP design | not applied: ground-support executable, no FPP model (SSDD Inventory and Red flags) |
| Design | `## Design` of `docs/sdd.md`: process, socket protocol, control, stream, image, log |
| Test design | 33 unit tests in `### Unit-test list`; `## Tests` holds the module's integration tests WireComparison and ImageContent |
| Design-stage checklist | not created: `fprime-auto-checklist` works from an FPP module; none exists here (P10) |
| Language | C++14 in the F Prime style |

## Trace

Top-level rows REQ-CamSim-001 to 004 trace to the original request. They restate what the SSDD carried as REQ-LDC-028 to 031 until SSDD review iteration 2.

| Top-level requirement | Refined by |
|---|---|
| REQ-CamSim-001 accept every message | REQ-CamSim-005, 006, 012, 013, 014, 015, 016, 017, 018, 026, 027, 028, 029, 030, 032, 033, 034, 035, 036, 038 |
| REQ-CamSim-002 acknowledgements match | REQ-CamSim-007, 008, 009, 010, 011 |
| REQ-CamSim-003 unique image | REQ-CamSim-019, 020, 024, 025, 031, 037 |
| REQ-CamSim-004 slot, index, time visible | REQ-CamSim-021, 022, 023, 024, 025 |

## Review loops

| Loop | Reviewer | Rounds | must fix / could fix / open disagreements, by round | Final |
|---|---|---|---|---|
| Requirements | requirements-review, inline | 3 | 5/4/0, 1/1/0, 0/1/0 | 0 / 1 / 0 |
| Design | design-review, architecture-review, design-principles-review, inline, on the SDD design text (no FPP model) | 3 | 3/3/0, 2/1/0, 0/1/0 | 0 / 1 / 0 |
| Test design | system-test-review Mode A, inline | 3 | 3/1/0, 1/1/0, 0/1/0 | 0 / 1 / 0 |

SSDD review iteration 2 (re-review of what changed; inline, see below):

| Loop | Rounds | must fix / could fix / open disagreements, by round | Final |
|---|---|---|---|
| Requirements | 2 | 2/3/0, 0/0/0 | 0 / 0 / 0 |
| Design | 1 | 0/3/0 | 0 / 3 / 0 |
| Test design | 2 | 2/2/0, 0/0/0 | 0 / 0 / 0 |

The iteration asked for a reviewer distinct from the author where the campaign allows. This campaign's prompt forbids child sessions, so the reviews stayed inline.

Records: `docs/design-record/review-<phase>-<reviewer>-round-N.md`. All must-fix findings are closed in the SDD. Limit of an inline review: the author and the reviewer are one session; [I] an independent reviewer may find more.

## Proposals for the project gate

P1 to P13 are of the first DESIGN pass and use its row numbers and wording (add 4 to a REQ-CamSim number). Their state after SSDD review iteration 2 is in the next section.

| # | Proposal | Basis |
|---|---|---|
| P1 | The socket record format in `### Socket protocol` (8-byte header: magic, channel, kind, length; one record per USB transfer; RESET and HELLO records; Unix stream socket, default `/tmp/blackfly-camsim-N.sock`) is the socket side of CameraManager's transport interface. CameraManager's SDD adopts it, or the project gate names the differences and this SDD follows. | [V] SSDD: CameraManager's SDD defines the interface; [V] that SDD was not available |
| P2 | Simulator serial numbers are `9990000N`. All other identity values equal the capped camera's. | [I] CameraManager may select a device by serial |
| P3 | "Image index" in the stamp is the leader's block ID. It restarts at 0 when the stream is enabled again and has gaps after dropped frames, so it can differ from the product's image index. | [V] pathfinder report on block ID |
| P4 | "Capture time" in the stamp is the simulator's device clock (leader timestamp), not the product's capture time, which is system time at arrival (REQ-LDC-034). L2-5 and L7-1 read the time from the stamp. To compute an image again, the auditor reads slot, index and time from the stamp and takes format and geometry from the product. | [V] REQ-LDC-034; [I] the simulator cannot know the arrival time |
| P5 | Stamp characters are 70 pixels high or more, so images under 800 by 256 pixels cannot hold the stamp. System tests of simulator slots keep the image at or above that size. | [V] REQ-LDC-031 needs 64 pixels |
| P6 | Two slot images differ in at least 25 percent of pixels. The system requirement gives no number. | [I] |
| P7 | Nine simulators at full resolution and full rate move about 3.4 GB/s through sockets and render on nine cores. The plan's rates on simulator slots should be checked against the LDC box in BASE DEPLOYMENT. Not a simulator requirement. | [I] 9 × 15.75 × 24.5 MB |
| P8 | With `TriggerMode` on and a line source the simulator sends no frame. A slot faulted by "a trigger source that never fires" can therefore be shown on a simulator too. | [V] SSDD bench note uses the capped camera for this |
| P9 | REQ-CamSim-029 (no allocation after startup) traces to REQ-LDC-028 for want of a better parent; its source is the catalog coding rule. | [V] campaign prompt |
| P10 | No design-stage checklist file. The requirements and design rows that do not need an FPP model were covered by the three review loops. | [V] SSDD Inventory: checklist rows tied to an FPP model not applied |
| P11 | The device description zip is served only when a local copy is given with `--genicam-zip`. Without it, reads of the file are answered INVALID_ADDRESS and logged `UNMODELLED`, not `REJECTED`. CameraManager uses the static table and should not read the file. | [V] human ruling: static table, no vendor file committed |
| P12 | A valid command for an unmodelled address is logged `UNMODELLED`. For REQ-LDC-028 evidence, the project should count `UNMODELLED` lines with `REJECTED` lines: both must be zero in L2-4. | [I] |
| P13 | Rounded read-back of accepted values (for example exposure 1000 read as 997) is not modelled: the simulator reads back the written value. REQ-LDC-029 compares status and length only. | [V] pathfinder report |

## SSDD review iteration 2 (ldc-project devel @ 52d6573)

- [V] REQ-LDC-028 to 031 are removed from the SSDD; this SDD owns their content as REQ-CamSim-001 to 004. All earlier rows moved by +4.
- [V] No REQ-LDC id, bench host, mount, camera serial number, "capped" or "broken" remains in the SDD. The reference camera is named as the truth source.
- [V] The CameraManager SDD (`campaign/CamMgr` @ 6c9a15b) uses this SDD's socket record format: P1 is closed.
- [V] Its product metadata holds `blockId` and `cameraTimestamp`. ImageContent compares the stamp with them: P3 and P4 are settled inside this component. P12 is now the pass rule of both integration tests.
- [V] The register table now holds every exposed feature (`campaign/regtable`); the feature count left Table 1.

| # | Proposal | Basis |
|---|---|---|
| P14 | `test/int/reference/start-stop.trace`, CameraManager's control trace of one capture start to stop on the reference camera, is recorded once in DEVELOPMENT and committed as test data. Until then REQ-CamSim-002 is checked against the earlier recorded traces only. | [V] no such trace exists; [I] it needs CameraManager built and bench time |
| P15 | The two integration tests run in a test deployment with CameraManager instances. The project names that deployment; this module supplies the tests and the stamp reader. | [I] |
| P16 | Rows of the system plan that still start, kill or read simulators use this SDD's startup arguments, log verdicts and stamp; the system plan no longer verifies any REQ-CamSim row. | [V] SSDD `## Tests` at 52d6573 still cites removed ids for L2-4 to L2-6 |

## Plan names

The simulator has no commands, events or channels. No name of the system plan was changed. The former system tests L2-4 and L2-5 are this module's WireComparison and ImageContent.

## Gate

Approve SDD: handed to the project campaign. DEVELOPMENT not started.
