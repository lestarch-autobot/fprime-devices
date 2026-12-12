// ======================================================================
// \title  CameraManagerTestMain.cpp
// \brief  Unit tests of CameraManager: one test per row of SDD section 8
//         Written by gen_main.py from names.txt and docs/sdd.md
// ======================================================================
#include "CameraManagerTester.hpp"
#include "Fw/Test/UnitTest.hpp"
#include "STest/Random/Random.hpp"

TEST(CameraManager, StartupIdle) {
    REQUIREMENT("REQ-CamMgr-038");
    COMMENT("After startup the state is idle and the transport saw no call.");
    Blackfly::CameraManagerTester tester;
    tester.StartupIdle();
}

TEST(CameraManager, BackendChannel) {
    REQUIREMENT("REQ-CamMgr-001");
    COMMENT("The backend channel shows the transport configured, for both transports.");
    Blackfly::CameraManagerTester tester;
    tester.BackendChannel();
}

TEST(CameraManager, StartCaptures) {
    REQUIREMENT("REQ-CamMgr-012");
    REQUIREMENT("REQ-CamMgr-016");
    COMMENT("A start request runs the eight steps in table order over several startStep messages, ends with the AcquisitionStart write and reports capturing.");
    Blackfly::CameraManagerTester tester;
    tester.StartCaptures();
}

TEST(CameraManager, StartStopsRunningCamera) {
    REQUIREMENT("REQ-CamMgr-039");
    COMMENT("The first writes after the identity reads are AcquisitionStop and the stream enable clear, before any parameter.");
    Blackfly::CameraManagerTester tester;
    tester.StartStopsRunningCamera();
}

TEST(CameraManager, StartChannels) {
    REQUIREMENT("REQ-CamMgr-008");
    REQUIREMENT("REQ-CamMgr-016");
    COMMENT("After a start, Sequence, CameraSerial, PayloadSize and ResultingFrameRate equal the request and the scripted registers.");
    Blackfly::CameraManagerTester tester;
    tester.StartChannels();
}

TEST(CameraManager, StartBudget) {
    REQUIREMENT("REQ-CamMgr-046");
    COMMENT("A camera answering each exchange after 900 ms ends the start with ControlFailed TIMEOUT once waits pass 10 s.");
    Blackfly::CameraManagerTester tester;
    tester.StartBudget();
}

TEST(CameraManager, StartSlices) {
    REQUIREMENT("REQ-CamMgr-049");
    COMMENT("With each exchange answered after 40 ms, one after 1000 ms, and the first 40 control writes taking 100 ms each, no startStep message uses more than 1350 ms (answer waits measured in the transport stand-in plus real time), and a ping sent during the start is answered before the start ends.");
    Blackfly::CameraManagerTester tester;
    tester.StartSlices();
}

TEST(CameraManager, StartStepResent) {
    REQUIREMENT("REQ-CamMgr-046");
    REQUIREMENT("REQ-CamMgr-018");
    COMMENT("A startStep message refused by a full queue is sent again at the next tick and the start completes; the same for the ARM message: with no frame the slot then faults at tick N + 1 after the ARM step.");
    Blackfly::CameraManagerTester tester;
    tester.StartStepResent();
}

TEST(CameraManager, StopDuringStart) {
    REQUIREMENT("REQ-CamMgr-048");
    COMMENT("A stop request during a start makes no further exchange, closes the transport, raises CaptureStartAbandoned and reports idle; with the stop sent at the beginning of a slice of 1350 ms, the idle report comes within 1500 ms of the request.");
    Blackfly::CameraManagerTester tester;
    tester.StopDuringStart();
}

TEST(CameraManager, AckWaitCapped) {
    REQUIREMENT("REQ-CamMgr-045");
    COMMENT("With ACK_TIMEOUT 5000 a silent camera ends the exchange after 1000 ms; with 400, after 400 ms.");
    Blackfly::CameraManagerTester tester;
    tester.AckWaitCapped();
}

TEST(CameraManager, PayloadTooLarge) {
    REQUIREMENT("REQ-CamMgr-047");
    COMMENT("A read-back payload size one byte above the largest image faults the slot with PayloadTooLarge; an equal size captures.");
    Blackfly::CameraManagerTester tester;
    tester.PayloadTooLarge();
}

TEST(CameraManager, LimitPairOrder) {
    REQUIREMENT("REQ-CamMgr-006");
    COMMENT("A limit pair above the camera's current pair is written upper first, one below it lower first, and both starts succeed.");
    Blackfly::CameraManagerTester tester;
    tester.LimitPairOrder();
}

