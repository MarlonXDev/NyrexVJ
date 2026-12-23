#include "app/app.hpp"

#include "core/log.hpp"
#include "core/preset.hpp"
#include "core/recovery.hpp"

#include <GLFW/glfw3.h>

#include <ctime>

namespace nvj {

void App::checkGpuHealth(long long frame) {
    GpuResetReport report;
    if (gpuHealth_.poll(frame, report)) {
        handleGpuReset(report);
    }
}

void App::handleGpuReset(const GpuResetReport& report) {
    GpuResetActions actions;
    actions.saveSession = [this]() {
        return !recoveryPending() && finishAutosave(1.0) && saveSession(engine_.comp);
    };
    actions.writeAutosave = [this]() {
        if (recoveryPending() || !ownsSession_) {
            return false;
        }
        return writeRotatingAutosave(userDataDir(), compositionToJson(engine_.comp), static_cast<long long>(std::time(nullptr)));
    };
    actions.requestRestart = [this]() {
        restart_ = true;
        glfwSetWindowShouldClose(window_, GLFW_TRUE);
    };
    recoverFromGpuReset(report, actions);
}

}
