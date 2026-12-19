// ======================================================================
// \title  ComponentTestsC.cpp
// \brief  CameraManager tests: control trace, stream faults, queue and bounds
// ======================================================================
#include <chrono>
#include <fstream>
#include <string>

#include "CameraManagerTester.hpp"
#include "Fw/Dp/DpContainer.hpp"
#include "Os/File.hpp"
#include "STest/Pick/Pick.hpp"

namespace Blackfly {

void CameraManagerTester::ControlTraceRecords() {
    ScriptedTransport::Answer refused;
    refused.gencpStatus = 0x8006;
    this->camera.answer(this->address("AcquisitionStart"), refused);
    this->requestStart(1);
    const GenCpControl& control = this->component.m_control;
    ASSERT_GT(control.traceCount(), 20u);
    // First exchange: the GenCP version read
    const GenCpControl::TraceEntry& first = control.traceEntry(0);
    ASSERT_EQ(first.command, GenCpControl::READMEM_CMD);
    ASSERT_EQ(first.address, 0x0000u);
    ASSERT_EQ(first.length, 4u);
    ASSERT_EQ(first.status, ControlStatus::OK);
    ASSERT_EQ(first.gencpStatus, 0u);
    // The model name read is 64 bytes
    const GenCpControl::TraceEntry& model = control.traceEntry(1);
    ASSERT_EQ(model.address, 0x0044u);
    ASSERT_EQ(model.length, 64u);
    // Last exchange: the refused start
    const GenCpControl::TraceEntry& last = control.traceEntry(control.traceCount() - 1);
    ASSERT_EQ(last.command, GenCpControl::WRITEMEM_CMD);
    ASSERT_EQ(last.address, this->address("AcquisitionStart"));
    ASSERT_EQ(last.length, 4u);
    ASSERT_EQ(last.status, ControlStatus::REFUSED);
    ASSERT_EQ(last.gencpStatus, 0x8006u);
    ASSERT_EQ(control.traceCount(), this->camera.controlWrites);
    this->tick();
    ASSERT_TLM_ControlTraceEntries(this->tlmHistory_ControlTraceEntries->size() - 1, control.traceCount());
    // A new start request empties the trace
    const U32 failed = control.traceCount();
    this->camera.clearAnswers();
    this->camera.openStatus = TransportStatus::ERROR;
    this->requestStart(2);
    ASSERT_EQ(control.traceCount(), 0u);
    ASSERT_GT(failed, 0u);
}

void CameraManagerTester::ControlTraceFull() {
    this->requestStart(1);
    GenCpControl& control = this->component.m_control;
    const U32 used = control.traceCount();
    ASSERT_LT(used, Cfg::CONTROL_TRACE_CAPACITY);
    U32 value = 0;
    for (U32 i = used; i < Cfg::CONTROL_TRACE_CAPACITY; i++) {
        ASSERT_EQ(control.readU32(0x0000, value, 1000).status, ControlStatus::OK);
    }
    ASSERT_EQ(control.traceCount(), Cfg::CONTROL_TRACE_CAPACITY);
    const GenCpControl::TraceEntry lastKept = control.traceEntry(Cfg::CONTROL_TRACE_CAPACITY - 1);
    ASSERT_EQ(control.readU32(SBRM + 0x14, value, 1000).status, ControlStatus::OK);
    ASSERT_EQ(control.readU32(SBRM + 0x14, value, 1000).status, ControlStatus::OK);
    ASSERT_EQ(control.traceCount(), Cfg::CONTROL_TRACE_CAPACITY);
    ASSERT_EQ(control.traceEntry(Cfg::CONTROL_TRACE_CAPACITY - 1).address, lastKept.address);
    this->tick();
    ASSERT_TLM_ControlTraceEntries(this->tlmHistory_ControlTraceEntries->size() - 1, Cfg::CONTROL_TRACE_CAPACITY);
}

void CameraManagerTester::DumpControlTrace() {
    this->startCapture(4);
    const U32 entries = this->component.m_control.traceCount();
    this->tick();
    ASSERT_TLM_ControlTraceEntries(this->tlmHistory_ControlTraceEntries->size() - 1, entries);
    this->sendCmd_DUMP_CONTROL_TRACE(TEST_INSTANCE_ID, 21);
    this->dispatchAll();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CameraManager::OPCODE_DUMP_CONTROL_TRACE, 21, Fw::CmdResponse::OK);
    const std::string name = this->traceDirectory + "/ControlTrace_slot3_seq4.txt";
    ASSERT_EVENTS_ControlTraceDumped_SIZE(1);
    ASSERT_EVENTS_ControlTraceDumped(0, name.c_str(), entries);
    std::ifstream file(name);
    ASSERT_TRUE(file.is_open());
    std::string line;
    std::string firstLine;
    std::string lastLine;
    U32 lines = 0;
    while (std::getline(file, line)) {
        firstLine = (lines == 0) ? line : firstLine;
        lastLine = line;
        lines++;
    }
    ASSERT_EQ(lines, entries);
    ASSERT_EQ(firstLine, "0 command 0x0800 address 0x00000000 length 4 status 0 gencp 0x0000 waited 0 pending 0");
    char expected[160];
    (void)snprintf(expected, sizeof expected,
                   "%u command 0x0802 address 0x%08X length 4 status 0 gencp 0x0000 waited 0 pending 0", entries - 1,
                   this->address("AcquisitionStart"));
    ASSERT_EQ(lastLine, expected);
    // No capture control traffic for the dump
    ASSERT_EQ(this->component.m_control.traceCount(), entries);
}

