#pragma once

#include "core/clip_transport.hpp"
#include "core/composition.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace nvj {

constexpr double kAutopilotRetrySeconds = 35.0;

struct AutopilotLayer {
    bool playing = false;
    int column = -1;
    std::uint32_t triggers = 0;
    double clock = 0.0;
    long long passes = 0;
    bool hasEnd = false;
    double framePeriod = kDefaultFramePeriod;
    FollowAction action;
    double lead = 0.0;
    double secondsLeft = -1.0;
    double passSeconds = -1.0;
    double leadBeats = 0.0;
    const int* cells = nullptr;
    int columns = kColumnCount;
};

struct AutopilotDue {
    int layer = 0;
    int column = 0;
};

FollowAction resolveFollow(const Layer& layer, int column);
double earlyLead(double lead, double total);

class AutopilotScheduler {
public:
    void setSeed(std::uint32_t seed) { seed_ = seed; }
    std::uint32_t seed() const { return seed_; }

    void arm(int layer, int column, std::uint32_t triggers, double beat, double clock, long long passes, bool automatic);
    void disarm(int layer);
    void reset();
    void moveLayers(const std::vector<int>& map);
    void moveColumns(const std::vector<int>& map);
    void update(double beat, bool beatUsable, double now, const std::array<AutopilotLayer, kLayerCount>& layers, std::vector<AutopilotDue>& due);

    std::uint64_t issued() const { return issued_; }
    std::uint64_t retried() const { return retried_; }
    std::uint64_t rebased() const { return rebased_; }
    long long step(int layer) const { return layer >= 0 && layer < kLayerCount ? state_[static_cast<size_t>(layer)].step : 0; }
    bool waiting(int layer) const { return layer >= 0 && layer < kLayerCount && state_[static_cast<size_t>(layer)].waiting; }

private:
    struct State {
        bool armed = false;
        bool finished = false;
        bool waiting = false;
        int column = -1;
        std::uint32_t triggers = 0;
        double startBeat = 0.0;
        double startClock = 0.0;
        long long startPasses = 0;
        long long step = 0;
        double retryAt = 0.0;
        std::uint32_t bag = 0;
    };

    std::array<State, kLayerCount> state_{};
    std::uint32_t seed_ = 1;
    std::uint64_t issued_ = 0;
    std::uint64_t retried_ = 0;
    std::uint64_t rebased_ = 0;
};

}
