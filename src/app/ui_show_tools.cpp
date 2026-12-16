#include "app/app.hpp"
#include <fstream>
#include "scene3d/image_decode.hpp"

#include "app/ui_common.hpp"
#include "core/clip_clock.hpp"
#include "core/log.hpp"
#include "render/clip_library.hpp"
#include "render/media_player.hpp"

#include <glad/gl.h>
#include <imgui.h>
#include <stb_image_write.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace nvj {

namespace {

int notesResize(ImGuiInputTextCallbackData* data) {
    if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
        auto* text = static_cast<std::string*>(data->UserData);
        text->resize(static_cast<size_t>(data->BufTextLen));
        data->Buf = text->data();
    }
    return 0;
}

std::string snapshotStamp() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char text[40];
    std::strftime(text, sizeof(text), "%Y-%m-%d %H-%M-%S", &local);
    return text;
}

}

void App::drawNotesWindow() {
    if (!notesOpen_) {
        return;
    }
    ui::setNextWindowSize(ImVec2(420.0f, 360.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("Show notes")) + "###showNotesWindow";
    if (!ui::beginTool(title.c_str(), &notesOpen_)) {
        ImGui::End();
        return;
    }
    std::string& notes = engine_.comp.notes;
    ImGui::TextDisabled("%s", tr("Saved with the composition. Write down cues, names of the DJs, things to remember."));
    if (notes.capacity() < notes.size() + 1) {
        notes.reserve(notes.size() + 64);
    }
    ImGui::InputTextMultiline("##showNotesText", notes.data(), notes.capacity() + 1, ImVec2(-FLT_MIN, -ImGui::GetFrameHeightWithSpacing()), ImGuiInputTextFlags_CallbackResize, notesResize, &notes);
    if (notes.size() > kMaxNotesBytes) {
        notes.resize(kMaxNotesBytes);
    }
    char count[64];
    std::snprintf(count, sizeof(count), tr("%d characters"), static_cast<int>(notes.size()));
    ImGui::TextDisabled("%s", count);
    ImGui::SameLine();
    if (ImGui::SmallButton(tr("Clear"))) {
        notes.clear();
    }
    ImGui::End();
}

void App::drawClipClockWindow() {
    if (!clipClockOpen_) {
        return;
    }
    ui::setNextWindowSize(ImVec2(380.0f, 300.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("Clip clock")) + "###clipClockWindow";
    if (!ui::beginTool(title.c_str(), &clipClockOpen_)) {
        ImGui::End();
        return;
    }
    const int layerIndex = clipClockLayer_ >= 0 && clipClockLayer_ < kLayerCount ? clipClockLayer_ : std::clamp(selectedLayer_, 0, kLayerCount - 1);
    std::string preview = clipClockLayer_ < 0 ? std::string(tr("Selected layer")) + " (" + std::to_string(layerIndex + 1) + ")" : std::string(tr("Layer ")) + std::to_string(layerIndex + 1);
    ImGui::SetNextItemWidth(ui::px(170.0f));
    if (ui::beginCombo("##clipClockLayer", preview.c_str())) {
        if (ImGui::Selectable(tr("Selected layer"), clipClockLayer_ < 0)) {
            clipClockLayer_ = -1;
        }
        for (int l = 0; l < kLayerCount; ++l) {
            const std::string name = std::string(tr("Layer ")) + std::to_string(l + 1);
            if (ImGui::Selectable(name.c_str(), clipClockLayer_ == l)) {
                clipClockLayer_ = l;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    ImGui::Checkbox(tr("Remaining"), &clipClockRemaining_);
    ImGui::SetItemTooltip("%s", tr("Shows the time that is left instead of the time played"));

    const Layer& layer = engine_.comp.layers[static_cast<size_t>(layerIndex)];
    const int column = layer.activeColumn;
    const int clip = column >= 0 && column < kColumnCount ? layer.cells[static_cast<size_t>(column)] : -1;
    const std::vector<ClipDef>& library = clipLibrary();
    std::string clipName = clip >= 0 && static_cast<size_t>(clip) < library.size() ? library[static_cast<size_t>(clip)].name : std::string();
    clipclock::Reading reading;
    if (clip >= 0) {
        if (const MediaPlayer* player = engine_.mediaPlayer(clip)) {
            if (player->controllable()) {
                const Playhead& head = player->playhead();
                reading = clipclock::fromPlayhead(head.position(), head.in(), head.out(), head.reverse(), static_cast<double>(head.playback().speed));
            }
        }
    }
    ImGui::Separator();
    ImGui::TextDisabled("%s", clip >= 0 ? clipName.c_str() : tr("No clip is playing on this layer"));
    const float base = ImGui::GetStyle().FontSizeBase;
    std::string main;
    if (clip < 0) {
        main = "--:--";
    } else if (reading.known) {
        main = clipClockRemaining_ ? "-" + clipclock::formatTime(reading.remaining, true) : clipclock::formatTime(reading.elapsed, true);
    } else {
        main = clipclock::formatTime(engine_.layerClock(layerIndex), true);
    }
    const float availWidth = ImGui::GetContentRegionAvail().x;
    const float availHeight = ImGui::GetContentRegionAvail().y;
    const float glyphs = std::max(static_cast<float>(main.size()), 4.0f) * 0.62f;
    const float big = std::clamp(std::min(availWidth / glyphs, availHeight * 0.42f), base * 3.2f, base * 40.0f);
    ImGui::PushFont(nullptr, big);
    ImGui::TextColored(clipClockRemaining_ && reading.known && reading.remaining < 10.0 ? ImVec4(1.0f, 0.45f, 0.35f, 1.0f) : ImVec4(1.0f, 1.0f, 1.0f, 1.0f), "%s", main.c_str());
    ImGui::PopFont();
    if (reading.known) {
        ImGui::ProgressBar(static_cast<float>(reading.progress), ImVec2(-FLT_MIN, ui::px(6.0f)), "");
        ImGui::TextDisabled("%s %s  |  %s %s", tr("Length"), clipclock::formatTime(reading.length, true).c_str(), clipClockRemaining_ ? tr("Played") : tr("Remaining"), clipclock::formatTime(clipClockRemaining_ ? reading.elapsed : reading.remaining, true).c_str());
    } else if (clip >= 0) {
        ImGui::TextDisabled("%s", tr("This clip has no fixed length, the time since it started is shown."));
    }
    ImGui::Separator();
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char wall[16];
    std::strftime(wall, sizeof(wall), "%H:%M:%S", &local);
    const float wallSize = std::clamp(std::min(ImGui::GetContentRegionAvail().x * 0.6f / 8.0f / 0.62f, ImGui::GetContentRegionAvail().y * 0.8f), base * 1.8f, base * 20.0f);
    ImGui::PushFont(nullptr, wallSize);
    ImGui::TextUnformatted(wall);
    ImGui::PopFont();
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", tr("Time of day"));
    ImGui::End();
}

void App::takeSnapshot() {
    const GLuint texture = engine_.outputTexture();
    const int width = engine_.width();
    const int height = engine_.height();
    if (texture == 0 || width <= 0 || height <= 0) {
        toast(tr("There is no picture to take a snapshot of"));
        return;
    }
    std::vector<unsigned char> pixels(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glBindTexture(GL_TEXTURE_2D, texture);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glBindTexture(GL_TEXTURE_2D, 0);
    for (size_t i = 3; i < pixels.size(); i += 4) {
        pixels[i] = 255;
    }
    std::error_code ec;
    const std::filesystem::path folder = settings_.snapshotFolder.empty() ? std::filesystem::path(userDataDir()) / "snapshots" : pathFromUtf8(settings_.snapshotFolder);
    std::filesystem::create_directories(folder, ec);
    const std::string name = "Snapshot " + snapshotStamp();
    const std::filesystem::path file = folder / (name + ".png");
    stbi_flip_vertically_on_write(1);
    const bool written = stbi_write_png(file.string().c_str(), width, height, 4, pixels.data(), width * 4) != 0;
    stbi_flip_vertically_on_write(0);
    if (!written) {
        toast(tr("The snapshot could not be saved"));
        return;
    }
    snapshotName_ = name;
    snapshotLayer_ = std::clamp(selectedLayer_, 0, kLayerCount - 1);
    placeIsRecording_ = false;
    queueDroppedFiles({file.string()});
    logLine("Snapshot saved to " + file.string());
}

void App::copyOutputPicture() {
    const GLuint texture = engine_.outputTexture();
    const int width = engine_.width();
    const int height = engine_.height();
    if (texture == 0 || width <= 0 || height <= 0) {
        toast(tr("There is no picture to copy"));
        return;
    }
    std::vector<unsigned char> pixels(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glBindTexture(GL_TEXTURE_2D, texture);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glBindTexture(GL_TEXTURE_2D, 0);
    std::vector<unsigned char> topDown(pixels.size());
    const size_t row = static_cast<size_t>(width) * 4u;
    for (int y = 0; y < height; ++y) {
        std::copy_n(pixels.data() + static_cast<size_t>(height - 1 - y) * row, row, topDown.data() + static_cast<size_t>(y) * row);
    }
    for (size_t i = 3; i < topDown.size(); i += 4) {
        topDown[i] = 255;
    }
    std::error_code ec;
    const std::filesystem::path folder = std::filesystem::path(userDataDir()) / "cache";
    std::filesystem::create_directories(folder, ec);
    const std::filesystem::path file = folder / "clipboard.png";
    const bool written = stbi_write_png(file.string().c_str(), width, height, 4, topDown.data(), width * 4) != 0;
    if (written && platform::copyImageToClipboard(topDown, width, height, file.string())) {
        toast(tr("Output picture copied"));
    } else {
        toast(tr("The picture could not be copied"));
    }
}

std::string App::monitorImage(bool preview, bool jpeg) {
    const GLuint texture = preview && engine_.previewTexture() != 0 ? engine_.previewTexture() : engine_.outputTexture();
    const int width = engine_.width();
    const int height = engine_.height();
    if (texture == 0 || width <= 0 || height <= 0) {
        return std::string();
    }
    GLint texWidth = 0;
    GLint texHeight = 0;
    glBindTexture(GL_TEXTURE_2D, texture);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &texWidth);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &texHeight);
    if (texWidth <= 0 || texHeight <= 0 || texWidth > 8192 || texHeight > 8192) {
        glBindTexture(GL_TEXTURE_2D, 0);
        return std::string();
    }
    std::vector<unsigned char> pixels(static_cast<size_t>(texWidth) * static_cast<size_t>(texHeight) * 4u);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glBindTexture(GL_TEXTURE_2D, 0);
    const size_t row = static_cast<size_t>(texWidth) * 4u;
    std::vector<unsigned char> topDown(pixels.size());
    for (int y = 0; y < texHeight; ++y) {
        std::copy_n(pixels.data() + static_cast<size_t>(texHeight - 1 - y) * row, row, topDown.data() + static_cast<size_t>(y) * row);
    }
    for (size_t i = 3; i < topDown.size(); i += 4) {
        topDown[i] = 255;
    }
    std::string out;
    const auto sink = [](void* context, void* data, int size) {
        static_cast<std::string*>(context)->append(static_cast<const char*>(data), static_cast<size_t>(size));
    };
    const int ok = jpeg ? stbi_write_jpg_to_func(sink, &out, texWidth, texHeight, 4, topDown.data(), 88) : stbi_write_png_to_func(sink, &out, texWidth, texHeight, 4, topDown.data(), texWidth * 4);
    return ok ? out : std::string();
}

void App::pastePictureIntoCell(int layerIndex, int column) {
    platform::ClipboardImage image;
    if (!platform::readClipboardImage(image)) {
        toast(tr("There is no picture in the clipboard"));
        return;
    }
    std::error_code ec;
    const std::filesystem::path folder = settings_.snapshotFolder.empty() ? std::filesystem::path(userDataDir()) / "snapshots" : pathFromUtf8(settings_.snapshotFolder);
    std::filesystem::create_directories(folder, ec);
    const std::string name = "Pasted " + snapshotStamp();
    const std::filesystem::path file = folder / (name + ".png");
    bool written = false;
    if (!image.png.empty()) {
        SceneImage decoded;
        std::string error;
        if (decodeMediaImage(image.png.data(), image.png.size(), 16384, 1024u * 1024u * 1024u, decoded, error)) {
            std::ofstream out(file, std::ios::binary | std::ios::trunc);
            out.write(reinterpret_cast<const char*>(image.png.data()), static_cast<std::streamsize>(image.png.size()));
            written = static_cast<bool>(out);
        }
    } else if (image.width > 0 && image.height > 0) {
        written = stbi_write_png(file.string().c_str(), image.width, image.height, 4, image.rgba.data(), image.width * 4) != 0;
    }
    if (!written) {
        toast(tr("The picture in the clipboard could not be read"));
        return;
    }
    snapshotName_ = name;
    snapshotLayer_ = std::clamp(layerIndex, 0, kLayerCount - 1);
    snapshotColumn_ = column;
    placeIsRecording_ = false;
    queueDroppedFiles({file.string()});
}

void App::placeSnapshot() {
    if (snapshotName_.empty()) {
        return;
    }
    const int clip = clipIndexByName(snapshotName_);
    if (clip < 0) {
        return;
    }
    Layer& layer = engine_.comp.layers[static_cast<size_t>(snapshotLayer_)];
    int free = -1;
    if (snapshotColumn_ >= 0 && snapshotColumn_ < kColumnCount && layer.cells[static_cast<size_t>(snapshotColumn_)] < 0) {
        free = snapshotColumn_;
    }
    for (int c = 0; c < kColumnCount && free < 0; ++c) {
        if (layer.cells[static_cast<size_t>(c)] < 0) {
            free = c;
            break;
        }
    }
    snapshotColumn_ = -1;
    if (free < 0) {
        toast(std::string(placeIsRecording_ ? tr("Recording added to the library, layer is full: ") : tr("Snapshot added to the library, layer is full: ")) + snapshotName_);
    } else {
        history_.checkpoint(engine_.comp);
        layer.setCell(static_cast<size_t>(free), clip);
        toast(std::string(placeIsRecording_ ? tr("Recording put into layer ") : tr("Snapshot put into layer ")) + std::to_string(snapshotLayer_ + 1) + ", " + tr("column") + " " + std::to_string(free + 1));
    }
    snapshotName_.clear();
    placeIsRecording_ = false;
}

}
