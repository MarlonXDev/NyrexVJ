#include "core/dj_show.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

constexpr double kEpsilon = 1e-6;
constexpr double kCommandDebounce = 0.25;
constexpr double kDriftSeconds = 2.0;

const std::vector<DjCue>& noCues() {
    static const std::vector<DjCue> empty;
    return empty;
}

}

void DjShowRunner::resetPlayback() {
    song_ = -1;
    pending_ = -1;
    cueSetIndex_ = -1;
    held_ = false;
    clockLost_ = false;
    clockHeld_ = false;
    clockAccepted_ = false;
    everLocked_ = false;
    drifting_ = false;
    driftFor_ = 0.0;
    lostFor_ = 0.0;
    waitValid_ = false;
    nextCue_ = 0;
    lastPos_ = 0.0;
    anchor_ = 0.0;
    firedThisFrame_ = 0;
    queue_.clear();
    tracked_.clear();
}

void DjShowRunner::trace(DjTraceKind kind, int song, int cue, double position, float value) {
    DjTrace entry;
    entry.time = now_;
    entry.kind = kind;
    entry.song = song;
    entry.cue = cue;
    entry.position = position;
    entry.value = value;
    trace_.push_back(entry);
    while (trace_.size() > kDjTraceMax) {
        trace_.pop_front();
    }
}

size_t DjShowRunner::firstAfter(double position) const {
    const std::vector<DjCue>& list = cues();
    const auto it = std::upper_bound(list.begin(), list.end(), position + kEpsilon, [](double value, const DjCue& cue) { return value < cue.beat; });
    return static_cast<size_t>(it - list.begin());
}

const std::vector<DjCue>& DjShowRunner::cues() const {
    if (cueSetIndex_ < 0 || static_cast<size_t>(cueSetIndex_) >= set_.cueSets.size()) {
        return noCues();
    }
    return set_.cueSets[static_cast<size_t>(cueSetIndex_)].cues;
}

void DjShowRunner::setSet(const DjSet& set) {
    DjSet copy = set;
    for (DjCueSet& cueSet : copy.cueSets) {
        sortDjCues(cueSet.cues);
    }
    const bool keep = hasSet_ && set_.name == copy.name && song_ >= 0 && static_cast<size_t>(song_) < copy.songs.size() && static_cast<size_t>(song_) < set_.songs.size() && set_.songs[static_cast<size_t>(song_)].name == copy.songs[static_cast<size_t>(song_)].name;
    set_ = copy;
    hasSet_ = true;
    if (keep) {
        cueSetIndex_ = findDjCueSet(set_, set_.songs[static_cast<size_t>(song_)].cueSet);
        nextCue_ = firstAfter(lastPos_);
        if (pending_ >= static_cast<int>(set_.songs.size())) {
            pending_ = -1;
        }
        return;
    }
    resetPlayback();
}

void DjShowRunner::clearSet() {
    set_ = DjSet();
    hasSet_ = false;
    resetPlayback();
}

void DjShowRunner::setMode(DjMode mode) {
    if (mode == mode_) {
        return;
    }
    mode_ = mode;
    if (mode_ == DjMode::Off) {
        resetPlayback();
        manualOnly_ = false;
        return;
    }
    tracked_.clear();
}

void DjShowRunner::select(int song, DjReason reason) {
    if (!hasSet_ || mode_ == DjMode::Off || song < 0 || static_cast<size_t>(song) >= set_.songs.size()) {
        return;
    }
    pending_ = song;
    pendingSince_ = now_;
    waitValid_ = false;
    lastSelect_ = now_;
    trace(DjTraceKind::SongChosen, song, -1, 0.0, static_cast<float>(static_cast<int>(reason)));
}

void DjShowRunner::command(DjCommand command) {
    if (!hasSet_ || mode_ == DjMode::Off) {
        return;
    }
    const bool navigation = command == DjCommand::Next || command == DjCommand::Previous || command == DjCommand::Restart;
    if (navigation) {
        if (now_ - lastCommand_ < kCommandDebounce) {
            ++counters_.debounced;
            return;
        }
        lastCommand_ = now_;
    }
    ++counters_.commands;
    trace(DjTraceKind::Command, song_, -1, position(), static_cast<float>(static_cast<int>(command)));
    switch (command) {
    case DjCommand::Next: {
        const int base = pending_ >= 0 ? pending_ : song_;
        const int index = base + 1;
        if (static_cast<size_t>(index) < set_.songs.size()) {
            select(index, DjReason::Command);
        }
        break;
    }
    case DjCommand::Previous: {
        const int base = pending_ >= 0 ? pending_ : song_;
        if (base > 0) {
            select(base - 1, DjReason::Command);
        }
        break;
    }
    case DjCommand::Restart:
        if (song_ >= 0) {
            select(song_, DjReason::Command);
        }
        break;
    case DjCommand::Hold:
        held_ = true;
        break;
    case DjCommand::Resume:
        held_ = false;
        if (clockLost_) {
            clockAccepted_ = true;
        }
        break;
    case DjCommand::Release:
        releaseAll();
        break;
    case DjCommand::ManualOnly:
        manualOnly_ = true;
        break;
    case DjCommand::Automatic:
        manualOnly_ = false;
        break;
    }
}

