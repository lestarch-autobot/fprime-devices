# Blackfly::CameraManager

## 1. Introduction

CameraManager is an active F Prime component that operates one FLIR Blackfly S BFS-U3-244S8C
camera for one camera slot, numbered 0 to 11; a deployment holds up to twelve instances. It reaches the camera through a transport chosen at startup: USB3
(`libusb`), or a local socket that carries the same USB3 Vision messages. On a capture start request it writes its parameters to the camera, reads the
camera's values back into telemetry, and starts acquisition. Each image that arrives becomes one
RAW data product with the slot, sequence, image index and capture time. It reports the slot
idle, capturing or faulted. A fault stops the slot's capture until the next capture start
request. It keeps a trace of the control exchanges that a command writes to a file.
It is ticked by the deployment at a period given at startup (100 ms in the LDC deployment) and counts its image timeout in those ticks.
A slot with no camera fitted starts idle and becomes faulted at a capture start.
The camera it accepts is identified in section 3.9.

## 2. Requirements

| ID | Requirement | Verification | Traces to |
|---|---|---|---|
| REQ-CamMgr-001 | The component shall control its camera through the USB3 or socket transport configured at startup. | Integration Test, Unit Test | REQ-LDC-002 |
| REQ-CamMgr-002 | The component shall send GenCP 1.0 ReadMem and WriteMem commands and accept USB3 Vision 1.0 image leaders, payloads and trailers. | Unit Test, Integration Test | REQ-LDC-002, REQ-LDC-003 |
| REQ-CamMgr-003 | Feature register addresses shall equal those of the BFS-U3-244S8C device description, SHA-256 `9be43bbd…ffd4ad`. | Unit Test, Inspection | REQ-LDC-004 |
| REQ-CamMgr-004 | A camera whose identity differs from the Camera identity table shall fault the slot with a `WARNING_HI` event. | Unit Test | REQ-LDC-004 |
| REQ-CamMgr-005 | The component shall have the parameters of the Parameters table. | Unit Test | REQ-LDC-005, REQ-LDC-006 |
| REQ-CamMgr-006 | Each capture start shall write to the camera every parameter that holds a value and is not skipped under REQ-CamMgr-011. | Unit Test, Integration Test | REQ-LDC-006, REQ-LDC-009 |
| REQ-CamMgr-007 | A parameter set during a capture sequence shall reach the camera at the next capture start. | Unit Test | REQ-LDC-077 |
| REQ-CamMgr-008 | After each capture start, telemetry shall report the camera's read-back value of every Parameters table feature the camera reports available. | Unit Test, Integration Test | REQ-LDC-007 |
| REQ-CamMgr-009 | A parameter write not acknowledged with success shall fault the slot with a `WARNING_HI` event. | Unit Test | REQ-LDC-008 |
| REQ-CamMgr-010 | A capture start that faults the slot shall start no acquisition and store no image. | Unit Test | REQ-LDC-008 |
| REQ-CamMgr-011 | A parameter whose feature the camera reports locked or unavailable shall be skipped and counted in telemetry. | Unit Test | REQ-LDC-008 |
| REQ-CamMgr-012 | A capture start request shall start image acquisition and report the slot capturing. | Unit Test, Integration Test | REQ-LDC-001, REQ-LDC-015, REQ-LDC-017 |
| REQ-CamMgr-013 | A capture stop request the camera acknowledges with success shall end acquisition and report the slot idle. | Unit Test, Integration Test | REQ-LDC-016, REQ-LDC-103 |
| REQ-CamMgr-014 | A capture start request during capture shall be ignored with a `WARNING_LO` event. | Unit Test | REQ-LDC-015 |
| REQ-CamMgr-015 | A capture stop request while not capturing shall leave the slot state unchanged. | Unit Test | REQ-LDC-016, REQ-LDC-026 |
| REQ-CamMgr-016 | The component shall report its slot state, idle, capturing or faulted, at each change. | Unit Test, Integration Test | REQ-LDC-021 |
| REQ-CamMgr-017 | A capture start not acknowledged with success within `ACK_TIMEOUT` shall fault the slot with a `WARNING_HI` event. | Unit Test, Integration Test | REQ-LDC-022 |
| REQ-CamMgr-018 | A capturing slot shall become faulted, with a `WARNING_HI` event, between `IMAGE_TIMEOUT` and `IMAGE_TIMEOUT` plus two tick periods after its last image (stored, dropped or discarded) or, with none, its capturing report, each discarded scheduler tick (REQ-CamMgr-044) or refused arming message adding one period. | Unit Test, Integration Test | REQ-LDC-023 |
| REQ-CamMgr-019 | A transport disconnect or read error during capture shall fault the slot with a `WARNING_HI` event. | Unit Test, Integration Test | REQ-LDC-024 |
| REQ-CamMgr-020 | A camera that cannot be opened at capture start shall fault the slot with a `WARNING_HI` event. | Unit Test, Integration Test | REQ-LDC-026, REQ-LDC-112 |
| REQ-CamMgr-021 | A faulted slot shall stay faulted until a capture start request, which tries the camera again. | Unit Test, Integration Test | REQ-LDC-026 |
| REQ-CamMgr-022 | Each image received complete shall be handed to storage as one RAW data product. | Unit Test, Integration Test | REQ-LDC-001, REQ-LDC-033 |
| REQ-CamMgr-023 | Each image product shall hold the camera's pixel bytes unchanged. | Unit Test, Integration Test | REQ-LDC-033 |
| REQ-CamMgr-024 | Each image product shall record the metadata of the Image metadata table. | Unit Test | REQ-LDC-034 |
| REQ-CamMgr-025 | Capture time shall be the system time read when the image's trailer arrives. | Unit Test | REQ-LDC-034 |
| REQ-CamMgr-026 | Each sequence's image index shall start at zero and increase by one per product handed to storage. | Unit Test | REQ-LDC-036 |
| REQ-CamMgr-027 | An image whose leader or trailer differs from the read-back image size shall be discarded and counted in telemetry. | Unit Test | REQ-LDC-027 |
| REQ-CamMgr-028 | An image arriving while no image buffer is available shall be dropped and counted in telemetry. | Unit Test | REQ-LDC-041 |
| REQ-CamMgr-029 | A refused image buffer request shall be repeated at the next scheduler tick, capture continuing. | Unit Test | REQ-LDC-040, REQ-LDC-041 |
| REQ-CamMgr-030 | Before handing over each product, the component shall announce its slot, sequence, index and capture time on its image notice output. | Unit Test | REQ-LDC-033, REQ-LDC-040 |
| REQ-CamMgr-031 | The component shall record command, address, status and length of the first `CONTROL_TRACE_CAPACITY` control exchanges since the capture start request. | Unit Test | REQ-LDC-003 |
| REQ-CamMgr-032 | The `DUMP_CONTROL_TRACE` command shall write the recorded control exchanges to a file. | Unit Test, Integration Test | REQ-LDC-003 |
| REQ-CamMgr-033 | A control trace file that cannot be written shall fail the command with a `WARNING_HI` event. | Unit Test | REQ-LDC-003 |
| REQ-CamMgr-034 | While no image is dropped, stored image rate shall equal `FRAME_RATE` within 5 percent over 60 s. | Integration Test | REQ-LDC-009 |
| REQ-CamMgr-035 | Frames missing from the camera's block ID sequence shall be counted in telemetry. | Unit Test | REQ-LDC-009 |
| REQ-CamMgr-036 | An acknowledgement whose request ID or command differs from the command sent shall not complete the exchange. | Unit Test | REQ-LDC-003 |
| REQ-CamMgr-037 | A stream transfer that is not the expected leader or trailer shall fault the slot with a `WARNING_HI` event. | Unit Test | REQ-LDC-003, REQ-LDC-027 |
| REQ-CamMgr-038 | From startup until the first capture start request, the slot shall be idle and send the camera nothing. | Unit Test | REQ-LDC-017 |
| REQ-CamMgr-039 | Each capture start shall first stop any acquisition the camera has running. | Unit Test | REQ-LDC-017 |
| REQ-CamMgr-040 | A failed control exchange of a capture start, other than a parameter write or `AcquisitionStart`, shall fault the slot with a `WARNING_HI` event. | Unit Test | REQ-LDC-003, REQ-LDC-026 |
| REQ-CamMgr-041 | A capture stop the camera does not acknowledge with success shall fault the slot with a `WARNING_HI` event. | Unit Test | REQ-LDC-016 |
| REQ-CamMgr-042 | The component's code shall allocate no memory after startup configuration. | Inspection | request: "no allocation after initialization" |
| REQ-CamMgr-043 | A capture stop request received while capturing shall be answered with an idle or faulted report within 1500 ms of receipt. | Integration Test, Unit Test | REQ-LDC-016, REQ-LDC-103 |
| REQ-CamMgr-044 | A scheduler tick the component cannot accept shall be discarded, capture continuing. | Unit Test | REQ-LDC-023 |
| REQ-CamMgr-045 | The wait for one control acknowledgement shall be the smaller of `ACK_TIMEOUT` and 1000 ms. | Unit Test | REQ-LDC-016, REQ-LDC-022 |
| REQ-CamMgr-046 | A capture start request shall be answered with a capturing or faulted report within `START_BUDGET_MS` of transport waits. | Unit Test, Integration Test | REQ-LDC-017 |
| REQ-CamMgr-047 | A capture start whose read-back payload size exceeds the configured largest image shall fault the slot with a `WARNING_HI` event. | Unit Test | REQ-LDC-033 |
| REQ-CamMgr-048 | A capture stop request during a capture start shall end the start and report the slot idle within 1500 ms of receipt. | Unit Test | REQ-LDC-016, REQ-LDC-103 |
| REQ-CamMgr-049 | During a capture start, the component shall accept its next request within 1500 ms. | Unit Test, Integration Test | REQ-LDC-016, REQ-LDC-026 |
| REQ-CamMgr-050 | With no camera present on its configured transport, the component shall complete startup configuration, leave the slot idle and raise no event. | Unit Test, Integration Test | REQ-LDC-112 |
| REQ-CamMgr-051 | The component shall report the slot number, 0 to 11, given at startup configuration in its slot status, image notice and image metadata. | Unit Test, Integration Test | REQ-LDC-001 |
| REQ-CamMgr-052 | REQ-CamMgr-018 shall hold at every tick period given at startup configuration. | Unit Test | REQ-LDC-023 |
| REQ-CamMgr-053 | With the queue size of section 3.5, scheduler ticks at the configured period shall not cause a capture request or image buffer to be refused while the component services no input for up to 1500 ms. | Unit Test | REQ-LDC-016, REQ-LDC-103 |
| REQ-CamMgr-054 | A capture start shall make the same exchanges and end within one tick period of the same time at every configured tick period. | Unit Test | REQ-LDC-017 |
| REQ-CamMgr-055 | An open of the transport whose result the component has not received when its wait of `OPEN_WAIT_MAX_MS` ends shall fault the slot with a `WARNING_HI` event. | Unit Test, Integration Test | REQ-LDC-026, REQ-LDC-112 |

`Integration Test` is a test of section 9: a component test of this component or a system test of the deployment's plan. `Unit Test` is a test of section 8. `CONTROL_TRACE_CAPACITY` and `START_BUDGET_MS` have their values in section 3.5. `OPEN_WAIT_MAX_MS` also.

