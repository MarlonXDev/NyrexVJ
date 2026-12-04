#include "render/gpu_health.hpp"

#include "core/log.hpp"

#include <glad/gl.h>

#include <GLFW/glfw3.h>

#include <atomic>
#include <utility>

namespace nvj {

namespace {

std::atomic<bool> gRobustness{false};

constexpr unsigned kGuilty = 0x8253;
constexpr unsigned kInnocent = 0x8254;
constexpr unsigned kUnknown = 0x8255;
constexpr unsigned kLoseContextOnReset = 0x8252;
constexpr int kErrorDrainLimit = 8;

void drainGlErrors() {
    for (int i = 0; i < kErrorDrainLimit && glGetError() != GL_NO_ERROR; ++i) {
    }
}

}

const char* gpuResetStatusName(GpuResetStatus status) {
    switch (status) {
    case GpuResetStatus::None:
        return "none";
    case GpuResetStatus::Guilty:
        return "guilty";
    case GpuResetStatus::Innocent:
        return "innocent";
    case GpuResetStatus::Unknown:
        return "unknown";
    case GpuResetStatus::Unavailable:
        return "unavailable";
    }
    return "unknown";
}

GpuResetStatus gpuResetStatusFromGl(unsigned value) {
    if (value == 0) {
        return GpuResetStatus::None;
    }
    if (value == kGuilty) {
        return GpuResetStatus::Guilty;
    }
    if (value == kInnocent) {
        return GpuResetStatus::Innocent;
    }
    if (value == kUnknown) {
        return GpuResetStatus::Unknown;
    }
    return GpuResetStatus::Unknown;
}

GpuResetStrategy gpuResetStrategyFromGl(unsigned value) {
    return value == kLoseContextOnReset ? GpuResetStrategy::LoseContext : GpuResetStrategy::None;
}

void setSharedContextRobustness(bool on) {
    gRobustness.store(on);
}

bool sharedContextRobustness() {
    return gRobustness.load();
}

void applySharedContextHints() {
    if (gRobustness.load()) {
        glfwWindowHint(GLFW_CONTEXT_ROBUSTNESS, GLFW_LOSE_CONTEXT_ON_RESET);
    }
}

void relaxSharedContextHints() {
    gRobustness.store(false);
    glfwWindowHint(GLFW_CONTEXT_ROBUSTNESS, GLFW_NO_ROBUSTNESS);
}

GpuStatusReader glStatusReader() {
    return []() {
        if (glGetGraphicsResetStatus != nullptr) {
            return gpuResetStatusFromGl(static_cast<unsigned>(glGetGraphicsResetStatus()));
        }
        if (glGetGraphicsResetStatusARB != nullptr) {
            return gpuResetStatusFromGl(static_cast<unsigned>(glGetGraphicsResetStatusARB()));
        }
        return GpuResetStatus::Unavailable;
    };
}

GpuStrategyReader glStrategyReader() {
    return []() {
        if (glGetGraphicsResetStatus == nullptr && glGetGraphicsResetStatusARB == nullptr) {
            return GpuResetStrategy::Unavailable;
        }
        drainGlErrors();
        GLint value = 0;
        glGetIntegerv(GL_RESET_NOTIFICATION_STRATEGY, &value);
        if (glGetError() != GL_NO_ERROR) {
            drainGlErrors();
            return GpuResetStrategy::None;
        }
        return gpuResetStrategyFromGl(static_cast<unsigned>(value));
    };
}

GpuHealth::GpuHealth() : status_(glStatusReader()), strategy_(glStrategyReader()) {
}

GpuHealth::GpuHealth(GpuStatusReader status, GpuStrategyReader strategy) : status_(std::move(status)), strategy_(std::move(strategy)) {
}

void GpuHealth::start(bool wanted, const std::string& renderer) {
    renderer_ = renderer;
    active_ = false;
    triggered_ = false;
    if (!wanted) {
        return;
    }
    const GpuResetStrategy strategy = strategy_ ? strategy_() : GpuResetStrategy::Unavailable;
    if (strategy == GpuResetStrategy::Unavailable) {
        logLine("GPU reset detection is on, but the graphics driver offers no reset status; it stays off");
        return;
    }
    if (strategy != GpuResetStrategy::LoseContext) {
        logLine("GPU reset detection is on, but the graphics context was created without reset notification; it stays off");
        return;
    }
    if (!status_ || status_() == GpuResetStatus::Unavailable) {
        logLine("GPU reset detection is on, but the reset status cannot be read; it stays off");
        return;
    }
    active_ = true;
    logLine("GPU reset detection on (context reports a reset, " + (renderer_.empty() ? std::string("unknown renderer") : renderer_) + ")");
}

bool GpuHealth::poll(long long frame, GpuResetReport& report) {
    if (!active_ || triggered_ || !status_) {
        return false;
    }
    const GpuResetStatus status = status_();
    if (status == GpuResetStatus::None || status == GpuResetStatus::Unavailable) {
        return false;
    }
    triggered_ = true;
    report.status = status;
    report.renderer = renderer_;
    report.frame = frame;
    return true;
}

GpuResetOutcome recoverFromGpuReset(const GpuResetReport& report, const GpuResetActions& actions) {
    GpuResetOutcome outcome;
    logLine(std::string("GPU reset detected (") + gpuResetStatusName(report.status) + ") on " + (report.renderer.empty() ? std::string("unknown renderer") : report.renderer) + " at frame " + std::to_string(report.frame) + ": saving the show and restarting");
    outcome.steps.push_back("log");
    if (actions.saveSession) {
        outcome.sessionSaved = actions.saveSession();
        logLine(outcome.sessionSaved ? "Session saved after the GPU reset" : "The session could not be saved after the GPU reset");
    }
    outcome.steps.push_back("session");
    if (actions.writeAutosave) {
        outcome.autosaveWritten = actions.writeAutosave();
        logLine(outcome.autosaveWritten ? "Autosave written after the GPU reset" : "The autosave could not be written after the GPU reset");
    }
    outcome.steps.push_back("autosave");
    if (actions.requestRestart) {
        actions.requestRestart();
        outcome.restartRequested = true;
        logLine("Restart requested after the GPU reset");
    }
    outcome.steps.push_back("restart");
    return outcome;
}

}