void DjShowRunner::push(const DjMessage& message) {
    if (mode_ == DjMode::Off) {
        return;
    }
    if (queue_.size() >= kDjMaxMessages) {
        ++counters_.messagesDropped;
        return;
    }
    queue_.push_back(message);
}

void DjShowRunner::selectFromTrigger(int song, DjReason reason) {
    if (song == pending_ || (song == song_ && pending_ < 0)) {
        ++counters_.repeated;
        trace(DjTraceKind::Repeated, song, -1, position(), 0.0f);
        return;
    }
    if (now_ - lastSelect_ < kDjDebounceSeconds) {
        ++counters_.debounced;
        return;
    }
    select(song, reason);
}

void DjShowRunner::applyMessage(const DjMessage& message) {
    ++counters_.messages;
    for (const DjCommandBinding& binding : set_.commands) {
        if (djTriggerMatches(binding.trigger, message)) {
            command(binding.command);
            return;
        }
    }
    if (manualOnly_) {
        return;
    }
    for (size_t i = 0; i < set_.songs.size(); ++i) {
        for (const DjTrigger& trigger : set_.songs[i].triggers) {
            if (djTriggerMatches(trigger, message)) {
                selectFromTrigger(static_cast<int>(i), DjReason::Message);
                return;
            }
        }
    }
}

void DjShowRunner::processMessages(const DjFrame&) {
    std::vector<DjMessage> batch;
    batch.swap(queue_);
    for (const DjMessage& message : batch) {
        applyMessage(message);
    }
}

void DjShowRunner::evaluateTimecode(const DjFrame& frame) {
    if (manualOnly_ || !frame.timecodeValid || now_ - lastTimecodeSelect_ < kDjTimecodeGap) {
        return;
    }
    const auto contains = [&](int index) {
        if (index < 0 || static_cast<size_t>(index) >= set_.songs.size()) {
            return false;
        }
        for (const DjTrigger& trigger : set_.songs[static_cast<size_t>(index)].triggers) {
            if (djTimecodeMatches(trigger, frame.timecodeSeconds)) {
                return true;
            }
        }
        return false;
    };
    if (contains(song_) || contains(pending_)) {
        return;
    }
    for (size_t i = 0; i < set_.songs.size(); ++i) {
        if (contains(static_cast<int>(i))) {
            lastTimecodeSelect_ = now_;
            select(static_cast<int>(i), DjReason::Timecode);
            return;
        }
    }
}

void DjShowRunner::trackClock(const DjFrame& frame) {
    const bool real = frame.source != SyncSource::Manual;
    const bool locked = real && frame.lock == LockState::Locked;
    if (locked) {
        everLocked_ = true;
        clockAccepted_ = false;
        if (clockLost_) {
            clockLost_ = false;
            ++counters_.clockReturns;
            reanchorUntil_ = now_ + kDjReanchorSeconds;
            trace(DjTraceKind::ClockBack, song_, -1, position(), static_cast<float>(lostFor_));
        }
        lostFor_ = 0.0;
        clockHeld_ = false;
        if (std::fabs(frame.phaseError) > kDjDriftWarnBeats) {
            driftFor_ += frame.dt;
            drifting_ = driftFor_ >= kDriftSeconds;
        } else {
            driftFor_ = 0.0;
            drifting_ = false;
        }
        return;
    }
    driftFor_ = 0.0;
    drifting_ = false;
    if (everLocked_) {
        const bool gone = frame.lock == LockState::Lost || frame.lock == LockState::Searching || !real;
        if (gone && !clockLost_) {
            clockLost_ = true;
            lostFor_ = 0.0;
            ++counters_.clockLosses;
            trace(DjTraceKind::ClockLost, song_, -1, position(), 0.0f);
        }
        if (clockLost_) {
            lostFor_ += frame.dt;
        }
    }
    clockHeld_ = clockLost_ && !clockAccepted_ && lostFor_ >= set_.options.lossSeconds;
}

