// ======================================================================
// \title  CameraManager.cpp
// \brief  Controls one camera slot: capture start, image products, capture stop
// ======================================================================
#include "Blackfly/CameraManager/CameraManager.hpp"
#include "Os/RawTime.hpp"

#include <cmath>
#include <cstring>

#include "Fw/Types/Assert.hpp"
#include "Fw/Types/MallocAllocator.hpp"
#include "Fw/Types/String.hpp"
#include "Fw/Types/StringUtils.hpp"
#include "Os/File.hpp"

namespace Blackfly {

namespace {

// Bootstrap registers (GenCP and USB3 Vision)
static constexpr U32 ABRM_GENCP_VERSION = 0x0000u;
static constexpr U32 ABRM_MODEL_NAME = 0x0044u;
static constexpr U32 ABRM_SERIAL_NUMBER = 0x0144u;
static constexpr U32 ABRM_MANIFEST_TABLE_ADDRESS = 0x01D0u;
static constexpr U32 ABRM_SBRM_ADDRESS = 0x01D8u;
// Manifest entry 0 follows the 8-byte entry count; the camera answers a read of a whole entry
static constexpr U32 MANIFEST_ENTRY0 = 8u;
static constexpr U32 MANIFEST_ENTRY_SIZE = 64u;
static constexpr U32 MANIFEST_ENTRY_SHA1 = 0x18u;
static constexpr U32 SBRM_U3V_VERSION = 0x00u;
static constexpr U32 SBRM_MAX_CMD_TRANSFER_LENGTH = 0x14u;
static constexpr U32 SBRM_MAX_ACK_TRANSFER_LENGTH = 0x18u;
static constexpr U32 SBRM_SIRM_ADDRESS = 0x20u;
static constexpr U32 SIRM_INFO = 0x00u;
static constexpr U32 SIRM_CONTROL = 0x04u;
static constexpr U32 SIRM_REQ_LEADER_SIZE = 0x10u;
static constexpr U32 SIRM_REQ_TRAILER_SIZE = 0x14u;
static constexpr U32 SIRM_MAX_LEADER_SIZE = 0x18u;
static constexpr U32 SIRM_PAYLOAD_TRANSFER_SIZE = 0x1Cu;
static constexpr U32 SIRM_PAYLOAD_TRANSFER_COUNT = 0x20u;
static constexpr U32 SIRM_PAYLOAD_FINAL_TRANSFER1_SIZE = 0x24u;
static constexpr U32 SIRM_PAYLOAD_FINAL_TRANSFER2_SIZE = 0x28u;
static constexpr U32 SIRM_MAX_TRAILER_SIZE = 0x2Cu;
static constexpr U32 SIRM_STREAM_ENABLE = 0x1u;
static constexpr U32 MAX_ALIGNMENT_SHIFT = 20;  // alignment of at most one payload transfer

// Camera identity
static constexpr U32 EXPECTED_GENCP_VERSION = 0x00010000u;
static constexpr U32 EXPECTED_U3V_VERSION = 0x00010000u;
static constexpr U32 MIN_TRANSFER_LENGTH = 64;
const char* const EXPECTED_MODEL = "Blackfly S BFS-U3-244S8C";
const U8 EXPECTED_SHA1[CameraManager::SHA1_SIZE] = {0xad, 0x43, 0x70, 0x39, 0x7b, 0xe7, 0xc6, 0x0b, 0x6c, 0x00,
                                                    0xaf, 0x21, 0xb3, 0xba, 0xa2, 0x40, 0x54, 0xda, 0xeb, 0xf1};

static constexpr U32 PIXELS_HEADER_SIZE = sizeof(FwDpIdType) + sizeof(FwSizeStoreType);

// Chunk data (SDD 3.13)
static constexpr U32 CHUNK_ID_IMAGE = 0x00000001u;
static constexpr U32 CHUNK_ID_EXPOSURE_TIME = 0x05040008u;
static constexpr U32 CHUNK_ID_GAIN = 0x05200009u;
static constexpr U32 CHUNK_TAIL_SIZE = 8;   // chunk id and data length
static constexpr U32 CHUNK_VALUE_SIZE = 4;  // data of the exposure time and gain chunks

// Pixel formats of the 12-bit samples (PFNC)
static constexpr U32 PFNC_BAYER_RG12P = 0x010C0059u;
static constexpr U32 PFNC_BAYER_RG16 = 0x0110002Fu;
// Largest read-back width or height taken at a capture start
static constexpr U32 IMAGE_SIDE_MAX = 65535;
// Clock of every wait of this file: one a change of the system time does not move, where the platform names one
#if defined(TGT_OS_TYPE_LINUX) || defined(TGT_OS_TYPE_DARWIN)
static constexpr Os::RawTimeSource WAIT_CLOCK = Os::RAWTIME_MONOTONIC;
#else
static constexpr Os::RawTimeSource WAIT_CLOCK = Os::RAWTIME_DEFAULT;
#endif
static constexpr U32 SAMPLE_VALUES = 4096;
static constexpr U32 SAMPLE_MAX = 4095;

// Defaults of the slot parameters: those of the model (checked by the unit test SlotDefaults)
static constexpr F32 DEFAULT_AE_FRACTION = 0.01f;
static constexpr F32 DEFAULT_AE_TARGET = 3693.5f;
static constexpr F32 DEFAULT_AE_BAND = 0.05f;
static constexpr U16 DEFAULT_AE_CLIP = 4095;
static constexpr F32 DEFAULT_AE_DESATURATION = 10.0f;
static constexpr F32 DEFAULT_AE_BLACK = 20.0f;
static constexpr F64 DEFAULT_AE_EXPOSURE_MIN = 0.0;
static constexpr F64 DEFAULT_AE_EXPOSURE_MAX = 100000.0;
static constexpr U32 DEFAULT_AE_STEP = 1;
static constexpr U32 DEFAULT_POWER_ON_WAIT = 10;
static constexpr F64 AE_WRITE_DELTA_US = 0.5;

U32 getU32(const U8* bytes) {
    return static_cast<U32>(bytes[0]) | (static_cast<U32>(bytes[1]) << 8) | (static_cast<U32>(bytes[2]) << 16) |
           (static_cast<U32>(bytes[3]) << 24);
}

//! Whether an exchange ended without an acknowledgement
bool notAcknowledged(ControlStatus::T status) {
    return (status == ControlStatus::TIMEOUT) || (status == ControlStatus::DISCONNECTED) ||
           (status == ControlStatus::IO_ERROR);
}

bool sameBits(F32 a, F32 b) {
    return std::memcmp(&a, &b, sizeof a) == 0;
}

bool sameBits(F64 a, F64 b) {
    return std::memcmp(&a, &b, sizeof a) == 0;
}

bool sameWindow(const AeWindow& a, const AeWindow& b) {
    return (a.get_offsetX() == b.get_offsetX()) && (a.get_offsetY() == b.get_offsetY()) &&
           (a.get_width() == b.get_width()) && (a.get_height() == b.get_height());
}
static constexpr U32 U32_MAX = 0xFFFFFFFFu;

//! Register value of an enumeration entry of the static table
U32 entryValue(const RegisterTable::Feature& feature, const char* name) {
    U32 value = 0;
    bool found = false;
    for (U32 i = 0; (i < feature.entryCount) && (not found); i++) {
        const RegisterTable::EnumEntry& entry = RegisterTable::ENTRIES[feature.entryOffset + i];
        if (std::strcmp(entry.name, name) == 0) {
            value = entry.value;
            found = true;
        }
    }
    FW_ASSERT(found);
    return value;
}

const RegisterTable::Feature* mustFind(const char* name) {
    const RegisterTable::Feature* const feature = RegisterTable::find(name);
    FW_ASSERT(feature != nullptr);
    return feature;
}

bool endsWith(const char* text, const char* suffix) {
    const FwSizeType textLength = std::strlen(text);
    const FwSizeType suffixLength = std::strlen(suffix);
    return (textLength >= suffixLength) && (std::strcmp(&text[textLength - suffixLength], suffix) == 0);
}

ControlStatus::T fromTransport(TransportStatus status) {
    ControlStatus::T result = ControlStatus::IO_ERROR;
    if (status == TransportStatus::OK) {
        result = ControlStatus::OK;
    } else if (status == TransportStatus::TIMEOUT) {
        result = ControlStatus::TIMEOUT;
    } else if (status == TransportStatus::DISCONNECTED) {
        result = ControlStatus::DISCONNECTED;
    } else {
        // every other status is an error
    }
    return result;
}

}  // namespace

// ----------------------------------------------------------------------
// Construction and setup
// ----------------------------------------------------------------------

CameraManager::CameraManager(const char* const compName)
    : CameraManagerComponentBase(compName),
      m_configured(false),
      m_slot(0),
      m_backend(Backend::USB3),
      m_tickPeriodMs(1000),
      m_maxPayloadBytes(0),
      m_transport(nullptr),
      m_socketHold(nullptr),
      m_requestTime(WAIT_CLOCK),
      m_tryTime(WAIT_CLOCK),
      m_socketHoldSize(0),
      m_state(SlotState::IDLE),
      m_sequence(0),
      m_imageIndex(0),
      m_ticksSinceImage(0),
      m_armed(false),
      m_bufferRequested(false),
      m_haveBuffer(false),
      m_stored(0),
      m_lastAction(AeAction::OFF),
      m_dropped(0),
      m_discarded(0),
      m_droppedBase(0),
      m_discardedBase(0),
      m_chunkDiscards(0),
      m_closePending(false),
      m_parametersLocked(0),
      m_cameraSerial(0),
      m_sbrm(0),
      m_sirm(0),
      m_manifest(0),
      m_acquisitionStart(nullptr),
      m_acquisitionStop(nullptr),
      m_acquisitionMode(nullptr),
      m_chunkModeActive(nullptr),
      m_transferControlMode(nullptr),
      m_payloadSize(nullptr),
      m_resultingFrameRate(nullptr),
      m_offsetX(nullptr),
      m_offsetY(nullptr),
      m_chunkSelector(nullptr),
      m_chunkEnable(nullptr),
      m_lutEnable(nullptr),
      m_exposureTime(nullptr),
      m_gain(nullptr),
      m_readerStarted(false),
      m_readerDone(0),
      m_waitHook(nullptr),
      m_waitHookArgument(nullptr) {
    (void)std::memset(&this->m_start, 0, sizeof this->m_start);
    this->m_start.step = StartStep::OPEN;
    this->m_start.failResult.status = ControlStatus::OK;
    (void)std::memset(&this->m_frame, 0, sizeof this->m_frame);
    this->m_frame.pixelFormat = static_cast<PixelFormat::T>(0);
    (void)std::memset(&this->m_reader, 0, sizeof this->m_reader);
    (void)std::memset(this->m_leader, 0, sizeof this->m_leader);
    (void)std::memset(this->m_trailer, 0, sizeof this->m_trailer);
    (void)std::memset(this->m_scratch, 0, sizeof this->m_scratch);
    (void)std::memset(this->m_chunks, 0, sizeof this->m_chunks);
    (void)std::memset(this->m_histogram, 0, sizeof this->m_histogram);
    (void)std::memset(&this->m_storedInfo, 0, sizeof this->m_storedInfo);
    (void)std::memset(&this->m_ae, 0, sizeof this->m_ae);
    this->m_slotPrm.fraction = DEFAULT_AE_FRACTION;
    this->m_slotPrm.target = DEFAULT_AE_TARGET;
    this->m_slotPrm.band = DEFAULT_AE_BAND;
    this->m_slotPrm.clip = DEFAULT_AE_CLIP;
    this->m_slotPrm.desaturation = DEFAULT_AE_DESATURATION;
    this->m_slotPrm.black = DEFAULT_AE_BLACK;
    this->m_slotPrm.exposureMinUs = DEFAULT_AE_EXPOSURE_MIN;
    this->m_slotPrm.exposureMaxUs = DEFAULT_AE_EXPOSURE_MAX;
    this->m_slotPrm.window = AeWindow(0, 0, 0, 0);
    this->m_slotPrm.step = DEFAULT_AE_STEP;
    this->m_slotPrm.hold = Fw::On::OFF;
    this->m_slotPrm.autoPower = Fw::On::OFF;
    this->m_slotPrm.powerOnWaitS = DEFAULT_POWER_ON_WAIT;
    this->m_checkedPrm = this->m_slotPrm;
    this->m_reader.prmChanged = true;
    this->m_reader.ae.fraction = DEFAULT_AE_FRACTION;
    this->m_reader.ae.step = DEFAULT_AE_STEP;
}

CameraManager::~CameraManager() {
    this->stopReader();
    // The memory of a reader that has not ended its call is left to it
    if ((this->m_socketHold != nullptr) && (not this->m_readerStarted)) {
        Fw::MallocAllocator allocator;
        allocator.deallocate(0, this->m_socketHold);
        this->m_socketHold = nullptr;
    }
}

void CameraManager::configure(U8 slot,
                              Backend::T backend,
                              const char* device,
                              const char* traceDirectory,
                              U32 tickPeriodMs,
                              U32 maxPayloadBytes) {
    FW_ASSERT(device != nullptr);
    FW_ASSERT(not this->m_configured);
    if (backend == Backend::USB3) {
        this->m_usb.setup(device, UsbCalls::libusb());
        this->configureWithTransport(slot, backend, this->m_usb, traceDirectory, tickPeriodMs, maxPayloadBytes);
    } else {
        FW_ASSERT(backend == Backend::SOCKET, static_cast<FwAssertArgType>(backend));
        // The only allocation of the component: at startup, for the socket transport
        Fw::MallocAllocator allocator;
        FwSizeType size = SocketTransport::MAX_PAYLOAD;
        bool recoverable = false;
        this->m_socketHold = static_cast<U8*>(allocator.allocate(0, size, recoverable));
        FW_ASSERT(this->m_socketHold != nullptr);
        FW_ASSERT(size >= SocketTransport::MAX_PAYLOAD, static_cast<FwAssertArgType>(size));
        this->m_socketHoldSize = size;
        this->m_socket.setup(device, this->m_socketHold, SocketTransport::MAX_PAYLOAD);
        this->configureWithTransport(slot, backend, this->m_socket, traceDirectory, tickPeriodMs, maxPayloadBytes);
    }
}

void CameraManager::configureWithTransport(U8 slot,
                                           Backend::T backend,
                                           CameraTransport& transport,
                                           const char* traceDirectory,
                                           U32 tickPeriodMs,
                                           U32 maxPayloadBytes) {
    FW_ASSERT(not this->m_configured);
    FW_ASSERT(slot <= Cfg::MAX_SLOT, static_cast<FwAssertArgType>(slot));
    FW_ASSERT(traceDirectory != nullptr);
    // A directory name that does not fit would be cut, and the trace written somewhere else
    FW_ASSERT(Fw::StringUtils::string_length(traceDirectory, Fw::FileNameString::STRING_SIZE + 1) <=
              Fw::FileNameString::STRING_SIZE);
    FW_ASSERT(tickPeriodMs > 0);
    FW_ASSERT(maxPayloadBytes > 0);
    // The ticks that arrive while the thread is busy must leave room for the messages whose port asserts when full
    const U32 ticksWhileBusy =
        (Cfg::BUSY_MAX_MS / tickPeriodMs) + (((Cfg::BUSY_MAX_MS % tickPeriodMs) != 0) ? 1u : 0u) + 1u;
    FW_ASSERT(this->m_queue.getDepth() >= (static_cast<FwSizeType>(ticksWhileBusy) + Cfg::QUEUE_RESERVE),
              static_cast<FwAssertArgType>(this->m_queue.getDepth()), static_cast<FwAssertArgType>(tickPeriodMs));
    this->m_slot = slot;
    this->m_backend = backend;
    this->m_transport = &transport;
    this->m_traceDirectory = traceDirectory;
    this->m_tickPeriodMs = tickPeriodMs;
    this->m_maxPayloadBytes = maxPayloadBytes;
    this->m_control.setTransport(&transport);
    this->m_acquisitionStart = mustFind("AcquisitionStart");
    this->m_acquisitionStop = mustFind("AcquisitionStop");
    this->m_acquisitionMode = mustFind("AcquisitionMode");
    this->m_chunkModeActive = mustFind("ChunkModeActive");
    this->m_transferControlMode = mustFind("TransferControlMode");
    this->m_payloadSize = mustFind("PayloadSize");
    this->m_resultingFrameRate = mustFind("AcquisitionResultingFrameRate");
    this->m_offsetX = mustFind("OffsetX");
    this->m_offsetY = mustFind("OffsetY");
    this->m_chunkSelector = mustFind("ChunkSelector");
    this->m_chunkEnable = mustFind("ChunkEnable");
    // Not in the register table of this revision (SDD section 7): the row is written once the table has it
    this->m_lutEnable = RegisterTable::find("LUTEnable");
    this->m_exposureTime = mustFind("ExposureTime");
    this->m_gain = mustFind("Gain");
    const Os::Task::Arguments arguments(Fw::String("CameraReader"), &CameraManager::readerEntry, this);
    const Os::Task::Status status = this->m_readerTask.start(arguments);
    FW_ASSERT(status == Os::Task::OP_OK, static_cast<FwAssertArgType>(status));
    this->m_readerStarted = true;
    this->m_configured = true;
}

void CameraManager::stopReader() {
    if (this->m_readerStarted) {
        this->m_readerLock.lock();
        this->m_reader.stop = true;
        this->m_reader.exit = true;
        this->m_readerWake.notifyAll();
        bool inCall = this->m_reader.call != ReaderCall::NONE;
        this->m_readerLock.unLock();
        // A reader inside a handed call has the transport: the call is given STOP_MAX_MS by the clock to end
        Os::RawTime begin(WAIT_CLOCK);
        bool clock = begin.now() == Os::RawTime::OP_OK;
        for (U32 pass = 0; (pass <= Cfg::STOP_MAX_MS) && inCall && clock; pass++) {
            (void)Os::Task::delay(Fw::TimeInterval(0, 1000));
            this->m_readerLock.lock();
            inCall = this->m_reader.call != ReaderCall::NONE;
            this->m_readerLock.unLock();
            Os::RawTime now(WAIT_CLOCK);
            U32 elapsedUs = 0;
            clock = (now.now() == Os::RawTime::OP_OK) && (now.getDiffUsec(begin, elapsedUs) == Os::RawTime::OP_OK) &&
                    (elapsedUs < (Cfg::STOP_MAX_MS * 1000u));
        }
        // A call that has not ended keeps the reader and the transport: a later stopReader() joins it
        if (not inCall) {
            if ((this->m_transport != nullptr) && this->m_transport->isOpen()) {
                this->m_transport->setStreamStopping(true);
                (void)this->m_transport->streamReset();
            }
            (void)this->m_readerTask.join();
            this->m_readerStarted = false;
            if (this->m_transport != nullptr) {
                this->m_transport->close();
            }
        }
    }
}

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

void CameraManager::count(U32& counter, U32 amount) {
    counter = (amount > (U32_MAX - counter)) ? U32_MAX : (counter + amount);
}

U32 CameraManager::ackTimeoutMs() {
    Fw::ParamValid valid = Fw::ParamValid::INVALID;
    return this->paramGet_ACK_TIMEOUT(valid);
}

void CameraManager::setState(SlotState::T state) {
    this->m_state = state;
    if (state != SlotState::CAPTURING) {
        this->m_armed = false;
        this->m_start.armPending = false;
    }
    this->statusOut_out(0, this->m_slot, state);
    this->tlmWrite_State(state);
}

void CameraManager::writeChannels() {
    this->m_readerLock.lock();
    const U32 missed = this->m_reader.missed;
    this->m_readerLock.unLock();
    this->tlmWrite_State(this->m_state);
    this->tlmWrite_SlotBackend(this->m_backend);
    this->tlmWrite_Sequence(this->m_sequence);
    this->tlmWrite_ImagesStored(this->m_stored);
    this->tlmWrite_ImagesDropped(this->m_dropped);
    this->tlmWrite_ImagesDiscarded(this->m_discarded);
    this->tlmWrite_CameraFramesMissed(missed);
    this->tlmWrite_ParametersLocked(this->m_parametersLocked);
    this->tlmWrite_PayloadSize(this->m_frame.payloadSize);
    this->tlmWrite_ResultingFrameRate(this->m_start.frameRateHz);
    this->tlmWrite_CameraSerial(this->m_cameraSerial);
    this->tlmWrite_ControlTraceEntries(this->m_control.traceCount());
}

bool CameraManager::waitParked() {
    bool parked = false;
    Os::RawTime begin(WAIT_CLOCK);
    bool clock = begin.now() == Os::RawTime::OP_OK;
    for (U32 pass = 0; (pass <= Cfg::READER_PARK_MS) && (not parked); pass++) {
        this->m_readerLock.lock();
        parked = not this->m_reader.release;
        this->m_readerLock.unLock();
        // The wait is counted in time, not in sleeps: a sleep of 1 ms takes longer
        Os::RawTime now(WAIT_CLOCK);
        U32 elapsedUs = 0;
        clock = clock && (now.now() == Os::RawTime::OP_OK) && (now.getDiffUsec(begin, elapsedUs) == Os::RawTime::OP_OK);
        if (parked || (not clock) || (elapsedUs >= (Cfg::READER_PARK_MS * 1000u))) {
            break;
        }
        (void)Os::Task::delay(Fw::TimeInterval(0, 1000));
    }
    return parked;
}

bool CameraManager::parkReader() {
    this->m_readerLock.lock();
    this->m_reader.stop = true;
    this->m_readerLock.unLock();
    if (this->m_transport->isOpen()) {
        this->m_transport->setStreamStopping(true);
        (void)this->m_transport->streamReset();
    }
    return this->waitParked();
}

void CameraManager::shutStream() {
    if (this->parkReader()) {
        this->m_transport->close();
        this->m_closePending = false;
    } else {
        // The transport is closed only under a parked reader: the next capture start closes it
        this->m_closePending = true;
    }
    this->returnBuffer();
}

void CameraManager::returnBuffer() {
    this->m_readerLock.lock();
    const bool parked = not this->m_reader.release;
    if (parked) {
        this->m_reader.armed = false;
        this->m_reader.pixels = nullptr;
    }
    this->m_readerLock.unLock();
    // A reader that did not park may still write the buffer: it is kept until the next capture start
    if (this->m_haveBuffer && parked) {
        this->m_haveBuffer = false;
        this->bufferReturnOut_out(0, this->m_buffer);
    }
}

void CameraManager::requestBuffer() {
    if ((this->m_state == SlotState::CAPTURING) && (not this->m_haveBuffer) && (not this->m_bufferRequested)) {
        this->m_bufferRequested = true;
        this->dpRequest_Image(SIZE_OF_Info_RECORD + SIZE_OF_Pixels_RECORD(this->m_storedInfo.imageBytes));
    }
}

void CameraManager::armBuffer() {
    FW_ASSERT(this->m_haveBuffer);
    U8* const pixels =
        &this->m_buffer.getData()[Fw::DpContainer::DATA_OFFSET + SIZE_OF_Info_RECORD + PIXELS_HEADER_SIZE];
    this->m_readerLock.lock();
    this->m_reader.pixels = pixels;
    this->m_reader.armed = true;
    this->m_readerLock.unLock();
}

// ----------------------------------------------------------------------
// Handlers
// ----------------------------------------------------------------------

void CameraManager::captureIn_handler(FwIndexType portNum, bool start, U32 sequence) {
    (void)portNum;
    FW_ASSERT(this->m_configured);
    this->takeParameters();
    if (start) {
        if ((this->m_state == SlotState::CAPTURING) || this->m_start.active) {
            this->log_WARNING_LO_CaptureStartIgnored(sequence, this->m_sequence);
        } else {
            this->m_control.clearTrace();
            this->m_sequence = sequence;
            (void)std::memset(&this->m_start, 0, sizeof this->m_start);
            this->m_start.active = true;
            this->m_start.step = StartStep::OPEN;
            this->m_start.phase = Phase::BEGIN;
            this->m_start.failResult.status = ControlStatus::OK;
            this->m_start.failOpenStatus = ControlStatus::OK;
            this->m_start.failStep = StartStep::OPEN;
            this->m_start.lutDone = this->m_lutEnable == nullptr;
            Fw::ParamValid valid = Fw::ParamValid::INVALID;
            this->m_start.softwareAe = this->paramGet_SOFTWARE_AE(valid) == Fw::On::ON;
            this->m_start.autoPower = this->m_slotPrm.autoPower == Fw::On::ON;
            this->m_start.powerWaitS = this->m_slotPrm.powerOnWaitS;
            // A clock that fails ends the search for the camera at the first failed try
            (void)this->m_requestTime.now();
            (void)this->m_tryTime.now();
            this->m_parametersLocked = 0;
            this->log_WARNING_LO_ImageDiscarded_ThrottleClear();
            this->log_WARNING_HI_ChunkDataMissing_ThrottleClear();
            this->log_WARNING_LO_ImagesDroppedNoBuffer_ThrottleClear();
            this->tlmWrite_Sequence(sequence);
            this->startStep_internalInterfaceInvoke(sequence);
        }
    } else if (this->m_start.active) {
        // The start ends here: no exchange is waited for
        this->m_start.active = false;
        this->closeDuringStart();
        this->log_ACTIVITY_HI_CaptureStartAbandoned(this->m_sequence);
        this->setState(SlotState::IDLE);
    } else if (this->m_state == SlotState::CAPTURING) {
        this->m_readerLock.lock();
        this->m_reader.stop = true;
        this->m_readerLock.unLock();
        this->m_transport->setStreamStopping(true);
        GenCpControl::Result result = this->m_control.writeU32(
            this->m_acquisitionStop->address, this->m_acquisitionStop->commandValue, this->ackTimeoutMs());
        (void)this->m_transport->streamReset();
        const bool parked = this->waitParked();
        this->reportDrops();
        if ((result.status == ControlStatus::OK) && parked) {
            this->returnBuffer();
            this->log_ACTIVITY_HI_CaptureStopped(this->m_sequence, this->m_stored,
                                                 this->m_dropped - this->m_droppedBase,
                                                 this->m_discarded - this->m_discardedBase);
            this->setState(SlotState::IDLE);
        } else {
            if (result.status == ControlStatus::OK) {
                // Acknowledged, but the reader did not park in time
                result.status = ControlStatus::TIMEOUT;
            }
            this->log_WARNING_HI_CaptureStopFailed(result.status, result.gencpStatus);
            if (parked) {
                this->m_transport->close();
            } else {
                this->m_closePending = true;
            }
            this->returnBuffer();
            this->setState(SlotState::FAULTED);
        }
        this->writeChannels();
    } else {
        this->log_ACTIVITY_LO_CaptureStopIgnored(this->m_state);
    }
}

void CameraManager::closeDuringStart() {
    this->m_readerLock.lock();
    const bool parked = not this->m_reader.release;
    const bool inCall = this->m_reader.call != ReaderCall::NONE;
    this->m_readerLock.unLock();
    if (inCall) {
        // The reader has the transport and closes it when its call returns
        this->m_closePending = false;
    } else if (parked) {
        this->m_transport->close();
        this->m_closePending = false;
    } else {
        // The reader of an earlier capture still uses the transport: the next capture start closes it
        this->m_closePending = true;
    }
}

void CameraManager::pingIn_handler(FwIndexType portNum, U32 key) {
    (void)portNum;
    this->pingOut_out(0, key);
}

void CameraManager::schedIn_handler(FwIndexType portNum, U32 context) {
    (void)portNum;
    (void)context;
    this->takeParameters();
    if (this->m_start.active && this->m_start.waiting) {
        this->powerTick();
    }
    if ((this->m_start.active || this->m_start.armPending) && this->m_start.stepLost) {
        this->m_start.stepLost = false;
        this->startStep_internalInterfaceInvoke(this->m_sequence);
    }
    // Before the timeout is counted: frames dropped for lack of a buffer show that the camera delivers
    this->reportDrops();
    if (this->m_state == SlotState::CAPTURING) {
        Fw::ParamValid valid = Fw::ParamValid::INVALID;
        const U32 timeoutMs = this->paramGet_IMAGE_TIMEOUT(valid);
        // Ticks of the timeout, rounded up
        const U32 limit = (timeoutMs / this->m_tickPeriodMs) + (((timeoutMs % this->m_tickPeriodMs) != 0) ? 1u : 0u);
        if (this->m_armed) {
            count(this->m_ticksSinceImage, 1);
        }
        // The fault is raised by the tick after the limit: never before the timeout has passed
        if (this->m_armed && (this->m_ticksSinceImage > limit)) {
            this->log_WARNING_HI_ImageTimeout(timeoutMs, this->m_stored);
            this->shutStream();
            this->setState(SlotState::FAULTED);
        } else {
            this->requestBuffer();
        }
    }
    this->writeChannels();
}

void CameraManager::frameReceived_internalInterfaceHandler(U32 sequence,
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
                                                           U16 measuredValue) {
    this->takeParameters();
    if ((this->m_state != SlotState::CAPTURING) || (sequence != this->m_sequence) || (not this->m_haveBuffer)) {
        // A frame of a capture that ended: its buffer was returned when the capture ended
        return;
    }
    this->m_ticksSinceImage = 0;
    if (discard) {
        count(this->m_discarded, 1);
        this->log_WARNING_LO_ImageDiscarded(blockId, reason, got, expected);
        if (reason == DiscardReason::CHUNK_DATA) {
            // The first of the sequence and every CHUNK_DISCARD_REPORT_IMAGES-th after it: a camera that sends no
            // chunk data loses every image, which ImageDiscarded reports for the first ten only
            if ((this->m_chunkDiscards % Cfg::CHUNK_DISCARD_REPORT_IMAGES) == 0) {
                this->log_WARNING_HI_ChunkDataMissing(this->m_slot, this->m_sequence, this->m_chunkDiscards + 1);
            }
            count(this->m_chunkDiscards, 1);
        }
        this->armBuffer();
        return;
    }
    this->m_readerLock.lock();
    const StreamFraming::Leader leader = this->m_reader.doneLeader;
    this->m_readerLock.unLock();
    AeAction::T action = AeAction::OFF;
    bool limited = false;
    U16 value = 0;
    if (this->m_ae.on && measured) {
        value = measuredValue;
        this->autoExpose(exposureTime, measuredValue, action, limited);
        this->tlmWrite_AeMeasuredValue(value);
    }
    this->m_lastAction = action;
    this->tlmWrite_AeLastAction(action);
    this->tlmWrite_AeLimited(limited);
    this->tlmWrite_AeImageExposure(exposureTime);
    const ImageInfo info(this->m_slot, this->m_sequence, this->m_imageIndex,
                         Fw::TimeValue(captureTime.getTimeBase(), captureTime.getContext(), captureTime.getSeconds(),
                                       captureTime.getUSeconds()),
                         leader.width, leader.height, leader.offsetX, leader.offsetY, this->m_frame.pixelFormat,
                         leader.pixelFormat, blockId, cameraTimestamp, exposureTime, gain, action, limited, value,
                         this->m_storedInfo.blackLevel, this->m_slotPrm.black);
    DpContainer container(this->getIdBase() + ContainerId::Image, this->m_buffer, this->getIdBase());
    container.setPriority(ContainerPriority::Image);
    const Fw::SerializeStatus infoStatus = container.serializeRecord_Info(info);
    FW_ASSERT(infoStatus == Fw::FW_SERIALIZE_OK, static_cast<FwAssertArgType>(infoStatus));
    // The Pixels record header: the pixels are already behind it
    Fw::ExternalSerializeBuffer header(&this->m_buffer.getData()[Fw::DpContainer::DATA_OFFSET + SIZE_OF_Info_RECORD],
                                       PIXELS_HEADER_SIZE);
    Fw::SerializeStatus headerStatus =
        header.serializeFrom(static_cast<FwDpIdType>(this->getIdBase() + RecordId::Pixels));
    FW_ASSERT(headerStatus == Fw::FW_SERIALIZE_OK, static_cast<FwAssertArgType>(headerStatus));
    headerStatus = header.serializeFrom(static_cast<FwSizeStoreType>(this->m_storedInfo.imageBytes));
    FW_ASSERT(headerStatus == Fw::FW_SERIALIZE_OK, static_cast<FwAssertArgType>(headerStatus));
    container.setDataSize(SIZE_OF_Info_RECORD + SIZE_OF_Pixels_RECORD(this->m_storedInfo.imageBytes));
    this->imageStoredOut_out(0, this->m_slot, this->m_sequence, this->m_imageIndex, captureTime, false);
    this->m_haveBuffer = false;
    this->dpSend(container, captureTime);
    count(this->m_imageIndex, 1);
    count(this->m_stored, 1);
    this->tlmWrite_ImagesStored(this->m_stored);
    this->requestBuffer();
}

void CameraManager::framesDropped_internalInterfaceHandler(U32 count_) {
    // The count of the message is not used: a message lost to a full queue leaves its drops pending
    (void)count_;
    this->reportDrops();
}

void CameraManager::reportDrops() {
    this->m_readerLock.lock();
    const U32 pending = this->m_reader.pendingDrops;
    this->m_reader.pendingDrops = 0;
    this->m_readerLock.unLock();
    if (pending > 0) {
        // The camera delivers frames: a store that gives no buffer is not an image timeout
        this->m_ticksSinceImage = 0;
        count(this->m_dropped, pending);
        this->log_WARNING_LO_ImagesDroppedNoBuffer(pending);
        this->tlmWrite_ImagesDropped(this->m_dropped);
    }
}

void CameraManager::streamFailed_internalInterfaceHandler(U32 sequence, const Blackfly::StreamFault& fault) {
    if ((this->m_state == SlotState::CAPTURING) && (sequence == this->m_sequence)) {
        this->shutStream();
        if (fault == StreamFault::DISCONNECTED) {
            this->log_WARNING_HI_CameraDisconnected(this->m_backend);
        } else {
            this->log_WARNING_HI_StreamFailed(fault);
        }
        this->setState(SlotState::FAULTED);
        this->writeChannels();
    }
}

void CameraManager::startStep_overflowHook(U32 sequence) {
    (void)sequence;
    // Sent again at the next tick
    this->m_start.stepLost = true;
}

void CameraManager::startStep_internalInterfaceHandler(U32 sequence) {
    if (this->m_start.armPending && (sequence == this->m_sequence)) {
        // ARM: the ticks queued during the start were handled before this message
        this->m_start.armPending = false;
        if (this->m_state == SlotState::CAPTURING) {
            this->m_ticksSinceImage = 0;
            this->m_armed = true;
        }
        return;
    }
    if ((not this->m_start.active) || (sequence != this->m_sequence)) {
        return;
    }
    this->takeParameters();
    if (this->m_start.waiting) {
        if (not this->m_start.retrySent) {
            // Not the message of a try: the next try is sent by a tick
            return;
        }
        this->m_start.waiting = false;
        this->m_start.retrySent = false;
        (void)this->m_tryTime.now();
    }
    const U32 before = this->m_start.waitedMs;
    this->m_start.sliceEnd = false;
    // A slice ends on the acknowledgement waits it counted or on the time it took, whichever comes first:
    // the time includes control writes, which the waits do not
    Os::RawTime begin(WAIT_CLOCK);
    const bool clock = begin.now() == Os::RawTime::OP_OK;
    U32 elapsedUs = 0;
    for (U32 op = 0;
         (op < MAX_OPS_PER_SLICE) && this->m_start.active && (not this->m_start.sliceEnd) &&
         ((this->m_start.waitedMs - before) < Cfg::START_SLICE_MS) && (elapsedUs < (Cfg::START_SLICE_MS * 1000u));
         op++) {
        this->advance();
        Os::RawTime now(WAIT_CLOCK);
        if ((not clock) || (now.now() != Os::RawTime::OP_OK) ||
            (now.getDiffUsec(begin, elapsedUs) != Os::RawTime::OP_OK)) {
            // No clock: one operation to a slice
            elapsedUs = Cfg::START_SLICE_MS * 1000u;
        }
    }
    if (this->m_start.active && (not this->m_start.waiting)) {
        this->startStep_internalInterfaceInvoke(sequence);
    }
}

void CameraManager::DUMP_CONTROL_TRACE_cmdOverflowHook(FwOpcodeType opCode, U32 cmdSeq) {
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::BUSY);
}

