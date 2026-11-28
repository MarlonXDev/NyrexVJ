#pragma once

#include "core/stage_toolkit.hpp"

#include <filesystem>
#include <string>

namespace nvj {

class StageProfileStore {
public:
    explicit StageProfileStore(std::filesystem::path path = {});
    ~StageProfileStore();

    StageProfileStore(const StageProfileStore&) = delete;
    StageProfileStore& operator=(const StageProfileStore&) = delete;

    bool load();
    bool save();
    void update(double dt);
    void setSet(const StageProfileSet& set);
    const StageProfileSet& set() const { return set_; }
    bool dirty() const { return dirty_; }
    bool loaded() const { return loaded_; }
    bool damaged() const { return damaged_; }
    const std::filesystem::path& path() const { return path_; }

    static bool exportProfile(const std::filesystem::path& path, const StageProfile& profile, std::string& error);
    static bool importProfile(const std::filesystem::path& path, StageProfile& profile, std::string& error);

private:
    std::filesystem::path path_;
    StageProfileSet set_;
    bool dirty_ = false;
    bool loaded_ = false;
    bool damaged_ = false;
    double dirtyFor_ = 0.0;
};

}