void CameraManagerTester::DumpFailure() {
    CameraManagerTester other(false);
    other.component.configureWithTransport(SLOT, Backend::USB3, other.camera, "/nonexistent-directory/trace", TICK_MS,
                                           MAX_PAYLOAD);
    other.sendCmd_DUMP_CONTROL_TRACE(TEST_INSTANCE_ID, 5);
    other.dispatchAll();
    ASSERT_EQ(other.cmdResponseHistory->size(), 1u);
    ASSERT_EQ(other.cmdResponseHistory->at(0).response, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EQ(other.cmdResponseHistory->at(0).cmdSeq, 5u);
    ASSERT_EQ(other.eventHistory_ControlTraceDumpFailed->size(), 1u);
    ASSERT_STREQ(other.eventHistory_ControlTraceDumpFailed->at(0).fileName.toChar(),
                 "/nonexistent-directory/trace/ControlTrace_slot3_seq0.txt");
    ASSERT_NE(other.eventHistory_ControlTraceDumpFailed->at(0).status, static_cast<I32>(Os::File::OP_OK));
    ASSERT_EQ(other.eventHistory_ControlTraceDumped->size(), 0u);
}

void CameraManagerTester::BlockIdGaps() {
    this->startCapture(1);
    const U64 ids[] = {1, 2, 6, 7};
    for (const U64 id : ids) {
        FrameSpec frame;
        frame.blockId = id;
        this->storeFrame(frame);
    }
    this->tick();
    ASSERT_TLM_CameraFramesMissed(this->tlmHistory_CameraFramesMissed->size() - 1, 3);
    ASSERT_EQ(this->productSendHistory->size(), 4u);
    // The count is since startup: a new capture adds to it
    this->requestStop();
    this->startCapture(2);
    FrameSpec later;
    later.blockId = 0;
    this->storeFrame(later);
    later.blockId = 2;
    this->storeFrame(later);
    this->tick();
    ASSERT_TLM_CameraFramesMissed(this->tlmHistory_CameraFramesMissed->size() - 1, 4);
}

void CameraManagerTester::MismatchedAck() {
    // The control reads of a start on an open transport with no stray acknowledgement
    this->startCapture(10);
    this->requestStop();
    U32 readsBefore = this->camera.controlReads;
    this->startCapture(11);
    const U32 plainReads = this->camera.controlReads - readsBefore;
    this->requestStop();
    this->clearHistory();
    for (U32 kind = 0; kind < 3; kind++) {
        ScriptedTransport::Answer stray;
        stray.strayAcks = 2;
        stray.strayKind = kind;
        this->camera.answer(this->address("AcquisitionStart"), stray);
        readsBefore = this->camera.controlReads;
        this->startCapture(kind + 1);
        // Each stray was read and passed over: two more reads than a plain start. A stray taken as the
        // answer would show as a refused exchange, since the strays carry a refusal status.
        ASSERT_EQ(this->camera.controlReads - readsBefore, plainReads + 2) << kind;
        const GenCpControl::TraceEntry& last =
            this->component.m_control.traceEntry(this->component.m_control.traceCount() - 1);
        ASSERT_EQ(last.status, ControlStatus::OK);
        ASSERT_EQ(last.address, this->address("AcquisitionStart"));
        this->requestStop();
        ASSERT_EQ(this->state(), SlotState::IDLE);
    }
    ASSERT_EVENTS_CaptureStarted_SIZE(3);
}

void CameraManagerTester::TooManyAcks() {
    // At the limits the exchange completes
    ScriptedTransport::Answer most;
    most.pendingAcks = Cfg::MAX_PENDING_ACKS;
    most.strayAcks = Cfg::MAX_IGNORED_ACKS;
    this->camera.answer(this->address("AcquisitionStart"), most);
    this->startCapture(1);
    this->requestStop();
    // One pending acknowledgement more
    ScriptedTransport::Answer pending;
    pending.pendingAcks = Cfg::MAX_PENDING_ACKS + 1;
    this->camera.answer(this->address("AcquisitionStart"), pending);
    this->requestStart(2);
    this->expectFaulted();
    ASSERT_EVENTS_CaptureStartNotAcknowledged_SIZE(1);
    ASSERT_EVENTS_CaptureStartNotAcknowledged(0, ControlStatus::MALFORMED, 0, 1000);
    // One ignored acknowledgement more
    ScriptedTransport::Answer stray;
    stray.strayAcks = Cfg::MAX_IGNORED_ACKS + 1;
    this->camera.answer(this->address("AcquisitionStart"), stray);
    this->requestStart(3);
    this->expectFaulted();
    ASSERT_EVENTS_CaptureStartNotAcknowledged_SIZE(2);
    ASSERT_EVENTS_CaptureStartNotAcknowledged(1, ControlStatus::MALFORMED, 0, 1000);
    // The acknowledgements left over do not disturb the next start
    this->camera.clearAnswers();
    this->startCapture(4);
}

void CameraManagerTester::StaleFrame() {
    this->startCapture(1);
    this->requestStop();
    this->startCapture(2);
    ASSERT_TRUE(this->pump([this]() { return this->component.m_reader.armed; }));
    // A frame message of sequence 1 that waited in the queue
    this->component.frameReceived_internalInterfaceInvoke(1, 9, 0, Fw::Time(), false, DiscardReason::LEADER_SIZE, 0, 0, 0.0, 0.0, false, 0);
    this->dispatchAll();
    ASSERT_EQ(this->productSendHistory->size(), 0u);
    ASSERT_from_imageStoredOut_SIZE(0);
    ASSERT_EQ(this->component.m_imageIndex, 0u);
    ASSERT_TRUE(this->component.m_haveBuffer);
    this->storeFrame(FrameSpec());
    ASSERT_EQ(this->infoOf(this->productSendHistory->at(0).buffer).get_imageIndex(), 0u);
    ASSERT_EQ(this->infoOf(this->productSendHistory->at(0).buffer).get_sequence(), 2u);
}

void CameraManagerTester::StreamStalled() {
    this->startCapture(1);
    ASSERT_TRUE(this->pump([this]() { return this->component.m_reader.armed; }));
    this->camera.queueStream(leaderOf(FrameSpec()));
    ASSERT_TRUE(this->pump([this]() { return this->state() == SlotState::FAULTED; }));
    this->expectFaulted();
    ASSERT_EVENTS_StreamFailed_SIZE(1);
    ASSERT_EVENTS_StreamFailed(0, StreamFault::STALLED);
    ASSERT_GE(this->camera.emptyStreamWaits, Cfg::STREAM_STALL_WAITS);
    ASSERT_TRUE(this->waitReaderParked());
    // A leader and its payload with no trailer: the component's own wait for the trailer runs out
    this->startCapture(2);
    ASSERT_TRUE(this->pump([this]() { return this->component.m_reader.armed; }));
    // The stream is held while the two parts are queued, so the waits counted are those after the payload
    this->camera.holdStream = true;
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    FrameSpec frame;
    this->camera.queueStream(leaderOf(frame));
    this->camera.queueStream(this->payloadOf(frame));
    this->camera.emptyStreamWaits = 0;
    this->camera.holdStream = false;
    ASSERT_TRUE(this->pump([this]() { return this->state() == SlotState::FAULTED; }));
    ASSERT_EVENTS_StreamFailed_SIZE(2);
    ASSERT_EVENTS_StreamFailed(1, StreamFault::STALLED);
    // Exactly the stall limit of waits for the trailer, and at most the one wait the hold ended
    ASSERT_GE(this->camera.emptyStreamWaits, Cfg::STREAM_STALL_WAITS);
    ASSERT_LE(this->camera.emptyStreamWaits, Cfg::STREAM_STALL_WAITS + 1);
    ASSERT_EQ(this->productSendHistory->size(), 0u);
    ASSERT_TRUE(this->waitReaderParked());
    this->checkBuffers();
}

void CameraManagerTester::StreamOutOfStep() {
    // A trailer where a leader is expected
    this->startCapture(1);
    this->camera.queueStream(trailerOf(FrameSpec()));
    ASSERT_TRUE(this->pump([this]() { return this->state() == SlotState::FAULTED; }));
    ASSERT_EVENTS_StreamFailed_SIZE(1);
    ASSERT_EVENTS_StreamFailed(0, StreamFault::OUT_OF_STEP);
    ASSERT_TRUE(this->waitReaderParked());
    // A leader where a trailer is expected
    this->startCapture(2);
    ASSERT_TRUE(this->pump([this]() { return this->component.m_reader.armed; }));
    FrameSpec frame;
    this->camera.queueStream(leaderOf(frame));
    this->camera.queueStream(this->payloadOf(frame));
    this->camera.queueStream(leaderOf(frame));
    ASSERT_TRUE(this->pump([this]() { return this->state() == SlotState::FAULTED; }));
    ASSERT_EVENTS_StreamFailed_SIZE(2);
    ASSERT_EVENTS_StreamFailed(1, StreamFault::OUT_OF_STEP);
    ASSERT_TRUE(this->waitReaderParked());
    // A leader too short
    this->startCapture(3);
    std::vector<U8> shortLeader = leaderOf(frame);
    shortLeader.resize(20);
    this->camera.queueStream(shortLeader);
    ASSERT_TRUE(this->pump([this]() { return this->state() == SlotState::FAULTED; }));
    ASSERT_EVENTS_StreamFailed(2, StreamFault::OUT_OF_STEP);
    ASSERT_TRUE(this->waitReaderParked());
    // A transport error
    this->startCapture(4);
    this->camera.queueStreamStatus(TransportStatus::ERROR);
    ASSERT_TRUE(this->pump([this]() { return this->state() == SlotState::FAULTED; }));
    ASSERT_EVENTS_StreamFailed(3, StreamFault::IO_ERROR);
    ASSERT_EQ(this->productSendHistory->size(), 0u);
    ASSERT_TRUE(this->waitReaderParked());
    this->checkBuffers();
}

void CameraManagerTester::ControlFailureSteps() {
    struct Case {
        StartStep::T step;
        U32 address;
    };
    const Case cases[] = {
        {StartStep::BOOTSTRAP, 0x0044},
        {StartStep::BOOTSTRAP, SBRM + 0x14},
        {StartStep::RESET, this->address("AcquisitionStop")},
        {StartStep::RESET, SIRM + 0x04},
        {StartStep::FIXED, this->address("AcquisitionMode")},
        {StartStep::PARAMETERS, this->flagsAddress("ExposureTime")},
        {StartStep::READ_BACK, this->address("PayloadSize")},
        {StartStep::READ_BACK, this->address("AcquisitionResultingFrameRate")},
        {StartStep::STREAM, SIRM + 0x00},
        {StartStep::STREAM, SIRM + 0x1C},
    };
    U32 index = 0;
    for (const Case& test : cases) {
        ScriptedTransport::Answer failure;
        // Alternate the failure kinds
        const U32 kind = index % 3;
        failure.silent = (kind == 0);
        failure.gencpStatus = (kind == 1) ? 0x8003 : 0;
        failure.readStatus = (kind == 2) ? TransportStatus::ERROR : TransportStatus::OK;
        const ControlStatus::T status =
            (kind == 0) ? ControlStatus::TIMEOUT : ((kind == 1) ? ControlStatus::REFUSED : ControlStatus::IO_ERROR);
        this->camera.answer(test.address, failure);
        this->requestStart(index + 1);
        this->expectFaulted();
        ASSERT_EVENTS_ControlFailed_SIZE(index + 1);
        ASSERT_EVENTS_ControlFailed(index, test.step, test.address, status, (kind == 1) ? 0x8003 : 0);
        ASSERT_EQ(this->camera.writeCount(this->address("AcquisitionStart")), 0u);
        this->camera.clearAnswers();
        index++;
    }
    // A disconnect on the control channel
    ScriptedTransport::Answer gone;
    gone.readStatus = TransportStatus::DISCONNECTED;
    this->camera.answer(0x0000, gone);
    this->requestStart(50);
    this->expectFaulted();
    ASSERT_EVENTS_ControlFailed(index, StartStep::BOOTSTRAP, 0x0000, ControlStatus::DISCONNECTED, 0);
    this->camera.clearAnswers();
    this->startCapture(51);
}

void CameraManagerTester::StopNotAcknowledged() {
    ScriptedTransport::Answer silent;
    silent.silent = true;
    ScriptedTransport::Answer refused;
    refused.gencpStatus = 0x8002;
    this->startCapture(1);
    this->camera.answer(this->address("AcquisitionStop"), silent);
    this->requestStop();
    this->expectFaulted();
    ASSERT_EVENTS_CaptureStopFailed_SIZE(1);
    ASSERT_EVENTS_CaptureStopFailed(0, ControlStatus::TIMEOUT, 0);
    ASSERT_EVENTS_CaptureStopped_SIZE(0);
    this->camera.clearAnswers();
    this->startCapture(2);
    this->camera.answer(this->address("AcquisitionStop"), refused);
    this->requestStop();
    this->expectFaulted();
    ASSERT_EVENTS_CaptureStopFailed_SIZE(2);
    ASSERT_EVENTS_CaptureStopFailed(1, ControlStatus::REFUSED, 0x8002);
    ASSERT_GE(this->camera.closeCalls, 2u);
    this->checkBuffers();
}

void CameraManagerTester::LateBufferReturned() {
    // A buffer arriving when idle
    std::vector<U8> memory(8192, 0);
    const Fw::Buffer late(memory.data(), memory.size(), 99);
    this->sendProductResponse(CameraManager::ContainerId::Image, late, Fw::Success::SUCCESS);
    this->dispatchAll();
    ASSERT_from_bufferReturnOut_SIZE(1);
    ASSERT_EQ(this->fromPortHistory_bufferReturnOut->at(0).fwBuffer.getContext(), 99u);
    ASSERT_EQ(this->fromPortHistory_bufferReturnOut->at(0).fwBuffer.getData(), memory.data());
    // A second buffer while one is held
    this->startCapture(1);
    ASSERT_TRUE(this->component.m_haveBuffer);
    this->sendProductResponse(CameraManager::ContainerId::Image, late, Fw::Success::SUCCESS);
    this->dispatchAll();
    ASSERT_from_bufferReturnOut_SIZE(2);
    // A buffer one byte short of the size asked for
    this->storeFrame(FrameSpec());
    this->autoBuffer = false;
    FrameSpec second;
    second.blockId = 1;
    this->storeFrame(second);
    ASSERT_FALSE(this->component.m_haveBuffer);
    const Fw::Buffer tooSmall(memory.data(), this->lastRequestSize - 1, 98);
    this->sendProductResponse(CameraManager::ContainerId::Image, tooSmall, Fw::Success::SUCCESS);
    this->dispatchAll();
    ASSERT_from_bufferReturnOut_SIZE(3);
    ASSERT_EQ(this->fromPortHistory_bufferReturnOut->at(2).fwBuffer.getContext(), 98u);
    ASSERT_FALSE(this->component.m_haveBuffer);
    // After a stop
    this->requestStop();
    this->sendProductResponse(CameraManager::ContainerId::Image, late, Fw::Success::SUCCESS);
    this->dispatchAll();
    ASSERT_from_bufferReturnOut_SIZE(4);
}

void CameraManagerTester::ThrottleCleared() {
    this->startCapture(1);
    FrameSpec bad;
    bad.width = WIDTH + 1;
    for (U32 i = 0; i < 12; i++) {
        bad.blockId = i;
        this->discardFrame(bad);
    }
    // Throttle of ten
    ASSERT_EVENTS_ImageDiscarded_SIZE(10);
    this->tick();
    ASSERT_TLM_ImagesDiscarded(this->tlmHistory_ImagesDiscarded->size() - 1, 12);
    this->requestStop();
    this->startCapture(2);
    bad.blockId = 0;
    this->discardFrame(bad);
    ASSERT_EVENTS_ImageDiscarded_SIZE(11);
    // The drop event
    this->requestStop();
    this->autoBuffer = false;
    this->startCapture(3);
    FrameSpec frame;
    for (U32 i = 0; i < 12; i++) {
        frame.blockId = i;
        this->queueFrame(frame);
        ASSERT_TRUE(this->pump([this, i]() { return this->component.m_dropped == (i + 1); }));
    }
    ASSERT_EVENTS_ImagesDroppedNoBuffer_SIZE(10);
    this->requestStop();
    this->pendingRequests = 0;
    this->startCapture(4);
    this->queueFrame(frame);
    ASSERT_TRUE(this->pump([this]() { return this->component.m_dropped == 13; }));
    ASSERT_EVENTS_ImagesDroppedNoBuffer_SIZE(11);
}

void CameraManagerTester::QueueOverflow() {
    this->paramSet_IMAGE_TIMEOUT(60000, Fw::ParamValid::VALID);
    this->component.loadParameters();
    this->startCapture(1);
    this->storeFrame(FrameSpec());
    // Twice the queue size of ticks and pings: those beyond the queue are dropped, with no assertion
    for (U32 i = 0; i < TEST_INSTANCE_QUEUE_DEPTH; i++) {
        this->invoke_to_schedIn(0, 0);
        this->invoke_to_pingIn(0, i);
    }
    ASSERT_EQ(this->component.m_queue.getMessagesAvailable(), TEST_INSTANCE_QUEUE_DEPTH);
    this->dispatchAll();
    ASSERT_EQ(this->fromPortHistory_pingOut->size(), TEST_INSTANCE_QUEUE_DEPTH / 2);
    ASSERT_EQ(this->state(), SlotState::CAPTURING);
    FrameSpec next;
    next.blockId = 1;
    this->storeFrame(next);
    ASSERT_EQ(this->productSendHistory->size(), 2u);
}

void CameraManagerTester::StopBounded() {
    this->paramSet_ACK_TIMEOUT(5000, Fw::ParamValid::VALID);
    this->component.loadParameters();
    // A silent camera
    ScriptedTransport::Answer silent;
    silent.silent = true;
    this->startCapture(1);
    this->camera.answer(this->address("AcquisitionStop"), silent);
    this->camera.maxExchangeWaitMs = 0;
    std::chrono::steady_clock::time_point begin = std::chrono::steady_clock::now();
    this->requestStop();
    std::chrono::milliseconds real =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begin);
    this->expectFaulted();
    // The acknowledgement wait is reported, not slept: 1000 ms of it at most, and the park wait is real
    ASSERT_EQ(this->camera.maxExchangeWaitMs, Cfg::ACK_WAIT_MAX_MS);
    ASSERT_LE(real.count(), static_cast<long>(Cfg::READER_PARK_MS));
    this->camera.clearAnswers();
    ASSERT_TRUE(this->waitReaderParked());
    // The worst case in one stop: a camera slow to take the write, no acknowledgement, a slow reset,
    // and a reader that does not park
    this->startCapture(2);
    // The reader is inside a stream read before the read is held
    const U32 waitsBefore = this->camera.emptyStreamWaits;
    ASSERT_TRUE(this->pump([this, waitsBefore]() { return this->camera.emptyStreamWaits > (waitsBefore + 1); }));
    this->camera.holdStream = true;
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    this->camera.answer(this->address("AcquisitionStop"), silent);
    this->camera.writeDelayMs = Cfg::CONTROL_WRITE_MAX_MS;
    this->camera.resetDelayMs = Cfg::STREAM_RESET_MAX_MS;
    this->camera.maxExchangeWaitMs = 0;
    this->camera.totalWaitMs = 0;
    begin = std::chrono::steady_clock::now();
    this->requestStop();
    real = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begin);
    this->camera.writeDelayMs = 0;
    this->camera.resetDelayMs = 0;
    this->camera.clearAnswers();
    this->expectFaulted();
    ASSERT_EVENTS_CaptureStopFailed_SIZE(2);
    ASSERT_EVENTS_CaptureStopFailed(1, ControlStatus::TIMEOUT, 0);
    // One acknowledgement wait, reported and not slept; the write, the reset and the park wait are real time
    ASSERT_EQ(this->camera.totalWaitMs, Cfg::ACK_WAIT_MAX_MS);
    const long realLeast =
        static_cast<long>(Cfg::CONTROL_WRITE_MAX_MS + Cfg::STREAM_RESET_MAX_MS + Cfg::READER_PARK_MS);
    ASSERT_GE(real.count(), realLeast);
    // The limit of SDD 3.6 is 1400 ms; the 100 ms above it is this machine's scheduling (REQ-CamMgr-043: 1500 ms)
    ASSERT_LE(static_cast<long>(this->camera.totalWaitMs) + real.count(), 1500);
    // The buffer of a reader that did not park is kept until the next start
    ASSERT_TRUE(this->component.m_haveBuffer);
    ASSERT_TRUE(this->component.m_closePending);
    this->camera.holdStream = false;
    ASSERT_TRUE(this->waitReaderParked());
    this->startCapture(3);
    this->storeFrame(FrameSpec());
    this->requestStop();
    ASSERT_EQ(this->state(), SlotState::IDLE);
    this->checkBuffers();
}