void CameraManager::DUMP_CONTROL_TRACE_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) {
    Fw::FileNameString name;
    const Fw::FormatStatus formatted =
        name.format("%s/ControlTrace_slot%u_seq%u.txt", this->m_traceDirectory.toChar(),
                    static_cast<unsigned>(this->m_slot), static_cast<unsigned>(this->m_sequence));
    Os::File file;
    // A name that does not fit is not opened: the file would be written under a cut name
    Os::File::Status status = Os::File::BAD_SIZE;
    if (formatted == Fw::FormatStatus::SUCCESS) {
        status = file.open(name.toChar(), Os::File::OPEN_CREATE, Os::File::OVERWRITE);
    }
    const U32 entries = this->m_control.traceCount();
    for (U32 i = 0; (i < entries) && (status == Os::File::OP_OK); i++) {
        const GenCpControl::TraceEntry& entry = this->m_control.traceEntry(i);
        Fw::String line;
        (void)line.format("%u command 0x%04X address 0x%08X length %u status %u gencp 0x%04X waited %u pending %u\n",
                          static_cast<unsigned>(i), static_cast<unsigned>(entry.command),
                          static_cast<unsigned>(entry.address), static_cast<unsigned>(entry.length),
                          static_cast<unsigned>(entry.status), static_cast<unsigned>(entry.gencpStatus),
                          static_cast<unsigned>(entry.waitedMs), static_cast<unsigned>(entry.pendingAcks));
        const FwSizeType length = line.length();
        FwSizeType written = length;
        status = file.write(reinterpret_cast<const U8*>(line.toChar()), written, Os::File::WAIT);
        if ((status == Os::File::OP_OK) && (written != length)) {
            status = Os::File::NO_SPACE;
        }
    }
    file.close();
    if (status == Os::File::OP_OK) {
        this->log_ACTIVITY_HI_ControlTraceDumped(name, entries);
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
    } else {
        this->log_WARNING_HI_ControlTraceDumpFailed(name, static_cast<I32>(status));
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
    }
}

