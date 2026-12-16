#include "check.hpp"
#include "control/link_session.hpp"
#include "control/sync_system.hpp"
#include "core/beat_clock.hpp"
#include "core/link_tracker.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace {

bool near(double a, double b, double tolerance) {
    return std::fabs(a - b) <= tolerance;
}

double circular(double a, double b, double modulus) {
    double d = std::fmod(a - b, modulus);
    if (d < 0.0) {
        d += modulus;
    }
    return std::min(d, modulus - d);
}

struct Timeline {
    double time = 100.0;
    double beat = 0.0;
    double bpm = 124.0;
    int peers = 1;
    bool playing = false;

    void advance(double dt) {
        time += dt;
        beat += dt * bpm / 60.0;
    }

    nvj::LinkSample sample(double quantum) const {
        nvj::LinkSample s;
        s.valid = true;
        s.peers = peers;
        s.time = time;
        s.bpm = bpm;
        s.phase = std::fmod(beat, quantum);
        s.playing = playing;
        return s;
    }
};

struct FakeState {
    Timeline line;
    bool enabled = false;
    bool startStop = false;
    int enableCalls = 0;
    int samples = 0;
    int tempoRequests = 0;
    double lastTempo = 0.0;
    int playingRequests = 0;
    bool lastPlaying = false;

    void advance(double dt) {
        line.advance(dt);
    }
};

class FakeLink : public nvj::LinkSession {
public:
    explicit FakeLink(std::shared_ptr<FakeState> state) : state_(std::move(state)) {}

    void setEnabled(bool enabled) override {
        state_->enabled = enabled;
        ++state_->enableCalls;
    }

    void setStartStopSync(bool enabled) override {
        state_->startStop = enabled;
    }

    nvj::LinkSample sample(double quantum) override {
        ++state_->samples;
        if (!state_->enabled) {
            return nvj::LinkSample{};
        }
        return state_->line.sample(quantum);
    }

    void requestTempo(double bpm) override {
        ++state_->tempoRequests;
        state_->lastTempo = bpm;
        state_->line.bpm = bpm;
    }

    void requestPlaying(bool playing) override {
        ++state_->playingRequests;
        state_->lastPlaying = playing;
        state_->line.playing = playing;
    }

private:
    std::shared_ptr<FakeState> state_;
};

struct Rig {
    nvj::SyncSystem system;
    nvj::BeatClock clock;
    std::shared_ptr<FakeState> state = std::make_shared<FakeState>();
    nvj::SyncConfig config;
    double now = 1000.0;
    const double dt = 1.0 / 60.0;
    bool paused = false;

    Rig() {
        system.setLinkSession(std::make_unique<FakeLink>(state));
        config.mode = nvj::SyncMode::Auto;
        config.link = true;
        system.configure(config);
    }

    void step() {
        now += dt;
        state->advance(dt);
        system.configure(config);
        system.update(dt, {}, clock, now);
        bool playing = !paused;
        if (system.syncLinkTransport(playing)) {
            paused = !playing;
        }
        clock.advance(dt, !paused);
    }

    void run(double seconds) {
        const double end = now + seconds;
        while (now < end) {
            step();
        }
    }

    double phaseError() const {
        return circular(clock.beat(), std::fmod(state->line.beat + dt * state->line.bpm / 60.0, 4.0), 4.0);
    }
};

nvj::SyncObservation presence(nvj::SyncSource source, double bpm) {
    nvj::SyncObservation o;
    o.source = source;
    o.hasTempo = true;
    o.bpm = bpm;
    return o;
}

void testNames() {
    CHECK(nvj::kSyncSourceCount == 9);
    CHECK(nvj::syncModeFromName("link") == nvj::SyncMode::Link);
    CHECK(std::string(nvj::syncModeName(nvj::SyncMode::Link)) == "link");
    CHECK(nvj::modeSource(nvj::SyncMode::Link) == nvj::SyncSource::Link);
    CHECK(std::string(nvj::syncSourceName(nvj::SyncSource::Link)) == "Ableton Link");
    for (int i = 0; i <= static_cast<int>(nvj::SyncMode::Link); ++i) {
        const nvj::SyncMode mode = static_cast<nvj::SyncMode>(i);
        CHECK(nvj::syncModeFromName(nvj::syncModeName(mode)) == mode);
    }
    CHECK(nvj::syncModeFromName("djlink") == nvj::SyncMode::DjLink);
    CHECK(nvj::syncModeFromName("network") == nvj::SyncMode::Network);
    CHECK(nvj::syncModeFromName("midiclock") == nvj::SyncMode::MidiClock);
    CHECK(nvj::syncModeFromName("nonsense") == nvj::SyncMode::Auto);
    CHECK(nvj::syncModeFromName(nullptr) == nvj::SyncMode::Auto);
    CHECK(static_cast<int>(nvj::SyncSource::Network) == 5);
    CHECK(static_cast<int>(nvj::SyncSource::Link) == 6);
}

