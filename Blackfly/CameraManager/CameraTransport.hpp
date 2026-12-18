// ======================================================================
// \title  CameraTransport.hpp
// \brief  Interface that carries the USB3 Vision bytes of one camera
// ======================================================================
#ifndef BLACKFLY_CAMERATRANSPORT_HPP
#define BLACKFLY_CAMERATRANSPORT_HPP

#include "Fw/FPrimeBasicTypes.hpp"

namespace Blackfly {

//! Outcome of one transport operation
enum class TransportStatus : U8 {
    OK,           //!< done
    TIMEOUT,      //!< nothing within the time limit
    ERROR,        //!< transport error
    DISCONNECTED  //!< closed by the far end
};

//! Carries control and stream transfers. Every operation has a time limit.
class CameraTransport {
  public:
    virtual ~CameraTransport() = default;

    //! Open the device named at construction
    virtual TransportStatus open() = 0;

    //! Close the device; called only after the stream reader has parked
    virtual void close() = 0;

    //! Whether the device is open
    virtual bool isOpen() const = 0;

    //! Send one control transfer
    virtual TransportStatus controlWrite(const U8* bytes, U32 length) = 0;

    //! Read one control transfer
    virtual TransportStatus controlRead(U8* buffer,      //!< where the transfer goes
                                        U32 capacity,    //!< bytes available at buffer
                                        U32 timeoutMs,   //!< time limit
                                        U32& length,     //!< bytes read (output)
                                        U32& waitedMs    //!< time waited (output)
                                        ) = 0;

    //! Read one stream transfer: a leader or a trailer
    virtual TransportStatus streamRead(U8* buffer, U32 capacity, U32 timeoutMs, U32& length) = 0;

    //! Read the payload of one image: count transfers of transferSize, then final1 and final2 bytes.
    //! Returns OK when a transfer came short (the image ended early); length tells how much was read.
    virtual TransportStatus streamReadPayload(U8* buffer,       //!< where the payload goes
                                              U32 transferSize, //!< bytes of each full transfer
                                              U32 count,        //!< number of full transfers
                                              U32 final1,       //!< bytes of the first final transfer, or 0
                                              U32 final2,       //!< bytes of the second final transfer, or 0
                                              U32 timeoutMs,    //!< time limit
                                              U32& length       //!< bytes read (output)
                                              ) = 0;

    //! End the stream read in progress and reset the stream channel. Callable from another thread
    //! than the one reading the stream.
    virtual TransportStatus streamReset() = 0;

    //! Make the stream channel ready for a new capture, after streamReset(). Called in a capture start only:
    //! its time is the far end's, so it is not part of a capture stop.
    virtual TransportStatus streamRecover() = 0;

    //! Tell the transport that the stream is being stopped (true) or released (false)
    virtual void setStreamStopping(bool stopping) = 0;

    //! Text naming the far end, for the trace file
    virtual const char* info() const = 0;
};

}  // namespace Blackfly

#endif