TEST(CameraManager, TimeoutZero) {
    REQUIREMENT("REQ-CamMgr-017");
    REQUIREMENT("REQ-CamMgr-018");
    COMMENT("With ACK_TIMEOUT zero the first exchange of a start faults the slot with its event; with IMAGE_TIMEOUT zero the first tick does.");
    Blackfly::CameraManagerTester tester;
    tester.TimeoutZero();
}

TEST(CameraManager, RequestIdWrap) {
    REQUIREMENT("REQ-CamMgr-036");
    COMMENT("The exchange after request ID 65535 uses 1 and its acknowledgement completes it.");
    Blackfly::CameraManagerTester tester;
    tester.RequestIdWrap();
}

TEST(CameraManager, DropReportResent) {
    REQUIREMENT("REQ-CamMgr-028");
    COMMENT("A drop report refused by a full queue is counted in the next report.");
    Blackfly::CameraManagerTester tester;
    tester.DropReportResent();
}

TEST(CameraManager, CommandQueueFull) {
    REQUIREMENT("REQ-CamMgr-032");
    COMMENT("DUMP_CONTROL_TRACE sent to a full queue is answered BUSY.");
    Blackfly::CameraManagerTester tester;
    tester.CommandQueueFull();
}

TEST(CameraManager, FailedStartStoresNothing) {
    REQUIREMENT("REQ-CamMgr-010");
    COMMENT("After each kind of failed start no product was sent, a complete frame then left on the stream is not read, and for a failure before the START step the transport saw no AcquisitionStart write.");
    Blackfly::CameraManagerTester tester;
    tester.FailedStartStoresNothing();
}

TEST(CameraManager, ParametersWritten) {
    REQUIREMENT("REQ-CamMgr-005");
    REQUIREMENT("REQ-CamMgr-006");
    COMMENT("Every parameter with a value is written once with its register value, others never.");
    Blackfly::CameraManagerTester tester;
    tester.ParametersWritten();
}

TEST(CameraManager, ParameterTableComplete) {
    REQUIREMENT("REQ-CamMgr-005");
    COMMENT("The dictionary's camera parameter names equal the list of the system's Table 1, written out in the test; a value set through each typed parameter is the value of its table row, and a value written back for a row is on its own typed channel and no other.");
    Blackfly::CameraManagerTester tester;
    tester.ParameterTableComplete();
}

TEST(CameraManager, Conversions) {
    REQUIREMENT("REQ-CamMgr-002");
    REQUIREMENT("REQ-CamMgr-006");
    COMMENT("Each conversion kind gives the register values measured on the camera.");
    Blackfly::CameraManagerTester tester;
    tester.Conversions();
}

TEST(CameraManager, GeometryOrder) {
    REQUIREMENT("REQ-CamMgr-006");
    COMMENT("Offsets are written to zero before width and height.");
    Blackfly::CameraManagerTester tester;
    tester.GeometryOrder();
}

TEST(CameraManager, ParameterDuringCapture) {
    REQUIREMENT("REQ-CamMgr-007");
    COMMENT("A parameter set while capturing is written only at the next start.");
    Blackfly::CameraManagerTester tester;
    tester.ParameterDuringCapture();
}

TEST(CameraManager, ReadBackChannels) {
    REQUIREMENT("REQ-CamMgr-008");
    COMMENT("After a start, each of the 72 read-back channels equals the table's conversion (itself tested with literal values by Conversions) of the register the camera stand-in holds; the registers differ row by row.");
    Blackfly::CameraManagerTester tester;
    tester.ReadBackChannels();
}

TEST(CameraManager, ReadBackUnavailable) {
    REQUIREMENT("REQ-CamMgr-008");
    REQUIREMENT("REQ-CamMgr-011");
    COMMENT("A feature flagged unavailable is not read, its channel is not written, and the start succeeds.");
    Blackfly::CameraManagerTester tester;
    tester.ReadBackUnavailable();
}

TEST(CameraManager, ReadBackUnknownValue) {
    REQUIREMENT("REQ-CamMgr-008");
    COMMENT("An enumeration value with no entry raises the warning and writes no channel.");
    Blackfly::CameraManagerTester tester;
    tester.ReadBackUnknownValue();
}

TEST(CameraManager, ParameterRefused) {
    REQUIREMENT("REQ-CamMgr-009");
    REQUIREMENT("REQ-CamMgr-010");
    COMMENT("Each refusal status and a timeout on a parameter write fault the slot.");
    Blackfly::CameraManagerTester tester;
    tester.ParameterRefused();
}

