// ======================================================================
// \title  TransportTests.cpp
// \brief  Tests of SocketTransport against a scripted peer and of UsbTransport against a scripted call table
// ======================================================================
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <atomic>
#include <chrono>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "Blackfly/CameraManager/SocketTransport.hpp"
#include "Blackfly/CameraManager/UsbTransport.hpp"
#include "CameraManagerTester.hpp"

namespace Blackfly {

namespace {

// ----------------------------------------------------------------------
// Scripted socket peer
// ----------------------------------------------------------------------

struct Record {
    U8 channel = 0;
    U8 kind = 0;
    std::vector<U8> payload;
};

class Peer {
  public:
    explicit Peer(const std::string& directory, bool hello = true) : path(directory + "/peer.sock") {
        (void)::unlink(this->path.c_str());
        this->m_listen = ::socket(AF_UNIX, SOCK_STREAM, 0);
        struct sockaddr_un address;
        (void)std::memset(&address, 0, sizeof address);
        address.sun_family = AF_UNIX;
        (void)std::strncpy(address.sun_path, this->path.c_str(), sizeof address.sun_path - 1);
        EXPECT_EQ(::bind(this->m_listen, reinterpret_cast<const struct sockaddr*>(&address), sizeof address), 0);
        EXPECT_EQ(::listen(this->m_listen, 1), 0);
        this->m_accept = std::thread([this, hello]() {
            this->fd = ::accept(this->m_listen, nullptr, nullptr);
            if (hello) {
                this->send(SocketTransport::CONTROL, SocketTransport::HELLO, bytesOf("scripted peer"));
            }
        });
    }
    ~Peer() {
        this->accepted();
        this->closeFd();
        (void)::close(this->m_listen);
        (void)::unlink(this->path.c_str());
    }
    void accepted() {
        if (this->m_accept.joinable()) {
            this->m_accept.join();
        }
    }
    void closeFd() {
        if (this->fd >= 0) {
            (void)::close(this->fd);
            this->fd = -1;
        }
    }
    static std::vector<U8> bytesOf(const char* text) { return std::vector<U8>(text, text + std::strlen(text)); }
    void sendRaw(const std::vector<U8>& bytes) {
        std::size_t sent = 0;
        while (sent < bytes.size()) {
            const ssize_t put = ::send(this->fd, &bytes[sent], bytes.size() - sent, MSG_NOSIGNAL);
            if (put <= 0) {
                break;
            }
            sent += static_cast<std::size_t>(put);
        }
    }
    static std::vector<U8> header(U8 channel, U8 kind, U32 length, U16 magic = SocketTransport::MAGIC) {
        return {static_cast<U8>(magic & 0xFF),
                static_cast<U8>(magic >> 8),
                channel,
                kind,
                static_cast<U8>(length & 0xFF),
                static_cast<U8>((length >> 8) & 0xFF),
                static_cast<U8>((length >> 16) & 0xFF),
                static_cast<U8>((length >> 24) & 0xFF)};
    }
    void send(U8 channel, U8 kind, const std::vector<U8>& payload) {
        std::vector<U8> bytes = header(channel, kind, static_cast<U32>(payload.size()));
        bytes.insert(bytes.end(), payload.begin(), payload.end());
        this->sendRaw(bytes);
    }
    //! Read exactly size bytes within the limit
    bool readExact(U8* into, std::size_t size, int limitMs) {
        std::size_t got = 0;
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(limitMs);
        while ((got < size) && (std::chrono::steady_clock::now() < end)) {
            struct pollfd pfd = {this->fd, POLLIN, 0};
            if (::poll(&pfd, 1, 5) > 0) {
                const ssize_t n = ::recv(this->fd, into + got, size - got, 0);
                if (n <= 0) {
                    return false;
                }
                got += static_cast<std::size_t>(n);
            }
        }
        return got == size;
    }
    //! Read one record; raw receives the header bytes
    bool receive(Record& record, int limitMs = 2000, std::vector<U8>* raw = nullptr) {
        U8 head[SocketTransport::HEADER_SIZE];
        if (not this->readExact(head, sizeof head, limitMs)) {
            return false;
        }
        if (raw != nullptr) {
            raw->assign(head, head + sizeof head);
        }
        record.channel = head[2];
        record.kind = head[3];
        const U32 length = static_cast<U32>(head[4]) | (static_cast<U32>(head[5]) << 8) |
                           (static_cast<U32>(head[6]) << 16) | (static_cast<U32>(head[7]) << 24);
        record.payload.assign(length, 0);
        return (length == 0) || this->readExact(record.payload.data(), length, limitMs);
    }

    std::string path;
    int fd = -1;

