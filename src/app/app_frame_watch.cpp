#include "app/app.hpp"

#include "core/log.hpp"
#include "platform/platform.hpp"

#include <imgui.h>

#include <cstdio>
#include <string>

namespace nvj {

namespace {

std::string oneDecimal(double value) {
    char text[32];
    std::snprintf(text, sizeof(text), "%.1f", value);
    return text;
}

}

void App::startFrameWatch() {
    FrameWatchParams params;
    const bool started = frameGuard_.start(params, true, [](double silent) { logLine("Output watch: the program has not finished a frame for " + oneDecimal(silent) + " s"); });
    if (!started) {
        frameWatchFailed_ = true;
        logLine("Output watch could not start: " + frameGuard_.error());
        warn(tr("The output watch could not start. The log says why."));
        return;
    }
    logLine("Output watch is on: a 32 x 18 probe of the output picture ten times a second, it only reports");
}

void App::stopFrameWatch() {
    frameGuard_.stop();
    logLine("Output watch is off");
}

void App::serviceFrameWatch(double dt, bool rendered) {
    const bool wanted = settings_.outputWatch;
    if (!wanted) {
        frameWatchFailed_ = false;
    }
    if (wanted && !frameGuard_.active() && !frameWatchFailed_) {
        startFrameWatch();
    } else if (!wanted && frameGuard_.active()) {
        stopFrameWatch();
    }
    if (frameGuard_.active()) {
        if (rendered) {
            frameGuard_.afterRender(engine_);
        } else {
            frameGuard_.rebase();
            frameGuard_.watchdog().beat();
        }
        const double now = steadyNowSeconds();
        double stalled = 0.0;
        if (frameGuard_.watchdog().takeResume(stalled)) {
            stallNoticeAt_ = now;
            logLine("Output watch: the program was stuck for " + oneDecimal(stalled) + " s and draws again");
            warn(std::string(tr("The program stopped drawing for ")) + oneDecimal(stalled) + " s");
        }
        const bool quiet = now - stallNoticeAt_ < 3.0;
        WatchState alarm = WatchState::Ok;
        while (frameGuard_.takeAlarm(alarm)) {
            if (alarm == WatchState::Black) {
                logLine("Output watch: the output picture is black and no blackout, master fader or empty deck explains it");
                if (!quiet) {
                    warn(tr("The output picture has been black without a blackout. Check the master, the layers and the sources."), "picture");
                }
            } else {
                logLine("Output watch: the output picture stopped changing while moving clips play");
                if (!quiet) {
                    warn(tr("The output picture has stopped changing. Check the sources and the log."), "picture");
                }
            }
        }
        double back = 0.0;
        while (frameGuard_.takeRecovery(back)) {
            logLine("Output watch: the output picture is back after " + oneDecimal(back) + " s");
            if (!quiet) {
                warningOver("picture", std::string(tr("The output picture is back after ")) + oneDecimal(back) + " s");
            }
        }
    }

    if (!settings_.memoryWatch) {
        return;
    }
    memoryTimer_ += dt;
    if (memoryTimer_ < MemoryWatchParams().intervalSeconds) {
        return;
    }
    memoryTimer_ = 0.0;
    if (memoryTotalBytes_ == 0) {
        memoryTotalBytes_ = platform::systemInfo().memoryBytes;
    }
    memoryWatch_.update(memoryTotalBytes_, platform::availableMemoryBytes());
    MemoryLevel level = MemoryLevel::Ok;
    if (memoryWatch_.takeChange(level)) {
        const std::string left = std::to_string(memoryWatch_.availableBytes() / kMiB) + " MiB";
        if (level == MemoryLevel::Low) {
            logLine("Memory watch: only " + left + " of memory are free, the warning limit is " + std::to_string(memoryWatch_.limitBytes() / kMiB) + " MiB");
            warn(std::string(tr("Free memory is low: ")) + left, "memory");
        } else {
            logLine("Memory watch: free memory is back to " + left);
            warningOver("memory", tr("Free memory is back to normal"));
        }
    }
}

void App::drawWatchStatus() {
    if (frameGuard_.active()) {
        const WatchState state = frameGuard_.watch().state();
        if (state == WatchState::Black) {
            ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "%s", tr("OUTPUT BLACK"));
        } else if (state == WatchState::Frozen) {
            ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "%s", tr("OUTPUT FROZEN"));
        }
    }
    if (settings_.memoryWatch && memoryWatch_.level() == MemoryLevel::Low) {
        ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "%s", tr("LOW MEMORY"));
    }
}

}
