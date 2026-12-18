// ======================================================================
// \title  CoreTests.cpp
// \brief  Unit tests of the GenCP handler, register model and acquisition engine
// ======================================================================
#include <gtest/gtest.h>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

#include "Blackfly/CameraSimulator/Mascots.hpp"
#include "Blackfly/CameraSimulator/RegisterAddresses.hpp"
#include "Blackfly/CameraSimulator/RegisterTable.hpp"
#include "Blackfly/CameraSimulator/test/ut/CoreHarness.hpp"

namespace Blackfly {
namespace CamSim {
namespace Test {

namespace {

const U32 FILE_BYTES = 67623;  // size of the device description file in the manifest
const U32 ABRM_GENCP_VERSION = 0x0000;
const U32 ABRM_MANUFACTURER = 0x0004;
const U32 ABRM_MODEL = 0x0044;
const U32 ABRM_FAMILY = 0x0084;
const U32 ABRM_DEVICE_VERSION = 0x00C4;
const U32 ABRM_SERIAL = 0x0144;
const U32 ABRM_MAX_RESPONSE_MS = 0x01CC;
const U32 SBRM_U3V_VERSION = 0x10000;
const U32 SBRM_MAX_COMMAND = 0x10014;
const U32 SBRM_MAX_ACK = 0x10018;
const U32 UNMAPPED_ADDRESS = 0x00300000;

std::string text(const Ack& ack) {
    return std::string(reinterpret_cast<const char*>(&ack.bytes[GENCP_HEADER_BYTES]));
}

//! Start a free-running acquisition of small frames
void startSmall(CoreHarness& h, U32 width = 800, U32 height = 256) {
    h.setSize(PIXEL_BAYER_RG8, width, height);
    h.setUpStream();
    ASSERT_EQ(h.write(Addr::ACQUISITION_START, 1).status(), STATUS_SUCCESS);
}

struct TraceRow {
    U64 timeUs;
    bool out;
    bool ok;
    bool reset;  //!< the host cleared the halt of the stream endpoint: a RESET record
    std::vector<U8> bytes;
};

//! Control rows of a recorded trace: "<us> CTRL OUT|IN ep=.. rc=.. len=N : hex bytes"
std::vector<TraceRow> loadTrace(const std::string& name) {
    std::vector<TraceRow> rows;
    std::ifstream file((std::string(CAMSIM_TRUTH_DIR) + "/" + name).c_str());
    EXPECT_TRUE(file.good()) << name;
    std::string line;
    while (std::getline(file, line)) {
        std::istringstream words(line);
        std::string time, channel, direction, endpoint, result;
        words >> time >> channel >> direction >> endpoint >> result;
        TraceRow row;
        row.reset = (line.find("# clear-halt 0x81") == 0);
        if (row.reset) {
            row.timeUs = 0;
            row.out = false;
            row.ok = true;
            rows.push_back(row);
            continue;
        }
        if ((line.empty()) || (line[0] == '#') || (channel != "CTRL")) {
            continue;
        }
        row.timeUs = std::strtoull(time.c_str(), nullptr, 10);
        row.out = (direction == "OUT");
        row.ok = (result == "rc=OK");
        const size_t colon = line.find(" : ");
        if (colon != std::string::npos) {
            std::istringstream hex(line.substr(colon + 3));
            std::string byte;
            while (hex >> byte) {
                row.bytes.push_back(static_cast<U8>(std::strtoul(byte.c_str(), nullptr, 16)));
            }
        }
        rows.push_back(row);
    }
    return rows;
}

//! Replay the commands of a trace; every acknowledgement must equal the recorded one in command,
//! status, length field, request ID and size.
void replay(const std::string& name) {
    SCOPED_TRACE(name);
    const std::vector<TraceRow> rows = loadTrace(name);
    ASSERT_FALSE(rows.empty());
    CoreHarness h;
    const std::vector<U8> file(FILE_BYTES, 0x5A);
    h.core.registers().setFile(&file[0], FILE_BYTES);
    U64 lastOutUs = rows[0].timeUs;
    U32 compared = 0;
    size_t next = 0;  // next acknowledgement of h.acks to compare
    for (size_t i = 0; i < rows.size(); i++) {
        const TraceRow& row = rows[i];
        if (row.reset) {
            h.core.streamReset(h.nowNs);
            continue;
        }
        if (row.out) {
            // As long after the previous command as on the camera; frames leave meanwhile
            h.advanceDraining((row.timeUs - lastOutUs) * 1000);
            lastOutUs = row.timeUs;
            next = h.acks.size();
            (void)h.send(row.bytes);
            continue;
        }
        if (!row.ok) {
            h.advanceDraining(300 * NS_PER_MS);
            EXPECT_EQ(h.acks.size(), next) << "answer where the camera gave none, row " << i;
            next = h.acks.size();
            continue;
        }
        for (U32 step = 0; (step < 200) && (h.acks.size() <= next); step++) {
            h.advanceDraining(5 * NS_PER_MS);
        }
        ASSERT_GT(h.acks.size(), next) << "no answer, row " << i;
        const Ack& got = h.acks[next++];
        compared++;
        EXPECT_EQ(got.bytes.size(), row.bytes.size()) << "row " << i;
        EXPECT_EQ(got.command(), loadLe(&row.bytes[6], 2)) << "row " << i;
        EXPECT_EQ(got.status(), loadLe(&row.bytes[4], 2)) << "row " << i;
        EXPECT_EQ(got.length(), loadLe(&row.bytes[8], 2)) << "row " << i;
        EXPECT_EQ(got.requestId(), loadLe(&row.bytes[10], 2)) << "row " << i;
    }
    EXPECT_GT(compared, 10u);
    EXPECT_EQ(h.core.verdictCount(VERDICT_UNMODELLED) + h.logCount("LATE"), h.core.verdictCount(VERDICT_UNMODELLED));
}

}  // namespace

// ----------------------------------------------------------------------
// GenCP
// ----------------------------------------------------------------------

TEST(Control, GenCpFraming) {
    CoreHarness h;
    // READMEM: 12-byte header, 8-byte address, 2 reserved, 2-byte count
    std::vector<U8> command(24, 0);
    const U8 readWidth[24] = {0x55, 0x33, 0x56, 0x43, 0x00, 0x40, 0x00, 0x08, 0x0C, 0x00, 0x34, 0x12,
                              0x84, 0x10, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x00};
    command.assign(readWidth, readWidth + sizeof readWidth);
    ASSERT_EQ(h.send(command), 1u);
    const U8 readAck[16] = {0x55, 0x33, 0x56, 0x43, 0x00, 0x00, 0x01, 0x08, 0x04, 0x00, 0x34, 0x12, 0xC8, 0x14, 0x00, 0x00};
    ASSERT_EQ(h.acks.back().bytes.size(), sizeof readAck);
    EXPECT_EQ(0, ::memcmp(&h.acks.back().bytes[0], readAck, sizeof readAck));
    // WRITEMEM: header, address, data; the acknowledgement holds two reserved bytes and the length written
    const U8 writeWidth[24] = {0x55, 0x33, 0x56, 0x43, 0x00, 0x40, 0x02, 0x08, 0x0C, 0x00, 0x35, 0x12,
                               0x84, 0x10, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x07, 0x00, 0x00};
    command.assign(writeWidth, writeWidth + sizeof writeWidth);
    ASSERT_EQ(h.send(command), 1u);
    const U8 writeAck[16] = {0x55, 0x33, 0x56, 0x43, 0x00, 0x00, 0x03, 0x08, 0x04, 0x00, 0x35, 0x12, 0x00, 0x00, 0x04, 0x00};
    ASSERT_EQ(h.acks.back().bytes.size(), sizeof writeAck);
    EXPECT_EQ(0, ::memcmp(&h.acks.back().bytes[0], writeAck, sizeof writeAck));
    EXPECT_EQ(h.readValue(Addr::WIDTH), 1920u);
    // The harness builder gives the same bytes as the literal
    EXPECT_EQ(CoreHarness::build(COMMAND_READMEM, 0x1234, CoreHarness::readBody(Addr::WIDTH, 4)),
              std::vector<U8>(readWidth, readWidth + sizeof readWidth));
}

TEST(Control, RegisterReadAll) {
    CoreHarness h;
    U32 readable = 0;
    for (U32 i = 0; i < REG_COUNT; i++) {
        const RegDef& reg = REG_DEFS[i];
        const Ack ack = h.read(reg.address, reg.lengthBytes);
        if (reg.access == ACCESS_WO) {
            EXPECT_NE(ack.status(), STATUS_INVALID_ADDRESS) << std::hex << reg.address;
            continue;
        }
        readable++;
        EXPECT_EQ(ack.status(), STATUS_SUCCESS) << std::hex << reg.address;
        EXPECT_EQ(ack.command(), COMMAND_READMEM + 1);
        EXPECT_EQ(ack.length(), reg.lengthBytes) << std::hex << reg.address;
        EXPECT_EQ(ack.bytes.size(), GENCP_HEADER_BYTES + reg.lengthBytes) << std::hex << reg.address;
        // The rate registers are computed by the rate model at power-up; the serial number is the slot's
        const bool computed = (reg.address == ABRM_SERIAL) || (reg.address == Addr::ACQUISITION_FRAME_RATE) ||
                              (reg.address == Addr::ACQUISITION_FRAME_RATE_MAX) || (reg.address == Addr::ACQUISITION_RESULTING_FRAME_RATE);
        if (!computed) {
            EXPECT_EQ(0, ::memcmp(&ack.bytes[GENCP_HEADER_BYTES], &POWER_UP[reg.powerUpOffset], reg.lengthBytes)) << std::hex << reg.address;
        }
    }
    EXPECT_GT(readable, 250u);
    EXPECT_EQ(h.core.verdictCount(VERDICT_ACCEPTED), REG_COUNT);
    EXPECT_EQ(h.core.verdictCount(VERDICT_UNMODELLED), 0u);
}

TEST(Control, RegisterWriteAll) {
    CoreHarness h;
    U32 ranged = 0;
    U32 plain = 0;
    for (U32 i = 0; i < REG_COUNT; i++) {
        const RegDef& reg = REG_DEFS[i];
        if ((reg.access != ACCESS_RW) || (reg.lengthBytes != 4)) {
            continue;
        }
        h.core.powerUp(h.nowNs);
        if (reg.address == Addr::ACQUISITION_FRAME_RATE) {
            // with the enable off this register follows the resulting rate
            EXPECT_EQ(h.write(Addr::ACQUISITION_FRAME_RATE_ENABLE, 1).status(), STATUS_SUCCESS);
        }
        const bool hasRange = (reg.feature != NO_FEATURE) && (FEATURE_DEFS[reg.feature].minAddress != NO_ADDRESS) &&
                              (FEATURE_DEFS[reg.feature].maxAddress != NO_ADDRESS);
        if (hasRange) {
            const FeatureDef& feature = FEATURE_DEFS[reg.feature];
            const U32 minimum = h.core.registers().get(feature.minAddress);
            const U32 maximum = h.core.registers().get(feature.maxAddress);
            EXPECT_EQ(h.write(reg.address, minimum).status(), STATUS_SUCCESS) << feature.name << " minimum " << minimum;
            EXPECT_EQ(h.readValue(reg.address), minimum) << feature.name;
            EXPECT_EQ(h.write(reg.address, maximum).status(), STATUS_SUCCESS) << feature.name << " maximum " << maximum;
            EXPECT_EQ(h.readValue(reg.address), maximum) << feature.name;
            ranged++;
        } else {
            const U32 value = h.core.registers().get(reg.address);
            EXPECT_EQ(h.write(reg.address, value).status(), STATUS_SUCCESS) << std::hex << reg.address;
            plain++;
        }
    }
    EXPECT_GT(ranged, 10u);
    EXPECT_GT(plain, 20u);
    EXPECT_EQ(h.core.verdictCount(VERDICT_REJECTED), 0u);
}

// Found on the LDC bench: the flags registers kept their power-up value, so a client that reads the locked
// flag before writing skipped ExposureTime, Gain and AcquisitionFrameRate for ever.
TEST(Control, ModeLocks) {
    // ExposureTime, Gain and AcquisitionFrameRate report locked at power-up and unlocked once ExposureAuto and GainAuto are Off and AcquisitionFrameRateEnable is on; the lock returns with the mode.
    const U32 lock = 1u << 28;
    const U32 exposureFlags = 0x000C1000u;
    const U32 gainFlags = 0x00104800u;
    const U32 rateFlags = 0x000C1100u;
    const U32 exposureAuto = 0x000C2008u;
    const U32 gainAuto = 0x00104008u;
    CoreHarness h;
    h.core.powerUp(h.nowNs);
    EXPECT_EQ(h.readValue(exposureFlags) & lock, lock);
    EXPECT_EQ(h.readValue(gainFlags) & lock, lock);
    EXPECT_EQ(h.readValue(rateFlags) & lock, lock);
    const U32 continuous = h.readValue(exposureAuto);
    EXPECT_EQ(h.write(exposureAuto, 0).status(), STATUS_SUCCESS);
    EXPECT_EQ(h.readValue(exposureFlags) & lock, 0u);
    EXPECT_EQ(h.readValue(gainFlags) & lock, lock);
    EXPECT_EQ(h.write(gainAuto, 0).status(), STATUS_SUCCESS);
    EXPECT_EQ(h.readValue(gainFlags) & lock, 0u);
    EXPECT_EQ(h.readValue(rateFlags) & lock, lock);
    EXPECT_EQ(h.write(Addr::ACQUISITION_FRAME_RATE_ENABLE, 1).status(), STATUS_SUCCESS);
    EXPECT_EQ(h.readValue(rateFlags) & lock, 0u);
    EXPECT_EQ(h.write(exposureAuto, continuous).status(), STATUS_SUCCESS);
    EXPECT_EQ(h.readValue(exposureFlags) & lock, lock);
    EXPECT_EQ(h.write(Addr::ACQUISITION_FRAME_RATE_ENABLE, 0).status(), STATUS_SUCCESS);
    EXPECT_EQ(h.readValue(rateFlags) & lock, lock);
}

// CS-F1: on the reference camera AutoExposureControlPriority is available (flags bit 30) only while ExposureAuto and
// GainAuto are both not Off: 0xC8000005 at power-up, 0x88000005 with either Off (measured on 01908168)
TEST(Control, PriorityAvailability) {
    const U32 flags = 0x000C2860u;
    const U32 exposureAuto = 0x000C2008u;
    const U32 gainAuto = 0x00104008u;
    CoreHarness h;
    h.core.powerUp(h.nowNs);
    const U32 continuous = h.readValue(exposureAuto);
    EXPECT_EQ(h.readValue(flags), 0xC8000005u);
    EXPECT_EQ(h.write(exposureAuto, 0).status(), STATUS_SUCCESS);
    EXPECT_EQ(h.readValue(flags), 0x88000005u);
    EXPECT_EQ(h.write(exposureAuto, continuous).status(), STATUS_SUCCESS);
    EXPECT_EQ(h.readValue(flags), 0xC8000005u);
    EXPECT_EQ(h.write(gainAuto, 0).status(), STATUS_SUCCESS);
    EXPECT_EQ(h.readValue(flags), 0x88000005u);
    EXPECT_EQ(h.write(exposureAuto, 0).status(), STATUS_SUCCESS);
    EXPECT_EQ(h.readValue(flags), 0x88000005u);
}

// Found at integration with CameraManager: a register with one address per selector entry was in the
// table at the first entry's address only, and the read-back of BalanceRatio[Blue] was refused.
TEST(Control, SelectorEntryRegisters) {
    CoreHarness h;
    // BalanceRatio: value, range, fraction bits and flags of entry Red, then of entry Blue
    static const U32 RED = 0x00108C00u;
    static const U32 BLUE = 0x00108C20u;
    static const U32 OFFSETS[] = {0x00, 0x04, 0x08, 0x0C, 0x14};
    for (U32 offset : OFFSETS) {
        const Ack red = h.read(RED + offset, 4);
        const Ack blue = h.read(BLUE + offset, 4);
        ASSERT_EQ(red.status(), STATUS_SUCCESS) << offset;
        ASSERT_EQ(blue.status(), STATUS_SUCCESS) << offset;
        if (offset == 0x04) {
            // The value of each entry is the reference camera's own at power-up (regsnap-power-up)
            EXPECT_EQ(red.value(), 9000u);
            EXPECT_EQ(blue.value(), 15000u);
        } else {
            EXPECT_EQ(blue.value(), red.value()) << offset;
        }
    }
    // The entry is written and range-checked on its own registers
    const U32 minimum = h.read(BLUE + 0x08, 4).value();
    const U32 red = h.read(RED + 0x04, 4).value();
    ASSERT_NE(minimum, red);
    EXPECT_EQ(h.write(BLUE + 0x04, minimum).status(), STATUS_SUCCESS);
    EXPECT_EQ(h.read(BLUE + 0x04, 4).value(), minimum);
    EXPECT_EQ(h.read(RED + 0x04, 4).value(), red);
    EXPECT_NE(h.write(BLUE + 0x04, minimum - 1).status(), STATUS_SUCCESS);
    // AasRoiWidth[Ae], a feature the reference snapshot does not hold
    EXPECT_EQ(h.read(0x000C3C24u, 4).status(), STATUS_SUCCESS);
    EXPECT_EQ(h.core.verdictCount(VERDICT_UNMODELLED), 0u);
}

// CS-F1, CS-F2: a feature the first register snapshot does not hold powers up with the flags the reference
// camera has after a DeviceReset, not as zero (which reads as "not available"); values and limits come from the same read
TEST(Control, PowerUpFlagsOfUnsnapshottedFeatures) {
    CoreHarness h;
    struct Row {
        U32 address;
        U32 value;
    };
    static const Row ROWS[] = {
        {0x000C24A0u, 0xC8000005u},  // flags: available, not locked
        {0x000C2400u, 0xC8000005u}, {0x000C28E0u, 0xE8000001u}, {0x000C2920u, 0xE8000081u},
        {0x000C2800u, 0xE8000080u}, {0x000C3020u, 0xC8000002u}, {0x00108400u, 0xC8000005u},
        {0x00108540u, 0xE8000080u}, {0x000B0480u, 0xC8000005u}, {0x002A0000u, 0xC8000002u},
    };
    for (const Row& row : ROWS) {
        const Ack ack = h.read(row.address, 4);
        ASSERT_EQ(ack.status(), STATUS_SUCCESS) << row.address;
        EXPECT_EQ(ack.value(), row.value) << row.address;
    }
    EXPECT_EQ(h.core.verdictCount(VERDICT_UNMODELLED), 0u);
}

TEST(Control, TraceReplay) {
    replay("02-bootstrap-01908168.trace");
    replay("03-gencp-status-01908168.trace");
    replay("03b-gencp-malformed-01908168.trace");
    replay("04-pending-ack-01908168.trace");
    replay("05-readback-01908168.trace");
    replay("07-leader-trailer-chunk-01908168.trace");
    replay("10a-access-while-streaming-01908168.trace");
    replay("10b-start-stop-ordering-01908168.trace");
}

TEST(Control, RefusalTable) {
    CoreHarness h;
    // below minimum, above maximum, off increment
    EXPECT_EQ(h.write(Addr::WIDTH, h.core.registers().get(Addr::WIDTH_MIN) - 4).status(), STATUS_INVALID_PARAMETER);
    EXPECT_EQ(h.write(Addr::WIDTH, h.core.registers().get(Addr::WIDTH_MAX) + 4).status(), STATUS_INVALID_PARAMETER);
    EXPECT_EQ(h.write(Addr::WIDTH, 1921).status(), STATUS_INVALID_PARAMETER);
    // enumeration value with no implemented entry
    EXPECT_EQ(h.write(Addr::PIXEL_FORMAT, 0x01080099u).status(), STATUS_INVALID_PARAMETER);
    // address not in Table 1, and an access that spans one
    EXPECT_EQ(h.read(UNMAPPED_ADDRESS).status(), STATUS_INVALID_ADDRESS);
    EXPECT_EQ(h.write(UNMAPPED_ADDRESS, 1).status(), STATUS_INVALID_ADDRESS);
    EXPECT_EQ(h.read(Addr::WIDTH, 64).status(), STATUS_INVALID_ADDRESS);
    // read-only register
    EXPECT_EQ(h.write(Addr::PAYLOAD_SIZE, 1).status(), STATUS_WRITE_PROTECT);
    EXPECT_EQ(h.write(ABRM_GENCP_VERSION, 1).status(), STATUS_WRITE_PROTECT);
    // every refusal is a 12-byte acknowledgement for a read and a 16-byte one for a write
    EXPECT_EQ(h.read(UNMAPPED_ADDRESS).bytes.size(), 12u);
    EXPECT_EQ(h.read(UNMAPPED_ADDRESS).length(), 0u);
    EXPECT_EQ(h.write(Addr::WIDTH, 1921).bytes.size(), 16u);
    // locked while acquiring
    startSmall(h);
    const U32 locked[] = {Addr::WIDTH, Addr::HEIGHT, Addr::PIXEL_FORMAT, Addr::TEST_PATTERN, Addr::ISP_ENABLE, Addr::ADC_BIT_DEPTH};
    for (U32 i = 0; i < FW_NUM_ARRAY_ELEMENTS(locked); i++) {
        EXPECT_EQ(h.write(locked[i], h.core.registers().get(locked[i])).status(), STATUS_ACCESS_DENIED) << std::hex << locked[i];
    }
    EXPECT_EQ(h.write(Addr::EXPOSURE_TIME, h.core.registers().get(Addr::EXPOSURE_TIME)).status(), STATUS_SUCCESS);
    EXPECT_EQ(h.write(Addr::ACQUISITION_STOP, 1).status(), STATUS_SUCCESS);
    EXPECT_EQ(h.write(Addr::WIDTH, 1920).status(), STATUS_SUCCESS);
    // length field that disagrees with the bytes sent, and reserved field not zero: answered as well-formed
    std::vector<U8> command = CoreHarness::build(COMMAND_READMEM, 77, CoreHarness::readBody(Addr::WIDTH, 4));
    storeLe(&command[8], 40, 2);
    ASSERT_EQ(h.send(command), 1u);
    EXPECT_EQ(h.acks.back().status(), STATUS_SUCCESS);
    EXPECT_EQ(h.acks.back().value(), 1920u);
    command = CoreHarness::build(COMMAND_READMEM, 78, CoreHarness::readBody(Addr::WIDTH, 4));
    storeLe(&command[20], 0xBEEF, 2);
    ASSERT_EQ(h.send(command), 1u);
    EXPECT_EQ(h.acks.back().status(), STATUS_SUCCESS);
    EXPECT_EQ(h.acks.back().bytes.size(), 16u);
    // every refusal with a status is an accepted message
    EXPECT_EQ(h.core.verdictCount(VERDICT_REJECTED), 0u);
}

TEST(Control, RefusalLeavesState) {
    CoreHarness h;
    h.setSize(PIXEL_BAYER_RG8, 1920, 1200);
    std::vector<U8> before(h.core.registers().storeBytes(), h.core.registers().storeBytes() + h.core.registers().storeSize());
    struct Refused {
        U32 address;
        U32 value;
        GenCpStatus status;
    };
    const Refused refused[] = {
        {Addr::WIDTH, 0, STATUS_INVALID_PARAMETER},
        {Addr::WIDTH, 6000, STATUS_INVALID_PARAMETER},
        {Addr::WIDTH, 1921, STATUS_INVALID_PARAMETER},
        {Addr::HEIGHT, 5000, STATUS_INVALID_PARAMETER},
        {Addr::OFFSETX, 4000, STATUS_INVALID_PARAMETER},
        {Addr::PIXEL_FORMAT, 0x01080099u, STATUS_INVALID_PARAMETER},
        {UNMAPPED_ADDRESS, 1, STATUS_INVALID_ADDRESS},
        {Addr::PAYLOAD_SIZE, 1, STATUS_WRITE_PROTECT},
        {SIRM_TRANSFER_SIZE_ADDRESS, MAX_TRANSFER_BYTES + 1, STATUS_INVALID_PARAMETER},
    };
    for (U32 i = 0; i < FW_NUM_ARRAY_ELEMENTS(refused); i++) {
        EXPECT_EQ(h.write(refused[i].address, refused[i].value).status(), refused[i].status) << i;
        EXPECT_EQ(0, ::memcmp(&before[0], h.core.registers().storeBytes(), before.size())) << i;
    }
    // a write that spans a good and a refused register changes neither
    std::vector<U8> two(8);
    storeLe(&two[0], 1000, 4);
    storeLe(&two[4], 0xFFFFFFFFu, 4);
    EXPECT_NE(h.writeBytes(Addr::WIDTH, two).status(), STATUS_SUCCESS);
    EXPECT_EQ(0, ::memcmp(&before[0], h.core.registers().storeBytes(), before.size()));
    // locked registers while acquiring
    h.setUpStream();
    ASSERT_EQ(h.write(Addr::ACQUISITION_START, 1).status(), STATUS_SUCCESS);
    before.assign(h.core.registers().storeBytes(), h.core.registers().storeBytes() + h.core.registers().storeSize());
    EXPECT_EQ(h.write(Addr::WIDTH, 800).status(), STATUS_ACCESS_DENIED);
    EXPECT_EQ(h.write(Addr::PIXEL_FORMAT, PIXEL_MONO8).status(), STATUS_ACCESS_DENIED);
    EXPECT_EQ(0, ::memcmp(&before[0], h.core.registers().storeBytes(), before.size()));
}

TEST(Control, NoAnswerTable) {
    CoreHarness h;
    const std::vector<U8> good = CoreHarness::build(COMMAND_READMEM, 5, CoreHarness::readBody(Addr::WIDTH, 4));
    std::vector<std::vector<U8>> silent;
    std::vector<U8> command = good;
    command[0] = 0x56;  // wrong prefix
    silent.push_back(command);
    silent.push_back(CoreHarness::build(0x0804, 6, CoreHarness::readBody(Addr::WIDTH, 4)));  // unknown command ID
    silent.push_back(CoreHarness::build(0x0000, 6, CoreHarness::readBody(Addr::WIDTH, 4)));
    silent.push_back(CoreHarness::build(COMMAND_READMEM, 7, CoreHarness::readBody(Addr::WIDTH, 4), 0));  // flag clear
    silent.push_back(CoreHarness::build(COMMAND_WRITEMEM, 8, CoreHarness::writeBody(Addr::WIDTH, std::vector<U8>(4, 0)), 0));
    silent.push_back(CoreHarness::build(COMMAND_WRITEMEM, 9, CoreHarness::writeBody(Addr::WIDTH, std::vector<U8>(1020, 0))));  // 1040 bytes
    silent.push_back(std::vector<U8>(4096, 0x55));
    // A read count above what one acknowledgement carries is answered, cut to 1012 bytes, as recorded;
    // above the command buffer size it is refused
    const U16 counts[4] = {1012, 1013, 1024, 1025};
    for (U32 i = 0; i < 4; i++) {
        ASSERT_EQ(h.send(CoreHarness::build(COMMAND_READMEM, 13, CoreHarness::readBody(Addr::WIDTH, counts[i]))), 1u) << counts[i];
        EXPECT_LE(h.acks.back().bytes.size(), GENCP_HEADER_BYTES + 1012u) << counts[i];
        if (counts[i] == 1025) {
            EXPECT_EQ(h.acks.back().status(), STATUS_INVALID_PARAMETER);
        }
        h.acks.clear();
    }
    for (size_t i = 0; i < silent.size(); i++) {
        const U32 rejected = h.core.verdictCount(VERDICT_REJECTED);
        EXPECT_EQ(h.send(silent[i]), 0u) << i;
        h.advance(500 * NS_PER_MS);
        EXPECT_TRUE(h.acks.empty()) << i;
        EXPECT_EQ(h.core.verdictCount(VERDICT_REJECTED), rejected + 1) << i;
        // the next command works
        EXPECT_EQ(h.readValue(Addr::WIDTH), SENSOR_WIDTH_PIXELS) << i;
        EXPECT_EQ(h.write(Addr::WIDTH, SENSOR_WIDTH_PIXELS).status(), STATUS_SUCCESS) << i;
        h.acks.clear();
    }
    EXPECT_EQ(h.logCount("REJECTED"), static_cast<U32>(silent.size()));
}

TEST(Control, PendingAck) {
    CoreHarness h;
    h.setUpStream();
    const U64 start = h.nowNs;
    h.acks.clear();
    EXPECT_EQ(h.send(CoreHarness::build(COMMAND_WRITEMEM, 100, CoreHarness::writeBody(Addr::ACQUISITION_START, std::vector<U8>{1, 0, 0, 0}))), 0u);
    EXPECT_FALSE(h.core.acquiring());
    // in between: BUSY for a read and for a write, 12 and 16 bytes... both carry their own request ID
    h.advance(50 * NS_PER_MS);
    ASSERT_EQ(h.send(CoreHarness::build(COMMAND_READMEM, 101, CoreHarness::readBody(Addr::WIDTH, 4))), 1u);
    EXPECT_EQ(h.acks.back().status(), STATUS_BUSY);
    EXPECT_EQ(h.acks.back().requestId(), 101u);
    ASSERT_EQ(h.send(CoreHarness::build(COMMAND_WRITEMEM, 102, CoreHarness::writeBody(Addr::WIDTH, std::vector<U8>{0x80, 7, 0, 0}))), 1u);
    EXPECT_EQ(h.acks.back().status(), STATUS_BUSY);
    EXPECT_EQ(h.core.registers().get(Addr::WIDTH), SENSOR_WIDTH_PIXELS);
    h.acks.clear();
    h.advance(250 * NS_PER_MS - 50 * NS_PER_MS);
    ASSERT_EQ(h.acks.size(), 2u);
    EXPECT_EQ(h.acks[0].command(), ACK_PENDING);
    EXPECT_EQ(h.acks[0].status(), STATUS_SUCCESS);
    EXPECT_EQ(h.acks[0].requestId(), 100u);
    EXPECT_EQ(h.acks[0].bytes.size(), 16u);
    EXPECT_EQ(loadLe(&h.acks[0].bytes[14], 2), 200u);  // asks for 200 ms more
    EXPECT_EQ(h.acks[1].command(), COMMAND_WRITEMEM + 1);
    EXPECT_EQ(h.acks[1].status(), STATUS_SUCCESS);
    EXPECT_EQ(h.acks[1].requestId(), 100u);
    EXPECT_LE(h.acks[1].timeNs - start, 250 * NS_PER_MS);
    EXPECT_GT(h.acks[1].timeNs, h.acks[0].timeNs);
    EXPECT_TRUE(h.core.acquiring());
    // after the success acknowledgement commands are answered again
    EXPECT_EQ(h.readValue(Addr::WIDTH), SENSOR_WIDTH_PIXELS);
    // a start while acquiring is acknowledged at once (10a-access-while-streaming)
    EXPECT_EQ(h.send(CoreHarness::build(COMMAND_WRITEMEM, 103, CoreHarness::writeBody(Addr::ACQUISITION_START, std::vector<U8>{1, 0, 0, 0}))), 1u);
    EXPECT_EQ(h.acks.back().command(), COMMAND_WRITEMEM + 1);
    // TestPendingAck of N ms: pending acknowledgements every 100 ms, success at N ms
    EXPECT_EQ(h.write(Addr::ACQUISITION_STOP, 1).status(), STATUS_SUCCESS);
    h.acks.clear();
    const U64 before = h.nowNs;
    EXPECT_EQ(h.write(Addr::TEST_PENDING_ACK, 350).status(), STATUS_SUCCESS);
    ASSERT_EQ(h.acks.size(), 4u);
    EXPECT_EQ(h.acks[2].command(), ACK_PENDING);
    EXPECT_EQ(h.acks[3].timeNs - before, 350 * NS_PER_MS);
    h.acks.clear();
    EXPECT_EQ(h.write(Addr::TEST_PENDING_ACK, 0).status(), STATUS_SUCCESS);
    EXPECT_EQ(h.acks.size(), 1u);
}

TEST(Control, Identity) {
    CoreHarness h;
    EXPECT_EQ(h.readValue(ABRM_GENCP_VERSION), 0x00010000u);
    EXPECT_EQ(h.readValue(SBRM_U3V_VERSION), 0x00010000u);
    EXPECT_EQ(text(h.read(ABRM_MANUFACTURER, 64)), "FLIR");
    EXPECT_EQ(text(h.read(ABRM_MODEL, 64)), "Blackfly S BFS-U3-244S8C");
    EXPECT_EQ(text(h.read(ABRM_FAMILY, 64)), "GEN3-USB");
    EXPECT_EQ(text(h.read(ABRM_DEVICE_VERSION, 64)), "2103.0.628.0");
    EXPECT_EQ(h.readValue(SBRM_MAX_COMMAND), 1024u);
    EXPECT_EQ(h.readValue(SBRM_MAX_ACK), 1024u);
    EXPECT_EQ(h.readValue(ABRM_MAX_RESPONSE_MS), 200u);
    // manifest entry: file address and size of the device description
    const Ack manifest = h.read(0x40008, 64);
    ASSERT_EQ(manifest.status(), STATUS_SUCCESS);
    EXPECT_EQ(loadLe(&manifest.bytes[GENCP_HEADER_BYTES + 8], 8), FILE_ADDRESS);
    EXPECT_EQ(loadLe(&manifest.bytes[GENCP_HEADER_BYTES + 16], 8), FILE_BYTES);
    // without a local copy the file is not modelled
    EXPECT_EQ(h.read(FILE_ADDRESS, 4).status(), STATUS_INVALID_ADDRESS);
    EXPECT_EQ(h.core.verdictCount(VERDICT_UNMODELLED), 1u);
    std::vector<U8> file(FILE_BYTES);
    for (U32 i = 0; i < FILE_BYTES; i++) {
        file[i] = static_cast<U8>(i * 7);
    }
    h.core.registers().setFile(&file[0], FILE_BYTES);
    const Ack tail = h.read(FILE_ADDRESS + FILE_BYTES - 8, 8);
    EXPECT_EQ(tail.status(), STATUS_SUCCESS);
    EXPECT_EQ(0, ::memcmp(&tail.bytes[GENCP_HEADER_BYTES], &file[FILE_BYTES - 8], 8));
    EXPECT_EQ(h.read(FILE_ADDRESS + FILE_BYTES - 4, 8).status(), STATUS_INVALID_ADDRESS);
    // every slot its own serial number
    std::vector<std::string> serials;
    for (U32 slot = 0; slot < SLOT_COUNT; slot++) {
        CoreHarness other(slot);
        const std::string serial = text(other.read(ABRM_SERIAL, 64));
        char expected[16];
        (void)::snprintf(expected, sizeof expected, "999000%02u", slot);
        EXPECT_EQ(serial, expected);
        for (size_t i = 0; i < serials.size(); i++) {
            EXPECT_NE(serials[i], serial);
        }
        serials.push_back(serial);
    }
    // TimestampLatch copies the device clock
    h.advance(1234 * NS_PER_MS);
    EXPECT_EQ(h.write(TIMESTAMP_LATCH_ADDRESS, 1).status(), STATUS_SUCCESS);
    const Ack latched = h.read(TIMESTAMP_LATCH_VALUE_ADDRESS, 8);
    EXPECT_EQ(loadLe(&latched.bytes[GENCP_HEADER_BYTES], 8), h.nowNs);
}

TEST(Control, LogVerdicts) {
    CoreHarness h;
    h.log.clear();
    (void)h.read(Addr::WIDTH);
    ASSERT_EQ(h.log.size(), 1u);
    EXPECT_EQ(h.log[0], "MSG control DATA 24 0x0800 1 0x00081084 4 ACCEPTED 0x0000 16");
    (void)h.write(Addr::WIDTH, 1921);  // a refusal with a status is accepted
    ASSERT_EQ(h.log.size(), 2u);
    EXPECT_EQ(h.log[1], "MSG control DATA 24 0x0802 2 0x00081084 4 ACCEPTED 0x8002 16");
    (void)h.read(UNMAPPED_ADDRESS);
    ASSERT_EQ(h.log.size(), 3u);
    EXPECT_EQ(h.log[2], "MSG control DATA 24 0x0800 3 0x00300000 4 UNMODELLED 0x8003 12");
    EXPECT_EQ(h.send(CoreHarness::build(0x0806, 4, CoreHarness::readBody(Addr::WIDTH, 4))), 0u);
    ASSERT_EQ(h.log.size(), 4u);
    EXPECT_EQ(h.log[3], "MSG control DATA 24 0x0806 4 0x00081084 0 REJECTED 0x0000 0");
    EXPECT_EQ(h.core.verdictCount(VERDICT_ACCEPTED), 2u);
    EXPECT_EQ(h.core.verdictCount(VERDICT_UNMODELLED), 1u);
    EXPECT_EQ(h.core.verdictCount(VERDICT_REJECTED), 1u);
    h.core.streamReset(h.nowNs);
    ASSERT_EQ(h.log.size(), 5u);
    EXPECT_EQ(h.log[4], "MSG stream RESET 0 0x0000 0 0x00000000 0 ACCEPTED 0x0000 0");
    // a frame gives one LEADER and one FRAME line
    startSmall(h);
    h.log.clear();
    h.advanceDraining(2 * h.core.registers().framePeriodNs() + 100 * NS_PER_MS);
    ASSERT_GE(h.frames.size(), 1u);
    EXPECT_EQ(h.logCount("LEADER "), static_cast<U32>(h.frames.size()));
    EXPECT_EQ(h.logCount("FRAME "), static_cast<U32>(h.frames.size()));
    char line[96];
    (void)::snprintf(line, sizeof line, "LEADER 0 %llu", static_cast<unsigned long long>(h.frames[0].timestampNs()));
    EXPECT_EQ(h.log[0], line);
    EXPECT_EQ(h.log[1], "FRAME 0 204800 0x0000");
}

}  // namespace Test
}  // namespace CamSim
}  // namespace Blackfly
