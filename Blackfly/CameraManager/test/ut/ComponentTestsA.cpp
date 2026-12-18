// ======================================================================
// \title  ComponentTestsA.cpp
// \brief  CameraManager tests: capture start, stop and state
// ======================================================================
#include <chrono>
#include <thread>
#include "CameraManagerTester.hpp"

namespace Blackfly {

void CameraManagerTester::BackendChannel() {
    this->tick();
    ASSERT_TLM_SlotBackend(0, Backend::USB3);
    CameraManagerTester other(false);
    other.configureScripted(Backend::SOCKET);
    other.tick();
    ASSERT_EQ(other.tlmHistory_SlotBackend->at(0).arg, Backend::SOCKET);
}

void CameraManagerTester::StartStopsRunningCamera() {
    this->startCapture(1);
    const std::vector<ScriptedTransport::Write> writes = this->camera.writes();
    ASSERT_EQ(writes[0].address, this->address("AcquisitionStop"));
    ASSERT_EQ(writes[1].address, SIRM + 0x04);
    ASSERT_EQ(writes[1].value, 0u);
    ASSERT_GE(this->camera.resetCalls, 1u);
    ASSERT_GT(this->camera.firstWriteIndex(this->address("AcquisitionMode")), 1);
}

void CameraManagerTester::StartChannels() {
    this->startCapture(42);
    ASSERT_TLM_Sequence(this->tlmHistory_Sequence->size() - 1, 42);
    ASSERT_TLM_CameraSerial(this->tlmHistory_CameraSerial->size() - 1, SERIAL);
    ASSERT_TLM_PayloadSize(this->tlmHistory_PayloadSize->size() - 1, PAYLOAD);
    ASSERT_TLM_ResultingFrameRate(this->tlmHistory_ResultingFrameRate->size() - 1, 2.0);
}

void CameraManagerTester::StartBudget() {
    this->camera.answerDelayMs = 900;
    this->requestStart(1);
    this->expectFaulted();
    ASSERT_EVENTS_ControlFailed_SIZE(1);
    const EventEntry_ControlFailed& event = this->eventHistory_ControlFailed->at(0);
    ASSERT_EQ(event.status, ControlStatus::TIMEOUT);
    // The budget was passed by at most one exchange
    ASSERT_GT(this->component.m_start.waitedMs, Cfg::START_BUDGET_MS);
    ASSERT_LE(this->component.m_start.waitedMs, Cfg::START_BUDGET_MS + 900);
    ASSERT_EQ(this->camera.writeCount(this->address("AcquisitionStart")), 0u);
}

void CameraManagerTester::StartSlices() {
    // Each exchange answers after 40 ms (about 200 exchanges must fit the 10 s start budget); one answers
    // after the longest acknowledgement wait
    this->camera.answerDelayMs = 40;
    ScriptedTransport::Answer late;
    late.delayMs = Cfg::ACK_WAIT_MAX_MS;
    this->camera.answer(this->address("Height"), late);
    // The first 40 control writes each take the longest time a write may take, in real time
    U32 writes = 0;
    this->camera.onControl = [this, &writes]() {
        writes++;
        this->camera.writeDelayMs = (writes <= 40) ? Cfg::CONTROL_WRITE_MAX_MS : 0;
    };
    this->invoke_to_captureIn(0, true, 1);
    (void)dispatchOne(this->component);
    this->invoke_to_pingIn(0, 0x55);
    U32 worstSliceMs = 0;
    U32 worstSlowWrites = 0;
    U32 slices = 0;
    bool pingBeforeEnd = false;
    for (U32 i = 0; (i < 10000) && (this->component.m_queue.getMessagesAvailable() > 0); i++) {
        // The waits of one message are measured in the transport stand-in, not taken from the component
        // The time of one message: the answer waits the stand-in reports (it does not sleep for them) and
        // the real time, which holds the slow writes
        const U32 before = this->camera.totalWaitMs;
        const U32 writesBefore = writes;
        const bool slow = writes < 40;  // every write of this message is slow when it also ends at or under 40
        const auto begin = std::chrono::steady_clock::now();
        (void)dispatchOne(this->component);
        const U32 realMs = static_cast<U32>(
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begin).count());
        const U32 usedMs = (this->camera.totalWaitMs - before) + realMs;
        worstSliceMs = (usedMs > worstSliceMs) ? usedMs : worstSliceMs;
        if (slow && (writes <= 40) && ((writes - writesBefore) > worstSlowWrites)) {
            worstSlowWrites = writes - writesBefore;
        }
        slices += (usedMs > 0) ? 1 : 0;
        if ((this->fromPortHistory_pingOut->size() == 1) && this->component.m_start.active) {
            pingBeforeEnd = true;
        }
    }
    this->camera.onControl = nullptr;
    ASSERT_EQ(this->state(), SlotState::CAPTURING);
    ASSERT_GT(writes, 40u);
    // While the writes are slow a slice ends on the clock: the third write of 100 ms passes 250 ms. Counted
    // by acknowledgement waits alone (40 ms each) a slice would hold seven
    ASSERT_EQ(worstSlowWrites, 3u);
    // A slice ends at the first exchange that brings its waits or its time to START_SLICE_MS: the worst one
    // is just under that, then one more write and the late answer
    ASSERT_LE(worstSliceMs, Cfg::START_SLICE_MS + Cfg::CONTROL_WRITE_MAX_MS + Cfg::ACK_WAIT_MAX_MS);
    ASSERT_GE(worstSliceMs, Cfg::ACK_WAIT_MAX_MS);
    // Every other slice stops at the seventh answer (280 ms)
    ASSERT_GT(slices, 20u);
    ASSERT_TRUE(pingBeforeEnd);
    ASSERT_from_pingOut(0, 0x55);
}