TEST(CameraManager, ParameterLocked) {
    REQUIREMENT("REQ-CamMgr-011");
    COMMENT("Two locked features are not written, raise ParameterLocked twice and set ParametersLocked to 2.");
    Blackfly::CameraManagerTester tester;
    tester.ParameterLocked();
}

TEST(CameraManager, StopReportsIdle) {
    REQUIREMENT("REQ-CamMgr-013");
    COMMENT("A stop request writes AcquisitionStop, returns the unused buffer and reports idle.");
    Blackfly::CameraManagerTester tester;
    tester.StopReportsIdle();
}

TEST(CameraManager, StartWhileCapturing) {
    REQUIREMENT("REQ-CamMgr-014");
    COMMENT("A second start request raises the warning and sends the camera nothing.");
    Blackfly::CameraManagerTester tester;
    tester.StartWhileCapturing();
}

TEST(CameraManager, StopWhileNotCapturing) {
    REQUIREMENT("REQ-CamMgr-015");
    COMMENT("A stop request when idle or faulted raises CaptureStopIgnored, sends no state report and no transport call.");
    Blackfly::CameraManagerTester tester;
    tester.StopWhileNotCapturing();
}

TEST(CameraManager, StateReports) {
    REQUIREMENT("REQ-CamMgr-016");
    COMMENT("Each state change is sent on the status port and the state channel.");
    Blackfly::CameraManagerTester tester;
    tester.StateReports();
}

TEST(CameraManager, StartAckTimeout) {
    REQUIREMENT("REQ-CamMgr-017");
    COMMENT("Pending acknowledgements up to the timeout, or silence, fault the slot.");
    Blackfly::CameraManagerTester tester;
    tester.StartAckTimeout();
}

TEST(CameraManager, StartRefused) {
    REQUIREMENT("REQ-CamMgr-017");
    COMMENT("A refused AcquisitionStart faults the slot.");
    Blackfly::CameraManagerTester tester;
    tester.StartRefused();
}

TEST(CameraManager, PendingAckInBudget) {
    REQUIREMENT("REQ-CamMgr-002");
    REQUIREMENT("REQ-CamMgr-017");
    COMMENT("A success after pending acknowledgements inside the timeout starts capture.");
    Blackfly::CameraManagerTester tester;
    tester.PendingAckInBudget();
}

TEST(CameraManager, ImageTimeout) {
    REQUIREMENT("REQ-CamMgr-018");
    COMMENT("No frame for the timeout's ticks plus one faults the slot, one tick fewer does not.");
    Blackfly::CameraManagerTester tester;
    tester.ImageTimeout();
}

TEST(CameraManager, DisconnectDuringCapture) {
    REQUIREMENT("REQ-CamMgr-019");
    COMMENT("A disconnect reported by the stream faults the slot with its event.");
    Blackfly::CameraManagerTester tester;
    tester.DisconnectDuringCapture();
}

TEST(CameraManager, OpenFailure) {
    REQUIREMENT("REQ-CamMgr-020");
    COMMENT("A transport that does not open faults the slot.");
    Blackfly::CameraManagerTester tester;
    tester.OpenFailure();
}

TEST(CameraManager, FaultedUntilStart) {
    REQUIREMENT("REQ-CamMgr-021");
    COMMENT("After a fault of each of five kinds (open, control, stream, disconnect, image timeout) the slot stays faulted, and a new start captures.");
    Blackfly::CameraManagerTester tester;
    tester.FaultedUntilStart();
}

TEST(CameraManager, IdentityMismatch) {
    REQUIREMENT("REQ-CamMgr-004");
    COMMENT("Each identity item that differs faults the slot and names the item.");
    Blackfly::CameraManagerTester tester;
    tester.IdentityMismatch();
}

TEST(CameraManager, ManifestEntryReadWhole) {
    REQUIREMENT("REQ-CamMgr-004");
    COMMENT("The device description is checked by one read of the whole manifest entry, from its start.");
    Blackfly::CameraManagerTester tester;
    tester.ManifestEntryReadWhole();
}

TEST(CameraManager, ImageProduct) {
    REQUIREMENT("REQ-CamMgr-022");
    REQUIREMENT("REQ-CamMgr-023");
    COMMENT("Three frames of distinct bytes give three products, each byte-equal to its frame, and ImagesStored reads 3. Each container is read record by record: Info, then Pixels with its size, and nothing after.");
    Blackfly::CameraManagerTester tester;
    tester.ImageProduct();
}

TEST(CameraManager, ImageMetadata) {
    REQUIREMENT("REQ-CamMgr-024");
    COMMENT("The metadata record holds every Image metadata field of the frame.");
    Blackfly::CameraManagerTester tester;
    tester.ImageMetadata();
}