void CameraManager::dpRecv_Image_handler(DpContainer& container, Fw::Success::T status) {
    this->m_bufferRequested = false;
    if (status == Fw::Success::SUCCESS) {
        const Fw::Buffer buffer = container.getBuffer();
        const FwSizeType needed = Fw::DpContainer::getPacketSizeForDataSize(
            SIZE_OF_Info_RECORD + SIZE_OF_Pixels_RECORD(this->m_storedInfo.imageBytes));
        if ((this->m_state == SlotState::CAPTURING) && (not this->m_haveBuffer) && (buffer.getData() != nullptr) &&
            (buffer.getSize() >= needed)) {
            this->m_buffer = buffer;
            this->m_haveBuffer = true;
            this->armBuffer();
        } else {
            Fw::Buffer returned = buffer;
            this->bufferReturnOut_out(0, returned);
        }
    }
}

// The time limits of SDD 3.6: a stop is one control write, one acknowledgement wait, one stream reset and one
// wait for the reader; a start slice is the slice limit plus one more write and acknowledgement
static_assert((Cfg::CONTROL_WRITE_MAX_MS + Cfg::ACK_WAIT_MAX_MS + Cfg::STREAM_RESET_MAX_MS + Cfg::READER_PARK_MS) <=
                  Cfg::STOP_MAX_MS,
              "capture stop exceeds its limit");
static_assert(Cfg::STOP_MAX_MS <= 1500, "REQ-CamMgr-043");
static_assert((Cfg::START_SLICE_MS + Cfg::CONTROL_WRITE_MAX_MS + Cfg::ACK_WAIT_MAX_MS + Cfg::STREAM_RESET_MAX_MS) <=
                  Cfg::BUSY_MAX_MS,
              "REQ-CamMgr-049");
// A call handed to the reader task is alone in its message
static_assert(Cfg::OPEN_WAIT_MAX_MS <= Cfg::BUSY_MAX_MS, "REQ-CamMgr-049");
static_assert(Cfg::BUSY_MAX_MS == 1500, "REQ-CamMgr-049");

// ----------------------------------------------------------------------
// Capture start
// ----------------------------------------------------------------------

bool CameraManager::budgetLeft(U32 address) {
    const bool left = this->m_start.waitedMs <= Cfg::START_BUDGET_MS;
    if (not left) {
        this->m_start.failAddress = address;
        this->m_start.failResult.status = ControlStatus::TIMEOUT;
        this->m_start.failResult.gencpStatus = 0;
        this->m_start.failResult.waitedMs = 0;
    }
    return left;
}

bool CameraManager::noteExchange(U32 address, const GenCpControl::Result& result) {
    count(this->m_start.waitedMs, result.waitedMs);
    const bool ok = result.status == ControlStatus::OK;
    if (ok || (result.status == ControlStatus::REFUSED)) {
        if (not this->m_start.answered) {
            // The budget of the start counts from the first exchange the camera answers
            this->m_start.waitedMs = result.waitedMs;
        }
        this->m_start.answered = true;
    }
    if (not ok) {
        this->m_start.failAddress = address;
        this->m_start.failResult = result;
    }
    return ok;
}

bool CameraManager::readRegister(U32 address, U32& value) {
    return this->budgetLeft(address) &&
           this->noteExchange(address, this->m_control.readU32(address, value, this->ackTimeoutMs()));
}

bool CameraManager::writeRegister(U32 address, U32 value) {
    return this->budgetLeft(address) &&
           this->noteExchange(address, this->m_control.writeU32(address, value, this->ackTimeoutMs()));
}

