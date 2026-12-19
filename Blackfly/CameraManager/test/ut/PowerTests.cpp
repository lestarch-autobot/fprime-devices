// ======================================================================
// \title  PowerTests.cpp
// \brief  Unit tests of CameraManager: auto power and the power-on wait (SDD 3.7)
// ======================================================================
#include <chrono>
#include <map>

#include "CameraManagerTester.hpp"

#define LAST_TLM(name) (this->tlmHistory_##name->at(this->tlmHistory_##name->size() - 1).arg)
#define SET_PRM(NAME, value)                                 \
    do {                                                     \
        this->paramSet_##NAME(value, Fw::ParamValid::VALID); \
        this->paramSend_##NAME(0, 0);                        \
    } while (false)

namespace Blackfly {

namespace {

using Clock = std::chrono::steady_clock;

I64 msSince(Clock::time_point begin) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - begin).count();
}

I64 msBetween(Clock::time_point from, Clock::time_point to) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(to - from).count();
}

//! Longest try of SDD 3.7: an open, one control write and one acknowledgement wait
constexpr I64 TRY_MAX_MS = 2100;
//! Scheduling allowance of this machine for a bound on real time
constexpr I64 SLACK_MS = 150;

//! How the stand-in keeps the camera away
enum class Away { OPEN_FAILS, IDENTITY_TIMEOUT, IDENTITY_DISCONNECTED };

void setAway(ScriptedTransport& camera, Away away, bool isAway) {
    ScriptedTransport::Answer silent;
    silent.silent = true;
    switch (away) {
        case Away::OPEN_FAILS:
            camera.openStatus = isAway ? TransportStatus::ERROR : TransportStatus::OK;
            break;
        case Away::IDENTITY_TIMEOUT:
            if (isAway) {
                camera.answer(0x0000, silent);
            } else {
                camera.clearAnswers();
            }
            break;
        default:
            camera.lost = isAway;
            break;
    }
}

}  // namespace

void CameraManagerTester::AutoPowerOffNoCall() {
    ASSERT_EQ(LAST_TLM(AutoPower), Fw::On::OFF);
    this->startCapture(1);
    this->storeFrame(FrameSpec());
    this->requestStop();
    ASSERT_EQ(this->powerHigh + this->powerLow, 0u);
    ASSERT_from_powerOnOut_SIZE(0);
    // No camera: the start faults after one open, with no wait
    CameraManagerTester other;
    other.camera.openStatus = TransportStatus::ERROR;
    const Clock::time_point begin = Clock::now();
    other.requestStart(2);
    other.expectFaulted();
    ASSERT_LT(msSince(begin), 1000);
    ASSERT_EQ(other.camera.openCalls, 1u);
    ASSERT_EQ(other.eventHistory_CameraOpenFailed->size(), 1u);
    ASSERT_EQ(other.eventHistory_CameraPowerWait->size(), 0u);
    ASSERT_EQ(other.powerHigh + other.powerLow, 0u);
    other.tick(3);
    ASSERT_EQ(other.camera.openCalls, 1u);
}

void CameraManagerTester::AutoPowerCall() {
    this->paramSet_AUTO_POWER(Fw::On::ON, Fw::ParamValid::VALID);
    this->component.loadParameters();
    ASSERT_EQ(LAST_TLM(AutoPower), Fw::On::ON);
    for (U32 start = 1; start <= 3; start++) {
        const U32 transportCalls = this->camera.openCalls + this->camera.controlWrites;
        this->startCapture(start);
        ASSERT_EQ(this->powerHigh, start);
        ASSERT_from_powerOnOut_SIZE(start);
        ASSERT_from_powerOnOut(start - 1, Fw::Logic::HIGH);
        // Before the first transport call of the start
        ASSERT_EQ(this->transportCallsAtPower, transportCalls);
        this->storeFrame(FrameSpec());
        this->tick(2);
        this->requestStop();
        ASSERT_EQ(this->state(), SlotState::IDLE);
    }
    // A start that faults, and a fault during capture
    this->camera.setRegister(this->address("PayloadSize"), IMAGE - 1);
    this->requestStart(4);
    this->expectFaulted();
    this->camera.setRegister(this->address("PayloadSize"), PAYLOAD);
    this->setImageTimeout(1000);
    this->startCapture(5);
    this->tick(5);
    this->expectFaulted();
    ASSERT_EQ(this->powerHigh, 5u);
    ASSERT_EQ(this->powerLow, 0u);
    ASSERT_EVENTS_PowerOnRequestFailed_SIZE(0);
    ASSERT_EVENTS_CameraPowerWait_SIZE(0);
}

