#include "audio/clip_audio_follow.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

void AudioFollower::reset() {
    started_ = false;
    wasAudible_ = false;
    speed_ = 1.0;
    drift_ = 0.0;
    strikes_ = 0;
    still_ = 0.0;
    lastRestartWall_ = -1.0e9;
}

FollowOutput AudioFollower::update(const FollowInput& in) {
    FollowOutput out;
    const double length = in.rangeOut - in.rangeIn;
    const double dt = in.wall - lastWall_;
    if (started_ && dt > 0.0 && dt <= 1.0 && std::fabs(in.position - lastPosition_) < 1.0e-9 && in.passes == lastPasses_) {
        still_ += dt;
    } else {
        still_ = 0.0;
    }
    const bool silent = in.reverse || in.paused || in.finished || !(in.nominalSpeed > 0.0) || still_ > settings_.stillSeconds;
    const bool continuous = started_ && dt > 0.0 && dt <= 0.25 && in.passes == lastPasses_ && in.reverse == lastReverse_;

    if (continuous && !silent) {
        const double measured = (in.position - lastPosition_) / dt;
        if (std::isfinite(measured) && measured > 0.0 && measured < 9.0) {
            speed_ += (measured - speed_) * 0.2;
        }
    } else if (!started_ || silent || !wasAudible_) {
        speed_ = std::isfinite(in.nominalSpeed) && in.nominalSpeed > 0.0 ? std::min(in.nominalSpeed, 8.0) : 1.0;
    }

    const double expected = lastPosition_ + speed_ * std::max(dt, 0.0);
    const bool jumped = started_ && !silent && wasAudible_ && in.passes == lastPasses_ && in.reverse == lastReverse_ && std::fabs(in.position - expected) > settings_.jumpThreshold + speed_ * 0.1;

    started_ = true;
    lastWall_ = in.wall;
    lastPosition_ = in.position;
    lastPasses_ = in.passes;
    lastReverse_ = in.reverse;

    if (silent) {
        wasAudible_ = false;
        out.audible = false;
        out.rate = 1.0;
        return out;
    }

    out.audible = true;
    const double target = in.position + in.latency * speed_;
    out.restartAt = std::max(target, 0.0);

    const auto restart = [&](int reason) {
        out.restart = true;
        out.reason = reason;
        lastRestartWall_ = in.wall;
        drift_ = 0.0;
        strikes_ = 0;
        ++restarts_;
    };

    if (!wasAudible_) {
        wasAudible_ = true;
        restart(FollowStart);
        out.rate = speed_;
        return out;
    }
    if (jumped) {
        restart(FollowJump);
        out.rate = speed_;
        return out;
    }

    const double sinceRestart = in.wall - lastRestartWall_;
    if (!in.audioPrimed) {
        if (sinceRestart > settings_.startTimeout) {
            restart(FollowStalled);
        }
        out.rate = speed_;
        return out;
    }
    if (sinceRestart < settings_.restartCooldown) {
        out.rate = speed_;
        return out;
    }

    double raw = in.audioTimeline - target;
    if (in.loops && length > 0.0) {
        raw = std::fmod(raw, length);
        if (raw > length * 0.5) {
            raw -= length;
        } else if (raw < -length * 0.5) {
            raw += length;
        }
    }
    out.rawDrift = raw;
    const double blend = dt > 0.0 ? std::min(1.0, dt / settings_.filterSeconds) : 0.0;
    drift_ += (raw - drift_) * blend;
    out.drift = drift_;

    if (std::fabs(raw) > settings_.hardThreshold) {
        ++strikes_;
        if (strikes_ >= 2) {
            restart(FollowDrift);
            out.rate = speed_;
            return out;
        }
    } else {
        strikes_ = 0;
    }

    double correction = 0.0;
    if (std::fabs(drift_) > settings_.deadZone) {
        correction = std::clamp(-drift_ / settings_.gainSeconds, -settings_.maxRateOffset, settings_.maxRateOffset);
        ++corrections_;
    }
    out.rate = speed_ * (1.0 + correction);
    return out;
}

}
