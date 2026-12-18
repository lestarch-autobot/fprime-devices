// ======================================================================
// \title  UsbCallsLibusb.cpp
// \brief  The UsbCalls table bound to libusb 1.0. No logic of its own: covered on a camera.
// ======================================================================
#include <libusb-1.0/libusb.h>

#include "Blackfly/CameraManager/UsbCalls.hpp"

namespace Blackfly {

namespace {

I32 code(int rc) {
    I32 result = UsbCode::OTHER;
    if (rc >= 0) {
        result = UsbCode::OK;
    } else if (rc == LIBUSB_ERROR_TIMEOUT) {
        result = UsbCode::TIMEOUT;
    } else if (rc == LIBUSB_ERROR_NO_DEVICE) {
        result = UsbCode::NO_DEVICE;
    } else {
        // every other library error is one code
    }
    return result;
}

I32 usbInit(void** context) {
    libusb_context* ctx = nullptr;
    const int rc = libusb_init(&ctx);
    *context = ctx;
    return code(rc);
}

void usbExit(void* context) {
    libusb_exit(static_cast<libusb_context*>(context));
}

I32 usbGetDeviceList(void* context, void** list, U32* count) {
    libusb_device** devices = nullptr;
    const ssize_t n = libusb_get_device_list(static_cast<libusb_context*>(context), &devices);
    *list = devices;
    *count = (n > 0) ? static_cast<U32>(n) : 0;
    return (n >= 0) ? UsbCode::OK : UsbCode::OTHER;
}

void usbFreeDeviceList(void* list) {
    libusb_free_device_list(static_cast<libusb_device**>(list), 1);
}

I32 usbGetDeviceIds(void* list, U32 index, U16* vendor, U16* product) {
    struct libusb_device_descriptor descriptor;
    const int rc = libusb_get_device_descriptor(static_cast<libusb_device**>(list)[index], &descriptor);
    if (rc == 0) {
        *vendor = descriptor.idVendor;
        *product = descriptor.idProduct;
    }
    return code(rc);
}

I32 usbOpenDevice(void* list, U32 index, void** handle) {
    libusb_device_handle* opened = nullptr;
    const int rc = libusb_open(static_cast<libusb_device**>(list)[index], &opened);
    if (rc == 0) {
        (void)libusb_set_auto_detach_kernel_driver(opened, 1);
    }
    *handle = opened;
    return code(rc);
}

void usbCloseDevice(void* handle) {
    libusb_close(static_cast<libusb_device_handle*>(handle));
}

I32 usbGetSerialString(void* handle, char* text, U32 size) {
    libusb_device_handle* const opened = static_cast<libusb_device_handle*>(handle);
    struct libusb_device_descriptor descriptor;
    int rc = libusb_get_device_descriptor(libusb_get_device(opened), &descriptor);
    if (rc == 0) {
        rc = libusb_get_string_descriptor_ascii(opened, descriptor.iSerialNumber,
                                                reinterpret_cast<unsigned char*>(text), static_cast<int>(size));
    }
    return code(rc);
}

U32 usbGetSpeed(void* handle) {
    const int speed = libusb_get_device_speed(libusb_get_device(static_cast<libusb_device_handle*>(handle)));
    return (speed > 0) ? static_cast<U32>(speed) : 0;
}

I32 usbClaimInterface(void* handle, U32 interface) {
    return code(libusb_claim_interface(static_cast<libusb_device_handle*>(handle), static_cast<int>(interface)));
}

I32 usbReleaseInterface(void* handle, U32 interface) {
    return code(libusb_release_interface(static_cast<libusb_device_handle*>(handle), static_cast<int>(interface)));
}

I32 usbBulkTransfer(void* handle, U8 endpoint, U8* data, U32 length, U32* actual, U32 timeoutMs) {
    int transferred = 0;
    const int rc = libusb_bulk_transfer(static_cast<libusb_device_handle*>(handle), endpoint, data,
                                        static_cast<int>(length), &transferred, timeoutMs);
    *actual = (transferred > 0) ? static_cast<U32>(transferred) : 0;
    return code(rc);
}

I32 usbClearHalt(void* handle, U8 endpoint) {
    return code(libusb_clear_halt(static_cast<libusb_device_handle*>(handle), endpoint));
}

void LIBUSB_CALL usbTransferDone(struct libusb_transfer* raw) {
    UsbTransfer* const transfer = static_cast<UsbTransfer*>(raw->user_data);
    FW_ASSERT(transfer->lock != nullptr);
    transfer->lock->lock();
    transfer->actual = (raw->actual_length > 0) ? static_cast<U32>(raw->actual_length) : 0;
    switch (raw->status) {
        case LIBUSB_TRANSFER_COMPLETED:
            transfer->end = UsbTransferEnd::COMPLETED;
            break;
        case LIBUSB_TRANSFER_TIMED_OUT:
            transfer->end = UsbTransferEnd::TIMED_OUT;
            break;
        case LIBUSB_TRANSFER_CANCELLED:
            transfer->end = UsbTransferEnd::CANCELLED;
            break;
        case LIBUSB_TRANSFER_NO_DEVICE:
            transfer->end = UsbTransferEnd::NO_DEVICE;
            break;
        default:
            transfer->end = UsbTransferEnd::FAILED;
            break;
    }
    transfer->pending = false;
    transfer->lock->unLock();
}

I32 usbAllocTransfer(void* handle, U8 endpoint, UsbTransfer* transfer) {
    struct libusb_transfer* const raw = libusb_alloc_transfer(0);
    if (raw == nullptr) {
        return UsbCode::OTHER;
    }
    libusb_fill_bulk_transfer(raw, static_cast<libusb_device_handle*>(handle), endpoint, nullptr, 0, usbTransferDone,
                              transfer, 0);
    transfer->impl = raw;
    transfer->pending = false;
    return UsbCode::OK;
}

void usbFreeTransfer(UsbTransfer* transfer) {
    libusb_free_transfer(static_cast<struct libusb_transfer*>(transfer->impl));
    transfer->impl = nullptr;
}

I32 usbSubmitTransfer(UsbTransfer* transfer, U8* buffer, U32 length) {
    struct libusb_transfer* const raw = static_cast<struct libusb_transfer*>(transfer->impl);
    raw->buffer = buffer;
    raw->length = static_cast<int>(length);
    transfer->buffer = buffer;
    transfer->length = length;
    transfer->actual = 0;
    transfer->pending = true;
    const int rc = libusb_submit_transfer(raw);
    if (rc != 0) {
        transfer->pending = false;
    }
    return code(rc);
}

I32 usbCancelTransfer(UsbTransfer* transfer) {
    return code(libusb_cancel_transfer(static_cast<struct libusb_transfer*>(transfer->impl)));
}

I32 usbHandleEvents(void* context, U32 timeoutMs) {
    struct timeval tv = {static_cast<time_t>(timeoutMs / 1000), static_cast<suseconds_t>((timeoutMs % 1000) * 1000)};
    return code(libusb_handle_events_timeout(static_cast<libusb_context*>(context), &tv));
}

}  // namespace

const UsbCalls& UsbCalls::libusb() {
    static const UsbCalls calls = {usbInit,           usbExit,           usbGetDeviceList,    usbFreeDeviceList,
                                   usbGetDeviceIds,   usbOpenDevice,     usbCloseDevice,      usbGetSerialString,
                                   usbGetSpeed,       usbClaimInterface, usbReleaseInterface, usbBulkTransfer,
                                   usbClearHalt,      usbAllocTransfer,  usbFreeTransfer,     usbSubmitTransfer,
                                   usbCancelTransfer, usbHandleEvents};
    return calls;
}

}  // namespace Blackfly