void CameraManagerTester::AutoPowerNotConnected() {
    CameraManagerTester other(false);
    other.disconnectPower();
    ASSERT_FALSE(other.component.isConnected_powerOnOut_OutputPort(0));
    other.configureAt(100);
    other.paramSet_AUTO_POWER(Fw::On::ON, Fw::ParamValid::VALID);
    other.component.loadParameters();
    other.camera.openStatus = TransportStatus::ERROR;
    const Clock::time_point begin = Clock::now();
    other.requestStart(1);
    ASSERT_EQ(other.state(), SlotState::IDLE);
    ASSERT_EQ(other.eventHistory_CameraPowerWait->size(), 1u);
    ASSERT_TRUE(other.tickUntil(
        [&other, begin]() {
            if (msSince(begin) >= 2000) {
                other.camera.openStatus = TransportStatus::OK;
            }
            return other.state() == SlotState::CAPTURING;
        },
        5000, 100));
    ASSERT_GE(msSince(begin), 2000);
    ASSERT_LT(msSince(begin), 2000 + 500 + 100 + SLACK_MS);
    ASSERT_EQ(other.powerHigh + other.powerLow, 0u);
    ASSERT_EQ(other.eventHistory_PowerOnRequestFailed->size(), 0u);
    ASSERT_EQ(other.eventHistory_CameraPowerWait->size(), 1u);
    other.storeFrame(FrameSpec());
}

void CameraManagerTester::PowerWaitCameraAppears() {
    const Away aways[] = {Away::OPEN_FAILS, Away::IDENTITY_TIMEOUT, Away::IDENTITY_DISCONNECTED};
    const U32 tickPeriods[] = {100, 1000};
    U32 sequence = 1;
    for (const U32 tickMs : tickPeriods) {
        for (const Away away : aways) {
            CameraManagerTester other(false);
            other.configureAt(tickMs);
            other.paramSet_AUTO_POWER(Fw::On::ON, Fw::ParamValid::VALID);
            other.component.loadParameters();
            setAway(other.camera, away, true);
            const Clock::time_point begin = Clock::now();
            other.requestStart(sequence);
            ASSERT_EQ(other.state(), SlotState::IDLE);
            ASSERT_EQ(other.eventHistory_CameraPowerWait->size(), 1u);
            ASSERT_EQ(other.eventHistory_CameraPowerWait->at(0).sequence, sequence);
            ASSERT_EQ(other.eventHistory_CameraPowerWait->at(0).waitS, 10u);
            bool back = false;
            ASSERT_TRUE(other.tickUntil(
                [&other, begin, away, &back]() {
                    if ((not back) && (msSince(begin) >= 3000)) {
                        back = true;
                        setAway(other.camera, away, false);
                    }
                    return other.state() != SlotState::IDLE;
                },
                8000, tickMs));
            ASSERT_EQ(other.state(), SlotState::CAPTURING) << "tick " << tickMs;
            ASSERT_GE(msSince(begin), 3000);
            // The tries: no closer than POWER_RETRY_MS, each at most one tick after it is due
            const std::vector<Clock::time_point> opens = other.camera.openTimes();
            ASSERT_GE(opens.size(), 3u);
            for (FwSizeType i = 1; i < opens.size(); i++) {
                const I64 spacing = msBetween(opens[i - 1], opens[i]);
                ASSERT_GE(spacing, static_cast<I64>(Cfg::POWER_RETRY_MS)) << "try " << i << " tick " << tickMs;
                ASSERT_LE(spacing, static_cast<I64>(Cfg::POWER_RETRY_MS + tickMs) + SLACK_MS)
                    << "try " << i << " tick " << tickMs;
            }
            ASSERT_EQ(other.eventHistory_CameraPowerWait->size(), 1u);
            ASSERT_EQ(other.eventHistory_CaptureStarted->size(), 1u);
            ASSERT_EQ(other.eventHistory_CameraOpenFailed->size(), 0u);
            ASSERT_EQ(other.eventHistory_ControlFailed->size(), 0u);
            ASSERT_EQ(other.powerHigh, 1u);
            other.storeFrame(FrameSpec());
            other.storeFrame(FrameSpec());
            ASSERT_EQ(other.productSendHistory->size(), 2u);
            sequence++;
        }
    }
}

