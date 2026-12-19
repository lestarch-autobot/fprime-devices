// ======================================================================
// \title  RandomTests.cpp
// \brief  Random requests, frames and faults against the invariants of the capture
// ======================================================================
#include <chrono>
#include <cmath>
#include <cstdio>

#include "CameraManagerTester.hpp"
#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"

namespace Blackfly {

void CameraManagerTester::RandomCapture() {
    static constexpr U32 STEPS = 1000;
    enum Step : U32 {
        START,
        STOP,
        GOOD_FRAME,
        BAD_FRAME,
        TICK,
        STREAM_FAULT,
        AE_FRAME,
        AE_WRITE_FAILS,
        START_FAULT,
        STEP_COUNT
    };
    // Software auto-exposure is on for every capture. The model of SDD 3.14 at the default parameters (target
    // 3693.5, band 0.05, clip 4095, divisor 10, black 20, upper limit 100000 us), written here apart from the
    // component: it is run for every product, with the measured value and the exposure of the product
    this->softwareAe(true);
    struct AeModel {
        bool haveWritten = false;
        F64 lastWritten = 0.0;
        U32 skip = 0;
        U32 actions[4] = {};  // ADJUST, DESATURATE, IN_BAND, writes
        U32 failures = 0;
        U32 passedOver = 0;
    } ae;
    bool refuseWrite = false;  // the exposure write of this step is refused
    U32 writesInSequence = 0;
    // \return true when the image gives an exposure write, of `next`
    const auto aeModel = [&ae, &refuseWrite](F64 exposure, U16 measured, AeAction::T& action, bool& limited,
                                             F64& next) {
        bool haveNext = true;
        limited = false;
        next = exposure;
        if (measured >= 4095) {
            action = AeAction::DESATURATE;
            next = exposure / 10.0;
            ae.actions[1]++;
        } else if ((measured < 3509) || (measured > 3878)) {
            action = AeAction::ADJUST;
            const F64 above = (measured > 21) ? (static_cast<F64>(measured) - 20.0) : 1.0;
            next = (exposure * 3673.5) / above;
            ae.actions[0]++;
        } else {
            action = AeAction::IN_BAND;
            haveNext = false;
            ae.actions[2]++;
        }
        const bool waiting = ae.skip > 0;
        ae.skip -= waiting ? 1 : 0;
        if (next > 100000.0) {
            next = 100000.0;
            limited = true;
        }
        const bool differs = haveNext && (std::fabs(next - exposure) > 0.5) &&
                             ((not ae.haveWritten) || (std::fabs(next - ae.lastWritten) > 0.5));
        ae.passedOver += (differs && waiting) ? 1 : 0;
        const bool written = differs && (not waiting);
        if (written && refuseWrite) {
            ae.skip = 10;
            ae.failures++;
        } else if (written) {
            ae.haveWritten = true;
            ae.lastWritten = next;
            ae.actions[3]++;
        } else {
            // no write
        }
        return written;
    };
    // The product just sent against the model
    const auto checkAe = [this, &aeModel, &writesInSequence](U32 step) {
        const ImageInfo info = this->lastInfo();
        AeAction::T action = AeAction::OFF;
        bool limited = false;
        F64 next = 0.0;
        const bool written = aeModel(info.get_exposureTime(), info.get_measuredValue(), action, limited, next);
        ASSERT_EQ(info.get_aeAction(), action) << "step " << step;
        ASSERT_EQ(info.get_aeLimited(), limited) << "step " << step;
        writesInSequence += written ? 1 : 0;
        const std::vector<U32> writes = this->exposureWrites();
        ASSERT_EQ(writes.size(), writesInSequence) << "step " << step;
        if (written) {
            ASSERT_NEAR(static_cast<F64>(writes.back()), next, 0.51) << "step " << step;
        }
    };
    SlotState::T expected = SlotState::IDLE;  // model of the diagram of SDD 3.4
    U32 sequence = 0;                         // sequence of the capture running
    U32 nextSequence = 1;
    U32 storedInSequence = 0;  // products sent in the sequence
    U64 blockId = 0;
    U32 counts[STEP_COUNT] = {};
    // The image timeout in ticks: the model counts the ticks since the last frame of a capture, and the fault is
    // raised by the tick after the limit
    static constexpr U32 TIMEOUT_TICKS = 2;  // IMAGE_TIMEOUT 2000 ms at one tick per 1000 ms
    this->setImageTimeout(TIMEOUT_TICKS * 1000);
    U32 ticksSinceFrame = 0;
    U32 timeouts = 0;      // image timeouts of the model
    U32 ticksAtLimit = 0;  // ticks that reached the limit without a fault
    // The first half runs from a fixed seed, the second from the time; both are printed with a failure
    static constexpr U32 FIXED_SEED = 20261201;
    const U32 timeSeed = STest::Random::SeedValue::getFromTime();
    SCOPED_TRACE(testing::Message() << "seeds: steps 0 to " << ((STEPS / 2) - 1) << " use " << FIXED_SEED
                                    << ", the others use " << timeSeed);
    STest::Random::SeedValue::set(FIXED_SEED);
    for (U32 step = 0; step < STEPS; step++) {
        if (step == (STEPS / 2)) {
            // The fixed seed reaches the image timeout, and ticks short of it
            ASSERT_GT(timeouts, 0u);
            ASSERT_GT(ticksAtLimit, 0u);
            // And each action, a write, a refused write and an image passed over after one
            for (U32 i = 0; i < FW_NUM_ARRAY_ELEMENTS(ae.actions); i++) {
                ASSERT_GT(ae.actions[i], 0u) << i;
            }
            ASSERT_GT(ae.failures, 0u);
            ASSERT_GT(ae.passedOver, 0u);
            (void)std::printf(
                "MEASURE RandomCapture fixed seed adjust %u desaturate %u in_band %u writes %u refused %u "
                "passed_over %u\n",
                ae.actions[0], ae.actions[1], ae.actions[2], ae.actions[3], ae.failures, ae.passedOver);
            STest::Random::SeedValue::set(timeSeed);
        }
        // Of 26 draws 10 are a tick, so that runs of ticks reach the image timeout, and 8 a flat image
        const U32 picked = STest::Pick::startLength(0, STEP_COUNT + 16);
        const U32 choice = (picked < STEP_COUNT)
                               ? picked
                               : ((picked < (STEP_COUNT + 9)) ? static_cast<U32>(TICK) : static_cast<U32>(AE_FRAME));
        counts[choice]++;
        const FwSizeType productsBefore = this->productSendHistory->size();
        switch (choice) {
            case START:
                this->requestStart(nextSequence);
                if (expected != SlotState::CAPTURING) {
                    // Idle or faulted: the start is taken
                    expected = SlotState::CAPTURING;
                    sequence = nextSequence;
                    storedInSequence = 0;
                    blockId = 0;
                    ticksSinceFrame = 0;
                    // A sequence starts with no exposure written and no frames to pass over
                    ae.haveWritten = false;
                    ae.skip = 0;
                    writesInSequence = 0;
                }
                nextSequence++;
                break;
            case STOP:
                this->requestStop();
                if (expected == SlotState::CAPTURING) {
                    expected = SlotState::IDLE;
                }
                break;
            case GOOD_FRAME:
                if (expected == SlotState::CAPTURING) {
                    FrameSpec frame;
                    frame.blockId = blockId;
                    frame.fill = static_cast<U8>(step);
                    blockId += STest::Pick::lowerUpper(1, 3);  // block IDs may skip
                    this->storeFrame(frame);
                    ASSERT_EQ(this->productSendHistory->size(), productsBefore + 1) << "step " << step;
                    const ImageInfo info = this->infoOf(this->productSendHistory->at(productsBefore).buffer);
                    // The index equals the products sent in the sequence
                    ASSERT_EQ(info.get_sequence(), sequence) << "step " << step;
                    ASSERT_EQ(info.get_imageIndex(), storedInSequence) << "step " << step;
                    ASSERT_EQ(this->pixelsOf(this->productSendHistory->at(productsBefore).buffer)[0],
                              static_cast<U8>(step));
                    storedInSequence++;
                    ticksSinceFrame = 0;
                    checkAe(step);
                    if (::testing::Test::HasFatalFailure()) {
                        return;
                    }
                }
                break;
            case AE_FRAME:
            case AE_WRITE_FAILS:
                if (expected == SlotState::CAPTURING) {
                    // A flat image: saturated, in the band, or anywhere else, at an exposure time of its own
                    static const U16 levels[] = {4095, 3509, 3700, 3878, 3508, 3879, 21, 5, 2000, 400};
                    const U16 level = (choice == AE_WRITE_FAILS)
                                          ? static_cast<U16>(4095)
                                          : levels[STest::Pick::startLength(0, FW_NUM_ARRAY_ELEMENTS(levels))];
                    const U32 exposureUs = STest::Pick::lowerUpper(2000, 90000);
                    FrameSpec frame = this->flatFrame(level, exposureUs);
                    frame.blockId = blockId;
                    blockId++;
                    ScriptedTransport::Answer refuse;
                    refuse.gencpStatus = 0x8006;
                    refuseWrite = (choice == AE_WRITE_FAILS);
                    if (refuseWrite) {
                        this->camera.answer(this->address("ExposureTime"), refuse);
                    }
                    this->storeFrame(frame);
                    this->camera.clearAnswers();
                    ASSERT_EQ(this->productSendHistory->size(), productsBefore + 1) << "step " << step;
                    ASSERT_EQ(this->lastInfo().get_measuredValue(), level) << "step " << step;
                    ASSERT_DOUBLE_EQ(this->lastInfo().get_exposureTime(), static_cast<F64>(exposureUs));
                    ASSERT_EQ(this->lastInfo().get_imageIndex(), storedInSequence) << "step " << step;
                    storedInSequence++;
                    ticksSinceFrame = 0;
                    checkAe(step);
                    refuseWrite = false;
                    if (::testing::Test::HasFatalFailure()) {
                        return;
                    }
                }
                break;
            case BAD_FRAME:
                if (expected == SlotState::CAPTURING) {
                    FrameSpec frame;
                    frame.blockId = blockId;
                    blockId++;
                    switch (STest::Pick::startLength(0, 4)) {
                        case 0:
                            frame.width = WIDTH + 2;
                            break;
                        case 3:
                            // Chunk bytes that hold no chunk
                            frame.chunks = std::vector<U8>(CHUNKS, 0xFF);
                            break;
                        case 1:
                            frame.trailerStatus = 0xA001;
                            break;
                        default:
                            frame.validPayload = PAYLOAD - 1;
                            break;
                    }
                    this->discardFrame(frame);
                    // A discarded frame sends no product
                    ASSERT_EQ(this->productSendHistory->size(), productsBefore) << "step " << step;
                    ticksSinceFrame = 0;
                }
                break;
            case TICK:
                this->tick();
                if (expected == SlotState::CAPTURING) {
                    // The ticks with no frame add up to the image timeout
                    ticksSinceFrame++;
                    if (ticksSinceFrame == TIMEOUT_TICKS) {
                        ticksAtLimit++;
                    }
                    if (ticksSinceFrame > TIMEOUT_TICKS) {
                        timeouts++;
                        expected = SlotState::FAULTED;
                        ASSERT_TRUE(this->waitReaderParked()) << "step " << step;
                    }
                }
                break;
            case STREAM_FAULT:
                if (expected == SlotState::CAPTURING) {
                    this->camera.queueStreamStatus((STest::Pick::startLength(0, 2) == 0) ? TransportStatus::DISCONNECTED
                                                                                         : TransportStatus::ERROR);
                    ASSERT_TRUE(this->pump([this]() { return this->state() == SlotState::FAULTED; }))
                        << "step " << step;
                    ASSERT_TRUE(this->waitReaderParked());
                    expected = SlotState::FAULTED;
                }
                break;
            default:
                if (expected != SlotState::CAPTURING) {
                    // A start whose stream setup is not acknowledged
                    ScriptedTransport::Answer silent;
                    silent.silent = true;
                    this->camera.answer(SIRM + 0x10, silent);
                    this->requestStart(nextSequence);
                    this->camera.clearAnswers();
                    nextSequence++;
                    expected = SlotState::FAULTED;
                }
                break;
        }
        // The state follows the diagram
        ASSERT_EQ(this->state(), expected) << "step " << step << " choice " << choice;
        // Outside a capture nothing is stored
        if (expected != SlotState::CAPTURING) {
            ASSERT_EQ(this->productSendHistory->size(), productsBefore) << "step " << step;
        }
        // At most one request is unanswered and at most one buffer is held
        ASSERT_LE(this->pendingRequests, 1u) << "step " << step;
        const U32 out = this->buffersGiven - static_cast<U32>(this->productSendHistory->size()) - this->buffersReturned;
        ASSERT_LE(out, 1u) << "step " << step;
        ASSERT_LE(this->productRequestHistory->size(), static_cast<FwSizeType>(this->buffersGiven) + 1)
            << "step " << step;
        // One notice for each product, sent before it
        ASSERT_EQ(this->fromPortHistory_imageStoredOut->size(), this->productSendHistory->size()) << "step " << step;
        ASSERT_EQ(this->noticeBeforeProduct, this->productSendHistory->size()) << "step " << step;
    }
    // The model saw each action, a write, a refused write and an image passed over after one
    (void)std::printf(
        "MEASURE RandomCapture time seed %u adjust %u desaturate %u in_band %u writes %u refused %u "
        "passed_over %u\n",
        timeSeed, ae.actions[0], ae.actions[1], ae.actions[2], ae.actions[3], ae.failures, ae.passedOver);
    // Every step kind ran
    for (U32 i = 0; i < STEP_COUNT; i++) {
        ASSERT_GT(counts[i], 0u) << i;
    }
    if (expected == SlotState::CAPTURING) {
        this->requestStop();
        ASSERT_EQ(this->state(), SlotState::IDLE);
    }
    ASSERT_TRUE(this->waitReaderParked());
    // Every buffer received was sent or returned
    this->checkBuffers();
    ASSERT_FALSE(this->component.m_haveBuffer);
}

// Not a test of SDD section 8: prints the static memory of one instance and the time of the
// processor-heavy paths. Run with --gtest_also_run_disabled_tests --gtest_filter=*Measure.
void CameraManagerTester::Measure() {
    static constexpr U32 FULL_WIDTH = 5320;
    static constexpr U32 FULL_HEIGHT = 4600;
    static constexpr U32 FULL_PAYLOAD = FULL_WIDTH * FULL_HEIGHT;
    (void)std::printf("MEASURE sizeof(CameraManager) %zu bytes\n", sizeof(CameraManager));
    (void)std::printf("MEASURE sizeof(SocketTransport) %zu sizeof(UsbTransport) %zu sizeof(GenCpControl) %zu\n",
                      sizeof(SocketTransport), sizeof(UsbTransport), sizeof(GenCpControl));
    CameraManagerTester full(false);
    full.seedCamera(full.camera);
    full.camera.setRegister(full.address("Width"), FULL_WIDTH);
    full.camera.setRegister(full.address("Height"), FULL_HEIGHT);
    full.camera.setRegister(full.address("PayloadSize"), FULL_PAYLOAD);
    full.configureScripted(Backend::USB3, FULL_PAYLOAD);
    auto begin = std::chrono::steady_clock::now();
    full.startCapture(1);
    auto micros =
        std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - begin).count();
    (void)std::printf("MEASURE capture start, scripted camera answering at once: %lld us, %u control exchanges\n",
                      static_cast<long long>(micros), full.camera.controlWrites);
    static constexpr U32 FRAMES = 10;
    long long total = 0;
    for (U32 i = 0; i < FRAMES; i++) {
        FrameSpec frame;
        frame.blockId = i;
        frame.width = FULL_WIDTH;
        frame.height = FULL_HEIGHT;
        frame.validPayload = FULL_PAYLOAD;
        ASSERT_TRUE(full.pump([&full]() { return full.component.m_reader.armed; }));
        // The whole frame is queued before the reader sees its leader
        full.camera.holdStream = true;
        full.queueFrame(frame);
        const FwSizeType before = full.productSendHistory->size();
        begin = std::chrono::steady_clock::now();
        full.camera.holdStream = false;
        ASSERT_TRUE(full.pump([&full, before]() { return full.productSendHistory->size() > before; }, 20000))
            << "discarded " << full.component.m_discarded << " events " << full.eventsSize << " state " << full.state()
            << " discards " << full.eventHistory_ImageDiscarded->size() << " streamFailed "
            << full.eventHistory_StreamFailed->size() << " timeout " << full.eventHistory_ImageTimeout->size()
            << " fault "
            << (full.eventHistory_StreamFailed->size() ? static_cast<int>(full.eventHistory_StreamFailed->at(0).fault.e)
                                                       : -1);
        total +=
            std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - begin).count();
    }
    (void)std::printf("MEASURE full-size image (%u bytes), queued transfers to product sent: %lld us mean of %u\n",
                      FULL_PAYLOAD, total / FRAMES, FRAMES);
    full.requestStop();
    ASSERT_EQ(full.state(), SlotState::IDLE);
}

}  // namespace Blackfly
