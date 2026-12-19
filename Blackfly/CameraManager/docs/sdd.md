# Blackfly::CameraManager

## 1. Introduction

CameraManager is an active F Prime component that operates one FLIR Blackfly S BFS-U3-244S8C
camera for one camera slot, numbered 0 to 11; a deployment holds up to twelve instances. It reaches the camera through a transport chosen at startup: USB3
(`libusb`), or a local socket that carries the same USB3 Vision messages. On a capture start request it writes its parameters to the camera, reads the
camera's values back into telemetry, and starts acquisition. Each image that arrives becomes one
RAW data product with the slot, sequence, image index and capture time, and the exposure time and gain the camera attached to it.
With software auto-exposure on it measures each image and writes the camera's exposure time during capture. With auto power on it asks for the slot's power at a capture start and looks for the camera until it answers or a wait has passed. It reports the slot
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
| REQ-CamMgr-005 | The component shall have the parameters of the Parameters table. | Unit Test | REQ-LDC-005, REQ-LDC-006, REQ-LDC-200, REQ-LDC-228, REQ-LDC-229 |
| REQ-CamMgr-006 | Each capture start shall write to the camera every parameter that holds a value and is not skipped under REQ-CamMgr-011, REQ-CamMgr-068 excepted. | Unit Test, Integration Test | REQ-LDC-006, REQ-LDC-009 |
| REQ-CamMgr-007 | A parameter set during a capture sequence, other than a Software auto-exposure table parameter, shall not be written to the camera nor take effect before the next capture start, and shall then. | Unit Test | REQ-LDC-077 |
| REQ-CamMgr-008 | After each capture start, telemetry shall report the camera's read-back value of every Parameters table feature the camera reports available. | Unit Test, Integration Test | REQ-LDC-007 |
| REQ-CamMgr-009 | A parameter write not acknowledged with success shall fault the slot with a `WARNING_HI` event. | Unit Test | REQ-LDC-008 |
| REQ-CamMgr-010 | A capture start that faults the slot shall start no acquisition and store no image. | Unit Test | REQ-LDC-008 |
| REQ-CamMgr-011 | A parameter whose feature the camera reports locked or unavailable shall be skipped with a `WARNING_LO` event and counted in `ParametersLocked`, the capture start continuing. | Unit Test | REQ-LDC-008, REQ-LDC-195 |
| REQ-CamMgr-012 | A capture start request shall start image acquisition and report the slot capturing. | Unit Test, Integration Test | REQ-LDC-001, REQ-LDC-015, REQ-LDC-017 |
| REQ-CamMgr-013 | A capture stop request the camera acknowledges with success shall end acquisition and report the slot idle. | Unit Test, Integration Test | REQ-LDC-016, REQ-LDC-103 |
| REQ-CamMgr-014 | A capture start request during capture or during a capture start shall be ignored with a `WARNING_LO` event; it shall make no call of `powerOnOut` and leave a running start, and its search for the camera (REQ-CamMgr-096), unchanged. | Unit Test | REQ-LDC-015, REQ-LDC-229 |
| REQ-CamMgr-015 | A capture stop request while not capturing shall leave the slot state unchanged. | Unit Test | REQ-LDC-016, REQ-LDC-026 |
| REQ-CamMgr-016 | The component shall report its slot state, idle, capturing or faulted, at each change. | Unit Test, Integration Test | REQ-LDC-021 |
| REQ-CamMgr-017 | A capture start not acknowledged with success within `ACK_TIMEOUT` shall fault the slot with a `WARNING_HI` event. | Unit Test, Integration Test | REQ-LDC-022 |
| REQ-CamMgr-018 | A capturing slot shall become faulted, with a `WARNING_HI` event, between `IMAGE_TIMEOUT` and `IMAGE_TIMEOUT` plus two tick periods after its last image (stored, dropped or discarded) or, with none, its capturing report, each discarded scheduler tick (REQ-CamMgr-044) or refused arming message adding one period. | Unit Test, Integration Test | REQ-LDC-023 |
| REQ-CamMgr-019 | A transport disconnect or read error during capture shall fault the slot with a `WARNING_HI` event. | Unit Test, Integration Test | REQ-LDC-024 |
| REQ-CamMgr-020 | A camera that cannot be opened at capture start shall fault the slot with a `WARNING_HI` event, at the first failed open with `AUTO_POWER` off and as REQ-CamMgr-103 gives with it on. | Unit Test, Integration Test | REQ-LDC-026, REQ-LDC-112 |
| REQ-CamMgr-021 | A faulted slot shall stay faulted until a capture start request, which tries the camera again. | Unit Test, Integration Test | REQ-LDC-026 |
| REQ-CamMgr-022 | Each image received complete shall be handed to storage as one RAW data product. | Unit Test, Integration Test | REQ-LDC-001, REQ-LDC-033 |
| REQ-CamMgr-023 | Each image product shall hold the camera's pixel bytes unchanged. | Unit Test, Integration Test | REQ-LDC-033, REQ-LDC-189 |
| REQ-CamMgr-024 | Each image product shall record the metadata of the Image metadata table. | Unit Test | REQ-LDC-034 |
| REQ-CamMgr-025 | Capture time shall be the system time read when the image's trailer arrives. | Unit Test | REQ-LDC-034 |
| REQ-CamMgr-026 | Each sequence's image index shall start at zero and increase by one per product handed to storage. | Unit Test | REQ-LDC-036 |
| REQ-CamMgr-027 | An image whose leader or trailer differs from the read-back image size, or whose chunk data lack a readable exposure time or gain, shall be discarded and counted in `ImagesDiscarded`. | Unit Test | REQ-LDC-027 |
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
| REQ-CamMgr-040 | A failed control exchange of a capture start, other than a parameter write, `AcquisitionStart` or an exchange tried again under REQ-CamMgr-096, shall fault the slot with a `WARNING_HI` event. | Unit Test | REQ-LDC-003, REQ-LDC-026 |
| REQ-CamMgr-041 | A capture stop the camera does not acknowledge with success shall fault the slot with a `WARNING_HI` event. | Unit Test | REQ-LDC-016 |
| REQ-CamMgr-042 | The component's code shall allocate no memory after startup configuration. | Inspection | request: "no allocation after initialization" |
| REQ-CamMgr-043 | A capture stop request received while capturing shall be answered with an idle or faulted report within 1500 ms of receipt. | Integration Test, Unit Test | REQ-LDC-016, REQ-LDC-103 |
| REQ-CamMgr-044 | A scheduler tick the component cannot accept shall be discarded, capture continuing. | Unit Test | REQ-LDC-023 |
| REQ-CamMgr-045 | The wait for one control acknowledgement shall be the smaller of `ACK_TIMEOUT` and 1000 ms. | Unit Test | REQ-LDC-016, REQ-LDC-022 |
| REQ-CamMgr-046 | A capture start request shall be answered with a capturing or faulted report within `START_BUDGET_MS` of transport waits, counted with `AUTO_POWER` on from the first exchange the camera answers. | Unit Test, Integration Test | REQ-LDC-017 |
| REQ-CamMgr-047 | A capture start whose image, by its read-back width, height and pixel format, exceeds the configured largest image shall fault the slot with a `WARNING_HI` event. | Unit Test | REQ-LDC-033, REQ-LDC-187 |
| REQ-CamMgr-048 | A capture stop request during a capture start shall end the start and report the slot idle within 1500 ms of receipt. | Unit Test | REQ-LDC-016, REQ-LDC-103, REQ-LDC-229 |
| REQ-CamMgr-049 | During a capture start, the component shall accept its next request within 1500 ms. | Unit Test, Integration Test | REQ-LDC-016, REQ-LDC-026, REQ-LDC-229 |
| REQ-CamMgr-050 | With no camera present on its configured transport, the component shall complete startup configuration, leave the slot idle and raise no event. | Unit Test, Integration Test | REQ-LDC-112 |
| REQ-CamMgr-051 | The component shall report the slot number, 0 to 11, given at startup configuration in its slot status, image notice and image metadata. | Unit Test, Integration Test | REQ-LDC-001 |
| REQ-CamMgr-052 | REQ-CamMgr-018 shall hold at every tick period given at startup configuration. | Unit Test | REQ-LDC-023 |
| REQ-CamMgr-053 | With the queue size of section 3.5, scheduler ticks at the configured period shall not cause a capture request or image buffer to be refused while the component services no input for up to 1500 ms. | Unit Test | REQ-LDC-016, REQ-LDC-103 |
| REQ-CamMgr-054 | A capture start shall make the same exchanges and end within one tick period of the same time at every configured tick period. | Unit Test | REQ-LDC-017 |
| REQ-CamMgr-055 | An open of the transport whose result the component has not received when its wait of `OPEN_WAIT_MAX_MS` ends shall count as a failed open (REQ-CamMgr-020). | Unit Test, Integration Test | REQ-LDC-026, REQ-LDC-112 |
| REQ-CamMgr-056 | Each capture start shall write the features of the Linear raw set-up table in that table's order, each parameter row at its parameter value, before every other parameter. | Unit Test, Integration Test | REQ-LDC-188 |
| REQ-CamMgr-057 | Each capture start shall write the fixed rows of the Linear raw set-up table at the values of that table. | Unit Test, Integration Test | REQ-LDC-184, REQ-LDC-188 |
| REQ-CamMgr-058 | A fixed row of the Linear raw set-up table that the camera reports unavailable, or does not acknowledge with success, shall fault the slot with a `WARNING_HI` event. | Unit Test | REQ-LDC-195 |
| REQ-CamMgr-059 | The exposure time and the gain of each image shall be read from the chunk data of that image. | Unit Test, Integration Test | REQ-LDC-184 |
| REQ-CamMgr-060 | The pixel record of each image product shall hold width × height samples of the read-back pixel format and no other byte. | Unit Test, Integration Test | REQ-LDC-033 |
| REQ-CamMgr-067 | With `SOFTWARE_AE` on at a capture start, each image product of the sequence shall record its measured value. | Unit Test, Integration Test | REQ-LDC-200 |
| REQ-CamMgr-068 | With `SOFTWARE_AE` on, a capture start shall write Off to `ExposureAuto` and `GainAuto` in place of the values of `EXPOSURE_AUTO` and `GAIN_AUTO`. | Unit Test | REQ-LDC-206 |
| REQ-CamMgr-069 | With `SOFTWARE_AE` on, a capture start whose read-back pixel format is not a 12-bit format shall fault the slot with a `WARNING_HI` event. | Unit Test | REQ-LDC-206 |
| REQ-CamMgr-070 | The measured value shall be the greatest 12-bit sample value at or above which lie at least max(1, `AE_FRACTION` × N) of the N samples counted. | Unit Test, Integration Test | REQ-LDC-201 |
| REQ-CamMgr-071 | The samples counted shall be those of the metering window, of all colours together, at every `AE_STEP`-th row and column from the window's first. | Unit Test | REQ-LDC-201 |
| REQ-CamMgr-072 | For a measured value at or above `AE_CLIP`, the new exposure time shall be the image's chunk exposure time divided by `AE_DESATURATION`, with action `DESATURATE`. | Unit Test | REQ-LDC-202, REQ-LDC-205 |
| REQ-CamMgr-073 | For a measured value below `AE_CLIP` that differs from `AE_TARGET` by more than `AE_BAND` × `AE_TARGET`, the new exposure time shall be the image's chunk exposure time × (`AE_TARGET` − `AE_BLACK`) / max(measured − `AE_BLACK`, 1), with action `ADJUST`. | Unit Test | REQ-LDC-203, REQ-LDC-205 |
| REQ-CamMgr-074 | For a measured value within the band, no exposure time shall be written and the action shall be `IN_BAND`. | Unit Test | REQ-LDC-203 |
| REQ-CamMgr-075 | A new exposure time shall be cut to the limits of the Exposure limits table, with the limited flag set when cut. | Unit Test | REQ-LDC-204 |
| REQ-CamMgr-076 | A new exposure time within 0.5 µs of the chunk exposure time of the measured image, or of the exposure time last written in the sequence, shall not be written. | Unit Test | REQ-LDC-204, REQ-LDC-205, REQ-LDC-212 |
| REQ-CamMgr-077 | While `AE_HOLD` is on, each image shall be measured, no exposure time written, and the action `HELD`. | Unit Test | REQ-LDC-209 |
| REQ-CamMgr-078 | A Software auto-exposure table parameter value outside its range shall be ignored with a `WARNING_LO` event, the value in use staying. | Unit Test | REQ-LDC-210 |
| REQ-CamMgr-079 | A metering window not inside the read-back image at a capture start shall be replaced by the whole image for that sequence, with a `WARNING_LO` event. | Unit Test | REQ-LDC-210 |
| REQ-CamMgr-080 | A Software auto-exposure table parameter accepted during capture shall take effect from the next image measured. | Unit Test | REQ-LDC-077 |
| REQ-CamMgr-081 | An exposure write of software auto-exposure refused, or not acknowledged with success within the smaller of `ACK_TIMEOUT` and `AE_ACK_WAIT_MAX_MS`, shall be counted in `AeWritesFailed`, capture continuing. | Unit Test | REQ-LDC-211 |
| REQ-CamMgr-082 | Failed exposure writes of one sequence shall raise one `WARNING_LO` event. | Unit Test | REQ-LDC-211 |
| REQ-CamMgr-083 | On a scene of fixed brightness and a camera that applies a written exposure two images later, from an exposure 8 times above and from one 8 times below that of the target, the measured value shall be within the band from the tenth image through the thirtieth, and no image that carries a written exposure shall have a measured value past the target by more than the band. | Unit Test, Integration Test | REQ-LDC-212, REQ-LDC-205 |
| REQ-CamMgr-084 | Telemetry shall report the measured value, the action, the limited flag and the exposure time last written by software auto-exposure. | Unit Test, Integration Test | REQ-LDC-213 |
| REQ-CamMgr-085 | An exposure write of software auto-exposure shall leave the `ExposureTime` read-back channel unchanged. | Unit Test | REQ-LDC-213 |
| REQ-CamMgr-086 | With `FRAME_RATE` 10, `SOFTWARE_AE` off and an exposure time of at most 10 ms, a USB3 slot given a buffer for every image shall hand to storage every 5320 × 4600 BayerRG12p image the camera sends in 60 s: at least 570 products, block IDs continuous, `ImagesDropped`, `ImagesDiscarded` and `CameraFramesMissed` unchanged. | Integration Test | REQ-LDC-183 |
| REQ-CamMgr-087 | Telemetry shall report the value in use of each Software auto-exposure table parameter, of `AUTO_POWER` and of `POWER_ON_WAIT`. | Unit Test | REQ-LDC-210, REQ-LDC-228, REQ-LDC-229 |
| REQ-CamMgr-088 | The 12-bit value of a sample shall be, for BayerRG12p, p0 = b0 \| (b1 & 0x0F) << 8 and p1 = (b1 >> 4) \| (b2 << 4) of each byte triple of a row, and for BayerRG16 the little-endian 16-bit value divided by 16, rounded down. | Unit Test | REQ-LDC-201 |
| REQ-CamMgr-089 | A capture start whose read-back `PayloadSize` is below the image bytes or exceeds them by more than `CHUNK_BYTES_MAX` shall fault the slot with a `WARNING_HI` event. | Unit Test | REQ-LDC-184, REQ-LDC-027 |
| REQ-CamMgr-090 | With `SOFTWARE_AE` off at a capture start, no exposure time shall be written during capture and each product shall record action `OFF` and measured value 0. | Unit Test, Integration Test | REQ-LDC-200 |
| REQ-CamMgr-091 | At startup, loaded Software auto-exposure table values that are in range as a set shall all be taken. | Unit Test | REQ-LDC-210 |
| REQ-CamMgr-092 | Telemetry shall report the chunk exposure time of the last image handed to storage. | Unit Test | REQ-LDC-213, REQ-LDC-184 |
| REQ-CamMgr-093 | After a failed exposure write of software auto-exposure, no exposure time shall be written for the next `AE_WRITE_RETRY_IMAGES` images, each still measured, and the image after those shall be written as REQ-CamMgr-072 to 076 give. | Unit Test | REQ-LDC-211 |
| REQ-CamMgr-094 | With `AUTO_POWER` on and `powerOnOut` connected, each capture start shall call `powerOnOut` once with `HIGH`, before its first transport call; with `AUTO_POWER` off a capture start shall make no call of `powerOnOut`. | Unit Test | REQ-LDC-228, REQ-LDC-231 |
| REQ-CamMgr-095 | The component shall make no call of `powerOnOut` with `LOW`. | Unit Test | REQ-LDC-228 |
| REQ-CamMgr-096 | With `AUTO_POWER` on, a capture start whose camera cannot be opened, or has answered no control exchange of that start (the transport open from an earlier capture or not) when one ends without an acknowledgement, shall close the transport and try again from the open, two tries beginning at least `POWER_RETRY_MS` apart and the next beginning at the first tick the component handles after the later of that time and the end of the failed try, until the camera answers or the `POWER_ON_WAIT` in use at the capture start request has passed since that request. | Unit Test, Integration Test | REQ-LDC-229 |
| REQ-CamMgr-097 | A `powerOnOut` call that returns a status other than `OP_OK` shall raise a `WARNING_HI` event, the capture start going on as REQ-CamMgr-096 gives. | Unit Test | REQ-LDC-229 |
| REQ-CamMgr-098 | A capture stop request received while a capture start looks for its camera shall end the search and be answered with an idle report within 1500 ms of receipt. | Unit Test | REQ-LDC-229 |
| REQ-CamMgr-099 | While a capture start looks for its camera, the component shall answer a ping and accept its next request within 1500 ms. | Unit Test | REQ-LDC-229 |
| REQ-CamMgr-100 | With `AUTO_POWER` off, a capture start whose camera cannot be opened shall fault the slot after one try. | Unit Test | REQ-LDC-228, REQ-LDC-112 |
| REQ-CamMgr-101 | A `POWER_ON_WAIT` value above 60 shall be ignored with a `WARNING_LO` event, the value in use staying; at startup the default shall be in use. | Unit Test | REQ-LDC-229 |
| REQ-CamMgr-102 | With `powerOnOut` not connected, a capture start with `AUTO_POWER` on shall make no call of it and shall look for the camera as REQ-CamMgr-096 gives. | Unit Test | REQ-LDC-228 |
| REQ-CamMgr-103 | A capture start that looks for its camera (REQ-CamMgr-096) shall, when a try has failed and `POWER_ON_WAIT` has passed, fault the slot with the `WARNING_HI` event of the last failed try, no later than `POWER_ON_WAIT` plus 2100 ms plus one tick period after the capture start request; when the camera answers it shall go on as any capture start. | Unit Test, Integration Test | REQ-LDC-229, REQ-LDC-112 |
| REQ-CamMgr-104 | A `POWER_ON_WAIT` or `AUTO_POWER` value set during a capture start shall act from the next capture start. | Unit Test | REQ-LDC-229 |
| REQ-CamMgr-105 | The first image of a sequence discarded because its chunk data lack a readable exposure time or gain, and every `CHUNK_DISCARD_REPORT_IMAGES`-th such image after it, shall raise a `WARNING_HI` event that states the slot, the sequence and the count of such images, at most ten times per sequence. | Unit Test | REQ-LDC-027, REQ-LDC-184 |

