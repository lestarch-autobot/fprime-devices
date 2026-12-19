// ======================================================================
// \title  ScriptedTransport.cpp
// \brief  CameraTransport of the unit tests
// ======================================================================
#include "ScriptedTransport.hpp"

#include <chrono>
#include <cstring>
#include <thread>

#include "Blackfly/CameraManager/GenCpControl.hpp"

namespace Blackfly {

ScriptedTransport::ScriptedTransport()
    : openStatus(TransportStatus::OK),
      answerDelayMs(0),
      holdStream(false),
      holdOpen(false),
      holdRecover(false),
      openHoldMs(0),
      opensReturned(0),
      recoverCalls(0),
      writesAtOpen(0),
      lost(false),
      openCalls(0),
      closeCalls(0),
      resetCalls(0),
      controlWrites(0),
      controlReads(0),
      maxExchangeWaitMs(0),
      lastRequestId(0),
      m_open(false),
      m_stopping(false),
      m_aborted(false),
      emptyStreamWaits(0),
      m_silent(false),
      m_delayMs(0),
      m_readStatus(TransportStatus::OK) {}

std::vector<std::chrono::steady_clock::time_point> ScriptedTransport::openTimes() {
    std::lock_guard<std::mutex> guard(this->m_lock);
    return this->m_openTimes;
}

TransportStatus ScriptedTransport::open() {
    {
        std::lock_guard<std::mutex> guard(this->m_lock);
        this->openCalls++;
        this->m_openTimes.push_back(std::chrono::steady_clock::now());
    }
    if (this->openHoldMs > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(this->openHoldMs.load()));
    }
    while (this->holdOpen) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    std::lock_guard<std::mutex> guard(this->m_lock);
    if (this->openStatus == TransportStatus::OK) {
        this->m_open = true;
        this->m_aborted = false;
    }
    this->writesAtOpen = this->controlWrites;
    this->opensReturned++;
    return this->openStatus;
}

TransportStatus ScriptedTransport::streamRecover() {
    this->recoverCalls++;
    while (this->holdRecover) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return TransportStatus::OK;
}

void ScriptedTransport::close() {
    std::lock_guard<std::mutex> guard(this->m_lock);
    this->closeCalls++;
    this->m_open = false;
}

bool ScriptedTransport::isOpen() const {
    return this->m_open;
}

const char* ScriptedTransport::info() const {
    return "scripted";
}

void ScriptedTransport::setRegister(U32 address, U32 value) {
    U8 bytes[4];
    GenCpControl::putU32(bytes, value);
    this->setBytes(address, bytes, 4);
}

void ScriptedTransport::setBytes(U32 address, const U8* bytes, U32 count) {
    std::lock_guard<std::mutex> guard(this->m_lock);
    for (U32 i = 0; i < count; i++) {
        this->m_memory[address + i] = bytes[i];
    }
}

void ScriptedTransport::setString(U32 address, const char* text, U32 size) {
    std::vector<U8> bytes(size, 0);
    (void)std::strncpy(reinterpret_cast<char*>(bytes.data()), text, size - 1);
    this->setBytes(address, bytes.data(), size);
}

U32 ScriptedTransport::getRegister(U32 address) {
    std::lock_guard<std::mutex> guard(this->m_lock);
    U8 bytes[4];
    for (U32 i = 0; i < 4; i++) {
        bytes[i] = this->m_memory.count(address + i) ? this->m_memory[address + i] : 0;
    }
    return GenCpControl::getU32(bytes);
}

void ScriptedTransport::answer(U32 address, const Answer& answer) {
    std::lock_guard<std::mutex> guard(this->m_lock);
    this->m_answers[address] = answer;
}

void ScriptedTransport::clearAnswers() {
    std::lock_guard<std::mutex> guard(this->m_lock);
    this->m_answers.clear();
}

std::vector<ScriptedTransport::Write> ScriptedTransport::writes() {
    std::lock_guard<std::mutex> guard(this->m_lock);
    return this->m_writes;
}

void ScriptedTransport::clearWrites() {
    std::lock_guard<std::mutex> guard(this->m_lock);
    this->m_writes.clear();
}

U32 ScriptedTransport::writeCount(U32 address) {
    std::lock_guard<std::mutex> guard(this->m_lock);
    U32 count = 0;
    for (const Write& write : this->m_writes) {
        count += (write.address == address) ? 1 : 0;
    }
    return count;
}

I32 ScriptedTransport::firstWriteIndex(U32 address) {
    std::lock_guard<std::mutex> guard(this->m_lock);
    for (FwSizeType i = 0; i < this->m_writes.size(); i++) {
        if (this->m_writes[i].address == address) {
            return static_cast<I32>(i);
        }
    }
    return -1;
}