void testTrackerBasics() {
    nvj::LinkTracker tracker;
    nvj::SyncObservation o;
    CHECK(tracker.status() == nvj::LinkStatus::Off);
    CHECK(!tracker.takeObservation(o, true));
    tracker.update(nvj::LinkSample{});
    CHECK(tracker.status() == nvj::LinkStatus::Off);
    CHECK(!tracker.takeObservation(o, true));

    Timeline line;
    line.peers = 0;
    tracker.update(line.sample(4.0));
    CHECK(tracker.status() == nvj::LinkStatus::Alone);
    CHECK(tracker.enabled());
    CHECK(!tracker.connected());
    CHECK(!tracker.takeObservation(o, true));

    line.peers = 2;
    line.advance(0.02);
    tracker.update(line.sample(4.0));
    CHECK(tracker.status() == nvj::LinkStatus::Connected);
    CHECK(tracker.peers() == 2);
    CHECK(tracker.joins() == 2);
    CHECK(tracker.takeObservation(o, true));
    CHECK(o.source == nvj::SyncSource::Link);
    CHECK(o.hasTempo && near(o.bpm, 124.0, 1.0e-9));
    CHECK(o.hasPhase);
    CHECK(o.modulus == 4);
    CHECK(near(o.beat, std::fmod(line.beat, 4.0), 1.0e-9));
    CHECK(near(o.age, 0.0, 1.0e-12));
    CHECK(o.jump);
    CHECK(!tracker.takeObservation(o, true));

    line.advance(0.016);
    tracker.update(line.sample(4.0));
    CHECK(tracker.takeObservation(o, true));
    CHECK(!o.jump);
    CHECK(tracker.jumps() == 0);

    line.advance(0.016);
    tracker.update(line.sample(4.0));
    CHECK(tracker.takeObservation(o, false));
    CHECK(o.modulus == 1);
    CHECK(o.beat >= 0.0 && o.beat < 1.0);
    CHECK(near(o.beat, std::fmod(line.beat, 1.0), 1.0e-9));

    line.peers = 1;
    line.advance(0.016);
    tracker.update(line.sample(4.0));
    CHECK(tracker.leaves() == 1);
    CHECK(tracker.peers() == 1);

    line.peers = 0;
    line.advance(0.016);
    tracker.update(line.sample(4.0));
    CHECK(tracker.leaves() == 2);
    CHECK(tracker.status() == nvj::LinkStatus::Alone);
    CHECK(!tracker.takeObservation(o, true));

    line.peers = 1;
    line.advance(0.5);
    tracker.update(line.sample(4.0));
    CHECK(tracker.takeObservation(o, true));
    CHECK(o.jump);
    CHECK(tracker.joins() == 3);

    tracker.update(nvj::LinkSample{});
    CHECK(tracker.status() == nvj::LinkStatus::Off);
    CHECK(tracker.joins() == 0);
    CHECK(tracker.peers() == 0);
}

void testTrackerQuantumAndJumps() {
    nvj::LinkTracker tracker;
    nvj::SyncObservation o;
    CHECK(tracker.quantum() == nvj::kLinkQuantumDefault);
    tracker.setQuantum(99);
    CHECK(tracker.quantum() == nvj::kLinkQuantumMax);
    tracker.setQuantum(-3);
    CHECK(tracker.quantum() == nvj::kLinkQuantumMin);
    tracker.setQuantum(8);
    CHECK(tracker.quantum() == 8);

    Timeline line;
    line.beat = 13.37;
    tracker.update(line.sample(8.0));
    CHECK(tracker.takeObservation(o, true));
    CHECK(o.modulus == 8);
    CHECK(o.beat >= 0.0 && o.beat < 8.0);
    for (int i = 0; i < 600; ++i) {
        line.advance(1.0 / 60.0);
        tracker.update(line.sample(8.0));
        CHECK(tracker.takeObservation(o, true));
        CHECK(!o.jump);
    }
    CHECK(tracker.jumps() == 0);

    line.bpm = 140.0;
    for (int i = 0; i < 300; ++i) {
        line.advance(1.0 / 60.0);
        tracker.update(line.sample(8.0));
        tracker.takeObservation(o, true);
        CHECK(!o.jump);
    }
    CHECK(tracker.tempoChanges() == 1);
    CHECK(near(tracker.bpm(), 140.0, 1.0e-9));
    CHECK(tracker.jumps() == 0);

    line.beat += 1.3;
    line.advance(1.0 / 60.0);
    tracker.update(line.sample(8.0));
    CHECK(tracker.takeObservation(o, true));
    CHECK(o.jump);
    CHECK(tracker.jumps() == 1);
    line.advance(1.0 / 60.0);
    tracker.update(line.sample(8.0));
    CHECK(tracker.takeObservation(o, true));
    CHECK(!o.jump);

    tracker.setQuantum(4);
    line.advance(1.0 / 60.0);
    tracker.update(line.sample(4.0));
    CHECK(tracker.takeObservation(o, true));
    CHECK(o.jump);
    CHECK(o.modulus == 4);

    nvj::LinkSample bad = line.sample(4.0);
    bad.bpm = 0.0;
    line.advance(1.0 / 60.0);
    bad.time = line.time;
    bad.phase = std::fmod(line.beat, 4.0);
    tracker.update(bad);
    CHECK(tracker.takeObservation(o, true));
    CHECK(o.hasTempo);
    CHECK(near(o.bpm, 140.0, 1.0e-9));
    nvj::LinkSample nan = line.sample(4.0);
    nan.phase = std::nan("");
    tracker.update(nan);
    CHECK(!tracker.takeObservation(o, true));
}

