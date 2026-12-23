#include "core/timeline_follow.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

double blockSeconds(const TimelineBlock& block, double position) {
    return block.offset + std::max(position - block.start, 0.0);
}

int playingBlock(const TimelineTrack& track, double position) {
    return track.muted ? -1 : blockAt(track, position + kFollowEdge);
}

bool blockSounds(TrackKind kind) {
    return kind == TrackKind::Clip || kind == TrackKind::Audio;
}

LayerBlock layerBlock(const ShowTimeline& timeline, int layer, double position) {
    LayerBlock found;
    double newest = 0.0;
    for (size_t t = 0; t < timeline.tracks.size(); ++t) {
        const TimelineTrack& track = timeline.tracks[t];
        if (!blockSounds(track.kind) || track.target != layer + 1) {
            continue;
        }
        const int index = playingBlock(track, position);
        if (index < 0) {
            continue;
        }
        const double start = track.blocks[static_cast<size_t>(index)].start;
        if (found.track < 0 || start >= newest) {
            found = {static_cast<int>(t), index};
            newest = start;
        }
    }
    return found;
}

int effectTrackRank(const ShowTimeline& timeline, size_t track) {
    int rank = 0;
    for (size_t t = 0; t < track && t < timeline.tracks.size(); ++t) {
        rank += timeline.tracks[t].kind == TrackKind::Effect && timeline.tracks[t].target == timeline.tracks[track].target ? 1 : 0;
    }
    return rank;
}

const TimelineBlock* nextBlock(const TimelineTrack& track, double position, double ahead) {
    if (track.muted) {
        return nullptr;
    }
    for (const TimelineBlock& block : track.blocks) {
        if (block.start > position && block.start <= position + ahead) {
            return &block;
        }
    }
    return nullptr;
}

FollowStep BlockFollower::jump(double seconds, const FollowTick& tick) {
    seconds_ = seconds;
    lastSeek_ = tick.wall;
    waiting_ = false;
    ++seeks_;
    return FollowStep{seconds, 0.0, true, !tick.advancing};
}

FollowStep BlockFollower::start(const TimelineBlock& block, const FollowTick& tick) {
    return jump(blockSeconds(block, tick.position), tick);
}

bool BlockFollower::continues(const TimelineBlock& next, const FollowTick& tick) const {
    const double delta = blockSeconds(next, tick.position) - seconds_;
    return !waiting_ && delta >= -kFollowEdge && delta <= kTimelineMaxStep;
}

bool BlockFollower::early(const FollowTick& tick) const {
    return !tick.exact && lastSeek_ >= 0.0 && tick.wall >= lastSeek_ && tick.wall - lastSeek_ < kFollowSeekGap;
}

FollowStep BlockFollower::follow(const TimelineBlock& block, const FollowTick& tick) {
    const double wanted = blockSeconds(block, tick.position);
    const double delta = wanted - seconds_;
    const bool behind = delta < -kFollowEdge;
    if (!behind && delta <= kTimelineMaxStep) {
        const double step = std::max(delta, 0.0);
        seconds_ += step;
        waiting_ = false;
        return FollowStep{seconds_, step, false, !tick.advancing};
    }
    const bool jitter = !tick.exact && behind && tick.external && tick.advancing && delta >= -kFollowJitter;
    if (jitter || early(tick)) {
        waiting_ = !jitter;
        return FollowStep{seconds_, 0.0, false, !tick.advancing};
    }
    return jump(wanted, tick);
}

bool SteadyClock::steady(const FollowTick& tick) {
    const double drift = (tick.position - position_) - (tick.wall - wall_);
    const bool same = known_ && tick.advancing && std::fabs(drift) <= kFollowSteady;
    position_ = tick.position;
    wall_ = tick.wall;
    known_ = true;
    return tick.exact || same;
}

}
