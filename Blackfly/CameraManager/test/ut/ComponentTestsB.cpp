// ======================================================================
// \title  ComponentTestsB.cpp
// \brief  CameraManager tests: parameters, read-back and image products
// ======================================================================
#include <cstring>

#include <chrono>
#include <thread>
#include "CameraManagerTester.hpp"
#include "Fw/Dp/DpContainer.hpp"

namespace Blackfly {

namespace {

//! Parameter row of a feature name
const RegisterTable::Feature& row(const char* name) {
    const RegisterTable::Feature* found = nullptr;
    for (U32 i = 0; i < RegisterTable::PARAMETER_COUNT; i++) {
        if (std::strcmp(RegisterTable::PARAMETERS[i].name, name) == 0) {
            found = &RegisterTable::PARAMETERS[i];
        }
    }
    FW_ASSERT(found != nullptr);
    return *found;
}

}  // namespace

void CameraManagerTester::ParametersWritten() {
    this->paramSet_WIDTH(32, Fw::ParamValid::VALID);
    this->paramSet_REVERSE_X(true, Fw::ParamValid::VALID);
    this->paramSet_TRIGGER_MODE(TriggerMode::On, Fw::ParamValid::VALID);
    this->paramSet_EXPOSURE_TIME(2500.0, Fw::ParamValid::VALID);
    this->component.loadParameters();
    this->setGeometry(32, HEIGHT);
    this->startCapture(1);
    // The defaults (those of the Linear raw set-up table and four more) and the three set here
    const char* const written[] = {"AdcBitDepth",
                                   "PixelFormat",
                                   "GammaEnable",
                                   "BalanceWhiteAuto",
                                   "BalanceRatio[Red]",
                                   "BalanceRatio[Blue]",
                                   "IspEnable",
                                   "SharpeningEnable",
                                   "ColorTransformationEnable",
                                   "SaturationEnable",
                                   "BlackLevel",
                                   "ExposureAuto",
                                   "GainAuto",
                                   "Gain",
                                   "TestPattern",
                                   "DeviceLinkThroughputLimit",
                                   "ExposureTime",
                                   "AcquisitionFrameRateEnable",
                                   "AcquisitionFrameRate",
                                   "Width",
                                   "ReverseX",
                                   "TriggerMode"};
    // A width or height also zeroes the offsets
    ASSERT_EQ(this->camera.writeCount(row("OffsetX").address), 1u);
    ASSERT_EQ(this->camera.writeCount(row("OffsetY").address), 1u);
    ASSERT_EQ(this->camera.getRegister(row("OffsetX").address), 0u);
    U32 expectedWritten = 0;
    for (U32 i = 0; i < RegisterTable::PARAMETER_COUNT; i++) {
        const RegisterTable::Feature& feature = RegisterTable::PARAMETERS[i];
        bool expected = false;
        for (const char* name : written) {
            expected = expected || (std::strcmp(name, feature.name) == 0);
        }
        expectedWritten += expected ? 1 : 0;
        if ((std::strcmp(feature.name, "OffsetX") != 0) && (std::strcmp(feature.name, "OffsetY") != 0)) {
            ASSERT_EQ(this->camera.writeCount(feature.address), expected ? 1u : 0u) << feature.name;
        }
    }
    ASSERT_EQ(expectedWritten, 22u);
    ASSERT_EQ(this->camera.getRegister(row("DeviceLinkThroughputLimit").address), 500000000u);
    ASSERT_EQ(this->camera.getRegister(row("PixelFormat").address), BAYER_RG12P);
    ASSERT_EQ(this->camera.getRegister(row("Width").address), 32u);
    ASSERT_EQ(this->camera.getRegister(row("ReverseX").address), 1u);
    ASSERT_EQ(this->camera.getRegister(row("TriggerMode").address), 1u);
    ASSERT_EQ(this->camera.getRegister(row("AcquisitionFrameRateEnable").address), 1u);
    ASSERT_EQ(this->camera.getRegister(row("ExposureAuto").address), 0u);
    // Frame rate 1 Hz with a scale register of 1000000: the register holds the period
    ASSERT_EQ(this->camera.getRegister(row("AcquisitionFrameRate").address), 1000000u);
    U32 raw = 0;
    ASSERT_TRUE(RegisterTable::toRaw(row("ExposureTime"), 2500.0,
                                     this->camera.getRegister(row("ExposureTime").auxAddress), raw));
    ASSERT_EQ(this->camera.getRegister(row("ExposureTime").address), raw);
}

void CameraManagerTester::GeometryOrder() {
    this->paramSet_WIDTH(32, Fw::ParamValid::VALID);
    this->paramSet_HEIGHT(24, Fw::ParamValid::VALID);
    this->paramSet_OFFSET_X(8, Fw::ParamValid::VALID);
    this->paramSet_OFFSET_Y(4, Fw::ParamValid::VALID);
    this->component.loadParameters();
    this->setGeometry(32, 24);
    this->startCapture(1);
    const std::vector<ScriptedTransport::Write> writes = this->camera.writes();
    const U32 offsetX = this->address("OffsetX");
    const U32 offsetY = this->address("OffsetY");
    const I32 width = this->camera.firstWriteIndex(this->address("Width"));
    const I32 height = this->camera.firstWriteIndex(this->address("Height"));
    const I32 zeroX = this->camera.firstWriteIndex(offsetX);
    const I32 zeroY = this->camera.firstWriteIndex(offsetY);
    ASSERT_GE(zeroX, 0);
    ASSERT_GE(zeroY, 0);
    ASSERT_EQ(writes[zeroX].value, 0u);
    ASSERT_EQ(writes[zeroY].value, 0u);
    ASSERT_LT(zeroX, width);
    ASSERT_LT(zeroY, width);
    ASSERT_LT(width, height);
    // The offsets are zeroed once and then written with their values
    ASSERT_EQ(this->camera.writeCount(offsetX), 2u);
    ASSERT_EQ(this->camera.writeCount(offsetY), 2u);
    ASSERT_EQ(this->camera.getRegister(offsetX), 8u);
    ASSERT_EQ(this->camera.getRegister(offsetY), 4u);
    ASSERT_EQ(this->camera.getRegister(this->address("Width")), 32u);
    ASSERT_EQ(this->camera.getRegister(this->address("Height")), 24u);
}

void CameraManagerTester::ParameterDuringCapture() {
    this->startCapture(1);
    const U32 writes = this->camera.controlWrites;
    const U32 blackBefore = this->camera.getRegister(row("BlackLevel").address);
    this->camera.clearWrites();
    this->paramSet_BLACK_LEVEL(2.0, Fw::ParamValid::VALID);
    this->paramSend_BLACK_LEVEL(TEST_INSTANCE_ID, 11);
    this->dispatchAll();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CameraManager::OPCODE_BLACK_LEVEL_SET, 11, Fw::CmdResponse::OK);
    this->tick();
    ASSERT_EQ(this->camera.controlWrites, writes);
    ASSERT_EQ(this->camera.writeCount(row("BlackLevel").address), 0u);
    this->requestStop();
    this->camera.clearWrites();
    ASSERT_EQ(this->camera.getRegister(row("BlackLevel").address), blackBefore);
    this->startCapture(2);
    ASSERT_EQ(this->camera.writeCount(row("BlackLevel").address), 1u);
    U32 raw = 0;
    ASSERT_TRUE(
        RegisterTable::toRaw(row("BlackLevel"), 2.0, this->camera.getRegister(row("BlackLevel").auxAddress), raw));
    ASSERT_EQ(this->camera.getRegister(row("BlackLevel").address), raw);
    ASSERT_NE(raw, blackBefore);
}