void testTrackerTransport() {
    nvj::LinkTracker tracker;
    Timeline line;
    bool playing = true;
    tracker.update(line.sample(4.0));
    line.playing = true;
    line.advance(0.016);
    tracker.update(line.sample(4.0));
    CHECK(!tracker.takeTransport(playing));
    CHECK(tracker.starts() == 0);

    tracker.setStartStop(true);
    line.advance(0.016);
    tracker.update(line.sample(4.0));
    CHECK(!tracker.takeTransport(playing));
    line.playing = false;
    line.advance(0.016);
    tracker.update(line.sample(4.0));
    CHECK(tracker.takeTransport(playing));
    CHECK(!playing);
    CHECK(!tracker.takeTransport(playing));
    CHECK(tracker.stops() == 1);
    line.playing = true;
    line.advance(0.016);
    tracker.update(line.sample(4.0));
    CHECK(tracker.takeTransport(playing));
    CHECK(playing);
    CHECK(tracker.starts() == 1);

    line.peers = 0;
    line.advance(0.016);
    tracker.update(line.sample(4.0));
    line.playing = false;
    line.peers = 1;
    line.advance(0.016);
    tracker.update(line.sample(4.0));
    CHECK(!tracker.takeTransport(playing));
    CHECK(!tracker.playing());

    bool out = false;
    CHECK(!tracker.takeLocalPlaying(true, out));
    CHECK(!tracker.takeLocalPlaying(true, out));
    CHECK(tracker.takeLocalPlaying(false, out) == false);
    CHECK(tracker.takeLocalPlaying(true, out));
    CHECK(out);
    CHECK(tracker.transportSent() == 1);
    CHECK(!tracker.takeLocalPlaying(true, out));

    tracker.noteLocalPlaying(false);
    CHECK(!tracker.takeLocalPlaying(false, out));
    tracker.setStartStop(false);
    CHECK(!tracker.takeLocalPlaying(true, out));
    CHECK(!tracker.takeLocalPlaying(false, out));
}

void testTrackerTempoSend() {
    nvj::LinkTracker tracker;
    Timeline line;
    double out = 0.0;
    tracker.update(line.sample(4.0));
    CHECK(!tracker.takeTempoToSend(130.0, false, out));

    tracker.setSendTempo(true);
    CHECK(tracker.takeTempoToSend(130.0, false, out));
    CHECK(near(out, 130.0, 1.0e-9));
    CHECK(tracker.tempoSent() == 1);
    CHECK(!tracker.takeTempoToSend(130.0, false, out));
    line.bpm = 130.0;
    for (int i = 0; i < 120; ++i) {
        line.advance(1.0 / 60.0);
        tracker.update(line.sample(4.0));
        CHECK(!tracker.takeTempoToSend(130.04, false, out));
    }
    CHECK(tracker.takeTempoToSend(133.0, false, out));
    CHECK(near(out, 133.0, 1.0e-9));
    line.bpm = 133.0;
    line.advance(0.1);
    tracker.update(line.sample(4.0));
    CHECK(!tracker.takeTempoToSend(136.0, false, out));
    line.advance(0.6);
    tracker.update(line.sample(4.0));
    CHECK(tracker.takeTempoToSend(136.0, false, out));
    line.bpm = 136.0;

    line.bpm = 150.0;
    for (int i = 0; i < 300; ++i) {
        line.advance(1.0 / 60.0);
        tracker.update(line.sample(4.0));
        CHECK(!tracker.takeTempoToSend(136.0, false, out));
    }
    CHECK(tracker.tempoSent() == 3);

    line.advance(1.0);
    tracker.update(line.sample(4.0));
    CHECK(!tracker.takeTempoToSend(170.0, true, out));
    CHECK(!tracker.takeTempoToSend(170.0, false, out));
    CHECK(tracker.takeTempoToSend(175.0, false, out));
    CHECK(near(out, 175.0, 1.0e-9));
    CHECK(!tracker.takeTempoToSend(std::nan(""), false, out));

    tracker.setSendTempo(false);
    line.advance(1.0);
    tracker.update(line.sample(4.0));
    CHECK(!tracker.takeTempoToSend(200.0, false, out));
    tracker.setSendTempo(true);
    CHECK(tracker.takeTempoToSend(200.0, false, out));
    line.advance(1.0);
    line.bpm = 200.0;
    tracker.update(line.sample(4.0));
    CHECK(!tracker.takeTempoToSend(500.0, true, out));
    CHECK(tracker.takeTempoToSend(300.0, false, out));
    CHECK(near(out, 300.0, 1.0e-9));
}

