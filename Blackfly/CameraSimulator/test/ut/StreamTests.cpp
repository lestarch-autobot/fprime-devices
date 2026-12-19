// ======================================================================
// \title  StreamTests.cpp
// \brief  Unit tests of the acquisition engine and the stream records
// ======================================================================
#include <gtest/gtest.h>

#include "Blackfly/CameraSimulator/RegisterAddresses.hpp"
#include "Blackfly/CameraSimulator/test/ut/CoreHarness.hpp"

namespace Blackfly {
namespace CamSim {
namespace Test {

namespace {

const U32 TRIGGER_SOURCE_SOFTWARE = 31;  // enumeration values of the device description
const U32 TRIGGER_SOURCE_LINE0 = 0;
const U32 ACQUISITION_MODE_CONTINUOUS = 0;
const U32 ACQUISITION_MODE_SINGLE = 1;
const U32 ACQUISITION_MODE_MULTI = 2;
const U64 TWO_SECONDS_NS = 2000 * NS_PER_MS;

struct StreamSetUp {
    U32 width;
    U32 height;
    U32 transferSize;
    U32 transferCount;
    U32 final1;
    U32 final2;
    std::vector<U32> expected;  //!< sizes of the payload transfers
};

void program(CoreHarness& h, U32 size, U32 count, U32 final1, U32 final2) {
    ASSERT_EQ(h.write(SIRM_CONTROL_ADDRESS, 0).status(), STATUS_SUCCESS);
    ASSERT_EQ(h.write(SIRM_TRANSFER_SIZE_ADDRESS, size).status(), STATUS_SUCCESS);
    ASSERT_EQ(h.write(SIRM_TRANSFER_COUNT_ADDRESS, count).status(), STATUS_SUCCESS);
    ASSERT_EQ(h.write(SIRM_FINAL1_SIZE_ADDRESS, final1).status(), STATUS_SUCCESS);
    ASSERT_EQ(h.write(SIRM_FINAL2_SIZE_ADDRESS, final2).status(), STATUS_SUCCESS);
    ASSERT_EQ(h.write(SIRM_CONTROL_ADDRESS, 1).status(), STATUS_SUCCESS);
}

void start(CoreHarness& h) {
    ASSERT_EQ(h.write(Addr::ACQUISITION_START, 1).status(), STATUS_SUCCESS);
    ASSERT_TRUE(h.core.acquiring());
}

//! Take stream records until none is ready. \return number of leaders among them
U32 takeAll(CoreHarness& h, U32& records) {
    U32 leaders = 0;
    std::vector<U8> bytes;
    records = 0;
    for (U32 i = 0; (i < 100000) && h.record(bytes); i++) {
        records++;
        if ((bytes.size() == LEADER_BYTES) && (loadLe(&bytes[0], 4) == PREFIX_LEADER)) {
            leaders++;
        }
    }
    return leaders;
}

}  // namespace

TEST(Stream, FrameSequence) {
    const StreamSetUp setUps[] = {
        {1920, 1200, 1048576, 2, 206848, 0, {1048576, 1048576, 206848}},
        {1920, 1200, 1048576, 2, 204800, 2048, {1048576, 1048576, 204800, 2048}},
        {800, 256, 102400, 2, 0, 0, {102400, 102400}},
        {800, 256, 65536, 3, 0, 8192, {65536, 65536, 65536, 8192}},
    };
    for (U32 s = 0; s < FW_NUM_ARRAY_ELEMENTS(setUps); s++) {
        SCOPED_TRACE(s);
        const StreamSetUp& setUp = setUps[s];
        CoreHarness h(3);
        h.setSize(PIXEL_BAYER_RG8, setUp.width, setUp.height);
        program(h, setUp.transferSize, setUp.transferCount, setUp.final1, setUp.final2);
        start(h);
        const U64 periodNs = h.core.registers().framePeriodNs();
        h.advanceDraining(3 * periodNs + 50 * NS_PER_MS);
        ASSERT_GE(h.frames.size(), 3u);
        for (size_t i = 0; i < h.frames.size(); i++) {
            const Frame& frame = h.frames[i];
            // leader: prefix, size, block ID, payload type image, timestamp, format, size, offsets
            ASSERT_EQ(frame.leader.size(), LEADER_BYTES);
            EXPECT_EQ(loadLe(&frame.leader[0], 4), PREFIX_LEADER);
            EXPECT_EQ(loadLe(&frame.leader[6], 2), LEADER_BYTES);
            EXPECT_EQ(frame.blockId(), i);
            EXPECT_EQ(loadLe(&frame.leader[18], 2), 1u);
            EXPECT_EQ(loadLe(&frame.leader[28], 4), static_cast<U64>(PIXEL_BAYER_RG8));
            EXPECT_EQ(loadLe(&frame.leader[32], 4), setUp.width);
            EXPECT_EQ(loadLe(&frame.leader[36], 4), setUp.height);
            EXPECT_EQ(loadLe(&frame.leader[40], 4), 0u);
            EXPECT_EQ(loadLe(&frame.leader[44], 4), 0u);
            if (i > 0) {
                EXPECT_EQ(frame.timestampNs() - h.frames[i - 1].timestampNs(), periodNs);
            }
            EXPECT_EQ(frame.transfers, setUp.expected);
            // trailer: prefix, size, block ID, status, valid payload, lines
            ASSERT_EQ(frame.trailer.size(), TRAILER_BYTES);
            EXPECT_EQ(loadLe(&frame.trailer[0], 4), PREFIX_TRAILER);
            EXPECT_EQ(loadLe(&frame.trailer[6], 2), TRAILER_BYTES);
            EXPECT_EQ(loadLe(&frame.trailer[8], 8), i);
            EXPECT_EQ(frame.trailerStatus(), 0u);
            EXPECT_EQ(frame.validPayload(), setUp.width * setUp.height);
            EXPECT_EQ(loadLe(&frame.trailer[28], 4), setUp.height);
        }
        // the block ID continues over a stop and start while the stream stays enabled
        const U64 last = h.frames.back().blockId();
        ASSERT_EQ(h.write(Addr::ACQUISITION_STOP, 1).status(), STATUS_SUCCESS);
        (void)h.drain();
        h.frames.clear();
        h.advance(500 * NS_PER_MS);
        start(h);
        h.advanceDraining(periodNs + 50 * NS_PER_MS);
        ASSERT_GE(h.frames.size(), 1u);
        EXPECT_GT(h.frames[0].blockId(), last);
        EXPECT_EQ(h.logCount("LATE"), 0u);
    }
}

TEST(Stream, AcquisitionModes) {
    CoreHarness h;
    h.setSize(PIXEL_MONO8, 800, 256);
    h.setUpStream();
    const U64 periodNs = h.core.registers().framePeriodNs();
    // SingleFrame: one frame, then the acquisition has ended by itself
    ASSERT_EQ(h.write(Addr::ACQUISITION_MODE, ACQUISITION_MODE_SINGLE).status(), STATUS_SUCCESS);
    start(h);
    h.advanceDraining(TWO_SECONDS_NS);
    EXPECT_EQ(h.frames.size(), 1u);
    EXPECT_FALSE(h.core.acquiring());
    EXPECT_EQ(h.write(Addr::WIDTH, 800).status(), STATUS_SUCCESS);  // unlocked again
    // MultiFrame: AcquisitionFrameCount frames
    h.frames.clear();
    ASSERT_EQ(h.write(Addr::ACQUISITION_MODE, ACQUISITION_MODE_MULTI).status(), STATUS_SUCCESS);
    ASSERT_EQ(h.write(Addr::ACQUISITION_FRAME_COUNT, 4).status(), STATUS_SUCCESS);
    start(h);
    h.advanceDraining(TWO_SECONDS_NS + 10 * periodNs);
    EXPECT_EQ(h.frames.size(), 4u);
    EXPECT_FALSE(h.core.acquiring());
    // Continuous: frames until the stop
    h.frames.clear();
    ASSERT_EQ(h.write(Addr::ACQUISITION_MODE, ACQUISITION_MODE_CONTINUOUS).status(), STATUS_SUCCESS);
    start(h);
    h.advanceDraining(20 * periodNs);
    EXPECT_GE(h.frames.size(), 19u);
    EXPECT_TRUE(h.core.acquiring());
}

TEST(Stream, PayloadSize) {
    struct Format {
        U32 pixelFormat;
        U32 bitsPerPixel;
    };
    const Format formats[] = {{PIXEL_MONO8, 8},      {PIXEL_BAYER_RG8, 8},    {PIXEL_BAYER_RG16, 16},
                              {PIXEL_BAYER_RG10P, 10}, {PIXEL_BAYER_RG12P, 12}, {PIXEL_RGB8_PACKED, 24}};
    const U32 sizes[][2] = {{800, 256}, {1920, 1200}, {SENSOR_WIDTH_PIXELS, SENSOR_HEIGHT_PIXELS}};
    CoreHarness h;
    for (U32 f = 0; f < FW_NUM_ARRAY_ELEMENTS(formats); f++) {
        for (U32 s = 0; s < FW_NUM_ARRAY_ELEMENTS(sizes); s++) {
            SCOPED_TRACE(testing::Message() << std::hex << formats[f].pixelFormat << std::dec << " " << sizes[s][0]);
            h.setSize(formats[f].pixelFormat, sizes[s][0], sizes[s][1]);
            const U32 expected = static_cast<U32>((static_cast<U64>(sizes[s][0]) * sizes[s][1] * formats[f].bitsPerPixel) / 8);
            EXPECT_EQ(h.readValue(Addr::PAYLOAD_SIZE), expected);
            EXPECT_EQ(RegisterModel::payloadBytes(formats[f].pixelFormat, sizes[s][0], sizes[s][1]), expected);
            h.setUpStream();
            start(h);
            Frame frame;
            h.advance(h.core.registers().framePeriodNs() + 300 * NS_PER_MS);
            ASSERT_TRUE(h.frame(frame));
            EXPECT_EQ(frame.payload.size(), expected);
            EXPECT_EQ(frame.validPayload(), expected);
            EXPECT_EQ(frame.trailerStatus(), 0u);
            EXPECT_EQ(loadLe(&frame.leader[28], 4), static_cast<U64>(formats[f].pixelFormat));
            ASSERT_EQ(h.write(Addr::ACQUISITION_STOP, 1).status(), STATUS_SUCCESS);
            ASSERT_EQ(h.write(SIRM_CONTROL_ADDRESS, 0).status(), STATUS_SUCCESS);
            h.advance(200 * NS_PER_MS);
        }
    }
    EXPECT_EQ(RegisterModel::payloadBytes(0x01080099u, 800, 256), 0u);
}

TEST(Stream, StopEndsFrames) {
    CoreHarness h;
    h.setSize(PIXEL_BAYER_RG8, 1920, 1200);
    h.setUpStream(65536);
    start(h);
    const U64 periodNs = h.core.registers().framePeriodNs();
    h.advanceDraining(3 * periodNs);
    ASSERT_GE(h.frames.size(), 2u);
    // one frame in flight (leader and one transfer read), more waiting
    h.advance(4 * periodNs);
    std::vector<U8> bytes;
    ASSERT_TRUE(h.record(bytes));
    ASSERT_EQ(bytes.size(), LEADER_BYTES);
    ASSERT_TRUE(h.record(bytes));
    EXPECT_GE(h.readValue(Addr::TRANSFER_QUEUE_CURRENT_BLOCK_COUNT), 2u);
    ASSERT_EQ(h.write(Addr::ACQUISITION_STOP, 1).status(), STATUS_SUCCESS);
    EXPECT_FALSE(h.core.acquiring());
    EXPECT_EQ(h.readValue(Addr::TRANSFER_QUEUE_CURRENT_BLOCK_COUNT), 0u);
    // the frame in flight is finished; no leader follows the acknowledgement
    U32 records = 0;
    EXPECT_EQ(takeAll(h, records), 0u);
    EXPECT_GT(records, 1u);
    h.advance(TWO_SECONDS_NS);
    EXPECT_EQ(takeAll(h, records), 0u);
    EXPECT_EQ(records, 0u);
    // a second stop is accepted
    EXPECT_EQ(h.write(Addr::ACQUISITION_STOP, 1).status(), STATUS_SUCCESS);
}

TEST(Stream, PayloadTruncated) {
    CoreHarness h;
    h.setSize(PIXEL_BAYER_RG8, 1920, 1200);
    // 10 transfers of 65536 bytes hold less than the 2304000-byte payload
    program(h, 65536, 10, 1024, 0);
    start(h);
    h.advanceDraining(2 * h.core.registers().framePeriodNs() + 50 * NS_PER_MS);
    ASSERT_GE(h.frames.size(), 2u);
    for (size_t i = 0; i < h.frames.size(); i++) {
        EXPECT_EQ(h.frames[i].payload.size(), 10u * 65536u + 1024u);
        EXPECT_EQ(h.frames[i].transfers.size(), 11u);
        EXPECT_EQ(h.frames[i].trailerStatus(), TRAILER_STATUS_TRUNCATED);
        EXPECT_EQ(h.frames[i].validPayload(), 10u * 65536u + 1024u);
        EXPECT_EQ(h.frames[i].blockId(), i);
    }
    EXPECT_EQ(h.logCount(" 0xA101"), static_cast<U32>(h.frames.size()));
    // the cut payload is the start of the whole one
    const std::vector<U8> cut = h.frames[0].payload;
    CoreHarness whole;
    whole.setSize(PIXEL_BAYER_RG8, 1920, 1200);
    whole.setUpStream();
    start(whole);
    whole.advanceDraining(whole.core.registers().framePeriodNs() + 50 * NS_PER_MS);
    ASSERT_GE(whole.frames.size(), 1u);
    EXPECT_EQ(whole.frames[0].trailerStatus(), 0u);
    EXPECT_TRUE(std::equal(cut.begin(), cut.end(), whole.frames[0].payload.begin()));
    // no transfers programmed at all: leader and trailer only
    CoreHarness none;
    none.setSize(PIXEL_BAYER_RG8, 800, 256);
    program(none, 0, 0, 0, 0);
    start(none);
    none.advanceDraining(none.core.registers().framePeriodNs() + 50 * NS_PER_MS);
    ASSERT_GE(none.frames.size(), 1u);
    EXPECT_TRUE(none.frames[0].payload.empty());
    EXPECT_EQ(none.frames[0].trailerStatus(), TRAILER_STATUS_TRUNCATED);
}

TEST(Stream, QueueDrops) {
    CoreHarness h;
    h.setSize(PIXEL_BAYER_RG8, 800, 256);
    h.setUpStream();
    start(h);
    const U64 periodNs = h.core.registers().framePeriodNs();
    // nothing is read for 15 periods: nine frames wait, the rest are dropped
    h.advance(15 * periodNs + periodNs / 2);
    EXPECT_EQ(h.readValue(Addr::TRANSFER_QUEUE_CURRENT_BLOCK_COUNT), FRAME_QUEUE_DEPTH);
    const U32 dropped = h.readValue(Addr::TRANSFER_QUEUE_OVERFLOW_COUNT);
    EXPECT_GE(dropped, 5u);
    EXPECT_EQ(h.core.framesDropped(), dropped);
    EXPECT_EQ(h.logCount("DROPPED"), dropped);
    EXPECT_EQ(h.drain(), FRAME_QUEUE_DEPTH);
    for (U32 i = 0; i < FRAME_QUEUE_DEPTH; i++) {
        EXPECT_EQ(h.frames[i].blockId(), i);
        EXPECT_EQ(h.frames[i].payload.size(), 800u * 256u);
    }
    // the next frame shows the gap in the block ID
    h.frames.clear();
    h.advanceDraining(periodNs);
    ASSERT_EQ(h.frames.size(), 1u);
    EXPECT_EQ(h.frames[0].blockId(), FRAME_QUEUE_DEPTH + dropped);
    // frames made with the stream disabled go nowhere
    CoreHarness off;
    off.setSize(PIXEL_BAYER_RG8, 800, 256);
    start(off);
    off.advanceDraining(5 * periodNs);
    EXPECT_TRUE(off.frames.empty());
    EXPECT_EQ(off.core.framesDropped(), 0u);
}

TEST(Stream, StreamReset) {
    CoreHarness h;
    h.setSize(PIXEL_BAYER_RG8, 1920, 1200);
    h.setUpStream(65536);
    start(h);
    const U64 periodNs = h.core.registers().framePeriodNs();
    h.advance(5 * periodNs);  // frames wait
    std::vector<U8> bytes;
    ASSERT_TRUE(h.record(bytes));
    ASSERT_TRUE(h.record(bytes));
    EXPECT_GE(h.readValue(Addr::TRANSFER_QUEUE_CURRENT_BLOCK_COUNT), 3u);
    h.core.streamReset(h.nowNs);
    EXPECT_FALSE(h.core.acquiring());
    // neither the rest of the frame in flight nor a queued frame arrives
    EXPECT_FALSE(h.record(bytes));
    EXPECT_EQ(h.logCount("ABANDONED"), 1u);
    h.advance(TWO_SECONDS_NS);
    EXPECT_FALSE(h.record(bytes));
    EXPECT_EQ(h.readValue(Addr::TRANSFER_QUEUE_CURRENT_BLOCK_COUNT), 0u);
    // the registers keep their values and the locked ones are writable again
    EXPECT_EQ(h.readValue(Addr::WIDTH), 1920u);
    EXPECT_EQ(h.write(Addr::WIDTH, 1920).status(), STATUS_SUCCESS);
    // a reset with nothing in flight is accepted as well
    h.core.streamReset(h.nowNs);
    EXPECT_EQ(h.logCount("MSG stream RESET"), 2u);
    EXPECT_EQ(h.logCount("ABANDONED"), 1u);
    // a new start gives whole frames; the stream stayed enabled, so the block ID goes on
    start(h);
    h.advanceDraining(periodNs + 50 * NS_PER_MS);
    ASSERT_GE(h.frames.size(), 1u);
    EXPECT_GE(h.frames[0].blockId(), 5u);
    EXPECT_EQ(h.frames[0].trailerStatus(), 0u);
}

TEST(Stream, StopAckOrder) {
    // The socket server sends stream records right after an acknowledgement: with frames waiting
    // and none in flight, no leader may follow the acknowledgement of the stop
    CoreHarness h;
    h.setSize(PIXEL_BAYER_RG8, 800, 256);
    h.setUpStream();
    start(h);
    h.advance(5 * h.core.registers().framePeriodNs());
    ASSERT_GE(h.readValue(Addr::TRANSFER_QUEUE_CURRENT_BLOCK_COUNT), 4u);
    h.pumpOnAck = true;
    ASSERT_EQ(h.write(Addr::ACQUISITION_STOP, 1).status(), STATUS_SUCCESS);
    EXPECT_EQ(h.leadersAfterAck, 0u);
    // the same when the stream enable bit is cleared
    h.pumpOnAck = false;
    start(h);
    h.advance(5 * h.core.registers().framePeriodNs());
    ASSERT_GE(h.readValue(Addr::TRANSFER_QUEUE_CURRENT_BLOCK_COUNT), 4u);
    h.pumpOnAck = true;
    ASSERT_EQ(h.write(SIRM_CONTROL_ADDRESS, 0).status(), STATUS_SUCCESS);
    EXPECT_EQ(h.leadersAfterAck, 0u);
}

TEST(Stream, TriggerModeOnWhileAcquiring) {
    CoreHarness h;
    h.setSize(PIXEL_BAYER_RG8, 800, 256);
    h.setUpStream();
    ASSERT_EQ(h.write(Addr::TRIGGER_SOURCE, TRIGGER_SOURCE_SOFTWARE).status(), STATUS_SUCCESS);
    start(h);
    h.advanceDraining(3 * h.core.registers().framePeriodNs() + NS_PER_MS);
    const size_t before = h.frames.size();
    ASSERT_GE(before, 2u);
    // free-running frames end when TriggerMode goes on
    ASSERT_EQ(h.write(Addr::TRIGGER_MODE, 1).status(), STATUS_SUCCESS);
    h.drain();
    h.advanceDraining(TWO_SECONDS_NS);
    EXPECT_EQ(h.frames.size(), before);
    // each software trigger gives one frame
    EXPECT_EQ(h.write(Addr::TRIGGER_SOFTWARE, 1).status(), STATUS_SUCCESS);
    h.advanceDraining(TWO_SECONDS_NS);
    EXPECT_EQ(h.frames.size(), before + 1);
}

TEST(Stream, SoftwareTrigger) {
    CoreHarness h;
    h.setSize(PIXEL_BAYER_RG8, 800, 256);
    h.setUpStream();
    ASSERT_EQ(h.write(Addr::TRIGGER_SOURCE, TRIGGER_SOURCE_SOFTWARE).status(), STATUS_SUCCESS);
    ASSERT_EQ(h.write(Addr::TRIGGER_MODE, 1).status(), STATUS_SUCCESS);
    // a trigger before the start gives nothing
    EXPECT_EQ(h.write(Addr::TRIGGER_SOFTWARE, 1).status(), STATUS_SUCCESS);
    start(h);
    h.advanceDraining(TWO_SECONDS_NS);
    EXPECT_TRUE(h.frames.empty());
    for (U32 i = 0; i < 5; i++) {
        const U64 before = h.nowNs;
        EXPECT_EQ(h.write(Addr::TRIGGER_SOFTWARE, 1).status(), STATUS_SUCCESS);
        EXPECT_EQ(h.drain(), 1u);
        ASSERT_EQ(h.frames.size(), i + 1);
        EXPECT_EQ(h.frames[i].blockId(), i);
        EXPECT_EQ(h.frames[i].timestampNs(), before);
        h.advanceDraining(300 * NS_PER_MS);
        EXPECT_EQ(h.frames.size(), i + 1);
    }
    h.advanceDraining(TWO_SECONDS_NS);
    EXPECT_EQ(h.frames.size(), 5u);
    // TriggerMode off while acquiring: frames follow the rate model again
    ASSERT_EQ(h.write(Addr::TRIGGER_MODE, 0).status(), STATUS_SUCCESS);
    h.advanceDraining(3 * h.core.registers().framePeriodNs() + NS_PER_MS);
    EXPECT_EQ(h.frames.size(), 8u);
}

TEST(Stream, LineTrigger) {
    CoreHarness h;
    h.setSize(PIXEL_BAYER_RG8, 800, 256);
    h.setUpStream();
    ASSERT_EQ(h.write(Addr::TRIGGER_SOURCE, TRIGGER_SOURCE_LINE0).status(), STATUS_SUCCESS);
    ASSERT_EQ(h.write(Addr::TRIGGER_MODE, 1).status(), STATUS_SUCCESS);
    start(h);
    h.advanceDraining(TWO_SECONDS_NS);
    EXPECT_TRUE(h.frames.empty());
    // a software trigger is not the selected source
    EXPECT_EQ(h.write(Addr::TRIGGER_SOFTWARE, 1).status(), STATUS_SUCCESS);
    h.advanceDraining(TWO_SECONDS_NS);
    EXPECT_TRUE(h.frames.empty());
    // control still answers
    EXPECT_EQ(h.readValue(Addr::WIDTH), 800u);
    EXPECT_EQ(h.write(Addr::EXPOSURE_TIME, h.core.registers().get(Addr::EXPOSURE_TIME)).status(), STATUS_SUCCESS);
    EXPECT_EQ(h.write(Addr::ACQUISITION_STOP, 1).status(), STATUS_SUCCESS);
    EXPECT_EQ(h.core.verdictCount(VERDICT_REJECTED), 0u);
}

TEST(Stream, StopMidFrameRestart) {
    CoreHarness h;
    h.setSize(PIXEL_BAYER_RG8, 1920, 1200);
    h.setUpStream(65536);
    start(h);
    const U64 periodNs = h.core.registers().framePeriodNs();
    h.advanceDraining(3 * periodNs);
    h.advance(3 * periodNs);
    std::vector<U8> bytes;
    ASSERT_TRUE(h.record(bytes));  // leader
    ASSERT_EQ(bytes.size(), LEADER_BYTES);
    const U64 oldBlock = loadLe(&bytes[8], 8);
    ASSERT_GE(oldBlock, 2u);
    ASSERT_TRUE(h.record(bytes));  // one payload transfer
    ASSERT_EQ(h.write(Addr::ACQUISITION_STOP, 1).status(), STATUS_SUCCESS);
    h.core.streamReset(h.nowNs);
    ASSERT_EQ(h.write(SIRM_CONTROL_ADDRESS, 0).status(), STATUS_SUCCESS);
    ASSERT_EQ(h.write(SIRM_CONTROL_ADDRESS, 1).status(), STATUS_SUCCESS);
    start(h);
    // the next stream record is a leader with block ID 0, and whole frames follow
    h.frames.clear();
    h.advanceDraining(2 * periodNs + 50 * NS_PER_MS);
    ASSERT_GE(h.frames.size(), 2u);
    EXPECT_EQ(h.frames[0].blockId(), 0u);
    EXPECT_EQ(h.frames[0].payload.size(), 1920u * 1200u);
    EXPECT_EQ(h.frames[0].trailerStatus(), 0u);
    EXPECT_EQ(h.frames[1].blockId(), 1u);
    EXPECT_EQ(h.logCount("ABANDONED"), 1u);
}

TEST(Stream, ResetRecordInFlight) {
    // The reset comes between streamRecord() and streamRecordSent(), as when the socket took a part of the record:
    // with the leader, a payload transfer and the trailer in flight
    for (U32 before = 0; before < 4; before++) {
        SCOPED_TRACE(before);
        CoreHarness h;
        h.setSize(PIXEL_BAYER_RG8, 64, 32);
        program(h, 1024, 2, 0, 0);  // leader, two payload transfers, trailer
        start(h);
        const U64 periodNs = h.core.registers().framePeriodNs();
        h.advance(3 * periodNs);  // frames wait
        std::vector<U8> bytes;
        std::vector<U8> wire[3];  // what the client got, by part
        for (U32 i = 0; i < before; i++) {
            ASSERT_TRUE(h.record(bytes));
            const U32 part = (i == 0) ? PART_LEADER : PART_PAYLOAD;
            wire[part].insert(wire[part].end(), bytes.begin(), bytes.end());
        }
        const U8* data = nullptr;
        U32 size = 0;
        ASSERT_TRUE(h.core.streamRecord(data, size, h.nowNs));
        const U32 expectedSize = (before == 0) ? LEADER_BYTES : ((before == 3) ? TRAILER_BYTES : 1024u);
        ASSERT_EQ(size, expectedSize);
        const U32 inFlight = (before == 0) ? PART_LEADER : ((before == 3) ? PART_TRAILER : PART_PAYLOAD);
        wire[inFlight].insert(wire[inFlight].end(), data, data + size);
        h.core.streamReset(h.nowNs);
        // the client programs other transfers while the record is in flight: the record stays what was handed out
        ASSERT_EQ(h.write(SIRM_TRANSFER_SIZE_ADDRESS, 512).status(), STATUS_SUCCESS);
        h.core.streamRecordSent();
        ASSERT_EQ(h.write(SIRM_TRANSFER_SIZE_ADDRESS, 1024).status(), STATUS_SUCCESS);
        // the record in flight went to the owner's copy like those before it, and nothing else did
        for (U32 part = 0; part < 3; part++) {
            SCOPED_TRACE(part);
            EXPECT_EQ(h.sunk[part], wire[part]);
        }
        if (before < 3) {
            // the image ends with the record in flight: its payload bytes are counted, no FRAME line of a whole image
            const char* const lines[3] = {"FRAME 0 0 0x0000 ABANDONED", "FRAME 0 1024 0x0000 ABANDONED", "FRAME 0 2048 0x0000 ABANDONED"};
            EXPECT_EQ(h.logCount(lines[before]), 1u);
            EXPECT_EQ(h.logCount("ABANDONED"), 1u);
            EXPECT_EQ(h.logCount("FRAME "), 1u);
            EXPECT_EQ(h.logCount("IMAGE "), 0u);
            EXPECT_EQ(h.core.framesSent(), 0u);
        } else {
            // the trailer in flight: the client has the whole image, which is logged and counted as one sent whole,
            // with the digest of the same image sent with no reset
            CoreHarness same;
            same.setSize(PIXEL_BAYER_RG8, 64, 32);
            program(same, 1024, 2, 0, 0);
            start(same);
            same.advance(3 * periodNs);
            Frame reference;
            ASSERT_TRUE(same.frame(reference));
            std::string image;
            for (size_t i = 0; i < same.log.size(); i++) {
                if (same.log[i].find("IMAGE 0 ") != std::string::npos) {
                    image = same.log[i];
                }
            }
            ASSERT_FALSE(image.empty());
            EXPECT_EQ(h.logCount(image.c_str()), 1u);
            EXPECT_EQ(h.logCount("IMAGE "), 1u);
            EXPECT_EQ(h.logCount("FRAME 0 2048 0x0000"), 1u);
            EXPECT_EQ(h.logCount("FRAME "), 1u);
            EXPECT_EQ(h.logCount("ABANDONED"), 0u);
            EXPECT_EQ(h.core.framesSent(), 1u);
            EXPECT_EQ(wire[PART_LEADER], reference.leader);
            EXPECT_EQ(wire[PART_PAYLOAD], reference.payload);
            EXPECT_EQ(wire[PART_TRAILER], reference.trailer);
        }
        const U32 abandoned = (before < 3) ? 1 : 0;
        const U32 sent = 1 - abandoned;
        // the frames that waited are gone and no record follows
        EXPECT_FALSE(h.record(bytes));
        EXPECT_EQ(h.logCount("ABANDONED"), abandoned);
        // a new acquisition whose first frame waits before the record in flight is done: that frame is whole
        ASSERT_EQ(h.write(SIRM_CONTROL_ADDRESS, 0).status(), STATUS_SUCCESS);
        ASSERT_EQ(h.write(SIRM_CONTROL_ADDRESS, 1).status(), STATUS_SUCCESS);
        start(h);
        h.advance(2 * periodNs);
        ASSERT_TRUE(h.core.streamRecord(data, size, h.nowNs));
        ASSERT_EQ(size, LEADER_BYTES);
        ASSERT_EQ(h.write(Addr::ACQUISITION_STOP, 1).status(), STATUS_SUCCESS);
        h.core.streamReset(h.nowNs);
        start(h);
        h.advance(2 * periodNs);  // frames of the third acquisition wait while the leader is still in flight
        h.core.streamRecordSent();
        EXPECT_EQ(h.logCount("ABANDONED"), abandoned + 1);
        Frame whole;
        ASSERT_TRUE(h.frame(whole));
        EXPECT_EQ(loadLe(&whole.leader[0], 4), PREFIX_LEADER);
        EXPECT_EQ(whole.payload.size(), 64u * 32u);
        EXPECT_EQ(whole.trailerStatus(), 0u);
        EXPECT_EQ(whole.validPayload(), 64u * 32u);
        EXPECT_EQ(h.core.framesSent(), sent + 1);
    }
}

}  // namespace Test
}  // namespace CamSim
}  // namespace Blackfly
