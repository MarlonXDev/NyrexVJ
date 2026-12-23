#include "app/app.hpp"
#include "app/fault_point.hpp"

#include "app/theme.hpp"
#include "app/ui_common.hpp"

#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <string>

namespace nvj {

namespace {

double megabytes(unsigned long long bytes) {
    return static_cast<double>(bytes) / static_cast<double>(gpudiag::kMiB);
}

ImVec4 severityColor(gpudiag::Severity severity) {
    switch (severity) {
    case gpudiag::Severity::Critical:
        return ImVec4(1.0f, 0.38f, 0.32f, 1.0f);
    case gpudiag::Severity::Warning:
        return ImVec4(1.0f, 0.65f, 0.2f, 1.0f);
    case gpudiag::Severity::Info:
        break;
    }
    return ImVec4(0.62f, 0.75f, 0.95f, 1.0f);
}

std::string describe(const gpudiag::Warning& warning, const Diagnostics& d) {
    char text[320];
    text[0] = '\0';
    switch (warning.code) {
    case gpudiag::WarningCode::FrameTime:
        std::snprintf(text, sizeof(text), tr("Slow frames: %.1f ms for the slowest 1 %%, the limit is %.1f ms"), warning.value, warning.limit);
        break;
    case gpudiag::WarningCode::DroppedFrames:
        std::snprintf(text, sizeof(text), tr("Dropped frames in the last minute: %d (limit %d)"), static_cast<int>(warning.value), static_cast<int>(warning.limit));
        break;
    case gpudiag::WarningCode::MemoryNearBudget:
        std::snprintf(text, sizeof(text), tr("Graphics memory is close to the budget: %.0f of %.0f MB"), megabytes(d.estimateBytes), megabytes(d.budgetBytes));
        break;
    case gpudiag::WarningCode::MemoryOverBudget:
        std::snprintf(text, sizeof(text), tr("Graphics memory is over the budget: %.0f of %.0f MB"), megabytes(d.estimateBytes), megabytes(d.budgetBytes));
        break;
    case gpudiag::WarningCode::ResidentOverBudget:
        std::snprintf(text, sizeof(text), tr("What cannot be released (%.0f MB) is already over the budget (%.0f MB). Use a bigger budget or a lower resolution."), warning.value / static_cast<double>(gpudiag::kMiB), warning.limit / static_cast<double>(gpudiag::kMiB));
        break;
    case gpudiag::WarningCode::DriverMemoryLow:
        std::snprintf(text, sizeof(text), tr("The graphics card has little free memory: %.0f MB free"), warning.value / static_cast<double>(gpudiag::kMiB));
        break;
    case gpudiag::WarningCode::DriverEvictions:
        std::snprintf(text, sizeof(text), tr("The driver moved video memory to system memory %d times in the last 30 seconds"), static_cast<int>(warning.value));
        break;
    case gpudiag::WarningCode::UploadTraffic:
        std::snprintf(text, sizeof(text), tr("Video upload is very high: %.0f MB/s"), warning.value / static_cast<double>(gpudiag::kMiB));
        break;
    }
    return text;
}

}

void App::drawDiagnosticsBadge() {
    const std::vector<gpudiag::Warning>& active = diagMonitor_->tracker().active();
    ImGui::TextColored(severityColor(diagMonitor_->tracker().worst()), "%s: %d", tr("Warnings"), static_cast<int>(active.size()));
    if (ImGui::BeginItemTooltip()) {
        const Diagnostics& d = engine_.diagnostics();
        for (const gpudiag::Warning& warning : active) {
            ImGui::TextColored(severityColor(warning.severity), "%s", describe(warning, d).c_str());
        }
        ImGui::EndTooltip();
    }
}

void App::drawFeedbackSettings() {
    auto persist = [this]() { saveSettings(settings_); };
    const auto megabytes = [](unsigned long long bytes) { return static_cast<double>(bytes) / (1024.0 * 1024.0); };
    const FeedbackStats stats = engine_.feedbackStats();

    if (ui::section(tr("Feedback"), false)) {
        ImGui::Text(tr("%d buffers in use: %.1f MB. %d kept for reuse: %.1f MB."), stats.live, megabytes(stats.liveBytes), stats.pooled, megabytes(stats.pooledBytes));
        ImGui::SetItemTooltip("%s", tr("Effects such as Trails, Hue Feedback and Time Echo keep the last picture in a buffer. A buffer is made when such an effect starts and released when it stops, the picture size changes or the deck changes."));

        int budgetMb = settings_.feedbackBudgetMb;
        ImGui::SetNextItemWidth(ui::px(220.0f));
        if (ui::dragInt(trId("Feedback budget (0 = off)", "optFeedbackBudget"), &budgetMb, 16.0f, 0, 8192, "%d MB")) {
            if (budgetMb > 0 && budgetMb < 64) {
                budgetMb = settings_.feedbackBudgetMb >= 64 ? 0 : 64;
            }
            settings_.feedbackBudgetMb = std::max(budgetMb, 0);
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("The most graphics memory the feedback buffers may use. When it is used up, new buffers are made smaller (three quarters, half, down to a quarter of the picture) and, if even that does not fit, the effect runs without feedback. 0 turns the limit off. Changing it clears the feedback pictures once."));
        if (settings_.feedbackBudgetMb > 0) {
            const double budgetBytes = static_cast<double>(settings_.feedbackBudgetMb) * 1024.0 * 1024.0;
            char overlay[64];
            std::snprintf(overlay, sizeof(overlay), tr("%.0f of %.0f MB"), megabytes(stats.liveBytes), megabytes(static_cast<unsigned long long>(budgetBytes)));
            const float fill = static_cast<float>(std::min(1.0, static_cast<double>(stats.liveBytes) / budgetBytes));
            ImGui::ProgressBar(fill, ImVec2(-1.0f, 0.0f), overlay);
        }
        if (ImGui::Checkbox(trId("Reuse feedback buffers", "optFeedbackReuse"), &settings_.feedbackReuse)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("A released buffer of the right size is kept for a few seconds and used again instead of asking the graphics card for a new one."));
        if (ImGui::Checkbox(trId("Trails and Hue Feedback fade by time", "optFeedbackRateIndependent"), &settings_.feedbackRateIndependent)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("Off: Trails and Hue Feedback fade by a fixed amount for every frame, as in every earlier version, so their trails are shorter at a higher frame rate. On: they fade by time and look the same at 30, 60 and 144 frames per second, and the picture at 60 frames per second is the same as with this off. A show that was built at another frame rate looks different with this on."));
        ImGui::BeginDisabled(!settings_.feedbackRateIndependent);
        if (ImGui::Checkbox(trId("Exact fade by time", "optFeedbackExactFade"), &settings_.feedbackExactFade)) {
            persist();
        }
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled)) {
            ImGui::SetTooltip("%s", tr("Needs the fade by time above. Off: a frame that takes longer than 0.1 seconds counts as 0.1 seconds, and at 60 frames per second and below a trail stops at a faint grey instead of going out. On: a frame counts in full up to 0.5 seconds and a small noise in the rounding lets the trail fade to black at every frame rate. The picture then differs a little from the one with this off, also at 60 frames per second."));
        }
        if (stats.reduced > 0) {
            ImGui::TextDisabled(tr("%d buffers run smaller than the picture because of the budget."), stats.reduced);
        }
        if (stats.denied > 0) {
            ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.2f, 1.0f), tr("%d buffers were refused because the budget is used up."), static_cast<int>(stats.denied));
        }

        bool frozen = engine_.feedbackFrozen();
        if (ImGui::Checkbox(trId("Freeze feedback", "optFeedbackFreeze"), &frozen)) {
            engine_.setFeedbackFrozen(frozen);
        }
        ImGui::SetItemTooltip("%s", tr("Holds the feedback pictures where they are. The effects keep drawing the live picture over the held trails. Not saved with the show."));
        ImGui::SameLine();
        if (ImGui::Button(trId("Reset feedback", "optFeedbackReset"))) {
            engine_.resetFeedback();
        }
        ImGui::SetItemTooltip("%s", tr("Clears all feedback pictures and restarts the buffers of shaders. MIDI, OSC and the web interface can do the same."));
    }
}

