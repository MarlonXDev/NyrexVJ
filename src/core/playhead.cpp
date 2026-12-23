#include "core/playhead.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace nvj {

namespace {

constexpr float kSyncChoices[kSyncBeatChoices] = {0.0f, 0.25f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f, 16.0f, 32.0f, 64.0f, 128.0f};

constexpr long long kMaxRandomCatchUp = 200000;

double randomUnit(long long index) {
    std::uint64_t z = static_cast<std::uint64_t>(index) + 0x9E3779B97F4A7C15ull;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    z ^= z >> 31;
    return static_cast<double>(z >> 11) / 9007199254740992.0;
}

}

const char* loopModeName(LoopMode mode) {
    switch (mode) {
    case LoopMode::PingPong:
        return "pingpong";
    case LoopMode::OnceHold:
        return "hold";
    case LoopMode::OnceStop:
        return "stop";
    case LoopMode::Random:
        return "random";
    default:
        return "loop";
    }
}

LoopMode loopModeFromName(const std::string& name) {
    if (name == "pingpong") {
        return LoopMode::PingPong;
    }
    if (name == "hold") {
        return LoopMode::OnceHold;
    }
    if (name == "stop") {
        return LoopMode::OnceStop;
    }
    if (name == "random") {
        return LoopMode::Random;
    }
    return LoopMode::Loop;
}

float syncBeatsChoice(int index) {
    return kSyncChoices[std::clamp(index, 0, kSyncBeatChoices - 1)];
}

int syncBeatsIndex(float beats) {
    int best = 0;
    float distance = std::fabs(beats - kSyncChoices[0]);
    for (int i = 1; i < kSyncBeatChoices; ++i) {
        const float candidate = std::fabs(beats - kSyncChoices[i]);
        if (candidate < distance) {
            distance = candidate;
            best = i;
        }
    }
    return best;
}

double timecodeClipPosition(const ClipPlayback& playback, double timecodeSeconds, double fps, double duration) {
    if (playback.timecode <= 0 || !std::isfinite(timecodeSeconds) || !(duration > 0.0) || !std::isfinite(duration)) {
        return -1.0;
    }
    const double rate = std::isfinite(fps) && fps > 1.0 ? fps : 25.0;
    const double raw = timecodeSeconds - playback.timecodeOffset + static_cast<double>(playback.timecodeDelay) / rate;
    if (raw < 0.0) {
        return 0.0;
    }
    if (playback.loop == LoopMode::OnceHold || playback.loop == LoopMode::OnceStop) {
        return std::min(raw, duration);
    }
    return std::fmod(raw, duration);
}

bool loopFadeApplies(const ClipPlayback& playback) {
    return playback.loopFade > 0.0f && playback.loop == LoopMode::Loop && playback.speed > 0.0f && playback.syncBeats <= 0.0f && playback.timecode == 0;
}

double loopFadeLength(const ClipPlayback& playback, const PlayRange& range) {
    if (!loopFadeApplies(playback) || !(range.length() > 0.0)) {
        return 0.0;
    }
    return std::min(static_cast<double>(playback.loopFade), range.length() / 3.0);
}

LoopFadeStep stepLoopFade(LoopFadeState& state, const ClipPlayback& playback, const PlayRange& range, double position) {
    LoopFadeStep step;
    const double fade = loopFadeLength(playback, range);
    if (!(fade > 0.0) || !std::isfinite(position)) {
        state = LoopFadeState{};
        return step;
    }
    step.active = true;
    const double start = range.out - fade;
    const bool jumpedBack = state.twinActive && state.lastPosition >= 0.0 && position < state.lastPosition - fade * 0.5;
    if (jumpedBack && position <= range.in + fade) {
        step.swap = true;
        step.weight = 1.0f;
        state.twinActive = false;
    } else if (jumpedBack) {
        state.twinActive = false;
    } else if (position >= start && position <= range.out) {
        if (!state.twinActive) {
            step.startTwin = true;
            step.twinStart = range.in + (position - start);
            state.twinActive = true;
        }
        step.weight = static_cast<float>(std::clamp((position - start) / fade, 0.0, 1.0));
    } else {
        state.twinActive = false;
    }
    state.lastPosition = position;
    return step;
}

