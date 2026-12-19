// ======================================================================
// \title  CameraManager.hpp
// \brief  Controls one camera slot: capture start, image products, capture stop
// ======================================================================
#ifndef BLACKFLY_CAMERAMANAGER_HPP
#define BLACKFLY_CAMERAMANAGER_HPP

#include "Blackfly/CameraManager/CameraManagerCfg.hpp"
#include "Blackfly/CameraManager/CameraManagerComponentAc.hpp"
#include "Blackfly/CameraManager/CameraTransport.hpp"
#include "Blackfly/CameraManager/GenCpControl.hpp"
#include "Blackfly/CameraManager/RegisterTable.hpp"
#include "Blackfly/CameraManager/SocketTransport.hpp"
#include "Blackfly/CameraManager/StreamFraming.hpp"
#include "Blackfly/CameraManager/UsbTransport.hpp"
#include "Fw/Types/FileNameString.hpp"
#include "Os/Condition.hpp"
#include "Os/CountingSemaphore.hpp"
#include "Os/Mutex.hpp"
#include "Os/Task.hpp"

namespace Blackfly {

class CameraManager final : public CameraManagerComponentBase {
    friend class CameraManagerTester;

  public:
    static constexpr U32 STREAM_HEADER_MAX = 1024;                   //!< largest leader or trailer transfer
    static constexpr U32 SCRATCH_SIZE = Cfg::PAYLOAD_TRANSFER_SIZE;  //!< where a dropped image is read
    static constexpr U32 MAX_OPS_PER_SLICE = 64;                     //!< start operations in one startStep message
    static constexpr U32 IDENTITY_STRING_SIZE = 64;                  //!< bootstrap string register
    static constexpr U32 SHA1_SIZE = 20;                             //!< device description hash

    //! Construct CameraManager object
    explicit CameraManager(const char* const compName);

    //! Destroy CameraManager object
    ~CameraManager();

    CameraManager(const CameraManager&) = delete;
    CameraManager& operator=(const CameraManager&) = delete;

    //! Set the slot up, take all memory and start the stream reader task, parked.
    void configure(U8 slot,                     //!< camera slot, 0 to Cfg::MAX_SLOT
                   Backend::T backend,          //!< transport
                   const char* device,          //!< USB serial string or socket path
                   const char* traceDirectory,  //!< where control trace files go
                   U32 tickPeriodMs,            //!< period of schedIn, milliseconds
                   U32 maxPayloadBytes          //!< largest image the store's buffers hold
    );

    //! As configure(), with a transport given by the caller
    void configureWithTransport(U8 slot,
                                Backend::T backend,
                                CameraTransport& transport,
                                const char* traceDirectory,
                                U32 tickPeriodMs,
                                U32 maxPayloadBytes);

    //! End the stream reader task and close the transport. Called at shutdown.
    void stopReader();

  private:
    // ----------------------------------------------------------------------
    // Types
    // ----------------------------------------------------------------------

    //! Phase within one parameter of the PARAMETERS and READ_BACK steps
    enum class Phase : U8 { BEGIN, FLAGS, AUX, PAIR, OFFSET_X, OFFSET_Y, VALUE };

    //! Capture start in progress
    struct Start {
        bool active;                      //!< a start is running
        bool stepLost;                    //!< a startStep message met a full queue
        bool armPending;                  //!< the ARM message is on its way
        bool justOpened;                  //!< the transport was opened by this start
        bool sliceEnd;                    //!< the slice in progress ends after this step
        bool offsetsZeroed;               //!< OffsetX and OffsetY were written to 0
        StartStep::T step;                //!< current step
        U32 position;                     //!< operation within the step, or parameter index
        Phase phase;                      //!< phase within the parameter
        U8 pairState;                     //!< 0 table order, 1 upper limit first, 2 lower limit after the upper
        U32 waitedMs;                     //!< transport waits of this start
        U32 flags;                        //!< flag register of the parameter
        U32 aux;                          //!< second conversion register of the parameter
        U32 raw;                          //!< register value of the parameter
        U32 alignment;                    //!< payload alignment of the stream interface
        F64 frameRate;                    //!< resulting frame rate read back
        U32 failAddress;                  //!< address of the failed exchange
        GenCpControl::Result failResult;  //!< outcome of the failed exchange
    };

    //! Values read back at capture start that every frame must match
    struct Frame {
        U32 width;
        U32 height;
        U32 pixelFormatCode;                 //!< PFNC code
        PixelFormat::T pixelFormat;          //!< the same as an enumeration
        U32 payloadSize;                     //!< bytes per image
        StreamFraming::Transfers transfers;  //!< payload transfer sizes
        U32 readCapacity;                    //!< bytes the payload transfers may write
        U32 leaderSize;                      //!< leader transfer size
        U32 trailerSize;                     //!< trailer transfer size
    };