TEST(CameraManager, CaptureTime) {
    REQUIREMENT("REQ-CamMgr-025");
    COMMENT("Capture time and product time tag equal the time at the trailer; the time is moved on before the frame message is dispatched.");
    Blackfly::CameraManagerTester tester;
    tester.CaptureTime();
}

TEST(CameraManager, ImageIndex) {
    REQUIREMENT("REQ-CamMgr-026");
    COMMENT("Indexes run from zero by one across a discard, a drop and a new sequence.");
    Blackfly::CameraManagerTester tester;
    tester.ImageIndex();
}

TEST(CameraManager, DiscardWrongSize) {
    REQUIREMENT("REQ-CamMgr-027");
    COMMENT("Each of the four discard reasons sends no product, adds one to ImagesDiscarded and names the reason in the event.");
    Blackfly::CameraManagerTester tester;
    tester.DiscardWrongSize();
}

TEST(CameraManager, DropNoBuffer) {
    REQUIREMENT("REQ-CamMgr-028");
    COMMENT("Two frames with no buffer armed send no product and add two to ImagesDropped; the next frame is stored.");
    Blackfly::CameraManagerTester tester;
    tester.DropNoBuffer();
}

TEST(CameraManager, BufferRetry) {
    REQUIREMENT("REQ-CamMgr-029");
    COMMENT("A refused buffer request is repeated at the next tick while capture goes on.");
    Blackfly::CameraManagerTester tester;
    tester.BufferRetry();
}

TEST(CameraManager, NoticeBeforeProduct) {
    REQUIREMENT("REQ-CamMgr-030");
    COMMENT("The notice precedes the product and carries its slot, sequence, index and time.");
    Blackfly::CameraManagerTester tester;
    tester.NoticeBeforeProduct();
}

TEST(CameraManager, ControlTraceRecords) {
    REQUIREMENT("REQ-CamMgr-031");
    COMMENT("Each exchange is recorded with command, address, status and length, from the start request.");
    Blackfly::CameraManagerTester tester;
    tester.ControlTraceRecords();
}

TEST(CameraManager, ControlTraceFull) {
    REQUIREMENT("REQ-CamMgr-031");
    COMMENT("Exchanges beyond the capacity are not recorded and the count stays at capacity.");
    Blackfly::CameraManagerTester tester;
    tester.ControlTraceFull();
}

TEST(CameraManager, DumpControlTrace) {
    REQUIREMENT("REQ-CamMgr-032");
    COMMENT("The command writes one line per recorded exchange, equal to ControlTraceEntries, and raises ControlTraceDumped.");
    Blackfly::CameraManagerTester tester;
    tester.DumpControlTrace();
}

TEST(CameraManager, DumpFailure) {
    REQUIREMENT("REQ-CamMgr-033");
    COMMENT("An unwritable trace directory fails the command with the warning.");
    Blackfly::CameraManagerTester tester;
    tester.DumpFailure();
}

TEST(CameraManager, BlockIdGaps) {
    REQUIREMENT("REQ-CamMgr-035");
    COMMENT("Block IDs 1, 2, 6, 7 add three to CameraFramesMissed.");
    Blackfly::CameraManagerTester tester;
    tester.BlockIdGaps();
}

TEST(CameraManager, MismatchedAck) {
    REQUIREMENT("REQ-CamMgr-036");
    COMMENT("An acknowledgement with another request ID, command or prefix, carrying a refusal status, is read and passed over: two more control reads than a plain start, and the exchange succeeds.");
    Blackfly::CameraManagerTester tester;
    tester.MismatchedAck();
}

TEST(CameraManager, TooManyAcks) {
    REQUIREMENT("REQ-CamMgr-036");
    COMMENT("More pending or ignored acknowledgements than the limits end the exchange.");
    Blackfly::CameraManagerTester tester;
    tester.TooManyAcks();
}

TEST(CameraManager, StaleFrame) {
    REQUIREMENT("REQ-CamMgr-026");
    COMMENT("A frame message of the previous sequence sends no product and leaves the index at zero.");
    Blackfly::CameraManagerTester tester;
    tester.StaleFrame();
}

TEST(CameraManager, StreamStalled) {
    REQUIREMENT("REQ-CamMgr-019");
    COMMENT("A leader followed by 50 empty waits, and a leader and payload followed by 50 empty waits for the trailer, each fault the slot with StreamFailed STALLED.");
    Blackfly::CameraManagerTester tester;
    tester.StreamStalled();
}

TEST(CameraManager, StreamOutOfStep) {
    REQUIREMENT("REQ-CamMgr-037");
    COMMENT("A transfer that is not the expected leader or trailer faults the slot.");
    Blackfly::CameraManagerTester tester;
    tester.StreamOutOfStep();
}

