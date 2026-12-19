// ======================================================================
// \title  LoadTests.cpp
// \brief  Unit tests of the simulator program under load: rate, slow client, Table 9 loads
// ======================================================================
#include <gtest/gtest.h>
#include <poll.h>
#include <sched.h>
#include <signal.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <fstream>

#include "Blackfly/CameraSimulator/RegisterAddresses.hpp"
#include "Blackfly/CameraSimulator/RegisterModel.hpp"
#include "Blackfly/CameraSimulator/Simulator.hpp"
#include "Blackfly/CameraSimulator/test/ut/ProcessHarness.hpp"

namespace Blackfly {
namespace CamSim {
namespace Test {

namespace {

const U32 FRAME_TIME_NUMERATOR = 125000000;  // AcquisitionFrameRate register = this / frames per second

//! Pins the test (the reading client) to hardware threads 0 to 3 for its lifetime
class FourThreads {
  public:
    FourThreads() {
        cpu_set_t four;
        CPU_ZERO(&four);
        for (U32 i = 0; i < 4; i++) {
            CPU_SET(i, &four);
        }
        this->m_ok = (::sched_getaffinity(0, sizeof this->m_before, &this->m_before) == 0) && (::sched_setaffinity(0, sizeof four, &four) == 0);
    }
    ~FourThreads() {
        if (this->m_ok) {
            (void)::sched_setaffinity(0, sizeof this->m_before, &this->m_before);
        }
    }
    bool ok() const { return this->m_ok; }