  private:
    int m_listen = -1;
    std::thread m_accept;
};

//! A socket transport with its holding area, opened against a peer
struct Socket {
    explicit Socket(Peer& peer) : hold(SocketTransport::MAX_PAYLOAD) {
        this->transport.setup(peer.path.c_str(), this->hold.data(), static_cast<U32>(this->hold.size()));
    }
    std::vector<U8> hold;
    SocketTransport transport;
};

std::vector<U8> pattern(U32 size, U8 first) {
    std::vector<U8> bytes(size);
    for (U32 i = 0; i < size; i++) {
        bytes[i] = static_cast<U8>(first + i);
    }
    return bytes;
}

// ----------------------------------------------------------------------
// Scripted USB call table
// ----------------------------------------------------------------------

struct UsbDevice {
    U16 vendor;
    U16 product;
    const char* serial;
};

struct BulkAnswer {
    I32 code;
    std::vector<U8> bytes;
};

struct StreamAnswer {
    UsbTransferEnd end;
    U32 actual;  //!< bytes delivered; filled with the pattern byte
    U8 fill;
};

struct UsbScript {
    std::vector<UsbDevice> devices;
    I32 claimCode[3] = {0, 0, 0};
    I32 allocFailAt = -1;
    std::vector<U32> claimed;
    std::vector<U32> released;
    U32 opened = 0;
    U32 closed = 0;
    U32 allocated = 0;
    U32 freed = 0;
    U32 exits = 0;
    struct Bulk {
        U8 endpoint;
        std::vector<U8> bytes;
        U32 length;
        U32 timeoutMs;
    };
    std::vector<Bulk> bulks;
    std::vector<BulkAnswer> bulkAnswers;
    std::vector<StreamAnswer> streamAnswers;
    std::vector<UsbTransfer*> queue;
    std::vector<U8*> submittedBuffers;
    std::vector<U32> submittedLengths;
    U32 maxQueued = 0;
    U32 cancels = 0;
    U32 bulkDelayMs = 0;       //!< real time each read of the control endpoint takes
    U32 completeOnCancel = 0;  //!< bytes with which the first cancelled transfer ends, completed (0: cancelled)
    std::vector<U8> haltsCleared;
    I32 eventsCode = 0;
    I32 submitCode = 0;
    std::atomic<U32> eventCalls{0};
    bool holdEvents = false;  //!< transfers stay pending
};

UsbScript* g_usb = nullptr;
int g_context = 0;
int g_list = 0;

I32 usbInit(void** context) {
    *context = &g_context;
    return UsbCode::OK;
}
void usbExit(void*) {
    g_usb->exits++;
}
I32 usbGetDeviceList(void*, void** list, U32* count) {
    *list = &g_list;
    *count = static_cast<U32>(g_usb->devices.size());
    return UsbCode::OK;
}
void usbFreeDeviceList(void*) {}
I32 usbGetDeviceIds(void*, U32 index, U16* vendor, U16* product) {
    *vendor = g_usb->devices[index].vendor;
    *product = g_usb->devices[index].product;
    return UsbCode::OK;
}
I32 usbOpenDevice(void*, U32 index, void** handle) {
    g_usb->opened++;
    *handle = &g_usb->devices[index];
    return UsbCode::OK;
}
void usbCloseDevice(void*) {
    g_usb->closed++;
}
I32 usbGetSerialString(void* handle, char* text, U32 size) {
    (void)std::strncpy(text, static_cast<UsbDevice*>(handle)->serial, size);
    return UsbCode::OK;
}
U32 usbGetSpeed(void*) {
    return 4;
}
I32 usbClaimInterface(void*, U32 interface) {
    if (g_usb->claimCode[interface] == UsbCode::OK) {
        g_usb->claimed.push_back(interface);
    }
    return g_usb->claimCode[interface];
}
I32 usbReleaseInterface(void*, U32 interface) {
    g_usb->released.push_back(interface);
    return UsbCode::OK;
}
I32 usbBulkTransfer(void*, U8 endpoint, U8* data, U32 length, U32* actual, U32 timeoutMs) {
    if (((endpoint & 0x80u) != 0) && (g_usb->bulkDelayMs > 0)) {
        std::this_thread::sleep_for(std::chrono::milliseconds(g_usb->bulkDelayMs));
    }
    UsbScript::Bulk bulk = {endpoint, {}, length, timeoutMs};
    I32 code = UsbCode::OK;
    if ((endpoint & 0x80u) == 0) {
        bulk.bytes.assign(data, data + length);
        *actual = length;
        if (not g_usb->bulkAnswers.empty() && g_usb->bulkAnswers.front().bytes.empty()) {
            code = g_usb->bulkAnswers.front().code;
            g_usb->bulkAnswers.erase(g_usb->bulkAnswers.begin());
        }
    } else if (g_usb->bulkAnswers.empty()) {
        code = UsbCode::TIMEOUT;
    } else {
        const BulkAnswer answer = g_usb->bulkAnswers.front();
        g_usb->bulkAnswers.erase(g_usb->bulkAnswers.begin());
        code = answer.code;
        const U32 size = static_cast<U32>((answer.bytes.size() < length) ? answer.bytes.size() : length);
        (void)std::memcpy(data, answer.bytes.data(), size);
        *actual = size;
    }
    g_usb->bulks.push_back(bulk);
    return code;
}
I32 usbClearHalt(void*, U8 endpoint) {
    g_usb->haltsCleared.push_back(endpoint);
    return UsbCode::OK;
}
I32 usbAllocTransfer(void*, U8 endpoint, UsbTransfer* transfer) {
    EXPECT_EQ(endpoint, UsbTransport::STREAM_IN);
    if (static_cast<I32>(g_usb->allocated) == g_usb->allocFailAt) {
        return UsbCode::OTHER;
    }
    g_usb->allocated++;
    transfer->impl = transfer;
    transfer->pending = false;
    return UsbCode::OK;
}
void usbFreeTransfer(UsbTransfer*) {
    g_usb->freed++;
}
I32 usbSubmitTransfer(UsbTransfer* transfer, U8* buffer, U32 length) {
    if (g_usb->submitCode != UsbCode::OK) {
        return g_usb->submitCode;
    }
    transfer->buffer = buffer;
    transfer->length = length;
    transfer->actual = 0;
    transfer->end = UsbTransferEnd::FAILED;  // no end yet: an earlier cancel does not carry over
    transfer->pending = true;
    g_usb->queue.push_back(transfer);
    g_usb->submittedBuffers.push_back(buffer);
    g_usb->submittedLengths.push_back(length);
    g_usb->maxQueued =
        (g_usb->queue.size() > g_usb->maxQueued) ? static_cast<U32>(g_usb->queue.size()) : g_usb->maxQueued;
    return UsbCode::OK;
}
I32 usbCancelTransfer(UsbTransfer* transfer) {
    g_usb->cancels++;
    // The fields the library's callback writes are written under the transfer's lock
    FW_ASSERT(transfer->lock != nullptr);
    transfer->lock->lock();
    if (g_usb->completeOnCancel > 0) {
        // The transfer ended with data while the cancel was on its way
        transfer->actual = (g_usb->completeOnCancel < transfer->length) ? g_usb->completeOnCancel : transfer->length;
        (void)std::memset(transfer->buffer, 0x5A, transfer->actual);
        transfer->end = UsbTransferEnd::COMPLETED;
        transfer->pending = false;
        g_usb->completeOnCancel = 0;
        for (std::size_t i = 0; i < g_usb->queue.size(); i++) {
            if (g_usb->queue[i] == transfer) {
                g_usb->queue.erase(g_usb->queue.begin() + static_cast<std::ptrdiff_t>(i));
                break;
            }
        }
    } else {
        transfer->end = UsbTransferEnd::CANCELLED;
    }
    transfer->lock->unLock();
    return UsbCode::OK;
}
//! Each call ends one queued transfer with the next scripted answer; cancelled transfers end at once
I32 usbHandleEvents(void*, U32) {
    g_usb->eventCalls++;
    if (g_usb->eventsCode != UsbCode::OK) {
        return g_usb->eventsCode;
    }
    for (std::size_t i = 0; i < g_usb->queue.size();) {
        if (g_usb->queue[i]->end == UsbTransferEnd::CANCELLED && g_usb->queue[i]->pending && g_usb->cancels > 0) {
            g_usb->queue[i]->pending = false;
            g_usb->queue.erase(g_usb->queue.begin() + static_cast<std::ptrdiff_t>(i));
        } else {
            i++;
        }
    }
    if (g_usb->holdEvents || g_usb->queue.empty() || g_usb->streamAnswers.empty()) {
        std::this_thread::sleep_for(std::chrono::microseconds(100));
        return UsbCode::OK;
    }
    UsbTransfer* const transfer = g_usb->queue.front();
    g_usb->queue.erase(g_usb->queue.begin());
    const StreamAnswer answer = g_usb->streamAnswers.front();
    g_usb->streamAnswers.erase(g_usb->streamAnswers.begin());
    transfer->actual = (answer.actual < transfer->length) ? answer.actual : transfer->length;
    (void)std::memset(transfer->buffer, answer.fill, transfer->actual);
    transfer->end = answer.end;
    transfer->pending = false;
    return UsbCode::OK;
}

const UsbCalls SCRIPTED_USB = {usbInit,           usbExit,           usbGetDeviceList,    usbFreeDeviceList,
                               usbGetDeviceIds,   usbOpenDevice,     usbCloseDevice,      usbGetSerialString,
                               usbGetSpeed,       usbClaimInterface, usbReleaseInterface, usbBulkTransfer,
                               usbClearHalt,      usbAllocTransfer,  usbFreeTransfer,     usbSubmitTransfer,
                               usbCancelTransfer, usbHandleEvents};

//! A script with three devices: another vendor, the camera with another serial, the camera looked for
struct UsbFixture {
    UsbFixture() {
        g_usb = &this->script;
        this->script.devices = {
            {0x1234, 0x4000, "01908168"}, {0x1E10, 0x4000, "00000001"}, {0x1E10, 0x4000, "01908168"}};
    }
    ~UsbFixture() { g_usb = nullptr; }
    UsbScript script;
};

}  // namespace

// ----------------------------------------------------------------------
// SocketTransport
// ----------------------------------------------------------------------

void CameraManagerTester::SocketRecords() {
    Peer peer(this->traceDirectory);
    Socket socket(peer);
    ASSERT_FALSE(socket.transport.isOpen());
    ASSERT_EQ(socket.transport.open(), TransportStatus::OK);
    peer.accepted();
    ASSERT_TRUE(socket.transport.isOpen());
    ASSERT_STREQ(socket.transport.info(), "scripted peer");
    // One control write is one record
    const std::vector<U8> command = pattern(24, 1);
    ASSERT_EQ(socket.transport.controlWrite(command.data(), static_cast<U32>(command.size())), TransportStatus::OK);
    Record record;
    std::vector<U8> raw;
    ASSERT_TRUE(peer.receive(record, 2000, &raw));
    const std::vector<U8> expectedHeader = {0x53, 0x42, 0, 0, 24, 0, 0, 0};
    ASSERT_EQ(raw, expectedHeader);
    ASSERT_EQ(record.payload, command);
    // One control read is one record
    const std::vector<U8> ack = pattern(16, 9);
    peer.send(SocketTransport::CONTROL, SocketTransport::DATA, ack);
    U8 buffer[Cfg::CONTROL_TRANSFER_MAX];
    U32 length = 0;
    U32 waited = 0;
    ASSERT_EQ(socket.transport.controlRead(buffer, sizeof buffer, 1000, length, waited), TransportStatus::OK);
    ASSERT_EQ(std::vector<U8>(buffer, buffer + length), ack);
    ASSERT_LT(waited, 1000u);
    // One stream read is one record; an event record is not kept
    peer.send(SocketTransport::EVENT, SocketTransport::DATA, pattern(8, 0));
    const std::vector<U8> leader = pattern(52, 3);
    peer.send(SocketTransport::STREAM, SocketTransport::DATA, leader);
    std::vector<U8> stream(4096);
    ASSERT_EQ(socket.transport.streamRead(stream.data(), 1024, 1000, length), TransportStatus::OK);
    ASSERT_EQ(std::vector<U8>(stream.begin(), stream.begin() + length), leader);
    // A payload of two full transfers, a final one and a second final one: four records
    peer.send(SocketTransport::STREAM, SocketTransport::DATA, pattern(1000, 0));
    peer.send(SocketTransport::STREAM, SocketTransport::DATA, pattern(1000, 1));
    peer.send(SocketTransport::STREAM, SocketTransport::DATA, pattern(72, 2));
    peer.send(SocketTransport::STREAM, SocketTransport::DATA, pattern(8, 3));
    ASSERT_EQ(socket.transport.streamReadPayload(stream.data(), 1000, 2, 72, 8, 1000, length), TransportStatus::OK);
    ASSERT_EQ(length, 2080u);
    ASSERT_EQ(stream[0], 0u);
    ASSERT_EQ(stream[1000], 1u);
    ASSERT_EQ(stream[2000], 2u);
    ASSERT_EQ(stream[2072], 3u);
    // A short transfer ends the payload early
    peer.send(SocketTransport::STREAM, SocketTransport::DATA, pattern(1000, 0));
    peer.send(SocketTransport::STREAM, SocketTransport::DATA, pattern(10, 1));
    ASSERT_EQ(socket.transport.streamReadPayload(stream.data(), 1000, 2, 72, 0, 1000, length), TransportStatus::OK);
    ASSERT_EQ(length, 1010u);
    // Nothing to read: the time limit
    const auto begin = std::chrono::steady_clock::now();
    ASSERT_EQ(socket.transport.controlRead(buffer, sizeof buffer, 50, length, waited), TransportStatus::TIMEOUT);
    const auto real =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begin).count();
    ASSERT_GE(waited, 50u);
    ASSERT_LE(real, 80);
    ASSERT_EQ(socket.transport.streamRead(stream.data(), 1024, 20, length), TransportStatus::TIMEOUT);
    ASSERT_EQ(socket.transport.controlRead(buffer, sizeof buffer, 0, length, waited), TransportStatus::TIMEOUT);
    // The stream reset is a RESET record of the stream channel
    ASSERT_EQ(socket.transport.streamReset(), TransportStatus::OK);
    ASSERT_TRUE(peer.receive(record, 2000, &raw));
    const std::vector<U8> resetHeader = {0x53, 0x42, 2, 1, 0, 0, 0, 0};
    ASSERT_EQ(raw, resetHeader);
    // After a reset the stream read returns at once until the stream is released
    peer.send(SocketTransport::STREAM, SocketTransport::DATA, leader);
    ASSERT_EQ(socket.transport.streamRead(stream.data(), 1024, 1000, length), TransportStatus::TIMEOUT);
    socket.transport.setStreamStopping(false);
    ASSERT_EQ(socket.transport.streamRead(stream.data(), 1024, 1000, length), TransportStatus::OK);
    // A held record larger than the reader's buffer
    peer.send(SocketTransport::STREAM, SocketTransport::DATA, pattern(2000, 0));
    ASSERT_EQ(socket.transport.streamRead(stream.data(), 1024, 1000, length), TransportStatus::ERROR);
    socket.transport.close();
    ASSERT_FALSE(socket.transport.isOpen());
    ASSERT_EQ(socket.transport.controlWrite(command.data(), 24), TransportStatus::ERROR);
    // A peer that reads nothing: the write ends at its time limit
    {
        Peer deaf(this->traceDirectory);
        Socket blocked(deaf);
        ASSERT_EQ(blocked.transport.open(), TransportStatus::OK);
        deaf.accepted();
        const std::vector<U8> large = pattern(SocketTransport::MAX_PAYLOAD, 0);
        TransportStatus status = TransportStatus::OK;
        const auto start = std::chrono::steady_clock::now();
        for (U32 i = 0; (i < 8) && (status == TransportStatus::OK); i++) {
            status = blocked.transport.controlWrite(large.data(), static_cast<U32>(large.size()));
        }
        const auto took =
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
        ASSERT_EQ(status, TransportStatus::TIMEOUT);
        ASSERT_LE(took, 1200);
    }
    // Two records without payload: the second waits until the first is taken
    {
        Peer empty(this->traceDirectory);
        Socket reader(empty);
        ASSERT_EQ(reader.transport.open(), TransportStatus::OK);
        empty.accepted();
        empty.send(SocketTransport::CONTROL, SocketTransport::DATA, {});
        empty.send(SocketTransport::CONTROL, SocketTransport::DATA, {});
        ASSERT_EQ(reader.transport.streamRead(stream.data(), 1024, 50, length), TransportStatus::TIMEOUT);
        length = 99;
        ASSERT_EQ(reader.transport.controlRead(buffer, sizeof buffer, 500, length, waited), TransportStatus::OK);
        ASSERT_EQ(length, 0u);
        length = 99;
        ASSERT_EQ(reader.transport.controlRead(buffer, sizeof buffer, 500, length, waited), TransportStatus::OK);
        ASSERT_EQ(length, 0u);
        ASSERT_EQ(reader.transport.controlRead(buffer, sizeof buffer, 20, length, waited), TransportStatus::TIMEOUT);
    }
    // A read of a transport that is not open
    ASSERT_EQ(socket.transport.controlRead(buffer, sizeof buffer, 20, length, waited), TransportStatus::ERROR);
    // No peer at the path
    SocketTransport nobody;
    std::vector<U8> hold(SocketTransport::MAX_PAYLOAD);
    nobody.setup("/nonexistent-directory/none.sock", hold.data(), static_cast<U32>(hold.size()));
    ASSERT_EQ(nobody.open(), TransportStatus::ERROR);
    ASSERT_FALSE(nobody.isOpen());
}