### External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| USB3 Vision specification | AIA USB3 Vision 1.0 | Standard | bootstrap registers, control and stream framing |
| GenICam Generic Control Protocol | EMVA GenCP 1.0 | Standard | control messages, acknowledge statuses |
| BFS-U3-244S8C GenICam device description | XML model `BFS_U3_244S8`, schema 1.1, SHA-256 `9be43bbdcd76435a93e9dce4dd64e3535f0889b56e96095d0007616f98ffd4ad`; delivered by the camera as a zip of 67623 bytes, SHA-1 `ad4370397be7c60b6c00af21b3baa24054daebf1`; never committed | ICD | register addresses, types, ranges, conversions |
| Blackfly S BFS-U3-244S8 technical reference | Teledyne FLIR, revised 11/17/2022, SHA-256 `55eb792110512c0499a7568928c8b1afdb6a61b494dedc299c046d104dcb4d64`; never committed | Datasheet | feature meanings |
| Blackfly S pathfinder report and traces | lestarch-autobot/fprime-devices `blackfly-design` @ 2c1a25a, `Blackfly/pathfinder/REPORT.md`, `truth/`, `genicam/` | Other | measured camera behaviour, register table |
| F Prime data product container | nasa/fprime `devel` @ 433db6e, `Fw/Dp/docs/sdd.md` | ICD | product file format |
| System design and plan | lestarch-autobot/ldc-project `devel` @ 3a9c0cc, `docs/ssdd.md` (with its section Idiosyncrasies), `docs/design-record/sketch`, `test/system/plan.md` | Other | parent requirements, topology, system tests |
| `libusb` | 1.0 | Other | USB3 transport calls |
| F Prime C++ design rules | lestarch-autobot/fprime `system-campaign-skills` @ 90bc322, `.github/skills/fprime-cpp-design/SKILL.md` | Standard | coding rules |

## 3. Design

### 3.1 Component Diagram

![Component Blackfly.CameraManager](img/CameraManager.svg)

Special ports: command receive, registration and response; event and text event; telemetry; time get; parameter get and set.

### 3.2 Layers

| Layer | Does |
|---|---|
| `CameraManager` (component) | slot state, parameters, capture start and stop, image products, telemetry, events |
| `GenCpControl` | one control exchange: command framing, request ID, pending acknowledgements, acknowledgement wait (REQ-CamMgr-045), control trace |
| `StreamReader` | one task: leader, payload, trailer; checks; hands frames to the component |
| `RegisterTable` | static table generated from the device description at development time: address, length, conversion, limit and flag registers, enumeration values |
| `CameraTransport` (interface) | carries the USB3 Vision bytes; implemented by `UsbTransport` (`libusb`) and `SocketTransport` |
| `UsbCalls` (call table) | the `libusb` calls `UsbTransport` makes, behind one table of functions, so unit tests script them |

GenCP framing and the stream state machine sit above the transport, so both transports run the same code.

The stream reader is a task of its own (`Os::Task`), as in the F Prime byte-stream drivers (`Drv.LinuxUartDriver`, `Drv.TcpClient`): a stream read blocks for up to 100 ms and moves 24.5 MB per image, which the component thread cannot do while it serves requests, ticks and pings. The reader talks to the component through the three internal ports. The only shared data is the `m_reader` record, held under one `Os::Mutex` with one `Os::ConditionVariable`; a guarded port cannot be used because the reader must wait for a buffer with a time limit. The reader never holds the mutex during a transport call or a port call.

Framework facilities used: `Os::Task`, `Os::Mutex`, `Os::ConditionVariable`, `Os::File` (trace file), `Fw::DpContainer`. `Drv/Ip` is not used for the socket transport: it serves TCP and UDP, not Unix stream sockets.

| `CameraTransport` operation | `UsbTransport` | `SocketTransport` |
|---|---|---|
| `open()`, `close()` | find `1e10:4000` by serial string, claim interfaces 0 to 2 | connect to the socket path, read the HELLO record (Unix stream socket) |
| `controlWrite(bytes, length)` | bulk OUT 0x02 | one DATA record, control channel |
| `controlRead(buffer, capacity, timeoutMs)` gives length and time waited | bulk IN 0x82, capacity is the maximum acknowledgement length | one DATA record, control channel |
| `streamRead(buffer, length, timeoutMs)` gives length | bulk IN 0x81, one transfer | one DATA record, stream channel |
| `streamReadPayload(buffer, transferSize, count, final1, final2, timeoutMs)` gives length | bulk IN transfers into consecutive parts of the buffer, at most `USB_QUEUED_TRANSFERS` (8) queued at a time: 8 MiB of kernel USB memory per USB3 slot | one DATA record per transfer |
| `streamReset()` | end the stream read in progress, which cancels its queued transfers; no call into the device | one RESET record, stream channel; a record not sent whole marks the connection broken |
| `streamRecover()` | clear halt on 0x81 | nothing: the RESET record did it |
| `info()` | USB serial string, speed | HELLO text |

Every operation returns a status: success, timeout, error or disconnected. Every wait of the component thread has a time limit: a socket `open()` takes at most 1 s for the connect and the HELLO record together. The time of two calls is that of `libusb` and the kernel and has no limit inside the call: the USB `open()` (device list, serial string of each `1e10:4000` device, three claims) and the USB `streamRecover()` (a clear-halt request). The component thread therefore does not make these two calls, on either transport: it hands the call to the stream reader task, which is parked during a capture start, and waits for its result on an `Os::CountingSemaphore` the reader gives, with `waitTimeout` of `OPEN_WAIT_MAX_MS` (1000 ms). A call that has not returned by then ends the step as `TIMEOUT` and faults the slot (`CameraOpenFailed` for the open, `ControlFailed` for the clear-halt; REQ-CamMgr-055); the reader stays in the call until it returns, then closes the transport and parks. On this timeout the component thread makes no transport call and does not wait for the reader: it marks the transport as the reader's to close, raises the event and reports `FAULTED`. The reader gives the semaphore only for a call the component thread still waits for: a call that returns after its timeout gives nothing, so the count is zero when the reader parks and the next hand-over waits for its own result. The reader tests for a waiting component thread, stores the result and gives the semaphore while it holds the `m_reader` mutex. After a wait that timed out the component thread takes the mutex: when the result is there it takes the semaphore (the count is zero again) and goes on with the result; otherwise it withdraws the wait and marks the transport as the reader's to close, under the same mutex. Until it has parked, a capture start request ends at once with `CameraOpenFailed`, status `TIMEOUT`, and makes no call. Both calls are made in a capture start only and each ends its slice (the open also begins one). The wait is the operating system's timed semaphore wait, whose deadline is taken from the wall clock: a step of that clock during the wait lengthens it or ends it early (a false `TIMEOUT`, which faults the slot and is cleared by the next start). Their times on a camera are measured by CM-3. The limit also applies to the open of a fitted camera, which had no limit before; no open time has been measured against it (3.10). `streamReset()` may be called from the component thread while the reader is in a stream read; that read then returns with a timeout status. `close()` is called only after the reader has parked. The event channel is claimed and not read.

The socket carries control and stream records on one connection, and the component thread and the reader both read it. `SocketTransport` reads records under a read lock, held for one poll of at most 10 ms at a time so that neither thread delays the other by more. A record for the other channel is put in that channel's holding area (1024 bytes for control, 1 MiB for stream, one record each); a reader that finds the other holding area full waits, within its own time limit, for it to be taken. While the reader's stop flag is set or the reader is parked, a stream record met by a control read is discarded, so a stop is never held up by frames still arriving. Writes are under a write lock. `UsbTransport` needs neither: each endpoint has one reader.

Each socket record is an 8-byte header followed by its payload. One record stands for one USB transfer, so the bytes above the transport are the same on both transports.

| Header field | Bytes | Value |
|---|---|---|
| Magic | 2 | 0x4253, little-endian |
| Channel | 1 | 0 control, 1 event, 2 stream |
| Kind | 1 | 0 DATA (payload is one transfer), 1 RESET (no payload; on the stream channel it stands for a clear-halt), 2 HELLO (text naming the far end; the first record received after connect) |
| Length | 4 | payload bytes, little-endian, at most 1 MiB |

A record with a wrong magic, an unknown channel or kind, or a length above the limit gives the error status.

### 3.3 Ports

| Name | Kind | Type | Purpose |
|---|---|---|---|
| `captureIn` | async input | `Blackfly.CaptureControl` | capture start and stop request |
| `statusOut` | output | `Blackfly.SlotStatus` | slot state at each change |
| `imageStoredOut` | output | `Blackfly.ImageStored` | notice sent before each product |
| `schedIn` | async input, drop | `Svc.Sched` | tick, at the period given to `configure` (100 ms in the LDC deployment): image timeout, buffer retry, start-step resend, telemetry |
| `pingIn` | async input, drop | `Svc.Ping` | health ping |
| `pingOut` | output | `Svc.Ping` | health ping answer |
| `productRequestOut` | product request | — | ask for an image buffer |
| `productRecvIn` | async product receive | — | image buffer or refusal |
| `productSendOut` | product send | — | image product |
| `bufferReturnOut` | output | `Fw.BufferSend` | return a buffer that holds no product |
| `startStep` | internal, hook | — | to itself: run the next slice of a capture start |
| `frameReceived` | internal, block | — | stream reader: a frame is complete or discarded |
| `framesDropped` | internal, drop | — | stream reader: frames read with no buffer |
| `streamFailed` | internal, block | — | stream reader: stream ended |

A full queue drops a tick, a ping and a drop report (the count stays with the reader and is sent again); a `startStep` message that meets a full queue is noted by its overflow hook and the next tick sends it again; it blocks the stream reader on `frameReceived` and `streamFailed`; it answers the command with `BUSY` (queue-full hook); it asserts on `captureIn` and `productRecvIn`, which the queue size of 3.5 keeps from happening (3.12).

### 3.4 State

| Member | Values | Meaning |
|---|---|---|
| `m_state` | `IDLE`, `CAPTURING`, `FAULTED` | slot state |
| `m_sequence` | U32 | sequence number of the current or last capture |
| `m_imageIndex` | U32 | index of the next product in the sequence |
| `m_start` | active flag, step, position in the step, waits used | capture start in progress; the slot state stays `IDLE` or `FAULTED` until it ends |
| `m_ticksSinceImage` | U32 | ticks since the `ARM` step or the last frame |
| `m_armed` | bool | image timeout armed: set by the `ARM` step, cleared at every capture start, stop and fault |
| `m_bufferRequested` | bool | an image buffer request is unanswered |
| `m_frame` | geometry, pixel format, payload size | values read back at capture start that every frame must match |
| `m_counters` | U32 each | dropped, discarded, missed frames, locked parameters |
| `m_trace` | `CONTROL_TRACE_CAPACITY` entries, count | control exchanges since capture start |
| `m_reader` | parked, reading, armed buffer, stop flag; handed call, waiting mark, result of the call, transport to be closed by the reader (3.2) | shared with the stream reader under one mutex and condition variable |

```mermaid
stateDiagram-v2
    [*] --> IDLE
    IDLE --> CAPTURING: start request, all steps succeed
    IDLE --> FAULTED: start request, a step fails
    CAPTURING --> IDLE: stop request, stop acknowledged
    CAPTURING --> FAULTED: image timeout, disconnect, stream failure, stop not acknowledged
    FAULTED --> CAPTURING: start request, all steps succeed
    FAULTED --> FAULTED: start request, a step fails
```

### 3.5 Configuration and Setup

```fpp
constant FeatureNameSize = 48
```
Size of a camera feature name in an event.

