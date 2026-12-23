#pragma once

#include "core/show_timeline.hpp"

namespace nvj {

constexpr double kFollowEdge = 2.0e-6;
constexpr double kFollowJitter = 0.15;
constexpr double kFollowSeekGap = 1.0 / 12.0;
constexpr double kFollowSteady = 0.1;

struct FollowTick {
    double position = 0.0;
    double wall = 0.0;
    bool advancing = false;
    bool external = false;
    bool exact = false;
};

struct FollowStep {
    double seconds = 0.0;
    double step = 0.0;
    bool jump = false;
    bool held = false;
};

class BlockFollower {
public:
    FollowStep start(const TimelineBlock& block, const FollowTick& tick);
    FollowStep follow(const TimelineBlock& block, const FollowTick& tick);
    bool continues(const TimelineBlock& next, const FollowTick& tick) const;
    bool early(const FollowTick& tick) const;
    double seconds() const { return seconds_; }
    bool waiting() const { return waiting_; }
    unsigned long long seeks() const { return seeks_; }

private:
    FollowStep jump(double seconds, const FollowTick& tick);

    double seconds_ = 0.0;
    double lastSeek_ = -1.0;
    bool waiting_ = false;
    unsigned long long seeks_ = 0;
};

class SteadyClock {
public:
    bool steady(const FollowTick& tick);
    void reset() { known_ = false; }

private:
    double position_ = 0.0;
    double wall_ = 0.0;
    bool known_ = false;
};

double blockSeconds(const TimelineBlock& block, double position);
int playingBlock(const TimelineTrack& track, double position);
bool blockSounds(TrackKind kind);

struct LayerBlock {
    int track = -1;
    int block = -1;
};

LayerBlock layerBlock(const ShowTimeline& timeline, int layer, double position);
int effectTrackRank(const ShowTimeline& timeline, size_t track);
const TimelineBlock* nextBlock(const TimelineTrack& track, double position, double ahead);

}