ClipPlayback clampedPlayback(const ClipPlayback& playback) {
    ClipPlayback result = playback;
    result.loopFade = std::isfinite(result.loopFade) ? std::clamp(result.loopFade, 0.0f, kMaxLoopFade) : 0.0f;
    result.timecode = std::clamp(result.timecode, 0, kClipTimecodeInputs);
    result.timecodeOffset = std::isfinite(result.timecodeOffset) ? std::clamp(result.timecodeOffset, 0.0, kMaxTimecodeOffset) : 0.0;
    result.timecodeDelay = std::clamp(result.timecodeDelay, -kMaxTimecodeDelayFrames, kMaxTimecodeDelayFrames);
    for (size_t i = 0; i < result.cues.size(); ++i) {
        double& cue = result.cues[i];
        if (!std::isfinite(cue) || cue < 0.0 || cue > 1.0e7) {
            cue = kCueUnset;
        }
        if (cue < 0.0) {
            result.pauseCues = static_cast<std::uint8_t>(result.pauseCues & ~(1u << i));
        }
    }
    if (!std::isfinite(result.in) || result.in < 0.0) {
        result.in = 0.0;
    }
    if (!std::isfinite(result.out) || result.out < 0.0) {
        result.out = 0.0;
    }
    if (!std::isfinite(result.speed)) {
        result.speed = 1.0f;
    }
    result.speed = std::clamp(result.speed, kMinPlaySpeed, kMaxPlaySpeed);
    if (!std::isfinite(result.syncBeats) || result.syncBeats < 0.0f) {
        result.syncBeats = 0.0f;
    }
    result.syncBeats = syncBeatsChoice(syncBeatsIndex(result.syncBeats));
    result.loop = static_cast<LoopMode>(std::clamp(static_cast<int>(result.loop), 0, kLoopModeCount - 1));
    if (!std::isfinite(result.randomBeats)) {
        result.randomBeats = 1.0f;
    }
    result.randomBeats = std::clamp(result.randomBeats, kMinRandomBeats, kMaxRandomBeats);
    if (!std::isfinite(result.randomDistance)) {
        result.randomDistance = 1.0f;
    }
    result.randomDistance = std::clamp(result.randomDistance, 0.0f, 1.0f);
    for (float& value : result.values) {
        if (!std::isfinite(value) || std::fabs(value) > 1.0e6f) {
            value = kClipValueUnset;
        }
    }
    return result;
}

PlayRange resolveRange(const ClipPlayback& playback, double duration, double framePeriod) {
    PlayRange range;
    if (!(duration > 0.0)) {
        return range;
    }
    const double minimum = std::min(std::max(framePeriod, 0.001), duration);
    double in = std::clamp(playback.in, 0.0, std::max(duration - minimum, 0.0));
    double out = playback.out > 0.0 ? std::min(playback.out, duration) : duration;
    if (out < in + minimum) {
        out = std::min(in + minimum, duration);
        in = std::max(out - minimum, 0.0);
    }
    range.in = in;
    range.out = out;
    return range;
}

void Playhead::configure(const ClipPlayback& playback, double duration, double framePeriod) {
    const ClipPlayback next = clampedPlayback(playback);
    framePeriod_ = framePeriod > 0.0 ? framePeriod : 1.0 / 30.0;
    duration_ = duration;
    const bool modeChanged = next.loop != playback_.loop;
    playback_ = next;
    range_ = resolveRange(next, duration, framePeriod_);
    if (modeChanged) {
        wraps_ = 0;
        passes_ = 0;
        randomClock_ = 0.0;
        randomJumps_ = 0;
        finished_ = false;
        leg_ = 1;
    }
    if (!(range_.length() > 0.0)) {
        position_ = 0.0;
        return;
    }
    if ((playback_.loop == LoopMode::Loop || playback_.loop == LoopMode::Random) && std::isfinite(position_) && position_ >= range_.in && position_ < range_.out) {
        return;
    }
    position_ = std::clamp(position_, range_.in, endPosition());
}

double Playhead::endPosition() const {
    const double length = range_.length();
    if (length <= framePeriod_) {
        return range_.in;
    }
    return range_.out - std::min(framePeriod_ * 0.5, length * 0.5);
}

void Playhead::restart() {
    wraps_ = 0;
    passes_ = 0;
    randomClock_ = 0.0;
    randomJumps_ = 0;
    finished_ = false;
    held_ = false;
    leg_ = 1;
    position_ = playback_.speed < 0.0f ? endPosition() : range_.in;
}

bool Playhead::reverse() const {
    const bool negative = playback_.speed < 0.0f;
    if (playback_.loop != LoopMode::PingPong) {
        return negative;
    }
    return (leg_ > 0) == negative;
}

bool Playhead::visible() const {
    return !(playback_.loop == LoopMode::OnceStop && finished_);
}

bool Playhead::paused() const {
    return playback_.speed == 0.0f || finished_ || held_;
}

double Playhead::timeline() const {
    const double relative = position_ - range_.in;
    if (playback_.loop == LoopMode::Loop && !reverse() && wraps_ > 0) {
        return static_cast<double>(wraps_) * range_.length() + relative;
    }
    return relative;
}

void Playhead::seek(double position) {
    if (!(range_.length() > 0.0)) {
        position_ = 0.0;
        return;
    }
    position_ = std::clamp(position, range_.in, endPosition());
    wraps_ = 0;
    finished_ = false;
    held_ = false;
}