void CameraManagerTester::ReadBackChannels() {
    this->camera.setRegister(row("ReverseY").address, 1);
    this->camera.setRegister(row("BinningHorizontal").address, 2);
    this->camera.setRegister(row("TriggerSource").address,
                             RegisterTable::ENTRIES[row("TriggerSource").entryOffset + 1].value);
    this->startCapture(1);
    ASSERT_TLM_DeviceLinkThroughputLimit(0, 500000000u);
    ASSERT_TLM_PixelFormat(0, PixelFormat::BayerRG12p);
    ASSERT_TLM_Width(0, WIDTH);
    ASSERT_TLM_Height(0, HEIGHT);
    ASSERT_TLM_ReverseY(0, true);
    ASSERT_TLM_BinningHorizontal(0, 2);
    ASSERT_TLM_TriggerSource(0, static_cast<TriggerSource::T>(1));
    ASSERT_TLM_AcquisitionFrameRate(0, 1.0);
    ASSERT_TLM_AcquisitionFrameRateEnable(0, true);
    ASSERT_TLM_ExposureAuto(0, AutoMode::Off);
    ASSERT_TLM_GainAuto(0, AutoMode::Off);
    ASSERT_TLM_ExposureTime(0, 1000.0);
    ASSERT_TLM_Gain(0, 0.0);
    ASSERT_TLM_ResultingFrameRate(0, 2.0);
    ASSERT_TLM_PayloadSize(0, PAYLOAD);
    this->requestStop();
    // Every row: a register value of its own is read back on the row's own channel, once
    for (U32 i = 0; i < RegisterTable::PARAMETER_COUNT; i++) {
        const RegisterTable::Feature& feature = RegisterTable::PARAMETERS[i];
        F64 unused = 0.0;
        if (this->component.parameterValue(i, unused)) {
            continue;  // written by the start: the register holds the parameter
        }
        switch (feature.type) {
            case RegisterTable::FeatureType::ENUMERATION:
                this->camera.setRegister(feature.address,
                                         RegisterTable::ENTRIES[feature.entryOffset + (i % feature.entryCount)].value);
                break;
            case RegisterTable::FeatureType::BOOLEAN:
                this->camera.setRegister(feature.address, i % 2);
                break;
            default:
                this->camera.setRegister(feature.address, 16 + (4 * i));
                break;
        }
    }
    this->camera.setRegister(this->address("Width"), WIDTH);
    this->camera.setRegister(this->address("Height"), HEIGHT);
    // A channel is sent when its value changes: the last sample of each is the value of this start
    this->startCapture(2);
    U32 converted = 0;
    U32 changed = 0;
    for (U32 i = 0; i < RegisterTable::PARAMETER_COUNT; i++) {
        const RegisterTable::Feature& feature = RegisterTable::PARAMETERS[i];
        // The value expected is worked out here from the register the camera stand-in holds
        const U32 raw = this->camera.getRegister(feature.address);
        F64 expected = 0.0;
        bool known = true;
        if (feature.type == RegisterTable::FeatureType::ENUMERATION) {
            known = false;
            for (U32 entry = 0; entry < feature.entryCount; entry++) {
                if (RegisterTable::ENTRIES[feature.entryOffset + entry].value == raw) {
                    expected = static_cast<F64>(entry);
                    known = true;
                }
            }
        } else if (feature.type == RegisterTable::FeatureType::BOOLEAN) {
            expected = (raw != 0) ? 1.0 : 0.0;
        } else {
            const U32 aux = RegisterTable::needsAux(feature) ? this->camera.getRegister(feature.auxAddress) : 0;
            known = RegisterTable::fromRaw(feature, raw, aux, expected);
        }
        ASSERT_TRUE(known) << feature.name;
        F64 last = 0.0;
        const FwSizeType samples = this->readBackSamples(i, last);
        ASSERT_GE(samples, 1u) << feature.name;
        ASSERT_LE(samples, 2u) << feature.name;
        ASSERT_DOUBLE_EQ(last, expected) << feature.name;
        converted++;
        changed += (samples == 2) ? 1 : 0;
    }
    ASSERT_EQ(converted, 72u);
    // Most rows changed between the two starts, so a channel fed from another row's register would show
    ASSERT_GT(changed, 40u);
}

