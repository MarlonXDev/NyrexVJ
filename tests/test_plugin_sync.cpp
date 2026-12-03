#include "check.hpp"
#include "control/plugin_sync_session.hpp"
#include "control/sync_system.hpp"
#include "core/beat_clock.hpp"
#include "core/plugin_table.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <memory>
#include <string>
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

class FakeProvider : public nvj::SyncProvider {
public:
    nvj::PluginSyncState state;
    bool has = true;
    bool frozen = false;
    bool stopped = false;
    bool dead = false;
    unsigned long long sequence = 1;
    double beat = 0.0;
    int tempoCalls = 0;
    int playingCalls = 0;
    double lastTempo = 0.0;
    bool lastPlaying = false;
    double quantumSeen = 0.0;
    bool remoteAccepts = true;
    double receivedAt = 0.0;

    FakeProvider() {
        state.status = NVJ_SYNC_ACTIVE;
        state.flags = NVJ_SYNC_HAS_TEMPO | NVJ_SYNC_HAS_BEAT | NVJ_SYNC_HAS_TRANSPORT | NVJ_SYNC_CAN_SET_TEMPO | NVJ_SYNC_CAN_SET_TRANSPORT;
        state.participants = 2;
        state.bpm = 124.0;
        state.quantum = 4.0;
    }

    void advance(double dt) {
        if (frozen) {
            return;
        }
        beat += dt * state.bpm / 60.0;
        state.beat = beat;
        ++sequence;
    }

    void stop() override { stopped = true; }
    bool running() const override { return !stopped && !dead; }
    bool failed() const override { return dead; }
    std::string error() const override { return dead ? "gone" : std::string(); }
    bool latest(nvj::PluginSyncState& out, double& at, unsigned long long& seq) const override {
        if (!has) {
            return false;
        }
        out = state;
        at = receivedAt;
        seq = sequence;
        return true;
    }
    void requestTempo(double bpm) override {
        ++tempoCalls;
        lastTempo = bpm;
        if (remoteAccepts) {
            state.bpm = bpm;
        }
    }
    void requestPlaying(bool playing) override {
        ++playingCalls;
        lastPlaying = playing;
        if (remoteAccepts) {
            state.playing = playing ? 1u : 0u;
        }
    }
    void setQuantum(double quantum) override {
        quantumSeen = quantum;
        state.quantum = quantum;
    }
    unsigned long long tempoRequests() const override { return static_cast<unsigned long long>(tempoCalls); }
    unsigned long long transportRequests() const override { return static_cast<unsigned long long>(playingCalls); }
    unsigned long long updates() const override { return sequence; }
    unsigned restarts() const override { return 0; }
    bool isolated() const override { return false; }
    double lastCallMs() const override { return 0.1; }
};

struct Rig {
    nvj::SyncSystem system;
    nvj::BeatClock clock;
    std::shared_ptr<FakeProvider> provider = std::make_shared<FakeProvider>();
    nvj::SyncConfig config;
    double now = 1000.0;
    const double dt = 1.0 / 60.0;
    bool paused = false;

    Rig() {
        system.setPluginSession(std::make_unique<nvj::PluginSyncSession>(provider, [this]() { return now; }));
        config.mode = nvj::SyncMode::Auto;
        config.plugin = true;
        system.configure(config);
    }

