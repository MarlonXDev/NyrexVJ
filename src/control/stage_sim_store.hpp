#pragma once

#include "core/stage_sim.hpp"

#include <filesystem>

namespace nvj {

class StageSimStore {
public:
    explicit StageSimStore(std::filesystem::path path = {});
    ~StageSimStore();

    StageSimStore(const StageSimStore&) = delete;
    StageSimStore& operator=(const StageSimStore&) = delete;

    bool load();
    bool save();
    void update(double dt);
    void setConfig(const StageSimConfig& config);
    const StageSimConfig& config() const { return config_; }
    bool dirty() const { return dirty_; }
    bool loaded() const { return loaded_; }
    bool damaged() const { return damaged_; }
    const std::filesystem::path& path() const { return path_; }

private:
    std::filesystem::path path_;
    StageSimConfig config_;
    bool dirty_ = false;
    bool loaded_ = false;
    bool damaged_ = false;
    double dirtyFor_ = 0.0;
};

}
