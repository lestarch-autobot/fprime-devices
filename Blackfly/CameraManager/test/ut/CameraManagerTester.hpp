// ======================================================================
// \title  CameraManagerTester.hpp
// \brief  Test harness of CameraManager and its layers
// ======================================================================
#ifndef BLACKFLY_CAMERAMANAGERTESTER_HPP
#define BLACKFLY_CAMERAMANAGERTESTER_HPP

#include <algorithm>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "Blackfly/CameraManager/CameraManager.hpp"
#include "Blackfly/CameraManager/CameraManagerGTestBase.hpp"
#include "ScriptedTransport.hpp"

namespace Blackfly {

class CameraManagerTester : public CameraManagerGTestBase {
  public:
    static constexpr FwSizeType MAX_HISTORY_SIZE = 2000;
    static constexpr FwEnumStoreType TEST_INSTANCE_ID = 0;
    static constexpr FwSizeType TEST_INSTANCE_QUEUE_DEPTH = 32;
    static constexpr U8 SLOT = 3;
    static constexpr U32 WIDTH = 64;
    static constexpr U32 HEIGHT = 48;
    static constexpr U32 IMAGE = (WIDTH * HEIGHT * 3) / 2;  //!< image bytes of the seeded camera (BayerRG12p)
    static constexpr U32 CHUNKS = 44;             //!< chunk bytes after the image: SDD 3.13 with both chunks
    static constexpr U32 PAYLOAD = IMAGE + CHUNKS;
    static constexpr U32 EXPOSURE_US = 997;       //!< chunk exposure time of a frame, unless the test sets it
    static constexpr I32 GAIN_RAW = 2721;         //!< chunk gain register value: 1 dB
    static constexpr U32 MAX_PAYLOAD = IMAGE;  //!< most image bytes of a product
    static constexpr U32 TICK_MS = 1000;
    static constexpr U32 SBRM = 0x00010000u;
    static constexpr U32 SIRM = 0x00020000u;
    static constexpr U32 MANIFEST = 0x00040000u;
    static constexpr U32 SERIAL = 12345678u;
    static constexpr U32 BAYER_RG8 = 0x01080009u;
    static constexpr U32 BAYER_RG12P = 0x010C0059u;  //!< the format the set-up table writes

    //! One frame put on the scripted stream
    struct FrameSpec {
        U64 blockId = 0;
        U8 fill = 0;  //!< first payload byte; the others count up from it
        U32 width = WIDTH;
        U32 height = HEIGHT;
        U32 pixelFormat = BAYER_RG12P;
        U64 timestamp = 0;
        U32 offsetX = 0;
        U32 offsetY = 0;
        U64 trailerBlockId = 0;  //!< used when trailerBlockIdSet
        bool trailerBlockIdSet = false;
        U16 trailerStatus = 0;
        U64 validPayload = PAYLOAD;
        U32 payloadShortBy = 0;  //!< payload bytes left off the end of what is sent
        U32 exposureUs = EXPOSURE_US;
        I32 gainRaw = GAIN_RAW;
        std::vector<U8> image;         //!< image bytes; empty: the fill pattern
        std::vector<U8> chunks;        //!< chunk bytes; empty: the chunks of SDD 3.13
    };

    explicit CameraManagerTester(bool configure = true);
    ~CameraManagerTester();

