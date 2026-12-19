# Blackfly::CameraSimulator

## Introduction

CameraSimulator is a test-support program, not an F Prime component. One process stands in
for one FLIR Blackfly S BFS-U3-244S8C camera (firmware 2103.0.628.0). It serves one
client, a CameraManager socket transport, over a local socket. It answers the USB3 Vision
control messages the camera answers, with the same status and length, and sends image frames
as the camera does. Each instance has a slot number, 0 to 11. Its images carry a picture that
is different for each slot, and the slot, the image index and the time stamp in large
characters. An image is a function of a few values only, so a checker can compute it again.
The program logs every message it receives. It never imitates a faulty camera. The
*reference camera* is a working camera of this model whose recorded behaviour is the truth
the simulator is built and tested against.

## Requirements

| ID | Requirement | Verification | Traces to |
|---|---|---|---|
| REQ-CamSim-001 | The simulator shall accept every control message and stream reset record CameraManager sends. | Integration Test | Request |
| REQ-CamSim-002 | For the capture start-to-stop sequence, acknowledgement status and length shall equal the reference camera's. | Integration Test | Request |
| REQ-CamSim-003 | Each simulator instance shall produce an image that differs from every other instance's. | Unit Test, Integration Test | Request |
| REQ-CamSim-004 | Images shall show slot, index and capture time in characters at least 64 pixels high. | Unit Test, Integration Test | Request |
| REQ-CamSim-005 | Control and stream messages shall comply with USB3 Vision 1.0 and GenCP 1.0. | Unit Test, Integration Test | REQ-CamSim-001 |
| REQ-CamSim-006 | The simulator shall acknowledge every read and write command addressed to a Table 1 register. | Unit Test, Integration Test | REQ-CamSim-001 |
| REQ-CamSim-007 | For each Table 2 trace command, acknowledgement status and length shall equal the recorded ones. | Unit Test, Integration Test | REQ-CamSim-002 |
| REQ-CamSim-008 | A write meeting a Table 3 condition shall be refused with that row's status. | Unit Test | REQ-CamSim-002 |
| REQ-CamSim-009 | A refused write shall leave every register value unchanged. | Unit Test | REQ-CamSim-002 |
| REQ-CamSim-010 | A command meeting a Table 3 no-answer condition shall get no acknowledgement. | Unit Test | REQ-CamSim-002 |
| REQ-CamSim-011 | AcquisitionStart shall get a pending acknowledgement, then success within 250 ms of the command. | Unit Test, Integration Test | REQ-CamSim-002 |
| REQ-CamSim-012 | Bootstrap registers shall report the Table 4 identity, with a serial number unique per slot. | Unit Test | REQ-CamSim-001 |
| REQ-CamSim-013 | Each frame shall be one leader, the payload transfers the SIRM programs, and one trailer. | Unit Test, Integration Test | REQ-CamSim-001 |
| REQ-CamSim-014 | Each frame's payload length shall equal the PayloadSize register value. | Unit Test, Integration Test | REQ-CamSim-001 |
| REQ-CamSim-015 | While no frame waits, mean leader spacing over 10 s shall equal the resulting-frame-rate period within 2 percent. | Unit Test | REQ-CamSim-001 |
| REQ-CamSim-016 | After the AcquisitionStop acknowledgement, the simulator shall send no further leader. | Unit Test, Integration Test | REQ-CamSim-001 |
| REQ-CamSim-017 | A payload longer than the programmed transfers shall be cut short with trailer status 0xA101. | Unit Test | REQ-CamSim-001 |
| REQ-CamSim-018 | With nine frames waiting, each new frame shall be dropped whole and counted. | Unit Test | REQ-CamSim-001 |
| REQ-CamSim-019 | Each instance shall take its slot number, 0 to 11, from a startup argument. | Unit Test | REQ-CamSim-003 |
| REQ-CamSim-020 | Two slots' full-size images shall differ in 25 percent of pixels outside the stamp box. | Unit Test, Integration Test | REQ-CamSim-003 |
| REQ-CamSim-021 | Each image of at least 800 by 256 pixels shall carry the Table 7 stamp. | Unit Test, Integration Test | REQ-CamSim-004 |
| REQ-CamSim-022 | Each stamp character shall be at least 64 pixels high. | Unit Test | REQ-CamSim-004 |
| REQ-CamSim-023 | The stamp shall equal the leader's block ID modulo 10^9 and its timestamp in whole milliseconds. | Unit Test, Integration Test | REQ-CamSim-004 |
| REQ-CamSim-024 | Image pixels of the `default` scene shall depend only on the Table 5 values. | Unit Test | REQ-CamSim-003, REQ-CamSim-004 |
| REQ-CamSim-025 | Given Table 5 values as arguments, the program shall write that image, or exit nonzero if the file cannot be written. | Unit Test | REQ-CamSim-003, REQ-CamSim-004 |
| REQ-CamSim-026 | The simulator shall log each received message with a Table 6 verdict. | Unit Test, Integration Test | REQ-CamSim-001 |
| REQ-CamSim-027 | A failed log write shall end the process with a nonzero exit status. | Unit Test | REQ-CamSim-001 |
| REQ-CamSim-028 | After a client disconnect, the simulator shall serve a new client from power-up register values. | Unit Test | REQ-CamSim-001 |
| REQ-CamSim-029 | A second client shall be refused while one is connected, leaving the first unaffected. | Unit Test | REQ-CamSim-001 |
| REQ-CamSim-030 | A bad or incomplete socket record shall be logged as rejected and the connection closed. | Unit Test | REQ-CamSim-001 |
| REQ-CamSim-031 | An invalid argument, unusable path or input file, or refused memory shall end startup nonzero. | Unit Test | REQ-CamSim-003 |
| REQ-CamSim-032 | On SIGTERM the simulator shall remove its socket and exit 0 within 1 s. | Unit Test | REQ-CamSim-001 |
| REQ-CamSim-033 | The simulator shall allocate no memory after startup. | Inspection | REQ-CamSim-001 |
| REQ-CamSim-034 | A stream reset record shall end the acquisition and discard every waiting frame. | Unit Test | REQ-CamSim-001 |
| REQ-CamSim-035 | With `TriggerMode` on and `TriggerSource` software, each `TriggerSoftware` shall produce one frame. | Unit Test | REQ-CamSim-001 |
| REQ-CamSim-036 | With `TriggerMode` on and any other `TriggerSource`, no frame shall be produced. | Unit Test | REQ-CamSim-001 |
| REQ-CamSim-037 | Each slot's image of 1920 by 1200 or larger shall contain that slot's whole Table 8 mascot. | Unit Test | REQ-CamSim-003 |
| REQ-CamSim-038 | At startup the simulator shall replace a socket file left by an ended instance. | Unit Test | REQ-CamSim-001 |
| REQ-CamSim-039 | One instance shall deliver the Table 9 one-instance load for 60 s without a drop. | Unit Test | REQ-CamSim-001 |
| REQ-CamSim-040 | Eleven instances together shall deliver the Table 9 load for 60 s without a drop. | Unit Test | REQ-CamSim-001 |
| REQ-CamSim-041 | With four acknowledgements unsent, a further command shall close the connection and be logged. | Unit Test | REQ-CamSim-001 |
| REQ-CamSim-042 | After a stream reset and the next acknowledgement, no earlier acquisition's record shall be sent. | Unit Test | REQ-CamSim-001 |
| REQ-CamSim-043 | The mascot's horizontal place shall follow the leader timestamp: left to right once per 10 s, then again from the left. | Unit Test | REQ-CamSim-004 |
| REQ-CamSim-044 | The mascot's vertical place shall go one step down per block ID, below the stamp box, and return to the top after 16 steps. | Unit Test | REQ-CamSim-004 |
| REQ-CamSim-045 | The simulator shall serve `BayerRG12p` and `BayerRG16` images at the width, height and offsets written to it, 12-bit samples laid out as in Table 10. | Unit Test, Integration Test | REQ-CamSim-001 |
| REQ-CamSim-046 | `AdcBitDepth`, `LUTEnable`, `TestPattern` and the other features of Table 11 shall be readable and writable, with the reference camera's power-up values. | Unit Test | REQ-CamSim-006 |
| REQ-CamSim-047 | With `ChunkModeActive` on, each payload shall end with the chunks of Table 12 that are enabled, and `PayloadSize` shall include them. | Unit Test, Integration Test | REQ-CamSim-001 |
| REQ-CamSim-048 | The exposure time and gain chunks of an image shall hold the values applied to that image. | Unit Test, Integration Test | REQ-CamSim-001 |
| REQ-CamSim-049 | An `ExposureTime` or `Gain` written during acquisition shall apply from the second image that starts after the write's acknowledgement. | Unit Test, Integration Test | REQ-CamSim-001 |
| REQ-CamSim-050 | In the scenes of Table 13 other than `default`, each sample shall be the scene's value for the exposure time and gain applied to the image, limited to 4095. | Unit Test, Integration Test | REQ-CamSim-003 |
| REQ-CamSim-051 | The scene shall be the one named in the scene file when an image starts; with no file or no readable name, `default`. | Unit Test | REQ-CamSim-003 |
| REQ-CamSim-052 | The simulator shall log, per image, block ID, a hash of the bytes sent (`-` when started with `--no-image-hash`), exposure time and gain applied and scene; and each feature write with its time. | Unit Test, Integration Test | REQ-CamSim-026 |
| REQ-CamSim-053 | With the frame log argument given, the simulator shall keep a copy of the bytes sent for each of the last images, up to the count given. | Unit Test | REQ-CamSim-026 |
| REQ-CamSim-054 | `ExposureTime` shall report the reference camera's limits for the `AdcBitDepth` in force and refuse a value outside them. | Unit Test | REQ-CamSim-008 |

