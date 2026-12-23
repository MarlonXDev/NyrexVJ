#include "app/app.hpp"

#include "app/ui_common.hpp"
#include "platform/platform.hpp"
#include "scene3d/geometry_graph.hpp"

#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <vector>

namespace nvj {

namespace {

const char* qualityLabel(int mode) {
    switch (mode) {
    case QualityBalanced:
        return tr("Balanced (75 %)");
    case QualityPerformance:
        return tr("Performance (50 %)");
    case QualityAuto:
        return tr("Automatic");
    default:
        return tr("Full quality");
    }
}

}

void App::drawMeasuredSection() {
    const double budget = budgetMilliseconds(settings_.perfBudgetFps);
    if (ImGui::BeginTable("##perf", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("##name", ImGuiTableColumnFlags_WidthStretch, 1.6f);
        ImGui::TableSetupColumn(tr("Average"));
        ImGui::TableSetupColumn(tr("Slowest 5%"));
        ImGui::TableSetupColumn(tr("Slowest 1%"));
        ImGui::TableSetupColumn(tr("Worst"));
        ImGui::TableHeadersRow();
        const auto row = [&](const char* name, const FrameSummary& summary, bool available) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(name);
            const double values[4] = {summary.avg, summary.p95, summary.p99, summary.max};
            for (int i = 0; i < 4; ++i) {
                ImGui::TableSetColumnIndex(i + 1);
                if (!available) {
                    ImGui::TextDisabled("-");
                } else if (values[i] > budget) {
                    ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.2f, 1.0f), "%.1f ms", values[i]);
                } else {
                    ImGui::Text("%.1f ms", values[i]);
                }
            }
        };
        row(tr("Frame interval"), perfFrameSummary_, perfFrameSummary_.count > 0);
        row(tr("CPU work"), perfCpuSummary_, perfCpuSummary_.count > 0);
        row(tr("GPU"), perfGpuSummary_, engine_.gpuTimingAvailable() && perfGpuSummary_.count > 0);
        ImGui::EndTable();
    }
    if (!engine_.gpuTimingAvailable()) {
        ImGui::TextDisabled("%s", tr("GPU timing is not available on this graphics card."));
    }
    const double within = 1.0 - perfFrame_.overBudgetFraction(budget * 1.1);
    char overlay[48];
    std::snprintf(overlay, sizeof(overlay), "%.0f %%", within * 100.0);
    ui::rowLabel(tr("Frames within budget"));
    ImGui::ProgressBar(static_cast<float>(within), ImVec2(ui::rowFieldWidth(), 0.0f), overlay);
    const std::vector<float> history = perfFrame_.ordered();
    if (!history.empty()) {
        ImGui::PlotLines("##frametimes", history.data(), static_cast<int>(history.size()), 0, nullptr, 0.0f, static_cast<float>(budget * 3.0), ImVec2(-1.0f, ui::px(70.0f)));
    }
    if (perfFrameSummary_.count > 0 && perfFrameSummary_.p95 > budget * 1.1) {
        ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.2f, 1.0f), "%s", tr("Over budget. Use fewer layers or effects, or a lower resolution."));
    }
    if (ImGui::Button(trId("Restart measurement", "optPerfReset"))) {
        perfFrame_.clear();
        perfCpu_.clear();
        perfGpu_.clear();
        perfFrameSummary_ = FrameSummary{};
        perfCpuSummary_ = FrameSummary{};
        perfGpuSummary_ = FrameSummary{};
        diagMonitor_->reset();
    }
}