void CameraManagerTester::NonZeroBaseId() {
    const FwIdType base = 0x4200;
    this->component.setIdBase(base);
    this->setIdBase(base);
    this->sendCmd_DUMP_CONTROL_TRACE(TEST_INSTANCE_ID, 3);
    this->dispatchAll();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_EQ(this->cmdResponseHistory->at(0).cmdSeq, 3u);
    ASSERT_EQ(this->cmdResponseHistory->at(0).response, Fw::CmdResponse::OK);
    ASSERT_EVENTS_ControlTraceDumped_SIZE(1);
    this->paramSet_ACK_TIMEOUT(700, Fw::ParamValid::VALID);
    this->paramSend_ACK_TIMEOUT(TEST_INSTANCE_ID, 4);
    this->dispatchAll();
    ASSERT_CMD_RESPONSE_SIZE(2);
    ASSERT_EQ(this->cmdResponseHistory->at(1).cmdSeq, 4u);
    ASSERT_EQ(this->cmdResponseHistory->at(1).response, Fw::CmdResponse::OK);
    ASSERT_EQ(this->component.ackTimeoutMs(), 700u);
    this->startCapture(1);
    this->storeFrame(FrameSpec());
    Fw::DpContainer container;
    container.setBuffer(this->productSendHistory->at(0).buffer);
    ASSERT_EQ(container.deserializeHeader(), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(container.getId(), base + CameraManager::ContainerId::Image);
    this->tick();
    ASSERT_TLM_State(this->tlmHistory_State->size() - 1, SlotState::CAPTURING);
}

void CameraManagerTester::Ping() {
    this->invoke_to_pingIn(0, 0x1234);
    this->dispatchAll();
    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, 0x1234);
    const U32 key = STest::Pick::any();
    this->startCapture(1);
    this->invoke_to_pingIn(0, key);
    this->dispatchAll();
    ASSERT_from_pingOut(1, key);
}