TEST(CameraManager, ControlFailureSteps) {
    REQUIREMENT("REQ-CamMgr-040");
    COMMENT("A failed exchange in each start step faults the slot and names the step.");
    Blackfly::CameraManagerTester tester;
    tester.ControlFailureSteps();
}

TEST(CameraManager, StopNotAcknowledged) {
    REQUIREMENT("REQ-CamMgr-041");
    COMMENT("A stop with no success acknowledgement faults the slot.");
    Blackfly::CameraManagerTester tester;
    tester.StopNotAcknowledged();
}

TEST(CameraManager, LateBufferReturned) {
    REQUIREMENT("REQ-CamMgr-013");
    COMMENT("A buffer arriving when not capturing, or smaller than the payload size, is returned on bufferReturnOut.");
    Blackfly::CameraManagerTester tester;
    tester.LateBufferReturned();
}

TEST(CameraManager, ThrottleCleared) {
    REQUIREMENT("REQ-CamMgr-027");
    REQUIREMENT("REQ-CamMgr-028");
    COMMENT("Throttled events are raised again after a new capture start.");
    Blackfly::CameraManagerTester tester;
    tester.ThrottleCleared();
}

TEST(CameraManager, QueueOverflow) {
    REQUIREMENT("REQ-CamMgr-044");
    COMMENT("Ticks and pings beyond the queue size are dropped and capture goes on.");
    Blackfly::CameraManagerTester tester;
    tester.QueueOverflow();
}

TEST(CameraManager, StopBounded) {
    REQUIREMENT("REQ-CamMgr-041");
    REQUIREMENT("REQ-CamMgr-043");
    COMMENT("A stop with a silent camera reports faulted after one acknowledgement wait of 1000 ms, with ACK_TIMEOUT at 5000. The worst case in one stop (control write taking 100 ms, no acknowledgement, stream reset taking 100 ms, reader that does not park) reports faulted within 1500 ms; the design limit is 1400 ms.");
    Blackfly::CameraManagerTester tester;
    tester.StopBounded();
}

TEST(CameraManager, NonZeroBaseId) {
    REQUIREMENT("REQ-CamMgr-005");
    COMMENT("Command and parameter updates work with a non-zero base ID.");
    Blackfly::CameraManagerTester tester;
    tester.NonZeroBaseId();
}

TEST(CameraManager, Ping) {
    COMMENT("A ping with key 0x1234 is answered with key 0x1234.");
    Blackfly::CameraManagerTester tester;
    tester.Ping();
}

TEST(CameraManager, CounterLimit) {
    REQUIREMENT("REQ-CamMgr-028");
    COMMENT("A counter at 4294967295 stays there after one more count.");
    Blackfly::CameraManagerTester tester;
    tester.CounterLimit();
}

TEST(CameraManager, GenCpFraming) {
    REQUIREMENT("REQ-CamMgr-002");
    COMMENT("Command bytes equal those of the camera traces, and trace acknowledgements parse.");
    Blackfly::CameraManagerTester tester;
    tester.GenCpFraming();
}

TEST(CameraManager, StreamFraming) {
    REQUIREMENT("REQ-CamMgr-002");
    COMMENT("Leader and trailer bytes of the camera traces parse to their recorded fields.");
    Blackfly::CameraManagerTester tester;
    tester.StreamFraming();
}

TEST(CameraManager, StreamRegisters) {
    REQUIREMENT("REQ-CamMgr-002");
    COMMENT("Transfer size, count and final sizes are right for five payload sizes.");
    Blackfly::CameraManagerTester tester;
    tester.StreamRegisters();
}

TEST(CameraManager, RegisterTableAddresses) {
    REQUIREMENT("REQ-CamMgr-003");
    COMMENT("The compiled addresses of the 85 features that the camera register snapshot of the pathfinder (truth/) holds equal the snapshot, which the generator does not read. The other 57 features are named in the test; their addresses are checked on the camera by component test CM-1.");
    Blackfly::CameraManagerTester tester;
    tester.RegisterTableAddresses();
}

TEST(CameraManager, SocketRecords) {
    REQUIREMENT("REQ-CamMgr-001");
    REQUIREMENT("REQ-CamMgr-002");
    COMMENT("Each transport call sends or reads one record with the protocol's header.");
    Blackfly::CameraManagerTester tester;
    tester.SocketRecords();
}

TEST(CameraManager, SocketBadRecord) {
    REQUIREMENT("REQ-CamMgr-001");
    COMMENT("A bad header or a record cut short gives an error status.");
    Blackfly::CameraManagerTester tester;
    tester.SocketBadRecord();
}