void App::drawMemorySection() {
    const GpuMemory memory = engine_.gpuMemory();
    const auto megabytes = [](unsigned long long bytes) { return static_cast<double>(bytes) / (1024.0 * 1024.0); };
    ImGui::Text("%s: %.0f MB", tr("GPU memory (estimate)"), megabytes(memory.total()));
    if (ImGui::BeginItemTooltip()) {
        ImGui::Text("%s: %.1f MB", tr("Render targets"), megabytes(memory.targets));
        ImGui::Text("%s: %.1f MB", tr("Feedback buffers"), megabytes(memory.feedback));
        ImGui::Text("%s: %.1f MB", tr("Thumbnails"), megabytes(memory.thumbnails));
        ImGui::Text("%s: %.1f MB", tr("3D depth buffers"), megabytes(memory.sceneDepth));
        ImGui::Text("%s: %.1f MB", tr("3D geometry and textures"), megabytes(memory.sceneGeometry));
        ImGui::Text("%s: %.1f MB", tr("Images and videos"), megabytes(memory.media));
        ImGui::Text("%s: %.1f MB", tr("Shader buffers"), megabytes(memory.shaderBuffers));
        ImGui::Text("%s: %.1f MB", tr("Text and particles"), megabytes(memory.generators));
        ImGui::EndTooltip();
    }
    ImGui::Text("%s: %.1f MB", tr("Video memory"), megabytes(memory.video.total()));
    if (ImGui::BeginItemTooltip()) {
        ImGui::Text("%s: %.1f MB", tr("Pictures"), megabytes(memory.video.output));
        ImGui::Text("%s: %.1f MB", tr("Colour planes"), megabytes(memory.video.planes));
        ImGui::Text("%s: %.1f MB", tr("Compressed (HAP)"), megabytes(memory.video.compressed));
        ImGui::Text("%s: %.1f MB", tr("Upload buffers"), megabytes(memory.video.staging));
        ImGui::EndTooltip();
    }
    ImGui::Text("%s: %.0f MB", tr("Program memory"), static_cast<double>(platform::processMemoryBytes()) / (1024.0 * 1024.0));
    ImGui::Text("%s: %d", tr("3D scenes loaded"), engine_.loadedSceneCount());
}

void App::drawParticleSection() {
    auto persist = [this]() { saveSettings(settings_); };
    int limit = settings_.particleLimit;
    if (ui::sliderInt(trId("Particle limit per layer", "optParticleLimit"), &limit, particles::kMinLimit, particles::kHardMaxParticles, "%d", ImGuiSliderFlags_Logarithmic)) {
        settings_.particleLimit = particles::clampLimit(limit);
        engine_.setParticleLimit(settings_.particleLimit);
    }
    if (ui::editCommitted()) {
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("No particle clip ever has more particles alive than this. Each particle costs 24 bytes of graphics memory. When the limit is reached, newer particles are dropped and the picture stays smooth."));
    if (ImGui::Checkbox(trId("Experimental GPU particles", "optGpuParticles"), &settings_.gpuParticles)) {
        engine_.setGpuParticles(settings_.gpuParticles, settings_.gpuParticleBudgetMb);
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("Lets particle clips that ask for it run on the graphics card with up to a million particles. If the card cannot do it, or the memory budget is used up, the clip runs on the processor with fewer particles. Off until it has been tried on a real graphics card."));
    ImGui::BeginDisabled(!settings_.gpuParticles);
    int budget = settings_.gpuParticleBudgetMb;
    if (ui::sliderInt(trId("Graphics memory for GPU particles", "optGpuParticleBudget"), &budget, gpuparticles::kMinBudgetMb, gpuparticles::kMaxBudgetMb, "%d MB", ImGuiSliderFlags_Logarithmic)) {
        settings_.gpuParticleBudgetMb = gpuparticles::clampBudgetMb(budget);
        engine_.setGpuParticles(settings_.gpuParticles, settings_.gpuParticleBudgetMb);
    }
    if (ui::editCommitted()) {
        persist();
    }
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("%s", tr("All GPU particle clips together never use more than this. Each particle costs 64 bytes, so 64 MB hold about a million particles. A clip that does not fit runs on the processor instead."));
    if (settings_.gpuParticles) {
        ImGui::TextDisabled(tr("In use now: %.1f MB of %d MB"), static_cast<double>(engine_.gpuParticleBytes()) / (1024.0 * 1024.0), engine_.gpuParticleBudgetMb());
    }
    if (ImGui::Checkbox(trId("Show text and particle clips in the library", "optGeneratorClips"), &settings_.generatorClips)) {
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("Turn this off if you never use them. The change applies the next time NyrexVJ starts."));
}