void CameraManagerTester::CounterLimit() {
    U32 counter = 4294967295u;
    CameraManager::count(counter, 1);
    ASSERT_EQ(counter, 4294967295u);
    counter = 4294967294u;
    CameraManager::count(counter, 1);
    ASSERT_EQ(counter, 4294967295u);
    counter = 4294967290u;
    CameraManager::count(counter, 100);
    ASSERT_EQ(counter, 4294967295u);
    // The discard counter of the component
    this->startCapture(1);
    this->component.m_discarded = 4294967295u;
    FrameSpec bad;
    bad.width = WIDTH + 1;
    this->queueFrame(bad);
    ASSERT_TRUE(this->pump([this]() { return this->eventHistory_ImageDiscarded->size() == 1; }));
    ASSERT_EQ(this->component.m_discarded, 4294967295u);
}

void CameraManagerTester::RequestIdWrap() {
    GenCpControl& control = this->component.m_control;
    ASSERT_EQ(this->camera.open(), TransportStatus::OK);
    control.setNextRequestId(65535);
    U32 value = 0;
    ASSERT_EQ(control.readU32(0x0000, value, 1000).status, ControlStatus::OK);
    ASSERT_EQ(this->camera.lastRequestId, 65535u);
    ASSERT_EQ(control.readU32(0x0000, value, 1000).status, ControlStatus::OK);
    ASSERT_EQ(this->camera.lastRequestId, 1u);
    ASSERT_EQ(value, 0x00010000u);
    ASSERT_EQ(control.readU32(0x0000, value, 1000).status, ControlStatus::OK);
    ASSERT_EQ(this->camera.lastRequestId, 2u);
}

