// ======================================================================
// \title  CoreHarness.hpp
// \brief  Test harness around CameraCore: a virtual clock and a recording sink
// ======================================================================
#ifndef BLACKFLY_CAMSIM_TEST_CORE_HARNESS_HPP
#define BLACKFLY_CAMSIM_TEST_CORE_HARNESS_HPP

#include <string>
#include <vector>

#include "Blackfly/CameraSimulator/CameraCore.hpp"

namespace Blackfly {
namespace CamSim {
namespace Test {

static const U64 NS_PER_MS = 1000000ull;
static const U32 PREFIX_CONTROL = 0x43563355u;  // "U3VC"
static const U32 PREFIX_LEADER = 0x4C563355u;   // "U3VL"
static const U32 PREFIX_TRAILER = 0x54563355u;  // "U3VT"

U64 loadLe(const U8* bytes, U32 count);
void storeLe(U8* bytes, U64 value, U32 count);

//! One acknowledgement as the core gave it to the sink
struct Ack {
    std::vector<U8> bytes;
    U64 timeNs;
    U32 prefix() const { return static_cast<U32>(loadLe(&bytes[0], 4)); }
    U16 status() const { return static_cast<U16>(loadLe(&bytes[4], 2)); }
    U16 command() const { return static_cast<U16>(loadLe(&bytes[6], 2)); }
    U16 length() const { return static_cast<U16>(loadLe(&bytes[8], 2)); }
    U16 requestId() const { return static_cast<U16>(loadLe(&bytes[10], 2)); }
    U32 value() const { return static_cast<U32>(loadLe(&bytes[12], 4)); }
};

//! One frame as it left the core
struct Frame {
    std::vector<U8> leader;
    std::vector<U8> payload;
    std::vector<U32> transfers;  //!< sizes of the payload records
    std::vector<U8> trailer;
    U64 blockId() const { return loadLe(&leader[8], 8); }
    U64 timestampNs() const { return loadLe(&leader[20], 8); }
    U16 trailerStatus() const { return static_cast<U16>(loadLe(&trailer[16], 2)); }
    U64 validPayload() const { return loadLe(&trailer[20], 8); }
};

class CoreHarness : public CoreSink {
  public:
    explicit CoreHarness(U32 slot = 1);

    void sendAck(const U8* bytes, U32 sizeBytes) override;
    void logLine(const char* text) override;
    void streamBytes(U64 blockId, StreamPart part, const U8* bytes, U32 sizeBytes) override;

    //! Build a command: prefix, flags, command ID, length, request ID, body
    static std::vector<U8> build(U16 command, U16 requestId, const std::vector<U8>& body, U16 flags = FLAG_REQUEST_ACK);
    static std::vector<U8> readBody(U64 address, U16 count);
    static std::vector<U8> writeBody(U64 address, const std::vector<U8>& data);

    //! Send raw bytes as one control transfer. \return acknowledgements it produced at once
    U32 send(const std::vector<U8>& bytes);
    //! READMEM; the acknowledgement is acks.back()
    Ack read(U64 address, U16 count = 4);
    U32 readValue(U64 address);
    //! WRITEMEM of a 4-byte value; waits for the final acknowledgement of a pending command
    Ack write(U64 address, U32 value);
    Ack writeBytes(U64 address, const std::vector<U8>& data);

    //! Move the clock, running timed work at its deadlines. Stream records are not taken.
    void advance(U64 durationNs);
    //! Move the clock and take every stream record that becomes ready
    void advanceDraining(U64 durationNs);
    //! Next stream record, if one is ready
    bool record(std::vector<U8>& bytes);
    //! Next whole frame, if a leader is ready
    bool frame(Frame& out);
    //! Take frames until none is ready
    U32 drain();

    //! Stream set-up for a payload: enable bit set
    void setUpStream(U32 transferSize = 1048576);
    void setSize(U32 pixelFormat, U32 width, U32 height);
    U32 logCount(const char* needle) const;

    CameraCore core;
    std::vector<Ack> acks;
    std::vector<std::string> log;
    std::vector<U8> sunk[3];    //!< bytes given to streamBytes(), by part, of every frame
    bool pumpOnAck;             //!< take stream records right after each acknowledgement, as the socket server does
    U32 leadersAfterAck;        //!< leaders taken that way
    std::vector<Frame> frames;  //!< frames taken by advanceDraining() and drain()
    U64 nowNs;
    U16 requestId;

  private:
    std::vector<U8> m_image;
};

}  // namespace Test
}  // namespace CamSim
}  // namespace Blackfly

#endif