    // Tests of SDD section 8
    void StartupIdle();
    void BackendChannel();
    void StartCaptures();
    void StartStopsRunningCamera();
    void StartChannels();
    void StartBudget();
    void StartSlices();
    void StartStepResent();
    void StopDuringStart();
    void AckWaitCapped();
    void LimitPairOrder();
    void TimeoutZero();
    void RequestIdWrap();
    void DropReportResent();
    void CommandQueueFull();
    void FailedStartStoresNothing();
    void ParametersWritten();
    void ParameterTableComplete();
    void Conversions();
    void GeometryOrder();
    void ParameterDuringCapture();
    void ReadBackChannels();
    void ReadBackUnavailable();
    void ReadBackUnknownValue();
    void ParameterRefused();
    void ParameterLocked();
    void StopReportsIdle();
    void StartWhileCapturing();
    void StopWhileNotCapturing();
    void StateReports();
    void StartAckTimeout();
    void StartRefused();
    void PendingAckInBudget();
    void ImageTimeout();
    void DisconnectDuringCapture();
    void OpenFailure();
    void FaultedUntilStart();
    void IdentityMismatch();
    void ManifestEntryReadWhole();
    void ImageProduct();
    void ImageMetadata();
    void CaptureTime();
    void ImageIndex();
    void DiscardWrongSize();
    void DropNoBuffer();
    void BufferRetry();
    void NoticeBeforeProduct();
    void ControlTraceRecords();
    void ControlTraceFull();
    void DumpControlTrace();
    void DumpFailure();
    void BlockIdGaps();
    void MismatchedAck();
    void TooManyAcks();
    void StaleFrame();
    void StreamStalled();
    void StreamOutOfStep();
    void ControlFailureSteps();
    void StopNotAcknowledged();
    void LateBufferReturned();
    void ThrottleCleared();
    void QueueOverflow();
    void StopBounded();
    void NonZeroBaseId();
    void Ping();
    void CounterLimit();
    void GenCpFraming();
    void StreamFraming();
    void StreamRegisters();
    void RegisterTableAddresses();
    void SocketRecords();
    void SocketBadRecord();
    void SocketInterleaved();
    void SocketStopDiscards();
    void SocketNoHello();
    void SocketDisconnect();
    void SocketCapture();
    void SocketHoldingFull();
    void UsbOpen();
    void UsbControl();
    void UsbPayload();
    void UsbStreamReset();
    void RandomCapture();
    void CheckerFixtures();
    void SocketConnectBounded();
    void StartAbandonedReaderBusy();
    void GeometryNotRead();
    void DropsHoldTimeout();
    void ImageTimeoutAtTickPeriods();
    void TicksBeforeArmNotCounted();
    void StartIndependentOfTicks();
    void TickFloodWhileBusy();
    void OpenWaitBounded();
    void ConfigureAsserts();
    void UnfittedSlotStartup();
    void UnfittedSlotStart();
    void CameraLostWhileIdle();
    void SlotRange();
    void SetUpOrder();
    void FixedRowFaults();
    void SetUpFeatureMissing();
    void ChunkValues();
    void ChunkStripped();
    void ChunkDiscard();
    void ChunkDataMissing();
    void ImageTooLarge();
    void AeOff();
    void AeStartSetUp();
    void AeMeasuredValue();
    void AeDesaturate();
    void AeAdjust();
    void AeInBand();
    void AeLimits();
    void AeNoEqualWrite();
    void AeHold();
    void AeParameterRanges();
    void AeWindowOutside();
    void AeParameterDuringCapture();
    void AeWriteFails();
    void AeWriteWaitBounded();
    void AeWriteFailsSustained();
    void AeParameterLoad();
    void ParameterCheckThread();
    void SampleValue();
    void PayloadSizeRange();
    void GeometryRefused();
    void AeConvergence();
    void AeTelemetry();
    void ExtendedMetadata();
    void RawUnchanged();
    void AutoPowerOffNoCall();
    void AutoPowerCall();
    void AutoPowerNotConnected();
    void PowerWaitCameraAppears();
    void PowerWaitCameraLostWhileIdle();
    void PowerWaitExpires();
    void PowerWaitClockFails();
    void PowerRefused();
    void PowerWaitStop();
    void PowerWaitThread();
    void PowerWaitNoRetryAfterAnswer();
    void PowerWaitOtherSlot();
    void PowerParameterChannels();
    void Measure();              //!< not a test: prints memory and time figures
    static void BenchCapture();  //!< component tests CM-1 to CM-3 on a real transport (BenchTests.cpp)
    // Component tests CM-4 to CM-9 against the camera simulator program (SimTests.cpp)
    static void SimRawGround();
    static void SimFullSizeGround();
    static void SimAutoExposure();
    static void SimLateArrival();
    static void SimRefusal();
    static void SimTwelveSlots();
    static void SimFullRate();