TransportStatus ScriptedTransport::controlWrite(const U8* bytes, U32 length) {
    if (this->onControl) {
        this->onControl();
    }
    if (this->writeDelayMs > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(this->writeDelayMs));
    }
    std::lock_guard<std::mutex> guard(this->m_lock);
    this->controlWrites++;
    if (this->lost) {
        return TransportStatus::DISCONNECTED;
    }
    if (not this->m_open) {
        return TransportStatus::ERROR;
    }
    this->m_acks.clear();
    const U16 command = GenCpControl::getU16(&bytes[6]);
    const U16 requestId = GenCpControl::getU16(&bytes[10]);
    const U32 address = GenCpControl::getU32(&bytes[12]);
    this->lastRequestId = requestId;
    Answer answer;
    if (this->m_answers.count(address)) {
        answer = this->m_answers[address];
    }
    this->m_silent = answer.silent;
    this->m_delayMs = (answer.delayMs != 0) ? answer.delayMs : this->answerDelayMs;
    this->m_readStatus = answer.readStatus;
    auto header = [&](U16 status, U16 ackCommand, U16 size, U16 id) {
        std::vector<U8> ack(GenCpControl::HEADER_SIZE + size, 0);
        GenCpControl::putU32(&ack[0], GenCpControl::PREFIX);
        GenCpControl::putU16(&ack[4], status);
        GenCpControl::putU16(&ack[6], ackCommand);
        GenCpControl::putU16(&ack[8], size);
        GenCpControl::putU16(&ack[10], id);
        return ack;
    };
    for (U32 i = 0; i < answer.strayAcks; i++) {
        // A stray carries a refusal: taking it as the answer shows as a refused exchange
        std::vector<U8> stray = header(0x8006, static_cast<U16>(command + ((answer.strayKind == 1) ? 3 : 1)), 0,
                                       static_cast<U16>(requestId + ((answer.strayKind == 0) ? 7 : 0)));
        if (answer.strayKind == 2) {
            GenCpControl::putU32(&stray[0], 0x45563355u);
        }
        this->m_acks.push_back(stray);
    }
    for (U32 i = 0; i < answer.pendingAcks; i++) {
        std::vector<U8> pending = header(0, GenCpControl::PENDING_ACK, 4, requestId);
        this->m_acks.push_back(pending);
    }
    if (command == GenCpControl::READMEM_CMD) {
        const U16 count = GenCpControl::getU16(&bytes[22]);
        std::vector<U8> ack = header(answer.gencpStatus, static_cast<U16>(command + 1),
                                     (answer.gencpStatus == 0) ? count : static_cast<U16>(0), requestId);
        for (U32 i = 0; (i < count) && (answer.gencpStatus == 0); i++) {
            ack[GenCpControl::HEADER_SIZE + i] = this->m_memory.count(address + i) ? this->m_memory[address + i] : 0;
        }
        this->m_acks.push_back(ack);
    } else {
        const U32 count = length - GenCpControl::HEADER_SIZE - GenCpControl::ADDRESS_SIZE;
        Write write = {address, (count >= 4) ? GenCpControl::getU32(&bytes[20]) : 0, requestId};
        this->m_writes.push_back(write);
        if (answer.gencpStatus == 0) {
            for (U32 i = 0; i < count; i++) {
                this->m_memory[address + i] = bytes[20 + i];
            }
        }
        std::vector<U8> ack = header(answer.gencpStatus, static_cast<U16>(command + 1), 0, requestId);
        if (answer.gencpStatus == 0) {
            ack.resize(GenCpControl::HEADER_SIZE + 4, 0);
            GenCpControl::putU16(&ack[8], 4);
        }
        this->m_acks.push_back(ack);
    }
    return TransportStatus::OK;
}

TransportStatus ScriptedTransport::controlRead(U8* buffer, U32 capacity, U32 timeoutMs, U32& length, U32& waitedMs) {
    std::lock_guard<std::mutex> guard(this->m_lock);
    this->controlReads++;
    if (this->m_readStatus != TransportStatus::OK) {
        waitedMs = 0;
        return this->m_readStatus;
    }
    // The wait is reported, not slept: the tests run in no time
    if (this->m_silent || this->m_acks.empty() || (this->m_delayMs > timeoutMs)) {
        waitedMs = timeoutMs;
        this->maxExchangeWaitMs = (waitedMs > this->maxExchangeWaitMs) ? waitedMs : this->maxExchangeWaitMs;
        this->totalWaitMs += waitedMs;
        return TransportStatus::TIMEOUT;
    }
    const std::vector<U8> ack = this->m_acks.front();
    this->m_acks.erase(this->m_acks.begin());
    length = static_cast<U32>(ack.size() < capacity ? ack.size() : capacity);
    (void)std::memcpy(buffer, ack.data(), length);
    waitedMs = this->m_delayMs;
    this->totalWaitMs += waitedMs;
    this->maxExchangeWaitMs = (waitedMs > this->maxExchangeWaitMs) ? waitedMs : this->maxExchangeWaitMs;
    return TransportStatus::OK;
}