```cpp
// CameraManagerCfg.hpp
static constexpr U32 CONTROL_TRACE_CAPACITY = 1024;        // exchanges kept
static constexpr U32 PAYLOAD_TRANSFER_SIZE = 1048576;      // bytes per payload transfer
static constexpr U32 MAX_PENDING_ACKS = 32;                // per control exchange
static constexpr U32 MAX_IGNORED_ACKS = 8;                 // per control exchange
static constexpr U32 BUFFER_WAIT_MS = 50;                  // reader wait for an image buffer
static constexpr U32 STREAM_POLL_MS = 100;                 // reader wait for a leader, payload part or trailer
static constexpr U32 START_BUDGET_MS = 10000;              // transport waits of one capture start
static constexpr U32 START_SLICE_MS = 250;                 // transport waits of one start slice
static constexpr U32 ACK_WAIT_MAX_MS = 1000;               // longest wait for one acknowledgement
static constexpr U32 USB_QUEUED_TRANSFERS = 8;             // payload transfers queued at a time
static constexpr U32 READER_PARK_MS = 200;                 // wait for the reader to park
static constexpr U32 CONTROL_WRITE_MAX_MS = 100;           // longest control write
static constexpr U32 STREAM_RESET_MAX_MS = 100;            // longest stream reset
static constexpr U32 STOP_MAX_MS = 1400;                   // longest capture stop
static constexpr U32 MAX_SLOT = 11;                        // highest camera slot
static constexpr U32 OPEN_WAIT_MAX_MS = 1000;              // longest wait for an open or clear-halt made by the reader task
```

```cpp
camera0.configure(0, Blackfly::Backend::USB3, usbSerialString, traceDirectory, tickPeriodMs, maxPayloadBytes);
camera1.configure(1, Blackfly::Backend::SOCKET, socketPath, traceDirectory, tickPeriodMs, maxPayloadBytes);
// ... one call per instance, up to camera11.configure(11, ...)
```
Slot, transport, device (USB serial string or socket path), directory of the control trace files, period of `schedIn`, largest image the product store's buffers hold. `configure` takes all memory and starts the stream reader task, parked. It asserts a slot above `MAX_SLOT`, a tick period of zero, a largest image of zero, and a message queue smaller than the rule below gives for `tickPeriodMs`. It makes no call to the camera, so it succeeds whether or not a camera is fitted (3.11). `tickPeriodMs` must be the period at which the deployment drives `schedIn`: 100 ms on the 10 Hz capture rate group of the LDC deployment. The component does not measure the period; a deployment that gives a wrong value scales the image timeout by the error (3.12). The deployment must take `tickPeriodMs` and the divider of the rate group from one constant, never two literals; system test L5-2 judges the time of the fault, so a mismatch fails it.

Queue size, stack size and priority are set by the deployment. The queue must hold at least `ticksWhileBusy + 16` messages, where `ticksWhileBusy` is 1500 ms divided by the tick period, rounded up, plus one: 32 messages at a tick period of 100 ms, 19 at 1000 ms. The count is that of 3.12. The earlier revision of this design asked for 10 messages at a 1000 ms tick, counting one capture request per coordinator tick and no spare; this revision counts four capture requests and four spare places at every period, so a deployment that takes it must raise the queue size, and `configure` asserts when it has not.

### 3.6 Port Handlers

**`captureIn`, start.** Admitted when the state is `IDLE` or `FAULTED` and no start is running; otherwise it raises `CaptureStartIgnored`. It empties the control trace, marks the start running and sends `startStep` to itself.

**`startStep`.** Runs the capture start steps of 3.7 in order, one slice per message: exchanges are made until the slice has used `START_SLICE_MS` of acknowledgement waits, or `START_SLICE_MS` of time by the clock (which counts control writes too), or the start ends, then the handler sends `startStep` to itself again. One message therefore keeps the thread for at most `START_SLICE_MS` plus one control write and one acknowledgement wait (1350 ms), and requests, pings and ticks are served between slices. The first failure closes the transport, raises that step's event and reports `FAULTED`; success reports `CAPTURING` with `CaptureStarted` and sends one more `startStep` message, the `ARM` step of 3.7. The start counts as running until `ARM` is handled, so an `ARM` message refused by a full queue is sent again by the next tick (3.3); a stop or a fault before `ARM` ends the start, and the late `ARM` is ignored. A message whose sequence is not the running start's is ignored.

**`captureIn`, stop.** While `CAPTURING`: it sets the reader's stop flag, writes `AcquisitionStop` and waits for its acknowledgement (REQ-CamMgr-045, at most 1000 ms), calls `streamReset()`, waits up to 200 ms for the reader to park, returns an unused buffer, and reports `IDLE` with `CaptureStopped`; a stop not acknowledged, or a reader not parked in time, closes the transport and reports `FAULTED` with `CaptureStopFailed`. The stop takes at most 1400 ms: a control write of at most 100 ms, the acknowledgement wait of at most 1000 ms, a stream reset of at most 100 ms and the wait for the reader of at most 200 ms, the last two measured by the clock and not by a count of sleeps; the stop makes no clear-halt request; the build fails when the sum of the four constants exceeds `STOP_MAX_MS` or 1500 ms. While a start is running and the slot is not `CAPTURING`: it ends the start, closes the transport (when the reader of an earlier capture has not parked, the next capture start closes it instead), and reports `IDLE` with `CaptureStartAbandoned`; it waits for no acknowledgement. Otherwise it raises `CaptureStopIgnored` and changes nothing.

**`frameReceived`.** Admitted when capturing and the frame's `sequence` argument is current. A good frame gets its metadata record, is announced on `imageStoredOut` (a synchronous call: its receiver must return within one frame period), sent on `productSendOut` and counted, and the next buffer is requested; a discarded frame is counted, raises `ImageDiscarded`, and its buffer is armed again.

**`framesDropped`, `streamFailed`.** `framesDropped` adds to the drop count and raises `ImagesDroppedNoBuffer`. `streamFailed` while capturing with the current `sequence` parks the reader, closes the transport and reports `FAULTED` with `CameraDisconnected` or `StreamFailed`.

**`productRecvIn`.** A buffer that arrives while capturing and holds the current payload size is armed for the reader; any other is returned on `bufferReturnOut`. A refusal clears `m_bufferRequested`, so the next tick asks again.

**`schedIn`.** While a start is running and no `startStep` message is waiting, it sends one. It first reports the frames dropped for lack of a buffer since the last tick; such frames show that the camera delivers, so they set the tick count to zero. While capturing and armed (3.7 `ARM`) it adds one to the tick count, and when the count is above the limit it raises `ImageTimeout` and faults the slot. The limit is `IMAGE_TIMEOUT` divided by the tick period, rounded up: the quotient, plus one when the remainder is not zero, so no `U32` value wraps (50 for 5000 ms at 100 ms, so the fault is raised at tick 51; 5 at 1000 ms, tick 6). The limit is computed at each tick from the value `IMAGE_TIMEOUT` then holds, which is the value the event reports; the tick count stops at its largest value. It asks for a buffer when none is armed or requested. It writes the changed telemetry channels. A tick on which nothing is due and no channel changed sends nothing on any port.

**`DUMP_CONTROL_TRACE`.** Admitted in every state; with a full queue the command is answered `BUSY`. It writes the trace to `ControlTrace_slot<N>_seq<S>.txt` in the trace directory, one line per exchange, and raises `ControlTraceDumped`, or fails the command with `ControlTraceDumpFailed`.

**`pingIn`.** Returns the key on `pingOut`. A ping that meets a full queue is dropped.

### 3.7 Capture start steps

| Step | Exchanges | Failure event |
|---|---|---|
| `OPEN` | open the transport, when it is not open; the call is made by the reader task and awaited for at most `OPEN_WAIT_MAX_MS` (3.2) | `CameraOpenFailed` |
| `BOOTSTRAP` | read the Camera identity registers one at a time, when the transport was just opened | `CameraIdentityMismatch`, `ControlFailed` |
| `RESET` | write `AcquisitionStop`, clear the stream enable bit, `streamReset()`, `streamRecover()` (made by the reader task and awaited for at most `OPEN_WAIT_MAX_MS`; alone in its slice) | `ControlFailed` |
| `FIXED` | write `AcquisitionMode` Continuous, `ChunkModeActive` off, `TransferControlMode` Basic | `ControlFailed` |
| `PARAMETERS` | for each parameter that holds a value, in Parameters table order: read the feature's flag register, then write the value unless locked or unavailable; limit pairs as below | `ParameterRefused` |
| `READ_BACK` | read every Parameters table feature the flag register reports available, `PayloadSize` and `AcquisitionResultingFrameRate`, and write the channels; `PayloadSize` above `maxPayloadBytes` fails the step; a width, height or pixel format that was not read back fails the step with status `MALFORMED` at the address of the feature | `ControlFailed`, `PayloadTooLarge` |
| `STREAM` | write the stream interface registers for `PayloadSize` in 1 MiB transfers, set the stream enable bit | `ControlFailed` |
| `START` | clear the counters of the sequence, release the reader, write `AcquisitionStart` | `CaptureStartNotAcknowledged` |
| `ARM` | none; a message of its own, sent when `START` has reported `CAPTURING`: sets the tick count to zero and arms the image timeout; ignored unless the slot is `CAPTURING` in the message's sequence | - |

- A parameter holds a value when it has a default or was set by command or loaded from the parameter database. A parameter set while capturing is only stored.
- When `WIDTH` or `HEIGHT` is written, `OffsetX` and `OffsetY` are written to 0 first. The rate parameters are last because their limits depend on the others.
- Parameter values are converted with the register table: identity, linear, fixed point, reciprocal, enumeration entry. Read-back uses the same table in reverse.
- One control exchange: write the command, then read acknowledgements. A pending acknowledgement continues the wait. The exchange ends as `TIMEOUT` when the waits add up to the smaller of `ACK_TIMEOUT` and `ACK_WAIT_MAX_MS`, and as `MALFORMED` after 32 pending or 8 ignored acknowledgements.
- A capture start that has taken more than `START_BUDGET_MS` in transport waits ends as a `TIMEOUT` of the current exchange, so a start is bounded however slowly the camera answers.
- A lower and upper limit pair (`AutoExposure*LowerLimit` and `UpperLimit`, `BalanceWhiteAutoLowerLimit` and `UpperLimit`) is written widest first: the camera's current upper limit is read, and the new upper limit is written before the new lower limit when the new lower limit is above it; otherwise the lower limit is written first.
- The `ARM` message waits in the queue behind the ticks that arrived during the last slice of the start, so those ticks, which belong to the time before capture, are handled before the timeout is armed and are not counted. A frame handled before `ARM` is stored as any other.
- The steps run in slices (3.6 `startStep`). Parameter values are those held when the `PARAMETERS` step reads them.
- The request ID goes from 1 to 65535 and then to 1 again.
- Every fault path sets the stop flag, calls `streamReset()`, waits for the reader to park, then closes the transport; except after a timeout of a call handed to the reader (3.2), where the component thread makes no transport call and the reader closes the transport when the call returns.
- The control trace is emptied at each capture start request. No control exchange is made between `START` and the stop request.

### 3.8 Stream reader

- Parked until `START`, except for the `open()` and `streamRecover()` calls it makes for the component thread during a capture start (3.2). Then it reads a leader with a 100 ms wait, and checks the stop flag after each wait.
- After a leader it takes the armed buffer, waiting up to 50 ms. With a buffer it reads the payload straight into the buffer's `Pixels` record: `Fw::DpContainer` has no call that reserves an array record, so the component writes the `Pixels` record header itself, the reader's buffer starts after it, and `setDataSize` closes the record, in the standard container format; without one it reads the payload into a 1 MiB scratch area and counts a drop.
- It reads the trailer, reads the system time, and checks the frame: leader geometry and pixel format, trailer block ID, status and valid payload size against the read-back values.
- A gap in the block IDs adds the missing count to `CameraFramesMissed`.
- Payload and trailer reads wait 100 ms at a time and stop when the stop flag is set; 50 waits with no data end the reading with `streamFailed`, fault `STALLED`.
- Counters stop at their largest value. The image index cannot wrap inside a sequence: at 16 images per second it takes 8 years.
- A transfer that is not the leader or trailer expected, a transport error, or a disconnect ends the reading with `streamFailed`.

