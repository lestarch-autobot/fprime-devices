// ======================================================================
// \title  TickTests.cpp
// \brief  Tests of the tick period, the slot range, the queue rule and the calls handed to the reader task
// ======================================================================
#include <chrono>
#include <fstream>
#include <thread>

#include "CameraManagerTester.hpp"

namespace Blackfly {

namespace {

//! Milliseconds since a time point
I64 msSince(const std::chrono::steady_clock::time_point& begin) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begin).count();
}

}  // namespace

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

void CameraManagerTester::configureAt(U32 tickMs, Backend::T backend, U8 slot) {
    this->component.configureWithTransport(slot, backend, this->camera, this->traceDirectory.c_str(), tickMs,
                                           MAX_PAYLOAD);
}

void CameraManagerTester::setImageTimeout(U32 timeoutMs) {
    this->paramSet_IMAGE_TIMEOUT(timeoutMs, Fw::ParamValid::VALID);
    this->component.loadParameters();
}

bool CameraManagerTester::waitReaderCallEnded() {
    return this->pump([this]() {
        this->component.m_readerLock.lock();
        const bool ended = this->component.m_reader.call == CameraManager::ReaderCall::NONE;
        this->component.m_readerLock.unLock();
        return ended;
    });
}

void CameraManagerTester::expectTimeoutAtTick(U32 faultTick, U32 timeoutMs, U32 stored) {
    ASSERT_GT(faultTick, 0u);
    const FwSizeType before = this->eventHistory_ImageTimeout->size();
    this->tick(faultTick - 1);
    ASSERT_EQ(this->state(), SlotState::CAPTURING);
    ASSERT_EQ(this->eventHistory_ImageTimeout->size(), before);
    this->tick();
    this->expectFaulted();
    ASSERT_EQ(this->eventHistory_ImageTimeout->size(), before + 1);
    ASSERT_EQ(this->eventHistory_ImageTimeout->at(before).timeoutMs, timeoutMs);
    ASSERT_EQ(this->eventHistory_ImageTimeout->at(before).stored, stored);
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void CameraManagerTester::ImageTimeoutAtTickPeriods() {
    struct Case {
        U32 tickMs;
        U32 timeoutMs;
        U32 faultTick;
    };
    const Case cases[] = {{100, 5000, 51}, {1000, 5000, 6}, {100, 5050, 52}};
    for (const Case& item : cases) {
        CameraManagerTester other(false);
        other.configureAt(item.tickMs);
        other.setImageTimeout(item.timeoutMs);
        other.startCapture(1);
        other.expectTimeoutAtTick(item.faultTick, item.timeoutMs, 0);
    }
    {
        // The largest timeout: its tick count does not wrap
        CameraManagerTester other(false);
        other.configureAt(100);
        other.setImageTimeout(4294967295u);
        other.startCapture(1);
        other.tick(100);
        ASSERT_EQ(other.state(), SlotState::CAPTURING);
        ASSERT_EQ(other.eventHistory_ImageTimeout->size(), 0u);
    }
    {
        // A frame restarts the count
        CameraManagerTester other(false);
        other.configureAt(100);
        other.setImageTimeout(5000);
        other.startCapture(1);
        other.tick(30);
        other.storeFrame(FrameSpec());
        other.expectTimeoutAtTick(51, 5000, 1);
    }
    {
        // The parameter is read at each tick
        CameraManagerTester other(false);
        other.configureAt(100);
        other.setImageTimeout(5000);
        other.startCapture(1);
        other.tick(20);
        ASSERT_EQ(other.state(), SlotState::CAPTURING);
        other.setImageTimeout(1000);
        other.expectTimeoutAtTick(1, 1000, 0);
    }
}

void CameraManagerTester::TicksBeforeArmNotCounted() {
    {
        CameraManagerTester other(false);
        other.configureAt(100);
        other.setImageTimeout(1000);
        // 14 ticks arrive while the last slice of the start runs: they are queued before the ARM message
        bool sent = false;
        other.camera.onControl = [&other, &sent]() {
            if ((not sent) && (other.component.m_start.step == StartStep::START)) {
                sent = true;
                for (U32 i = 0; i < 14; i++) {
                    other.invoke_to_schedIn(0, 0);
                }
            }
        };
        other.requestStart(1);
        other.camera.onControl = nullptr;
        ASSERT_TRUE(sent);
        ASSERT_EQ(other.state(), SlotState::CAPTURING);
        ASSERT_EQ(other.eventHistory_ImageTimeout->size(), 0u);
        ASSERT_TRUE(other.component.m_armed);
        ASSERT_EQ(other.component.m_ticksSinceImage, 0u);
        other.expectTimeoutAtTick(11, 1000, 0);
    }
    {
        // A stop between the capturing report and the ARM step
        CameraManagerTester other(false);
        other.configureAt(100);
        other.setImageTimeout(1000);
        bool sent = false;
        other.camera.onControl = [&other, &sent]() {
            if ((not sent) && (other.component.m_start.step == StartStep::START)) {
                sent = true;
                other.invoke_to_captureIn(0, false, 0);
            }
        };
        other.requestStart(1);
        other.camera.onControl = nullptr;
        ASSERT_TRUE(sent);
        ASSERT_EQ(other.state(), SlotState::IDLE);
        ASSERT_EQ(other.eventHistory_CaptureStarted->size(), 1u);
        ASSERT_EQ(other.eventHistory_CaptureStopped->size(), 1u);
        ASSERT_EQ(other.eventHistory_CaptureStartAbandoned->size(), 0u);
        ASSERT_FALSE(other.component.m_armed);
        const FwSizeType events = other.eventsSize;
        other.tick(20);
        ASSERT_EQ(other.eventsSize, events);
        ASSERT_EQ(other.state(), SlotState::IDLE);
    }
}

void CameraManagerTester::StartIndependentOfTicks() {
    const U32 periods[] = {100, 1000};
    const U32 tickCounts[] = {0, 1, 20};
    std::vector<U32> baseline;
    U32 baselineWaitMs = 0;
    for (const U32 period : periods) {
        for (const U32 ticks : tickCounts) {
            CameraManagerTester other(false);
            other.configureAt(period);
            other.camera.answerDelayMs = 40;
            other.invoke_to_captureIn(0, true, 1);
            U32 dispatched = 0;
            for (; (dispatched < 100000) && (other.component.m_queue.getMessagesAvailable() > 0); dispatched++) {
                const bool wasStep = other.component.m_start.active;
                (void)dispatchOne(other.component);
                // Ticks between the startStep messages: sent when the queue holds only the next of them
                if (wasStep && other.component.m_start.active &&
                    (other.component.m_queue.getMessagesAvailable() == 1)) {
                    for (U32 i = 0; i < ticks; i++) {
                        other.invoke_to_schedIn(0, 0);
                    }
                }
            }
            ASSERT_LT(dispatched, 100000u);
            ASSERT_EQ(other.state(), SlotState::CAPTURING) << period << " " << ticks;
            std::vector<U32> addresses;
            for (const ScriptedTransport::Write& write : other.camera.writes()) {
                addresses.push_back(write.address);
            }
            if (baseline.empty()) {
                baseline = addresses;
                baselineWaitMs = other.camera.totalWaitMs;
                ASSERT_GT(baseline.size(), 0u);
            }
            ASSERT_EQ(addresses, baseline) << period << " " << ticks;
            ASSERT_EQ(other.camera.totalWaitMs, baselineWaitMs) << period << " " << ticks;
        }
    }
}

void CameraManagerTester::TickFloodWhileBusy() {
    CameraManagerTester other(false);
    other.configureAt(100);
    ASSERT_EQ(TEST_INSTANCE_QUEUE_DEPTH, 32u);
    // A capture that leaves a buffer request unanswered
    other.autoBuffer = false;
    other.startCapture(1);
    other.requestStop();
    ASSERT_EQ(other.state(), SlotState::IDLE);
    ASSERT_EQ(other.pendingRequests, 1u);
    other.clearHistory();
    // While one startStep message is handled: the inputs of 1500 ms, then more ticks than the queue holds
    bool sent = false;
    other.camera.onControl = [&other, &sent]() {
        if (not sent) {
            sent = true;
            for (U32 i = 0; i < 16; i++) {
                other.invoke_to_schedIn(0, 0);
            }
            other.invoke_to_pingIn(0, 0x11);
            other.invoke_to_pingIn(0, 0x12);
            other.invoke_to_captureIn(0, true, 3);
            other.invoke_to_captureIn(0, false, 0);
            other.sendBuffer();
            ASSERT_EQ(other.component.m_queue.getMessagesAvailable(), 21u);
            for (U32 i = 16; i < 40; i++) {
                other.invoke_to_schedIn(0, 0);
            }
            ASSERT_EQ(other.component.m_queue.getMessagesAvailable(), TEST_INSTANCE_QUEUE_DEPTH);
        }
    };
    other.requestStart(2);
    other.camera.onControl = nullptr;
    ASSERT_TRUE(sent);
    other.dispatchAll();
    ASSERT_EQ(other.fromPortHistory_pingOut->size(), 2u);
    ASSERT_EQ(other.eventHistory_CaptureStartIgnored->size(), 1u);
    ASSERT_EQ(other.eventHistory_CaptureStartAbandoned->size(), 1u);
    ASSERT_EQ(other.eventHistory_ImageTimeout->size(), 0u);
    ASSERT_EQ(other.state(), SlotState::IDLE);
    ASSERT_EQ(other.buffersReturned, other.buffersGiven);
    other.tick(20);
    ASSERT_EQ(other.eventHistory_ImageTimeout->size(), 0u);
    ASSERT_EQ(other.state(), SlotState::IDLE);
}

namespace {

// Releases the held calls of a stand-in when a test leaves its block, so that a failed assertion leaves no
// reader inside a call
struct HoldGuard {
    explicit HoldGuard(ScriptedTransport& camera) : m_camera(camera) {}
    ~HoldGuard() {
        this->m_camera.holdOpen = false;
        this->m_camera.holdRecover = false;
    }
    ScriptedTransport& m_camera;
};

}  // namespace

void CameraManagerTester::OpenWaitBounded() {
    const Backend::T backends[] = {Backend::USB3, Backend::SOCKET};
    for (const Backend::T backend : backends) {
        CameraManagerTester other(false);
        other.configureAt(100, backend);
        const HoldGuard guard(other.camera);
        other.camera.holdOpen = true;
        const std::chrono::steady_clock::time_point begin = std::chrono::steady_clock::now();
        other.requestStart(1);
        const I64 usedMs = msSince(begin);
        ASSERT_GE(usedMs, static_cast<I64>(Cfg::OPEN_WAIT_MAX_MS) - 5);
        ASSERT_LE(usedMs, static_cast<I64>(Cfg::OPEN_WAIT_MAX_MS) + 400);
        other.expectFaulted();
        ASSERT_EQ(other.eventHistory_CameraOpenFailed->size(), 1u);
        ASSERT_EQ(other.eventHistory_CameraOpenFailed->at(0).backend, backend);
        ASSERT_EQ(other.eventHistory_CameraOpenFailed->at(0).status, ControlStatus::TIMEOUT);
        // The component thread goes on
        other.invoke_to_pingIn(0, 0x21);
        other.requestStop();
        other.tick(40);
        ASSERT_EQ(other.fromPortHistory_pingOut->size(), 1u);
        ASSERT_EQ(other.eventHistory_CaptureStopIgnored->size(), 1u);
        // A second start with the call not returned: refused at once, no transport call
        const std::chrono::steady_clock::time_point second = std::chrono::steady_clock::now();
        other.requestStart(2);
        ASSERT_LE(msSince(second), 200);
        other.expectFaulted();
        ASSERT_EQ(other.eventHistory_CameraOpenFailed->size(), 2u);
        ASSERT_EQ(other.eventHistory_CameraOpenFailed->at(1).status, ControlStatus::TIMEOUT);
        ASSERT_EQ(other.camera.opensReturned, 0u);
        ASSERT_EQ(other.camera.closeCalls, 0u);
        ASSERT_EQ(other.camera.controlWrites, 0u);
        ASSERT_EQ(other.camera.resetCalls, 0u);
        // The call returns: the reader closes the transport and parks
        other.camera.holdOpen = false;
        ASSERT_TRUE(other.waitReaderCallEnded());
        ASSERT_EQ(other.camera.opensReturned, 1u);
        ASSERT_EQ(other.camera.openCalls, 1u);
        ASSERT_EQ(other.camera.closeCalls, 1u);
        ASSERT_FALSE(other.camera.isOpen());
        // A third start waits for its open: no exchange before the open has returned
        other.camera.openHoldMs = 200;
        other.startCapture(3);
        ASSERT_EQ(other.camera.openCalls, 2u);
        ASSERT_EQ(other.camera.writesAtOpen, 0u);
        ASSERT_GT(other.camera.controlWrites, 0u);
    }
    {
        // A clear-halt that does not return
        CameraManagerTester other(false);
        other.configureAt(100);
        const HoldGuard guard(other.camera);
        other.camera.holdRecover = true;
        other.invoke_to_captureIn(0, true, 1);
        // The message that hands the clear-halt over makes no control write and no stream reset, and takes the
        // wait and no more
        U32 recoverMessages = 0;
        for (U32 i = 0; (i < 10000) && (other.component.m_queue.getMessagesAvailable() > 0); i++) {
            const U32 writesBefore = other.camera.controlWrites;
            const U32 resetsBefore = other.camera.resetCalls;
            const U32 recoversBefore = other.camera.recoverCalls;
            const std::chrono::steady_clock::time_point begin = std::chrono::steady_clock::now();
            (void)dispatchOne(other.component);
            if (other.camera.recoverCalls != recoversBefore) {
                recoverMessages++;
                ASSERT_EQ(other.camera.controlWrites, writesBefore);
                ASSERT_EQ(other.camera.resetCalls, resetsBefore);
                ASSERT_GE(msSince(begin), static_cast<I64>(Cfg::OPEN_WAIT_MAX_MS) - 5);
                ASSERT_LE(msSince(begin), static_cast<I64>(Cfg::BUSY_MAX_MS));
            }
        }
        ASSERT_EQ(recoverMessages, 1u);
        other.expectFaulted();
        ASSERT_EQ(other.eventHistory_ControlFailed->size(), 1u);
        ASSERT_EQ(other.eventHistory_ControlFailed->at(0).step, StartStep::RESET);
        ASSERT_EQ(other.eventHistory_ControlFailed->at(0).status, ControlStatus::TIMEOUT);
        ASSERT_EQ(other.camera.recoverCalls, 1u);
        const U32 writes = other.camera.controlWrites;
        const U32 resets = other.camera.resetCalls;
        other.requestStop();
        other.tick(40);
        other.requestStart(2);
        other.expectFaulted();
        ASSERT_EQ(other.eventHistory_CameraOpenFailed->size(), 1u);
        ASSERT_EQ(other.camera.controlWrites, writes);
        ASSERT_EQ(other.camera.resetCalls, resets);
        ASSERT_EQ(other.camera.closeCalls, 0u);
        other.camera.holdRecover = false;
        ASSERT_TRUE(other.waitReaderCallEnded());
        ASSERT_EQ(other.camera.closeCalls, 1u);
        other.startCapture(3);
    }
    {
        // stopReader with the call not returned
        CameraManagerTester other(false);
        other.configureAt(100);
        const HoldGuard guard(other.camera);
        other.camera.holdOpen = true;
        other.requestStart(1);
        other.expectFaulted();
        const std::chrono::steady_clock::time_point begin = std::chrono::steady_clock::now();
        other.component.stopReader();
        // It waits STOP_MAX_MS for the call, and leaves the reader unjoined
        ASSERT_GE(msSince(begin), static_cast<I64>(Cfg::STOP_MAX_MS) - 5);
        ASSERT_LE(msSince(begin), static_cast<I64>(Cfg::STOP_MAX_MS) + 200);
        ASSERT_TRUE(other.component.m_readerStarted);
        ASSERT_EQ(other.camera.closeCalls, 0u);
        other.camera.holdOpen = false;
        ASSERT_TRUE(other.pump([&other]() { return other.camera.closeCalls == 1; }));
        ASSERT_TRUE(other.waitReaderCallEnded());
        other.component.stopReader();
        ASSERT_FALSE(other.component.m_readerStarted);
    }
    {
        // stopReader with a call that returns during its wait: the reader is joined
        CameraManagerTester other(false);
        other.configureAt(100);
        const HoldGuard guard(other.camera);
        other.camera.holdOpen = true;
        other.requestStart(1);
        other.expectFaulted();
        std::thread release([&other]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            other.camera.holdOpen = false;
        });
        const std::chrono::steady_clock::time_point begin = std::chrono::steady_clock::now();
        other.component.stopReader();
        release.join();
        ASSERT_LT(msSince(begin), static_cast<I64>(Cfg::STOP_MAX_MS));
        ASSERT_FALSE(other.component.m_readerStarted);
        ASSERT_GE(other.camera.closeCalls, 1u);
    }
    {
        // The open returns as the wait ends, and the reader hands its result over before the component thread
        // takes the mutex: the start goes on with the result
        CameraManagerTester other(false);
        other.configureAt(100);
        const HoldGuard guard(other.camera);
        other.camera.holdOpen = true;
        other.component.m_waitHookArgument = &other;
        other.component.m_waitHook = [](void* argument) {
            CameraManagerTester* const tester = static_cast<CameraManagerTester*>(argument);
            tester->camera.holdOpen = false;
            bool handed = false;
            for (U32 i = 0; (i < 5000) && (not handed); i++) {
                tester->component.m_readerLock.lock();
                handed = tester->component.m_reader.resultReady;
                tester->component.m_readerLock.unLock();
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        };
        other.requestStart(1);
        other.component.m_waitHook = nullptr;
        ASSERT_EQ(other.state(), SlotState::CAPTURING);
        ASSERT_EQ(other.eventHistory_CameraOpenFailed->size(), 0u);
        ASSERT_EQ(other.camera.closeCalls, 0u);
        // The give of that result was taken: the wait of the next handed call is a wait
        other.requestStop();
        ASSERT_EQ(other.state(), SlotState::IDLE);
        other.camera.holdRecover = true;
        const std::chrono::steady_clock::time_point begin = std::chrono::steady_clock::now();
        other.requestStart(2);
        ASSERT_GE(msSince(begin), static_cast<I64>(Cfg::OPEN_WAIT_MAX_MS) - 5);
        other.expectFaulted();
        other.camera.holdRecover = false;
        ASSERT_TRUE(other.waitReaderCallEnded());
    }
}

void CameraManagerTester::ConfigureAsserts() {
    struct Case {
        FwSizeType queue;
        U32 tickMs;
        U32 maxPayload;
        bool asserts;
    };
    const Case cases[] = {{32, 0, MAX_PAYLOAD, true},    {32, 100, 0, true},
                          {31, 100, MAX_PAYLOAD, true},  {18, 1000, MAX_PAYLOAD, true},
                          {32, 100, MAX_PAYLOAD, false}, {19, 1000, MAX_PAYLOAD, false}};
    for (const Case& item : cases) {
        CameraManager bare("Bare");
        bare.init(item.queue, TEST_INSTANCE_ID + 0x1000);
        if (item.asserts) {
            ASSERT_DEATH(bare.configureWithTransport(SLOT, Backend::USB3, this->camera, this->traceDirectory.c_str(),
                                                     item.tickMs, item.maxPayload),
                         "")
                << item.queue << " " << item.tickMs;
        } else {
            bare.configureWithTransport(SLOT, Backend::USB3, this->camera, this->traceDirectory.c_str(), item.tickMs,
                                        item.maxPayload);
            ASSERT_TRUE(bare.m_configured);
            bare.stopReader();
        }
        bare.deinit();
    }
}

void CameraManagerTester::CameraLostWhileIdle() {
    this->startCapture(1);
    this->storeFrame(FrameSpec());
    this->requestStop();
    ASSERT_EQ(this->state(), SlotState::IDLE);
    ASSERT_TRUE(this->camera.isOpen());
    this->camera.lost = true;
    const FwSizeType events = this->eventsSize;
    const FwSizeType reports = this->fromPortHistory_statusOut->size();
    this->tick(5);
    ASSERT_EQ(this->eventsSize, events);
    ASSERT_EQ(this->fromPortHistory_statusOut->size(), reports);
    const FwSizeType products = this->productSendHistory->size();
    const U32 closes = this->camera.closeCalls;
    this->requestStart(2);
    this->expectFaulted();
    ASSERT_EVENTS_ControlFailed_SIZE(1);
    ASSERT_EQ(this->eventHistory_ControlFailed->at(0).status, ControlStatus::DISCONNECTED);
    ASSERT_EQ(this->productSendHistory->size(), products);
    ASSERT_TRUE(this->waitReaderParked());
    ASSERT_EQ(this->camera.closeCalls, closes + 1);
    this->camera.lost = false;
    const U32 opens = this->camera.openCalls;
    this->startCapture(3);
    ASSERT_EQ(this->camera.openCalls, opens + 1);
    this->storeFrame(FrameSpec());
}

void CameraManagerTester::SlotRange() {
    {
        CameraManagerTester other(false);
        ASSERT_DEATH(other.configureAt(TICK_MS, Backend::USB3, static_cast<U8>(Cfg::MAX_SLOT + 1)), "");
    }
    const U8 slots[] = {static_cast<U8>(Cfg::MAX_SLOT), 0};
    ASSERT_EQ(Cfg::MAX_SLOT, 11u);
    for (const U8 slot : slots) {
        CameraManagerTester other(false);
        other.configureAt(TICK_MS, Backend::USB3, slot);
        other.requestStart(6);
        ASSERT_EQ(other.state(), SlotState::CAPTURING);
        ASSERT_GT(other.fromPortHistory_statusOut->size(), 0u);
        ASSERT_EQ(other.fromPortHistory_statusOut->at(other.fromPortHistory_statusOut->size() - 1).slot, slot);
        other.storeFrame(FrameSpec());
        ASSERT_EQ(other.fromPortHistory_imageStoredOut->size(), 1u);
        ASSERT_EQ(other.fromPortHistory_imageStoredOut->at(0).slot, slot);
        ASSERT_EQ(other.infoOf(other.productSendHistory->at(0).buffer).get_slot(), slot);
        other.sendCmd_DUMP_CONTROL_TRACE(TEST_INSTANCE_ID, 5);
        other.dispatchAll();
        const std::string name =
            other.traceDirectory + "/ControlTrace_slot" + std::to_string(static_cast<U32>(slot)) + "_seq6.txt";
        ASSERT_EQ(other.eventHistory_ControlTraceDumped->size(), 1u);
        const std::ifstream file(name);
        ASSERT_TRUE(file.is_open()) << name;
    }
}

}  // namespace Blackfly