bool CameraManager::readBytes(U32 address, U8* bytes, U32 count_) {
    return this->budgetLeft(address) &&
           this->noteExchange(address, this->m_control.readMemory(address, bytes, count_, this->ackTimeoutMs()));
}

void CameraManager::nextStep(StartStep::T step) {
    this->m_start.step = step;
    this->m_start.position = 0;
    this->m_start.phase = Phase::BEGIN;
    this->m_start.pairState = 0;
}

void CameraManager::nextParameter() {
    if (this->m_start.pairState == 1) {
        // The upper limit went first: now the lower one
        this->m_start.position -= 1;
        this->m_start.pairState = 2;
    } else if (this->m_start.pairState == 2) {
        this->m_start.position += 2;
        this->m_start.pairState = 0;
    } else {
        this->m_start.position += 1;
    }
    this->m_start.phase = Phase::BEGIN;
}

void CameraManager::faultStart() {
    this->m_start.active = false;
    this->shutStream();
    this->setState(SlotState::FAULTED);
    this->writeChannels();
}

void CameraManager::faultStartHandedOver() {
    this->m_start.active = false;
    this->m_closePending = false;
    this->returnBuffer();
    this->setState(SlotState::FAULTED);
    this->writeChannels();
}

void CameraManager::failStart() {
    const GenCpControl::Result& result = this->m_start.failResult;
    this->m_start.failStep = this->m_start.step;
    if (this->powerRetry(false, result.status)) {
        return;
    }
    if (this->m_start.step == StartStep::START) {
        this->log_WARNING_HI_CaptureStartNotAcknowledged(result.status, result.gencpStatus,
                                                         FW_MIN(this->ackTimeoutMs(), Cfg::ACK_WAIT_MAX_MS));
    } else {
        this->log_WARNING_HI_ControlFailed(this->m_start.step, this->m_start.failAddress, result.status,
                                           result.gencpStatus);
    }
    this->faultStart();
}

void CameraManager::refuseParameter(const char* name) {
    const Fw::String feature(name);
    this->log_WARNING_HI_ParameterRefused(feature, this->m_start.failResult.status,
                                          this->m_start.failResult.gencpStatus);
    this->faultStart();
}

void CameraManager::advance() {
    if (not this->m_start.powerStepDone) {
        this->stepPower();
        return;
    }
    switch (this->m_start.step) {
        case StartStep::OPEN:
            this->stepOpen();
            break;
        case StartStep::BOOTSTRAP:
            this->stepBootstrap();
            break;
        case StartStep::RESET:
            this->stepReset();
            break;
        case StartStep::FIXED:
            this->stepFixed();
            break;
        case StartStep::PARAMETERS:
            this->stepParameters();
            break;
        case StartStep::READ_BACK:
            this->stepReadBack();
            break;
        case StartStep::STREAM:
            this->stepStream();
            break;
        case StartStep::START:
            this->stepStart();
            break;
        default:
            FW_ASSERT(0, static_cast<FwAssertArgType>(this->m_start.step));
            break;
    }
}

void CameraManager::stepOpen() {
    this->m_readerLock.lock();
    const bool parked = not this->m_reader.release;
    const bool inCall = this->m_reader.call != ReaderCall::NONE;
    this->m_readerLock.unLock();
    TransportStatus status = TransportStatus::OK;
    bool handedOver = inCall;
    if (inCall) {
        // The reader is still in a call handed to it by an earlier start: the transport is the reader's
        status = TransportStatus::TIMEOUT;
    } else if (not parked) {
        // The reader of the last capture has not parked: the transport cannot be used
        status = TransportStatus::TIMEOUT;
    } else {
        this->returnBuffer();
        if (this->m_closePending) {
            this->m_transport->close();
            this->m_closePending = false;
        }
        if (not this->m_transport->isOpen()) {
            if (not this->callInReader(ReaderCall::OPEN, status)) {
                handedOver = true;
                status = TransportStatus::TIMEOUT;
            }
            this->m_start.justOpened = true;
            // An open can take as long as a slice: the slice ends here
            this->m_start.sliceEnd = true;
        }
    }
    if (status == TransportStatus::OK) {
        this->nextStep(this->m_start.justOpened ? StartStep::BOOTSTRAP : StartStep::RESET);
    } else if (this->powerRetry(true, fromTransport(status))) {
        // The start waits for its next try
    } else {
        this->log_WARNING_HI_CameraOpenFailed(this->m_backend, fromTransport(status));
        if (handedOver) {
            this->faultStartHandedOver();
        } else {
            this->faultStart();
        }
    }
}

void CameraManager::stepBootstrap() {
    U8 bytes[IDENTITY_STRING_SIZE];
    (void)std::memset(bytes, 0, sizeof bytes);
    U32 value = 0;
    bool ok = true;
    bool matches = true;
    IdentityItem::T item = IdentityItem::GENCP_VERSION;
    switch (this->m_start.position) {
        case 0:
            ok = this->readRegister(ABRM_GENCP_VERSION, value);
            matches = value == EXPECTED_GENCP_VERSION;
            break;
        case 1:
            ok = this->readBytes(ABRM_MODEL_NAME, bytes, sizeof bytes);
            bytes[sizeof bytes - 1] = 0;
            matches = std::strcmp(reinterpret_cast<const char*>(bytes), EXPECTED_MODEL) == 0;
            item = IdentityItem::MODEL;
            break;
        case 2:
            ok = this->readBytes(ABRM_SERIAL_NUMBER, bytes, sizeof bytes);
            if (ok) {
                // The serial number is decimal digits
                U32 serial = 0;
                for (U32 i = 0; (i < sizeof bytes) && (bytes[i] >= '0') && (bytes[i] <= '9'); i++) {
                    const U32 digit = static_cast<U32>(bytes[i] - '0');
                    // A number that does not fit stays at the largest value
                    serial = (serial > ((U32_MAX - digit) / 10u)) ? U32_MAX : ((serial * 10u) + digit);
                }
                this->m_cameraSerial = serial;
            }
            break;
        case 3:
            ok = this->readBytes(ABRM_MANIFEST_TABLE_ADDRESS, bytes, 8);
            this->m_manifest = GenCpControl::getU64(bytes);
            break;
        case 4:
            ok = this->readBytes(ABRM_SBRM_ADDRESS, bytes, 8);
            this->m_sbrm = GenCpControl::getU64(bytes);
            // The registers this component reads are below 4 GiB
            matches = (this->m_sbrm < 0xFFFF0000u) && (this->m_manifest < 0xFFFF0000u);
            item = IdentityItem::LIMITS;
            break;
        case 5:
            // The entry is read whole, from its start: a read that starts inside a register is refused
            static_assert(MANIFEST_ENTRY_SIZE <= IDENTITY_STRING_SIZE, "the manifest entry must fit the buffer");
            static_assert(MANIFEST_ENTRY_SHA1 + SHA1_SIZE <= MANIFEST_ENTRY_SIZE, "the SHA-1 is inside the entry");
            ok = this->readBytes(static_cast<U32>(this->m_manifest) + MANIFEST_ENTRY0, bytes, MANIFEST_ENTRY_SIZE);
            matches = std::memcmp(&bytes[MANIFEST_ENTRY_SHA1], EXPECTED_SHA1, SHA1_SIZE) == 0;
            item = IdentityItem::DESCRIPTION;
            break;
        case 6:
            ok = this->readRegister(static_cast<U32>(this->m_sbrm) + SBRM_U3V_VERSION, value);
            matches = value == EXPECTED_U3V_VERSION;
            item = IdentityItem::U3V_VERSION;
            break;
        case 7:
            ok = this->readRegister(static_cast<U32>(this->m_sbrm) + SBRM_MAX_CMD_TRANSFER_LENGTH, value);
            matches = (value >= MIN_TRANSFER_LENGTH) && (value <= Cfg::CONTROL_TRANSFER_MAX);
            item = IdentityItem::LIMITS;
            break;
        case 8:
            ok = this->readRegister(static_cast<U32>(this->m_sbrm) + SBRM_MAX_ACK_TRANSFER_LENGTH, value);
            matches = (value >= MIN_TRANSFER_LENGTH) && (value <= Cfg::CONTROL_TRANSFER_MAX);
            item = IdentityItem::LIMITS;
            break;
        default:
            ok = this->readBytes(static_cast<U32>(this->m_sbrm) + SBRM_SIRM_ADDRESS, bytes, 8);
            this->m_sirm = GenCpControl::getU64(bytes);
            matches = this->m_sirm < 0xFFFF0000u;
            item = IdentityItem::LIMITS;
            break;
    }
    if (not ok) {
        this->failStart();
    } else if (not matches) {
        this->log_WARNING_HI_CameraIdentityMismatch(item);
        this->faultStart();
    } else if (this->m_start.position >= 9) {
        this->nextStep(StartStep::RESET);
    } else {
        this->m_start.position += 1;
    }
}

void CameraManager::stepReset() {
    bool ok = true;
    bool handedOver = false;
    if (this->m_start.position == 0) {
        // Stream transfers of a capture left running are not kept
        this->m_transport->setStreamStopping(true);
        ok = this->writeRegister(this->m_acquisitionStop->address, this->m_acquisitionStop->commandValue);
    } else if (this->m_start.position == 1) {
        ok = this->writeRegister(static_cast<U32>(this->m_sirm) + SIRM_CONTROL, 0);
        if (ok) {
            const TransportStatus status = this->m_transport->streamReset();
            if (status != TransportStatus::OK) {
                const GenCpControl::Result result = {fromTransport(status), 0, 0};
                ok = this->noteExchange(static_cast<U32>(this->m_sirm) + SIRM_CONTROL, result);
            }
        }
        // The clear-halt that follows waits for the reader task: it is alone in the next message
        this->m_start.sliceEnd = true;
    } else {
        TransportStatus status = TransportStatus::OK;
        if (not this->callInReader(ReaderCall::RECOVER, status)) {
            handedOver = true;
            status = TransportStatus::TIMEOUT;
        }
        // Its time is the far end's: the slice ends here
        this->m_start.sliceEnd = true;
        if (status != TransportStatus::OK) {
            const GenCpControl::Result result = {fromTransport(status), 0, 0};
            ok = this->noteExchange(static_cast<U32>(this->m_sirm) + SIRM_CONTROL, result);
        }
    }
    if (handedOver) {
        this->log_WARNING_HI_ControlFailed(this->m_start.step, this->m_start.failAddress,
                                           this->m_start.failResult.status, this->m_start.failResult.gencpStatus);
        this->faultStartHandedOver();
    } else if (not ok) {
        this->failStart();
    } else if (this->m_start.position >= 2) {
        this->nextStep(StartStep::FIXED);
    } else {
        this->m_start.position += 1;
    }
}

void CameraManager::stepFixed() {
    bool ok = true;
    if (this->m_start.position == 0) {
        ok = this->writeRegister(this->m_acquisitionMode->address, entryValue(*this->m_acquisitionMode, "Continuous"));
    } else {
        ok = this->writeRegister(this->m_transferControlMode->address,
                                 entryValue(*this->m_transferControlMode, "Basic"));
    }
    if (not ok) {
        this->failStart();
    } else if (this->m_start.position >= 1) {
        this->nextStep(StartStep::PARAMETERS);
    } else {
        this->m_start.position += 1;
    }
}

void CameraManager::stepParameters() {
    // The position is the row of the write order; a limit pair moves it by one row and back
    if ((this->m_start.phase == Phase::BEGIN) && (this->m_start.pairState == 0) && this->stepFixedRows()) {
        return;
    }
    if (this->m_start.position >= RegisterTable::PARAMETER_COUNT) {
        this->nextStep(StartStep::READ_BACK);
        return;
    }
    const U32 row = this->m_start.position;
    const U32 index = RegisterTable::WRITE_ORDER[row];
    FW_ASSERT(index < RegisterTable::PARAMETER_COUNT, static_cast<FwAssertArgType>(index));
    const RegisterTable::Feature& feature = RegisterTable::PARAMETERS[index];
    F64 value = 0.0;
    switch (this->m_start.phase) {
        case Phase::BEGIN:
            if (this->startValue(index, value)) {
                this->m_start.phase = Phase::FLAGS;
            } else {
                this->nextParameter();
            }
            break;
        case Phase::FLAGS:
            this->m_start.phase = Phase::AUX;
            if (feature.flagsAddress != RegisterTable::NO_ADDRESS) {
                if (not this->readRegister(feature.flagsAddress, this->m_start.flags)) {
                    this->failStart();
                } else if ((not RegisterTable::isAvailable(feature, this->m_start.flags)) ||
                           RegisterTable::isLocked(feature, this->m_start.flags)) {
                    const Fw::String name(feature.name);
                    this->log_WARNING_LO_ParameterLocked(name);
                    count(this->m_parametersLocked, 1);
                    this->nextParameter();
                } else {
                    // available and not locked: written
                }
            }
            break;
        case Phase::AUX:
            this->m_start.phase = Phase::PAIR;
            this->m_start.aux = 0;
            if (RegisterTable::needsAux(feature) && (not this->readRegister(feature.auxAddress, this->m_start.aux))) {
                this->failStart();
            }
            break;
        case Phase::PAIR: {
            this->m_start.phase = Phase::OFFSET_X;
            (void)this->startValue(index, value);
            if (not RegisterTable::toRaw(feature, value, this->m_start.aux, this->m_start.raw)) {
                // The value has no register value
                this->m_start.failResult.status = ControlStatus::REFUSED;
                this->m_start.failResult.gencpStatus = 0;
                this->refuseParameter(feature.name);
                break;
            }
            F64 upperValue = 0.0;
            // The two limits of a pair are neighbours in the write order as in the table
            const U32 upperIndex =
                ((row + 1) < RegisterTable::PARAMETER_COUNT) ? RegisterTable::WRITE_ORDER[row + 1] : index;
            const bool lowerOfPair = (this->m_start.pairState == 0) && endsWith(feature.name, "LowerLimit") &&
                                     (upperIndex != index) &&
                                     endsWith(RegisterTable::PARAMETERS[upperIndex].name, "UpperLimit") &&
                                     this->startValue(upperIndex, upperValue);
            if (lowerOfPair) {
                // Widest first: the upper limit goes first when the new lower limit is above the camera's upper one
                U32 upperRaw = 0;
                if (not this->readRegister(RegisterTable::PARAMETERS[upperIndex].address, upperRaw)) {
                    this->failStart();
                } else {
                    const bool above = feature.isSigned
                                           ? (static_cast<I32>(this->m_start.raw) > static_cast<I32>(upperRaw))
                                           : (this->m_start.raw > upperRaw);
                    if (above) {
                        this->m_start.pairState = 1;
                        this->m_start.position += 1;
                        this->m_start.phase = Phase::BEGIN;
                    }
                }
            }
            break;
        }
        case Phase::OFFSET_X:
        case Phase::OFFSET_Y: {
            const bool isX = this->m_start.phase == Phase::OFFSET_X;
            this->m_start.phase = isX ? Phase::OFFSET_Y : Phase::VALUE;
            const bool geometry =
                (std::strcmp(feature.name, "Width") == 0) || (std::strcmp(feature.name, "Height") == 0);
            if (geometry && (not this->m_start.offsetsZeroed)) {
                const RegisterTable::Feature* const offset = isX ? this->m_offsetX : this->m_offsetY;
                if (not this->writeRegister(offset->address, 0)) {
                    this->refuseParameter(offset->name);
                } else if (not isX) {
                    this->m_start.offsetsZeroed = true;
                } else {
                    // OffsetY is next
                }
            }
            break;
        }
        default:
            if (not this->writeRegister(feature.address, this->m_start.raw)) {
                this->refuseParameter(feature.name);
            } else {
                this->nextParameter();
            }
            break;
    }
}

