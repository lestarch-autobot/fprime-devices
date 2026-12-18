// ======================================================================
// \title  GenCpControl.cpp
// \brief  One GenCP control exchange over a CameraTransport, with the control trace
// ======================================================================
#include "Blackfly/CameraManager/GenCpControl.hpp"

#include <cstring>

#include "Fw/Types/Assert.hpp"

namespace Blackfly {

// C++14: a constant used by reference needs a definition
constexpr U32 GenCpControl::PREFIX;
constexpr U16 GenCpControl::READMEM_CMD;
constexpr U16 GenCpControl::WRITEMEM_CMD;
constexpr U16 GenCpControl::PENDING_ACK;
constexpr U16 GenCpControl::FLAG_REQUEST_ACK;
constexpr U32 GenCpControl::HEADER_SIZE;
constexpr U32 GenCpControl::ADDRESS_SIZE;
constexpr U32 GenCpControl::READ_SCD_SIZE;
constexpr U32 GenCpControl::MAX_DATA;

namespace {

ControlStatus::T fromTransport(TransportStatus status) {
    ControlStatus::T result = ControlStatus::IO_ERROR;
    switch (status) {
        case TransportStatus::OK:
            result = ControlStatus::OK;
            break;
        case TransportStatus::TIMEOUT:
            result = ControlStatus::TIMEOUT;
            break;
        case TransportStatus::DISCONNECTED:
            result = ControlStatus::DISCONNECTED;
            break;
        default:
            break;
    }
    return result;
}

}  // namespace

GenCpControl::GenCpControl() : m_transport(nullptr), m_requestId(1), m_pendingSeen(0), m_traceCount(0) {
    (void)std::memset(this->m_trace, 0, sizeof this->m_trace);
    (void)std::memset(this->m_command, 0, sizeof this->m_command);
    (void)std::memset(this->m_ack, 0, sizeof this->m_ack);
}

void GenCpControl::setTransport(CameraTransport* transport) {
    FW_ASSERT(transport != nullptr);
    this->m_transport = transport;
}

U16 GenCpControl::getU16(const U8* bytes) {
    FW_ASSERT(bytes != nullptr);
    return static_cast<U16>(static_cast<U16>(bytes[0]) | static_cast<U16>(static_cast<U16>(bytes[1]) << 8));
}

U32 GenCpControl::getU32(const U8* bytes) {
    FW_ASSERT(bytes != nullptr);
    return static_cast<U32>(bytes[0]) | (static_cast<U32>(bytes[1]) << 8) | (static_cast<U32>(bytes[2]) << 16) |
           (static_cast<U32>(bytes[3]) << 24);
}

U64 GenCpControl::getU64(const U8* bytes) {
    FW_ASSERT(bytes != nullptr);
    return static_cast<U64>(getU32(bytes)) | (static_cast<U64>(getU32(&bytes[4])) << 32);
}

void GenCpControl::putU16(U8* bytes, U16 value) {
    FW_ASSERT(bytes != nullptr);
    bytes[0] = static_cast<U8>(value & 0xFFu);
    bytes[1] = static_cast<U8>((value >> 8) & 0xFFu);
}

void GenCpControl::putU32(U8* bytes, U32 value) {
    FW_ASSERT(bytes != nullptr);
    putU16(bytes, static_cast<U16>(value & 0xFFFFu));
    putU16(&bytes[2], static_cast<U16>((value >> 16) & 0xFFFFu));
}

GenCpControl::Result GenCpControl::readMemory(U32 address, U8* data, U32 count, U32 timeoutMs) {
    FW_ASSERT(data != nullptr);
    FW_ASSERT((count > 0) && (count <= MAX_DATA), static_cast<FwAssertArgType>(count));
    putU32(&this->m_command[HEADER_SIZE], address);
    putU32(&this->m_command[HEADER_SIZE + 4], 0);
    putU16(&this->m_command[HEADER_SIZE + 8], 0);
    putU16(&this->m_command[HEADER_SIZE + 10], static_cast<U16>(count));
    U32 ackLength = 0;
    Result result = this->exchange(READMEM_CMD, READ_SCD_SIZE, address, count, timeoutMs, ackLength);
    if (result.status == ControlStatus::OK) {
        if (ackLength == count) {
            (void)std::memcpy(data, &this->m_ack[HEADER_SIZE], count);
        } else {
            result.status = ControlStatus::MALFORMED;
        }
    }
    this->record(READMEM_CMD, address, count, result, this->m_pendingSeen);
    return result;
}

GenCpControl::Result GenCpControl::writeMemory(U32 address, const U8* data, U32 count, U32 timeoutMs) {
    FW_ASSERT(data != nullptr);
    FW_ASSERT((count > 0) && (count <= MAX_DATA), static_cast<FwAssertArgType>(count));
    putU32(&this->m_command[HEADER_SIZE], address);
    putU32(&this->m_command[HEADER_SIZE + 4], 0);
    (void)std::memcpy(&this->m_command[HEADER_SIZE + ADDRESS_SIZE], data, count);
    U32 ackLength = 0;
    const Result result = this->exchange(WRITEMEM_CMD, ADDRESS_SIZE + count, address, count, timeoutMs, ackLength);
    this->record(WRITEMEM_CMD, address, count, result, this->m_pendingSeen);
    return result;
}

GenCpControl::Result GenCpControl::readU32(U32 address, U32& value, U32 timeoutMs) {
    U8 bytes[4] = {0, 0, 0, 0};
    const Result result = this->readMemory(address, bytes, sizeof bytes, timeoutMs);
    if (result.status == ControlStatus::OK) {
        value = getU32(bytes);
    }
    return result;
}

GenCpControl::Result GenCpControl::writeU32(U32 address, U32 value, U32 timeoutMs) {
    U8 bytes[4] = {0, 0, 0, 0};
    putU32(bytes, value);
    return this->writeMemory(address, bytes, sizeof bytes, timeoutMs);
}

GenCpControl::Result GenCpControl::exchange(U16 command,
                                            U32 commandLength,
                                            U32 address,
                                            U32 dataLength,
                                            U32 timeoutMs,
                                            U32& ackLength) {
    FW_ASSERT(this->m_transport != nullptr);
    (void)address;
    (void)dataLength;
    Result result = {ControlStatus::OK, 0, 0};
    const U16 requestId = this->m_requestId;
    // The request ID goes from 1 to 65535 and then to 1 again
    this->m_requestId = (requestId == 0xFFFFu) ? static_cast<U16>(1) : static_cast<U16>(requestId + 1);
    putU32(&this->m_command[0], PREFIX);
    putU16(&this->m_command[4], FLAG_REQUEST_ACK);
    putU16(&this->m_command[6], command);
    putU16(&this->m_command[8], static_cast<U16>(commandLength));
    putU16(&this->m_command[10], requestId);
    const TransportStatus written = this->m_transport->controlWrite(this->m_command, HEADER_SIZE + commandLength);
    if (written != TransportStatus::OK) {
        result.status = fromTransport(written);
        this->m_pendingSeen = 0;
        return result;
    }
    const U32 limitMs = FW_MIN(timeoutMs, Cfg::ACK_WAIT_MAX_MS);
    U32 pending = 0;
    U32 ignored = 0;
    bool done = false;
    // Each pass reads one acknowledgement: at most every pending and ignored one, and the last
    for (U32 pass = 0; (pass <= (Cfg::MAX_PENDING_ACKS + Cfg::MAX_IGNORED_ACKS)) && (not done); pass++) {
        if (result.waitedMs >= limitMs) {
            result.status = ControlStatus::TIMEOUT;
            break;
        }
        U32 length = 0;
        U32 waited = 0;
        const TransportStatus read = this->m_transport->controlRead(this->m_ack, sizeof this->m_ack,
                                                                    limitMs - result.waitedMs, length, waited);
        result.waitedMs += FW_MIN(waited, limitMs - result.waitedMs);
        if (read != TransportStatus::OK) {
            result.status = fromTransport(read);
            break;
        }
        const bool matches = (length >= HEADER_SIZE) && (length <= sizeof this->m_ack) &&
                             (getU32(&this->m_ack[0]) == PREFIX) && (getU16(&this->m_ack[10]) == requestId);
        const U16 ackCommand = matches ? getU16(&this->m_ack[6]) : static_cast<U16>(0);
        if (matches && (ackCommand == PENDING_ACK)) {
            pending++;
            if (pending > Cfg::MAX_PENDING_ACKS) {
                result.status = ControlStatus::MALFORMED;
                done = true;
            }
        } else if (matches && (ackCommand == static_cast<U16>(command + 1))) {
            result.gencpStatus = getU16(&this->m_ack[4]);
            ackLength = getU16(&this->m_ack[8]);
            if (result.gencpStatus != 0) {
                result.status = ControlStatus::REFUSED;
            } else if ((HEADER_SIZE + ackLength) != length) {
                result.status = ControlStatus::MALFORMED;
            } else {
                result.status = ControlStatus::OK;
            }
            done = true;
        } else {
            ignored++;
            if (ignored > Cfg::MAX_IGNORED_ACKS) {
                result.status = ControlStatus::MALFORMED;
                done = true;
            }
        }
    }
    if ((not done) && (result.status == ControlStatus::OK)) {
        // Every pass was used and none completed the exchange
        result.status = ControlStatus::MALFORMED;
    }
    this->m_pendingSeen = pending;
    return result;
}

void GenCpControl::record(U16 command, U32 address, U32 dataLength, const Result& result, U32 pendingAcks) {
    if (this->m_traceCount < Cfg::CONTROL_TRACE_CAPACITY) {
        TraceEntry& entry = this->m_trace[this->m_traceCount];
        entry.address = address;
        entry.command = command;
        entry.gencpStatus = result.gencpStatus;
        entry.length = static_cast<U16>(dataLength);
        entry.waitedMs = static_cast<U16>(FW_MIN(result.waitedMs, 0xFFFFu));
        entry.status = static_cast<U8>(result.status);
        entry.pendingAcks = static_cast<U8>(FW_MIN(pendingAcks, 0xFFu));
        this->m_traceCount++;
    }
}

void GenCpControl::clearTrace() {
    this->m_traceCount = 0;
}

U32 GenCpControl::traceCount() const {
    return this->m_traceCount;
}

const GenCpControl::TraceEntry& GenCpControl::traceEntry(U32 index) const {
    FW_ASSERT(index < this->m_traceCount, static_cast<FwAssertArgType>(index));
    return this->m_trace[index];
}

U16 GenCpControl::nextRequestId() const {
    return this->m_requestId;
}

void GenCpControl::setNextRequestId(U16 requestId) {
    this->m_requestId = (requestId == 0) ? static_cast<U16>(1) : requestId;
}

}  // namespace Blackfly