  private:
    cpu_set_t m_before;
    bool m_ok;
};

std::string text(U64 value) {
    char buffer[32];
    (void)::snprintf(buffer, sizeof buffer, "%llu", static_cast<unsigned long long>(value));
    return buffer;
}

struct Instance {
    TempDir dir;
    std::string socket;
    std::string log;
    Sim sim;
    Client client;
    U64 expectedBlockId;
    U32 frames;
    U32 payloadSeen;
    U32 acks;
    U32 leaders;
    U64 firstLeaderUs;  //!< arrival of the first leader, on the test's clock
    U64 lastLeaderUs;
    Record record;
    //! Mean leader interval on the test's clock, within 2 percent of the period
    void checkInterval(U64 periodUs) const {
        ASSERT_GT(this->leaders, 1u);
        const double meanUs = static_cast<double>(this->lastLeaderUs - this->firstLeaderUs) / static_cast<double>(this->leaders - 1);
        EXPECT_NEAR(meanUs, static_cast<double>(periodUs), 0.02 * static_cast<double>(periodUs));
        std::printf("[ MEASURED ] period %llu us: %u leaders, mean spacing %.1f us\n", static_cast<unsigned long long>(periodUs), this->leaders, meanUs);
    }
    void start(U32 slot, I32 cpu = -1) {
        this->socket = this->dir.path("sim.sock");
        this->log = this->dir.path("sim.log");
        this->expectedBlockId = 0;
        this->frames = 0;
        this->payloadSeen = 0;
        this->acks = 0;
        this->leaders = 0;
        this->firstLeaderUs = 0;
        this->lastLeaderUs = 0;
        this->sim.start({"--slot", text(slot), "--socket", this->socket, "--log", this->log}, 0, cpu);
        ASSERT_TRUE(this->client.connect(this->socket));
        Record hello;
        ASSERT_TRUE(this->client.read(hello));
        ASSERT_EQ(hello.kind, KIND_HELLO);
    }
    //! Largest link throughput, then the wanted rate in thousandths of a frame per second
    void setRate(U32 milliHz) {
        const U32 most = this->client.readRegister(Addr::DEVICE_LINK_THROUGHPUT_LIMIT_MAX).value();
        ASSERT_EQ(this->client.writeRegister(Addr::DEVICE_LINK_THROUGHPUT_LIMIT, most).status(), STATUS_SUCCESS);
        ASSERT_EQ(this->client.writeRegister(Addr::ACQUISITION_FRAME_RATE_ENABLE, 1).status(), STATUS_SUCCESS);
        const U32 frameTime = static_cast<U32>((static_cast<U64>(FRAME_TIME_NUMERATOR) * 1000) / milliHz);
        ASSERT_EQ(this->client.writeRegister(Addr::ACQUISITION_FRAME_RATE, frameTime).status(), STATUS_SUCCESS);
    }
    //! Period the simulator states, in microseconds
    U64 periodUs() {
        const U32 resulting = this->client.readRegister(Addr::ACQUISITION_RESULTING_FRAME_RATE).value();
        return (static_cast<U64>(resulting) * 1000000ull) / RATE_NUMERATOR;
    }
    //! Stop, end the process, and check its log
    void finish(U64 framesWanted) {
        // frames still on the way are read before the stop acknowledgement
        ASSERT_TRUE(this->client.send(CHANNEL_CONTROL, KIND_DATA,
                                      CoreHarness::build(COMMAND_WRITEMEM, 9000, CoreHarness::writeBody(Addr::ACQUISITION_STOP, {1, 0, 0, 0}))));
        Record record;
        ASSERT_TRUE(this->client.readControl(record, 10000));
        EXPECT_EQ(this->client.readRegister(Addr::TRANSFER_QUEUE_OVERFLOW_COUNT).value(), 0u);
        this->sim.signal(SIGTERM);
        EXPECT_EQ(this->sim.wait(2000), EXIT_OK);
        EXPECT_EQ(logValue(this->log, "EXIT", "dropped"), 0u);
        EXPECT_EQ(logValue(this->log, "EXIT", "late"), 0u) << "the simulator was late: this run is no evidence";
        EXPECT_EQ(countLines(this->log, "LATE"), 0u);
        EXPECT_GE(this->frames, framesWanted);
        std::printf("[ MEASURED ] frames %u rss_kb %llu cpu_us %llu cpu_us_per_frame %llu\n", this->frames,
                    static_cast<unsigned long long>(logValue(this->log, "EXIT", "rss_kb")),
                    static_cast<unsigned long long>(logValue(this->log, "EXIT", "cpu_us")),
                    static_cast<unsigned long long>(logValue(this->log, "EXIT", "cpu_us_per_frame")));
    }
};

//! Read one record of an instance and follow its frame: every block ID follows the last, every frame is whole.
//! Acknowledgements (of triggers) are counted. \return false on time-out
bool pump(Instance& instance, U32 payloadBytes, U32 timeoutMs) {
    Record& record = instance.record;  // reused: no allocation per record
    if (!instance.client.read(record, timeoutMs)) {
        return false;
    }
    if (record.channel == CHANNEL_CONTROL) {
        instance.acks++;
    } else if ((record.payload.size() == LEADER_BYTES) && (loadLe(&record.payload[0], 4) == PREFIX_LEADER)) {
        EXPECT_EQ(loadLe(&record.payload[8], 8), instance.expectedBlockId);
        instance.expectedBlockId = loadLe(&record.payload[8], 8) + 1;
        instance.lastLeaderUs = monotonicUs();
        instance.firstLeaderUs = (instance.leaders == 0) ? instance.lastLeaderUs : instance.firstLeaderUs;
        instance.leaders++;
        instance.payloadSeen = 0;
    } else if ((record.payload.size() == TRAILER_BYTES) && (loadLe(&record.payload[0], 4) == PREFIX_TRAILER)) {
        EXPECT_EQ(instance.payloadSeen, payloadBytes);
        instance.frames++;
    } else {
        instance.payloadSeen += static_cast<U32>(record.payload.size());
    }
    return true;
}

double cpuMhz() {
    std::ifstream file("/proc/cpuinfo");
    std::string line;
    while (std::getline(file, line)) {
        if (line.compare(0, 7, "cpu MHz") == 0) {
            return std::atof(line.c_str() + line.find(':') + 1);
        }
    }
    return 0.0;
}

}  // namespace

TEST(Process, ProcessLongFrame) {
    // A frame of more records than one output pass writes (64) arrives whole without further input
    Instance instance;
    instance.start(4);
    Client& client = instance.client;
    client.setUp(PIXEL_BAYER_RG8, 1920, 1200);
    const U32 payload = client.readRegister(Addr::PAYLOAD_SIZE).value();
    const U32 transferSize = 8192;
    ASSERT_EQ(client.writeRegister(SIRM_CONTROL_ADDRESS, 0).status(), STATUS_SUCCESS);
    ASSERT_EQ(client.writeRegister(SIRM_TRANSFER_SIZE_ADDRESS, transferSize).status(), STATUS_SUCCESS);
    ASSERT_EQ(client.writeRegister(SIRM_TRANSFER_COUNT_ADDRESS, payload / transferSize).status(), STATUS_SUCCESS);
    ASSERT_EQ(client.writeRegister(SIRM_FINAL1_SIZE_ADDRESS, payload % transferSize).status(), STATUS_SUCCESS);
    ASSERT_EQ(client.writeRegister(SIRM_CONTROL_ADDRESS, 1).status(), STATUS_SUCCESS);
    ASSERT_GT(payload / transferSize, 200u);
    ASSERT_EQ(client.writeRegister(Addr::ACQUISITION_MODE, 1).status(), STATUS_SUCCESS);  // SingleFrame
    ASSERT_EQ(client.writeRegister(Addr::ACQUISITION_START, 1).status(), STATUS_SUCCESS);
    // nothing is sent while the frame is read: leader, 282 transfers, trailer
    U32 records = 0;
    while ((instance.frames == 0) && (records < 1000)) {  // pump() checks the payload size at the trailer
        ASSERT_TRUE(pump(instance, payload, 3000)) << "the frame stopped after " << records << " records";
        records++;
    }
    EXPECT_EQ(instance.frames, 1u);
    EXPECT_EQ(records, 2 + (payload + transferSize - 1) / transferSize);
    instance.sim.signal(SIGTERM);
    EXPECT_EQ(instance.sim.wait(2000), EXIT_OK);
}

TEST(Process, ProcessFrameRate) {
    const U32 DURATION_US = 10000000;
    Instance instance;
    instance.start(1);
    instance.client.setUp(PIXEL_BAYER_RG8, 1920, 1200);
    // the highest rate: the resulting rate with the rate control off
    const U32 most = instance.client.readRegister(Addr::DEVICE_LINK_THROUGHPUT_LIMIT_MAX).value();
    ASSERT_EQ(instance.client.writeRegister(Addr::DEVICE_LINK_THROUGHPUT_LIMIT, most).status(), STATUS_SUCCESS);
    ASSERT_EQ(instance.client.writeRegister(Addr::ACQUISITION_FRAME_RATE_ENABLE, 0).status(), STATUS_SUCCESS);
    const U64 shortestUs = instance.periodUs();
    ASSERT_GT(shortestUs, 0u);
    ASSERT_LT(shortestUs, 200000u);  // above 5 frames/s
    const U64 periodsUs[] = {1000000, 200000, shortestUs};
    for (U32 i = 0; i < FW_NUM_ARRAY_ELEMENTS(periodsUs); i++) {
        SCOPED_TRACE(periodsUs[i]);
#if defined(__SANITIZE_ADDRESS__)
        // The program of a sanitizer build is several times slower: the highest rate is measured on an optimized
        // build, named by CAMSIM_UT_BINARY
        if ((i == 2) && (::getenv("CAMSIM_UT_BINARY") == nullptr)) {
            // Reported as skipped, not as passed: the two lower rates above were measured
            GTEST_SKIP() << "period " << periodsUs[i]
                         << " us not measured: set CAMSIM_UT_BINARY to an optimized blackfly-camsim";
        }
#endif
        if (i < 2) {
            instance.setRate(static_cast<U32>(1000000000ull / periodsUs[i]));
        } else {
            ASSERT_EQ(instance.client.writeRegister(Addr::ACQUISITION_FRAME_RATE_ENABLE, 0).status(), STATUS_SUCCESS);
        }
        ASSERT_NEAR(static_cast<double>(instance.periodUs()), static_cast<double>(periodsUs[i]), 1.0);
        // A run in which the simulator itself was late (a LATE log line) is no evidence: it is repeated, three runs at most
        bool valid = false;
        for (U32 attempt = 0; (attempt < 3) && !valid; attempt++) {
            const U32 lateBefore = countLines(instance.log, "LATE");
            ASSERT_EQ(instance.client.writeRegister(Addr::ACQUISITION_START, 1).status(), STATUS_SUCCESS);
            // leader arrivals on this client's clock
            U64 firstUs = 0;
            U64 lastUs = 0;
            U32 leaders = 0;
            const U64 untilUs = monotonicUs() + DURATION_US;
            Record record;
            while (monotonicUs() < untilUs) {
                if (!instance.client.read(record, static_cast<U32>((untilUs - monotonicUs()) / 1000 + 1))) {
                    break;
                }
                if ((record.channel == CHANNEL_STREAM) && (record.payload.size() == LEADER_BYTES)) {
                    lastUs = monotonicUs();
                    firstUs = (leaders == 0) ? lastUs : firstUs;
                    leaders++;
                }
            }
            ASSERT_TRUE(instance.client.send(CHANNEL_CONTROL, KIND_DATA,
                                             CoreHarness::build(COMMAND_WRITEMEM, 9000, CoreHarness::writeBody(Addr::ACQUISITION_STOP, {1, 0, 0, 0}))));
            ASSERT_TRUE(instance.client.readControl(record, 10000));
            EXPECT_EQ(instance.client.readRegister(Addr::TRANSFER_QUEUE_OVERFLOW_COUNT).value(), 0u);
            valid = (countLines(instance.log, "LATE") == lateBefore);
            if (!valid) {
                std::printf("[ REPEATED ] period %llu us: the simulator was late\n", static_cast<unsigned long long>(periodsUs[i]));
                continue;
            }
            ASSERT_GE(leaders, 9u);
            const double meanUs = static_cast<double>(lastUs - firstUs) / static_cast<double>(leaders - 1);
            EXPECT_NEAR(meanUs, static_cast<double>(periodsUs[i]), 0.02 * static_cast<double>(periodsUs[i]));
            EXPECT_GE(leaders, static_cast<U32>((DURATION_US - 400000) / periodsUs[i]));
            std::printf("[ MEASURED ] period %llu us: %u leaders, mean spacing %.1f us\n", static_cast<unsigned long long>(periodsUs[i]), leaders,
                        meanUs);
        }
        EXPECT_TRUE(valid) << "the simulator was late in three runs";
    }
}

TEST(Process, ProcessSlowClient) {
    Instance instance;
    instance.start(1);
    instance.client.setUp(PIXEL_BAYER_RG8, SENSOR_WIDTH_PIXELS, SENSOR_HEIGHT_PIXELS);
    const U32 payloadBytes = instance.client.readRegister(Addr::PAYLOAD_SIZE).value();
    instance.setRate(5000);
    ASSERT_EQ(instance.client.writeRegister(Addr::ACQUISITION_START, 1).status(), STATUS_SUCCESS);
    // stalled for 20 periods: one frame is on its way, nine wait, the others are lost
    (void)::usleep(4000000);
    std::vector<U64> blockIds;
    Frame frame;
    for (U32 i = 0; i < 20; i++) {
        ASSERT_TRUE(instance.client.frame(frame));
        EXPECT_EQ(frame.payload.size(), payloadBytes);   // whole frames only
        EXPECT_EQ(frame.trailer.size(), static_cast<size_t>(TRAILER_BYTES));
        EXPECT_EQ(frame.trailerStatus(), 0u);            // trailer status: success
        blockIds.push_back(frame.blockId());
    }
    // exactly nine waited behind the frame on its way
    for (U32 i = 0; i <= 9; i++) {
        EXPECT_EQ(blockIds[i], i);
    }
    EXPECT_GT(blockIds[10], 10u);
    // frames still on the way are read up to the stop acknowledgement
    ASSERT_TRUE(instance.client.send(CHANNEL_CONTROL, KIND_DATA,
                                     CoreHarness::build(COMMAND_WRITEMEM, 9000, CoreHarness::writeBody(Addr::ACQUISITION_STOP, {1, 0, 0, 0}))));
    Record record;
    U64 lastBlockId = blockIds.back();
    U64 gaps = 0;
    for (size_t i = 1; i < blockIds.size(); i++) {
        ASSERT_GT(blockIds[i], blockIds[i - 1]);
        gaps += blockIds[i] - blockIds[i - 1] - 1;
    }
    U32 payloadSeen = 0;
    // bounded: at most the frame on its way
    for (U32 i = 0; i < 64; i++) {
        ASSERT_TRUE(instance.client.read(record, 10000));
        if (record.channel == CHANNEL_CONTROL) {
            break;
        }
        if (record.payload.size() == LEADER_BYTES) {
            const U64 blockId = loadLe(&record.payload[8], 8);
            ASSERT_GT(blockId, lastBlockId);
            gaps += blockId - lastBlockId - 1;
            lastBlockId = blockId;
            payloadSeen = 0;
        } else if (record.payload.size() == TRAILER_BYTES) {
            EXPECT_EQ(payloadSeen, payloadBytes);
        } else {
            payloadSeen += static_cast<U32>(record.payload.size());
        }
    }
    ASSERT_EQ(record.channel, CHANNEL_CONTROL);
    const U32 overflow = instance.client.readRegister(Addr::TRANSFER_QUEUE_OVERFLOW_COUNT).value();
    EXPECT_GT(overflow, 0u);
    // frames dropped after the last delivered leader leave no gap to see: the count is at least the gaps
    EXPECT_GE(overflow, gaps);
    EXPECT_LE(overflow - gaps, 9u + 1u);  // at most the frames emptied by the stop were preceded by unseen drops
    EXPECT_EQ(countLines(instance.log, "CLIENT DISCONNECTED"), 0u);
}

TEST(Process, ProcessFiveHz) {
    // A load measurement of the sanitizer build is no evidence: it needs the optimized program
    if (::getenv("CAMSIM_UT_BINARY") == nullptr) {
        GTEST_SKIP() << "set CAMSIM_UT_BINARY to an optimized blackfly-camsim";
    }
    const U32 DURATION_US = 60000000;
    const FourThreads pinned;
    ASSERT_TRUE(pinned.ok());
    Instance instance;
    instance.start(1, 0);
    instance.client.setUp(PIXEL_BAYER_RG8, SENSOR_WIDTH_PIXELS, SENSOR_HEIGHT_PIXELS);
    const U32 payloadBytes = instance.client.readRegister(Addr::PAYLOAD_SIZE).value();
    ASSERT_EQ(payloadBytes, SENSOR_WIDTH_PIXELS * SENSOR_HEIGHT_PIXELS);
    instance.setRate(5000);
    ASSERT_EQ(instance.periodUs(), 200000u);
    ASSERT_EQ(instance.client.writeRegister(Addr::ACQUISITION_START, 1).status(), STATUS_SUCCESS);
    const U64 untilUs = monotonicUs() + DURATION_US;
    while (monotonicUs() < untilUs) {
        if (!pump(instance, payloadBytes, static_cast<U32>((untilUs - monotonicUs()) / 1000 + 1))) {
            break;
        }
        ASSERT_FALSE(::testing::Test::HasFailure());
    }
    const double mhz = cpuMhz();
    std::printf("[ MEASURED ] cpu MHz %.0f%s\n", mhz, (mhz > 1900.0) ? ": above 1.9 GHz, not for record" : "");
    instance.checkInterval(200000);
    instance.finish(295);
}

TEST(Process, ProcessElevenInstances) {
    // A load measurement of the sanitizer build is no evidence: it needs the optimized program
    if (::getenv("CAMSIM_UT_BINARY") == nullptr) {
        GTEST_SKIP() << "set CAMSIM_UT_BINARY to an optimized blackfly-camsim";
    }
    const U32 DURATION_US = 60000000;
    const U32 COUNT = 11;
    const U32 TRIGGER_SOURCE_SOFTWARE = 31;
    const U32 payloadBytes = SENSOR_WIDTH_PIXELS * SENSOR_HEIGHT_PIXELS;
    const FourThreads pinned;
    ASSERT_TRUE(pinned.ok());
    Instance instances[COUNT];
    U64 periodUs[COUNT];
    U64 nextTriggerUs[COUNT];
    U32 triggers[COUNT];
    for (U32 i = 0; i < COUNT; i++) {
        // Slot N at 0.4 + 0.2 (N - 1) frames/s, N = 1 to 11; the instances share four hardware threads.
        // The frame rate register does not go below 1 frame/s: each frame is asked for by a software trigger.
        periodUs[i] = 1000000000ull / (400 + 200 * i);
        triggers[i] = 0;
        instances[i].start(i + 1, static_cast<I32>(i % 4));
        instances[i].client.setUp(PIXEL_BAYER_RG8, SENSOR_WIDTH_PIXELS, SENSOR_HEIGHT_PIXELS);
        ASSERT_EQ(instances[i].client.writeRegister(Addr::TRIGGER_SOURCE, TRIGGER_SOURCE_SOFTWARE).status(), STATUS_SUCCESS);
        ASSERT_EQ(instances[i].client.writeRegister(Addr::TRIGGER_MODE, 1).status(), STATUS_SUCCESS);
    }
    for (U32 i = 0; i < COUNT; i++) {
        ASSERT_EQ(instances[i].client.writeRegister(Addr::ACQUISITION_START, 1).status(), STATUS_SUCCESS);
    }
    const U64 startUs = monotonicUs();
    const U64 untilUs = startUs + DURATION_US;
    for (U32 i = 0; i < COUNT; i++) {
        nextTriggerUs[i] = startUs + periodUs[i];
    }
    // One reader for all instances, in turn; the last trigger leaves 2 s for its frame
    while (monotonicUs() < untilUs) {
        struct pollfd entries[COUNT];
        for (U32 i = 0; i < COUNT; i++) {
            const U64 nowUs = monotonicUs();
            if ((nowUs >= nextTriggerUs[i]) && (nowUs < untilUs - 2000000)) {
                ASSERT_TRUE(instances[i].client.send(
                    CHANNEL_CONTROL, KIND_DATA,
                    CoreHarness::build(COMMAND_WRITEMEM, static_cast<U16>(triggers[i]), CoreHarness::writeBody(Addr::TRIGGER_SOFTWARE, {1, 0, 0, 0}))));
                triggers[i]++;
                nextTriggerUs[i] += periodUs[i];
            }
            entries[i].fd = instances[i].client.fd();
            entries[i].events = POLLIN;
            entries[i].revents = 0;
        }
        if (::poll(entries, COUNT, 2) <= 0) {
            continue;
        }
        for (U32 i = 0; i < COUNT; i++) {
            if ((entries[i].revents & POLLIN) != 0) {
                ASSERT_TRUE(pump(instances[i], payloadBytes, 5000)) << "slot " << (i + 1);
            }
        }
        ASSERT_FALSE(::testing::Test::HasFailure());
    }
    const double mhz = cpuMhz();
    std::printf("[ MEASURED ] cpu MHz %.0f%s\n", mhz, (mhz > 1900.0) ? ": above 1.9 GHz, not for record" : "");
    U32 total = 0;
    for (U32 i = 0; i < COUNT; i++) {
        SCOPED_TRACE(i + 1);
        EXPECT_EQ(instances[i].frames, triggers[i]);  // one whole frame per trigger
        EXPECT_EQ(instances[i].acks, triggers[i]);
        EXPECT_GE(triggers[i], static_cast<U32>((DURATION_US - 2000000) / periodUs[i]) - 1);
        total += instances[i].frames;
        instances[i].checkInterval(periodUs[i]);
        instances[i].finish(triggers[i]);
    }
    EXPECT_GE(total, 610u);  // 10.8 frames/s for 58 s, less one frame per slot
}

}  // namespace Test
}  // namespace CamSim
}  // namespace Blackfly
