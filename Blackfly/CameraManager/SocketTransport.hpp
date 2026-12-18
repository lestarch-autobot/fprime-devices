// ======================================================================
// \title  SocketTransport.hpp
// \brief  CameraTransport over a Unix stream socket: one record per USB transfer
// ======================================================================
#ifndef BLACKFLY_SOCKETTRANSPORT_HPP
#define BLACKFLY_SOCKETTRANSPORT_HPP

#include "Blackfly/CameraManager/CameraManagerCfg.hpp"
#include "Blackfly/CameraManager/CameraTransport.hpp"
#include "Os/Mutex.hpp"

namespace Blackfly {

class SocketTransport final : public CameraTransport {
  public:
    static constexpr U16 MAGIC = 0x4253u;             //!< record magic
    static constexpr U32 HEADER_SIZE = 8;             //!< magic, channel, kind, length
    static constexpr U32 MAX_PAYLOAD = 1048576;       //!< largest record payload
    static constexpr U32 INFO_SIZE = 64;              //!< HELLO text kept, with terminator
    enum Channel : U8 { CONTROL = 0, EVENT = 1, STREAM = 2 };
    enum Kind : U8 { DATA = 0, RESET = 1, HELLO = 2 };

    SocketTransport();
    ~SocketTransport() override;
    SocketTransport(const SocketTransport&) = delete;
    SocketTransport& operator=(const SocketTransport&) = delete;

    //! Give the socket path and the stream holding area of MAX_PAYLOAD bytes
    void setup(const char* path, U8* streamHold, U32 streamHoldSize);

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
    //! Where the payload of the record being read goes
    enum class Target : U8 { NONE, CONTROL_HOLD, STREAM_HOLD, HELLO_TEXT, DISCARD };

    //! Outcome of one pump of the socket
    enum class Pump : U8 { PROGRESS, IDLE, BLOCKED, FAILED };

    //! Read what the socket has, for at most pollMs, into the record being read. Read lock held.
    Pump pump(U32 pollMs);

    //! Decide the target of the record whose header is complete. Read lock held.
    Pump beginRecord();

    //! Finish the record whose payload is complete. Read lock held.
    void endRecord();

    //! Wait for a held record of a channel and copy it out
    TransportStatus take(Channel channel, U8* buffer, U32 capacity, U32 timeoutMs, U32& length, U32& waitedMs);

    //! Send one record
    TransportStatus sendRecord(Channel channel, Kind kind, const U8* payload, U32 length);

    //! Status of a failed socket
    TransportStatus failure() const;

    Os::Mutex m_readLock;                           //!< guards every member below but the write lock
    Os::Mutex m_writeLock;                          //!< guards sends
    int m_fd;                                       //!< socket, -1 when closed
    bool m_disconnected;                            //!< the far end closed
    bool m_broken;                                  //!< a bad record or a socket error was met
    bool m_helloSeen;                               //!< the HELLO record arrived
    bool m_stopping;                                //!< stream records are discarded
    bool m_streamAborted;                           //!< stream reads return at once
    char m_path[Cfg::DEVICE_NAME_SIZE];             //!< socket path
    char m_info[INFO_SIZE];                         //!< HELLO text
    U8 m_header[HEADER_SIZE];                       //!< header being read
    U32 m_headerLength;                             //!< header bytes read
    Target m_target;                                //!< target of the record being read
    U32 m_payloadSize;                              //!< payload bytes of the record being read
    U32 m_payloadRead;                              //!< payload bytes read so far
    U8 m_controlHold[Cfg::CONTROL_TRANSFER_MAX];    //!< control record waiting for the control read
    U32 m_controlHeldSize;                          //!< bytes held
    bool m_controlHeld;                             //!< whether a control record is held
    U8* m_streamHold;                               //!< stream record waiting for the stream read
    U32 m_streamHoldSize;                           //!< size of the stream holding area
    U32 m_streamHeldSize;                           //!< bytes held
    bool m_streamHeld;                              //!< whether a stream record is held
};

}  // namespace Blackfly

#endif
