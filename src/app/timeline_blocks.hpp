#pragma once

#include "control/timeline_system.hpp"
#include "core/composition_shape.hpp"
#include "core/timeline_follow.hpp"
#include "render/engine.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace nvj {

class TimelineBlocks final : public TimelineStarts {
public:
    explicit TimelineBlocks(Engine& engine) : engine_(engine) {}

    bool update(const ShowTimeline& timeline, const FollowTick& tick, bool live);
    void clear();
    void followShape(const ShapeChange& change);
    void beforeCue() override;
    void afterCue(double late) override;
    double wall() const { return wall_; }
    unsigned long long seeks() const;

private:
    struct LayerRun {
        std::uint32_t block = 0;
        int track = -1;
        int column = -1;
        int clip = -1;
        std::string source;
        std::uint32_t stamp = 0;
        BlockFollower follower;
    };
    struct EffectRun {
        std::uint32_t block = 0;
        int target = -1;
        int slot = -1;
    };
    struct ColumnRun {
        std::uint32_t block = 0;
        int column = -1;
        std::array<bool, kLayerCount> started{};
        std::array<std::uint32_t, kLayerCount> stamps{};
        std::array<double, kLayerCount> clocks{};
        BlockFollower follower;
    };
    struct Start {
        double at = 0.0;
        int track = 0;
        int layer = -1;
        const TimelineBlock* block = nullptr;
    };

    void followContent();
    bool playing(int layer) const;
    bool owns(int layer) const;
    bool takenOver(int layer, std::uint32_t stamp) const;
    void stopLayer(int layer);
    void followLayer(const ShowTimeline& timeline, int layer, const FollowTick& tick, bool steady);
    bool startLayer(const Start& start, const FollowTick& tick);
    void showLayer(int layer, const TimelineBlock& block, const FollowStep& step, const FollowTick& tick);
    void followColumn(const ShowTimeline& timeline, int track, const FollowTick& tick, bool steady);
    void driveColumn(const ColumnRun& run, const FollowStep& step);
    bool startColumn(const Start& start, const FollowTick& tick);
    bool updateEffect(const ShowTimeline& timeline, size_t track, const FollowTick& tick);
    void stopEffect(EffectRun& run);
    void tidyEffects();
    void warm(const ShowTimeline& timeline, const FollowTick& tick);

    Engine& engine_;
    std::array<LayerRun, kLayerCount> layers_;
    std::vector<EffectRun> effects_;
    std::vector<ColumnRun> columns_;
    std::vector<Start> starts_;
    std::array<std::uint32_t, kLayerCount> stamps_{};
    std::array<std::uint32_t, kLayerCount> ours_{};
    SteadyClock clock_;
    std::uint32_t content_ = 0;
    int deck_ = 0;
    double wall_ = 0.0;
    bool idle_ = true;
};

}