void CameraManagerTester::ReadBackUnavailable() {
    const RegisterTable::Feature& feature = row("Gamma");
    this->camera.setRegister(feature.flagsAddress, 0x80000000u);  // implemented, not available
    this->startCapture(1);
    ASSERT_TLM_Gamma_SIZE(0);
    ASSERT_TLM_GammaEnable_SIZE(1);
    bool read = false;
    for (U32 i = 0; i < this->component.m_control.traceCount(); i++) {
        read = read || (this->component.m_control.traceEntry(i).address == feature.address);
    }
    ASSERT_FALSE(read);
}

void CameraManagerTester::ReadBackUnknownValue() {
    this->camera.setRegister(row("TriggerSource").address, 0x7777);
    this->startCapture(1);
    ASSERT_EVENTS_ReadBackUnknown_SIZE(1);
    ASSERT_EVENTS_ReadBackUnknown(0, "TriggerSource", 0x7777);
    ASSERT_TLM_TriggerSource_SIZE(0);
}

void CameraManagerTester::ParameterRefused() {
    const U16 statuses[] = {0x8001, 0x8002, 0x8003, 0x8004, 0x8005, 0x8006, 0x8007, 0x8FFF};
    const U32 address = row("ExposureTime").address;
    U32 index = 0;
    for (const U16 status : statuses) {
        ScriptedTransport::Answer refused;
        refused.gencpStatus = status;
        this->camera.answer(address, refused);
        this->requestStart(index + 1);
        this->expectFaulted();
        ASSERT_EVENTS_ParameterRefused_SIZE(index + 1);
        ASSERT_EVENTS_ParameterRefused(index, "ExposureTime", ControlStatus::REFUSED, status);
        index++;
    }
    ScriptedTransport::Answer silent;
    silent.silent = true;
    this->camera.answer(address, silent);
    this->requestStart(100);
    this->expectFaulted();
    ASSERT_EVENTS_ParameterRefused(index, "ExposureTime", ControlStatus::TIMEOUT, 0);
    // A value with no register value is refused without an exchange
    this->camera.clearAnswers();
    this->camera.clearWrites();
    this->paramSet_FRAME_RATE(0.0, Fw::ParamValid::VALID);
    this->component.loadParameters();
    this->requestStart(101);
    this->expectFaulted();
    ASSERT_EVENTS_ParameterRefused(index + 1, "AcquisitionFrameRate", ControlStatus::REFUSED, 0);
    ASSERT_EQ(this->camera.writeCount(row("AcquisitionFrameRate").address), 0u);
    ASSERT_EQ(this->camera.writeCount(this->address("AcquisitionStart")), 0u);
}