Rows 001 to 004 are the top-level requirements, taken from the request for a camera
simulator. Every other row refines one of them. `Unit Test` is a test of `### Unit-test list`;
`Integration Test` is a test of `## Tests`.

### Table 1 — register model

| Region | Address | Content |
|---|---|---|
| ABRM | 0x00000 to 0x0024F | GenCP bootstrap registers |
| SBRM | 0x10000, 0x44 bytes | USB3 Vision bootstrap registers |
| SIRM | 0x20000, 0x30 bytes | stream interface registers |
| EIRM | 0x28000, 0x0C bytes | event interface registers |
| Manifest table | 0x40000 | one entry: the device description file |
| Feature registers | per feature | every feature of the generated register table: value, flags, minimum, maximum, increment and fraction-bit registers |

A register the reference camera does not implement (HeartbeatTimeout, DeviceSoftwareInterfaceVersion,
the IIDC2 address) is not in Table 1.

The generated register table is the one CameraManager's model is generated from: every exposed
camera feature, 142 of them (`pathfinder/genicam/blackfly_regtable.json` of branch
`campaign/regtable` @ bf327cd). `tools/gen_registers.py` makes `RegisterTable.cpp` from it: 437
registers, 2456 bytes of power-up values. Power-up values are the reference camera's register
snapshot; a register that snapshot does not hold (the auto-exposure limits, the auto-algorithm
region, saturation, sharpening, colour transformation, defect correction) has the value read from
the reference camera after a `DeviceReset` (`tools/regsnap-power-up-01908168.txt`), so its flags
register reports the feature available as the camera does. The range registers of such a feature
keep their power-up values: they are not recomputed. Limit (finding CS-F5, open): with the other
values of the all-parameter list set, the camera takes `AutoExposureExposureTimeLowerLimit` and
`AasRoiOffsetX`, `AasRoiOffsetY`, `AasRoiWidth`, `AasRoiHeight` of entry Ae; the simulator refuses the
first (out of its power-up range) and reports the four others locked. 11 features are in neither (the commands and
`ExposureActiveMode`, which the camera refuses to read). Such a feature
powers up as zero (an enumeration as its first entry), has no range check, accepts every entry,
and reads back what was written.

### Table 2 — recorded traces of the reference camera

| Trace (`Blackfly/pathfinder/truth/`) | Content |
|---|---|
| `02-bootstrap` | bootstrap register reads |
| `03-gencp-status`, `03b-gencp-malformed` | refused and unanswered commands |
| `04-pending-ack` | pending acknowledgement |
| `05-readback` | feature writes and read-back |
| `07-leader-trailer-chunk` | stream set-up, start, three frames, stop |
| `10a-access-while-streaming` | writes while acquiring |
| `10b-start-stop-ordering` | capture start-to-stop orderings |
| `test/int/reference/start-stop.trace` | CameraManager's control trace of one capture start to stop on the reference camera; recorded in DEVELOPMENT |

### Table 3 — refusals

