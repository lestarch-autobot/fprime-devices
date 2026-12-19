// ======================================================================
// \title  AeTests.cpp
// \brief  Unit tests of CameraManager: software auto-exposure (SDD 3.14)
// ======================================================================
#include <cmath>
#include <cstring>
#include <limits>

#include "CameraManagerTester.hpp"
#include "STest/Pick/Pick.hpp"

//! Last sample of a channel
#define LAST_TLM(name) (this->tlmHistory_##name->at(this->tlmHistory_##name->size() - 1).arg)

//! Set a slot parameter by command, as the ground does
#define SET_PRM(NAME, value)                                 \
    do {                                                     \
        this->paramSet_##NAME(value, Fw::ParamValid::VALID); \
        this->paramSend_##NAME(0, 0);                        \
    } while (false)

namespace Blackfly {

void CameraManagerTester::AeOff() {
    this->startCapture(1);
    for (U32 i = 0; i < 3; i++) {
        const ImageInfo info = this->storeFlat(4095, 8000);
        ASSERT_EQ(info.get_aeAction(), AeAction::OFF);
        ASSERT_EQ(info.get_measuredValue(), 0u);
        ASSERT_FALSE(info.get_aeLimited());
    }
    ASSERT_EQ(this->exposureWrites().size(), 0u);
    ASSERT_TLM_AeMeasuredValue_SIZE(0);
    ASSERT_EQ(LAST_TLM(AeLastAction), AeAction::OFF);
}

void CameraManagerTester::AeStartSetUp() {
    const U32 exposureAuto = this->address("ExposureAuto");
    const U32 gainAuto = this->address("GainAuto");
    this->paramSet_EXPOSURE_AUTO(AutoMode::Continuous, Fw::ParamValid::VALID);
    this->paramSet_GAIN_AUTO(AutoMode::Continuous, Fw::ParamValid::VALID);
    this->component.loadParameters();
    // Software auto-exposure off: the parameters are what is written
    this->startCapture(1);
    ASSERT_NE(this->camera.getRegister(exposureAuto), 0u);
    ASSERT_NE(this->camera.getRegister(gainAuto), 0u);
    const U32 continuous = this->camera.getRegister(exposureAuto);
    this->requestStop();
    // On: both Off whatever the parameters
    this->softwareAe(true);
    this->camera.clearWrites();
    this->startCapture(2);
    ASSERT_EQ(this->camera.writeCount(exposureAuto), 1u);
    ASSERT_EQ(this->camera.writeCount(gainAuto), 1u);
    ASSERT_EQ(this->camera.getRegister(exposureAuto), 0u);
    ASSERT_EQ(this->camera.getRegister(gainAuto), 0u);
    ASSERT_NE(continuous, 0u);
    ASSERT_EQ(this->storeFlat(3700, 1000).get_aeAction(), AeAction::IN_BAND);
    this->requestStop();
    // A format that is not a 12-bit one
    this->setFormat(PixelFormat::BayerRG8, BAYER_RG8);
    this->camera.clearWrites();
    this->requestStart(3);
    this->expectFaulted();
    ASSERT_EVENTS_SoftwareAeFormat_SIZE(1);
    ASSERT_EVENTS_SoftwareAeFormat(0, PixelFormat::BayerRG8);
    ASSERT_EQ(this->camera.writeCount(this->address("AcquisitionStart")), 0u);
    // The same format with software auto-exposure off captures
    this->softwareAe(false);
    this->startCapture(4);
    ASSERT_EVENTS_SoftwareAeFormat_SIZE(1);
}

void CameraManagerTester::AeMeasuredValue() {
    struct Case {
        F32 fraction;
        AeWindow window;
        U32 step;
    };
    const Case cases[] = {
        {0.01f, AeWindow(0, 0, 0, 0), 1},   {1.0f, AeWindow(0, 0, 0, 0), 1},   {1.0e-9f, AeWindow(0, 0, 0, 0), 1},
        {0.01f, AeWindow(8, 4, 20, 10), 1}, {0.25f, AeWindow(0, 0, 0, 0), 3},  {0.5f, AeWindow(7, 5, 33, 21), 3},
        {0.1f, AeWindow(63, 47, 1, 1), 1},  {0.3f, AeWindow(0, 0, 64, 48), 5}, {0.02f, AeWindow(1, 1, 2, 2), 1},
    };
    const U32 codes[] = {BAYER_RG12P, BAYER_RG16};
    for (const U32 code : codes) {
        // The largest image of the slot holds the 16-bit format here
        CameraManagerTester other(false);
        other.configureScripted(Backend::USB3, 4u * 1024u * 1024u);
        other.setFormat((code == BAYER_RG16) ? PixelFormat::BayerRG16 : PixelFormat::BayerRG12p, code);
        other.paramSet_AE_HOLD(Fw::On::ON, Fw::ParamValid::VALID);
        other.softwareAe(true);
        other.setGeometry(WIDTH, HEIGHT, code);
        other.startCapture(1);
        U64 block = 1;
        for (const Case& c : cases) {
            other.paramSet_AE_FRACTION(c.fraction, Fw::ParamValid::VALID);
            other.paramSend_AE_FRACTION(0, 0);
            other.paramSet_AE_WINDOW(c.window, Fw::ParamValid::VALID);
            other.paramSend_AE_WINDOW(0, 0);
            other.paramSet_AE_STEP(c.step, Fw::ParamValid::VALID);
            other.paramSend_AE_STEP(0, 0);
            other.tick();
            ASSERT_EQ(other.eventHistory_SlotParameterIgnored->size(), 0u);
            for (U32 image = 0; image < 3; image++) {
                std::vector<U16> samples(WIDTH * HEIGHT);
                for (U16& sample : samples) {
                    // A narrow and a wide spread, so that fraction and window change the result
                    sample = static_cast<U16>((image == 0) ? STest::Pick::lowerUpper(0, 4095)
                                                           : STest::Pick::lowerUpper(1000, 1000 + (image * 40)));
                }
                const Sample at = [&samples](U32 x, U32 y) { return samples[(y * WIDTH) + x]; };
                FrameSpec frame;
                frame.blockId = block++;
                frame.pixelFormat = code;
                frame.validPayload = imageBytes(WIDTH, HEIGHT, code) + CHUNKS;
                frame.image = (code == BAYER_RG16) ? pack16(WIDTH, HEIGHT, at, static_cast<U8>(image * 7))
                                                   : pack12(WIDTH, HEIGHT, at);
                other.storeFrame(frame);
                const U16 expected = measuredOf(WIDTH, HEIGHT, at, c.window, c.step, static_cast<F64>(c.fraction));
                ASSERT_EQ(other.lastInfo().get_measuredValue(), expected)
                    << "fraction " << c.fraction << " step " << c.step << " window width " << c.window.get_width();
                ASSERT_EQ(other.tlmHistory_AeMeasuredValue->at(other.tlmHistory_AeMeasuredValue->size() - 1).arg,
                          expected);
                ASSERT_EQ(other.lastInfo().get_aeAction(), AeAction::HELD);
            }
        }
    }
}

void CameraManagerTester::SampleValue() {
    this->paramSet_AE_HOLD(Fw::On::ON, Fw::ParamValid::VALID);
    this->paramSet_AE_WINDOW(AeWindow(0, 0, 1, 1), Fw::ParamValid::VALID);
    this->softwareAe(true);
    this->startCapture(1);
    // BayerRG12p: the two samples of a byte triple, one counted at a time
    const U16 values[][2] = {{0x001, 0x000}, {0x000, 0x001}, {0xFFF, 0x000}, {0x000, 0xFFF}, {0xABC, 0x123},
                             {0x0F0, 0xF0F}, {0x800, 0x7FF}, {0x00F, 0xFF0}, {0x100, 0x010}};
    for (const auto& pair : values) {
        for (U32 column = 0; column < 2; column++) {
            SET_PRM(AE_WINDOW, AeWindow(column, 0, 1, 1));
            this->tick();
            FrameSpec frame;
            frame.blockId = this->nextBlock++;
            frame.image.assign(IMAGE, 0);
            // The bytes of SDD 3.13, written here by hand: b0 = p0 low, b1 = p0 high nibble | p1 low nibble << 4
            frame.image[0] = static_cast<U8>(pair[0] & 0xFF);
            frame.image[1] = static_cast<U8>((pair[0] >> 8) | ((pair[1] & 0xF) << 4));
            frame.image[2] = static_cast<U8>(pair[1] >> 4);
            this->storeFrame(frame);
            ASSERT_EQ(this->lastInfo().get_measuredValue(), pair[column]) << pair[0] << " " << pair[1];
        }
    }
    this->requestStop();
    // BayerRG16: every low nibble is dropped. The largest image of the slot is raised to hold the format
    this->component.m_maxPayloadBytes = imageBytes(WIDTH, HEIGHT, BAYER_RG16);
    this->setFormat(PixelFormat::BayerRG16, BAYER_RG16);
    this->startCapture(2);
    SET_PRM(AE_WINDOW, AeWindow(0, 0, 1, 1));
    this->tick();
    const U16 samples[] = {0, 1, 0x7FF, 0x800, 0xFFE, 0xFFF, 0xABC};
    for (const U16 n : samples) {
        for (U32 low = 0; low < 16; low++) {
            const U32 value = (static_cast<U32>(n) * 16u) + low;
            FrameSpec frame;
            frame.blockId = this->nextBlock++;
            frame.pixelFormat = BAYER_RG16;
            frame.validPayload = imageBytes(WIDTH, HEIGHT, BAYER_RG16) + CHUNKS;
            frame.image.assign(imageBytes(WIDTH, HEIGHT, BAYER_RG16), 0);
            frame.image[0] = static_cast<U8>(value & 0xFF);
            frame.image[1] = static_cast<U8>(value >> 8);
            this->storeFrame(frame);
            ASSERT_EQ(this->lastInfo().get_measuredValue(), n) << "low nibble " << low;
        }
    }
}

void CameraManagerTester::AeDesaturate() {
    this->softwareAe(true);
    this->startCapture(1);
    ImageInfo info = this->storeFlat(4095, 8000);
    ASSERT_EQ(info.get_aeAction(), AeAction::DESATURATE);
    ASSERT_EQ(info.get_measuredValue(), 4095u);
    ASSERT_FALSE(info.get_aeLimited());
    ASSERT_DOUBLE_EQ(info.get_exposureTime(), 8000.0);
    std::vector<U32> writes = this->exposureWrites();
    ASSERT_EQ(writes.size(), 1u);
    ASSERT_EQ(writes[0], 800u);
    ASSERT_DOUBLE_EQ(LAST_TLM(AeExposureWritten), 800.0);
    // A clip value below 4095 and another divisor
    SET_PRM(AE_TARGET, 2000.0f);
    SET_PRM(AE_CLIP, 3000);
    SET_PRM(AE_DESATURATION, 4.0f);
    info = this->storeFlat(3000, 6000);
    ASSERT_EVENTS_SlotParameterIgnored_SIZE(0);
    ASSERT_EQ(info.get_aeAction(), AeAction::DESATURATE);
    writes = this->exposureWrites();
    ASSERT_EQ(writes.size(), 2u);
    ASSERT_EQ(writes[1], 1500u);
    // One below the clip value is not saturated
    info = this->storeFlat(2999, 6000);
    ASSERT_EQ(info.get_aeAction(), AeAction::ADJUST);
}

void CameraManagerTester::AeAdjust() {
    this->softwareAe(true);
    this->startCapture(1);
    struct Case {
        U16 measured;
        U32 exposure;
        F64 expected;  //!< worked by hand: exposure x 3673.5 / max(measured - 20, 1)
    };
    // Above the band, below it, just outside each edge of it, at black, below black, one and two above black
    const Case cases[] = {{4000, 5000, 4614.949749}, {1000, 1000, 3748.469388}, {3508, 3000, 3159.547018},
                          {3879, 7000, 6663.513864}, {20, 20, 73470.0},         {5, 23, 84490.5},
                          {21, 17, 62449.5},         {22, 30, 55102.5}};
    U32 count = 0;
    for (const Case& c : cases) {
        const ImageInfo info = this->storeFlat(c.measured, c.exposure);
        count++;
        ASSERT_EQ(info.get_aeAction(), AeAction::ADJUST) << c.measured;
        ASSERT_EQ(info.get_measuredValue(), c.measured);
        ASSERT_FALSE(info.get_aeLimited()) << c.measured;
        const std::vector<U32> writes = this->exposureWrites();
        ASSERT_EQ(writes.size(), count) << c.measured;
        ASSERT_NEAR(static_cast<F64>(writes.back()), c.expected, 0.5 + 1e-6) << c.measured;
        ASSERT_NEAR(LAST_TLM(AeExposureWritten), c.expected, 1e-6);
    }
}

void CameraManagerTester::AeInBand() {
    this->softwareAe(true);
    this->startCapture(1);
    // Band 0.05 x 3693.5 = 184.675: 3509 to 3878 are inside
    const U16 inside[] = {3509, 3878, 3693, 3694, 3600};
    for (const U16 measured : inside) {
        const ImageInfo info = this->storeFlat(measured, 4000);
        ASSERT_EQ(info.get_aeAction(), AeAction::IN_BAND) << measured;
        ASSERT_EQ(info.get_measuredValue(), measured);
        ASSERT_FALSE(info.get_aeLimited());
    }
    ASSERT_EQ(this->exposureWrites().size(), 0u);
    // A band of 0: only the target itself, which no sample value is with the default target
    SET_PRM(AE_TARGET, 3000.0f);
    SET_PRM(AE_BAND, 0.0f);
    ASSERT_EQ(this->storeFlat(3000, 4000).get_aeAction(), AeAction::IN_BAND);
    ASSERT_EQ(this->storeFlat(3001, 4000).get_aeAction(), AeAction::ADJUST);
    ASSERT_EQ(this->storeFlat(2999, 4100).get_aeAction(), AeAction::ADJUST);
    ASSERT_EVENTS_SlotParameterIgnored_SIZE(0);
}

void CameraManagerTester::AeLimits() {
    // Frame rate 10 Hz with its control on: 100000 us, the default AE_EXPOSURE_MAX as well
    this->paramSet_FRAME_RATE(10.0, Fw::ParamValid::VALID);
    this->softwareAe(true);
    this->startCapture(1);
    // Below the camera's minimum of 16 us
    ImageInfo info = this->storeFlat(4095, 100);
    ASSERT_EQ(info.get_aeAction(), AeAction::DESATURATE);
    ASSERT_TRUE(info.get_aeLimited());
    ASSERT_EQ(this->exposureWrites().back(), 16u);
    ASSERT_TRUE(LAST_TLM(AeLimited));
    // Below AE_EXPOSURE_MIN, above the camera's minimum
    SET_PRM(AE_EXPOSURE_MIN, 50.0);
    info = this->storeFlat(4095, 120);
    ASSERT_TRUE(info.get_aeLimited());
    ASSERT_EQ(this->exposureWrites().back(), 50u);
    // Not limited: the flag clears
    info = this->storeFlat(4095, 8000);
    ASSERT_FALSE(info.get_aeLimited());
    ASSERT_EQ(this->exposureWrites().back(), 800u);
    ASSERT_FALSE(LAST_TLM(AeLimited));
    // Above AE_EXPOSURE_MAX
    SET_PRM(AE_EXPOSURE_MAX, 60000.0);
    info = this->storeFlat(100, 50000);
    ASSERT_EQ(info.get_aeAction(), AeAction::ADJUST);
    ASSERT_TRUE(info.get_aeLimited());
    ASSERT_EQ(this->exposureWrites().back(), 60000u);
    // Above the frame period with the frame-rate control on: AE_EXPOSURE_MAX and the camera's maximum are above it
    SET_PRM(AE_EXPOSURE_MAX, 50000000.0);
    info = this->storeFlat(100, 50000);
    ASSERT_TRUE(info.get_aeLimited());
    ASSERT_EQ(this->exposureWrites().back(), 100000u);
    ASSERT_EVENTS_SlotParameterIgnored_SIZE(0);
    this->requestStop();
    // The control off: the frame period does not limit, the camera's maximum does
    this->paramSet_FRAME_RATE_ENABLE(false, Fw::ParamValid::VALID);
    this->component.loadParameters();
    this->startCapture(2);
    info = this->storeFlat(100, 50000);
    ASSERT_FALSE(info.get_aeLimited());
    ASSERT_NEAR(static_cast<F64>(this->exposureWrites().back()), 2295937.5 /* 50000 x 3673.5 / 80 */, 0.51);
    info = this->storeFlat(21, 20000000);
    ASSERT_TRUE(info.get_aeLimited());
    ASSERT_EQ(this->exposureWrites().back(), 30000003u);
    // A camera maximum below AE_EXPOSURE_MAX read at the next start
    this->requestStop();
    this->camera.setRegister(RegisterTable::EXPOSURE_TIME_MAX_ADDRESS, 70000);
    this->camera.setRegister(RegisterTable::EXPOSURE_TIME_MIN_ADDRESS, 300);
    this->startCapture(3);
    info = this->storeFlat(100, 50000);
    ASSERT_TRUE(info.get_aeLimited());
    ASSERT_EQ(this->exposureWrites().back(), 70000u);
    info = this->storeFlat(4095, 1000);
    ASSERT_TRUE(info.get_aeLimited());
    ASSERT_EQ(this->exposureWrites().back(), 300u);
}

void CameraManagerTester::AeNoEqualWrite() {
    this->softwareAe(true);
    this->startCapture(1);
    // New exposure equal to the chunk exposure: an image at the upper limit that is still too dark
    ImageInfo info = this->storeFlat(100, 100000);
    ASSERT_EQ(info.get_aeAction(), AeAction::ADJUST);
    ASSERT_TRUE(info.get_aeLimited());
    ASSERT_EQ(this->exposureWrites().size(), 0u);
    // New exposure equal to the last written: the image after a write still carries the earlier exposure
    info = this->storeFlat(4095, 8000);
    ASSERT_EQ(this->exposureWrites().size(), 1u);
    info = this->storeFlat(4095, 8000);
    ASSERT_EQ(info.get_aeAction(), AeAction::DESATURATE);
    ASSERT_EQ(this->exposureWrites().size(), 1u);
    // Within 0.5 us of the last written: not written; more than that: written
    info = this->storeFlat(4095, 8004);
    ASSERT_EQ(this->exposureWrites().size(), 1u);
    info = this->storeFlat(4095, 8006);
    ASSERT_EQ(this->exposureWrites().size(), 2u);
    ASSERT_EQ(this->exposureWrites().back(), 801u);
    // A new sequence has no last written exposure
    this->requestStop();
    this->startCapture(2);
    info = this->storeFlat(4095, 8006);
    ASSERT_EQ(this->exposureWrites().size(), 1u);
}

void CameraManagerTester::AeHold() {
    this->paramSet_AE_HOLD(Fw::On::ON, Fw::ParamValid::VALID);
    this->softwareAe(true);
    this->startCapture(1);
    const U16 values[] = {4095, 100, 3700};
    for (const U16 value : values) {
        const ImageInfo info = this->storeFlat(value, 8000);
        ASSERT_EQ(info.get_aeAction(), AeAction::HELD);
        ASSERT_EQ(info.get_measuredValue(), value);
        ASSERT_FALSE(info.get_aeLimited());
    }
    ASSERT_EQ(this->exposureWrites().size(), 0u);
    ASSERT_EQ(LAST_TLM(AeHold), Fw::On::ON);
    // Off during capture: acts from the next image
    SET_PRM(AE_HOLD, Fw::On::OFF);
    ASSERT_EQ(this->storeFlat(4095, 8000).get_aeAction(), AeAction::DESATURATE);
    ASSERT_EQ(this->exposureWrites().size(), 1u);
    ASSERT_EQ(LAST_TLM(AeHold), Fw::On::OFF);
    // And on again
    SET_PRM(AE_HOLD, Fw::On::ON);
    ASSERT_EQ(this->storeFlat(100, 9000).get_aeAction(), AeAction::HELD);
    ASSERT_EQ(this->exposureWrites().size(), 1u);
}

void CameraManagerTester::AeParameterRanges() {
    const F32 nanF = std::numeric_limits<F32>::quiet_NaN();
    const F64 nanD = std::numeric_limits<F64>::quiet_NaN();
    FwSizeType ignored = 0;
    // No image comes in the ticks of the capture below: the image timeout is put beyond them
    this->setImageTimeout(60000);
#define TAKEN(NAME, Channel, value)                                    \
    do {                                                               \
        SET_PRM(NAME, value);                                          \
        this->tick();                                                  \
        ASSERT_EVENTS_SlotParameterIgnored_SIZE(ignored);              \
        ASSERT_EQ(LAST_TLM(Channel), value) << #NAME << " " << #value; \
    } while (false)
#define IGNORED(NAME, Channel, value)                                                                       \
    do {                                                                                                    \
        const auto inUse = LAST_TLM(Channel);                                                               \
        SET_PRM(NAME, value);                                                                               \
        this->tick();                                                                                       \
        ignored++;                                                                                          \
        ASSERT_EVENTS_SlotParameterIgnored_SIZE(ignored);                                                   \
        ASSERT_EQ(this->eventHistory_SlotParameterIgnored->at(ignored - 1).parameter, SlotParameter::NAME); \
        ASSERT_EQ(LAST_TLM(Channel), inUse) << #NAME << " " << #value;                                      \
        /* The value is checked once: a tick more raises nothing */                                         \
        this->tick();                                                                                       \
        ASSERT_EVENTS_SlotParameterIgnored_SIZE(ignored);                                                   \
    } while (false)
    // Defaults in use
    ASSERT_FLOAT_EQ(LAST_TLM(AeFraction), 0.01f);
    ASSERT_FLOAT_EQ(LAST_TLM(AeTarget), 3693.5f);
    ASSERT_FLOAT_EQ(LAST_TLM(AeBand), 0.05f);
    ASSERT_EQ(LAST_TLM(AeClip), 4095u);
    ASSERT_FLOAT_EQ(LAST_TLM(AeDesaturation), 10.0f);
    ASSERT_FLOAT_EQ(LAST_TLM(AeBlack), 20.0f);
    ASSERT_DOUBLE_EQ(LAST_TLM(AeExposureMin), 0.0);
    ASSERT_DOUBLE_EQ(LAST_TLM(AeExposureMax), 100000.0);
    ASSERT_EQ(LAST_TLM(AeStep), 1u);
    ASSERT_EQ(LAST_TLM(AeHold), Fw::On::OFF);
    ASSERT_EQ(LAST_TLM(AeWindowInUse), AeWindow(0, 0, 0, 0));
    // AE_FRACTION: above 0.0, to 1.0
    TAKEN(AE_FRACTION, AeFraction, 1.0f);
    TAKEN(AE_FRACTION, AeFraction, std::numeric_limits<F32>::min());
    IGNORED(AE_FRACTION, AeFraction, 0.0f);
    IGNORED(AE_FRACTION, AeFraction, std::nextafter(1.0f, 2.0f));
    IGNORED(AE_FRACTION, AeFraction, -0.5f);
    IGNORED(AE_FRACTION, AeFraction, nanF);
    // AE_TARGET: above AE_BLACK in use (20), to 4095
    TAKEN(AE_TARGET, AeTarget, 4095.0f);
    TAKEN(AE_TARGET, AeTarget, std::nextafter(20.0f, 21.0f));
    IGNORED(AE_TARGET, AeTarget, 20.0f);
    IGNORED(AE_TARGET, AeTarget, std::nextafter(4095.0f, 5000.0f));
    IGNORED(AE_TARGET, AeTarget, nanF);
    TAKEN(AE_TARGET, AeTarget, 3000.0f);
    // AE_CLIP: above AE_TARGET in use, to 4095
    TAKEN(AE_CLIP, AeClip, 3001);
    IGNORED(AE_CLIP, AeClip, 3000);
    IGNORED(AE_CLIP, AeClip, 4096);
    IGNORED(AE_CLIP, AeClip, 0);
    // AE_TARGET below AE_CLIP in use (3001) unless that is 4095
    IGNORED(AE_TARGET, AeTarget, 3001.0f);
    TAKEN(AE_TARGET, AeTarget, std::nextafter(3001.0f, 0.0f));
    TAKEN(AE_TARGET, AeTarget, 3000.0f);
    TAKEN(AE_CLIP, AeClip, 4095);
    TAKEN(AE_TARGET, AeTarget, 4095.0f);
    TAKEN(AE_TARGET, AeTarget, 3000.0f);
    // AE_BAND: 0.0 to 1.0
    TAKEN(AE_BAND, AeBand, 0.0f);
    TAKEN(AE_BAND, AeBand, 1.0f);
    IGNORED(AE_BAND, AeBand, std::nextafter(1.0f, 2.0f));
    IGNORED(AE_BAND, AeBand, -std::numeric_limits<F32>::min());
    IGNORED(AE_BAND, AeBand, nanF);
    // AE_DESATURATION: above 1.0
    TAKEN(AE_DESATURATION, AeDesaturation, std::nextafter(1.0f, 2.0f));
    TAKEN(AE_DESATURATION, AeDesaturation, std::numeric_limits<F32>::max());
    IGNORED(AE_DESATURATION, AeDesaturation, 1.0f);
    IGNORED(AE_DESATURATION, AeDesaturation, 0.0f);
    IGNORED(AE_DESATURATION, AeDesaturation, nanF);
    // AE_BLACK: 0.0 to below AE_TARGET in use (3000)
    TAKEN(AE_BLACK, AeBlack, 0.0f);
    TAKEN(AE_BLACK, AeBlack, std::nextafter(3000.0f, 0.0f));
    IGNORED(AE_BLACK, AeBlack, 3000.0f);
    IGNORED(AE_BLACK, AeBlack, -1.0f);
    IGNORED(AE_BLACK, AeBlack, nanF);
    // AE_EXPOSURE_MIN: 0.0 or more, at or below AE_EXPOSURE_MAX in use (100000)
    TAKEN(AE_EXPOSURE_MIN, AeExposureMin, 100000.0);
    TAKEN(AE_EXPOSURE_MIN, AeExposureMin, 0.0);
    IGNORED(AE_EXPOSURE_MIN, AeExposureMin, std::nextafter(100000.0, 200000.0));
    IGNORED(AE_EXPOSURE_MIN, AeExposureMin, -1.0);
    IGNORED(AE_EXPOSURE_MIN, AeExposureMin, nanD);
    TAKEN(AE_EXPOSURE_MIN, AeExposureMin, 500.0);
    // AE_EXPOSURE_MAX: at or above AE_EXPOSURE_MIN in use (500)
    TAKEN(AE_EXPOSURE_MAX, AeExposureMax, 500.0);
    TAKEN(AE_EXPOSURE_MAX, AeExposureMax, 1.0e12);
    IGNORED(AE_EXPOSURE_MAX, AeExposureMax, std::nextafter(500.0, 0.0));
    IGNORED(AE_EXPOSURE_MAX, AeExposureMax, nanD);
    // AE_STEP: odd, 1 or more
    TAKEN(AE_STEP, AeStep, 3u);
    TAKEN(AE_STEP, AeStep, 0xFFFFFFFFu);
    TAKEN(AE_STEP, AeStep, 1u);
    IGNORED(AE_STEP, AeStep, 0u);
    IGNORED(AE_STEP, AeStep, 2u);
    IGNORED(AE_STEP, AeStep, 0xFFFFFFFEu);
    // AE_WINDOW with no image held: every window is taken (checked at capture start)
    TAKEN(AE_WINDOW, AeWindowInUse, AeWindow(0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu));
    TAKEN(AE_WINDOW, AeWindowInUse, AeWindow(1, 2, 3, 4));
    // With an image held: inside at each edge is taken, each member outside is ignored and named
    this->startCapture(1);
    TAKEN(AE_WINDOW, AeWindowInUse, AeWindow(0, 0, WIDTH, HEIGHT));
    TAKEN(AE_WINDOW, AeWindowInUse, AeWindow(WIDTH - 1, HEIGHT - 1, 1, 1));
    TAKEN(AE_WINDOW, AeWindowInUse, AeWindow(WIDTH, HEIGHT, 0, 5));
    IGNORED(AE_WINDOW, AeWindowInUse, AeWindow(WIDTH, 0, 1, 1));
    ASSERT_DOUBLE_EQ(this->eventHistory_SlotParameterIgnored->at(ignored - 1).value, static_cast<F64>(WIDTH));
    IGNORED(AE_WINDOW, AeWindowInUse, AeWindow(0, HEIGHT, 1, 1));
    ASSERT_DOUBLE_EQ(this->eventHistory_SlotParameterIgnored->at(ignored - 1).value, static_cast<F64>(HEIGHT));
    IGNORED(AE_WINDOW, AeWindowInUse, AeWindow(1, 0, WIDTH, 1));
    ASSERT_DOUBLE_EQ(this->eventHistory_SlotParameterIgnored->at(ignored - 1).value, static_cast<F64>(WIDTH));
    IGNORED(AE_WINDOW, AeWindowInUse, AeWindow(0, 1, 1, HEIGHT));
    ASSERT_DOUBLE_EQ(this->eventHistory_SlotParameterIgnored->at(ignored - 1).value, static_cast<F64>(HEIGHT));
    IGNORED(AE_WINDOW, AeWindowInUse, AeWindow(1, 1, 0xFFFFFFFFu, 0xFFFFFFFFu));
#undef TAKEN
#undef IGNORED
}

void CameraManagerTester::AeWindowOutside() {
    // A bright corner the window would pick, were it used
    const Sample scene = [](U32 x, U32 y) { return static_cast<U16>(((x < 4) && (y < 4)) ? 4000 : 500); };
    const AeWindow whole(0, 0, 0, 0);
    this->paramSet_AE_HOLD(Fw::On::ON, Fw::ParamValid::VALID);
    this->paramSet_AE_FRACTION(0.5f, Fw::ParamValid::VALID);
    this->paramSet_AE_WINDOW(AeWindow(0, 0, WIDTH + 1, 4), Fw::ParamValid::VALID);
    this->softwareAe(true);
    this->startCapture(1);
    ASSERT_EVENTS_AeWindowOutsideImage_SIZE(1);
    ASSERT_EVENTS_AeWindowOutsideImage(0, AeWindow(0, 0, WIDTH + 1, 4), WIDTH, HEIGHT);
    FrameSpec frame;
    frame.blockId = 1;
    frame.image = pack12(WIDTH, HEIGHT, scene);
    this->storeFrame(frame);
    ASSERT_EQ(this->lastInfo().get_measuredValue(), measuredOf(WIDTH, HEIGHT, scene, whole, 1, 0.5));
    ASSERT_EQ(this->lastInfo().get_measuredValue(), 500u);
    // A window inside is taken during capture and counts the corner only
    SET_PRM(AE_WINDOW, AeWindow(0, 0, 4, 4));
    this->tick();
    frame.blockId = 2;
    this->storeFrame(frame);
    ASSERT_EQ(this->lastInfo().get_measuredValue(), 4000u);
    // A window outside the image set during capture is ignored: the one in use stays
    SET_PRM(AE_WINDOW, AeWindow(WIDTH - 2, HEIGHT - 2, 4, 4));
    this->tick();
    ASSERT_EVENTS_SlotParameterIgnored_SIZE(1);
    ASSERT_EQ(this->eventHistory_SlotParameterIgnored->at(0).parameter, SlotParameter::AE_WINDOW);
    ASSERT_DOUBLE_EQ(this->eventHistory_SlotParameterIgnored->at(0).value, 4.0);
    ASSERT_EQ(LAST_TLM(AeWindowInUse), AeWindow(0, 0, 4, 4));
    frame.blockId = 3;
    this->storeFrame(frame);
    ASSERT_EQ(this->lastInfo().get_measuredValue(), 4000u);
    ASSERT_EVENTS_AeWindowOutsideImage_SIZE(1);
    this->requestStop();
    // Set between the read-back and the acquisition start: ignored as during capture
    bool sent = false;
    this->camera.onControl = [this, &sent]() {
        if ((not sent) && (this->camera.writeCount(SIRM + 0x18) > 0)) {
            sent = true;
            this->paramSet_AE_WINDOW(AeWindow(0, 0, 4, HEIGHT + 1), Fw::ParamValid::VALID);
            this->paramSend_AE_WINDOW(0, 0);
        }
    };
    this->camera.clearWrites();
    this->startCapture(2);
    this->camera.onControl = nullptr;
    ASSERT_TRUE(sent);
    this->tick();
    ASSERT_EVENTS_SlotParameterIgnored_SIZE(2);
    ASSERT_DOUBLE_EQ(this->eventHistory_SlotParameterIgnored->at(1).value, static_cast<F64>(HEIGHT + 1));
    ASSERT_EQ(LAST_TLM(AeWindowInUse), AeWindow(0, 0, 4, 4));
    frame.blockId = 4;
    this->storeFrame(frame);
    ASSERT_EQ(this->lastInfo().get_measuredValue(), 4000u);
    // The reader cuts whatever window it is handed to the image: no sample outside is read (ASan would show one)
    this->component.m_readerLock.lock();
    this->component.m_reader.ae.offsetX = WIDTH - 2;
    this->component.m_reader.ae.offsetY = HEIGHT - 2;
    this->component.m_reader.ae.width = 0xFFFFFFFFu;
    this->component.m_reader.ae.height = 0xFFFFFFFFu;
    this->component.m_reader.ae.step = 0xFFFFFFFFu;
    this->component.m_readerLock.unLock();
    frame.blockId = 5;
    this->storeFrame(frame);
    ASSERT_EQ(this->lastInfo().get_measuredValue(), 500u);
    this->component.m_readerLock.lock();
    this->component.m_reader.ae.offsetX = WIDTH;
    this->component.m_reader.ae.step = 0;
    this->component.m_readerLock.unLock();
    frame.blockId = 6;
    this->storeFrame(frame);
    ASSERT_EQ(this->lastInfo().get_measuredValue(), 500u);
}

void CameraManagerTester::AeParameterDuringCapture() {
    this->softwareAe(true);
    this->startCapture(1);
    ImageInfo info = this->storeFlat(1000, 1000);
    ASSERT_NEAR(static_cast<F64>(this->exposureWrites().back()), 3748.469388 /* 1000 x 3673.5 / 980 */, 0.51);
    // Another target: the calculation of the next frame uses it
    SET_PRM(AE_TARGET, 2000.0f);
    info = this->storeFlat(1000, 1000);
    ASSERT_EQ(info.get_aeAction(), AeAction::ADJUST);
    ASSERT_EQ(this->exposureWrites().size(), 2u);
    ASSERT_NEAR(static_cast<F64>(this->exposureWrites().back()), 2020.408163 /* 1000 x 1980 / 980 */, 0.51);
    ASSERT_FLOAT_EQ(LAST_TLM(AeTarget), 2000.0f);
    // Black as well, recorded in the metadata of that frame
    SET_PRM(AE_BLACK, 100.0f);
    info = this->storeFlat(1000, 3000);
    ASSERT_NEAR(static_cast<F64>(this->exposureWrites().back()), 6333.333333 /* 3000 x 1900 / 900 */, 0.51);
    ASSERT_FLOAT_EQ(info.get_aeBlack(), 100.0f);
    // EXPOSURE_TIME is a camera parameter: not written before the next capture start
    this->paramSet_EXPOSURE_TIME(77777.0, Fw::ParamValid::VALID);
    this->paramSend_EXPOSURE_TIME(0, 0);
    this->tick();
    info = this->storeFlat(2000, 3000);
    ASSERT_EQ(info.get_aeAction(), AeAction::IN_BAND);
    const std::vector<U32> writes = this->exposureWrites();
    ASSERT_EQ(writes.size(), 3u);
    for (const U32 write : writes) {
        ASSERT_NE(write, 77777u);
    }
    // SOFTWARE_AE itself applies at capture start: off by command, the sequence goes on measuring
    SET_PRM(SOFTWARE_AE, Fw::On::OFF);
    this->tick();
    ASSERT_EQ(this->storeFlat(2000, 3000).get_aeAction(), AeAction::IN_BAND);
    this->requestStop();
    this->startCapture(2);
    ASSERT_EQ(this->storeFlat(2000, 3000).get_aeAction(), AeAction::OFF);
    ASSERT_EQ(this->camera.getRegister(this->address("ExposureTime")), 77777u);
}

void CameraManagerTester::AeWriteFails() {
    const U32 exposure = this->address("ExposureTime");
    this->softwareAe(true);
    this->startCapture(1);
    ScriptedTransport::Answer refuse;
    refuse.gencpStatus = 0x8006;
    ScriptedTransport::Answer silent;
    silent.silent = true;
    U32 stored = 0;
    U32 attempts = 0;
    // Failure 1 refused, 2 with no acknowledgement, 3 refused
    for (U32 failure = 1; failure <= 3; failure++) {
        this->camera.answer(exposure, (failure == 2) ? silent : refuse);
        ImageInfo info = this->storeFlat(4095, 8000 + (failure * 100));
        stored++;
        attempts++;
        ASSERT_EQ(info.get_aeAction(), AeAction::DESATURATE);
        ASSERT_EQ(this->exposureWrites().size(), attempts);
        ASSERT_EQ(LAST_TLM(AeWritesFailed), failure);
        ASSERT_EVENTS_AeExposureWriteFailed_SIZE(1);
        // The ten frames after a failure: measured, action computed, no write
        for (U32 i = 0; i < Cfg::AE_WRITE_RETRY_IMAGES; i++) {
            info = this->storeFlat((i % 2 == 0) ? 4095 : 100, 8000 + (failure * 100));
            stored++;
            ASSERT_EQ(info.get_aeAction(), (i % 2 == 0) ? AeAction::DESATURATE : AeAction::ADJUST);
            ASSERT_EQ(info.get_measuredValue(), (i % 2 == 0) ? 4095u : 100u);
            ASSERT_EQ(this->exposureWrites().size(), attempts) << "frame " << i << " after failure " << failure;
        }
    }
    ASSERT_EQ(this->eventHistory_AeExposureWriteFailed->at(0).status, ControlStatus::REFUSED);
    ASSERT_EQ(this->eventHistory_AeExposureWriteFailed->at(0).gencpStatus, 0x8006u);
    ASSERT_DOUBLE_EQ(this->eventHistory_AeExposureWriteFailed->at(0).exposureTime, 810.0);
    // The eleventh frame after the last failure gives a write; acknowledged now
    this->camera.clearAnswers();
    ASSERT_EQ(this->storeFlat(4095, 9000).get_aeAction(), AeAction::DESATURATE);
    stored++;
    attempts++;
    ASSERT_EQ(this->exposureWrites().size(), attempts);
    ASSERT_DOUBLE_EQ(LAST_TLM(AeExposureWritten), 900.0);
    ASSERT_EQ(LAST_TLM(AeWritesFailed), 3u);
    ASSERT_EQ(this->productSendHistory->size(), stored);
    ASSERT_EQ(this->state(), SlotState::CAPTURING);
    // No exposure written was recorded for the failed writes: 810 is still new
    ASSERT_EVENTS_AeExposureWriteFailed_SIZE(1);
    this->requestStop();
    // A new sequence raises the event again, here for a write with no acknowledgement
    this->startCapture(2);
    this->camera.answer(exposure, silent);
    (void)this->storeFlat(4095, 8000);
    ASSERT_EVENTS_AeExposureWriteFailed_SIZE(2);
    ASSERT_EQ(this->eventHistory_AeExposureWriteFailed->at(1).status, ControlStatus::TIMEOUT);
    ASSERT_EQ(LAST_TLM(AeWritesFailed), 4u);
    this->camera.clearAnswers();
    // Sequence 2 ended on a failed write: the frames to pass over do not carry into sequence 3
    this->requestStop();
    this->startCapture(3);
    ASSERT_EQ(this->exposureWrites().size(), 0u);
    ASSERT_EQ(this->storeFlat(4095, 8000).get_aeAction(), AeAction::DESATURATE);
    ASSERT_EQ(this->exposureWrites().size(), 1u);
    ASSERT_EQ(this->exposureWrites().back(), 800u);
    // Nor does the exposure last written: 800 was written in sequence 3; the image of sequence 4, at another
    // exposure time, asks for 800 again and it is written
    this->requestStop();
    this->startCapture(4);
    ASSERT_EQ(this->exposureWrites().size(), 0u);
    ASSERT_EQ(this->storeFlat(4095, 8000).get_aeAction(), AeAction::DESATURATE);
    ASSERT_EQ(this->exposureWrites().size(), 1u);
    ASSERT_EQ(this->exposureWrites().back(), 800u);
    // Within the sequence the same value is not written twice
    ASSERT_EQ(this->storeFlat(4095, 8000).get_aeAction(), AeAction::DESATURATE);
    ASSERT_EQ(this->exposureWrites().size(), 1u);
}

void CameraManagerTester::AeWriteWaitBounded() {
    this->paramSet_ACK_TIMEOUT(1000, Fw::ParamValid::VALID);
    this->softwareAe(true);
    this->startCapture(1);
    ScriptedTransport::Answer silent;
    silent.silent = true;
    this->camera.answer(this->address("ExposureTime"), silent);
    this->camera.maxExchangeWaitMs = 0;
    const U32 waited = this->camera.totalWaitMs;
    const auto begin = std::chrono::steady_clock::now();
    (void)this->storeFlat(4095, 8000);
    ASSERT_EQ(this->exposureWrites().size(), 1u);
    // The exchange waited AE_ACK_WAIT_MAX_MS, not ACK_TIMEOUT
    ASSERT_LE(this->camera.totalWaitMs - waited, Cfg::AE_ACK_WAIT_MAX_MS);
    ASSERT_GT(this->camera.totalWaitMs - waited, 0u);
    ASSERT_LE(this->camera.maxExchangeWaitMs, Cfg::AE_ACK_WAIT_MAX_MS);
    this->camera.clearAnswers();
    this->requestStop();
    const auto took = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begin);
    ASSERT_EQ(this->state(), SlotState::IDLE);
    ASSERT_LT(took.count() + (this->camera.totalWaitMs - waited), 1500);
    // An ACK_TIMEOUT below AE_ACK_WAIT_MAX_MS is the wait
    this->paramSet_ACK_TIMEOUT(40, Fw::ParamValid::VALID);
    this->component.loadParameters();
    this->startCapture(2);
    this->camera.answer(this->address("ExposureTime"), silent);
    const U32 before = this->camera.totalWaitMs;
    (void)this->storeFlat(4095, 8000);
    ASSERT_LE(this->camera.totalWaitMs - before, 40u);
    this->camera.clearAnswers();
}