void CameraManager::stepReadBack() {
    const U32 index = this->m_start.position;
    U32 raw = 0;
    if (index == RegisterTable::PARAMETER_COUNT) {
        if (not this->readRegister(this->m_payloadSize->address, raw)) {
            this->failStart();
        } else if (raw == 0) {
            const GenCpControl::Result result = {ControlStatus::MALFORMED, 0, 0};
            (void)this->noteExchange(this->m_payloadSize->address, result);
            this->failStart();
        } else if ((this->m_frame.width == 0) || (this->m_frame.height == 0) || (this->m_frame.pixelFormatCode == 0)) {
            // Width, height or pixel format was not read back: every frame would be discarded
            const char* const missing =
                (this->m_frame.width == 0) ? "Width" : ((this->m_frame.height == 0) ? "Height" : "PixelFormat");
            const GenCpControl::Result result = {ControlStatus::MALFORMED, 0, 0};
            (void)this->noteExchange(mustFind(missing)->address, result);
            this->failStart();
        } else {
            this->m_frame.payloadSize = raw;
            this->m_start.position += 1;
        }
        return;
    }
    if (index == (RegisterTable::PARAMETER_COUNT + 1)) {
        if (not this->readRegister(this->m_resultingFrameRate->auxAddress, this->m_start.aux)) {
            this->failStart();
        } else {
            this->m_start.position += 1;
        }
        return;
    }
    if (index == (RegisterTable::PARAMETER_COUNT + 2)) {
        if (not this->readRegister(this->m_resultingFrameRate->address, raw)) {
            this->failStart();
        } else {
            F64 rate = 0.0;
            if (not RegisterTable::fromRaw(*this->m_resultingFrameRate, raw, this->m_start.aux, rate)) {
                const Fw::String name(this->m_resultingFrameRate->name);
                this->log_WARNING_LO_ReadBackUnknown(name, raw);
                rate = 0.0;
            }
            this->m_start.frameRateHz = rate;
            this->m_start.position += 1;
        }
        return;
    }
    if (index == (RegisterTable::PARAMETER_COUNT + 3)) {
        if (not this->readRegister(RegisterTable::EXPOSURE_TIME_MIN_ADDRESS, this->m_start.exposureMinRaw)) {
            this->failStart();
        } else {
            this->m_start.position += 1;
        }
        return;
    }
    if (index > (RegisterTable::PARAMETER_COUNT + 3)) {
        if (not this->readRegister(RegisterTable::EXPOSURE_TIME_MAX_ADDRESS, raw)) {
            this->failStart();
        } else {
            // The limits are microseconds as the feature is: the conversion of ExposureTime has no second register
            F64 lower = 0.0;
            F64 upper = 0.0;
            (void)RegisterTable::fromRaw(*this->m_exposureTime, this->m_start.exposureMinRaw, 0, lower);
            (void)RegisterTable::fromRaw(*this->m_exposureTime, raw, 0, upper);
            this->m_ae.lowerUs = lower;
            this->m_ae.upperUs = upper;
            this->checkStart();
        }
        return;
    }
    const RegisterTable::Feature& feature = RegisterTable::PARAMETERS[index];
    switch (this->m_start.phase) {
        case Phase::BEGIN:
            if (index == 0) {
                this->m_frame.width = 0;
                this->m_frame.height = 0;
                this->m_frame.pixelFormatCode = 0;
                this->m_storedInfo.blackLevel = 0.0;
                this->m_ae.rateLimit = false;
            }
            this->m_start.phase = Phase::AUX;
            if (feature.flagsAddress != RegisterTable::NO_ADDRESS) {
                if (not this->readRegister(feature.flagsAddress, this->m_start.flags)) {
                    this->failStart();
                } else if (not RegisterTable::isAvailable(feature, this->m_start.flags)) {
                    // Not read
                    this->m_start.position += 1;
                    this->m_start.phase = Phase::BEGIN;
                } else {
                    // available: read
                }
            }
            break;
        case Phase::AUX:
            this->m_start.phase = Phase::VALUE;
            this->m_start.aux = 0;
            if (RegisterTable::needsAux(feature) && (not this->readRegister(feature.auxAddress, this->m_start.aux))) {
                this->failStart();
            }
            break;
        default:
            if (not this->readRegister(feature.address, raw)) {
                this->failStart();
            } else {
                F64 value = 0.0;
                if (RegisterTable::fromRaw(feature, raw, this->m_start.aux, value)) {
                    this->writeReadBack(index, value);
                    if (std::strcmp(feature.name, "Width") == 0) {
                        this->m_frame.width = raw;
                    } else if (std::strcmp(feature.name, "Height") == 0) {
                        this->m_frame.height = raw;
                    } else if (std::strcmp(feature.name, "PixelFormat") == 0) {
                        this->m_frame.pixelFormatCode = raw;
                        this->m_frame.pixelFormat = static_cast<PixelFormat::T>(static_cast<U32>(value));
                    } else if (index == RegisterTable::BLACK_LEVEL_PARAMETER) {
                        this->m_storedInfo.blackLevel = value;
                    } else if (index == RegisterTable::FRAME_RATE_ENABLE_PARAMETER) {
                        this->m_ae.rateLimit = value != 0.0;
                    } else {
                        // not a value frames are checked against
                    }
                } else {
                    const Fw::String name(feature.name);
                    this->log_WARNING_LO_ReadBackUnknown(name, raw);
                }
                this->m_start.position += 1;
                this->m_start.phase = Phase::BEGIN;
            }
            break;
    }
}

void CameraManager::stepStream() {
    const U32 sirm = static_cast<U32>(this->m_sirm);
    U32 value = 0;
    U32 offset = 0;  // register of a value read, for the report of an unusable one
    bool ok = true;
    bool valid = true;
    switch (this->m_start.position) {
        case 0:
            offset = SIRM_INFO;
            ok = this->readRegister(sirm + SIRM_INFO, value);
            valid = (value >> 24) <= MAX_ALIGNMENT_SHIFT;
            if (ok && valid) {
                this->m_start.alignment = static_cast<U32>(1) << (value >> 24);
                this->m_frame.transfers = StreamFraming::transfersFor(
                    this->m_frame.payloadSize, Cfg::PAYLOAD_TRANSFER_SIZE, this->m_start.alignment);
                this->m_frame.readCapacity = (this->m_frame.transfers.count * this->m_frame.transfers.transferSize) +
                                             this->m_frame.transfers.final1 + this->m_frame.transfers.final2;
            }
            break;
        case 1:
            offset = SIRM_REQ_LEADER_SIZE;
            ok = this->readRegister(sirm + SIRM_REQ_LEADER_SIZE, value);
            valid = (value >= StreamFraming::LEADER_MIN_SIZE) && (value <= STREAM_HEADER_MAX);
            if (ok && valid) {
                this->m_frame.leaderSize = StreamFraming::alignUp(value);
            }
            break;
        case 2:
            offset = SIRM_REQ_TRAILER_SIZE;
            ok = this->readRegister(sirm + SIRM_REQ_TRAILER_SIZE, value);
            valid = (value >= StreamFraming::TRAILER_MIN_SIZE) && (value <= STREAM_HEADER_MAX);
            if (ok && valid) {
                this->m_frame.trailerSize = StreamFraming::alignUp(value);
            }
            break;
        case 3:
            ok = this->writeRegister(sirm + SIRM_MAX_LEADER_SIZE, this->m_frame.leaderSize);
            break;
        case 4:
            ok = this->writeRegister(sirm + SIRM_PAYLOAD_TRANSFER_SIZE, this->m_frame.transfers.transferSize);
            break;
        case 5:
            ok = this->writeRegister(sirm + SIRM_PAYLOAD_TRANSFER_COUNT, this->m_frame.transfers.count);
            break;
        case 6:
            ok = this->writeRegister(sirm + SIRM_PAYLOAD_FINAL_TRANSFER1_SIZE, this->m_frame.transfers.final1);
            break;
        case 7:
            ok = this->writeRegister(sirm + SIRM_PAYLOAD_FINAL_TRANSFER2_SIZE, this->m_frame.transfers.final2);
            break;
        case 8:
            ok = this->writeRegister(sirm + SIRM_MAX_TRAILER_SIZE, this->m_frame.trailerSize);
            break;
        default:
            ok = this->writeRegister(sirm + SIRM_CONTROL, SIRM_STREAM_ENABLE);
            break;
    }
    if (ok && (not valid)) {
        // A stream interface value this component cannot use
        const GenCpControl::Result result = {ControlStatus::MALFORMED, 0, 0};
        ok = this->noteExchange(sirm + offset, result);
    }
    if (not ok) {
        this->failStart();
    } else if (this->m_start.position >= 9) {
        this->nextStep(StartStep::START);
    } else {
        this->m_start.position += 1;
    }
}

void CameraManager::stepStart() {
    this->m_imageIndex = 0;
    this->m_stored = 0;
    this->m_ticksSinceImage = 0;
    this->m_droppedBase = this->m_dropped;
    this->m_discardedBase = this->m_discarded;
    this->m_chunkDiscards = 0;
    this->m_transport->setStreamStopping(false);
    this->m_readerLock.lock();
    this->m_reader.stop = false;
    this->m_reader.armed = false;
    this->m_reader.pixels = nullptr;
    this->m_reader.ae.on = this->m_ae.on;
    this->m_reader.sequence = this->m_sequence;
    this->m_reader.release = true;
    this->m_readerWake.notifyAll();
    this->m_readerLock.unLock();
    if (this->writeRegister(this->m_acquisitionStart->address, this->m_acquisitionStart->commandValue)) {
        this->m_start.active = false;
        this->setState(SlotState::CAPTURING);
        this->log_ACTIVITY_HI_CaptureStarted(this->m_sequence, this->m_frame.payloadSize, this->m_start.frameRateHz);
        this->requestBuffer();
        this->writeChannels();
        this->m_start.armPending = true;
        this->startStep_internalInterfaceInvoke(this->m_sequence);
    } else {
        this->failStart();
    }
}

// ----------------------------------------------------------------------
// Stream reader task
// ----------------------------------------------------------------------

void CameraManager::readerEntry(void* self) {
    FW_ASSERT(self != nullptr);
    static_cast<CameraManager*>(self)->readerLoop();
}

void CameraManager::readerLoop() {
    bool running = true;
    // The task runs until stopReader(): each pass is one capture
    while (running) {
        this->m_readerLock.lock();
        // Parked: waits for the release of the next capture
        while ((not this->m_reader.release) && (not this->m_reader.exit) && (this->m_reader.call == ReaderCall::NONE)) {
            (void)this->m_readerWake.pend(this->m_readerLock);
        }
        running = not this->m_reader.exit;
        const U32 sequence = this->m_reader.sequence;
        const ReaderCall call = this->m_reader.call;
        this->m_readerLock.unLock();
        if (running && (call != ReaderCall::NONE)) {
            this->readerCall(call);
        } else if (running) {
            this->readFrames(sequence);
            // The release is cleared only after the capture it started: one given before the task first ran is kept
            this->m_readerLock.lock();
            this->m_reader.release = false;
            this->m_readerLock.unLock();
        }
    }
}

void CameraManager::readerCall(ReaderCall call) {
    const TransportStatus status =
        (call == ReaderCall::OPEN) ? this->m_transport->open() : this->m_transport->streamRecover();
    this->m_readerLock.lock();
    const bool waiting = this->m_reader.waiting;
    if (waiting) {
        this->m_reader.result = status;
        this->m_reader.resultReady = true;
        this->m_reader.waiting = false;
        // Ended with the result: the component thread may hand the next call as soon as it has this one
        this->m_reader.call = ReaderCall::NONE;
        const Os::CountingSemaphoreInterface::Status given = this->m_readerDone.post();
        FW_ASSERT(given == Os::CountingSemaphoreInterface::OP_OK, static_cast<FwAssertArgType>(given));
    }
    this->m_readerLock.unLock();
    if (not waiting) {
        // The component thread gave the wait up and makes no transport call until the call is ended here
        this->m_transport->close();
        this->m_readerLock.lock();
        this->m_reader.call = ReaderCall::NONE;
        this->m_readerLock.unLock();
    }
}