void CameraManagerTester::SocketConnectBounded() {
    // A far end that listens and accepts no more: its connection queue is filled, then the open must give up
    Peer peer(this->traceDirectory, false);
    struct sockaddr_un address;
    (void)std::memset(&address, 0, sizeof address);
    address.sun_family = AF_UNIX;
    (void)std::strncpy(address.sun_path, peer.path.c_str(), sizeof address.sun_path - 1);
    std::vector<int> clients;
    bool full = false;
    for (U32 i = 0; (i < 16) && (not full); i++) {
        const int fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0);
        ASSERT_GE(fd, 0);
        clients.push_back(fd);
        full = ::connect(fd, reinterpret_cast<const struct sockaddr*>(&address), sizeof address) != 0;
        if (i == 0) {
            // The far end takes this one connection and no other
            ASSERT_FALSE(full);
            peer.accepted();
        }
    }
    ASSERT_TRUE(full);
    Socket socket(peer);
    const std::chrono::steady_clock::time_point begin = std::chrono::steady_clock::now();
    ASSERT_EQ(socket.transport.open(), TransportStatus::ERROR);
    const I64 usedMs =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begin).count();
    ASSERT_GE(usedMs, static_cast<I64>(Cfg::SOCKET_HELLO_WAIT_MS) - 50);
    ASSERT_LE(usedMs, static_cast<I64>(Cfg::SOCKET_HELLO_WAIT_MS) + 400);
    ASSERT_FALSE(socket.transport.isOpen());
    // A RESET record that cannot be sent is reported
    ASSERT_NE(socket.transport.streamReset(), TransportStatus::OK);
    for (const int fd : clients) {
        (void)::close(fd);
    }
}