void App::drawGraphSettings() {
    auto persist = [this]() { saveSettings(settings_); };
    const GraphStats& stats = engine_.graphStats();

    if (ui::section(tr("Render graph"), false)) {
        if (ImGui::Checkbox(trId("Skip passes that only copy", "optGraphOptimizer"), &settings_.graphOptimizer)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("When the master picture needs no colour change, no effect and full level, it is built straight into the output instead of being copied there in an extra pass. With a colour look (LUT) the extra target and the copy back are dropped as well. The picture is bit for bit the same. Turn it off if you suspect a difference."));
        ImGui::TextDisabled(tr("%llu passes and %llu copies skipped in %llu frames."), stats.finalSkipped, stats.copiesSkipped, stats.frames);
        ImGui::SetItemTooltip("%s", tr("Counted since the program started or since the switch was last changed."));
    }
}

void App::drawGpuDiagnostics() {
    auto persist = [this]() { saveSettings(settings_); };
    const Diagnostics& d = engine_.diagnostics();

    if (ui::section(tr("Graphics memory and traffic"))) {
        ImGui::TextUnformatted(tr("Measured by the graphics driver"));
        if (d.driver.measured()) {
            if (d.driver.hasTotal) {
                ImGui::Text(tr("In use by all programs: %.0f of %.0f MB (%.0f MB free)"), megabytes(d.driver.usedBytes()), megabytes(d.driver.totalBytes), megabytes(d.driver.freeBytes));
            } else {
                ImGui::Text(tr("Free: %.0f MB (this driver does not report the total)"), megabytes(d.driver.freeBytes));
            }
            if (d.driver.hasEvictions) {
                ImGui::Text(tr("Moved to system memory by the driver: %d times, %.0f MB (%d in the last 30 seconds)"), static_cast<int>(d.driver.evictionCount), megabytes(d.driver.evictedBytes), static_cast<int>(diagMonitor_->evictions().recentCount()));
            }
            ImGui::TextDisabled("%s", gpudiag::memorySourceName(d.driver.source));
        } else {
            ImGui::TextWrapped("%s", tr("This graphics driver does not report usable video memory numbers (it needs GL_NVX_gpu_memory_info or GL_ATI_meminfo, and software renderers give meaningless values), so only the estimate below exists."));
        }

        ImGui::Spacing();
        ImGui::TextUnformatted(tr("Estimated by NyrexVJ (counted from what it allocated)"));
        ImGui::Text(tr("%.0f MB in total: %.0f MB cannot be released now, %.0f MB belong to clips that are not playing"), megabytes(d.estimateBytes), megabytes(d.residentBytes), megabytes(d.evictableBytes));

        ImGui::Spacing();
        int budgetMb = settings_.gpuMemoryBudgetMb;
        ImGui::SetNextItemWidth(ui::px(220.0f));
        if (ui::dragInt(trId("Memory budget (0 = off)", "optGpuBudget"), &budgetMb, 32.0f, 0, gpudiag::kMaxBudgetMb, "%d MB")) {
            if (budgetMb > 0 && budgetMb < gpudiag::kMinBudgetMb) {
                budgetMb = settings_.gpuMemoryBudgetMb >= gpudiag::kMinBudgetMb ? 0 : gpudiag::kMinBudgetMb;
            }
            settings_.gpuMemoryBudgetMb = std::max(budgetMb, 0);
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("The most graphics memory NyrexVJ should use for clips, scenes and buffers. 0 turns the budget off and nothing changes. The number is an estimate of what NyrexVJ itself allocated; it cannot see other programs such as VRChat."));
        if (settings_.gpuMemoryBudgetMb > 0) {
            const double budgetBytes = static_cast<double>(settings_.gpuMemoryBudgetMb) * static_cast<double>(gpudiag::kMiB);
            char overlay[64];
            std::snprintf(overlay, sizeof(overlay), tr("%.0f of %.0f MB"), megabytes(d.estimateBytes), megabytes(static_cast<unsigned long long>(budgetBytes)));
            const float fill = static_cast<float>(std::min(1.0, static_cast<double>(d.estimateBytes) / budgetBytes));
            const bool over = static_cast<double>(d.estimateBytes) > budgetBytes;
            if (over) {
                ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(1.0f, 0.55f, 0.2f, 1.0f));
            }
            ImGui::ProgressBar(fill, ImVec2(-1.0f, 0.0f), overlay);
            if (over) {
                ImGui::PopStyleColor();
            }
        }
        ImGui::BeginDisabled(!d.driver.measured() && settings_.gpuMemoryReserveMb <= 0);
        faultpoint::pass();
        int reserveMb = settings_.gpuMemoryReserveMb;
        ImGui::SetNextItemWidth(ui::px(220.0f));
        if (ui::dragInt(trId("Keep free for other programs (0 = off)", "optGpuReserve"), &reserveMb, 16.0f, 0, gpudiag::kMaxReserveMb, "%d MB")) {
            settings_.gpuMemoryReserveMb = std::clamp(reserveMb, 0, gpudiag::kMaxReserveMb);
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("NyrexVJ reads the free graphics memory that the driver reports. When less than this is free, for example because VRChat takes a lot, NyrexVJ releases clips that are not playing, as it does over the budget. It needs a driver that reports the free memory."));
        ImGui::EndDisabled();
        ImGui::BeginDisabled(settings_.gpuMemoryBudgetMb <= 0 && settings_.gpuMemoryReserveMb <= 0);
        if (ImGui::Checkbox(trId("Release clips that are not in use when over the budget", "optGpuTrim"), &settings_.gpuMemoryTrim)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("Over the budget, images, videos and 3D scenes that are not playing and were not used for a few seconds are unloaded, the least costly to load again first (prepared videos, then images, then 3D scenes). A clip that plays is never unloaded. An unloaded clip loads again when you launch it, which can take a moment."));
        if (ImGui::Checkbox(trId("Also lower the layer resolution when it is still too much", "optGpuLowerQuality"), &settings_.gpuMemoryLowerQuality)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("If releasing is not enough, NyrexVJ first stops preparing the next clips, then unloads sooner, then draws layers at 75 % (and then 50 %) of the resolution. It steps back up when there is room again."));
        ImGui::EndDisabled();
        if (settings_.gpuMemoryBudgetMb > 0 || settings_.gpuMemoryReserveMb > 0) {
            ImGui::TextDisabled(tr("Released because of the budget: %d, %.0f MB. Pressure step %d of %d."), static_cast<int>(d.releasedCount), megabytes(d.releasedBytes), d.pressureLevel, gpudiag::kMaxPressureLevel);
        }

        ImGui::Spacing();
        ImGui::Text(tr("Video and live source upload: %.1f MB/s now, %.1f MB/s at most in the last 10 seconds, %.2f GB since the start"), d.uploadBytesPerSecond / static_cast<double>(gpudiag::kMiB), d.uploadPeakBytesPerSecond / static_cast<double>(gpudiag::kMiB), static_cast<double>(d.uploadTotalBytes) / (1024.0 * 1024.0 * 1024.0));
        ImGui::SetItemTooltip("%s", tr("Counts the picture data NyrexVJ hands to the graphics driver for videos and live sources. Images and models are loaded once and are not counted."));

        const gpudiag::WindowStats& window = diagMonitor_->window();
        if (diagMonitor_->percentilesReliable()) {
            ImGui::Text(tr("Last minute: slowest 5 %% %.1f ms, slowest 1 %% %.1f ms, late frames %d, dropped frames %d"), diagMonitor_->p95(), diagMonitor_->p99(), static_cast<int>(diagMonitor_->watch().lateRecent()), static_cast<int>(diagMonitor_->watch().droppedRecent()));
            ImGui::SetItemTooltip("%s", tr("A frame is late when it takes more than 1.5 times the budget. Dropped counts the frames that were missed: a frame of 3 times the budget misses 2."));
            (void)window;
        }
    }

    if (ui::section(tr("Warnings"))) {
        const std::vector<gpudiag::Warning>& active = diagMonitor_->tracker().active();
        if (active.empty()) {
            ImGui::TextDisabled("%s", tr("No warnings."));
        }
        for (const gpudiag::Warning& warning : active) {
            ImGui::TextColored(severityColor(warning.severity), "%s", describe(warning, d).c_str());
        }
        if (ImGui::Checkbox(trId("Show warnings in the status bar", "optDiagWarnings"), &settings_.diagWarnings)) {
            persist();
        }
        if (ImGui::TreeNode(tr("Warning limits"))) {
            ImGui::SetNextItemWidth(ui::px(220.0f));
            if (ui::sliderInt(tr("Slow frame limit (slowest 1 %)"), &settings_.diagP99Percent, 110, 400, (std::string("%d %% ") + tr("of the frame budget")).c_str())) {
                persist();
            }
            ImGui::SetNextItemWidth(ui::px(220.0f));
            if (ui::sliderInt(tr("Dropped frames per minute from"), &settings_.diagDroppedPerMinute, 1, 120)) {
                persist();
            }
            ImGui::SetNextItemWidth(ui::px(220.0f));
            if (ui::sliderInt(tr("Memory budget used from"), &settings_.diagMemoryPercent, 50, 99, "%d %%")) {
                persist();
            }
            ImGui::TreePop();
        }
    }
}

}