void CameraManagerTester::PowerWaitCameraLostWhileIdle() {
    this->startCapture(1);
    this->storeFrame(FrameSpec());
    this->requestStop();
    ASSERT_EQ(this->state(), SlotState::IDLE);
    ASSERT_TRUE(this->camera.isOpen());
    this->camera.lost = true;
    SET_PRM(AUTO_POWER, Fw::On::ON);
    this->tick();
    const U32 closes = this->camera.closeCalls;
    const U32 opens = this->camera.openCalls;
    const Clock::time_point begin = Clock::now();
    this->requestStart(2);
    // The first write failed: the transport is closed and the start looks for the camera
    ASSERT_EQ(this->state(), SlotState::IDLE);
    ASSERT_EVENTS_CameraPowerWait_SIZE(1);
    ASSERT_EVENTS_ControlFailed_SIZE(0);
    ASSERT_EQ(this->camera.closeCalls, closes + 1);
    ASSERT_EQ(this->camera.openCalls, opens);
    bool back = false;
    ASSERT_TRUE(this->tickUntil(
        [this, begin, &back]() {
            if ((not back) && (msSince(begin) >= 1500)) {
                back = true;
                this->camera.lost = false;
            }
            return this->state() != SlotState::IDLE;
        },
        6000, 50));
    ASSERT_EQ(this->state(), SlotState::CAPTURING);
    ASSERT_GE(this->camera.openCalls, opens + 2);
    ASSERT_EVENTS_CameraPowerWait_SIZE(1);
    this->storeFrame(FrameSpec());
    this->requestStop();
    // With AUTO_POWER off the same start faults
    SET_PRM(AUTO_POWER, Fw::On::OFF);
    this->tick();
    this->camera.lost = true;
    this->requestStart(3);
    this->expectFaulted();
    ASSERT_EVENTS_ControlFailed_SIZE(1);
    ASSERT_EQ(this->eventHistory_ControlFailed->at(0).status, ControlStatus::DISCONNECTED);
    ASSERT_EVENTS_CameraPowerWait_SIZE(1);
    this->camera.lost = false;
}

void CameraManagerTester::PowerWaitExpires() {
    const Away aways[] = {Away::OPEN_FAILS, Away::IDENTITY_TIMEOUT};
    const U32 tickMs = 100;
    for (const Away away : aways) {
        CameraManagerTester other(false);
        other.configureAt(tickMs);
        other.paramSet_AUTO_POWER(Fw::On::ON, Fw::ParamValid::VALID);
        other.paramSet_POWER_ON_WAIT(2, Fw::ParamValid::VALID);
        other.component.loadParameters();
        setAway(other.camera, away, true);
        const Clock::time_point begin = Clock::now();
        other.requestStart(1);
        ASSERT_EQ(other.eventHistory_CameraPowerWait->size(), 1u);
        ASSERT_EQ(other.eventHistory_CameraPowerWait->at(0).waitS, 2u);
        // Ten ticks dropped during the wait do not change its length
        std::this_thread::sleep_for(std::chrono::milliseconds(10 * tickMs));
        ASSERT_TRUE(other.tickUntil([&other]() { return other.state() == SlotState::FAULTED; }, 6000, tickMs));
        const I64 took = msSince(begin);
        ASSERT_GE(took, 2000);
        ASSERT_LE(took, 2000 + TRY_MAX_MS + static_cast<I64>(tickMs) + SLACK_MS);
        // No try began after the wait
        const std::vector<Clock::time_point> opens = other.camera.openTimes();
        ASSERT_GE(opens.size(), 2u);
        ASSERT_LT(msBetween(begin, opens.back()), 2000);
        if (away == Away::OPEN_FAILS) {
            ASSERT_EQ(other.eventHistory_CameraOpenFailed->size(), 1u);
            ASSERT_EQ(other.eventHistory_ControlFailed->size(), 0u);
        } else {
            ASSERT_EQ(other.eventHistory_CameraOpenFailed->size(), 0u);
            ASSERT_EQ(other.eventHistory_ControlFailed->size(), 1u);
            ASSERT_EQ(other.eventHistory_ControlFailed->at(0).status, ControlStatus::TIMEOUT);
        }
        other.expectFaulted();
        ASSERT_EQ(other.eventHistory_CameraPowerWait->size(), 1u);
        // Faulted: no further try
        const FwSizeType tries = opens.size();
        other.tick(10);
        std::this_thread::sleep_for(std::chrono::milliseconds(600));
        other.tick(2);
        ASSERT_EQ(other.camera.openTimes().size(), tries);
        // The camera is there for the next start
        setAway(other.camera, away, false);
        ASSERT_TRUE(other.waitReaderCallEnded());
        other.startCapture(2);
    }
    // POWER_ON_WAIT 0: one try, the fault in its handler, no CameraPowerWait
    this->paramSet_AUTO_POWER(Fw::On::ON, Fw::ParamValid::VALID);
    this->paramSet_POWER_ON_WAIT(0, Fw::ParamValid::VALID);
    this->component.loadParameters();
    this->camera.openStatus = TransportStatus::ERROR;
    this->requestStart(1);
    this->expectFaulted();
    ASSERT_EQ(this->camera.openCalls, 1u);
    ASSERT_EVENTS_CameraOpenFailed_SIZE(1);
    ASSERT_EVENTS_CameraPowerWait_SIZE(0);
    ASSERT_EQ(this->powerHigh, 1u);
}

