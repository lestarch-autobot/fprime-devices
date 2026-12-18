// ======================================================================
// \title  SocketTransport.cpp
// \brief  CameraTransport over a Unix stream socket: one record per USB transfer
// ======================================================================
#include "Blackfly/CameraManager/SocketTransport.hpp"

#include <poll.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>

#include "Fw/Types/Assert.hpp"

namespace Blackfly {

// C++14: a constant used by reference needs a definition
constexpr U16 SocketTransport::MAGIC;
constexpr U32 SocketTransport::HEADER_SIZE;
constexpr U32 SocketTransport::MAX_PAYLOAD;
constexpr U32 SocketTransport::INFO_SIZE;

namespace {

static constexpr U32 DISCARD_CHUNK = 4096;                      //!< bytes thrown away per read
static constexpr U32 SEND_WAIT_MS = Cfg::CONTROL_WRITE_MAX_MS;  //!< longest wait for the socket to take a record
static constexpr U32 IDLE_NAP_US = 200;   //!< pause between polls, so the other thread gets the lock
static constexpr U32 PASSES_PER_MS = 64;  //!< bound on the passes of one wait

//! Monotonic time in microseconds
U64 nowUs() {
    struct timespec ts = {0, 0};
    (void)clock_gettime(CLOCK_MONOTONIC, &ts);
    return (static_cast<U64>(ts.tv_sec) * 1000000u) + (static_cast<U64>(ts.tv_nsec) / 1000u);
}

void napUs(U32 microseconds) {
    struct timespec ts = {0, static_cast<long>(microseconds) * 1000};
    (void)nanosleep(&ts, nullptr);
}

}  // namespace

SocketTransport::SocketTransport()
    : m_fd(-1),
      m_disconnected(false),
      m_broken(false),
      m_helloSeen(false),
      m_stopping(false),
      m_streamAborted(false),
      m_headerLength(0),
      m_target(Target::NONE),
      m_payloadSize(0),
      m_payloadRead(0),
      m_controlHeldSize(0),
      m_controlHeld(false),
      m_streamHold(nullptr),
      m_streamHoldSize(0),
      m_streamHeldSize(0),
      m_streamHeld(false) {
    (void)std::memset(this->m_path, 0, sizeof this->m_path);
    (void)std::memset(this->m_info, 0, sizeof this->m_info);
    (void)std::memset(this->m_header, 0, sizeof this->m_header);
    (void)std::memset(this->m_controlHold, 0, sizeof this->m_controlHold);
}

SocketTransport::~SocketTransport() {
    this->close();
}

void SocketTransport::setup(const char* path, U8* streamHold, U32 streamHoldSize) {
    FW_ASSERT(path != nullptr);
    FW_ASSERT(streamHold != nullptr);
    FW_ASSERT(streamHoldSize >= MAX_PAYLOAD, static_cast<FwAssertArgType>(streamHoldSize));
    FW_ASSERT(std::strlen(path) < sizeof this->m_path);
    (void)std::strncpy(this->m_path, path, sizeof this->m_path - 1);
    this->m_streamHold = streamHold;
    this->m_streamHoldSize = streamHoldSize;
}

TransportStatus SocketTransport::open() {
    FW_ASSERT(this->m_streamHold != nullptr);
    this->close();
    const int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) {
        return TransportStatus::ERROR;
    }
    struct sockaddr_un address;
    (void)std::memset(&address, 0, sizeof address);
    address.sun_family = AF_UNIX;
    (void)std::strncpy(address.sun_path, this->m_path, sizeof address.sun_path - 1);
    // One time limit for the connect and the HELLO record together
    const U64 start = nowUs();
    // The connect is limited in time: a far end that listens and does not accept must not hold the thread
    struct timeval limit = {static_cast<time_t>(Cfg::SOCKET_HELLO_WAIT_MS / 1000u),
                            static_cast<suseconds_t>((Cfg::SOCKET_HELLO_WAIT_MS % 1000u) * 1000u)};
    if (::setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &limit, sizeof limit) != 0) {
        (void)::close(fd);
        return TransportStatus::ERROR;
    }
    if (::connect(fd, reinterpret_cast<const struct sockaddr*>(&address), sizeof address) != 0) {
        (void)::close(fd);
        return TransportStatus::ERROR;
    }
    this->m_readLock.lock();
    this->m_fd = fd;
    this->m_disconnected = false;
    this->m_broken = false;
    this->m_helloSeen = false;
    this->m_stopping = false;
    this->m_streamAborted = false;
    this->m_headerLength = 0;
    this->m_target = Target::NONE;
    this->m_controlHeld = false;
    this->m_streamHeld = false;
    this->m_info[0] = '\0';
    // The far end names itself first: wait for its HELLO record
    TransportStatus status = TransportStatus::TIMEOUT;
    for (U32 pass = 0; pass < (Cfg::SOCKET_HELLO_WAIT_MS * PASSES_PER_MS); pass++) {
        if (this->m_helloSeen) {
            status = TransportStatus::OK;
            break;
        }
        if ((nowUs() - start) >= (static_cast<U64>(Cfg::SOCKET_HELLO_WAIT_MS) * 1000u)) {
            break;
        }
        const Pump pumped = this->pump(Cfg::SOCKET_LOCK_POLL_MS);
        if ((pumped == Pump::FAILED) || (pumped == Pump::BLOCKED)) {
            // A record before the HELLO record is an error
            status = (pumped == Pump::FAILED) ? this->failure() : TransportStatus::ERROR;
            break;
        }
    }
    this->m_readLock.unLock();
    if (status != TransportStatus::OK) {
        this->close();
    }
    return status;
}

