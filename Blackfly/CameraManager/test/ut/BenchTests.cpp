// ======================================================================
// \title  BenchTests.cpp
// \brief  Component tests CM-1 to CM-3: one CameraManager on a real transport
//
// Not unit tests: they are disabled by default and need a camera (USB3) or a
// camera process on a local socket. See test/component/README.md.
//
//   CM_BACKEND  usb3 or socket
//   CM_DEVICE   camera serial number (usb3) or socket path (socket)
//   CM_OUT      directory for the control trace, the images and the figures
//   CM_FRAMES   images to store (default 15)
//   CM_RATE     FRAME_RATE parameter in Hz (default 1)
//   CM_SLOT     slot number (default 0)
// ======================================================================

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <string>

#include "Blackfly/CameraManager/test/ut/CameraManagerTester.hpp"

namespace Blackfly {

namespace {

std::string setting(const char* name, const char* fallback) {
    const char* const value = std::getenv(name);
    return (value == nullptr) ? std::string(fallback) : std::string(value);
}

//! Resident memory of the process in kB, 0 when not known
long residentKb() {
    std::ifstream status("/proc/self/status");
    std::string word;
    long kb = 0;
    while (status >> word) {
        if (word == "VmRSS:") {
            status >> kb;
            break;
        }
    }
    return kb;
}

double processSeconds() {
    return static_cast<double>(std::clock()) / static_cast<double>(CLOCKS_PER_SEC);
}

}  // namespace

void CameraManagerTester::BenchCapture() {
    const std::string backendName = setting("CM_BACKEND", "");
    const std::string device = setting("CM_DEVICE", "");
    const std::string out = setting("CM_OUT", "");
    const U32 frames = static_cast<U32>(std::strtoul(setting("CM_FRAMES", "15").c_str(), nullptr, 10));
    const F64 rate = std::strtod(setting("CM_RATE", "1").c_str(), nullptr);
    const U8 slot = static_cast<U8>(std::strtoul(setting("CM_SLOT", "0").c_str(), nullptr, 10));
    ASSERT_TRUE((backendName == "usb3") || (backendName == "socket")) << "CM_BACKEND must be usb3 or socket";
    ASSERT_FALSE(device.empty()) << "CM_DEVICE is not set";
    ASSERT_FALSE(out.empty()) << "CM_OUT is not set";
    ASSERT_GT(frames, 0u);
    const Backend::T backend = (backendName == "usb3") ? Backend::USB3 : Backend::SOCKET;
    static constexpr U32 STORE_BUFFER = 25u * 1024u * 1024u;

    CameraManagerTester bench(false);
    bench.paramSet_FRAME_RATE(rate, Fw::ParamValid::VALID);
    bench.component.loadParameters();
    const long beforeKb = residentKb();
    bench.component.configure(slot, backend, device.c_str(), out.c_str(), 1000, STORE_BUFFER);

    std::ofstream figures(out + "/figures_" + backendName + ".txt");
    figures << "backend " << backendName << " device " << device << " rate " << rate << " frames " << frames << "\n";
    figures << "sizeof_CameraManager_bytes " << sizeof(CameraManager) << "\n";

    // CM-3: start time. The start runs in slices; pump until the start ends
    auto begin = std::chrono::steady_clock::now();
    bench.invoke_to_captureIn(0, true, 1);
    ASSERT_TRUE(bench.pump([&bench]() { return not bench.component.m_start.active; }, 12000));
    const auto startMs =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begin).count();
    figures << "start_ms " << startMs << "\n";
    // CM-3 pass rule: the start is answered within the start budget
    EXPECT_LE(startMs, static_cast<long>(Cfg::START_BUDGET_MS)) << "capture start took " << startMs << " ms";
    figures << "resident_kb_before_configure " << beforeKb << " resident_kb_capturing " << residentKb() << "\n";
    ASSERT_EQ(bench.state(), SlotState::CAPTURING) << "the capture did not start; events " << bench.eventsSize;

