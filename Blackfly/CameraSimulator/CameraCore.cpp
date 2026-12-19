// ======================================================================
// \title  CameraCore.cpp
// \brief  GenCP handler and acquisition engine of the simulated camera
// ======================================================================
#include "Blackfly/CameraSimulator/CameraCore.hpp"
#include <Fw/Types/Assert.hpp>
#include <cstdio>
#include <cstring>
#include <openssl/evp.h>
#include <zlib.h>
#include "Blackfly/CameraSimulator/RegisterAddresses.hpp"

namespace Blackfly {
namespace CamSim {

namespace {

const U32 MAGIC_CONTROL = 0x43563355u;  // "U3VC"
const U32 MAGIC_LEADER = 0x4C563355u;   // "U3VL"
const U32 MAGIC_TRAILER = 0x54563355u;  // "U3VT"
const U16 PAYLOAD_TYPE_IMAGE = 0x0001;
const U32 SIRM_TRANSFER_SIZE = 0x0002001Cu;
const U32 SIRM_TRANSFER_COUNT = 0x00020020u;
const U32 SIRM_FINAL1_SIZE = 0x00020024u;
const U32 SIRM_FINAL2_SIZE = 0x00020028u;
const U32 STREAM_ENABLE_BIT = 0x1u;
const U32 MAX_RECORD_BYTES = 1048576;  // largest payload transfer the socket record carries
const U32 TRIGGER_SOURCE_SOFTWARE = 31;  // enumeration value of TriggerSource "Software"
const U32 LOG_LINE_BYTES = 160;
const U64 NS_PER_MS = 1000000ull;
const U32 ACQUISITION_MODE_SINGLE = 1;
const U32 ACQUISITION_MODE_MULTI = 2;
const U32 UNLIMITED_FRAMES = 0xFFFFFFFFu;
const U32 MAX_PENDING_NOTICES = 8;  // the longest pending command is 500 ms: four notices

U64 load(const U8* bytes, U32 sizeBytes) {
    U64 value = 0;
    for (U32 i = 0; i < sizeBytes; i++) {
        value |= static_cast<U64>(bytes[i]) << (8 * i);
    }
    return value;
}

void store(U8* bytes, U64 value, U32 sizeBytes) {
    for (U32 i = 0; i < sizeBytes; i++) {
        bytes[i] = static_cast<U8>(value >> (8 * i));
    }
}

}  // namespace

CameraCore::CameraCore()
    : m_sink(nullptr), m_image(nullptr), m_slot(0), m_pending(false), m_pendingIsStart(false), m_pendingRequestId(0),
      m_pendingDoneNs(0), m_pendingNextNoticeNs(0), m_acquiring(false), m_streamEnabled(false), m_nextFrameNs(0), m_framesRemaining(0xFFFFFFFFu), m_lastStopNs(NO_DEADLINE),
      m_blockId(0), m_queueHead(0), m_queueCount(0), m_stage(STAGE_IDLE), m_abandon(false), m_payloadBytes(0),
      m_payloadSent(0), m_payloadLimit(0), m_transferIndex(0), m_recordBytes(0), m_framesSent(0), m_framesDropped(0), m_framesLate(0), m_hash(nullptr), m_hashOn(true) {
    (void)::memset(&this->m_exposureLag, 0, sizeof this->m_exposureLag);
    (void)::memset(&this->m_gainLag, 0, sizeof this->m_gainLag);
    (void)::memset(&this->m_current, 0, sizeof this->m_current);
    (void)::memset(this->m_command, 0, sizeof this->m_command);
    (void)::memset(this->m_ack, 0, sizeof this->m_ack);
    (void)::memset(this->m_verdicts, 0, sizeof this->m_verdicts);
    (void)::memset(this->m_queue, 0, sizeof this->m_queue);
    (void)::memset(this->m_leader, 0, sizeof this->m_leader);
    (void)::memset(this->m_trailer, 0, sizeof this->m_trailer);
    this->m_current.blockId = 0;
    this->m_current.timestampNs = 0;
}

CameraCore::~CameraCore() {
    ::EVP_MD_CTX_free(static_cast<EVP_MD_CTX*>(this->m_hash));
}

void CameraCore::init(U32 slot, U8* image, CoreSink* sink) {
    FW_ASSERT(image != nullptr);
    FW_ASSERT(sink != nullptr);
    if (this->m_hash == nullptr) {
        // Startup: the one allocation of the digest state
        this->m_hash = ::EVP_MD_CTX_new();
        FW_ASSERT(this->m_hash != nullptr);
    }
    this->m_slot = slot;
    this->m_image = image;
    this->m_sink = sink;
    this->m_registers.init(slot);
    this->m_renderer.init(slot, image);
}

void CameraCore::powerUp(U64 nowNs) {
    (void)nowNs;
    this->m_registers.powerUp();
    this->m_pending = false;
    this->stopAcquisition();
    this->m_lastStopNs = NO_DEADLINE;
    this->m_streamEnabled = false;
    this->m_stage = STAGE_IDLE;
    this->m_abandon = false;
    this->m_blockId = 0;
    (void)::memset(this->m_command, 0, sizeof this->m_command);
}

void CameraCore::acknowledge(U16 status, U16 ackCommand, U16 requestId, const U8* payload, U32 payloadBytes, U32 lengthField) {
    FW_ASSERT(payloadBytes <= MAX_COMMAND_BYTES - GENCP_HEADER_BYTES, static_cast<FwAssertArgType>(payloadBytes));
    store(&this->m_ack[0], MAGIC_CONTROL, 4);
    store(&this->m_ack[4], status, 2);
    store(&this->m_ack[6], ackCommand, 2);
    store(&this->m_ack[8], lengthField, 2);
    store(&this->m_ack[10], requestId, 2);
    if (payloadBytes > 0) {
        FW_ASSERT(payload != nullptr);
        (void)::memmove(&this->m_ack[GENCP_HEADER_BYTES], payload, payloadBytes);
    }
    this->m_sink->sendAck(this->m_ack, GENCP_HEADER_BYTES + payloadBytes);
}

void CameraCore::logMessage(U32 sizeBytes, U16 command, U16 requestId, U64 address, U32 count, Verdict verdict, U16 status, U32 ackBytes) {
    static const char* const NAMES[VERDICT_COUNT] = {"ACCEPTED", "UNMODELLED", "REJECTED"};
    char line[LOG_LINE_BYTES];
    this->m_verdicts[verdict]++;
    (void)::snprintf(line, sizeof line, "MSG control DATA %u 0x%04X %u 0x%08llX %u %s 0x%04X %u", sizeBytes, command, requestId,
                     static_cast<unsigned long long>(address), count, NAMES[verdict], status, ackBytes);
    this->m_sink->logLine(line);
}

void CameraCore::handleCommand(const U8* bytes, U32 sizeBytes, U64 nowNs) {
    FW_ASSERT(bytes != nullptr);
    this->service(nowNs);
    if (sizeBytes > MAX_COMMAND_BYTES) {
        this->logMessage(sizeBytes, 0, 0, 0, 0, VERDICT_REJECTED, 0, 0);
        return;
    }
    // The camera's command buffer keeps the bytes of the last answered command: a short command
    // is answered as if the missing fields were that command's (03b-gencp-malformed). A command
    // that gets no answer leaves the buffer as it was.
    U8 candidate[MAX_COMMAND_BYTES];
    (void)::memcpy(candidate, this->m_command, sizeof candidate);
    (void)::memcpy(candidate, bytes, sizeBytes);
    const U32 magic = static_cast<U32>(load(&candidate[0], 4));
    const U16 flags = static_cast<U16>(load(&candidate[4], 2));
    const U16 command = static_cast<U16>(load(&candidate[6], 2));
    const U16 requestId = static_cast<U16>(load(&candidate[10], 2));
    const U64 address = load(&candidate[12], 8);
    const bool isRead = (command == COMMAND_READMEM);
    const U16 ackCommand = static_cast<U16>(command + 1);
    if ((magic != MAGIC_CONTROL) || ((flags & FLAG_REQUEST_ACK) == 0) || (!isRead && (command != COMMAND_WRITEMEM))) {
        this->logMessage(sizeBytes, command, requestId, address, 0, VERDICT_REJECTED, 0, 0);
        return;
    }
    (void)::memcpy(this->m_command, candidate, sizeof this->m_command);
    if (this->m_pending) {
        const U32 body = isRead ? 0u : 4u;
        const U8 zero[4] = {0, 0, 0, 0};
        this->logMessage(sizeBytes, command, requestId, address, 0, VERDICT_ACCEPTED, STATUS_BUSY, GENCP_HEADER_BYTES + body);
        this->acknowledge(STATUS_BUSY, ackCommand, requestId, zero, body, body);
        return;
    }
    if (isRead) {
        const U32 count = static_cast<U32>(load(&this->m_command[22], 2));
        U8* const out = &this->m_ack[GENCP_HEADER_BYTES];
        U32 copied = 0;
        const GenCpStatus status = this->m_registers.read(address, count, out, copied);
        const Verdict verdict = this->m_registers.isUnmodelled(address) ? VERDICT_UNMODELLED : VERDICT_ACCEPTED;
        this->logMessage(sizeBytes, command, requestId, address, count, verdict, status, GENCP_HEADER_BYTES + copied);
        // A count that does not fit is cut, and the length field still names the count asked for
        this->acknowledge(status, ackCommand, requestId, out, copied, (status == STATUS_SUCCESS) ? count : copied);
        return;
    }
    // WRITEMEM: the data are the bytes after the address, as many as were sent
    const U32 dataBytes = (sizeBytes > GENCP_HEADER_BYTES + 8) ? (sizeBytes - GENCP_HEADER_BYTES - 8) : 0;
    const U8* const data = &this->m_command[GENCP_HEADER_BYTES + 8];
    const GenCpStatus status = this->m_registers.write(address, data, dataBytes);
    U8 result[4] = {0, 0, 0, 0};
    store(&result[2], (status == STATUS_SUCCESS) ? dataBytes : 0, 2);
    const Verdict verdict = this->m_registers.isUnmodelled(address) ? VERDICT_UNMODELLED : VERDICT_ACCEPTED;
    const bool starts = (status == STATUS_SUCCESS) && (dataBytes > 0) &&
                        (((address == Addr::ACQUISITION_START) && !this->m_acquiring) ||
                         ((address == Addr::TEST_PENDING_ACK) && (load(data, 4) > 0)));
    this->logMessage(sizeBytes, command, requestId, address, dataBytes, verdict, status, GENCP_HEADER_BYTES + 4);
    if (starts) {
        // Slow command: pending acknowledgement now, the final one when the time has passed
        // A start within 100 ms of the stop of a running acquisition, with the stream neither disabled
        // nor reset in between, takes 60 ms longer (10b-start-stop-ordering, note G3)
        const bool afterStop = (this->m_lastStopNs != NO_DEADLINE) && ((nowNs - this->m_lastStopNs) < RESTART_WINDOW_NS);
        const U64 startDelayNs = afterStop ? (START_DELAY_NS + RESTART_EXTRA_NS) : START_DELAY_NS;
        const U64 delayNs = (address == Addr::ACQUISITION_START) ? startDelayNs : load(data, 4) * NS_PER_MS;
        this->m_pending = true;
        this->m_pendingIsStart = (address == Addr::ACQUISITION_START);
        this->m_pendingRequestId = requestId;
        this->m_pendingDoneNs = nowNs + delayNs;
        this->m_pendingNextNoticeNs = nowNs + PENDING_INTERVAL_NS;
        this->service(nowNs);
        return;
    }
    // The write takes effect before its acknowledgement leaves: no leader follows the acknowledgement of a stop
    if ((status == STATUS_SUCCESS) && (dataBytes > 0)) {
        const char* const feature = RegisterModel::featureName(address);
        if (feature != nullptr) {
            char line[LOG_LINE_BYTES];
            (void)::snprintf(line, sizeof line, "WRITE %s %u %llu", feature, static_cast<U32>(load(data, FW_MIN(dataBytes, 4u))),
                             static_cast<unsigned long long>(nowNs));
            this->m_sink->logLine(line);
        }
        this->afterWrite(address, static_cast<U32>(load(data, FW_MIN(dataBytes, 4u))), nowNs);
    }
    this->acknowledge(status, ackCommand, requestId, result, sizeof result, sizeof result);
}

void CameraCore::afterWrite(U64 address, U32 value, U64 nowNs) {
    if (address == Addr::ACQUISITION_STOP) {
        this->m_lastStopNs = this->m_acquiring ? nowNs : this->m_lastStopNs;
        this->stopAcquisition();
    } else if (address == SIRM_CONTROL_ADDRESS) {
        const bool enable = (value & STREAM_ENABLE_BIT) != 0;
        if (enable && !this->m_streamEnabled) {
            this->m_blockId = 0;  // the block ID restarts when the stream is enabled again
        }
        if (!enable) {
            this->stopAcquisition();  // clearing the bit while acquiring ends the acquisition
            this->m_lastStopNs = NO_DEADLINE;
        }
        this->m_streamEnabled = enable;
    } else if (address == Addr::EXPOSURE_TIME) {
        this->lagWrite(this->m_exposureLag, this->m_registers.get(Addr::EXPOSURE_TIME));
    } else if (address == GAIN_ADDRESS) {
        this->lagWrite(this->m_gainLag, this->m_registers.get(GAIN_ADDRESS));
    } else if (address == TIMESTAMP_LATCH_ADDRESS) {
        this->m_registers.set64(TIMESTAMP_LATCH_VALUE_ADDRESS, nowNs);
    } else if (address == Addr::TRIGGER_SOFTWARE) {
        const bool software = (this->m_registers.get(Addr::TRIGGER_MODE) != 0) &&
                              (this->m_registers.get(Addr::TRIGGER_SOURCE) == TRIGGER_SOURCE_SOFTWARE);
        if (this->m_acquiring && software) {
            this->queueFrame(nowNs);
        }
    } else if ((address == Addr::TRIGGER_MODE) && (value != 0)) {
        // TriggerMode went on: free-running frames end; frames already queued are still sent
        this->m_nextFrameNs = NO_DEADLINE;
    } else if (this->m_acquiring && (this->m_registers.get(Addr::TRIGGER_MODE) == 0) && (this->m_nextFrameNs == NO_DEADLINE)) {
        // TriggerMode went off while acquiring: free-running frames resume
        this->m_nextFrameNs = nowNs + this->m_registers.framePeriodNs();
    } else {
        // any other register: the register model has already taken the value
    }
}

void CameraCore::lagWrite(Lag& lag, U32 value) {
    if (!this->m_acquiring) {
        // Before AcquisitionStart a write applies to the first image
        lag.applied = value;
        lag.count = 0;
    } else {
        if (lag.count >= LAG_QUEUE_DEPTH) {
            // More writes than can wait: the newest takes the place of the one before it
            lag.count = LAG_QUEUE_DEPTH - 1;
        }
        lag.writes[lag.count].value = value;
        lag.writes[lag.count].imagesStarted = 0;
        lag.count++;
    }
}

void CameraCore::lagImageStart(Lag& lag) {
    // One more image starts: a write that has seen LAG_IMAGES - 1 starts already applies to this one
    U32 kept = 0;
    for (U32 i = 0; i < lag.count; i++) {
        lag.writes[i].imagesStarted++;
        if (lag.writes[i].imagesStarted >= LAG_IMAGES) {
            lag.applied = lag.writes[i].value;
        } else {
            lag.writes[kept] = lag.writes[i];
            kept++;
        }
    }
    lag.count = kept;
}

SceneKind CameraCore::parseScene(char* name, U32& flatUs) {
    // One name on one line: cut at the first character that ends it
    name[SCENE_NAME_BYTES - 1] = '\0';
    for (U32 i = 0; (i < SCENE_NAME_BYTES) && (name[i] != '\0'); i++) {
        if ((name[i] == '\n') || (name[i] == '\r') || (name[i] == ' ')) {
            name[i] = '\0';
        }
    }
    SceneKind kind = SCENE_DEFAULT;
    flatUs = 0;
    if (::strcmp(name, "ramp") == 0) {
        kind = SCENE_RAMP;
    } else if (::strcmp(name, "noise") == 0) {
        kind = SCENE_NOISE;
    } else if (::strncmp(name, "flat_", 5) == 0) {
        // A whole number of microseconds from 1 to 30 000 000, digits only
        U64 value = 0;
        bool digits = name[5] != '\0';
        for (U32 i = 5; (i < SCENE_NAME_BYTES) && (name[i] != '\0'); i++) {
            digits = digits && (name[i] >= '0') && (name[i] <= '9');
            value = digits ? (value * 10 + static_cast<U64>(name[i] - '0')) : 0;
        }
        if (digits && (value >= 1) && (value <= SCENE_FLAT_MAX_US)) {
            kind = SCENE_FLAT;
            flatUs = static_cast<U32>(value);
        }
    } else {
        // default, or a name that is no scene
    }
    if (kind == SCENE_DEFAULT) {
        (void)::snprintf(name, SCENE_NAME_BYTES, "default");
    }
    return kind;
}

U32 CameraCore::buildChunks(U32 imageBytes) {
    // Table 12: image chunk id and length, the enabled chunks, CRC last
    U8* out = &this->m_image[imageBytes];
    U32 size = 0;
    if (this->m_registers.chunkBytes() == 0) {
        return 0;
    }
    store(&out[size], CHUNK_ID_IMAGE, 4);
    store(&out[size + 4], imageBytes, 4);
    size += CHUNK_TAIL_BYTES;
    if (this->m_registers.chunkEnabled(CHUNK_SELECTOR_EXPOSURE_TIME)) {
        store(&out[size], this->m_current.exposureUs, 4);
        store(&out[size + 4], CHUNK_ID_EXPOSURE_TIME, 4);
        store(&out[size + 8], CHUNK_VALUE_BYTES, 4);
        size += CHUNK_VALUE_BYTES + CHUNK_TAIL_BYTES;
    }
    if (this->m_registers.chunkEnabled(CHUNK_SELECTOR_GAIN)) {
        store(&out[size], static_cast<U32>(this->m_current.gainRaw), 4);
        store(&out[size + 4], CHUNK_ID_GAIN, 4);
        store(&out[size + 8], CHUNK_VALUE_BYTES, 4);
        size += CHUNK_VALUE_BYTES + CHUNK_TAIL_BYTES;
    }
    const uLong crc = ::crc32(::crc32(0L, Z_NULL, 0), this->m_image, imageBytes);
    store(&out[size], static_cast<U32>(crc), 4);
    store(&out[size + 4], CHUNK_ID_CRC, 4);
    store(&out[size + 8], CHUNK_VALUE_BYTES, 4);
    size += CHUNK_VALUE_BYTES + CHUNK_TAIL_BYTES;
    FW_ASSERT(size == this->m_registers.chunkBytes(), static_cast<FwAssertArgType>(size));
    return size;
}

void CameraCore::startAcquisition(U64 nowNs) {
    // The values in the registers apply to the first image
    this->m_exposureLag.applied = this->m_registers.get(Addr::EXPOSURE_TIME);
    this->m_exposureLag.count = 0;
    this->m_gainLag.applied = this->m_registers.get(GAIN_ADDRESS);
    this->m_gainLag.count = 0;
    this->m_acquiring = true;
    this->m_registers.setAcquiring(true);
    // The first frame starts its exposure when the start completes
    const U64 exposureNs = static_cast<U64>(this->m_registers.get(Addr::EXPOSURE_TIME)) * 1000ull;
    this->m_nextFrameNs = (this->m_registers.get(Addr::TRIGGER_MODE) != 0) ? NO_DEADLINE : (nowNs + exposureNs);
    // AcquisitionMode: 0 Continuous, 1 SingleFrame, 2 MultiFrame (AcquisitionFrameCount frames)
    const U32 mode = this->m_registers.get(Addr::ACQUISITION_MODE);
    this->m_framesRemaining =
        (mode == ACQUISITION_MODE_SINGLE) ? 1 : ((mode == ACQUISITION_MODE_MULTI) ? this->m_registers.get(Addr::ACQUISITION_FRAME_COUNT) : UNLIMITED_FRAMES);
}

void CameraCore::stopAcquisition() {
    this->m_acquiring = false;
    this->m_registers.setAcquiring(false);
    this->m_nextFrameNs = NO_DEADLINE;
    this->m_queueCount = 0;
    this->m_registers.set(Addr::TRANSFER_QUEUE_CURRENT_BLOCK_COUNT, 0);
}

void CameraCore::streamReset(U64 nowNs) {
    (void)nowNs;
    this->stopAcquisition();
    this->m_lastStopNs = NO_DEADLINE;
    if (this->m_stage != STAGE_IDLE) {
        this->m_abandon = true;  // dropped at the next record boundary
    }
    this->m_sink->logLine("MSG stream RESET 0 0x0000 0 0x00000000 0 ACCEPTED 0x0000 0");
    this->m_verdicts[VERDICT_ACCEPTED]++;
}

void CameraCore::queueFrame(U64 nowNs) {
    char line[LOG_LINE_BYTES];
    const U64 blockId = this->m_blockId++;
    if (this->m_framesRemaining != UNLIMITED_FRAMES) {
        this->m_framesRemaining--;
        if (this->m_framesRemaining == 0) {
            // SingleFrame and MultiFrame end the acquisition by themselves; queued frames still leave
            this->m_acquiring = false;
            this->m_registers.setAcquiring(false);
            this->m_nextFrameNs = NO_DEADLINE;
        }
    }
    // The image starts: the exposure and gain applied to it, and its scene
    lagImageStart(this->m_exposureLag);
    lagImageStart(this->m_gainLag);
    if (!this->m_streamEnabled) {
        return;  // frames made with the stream disabled go nowhere
    }
    if (this->m_queueCount >= FRAME_QUEUE_DEPTH) {
        this->m_framesDropped++;
        this->m_registers.set(Addr::TRANSFER_QUEUE_OVERFLOW_COUNT, this->m_registers.get(Addr::TRANSFER_QUEUE_OVERFLOW_COUNT) + 1);
        (void)::snprintf(line, sizeof line, "FRAME %llu 0 0x0000 DROPPED", static_cast<unsigned long long>(blockId));
        this->m_sink->logLine(line);
        return;
    }
    QueuedFrame& slot = this->m_queue[(this->m_queueHead + this->m_queueCount) % FRAME_QUEUE_DEPTH];
    slot.blockId = blockId;
    slot.timestampNs = nowNs;
    slot.exposureUs = this->m_exposureLag.applied;
    slot.gainRaw = static_cast<I32>(this->m_gainLag.applied);
    (void)::memset(slot.sceneName, 0, sizeof slot.sceneName);
    this->m_sink->sceneName(slot.sceneName, sizeof slot.sceneName);
    slot.scene = parseScene(slot.sceneName, slot.flatUs);
    this->m_queueCount++;
    this->m_registers.set(Addr::TRANSFER_QUEUE_CURRENT_BLOCK_COUNT, this->m_queueCount);
}

void CameraCore::finishPending(U64 nowNs) {
    const U8 result[4] = {0, 0, 4, 0};
    this->m_pending = false;
    this->acknowledge(STATUS_SUCCESS, COMMAND_WRITEMEM + 1, this->m_pendingRequestId, result, sizeof result, sizeof result);
    if (this->m_pendingIsStart) {
        this->startAcquisition(nowNs);
    }
}

void CameraCore::service(U64 nowNs) {
    if (this->m_pending) {
        // A pending acknowledgement every 100 ms until the command is done
        for (U32 i = 0; (i < MAX_PENDING_NOTICES) && (this->m_pendingNextNoticeNs < this->m_pendingDoneNs) &&
                        (nowNs >= this->m_pendingNextNoticeNs);
             i++) {
            U8 notice[4] = {0, 0, 0, 0};
            store(&notice[2], PENDING_EXTENSION_MS, 2);
            this->acknowledge(STATUS_SUCCESS, ACK_PENDING, this->m_pendingRequestId, notice, sizeof notice, sizeof notice);
            this->m_pendingNextNoticeNs += PENDING_INTERVAL_NS;
        }
        if (nowNs >= this->m_pendingDoneNs) {
            this->finishPending(this->m_pendingDoneNs);
        }
    }
    if (this->m_acquiring && (this->m_nextFrameNs != NO_DEADLINE) && (nowNs >= this->m_nextFrameNs)) {
        const U64 periodNs = FW_MAX(this->m_registers.framePeriodNs(), static_cast<U64>(1));
        // Frames whose start passed by more than a period were missed by the simulator itself
        const U64 missed = (nowNs - this->m_nextFrameNs) / periodNs;
        if (missed > 0) {
            char line[LOG_LINE_BYTES];
            (void)::snprintf(line, sizeof line, "FRAME %llu 0 0x0000 LATE %llu", static_cast<unsigned long long>(this->m_blockId),
                             static_cast<unsigned long long>(missed));
            this->m_sink->logLine(line);
            this->m_framesLate += static_cast<U32>(missed);
            this->m_blockId += missed;
            this->m_nextFrameNs += missed * periodNs;
        }
        const U64 frameNs = this->m_nextFrameNs;
        this->m_nextFrameNs += periodNs;
        this->queueFrame(frameNs);
    }
}

U64 CameraCore::nextDeadlineNs() const {
    U64 deadline = NO_DEADLINE;
    if (this->m_pending) {
        deadline = FW_MIN(this->m_pendingDoneNs, this->m_pendingNextNoticeNs);
    }
    if (this->m_acquiring) {
        deadline = FW_MIN(deadline, this->m_nextFrameNs);
    }
    return deadline;
}

void CameraCore::abandonFrame() {
    char line[LOG_LINE_BYTES];
    (void)::snprintf(line, sizeof line, "FRAME %llu %u 0x0000 ABANDONED", static_cast<unsigned long long>(this->m_current.blockId),
                     this->m_payloadSent);
    this->m_sink->logLine(line);
    this->m_abandon = false;
    this->m_stage = STAGE_IDLE;
}

bool CameraCore::streamRecord(const U8*& bytes, U32& sizeBytes, U64 nowNs) {
    (void)nowNs;
    char line[LOG_LINE_BYTES];
    if (this->m_abandon) {
        this->abandonFrame();
    }
    if (this->m_stage == STAGE_IDLE) {
        if (this->m_queueCount == 0) {
            return false;
        }
        this->m_current = this->m_queue[this->m_queueHead];
        this->m_queueHead = (this->m_queueHead + 1) % FRAME_QUEUE_DEPTH;
        this->m_queueCount--;
        this->m_registers.set(Addr::TRANSFER_QUEUE_CURRENT_BLOCK_COUNT, this->m_queueCount);
        ImageParams params;
        params.slot = this->m_slot;
        params.blockId = this->m_current.blockId;
        params.timestampNs = this->m_current.timestampNs;
        params.pixelFormat = this->m_registers.get(Addr::PIXEL_FORMAT);
        params.width = this->m_registers.get(Addr::WIDTH);
        params.height = this->m_registers.get(Addr::HEIGHT);
        params.offsetX = this->m_registers.get(Addr::OFFSETX);
        params.offsetY = this->m_registers.get(Addr::OFFSETY);
        params.reverseX = this->m_registers.get(Addr::REVERSEX) != 0;
        params.reverseY = this->m_registers.get(Addr::REVERSEY) != 0;
        if ((this->m_current.scene != SCENE_DEFAULT) && ImageRenderer::sceneFormat(params.pixelFormat)) {
            SceneParams scene;
            scene.kind = this->m_current.scene;
            scene.flatUs = this->m_current.flatUs;
            scene.exposureUs = this->m_current.exposureUs;
            scene.gainRaw = this->m_current.gainRaw;
            scene.black = this->m_registers.blackSample();
            this->m_payloadBytes = this->m_renderer.renderScene(params, scene);
        } else {
            // Another format serves the default scene
            (void)::snprintf(this->m_current.sceneName, sizeof this->m_current.sceneName, "default");
            this->m_payloadBytes = this->m_renderer.render(params);
        }
        const U32 chunkBytes = this->buildChunks(this->m_payloadBytes);
        this->m_payloadBytes += chunkBytes;
        if (this->m_hashOn) {
            const int hashStarted = ::EVP_DigestInit_ex(static_cast<EVP_MD_CTX*>(this->m_hash), ::EVP_sha256(), nullptr);
            FW_ASSERT(hashStarted == 1);
        }
        const U64 limit = static_cast<U64>(FW_MIN(this->m_registers.get(SIRM_TRANSFER_SIZE), MAX_RECORD_BYTES)) *
                              this->m_registers.get(SIRM_TRANSFER_COUNT) +
                          FW_MIN(this->m_registers.get(SIRM_FINAL1_SIZE), MAX_RECORD_BYTES) +
                          FW_MIN(this->m_registers.get(SIRM_FINAL2_SIZE), MAX_RECORD_BYTES);
        this->m_payloadLimit = static_cast<U32>(FW_MIN(limit, static_cast<U64>(this->m_payloadBytes)));
        this->m_payloadSent = 0;
        this->m_transferIndex = 0;
        (void)::memset(this->m_leader, 0, sizeof this->m_leader);
        store(&this->m_leader[0], MAGIC_LEADER, 4);
        store(&this->m_leader[6], LEADER_BYTES, 2);
        store(&this->m_leader[8], this->m_current.blockId, 8);
        store(&this->m_leader[18], (chunkBytes > 0) ? PAYLOAD_TYPE_IMAGE_CHUNKS : PAYLOAD_TYPE_IMAGE, 2);
        store(&this->m_leader[20], this->m_current.timestampNs, 8);
        store(&this->m_leader[28], params.pixelFormat, 4);
        store(&this->m_leader[32], params.width, 4);
        store(&this->m_leader[36], params.height, 4);
        store(&this->m_leader[40], params.offsetX, 4);
        store(&this->m_leader[44], params.offsetY, 4);
        (void)::snprintf(line, sizeof line, "LEADER %llu %llu", static_cast<unsigned long long>(this->m_current.blockId),
                         static_cast<unsigned long long>(this->m_current.timestampNs));
        this->m_sink->logLine(line);
        this->m_stage = STAGE_LEADER;
    }
    this->recordInFlight(bytes, sizeBytes);
    // Kept for streamRecordSent(): the registers the size comes from may be written while the record is in flight
    this->m_recordBytes = sizeBytes;
    return true;
}

void CameraCore::recordInFlight(const U8*& bytes, U32& sizeBytes) const {
    if (this->m_stage == STAGE_LEADER) {
        bytes = this->m_leader;
        sizeBytes = LEADER_BYTES;
        return;
    }
    if (this->m_stage == STAGE_PAYLOAD) {
        // Transfers of the programmed size, then final transfer 1, then final transfer 2
        const U32 count = this->m_registers.get(SIRM_TRANSFER_COUNT);
        U32 size = 0;
        if (this->m_transferIndex < count) {
            size = this->m_registers.get(SIRM_TRANSFER_SIZE);
        } else if (this->m_transferIndex == count) {
            size = this->m_registers.get(SIRM_FINAL1_SIZE);
        } else {
            size = this->m_registers.get(SIRM_FINAL2_SIZE);
        }
        bytes = &this->m_image[this->m_payloadSent];
        sizeBytes = FW_MIN(FW_MIN(size, MAX_RECORD_BYTES), this->m_payloadLimit - this->m_payloadSent);
        return;
    }
    FW_ASSERT(this->m_stage == STAGE_TRAILER, static_cast<FwAssertArgType>(this->m_stage));
    bytes = this->m_trailer;
    sizeBytes = TRAILER_BYTES;
}

void CameraCore::streamRecordSent() {
    char line[LOG_LINE_BYTES];
    {
        // The bytes just sent: into the digest of the image and to the owner's copy
        const U8* bytes = nullptr;
        U32 sizeBytes = 0;
        // Not through streamRecord(): after a stream reset that would end this image and begin the next one
        FW_ASSERT(this->m_stage != STAGE_IDLE);
        this->recordInFlight(bytes, sizeBytes);
        sizeBytes = this->m_recordBytes;  // as it was handed out
        const StreamPart part =
            (this->m_stage == STAGE_LEADER) ? PART_LEADER : ((this->m_stage == STAGE_PAYLOAD) ? PART_PAYLOAD : PART_TRAILER);
        if (this->m_hashOn) {
            const int hashed = ::EVP_DigestUpdate(static_cast<EVP_MD_CTX*>(this->m_hash), bytes, sizeBytes);
            FW_ASSERT(hashed == 1);
        }
        this->m_sink->streamBytes(this->m_current.blockId, part, bytes, sizeBytes);
    }
    if (this->m_stage == STAGE_PAYLOAD) {
        FW_ASSERT(this->m_recordBytes <= this->m_payloadLimit - this->m_payloadSent, static_cast<FwAssertArgType>(this->m_recordBytes));
        this->m_payloadSent += this->m_recordBytes;
        this->m_transferIndex++;
    }
    if (this->m_abandon) {
        // A stream reset came while this record was being written: the record went out whole
        if (this->m_stage != STAGE_TRAILER) {
            this->abandonFrame();  // the image ends here
            return;
        }
        // The trailer: the client has the whole image, which is logged and counted as sent
        this->m_abandon = false;
    }
    if ((this->m_stage == STAGE_LEADER) || (this->m_stage == STAGE_PAYLOAD)) {
        // Skip transfers programmed with size zero: no zero-length transfer is sent
        const U32 count = this->m_registers.get(SIRM_TRANSFER_COUNT);
        while ((this->m_payloadSent < this->m_payloadLimit) && (this->m_transferIndex >= count) && (this->m_transferIndex < count + 2) &&
               (this->m_registers.get((this->m_transferIndex == count) ? SIRM_FINAL1_SIZE : SIRM_FINAL2_SIZE) == 0)) {
            this->m_transferIndex++;  // bounded: at most two passes
        }
        const bool more = (this->m_payloadSent < this->m_payloadLimit) && (this->m_transferIndex < count + 2) &&
                          ((this->m_transferIndex >= count) || (this->m_registers.get(SIRM_TRANSFER_SIZE) > 0));
        if (more) {
            this->m_stage = STAGE_PAYLOAD;
            return;
        }
        const U16 status = (this->m_payloadSent < this->m_payloadBytes) ? TRAILER_STATUS_TRUNCATED : 0;
        (void)::memset(this->m_trailer, 0, sizeof this->m_trailer);
        store(&this->m_trailer[0], MAGIC_TRAILER, 4);
        store(&this->m_trailer[6], TRAILER_BYTES, 2);
        store(&this->m_trailer[8], this->m_current.blockId, 8);
        store(&this->m_trailer[16], status, 2);
        store(&this->m_trailer[20], this->m_payloadSent, 8);
        store(&this->m_trailer[28], this->m_registers.get(Addr::HEIGHT), 4);
        this->m_stage = STAGE_TRAILER;
        return;
    }
    FW_ASSERT(this->m_stage == STAGE_TRAILER, static_cast<FwAssertArgType>(this->m_stage));
    this->m_framesSent++;
    (void)::snprintf(line, sizeof line, "FRAME %llu %u 0x%04X", static_cast<unsigned long long>(this->m_current.blockId), this->m_payloadSent,
                     static_cast<U32>(load(&this->m_trailer[16], 2)));
    this->m_sink->logLine(line);
    char hex[2 * SHA256_BYTES + 1] = "-";
    if (this->m_hashOn) {
        U8 digest[EVP_MAX_MD_SIZE];
        unsigned int digestBytes = 0;
        const int finished = ::EVP_DigestFinal_ex(static_cast<EVP_MD_CTX*>(this->m_hash), digest, &digestBytes);
        FW_ASSERT((finished == 1) && (digestBytes == SHA256_BYTES), static_cast<FwAssertArgType>(digestBytes));
        for (U32 i = 0; i < SHA256_BYTES; i++) {
            (void)::snprintf(&hex[2 * i], 3, "%02x", digest[i]);
        }
    }
    (void)::snprintf(line, sizeof line, "IMAGE %llu %s %u %d %s", static_cast<unsigned long long>(this->m_current.blockId), hex,
                     this->m_current.exposureUs, this->m_current.gainRaw, this->m_current.sceneName);
    this->m_sink->logLine(line);
    this->m_stage = STAGE_IDLE;
}

}  // namespace CamSim
}  // namespace Blackfly