void CameraManagerTester::PowerWaitClockFails() {
    const U32 tickMs = 100;
    CameraManagerTester other(false);
    other.configureAt(tickMs);
    other.paramSet_AUTO_POWER(Fw::On::ON, Fw::ParamValid::VALID);
    other.paramSet_POWER_ON_WAIT(60, Fw::ParamValid::VALID);
    other.component.loadParameters();
    setAway(other.camera, Away::OPEN_FAILS, true);
    other.requestStart(1);
    ASSERT_EQ(other.eventHistory_CameraPowerWait->size(), 1u);
    ASSERT_NE(other.state(), SlotState::FAULTED);
    // The request time two hours on: the difference to now is more microseconds than its U32 holds, so the
    // clock difference fails
#if defined(TGT_OS_TYPE_LINUX) || defined(TGT_OS_TYPE_DARWIN)
    {
        // The request time and the time of the last try are of the monotonic clock: a time of that clock has a
        // difference to each, one of the system time has none (the system time by name: a project may make the monotonic clock
        // its default, as LDC does)
        U32 sinceUs = 0;
        Os::RawTime monotonic(Os::RAWTIME_MONOTONIC);
        Os::RawTime system(Os::RAWTIME_REALTIME);
        ASSERT_EQ(monotonic.now(), Os::RawTime::OP_OK);
        ASSERT_EQ(system.now(), Os::RawTime::OP_OK);
        ASSERT_EQ(monotonic.getDiffUsec(other.component.m_requestTime, sinceUs), Os::RawTime::OP_OK);
        ASSERT_EQ(monotonic.getDiffUsec(other.component.m_tryTime, sinceUs), Os::RawTime::OP_OK);
        ASSERT_EQ(system.getDiffUsec(other.component.m_requestTime, sinceUs), Os::RawTime::INVALID_PARAMS);
        ASSERT_EQ(system.getDiffUsec(other.component.m_tryTime, sinceUs), Os::RawTime::INVALID_PARAMS);
    }
    Os::RawTime now(Os::RAWTIME_MONOTONIC);
#else
    Os::RawTime now;
#endif
    U8 bytes[Os::RawTime::SERIALIZED_SIZE] = {};
    Fw::ExternalSerializeBuffer buffer(bytes, sizeof bytes);
    ASSERT_EQ(other.component.m_requestTime.serializeTo(buffer), Fw::FW_SERIALIZE_OK);
    U32 seconds = 0;
    U32 nanoseconds = 0;
    ASSERT_EQ(buffer.deserializeTo(seconds), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buffer.deserializeTo(nanoseconds), Fw::FW_SERIALIZE_OK);
    buffer.resetSer();
    ASSERT_EQ(buffer.serializeFrom(seconds + 7200u), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buffer.serializeFrom(nanoseconds), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(other.component.m_requestTime.deserializeFrom(buffer), Fw::FW_SERIALIZE_OK);
    U32 elapsedUs = 0;
    ASSERT_EQ(now.now(), Os::RawTime::OP_OK);
    ASSERT_EQ(now.getDiffUsec(other.component.m_requestTime, elapsedUs), Os::RawTime::OP_OVERFLOW);
    // The wait counts as passed: the fault within a second, not after the 60 s
    const Clock::time_point begin = Clock::now();
    ASSERT_TRUE(other.tickUntil([&other]() { return other.state() == SlotState::FAULTED; }, 3000, tickMs));
    ASSERT_LT(msSince(begin), 5000);
    ASSERT_EQ(other.eventHistory_CameraOpenFailed->size(), 1u);
    other.expectFaulted();
    const FwSizeType tries = other.camera.openTimes().size();
    other.tick(10);
    std::this_thread::sleep_for(std::chrono::milliseconds(600));
    other.tick(2);
    ASSERT_EQ(other.camera.openTimes().size(), tries);
}

void CameraManagerTester::PowerRefused() {
    const Drv::GpioStatus::T statuses[] = {Drv::GpioStatus::INVALID_MODE, Drv::GpioStatus::NOT_OPENED,
                                           Drv::GpioStatus::UNKNOWN_ERROR};
    this->paramSet_AUTO_POWER(Fw::On::ON, Fw::ParamValid::VALID);
    this->component.loadParameters();
    this->powerAnswers.assign(statuses, statuses + 3);
    for (U32 i = 0; i < 3; i++) {
        // The camera does not answer: unpowered (the transport stays open from the start before)
        this->camera.lost = true;
        const Clock::time_point begin = Clock::now();
        this->requestStart(i + 1);
        ASSERT_EVENTS_PowerOnRequestFailed_SIZE(i + 1);
        ASSERT_EQ(this->eventHistory_PowerOnRequestFailed->at(i).status, statuses[i]);
        // The wait is in force all the same
        ASSERT_EVENTS_CameraPowerWait_SIZE(i + 1);
        ASSERT_EQ(this->state(), SlotState::IDLE);
        ASSERT_TRUE(this->tickUntil(
            [this, begin]() {
                if (msSince(begin) >= 1200) {
                    this->camera.lost = false;
                }
                return this->state() == SlotState::CAPTURING;
            },
            5000, 50));
        ASSERT_GE(msSince(begin), 1200);
        this->storeFrame(FrameSpec());
        this->requestStop();
        ASSERT_EQ(this->state(), SlotState::IDLE);
    }
    ASSERT_EQ(this->powerHigh, 3u);
    ASSERT_EQ(this->powerLow, 0u);
    // After the scripted answers: OP_OK, no event
    this->startCapture(4);
    ASSERT_EVENTS_PowerOnRequestFailed_SIZE(3);
}

void CameraManagerTester::PowerWaitStop() {
    this->paramSet_AUTO_POWER(Fw::On::ON, Fw::ParamValid::VALID);
    this->component.loadParameters();
    this->camera.openStatus = TransportStatus::ERROR;
    this->requestStart(1);
    ASSERT_EVENTS_CameraPowerWait_SIZE(1);
    ASSERT_FALSE(this->tickUntil([this]() { return this->state() != SlotState::IDLE; }, 700, 50));
    const U32 opens = this->camera.openCalls;
    ASSERT_GE(opens, 2u);
    const FwSizeType reports = this->fromPortHistory_statusOut->size();
    Clock::time_point begin = Clock::now();
    this->requestStop();
    ASSERT_LT(msSince(begin), 1500);
    ASSERT_EVENTS_CaptureStartAbandoned_SIZE(1);
    ASSERT_EVENTS_CaptureStartAbandoned(0, 1);
    ASSERT_EQ(this->fromPortHistory_statusOut->size(), reports + 1);
    ASSERT_from_statusOut(reports, SLOT, SlotState::IDLE);
    // No later try, no call of powerOnOut
    ASSERT_FALSE(this->tickUntil([this]() { return this->state() != SlotState::IDLE; }, 1500, 50));
    ASSERT_EQ(this->camera.openCalls, opens);
    ASSERT_EQ(this->powerHigh, 1u);
    ASSERT_EQ(this->powerLow, 0u);
    ASSERT_EVENTS_CameraOpenFailed_SIZE(0);
    // A stop that arrives while an open is awaited
    this->camera.holdOpen = true;
    Clock::time_point sent;
    std::thread stopper([this, &sent]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        sent = Clock::now();
        this->invoke_to_captureIn(0, false, 0);
    });
    this->requestStart(2);
    stopper.join();
    ASSERT_TRUE(this->pump([this]() { return this->eventHistory_CaptureStartAbandoned->size() == 2; }));
    ASSERT_LT(msBetween(sent, Clock::now()), 1500);
    ASSERT_EQ(this->state(), SlotState::IDLE);
    ASSERT_from_statusOut(this->fromPortHistory_statusOut->size() - 1, SLOT, SlotState::IDLE);
    const U32 opensHeld = this->camera.openCalls;
    ASSERT_FALSE(this->tickUntil([this]() { return this->state() != SlotState::IDLE; }, 1200, 50));
    ASSERT_EQ(this->camera.openCalls, opensHeld);
    ASSERT_EQ(this->powerHigh, 2u);
    ASSERT_EQ(this->powerLow, 0u);
    // The open returns; the next start has its camera
    this->camera.openStatus = TransportStatus::OK;
    this->camera.holdOpen = false;
    ASSERT_TRUE(this->waitReaderCallEnded());
    this->startCapture(3);
    this->storeFrame(FrameSpec());
}

