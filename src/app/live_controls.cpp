#include "app/app.hpp"

#include <algorithm>
#include <limits>

namespace nvj {

namespace {

constexpr double kLongestNudge = 10.0;

}

float App::liveControlValue(ControlItem item, int index) const {
    const auto flag = [](bool on) { return on ? 1.0f : 0.0f; };
    switch (item) {
    case ControlItem::Playing:
        return flag(!engine_.paused);
    case ControlItem::TempoNudgeDown:
        return flag(tempoNudge_[0]);
    case ControlItem::TempoNudgeUp:
        return flag(tempoNudge_[1]);
    case ControlItem::RecordStart:
    case ControlItem::RecordStop:
    case ControlItem::RecordToggle:
        return flag(recorder_.active() || recordArmed_);
    case ControlItem::StreamStart:
    case ControlItem::StreamStop:
    case ControlItem::StreamToggle:
        return flag(streamOut_.active());
    case ControlItem::OutputFreeze:
        return flag(index > 0 ? outputs_.frozen(index - 1) : engine_.stillPicture() && !engine_.holdingForNewShow());
    case ControlItem::EmergencyPicture:
        return flag(engine_.emergencyPicture());
    case ControlItem::DeckPrepare:
    case ControlItem::DeckTake:
        return flag(engine_.preparedDeck() >= 0);
    case ControlItem::TimelinePlay:
        return flag(timeline_.runner().advancing());
    case ControlItem::TimelinePosition: {
        const double length = timelineLength(timeline_.timeline());
        return length > 0.0 ? static_cast<float>(std::clamp(timelinePosition() / length, 0.0, 1.0)) : 0.0f;
    }
    case ControlItem::LightMaster:
        return settings_.dmx.lightLevel;
    case ControlItem::LightBlackout:
        return flag(lightBlackout_);
    case ControlItem::LookBlend:
        return lookBlend_;
    case ControlItem::SliceEnable:
        return flag(sliceEnabled(index / kMaxSlices, index % kMaxSlices));
    default:
        return 0.0f;
    }
}

void App::setLiveControl(ControlItem item, int index, float value) {
    const bool on = value >= 0.5f;
    switch (item) {
    case ControlItem::Playing:
        engine_.paused = !on;
        break;
    case ControlItem::TempoNudgeDown:
    case ControlItem::TempoNudgeUp: {
        const size_t side = item == ControlItem::TempoNudgeUp ? 1 : 0;
        tempoNudge_[side] = on;
        tempoNudgeTime_[side] = 0.0;
        break;
    }
    case ControlItem::OutputFreeze:
        if (index > 0) {
            outputs_.setFrozen(index - 1, on);
        } else if (on != (engine_.stillPicture() && !engine_.holdingForNewShow())) {
            toggleStillPicture();
        }
        break;
    case ControlItem::EmergencyPicture:
        if (on != engine_.emergencyPicture()) {
            toggleEmergencyPicture();
        }
        break;
    case ControlItem::LightMaster:
        settings_.dmx.lightLevel = std::clamp(value, 0.0f, 1.0f);
        break;
    case ControlItem::LightBlackout:
        lightBlackout_ = on;
        break;
    case ControlItem::LookRecall:
        recallLook(index, !automating_);
        break;
    case ControlItem::LookNext:
    case ControlItem::LookPrevious:
        stepLook(item == ControlItem::LookNext ? 1 : -1, !automating_);
        break;
    case ControlItem::LookBlend:
        blendLooks(value);
        break;
    case ControlItem::DeckSelect:
        switchDeckTo(index);
        break;
    default:
        liveRequests_.push_back({item, index, value});
        break;
    }
}

void App::seekTimelineCue(bool forward) {
    const double here = timelinePosition();
    double best = forward ? std::numeric_limits<double>::max() : 0.0;
    bool found = !forward;
    for (const Cue& cue : sync_.cues()) {
        if (forward && cue.seconds > here + 0.001 && cue.seconds < best) {
            best = cue.seconds;
            found = true;
        } else if (!forward && cue.seconds < here - 0.25 && cue.seconds > best) {
            best = cue.seconds;
        }
    }
    if (found) {
        timelineSeek(best);
    }
}

void App::serviceLiveControls(double dt) {
    for (size_t side = 0; side < tempoNudge_.size(); ++side) {
        if (!tempoNudge_[side]) {
            continue;
        }
        tempoNudgeTime_[side] += dt;
        if (tempoNudgeTime_[side] > kLongestNudge) {
            tempoNudge_[side] = false;
            continue;
        }
        const double share = static_cast<double>(settings_.nudgePercent) / 100.0;
        engine_.shiftBeat((side == 1 ? share : -share) * dt * static_cast<double>(engine_.comp.bpm) / 60.0);
    }
    const std::vector<LiveRequest> requests = std::exchange(liveRequests_, {});
    TimelineRunner& runner = timeline_.runner();
    for (const LiveRequest& request : requests) {
        const bool on = request.value >= 0.5f;
        switch (request.item) {
        case ControlItem::RecordStart:
            requestRecording();
            break;
        case ControlItem::RecordStop:
        case ControlItem::RecordToggle:
            if (recorder_.active()) {
                stopRecording();
            } else if (recordArmed_) {
                recordArmed_ = false;
            } else if (request.item == ControlItem::RecordToggle) {
                requestRecording();
            }
            break;
        case ControlItem::StreamStart:
            startStreamOut();
            break;
        case ControlItem::StreamStop:
            stopStreamOut();
            break;
        case ControlItem::StreamToggle:
            if (streamOut_.active()) {
                stopStreamOut();
            } else {
                startStreamOut();
            }
            break;
        case ControlItem::TimelinePlay:
            if (on && !settings_.timelineEnabled) {
                settings_.timelineEnabled = true;
                timelinePlayPending_ = true;
            } else if (on) {
                runner.play();
            } else {
                runner.pause();
            }
            break;
        case ControlItem::TimelineStop:
            timelinePlayPending_ = false;
            runner.stop();
            break;
        case ControlItem::TimelineNextCue:
        case ControlItem::TimelinePreviousCue:
            seekTimelineCue(request.item == ControlItem::TimelineNextCue);
            break;
        case ControlItem::SliceEnable:
            setSliceEnabled(request.index / kMaxSlices, request.index % kMaxSlices, on);
            break;
        case ControlItem::VenueRecall:
            requestVenue(request.index);
            break;
        case ControlItem::DjNext:
            nextDj();
            break;
        case ControlItem::DjPrevious:
            previousDj();
            break;
        case ControlItem::DeckPrepare:
            if (on != (engine_.preparedDeck() >= 0)) {
                toggleDeckPreparing();
            }
            break;
        case ControlItem::DeckTake:
            takeDeckOnAir();
            break;
        case ControlItem::TimelinePosition:
            timelineSeek(static_cast<double>(std::clamp(request.value, 0.0f, 1.0f)) * timelineLength(timeline_.timeline()));
            break;
        default:
            break;
        }
    }
    serviceVenueRequest();
    if (requests.empty() && timelinePlayPending_ && runner.config().enabled) {
        timelinePlayPending_ = false;
        runner.play();
    }
}

}