### 3.9 Camera identity

| Register | Expected |
|---|---|
| GenCP version | 0x00010000 |
| USB3 Vision version | 0x00010000 |
| Model name | `Blackfly S BFS-U3-244S8C` |
| Manifest entry 0 SHA-1 | `ad4370397be7c60b6c00af21b3baa24054daebf1` |
| Maximum command and acknowledgement length | at least 64 and at most 1024 bytes |

### 3.10 Resources

Budgets. Each is measured by component test `CM-3` (section 9) and reported; the system's memory and processor limits are measured by the system plan.

| Resource | Amount per slot | Basis |
|---|---|---|
| Image buffers | two, one armed and one in storage, each at most `maxPayloadBytes` plus the container and record headers; owned by the product store | zero-copy: the payload is read into the product buffer |
| Component memory, USB3 slot | 1 064 960 bytes: scratch area 1 MiB, control trace 1024 entries of 16 bytes; plus two task stacks of the deployment's size | scratch: payload of a dropped frame is read and thrown away |
| Component memory, socket slot | 2 114 560 bytes: as the USB3 slot, plus holding areas of 1 MiB and 1024 bytes | a record read by the other thread |
| Kernel USB memory, USB3 slot | 8 MiB | `USB_QUEUED_TRANSFERS` transfers of 1 MiB |
| Control trace | 1024 entries | a capture start makes under 300 exchanges (72 flag reads, up to 72 writes, 74 read-backs, about 20 others) |
| Register table | constant data, shared by all slots; size measured at build | 142 features and their enumeration entries |
| Message queue | at least 32 messages at a 100 ms tick (3.5, 3.12) | ticks that arrive while the thread is busy, and the messages of 3.12; ticks and pings are dropped when full |
| Tasks | 2: component, stream reader | — |
| Capture start time | at most `START_BUDGET_MS` (10 s) of waits; `AcquisitionStart` alone takes 163 to 225 ms | REQ-CamMgr-046 |
| Longest time the component thread is busy | 1350 ms in a start slice (250 ms slice, then one more write of at most 100 ms and one acknowledgement wait of at most 1000 ms), 1400 ms in a stop; an open of the transport is a slice of its own of at most `OPEN_WAIT_MAX_MS` (1000 ms), and the clear-halt of the `RESET` step is a slice of its own of at most `OPEN_WAIT_MAX_MS`: the slice before it ends after the step's second write and `streamReset()` (at most `STREAM_RESET_MAX_MS` more, 1450 ms in all). The sums are checked at compile time against `BUSY_MAX_MS`. Every term is a limit the component enforces, on both transports, so the 1500 ms of REQ-CamMgr-049 is a bound of the design; unit tests show it with a transport stand-in that does not return from the call, and CM-3 on a camera | health ping budget: at most two pings of a 1 s cycle are late |
| Open of a fitted camera | not measured: the open reads the serial string of each `1e10:4000` device until it finds its own and makes three claims, against `OPEN_WAIT_MAX_MS` of 1000 ms. CM-3 records the open of the fitted camera with every bench camera on the bus and passes under 500 ms; twelve opens at one capture start are shown by system test L2-1, not by CM-3 | a slot whose open takes longer is faulted with `TIMEOUT` at every start |
| Tick load at 100 ms | per tick and slot at most 6 channel writes (`ImagesStored`, `ImagesDropped`, `ImagesDiscarded`, `CameraFramesMissed`, `State`, `Sequence`; the others change at a capture start only): at most 60 channel writes per second per slot and 720 for twelve slots, against 6 and 60 at the earlier 1 s tick and ten slots. An estimate from the channel list, not a measurement; CM-3 records the processor time of a slot ticked at 100 ms and the system plan measures twelve | writes of changed channels only |
| Processor | no copy of pixel data in the component; the product checksum is computed by the product writer | — |

Measured in development on the development computer (x86-64, unit-test build with sanitizers, scripted camera; not a measurement on the flight computer):

| Figure | Value | How |
|---|---|---|
| Static memory of one instance, default configuration | 1 079 192 bytes (`sizeof(CameraManager)`): scratch area 1 048 576, control trace and acknowledgement areas 18 456, both transport objects 2 200, the rest state and the framework base | disabled test `Measure` |
| Added at `configure`, socket slot only | 1 048 576 bytes, one allocation | code inspection |
| Register table, shared by all slots | 57 296 bytes of constant data | `size RegisterTableData.cpp.o` |
| Twelve slots | 13.0 MB of component memory (12 times 1 079 192 bytes), plus 1 048 576 bytes per socket slot, 8 MiB of kernel USB memory per USB3 slot and the store's image buffers; against the 4 GB limit | sum of the figures above; not measured with twelve instances |
| Capture start, camera answering at once | 16 to 20 ms for 206 control exchanges: the start time on a camera is the camera's answer time | disabled test `Measure` |
| Full-size image (24 472 000 bytes), queued transfers to product sent | 47 ms mean of 10; this is the scripted transport's copy of the pixels into the product buffer, the only processor-heavy path. On USB3 the kernel does this copy. At 15 frames per second it would be 0.84 of one processor on the development computer | disabled test `Measure` |

The figures on a camera and the flight computer come from `CM-3`.

### 3.11 Slot without a camera

A deployment may hold an instance for a slot that has no camera: an unfitted USB3 slot, or a socket slot whose far end is not running. The deployment configures such an instance like any other, with the device string the slot would have. No behaviour is special to it:

| Moment | Behaviour | Traces to |
|---|---|---|
| `configure` and startup | no call to the camera or the transport; the slot is `IDLE`; no event | REQ-CamMgr-038, REQ-CamMgr-050 |
| Capture start request | the `OPEN` step fails: `CameraOpenFailed` (`WARNING_HI`), slot `FAULTED`, no product | REQ-CamMgr-010, REQ-CamMgr-020, REQ-CamMgr-055 |
| Next capture start request | the open is tried again, so a camera fitted since then captures | REQ-CamMgr-021 |
| Capture stop request, ticks, pings, `DUMP_CONTROL_TRACE` | as for any slot that is not capturing | REQ-CamMgr-015 |

The component thread waits for a failed open at most 1 s on a socket slot (connect and HELLO wait) and at most `OPEN_WAIT_MAX_MS` (1000 ms) on a USB3 slot, where the call lists the devices and reads the serial string of each `1e10:4000` device in the reader task (3.2); a list that takes longer faults the slot with status `TIMEOUT`, and CM-3 measures the time with no camera of that serial on the bus. Each instance has its own threads and transport, so a failed open delays no other slot.

The component has no parameter or command that marks a slot unfitted: the enabled-slot set of the coordinator decides which slots are asked to capture. An enabled slot without a camera raises one `CameraOpenFailed` per capture start.

### 3.12 Tick period

`schedIn` does four things, and only the first counts ticks:

| Use of the tick | Time kept when the period changes |
|---|---|
| Image timeout | the limit N is `IMAGE_TIMEOUT` divided by `tickPeriodMs`, rounded up, and the fault is raised by tick N + 1 after the last image or the `ARM` step. The first of these ticks comes within one period, so the fault comes more than N periods and at most N + 1 periods later: never before `IMAGE_TIMEOUT`, and at most two periods after it (one when `IMAGE_TIMEOUT` is a whole number of periods), at every period (REQ-CamMgr-018, REQ-CamMgr-052). A dropped tick (REQ-CamMgr-044) adds one period. With `IMAGE_TIMEOUT` 5000: 5.0 to 5.1 s at 100 ms, 5.0 to 6.0 s at 1000 ms; the earlier revision raised the fault at tick N, 4.0 to 5.0 s at 1000 ms |
| Buffer request after a refusal | repeated at the next tick: after at most one period (REQ-CamMgr-029) |
| `startStep` message lost to a full queue | sent again at the next tick: after at most one period |
| Telemetry, drop report | written at each tick when changed |

The steps of a capture start and of a capture stop are not counted in ticks, and no step waits for a tick (REQ-CamMgr-054): their waits are transport waits and clock time in milliseconds (`START_BUDGET_MS`, `START_SLICE_MS`, `ACK_WAIT_MAX_MS`, `OPEN_WAIT_MAX_MS`, `STOP_MAX_MS`, the wait of REQ-CamMgr-045), so they do not change with the tick period. `ACK_TIMEOUT` is not counted in ticks either.

At a period of 100 ms the component thread can be busy for longer than a period: up to 1350 ms in a start slice and 1400 ms in a stop, and never more than 1500 ms, each term being a wait the component limits (3.10, REQ-CamMgr-049). Ticks arrive meanwhile and wait in the queue; `drop` reserves no place, so a tick is dropped only when the whole queue is full. The queue must keep room for the messages whose port asserts when the queue is full:

| Message that can wait while the thread is busy for 1500 ms | Count at 100 ms |
|---|---|
| Ticks that arrive in 1500 ms | 16 |
| Pings that arrive in 1500 ms | 2 |
| `startStep`, `frameReceived`, `streamFailed`, `framesDropped`, one command | 5 |
| Capture requests (`captureIn`, asserts when full) | 4 |
| Buffer answer (`productRecvIn`, asserts when full; one request is unanswered at a time) | 1 |
| Spare | 4 |
| Total | 32 |

The count of four capture requests is a limit on the caller: the coordinator must send one slot at most four capture requests in any 1500 ms. Its design sends one start per sequence and one stop per stop command; the limit is interface ruling R-22 of the project, which also has the coordinator send no further stop to a slot whose stop is unanswered; `captureIn` is unchanged. The queue size of 32 is set by the project in the topology (R-21). With the queue at 32 the ticks and pings alone cannot fill it within 1500 ms, so a capture request or buffer answer always finds room (REQ-CamMgr-053). The thread is busy for longer than a period only in a capture start and in a stop. The ticks that waited during a start are handled before the `ARM` step and are not counted (3.7); a stop ends the capture. While capturing and armed each handler is short, so a tick is handled within its period and the count follows the clock.

`ImagesDroppedNoBuffer` is raised at most once per tick and throttled at 10, so at 100 ms the throttle is reached after 1 s of continuous drops; the `ImagesDropped` channel carries the count.

## 4. Data Product Format

| Record / Container | Kind | ID | Type | Count |
|---|---|---|---|---|
| `Image` | container | 0 | records `Info` and `Pixels` | 1 per image |
| `Info` | record | 0 | `Blackfly.ImageInfo` | 1 |
| `Pixels` | record | 1 | `U8` array | payload size |

The product time tag is the capture time. The container priority is 10.

Image metadata (`Blackfly.ImageInfo`):

| Field | Type | Value |
|---|---|---|
| `slot` | `U8` | slot of the component, 0 to 11 |
| `sequence` | `U32` | sequence number of the capture start request |
| `imageIndex` | `U32` | index within the sequence, from 0 |
| `captureTime` | `Fw.TimeValue` | system time when the trailer arrived |
| `width`, `height` | `U32` | image size in pixels, from the leader |
| `offsetX`, `offsetY` | `U32` | image offset on the sensor, from the leader |
| `pixelFormat` | `Blackfly.PixelFormat` | pixel format read back at capture start |
| `pixelFormatCode` | `U32` | pixel format code of the leader |
| `blockId` | `U64` | camera block ID |
| `cameraTimestamp` | `U64` | camera timestamp, nanoseconds |