void CameraManagerTester::PowerWaitThread() {
    CameraManagerTester other(false);
    const U32 tickMs = 100;
    other.configureAt(tickMs);
    other.paramSet_AUTO_POWER(Fw::On::ON, Fw::ParamValid::VALID);
    other.paramSet_POWER_ON_WAIT(5, Fw::ParamValid::VALID);
    other.component.loadParameters();
    // Opens that are not answered within OPEN_WAIT_MAX_MS
    other.camera.openStatus = TransportStatus::ERROR;
    other.camera.openHoldMs = Cfg::OPEN_WAIT_MAX_MS + 100;
    std::mutex lock;
    std::map<U32, Clock::time_point> pingSent;
    std::atomic<bool> stop(false);
    std::atomic<U32> ticksSent(0);
    std::atomic<U32> mostQueued(0);
    Clock::time_point commandSent;
    std::atomic<bool> commandOut(false);
    const Clock::time_point begin = Clock::now();
    // Rate group and health: a tick and a ping every tick period, from another thread
    std::thread driver([&]() {
        U32 key = 1;
        while (not stop) {
            {
                std::lock_guard<std::mutex> guard(lock);
                pingSent[key] = Clock::now();
            }
            other.invoke_to_schedIn(0, 0);
            other.invoke_to_pingIn(0, key++);
            ticksSent++;
            const U32 queued = static_cast<U32>(other.component.m_queue.getMessagesAvailable());
            if (queued > mostQueued) {
                mostQueued = queued;
            }
            if ((not commandOut) && (msSince(begin) >= 2000)) {
                commandSent = Clock::now();
                other.sendCmd_DUMP_CONTROL_TRACE(0, 77);
                commandOut = true;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(tickMs));
        }
    });
    other.invoke_to_captureIn(0, true, 1);
    I64 worstPing = 0;
    I64 commandTook = -1;
    FwSizeType answered = 0;
    U32 mostStartSteps = 0;
    while ((other.state() != SlotState::FAULTED) && (msSince(begin) < 12000)) {
        if (other.component.m_queue.getMessagesAvailable() > 0) {
            (void)other.dispatchOne(other.component);
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        for (; answered < other.fromPortHistory_pingOut->size(); answered++) {
            std::lock_guard<std::mutex> guard(lock);
            const I64 took = msSince(pingSent[other.fromPortHistory_pingOut->at(answered).key]);
            worstPing = (took > worstPing) ? took : worstPing;
        }
        if ((commandTook < 0) && (other.cmdResponseHistory->size() > 0)) {
            commandTook = msSince(commandSent);
        }
        // At most one try is asked for at a time
        const U32 pendingSteps = (other.component.m_start.waiting && other.component.m_start.retrySent) ? 1u : 0u;
        mostStartSteps = (pendingSteps > mostStartSteps) ? pendingSteps : mostStartSteps;
    }
    stop = true;
    driver.join();
    other.dispatchAll();
    const I64 took = msSince(begin);
    other.expectFaulted();
    ASSERT_GE(took, 5000);
    ASSERT_LE(took, 5000 + TRY_MAX_MS + static_cast<I64>(tickMs) + SLACK_MS);
    // Every ping answered, none late; no tick or ping dropped: the queue never filled
    ASSERT_EQ(other.fromPortHistory_pingOut->size(), ticksSent.load());
    ASSERT_LT(worstPing, 1500);
    ASSERT_LT(mostQueued.load(), static_cast<U32>(TEST_INSTANCE_QUEUE_DEPTH));
    ASSERT_TRUE(commandOut.load());
    ASSERT_GE(commandTook, 0);
    ASSERT_LT(commandTook, 1500);
    ASSERT_EQ(other.cmdResponseHistory->at(0).response, Fw::CmdResponse::OK);
    ASSERT_EQ(mostStartSteps, 1u);
    // The tries are no closer than POWER_RETRY_MS, and none began after the wait
    const std::vector<Clock::time_point> opens = other.camera.openTimes();
    ASSERT_GE(opens.size(), 3u);
    for (FwSizeType i = 1; i < opens.size(); i++) {
        ASSERT_GE(msBetween(opens[i - 1], opens[i]), static_cast<I64>(Cfg::POWER_RETRY_MS));
    }
    ASSERT_LT(msBetween(begin, opens.back()), 5000 + SLACK_MS);
    ASSERT_EQ(other.eventHistory_CameraPowerWait->size(), 1u);
    ASSERT_EQ(other.eventHistory_CameraOpenFailed->size(), 1u);
    other.camera.openHoldMs = 0;
    ASSERT_TRUE(other.waitReaderCallEnded());
}

void CameraManagerTester::PowerWaitNoRetryAfterAnswer() {
    ScriptedTransport::Answer refuse;
    refuse.gencpStatus = 0x8006;
    ScriptedTransport::Answer silent;
    silent.silent = true;
    for (U32 kind = 0; kind < 4; kind++) {
        CameraManagerTester other;
        other.paramSet_AUTO_POWER(Fw::On::ON, Fw::ParamValid::VALID);
        other.component.loadParameters();
        switch (kind) {
            case 0:
                // Identity mismatch: another model
                other.camera.setString(0x0044, "Another camera", 64);
                break;
            case 1:
                // An acknowledgement with an error status, at the first exchange
                other.camera.answer(0x0000, refuse);
                break;
            case 2:
                other.camera.answer(other.address("PixelFormat"), refuse);
                break;
            default:
                // No acknowledgement, after the camera has answered
                other.camera.answer(other.address("Width"), silent);
                break;
        }
        const Clock::time_point begin = Clock::now();
        other.requestStart(1);
        // At once: in the handlers of the start, with no wait
        other.expectFaulted();
        ASSERT_LT(msSince(begin), 1000) << kind;
        ASSERT_EQ(other.eventHistory_CameraPowerWait->size(), 0u) << kind;
        ASSERT_EQ(other.camera.openCalls, 1u) << kind;
        ASSERT_EQ(other.eventHistory_CameraIdentityMismatch->size(), (kind == 0) ? 1u : 0u);
        ASSERT_EQ(other.eventHistory_ControlFailed->size(), ((kind == 1) || (kind == 3)) ? 1u : 0u);
        ASSERT_EQ(other.eventHistory_ParameterRefused->size(), (kind == 2) ? 1u : 0u);
        if (kind == 3) {
            ASSERT_EQ(other.eventHistory_ControlFailed->at(0).status, ControlStatus::TIMEOUT);
        }
        other.tick(3);
        ASSERT_EQ(other.camera.openCalls, 1u);
    }
    // A start that waited 3 s for its camera, then meets exchanges answered after 900 ms: the start budget counts
    // from the first answer
    this->paramSet_AUTO_POWER(Fw::On::ON, Fw::ParamValid::VALID);
    this->paramSet_POWER_ON_WAIT(60, Fw::ParamValid::VALID);
    this->component.loadParameters();
    this->camera.openStatus = TransportStatus::ERROR;
    const Clock::time_point begin = Clock::now();
    this->requestStart(1);
    U32 waitedBefore = 0;
    bool back = false;
    ASSERT_TRUE(this->tickUntil(
        [this, begin, &back, &waitedBefore]() {
            if ((not back) && (msSince(begin) >= 3000)) {
                back = true;
                waitedBefore = this->camera.totalWaitMs;
                this->camera.answerDelayMs = 900;
                this->camera.openStatus = TransportStatus::OK;
            }
            return this->state() != SlotState::IDLE;
        },
        8000, 50));
    this->expectFaulted();
    ASSERT_EVENTS_CameraPowerWait_SIZE(1);
    ASSERT_EVENTS_ControlFailed_SIZE(1);
    ASSERT_EQ(this->eventHistory_ControlFailed->at(0).status, ControlStatus::TIMEOUT);
    // The waits after the first answer passed the budget by at most one exchange
    const U32 waited = this->camera.totalWaitMs - waitedBefore;
    ASSERT_GT(waited, Cfg::START_BUDGET_MS);
    ASSERT_LE(waited, Cfg::START_BUDGET_MS + 900);
    ASSERT_EQ(this->camera.writeCount(this->address("AcquisitionStart")), 0u);
}

void CameraManagerTester::PowerWaitOtherSlot() {
    CameraManagerTester first(false);
    CameraManagerTester second(false);
    first.configureAt(100, Backend::USB3, 0);
    second.configureAt(100, Backend::USB3, 1);
    CameraManagerTester* const both[] = {&first, &second};
    for (CameraManagerTester* const tester : both) {
        tester->paramSet_AUTO_POWER(Fw::On::ON, Fw::ParamValid::VALID);
        tester->paramSet_POWER_ON_WAIT(2, Fw::ParamValid::VALID);
        tester->component.loadParameters();
    }
    second.camera.lost = true;
    // Started together
    const Clock::time_point begin = Clock::now();
    first.invoke_to_captureIn(0, true, 1);
    second.invoke_to_captureIn(0, true, 1);
    second.dispatchAll();
    first.dispatchAll();
    // The first captures at its usual time
    ASSERT_EQ(first.state(), SlotState::CAPTURING);
    ASSERT_LT(msSince(begin), 1000);
    ASSERT_EQ(first.eventHistory_CameraPowerWait->size(), 0u);
    ASSERT_EQ(second.eventHistory_CameraPowerWait->size(), 1u);
    U32 stored = 0;
    while ((second.state() != SlotState::FAULTED) && (msSince(begin) < 8000)) {
        second.tick();
        first.tick();
        FrameSpec frame;
        frame.blockId = stored + 1;
        first.storeFrame(frame);
        stored++;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    ASSERT_EQ(second.state(), SlotState::FAULTED);
    ASSERT_GE(msSince(begin), 2000);
    ASSERT_LE(msSince(begin), 2000 + TRY_MAX_MS + 100 + (2 * SLACK_MS));
    ASSERT_EQ(second.eventHistory_ControlFailed->size(), 1u);
    ASSERT_EQ(second.fromPortHistory_statusOut->at(second.fromPortHistory_statusOut->size() - 1).slot, 1u);
    // The first alone goes on
    ASSERT_EQ(first.state(), SlotState::CAPTURING);
    ASSERT_GE(stored, 10u);
    ASSERT_EQ(first.productSendHistory->size(), stored);
    ASSERT_EQ(first.eventHistory_ControlFailed->size(), 0u);
    ASSERT_EQ(first.component.m_dropped, 0u);
}

void CameraManagerTester::PowerParameterChannels() {
    ASSERT_EQ(LAST_TLM(AutoPower), Fw::On::OFF);
    ASSERT_EQ(LAST_TLM(PowerOnWait), 10u);
    SET_PRM(AUTO_POWER, Fw::On::ON);
    this->tick();
    ASSERT_EQ(LAST_TLM(AutoPower), Fw::On::ON);
    SET_PRM(POWER_ON_WAIT, 0);
    this->tick();
    ASSERT_EQ(LAST_TLM(PowerOnWait), 0u);
    SET_PRM(POWER_ON_WAIT, 60);
    this->tick();
    ASSERT_EQ(LAST_TLM(PowerOnWait), 60u);
    ASSERT_EVENTS_SlotParameterIgnored_SIZE(0);
    SET_PRM(POWER_ON_WAIT, 61);
    this->tick();
    ASSERT_EVENTS_SlotParameterIgnored_SIZE(1);
    ASSERT_EQ(this->eventHistory_SlotParameterIgnored->at(0).parameter, SlotParameter::POWER_ON_WAIT);
    ASSERT_DOUBLE_EQ(this->eventHistory_SlotParameterIgnored->at(0).value, 61.0);
    ASSERT_EQ(LAST_TLM(PowerOnWait), 60u);
    SET_PRM(POWER_ON_WAIT, 0xFFFFFFFFu);
    this->tick();
    ASSERT_EVENTS_SlotParameterIgnored_SIZE(2);
    ASSERT_EQ(LAST_TLM(PowerOnWait), 60u);
    {
        // A saved 61 gives the default at startup
        CameraManagerTester other;
        other.paramSet_POWER_ON_WAIT(61, Fw::ParamValid::VALID);
        other.paramSet_AUTO_POWER(Fw::On::ON, Fw::ParamValid::VALID);
        other.component.loadParameters();
        ASSERT_EQ(other.eventHistory_SlotParameterIgnored->size(), 1u);
        ASSERT_EQ(other.component.m_slotPrm.powerOnWaitS, 10u);
        ASSERT_EQ(other.tlmHistory_PowerOnWait->at(other.tlmHistory_PowerOnWait->size() - 1).arg, 10u);
        ASSERT_EQ(other.tlmHistory_AutoPower->at(other.tlmHistory_AutoPower->size() - 1).arg, Fw::On::ON);
    }
    // Set during a wait: that wait keeps the values held when the start request was admitted
    SET_PRM(POWER_ON_WAIT, 2);
    this->tick();
    this->camera.openStatus = TransportStatus::ERROR;
    const Clock::time_point begin = Clock::now();
    this->requestStart(1);
    ASSERT_EVENTS_CameraPowerWait_SIZE(1);
    SET_PRM(POWER_ON_WAIT, 60);
    SET_PRM(AUTO_POWER, Fw::On::OFF);
    this->tick();
    ASSERT_EQ(LAST_TLM(PowerOnWait), 60u);
    ASSERT_EQ(LAST_TLM(AutoPower), Fw::On::OFF);
    const U32 opens = this->camera.openCalls;
    ASSERT_TRUE(this->tickUntil([this]() { return this->state() == SlotState::FAULTED; }, 6000, 50));
    ASSERT_GE(msSince(begin), 2000);
    ASSERT_LE(msSince(begin), 2000 + TRY_MAX_MS + 1000 + SLACK_MS);
    // Tries went on although AUTO_POWER was set off
    ASSERT_GT(this->camera.openCalls, opens);
    ASSERT_EQ(this->powerHigh, 1u);
    // The next start has the new values: no wait
    const U32 before = this->camera.openCalls;
    this->requestStart(2);
    this->expectFaulted();
    ASSERT_EQ(this->camera.openCalls, before + 1);
    ASSERT_EQ(this->powerHigh, 1u);
    ASSERT_EVENTS_CameraPowerWait_SIZE(1);
}

}  // namespace Blackfly