void App::drawSceneSwitches() {
    if (ImGui::Checkbox(trId("Music moves 3D materials", "optSceneMaterialBindings"), &settings_.sceneMaterialBindings)) {
        engine_.setSceneMaterialBindings(settings_.sceneMaterialBindings);
        saveSettings(settings_);
    }
    ImGui::SetItemTooltip("%s", tr("When off, the colour, roughness, texture shift and surface bindings of 3D scenes are ignored. Size, glow, twist, lift, light and zoom still follow the music."));
    if (ImGui::Checkbox(trId("Camera moves in 3D scenes", "optSceneCameraMoves"), &settings_.sceneCameraMoves)) {
        engine_.setSceneCameraMoves(settings_.sceneCameraMoves);
        saveSettings(settings_);
    }
    ImGui::SetItemTooltip("%s", tr("When off, 3D scenes keep the old camera: no glide between cameras, no look-at offset, no roll, no shot lengths, and the camera bindings and the layer camera controls are ignored. Cuts and zoom work as before."));
    if (ImGui::Checkbox(trId("Shared 3D worlds", "optSceneWorlds"), &settings_.sceneWorlds)) {
        engine_.setSceneWorlds(settings_.sceneWorlds);
        saveSettings(settings_);
    }
    ImGui::SetItemTooltip("%s", tr("When off, every 3D layer draws its own scene with its own depth buffer, whatever world the layers are set to. Turn this off if shared worlds cost too much on your graphics card."));
    if (ImGui::Checkbox(trId("Geometry graphs", "optSceneGeometryGraphs"), &settings_.sceneGeometryGraphs)) {
        setGeometryGraphsEnabled(settings_.sceneGeometryGraphs);
        saveSettings(settings_);
    }
    ImGui::SetItemTooltip("%s", tr("When off, objects that use a geometry graph are left out of 3D scenes that load from now on. Scenes without a geometry graph are not affected."));
}

