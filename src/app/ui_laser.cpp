#include "app/app.hpp"

#include "app/ui_common.hpp"
#include "core/log.hpp"
#include "scene3d/scene_pack.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>

namespace nvj {

namespace {

const char* laserStopText(LaserStop reason) {
    switch (reason) {
    case LaserStop::EmergencyStop:
        return tr("Emergency stop. The laser stays off until you arm it again.");
    case LaserStop::ConnectionLost:
        return tr("Connection lost. The laser stays off until you arm it again.");
    default:
        return "";
    }
}

}

void App::updateLaser(double now) {
    const LaserDacKind kind = laserDacKindFromName(settings_.laserDac);
    laserOut_.configure(kind, kind == LaserDacKind::None ? std::string() : settings_.laserDacId);
    if (kind == LaserDacKind::None || settings_.laserDacId.empty()) {
        laserArmed_ = false;
    }
    laserOut_.setArmed(laserArmed_);
    if (laserArmed_ && !laserOut_.armed()) {
        laserArmed_ = false;
        laserOut_.setArmed(false);
        warn(laserStopText(laserOut_.stoppedBy()), "laser");
    }
    laserOut_.setDark(engine_.blackout || engine_.holdOutput);
    const bool recording = laserRecordUntil_ > 0.0;
    const bool needed = laserOpen_ || laserArmed_ || recording;
    if (!needed) {
        laserSampler_.release();
        return;
    }
    const laser::Settings s = laser::sanitised(settings_.laser);
    if (now - laserFrameAt_ < 1.0 / static_cast<double>(s.fps)) {
        return;
    }
    laserFrameAt_ = now;
    std::vector<laser::Path> paths;
    if (s.source == laser::Source::Shape) {
        paths = laser::shapePaths(s.shape, engine_.time(), s);
    } else if (laserSampler_.capture(engine_.outputTexture(), engine_.width(), engine_.height(), s.pictureWidth, now) && laserSampler_.ready()) {
        paths = laser::picturePaths(laserSampler_.plane(), laserSampler_.planeWidth(), laserSampler_.planeHeight(), s);
    }
    const laser::Frame frame = laser::place(laser::scan(paths, s), s, engine_.blackout || engine_.holdOutput);
    laserPreview_ = frame;
    laserOut_.setPointRate(s.pps);
    laserOut_.submit(frame);
    if (recording) {
        laserRecording_.push_back(frame);
        if (now >= laserRecordUntil_ || laserRecording_.size() >= 3000) {
            laserRecordUntil_ = 0.0;
            const std::filesystem::path folder = std::filesystem::path(userDataDir()) / "exports";
            std::error_code ec;
            std::filesystem::create_directories(folder, ec);
            char name[64];
            std::snprintf(name, sizeof(name), "laser-%lld.ild", static_cast<long long>(std::time(nullptr)));
            const std::filesystem::path file = folder / name;
            const std::vector<std::uint8_t> data = laser::ildaFile(laserRecording_, "NyrexVJ");
            std::ofstream out(file, std::ios::binary);
            out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
            laserMessage_ = out ? std::string(tr("Saved")) + " " + pathToUtf8(file) : std::string(tr("The ILDA file could not be written"));
            logLine("Laser: " + laserMessage_);
            laserRecording_.clear();
        }
    }
}

void App::drawLaserWindow() {
    laserHelios_.look(laserOpen_);
    if (!laserOpen_) {
        return;
    }
    ui::setNextWindowSize(ImVec2(560.0f, 760.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin(trId("Laser output", "laserWindow"), &laserOpen_)) {
        ImGui::End();
        return;
    }
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("Turns the picture or a shape into laser points and sends them to an Ether Dream or a Helios DAC. Lasers can hurt eyes: keep the beams above the audience unless the projector and the show are approved for audience scanning."));
    ImGui::PopTextWrapPos();
    laser::Settings& s = settings_.laser;

    if (!laserFinder_.running()) {
        std::string error;
        if (!laserFinder_.start(laser::kEtherDreamBroadcastPort, error)) {
            laserMessage_ = trMessage(error);
        }
    }
    std::vector<LaserDacInfo> dacs = laserFinder_.found();
    std::string heliosError;
    const std::vector<LaserDacInfo> helios = laserHelios_.found(heliosError);
    dacs.insert(dacs.end(), helios.begin(), helios.end());
    std::string current = tr("No DAC");
    if (!settings_.laserDac.empty() && !settings_.laserDacId.empty()) {
        current = std::string(laserDacKindFromName(settings_.laserDac) == LaserDacKind::Helios ? "Helios " : "Ether Dream ") + settings_.laserDacId;
        for (const LaserDacInfo& dac : dacs) {
            if (dac.id == settings_.laserDacId && laserDacKindName(dac.kind) == settings_.laserDac) {
                current = dac.name;
            }
        }
    }
    ImGui::SetNextItemWidth(ui::px(320.0f));
    if (ui::beginCombo(tr("DAC"), current.c_str())) {
        if (ImGui::Selectable(tr("No DAC"), settings_.laserDac.empty())) {
            settings_.laserDac.clear();
            settings_.laserDacId.clear();
            laserArmed_ = false;
        }
        for (const LaserDacInfo& dac : dacs) {
            if (ImGui::Selectable(dac.name.c_str(), dac.id == settings_.laserDacId)) {
                settings_.laserDac = laserDacKindName(dac.kind);
                settings_.laserDacId = dac.id;
                laserArmed_ = false;
            }
        }
        if (dacs.empty()) {
            ImGui::TextDisabled("%s", tr("No DAC found"));
        }
        ImGui::EndCombo();
    }
    char address[64];
    std::snprintf(address, sizeof(address), "%s", settings_.laserDac == "etherdream" ? settings_.laserDacId.c_str() : "");
    ImGui::SetNextItemWidth(ui::px(200.0f));
    if (ImGui::InputTextWithHint(trId("Ether Dream address", "laserAddress"), "192.168.1.50", address, sizeof(address), ImGuiInputTextFlags_EnterReturnsTrue)) {
        settings_.laserDac = address[0] != '\0' ? "etherdream" : "";
        settings_.laserDacId = address;
        laserArmed_ = false;
    }
    ImGui::SetItemTooltip("%s", tr("Type the address when the Ether Dream is in another network and does not show up in the list."));
    if (!heliosError.empty()) {
        ImGui::TextDisabled("%s %s", tr("Helios:"), trMessage(heliosError).c_str());
    }

    const LaserOutputStatus status = laserOut_.status();
    const bool haveDac = !settings_.laserDac.empty() && !settings_.laserDacId.empty();
    ImGui::BeginDisabled(!haveDac || (!laserArmed_ && !status.connected));
    if (!laserArmed_) {
        if (ImGui::Button(tr("Arm the laser"))) {
            laserArmed_ = true;
            if (warningTopic_ == "laser") {
                warningText_.clear();
            }
        }
    } else {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.12f, 0.1f, 1.0f));
        if (ImGui::Button(tr("Stop the laser"))) {
            laserArmed_ = false;
        }
        ImGui::PopStyleColor();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::TextDisabled("%s", tr("The laser is never armed when NyrexVJ starts."));
    if (haveDac) {
        const LaserStop stopped = status.lightEngine == kEtherDreamEmergencyStop ? LaserStop::EmergencyStop : laserOut_.stoppedBy();
        if (!laserArmed_ && stopped != LaserStop::None) {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s", laserStopText(stopped));
            ImGui::PopTextWrapPos();
        }
        if (!status.error.empty()) {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s", trParts(status.error).c_str());
            ImGui::PopTextWrapPos();
        } else if (status.connected) {
            ImGui::TextDisabled("%s, %s %d / %d, %llu %s", status.playing ? tr("Playing") : tr("Connected"), tr("Buffer"), status.bufferFullness, status.bufferCapacity, status.frames, tr("frames"));
        } else {
            ImGui::TextDisabled("%s", tr("Connecting..."));
        }
    }