void DjShowRunner::startSong(const DjFrame& frame, double anchor, bool forced) {
    song_ = pending_;
    pending_ = -1;
    waitValid_ = false;
    cueSetIndex_ = findDjCueSet(set_, set_.songs[static_cast<size_t>(song_)].cueSet);
    anchor_ = anchor;
    lastBeat_ = frame.beat;
    lastPos_ = std::min(0.0, frame.beat - anchor);
    lastJumps_ = frame.clockJumps;
    nextCue_ = 0;
    if (!set_.options.handUntilReleased) {
        tracked_.clear();
    }
    ++counters_.songsStarted;
    if (forced) {
        ++counters_.songsForced;
    }
    trace(forced ? DjTraceKind::SongForced : DjTraceKind::SongStarted, song_, -1, 0.0, static_cast<float>(frame.beat - anchor));
}

void DjShowRunner::tryStart(const DjFrame& frame) {
    if (pending_ < 0) {
        return;
    }
    const double bar = static_cast<double>(std::max(1, frame.beatsPerBar));
    const bool clockOk = frame.running && std::isfinite(frame.beat) && std::isfinite(frame.bpm) && frame.bpm >= 1.0 && (frame.lock == LockState::Locked || frame.lock == LockState::Free);
    if (set_.options.start == DjStart::Now) {
        startSong(frame, frame.beat, false);
        return;
    }
    if (!clockOk) {
        startSong(frame, frame.beat, true);
        return;
    }
    if (!waitValid_) {
        waitTarget_ = std::ceil(frame.beat / bar - kEpsilon) * bar;
        const double wait = (waitTarget_ - frame.beat) * 60.0 / frame.bpm;
        startWait_ = std::min(kDjMaxStartWait, wait * 1.5 + 0.5);
        pendingSince_ = frame.time;
        waitValid_ = true;
    } else if (frame.beat < waitTarget_ - bar - kEpsilon) {
        waitTarget_ = std::ceil(frame.beat / bar - kEpsilon) * bar;
    }
    if (frame.beat >= waitTarget_ - kEpsilon) {
        startSong(frame, waitTarget_, false);
        return;
    }
    if (frame.time - pendingSince_ >= startWait_) {
        startSong(frame, frame.beat, true);
    }
}

void DjShowRunner::checkHands(DjShowHost& host) {
    for (auto& entry : tracked_) {
        if (entry.second.overridden) {
            continue;
        }
        float value = 0.0f;
        if (host.read(entry.first, value) && std::fabs(value - entry.second.wanted) > kDjHandTolerance) {
            entry.second.overridden = true;
            ++counters_.handMoves;
            trace(DjTraceKind::HandMove, song_, -1, lastPos_, value);
        }
    }
}

void DjShowRunner::fire(size_t index, DjShowHost& host) {
    const DjCue& cue = cues()[index];
    const DjTargetKind kind = host.kind(cue.target);
    if (kind == DjTargetKind::Unknown) {
        ++counters_.refused;
        trace(DjTraceKind::Refused, song_, static_cast<int>(index), cue.beat, cue.value);
        return;
    }
    float value = cue.value;
    if (kind == DjTargetKind::Trigger) {
        value = 1.0f;
    } else if (kind == DjTargetKind::Toggle) {
        value = value >= 0.5f ? 1.0f : 0.0f;
    }
    if (kind != DjTargetKind::Trigger) {
        const auto it = tracked_.find(cue.target);
        if (it != tracked_.end() && it->second.overridden) {
            ++counters_.blockedHand;
            trace(DjTraceKind::BlockedHand, song_, static_cast<int>(index), cue.beat, value);
            return;
        }
    }
    if (mode_ == DjMode::DryRun) {
        ++counters_.dry;
        trace(DjTraceKind::Dry, song_, static_cast<int>(index), cue.beat, value);
        return;
    }
    if (!host.write(cue.target, value, set_.options.exactLaunch)) {
        ++counters_.refused;
        trace(DjTraceKind::Refused, song_, static_cast<int>(index), cue.beat, value);
        return;
    }
    ++counters_.fired;
    trace(DjTraceKind::Fired, song_, static_cast<int>(index), cue.beat, value);
    if (kind != DjTargetKind::Trigger && (tracked_.size() < kDjMaxTracked || tracked_.count(cue.target) > 0)) {
        float read = value;
        if (!host.read(cue.target, read)) {
            read = value;
        }
        Tracked entry;
        entry.wanted = read;
        tracked_[cue.target] = entry;
    }
}