  private:
    // Handlers
    void productRequest_handler(FwDpIdType id, FwSizeType dataSize) override;
    void productSend_handler(FwDpIdType id, const Fw::Buffer& buffer) override;
    void from_bufferReturnOut_handler(FwIndexType portNum, Fw::Buffer& fwBuffer) override;

    // Helpers
    void connectPorts();
    void initComponents();
    void configureScripted(Backend::T backend = Backend::USB3, U32 maxPayload = MAX_PAYLOAD);
    void seedCamera(ScriptedTransport& camera);
    //! Image bytes of a width, height and pixel format code
    static U32 imageBytes(U32 width, U32 height, U32 format = BAYER_RG12P);
    //! Width, height and payload size (image and chunk bytes) the camera reads back
    void setGeometry(U32 width, U32 height, U32 format = BAYER_RG12P, U32 chunkBytes = CHUNKS);
    void dispatchAll();                                                //!< dispatch until the queue is empty
    bool pump(const std::function<bool()>& done, U32 limitMs = 5000);  //!< dispatch until done
    void requestStart(U32 sequence);                                   //!< start request, all slices run
    void startCapture(U32 sequence);                                   //!< start and check the slot captures
    void requestStop();
    void tick(U32 count = 1);
    void giveBuffer();                         //!< answer the pending buffer request
    void sendBuffer();                         //!< the same, the answer left in the queue
    void fillQueue();                          //!< pings until the queue is full
    void queueFrame(const FrameSpec& spec);    //!< leader, payload and trailer on the stream
    void storeFrame(const FrameSpec& spec);    //!< queue a frame and wait for its product
    void discardFrame(const FrameSpec& spec);  //!< queue a frame and wait for its discard
    bool waitReaderParked();
    bool waitReaderCallEnded();  //!< wait until the reader has ended a transport call handed to it
    //! Configure with the scripted camera at a tick period
    void configureAt(U32 tickMs, Backend::T backend = Backend::USB3, U8 slot = SLOT);
    //! Set IMAGE_TIMEOUT
    void setImageTimeout(U32 timeoutMs);
    //! With no frame after a capture start, the slot captures through tick faultTick - 1 and faults at faultTick
    void expectTimeoutAtTick(U32 faultTick, U32 timeoutMs, U32 stored);
    //! Wait until the reader has counted a dropped frame and sent its report
    void waitDropReported();
    //! Name of the read-back channel of parameter-table row index (generated from the model)
    static const char* channelName(U32 index);
    //! Set the parameter of row index through its typed dictionary parameter
    void setCameraParameter(U32 index, F64 value);
    //! Expect one sample, equal to value, on the typed read-back channel of row index
    void expectReadBack(U32 index, F64 value);
    //! Number of samples on the typed read-back channel of row index, and the last of them
    FwSizeType readBackSamples(U32 index, F64& last);
    U32 readerPendingDrops();
    std::vector<U8> payloadOf(const FrameSpec& spec) const;
    std::vector<U8> imageOf(const FrameSpec& spec) const;
    //! The payload cut into the transfers the camera sends it in
    std::vector<std::vector<U8>> payloadItems(const FrameSpec& spec) const;
    void queuePayload(const FrameSpec& spec);
    //! Chunk bytes of SDD 3.13: image chunk tail, exposure time, gain, CRC
    static std::vector<U8> chunksOf(U32 imageBytes, U32 exposureUs, I32 gainRaw);
    static std::vector<U8> leaderOf(const FrameSpec& spec);
    static std::vector<U8> trailerOf(const FrameSpec& spec);
    ImageInfo infoOf(const Fw::Buffer& product) const;    //!< metadata record of a product
    const U8* pixelsOf(const Fw::Buffer& product) const;  //!< pixels of a product
    // Helpers of the round-3 tests (ComponentTestsD.cpp, AeTests.cpp, PowerTests.cpp)
    using Sample = std::function<U16(U32, U32)>;  //!< 12-bit sample at column x, row y
    static constexpr U32 BAYER_RG16 = 0x0110002Fu;
    static std::vector<U8> pack12(U32 width, U32 height, const Sample& sample);  //!< BayerRG12p bytes
    static std::vector<U8> pack16(U32 width, U32 height, const Sample& sample, U8 low = 0);  //!< BayerRG16 bytes
    //! The measured value of SDD 3.14 by the test's own count
    static U16 measuredOf(U32 width, U32 height, const Sample& sample, const AeWindow& window, U32 step, F64 fraction);
    //! Pixel format parameter and the geometry the camera reads back for it
    void setFormat(PixelFormat::T format, U32 code, U32 width = WIDTH, U32 height = HEIGHT);
    void softwareAe(bool on);  //!< SOFTWARE_AE, loaded: before a capture start
    //! Values written to ExposureTime after the last AcquisitionStart
    std::vector<U32> exposureWrites();
    ImageInfo lastInfo() const;  //!< metadata of the last product
    //! A frame of one sample value everywhere (BayerRG12p, seeded geometry)
    FrameSpec flatFrame(U16 value, U32 exposureUs);
    //! Store a flat frame; gives its metadata
    ImageInfo storeFlat(U16 value, U32 exposureUs);
    void disconnectPower();  //!< powerOnOut as in a deployment that does not connect it
    //! Tick every stepMs of real time until done or limitMs; gives whether done
    bool tickUntil(const std::function<bool()>& done, U32 limitMs, U32 stepMs = 20);
    Drv::GpioStatus from_powerOnOut_handler(FwIndexType portNum, const Fw::Logic& state) override;
    std::vector<Drv::GpioStatus::T> powerAnswers;  //!< answers of powerOnOut in turn; OP_OK after them
    U32 powerHigh = 0;                             //!< calls with HIGH
    U32 powerLow = 0;                              //!< calls with LOW
    U32 transportCallsAtPower = 0;                 //!< open and control calls seen at the last call
    U64 nextBlock = 1;                             //!< block ID of the next flat frame
    U32 address(const char* feature) const;
    U32 flagsAddress(const char* feature) const;
    SlotState::T state() const;
    void expectFaulted();
    void checkBuffers();  //!< every buffer given was sent or returned
    std::string truthDirectory() const;