void Playhead::step(int frames) {
    seek(position_ + static_cast<double>(frames) * framePeriod_);
}

void Playhead::advance(double seconds, double beats) {
    if (!(range_.length() > 0.0)) {
        return;
    }
    double delta = 0.0;
    if (playback_.syncBeats > 0.0f) {
        delta = range_.length() / static_cast<double>(playback_.syncBeats) * beats * static_cast<double>(playback_.speed);
    } else {
        delta = seconds * static_cast<double>(playback_.speed);
    }
    if (playback_.loop == LoopMode::Random && std::isfinite(seconds) && std::isfinite(beats)) {
        randomClock_ += beats > 0.0 ? beats : std::max(seconds, 0.0) * 2.0;
        const double every = static_cast<double>(playback_.randomBeats);
        if (randomClock_ >= every) {
            const long long jumps = static_cast<long long>(std::floor(randomClock_ / every));
            randomClock_ -= static_cast<double>(jumps) * every;
            const double length = range_.length();
            double shift = 0.0;
            for (long long jump = randomJumps_ + std::max(jumps - kMaxRandomCatchUp, 0LL) + 1; jump <= randomJumps_ + jumps; ++jump) {
                shift += (randomUnit(jump) * 2.0 - 1.0) * static_cast<double>(playback_.randomDistance) * length;
            }
            randomJumps_ += jumps;
            passes_ += jumps;
            double q = std::fmod(position_ - range_.in + shift, length);
            if (q < 0.0) {
                q += length;
            }
            position_ = std::clamp(range_.in + q, range_.in, endPosition());
            wraps_ = 0;
        }
    }
    if (delta == 0.0 || !std::isfinite(delta) || held_) {
        return;
    }
    if (stopAtPauseCue(delta)) {
        return;
    }
    move(delta);
}

bool Playhead::stopAtPauseCue(double delta) {
    if (playback_.pauseCues == 0 || !(delta > 0.0) || reverse() || playback_.loop == LoopMode::Random) {
        return false;
    }
    const double from = position_;
    const double to = position_ + delta;
    const double end = endPosition();
    double best = -1.0;
    double bestDistance = 1e300;
    bool bestWraps = false;
    for (int i = 0; i < kCuePoints; ++i) {
        const double cue = playback_.cues[static_cast<size_t>(i)];
        if ((playback_.pauseCues & (1u << i)) == 0 || cue < range_.in || cue > end) {
            continue;
        }
        if (cue > from && cue <= to) {
            if (cue - from < bestDistance) {
                bestDistance = cue - from;
                best = cue;
                bestWraps = false;
            }
        } else if (playback_.loop == LoopMode::Loop && to > range_.out && cue <= range_.in + (to - range_.out)) {
            const double distance = (range_.out - from) + (cue - range_.in);
            if (distance < bestDistance) {
                bestDistance = distance;
                best = cue;
                bestWraps = true;
            }
        }
    }
    if (best < 0.0) {
        return false;
    }
    if (bestWraps) {
        ++wraps_;
        ++passes_;
    }
    position_ = best;
    held_ = true;
    return true;
}

void Playhead::move(double delta) {
    const double length = range_.length();
    switch (playback_.loop) {
    case LoopMode::Random: {
        const double q = (position_ - range_.in) + delta;
        const double w = std::floor(q / length);
        position_ = range_.in + (q - w * length);
        break;
    }
    case LoopMode::Loop: {
        const double q = (position_ - range_.in) + delta;
        const double w = std::floor(q / length);
        wraps_ = delta > 0.0 ? wraps_ + static_cast<long long>(w) : 0;
        passes_ += static_cast<long long>(std::fabs(w));
        position_ = range_.in + (q - w * length);
        break;
    }
    case LoopMode::PingPong: {
        const double span = std::max(endPosition() - range_.in, 0.0);
        if (!(span > 0.0)) {
            position_ = range_.in;
            break;
        }
        const double cycle = 2.0 * span;
        double s = leg_ > 0 ? position_ - range_.in : cycle - (position_ - range_.in);
        const double unfolded = s + delta;
        passes_ += static_cast<long long>(std::fabs(std::floor(unfolded / span) - std::floor(s / span)));
        s = std::fmod(unfolded, cycle);
        if (s < 0.0) {
            s += cycle;
        }
        if (s <= span) {
            leg_ = 1;
            position_ = range_.in + s;
        } else {
            leg_ = -1;
            position_ = range_.in + (cycle - s);
        }
        break;
    }
    default: {
        if (finished_) {
            break;
        }
        const double next = position_ + delta;
        if (next >= endPosition() && delta > 0.0) {
            position_ = endPosition();
            finished_ = true;
            ++passes_;
        } else if (next <= range_.in && delta < 0.0) {
            position_ = range_.in;
            finished_ = true;
            ++passes_;
        } else {
            position_ = next;
        }
        break;
    }
    }
}

}
