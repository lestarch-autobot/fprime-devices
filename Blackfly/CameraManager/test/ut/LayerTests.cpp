// ======================================================================
// \title  LayerTests.cpp
// \brief  Tests of the layers under CameraManager: GenCP control, stream framing, register table
// ======================================================================
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <algorithm>
#include "Blackfly/CameraManager/RegisterTable.hpp"
#include "Blackfly/CameraManager/StreamFraming.hpp"
#include "CameraManagerTester.hpp"

namespace Blackfly {

namespace {

//! Bytes of one transfer of a camera trace, written as in the trace file
std::vector<U8> hexBytes(const std::string& text) {
    std::vector<U8> bytes;
    std::istringstream in(text);
    std::string token;
    while (in >> token) {
        bytes.push_back(static_cast<U8>(std::stoul(token, nullptr, 16)));
    }
    return bytes;
}

//! Transport that records each command and answers with the next recorded acknowledgement
class TraceTransport final : public CameraTransport {
  public:
    TransportStatus open() override { return TransportStatus::OK; }
    void close() override {}
    bool isOpen() const override { return true; }
    TransportStatus controlWrite(const U8* bytes, U32 length) override {
        this->commands.emplace_back(bytes, bytes + length);
        return this->writeStatus;
    }
    TransportStatus controlRead(U8* buffer, U32 capacity, U32 timeoutMs, U32& length, U32& waitedMs) override {
        this->timeouts.push_back(timeoutMs);
        waitedMs = 1;
        if (this->acks.empty()) {
            length = 0;
            waitedMs = timeoutMs;
            return TransportStatus::TIMEOUT;
        }
        const std::vector<U8> ack = this->acks.front();
        this->acks.erase(this->acks.begin());
        length = static_cast<U32>((ack.size() < capacity) ? ack.size() : capacity);
        (void)std::memcpy(buffer, ack.data(), length);
        return TransportStatus::OK;
    }
    TransportStatus streamRead(U8*, U32, U32, U32& length) override {
        length = 0;
        return TransportStatus::TIMEOUT;
    }
    TransportStatus streamReadPayload(U8*, U32, U32, U32, U32, U32, U32& length) override {
        length = 0;
        return TransportStatus::TIMEOUT;
    }
    TransportStatus streamReset() override { return TransportStatus::OK; }
    TransportStatus streamRecover() override { return TransportStatus::OK; }
    void setStreamStopping(bool) override {}
    const char* info() const override { return "trace"; }