`Integration Test` is a test of section 9: a component test of this component or a system test of the deployment's plan. `Unit Test` is a test of section 8. `CONTROL_TRACE_CAPACITY` and `START_BUDGET_MS` have their values in section 3.5. `OPEN_WAIT_MAX_MS`, `AE_ACK_WAIT_MAX_MS`, `AE_WRITE_RETRY_IMAGES` and `CHUNK_BYTES_MAX` also. The Exposure limits table is in 3.14. REQ-CamMgr-081 waits 100 ms at most, not the whole `ACK_TIMEOUT`: the wait is made on the component thread during capture, and with a longer one a capture stop would not be answered within the 1500 ms of REQ-CamMgr-043. `EXPOSURE_TIME` has a default, so REQ-CamMgr-006 writes the exposure of the first image at every start. No row has an identifier from 061 to 066. `POWER_RETRY_MS` has its value in section 3.5. The component reads no mode: a stop of the slot and the entry to SAFING end a search for the camera through the capture stop request the coordinator sends to a slot it has started, whatever state the slot has reported (REQ-CamMgr-098). When no stop request reaches the component the search ends by itself, at the latest as REQ-CamMgr-103 gives. The 2100 ms of REQ-CamMgr-103 is the longest try: an open of `OPEN_WAIT_MAX_MS`, one control write of 100 ms and one acknowledgement wait of 1000 ms. The Linear raw set-up table is in 3.7, the Software auto-exposure table in 5.2. The 12-bit formats are BayerRG12p and BayerRG16.

### External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| USB3 Vision specification | AIA USB3 Vision 1.0 | Standard | bootstrap registers, control and stream framing |
| GenICam Generic Control Protocol | EMVA GenCP 1.0 | Standard | control messages, acknowledge statuses |
| BFS-U3-244S8C GenICam device description | XML model `BFS_U3_244S8`, schema 1.1, SHA-256 `9be43bbdcd76435a93e9dce4dd64e3535f0889b56e96095d0007616f98ffd4ad`; delivered by the camera as a zip of 67623 bytes, SHA-1 `ad4370397be7c60b6c00af21b3baa24054daebf1`; never committed | ICD | register addresses, types, ranges, conversions |
| Blackfly S BFS-U3-244S8 technical reference | Teledyne FLIR, revised 11/17/2022, SHA-256 `55eb792110512c0499a7568928c8b1afdb6a61b494dedc299c046d104dcb4d64`; never committed | Datasheet | feature meanings |
| Blackfly S pathfinder report and traces | lestarch-autobot/fprime-devices `blackfly-design` @ 2c1a25a, `Blackfly/pathfinder/REPORT.md`, `truth/`, `genicam/` | Other | measured camera behaviour, register table |
| F Prime data product container | nasa/fprime `devel` @ 433db6e, `Fw/Dp/docs/sdd.md` | ICD | product file format |
| System design and plan | lestarch-autobot/ldc-project `round3/ssdd-gate` @ d005535, `docs/ssdd.md` (with its section Idiosyncrasies), `docs/design-record/sketch`, `test/system/plan.md` | Other | parent requirements, topology, system tests |
| `libusb` | 1.0 | Other | USB3 transport calls |
| F Prime C++ design rules | lestarch-autobot/fprime `system-campaign-skills` @ 90bc322, `.github/skills/fprime-cpp-design/SKILL.md` | Standard | coding rules |

## 3. Design

### 3.1 Component Diagram

![Component Blackfly.CameraManager](img/CameraManager.svg)

The diagram shows the typed ports of the model before the output port `powerOnOut: Drv.GpioWrite` (3.3) was added; it is not drawn.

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

The stream reader is a task of its own (`Os::Task`), as in the F Prime byte-stream drivers (`Drv.LinuxUartDriver`, `Drv.TcpClient`): a stream read blocks for up to 100 ms and moves 36.7 MB per image, which the component thread cannot do while it serves requests, ticks and pings. The reader talks to the component through the three internal ports. Shared data: the `m_reader` record, `m_aeSettings` and the parameter-changed flag, held under one `Os::Mutex` with one `Os::ConditionVariable`; `m_stored` and `m_frame` are written by the component thread only while the reader is parked and read by the reader only while it is not; a guarded port cannot be used because the reader must wait for a buffer with a time limit. The reader never holds the mutex during a transport call or a port call.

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
| `powerOnOut` | output | `Drv.GpioWrite` | power-on request of the slot: called once with `Fw.Logic.HIGH` at a capture start with `AUTO_POWER` on, never with `LOW`; returns `Drv.GpioStatus`, `OP_OK` when the slot's power request is on after the call; the receiver is synchronous or guarded and returns without waiting for the line or the camera; not called when not connected |
| `startStep` | internal, hook | — | to itself: run the next slice of a capture start |
| `frameReceived` | internal, block | — | stream reader: a frame is complete or discarded; carries the chunk exposure time and gain, and the measured value |
| `framesDropped` | internal, drop | — | stream reader: frames read with no buffer |
| `streamFailed` | internal, block | — | stream reader: stream ended |

A full queue drops a tick, a ping and a drop report (the count stays with the reader and is sent again); a `startStep` message that meets a full queue is noted by its overflow hook and the next tick sends it again; it blocks the stream reader on `frameReceived` and `streamFailed`; it answers the command with `BUSY` (queue-full hook); it asserts on `captureIn` and `productRecvIn`, which the queue size of 3.5 keeps from happening (3.12).

### 3.4 State