`Pixels` holds the payload bytes as received, in the camera's pixel format.

## 5. Commands, Parameters, Telemetry and Events

### 5.1 Commands

| Command | Arguments | Does |
|---|---|---|
| `DUMP_CONTROL_TRACE` | none | writes the control trace to a file |

### 5.2 Parameters

A parameter with no default is not written to the camera until it is set; the camera keeps its own value. Ranges are the camera's: it refuses a value outside its current limits.

| Parameter | Camera feature | Type | Unit | Default | Read-back channel |
|---|---|---|---|---|---|
| `THROUGHPUT_LIMIT` | `DeviceLinkThroughputLimit` | `U32` | bytes/s | 500000000 | `DeviceLinkThroughputLimit` |
| `BANDWIDTH_RESERVE` | `DeviceLinkBandwidthReserve` | `F64` | percent | — | `DeviceLinkBandwidthReserve` |
| `INDICATOR_MODE` | `DeviceIndicatorMode` | `IndicatorMode` | — | — | `DeviceIndicatorMode` |
| `PIXEL_FORMAT` | `PixelFormat` | `PixelFormat` | — | BayerRG8 | `PixelFormat` |
| `ADC_BIT_DEPTH` | `AdcBitDepth` | `AdcBitDepth` | — | — | `AdcBitDepth` |
| `ISP_ENABLE` | `IspEnable` | `bool` | — | — | `IspEnable` |
| `BINNING_HORIZONTAL_MODE` | `BinningHorizontalMode` | `BinningMode` | — | — | `BinningHorizontalMode` |
| `BINNING_VERTICAL_MODE` | `BinningVerticalMode` | `BinningMode` | — | — | `BinningVerticalMode` |
| `BINNING_HORIZONTAL` | `BinningHorizontal` | `U32` | — | — | `BinningHorizontal` |
| `BINNING_VERTICAL` | `BinningVertical` | `U32` | — | — | `BinningVertical` |
| `DECIMATION_HORIZONTAL` | `DecimationHorizontal` | `U32` | — | — | `DecimationHorizontal` |
| `DECIMATION_VERTICAL` | `DecimationVertical` | `U32` | — | — | `DecimationVertical` |
| `WIDTH` | `Width` | `U32` | pixels | — | `Width` |
| `HEIGHT` | `Height` | `U32` | pixels | — | `Height` |
| `OFFSET_X` | `OffsetX` | `U32` | pixels | — | `OffsetX` |
| `OFFSET_Y` | `OffsetY` | `U32` | pixels | — | `OffsetY` |
| `REVERSE_X` | `ReverseX` | `bool` | — | — | `ReverseX` |
| `REVERSE_Y` | `ReverseY` | `bool` | — | — | `ReverseY` |
| `TEST_PATTERN` | `TestPattern` | `TestPattern` | — | — | `TestPattern` |
| `EXPOSURE_MODE` | `ExposureMode` | `ExposureMode` | — | — | `ExposureMode` |
| `SHUTTER_MODE` | `SensorShutterMode` | `ShutterMode` | — | — | `SensorShutterMode` |
| `EXPOSURE_AUTO` | `ExposureAuto` | `AutoMode` | — | Off | `ExposureAuto` |
| `EXPOSURE_TIME` | `ExposureTime` | `F64` | us | 1000.0 | `ExposureTime` |
| `TRIGGER_MODE` | `TriggerMode` | `TriggerMode` | — | — | `TriggerMode` |
| `TRIGGER_SOURCE` | `TriggerSource` | `TriggerSource` | — | — | `TriggerSource` |
| `TRIGGER_ACTIVATION` | `TriggerActivation` | `TriggerActivation` | — | — | `TriggerActivation` |
| `TRIGGER_OVERLAP` | `TriggerOverlap` | `TriggerOverlap` | — | — | `TriggerOverlap` |
| `TRIGGER_DELAY` | `TriggerDelay` | `F64` | us | — | `TriggerDelay` |
| `GAIN_AUTO` | `GainAuto` | `AutoMode` | — | Off | `GainAuto` |
| `GAIN` | `Gain` | `F64` | dB | 0.0 | `Gain` |
| `BLACK_LEVEL` | `BlackLevel` | `F64` | percent | — | `BlackLevel` |
| `BLACK_LEVEL_CLAMPING_ENABLE` | `BlackLevelClampingEnable` | `bool` | — | — | `BlackLevelClampingEnable` |
| `GAMMA_ENABLE` | `GammaEnable` | `bool` | — | — | `GammaEnable` |
| `GAMMA` | `Gamma` | `F64` | — | — | `Gamma` |
| `BALANCE_WHITE_AUTO` | `BalanceWhiteAuto` | `AutoMode` | — | — | `BalanceWhiteAuto` |
| `BALANCE_RATIO_RED` | `BalanceRatio[Red]` | `F64` | — | — | `BalanceRatioRed` |
| `BALANCE_RATIO_BLUE` | `BalanceRatio[Blue]` | `F64` | — | — | `BalanceRatioBlue` |
| `AUTO_EXPOSURE_TARGET_GREY_VALUE_AUTO` | `AutoExposureTargetGreyValueAuto` | `TargetGreyValueAuto` | — | — | `AutoExposureTargetGreyValueAuto` |
| `AUTO_EXPOSURE_TARGET_GREY_VALUE` | `AutoExposureTargetGreyValue` | `F64` | percent | — | `AutoExposureTargetGreyValue` |
| `AUTO_EXPOSURE_LIGHTING_MODE` | `AutoExposureLightingMode` | `LightingMode` | — | — | `AutoExposureLightingMode` |
| `AUTO_EXPOSURE_METERING_MODE` | `AutoExposureMeteringMode` | `MeteringMode` | — | — | `AutoExposureMeteringMode` |
| `AUTO_EXPOSURE_EXPOSURE_TIME_LOWER_LIMIT` | `AutoExposureExposureTimeLowerLimit` | `F64` | us | — | `AutoExposureExposureTimeLowerLimit` |
| `AUTO_EXPOSURE_EXPOSURE_TIME_UPPER_LIMIT` | `AutoExposureExposureTimeUpperLimit` | `F64` | us | — | `AutoExposureExposureTimeUpperLimit` |
| `AUTO_EXPOSURE_GAIN_LOWER_LIMIT` | `AutoExposureGainLowerLimit` | `F64` | dB | — | `AutoExposureGainLowerLimit` |
| `AUTO_EXPOSURE_GAIN_UPPER_LIMIT` | `AutoExposureGainUpperLimit` | `F64` | dB | — | `AutoExposureGainUpperLimit` |
| `AUTO_EXPOSURE_GREY_VALUE_LOWER_LIMIT` | `AutoExposureGreyValueLowerLimit` | `F64` | percent | — | `AutoExposureGreyValueLowerLimit` |
| `AUTO_EXPOSURE_GREY_VALUE_UPPER_LIMIT` | `AutoExposureGreyValueUpperLimit` | `F64` | percent | — | `AutoExposureGreyValueUpperLimit` |
| `AUTO_EXPOSURE_EV_COMPENSATION` | `AutoExposureEVCompensation` | `F64` | — | — | `AutoExposureEVCompensation` |
| `AUTO_EXPOSURE_CONTROL_LOOP_DAMPING` | `AutoExposureControlLoopDamping` | `F64` | — | — | `AutoExposureControlLoopDamping` |
| `AUTO_EXPOSURE_CONTROL_PRIORITY` | `AutoExposureControlPriority` | `ControlPriority` | — | — | `AutoExposureControlPriority` |
| `AAS_ROI_ENABLE` | `AasRoiEnable[Ae]` | `bool` | — | — | `AasRoiEnable` |
| `AAS_ROI_OFFSET_X` | `AasRoiOffsetX[Ae]` | `U32` | pixels | — | `AasRoiOffsetX` |
| `AAS_ROI_OFFSET_Y` | `AasRoiOffsetY[Ae]` | `U32` | pixels | — | `AasRoiOffsetY` |
| `AAS_ROI_WIDTH` | `AasRoiWidth[Ae]` | `U32` | pixels | — | `AasRoiWidth` |
| `AAS_ROI_HEIGHT` | `AasRoiHeight[Ae]` | `U32` | pixels | — | `AasRoiHeight` |
| `BALANCE_WHITE_AUTO_PROFILE` | `BalanceWhiteAutoProfile` | `WhiteBalanceProfile` | — | — | `BalanceWhiteAutoProfile` |
| `BALANCE_WHITE_AUTO_DAMPING` | `BalanceWhiteAutoDamping` | `F64` | — | — | `BalanceWhiteAutoDamping` |
| `BALANCE_WHITE_AUTO_LOWER_LIMIT` | `BalanceWhiteAutoLowerLimit` | `F64` | — | — | `BalanceWhiteAutoLowerLimit` |
| `BALANCE_WHITE_AUTO_UPPER_LIMIT` | `BalanceWhiteAutoUpperLimit` | `F64` | — | — | `BalanceWhiteAutoUpperLimit` |
| `EXPOSURE_ACTIVE_MODE` | `ExposureActiveMode` | `ExposureActiveMode` | — | — | `ExposureActiveMode` |
| `COLOR_TRANSFORMATION_ENABLE` | `ColorTransformationEnable` | `bool` | — | — | `ColorTransformationEnable` |
| `RGB_TRANSFORM_LIGHT_SOURCE` | `RgbTransformLightSource` | `LightSource` | — | — | `RgbTransformLightSource` |
| `SATURATION_ENABLE` | `SaturationEnable` | `bool` | — | — | `SaturationEnable` |
| `SATURATION` | `Saturation` | `F64` | — | — | `Saturation` |
| `SHARPENING_ENABLE` | `SharpeningEnable` | `bool` | — | — | `SharpeningEnable` |
| `SHARPENING_AUTO` | `SharpeningAuto` | `bool` | — | — | `SharpeningAuto` |
| `SHARPENING` | `Sharpening` | `F64` | — | — | `Sharpening` |
| `SHARPENING_THRESHOLD` | `SharpeningThreshold` | `F64` | — | — | `SharpeningThreshold` |
| `DEFECT_CORRECT_STATIC_ENABLE` | `DefectCorrectStaticEnable` | `bool` | — | — | `DefectCorrectStaticEnable` |
| `DEFECT_CORRECTION_MODE` | `DefectCorrectionMode` | `DefectCorrectionMode` | — | — | `DefectCorrectionMode` |
| `FRAME_RATE_ENABLE` | `AcquisitionFrameRateEnable` | `bool` | — | true | `AcquisitionFrameRateEnable` |
| `FRAME_RATE` | `AcquisitionFrameRate` | `F64` | Hz | 1.0 | `AcquisitionFrameRate` |
| `ACK_TIMEOUT` | none: longest wait for the acknowledgement of one control command | `U32` | ms | 1000 | |
| `IMAGE_TIMEOUT` | none: longest time without an image while capturing | `U32` | ms | 5000 | |

Types, units and enumeration entries are those of the register table generated from the device description. An `ACK_TIMEOUT` above 1000 ms acts as 1000 ms (REQ-CamMgr-045). `IMAGE_TIMEOUT` must exceed the frame period plus the exposure time, or a healthy slot faults.

### 5.3 Telemetry

