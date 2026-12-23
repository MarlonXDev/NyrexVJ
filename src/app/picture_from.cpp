#include "app/app.hpp"
#include "app/ui_common.hpp"
#include "core/i18n.hpp"
#include "core/log.hpp"
#include "core/stream_output.hpp"

#include <imgui.h>

#include <string>
#include <utility>
#include <vector>

namespace nvj {

namespace {

constexpr double kReopenSeconds = 3.0;

std::string outputSource(int index) {
    return std::string(kOutputSliceSourcePrefix) + std::to_string(index + 1);
}

std::string outputSourceLabel(int index) {
    return std::string(tr("Output")) + " " + std::to_string(index + 1) + " " + tr("with mapping");
}

}

PictureFrom App::pictureFrom(const std::string& from) const {
    PictureFrom picture;
    picture.texture = engine_.outputTexture();
    picture.width = engine_.width();
    picture.height = engine_.height();
    const int output = streamout::pictureSourceOutput(from);
    if (output >= 0) {
        picture.missing = !outputs_.isOpen(output);
        if (!picture.missing) {
            picture.texture = outputs_.frameTexture(output);
            picture.width = outputs_.frameWidth(output);
            picture.height = outputs_.frameHeight(output);
        }
    } else if (from == "bus:a" || from == "bus:b") {
        const GLuint bus = engine_.busTexture(from == "bus:a" ? 0 : 1);
        if (bus != 0) {
            picture.texture = bus;
        }
    }
    return picture;
}

void App::pictureSizeFrom(const std::string& from, int& width, int& height) const {
    width = engine_.width();
    height = engine_.height();
    int outputWidth = 0;
    int outputHeight = 0;
    if (outputs_.pictureSize(streamout::pictureSourceOutput(from), outputWidth, outputHeight)) {
        width = outputWidth;
        height = outputHeight;
    }
}

bool App::outputPictureWanted(int index) const {
    const std::string name = outputSource(index);
    if (monitorsWantOutput(index) || (recorder_.recording() && settings_.recordFrom == name) || (streamOut_.recording() && settings_.streamOut.from == name)) {
        return true;
    }
    if ((sdi_.active() && settings_.sdiFrom == name) || (webcam_.active() && settings_.webcamFrom == name)) {
        return true;
    }
    for (const OutputSpec& spec : outputs_.specs()) {
        for (int s = 0; s < sliceCount(spec); ++s) {
            if (sliceMapping(spec, s).source == name) {
                return true;
            }
        }
    }
    return false;
}

void App::openWantedOutputs(double now) {
    const auto wantsBus = [](bool running, const std::string& from) { return running && (from == "bus:a" || from == "bus:b"); };
    engine_.wantBusCapture(wantsBus(recorder_.recording(), settings_.recordFrom) || wantsBus(streamOut_.recording(), settings_.streamOut.from) || wantsBus(sdi_.active(), settings_.sdiFrom) || wantsBus(webcam_.active(), settings_.webcamFrom));
    for (int o = 0; o < kMaxOutputs; ++o) {
        const bool wanted = outputPictureWanted(o);
        outputs_.setKeepFrame(o, wanted || (multiviewOpen_ && outputs_.isOpen(o)));
        double& reopenAt = streamUi_.reopenAt[static_cast<size_t>(o)];
        if (!wanted || outputs_.isOpen(o) || !outputs_.specs()[static_cast<size_t>(o)].virtualScreen || now < reopenAt) {
            continue;
        }
        reopenAt = now + kReopenSeconds;
        if (outputs_.open(o, window_)) {
            logLine("Virtual screen " + std::to_string(o + 1) + " was opened because its picture is used");
        }
    }
}

std::string App::pictureFromLabel(const std::string& from, const char* first) const {
    const int output = streamout::pictureSourceOutput(from);
    if (output >= 0) {
        return outputSourceLabel(output);
    }
    if (from == "bus:a") {
        return tr("Crossfader bus A");
    }
    if (from == "bus:b") {
        return tr("Crossfader bus B");
    }
    return first;
}

bool App::pictureFromCombo(const char* label, std::string& from, const char* first) {
    std::vector<std::string> choices = {"", "bus:a", "bus:b"};
    for (int o = 0; o < kMaxOutputs; ++o) {
        choices.push_back(outputSource(o));
    }
    bool changed = false;
    if (ui::beginCombo(label, pictureFromLabel(from, first).c_str())) {
        for (const std::string& choice : choices) {
            if (ImGui::Selectable(pictureFromLabel(choice, first).c_str(), choice == from)) {
                from = choice;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("%s", tr("An output is taken as its window shows it, with slices, warp and color correction. A virtual screen is opened by itself."));
    const int output = streamout::pictureSourceOutput(from);
    if (output >= 0 && !outputs_.isOpen(output) && !outputs_.specs()[static_cast<size_t>(output)].virtualScreen) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s %s", tr("This output is closed."), tr("The composition is used until it is open."));
        ImGui::PopTextWrapPos();
    }
    return changed;
}

}