void CameraManagerTester::StartStepResent() {
    this->invoke_to_captureIn(0, true, 1);
    (void)dispatchOne(this->component);
    // The first slice opens the transport and ends
    (void)dispatchOne(this->component);
    // Fill the queue while the first slice runs: its next startStep message is refused
    bool filled = false;
    this->camera.onControl = [this, &filled]() {
        if (not filled) {
            filled = true;
            this->fillQueue();
        }
    };
    (void)dispatchOne(this->component);
    this->camera.onControl = nullptr;
    ASSERT_TRUE(filled);
    ASSERT_TRUE(this->component.m_start.stepLost);
    this->dispatchAll();
    ASSERT_TRUE(this->component.m_start.active);
    ASSERT_NE(this->state(), SlotState::CAPTURING);
    this->tick();
    ASSERT_EQ(this->state(), SlotState::CAPTURING);
    ASSERT_EVENTS_CaptureStarted_SIZE(1);
    // The same for the ARM message: refused by a full queue, sent again at the next tick
    CameraManagerTester other(false);
    other.configureAt(100);
    other.setImageTimeout(1000);
    // No buffer answer: it would meet the full queue
    other.autoBuffer = false;
    bool otherFilled = false;
    other.camera.onControl = [&other, &otherFilled]() {
        if ((not otherFilled) && (other.component.m_start.step == StartStep::START)) {
            otherFilled = true;
            other.fillQueue();
        }
    };
    other.requestStart(1);
    other.camera.onControl = nullptr;
    ASSERT_TRUE(otherFilled);
    ASSERT_EQ(other.state(), SlotState::CAPTURING);
    ASSERT_TRUE(other.component.m_start.armPending);
    ASSERT_TRUE(other.component.m_start.stepLost);
    ASSERT_FALSE(other.component.m_armed);
    other.tick();
    ASSERT_TRUE(other.component.m_armed);
    other.expectTimeoutAtTick(11, 1000, 0);
}

void CameraManagerTester::StopDuringStart() {
    this->invoke_to_captureIn(0, true, 9);
    (void)dispatchOne(this->component);
    (void)dispatchOne(this->component);
    ASSERT_TRUE(this->component.m_start.active);
    // The stop waits behind the slice already queued; after it no exchange is made
    this->invoke_to_captureIn(0, false, 0);
    (void)dispatchOne(this->component);
    const U32 writes = this->camera.controlWrites;
    this->dispatchAll();
    ASSERT_EQ(this->camera.controlWrites, writes);
    ASSERT_EQ(this->camera.closeCalls, 1u);
    ASSERT_EVENTS_CaptureStartAbandoned_SIZE(1);
    ASSERT_EVENTS_CaptureStartAbandoned(0, 9);
    ASSERT_EQ(this->state(), SlotState::IDLE);
    ASSERT_from_statusOut(this->fromPortHistory_statusOut->size() - 1, SLOT, SlotState::IDLE);
    ASSERT_EVENTS_CaptureStarted_SIZE(0);
    // A new start captures
    this->startCapture(10);
}