void DjShowRunner::drive(const DjFrame& frame, DjShowHost& host) {
    bpm_ = frame.bpm;
    beatsPerBar_ = std::max(1, frame.beatsPerBar);
    if (mode_ == DjMode::Live) {
        checkHands(host);
    }
    double pos = frame.beat - anchor_;
    const bool suppress = held_ || clockHeld_ || !frame.allowed;
    const double dBeat = frame.beat - lastBeat_;
    const double stepSeconds = std::fabs(dBeat) * 60.0 / std::max(frame.bpm, 1.0);
    const bool jump = frame.clockJumps != lastJumps_ || stepSeconds > kDjMaxStepSeconds;
    const std::vector<DjCue>& list = cues();
    firedThisFrame_ = 0;
    if (jump) {
        const double previous = lastPos_;
        if (clockLost_ || now_ < reanchorUntil_) {
            double anchor = frame.beat - previous;
            if (set_.options.start == DjStart::NextBar) {
                const double bar = static_cast<double>(beatsPerBar_);
                anchor = std::round(anchor / bar) * bar;
            }
            anchor_ = anchor;
            pos = frame.beat - anchor_;
            ++counters_.reanchors;
            trace(DjTraceKind::Reanchor, song_, -1, pos, static_cast<float>(pos - previous));
            if (pos > previous + kEpsilon) {
                const size_t from = firstAfter(previous);
                const size_t to = firstAfter(pos);
                if (to > from) {
                    counters_.skippedJump += to - from;
                    trace(DjTraceKind::SkippedJump, song_, static_cast<int>(from), pos, static_cast<float>(to - from));
                }
                nextCue_ = firstAfter(pos);
            }
        } else if (pos > previous + kEpsilon) {
            const size_t from = firstAfter(previous);
            const size_t to = firstAfter(pos);
            if (to > from) {
                counters_.skippedJump += to - from;
                trace(DjTraceKind::SkippedJump, song_, static_cast<int>(from), pos, static_cast<float>(to - from));
            }
            nextCue_ = firstAfter(pos);
        } else if (pos < previous - kEpsilon) {
            ++counters_.rewinds;
            trace(DjTraceKind::Rewind, song_, -1, pos, static_cast<float>(previous - pos));
            nextCue_ = firstAfter(pos);
        } else {
            nextCue_ = firstAfter(pos);
        }
    } else {
        while (nextCue_ < list.size() && list[nextCue_].beat <= pos + kEpsilon) {
            if (suppress) {
                ++counters_.skippedHold;
                trace(DjTraceKind::SkippedHold, song_, static_cast<int>(nextCue_), list[nextCue_].beat, list[nextCue_].value);
                ++nextCue_;
                continue;
            }
            if (firedThisFrame_ >= kDjMaxFiresPerFrame) {
                break;
            }
            fire(nextCue_, host);
            ++firedThisFrame_;
            ++nextCue_;
        }
    }
    lastPos_ = pos;
    lastBeat_ = frame.beat;
    lastJumps_ = frame.clockJumps;
}

void DjShowRunner::update(const DjFrame& frame, DjShowHost& host) {
    ++counters_.frames;
    now_ = frame.time;
    allowed_ = frame.allowed;
    if (mode_ == DjMode::Off || !hasSet_ || set_.songs.empty()) {
        queue_.clear();
        return;
    }
    processMessages(frame);
    evaluateTimecode(frame);
    trackClock(frame);
    if (!std::isfinite(frame.beat) || !std::isfinite(frame.bpm)) {
        return;
    }
    tryStart(frame);
    if (song_ >= 0) {
        drive(frame, host);
    }
}

void DjShowRunner::release(const std::string& target) {
    tracked_.erase(target);
}

void DjShowRunner::releaseAll() {
    tracked_.clear();
}

bool DjShowRunner::overridden(const std::string& target) const {
    const auto it = tracked_.find(target);
    return it != tracked_.end() && it->second.overridden;
}

size_t DjShowRunner::overriddenCount() const {
    size_t count = 0;
    for (const auto& entry : tracked_) {
        if (entry.second.overridden) {
            ++count;
        }
    }
    return count;
}

DjState DjShowRunner::state() const {
    if (mode_ == DjMode::Off) {
        return DjState::Off;
    }
    if (!hasSet_ || set_.songs.empty()) {
        return DjState::NoSet;
    }
    if (song_ < 0) {
        return pending_ >= 0 ? DjState::Waiting : DjState::Idle;
    }
    if (clockHeld_) {
        return DjState::ClockHeld;
    }
    if (held_ || !allowed_) {
        return DjState::Held;
    }
    return DjState::Playing;
}

int DjShowRunner::bar() const {
    if (song_ < 0) {
        return 1;
    }
    return static_cast<int>(std::floor(std::max(0.0, lastPos_) / beatsPerBar_)) + 1;
}

int DjShowRunner::beatInBar() const {
    if (song_ < 0) {
        return 1;
    }
    return static_cast<int>(std::floor(std::fmod(std::max(0.0, lastPos_), static_cast<double>(beatsPerBar_)))) + 1;
}

double DjShowRunner::beatsToNextCue() const {
    const std::vector<DjCue>& list = cues();
    if (song_ < 0 || nextCue_ >= list.size()) {
        return -1.0;
    }
    return std::max(0.0, list[nextCue_].beat - lastPos_);
}

}