| Member | Values | Meaning |
|---|---|---|
| `m_state` | `IDLE`, `CAPTURING`, `FAULTED` | slot state |
| `m_sequence` | U32 | sequence number of the current or last capture |
| `m_imageIndex` | U32 | index of the next product in the sequence |
| `m_start` | active flag, step, position in the step, waits used; auto power and wait of this start, time of the request, time the last try began, camera-answered flag, retry-sent flag | capture start in progress; the slot state stays `IDLE` or `FAULTED` until it ends |
| `m_ticksSinceImage` | U32 | ticks since the `ARM` step or the last frame |
| `m_armed` | bool | image timeout armed: set by the `ARM` step, cleared at every capture start, stop and fault |
| `m_bufferRequested` | bool | an image buffer request is unanswered |
| `m_frame` | geometry, pixel format, payload size | values read back at capture start that every frame must match |
| `m_stored` | image bytes, chunk bytes, black level read back | derived at `READ_BACK`: what the reader stores and the metadata records |
| `m_ae` | on flag, exposure limits, exposure last written, failure event raised, images left before the next write after a failed one, last action | software auto-exposure of the sequence; component thread only |
| `m_aeSettings` | fraction, window, step | what the reader measures with; written by the component thread and copied by the reader at each leader, under the reader mutex |
| `m_slotPrm` | values in use of the Software auto-exposure table parameters, of `AUTO_POWER` and of `POWER_ON_WAIT` | component thread only; set from the parameter values in `parametersLoaded` and by the parameter check of 3.6 |
| parameter-changed flag | bool, under the reader mutex | set by `parameterUpdated` on the caller's thread, taken and cleared by the component thread |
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
static constexpr U32 AE_ACK_WAIT_MAX_MS = 100;             // longest wait for the acknowledgement of an exposure write during capture
static constexpr U32 AE_WRITE_RETRY_IMAGES = 10;           // images without an exposure write after a failed one
static constexpr U32 POWER_RETRY_MS = 500;                 // time between two tries to reach the camera of a capture start with auto power
static constexpr U32 CHUNK_DISCARD_REPORT_IMAGES = 100;    // chunk-data discards from one ChunkDataMissing to the next
static constexpr U32 CHUNK_BYTES_MAX = 64;                 // most chunk bytes after the image in one payload
static constexpr U32 CHUNK_COUNT_MAX = 8;                  // most chunks read back from the end of one payload
```

```cpp
camera0.configure(0, Blackfly::Backend::USB3, usbSerialString, traceDirectory, tickPeriodMs, maxPayloadBytes);
camera1.configure(1, Blackfly::Backend::SOCKET, socketPath, traceDirectory, tickPeriodMs, maxPayloadBytes);
// ... one call per instance, up to camera11.configure(11, ...)
```
Slot, transport, device (USB serial string or socket path), directory of the control trace files, period of `schedIn`, largest image the product store's buffers hold (pixel bytes of one image, without chunk data: the system's product size limit). `configure` takes all memory and starts the stream reader task, parked. It asserts a slot above `MAX_SLOT`, a tick period of zero, a largest image of zero, and a message queue smaller than the rule below gives for `tickPeriodMs`. It makes no call to the camera, so it succeeds whether or not a camera is fitted (3.11). `tickPeriodMs` must be the period at which the deployment drives `schedIn`: 100 ms on the 10 Hz capture rate group of the LDC deployment. The component does not measure the period; a deployment that gives a wrong value scales the image timeout by the error (3.12). The deployment must take `tickPeriodMs` and the divider of the rate group from one constant, never two literals; system test L5-2 judges the time of the fault, so a mismatch fails it.

Queue size, stack size and priority are set by the deployment. The queue must hold at least `ticksWhileBusy + 16` messages, where `ticksWhileBusy` is 1500 ms divided by the tick period, rounded up, plus one: 32 messages at a tick period of 100 ms, 19 at 1000 ms. The count is that of 3.12. The earlier revision of this design asked for 10 messages at a 1000 ms tick, counting one capture request per coordinator tick and no spare; this revision counts four capture requests and four spare places at every period, so a deployment that takes it must raise the queue size, and `configure` asserts when it has not.

### 3.6 Port Handlers

**`captureIn`, start.** Admitted when the state is `IDLE` or `FAULTED` and no start is running; otherwise it raises `CaptureStartIgnored` and does nothing else: no call of `powerOnOut`, the running start and its times unchanged. It empties the control trace, marks the start running, notes the time of the request and the `AUTO_POWER` and `POWER_ON_WAIT` values of the start (after the parameter check below), and sends `startStep` to itself.

**`startStep`.** Runs the capture start steps of 3.7 in order, one slice per message: exchanges are made until the slice has used `START_SLICE_MS` of acknowledgement waits, or `START_SLICE_MS` of time by the clock (which counts control writes too), or the start ends, then the handler sends `startStep` to itself again. One message therefore keeps the thread for at most `START_SLICE_MS` plus one control write and one acknowledgement wait (1350 ms), and requests, pings and ticks are served between slices. The first failure closes the transport, raises that step's event and reports `FAULTED`; success reports `CAPTURING` with `CaptureStarted` and sends one more `startStep` message, the `ARM` step of 3.7. The start counts as running until `ARM` is handled, so an `ARM` message refused by a full queue is sent again by the next tick (3.3); a stop or a fault before `ARM` ends the start, and the late `ARM` is ignored. A message whose sequence is not the running start's is ignored.

**`captureIn`, stop.** While `CAPTURING`: it sets the reader's stop flag, writes `AcquisitionStop` and waits for its acknowledgement (REQ-CamMgr-045, at most 1000 ms), calls `streamReset()`, waits up to 200 ms for the reader to park, returns an unused buffer, and reports `IDLE` with `CaptureStopped`; a stop not acknowledged, or a reader not parked in time, closes the transport and reports `FAULTED` with `CaptureStopFailed`. The stop takes at most 1400 ms: a control write of at most 100 ms, the acknowledgement wait of at most 1000 ms, a stream reset of at most 100 ms and the wait for the reader of at most 200 ms, the last two measured by the clock and not by a count of sleeps; the stop makes no clear-halt request; the build fails when the sum of the four constants exceeds `STOP_MAX_MS` or 1500 ms. While a start is running and the slot is not `CAPTURING`: it ends the start, closes the transport (when the reader of an earlier capture has not parked, the next capture start closes it instead), and reports `IDLE` with `CaptureStartAbandoned`; it waits for no acknowledgement. Otherwise it raises `CaptureStopIgnored` and changes nothing.

**`frameReceived`.** Admitted when capturing and the frame's `sequence` argument is current. A good frame gets its metadata record, is announced on `imageStoredOut` (a synchronous call: its receiver must return within one frame period), sent on `productSendOut` and counted, and the next buffer is requested; a discarded frame is counted, raises `ImageDiscarded`, and its buffer is armed again.

**`frameReceived`, software auto-exposure.** With software auto-exposure on in the sequence, a good frame is first passed to the calculation of 3.14, which may make one exposure write: one control write of at most 100 ms and at most `AE_ACK_WAIT_MAX_MS` of acknowledgement wait, 200 ms in all; its action, limited flag and measured value go into the frame's metadata record.

**Parameter update.** The values in use of the Software auto-exposure table parameters are kept by the component thread (`m_slotPrm`). `parameterUpdated`, which the framework calls on the thread of the command's sender, only sets the parameter-changed flag under the reader mutex; it reads and writes nothing else. The component thread takes the flag at the start of each `schedIn`, `frameReceived`, `captureIn` and `startStep` handler and, when it was set, runs the parameter check: it reads each Software auto-exposure table parameter, `AUTO_POWER` and `POWER_ON_WAIT` with its `paramGet` call and, for each whose value differs from the value last checked, checks it against its range (5.2). In range, it becomes the value in use and its channel is written; out of range, `SlotParameterIgnored` is raised once for that value and the value in use stays. `AE_WINDOW` is also checked against the read-back image whenever one is held for the current start or capture. Fraction, window and step in use are copied to `m_aeSettings`. `POWER_ON_WAIT` is checked the same way against 0 to 60; `AUTO_POWER` has no range to check and its value read is written to `AutoPower`. Both act from the next capture start. A value set by command therefore acts within one tick period when idle, and for the next image handled when capturing; the reader measures with it from the leader after that.

**Parameter load.** `parametersLoaded` runs before the component thread starts; the stream reader task may already be parked. It writes `m_aeSettings` under the reader mutex and nothing else the reader reads. It checks the loaded values as one set: each single range first, then the values that bound each other (`AE_BLACK`, `AE_TARGET` and `AE_CLIP`; `AE_EXPOSURE_MIN` and `AE_EXPOSURE_MAX`) against each other's loaded value. A `POWER_ON_WAIT` above 60 keeps its default. A value outside its single range keeps its default; a group that fails together keeps the defaults of the whole group. `SlotParameterIgnored` is raised for each value not taken.

**`framesDropped`, `streamFailed`.** `framesDropped` adds to the drop count and raises `ImagesDroppedNoBuffer`. `streamFailed` while capturing with the current `sequence` parks the reader, closes the transport and reports `FAULTED` with `CameraDisconnected` or `StreamFailed`.

**`productRecvIn`.** A buffer that arrives while capturing and holds the current payload size is armed for the reader; any other is returned on `bufferReturnOut`. A refusal clears `m_bufferRequested`, so the next tick asks again.

**`schedIn`.** While a start is running and no `startStep` message is waiting, it sends one. It first reports the frames dropped for lack of a buffer since the last tick; such frames show that the camera delivers, so they set the tick count to zero. While capturing and armed (3.7 `ARM`) it adds one to the tick count, and when the count is above the limit it raises `ImageTimeout` and faults the slot. The limit is `IMAGE_TIMEOUT` divided by the tick period, rounded up: the quotient, plus one when the remainder is not zero, so no `U32` value wraps (50 for 5000 ms at 100 ms, so the fault is raised at tick 51; 5 at 1000 ms, tick 6). The limit is computed at each tick from the value `IMAGE_TIMEOUT` then holds, which is the value the event reports; the tick count stops at its largest value. It asks for a buffer when none is armed or requested. It writes the changed telemetry channels. A tick on which nothing is due and no channel changed sends nothing on any port.

**`DUMP_CONTROL_TRACE`.** Admitted in every state; with a full queue the command is answered `BUSY`. It writes the trace to `ControlTrace_slot<N>_seq<S>.txt` in the trace directory, one line per exchange, and raises `ControlTraceDumped`, or fails the command with `ControlTraceDumpFailed`.

**`pingIn`.** Returns the key on `pingOut`. A ping that meets a full queue is dropped.

### 3.7 Capture start steps

| Step | Exchanges | Failure event |
|---|---|---|
| `POWER` | with `AUTO_POWER` on in this start and `powerOnOut` connected: one call of `powerOnOut` with `HIGH`; a status other than `OP_OK` raises `PowerOnRequestFailed` and the start goes on. No exchange with the camera | - |
| `OPEN` | open the transport, when it is not open; the call is made by the reader task and awaited for at most `OPEN_WAIT_MAX_MS` (3.2). With auto power on in this start a failure is tried again as the Power-on wait table gives | `CameraOpenFailed` |
| `BOOTSTRAP` | read the Camera identity registers one at a time, when the transport was just opened. With auto power on in this start, a read that ends without an acknowledgement before the camera has answered is tried again as the Power-on wait table gives | `CameraIdentityMismatch`, `ControlFailed` |
| `RESET` | write `AcquisitionStop`, clear the stream enable bit, `streamReset()`, `streamRecover()` (made by the reader task and awaited for at most `OPEN_WAIT_MAX_MS`; alone in its slice) | `ControlFailed` |
| `FIXED` | write `AcquisitionMode` Continuous, `TransferControlMode` Basic | `ControlFailed` |
| `PARAMETERS` | the rows of the Linear raw set-up table in order, then every other parameter that holds a value in Parameters table order: read the feature's flag register, then write the value unless locked or unavailable; limit pairs as below. A fixed row is written whatever the flag register says of locking; unavailable, it fails the step | `ParameterRefused`, `FixedFeatureUnavailable` |
| `READ_BACK` | read every Parameters table feature the flag register reports available, `PayloadSize`, `AcquisitionResultingFrameRate` and the limits of `ExposureTime`, and write the channels; a width, height or pixel format that was not read back fails the step with status `MALFORMED` at the address of the feature. Then the checks of the Capture start checks table, in its order | `ControlFailed`, `PayloadTooLarge`, `SoftwareAeFormat` |
| `STREAM` | write the stream interface registers for `PayloadSize` in 1 MiB transfers, set the stream enable bit | `ControlFailed` |
| `START` | clear the counters of the sequence, release the reader, write `AcquisitionStart` | `CaptureStartNotAcknowledged` |
| `ARM` | none; a message of its own, sent when `START` has reported `CAPTURING`: sets the tick count to zero and arms the image timeout; ignored unless the slot is `CAPTURING` in the message's sequence | - |

Linear raw set-up (write order of the `PARAMETERS` step; the parameters keep their identifiers of 5.2):

| Order | Feature | Value written | Kind |
|---|---|---|---|
| 1 | `AdcBitDepth` | `ADC_BIT_DEPTH`, default Bit12 | parameter |
| 2 | `PixelFormat` | `PIXEL_FORMAT`, default BayerRG12p | parameter |
| 3 | `GammaEnable` | `GAMMA_ENABLE`, default off | parameter |
| 4 | `BalanceWhiteAuto`; `BalanceRatio` red, blue | `BALANCE_WHITE_AUTO`, default Off; `BALANCE_RATIO_RED`, `BALANCE_RATIO_BLUE`, default 1.0 | parameter |
| 5 | `LUTEnable` | off | fixed |
| 6 | `IspEnable`, `SharpeningEnable`, `ColorTransformationEnable`, `SaturationEnable` | `ISP_ENABLE`, `SHARPENING_ENABLE`, `COLOR_TRANSFORMATION_ENABLE`, `SATURATION_ENABLE`, default off | parameter |
| 7 | `BlackLevel` | `BLACK_LEVEL`, default 0.5 percent | parameter |
| 8 | `ExposureAuto`, `GainAuto`, `Gain` | `EXPOSURE_AUTO`, `GAIN_AUTO`, default Off, and Off whatever the parameter with `SOFTWARE_AE` on; `GAIN`, default 0 dB | parameter |
| 9 | `ChunkModeActive`; `ChunkSelector` ExposureTime, `ChunkEnable`; `ChunkSelector` Gain, `ChunkEnable` | on | fixed |
| 10 | `TestPattern` | `TEST_PATTERN`, default Off | parameter |

Power-on wait (a start with auto power on, until the camera has answered one control exchange of the start: steps `OPEN`, `BOOTSTRAP` and, with the transport open from an earlier capture, the first write of `RESET`; `AUTO_POWER` and `POWER_ON_WAIT` are the values held when the start request is admitted):

| Moment | Behaviour |
|---|---|
| A try fails: the open fails or is not answered in `OPEN_WAIT_MAX_MS`, or a control exchange ends without an acknowledgement (`TIMEOUT`, `DISCONNECTED` or a transport error) and the camera has acknowledged none in this start | the transport is closed (by the reader, when the open was not answered: 3.2), so the next try opens it and reads the identity; with the wait of the start above 0, `CameraPowerWait` is raised at the first failure; the start stays running at step `OPEN`, the retry-sent flag is cleared and no `startStep` message is sent. With the wait 0, or `POWER_ON_WAIT` already passed, the slot faults in the same handler |
| Tick with the start waiting for its next try, at least `POWER_RETRY_MS` after the last try began, less than `POWER_ON_WAIT` seconds after the request | `schedIn` sends `startStep` and sets the retry-sent flag: the next try. A tick with the flag set sends nothing, so at most one `startStep` is in the queue however many ticks queued behind a try |
| Tick `POWER_ON_WAIT` seconds or more after the request, the start waiting for its next try | no further try: the slot faults with the event of the last failed try (`CameraOpenFailed`, or `ControlFailed` of the exchange), as a start with auto power off does at its first failure |
| The camera acknowledges an exchange | the camera-answered flag is set and the start goes on as any start; `START_BUDGET_MS` counts the transport waits from here |
| Capture stop request | as for any running start (3.6): the start ends, `CaptureStartAbandoned`, report `IDLE`; no call of `powerOnOut` |
| `CameraIdentityMismatch`, an acknowledgement with an error status, or any failure after the camera has answered | faults the slot at once |
| Capture start request | `CaptureStartIgnored`; nothing else (3.6) |

- Times are read from the monotonic clock (`Os::RawTime` constructed with `Os::RAWTIME_MONOTONIC` on Linux and Darwin, the platform's default clock elsewhere), not from the time port and not counted in ticks: a dropped tick or a change of the system time does not change the wait. A clock read or difference that fails counts as the wait having passed. The fault comes at most one try and one tick period after `POWER_ON_WAIT` has passed; a try is at most 2100 ms over two handlers (an open of `OPEN_WAIT_MAX_MS`, then one control write of 100 ms and one acknowledgement wait of 1000 ms), and no handler of a try is longer than a start slice (3.10).
- The next try begins at the first tick handled `POWER_RETRY_MS` or more after the last try began: the tries are not closer than `POWER_RETRY_MS` and their spacing follows the tick period and the length of the failed try.
- `POWER_ON_WAIT` 0 gives one try and no `CameraPowerWait`.
- The wait is made whether or not the power-on call changed anything: at a capture on boot the line was switched on moments before.
- The slot state stays `IDLE` or `FAULTED` during the wait, as during any start; each instance waits on its own thread and delays no other slot.
- With `powerOnOut` not connected the `POWER` step makes no call and the wait is the same.

Capture start checks (end of `READ_BACK`; the first that fails faults the slot):

| Order | Check | Event |
|---|---|---|
| 1 | read-back width and height at most 65535 each; with BayerRG12p an even width | `ControlFailed`, status `MALFORMED`, at the `Width` or `Height` address |
| 2 | image bytes, from the read-back width, height and pixel format (Stored pixel data table of 3.13), at most `maxPayloadBytes` | `PayloadTooLarge` |
| 3 | `PayloadSize` minus image bytes at most `CHUNK_BYTES_MAX` and not negative | `ControlFailed`, status `MALFORMED`, at the `PayloadSize` address |
| 4 | with `SOFTWARE_AE` on: pixel format BayerRG12p or BayerRG16 | `SoftwareAeFormat` |

- After the checks: a metering window not inside the image is replaced by the whole image for the sequence, with `AeWindowOutsideImage`; the software auto-exposure state of the sequence is set.
- `DEFECT_CORRECT_STATIC_ENABLE` has no default and is not in the set-up table: the component writes that feature only when the parameter was set.
- A parameter holds a value when it has a default or was set by command or loaded from the parameter database. A parameter set while capturing is only stored.
- When `WIDTH` or `HEIGHT` is written, `OffsetX` and `OffsetY` are written to 0 first. The rate parameters are last because their limits depend on the others. `EXPOSURE_TIME` is written here as any parameter: it is the exposure of the first images of a sequence.
- Parameter values are converted with the register table: identity, linear, fixed point, reciprocal, enumeration entry. Read-back uses the same table in reverse.
- One control exchange: write the command, then read acknowledgements. A pending acknowledgement continues the wait. The exchange ends as `TIMEOUT` when the waits add up to the smaller of `ACK_TIMEOUT` and `ACK_WAIT_MAX_MS`, and as `MALFORMED` after 32 pending or 8 ignored acknowledgements.
- A capture start that has taken more than `START_BUDGET_MS` in transport waits ends as a `TIMEOUT` of the current exchange, so a start is bounded however slowly the camera answers.
- A lower and upper limit pair (`AutoExposure*LowerLimit` and `UpperLimit`, `BalanceWhiteAutoLowerLimit` and `UpperLimit`) is written widest first: the camera's current upper limit is read, and the new upper limit is written before the new lower limit when the new lower limit is above it; otherwise the lower limit is written first.
- The `ARM` message waits in the queue behind the ticks that arrived during the last slice of the start, so those ticks, which belong to the time before capture, are handled before the timeout is armed and are not counted. A frame handled before `ARM` is stored as any other.
- The steps run in slices (3.6 `startStep`). Parameter values are those held when the `PARAMETERS` step reads them.
- The request ID goes from 1 to 65535 and then to 1 again.
- Every fault path sets the stop flag, calls `streamReset()`, waits for the reader to park, then closes the transport; except after a timeout of a call handed to the reader (3.2), where the component thread makes no transport call and the reader closes the transport when the call returns.
- The control trace is emptied at each capture start request. Between `START` and the stop request the only control exchanges are the exposure writes of software auto-exposure (3.14); they are recorded in the trace while it has room.

### 3.8 Stream reader

- Parked until `START`, except for the `open()` and `streamRecover()` calls it makes for the component thread during a capture start (3.2). Then it reads a leader with a 100 ms wait, and checks the stop flag after each wait.
- After a leader it takes the armed buffer, waiting up to 50 ms. With a buffer it reads the payload straight into the buffer's `Pixels` record: `Fw::DpContainer` has no call that reserves an array record, so the component writes the `Pixels` record header itself, the reader's buffer starts after it, and `setDataSize` closes the record, in the standard container format; without one it reads the payload into a 1 MiB scratch area and counts a drop.
- It reads the trailer, reads the system time, and checks the frame: leader geometry and pixel format, trailer block ID, status and valid payload size against the read-back values.
- Of the payload, the image bytes go into the `Pixels` record and the chunk bytes that follow them into the reader's chunk area of `CHUNK_BYTES_MAX` bytes: the transfers that lie wholly inside the image are read into the record, the last ones into the scratch area, from which the image part is copied (under 2 MiB per image).
- After the frame checks it reads the chunk data, and measures the image when software auto-exposure is on (3.13, 3.14). A frame whose chunk data fail is discarded with reason `CHUNK_DATA`; the component thread reports the first such frame of a sequence and every `CHUNK_DISCARD_REPORT_IMAGES`-th after it with `ChunkDataMissing` (slot, sequence, count so far), throttled at 10 and cleared at each capture start.
- A frame read with no buffer is not measured.
- When measuring takes longer than the frame period, the reader reads the next leader late. The camera then drops the frames it could not send; the gap in the block IDs is counted in `CameraFramesMissed` (the count of images not kept up with when software auto-exposure is on). No frame is stored in part and the slot stays `CAPTURING`.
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
| Capture start time | at most `START_BUDGET_MS` (10 s) of waits, with `AUTO_POWER` on counted from the camera's first answer, after at most `POWER_ON_WAIT` plus 2100 ms plus one tick period; `AcquisitionStart` alone takes 163 to 225 ms | REQ-CamMgr-046 |
| Longest time the component thread is busy | 1350 ms in a start slice (250 ms slice, then one more write of at most 100 ms and one acknowledgement wait of at most 1000 ms), 1400 ms in a stop; an open of the transport is a slice of its own of at most `OPEN_WAIT_MAX_MS` (1000 ms), and the clear-halt of the `RESET` step is a slice of its own of at most `OPEN_WAIT_MAX_MS`: the slice before it ends after the step's second write and `streamReset()` (at most `STREAM_RESET_MAX_MS` more, 1450 ms in all). The sums are checked at compile time against `BUSY_MAX_MS`. Every term is a limit the component enforces, on both transports, so the 1500 ms of REQ-CamMgr-049 is a bound of the design; unit tests show it with a transport stand-in that does not return from the call, and CM-3 on a camera | health ping budget: at most two pings of a 1 s cycle are late |
| Open of a fitted camera | not measured: the open reads the serial string of each `1e10:4000` device until it finds its own and makes three claims, against `OPEN_WAIT_MAX_MS` of 1000 ms. CM-3 records the open of the fitted camera with every bench camera on the bus and passes under 500 ms; twelve opens at one capture start are shown by system test L2-1, not by CM-3 | a slot whose open takes longer is faulted with `TIMEOUT` at every start |
| Tick load at 100 ms | per tick and slot at most 6 channel writes (`ImagesStored`, `ImagesDropped`, `ImagesDiscarded`, `CameraFramesMissed`, `State`, `Sequence`; the others change at a capture start only): at most 60 channel writes per second per slot and 720 for twelve slots, against 6 and 60 at the earlier 1 s tick and ten slots. An estimate from the channel list, not a measurement; CM-3 records the processor time of a slot ticked at 100 ms and the system plan measures twelve | writes of changed channels only |
| Path of REQ-CamMgr-086: 5320 × 4600 BayerRG12p, software auto-exposure off, 10 images/s | payload 36 708 044 bytes per image (36 708 000 image bytes and 44 chunk bytes): 367 MB/s on the link, against the camera's `THROUGHPUT_LIMIT` default of 500 MB/s; the same byte rate as the 15 images/s of BayerRG8 the earlier design carried. No pass over the pixel data by the component; the last transfers of the payload, under 2 MiB per image and under 20 MB/s, are copied from the scratch area (3.8). With two buffers per slot and one armed, a buffer in storage must be back within one frame period, 100 ms, for no drop. The product checksum is computed by the product writer, not by this component | estimate from the sizes; the processor time is measured by CM-3 and the rate by the system test of REQ-LDC-183 |
| `frameReceived` with an exposure write | at most 200 ms of the component thread: one control write and `AE_ACK_WAIT_MAX_MS`; after a failed write none for `AE_WRITE_RETRY_IMAGES` images, so at 10 images/s a camera that never acknowledges takes at most 200 ms of the thread per second | 3.14, unit test `AeWriteFailsSustained` |
| Channel writes with software auto-exposure on | up to 5 more per image and slot (`AeMeasuredValue`, `AeLastAction`, `AeLimited`, `AeExposureWritten`, `AeImageExposure`), written when changed | channel list |
| Processor, software auto-exposure on | one pass over the counted samples per image: one table increment per sample | 3.14 |
| Component memory added per slot to the static memory row below | 16 448 bytes: 16 384 bytes of sample counts, `CHUNK_BYTES_MAX` chunk area; software auto-exposure on adds one pass per image and is outside REQ-CamMgr-086 | 3.13, 3.14 |

Measured in development on the development computer (x86-64, unit-test build with sanitizers, scripted camera; not a measurement on the flight computer):

| Figure | Value | How |
|---|---|---|
| Static memory of one instance, default configuration | 1 079 192 bytes (`sizeof(CameraManager)`): scratch area 1 048 576, control trace and acknowledgement areas 18 456, both transport objects 2 200, the rest state and the framework base | disabled test `Measure` |
| Added at `configure`, socket slot only | 1 048 576 bytes, one allocation | code inspection |
| Register table, shared by all slots | 57 296 bytes of constant data | `size RegisterTableData.cpp.o` |
| Twelve slots | 13.0 MB of component memory (12 times 1 079 192 bytes), plus 1 048 576 bytes per socket slot, 8 MiB of kernel USB memory per USB3 slot and the store's image buffers; against the 4 GB limit | sum of the figures above; not measured with twelve instances |
| Capture start, camera answering at once | 16 to 20 ms for 206 control exchanges: the start time on a camera is the camera's answer time | disabled test `Measure` |
| Full-size BayerRG8 image (24 472 000 bytes), queued transfers to product sent | measured before the 12-bit formats; a BayerRG12p image is 1.5 times the bytes, about 70 ms by proportion, to be measured by `Measure` at 36 708 000 bytes. 47 ms mean of 10; this is the scripted transport's copy of the pixels into the product buffer, the only processor-heavy path. On USB3 the kernel does this copy. At 15 frames per second it would be 0.84 of one processor on the development computer | disabled test `Measure` |

The figures on a camera and the flight computer come from `CM-3`.

### 3.11 Slot without a camera

A deployment may hold an instance for a slot that has no camera: an unfitted USB3 slot, or a socket slot whose far end is not running. The deployment configures such an instance like any other, with the device string the slot would have. No behaviour is special to it:

| Moment | Behaviour | Traces to |
|---|---|---|
| `configure` and startup | no call to the camera or the transport; the slot is `IDLE`; no event | REQ-CamMgr-038, REQ-CamMgr-050 |
| Capture start request, `AUTO_POWER` off | the `OPEN` step fails: `CameraOpenFailed` (`WARNING_HI`), slot `FAULTED`, no product | REQ-CamMgr-010, REQ-CamMgr-020, REQ-CamMgr-055, REQ-CamMgr-100 |
| Capture start request, `AUTO_POWER` on | `powerOnOut` is called, the camera is looked for, tries at least `POWER_RETRY_MS` apart, for `POWER_ON_WAIT` seconds (3.7), then as the row above | REQ-CamMgr-094, REQ-CamMgr-096 |
| Next capture start request | the open is tried again, so a camera fitted since then captures | REQ-CamMgr-021 |
| Capture stop request, ticks, pings, `DUMP_CONTROL_TRACE` | as for any slot that is not capturing | REQ-CamMgr-015 |

The component thread waits for a failed open at most 1 s on a socket slot (connect and HELLO wait) and at most `OPEN_WAIT_MAX_MS` (1000 ms) on a USB3 slot, where the call lists the devices and reads the serial string of each `1e10:4000` device in the reader task (3.2); a list that takes longer faults the slot with status `TIMEOUT`, and CM-3 measures the time with no camera of that serial on the bus. Each instance has its own threads and transport, so a failed open delays no other slot.

The component has no parameter or command that marks a slot unfitted: the enabled-slot set of the coordinator decides which slots are asked to capture. An enabled slot without a camera raises one `CameraOpenFailed` per capture start, and with `AUTO_POWER` on one `CameraPowerWait` before it.

### 3.12 Tick period

`schedIn` does five things, and only the first counts ticks:

| Use of the tick | Time kept when the period changes |
|---|---|
| Image timeout | the limit N is `IMAGE_TIMEOUT` divided by `tickPeriodMs`, rounded up, and the fault is raised by tick N + 1 after the last image or the `ARM` step. The first of these ticks comes within one period, so the fault comes more than N periods and at most N + 1 periods later: never before `IMAGE_TIMEOUT`, and at most two periods after it (one when `IMAGE_TIMEOUT` is a whole number of periods), at every period (REQ-CamMgr-018, REQ-CamMgr-052). A dropped tick (REQ-CamMgr-044) adds one period. With `IMAGE_TIMEOUT` 5000: 5.0 to 5.1 s at 100 ms, 5.0 to 6.0 s at 1000 ms; the earlier revision raised the fault at tick N, 4.0 to 5.0 s at 1000 ms |
| Buffer request after a refusal | repeated at the next tick: after at most one period (REQ-CamMgr-029) |
| `startStep` message lost to a full queue | sent again at the next tick: after at most one period |
| Telemetry, drop report | written at each tick when changed |
| Next try of the Power-on wait, and its expiry | sent at the first tick `POWER_RETRY_MS` or more after the last try began; times from the monotonic clock, so the wait keeps its length and a try or the fault comes at most one period late (3.7) |

The steps of a capture start and of a capture stop are not counted in ticks, and no step waits for a tick (REQ-CamMgr-054), but the next try of the Power-on wait (3.7): their waits are transport waits and clock time in milliseconds (`START_BUDGET_MS`, `START_SLICE_MS`, `ACK_WAIT_MAX_MS`, `OPEN_WAIT_MAX_MS`, `STOP_MAX_MS`, the wait of REQ-CamMgr-045), so they do not change with the tick period. `ACK_TIMEOUT` is not counted in ticks either.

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

The count of four capture requests is a limit on the caller: the coordinator must send one slot at most four capture requests in any 1500 ms. Its design sends one start per sequence and one stop per stop command; the limit is interface ruling R-22 of the project, which also has the coordinator send no further stop to a slot whose stop is unanswered; `captureIn` is unchanged. The queue size of 32 is set by the project in the topology (R-21). With the queue at 32 the ticks and pings alone cannot fill it within 1500 ms, so a capture request or buffer answer always finds room (REQ-CamMgr-053). The thread is busy for longer than a period only in a capture start, in a stop, and in a `frameReceived` that makes an exposure write (at most 200 ms). The ticks that waited during a start are handled before the `ARM` step and are not counted (3.7); a stop ends the capture. While capturing and armed each handler is short, so a tick is handled within its period and the count follows the clock, except behind an exposure write: at most two ticks wait behind one and are handled together after it. A failed write is followed by `AE_WRITE_RETRY_IMAGES` images without a write, so the thread is held for at most 200 ms in any ten frame periods by a camera that does not acknowledge; an image arrives in that time, so the image timeout is not reached by the wait.

`ImagesDroppedNoBuffer` is raised at most once per tick and throttled at 10, so at 100 ms the throttle is reached after 1 s of continuous drops; the `ImagesDropped` channel carries the count.

### 3.13 Chunk data and stored pixel data

Payload of one image with chunk data on (little-endian; each chunk is its data, then a 32-bit chunk id, then a 32-bit data length):

| Part | Bytes | Use |
|---|---|---|
| image | image bytes of the Stored pixel data table | `Pixels` record |
| image chunk id and length | 8 | length must equal the image bytes |
| `ExposureTime` chunk, id 0x05040008 | 4 + 8 | unsigned 32-bit, microseconds |
| `Gain` chunk, id 0x05200009 | 4 + 8 | signed 32-bit; dB by the conversion of the `Gain` feature's chunk register in the register table |
| CRC chunk, id 0x07040002 | 4 + 8 | not checked |

- The reader walks the chunks from the end of the payload toward the image: at most `CHUNK_COUNT_MAX` chunks, each length checked against the bytes left. It takes exposure time and gain by chunk id, in any order, and passes over other ids.
- The frame is discarded with reason `CHUNK_DATA` when the walk leaves the chunk bytes, a length is not that of its chunk, the image chunk length is not the image bytes, or the exposure time or gain chunk is absent.
- Leader payload type and trailer valid payload size are those of a payload with chunk data; a frame without is discarded by the existing size check.

Pixel data:

| Camera format | Image bytes (width W, height H) | Stored |
|---|---|---|
| BayerRG8 and every other format that is not 12-bit | as the camera declares for the format | bytes unchanged |
| BayerRG12p | W × H × 3 / 2 | bytes unchanged |
| BayerRG16 | W × H × 2 | bytes unchanged |

12-bit sample values (read by the measurement of 3.14 only):

| Camera format | Bytes | Samples |
|---|---|---|
| BayerRG12p | b0, b1, b2 for two samples of one row | p0 = b0 \| (b1 & 0x0F) << 8; p1 = (b1 >> 4) \| (b2 << 4) |
| BayerRG16 | little-endian 16-bit value v | p = v / 16, rounded down |

- A BayerRG12p row holds W × 3 / 2 bytes; W is even on this camera for the Bayer formats, and a capture start with an odd read-back width in BayerRG12p faults (Capture start checks, 3.7).
- No operation changes a stored sample: the component holds no demosaicing, white balance, gamma, sharpening or colour code, and the set-up of 3.7 turns the camera's own off by default.

### 3.14 Software auto-exposure

Applied when `SOFTWARE_AE` is on at the capture start; the 12-bit formats only (3.7 check 3).

Hand-off between the two threads:

| Step | Thread | Does |
|---|---|---|
| 1 | reader, at each leader | copies fraction, window and step from `m_aeSettings`; cuts the window to the image of `m_frame` (offset plus size computed without wrap; a window with nothing left is the whole image) |
| 2 | reader, after the frame checks | counts the samples (below) and finds the measured value |
| 3 | reader | sends `frameReceived` with the chunk exposure time, the chunk gain and the measured value |
| 4 | component, `frameReceived` | computes action and new exposure from that image's chunk exposure time and the parameter values in use; makes at most one `ExposureTime` write; fills the metadata; sends the product |

The reader makes no control exchange and the component thread reads no pixel. The component thread keeps no exposure estimate: every calculation starts from the chunk exposure time of the image it is handling.

Measured value (reader):

- Samples counted: columns x0, x0 + s, … and rows y0, y0 + s, … of the window in use (the whole image when its width or height is 0), s the step. An odd step visits all four Bayer positions.
- One count per 12-bit value (4096 counts of 32 bits), cleared for each image. N is the number counted.
- Threshold T = max(1, fraction × N). The measured value is the greatest value v whose counts from v to 4095 add up to at least T, found by adding from 4095 down.

Calculation (component thread), E the chunk exposure time of the image, M its measured value:

| Order | Condition | New exposure | Action |
|---|---|---|---|
| 1 | `AE_HOLD` on | none | `HELD` |
| 2 | M ≥ `AE_CLIP` | E / `AE_DESATURATION` | `DESATURATE` |
| 3 | \|M − `AE_TARGET`\| > `AE_BAND` × `AE_TARGET` | E × (`AE_TARGET` − `AE_BLACK`) / max(M − `AE_BLACK`, 1) | `ADJUST` |
| 4 | otherwise | none | `IN_BAND` |

Exposure limits, applied to a new exposure in this order; the limited flag is set when any changes it:

| Limit | Value |
|---|---|
| lower | the greater of `AE_EXPOSURE_MIN` and the camera's `ExposureTime` minimum read at capture start |
| upper | the least of `AE_EXPOSURE_MAX`, the camera's `ExposureTime` maximum read at capture start and, when `AcquisitionFrameRateEnable` read back on, 1 000 000 / `FRAME_RATE` µs |

Write rule:

- The new exposure is written when it differs from E and from the exposure last written in the sequence by more than 0.5 µs, and no failed write is being waited out; otherwise no write is made and the action stays.
- With a camera that applies a write two images later, the two images that follow a write still carry the earlier exposure E: on a scene without noise they give the same new exposure, which equals the one last written and is not written again. With noise they give a new exposure within the measurement noise of the one last written, which is written again when it differs by more than the 0.5 µs. Each is computed from its own chunk exposure, so no ratio is applied twice.
- The camera rounds an exposure (section 7); the chunk exposure time of a later image is the rounded value and the calculation uses it.
- One write is one WriteMem exchange of the `ExposureTime` register with a wait of the smaller of `ACK_TIMEOUT` and `AE_ACK_WAIT_MAX_MS`. A failed write adds one to `AeWritesFailed`, raises `AeExposureWriteFailed` once in the sequence, and leaves the exposure last written unchanged. No write is made for the `AE_WRITE_RETRY_IMAGES` images that follow it; they are measured and their action computed as before. The image after those tries again.
- `AeExposureWritten` is written after each acknowledged write. `AeImageExposure` is written with the chunk exposure time of each image handed to storage, with software auto-exposure on or off. The `ExposureTime` read-back channel is written at capture start only.
- With `SOFTWARE_AE` off: no measurement, no write, action `OFF`, measured value 0.

Convergence on a fixed scene with a two-image lag (measured value = black + k × exposure, limited to 4095; defaults of 5.2):

| Start exposure E | Images 0, 1 | Write after image 0 | Images 2, 3 | Write after image 2 | From image 4 |
|---|---|---|---|---|---|
| 8 times too long | saturated: `DESATURATE` (image 1: no write, equal to the last written) | E / 10 | 0.8 of the span from black to target: `ADJUST` | E / 10 × 1.25 | `IN_BAND` |
| 8 times too short | one eighth of the span: `ADJUST` (image 1: no write) | E × 8 | `IN_BAND` | none | `IN_BAND` |

A camera with a longer lag, or a write that fails, moves the columns right by the images it adds; a limit cut ends the approach at the limit with the limited flag.

## 4. Data Product Format

| Record / Container | Kind | ID | Type | Count |
|---|---|---|---|---|
| `Image` | container | 0 | records `Info` and `Pixels` | 1 per image |
| `Info` | record | 0 | `Blackfly.ImageInfo` | 1 |
| `Pixels` | record | 1 | `U8` array | image bytes of 3.13: no chunk data |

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
| `pixelFormat` | `Blackfly.PixelFormat` | pixel format of the pixel data: the format read back at capture start; the one record of the bits per sample |
| `pixelFormatCode` | `U32` | PFNC code of `pixelFormat`, from the leader |
| `blockId` | `U64` | camera block ID |
| `cameraTimestamp` | `U64` | camera timestamp, nanoseconds |
| `exposureTime` | `F64` | exposure time of the image's chunk data, µs |
| `gain` | `F64` | gain of the image's chunk data, dB |
| `aeAction` | `Blackfly.AeAction` | `OFF`, `IN_BAND`, `ADJUST`, `DESATURATE` or `HELD` (3.14) |
| `aeLimited` | `bool` | the new exposure of this image was cut to a limit |
| `measuredValue` | `U16` | measured value of the image; 0 with software auto-exposure off |
| `blackLevel` | `F64` | camera `BlackLevel` read back at capture start, percent |
| `aeBlack` | `F32` | `AE_BLACK` in use when the image was handled |

The fields are appended to the record in this order; the earlier fields keep their place. A reader of the product must use this record definition. A product of the earlier definition has a shorter `Info` record; a reader tells the two by the record's size in the container. No product was written with a record that held `storedBitDepth` and `tableCrc`.

`Pixels` holds the image bytes as received, in the camera's pixel format.

## 5. Commands, Parameters, Telemetry and Events

### 5.1 Commands

| Command | Arguments | Does |
|---|---|---|
| `DUMP_CONTROL_TRACE` | none | writes the control trace to a file |

### 5.2 Parameters

A parameter with no default is not written to the camera until it is set; the camera keeps its own value. Write order is the position of the feature's write in a capture start (3.7); the fixed rows of the Linear raw set-up table take no number here. Ranges are the camera's: it refuses a value outside its current limits.

| Parameter | Camera feature | Type | Unit | Default | Read-back channel | Write order |
|---|---|---|---|---|---|---|
| `THROUGHPUT_LIMIT` | `DeviceLinkThroughputLimit` | `U32` | bytes/s | 500000000 | `DeviceLinkThroughputLimit` | 16 |
| `BANDWIDTH_RESERVE` | `DeviceLinkBandwidthReserve` | `F64` | percent | — | `DeviceLinkBandwidthReserve` | 17 |
| `INDICATOR_MODE` | `DeviceIndicatorMode` | `IndicatorMode` | — | — | `DeviceIndicatorMode` | 18 |
| `PIXEL_FORMAT` | `PixelFormat` | `PixelFormat` | — | BayerRG12p | `PixelFormat` | 2 |
| `ADC_BIT_DEPTH` | `AdcBitDepth` | `AdcBitDepth` | — | Bit12 | `AdcBitDepth` | 1 |
| `ISP_ENABLE` | `IspEnable` | `bool` | — | false | `IspEnable` | 7 |
| `BINNING_HORIZONTAL_MODE` | `BinningHorizontalMode` | `BinningMode` | — | — | `BinningHorizontalMode` | 19 |
| `BINNING_VERTICAL_MODE` | `BinningVerticalMode` | `BinningMode` | — | — | `BinningVerticalMode` | 20 |
| `BINNING_HORIZONTAL` | `BinningHorizontal` | `U32` | — | — | `BinningHorizontal` | 21 |
| `BINNING_VERTICAL` | `BinningVertical` | `U32` | — | — | `BinningVertical` | 22 |
| `DECIMATION_HORIZONTAL` | `DecimationHorizontal` | `U32` | — | — | `DecimationHorizontal` | 23 |
| `DECIMATION_VERTICAL` | `DecimationVertical` | `U32` | — | — | `DecimationVertical` | 24 |
| `WIDTH` | `Width` | `U32` | pixels | — | `Width` | 25 |
| `HEIGHT` | `Height` | `U32` | pixels | — | `Height` | 26 |
| `OFFSET_X` | `OffsetX` | `U32` | pixels | — | `OffsetX` | 27 |
| `OFFSET_Y` | `OffsetY` | `U32` | pixels | — | `OffsetY` | 28 |
| `REVERSE_X` | `ReverseX` | `bool` | — | — | `ReverseX` | 29 |
| `REVERSE_Y` | `ReverseY` | `bool` | — | — | `ReverseY` | 30 |
| `TEST_PATTERN` | `TestPattern` | `TestPattern` | — | Off | `TestPattern` | 15 |
| `EXPOSURE_MODE` | `ExposureMode` | `ExposureMode` | — | — | `ExposureMode` | 31 |
| `SHUTTER_MODE` | `SensorShutterMode` | `ShutterMode` | — | — | `SensorShutterMode` | 32 |
| `EXPOSURE_AUTO` | `ExposureAuto` | `AutoMode` | — | Off | `ExposureAuto` | 12 |
| `EXPOSURE_TIME` | `ExposureTime` | `F64` | us | 1000.0 | `ExposureTime` | 33 |
| `TRIGGER_MODE` | `TriggerMode` | `TriggerMode` | — | — | `TriggerMode` | 34 |
| `TRIGGER_SOURCE` | `TriggerSource` | `TriggerSource` | — | — | `TriggerSource` | 35 |
| `TRIGGER_ACTIVATION` | `TriggerActivation` | `TriggerActivation` | — | — | `TriggerActivation` | 36 |
| `TRIGGER_OVERLAP` | `TriggerOverlap` | `TriggerOverlap` | — | — | `TriggerOverlap` | 37 |
| `TRIGGER_DELAY` | `TriggerDelay` | `F64` | us | — | `TriggerDelay` | 38 |
| `GAIN_AUTO` | `GainAuto` | `AutoMode` | — | Off | `GainAuto` | 13 |
| `GAIN` | `Gain` | `F64` | dB | 0.0 | `Gain` | 14 |
| `BLACK_LEVEL` | `BlackLevel` | `F64` | percent | 0.5 | `BlackLevel` | 11 |
| `BLACK_LEVEL_CLAMPING_ENABLE` | `BlackLevelClampingEnable` | `bool` | — | — | `BlackLevelClampingEnable` | 39 |
| `GAMMA_ENABLE` | `GammaEnable` | `bool` | — | false | `GammaEnable` | 3 |
| `GAMMA` | `Gamma` | `F64` | — | — | `Gamma` | 40 |
| `BALANCE_WHITE_AUTO` | `BalanceWhiteAuto` | `AutoMode` | — | Off | `BalanceWhiteAuto` | 4 |
| `BALANCE_RATIO_RED` | `BalanceRatio[Red]` | `F64` | — | 1.0 | `BalanceRatioRed` | 5 |
| `BALANCE_RATIO_BLUE` | `BalanceRatio[Blue]` | `F64` | — | 1.0 | `BalanceRatioBlue` | 6 |
| `AUTO_EXPOSURE_TARGET_GREY_VALUE_AUTO` | `AutoExposureTargetGreyValueAuto` | `TargetGreyValueAuto` | — | — | `AutoExposureTargetGreyValueAuto` | 41 |
| `AUTO_EXPOSURE_TARGET_GREY_VALUE` | `AutoExposureTargetGreyValue` | `F64` | percent | — | `AutoExposureTargetGreyValue` | 42 |
| `AUTO_EXPOSURE_LIGHTING_MODE` | `AutoExposureLightingMode` | `LightingMode` | — | — | `AutoExposureLightingMode` | 43 |
| `AUTO_EXPOSURE_METERING_MODE` | `AutoExposureMeteringMode` | `MeteringMode` | — | — | `AutoExposureMeteringMode` | 44 |
| `AUTO_EXPOSURE_EXPOSURE_TIME_LOWER_LIMIT` | `AutoExposureExposureTimeLowerLimit` | `F64` | us | — | `AutoExposureExposureTimeLowerLimit` | 45 |
| `AUTO_EXPOSURE_EXPOSURE_TIME_UPPER_LIMIT` | `AutoExposureExposureTimeUpperLimit` | `F64` | us | — | `AutoExposureExposureTimeUpperLimit` | 46 |
| `AUTO_EXPOSURE_GAIN_LOWER_LIMIT` | `AutoExposureGainLowerLimit` | `F64` | dB | — | `AutoExposureGainLowerLimit` | 47 |
| `AUTO_EXPOSURE_GAIN_UPPER_LIMIT` | `AutoExposureGainUpperLimit` | `F64` | dB | — | `AutoExposureGainUpperLimit` | 48 |
| `AUTO_EXPOSURE_GREY_VALUE_LOWER_LIMIT` | `AutoExposureGreyValueLowerLimit` | `F64` | percent | — | `AutoExposureGreyValueLowerLimit` | 49 |
| `AUTO_EXPOSURE_GREY_VALUE_UPPER_LIMIT` | `AutoExposureGreyValueUpperLimit` | `F64` | percent | — | `AutoExposureGreyValueUpperLimit` | 50 |
| `AUTO_EXPOSURE_EV_COMPENSATION` | `AutoExposureEVCompensation` | `F64` | — | — | `AutoExposureEVCompensation` | 51 |
| `AUTO_EXPOSURE_CONTROL_LOOP_DAMPING` | `AutoExposureControlLoopDamping` | `F64` | — | — | `AutoExposureControlLoopDamping` | 52 |
| `AUTO_EXPOSURE_CONTROL_PRIORITY` | `AutoExposureControlPriority` | `ControlPriority` | — | — | `AutoExposureControlPriority` | 53 |
| `AAS_ROI_ENABLE` | `AasRoiEnable[Ae]` | `bool` | — | — | `AasRoiEnable` | 54 |
| `AAS_ROI_OFFSET_X` | `AasRoiOffsetX[Ae]` | `U32` | pixels | — | `AasRoiOffsetX` | 55 |
| `AAS_ROI_OFFSET_Y` | `AasRoiOffsetY[Ae]` | `U32` | pixels | — | `AasRoiOffsetY` | 56 |
| `AAS_ROI_WIDTH` | `AasRoiWidth[Ae]` | `U32` | pixels | — | `AasRoiWidth` | 57 |
| `AAS_ROI_HEIGHT` | `AasRoiHeight[Ae]` | `U32` | pixels | — | `AasRoiHeight` | 58 |
| `BALANCE_WHITE_AUTO_PROFILE` | `BalanceWhiteAutoProfile` | `WhiteBalanceProfile` | — | — | `BalanceWhiteAutoProfile` | 59 |
| `BALANCE_WHITE_AUTO_DAMPING` | `BalanceWhiteAutoDamping` | `F64` | — | — | `BalanceWhiteAutoDamping` | 60 |
| `BALANCE_WHITE_AUTO_LOWER_LIMIT` | `BalanceWhiteAutoLowerLimit` | `F64` | — | — | `BalanceWhiteAutoLowerLimit` | 61 |
| `BALANCE_WHITE_AUTO_UPPER_LIMIT` | `BalanceWhiteAutoUpperLimit` | `F64` | — | — | `BalanceWhiteAutoUpperLimit` | 62 |
| `EXPOSURE_ACTIVE_MODE` | `ExposureActiveMode` | `ExposureActiveMode` | — | — | `ExposureActiveMode` | 63 |
| `COLOR_TRANSFORMATION_ENABLE` | `ColorTransformationEnable` | `bool` | — | false | `ColorTransformationEnable` | 9 |
| `RGB_TRANSFORM_LIGHT_SOURCE` | `RgbTransformLightSource` | `LightSource` | — | — | `RgbTransformLightSource` | 64 |
| `SATURATION_ENABLE` | `SaturationEnable` | `bool` | — | false | `SaturationEnable` | 10 |
| `SATURATION` | `Saturation` | `F64` | — | — | `Saturation` | 65 |
| `SHARPENING_ENABLE` | `SharpeningEnable` | `bool` | — | false | `SharpeningEnable` | 8 |
| `SHARPENING_AUTO` | `SharpeningAuto` | `bool` | — | — | `SharpeningAuto` | 66 |
| `SHARPENING` | `Sharpening` | `F64` | — | — | `Sharpening` | 67 |
| `SHARPENING_THRESHOLD` | `SharpeningThreshold` | `F64` | — | — | `SharpeningThreshold` | 68 |
| `DEFECT_CORRECT_STATIC_ENABLE` | `DefectCorrectStaticEnable` | `bool` | — | — | `DefectCorrectStaticEnable` | 69 |
| `DEFECT_CORRECTION_MODE` | `DefectCorrectionMode` | `DefectCorrectionMode` | — | — | `DefectCorrectionMode` | 70 |
| `FRAME_RATE_ENABLE` | `AcquisitionFrameRateEnable` | `bool` | — | true | `AcquisitionFrameRateEnable` | 71 |
| `FRAME_RATE` | `AcquisitionFrameRate` | `F64` | Hz | 1.0 | `AcquisitionFrameRate` | 72 |
| `ACK_TIMEOUT` | none: longest wait for the acknowledgement of one control command | `U32` | ms | 1000 | | |
| `IMAGE_TIMEOUT` | none: longest time without an image while capturing | `U32` | ms | 5000 | | |
| `AUTO_POWER` | none: auto power, `OFF` or `ON`; on, each capture start requests power on for the slot and looks for the camera for up to `POWER_ON_WAIT` | `Fw.On` | — | OFF | `AutoPower` | |
| `POWER_ON_WAIT` | none: longest time a capture start with `AUTO_POWER` on looks for a camera that does not answer, 0 to 60; 0 gives one try | `U32` | s | 10 | `PowerOnWait` | |
| `SOFTWARE_AE` | none: software auto-exposure, `OFF` or `ON`, applied at capture start | `Fw.On` | — | OFF | | |

Software auto-exposure (identifiers 0x84 to 0x8E; each applies from the next image measured):

| Parameter | Meaning | Type | Default | Range; a value outside is ignored | Value-in-use channel |
|---|---|---|---|---|---|
| `AE_FRACTION` | share of the counted samples at or above the measured value | `F32` | 0.01 | above 0.0, to 1.0 | `AeFraction` |
| `AE_TARGET` | sample value the measured value is driven to | `F32` | 3693.5 | above `AE_BLACK` in use, to 4095, and below `AE_CLIP` in use unless that is 4095 | `AeTarget` |
| `AE_BAND` | share of the target within which the exposure is left alone | `F32` | 0.05 | 0.0 to 1.0 | `AeBand` |
| `AE_CLIP` | measured value at or above which the image counts as saturated | `U16` | 4095 | above `AE_TARGET` in use, to 4095 | `AeClip` |
| `AE_DESATURATION` | divisor of the exposure time after a saturated image | `F32` | 10.0 | above 1.0 | `AeDesaturation` |
| `AE_BLACK` | sample value of a dark image | `F32` | 20.0 | 0.0 to below `AE_TARGET` in use | `AeBlack` |
| `AE_EXPOSURE_MIN` | least exposure time written, µs; below the camera's minimum the camera's minimum is used | `F64` | 0.0 | 0.0 or more, at or below `AE_EXPOSURE_MAX` in use | `AeExposureMin` |
| `AE_EXPOSURE_MAX` | greatest exposure time written, µs | `F64` | 100000.0 | at or above `AE_EXPOSURE_MIN` in use | `AeExposureMax` |
| `AE_WINDOW` | offset and size of the part of the image counted; width or height 0 is the whole image | `Blackfly.AeWindow` | whole image | inside the read-back image, whenever one is held for the current start or capture; otherwise checked at capture start (3.7) | `AeWindowInUse` |
| `AE_STEP` | step between counted samples along rows and columns | `U32` | 1 | odd, 1 or more | `AeStep` |
| `AE_HOLD` | `ON`: images are measured and no exposure time is written | `Fw.On` | OFF | `OFF`, `ON` | `AeHold` |

A not-a-number value is outside every range. Two values that bound each other (`AE_TARGET` with `AE_BLACK` and `AE_CLIP`, the two exposure limits) are checked against the value in use of the other when set by command, so they are changed one at a time, in the order that keeps each step in range; at startup they are checked as one set (3.6).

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
| `AeMeasuredValue` | `U16` | measured value of the last image measured |
| `AeLastAction` | `Blackfly.AeAction` | action for the last image handed to storage |
| `AeLimited` | `bool` | limited flag of that action |
| `AeExposureWritten` | `F64` | exposure time last written by software auto-exposure, µs; 0 from a capture start until the first write |
| `AeWritesFailed` | `U32` | exposure writes refused or not acknowledged, since startup |
| `AeImageExposure` | `F64` | chunk exposure time of the last image handed to storage, µs |
| `AutoPower` | `Fw.On` | value in use of `AUTO_POWER`: the one the next capture start takes |
| `PowerOnWait` | `U32` | value in use of `POWER_ON_WAIT`: the one the next capture start takes, s |
| `AeFraction`, `AeTarget`, `AeBand`, `AeClip`, `AeDesaturation`, `AeBlack`, `AeExposureMin`, `AeExposureMax`, `AeWindowInUse`, `AeStep`, `AeHold` | as the parameter | value in use of each Software auto-exposure table parameter (5.2) |

Each Parameters table feature also has a read-back channel of the parameter's type, named in that table and written after each capture start.

All channels are written on change.

### 5.4 Events

| Event | Severity | Raised when |
|---|---|---|
| `CaptureStarted` | `ACTIVITY_HI` | capture start succeeded |
| `CaptureStopped` | `ACTIVITY_HI` | capture stop succeeded |
| `CaptureStartIgnored` | `WARNING_LO` | start request while capturing or while a start is running |
| `CaptureStopIgnored` | `ACTIVITY_LO` | stop request while not capturing |
| `CameraOpenFailed` | `WARNING_HI` | the transport could not be opened |
| `CameraIdentityMismatch` | `WARNING_HI` | an identity register differs |
| `ControlFailed` | `WARNING_HI` | a control exchange of a capture start step failed |
| `ParameterRefused` | `WARNING_HI` | a parameter write was not acknowledged with success |
| `ParameterLocked` | `WARNING_LO` | a parameter was skipped: its feature is locked or the camera does not have it |
| `CaptureStartNotAcknowledged` | `WARNING_HI` | `AcquisitionStart` failed or timed out |
| `ImageTimeout` | `WARNING_HI` | no image for `IMAGE_TIMEOUT` |
| `CameraDisconnected` | `WARNING_HI` | the transport reported a disconnect while capturing |
| `StreamFailed` | `WARNING_HI` | stream error or out-of-step transfer |
| `CaptureStopFailed` | `WARNING_HI` | `AcquisitionStop` failed or timed out, or the reader did not park |
| `ImageDiscarded` | `WARNING_LO`, throttle 10 | an image failed a check |
| `ImagesDroppedNoBuffer` | `WARNING_LO`, throttle 10 | images arrived with no buffer |
| `ChunkDataMissing` | `WARNING_HI`, throttle 10 | the first image of a sequence discarded for its chunk data and every `CHUNK_DISCARD_REPORT_IMAGES`-th after it; states slot, sequence and count |
| `ReadBackUnknown` | `WARNING_LO` | a read-back value has no table entry |
| `ControlTraceDumped` | `ACTIVITY_HI` | trace file written |
| `ControlTraceDumpFailed` | `WARNING_HI` | trace file not written |
| `PayloadTooLarge` | `WARNING_HI` | the image bytes of the read-back width, height and pixel format exceed the largest image configured |
| `CaptureStartAbandoned` | `ACTIVITY_HI` | a stop request ended a running capture start |
| `PowerOnRequestFailed` | `WARNING_HI` | the power-on call of a capture start returned a status other than `OP_OK` (refused, or a failure of the line); the start goes on |
| `CameraPowerWait` | `ACTIVITY_HI` | first failed try of a capture start with `AUTO_POWER` on and a wait above 0: the start looks for the camera for up to `POWER_ON_WAIT` |
| `SoftwareAeFormat` | `WARNING_HI` | capture start with software auto-exposure on and a format that is not 12-bit |
| `FixedFeatureUnavailable` | `WARNING_HI` | the camera reports a fixed row of the Linear raw set-up table unavailable |
| `SlotParameterIgnored` | `WARNING_LO` | a Software auto-exposure table value or a `POWER_ON_WAIT` value outside its range; for `AE_WINDOW` the value shown is the first member outside the image, in the order offsetX, offsetY, width, height |
| `AeWindowOutsideImage` | `WARNING_LO` | the metering window is not inside the image at a capture start |
| `AeExposureWriteFailed` | `WARNING_LO` | first failed exposure write of software auto-exposure in a sequence |

The throttles are cleared at each capture start.

## 6. Example Uses

```mermaid
sequenceDiagram
    participant CC as Coordinator
    participant CM as CameraManager
    participant CAM as Camera
    participant IS as Product store
    participant IC as Catalog
    participant PWR as Power request
    CC->>CM: captureIn(start, sequence)
    opt AUTO_POWER on
        CM->>PWR: powerOnOut(HIGH)
        PWR-->>CM: status
        loop until the camera answers or POWER_ON_WAIT has passed
            CM->>CAM: open, identity read
        end
    end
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
| Camera switched off while the slot is idle (power off at a shutdown, with a real switch) | no event while idle, since an idle slot makes no exchange; the next capture start faults the slot (`ControlFailed` when the transport was open, `CameraOpenFailed` when not; REQ-CamMgr-010, REQ-CamMgr-020, REQ-CamMgr-040) and a later start tries again (REQ-CamMgr-021). With `AUTO_POWER` on the next capture start asks for power and waits for the camera (3.7); the component never asks for power off and has no power input |
| Exposure write during capture | the camera applies it about two images later; the calculation of 3.14 uses each image's own chunk exposure, so the lag adds images and no overshoot |
| Exposure write not acknowledged within `AE_ACK_WAIT_MAX_MS` | counted as failed although the camera may still apply it; `AeImageExposure` and the next products' chunk exposure show what the camera did. The ten images after it get no write |
| `ACK_TIMEOUT` above 100 ms | does not lengthen the wait of an exposure write during capture: a longer wait would break the 1500 ms of a capture stop (REQ-CamMgr-043) |
| Full-resolution BayerRG16 | 48 944 000 image bytes: above the largest image of the LDC deployment, the slot faults at capture start |
| `powerOnOut` not connected | a deployment without switched camera power: no call; with `AUTO_POWER` on the start still looks for the camera for `POWER_ON_WAIT` |
| Wait without a power write | the start waits for the camera whether or not the power request changed anything: the owner of the power request, not this component, knows whether the line was written |
| `POWER_ON_WAIT` shorter than the camera's start time | the slot faults with `CameraOpenFailed`; the next capture start finds the camera. A camera reset by `DeviceReset` answered control after 3.6 s on the bench; the time from power on is not measured |
| Camera switched off after a capture | the transport stays open after a stop; the next start with `AUTO_POWER` on finds its first write unanswered, closes the transport and looks for the camera as at any wait. With `AUTO_POWER` off that start faults with `ControlFailed` |
| Power request refused | `PowerOnRequestFailed` and the wait in force: a camera already powered still starts |
| Auto power on a slot with no camera fitted | every capture start takes `POWER_ON_WAIT` to fault, with one `CameraPowerWait`; other slots are not delayed |
| `POWER_ON_WAIT` set during a wait | acts from the next capture start |
| `SharpeningEnable` with the defaults | the camera reports it unavailable in a Bayer format with `IspEnable` off: each capture start with the defaults passes it over with one `ParameterLocked` and counts it in `ParametersLocked` (REQ-CamMgr-011) |
| Ignored slot parameter value | stays the parameter's stored value and is saved by a parameter save; it is checked again at each startup. The value-in-use channel is the truth: set the parameter again with a value in range before saving |
| Software auto-exposure at the frame-period limit | the camera's resulting rate falls below `FRAME_RATE` (9.83 Hz at 10 with a 100 ms exposure), inside the 5 percent of REQ-CamMgr-034 |
| A slot that discards every image | stays `CAPTURING`: a discarded frame is an image for the image timeout. Operations see `ImagesDiscarded` rising with `ImagesStored` still; `ImageDiscarded` is raised for the first ten. When the cause is the chunk data (a camera that sends none loses every image), `ChunkDataMissing` (`WARNING_HI`) names the slot at the first image and at every 100th after it, ten times per sequence; the slot is not faulted |
| Chunk layout | taken from the camera's device description and the payload sizes read on the camera; not yet seen on a stream of the camera with the two chunks on. A different layout discards every image with reason `CHUNK_DATA` |
| `LUTEnable` | its register is not in the generated register table of this revision; the table generator must take it from the device description before the fixed row can be written |
| Which slots have a camera | the deployment and the coordinator's enabled-slot set; a slot without one is faulted at each capture start (3.11) |
| `IMAGE_TIMEOUT` not above the frame period | operations; the slot faults per REQ-CamMgr-018 |
| Memory taken inside `libusb` calls | `libusb`; the component's own code takes none after `configure` |
| Camera feature value the camera refuses | reported and faults the slot; no range table is kept in flight software |

