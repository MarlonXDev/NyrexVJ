#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace nvj {

constexpr int kClipValueCount = 16;
constexpr float kClipValueUnset = -3.0e38f;

constexpr std::array<float, kClipValueCount> unsetClipValues() {
    std::array<float, kClipValueCount> values{};
    for (float& value : values) {
        value = kClipValueUnset;
    }
    return values;
}

enum class LoopMode { Loop = 0, PingPong = 1, OnceHold = 2, OnceStop = 3, Random = 4 };

constexpr float kMinPlaySpeed = -10.0f;
constexpr float kMaxPlaySpeed = 10.0f;
constexpr int kLoopModeCount = 5;
constexpr float kMinRandomBeats = 0.25f;
constexpr float kMaxRandomBeats = 64.0f;
constexpr int kSyncBeatChoices = 11;
constexpr int kCuePoints = 8;
constexpr int kClipTimecodeInputs = 2;
constexpr int kMaxTimecodeDelayFrames = 250;
constexpr double kMaxTimecodeOffset = 86400.0;
constexpr double kCueUnset = -1.0;

constexpr std::array<double, kCuePoints> unsetCues() {
    std::array<double, kCuePoints> cues{};
    for (double& cue : cues) {
        cue = kCueUnset;
    }
    return cues;
}

struct ClipPlayback {
    double in = 0.0;
    double out = 0.0;
    LoopMode loop = LoopMode::Loop;
    float speed = 1.0f;
    float syncBeats = 0.0f;
    float randomBeats = 1.0f;
    float randomDistance = 1.0f;
    std::array<float, kClipValueCount> values = unsetClipValues();
    std::array<double, kCuePoints> cues = unsetCues();
    int timecode = 0;
    double timecodeOffset = 0.0;
    int timecodeDelay = 0;
    std::uint8_t pauseCues = 0;
    float loopFade = 0.0f;

    bool operator==(const ClipPlayback&) const = default;
    bool isDefault() const { return *this == ClipPlayback{}; }
};

const char* loopModeName(LoopMode mode);
LoopMode loopModeFromName(const std::string& name);
float syncBeatsChoice(int index);
int syncBeatsIndex(float beats);
ClipPlayback clampedPlayback(const ClipPlayback& playback);

struct PlayRange {
    double in = 0.0;
    double out = 0.0;
    double length() const { return out - in; }
};

PlayRange resolveRange(const ClipPlayback& playback, double duration, double framePeriod);

constexpr float kMaxLoopFade = 10.0f;

struct LoopFadeState {
    bool twinActive = false;
    double lastPosition = -1.0;
};

struct LoopFadeStep {
    bool startTwin = false;
    double twinStart = 0.0;
    float weight = 0.0f;
    bool swap = false;
    bool active = false;
};

bool loopFadeApplies(const ClipPlayback& playback);
double loopFadeLength(const ClipPlayback& playback, const PlayRange& range);
LoopFadeStep stepLoopFade(LoopFadeState& state, const ClipPlayback& playback, const PlayRange& range, double position);
double timecodeClipPosition(const ClipPlayback& playback, double timecodeSeconds, double fps, double duration);

class Playhead {
public:
    void configure(const ClipPlayback& playback, double duration, double framePeriod);
    void restart();
    void advance(double seconds, double beats);
    void seek(double position);
    void step(int frames);

    double position() const { return position_; }
    double timeline() const;
    double in() const { return range_.in; }
    double out() const { return range_.out; }
    double length() const { return range_.length(); }
    bool reverse() const;
    bool finished() const { return finished_; }
    long long passes() const { return passes_; }
    bool visible() const;
    bool paused() const;
    bool held() const { return held_; }
    void resume() { held_ = false; }
    const ClipPlayback& playback() const { return playback_; }

private:
    double endPosition() const;
    void move(double delta);
    bool stopAtPauseCue(double delta);

    ClipPlayback playback_;
    PlayRange range_;
    double duration_ = 0.0;
    double framePeriod_ = 1.0 / 30.0;
    double position_ = 0.0;
    int leg_ = 1;
    long long wraps_ = 0;
    long long passes_ = 0;
    bool finished_ = false;
    double randomClock_ = 0.0;
    long long randomJumps_ = 0;
    bool held_ = false;
};

}