    // CM-2 and CM-3: store the images; each product's pixels go to a file
    const double cpuBegin = processSeconds();
    begin = std::chrono::steady_clock::now();
    U32 written = 0;
    const U32 limitMs = static_cast<U32>((static_cast<F64>(frames) / ((rate > 0.0) ? rate : 1.0)) * 1000.0) + 10000u;
    const bool stored = bench.pump([&bench, frames]() { return bench.productSendHistory->size() >= frames; }, limitMs);
    const double cpuSeconds = processSeconds() - cpuBegin;
    const auto captureMs =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begin).count();
    // Stop before the image files are written: the camera goes on sending while this test writes for seconds and
    // serves no buffer request, and those frames would count as dropped
    bench.requestStop();
    const int stateAfterStop = static_cast<int>(bench.state());
    for (U32 i = 0; i < bench.productSendHistory->size(); i++) {
        const Fw::Buffer product = bench.productSendHistory->at(i).buffer;
        const ImageInfo info = bench.infoOf(product);
        const std::string name = out + "/image_" + backendName + "_" + std::to_string(info.get_imageIndex()) + ".raw";
        std::ofstream image(name, std::ios::binary);
        image.write(reinterpret_cast<const char*>(bench.pixelsOf(product)),
                    static_cast<std::streamsize>(info.get_width()) * info.get_height());
        figures << "image " << info.get_imageIndex() << " block " << info.get_blockId() << " width " << info.get_width()
                << " height " << info.get_height() << " file " << name << "\n";
        written++;
    }
    figures << "images_stored " << written << " capture_ms " << captureMs << "\n";
    figures << "process_cpu_ms_per_image " << ((written > 0) ? (cpuSeconds * 1000.0 / written) : 0.0)
            << " (includes the test's buffer fill and dispatch loop)\n";
    figures << "images_dropped " << bench.component.m_dropped << " images_discarded " << bench.component.m_discarded
            << "\n";
    figures << "state_after_stop " << stateAfterStop << "\n";

    // CM-1: the control trace of this slot, ControlTrace_slot<slot>_seq1.txt in CM_OUT
    bench.sendCmd_DUMP_CONTROL_TRACE(TEST_INSTANCE_ID, 1);
    bench.dispatchAll();
    figures << "trace_entries " << bench.component.m_control.traceCount() << "\n";

    // Pass rules of CM-1 to CM-3: every image stored, none dropped or discarded, no failure event,
    // the stop acknowledged, the trace written
    ASSERT_TRUE(stored) << "stored " << written << " of " << frames;
    EXPECT_GE(written, frames);
    EXPECT_EQ(bench.component.m_dropped, 0u);
    EXPECT_EQ(bench.component.m_discarded, 0u);
    EXPECT_EQ(bench.eventHistory_StreamFailed->size(), 0u);
    EXPECT_EQ(bench.eventHistory_ImageTimeout->size(), 0u);
    EXPECT_EQ(bench.eventHistory_ImageDiscarded->size(), 0u);
    EXPECT_EQ(bench.eventHistory_CaptureStopFailed->size(), 0u);
    EXPECT_EQ(bench.eventHistory_CaptureStarted->size(), 1u);
    EXPECT_EQ(bench.eventHistory_CaptureStopped->size(), 1u);
    EXPECT_EQ(bench.eventHistory_ControlTraceDumped->size(), 1u);
    EXPECT_EQ(bench.eventHistory_ControlTraceDumpFailed->size(), 0u);
    ASSERT_EQ(bench.cmdResponseHistory->size(), 1u);
    EXPECT_EQ(bench.cmdResponseHistory->at(0).response, Fw::CmdResponse::OK);
    for (U32 i = 0; i < bench.productSendHistory->size(); i++) {
        // Image indices count from 0 with no gap
        EXPECT_EQ(bench.infoOf(bench.productSendHistory->at(i).buffer).get_imageIndex(), i);
    }
    ASSERT_EQ(bench.state(), SlotState::IDLE);
}

}  // namespace Blackfly
