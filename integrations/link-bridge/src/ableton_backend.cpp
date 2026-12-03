#include "ableton_backend.hpp"

#include <ableton/Link.hpp>

#include <chrono>

namespace linkbridge {

namespace {

class AbletonBackend : public LinkBackend {
public:
    AbletonBackend(double tempo, bool startStopSync) : link_(tempo) {
        link_.enableStartStopSync(startStopSync);
        link_.enable(true);
    }

    BackendSample sample(double quantum) override {
        BackendSample out;
        out.enabled = link_.isEnabled();
        const std::chrono::microseconds time = link_.clock().micros();
        const ableton::Link::SessionState state = link_.captureAppSessionState();
        out.peers = link_.numPeers();
        out.tempo = state.tempo();
        out.beat = state.beatAtTime(time, quantum);
        out.playing = state.isPlaying();
        return out;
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

std::unique_ptr<LinkBackend> createAbletonBackend(double initialTempo, bool startStopSync) {
    return std::make_unique<AbletonBackend>(initialTempo, startStopSync);
}

const char* abletonSdkDescription() {
    return "Ableton Link SDK (GPL v2 or later)";
}

}