    void step() {
        now += dt;
        provider->advance(dt);
        system.configure(config);
        system.update(dt, {}, clock, now);
        bool playing = !paused;
        if (system.syncTransport(playing)) {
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
        return circular(clock.beat(), std::fmod(provider->beat + dt * provider->state.bpm / 60.0, 4.0), 4.0);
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
    CHECK(nvj::syncModeFromName("plugin") == nvj::SyncMode::Plugin);
    CHECK(std::string(nvj::syncModeName(nvj::SyncMode::Plugin)) == "plugin");
    CHECK(nvj::modeSource(nvj::SyncMode::Plugin) == nvj::SyncSource::Plugin);
    CHECK(std::string(nvj::syncSourceName(nvj::SyncSource::Plugin)) == "Plugin");
    for (int i = 0; i <= static_cast<int>(nvj::SyncMode::Plugin); ++i) {
        const nvj::SyncMode mode = static_cast<nvj::SyncMode>(i);
        CHECK(nvj::syncModeFromName(nvj::syncModeName(mode)) == mode);
    }
    CHECK(static_cast<int>(nvj::SyncSource::Link) == 6);
    CHECK(std::string(nvj::pluginSyncStatusName(NVJ_SYNC_OFFLINE)) == "offline");
    CHECK(std::string(nvj::pluginSyncStatusName(NVJ_SYNC_CONNECTING)) == "connecting");
    CHECK(std::string(nvj::pluginSyncStatusName(NVJ_SYNC_ALONE)) == "alone");
    CHECK(std::string(nvj::pluginSyncStatusName(NVJ_SYNC_ACTIVE)) == "active");
    CHECK(std::string(nvj::pluginSyncStatusName(77)) == "unknown");
}

void testSessionMapping() {
    auto provider = std::make_shared<FakeProvider>();
    double clockNow = 500.0;
    nvj::PluginSyncSession session(provider, [&]() { return clockNow; });
    provider->has = false;
    CHECK(!session.sample(4.0).valid);
    provider->has = true;
    nvj::LinkSample sample = session.sample(8.0);
    CHECK(sample.valid && sample.peers == 1 && near(sample.bpm, 124.0, 1.0e-9) && sample.playing == false);
    CHECK(provider->quantumSeen == 8.0);
    CHECK(!session.stale());

    provider->state.participants = 5;
    provider->state.beat = 7.25;
    provider->state.playing = 1;
    ++provider->sequence;
    sample = session.sample(4.0);
    CHECK(sample.peers == 4 && near(sample.phase, 7.25, 1.0e-9) && sample.playing);

    provider->state.participants = 0;
    ++provider->sequence;
    CHECK(session.sample(4.0).peers == 1);

    provider->state.status = NVJ_SYNC_ALONE;
    provider->state.participants = 1;
    ++provider->sequence;
    sample = session.sample(4.0);
    CHECK(sample.valid && sample.peers == 0);

    provider->state.status = NVJ_SYNC_CONNECTING;
    ++provider->sequence;
    CHECK(!session.sample(4.0).valid);
    provider->state.status = NVJ_SYNC_OFFLINE;
    ++provider->sequence;
    CHECK(!session.sample(4.0).valid);

    provider->state.status = NVJ_SYNC_ACTIVE;
    provider->state.flags = NVJ_SYNC_HAS_TEMPO;
    ++provider->sequence;
    sample = session.sample(4.0);
    CHECK(sample.valid && std::isnan(sample.phase) && !sample.playing);

    provider->state.flags = NVJ_SYNC_HAS_BEAT;
    ++provider->sequence;
    CHECK(!session.sample(4.0).valid);

    provider->state.flags = NVJ_SYNC_HAS_TEMPO | NVJ_SYNC_HAS_BEAT;
    provider->state.age = 0.5;
    ++provider->sequence;
    sample = session.sample(4.0);
    CHECK(sample.valid && near(sample.time, 499.5, 1.0e-9));
    provider->state.age = 99.0;
    ++provider->sequence;
    sample = session.sample(4.0);
    CHECK(sample.valid && near(sample.time, 499.0, 1.0e-9));

    provider->state.flags = NVJ_SYNC_HAS_TEMPO | NVJ_SYNC_HAS_BEAT;
    provider->state.age = 0.0;
    ++provider->sequence;
    session.sample(4.0);
    session.requestTempo(130.0);
    session.requestPlaying(true);
    CHECK(provider->tempoCalls == 0 && provider->playingCalls == 0);
    CHECK(session.ignoredTempoRequests() == 1 && session.ignoredTransportRequests() == 1);

    provider->state.flags |= NVJ_SYNC_CAN_SET_TEMPO | NVJ_SYNC_CAN_SET_TRANSPORT;
    ++provider->sequence;
    session.sample(4.0);
    session.requestTempo(130.0);
    CHECK(provider->tempoCalls == 1 && near(provider->lastTempo, 130.0, 1.0e-9));
    session.requestPlaying(true);
    CHECK(provider->playingCalls == 0 && session.ignoredTransportRequests() == 2);
    session.setStartStopSync(true);
    session.requestPlaying(true);
    CHECK(provider->playingCalls == 1 && provider->lastPlaying);

    CHECK(!provider->stopped);
}

void testSessionStopsProvider() {
    auto provider = std::make_shared<FakeProvider>();
    {
        nvj::PluginSyncSession session(provider);
        CHECK(!provider->stopped);
    }
    CHECK(provider->stopped);
    nvj::PluginSyncSession empty(nullptr);
    CHECK(!empty.sample(4.0).valid);
    empty.requestTempo(120.0);
    empty.requestPlaying(true);
}

void testSessionStale() {
    auto provider = std::make_shared<FakeProvider>();
    double clockNow = 10.0;
    nvj::PluginSyncSession session(provider, [&]() { return clockNow; });
    CHECK(session.sample(4.0).valid && !session.stale());
    clockNow += 0.9;
    CHECK(session.sample(4.0).valid && !session.stale());
    clockNow += 0.2;
    CHECK(!session.sample(4.0).valid && session.stale());
    ++provider->sequence;
    CHECK(session.sample(4.0).valid && !session.stale());

    nvj::PluginSyncSession real(provider);
    CHECK(real.sample(4.0).valid);
    CHECK(nvj::pluginSyncClockSeconds() > 0.0);
}

void testFollowAndLock() {
    Rig rig;
    rig.provider->state.bpm = 127.0;
    rig.provider->beat = 2.6;
    rig.run(1.0);
    CHECK(rig.clock.active() == nvj::SyncSource::Plugin);
    CHECK(rig.system.pluginStatus() == nvj::LinkStatus::Connected);
    rig.run(4.0);
    CHECK(rig.clock.locked());
    CHECK(near(rig.clock.bpm(), 127.0, 0.05));
    std::printf("plugin follow phase error %.4f beats\n", rig.phaseError());
    CHECK(rig.phaseError() < 0.03);

    rig.provider->state.bpm = 119.5;
    rig.run(3.0);
    CHECK(near(rig.clock.bpm(), 119.5, 0.05));
    CHECK(rig.phaseError() < 0.03);
    CHECK(rig.clock.locked());

    rig.provider->beat += 1.7;
    rig.run(0.5);
    CHECK(rig.phaseError() < 0.05);
    CHECK(rig.system.pluginTracker().jumps() == 1);
    CHECK(rig.system.pluginTracker().tempoChanges() == 1);

    rig.config.pluginQuantum = 3;
    rig.run(2.0);
    CHECK(rig.system.pluginTracker().quantum() == 3);
    CHECK(rig.provider->quantumSeen == 3.0);
    CHECK(circular(rig.clock.beat(), std::fmod(rig.provider->beat + rig.dt * rig.provider->state.bpm / 60.0, 3.0), 3.0) < 0.05);

    rig.config.pluginQuantum = 4;
    rig.config.latencyMs = 100.0;
    rig.run(3.0);
    const double expected = std::fmod(rig.provider->beat + (0.1 + rig.dt) * 119.5 / 60.0, 4.0);
    CHECK(circular(rig.clock.beat(), expected, 4.0) < 0.05);
}

void testTempoOnly() {
    Rig rig;
    rig.provider->state.flags = NVJ_SYNC_HAS_TEMPO;
    rig.provider->state.bpm = 133.0;
    rig.run(3.0);
    CHECK(rig.clock.active() == nvj::SyncSource::Plugin);
    CHECK(near(rig.clock.bpm(), 133.0, 0.1));
    CHECK(rig.system.pluginTracker().observations() > 0);
    rig.provider->state.bpm = 101.0;
    rig.run(2.0);
    CHECK(near(rig.clock.bpm(), 101.0, 0.1));
}

void testPriority() {
    Rig rig;
    rig.run(2.0);
    CHECK(rig.clock.active() == nvj::SyncSource::Plugin);

    for (int i = 0; i < 60; ++i) {
        rig.clock.report(presence(nvj::SyncSource::MidiClock, 100.0));
        rig.clock.report(presence(nvj::SyncSource::Audio, 100.0));
        rig.step();
    }
    CHECK(rig.clock.active() == nvj::SyncSource::Plugin);

    for (int i = 0; i < 30; ++i) {
        rig.clock.report(presence(nvj::SyncSource::Timecode, 100.0));
        rig.step();
    }
    CHECK(rig.clock.active() == nvj::SyncSource::Timecode);
    rig.run(1.0);
    CHECK(rig.clock.active() == nvj::SyncSource::Plugin);

    for (int i = 0; i < 30; ++i) {
        rig.clock.report(presence(nvj::SyncSource::Mixxx, 100.0));
        rig.step();
    }
    CHECK(rig.clock.active() == nvj::SyncSource::Mixxx);
    rig.run(1.5);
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
    CHECK(rig.clock.active() == nvj::SyncSource::Plugin);

    for (int i = 0; i < 30; ++i) {
        rig.clock.report(presence(nvj::SyncSource::Link, 100.0));
        rig.step();
    }
    CHECK(rig.clock.active() == nvj::SyncSource::Plugin);

    rig.config.mode = nvj::SyncMode::MidiClock;
    for (int i = 0; i < 30; ++i) {
        rig.clock.report(presence(nvj::SyncSource::MidiClock, 100.0));
        rig.step();
    }
    CHECK(rig.clock.active() == nvj::SyncSource::MidiClock);
    rig.config.mode = nvj::SyncMode::Plugin;
    rig.run(1.0);
    CHECK(rig.clock.active() == nvj::SyncSource::Plugin);
    rig.config.mode = nvj::SyncMode::Manual;
    rig.run(1.0);
    CHECK(rig.clock.active() == nvj::SyncSource::Manual);
}

void testAloneNeverTakesOver() {
    Rig rig;
    rig.provider->state.status = NVJ_SYNC_ALONE;
    rig.provider->state.participants = 1;
    for (int i = 0; i < 600; ++i) {
        rig.clock.report(presence(nvj::SyncSource::MidiClock, 101.0));
        rig.step();
    }
    CHECK(rig.clock.active() == nvj::SyncSource::MidiClock);
    CHECK(rig.system.pluginStatus() == nvj::LinkStatus::Alone);
    CHECK(rig.system.pluginTracker().observations() == 0);
    CHECK(rig.clock.secondsSinceSeen(nvj::SyncSource::Plugin) < 0.0);
}

void testDefaultsSendNothing() {
    Rig rig;
    rig.run(8.0);
    CHECK(rig.provider->tempoCalls == 0);
    CHECK(rig.provider->playingCalls == 0);
    CHECK(rig.clock.active() == nvj::SyncSource::Plugin);

    Rig off;
    off.config.plugin = false;
    off.run(2.0);
    CHECK(off.clock.active() == nvj::SyncSource::Manual);
    CHECK(off.system.pluginStatus() == nvj::LinkStatus::Off);
    CHECK(off.provider->tempoCalls == 0);
    CHECK(off.system.pluginTracker().observations() == 0);

    nvj::SyncSystem bare;
    nvj::BeatClock clock;
    nvj::SyncConfig config;
    config.plugin = true;
    bare.configure(config);
    bare.update(0.016, {}, clock, 5.0);
    CHECK(bare.pluginStatus() == nvj::LinkStatus::Unavailable);
    CHECK(!bare.pluginSessionPresent());
    CHECK(clock.active() == nvj::SyncSource::Manual);
}

void testSendTempo() {
    Rig rig;
    rig.config.mode = nvj::SyncMode::Manual;
    rig.config.pluginSendTempo = true;
    rig.provider->state.bpm = 100.0;
    rig.clock.setTempo(128.0);
    rig.run(1.0);
    CHECK(rig.provider->tempoCalls == 1);
    CHECK(near(rig.provider->lastTempo, 128.0, 1.0e-9));
    rig.run(5.0);
    CHECK(rig.provider->tempoCalls == 1);

    rig.clock.setTempo(131.0);
    rig.run(1.0);
    CHECK(rig.provider->tempoCalls == 2);
    CHECK(near(rig.provider->lastTempo, 131.0, 1.0e-9));

    rig.provider->remoteAccepts = true;
    rig.provider->state.bpm = 90.0;
    rig.run(5.0);
    CHECK(rig.provider->tempoCalls == 2);
    CHECK(near(rig.clock.bpm(), 131.0, 1.0e-9));

    rig.config.mode = nvj::SyncMode::Auto;
    rig.run(4.0);
    CHECK(rig.clock.active() == nvj::SyncSource::Plugin);
    CHECK(near(rig.clock.bpm(), 90.0, 0.05));
    const int before = rig.provider->tempoCalls;
    rig.run(10.0);
    CHECK(rig.provider->tempoCalls == before);
    CHECK(near(rig.provider->state.bpm, 90.0, 1.0e-9));

    Rig loop;
    loop.config.mode = nvj::SyncMode::Auto;
    loop.config.pluginSendTempo = true;
    loop.provider->state.bpm = 121.0;
    loop.run(20.0);
    CHECK(loop.provider->tempoCalls == 0);
    CHECK(near(loop.clock.bpm(), 121.0, 0.05));
    loop.config.mode = nvj::SyncMode::Plugin;
    loop.clock.setTempo(150.0);
    loop.run(3.0);
    CHECK(loop.provider->tempoCalls == 0);
    CHECK(near(loop.clock.bpm(), 121.0, 0.05));

    Rig alone;
    alone.config.mode = nvj::SyncMode::Manual;
    alone.config.pluginSendTempo = true;
    alone.provider->state.status = NVJ_SYNC_ALONE;
    alone.provider->state.participants = 1;
    alone.clock.setTempo(140.0);
    alone.run(1.0);
    CHECK(alone.provider->tempoCalls == 1);

    Rig readOnly;
    readOnly.config.mode = nvj::SyncMode::Manual;
    readOnly.config.pluginSendTempo = true;
    readOnly.provider->state.flags &= ~static_cast<uint32_t>(NVJ_SYNC_CAN_SET_TEMPO);
    readOnly.clock.setTempo(140.0);
    readOnly.run(2.0);
    CHECK(readOnly.provider->tempoCalls == 0);

    Rig disabled;
    disabled.config.mode = nvj::SyncMode::Manual;
    disabled.config.pluginSendTempo = true;
    disabled.config.plugin = false;
    disabled.clock.setTempo(140.0);
    disabled.run(2.0);
    CHECK(disabled.provider->tempoCalls == 0);
}

void testStartStop() {
    Rig rig;
    rig.config.pluginStartStop = true;
    rig.run(1.0);
    CHECK(!rig.paused);
    CHECK(rig.provider->playingCalls == 0);

    rig.provider->state.playing = 1;
    rig.run(0.5);
    CHECK(!rig.paused);
    rig.provider->state.playing = 0;
    rig.run(0.5);
    CHECK(rig.paused);
    CHECK(rig.provider->playingCalls == 0);
    rig.provider->state.playing = 1;
    rig.run(0.5);
    CHECK(!rig.paused);
    CHECK(rig.provider->playingCalls == 0);

    rig.paused = true;
    rig.run(0.5);
    CHECK(rig.provider->playingCalls == 1);
    CHECK(!rig.provider->lastPlaying);
    CHECK(rig.paused);
    rig.run(2.0);
    CHECK(rig.provider->playingCalls == 1);
    rig.paused = false;
    rig.run(0.5);
    CHECK(rig.provider->playingCalls == 2);
    CHECK(rig.provider->lastPlaying);

    Rig plain;
    plain.run(1.0);
    plain.provider->state.playing = 1;
    plain.run(0.5);
    plain.provider->state.playing = 0;
    plain.run(0.5);
    plain.paused = true;
    plain.run(0.5);
    plain.paused = false;
    plain.run(0.5);
    CHECK(plain.provider->playingCalls == 0);
    CHECK(!plain.paused);
    CHECK(plain.system.pluginTracker().starts() == 0);

    Rig noTransport;
    noTransport.config.pluginStartStop = true;
    noTransport.provider->state.flags &= ~static_cast<uint32_t>(NVJ_SYNC_HAS_TRANSPORT | NVJ_SYNC_CAN_SET_TRANSPORT);
    noTransport.run(1.0);
    noTransport.provider->state.playing = 1;
    noTransport.run(0.5);
    noTransport.provider->state.playing = 0;
    noTransport.run(0.5);
    CHECK(!noTransport.paused);
    noTransport.paused = true;
    noTransport.run(0.5);
    CHECK(noTransport.provider->playingCalls == 0);
}

void testOutageAndReturn() {
    Rig rig;
    rig.run(3.0);
    CHECK(rig.clock.active() == nvj::SyncSource::Plugin);
    const double tempo = rig.clock.bpm();

    rig.provider->state.status = NVJ_SYNC_OFFLINE;
    rig.run(0.5);
    CHECK(rig.clock.active() == nvj::SyncSource::Plugin);
    rig.run(1.5);
    CHECK(rig.clock.active() == nvj::SyncSource::Manual);
    CHECK(near(rig.clock.bpm(), tempo, 0.05));
    CHECK(rig.system.pluginStatus() == nvj::LinkStatus::Off);

    for (int i = 0; i < 120; ++i) {
        rig.clock.report(presence(nvj::SyncSource::MidiClock, 111.0));
        rig.step();
    }
    CHECK(rig.clock.active() == nvj::SyncSource::MidiClock);

    rig.provider->state.status = NVJ_SYNC_ACTIVE;
    rig.provider->beat += 0.77;
    rig.run(0.2);
    CHECK(rig.clock.active() == nvj::SyncSource::Plugin);
    rig.run(4.0);
    CHECK(rig.clock.locked());
    CHECK(rig.phaseError() < 0.03);

    rig.provider->state.status = NVJ_SYNC_CONNECTING;
    rig.run(2.5);
    CHECK(rig.clock.active() == nvj::SyncSource::Manual);
    rig.provider->state.status = NVJ_SYNC_ACTIVE;
    rig.run(4.0);
    CHECK(rig.clock.active() == nvj::SyncSource::Plugin && rig.clock.locked());

    rig.config.mode = nvj::SyncMode::Plugin;
    rig.provider->state.status = NVJ_SYNC_ALONE;
    rig.provider->state.participants = 1;
    rig.run(2.5);
    CHECK(rig.clock.state() == nvj::LockState::Lost);
    rig.provider->state.status = NVJ_SYNC_ACTIVE;
    rig.provider->state.participants = 2;
    rig.run(4.0);
    CHECK(rig.clock.state() == nvj::LockState::Locked);
}

void testNoSignalAndStale() {
    Rig rig;
    rig.run(3.0);
    CHECK(rig.clock.active() == nvj::SyncSource::Plugin);
    rig.provider->frozen = true;
    rig.run(2.5);
    CHECK(rig.clock.active() == nvj::SyncSource::Manual);
    rig.provider->frozen = false;
    rig.run(4.0);
    CHECK(rig.clock.active() == nvj::SyncSource::Plugin);

    rig.provider->has = false;
    rig.run(2.5);
    CHECK(rig.clock.active() == nvj::SyncSource::Manual);
    rig.provider->has = true;
    rig.run(3.0);
    CHECK(rig.clock.active() == nvj::SyncSource::Plugin);
}

void testSessionReplacement() {
    Rig rig;
    rig.run(3.0);
    CHECK(rig.clock.active() == nvj::SyncSource::Plugin);
    auto second = std::make_shared<FakeProvider>();
    second->state.bpm = 90.0;
    const std::shared_ptr<FakeProvider> first = rig.provider;
    rig.provider = second;
    rig.system.setPluginSession(std::make_unique<nvj::PluginSyncSession>(second, [&rig]() { return rig.now; }));
    CHECK(first->stopped);
    CHECK(rig.system.pluginTracker().observations() == 0);
    rig.run(4.0);
    CHECK(rig.clock.active() == nvj::SyncSource::Plugin);
    CHECK(near(rig.clock.bpm(), 90.0, 0.1));
    rig.system.setPluginSession(nullptr);
    CHECK(!rig.system.pluginSessionPresent());
    CHECK(second->stopped);
    rig.run(2.5);
    CHECK(rig.clock.active() == nvj::SyncSource::Manual);
    CHECK(rig.system.pluginStatus() == nvj::LinkStatus::Unavailable);
}

class Noise {
public:
    explicit Noise(unsigned long long seed) : state_(seed == 0 ? 1 : seed) {}

    double uniform() {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 7;
        state_ ^= state_ << 17;
        return static_cast<double>(state_ >> 11) / 9007199254740992.0;
    }

    double between(double low, double high) {
        return low + (high - low) * uniform();
    }

private:
    unsigned long long state_;
};

double percentile(std::vector<double> values, double fraction) {
    if (values.empty()) {
        return 0.0;
    }
    std::sort(values.begin(), values.end());
    const size_t index = std::min(values.size() - 1, static_cast<size_t>(fraction * static_cast<double>(values.size())));
    return values[index];
}

class SimPeer : public nvj::SyncProvider {
public:
    double now = 0.0;
    double beat0 = 0.0;
    double origin = 0.0;
    double bpm = 124.0;
    double rate = 1.0;
    double measureAge = 0.0;
    double period = 0.01;
    double jitter = 0.0;
    double ackDelay = 0.0;
    bool silent = false;
    bool offline = false;
    bool gone = false;
    bool withTransport = true;
    bool unknownReceiveTime = false;
    bool playing = true;
    nvj::PluginSyncState state;
    double receivedAt = 0.0;
    unsigned long long sequence = 0;
    double slot = 0.0;
    double nextPublish = 0.0;
    int tempoCalls = 0;
    int playingCalls = 0;
    bool stopped = false;
    double lastPublish = 0.0;

    struct Request {
        double at;
        bool tempo;
        double bpm;
        bool playing;
    };

    std::vector<Request> requests;
    Noise noise;

    explicit SimPeer(unsigned long long seed) : noise(seed) {}

    double truth(double t) const {
        return beat0 + (t - origin) * bpm * rate / 60.0;
    }

    void setTempo(double t, double value) {
        beat0 = truth(t);
        origin = t;
        bpm = value;
    }

    void resume(double t) {
        silent = false;
        slot = t;
        nextPublish = t;
    }

    double nextEvent() const {
        double next = silent ? std::numeric_limits<double>::infinity() : nextPublish;
        for (const Request& request : requests) {
            next = std::min(next, request.at);
        }
        return next;
    }

    void fire(double t) {
        for (size_t i = 0; i < requests.size();) {
            if (requests[i].at <= t) {
                if (requests[i].tempo) {
                    setTempo(t, requests[i].bpm);
                } else {
                    playing = requests[i].playing;
                }
                requests.erase(requests.begin() + static_cast<std::ptrdiff_t>(i));
            } else {
                ++i;
            }
        }
        if (!silent && t >= nextPublish) {
            publish(t);
            slot += period;
            nextPublish = std::max(slot + (jitter > 0.0 ? noise.between(-jitter, jitter) : 0.0), t + 1.0e-6);
        }
    }

    void publish(double t) {
        state = nvj::PluginSyncState();
        state.status = offline ? NVJ_SYNC_OFFLINE : NVJ_SYNC_ACTIVE;
        state.participants = offline ? 0u : 2u;
        if (!offline) {
            state.flags = NVJ_SYNC_HAS_TEMPO | NVJ_SYNC_HAS_BEAT | NVJ_SYNC_CAN_SET_TEMPO | NVJ_SYNC_CAN_SET_TRANSPORT;
            if (withTransport) {
                state.flags |= NVJ_SYNC_HAS_TRANSPORT;
            }
        }
        state.bpm = bpm;
        state.beat = truth(t - measureAge);
        state.quantum = 4.0;
        state.age = measureAge;
        state.playing = playing ? 1u : 0u;
        receivedAt = t;
        lastPublish = t;
        ++sequence;
    }

    void stop() override { stopped = true; }
    bool running() const override { return !stopped; }
    bool failed() const override { return false; }
    std::string error() const override { return std::string(); }
    bool latest(nvj::PluginSyncState& out, double& at, unsigned long long& seq) const override {
        if (gone || sequence == 0) {
            return false;
        }
        out = state;
        at = unknownReceiveTime ? 0.0 : receivedAt;
        seq = sequence;
        return true;
    }
    void requestTempo(double value) override {
        ++tempoCalls;
        requests.push_back({now + ackDelay, true, value, false});
    }
    void requestPlaying(bool value) override {
        ++playingCalls;
        requests.push_back({now + ackDelay, false, 0.0, value});
    }
    void setQuantum(double) override {}
    unsigned long long tempoRequests() const override { return static_cast<unsigned long long>(tempoCalls); }
    unsigned long long transportRequests() const override { return static_cast<unsigned long long>(playingCalls); }
    unsigned long long updates() const override { return sequence; }
    unsigned restarts() const override { return 0; }
    bool isolated() const override { return false; }
    double lastCallMs() const override { return 0.1; }
};

struct Sim {
    nvj::SyncSystem system;
    nvj::BeatClock clock;
    std::shared_ptr<SimPeer> peer;
    nvj::SyncConfig config;
    double now = 1000.0;
    double frame = 1.0 / 60.0;
    double frameJitter = 0.0;
    double frameSlot = 0.0;
    double lastFrame = 0.0;
    double nextFrame = 0.0;
    bool paused = false;
    bool everPaused = false;
    bool collecting = false;
    double largestStep = 0.0;
    Noise noise;
    std::vector<double> errors;

    explicit Sim(unsigned long long seed) : peer(std::make_shared<SimPeer>(seed)), noise(seed * 7919ull + 3ull) {
        peer->origin = now;
        peer->slot = now;
        peer->nextPublish = now;
        peer->now = now;
        system.setPluginSession(std::make_unique<nvj::PluginSyncSession>(peer, [this]() { return now; }));
        config.mode = nvj::SyncMode::Auto;
        config.plugin = true;
        system.configure(config);
        lastFrame = now;
        frameSlot = now;
        nextFrame = now + frame;
    }

    double error(double dt) const {
        return circular(clock.beat(), std::fmod(peer->truth(now + dt), 4.0), 4.0);
    }

    void frameStep() {
        const double dt = now - lastFrame;
        lastFrame = now;
        peer->now = now;
        system.configure(config);
        system.update(dt, {}, clock, now);
        bool playing = !paused;
        if (system.syncTransport(playing)) {
            paused = !playing;
        }
        everPaused = everPaused || paused;
        const double before = clock.beat();
        clock.advance(dt, !paused);
        if (collecting) {
            errors.push_back(error(dt));
            largestStep = std::max(largestStep, std::fabs(clock.beat() - before - dt * clock.bpm() / 60.0));
        }
        frameSlot += frame;
        nextFrame = std::max(frameSlot + (frameJitter > 0.0 ? noise.between(-frameJitter, frameJitter) : 0.0), now + 1.0e-3);
    }

    double runUntil(const std::function<bool()>& done, double seconds) {
        const double start = now;
        const double end = now + seconds;
        for (;;) {
            const double peerNext = peer->nextEvent();
            const double next = std::min(peerNext, nextFrame);
            if (next > end) {
                break;
            }
            now = next;
            peer->now = now;
            if (peerNext <= nextFrame) {
                peer->fire(now);
            } else {
                frameStep();
                if (done()) {
                    return now - start;
                }
            }
        }
        now = end;
        return -1.0;
    }

    void run(double seconds) {
        runUntil([]() { return false; }, seconds);
    }

    void measure(double seconds) {
        errors.clear();
        largestStep = 0.0;
        collecting = true;
        run(seconds);
        collecting = false;
    }

    bool following() const {
        return clock.active() == nvj::SyncSource::Plugin;
    }
};

void testAgeShiftsThePhase() {
    for (double age : {0.1, 0.5}) {
        Sim sim(11);
        sim.peer->measureAge = age;
        sim.run(5.0);
        sim.measure(3.0);
        const double p95 = percentile(sim.errors, 0.95);
        std::printf("plugin data age %.1f s: phase error p95 %.4f beats\n", age, p95);
        CHECK(sim.following());
        CHECK(p95 < 0.03);
    }
}

void testReceiveTimeIsCompensated() {
    Sim sim(12);
    sim.peer->period = 0.04;
    sim.run(5.0);
    sim.measure(3.0);
    const double p95 = percentile(sim.errors, 0.95);
    std::printf("plugin updates every 40 ms: phase error p95 %.4f beats\n", p95);
    CHECK(sim.following());
    CHECK(p95 < 0.02);
}

void testJitterAgainstFrames() {
    Sim sim(13);
    sim.peer->jitter = 0.004;
    sim.peer->measureAge = 0.002;
    sim.frameJitter = 0.003;
    sim.run(5.0);
    sim.measure(20.0);
    const double p95 = percentile(sim.errors, 0.95);
    std::printf("plugin 100 Hz with jitter against 60 fps: phase error p95 %.4f beats, largest %.4f\n", p95, percentile(sim.errors, 1.0));
    CHECK(sim.following());
    CHECK(sim.clock.locked());
    CHECK(p95 < 0.04);
    CHECK(sim.system.pluginTracker().jumps() == 0);
}

void testFrozenDataKeepsTheClockRunning() {
    for (bool unknownReceiveTime : {false, true}) {
        Sim sim(14);
        sim.peer->unknownReceiveTime = unknownReceiveTime;
        sim.run(5.0);
        CHECK(sim.following());
        sim.peer->silent = true;
        sim.measure(0.9);
        const double worst = percentile(sim.errors, 1.0);
        std::printf("plugin data frozen for 0.9 s (receive time %s): largest phase error %.4f beats\n", unknownReceiveTime ? "unknown" : "known", worst);
        CHECK(sim.following());
        CHECK(worst < 0.05);
    }
}

void testFallbackTime() {
    struct Case {
        const char* name;
        std::function<void(Sim&)> start;
    };
    const Case cases[] = {
        {"status offline", [](Sim& s) { s.peer->offline = true; }},
        {"data frozen", [](Sim& s) { s.peer->silent = true; }},
        {"no data at all", [](Sim& s) { s.peer->gone = true; }},
    };
    for (const Case& item : cases) {
        Sim sim(15);
        sim.run(5.0);
        CHECK(sim.following());
        const double begin = sim.now;
        item.start(sim);
        const double lastData = std::max(begin, sim.peer->lastPublish);
        const double took = sim.runUntil([&]() { return !sim.following(); }, 6.0);
        const double fallback = took < 0.0 ? -1.0 : sim.now - lastData;
        std::printf("plugin fallback after %s: %.3f s\n", item.name, fallback);
        CHECK(fallback > 0.0 && fallback <= 2.0);
    }
}

void testReturnAfterSilence() {
    Sim sim(16);
    sim.run(5.0);
    sim.peer->silent = true;
    sim.run(3.0);
    CHECK(!sim.following());
    sim.peer->resume(sim.now);
    const double back = sim.runUntil([&]() { return sim.following(); }, 3.0);
    CHECK(back >= 0.0 && back < 0.5);
    sim.measure(4.0);
    CHECK(percentile(sim.errors, 0.95) < 0.05);
    CHECK(sim.largestStep < 0.25);
}

void testPeerRateDrift() {
    for (double rate : {1.001, 0.999}) {
        Sim sim(17);
        sim.peer->rate = rate;
        sim.run(10.0);
        const unsigned long long clockJumps = sim.clock.jumps();
        sim.measure(120.0);
        const double p95 = percentile(sim.errors, 0.95);
        std::printf("plugin peer rate %.3f: phase error p95 %.4f beats over 120 s\n", rate, p95);
        CHECK(p95 < 0.02);
        CHECK(sim.following());
        CHECK(sim.clock.jumps() == clockJumps);
        CHECK(sim.system.pluginTracker().jumps() == 0);
    }
}

void testFastPauseAndPlay() {
    Sim sim(19);
    sim.config.pluginStartStop = true;
    sim.peer->ackDelay = 0.3;
    sim.run(4.0);
    CHECK(!sim.paused && sim.following());
    sim.paused = true;
    sim.run(0.1);
    sim.paused = false;
    sim.run(3.0);
    CHECK(!sim.paused);
    CHECK(sim.peer->playing);

    Sim again(20);
    again.config.pluginStartStop = true;
    again.peer->ackDelay = 0.3;
    again.run(4.0);
    again.paused = true;
    again.run(0.1);
    again.paused = false;
    again.run(0.05);
    again.paused = true;
    again.run(3.0);
    CHECK(again.paused);
    CHECK(!again.peer->playing);
}

void testTransportFlagBlink() {
    Sim sim(21);
    sim.config.pluginStartStop = true;
    sim.run(4.0);
    CHECK(!sim.paused);
    sim.peer->withTransport = false;
    sim.run(0.08);
    sim.peer->withTransport = true;
    sim.run(2.0);
    CHECK(!sim.everPaused);
    CHECK(!sim.paused);
}

void testSessionAgeAndReceiveTime() {
    auto provider = std::make_shared<FakeProvider>();
    double clockNow = 500.0;
    nvj::PluginSyncSession session(provider, [&]() { return clockNow; });
    provider->state.age = 0.0;
    provider->receivedAt = 500.0 - 0.008;
    ++provider->sequence;
    nvj::LinkSample sample = session.sample(4.0);
    CHECK(sample.valid && near(sample.age, 0.008, 1.0e-9) && near(sample.time, 500.0 - 0.008, 1.0e-9));

    provider->state.age = 0.1;
    ++provider->sequence;
    sample = session.sample(4.0);
    CHECK(near(sample.age, 0.108, 1.0e-9) && near(sample.time, 500.0 - 0.108, 1.0e-9));

    provider->state.age = 99.0;
    ++provider->sequence;
    sample = session.sample(4.0);
    CHECK(near(sample.age, 1.008, 1.0e-9));

    provider->state.age = 0.0;
    provider->receivedAt = 0.0;
    ++provider->sequence;
    sample = session.sample(4.0);
    CHECK(near(sample.age, 0.0, 1.0e-9));
    clockNow += 0.3;
    sample = session.sample(4.0);
    CHECK(sample.valid && near(sample.age, 0.3, 1.0e-9) && near(sample.time, 500.0, 1.0e-9));

    provider->receivedAt = clockNow + 5.0;
    ++provider->sequence;
    sample = session.sample(4.0);
    CHECK(near(sample.age, 0.0, 1.0e-9));
    provider->receivedAt = clockNow - 4.0;
    ++provider->sequence;
    sample = session.sample(4.0);
    CHECK(near(sample.age, 0.0, 1.0e-9));

    provider->receivedAt = clockNow;
    provider->state.flags = NVJ_SYNC_HAS_TEMPO | NVJ_SYNC_HAS_BEAT;
    ++provider->sequence;
    sample = session.sample(4.0);
    CHECK(sample.valid && sample.transportUnknown && !sample.playing);
    provider->state.flags |= NVJ_SYNC_HAS_TRANSPORT;
    provider->state.playing = 1;
    ++provider->sequence;
    sample = session.sample(4.0);
    CHECK(sample.valid && !sample.transportUnknown && sample.playing);
}

nvj::LinkSample trackerSample(double time, double beat, bool playing) {
    nvj::LinkSample s;
    s.valid = true;
    s.peers = 1;
    s.time = time;
    s.bpm = 120.0;
    s.phase = beat;
    s.playing = playing;
    return s;
}

void testTrackerCarriesTheAge() {
    nvj::LinkTracker tracker;
    nvj::SyncObservation o;
    nvj::LinkSample s = trackerSample(10.0, 1.0, false);
    tracker.update(s);
    CHECK(tracker.takeObservation(o, true));
    CHECK(o.age == 0.0 && o.hasPhase && near(o.beat, 1.0, 1.0e-12));

    s = trackerSample(10.1, 1.2, false);
    s.age = 0.25;
    tracker.update(s);
    CHECK(tracker.takeObservation(o, true));
    CHECK(near(o.age, 0.25, 1.0e-12));

    s = trackerSample(10.2, 1.4, false);
    s.age = -3.0;
    tracker.update(s);
    CHECK(tracker.takeObservation(o, true));
    CHECK(o.age == 0.0);
    s = trackerSample(10.3, 1.6, false);
    s.age = std::nan("");
    tracker.update(s);
    CHECK(tracker.takeObservation(o, true));
    CHECK(o.age == 0.0);
}

void testAcknowledgedTransportInTheTracker() {
    for (bool acknowledged : {true, false}) {
        nvj::LinkTracker tracker;
        tracker.setStartStop(true);
        tracker.setAcknowledgedTransport(acknowledged);
        double time = 10.0;
        tracker.update(trackerSample(time, 0.0, true));
        bool out = false;
        CHECK(!tracker.takeLocalPlaying(true, out));
        time += 0.1;
        tracker.update(trackerSample(time, 0.2, true));
        CHECK(tracker.takeLocalPlaying(false, out) && !out);
        time += 0.1;
        tracker.update(trackerSample(time, 0.4, true));
        const bool second = tracker.takeLocalPlaying(true, out);
        CHECK(second == acknowledged);
        if (second) {
            CHECK(out);
        }
        time += 0.1;
        tracker.update(trackerSample(time, 0.6, false));
        bool incoming = true;
        const bool pending = tracker.takeTransport(incoming);
        CHECK(pending == !acknowledged);
        time += 0.1;
        tracker.update(trackerSample(time, 0.8, true));
        incoming = false;
        const bool later = tracker.takeTransport(incoming);
        CHECK(later == !acknowledged);
        if (acknowledged) {
            CHECK(tracker.transportSent() == 2);
        } else {
            CHECK(tracker.transportSent() == 1);
        }
    }

    nvj::LinkTracker waiting;
    waiting.setStartStop(true);
    waiting.setAcknowledgedTransport(true);
    double time = 10.0;
    waiting.update(trackerSample(time, 0.0, true));
    bool out = false;
    waiting.takeLocalPlaying(true, out);
    time += 0.1;
    waiting.update(trackerSample(time, 0.2, true));
    CHECK(waiting.takeLocalPlaying(false, out) && !out);
    for (int i = 0; i < 30; ++i) {
        time += 0.1;
        waiting.update(trackerSample(time, 0.2 + 0.2 * i, true));
    }
    bool incoming = false;
    CHECK(!waiting.takeTransport(incoming));
    time += 0.1;
    waiting.update(trackerSample(time, 9.0, false));
    CHECK(waiting.takeTransport(incoming) && !incoming);
}

void testTransportRequestsAreRestored() {
    nvj::plugintable::SyncChannel channel;
    channel.tempoValue.store(101.0);
    channel.tempoPending.store(true);
    channel.transportValue.store(true);
    channel.transportPending.store(true);
    nvj::PluginSyncRequest request = channel.buildRequest(1.0, 0.01, 120.0);
    CHECK((request.flags & NVJ_SYNC_REQUEST_TEMPO) != 0u && near(request.setBpm, 101.0, 1.0e-12));
    CHECK((request.flags & NVJ_SYNC_REQUEST_TRANSPORT) != 0u && request.setPlaying == 1u);
    CHECK(channel.tempoSent.load() == 1 && channel.transportSent.load() == 1);
    CHECK(!channel.tempoPending.load() && !channel.transportPending.load());
    channel.restoreRequest(request);
    CHECK(channel.tempoSent.load() == 0 && channel.transportSent.load() == 0);
    nvj::PluginSyncRequest again = channel.buildRequest(1.01, 0.01, 120.0);
    CHECK((again.flags & NVJ_SYNC_REQUEST_TEMPO) != 0u && near(again.setBpm, 101.0, 1.0e-12));
    CHECK((again.flags & NVJ_SYNC_REQUEST_TRANSPORT) != 0u && again.setPlaying == 1u);
    CHECK(channel.buildRequest(1.02, 0.01, 120.0).flags == 0u);

    channel.restoreRequest(again);
    channel.tempoValue.store(133.0);
    nvj::PluginSyncRequest newest = channel.buildRequest(1.03, 0.01, 120.0);
    CHECK(near(newest.setBpm, 133.0, 1.0e-12));

    nvj::plugintable::SyncChannel busy;
    busy.tempoValue.store(150.0);
    busy.tempoPending.store(true);
    nvj::PluginSyncRequest old;
    old.flags = NVJ_SYNC_REQUEST_TEMPO;
    old.setBpm = 90.0;
    busy.tempoSent.store(1);
    busy.restoreRequest(old);
    CHECK(near(busy.buildRequest(2.0, 0.01, 120.0).setBpm, 150.0, 1.0e-12));
}

void testStaleDetectionCountsUpdatesOnly() {
    Rig rig;
    rig.run(3.0);
    CHECK(rig.clock.active() == nvj::SyncSource::Plugin);
    rig.provider->frozen = true;
    for (int i = 0; i < 600; ++i) {
        ++rig.provider->sequence;
        rig.step();
    }
    CHECK(rig.clock.active() == nvj::SyncSource::Plugin);
    CHECK(rig.system.pluginSessionPresent());
}

void testTransportFollowsPluginWhileAnotherSourceLeads() {
    Rig rig;
    rig.config.pluginStartStop = true;
    rig.run(2.0);
    rig.provider->state.playing = 1;
    rig.run(0.5);
    for (int i = 0; i < 60; ++i) {
        rig.clock.report(presence(nvj::SyncSource::Timecode, 100.0));
        rig.step();
    }
    CHECK(rig.clock.active() == nvj::SyncSource::Timecode);
    rig.provider->state.playing = 0;
    for (int i = 0; i < 30; ++i) {
        rig.clock.report(presence(nvj::SyncSource::Timecode, 100.0));
        rig.step();
    }
    CHECK(rig.clock.active() == nvj::SyncSource::Timecode);
    CHECK(rig.paused);
}

void testTempoFollowTime() {
    Sim sim(22);
    sim.peer->bpm = 90.0;
    sim.clock.setTempo(120.0);
    const double first = sim.runUntil([&]() { return sim.following() && std::fabs(sim.clock.bpm() - 90.0) < 0.5; }, 5.0);
    CHECK(first >= 0.0);
    sim.run(3.0);
    for (double target : {120.0, 140.0, 90.0}) {
        sim.peer->setTempo(sim.now, target);
        const double took = sim.runUntil([&]() { return std::fabs(sim.clock.bpm() - target) < 0.5; }, 5.0);
        std::printf("plugin tempo step to %.0f BPM: followed after %.3f s\n", target, took);
        CHECK(took >= 0.0 && took < 1.0);
        sim.run(3.0);
        sim.measure(2.0);
        CHECK(percentile(sim.errors, 0.95) < 0.05);
    }
}

}

int main() {
    testNames();
    testSessionMapping();
    testSessionStopsProvider();
    testSessionStale();
    testFollowAndLock();
    testTempoOnly();
    testPriority();
    testAloneNeverTakesOver();
    testDefaultsSendNothing();
    testSendTempo();
    testStartStop();
    testOutageAndReturn();
    testNoSignalAndStale();
    testSessionReplacement();
    testAgeShiftsThePhase();
    testReceiveTimeIsCompensated();
    testJitterAgainstFrames();
    testFrozenDataKeepsTheClockRunning();
    testFallbackTime();
    testReturnAfterSilence();
    testPeerRateDrift();
    testFastPauseAndPlay();
    testTransportFlagBlink();
    testTempoFollowTime();
    testSessionAgeAndReceiveTime();
    testTrackerCarriesTheAge();
    testAcknowledgedTransportInTheTracker();
    testTransportRequestsAreRestored();
    testStaleDetectionCountsUpdatesOnly();
    testTransportFollowsPluginWhileAnotherSourceLeads();
    return testing::finish();
}