TEST(CameraManager, SocketInterleaved) {
    REQUIREMENT("REQ-CamMgr-001");
    COMMENT("An acknowledgement between two stream records reaches the control read, and both records reach the stream read in order.");
    Blackfly::CameraManagerTester tester;
    tester.SocketInterleaved();
}

TEST(CameraManager, SocketStopDiscards) {
    REQUIREMENT("REQ-CamMgr-013");
    COMMENT("With the stop flag set, stream records ahead of an acknowledgement are discarded and the acknowledgement is read in time.");
    Blackfly::CameraManagerTester tester;
    tester.SocketStopDiscards();
}

TEST(CameraManager, SocketNoHello) {
    REQUIREMENT("REQ-CamMgr-020");
    COMMENT("A peer that sends no HELLO record within 1 s fails the open.");
    Blackfly::CameraManagerTester tester;
    tester.SocketNoHello();
}

TEST(CameraManager, SocketDisconnect) {
    REQUIREMENT("REQ-CamMgr-019");
    COMMENT("A peer that closes gives the disconnected status on the next call.");
    Blackfly::CameraManagerTester tester;
    tester.SocketDisconnect();
}

TEST(CameraManager, SocketCapture) {
    REQUIREMENT("REQ-CamMgr-001");
    REQUIREMENT("REQ-CamMgr-022");
    COMMENT("The component captures three frames through the socket transport from a scripted peer.");
    Blackfly::CameraManagerTester tester;
    tester.SocketCapture();
}

TEST(CameraManager, SocketHoldingFull) {
    REQUIREMENT("REQ-CamMgr-001");
    COMMENT("A control read with the stream holding area full waits no longer than its limit and loses no record.");
    Blackfly::CameraManagerTester tester;
    tester.SocketHoldingFull();
}

TEST(CameraManager, UsbOpen) {
    REQUIREMENT("REQ-CamMgr-001");
    REQUIREMENT("REQ-CamMgr-020");
    COMMENT("The device is found by serial string and interfaces 0 to 2 are claimed; a device not found and a refused claim give the error status.");
    Blackfly::CameraManagerTester tester;
    tester.UsbOpen();
}

TEST(CameraManager, UsbControl) {
    REQUIREMENT("REQ-CamMgr-001");
    REQUIREMENT("REQ-CamMgr-019");
    COMMENT("Control writes go to bulk OUT 0x02 and reads to bulk IN 0x82 with the scripted bytes; a libusb timeout, error and no-device give timeout, error and disconnected; an answer that takes 30 ms reports a wait of at least 29 ms.");
    Blackfly::CameraManagerTester tester;
    tester.UsbControl();
}

TEST(CameraManager, UsbPayload) {
    REQUIREMENT("REQ-CamMgr-001");
    REQUIREMENT("REQ-CamMgr-023");
    COMMENT("Payload transfers fill consecutive parts of the buffer with at most 8 queued; a short or failed transfer gives its status; a transfer that ends with data while the wait runs out is counted.");
    Blackfly::CameraManagerTester tester;
    tester.UsbPayload();
}

TEST(CameraManager, UsbStreamReset) {
    REQUIREMENT("REQ-CamMgr-001");
    REQUIREMENT("REQ-CamMgr-013");
    COMMENT("streamReset() ends the stream read in progress, which cancels the queued transfers and returns timeout, and clears no halt; streamRecover() clears the halt on 0x81.");
    Blackfly::CameraManagerTester tester;
    tester.UsbStreamReset();
}

TEST(CameraManager, RandomCapture) {
    REQUIREMENT("REQ-CamMgr-012");
    REQUIREMENT("REQ-CamMgr-016");
    REQUIREMENT("REQ-CamMgr-021");
    REQUIREMENT("REQ-CamMgr-026");
    COMMENT("Under random requests, frames, ticks and faults (500 steps from a fixed seed, 500 from a time seed, both printed with a failure; half of the steps are ticks): the state follows the diagram of 3.4, including the image timeout, which the fixed seed reaches, as it reaches a tick at the limit that does not fault; the index equals the products sent in the sequence; at most one buffer is armed and one requested; every buffer received is sent or returned.");
    Blackfly::CameraManagerTester tester;
    tester.RandomCapture();
}

TEST(CameraManager, CheckerFixtures) {
    COMMENT("The checkers of CM-1 and CM-2 (cm_check.py) pass their good fixture and fail each bad one: 12 known answers. Needs python3 on the test machine.");
    Blackfly::CameraManagerTester tester;
    tester.CheckerFixtures();
}