    CameraManager component;
    ScriptedTransport camera;
    std::string traceDirectory;
    bool autoBuffer;                                        //!< answer buffer requests at once
    bool refuseBuffer;                                      //!< answer buffer requests with failure
    U32 shortBufferBy;                                      //!< bytes missing from the buffers given
    std::vector<std::unique_ptr<std::vector<U8>>> buffers;  //!< memory of the buffers given
    U32 buffersGiven;
    U32 buffersReturned;
    U32 pendingRequests;  //!< requests not answered
    FwSizeType lastRequestSize;
    U32 noticeBeforeProduct;  //!< products sent after their notice
    // Hooks of the tests against the simulator: a real buffer store and product writer in place of the histories
    std::function<Fw::Buffer(FwSizeType)> bufferSource;    //!< gives the buffer of a product request
    std::function<void(Fw::Buffer&)> bufferSink;           //!< takes a buffer the component returns
    std::function<void(const Fw::Buffer&)> productSink;    //!< takes a product
    U32 productsSunk = 0;
    friend struct SimRig;
    //! Dispatch at most `most` queued messages (one slice of a capture start each)
    void dispatchSome(U32 most) {
        for (U32 i = 0; (i < most) && (this->component.m_queue.getMessagesAvailable() > 0); i++) {
            (void)dispatchOne(this->component);
        }
    }
    U32 droppedCount() const { return this->component.m_dropped; }
    U32 discardedCount() const { return this->component.m_discarded; }
};

}  // namespace Blackfly

#endif