void ScriptedTransport::queueStream(const std::vector<U8>& transfer) {
    std::lock_guard<std::mutex> guard(this->m_lock);
    this->m_stream.push_back({TransportStatus::OK, transfer});
}

void ScriptedTransport::queueStreams(const std::vector<std::vector<U8>>& transfers) {
    std::vector<StreamItem> items;
    for (const std::vector<U8>& transfer : transfers) {
        items.push_back({TransportStatus::OK, transfer});
    }
    // All at once: the reader never finds the queue empty between the transfers of a frame
    std::lock_guard<std::mutex> guard(this->m_lock);
    for (StreamItem& item : items) {
        this->m_stream.push_back(std::move(item));
    }
}

void ScriptedTransport::queueStreamStatus(TransportStatus status) {
    std::lock_guard<std::mutex> guard(this->m_lock);
    this->m_stream.push_back({status, {}});
}

FwSizeType ScriptedTransport::streamQueued() {
    std::lock_guard<std::mutex> guard(this->m_lock);
    return this->m_stream.size();
}

bool ScriptedTransport::takeStream(StreamItem& item, U32 timeoutMs) {
    // An empty queue is a wait with no data: a short real sleep stands for the time limit
    (void)timeoutMs;
    // holdStream models a read that does not return: bounded at 20 s so that a test cannot hang
    for (U32 i = 0; (i < 2) || (this->holdStream && (i < 100000)); i++) {
        {
            std::lock_guard<std::mutex> guard(this->m_lock);
            if (this->m_aborted && (not this->holdStream)) {
                return false;
            }
            if ((not this->m_stream.empty()) && (not this->holdStream)) {
                item = this->m_stream.front();
                this->m_stream.erase(this->m_stream.begin());
                return true;
            }
        }
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    }
    std::lock_guard<std::mutex> guard(this->m_lock);
    this->emptyStreamWaits++;
    return false;
}

TransportStatus ScriptedTransport::streamRead(U8* buffer, U32 capacity, U32 timeoutMs, U32& length) {
    StreamItem item;
    if (not this->takeStream(item, timeoutMs)) {
        return TransportStatus::TIMEOUT;
    }
    if (item.status != TransportStatus::OK) {
        return item.status;
    }
    length = static_cast<U32>(item.bytes.size() < capacity ? item.bytes.size() : capacity);
    (void)std::memcpy(buffer, item.bytes.data(), length);
    return TransportStatus::OK;
}

TransportStatus ScriptedTransport::streamReadPayload(U8* buffer,
                                                     U32 transferSize,
                                                     U32 count,
                                                     U32 final1,
                                                     U32 final2,
                                                     U32 timeoutMs,
                                                     U32& length) {
    length = 0;
    for (U32 i = 0; i < (count + 2); i++) {
        const U32 expected = (i < count) ? transferSize : ((i == count) ? final1 : final2);
        if (expected == 0) {
            continue;
        }
        StreamItem item;
        // The time limit of a payload read is 50 waits: each empty look is one of them
        bool got = false;
        for (U32 wait = 0; (wait < (timeoutMs / 100)) && (not got); wait++) {
            got = this->takeStream(item, 100);
            std::lock_guard<std::mutex> guard(this->m_lock);
            if (this->m_aborted) {
                break;
            }
        }
        if (not got) {
            return TransportStatus::TIMEOUT;
        }
        if (item.status != TransportStatus::OK) {
            return item.status;
        }
        const U32 size = static_cast<U32>(item.bytes.size() < expected ? item.bytes.size() : expected);
        (void)std::memcpy(&buffer[length], item.bytes.data(), size);
        length += size;
        if (size < expected) {
            break;
        }
    }
    return TransportStatus::OK;
}

TransportStatus ScriptedTransport::streamReset() {
    if (this->resetDelayMs > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(this->resetDelayMs));
    }
    std::lock_guard<std::mutex> guard(this->m_lock);
    this->resetCalls++;
    this->m_aborted = true;
    this->m_stream.clear();
    return TransportStatus::OK;
}

void ScriptedTransport::setStreamStopping(bool stopping) {
    std::lock_guard<std::mutex> guard(this->m_lock);
    this->m_stopping = stopping;
    if (not stopping) {
        this->m_aborted = false;
    }
}

}  // namespace Blackfly