    ImGui::SeparatorText(tr("Picture"));
    int source = static_cast<int>(s.source);
    ImGui::RadioButton(tr("Output picture"), &source, 0);
    ImGui::SameLine();
    ImGui::RadioButton(tr("Shape"), &source, 1);
    s.source = static_cast<laser::Source>(source);
    if (s.source == laser::Source::Picture) {
        ui::sliderFloat(tr("Threshold"), &s.threshold, 0.02f, 0.98f, "%.2f");
        ImGui::SetItemTooltip("%s", tr("The outlines of everything brighter than this become laser lines."));
        ui::sliderInt(tr("Detail"), &s.pictureWidth, 32, 400, "%d px");
        ui::sliderFloat(tr("Smoothing"), &s.simplify, 0.0f, 8.0f, "%.1f px");
        ui::sliderFloat(tr("Shortest line"), &s.minLength, 0.0f, 200.0f, "%.0f px");
        ImGui::Checkbox(tr("Colours of the picture"), &s.pictureColour);
    } else {
        const char* const shapes[] = {tr("Circle"), tr("Square"), tr("Triangle"), tr("Star"), tr("Line"), tr("Lissajous"), tr("Spiral")};
        int shape = static_cast<int>(s.shape);
        ImGui::SetNextItemWidth(ui::px(200.0f));
        if (ImGui::Combo(trId("Shape", "laserShape"), &shape, shapes, static_cast<int>(laser::Shape::Count))) {
            s.shape = static_cast<laser::Shape>(shape);
        }
        ui::sliderFloat(tr("Speed"), &s.speed, 0.0f, 4.0f, "%.2f");
    }
    if (s.source == laser::Source::Shape || !s.pictureColour) {
        ImGui::ColorEdit3(tr("Colour"), s.colour.data());
    }