void CameraManagerTester::AeWriteFailsSustained() {
    this->softwareAe(true);
    this->startCapture(1);
    ScriptedTransport::Answer silent;
    silent.silent = true;
    this->camera.answer(this->address("ExposureTime"), silent);
    const FwSizeType pings = this->fromPortHistory_pingOut->size();
    for (U32 i = 0; i < 100; i++) {
        const U16 value = static_cast<U16>((i % 3 == 0) ? 4095 : 200 + i);
        const ImageInfo info = this->storeFlat(value, 8000);
        ASSERT_EQ(info.get_measuredValue(), value);
        ASSERT_EQ(info.get_aeAction(), (value == 4095) ? AeAction::DESATURATE : AeAction::ADJUST);
        ASSERT_EQ(info.get_imageIndex(), i);
        // One write in every eleven images
        ASSERT_EQ(this->exposureWrites().size(), (i / (Cfg::AE_WRITE_RETRY_IMAGES + 1)) + 1) << i;
        this->invoke_to_pingIn(0, i);
        this->tick();
        ASSERT_EQ(this->fromPortHistory_pingOut->size(), pings + i + 1);
        ASSERT_EQ(this->state(), SlotState::CAPTURING);
    }
    ASSERT_EQ(this->productSendHistory->size(), 100u);
    ASSERT_EQ(this->exposureWrites().size(), 10u);
    ASSERT_EQ(LAST_TLM(AeWritesFailed), 10u);
    ASSERT_EVENTS_AeExposureWriteFailed_SIZE(1);
    ASSERT_EQ(this->component.m_dropped, 0u);
    this->camera.clearAnswers();
    this->checkBuffers();
}

