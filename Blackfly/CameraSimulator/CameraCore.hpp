// ======================================================================
// \title  CameraCore.hpp
// \brief  GenCP handler and acquisition engine of the simulated camera
//
// The core has no socket and no clock of its own: the caller passes the
// time and pulls stream records, so the unit tests drive it directly.
// ======================================================================
#ifndef BLACKFLY_CAMSIM_CAMERA_CORE_HPP
#define BLACKFLY_CAMSIM_CAMERA_CORE_HPP

#include "Blackfly/CameraSimulator/ImageRenderer.hpp"
#include "Blackfly/CameraSimulator/RegisterModel.hpp"

namespace Blackfly {
namespace CamSim {

static const U32 GENCP_HEADER_BYTES = 12;
static const U32 LEADER_BYTES = 52;
static const U32 TRAILER_BYTES = 32;
static const U32 FRAME_QUEUE_DEPTH = 9;             //!< frames that can wait, as on the camera
static const U16 COMMAND_READMEM = 0x0800;
static const U16 COMMAND_WRITEMEM = 0x0802;
static const U16 ACK_PENDING = 0x0805;
static const U16 FLAG_REQUEST_ACK = 0x4000;
static const U16 TRAILER_STATUS_TRUNCATED = 0xA101; //!< payload cut to the programmed transfers
static const U64 START_DELAY_NS = 180000000ull;     //!< AcquisitionStart: success acknowledgement after 180 ms
static const U64 RESTART_WINDOW_NS = 100000000ull;  //!< a start this soon after a stop takes longer
static const U64 RESTART_EXTRA_NS = 60000000ull;
static const U64 PENDING_INTERVAL_NS = 100000000ull;
static const U16 PENDING_EXTENSION_MS = 200;
static const U64 NO_DEADLINE = 0xFFFFFFFFFFFFFFFFull;
static const U16 PAYLOAD_TYPE_IMAGE_CHUNKS = 0x4001;  //!< leader payload type with chunk mode on
static const U32 CHUNK_ID_IMAGE = 0x00000001u;
static const U32 CHUNK_ID_EXPOSURE_TIME = 0x05040008u;
static const U32 CHUNK_ID_GAIN = 0x05200009u;
static const U32 CHUNK_ID_CRC = 0x07040002u;
static const U32 IMAGE_BUFFER_BYTES = ImageRenderer::MAX_IMAGE_BYTES + CHUNK_BYTES_MAX;  //!< image and chunk data
static const U32 SCENE_NAME_BYTES = 33;        //!< a scene name of at most 32 characters and its end
static const U32 SCENE_FLAT_MAX_US = 30000000;
static const U32 LAG_IMAGES = 2;               //!< a write applies from this image started after its acknowledgement
static const U32 LAG_QUEUE_DEPTH = 4;          //!< writes of one feature that can wait for their image
static const U32 SHA256_BYTES = 32;
enum StreamPart : U8 { PART_LEADER = 0, PART_PAYLOAD = 1, PART_TRAILER = 2 };

//! Log verdicts of Table 6
enum Verdict : U8 { VERDICT_ACCEPTED = 0, VERDICT_UNMODELLED = 1, VERDICT_REJECTED = 2, VERDICT_COUNT = 3 };

//! What the core tells its owner. The owner sends acknowledgements and writes the log.
class CoreSink {
  public:
    virtual ~CoreSink() {}
    //! One acknowledgement or pending acknowledgement to send on the control channel
    virtual void sendAck(const U8* bytes, U32 sizeBytes) = 0;
    //! One log line, without time and newline
    virtual void logLine(const char* text) = 0;
    //! Scene name in force when an image starts: the text of the scene file. Empty for none.
    virtual void sceneName(char* name, U32 sizeBytes) {
        if (sizeBytes > 0) {
            name[0] = '\0';
        }
    }
    //! Bytes of an image as they were sent: leader, payload records, trailer, in order
    virtual void streamBytes(U64 blockId, StreamPart part, const U8* bytes, U32 sizeBytes) {
        (void)blockId;
        (void)part;
        (void)bytes;
        (void)sizeBytes;
    }
};

class CameraCore {
  public:
    CameraCore();
    ~CameraCore();
    CameraCore(const CameraCore&) = delete;
    CameraCore& operator=(const CameraCore&) = delete;

    //! \param image buffer of IMAGE_BUFFER_BYTES, taken at startup by the owner
    void init(U32 slot, U8* image, CoreSink* sink);

    //! Whether the IMAGE log line holds the hash of the bytes sent (on after init); off, the line holds "-"
    void setImageHash(bool on) { this->m_hashOn = on; }

    //! Client connected or disconnected: registers return to power-up, acquisition ends
    void powerUp(U64 nowNs);

    //! One control transfer from the client
    void handleCommand(const U8* bytes, U32 sizeBytes, U64 nowNs);