| Channel | Type | Meaning |
|---|---|---|
| `State` | `Blackfly.SlotState` | slot state |
| `SlotBackend` | `Blackfly.Backend` | transport chosen at startup |
| `Sequence` | `U32` | sequence number, current or last |
| `ImagesStored` | `U32` | products handed to storage in the current or last sequence |
| `ImagesDropped` | `U32` | images dropped for lack of a buffer, since startup |
| `ImagesDiscarded` | `U32` | images discarded by a check, since startup |
| `CameraFramesMissed` | `U32` | frames missing from the block ID sequence, since startup |
| `ParametersLocked` | `U32` | parameters skipped at the last capture start |
| `PayloadSize` | `U32` | bytes per image, read back at the last capture start |
| `ResultingFrameRate` | `F64` | camera's `AcquisitionResultingFrameRate`, Hz |
| `CameraSerial` | `U32` | serial number of the camera opened |
| `ControlTraceEntries` | `U32` | exchanges in the control trace |

Each Parameters table feature also has a read-back channel of the parameter's type, named in that table and written after each capture start.

All channels are written on change.

### 5.4 Events

| Event | Severity | Raised when |
|---|---|---|
| `CaptureStarted` | `ACTIVITY_HI` | capture start succeeded |
| `CaptureStopped` | `ACTIVITY_HI` | capture stop succeeded |
| `CaptureStartIgnored` | `WARNING_LO` | start request while capturing |
| `CaptureStopIgnored` | `ACTIVITY_LO` | stop request while not capturing |
| `CameraOpenFailed` | `WARNING_HI` | the transport could not be opened |
| `CameraIdentityMismatch` | `WARNING_HI` | an identity register differs |
| `ControlFailed` | `WARNING_HI` | a control exchange of a capture start step failed |
| `ParameterRefused` | `WARNING_HI` | a parameter write was not acknowledged with success |
| `ParameterLocked` | `WARNING_LO` | a parameter was skipped |
| `CaptureStartNotAcknowledged` | `WARNING_HI` | `AcquisitionStart` failed or timed out |
| `ImageTimeout` | `WARNING_HI` | no image for `IMAGE_TIMEOUT` |
| `CameraDisconnected` | `WARNING_HI` | the transport reported a disconnect while capturing |
| `StreamFailed` | `WARNING_HI` | stream error or out-of-step transfer |
| `CaptureStopFailed` | `WARNING_HI` | `AcquisitionStop` failed or timed out, or the reader did not park |
| `ImageDiscarded` | `WARNING_LO`, throttle 10 | an image failed a check |
| `ImagesDroppedNoBuffer` | `WARNING_LO`, throttle 10 | images arrived with no buffer |
| `ReadBackUnknown` | `WARNING_LO` | a read-back value has no table entry |
| `ControlTraceDumped` | `ACTIVITY_HI` | trace file written |
| `ControlTraceDumpFailed` | `WARNING_HI` | trace file not written |
| `PayloadTooLarge` | `WARNING_HI` | the read-back payload size exceeds the largest image configured |
| `CaptureStartAbandoned` | `ACTIVITY_HI` | a stop request ended a running capture start |

The throttles are cleared at each capture start.

## 6. Example Uses

```mermaid
sequenceDiagram
    participant CC as Coordinator
    participant CM as CameraManager
    participant CAM as Camera
    participant IS as Product store
    participant IC as Catalog
    CC->>CM: captureIn(start, sequence)
    CM->>CAM: reset, fixed features, parameters
    CAM-->>CM: acknowledgements
    CM->>CAM: read back
    CAM-->>CM: values
    CM->>CAM: stream registers, AcquisitionStart
    CAM-->>CM: pending, success
    CM->>CC: statusOut(CAPTURING)
    CM->>IS: productRequestOut
    IS-->>CM: productRecvIn(buffer)
    loop each image
        CAM-->>CM: leader, payload, trailer
        CM->>IC: imageStoredOut(slot, sequence, index, time)
        CM->>IS: productSendOut(Image)
        CM->>IS: productRequestOut
        IS-->>CM: productRecvIn(buffer)
    end
    CC->>CM: captureIn(stop)
    CM->>CAM: AcquisitionStop
    CAM-->>CM: success
    CM->>IS: bufferReturnOut(unused buffer)
    CM->>CC: statusOut(IDLE)
```

## 7. Idiosyncrasies

| Documented | Observed on the camera |
|---|---|
| Out-of-range value | refused with 0x8002, never clamped |
| Accepted value | may read back rounded (`ExposureTime` 1000 gives 997) |
| `AcquisitionStart` | one or two pending acknowledgements, success after 163 to 225 ms |
| Bootstrap registers | a read spanning an unimplemented register fails, so fields are read one at a time |
| Acknowledgement of 1024 bytes | no zero-length packet follows, so the read buffer is exactly 1024 bytes |
| Geometry, pixel format, test pattern, ISP, ADC depth while acquiring | refused with 0x8006 |
| Feature controlled by an automatic mode | flag register reports it locked (`ExposureTime` with `ExposureAuto` Continuous) |
| Stream reset | ends the stream, so acquisition is stopped and started around it |
| Camera left acquiring by a killed process | keeps acquiring, so capture start stops it first |
| Power-up values | automatic exposure, gain and white balance Continuous; throughput limit found at 43000000 |

| Out-of-scope failure | Owner |
|---|---|
| Failed product write | the catalog (write confirmation) and the product writer |
| Capture start with no slot enabled, enable set | the coordinator |
| Parameter value outside its type | `Svc.CmdDispatcher`, `Svc.PrmDb` (command deserialization) |
| `ACK_TIMEOUT` or `IMAGE_TIMEOUT` of zero | cannot be invalid: every `U32` value is a timeout, and zero faults the slot at the first wait (REQ-CamMgr-017, REQ-CamMgr-018) |
| Parameter file missing | `Svc.PrmDb`: defaults apply |
| Component thread not answering | `Svc.Health` ping |
| USB bus shared by several cameras over its capacity | operations |
| Full queue on a capture request or buffer answer | F Prime queue overflow assertion; the deployment gives the queue the size of 3.5 (32 messages at a 100 ms tick), which the messages of 3.12 cannot fill in the 1500 ms the thread can be busy |
| `tickPeriodMs` that differs from the period of the rate group | the deployment, which takes both from one constant (3.5); the image timeout is scaled by the error and L5-2 fails |
| Startup configuration value out of range (slot above `MAX_SLOT`, tick period or largest image of zero, queue too small) | the deployment; `configure` asserts |
| More than four capture requests to one slot in 1500 ms | the coordinator (3.12) |
| A `libusb` open or clear-halt that never returns | the slot stays faulted and every later start fails with `CameraOpenFailed` `TIMEOUT` (3.2); at the teardown of the deployment `stopReader` waits at most `STOP_MAX_MS` by the clock for the call to end, then joins the reader; a reader whose call has not ended is not joined, and the destructor then leaves the socket holding area allocated (the reader may still use it). The component object must then not be destroyed before the process ends: its lock, semaphore and transport are still the reader's. The system's shutdown command does not reach `stopReader`: the process runs on (next row) |
| The system's shutdown command (REQ-LDC-096) | SystemManager and the coordinator: CameraManager is not one of the critical components and has no stop port of SystemManager. The coordinator ends capture with the capture stop request (REQ-CamMgr-043); the instance then is idle, keeps its threads, answers pings and executes its commands, and a later capture start request is the coordinator's to refuse |
| Camera switched off while the slot is idle (power off at a shutdown, with a real switch) | no event while idle, since an idle slot makes no exchange; the next capture start faults the slot (`ControlFailed` when the transport was open, `CameraOpenFailed` when not; REQ-CamMgr-010, REQ-CamMgr-020, REQ-CamMgr-040) and a later start tries again (REQ-CamMgr-021). The power ports are a stub in this system and CameraManager has no power input |
| Which slots have a camera | the deployment and the coordinator's enabled-slot set; a slot without one is faulted at each capture start (3.11) |
| `IMAGE_TIMEOUT` not above the frame period | operations; the slot faults per REQ-CamMgr-018 |
| Memory taken inside `libusb` calls | `libusb`; the component's own code takes none after `configure` |
| Camera feature value the camera refuses | reported and faults the slot; no range table is kept in flight software |

## 8. Unit-test list

Component tests run the component against a scripted transport that implements `CameraTransport`.
Transport tests run `SocketTransport` against a scripted socket peer in the test, and `UsbTransport` against a scripted `UsbCalls` table.
The scripted transport releases one transfer per test step, so the stream reader's progress is set by the test.


Component tests (hand-maintained, outside the derived table):