    ImGui::SeparatorText(tr("Area and safety"));
    ui::sliderFloat(tr("Size"), &s.size, 0.0f, 1.0f, "%.2f");
    ui::sliderFloat(tr("Position X"), &s.offsetX, -1.0f, 1.0f, "%.2f");
    ui::sliderFloat(tr("Position Y"), &s.offsetY, -1.0f, 1.0f, "%.2f");
    ui::sliderFloat(tr("Rotation"), &s.rotation, -180.0f, 180.0f, tr("%.0f deg"));
    ImGui::Checkbox(tr("Flip X"), &s.flipX);
    ImGui::SameLine();
    ImGui::Checkbox(tr("Flip Y"), &s.flipY);
    ui::sliderFloat(tr("Brightness limit"), &s.brightness, 0.0f, 1.0f, "%.2f");
    ImGui::SetItemTooltip("%s", tr("No colour of any point goes above this. Blackout turns the laser dark."));

    ImGui::SeparatorText(tr("Scanning"));
    ui::sliderInt(tr("Points per second"), &s.pps, laser::kMinPps, laser::kMaxPps, "%d");
    ImGui::SetItemTooltip("%s", tr("Use the speed your galvos are made for, for example 30000. Too fast can damage the scanners."));
    ui::sliderInt(tr("Frames per second"), &s.fps, laser::kMinFps, laser::kMaxFps, "%d");
    ui::sliderInt(tr("Blank points"), &s.blankPoints, 1, 40, "%d");
    ui::sliderInt(tr("Dwell points"), &s.dwellPoints, 0, 20, "%d");
    ui::sliderInt(tr("Corner dwell"), &s.cornerDwell, 0, 20, "%d");
    ui::sliderFloat(tr("Largest step"), &s.maxStep, 0.005f, 0.2f, "%.3f");
    s = laser::sanitised(s);
    ImGui::TextDisabled("%s %zu / %d, %s %zu", tr("Points in a frame:"), laserPreview_.points.size(), laser::framePointBudget(s), tr("lit:"), laser::litPoints(laserPreview_));

    ImGui::SeparatorText(tr("Preview"));
    const float side = std::min(ImGui::GetContentRegionAvail().x, ui::px(320.0f));
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(origin, ImVec2(origin.x + side, origin.y + side), IM_COL32(8, 8, 10, 255));
    const auto toScreen = [&](const laser::Point& p) { return ImVec2(origin.x + (p.x + 1.0f) * 0.5f * side, origin.y + (1.0f - (p.y + 1.0f) * 0.5f) * side); };
    for (size_t i = 1; i < laserPreview_.points.size(); ++i) {
        const laser::Point& a = laserPreview_.points[i - 1];
        const laser::Point& b = laserPreview_.points[i];
        if (!b.lit()) {
            continue;
        }
        const float boost = 1.0f / std::max(0.05f, s.brightness);
        const ImU32 colour = IM_COL32(static_cast<int>(std::min(1.0f, b.r * boost) * 255.0f), static_cast<int>(std::min(1.0f, b.g * boost) * 255.0f), static_cast<int>(std::min(1.0f, b.b * boost) * 255.0f), 255);
        draw->AddLine(toScreen(a), toScreen(b), colour, 1.5f);
    }
    ImGui::Dummy(ImVec2(side, side));

    ImGui::BeginDisabled(laserRecordUntil_ > 0.0);
    if (ImGui::Button(tr("Save 10 seconds as ILDA"))) {
        laserRecording_.clear();
        laserRecordUntil_ = steadyNowSeconds() + 10.0;
    }
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("%s", tr("Writes the laser frames of the next 10 seconds as an ILDA file (format 5) into the exports folder, for other laser software."));
    if (laserRecordUntil_ > 0.0) {
        ImGui::SameLine();
        ImGui::TextDisabled("%s", tr("Recording..."));
    }
    if (!laserMessage_.empty()) {
        ImGui::TextDisabled("%s", laserMessage_.c_str());
    }
    ImGui::End();
}

}
