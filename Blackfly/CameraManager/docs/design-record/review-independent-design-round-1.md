review rounds: 3 (source: prompt) — round 1 — design pass — separate session (not inline)

# Design review, round 1 — Blackfly::CameraManager (campaign CamMgr)

One record for the three design reviewers of `phase-review-loop.md`: design-review (categories 1, 3, 4, 6, 7, 9), architecture-review (whole model), design-principles-review.

- Artifact: `lestarch-autobot/fprime-devices` `blackfly-design` @ 2c1a25a, `Blackfly/CameraManager/`: `CameraManager.fpp`, `CameraManagerTypes.fpp`, `CameraFeatureTypes.fpp`, `CameraParams.fppi`, `CameraReadBack.fppi`, `docs/sdd.md`, `docs/ledger.md`.
- Intent: `lestarch-autobot/ldc-project` `devel` @ d73d731 `docs/ssdd.md` and `docs/ask.md`; SDD section 2.
- Peer models read for the interfaces: `Ldc/CameraCoordinator`, `Ldc/ImageCatalog`, `Ldc/ImageStore`, `docs/design-record/sketch/Top.fpp`, `docs/design-record/interface-rulings.md`.
- Rules: `lestarch-autobot/fprime` `system-campaign-skills` @ 5b5e110.
- Marks: [V] checked in the named file or by the named command; [I] inference.

## Intent elements (listed before reading the artifact)

The 24 system requirements allocated to CameraManager (REQ-LDC-001 to 009, 015 to 017, 021 to 024, 026, 027, 033, 034, 036, 040, 041, 077); system rows it bears on (REQ-LDC-010 every image at 15 frames/s, REQ-LDC-025 a faulted slot does not disturb the others, REQ-LDC-074 `libusb` and standard libraries only, REQ-LDC-094 4 GB); fault responses F-1, F-4 to F-8, F-11 and thread health F-24; from the ask: one manager for the USB3 and the simulated backend, GenICam control, flight grade, the device description consumed into a static table, full rates supported.

## Checks run

- [V] `fpp-check` over every model `docs/design-record/sketch/render.sh` lists (the `Ldc` models, `lib/fprime-devices/Blackfly`, `sketch/Top.fpp`, the framework models of `lib/fprime` @ 433db6e): exit 0, no message. Port types on `captureIn`, `statusOut`, `imageStoredOut`, the product ports and `bufferReturnOut` agree with CameraCoordinator, ImageCatalog and ImageStore.
- [V] SSDD Table 1 against the SDD Parameters table, group by group: 72 camera features and the two timeouts, none missing, none extra.
- [V] Health convention of the deployment: `PingEntries` WARN 3, FATAL 5 cycles (`Ldc/Deployment/Top/LdcTopologyDefs.hpp`, `Svc/Subtopologies/CdhCore/PingEntries.hpp`); `HLTH_PING_LATE` is a FATAL event (`Svc/Health`).
- [V] The data checksum of a product is computed in `Svc.DpWriter` (`Svc/DpWriter/DpWriter.cpp` line 95), not in the sending component.
- [V] CRC-32 cost: the same table-driven loop, byte at a time, takes 52 ms per 24.5 MB on this machine (2.4 GHz). The framework's version reads four bytes per step and is faster [I].

## Routed to the human gate (not counted)

| Key | Item |
|---|---|
| design-needs-human-adjudication:CameraManager | New component. Three choices for the design owner: (1) the stream reader is an `Os::Task` inside an active component, with a mutex and a condition variable, rather than a separate driver component; (2) the transport split is a C++ interface (`CameraTransport`), not an F Prime port boundary; (3) `Blackfly.ImageStored` in the device library carries `isJpeg`, a project concept (ruling R-1). The SDD states its reasons for (1) and (2). |

## Requirement by requirement: met by the design, not only traced

