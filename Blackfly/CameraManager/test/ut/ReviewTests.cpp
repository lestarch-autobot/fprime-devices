// ======================================================================
// \title  ReviewTests.cpp
// \brief  Tests added by the code review: checker fixtures and three failure paths
// ======================================================================
#include <cstdlib>
#include <string>

#include "CameraManagerTester.hpp"

namespace Blackfly {

void CameraManagerTester::CheckerFixtures() {
    // The checkers of component tests CM-1 and CM-2 against their known-answer fixtures
    std::string here(__FILE__);
    here = here.substr(0, here.rfind('/'));
    const std::string command = "python3 " + here + "/../component/cm_check.py selftest > /dev/null";
    ASSERT_EQ(std::system(command.c_str()), 0) << command;
}

void CameraManagerTester::StartAbandonedReaderBusy() {
    // A capture whose reader does not park at the stop
    this->startCapture(1);
    const U32 waitsBefore = this->camera.emptyStreamWaits;
    ASSERT_TRUE(this->pump([this, waitsBefore]() { return this->camera.emptyStreamWaits > (waitsBefore + 1); }));
    this->camera.holdStream = true;
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    this->requestStop();
    this->expectFaulted();
    ASSERT_TRUE(this->component.m_closePending);
    const U32 closes = this->camera.closeCalls;
    // A start is taken and then stopped before its first slice ran: the reader still uses the transport,
    // so the transport is not closed under it
    this->invoke_to_captureIn(0, true, 2);
    (void)dispatchOne(this->component);
    ASSERT_TRUE(this->component.m_start.active);
    this->component.captureIn_handler(0, false, 0);
    ASSERT_FALSE(this->component.m_start.active);
    ASSERT_EQ(this->camera.closeCalls, closes);
    ASSERT_TRUE(this->component.m_closePending);
    ASSERT_EVENTS_CaptureStartAbandoned_SIZE(1);
    ASSERT_EQ(this->state(), SlotState::IDLE);
    // The slice left on the queue does nothing
    const U32 writes = this->camera.controlWrites;
    this->dispatchAll();
    ASSERT_EQ(this->camera.controlWrites, writes);
    ASSERT_EQ(this->camera.closeCalls, closes);
    // Once the reader has parked, the next start closes the transport, opens it and captures
    this->camera.holdStream = false;
    ASSERT_TRUE(this->waitReaderParked());
    this->startCapture(3);
    ASSERT_EQ(this->camera.closeCalls, closes + 1);
    ASSERT_FALSE(this->component.m_closePending);
    this->storeFrame(FrameSpec());
    this->requestStop();
    ASSERT_EQ(this->state(), SlotState::IDLE);
    this->checkBuffers();
}

void CameraManagerTester::GeometryNotRead() {
    // The width cannot be read back: every frame would be discarded, so the start fails
    const RegisterTable::Feature& width = *RegisterTable::find("Width");
    this->camera.setRegister(width.flagsAddress, 0x80000000u);  // implemented, not available
    this->requestStart(1);
    this->expectFaulted();
    ASSERT_EVENTS_CaptureStarted_SIZE(0);
    ASSERT_EVENTS_ControlFailed_SIZE(1);
    ASSERT_EVENTS_ControlFailed(0, StartStep::READ_BACK, width.address, ControlStatus::MALFORMED, 0);
    ASSERT_EQ(this->camera.writeCount(this->address("AcquisitionStart")), 0u);
    // With the width readable again the slot captures
    this->camera.setRegister(width.flagsAddress, 0xC0000000u);
    this->startCapture(2);
    this->storeFrame(FrameSpec());
}

void CameraManagerTester::DropsHoldTimeout() {
    this->paramSet_IMAGE_TIMEOUT(2500, Fw::ParamValid::VALID);  // three ticks of 1000 ms
    this->component.loadParameters();
    this->autoBuffer = false;
    this->startCapture(1);
    // The camera delivers a frame in each tick and the store gives no buffer: frames are dropped and
    // counted, and the camera is not reported as silent
    FrameSpec frame;
    for (U32 i = 0; i < 6; i++) {
        frame.blockId = i;
        this->queueFrame(frame);
        ASSERT_TRUE(this->pump([this, i]() { return (this->component.m_dropped + this->readerPendingDrops()) > i; }))
            << i;
        this->tick();
        ASSERT_EQ(this->state(), SlotState::CAPTURING) << i;
    }
    ASSERT_EVENTS_ImageTimeout_SIZE(0);
    ASSERT_EQ(this->component.m_dropped, 6u);
    // The frames end: the tick that reported the last drop was the first of three; the one after the third
    // raises the timeout
    this->tick(2);
    ASSERT_EQ(this->state(), SlotState::CAPTURING);
    this->tick();
    this->expectFaulted();
    ASSERT_EVENTS_ImageTimeout_SIZE(1);
    ASSERT_TRUE(this->waitReaderParked());
}

}  // namespace Blackfly
