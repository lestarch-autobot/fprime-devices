// ======================================================================
// \title  GenCpControl.hpp
// \brief  One GenCP control exchange over a CameraTransport, with the control trace
// ======================================================================
#ifndef BLACKFLY_GENCPCONTROL_HPP
#define BLACKFLY_GENCPCONTROL_HPP

#include "Blackfly/CameraManager/CameraManagerCfg.hpp"
#include "Blackfly/CameraManager/CameraTransport.hpp"
#include "Blackfly/CameraManager/ControlStatusEnumAc.hpp"

namespace Blackfly {

class GenCpControl {
  public:
    static constexpr U32 PREFIX = 0x43563355u;        //!< "U3VC"
    static constexpr U16 READMEM_CMD = 0x0800u;
    static constexpr U16 WRITEMEM_CMD = 0x0802u;
    static constexpr U16 PENDING_ACK = 0x0805u;
    static constexpr U16 FLAG_REQUEST_ACK = 0x4000u;
    static constexpr U32 HEADER_SIZE = 12;            //!< command and acknowledgement header
    static constexpr U32 ADDRESS_SIZE = 8;            //!< register address in a command
    static constexpr U32 READ_SCD_SIZE = 12;          //!< address, reserved, count
    static constexpr U32 MAX_DATA = Cfg::CONTROL_TRANSFER_MAX - HEADER_SIZE - ADDRESS_SIZE;  //!< bytes of one exchange

    //! Outcome of one exchange
    struct Result {
        ControlStatus::T status;  //!< outcome
        U16 gencpStatus;          //!< GenCP status of the acknowledgement, 0 when there was none
        U32 waitedMs;             //!< time spent in transport waits
    };

    //! One exchange of the control trace: 16 bytes
    struct TraceEntry {
        U32 address;      //!< register address
        U16 command;      //!< GenCP command
        U16 gencpStatus;  //!< GenCP status of the acknowledgement
        U16 length;       //!< data bytes
        U16 waitedMs;     //!< time spent in transport waits
        U8 status;        //!< ControlStatus
        U8 pendingAcks;   //!< pending acknowledgements seen
        U8 reserved[2];
    };

    GenCpControl();

    //! Set the transport the exchanges use
    void setTransport(CameraTransport* transport);

    //! Read count bytes at address
    Result readMemory(U32 address, U8* data, U32 count, U32 timeoutMs);

    //! Write count bytes at address
    Result writeMemory(U32 address, const U8* data, U32 count, U32 timeoutMs);

    //! Read a 32-bit little-endian register
    Result readU32(U32 address, U32& value, U32 timeoutMs);

    //! Write a 32-bit little-endian register
    Result writeU32(U32 address, U32 value, U32 timeoutMs);

    //! Empty the control trace
    void clearTrace();

    //! Exchanges held in the control trace
    U32 traceCount() const;

    //! One exchange of the control trace
    const TraceEntry& traceEntry(U32 index) const;

    //! Request ID of the next exchange
    U16 nextRequestId() const;

    //! Set the request ID of the next exchange; 0 is taken as 1
    void setNextRequestId(U16 requestId);


    // Little-endian field access, shared with the stream framing
    static U16 getU16(const U8* bytes);
    static U32 getU32(const U8* bytes);
    static U64 getU64(const U8* bytes);
    static void putU16(U8* bytes, U16 value);
    static void putU32(U8* bytes, U32 value);

  private:
    //! Send the command in m_command and wait for its acknowledgement in m_ack
    Result exchange(U16 command, U32 commandLength, U32 address, U32 dataLength, U32 timeoutMs, U32& ackLength);

    //! Add one exchange to the trace, when there is room
    void record(U16 command, U32 address, U32 dataLength, const Result& result, U32 pendingAcks);

    CameraTransport* m_transport;                 //!< transport in use
    U16 m_requestId;                              //!< request ID of the next exchange
    U32 m_pendingSeen;                            //!< pending acknowledgements of the last exchange
    U32 m_traceCount;                             //!< entries used
    TraceEntry m_trace[Cfg::CONTROL_TRACE_CAPACITY];
    U8 m_command[Cfg::CONTROL_TRANSFER_MAX];      //!< command being sent
    U8 m_ack[Cfg::CONTROL_TRANSFER_MAX];          //!< acknowledgement being read
};

}  // namespace Blackfly

#endif
