// ======================================================================
// \title  CoreHarness.cpp
// \brief  Test harness around CameraCore
// ======================================================================
#include "Blackfly/CameraSimulator/test/ut/CoreHarness.hpp"

#include <gtest/gtest.h>
#include <cstring>

#include "Blackfly/CameraSimulator/RegisterAddresses.hpp"

namespace Blackfly {
namespace CamSim {
namespace Test {

U64 loadLe(const U8* bytes, U32 count) {
    U64 value = 0;
    for (U32 i = 0; i < count; i++) {
        value |= static_cast<U64>(bytes[i]) << (8 * i);
    }
    return value;
}

void storeLe(U8* bytes, U64 value, U32 count) {
    for (U32 i = 0; i < count; i++) {
        bytes[i] = static_cast<U8>(value >> (8 * i));
    }
}

CoreHarness::CoreHarness(U32 slot) : pumpOnAck(false), leadersAfterAck(0), nowNs(0), requestId(0), m_image(IMAGE_BUFFER_BYTES) {
    this->core.init(slot, &this->m_image[0], this);
    this->core.powerUp(0);
}

void CoreHarness::streamBytes(U64 blockId, StreamPart part, const U8* bytes, U32 sizeBytes) {
    (void)blockId;
    ASSERT_LT(static_cast<U32>(part), 3u);
    this->sunk[part].insert(this->sunk[part].end(), bytes, bytes + sizeBytes);
}

void CoreHarness::sendAck(const U8* bytes, U32 sizeBytes) {
    Ack ack;
    ack.bytes.assign(bytes, bytes + sizeBytes);
    ack.timeNs = this->nowNs;
    this->acks.push_back(ack);
    std::vector<U8> record;
    for (U32 i = 0; this->pumpOnAck && (i < 100000) && this->record(record); i++) {
        if ((record.size() == LEADER_BYTES) && (loadLe(&record[0], 4) == PREFIX_LEADER)) {
            this->leadersAfterAck++;
        }
    }
}

void CoreHarness::logLine(const char* text) {
    this->log.push_back(text);
}

std::vector<U8> CoreHarness::build(U16 command, U16 requestId, const std::vector<U8>& body, U16 flags) {
    std::vector<U8> bytes(GENCP_HEADER_BYTES + body.size());
    storeLe(&bytes[0], PREFIX_CONTROL, 4);
    storeLe(&bytes[4], flags, 2);
    storeLe(&bytes[6], command, 2);
    storeLe(&bytes[8], body.size(), 2);
    storeLe(&bytes[10], requestId, 2);
    if (!body.empty()) {
        (void)::memcpy(&bytes[GENCP_HEADER_BYTES], &body[0], body.size());
    }
    return bytes;
}

std::vector<U8> CoreHarness::readBody(U64 address, U16 count) {
    std::vector<U8> body(12);
    storeLe(&body[0], address, 8);
    storeLe(&body[8], 0, 2);
    storeLe(&body[10], count, 2);
    return body;
}

std::vector<U8> CoreHarness::writeBody(U64 address, const std::vector<U8>& data) {
    std::vector<U8> body(8 + data.size());
    storeLe(&body[0], address, 8);
    if (!data.empty()) {
        (void)::memcpy(&body[8], &data[0], data.size());
    }
    return body;
}

U32 CoreHarness::send(const std::vector<U8>& bytes) {
    const size_t before = this->acks.size();
    this->core.handleCommand(&bytes[0], static_cast<U32>(bytes.size()), this->nowNs);
    return static_cast<U32>(this->acks.size() - before);
}

Ack CoreHarness::read(U64 address, U16 count) {
    const U32 got = this->send(build(COMMAND_READMEM, ++this->requestId, readBody(address, count)));
    EXPECT_EQ(got, 1u) << "read of 0x" << std::hex << address;
    if (got == 0) {
        return Ack{std::vector<U8>(16, 0xEE), 0};
    }
    return this->acks.back();
}

U32 CoreHarness::readValue(U64 address) {
    const Ack ack = this->read(address, 4);
    EXPECT_EQ(ack.status(), STATUS_SUCCESS) << "read of 0x" << std::hex << address;
    return ack.value();
}

Ack CoreHarness::writeBytes(U64 address, const std::vector<U8>& data) {
    const U32 got = this->send(build(COMMAND_WRITEMEM, ++this->requestId, writeBody(address, data)));
    if (got == 0) {
        // A pending command: its acknowledgements come with time, the last within 1 s
        for (U32 i = 0; (i < 100) && (this->acks.empty() || (this->acks.back().command() == ACK_PENDING) ||
                                      (this->acks.back().requestId() != this->requestId));
             i++) {
            this->advance(10 * NS_PER_MS);
        }
    }
    EXPECT_FALSE(this->acks.empty());
    if (this->acks.empty()) {
        return Ack{std::vector<U8>(16, 0xEE), 0};
    }
    return this->acks.back();
}

Ack CoreHarness::write(U64 address, U32 value) {
    std::vector<U8> data(4);
    storeLe(&data[0], value, 4);
    return this->writeBytes(address, data);
}

void CoreHarness::advance(U64 durationNs) {
    const U64 target = this->nowNs + durationNs;
    for (U32 i = 0; i < 100000; i++) {
        const U64 deadline = this->core.nextDeadlineNs();
        if (deadline > target) {
            break;
        }
        this->nowNs = (deadline > this->nowNs) ? deadline : this->nowNs;
        this->core.service(this->nowNs);
    }
    this->nowNs = target;
    this->core.service(this->nowNs);
}

void CoreHarness::advanceDraining(U64 durationNs) {
    const U64 target = this->nowNs + durationNs;
    for (U32 i = 0; i < 100000; i++) {
        const U64 deadline = this->core.nextDeadlineNs();
        if (deadline > target) {
            break;
        }
        this->nowNs = (deadline > this->nowNs) ? deadline : this->nowNs;
        this->core.service(this->nowNs);
        (void)this->drain();
    }
    this->nowNs = target;
    this->core.service(this->nowNs);
    (void)this->drain();
}

bool CoreHarness::record(std::vector<U8>& bytes) {
    const U8* data = nullptr;
    U32 size = 0;
    if (!this->core.streamRecord(data, size, this->nowNs)) {
        return false;
    }
    bytes.assign(data, data + size);
    this->core.streamRecordSent();
    return true;
}

bool CoreHarness::frame(Frame& out) {
    out = Frame();
    if (!this->record(out.leader)) {
        return false;
    }
    EXPECT_EQ(out.leader.size(), LEADER_BYTES);
    EXPECT_EQ(loadLe(&out.leader[0], 4), PREFIX_LEADER);
    std::vector<U8> bytes;
    // Bounded: the largest payload in 1024-byte transfers, plus two final transfers and the trailer
    for (U32 i = 0; i < 80000; i++) {
        if (!this->record(bytes)) {
            ADD_FAILURE() << "frame without trailer";
            return false;
        }
        if ((bytes.size() == TRAILER_BYTES) && (loadLe(&bytes[0], 4) == PREFIX_TRAILER)) {
            out.trailer = bytes;
            return true;
        }
        out.transfers.push_back(static_cast<U32>(bytes.size()));
        out.payload.insert(out.payload.end(), bytes.begin(), bytes.end());
    }
    ADD_FAILURE() << "frame too long";
    return false;
}

U32 CoreHarness::drain() {
    U32 count = 0;
    Frame one;
    for (U32 i = 0; (i < 64) && this->frame(one); i++) {
        this->frames.push_back(one);
        count++;
    }
    return count;
}

void CoreHarness::setUpStream(U32 transferSize) {
    const U32 payload = this->readValue(Addr::PAYLOAD_SIZE);
    EXPECT_EQ(this->write(SIRM_CONTROL_ADDRESS, 0).status(), STATUS_SUCCESS);
    EXPECT_EQ(this->write(SIRM_TRANSFER_SIZE_ADDRESS, transferSize).status(), STATUS_SUCCESS);
    EXPECT_EQ(this->write(SIRM_TRANSFER_COUNT_ADDRESS, payload / transferSize).status(), STATUS_SUCCESS);
    EXPECT_EQ(this->write(SIRM_FINAL1_SIZE_ADDRESS, payload % transferSize).status(), STATUS_SUCCESS);
    EXPECT_EQ(this->write(SIRM_FINAL2_SIZE_ADDRESS, 0).status(), STATUS_SUCCESS);
    EXPECT_EQ(this->write(SIRM_CONTROL_ADDRESS, 1).status(), STATUS_SUCCESS);
}

void CoreHarness::setSize(U32 pixelFormat, U32 width, U32 height) {
    EXPECT_EQ(this->write(Addr::PIXEL_FORMAT, pixelFormat).status(), STATUS_SUCCESS);
    EXPECT_EQ(this->write(Addr::WIDTH, width).status(), STATUS_SUCCESS);
    EXPECT_EQ(this->write(Addr::HEIGHT, height).status(), STATUS_SUCCESS);
}

U32 CoreHarness::logCount(const char* needle) const {
    U32 count = 0;
    for (size_t i = 0; i < this->log.size(); i++) {
        if (this->log[i].find(needle) != std::string::npos) {
            count++;
        }
    }
    return count;
}

}  // namespace Test
}  // namespace CamSim
}  // namespace Blackfly
