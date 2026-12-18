// ======================================================================
// \title  ProcessHarness.cpp
// \brief  Start the simulator program and talk to it over its socket
// ======================================================================
#include "Blackfly/CameraSimulator/test/ut/ProcessHarness.hpp"

#include <gtest/gtest.h>
#include <dirent.h>
#include <fcntl.h>
#include <poll.h>
#include <sched.h>
#include <signal.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>

#include "Blackfly/CameraSimulator/RegisterAddresses.hpp"
#include "Blackfly/CameraSimulator/Simulator.hpp"

namespace Blackfly {
namespace CamSim {
namespace Test {

U64 monotonicUs() {
    struct timespec now;
    (void)::clock_gettime(CLOCK_MONOTONIC, &now);
    return static_cast<U64>(now.tv_sec) * 1000000ull + static_cast<U64>(now.tv_nsec) / 1000;
}

TempDir::TempDir() {
    char name[] = "/tmp/camsim-ut-XXXXXX";
    const char* const made = ::mkdtemp(name);
    EXPECT_NE(made, nullptr);
    this->m_path = name;
}

TempDir::~TempDir() {
    if (::getenv("CAMSIM_UT_KEEP") != nullptr) {
        return;  // logs are kept for a person to read
    }
    DIR* const directory = ::opendir(this->m_path.c_str());
    if (directory != nullptr) {
        for (struct dirent* entry = ::readdir(directory); entry != nullptr; entry = ::readdir(directory)) {
            if ((::strcmp(entry->d_name, ".") != 0) && (::strcmp(entry->d_name, "..") != 0)) {
                (void)::unlink((this->m_path + "/" + entry->d_name).c_str());
            }
        }
        (void)::closedir(directory);
    }
    (void)::rmdir(this->m_path.c_str());
}

std::string TempDir::path(const char* name) const {
    return this->m_path + "/" + name;
}

Sim::Sim() : m_pid(-1) {}

Sim::~Sim() {
    if (this->m_pid > 0) {
        (void)::kill(this->m_pid, SIGKILL);
        (void)::waitpid(this->m_pid, nullptr, 0);
    }
}

void Sim::start(const std::vector<std::string>& arguments, U64 memoryLimitBytes, I32 cpu) {
    std::vector<char*> argv;
    // CAMSIM_UT_BINARY names another build of the program, e.g. an optimized one for the load tests
    static char built[] = CAMSIM_BINARY;
    char* const named = ::getenv("CAMSIM_UT_BINARY");
    char* const program = (named != nullptr) ? named : built;
    argv.push_back(program);
    for (size_t i = 0; i < arguments.size(); i++) {
        argv.push_back(const_cast<char*>(arguments[i].c_str()));
    }
    argv.push_back(nullptr);
    this->m_pid = ::fork();
    ASSERT_GE(this->m_pid, 0);
    if (this->m_pid == 0) {
        if (memoryLimitBytes > 0) {
            struct rlimit limit;
            limit.rlim_cur = memoryLimitBytes;
            limit.rlim_max = memoryLimitBytes;
#if defined(__SANITIZE_ADDRESS__)
            // a sanitizer build reserves address space of its own: its allocator refuses the request instead.
            // A program named by CAMSIM_UT_BINARY is an optimized build without the sanitizer.
            if ((::getenv("CAMSIM_UT_BINARY") != nullptr) && (::setrlimit(RLIMIT_AS, &limit) != 0)) {
                ::_exit(126);  // a limit that is not set would let the test pass for the wrong reason
            }
            char text[96];
            (void)::snprintf(text, sizeof text, "allocator_may_return_null=1:max_allocation_size_mb=%llu",
                             static_cast<unsigned long long>(memoryLimitBytes / (1024 * 1024)));
            (void)::setenv("ASAN_OPTIONS", text, 1);
#else
            if (::setrlimit(RLIMIT_AS, &limit) != 0) {
                ::_exit(126);
            }
#endif
        }
        if (cpu >= 0) {
            cpu_set_t set;
            CPU_ZERO(&set);
            CPU_SET(cpu, &set);
            if (::sched_setaffinity(0, sizeof set, &set) != 0) {
                ::_exit(126);  // an instance that is not pinned is no load measurement
            }
        }
        // the program's own output is not part of the test output
        const int null = ::open("/dev/null", O_WRONLY);
        if (null >= 0) {
            (void)::dup2(null, STDERR_FILENO);
            if (::getenv("CAMSIM_UT_STDOUT") == nullptr) {
                (void)::dup2(null, STDOUT_FILENO);
            }
        }
        (void)::execv(program, &argv[0]);
        ::_exit(127);
    }
}

I32 Sim::wait(U32 timeoutMs) {
    const U64 deadline = monotonicUs() + static_cast<U64>(timeoutMs) * 1000;
    while (this->m_pid > 0) {
        int status = 0;
        const pid_t done = ::waitpid(this->m_pid, &status, WNOHANG);
        if (done == this->m_pid) {
            this->m_pid = -1;
            return WIFEXITED(status) ? WEXITSTATUS(status) : -WTERMSIG(status);
        }
        if (monotonicUs() >= deadline) {
            break;
        }
        (void)::usleep(2000);
    }
    return STILL_RUNNING;
}

void Sim::signal(I32 number) {
    if (this->m_pid > 0) {
        (void)::kill(this->m_pid, number);
    }
}

Client::Client() : streamRecordsSkipped(0), m_fd(-1), m_requestId(1) {}

Client::~Client() {
    this->close();
}

void Client::close() {
    if (this->m_fd >= 0) {
        (void)::close(this->m_fd);
        this->m_fd = -1;
    }
}

bool Client::connect(const std::string& path, U32 timeoutMs) {
    const U64 deadline = monotonicUs() + static_cast<U64>(timeoutMs) * 1000;
    struct sockaddr_un address;
    (void)::memset(&address, 0, sizeof address);
    address.sun_family = AF_UNIX;
    (void)::strncpy(address.sun_path, path.c_str(), sizeof address.sun_path - 1);
    while (monotonicUs() < deadline) {
        this->m_fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
        if (::connect(this->m_fd, reinterpret_cast<struct sockaddr*>(&address), sizeof address) == 0) {
            return true;
        }
        this->close();
        (void)::usleep(5000);
    }
    return false;
}

bool Client::sendRaw(const std::vector<U8>& bytes) {
    size_t sent = 0;
    while (sent < bytes.size()) {
        const ssize_t got = ::send(this->m_fd, &bytes[sent], bytes.size() - sent, MSG_NOSIGNAL);
        if (got <= 0) {
            return false;
        }
        sent += static_cast<size_t>(got);
    }
    return true;
}

bool Client::send(U8 channel, U8 kind, const std::vector<U8>& payload) {
    std::vector<U8> bytes(RECORD_HEADER_BYTES);
    storeLe(&bytes[0], RECORD_MAGIC, 2);
    bytes[2] = channel;
    bytes[3] = kind;
    storeLe(&bytes[4], payload.size(), 4);
    bytes.insert(bytes.end(), payload.begin(), payload.end());
    return this->sendRaw(bytes);
}

namespace {

//! Read exactly `size` bytes. \return bytes read: fewer on time-out or end of stream
size_t readExact(I32 fd, U8* out, size_t size, U64 deadlineUs) {
    size_t have = 0;
    while (have < size) {
        const U64 now = monotonicUs();
        if (now >= deadlineUs) {
            break;
        }
        struct pollfd entry = {fd, POLLIN, 0};
        if (::poll(&entry, 1, static_cast<int>((deadlineUs - now) / 1000 + 1)) <= 0) {
            continue;
        }
        const ssize_t got = ::recv(fd, out + have, size - have, 0);
        if (got <= 0) {
            break;
        }
        have += static_cast<size_t>(got);
    }
    return have;
}

}  // namespace

bool Client::read(Record& record, U32 timeoutMs) {
    // The time-out is for the start of a record. A record that has begun is read to its end (5 s at most):
    // a reader that left in the middle of one would take payload bytes for the next header.
    U8 header[RECORD_HEADER_BYTES];
    if (readExact(this->m_fd, header, 1, monotonicUs() + static_cast<U64>(timeoutMs) * 1000) != 1) {
        return false;
    }
    const U64 deadline = monotonicUs() + 5000000;
    if (readExact(this->m_fd, &header[1], sizeof header - 1, deadline) != sizeof header - 1) {
        return false;
    }
    const U32 length = static_cast<U32>(loadLe(&header[4], 4));
    if ((loadLe(&header[0], 2) != RECORD_MAGIC) || (length > RECORD_MAX_BYTES)) {
        ADD_FAILURE() << "bad record header from the simulator";
        return false;
    }
    record.channel = header[2];
    record.kind = header[3];
    record.payload.resize(length);
    return (length == 0) || (readExact(this->m_fd, &record.payload[0], length, deadline) == length);
}

bool Client::closedByPeer(U32 timeoutMs) {
    const U64 deadline = monotonicUs() + static_cast<U64>(timeoutMs) * 1000;
    U8 scratch[4096];
    while (monotonicUs() < deadline) {
        struct pollfd entry = {this->m_fd, POLLIN, 0};
        if (::poll(&entry, 1, 20) <= 0) {
            continue;
        }
        const ssize_t got = ::recv(this->m_fd, scratch, sizeof scratch, 0);
        if (got <= 0) {
            return true;  // end of stream, or reset
        }
    }
    return false;
}

bool Client::readControl(Record& record, U32 timeoutMs) {
    const U64 deadline = monotonicUs() + static_cast<U64>(timeoutMs) * 1000;
    while (monotonicUs() < deadline) {
        if (!this->read(record, static_cast<U32>((deadline - monotonicUs()) / 1000 + 1))) {
            return false;
        }
        if (record.channel == CHANNEL_CONTROL) {
            return true;
        }
        this->streamRecordsSkipped++;
    }
    return false;
}

namespace {

Ack finalAck(Client& client) {
    Ack ack;
    ack.timeNs = 0;
    Record record;
    // a pending command gives pending acknowledgements first; bounded
    for (U32 i = 0; i < 16; i++) {
        if (!client.readControl(record) || (record.kind != KIND_DATA) || (record.payload.size() < GENCP_HEADER_BYTES)) {
            ADD_FAILURE() << "no acknowledgement";
            ack.bytes.assign(16, 0xFF);
            return ack;
        }
        ack.bytes = record.payload;
        if (ack.command() != ACK_PENDING) {
            break;
        }
    }
    return ack;
}

}  // namespace

Ack Client::readRegister(U64 address, U16 count) {
    EXPECT_TRUE(this->send(CHANNEL_CONTROL, KIND_DATA,
                           CoreHarness::build(COMMAND_READMEM, this->m_requestId++, CoreHarness::readBody(address, count))));
    return finalAck(*this);
}

Ack Client::writeRegister(U64 address, U32 value) {
    std::vector<U8> data(4);
    storeLe(&data[0], value, 4);
    EXPECT_TRUE(this->send(CHANNEL_CONTROL, KIND_DATA,
                           CoreHarness::build(COMMAND_WRITEMEM, this->m_requestId++, CoreHarness::writeBody(address, data))));
    return finalAck(*this);
}

void Client::setUp(U32 pixelFormat, U32 width, U32 height) {
    const U32 transferSize = 1048576;
    EXPECT_EQ(this->writeRegister(Addr::PIXEL_FORMAT, pixelFormat).status(), STATUS_SUCCESS);
    EXPECT_EQ(this->writeRegister(Addr::WIDTH, width).status(), STATUS_SUCCESS);
    EXPECT_EQ(this->writeRegister(Addr::HEIGHT, height).status(), STATUS_SUCCESS);
    const U32 payload = this->readRegister(Addr::PAYLOAD_SIZE).value();
    EXPECT_EQ(this->writeRegister(SIRM_CONTROL_ADDRESS, 0).status(), STATUS_SUCCESS);
    EXPECT_EQ(this->writeRegister(SIRM_TRANSFER_SIZE_ADDRESS, transferSize).status(), STATUS_SUCCESS);
    EXPECT_EQ(this->writeRegister(SIRM_TRANSFER_COUNT_ADDRESS, payload / transferSize).status(), STATUS_SUCCESS);
    EXPECT_EQ(this->writeRegister(SIRM_FINAL1_SIZE_ADDRESS, payload % transferSize).status(), STATUS_SUCCESS);
    EXPECT_EQ(this->writeRegister(SIRM_FINAL2_SIZE_ADDRESS, 0).status(), STATUS_SUCCESS);
    EXPECT_EQ(this->writeRegister(SIRM_CONTROL_ADDRESS, 1).status(), STATUS_SUCCESS);
}

bool Client::frame(Frame& out, U32 timeoutMs) {
    const U64 deadline = monotonicUs() + static_cast<U64>(timeoutMs) * 1000;
    out = Frame();
    Record record;
    // bounded: the largest payload in 1 MiB transfers, leader and trailer
    for (U32 i = 0; i < 128; i++) {
        const U64 now = monotonicUs();
        if ((now >= deadline) || !this->read(record, static_cast<U32>((deadline - now) / 1000 + 1))) {
            return false;
        }
        if (record.channel != CHANNEL_STREAM) {
            ADD_FAILURE() << "control record while reading a frame";
            return false;
        }
        const bool isLeader = (record.payload.size() == LEADER_BYTES) && (loadLe(&record.payload[0], 4) == PREFIX_LEADER);
        const bool isTrailer = (record.payload.size() == TRAILER_BYTES) && (loadLe(&record.payload[0], 4) == PREFIX_TRAILER);
        if (out.leader.empty()) {
            if (!isLeader) {
                ADD_FAILURE() << "frame does not start with a leader";
                return false;
            }
            out.leader = record.payload;
        } else if (isTrailer) {
            out.trailer = record.payload;
            return true;
        } else {
            out.transfers.push_back(static_cast<U32>(record.payload.size()));
            out.payload.insert(out.payload.end(), record.payload.begin(), record.payload.end());
        }
    }
    return false;
}

U32 countLines(const std::string& path, const char* needle) {
    std::ifstream file(path.c_str());
    std::string line;
    U32 count = 0;
    while (std::getline(file, line)) {
        count += (line.find(needle) != std::string::npos) ? 1 : 0;
    }
    return count;
}

bool waitForLine(const std::string& path, const char* needle, U32 timeoutMs) {
    const U64 deadline = monotonicUs() + static_cast<U64>(timeoutMs) * 1000;
    while (monotonicUs() < deadline) {
        if (countLines(path, needle) > 0) {
            return true;
        }
        (void)::usleep(5000);
    }
    return false;
}

std::vector<U8> readFile(const std::string& path) {
    std::ifstream file(path.c_str(), std::ios::binary);
    return std::vector<U8>((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

U64 logValue(const std::string& path, const char* needle, const char* key) {
    std::ifstream file(path.c_str());
    std::string line;
    U64 value = 0;
    const std::string spaced = std::string(" ") + key + " ";
    while (std::getline(file, line)) {
        const size_t at = line.find(spaced);
        if ((line.find(needle) != std::string::npos) && (at != std::string::npos)) {
            value = std::strtoull(line.c_str() + at + spaced.size(), nullptr, 10);
        }
    }
    return value;
}

}  // namespace Test
}  // namespace CamSim
}  // namespace Blackfly
