#pragma once

#include <cstdint>

namespace nvj {

struct FollowSettings {
    double hardThreshold = 0.12;
    double deadZone = 0.012;
    double maxRateOffset = 0.02;
    double gainSeconds = 1.5;
    double filterSeconds = 0.35;
    double jumpThreshold = 0.30;
    double startTimeout = 1.5;
    double restartCooldown = 0.25;
    double stillSeconds = 0.3;
};

struct FollowInput {
    double wall = 0.0;
    double position = 0.0;
    double rangeIn = 0.0;
    double rangeOut = 0.0;
    double nominalSpeed = 1.0;
    bool reverse = false;
    bool paused = false;
    bool finished = false;
    bool loops = false;
    long long passes = 0;
    double latency = 0.0;
    double audioTimeline = 0.0;
    bool audioPrimed = false;
};

struct FollowOutput {
    bool audible = false;
    bool restart = false;
    double restartAt = 0.0;
    double rate = 1.0;
    double drift = 0.0;
    double rawDrift = 0.0;
    int reason = 0;
};

enum FollowReason {
    FollowNone = 0,
    FollowStart = 1,
    FollowJump = 2,
    FollowDrift = 3,
    FollowResume = 4,
    FollowStalled = 5
};

class AudioFollower {
public:
    void configure(const FollowSettings& settings) { settings_ = settings; }
    void reset();
    FollowOutput update(const FollowInput& input);
    double speed() const { return speed_; }
    unsigned long long restarts() const { return restarts_; }
    unsigned long long corrections() const { return corrections_; }

private:
    FollowSettings settings_;
    bool started_ = false;
    bool wasAudible_ = false;
    double lastWall_ = 0.0;
    double lastPosition_ = 0.0;
    long long lastPasses_ = 0;
    bool lastReverse_ = false;
    double speed_ = 1.0;
    double drift_ = 0.0;
    double lastRestartWall_ = -1.0e9;
    int strikes_ = 0;
    double still_ = 0.0;
    unsigned long long restarts_ = 0;
    unsigned long long corrections_ = 0;
};

}