| Test | Description | Requirements |
|---|---|---|
| StartupIdle | After startup the state is idle and the transport saw no call. | REQ-CamMgr-038 |
| BackendChannel | The backend channel shows the transport configured, for both transports. | REQ-CamMgr-001 |
| StartCaptures | A start request runs the eight steps in table order over several `startStep` messages, ends with the `AcquisitionStart` write and reports capturing. | REQ-CamMgr-012, REQ-CamMgr-016 |
| StartStopsRunningCamera | The first writes after the identity reads are `AcquisitionStop` and the stream enable clear, before any parameter. | REQ-CamMgr-039 |
| StartChannels | After a start, `Sequence`, `CameraSerial`, `PayloadSize` and `ResultingFrameRate` equal the request and the scripted registers. | REQ-CamMgr-008, REQ-CamMgr-016 |
| StartBudget | A camera answering each exchange after 900 ms ends the start with `ControlFailed` `TIMEOUT` once waits pass 10 s. | REQ-CamMgr-046 |
| StartSlices | With each exchange answered after 40 ms, one after 1000 ms, and the first 40 control writes taking 100 ms each, no `startStep` message uses more than 1350 ms (answer waits measured in the transport stand-in plus real time), and a ping sent during the start is answered before the start ends. | REQ-CamMgr-049 |
| StartStepResent | A `startStep` message refused by a full queue is sent again at the next tick and the start completes; the same for the `ARM` message: with no frame the slot then faults at tick N + 1 after the `ARM` step. | REQ-CamMgr-046, REQ-CamMgr-018 |
| StopDuringStart | A stop request during a start makes no further exchange, closes the transport, raises `CaptureStartAbandoned` and reports idle; with the stop sent at the beginning of a slice of 1350 ms, the idle report comes within 1500 ms of the request. | REQ-CamMgr-048 |
| AckWaitCapped | With `ACK_TIMEOUT` 5000 a silent camera ends the exchange after 1000 ms; with 400, after 400 ms. | REQ-CamMgr-045 |
| PayloadTooLarge | A read-back payload size one byte above the largest image faults the slot with `PayloadTooLarge`; an equal size captures. | REQ-CamMgr-047 |
| LimitPairOrder | A limit pair above the camera's current pair is written upper first, one below it lower first, and both starts succeed. | REQ-CamMgr-006 |
| TimeoutZero | With `ACK_TIMEOUT` zero the first exchange of a start faults the slot with its event; with `IMAGE_TIMEOUT` zero the first tick does. | REQ-CamMgr-017, REQ-CamMgr-018 |
| RequestIdWrap | The exchange after request ID 65535 uses 1 and its acknowledgement completes it. | REQ-CamMgr-036 |
| DropReportResent | A drop report refused by a full queue is counted in the next report. | REQ-CamMgr-028 |
| CommandQueueFull | `DUMP_CONTROL_TRACE` sent to a full queue is answered `BUSY`. | REQ-CamMgr-032 |
| FailedStartStoresNothing | After each kind of failed start no product was sent, a complete frame then left on the stream is not read, and for a failure before the `START` step the transport saw no `AcquisitionStart` write. | REQ-CamMgr-010 |
| ParametersWritten | Every parameter with a value is written once with its register value, others never. | REQ-CamMgr-005, REQ-CamMgr-006 |
| ParameterTableComplete | The dictionary's camera parameter names equal the list of the system's Table 1, written out in the test; a value set through each typed parameter is the value of its table row, and a value written back for a row is on its own typed channel and no other. | REQ-CamMgr-005 |
| Conversions | Each conversion kind gives the register values measured on the camera. | REQ-CamMgr-002, REQ-CamMgr-006 |
| GeometryOrder | Offsets are written to zero before width and height. | REQ-CamMgr-006 |
| ParameterDuringCapture | A parameter set while capturing is written only at the next start. | REQ-CamMgr-007 |
| ReadBackChannels | After a start, each of the 72 read-back channels equals the table's conversion (itself tested with literal values by `Conversions`) of the register the camera stand-in holds; the registers differ row by row. | REQ-CamMgr-008 |
| ReadBackUnavailable | A feature flagged unavailable is not read, its channel is not written, and the start succeeds. | REQ-CamMgr-008, REQ-CamMgr-011 |
| ReadBackUnknownValue | An enumeration value with no entry raises the warning and writes no channel. | REQ-CamMgr-008 |
| ParameterRefused | Each refusal status and a timeout on a parameter write fault the slot. | REQ-CamMgr-009, REQ-CamMgr-010 |
| ParameterLocked | Two locked features are not written, raise `ParameterLocked` twice and set `ParametersLocked` to 2. | REQ-CamMgr-011 |
| StopReportsIdle | A stop request writes AcquisitionStop, returns the unused buffer and reports idle. | REQ-CamMgr-013 |
| StartWhileCapturing | A second start request raises the warning and sends the camera nothing. | REQ-CamMgr-014 |
| StopWhileNotCapturing | A stop request when idle or faulted raises `CaptureStopIgnored`, sends no state report and no transport call. | REQ-CamMgr-015 |
| StateReports | Each state change is sent on the status port and the state channel. | REQ-CamMgr-016 |
| StartAckTimeout | Pending acknowledgements up to the timeout, or silence, fault the slot. | REQ-CamMgr-017 |
| StartRefused | A refused AcquisitionStart faults the slot. | REQ-CamMgr-017 |
| PendingAckInBudget | A success after pending acknowledgements inside the timeout starts capture. | REQ-CamMgr-002, REQ-CamMgr-017 |
| ImageTimeout | No frame for the timeout's ticks plus one faults the slot, one tick fewer does not. | REQ-CamMgr-018 |
| ImageTimeoutAtTickPeriods | With `IMAGE_TIMEOUT` 5000 the slot faults at tick 51 and not at tick 50 after the `ARM` step when configured with a 100 ms period, and at tick 6 and not at tick 5 with 1000 ms; with `IMAGE_TIMEOUT` 5050 at 100 ms, at tick 52 and not at tick 51; with 4294967295 at 100 ms, no fault at tick 100; a frame at tick 30 moves the fault to 51 ticks after it; `IMAGE_TIMEOUT` set to 1000 at tick 20 of a capture faults at that tick's successor and the event carries 1000; the event carries the parameter value in each case. | REQ-CamMgr-018, REQ-CamMgr-052 |
| TicksBeforeArmNotCounted | With `IMAGE_TIMEOUT` 1000 at a 100 ms period, 14 ticks queued while the last slice of a start is held are handled after the capturing report and raise no `ImageTimeout`; with no frame, the fault is raised by tick 11 sent after the `ARM` step and not by tick 10; a stop between the capturing report and the `ARM` step leaves the slot idle with `CaptureStopped`, not `CaptureStartAbandoned`, and later ticks raise nothing. | REQ-CamMgr-018, REQ-CamMgr-052 |
| StartIndependentOfTicks | A capture start with the camera answering each exchange after 40 ms makes the same exchanges and ends after the same sum of waits when 0, 1 and 20 ticks are sent between its `startStep` messages, at a 100 ms period and at a 1000 ms period. | REQ-CamMgr-054 |
| TickFloodWhileBusy | With a queue of 32 messages and a 100 ms period: 16 ticks, 2 pings, a start request, a stop request and a buffer answer sent while one `startStep` message is held for 1500 ms are all accepted without an assertion; the stop ends the start, the buffer is returned, and the ticks handled afterwards raise no `ImageTimeout`. A seventeenth to fortieth tick sent in the same hold is dropped without an assertion. | REQ-CamMgr-044, REQ-CamMgr-053 |
| OpenWaitBounded | With a transport stand-in whose `open()` does not return, on each backend: the `OPEN` step ends after `OPEN_WAIT_MAX_MS` with `CameraOpenFailed` status `TIMEOUT` and a faulted report; a ping, a stop request and 40 ticks sent after the wait are handled; a second start request, the call still not returned, raises `CameraOpenFailed` `TIMEOUT` at once and makes no transport call; when the call returns the reader closes the transport and parks, and a third start opens and captures, waiting for that open: with the stand-in holding the third `open()` for 200 ms, no exchange is made before it returns. The same for a `streamRecover()` that does not return, with `ControlFailed`: the component thread makes no transport call after the timeout, and the reader closes the transport when the call returns. `stopReader` with the call not returned comes back within `STOP_MAX_MS`. With the stand-in's `open()` returning as the wait ends (the stand-in semaphore of the test build calls the test back when `waitTimeout` returns, and the test releases the `open()` there, before the component thread takes the mutex; the test is run for both orders of the reader and the component thread at the mutex), the start either goes on with the open result or faults with the reader closing the transport; in both cases a following start, with the stand-in holding its `open()` for 200 ms, makes no exchange before that call returns. With a `streamRecover()` that does not return, the message that hands it over makes no control write and no `streamReset()` and takes between `OPEN_WAIT_MAX_MS` and `BUSY_MAX_MS`, the start ends with `ControlFailed` at `RESET`, status `TIMEOUT`, and the later starts behave as with the open. `stopReader` with the call not returned waits `STOP_MAX_MS` and leaves the reader unjoined; with the call returning during that wait it joins the reader. | REQ-CamMgr-049, REQ-CamMgr-055, REQ-CamMgr-021 |
| ConfigureAsserts | `configure` asserts with `tickPeriodMs` 0, with `maxPayloadBytes` 0, with a queue of 31 messages at 100 ms and with a queue of 18 at 1000 ms; it does not with 32 at 100 ms and 19 at 1000 ms. | REQ-CamMgr-052, REQ-CamMgr-053 |
| UnfittedSlotStartup | An instance configured for a socket path that does not exist, and one for a USB serial string no device carries, start idle: no transport call, no event, no state report, `State` idle; ticks, a ping, a stop request and `DUMP_CONTROL_TRACE` are answered as for an idle slot. | REQ-CamMgr-038, REQ-CamMgr-050 |
| UnfittedSlotStart | On each of the two instances of `UnfittedSlotStartup` a start request raises one `CameraOpenFailed` with its backend, reports faulted, sends no product and no buffer request; a second start request does the same; after the far end appears (socket) a third start captures; after the device is listed (USB call table) a third start opens it, raises no `CameraOpenFailed` and fails at its first exchange, which the call table does not answer, with one `ControlFailed`. | REQ-CamMgr-010, REQ-CamMgr-020, REQ-CamMgr-021 |
| CameraLostWhileIdle | After a capture and a stop, the transport stand-in reports disconnected on the next call; ticks raise no event and no report; a start request raises `ControlFailed`, reports faulted, sends no product and closes the transport; after the stand-in is restored a second start opens and captures. | REQ-CamMgr-010, REQ-CamMgr-021, REQ-CamMgr-040 |
| SlotRange | An instance configured with slot 11 reports slot 11 on `statusOut`, on `imageStoredOut` and in the `Info` record of its product, and names slot 11 in its trace file; an instance with slot 0 reports 0 in the same places; `configure` with slot 12 asserts. | REQ-CamMgr-051, REQ-CamMgr-024, REQ-CamMgr-030 |
| DisconnectDuringCapture | A disconnect reported by the stream faults the slot with its event. | REQ-CamMgr-019 |
| OpenFailure | A transport that does not open faults the slot. | REQ-CamMgr-020 |
| FaultedUntilStart | After a fault of each of five kinds (open, control, stream, disconnect, image timeout) the slot stays faulted, and a new start captures. | REQ-CamMgr-021 |
| IdentityMismatch | Each identity item that differs faults the slot and names the item. | REQ-CamMgr-004 |
| ManifestEntryReadWhole | The device description is checked by one read of the whole manifest entry, from its start. | REQ-CamMgr-004 |
| ImageProduct | Three frames of distinct bytes give three products, each byte-equal to its frame, and `ImagesStored` reads 3. Each container is read record by record: `Info`, then `Pixels` with its size, and nothing after. | REQ-CamMgr-022, REQ-CamMgr-023 |
| ImageMetadata | The metadata record holds every Image metadata field of the frame. | REQ-CamMgr-024 |
| CaptureTime | Capture time and product time tag equal the time at the trailer; the time is moved on before the frame message is dispatched. | REQ-CamMgr-025 |
| ImageIndex | Indexes run from zero by one across a discard, a drop and a new sequence. | REQ-CamMgr-026 |
| DiscardWrongSize | Each of the four discard reasons sends no product, adds one to `ImagesDiscarded` and names the reason in the event. | REQ-CamMgr-027 |
| DropNoBuffer | Two frames with no buffer armed send no product and add two to `ImagesDropped`; the next frame is stored. | REQ-CamMgr-028 |
| BufferRetry | A refused buffer request is repeated at the next tick while capture goes on. | REQ-CamMgr-029 |
| NoticeBeforeProduct | The notice precedes the product and carries its slot, sequence, index and time. | REQ-CamMgr-030 |
| ControlTraceRecords | Each exchange is recorded with command, address, status and length, from the start request. | REQ-CamMgr-031 |
| ControlTraceFull | Exchanges beyond the capacity are not recorded and the count stays at capacity. | REQ-CamMgr-031 |
| DumpControlTrace | The command writes one line per recorded exchange, equal to `ControlTraceEntries`, and raises `ControlTraceDumped`. | REQ-CamMgr-032 |
| DumpFailure | An unwritable trace directory fails the command with the warning. | REQ-CamMgr-033 |
| BlockIdGaps | Block IDs 1, 2, 6, 7 add three to `CameraFramesMissed`. | REQ-CamMgr-035 |
| MismatchedAck | An acknowledgement with another request ID, command or prefix, carrying a refusal status, is read and passed over: two more control reads than a plain start, and the exchange succeeds. | REQ-CamMgr-036 |
| TooManyAcks | More pending or ignored acknowledgements than the limits end the exchange. | REQ-CamMgr-036 |
| StaleFrame | A frame message of the previous sequence sends no product and leaves the index at zero. | REQ-CamMgr-026 |
| StreamStalled | A leader followed by 50 empty waits, and a leader and payload followed by 50 empty waits for the trailer, each fault the slot with `StreamFailed` `STALLED`. | REQ-CamMgr-019 |
| StreamOutOfStep | A transfer that is not the expected leader or trailer faults the slot. | REQ-CamMgr-037 |
| ControlFailureSteps | A failed exchange in each start step faults the slot and names the step. | REQ-CamMgr-040 |
| StopNotAcknowledged | A stop with no success acknowledgement faults the slot. | REQ-CamMgr-041 |
| LateBufferReturned | A buffer arriving when not capturing, or smaller than the payload size, is returned on `bufferReturnOut`. | REQ-CamMgr-013 |
| ThrottleCleared | Throttled events are raised again after a new capture start. | REQ-CamMgr-027, REQ-CamMgr-028 |
| QueueOverflow | Ticks and pings beyond the queue size are dropped and capture goes on. | REQ-CamMgr-044 |
| StopBounded | A stop with a silent camera reports faulted after one acknowledgement wait of 1000 ms, with `ACK_TIMEOUT` at 5000. The worst case in one stop (control write taking 100 ms, no acknowledgement, stream reset taking 100 ms, reader that does not park) reports faulted within 1500 ms; the design limit is 1400 ms. | REQ-CamMgr-041, REQ-CamMgr-043 |
| NonZeroBaseId | Command and parameter updates work with a non-zero base ID. | REQ-CamMgr-005 |
| Ping | A ping with key 0x1234 is answered with key 0x1234. | none: interface element |
| CounterLimit | A counter at 4294967295 stays there after one more count. | REQ-CamMgr-028 |
| GenCpFraming | Command bytes equal those of the camera traces, and trace acknowledgements parse. | REQ-CamMgr-002 |
| StreamFraming | Leader and trailer bytes of the camera traces parse to their recorded fields. | REQ-CamMgr-002 |
| StreamRegisters | Transfer size, count and final sizes are right for five payload sizes. | REQ-CamMgr-002 |
| RegisterTableAddresses | The compiled addresses of the 85 features that the camera register snapshot of the pathfinder (`truth/`) holds equal the snapshot, which the generator does not read. The other 57 features are named in the test; their addresses are checked on the camera by component test CM-1. | REQ-CamMgr-003 |
| SocketRecords | Each transport call sends or reads one record with the protocol's header. | REQ-CamMgr-001, REQ-CamMgr-002 |
| SocketBadRecord | A bad header or a record cut short gives an error status. | REQ-CamMgr-001 |
| SocketInterleaved | An acknowledgement between two stream records reaches the control read, and both records reach the stream read in order. | REQ-CamMgr-001 |
| SocketStopDiscards | With the stop flag set, stream records ahead of an acknowledgement are discarded and the acknowledgement is read in time. | REQ-CamMgr-013 |
| SocketNoHello | A peer that sends no HELLO record within 1 s fails the open. | REQ-CamMgr-020 |
| SocketDisconnect | A peer that closes gives the disconnected status on the next call. | REQ-CamMgr-019 |
| SocketCapture | The component captures three frames through the socket transport from a scripted peer. | REQ-CamMgr-001, REQ-CamMgr-022 |
| SocketHoldingFull | A control read with the stream holding area full waits no longer than its limit and loses no record. | REQ-CamMgr-001 |
| UsbOpen | The device is found by serial string and interfaces 0 to 2 are claimed; a device not found and a refused claim give the error status. | REQ-CamMgr-001, REQ-CamMgr-020 |
| UsbControl | Control writes go to bulk OUT 0x02 and reads to bulk IN 0x82 with the scripted bytes; a `libusb` timeout, error and no-device give timeout, error and disconnected; an answer that takes 30 ms reports a wait of at least 29 ms. | REQ-CamMgr-001, REQ-CamMgr-019 |
| UsbPayload | Payload transfers fill consecutive parts of the buffer with at most 8 queued; a short or failed transfer gives its status; a transfer that ends with data while the wait runs out is counted. | REQ-CamMgr-001, REQ-CamMgr-023 |
| UsbStreamReset | `streamReset()` ends the stream read in progress, which cancels the queued transfers and returns timeout, and clears no halt; `streamRecover()` clears the halt on 0x81. | REQ-CamMgr-001, REQ-CamMgr-013 |
| RandomCapture | Under random requests, frames, ticks and faults (500 steps from a fixed seed, 500 from a time seed, both printed with a failure; half of the steps are ticks): the state follows the diagram of 3.4, including the image timeout, which the fixed seed reaches, as it reaches a tick at the limit that does not fault; the index equals the products sent in the sequence; at most one buffer is armed and one requested; every buffer received is sent or returned. | REQ-CamMgr-012, REQ-CamMgr-016, REQ-CamMgr-021, REQ-CamMgr-026 |
| CheckerFixtures | The checkers of CM-1 and CM-2 (`cm_check.py`) pass their good fixture and fail each bad one: 12 known answers. Needs `python3` on the test machine. | none (test equipment) |
| SocketConnectBounded | An open to a far end that listens and accepts no connection fails after `SOCKET_HELLO_WAIT_MS` (1000 ms), not later than 400 ms after it; a RESET record that cannot be sent is reported. | REQ-CamMgr-046 |
| StartAbandonedReaderBusy | A start stopped while the reader of an earlier capture has not parked does not close the transport; the next start closes it, opens it and captures. | REQ-CamMgr-048 |
| GeometryNotRead | A start in which the width cannot be read back fails with `ControlFailed` at the width address, and `AcquisitionStart` is not written. | REQ-CamMgr-010 |
| DropsHoldTimeout | While frames arrive and are dropped for lack of a buffer the image timeout is not raised; it is raised after the frames end. | REQ-CamMgr-018 |

