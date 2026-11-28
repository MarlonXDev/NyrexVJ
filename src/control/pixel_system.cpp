#include "control/pixel_system.hpp"

#include "core/log.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>

namespace nvj {

namespace {

constexpr double kPixelSaveDelay = 0.5;

std::filesystem::path pixelPath() {
    return std::filesystem::path(userDataDir()) / "pixelmap.json";
}

}

PixelSystem::~PixelSystem() {
    if (dirty_) {
        save();
    }
}

void PixelSystem::configure(PixelMode mode) {
    output_.setMode(mode);
}

void PixelSystem::setConfig(const PixelMapConfig& config) {
    PixelMapConfig normalized = config;
    normalizePixelMap(normalized);
    if (normalized == output_.config()) {
        return;
    }
    output_.setConfig(normalized);
    markDirty();
}

void PixelSystem::update(double dt, double now) {
    output_.update(dt, now);
    if (dirty_) {
        dirtyFor_ += dt;
        if (dirtyFor_ >= kPixelSaveDelay) {
            save();
        }
    }
}

void PixelSystem::stop() {
    output_.stop();
}

bool PixelSystem::load() {
    std::ifstream file(pixelPath(), std::ios::binary);
    if (!file) {
        return false;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    file.close();
    PixelMapConfig parsed;
    if (!pixelMapFromJson(buffer.str(), parsed)) {
        std::error_code ec;
        std::filesystem::path damaged = pixelPath();
        damaged += ".damaged";
        std::filesystem::copy_file(pixelPath(), damaged, std::filesystem::copy_options::overwrite_existing, ec);
        logLine("The pixel mapping file could not be read. A copy was kept as pixelmap.json.damaged");
        return false;
    }
    output_.setConfig(parsed);
    loaded_ = true;
    return true;
}

bool PixelSystem::save() {
    dirty_ = false;
    dirtyFor_ = 0.0;
    const std::filesystem::path target = pixelPath();
    std::filesystem::path temporary = target;
    temporary += ".tmp";
    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        if (!file) {
            return false;
        }
        file << pixelMapToJson(output_.config());
        file.flush();
        if (!file) {
            file.close();
            std::error_code removeEc;
            std::filesystem::remove(temporary, removeEc);
            return false;
        }
    }
    std::error_code ec;
    std::filesystem::rename(temporary, target, ec);
    if (ec) {
        std::filesystem::remove(temporary, ec);
        return false;
    }
    return true;
}

}