| Condition | Answer |
|---|---|
| value below minimum, above maximum, or off increment | 0x8002 INVALID_PARAMETER |
| enumeration value with no implemented entry | 0x8002 INVALID_PARAMETER |
| address not in Table 1, or access spanning an address not in Table 1 | 0x8003 INVALID_ADDRESS |
| write to a read-only register | 0x8004 WRITE_PROTECT |
| write to `Width`, `Height`, `PixelFormat`, `TestPattern`, `IspEnable` or `AdcBitDepth` while acquiring | 0x8006 ACCESS_DENIED |
| command received while a pending command runs | 0x8007 BUSY |
| wrong prefix, unknown command ID, or request-acknowledge flag clear | no answer |
| length field that disagrees with the bytes sent, or reserved field not zero | answered as the well-formed command (recorded in `03b-gencp-malformed`) |
| command longer than 1024 bytes | no answer; not measured on the reference camera |
| read count of 1013 to 1024 bytes | answered with 1012 bytes; the length field names the count asked for (count 1013 recorded in `03-gencp-status`) |
| read count above 1024 bytes | 0x8002 INVALID_PARAMETER (count 4000 recorded in `03-gencp-status`; the boundary at 1024 is this design's choice, not measured) |

### Table 4 — identity

| Register | Value |
|---|---|
| GenCP version, USB3 Vision version | 0x00010000, 0x00010000 |
| Manufacturer, model, family | `FLIR`, `Blackfly S BFS-U3-244S8C`, `GEN3-USB` |
| Device version | `2103.0.628.0` |
| Serial number | `999000NN`, NN the slot in two digits: `99900000` to `99900011` |
| Maximum command and acknowledgement length | 1024 bytes |
| Maximum device response time | 200 ms |
| Manifest entry | the file size and SHA-1 of the device description in External References |

### Table 5 — values an image depends on

Slot; block ID; leader timestamp (ns); `PixelFormat`; `Width`, `Height`, `OffsetX`, `OffsetY`;
`ReverseX`, `ReverseY`.

### Table 6 — log verdicts

| Verdict | Meaning |
|---|---|
| `ACCEPTED` | answered as Table 1 and Table 3 say, refusals with a status included |
| `UNMODELLED` | valid command for an address not in Table 1; answered INVALID_ADDRESS |
| `REJECTED` | a Table 3 no-answer command, or a socket record with a bad header |

A message is accepted when its verdict is `ACCEPTED`.

### Table 7 — stamp

Three lines of characters, light on a dark box, at the top left of the image:

| Line | Text | Value |
|---|---|---|
| 1 | `SLOT N` | slot |
| 2 | `IDX nnnnnnnnn` | image index: the leader's block ID modulo 10^9, nine digits |
| 3 | `T sssssss.mmm` | capture time: the leader's timestamp, seconds and milliseconds, rounded down |

Characters are from the 5 by 7 dot font of `StampFont.hpp`.

### Table 8 — mascots

| Slot | Mascot | Background |
|---|---|---|
| 0 | rocket | diagonal stripes |
| 1 | rubber duck | rings |
| 2 | cat | checkerboard |
| 3 | robot | horizontal bars |
| 4 | flying saucer | dots |
| 5 | cactus | vertical bars |
| 6 | ghost | waves |
| 7 | snail | diamonds |
| 8 | teapot | zigzag |
| 9 | dinosaur | bricks |
| 10 | mushroom | crosses |
| 11 | anchor | sawtooth |

### Table 9 — load the instances sustain

Full-size (5320 by 4600) BayerRG8 frames, each client reading without delay, all instances
and their clients on four hardware threads of a 1.9 GHz processor.

| Case | Load |
|---|---|
| One instance | 5 frames/s |
| Eleven instances together | slot N at 0.4 + 0.2·(N−1) frames/s, N = 1 to 11: 0.4 to 2.4 frames/s, 15.4 frames/s in total |

### Table 10 — 12-bit sample layout

| Format | Bytes | Samples |
|---|---|---|
| `BayerRG12p` | b0, b1, b2 for two samples of one row | p0 = b0 \| (b1 & 0x0F) << 8; p1 = (b1 >> 4) \| (b2 << 4) |
| `BayerRG16` | little-endian 16-bit value | p × 16 + 4: the low four bits read 4 on the reference camera |

### Table 11 — features of the linear raw set-up

`AdcBitDepth`, `PixelFormat`, `GammaEnable`, `BalanceWhiteAuto`, `BalanceRatio` (red, blue), `LUTEnable`, `IspEnable`, `SharpeningEnable`, `ColorTransformationEnable`, `SaturationEnable`, `BlackLevel`, `ExposureAuto`, `GainAuto`, `Gain`, `ChunkModeActive`, `ChunkSelector`, `ChunkEnable`, `TestPattern`.

### Table 12 — chunk data

Each chunk is its data, then a 32-bit id, then a 32-bit data length, little-endian. Order after the image: image chunk id and length, the enabled chunks in the order below, CRC last.

| Chunk | Id | Data | Enabled at power-up |
|---|---|---|---|
| Image | 0x00000001 | the image itself; only id and length follow it | yes |
| `ExposureTime` | 0x05040008 | unsigned 32-bit, µs | no |
| `Gain` | 0x05200009 | signed 32-bit, the `Gain` register value | no |
| CRC | 0x07040002 | 32-bit CRC of the image | yes |

With chunk mode on the leader payload type is 0x4001, and `PayloadSize` is the image size plus 20 bytes plus 12 for each of the two chunks enabled (36 708 044 for a full `BayerRG12p` image with both).

### Table 13 — scenes

E is the exposure time applied to the image in µs, g the gain factor 10^(gain dB / 20), b the black level sample value: 4095 × `BlackLevel` percent / 100, rounded (20 at 0.5 percent).

| Scene name | Sample value, before the limit to 4095 | Depends on |
|---|---|---|
| `default` | the image of `### Image`: mascot, background and stamp | Table 5 only |
| `ramp` | b + (i mod 4096 − b) × E × g / 10000, i the index of the sample in the image in row order; at E 10000 and gain 0 every value 0 to 4095 occurs | E, g, geometry |
| `flat_<X>` | b + 3673.5 × E × g / X, rounded; X a whole number of µs from 1 to 30 000 000 | E, g |
| `noise` | uniform random 12-bit samples from a generator seeded with slot and block ID | slot, block ID |

A scene other than `default` is served in the 12-bit formats; in another format the simulator serves `default`.

## External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| USB3 Vision specification | AIA USB3 Vision 1.0 | Standard | bootstrap registers, control and stream framing |
| GenICam Generic Control Protocol | EMVA GenCP 1.0 | Standard | control messages, acknowledge statuses |
| BFS-U3-244S8C GenICam device description | XML model `BFS_U3_244S8`, schema 1.1, SHA-256 `9be43bbdcd76435a93e9dce4dd64e3535f0889b56e96095d0007616f98ffd4ad`; delivered as a zip of 67623 bytes, SHA-1 `ad4370397be7c60b6c00af21b3baa24054daebf1`; never committed | ICD | register addresses, types, ranges |
| Reference camera record | lestarch-autobot/fprime-devices `blackfly-design` @ 2c1a25a, `Blackfly/pathfinder/REPORT.md`, `truth/`, `genicam/` | Other | measured behaviour of the reference camera; generated register table |
| CameraManager SDD | lestarch-autobot/fprime-devices `blackfly-design` @ 2c1a25a, `Blackfly/CameraManager/docs/sdd.md` | ICD | `CameraTransport` and `SocketTransport`, the client of this program; image metadata; control trace |
| Original request | lestarch-autobot/ldc-project `docs/ask.md` | Other | the request for a camera simulator |
| F Prime C++ design rules | lestarch-autobot/fprime `system-campaign-skills` @ 5b5e110, `.github/skills/fprime-cpp-design/SKILL.md` | Standard | coding rules |

## Design

### Process

- One executable, `blackfly-camsim`. One process is one camera. C++14 in the F Prime style: no exceptions, no RTTI, fixed-width types, `FW_ASSERT`, every return value checked, bounded loops.
- It is built by the F Prime build system as an executable module of the `fprime-devices` library. It links `Fw/Types` and the C library only. It has no FPP model, no ports, commands, events, channels or parameters.
- One thread. One `poll()` loop serves the listening socket, the client socket, one timer and a signal descriptor for SIGTERM. Frame bytes are written in non-blocking pieces, so control messages are answered while a frame is on its way, as on the camera.
- All memory is taken at startup: the register store, one image buffer of the largest frame (5320 by 4600, three bytes per pixel), one command buffer of 1024 bytes, a queue of four acknowledgements of 1024 bytes each, a nine-entry frame queue. A refused request for memory ends startup with status 2.
- The register table is generated at development time from the device description by the pathfinder generator and compiled in. Power-up values come from the as-found register snapshot of the reference camera. No XML is read at run time.

```mermaid
flowchart LR
    CM[CameraManager socket transport] -- control records --> SK[Socket server]
    SK -- acknowledgements, frames --> CM
    SK --> GC[GenCP handler]
    GC --> RM[Register model]
    RM --> AQ[Acquisition engine]
    AQ --> IR[Image renderer]
    AQ --> SK
    GC --> LG[Message log]
    AQ --> LG
```

| Part | Does |
|---|---|
| Socket server | listens, accepts one client, splits the byte stream into records, queues output |
| GenCP handler | checks the command header, runs READMEM and WRITEMEM, builds acknowledgements and pending acknowledgements |
| Register model | holds every Table 1 register; applies access, range, increment, enumeration and lock rules; recomputes dependent limits |
| Acquisition engine | frame timer, block ID, device clock, nine-entry queue, leader, payload split, trailer |
| Image renderer | pure function from Table 5 to payload bytes |
| Message log | one text line per message and per frame |

### Startup arguments

| Argument | Meaning |
|---|---|
| `--slot N` | slot number 0 to 11; required |
| `--socket PATH` | socket path; default `/tmp/blackfly-camsim-N.sock` |
| `--log PATH` | message log file; default standard output |
| `--genicam-zip PATH` | optional local copy of the device description zip, served at its manifest address |
| `--scene-file PATH` | scene file, read when each image starts (see Scenes, chunk data and exposure lag) |
| `--frame-log DIR COUNT` | keep the bytes sent for the last `COUNT` images (1 to 1024) as files in `DIR` |
| `--no-image-hash` | `IMAGE` log lines hold `-` in place of the hash; for rate tests (the hash of a full-size image takes most of a 100 ms frame period on one hardware thread) |
| `--render FILE` with `--index`, `--timestamp-ns`, `--pixel-format`, `--width`, `--height`, `--offset-x`, `--offset-y`, `--reverse-x`, `--reverse-y` | write one image to `FILE` and exit; no socket |

Exit status: 0 after SIGTERM or a completed `--render`; 1 for a bad argument; 2 for a startup failure (socket, memory, an unreadable `--genicam-zip` or `--render` file); 3 for a log write error; 4 for a failed wait on the sockets (`FAULT poll failed` in the log).

### Socket protocol

The socket is a Unix domain stream socket. The simulator listens; CameraManager's socket
transport connects. Connecting is plugging the camera in; closing is unplugging it.

USB3 Vision depends on transfer boundaries, and a stream socket has none. So every USB
transfer travels as one record: an 8-byte header, then the transfer bytes, unchanged.

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | magic 0x4253, little-endian |
| 2 | 1 | channel: 0 control, 1 event, 2 stream |
| 3 | 1 | kind: 0 DATA, 1 RESET, 2 HELLO |
| 4 | 4 | length of the bytes that follow, little-endian; at most 1048576 |

| Record | Direction | Stands for |
|---|---|---|
| DATA, control | client to simulator | one bulk OUT transfer on the control endpoint: one GenCP command |
| DATA, control | simulator to client | one bulk IN transfer: one acknowledgement or pending acknowledgement |
| DATA, stream | simulator to client | one bulk IN transfer on the stream endpoint: a leader, one payload transfer, or a trailer |
| DATA, event | simulator to client | one event transfer; never sent |
| RESET, stream | client to simulator | clear-halt on the stream endpoint: the simulator drops queued frames and ends the acquisition |
| HELLO, control | simulator to client, once after accept | the transport's identity text: `CameraSimulator slot N serial 999000NN` |

- The record payload is byte for byte what the camera puts on the wire. GenCP framing, request IDs, pending acknowledgements and the leader, payload, trailer sequence stay above the transport, in CameraManager.
- The client reads one record for each transfer it would request from the camera. A record longer than the requested length is the client's overflow error, as with `libusb`.
- The socket's send buffer stands in for the USB host: when the client does not read, writes stop, frames wait in the queue, and the ninth waiting frame makes the next one drop.
- Any other channel, kind or direction, a wrong magic, or a length above the limit is a bad header.
- Output is written one record at a time. Acknowledgements go first: one waits at most for the rest of the stream record being written, 1 MiB. The wait is zero only while the client reads the stream.
- An acknowledgement is unsent while its write to the socket would block; that happens only while stream data the client does not read fills the socket. Four acknowledgements can wait. A command that would need a fifth closes the connection with a `CLIENT BACKLOG` log line. A client that reads its acknowledgements never gets there: GenCP allows one command at a time.
- A second client is accepted and closed at once, with no HELLO, and logged `REFUSED`. The startup probe of another instance connects and closes at once: with no client connected it is logged `CLIENT CONNECTED` and `CLIENT DISCONNECTED`, with a client connected `REFUSED`. A client that disconnects and connects again at once is served: the loop handles the connected client before it accepts.
- Writes use `MSG_NOSIGNAL`. `EPIPE` or a reset connection is a client disconnect.
- The SIRM payload transfer size register accepts at most 1048576, the value CameraManager uses on the camera, so no record exceeds the limit.
- At startup the simulator tries to connect to an existing socket path. If nothing answers, the file is left over from a killed instance and is replaced. If something answers, startup fails with status 2.

### Control behaviour

- A command is `U3VC`, flags, command ID, length, request ID, then the READMEM or WRITEMEM fields. The acknowledgement repeats the request ID. Statuses and lengths follow Table 3 and the Table 2 traces.
- Plain registers are acknowledged at once. `AcquisitionStart` sends one pending acknowledgement (0x0805, 200 ms) and the success acknowledgement 180 ms after the command. A command that arrives in between gets BUSY.
- Every feature is a block of 4-byte little-endian registers: flags, value, minimum, maximum, increment, fraction bits. A write is checked against the block's current limits. The camera never clamps, and neither does the simulator.
- Dependent limits are recomputed after each accepted write: offset maxima from width and height; `PayloadSize` from size and pixel format; `AcquisitionResultingFrameRate` from the rate model.
- Locks that follow a mode are recomputed with them: the flags register reports `ExposureTime` locked while `ExposureAuto` is not Off, `Gain` locked while `GainAuto` is not Off, and `AcquisitionFrameRate` locked while `AcquisitionFrameRateEnable` is off (the power-up state locks all three). `AutoExposureControlPriority` reports available only while `ExposureAuto` and `GainAuto` are both not Off, as the reference camera does.
- Rate model: the frame period is the largest of the exposure time, the read-out time (linear in `Height`, fitted to the `06-rate` traces per pixel format) and `PayloadSize` divided by `DeviceLinkThroughputLimit`. With `AcquisitionFrameRateEnable` set, the period is not shorter than the `AcquisitionFrameRate` period.
- `TimestampLatch` copies the device clock, nanoseconds since process start, into the latch value register.
- Reads of the device description file answer from the `--genicam-zip` file when given; otherwise they are `UNMODELLED`.
- `AcquisitionMode` `Continuous` runs until `AcquisitionStop`. `SingleFrame` ends the acquisition after one frame, `MultiFrame` after `AcquisitionFrameCount` frames.
- The `AcquisitionFrameRate` register holds 125000000 divided by the rate. Its limits are the reference camera's: the lowest rate is 1 frame/s. A lower rate is made with software triggers.
- With `TriggerMode` off, frames follow the rate model. With `TriggerMode` on and `TriggerSource` `Software`, each `TriggerSoftware` write queues one frame. With any other source no frame comes: the simulator has no trigger line.
- On client disconnect every register returns to its power-up value.

### Stream behaviour

- A frame is a 52-byte leader (`U3VL`, block ID, payload type 0x0001, or 0x4001 with chunk mode on, timestamp, pixel format, size, offset), the payload, and a 32-byte trailer (`U3VT`, block ID, status, valid payload size, line count).
- The payload is split as the SIRM says: `count` transfers of the programmed size, then final transfer 1, then final transfer 2. No zero-length transfer is sent.
- The first leader leaves 180 ms plus the exposure time after `AcquisitionStart`. An `AcquisitionStart` within 100 ms of the `AcquisitionStop` that ended an acquisition, with no stream disable or RESET in between, is acknowledged 60 ms later (240 ms): the reference camera's start-stop-ordering trace shows it. Later frames start one frame period apart, on the monotonic clock.
- The block ID counts frames. It continues over stop and start while the stream stays enabled. It restarts at 0 when the stream is enabled again.
- The queue holds block ID and timestamp only. The image is rendered when its turn to be sent comes, so nine waiting frames cost no image memory.
- A dropped frame leaves a gap in the block IDs and adds one to `TransferQueueOverflowCount`.
- `AcquisitionStop` empties the queue. A frame already begun is finished, unless a RESET record follows.
- A RESET record abandons the frame being sent at the next record boundary and ends the acquisition. A stream record that is partly written when the RESET arrives is written whole (the client's record framing stays intact), with the size it was begun with whatever is written to the stream registers meanwhile, and is the last of that frame; the `ABANDONED` line counts its payload bytes and the frame file holds it. When that record is the trailer, the client has the whole frame: it is logged (`FRAME`, `IMAGE`) and counted as a frame sent, not as abandoned. No stream record of an earlier acquisition is sent after the acknowledgement of the first command that follows the RESET.
- A frame whose start time has passed by more than one period because the simulator itself was late (rendering or processor time, not the client) is skipped and logged `FRAME ... LATE`. It leaves a block ID gap but does not count in `TransferQueueOverflowCount`. `LATE` is a simulator fault the reference camera never shows; a run with a `LATE` line is not valid evidence.

### Image

- Each slot has a mascot, a background (Table 8) and two colours. The mascot is a 16 by 16 pixel drawing, enlarged to a quarter of the image height. Its place shows time and index at a glance (REQ-CamSim-043, REQ-CamSim-044):
  - Horizontal: the left edge is at `floor(t · (W − S + 1) / 10000)` pixels, with `t` the leader timestamp in whole milliseconds modulo 10000, `W` the image width and `S` the mascot's side. It goes from the left edge to the right edge at a fixed speed in 10 s and then starts again from the left: it wraps, it does not turn back. The slot number has no part in it, so two slots show their mascots at the same horizontal place for the same device time, whatever their frame rates. Device time zero is each instance's start (the `START` log line gives its wall-clock time), so instances started together agree within their start spread.
  - Vertical: the top edge is at `T + floor(n · (H − S − T) / 15)` pixels, with `n` the block ID modulo 16, `H` the image height and `T` the stamp box height. Each image is one step lower than the one before; the image after the sixteenth step is at the top again. A dropped frame shows as a step of two.

- The background of slot N has a period of 96 + 16·N pixels and its own shape, so two slots differ over most of the image.
- The stamp is Table 7. Its time is the simulator's device clock, the one the leader carries, not the system time CameraManager records at arrival. The `START` log line gives the wall-clock time of device time zero.
- Glyphs are 5 by 7 dots in a 6 by 8 cell. A dot is a square of `k` pixels, `k` is the image width divided by 80, rounded down, kept between 10 and 32. A character is 7·k pixels high: 70 at least. The longest lines have 13 characters: 13 × 6 × 10 = 780 pixels wide and 3 × 8 × 10 = 240 high at `k` = 10. The box adds a margin of 8 pixels on each side: 796 by 256.
- The stamp is drawn light on a dark box. In Bayer formats every pixel of a dot has the same value, so the characters survive without colour processing.
- The image is drawn in sensor coordinates. `OffsetX` and `OffsetY` move the window over the mascot and background; the stamp stays at the window's top left. `ReverseX` and `ReverseY` mirror the background and mascot, not the stamp.
- Pixel formats rendered: `BayerRG8`, `BayerRG16`, `BayerRG10p`, `BayerRG12p`, `Mono8`, `RGB8Packed`. In the `default` scene exposure, gain and the other analog features change no pixel, and the 12-bit sample of a pixel is its 8-bit value at full scale (v × 16 + v / 16, rounded down: 255 gives 4095), laid out as in Table 10 in both 12-bit formats; the other scenes are in `### Scenes, chunk data and exposure lag`.
- Reading the stamp back: a checker finds the box, measures `k`, and matches each cell against the 5 by 7 font.
- Computing an image again: take slot, `blockId`, `cameraTimestamp`, format and geometry from the product record, run `--render`, and compare the files.
- Cost: the whole image is drawn into the one buffer when format or geometry changes. Each frame redraws only three rectangles: the mascot's old place (background restored by computing it), its new place, and the stamp box.
- The mascot's sixteen vertical places are all below the stamp box. The box is 24·k + 16 pixels high and the mascot a quarter of the image height, so the mascot is whole when three quarters of the height is at least the box height. That holds for every image of 1920 by 1200 or larger (box at most 784 high). In a smaller image the mascot may be cut or covered by the stamp box. When the height is less than the box height plus the mascot's side, the top place is lowered to `H − S` and the sixteen places are one: such an image does not show the index by the mascot.
- The time stamp reaches the pixels through the stamp text and the mascot's horizontal place, both in whole milliseconds. To compute an image again, `--timestamp-ns` takes the product's `cameraTimestamp`.

### Scenes, chunk data and exposure lag

- Exposure and gain applied: each image has an applied exposure time and gain. A write of `ExposureTime` or `Gain` acknowledged while acquiring is held with the count of images started since; it becomes the applied value of the second image that starts after the acknowledgement. Four writes of a feature can wait; a further one takes the place of the newest waiting. Before `AcquisitionStart` a write applies to the first image.
- The applied values go into the image's chunks (Table 12) and into the scene (Table 13). The `ExposureTime` register reads the value written, rounded as the reference camera rounds it; the chunk holds the applied value.
- `ExposureTime` limits follow `AdcBitDepth`: 23 to 30 000 010 µs at 12 bits, 16 to 30 000 003 µs at 8 bits; a value outside is refused with the status of Table 3.
- Scene file: startup argument `--scene-file <path>`. The file holds one scene name on one line of at most 32 characters. It is read when each image starts, with one bounded read; an unknown name, an empty file or no file gives `default`. The scene of an image is in its log line.
- The frame period does not depend on the scene. `noise` and `ramp` draw the whole image for each frame; `flat` fills it when the applied values change. The load of Table 9 holds for `default`.
- Frame log: startup argument `--frame-log <directory> <count>`. The bytes sent for an image (leader, payload, trailer) are written to one file per block ID; the oldest is replaced when `count` files exist. The memory for one image copy is taken at startup.
- Log lines added: `IMAGE <block id> <sha256 of the bytes sent> <exposure µs> <gain register> <scene>` per image and `WRITE <feature> <value> <device time ns>` per accepted feature write.
- The simulator still imitates no faulty camera: a chunk is absent only when its `ChunkEnable` is off.

### Message log

One line of text per event, fields separated by spaces, time first (microseconds since start):

| Line | Fields |
|---|---|
| `MSG` | channel, kind, length, command ID, request ID, address, count, verdict, acknowledgement status and length |
| `LEADER` | block ID, timestamp; written when the leader record is queued |
| `FRAME` | block ID, payload size, trailer status, written after the trailer; or `DROPPED` (client), `LATE` (simulator), `ABANDONED` (reset) |
| `LISTENING` | no field; written once the socket accepts connections (after `listen()`), so a test that waits for it is not refused |
| `CLIENT` | `CONNECTED`, `DISCONNECTED`, `REFUSED`, `BACKLOG` |
| `START`, `EXIT` | arguments; totals of each verdict, frames sent and frames dropped |

Each line is written and flushed before the answer is sent.

### Resources

Budgets are the design targets. The measured column is the optimized (`Release`) program on the
development machine, a virtual machine reporting 2400 MHz, with the unit tests `ProcessFiveHz`
and `ProcessElevenInstances`. It is above the 1.9 GHz of Table 9, so the figures are not for
record; they are measured again on the test setup. The limits of the flight computer (4 GB,
four processors at 1.9 GHz) are reported against, they do not stop a run.

| Resource | Budget | Measured | How measured |
|---|---|---|---|
| Memory taken at startup, default configuration | 73.4 MB image buffer, under 1 MB else | 78.7 MB address space, of it 73.4 MB image buffer; 4.0 MB resident before a client connects. Program file 344 kB (82 kB zero-initialized data) | `VmSize`, `VmRSS` of `/proc/<pid>/status`; `size` |
| Resident memory, full-size BayerRG8 | 26 MB an instance, 286 MB for eleven | 27.9 MB an instance, 307 MB for eleven by that figure: 8 percent of 4 GB | resident size read from `/proc/self/status`, in the `EXIT` log line |
| Socket send buffer | 2 MiB, set at accept | 2 MiB | `getsockopt` in the `CLIENT CONNECTED` line |
| Processor time per full-size frame | 10 ms: redraw under 2 ms, 24.5 MB socket write under 8 ms | 12.5 ms alone, 13.3 to 14.9 ms with nine instances: over budget | process CPU time divided by frames sent, in the `EXIT` line |
| Processor share, one instance at 5 frames/s | 5 percent of one hardware thread | 6.3 percent: over budget | same |
| Processor share, eleven instances at Table 9 load | 16 percent of one hardware thread in total | not measured with eleven; nine instances at 10.8 frames/s in total: 14.3 percent of one thread, 3.6 percent of four | same |

The one processor-heavy path is sending a frame: the stamp and mascot are redrawn and
24.5 MB are written to the socket, 12.5 ms a frame. Nothing else takes more than a millisecond.
The budgets were estimates; the measured cost is the socket copy, which the design cannot make
smaller. No frame was dropped or late at either load.

The instances run outside the memory group of the flight software and on hardware threads the test setup names. When an instance cannot keep its schedule it says so (`LATE`), so a late simulator is not taken for a slow client.

### Commands, events, telemetry, parameters, ports

None. The program is not an F Prime component. Its interfaces are the startup arguments, the
socket and the log.

### Out-of-scope failure modes

| Failure mode | Reason |
|---|---|
| Camera that does not start or stream | simulator imitates a working camera only |
| Rounded read-back of accepted values | status and length match without it; the request's "in all commands possible" is met at the acknowledgement |
| Camera events and chunk data | fixed off by the system |
| Pixel formats other than the six rendered | refused with INVALID_PARAMETER; not measured |
| Images smaller than 800 by 256 | stamp is cut at the image edge |
| Slot difference in images smaller than the full sensor | the stamp box fills nearly all of the smallest image |
| Whole mascot in images smaller than 1920 by 1200 | the stamp box can cover it; the stamp's slot number still tells the slot |
| Hardware trigger lines | simulator has no lines; a line source gives no frames |
| Two instances given the same slot | second fails at the socket path; the operator gives unique slots |
| Client that never reads | frames drop; no timeout, as on the camera |

### Unit-test list

Tests run under `ctest` in this module. Tests named `Process*` start the built program and
talk to it over its socket.

| Test | Description | Requirements |
|---|---|---|
| GenCpFraming | Command and acknowledgement headers match USB3 Vision 1.0 and GenCP 1.0 layouts. | REQ-CamSim-005 |
| RegisterReadAll | Every Table 1 register is read with success and its declared length. | REQ-CamSim-006 |
| RegisterWriteAll | Every writable Table 1 register accepts its minimum and maximum. | REQ-CamSim-006 |
| ModeLocks | `ExposureTime`, `Gain` and `AcquisitionFrameRate` report locked at power-up, unlocked once their mode allows a write, and locked again when the mode returns. | REQ-CamSim-006 |
| PowerUpFlagsOfUnsnapshottedFeatures | Ten features the first register snapshot does not hold read their flags register as the reference camera does after `DeviceReset`. | REQ-CamSim-006 |
| SelectorEntryRegisters | The registers of each selector entry read the reference camera's power-up values; the two balance ratios differ. | REQ-CamSim-006 |
| PriorityAvailability | `AutoExposureControlPriority` reports available at power-up and not available while `ExposureAuto` or `GainAuto` is Off. | REQ-CamSim-006 |
| TraceReplay | Each Table 2 trace command gets the recorded status and length. | REQ-CamSim-007 |
| RefusalTable | Each Table 3 status condition, and each length-field case, gives its recorded answer. | REQ-CamSim-008 |
| RefusalLeavesState | After each refused write, all register values equal those before it. | REQ-CamSim-009 |
| NoAnswerTable | Each Table 3 no-answer condition, over-long commands included, gives no acknowledgement and the next command works. | REQ-CamSim-010 |
| PendingAck | AcquisitionStart gives a pending acknowledgement, success within 250 ms, and BUSY in between. | REQ-CamSim-008, REQ-CamSim-011 |
| Identity | Bootstrap registers hold Table 4 values and twelve slots give twelve serial numbers. | REQ-CamSim-012 |
| FrameSequence | A frame is leader, programmed payload transfers and trailer, for four stream set-ups. | REQ-CamSim-013 |
| PayloadSize | Payload length equals PayloadSize for each rendered format at the three Test sizes. | REQ-CamSim-014 |
| ProcessFrameRate | Leader arrivals on the client's clock over 10 s have a mean spacing within 2 percent of the period at 1, 5 and the highest rate. | REQ-CamSim-015 |
| StopEndsFrames | No leader follows the AcquisitionStop acknowledgement. | REQ-CamSim-016 |
| PayloadTruncated | A payload longer than the programmed transfers is cut and its trailer reads 0xA101. | REQ-CamSim-017 |
| ProcessSlowClient | A stalled client loses whole frames after exactly nine wait; delivered frames are complete; gaps equal the overflow count. | REQ-CamSim-018 |
| SlotArgument | Slots 0 to 11 are accepted and shown; 12, -1 and text are refused. | REQ-CamSim-019, REQ-CamSim-031 |
| SlotsDiffer | All 66 slot pairs differ in 25 percent of pixels outside the stamp box, full size, per format. The renderer and the register model take slot 11 and assert on slot 12. | REQ-CamSim-003, REQ-CamSim-020 |
| StampReadBack | Characters read equal slot, block ID and millisecond timestamp, per format, at the three Test sizes; every slot 0 to 11 is read at every size. | REQ-CamSim-004, REQ-CamSim-021, REQ-CamSim-023 |
| StampHeight | Measured character height is at least 64 pixels at the three Test sizes. | REQ-CamSim-004, REQ-CamSim-022 |
| RenderPure | Equal Table 5 values give equal bytes; analog register changes alter no pixel. | REQ-CamSim-024 |
| ProcessRenderFile | The render arguments write the streamed frame's payload; an unwritable file gives a nonzero status. | REQ-CamSim-023, REQ-CamSim-025 |
| LogVerdicts | Accepted, unmodelled and rejected messages each give one log line with that verdict. | REQ-CamSim-026 |
| ProcessLogFailure | `--log /dev/full` ends the process with status 3. | REQ-CamSim-027 |
| ProcessReconnect | After a disconnect while acquiring, a new client finds power-up registers and no frames. | REQ-CamSim-028 |
| ProcessSecondClient | A second client is closed without HELLO; the first still gets acknowledgements and frames. | REQ-CamSim-029 |
| BadRecord | Each bad header kind and a record cut short is logged rejected and closes the connection. | REQ-CamSim-030 |
| StreamReset | A stream reset record ends the acquisition and no queued frame arrives. | REQ-CamSim-034 |
| StopAckOrder | With frames waiting and none being sent, no leader follows the acknowledgement of AcquisitionStop or of a stream-enable clear, when stream records are taken right after each acknowledgement. | REQ-CamSim-001 |
| TriggerModeOnWhileAcquiring | TriggerMode set while frames run ends the free-running frames; a software trigger then gives one frame. | REQ-CamSim-001 |
| ProcessLongFrame | A frame of 282 payload records (8192-byte transfers) arrives whole with nothing sent meanwhile. | REQ-CamSim-001 |
| SoftwareTrigger | Five TriggerSoftware writes give five frames; none without a write. | REQ-CamSim-035 |
| LineTrigger | With a line trigger source, no frame arrives in 2 s and control still answers. | REQ-CamSim-036 |
| MascotPresent | At 1920 by 1200 and 5320 by 4600, each slot's image contains its whole mascot, clear of the stamp box. | REQ-CamSim-037 |
| MascotTimePlace | At 1920 by 1200 and 5320 by 4600 the mascot's left edge is the formula's value for timestamps over two crossings, the same for every slot and block ID; it never decreases within a crossing, reaches the right edge, and is at the left edge again at 10 s; the whole mascot is in the image. | REQ-CamSim-043 |
| MascotIndexPlace | At the same sizes the mascot's top edge is the formula's value for block IDs 0 to 47, the same for every timestamp: 15 steps down, then the top again; every place is clear of the stamp box and inside the image. | REQ-CamSim-044 |
| MascotRedraw | A run of frames whose mascot wraps in both directions, each drawn over the one before, equals the same frames drawn alone, at both sizes. | REQ-CamSim-024, REQ-CamSim-043, REQ-CamSim-044 |
| ProcessBadSocketPath | A socket path in a missing directory, or longer than the socket limit, ends with status 2. | REQ-CamSim-031 |
| ProcessStaleSocket | After SIGKILL, a new instance on the same path starts and serves a client. | REQ-CamSim-038 |
| StopMidFrameRestart | Stop and reset mid-payload, re-enable the stream, start: the next stream record is a leader, block ID 0. | REQ-CamSim-042 |
| ResetRecordInFlight | A stream reset between a record being taken and its being written whole, for the leader and each of two payload transfers: the frame ends with that record, one `ABANDONED` line with the payload bytes written, no `IMAGE` line; for the trailer: the `FRAME` and `IMAGE` lines of the same frame sent with no reset, counted as sent, no `ABANDONED` line. In each case the bytes given to the owner's copy are those handed out, also with the transfer size register rewritten while the record is in flight; no waiting frame follows; a frame queued by a new acquisition before the record is done arrives whole. | REQ-CamSim-034, REQ-CamSim-042 |
| ProcessResetRecordInFlight | The program, with a full-size record partly in the socket: a stream reset, then the client reads; the program keeps running, logs one `ABANDONED`, answers a read, sends no further stream record, and a new acquisition gives a whole frame. A test that the program survives; on a host so loaded that the record is not yet in the socket after the wait, it passes without a record in flight. What the record's accounting is, `ResetRecordInFlight` shows. | REQ-CamSim-034 |
| AckBacklog | With the stream write blocked, four commands leave the connection open; a fifth closes it, logged `BACKLOG`. | REQ-CamSim-041 |
| ProcessStartupFailure | An unreadable `--genicam-zip` and a refused memory request each end startup with status 2. | REQ-CamSim-031 |
| ProcessFiveHz | One instance, full-size BayerRG8, 5 frames/s for 60 s: every block ID arrives, overflow count 0. | REQ-CamSim-039 |
| ProcessElevenInstances | Eleven instances at the Table 9 load for 60 s, each frame asked for by a software trigger at the slot's rate: every block ID arrives, overflow counts 0. | REQ-CamSim-040 |
| ProcessSigterm | SIGTERM removes the socket and ends the process with status 0 within 1 s. | REQ-CamSim-032 |
| TwelveBitLayout | `BayerRG12p` and `BayerRG16` images of a known sample set unpack by Table 10 to that set, at three sizes and with offsets. | REQ-CamSim-045 |
| SetUpFeatures | Each Table 11 feature reads its power-up value, takes a write and reads it back. | REQ-CamSim-046 |
| ChunkPayload | With chunk mode on and each combination of the two enables, the payload ends with the Table 12 chunks, `PayloadSize` and the trailer's valid size include them, and the leader type is 0x4001; with chunk mode off none is sent. | REQ-CamSim-047 |
| ChunkValues | Chunks of successive images hold the applied exposure and gain. | REQ-CamSim-048 |
| ExposureLag | An `ExposureTime` written between images n and n + 1 is in the chunk and the samples of image n + 2 and not of n + 1; the same for `Gain`; a write before `AcquisitionStart` is in image 0. | REQ-CamSim-049 |
| ExposureLagBurst | Four, five and seven `ExposureTime` writes between images n and n + 1: images up to n + 1 carry the earlier value, image n + 2 and later the last value written. | REQ-CamSim-049 |
| ExposureLagOverflow | Three writes after image n and two after image n + 1 (five waiting, one more than can): image n + 2 carries the third, image n + 3 and later the fifth. | REQ-CamSim-049 |
| ExposureLagRestart | Two exposure writes and two gain writes of different age waiting at `AcquisitionStop`: every image of the next acquisition carries the later one of each. | REQ-CamSim-049 |
| SceneValues | `ramp`, each of three `flat_<X>` and `noise` give the Table 13 samples at two exposures and two gains, limited to 4095; `flat_<X>` at exposure X gives 20 + 3673.5 rounded. | REQ-CamSim-050 |
| SceneFile | The scene follows the file at the next image; no file, an empty file and an unknown name give `default`; a scene in an 8-bit format gives `default`. | REQ-CamSim-051 |
| ImageLog | Each image has one `IMAGE` line whose hash equals that of the bytes the client received, with exposure, gain and scene; each feature write has one `WRITE` line. With the hash turned off the line holds `-` in its place. | REQ-CamSim-052 |
| FrameLog | With `--frame-log` and count 3, after five images the files of the last three exist and equal the bytes received. | REQ-CamSim-053 |
| ExposureLimits | `ExposureTime` at each limit is taken and one step outside refused, at both `AdcBitDepth` values. | REQ-CamSim-054 |
| AcquisitionModes | `SingleFrame` sends one frame, `MultiFrame` `AcquisitionFrameCount` frames, then the acquisition ends. | REQ-CamSim-001 |
| QueueDrops | With nine frames waiting a further frame is dropped: a block ID gap and one more in `TransferQueueOverflowCount`. | REQ-CamSim-001 |
| ReferenceImages | The image of each slot at 1920 by 1200 RGB8Packed has the stored checksum. | REQ-CamSim-003 |

Test sizes: 800 by 256, 1920 by 1200 and 5320 by 4600; the middle size also with offsets
(1000, 800) and both reverse flags set.

The stamp tests read characters with a reader in the test code that holds its own copy of the
font. `ReferenceImages` compares twelve stored reference images, one per slot at 1920 by 1200,
committed as picture files with their checksums after a person has looked at each one. So a
renderer fault is not hidden by a matching fault in the checker.

`ProcessFiveHz` and `ProcessElevenInstances` pin the instances and their reading clients to four
hardware threads, check the mean leader interval within 2 percent, and report the Resources
figures. They record the processor frequency limit; above 1.9 GHz the result is reported as
not for record. `ProcessFrameRate` runs at full-size BayerRG8 and checks an overflow count of 0. Its highest rate is the
`AcquisitionFrameRate` maximum read back at that size and format. A refused memory request is
made with a process memory limit.

The tests build with the address sanitizer. A sanitizer build of the program is several times
slower, so the tests take the program under test from `CAMSIM_UT_BINARY` when it is set: an
optimized build. Without it the highest rate of `ProcessFrameRate` is reported as not run, and `ProcessFiveHz` and
`ProcessElevenInstances` are skipped: a load measurement of the sanitizer build is no evidence. The
Table 9 rates are below the 1 frame/s minimum of `AcquisitionFrameRate`, so
`ProcessElevenInstances` sends one software trigger per frame, as CameraManager must at those
rates. A `ProcessFrameRate` run with a `LATE` line is no evidence and is repeated, three runs at
most. `ReferenceImages` compares slot images with checksums made by `tools/make_reference.py`;
the pictures in `test/ut/reference/` are for a person to look at.

`AckBacklog`: start acquisition at full size and read nothing until no `LEADER` line appears
for two periods. Then send read commands without reading. `StopMidFrameRestart`: read the
leader and one payload transfer, write `AcquisitionStop`, send RESET, read nothing, clear and
set the stream enable bit, write `AcquisitionStart`; no record of the old frame follows its
success acknowledgement.

Coverage target: 95 percent of lines. REQ-CamSim-033 is inspected: no allocation call is
reachable after startup.

## Tests

Integration tests of this module, in `test/int/` (pytest, F Prime integration test API). They
run in the `Ldc` deployment of `lestarch-autobot/ldc-project`, built by the project, with every
camera slot on the socket transport and one simulator per slot. No camera is connected. They
use these names of that deployment: commands `cameraCoordinator.SET_ENABLE_MASK`,
`cameraCoordinator.START_CAPTURE`, `cameraCoordinator.STOP_CAPTURE`,
`cameraN.DUMP_CONTROL_TRACE`, and the camera parameter set commands `cameraN.<NAME>_PRM_SET`.

<!-- fth:tests:begin -->
_Generated by `fth render-sdd-tests` from the plan — do not edit by hand; the package renderer fails when this table and the plan disagree._

| Test | Purpose | Requirements |
|---|---|---|
| L0-1 | The built image answers with its version strings while eleven simulator processes stand in for the cameras of slots 1 to 11. | REQ-CamSim-001, REQ-CamSim-026 |
| L2-1 | One capture start to stop on a simulator gives the reference camera's control trace; no message rejected. | REQ-CamSim-001, REQ-CamSim-002, REQ-CamSim-005, REQ-CamSim-006, REQ-CamSim-007, REQ-CamSim-011, REQ-CamSim-013, REQ-CamSim-014, REQ-CamSim-016, REQ-CamSim-026 |
| L2-2 | A start with the 32 parameter values the reference camera takes together, each off its default but the shutter mode, is fully accepted (CS-A4). | REQ-CamSim-001, REQ-CamSim-006, REQ-CamSim-026 |
| L2-3 | Twelve instances' stored images differ pairwise and show slot, index and capture time. | REQ-CamSim-001, REQ-CamSim-003, REQ-CamSim-004, REQ-CamSim-020, REQ-CamSim-021, REQ-CamSim-023, REQ-CamSim-026 |
<!-- fth:tests:end -->

Other verification rows (hand-maintained, outside the derived table):

| Test | Description | Requirements |
|---|---|---|
| WireComparison | One capture start to stop gives the reference camera's control trace; no message rejected. | REQ-CamSim-001, REQ-CamSim-002, REQ-CamSim-005, REQ-CamSim-006, REQ-CamSim-007, REQ-CamSim-011, REQ-CamSim-013, REQ-CamSim-014, REQ-CamSim-016, REQ-CamSim-026 |
| AllParameters | A start with the 32 camera parameter values the reference camera and the simulator take together, each off its default but the shutter mode, is fully accepted (CS-A4). | REQ-CamSim-001, REQ-CamSim-006, REQ-CamSim-026 |
| ImageContent | Twelve instances' stored images differ pairwise and show slot, index and capture time. | REQ-CamSim-001, REQ-CamSim-003, REQ-CamSim-004, REQ-CamSim-020, REQ-CamSim-021, REQ-CamSim-023, REQ-CamSim-026 |

| Test | Procedure | Pass |
|---|---|---|
| WireComparison | Start one simulator. Enable its slot, start capture, wait 5 s, stop capture, dump the control trace. | Same request sequence as `start-stop.trace`. Each acknowledgement equal in status and length. Simulator log: no `REJECTED` and no `UNMODELLED` line; at least one `FRAME` line; no `LEADER` line after the `AcquisitionStop` acknowledgement. |
| AllParameters | Start one simulator. Set every numeric camera parameter to its default plus one register increment (minus one at the maximum) and every enumerated one to its next value. The values are `test/int/all_parameters.json`, made by `tools/gen_all_parameters.py`; it lists the parameters whose range holds one value. Of its 69 values the 32 are sent that the reference camera and the simulator both write when all are set (`test/system/tests/l2_2_not_sent.json` names the others and the reason). Start capture, wait 5 s, stop. | Capture started. Simulator log: no `REJECTED` and no `UNMODELLED` line; the `AcquisitionStart` write is logged accepted. No frame is asked for: the values turn the trigger mode on with a line source. |
| ImageContent | Start twelve simulators, slots 0 to 11. Start capture on all, wait 5 s, stop. Take the first and last stored product of each slot. | Every pair of slots: images differ in 25 percent of pixels or more outside the stamp box. Characters read from each image equal the product's `slot`, `blockId` and `cameraTimestamp` in milliseconds, and are 64 pixels high or more. Ten simulator logs: no `REJECTED` and no `UNMODELLED` line. |

Test-setup note: `start-stop.trace` is recorded once, in DEVELOPMENT, by the same deployment
with one slot on the reference camera over USB3 (Blackfly S BFS-U3-244S8C, firmware
2103.0.628.0) and every camera parameter at its default. It is committed as test data. Without
it `WireComparison` is not run and REQ-CamSim-002 is reported unverified; `TraceReplay`
compares against the other Table 2 traces.

Component Development Checklist: [checklist.md](checklist.md)