Coverage target: 95 percent of lines of the component, the layers, `SocketTransport` and `UsbTransport`. Not counted in the figure: `UsbCallsLibusb.cpp` (188 lines, the component's own calls into `libusb`; 0 percent unit coverage) and `RegisterTableData.cpp` (generated constant data). `CameraManagerParams.cpp` is generated and counted; `docs/coverage/lines.txt` gives the figure with and without it. No unit test runs the component with the USB3 back end selected; `UsbTransport` is tested by itself over a scripted call table. `UsbCallsLibusb.cpp` and the `libusb` library are covered on a camera by `CM-1` and the system tests (target there: 75 percent of `UsbTransport` lines). REQ-CamMgr-003 is also inspected: the table is regenerated from the device description and compared. REQ-CamMgr-042 is inspected: no allocation call is reachable after `configure`. REQ-CamMgr-043: the unit test shows the sum of the scripted waits; real time is shown by L2-1 and L2-19, whose bound is the system's 2 s. The component tests are run at a tick period of 100 ms unless the test names another; `ImageTimeoutAtTickPeriods` runs both periods. REQ-CamMgr-051 is shown by `SlotRange` and, for slots 10 and 11 in the deployment, by L2-1.

## 9. Tests

`CM` tests are component tests run in development, on one slot with a camera and one socket slot. Their code and commands are in `test/component/README.md`; they need a camera and are run where the cameras are. `L` tests are system tests of the deployment's plan, run by the project campaign.

| Test | Description | Requirements |
|---|---|---|
| CM-1 | Control traces of a USB3 slot and a socket slot agree in command, address, status and length, and the captured USB bytes of the USB3 slot parse as GenCP 1.0 and USB3 Vision 1.0. | REQ-CamMgr-001, REQ-CamMgr-002, REQ-CamMgr-032 |
| CM-2 | Each socket slot's stored image equals the image sent to it. | REQ-CamMgr-001, REQ-CamMgr-023 |
| CM-3 | Start time, resident memory per slot and processor time per image are recorded for a USB3 slot at 15 frames per second and a socket slot at 1 frame per second, with `schedIn` driven every 100 ms. Passes when, on a USB3 slot whose serial string no device carries and with every other bench camera on the bus, each of 20 capture start requests is answered with `CameraOpenFailed` and a faulted report within 1500 ms and a ping sent with each is answered within 1500 ms; and when, in each of 20 starts of the fitted camera with every bench camera on the bus, the open takes under 500 ms and the clear-halt under 150 ms. | REQ-CamMgr-046, REQ-CamMgr-020, REQ-CamMgr-049, REQ-CamMgr-055 |

The system tests of the component's plan (`test/system/plan.json`), on the Ldc deployment with twelve instances ticked at 100 ms:

<!-- fth:tests:begin -->
_Generated by `fth render-sdd-tests` from the plan — do not edit by hand; the package renderer fails when this table and the plan disagree._

| Test | Purpose | Requirements |
|---|---|---|
| L0-1 | The built image runs and exchanges commands, events and telemetry packets over TCP, each decoded with the dictionary. | — |
| L0-2 | The deployment loads only libusb 1.0 and the C and C++ standard libraries and stores products under its startup directory. | REQ-CamMgr-022 |
| L2-1 | With all twelve slots enabled by mask, one capture sequence stores RAW products from every slot, each at its commanded frame rate (slots 10 and 11 at 1.1 images/s, the others at 1) within 5 percent, and stops on command. | REQ-CamMgr-001, REQ-CamMgr-012, REQ-CamMgr-013, REQ-CamMgr-016, REQ-CamMgr-022, REQ-CamMgr-043, REQ-CamMgr-051 |
| L2-2 | Two slots enabled one by one store images at their own frame rates within 5 percent over 60 s. | REQ-CamMgr-006, REQ-CamMgr-034 |
| L2-3 | With its frame-rate parameter at 15, the USB3 slot stores every full-resolution BayerRG8 image for 60 s. | REQ-CamMgr-001, REQ-CamMgr-034 |
| L2-6 | A camera parameter set by command is reported back by the camera after the next capture start. | REQ-CamMgr-006, REQ-CamMgr-008 |
| L2-19 | A stop of selected slots ends capture on those slots within 2 s while the other slots keep their rates and indexes. | REQ-CamMgr-013, REQ-CamMgr-016, REQ-CamMgr-043 |
| L2-21 | With no camera on slots 10 and 11 the system starts, the two slots become faulted at capture start and the ten others keep their rates and indexes. | REQ-CamMgr-016, REQ-CamMgr-020, REQ-CamMgr-046, REQ-CamMgr-050 |
| L3-1 | Saved camera parameters and the saved enabled-slot set are restored after reboot, with time tags back in boot time. | REQ-CamMgr-006, REQ-CamMgr-008 |
| L3-2 | With capture-on-boot saved true and slots enabled, capture begins within 30 s of startup without a command, on the entry to COMMAND, in boot time, in a new higher sequence; a later entry to COMMAND starts no capture. | REQ-CamMgr-012, REQ-CamMgr-046 |
| L3-4 | After the process is killed during capture and transmit, the incomplete product is gone at startup, the products ImageCatalog had recorded remain, the transmit does not resume, and capture-on-boot starts capture again on the entry to COMMAND. | REQ-CamMgr-012 |
| L5-1 | A camera that disconnects and a camera that fails to start fault only their slots, the other slots keep their rates and indexes, and the next capture start tries the faulted slots again. | REQ-CamMgr-019, REQ-CamMgr-021 |
| L5-2 | On the USB3 slot a start not acknowledged in time and a stream with no image each fault the slot with a warning, the other slot keeps its rate, and the next start recovers the slot. | REQ-CamMgr-017, REQ-CamMgr-018, REQ-CamMgr-021 |
| L5-9 | With no camera on any slot the system starts and answers commands, and every enabled slot becomes faulted at capture start. | REQ-CamMgr-016, REQ-CamMgr-020, REQ-CamMgr-050 |
| L7-1 | A last twelve-slot sequence with automatic JPEG is stored, and its RAW products are received by index, byte-identical. | REQ-CamMgr-012, REQ-CamMgr-022, REQ-CamMgr-023, REQ-CamMgr-051 |
<!-- fth:tests:end -->

Limits of the system tests: the 1500 ms of REQ-CamMgr-043 for one slot is shown by unit test `StopBounded`, and L2-1 and L2-19 show the stop at the coordinator within the system's 2 s; L3-2 shows that a start ends, its 10 s budget is unit test `StartBudget`; L5-2 shows the acknowledgement timeout through `ControlFailed` of the first exchange of the start, and judges the time of the `ImageTimeout` fault on the 100 ms tick of the deployment; a parameter set during a sequence (REQ-CamMgr-007) is unit test `ParameterDuringCapture`.

Component Development Checklist: [checklist.md](checklist.md)
