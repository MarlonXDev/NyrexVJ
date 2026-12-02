#include "check.hpp"
#include "control/plugin_sync_session.hpp"
#include "control/sync_system.hpp"
#include "core/beat_clock.hpp"
#include "core/plugin_table.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>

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
    bool latest(nvj::PluginSyncState& out, double& receivedAt, unsigned long long& seq) const override {
        if (!has) {
            return false;
        }
        out = state;
        receivedAt = 0.0;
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
    return testing::finish();
}