void CameraManagerTester::SocketBadRecord() {
    U8 buffer[Cfg::CONTROL_TRANSFER_MAX];
    U32 length = 0;
    U32 waited = 0;
    struct Case {
        std::vector<U8> bytes;
    };
    const std::vector<std::vector<U8>> bad = {
        Peer::header(SocketTransport::CONTROL, SocketTransport::DATA, 4, 0x4254),  // bad magic
        Peer::header(3, SocketTransport::DATA, 4),                                 // bad channel
        Peer::header(SocketTransport::CONTROL, 3, 4),                              // bad kind
        Peer::header(SocketTransport::STREAM, SocketTransport::DATA, 1048577),     // payload over the largest
        Peer::header(SocketTransport::CONTROL, SocketTransport::DATA, 1025),  // control record over its holding area
        Peer::header(SocketTransport::CONTROL, SocketTransport::HELLO, 64),   // HELLO text too long
    };
    for (const std::vector<U8>& bytes : bad) {
        Peer peer(this->traceDirectory);
        Socket socket(peer);
        ASSERT_EQ(socket.transport.open(), TransportStatus::OK);
        peer.accepted();
        peer.sendRaw(bytes);
        ASSERT_EQ(socket.transport.controlRead(buffer, sizeof buffer, 500, length, waited), TransportStatus::ERROR);
        // The transport stays failed until it is opened again
        peer.send(SocketTransport::CONTROL, SocketTransport::DATA, pattern(16, 0));
        ASSERT_EQ(socket.transport.controlRead(buffer, sizeof buffer, 100, length, waited), TransportStatus::ERROR);
        socket.transport.close();
    }
    // A record cut short: the header promises 16 bytes, 4 arrive, and the peer closes
    {
        Peer peer(this->traceDirectory);
        Socket socket(peer);
        ASSERT_EQ(socket.transport.open(), TransportStatus::OK);
        peer.accepted();
        std::vector<U8> bytes = Peer::header(SocketTransport::CONTROL, SocketTransport::DATA, 16);
        bytes.resize(bytes.size() + 4, 0);
        peer.sendRaw(bytes);
        // Cut short and nothing more: no record within the limit
        ASSERT_EQ(socket.transport.controlRead(buffer, sizeof buffer, 50, length, waited), TransportStatus::TIMEOUT);
        peer.closeFd();
        const TransportStatus status = socket.transport.controlRead(buffer, sizeof buffer, 500, length, waited);
        ASSERT_NE(status, TransportStatus::OK);
        ASSERT_NE(status, TransportStatus::TIMEOUT);
    }
    // A header cut short
    {
        Peer peer(this->traceDirectory);
        Socket socket(peer);
        ASSERT_EQ(socket.transport.open(), TransportStatus::OK);
        peer.accepted();
        peer.sendRaw({0x53, 0x42, 0});
        peer.closeFd();
        const TransportStatus status = socket.transport.controlRead(buffer, sizeof buffer, 500, length, waited);
        ASSERT_NE(status, TransportStatus::OK);
        ASSERT_NE(status, TransportStatus::TIMEOUT);
    }
}

void CameraManagerTester::SocketInterleaved() {
    Peer peer(this->traceDirectory);
    Socket socket(peer);
    ASSERT_EQ(socket.transport.open(), TransportStatus::OK);
    peer.accepted();
    const std::vector<U8> first = pattern(52, 10);
    const std::vector<U8> ack = pattern(16, 20);
    const std::vector<U8> second = pattern(32, 30);
    std::vector<U8> stream(1024);
    std::atomic<U32> streamLength1{0};
    std::atomic<U32> streamLength2{0};
    std::vector<U8> got1;
    std::vector<U8> got2;
    // The stream reader waits while the control read runs
    std::thread reader([&]() {
        U32 length = 0;
        if (socket.transport.streamRead(stream.data(), 1024, 2000, length) == TransportStatus::OK) {
            got1.assign(stream.begin(), stream.begin() + length);
            streamLength1 = length;
        }
        if (socket.transport.streamRead(stream.data(), 1024, 2000, length) == TransportStatus::OK) {
            got2.assign(stream.begin(), stream.begin() + length);
            streamLength2 = length;
        }
    });
    peer.send(SocketTransport::STREAM, SocketTransport::DATA, first);
    peer.send(SocketTransport::CONTROL, SocketTransport::DATA, ack);
    peer.send(SocketTransport::STREAM, SocketTransport::DATA, second);
    U8 buffer[Cfg::CONTROL_TRANSFER_MAX];
    U32 length = 0;
    U32 waited = 0;
    ASSERT_EQ(socket.transport.controlRead(buffer, sizeof buffer, 2000, length, waited), TransportStatus::OK);
    ASSERT_EQ(std::vector<U8>(buffer, buffer + length), ack);
    reader.join();
    ASSERT_EQ(got1, first);
    ASSERT_EQ(got2, second);
}

