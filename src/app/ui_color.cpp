#include "app/app.hpp"

#include "app/ui_common.hpp"
#include "core/color_lut.hpp"
#include "core/color_model.hpp"
#include "core/linear_compose.hpp"
#include "core/utf.hpp"
#include "platform/platform.hpp"

#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>
#include <utility>

namespace nvj {

namespace {

const ImVec4 kColorWarn(1.0f, 0.65f, 0.2f, 1.0f);

}

void App::applyColorSettings() {
    std::optional<HdrToSdr> hdr;
    if (settings_.hdrToSdr) {
        HdrToSdr params;
        params.referenceWhite = settings_.hdrWhiteNits;
        params.peak = settings_.hdrPeakNits;
        params.mapper = toneMapperFromName(settings_.hdrTone, ToneMapper::Shoulder);
        params.followMetadata = settings_.hdrPeakAuto;
        hdr = sanitized(params);
    }
    engine_.setHdrToSdr(hdr);

    LinearCompose linear;
    linear.enabled = settings_.linearCompose;
    linear.tone = linearToneFromName(settings_.linearTone, LinearTone::Clip);
    linear.peak = settings_.linearPeak;
    engine_.setLinearCompose(linear);
    engine_.setDeepCompose(settings_.deepCompose);
    engine_.setColorDither(settings_.colorDither);

    const std::string key = std::string(settings_.colorStage ? "1" : "0") + "|" + settings_.colorLut;
    if (key != colorApplied_) {
        colorApplied_ = key;
        colorLut_ = CubeLut{};
        colorLutError_.clear();
        const CubeLut* lut = nullptr;
        if (settings_.colorStage && !settings_.colorLut.empty()) {
            if (!safeCubeName(settings_.colorLut)) {
                colorLutError_ = "the file name is not allowed";
            } else {
                CubeParse parsed = loadCubeFile(lutDirectory() / utf::toPath(settings_.colorLut));
                if (parsed.ok) {
                    colorLut_ = std::move(parsed.lut);
                    lut = &colorLut_;
                } else {
                    colorLutError_ = trMessage(parsed.error);
                    if (parsed.line > 0) {
                        char text[400];
                        std::snprintf(text, sizeof(text), tr("Error on line %d: %s"), parsed.line, colorLutError_.c_str());
                        colorLutError_ = text;
                    }
                }
            }
        }
        engine_.setColorStage(settings_.colorStage, lut, settings_.colorLutStrength);
        return;
    }
    engine_.setColorStrength(settings_.colorLutStrength);
}

void App::drawColorSettings() {
    auto persist = [this]() { saveSettings(settings_); };

    if (ui::section(tr("Colour"))) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Layers, mixing and the main picture are 8 bit and use the sRGB look. The tools below change the picture only when you switch them on, the default show looks exactly as before."));
        ImGui::PopTextWrapPos();

        if (ImGui::Checkbox(trId("Colour stage with LUT (experimental)", "optColorStage"), &settings_.colorStage)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("Runs one extra pass over the finished picture. It costs one more picture of graphics memory and a little graphics time. Turn it off and the picture is untouched."));

        if (settings_.colorStage) {
            const std::filesystem::path directory = lutDirectory();
            if (colorLutFiles_.empty() || ImGui::IsWindowAppearing()) {
                colorLutFiles_ = listCubeFiles(directory);
            }
            const char* preview = settings_.colorLut.empty() ? tr("No LUT") : settings_.colorLut.c_str();
            ImGui::SetNextItemWidth(ui::px(260.0f));
            if (ui::beginCombo(trId("LUT file", "optColorLut"), preview)) {
                if (ImGui::Selectable(tr("No LUT"), settings_.colorLut.empty())) {
                    settings_.colorLut.clear();
                    persist();
                }
                for (const std::string& name : colorLutFiles_) {
                    if (ImGui::Selectable(name.c_str(), name == settings_.colorLut)) {
                        settings_.colorLut = name;
                        persist();
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::SetItemTooltip("%s", tr("Only .cube files with a 3D table are read, from 2 to 65 points per side. 1D tables are not supported."));
            if (ImGui::SmallButton(tr("Open LUT folder"))) {
                std::error_code error;
                std::filesystem::create_directories(directory, error);
                platform::openFolder(directory.string());
            }
            ImGui::SameLine();
            if (ImGui::SmallButton(tr("Refresh list"))) {
                colorLutFiles_ = listCubeFiles(directory);
            }
            float strength = settings_.colorLutStrength;
            ImGui::SetNextItemWidth(ui::px(220.0f));
            if (ui::sliderFloat(trId("LUT strength", "optColorLutStrength"), &strength, 0.0f, 1.0f, "%.2f")) {
                settings_.colorLutStrength = std::clamp(strength, 0.0f, 1.0f);
            }
            if (ui::editCommitted()) {
                persist();
            }
            ImGui::SetItemTooltip("%s", tr("0 leaves the picture as it is, 1 applies the LUT completely."));
            if (ImGui::Checkbox(trId("Dither the LUT output", "optColorDither"), &settings_.colorDither)) {
                persist();
            }
            ImGui::SetItemTooltip("%s", tr("Adds a fixed fine pattern when the LUT result is reduced to 8 bit, so smooth gradients show less banding. Values that are already exact 8 bit levels stay as they are. Off by default."));

            const Engine::ColorStageStatus& status = engine_.colorStageStatus();
            if (!colorLutError_.empty()) {
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextColored(kColorWarn, "%s: %s", tr("The LUT could not be loaded"), trMessage(colorLutError_).c_str());
                ImGui::PopTextWrapPos();
            } else if (!status.error.empty()) {
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextColored(kColorWarn, "%s: %s", tr("Colour stage unavailable"), trMessage(status.error).c_str());
                ImGui::PopTextWrapPos();
            } else if (status.lutLoaded) {
                ImGui::TextDisabled("%s: %d x %d x %d, %s", tr("LUT loaded"), status.lutSize, status.lutSize, status.lutSize, status.active ? tr("active") : tr("strength is 0"));
            } else {
                ImGui::TextDisabled("%s", tr("No LUT chosen, the picture is not changed."));
            }
            ImGui::TextDisabled("%s: %.1f MB", tr("Extra graphics memory"), static_cast<double>(engine_.colorStageBytes()) / (1024.0 * 1024.0));
        }

        ImGui::Spacing();
        if (ImGui::Checkbox(trId("Tone map HDR videos to SDR", "optHdrToSdr"), &settings_.hdrToSdr)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("Videos marked as HDR (PQ or HLG) are turned into the normal SDR picture while the graphics card converts their colours. Without it they appear flat and grey. It works only while Convert video colours on the graphics card is on, videos that the processor converts are not changed. HAP videos are not affected."));
        if (settings_.hdrToSdr) {
            int white = settings_.hdrWhiteNits;
            ImGui::SetNextItemWidth(ui::px(220.0f));
            if (ui::sliderInt(trId("Reference white (nits)", "optHdrWhite"), &white, 80, 400)) {
                settings_.hdrWhiteNits = white;
            }
            if (ui::editCommitted()) {
                persist();
            }
            ImGui::SetItemTooltip("%s", tr("How bright normal white is inside the HDR video. 203 is the usual value."));
            int peak = settings_.hdrPeakNits;
            ImGui::SetNextItemWidth(ui::px(220.0f));
            if (ui::sliderInt(trId("Video peak (nits)", "optHdrPeak"), &peak, 400, 4000)) {
                settings_.hdrPeakNits = peak;
            }
            if (ui::editCommitted()) {
                persist();
            }
            ImGui::SetItemTooltip("%s", tr("The brightest value the video was mastered for. This is where the tone mapping reaches white."));
            if (ImGui::Checkbox(trId("Take peak and primaries from the video file", "optHdrPeakAuto"), &settings_.hdrPeakAuto)) {
                persist();
            }
            ImGui::SetItemTooltip("%s", tr("Reads the brightest value (MaxCLL, or the mastering display if there is none) and the colour primaries that the video file declares, and uses them instead of Video peak for that video. A video without these values still uses the setting. A declared peak below 400 nits is raised to 400. Off keeps the picture exactly as it was."));
            const ToneMapper current = toneMapperFromName(settings_.hdrTone, ToneMapper::Shoulder);
            ImGui::SetNextItemWidth(ui::px(220.0f));
            if (ui::beginCombo(trId("Tone mapping", "optHdrTone"), tr(toneMapperLabel(current)))) {
                for (int i = 0; i < kToneMapperCount; ++i) {
                    const ToneMapper mapper = static_cast<ToneMapper>(i);
                    if (ImGui::Selectable(tr(toneMapperLabel(mapper)), mapper == current)) {
                        settings_.hdrTone = toneMapperName(mapper);
                        persist();
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::SetItemTooltip("%s", tr("Soft shoulder keeps normal brightness untouched and rolls off only the brightest parts. Filmic gives a stronger contrast."));
        }

        ImGui::Spacing();
        if (ImGui::Checkbox(trId("16 bit per channel composition", "optDeepCompose"), &settings_.deepCompose)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("Layers, groups, buses, fades and the finished picture for the outputs are kept in 16 bit float instead of 8 bit. Soft fades and dark gradients show less banding, and an output with 10 bit turned on gets the deeper picture. It needs twice the graphics memory for these pictures."));
        if (ImGui::Checkbox(trId("Linear light composition (experimental)", "optLinearCompose"), &settings_.linearCompose)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("Blends the layers in linear light with 16 bit float instead of on the 8 bit sRGB values. Fades, overlaps and the modes Add, Screen and Multiply then follow the real light, and values above white are kept until the picture is made. It costs two more pictures of graphics memory and some graphics time. Turn it off and nothing is allocated and the picture is exactly as before."));
        if (settings_.linearCompose) {
            const LinearTone currentTone = linearToneFromName(settings_.linearTone, LinearTone::Clip);
            ImGui::SetNextItemWidth(ui::px(220.0f));
            if (ui::beginCombo(trId("Values above white", "optLinearTone"), tr(linearToneLabel(currentTone)))) {
                for (int i = 0; i < kLinearToneCount; ++i) {
                    const LinearTone tone = static_cast<LinearTone>(i);
                    if (ImGui::Selectable(tr(linearToneLabel(tone)), tone == currentTone)) {
                        settings_.linearTone = linearToneName(tone);
                        persist();
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::SetItemTooltip("%s", tr("Clip cuts everything above white, which looks like the normal picture. Soft shoulder and Filmic bring values above white back into the range before the picture is made."));
            if (currentTone != LinearTone::Clip) {
                float peak = settings_.linearPeak;
                ImGui::SetNextItemWidth(ui::px(220.0f));
                if (ui::sliderFloat(trId("White point (times white)", "optLinearPeak"), &peak, static_cast<float>(kLinearPeakMin), static_cast<float>(kLinearPeakMax), "%.1f")) {
                    settings_.linearPeak = std::clamp(peak, static_cast<float>(kLinearPeakMin), static_cast<float>(kLinearPeakMax));
                }
                if (ui::editCommitted()) {
                    persist();
                }
                ImGui::SetItemTooltip("%s", tr("The brightness, in times normal white, that the tone mapping brings down to white."));
            }
            const Engine::LinearComposeStatus& linearStatus = engine_.linearComposeStatus();
            if (!linearStatus.error.empty()) {
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextColored(kColorWarn, "%s: %s", tr("Linear light composition unavailable"), trMessage(linearStatus.error).c_str());
                ImGui::PopTextWrapPos();
            } else {
                ImGui::TextDisabled("%s: %llu, %s: %llu", tr("Pictures in linear light"), linearStatus.framesLinear, tr("on the normal path"), linearStatus.framesFallback);
                ImGui::SetItemTooltip("%s", tr("The normal path is used while the crossfader, groups or buses are mixing, and while a route needs a picture from the middle of the layer stack."));
            }
            ImGui::TextDisabled("%s: %.1f MB", tr("Extra graphics memory"), static_cast<double>(engine_.linearBytes()) / (1024.0 * 1024.0));
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled("%s", tr("Layer effects and the mixer stay on the 8 bit path. The modes from Subtract upward are computed on values between 0 and 1."));
            ImGui::PopTextWrapPos();
        }

        const FramebufferDepth depth = engine_.outputDepth();
        ImGui::TextDisabled("%s: %s", tr("Main picture format"), depth.ok ? describeDepth(depth).c_str() : tr("unknown"));
        ImGui::SetItemTooltip("%s", tr("What the graphics card really reports for the main picture. Single output windows can ask for 10 bits per channel and send PQ or HLG, see Settings, Output."));
    }
}

}