TEST(CameraManager, StartAbandonedReaderBusy) {
    REQUIREMENT("REQ-CamMgr-048");
    COMMENT("A start stopped while the reader of an earlier capture has not parked does not close the transport; the next start closes it, opens it and captures.");
    Blackfly::CameraManagerTester tester;
    tester.StartAbandonedReaderBusy();
}

TEST(CameraManager, GeometryNotRead) {
    REQUIREMENT("REQ-CamMgr-010");
    COMMENT("A start in which the width cannot be read back fails with ControlFailed at the width address, and AcquisitionStart is not written.");
    Blackfly::CameraManagerTester tester;
    tester.GeometryNotRead();
}

TEST(CameraManager, DropsHoldTimeout) {
    REQUIREMENT("REQ-CamMgr-018");
    COMMENT("While frames arrive and are dropped for lack of a buffer the image timeout is not raised; it is raised after the frames end.");
    Blackfly::CameraManagerTester tester;
    tester.DropsHoldTimeout();
}

TEST(CameraManager, SocketConnectBounded) {
    REQUIREMENT("REQ-CamMgr-046");
    COMMENT("An open to a far end that listens and accepts no connection fails after SOCKET_HELLO_WAIT_MS (1000 ms), not later than 400 ms after it; a RESET record that cannot be sent is reported.");
    Blackfly::CameraManagerTester tester;
    tester.SocketConnectBounded();
}

TEST(CameraManager, ImageTimeoutAtTickPeriods) {
    REQUIREMENT("REQ-CamMgr-018");
    REQUIREMENT("REQ-CamMgr-052");
    COMMENT("With IMAGE_TIMEOUT 5000 the slot faults at tick 51 and not at tick 50 after the ARM step when configured with a 100 ms period, and at tick 6 and not at tick 5 with 1000 ms; with IMAGE_TIMEOUT 5050 at 100 ms, at tick 52 and not at tick 51; with 4294967295 at 100 ms, no fault at tick 100; a frame at tick 30 moves the fault to 51 ticks after it; IMAGE_TIMEOUT set to 1000 at tick 20 of a capture faults at that tick's successor and the event carries 1000; the event carries the parameter value in each case.");
    Blackfly::CameraManagerTester tester;
    tester.ImageTimeoutAtTickPeriods();
}

TEST(CameraManager, TicksBeforeArmNotCounted) {
    REQUIREMENT("REQ-CamMgr-018");
    REQUIREMENT("REQ-CamMgr-052");
    COMMENT("With IMAGE_TIMEOUT 1000 at a 100 ms period, 14 ticks queued while the last slice of a start is held are handled after the capturing report and raise no ImageTimeout; with no frame, the fault is raised by tick 11 sent after the ARM step and not by tick 10; a stop between the capturing report and the ARM step leaves the slot idle with CaptureStopped, not CaptureStartAbandoned, and later ticks raise nothing.");
    Blackfly::CameraManagerTester tester;
    tester.TicksBeforeArmNotCounted();
}

TEST(CameraManager, StartIndependentOfTicks) {
    REQUIREMENT("REQ-CamMgr-054");
    COMMENT("A capture start with the camera answering each exchange after 40 ms makes the same exchanges and ends after the same sum of waits when 0, 1 and 20 ticks are sent between its startStep messages, at a 100 ms period and at a 1000 ms period.");
    Blackfly::CameraManagerTester tester;
    tester.StartIndependentOfTicks();
}

TEST(CameraManager, TickFloodWhileBusy) {
    REQUIREMENT("REQ-CamMgr-044");
    REQUIREMENT("REQ-CamMgr-053");
    COMMENT("With a queue of 32 messages and a 100 ms period: 16 ticks, 2 pings, a start request, a stop request and a buffer answer sent while one startStep message is held for 1500 ms are all accepted without an assertion; the stop ends the start, the buffer is returned, and the ticks handled afterwards raise no ImageTimeout. A seventeenth to fortieth tick sent in the same hold is dropped without an assertion.");
    Blackfly::CameraManagerTester tester;
    tester.TickFloodWhileBusy();
}