void CameraManagerTester::SocketStopDiscards() {
    Peer peer(this->traceDirectory);
    Socket socket(peer);
    ASSERT_EQ(socket.transport.open(), TransportStatus::OK);
    peer.accepted();
    // A record already held when the stop begins, and no stream reader
    peer.send(SocketTransport::STREAM, SocketTransport::DATA, pattern(52, 1));
    U8 buffer[Cfg::CONTROL_TRANSFER_MAX];
    U32 length = 0;
    U32 waited = 0;
    ASSERT_EQ(socket.transport.controlRead(buffer, sizeof buffer, 30, length, waited), TransportStatus::TIMEOUT);
    socket.transport.setStreamStopping(true);
    // Three payload records ahead of the acknowledgement; the sender blocks until they are read
    const std::vector<U8> ack = pattern(16, 40);
    std::thread sender([&]() {
        for (U32 i = 0; i < 3; i++) {
            peer.send(SocketTransport::STREAM, SocketTransport::DATA,
                      pattern(SocketTransport::MAX_PAYLOAD, static_cast<U8>(i)));
        }
        peer.send(SocketTransport::CONTROL, SocketTransport::DATA, ack);
    });
    const auto begin = std::chrono::steady_clock::now();
    ASSERT_EQ(socket.transport.controlRead(buffer, sizeof buffer, 1000, length, waited), TransportStatus::OK);
    const auto real =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begin).count();
    sender.join();
    ASSERT_EQ(std::vector<U8>(buffer, buffer + length), ack);
    ASSERT_LT(real, 1000);
    // Nothing of the discarded records reaches the stream read after the release
    socket.transport.setStreamStopping(false);
    std::vector<U8> stream(1024);
    ASSERT_EQ(socket.transport.streamRead(stream.data(), 1024, 30, length), TransportStatus::TIMEOUT);
    const std::vector<U8> leader = pattern(52, 7);
    peer.send(SocketTransport::STREAM, SocketTransport::DATA, leader);
    ASSERT_EQ(socket.transport.streamRead(stream.data(), 1024, 1000, length), TransportStatus::OK);
    ASSERT_EQ(std::vector<U8>(stream.begin(), stream.begin() + length), leader);
}

void CameraManagerTester::SocketNoHello() {
    {
        Peer peer(this->traceDirectory, false);
        Socket socket(peer);
        const auto begin = std::chrono::steady_clock::now();
        ASSERT_EQ(socket.transport.open(), TransportStatus::TIMEOUT);
        const auto real =
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begin).count();
        ASSERT_GE(real, static_cast<long>(Cfg::SOCKET_HELLO_WAIT_MS));
        ASSERT_LE(real, static_cast<long>(Cfg::SOCKET_HELLO_WAIT_MS) + 200);
        ASSERT_FALSE(socket.transport.isOpen());
    }
    // A record of another kind before the HELLO record
    {
        Peer peer(this->traceDirectory, false);
        Socket socket(peer);
        std::thread sender([&peer]() {
            peer.accepted();
            peer.send(SocketTransport::CONTROL, SocketTransport::DATA, pattern(16, 0));
        });
        ASSERT_EQ(socket.transport.open(), TransportStatus::ERROR);
        sender.join();
        ASSERT_FALSE(socket.transport.isOpen());
    }
}

void CameraManagerTester::SocketDisconnect() {
    Peer peer(this->traceDirectory);
    Socket socket(peer);
    ASSERT_EQ(socket.transport.open(), TransportStatus::OK);
    peer.accepted();
    peer.closeFd();
    U8 buffer[Cfg::CONTROL_TRANSFER_MAX];
    U32 length = 0;
    U32 waited = 0;
    ASSERT_EQ(socket.transport.controlRead(buffer, sizeof buffer, 1000, length, waited), TransportStatus::DISCONNECTED);
    ASSERT_LT(waited, 1000u);
    std::vector<U8> stream(1024);
    ASSERT_EQ(socket.transport.streamRead(stream.data(), 1024, 1000, length), TransportStatus::DISCONNECTED);
    ASSERT_EQ(socket.transport.streamReadPayload(stream.data(), 512, 1, 0, 0, 1000, length),
              TransportStatus::DISCONNECTED);
    const std::vector<U8> command = pattern(24, 0);
    ASSERT_EQ(socket.transport.controlWrite(command.data(), 24), TransportStatus::DISCONNECTED);
}

void CameraManagerTester::SocketCapture() {
    Peer peer(this->traceDirectory);
    CameraManagerTester other(false);
    other.seedCamera(other.camera);
    ASSERT_EQ(other.camera.open(), TransportStatus::OK);
    other.component.configure(SLOT, Backend::SOCKET, peer.path.c_str(), other.traceDirectory.c_str(), TICK_MS,
                              MAX_PAYLOAD);
    // The peer answers each control record from the scripted camera
    std::atomic<bool> running{true};
    std::atomic<U32> resets{0};
    std::thread bridge([&]() {
        peer.accepted();
        while (running) {
            Record record;
            if (not peer.receive(record, 20)) {
                continue;
            }
            if ((record.channel == SocketTransport::STREAM) && (record.kind == SocketTransport::RESET)) {
                resets++;
            }
            if ((record.channel != SocketTransport::CONTROL) || (record.kind != SocketTransport::DATA)) {
                continue;
            }
            (void)other.camera.controlWrite(record.payload.data(), static_cast<U32>(record.payload.size()));
            U8 ack[Cfg::CONTROL_TRANSFER_MAX];
            U32 length = 0;
            U32 waited = 0;
            if (other.camera.controlRead(ack, sizeof ack, 1000, length, waited) == TransportStatus::OK) {
                peer.send(SocketTransport::CONTROL, SocketTransport::DATA, std::vector<U8>(ack, ack + length));
            }
        }
    });
    other.startCapture(1);
    ASSERT_EQ(other.eventHistory_CaptureStarted->size(), 1u);
    for (U32 i = 0; i < 3; i++) {
        FrameSpec frame;
        frame.blockId = i;
        frame.fill = static_cast<U8>(0x40 + i);
        peer.send(SocketTransport::STREAM, SocketTransport::DATA, leaderOf(frame));
        for (const std::vector<U8>& item : other.payloadItems(frame)) {
            peer.send(SocketTransport::STREAM, SocketTransport::DATA, item);
        }
        peer.send(SocketTransport::STREAM, SocketTransport::DATA, trailerOf(frame));
        ASSERT_TRUE(other.pump([&other, i]() { return other.productSendHistory->size() == (i + 1); }));
        ASSERT_EQ(other.infoOf(other.productSendHistory->at(i).buffer).get_imageIndex(), i);
        ASSERT_EQ(other.pixelsOf(other.productSendHistory->at(i).buffer)[0], 0x40 + i);
    }
    other.requestStop();
    ASSERT_EQ(other.state(), SlotState::IDLE);
    ASSERT_EQ(other.eventHistory_CaptureStopped->size(), 1u);
    ASSERT_EQ(other.eventHistory_CaptureStopped->at(0).stored, 3u);
    ASSERT_GE(resets.load(), 1u);
    other.tick();
    ASSERT_EQ(other.tlmHistory_SlotBackend->at(other.tlmHistory_SlotBackend->size() - 1).arg, Backend::SOCKET);
    running = false;
    bridge.join();
    other.component.stopReader();
}