void CameraManagerTester::AeParameterLoad() {
    {
        // Each of the four alone is out of range against the default of the other; as a set they are in range
        CameraManagerTester other;
        other.paramSet_AE_EXPOSURE_MIN(200000.0, Fw::ParamValid::VALID);
        other.paramSet_AE_EXPOSURE_MAX(300000.0, Fw::ParamValid::VALID);
        other.paramSet_AE_TARGET(10.0f, Fw::ParamValid::VALID);
        other.paramSet_AE_BLACK(5.0f, Fw::ParamValid::VALID);
        other.component.loadParameters();
        ASSERT_EQ(other.eventHistory_SlotParameterIgnored->size(), 0u);
        ASSERT_DOUBLE_EQ(other.component.m_slotPrm.exposureMinUs, 200000.0);
        ASSERT_DOUBLE_EQ(other.component.m_slotPrm.exposureMaxUs, 300000.0);
        ASSERT_FLOAT_EQ(other.component.m_slotPrm.target, 10.0f);
        ASSERT_FLOAT_EQ(other.component.m_slotPrm.black, 5.0f);
        ASSERT_DOUBLE_EQ(other.tlmHistory_AeExposureMin->at(other.tlmHistory_AeExposureMin->size() - 1).arg, 200000.0);
        ASSERT_FLOAT_EQ(other.tlmHistory_AeTarget->at(other.tlmHistory_AeTarget->size() - 1).arg, 10.0f);
        // And they act
        other.softwareAe(true);
        other.startCapture(1);
        (void)other.storeFlat(11, 250000);
        ASSERT_FALSE(other.lastInfo().get_aeLimited());
        ASSERT_NEAR(static_cast<F64>(other.exposureWrites().back()), 208333.333333 /* 250000 x 5 / 6 */, 0.51);
    }
    {
        // Pairs out of range together: the defaults stay, one event for each value
        CameraManagerTester other;
        other.paramSet_AE_EXPOSURE_MIN(500.0, Fw::ParamValid::VALID);
        other.paramSet_AE_EXPOSURE_MAX(100.0, Fw::ParamValid::VALID);
        other.paramSet_AE_TARGET(10.0f, Fw::ParamValid::VALID);
        other.paramSet_AE_BLACK(50.0f, Fw::ParamValid::VALID);
        other.component.loadParameters();
        ASSERT_EQ(other.eventHistory_SlotParameterIgnored->size(), 4u);
        bool seen[4] = {false, false, false, false};
        for (U32 i = 0; i < 4; i++) {
            const SlotParameter::T parameter = other.eventHistory_SlotParameterIgnored->at(i).parameter.e;
            seen[0] = seen[0] || (parameter == SlotParameter::AE_EXPOSURE_MIN);
            seen[1] = seen[1] || (parameter == SlotParameter::AE_EXPOSURE_MAX);
            seen[2] = seen[2] || (parameter == SlotParameter::AE_TARGET);
            seen[3] = seen[3] || (parameter == SlotParameter::AE_BLACK);
        }
        ASSERT_TRUE(seen[0] && seen[1] && seen[2] && seen[3]);
        ASSERT_DOUBLE_EQ(other.component.m_slotPrm.exposureMinUs, 0.0);
        ASSERT_DOUBLE_EQ(other.component.m_slotPrm.exposureMaxUs, 100000.0);
        ASSERT_FLOAT_EQ(other.component.m_slotPrm.target, 3693.5f);
        ASSERT_FLOAT_EQ(other.component.m_slotPrm.black, 20.0f);
        // A tick does not raise them again
        other.tick();
        ASSERT_EQ(other.eventHistory_SlotParameterIgnored->size(), 4u);
    }
    {
        // Each single-value parameter out of range at startup: its default stays, with an event
        CameraManagerTester other;
        other.paramSet_AE_FRACTION(0.0f, Fw::ParamValid::VALID);
        other.paramSet_AE_BAND(2.0f, Fw::ParamValid::VALID);
        other.paramSet_AE_DESATURATION(1.0f, Fw::ParamValid::VALID);
        other.paramSet_AE_STEP(4, Fw::ParamValid::VALID);
        other.paramSet_AE_CLIP(5000, Fw::ParamValid::VALID);
        other.component.loadParameters();
        ASSERT_EQ(other.eventHistory_SlotParameterIgnored->size(), 5u);
        ASSERT_FLOAT_EQ(other.component.m_slotPrm.fraction, 0.01f);
        ASSERT_FLOAT_EQ(other.component.m_slotPrm.band, 0.05f);
        ASSERT_FLOAT_EQ(other.component.m_slotPrm.desaturation, 10.0f);
        ASSERT_EQ(other.component.m_slotPrm.step, 1u);
        ASSERT_EQ(other.component.m_slotPrm.clip, 4095u);
    }
    {
        // In range: all taken
        CameraManagerTester other;
        other.paramSet_AE_FRACTION(0.5f, Fw::ParamValid::VALID);
        other.paramSet_AE_BAND(0.1f, Fw::ParamValid::VALID);
        other.paramSet_AE_DESATURATION(2.0f, Fw::ParamValid::VALID);
        other.paramSet_AE_STEP(5, Fw::ParamValid::VALID);
        other.paramSet_AE_CLIP(4000, Fw::ParamValid::VALID);
        other.paramSet_AE_WINDOW(AeWindow(1, 2, 3, 4), Fw::ParamValid::VALID);
        other.paramSet_AE_HOLD(Fw::On::ON, Fw::ParamValid::VALID);
        other.component.loadParameters();
        ASSERT_EQ(other.eventHistory_SlotParameterIgnored->size(), 0u);
        ASSERT_FLOAT_EQ(other.component.m_slotPrm.fraction, 0.5f);
        ASSERT_FLOAT_EQ(other.component.m_slotPrm.band, 0.1f);
        ASSERT_FLOAT_EQ(other.component.m_slotPrm.desaturation, 2.0f);
        ASSERT_EQ(other.component.m_slotPrm.step, 5u);
        ASSERT_EQ(other.component.m_slotPrm.clip, 4000u);
        ASSERT_EQ(other.component.m_slotPrm.window, AeWindow(1, 2, 3, 4));
        ASSERT_EQ(other.component.m_slotPrm.hold, Fw::On::ON);
    }
}