void CameraManagerTester::ParameterLocked() {
    this->camera.setRegister(row("ExposureTime").flagsAddress, 0xD0000000u);  // locked
    this->camera.setRegister(row("Gain").flagsAddress, 0x80000000u);          // not available
    this->startCapture(1);
    ASSERT_EVENTS_ParameterLocked_SIZE(2);
    // Gain is a row of the Linear raw set-up table: it comes before the other parameters
    ASSERT_EVENTS_ParameterLocked(0, "Gain");
    ASSERT_EVENTS_ParameterLocked(1, "ExposureTime");
    ASSERT_EQ(this->camera.writeCount(row("ExposureTime").address), 0u);
    ASSERT_EQ(this->camera.writeCount(row("Gain").address), 0u);
    ASSERT_TLM_ParametersLocked(this->tlmHistory_ParametersLocked->size() - 1, 2);
}

void CameraManagerTester::ImageTimeout() {
    this->paramSet_IMAGE_TIMEOUT(2500, Fw::ParamValid::VALID);  // three ticks of 1000 ms
    this->component.loadParameters();
    this->startCapture(1);
    this->tick(2);
    ASSERT_EQ(this->state(), SlotState::CAPTURING);
    // A frame restarts the count
    this->storeFrame(FrameSpec());
    // Three ticks cover the timeout; the fault is raised by the tick after them
    this->tick(3);
    ASSERT_EQ(this->state(), SlotState::CAPTURING);
    ASSERT_EVENTS_ImageTimeout_SIZE(0);
    this->tick();
    this->expectFaulted();
    ASSERT_EVENTS_ImageTimeout_SIZE(1);
    ASSERT_EVENTS_ImageTimeout(0, 2500, 1);
    ASSERT_TRUE(this->waitReaderParked());
    this->checkBuffers();
}