void CameraManagerTester::UnfittedSlotStartup() {
    // A socket path nobody listens on, and a USB serial string no device carries
    UsbFixture usb;
    UsbTransport transport;
    transport.setup("99999999", SCRIPTED_USB);
    const std::string path = this->traceDirectory + "/peer.sock";
    for (U32 i = 0; i < 2; i++) {
        CameraManagerTester other(false);
        if (i == 0) {
            other.component.configure(SLOT, Backend::SOCKET, path.c_str(), other.traceDirectory.c_str(), TICK_MS,
                                      MAX_PAYLOAD);
        } else {
            other.component.configureWithTransport(SLOT, Backend::USB3, transport, other.traceDirectory.c_str(),
                                                   TICK_MS, MAX_PAYLOAD);
        }
        ASSERT_EQ(other.state(), SlotState::IDLE);
        ASSERT_EQ(other.eventsSize, 0u);
        ASSERT_EQ(other.fromPortHistory_statusOut->size(), 0u);
        ASSERT_EQ(usb.script.opened, 0u);
        ASSERT_FALSE(other.component.m_transport->isOpen());
        // Answered as by an idle slot
        other.tick(3);
        ASSERT_EQ(other.tlmHistory_State->at(other.tlmHistory_State->size() - 1).arg, SlotState::IDLE);
        ASSERT_EQ(other.eventsSize, 0u);
        other.invoke_to_pingIn(0, 0x31);
        other.requestStop();
        ASSERT_EQ(other.fromPortHistory_pingOut->size(), 1u);
        ASSERT_EQ(other.eventHistory_CaptureStopIgnored->size(), 1u);
        ASSERT_EQ(other.eventHistory_CaptureStopIgnored->at(0).slotState, SlotState::IDLE);
        other.sendCmd_DUMP_CONTROL_TRACE(TEST_INSTANCE_ID, 9);
        other.dispatchAll();
        ASSERT_EQ(other.cmdResponseHistory->size(), 1u);
        ASSERT_EQ(other.cmdResponseHistory->at(0).response, Fw::CmdResponse::OK);
        ASSERT_EQ(other.fromPortHistory_statusOut->size(), 0u);
        ASSERT_EQ(usb.script.opened, 0u);
        ASSERT_FALSE(other.component.m_transport->isOpen());
        other.component.stopReader();
    }
}

void CameraManagerTester::UnfittedSlotStart() {
    UsbFixture usb;
    UsbTransport transport;
    transport.setup("99999999", SCRIPTED_USB);
    const std::string path = this->traceDirectory + "/peer.sock";
    for (U32 i = 0; i < 2; i++) {
        const Backend::T backend = (i == 0) ? Backend::SOCKET : Backend::USB3;
        CameraManagerTester other(false);
        if (i == 0) {
            other.component.configure(SLOT, Backend::SOCKET, path.c_str(), other.traceDirectory.c_str(), TICK_MS,
                                      MAX_PAYLOAD);
        } else {
            other.component.configureWithTransport(SLOT, Backend::USB3, transport, other.traceDirectory.c_str(),
                                                   TICK_MS, MAX_PAYLOAD);
        }
        // Two starts with no camera: each faults the slot, and only reports
        for (U32 start = 1; start <= 2; start++) {
            other.requestStart(start);
            other.expectFaulted();
            ASSERT_EQ(other.eventHistory_CameraOpenFailed->size(), start);
            ASSERT_EQ(other.eventHistory_CameraOpenFailed->at(start - 1).backend, backend);
            ASSERT_EQ(other.eventsSize, start);
            ASSERT_EQ(other.productSendHistory->size(), 0u);
            ASSERT_EQ(other.productRequestHistory->size(), 0u);
        }
        if (i == 0) {
            // The far end appears: the next start captures
            Peer peer(this->traceDirectory);
            ASSERT_EQ(peer.path, path);
            other.seedCamera(other.camera);
            ASSERT_EQ(other.camera.open(), TransportStatus::OK);
            std::atomic<bool> running{true};
            std::thread bridge([&]() {
                peer.accepted();
                while (running) {
                    Record record;
                    if ((not peer.receive(record, 20)) || (record.channel != SocketTransport::CONTROL) ||
                        (record.kind != SocketTransport::DATA)) {
                        continue;
                    }
                    (void)other.camera.controlWrite(record.payload.data(), static_cast<U32>(record.payload.size()));
                    U8 ack[Cfg::CONTROL_TRANSFER_MAX];
                    U32 length = 0;
                    U32 waited = 0;
                    if (other.camera.controlRead(ack, sizeof ack, 1000, length, waited) == TransportStatus::OK) {
                        peer.send(SocketTransport::CONTROL, SocketTransport::DATA, std::vector<U8>(ack, ack + length));
                    }
                }
            });
            other.requestStart(3);
            running = false;
            bridge.join();
            ASSERT_EQ(other.state(), SlotState::CAPTURING);
            ASSERT_EQ(other.eventHistory_CameraOpenFailed->size(), 2u);
            other.requestStop();
            other.component.stopReader();
        } else {
            // The device is listed: the next start opens it, and its first exchange, which the call table does
            // not answer, fails the start (the exchanges on this transport are those of UsbControl)
            usb.script.devices.push_back({0x1E10, 0x4000, "99999999"});
            other.requestStart(3);
            other.expectFaulted();
            ASSERT_EQ(other.eventHistory_ControlFailed->size(), 1u);
            ASSERT_EQ(other.eventHistory_ControlFailed->at(0).step, StartStep::BOOTSTRAP);
            ASSERT_EQ(other.eventHistory_CameraOpenFailed->size(), 2u);
            other.component.stopReader();
        }
    }
}

void CameraManagerTester::SocketHoldingFull() {
    Peer peer(this->traceDirectory);
    Socket socket(peer);
    ASSERT_EQ(socket.transport.open(), TransportStatus::OK);
    peer.accepted();
    // Two stream records and no stream reader: the first fills the holding area, the second waits in the socket
    const std::vector<U8> first = pattern(SocketTransport::MAX_PAYLOAD, 1);
    const std::vector<U8> second = pattern(52, 2);
    const std::vector<U8> ack = pattern(16, 3);
    std::thread sender([&]() {
        peer.send(SocketTransport::STREAM, SocketTransport::DATA, first);
        peer.send(SocketTransport::STREAM, SocketTransport::DATA, second);
        peer.send(SocketTransport::CONTROL, SocketTransport::DATA, ack);
    });
    U8 buffer[Cfg::CONTROL_TRANSFER_MAX];
    U32 length = 0;
    U32 waited = 0;
    const auto begin = std::chrono::steady_clock::now();
    ASSERT_EQ(socket.transport.controlRead(buffer, sizeof buffer, 200, length, waited), TransportStatus::TIMEOUT);
    const auto real =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begin).count();
    ASSERT_GE(waited, 200u);
    ASSERT_LE(real, 250);
    // No record was lost: both stream records and then the acknowledgement arrive, in order
    std::vector<U8> stream(SocketTransport::MAX_PAYLOAD);
    ASSERT_EQ(socket.transport.streamRead(stream.data(), SocketTransport::MAX_PAYLOAD, 1000, length),
              TransportStatus::OK);
    ASSERT_EQ(length, SocketTransport::MAX_PAYLOAD);
    ASSERT_EQ(stream, first);
    ASSERT_EQ(socket.transport.streamRead(stream.data(), 1024, 1000, length), TransportStatus::OK);
    ASSERT_EQ(std::vector<U8>(stream.begin(), stream.begin() + length), second);
    ASSERT_EQ(socket.transport.controlRead(buffer, sizeof buffer, 1000, length, waited), TransportStatus::OK);
    ASSERT_EQ(std::vector<U8>(buffer, buffer + length), ack);
    sender.join();
}

// ----------------------------------------------------------------------
// UsbTransport
// ----------------------------------------------------------------------