void CameraManagerTester::ParameterCheckThread() {
    this->softwareAe(true);
    this->startCapture(1);
    (void)this->storeFlat(3700, 1000);
    // Set from another thread: nothing changes until a handler of the component thread runs
    std::thread sender([this]() { SET_PRM(AE_TARGET, 2000.0f); });
    sender.join();
    ASSERT_FLOAT_EQ(this->component.m_slotPrm.target, 3693.5f);
    ASSERT_FLOAT_EQ(LAST_TLM(AeTarget), 3693.5f);
    ASSERT_EQ(this->storeFlat(2000, 1000).get_aeAction(), AeAction::IN_BAND);
    ASSERT_FLOAT_EQ(this->component.m_slotPrm.target, 2000.0f);
    ASSERT_FLOAT_EQ(LAST_TLM(AeTarget), 2000.0f);
    // With the queue full the command still sets the value (it is not queued); the next handler takes it
    this->fillQueue();
    std::thread second([this]() { SET_PRM(AE_TARGET, 1000.0f); });
    second.join();
    ASSERT_FLOAT_EQ(this->component.m_slotPrm.target, 2000.0f);
    this->invoke_to_schedIn(0, 0);  // dropped: the queue is full
    this->dispatchAll();
    // Pings read no parameter
    ASSERT_FLOAT_EQ(this->component.m_slotPrm.target, 2000.0f);
    this->tick();
    ASSERT_FLOAT_EQ(this->component.m_slotPrm.target, 1000.0f);
    this->requestStop();
    // A window followed at once by a start request, no tick between: the window of that sequence
    SET_PRM(AE_WINDOW, AeWindow(2, 2, 2, 2));
    this->startCapture(2);
    ASSERT_EQ(LAST_TLM(AeWindowInUse), AeWindow(2, 2, 2, 2));
    FrameSpec frame;
    frame.blockId = 50;
    frame.image = pack12(WIDTH, HEIGHT,
                         [](U32 x, U32 y) { return static_cast<U16>(((x == 3) && (y == 3)) ? 3333 : 4000 * (x < 2)); });
    SET_PRM(AE_FRACTION, 1.0e-9f);
    this->tick();
    this->storeFrame(frame);
    ASSERT_EQ(this->lastInfo().get_measuredValue(), 3333u);
}

