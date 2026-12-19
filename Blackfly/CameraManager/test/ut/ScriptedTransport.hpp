// ======================================================================
// \title  ScriptedTransport.hpp
// \brief  CameraTransport of the unit tests: a register map and a queue of stream transfers
// ======================================================================
#ifndef BLACKFLY_SCRIPTEDTRANSPORT_HPP
#define BLACKFLY_SCRIPTEDTRANSPORT_HPP

#include <atomic>
#include <chrono>
#include <functional>
#include <map>
#include <mutex>
#include <vector>

#include "Blackfly/CameraManager/CameraTransport.hpp"

namespace Blackfly {

class ScriptedTransport : public CameraTransport {
  public:
    //! One control write seen
    struct Write {
        U32 address;
        U32 value;
        U16 requestId;
    };

    //! How the camera answers the exchanges of one register
    struct Answer {
        U16 gencpStatus = 0;  //!< status of the acknowledgement
        bool silent = false;  //!< no acknowledgement
        U32 pendingAcks = 0;  //!< pending acknowledgements sent first
        U32 strayAcks = 0;    //!< acknowledgements of another request sent first
        U32 strayKind = 0;    //!< what differs in a stray one: 0 request ID, 1 command, 2 prefix
        U32 delayMs = 0;      //!< wait reported for each acknowledgement; 0 uses answerDelayMs
        TransportStatus readStatus = TransportStatus::OK;  //!< status of the control read
    };

    ScriptedTransport();

    // CameraTransport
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

    // Script
    void setRegister(U32 address, U32 value);
    void setBytes(U32 address, const U8* bytes, U32 count);
    void setString(U32 address, const char* text, U32 size);
    U32 getRegister(U32 address);
    void answer(U32 address, const Answer& answer);  //!< how exchanges at an address are answered
    void clearAnswers();
    void queueStream(const std::vector<U8>& transfer);  //!< one stream transfer
    void queueStreams(const std::vector<std::vector<U8>>& transfers);  //!< transfers of one frame, queued together
    void queueStreamStatus(TransportStatus status);     //!< a stream read that fails
    FwSizeType streamQueued();
    std::vector<Write> writes();  //!< control writes seen, in order
    std::vector<std::chrono::steady_clock::time_point> openTimes();  //!< when each open() began
    void clearWrites();
    U32 writeCount(U32 address);
    I32 firstWriteIndex(U32 address);

    TransportStatus openStatus;       //!< result of open()
    U32 writeDelayMs = 0;             //!< real time each control write takes (a camera slow to take data)
    U32 resetDelayMs = 0;             //!< real time each stream reset takes
    U32 totalWaitMs = 0;              //!< sum of the waits reported by control reads
    U32 answerDelayMs;                //!< wait reported for each acknowledgement
    std::atomic<bool> holdStream;     //!< stream reads block (a reader that does not park)
    std::atomic<bool> holdOpen;       //!< open() does not return while set
    std::atomic<bool> holdRecover;    //!< streamRecover() does not return while set
    std::atomic<U32> openHoldMs;      //!< real time each open() takes
    std::atomic<U32> opensReturned;   //!< open() calls that have returned
    std::atomic<U32> recoverCalls;    //!< streamRecover() calls
    std::atomic<U32> writesAtOpen;    //!< control writes seen when the last open() returned
    std::atomic<bool> lost;           //!< the camera is gone: control writes report it
    std::function<void()> onControl;  //!< called at each control write
    U32 openCalls;
    U32 closeCalls;
    U32 resetCalls;
    U32 controlWrites;
    U32 controlReads;
    U32 maxExchangeWaitMs;  //!< longest wait of one exchange
    U16 lastRequestId;
    std::atomic<U32> emptyStreamWaits;  //!< stream reads that ended with no data

  private:
    struct StreamItem {
        TransportStatus status;
        std::vector<U8> bytes;
    };
    bool takeStream(StreamItem& item, U32 timeoutMs);

    std::mutex m_lock;
    bool m_open;
    bool m_stopping;
    bool m_aborted;
    std::map<U32, U8> m_memory;
    std::map<U32, Answer> m_answers;
    std::vector<Write> m_writes;
    std::vector<std::chrono::steady_clock::time_point> m_openTimes;
    std::vector<StreamItem> m_stream;
    std::vector<std::vector<U8>> m_acks;  //!< acknowledgements waiting for controlRead
    bool m_silent;
    U32 m_delayMs;  //!< wait of the exchange in progress
    TransportStatus m_readStatus;
};

}  // namespace Blackfly

#endif