void testDefaultsSendNothing() {
    Rig rig;
    rig.state->line.peers = 1;
    rig.run(8.0);
    CHECK(rig.state->tempoRequests == 0);
    CHECK(rig.state->playingRequests == 0);
    CHECK(!rig.state->startStop);
    CHECK(rig.state->enabled);
    CHECK(rig.clock.active() == nvj::SyncSource::Link);

    Rig off;
    off.config.link = false;
    off.run(2.0);
    CHECK(off.state->samples == 0);
    CHECK(!off.state->enabled);
    CHECK(off.clock.active() == nvj::SyncSource::Manual);
    CHECK(off.system.linkStatus() == nvj::LinkStatus::Off);
    CHECK(off.state->tempoRequests == 0);
}

void testFollowAndLock() {
    Rig rig;
    rig.state->line.peers = 1;
    rig.state->line.bpm = 127.0;
    rig.state->line.beat = 2.6;
    rig.run(1.0);
    CHECK(rig.clock.active() == nvj::SyncSource::Link);
    CHECK(rig.system.linkStatus() == nvj::LinkStatus::Connected);
    rig.run(4.0);
    CHECK(rig.clock.locked());
    CHECK(near(rig.clock.bpm(), 127.0, 0.05));
    std::printf("link follow phase error %.4f beats\n", rig.phaseError());
    CHECK(rig.phaseError() < 0.03);

    rig.state->line.bpm = 119.5;
    rig.run(3.0);
    CHECK(near(rig.clock.bpm(), 119.5, 0.05));
    CHECK(rig.phaseError() < 0.03);
    CHECK(rig.clock.locked());

    rig.state->line.beat += 1.7;
    rig.run(0.5);
    CHECK(rig.phaseError() < 0.05);
    CHECK(rig.system.link().jumps() == 1);
    CHECK(rig.system.link().tempoChanges() == 1);

    rig.config.linkQuantum = 3;
    rig.run(2.0);
    CHECK(rig.system.link().quantum() == 3);
    CHECK(circular(rig.clock.beat(), std::fmod(rig.state->line.beat + rig.dt * rig.state->line.bpm / 60.0, 3.0), 3.0) < 0.05);

    rig.config.linkQuantum = 4;
    rig.config.latencyMs = 100.0;
    rig.run(3.0);
    const double expected = std::fmod(rig.state->line.beat + (0.1 + rig.dt) * 119.5 / 60.0, 4.0);
    CHECK(circular(rig.clock.beat(), expected, 4.0) < 0.05);
}

void testPriority() {
    Rig rig;
    rig.state->line.peers = 1;
    rig.run(2.0);
    CHECK(rig.clock.active() == nvj::SyncSource::Link);

    for (int i = 0; i < 60; ++i) {
        rig.clock.report(presence(nvj::SyncSource::MidiClock, 100.0));
        rig.clock.report(presence(nvj::SyncSource::Audio, 100.0));
        rig.step();
    }
    CHECK(rig.clock.active() == nvj::SyncSource::Link);

    for (int i = 0; i < 30; ++i) {
        rig.clock.report(presence(nvj::SyncSource::Timecode, 100.0));
        rig.step();
    }
    CHECK(rig.clock.active() == nvj::SyncSource::Timecode);
    rig.run(1.0);
    CHECK(rig.clock.active() == nvj::SyncSource::Link);

    for (int i = 0; i < 30; ++i) {
        rig.clock.report(presence(nvj::SyncSource::DjLink, 100.0));
        rig.step();
    }
    CHECK(rig.clock.active() == nvj::SyncSource::DjLink);
    for (int i = 0; i < 30; ++i) {
        rig.clock.report(presence(nvj::SyncSource::Network, 100.0));
        rig.step();
    }
    CHECK(rig.clock.active() == nvj::SyncSource::Network);
    rig.run(2.5);
    CHECK(rig.clock.active() == nvj::SyncSource::Link);

    rig.config.mode = nvj::SyncMode::MidiClock;
    for (int i = 0; i < 30; ++i) {
        rig.clock.report(presence(nvj::SyncSource::MidiClock, 100.0));
        rig.step();
    }
    CHECK(rig.clock.active() == nvj::SyncSource::MidiClock);
    rig.config.mode = nvj::SyncMode::Manual;
    rig.run(1.0);
    CHECK(rig.clock.active() == nvj::SyncSource::Manual);
}