void CameraManagerTester::DropReportResent() {
    this->autoBuffer = false;
    this->startCapture(1);
    this->fillQueue();
    // The reader's drop report meets a full queue
    this->queueFrame(FrameSpec());
    this->waitDropReported();
    ASSERT_EQ(this->readerPendingDrops(), 1u);
    this->dispatchAll();
    ASSERT_EQ(this->readerPendingDrops(), 1u);
    ASSERT_EQ(this->component.m_dropped, 0u);
    // The next report carries it
    FrameSpec second;
    second.blockId = 1;
    this->queueFrame(second);
    ASSERT_TRUE(this->pump([this]() { return this->component.m_dropped == 2; }));
    ASSERT_EVENTS_ImagesDroppedNoBuffer_SIZE(1);
    ASSERT_EVENTS_ImagesDroppedNoBuffer(0, 2);
    ASSERT_TLM_ImagesDropped(this->tlmHistory_ImagesDropped->size() - 1, 2);
    // A lost report with no later frame is counted by the tick
    this->fillQueue();
    FrameSpec third;
    third.blockId = 2;
    this->queueFrame(third);
    this->waitDropReported();
    this->dispatchAll();
    ASSERT_EQ(this->component.m_dropped, 2u);
    this->tick();
    ASSERT_EQ(this->component.m_dropped, 3u);
}

void CameraManagerTester::CommandQueueFull() {
    this->fillQueue();
    this->sendCmd_DUMP_CONTROL_TRACE(TEST_INSTANCE_ID, 77);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CameraManager::OPCODE_DUMP_CONTROL_TRACE, 77, Fw::CmdResponse::BUSY);
    this->dispatchAll();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_EVENTS_ControlTraceDumped_SIZE(0);
    // With room the command runs
    this->sendCmd_DUMP_CONTROL_TRACE(TEST_INSTANCE_ID, 78);
    this->dispatchAll();
    ASSERT_CMD_RESPONSE_SIZE(2);
    ASSERT_CMD_RESPONSE(1, CameraManager::OPCODE_DUMP_CONTROL_TRACE, 78, Fw::CmdResponse::OK);
}

}  // namespace Blackfly
