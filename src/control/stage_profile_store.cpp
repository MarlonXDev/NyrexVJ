#include "control/stage_profile_store.hpp"

#include "core/log.hpp"

#include <fstream>
#include <sstream>
#include <system_error>

namespace nvj {

namespace {

constexpr double kProfileSaveDelay = 0.5;

bool writeAtomic(const std::filesystem::path& path, const std::string& text) {
    std::filesystem::path temporary = path;
    temporary += ".tmp";
    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        if (!file) {
            return false;
        }
        file << text;
        file.flush();
        if (!file) {
            file.close();
            std::error_code removeEc;
            std::filesystem::remove(temporary, removeEc);
            return false;
        }
    }
    std::error_code ec;
    std::filesystem::rename(temporary, path, ec);
    if (ec) {
        std::filesystem::remove(temporary, ec);
        return false;
    }
    return true;
}

}

StageProfileStore::StageProfileStore(std::filesystem::path path) : path_(std::move(path)) {
    if (path_.empty()) {
        path_ = std::filesystem::path(userDataDir()) / "stageprofiles.json";
    }
}

StageProfileStore::~StageProfileStore() {
    if (dirty_) {
        save();
    }
}

bool StageProfileStore::load() {
    std::ifstream file(path_, std::ios::binary);
    if (!file) {
        loaded_ = true;
        return false;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    file.close();
    StageProfileSet parsed;
    if (!stageProfilesFromJson(buffer.str(), parsed)) {
        std::error_code ec;
        std::filesystem::path damagedCopy = path_;
        damagedCopy += ".damaged";
        std::filesystem::copy_file(path_, damagedCopy, std::filesystem::copy_options::overwrite_existing, ec);
        logLine("The stage profiles file could not be read. A copy was kept as stageprofiles.json.damaged");
        damaged_ = true;
        loaded_ = true;
        return false;
    }
    set_ = parsed;
    loaded_ = true;
    return true;
}

bool StageProfileStore::save() {
    dirty_ = false;
    dirtyFor_ = 0.0;
    return writeAtomic(path_, stageProfilesToJson(set_));
}

void StageProfileStore::update(double dt) {
    if (!dirty_) {
        return;
    }
    dirtyFor_ += dt;
    if (dirtyFor_ >= kProfileSaveDelay) {
        save();
    }
}

void StageProfileStore::setSet(const StageProfileSet& set) {
    if (set == set_) {
        return;
    }
    set_ = set;
    dirty_ = true;
    dirtyFor_ = 0.0;
}

bool StageProfileStore::exportProfile(const std::filesystem::path& path, const StageProfile& profile, std::string& error) {
    const std::string text = stageProfileExport(profile);
    if (text.size() > kStageProfileOneMax) {
        error = "The profile is too large to export";
        return false;
    }
    if (!writeAtomic(path, text)) {
        error = "The file could not be written";
        return false;
    }
    return true;
}

bool StageProfileStore::importProfile(const std::filesystem::path& path, StageProfile& profile, std::string& error) {
    std::error_code ec;
    const auto size = std::filesystem::file_size(path, ec);
    if (ec) {
        error = "The file could not be read";
        return false;
    }
    if (size > kStageProfileOneMax) {
        error = "The file is too large";
        return false;
    }
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        error = "The file could not be read";
        return false;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    if (!stageProfileImport(buffer.str(), profile)) {
        error = "This is not a stage profile file";
        return false;
    }
    return true;
}

}