## 8. Unit-test list

Component tests run the component against a scripted transport that implements `CameraTransport`.
Transport tests run `SocketTransport` against a scripted socket peer in the test, and `UsbTransport` against a scripted `UsbCalls` table.
The scripted transport releases one transfer per test step, so the stream reader's progress is set by the test.


Component tests of the chunk data, software auto-exposure and auto power design (hand-maintained, outside the derived table):

| Test | Description | Requirements |
|---|---|---|
| SetUpOrder | With no parameter set, the control trace of a start holds the writes of the Linear raw set-up table in its order and at its values, before every other parameter write; with `GAIN` set, the same order with the set value. | REQ-CamMgr-056, REQ-CamMgr-057 |
| FixedRowFaults | `LUTEnable`, `ChunkModeActive` and each `ChunkEnable`, reported unavailable and, in turn, refused, fault the slot with `FixedFeatureUnavailable` or `ParameterRefused`; no acquisition start. | REQ-CamMgr-058, REQ-CamMgr-010 |
| SetUpFeatureMissing | A parameter row of the set-up table the camera does not have is passed over with `ParameterLocked`, and the start captures. | REQ-CamMgr-011 |
| ChunkValues | Three frames with distinct exposure and gain chunks give products whose `exposureTime` and `gain` equal them; chunk order swapped gives the same. | REQ-CamMgr-059, REQ-CamMgr-024 |
| ChunkStripped | The `Pixels` record of each product has the image bytes and equals the image part of the payload, for BayerRG8, BayerRG12p and BayerRG16, at image sizes that end inside and at the edge of a transfer. | REQ-CamMgr-060, REQ-CamMgr-023 |
| ChunkDiscard | A payload without the exposure chunk, without the gain chunk, with a chunk length beyond the chunk bytes, with a wrong image chunk length and with nine chunks is discarded with reason `CHUNK_DATA`, counted once in `ImagesDiscarded`; the next frame is stored. | REQ-CamMgr-027 |
| ChunkDataMissing | A frame discarded for its width raises no `ChunkDataMissing`. Of 1001 frames without the exposure chunk the 1st, 101st to 901st raise it with the slot, the sequence and the count 1, 101 to 901 (ten events), the 1001st does not; `ImageDiscarded` stays at ten, the slot stays `CAPTURING`, a good frame after them is stored and 100 more such frames after it, the 1101st among them, raise no event (the throttle is not opened by a stored frame). In the next sequence the first such frame raises it with count 1; a good frame is stored; the second such frame raises none (the count is not restarted by a stored frame). | REQ-CamMgr-105 |
| ImageTooLarge | Image bytes one above the largest image fault the slot with `PayloadTooLarge` for each of the three formats; equal image bytes capture although the payload size, with its chunk bytes, is larger. Chunk bytes above `CHUNK_BYTES_MAX` fault with `ControlFailed`. | REQ-CamMgr-047 |
| AeOff | With `SOFTWARE_AE` off, no exposure write follows `AcquisitionStart`, action `OFF`, measured value 0. | REQ-CamMgr-090 |
| AeStartSetUp | With `SOFTWARE_AE` on and `EXPOSURE_AUTO`, `GAIN_AUTO` set to Continuous, the start writes both features Off; with BayerRG8 it faults with `SoftwareAeFormat`. | REQ-CamMgr-068, REQ-CamMgr-069 |
| AeMeasuredValue | Known images give the measured value computed by the test's own count: fraction 0.01, 1.0 and one so small that the threshold is 1; a window; steps 1 and 3; BayerRG12p and BayerRG16; each product records it. | REQ-CamMgr-067, REQ-CamMgr-070, REQ-CamMgr-071 |
| AeDesaturate | A measured value at the clip gives one write of the chunk exposure divided by the divisor and `DESATURATE`. | REQ-CamMgr-072 |
| AeAdjust | Measured values above and below the band give one write by the formula, with a measured value at and below black using the divisor 1; `ADJUST`. | REQ-CamMgr-073 |
| AeInBand | Measured values at both edges of the band and at the target give no write and `IN_BAND`. | REQ-CamMgr-074 |
| AeLimits | A new exposure below the lower limit, above `AE_EXPOSURE_MAX`, above the camera's maximum, and above the frame period with the frame-rate control on is written at the limit with the flag set; with the control off the frame period does not limit. | REQ-CamMgr-075 |
| AeNoEqualWrite | A new exposure equal to the chunk exposure, and one equal to the last written, give no write. | REQ-CamMgr-076 |
| AeHold | With `AE_HOLD` on every image is measured, none gives a write, action `HELD`; set during capture it acts from the next image. | REQ-CamMgr-077, REQ-CamMgr-080 |
| AeParameterRanges | Each Software auto-exposure table parameter at each edge of its range is taken and shown in its channel; one step outside raises `SlotParameterIgnored` and the channel stays; not-a-number is ignored. | REQ-CamMgr-078, REQ-CamMgr-087 |
| AeWindowOutside | A window beyond the image at a capture start raises `AeWindowOutsideImage` and the measured value is that of the whole image; a window set outside the image during capture, or between the read-back and the acquisition start, is ignored, and the reader counts no sample outside the image. | REQ-CamMgr-079, REQ-CamMgr-078 |
| AeParameterDuringCapture | A target changed during capture changes the calculation of the next frame; `EXPOSURE_TIME` changed during capture is not written. | REQ-CamMgr-080, REQ-CamMgr-007 |
| AeWriteFails | A refused exposure write and one with no acknowledgement within the wait each add one to `AeWritesFailed`; three failures in a sequence raise one `AeExposureWriteFailed`; frames are stored, the ten frames after a failure give no write and the eleventh gives one; a new sequence raises the event again, and the first frame of a sequence that follows one ended on a failed write gives a write, also of the value the sequence before wrote last. | REQ-CamMgr-081, REQ-CamMgr-082, REQ-CamMgr-093 |
| AeWriteWaitBounded | With `ACK_TIMEOUT` 1000 and a silent camera, an exposure write returns within `AE_ACK_WAIT_MAX_MS` plus one control write, and a stop received during it is answered within 1500 ms. | REQ-CamMgr-081, REQ-CamMgr-043 |
| AeWriteFailsSustained | 100 frames at 10 per second with a control channel that acknowledges no exposure write: one write in every eleven images, each image measured and stored with its action, every ping answered, no tick dropped, one `AeExposureWriteFailed`. | REQ-CamMgr-081, REQ-CamMgr-082, REQ-CamMgr-093, REQ-CamMgr-044 |
| AeParameterLoad | A saved exposure minimum above the default maximum with a saved maximum above it, and a saved target below the default black with a saved black below it, are all taken at startup; a saved pair out of range together keeps both defaults with `SlotParameterIgnored` for each. | REQ-CamMgr-091, REQ-CamMgr-078 |
| ParameterCheckThread | A parameter set from another thread while frames are handled changes the value in use only in a handler of the component thread; with the queue full the value is still taken at the next handler; an `AE_WINDOW` set followed at once by a start request, no tick between, is the window of that sequence. | REQ-CamMgr-080, REQ-CamMgr-078 |
| SampleValue | BayerRG12p byte triples and BayerRG16 values with every low nibble give the 12-bit values of REQ-CamMgr-088 in the measured value; a BayerRG16 value of 16 n + 15 gives n. | REQ-CamMgr-088 |
| PayloadSizeRange | A read-back `PayloadSize` one below the image bytes, and one more than `CHUNK_BYTES_MAX` above them, fault the slot with `ControlFailed`; equal to the image bytes plus `CHUNK_BYTES_MAX` the start goes on. | REQ-CamMgr-089 |
| GeometryRefused | A read-back width of 65536, a height of 65536, a size whose image bytes wrap in 64 bits, and an odd width in BayerRG12p each fault the slot with `ControlFailed`, status `MALFORMED`, at the address of the feature, with no acquisition start; an odd width in BayerRG8 and BayerRG16, 65535 on either side in BayerRG8 and 65534 wide in BayerRG12p capture. | REQ-CamMgr-060, REQ-CamMgr-089 |
| AeConvergence | A scripted camera whose image is black + k × exposure, limited to 4095, and that applies a write two images later: from 8 times too long and 8 times too short the measured value is in the band by image 9 and for 20 images after, with at most two writes (the scene has no noise), and no image that carries a written exposure has a measured value past the target by more than the band. | REQ-CamMgr-083, REQ-CamMgr-076 |
| AeTelemetry | After each frame the four channels equal the action, flag, measured value and last write of the products, and `AeImageExposure` the chunk exposure of the last product, also with software auto-exposure off; `ExposureTime` keeps its capture start value. | REQ-CamMgr-084, REQ-CamMgr-085, REQ-CamMgr-092 |
| ExtendedMetadata | The metadata record holds black level read back and `AE_BLACK` in use, and has no member after `aeBlack`. | REQ-CamMgr-024 |
| RawUnchanged | BayerRG8, BayerRG12p and BayerRG16 frames of a known pattern are stored byte-equal, with the read-back pixel format and its code, with software auto-exposure off and on. | REQ-CamMgr-023, REQ-CamMgr-060 |
| AutoPowerOffNoCall | With `AUTO_POWER` off a start with a camera and one without make no call of `powerOnOut`; the one without faults after one open. | REQ-CamMgr-094, REQ-CamMgr-100 |
| AutoPowerCall | With `AUTO_POWER` on each of three starts calls `powerOnOut` once with `HIGH`, before the first transport call; no call with `LOW` in the whole test, stop and fault included. | REQ-CamMgr-094, REQ-CamMgr-095 |
| AutoPowerNotConnected | With `powerOnOut` not connected and `AUTO_POWER` on: no call, no assertion, and the start looks for a camera that appears after 2 s and captures. | REQ-CamMgr-102, REQ-CamMgr-096 |
| PowerWaitCameraAppears | Transport stand-in that fails the open for 3 s, then opens: `CameraPowerWait` once, tries no closer than `POWER_RETRY_MS` and each at most one tick after it is due, at a 100 ms and at a 1000 ms tick, then `CaptureStarted` and products. The same with an open that succeeds and identity reads that end as `TIMEOUT`, and as `DISCONNECTED`, for 3 s. Ten ticks dropped during the wait do not change its length. | REQ-CamMgr-096, REQ-CamMgr-103 |
| PowerWaitCameraLostWhileIdle | Capture, stop, stand-in disconnected with the transport left open, start with `AUTO_POWER` on: the first write fails, the transport is closed, `CameraPowerWait`, tries, and capture when the stand-in returns; with `AUTO_POWER` off the same start faults with `ControlFailed`. | REQ-CamMgr-096, REQ-CamMgr-040 |
| PowerWaitExpires | Open that never succeeds, `POWER_ON_WAIT` 2: no try begins after 2 s, the slot faults with `CameraOpenFailed` within 2 s plus 2100 ms plus one tick; identity reads that never answer fault with `ControlFailed` within the same time; `POWER_ON_WAIT` 0 faults after one try, in the handler of the try, with no `CameraPowerWait`. | REQ-CamMgr-103, REQ-CamMgr-020 |
| PowerWaitClockFails | On Linux and Darwin the request time and the time of the last try are of the monotonic clock: each has a difference to a time of that clock and none to one of the system time (`Os::RAWTIME_REALTIME`). With the slot in the Power-on wait of 60 s and the request time moved two hours on, beyond what the clock difference can state, the next tick faults the slot with `CameraOpenFailed`, and no further try begins. | REQ-CamMgr-103 |
| PowerRefused | `powerOnOut` returning `INVALID_MODE`, then `NOT_OPENED`: `PowerOnRequestFailed` with the status each time, and the start waits and captures as in PowerWaitCameraAppears; `UNKNOWN_ERROR` the same. | REQ-CamMgr-097 |
| PowerWaitStop | A stop request during the wait, also one that arrives while an open is awaited: `CaptureStartAbandoned` and an idle report within 1500 ms, no later try, no call of `powerOnOut`. | REQ-CamMgr-098 |
| PowerWaitThread | During a wait of 5 s with opens that take `OPEN_WAIT_MAX_MS` each, at a 100 ms tick and a queue of 32: at most one `startStep` is queued at any time, no tick or ping is dropped, every ping is answered and `DUMP_CONTROL_TRACE` accepted within 1500 ms. | REQ-CamMgr-099, REQ-CamMgr-049 |
| PowerWaitNoRetryAfterAnswer | With `AUTO_POWER` on, an identity mismatch, an acknowledgement with an error status, a refused parameter, and a timeout after the first answer each fault the slot at once; a start that waited 3 s for its camera and then meets exchanges answered after 900 ms ends with `ControlFailed` `TIMEOUT` once the waits after the first answer pass 10 s. | REQ-CamMgr-096, REQ-CamMgr-010, REQ-CamMgr-046 |
| PowerWaitOtherSlot | Two instances, one with a camera and one whose camera never answers, both with `AUTO_POWER` on, started together: the first captures at its usual time and the second alone faults after its wait. | REQ-CamMgr-103 |
| PowerParameterChannels | `AUTO_POWER` and `POWER_ON_WAIT` set by command show in `AutoPower` and `PowerOnWait`; `POWER_ON_WAIT` 0 and 60 are taken, 61 raises `SlotParameterIgnored` and the channel stays; a saved 61 gives the default at startup; `POWER_ON_WAIT` and `AUTO_POWER` set during a wait do not change that wait. | REQ-CamMgr-087, REQ-CamMgr-101, REQ-CamMgr-104 |