| Requirement | Met? | Note |
|---|---|---|
| REQ-LDC-001, 015 | yes | one thread pair per slot; start runs per slot |
| REQ-LDC-002, 003, 004 | yes | transport chosen in `configure`; same framing above both transports; static table and identity check |
| REQ-LDC-005, 006, 077 | yes | 72 + 2 parameters; written at each start; a set during capture is stored only |
| REQ-LDC-007 | yes | read-back channels after `READ_BACK` |
| REQ-LDC-008 | yes | refusal faults the slot; a locked feature is skipped (proposal P3, see could fix) |
| REQ-LDC-009 | yes, with risk | rate is the camera's; drops are counted |
| REQ-LDC-016 | **no** | see design-intent-mismatch:captureIn-stop |
| REQ-LDC-017 | yes | start bounded by `START_BUDGET_MS` 10 s |
| REQ-LDC-021 | yes | `State` channel and `statusOut` |
| REQ-LDC-022, 023, 024, 026 | yes | events and `FAULTED` until the next start |
| REQ-LDC-025 (system) | **at risk** | see design-fault-handling-gap:captureIn-start |
| REQ-LDC-027, 041 | yes | discard and drop counters |
| REQ-LDC-033, 034, 036 | yes for 8-bit Bayer at full size; **no** for larger payloads | see design-fault-handling-gap:PayloadSize |
| REQ-LDC-040 | yes | notice before the product; buffer request repeated |
| REQ-LDC-094 (system) | no figure given | see design-margin-erosion:3.10 |

## Architecture classification (architecture-review Step 1)

- Event-driven active component with one helper task. Async ports for requests, ticks, pings and product answers; three internal ports from the reader. Coherent; no sync input port. Classifiable.
- Category 4 (topology wiring) deferred. Category 7: the helper task is a departure and is documented in SDD 3.2 → routed item above, no separate finding.

## Design principles ledger (design-principles-review)

Skipped, covered by design-review categories 7 and 8: DR-6.3.5.3, DR-4.11.6.3, DR-4.11.4.2, DR-4.11.4.5, DR-4.11.4.6, DR-4.9.1.2.

| Rule | Result |
|---|---|
| DR-4.11.1.1.1 architecture documented | pass |
| DR-4.11.1.3 semantics of data interfaces | pass (units in parameter and channel annotations; record layout in section 4) |
| DR-4.11.2.1, 2.2 initialization, restart | pass (idle until the first request; a running camera is stopped first) |
| DR-4.11.2.4 initialization trace telemetry | pass (`SlotBackend`, `State`) |
| DR-4.11.3.3 parameter specification | fail → design-intent-mismatch:captureIn-stop (same finding: no range for `ACK_TIMEOUT`) |
| DR-4.11.4.7 time-outs | pass (every transport wait bounded) |
| DR-4.11.4.12 data set consistency | pass (parameters applied only at a start) |
| DR-4.11.4.13 thread safety | n/a (needs implementation): the reader calls the time-get port and the internal ports from its own task; the implementation must keep `m_reader` the only shared data |
| DR-4.11.4.14 managed state transitions | pass (state diagram, three states) |
| DR-4.11.6.2 fault diagnostics | pass (step, address, status in `ControlFailed`; control trace) |
| DR-4.4.6.1, 6.4, 6.8 visibility | fail → jpl:DR-4.4.6.4:ParameterLocked (could fix) |
| DR-4.4.7.1 rollover | pass (request ID wraps 65535 to 1; counters stop at the largest value; index cannot wrap in a sequence) |
| DR-4.9.3.1 fault containment | fail → design-fault-handling-gap:captureIn-start (same finding) |
| DR-4.1.3.2 operator error | fail → design-fprime-anti-pattern:queue-overflow (same finding) |
| P-2.3.x design for operations | pass, with the could-fix items below |
| DR-4.11.5.4 stress testing | n/a (test design pass) |

## Findings