void CameraManagerTester::DisconnectDuringCapture() {
    this->startCapture(1);
    this->storeFrame(FrameSpec());
    this->camera.queueStreamStatus(TransportStatus::DISCONNECTED);
    ASSERT_TRUE(this->pump([this]() { return this->state() == SlotState::FAULTED; }));
    this->expectFaulted();
    ASSERT_EVENTS_CameraDisconnected_SIZE(1);
    ASSERT_EVENTS_CameraDisconnected(0, Backend::USB3);
    ASSERT_EVENTS_StreamFailed_SIZE(0);
    ASSERT_TRUE(this->waitReaderParked());
    this->checkBuffers();
}

void CameraManagerTester::FaultedUntilStart() {
    U32 sequence = 1;
    const std::function<void()> faults[] = {
        [this]() {  // open failure
            this->camera.openStatus = TransportStatus::ERROR;
            this->requestStart(100);
            this->camera.openStatus = TransportStatus::OK;
        },
        [this]() {  // control failure
            ScriptedTransport::Answer silent;
            silent.silent = true;
            this->camera.answer(SIRM + 0x10, silent);
            this->requestStart(101);
            this->camera.clearAnswers();
        },
        [this]() {  // image timeout
            this->startCapture(102);
            this->tick(6);
        },
        [this]() {  // disconnect
            this->startCapture(103);
            this->camera.queueStreamStatus(TransportStatus::DISCONNECTED);
            ASSERT_TRUE(this->pump([this]() { return this->state() == SlotState::FAULTED; }));
        },
        [this]() {  // stream error
            this->startCapture(104);
            this->camera.queueStreamStatus(TransportStatus::ERROR);
            ASSERT_TRUE(this->pump([this]() { return this->state() == SlotState::FAULTED; }));
        },
    };
    for (const std::function<void()>& fault : faults) {
        fault();
        this->expectFaulted();
        ASSERT_TRUE(this->waitReaderParked());
        // Ticks, a stop and time leave the slot faulted
        this->tick(3);
        this->requestStop();
        ASSERT_EQ(this->state(), SlotState::FAULTED);
        this->startCapture(sequence);
        this->storeFrame(FrameSpec());
        this->requestStop();
        ASSERT_EQ(this->state(), SlotState::IDLE);
        sequence++;
    }
    this->checkBuffers();
}

void CameraManagerTester::ImageProduct() {
    this->startCapture(1);
    for (U32 i = 0; i < 3; i++) {
        FrameSpec frame;
        frame.blockId = i;
        frame.fill = static_cast<U8>(17 + (i * 60));
        this->storeFrame(frame);
        ASSERT_EQ(this->productSendHistory->size(), i + 1);
        const Fw::Buffer& product = this->productSendHistory->at(i).buffer;
        // The image part of the payload: the chunk data are not stored
        const std::vector<U8> expected = this->imageOf(frame);
        ASSERT_EQ(expected.size(), IMAGE);
        ASSERT_EQ(0, std::memcmp(this->pixelsOf(product), expected.data(), expected.size()));
        // Container: header, Info record, Pixels record, hash
        ASSERT_EQ(product.getSize(),
                  Fw::DpContainer::getPacketSizeForDataSize(CameraManager::SIZE_OF_Info_RECORD +
                                                            CameraManager::SIZE_OF_Pixels_RECORD(IMAGE)));
        ASSERT_EQ(this->productSendHistory->at(i).id, CameraManager::ContainerId::Image);
        // The container read record by record: Info, then Pixels with its size, and nothing after
        Fw::DpContainer container;
        container.setBuffer(product);
        ASSERT_EQ(container.deserializeHeader(), Fw::FW_SERIALIZE_OK);
        // Priority 10 (SDD Data Products)
        ASSERT_EQ(container.getPriority(), 10u);
        const FwSizeType dataSize = container.getDataSize();
        ASSERT_EQ(dataSize, CameraManager::SIZE_OF_Info_RECORD + CameraManager::SIZE_OF_Pixels_RECORD(IMAGE));
        Fw::ExternalSerializeBuffer records(&product.getData()[Fw::DpContainer::DATA_OFFSET], dataSize);
        records.setBuffLen(dataSize);
        FwDpIdType recordId = 0;
        ASSERT_EQ(records.deserializeTo(recordId), Fw::FW_SERIALIZE_OK);
        ASSERT_EQ(recordId, this->component.getIdBase() + CameraManager::RecordId::Info);
        ImageInfo info;
        ASSERT_EQ(records.deserializeTo(info), Fw::FW_SERIALIZE_OK);
        ASSERT_EQ(info.get_imageIndex(), i);
        ASSERT_EQ(records.deserializeTo(recordId), Fw::FW_SERIALIZE_OK);
        ASSERT_EQ(recordId, this->component.getIdBase() + CameraManager::RecordId::Pixels);
        FwSizeStoreType pixelCount = 0;
        ASSERT_EQ(records.deserializeTo(pixelCount), Fw::FW_SERIALIZE_OK);
        ASSERT_EQ(pixelCount, IMAGE);
        ASSERT_EQ(records.getDeserializeSizeLeft(), static_cast<FwSizeType>(IMAGE));
    }
    ASSERT_TLM_ImagesStored(this->tlmHistory_ImagesStored->size() - 1, 3);
    this->requestStop();
    ASSERT_EVENTS_CaptureStopped(0, 1, 3, 0, 0);
    this->checkBuffers();
}