    //! Transport call the reader task makes for the component thread
    enum class ReaderCall : U8 { NONE, OPEN, RECOVER };

    //! Shared with the stream reader task, under m_readerLock
    struct Reader {
        bool release;                      //!< the reader may read
        bool stop;                         //!< the reader must park
        bool exit;                         //!< the reader task must end
        bool armed;                        //!< pixels points at a buffer the reader may fill
        ReaderCall call;                   //!< transport call handed to the reader, until the reader has ended it
        bool waiting;                      //!< the component thread waits for the result of the call
        bool resultReady;                  //!< result holds the status of the call
        TransportStatus result;            //!< status of the call
        U8* pixels;                        //!< where the payload goes
        U32 sequence;                      //!< sequence being read
        U32 pendingDrops;                  //!< drops not yet taken by the component
        U32 missed;                        //!< frames missing from the block IDs, since startup
        StreamFraming::Leader doneLeader;  //!< leader of the frame last put in a buffer
    };

    // ----------------------------------------------------------------------
    // Handlers
    // ----------------------------------------------------------------------

    void captureIn_handler(FwIndexType portNum, bool start, U32 sequence) override;
    void pingIn_handler(FwIndexType portNum, U32 key) override;
    void schedIn_handler(FwIndexType portNum, U32 context) override;
    void frameReceived_internalInterfaceHandler(U32 sequence,
                                                U64 blockId,
                                                U64 cameraTimestamp,
                                                const Fw::Time& captureTime,
                                                bool discard,
                                                const Blackfly::DiscardReason& reason,
                                                U32 got,
                                                U32 expected,
                                                F64 exposureTime,
                                                F64 gain,
                                                bool measured,
                                                U16 measuredValue) override;
    void framesDropped_internalInterfaceHandler(U32 count) override;

    //! Report the frames the reader dropped since the last report
    void reportDrops();
    void startStep_internalInterfaceHandler(U32 sequence) override;
    void startStep_overflowHook(U32 sequence) override;
    void streamFailed_internalInterfaceHandler(U32 sequence, const Blackfly::StreamFault& fault) override;
    void DUMP_CONTROL_TRACE_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) override;
    void DUMP_CONTROL_TRACE_cmdOverflowHook(FwOpcodeType opCode, U32 cmdSeq) override;
    void dpRecv_Image_handler(DpContainer& container, Fw::Success::T status) override;

    // ----------------------------------------------------------------------
    // Capture start
    // ----------------------------------------------------------------------

    //! Do the next operation of the start: at most one control exchange
    void advance();

    void stepOpen();
    void stepBootstrap();
    void stepReset();
    void stepFixed();
    void stepParameters();
    void stepReadBack();
    void stepStream();
    void stepStart();

    //! Go to the next step
    void nextStep(StartStep::T step);

    //! Go to the parameter after the current one
    void nextParameter();

    //! One exchange of the start. False when it failed: the failure is kept in m_start.
    bool readRegister(U32 address, U32& value);
    bool writeRegister(U32 address, U32 value);
    bool readBytes(U32 address, U8* bytes, U32 count);

    //! Whether the start may make another exchange; a used-up budget is kept as a TIMEOUT
    bool budgetLeft(U32 address);

    //! Keep the outcome of an exchange of the start
    bool noteExchange(U32 address, const GenCpControl::Result& result);

    //! Raise the refusal of a parameter write and end the start
    void refuseParameter(const char* name);

    //! End the start as failed: event of the step, transport closed, FAULTED
    void failStart();

    //! End the start as failed after its event was raised
    void faultStart();

    // ----------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------

    //! Wait for an acknowledgement at most this long
    U32 ackTimeoutMs();

    //! Set the state and report it
    void setState(SlotState::T state);

    //! Write the channels
    void writeChannels();

    //! Stop the reader, reset the stream and wait for the reader to park
    bool parkReader();

    //! Wait for the reader to park
    bool waitParked();

    //! Park the reader, close the transport when it parked, return the buffer held
    void shutStream();

    //! Return the buffer held, when one is
    void returnBuffer();

    //! Ask for an image buffer, when none is held or asked for
    void requestBuffer();

    //! Give the buffer held to the reader
    void armBuffer();

    //! Add to a counter that stops at its largest value
    static void count(U32& counter, U32 amount);

    //! Value of a parameter and whether it holds one (generated)
    bool parameterValue(U32 index, F64& value);

    //! Write the read-back channel of a parameter (generated)
    void writeReadBack(U32 index, F64 value);