    TransportStatus writeStatus = TransportStatus::OK;
    std::vector<std::vector<U8>> commands;
    std::vector<std::vector<U8>> acks;
    std::vector<U32> timeouts;
};

//! Directory of the camera register snapshot and traces
std::string truthDirectory() {
    const std::string here(__FILE__);
    const std::string marker("CameraManager/test/ut/");
    const std::size_t at = here.rfind(marker);
    return (at == std::string::npos) ? std::string() : (here.substr(0, at) + "pathfinder/truth/");
}

}  // namespace

void CameraManagerTester::GenCpFraming() {
    TraceTransport trace;
    GenCpControl control;
    control.setTransport(&trace);

    // 05-readback: write ExposureTime 1000, request 0x0b
    control.setNextRequestId(0x0b);
    trace.acks.push_back(hexBytes("55 33 56 43 00 00 03 08 04 00 0b 00 00 00 04 00"));
    GenCpControl::Result result = control.writeU32(0x000C1004u, 1000, 1000);
    ASSERT_EQ(result.status, ControlStatus::OK);
    ASSERT_EQ(result.gencpStatus, 0u);
    ASSERT_EQ(trace.commands.back(),
              hexBytes("55 33 56 43 00 40 02 08 0c 00 0b 00 04 10 0c 00 00 00 00 00 e8 03 00 00"));

    // 05-readback: read ExposureTime, request 0x0c, gives 997
    trace.acks.push_back(hexBytes("55 33 56 43 00 00 01 08 04 00 0c 00 e5 03 00 00"));
    U32 value = 0;
    result = control.readU32(0x000C1004u, value, 1000);
    ASSERT_EQ(result.status, ControlStatus::OK);
    ASSERT_EQ(value, 997u);
    ASSERT_EQ(trace.commands.back(),
              hexBytes("55 33 56 43 00 40 00 08 0c 00 0c 00 04 10 0c 00 00 00 00 00 00 00 04 00"));
    ASSERT_EQ(control.nextRequestId(), 0x0du);

    // 02-bootstrap: read the 64-byte model name, request 0x0e
    control.setNextRequestId(0x0e);
    std::vector<U8> nameAck = hexBytes(
        "55 33 56 43 00 00 01 08 40 00 0e 00 42 6c 61 63 6b 66 6c 79 20 53 20 42 46 53 2d 55 33 2d "
        "32 34 34 53 38 43");
    nameAck.resize(76, 0);
    trace.acks.push_back(nameAck);
    U8 name[64];
    result = control.readMemory(0x0044u, name, sizeof name, 1000);
    ASSERT_EQ(result.status, ControlStatus::OK);
    ASSERT_STREQ(reinterpret_cast<const char*>(name), "Blackfly S BFS-U3-244S8C");
    ASSERT_EQ(trace.commands.back(),
              hexBytes("55 33 56 43 00 40 00 08 0c 00 0e 00 44 00 00 00 00 00 00 00 00 00 40 00"));

    // 04-pending-ack: write TestPendingAck 300, request 9; two pending acknowledgements of 200 ms, then the answer
    control.setNextRequestId(9);
    trace.acks.push_back(hexBytes("55 33 56 43 00 00 05 08 04 00 09 00 00 00 c8 00"));
    trace.acks.push_back(hexBytes("55 33 56 43 00 00 05 08 04 00 09 00 00 00 c8 00"));
    trace.acks.push_back(hexBytes("55 33 56 43 00 00 03 08 04 00 09 00 00 00 04 00"));
    trace.timeouts.clear();
    result = control.writeU32(0xF0000404u, 300, 150);
    ASSERT_EQ(result.status, ControlStatus::OK);
    ASSERT_EQ(trace.commands.back(),
              hexBytes("55 33 56 43 00 40 02 08 0c 00 09 00 04 04 00 f0 00 00 00 00 2c 01 00 00"));
    ASSERT_EQ(trace.timeouts.size(), 3u);
    ASSERT_EQ(trace.timeouts[0], 150u);
    // A pending acknowledgement continues the wait inside the same time limit
    ASSERT_EQ(trace.timeouts[1], 149u);
    ASSERT_EQ(trace.timeouts[2], 148u);
    ASSERT_EQ(result.waitedMs, 3u);
    ASSERT_EQ(control.traceEntry(control.traceCount() - 1).pendingAcks, 2u);

    // 03-gencp-status: a write refused with INVALID_PARAMETER, request 0x14
    control.setNextRequestId(0x14);
    trace.acks.push_back(hexBytes("55 33 56 43 02 80 03 08 04 00 14 00 00 00 00 00"));
    result = control.writeU32(0x000C1004u, 10, 1000);
    ASSERT_EQ(result.status, ControlStatus::REFUSED);
    ASSERT_EQ(result.gencpStatus, 0x8002u);

    // An acknowledgement shorter than its header, and one shorter than its length field
    trace.acks.push_back(hexBytes("55 33 56 43 00 00 01 08"));
    result = control.readU32(0x0000u, value, 1000);
    // Shorter than a header: ignored, and nothing follows
    ASSERT_EQ(result.status, ControlStatus::TIMEOUT);
    const U16 id = control.nextRequestId();
    std::vector<U8> cut = hexBytes("55 33 56 43 00 00 01 08 04 00 00 00 e5 03");
    GenCpControl::putU16(&cut[10], id);
    trace.acks.push_back(cut);
    result = control.readU32(0x0000u, value, 1000);
    ASSERT_EQ(result.status, ControlStatus::MALFORMED);
    // No acknowledgement
    result = control.readU32(0x0000u, value, 250);
    ASSERT_EQ(result.status, ControlStatus::TIMEOUT);
    ASSERT_EQ(result.waitedMs, 250u);

    // An acknowledgement of a read with fewer data bytes than asked for
    control.setNextRequestId(0x30);
    trace.acks.clear();
    trace.acks.push_back(hexBytes("55 33 56 43 00 00 01 08 02 00 30 00 e8 03"));
    result = control.readU32(0x000C1004u, value, 250);
    ASSERT_EQ(result.status, ControlStatus::MALFORMED);
    // More acknowledgements of other requests than are passed over
    control.setNextRequestId(0x31);
    trace.acks.clear();
    for (U32 i = 0; i <= Cfg::MAX_IGNORED_ACKS; i++) {
        trace.acks.push_back(hexBytes("55 33 56 43 00 00 01 08 04 00 99 00 e8 03 00 00"));
    }
    result = control.readU32(0x000C1004u, value, 250);
    ASSERT_EQ(result.status, ControlStatus::MALFORMED);
    ASSERT_TRUE(trace.acks.empty());
    // The command is not sent: each transport status has its control status
    trace.acks.clear();
    const std::size_t sent = trace.commands.size();
    trace.writeStatus = TransportStatus::ERROR;
    ASSERT_EQ(control.readU32(0x0000u, value, 250).status, ControlStatus::IO_ERROR);
    trace.writeStatus = TransportStatus::TIMEOUT;
    ASSERT_EQ(control.readU32(0x0000u, value, 250).status, ControlStatus::TIMEOUT);
    trace.writeStatus = TransportStatus::DISCONNECTED;
    ASSERT_EQ(control.readU32(0x0000u, value, 250).status, ControlStatus::DISCONNECTED);
    trace.writeStatus = TransportStatus::OK;
    ASSERT_EQ(trace.commands.size(), sent + 3);

    // Field access
    const std::vector<U8> fields = hexBytes("01 02 03 04 05 06 07 08");
    ASSERT_EQ(GenCpControl::getU16(fields.data()), 0x0201u);
    ASSERT_EQ(GenCpControl::getU32(fields.data()), 0x04030201u);
    ASSERT_EQ(GenCpControl::getU64(fields.data()), 0x0807060504030201ull);
}

void CameraManagerTester::StreamFraming() {
    // 07-leader-trailer-chunk: frame 0 and frame 1
    const std::vector<U8> leader0 = hexBytes(
        "55 33 56 4c 00 00 34 00 00 00 00 00 00 00 00 00 00 00 01 00 00 71 c2 26 55 06 00 00 09 00 "
        "08 01 c8 14 00 00 f8 11 00 00 00 00 00 00 00 00 00 00 00 00 00 00");
    const std::vector<U8> leader1 = hexBytes(
        "55 33 56 4c 00 00 34 00 01 00 00 00 00 00 00 00 00 00 01 00 68 bd 8b 2a 55 06 00 00 09 00 "
        "08 01 c8 14 00 00 f8 11 00 00 00 00 00 00 00 00 00 00 00 00 00 00");
    const std::vector<U8> trailer1 = hexBytes(
        "55 33 56 54 00 00 20 00 01 00 00 00 00 00 00 00 00 00 00 00 c0 69 75 01 00 00 00 00 f8 11 "
        "00 00");
    StreamFraming::Leader leader = {};
    ASSERT_TRUE(StreamFraming::parseLeader(leader0.data(), static_cast<U32>(leader0.size()), leader));
    ASSERT_EQ(leader.blockId, 0u);
    ASSERT_EQ(leader.timestamp, 6962792263936ull);
    ASSERT_EQ(leader.pixelFormat, 0x01080009u);
    ASSERT_EQ(leader.width, 5320u);
    ASSERT_EQ(leader.height, 4600u);
    ASSERT_EQ(leader.offsetX, 0u);
    ASSERT_EQ(leader.offsetY, 0u);
    ASSERT_TRUE(StreamFraming::parseLeader(leader1.data(), static_cast<U32>(leader1.size()), leader));
    ASSERT_EQ(leader.blockId, 1u);
    ASSERT_EQ(leader.timestamp, 6962855787880ull);
    StreamFraming::Trailer trailer = {};
    ASSERT_TRUE(StreamFraming::parseTrailer(trailer1.data(), static_cast<U32>(trailer1.size()), trailer));
    ASSERT_EQ(trailer.blockId, 1u);
    ASSERT_EQ(trailer.status, 0u);
    ASSERT_EQ(trailer.validPayloadSize, 24472000u);

    // Not a leader: a trailer, a short leader, a leader of another payload type
    ASSERT_FALSE(StreamFraming::parseLeader(trailer1.data(), static_cast<U32>(trailer1.size()), leader));
    ASSERT_FALSE(StreamFraming::parseLeader(leader0.data(), StreamFraming::LEADER_MIN_SIZE - 1, leader));
    ASSERT_FALSE(StreamFraming::parseLeader(leader0.data(), 0, leader));
    // Not a trailer: a leader, a short trailer
    ASSERT_FALSE(StreamFraming::parseTrailer(leader0.data(), static_cast<U32>(leader0.size()), trailer));
    ASSERT_FALSE(StreamFraming::parseTrailer(trailer1.data(), StreamFraming::TRAILER_MIN_SIZE - 1, trailer));
    // The smallest trailer this component reads
    ASSERT_TRUE(StreamFraming::parseTrailer(trailer1.data(), StreamFraming::TRAILER_MIN_SIZE, trailer));
}

void CameraManagerTester::StreamRegisters() {
    struct Case {
        U32 payload;
        U32 count;
        U32 final1;
        U32 final2;
    };
    // The "si-setup" lines of the camera traces: 1 MiB transfers, alignment 8
    const Case cases[] = {
        {24472000, 23, 354752, 0}, {24472020, 23, 354768, 8}, {307200, 0, 307200, 0},
        {48944000, 46, 709504, 0}, {36708000, 35, 7840, 0},   {2304000, 2, 206848, 0},
    };
    for (const Case& test : cases) {
        const StreamFraming::Transfers transfers = StreamFraming::transfersFor(test.payload, 1048576, 8);
        ASSERT_EQ(transfers.transferSize, 1048576u) << test.payload;
        ASSERT_EQ(transfers.count, test.count) << test.payload;
        ASSERT_EQ(transfers.final1, test.final1) << test.payload;
        ASSERT_EQ(transfers.final2, test.final2) << test.payload;
        // The transfers hold the payload, with less than one alignment unit over
        const U64 total =
            static_cast<U64>(transfers.count) * transfers.transferSize + transfers.final1 + transfers.final2;
        ASSERT_GE(total, test.payload);
        ASSERT_LT(total - test.payload, 8u);
    }
    // A transfer size that is not a multiple of the alignment is rounded down
    const StreamFraming::Transfers odd = StreamFraming::transfersFor(3072, 1001, 8);
    ASSERT_EQ(odd.transferSize, 1000u);
    ASSERT_EQ(odd.count, 3u);
    ASSERT_EQ(odd.final1, 72u);
    ASSERT_EQ(odd.final2, 0u);
    // A payload of exactly the transfers
    const StreamFraming::Transfers exact = StreamFraming::transfersFor(2 * 1048576, 1048576, 8);
    ASSERT_EQ(exact.count, 2u);
    ASSERT_EQ(exact.final1, 0u);
    ASSERT_EQ(exact.final2, 0u);
    // Leader and trailer buffer sizes
    ASSERT_EQ(StreamFraming::alignUp(52), 1024u);
    ASSERT_EQ(StreamFraming::alignUp(1024), 1024u);
    ASSERT_EQ(StreamFraming::alignUp(1025), 2048u);
    ASSERT_EQ(StreamFraming::alignUp(0), 0u);
}

void CameraManagerTester::RegisterTableAddresses() {
    // The register snapshot of the camera: "get <Feature>[.<item>] @0x<address> = ..."
    const std::string fileName = truthDirectory() + "regsnap-final-01908168.txt";
    std::ifstream file(fileName);
    ASSERT_TRUE(file.is_open()) << fileName;
    std::map<std::string, U32> values;
    std::map<std::string, U32> flags;
    std::string line;
    while (std::getline(file, line)) {
        std::istringstream in(line);
        std::string verb;
        std::string name;
        std::string at;
        in >> verb >> name >> at;
        if ((verb != "get") || (at.size() < 4) || (at[0] != '@')) {
            continue;
        }
        const U32 address = static_cast<U32>(std::stoul(at.substr(1), nullptr, 16));
        const std::size_t dot = name.find('.');
        if (dot == std::string::npos) {
            values[name] = address;
        } else if (name.find('.', dot + 1) == std::string::npos) {
            const std::string item = name.substr(dot + 1);
            if ((item == "implemented") || (item == "available") || (item == "locked")) {
                flags[name.substr(0, dot)] = address;
            }
        } else {
            // a selector entry
        }
    }
    ASSERT_GT(values.size(), 80u);
    U32 compared = 0;
    U32 flagsCompared = 0;
    std::string missing;
    for (U32 i = 0; i < RegisterTable::FEATURE_COUNT; i++) {
        const RegisterTable::Feature& feature = RegisterTable::FEATURES[i];
        const auto found = values.find(feature.name);
        if (found == values.end()) {
            missing += std::string(feature.name) + " ";
            continue;
        }
        ASSERT_EQ(feature.address, found->second) << feature.name;
        compared++;
        const auto flag = flags.find(feature.name);
        if ((flag != flags.end()) && (feature.flagsAddress != RegisterTable::NO_ADDRESS)) {
            ASSERT_EQ(feature.flagsAddress, flag->second) << feature.name;
            flagsCompared++;
        }
    }
    std::cout << "RegisterTableAddresses: " << compared << " of " << RegisterTable::FEATURE_COUNT
              << " value addresses and " << flagsCompared
              << " flag addresses compared; not in the snapshot: " << missing << std::endl;
    // The snapshot holds 85 of the 142 features. The 57 it does not hold are named here, so a change of
    // either set fails the test; their addresses are checked on the camera by component test CM-1.
    static const char* const NOT_IN_SNAPSHOT[] = {
        "AasRoiEnable",
        "AasRoiHeight",
        "AasRoiOffsetX",
        "AasRoiOffsetY",
        "AasRoiWidth",
        "AcquisitionStart",
        "AcquisitionStop",
        "AutoExposureControlLoopDamping",
        "AutoExposureControlPriority",
        "AutoExposureEVCompensation",
        "AutoExposureExposureTimeLowerLimit",
        "AutoExposureExposureTimeUpperLimit",
        "AutoExposureGainLowerLimit",
        "AutoExposureGainUpperLimit",
        "AutoExposureGreyValueLowerLimit",
        "AutoExposureGreyValueUpperLimit",
        "AutoExposureLightingMode",
        "AutoExposureMeteringMode",
        "AutoExposureTargetGreyValue",
        "AutoExposureTargetGreyValueAuto",
        "BalanceRatioSelector",
        "BalanceWhiteAutoDamping",
        "BalanceWhiteAutoLowerLimit",
        "BalanceWhiteAutoProfile",
        "BalanceWhiteAutoUpperLimit",
        "BinningSelector",
        "BlackLevelSelector",
        "ColorTransformationEnable",
        "DecimationHorizontalMode",
        "DecimationSelector",
        "DecimationVerticalMode",
        "DefectCorrectStaticEnable",
        "DefectCorrectionMode",
        "DevicePowerSupplySelector",
        "DeviceReset",
        "DeviceTemperatureSelector",
        "EventSelector",
        "ExposureActiveMode",
        "GainSelector",
        "PixelSize",
        "RgbTransformLightSource",
        "Saturation",
        "SaturationEnable",
        "SensorHeight",
        "SensorWidth",
        "Sharpening",
        "SharpeningAuto",
        "SharpeningEnable",
        "SharpeningThreshold",
        "TestEventGenerate",
        "TestPatternGeneratorSelector",
        "TimestampLatch",
        "TransferQueueMode",
        "TransferStart",
        "TransferStop",
        "TriggerSelector",
        "TriggerSoftware",
    };
    std::string expectedMissing;
    for (const char* const name : NOT_IN_SNAPSHOT) {
        ASSERT_NE(RegisterTable::find(name), nullptr) << name;
        expectedMissing += std::string(name) + " ";
    }
    std::vector<std::string> gotMissing;
    {
        std::istringstream words(missing);
        std::string word;
        while (words >> word) {
            gotMissing.push_back(word);
        }
        std::sort(gotMissing.begin(), gotMissing.end());
    }
    std::string gotSorted;
    for (const std::string& word : gotMissing) {
        gotSorted += word + " ";
    }
    ASSERT_EQ(gotSorted, expectedMissing);
    ASSERT_EQ(compared, 85u);
    ASSERT_EQ(compared + static_cast<U32>(gotMissing.size()), RegisterTable::FEATURE_COUNT);
    // Addresses the control traces show: ExposureTime, TestPendingAck is not a table feature
    ASSERT_EQ(RegisterTable::find("ExposureTime")->address, 0x000C1004u);
    ASSERT_EQ(RegisterTable::find("AcquisitionFrameRate")->auxAddress, 0x000C1148u);
    ASSERT_EQ(RegisterTable::find("AcquisitionResultingFrameRate")->auxAddress, 0x000C1188u);
    ASSERT_EQ(RegisterTable::find("Gamma")->auxAddress, 0x00101014u);
    ASSERT_EQ(RegisterTable::find("BlackLevel")->auxAddress, 0x00106814u);
    ASSERT_EQ(RegisterTable::find("NoSuchFeature"), nullptr);
    // Every parameter is a table feature at the same address
    for (U32 i = 0; i < RegisterTable::PARAMETER_COUNT; i++) {
        const std::string name(RegisterTable::PARAMETERS[i].name);
        const bool variant = name.find('[') != std::string::npos;
        const RegisterTable::Feature* const feature = RegisterTable::find(name.substr(0, name.find('[')).c_str());
        ASSERT_NE(feature, nullptr) << name;
        if (not variant) {
            ASSERT_EQ(feature->address, RegisterTable::PARAMETERS[i].address) << name;
        }
        ASSERT_TRUE(RegisterTable::PARAMETERS[i].writable) << RegisterTable::PARAMETERS[i].name;
    }
}

void CameraManagerTester::Conversions() {
    U32 raw = 0;
    F64 value = 0.0;
    // IDENTITY: ExposureTime in microseconds (05-readback)
    const RegisterTable::Feature& exposure = *RegisterTable::find("ExposureTime");
    ASSERT_FALSE(RegisterTable::needsAux(exposure));
    ASSERT_TRUE(RegisterTable::toRaw(exposure, 1000.0, 0, raw));
    ASSERT_EQ(raw, 1000u);
    ASSERT_TRUE(RegisterTable::fromRaw(exposure, 997, 0, value));
    ASSERT_DOUBLE_EQ(value, 997.0);
    ASSERT_FALSE(RegisterTable::toRaw(exposure, -1.0, 0, raw));
    ASSERT_FALSE(RegisterTable::toRaw(exposure, 4294967296.0, 0, raw));
    // LINEAR: Gain raw = dB * 2^14 / 6.0206; the largest gain 47.994 dB is 130608
    const RegisterTable::Feature& gain = *RegisterTable::find("Gain");
    ASSERT_TRUE(RegisterTable::toRaw(gain, 0.0, 0, raw));
    ASSERT_EQ(raw, 0u);
    ASSERT_TRUE(RegisterTable::fromRaw(gain, 130608, 0, value));
    ASSERT_NEAR(value, 47.994, 0.001);
    ASSERT_TRUE(RegisterTable::toRaw(gain, value, 0, raw));
    ASSERT_EQ(raw, 130608u);
    ASSERT_TRUE(RegisterTable::fromRaw(gain, 12245, 0, value));
    ASSERT_NEAR(value, 12245.0 * 6.0206 / 16384.0, 0.0001);
    // A signed register
    ASSERT_TRUE(RegisterTable::toRaw(gain, -1.0, 0, raw));
    ASSERT_EQ(static_cast<I32>(raw), -2721);
    ASSERT_TRUE(RegisterTable::fromRaw(gain, raw, 0, value));
    ASSERT_NEAR(value, -1.0, 0.001);
    ASSERT_FALSE(RegisterTable::toRaw(gain, 1.0e9, 0, raw));
    ASSERT_FALSE(RegisterTable::toRaw(gain, -1.0e9, 0, raw));
    // FIXED_POINT: Gamma raw = gamma * 2^13; the register 6554 is 0.8
    const RegisterTable::Feature& gamma = *RegisterTable::find("Gamma");
    ASSERT_TRUE(RegisterTable::needsAux(gamma));
    ASSERT_TRUE(RegisterTable::toRaw(gamma, 0.8, 13, raw));
    ASSERT_EQ(raw, 6554u);
    ASSERT_TRUE(RegisterTable::fromRaw(gamma, 6554, 13, value));
    ASSERT_NEAR(value, 0.8, 0.0001);
    // More fraction bits than a register has
    ASSERT_FALSE(RegisterTable::toRaw(gamma, 0.8, 64, raw));
    ASSERT_FALSE(RegisterTable::fromRaw(gamma, 6554, 64, value));
    // FIXED_POINT with a scale: BlackLevel raw = percent / 100 * 2^24
    const RegisterTable::Feature& black = *RegisterTable::find("BlackLevel");
    ASSERT_TRUE(RegisterTable::toRaw(black, 1.0, 24, raw));
    ASSERT_EQ(raw, 167772u);
    ASSERT_TRUE(RegisterTable::fromRaw(black, 167772, 24, value));
    ASSERT_NEAR(value, 1.0, 0.00001);
    // RECIPROCAL: frame-rate period raw = 125e6 / Hz (06-rate fr5)
    const RegisterTable::Feature& rate = *RegisterTable::find("AcquisitionFrameRate");
    ASSERT_TRUE(RegisterTable::needsAux(rate));
    ASSERT_TRUE(RegisterTable::toRaw(rate, 5.0, 125000000, raw));
    ASSERT_EQ(raw, 25000000u);
    ASSERT_TRUE(RegisterTable::toRaw(rate, 15.0, 125000000, raw));
    ASSERT_EQ(raw, 8333333u);
    ASSERT_TRUE(RegisterTable::fromRaw(rate, 25000000, 125000000, value));
    ASSERT_DOUBLE_EQ(value, 5.0);
    ASSERT_FALSE(RegisterTable::toRaw(rate, 0.0, 125000000, raw));
    ASSERT_FALSE(RegisterTable::fromRaw(rate, 0, 125000000, value));
    // The resulting rate measured with the rate set to 5 Hz: 7425120 with numerator 37125000
    const RegisterTable::Feature& resulting = *RegisterTable::find("AcquisitionResultingFrameRate");
    ASSERT_TRUE(RegisterTable::fromRaw(resulting, 7425120, 37125000, value));
    ASSERT_NEAR(value, 5.0, 0.001);
    // DIVIDED: grey value in percent of the register's full scale
    const RegisterTable::Feature& grey = *RegisterTable::find("AutoExposureTargetGreyValue");
    ASSERT_TRUE(RegisterTable::needsAux(grey));
    ASSERT_TRUE(RegisterTable::toRaw(grey, 50.0, 4096, raw));
    ASSERT_EQ(raw, 2048u);
    ASSERT_TRUE(RegisterTable::fromRaw(grey, 2048, 4096, value));
    ASSERT_DOUBLE_EQ(value, 50.0);
    ASSERT_FALSE(RegisterTable::fromRaw(grey, 2048, 0, value));
    // An enumeration: the value is the entry position; BayerRG8 is register value 0x01080009
    const RegisterTable::Feature& format = *RegisterTable::find("PixelFormat");
    ASSERT_TRUE(RegisterTable::toRaw(format, static_cast<F64>(PixelFormat::BayerRG8), 0, raw));
    ASSERT_EQ(raw, 0x01080009u);
    ASSERT_TRUE(RegisterTable::fromRaw(format, 0x01080009u, 0, value));
    ASSERT_DOUBLE_EQ(value, static_cast<F64>(PixelFormat::BayerRG8));
    ASSERT_FALSE(RegisterTable::toRaw(format, static_cast<F64>(format.entryCount), 0, raw));
    ASSERT_FALSE(RegisterTable::toRaw(format, -1.0, 0, raw));
    ASSERT_FALSE(RegisterTable::fromRaw(format, 0x12345678u, 0, value));
    // A boolean
    const RegisterTable::Feature& enable = *RegisterTable::find("AcquisitionFrameRateEnable");
    ASSERT_TRUE(RegisterTable::toRaw(enable, 1.0, 0, raw));
    ASSERT_EQ(raw, 1u);
    ASSERT_TRUE(RegisterTable::toRaw(enable, 0.0, 0, raw));
    ASSERT_EQ(raw, 0u);
    ASSERT_TRUE(RegisterTable::fromRaw(enable, 1, 0, value));
    ASSERT_DOUBLE_EQ(value, 1.0);
    // A conversion this component does not do
    for (U32 i = 0; i < RegisterTable::FEATURE_COUNT; i++) {
        const RegisterTable::Feature& feature = RegisterTable::FEATURES[i];
        if ((feature.conversion == RegisterTable::Conversion::UNSUPPORTED) &&
            (feature.type != RegisterTable::FeatureType::ENUMERATION) &&
            (feature.type != RegisterTable::FeatureType::BOOLEAN)) {
            ASSERT_FALSE(RegisterTable::toRaw(feature, 1.0, 1, raw)) << feature.name;
            ASSERT_FALSE(RegisterTable::fromRaw(feature, 1, 1, value)) << feature.name;
        }
    }
    // Flags: the register value 0xd8000080 measured on the camera is implemented, available and locked
    const RegisterTable::Feature& ratio = *RegisterTable::find("BalanceRatio");
    ASSERT_TRUE(RegisterTable::isAvailable(ratio, 0xd8000080u));
    ASSERT_TRUE(RegisterTable::isLocked(ratio, 0xd8000080u));
    ASSERT_FALSE(RegisterTable::isLocked(ratio, 0xc8000080u));
    ASSERT_FALSE(RegisterTable::isAvailable(ratio, 0x98000080u));
}

void CameraManagerTester::ParameterTableComplete() {
    // Table 1 of the system design, written out
    const char* const table1[] = {
        // Image format
        "Width", "Height", "OffsetX", "OffsetY", "PixelFormat", "AdcBitDepth", "ReverseX", "ReverseY", "IspEnable",
        "TestPattern",
        // Binning, decimation
        "BinningHorizontalMode", "BinningVerticalMode", "BinningHorizontal", "BinningVertical", "DecimationHorizontal",
        "DecimationVertical",
        // Rate
        "AcquisitionFrameRateEnable", "AcquisitionFrameRate",
        // Exposure
        "ExposureMode", "ExposureAuto", "ExposureTime", "SensorShutterMode",
        // Trigger
        "TriggerMode", "TriggerSource", "TriggerActivation", "TriggerOverlap", "TriggerDelay",
        // Analog
        "GainAuto", "Gain", "BlackLevel", "BlackLevelClampingEnable", "GammaEnable", "Gamma", "BalanceWhiteAuto",
        "BalanceRatio", "BalanceRatio",
        // Automatic exposure (13) and white balance
        "AutoExposureTargetGreyValueAuto", "AutoExposureTargetGreyValue", "AutoExposureLightingMode",
        "AutoExposureMeteringMode", "AutoExposureExposureTimeLowerLimit", "AutoExposureExposureTimeUpperLimit",
        "AutoExposureGainLowerLimit", "AutoExposureGainUpperLimit", "AutoExposureGreyValueLowerLimit",
        "AutoExposureGreyValueUpperLimit", "AutoExposureEVCompensation", "AutoExposureControlLoopDamping",
        "AutoExposureControlPriority", "AasRoiEnable", "AasRoiOffsetX", "AasRoiOffsetY", "AasRoiWidth", "AasRoiHeight",
        "BalanceWhiteAutoProfile", "BalanceWhiteAutoDamping", "BalanceWhiteAutoLowerLimit",
        "BalanceWhiteAutoUpperLimit", "ExposureActiveMode",
        // On-camera image processing
        "ColorTransformationEnable", "RgbTransformLightSource", "SaturationEnable", "Saturation", "SharpeningEnable",
        "SharpeningAuto", "Sharpening", "SharpeningThreshold", "DefectCorrectStaticEnable", "DefectCorrectionMode",
        // Link
        "DeviceLinkThroughputLimit", "DeviceLinkBandwidthReserve", "DeviceIndicatorMode"};
    std::multiset<std::string> expected;
    for (const char* const name : table1) {
        expected.insert(name);
    }
    ASSERT_EQ(expected.size(), 72u);
    std::multiset<std::string> actual;
    ASSERT_EQ(RegisterTable::PARAMETER_COUNT, 72u);
    for (U32 i = 0; i < RegisterTable::PARAMETER_COUNT; i++) {
        // A parameter of a selector entry is named "Feature[Entry]"
        const std::string name(RegisterTable::PARAMETERS[i].name);
        actual.insert(name.substr(0, name.find('[')));
    }
    ASSERT_EQ(actual, expected);
    // Each has its own parameter of the dictionary and its own read-back channel: a value set through the
    // typed parameter i is the value read for row i, and the value written back for row i is on the typed
    // channel i and on no other. Each row uses a different value.
    for (U32 i = 0; i < RegisterTable::PARAMETER_COUNT; i++) {
        const auto& parameter = RegisterTable::PARAMETERS[i];
        const std::string name(parameter.name);
        // The channel carries the name of the feature
        std::string channel(channelName(i));
        ASSERT_TRUE((channel == name.substr(0, name.find('['))) || (name.find('[') != std::string::npos))
            << name << " " << channel;
        this->clearHistory();
        F64 before = 0.0;
        const bool wasSet = this->component.parameterValue(i, before);
        // An enumeration and a flag take 1; a number takes a value of its own
        const bool small = (parameter.type == RegisterTable::FeatureType::ENUMERATION) ||
                           (parameter.type == RegisterTable::FeatureType::BOOLEAN);
        const F64 value = small ? 1.0 : static_cast<F64>(100 + i);
        this->setCameraParameter(i, value);
        if (::testing::Test::HasFatalFailure()) {
            return;
        }
        this->component.loadParameters();
        F64 got = 0.0;
        ASSERT_TRUE(this->component.parameterValue(i, got)) << name;
        ASSERT_EQ(got, value) << name;
        ASSERT_TRUE(wasSet || (before != value)) << name;
        this->component.writeReadBack(i, value);
        ASSERT_EQ(this->tlmSize, 1u) << name;
        this->expectReadBack(i, value);
        if (::testing::Test::HasFatalFailure()) {
            return;
        }
    }
    // The two slot parameters with no camera feature
    ASSERT_EQ(this->component.ackTimeoutMs(), 1000u);
    Fw::ParamValid valid = Fw::ParamValid::INVALID;
    ASSERT_EQ(this->component.paramGet_IMAGE_TIMEOUT(valid), 5000u);
}

}  // namespace Blackfly