void CameraManagerTester::AckWaitCapped() {
    ScriptedTransport::Answer silent;
    silent.silent = true;
    this->camera.answer(0x0000, silent);
    this->paramSet_ACK_TIMEOUT(5000, Fw::ParamValid::VALID);
    this->component.loadParameters();
    this->requestStart(1);
    this->expectFaulted();
    ASSERT_EQ(this->camera.maxExchangeWaitMs, 1000u);
    ASSERT_EQ(this->component.m_start.waitedMs, 1000u);
    this->camera.maxExchangeWaitMs = 0;
    this->paramSet_ACK_TIMEOUT(400, Fw::ParamValid::VALID);
    this->component.loadParameters();
    this->requestStart(2);
    this->expectFaulted();
    ASSERT_EQ(this->camera.maxExchangeWaitMs, 400u);
    ASSERT_EQ(this->component.m_start.waitedMs, 400u);
}

void CameraManagerTester::PayloadTooLarge() {
    this->camera.setRegister(this->address("PayloadSize"), MAX_PAYLOAD + 1);
    this->requestStart(1);
    this->expectFaulted();
    ASSERT_EVENTS_PayloadTooLarge_SIZE(1);
    ASSERT_EVENTS_PayloadTooLarge(0, MAX_PAYLOAD + 1, MAX_PAYLOAD);
    ASSERT_EQ(this->camera.writeCount(this->address("AcquisitionStart")), 0u);
    // A payload of exactly the limit captures: 64 x 64 at 8 bits
    this->camera.setRegister(this->address("PayloadSize"), MAX_PAYLOAD);
    this->camera.setRegister(this->address("Height"), 64);
    this->startCapture(2);
    ASSERT_EVENTS_PayloadTooLarge_SIZE(1);
    FrameSpec frame;
    frame.height = 64;
    frame.validPayload = MAX_PAYLOAD;
    this->storeFrame(frame);
}

void CameraManagerTester::LimitPairOrder() {
    const U32 lower = this->address("AutoExposureExposureTimeLowerLimit");
    const U32 upper = this->address("AutoExposureExposureTimeUpperLimit");
    // Camera pair 100..200, new pair 500..900: the upper limit goes first
    this->camera.setRegister(lower, 100);
    this->camera.setRegister(upper, 200);
    this->paramSet_AUTO_EXPOSURE_EXPOSURE_TIME_LOWER_LIMIT(500.0, Fw::ParamValid::VALID);
    this->paramSet_AUTO_EXPOSURE_EXPOSURE_TIME_UPPER_LIMIT(900.0, Fw::ParamValid::VALID);
    this->component.loadParameters();
    this->startCapture(1);
    ASSERT_EQ(this->camera.writeCount(lower), 1u);
    ASSERT_EQ(this->camera.writeCount(upper), 1u);
    ASSERT_LT(this->camera.firstWriteIndex(upper), this->camera.firstWriteIndex(lower));
    ASSERT_EQ(this->camera.getRegister(lower), 500u);
    ASSERT_EQ(this->camera.getRegister(upper), 900u);
    this->requestStop();
    ASSERT_EQ(this->state(), SlotState::IDLE);
    // Camera pair 500..900, new pair 10..50: the lower limit goes first
    this->camera.clearWrites();
    this->paramSet_AUTO_EXPOSURE_EXPOSURE_TIME_LOWER_LIMIT(10.0, Fw::ParamValid::VALID);
    this->paramSet_AUTO_EXPOSURE_EXPOSURE_TIME_UPPER_LIMIT(50.0, Fw::ParamValid::VALID);
    this->component.loadParameters();
    this->startCapture(2);
    ASSERT_EQ(this->camera.writeCount(lower), 1u);
    ASSERT_EQ(this->camera.writeCount(upper), 1u);
    ASSERT_LT(this->camera.firstWriteIndex(lower), this->camera.firstWriteIndex(upper));
    ASSERT_EQ(this->camera.getRegister(lower), 10u);
    ASSERT_EQ(this->camera.getRegister(upper), 50u);
}