void CameraManagerTester::UsbOpen() {
    {
        UsbFixture usb;
        UsbTransport transport;
        transport.setup("01908168", SCRIPTED_USB);
        ASSERT_FALSE(transport.isOpen());
        ASSERT_EQ(transport.open(), TransportStatus::OK);
        ASSERT_TRUE(transport.isOpen());
        // The camera with another serial was opened and closed; the other vendor's device was not opened
        ASSERT_EQ(usb.script.opened, 2u);
        ASSERT_EQ(usb.script.closed, 1u);
        const std::vector<U32> interfaces = {0, 1, 2};
        ASSERT_EQ(usb.script.claimed, interfaces);
        ASSERT_EQ(usb.script.allocated, Cfg::USB_QUEUED_TRANSFERS);
        ASSERT_STREQ(transport.info(), "USB3 01908168 speed 4");
        transport.close();
        ASSERT_FALSE(transport.isOpen());
        ASSERT_EQ(usb.script.released, interfaces);
        ASSERT_EQ(usb.script.freed, Cfg::USB_QUEUED_TRANSFERS);
        ASSERT_EQ(usb.script.closed, 2u);
        // Closing twice does nothing
        transport.close();
        ASSERT_EQ(usb.script.closed, 2u);
    }
    {
        // No device with the serial
        UsbFixture usb;
        UsbTransport transport;
        transport.setup("99999999", SCRIPTED_USB);
        ASSERT_EQ(transport.open(), TransportStatus::ERROR);
        ASSERT_FALSE(transport.isOpen());
        ASSERT_EQ(usb.script.opened, 2u);
        ASSERT_EQ(usb.script.closed, 2u);
        ASSERT_TRUE(usb.script.claimed.empty());
        // Calls on a closed transport
        U8 buffer[64];
        U32 length = 0;
        U32 waited = 0;
        ASSERT_EQ(transport.controlWrite(buffer, 8), TransportStatus::ERROR);
        ASSERT_EQ(transport.controlRead(buffer, sizeof buffer, 100, length, waited), TransportStatus::ERROR);
        ASSERT_EQ(transport.streamRead(buffer, sizeof buffer, 100, length), TransportStatus::ERROR);
        ASSERT_EQ(transport.streamReset(), TransportStatus::ERROR);
    }
    {
        // The claim of the stream interface is refused: the two claimed ones are released
        UsbFixture usb;
        usb.script.claimCode[2] = UsbCode::OTHER;
        UsbTransport transport;
        transport.setup("01908168", SCRIPTED_USB);
        ASSERT_EQ(transport.open(), TransportStatus::ERROR);
        ASSERT_FALSE(transport.isOpen());
        const std::vector<U32> two = {0, 1};
        ASSERT_EQ(usb.script.claimed, two);
        ASSERT_EQ(usb.script.released, two);
        ASSERT_EQ(usb.script.closed, 2u);
    }
    {
        // A transfer cannot be had
        UsbFixture usb;
        usb.script.allocFailAt = 3;
        UsbTransport transport;
        transport.setup("01908168", SCRIPTED_USB);
        ASSERT_EQ(transport.open(), TransportStatus::ERROR);
        ASSERT_EQ(usb.script.freed, 3u);
        ASSERT_EQ(usb.script.released.size(), 3u);
        ASSERT_FALSE(transport.isOpen());
    }
}

void CameraManagerTester::UsbControl() {
    UsbFixture usb;
    UsbTransport transport;
    transport.setup("01908168", SCRIPTED_USB);
    ASSERT_EQ(transport.open(), TransportStatus::OK);
    const std::vector<U8> command = pattern(24, 5);
    ASSERT_EQ(transport.controlWrite(command.data(), 24), TransportStatus::OK);
    ASSERT_EQ(usb.script.bulks.back().endpoint, 0x02u);
    ASSERT_EQ(usb.script.bulks.back().bytes, command);
    ASSERT_EQ(usb.script.bulks.back().timeoutMs, UsbTransport::CONTROL_WRITE_MS);
    const std::vector<U8> ack = pattern(16, 9);
    usb.script.bulkAnswers.push_back({UsbCode::OK, ack});
    U8 buffer[Cfg::CONTROL_TRANSFER_MAX];
    U32 length = 0;
    U32 waited = 99;
    ASSERT_EQ(transport.controlRead(buffer, sizeof buffer, 700, length, waited), TransportStatus::OK);
    ASSERT_EQ(usb.script.bulks.back().endpoint, 0x82u);
    ASSERT_EQ(usb.script.bulks.back().length, Cfg::CONTROL_TRANSFER_MAX);
    ASSERT_EQ(usb.script.bulks.back().timeoutMs, 700u);
    ASSERT_EQ(std::vector<U8>(buffer, buffer + length), ack);
    ASSERT_EQ(waited, 0u);
    // An answer that takes time: the time is charged, so the caller's budget and slice see it
    usb.script.bulkDelayMs = 30;
    usb.script.bulkAnswers.push_back({UsbCode::OK, ack});
    ASSERT_EQ(transport.controlRead(buffer, sizeof buffer, 700, length, waited), TransportStatus::OK);
    ASSERT_GE(waited, 29u);
    ASSERT_LE(waited, 700u);
    usb.script.bulkAnswers.push_back({UsbCode::OTHER, {0}});
    ASSERT_EQ(transport.controlRead(buffer, sizeof buffer, 700, length, waited), TransportStatus::ERROR);
    ASSERT_GE(waited, 29u);
    usb.script.bulkDelayMs = 0;
    // The library's codes
    usb.script.bulkAnswers.push_back({UsbCode::TIMEOUT, {0}});
    ASSERT_EQ(transport.controlRead(buffer, sizeof buffer, 700, length, waited), TransportStatus::TIMEOUT);
    ASSERT_EQ(waited, 700u);
    usb.script.bulkAnswers.push_back({UsbCode::OTHER, {0}});
    ASSERT_EQ(transport.controlRead(buffer, sizeof buffer, 700, length, waited), TransportStatus::ERROR);
    ASSERT_EQ(waited, 0u);
    usb.script.bulkAnswers.push_back({UsbCode::NO_DEVICE, {0}});
    ASSERT_EQ(transport.controlRead(buffer, sizeof buffer, 700, length, waited), TransportStatus::DISCONNECTED);
    // A zero time limit does not reach the library, which would wait without limit
    const std::size_t calls = usb.script.bulks.size();
    ASSERT_EQ(transport.controlRead(buffer, sizeof buffer, 0, length, waited), TransportStatus::TIMEOUT);
    ASSERT_EQ(usb.script.bulks.size(), calls);
    // Write failures
    usb.script.bulkAnswers.push_back({UsbCode::TIMEOUT, {}});
    ASSERT_EQ(transport.controlWrite(command.data(), 24), TransportStatus::TIMEOUT);
    usb.script.bulkAnswers.push_back({UsbCode::NO_DEVICE, {}});
    ASSERT_EQ(transport.controlWrite(command.data(), 24), TransportStatus::DISCONNECTED);
    usb.script.bulkAnswers.push_back({UsbCode::OTHER, {}});
    ASSERT_EQ(transport.controlWrite(command.data(), 24), TransportStatus::ERROR);
    // A command larger than a control transfer
    const std::vector<U8> large(Cfg::CONTROL_TRANSFER_MAX + 1, 0);
    ASSERT_EQ(transport.controlWrite(large.data(), static_cast<U32>(large.size())), TransportStatus::ERROR);
    transport.close();
}