void SocketTransport::close() {
    this->m_writeLock.lock();
    this->m_readLock.lock();
    if (this->m_fd >= 0) {
        (void)::close(this->m_fd);
        this->m_fd = -1;
    }
    this->m_readLock.unLock();
    this->m_writeLock.unLock();
}

bool SocketTransport::isOpen() const {
    return this->m_fd >= 0;
}

const char* SocketTransport::info() const {
    return this->m_info;
}

TransportStatus SocketTransport::failure() const {
    return this->m_disconnected ? TransportStatus::DISCONNECTED : TransportStatus::ERROR;
}

SocketTransport::Pump SocketTransport::beginRecord() {
    const U16 magic =
        static_cast<U16>(static_cast<U16>(this->m_header[0]) | (static_cast<U16>(this->m_header[1]) << 8));
    const U8 channel = this->m_header[2];
    const U8 kind = this->m_header[3];
    const U32 size = static_cast<U32>(this->m_header[4]) | (static_cast<U32>(this->m_header[5]) << 8) |
                     (static_cast<U32>(this->m_header[6]) << 16) | (static_cast<U32>(this->m_header[7]) << 24);
    if ((magic != MAGIC) || (channel > STREAM) || (kind > HELLO) || (size > MAX_PAYLOAD)) {
        this->m_broken = true;
        return Pump::FAILED;
    }
    Target target = Target::DISCARD;
    if (kind == HELLO) {
        target = Target::HELLO_TEXT;
    } else if ((kind == DATA) && (channel == CONTROL)) {
        target = Target::CONTROL_HOLD;
    } else if ((kind == DATA) && (channel == STREAM) && (not this->m_stopping)) {
        target = Target::STREAM_HOLD;
    } else {
        // Event records, RESET records and stream records during a stop are not kept
    }
    const bool tooLong = ((target == Target::CONTROL_HOLD) && (size > sizeof this->m_controlHold)) ||
                         ((target == Target::HELLO_TEXT) && (size >= sizeof this->m_info)) ||
                         ((target == Target::STREAM_HOLD) && (size > this->m_streamHoldSize));
    if (tooLong || ((not this->m_helloSeen) && (target != Target::HELLO_TEXT))) {
        this->m_broken = true;
        return Pump::FAILED;
    }
    this->m_target = target;
    this->m_payloadSize = size;
    this->m_payloadRead = 0;
    return Pump::PROGRESS;
}