void CameraManagerTester::TimeoutZero() {
    this->paramSet_ACK_TIMEOUT(0, Fw::ParamValid::VALID);
    this->component.loadParameters();
    this->camera.answerDelayMs = 1;
    this->requestStart(1);
    this->expectFaulted();
    ASSERT_EVENTS_ControlFailed_SIZE(1);
    ASSERT_EVENTS_ControlFailed(0, StartStep::BOOTSTRAP, 0x0000, ControlStatus::TIMEOUT, 0);
    ASSERT_EQ(this->camera.controlWrites, 1u);
    this->camera.answerDelayMs = 0;
    this->paramSet_ACK_TIMEOUT(1000, Fw::ParamValid::VALID);
    this->paramSet_IMAGE_TIMEOUT(0, Fw::ParamValid::VALID);
    this->component.loadParameters();
    this->startCapture(2);
    this->tick();
    this->expectFaulted();
    ASSERT_EVENTS_ImageTimeout_SIZE(1);
    ASSERT_EVENTS_ImageTimeout(0, 0, 0);
}

void CameraManagerTester::FailedStartStoresNothing() {
    ScriptedTransport::Answer refused;
    refused.gencpStatus = 0x8002;
    ScriptedTransport::Answer silent;
    silent.silent = true;
    // Open failure
    this->camera.openStatus = TransportStatus::ERROR;
    this->requestStart(1);
    this->expectFaulted();
    this->camera.openStatus = TransportStatus::OK;
    // Identity mismatch
    this->camera.setRegister(0x0000, 0x00020000u);
    this->requestStart(2);
    this->expectFaulted();
    this->camera.setRegister(0x0000, 0x00010000u);
    // Refused parameter
    this->camera.answer(this->address("ExposureTime"), refused);
    this->requestStart(3);
    this->expectFaulted();
    this->camera.clearAnswers();
    // Control failure
    this->camera.answer(SIRM + 0x10, silent);
    this->requestStart(4);
    this->expectFaulted();
    this->camera.clearAnswers();
    // Payload too large
    this->camera.setRegister(this->address("PayloadSize"), MAX_PAYLOAD + 1);
    this->requestStart(5);
    this->expectFaulted();
    this->camera.setRegister(this->address("PayloadSize"), PAYLOAD);
    ASSERT_EQ(this->camera.writeCount(this->address("AcquisitionStart")), 0u);
    // Start not acknowledged
    this->camera.answer(this->address("AcquisitionStart"), silent);
    this->requestStart(6);
    this->expectFaulted();
    ASSERT_EVENTS_CaptureStartNotAcknowledged_SIZE(1);
    this->camera.clearAnswers();
    ASSERT_TRUE(this->waitReaderParked());
    // A complete frame waits on the stream: nothing reads it and nothing is stored
    this->queueFrame(FrameSpec());
    const FwSizeType queued = this->camera.streamQueued();
    ASSERT_GT(queued, 0u);
    this->tick(2);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    this->dispatchAll();
    ASSERT_EQ(this->camera.streamQueued(), queued);
    ASSERT_EQ(this->productSendHistory->size(), 0u);
    ASSERT_from_imageStoredOut_SIZE(0);
    ASSERT_EVENTS_CaptureStarted_SIZE(0);
    ASSERT_TRUE(this->waitReaderParked());
    this->checkBuffers();
}

void CameraManagerTester::StopReportsIdle() {
    this->startCapture(5);
    ASSERT_TRUE(this->pump([this]() { return this->component.m_haveBuffer; }));
    this->camera.clearWrites();
    this->requestStop();
    ASSERT_EQ(this->camera.writeCount(this->address("AcquisitionStop")), 1u);
    ASSERT_EQ(this->state(), SlotState::IDLE);
    ASSERT_from_statusOut(this->fromPortHistory_statusOut->size() - 1, SLOT, SlotState::IDLE);
    ASSERT_from_bufferReturnOut_SIZE(1);
    ASSERT_EVENTS_CaptureStopped_SIZE(1);
    ASSERT_EVENTS_CaptureStopped(0, 5, 0, 0, 0);
    this->checkBuffers();
}