bool CameraManager::callInReader(ReaderCall call, TransportStatus& status) {
    this->m_readerLock.lock();
    FW_ASSERT(this->m_reader.call == ReaderCall::NONE);
    FW_ASSERT(not this->m_reader.release);
    this->m_reader.call = call;
    this->m_reader.waiting = true;
    this->m_reader.resultReady = false;
    this->m_readerWake.notifyAll();
    this->m_readerLock.unLock();
    const Os::CountingSemaphoreInterface::Status waited = this->m_readerDone.waitTimeout(
        Fw::TimeInterval(Cfg::OPEN_WAIT_MAX_MS / 1000u, (Cfg::OPEN_WAIT_MAX_MS % 1000u) * 1000u));
    if (this->m_waitHook != nullptr) {
        this->m_waitHook(this->m_waitHookArgument);
    }
    this->m_readerLock.lock();
    const bool have = this->m_reader.resultReady;
    if (have) {
        status = this->m_reader.result;
        this->m_reader.resultReady = false;
        if (waited != Os::CountingSemaphoreInterface::OP_OK) {
            // The result came as the wait ended: its give is taken, so the count is zero for the next call
            (void)this->m_readerDone.tryWait();
        }
    } else {
        // The reader closes the transport when the call returns
        this->m_reader.waiting = false;
    }
    this->m_readerLock.unLock();
    return have;
}

bool CameraManager::readerStopped() {
    this->m_readerLock.lock();
    const bool stopped = this->m_reader.stop;
    this->m_readerLock.unLock();
    return stopped;
}

void CameraManager::reportStreamEnd(U32 sequence, TransportStatus status, bool stalled) {
    if (not this->readerStopped()) {
        StreamFault::T fault = StreamFault::IO_ERROR;
        if (stalled) {
            fault = StreamFault::STALLED;
        } else if (status == TransportStatus::DISCONNECTED) {
            fault = StreamFault::DISCONNECTED;
        } else if (status == TransportStatus::OK) {
            fault = StreamFault::OUT_OF_STEP;
        } else {
            // a transport error
        }
        this->streamFailed_internalInterfaceInvoke(sequence, fault);
    }
}

void CameraManager::readFrames(U32 sequence) {
    bool haveLast = false;
    U64 lastBlockId = 0;
    bool reading = true;
    // Ends when the component sets the stop flag or the stream fails
    while (reading && (not this->readerStopped())) {
        U32 length = 0;
        const TransportStatus status =
            this->m_transport->streamRead(this->m_leader, this->m_frame.leaderSize, Cfg::STREAM_POLL_MS, length);
        if (status == TransportStatus::TIMEOUT) {
            continue;
        }
        StreamFraming::Leader leader;
        if ((status != TransportStatus::OK) || (not StreamFraming::parseLeader(this->m_leader, length, leader))) {
            this->reportStreamEnd(sequence, status, false);
            reading = false;
        } else {
            if (haveLast && (leader.blockId > (lastBlockId + 1))) {
                const U64 gap = leader.blockId - lastBlockId - 1;
                this->m_readerLock.lock();
                count(this->m_reader.missed, static_cast<U32>(FW_MIN(gap, static_cast<U64>(U32_MAX))));
                this->m_readerLock.unLock();
            }
            haveLast = true;
            lastBlockId = leader.blockId;
            reading = this->readFrame(sequence, leader);
        }
    }
}

TransportStatus CameraManager::readPayloadToScratch(U32& length) {
    const StreamFraming::Transfers& transfers = this->m_frame.transfers;
    TransportStatus status = TransportStatus::OK;
    length = 0;
    bool ended = false;
    for (U32 i = 0; (i < (transfers.count + 2)) && (status == TransportStatus::OK) && (not ended); i++) {
        const U32 size = (i < transfers.count) ? transfers.transferSize
                                               : ((i == transfers.count) ? transfers.final1 : transfers.final2);
        if (size > 0) {
            U32 got = 0;
            status = this->m_transport->streamReadPayload(this->m_scratch, size, 1, 0, 0,
                                                          Cfg::STREAM_POLL_MS * Cfg::STREAM_STALL_WAITS, got);
            length += got;
            ended = got < size;
        }
    }
    return status;
}

TransportStatus CameraManager::readPayloadToBuffer(U8* pixels, U32& length) {
    const StreamFraming::Transfers& transfers = this->m_frame.transfers;
    const U32 imageBytes = this->m_storedInfo.imageBytes;
    const U32 chunkBytes = this->m_storedInfo.chunkBytes;
    // The transfers that lie wholly inside the image go straight into the record
    const U32 direct = FW_MIN(transfers.count, imageBytes / transfers.transferSize);
    TransportStatus status = TransportStatus::OK;
    length = 0;
    bool ended = false;
    if (direct > 0) {
        status = this->m_transport->streamReadPayload(pixels, transfers.transferSize, direct, 0, 0,
                                                      Cfg::STREAM_POLL_MS * Cfg::STREAM_STALL_WAITS, length);
        ended = length < (direct * transfers.transferSize);
    }
    // The last transfers hold the end of the image and the chunk data: at most one full transfer and the two
    // final ones, since the chunk data are shorter than a transfer
    for (U32 i = direct; (i < (transfers.count + 2)) && (status == TransportStatus::OK) && (not ended); i++) {
        const U32 size = (i < transfers.count) ? transfers.transferSize
                                               : ((i == transfers.count) ? transfers.final1 : transfers.final2);
        if (size > 0) {
            FW_ASSERT(size <= SCRATCH_SIZE, static_cast<FwAssertArgType>(size));
            U32 got = 0;
            status = this->m_transport->streamReadPayload(this->m_scratch, size, 1, 0, 0,
                                                          Cfg::STREAM_POLL_MS * Cfg::STREAM_STALL_WAITS, got);
            got = FW_MIN(got, size);
            // Image part, then chunk part; bytes past the payload size are not kept
            const U32 imagePart = (length < imageBytes) ? FW_MIN(got, imageBytes - length) : 0;
            if (imagePart > 0) {
                (void)std::memcpy(&pixels[length], this->m_scratch, imagePart);
            }
            const U32 chunkOffset = (length + imagePart) - imageBytes;
            const U32 chunkPart = (((length + imagePart) >= imageBytes) && (chunkOffset < chunkBytes))
                                      ? FW_MIN(got - imagePart, chunkBytes - chunkOffset)
                                      : 0;
            if (chunkPart > 0) {
                FW_ASSERT((chunkOffset + chunkPart) <= sizeof this->m_chunks, static_cast<FwAssertArgType>(chunkOffset),
                          static_cast<FwAssertArgType>(chunkPart));
                (void)std::memcpy(&this->m_chunks[chunkOffset], &this->m_scratch[imagePart], chunkPart);
            }
            length += got;
            ended = got < size;
        }
    }
    return status;
}

bool CameraManager::readChunks(F64& exposureTime, F64& gain) const {
    const U32 chunkBytes = this->m_storedInfo.chunkBytes;
    FW_ASSERT(chunkBytes <= Cfg::CHUNK_BYTES_MAX, static_cast<FwAssertArgType>(chunkBytes));
    U32 left = chunkBytes;  // chunk bytes not yet walked, from the image toward the end
    bool ok = true;
    bool image = false;
    bool haveExposure = false;
    bool haveGain = false;
    // From the end of the payload toward the image
    for (U32 i = 0; (i < Cfg::CHUNK_COUNT_MAX) && ok && (not image); i++) {
        if (left < CHUNK_TAIL_SIZE) {
            ok = false;
        } else {
            const U32 id = getU32(&this->m_chunks[left - CHUNK_TAIL_SIZE]);
            const U32 size = getU32(&this->m_chunks[left - 4]);
            left -= CHUNK_TAIL_SIZE;
            if (id == CHUNK_ID_IMAGE) {
                // The image chunk is the first of the payload: its data are the image bytes
                image = true;
                ok = (left == 0) && (size == this->m_storedInfo.imageBytes);
            } else if (size > left) {
                ok = false;
            } else if ((id == CHUNK_ID_EXPOSURE_TIME) || (id == CHUNK_ID_GAIN)) {
                ok = size == CHUNK_VALUE_SIZE;
                if (ok) {
                    const U32 raw = getU32(&this->m_chunks[left - size]);
                    if (id == CHUNK_ID_EXPOSURE_TIME) {
                        ok = RegisterTable::fromRaw(*this->m_exposureTime, raw, 0, exposureTime);
                        haveExposure = true;
                    } else {
                        ok = RegisterTable::fromRaw(*this->m_gain, raw, 0, gain);
                        haveGain = true;
                    }
                    left -= size;
                }
            } else {
                // Another chunk: passed over
                left -= size;
            }
        }
    }
    return ok && image && haveExposure && haveGain;
}

U16 CameraManager::measure(const U8* pixels, const AeSettings& settings) {
    FW_ASSERT(pixels != nullptr);
    const U32 width = this->m_frame.width;
    const U32 height = this->m_frame.height;
    const bool packed = this->m_frame.pixelFormatCode == PFNC_BAYER_RG12P;
    // Bytes of one row: three for two samples, or two for one
    const U64 rowBytes = packed ? ((static_cast<U64>(width) * 3u) / 2u) : (static_cast<U64>(width) * 2u);
    const U64 imageBytes = this->m_storedInfo.imageBytes;
    // The window, cut to the image; one with nothing left is the whole image
    U32 x0 = settings.offsetX;
    U32 y0 = settings.offsetY;
    U32 columns = settings.width;
    U32 rows = settings.height;
    if ((columns == 0) || (rows == 0) || (x0 >= width) || (y0 >= height)) {
        x0 = 0;
        y0 = 0;
        columns = width;
        rows = height;
    }
    columns = FW_MIN(columns, width - x0);
    rows = FW_MIN(rows, height - y0);
    const U32 step = (settings.step == 0) ? 1 : settings.step;
    (void)std::memset(this->m_histogram, 0, sizeof this->m_histogram);
    U64 counted = 0;
    for (U32 y = 0; y < rows; y += step) {
        const U64 rowStart = static_cast<U64>(y0 + y) * rowBytes;
        if ((rowStart + rowBytes) > imageBytes) {
            // A row the image bytes do not hold whole: not counted (the start checks leave none)
            break;
        }
        const U8* const row = &pixels[rowStart];
        for (U32 x = 0; x < columns; x += step) {
            const U32 column = x0 + x;
            U32 sample = 0;
            if (packed) {
                const U8* const triple = &row[(column / 2u) * 3u];
                sample = ((column & 1u) == 0u)
                             ? (static_cast<U32>(triple[0]) | ((static_cast<U32>(triple[1]) & 0x0Fu) << 8))
                             : ((static_cast<U32>(triple[1]) >> 4) | (static_cast<U32>(triple[2]) << 4));
            } else {
                const U8* const pair = &row[column * 2u];
                sample = (static_cast<U32>(pair[0]) | (static_cast<U32>(pair[1]) << 8)) / 16u;
            }
            this->m_histogram[sample & SAMPLE_MAX] += 1;
            if (x > (U32_MAX - step)) {
                break;
            }
        }
        counted += ((static_cast<U64>(columns) - 1u) / step) + 1u;
        if (y > (U32_MAX - step)) {
            break;
        }
    }
    // The greatest value whose counts from it to 4095 add up to at least the threshold
    const F64 share = static_cast<F64>(settings.fraction) * static_cast<F64>(counted);
    const F64 threshold = (share > 1.0) ? share : 1.0;
    U64 sum = 0;
    U32 value = 0;
    bool found = false;
    for (U32 i = 0; (i < SAMPLE_VALUES) && (not found); i++) {
        const U32 v = SAMPLE_MAX - i;
        sum += this->m_histogram[v];
        if (static_cast<F64>(sum) >= threshold) {
            value = v;
            found = true;
        }
    }
    return static_cast<U16>(value);
}

bool CameraManager::readFrame(U32 sequence, const StreamFraming::Leader& leader) {
    // Take the armed buffer, waiting a little for it
    U8* pixels = nullptr;
    bool stopped = false;
    AeSettings settings;
    for (U32 waited = 0; (waited <= Cfg::BUFFER_WAIT_MS) && (pixels == nullptr) && (not stopped); waited++) {
        this->m_readerLock.lock();
        if (this->m_reader.armed) {
            pixels = this->m_reader.pixels;
        }
        stopped = this->m_reader.stop;
        // What this frame is measured with
        settings = this->m_reader.ae;
        this->m_readerLock.unLock();
        if ((pixels == nullptr) && (not stopped)) {
            (void)Os::Task::delay(Fw::TimeInterval(0, 1000));
        }
    }
    if (stopped) {
        return false;
    }
    U32 length = 0;
    TransportStatus status = TransportStatus::OK;
    if (pixels != nullptr) {
        status = this->readPayloadToBuffer(pixels, length);
    } else {
        status = this->readPayloadToScratch(length);
    }
    if (status != TransportStatus::OK) {
        this->reportStreamEnd(sequence, status, status == TransportStatus::TIMEOUT);
        return false;
    }
    // The trailer
    U32 trailerLength = 0;
    status = TransportStatus::TIMEOUT;
    for (U32 wait = 0; (wait < Cfg::STREAM_STALL_WAITS) && (status == TransportStatus::TIMEOUT); wait++) {
        if (this->readerStopped()) {
            return false;
        }
        status = this->m_transport->streamRead(this->m_trailer, this->m_frame.trailerSize, Cfg::STREAM_POLL_MS,
                                               trailerLength);
    }
    StreamFraming::Trailer trailer;
    if (status == TransportStatus::TIMEOUT) {
        this->reportStreamEnd(sequence, status, true);
        return false;
    }
    if ((status != TransportStatus::OK) || (not StreamFraming::parseTrailer(this->m_trailer, trailerLength, trailer))) {
        this->reportStreamEnd(sequence, status, false);
        return false;
    }
    const Fw::Time captureTime = this->getTime();
    if (pixels == nullptr) {
        this->m_readerLock.lock();
        count(this->m_reader.pendingDrops, 1);
        this->m_readerLock.unLock();
        this->framesDropped_internalInterfaceInvoke(1);
        return true;
    }
    // Check the frame against the values read back at capture start
    bool discard = true;
    DiscardReason::T reason = DiscardReason::LEADER_SIZE;
    U32 got = 0;
    U32 expected = 0;
    if (leader.width != this->m_frame.width) {
        got = leader.width;
        expected = this->m_frame.width;
    } else if (leader.height != this->m_frame.height) {
        got = leader.height;
        expected = this->m_frame.height;
    } else if (leader.pixelFormat != this->m_frame.pixelFormatCode) {
        got = leader.pixelFormat;
        expected = this->m_frame.pixelFormatCode;
    } else if (trailer.blockId != leader.blockId) {
        reason = DiscardReason::BLOCK_ID;
        got = static_cast<U32>(trailer.blockId & U32_MAX);
        expected = static_cast<U32>(leader.blockId & U32_MAX);
    } else if (trailer.status != 0) {
        reason = DiscardReason::TRAILER_STATUS;
        got = trailer.status;
    } else if ((trailer.validPayloadSize != this->m_frame.payloadSize) || (length < this->m_frame.payloadSize)) {
        reason = DiscardReason::PAYLOAD_SIZE;
        // The smaller of what the trailer states and what was read
        got = static_cast<U32>(FW_MIN(trailer.validPayloadSize, static_cast<U64>(length)));
        expected = this->m_frame.payloadSize;
    } else {
        discard = false;
    }
    F64 exposureTime = 0.0;
    F64 gain = 0.0;
    bool measured = false;
    U16 measuredValue = 0;
    if (not discard) {
        if (not this->readChunks(exposureTime, gain)) {
            discard = true;
            reason = DiscardReason::CHUNK_DATA;
            exposureTime = 0.0;
            gain = 0.0;
        } else if (settings.on) {
            measuredValue = this->measure(pixels, settings);
            measured = true;
        } else {
            // software auto-exposure off: not measured
        }
    }
    this->m_readerLock.lock();
    this->m_reader.armed = false;
    this->m_reader.doneLeader = leader;
    this->m_readerLock.unLock();
    this->frameReceived_internalInterfaceInvoke(sequence, leader.blockId, leader.timestamp, captureTime, discard,
                                                reason, got, expected, exposureTime, gain, measured, measuredValue);
    return true;
}