void SocketTransport::endRecord() {
    switch (this->m_target) {
        case Target::CONTROL_HOLD:
            this->m_controlHeldSize = this->m_payloadSize;
            this->m_controlHeld = true;
            break;
        case Target::STREAM_HOLD:
            // A stop that began while the record was read drops it
            this->m_streamHeldSize = this->m_payloadSize;
            this->m_streamHeld = not this->m_stopping;
            break;
        case Target::HELLO_TEXT:
            this->m_info[this->m_payloadSize] = '\0';
            this->m_helloSeen = true;
            break;
        default:
            break;
    }
    this->m_target = Target::NONE;
    this->m_headerLength = 0;
}

SocketTransport::Pump SocketTransport::pump(U32 pollMs) {
    if (this->m_fd < 0) {
        this->m_broken = true;
    }
    if (this->m_broken || this->m_disconnected) {
        return Pump::FAILED;
    }
    // A record whose holding area is still full cannot be read: its reader must take the held one first
    if (((this->m_target == Target::CONTROL_HOLD) && this->m_controlHeld) ||
        ((this->m_target == Target::STREAM_HOLD) && this->m_streamHeld)) {
        return Pump::BLOCKED;
    }
    U8 scratch[DISCARD_CHUNK];
    U8* destination = nullptr;
    U32 wanted = 0;
    switch (this->m_target) {
        case Target::NONE:
            destination = &this->m_header[this->m_headerLength];
            wanted = HEADER_SIZE - this->m_headerLength;
            break;
        case Target::CONTROL_HOLD:
            destination = &this->m_controlHold[this->m_payloadRead];
            wanted = this->m_payloadSize - this->m_payloadRead;
            break;
        case Target::STREAM_HOLD:
            destination = &this->m_streamHold[this->m_payloadRead];
            wanted = this->m_payloadSize - this->m_payloadRead;
            break;
        case Target::HELLO_TEXT:
            destination = reinterpret_cast<U8*>(&this->m_info[this->m_payloadRead]);
            wanted = this->m_payloadSize - this->m_payloadRead;
            break;
        default:
            destination = scratch;
            wanted = FW_MIN(this->m_payloadSize - this->m_payloadRead, DISCARD_CHUNK);
            break;
    }
    if (wanted > 0) {
        struct pollfd pfd = {this->m_fd, POLLIN, 0};
        const int ready = ::poll(&pfd, 1, static_cast<int>(pollMs));
        if (ready == 0) {
            return Pump::IDLE;
        }
        if (ready < 0) {
            if (errno == EINTR) {
                return Pump::IDLE;
            }
            this->m_broken = true;
            return Pump::FAILED;
        }
        const ssize_t got = ::recv(this->m_fd, destination, wanted, 0);
        if (got == 0) {
            this->m_disconnected = true;
            return Pump::FAILED;
        }
        if (got < 0) {
            if ((errno == EINTR) || (errno == EAGAIN)) {
                return Pump::IDLE;
            }
            if ((errno == ECONNRESET) || (errno == EPIPE)) {
                this->m_disconnected = true;
            } else {
                this->m_broken = true;
            }
            return Pump::FAILED;
        }
        if (this->m_target == Target::NONE) {
            this->m_headerLength += static_cast<U32>(got);
        } else {
            this->m_payloadRead += static_cast<U32>(got);
        }
    }
    if (this->m_target == Target::NONE) {
        if (this->m_headerLength == HEADER_SIZE) {
            const Pump begun = this->beginRecord();
            if (begun != Pump::PROGRESS) {
                return begun;
            }
        }
    }
    if ((this->m_target != Target::NONE) && (this->m_payloadRead == this->m_payloadSize)) {
        const bool held = ((this->m_target == Target::CONTROL_HOLD) && this->m_controlHeld) ||
                          ((this->m_target == Target::STREAM_HOLD) && this->m_streamHeld);
        if (held) {
            return Pump::BLOCKED;
        }
        this->endRecord();
    }
    return Pump::PROGRESS;
}