void CameraManagerTester::ImageMetadata() {
    this->startCapture(77);
    FrameSpec frame;
    frame.blockId = 0x100000005ull;
    frame.timestamp = 0x0000065526C27100ull;
    frame.offsetX = 12;
    frame.offsetY = 20;
    this->storeFrame(frame);
    const ImageInfo info = this->infoOf(this->productSendHistory->at(0).buffer);
    ASSERT_EQ(info.get_slot(), SLOT);
    ASSERT_EQ(info.get_sequence(), 77u);
    ASSERT_EQ(info.get_imageIndex(), 0u);
    ASSERT_EQ(info.get_width(), WIDTH);
    ASSERT_EQ(info.get_height(), HEIGHT);
    ASSERT_EQ(info.get_offsetX(), 12u);
    ASSERT_EQ(info.get_offsetY(), 20u);
    ASSERT_EQ(info.get_pixelFormat(), PixelFormat::BayerRG12p);
    ASSERT_EQ(info.get_pixelFormatCode(), BAYER_RG12P);
    ASSERT_DOUBLE_EQ(info.get_exposureTime(), static_cast<F64>(EXPOSURE_US));
    ASSERT_EQ(info.get_aeAction(), AeAction::OFF);
    ASSERT_FALSE(info.get_aeLimited());
    ASSERT_EQ(info.get_measuredValue(), 0u);
    ASSERT_EQ(info.get_blockId(), 0x100000005ull);
    ASSERT_EQ(info.get_cameraTimestamp(), 0x0000065526C27100ull);
    ASSERT_EQ(info.get_captureTime().get_seconds(), 1000u);
    ASSERT_EQ(info.get_captureTime().get_useconds(), 500u);
}

void CameraManagerTester::CaptureTime() {
    this->startCapture(1);
    ASSERT_TRUE(this->pump([this]() { return this->component.m_reader.armed; }));
    FrameSpec frame;
    // Leader and payload at one time, the trailer at a later one
    this->camera.queueStream(leaderOf(frame));
    this->queuePayload(frame);
    ASSERT_TRUE(this->pump([this]() { return this->camera.streamQueued() == 0; }));
    const Fw::Time atTrailer(TimeBase::TB_WORKSTATION_TIME, 0, 2222, 333);
    this->setTestTime(atTrailer);
    this->camera.queueStream(trailerOf(frame));
    // The reader takes the trailer and sends its message; nothing is dispatched until the time has moved on,
    // so a time taken when the product is built would be the later one
    bool arrived = false;
    for (U32 i = 0; (i < 5000) && (not arrived); i++) {
        arrived = this->component.m_queue.getMessagesAvailable() > 0;
        if (not arrived) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
    ASSERT_TRUE(arrived);
    ASSERT_EQ(this->productSendHistory->size(), 0u);
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 0, 3000, 0));
    ASSERT_TRUE(this->pump([this]() { return this->productSendHistory->size() == 1; }));
    const Fw::Buffer& product = this->productSendHistory->at(0).buffer;
    const ImageInfo info = this->infoOf(product);
    ASSERT_EQ(info.get_captureTime().get_seconds(), 2222u);
    ASSERT_EQ(info.get_captureTime().get_useconds(), 333u);
    Fw::DpContainer container;
    container.setBuffer(product);
    ASSERT_EQ(container.deserializeHeader(), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(container.getTimeTag(), atTrailer);
    ASSERT_EQ(this->fromPortHistory_imageStoredOut->at(0).captureTime, atTrailer);
}

