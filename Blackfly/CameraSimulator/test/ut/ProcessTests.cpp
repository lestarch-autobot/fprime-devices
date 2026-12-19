// ======================================================================
// \title  ProcessTests.cpp
// \brief  Unit tests of the simulator program: arguments, socket, log, signals
// ======================================================================
#include <gtest/gtest.h>
#include <signal.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cstdio>
#include <cstring>

#include "Blackfly/CameraSimulator/Mascots.hpp"
#include "Blackfly/CameraSimulator/RegisterAddresses.hpp"
#include "Blackfly/CameraSimulator/Simulator.hpp"
#include "Blackfly/CameraSimulator/test/ut/ProcessHarness.hpp"

namespace Blackfly {
namespace CamSim {
namespace Test {

namespace {

std::string number(U64 value) {
    char text[32];
    (void)::snprintf(text, sizeof text, "%llu", static_cast<unsigned long long>(value));
    return text;
}

//! A running simulator with its directory, socket and log
struct Running {
    TempDir dir;
    std::string socket;
    std::string log;
    Sim sim;
    explicit Running(U32 slot = 1) : socket(dir.path("sim.sock")), log(dir.path("sim.log")) {
        sim.start({"--slot", number(slot), "--socket", socket, "--log", log});
    }
};

//! Connect and take the HELLO record
void hello(Client& client, const std::string& socket, U32 slot) {
    ASSERT_TRUE(client.connect(socket));
    Record record;
    ASSERT_TRUE(client.read(record));
    EXPECT_EQ(record.channel, CHANNEL_CONTROL);
    EXPECT_EQ(record.kind, KIND_HELLO);
    char expected[64];
    (void)::snprintf(expected, sizeof expected, "CameraSimulator slot %u serial 999000%02u", slot, slot);
    EXPECT_EQ(std::string(record.payload.begin(), record.payload.end()), expected);
}

bool parse(const std::vector<std::string>& arguments, Options& options) {
    std::vector<char*> argv;
    static char program[] = "blackfly-camsim";
    argv.push_back(program);
    for (size_t i = 0; i < arguments.size(); i++) {
        argv.push_back(const_cast<char*>(arguments[i].c_str()));
    }
    char message[128];
    const bool good = parseArguments(static_cast<I32>(argv.size()), &argv[0], options, message, sizeof message);
    EXPECT_EQ(good, message[0] == '\0');
    return good;
}

}  // namespace

TEST(Process, SlotArgument) {
    Options options;
    for (U32 slot = 0; slot < SLOT_COUNT; slot++) {
        ASSERT_TRUE(parse({"--slot", number(slot)}, options));
        EXPECT_EQ(options.slot, slot);
        EXPECT_EQ(std::string(options.socketPath), "/tmp/blackfly-camsim-" + number(slot) + ".sock");
    }
    const char* const refused[] = {"12", "-1", "two", "", "1x", " 1", "99999999999999999999"};
    for (U32 i = 0; i < FW_NUM_ARRAY_ELEMENTS(refused); i++) {
        EXPECT_FALSE(parse({"--slot", refused[i]}, options)) << refused[i];
    }
    EXPECT_FALSE(parse({}, options));                          // no slot
    EXPECT_FALSE(parse({"--slot"}, options));                  // no value
    EXPECT_FALSE(parse({"--slot", "1", "--bogus", "1"}, options));
    EXPECT_FALSE(parse({"--slot", "1", "--socket", ""}, options));
    EXPECT_FALSE(parse({"--slot", "1", "--socket", std::string(300, 'a')}, options));
    EXPECT_FALSE(parse({"--slot", "1", "--width", "802"}, options));
    EXPECT_FALSE(parse({"--slot", "1", "--height", "5000"}, options));
    EXPECT_FALSE(parse({"--slot", "1", "--pixel-format", "YUV"}, options));
    EXPECT_FALSE(parse({"--slot", "1", "--offset-x", "4000", "--width", "1920"}, options));
    ASSERT_TRUE(parse({"--slot", "7", "--socket", "/tmp/x.sock", "--log", "/tmp/x.log", "--genicam-zip", "/tmp/x.zip", "--render", "/tmp/x.raw",
                       "--index", "5", "--timestamp-ns", "6", "--pixel-format", "0x01080001", "--width", "800", "--height", "256", "--offset-x", "4",
                       "--offset-y", "2", "--reverse-x", "--reverse-y"},
                      options));
    EXPECT_EQ(options.image.slot, 7u);
    EXPECT_EQ(options.image.blockId, 5u);
    EXPECT_EQ(options.image.timestampNs, 6u);
    EXPECT_EQ(options.image.pixelFormat, static_cast<U32>(PIXEL_MONO8));
    EXPECT_TRUE(options.image.reverseX && options.image.reverseY);
    // the program: a refused slot ends with status 1; an accepted one is shown in the log and HELLO
    Sim bad;
    bad.start({"--slot", "12"});
    EXPECT_EQ(bad.wait(5000), EXIT_BAD_ARGUMENT);
    Running running(11);
    Client client;
    hello(client, running.socket, 11);
    EXPECT_TRUE(waitForLine(running.log, "START slot 11 socket "));
}

TEST(Process, ProcessRenderFile) {
    Running running(2);
    Client client;
    hello(client, running.socket, 2);
    client.setUp(PIXEL_BAYER_RG12P, 1920, 1200);
    ASSERT_EQ(client.writeRegister(Addr::OFFSETX, 400).status(), STATUS_SUCCESS);
    ASSERT_EQ(client.writeRegister(Addr::REVERSEY, 1).status(), STATUS_SUCCESS);
    ASSERT_EQ(client.writeRegister(Addr::ACQUISITION_START, 1).status(), STATUS_SUCCESS);
    Frame first;
    Frame second;
    ASSERT_TRUE(client.frame(first));
    ASSERT_TRUE(client.frame(second));
    // the same image again from the values a product record holds
    const std::string file = running.dir.path("image.raw");
    Sim render;
    render.start({"--slot", "2", "--render", file, "--index", number(second.blockId()), "--timestamp-ns", number(second.timestampNs()),
                  "--pixel-format", "BayerRG12p", "--width", "1920", "--height", "1200", "--offset-x", "400", "--reverse-y"});
    EXPECT_EQ(render.wait(20000), EXIT_OK);
    EXPECT_EQ(readFile(file), second.payload);
    EXPECT_NE(first.payload, second.payload);
    // a file that cannot be written
    Sim unwritable;
    unwritable.start({"--slot", "2", "--render", running.dir.path("missing/image.raw"), "--width", "800", "--height", "256"});
    const I32 status = unwritable.wait(20000);
    EXPECT_GT(status, 0);
    Sim full;
    full.start({"--slot", "2", "--render", "/dev/full", "--width", "800", "--height", "256"});
    EXPECT_GT(full.wait(20000), 0);
}

TEST(Process, FrameLog) {
    // REQ-CamSim-053: one file per image with the bytes sent (leader, payload, trailer), the last `count` kept
    TempDir dir;
    const std::string socket = dir.path("sim.sock");
    const std::string log = dir.path("sim.log");
    const std::string frames = dir.path("frames");
    ASSERT_EQ(::mkdir(frames.c_str(), 0755), 0);
    Sim sim;
    sim.start({"--slot", "3", "--socket", socket, "--log", log, "--frame-log", frames, "3"});
    Client client;
    hello(client, socket, 3);
    client.setUp(PIXEL_BAYER_RG12P, 640, 480);
    // 2 images per second (the register is 125000000 / rate): the stop below arrives before a sixth
    ASSERT_EQ(client.writeRegister(Addr::ACQUISITION_FRAME_RATE_ENABLE, 1).status(), STATUS_SUCCESS);
    ASSERT_EQ(client.writeRegister(Addr::ACQUISITION_FRAME_RATE, 62500000).status(), STATUS_SUCCESS);
    ASSERT_EQ(client.writeRegister(Addr::ACQUISITION_START, 1).status(), STATUS_SUCCESS);
    const U32 images = 5;
    std::vector<Frame> received(images);
    for (U32 i = 0; i < images; i++) {
        ASSERT_TRUE(client.frame(received[i]));
    }
    ASSERT_EQ(client.writeRegister(Addr::ACQUISITION_STOP, 1).status(), STATUS_SUCCESS);
    EXPECT_EQ(client.streamRecordsSkipped, 0u);  // no sixth image before the stop
    sim.signal(SIGTERM);
    ASSERT_EQ(sim.wait(5000), EXIT_OK);
    U32 kept = 0;
    for (U32 i = 0; i < images; i++) {
        const std::string file = frames + "/frame-" + number(received[i].blockId()) + ".bin";
        struct stat info;
        const bool exists = (::stat(file.c_str(), &info) == 0);
        if (i < (images - 3)) {
            EXPECT_FALSE(exists) << "image " << i << " is older than the count";
            continue;
        }
        ASSERT_TRUE(exists) << "image " << i;
        kept++;
        std::vector<U8> sent = received[i].leader;
        sent.insert(sent.end(), received[i].payload.begin(), received[i].payload.end());
        sent.insert(sent.end(), received[i].trailer.begin(), received[i].trailer.end());
        EXPECT_EQ(readFile(file), sent) << "image " << i;
    }
    EXPECT_EQ(kept, 3u);
    EXPECT_EQ(countLines(log, "FAULT"), 0u);
}

TEST(Process, ProcessLogFailure) {
    TempDir dir;
    Sim full;
    full.start({"--slot", "1", "--socket", dir.path("a.sock"), "--log", "/dev/full"});
    EXPECT_EQ(full.wait(5000), EXIT_LOG);
    EXPECT_NE(::access(dir.path("a.sock").c_str(), F_OK), 0);  // no socket is left behind
    Sim missing;
    missing.start({"--slot", "1", "--socket", dir.path("b.sock"), "--log", dir.path("missing/sim.log")});
    EXPECT_EQ(missing.wait(5000), EXIT_LOG);
    Sim longPath;
    longPath.start({"--slot", "1", "--socket", dir.path("c.sock"), "--log", "/tmp/" + std::string(5000, 'x')});
    EXPECT_EQ(longPath.wait(5000), EXIT_LOG);
}

TEST(Process, ProcessReconnect) {
    Running running;
    {
        Client client;
        hello(client, running.socket, 1);
        client.setUp(PIXEL_MONO8, 800, 256);
        ASSERT_EQ(client.writeRegister(Addr::EXPOSURE_TIME, 2000).status(), STATUS_SUCCESS);
        ASSERT_EQ(client.writeRegister(Addr::ACQUISITION_START, 1).status(), STATUS_SUCCESS);
        Frame frame;
        ASSERT_TRUE(client.frame(frame));
    }  // disconnect while acquiring
    ASSERT_TRUE(waitForLine(running.log, "CLIENT DISCONNECTED"));
    Client again;
    hello(again, running.socket, 1);
    // power-up registers: default size and format, stream disabled, nothing queued
    EXPECT_EQ(again.readRegister(Addr::WIDTH).value(), SENSOR_WIDTH_PIXELS);
    EXPECT_EQ(again.readRegister(Addr::HEIGHT).value(), SENSOR_HEIGHT_PIXELS);
    EXPECT_EQ(again.readRegister(Addr::PIXEL_FORMAT).value(), static_cast<U32>(PIXEL_BAYER_RG8));
    EXPECT_EQ(again.readRegister(SIRM_CONTROL_ADDRESS).value(), 0u);
    EXPECT_EQ(again.readRegister(Addr::TRANSFER_QUEUE_CURRENT_BLOCK_COUNT).value(), 0u);
    EXPECT_EQ(again.writeRegister(Addr::WIDTH, 1920).status(), STATUS_SUCCESS);  // not locked: not acquiring
    // no frame arrives
    Record record;
    EXPECT_FALSE(again.read(record, 1000));
    EXPECT_EQ(again.streamRecordsSkipped, 0u);
    EXPECT_EQ(countLines(running.log, "CLIENT CONNECTED"), 2u);
}

TEST(Process, ProcessSecondClient) {
    Running running;
    Client first;
    hello(first, running.socket, 1);
    first.setUp(PIXEL_MONO8, 800, 256);
    ASSERT_EQ(first.writeRegister(Addr::ACQUISITION_START, 1).status(), STATUS_SUCCESS);
    Client second;
    ASSERT_TRUE(second.connect(running.socket));
    Record record;
    EXPECT_FALSE(second.read(record, 1000));  // no HELLO
    EXPECT_TRUE(second.closedByPeer());
    EXPECT_TRUE(waitForLine(running.log, "CLIENT REFUSED"));
    // the first client still gets frames and acknowledgements
    Frame frame;
    ASSERT_TRUE(first.frame(frame));
    ASSERT_TRUE(first.frame(frame));
    ASSERT_EQ(first.writeRegister(Addr::ACQUISITION_STOP, 1).status(), STATUS_SUCCESS);
    EXPECT_EQ(first.readRegister(Addr::WIDTH).value(), 800u);
    EXPECT_EQ(countLines(running.log, "CLIENT DISCONNECTED"), 0u);
}

TEST(Process, BadRecord) {
    Running running;
    struct Bad {
        const char* name;
        std::vector<U8> bytes;
        const char* logged;
    };
    const std::vector<U8> command = CoreHarness::build(COMMAND_READMEM, 1, CoreHarness::readBody(Addr::WIDTH, 4));
    std::vector<U8> cut = {0x53, 0x42, CHANNEL_CONTROL, KIND_DATA, 24, 0, 0, 0};
    cut.insert(cut.end(), command.begin(), command.begin() + 10);
    const std::vector<Bad> bad = {
        {"magic", {0x54, 0x42, CHANNEL_CONTROL, KIND_DATA, 0, 0, 0, 0}, "bad-header"},
        {"channel", {0x53, 0x42, 3, KIND_DATA, 0, 0, 0, 0}, "bad-header"},
        {"event channel", {0x53, 0x42, CHANNEL_EVENT, KIND_DATA, 0, 0, 0, 0}, "bad-header"},
        {"kind", {0x53, 0x42, CHANNEL_CONTROL, 3, 0, 0, 0, 0}, "bad-header"},
        {"hello from client", {0x53, 0x42, CHANNEL_CONTROL, KIND_HELLO, 0, 0, 0, 0}, "bad-header"},
        {"stream data from client", {0x53, 0x42, CHANNEL_STREAM, KIND_DATA, 0, 0, 0, 0}, "bad-header"},
        {"reset with payload", {0x53, 0x42, CHANNEL_STREAM, KIND_RESET, 1, 0, 0, 0}, "bad-header"},
        {"length", {0x53, 0x42, CHANNEL_CONTROL, KIND_DATA, 1, 0, 0x10, 0}, "bad-header"},  // 1 MiB + 1
        {"cut short", cut, "cut-short"},
    };
    for (size_t i = 0; i < bad.size(); i++) {
        SCOPED_TRACE(bad[i].name);
        const U32 rejected = countLines(running.log, "REJECTED");
        const U32 logged = countLines(running.log, bad[i].logged);
        Client client;
        hello(client, running.socket, 1);
        ASSERT_TRUE(client.sendRaw(bad[i].bytes));
        if (::strcmp(bad[i].logged, "cut-short") == 0) {
            client.close();  // the record ends before its length
        } else {
            EXPECT_TRUE(client.closedByPeer());
        }
        ASSERT_TRUE(waitForLine(running.log, "CLIENT DISCONNECTED"));
        for (U32 tries = 0; (tries < 200) && (countLines(running.log, "REJECTED") == rejected); tries++) {
            (void)::usleep(5000);
        }
        EXPECT_EQ(countLines(running.log, "REJECTED"), rejected + 1);
        EXPECT_EQ(countLines(running.log, bad[i].logged), logged + 1);
        // the simulator serves the next client
        Client next;
        hello(next, running.socket, 1);
        EXPECT_EQ(next.readRegister(Addr::WIDTH).value(), SENSOR_WIDTH_PIXELS);
    }
    // a record of the largest length is not a bad record: its command gets no answer, the connection stays
    Client client;
    hello(client, running.socket, 1);
    ASSERT_TRUE(client.send(CHANNEL_CONTROL, KIND_DATA, std::vector<U8>(RECORD_MAX_BYTES, 0x55)));
    ASSERT_TRUE(client.send(CHANNEL_STREAM, KIND_RESET, std::vector<U8>()));
    EXPECT_EQ(client.readRegister(Addr::WIDTH).value(), SENSOR_WIDTH_PIXELS);
    running.sim.signal(SIGTERM);
    EXPECT_EQ(running.sim.wait(2000), EXIT_OK);
    EXPECT_EQ(logValue(running.log, "EXIT", "rejected"), bad.size() + 1);
}

TEST(Process, ProcessBadSocketPath) {
    TempDir dir;
    Sim missing;
    missing.start({"--slot", "1", "--socket", dir.path("missing/sim.sock"), "--log", dir.path("a.log")});
    EXPECT_EQ(missing.wait(5000), EXIT_STARTUP);
    EXPECT_EQ(countLines(dir.path("a.log"), "FAULT"), 1u);
    // longer than the 107 characters a socket address holds
    Sim longPath;
    longPath.start({"--slot", "1", "--socket", "/tmp/" + std::string(120, 's'), "--log", dir.path("b.log")});
    EXPECT_EQ(longPath.wait(5000), EXIT_STARTUP);
    EXPECT_EQ(countLines(dir.path("b.log"), "FAULT socket path too long"), 1u);
    // a path another instance is serving
    Sim first;
    first.start({"--slot", "1", "--socket", dir.path("sim.sock"), "--log", dir.path("c.log")});
    ASSERT_TRUE(waitForLine(dir.path("c.log"), "LISTENING"));
    Sim second;
    second.start({"--slot", "1", "--socket", dir.path("sim.sock"), "--log", dir.path("d.log")});
    EXPECT_EQ(second.wait(5000), EXIT_STARTUP);
    EXPECT_EQ(countLines(dir.path("d.log"), "FAULT socket path in use"), 1u);
    Client client;
    hello(client, dir.path("sim.sock"), 1);  // the first instance still serves
}

TEST(Process, ProcessStaleSocket) {
    TempDir dir;
    const std::string socket = dir.path("sim.sock");
    {
        Sim killed;
        killed.start({"--slot", "4", "--socket", socket, "--log", dir.path("a.log")});
        Client client;
        hello(client, socket, 4);
        killed.signal(SIGKILL);
        EXPECT_EQ(killed.wait(2000), -SIGKILL);
    }
    ASSERT_EQ(::access(socket.c_str(), F_OK), 0);  // the path is left behind
    Sim next;
    next.start({"--slot", "4", "--socket", socket, "--log", dir.path("b.log")});
    Client client;
    ASSERT_TRUE(waitForLine(dir.path("b.log"), "LISTENING"));
    hello(client, socket, 4);
    EXPECT_EQ(client.readRegister(Addr::WIDTH).value(), SENSOR_WIDTH_PIXELS);
}

TEST(Process, AckBacklog) {
    Running running;
    Client client;
    hello(client, running.socket, 1);
    client.setUp(PIXEL_BAYER_RG8, SENSOR_WIDTH_PIXELS, SENSOR_HEIGHT_PIXELS);
    ASSERT_EQ(client.writeRegister(Addr::ACQUISITION_START, 1).status(), STATUS_SUCCESS);
    // read nothing until no LEADER line appears for two periods: the stream write is blocked
    U32 leaders = 0;
    for (U32 i = 0; i < 100; i++) {
        (void)::usleep(400000);
        const U32 now = countLines(running.log, "LEADER ");
        if ((now == leaders) && (now > 0)) {
            break;
        }
        leaders = now;
    }
    ASSERT_GT(leaders, 0u);
    // four commands without reading: the connection stays open
    for (U16 i = 0; i < ACK_QUEUE_DEPTH; i++) {
        ASSERT_TRUE(client.send(CHANNEL_CONTROL, KIND_DATA, CoreHarness::build(COMMAND_READMEM, 100 + i, CoreHarness::readBody(Addr::WIDTH, 4))));
    }
    (void)::usleep(500000);
    EXPECT_EQ(countLines(running.log, "CLIENT BACKLOG"), 0u);
    EXPECT_EQ(countLines(running.log, "CLIENT DISCONNECTED"), 0u);
    // the fifth closes it
    ASSERT_TRUE(client.send(CHANNEL_CONTROL, KIND_DATA, CoreHarness::build(COMMAND_READMEM, 104, CoreHarness::readBody(Addr::WIDTH, 4))));
    EXPECT_TRUE(waitForLine(running.log, "CLIENT BACKLOG"));
    EXPECT_TRUE(client.closedByPeer(5000));
    // and the simulator serves a new client
    Client next;
    hello(next, running.socket, 1);
    EXPECT_EQ(next.readRegister(Addr::WIDTH).value(), SENSOR_WIDTH_PIXELS);
}

TEST(Process, ProcessResetRecordInFlight) {
    Running running;
    Client client;
    hello(client, running.socket, 1);
    client.setUp(PIXEL_BAYER_RG8, SENSOR_WIDTH_PIXELS, SENSOR_HEIGHT_PIXELS);
    ASSERT_EQ(client.writeRegister(Addr::ACQUISITION_START, 1).status(), STATUS_SUCCESS);
    // read nothing until no LEADER line appears for two periods: a stream record is partly in the socket
    U32 leaders = 0;
    for (U32 i = 0; i < 100; i++) {
        (void)::usleep(400000);
        const U32 now = countLines(running.log, "LEADER ");
        if ((now == leaders) && (now > 0)) {
            break;
        }
        leaders = now;
    }
    ASSERT_GT(leaders, 0u);
    // the reset finds that record in flight; the client then reads, and the record goes out whole
    ASSERT_TRUE(client.send(CHANNEL_STREAM, KIND_RESET, {}));
    ASSERT_TRUE(waitForLine(running.log, "MSG stream RESET"));
    EXPECT_EQ(client.readRegister(Addr::WIDTH).value(), SENSOR_WIDTH_PIXELS);
    EXPECT_GT(client.streamRecordsSkipped, 0u);
    EXPECT_TRUE(waitForLine(running.log, "ABANDONED"));
    EXPECT_EQ(countLines(running.log, "ABANDONED"), 1u);
    EXPECT_EQ(running.sim.wait(0), STILL_RUNNING);
    // no stream record follows, and a new acquisition gives whole frames
    Record record;
    EXPECT_FALSE(client.read(record, 500));
    ASSERT_EQ(client.writeRegister(Addr::ACQUISITION_START, 1).status(), STATUS_SUCCESS);
    Frame whole;
    ASSERT_TRUE(client.frame(whole));
    EXPECT_EQ(whole.payload.size(), static_cast<size_t>(SENSOR_WIDTH_PIXELS) * SENSOR_HEIGHT_PIXELS);
    EXPECT_EQ(whole.trailerStatus(), 0u);
    EXPECT_EQ(running.sim.wait(0), STILL_RUNNING);
    EXPECT_EQ(countLines(running.log, "CLIENT DISCONNECTED"), 0u);
}

TEST(Process, ProcessStartupFailure) {
    TempDir dir;
    Sim unreadable;
    unreadable.start({"--slot", "1", "--socket", dir.path("a.sock"), "--log", dir.path("a.log"), "--genicam-zip", dir.path("missing.zip")});
    EXPECT_EQ(unreadable.wait(5000), EXIT_STARTUP);
    EXPECT_EQ(countLines(dir.path("a.log"), "FAULT cannot read the device description file"), 1u);
    EXPECT_NE(::access(dir.path("a.sock").c_str(), F_OK), 0);
    // the image buffer is 73.4 MB: with 64 MB of address space the request is refused
    Sim noMemory;
    noMemory.start({"--slot", "1", "--socket", dir.path("b.sock"), "--log", dir.path("b.log")}, 64ull * 1024 * 1024);
    EXPECT_EQ(noMemory.wait(5000), EXIT_STARTUP);
    EXPECT_EQ(countLines(dir.path("b.log"), "FAULT no memory for the image buffer"), 1u);
    // a readable file is served
    const std::string zip = dir.path("description.zip");
    FILE* const file = ::fopen(zip.c_str(), "wb");
    ASSERT_NE(file, nullptr);
    std::vector<U8> content(67623);
    for (size_t i = 0; i < content.size(); i++) {
        content[i] = static_cast<U8>(i * 13);
    }
    ASSERT_EQ(::fwrite(&content[0], 1, content.size(), file), content.size());
    (void)::fclose(file);
    Sim good;
    good.start({"--slot", "1", "--socket", dir.path("c.sock"), "--log", dir.path("c.log"), "--genicam-zip", zip});
    Client client;
    hello(client, dir.path("c.sock"), 1);
    const Ack ack = client.readRegister(FILE_ADDRESS + 1000, 16);
    ASSERT_EQ(ack.status(), STATUS_SUCCESS);
    EXPECT_EQ(0, ::memcmp(&ack.bytes[GENCP_HEADER_BYTES], &content[1000], 16));
}

TEST(Process, ProcessSigterm) {
    Running running;
    Client client;
    hello(client, running.socket, 1);
    client.setUp(PIXEL_MONO8, 800, 256);
    ASSERT_EQ(client.writeRegister(Addr::ACQUISITION_START, 1).status(), STATUS_SUCCESS);
    Frame frame;
    ASSERT_TRUE(client.frame(frame));
    const U64 before = monotonicUs();
    running.sim.signal(SIGTERM);
    EXPECT_EQ(running.sim.wait(1000), EXIT_OK);
    EXPECT_LT(monotonicUs() - before, 1000000u);
    EXPECT_NE(::access(running.socket.c_str(), F_OK), 0);  // the socket path is removed
    EXPECT_EQ(countLines(running.log, "EXIT accepted "), 1u);
    EXPECT_GE(logValue(running.log, "EXIT", "frames"), 1u);
    EXPECT_GT(logValue(running.log, "EXIT", "rss_kb"), 0u);
    // without a client as well
    Running idle;
    ASSERT_TRUE(waitForLine(idle.log, "LISTENING"));
    idle.sim.signal(SIGTERM);
    EXPECT_EQ(idle.sim.wait(1000), EXIT_OK);
    EXPECT_NE(::access(idle.socket.c_str(), F_OK), 0);
}

}  // namespace Test
}  // namespace CamSim
}  // namespace Blackfly