void CameraManagerTester::StartWhileCapturing() {
    this->startCapture(5);
    const U32 writes = this->camera.controlWrites;
    this->requestStart(6);
    ASSERT_EVENTS_CaptureStartIgnored_SIZE(1);
    ASSERT_EVENTS_CaptureStartIgnored(0, 6, 5);
    ASSERT_EQ(this->camera.controlWrites, writes);
    ASSERT_EQ(this->state(), SlotState::CAPTURING);
    ASSERT_EQ(this->component.m_sequence, 5u);
}

void CameraManagerTester::StopWhileNotCapturing() {
    this->requestStop();
    ASSERT_EVENTS_CaptureStopIgnored_SIZE(1);
    ASSERT_EVENTS_CaptureStopIgnored(0, SlotState::IDLE);
    ASSERT_from_statusOut_SIZE(0);
    ASSERT_EQ(this->camera.openCalls + this->camera.controlWrites + this->camera.closeCalls, 0u);
    this->camera.openStatus = TransportStatus::ERROR;
    this->requestStart(1);
    this->expectFaulted();
    const FwSizeType reports = this->fromPortHistory_statusOut->size();
    const U32 calls = this->camera.openCalls + this->camera.controlWrites + this->camera.closeCalls;
    this->requestStop();
    ASSERT_EVENTS_CaptureStopIgnored_SIZE(2);
    ASSERT_EVENTS_CaptureStopIgnored(1, SlotState::FAULTED);
    ASSERT_from_statusOut_SIZE(reports);
    ASSERT_EQ(this->camera.openCalls + this->camera.controlWrites + this->camera.closeCalls, calls);
}

void CameraManagerTester::StateReports() {
    this->startCapture(1);
    ASSERT_from_statusOut_SIZE(1);
    ASSERT_from_statusOut(0, SLOT, SlotState::CAPTURING);
    ASSERT_TLM_State(this->tlmHistory_State->size() - 1, SlotState::CAPTURING);
    this->requestStop();
    ASSERT_from_statusOut_SIZE(2);
    ASSERT_from_statusOut(1, SLOT, SlotState::IDLE);
    ASSERT_TLM_State(this->tlmHistory_State->size() - 1, SlotState::IDLE);
    this->camera.openStatus = TransportStatus::ERROR;
    this->camera.close();
    this->requestStart(2);
    ASSERT_from_statusOut_SIZE(3);
    ASSERT_from_statusOut(2, SLOT, SlotState::FAULTED);
    ASSERT_TLM_State(this->tlmHistory_State->size() - 1, SlotState::FAULTED);
}

void CameraManagerTester::StartAckTimeout() {
    // Silence
    ScriptedTransport::Answer silent;
    silent.silent = true;
    this->camera.answer(this->address("AcquisitionStart"), silent);
    this->requestStart(1);
    this->expectFaulted();
    ASSERT_EVENTS_CaptureStartNotAcknowledged_SIZE(1);
    ASSERT_EVENTS_CaptureStartNotAcknowledged(0, ControlStatus::TIMEOUT, 0, 1000);
    // Pending acknowledgements up to the timeout
    ScriptedTransport::Answer pending;
    pending.pendingAcks = 5;
    pending.delayMs = 300;
    this->camera.answer(this->address("AcquisitionStart"), pending);
    this->requestStart(2);
    this->expectFaulted();
    ASSERT_EVENTS_CaptureStartNotAcknowledged_SIZE(2);
    ASSERT_EVENTS_CaptureStartNotAcknowledged(1, ControlStatus::TIMEOUT, 0, 1000);
    ASSERT_EVENTS_CaptureStarted_SIZE(0);
}

void CameraManagerTester::StartRefused() {
    ScriptedTransport::Answer refused;
    refused.gencpStatus = 0x8006;
    this->camera.answer(this->address("AcquisitionStart"), refused);
    this->requestStart(1);
    this->expectFaulted();
    ASSERT_EVENTS_CaptureStartNotAcknowledged_SIZE(1);
    ASSERT_EVENTS_CaptureStartNotAcknowledged(0, ControlStatus::REFUSED, 0x8006, 1000);
    ASSERT_EQ(this->camera.closeCalls, 1u);
}