void App::drawPerformancePage() {
    auto persist = [this]() { saveSettings(settings_); };
    const double budget = budgetMilliseconds(settings_.perfBudgetFps);

    if (ui::section(tr("Frame rate"))) {
        drawFrameRateLimit();
        if (ImGui::Checkbox(trId("Sync to display refresh (VSync)", "optVsync"), &settings_.vsync)) {
            persist();
        }
        if (platform::gpuPreferenceSupported()) {
            if (!gpuPreferenceRead_) {
                gpuPreferenceHigh_ = platform::gpuPreferenceHigh();
                gpuPreferenceRead_ = true;
            }
            if (ImGui::Checkbox(trId("Use the strong graphics card on laptops", "optGpuHigh"), &gpuPreferenceHigh_)) {
                if (platform::setGpuPreferenceHigh(gpuPreferenceHigh_)) {
                    toast(tr("Takes effect after a restart of NyrexVJ"));
                } else {
                    gpuPreferenceHigh_ = platform::gpuPreferenceHigh();
                    warn(tr("Windows did not accept the setting"));
                }
            }
            ImGui::SetItemTooltip("%s", tr("Asks Windows to use the strong graphics card. Takes effect after a restart."));
        }
    }

    if (ui::section(tr("Render quality"))) {
        if (ui::beginCombo(trId("Layer resolution", "optQuality"), qualityLabel(settings_.renderQuality))) {
            for (int mode = 0; mode < QualityModeCount; ++mode) {
                if (ImGui::Selectable(qualityLabel(mode), settings_.renderQuality == mode)) {
                    settings_.renderQuality = mode;
                    persist();
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Layers and their effects are drawn at a lower resolution and scaled up when they are mixed. Master effects and every output stay at full resolution. Full quality changes nothing."));
        if (settings_.renderQuality == QualityAuto) {
            ImGui::TextWrapped("%s", tr("Automatic lowers the resolution in small steps only while a frame takes longer than the budget, and raises it again when there is room."));
        }
        if (engine_.layerScale() < 0.999f) {
            ImGui::TextDisabled(tr("Layers are drawn at %d × %d (%d %%)"), engine_.layerWidth(), engine_.layerHeight(), static_cast<int>(engine_.layerScale() * 100.0f + 0.5f));
        }
    }

    if (ui::section(tr("Frame budget"))) {
        static const int kBudgets[] = {30, 45, 60, 90, 120, 144};
        char current[48];
        std::snprintf(current, sizeof(current), "%d FPS  (%.1f ms)", settings_.perfBudgetFps, budget);
        if (ui::beginCombo(trId("Target frame rate", "optBudget"), current)) {
            for (const int fps : kBudgets) {
                char label[48];
                std::snprintf(label, sizeof(label), "%d FPS  (%.1f ms)", fps, budgetMilliseconds(fps));
                if (ImGui::Selectable(label, settings_.perfBudgetFps == fps)) {
                    settings_.perfBudgetFps = fps;
                    persist();
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("The budget is the time one frame may take. Frames above it count as too slow."));
        if (ImGui::Checkbox(trId("Show timings in the status bar", "optTimings"), &settings_.showTimings)) {
            persist();
        }
        if (ImGui::Checkbox(trId("Show CPU and memory in the status bar", "optHardware"), &settings_.showHardware)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("Processor and memory use of NyrexVJ."));
    }

    if (ui::section(tr("Measured"))) {
        drawMeasuredSection();
    }
    drawPassProfiler();

    if (ui::section(tr("Memory"))) {
        drawMemorySection();
    }
    drawGpuDiagnostics();

    if (ui::section(tr("Output and memory watch"))) {
        if (ImGui::Checkbox(trId("Watch the output picture", "optOutputWatch"), &settings_.outputWatch)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("Looks at a small copy of the output picture ten times a second and tells you when it stays black without a blackout, the master fader or an empty deck, or when it stops changing while moving clips play. It only reports and never changes the show. A black video, a shader that stands still or a video that ended on its last frame can raise a false alarm. Off by default."));
        if (ImGui::Checkbox(trId("Warn when memory runs low", "optMemoryWatch"), &settings_.memoryWatch)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("Checks the free memory of the computer every two seconds and reports when it runs low. It only reports and never closes anything. Off by default."));
    }

    if (ui::section(tr("Graphics driver"), false)) {
        if (ImGui::Checkbox(trId("Detect graphics driver resets", "optGpuReset"), &settings_.gpuResetDetection)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("Asks the graphics driver to report a reset, for example a Windows driver timeout. After a reset NyrexVJ saves the show and restarts itself. Off by default, because it changes how the driver creates its context. Applies the next time NyrexVJ starts."));
        if (gpuHealth_.active()) {
            ImGui::TextDisabled("%s", tr("Detection is active in this run."));
        } else if (settings_.gpuResetDetection) {
            ImGui::TextDisabled("%s", tr("Detection is not active in this run. Restart NyrexVJ, and read the log if it stays off."));
        }
    }

    if (ui::section(tr("Text and particles"), false)) {
        drawParticleSection();
    }
    if (ui::section(tr("3D scenes"), false)) {
        drawSceneQualitySettings();
        drawSceneSwitches();
    }
    drawFeedbackSettings();
    drawGraphSettings();

    if (ui::section(tr("Render load"), false)) {
        const RenderCost cost = estimateRenderCost(engine_.comp);
        ImGui::Text("%s: %d", tr("Layers on air"), cost.layers());
        ImGui::Text("%s: %d", tr("Effect passes"), cost.layerEffects + cost.masterEffects);
        ImGui::Text("%s: %d", tr("Render passes per frame"), cost.total());
    }
}

void App::drawVideoPage() {
    drawVideoSettings();
    drawFfmpegSection();
    drawConversionSettings();
    drawProxySection();
    drawColorSettings();
    drawFlowSettings();
    drawPersonSettings();
    drawDepthSettings();
    drawVideoMonitor();
}

}
