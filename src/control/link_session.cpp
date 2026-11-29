#include "control/link_session.hpp"

#if defined(NYREXVJ_HAVE_ABLETON_LINK)

#include <ableton/Link.hpp>

#include <chrono>

namespace nvj {

namespace {

class AbletonLinkSession : public LinkSession {
public:
    explicit AbletonLinkSession(double bpm) : link_(bpm) {}

    void setEnabled(bool enabled) override {
        link_.enable(enabled);
    }

    void setStartStopSync(bool enabled) override {
        link_.enableStartStopSync(enabled);
    }

    LinkSample sample(double quantum) override {
        LinkSample result;
        result.valid = link_.isEnabled();
        if (!result.valid) {
            return result;
        }
        const std::chrono::microseconds time = link_.clock().micros();
        const ableton::Link::SessionState state = link_.captureAppSessionState();
        result.peers = static_cast<int>(link_.numPeers());
        result.time = std::chrono::duration<double>(time).count();
        result.bpm = state.tempo();
        result.phase = state.phaseAtTime(time, quantum);
        result.playing = state.isPlaying();
        return result;
    }

    void requestTempo(double bpm) override {
        ableton::Link::SessionState state = link_.captureAppSessionState();
        state.setTempo(bpm, link_.clock().micros());
        link_.commitAppSessionState(state);
    }

    void requestPlaying(bool playing) override {
        ableton::Link::SessionState state = link_.captureAppSessionState();
        state.setIsPlaying(playing, link_.clock().micros());
        link_.commitAppSessionState(state);
    }

private:
    ableton::Link link_;
};

}

bool abletonLinkBuilt() {
    return true;
}

std::unique_ptr<LinkSession> createLinkSession(double bpm) {
    return std::make_unique<AbletonLinkSession>(bpm);
}

}

#else

namespace nvj {

bool abletonLinkBuilt() {
    return false;
}

std::unique_ptr<LinkSession> createLinkSession(double) {
    return nullptr;
}

}

#endif
