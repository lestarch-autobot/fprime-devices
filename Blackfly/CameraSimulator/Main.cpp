// ======================================================================
// \title  Main.cpp
// \brief  blackfly-camsim: one simulated Blackfly camera on a local socket
// ======================================================================
#include <cstdio>
#include <cstdlib>
#include "Blackfly/CameraSimulator/Simulator.hpp"

int main(int argc, char* argv[]) {
    // Function-static on purpose: the simulator holds the command and acknowledgement buffers, too
    // large for the stack; nothing else can reach these objects, and they are made once
    static Blackfly::CamSim::Simulator simulator;
    static Blackfly::CamSim::Options options;
    char message[128];
    if (!Blackfly::CamSim::parseArguments(argc, argv, options, message, sizeof message)) {
        (void)::fprintf(stderr, "blackfly-camsim: %s\n", message);
        return Blackfly::CamSim::EXIT_BAD_ARGUMENT;
    }
    if (options.renderPath != nullptr) {
        U8* const image = static_cast<U8*>(::malloc(Blackfly::CamSim::ImageRenderer::MAX_IMAGE_BYTES));
        if (image == nullptr) {
            return Blackfly::CamSim::EXIT_STARTUP;
        }
        const Blackfly::CamSim::ExitStatus status = Blackfly::CamSim::renderToFile(options, image);
        ::free(image);
        return status;
    }
    Blackfly::CamSim::ExitStatus status = simulator.start(options);
    if (status == Blackfly::CamSim::EXIT_OK) {
        status = simulator.run();
    }
    return status;
}