void CameraManagerTester::AeConvergence() {
    // Scene: sample = black + k x exposure, limited to 4095; the camera applies a write two images later
    const F64 black = 20.0;
    const F64 right = 5000.0;  // exposure that gives the target
    const F64 k = (3693.5 - black) / right;
    const F64 starts[] = {right * 8.0, right / 8.0};
    U32 sequence = 1;
    for (const F64 start : starts) {
        CameraManagerTester other;
        other.paramSet_FRAME_RATE_ENABLE(false, Fw::ParamValid::VALID);
        other.paramSet_EXPOSURE_TIME(start, Fw::ParamValid::VALID);
        other.softwareAe(true);
        other.startCapture(sequence++);
        const U32 exposureAddress = other.address("ExposureTime");
        // Exposure the camera holds when each image is taken: the register two images ago
        std::vector<U32> held = {other.camera.getRegister(exposureAddress), other.camera.getRegister(exposureAddress)};
        ASSERT_EQ(held[0], static_cast<U32>(start));
        std::vector<U32> everWritten;
        for (U32 image = 0; image < 30; image++) {
            const U32 exposure = held[image];
            const F64 level = black + (k * static_cast<F64>(exposure));
            const U16 value = static_cast<U16>((level > 4095.0) ? 4095.0 : std::floor(level + 0.5));
            const ImageInfo info = other.storeFlat(value, exposure);
            held.push_back(other.camera.getRegister(exposureAddress));
            ASSERT_EQ(info.get_measuredValue(), value);
            const bool inBand = std::fabs(static_cast<F64>(value) - 3693.5) <= 184.675;
            if (image >= 9) {
                ASSERT_TRUE(inBand) << "image " << image << " value " << value;
                ASSERT_EQ(info.get_aeAction(), AeAction::IN_BAND);
            }
            // No image that carries a written exposure is past the target by more than the band
            const bool carriesWritten =
                std::find(everWritten.begin(), everWritten.end(), exposure) != everWritten.end();
            if (carriesWritten) {
                ASSERT_LE(static_cast<F64>(value), 3878.175) << "image " << image;
            }
            everWritten = other.exposureWrites();
        }
        ASSERT_LE(other.exposureWrites().size(), 2u);
        ASSERT_GE(other.exposureWrites().size(), 1u);
        ASSERT_NEAR(static_cast<F64>(other.exposureWrites().back()), right, right * 0.05);
    }
}