Component tests of the earlier design, kept (hand-maintained, outside the derived table); `ImageProduct`, `ImageMetadata` and `DiscardWrongSize` take frames with chunk data (`PayloadTooLarge` of the earlier design is `ImageTooLarge` of the table above):

| Test | Description | Requirements |
|---|---|---|
| StartupIdle | After startup the state is idle and the transport saw no call. | REQ-CamMgr-038 |
| BackendChannel | The backend channel shows the transport configured, for both transports. | REQ-CamMgr-001 |
| StartCaptures | A start request runs the eight steps in table order over several `startStep` messages, ends with the `AcquisitionStart` write and reports capturing. | REQ-CamMgr-012, REQ-CamMgr-016 |
| StartStopsRunningCamera | The first writes after the identity reads are `AcquisitionStop` and the stream enable clear, before any parameter. | REQ-CamMgr-039 |
| StartChannels | After a start, `Sequence`, `CameraSerial`, `PayloadSize` and `ResultingFrameRate` equal the request and the scripted registers. | REQ-CamMgr-008, REQ-CamMgr-016 |
| StartBudget | A camera answering each exchange after 900 ms ends the start with `ControlFailed` `TIMEOUT` once waits pass 10 s. | REQ-CamMgr-046 |
| StartSlices | With each exchange answered after 35 ms, one after 1000 ms, and the first 40 control writes taking 100 ms each, no `startStep` message uses more than 1350 ms (answer waits measured in the transport stand-in plus real time), and a ping sent during the start is answered before the start ends. | REQ-CamMgr-049 |
| StartStepResent | A `startStep` message refused by a full queue is sent again at the next tick and the start completes; the same for the `ARM` message: with no frame the slot then faults at tick N + 1 after the `ARM` step. | REQ-CamMgr-046, REQ-CamMgr-018 |
| StopDuringStart | A stop request during a start makes no further exchange, closes the transport, raises `CaptureStartAbandoned` and reports idle; with the stop sent at the beginning of a slice of 1350 ms, the idle report comes within 1500 ms of the request. | REQ-CamMgr-048 |
| AckWaitCapped | With `ACK_TIMEOUT` 5000 a silent camera ends the exchange after 1000 ms; with 400, after 400 ms. | REQ-CamMgr-045 |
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
| StartWhileCapturing | A second start request raises the warning and sends the camera nothing. A start request during a running start, and one during a Power-on wait, raise the warning, make no call of `powerOnOut` and leave the tries and the expiry time unchanged. | REQ-CamMgr-014 |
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
| RandomCapture | Under random requests, frames, ticks and faults (500 steps from a fixed seed, 500 from a time seed, the time seed printed in every run; 10 of 26 draws are ticks and 8 a flat image), with software auto-exposure on and auto power off, flat images at random levels and exposure times, refused exposure writes and frames with damaged chunk bytes: the action, the limited flag and the exposure writes of every product are those of a model of 3.14 written in the test (each action, a write, a refused write and an image passed over after one occur in the steps of the fixed seed); the state follows the diagram of 3.4, including the image timeout, which the fixed seed reaches, as it reaches a tick at the limit that does not fault; the index equals the products sent in the sequence; at most one buffer is armed and one requested; every buffer received is sent or returned. | REQ-CamMgr-012, REQ-CamMgr-016, REQ-CamMgr-021, REQ-CamMgr-026 |
| CheckerFixtures | The checkers of CM-1 and CM-2 (`cm_check.py`) pass their good fixture and fail each bad one: 12 known answers. Needs `python3` on the test machine. | none (test equipment) |
| SocketConnectBounded | An open to a far end that listens and accepts no connection fails after `SOCKET_HELLO_WAIT_MS` (1000 ms), not later than 400 ms after it; a RESET record that cannot be sent is reported. | REQ-CamMgr-046 |
| StartAbandonedReaderBusy | A start stopped while the reader of an earlier capture has not parked does not close the transport; the next start closes it, opens it and captures. | REQ-CamMgr-048 |
| GeometryNotRead | A start in which the width cannot be read back fails with `ControlFailed` at the width address, and `AcquisitionStart` is not written. | REQ-CamMgr-010 |
| DropsHoldTimeout | While frames arrive and are dropped for lack of a buffer the image timeout is not raised; it is raised after the frames end. | REQ-CamMgr-018 |

