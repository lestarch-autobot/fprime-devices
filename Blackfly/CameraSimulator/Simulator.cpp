// ======================================================================
// \title  Simulator.cpp
// \brief  The blackfly-camsim process: arguments, socket server, message log
// ======================================================================
#include "Blackfly/CameraSimulator/Simulator.hpp"
#include <Fw/Types/Assert.hpp>
#include <fcntl.h>
#include <poll.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include "Blackfly/CameraSimulator/Mascots.hpp"

namespace Blackfly {
namespace CamSim {

namespace {

const U32 LOG_BYTES = 256;
const U32 MAX_RECORDS_PER_PUMP = 64;  // records written before the loop looks at its inputs again
const U32 MAX_WRITE_TRIES = 16;
const U32 POLL_LISTEN = 0;
const U32 POLL_SIGNAL = 1;
const U32 POLL_CLIENT = 2;
const U32 POLL_COUNT = 3;
const U64 NS_PER_S = 1000000000ull;
const U32 FRAME_LOG_NAME_BYTES = 40;  // "/frame-<block id>.bin" and its end
const U32 FRAME_COPY_BYTES = LEADER_BYTES + IMAGE_BUFFER_BYTES + TRAILER_BYTES;

U64 monotonicNs() {
    struct timespec now;
    const int status = ::clock_gettime(CLOCK_MONOTONIC, &now);
    FW_ASSERT(status == 0, static_cast<FwAssertArgType>(errno));
    return static_cast<U64>(now.tv_sec) * NS_PER_S + static_cast<U64>(now.tv_nsec);
}

void storeHeader(U8* header, RecordChannel channel, RecordKind kind, U32 sizeBytes) {
    header[0] = static_cast<U8>(RECORD_MAGIC & 0xFF);
    header[1] = static_cast<U8>(RECORD_MAGIC >> 8);
    header[2] = channel;
    header[3] = kind;
    for (U32 i = 0; i < 4; i++) {
        header[4 + i] = static_cast<U8>(sizeBytes >> (8 * i));
    }
}

//! Write all bytes to a file descriptor. \return false when a write fails
bool writeAll(I32 fd, const U8* bytes, U64 sizeBytes) {
    U64 done = 0;
    U32 stalls = 0;
    while ((done < sizeBytes) && (stalls < MAX_WRITE_TRIES)) {  // bounded: progress or a counted retry
        const ssize_t wrote = ::write(fd, &bytes[done], sizeBytes - done);
        if (wrote > 0) {
            done += static_cast<U64>(wrote);
            stalls = 0;
        } else if ((wrote < 0) && (errno == EINTR)) {
            stalls++;
        } else {
            return false;
        }
    }
    return done == sizeBytes;
}

//! Read a whole number. \return false for text that is not one number within the range
bool parseNumber(const char* text, U64 minimum, U64 maximum, U64& value) {
    if ((text == nullptr) || (text[0] < '0') || (text[0] > '9')) {
        return false;
    }
    char* end = nullptr;
    errno = 0;
    const unsigned long long parsed = ::strtoull(text, &end, 0);
    if ((errno != 0) || (end == nullptr) || (*end != '\0') || (parsed < minimum) || (parsed > maximum)) {
        return false;
    }
    value = parsed;
    return true;
}

bool parsePixelFormat(const char* text, U32& format) {
    static const struct {
        const char* name;
        U32 code;
    } FORMATS[] = {{"Mono8", PIXEL_MONO8},           {"BayerRG8", PIXEL_BAYER_RG8},     {"BayerRG16", PIXEL_BAYER_RG16},
                   {"BayerRG10p", PIXEL_BAYER_RG10P}, {"BayerRG12p", PIXEL_BAYER_RG12P}, {"RGB8Packed", PIXEL_RGB8_PACKED}};
    for (U32 i = 0; i < FW_NUM_ARRAY_ELEMENTS(FORMATS); i++) {
        if (::strcmp(text, FORMATS[i].name) == 0) {
            format = FORMATS[i].code;
            return true;
        }
    }
    U64 code = 0;
    if (parseNumber(text, 0, 0xFFFFFFFFull, code) && (RegisterModel::payloadBytes(static_cast<U32>(code), 1, 1) != 0)) {
        format = static_cast<U32>(code);
        return true;
    }
    return false;
}

}  // namespace

bool parseArguments(I32 argc, char* const argv[], Options& options, char* message, U32 messageBytes) {
    FW_ASSERT(argv != nullptr);
    FW_ASSERT(message != nullptr);
    (void)::memset(&options, 0, sizeof options);
    options.image.pixelFormat = PIXEL_BAYER_RG8;
    options.image.width = SENSOR_WIDTH_PIXELS;
    options.image.height = SENSOR_HEIGHT_PIXELS;
    bool haveSlot = false;
    bool haveSocket = false;
    message[0] = '\0';
    for (I32 i = 1; i < argc; i++) {
        const char* const name = argv[i];
        const bool flag = (::strcmp(name, "--reverse-x") == 0) || (::strcmp(name, "--reverse-y") == 0) ||
                          (::strcmp(name, "--no-image-hash") == 0);
        const char* const value = (!flag && (i + 1 < argc)) ? argv[i + 1] : nullptr;
        U64 number = 0;
        bool good = flag || (value != nullptr);
        if (!good) {
            // an argument without its value
        } else if (::strcmp(name, "--slot") == 0) {
            good = parseNumber(value, 0, SLOT_COUNT - 1, number);
            options.slot = static_cast<U32>(number);
            haveSlot = good;
        } else if (::strcmp(name, "--socket") == 0) {
            good = (::strlen(value) > 0) && (::strlen(value) < sizeof options.socketPath);
            if (good) {
                (void)::strncpy(options.socketPath, value, sizeof options.socketPath - 1);
                haveSocket = true;
            }
        } else if (::strcmp(name, "--log") == 0) {
            options.logPath = value;
        } else if (::strcmp(name, "--scene-file") == 0) {
            options.scenePath = value;
        } else if (::strcmp(name, "--frame-log") == 0) {
            // Two values: the directory and the count of images kept
            const char* const count = (i + 2 < argc) ? argv[i + 2] : nullptr;
            good = (::strlen(value) > 0) && (::strlen(value) < PATH_BYTES - FRAME_LOG_NAME_BYTES) &&
                   parseNumber(count, 1, FRAME_LOG_COUNT_MAX, number);
            options.frameLogPath = value;
            options.frameLogCount = static_cast<U32>(number);
            i++;
        } else if (::strcmp(name, "--genicam-zip") == 0) {
            options.zipPath = value;
        } else if (::strcmp(name, "--render") == 0) {
            options.renderPath = value;
        } else if (::strcmp(name, "--index") == 0) {
            good = parseNumber(value, 0, 0xFFFFFFFFFFFFFFFFull, options.image.blockId);
        } else if (::strcmp(name, "--timestamp-ns") == 0) {
            good = parseNumber(value, 0, 0xFFFFFFFFFFFFFFFFull, options.image.timestampNs);
        } else if (::strcmp(name, "--pixel-format") == 0) {
            good = parsePixelFormat(value, options.image.pixelFormat);
        } else if (::strcmp(name, "--width") == 0) {
            good = parseNumber(value, 8, SENSOR_WIDTH_PIXELS, number) && (number % 4 == 0);
            options.image.width = static_cast<U32>(number);
        } else if (::strcmp(name, "--height") == 0) {
            good = parseNumber(value, 6, SENSOR_HEIGHT_PIXELS, number) && (number % 2 == 0);
            options.image.height = static_cast<U32>(number);
        } else if (::strcmp(name, "--offset-x") == 0) {
            good = parseNumber(value, 0, SENSOR_WIDTH_PIXELS, number);
            options.image.offsetX = static_cast<U32>(number);
        } else if (::strcmp(name, "--offset-y") == 0) {
            good = parseNumber(value, 0, SENSOR_HEIGHT_PIXELS, number);
            options.image.offsetY = static_cast<U32>(number);
        } else if (::strcmp(name, "--no-image-hash") == 0) {
            options.noImageHash = true;
        } else if (::strcmp(name, "--reverse-x") == 0) {
            options.image.reverseX = true;
        } else if (::strcmp(name, "--reverse-y") == 0) {
            options.image.reverseY = true;
        } else {
            good = false;
        }
        if (!good) {
            (void)::snprintf(message, messageBytes, "bad argument %s", name);
            return false;
        }
        if (!flag) {
            i++;
        }
    }
    if (!haveSlot) {
        (void)::snprintf(message, messageBytes, "--slot N is required, N from 0 to %u", SLOT_COUNT - 1);
        return false;
    }
    if ((options.image.width + options.image.offsetX > SENSOR_WIDTH_PIXELS) ||
        (options.image.height + options.image.offsetY > SENSOR_HEIGHT_PIXELS)) {
        (void)::snprintf(message, messageBytes, "image window outside the sensor");
        return false;
    }
    options.image.slot = options.slot;
    if (!haveSocket) {
        (void)::snprintf(options.socketPath, sizeof options.socketPath, "/tmp/blackfly-camsim-%u.sock", options.slot);
    }
    return true;
}

ExitStatus renderToFile(const Options& options, U8* image) {
    FW_ASSERT(image != nullptr);
    FW_ASSERT(options.renderPath != nullptr);
    ImageRenderer renderer;
    renderer.init(options.slot, image);
    const U32 payload = renderer.render(options.image);
    const I32 fd = ::open(options.renderPath, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0) {
        return EXIT_STARTUP;
    }
    const bool wrote = writeAll(fd, image, payload);
    const bool closed = (::close(fd) == 0);
    return (wrote && closed) ? EXIT_OK : EXIT_STARTUP;
}

Simulator::Simulator()
    : m_image(nullptr), m_file(nullptr), m_logFd(-1), m_listenFd(-1), m_clientFd(-1), m_signalFd(-1), m_logFailed(false), m_recordsRejected(0),
      m_closeRequested(false), m_moreOutput(false), m_bound(false), m_startNs(0), m_inBytes(0), m_inSkipped(0), m_ackHead(0), m_ackCount(0),
      m_outHead(nullptr), m_outHeadBytes(0), m_outBody(nullptr), m_outBodyBytes(0), m_outDone(0), m_outIsStream(false),
      m_outActive(false), m_frameCopy(nullptr), m_frameCopyBytes(0), m_frameLogHead(0), m_frameLogKept(0) {
    (void)::memset(this->m_frameLogIds, 0, sizeof this->m_frameLogIds);
    (void)::memset(&this->m_options, 0, sizeof this->m_options);
    (void)::memset(this->m_in, 0, sizeof this->m_in);
    (void)::memset(this->m_acks, 0, sizeof this->m_acks);
    (void)::memset(this->m_streamHeader, 0, sizeof this->m_streamHeader);
}

Simulator::~Simulator() {
    if (this->m_clientFd >= 0) {
        (void)::close(this->m_clientFd);
    }
    if (this->m_listenFd >= 0) {
        (void)::close(this->m_listenFd);
    }
    if (this->m_bound) {
        (void)::unlink(this->m_options.socketPath);
    }
    if (this->m_signalFd >= 0) {
        (void)::close(this->m_signalFd);
    }
    if (this->m_logFd > STDOUT_FILENO) {
        (void)::close(this->m_logFd);
    }
    ::free(this->m_file);
    ::free(this->m_image);
    ::free(this->m_frameCopy);
}

void Simulator::sceneName(char* name, U32 sizeBytes) {
    FW_ASSERT((name != nullptr) && (sizeBytes > 0));
    name[0] = '\0';
    if (this->m_options.scenePath == nullptr) {
        return;
    }
    // One bounded read: a file that cannot be read gives the default scene
    const I32 fd = ::open(this->m_options.scenePath, O_RDONLY | O_CLOEXEC | O_NONBLOCK);
    if (fd >= 0) {
        const ssize_t got = ::read(fd, name, sizeBytes - 1);
        name[(got > 0) ? got : 0] = '\0';
        (void)::close(fd);
    }
}

void Simulator::streamBytes(U64 blockId, StreamPart part, const U8* bytes, U32 sizeBytes) {
    if (this->m_frameCopy == nullptr) {
        return;
    }
    if (part == PART_LEADER) {
        this->m_frameCopyBytes = 0;
    }
    const U32 kept = FW_MIN(sizeBytes, FRAME_COPY_BYTES - this->m_frameCopyBytes);
    (void)::memcpy(&this->m_frameCopy[this->m_frameCopyBytes], bytes, kept);
    this->m_frameCopyBytes += kept;
    if (part != PART_TRAILER) {
        return;
    }
    // The image is whole: one file per block ID, the oldest replaced when the count is reached
    char path[PATH_BYTES];
    const U32 count = this->m_options.frameLogCount;
    if (this->m_frameLogKept >= count) {
        (void)::snprintf(path, sizeof path, "%s/frame-%llu.bin", this->m_options.frameLogPath,
                         static_cast<unsigned long long>(this->m_frameLogIds[this->m_frameLogHead]));
        (void)::unlink(path);
        this->m_frameLogHead = (this->m_frameLogHead + 1) % count;
        this->m_frameLogKept--;
    }
    (void)::snprintf(path, sizeof path, "%s/frame-%llu.bin", this->m_options.frameLogPath, static_cast<unsigned long long>(blockId));
    const I32 fd = ::open(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    const bool wrote = (fd >= 0) && writeAll(fd, this->m_frameCopy, this->m_frameCopyBytes);
    const bool closed = (fd >= 0) && (::close(fd) == 0);
    if (!(wrote && closed)) {
        this->logLine("FAULT frame log write failed");
    }
    this->m_frameLogIds[(this->m_frameLogHead + this->m_frameLogKept) % count] = blockId;
    this->m_frameLogKept++;
}

U64 Simulator::nowNs() const {
    return monotonicNs() - this->m_startNs;
}

void Simulator::logLine(const char* text) {
    FW_ASSERT(text != nullptr);
    char line[LOG_BYTES];
    const int length = ::snprintf(line, sizeof line, "%llu %s\n", static_cast<unsigned long long>(this->nowNs() / 1000), text);
    FW_ASSERT(length > 0, static_cast<FwAssertArgType>(length));
    const U32 bytes = FW_MIN(static_cast<U32>(length), static_cast<U32>(sizeof line - 1));
    line[bytes - 1] = '\n';
    if (!writeAll(this->m_logFd, reinterpret_cast<const U8*>(line), bytes)) {
        this->m_logFailed = true;
    }
}

ExitStatus Simulator::start(const Options& options) {
    char line[LOG_BYTES];
    this->m_options = options;
    this->m_startNs = monotonicNs();
    // Log first, so that every later fault is on record
    this->m_logFd = STDOUT_FILENO;
    if (options.logPath != nullptr) {
        this->m_logFd = ::open(options.logPath, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
        if (this->m_logFd < 0) {
            (void)::fprintf(stderr, "blackfly-camsim: cannot open log %s\n", options.logPath);
            return EXIT_LOG;
        }
    }
    struct timespec wall;
    const int clockStatus = ::clock_gettime(CLOCK_REALTIME, &wall);
    FW_ASSERT(clockStatus == 0, static_cast<FwAssertArgType>(errno));
    (void)::snprintf(line, sizeof line, "START slot %u socket %s zip %s wall %lld.%09ld", options.slot, options.socketPath,
                     (options.zipPath != nullptr) ? options.zipPath : "-", static_cast<long long>(wall.tv_sec), wall.tv_nsec);
    this->logLine(line);
    if (this->m_logFailed) {
        return EXIT_LOG;
    }
    // All memory now
    this->m_image = static_cast<U8*>(::malloc(IMAGE_BUFFER_BYTES));
    if (this->m_image == nullptr) {
        this->logLine("FAULT no memory for the image buffer");
        return EXIT_STARTUP;
    }
    if (options.frameLogPath != nullptr) {
        this->m_frameCopy = static_cast<U8*>(::malloc(FRAME_COPY_BYTES));
        if (this->m_frameCopy == nullptr) {
            this->logLine("FAULT no memory for the frame log");
            return EXIT_STARTUP;
        }
    }
    this->m_core.init(options.slot, this->m_image, this);
    this->m_core.setImageHash(not options.noImageHash);
    if (options.zipPath != nullptr) {
        const I32 fd = ::open(options.zipPath, O_RDONLY | O_CLOEXEC);
        struct stat info;
        const bool sized = (fd >= 0) && (::fstat(fd, &info) == 0) && (info.st_size > 0) && (info.st_size <= static_cast<off_t>(MAX_FILE_BYTES));
        bool loaded = false;
        if (sized) {
            this->m_file = static_cast<U8*>(::malloc(static_cast<size_t>(info.st_size)));
            loaded = (this->m_file != nullptr) && (::read(fd, this->m_file, static_cast<size_t>(info.st_size)) == info.st_size);
        }
        if (fd >= 0) {
            (void)::close(fd);
        }
        if (!loaded) {
            this->logLine("FAULT cannot read the device description file");
            return EXIT_STARTUP;
        }
        this->m_core.registers().setFile(this->m_file, static_cast<U32>(info.st_size));
    }
    // SIGTERM and SIGINT arrive through a descriptor
    sigset_t mask;
    (void)::sigemptyset(&mask);
    (void)::sigaddset(&mask, SIGTERM);
    (void)::sigaddset(&mask, SIGINT);
    if (::sigprocmask(SIG_BLOCK, &mask, nullptr) != 0) {
        return EXIT_STARTUP;
    }
    this->m_signalFd = ::signalfd(-1, &mask, SFD_CLOEXEC | SFD_NONBLOCK);
    if (this->m_signalFd < 0) {
        return EXIT_STARTUP;
    }
    // Socket
    struct sockaddr_un address;
    (void)::memset(&address, 0, sizeof address);
    address.sun_family = AF_UNIX;
    if (::strlen(options.socketPath) >= sizeof address.sun_path) {
        this->logLine("FAULT socket path too long");
        return EXIT_STARTUP;
    }
    (void)::strncpy(address.sun_path, options.socketPath, sizeof address.sun_path - 1);
    this->m_listenFd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (this->m_listenFd < 0) {
        this->logLine("FAULT no socket");
        return EXIT_STARTUP;
    }
    struct stat existing;
    if (::lstat(options.socketPath, &existing) == 0) {
        // Something is at the path: a live instance answers a connect, a left-over file does not
        const I32 probe = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
        const bool alive = (probe >= 0) && (::connect(probe, reinterpret_cast<const struct sockaddr*>(&address), sizeof address) == 0);
        if (probe >= 0) {
            (void)::close(probe);
        }
        if (alive || !S_ISSOCK(existing.st_mode)) {
            this->logLine("FAULT socket path in use");
            return EXIT_STARTUP;
        }
        if (::unlink(options.socketPath) != 0) {
            this->logLine("FAULT cannot remove the old socket");
            return EXIT_STARTUP;
        }
    }
    if (::bind(this->m_listenFd, reinterpret_cast<const struct sockaddr*>(&address), sizeof address) != 0) {
        this->logLine("FAULT cannot bind the socket path");
        return EXIT_STARTUP;
    }
    this->m_bound = true;
    if (::listen(this->m_listenFd, 4) != 0) {
        this->logLine("FAULT cannot listen");
        return EXIT_STARTUP;
    }
    this->logLine("LISTENING");
    return this->m_logFailed ? EXIT_LOG : EXIT_OK;
}

void Simulator::queueControl(RecordKind kind, const U8* bytes, U32 sizeBytes) {
    FW_ASSERT(sizeBytes <= MAX_COMMAND_BYTES, static_cast<FwAssertArgType>(sizeBytes));
    FW_ASSERT(this->m_ackCount < ACK_QUEUE_DEPTH, static_cast<FwAssertArgType>(this->m_ackCount));
    OutRecord& record = this->m_acks[(this->m_ackHead + this->m_ackCount) % ACK_QUEUE_DEPTH];
    storeHeader(record.bytes, CHANNEL_CONTROL, kind, sizeBytes);
    (void)::memcpy(&record.bytes[RECORD_HEADER_BYTES], bytes, sizeBytes);
    record.sizeBytes = RECORD_HEADER_BYTES + sizeBytes;
    this->m_ackCount++;
}

void Simulator::sendAck(const U8* bytes, U32 sizeBytes) {
    if (this->m_clientFd < 0) {
        return;  // a timed acknowledgement after the client left
    }
    if (this->m_ackCount >= ACK_QUEUE_DEPTH) {
        // Four acknowledgements already wait for a client that does not read
        this->logLine("CLIENT BACKLOG");
        this->m_closeRequested = true;
        return;
    }
    this->queueControl(KIND_DATA, bytes, sizeBytes);
    this->pump();
}

void Simulator::acceptClient() {
    char line[LOG_BYTES];
    const I32 fd = ::accept4(this->m_listenFd, nullptr, nullptr, SOCK_CLOEXEC | SOCK_NONBLOCK);
    if (fd < 0) {
        return;
    }
    if (this->m_clientFd >= 0) {
        (void)::close(fd);
        this->logLine("CLIENT REFUSED");
        return;
    }
    int wanted = static_cast<int>(SEND_BUFFER_BYTES);
    (void)::setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &wanted, sizeof wanted);  // the log line shows what the system gave
    int given = 0;
    socklen_t length = sizeof given;
    (void)::getsockopt(fd, SOL_SOCKET, SO_SNDBUF, &given, &length);
    this->m_clientFd = fd;
    this->m_inBytes = 0;
    this->m_inSkipped = 0;
    this->m_ackHead = 0;
    this->m_ackCount = 0;
    this->m_outActive = false;
    this->m_closeRequested = false;
    this->m_core.powerUp(this->nowNs());
    (void)::snprintf(line, sizeof line, "CLIENT CONNECTED sndbuf %d", given);
    this->logLine(line);
    (void)::snprintf(line, sizeof line, "CameraSimulator slot %u serial 999000%02u", this->m_options.slot, this->m_options.slot);
    this->queueControl(KIND_HELLO, reinterpret_cast<const U8*>(line), static_cast<U32>(::strlen(line)));
    this->pump();
}

void Simulator::closeClient(const char* why) {
    if (this->m_clientFd < 0) {
        return;
    }
    (void)::close(this->m_clientFd);
    this->m_clientFd = -1;
    this->m_outActive = false;
    this->m_ackCount = 0;
    this->m_closeRequested = false;
    // Unplugged: the camera loses its settings and stops
    this->m_core.powerUp(this->nowNs());
    this->logLine(why);
}

void Simulator::handleRecord() {
    const U8 channel = this->m_in[2];
    const U8 kind = this->m_in[3];
    const U32 length = static_cast<U32>(this->m_in[4]) | (static_cast<U32>(this->m_in[5]) << 8) |
                       (static_cast<U32>(this->m_in[6]) << 16) | (static_cast<U32>(this->m_in[7]) << 24);
    if ((channel == CHANNEL_CONTROL) && (kind == KIND_DATA)) {
        // An over-long command reaches the core with its true length and gets no answer
        this->m_core.handleCommand(&this->m_in[RECORD_HEADER_BYTES], length, this->nowNs());
    } else {
        FW_ASSERT((channel == CHANNEL_STREAM) && (kind == KIND_RESET), channel, kind);
        this->m_core.streamReset(this->nowNs());
    }
}

void Simulator::readClient() {
    char line[LOG_BYTES];
    for (U32 pass = 0; (pass < MAX_RECORDS_PER_PUMP) && (this->m_clientFd >= 0); pass++) {
        // Header first, then the payload; payload bytes beyond the buffer are read and dropped
        const bool inHeader = this->m_inBytes < RECORD_HEADER_BYTES;
        U32 length = 0;
        U32 want = RECORD_HEADER_BYTES - this->m_inBytes;
        bool skipping = false;
        if (!inHeader) {
            length = static_cast<U32>(this->m_in[4]) | (static_cast<U32>(this->m_in[5]) << 8) |
                     (static_cast<U32>(this->m_in[6]) << 16) | (static_cast<U32>(this->m_in[7]) << 24);
            const U32 kept = this->m_inBytes - RECORD_HEADER_BYTES;
            const U32 got = kept + this->m_inSkipped;
            skipping = (this->m_inBytes == sizeof this->m_in);
            want = skipping ? FW_MIN(length - got, static_cast<U32>(sizeof this->m_in - RECORD_HEADER_BYTES))
                            : FW_MIN(length - got, static_cast<U32>(sizeof this->m_in) - this->m_inBytes);
        }
        if (want > 0) {
            // While skipping, the bytes go to a scratch buffer and are dropped
            U8* const to = &this->m_in[this->m_inBytes];
            U8 scratch[256];
            const ssize_t got = skipping ? ::recv(this->m_clientFd, scratch, FW_MIN(want, static_cast<U32>(sizeof scratch)), 0)
                                         : ::recv(this->m_clientFd, to, want, 0);
            if (got == 0) {
                if (this->m_inBytes > 0) {
                    this->logLine("MSG control DATA 0 0x0000 0 0x00000000 0 REJECTED 0x0000 0 cut-short");
                    this->m_recordsRejected++;
                }
                this->closeClient("CLIENT DISCONNECTED");
                return;
            }
            if (got < 0) {
                if ((errno == EAGAIN) || (errno == EWOULDBLOCK) || (errno == EINTR)) {
                    return;
                }
                this->closeClient("CLIENT DISCONNECTED");
                return;
            }
            if (skipping) {
                this->m_inSkipped += static_cast<U32>(got);
            } else {
                this->m_inBytes += static_cast<U32>(got);
            }
        }
        if (this->m_inBytes < RECORD_HEADER_BYTES) {
            continue;
        }
        if (inHeader) {
            // A complete header: check it before any payload is read
            length = static_cast<U32>(this->m_in[4]) | (static_cast<U32>(this->m_in[5]) << 8) |
                     (static_cast<U32>(this->m_in[6]) << 16) | (static_cast<U32>(this->m_in[7]) << 24);
            const U32 magic = static_cast<U32>(this->m_in[0]) | (static_cast<U32>(this->m_in[1]) << 8);
            const bool command = (this->m_in[2] == CHANNEL_CONTROL) && (this->m_in[3] == KIND_DATA);
            const bool reset = (this->m_in[2] == CHANNEL_STREAM) && (this->m_in[3] == KIND_RESET) && (length == 0);
            if ((magic != RECORD_MAGIC) || (length > RECORD_MAX_BYTES) || (!command && !reset)) {
                (void)::snprintf(line, sizeof line, "MSG %u %u %u 0x0000 0 0x00000000 0 REJECTED 0x0000 0 bad-header", this->m_in[2],
                                 this->m_in[3], length);
                this->logLine(line);
                this->m_recordsRejected++;
                this->closeClient("CLIENT DISCONNECTED");
                return;
            }
        }
        if ((this->m_inBytes - RECORD_HEADER_BYTES) + this->m_inSkipped == length) {
            this->handleRecord();
            this->m_inBytes = 0;
            this->m_inSkipped = 0;
            if (this->m_closeRequested) {
                this->closeClient("CLIENT DISCONNECTED");
                return;
            }
        }
    }
}

void Simulator::pump() {
    this->m_moreOutput = false;
    for (U32 records = 0; (records < MAX_RECORDS_PER_PUMP) && (this->m_clientFd >= 0); records++) {
        if (!this->m_outActive) {
            // Record boundary: acknowledgements go before stream records
            if (this->m_ackCount > 0) {
                const OutRecord& record = this->m_acks[this->m_ackHead];
                this->m_outHead = record.bytes;
                this->m_outHeadBytes = record.sizeBytes;
                this->m_outBody = nullptr;
                this->m_outBodyBytes = 0;
                this->m_outIsStream = false;
            } else {
                const U8* bytes = nullptr;
                U32 sizeBytes = 0;
                if (!this->m_core.streamRecord(bytes, sizeBytes, this->nowNs())) {
                    return;
                }
                storeHeader(this->m_streamHeader, CHANNEL_STREAM, KIND_DATA, sizeBytes);
                this->m_outHead = this->m_streamHeader;
                this->m_outHeadBytes = RECORD_HEADER_BYTES;
                this->m_outBody = bytes;
                this->m_outBodyBytes = sizeBytes;
                this->m_outIsStream = true;
            }
            this->m_outDone = 0;
            this->m_outActive = true;
        }
        const U32 total = this->m_outHeadBytes + this->m_outBodyBytes;
        while (this->m_outDone < total) {  // bounded: each pass sends bytes or returns
            const bool inHead = this->m_outDone < this->m_outHeadBytes;
            const U8* const from = inHead ? &this->m_outHead[this->m_outDone] : &this->m_outBody[this->m_outDone - this->m_outHeadBytes];
            const U32 left = inHead ? (this->m_outHeadBytes - this->m_outDone) : (total - this->m_outDone);
            const ssize_t sent = ::send(this->m_clientFd, from, left, MSG_NOSIGNAL | MSG_DONTWAIT);
            if (sent > 0) {
                this->m_outDone += static_cast<U32>(sent);
            } else if ((sent < 0) && ((errno == EAGAIN) || (errno == EWOULDBLOCK) || (errno == EINTR))) {
                return;  // the socket is full: poll() tells when to go on
            } else {
                this->m_closeRequested = true;  // EPIPE, reset: the client is gone
                return;
            }
        }
        this->m_outActive = false;
        if (this->m_outIsStream) {
            this->m_core.streamRecordSent();
        } else {
            this->m_ackHead = (this->m_ackHead + 1) % ACK_QUEUE_DEPTH;
            this->m_ackCount--;
        }
    }
    // The pass ended at its record limit: the loop comes back without waiting
    this->m_moreOutput = (this->m_clientFd >= 0);
}

void Simulator::logExit() {
    char line[LOG_BYTES];
    // Resident memory, from the system's account of this process
    U32 residentKb = 0;
    char status[2048];
    const I32 fd = ::open("/proc/self/status", O_RDONLY | O_CLOEXEC);
    if (fd >= 0) {
        const ssize_t got = ::read(fd, status, sizeof status - 1);
        (void)::close(fd);
        if (got > 0) {
            status[got] = '\0';
            const char* const found = ::strstr(status, "VmRSS:");
            if (found != nullptr) {
                residentKb = static_cast<U32>(::strtoul(found + 6, nullptr, 10));
            }
        }
    }
    struct timespec cpu;
    const int clockStatus = ::clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &cpu);
    FW_ASSERT(clockStatus == 0, static_cast<FwAssertArgType>(errno));
    const U64 cpuUs = (static_cast<U64>(cpu.tv_sec) * NS_PER_S + static_cast<U64>(cpu.tv_nsec)) / 1000;
    const U32 frames = this->m_core.framesSent();
    (void)::snprintf(line, sizeof line, "EXIT accepted %u unmodelled %u rejected %u frames %u dropped %u late %u rss_kb %u cpu_us %llu cpu_us_per_frame %llu",
                     this->m_core.verdictCount(VERDICT_ACCEPTED), this->m_core.verdictCount(VERDICT_UNMODELLED),
                     this->m_core.verdictCount(VERDICT_REJECTED) + this->m_recordsRejected, frames, this->m_core.framesDropped(), this->m_core.framesLate(),
                     residentKb, static_cast<unsigned long long>(cpuUs), static_cast<unsigned long long>((frames > 0) ? (cpuUs / frames) : 0));
    this->logLine(line);
}

ExitStatus Simulator::run() {
    bool terminate = false;
    bool failed = false;
    while (!terminate && !this->m_logFailed) {  // ends on SIGTERM or a log fault
        struct pollfd fds[POLL_COUNT];
        fds[POLL_LISTEN].fd = this->m_listenFd;
        fds[POLL_LISTEN].events = POLLIN;
        fds[POLL_SIGNAL].fd = this->m_signalFd;
        fds[POLL_SIGNAL].events = POLLIN;
        fds[POLL_CLIENT].fd = this->m_clientFd;  // -1 is skipped by poll()
        fds[POLL_CLIENT].events = static_cast<short>(POLLIN | (this->m_outActive ? POLLOUT : 0));
        for (U32 i = 0; i < POLL_COUNT; i++) {
            fds[i].revents = 0;
        }
        const U64 deadline = this->m_core.nextDeadlineNs();
        struct timespec wait;
        struct timespec* timeout = nullptr;
        if (this->m_moreOutput) {
            wait.tv_sec = 0;
            wait.tv_nsec = 0;
            timeout = &wait;
        } else if (deadline != NO_DEADLINE) {
            const U64 now = this->nowNs();
            const U64 left = (deadline > now) ? (deadline - now) : 0;
            wait.tv_sec = static_cast<time_t>(left / NS_PER_S);
            wait.tv_nsec = static_cast<long>(left % NS_PER_S);
            timeout = &wait;
        }
        const int ready = ::ppoll(fds, POLL_COUNT, timeout, nullptr);
        if ((ready < 0) && (errno != EINTR)) {
            this->logLine("FAULT poll failed");
            failed = true;
            break;
        }
        if ((fds[POLL_SIGNAL].revents & POLLIN) != 0) {
            terminate = true;
            continue;
        }
        // The client first: one that left and connects again at once is not refused as a second client
        if ((this->m_clientFd >= 0) && ((fds[POLL_CLIENT].revents & (POLLIN | POLLHUP | POLLERR)) != 0)) {
            this->readClient();
            if (this->m_closeRequested) {
                this->closeClient("CLIENT DISCONNECTED");
            }
        }
        if ((fds[POLL_LISTEN].revents & POLLIN) != 0) {
            this->acceptClient();
        }
        this->m_core.service(this->nowNs());
        this->pump();
        if (this->m_closeRequested) {
            this->closeClient("CLIENT DISCONNECTED");
        }
    }
    this->logExit();
    if (this->m_logFailed) {
        return EXIT_LOG;
    }
    return failed ? EXIT_FAULT : EXIT_OK;
}

}  // namespace CamSim
}  // namespace Blackfly
