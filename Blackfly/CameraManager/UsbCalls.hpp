// ======================================================================
// \title  UsbCalls.hpp
// \brief  The libusb calls UsbTransport makes, behind one table of functions
// ======================================================================
#ifndef BLACKFLY_USBCALLS_HPP
#define BLACKFLY_USBCALLS_HPP

#include "Fw/FPrimeBasicTypes.hpp"
#include "Os/Mutex.hpp"

namespace Blackfly {

//! Return codes of the calls: the libusb error codes this component tells apart
namespace UsbCode {
static constexpr I32 OK = 0;
static constexpr I32 NO_DEVICE = -4;
static constexpr I32 TIMEOUT = -7;
static constexpr I32 OTHER = -99;
}  // namespace UsbCode

//! How a queued transfer ended
enum class UsbTransferEnd : U8 { COMPLETED, TIMED_OUT, CANCELLED, NO_DEVICE, FAILED };

//! One queued bulk transfer. The library ends a transfer in whichever thread handles its events, so
//! `actual`, `end` and `pending` are written and read under `lock`.
struct UsbTransfer {
    Os::Mutex* lock;     //!< guards actual, end and pending; set by the owner before the transfer is allocated
    void* impl;          //!< the library's transfer
    U8* buffer;          //!< where the data goes
    U32 length;          //!< bytes asked for
    U32 actual;          //!< bytes received
    UsbTransferEnd end;  //!< how it ended
    bool pending;        //!< submitted and not yet ended
};

//! Table of calls. Handles are opaque.
struct UsbCalls {
    I32 (*init)(void** context);
    void (*exit)(void* context);
    I32 (*getDeviceList)(void* context, void** list, U32* count);
    void (*freeDeviceList)(void* list);
    I32 (*getDeviceIds)(void* list, U32 index, U16* vendor, U16* product);
    I32 (*openDevice)(void* list, U32 index, void** handle);
    void (*closeDevice)(void* handle);
    I32 (*getSerialString)(void* handle, char* text, U32 size);
    U32 (*getSpeed)(void* handle);
    I32 (*claimInterface)(void* handle, U32 interface);
    I32 (*releaseInterface)(void* handle, U32 interface);
    I32 (*bulkTransfer)(void* handle, U8 endpoint, U8* data, U32 length, U32* actual, U32 timeoutMs);
    I32 (*clearHalt)(void* handle, U8 endpoint);
    I32 (*allocTransfer)(void* handle, U8 endpoint, UsbTransfer* transfer);
    void (*freeTransfer)(UsbTransfer* transfer);
    I32 (*submitTransfer)(UsbTransfer* transfer, U8* buffer, U32 length);
    I32 (*cancelTransfer)(UsbTransfer* transfer);
    I32 (*handleEvents)(void* context, U32 timeoutMs);

    //! The table of the libusb 1.0 library
    static const UsbCalls& libusb();
};

}  // namespace Blackfly

#endif
