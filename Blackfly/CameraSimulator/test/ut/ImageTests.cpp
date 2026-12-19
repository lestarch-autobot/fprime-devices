// ======================================================================
// \title  ImageTests.cpp
// \brief  Unit tests of the image renderer
//
// The decoders and the stamp reader here are written against the SDD (Tables 5 to 8), with their
// own copy of the font, so a fault of the renderer is not hidden by the same fault in the checker.
// ======================================================================
#include <gtest/gtest.h>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "Blackfly/CameraSimulator/ImageRenderer.hpp"
#include "Blackfly/CameraSimulator/Mascots.hpp"
#include "Blackfly/CameraSimulator/RegisterModel.hpp"

namespace Blackfly {
namespace CamSim {
namespace Test {

namespace {

const U32 FORMATS[] = {PIXEL_MONO8, PIXEL_BAYER_RG8, PIXEL_BAYER_RG16, PIXEL_BAYER_RG10P, PIXEL_BAYER_RG12P, PIXEL_RGB8_PACKED};
const U32 FORMAT_COUNT = FW_NUM_ARRAY_ELEMENTS(FORMATS);
const U32 LIGHT = 255;
const U32 DARK = 0;
const U32 STAMP_MARGIN_PIXELS = 8;
const U32 CELL_COLUMNS = 6;
const U32 CELL_ROWS = 8;
const U32 GLYPH_COLUMNS = 5;
const U32 GLYPH_ROWS = 7;
const U32 TEXT_COLUMNS = 13;
const U32 TEXT_LINES = 3;

//! The checker's own copy of the font (Table 7): seven rows, '#' is a dot
struct Glyph {
    char character;
    const char* rows[GLYPH_ROWS];
};
const Glyph FONT[] = {
    {'0', {".###.", "#...#", "#..##", "#.#.#", "##..#", "#...#", ".###."}},
    {'1', {"..#..", ".##..", "..#..", "..#..", "..#..", "..#..", ".###."}},
    {'2', {".###.", "#...#", "....#", "...#.", "..#..", ".#...", "#####"}},
    {'3', {"#####", "...#.", "..#..", "...#.", "....#", "#...#", ".###."}},
    {'4', {"...#.", "..##.", ".#.#.", "#..#.", "#####", "...#.", "...#."}},
    {'5', {"#####", "#....", "####.", "....#", "....#", "#...#", ".###."}},
    {'6', {"..##.", ".#...", "#....", "####.", "#...#", "#...#", ".###."}},
    {'7', {"#####", "....#", "...#.", "..#..", ".#...", ".#...", ".#..."}},
    {'8', {".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###."}},
    {'9', {".###.", "#...#", "#...#", ".####", "....#", "...#.", ".##.."}},
    {'S', {".####", "#....", "#....", ".###.", "....#", "....#", "####."}},
    {'L', {"#....", "#....", "#....", "#....", "#....", "#....", "#####"}},
    {'O', {".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."}},
    {'T', {"#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."}},
    {'I', {".###.", "..#..", "..#..", "..#..", "..#..", "..#..", ".###."}},
    {'D', {"####.", "#...#", "#...#", "#...#", "#...#", "#...#", "####."}},
    {'X', {"#...#", "#...#", ".#.#.", "..#..", ".#.#.", "#...#", "#...#"}},
    {'.', {".....", ".....", ".....", ".....", ".....", ".##..", ".##.."}},
    {' ', {".....", ".....", ".....", ".....", ".....", ".....", "....."}},
};

std::vector<U8>& buffer() {
    static std::vector<U8> image(ImageRenderer::MAX_IMAGE_BYTES);
    return image;
}

ImageParams params(U32 slot, U64 blockId, U64 timestampNs, U32 pixelFormat, U32 width, U32 height) {
    ImageParams p;
    p.slot = slot;
    p.blockId = blockId;
    p.timestampNs = timestampNs;
    p.pixelFormat = pixelFormat;
    p.width = width;
    p.height = height;
    p.offsetX = 0;
    p.offsetY = 0;
    p.reverseX = false;
    p.reverseY = false;
    return p;
}

//! Render with a new renderer. \return the payload bytes
std::vector<U8> renderFresh(const ImageParams& p) {
    ImageRenderer renderer;
    renderer.init(p.slot, &buffer()[0]);
    const U32 size = renderer.render(p);
    return std::vector<U8>(buffer().begin(), buffer().begin() + size);
}

//! Decode a payload to one value per pixel on the 8-bit scale; RGB8 gives red, green, blue packed
//! in 24 bits. Checks the payload size and the padding rules of the format.
std::vector<U32> decode(const std::vector<U8>& bytes, const ImageParams& p) {
    const size_t pixels = static_cast<size_t>(p.width) * p.height;
    std::vector<U32> out(pixels);
    switch (p.pixelFormat) {
        case PIXEL_MONO8:
        case PIXEL_BAYER_RG8:
            EXPECT_EQ(bytes.size(), pixels);
            for (size_t i = 0; i < pixels; i++) {
                out[i] = bytes[i];
            }
            break;
        case PIXEL_BAYER_RG16: {
            EXPECT_EQ(bytes.size(), pixels * 2);
            U32 unscaled = 0;
            for (size_t i = 0; i < pixels; i++) {
                const U32 value = bytes[2 * i] | (static_cast<U32>(bytes[2 * i + 1]) << 8);
                // Table 10: 12-bit sample x 16 + 4; the sample is the 8-bit value at full scale (255 maps to 4095)
                const U32 sample = value >> 4;
                unscaled += (((value & 0xF) != 4) || ((sample & 0xF) != (sample >> 8))) ? 1 : 0;
                out[i] = sample >> 4;
            }
            EXPECT_EQ(unscaled, 0u);
            break;
        }
        case PIXEL_BAYER_RG10P: {
            EXPECT_EQ(bytes.size(), pixels * 5 / 4);
            U32 unscaled = 0;
            for (size_t i = 0; i < pixels; i += 4) {
                U64 group = 0;
                for (U32 b = 0; b < 5; b++) {
                    group |= static_cast<U64>(bytes[(i / 4) * 5 + b]) << (8 * b);
                }
                for (U32 k = 0; k < 4; k++) {
                    const U32 value = static_cast<U32>((group >> (10 * k)) & 0x3FF);
                    out[i + k] = value >> 2;
                    unscaled += ((value & 3) != (value >> 8)) ? 1 : 0;  // low bits repeat the high bits
                }
            }
            EXPECT_EQ(unscaled, 0u);
            break;
        }
        case PIXEL_BAYER_RG12P: {
            EXPECT_EQ(bytes.size(), pixels * 3 / 2);
            U32 unscaled = 0;
            for (size_t i = 0; i < pixels; i += 2) {
                const U32 group = bytes[(i / 2) * 3] | (static_cast<U32>(bytes[(i / 2) * 3 + 1]) << 8) |
                                  (static_cast<U32>(bytes[(i / 2) * 3 + 2]) << 16);
                for (U32 k = 0; k < 2; k++) {
                    const U32 value = (group >> (12 * k)) & 0xFFF;
                    out[i + k] = value >> 4;
                    unscaled += ((value & 0xF) != (value >> 8)) ? 1 : 0;
                }
            }
            EXPECT_EQ(unscaled, 0u);
            break;
        }
        default:
            EXPECT_EQ(p.pixelFormat, static_cast<U32>(PIXEL_RGB8_PACKED));
            EXPECT_EQ(bytes.size(), pixels * 3);
            for (size_t i = 0; i < pixels; i++) {
                out[i] = (static_cast<U32>(bytes[3 * i]) << 16) | (static_cast<U32>(bytes[3 * i + 1]) << 8) | bytes[3 * i + 2];
            }
            break;
    }
    return out;
}

bool isLight(U32 value, U32 pixelFormat) {
    return (pixelFormat == PIXEL_RGB8_PACKED) ? (value == 0xFFFFFFu) : (value == LIGHT);
}

bool isDark(U32 value) {
    return value == DARK;
}

//! What the stamp reader found
struct StampReading {
    U32 dot;                      //!< measured dot size k
    U32 characterHeight;          //!< first to last lit row of the first text line
    std::string lines[TEXT_LINES];
    bool clean;                   //!< every pixel of the cells was all light or all dark
};

//! Read the stamp from decoded pixels: find the first lit row and column, measure the dot size
//! from the shortest lit run, then match every character cell against the font.
StampReading readStamp(const std::vector<U32>& pixels, const ImageParams& p) {
    StampReading reading;
    reading.dot = 0;
    reading.characterHeight = 0;
    reading.clean = true;
    const U32 searchHeight = FW_MIN(p.height, 300u);
    // shortest horizontal run of light pixels in the top rows: one dot
    U32 shortest = p.width;
    U32 firstRow = p.height;
    U32 firstColumn = p.width;
    for (U32 y = 0; y < searchHeight; y++) {
        U32 run = 0;
        // the stamp box is at most 13 * 6 * 32 + 16 pixels wide
        const U32 searchWidth = FW_MIN(p.width, 2512u);
        for (U32 x = 0; x <= searchWidth; x++) {
            const bool light = (x < searchWidth) && isLight(pixels[static_cast<size_t>(y) * p.width + x], p.pixelFormat);
            if (light) {
                if (run == 0) {
                    firstColumn = FW_MIN(firstColumn, x);
                }
                run++;
                firstRow = FW_MIN(firstRow, y);
            } else {
                if (run > 0) {
                    shortest = FW_MIN(shortest, run);
                }
                run = 0;
            }
        }
        if ((firstRow != p.height) && (y > firstRow + 40)) {
            break;  // four dot rows of the first line are enough
        }
    }
    if ((firstRow == p.height) || (shortest == 0)) {
        return reading;
    }
    reading.dot = shortest;
    const U32 k = reading.dot;
    // height of the first line: lit rows from firstRow on, in steps of dots
    U32 lastLit = firstRow;
    for (U32 y = firstRow; (y < p.height) && (y < firstRow + GLYPH_ROWS * k); y++) {
        for (U32 x = firstColumn; x < FW_MIN(p.width, firstColumn + TEXT_COLUMNS * CELL_COLUMNS * k); x++) {
            if (isLight(pixels[static_cast<size_t>(y) * p.width + x], p.pixelFormat)) {
                lastLit = y;
                break;
            }
        }
    }
    reading.characterHeight = lastLit - firstRow + 1;
    for (U32 line = 0; line < TEXT_LINES; line++) {
        for (U32 column = 0; column < TEXT_COLUMNS; column++) {
            // dots of this cell
            char dots[GLYPH_ROWS][GLYPH_COLUMNS + 1];
            for (U32 row = 0; row < GLYPH_ROWS; row++) {
                for (U32 c = 0; c < GLYPH_COLUMNS; c++) {
                    const U32 x0 = firstColumn + (column * CELL_COLUMNS + c) * k;
                    const U32 y0 = firstRow + (line * CELL_ROWS + row) * k;
                    U32 light = 0;
                    U32 dark = 0;
                    for (U32 y = y0; (y < y0 + k) && (y < p.height); y++) {
                        for (U32 x = x0; (x < x0 + k) && (x < p.width); x++) {
                            const U32 value = pixels[static_cast<size_t>(y) * p.width + x];
                            light += isLight(value, p.pixelFormat) ? 1 : 0;
                            dark += isDark(value) ? 1 : 0;
                        }
                    }
                    reading.clean = reading.clean && (((light == k * k) && (dark == 0)) || ((dark == k * k) && (light == 0)));
                    dots[row][c] = (light > dark) ? '#' : '.';
                }
                dots[row][GLYPH_COLUMNS] = '\0';
            }
            char found = '?';
            for (U32 g = 0; g < FW_NUM_ARRAY_ELEMENTS(FONT); g++) {
                bool same = true;
                for (U32 row = 0; row < GLYPH_ROWS; row++) {
                    same = same && (::strcmp(dots[row], FONT[g].rows[row]) == 0);
                }
                if (same) {
                    found = FONT[g].character;
                    break;
                }
            }
            reading.lines[line].push_back(found);
        }
        // trailing spaces are not part of the text
        while (!reading.lines[line].empty() && (reading.lines[line].back() == ' ')) {
            reading.lines[line].pop_back();
        }
    }
    return reading;
}

U32 expectedDot(U32 width) {
    const U32 dot = width / 80;
    return (dot < 10) ? 10 : ((dot > 32) ? 32 : dot);
}

std::string expectedLine(U32 line, const ImageParams& p) {
    char text[32];
    if (line == 0) {
        (void)::snprintf(text, sizeof text, "SLOT %u", p.slot);
    } else if (line == 1) {
        (void)::snprintf(text, sizeof text, "IDX %09llu", static_cast<unsigned long long>(p.blockId % 1000000000ull));
    } else {
        const U64 milliseconds = p.timestampNs / 1000000ull;
        (void)::snprintf(text, sizeof text, "T %07llu.%03llu", static_cast<unsigned long long>((milliseconds / 1000) % 10000000ull),
                         static_cast<unsigned long long>(milliseconds % 1000));
    }
    return text;
}

//! FNV-1a, 64 bits
U64 checksum(const std::vector<U8>& bytes) {
    U64 hash = 0xCBF29CE484222325ull;
    for (size_t i = 0; i < bytes.size(); i++) {
        hash = (hash ^ bytes[i]) * 0x100000001B3ull;
    }
    return hash;
}

bool inside(const ImageRect& box, U32 x, U32 y) {
    return (x >= box.x0) && (x < box.x1) && (y >= box.y0) && (y < box.y1);
}

}  // namespace

TEST(Image, SlotsDiffer) {
    {
        // the last slot is taken, the one past it asserts
        ImageRenderer renderer;
        renderer.init(SLOT_COUNT - 1, &buffer()[0]);
        static RegisterModel model;
        model.init(SLOT_COUNT - 1);
        EXPECT_DEATH(
            {
                ImageRenderer past;
                past.init(SLOT_COUNT, &buffer()[0]);
            },
            "Assert");
        EXPECT_DEATH(model.init(SLOT_COUNT), "Assert");
    }
    const U64 blockId = 7;
    const U64 timestampNs = 1234567890ull;
    // every format at 1920 by 1200 and at full size
    struct Case {
        U32 pixelFormat;
        U32 width;
        U32 height;
    };
    std::vector<Case> cases;
    for (U32 f = 0; f < FORMAT_COUNT; f++) {
        cases.push_back({FORMATS[f], 1920, 1200});
        cases.push_back({FORMATS[f], SENSOR_WIDTH_PIXELS, SENSOR_HEIGHT_PIXELS});
    }
    for (size_t c = 0; c < cases.size(); c++) {
        SCOPED_TRACE(testing::Message() << std::hex << cases[c].pixelFormat << std::dec << " " << cases[c].width);
        std::vector<std::vector<U32>> images;
        for (U32 slot = 0; slot < SLOT_COUNT; slot++) {
            const ImageParams p = params(slot, blockId, timestampNs, cases[c].pixelFormat, cases[c].width, cases[c].height);
            images.push_back(decode(renderFresh(p), p));
        }
        const ImageRect stamp = ImageRenderer::stampBox(cases[c].width, cases[c].height);
        EXPECT_EQ(stamp.x1, TEXT_COLUMNS * CELL_COLUMNS * expectedDot(cases[c].width) + 2 * STAMP_MARGIN_PIXELS);
        EXPECT_EQ(stamp.y1, TEXT_LINES * CELL_ROWS * expectedDot(cases[c].width) + 2 * STAMP_MARGIN_PIXELS);
        for (U32 a = 0; a < SLOT_COUNT; a++) {
            for (U32 b = a + 1; b < SLOT_COUNT; b++) {
                U64 outside = 0;
                U64 different = 0;
                for (U32 y = 0; y < cases[c].height; y++) {
                    const size_t row = static_cast<size_t>(y) * cases[c].width;
                    for (U32 x = (y < stamp.y1) ? stamp.x1 : 0; x < cases[c].width; x++) {
                        outside++;
                        different += (images[a][row + x] != images[b][row + x]) ? 1 : 0;
                    }
                }
                EXPECT_GE(different * 4, outside) << "slots " << a << " and " << b << ": " << different << " of " << outside;
            }
        }
    }
}

TEST(Image, ReferenceImages) {
    // Checksums of the pictures in test/ut/reference, stored after a look at each picture
    std::ifstream file((std::string(CAMSIM_REFERENCE_DIR) + "/checksums.txt").c_str());
    ASSERT_TRUE(file.good());
    U32 compared = 0;
    U32 slot = 0;
    std::string stored;
    while (file >> slot >> stored) {
        ASSERT_LT(slot, SLOT_COUNT);
        const ImageParams p = params(slot, 42, 12345678000000ull, PIXEL_RGB8_PACKED, 1920, 1200);
        char text[32];
        (void)::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(checksum(renderFresh(p))));
        EXPECT_EQ(stored, text) << "slot " << slot;
        compared++;
    }
    EXPECT_EQ(compared, SLOT_COUNT);
}

TEST(Image, StampReadBack) {
    struct Size {
        U32 width;
        U32 height;
        U32 offsetX;
        U32 offsetY;
        bool reverse;
    };
    const Size sizes[] = {{800, 256, 0, 0, false},
                          {1920, 1200, 0, 0, false},
                          {1920, 1200, 1000, 800, true},
                          {SENSOR_WIDTH_PIXELS, SENSOR_HEIGHT_PIXELS, 0, 0, false}};
    struct Value {
        U64 blockId;
        U64 timestampNs;
    };
    const Value values[] = {{0, 0},
                            {1, 999999ull},                          // under one millisecond
                            {123456789, 9876543210999999ull},        // every digit
                            {999999999, 9999999999000000ull},        // largest index and time shown
                            {1000000000ull, 10000000000000000ull},   // both wrap to zero
                            {0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFFFFFFFFFFull}};
    U32 read = 0;
    U32 slotsRead[FW_NUM_ARRAY_ELEMENTS(sizes)] = {};
    for (U32 s = 0; s < FW_NUM_ARRAY_ELEMENTS(sizes); s++) {
        const bool full = (sizes[s].width == SENSOR_WIDTH_PIXELS);
        for (U32 f = 0; f < FORMAT_COUNT; f++) {
            for (U32 v = 0; v < FW_NUM_ARRAY_ELEMENTS(values); v++) {
                // every slot at the small sizes; at full size one slot per case, all slots over the cases
                for (U32 slot = full ? ((f * FW_NUM_ARRAY_ELEMENTS(values) + v) % SLOT_COUNT) : ((f + v) % 3); slot < SLOT_COUNT; slot += full ? SLOT_COUNT : 3) {
                    ImageParams p = params(slot, values[v].blockId, values[v].timestampNs, FORMATS[f], sizes[s].width, sizes[s].height);
                    p.offsetX = sizes[s].offsetX;
                    p.offsetY = sizes[s].offsetY;
                    p.reverseX = sizes[s].reverse;
                    p.reverseY = sizes[s].reverse;
                    SCOPED_TRACE(testing::Message() << "slot " << slot << " format " << std::hex << FORMATS[f] << std::dec << " width "
                                                    << p.width << " value " << v);
                    const StampReading reading = readStamp(decode(renderFresh(p), p), p);
                    EXPECT_EQ(reading.dot, expectedDot(p.width));
                    EXPECT_TRUE(reading.clean);
                    for (U32 line = 0; line < TEXT_LINES; line++) {
                        EXPECT_EQ(reading.lines[line], expectedLine(line, p));
                    }
                    read++;
                    slotsRead[s] |= (1u << slot);
                }
            }
        }
    }
    EXPECT_GT(read, 300u);
    // every slot was read at every size
    for (U32 s = 0; s < FW_NUM_ARRAY_ELEMENTS(sizes); s++) {
        EXPECT_EQ(slotsRead[s], (1u << SLOT_COUNT) - 1u) << s;
    }
}

TEST(Image, StampHeight) {
    // character height is 7 dots, dot = width / 80 within 10 to 32: at least 70 pixels
    const U32 widths[] = {800, 804, 1280, 1920, 2556, 2560, 2564, 4000, SENSOR_WIDTH_PIXELS};
    for (U32 w = 0; w < FW_NUM_ARRAY_ELEMENTS(widths); w++) {
        for (U32 f = 0; f < FORMAT_COUNT; f++) {
            SCOPED_TRACE(testing::Message() << widths[w] << " " << std::hex << FORMATS[f]);
            const ImageParams p = params(4, 8, 8000000ull, FORMATS[f], widths[w], 256);
            const StampReading reading = readStamp(decode(renderFresh(p), p), p);
            EXPECT_EQ(reading.dot, expectedDot(widths[w]));
            EXPECT_EQ(reading.characterHeight, GLYPH_ROWS * expectedDot(widths[w]));
            EXPECT_GE(reading.characterHeight, 64u);
            EXPECT_EQ(ImageRenderer::stampDot(widths[w]), expectedDot(widths[w]));
            EXPECT_EQ(reading.lines[0], "SLOT 4");
        }
    }
    EXPECT_EQ(expectedDot(800), 10u);
    EXPECT_EQ(expectedDot(SENSOR_WIDTH_PIXELS), 32u);
}

TEST(Image, RenderPure) {
    ImageParams base = params(2, 5, 5000000000ull, PIXEL_BAYER_RG8, 1920, 1200);
    base.offsetX = 400;
    base.offsetY = 200;
    const std::vector<U8> first = renderFresh(base);
    // the same values give the same bytes, whatever was drawn before
    ImageRenderer renderer;
    renderer.init(base.slot, &buffer()[0]);
    ImageParams other = base;
    U32 different = 0;
    for (U32 i = 0; i < 40; i++) {
        other.blockId = 100 + 37 * i;
        other.timestampNs = base.timestampNs + i * 123456789ull;
        other.reverseX = (i % 3) == 1;
        other.reverseY = (i % 5) == 2;
        other.pixelFormat = ((i % 7) == 6) ? PIXEL_BAYER_RG12P : PIXEL_BAYER_RG8;
        other.offsetX = ((i % 11) == 10) ? 0 : base.offsetX;
        const U32 size = renderer.render(other);
        // an image drawn after others equals the same image drawn alone
        const std::vector<U8> incremental(buffer().begin(), buffer().begin() + size);
        const std::vector<U8> alone = renderFresh(other);
        different += (incremental != alone) ? 1 : 0;
        renderer.init(base.slot, &buffer()[0]);
        // renderFresh used the buffer: draw the image again so the next pass starts from it
        (void)renderer.render(other);
    }
    EXPECT_EQ(different, 0u);
    const U32 size = renderer.render(base);
    EXPECT_EQ(std::vector<U8>(buffer().begin(), buffer().begin() + size), first);
    // a sequence of frames, each redrawing only the changed rectangles, equals frames drawn alone
    ImageRenderer sequence;
    std::vector<U8> own(ImageRenderer::MAX_IMAGE_BYTES);
    sequence.init(base.slot, &own[0]);
    for (U32 i = 0; i < 60; i++) {
        ImageParams frame = base;
        frame.blockId = i * 3;
        frame.timestampNs = i * 200000000ull;
        const U32 frameSize = sequence.render(frame);
        ASSERT_EQ(std::vector<U8>(own.begin(), own.begin() + frameSize), renderFresh(frame)) << "frame " << i;
    }
    sequence.invalidate();
    EXPECT_EQ(sequence.render(base), first.size());
    EXPECT_EQ(std::vector<U8>(own.begin(), own.begin() + first.size()), first);
    // each Table 5 value reaches the pixels
    ImageParams changed = base;
    changed.slot = 3;
    EXPECT_NE(renderFresh(changed), first);
    changed = base;
    changed.blockId = 6;
    EXPECT_NE(renderFresh(changed), first);
    changed = base;
    changed.timestampNs += 1000000ull;
    EXPECT_NE(renderFresh(changed), first);
    changed = base;
    changed.timestampNs += 999999ull;  // the stamp shows whole milliseconds
    EXPECT_EQ(renderFresh(changed), first);
    changed = base;
    changed.pixelFormat = PIXEL_MONO8;
    EXPECT_NE(renderFresh(changed), first);
    changed = base;
    changed.width = 1924;
    EXPECT_NE(renderFresh(changed), first);
    changed = base;
    changed.height = 1202;
    EXPECT_NE(renderFresh(changed), first);
    changed = base;
    changed.offsetX = 404;
    EXPECT_NE(renderFresh(changed), first);
    changed = base;
    changed.offsetY = 202;
    EXPECT_NE(renderFresh(changed), first);
    changed = base;
    changed.reverseX = true;
    EXPECT_NE(renderFresh(changed), first);
    changed = base;
    changed.reverseY = true;
    EXPECT_NE(renderFresh(changed), first);
}

TEST(Image, MascotPresent) {
    const U32 sizes[][2] = {{1920, 1200}, {SENSOR_WIDTH_PIXELS, SENSOR_HEIGHT_PIXELS}};
    // the drawings differ from each other
    for (U32 a = 0; a < SLOT_COUNT; a++) {
        for (U32 b = a + 1; b < SLOT_COUNT; b++) {
            U32 different = 0;
            for (U32 row = 0; row < MASCOT_CELLS; row++) {
                for (U32 column = 0; column < MASCOT_CELLS; column++) {
                    different += (MASCOTS[a][row][column] != MASCOTS[b][row][column]) ? 1 : 0;
                }
            }
            EXPECT_GE(different, 16u) << a << " " << b;
        }
    }
    for (U32 s = 0; s < FW_NUM_ARRAY_ELEMENTS(sizes); s++) {
        const U32 width = sizes[s][0];
        const U32 height = sizes[s][1];
        const U32 cell = height / (4 * MASCOT_CELLS);  // the drawing is a quarter of the image height
        const ImageRect stamp = ImageRenderer::stampBox(width, height);
        for (U32 slot = 0; slot < SLOT_COUNT; slot++) {
            U32 cells = 0;
            for (U32 row = 0; row < MASCOT_CELLS; row++) {
                EXPECT_EQ(::strlen(MASCOTS[slot][row]), MASCOT_CELLS);
                for (U32 column = 0; column < MASCOT_CELLS; column++) {
                    cells += (MASCOTS[slot][row][column] == '#') ? 1 : 0;
                }
            }
            EXPECT_GE(cells, 40u) << "slot " << slot;
            ImageRect previous = {0, 0, 0, 0};
            U32 moved = 0;
            // at full size three of the block IDs, to bound the run time
            const U64 blockIds[] = {0, 1, 2, 17, 1000, 123456789};
            for (U32 i = 0; i < FW_NUM_ARRAY_ELEMENTS(blockIds); i += (s == 0) ? 1 : 2) {
                SCOPED_TRACE(testing::Message() << "slot " << slot << " width " << width << " block " << blockIds[i]);
                ImageParams p = params(slot, blockIds[i], 1000000ull * blockIds[i], PIXEL_RGB8_PACKED, width, height);
                p.reverseX = (i == 3);
                p.reverseY = (i == 4);
                const ImageRect box = ImageRenderer::mascotBox(p);
                // whole, inside the image, clear of the stamp box
                EXPECT_EQ(box.x1 - box.x0, cell * MASCOT_CELLS);
                EXPECT_EQ(box.y1 - box.y0, cell * MASCOT_CELLS);
                EXPECT_LE(box.x1, width);
                EXPECT_LE(box.y1, height);
                EXPECT_GE(box.y0, stamp.y1);
                moved += ((i > 0) && ((box.x0 != previous.x0) || (box.y0 != previous.y0))) ? 1 : 0;
                previous = box;
                // each cell of the drawing is a square of the mascot colour; none is outside the box
                const std::vector<U32> pixels = decode(renderFresh(p), p);
                const U32 colour = (255u << 16) | ((20 + 2 * slot) << 8) | (10 + slot);
                U64 inBox = 0;
                U64 outOfBox = 0;
                U32 wrongCells = 0;
                for (U32 y = 0; y < height; y++) {
                    for (U32 x = 0; x < width; x++) {
                        if (pixels[static_cast<size_t>(y) * width + x] == colour) {
                            if (inside(box, x, y)) {
                                inBox++;
                            } else {
                                outOfBox++;
                            }
                        }
                    }
                }
                for (U32 row = 0; row < MASCOT_CELLS; row++) {
                    for (U32 column = 0; column < MASCOT_CELLS; column++) {
                        // centre pixel of the cell; the reverse flags mirror the drawing
                        const U32 sourceRow = p.reverseY ? (MASCOT_CELLS - 1 - row) : row;
                        const U32 sourceColumn = p.reverseX ? (MASCOT_CELLS - 1 - column) : column;
                        const bool on = MASCOTS[slot][sourceRow][sourceColumn] == '#';
                        const U32 x = box.x0 + column * cell + cell / 2;
                        const U32 y = box.y0 + row * cell + cell / 2;
                        wrongCells += ((pixels[static_cast<size_t>(y) * width + x] == colour) != on) ? 1 : 0;
                    }
                }
                EXPECT_EQ(wrongCells, 0u);
                EXPECT_EQ(inBox, static_cast<U64>(cells) * cell * cell);
                EXPECT_EQ(outOfBox, 0u);
            }
            EXPECT_GE(moved, 2u) << "slot " << slot;
        }
    }
}

namespace {

//! The mascot's side and the stamp box height, from the SDD's Image section, not from the renderer
U32 mascotSide(U32 height) {
    return (height / (4 * MASCOT_CELLS)) * MASCOT_CELLS;
}
U32 stampHeight(U32 width) {
    const U32 dot = (width / 80 < 10) ? 10 : ((width / 80 > 32) ? 32 : width / 80);
    return 24 * dot + 16;
}
const U32 MASCOT_SIZES[][2] = {{1920, 1200}, {SENSOR_WIDTH_PIXELS, SENSOR_HEIGHT_PIXELS}};

}  // namespace

TEST(Image, MascotTimePlace) {
    for (U32 s = 0; s < FW_NUM_ARRAY_ELEMENTS(MASCOT_SIZES); s++) {
        const U32 width = MASCOT_SIZES[s][0];
        const U32 height = MASCOT_SIZES[s][1];
        const U32 side = mascotSide(height);
        const U32 room = width - side;
        SCOPED_TRACE(testing::Message() << "width " << width);
        // known places: left edge at 0 s, the middle at 5 s, the right edge in the last millisecond, left again at 10 s
        EXPECT_EQ(ImageRenderer::mascotBox(params(1, 0, 0, PIXEL_BAYER_RG8, width, height)).x0, 0u);
        EXPECT_EQ(ImageRenderer::mascotBox(params(1, 0, 5000000000ull, PIXEL_BAYER_RG8, width, height)).x0, (room + 1) / 2);
        EXPECT_EQ(ImageRenderer::mascotBox(params(1, 0, 9999000000ull, PIXEL_BAYER_RG8, width, height)).x0, room);
        EXPECT_EQ(ImageRenderer::mascotBox(params(1, 0, 9999999999ull, PIXEL_BAYER_RG8, width, height)).x0, room);
        EXPECT_EQ(ImageRenderer::mascotBox(params(1, 0, 10000000000ull, PIXEL_BAYER_RG8, width, height)).x0, 0u);
        EXPECT_EQ(ImageRenderer::mascotBox(params(1, 0, 12500000000ull, PIXEL_BAYER_RG8, width, height)).x0, (room + 1) / 4);
        // a large device time: 1000 crossings and 2.5 s
        EXPECT_EQ(ImageRenderer::mascotBox(params(1, 0, 10002500000000ull, PIXEL_BAYER_RG8, width, height)).x0, (room + 1) / 4);
        // two crossings in steps of 7 ms: the formula's value, never back within a crossing, fixed speed
        U32 previous = 0;
        U32 wraps = 0;
        for (U64 ms = 0; ms < 20000; ms += 7) {
            const U32 expected = static_cast<U32>(((ms % 10000) * (static_cast<U64>(room) + 1)) / 10000);
            const ImageRect box = ImageRenderer::mascotBox(params(4, ms, ms * 1000000ull + 999999ull, PIXEL_BAYER_RG8, width, height));
            ASSERT_EQ(box.x0, expected) << "ms " << ms;
            ASSERT_EQ(box.x1 - box.x0, side) << "ms " << ms;
            ASSERT_LE(box.x1, width) << "ms " << ms;
            if (box.x0 < previous) {
                wraps++;
                EXPECT_LT(ms % 10000, 7u) << "back at ms " << ms;
            } else {
                // 7 ms of a crossing of `room + 1` pixels in 10000 ms, rounded down at both ends
                EXPECT_LE(box.x0 - previous, (7 * (room + 1)) / 10000 + 1) << "ms " << ms;
            }
            previous = box.x0;
        }
        EXPECT_EQ(wraps, 1u);
        // the same place for every slot and every block ID: only the time moves it
        for (U32 slot = 0; slot < SLOT_COUNT; slot++) {
            for (U64 blockId = 0; blockId < 40; blockId += 13) {
                const ImageRect box = ImageRenderer::mascotBox(params(slot, blockId, 3210000000ull, PIXEL_BAYER_RG8, width, height));
                EXPECT_EQ(box.x0, static_cast<U32>((3210ull * (room + 1)) / 10000)) << "slot " << slot << " block " << blockId;
            }
        }
    }
}

TEST(Image, MascotIndexPlace) {
    for (U32 s = 0; s < FW_NUM_ARRAY_ELEMENTS(MASCOT_SIZES); s++) {
        const U32 width = MASCOT_SIZES[s][0];
        const U32 height = MASCOT_SIZES[s][1];
        const U32 side = mascotSide(height);
        const U32 top = stampHeight(width);
        const U32 range = height - side - top;
        SCOPED_TRACE(testing::Message() << "width " << width);
        EXPECT_EQ(ImageRenderer::stampBox(width, height).y1, top);
        U32 previous = 0;
        for (U64 blockId = 0; blockId < 48; blockId++) {
            const U64 step = blockId % 16;
            // the time varies with the block ID and has no part in the vertical place
            const ImageRect box = ImageRenderer::mascotBox(params(blockId % SLOT_COUNT, blockId, blockId * 733000000ull, PIXEL_BAYER_RG8, width, height));
            ASSERT_EQ(box.y0, top + static_cast<U32>((step * range) / 15)) << "block " << blockId;
            ASSERT_GE(box.y0, top) << "block " << blockId;
            ASSERT_EQ(box.y1 - box.y0, side) << "block " << blockId;
            ASSERT_LE(box.y1, height) << "block " << blockId;
            if (step == 0) {
                EXPECT_EQ(box.y0, top) << "block " << blockId;  // back at the top, not on the way back up
            } else {
                EXPECT_GT(box.y0, previous) << "block " << blockId;
                EXPECT_GE(box.y0 - previous, range / 15) << "block " << blockId;
                EXPECT_LE(box.y0 - previous, range / 15 + 1) << "block " << blockId;
            }
            if (step == 15) {
                EXPECT_EQ(box.y1, height) << "block " << blockId;  // the last step is the bottom edge
            }
            previous = box.y0;
        }
        EXPECT_EQ(ImageRenderer::mascotBox(params(0, 123456789ull, 0, PIXEL_BAYER_RG8, width, height)).y0,
                  top + static_cast<U32>(((123456789ull % 16) * range) / 15));
    }
}

TEST(Image, MascotRedraw) {
    // frames 0.7 s apart with block IDs one apart: the mascot wraps to the left twice and to the top three times,
    // and its old and new places overlap in some frames and not in others
    for (U32 s = 0; s < FW_NUM_ARRAY_ELEMENTS(MASCOT_SIZES); s++) {
        const U32 width = MASCOT_SIZES[s][0];
        const U32 height = MASCOT_SIZES[s][1];
        const U32 frames = (s == 0) ? 40 : 6;  // at full size few frames, to bound the run time
        const U64 stepNs = (s == 0) ? 700000000ull : 4300000000ull;
        const U64 firstBlock = (s == 0) ? 0 : 13;
        ImageRenderer sequence;
        std::vector<U8> own(ImageRenderer::MAX_IMAGE_BYTES);
        sequence.init(7, &own[0]);
        U32 wrapsX = 0;
        U32 wrapsY = 0;
        ImageRect previous = {0, 0, 0, 0};
        for (U32 i = 0; i < frames; i++) {
            const ImageParams frame = params(7, firstBlock + i, i * stepNs, PIXEL_BAYER_RG8, width, height);
            const ImageRect box = ImageRenderer::mascotBox(frame);
            wrapsX += ((i > 0) && (box.x0 < previous.x0)) ? 1 : 0;
            wrapsY += ((i > 0) && (box.y0 < previous.y0)) ? 1 : 0;
            previous = box;
            const U32 frameSize = sequence.render(frame);
            ASSERT_EQ(std::vector<U8>(own.begin(), own.begin() + frameSize), renderFresh(frame)) << "width " << width << " frame " << i;
        }
        EXPECT_GE(wrapsX, 2u) << "width " << width;
        EXPECT_GE(wrapsY, 1u) << "width " << width;
    }
}

}  // namespace Test
}  // namespace CamSim
}  // namespace Blackfly