    //! Stream RESET record: end the acquisition, drop waiting frames, abandon the frame being sent
    void streamReset(U64 nowNs);

    //! Run timed work that is due: pending acknowledgements and frame starts
    void service(U64 nowNs);

    //! Time of the next timed work, or NO_DEADLINE
    U64 nextDeadlineNs() const;

    //! Next stream record to send, if any. The bytes stay valid until streamRecordSent().
    bool streamRecord(const U8*& bytes, U32& sizeBytes, U64 nowNs);

    //! The record returned by streamRecord() has been written whole. A stream reset may lie in between: the image ends here,
    //! abandoned unless the record was its trailer.
    void streamRecordSent();

    RegisterModel& registers() { return this->m_registers; }
    U32 verdictCount(Verdict verdict) const { return this->m_verdicts[verdict]; }
    U32 framesSent() const { return this->m_framesSent; }
    U32 framesDropped() const { return this->m_framesDropped; }
    U32 framesLate() const { return this->m_framesLate; }
    bool acquiring() const { return this->m_acquiring; }

  private:
    enum SendStage : U8 { STAGE_IDLE, STAGE_LEADER, STAGE_PAYLOAD, STAGE_TRAILER };
    //! The record of the image being sent that is due or being written, sized by the registers as they are now.
    //! The stage is not STAGE_IDLE.
    void recordInFlight(const U8*& bytes, U32& sizeBytes) const;
    //! End the image being sent at a stream reset: log line, stage STAGE_IDLE
    void abandonFrame();
    struct QueuedFrame {
        U64 blockId;
        U64 timestampNs;
        U32 exposureUs;                 //!< exposure time applied to the image
        I32 gainRaw;                    //!< Gain register value applied to the image
        SceneKind scene;
        U32 flatUs;
        char sceneName[SCENE_NAME_BYTES];
    };
    //! A feature written while acquiring, waiting for its image
    struct LaggedWrite {
        U32 value;
        U32 imagesStarted;  //!< images started since the acknowledgement
    };
    struct Lag {
        LaggedWrite writes[LAG_QUEUE_DEPTH];
        U32 count;
        U32 applied;  //!< value applied to the image that starts now
    };
    void lagWrite(Lag& lag, U32 value);
    static void lagImageStart(Lag& lag);
    //! Scene of a name: default for a name that is none of Table 13
    static SceneKind parseScene(char* name, U32& flatUs);
    U32 buildChunks(U32 imageBytes);

    void acknowledge(U16 status, U16 ackCommand, U16 requestId, const U8* payload, U32 payloadBytes, U32 lengthField);
    void logMessage(U32 sizeBytes, U16 command, U16 requestId, U64 address, U32 count, Verdict verdict, U16 status, U32 ackBytes);
    void afterWrite(U64 address, U32 value, U64 nowNs);
    void startAcquisition(U64 nowNs);
    void stopAcquisition();
    void queueFrame(U64 nowNs);
    void finishPending(U64 nowNs);

    RegisterModel m_registers;
    ImageRenderer m_renderer;
    CoreSink* m_sink;
    U8* m_image;
    U32 m_slot;
    U8 m_command[MAX_COMMAND_BYTES];  //!< keeps earlier bytes, as the camera's command buffer does
    U8 m_ack[MAX_COMMAND_BYTES];
    U32 m_verdicts[VERDICT_COUNT];
    // Pending command (AcquisitionStart or TestPendingAck)
    bool m_pending;
    bool m_pendingIsStart;
    U16 m_pendingRequestId;
    U64 m_pendingDoneNs;
    U64 m_pendingNextNoticeNs;
    // Acquisition
    bool m_acquiring;
    bool m_streamEnabled;
    U64 m_nextFrameNs;
    U32 m_framesRemaining;  //!< frames left in a SingleFrame or MultiFrame acquisition
    U64 m_lastStopNs;       //!< time of the last AcquisitionStop that ended a running acquisition
    U64 m_blockId;
    QueuedFrame m_queue[FRAME_QUEUE_DEPTH];
    U32 m_queueHead;
    U32 m_queueCount;
    // Frame being sent
    SendStage m_stage;
    bool m_abandon;
    QueuedFrame m_current;
    U32 m_payloadBytes;
    U32 m_payloadSent;
    U32 m_payloadLimit;
    U32 m_transferIndex;
    U32 m_recordBytes;  //!< size of the record handed out by streamRecord()
    U8 m_leader[LEADER_BYTES];
    U8 m_trailer[TRAILER_BYTES];
    Lag m_exposureLag;
    Lag m_gainLag;
    void* m_hash;  //!< digest state of the bytes of the frame being sent
    bool m_hashOn; //!< the bytes sent are hashed
    U32 m_framesSent;
    U32 m_framesDropped;
    U32 m_framesLate;
};

}  // namespace CamSim
}  // namespace Blackfly

#endif
