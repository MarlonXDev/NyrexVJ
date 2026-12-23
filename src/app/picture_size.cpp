#include "app/picture_size.hpp"

#include "app/app.hpp"
#include "app/ui_common.hpp"

#include <glad/gl.h>

#include <algorithm>
#include <cstdio>
#include <string>

namespace nvj {

namespace {

constexpr std::uint64_t kPicturesPerFrame = 9;
constexpr std::uint64_t kMegabyte = 1024ull * 1024ull;
constexpr std::uint64_t kCautionBytes = 1024ull * kMegabyte;

struct SizeGroup {
    const char* title;
    std::initializer_list<PictureSize> sizes;
};

const SizeGroup kGroups[] = {
    {"16:9", {{960, 540}, {1280, 720}, {1600, 900}, {1920, 1080}, {2560, 1440}, {3840, 2160}}},
    {"Portrait", {{720, 1280}, {1080, 1920}, {1440, 2560}, {2160, 3840}}},
    {"Wide LED walls", {{1920, 480}, {2560, 720}, {3840, 1080}, {5120, 1440}}},
    {"Square and dome", {{1080, 1080}, {2048, 2048}, {4096, 4096}}},
};

int largestTexture() {
    static const int largest = []() {
        GLint side = 0;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &side);
        return std::clamp(static_cast<int>(side), 0, kMaxPictureSide);
    }();
    return largest;
}

std::string sizeText(PictureSize size) {
    return std::to_string(size.width) + " x " + std::to_string(size.height);
}

}

std::uint64_t pictureMemory(PictureSize size, bool deep) {
    return static_cast<std::uint64_t>(size.width) * static_cast<std::uint64_t>(size.height) * (deep ? 8ull : 4ull) * kPicturesPerFrame;
}

bool App::setPictureSize(int width, int height) {
    const int resolution = resolutionFor(width, height);
    if (!(pictureSizeOf(resolution) == PictureSize{width, height}) || std::max(width, height) > largestTexture()) {
        warn(tr("The graphics card cannot make a picture of this size."));
        return false;
    }
    const EditHistory::Project before = EditHistory::projectOf(engine_.comp);
    if (!engine_.setResolutionIndex(resolution)) {
        warn(tr("The graphics card cannot make a picture of this size."));
        return false;
    }
    history_.checkpointProject(engine_.comp, before);
    return true;
}

void App::drawPictureSizeChoice(const char* id) {
    pictureSizeForm_->drawChoice(id);
}

void PictureSizeForm::drawChoice(const char* id) {
    const PictureSize now = pictureSizeOf(app.engine_.comp.resolution);
    ImGui::PushID("pictureSize");
    if (ui::beginCombo(id, sizeText(now).c_str())) {
        for (const SizeGroup& group : kGroups) {
            ImGui::SeparatorText(tr(group.title));
            for (const PictureSize& size : group.sizes) {
                if (ImGui::Selectable(sizeText(size).c_str(), size == now, std::max(size.width, size.height) > largestTexture() ? ImGuiSelectableFlags_Disabled : 0)) {
                    app.setPictureSize(size.width, size.height);
                }
            }
        }
        ImGui::Separator();
        if (ImGui::Selectable((std::string(tr("Own size")) + "...").c_str())) {
            typed = now;
            wanted = true;
        }
        ImGui::EndCombo();
    }
    if (wanted) {
        ImGui::OpenPopup("ownPictureSize");
        wanted = false;
    }
    drawPopup();
    ImGui::PopID();
}

void PictureSizeForm::drawPopup() {
    if (!ImGui::BeginPopup("ownPictureSize")) {
        return;
    }
    const int most = largestTexture();
    int sides[2] = {typed.width, typed.height};
    ImGui::SetNextItemWidth(ui::px(170.0f));
    ImGui::InputInt2("##ownSize", sides);
    typed.width = std::clamp(sides[0], 1, 99999);
    typed.height = std::clamp(sides[1], 1, 99999);
    const bool possible = std::min(typed.width, typed.height) >= kMinPictureSide && std::max(typed.width, typed.height) <= most;
    if (possible) {
        const std::uint64_t bytes = pictureMemory(typed, app.engine_.deepCompose());
        char text[160];
        std::snprintf(text, sizeof(text), tr("Needs about %llu MB of graphics memory"), static_cast<unsigned long long>(bytes / kMegabyte));
        if (bytes > kCautionBytes) {
            ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s", text);
        } else {
            ImGui::TextDisabled("%s", text);
        }
    } else {
        ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%d - %d", kMinPictureSide, most);
    }
    ImGui::BeginDisabled(!possible);
    if (ImGui::Button(tr("Apply")) && app.setPictureSize(typed.width, typed.height)) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button(tr("Cancel"))) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

}