TransportStatus SocketTransport::take(Channel channel,
                                      U8* buffer,
                                      U32 capacity,
                                      U32 timeoutMs,
                                      U32& length,
                                      U32& waitedMs) {
    FW_ASSERT(buffer != nullptr);
    FW_ASSERT((channel == CONTROL) || (channel == STREAM), static_cast<FwAssertArgType>(channel));
    const U64 start = nowUs();
    const U64 limitUs = static_cast<U64>(timeoutMs) * 1000u;
    TransportStatus status = TransportStatus::TIMEOUT;
    bool done = false;
    const U32 maxPasses = (timeoutMs + 1) * PASSES_PER_MS;
    for (U32 pass = 0; (pass < maxPasses) && (not done); pass++) {
        bool nap = false;
        this->m_readLock.lock();
        bool& held = (channel == CONTROL) ? this->m_controlHeld : this->m_streamHeld;
        const U32 heldSize = (channel == CONTROL) ? this->m_controlHeldSize : this->m_streamHeldSize;
        const U8* const hold = (channel == CONTROL) ? this->m_controlHold : this->m_streamHold;
        if ((channel == STREAM) && this->m_streamAborted) {
            done = true;
        } else if (held) {
            if (heldSize <= capacity) {
                (void)std::memcpy(buffer, hold, heldSize);
                length = heldSize;
                status = TransportStatus::OK;
            } else {
                status = TransportStatus::ERROR;
            }
            held = false;
            done = true;
        } else if ((nowUs() - start) >= limitUs) {
            done = true;
        } else {
            const U64 leftMs = ((limitUs - (nowUs() - start)) / 1000u) + 1u;
            const Pump pumped = this->pump(static_cast<U32>(FW_MIN(leftMs, Cfg::SOCKET_LOCK_POLL_MS)));
            if (pumped == Pump::FAILED) {
                status = this->failure();
                done = true;
            }
            nap = (pumped == Pump::BLOCKED) || (pumped == Pump::IDLE);
        }
        this->m_readLock.unLock();
        if (nap && (not done)) {
            napUs(IDLE_NAP_US);
        }
    }
    waitedMs = static_cast<U32>((nowUs() - start) / 1000u);
    return status;
}

TransportStatus SocketTransport::sendRecord(Channel channel, Kind kind, const U8* payload, U32 length) {
    FW_ASSERT(length <= MAX_PAYLOAD, static_cast<FwAssertArgType>(length));
    FW_ASSERT((payload != nullptr) || (length == 0));
    U8 header[HEADER_SIZE] = {static_cast<U8>(MAGIC & 0xFFu),
                              static_cast<U8>(MAGIC >> 8),
                              static_cast<U8>(channel),
                              static_cast<U8>(kind),
                              static_cast<U8>(length & 0xFFu),
                              static_cast<U8>((length >> 8) & 0xFFu),
                              static_cast<U8>((length >> 16) & 0xFFu),
                              static_cast<U8>((length >> 24) & 0xFFu)};
    TransportStatus status = TransportStatus::OK;
    this->m_writeLock.lock();
    const U64 start = nowUs();
    U32 sent = 0;
    const U32 total = HEADER_SIZE + length;
    // Each pass sends at least one byte or waits: a record of total bytes needs at most total sends
    for (U32 pass = 0; (pass < (total + SEND_WAIT_MS)) && (sent < total) && (status == TransportStatus::OK); pass++) {
        if (this->m_fd < 0) {
            status = TransportStatus::ERROR;
            break;
        }
        const bool inHeader = sent < HEADER_SIZE;
        const U8* const from = inHeader ? &header[sent] : &payload[sent - HEADER_SIZE];
        const U32 count = inHeader ? (HEADER_SIZE - sent) : (total - sent);
        const ssize_t put = ::send(this->m_fd, from, count, MSG_NOSIGNAL | MSG_DONTWAIT);
        if (put > 0) {
            sent += static_cast<U32>(put);
        } else if ((put < 0) && ((errno == EAGAIN) || (errno == EINTR))) {
            if ((nowUs() - start) >= (static_cast<U64>(SEND_WAIT_MS) * 1000u)) {
                status = TransportStatus::TIMEOUT;
            } else {
                struct pollfd pfd = {this->m_fd, POLLOUT, 0};
                (void)::poll(&pfd, 1, 1);
            }
        } else if ((put < 0) && ((errno == EPIPE) || (errno == ECONNRESET))) {
            status = TransportStatus::DISCONNECTED;
        } else {
            status = TransportStatus::ERROR;
        }
    }
    if ((status == TransportStatus::OK) && (sent < total)) {
        status = TransportStatus::TIMEOUT;
    }
    this->m_writeLock.unLock();
    return status;
}

