#include "control/stage_sim_store.hpp"

#include "core/log.hpp"

#include <fstream>
#include <sstream>

namespace nvj {

namespace {

constexpr double kStageSaveDelay = 0.5;

}

StageSimStore::StageSimStore(std::filesystem::path path) : path_(std::move(path)) {
    if (path_.empty()) {
        path_ = std::filesystem::path(userDataDir()) / "stagesim.json";
    }
}

StageSimStore::~StageSimStore() {
    if (dirty_) {
        save();
    }
}

bool StageSimStore::load() {
    std::ifstream file(path_, std::ios::binary);
    if (!file) {
        return false;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    file.close();
    StageSimConfig parsed;
    if (!stageFromJson(buffer.str(), parsed)) {
        std::error_code ec;
        std::filesystem::path damagedCopy = path_;
        damagedCopy += ".damaged";
        std::filesystem::copy_file(path_, damagedCopy, std::filesystem::copy_options::overwrite_existing, ec);
        logLine("The stage simulator file could not be read. A copy was kept as stagesim.json.damaged");
        damaged_ = true;
        return false;
    }
    config_ = parsed;
    loaded_ = true;
    return true;
}

bool StageSimStore::save() {
    dirty_ = false;
    dirtyFor_ = 0.0;
    std::filesystem::path temporary = path_;
    temporary += ".tmp";
    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        if (!file) {
            return false;
        }
        file << stageToJson(config_);
        file.flush();
        if (!file) {
            file.close();
            std::error_code removeEc;
            std::filesystem::remove(temporary, removeEc);
            return false;
        }
    }
    std::error_code ec;
    std::filesystem::rename(temporary, path_, ec);
    if (ec) {
        std::filesystem::remove(temporary, ec);
        return false;
    }
    return true;
}

void StageSimStore::update(double dt) {
    if (!dirty_) {
        return;
    }
    dirtyFor_ += dt;
    if (dirtyFor_ >= kStageSaveDelay) {
        save();
    }
}

void StageSimStore::setConfig(const StageSimConfig& config) {
    StageSimConfig normalized = config;
    normalizeStage(normalized);
    if (normalized == config_) {
        return;
    }
    config_ = normalized;
    dirty_ = true;
    dirtyFor_ = 0.0;
}

}
