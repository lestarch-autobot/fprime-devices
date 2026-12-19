// ======================================================================
// \title  ComponentTestsD.cpp
// \brief  Unit tests of CameraManager: linear raw set-up, chunk data, stored pixel data
// ======================================================================
#include <cmath>
#include <cstring>

#include "CameraManagerTester.hpp"
#include "STest/Pick/Pick.hpp"

namespace Blackfly {

namespace {

//! Member pointer of the connection of a port: lets a test undo a connection
struct PortPeek : public Fw::PortBase {
    static void disconnect(Fw::PortBase& port) { port.*(&PortPeek::m_connObj) = nullptr; }
};

U32 entryOf(const char* feature, const char* entry) {
    const RegisterTable::Feature* const found = RegisterTable::find(feature);
    FW_ASSERT(found != nullptr);
    for (U32 i = 0; i < found->entryCount; i++) {
        if (std::strcmp(RegisterTable::ENTRIES[found->entryOffset + i].name, entry) == 0) {
            return RegisterTable::ENTRIES[found->entryOffset + i].value;
        }
    }
    FW_ASSERT(0);
    return 0;
}

const RegisterTable::Feature& parameterRow(const char* name) {
    for (U32 i = 0; i < RegisterTable::PARAMETER_COUNT; i++) {
        if (std::strcmp(RegisterTable::PARAMETERS[i].name, name) == 0) {
            return RegisterTable::PARAMETERS[i];
        }
    }
    FW_ASSERT(0);
    return RegisterTable::PARAMETERS[0];
}

void put32(std::vector<U8>& bytes, U32 value) {
    for (U32 i = 0; i < 4; i++) {
        bytes.push_back(static_cast<U8>(value >> (8 * i)));
    }
}

//! Chunk bytes from (id, data) pairs after the image chunk tail
std::vector<U8> chunkBytes(U32 imageLength, const std::vector<std::pair<U32, std::vector<U8>>>& chunks) {
    std::vector<U8> bytes;
    put32(bytes, 0x00000001u);
    put32(bytes, imageLength);
    for (const auto& chunk : chunks) {
        bytes.insert(bytes.end(), chunk.second.begin(), chunk.second.end());
        put32(bytes, chunk.first);
        put32(bytes, static_cast<U32>(chunk.second.size()));
    }
    return bytes;
}

std::vector<U8> word(U32 value) {
    std::vector<U8> bytes;
    put32(bytes, value);
    return bytes;
}

}  // namespace

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

std::vector<U8> CameraManagerTester::pack12(U32 width, U32 height, const Sample& sample) {
    std::vector<U8> bytes;
    bytes.reserve((static_cast<FwSizeType>(width) * height * 3) / 2);
    for (U32 y = 0; y < height; y++) {
        for (U32 x = 0; x < width; x += 2) {
            const U32 p0 = sample(x, y) & 0xFFFu;
            const U32 p1 = sample(x + 1, y) & 0xFFFu;
            bytes.push_back(static_cast<U8>(p0 & 0xFFu));
            bytes.push_back(static_cast<U8>((p0 >> 8) | ((p1 & 0xFu) << 4)));
            bytes.push_back(static_cast<U8>(p1 >> 4));
        }
    }
    return bytes;
}

std::vector<U8> CameraManagerTester::pack16(U32 width, U32 height, const Sample& sample, U8 low) {
    std::vector<U8> bytes;
    bytes.reserve(static_cast<FwSizeType>(width) * height * 2);
    for (U32 y = 0; y < height; y++) {
        for (U32 x = 0; x < width; x++) {
            const U32 value = ((sample(x, y) & 0xFFFu) << 4) | (low & 0xFu);
            bytes.push_back(static_cast<U8>(value & 0xFFu));
            bytes.push_back(static_cast<U8>(value >> 8));
        }
    }
    return bytes;
}

U16 CameraManagerTester::measuredOf(U32 width,
                                    U32 height,
                                    const Sample& sample,
                                    const AeWindow& window,
                                    U32 step,
                                    F64 fraction) {
    U32 x0 = window.get_offsetX();
    U32 y0 = window.get_offsetY();
    U32 columns = window.get_width();
    U32 rows = window.get_height();
    if ((columns == 0) || (rows == 0)) {
        x0 = 0;
        y0 = 0;
        columns = width;
        rows = height;
    }
    std::vector<U16> values;
    for (U32 y = y0; y < (y0 + rows); y += step) {
        for (U32 x = x0; x < (x0 + columns); x += step) {
            values.push_back(sample(x, y));
        }
    }
    std::sort(values.begin(), values.end());
    const F64 share = fraction * static_cast<F64>(values.size());
    const F64 threshold = (share > 1.0) ? share : 1.0;
    // The greatest value with at least threshold samples at or above it
    U16 measured = 0;
    for (FwSizeType i = 0; i < values.size(); i++) {
        if (static_cast<F64>(values.size() - i) >= threshold) {
            measured = values[i];
        }
    }
    return measured;
}

void CameraManagerTester::setFormat(PixelFormat::T format, U32 code, U32 width, U32 height) {
    this->paramSet_PIXEL_FORMAT(format, Fw::ParamValid::VALID);
    this->component.loadParameters();
    this->setGeometry(width, height, code);
}

void CameraManagerTester::softwareAe(bool on) {
    this->paramSet_SOFTWARE_AE(on ? Fw::On::ON : Fw::On::OFF, Fw::ParamValid::VALID);
    this->component.loadParameters();
}

std::vector<U32> CameraManagerTester::exposureWrites() {
    const std::vector<ScriptedTransport::Write> writes = this->camera.writes();
    std::vector<U32> values;
    for (const ScriptedTransport::Write& write : writes) {
        if (write.address == this->address("AcquisitionStart")) {
            values.clear();
        } else if (write.address == this->address("ExposureTime")) {
            values.push_back(write.value);
        } else {
            // another register
        }
    }
    return values;
}

ImageInfo CameraManagerTester::lastInfo() const {
    FW_ASSERT(this->productSendHistory->size() > 0);
    return this->infoOf(this->productSendHistory->at(this->productSendHistory->size() - 1).buffer);
}

CameraManagerTester::FrameSpec CameraManagerTester::flatFrame(U16 value, U32 exposureUs) {
    FrameSpec frame;
    frame.blockId = this->nextBlock++;
    frame.exposureUs = exposureUs;
    frame.image = pack12(WIDTH, HEIGHT, [value](U32, U32) { return value; });
    return frame;
}

ImageInfo CameraManagerTester::storeFlat(U16 value, U32 exposureUs) {
    this->storeFrame(this->flatFrame(value, exposureUs));
    return this->lastInfo();
}

void CameraManagerTester::disconnectPower() {
    PortPeek::disconnect(this->component.m_powerOnOut_OutputPort[0]);
}

bool CameraManagerTester::tickUntil(const std::function<bool()>& done, U32 limitMs, U32 stepMs) {
    const auto begin = std::chrono::steady_clock::now();
    bool finished = false;
    bool expired = false;
    while ((not finished) && (not expired)) {
        this->tick();
        finished = done();
        if (not finished) {
            std::this_thread::sleep_for(std::chrono::milliseconds(stepMs));
            expired = (std::chrono::steady_clock::now() - begin) > std::chrono::milliseconds(limitMs);
        }
    }
    return finished;
}

Drv::GpioStatus CameraManagerTester::from_powerOnOut_handler(FwIndexType portNum, const Fw::Logic& state) {
    this->pushFromPortEntry_powerOnOut(state);
    const U32 calls = this->powerHigh + this->powerLow;
    if (state == Fw::Logic::HIGH) {
        this->powerHigh++;
    } else {
        this->powerLow++;
    }
    this->transportCallsAtPower = this->camera.openCalls + this->camera.controlWrites;
    return (calls < this->powerAnswers.size()) ? Drv::GpioStatus(this->powerAnswers[calls])
                                               : Drv::GpioStatus(Drv::GpioStatus::OP_OK);
}

// ----------------------------------------------------------------------
// Linear raw set-up
// ----------------------------------------------------------------------

void CameraManagerTester::SetUpOrder() {
    const U32 selector = this->address("ChunkSelector");
    const U32 enable = this->address("ChunkEnable");
    struct Row {
        U32 address;
        U32 value;
        const char* name;
    };
    U32 one = 0;
    ASSERT_TRUE(RegisterTable::toRaw(parameterRow("BalanceRatio[Red]"), 1.0,
                                     this->camera.getRegister(parameterRow("BalanceRatio[Red]").auxAddress), one));
    U32 black = 0;
    ASSERT_TRUE(RegisterTable::toRaw(parameterRow("BlackLevel"), 0.5,
                                     this->camera.getRegister(parameterRow("BlackLevel").auxAddress), black));
    for (U32 pass = 0; pass < 2; pass++) {
        U32 gain = 0;
        if (pass == 1) {
            this->requestStop();
            this->camera.clearWrites();
            this->paramSet_GAIN(6.0, Fw::ParamValid::VALID);
            this->component.loadParameters();
            ASSERT_TRUE(RegisterTable::toRaw(parameterRow("Gain"), 6.0, 0, gain));
            ASSERT_NE(gain, 0u);
        }
        const Row expected[] = {
            {this->address("AdcBitDepth"), entryOf("AdcBitDepth", "Bit12"), "AdcBitDepth"},
            {this->address("PixelFormat"), BAYER_RG12P, "PixelFormat"},
            {this->address("GammaEnable"), 0, "GammaEnable"},
            {this->address("BalanceWhiteAuto"), entryOf("BalanceWhiteAuto", "Off"), "BalanceWhiteAuto"},
            {parameterRow("BalanceRatio[Red]").address, one, "BalanceRatio[Red]"},
            {parameterRow("BalanceRatio[Blue]").address, one, "BalanceRatio[Blue]"},
            {this->address("IspEnable"), 0, "IspEnable"},
            {this->address("SharpeningEnable"), 0, "SharpeningEnable"},
            {this->address("ColorTransformationEnable"), 0, "ColorTransformationEnable"},
            {this->address("SaturationEnable"), 0, "SaturationEnable"},
            {this->address("BlackLevel"), black, "BlackLevel"},
            {this->address("ExposureAuto"), entryOf("ExposureAuto", "Off"), "ExposureAuto"},
            {this->address("GainAuto"), entryOf("GainAuto", "Off"), "GainAuto"},
            {this->address("Gain"), gain, "Gain"},
            {this->address("ChunkModeActive"), 1, "ChunkModeActive"},
            {selector, entryOf("ChunkSelector", "ExposureTime"), "ChunkSelector ExposureTime"},
            {enable, 1, "ChunkEnable"},
            {selector, entryOf("ChunkSelector", "Gain"), "ChunkSelector Gain"},
            {enable, 1, "ChunkEnable"},
            {this->address("TestPattern"), entryOf("TestPattern", "Off"), "TestPattern"},
        };
        this->startCapture(pass + 1);
        const std::vector<ScriptedTransport::Write> writes = this->camera.writes();
        // The writes to the registers of the table, in the order made
        std::vector<ScriptedTransport::Write> made;
        I32 lastOfTable = -1;
        for (FwSizeType i = 0; i < writes.size(); i++) {
            bool inTable = false;
            for (const Row& row : expected) {
                inTable = inTable || (row.address == writes[i].address);
            }
            if (inTable) {
                made.push_back(writes[i]);
                lastOfTable = static_cast<I32>(i);
            }
        }
        ASSERT_EQ(made.size(), FW_NUM_ARRAY_ELEMENTS(expected));
        for (FwSizeType i = 0; i < made.size(); i++) {
            ASSERT_EQ(made[i].address, expected[i].address) << i << " " << expected[i].name;
            ASSERT_EQ(made[i].value, expected[i].value) << i << " " << expected[i].name;
        }
        // Every other parameter write comes after the table
        for (U32 i = 0; i < RegisterTable::PARAMETER_COUNT; i++) {
            const RegisterTable::Feature& feature = RegisterTable::PARAMETERS[i];
            bool inTable = false;
            for (const Row& row : expected) {
                inTable = inTable || (row.address == feature.address);
            }
            const I32 first = this->camera.firstWriteIndex(feature.address);
            if ((not inTable) && (first >= 0)) {
                ASSERT_GT(first, lastOfTable) << feature.name;
            }
        }
        ASSERT_GT(this->camera.firstWriteIndex(this->address("ExposureTime")), lastOfTable);
    }
}

void CameraManagerTester::FixedRowFaults() {
    // LUTEnable has no register in the generated table of this revision (SDD section 7): its row cannot be reported
    // unavailable nor refused, and is not written
    ASSERT_EQ(RegisterTable::find("LUTEnable"), nullptr);
    const char* const features[] = {"ChunkModeActive", "ChunkEnable"};
    U32 sequence = 1;
    for (const char* name : features) {
        const U32 flags = this->flagsAddress(name);
        ASSERT_NE(flags, RegisterTable::NO_ADDRESS) << name;
        const U32 was = this->camera.getRegister(flags);
        const FwSizeType unavailable = this->eventHistory_FixedFeatureUnavailable->size();
        this->camera.setRegister(flags, 0);
        this->requestStart(sequence++);
        this->expectFaulted();
        ASSERT_EQ(this->eventHistory_FixedFeatureUnavailable->size(), unavailable + 1);
        ASSERT_STREQ(this->eventHistory_FixedFeatureUnavailable->at(unavailable).feature.toChar(), name);
        ASSERT_EQ(this->camera.writeCount(this->address("AcquisitionStart")), 0u);
        ASSERT_EQ(this->camera.writeCount(this->address(name)), 0u);
        this->camera.setRegister(flags, was);
        // Refused
        ScriptedTransport::Answer refuse;
        refuse.gencpStatus = 0x8006;
        this->camera.answer(this->address(name), refuse);
        const FwSizeType refused = this->eventHistory_ParameterRefused->size();
        this->requestStart(sequence++);
        this->expectFaulted();
        ASSERT_EQ(this->eventHistory_ParameterRefused->size(), refused + 1);
        ASSERT_STREQ(this->eventHistory_ParameterRefused->at(refused).feature.toChar(), name);
        ASSERT_EQ(this->camera.writeCount(this->address("AcquisitionStart")), 0u);
        this->camera.clearAnswers();
        this->camera.clearWrites();
    }
    ASSERT_EQ(this->productSendHistory->size(), 0u);
    // With both back the start captures
    this->startCapture(sequence);
    this->storeFrame(FrameSpec());
}

void CameraManagerTester::SetUpFeatureMissing() {
    // The camera reports GammaEnable not available: passed over, the others written
    this->camera.setRegister(this->flagsAddress("GammaEnable"), 0);
    this->startCapture(1);
    ASSERT_EVENTS_ParameterLocked_SIZE(1);
    ASSERT_STREQ(this->eventHistory_ParameterLocked->at(0).feature.toChar(), "GammaEnable");
    ASSERT_EQ(this->camera.writeCount(this->address("GammaEnable")), 0u);
    ASSERT_EQ(this->camera.writeCount(this->address("PixelFormat")), 1u);
    ASSERT_EQ(this->camera.writeCount(this->address("ChunkModeActive")), 1u);
    this->storeFrame(FrameSpec());
    ASSERT_TLM_ParametersLocked(this->tlmHistory_ParametersLocked->size() - 1, 1);
}

// ----------------------------------------------------------------------
// Chunk data
// ----------------------------------------------------------------------

void CameraManagerTester::ChunkValues() {
    this->startCapture(1);
    const U32 exposures[] = {16, 997, 30000003};
    const I32 gains[] = {0, 2721, -2721};
    for (U32 i = 0; i < 3; i++) {
        FrameSpec frame;
        frame.blockId = i + 1;
        frame.exposureUs = exposures[i];
        frame.gainRaw = gains[i];
        this->storeFrame(frame);
        const ImageInfo info = this->lastInfo();
        ASSERT_DOUBLE_EQ(info.get_exposureTime(), static_cast<F64>(exposures[i]));
        ASSERT_DOUBLE_EQ(info.get_gain(), static_cast<F64>(gains[i]) * this->component.m_gain->scale);
    }
    ASSERT_NEAR(this->lastInfo().get_gain(), -1.0, 0.001);
    // Gain chunk before the exposure chunk
    FrameSpec swapped;
    swapped.blockId = 4;
    swapped.chunks = chunkBytes(IMAGE, {{0x05200009u, word(5442)}, {0x05040008u, word(12345)}, {0x07040002u, word(0)}});
    ASSERT_EQ(swapped.chunks.size(), CHUNKS);
    this->storeFrame(swapped);
    ASSERT_DOUBLE_EQ(this->lastInfo().get_exposureTime(), 12345.0);
    ASSERT_NEAR(this->lastInfo().get_gain(), 2.0, 0.001);
    ASSERT_EQ(this->component.m_discarded, 0u);
}

void CameraManagerTester::ChunkStripped() {
    struct Case {
        PixelFormat::T format;
        U32 code;
        U32 width;
        U32 height;
    };
    // 1 MiB transfers: images that end inside a transfer, and at the edge of one
    const Case cases[] = {
        {PixelFormat::BayerRG8, BAYER_RG8, 64, 48},        {PixelFormat::BayerRG8, BAYER_RG8, 1024, 1024},
        {PixelFormat::BayerRG12p, BAYER_RG12P, 64, 48},    {PixelFormat::BayerRG12p, BAYER_RG12P, 2048, 1024},
        {PixelFormat::BayerRG12p, BAYER_RG12P, 1000, 800}, {PixelFormat::BayerRG16, BAYER_RG16, 64, 48},
        {PixelFormat::BayerRG16, BAYER_RG16, 1024, 512},   {PixelFormat::BayerRG16, BAYER_RG16, 1030, 700},
    };
    U32 sequence = 1;
    for (const Case& c : cases) {
        SCOPED_TRACE(testing::Message() << c.width << "x" << c.height << " code " << c.code);
        CameraManagerTester other(false);
        other.configureScripted(Backend::USB3, 4u * 1024u * 1024u);
        other.setFormat(c.format, c.code, c.width, c.height);
        other.startCapture(sequence++);
        const U32 bytes = imageBytes(c.width, c.height, c.code);
        ASSERT_EQ(other.component.m_storedInfo.imageBytes, bytes);
        ASSERT_EQ(other.component.m_frame.transfers.transferSize, Cfg::PAYLOAD_TRANSFER_SIZE);
        for (U32 i = 0; i < 2; i++) {
            FrameSpec frame;
            frame.blockId = i + 1;
            frame.width = c.width;
            frame.height = c.height;
            frame.pixelFormat = c.code;
            frame.validPayload = bytes + CHUNKS;
            frame.image.resize(bytes);
            for (U32 b = 0; b < bytes; b++) {
                frame.image[b] = static_cast<U8>((b * 2654435761u) >> 24) ^ static_cast<U8>(i);
            }
            other.storeFrame(frame);
            const Fw::Buffer& product = other.productSendHistory->at(i).buffer;
            ASSERT_EQ(product.getSize(),
                      Fw::DpContainer::getPacketSizeForDataSize(CameraManager::SIZE_OF_Info_RECORD +
                                                                CameraManager::SIZE_OF_Pixels_RECORD(bytes)));
            ASSERT_EQ(std::memcmp(other.pixelsOf(product), frame.image.data(), bytes), 0)
                << c.width << "x" << c.height << " code " << c.code;
            ASSERT_EQ(other.infoOf(product).get_pixelFormat(), c.format);
            ASSERT_DOUBLE_EQ(other.infoOf(product).get_exposureTime(), static_cast<F64>(EXPOSURE_US));
        }
        other.checkBuffers();
    }
}

void CameraManagerTester::ChunkDiscard() {
    this->startCapture(1);
    const std::vector<U8> exposure = word(997);
    const std::vector<U8> gain = word(2721);
    const std::vector<U8> none;
    std::vector<std::vector<U8>> bad;
    // No exposure chunk: another chunk in its place
    bad.push_back(chunkBytes(IMAGE, {{0x05041234u, exposure}, {0x05200009u, gain}, {0x07040002u, word(0)}}));
    // No gain chunk
    bad.push_back(chunkBytes(IMAGE, {{0x05040008u, exposure}, {0x05201234u, gain}, {0x07040002u, word(0)}}));
    // A chunk length beyond the chunk bytes
    std::vector<U8> beyond = chunksOf(IMAGE, 997, 2721);
    GenCpControl::putU32(&beyond[28], 400);
    bad.push_back(beyond);
    // A chunk length that walks into the image chunk tail
    std::vector<U8> into = chunksOf(IMAGE, 997, 2721);
    GenCpControl::putU32(&into[40], 30);
    bad.push_back(into);
    // An exposure chunk of another length
    bad.push_back(chunkBytes(IMAGE, {{0x05040008u, {1, 2}}, {0x05200009u, gain}, {0x07040002u, {0, 0, 0, 0, 0, 0}}}));
    // An exposure chunk of eight bytes whose first four are a good value
    std::vector<U8> twice = exposure;
    twice.insert(twice.end(), exposure.begin(), exposure.end());
    bad.push_back(chunkBytes(IMAGE, {{0x05040008u, twice}, {0x05200009u, gain}, {0x07040002u, none}}));
    // Four bytes ahead of the image chunk tail: the image chunk is not the first of the chunk bytes
    std::vector<U8> ahead(4, 0);
    const std::vector<U8> rest = chunkBytes(IMAGE, {{0x05040008u, exposure}, {0x05200009u, gain}, {0x07040002u, none}});
    ahead.insert(ahead.end(), rest.begin(), rest.end());
    bad.push_back(ahead);
    // Wrong image chunk length
    bad.push_back(chunksOf(IMAGE + 1, 997, 2721));
    // No image chunk: the walk leaves the chunk bytes
    std::vector<U8> noImage = chunksOf(IMAGE, 997, 2721);
    GenCpControl::putU32(&noImage[0], 0x00000002u);
    bad.push_back(noImage);
    // CHUNK_COUNT_MAX chunks before the image chunk: the walk ends without it. CHUNK_BYTES_MAX holds no more than
    // eight chunk tails, so the ninth is the image chunk tail put in the last image bytes' place by a longer payload
    // being impossible here: eight empty chunks with no image chunk tail
    std::vector<U8> many;
    for (U32 i = 0; i < 5; i++) {
        put32(many, 0x07040002u);
        put32(many, 0);
    }
    many.resize(CHUNKS, 0);
    bad.push_back(many);
    U32 expected = 0;
    U64 block = 1;
    for (const std::vector<U8>& chunks : bad) {
        ASSERT_EQ(chunks.size(), CHUNKS) << expected;
        FrameSpec frame;
        frame.blockId = block++;
        frame.chunks = chunks;
        this->discardFrame(frame);
        expected++;
        ASSERT_EQ(this->component.m_discarded, expected);
        ASSERT_EVENTS_ImageDiscarded_SIZE(expected);
        ASSERT_EQ(this->eventHistory_ImageDiscarded->at(expected - 1).reason, DiscardReason::CHUNK_DATA) << expected;
        this->tick();
        ASSERT_TLM_ImagesDiscarded(this->tlmHistory_ImagesDiscarded->size() - 1, expected);
        ASSERT_EQ(this->state(), SlotState::CAPTURING);
        // The next frame is stored
        FrameSpec good;
        good.blockId = block++;
        this->storeFrame(good);
        ASSERT_EQ(this->productSendHistory->size(), expected);
    }
    this->checkBuffers();
}

void CameraManagerTester::ChunkDataMissing() {
    // A camera that sends no exposure chunk: every image is discarded
    const std::vector<U8> noExposure =
        chunkBytes(IMAGE, {{0x05041234u, word(997)}, {0x05200009u, word(2721)}, {0x07040002u, word(0)}});
    ASSERT_EQ(noExposure.size(), CHUNKS);
    U64 block = 1;
    const auto lose = [this, &noExposure, &block]() {
        FrameSpec frame;
        frame.blockId = block++;
        frame.chunks = noExposure;
        this->discardFrame(frame);
    };
    this->startCapture(1);
    // A frame discarded for another reason is not reported as chunk data
    FrameSpec wide;
    wide.blockId = block++;
    wide.width = WIDTH + 2;
    this->discardFrame(wide);
    ASSERT_EVENTS_ImageDiscarded_SIZE(1);
    ASSERT_EVENTS_ChunkDataMissing_SIZE(0);
    // The first, the 101st, ... the 901st: ten reports; the 1001st is past the throttle
    const U32 period = Cfg::CHUNK_DISCARD_REPORT_IMAGES;
    ASSERT_EQ(period, 100u);
    for (U32 lost = 1; lost <= ((10 * period) + 1); lost++) {
        lose();
        if (::testing::Test::HasFatalFailure()) {
            return;
        }
        const U32 reports = (lost > (9 * period)) ? 10 : (((lost - 1) / period) + 1);
        SCOPED_TRACE(lost);
        ASSERT_EVENTS_ChunkDataMissing_SIZE(reports);
        ASSERT_EVENTS_ChunkDataMissing(reports - 1, SLOT, 1, ((reports - 1) * period) + 1);
        ASSERT_EQ(this->state(), SlotState::CAPTURING);
    }
    ASSERT_EQ(this->component.m_discarded, (10 * period) + 2);
    // ImageDiscarded stays at its own throttle
    ASSERT_EVENTS_ImageDiscarded_SIZE(10);
    ASSERT_EQ(this->productSendHistory->size(), 0u);
    // A good frame is stored and does not open the throttle again: the 1101st lost image is due and not reported
    FrameSpec good;
    good.blockId = block++;
    this->storeFrame(good);
    ASSERT_EQ(this->productSendHistory->size(), 1u);
    for (U32 lost = 0; lost < period; lost++) {
        lose();
        if (::testing::Test::HasFatalFailure()) {
            return;
        }
    }
    ASSERT_EQ(this->component.m_chunkDiscards, (11 * period) + 1);
    ASSERT_EVENTS_ChunkDataMissing_SIZE(10);
    this->requestStop();
    // The next sequence reports its first lost image again, with its own count
    this->startCapture(2);
    lose();
    ASSERT_EVENTS_ChunkDataMissing_SIZE(11);
    ASSERT_EVENTS_ChunkDataMissing(10, SLOT, 2, 1);
    // A good frame does not restart the count: the second lost image, after it, is not reported
    good.blockId = block++;
    this->storeFrame(good);
    ASSERT_EQ(this->productSendHistory->size(), 2u);
    lose();
    ASSERT_EVENTS_ChunkDataMissing_SIZE(11);
    ASSERT_EQ(this->component.m_chunkDiscards, 2u);
    ASSERT_EQ(this->state(), SlotState::CAPTURING);
    this->checkBuffers();
}

void CameraManagerTester::ImageTooLarge() {
    struct Case {
        PixelFormat::T format;
        U32 code;
    };
    const Case cases[] = {{PixelFormat::BayerRG8, BAYER_RG8},
                          {PixelFormat::BayerRG12p, BAYER_RG12P},
                          {PixelFormat::BayerRG16, BAYER_RG16}};
    U32 sequence = 1;
    for (const Case& c : cases) {
        CameraManagerTester other;
        other.setFormat(c.format, c.code);
        const U32 bytes = imageBytes(WIDTH, HEIGHT, c.code);
        // The largest image one byte below the image bytes: the payload size is not what is compared
        other.component.m_maxPayloadBytes = bytes - 1;
        other.requestStart(sequence++);
        other.expectFaulted();
        ASSERT_EQ(other.eventHistory_PayloadTooLarge->size(), 1u);
        ASSERT_EQ(other.eventHistory_PayloadTooLarge->at(0).payloadSize, bytes);
        ASSERT_EQ(other.eventHistory_PayloadTooLarge->at(0).maxPayload, bytes - 1);
        ASSERT_EQ(other.camera.writeCount(other.address("AcquisitionStart")), 0u);
        // Equal image bytes capture, although the payload size with its chunk bytes is above the largest image
        other.component.m_maxPayloadBytes = bytes;
        ASSERT_GT(other.camera.getRegister(other.address("PayloadSize")), bytes);
        other.startCapture(sequence++);
        ASSERT_EQ(other.eventHistory_PayloadTooLarge->size(), 1u);
        FrameSpec frame;
        frame.pixelFormat = c.code;
        frame.validPayload = bytes + CHUNKS;
        other.storeFrame(frame);
        ASSERT_EQ(other.lastInfo().get_pixelFormat(), c.format);
    }
    // Chunk bytes above CHUNK_BYTES_MAX
    this->setGeometry(WIDTH, HEIGHT, BAYER_RG12P, Cfg::CHUNK_BYTES_MAX + 1);
    this->requestStart(9);
    this->expectFaulted();
    ASSERT_EVENTS_ControlFailed_SIZE(1);
    ASSERT_EVENTS_PayloadTooLarge_SIZE(0);
}

void CameraManagerTester::PayloadSizeRange() {
    const U32 payloadSize = this->address("PayloadSize");
    const U32 wrong[] = {IMAGE - 1, IMAGE + Cfg::CHUNK_BYTES_MAX + 1};
    U32 sequence = 1;
    for (const U32 size : wrong) {
        this->camera.setRegister(payloadSize, size);
        this->requestStart(sequence);
        this->expectFaulted();
        ASSERT_EVENTS_ControlFailed_SIZE(sequence);
        ASSERT_EQ(this->eventHistory_ControlFailed->at(sequence - 1).status, ControlStatus::MALFORMED);
        ASSERT_EQ(this->eventHistory_ControlFailed->at(sequence - 1).address, payloadSize);
        ASSERT_EQ(this->camera.writeCount(this->address("AcquisitionStart")), 0u);
        sequence++;
    }
    this->camera.setRegister(payloadSize, IMAGE + Cfg::CHUNK_BYTES_MAX);
    this->startCapture(sequence);
    ASSERT_EVENTS_ControlFailed_SIZE(2);
    ASSERT_EQ(this->component.m_storedInfo.chunkBytes, Cfg::CHUNK_BYTES_MAX);
    // A payload size equal to the image bytes passes the range check too
    this->requestStop();
    this->camera.setRegister(payloadSize, IMAGE);
    this->startCapture(sequence + 1);
    ASSERT_EQ(this->component.m_storedInfo.chunkBytes, 0u);
}

void CameraManagerTester::GeometryRefused() {
    struct Case {
        PixelFormat::T format;
        U32 code;
        U32 width;
        U32 height;
        const char* feature;  //!< nullptr: the start goes on
    };
    const Case cases[] = {{PixelFormat::BayerRG8, BAYER_RG8, 65536, 2, "Width"},
                          {PixelFormat::BayerRG8, BAYER_RG8, 2, 65536, "Height"},
                          {PixelFormat::BayerRG12p, BAYER_RG12P, WIDTH + 1, HEIGHT, "Width"},
                          {PixelFormat::BayerRG12p, BAYER_RG12P, 65535, 2, "Width"},
                          // 2^32 by 2^32 pixels of 16 bits: the image bytes wrap to 0 in 64 bits
                          {PixelFormat::BayerRG16, BAYER_RG16, 0x80000000u, 0x80000000u, "Height"},
                          {PixelFormat::BayerRG8, BAYER_RG8, WIDTH + 1, HEIGHT, nullptr},
                          {PixelFormat::BayerRG16, BAYER_RG16, WIDTH + 1, HEIGHT, nullptr},
                          {PixelFormat::BayerRG8, BAYER_RG8, 65535, 2, nullptr},
                          {PixelFormat::BayerRG8, BAYER_RG8, 2, 65535, nullptr},
                          {PixelFormat::BayerRG12p, BAYER_RG12P, 65534, 2, nullptr}};
    U32 sequence = 1;
    for (const Case& c : cases) {
        SCOPED_TRACE(testing::Message() << "format " << c.code << " " << c.width << " by " << c.height);
        CameraManagerTester other;
        other.component.m_maxPayloadBytes = 0xFFFFFFFFu;
        other.setFormat(c.format, c.code, c.width, c.height);
        if (c.feature == nullptr) {
            other.startCapture(sequence++);
            ASSERT_EQ(other.eventHistory_ControlFailed->size(), 0u);
            ASSERT_EQ(other.component.m_storedInfo.imageBytes, imageBytes(c.width, c.height, c.code));
        } else {
            other.requestStart(sequence++);
            other.expectFaulted();
            ASSERT_EQ(other.eventHistory_ControlFailed->size(), 1u);
            ASSERT_EQ(other.eventHistory_ControlFailed->at(0).status, ControlStatus::MALFORMED);
            ASSERT_EQ(other.eventHistory_ControlFailed->at(0).address, other.address(c.feature));
            ASSERT_EQ(other.eventHistory_PayloadTooLarge->size(), 0u);
            ASSERT_EQ(other.camera.writeCount(other.address("AcquisitionStart")), 0u);
        }
    }
}

// ----------------------------------------------------------------------
// Stored pixel data and metadata
// ----------------------------------------------------------------------

void CameraManagerTester::ExtendedMetadata() {
    this->paramSet_BLACK_LEVEL(1.5, Fw::ParamValid::VALID);
    this->paramSet_AE_BLACK(30.0f, Fw::ParamValid::VALID);
    this->component.loadParameters();
    this->startCapture(5);
    this->storeFrame(FrameSpec());
    const ImageInfo info = this->lastInfo();
    // The black level is the one read back: the camera's register value, not the parameter
    F64 readBack = 0.0;
    const RegisterTable::Feature& blackLevel = parameterRow("BlackLevel");
    ASSERT_TRUE(RegisterTable::fromRaw(blackLevel, this->camera.getRegister(blackLevel.address),
                                       this->camera.getRegister(blackLevel.auxAddress), readBack));
    ASSERT_NEAR(readBack, 1.5, 0.2);
    ASSERT_DOUBLE_EQ(info.get_blackLevel(), readBack);
    ASSERT_FLOAT_EQ(info.get_aeBlack(), 30.0f);
    // aeBlack is the last member: the record ends with its four bytes
    const Fw::Buffer& product = this->productSendHistory->at(0).buffer;
    const U8* const record = &product.getData()[Fw::DpContainer::DATA_OFFSET + sizeof(FwDpIdType)];
    const F32 thirty = 30.0f;
    U32 bits = 0;
    (void)std::memcpy(&bits, &thirty, sizeof bits);
    const U8* const tail = &record[ImageInfo::SERIALIZED_SIZE - 4];
    ASSERT_EQ((static_cast<U32>(tail[0]) << 24) | (static_cast<U32>(tail[1]) << 16) | (static_cast<U32>(tail[2]) << 8) |
                  static_cast<U32>(tail[3]),
              bits);
    const FwSizeType infoRecord = CameraManager::SIZE_OF_Info_RECORD;
    const FwSizeType infoSize = ImageInfo::SERIALIZED_SIZE;
    ASSERT_EQ(infoRecord, infoSize + sizeof(FwDpIdType));
    // A black level changed in the camera shows in the products of the next start
    this->requestStop();
    this->paramSet_BLACK_LEVEL(0.0, Fw::ParamValid::VALID);
    this->component.loadParameters();
    this->startCapture(6);
    this->storeFrame(FrameSpec());
    ASSERT_DOUBLE_EQ(this->lastInfo().get_blackLevel(), 0.0);
}

void CameraManagerTester::RawUnchanged() {
    struct Case {
        PixelFormat::T format;
        U32 code;
        bool ae;
    };
    const Case cases[] = {
        {PixelFormat::BayerRG8, BAYER_RG8, false},   {PixelFormat::BayerRG12p, BAYER_RG12P, false},
        {PixelFormat::BayerRG16, BAYER_RG16, false}, {PixelFormat::BayerRG12p, BAYER_RG12P, true},
        {PixelFormat::BayerRG16, BAYER_RG16, true},
    };
    for (const Case& c : cases) {
        // The largest image of the slot holds the 16-bit format here
        CameraManagerTester other(false);
        other.configureScripted(Backend::USB3, 4u * 1024u * 1024u);
        other.setFormat(c.format, c.code);
        other.softwareAe(c.ae);
        other.setFormat(c.format, c.code);
        other.startCapture(1);
        const U32 bytes = imageBytes(WIDTH, HEIGHT, c.code);
        for (U32 i = 0; i < 5; i++) {
            FrameSpec frame;
            frame.blockId = i + 1;
            frame.pixelFormat = c.code;
            frame.validPayload = bytes + CHUNKS;
            frame.image.resize(bytes);
            // Every byte value, 0x00 and 0xFF runs included
            for (U32 b = 0; b < bytes; b++) {
                frame.image[b] = (i == 0)   ? static_cast<U8>(b)
                                 : (i == 1) ? static_cast<U8>(0xFF)
                                 : (i == 2) ? static_cast<U8>(0)
                                            : static_cast<U8>(STest::Pick::lowerUpper(0, 255));
            }
            other.storeFrame(frame);
            const Fw::Buffer& product = other.productSendHistory->at(i).buffer;
            ASSERT_EQ(std::memcmp(other.pixelsOf(product), frame.image.data(), bytes), 0) << "frame " << i;
            const ImageInfo info = other.infoOf(product);
            ASSERT_EQ(info.get_pixelFormat(), c.format);
            ASSERT_EQ(info.get_pixelFormatCode(), c.code);
            ASSERT_EQ(info.get_width(), WIDTH);
            ASSERT_EQ(info.get_height(), HEIGHT);
            ASSERT_EQ(info.get_aeAction() == AeAction::OFF, not c.ae);
        }
    }
}

}  // namespace Blackfly
