// ======================================================================
// \title  SimTests.cpp
// \brief  Component tests CM-4 to CM-10: CameraManager against the camera simulator program
//
// One CameraManager per slot on its socket transport, each with its own blackfly-camsim process. The products go
// into buffers of a real Svc::BufferManager and to a real Svc::DpWriter, which writes them to files in a temporary
// directory; a compressed RAW product of each is made as JpegGenerator SDD Table 12 gives and written through
// Svc::DpCompressProc and Svc::DpZLibCompressor, wired as the DpCompression subtopology. The files are read back
// with the ground package ldc_ground (test/component/ground_check.py) and compared with the bytes the simulator
// logged as sent.
//
//   LDC_GROUND_PYTHON  Python that has ldc_ground installed (default python3). Without the package the tests fail.
//   CM_RATE_SECONDS    length of the rate test in seconds (default 60)
//   CM_KEEP            keep the temporary directories
// ======================================================================

#include <fcntl.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>

#include "Blackfly/CameraManager/test/ut/CameraManagerTester.hpp"
#include "Fw/Dp/DpContainer.hpp"
#include "Fw/Types/MallocAllocator.hpp"
#include "Svc/BufferManager/BufferManager.hpp"
#include "Svc/DpCompressProc/DpCompressProc.hpp"
#include "Svc/DpWriter/DpWriter.hpp"
#include "Svc/DpZLibCompressor/DpZLibCompressor.hpp"
#include "Svc/Subtopologies/DpCompression/DpCompressionConfig/FppConstantsAc.hpp"

#ifndef CAMMGR_CAMSIM_BINARY
#error "CAMMGR_CAMSIM_BINARY is not defined"
#endif
#ifndef CAMMGR_GROUND_CHECK
#error "CAMMGR_GROUND_CHECK is not defined"
#endif