void CameraManagerTester::PendingAckInBudget() {
    ScriptedTransport::Answer pending;
    pending.pendingAcks = 3;
    // Each of the four answers comes just inside its share of the acknowledgement wait
    pending.delayMs = (Cfg::ACK_WAIT_MAX_MS / 4) - 1;
    this->camera.answer(this->address("AcquisitionStart"), pending);
    this->startCapture(1);
    ASSERT_GE(this->camera.maxExchangeWaitMs, (Cfg::ACK_WAIT_MAX_MS / 4) - 1);
    ASSERT_EVENTS_CaptureStartNotAcknowledged_SIZE(0);
    const GenCpControl::TraceEntry& last =
        this->component.m_control.traceEntry(this->component.m_control.traceCount() - 1);
    ASSERT_EQ(last.pendingAcks, 3);
    // The waits of the exchange add up to just under the limit
    ASSERT_EQ(last.waitedMs, 4 * ((Cfg::ACK_WAIT_MAX_MS / 4) - 1));
    ASSERT_EQ(last.status, ControlStatus::OK);
}

void CameraManagerTester::OpenFailure() {
    this->camera.openStatus = TransportStatus::ERROR;
    this->requestStart(1);
    this->expectFaulted();
    ASSERT_EVENTS_CameraOpenFailed_SIZE(1);
    ASSERT_EVENTS_CameraOpenFailed(0, Backend::USB3, ControlStatus::IO_ERROR);
    ASSERT_EQ(this->camera.controlWrites, 0u);
}

// Found at integration with the camera simulator: the SHA-1 of the device description was read from
// inside manifest entry 0, and a camera refuses a read that does not start at a register.
void CameraManagerTester::ManifestEntryReadWhole() {
    ScriptedTransport::Answer refused;
    refused.gencpStatus = 0x8003;
    // Every address inside the entry but its start is refused, as by the simulator
    for (U32 offset = 1; offset < 64; offset++) {
        this->camera.answer(MANIFEST + 8 + offset, refused);
    }
    this->requestStart(1);
    ASSERT_EQ(this->state(), SlotState::CAPTURING);
    ASSERT_EVENTS_ControlFailed_SIZE(0);
    ASSERT_EVENTS_CameraIdentityMismatch_SIZE(0);
}

void CameraManagerTester::IdentityMismatch() {
    struct Case {
        U32 address;
        IdentityItem::T item;
    };
    const Case cases[] = {{0x0000, IdentityItem::GENCP_VERSION},
                          {0x0044, IdentityItem::MODEL},
                          {MANIFEST + 8 + 0x18, IdentityItem::DESCRIPTION},
                          {SBRM + 0x00, IdentityItem::U3V_VERSION},
                          {SBRM + 0x14, IdentityItem::LIMITS},
                          {SBRM + 0x18, IdentityItem::LIMITS}};
    U32 index = 0;
    for (const Case& test : cases) {
        const U32 good = this->camera.getRegister(test.address);
        this->camera.setRegister(test.address, good ^ 0x00FF00FFu);
        this->requestStart(index + 1);
        this->expectFaulted();
        ASSERT_EVENTS_CameraIdentityMismatch_SIZE(index + 1);
        ASSERT_EVENTS_CameraIdentityMismatch(index, test.item);
        ASSERT_EQ(this->camera.writes().size(), 0u);
        this->camera.setRegister(test.address, good);
        index++;
    }
    // Addresses above the range this component reads
    U8 high[8] = {0, 0, 0, 0, 1, 0, 0, 0};
    U8 saved[8];
    GenCpControl::putU32(saved, SIRM);
    GenCpControl::putU32(&saved[4], 0);
    this->camera.setBytes(SBRM + 0x20, high, 8);
    this->requestStart(20);
    this->expectFaulted();
    ASSERT_EVENTS_CameraIdentityMismatch(index, IdentityItem::LIMITS);
    this->camera.setBytes(SBRM + 0x20, saved, 8);
    this->startCapture(21);
}

}  // namespace Blackfly