void testAloneNeverTakesOver() {
    Rig rig;
    rig.state->line.peers = 0;
    for (int i = 0; i < 600; ++i) {
        rig.clock.report(presence(nvj::SyncSource::MidiClock, 101.0));
        rig.step();
    }
    CHECK(rig.clock.active() == nvj::SyncSource::MidiClock);
    CHECK(rig.system.linkStatus() == nvj::LinkStatus::Alone);
    CHECK(rig.system.link().observations() == 0);
    CHECK(rig.clock.secondsSinceSeen(nvj::SyncSource::Link) < 0.0);
}

void testNetworkLoss() {
    Rig rig;
    rig.state->line.peers = 1;
    rig.run(3.0);
    CHECK(rig.clock.active() == nvj::SyncSource::Link);
    const double tempo = rig.clock.bpm();

    rig.state->line.peers = 0;
    rig.run(0.5);
    CHECK(rig.clock.active() == nvj::SyncSource::Link);
    rig.run(1.0);
    CHECK(rig.clock.active() == nvj::SyncSource::Manual);
    CHECK(near(rig.clock.bpm(), tempo, 0.05));
    CHECK(rig.system.link().leaves() == 1);
    CHECK(rig.system.linkStatus() == nvj::LinkStatus::Alone);

    for (int i = 0; i < 120; ++i) {
        rig.clock.report(presence(nvj::SyncSource::MidiClock, 111.0));
        rig.step();
    }
    CHECK(rig.clock.active() == nvj::SyncSource::MidiClock);

    rig.state->line.peers = 2;
    rig.state->line.beat += 0.77;
    rig.run(0.2);
    CHECK(rig.clock.active() == nvj::SyncSource::Link);
    rig.run(4.0);
    CHECK(rig.clock.locked());
    CHECK(rig.phaseError() < 0.03);
    CHECK(rig.system.link().joins() == 3);

    rig.config.mode = nvj::SyncMode::Link;
    rig.state->line.peers = 0;
    rig.run(0.2);
    rig.run(2.0);
    CHECK(rig.clock.state() == nvj::LockState::Lost);
    rig.state->line.peers = 1;
    rig.run(4.0);
    CHECK(rig.clock.state() == nvj::LockState::Locked);
}

void testSendTempo() {
    Rig rig;
    rig.config.mode = nvj::SyncMode::Manual;
    rig.config.linkSendTempo = true;
    rig.state->line.peers = 1;
    rig.state->line.bpm = 100.0;
    rig.clock.setTempo(128.0);
    rig.run(1.0);
    CHECK(rig.state->tempoRequests == 1);
    CHECK(near(rig.state->lastTempo, 128.0, 1.0e-9));
    rig.run(5.0);
    CHECK(rig.state->tempoRequests == 1);

    rig.clock.setTempo(131.0);
    rig.run(1.0);
    CHECK(rig.state->tempoRequests == 2);
    CHECK(near(rig.state->lastTempo, 131.0, 1.0e-9));

    rig.state->line.bpm = 90.0;
    rig.run(5.0);
    CHECK(rig.state->tempoRequests == 2);
    CHECK(near(rig.clock.bpm(), 131.0, 1.0e-9));

    for (int i = 0; i < 40; ++i) {
        rig.clock.setTempo(131.0 + 0.002 * (i % 2));
        rig.step();
    }
    CHECK(rig.state->tempoRequests == 2);

    rig.config.mode = nvj::SyncMode::Auto;
    rig.run(4.0);
    CHECK(rig.clock.active() == nvj::SyncSource::Link);
    CHECK(near(rig.clock.bpm(), 90.0, 0.05));
    const int before = rig.state->tempoRequests;
    rig.run(10.0);
    CHECK(rig.state->tempoRequests == before);
    CHECK(near(rig.state->line.bpm, 90.0, 1.0e-9));
    CHECK(near(rig.clock.bpm(), 90.0, 0.05));

    Rig loop;
    loop.config.mode = nvj::SyncMode::Auto;
    loop.config.linkSendTempo = true;
    loop.state->line.peers = 1;
    loop.state->line.bpm = 121.0;
    loop.run(20.0);
    CHECK(loop.state->tempoRequests == 0);
    CHECK(near(loop.clock.bpm(), 121.0, 0.05));
    CHECK(near(loop.state->line.bpm, 121.0, 1.0e-9));
    loop.config.mode = nvj::SyncMode::Link;
    loop.clock.setTempo(150.0);
    loop.run(3.0);
    CHECK(loop.state->tempoRequests == 0);
    CHECK(near(loop.clock.bpm(), 121.0, 0.05));

    Rig alone;
    alone.config.mode = nvj::SyncMode::Manual;
    alone.config.linkSendTempo = true;
    alone.state->line.peers = 0;
    alone.clock.setTempo(140.0);
    alone.run(1.0);
    CHECK(alone.state->tempoRequests == 1);
    CHECK(near(alone.state->line.bpm, 140.0, 1.0e-9));
}