void CameraManagerTester::AeTelemetry() {
    for (U32 pass = 0; pass < 2; pass++) {
        const bool on = pass == 1;
        if (on) {
            this->requestStop();
            this->softwareAe(true);
        }
        this->startCapture(pass + 1);
        const FwSizeType readBacks = this->tlmHistory_ExposureTime->size();
        ASSERT_GT(readBacks, 0u);
        const F64 readBack = LAST_TLM(ExposureTime);
        const U16 values[] = {4095, 3700, 100, 4095, 3600};
        const U32 exposures[] = {8000, 5000, 100000, 20, 7000};
        for (U32 i = 0; i < 5; i++) {
            const ImageInfo info = this->storeFlat(values[i], exposures[i]);
            ASSERT_EQ(LAST_TLM(AeLastAction), info.get_aeAction());
            ASSERT_EQ(LAST_TLM(AeLimited), info.get_aeLimited());
            ASSERT_DOUBLE_EQ(LAST_TLM(AeImageExposure), static_cast<F64>(exposures[i]));
            ASSERT_DOUBLE_EQ(info.get_exposureTime(), static_cast<F64>(exposures[i]));
            if (on) {
                ASSERT_EQ(LAST_TLM(AeMeasuredValue), info.get_measuredValue());
                ASSERT_EQ(info.get_measuredValue(), values[i]);
                const std::vector<U32> writes = this->exposureWrites();
                ASSERT_DOUBLE_EQ(LAST_TLM(AeExposureWritten), writes.empty() ? 0.0 : static_cast<F64>(writes.back()));
            } else {
                ASSERT_EQ(info.get_aeAction(), AeAction::OFF);
                ASSERT_EQ(this->exposureWrites().size(), 0u);
            }
        }
        if (on) {
            // DESATURATE, IN_BAND, ADJUST at the limit, DESATURATE at the limit, IN_BAND
            ASSERT_EQ(this->exposureWrites().size(), 2u);
            ASSERT_EQ(this->exposureWrites()[0], 800u);
            ASSERT_EQ(this->exposureWrites()[1], 16u);
        }
        // The read-back channel keeps its capture start value
        ASSERT_EQ(this->tlmHistory_ExposureTime->size(), readBacks);
        ASSERT_DOUBLE_EQ(LAST_TLM(ExposureTime), readBack);
    }
}

}  // namespace Blackfly