Coverage target: 95 percent of lines of the component, the layers, `SocketTransport` and `UsbTransport`. Not counted in the figure: `UsbCallsLibusb.cpp` (188 lines, the component's own calls into `libusb`; 0 percent unit coverage) and `RegisterTableData.cpp` (generated constant data). `CameraManagerParams.cpp` is generated and counted; `docs/coverage/lines.txt` gives the figure with and without it. No unit test runs the component with the USB3 back end selected; `UsbTransport` is tested by itself over a scripted call table. `UsbCallsLibusb.cpp` and the `libusb` library are covered on a camera by `CM-1` and the system tests (target there: 75 percent of `UsbTransport` lines). REQ-CamMgr-003 is also inspected: the table is regenerated from the device description and compared. REQ-CamMgr-042 is inspected: no allocation call is reachable after `configure`. REQ-CamMgr-043: the unit test shows the sum of the scripted waits; real time is shown by L2-1 and L2-19, whose bound is the system's 2 s. The component tests are run at a tick period of 100 ms unless the test names another; `ImageTimeoutAtTickPeriods` runs both periods. REQ-CamMgr-051 is shown by `SlotRange` and, for slots 10 and 11 in the deployment, by L2-1.

## 9. Tests

`CM` tests are component tests run in development. `CM-1` to `CM-3` run on one slot with a camera and one socket slot; their code and commands are in `test/component/README.md`; they need a camera and are run where the cameras are. `L` tests are system tests of the deployment's plan, run by the project campaign.

| Test | Description | Requirements |
|---|---|---|
| CM-1 | Control traces of a USB3 slot and a socket slot agree in command, address, status and length, and the captured USB bytes of the USB3 slot parse as GenCP 1.0 and USB3 Vision 1.0. | REQ-CamMgr-001, REQ-CamMgr-002, REQ-CamMgr-032 |
| CM-2 | Each socket slot's stored image equals the image sent to it. | REQ-CamMgr-001, REQ-CamMgr-023 |
| CM-3 | Start time, resident memory per slot and processor time per image are recorded for a USB3 slot at 15 frames per second and a socket slot at 1 frame per second, with `schedIn` driven every 100 ms. Passes when, on a USB3 slot whose serial string no device carries and with every other bench camera on the bus, each of 20 capture start requests is answered with `CameraOpenFailed` and a faulted report within 1500 ms and a ping sent with each is answered within 1500 ms; and when, in each of 20 starts of the fitted camera with every bench camera on the bus, the open takes under 500 ms and the clear-halt under 150 ms. | REQ-CamMgr-046, REQ-CamMgr-020, REQ-CamMgr-049, REQ-CamMgr-055 |

`CM-4` to `CM-10` need no camera: they run one `CameraManager` per slot on the socket transport against the camera simulator program (`blackfly-camsim`), in the unit-test executable (`test/ut/SimTests.cpp`). Each product goes into a buffer of a `Svc::BufferManager` and through `Svc::DpWriter` to a file; a compressed RAW product is made of each (the records of the RAW product in a container marked for compression, written through `Svc::DpCompressProc` and `Svc::DpZLibCompressor`). `test/component/ground_check.py` reads both files with the ground package `ldc_ground` and compares them with the bytes the simulator logged as sent (its frame log and `IMAGE` lines).

| Test | Description | Requirements |
|---|---|---|
| CM-4 | BayerRG12p, BayerRG8 and BayerRG16 products of the `default`, `ramp`, `noise` and `flat` scenes at three sizes (for every product of the `ramp` and `flat` scenes the ground check works the samples out itself from the scene, exposure time, gain and black level, and the test requires that count): read on the ground, the pixel bytes of the RAW and of the compressed RAW product equal the bytes sent, the mosaic equals the samples unpacked by the layout of the pixel format, and slot, sequence, index, geometry, format, block ID, camera timestamp, exposure time and gain equal those of the simulator. Where zlib shortens the data the compressed file is the shorter. | REQ-CamMgr-023, REQ-CamMgr-060, REQ-CamMgr-062 |
| CM-5 | The same for six full-size (5320 by 4600) BayerRG12p products of three scenes; at least one of them has its samples computed on the ground from the scene. | REQ-CamMgr-023, REQ-CamMgr-060 |
| CM-6 | Software auto-exposure on the simulator's flat scene, started at eight times and at one eighth of the exposure of the target: from the tenth image the measured value is within the band and the exposure within 6 percent of the scene's; the exposure and gain of each product are those the simulator applied to that image. | REQ-CamMgr-083, REQ-CamMgr-084 |
| CM-7 | With `AUTO_POWER` on and the simulator started 2.5 s after the power request: one request, pings answered during the wait, capture starts and stores. With no simulator: faulted once `POWER_ON_WAIT` has passed, not before; with `AUTO_POWER` off, faulted at once with no request. | REQ-CamMgr-094, REQ-CamMgr-096, REQ-CamMgr-099, REQ-CamMgr-103 |
| CM-8 | With another client holding the simulator the start is refused and the slot faults; with `AUTO_POWER` on the start waits, the other client leaves, and the capture starts and stores. | REQ-CamMgr-096 |
| CM-9 | Twelve slots, each on its own thread and simulator: every slot stores; one simulator is ended and its slot alone faults; 25 products of each of the eleven others read on the ground as in CM-4. | REQ-CamMgr-001, REQ-CamMgr-023 |
| CM-10 | On the socket transport, full-size BayerRG12p at 10 images per second for 60 s (`CM_RATE_SECONDS`): at least 9.5 products per second, block IDs continuous, none dropped or discarded. Not run by default (`DISABLED_SimFullRate`); a figure of the machine it runs on, to be read on a build without sanitizers. | REQ-CamMgr-086 |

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

REQ-CamMgr-086 and the `Integration Test` of the chunk data, software auto-exposure and auto power requirements are the system tests of the deployment's plan for the 12-bit rate, RAW content, software auto-exposure and auto power; the table above takes their rows when the plan is rendered. Limits of the system tests: the 1500 ms of REQ-CamMgr-043 for one slot is shown by unit test `StopBounded`, and L2-1 and L2-19 show the stop at the coordinator within the system's 2 s; L3-2 shows that a start ends, its 10 s budget is unit test `StartBudget`; L5-2 shows the acknowledgement timeout through `ControlFailed` of the first exchange of the start, and judges the time of the `ImageTimeout` fault on the 100 ms tick of the deployment; a parameter set during a sequence (REQ-CamMgr-007) is unit test `ParameterDuringCapture`.

Component Development Checklist: [checklist.md](checklist.md)