void testStartStop() {
    Rig rig;
    rig.state->line.peers = 1;
    rig.config.linkStartStop = true;
    rig.run(1.0);
    CHECK(rig.state->startStop);
    CHECK(!rig.paused);
    CHECK(rig.state->playingRequests == 0);

    rig.state->line.playing = true;
    rig.run(0.5);
    CHECK(!rig.paused);
    rig.state->line.playing = false;
    rig.run(0.5);
    CHECK(rig.paused);
    CHECK(rig.state->playingRequests == 0);
    rig.state->line.playing = true;
    rig.run(0.5);
    CHECK(!rig.paused);
    CHECK(rig.state->playingRequests == 0);

    rig.paused = true;
    rig.run(0.5);
    CHECK(rig.state->playingRequests == 1);
    CHECK(!rig.state->lastPlaying);
    CHECK(!rig.state->line.playing);
    CHECK(rig.paused);
    rig.run(2.0);
    CHECK(rig.state->playingRequests == 1);
    rig.paused = false;
    rig.run(0.5);
    CHECK(rig.state->playingRequests == 2);
    CHECK(rig.state->lastPlaying);

    Rig plain;
    plain.state->line.peers = 1;
    plain.run(1.0);
    plain.state->line.playing = true;
    plain.run(0.5);
    plain.state->line.playing = false;
    plain.run(0.5);
    plain.paused = true;
    plain.run(0.5);
    plain.paused = false;
    plain.run(0.5);
    CHECK(!plain.state->startStop);
    CHECK(plain.state->playingRequests == 0);
    CHECK(!plain.paused);
    CHECK(plain.system.link().starts() == 0);
}

void testCost() {
    const int calls = 200000;
    auto measure = [&](bool link, int peers) {
        Rig rig;
        rig.config.link = link;
        rig.state->line.peers = peers;
        rig.run(1.0);
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < calls; ++i) {
            rig.step();
        }
        return std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / calls;
    };
    const double off = measure(false, 1);
    const double alone = measure(true, 0);
    const double connected = measure(true, 2);
    std::printf("link cost per frame: off %.3f us, enabled without peers %.3f us, connected %.3f us\n", off, alone, connected);
    CHECK(connected < 200.0);
    CHECK(connected - off < 100.0);
}

void testSession() {
    Rig rig;
    CHECK(rig.system.linkBuilt());
    nvj::SyncSystem bare;
    nvj::SyncConfig config;
    config.link = true;
    bare.configure(config);
    nvj::BeatClock clock;
    bare.update(1.0 / 60.0, {}, clock, 5.0);
    bool playing = true;
    CHECK(!bare.syncLinkTransport(playing));
    if (!nvj::abletonLinkBuilt()) {
        CHECK(nvj::createLinkSession(120.0) == nullptr);
        CHECK(!bare.linkBuilt());
        CHECK(bare.linkStatus() == nvj::LinkStatus::Unavailable);
        for (int i = 0; i < 600; ++i) {
            bare.update(1.0 / 60.0, {}, clock, 5.0 + i / 60.0);
            clock.advance(1.0 / 60.0, true);
        }
        CHECK(clock.active() == nvj::SyncSource::Manual);
        CHECK(bare.link().observations() == 0);
    } else {
        CHECK(bare.linkBuilt());
        CHECK(bare.linkStatus() != nvj::LinkStatus::Unavailable);
    }
}

bool waitFor(const std::function<bool()>& condition, double seconds) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(static_cast<long long>(seconds * 1000.0));
    while (std::chrono::steady_clock::now() < end) {
        if (condition()) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return condition();
}

