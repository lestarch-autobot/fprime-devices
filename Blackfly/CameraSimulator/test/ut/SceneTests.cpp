// ======================================================================
// \title  SceneTests.cpp
// \brief  Unit tests of the 12-bit layout, the set-up features, chunk data, exposure lag, scenes and image log
//
// The unpackers and the expected sample values here are written against the SDD (Tables 10, 12 and 13), not
// taken from the renderer.
// ======================================================================
#include <gtest/gtest.h>
#include <openssl/evp.h>
#include <zlib.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "Blackfly/CameraSimulator/RegisterAddresses.hpp"
#include "Blackfly/CameraSimulator/RegisterTable.hpp"
#include "Blackfly/CameraSimulator/test/ut/CoreHarness.hpp"

namespace Blackfly {
namespace CamSim {
namespace Test {

namespace {

const U32 EXPOSURE_AUTO = 0x000C2008u;  // 0 is Off
const U32 GAIN_AUTO = 0x00104008u;      // 0 is Off
const U32 ADC_BIT12 = 2;
const U32 ID_IMAGE = 0x00000001u;
const U32 ID_EXPOSURE = 0x05040008u;
const U32 ID_GAIN = 0x05200009u;
const U32 ID_CRC = 0x07040002u;
const F64 DB_PER_COUNT = 0.0003674682564086914;  // Gain register to dB (register table of the camera)

//! A harness whose scene name the test sets, and which keeps the bytes the core says it sent
class SceneHarness : public CoreHarness {
  public:
    explicit SceneHarness(U32 slot = 1) : CoreHarness(slot), haveScene(false) {}
    void sceneName(char* name, U32 sizeBytes) override {
        (void)::snprintf(name, sizeBytes, "%s", this->haveScene ? this->scene.c_str() : "");
    }
    void streamBytes(U64 blockId, StreamPart part, const U8* bytes, U32 sizeBytes) override {
        (void)part;
        std::vector<U8>& all = this->sent[blockId];
        all.insert(all.end(), bytes, bytes + sizeBytes);
    }
    void setScene(const char* name) {
        this->scene = name;
        this->haveScene = true;
    }
    //! 12-bit set-up with manual exposure and gain, stream programmed
    void setUp12(U32 pixelFormat, U32 width, U32 height, bool chunks = true) {
        ASSERT_EQ(this->write(Addr::ADC_BIT_DEPTH, ADC_BIT12).status(), STATUS_SUCCESS);
        this->setSize(pixelFormat, width, height);
        ASSERT_EQ(this->write(EXPOSURE_AUTO, 0).status(), STATUS_SUCCESS);
        ASSERT_EQ(this->write(GAIN_AUTO, 0).status(), STATUS_SUCCESS);
        if (chunks) {
            ASSERT_EQ(this->write(CHUNK_MODE_ACTIVE_ADDRESS, 1).status(), STATUS_SUCCESS);
            ASSERT_EQ(this->write(CHUNK_SELECTOR_ADDRESS, CHUNK_SELECTOR_EXPOSURE_TIME).status(), STATUS_SUCCESS);
            ASSERT_EQ(this->write(CHUNK_ENABLE_ADDRESS, 1).status(), STATUS_SUCCESS);
            ASSERT_EQ(this->write(CHUNK_SELECTOR_ADDRESS, CHUNK_SELECTOR_GAIN).status(), STATUS_SUCCESS);
            ASSERT_EQ(this->write(CHUNK_ENABLE_ADDRESS, 1).status(), STATUS_SUCCESS);
        }
        this->setUpStream();
    }
    void start() {
        ASSERT_EQ(this->write(Addr::ACQUISITION_START, 1).status(), STATUS_SUCCESS);
        ASSERT_TRUE(this->core.acquiring());
    }
    //! Run until `count` frames in all were taken
    void run(size_t count) {
        const U64 periodNs = this->core.registers().framePeriodNs();
        for (U32 i = 0; (i < 400) && (this->frames.size() < count); i++) {
            this->advanceDraining(periodNs / 4 + 1);
        }
        ASSERT_GE(this->frames.size(), count);
    }
    std::string scene;
    bool haveScene;
    std::map<U64, std::vector<U8>> sent;
};

//! Table 10: samples of an image
std::vector<U16> unpack(U32 pixelFormat, const U8* bytes, U32 width, U32 height, bool* lowBitsFour = nullptr) {
    std::vector<U16> samples;
    samples.reserve(static_cast<size_t>(width) * height);
    bool four = true;
    if (pixelFormat == PIXEL_BAYER_RG12P) {
        for (size_t i = 0; i < (static_cast<size_t>(width) * height) / 2; i++) {
            const U8* const b = &bytes[i * 3];
            samples.push_back(static_cast<U16>(b[0] | ((b[1] & 0x0F) << 8)));
            samples.push_back(static_cast<U16>((b[1] >> 4) | (b[2] << 4)));
        }
    } else {
        for (size_t i = 0; i < static_cast<size_t>(width) * height; i++) {
            const U32 value = static_cast<U32>(bytes[i * 2]) | (static_cast<U32>(bytes[i * 2 + 1]) << 8);
            four = four && ((value & 0xFu) == 4u);
            samples.push_back(static_cast<U16>(value >> 4));
        }
    }
    if (lowBitsFour != nullptr) {
        *lowBitsFour = four;
    }
    return samples;
}

U32 imageBytesOf(U32 pixelFormat, U32 width, U32 height) {
    return (pixelFormat == PIXEL_BAYER_RG12P) ? (width * height * 3) / 2 : width * height * 2;
}

//! One chunk found by walking back from the end of the payload
struct Chunk {
    U32 id;
    std::vector<U8> data;
};

//! Chunks after the image, in the order sent; empty when the walk does not end at the image
std::vector<Chunk> chunksOf(const std::vector<U8>& payload, U32 imageBytes) {
    std::vector<Chunk> found;
    size_t end = payload.size();
    for (U32 i = 0; (i < 8) && (end >= imageBytes + 8); i++) {
        const U32 id = static_cast<U32>(loadLe(&payload[end - 8], 4));
        const U32 length = static_cast<U32>(loadLe(&payload[end - 4], 4));
        if (id == ID_IMAGE) {
            if ((length != imageBytes) || (end - 8 != imageBytes)) {
                return std::vector<Chunk>();
            }
            found.insert(found.begin(), Chunk{id, {}});
            return found;
        }
        if (length > end - 8 - imageBytes) {
            return std::vector<Chunk>();
        }
        found.insert(found.begin(),
                     Chunk{id, std::vector<U8>(payload.begin() + (end - 8 - length), payload.begin() + (end - 8))});
        end -= 8 + length;
    }
    return std::vector<Chunk>();
}

U32 chunkValue(const std::vector<Chunk>& chunks, U32 id) {
    for (const Chunk& chunk : chunks) {
        if ((chunk.id == id) && (chunk.data.size() == 4)) {
            return static_cast<U32>(loadLe(chunk.data.data(), 4));
        }
    }
    ADD_FAILURE() << "no chunk " << std::hex << id;
    return 0;
}

std::string sha256(const std::vector<U8>& bytes) {
    U8 digest[EVP_MAX_MD_SIZE];
    unsigned int size = 0;
    EVP_MD_CTX* const context = ::EVP_MD_CTX_new();
    EXPECT_EQ(::EVP_DigestInit_ex(context, ::EVP_sha256(), nullptr), 1);
    EXPECT_EQ(::EVP_DigestUpdate(context, bytes.data(), bytes.size()), 1);
    EXPECT_EQ(::EVP_DigestFinal_ex(context, digest, &size), 1);
    ::EVP_MD_CTX_free(context);
    std::string hex;
    for (unsigned int i = 0; i < size; i++) {
        char two[3];
        (void)::snprintf(two, sizeof two, "%02x", digest[i]);
        hex += two;
    }
    return hex;
}

//! Table 13 by the test's own arithmetic
F64 gainOf(I32 raw) {
    return std::pow(10.0, (static_cast<F64>(raw) * DB_PER_COUNT) / 20.0);
}
U16 limited(F64 value) {
    return static_cast<U16>((value >= 4095.0) ? 4095.0 : ((value <= 0.0) ? 0.0 : std::floor(value + 0.5)));
}
U16 flatOf(F64 black, F64 exposure, I32 gain, F64 x) {
    return limited(black + (3673.5 * exposure * gainOf(gain)) / x);
}
U16 rampOf(F64 black, U64 index, F64 exposure, I32 gain) {
    return limited(black + ((static_cast<F64>(index % 4096) - black) * exposure * gainOf(gain)) / 10000.0);
}

//! BlackLevel register value of 0.5 percent
U32 blackHalfPercent(SceneHarness& h) {
    const U32 position = h.readValue(BLACK_LEVEL_POSITION_ADDRESS);
    return (1u << position) / 200u;
}

}  // namespace

TEST(Scene, TwelveBitLayout) {
    struct Size {
        U32 width;
        U32 height;
        U32 offsetX;
        U32 offsetY;
    };
    const Size sizes[] = {{64, 48, 0, 0}, {1920, 1200, 0, 0}, {802 & ~3u, 258, 400, 200}};
    for (const Size& size : sizes) {
        SCOPED_TRACE(size.width);
        std::vector<U16> samples[2];
        const U32 formats[] = {PIXEL_BAYER_RG12P, PIXEL_BAYER_RG16};
        for (U32 f = 0; f < 2; f++) {
            // A known sample set: the ramp at exposure 10000 and gain 0 with black 0 is i mod 4096
            SceneHarness h(2);
            h.setScene("ramp");
            h.setUp12(formats[f], size.width, size.height, false);
            ASSERT_EQ(h.write(Addr::OFFSETX, size.offsetX).status(), STATUS_SUCCESS);
            ASSERT_EQ(h.write(Addr::OFFSETY, size.offsetY).status(), STATUS_SUCCESS);
            ASSERT_EQ(h.write(BLACK_LEVEL_ADDRESS, 0).status(), STATUS_SUCCESS);
            ASSERT_EQ(h.write(GAIN_ADDRESS, 0).status(), STATUS_SUCCESS);
            ASSERT_EQ(h.write(Addr::EXPOSURE_TIME, 10000).status(), STATUS_SUCCESS);
            h.setUpStream();
            h.start();
            h.run(1);
            const Frame& frame = h.frames[0];
            ASSERT_EQ(frame.payload.size(), imageBytesOf(formats[f], size.width, size.height));
            bool four = false;
            samples[f] = unpack(formats[f], frame.payload.data(), size.width, size.height, &four);
            if (formats[f] == PIXEL_BAYER_RG16) {
                EXPECT_TRUE(four);  // p x 16 + 4
            }
            ASSERT_EQ(samples[f].size(), static_cast<size_t>(size.width) * size.height);
            size_t wrong = 0;
            for (size_t i = 0; i < samples[f].size(); i++) {
                wrong += (samples[f][i] == (i % 4096)) ? 0 : 1;
            }
            EXPECT_EQ(wrong, 0u) << "format " << std::hex << formats[f];
        }
        EXPECT_EQ(samples[0], samples[1]);
    }
    // The default scene: both formats hold the same samples, and BayerRG16 ends in 4
    std::vector<U16> defaults[2];
    const U32 formats[] = {PIXEL_BAYER_RG12P, PIXEL_BAYER_RG16};
    for (U32 f = 0; f < 2; f++) {
        SceneHarness h(2);
        h.setUp12(formats[f], 800, 256, false);
        h.start();
        h.run(1);
        bool four = false;
        defaults[f] = unpack(formats[f], h.frames[0].payload.data(), 800, 256, &four);
        EXPECT_TRUE((formats[f] != PIXEL_BAYER_RG16) || four);
    }
    // The stamp carries the device time, which is the same in both runs of the virtual clock
    EXPECT_EQ(defaults[0], defaults[1]);
    bool varied = false;
    for (size_t i = 1; i < defaults[0].size(); i++) {
        varied = varied || (defaults[0][i] != defaults[0][0]);
    }
    EXPECT_TRUE(varied);
}

TEST(Scene, SetUpFeatures) {
    // Table 11. LUTEnable has no register in the generated register table of this revision (the device description
    // is needed to add it): it is absent here, as the CameraManager SDD section 7 records.
    struct Feature {
        const char* name;
        U32 write;
    };
    const Feature features[] = {
        {"AdcBitDepth", ADC_BIT12},
        {"PixelFormat", PIXEL_BAYER_RG12P},
        {"GammaEnable", 0},
        {"BalanceWhiteAuto", 0},
        {"BalanceRatio", 0},
        {"BalanceRatio[Blue]", 0},
        {"IspEnable", 0},
        {"SharpeningEnable", 0},
        {"ColorTransformationEnable", 0},
        {"SaturationEnable", 0},
        {"BlackLevel", 0},
        {"ExposureAuto", 0},
        {"GainAuto", 0},
        {"Gain", 0},
        {"ChunkModeActive", 1},
        {"ChunkSelector", CHUNK_SELECTOR_GAIN},
        {"ChunkEnable", 1},
        {"TestPattern", 0},
    };
    SceneHarness h;
    // Gain is locked until GainAuto is Off; the order below is that of the set-up table, which unlocks it first
    U32 found = 0;
    for (const Feature& feature : features) {
        SCOPED_TRACE(feature.name);
        U32 address = NO_ADDRESS;
        for (U32 i = 0; i < REG_COUNT; i++) {
            const char* const name = RegisterModel::featureName(REG_DEFS[i].address);
            if ((name != nullptr) && (std::strcmp(name, feature.name) == 0) && (address == NO_ADDRESS)) {
                address = REG_DEFS[i].address;
            }
        }
        ASSERT_NE(address, NO_ADDRESS);
        found++;
        // Power-up value: that of the reference camera's register snapshot
        const Ack powerUp = h.read(address);
        ASSERT_EQ(powerUp.status(), STATUS_SUCCESS);
        U32 offset = POWER_UP_SIZE;
        for (U32 i = 0; i < REG_COUNT; i++) {
            if (REG_DEFS[i].address == address) {
                offset = REG_DEFS[i].powerUpOffset;
            }
        }
        ASSERT_LT(offset, POWER_UP_SIZE);
        EXPECT_EQ(powerUp.value(), static_cast<U32>(loadLe(&POWER_UP[offset], 4)));
        // BalanceRatio and BlackLevel take a value inside their range: the one they hold; the others the set-up value
        const bool keeps = (std::strncmp(feature.name, "BalanceRatio", 12) == 0);
        const U32 value = keeps ? powerUp.value() : feature.write;
        ASSERT_EQ(h.write(address, value).status(), STATUS_SUCCESS);
        EXPECT_EQ(h.readValue(address), value);
    }
    EXPECT_EQ(found, FW_NUM_ARRAY_ELEMENTS(features));
}

TEST(Scene, ChunkPayload) {
    const U32 width = 800;
    const U32 height = 256;
    const U32 image = imageBytesOf(PIXEL_BAYER_RG12P, width, height);
    for (U32 mask = 0; mask < 4; mask++) {
        SCOPED_TRACE(mask);
        const bool exposure = (mask & 1u) != 0;
        const bool gain = (mask & 2u) != 0;
        SceneHarness h;
        h.setUp12(PIXEL_BAYER_RG12P, width, height, false);
        ASSERT_EQ(h.write(CHUNK_MODE_ACTIVE_ADDRESS, 1).status(), STATUS_SUCCESS);
        ASSERT_EQ(h.write(CHUNK_SELECTOR_ADDRESS, CHUNK_SELECTOR_EXPOSURE_TIME).status(), STATUS_SUCCESS);
        EXPECT_EQ(h.readValue(CHUNK_ENABLE_ADDRESS), 0u);  // not enabled at power-up
        ASSERT_EQ(h.write(CHUNK_ENABLE_ADDRESS, exposure ? 1 : 0).status(), STATUS_SUCCESS);
        ASSERT_EQ(h.write(CHUNK_SELECTOR_ADDRESS, CHUNK_SELECTOR_GAIN).status(), STATUS_SUCCESS);
        EXPECT_EQ(h.readValue(CHUNK_ENABLE_ADDRESS), 0u);
        ASSERT_EQ(h.write(CHUNK_ENABLE_ADDRESS, gain ? 1 : 0).status(), STATUS_SUCCESS);
        // ChunkEnable shows the selected chunk
        ASSERT_EQ(h.write(CHUNK_SELECTOR_ADDRESS, CHUNK_SELECTOR_EXPOSURE_TIME).status(), STATUS_SUCCESS);
        EXPECT_EQ(h.readValue(CHUNK_ENABLE_ADDRESS), exposure ? 1u : 0u);
        const U32 expected = image + 20 + (exposure ? 12 : 0) + (gain ? 12 : 0);
        EXPECT_EQ(h.readValue(Addr::PAYLOAD_SIZE), expected);
        h.setUpStream();
        h.start();
        h.run(2);
        for (const Frame& frame : h.frames) {
            EXPECT_EQ(loadLe(&frame.leader[18], 2), 0x4001u);
            ASSERT_EQ(frame.payload.size(), expected);
            EXPECT_EQ(frame.validPayload(), expected);
            const std::vector<Chunk> chunks = chunksOf(frame.payload, image);
            std::vector<U32> ids;
            for (const Chunk& chunk : chunks) {
                ids.push_back(chunk.id);
            }
            std::vector<U32> order = {ID_IMAGE};
            if (exposure) {
                order.push_back(ID_EXPOSURE);
            }
            if (gain) {
                order.push_back(ID_GAIN);
            }
            order.push_back(ID_CRC);
            EXPECT_EQ(ids, order);
            // CRC chunk: the 32-bit CRC of the image
            const uLong crc = ::crc32(::crc32(0L, Z_NULL, 0), frame.payload.data(), image);
            EXPECT_EQ(chunkValue(chunks, ID_CRC), static_cast<U32>(crc));
        }
    }
    // The image and CRC chunks cannot be switched off
    SceneHarness locked;
    ASSERT_EQ(locked.write(CHUNK_SELECTOR_ADDRESS, CHUNK_SELECTOR_CRC).status(), STATUS_SUCCESS);
    EXPECT_EQ(locked.readValue(CHUNK_ENABLE_ADDRESS), 1u);
    EXPECT_NE(locked.write(CHUNK_ENABLE_ADDRESS, 0).status(), STATUS_SUCCESS);
    EXPECT_EQ(locked.readValue(CHUNK_ENABLE_ADDRESS), 1u);
    // Full size with both chunks: the size of the SDD
    SceneHarness full;
    full.setUp12(PIXEL_BAYER_RG12P, SENSOR_WIDTH_PIXELS, SENSOR_HEIGHT_PIXELS);
    EXPECT_EQ(full.readValue(Addr::PAYLOAD_SIZE), 36708044u);
    // Chunk mode off: none is sent
    SceneHarness off;
    off.setUp12(PIXEL_BAYER_RG12P, width, height, false);
    EXPECT_EQ(off.readValue(Addr::PAYLOAD_SIZE), image);
    off.start();
    off.run(1);
    EXPECT_EQ(off.frames[0].payload.size(), image);
    EXPECT_EQ(off.frames[0].validPayload(), image);
    EXPECT_EQ(loadLe(&off.frames[0].leader[18], 2), 1u);
}

TEST(Scene, ChunkValues) {
    SceneHarness h;
    h.setScene("flat_5000");
    h.setUp12(PIXEL_BAYER_RG12P, 800, 256);
    const U32 image = imageBytesOf(PIXEL_BAYER_RG12P, 800, 256);
    ASSERT_EQ(h.write(Addr::EXPOSURE_TIME, 3000).status(), STATUS_SUCCESS);
    ASSERT_EQ(h.write(GAIN_ADDRESS, 2721).status(), STATUS_SUCCESS);
    h.start();
    h.run(2);
    // A write while acquiring: in the chunks of a later image, each image holding what was applied to it
    ASSERT_EQ(h.write(Addr::EXPOSURE_TIME, 7000).status(), STATUS_SUCCESS);
    ASSERT_EQ(h.write(GAIN_ADDRESS, 5442u).status(), STATUS_SUCCESS);
    h.run(8);
    bool sawNew = false;
    for (size_t i = 0; i < h.frames.size(); i++) {
        const std::vector<Chunk> chunks = chunksOf(h.frames[i].payload, image);
        const U32 exposure = chunkValue(chunks, ID_EXPOSURE);
        const I32 gain = static_cast<I32>(chunkValue(chunks, ID_GAIN));
        if (i < 2) {
            EXPECT_EQ(exposure, 3000u);
            EXPECT_EQ(gain, 2721);
        }
        EXPECT_TRUE(((exposure == 3000u) && (gain == 2721)) || ((exposure == 7000u) && (gain == 5442))) << i;
        sawNew = sawNew || (exposure == 7000u);
        // The samples are those of the applied values
        const std::vector<U16> samples = unpack(PIXEL_BAYER_RG12P, h.frames[i].payload.data(), 800, 256);
        const U16 expected = flatOf(static_cast<F64>(h.core.registers().blackSample()), exposure, gain, 5000.0);
        EXPECT_EQ(samples.front(), expected) << i;
        EXPECT_EQ(samples.back(), expected) << i;
    }
    EXPECT_TRUE(sawNew);
    EXPECT_EQ(chunkValue(chunksOf(h.frames.back().payload, image), ID_EXPOSURE), 7000u);
}

TEST(Scene, ExposureLag) {
    const U32 image = imageBytesOf(PIXEL_BAYER_RG12P, 800, 256);
    for (U32 feature = 0; feature < 2; feature++) {
        SCOPED_TRACE(feature);
        const bool isGain = feature == 1;
        const U32 address = isGain ? GAIN_ADDRESS : static_cast<U32>(Addr::EXPOSURE_TIME);
        const U32 id = isGain ? ID_GAIN : ID_EXPOSURE;
        const U32 before = isGain ? 0u : 2000u;
        const U32 after = isGain ? 5442u : 4000u;
        SceneHarness h;
        h.setScene("flat_10000");
        h.setUp12(PIXEL_BAYER_RG12P, 800, 256);
        ASSERT_EQ(h.write(Addr::EXPOSURE_TIME, 2000).status(), STATUS_SUCCESS);
        ASSERT_EQ(h.write(GAIN_ADDRESS, 0).status(), STATUS_SUCCESS);
        // A write before AcquisitionStart is in image 0
        ASSERT_EQ(h.write(address, before).status(), STATUS_SUCCESS);
        h.start();
        const U64 periodNs = h.core.registers().framePeriodNs();
        // Take images one at a time; write between image n and n + 1 (n = 2): after the leader of image 2 left
        // and before image 3 starts
        for (U32 i = 0; (i < 400) && (h.frames.size() < 3); i++) {
            h.advanceDraining(periodNs / 16);
        }
        ASSERT_EQ(h.frames.size(), 3u);
        ASSERT_EQ(h.write(address, after).status(), STATUS_SUCCESS);
        // The register reads the value written at once
        EXPECT_EQ(h.readValue(address), after);
        h.run(7);
        const F64 black = static_cast<F64>(h.core.registers().blackSample());
        for (size_t i = 0; i < h.frames.size(); i++) {
            ASSERT_EQ(h.frames[i].blockId(), i);
            const U32 value = chunkValue(chunksOf(h.frames[i].payload, image), id);
            const std::vector<U16> samples = unpack(PIXEL_BAYER_RG12P, h.frames[i].payload.data(), 800, 256);
            // Images 0 to 3 carry the earlier value: image 3 is the first that started after the write, image 4
            // the second
            const U32 expected = (i >= 4) ? after : before;
            EXPECT_EQ(value, expected) << "image " << i;
            const U16 sample = isGain ? flatOf(black, 2000.0, static_cast<I32>(expected), 10000.0)
                                      : flatOf(black, static_cast<F64>(expected), 0, 10000.0);
            EXPECT_EQ(samples[0], sample) << "image " << i;
            EXPECT_EQ(samples[samples.size() / 2], sample) << "image " << i;
        }
        // The two values give different samples, so the lag shows in the pixels
        EXPECT_NE(flatOf(black, 2000.0, 0, 10000.0),
                  isGain ? flatOf(black, 2000.0, 5442, 10000.0) : flatOf(black, 4000.0, 0, 10000.0));
    }
}

TEST(Scene, ExposureLagBurst) {
    // Four writes can wait for their image; with more the newest takes the place of the one before it
    const U32 image = imageBytesOf(PIXEL_BAYER_RG12P, 800, 256);
    const U32 counts[] = {LAG_QUEUE_DEPTH, LAG_QUEUE_DEPTH + 1, LAG_QUEUE_DEPTH + 3};
    for (const U32 count : counts) {
        SCOPED_TRACE(count);
        SceneHarness h;
        h.setScene("flat_10000");
        h.setUp12(PIXEL_BAYER_RG12P, 800, 256);
        ASSERT_EQ(h.write(Addr::EXPOSURE_TIME, 2000).status(), STATUS_SUCCESS);
        h.start();
        const U64 periodNs = h.core.registers().framePeriodNs();
        for (U32 i = 0; (i < 400) && (h.frames.size() < 3); i++) {
            h.advanceDraining(periodNs / 16);
        }
        ASSERT_EQ(h.frames.size(), 3u);
        // Between image 2 and image 3: `count` writes, the last one 3000 + 100 * count
        U32 last = 0;
        for (U32 w = 1; w <= count; w++) {
            last = 3000 + (100 * w);
            ASSERT_EQ(h.write(Addr::EXPOSURE_TIME, last).status(), STATUS_SUCCESS);
        }
        h.run(7);
        for (size_t i = 0; i < h.frames.size(); i++) {
            const U32 value = chunkValue(chunksOf(h.frames[i].payload, image), ID_EXPOSURE);
            EXPECT_EQ(value, (i >= 4) ? last : 2000u) << "image " << i;
        }
    }
}

TEST(Scene, ExposureLagOverflow) {
    // Three writes after image 2 and two after image 3: five wait, one more than can. The fifth takes the place
    // of the fourth; the three of the first interval keep their turn
    const U32 image = imageBytesOf(PIXEL_BAYER_RG12P, 800, 256);
    SceneHarness h;
    h.setScene("flat_10000");
    h.setUp12(PIXEL_BAYER_RG12P, 800, 256);
    ASSERT_EQ(h.write(Addr::EXPOSURE_TIME, 2000).status(), STATUS_SUCCESS);
    h.start();
    const U64 periodNs = h.core.registers().framePeriodNs();
    const auto until = [&h, periodNs](size_t frames) {
        for (U32 i = 0; (i < 400) && (h.frames.size() < frames); i++) {
            h.advanceDraining(periodNs / 16);
        }
        return h.frames.size() == frames;
    };
    ASSERT_TRUE(until(3));
    ASSERT_EQ(h.write(Addr::EXPOSURE_TIME, 3100).status(), STATUS_SUCCESS);
    ASSERT_EQ(h.write(Addr::EXPOSURE_TIME, 3200).status(), STATUS_SUCCESS);
    ASSERT_EQ(h.write(Addr::EXPOSURE_TIME, 3300).status(), STATUS_SUCCESS);
    ASSERT_TRUE(until(4));
    ASSERT_EQ(h.write(Addr::EXPOSURE_TIME, 3400).status(), STATUS_SUCCESS);
    ASSERT_EQ(h.write(Addr::EXPOSURE_TIME, 3500).status(), STATUS_SUCCESS);
    h.run(8);
    // Images 0 to 3 the value before; image 4 the last write of the first interval; image 5 on the last of all
    const U32 expected[] = {2000, 2000, 2000, 2000, 3300, 3500, 3500, 3500};
    ASSERT_EQ(h.frames.size(), FW_NUM_ARRAY_ELEMENTS(expected));
    for (size_t i = 0; i < h.frames.size(); i++) {
        EXPECT_EQ(chunkValue(chunksOf(h.frames[i].payload, image), ID_EXPOSURE), expected[i]) << "image " << i;
    }
}

TEST(Scene, ExposureLagRestart) {
    // Writes still waiting at AcquisitionStop, one of them an image older than the other, do not wait in the next
    // acquisition: all of its images have the value last written
    const U32 image = imageBytesOf(PIXEL_BAYER_RG12P, 800, 256);
    SceneHarness h;
    h.setScene("flat_10000");
    h.setUp12(PIXEL_BAYER_RG12P, 800, 256);
    ASSERT_EQ(h.write(Addr::EXPOSURE_TIME, 2000).status(), STATUS_SUCCESS);
    ASSERT_EQ(h.write(GAIN_ADDRESS, 2721).status(), STATUS_SUCCESS);
    h.start();
    const U64 periodNs = h.core.registers().framePeriodNs();
    const auto until = [&h, periodNs](size_t frames) {
        for (U32 i = 0; (i < 400) && (h.frames.size() < frames); i++) {
            h.advanceDraining(periodNs / 16);
        }
        return h.frames.size() == frames;
    };
    ASSERT_TRUE(until(3));
    ASSERT_EQ(h.write(Addr::EXPOSURE_TIME, 4000).status(), STATUS_SUCCESS);
    ASSERT_EQ(h.write(GAIN_ADDRESS, 5442).status(), STATUS_SUCCESS);
    ASSERT_TRUE(until(4));
    ASSERT_EQ(h.write(Addr::EXPOSURE_TIME, 5000).status(), STATUS_SUCCESS);
    ASSERT_EQ(h.write(GAIN_ADDRESS, 8163).status(), STATUS_SUCCESS);
    ASSERT_EQ(h.write(Addr::ACQUISITION_STOP, 1).status(), STATUS_SUCCESS);
    for (U32 i = 0; i < 32; i++) {
        h.advanceDraining(periodNs / 4);
    }
    const size_t before = h.frames.size();
    for (size_t i = 0; i < before; i++) {
        EXPECT_EQ(chunkValue(chunksOf(h.frames[i].payload, image), ID_EXPOSURE), 2000u) << "image " << i;
        EXPECT_EQ(chunkValue(chunksOf(h.frames[i].payload, image), ID_GAIN), 2721u) << "image " << i;
    }
    h.start();
    h.run(before + 4);
    for (size_t i = before; i < h.frames.size(); i++) {
        EXPECT_EQ(chunkValue(chunksOf(h.frames[i].payload, image), ID_EXPOSURE), 5000u) << "image " << i;
        EXPECT_EQ(chunkValue(chunksOf(h.frames[i].payload, image), ID_GAIN), 8163u) << "image " << i;
    }
}

TEST(Scene, SceneValues) {
    const U32 width = 256;
    const U32 height = 64;  // 16384 samples: four ramps
    const U32 exposures[] = {10000, 2500};
    const I32 gains[] = {0, 16327};  // 0 dB and 6 dB
    const U32 formats[] = {PIXEL_BAYER_RG12P, PIXEL_BAYER_RG16};
    for (const U32 format : formats) {
        for (const U32 exposure : exposures) {
            for (const I32 gain : gains) {
                SCOPED_TRACE(testing::Message()
                             << std::hex << format << std::dec << " E " << exposure << " gain " << gain);
                const char* const scenes[] = {"ramp", "flat_10000", "flat_2500", "flat_100", "noise"};
                for (const char* scene : scenes) {
                    SCOPED_TRACE(scene);
                    SceneHarness h(3);
                    h.setScene(scene);
                    h.setUp12(format, width, height);
                    ASSERT_EQ(h.write(BLACK_LEVEL_ADDRESS, blackHalfPercent(h)).status(), STATUS_SUCCESS);
                    ASSERT_EQ(h.write(Addr::EXPOSURE_TIME, exposure).status(), STATUS_SUCCESS);
                    ASSERT_EQ(h.write(GAIN_ADDRESS, static_cast<U32>(gain)).status(), STATUS_SUCCESS);
                    h.start();
                    h.run(2);
                    const F64 black = 20.0;  // 4095 x 0.5 / 100, rounded
                    EXPECT_EQ(h.core.registers().blackSample(), 20u);
                    const std::vector<U16> samples = unpack(format, h.frames[0].payload.data(), width, height);
                    size_t wrong = 0;
                    if (std::strcmp(scene, "ramp") == 0) {
                        for (size_t i = 0; i < samples.size(); i++) {
                            wrong += (samples[i] == rampOf(black, i, exposure, gain)) ? 0 : 1;
                        }
                        if ((exposure == 10000) && (gain == 0)) {
                            // Every value 0 to 4095 occurs
                            std::vector<bool> seen(4096, false);
                            for (const U16 sample : samples) {
                                seen[sample] = true;
                            }
                            EXPECT_EQ(std::count(seen.begin(), seen.end(), true), 4096);
                        }
                    } else if (std::strncmp(scene, "flat_", 5) == 0) {
                        const F64 x = std::atof(&scene[5]);
                        const U16 value = flatOf(black, exposure, gain, x);
                        for (const U16 sample : samples) {
                            wrong += (sample == value) ? 0 : 1;
                        }
                        if ((static_cast<U32>(x) == exposure) && (gain == 0)) {
                            EXPECT_EQ(value, 3694u);  // 20 + 3673.5, rounded
                        }
                        if (x == 100.0) {
                            EXPECT_EQ(value, 4095u);  // limited
                        }
                    } else {
                        // noise: 12-bit, the same for the same slot and block ID, another for another block
                        const std::vector<U16> next = unpack(format, h.frames[1].payload.data(), width, height);
                        EXPECT_NE(samples, next);
                        U64 sum = 0;
                        U16 most = 0;
                        U16 least = 4095;
                        for (const U16 sample : samples) {
                            wrong += (sample <= 4095) ? 0 : 1;
                            sum += sample;
                            most = (sample > most) ? sample : most;
                            least = (sample < least) ? sample : least;
                        }
                        const F64 mean = static_cast<F64>(sum) / static_cast<F64>(samples.size());
                        // Uniform on 0 to 4095: mean 2047.5, standard deviation of the mean of 16384 samples 9.2
                        EXPECT_NEAR(mean, 2047.5, 60.0);
                        EXPECT_GT(most, 4000);
                        EXPECT_LT(least, 95);
                        // Each of the twelve bits is set in about half the samples, at both positions of a packed
                        // pair: 8192 samples a position, standard deviation 45
                        for (U32 position = 0; position < 2; position++) {
                            for (U32 bit = 0; bit < 12; bit++) {
                                U32 set = 0;
                                for (size_t i = position; i < samples.size(); i += 2) {
                                    set += (samples[i] >> bit) & 1u;
                                }
                                EXPECT_NEAR(static_cast<F64>(set), static_cast<F64>(samples.size()) / 4.0, 300.0)
                                    << "position " << position << " bit " << bit;
                            }
                        }
                        SceneHarness again(3);
                        again.setScene(scene);
                        again.setUp12(format, width, height);
                        again.start();
                        again.run(1);
                        EXPECT_EQ(unpack(format, again.frames[0].payload.data(), width, height), samples);
                        SceneHarness otherSlot(4);
                        otherSlot.setScene(scene);
                        otherSlot.setUp12(format, width, height);
                        otherSlot.start();
                        otherSlot.run(1);
                        EXPECT_NE(unpack(format, otherSlot.frames[0].payload.data(), width, height), samples);
                    }
                    EXPECT_EQ(wrong, 0u);
                }
            }
        }
    }
}

TEST(Scene, SceneFile) {
    const U32 width = 800;
    const U32 height = 256;
    const U32 image = imageBytesOf(PIXEL_BAYER_RG12P, width, height);
    SceneHarness h;
    h.setUp12(PIXEL_BAYER_RG12P, width, height);
    ASSERT_EQ(h.write(Addr::EXPOSURE_TIME, 5000).status(), STATUS_SUCCESS);
    ASSERT_EQ(h.write(GAIN_ADDRESS, 0).status(), STATUS_SUCCESS);
    h.start();
    const F64 black = static_cast<F64>(h.core.registers().blackSample());
    const U16 flat = flatOf(black, 5000.0, 0, 5000.0);
    struct Step {
        const char* name;  //!< nullptr: no file
        bool isFlat;
        const char* logged;
    };
    const Step steps[] = {
        {nullptr, false, "default"},         {"flat_5000", true, "flat_5000"}, {"", false, "default"},
        {"flat_5000\n", true, "flat_5000"},  {"sunset", false, "default"},     {"flat_0", false, "default"},
        {"flat_30000001", false, "default"}, {"flat_5000", true, "flat_5000"}, {"flat_50x0", false, "default"},
        {"flat_", false, "default"},         {"FLAT_5000", false, "default"},
    };
    size_t taken = 0;
    for (const Step& step : steps) {
        SCOPED_TRACE(step.name == nullptr ? "(no file)" : step.name);
        h.haveScene = step.name != nullptr;
        h.scene = (step.name == nullptr) ? "" : step.name;
        // The scene is read when an image starts: the second image from here is sure to have started after the change
        h.run(taken + 2);
        taken = h.frames.size();
        const Frame& frame = h.frames.back();
        const std::vector<U16> samples = unpack(PIXEL_BAYER_RG12P, frame.payload.data(), width, height);
        bool allFlat = true;
        for (const U16 sample : samples) {
            allFlat = allFlat && (sample == flat);
        }
        EXPECT_EQ(allFlat, step.isFlat);
        ASSERT_EQ(frame.payload.size(), image + 44);
        // The scene of the image is in its log line
        char needle[64];
        (void)::snprintf(needle, sizeof needle, "IMAGE %llu ", static_cast<unsigned long long>(frame.blockId()));
        bool logged = false;
        for (const std::string& line : h.log) {
            if (line.find(needle) == 0) {
                logged = true;
                EXPECT_EQ(line.substr(line.rfind(' ') + 1), step.logged) << line;
            }
        }
        EXPECT_TRUE(logged);
    }
    // A scene in an 8-bit format gives default
    SceneHarness eight;
    eight.setScene("flat_5000");
    eight.setSize(PIXEL_BAYER_RG8, width, height);
    eight.setUpStream();
    eight.start();
    eight.run(1);
    SceneHarness plain;
    plain.setSize(PIXEL_BAYER_RG8, width, height);
    plain.setUpStream();
    plain.start();
    plain.run(1);
    EXPECT_EQ(eight.frames[0].payload, plain.frames[0].payload);
    EXPECT_EQ(eight.logCount(" default"), 1u);
}

TEST(Scene, ImageLog) {
    SceneHarness h;
    h.setScene("ramp");
    h.setUp12(PIXEL_BAYER_RG12P, 800, 256);
    const U32 writesBefore = h.logCount("WRITE ");
    ASSERT_EQ(h.write(Addr::EXPOSURE_TIME, 4321).status(), STATUS_SUCCESS);
    ASSERT_EQ(h.write(GAIN_ADDRESS, 1234).status(), STATUS_SUCCESS);
    EXPECT_EQ(h.logCount("WRITE "), writesBefore + 2);
    EXPECT_EQ(h.logCount("WRITE ExposureTime 4321 "), 1u);
    EXPECT_EQ(h.logCount("WRITE Gain 1234 "), 1u);
    // A refused write has no WRITE line
    EXPECT_NE(h.write(Addr::EXPOSURE_TIME, 1).status(), STATUS_SUCCESS);
    EXPECT_EQ(h.logCount("WRITE "), writesBefore + 2);
    h.start();
    h.run(4);
    h.setScene("noise");
    h.run(8);
    EXPECT_EQ(h.logCount("IMAGE "), static_cast<U32>(h.frames.size()));
    for (const Frame& frame : h.frames) {
        std::vector<U8> received = frame.leader;
        received.insert(received.end(), frame.payload.begin(), frame.payload.end());
        received.insert(received.end(), frame.trailer.begin(), frame.trailer.end());
        // What the core told its sink is what the client received
        ASSERT_EQ(h.sent.count(frame.blockId()), 1u);
        EXPECT_EQ(h.sent[frame.blockId()], received);
        const std::string hash = sha256(received);
        char start[128];
        (void)::snprintf(start, sizeof start, "IMAGE %llu %s 4321 1234 ",
                         static_cast<unsigned long long>(frame.blockId()), hash.c_str());
        U32 lines = 0;
        for (const std::string& line : h.log) {
            if (line.find(start) == 0) {
                lines++;
                const std::string scene = line.substr(std::strlen(start));
                EXPECT_TRUE((scene == "ramp") || (scene == "noise")) << line;
            }
        }
        EXPECT_EQ(lines, 1u) << "block " << frame.blockId();
    }
    EXPECT_EQ(h.logCount(" noise"), h.logCount("IMAGE ") - h.logCount(" ramp"));
    EXPECT_GE(h.logCount(" noise"), 2u);
    // Without the hash (--no-image-hash) the line holds "-" in its place, and the bytes sent are the same
    const U32 imagesBefore = h.logCount("IMAGE ");
    h.core.setImageHash(false);
    h.run(h.frames.size() + 4);
    EXPECT_EQ(h.logCount(" - 4321 1234 noise"), h.logCount("IMAGE ") - imagesBefore);
    EXPECT_GE(h.logCount(" - 4321 1234 noise"), 3u);
    EXPECT_EQ(h.sent.size(), h.frames.size());
}

TEST(Scene, ExposureLimits) {
    struct Depth {
        U32 adc;
        U32 least;
        U32 most;
    };
    const Depth depths[] = {{ADC_BIT_DEPTH_BIT8, 16, 30000003}, {ADC_BIT12, 23, 30000010}};
    for (const Depth& depth : depths) {
        SCOPED_TRACE(depth.adc);
        SceneHarness h;
        ASSERT_EQ(h.write(Addr::ADC_BIT_DEPTH, depth.adc).status(), STATUS_SUCCESS);
        ASSERT_EQ(h.write(EXPOSURE_AUTO, 0).status(), STATUS_SUCCESS);
        EXPECT_EQ(h.readValue(Addr::EXPOSURE_TIME_MIN), depth.least);
        EXPECT_EQ(h.readValue(Addr::EXPOSURE_TIME_MAX), depth.most);
        ASSERT_EQ(h.write(Addr::EXPOSURE_TIME, depth.least).status(), STATUS_SUCCESS);
        EXPECT_EQ(h.readValue(Addr::EXPOSURE_TIME), depth.least);
        EXPECT_EQ(h.write(Addr::EXPOSURE_TIME, depth.least - 1).status(), STATUS_INVALID_PARAMETER);
        EXPECT_EQ(h.readValue(Addr::EXPOSURE_TIME), depth.least);
        ASSERT_EQ(h.write(Addr::EXPOSURE_TIME, depth.most).status(), STATUS_SUCCESS);
        EXPECT_EQ(h.readValue(Addr::EXPOSURE_TIME), depth.most);
        EXPECT_EQ(h.write(Addr::EXPOSURE_TIME, depth.most + 1).status(), STATUS_INVALID_PARAMETER);
        EXPECT_EQ(h.readValue(Addr::EXPOSURE_TIME), depth.most);
    }
}

}  // namespace Test
}  // namespace CamSim
}  // namespace Blackfly