namespace Blackfly {

namespace {

constexpr FwDpIdType CAMERA_BASE = 0x20000000;  // deployment: camera<slot> at this base + slot * 0x1000
constexpr FwDpIdType CAMERA_STEP = 0x1000;
constexpr FwDpIdType COMPRESSED_RAW_ID = 0x10022002;  // JpegGenerator SDD Table 12: CompressedRawContainer
constexpr FwDpIdType COMPRESS_BASE = 0x04100000;      // DpCompressionConfig.BASE_ID
constexpr U32 TICK_PERIOD_MS = 100;
constexpr U32 FULL_WIDTH = 5320;
constexpr U32 FULL_HEIGHT = 4600;
constexpr U32 FULL_IMAGE = 36708000;  // BayerRG12p
constexpr F64 GAIN_DB_PER_COUNT = 0.0003674682564086914;

using Clock = std::chrono::steady_clock;

U32 msSince(Clock::time_point begin) {
    return static_cast<U32>(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - begin).count());
}

std::string tempDirectory() {
    char pattern[] = "/tmp/cammgr-sim-XXXXXX";
    const char* const made = ::mkdtemp(pattern);
    FW_ASSERT(made != nullptr);
    return made;
}

void removeDirectory(const std::string& path) {
    if (std::getenv("CM_KEEP") == nullptr) {
        const std::string command = "rm -rf '" + path + "'";
        (void)::system(command.c_str());
    } else {
        (void)std::printf("KEPT %s\n", path.c_str());
    }
}

std::vector<U8> readFile(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    return std::vector<U8>((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

// ---------------------------------------------------------------------- the simulator program

//! One blackfly-camsim process
struct SimProcess {
    U32 slot;
    std::string dir;
    std::string socket;
    std::string log;
    std::string sceneFile;
    std::string frameDir;
    U32 frameLog;
    pid_t pid = -1;

    SimProcess(U32 slotNumber, U32 frameLogCount) : slot(slotNumber), dir(tempDirectory()), frameLog(frameLogCount) {
        this->socket = this->dir + "/sim.sock";
        this->log = this->dir + "/sim.log";
        this->sceneFile = this->dir + "/scene";
        this->frameDir = this->dir + "/frames";
        FW_ASSERT(::mkdir(this->frameDir.c_str(), 0755) == 0);
    }
    ~SimProcess() {
        this->stop();
        removeDirectory(this->dir);
    }
    //! LISTENING lines in the log: one for each start of the program
    U32 listeningLines() const {
        std::ifstream file(this->log);
        std::string line;
        U32 lines = 0;
        while (std::getline(file, line)) {
            lines += (line.find("LISTENING") != std::string::npos) ? 1 : 0;
        }
        return lines;
    }
    void start() {
        const U32 listeningBefore = this->listeningLines();
        FW_ASSERT(this->pid < 0);
        const std::string slotText = std::to_string(this->slot);
        const std::string countText = std::to_string(this->frameLog);
        std::vector<const char*> arguments = {CAMMGR_CAMSIM_BINARY,   "--slot", slotText.c_str(),  "--socket",
                                              this->socket.c_str(),   "--log",  this->log.c_str(), "--scene-file",
                                              this->sceneFile.c_str()};
        if (this->frameLog == 0) {
            // No image is compared: the hash of each would take most of the frame period (rate test)
            arguments.push_back("--no-image-hash");
        } else {
            arguments.push_back("--frame-log");
            arguments.push_back(this->frameDir.c_str());
            arguments.push_back(countText.c_str());
        }
        arguments.push_back(nullptr);
        this->pid = ::fork();
        FW_ASSERT(this->pid >= 0);
        if (this->pid == 0) {
            (void)::execv(CAMMGR_CAMSIM_BINARY, const_cast<char* const*>(arguments.data()));
            ::_exit(127);
        }
        // Listening when the program says so in its log: the socket file exists from bind() on, before listen(),
        // and a component that connects between the two is refused
        bool listening = false;
        for (U32 i = 0; (i < 20000) && (not listening); i++) {
            listening = this->listeningLines() > listeningBefore;
            if (not listening) {
                ::usleep(1000);
            }
        }
        FW_ASSERT(listening);
    }
    void stop() {
        if (this->pid > 0) {
            (void)::kill(this->pid, SIGTERM);
            int status = 0;
            bool ended = false;
            // A simulator that does not end on SIGTERM within 5 s is killed and fails the test
            for (U32 i = 0; (i < 5000) && (not ended); i++) {
                ended = ::waitpid(this->pid, &status, WNOHANG) == this->pid;
                if (not ended) {
                    ::usleep(1000);
                }
            }
            if (not ended) {
                (void)::kill(this->pid, SIGKILL);
                (void)::waitpid(this->pid, &status, 0);
            }
            EXPECT_TRUE(ended) << "simulator of slot " << this->slot << " did not end on SIGTERM";
            this->pid = -1;
        }
    }
    //! Put a scene name in the scene file, whole at once
    void scene(const std::string& name) const {
        const std::string temporary = this->sceneFile + ".new";
        {
            std::ofstream file(temporary);
            file << name << "\n";
        }
        FW_ASSERT(::rename(temporary.c_str(), this->sceneFile.c_str()) == 0);
    }
    //! Lines of the log that hold a word
    std::vector<std::string> lines(const char* word) const {
        std::vector<std::string> found;
        std::ifstream file(this->log);
        std::string line;
        while (std::getline(file, line)) {
            if (line.find(word) != std::string::npos) {
                found.push_back(line);
            }
        }
        return found;
    }
    std::string frameFile(U64 blockId) const { return this->frameDir + "/frame-" + std::to_string(blockId) + ".bin"; }
};

// ---------------------------------------------------------------------- the product store

std::mutex g_lock;
std::condition_variable g_wake;
bool g_returned = false;
bool g_written = false;
std::string g_fileName;
std::function<void(Fw::Buffer&)> g_release;

void writtenCallback(Fw::PassiveComponentBase*,
                     FwIndexType,
                     const Fw::StringBase& fileName,
                     FwDpPriorityType,
                     FwSizeType) {
    const std::lock_guard<std::mutex> guard(g_lock);
    g_fileName = fileName.toChar();
    g_written = true;
}

void deallocCallback(Fw::PassiveComponentBase*, FwIndexType, Fw::Buffer& buffer) {
    const std::lock_guard<std::mutex> guard(g_lock);
    if (g_release) {
        g_release(buffer);
    }
    g_returned = true;
    g_wake.notify_all();
}

Fw::ParamValid prmGetCallback(Fw::PassiveComponentBase*, FwIndexType, FwPrmIdType, Fw::ParamBuffer&) {
    return Fw::ParamValid::INVALID;
}

//! The inherited store: image buffers, product writer and data product compression
// Image buffers of the test's store. A product keeps its buffer until its file is written, on the store's own
// thread: on a loaded host the files fall behind the camera for a while, and the buffers cover that time as the
// image store of the deployment does. No pass rule depends on the counts: a drop for no buffer fails every test
constexpr U32 SMALL_IMAGE_BUFFERS = 32;  //!< images of at most 1920 x 1200
constexpr U32 FULL_IMAGE_BUFFERS = 6;    //!< images of 5320 x 4600, at 1 image/s

struct Store {
    Svc::DpWriter writer;
    Svc::DpCompressProc compressProc;
    Svc::DpZLibCompressor zlibCompressor;
    Svc::BufferManager compressBuffers;
    Svc::BufferManager imageBuffers;
    Fw::MallocAllocator allocator;
    Svc::InputDpWrittenPort writtenPort;
    Fw::InputBufferSendPort deallocPort;
    Fw::InputPrmGetPort prmGetPort;
    std::string dir;
    U32 imageBufferCount;
    U32 buffersOut = 0;         //!< image buffers given and not yet returned
    std::recursive_mutex lock;  //!< image buffers: the slots of SimTwelveSlots and the filer run on their own threads
    std::mutex writeLock;       //!< one product at a time through the product writer
    //! A product waiting for its file
    struct Pending {
        Fw::Buffer buffer;
        std::string target;
    };
    std::deque<Pending> pending;  //!< products handed over by the slots, oldest first
    std::mutex pendingLock;
    std::condition_variable pendingWake;
    bool filing = false;  //!< the filer has a product in work
    bool quit = false;
    std::atomic<U32> failedWrites{0};  //!< products whose file was not written
    std::thread filer;  //!< writes the waiting products: a slot hands its product over and goes on, as productSendOut
                        //!< of the deployment does, so the time a file takes is not time of the component's thread

    //! \param packetBytes size of an image buffer; \param count number of image buffers
    Store(FwSizeType packetBytes, U32 count)
        : writer("dpWriter"),
          compressProc("dpCompressProc"),
          zlibCompressor("dpZLibCompressor"),
          compressBuffers("dpZLibCompressorBufferManager"),
          imageBuffers("imageBufferManager"),
          dir(tempDirectory()),
          imageBufferCount(count) {
        this->writer.init(10, 0);
        this->compressProc.init(0);
        this->zlibCompressor.init(0);
        this->compressBuffers.init(0);
        this->imageBuffers.init(1);
        this->compressProc.setIdBase(COMPRESS_BASE);
        this->zlibCompressor.setIdBase(COMPRESS_BASE + 0x1000);
        this->compressBuffers.setIdBase(COMPRESS_BASE + 0x2000);
        // Buffers of the compressor as Svc/Subtopologies/DpCompression configures them
        Svc::BufferManager::BufferBins bins;
        (void)std::memset(&bins, 0, sizeof(bins));
        bins.bins[0].bufferSize = DpCompressionConfig::ZLibBuffMgr::compressionBufferStoreSize;
        bins.bins[0].numBuffers = DpCompressionConfig::ZLibBuffMgr::compressionBufferStoreCount;
        bins.bins[1].bufferSize = DpCompressionConfig::ZLibBuffMgr::allocBufferStoreSize;
        bins.bins[1].numBuffers = DpCompressionConfig::ZLibBuffMgr::allocBufferStoreCount;
        this->compressBuffers.setup(DpCompressionConfig::ZLibBuffMgr::dpZLibCompressorBufferManagerId, 0,
                                    this->allocator, bins);
        Svc::BufferManager::BufferBins imageBins;
        (void)std::memset(&imageBins, 0, sizeof(imageBins));
        imageBins.bins[0].bufferSize = packetBytes;
        imageBins.bins[0].numBuffers = count;
        this->imageBuffers.setup(400, 0, this->allocator, imageBins);
        // Connections of the DpCompression subtopology and its attach to the product writer
        this->compressProc.set_compressChunk_OutputPort(0, this->zlibCompressor.get_compressChunk_InputPort(0));
        this->zlibCompressor.set_bufferCompressionGet_OutputPort(
            0, this->compressBuffers.get_bufferGetCallee_InputPort(0));
        this->zlibCompressor.set_bufferCompressionReturn_OutputPort(
            0, this->compressBuffers.get_bufferSendIn_InputPort(0));
        this->zlibCompressor.set_bufferZLibGet_OutputPort(0, this->compressBuffers.get_bufferGetCallee_InputPort(0));
        this->zlibCompressor.set_bufferZLibReturn_OutputPort(0, this->compressBuffers.get_bufferSendIn_InputPort(0));
        this->writer.set_procBufferSendOut_OutputPort(0, this->compressProc.get_procRequest_InputPort(0));
        this->writtenPort.init();
        this->writtenPort.addCallComp(&this->writer, writtenCallback);
        this->deallocPort.init();
        this->deallocPort.addCallComp(&this->writer, deallocCallback);
        this->writer.set_dpWrittenOut_OutputPort(0, &this->writtenPort);
        this->writer.set_deallocBufferSendOut_OutputPort(0, &this->deallocPort);
        this->prmGetPort.init();
        this->prmGetPort.addCallComp(&this->writer, prmGetCallback);
        this->compressProc.set_prmGetOut_OutputPort(0, &this->prmGetPort);
        this->zlibCompressor.set_prmGetOut_OutputPort(0, &this->prmGetPort);
        this->compressProc.loadParameters();
        this->zlibCompressor.loadParameters();
        this->writer.configure(Fw::String((this->dir + "/").c_str()));
        this->writer.start();
        this->filer = std::thread([this]() { this->fileAll(); });
    }

    ~Store() {
        {
            const std::lock_guard<std::mutex> guard(this->pendingLock);
            this->quit = true;
        }
        this->pendingWake.notify_all();
        this->filer.join();
        this->writer.exit();
        (void)this->writer.join();
        this->writer.deinit();
        this->compressBuffers.cleanup();
        this->imageBuffers.cleanup();
        removeDirectory(this->dir);
    }

    //! A buffer of the image store; not valid when none is free
    Fw::Buffer get(FwSizeType size) {
        const std::lock_guard<std::recursive_mutex> guard(this->lock);
        if (this->buffersOut >= this->imageBufferCount) {
            return Fw::Buffer();
        }
        Fw::Buffer buffer = this->imageBuffers.get_bufferGetCallee_InputPort(0)->invoke(size);
        this->buffersOut += buffer.isValid() ? 1 : 0;
        return buffer;
    }

    void giveBack(Fw::Buffer& buffer) {
        const std::lock_guard<std::recursive_mutex> guard(this->lock);
        FW_ASSERT(this->buffersOut > 0);
        this->buffersOut--;
        this->imageBuffers.get_bufferSendIn_InputPort(0)->invoke(buffer);
    }

    //! Send a product to the product writer, wait for its file and name it `target`. \return whether written
    bool write(Fw::Buffer buffer, const std::string& target, bool fromImageStore) {
        const std::lock_guard<std::mutex> guard(this->writeLock);
        {
            const std::lock_guard<std::mutex> guard(g_lock);
            g_returned = false;
            g_written = false;
            g_release = nullptr;
        }
        this->writer.get_bufferSendIn_InputPort(0)->invoke(buffer);
        {
            std::unique_lock<std::mutex> guard(g_lock);
            g_wake.wait(guard, [] { return g_returned; });
        }
        if (fromImageStore) {
            this->giveBack(buffer);
        }
        return g_written && (std::rename(g_fileName.c_str(), target.c_str()) == 0);
    }

    //! Hand a product of the image store over for its file `target`; the buffer goes back when the file is written
    void file(const Fw::Buffer& buffer, const std::string& target) {
        {
            const std::lock_guard<std::mutex> guard(this->pendingLock);
            this->pending.push_back({buffer, target});
        }
        this->pendingWake.notify_all();
    }

    //! The filer: every product handed over is written, also those waiting at the end
    void fileAll() {
        std::unique_lock<std::mutex> guard(this->pendingLock);
        while (not(this->quit && this->pending.empty())) {
            if (this->pending.empty()) {
                this->pendingWake.wait(guard);
            } else {
                const Pending one = this->pending.front();
                this->pending.pop_front();
                this->filing = true;
                guard.unlock();
                if (not this->write(one.buffer, one.target, true)) {
                    this->failedWrites++;
                }
                guard.lock();
                this->filing = false;
                this->pendingWake.notify_all();
            }
        }
    }

    //! Wait until every product handed over has its file. \return whether that was within limitMs
    bool filed(U32 limitMs = 120000) {
        std::unique_lock<std::mutex> guard(this->pendingLock);
        return this->pendingWake.wait_for(guard, std::chrono::milliseconds(limitMs),
                                          [this] { return this->pending.empty() && (not this->filing); });
    }

    //! The compressed RAW product of a RAW product file: its own container, marked for compression, the records
    //! of the RAW product as its data (JpegGenerator SDD Table 12), through the compression of the writer
    bool writeCompressed(const std::string& rawFile, const std::string& target, const Fw::Time& time) {
        const std::vector<U8> raw = readFile(rawFile);
        if (raw.size() <= Fw::DpContainer::MIN_PACKET_SIZE) {
            return false;
        }
        const FwSizeType dataSize = raw.size() - Fw::DpContainer::MIN_PACKET_SIZE;
        std::vector<U8> memory(raw.size());
        Fw::Buffer buffer(memory.data(), memory.size());
        Fw::DpContainer container(COMPRESSED_RAW_ID, buffer);
        container.setPriority(10);
        container.setProcTypes(Fw::DpCfg::ProcType::PROC_TYPE_ZLIB_DEFLATE);
        (void)std::memcpy(&memory[Fw::DpContainer::DATA_OFFSET], &raw[Fw::DpContainer::DATA_OFFSET], dataSize);
        container.setDataSize(dataSize);
        container.setTimeTag(time);
        container.serializeHeader();
        return this->write(buffer, target, false);
    }
};

//! Run the ground check on a manifest. \return its exit status; its last line in `summary`
int groundCheck(const std::string& manifest, std::string& summary) {
    const char* const chosen = std::getenv("LDC_GROUND_PYTHON");
    const std::string python = (chosen == nullptr) ? "python3" : chosen;
    const std::string output = manifest + ".out";
    const std::string command = "'" + python + "' '" CAMMGR_GROUND_CHECK "' '" + manifest + "' > '" + output + "' 2>&1";
    const int status = ::system(command.c_str());
    std::ifstream file(output);
    std::string line;
    std::string all;
    while (std::getline(file, line)) {
        if (line.find("GROUND_CHECK products") == 0) {
            summary = line;
        }
        all += line + "\n";
    }
    if (status != 0) {
        (void)std::printf("%s", all.c_str());
    }
    return status;
}

//! Block IDs are continuous from the first
bool continuous(const std::vector<U64>& ids) {
    bool good = true;
    for (size_t i = 1; i < ids.size(); i++) {
        good = good && (ids[i] == (ids[i - 1] + 1));
    }
    return good;
}

}  // namespace

// ---------------------------------------------------------------------- one slot on its simulator

//! One stored product of a rig
struct StoredProduct {
    ImageInfo info;
    std::string rawFile;
    std::string compressedFile;
    std::string scene;  //!< scene the test expects in the simulator's log line; empty: not judged
};

//! A CameraManager on the socket of its own simulator, with the store
struct SimRig {
    CameraManagerTester tester;
    SimProcess sim;
    Store& store;
    U8 slot;
    bool writeFiles = true;  //!< write each product to a file
    std::string scene;       //!< scene in force, for the manifest
    std::vector<StoredProduct> products;
    std::vector<U64> blockIds;  //!< of every product, in order
    U32 wrongProducts = 0;      //!< products whose container or record was not as the SDD gives
    Clock::time_point lastTick;
    Clock::time_point begin;
    Fw::Time now;
    // For a rig serviced by its own thread (SimTwelveSlots): requests in, state and count out
    std::atomic<U32> wantStart{0};  //!< sequence to start, 0 for none
    std::atomic<bool> wantStop{false};
    std::atomic<bool> quit{false};
    std::atomic<U32> seenStored{0};
    std::atomic<U32> seenState{SlotState::IDLE};

    //! Body of the thread of a rig
    void serve() {
        while (not this->quit.load()) {
            const U32 sequence = this->wantStart.exchange(0);
            if (sequence != 0) {
                this->start(sequence);
            }
            if (this->wantStop.exchange(false)) {
                this->stop();
            }
            this->service();
            this->seenStored.store(this->stored());
            this->seenState.store(this->state());
            std::this_thread::sleep_for(std::chrono::microseconds(500));
        }
    }

    SimRig(U8 slotNumber, Store& imageStore, U32 frameLog, bool startSim = true)
        : tester(false), sim(slotNumber, frameLog), store(imageStore), slot(slotNumber) {
        const FwDpIdType base = CAMERA_BASE + static_cast<FwDpIdType>(slotNumber) * CAMERA_STEP;
        this->tester.component.setIdBase(base);
        this->tester.setIdBase(base);
        this->tester.bufferSource = [this](FwSizeType size) { return this->store.get(size); };
        this->tester.bufferSink = [this](Fw::Buffer& buffer) { this->store.giveBack(buffer); };
        this->tester.productSink = [this](const Fw::Buffer& buffer) { this->product(buffer); };
        this->begin = Clock::now();
        this->lastTick = this->begin;
        if (startSim) {
            this->sim.start();
        }
    }

    //! Geometry and the camera parameters every test of this file sets
    void parameters(PixelFormat::T format, U32 width, U32 height, F64 rateHz, F64 exposureUs = 1000.0) {
        CameraManagerTester& t = this->tester;
        t.paramSet_PIXEL_FORMAT(format, Fw::ParamValid::VALID);
        t.paramSet_ADC_BIT_DEPTH((format == PixelFormat::BayerRG8) ? AdcBitDepth::Bit8 : AdcBitDepth::Bit12,
                                 Fw::ParamValid::VALID);
        t.paramSet_WIDTH(width, Fw::ParamValid::VALID);
        t.paramSet_HEIGHT(height, Fw::ParamValid::VALID);
        t.paramSet_FRAME_RATE_ENABLE(true, Fw::ParamValid::VALID);
        t.paramSet_FRAME_RATE(rateHz, Fw::ParamValid::VALID);
        t.paramSet_EXPOSURE_TIME(exposureUs, Fw::ParamValid::VALID);
        t.paramSet_GAIN(0.0, Fw::ParamValid::VALID);
    }

    void configure(U32 maxPayloadBytes) {
        this->tester.component.loadParameters();
        this->tester.component.configure(this->slot, Backend::SOCKET, this->sim.socket.c_str(), this->sim.dir.c_str(),
                                         TICK_PERIOD_MS, maxPayloadBytes);
    }

    //! Dispatch what is queued and tick when a tick period has passed
    void service() {
        const U32 sinceMs = msSince(this->begin);
        this->now = Fw::Time(TimeBase::TB_WORKSTATION_TIME, 0, 2000 + (sinceMs / 1000), (sinceMs % 1000) * 1000);
        this->tester.setTestTime(this->now);
        if ((Clock::now() - this->lastTick) >= std::chrono::milliseconds(TICK_PERIOD_MS)) {
            this->lastTick += std::chrono::milliseconds(TICK_PERIOD_MS);
            this->tester.invoke_to_schedIn(0, 0);
        }
        // A few messages at a time, so that a slot that starts does not hold up the others of the test
        this->tester.dispatchSome(4);
        // Long runs: the telemetry is not judged here and its histories are bounded
        this->tester.clearTlm();
    }

    //! Service until done or limitMs
    bool run(const std::function<bool()>& done, U32 limitMs) {
        const Clock::time_point start = Clock::now();
        bool finished = done();
        while ((not finished) && (msSince(start) <= limitMs)) {
            this->service();
            finished = done();
            if (not finished) {
                std::this_thread::sleep_for(std::chrono::microseconds(500));
            }
        }
        return finished;
    }

    void start(U32 sequence) { this->tester.invoke_to_captureIn(0, true, sequence); }
    //! The start begun from IDLE has ended
    bool started() const { return (this->state() == SlotState::CAPTURING) || (this->state() == SlotState::FAULTED); }
    void stop() { this->tester.invoke_to_captureIn(0, false, 0); }
    SlotState::T state() const { return this->tester.state(); }
    U32 stored() const { return static_cast<U32>(this->blockIds.size()); }

    //! A product from the component: checked as a container and written through the product writer
    void product(const Fw::Buffer& buffer) {
        Fw::DpContainer container;
        container.setBuffer(buffer);
        const bool header = container.deserializeHeader() == Fw::FW_SERIALIZE_OK;
        const ImageInfo info = this->tester.infoOf(buffer);
        const FwDpIdType base = CAMERA_BASE + static_cast<FwDpIdType>(this->slot) * CAMERA_STEP;
        if (not(header && (container.getId() == base) && (info.get_slot() == this->slot))) {
            this->wrongProducts++;
        }
        this->blockIds.push_back(info.get_blockId());
        if (not this->writeFiles) {
            Fw::Buffer back = buffer;
            this->store.giveBack(back);
            return;
        }
        StoredProduct one;
        one.info = info;
        one.scene = this->scene;
        one.rawFile = this->store.dir + "/raw_" + std::to_string(this->slot) + "_" +
                      std::to_string(info.get_sequence()) + "_" + std::to_string(info.get_imageIndex()) + ".fdp";
        this->store.file(buffer, one.rawFile);
        this->products.push_back(one);
    }

    //! Make the compressed RAW product of every stored product
    void compressAll() {
        ASSERT_TRUE(this->store.filed());
        for (StoredProduct& one : this->products) {
            one.compressedFile = this->store.dir + "/rawz_" + std::to_string(this->slot) + "_" +
                                 std::to_string(one.info.get_sequence()) + "_" +
                                 std::to_string(one.info.get_imageIndex()) + ".fdp";
            ASSERT_TRUE(this->store.writeCompressed(one.rawFile, one.compressedFile, this->now)) << one.rawFile;
        }
    }

    //! No fault, drop or discard, block IDs continuous
    static void expectNoFault(SimRig& rig) {
        CameraManagerTester& t = rig.tester;
        // Every product has its file before any is read
        EXPECT_TRUE(rig.store.filed());
        EXPECT_EQ(rig.store.failedWrites.load(), 0u);
        EXPECT_EQ(rig.wrongProducts, 0u);
        EXPECT_EQ(t.droppedCount(), 0u);
        EXPECT_EQ(t.discardedCount(), 0u);
        EXPECT_EQ(t.eventHistory_StreamFailed->size(), 0u);
        EXPECT_EQ(t.eventHistory_ImageTimeout->size(), 0u);
        EXPECT_EQ(t.eventHistory_ImageDiscarded->size(), 0u);
        EXPECT_EQ(t.eventHistory_CaptureStopFailed->size(), 0u);
        EXPECT_EQ(t.eventHistory_CameraOpenFailed->size(), 0u);
        EXPECT_EQ(t.eventHistory_ControlFailed->size(), 0u);
        EXPECT_TRUE(continuous(rig.blockIds));
    }

    //! Manifest entries of the products of this rig. Every product has its frame file: the frame log count of each
    //! test covers its run, so a product with no file is a failure, not a product left out
    U32 manifest(std::ostream& out, bool& first) const {
        U32 written = 0;
        for (const StoredProduct& one : this->products) {
            const std::string frame = this->sim.frameFile(one.info.get_blockId());
            struct stat status;
            if (::stat(frame.c_str(), &status) != 0) {
                ADD_FAILURE() << "no frame file " << frame << " for the product " << one.rawFile;
                continue;
            }
            out << (first ? "" : ",\n") << "  {\"raw\": \"" << one.rawFile << "\", \"rawz\": \"" << one.compressedFile
                << "\", \"frame\": \"" << frame << "\", \"log\": \"" << this->sim.log
                << "\", \"slot\": " << static_cast<U32>(this->slot) << ", \"sequence\": " << one.info.get_sequence()
                << ", \"index\": " << one.info.get_imageIndex();
            if (not one.scene.empty()) {
                out << ", \"scene\": \"" << one.scene << "\"";
            }
            out << "}";
            first = false;
            written++;
        }
        return written;
    }
};

namespace {

//! Write the manifest of the rigs and run the ground check. \return entries judged; fails the test on a mismatch
//! \param sceneValues products whose sample values the check must have worked out itself from the scene; -1: any
U32 judgeOnGround(const std::vector<SimRig*>& rigs,
                  const std::string& directory,
                  const char* name,
                  I32 sceneValues = -1,
                  U32 sceneValuesAtLeast = 0) {
    const std::string path = directory + "/manifest_" + name + ".json";
    U32 entries = 0;
    {
        std::ofstream out(path);
        out << "{\"products\": [\n";
        bool first = true;
        for (const SimRig* rig : rigs) {
            entries += rig->manifest(out, first);
        }
        out << "\n]}\n";
    }
    std::string summary;
    const int status = groundCheck(path, summary);
    EXPECT_EQ(status, 0) << "ground check of " << path;
    (void)std::printf("MEASURE %s %s\n", name, summary.c_str());
    // Every product stored was judged, each in both forms
    U32 stored = 0;
    for (const SimRig* rig : rigs) {
        stored += static_cast<U32>(rig->products.size());
    }
    EXPECT_EQ(entries, stored);
    const std::string expected = "GROUND_CHECK products " + std::to_string(stored) + " failed 0 compressed_forms " +
                                 std::to_string(stored) + " ";
    EXPECT_EQ(summary.find(expected), 0u) << summary;
    if (sceneValues >= 0) {
        const std::string scenes = " scene_values " + std::to_string(sceneValues) + " ";
        EXPECT_NE(summary.find(scenes), std::string::npos) << summary;
    }
    if (sceneValuesAtLeast > 0) {
        // Which scene an image under way at a change of scene has depends on the moment: a least count
        const std::string key = " scene_values ";
        const size_t at = summary.find(key);
        EXPECT_NE(at, std::string::npos) << summary;
        const unsigned long found =
            (at == std::string::npos) ? 0 : std::strtoul(summary.c_str() + at + key.size(), nullptr, 10);
        EXPECT_GE(found, sceneValuesAtLeast) << summary;
    }
    return entries;
}

}  // namespace

// ----------------------------------------------------------------------
// CM-4: RAW products of each format and scene, plain and compressed, read on the ground
// ----------------------------------------------------------------------

void CameraManagerTester::SimRawGround() {
    struct Case {
        PixelFormat::T format;
        U32 width;
        U32 height;
        const char* scene;
        bool shortens;  //!< the compression shortens the product
        bool judged;    //!< whether `shortens` is a pass rule (noise is whatever zlib makes of it)
    };
    const Case cases[] = {
        {PixelFormat::BayerRG12p, 1920, 1200, "default", true, true},
        {PixelFormat::BayerRG12p, 1920, 1200, "ramp", true, true},
        {PixelFormat::BayerRG12p, 1920, 1200, "noise", false, false},
        {PixelFormat::BayerRG12p, 640, 480, "flat_1000", true, true},
        {PixelFormat::BayerRG8, 1920, 1200, "default", true, true},
        {PixelFormat::BayerRG12p, 64, 48, "noise", false, false},
        {PixelFormat::BayerRG16, 640, 480, "ramp", true, true},
    };
    const U32 images = 6;
    U32 sequence = 10;
    U32 judged = 0;
    for (const Case& c : cases) {
        SCOPED_TRACE(testing::Message() << c.scene << " " << c.width << "x" << c.height << " format " << c.format);
        const U32 imageSize = imageBytes(c.width, c.height,
                                         (c.format == PixelFormat::BayerRG8)
                                             ? BAYER_RG8
                                             : ((c.format == PixelFormat::BayerRG16) ? BAYER_RG16 : BAYER_RG12P));
        Store store(
            Fw::DpContainer::getPacketSizeForDataSize(CameraManager::SIZE_OF_Info_RECORD + 2 * sizeof(FwDpIdType) +
                                                      sizeof(FwSizeStoreType) + imageSize),
            SMALL_IMAGE_BUFFERS);
        SimRig rig(static_cast<U8>(sequence % 12), store, 64);
        rig.sim.scene(c.scene);
        rig.scene = (c.format == PixelFormat::BayerRG8) ? "default" : c.scene;
        rig.parameters(c.format, c.width, c.height, 10.0, 2000.0);
        rig.configure(imageSize);
        rig.start(sequence);
        ASSERT_TRUE(rig.run([&rig]() { return rig.started(); }, 12000));
        ASSERT_EQ(rig.state(), SlotState::CAPTURING);
        ASSERT_TRUE(rig.run([&rig, images]() { return rig.stored() >= images; }, 20000)) << rig.stored();
        rig.stop();
        ASSERT_TRUE(rig.run([&rig]() { return rig.state() == SlotState::IDLE; }, 3000));
        SimRig::expectNoFault(rig);
        EXPECT_EQ(store.buffersOut, 0u);
        for (size_t i = 0; i < rig.products.size(); i++) {
            const ImageInfo& info = rig.products[i].info;
            EXPECT_EQ(info.get_sequence(), sequence);
            EXPECT_EQ(info.get_imageIndex(), i);
            EXPECT_EQ(info.get_pixelFormat(), c.format);
            EXPECT_EQ(info.get_aeAction(), AeAction::OFF);
            EXPECT_EQ(info.get_measuredValue(), 0u);
            EXPECT_DOUBLE_EQ(info.get_exposureTime(), 2000.0);
        }
        rig.compressAll();
        if (::testing::Test::HasFatalFailure()) {
            return;
        }
        // The ground check works out the samples of the ramp and the flat scene itself
        const std::string sceneName(c.scene);
        const bool worked = (sceneName == "ramp") || (sceneName.rfind("flat_", 0) == 0);
        judged += judgeOnGround({&rig}, store.dir, "raw", worked ? static_cast<I32>(images) : 0);
        if (c.judged) {
            // The compressed form holds compression records and is shorter than the plain form
            for (const StoredProduct& one : rig.products) {
                EXPECT_LT(readFile(one.compressedFile).size(), readFile(one.rawFile).size()) << one.compressedFile;
            }
        }
        sequence++;
    }
    EXPECT_EQ(judged, FW_NUM_ARRAY_ELEMENTS(cases) * images);
}

// ----------------------------------------------------------------------
// CM-5: full-size BayerRG12p products, plain and compressed, read on the ground
// ----------------------------------------------------------------------

void CameraManagerTester::SimFullSizeGround() {
    Store store(Fw::DpContainer::getPacketSizeForDataSize(CameraManager::SIZE_OF_Info_RECORD + 2 * sizeof(FwDpIdType) +
                                                          sizeof(FwSizeStoreType) + FULL_IMAGE),
                FULL_IMAGE_BUFFERS);
    SimRig rig(0, store, 8);
    rig.parameters(PixelFormat::BayerRG12p, FULL_WIDTH, FULL_HEIGHT, 1.0, 5000.0);
    rig.configure(FULL_IMAGE);
    const char* const scenes[] = {"default", "ramp", "noise"};
    U32 wanted = 0;
    rig.start(77);
    ASSERT_TRUE(rig.run([&rig]() { return rig.started(); }, 12000));
    ASSERT_EQ(rig.state(), SlotState::CAPTURING);
    for (const char* scene : scenes) {
        rig.sim.scene(scene);
        // The scene is read when an image starts: images already under way keep the earlier one, so the scene of
        // these products is judged by the pixels and the log line, not named in the manifest
        rig.scene = "";
        wanted += 2;
        ASSERT_TRUE(rig.run([&rig, wanted]() { return rig.stored() >= wanted; }, 60000)) << rig.stored();
    }
    rig.stop();
    ASSERT_TRUE(rig.run([&rig]() { return rig.state() == SlotState::IDLE; }, 5000));
    SimRig::expectNoFault(rig);
    for (const StoredProduct& one : rig.products) {
        EXPECT_EQ(one.info.get_width(), FULL_WIDTH);
        EXPECT_EQ(one.info.get_height(), FULL_HEIGHT);
        EXPECT_EQ(readFile(one.rawFile).size(),
                  Fw::DpContainer::getPacketSizeForDataSize(CameraManager::SIZE_OF_Info_RECORD + sizeof(FwDpIdType) +
                                                            sizeof(FwSizeStoreType) + FULL_IMAGE));
    }
    EXPECT_EQ(rig.sim.lines(" ramp").empty(), false);
    EXPECT_EQ(rig.sim.lines(" noise").empty(), false);
    rig.compressAll();
    if (::testing::Test::HasFatalFailure()) {
        return;
    }
    EXPECT_EQ(judgeOnGround({&rig}, store.dir, "full_size", -1, 1), 6u);
}

// ----------------------------------------------------------------------
// CM-6: software auto-exposure converges on the simulator's flat scene
// ----------------------------------------------------------------------

void CameraManagerTester::SimAutoExposure() {
    const U32 width = 256;
    const U32 height = 64;
    const U32 imageSize = imageBytes(width, height);
    const F64 sceneUs = 4000.0;  // exposure at which the flat scene is at the target
    const F64 starts[] = {sceneUs * 8.0, sceneUs / 8.0};
    U32 sequence = 30;
    for (const F64 startUs : starts) {
        SCOPED_TRACE(startUs);
        Store store(
            Fw::DpContainer::getPacketSizeForDataSize(CameraManager::SIZE_OF_Info_RECORD + 2 * sizeof(FwDpIdType) +
                                                      sizeof(FwSizeStoreType) + imageSize),
            SMALL_IMAGE_BUFFERS);
        SimRig rig(2, store, 64);
        rig.sim.scene("flat_4000");
        rig.scene = "flat_4000";
        rig.parameters(PixelFormat::BayerRG12p, width, height, 20.0, startUs);
        rig.tester.paramSet_SOFTWARE_AE(Fw::On::ON, Fw::ParamValid::VALID);
        rig.configure(imageSize);
        rig.start(sequence);
        ASSERT_TRUE(rig.run([&rig]() { return rig.started(); }, 12000));
        ASSERT_EQ(rig.state(), SlotState::CAPTURING);
        const U32 images = 40;
        ASSERT_TRUE(rig.run([&rig, images]() { return rig.stored() >= images; }, 30000)) << rig.stored();
        rig.stop();
        ASSERT_TRUE(rig.run([&rig]() { return rig.state() == SlotState::IDLE; }, 3000));
        SimRig::expectNoFault(rig);
        // Target 3693.5 and band 0.05 (defaults): the measured value is within the band from the tenth image on,
        // and the exposure time of the images is that of the scene within the band
        const F64 target = 3693.5;
        const F64 black = 20.0;
        const F64 low = black + (target - black) * 0.95;
        const F64 high = black + (target - black) * 1.05;
        U32 written = 0;
        for (size_t i = 0; i < rig.products.size(); i++) {
            const ImageInfo& info = rig.products[i].info;
            if (i == 0) {
                EXPECT_DOUBLE_EQ(info.get_exposureTime(), startUs);
            }
            if (i >= 9) {
                EXPECT_GE(info.get_measuredValue(), low) << "image " << i;
                EXPECT_LE(info.get_measuredValue(), high) << "image " << i;
                EXPECT_NEAR(info.get_exposureTime(), sceneUs, sceneUs * 0.06) << "image " << i;
            }
            EXPECT_NE(info.get_aeAction(), AeAction::OFF) << "image " << i;
            written +=
                ((info.get_aeAction() == AeAction::ADJUST) || (info.get_aeAction() == AeAction::DESATURATE)) ? 1 : 0;
            EXPECT_FLOAT_EQ(info.get_aeBlack(), 20.0f);
        }
        EXPECT_GE(written, 1u);
        EXPECT_EQ(rig.tester.droppedCount(), 0u);
        (void)std::printf("MEASURE SimAutoExposure start_us %.1f writes %u exposure_of_image_10_us %.1f last_us %.1f\n",
                          startUs, written, rig.products[9].info.get_exposureTime(),
                          rig.products.back().info.get_exposureTime());
        rig.compressAll();
        if (::testing::Test::HasFatalFailure()) {
            return;
        }
        // The exposure time and gain of each product are those the simulator applied to that image (its log line)
        EXPECT_EQ(judgeOnGround({&rig}, store.dir, "auto_exposure", static_cast<I32>(images)), images);
        sequence++;
    }
}

// ----------------------------------------------------------------------
// CM-7: the camera arrives late on the bus, with AUTO_POWER on; and never
// ----------------------------------------------------------------------

void CameraManagerTester::SimLateArrival() {
    const U32 width = 256;
    const U32 height = 64;
    const U32 imageSize = imageBytes(width, height);
    Store store(Fw::DpContainer::getPacketSizeForDataSize(CameraManager::SIZE_OF_Info_RECORD + 2 * sizeof(FwDpIdType) +
                                                          sizeof(FwSizeStoreType) + imageSize),
                SMALL_IMAGE_BUFFERS);
    {
        // The simulator starts 2.5 s after the power request
        SimRig rig(4, store, 64, false);
        rig.parameters(PixelFormat::BayerRG12p, width, height, 10.0);
        rig.tester.paramSet_AUTO_POWER(Fw::On::ON, Fw::ParamValid::VALID);
        rig.tester.paramSet_POWER_ON_WAIT(10, Fw::ParamValid::VALID);
        rig.configure(imageSize);
        const Clock::time_point begin = Clock::now();
        rig.start(40);
        ASSERT_TRUE(rig.run([&rig]() { return rig.tester.powerHigh == 1; }, 1000));
        // While it looks for the camera: not faulted, pings answered, no image
        bool simStarted = false;
        U32 pings = 0;
        const bool up = rig.run(
            [&]() {
                if ((not simStarted) && (msSince(begin) >= 2500)) {
                    rig.sim.start();
                    simStarted = true;
                }
                // One ping per 100 ms, each sent when the one before is answered
                if ((not simStarted) && (rig.tester.fromPortHistory_pingOut->size() == pings) &&
                    (msSince(begin) >= pings * 100)) {
                    rig.tester.invoke_to_pingIn(0, 0x100 + pings);
                    pings++;
                }
                return rig.state() == SlotState::CAPTURING;
            },
            12000);
        const U32 startMs = msSince(begin);
        ASSERT_TRUE(up) << "state " << rig.state();
        EXPECT_GE(startMs, 2500u);
        EXPECT_LE(startMs, 2500u + 2100u + TICK_PERIOD_MS + 2000u);
        // Every ping is answered within 100 ms while the start looks for the camera
        EXPECT_GE(pings, 20u);
        EXPECT_GE(rig.tester.fromPortHistory_pingOut->size() + 1, pings);
        EXPECT_EQ(rig.tester.powerHigh, 1u);
        EXPECT_EQ(rig.tester.powerLow, 0u);
        EXPECT_EQ(rig.tester.eventHistory_CameraOpenFailed->size(), 0u);
        ASSERT_TRUE(rig.run([&rig]() { return rig.stored() >= 5; }, 10000));
        rig.stop();
        ASSERT_TRUE(rig.run([&rig]() { return rig.state() == SlotState::IDLE; }, 3000));
        SimRig::expectNoFault(rig);
        (void)std::printf("MEASURE SimLateArrival camera_after_ms 2500 capturing_after_ms %u pings %u\n", startMs,
                          pings);
        rig.compressAll();
        if (::testing::Test::HasFatalFailure()) {
            return;
        }
        EXPECT_GE(judgeOnGround({&rig}, store.dir, "late_arrival"), 5u);
    }
    {
        // The camera never arrives: the slot faults when POWER_ON_WAIT has passed, not before
        SimRig rig(5, store, 0, false);
        rig.parameters(PixelFormat::BayerRG12p, width, height, 10.0);
        rig.tester.paramSet_AUTO_POWER(Fw::On::ON, Fw::ParamValid::VALID);
        rig.tester.paramSet_POWER_ON_WAIT(2, Fw::ParamValid::VALID);
        rig.configure(imageSize);
        const Clock::time_point begin = Clock::now();
        rig.start(41);
        ASSERT_TRUE(
            rig.run([&rig]() { return rig.state() == SlotState::FAULTED; }, 2000 + 2100 + TICK_PERIOD_MS + 500));
        const U32 faultMs = msSince(begin);
        EXPECT_GE(faultMs, 2000u);
        EXPECT_EQ(rig.tester.powerHigh, 1u);
        EXPECT_EQ(rig.tester.powerLow, 0u);
        EXPECT_EQ(rig.tester.eventHistory_CameraOpenFailed->size(), 1u);
        EXPECT_EQ(rig.stored(), 0u);
        (void)std::printf("MEASURE SimLateArrival never_arrives faulted_after_ms %u\n", faultMs);
        // With AUTO_POWER off the same start faults at once and makes no power request
        rig.tester.paramSet_AUTO_POWER(Fw::On::OFF, Fw::ParamValid::VALID);
        rig.tester.paramSend_AUTO_POWER(TEST_INSTANCE_ID, 1);
        ASSERT_TRUE(rig.run([&rig]() { return rig.tester.cmdResponseHistory->size() == 1; }, 1000));
        const Clock::time_point again = Clock::now();
        rig.start(42);
        ASSERT_TRUE(rig.run([&rig]() { return rig.tester.eventHistory_CameraOpenFailed->size() == 2; }, 1500));
        EXPECT_LE(msSince(again), 1500u);
        EXPECT_EQ(rig.state(), SlotState::FAULTED);
        EXPECT_EQ(rig.tester.powerHigh, 1u);
    }
}

// ----------------------------------------------------------------------
// CM-8: the simulator refuses the connection while it has another client
// ----------------------------------------------------------------------

void CameraManagerTester::SimRefusal() {
    const U32 width = 256;
    const U32 height = 64;
    const U32 imageSize = imageBytes(width, height);
    Store store(Fw::DpContainer::getPacketSizeForDataSize(CameraManager::SIZE_OF_Info_RECORD + 2 * sizeof(FwDpIdType) +
                                                          sizeof(FwSizeStoreType) + imageSize),
                SMALL_IMAGE_BUFFERS);
    SimRig rig(6, store, 64);
    rig.parameters(PixelFormat::BayerRG12p, width, height, 10.0);
    rig.configure(imageSize);
    // Another client holds the simulator
    const int holder = ::socket(AF_UNIX, SOCK_STREAM, 0);
    ASSERT_GE(holder, 0);
    struct sockaddr_un address;
    (void)std::memset(&address, 0, sizeof address);
    address.sun_family = AF_UNIX;
    (void)std::strncpy(address.sun_path, rig.sim.socket.c_str(), sizeof(address.sun_path) - 1);
    ASSERT_EQ(::connect(holder, reinterpret_cast<const struct sockaddr*>(&address), sizeof address), 0);
    ASSERT_TRUE(rig.run([&rig]() { return rig.sim.lines("CLIENT CONNECTED").size() == 1; }, 3000));
    // Refused: the slot faults within the start budget and stores nothing
    const Clock::time_point begin = Clock::now();
    rig.start(50);
    ASSERT_TRUE(rig.run([&rig]() { return rig.state() == SlotState::FAULTED; }, Cfg::START_BUDGET_MS + 2000));
    const U32 faultMs = msSince(begin);
    EXPECT_GE(rig.sim.lines("CLIENT REFUSED").size(), 1u);
    EXPECT_EQ(rig.tester.eventHistory_CameraOpenFailed->size() + rig.tester.eventHistory_ControlFailed->size(), 1u);
    EXPECT_EQ(rig.stored(), 0u);
    EXPECT_EQ(rig.tester.eventHistory_CaptureStarted->size(), 0u);
    (void)std::printf("MEASURE SimRefusal faulted_after_ms %u open_failed %u control_failed %u\n", faultMs,
                      rig.tester.eventHistory_CameraOpenFailed->size(), rig.tester.eventHistory_ControlFailed->size());
    // With AUTO_POWER on the start goes on looking; the other client leaves during the wait and the capture starts
    rig.tester.paramSet_AUTO_POWER(Fw::On::ON, Fw::ParamValid::VALID);
    rig.tester.paramSend_AUTO_POWER(TEST_INSTANCE_ID, 1);
    ASSERT_TRUE(rig.run([&rig]() { return rig.tester.cmdResponseHistory->size() == 1; }, 1000));
    const Clock::time_point again = Clock::now();
    rig.start(51);
    bool released = false;
    const bool up = rig.run(
        [&]() {
            if ((not released) && (msSince(again) >= 1500)) {
                (void)::close(holder);
                released = true;
            }
            return rig.state() == SlotState::CAPTURING;
        },
        12000);
    ASSERT_TRUE(up) << "state " << rig.state();
    EXPECT_GE(msSince(again), 1500u);
    EXPECT_EQ(rig.tester.powerHigh, 1u);
    ASSERT_TRUE(rig.run([&rig]() { return rig.stored() >= 5; }, 10000));
    rig.stop();
    ASSERT_TRUE(rig.run([&rig]() { return rig.state() == SlotState::IDLE; }, 3000));
    EXPECT_EQ(rig.wrongProducts, 0u);
    EXPECT_TRUE(continuous(rig.blockIds));
    for (const StoredProduct& one : rig.products) {
        EXPECT_EQ(one.info.get_sequence(), 51u);
    }
    rig.compressAll();
    if (::testing::Test::HasFatalFailure()) {
        return;
    }
    EXPECT_GE(judgeOnGround({&rig}, store.dir, "refusal"), 5u);
}

// ----------------------------------------------------------------------
// CM-9: twelve slots at once; the loss of one camera faults that slot only
// ----------------------------------------------------------------------

void CameraManagerTester::SimTwelveSlots() {
    const U32 width = 320;
    const U32 height = 240;
    const U32 imageSize = imageBytes(width, height);
    const U32 slots = Cfg::MAX_SLOT + 1;
    const U32 lost = 7;
    Store store(Fw::DpContainer::getPacketSizeForDataSize(CameraManager::SIZE_OF_Info_RECORD + 2 * sizeof(FwDpIdType) +
                                                          sizeof(FwSizeStoreType) + imageSize),
                SMALL_IMAGE_BUFFERS * slots);
    std::vector<std::unique_ptr<SimRig>> rigs;
    std::vector<SimRig*> all;
    for (U32 slot = 0; slot < slots; slot++) {
        rigs.emplace_back(new SimRig(static_cast<U8>(slot), store, 128));
        SimRig& rig = *rigs.back();
        rig.sim.scene((slot % 2 == 0) ? "noise" : "ramp");
        rig.scene = (slot % 2 == 0) ? "noise" : "ramp";
        rig.parameters(PixelFormat::BayerRG12p, width, height, 5.0);
        rig.tester.paramSet_IMAGE_TIMEOUT(1000, Fw::ParamValid::VALID);
        rig.configure(imageSize);
        all.push_back(&rig);
    }
    // Each slot is serviced by its own thread, as each CameraManager has its own in the deployment: a start
    // waits on its camera in slices of up to START_SLICE_MS and must not hold up another slot
    std::vector<std::thread> threads;
    for (SimRig* rig : all) {
        threads.emplace_back([rig]() { rig->serve(); });
    }
    const auto waitAll = [](const std::function<bool()>& done, U32 limitMs) {
        const Clock::time_point start = Clock::now();
        bool finished = done();
        while ((not finished) && (msSince(start) <= limitMs)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            finished = done();
        }
        return finished;
    };
    const auto report = [&all]() {
        std::ostringstream text;
        for (SimRig* rig : all) {
            text << " slot " << static_cast<U32>(rig->slot) << " state " << rig->seenState.load() << " stored "
                 << rig->seenStored.load();
        }
        return text.str();
    };
    const auto everyStored = [&all, lost](U32 count) {
        bool reached = true;
        for (SimRig* rig : all) {
            reached = reached && ((rig->slot == lost) || (rig->seenStored.load() >= count));
        }
        return reached;
    };
    for (SimRig* rig : all) {
        rig->wantStart.store(60 + rig->slot);
    }
    const bool capturing = waitAll(
        [&all]() {
            bool every = true;
            for (SimRig* rig : all) {
                every = every && (rig->seenState.load() == SlotState::CAPTURING);
            }
            return every;
        },
        15000);
    EXPECT_TRUE(capturing) << report();
    const bool ten =
        capturing && waitAll([&]() { return everyStored(10) && (all[lost]->seenStored.load() >= 10); }, 20000);
    EXPECT_TRUE(ten) << report();
    // One camera goes away: its slot faults, the eleven others go on
    all[lost]->sim.stop();
    const U32 lostStored = all[lost]->seenStored.load();
    const bool faulted = ten && waitAll([&]() { return all[lost]->seenState.load() == SlotState::FAULTED; }, 5000);
    EXPECT_TRUE(faulted) << report();
    EXPECT_TRUE(faulted && waitAll([&]() { return everyStored(25); }, 20000)) << report();
    for (SimRig* rig : all) {
        rig->wantStop.store(true);
    }
    EXPECT_TRUE(waitAll(
        [&all, lost]() {
            bool idle = true;
            for (SimRig* rig : all) {
                idle = idle && ((rig->slot == lost) || (rig->seenState.load() == SlotState::IDLE));
            }
            return idle;
        },
        5000))
        << report();
    for (SimRig* rig : all) {
        rig->quit.store(true);
    }
    for (std::thread& thread : threads) {
        thread.join();
    }
    if (::testing::Test::HasFailure()) {
        return;
    }
    U32 total = 0;
    for (SimRig* rig : all) {
        SCOPED_TRACE(static_cast<U32>(rig->slot));
        total += rig->stored();
        if (rig->slot == lost) {
            EXPECT_EQ(rig->state(), SlotState::FAULTED);
            EXPECT_LE(rig->stored(), lostStored + 1);
            EXPECT_EQ(rig->tester.eventHistory_StreamFailed->size() + rig->tester.eventHistory_ImageTimeout->size() +
                          rig->tester.eventHistory_CameraDisconnected->size(),
                      1u);
            EXPECT_EQ(rig->wrongProducts, 0u);
        } else {
            SimRig::expectNoFault(*rig);
            EXPECT_GE(rig->stored(), 25u);
        }
        for (const StoredProduct& one : rig->products) {
            EXPECT_EQ(one.info.get_slot(), rig->slot);
            EXPECT_EQ(one.info.get_sequence(), 60u + rig->slot);
        }
        rig->compressAll();
    }
    if (::testing::Test::HasFatalFailure()) {
        return;
    }
    EXPECT_EQ(store.buffersOut, 0u);
    (void)std::printf("MEASURE SimTwelveSlots products %u lost_slot_products %u\n", total, all[lost]->stored());
    EXPECT_EQ(judgeOnGround(all, store.dir, "twelve_slots"), total);
    EXPECT_GE(total, 11u * 25u);
}

// ----------------------------------------------------------------------
// CM-10: full-size BayerRG12p at 10 images/s (figures of the machine it runs on)
// ----------------------------------------------------------------------

void CameraManagerTester::SimFullRate() {
    const char* const chosen = std::getenv("CM_RATE_SECONDS");
    const U32 seconds = (chosen == nullptr) ? 60u : static_cast<U32>(std::strtoul(chosen, nullptr, 10));
    ASSERT_GT(seconds, 0u);
    Store store(Fw::DpContainer::getPacketSizeForDataSize(CameraManager::SIZE_OF_Info_RECORD + 2 * sizeof(FwDpIdType) +
                                                          sizeof(FwSizeStoreType) + FULL_IMAGE),
                4);
    SimRig rig(0, store, 0);
    rig.writeFiles = false;
    rig.parameters(PixelFormat::BayerRG12p, FULL_WIDTH, FULL_HEIGHT, 10.0, 5000.0);
    rig.configure(FULL_IMAGE);
    rig.start(90);
    ASSERT_TRUE(rig.run([&rig]() { return rig.started(); }, 12000));
    ASSERT_EQ(rig.state(), SlotState::CAPTURING);
    ASSERT_TRUE(rig.run([&rig]() { return rig.stored() >= 1; }, 5000));
    const Clock::time_point begin = Clock::now();
    const U32 first = rig.stored();
    (void)rig.run([]() { return false; }, seconds * 1000);
    const U32 elapsedMs = msSince(begin);
    const U32 stored = rig.stored() - first;
    rig.stop();
    ASSERT_TRUE(rig.run([&rig]() { return rig.state() == SlotState::IDLE; }, 5000));
    const F64 rate = (static_cast<F64>(stored) * 1000.0) / static_cast<F64>(elapsedMs);
    U64 missing = 0;
    for (size_t i = 1; i < rig.blockIds.size(); i++) {
        missing += rig.blockIds[i] - rig.blockIds[i - 1] - 1;
    }
    (void)std::printf(
        "MEASURE SimFullRate seconds %.1f products %u rate_per_s %.2f megabytes_per_s %.1f dropped %u discarded %u "
        "block_ids_missing %llu simulator_late_lines %zu\n",
        elapsedMs / 1000.0, stored, rate, rate * FULL_IMAGE / 1.0e6, rig.tester.droppedCount(),
        rig.tester.discardedCount(), static_cast<unsigned long long>(missing), rig.sim.lines("LATE").size());
    // REQ-CamMgr-086 on the socket transport of this machine: 9.5 products per second, block IDs continuous,
    // none dropped or discarded
    EXPECT_GE(stored, (seconds * 19u) / 2u);
    EXPECT_EQ(missing, 0u);
    SimRig::expectNoFault(rig);
}

}  // namespace Blackfly