void CameraManagerTester::UsbPayload() {
    UsbFixture usb;
    UsbTransport transport;
    transport.setup("01908168", SCRIPTED_USB);
    ASSERT_EQ(transport.open(), TransportStatus::OK);
    // 20 transfers of 1000, a final of 72 and a second final of 8
    const U32 count = 20;
    std::vector<U8> buffer(count * 1000 + 80, 0xEE);
    for (U32 i = 0; i < (count + 2); i++) {
        usb.script.streamAnswers.push_back({UsbTransferEnd::COMPLETED, 1000, static_cast<U8>(i + 1)});
    }
    U32 length = 0;
    ASSERT_EQ(transport.streamReadPayload(buffer.data(), 1000, count, 72, 8, 1000, length), TransportStatus::OK);
    ASSERT_EQ(length, count * 1000 + 80);
    ASSERT_EQ(usb.script.submittedBuffers.size(), count + 2);
    for (U32 i = 0; i < count; i++) {
        ASSERT_EQ(usb.script.submittedBuffers[i], &buffer[i * 1000]) << i;
        ASSERT_EQ(usb.script.submittedLengths[i], 1000u);
        ASSERT_EQ(buffer[i * 1000], i + 1);
        ASSERT_EQ(buffer[i * 1000 + 999], i + 1);
    }
    ASSERT_EQ(usb.script.submittedBuffers[count], &buffer[count * 1000]);
    ASSERT_EQ(usb.script.submittedLengths[count], 72u);
    ASSERT_EQ(usb.script.submittedBuffers[count + 1], &buffer[count * 1000 + 72]);
    ASSERT_EQ(usb.script.submittedLengths[count + 1], 8u);
    ASSERT_EQ(buffer[count * 1000 + 79], count + 2);
    ASSERT_EQ(usb.script.maxQueued, Cfg::USB_QUEUED_TRANSFERS);
    ASSERT_EQ(usb.script.cancels, 0u);
    // One leader transfer
    usb.script.streamAnswers.push_back({UsbTransferEnd::COMPLETED, 52, 0x11});
    ASSERT_EQ(transport.streamRead(buffer.data(), 1024, 1000, length), TransportStatus::OK);
    ASSERT_EQ(length, 52u);
    ASSERT_EQ(usb.script.submittedLengths.back(), 1024u);
    // A short transfer ends the read early with what came; the queued transfers are cancelled
    usb.script.streamAnswers.push_back({UsbTransferEnd::COMPLETED, 1000, 1});
    usb.script.streamAnswers.push_back({UsbTransferEnd::COMPLETED, 10, 2});
    ASSERT_EQ(transport.streamReadPayload(buffer.data(), 1000, 5, 0, 0, 1000, length), TransportStatus::OK);
    ASSERT_EQ(length, 1010u);
    ASSERT_EQ(usb.script.cancels, 3u);
    ASSERT_TRUE(usb.script.queue.empty());
    // Failed transfers
    struct Case {
        UsbTransferEnd end;
        TransportStatus status;
    };
    const Case cases[] = {{UsbTransferEnd::TIMED_OUT, TransportStatus::TIMEOUT},
                          {UsbTransferEnd::NO_DEVICE, TransportStatus::DISCONNECTED},
                          {UsbTransferEnd::FAILED, TransportStatus::ERROR}};
    for (const Case& test : cases) {
        usb.script.streamAnswers.push_back({UsbTransferEnd::COMPLETED, 1000, 1});
        usb.script.streamAnswers.push_back({test.end, 0, 0});
        ASSERT_EQ(transport.streamReadPayload(buffer.data(), 1000, 3, 0, 0, 1000, length), test.status);
        ASSERT_TRUE(usb.script.queue.empty());
    }
    // Nothing arrives: the time limit
    const U32 eventsBefore = usb.script.eventCalls;
    ASSERT_EQ(transport.streamRead(buffer.data(), 1024, 50, length), TransportStatus::TIMEOUT);
    ASSERT_GE(usb.script.eventCalls - eventsBefore, 50 / UsbTransport::EVENT_SLICE_MS);
    ASSERT_TRUE(usb.script.queue.empty());
    // The wait runs out while the first transfer ends with data: the data is counted, not thrown away
    (void)std::memset(buffer.data(), 0, 3000);
    usb.script.completeOnCancel = 1000;
    ASSERT_EQ(transport.streamReadPayload(buffer.data(), 1000, 3, 0, 0, 20, length), TransportStatus::TIMEOUT);
    ASSERT_EQ(length, 1000u);
    ASSERT_EQ(buffer[0], 0x5A);
    ASSERT_EQ(buffer[999], 0x5A);
    ASSERT_EQ(buffer[1000], 0);
    ASSERT_TRUE(usb.script.queue.empty());
    // The same for a single transfer: the read is complete
    usb.script.completeOnCancel = 52;
    ASSERT_EQ(transport.streamRead(buffer.data(), 1024, 20, length), TransportStatus::OK);
    ASSERT_EQ(length, 52u);
    // The library fails
    usb.script.submitCode = UsbCode::NO_DEVICE;
    ASSERT_EQ(transport.streamRead(buffer.data(), 1024, 50, length), TransportStatus::DISCONNECTED);
    usb.script.submitCode = UsbCode::OK;
    usb.script.eventsCode = UsbCode::OTHER;
    ASSERT_EQ(transport.streamRead(buffer.data(), 1024, 50, length), TransportStatus::ERROR);
    usb.script.eventsCode = UsbCode::OK;
    transport.close();
}

void CameraManagerTester::UsbStreamReset() {
    UsbFixture usb;
    UsbTransport transport;
    transport.setup("01908168", SCRIPTED_USB);
    ASSERT_EQ(transport.open(), TransportStatus::OK);
    // The reset clears no halt: that is a call into the device, kept out of a capture stop
    ASSERT_EQ(transport.streamReset(), TransportStatus::OK);
    ASSERT_TRUE(usb.script.haltsCleared.empty());
    ASSERT_EQ(transport.streamRecover(), TransportStatus::OK);
    const std::vector<U8> halts = {0x81};
    ASSERT_EQ(usb.script.haltsCleared, halts);
    // After a reset a stream read returns at once until the stream is released
    std::vector<U8> buffer(8 * 1024);
    U32 length = 0;
    ASSERT_EQ(transport.streamRead(buffer.data(), 1024, 5000, length), TransportStatus::TIMEOUT);
    transport.setStreamStopping(true);
    ASSERT_EQ(transport.streamRead(buffer.data(), 1024, 5000, length), TransportStatus::TIMEOUT);
    transport.setStreamStopping(false);
    // A stream read in progress with eight transfers queued
    std::atomic<bool> done{false};
    TransportStatus readStatus = TransportStatus::OK;
    usb.script.cancels = 0;
    const U32 eventsBefore = usb.script.eventCalls;
    std::thread reader([&]() {
        U32 got = 0;
        readStatus = transport.streamReadPayload(buffer.data(), 1024, 8, 0, 0, 5000, got);
        done = true;
    });
    for (U32 i = 0; (i < 5000) && (usb.script.eventCalls == eventsBefore); i++) {
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    }
    ASSERT_FALSE(done.load());
    const auto begin = std::chrono::steady_clock::now();
    ASSERT_EQ(transport.streamReset(), TransportStatus::OK);
    const auto real =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begin).count();
    reader.join();
    ASSERT_EQ(readStatus, TransportStatus::TIMEOUT);
    ASSERT_EQ(usb.script.cancels, Cfg::USB_QUEUED_TRANSFERS);
    ASSERT_TRUE(usb.script.queue.empty());
    // Still the one halt cleared by streamRecover()
    ASSERT_EQ(usb.script.haltsCleared.size(), 1u);
    ASSERT_LE(real, static_cast<long>(UsbTransport::RESET_WAIT_MS));
    transport.close();
}

}  // namespace Blackfly