TransportStatus SocketTransport::controlWrite(const U8* bytes, U32 length) {
    FW_ASSERT(bytes != nullptr);
    return this->sendRecord(CONTROL, DATA, bytes, length);
}

TransportStatus SocketTransport::controlRead(U8* buffer, U32 capacity, U32 timeoutMs, U32& length, U32& waitedMs) {
    return this->take(CONTROL, buffer, capacity, timeoutMs, length, waitedMs);
}

TransportStatus SocketTransport::streamRead(U8* buffer, U32 capacity, U32 timeoutMs, U32& length) {
    U32 waitedMs = 0;
    return this->take(STREAM, buffer, capacity, timeoutMs, length, waitedMs);
}

TransportStatus SocketTransport::streamReadPayload(U8* buffer,
                                                   U32 transferSize,
                                                   U32 count,
                                                   U32 final1,
                                                   U32 final2,
                                                   U32 timeoutMs,
                                                   U32& length) {
    FW_ASSERT(buffer != nullptr);
    length = 0;
    TransportStatus status = TransportStatus::OK;
    bool ended = false;
    // count full transfers, then the two final ones
    for (U32 i = 0; (i < (count + 2)) && (status == TransportStatus::OK) && (not ended); i++) {
        const U32 expected = (i < count) ? transferSize : ((i == count) ? final1 : final2);
        if (expected > 0) {
            U32 got = 0;
            U32 waitedMs = 0;
            status = this->take(STREAM, &buffer[length], expected, timeoutMs, got, waitedMs);
            if (status == TransportStatus::OK) {
                length += got;
                // A short transfer ends the payload early
                ended = got < expected;
            }
        }
    }
    return status;
}

TransportStatus SocketTransport::streamReset() {
    this->m_readLock.lock();
    this->m_streamAborted = true;
    this->m_streamHeld = false;
    this->m_readLock.unLock();
    const TransportStatus status = this->sendRecord(STREAM, RESET, nullptr, 0);
    if (status != TransportStatus::OK) {
        // A RESET record not sent whole leaves the far end out of step: the connection is not used again
        this->m_readLock.lock();
        this->m_broken = true;
        this->m_readLock.unLock();
    }
    return status;
}

TransportStatus SocketTransport::streamRecover() {
    // The RESET record did it
    return TransportStatus::OK;
}

void SocketTransport::setStreamStopping(bool stopping) {
    this->m_readLock.lock();
    this->m_stopping = stopping;
    if (stopping) {
        this->m_streamHeld = false;
    } else {
        this->m_streamAborted = false;
    }
    this->m_readLock.unLock();
}

}  // namespace Blackfly