// ----------------------------------------------------------------------
// Fixed rows, capture start checks and auto power
// ----------------------------------------------------------------------

void CameraManager::stepPower() {
    this->m_start.powerStepDone = true;
    if (this->m_start.autoPower && this->isConnected_powerOnOut_OutputPort(0)) {
        const Drv::GpioStatus status = this->powerOnOut_out(0, Fw::Logic::HIGH);
        if (status != Drv::GpioStatus::OP_OK) {
            this->log_WARNING_HI_PowerOnRequestFailed(status);
        }
    }
}

bool CameraManager::startValue(U32 index, F64& value) {
    bool holds = this->parameterValue(index, value);
    if (this->m_start.softwareAe &&
        ((index == RegisterTable::EXPOSURE_AUTO_PARAMETER) || (index == RegisterTable::GAIN_AUTO_PARAMETER))) {
        // Off whatever the parameter: the exposure is the software's
        value = static_cast<F64>(AutoMode::Off);
        holds = true;
    }
    return holds;
}

bool CameraManager::stepFixedRows() {
    //! One operation of a fixed row: a read of the flag register or a write of the value
    struct FixedOp {
        const RegisterTable::Feature* feature;
        bool flags;
        U32 value;
    };
    const U32 exposureChunk = entryValue(*this->m_chunkSelector, "ExposureTime");
    const U32 gainChunk = entryValue(*this->m_chunkSelector, "Gain");
    const FixedOp lutOps[] = {{this->m_lutEnable, true, 0}, {this->m_lutEnable, false, 0}};
    const FixedOp chunkOps[] = {
        {this->m_chunkModeActive, true, 0},
        {this->m_chunkModeActive, false, 1},
        {this->m_chunkSelector, true, 0},
        {this->m_chunkSelector, false, exposureChunk},
        {this->m_chunkEnable, true, 0},
        {this->m_chunkEnable, false, 1},
        {this->m_chunkSelector, false, gainChunk},
        {this->m_chunkEnable, true, 0},
        {this->m_chunkEnable, false, 1},
    };
    const FixedOp* ops = nullptr;
    U32 opCount = 0;
    bool* done = nullptr;
    if ((not this->m_start.lutDone) && (this->m_start.position >= RegisterTable::WRITE_ROWS_BEFORE_LUT)) {
        ops = lutOps;
        opCount = FW_NUM_ARRAY_ELEMENTS(lutOps);
        done = &this->m_start.lutDone;
    } else if ((not this->m_start.chunkDone) && (this->m_start.position >= RegisterTable::WRITE_ROWS_BEFORE_CHUNK)) {
        ops = chunkOps;
        opCount = FW_NUM_ARRAY_ELEMENTS(chunkOps);
        done = &this->m_start.chunkDone;
    } else {
        // no fixed row is due
    }
    if (ops == nullptr) {
        return false;
    }
    FW_ASSERT(this->m_start.fixedOp < opCount, static_cast<FwAssertArgType>(this->m_start.fixedOp));
    const FixedOp& op = ops[this->m_start.fixedOp];
    FW_ASSERT(op.feature != nullptr);
    const RegisterTable::Feature& feature = *op.feature;
    bool ok = true;
    if (not op.flags) {
        // Written whatever the flag register says of locking
        if (not this->writeRegister(feature.address, op.value)) {
            ok = false;
            this->refuseParameter(feature.name);
        }
    } else if (feature.flagsAddress != RegisterTable::NO_ADDRESS) {
        U32 flags = 0;
        if (not this->readRegister(feature.flagsAddress, flags)) {
            ok = false;
            this->failStart();
        } else if ((not RegisterTable::isAvailable(feature, flags)) ||
                   (not RegisterTable::isImplemented(feature, flags))) {
            ok = false;
            const Fw::String name(feature.name);
            this->log_WARNING_HI_FixedFeatureUnavailable(name);
            this->faultStart();
        } else {
            // available: written by the next operation
        }
    } else {
        // no flag register: written
    }
    if (ok) {
        this->m_start.fixedOp += 1;
        if (this->m_start.fixedOp >= opCount) {
            this->m_start.fixedOp = 0;
            *done = true;
        }
    }
    return true;
}

void CameraManager::checkStart() {
    // Image bytes of the read-back width, height and pixel format: the bits per pixel are in the format code
    const U64 bits = (this->m_frame.pixelFormatCode >> 16) & 0xFFu;
    const U64 imageBytes =
        ((static_cast<U64>(this->m_frame.width) * static_cast<U64>(this->m_frame.height) * bits) + 7u) / 8u;
    const bool twelveBit =
        (this->m_frame.pixelFormatCode == PFNC_BAYER_RG12P) || (this->m_frame.pixelFormatCode == PFNC_BAYER_RG16);
    if ((this->m_frame.width > IMAGE_SIDE_MAX) || (this->m_frame.height > IMAGE_SIDE_MAX) ||
        ((this->m_frame.pixelFormatCode == PFNC_BAYER_RG12P) && ((this->m_frame.width & 1u) != 0))) {
        // A side beyond any camera (the image bytes above are then not to be relied on), or a packed 12-bit
        // row that does not end on a byte: not an image of the Stored pixel data table
        const char* const name = (this->m_frame.height > IMAGE_SIDE_MAX) ? "Height" : "Width";
        const GenCpControl::Result result = {ControlStatus::MALFORMED, 0, 0};
        (void)this->noteExchange(mustFind(name)->address, result);
        this->failStart();
    } else if (imageBytes > this->m_maxPayloadBytes) {
        this->log_WARNING_HI_PayloadTooLarge(static_cast<U32>(FW_MIN(imageBytes, static_cast<U64>(U32_MAX))),
                                             this->m_maxPayloadBytes);
        this->faultStart();
    } else if ((imageBytes == 0) || (this->m_frame.payloadSize < imageBytes) ||
               ((this->m_frame.payloadSize - imageBytes) > Cfg::CHUNK_BYTES_MAX)) {
        const GenCpControl::Result result = {ControlStatus::MALFORMED, 0, 0};
        (void)this->noteExchange(this->m_payloadSize->address, result);
        this->failStart();
    } else if (this->m_start.softwareAe && (not twelveBit)) {
        this->log_WARNING_HI_SoftwareAeFormat(this->m_frame.pixelFormat);
        this->faultStart();
    } else {
        this->m_storedInfo.imageBytes = static_cast<U32>(imageBytes);
        this->m_storedInfo.chunkBytes = this->m_frame.payloadSize - static_cast<U32>(imageBytes);
        // Software auto-exposure of the sequence
        this->m_ae.on = this->m_start.softwareAe;
        this->m_ae.haveWritten = false;
        this->m_ae.lastWrittenUs = 0.0;
        this->m_ae.failureRaised = false;
        this->m_ae.skipImages = 0;
        F64 rate = 0.0;
        const bool haveRate = this->parameterValue(RegisterTable::FRAME_RATE_PARAMETER, rate) && (rate > 0.0);
        this->m_ae.rateLimit = this->m_ae.rateLimit && haveRate;
        this->m_ae.ratePeriodUs = haveRate ? (1000000.0 / rate) : 0.0;
        this->m_ae.wholeWindow = this->windowOutside(this->m_slotPrm.window) != 0;
        if (this->m_ae.wholeWindow) {
            this->log_WARNING_LO_AeWindowOutsideImage(this->m_slotPrm.window, this->m_frame.width,
                                                      this->m_frame.height);
        }
        this->copyAeSettings();
        this->tlmWrite_AeExposureWritten(0.0);
        this->nextStep(StartStep::STREAM);
    }
}

bool CameraManager::elapsedMs(const Os::RawTime& since, U32& elapsed) {
    Os::RawTime now(WAIT_CLOCK);
    U32 elapsedUs = 0;
    const bool ok = (now.now() == Os::RawTime::OP_OK) && (now.getDiffUsec(since, elapsedUs) == Os::RawTime::OP_OK);
    elapsed = elapsedUs / 1000u;
    return ok;
}

bool CameraManager::powerRetry(bool atOpen, ControlStatus::T status) {
    if ((not this->m_start.autoPower) || this->m_start.answered || (not notAcknowledged(status))) {
        return false;
    }
    this->m_start.failOpen = atOpen;
    this->m_start.failOpenStatus = status;
    U32 elapsed = 0;
    const bool passed =
        (not elapsedMs(this->m_requestTime, elapsed)) || (elapsed >= (this->m_start.powerWaitS * 1000u));
    if ((this->m_start.powerWaitS == 0) || passed) {
        // No further try: the slot faults as a start with auto power off does
        return false;
    }
    // The next try opens the transport and reads the identity
    this->closeDuringStart();
    if (not this->m_start.waitRaised) {
        this->m_start.waitRaised = true;
        this->log_ACTIVITY_HI_CameraPowerWait(this->m_sequence, this->m_start.powerWaitS);
    }
    this->nextStep(StartStep::OPEN);
    this->m_start.justOpened = false;
    this->m_start.waitedMs = 0;
    this->m_start.waiting = true;
    this->m_start.retrySent = false;
    this->m_start.sliceEnd = true;
    return true;
}

void CameraManager::powerTick() {
    U32 elapsed = 0;
    const bool passed =
        (not elapsedMs(this->m_requestTime, elapsed)) || (elapsed >= (this->m_start.powerWaitS * 1000u));
    if (passed) {
        // The event of the last failed try
        if (this->m_start.failOpen) {
            this->log_WARNING_HI_CameraOpenFailed(this->m_backend, this->m_start.failOpenStatus);
        } else {
            this->log_WARNING_HI_ControlFailed(this->m_start.failStep, this->m_start.failAddress,
                                               this->m_start.failResult.status, this->m_start.failResult.gencpStatus);
        }
        this->m_readerLock.lock();
        const bool inCall = this->m_reader.call != ReaderCall::NONE;
        this->m_readerLock.unLock();
        if (inCall) {
            this->faultStartHandedOver();
        } else {
            this->faultStart();
        }
    } else if (not this->m_start.retrySent) {
        U32 sinceTry = 0;
        if ((not elapsedMs(this->m_tryTime, sinceTry)) || (sinceTry >= Cfg::POWER_RETRY_MS)) {
            this->m_start.retrySent = true;
            this->startStep_internalInterfaceInvoke(this->m_sequence);
        }
    } else {
        // the message of the next try is in the queue
    }
}

// ----------------------------------------------------------------------
// Slot parameters and software auto-exposure
// ----------------------------------------------------------------------

void CameraManager::parameterUpdated(FwPrmIdType id) {
    (void)id;
    // Called on the thread of the command's sender: the component thread reads the values
    this->m_readerLock.lock();
    this->m_reader.prmChanged = true;
    this->m_readerLock.unLock();
}

void CameraManager::takeParameters() {
    this->m_readerLock.lock();
    const bool changed = this->m_reader.prmChanged;
    this->m_reader.prmChanged = false;
    this->m_readerLock.unLock();
    if (changed) {
        this->checkParameters();
    }
}

U32 CameraManager::windowOutside(const AeWindow& window) const {
    const U32 width = this->m_frame.width;
    const U32 height = this->m_frame.height;
    U32 member = 0;
    if ((window.get_width() == 0) || (window.get_height() == 0)) {
        // the whole image
    } else if (window.get_offsetX() >= width) {
        member = 1;
    } else if (window.get_offsetY() >= height) {
        member = 2;
    } else if (window.get_width() > (width - window.get_offsetX())) {
        member = 3;
    } else if (window.get_height() > (height - window.get_offsetY())) {
        member = 4;
    } else {
        // inside
    }
    return member;
}

void CameraManager::copyAeSettings() {
    const bool whole = this->m_ae.wholeWindow;
    this->m_readerLock.lock();
    this->m_reader.ae.fraction = this->m_slotPrm.fraction;
    this->m_reader.ae.offsetX = whole ? 0 : this->m_slotPrm.window.get_offsetX();
    this->m_reader.ae.offsetY = whole ? 0 : this->m_slotPrm.window.get_offsetY();
    this->m_reader.ae.width = whole ? 0 : this->m_slotPrm.window.get_width();
    this->m_reader.ae.height = whole ? 0 : this->m_slotPrm.window.get_height();
    this->m_reader.ae.step = this->m_slotPrm.step;
    this->m_readerLock.unLock();
}

