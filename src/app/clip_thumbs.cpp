#include "app/app.hpp"
#include "app/plugin_previews.hpp"

#include "core/i18n.hpp"
#include "core/log.hpp"
#include "core/sha256.hpp"
#include "platform/platform.hpp"
#include "render/clip_library.hpp"
#include "scene3d/image_decode.hpp"

#include <glad/gl.h>
#include <stb_image_write.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>
#include <unordered_map>
#include <vector>

namespace nvj {

namespace fs = std::filesystem;

namespace {

constexpr int kCustomThumbWidth = 320;
constexpr int kCustomThumbHeight = 180;
constexpr double kThumbRecheckSeconds = 2.0;
constexpr int kThumbRechecksPerFrame = 4;

struct ThumbCheck {
    fs::path path;
    double checkedAt = -1.0;
    bool exists = false;
};

std::unordered_map<std::string, ThumbCheck>& thumbChecks() {
    static std::unordered_map<std::string, ThumbCheck> entries;
    return entries;
}

bool takeThumbRecheck() {
    static int frame = -1;
    static int used = 0;
    const int now = ImGui::GetFrameCount();
    if (now != frame) {
        frame = now;
        used = 0;
    }
    if (used >= kThumbRechecksPerFrame) {
        return false;
    }
    ++used;
    return true;
}

constexpr double kThumbPixelsKeepSeconds = 20.0;
constexpr size_t kMaxThumbPixels = 256;

bool thumbExists(ThumbCheck& check) {
    const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    if (check.checkedAt < 0.0 || (now - check.checkedAt >= kThumbRecheckSeconds && takeThumbRecheck())) {
        std::error_code ec;
        check.exists = fs::exists(check.path, ec) && !ec;
        check.checkedAt = now;
    }
    return check.exists;
}

void forgetThumb(const std::string& clipName, const fs::path& path) {
    thumbChecks().erase(clipName);
    pluginpreviews::forget(path);
}

std::vector<unsigned char> shrink(const std::vector<unsigned char>& rgba, int width, int height) {
    std::vector<unsigned char> out(static_cast<size_t>(kCustomThumbWidth) * kCustomThumbHeight * 4u, 0);
    for (int y = 0; y < kCustomThumbHeight; ++y) {
        const int y0 = y * height / kCustomThumbHeight;
        const int y1 = std::max(y0 + 1, (y + 1) * height / kCustomThumbHeight);
        for (int x = 0; x < kCustomThumbWidth; ++x) {
            const int x0 = x * width / kCustomThumbWidth;
            const int x1 = std::max(x0 + 1, (x + 1) * width / kCustomThumbWidth);
            unsigned long sum[3] = {0, 0, 0};
            unsigned long count = 0;
            for (int sy = y0; sy < y1 && sy < height; ++sy) {
                for (int sx = x0; sx < x1 && sx < width; ++sx) {
                    const size_t i = (static_cast<size_t>(sy) * static_cast<size_t>(width) + static_cast<size_t>(sx)) * 4u;
                    sum[0] += rgba[i];
                    sum[1] += rgba[i + 1];
                    sum[2] += rgba[i + 2];
                    ++count;
                }
            }
            const size_t o = (static_cast<size_t>(y) * kCustomThumbWidth + static_cast<size_t>(x)) * 4u;
            for (int c = 0; c < 3; ++c) {
                out[o + static_cast<size_t>(c)] = static_cast<unsigned char>(count ? sum[c] / count : 0);
            }
            out[o + 3] = 255;
        }
    }
    return out;
}

bool writeThumb(const fs::path& file, const std::vector<unsigned char>& rgba, int width, int height, bool bottomUp) {
    if (width <= 0 || height <= 0 || rgba.size() < static_cast<size_t>(width) * static_cast<size_t>(height) * 4u) {
        return false;
    }
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    std::vector<unsigned char> small = shrink(rgba, width, height);
    if (bottomUp) {
        OutputPictures::straighten(small, kCustomThumbWidth, kCustomThumbHeight);
    }
    return stbi_write_png(file.string().c_str(), kCustomThumbWidth, kCustomThumbHeight, 4, small.data(), kCustomThumbWidth * 4) != 0;
}

}

fs::path App::customThumbPath(const std::string& clipName) const {
    return fs::path(userDataDir()) / "thumbnails" / (sha256Hex(clipName).substr(0, 24) + ".png");
}

bool App::hasCustomThumb(int clip) const {
    const std::vector<ClipDef>& library = clipLibrary();
    if (clip < 0 || static_cast<size_t>(clip) >= library.size()) {
        return false;
    }
    const std::string& name = library[static_cast<size_t>(clip)].name;
    ThumbCheck& check = thumbChecks()[name];
    if (check.path.empty()) {
        check.path = customThumbPath(name);
    }
    return thumbExists(check);
}

unsigned int App::customThumbTexture(int clip) {
    const std::vector<ClipDef>& library = clipLibrary();
    if (clip < 0 || static_cast<size_t>(clip) >= library.size()) {
        return 0;
    }
    const std::string& name = library[static_cast<size_t>(clip)].name;
    ThumbCheck& check = thumbChecks()[name];
    if (check.path.empty()) {
        check.path = customThumbPath(name);
    }
    if (!thumbExists(check)) {
        return 0;
    }
    return pluginpreviews::texture(check.path);
}

void App::setCustomThumbFromTexture(int clip, unsigned int texture) {
    const std::vector<ClipDef>& library = clipLibrary();
    if (clip < 0 || static_cast<size_t>(clip) >= library.size() || texture == 0) {
        toast(tr("There is no picture to use"));
        return;
    }
    GLint width = 0;
    GLint height = 0;
    glBindTexture(GL_TEXTURE_2D, texture);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &height);
    if (width <= 0 || height <= 0 || width > 16384 || height > 16384) {
        glBindTexture(GL_TEXTURE_2D, 0);
        toast(tr("There is no picture to use"));
        return;
    }
    std::vector<unsigned char> pixels(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glBindTexture(GL_TEXTURE_2D, 0);
    const std::string& name = library[static_cast<size_t>(clip)].name;
    const fs::path path = customThumbPath(name);
    const bool written = writeThumb(path, pixels, width, height, true);
    forgetThumb(name, path);
    if (written) {
        toast(tr("Thumbnail changed"));
    } else {
        toast(tr("The thumbnail could not be saved"));
    }
}

void App::setCustomThumbFromImage(int clip, int imageClip) {
    const std::vector<ClipDef>& library = clipLibrary();
    if (clip < 0 || imageClip < 0 || static_cast<size_t>(clip) >= library.size() || static_cast<size_t>(imageClip) >= library.size()) {
        return;
    }
    const ClipDef& image = library[static_cast<size_t>(imageClip)];
    std::error_code ec;
    const auto size = fs::file_size(fs::u8path(image.path), ec);
    if (ec || size == 0 || size > 256u * 1024u * 1024u) {
        toast(tr("The picture could not be read"));
        return;
    }
    std::ifstream file(fs::u8path(image.path), std::ios::binary);
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    SceneImage decoded;
    std::string error;
    if (!decodeMediaImage(bytes.data(), bytes.size(), 8192, 512u * 1024u * 1024u, decoded, error)) {
        toast(tr("The picture could not be read"));
        return;
    }
    const std::string& name = library[static_cast<size_t>(clip)].name;
    const fs::path path = customThumbPath(name);
    const bool written = writeThumb(path, decoded.rgba, decoded.width, decoded.height, false);
    forgetThumb(name, path);
    if (written) {
        toast(tr("Thumbnail changed"));
    } else {
        toast(tr("The thumbnail could not be saved"));
    }
}

void App::resetCustomThumb(int clip) {
    const std::vector<ClipDef>& library = clipLibrary();
    if (clip < 0 || static_cast<size_t>(clip) >= library.size()) {
        return;
    }
    const std::string& name = library[static_cast<size_t>(clip)].name;
    const fs::path path = customThumbPath(name);
    std::error_code ec;
    fs::remove(path, ec);
    forgetThumb(name, path);
}

void App::drawThumbnailMenu(int clip, int row) {
    if (!ImGui::BeginMenu(tr("Thumbnail"), clip >= 0)) {
        return;
    }
    if (ImGui::MenuItem(tr("Use the current output picture"))) {
        setCustomThumbFromTexture(clip, engine_.outputTexture());
    }
    if (ImGui::MenuItem(tr("Use the picture of this layer"), nullptr, false, engine_.layerLive(row))) {
        setCustomThumbFromTexture(clip, engine_.layerPreview(row));
    }
    const std::vector<ClipDef>& library = clipLibrary();
    if (ImGui::BeginMenu(tr("Use an image from the library"))) {
        int shown = 0;
        for (int i = 0; i < static_cast<int>(library.size()) && shown < 200; ++i) {
            const ClipDef& def = library[static_cast<size_t>(i)];
            if (def.kind != ClipKind::ImageFile || def.path.empty()) {
                continue;
            }
            ++shown;
            if (ImGui::MenuItem(def.name.c_str())) {
                setCustomThumbFromImage(clip, i);
            }
        }
        if (shown == 0) {
            ImGui::TextDisabled("%s", tr("There are no images in the library"));
        }
        ImGui::EndMenu();
    }
    if (ImGui::MenuItem(tr("Back to the original thumbnail"), nullptr, false, hasCustomThumb(clip))) {
        resetCustomThumb(clip);
    }
    ImGui::EndMenu();
}

void App::revealClipFile(int clip) {
    const std::vector<ClipDef>& library = clipLibrary();
    if (clip < 0 || static_cast<size_t>(clip) >= library.size()) {
        return;
    }
    const ClipDef& def = library[static_cast<size_t>(clip)];
    std::error_code ec;
    if (def.path.empty() || !fs::exists(fs::u8path(def.path), ec) || !platform::revealFile(def.path)) {
        toast(tr("The file could not be shown"));
    }
}

bool App::clipThumbnailPixels(int clip, std::vector<std::uint8_t>& rgba, int& width, int& height) {
    const unsigned int texture = clipThumbnailTexture(clip);
    if (texture == 0) {
        return false;
    }
    const double now = steadyNowSeconds();
    const auto known = thumbPixels_.find(texture);
    if (known != thumbPixels_.end() && now - known->second.readAt < kThumbPixelsKeepSeconds) {
        rgba = known->second.rgba;
        width = known->second.width;
        height = known->second.height;
        return true;
    }
    GLint w = 0;
    GLint h = 0;
    glBindTexture(GL_TEXTURE_2D, texture);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &w);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &h);
    if (w <= 0 || h <= 0 || w > 4096 || h > 4096) {
        glBindTexture(GL_TEXTURE_2D, 0);
        return false;
    }
    rgba.assign(static_cast<size_t>(w) * static_cast<size_t>(h) * 4u, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    glBindTexture(GL_TEXTURE_2D, 0);
    for (size_t i = 3; i < rgba.size(); i += 4) {
        rgba[i] = 255;
    }
    width = w;
    height = h;
    if (thumbPixels_.size() >= kMaxThumbPixels) {
        thumbPixels_.clear();
    }
    thumbPixels_[texture] = ThumbPixels{rgba, w, h, now};
    return true;
}

std::string App::clipThumbnailPng(int clip) {
    std::vector<std::uint8_t> pixels;
    int width = 0;
    int height = 0;
    if (!clipThumbnailPixels(clip, pixels, width, height)) {
        return {};
    }
    OutputPictures::straighten(pixels, width, height);
    return OutputPictures::encode(pixels, width, height, false);
}

}