| Key | Tag | Class | Site | Finding | Rewrite |
|---|---|---|---|---|---|
| design-intent-mismatch:captureIn-stop | **must fix** | design-intent-mismatch | SDD 3.6 `captureIn`, stop; `ACK_TIMEOUT`; REQ-LDC-016 | [V] A stop waits up to `ACK_TIMEOUT` for the camera, then up to 300 ms for the reader. `ACK_TIMEOUT` is an unbounded `U32` parameter, so a legal value above 1500 ms breaks the 2 s of REQ-LDC-016 (ledger P14 says so). [V] The stop is also queued behind a start that may run 10 s on the same thread. [V] CameraCoordinator gives up after `STOP_TIMEOUT_TICKS` 2 ticks of 1 Hz, which is between 1 and 2 s, while this design answers at up to 1.5 s at the default: a slow, successful stop can be marked FAULTED by the coordinator. | Stop: wait for the `AcquisitionStop` acknowledgement at most `STOP_ACK_MS` = 1000 (new constant), not `ACK_TIMEOUT`; total stop bound 1300 ms, stated in 3.6. Keep `ACK_TIMEOUT` for start exchanges. Tell the project campaign the bound so `STOP_TIMEOUT_TICKS` covers it. |
| design-fault-handling-gap:captureIn-start | **must fix** | design-fault-handling-gap | SDD 3.6 `captureIn`, start; 3.7; 3.10 "Capture start time"; `START_BUDGET_MS` | [V] The start runs on the component thread for up to 10 s of transport waits, during which no ping is answered. [V] The deployment's health convention is FATAL after 5 missed cycles; the health component runs once a second in the designed topology [I]. A camera that answers slowly on one slot then raises a FATAL event for the whole process, against REQ-LDC-025 and F-4 to F-6 (only that slot faults). The SDD leaves it open: "health ping period must exceed the budget, or the budget be lowered". | Either `START_BUDGET_MS` = 2000 (below the WARN threshold; the measured start is about 300 exchanges and one 225 ms acknowledgement), or run the start as steps between messages (one step group per dispatch, self-sent internal port) so pings and a stop are served. State the ping budget in 3.10 as a number. |
| design-fault-handling-gap:PayloadSize | **must fix** | design-fault-handling-gap | SDD 3.6 `productRecvIn`, 3.7 `READ_BACK`; `PIXEL_FORMAT`, `WIDTH`, `HEIGHT`; `ImageStore.Config.BUFFER_SIZE` | [V] `PIXEL_FORMAT` can select 16-bit Bayer and `RGB8Packed`; at full size the payload is 49 MB or 73.5 MB [I]. [V] The store's buffers are 25 MiB. Every buffer request is then refused, every image is dropped, the slot stays `CAPTURING` and stores nothing, with only a throttled `WARNING_LO`. Nothing in the design compares the read-back `PayloadSize` with what the store can give. Raising the buffer size instead costs up to 32 x 73.5 MB = 2.35 GB of the 4 GB (REQ-LDC-094). | `configure(..., maxPayloadBytes)`; step `READ_BACK` fails when `PayloadSize` exceeds it: new event `PayloadTooLarge(payloadSize, maxPayload)` `WARNING_HI`, slot `FAULTED`. Report to the project gate which pixel formats the 25 MiB buffers allow. |
| design-margin-erosion:3.10 | **could fix** | design-margin-erosion | SDD 3.10; External References; ledger "Risk" | [V] 3.10 says the product checksum runs on the component thread. At the pinned framework it runs in `Svc.DpWriter`, one thread for all ten slots: the risk belongs to ImageStore, and the cost per image is tens of ms, not the component's. [V] The SDD cites ldc-project @ 52d6573; REQ-LDC-094 (4 GB) arrived after it and 3.10 gives no memory total. | 3.10 Processor row: "no copy of pixel data in the component; the checksum is computed by the product writer". Add a row "Memory per slot: two image buffers from the store, 1 MiB scratch, 1 MiB and 1 KiB socket areas, trace 1024 entries, two task stacks", with the sum in bytes, and re-pin the references to d73d731. |
| design-margin-erosion:UsbTransport.streamReadPayload | **could fix** (low-confidence) | design-margin-erosion | SDD 3.2 transport table | [I] "queued bulk IN transfers into consecutive parts of the buffer" does not say how many 1 MiB transfers are queued at once. All 24 at once is 24.5 MB of kernel USB memory per slot; the bench limit in the system plan is `usbfs_memory_mb` 16. | State the number queued at once (for example 8) and the kernel memory that needs per USB3 slot. |
| design-fprime-anti-pattern:queue-overflow | **could fix** | design-fprime-anti-pattern | `pingIn`, `DUMP_CONTROL_TRACE`; SDD 3.3, 7 | [V] `pingIn` asserts on a full queue where the peer components and the skill's table use `drop`; the async command asserts too, so repeated `DUMP_CONTROL_TRACE` during a blocked start can end the process (operator error, DR-4.1.3.2). | `async input port pingIn: Svc.Ping drop`; give the command a queue-full hook that answers BUSY, as CameraCoordinator does. |
| design-code-mismatch:instance | **could fix** | design-intent-mismatch | SDD 3.5 instance line; `sketch/Top.fpp` | [V] The SDD shows `queue size 30 ... priority 100`; the designed topology has `queue size 10 ... priority 50`. Section 7 rests its overflow waiver on "the queue size is set so it cannot fill". | Drop queue size and priority from 3.5 (deployment tuning); in section 7 state the least queue depth the waiver needs, as a number the deployment must meet. |
| design-intent-mismatch:parameter-order | **could fix** (low-confidence) | design-intent-mismatch | SDD 3.7 `PARAMETERS` | [I] Lower and upper limit pairs (`AUTO_EXPOSURE_*_LOWER_LIMIT` / `UPPER_LIMIT`, `BALANCE_WHITE_AUTO_*`) are written in table order. A valid pair above the camera's current pair is refused at the lower limit, and the slot faults at every start. The pathfinder shows limits depend on other features and violations are refused [V]. | State the rule in 3.7: for a limit pair, write the upper limit first when raising and the lower first when lowering, or write each pair widest-first. |
| jpl:DR-4.4.6.4:ParameterLocked | **could fix** | jpl-DR-4.4.6.4 | event `ParameterLocked` | [V] A commanded parameter that is not applied is reported at `ACTIVITY_LO`. The operator's setting silently differs from the camera's. | `severity warning low`. |
| design-fault-handling-gap:IMAGE_TIMEOUT | **could fix** | design-fault-handling-gap | SDD 3.6 `schedIn`; defaults | [I] The timeout counts from capture start and between frames. At a frame rate of 0.2 Hz the default 5000 ms faults a healthy slot. | One line in 5.2: "`IMAGE_TIMEOUT` must exceed the frame period plus the exposure time." |
| design-missed-reuse:Pixels-record | **could fix** | design-missed-reuse | SDD 3.8, section 4 | [V] The payload is read straight into the `Pixels` record. `Fw::DpContainer` has no call that reserves an array record, so the record header must be written by hand. | Say so in 3.8 ("the reader's buffer starts after the `Pixels` record header, which the component writes; `setDataSize` closes the record"), so the unit test can decode the product with the standard container format. |
| sdd-scope:peers-and-bench | **could fix** | design-scope-creep | SDD section 6, section 7, External References | [V] A device-library SDD names project components (CameraCoordinator, ImageStore, ImageCatalog) in its sequence diagram and waiver table, and a distribution package ("Ubuntu 24.04 package `libusb-1.0-0` 2:1.0.27-1"), against SD-2 and SD-5. | Role names ("coordinator", "product store", "catalog"); "`libusb` 1.0". |
| design-intent-mismatch:imageStoredOut | **could fix** (low-confidence) | design-intent-mismatch | `imageStoredOut`; ImageCatalog `imageStoredIn` | [V] The peer port is `guarded`: the component thread waits on the catalog's lock at every image, while the catalog serves selections under the same lock. The wait is the peer's to bound. | One line in 3.6: "the notice is a synchronous call; its receiver must return within one frame period." |

## Totals
must fix: 3   could fix: 10   open disagreements: 0   (routed, not counted: 1)

## Disagreement log
| Round | Key | Author position | Reviewer position | Status |
|---|---|---|---|---|
| — | — | — | — | none |

must fix: 3  could fix: 10  open disagreements: 0
