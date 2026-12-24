#include "kernel.h"
#include <circle/startup.h>

int main(void) {
    CKernel kernel;
    if (!kernel.Initialize()) {
        halt();
        return EXIT_HALT;
    }
    const CStdlibApp::TShutdownMode mode = kernel.Run();
    kernel.Cleanup();
    if (mode == CStdlibApp::ShutdownReboot) {
        reboot();
        return EXIT_REBOOT;
    }
    halt();
    return EXIT_HALT;
}