    // ----------------------------------------------------------------------
    // Stream reader task
    // ----------------------------------------------------------------------

    static void readerEntry(void* self);

    //! Have the parked reader make a transport call and wait for it at most OPEN_WAIT_MAX_MS.
    //! False: the call has not returned, the reader closes the transport when it does.
    bool callInReader(ReaderCall call, TransportStatus& status);

    //! Fault the start after a handed call that has not returned: no transport call is made
    void faultStartHandedOver();
    void readerLoop();

    //! Make a transport call handed over by the component thread
    void readerCall(ReaderCall call);

    //! Read frames until told to stop or the stream fails
    void readFrames(U32 sequence);

    //! Read one frame after its leader. False ends the reading.
    bool readFrame(U32 sequence, const StreamFraming::Leader& leader);

    //! Read the payload into the scratch area, one transfer at a time
    TransportStatus readPayloadToScratch(U32& length);

    //! Whether the reader must park
    bool readerStopped();

    //! Report the end of the reading, unless it was asked for
    void reportStreamEnd(U32 sequence, TransportStatus status, bool stalled);

    // ----------------------------------------------------------------------
    // Members
    // ----------------------------------------------------------------------

    bool m_configured;                    //!< configure() was called
    U8 m_slot;                            //!< camera slot
    Backend::T m_backend;                 //!< transport configured
    U32 m_tickPeriodMs;                   //!< period of schedIn
    U32 m_maxPayloadBytes;                //!< largest image
    Fw::FileNameString m_traceDirectory;  //!< where trace files go
    CameraTransport* m_transport;         //!< transport in use
    UsbTransport m_usb;                   //!< USB3 transport
    SocketTransport m_socket;             //!< socket transport
    U8* m_socketHold;                     //!< stream holding area of the socket transport
    FwSizeType m_socketHoldSize;          //!< its size
    GenCpControl m_control;               //!< control exchanges and their trace

    SlotState::T m_state;    //!< slot state
    U32 m_sequence;          //!< sequence of the current or last capture
    U32 m_imageIndex;        //!< index of the next product
    Start m_start;           //!< capture start in progress
    U32 m_ticksSinceImage;   //!< ticks since the ARM step or the last frame
    bool m_armed;            //!< the image timeout counts ticks
    bool m_bufferRequested;  //!< a buffer request is unanswered
    bool m_haveBuffer;       //!< m_buffer is held
    Fw::Buffer m_buffer;     //!< image buffer held
    Frame m_frame;           //!< values every frame must match
    U32 m_stored;            //!< products of the sequence
    U32 m_dropped;           //!< images dropped, since startup
    U32 m_discarded;         //!< images discarded, since startup
    U32 m_droppedBase;       //!< m_dropped when the sequence began
    U32 m_discardedBase;     //!< m_discarded when the sequence began
    bool m_closePending;     //!< the transport must be closed once the reader has parked
    U32 m_parametersLocked;  //!< parameters skipped at the last start
    U32 m_cameraSerial;      //!< serial number of the camera opened
    U64 m_sbrm;              //!< address of the technology registers
    U64 m_sirm;              //!< address of the stream interface registers
    U64 m_manifest;          //!< address of the manifest table

    const RegisterTable::Feature* m_acquisitionStart;
    const RegisterTable::Feature* m_acquisitionStop;
    const RegisterTable::Feature* m_acquisitionMode;
    const RegisterTable::Feature* m_chunkModeActive;
    const RegisterTable::Feature* m_transferControlMode;
    const RegisterTable::Feature* m_payloadSize;
    const RegisterTable::Feature* m_resultingFrameRate;
    const RegisterTable::Feature* m_offsetX;
    const RegisterTable::Feature* m_offsetY;

    Os::Task m_readerTask;               //!< stream reader
    bool m_readerStarted;                //!< the task was started
    Os::Mutex m_readerLock;              //!< guards m_reader
    Os::ConditionVariable m_readerWake;  //!< wakes the parked reader
    Os::CountingSemaphore m_readerDone;  //!< given by the reader when a handed call has returned
    void (*m_waitHook)(void*);           //!< unit tests: called when the wait for a handed call has ended
    void* m_waitHookArgument;            //!< its argument
    Reader m_reader;                     //!< shared with the reader
    U8 m_leader[STREAM_HEADER_MAX];      //!< leader transfer (reader only)
    U8 m_trailer[STREAM_HEADER_MAX];     //!< trailer transfer (reader only)
    U8 m_scratch[SCRATCH_SIZE];          //!< payload of a dropped image (reader only)
};

}  // namespace Blackfly

#endif
