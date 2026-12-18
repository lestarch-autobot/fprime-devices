// ======================================================================
// \title  ProcessHarness.hpp
// \brief  Start the simulator program and talk to it over its socket
// ======================================================================
#ifndef BLACKFLY_CAMSIM_TEST_PROCESS_HARNESS_HPP
#define BLACKFLY_CAMSIM_TEST_PROCESS_HARNESS_HPP

#include <sys/types.h>
#include <string>
#include <vector>

#include "Blackfly/CameraSimulator/test/ut/CoreHarness.hpp"

namespace Blackfly {
namespace CamSim {
namespace Test {

static const I32 STILL_RUNNING = -1000;

//! One record read from the socket
struct Record {
    U8 channel;
    U8 kind;
    std::vector<U8> payload;
};

//! A directory for sockets, logs and files of one test; removed with its content at the end
class TempDir {
  public:
    TempDir();
    ~TempDir();
    std::string path(const char* name) const;

  private:
    std::string m_path;
};

//! One simulator process
class Sim {
  public:
    Sim();
    ~Sim();
    //! Start the program. `memoryLimitBytes` > 0 limits the address space of the process.
    void start(const std::vector<std::string>& arguments, U64 memoryLimitBytes = 0, I32 cpu = -1);
    //! Wait for the process to end. \return exit status, -signal, or STILL_RUNNING
    I32 wait(U32 timeoutMs);
    void signal(I32 number);
    pid_t pid() const { return this->m_pid; }

  private:
    pid_t m_pid;
};

//! A client on the socket
class Client {
  public:
    Client();
    ~Client();
    //! Connect, retrying while the simulator starts. \return true when connected
    bool connect(const std::string& path, U32 timeoutMs = 5000);
    void close();
    bool send(U8 channel, U8 kind, const std::vector<U8>& payload);
    bool sendRaw(const std::vector<U8>& bytes);
    //! Read one record. \return false on time-out, end of stream or a bad header
    bool read(Record& record, U32 timeoutMs = 2000);
    //! True when the simulator closed the connection within the time
    bool closedByPeer(U32 timeoutMs = 2000);
    //! Read records until a control record arrives; stream records met on the way are counted
    bool readControl(Record& record, U32 timeoutMs = 2000);
    //! READMEM and WRITEMEM of a 4-byte register, with the answer awaited (pending included)
    Ack readRegister(U64 address, U16 count = 4);
    Ack writeRegister(U64 address, U32 value);
    //! Size, format and stream registers for whole frames, stream enabled
    void setUp(U32 pixelFormat, U32 width, U32 height);
    //! Read one whole frame. \return false on time-out
    bool frame(Frame& out, U32 timeoutMs = 5000);
    I32 fd() const { return this->m_fd; }

    U32 streamRecordsSkipped;

  private:
    I32 m_fd;
    U16 m_requestId;
};

//! Lines of a log file that contain `needle`
U32 countLines(const std::string& path, const char* needle);
//! Wait until the log holds a line with `needle`
bool waitForLine(const std::string& path, const char* needle, U32 timeoutMs = 3000);
std::vector<U8> readFile(const std::string& path);
//! Value after `key ` in the last line of the log that holds `needle`
U64 logValue(const std::string& path, const char* needle, const char* key);
U64 monotonicUs();

}  // namespace Test
}  // namespace CamSim
}  // namespace Blackfly

#endif
