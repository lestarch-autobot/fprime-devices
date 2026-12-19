// ======================================================================
// \title  ImageRenderer.cpp
// \brief  Image of one simulated camera: a function of the Table 5 values
// ======================================================================
#include "Blackfly/CameraSimulator/ImageRenderer.hpp"
#include <Fw/Types/Assert.hpp>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "Blackfly/CameraSimulator/Mascots.hpp"
#include "Blackfly/CameraSimulator/RegisterModel.hpp"
#include "Blackfly/CameraSimulator/StampFont.hpp"

namespace Blackfly {
namespace CamSim {

namespace {

const U32 GROUP_PIXELS = 4;         // rows are drawn in groups of four pixels: 5 bytes in BayerRG10p
const U32 DOT_MIN = 10;
const U32 DOT_MAX = 32;
const U32 DOT_WIDTH_DIVISOR = 80;
const U32 MASCOT_HEIGHT_DIVISOR = 4;  // the mascot is a quarter of the image height
const U32 NO_ROW = 0xFFFFFFFFu;
const U64 INDEX_MODULUS = 1000000000ull;
const U64 NS_PER_MS = 1000000ull;
const U64 MS_PER_S = 1000ull;
const U64 SECONDS_MODULUS = 10000000ull;  // seven digits of seconds
const U64 MASCOT_SWEEP_MS = 10000ull;      // one crossing of the image
const U64 MASCOT_STEPS = 16ull;            // vertical places
const F64 GAIN_DB_PER_COUNT = 0.0003674682564086914;  // Gain register to dB, as the register table
const F64 FLAT_SIGNAL = 3673.5;            // flat scene: signal above black at an exposure of X
const F64 RAMP_EXPOSURE_US = 10000.0;      // ramp scene: exposure at which every value occurs
const F64 SAMPLE_LIMIT = 4094.5;           // values from here are 4095
const U32 RG16_LOW_BITS = 4;               // the low four bits of a BayerRG16 sample on the reference camera
const U64 NOISE_SEED = 0x424C41434B464C59ull;

U32 periodOf(U32 slot) {
    return 96 + 16 * slot;
}

U32 distance(U32 a, U32 b) {
    return (a > b) ? (a - b) : (b - a);
}

const StampGlyph& glyphOf(char character) {
    const U32 count = FW_NUM_ARRAY_ELEMENTS(STAMP_FONT);
    for (U32 i = 0; i < count; i++) {
        if (STAMP_FONT[i].character == character) {
            return STAMP_FONT[i];
        }
    }
    return STAMP_FONT[count - 1];  // space
}

}  // namespace

ImageRenderer::ImageRenderer() : m_image(nullptr), m_slot(0), m_valid(false), m_stampRowIndex(NO_ROW), m_flatValid(false), m_flatSample(0) {
    (void)::memset(this->m_ramp, 0, sizeof this->m_ramp);
    (void)::memset(&this->m_last, 0, sizeof this->m_last);
    (void)::memset(&this->m_lastMascot, 0, sizeof this->m_lastMascot);
    (void)::memset(this->m_tile, 0, sizeof this->m_tile);
    (void)::memset(this->m_line, 0, sizeof this->m_line);
    (void)::memset(this->m_stampRow, 0, sizeof this->m_stampRow);
    (void)::memset(this->m_text, 0, sizeof this->m_text);
    (void)::memset(this->m_mascot, 0, sizeof this->m_mascot);
    (void)::memset(this->m_value, 0, sizeof this->m_value);
    (void)::memset(this->m_grey, 0, sizeof this->m_grey);
}

void ImageRenderer::init(U32 slot, U8* image) {
    FW_ASSERT(image != nullptr);
    FW_ASSERT(slot < SLOT_COUNT, static_cast<FwAssertArgType>(slot));
    this->m_image = image;
    this->m_slot = slot;
    this->m_valid = false;
    for (U32 row = 0; row < MASCOT_CELLS; row++) {
        U16 bits = 0;
        for (U32 column = 0; column < MASCOT_CELLS; column++) {
            bits = static_cast<U16>((bits << 1) | ((MASCOTS[slot][row][column] == '#') ? 1u : 0u));
        }
        this->m_mascot[row] = bits;
    }
    for (U32 ink = 0; ink < INK_COUNT; ink++) {
        inkColour(slot, static_cast<Ink>(ink), this->m_value[ink]);
        this->m_grey[ink] =
            static_cast<U8>((77u * this->m_value[ink][0] + 150u * this->m_value[ink][1] + 29u * this->m_value[ink][2]) >> 8);
    }
    this->buildTile();
}

void ImageRenderer::inkColour(U32 slot, Ink ink, U8 rgb[3]) {
    FW_ASSERT(slot < SLOT_COUNT, static_cast<FwAssertArgType>(slot));
    FW_ASSERT(rgb != nullptr);
    // Every channel of every background colour differs between slots, so two slots differ
    // in each pixel format, not only in colour.
    switch (ink) {
        case INK_BACK_A:
            rgb[0] = static_cast<U8>(40 + 10 * slot);
            rgb[1] = static_cast<U8>(150 - 9 * slot);
            rgb[2] = static_cast<U8>(60 + 12 * slot);
            break;
        case INK_BACK_B:
            rgb[0] = static_cast<U8>(245 - 9 * slot);
            // slots 10 and 11 fall between the steps of the others, below 255
            rgb[1] = static_cast<U8>((slot < 10) ? (160 + 10 * slot) : (155 + 10 * (slot - 10)));
            rgb[2] = static_cast<U8>(254 - 8 * slot);
            break;
        case INK_MASCOT:
            rgb[0] = 255;
            rgb[1] = static_cast<U8>(20 + 2 * slot);
            rgb[2] = static_cast<U8>(10 + slot);
            break;
        case INK_STAMP_DARK:
            rgb[0] = 0;
            rgb[1] = 0;
            rgb[2] = 0;
            break;
        default:
            rgb[0] = 255;
            rgb[1] = 255;
            rgb[2] = 255;
            break;
    }
}

ImageRenderer::Ink ImageRenderer::backgroundInk(U32 slot, U32 sensorX, U32 sensorY) {
    const U32 period = periodOf(slot);
    FW_ASSERT(period >= 2, static_cast<FwAssertArgType>(period));
    const U32 half = period / 2;
    const U32 u = sensorX % period;
    const U32 v = sensorY % period;
    const U32 du = distance(u, half);
    const U32 dv = distance(v, half);
    bool on = false;
    switch (slot) {
        case 0:  // diagonal stripes
            on = ((u + v) % period) < half;
            break;
        case 1:  // rings
            on = (((du * du + dv * dv) * 64) / (period * period)) % 2 == 0;
            break;
        case 2:  // checkerboard
            on = (u < half) != (v < half);
            break;
        case 3:  // horizontal bars
            on = v < half;
            break;
        case 4:  // dots
            on = (du * du + dv * dv) * 10 < period * period;
            break;
        case 5:  // vertical bars
            on = u < half;
            break;
        case 6:  // waves
            on = ((v + (2 * u * (period - u)) / period) % period) < half;
            break;
        case 7:  // diamonds
            on = (du + dv) < half;
            break;
        case 8:  // zigzag
            on = ((v + du) % period) < half;
            break;
        case 9:  // bricks: mortar lines
            on = ((v % half) < period / 8) || (((u + ((v < half) ? 0 : half)) % period) < period / 8);
            break;
        case 10:  // crosses
            on = ((du < period / 8) && (dv < (3 * period) / 8)) || ((dv < period / 8) && (du < (3 * period) / 8));
            break;
        default:  // sawtooth
            on = (u % half) < (v % half);
            break;
    }
    return on ? INK_BACK_B : INK_BACK_A;
}

void ImageRenderer::buildTile() {
    const U32 period = periodOf(this->m_slot);
    FW_ASSERT(period <= MAX_PERIOD, static_cast<FwAssertArgType>(period));
    for (U32 v = 0; v < period; v++) {
        for (U32 u = 0; u < period; u++) {
            this->m_tile[v * period + u] = backgroundInk(this->m_slot, u, v);
        }
    }
}

U32 ImageRenderer::stampDot(U32 width) {
    const U32 dot = width / DOT_WIDTH_DIVISOR;
    return FW_MAX(DOT_MIN, FW_MIN(dot, DOT_MAX));
}

ImageRect ImageRenderer::stampBox(U32 width, U32 height) {
    const U32 dot = stampDot(width);
    ImageRect box;
    box.x0 = 0;
    box.y0 = 0;
    box.x1 = FW_MIN(width, STAMP_COLUMNS * FONT_CELL_COLUMNS * dot + 2 * STAMP_MARGIN);
    box.y1 = FW_MIN(height, STAMP_LINES * FONT_CELL_ROWS * dot + 2 * STAMP_MARGIN);
    return box;
}

ImageRect ImageRenderer::mascotBox(const ImageParams& params) {
    const U32 cell = FW_MAX(1u, params.height / (MASCOT_HEIGHT_DIVISOR * MASCOT_CELLS));
    const U32 size = cell * MASCOT_CELLS;
    const ImageRect stamp = stampBox(params.width, params.height);
    const U32 roomX = (params.width > size) ? (params.width - size) : 0;
    const U32 roomY = (params.height > size) ? (params.height - size) : 0;
    // The vertical places are below the stamp box whenever the image is high enough for both
    const U32 top = FW_MIN(stamp.y1, roomY);
    // Horizontal: the leader time in whole milliseconds, one crossing per sweep period, then from the left again
    const U64 sweepMs = (params.timestampNs / NS_PER_MS) % MASCOT_SWEEP_MS;
    // Vertical: one step down per block ID, back to the top after the last step
    const U64 step = params.blockId % MASCOT_STEPS;
    ImageRect box;
    box.x0 = static_cast<U32>((sweepMs * (static_cast<U64>(roomX) + 1)) / MASCOT_SWEEP_MS);
    box.y0 = top + static_cast<U32>((step * (roomY - top)) / (MASCOT_STEPS - 1));
    box.x1 = FW_MIN(params.width, box.x0 + size);
    box.y1 = FW_MIN(params.height, box.y0 + size);
    return box;
}

U32 ImageRenderer::bytesPerGroup(U32 pixelFormat) {
    switch (pixelFormat) {
        case PIXEL_MONO8:
        case PIXEL_BAYER_RG8:
            return 4;
        case PIXEL_BAYER_RG10P:
            return 5;
        case PIXEL_BAYER_RG12P:
            return 6;
        case PIXEL_BAYER_RG16:
            return 8;
        default:
            return 12;
    }
}

void ImageRenderer::buildStampText(const ImageParams& params) {
    const U64 milliseconds = params.timestampNs / NS_PER_MS;
    (void)::snprintf(this->m_text[0], sizeof this->m_text[0], "SLOT %u", params.slot);
    (void)::snprintf(this->m_text[1], sizeof this->m_text[1], "IDX %09llu", static_cast<unsigned long long>(params.blockId % INDEX_MODULUS));
    (void)::snprintf(this->m_text[2], sizeof this->m_text[2], "T %07llu.%03llu",
                     static_cast<unsigned long long>((milliseconds / MS_PER_S) % SECONDS_MODULUS),
                     static_cast<unsigned long long>(milliseconds % MS_PER_S));
    this->m_stampRowIndex = NO_ROW;
}

void ImageRenderer::fillLine(const ImageParams& params, U32 y, U32 x0, U32 x1, bool overlays) {
    // Background, in sensor coordinates
    const U32 period = periodOf(this->m_slot);
    const U32 sensorY = params.reverseY ? (MAX_HEIGHT - 1 - (params.offsetY + y)) : (params.offsetY + y);
    const U8* const tileRow = &this->m_tile[(sensorY % period) * period];
    const U32 sensorX = params.reverseX ? (MAX_WIDTH - 1 - (params.offsetX + x0)) : (params.offsetX + x0);
    U32 u = sensorX % period;
    for (U32 x = x0; x < x1; x++) {
        this->m_line[x] = tileRow[u];
        if (params.reverseX) {
            u = (u == 0) ? (period - 1) : (u - 1);
        } else {
            u = (u + 1 == period) ? 0 : (u + 1);
        }
    }
    if (!overlays) {
        return;
    }
    // Mascot, in image coordinates, mirrored with the reverse flags
    const ImageRect mascot = mascotBox(params);
    if ((y >= mascot.y0) && (y < mascot.y1)) {
        const U32 cell = FW_MAX(1u, params.height / (MASCOT_HEIGHT_DIVISOR * MASCOT_CELLS));
        const U32 row = (y - mascot.y0) / cell;
        const U16 bits = this->m_mascot[params.reverseY ? (MASCOT_CELLS - 1 - row) : row];
        const U32 from = FW_MAX(x0, mascot.x0);
        const U32 to = FW_MIN(x1, mascot.x1);
        for (U32 x = from; x < to; x++) {
            const U32 column = (x - mascot.x0) / cell;
            const U32 bit = params.reverseX ? column : (MASCOT_CELLS - 1 - column);
            if (((bits >> bit) & 1u) != 0) {
                this->m_line[x] = INK_MASCOT;
            }
        }
    }
    // Stamp, on top
    const ImageRect stamp = stampBox(params.width, params.height);
    if ((y < stamp.y1) && (x0 < stamp.x1)) {
        const U32 dot = stampDot(params.width);
        // Dot row of this image row; rows in the margin hold no dot
        U32 dotRow = NO_ROW - 1;
        if (y >= STAMP_MARGIN) {
            dotRow = (y - STAMP_MARGIN) / dot;
        }
        if (dotRow != this->m_stampRowIndex) {
            (void)::memset(this->m_stampRow, INK_STAMP_DARK, stamp.x1);
            const U32 line = dotRow / FONT_CELL_ROWS;
            const U32 glyphRow = dotRow % FONT_CELL_ROWS;
            if ((dotRow != NO_ROW - 1) && (line < STAMP_LINES) && (glyphRow < FONT_DOT_ROWS)) {
                for (U32 i = 0; (i < STAMP_COLUMNS) && (this->m_text[line][i] != '\0'); i++) {
                    const U8 bits = glyphOf(this->m_text[line][i]).rows[glyphRow];
                    for (U32 column = 0; column < FONT_DOT_COLUMNS; column++) {
                        const U32 left = STAMP_MARGIN + (i * FONT_CELL_COLUMNS + column) * dot;
                        if ((((bits >> (FONT_DOT_COLUMNS - 1 - column)) & 1u) != 0) && (left < stamp.x1)) {
                            (void)::memset(&this->m_stampRow[left], INK_STAMP_LIGHT, FW_MIN(dot, stamp.x1 - left));
                        }
                    }
                }
            }
            this->m_stampRowIndex = dotRow;
        }
        const U32 to = FW_MIN(x1, stamp.x1);
        (void)::memcpy(&this->m_line[x0], &this->m_stampRow[x0], to - x0);
    }
}

void ImageRenderer::encodeLine(const ImageParams& params, U32 y, U32 x0, U32 x1) {
    const U32 groupBytes = bytesPerGroup(params.pixelFormat);
    U8* out = &this->m_image[(static_cast<U64>(y) * (params.width / GROUP_PIXELS) + x0 / GROUP_PIXELS) * groupBytes];
    const U8* const line = this->m_line;
    const U32 rowPhase = y & 1u;  // BayerRG: even rows R G, odd rows G B
    switch (params.pixelFormat) {
        case PIXEL_MONO8:
            for (U32 x = x0; x < x1; x++) {
                *out++ = this->m_grey[line[x]];
            }
            break;
        case PIXEL_RGB8_PACKED:
            for (U32 x = x0; x < x1; x++) {
                *out++ = this->m_value[line[x]][0];
                *out++ = this->m_value[line[x]][1];
                *out++ = this->m_value[line[x]][2];
            }
            break;
        case PIXEL_BAYER_RG8:
            for (U32 x = x0; x < x1; x++) {
                *out++ = this->m_value[line[x]][rowPhase + (x & 1u)];
            }
            break;
        case PIXEL_BAYER_RG16:
            for (U32 x = x0; x < x1; x++) {
                // Table 10: the 12-bit sample times 16, plus 4, little-endian
                const U32 value = this->m_value[line[x]][rowPhase + (x & 1u)];
                const U32 word = (((value << 4) | (value >> 4)) * 16u) + RG16_LOW_BITS;
                *out++ = static_cast<U8>(word);
                *out++ = static_cast<U8>(word >> 8);
            }
            break;
        case PIXEL_BAYER_RG10P:
            for (U32 x = x0; x < x1; x += GROUP_PIXELS) {
                U64 bits = 0;
                for (U32 i = 0; i < GROUP_PIXELS; i++) {
                    const U64 value = this->m_value[line[x + i]][rowPhase + (i & 1u)];
                    bits |= ((value << 2) | (value >> 6)) << (10 * i);
                }
                for (U32 i = 0; i < 5; i++) {
                    *out++ = static_cast<U8>(bits >> (8 * i));
                }
            }
            break;
        default:
            FW_ASSERT(params.pixelFormat == PIXEL_BAYER_RG12P, static_cast<FwAssertArgType>(params.pixelFormat));
            for (U32 x = x0; x < x1; x += 2) {
                const U32 first = this->m_value[line[x]][rowPhase];
                const U32 second = this->m_value[line[x + 1]][rowPhase + 1];
                const U32 bits = ((first << 4) | (first >> 4)) | (((second << 4) | (second >> 4)) << 12);
                *out++ = static_cast<U8>(bits);
                *out++ = static_cast<U8>(bits >> 8);
                *out++ = static_cast<U8>(bits >> 16);
            }
            break;
    }
}

void ImageRenderer::drawRect(const ImageParams& params, const ImageRect& rect, bool overlays) {
    // Whole groups of four pixels, so that packed formats start on a byte
    const U32 x0 = rect.x0 - (rect.x0 % GROUP_PIXELS);
    const U32 x1 = FW_MIN(params.width, ((rect.x1 + GROUP_PIXELS - 1) / GROUP_PIXELS) * GROUP_PIXELS);
    for (U32 y = rect.y0; y < rect.y1; y++) {
        this->fillLine(params, y, x0, x1, overlays);
        this->encodeLine(params, y, x0, x1);
    }
}

void ImageRenderer::drawBackground(const ImageParams& params) {
    // The background repeats every `period` pixels both ways, and the period is a multiple of
    // 16: draw one period and copy it.
    const U32 period = periodOf(this->m_slot);
    const U32 groupBytes = bytesPerGroup(params.pixelFormat);
    const U32 rowBytes = (params.width / GROUP_PIXELS) * groupBytes;
    const U32 periodBytes = (period / GROUP_PIXELS) * groupBytes;
    const U32 drawn = FW_MIN(period, params.width);
    for (U32 y = 0; y < params.height; y++) {
        U8* const row = &this->m_image[static_cast<U64>(y) * rowBytes];
        if (y >= period) {
            (void)::memcpy(row, row - static_cast<U64>(period) * rowBytes, rowBytes);
            continue;
        }
        this->fillLine(params, y, 0, drawn, false);
        this->encodeLine(params, y, 0, drawn);
        for (U32 done = periodBytes; done < rowBytes;) {  // bounded: the copied part doubles
            const U32 part = FW_MIN(done, rowBytes - done);
            (void)::memcpy(&row[done], row, part);
            done += part;
        }
    }
}

bool ImageRenderer::sceneFormat(U32 pixelFormat) {
    return (pixelFormat == PIXEL_BAYER_RG12P) || (pixelFormat == PIXEL_BAYER_RG16);
}

F64 ImageRenderer::gainFactor(I32 gainRaw) {
    return ::pow(10.0, (static_cast<F64>(gainRaw) * GAIN_DB_PER_COUNT) / 20.0);
}

U32 ImageRenderer::flatSample(const SceneParams& scene) {
    FW_ASSERT(scene.flatUs > 0);
    const F64 value = static_cast<F64>(scene.black) +
                      (FLAT_SIGNAL * static_cast<F64>(scene.exposureUs) * gainFactor(scene.gainRaw)) / static_cast<F64>(scene.flatUs);
    return (value >= SAMPLE_LIMIT) ? 4095u : static_cast<U32>(value + 0.5);
}

U32 ImageRenderer::rampSample(const SceneParams& scene, U64 index) {
    const F64 black = static_cast<F64>(scene.black);
    const F64 value = black + ((static_cast<F64>(index % 4096u) - black) * static_cast<F64>(scene.exposureUs) * gainFactor(scene.gainRaw)) / RAMP_EXPOSURE_US;
    return (value >= SAMPLE_LIMIT) ? 4095u : ((value <= 0.0) ? 0u : static_cast<U32>(value + 0.5));
}

U32 ImageRenderer::renderScene(const ImageParams& params, const SceneParams& scene) {
    FW_ASSERT(this->m_image != nullptr);
    FW_ASSERT(sceneFormat(params.pixelFormat), static_cast<FwAssertArgType>(params.pixelFormat));
    FW_ASSERT(scene.kind != SCENE_DEFAULT);
    FW_ASSERT((params.width >= GROUP_PIXELS) && (params.width % GROUP_PIXELS == 0) && (params.width <= MAX_WIDTH),
              static_cast<FwAssertArgType>(params.width));
    FW_ASSERT((params.height >= 1) && (params.height <= MAX_HEIGHT), static_cast<FwAssertArgType>(params.height));
    const U32 payload = RegisterModel::payloadBytes(params.pixelFormat, params.width, params.height);
    const bool packed = params.pixelFormat == PIXEL_BAYER_RG12P;
    const U64 samples = static_cast<U64>(params.width) * params.height;
    const bool sameImage = (params.pixelFormat == this->m_last.pixelFormat) && (params.width == this->m_last.width) &&
                           (params.height == this->m_last.height);
    U8* out = this->m_image;
    if (scene.kind == SCENE_FLAT) {
        // Filled when the value changes
        const U32 value = flatSample(scene);
        if (!(this->m_flatValid && sameImage && (value == this->m_flatSample))) {
            if (packed) {
                const U8 triple[3] = {static_cast<U8>(value), static_cast<U8>((value >> 8) | ((value & 0xFu) << 4)), static_cast<U8>(value >> 4)};
                for (U64 i = 0; i < samples; i += 2) {
                    *out++ = triple[0];
                    *out++ = triple[1];
                    *out++ = triple[2];
                }
            } else {
                const U32 word = value * 16u + RG16_LOW_BITS;
                for (U64 i = 0; i < samples; i++) {
                    *out++ = static_cast<U8>(word);
                    *out++ = static_cast<U8>(word >> 8);
                }
            }
        }
        this->m_flatSample = value;
    } else {
        U64 state = 0;
        if (scene.kind == SCENE_RAMP) {
            for (U32 i = 0; i < FW_NUM_ARRAY_ELEMENTS(this->m_ramp); i++) {
                this->m_ramp[i] = static_cast<U16>(rampSample(scene, i));
            }
        } else {
            // A generator seeded with slot and block ID (splitmix64)
            state = (static_cast<U64>(params.slot) << 56) ^ params.blockId ^ NOISE_SEED;
        }
        for (U64 i = 0; i < samples; i += 2) {
            U32 first = 0;
            U32 second = 0;
            if (scene.kind == SCENE_RAMP) {
                first = this->m_ramp[i % 4096u];
                second = this->m_ramp[(i + 1) % 4096u];
            } else {
                state += 0x9E3779B97F4A7C15ull;
                U64 z = state;
                z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
                z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
                z = z ^ (z >> 31);
                first = static_cast<U32>(z) & 0xFFFu;
                second = static_cast<U32>(z >> 32) & 0xFFFu;
            }
            if (packed) {
                *out++ = static_cast<U8>(first);
                *out++ = static_cast<U8>((first >> 8) | ((second & 0xFu) << 4));
                *out++ = static_cast<U8>(second >> 4);
            } else {
                const U32 a = first * 16u + RG16_LOW_BITS;
                const U32 b = second * 16u + RG16_LOW_BITS;
                *out++ = static_cast<U8>(a);
                *out++ = static_cast<U8>(a >> 8);
                *out++ = static_cast<U8>(b);
                *out++ = static_cast<U8>(b >> 8);
            }
        }
    }
    // The buffer no longer holds the default image
    this->m_valid = false;
    this->m_flatValid = scene.kind == SCENE_FLAT;
    this->m_last = params;
    return payload;
}

U32 ImageRenderer::render(const ImageParams& params) {
    FW_ASSERT(this->m_image != nullptr);
    this->m_flatValid = false;
    FW_ASSERT(params.slot == this->m_slot, static_cast<FwAssertArgType>(params.slot));
    FW_ASSERT((params.width >= GROUP_PIXELS) && (params.width % GROUP_PIXELS == 0) && (params.width + params.offsetX <= MAX_WIDTH),
              static_cast<FwAssertArgType>(params.width), static_cast<FwAssertArgType>(params.offsetX));
    FW_ASSERT((params.height >= 1) && (params.height + params.offsetY <= MAX_HEIGHT), static_cast<FwAssertArgType>(params.height),
              static_cast<FwAssertArgType>(params.offsetY));
    const U32 payload = RegisterModel::payloadBytes(params.pixelFormat, params.width, params.height);
    FW_ASSERT((payload > 0) && (payload <= MAX_IMAGE_BYTES), static_cast<FwAssertArgType>(params.pixelFormat));
    const bool same = this->m_valid && (params.pixelFormat == this->m_last.pixelFormat) && (params.width == this->m_last.width) &&
                      (params.height == this->m_last.height) && (params.offsetX == this->m_last.offsetX) &&
                      (params.offsetY == this->m_last.offsetY) && (params.reverseX == this->m_last.reverseX) &&
                      (params.reverseY == this->m_last.reverseY);
    this->buildStampText(params);
    if (same) {
        // Only the mascot and the stamp change from frame to frame: put the background back
        // where the mascot was
        this->drawRect(params, this->m_lastMascot, false);
    } else {
        this->drawBackground(params);
    }
    const ImageRect mascot = mascotBox(params);
    this->drawRect(params, mascot, true);
    this->drawRect(params, stampBox(params.width, params.height), true);
    this->m_last = params;
    this->m_lastMascot = mascot;
    this->m_valid = true;
    return payload;
}

}  // namespace CamSim
}  // namespace Blackfly