void CameraManagerTester::ImageIndex() {
    this->startCapture(1);
    FrameSpec frame;
    this->storeFrame(frame);
    // A discard
    frame.blockId = 1;
    frame.width = WIDTH + 1;
    this->discardFrame(frame);
    frame.width = WIDTH;
    frame.blockId = 2;
    this->storeFrame(frame);
    // A drop: no buffer is given for this frame
    this->autoBuffer = false;
    frame.blockId = 3;
    this->storeFrame(frame);
    ASSERT_FALSE(this->component.m_haveBuffer);
    frame.blockId = 4;
    this->queueFrame(frame);
    ASSERT_TRUE(this->pump([this]() { return this->component.m_dropped == 1; }));
    this->autoBuffer = true;
    this->giveBuffer();
    frame.blockId = 5;
    this->storeFrame(frame);
    ASSERT_EQ(this->productSendHistory->size(), 4u);
    for (U32 i = 0; i < 4; i++) {
        ASSERT_EQ(this->infoOf(this->productSendHistory->at(i).buffer).get_imageIndex(), i);
        ASSERT_EQ(this->fromPortHistory_imageStoredOut->at(i).index, i);
    }
    // A new sequence starts at zero
    this->requestStop();
    this->startCapture(2);
    frame.blockId = 0;
    this->storeFrame(frame);
    const ImageInfo info = this->infoOf(this->productSendHistory->at(4).buffer);
    ASSERT_EQ(info.get_imageIndex(), 0u);
    ASSERT_EQ(info.get_sequence(), 2u);
}

void CameraManagerTester::DiscardWrongSize() {
    this->startCapture(1);
    struct Case {
        DiscardReason::T reason;
        U32 got;
        U32 expected;
        std::function<void(FrameSpec&)> change;
    };
    const Case cases[] = {
        {DiscardReason::LEADER_SIZE, WIDTH + 2, WIDTH, [](FrameSpec& f) { f.width = WIDTH + 2; }},
        {DiscardReason::LEADER_SIZE, HEIGHT - 1, HEIGHT, [](FrameSpec& f) { f.height = HEIGHT - 1; }},
        {DiscardReason::LEADER_SIZE, 0x01080001u, BAYER_RG12P, [](FrameSpec& f) { f.pixelFormat = 0x01080001u; }},
        {DiscardReason::BLOCK_ID, 99, 0,
         [](FrameSpec& f) {
             f.trailerBlockIdSet = true;
             f.trailerBlockId = 99;
         }},
        {DiscardReason::TRAILER_STATUS, 0xA001, 0, [](FrameSpec& f) { f.trailerStatus = 0xA001; }},
        {DiscardReason::PAYLOAD_SIZE, PAYLOAD - 5, PAYLOAD, [](FrameSpec& f) { f.validPayload = PAYLOAD - 5; }},
        // One byte fewer read than the trailer states: the trailer alone does not make the frame whole
        {DiscardReason::PAYLOAD_SIZE, PAYLOAD - 1, PAYLOAD, [](FrameSpec& f) { f.payloadShortBy = 1; }},
    };
    U32 index = 0;
    for (const Case& test : cases) {
        FrameSpec frame;
        frame.blockId = index;
        test.change(frame);
        if (test.reason == DiscardReason::BLOCK_ID) {
            // The expected value is the leader's block ID
            this->discardFrame(frame);
            ASSERT_EVENTS_ImageDiscarded(index, index, test.reason, 99, index);
        } else {
            this->discardFrame(frame);
            ASSERT_EVENTS_ImageDiscarded(index, index, test.reason, test.got, test.expected);
        }
        index++;
        ASSERT_EVENTS_ImageDiscarded_SIZE(index);
        this->tick();
        ASSERT_TLM_ImagesDiscarded(this->tlmHistory_ImagesDiscarded->size() - 1, index);
        ASSERT_EQ(this->productSendHistory->size(), 0u);
        ASSERT_from_imageStoredOut_SIZE(0);
    }
    // The buffer of a discarded frame is used again
    ASSERT_EQ(this->buffersGiven, 1u);
    FrameSpec good;
    good.blockId = index;
    this->storeFrame(good);
    this->requestStop();
    ASSERT_EVENTS_CaptureStopped(0, 1, 1, 0, index);
    this->checkBuffers();
}