void testRealPeers() {
    if (!nvj::abletonLinkBuilt()) {
        std::printf("link sdk not built, real peer test not run\n");
        return;
    }
    std::unique_ptr<nvj::LinkSession> a = nvj::createLinkSession(120.0);
    std::unique_ptr<nvj::LinkSession> b = nvj::createLinkSession(100.0);
    CHECK(a != nullptr);
    CHECK(b != nullptr);
    if (!a || !b) {
        return;
    }
    a->setEnabled(true);
    b->setEnabled(true);
    a->setStartStopSync(true);
    b->setStartStopSync(true);
    nvj::LinkSample sa;
    nvj::LinkSample sb;
    const bool found = waitFor(
        [&]() {
            sa = a->sample(4.0);
            sb = b->sample(4.0);
            return sa.peers >= 1 && sb.peers >= 1;
        },
        15.0);
    std::printf("link real peers found: %s (a %d, b %d)\n", found ? "yes" : "no", sa.peers, sb.peers);
    if (!found) {
        std::printf("link real peer test skipped: no peer discovery on this machine\n");
        return;
    }
    CHECK(sa.valid);
    CHECK(sb.valid);

    const auto measureStart = std::chrono::steady_clock::now();
    const int measureCalls = 20000;
    double sink = 0.0;
    for (int i = 0; i < measureCalls; ++i) {
        sink += a->sample(4.0).phase;
    }
    const double perCall = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - measureStart).count() / measureCalls;
    std::printf("link real sample() costs %.2f us per call (%.1f)\n", perCall, sink);
    CHECK(perCall < 200.0);

    a->requestTempo(133.0);
    CHECK(waitFor(
        [&]() {
            sb = b->sample(4.0);
            return near(sb.bpm, 133.0, 0.01);
        },
        5.0));
    sa = a->sample(4.0);
    sb = b->sample(4.0);
    double worst = 0.0;
    for (int i = 0; i < 50; ++i) {
        sa = a->sample(4.0);
        sb = b->sample(4.0);
        worst = std::max(worst, circular(sa.phase, sb.phase, 4.0));
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    std::printf("link real peers phase difference %.5f beats at %.2f bpm\n", worst, sb.bpm);
    CHECK(worst < 0.02);

    b->requestTempo(91.5);
    CHECK(waitFor(
        [&]() {
            sa = a->sample(4.0);
            return near(sa.bpm, 91.5, 0.01);
        },
        5.0));

    a->requestPlaying(true);
    CHECK(waitFor(
        [&]() {
            sb = b->sample(4.0);
            return sb.playing;
        },
        5.0));
    b->requestPlaying(false);
    CHECK(waitFor(
        [&]() {
            sa = a->sample(4.0);
            return !sa.playing;
        },
        5.0));

    a->setEnabled(false);
    a->setEnabled(true);
    CHECK(waitFor(
        [&]() {
            sa = a->sample(4.0);
            sb = b->sample(4.0);
            return sa.peers >= 1 && sb.peers >= 1;
        },
        15.0));

    a.reset();
    const bool gone = waitFor(
        [&]() {
            sb = b->sample(4.0);
            return sb.peers == 0;
        },
        15.0);
    std::printf("link real peer left, seen after the peer was destroyed: %s\n", gone ? "yes" : "no");
    CHECK(gone);
}

}

void testTrackerFold() {
    CHECK(nvj::tempoFoldScale(120.0, 1.0, nvj::TempoFold::Auto) == 1.0);
    CHECK(nvj::tempoFoldScale(30.0, 1.0, nvj::TempoFold::Auto) == 2.0);
    CHECK(nvj::tempoFoldScale(20.0, 1.0, nvj::TempoFold::Auto) == 2.0);
    CHECK(nvj::tempoFoldScale(300.0, 1.0, nvj::TempoFold::Auto) == 0.5);
    CHECK(nvj::tempoFoldScale(999.0, 1.0, nvj::TempoFold::Auto) == 0.125);
    CHECK(nvj::tempoFoldScale(30.0, 1.0, nvj::TempoFold::Off) == 0.0);
    CHECK(nvj::tempoFoldScale(120.0, 1.0, nvj::TempoFold::Off) == 1.0);
    CHECK(nvj::tempoFoldScale(174.0, 1.0, nvj::TempoFold::Half) == 0.5);
    CHECK(nvj::tempoFoldScale(60.0, 1.0, nvj::TempoFold::Half) == 1.0);
    CHECK(nvj::tempoFoldScale(60.0, 1.0, nvj::TempoFold::Double) == 2.0);
    CHECK(nvj::tempoFoldScale(170.0, 1.0, nvj::TempoFold::Double) == 1.0);
    CHECK(nvj::tempoFoldScale(242.0, 0.5, nvj::TempoFold::Auto) == 0.5);
    CHECK(nvj::tempoFoldScale(235.0, 0.5, nvj::TempoFold::Auto) == 0.5);
    CHECK(nvj::tempoFoldScale(200.0, 0.5, nvj::TempoFold::Auto) == 1.0);
    CHECK(nvj::tempoFoldScale(std::nan(""), 1.0, nvj::TempoFold::Auto) == 0.0);
    CHECK(nvj::tempoFoldFromName("half") == nvj::TempoFold::Half);
    CHECK(nvj::tempoFoldFromName("bogus") == nvj::TempoFold::Auto);
    CHECK(std::string(nvj::tempoFoldName(nvj::TempoFold::Double)) == "double");

    Timeline line;
    line.bpm = 30.0;
    nvj::LinkTracker tracker;
    tracker.setQuantum(4);
    nvj::SyncObservation o;
    for (int i = 0; i < 10; ++i) {
        line.advance(0.01);
        tracker.update(line.sample(4.0));
    }
    CHECK(tracker.takeObservation(o, true));
    CHECK(!tracker.tempoRefused() && tracker.scale() == 2.0);
    CHECK(o.hasTempo && near(o.bpm, 60.0, 1e-9) && near(o.modulus, 8.0, 1e-9));
    CHECK(near(o.beat, std::fmod(line.beat, 4.0) * 2.0, 1e-9));
    line.bpm = 300.0;
    line.advance(0.01);
    tracker.update(line.sample(4.0));
    CHECK(tracker.takeObservation(o, true));
    CHECK(tracker.scale() == 0.5 && near(o.bpm, 150.0, 1e-9) && near(o.modulus, 2.0, 1e-9) && o.jump);
    CHECK(tracker.foldChanges() == 1);
    double sent = 0.0;
    tracker.setSendTempo(true);
    CHECK(tracker.takeTempoToSend(140.0, false, sent));
    CHECK(near(sent, 280.0, 1e-9));

    tracker.setTempoFold(nvj::TempoFold::Off);
    line.advance(0.01);
    tracker.update(line.sample(4.0));
    CHECK(tracker.tempoRefused());
    CHECK(!tracker.takeObservation(o, true));
    line.bpm = 120.0;
    line.advance(0.01);
    tracker.update(line.sample(4.0));
    CHECK(!tracker.tempoRefused() && tracker.takeObservation(o, true) && near(o.bpm, 120.0, 1e-9) && near(o.modulus, 4.0, 1e-9));
}