void CameraManager::writeSlotChannels() {
    this->tlmWrite_AeFraction(this->m_slotPrm.fraction);
    this->tlmWrite_AeTarget(this->m_slotPrm.target);
    this->tlmWrite_AeBand(this->m_slotPrm.band);
    this->tlmWrite_AeClip(this->m_slotPrm.clip);
    this->tlmWrite_AeDesaturation(this->m_slotPrm.desaturation);
    this->tlmWrite_AeBlack(this->m_slotPrm.black);
    this->tlmWrite_AeExposureMin(this->m_slotPrm.exposureMinUs);
    this->tlmWrite_AeExposureMax(this->m_slotPrm.exposureMaxUs);
    this->tlmWrite_AeWindowInUse(this->m_slotPrm.window);
    this->tlmWrite_AeStep(this->m_slotPrm.step);
    this->tlmWrite_AeHold(this->m_slotPrm.hold);
    this->tlmWrite_AutoPower(this->m_slotPrm.autoPower);
    this->tlmWrite_PowerOnWait(this->m_slotPrm.powerOnWaitS);
}

void CameraManager::readSlotParameters(SlotPrm& prm) {
    Fw::ParamValid valid = Fw::ParamValid::INVALID;
    prm.fraction = this->paramGet_AE_FRACTION(valid);
    prm.target = this->paramGet_AE_TARGET(valid);
    prm.band = this->paramGet_AE_BAND(valid);
    prm.clip = this->paramGet_AE_CLIP(valid);
    prm.desaturation = this->paramGet_AE_DESATURATION(valid);
    prm.black = this->paramGet_AE_BLACK(valid);
    prm.exposureMinUs = this->paramGet_AE_EXPOSURE_MIN(valid);
    prm.exposureMaxUs = this->paramGet_AE_EXPOSURE_MAX(valid);
    prm.window = this->paramGet_AE_WINDOW(valid);
    prm.step = this->paramGet_AE_STEP(valid);
    prm.hold = this->paramGet_AE_HOLD(valid).e;
    prm.autoPower = this->paramGet_AUTO_POWER(valid).e;
    prm.powerOnWaitS = this->paramGet_POWER_ON_WAIT(valid);
}

void CameraManager::checkParameters() {
    SlotPrm read;
    this->readSlotParameters(read);
    SlotPrm& use = this->m_slotPrm;
    SlotPrm& last = this->m_checkedPrm;
    // A value is checked once: against its range and, where two values bound each other, against the value in
    // use of the other. A not-a-number fails every comparison below.
    if (not sameBits(read.fraction, last.fraction)) {
        if ((read.fraction > 0.0f) && (read.fraction <= 1.0f)) {
            use.fraction = read.fraction;
        } else {
            this->log_WARNING_LO_SlotParameterIgnored(SlotParameter::AE_FRACTION, static_cast<F64>(read.fraction));
        }
    }
    if (not sameBits(read.target, last.target)) {
        if ((read.target > use.black) && (read.target <= static_cast<F32>(SAMPLE_MAX)) &&
            ((use.clip == SAMPLE_MAX) || (read.target < static_cast<F32>(use.clip)))) {
            use.target = read.target;
        } else {
            this->log_WARNING_LO_SlotParameterIgnored(SlotParameter::AE_TARGET, static_cast<F64>(read.target));
        }
    }
    if (not sameBits(read.band, last.band)) {
        if ((read.band >= 0.0f) && (read.band <= 1.0f)) {
            use.band = read.band;
        } else {
            this->log_WARNING_LO_SlotParameterIgnored(SlotParameter::AE_BAND, static_cast<F64>(read.band));
        }
    }
    if (read.clip != last.clip) {
        if ((static_cast<F32>(read.clip) > use.target) && (read.clip <= SAMPLE_MAX)) {
            use.clip = read.clip;
        } else {
            this->log_WARNING_LO_SlotParameterIgnored(SlotParameter::AE_CLIP, static_cast<F64>(read.clip));
        }
    }
    if (not sameBits(read.desaturation, last.desaturation)) {
        if (read.desaturation > 1.0f) {
            use.desaturation = read.desaturation;
        } else {
            this->log_WARNING_LO_SlotParameterIgnored(SlotParameter::AE_DESATURATION,
                                                      static_cast<F64>(read.desaturation));
        }
    }
    if (not sameBits(read.black, last.black)) {
        if ((read.black >= 0.0f) && (read.black < use.target)) {
            use.black = read.black;
        } else {
            this->log_WARNING_LO_SlotParameterIgnored(SlotParameter::AE_BLACK, static_cast<F64>(read.black));
        }
    }
    if (not sameBits(read.exposureMinUs, last.exposureMinUs)) {
        if ((read.exposureMinUs >= 0.0) && (read.exposureMinUs <= use.exposureMaxUs)) {
            use.exposureMinUs = read.exposureMinUs;
        } else {
            this->log_WARNING_LO_SlotParameterIgnored(SlotParameter::AE_EXPOSURE_MIN, read.exposureMinUs);
        }
    }
    if (not sameBits(read.exposureMaxUs, last.exposureMaxUs)) {
        if (read.exposureMaxUs >= use.exposureMinUs) {
            use.exposureMaxUs = read.exposureMaxUs;
        } else {
            this->log_WARNING_LO_SlotParameterIgnored(SlotParameter::AE_EXPOSURE_MAX, read.exposureMaxUs);
        }
    }
    if (not sameWindow(read.window, last.window)) {
        // Checked against the read-back image whenever one is held for the current start or capture
        const bool imageHeld = (this->m_state == SlotState::CAPTURING) ||
                               (this->m_start.active && ((this->m_start.step == StartStep::STREAM) ||
                                                         (this->m_start.step == StartStep::START)));
        const U32 member = imageHeld ? this->windowOutside(read.window) : 0;
        if (member == 0) {
            use.window = read.window;
            this->m_ae.wholeWindow = false;
        } else {
            const U32 members[] = {read.window.get_offsetX(), read.window.get_offsetY(), read.window.get_width(),
                                   read.window.get_height()};
            this->log_WARNING_LO_SlotParameterIgnored(SlotParameter::AE_WINDOW, static_cast<F64>(members[member - 1]));
        }
    }
    if (read.step != last.step) {
        if ((read.step % 2u) == 1u) {
            use.step = read.step;
        } else {
            this->log_WARNING_LO_SlotParameterIgnored(SlotParameter::AE_STEP, static_cast<F64>(read.step));
        }
    }
    if (read.powerOnWaitS != last.powerOnWaitS) {
        if (read.powerOnWaitS <= Cfg::POWER_ON_WAIT_MAX_S) {
            use.powerOnWaitS = read.powerOnWaitS;
        } else {
            this->log_WARNING_LO_SlotParameterIgnored(SlotParameter::POWER_ON_WAIT,
                                                      static_cast<F64>(read.powerOnWaitS));
        }
    }
    use.hold = read.hold;
    use.autoPower = read.autoPower;
    last = read;
    this->copyAeSettings();
    this->writeSlotChannels();
}

void CameraManager::parametersLoaded() {
    // Before the component thread starts: the loaded values are checked as one set
    SlotPrm read;
    this->readSlotParameters(read);
    SlotPrm& use = this->m_slotPrm;
    if ((read.fraction > 0.0f) && (read.fraction <= 1.0f)) {
        use.fraction = read.fraction;
    } else {
        this->log_WARNING_LO_SlotParameterIgnored(SlotParameter::AE_FRACTION, static_cast<F64>(read.fraction));
    }
    if ((read.band >= 0.0f) && (read.band <= 1.0f)) {
        use.band = read.band;
    } else {
        this->log_WARNING_LO_SlotParameterIgnored(SlotParameter::AE_BAND, static_cast<F64>(read.band));
    }
    if (read.desaturation > 1.0f) {
        use.desaturation = read.desaturation;
    } else {
        this->log_WARNING_LO_SlotParameterIgnored(SlotParameter::AE_DESATURATION, static_cast<F64>(read.desaturation));
    }
    if ((read.step % 2u) == 1u) {
        use.step = read.step;
    } else {
        this->log_WARNING_LO_SlotParameterIgnored(SlotParameter::AE_STEP, static_cast<F64>(read.step));
    }
    if (read.powerOnWaitS <= Cfg::POWER_ON_WAIT_MAX_S) {
        use.powerOnWaitS = read.powerOnWaitS;
    } else {
        this->log_WARNING_LO_SlotParameterIgnored(SlotParameter::POWER_ON_WAIT, static_cast<F64>(read.powerOnWaitS));
    }
    // Black, target and clip bound each other: taken together or not at all
    const bool levels = (read.black >= 0.0f) && (read.black < read.target) &&
                        (read.target <= static_cast<F32>(SAMPLE_MAX)) && (read.clip <= SAMPLE_MAX) &&
                        ((read.clip == SAMPLE_MAX) || (read.target < static_cast<F32>(read.clip)));
    if (levels) {
        use.black = read.black;
        use.target = read.target;
        use.clip = read.clip;
    } else {
        if (not sameBits(read.black, use.black)) {
            this->log_WARNING_LO_SlotParameterIgnored(SlotParameter::AE_BLACK, static_cast<F64>(read.black));
        }
        if (not sameBits(read.target, use.target)) {
            this->log_WARNING_LO_SlotParameterIgnored(SlotParameter::AE_TARGET, static_cast<F64>(read.target));
        }
        if (read.clip != use.clip) {
            this->log_WARNING_LO_SlotParameterIgnored(SlotParameter::AE_CLIP, static_cast<F64>(read.clip));
        }
    }
    // The two exposure limits as well
    if ((read.exposureMinUs >= 0.0) && (read.exposureMaxUs >= read.exposureMinUs)) {
        use.exposureMinUs = read.exposureMinUs;
        use.exposureMaxUs = read.exposureMaxUs;
    } else {
        if (not sameBits(read.exposureMinUs, use.exposureMinUs)) {
            this->log_WARNING_LO_SlotParameterIgnored(SlotParameter::AE_EXPOSURE_MIN, read.exposureMinUs);
        }
        if (not sameBits(read.exposureMaxUs, use.exposureMaxUs)) {
            this->log_WARNING_LO_SlotParameterIgnored(SlotParameter::AE_EXPOSURE_MAX, read.exposureMaxUs);
        }
    }
    // No image is held: the window is checked at capture start
    use.window = read.window;
    use.hold = read.hold;
    use.autoPower = read.autoPower;
    this->m_checkedPrm = read;
    this->copyAeSettings();
    this->m_readerLock.lock();
    this->m_reader.prmChanged = false;
    this->m_readerLock.unLock();
    this->writeSlotChannels();
}

void CameraManager::autoExpose(F64 exposureTime, U16 measuredValue, AeAction::T& action, bool& limited) {
    const SlotPrm& prm = this->m_slotPrm;
    const F64 measured = static_cast<F64>(measuredValue);
    const F64 target = static_cast<F64>(prm.target);
    const F64 black = static_cast<F64>(prm.black);
    F64 next = exposureTime;
    bool haveNext = false;
    limited = false;
    if (prm.hold == Fw::On::ON) {
        action = AeAction::HELD;
    } else if (measuredValue >= prm.clip) {
        action = AeAction::DESATURATE;
        // AE_DESATURATION in use is above 1
        next = exposureTime / static_cast<F64>(prm.desaturation);
        haveNext = true;
    } else if (std::fabs(measured - target) > (static_cast<F64>(prm.band) * target)) {
        action = AeAction::ADJUST;
        const F64 above = measured - black;
        next = exposureTime * (target - black) / ((above > 1.0) ? above : 1.0);
        haveNext = true;
    } else {
        action = AeAction::IN_BAND;
    }
    // The images that wait a failed write out are measured and their action computed as before
    const bool waitingOut = this->m_ae.skipImages > 0;
    if (waitingOut) {
        this->m_ae.skipImages -= 1;
    }
    if (haveNext) {
        // The lower limit, then the upper
        F64 lower = prm.exposureMinUs;
        if (this->m_ae.lowerUs > lower) {
            lower = this->m_ae.lowerUs;
        }
        F64 upper = prm.exposureMaxUs;
        if (this->m_ae.upperUs < upper) {
            upper = this->m_ae.upperUs;
        }
        if (this->m_ae.rateLimit && (this->m_ae.ratePeriodUs < upper)) {
            upper = this->m_ae.ratePeriodUs;
        }
        if (next < lower) {
            next = lower;
            limited = true;
        }
        if (next > upper) {
            next = upper;
            limited = true;
        }
        const bool differs =
            (std::fabs(next - exposureTime) > AE_WRITE_DELTA_US) &&
            ((not this->m_ae.haveWritten) || (std::fabs(next - this->m_ae.lastWrittenUs) > AE_WRITE_DELTA_US));
        U32 raw = 0;
        if (differs && (not waitingOut) && RegisterTable::toRaw(*this->m_exposureTime, next, 0, raw)) {
            const U32 wait = FW_MIN(this->ackTimeoutMs(), Cfg::AE_ACK_WAIT_MAX_MS);
            const GenCpControl::Result result = this->m_control.writeU32(this->m_exposureTime->address, raw, wait);
            if (result.status == ControlStatus::OK) {
                this->m_ae.haveWritten = true;
                this->m_ae.lastWrittenUs = next;
                this->tlmWrite_AeExposureWritten(next);
            } else {
                count(this->m_ae.writesFailed, 1);
                this->tlmWrite_AeWritesFailed(this->m_ae.writesFailed);
                if (not this->m_ae.failureRaised) {
                    this->m_ae.failureRaised = true;
                    this->log_WARNING_LO_AeExposureWriteFailed(next, result.status, result.gencpStatus);
                }
                this->m_ae.skipImages = Cfg::AE_WRITE_RETRY_IMAGES;
            }
        }
    }
}

}  // namespace Blackfly
