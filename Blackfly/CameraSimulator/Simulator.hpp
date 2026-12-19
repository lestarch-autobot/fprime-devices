// ======================================================================
// \title  Simulator.hpp
// \brief  The blackfly-camsim process: arguments, socket server, message log
// ======================================================================
#ifndef BLACKFLY_CAMSIM_SIMULATOR_HPP
#define BLACKFLY_CAMSIM_SIMULATOR_HPP

#include "Blackfly/CameraSimulator/CameraCore.hpp"

namespace Blackfly {
namespace CamSim {

//! Exit statuses of the process
enum ExitStatus : I32 { EXIT_OK = 0, EXIT_BAD_ARGUMENT = 1, EXIT_STARTUP = 2, EXIT_LOG = 3, EXIT_FAULT = 4 };

static const U32 RECORD_HEADER_BYTES = 8;
static const U16 RECORD_MAGIC = 0x4253;
static const U32 RECORD_MAX_BYTES = 1048576;
static const U32 ACK_QUEUE_DEPTH = 4;
static const U32 SEND_BUFFER_BYTES = 2097152;
static const U32 MAX_FILE_BYTES = 1048576;  //!< largest device description file served
static const U32 PATH_BYTES = 256;

enum RecordChannel : U8 { CHANNEL_CONTROL = 0, CHANNEL_EVENT = 1, CHANNEL_STREAM = 2 };
enum RecordKind : U8 { KIND_DATA = 0, KIND_RESET = 1, KIND_HELLO = 2 };

//! Startup arguments
struct Options {
    U32 slot;
    char socketPath[PATH_BYTES];
    const char* logPath;      //!< nullptr: standard output
    const char* zipPath;      //!< nullptr: no device description file
    const char* renderPath;   //!< nullptr: serve the socket
    ImageParams image;        //!< values of the --render image
    const char* scenePath;    //!< nullptr: no scene file, the default scene
    const char* frameLogPath; //!< nullptr: no frame log
    U32 frameLogCount;        //!< images the frame log keeps
    bool noImageHash;         //!< IMAGE log lines without the hash of the bytes sent
};

static const U32 FRAME_LOG_COUNT_MAX = 1024;  //!< most images a frame log keeps

//! Read the arguments. \return false, with the fault in `message`, for a bad argument
bool parseArguments(I32 argc, char* const argv[], Options& options, char* message, U32 messageBytes);

//! Write the image of `options.image` to `options.renderPath`. `image` holds MAX_IMAGE_BYTES.
ExitStatus renderToFile(const Options& options, U8* image);

class Simulator : public CoreSink {
  public:
    Simulator();
    ~Simulator();

    //! Take all memory, open the log and the socket. \return EXIT_OK when ready to run
    ExitStatus start(const Options& options);

    //! Serve until SIGTERM or a log fault. \return the exit status of the process
    ExitStatus run();

    void sendAck(const U8* bytes, U32 sizeBytes) override;
    void logLine(const char* text) override;
    void sceneName(char* name, U32 sizeBytes) override;
    void streamBytes(U64 blockId, StreamPart part, const U8* bytes, U32 sizeBytes) override;

  private:
    struct OutRecord {
        U8 bytes[RECORD_HEADER_BYTES + MAX_COMMAND_BYTES];
        U32 sizeBytes;
    };
    U64 nowNs() const;
    void acceptClient();
    void closeClient(const char* why);
    void readClient();
    void handleRecord();
    void pump();
    void queueControl(RecordKind kind, const U8* bytes, U32 sizeBytes);
    void logExit();

    CameraCore m_core;
    Options m_options;
    U8* m_image;
    U8* m_file;
    I32 m_logFd;
    I32 m_listenFd;
    I32 m_clientFd;
    I32 m_signalFd;
    bool m_logFailed;
    U32 m_recordsRejected;  //!< records refused at the socket: bad header or cut short
    bool m_closeRequested;
    bool m_moreOutput;  //!< the last output pass ended at its record limit with records left
    bool m_bound;
    U64 m_startNs;
    // Input: one record header and at most one command more than the longest valid one
    U8 m_in[RECORD_HEADER_BYTES + MAX_COMMAND_BYTES + 1];
    U32 m_inBytes;      //!< bytes of the current record held in m_in
    U32 m_inSkipped;    //!< payload bytes of the current record read and not kept
    // Output: acknowledgements wait here; one record is on its way at a time
    OutRecord m_acks[ACK_QUEUE_DEPTH];
    U32 m_ackHead;
    U32 m_ackCount;
    U8 m_streamHeader[RECORD_HEADER_BYTES];
    const U8* m_outHead;   //!< first part of the record being written
    U32 m_outHeadBytes;
    const U8* m_outBody;   //!< second part, or nullptr
    U32 m_outBodyBytes;
    U32 m_outDone;
    bool m_outIsStream;
    bool m_outActive;
    // Frame log: one copy of the bytes sent for the image on its way, and the block IDs of the files kept
    U8* m_frameCopy;
    U32 m_frameCopyBytes;
    U64 m_frameLogIds[FRAME_LOG_COUNT_MAX];
    U32 m_frameLogHead;
    U32 m_frameLogKept;
};

}  // namespace CamSim
}  // namespace Blackfly

#endif