void CameraManagerTester::DropNoBuffer() {
    this->autoBuffer = false;
    this->startCapture(1);
    ASSERT_EQ(this->pendingRequests, 1u);
    FrameSpec frame;
    this->queueFrame(frame);
    frame.blockId = 1;
    this->queueFrame(frame);
    ASSERT_TRUE(this->pump([this]() { return this->component.m_dropped == 2; }));
    ASSERT_EQ(this->productSendHistory->size(), 0u);
    ASSERT_TLM_ImagesDropped(this->tlmHistory_ImagesDropped->size() - 1, 2);
    U32 reported = 0;
    for (U32 i = 0; i < this->eventHistory_ImagesDroppedNoBuffer->size(); i++) {
        reported += this->eventHistory_ImagesDroppedNoBuffer->at(i).count;
    }
    ASSERT_EQ(reported, 2u);
    // The request is answered: the next frame is stored
    this->autoBuffer = true;
    this->giveBuffer();
    frame.blockId = 2;
    this->storeFrame(frame);
    ASSERT_EQ(this->productSendHistory->size(), 1u);
    this->requestStop();
    ASSERT_EVENTS_CaptureStopped(0, 1, 1, 2, 0);
}

void CameraManagerTester::BufferRetry() {
    this->refuseBuffer = true;
    this->startCapture(1);
    ASSERT_EQ(this->productRequestHistory->size(), 1u);
    ASSERT_FALSE(this->component.m_haveBuffer);
    this->tick();
    ASSERT_EQ(this->productRequestHistory->size(), 2u);
    ASSERT_EQ(this->state(), SlotState::CAPTURING);
    // A buffer too small is returned and asked for again
    this->refuseBuffer = false;
    this->shortBufferBy = 1;
    this->tick();
    ASSERT_EQ(this->productRequestHistory->size(), 3u);
    ASSERT_from_bufferReturnOut_SIZE(1);
    ASSERT_FALSE(this->component.m_haveBuffer);
    this->shortBufferBy = 0;
    this->tick();
    ASSERT_EQ(this->productRequestHistory->size(), 4u);
    ASSERT_TRUE(this->component.m_haveBuffer);
    this->storeFrame(FrameSpec());
    ASSERT_EQ(this->productRequestHistory->at(0).size,
              Fw::DpContainer::getPacketSizeForDataSize(CameraManager::SIZE_OF_Info_RECORD +
                                                        CameraManager::SIZE_OF_Pixels_RECORD(IMAGE)));
    this->checkBuffers();
}

void CameraManagerTester::NoticeBeforeProduct() {
    this->startCapture(31);
    this->clearHistory();
    FrameSpec frame;
    this->storeFrame(frame);
    ASSERT_from_imageStoredOut_SIZE(1);
    const FromPortEntry_imageStoredOut& notice = this->fromPortHistory_imageStoredOut->at(0);
    ASSERT_EQ(notice.slot, SLOT);
    ASSERT_EQ(notice.sequence, 31u);
    ASSERT_EQ(notice.index, 0u);
    ASSERT_EQ(notice.captureTime, Fw::Time(TimeBase::TB_WORKSTATION_TIME, 0, 1000, 500));
    ASSERT_EQ(this->noticeBeforeProduct, 1u);
}

}  // namespace Blackfly