TEST(CameraManager, OpenWaitBounded) {
    REQUIREMENT("REQ-CamMgr-049");
    REQUIREMENT("REQ-CamMgr-055");
    REQUIREMENT("REQ-CamMgr-021");
    COMMENT("With a transport stand-in whose open() does not return, on each backend: the OPEN step ends after OPEN_WAIT_MAX_MS with CameraOpenFailed status TIMEOUT and a faulted report; a ping, a stop request and 40 ticks sent after the wait are handled; a second start request, the call still not returned, raises CameraOpenFailed TIMEOUT at once and makes no transport call; when the call returns the reader closes the transport and parks, and a third start opens and captures, waiting for that open: with the stand-in holding the third open() for 200 ms, no exchange is made before it returns. The same for a streamRecover() that does not return, with ControlFailed: the component thread makes no transport call after the timeout, and the reader closes the transport when the call returns. stopReader with the call not returned comes back within STOP_MAX_MS. With the stand-in's open() returning as the wait ends (the stand-in semaphore of the test build calls the test back when waitTimeout returns, and the test releases the open() there, before the component thread takes the mutex; the test is run for both orders of the reader and the component thread at the mutex), the start either goes on with the open result or faults with the reader closing the transport; in both cases a following start, with the stand-in holding its open() for 200 ms, makes no exchange before that call returns. With a streamRecover() that does not return, the message that hands it over makes no control write and no streamReset() and takes between OPEN_WAIT_MAX_MS and BUSY_MAX_MS, the start ends with ControlFailed at RESET, status TIMEOUT, and the later starts behave as with the open. stopReader with the call not returned waits STOP_MAX_MS and leaves the reader unjoined; with the call returning during that wait it joins the reader.");
    Blackfly::CameraManagerTester tester;
    tester.OpenWaitBounded();
}

TEST(CameraManager, ConfigureAsserts) {
    REQUIREMENT("REQ-CamMgr-052");
    REQUIREMENT("REQ-CamMgr-053");
    COMMENT("configure asserts with tickPeriodMs 0, with maxPayloadBytes 0, with a queue of 31 messages at 100 ms and with a queue of 18 at 1000 ms; it does not with 32 at 100 ms and 19 at 1000 ms.");
    Blackfly::CameraManagerTester tester;
    tester.ConfigureAsserts();
}

TEST(CameraManager, UnfittedSlotStartup) {
    REQUIREMENT("REQ-CamMgr-038");
    REQUIREMENT("REQ-CamMgr-050");
    COMMENT("An instance configured for a socket path that does not exist, and one for a USB serial string no device carries, start idle: no transport call, no event, no state report, State idle; ticks, a ping, a stop request and DUMP_CONTROL_TRACE are answered as for an idle slot.");
    Blackfly::CameraManagerTester tester;
    tester.UnfittedSlotStartup();
}

TEST(CameraManager, UnfittedSlotStart) {
    REQUIREMENT("REQ-CamMgr-010");
    REQUIREMENT("REQ-CamMgr-020");
    REQUIREMENT("REQ-CamMgr-021");
    COMMENT("On each of the two instances of UnfittedSlotStartup a start request raises one CameraOpenFailed with its backend, reports faulted, sends no product and no buffer request; a second start request does the same; after the far end appears (socket) a third start captures; after the device is listed (USB call table) a third start opens it, raises no CameraOpenFailed and fails at its first exchange, which the call table does not answer, with one ControlFailed.");
    Blackfly::CameraManagerTester tester;
    tester.UnfittedSlotStart();
}

TEST(CameraManager, CameraLostWhileIdle) {
    REQUIREMENT("REQ-CamMgr-010");
    REQUIREMENT("REQ-CamMgr-021");
    REQUIREMENT("REQ-CamMgr-040");
    COMMENT("After a capture and a stop, the transport stand-in reports disconnected on the next call; ticks raise no event and no report; a start request raises ControlFailed, reports faulted, sends no product and closes the transport; after the stand-in is restored a second start opens and captures.");
    Blackfly::CameraManagerTester tester;
    tester.CameraLostWhileIdle();
}

TEST(CameraManager, SlotRange) {
    REQUIREMENT("REQ-CamMgr-051");
    REQUIREMENT("REQ-CamMgr-024");
    REQUIREMENT("REQ-CamMgr-030");
    COMMENT("An instance configured with slot 11 reports slot 11 on statusOut, on imageStoredOut and in the Info record of its product, and names slot 11 in its trace file; an instance with slot 0 reports 0 in the same places; configure with slot 12 asserts.");
    Blackfly::CameraManagerTester tester;
    tester.SlotRange();
}

// Not a test of SDD section 8: prints memory and time figures (--gtest_also_run_disabled_tests)
TEST(CameraManager, DISABLED_Measure) {
    Blackfly::CameraManagerTester tester;
    tester.Measure();
}

// Component tests CM-1 to CM-3 (SDD section 9): need a camera or a camera process, see test/component/README.md
TEST(CameraManager, DISABLED_BenchCapture) {
    Blackfly::CameraManagerTester::BenchCapture();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    STest::Random::seed();
    return RUN_ALL_TESTS();
}