void testTrackerStaleBeat() {
    Timeline line;
    line.bpm = 120.0;
    line.playing = true;
    nvj::LinkTracker tracker;
    nvj::SyncObservation o;
    for (int i = 0; i < 50; ++i) {
        line.advance(0.01);
        tracker.update(line.sample(4.0));
        tracker.takeObservation(o, true);
    }
    CHECK(tracker.beatState() == nvj::LinkBeatState::Moving);
    const double frozen = line.beat;
    int stillSamples = 0;
    while (tracker.beatState() != nvj::LinkBeatState::Stale && stillSamples < 400) {
        line.time += 0.01;
        nvj::LinkSample s = line.sample(4.0);
        s.phase = std::fmod(frozen, 4.0);
        tracker.update(s);
        ++stillSamples;
    }
    CHECK(tracker.stale());
    CHECK(stillSamples >= 70 && stillSamples <= 80);
    CHECK(tracker.staleEvents() == 1);
    CHECK(!tracker.takeObservation(o, true));
    line.beat = frozen;
    int movingSamples = 0;
    while (tracker.stale() && movingSamples < 300) {
        line.advance(0.01);
        tracker.update(line.sample(4.0));
        ++movingSamples;
    }
    CHECK(!tracker.stale() && tracker.recoveries() == 1);
    CHECK(movingSamples >= 50 && movingSamples <= 70);
    CHECK(tracker.takeObservation(o, true) && o.hasPhase && !o.jump);

    nvj::LinkTracker wrong;
    Timeline fast;
    fast.playing = true;
    for (int i = 0; i < 20; ++i) {
        fast.advance(0.01);
        wrong.update(fast.sample(4.0));
    }
    const double still = fast.beat;
    for (int i = 0; i < 100; ++i) {
        fast.time += 0.01;
        nvj::LinkSample s = fast.sample(4.0);
        s.phase = std::fmod(still, 4.0);
        wrong.update(s);
    }
    CHECK(wrong.stale());
    for (int i = 0; i < 100; ++i) {
        fast.time += 0.01;
        fast.beat += 0.01 * fast.bpm / 60.0 * 3.0;
        wrong.update(fast.sample(4.0));
    }
    CHECK(wrong.stale() && wrong.recoveries() == 0);

    Timeline stopped;
    stopped.playing = false;
    nvj::LinkTracker paused;
    for (int i = 0; i < 20; ++i) {
        stopped.advance(0.01);
        paused.update(stopped.sample(4.0));
        paused.takeObservation(o, true);
    }
    const double hold = stopped.beat;
    for (int i = 0; i < 200; ++i) {
        stopped.time += 0.01;
        nvj::LinkSample s = stopped.sample(4.0);
        s.phase = std::fmod(hold, 4.0);
        paused.update(s);
    }
    CHECK(paused.beatState() == nvj::LinkBeatState::Paused && !paused.stale());
    CHECK(paused.takeObservation(o, true) && o.hasTempo && !o.hasPhase && o.phaseLost);

    nvj::BeatClock clock;
    clock.setMode(nvj::SyncMode::Link);
    nvj::SyncObservation good;
    good.source = nvj::SyncSource::Link;
    good.hasTempo = true;
    good.bpm = 120.0;
    good.hasPhase = true;
    good.modulus = 4.0;
    for (int i = 0; i < 30; ++i) {
        clock.advance(0.01, true);
        good.beat = std::fmod(clock.beat(), 4.0);
        clock.report(good);
    }
    CHECK(clock.locked());
    nvj::SyncObservation lost = good;
    lost.hasPhase = false;
    lost.phaseLost = true;
    clock.report(lost);
    CHECK(!clock.locked());
}

int main() {
    testTrackerFold();
    testTrackerStaleBeat();
    testNames();
    testTrackerBasics();
    testTrackerQuantumAndJumps();
    testTrackerTransport();
    testTrackerTempoSend();
    testDefaultsSendNothing();
    testFollowAndLock();
    testPriority();
    testAloneNeverTakesOver();
    testNetworkLoss();
    testSendTempo();
    testStartStop();
    testCost();
    testSession();
    testRealPeers();
    return testing::finish();
}
