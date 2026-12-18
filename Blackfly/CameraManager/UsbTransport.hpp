// ======================================================================
// \title  UsbTransport.hpp
// \brief  CameraTransport over USB3 bulk endpoints, through the UsbCalls table
// ======================================================================
#ifndef BLACKFLY_USBTRANSPORT_HPP
#define BLACKFLY_USBTRANSPORT_HPP

#include "Blackfly/CameraManager/CameraManagerCfg.hpp"
#include "Blackfly/CameraManager/CameraTransport.hpp"
#include "Blackfly/CameraManager/UsbCalls.hpp"
#include "Os/Mutex.hpp"

namespace Blackfly {

class UsbTransport final : public CameraTransport {
  public:
    static constexpr U16 VENDOR_ID = 0x1E10u;
    static constexpr U16 PRODUCT_ID = 0x4000u;
    static constexpr U8 CONTROL_OUT = 0x02u;
    static constexpr U8 CONTROL_IN = 0x82u;
    static constexpr U8 STREAM_IN = 0x81u;
    static constexpr U32 INTERFACE_COUNT = 3;                           //!< control, event, stream
    static constexpr U32 MAX_DEVICES = 64;                              //!< devices looked at in one open
    static constexpr U32 EVENT_SLICE_MS = 10;                           //!< one wait for transfer events
    static constexpr U32 DRAIN_SLICES = 100;                            //!< waits for cancelled transfers to end
    static constexpr U32 RESET_WAIT_MS = Cfg::STREAM_RESET_MAX_MS;      //!< wait for the stream read to end at a reset
    static constexpr U32 CONTROL_WRITE_MS = Cfg::CONTROL_WRITE_MAX_MS;  //!< time limit of a control write
    static constexpr U32 INFO_SIZE = 96;                                //!< info text, with terminator

    UsbTransport();
    ~UsbTransport() override;
    UsbTransport(const UsbTransport&) = delete;
    UsbTransport& operator=(const UsbTransport&) = delete;

    //! Give the USB serial string of the camera and the call table
    void setup(const char* serial, const UsbCalls& calls);

    TransportStatus open() override;
    void close() override;
    bool isOpen() const override;
    TransportStatus controlWrite(const U8* bytes, U32 length) override;
    TransportStatus controlRead(U8* buffer, U32 capacity, U32 timeoutMs, U32& length, U32& waitedMs) override;
    TransportStatus streamRead(U8* buffer, U32 capacity, U32 timeoutMs, U32& length) override;
    TransportStatus streamReadPayload(U8* buffer,
                                      U32 transferSize,
                                      U32 count,
                                      U32 final1,
                                      U32 final2,
                                      U32 timeoutMs,
                                      U32& length) override;
    TransportStatus streamReset() override;
    TransportStatus streamRecover() override;
    void setStreamStopping(bool stopping) override;
    const char* info() const override;

  private:
    //! Read the transfers of one stream read, at most USB_QUEUED_TRANSFERS queued at a time
    TransportStatus
    runStream(U8* buffer, U32 transferSize, U32 count, U32 final1, U32 final2, U32 timeoutMs, U32& length);

    //! Cancel the queued transfers and wait for them to end
    bool drain();

    //! Read how transfer `index` stands, under the transfer lock
    //! \return true when it is not pending
    bool ended(U32 index, UsbTransferEnd& end, U32& actual);

    //! Whether a stream reset asked the stream read to end
    bool aborted();

    //! Status of a call's return code
    static TransportStatus fromCode(I32 code);

    const UsbCalls* m_calls;                             //!< call table
    void* m_context;                                     //!< library context
    void* m_handle;                                      //!< open device, nullptr when closed
    char m_serial[Cfg::DEVICE_NAME_SIZE];                //!< serial string looked for
    char m_info[INFO_SIZE];                              //!< serial string and speed of the open device
    UsbTransfer m_transfers[Cfg::USB_QUEUED_TRANSFERS];  //!< stream transfers
    U32 m_transfersAllocated;                            //!< transfers the library holds
    Os::Mutex m_transferLock;                            //!< guards actual, end and pending of the transfers
    Os::Mutex m_lock;                                    //!< guards the two flags below
    bool m_abort;                                        //!< a stream reset ends the stream read
    bool m_streamBusy;                                   //!< a stream read is in progress
};

}  // namespace Blackfly

#endif
