#include "app/plugin_previews.hpp"

#include "core/official_plugins.hpp"
#include "core/plugin_config.hpp"
#include "core/plugin_host.hpp"
#include "scene3d/image_decode.hpp"

#include <glad/gl.h>
#include <imgui.h>

#include <chrono>
#include <fstream>
#include <iterator>
#include <map>
#include <system_error>
#include <vector>

namespace nvj::pluginpreviews {

namespace fs = std::filesystem;

namespace {

constexpr double kRecheckSeconds = 2.0;
constexpr int kRechecksPerFrame = 4;

bool takeRecheck() {
    static int frame = -1;
    static int used = 0;
    const int now = ImGui::GetFrameCount();
    if (now != frame) {
        frame = now;
        used = 0;
    }
    if (used >= kRechecksPerFrame) {
        return false;
    }
    ++used;
    return true;
}

double nowSeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

struct Cached {
    GLuint texture = 0;
    std::uintmax_t size = 0;
    fs::file_time_type stamp{};
    bool failed = false;
    double checkedAt = -1.0;
};

struct PreviewPath {
    fs::path path;
    double checkedAt = -1.0;
};

std::map<std::string, PreviewPath>& previewPaths() {
    static std::map<std::string, PreviewPath> entries;
    return entries;
}

std::map<std::string, Cached>& cache() {
    static std::map<std::string, Cached> entries;
    return entries;
}

GLuint upload(const SceneImage& image) {
    std::vector<uint8_t> flipped(image.rgba.size());
    const size_t row = static_cast<size_t>(image.width) * 4u;
    for (int y = 0; y < image.height; ++y) {
        std::copy_n(image.rgba.data() + static_cast<size_t>(image.height - 1 - y) * row, row, flipped.data() + static_cast<size_t>(y) * row);
    }
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, image.width, image.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, flipped.data());
    glBindTexture(GL_TEXTURE_2D, 0);
    return texture;
}

}

unsigned int texture(const fs::path& png) {
    if (png.empty()) {
        return 0;
    }
    Cached& entry = cache()[png.generic_string()];
    const double now = nowSeconds();
    if ((entry.texture != 0 || entry.failed) && entry.checkedAt >= 0.0 && (now - entry.checkedAt < kRecheckSeconds || !takeRecheck())) {
        return entry.texture;
    }
    entry.checkedAt = now;
    std::error_code ec;
    const auto size = fs::file_size(png, ec);
    if (ec || size == 0 || size > official::kMaxPreviewBytes) {
        if (entry.texture != 0) {
            glDeleteTextures(1, &entry.texture);
            entry.texture = 0;
        }
        entry.size = 0;
        entry.failed = true;
        return 0;
    }
    const auto stamp = fs::last_write_time(png, ec);
    if (entry.size == size && entry.stamp == stamp && (entry.texture != 0 || entry.failed)) {
        return entry.texture;
    }
    if (entry.texture != 0) {
        glDeleteTextures(1, &entry.texture);
        entry.texture = 0;
    }
    entry.size = size;
    entry.stamp = stamp;
    entry.failed = true;
    std::ifstream file(png, std::ios::binary);
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    SceneImage image;
    std::string error;
    if (bytes.size() != size || !decodeMediaImage(bytes.data(), bytes.size(), 1024, 8u * 1024u * 1024u, image, error) || image.width <= 0 || image.height <= 0) {
        return 0;
    }
    entry.texture = upload(image);
    entry.failed = entry.texture == 0;
    return entry.texture;
}

unsigned int frameSlotTexture(const PluginHost& host, int slot, std::string* sourceName) {
    const auto& frames = host.config().frames;
    if (slot < 0 || static_cast<size_t>(slot) >= frames.size()) {
        return 0;
    }
    const std::string& key = frames[static_cast<size_t>(slot)];
    std::string pluginId;
    std::string sourceId;
    if (key.empty() || !splitPluginSourceKey(key, pluginId, sourceId)) {
        return 0;
    }
    const PluginInfo* info = host.find(pluginId);
    if (info == nullptr) {
        return 0;
    }
    const GLuint found = texture(officialPreview(info->entry.directory, pluginId));
    if (found != 0 && sourceName != nullptr) {
        *sourceName = info->entry.manifest.name;
        for (const PluginSourceDesc& source : info->sources) {
            if (source.id == sourceId && source.name != info->entry.manifest.name) {
                *sourceName += ": " + source.name;
            }
        }
    }
    return found;
}

fs::path officialPreview(const fs::path& pluginDir, const std::string& id) {
    PreviewPath& entry = previewPaths()[pluginDir.generic_string() + "|" + id];
    const double now = nowSeconds();
    if (entry.checkedAt < 0.0 || (now - entry.checkedAt >= kRecheckSeconds && takeRecheck())) {
        entry.path = official::officialPreviewPath(pluginDir, id);
        entry.checkedAt = now;
    }
    return entry.path;
}

void forget(const fs::path& png) {
    auto found = cache().find(png.generic_string());
    if (found == cache().end()) {
        return;
    }
    if (found->second.texture != 0) {
        glDeleteTextures(1, &found->second.texture);
    }
    cache().erase(found);
}

fs::path cachedIndexPreview(const fs::path& cacheDir, const std::string& id, const std::string& version) {
    if (!validPluginId(id) || !official::validVersion(version)) {
        return {};
    }
    return cacheDir / "plugin-previews" / (id + "-" + version + ".png");
}

void releaseAll() {
    for (auto& [path, entry] : cache()) {
        if (entry.texture != 0) {
            glDeleteTextures(1, &entry.texture);
        }
    }
    cache().clear();
    previewPaths().clear();
}

}
