// ======================================================================
// \title  UsbTransport.cpp
// \brief  CameraTransport over USB3 bulk endpoints, through the UsbCalls table
// ======================================================================
#include "Blackfly/CameraManager/UsbTransport.hpp"
#include "Fw/Types/ExternalString.hpp"

#include <cstring>

#include "Fw/Types/Assert.hpp"
#include "Os/RawTime.hpp"
#include "Os/Task.hpp"

namespace Blackfly {

// C++14: a constant used by reference needs a definition
constexpr U16 UsbTransport::VENDOR_ID;
constexpr U16 UsbTransport::PRODUCT_ID;
constexpr U8 UsbTransport::CONTROL_OUT;
constexpr U8 UsbTransport::CONTROL_IN;
constexpr U8 UsbTransport::STREAM_IN;
constexpr U32 UsbTransport::INTERFACE_COUNT;
constexpr U32 UsbTransport::MAX_DEVICES;
constexpr U32 UsbTransport::EVENT_SLICE_MS;
constexpr U32 UsbTransport::DRAIN_SLICES;
constexpr U32 UsbTransport::RESET_WAIT_MS;
constexpr U32 UsbTransport::CONTROL_WRITE_MS;
constexpr U32 UsbTransport::INFO_SIZE;

UsbTransport::UsbTransport()
    : m_calls(nullptr),
      m_context(nullptr),
      m_handle(nullptr),
      m_transfersAllocated(0),
      m_abort(false),
      m_streamBusy(false) {
    (void)std::memset(this->m_serial, 0, sizeof this->m_serial);
    (void)std::memset(this->m_info, 0, sizeof this->m_info);
    (void)std::memset(this->m_transfers, 0, sizeof this->m_transfers);
}

UsbTransport::~UsbTransport() {
    this->close();
    if ((this->m_calls != nullptr) && (this->m_context != nullptr)) {
        this->m_calls->exit(this->m_context);
        this->m_context = nullptr;
    }
}

void UsbTransport::setup(const char* serial, const UsbCalls& calls) {
    FW_ASSERT(serial != nullptr);
    FW_ASSERT(std::strlen(serial) < sizeof this->m_serial);
    (void)std::strncpy(this->m_serial, serial, sizeof this->m_serial - 1);
    this->m_calls = &calls;
}

TransportStatus UsbTransport::fromCode(I32 code) {
    TransportStatus status = TransportStatus::ERROR;
    if (code == UsbCode::OK) {
        status = TransportStatus::OK;
    } else if (code == UsbCode::TIMEOUT) {
        status = TransportStatus::TIMEOUT;
    } else if (code == UsbCode::NO_DEVICE) {
        status = TransportStatus::DISCONNECTED;
    } else {
        // every other code is an error
    }
    return status;
}

TransportStatus UsbTransport::open() {
    FW_ASSERT(this->m_calls != nullptr);
    this->close();
    if (this->m_context == nullptr) {
        if (this->m_calls->init(&this->m_context) != UsbCode::OK) {
            this->m_context = nullptr;
            return TransportStatus::ERROR;
        }
    }
    void* list = nullptr;
    U32 count = 0;
    if (this->m_calls->getDeviceList(this->m_context, &list, &count) != UsbCode::OK) {
        return TransportStatus::ERROR;
    }
    void* found = nullptr;
    for (U32 i = 0; (i < FW_MIN(count, MAX_DEVICES)) && (found == nullptr); i++) {
        U16 vendor = 0;
        U16 product = 0;
        void* handle = nullptr;
        if ((this->m_calls->getDeviceIds(list, i, &vendor, &product) == UsbCode::OK) && (vendor == VENDOR_ID) &&
            (product == PRODUCT_ID) && (this->m_calls->openDevice(list, i, &handle) == UsbCode::OK)) {
            char serial[Cfg::DEVICE_NAME_SIZE];
            (void)std::memset(serial, 0, sizeof serial);
            if ((this->m_calls->getSerialString(handle, serial, sizeof serial - 1) == UsbCode::OK) &&
                (std::strncmp(serial, this->m_serial, sizeof serial) == 0)) {
                found = handle;
            } else {
                this->m_calls->closeDevice(handle);
            }
        }
    }
    this->m_calls->freeDeviceList(list);
    if (found == nullptr) {
        return TransportStatus::ERROR;
    }
    this->m_handle = found;
    bool ok = true;
    U32 claimed = 0;
    for (U32 i = 0; (i < INTERFACE_COUNT) && ok; i++) {
        ok = this->m_calls->claimInterface(found, i) == UsbCode::OK;
        if (ok) {
            claimed++;
        }
    }
    for (U32 i = 0; (i < Cfg::USB_QUEUED_TRANSFERS) && ok; i++) {
        this->m_transfers[i].lock = &this->m_transferLock;
        ok = this->m_calls->allocTransfer(found, STREAM_IN, &this->m_transfers[i]) == UsbCode::OK;
        if (ok) {
            this->m_transfers[i].pending = false;
            this->m_transfersAllocated++;
        }
    }
    if (not ok) {
        for (U32 i = 0; i < claimed; i++) {
            (void)this->m_calls->releaseInterface(found, i);
        }
        // close() frees the transfers and the handle; the interfaces were released above
        for (U32 i = 0; i < this->m_transfersAllocated; i++) {
            this->m_calls->freeTransfer(&this->m_transfers[i]);
        }
        this->m_transfersAllocated = 0;
        this->m_calls->closeDevice(found);
        this->m_handle = nullptr;
        return TransportStatus::ERROR;
    }
    this->m_lock.lock();
    this->m_abort = false;
    this->m_streamBusy = false;
    this->m_lock.unLock();
    Fw::ExternalString info(this->m_info, sizeof this->m_info);
    (void)info.format("USB3 %s speed %u", this->m_serial, static_cast<unsigned>(this->m_calls->getSpeed(found)));
    return TransportStatus::OK;
}

void UsbTransport::close() {
    if (this->m_handle != nullptr) {
        FW_ASSERT(this->m_calls != nullptr);
        for (U32 i = 0; i < this->m_transfersAllocated; i++) {
            this->m_calls->freeTransfer(&this->m_transfers[i]);
        }
        this->m_transfersAllocated = 0;
        for (U32 i = 0; i < INTERFACE_COUNT; i++) {
            (void)this->m_calls->releaseInterface(this->m_handle, i);
        }
        this->m_calls->closeDevice(this->m_handle);
        this->m_handle = nullptr;
    }
}

bool UsbTransport::isOpen() const {
    return this->m_handle != nullptr;
}

const char* UsbTransport::info() const {
    return this->m_info;
}

TransportStatus UsbTransport::controlWrite(const U8* bytes, U32 length) {
    FW_ASSERT(bytes != nullptr);
    if (this->m_handle == nullptr) {
        return TransportStatus::ERROR;
    }
    U8 copy[Cfg::CONTROL_TRANSFER_MAX];
    if (length > sizeof copy) {
        return TransportStatus::ERROR;
    }
    (void)std::memcpy(copy, bytes, length);
    U32 actual = 0;
    TransportStatus status =
        fromCode(this->m_calls->bulkTransfer(this->m_handle, CONTROL_OUT, copy, length, &actual, CONTROL_WRITE_MS));
    if ((status == TransportStatus::OK) && (actual != length)) {
        status = TransportStatus::ERROR;
    }
    return status;
}

TransportStatus UsbTransport::controlRead(U8* buffer, U32 capacity, U32 timeoutMs, U32& length, U32& waitedMs) {
    FW_ASSERT(buffer != nullptr);
    waitedMs = 0;
    if (this->m_handle == nullptr) {
        return TransportStatus::ERROR;
    }
    if (timeoutMs == 0) {
        // The library takes a zero time limit as no limit
        return TransportStatus::TIMEOUT;
    }
    U32 actual = 0;
    Os::RawTime before;
    Os::RawTime after;
    const Os::RawTime::Status beforeStatus = before.now();
    const TransportStatus status =
        fromCode(this->m_calls->bulkTransfer(this->m_handle, CONTROL_IN, buffer, capacity, &actual, timeoutMs));
    const Os::RawTime::Status afterStatus = after.now();
    // The time waited is reported on every outcome: the callers' time limits count answered reads too
    U32 elapsedUs = 0;
    if ((beforeStatus != Os::RawTime::OP_OK) || (afterStatus != Os::RawTime::OP_OK) ||
        (after.getDiffUsec(before, elapsedUs) != Os::RawTime::OP_OK)) {
        // No clock: charge the whole time limit
        elapsedUs = timeoutMs * 1000u;
    }
    waitedMs = FW_MIN(elapsedUs / 1000u, timeoutMs);
    if (status == TransportStatus::OK) {
        length = actual;
    } else if (status == TransportStatus::TIMEOUT) {
        waitedMs = timeoutMs;
    } else {
        // an error or a disconnect: the measured time stands
    }
    return status;
}

bool UsbTransport::aborted() {
    this->m_lock.lock();
    const bool abort = this->m_abort;
    this->m_lock.unLock();
    return abort;
}

bool UsbTransport::ended(U32 index, UsbTransferEnd& end, U32& actual) {
    FW_ASSERT(index < Cfg::USB_QUEUED_TRANSFERS, static_cast<FwAssertArgType>(index));
    const UsbTransfer& transfer = this->m_transfers[index];
    this->m_transferLock.lock();
    const bool done = not transfer.pending;
    end = transfer.end;
    actual = transfer.actual;
    this->m_transferLock.unLock();
    return done;
}

bool UsbTransport::drain() {
    bool pending = false;
    UsbTransferEnd end = UsbTransferEnd::FAILED;
    U32 actual = 0;
    for (U32 i = 0; i < Cfg::USB_QUEUED_TRANSFERS; i++) {
        if (not this->ended(i, end, actual)) {
            // A transfer that ended in the meantime refuses the cancel: its data is counted by the caller
            (void)this->m_calls->cancelTransfer(&this->m_transfers[i]);
            pending = true;
        }
    }
    for (U32 slice = 0; (slice < DRAIN_SLICES) && pending; slice++) {
        // The result is not used: the loop ends on the transfers' own state
        (void)this->m_calls->handleEvents(this->m_context, EVENT_SLICE_MS);
        pending = false;
        for (U32 i = 0; i < Cfg::USB_QUEUED_TRANSFERS; i++) {
            pending = (not this->ended(i, end, actual)) || pending;
        }
    }
    return not pending;
}

TransportStatus
UsbTransport::runStream(U8* buffer, U32 transferSize, U32 count, U32 final1, U32 final2, U32 timeoutMs, U32& length) {
    FW_ASSERT(buffer != nullptr);
    length = 0;
    if ((this->m_handle == nullptr) || (this->m_transfersAllocated != Cfg::USB_QUEUED_TRANSFERS)) {
        return TransportStatus::ERROR;
    }
    this->m_lock.lock();
    this->m_streamBusy = true;
    this->m_lock.unLock();
    // Transfers in order: count of transferSize, then final1 and final2 when not zero
    const U32 total = count + ((final1 > 0) ? 1u : 0u) + ((final2 > 0) ? 1u : 0u);
    U32 submitted = 0;  // transfers handed to the library
    U32 consumed = 0;   // transfers whose data was counted, in order
    U32 offset = 0;     // buffer offset of the next transfer to submit
    U32 idleMs = 0;     // time with no transfer ended
    TransportStatus status = TransportStatus::OK;
    bool ended = false;
    const U32 maxPasses = (total + 1) * ((timeoutMs / EVENT_SLICE_MS) + 2);
    for (U32 pass = 0; (pass < maxPasses) && (consumed < total) && (status == TransportStatus::OK) && (not ended);
         pass++) {
        // Queue as many transfers as the window holds
        for (U32 q = submitted - consumed;
             (q < Cfg::USB_QUEUED_TRANSFERS) && (submitted < total) && (status == TransportStatus::OK); q++) {
            const U32 size =
                (submitted < count) ? transferSize : (((submitted == count) && (final1 > 0)) ? final1 : final2);
            status = fromCode(this->m_calls->submitTransfer(&this->m_transfers[submitted % Cfg::USB_QUEUED_TRANSFERS],
                                                            &buffer[offset], size));
            if (status == TransportStatus::OK) {
                offset += size;
                submitted++;
            }
        }
        if (status != TransportStatus::OK) {
            break;
        }
        if (this->aborted()) {
            status = TransportStatus::TIMEOUT;
            break;
        }
        const TransportStatus events = fromCode(this->m_calls->handleEvents(this->m_context, EVENT_SLICE_MS));
        if ((events != TransportStatus::OK) && (events != TransportStatus::TIMEOUT)) {
            status = events;
            break;
        }
        // Count the transfers that ended, in order
        bool progress = false;
        for (U32 q = consumed; (q < submitted) && (status == TransportStatus::OK) && (not ended); q++) {
            const U32 index = q % Cfg::USB_QUEUED_TRANSFERS;
            UsbTransferEnd end = UsbTransferEnd::FAILED;
            U32 actual = 0;
            if (not this->ended(index, end, actual)) {
                break;
            }
            progress = true;
            const U32 asked = this->m_transfers[index].length;
            switch (end) {
                case UsbTransferEnd::COMPLETED:
                    length += FW_MIN(actual, asked);
                    consumed++;
                    // A short transfer ends the read early
                    ended = actual < asked;
                    break;
                case UsbTransferEnd::TIMED_OUT:
                case UsbTransferEnd::CANCELLED:
                    status = TransportStatus::TIMEOUT;
                    break;
                case UsbTransferEnd::NO_DEVICE:
                    status = TransportStatus::DISCONNECTED;
                    break;
                default:
                    status = TransportStatus::ERROR;
                    break;
            }
        }
        if (progress) {
            idleMs = 0;
        } else {
            idleMs += EVENT_SLICE_MS;
            if (idleMs >= timeoutMs) {
                status = TransportStatus::TIMEOUT;
            }
        }
    }
    if ((status == TransportStatus::OK) && (consumed < total) && (not ended)) {
        status = TransportStatus::TIMEOUT;
    }
    const bool drained = this->drain();
    // A transfer can end with data while its cancel is in flight: that data was received and is counted,
    // in order, so a frame part is never thrown away by a wait that ran out
    bool more = drained && ((status == TransportStatus::TIMEOUT) || (status == TransportStatus::OK)) && (not ended);
    bool cut = false;  // a transfer was cancelled with part of its data: the wait did run out
    for (U32 q = consumed; (q < submitted) && more; q++) {
        const U32 index = q % Cfg::USB_QUEUED_TRANSFERS;
        UsbTransferEnd end = UsbTransferEnd::FAILED;
        U32 actual = 0;
        (void)this->ended(index, end, actual);  // drained: every transfer has ended
        const U32 asked = this->m_transfers[index].length;
        const bool data = (end == UsbTransferEnd::COMPLETED) ||
                          (((end == UsbTransferEnd::CANCELLED) || (end == UsbTransferEnd::TIMED_OUT)) && (actual > 0));
        more = data;
        if (data) {
            length += FW_MIN(actual, asked);
            consumed++;
            cut = (end != UsbTransferEnd::COMPLETED) && (actual < asked);
            ended = (not cut) && (actual < asked);
            more = (not cut) && (not ended);
        }
    }
    if (not drained) {
        status = TransportStatus::ERROR;
    } else if ((status == TransportStatus::TIMEOUT) && (not cut) && ((consumed >= total) || ended)) {
        // Everything asked for arrived after all
        status = TransportStatus::OK;
    } else {
        // the status stands
    }
    this->m_lock.lock();
    this->m_streamBusy = false;
    this->m_lock.unLock();
    return status;
}

TransportStatus UsbTransport::streamRead(U8* buffer, U32 capacity, U32 timeoutMs, U32& length) {
    return this->runStream(buffer, capacity, 1, 0, 0, timeoutMs, length);
}

TransportStatus UsbTransport::streamReadPayload(U8* buffer,
                                                U32 transferSize,
                                                U32 count,
                                                U32 final1,
                                                U32 final2,
                                                U32 timeoutMs,
                                                U32& length) {
    return this->runStream(buffer, transferSize, count, final1, final2, timeoutMs, length);
}

TransportStatus UsbTransport::streamReset() {
    if (this->m_handle == nullptr) {
        return TransportStatus::ERROR;
    }
    this->m_lock.lock();
    this->m_abort = true;
    bool busy = this->m_streamBusy;
    this->m_lock.unLock();
    // The stream read cancels its transfers itself: wait for it to end
    Os::RawTime begin;
    bool clock = begin.now() == Os::RawTime::OP_OK;
    for (U32 pass = 0; (pass < RESET_WAIT_MS) && busy && clock; pass++) {
        (void)Os::Task::delay(Fw::TimeInterval(0, 1000));
        this->m_lock.lock();
        busy = this->m_streamBusy;
        this->m_lock.unLock();
        Os::RawTime now;
        U32 elapsedUs = 0;
        clock = (now.now() == Os::RawTime::OP_OK) && (now.getDiffUsec(begin, elapsedUs) == Os::RawTime::OP_OK) &&
                (elapsedUs < (RESET_WAIT_MS * 1000u));
    }
    return busy ? TransportStatus::TIMEOUT : TransportStatus::OK;
}

TransportStatus UsbTransport::streamRecover() {
    if (this->m_handle == nullptr) {
        return TransportStatus::ERROR;
    }
    return fromCode(this->m_calls->clearHalt(this->m_handle, STREAM_IN));
}

void UsbTransport::setStreamStopping(bool stopping) {
    if (not stopping) {
        this->m_lock.lock();
        this->m_abort = false;
        this->m_lock.unLock();
    }
}

}  // namespace Blackfly
