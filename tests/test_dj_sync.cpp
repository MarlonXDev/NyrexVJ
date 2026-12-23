#include "check.hpp"
#include "control/link_session.hpp"
#include "control/plugin_sync_session.hpp"
#include "control/sync_system.hpp"
#include "control/udp_socket.hpp"
#include "core/beat_clock.hpp"
#include "core/link_tracker.hpp"
#include "core/plugin_table.hpp"
#include "stagelinq_sim.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace {

double circular(double a, double b, double modulus) {
    double d = std::fmod(a - b, modulus);
    if (d < 0.0) {
        d += modulus;
    }
    return std::min(d, modulus - d);
}

bool near(double a, double b, double tolerance) {
    return std::fabs(a - b) <= tolerance;
}

struct Random {
    std::uint64_t state;
    explicit Random(std::uint64_t seed) : state(seed) {}
    double next() {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        return static_cast<double>((state >> 33) & 0x7FFFFFFF) / 2147483648.0;
    }
    double between(double low, double high) { return low + (high - low) * next(); }
};

enum class Mood { Obedient, Fighter, Inverter, Deaf };

struct Peer {
    double beat = 0.0;
    double bpm = 120.0;
    int peers = 1;
    bool playing = false;
    Mood mood = Mood::Obedient;
    int fightsLeft = 1000000;
    double fightStep = 1.0;
    double reaction = 0.1;
    double clockTime = 0.0;
    int tempoRequests = 0;
    int transportRequests = 0;
    int ownTempoChanges = 0;
    int ownTransportChanges = 0;
    double pendingTempo = 0.0;
    double pendingTempoAt = -1.0;
    bool pendingTransport = false;
    double pendingTransportAt = -1.0;

    void advance(double dt) {
        clockTime += dt;
        beat += dt * bpm / 60.0;
        if (pendingTempoAt >= 0.0 && clockTime >= pendingTempoAt) {
            bpm = pendingTempo;
            pendingTempoAt = -1.0;
            ++ownTempoChanges;
        }
        if (pendingTransportAt >= 0.0 && clockTime >= pendingTransportAt) {
            playing = pendingTransport;
            pendingTransportAt = -1.0;
            ++ownTransportChanges;
        }
    }

    void requestTempo(double value) {
        ++tempoRequests;
        if (mood == Mood::Deaf) {
            return;
        }
        bpm = std::clamp(value, 20.0, 999.0);
        if (mood == Mood::Fighter && fightsLeft > 0) {
            --fightsLeft;
            pendingTempo = bpm + fightStep;
            pendingTempoAt = clockTime + reaction;
        }
    }

    void requestPlaying(bool value) {
        ++transportRequests;
        if (mood == Mood::Deaf) {
            return;
        }
        playing = value;
        if (mood == Mood::Inverter && fightsLeft > 0) {
            --fightsLeft;
            pendingTransport = !value;
            pendingTransportAt = clockTime + reaction;
        }
    }
};

class PeerLink : public nvj::LinkSession {
public:
    PeerLink(std::shared_ptr<Peer> peer, std::function<double()> now) : peer_(std::move(peer)), now_(std::move(now)) {}

    void setEnabled(bool enabled) override { enabled_ = enabled; }
    void setStartStopSync(bool) override {}

    nvj::LinkSample sample(double quantum) override {
        if (!enabled_) {
            return nvj::LinkSample{};
        }
        nvj::LinkSample s;
        s.valid = true;
        s.peers = peer_->peers;
        s.time = now_();
        s.bpm = peer_->bpm;
        s.phase = std::fmod(peer_->beat, quantum);
        s.playing = peer_->playing;
        return s;
    }

    void requestTempo(double bpm) override { peer_->requestTempo(bpm); }
    void requestPlaying(bool playing) override { peer_->requestPlaying(playing); }

private:
    std::shared_ptr<Peer> peer_;
    std::function<double()> now_;
    bool enabled_ = false;
};

class PeerProvider : public nvj::SyncProvider {
public:
    PeerProvider(std::shared_ptr<Peer> peer, std::function<double()> now) : peer_(std::move(peer)), now_(std::move(now)) {}

    bool frozen = false;
    bool gone = false;

    void tick() {
        if (!frozen) {
            ++sequence_;
            receivedAt_ = now_();
        }
    }

    void stop() override { stopped_ = true; }
    bool running() const override { return !stopped_; }
    bool failed() const override { return false; }
    std::string error() const override { return std::string(); }
    bool latest(nvj::PluginSyncState& out, double& at, unsigned long long& sequence) const override {
        if (gone) {
            return false;
        }
        out = nvj::PluginSyncState{};
        out.status = peer_->peers > 0 ? NVJ_SYNC_ACTIVE : NVJ_SYNC_ALONE;
        out.flags = NVJ_SYNC_HAS_TEMPO | NVJ_SYNC_HAS_BEAT | NVJ_SYNC_HAS_TRANSPORT | NVJ_SYNC_CAN_SET_TEMPO | NVJ_SYNC_CAN_SET_TRANSPORT;
        out.participants = static_cast<std::uint32_t>(peer_->peers + 1);
        out.bpm = peer_->bpm;
        out.beat = peer_->beat;
        out.quantum = quantum_;
        out.playing = peer_->playing ? 1u : 0u;
        std::string problem;
        if (!nvj::plugintable::sanitizeSyncState(out, problem)) {
            return false;
        }
        at = receivedAt_;
        sequence = sequence_;
        return true;
    }
    void requestTempo(double bpm) override {
        ++tempoCalls_;
        peer_->requestTempo(bpm);
    }
    void requestPlaying(bool playing) override {
        ++transportCalls_;
        peer_->requestPlaying(playing);
    }
    void setQuantum(double quantum) override { quantum_ = quantum; }
    unsigned long long tempoRequests() const override { return tempoCalls_; }
    unsigned long long transportRequests() const override { return transportCalls_; }
    unsigned long long updates() const override { return sequence_; }
    unsigned restarts() const override { return 0; }
    bool isolated() const override { return false; }
    double lastCallMs() const override { return 0.1; }

private:
    std::shared_ptr<Peer> peer_;
    std::function<double()> now_;
    bool stopped_ = false;
    unsigned long long sequence_ = 1;
    double receivedAt_ = 0.0;
    double quantum_ = 4.0;
    unsigned long long tempoCalls_ = 0;
    unsigned long long transportCalls_ = 0;
};

struct Rig {
    nvj::SyncSystem system;
    nvj::BeatClock clock;
    nvj::SyncConfig config;
    std::shared_ptr<Peer> peer;
    std::shared_ptr<PeerProvider> provider;
    bool viaPlugin;
    bool ownsPeer;
    double now = 1000.0;
    bool paused = false;
    double stepSeconds = 1.0 / 60.0;
    nvj::SyncSource lastSource = nvj::SyncSource::Manual;
    int sourceChanges = 0;
    int ticks = 0;

    explicit Rig(bool plugin, std::shared_ptr<Peer> shared = nullptr) : peer(shared ? shared : std::make_shared<Peer>()), viaPlugin(plugin), ownsPeer(shared == nullptr) {
        if (plugin) {
            provider = std::make_shared<PeerProvider>(peer, [this]() { return now; });
            system.setPluginSession(std::make_unique<nvj::PluginSyncSession>(provider, [this]() { return now; }));
            config.plugin = true;
        } else {
            system.setLinkSession(std::make_unique<PeerLink>(peer, [this]() { return now; }));
            config.link = true;
        }
        config.mode = nvj::SyncMode::Auto;
        system.configure(config);
    }

    nvj::SyncSource following() const { return viaPlugin ? nvj::SyncSource::Plugin : nvj::SyncSource::Link; }

    void sendTempo(bool on) {
        (viaPlugin ? config.pluginSendTempo : config.linkSendTempo) = on;
    }

    void startStop(bool on) {
        (viaPlugin ? config.pluginStartStop : config.linkStartStop) = on;
    }

    void step(double frame = -1.0) {
        const double dt = frame > 0.0 ? frame : stepSeconds;
        now += dt;
        if (ownsPeer) {
            peer->advance(dt);
        }
        if (provider) {
            provider->tick();
        }
        system.configure(config);
        system.update(dt, {}, clock, now);
        bool playing = !paused;
        if (system.syncTransport(playing)) {
            paused = !playing;
        }
        clock.advance(dt, !paused);
        const nvj::SyncSource active = clock.active();
        if (active != lastSource) {
            ++sourceChanges;
            lastSource = active;
        }
        ++ticks;
    }

    void run(double seconds) {
        const double end = now + seconds;
        while (now < end) {
            step();
        }
    }

    bool until(const std::function<bool()>& done, double seconds) {
        const double end = now + seconds;
        while (now < end) {
            step();
            if (done()) {
                return true;
            }
        }
        return done();
    }

    double beatError() const {
        return circular(clock.beat(), std::fmod(peer->beat + stepSeconds * peer->bpm / 60.0, 1.0), 1.0);
    }

    double phaseError() const {
        return circular(clock.beat(), std::fmod(peer->beat + stepSeconds * peer->bpm / 60.0, 4.0), 4.0);
    }

    double settledPhaseError(double seconds) {
        double worst = 0.0;
        const double end = now + seconds;
        while (now < end) {
            step();
            worst = std::max(worst, phaseError());
        }
        return worst;
    }
};

void followAt(bool plugin, double target) {
    Rig rig(plugin);
    rig.peer->bpm = target;
    rig.clock.setTempo(128.0);
    rig.run(8.0);
    const bool ok = rig.clock.active() == rig.following();
    CHECK(ok);
    CHECK(near(rig.clock.bpm(), target, 0.1));
    CHECK(rig.clock.locked());
    const double worst = rig.settledPhaseError(2.0);
    std::printf("%s peer at %g BPM: beat clock %.3f BPM, phase error over 2 s at most %.4f beats, source changes %d\n", plugin ? "plugin" : "link", target, rig.clock.bpm(), worst, rig.sourceChanges);
    CHECK(worst < 0.05);
    CHECK(rig.sourceChanges <= 2);
}

void testSupportedTempos() {
    for (bool plugin : {false, true}) {
        followAt(plugin, 60.0);
        followAt(plugin, 120.0);
        followAt(plugin, 40.0);
        followAt(plugin, 240.0);
    }
}

double foldedError(const Rig& rig, double scale) {
    const double modulus = 4.0 * scale;
    const double expected = (rig.peer->beat + rig.stepSeconds * rig.peer->bpm / 60.0) * scale;
    return circular(rig.clock.beat(), std::fmod(expected, modulus), modulus);
}

void foldedTempo(bool plugin, double target, double start, nvj::TempoFold fold, double scale) {
    Rig rig(plugin);
    rig.config.tempoFold = fold;
    rig.peer->bpm = start;
    rig.clock.setTempo(128.0);
    rig.run(4.0);
    rig.peer->bpm = target;
    rig.run(6.0);
    double lowest = 1.0e9;
    double highest = 0.0;
    double farthest = 0.0;
    int lockedFrames = 0;
    int frames = 0;
    bool finite = true;
    const unsigned long long jumpsBefore = rig.clock.jumps();
    const double end = rig.now + 6.0;
    while (rig.now < end) {
        rig.step();
        lowest = std::min(lowest, rig.clock.bpm());
        highest = std::max(highest, rig.clock.bpm());
        finite = finite && std::isfinite(rig.clock.bpm()) && std::isfinite(rig.clock.beat());
        if (scale > 0.0) {
            farthest = std::max(farthest, foldedError(rig, scale));
        }
        lockedFrames += rig.clock.locked() ? 1 : 0;
        ++frames;
    }
    CHECK(finite);
    CHECK(lowest >= nvj::kMinBpm && highest <= nvj::kMaxBpm);
    if (scale > 0.0) {
        CHECK(rig.clock.active() == rig.following());
        CHECK(near(rig.clock.bpm(), target * scale, 0.1));
        CHECK(lockedFrames == frames);
        CHECK(farthest < 0.06);
        CHECK(rig.clock.jumps() == jumpsBefore);
    } else {
        CHECK(rig.clock.active() != rig.following());
        CHECK(lockedFrames == 0);
    }
    std::printf("%s peer from %g to %g BPM, half and double time %s: clock %.2f BPM (%.2f to %.2f), locked in %d of %d frames, distance to the folded peer at most %.4f beats, source %s, %d source changes\n", plugin ? "plugin" : "link", start, target, nvj::tempoFoldName(fold),
        rig.clock.bpm(), lowest, highest, lockedFrames, frames, farthest, nvj::syncSourceName(rig.clock.active()), rig.sourceChanges);
}

void testUnsupportedTempos() {
    for (bool plugin : {false, true}) {
        foldedTempo(plugin, 30.0, 120.0, nvj::TempoFold::Auto, 2.0);
        foldedTempo(plugin, 30.0, 30.0, nvj::TempoFold::Auto, 2.0);
        foldedTempo(plugin, 300.0, 120.0, nvj::TempoFold::Auto, 0.5);
        foldedTempo(plugin, 999.0, 120.0, nvj::TempoFold::Auto, 0.125);
        foldedTempo(plugin, 20.0, 120.0, nvj::TempoFold::Auto, 2.0);
        foldedTempo(plugin, 174.0, 120.0, nvj::TempoFold::Half, 0.5);
        foldedTempo(plugin, 70.0, 120.0, nvj::TempoFold::Double, 2.0);
        foldedTempo(plugin, 30.0, 120.0, nvj::TempoFold::Off, 0.0);
        foldedTempo(plugin, 300.0, 120.0, nvj::TempoFold::Off, 0.0);
    }
}

double followTime(Rig& rig, double target, double tolerance) {
    rig.peer->bpm = target;
    const double start = rig.now;
    const bool ok = rig.until([&]() { return near(rig.clock.bpm(), target, tolerance) && rig.clock.locked(); }, 12.0);
    return ok ? rig.now - start : -1.0;
}

void testTempoJumps() {
    for (bool plugin : {false, true}) {
        Rig rig(plugin);
        rig.run(5.0);
        const double steps[] = {120.0, 60.0, 120.0, 90.0, 240.0, 40.0, 120.0, 180.0, 60.0};
        double slowest = 0.0;
        for (double target : steps) {
            const double took = followTime(rig, target, 0.3);
            CHECK(took >= 0.0);
            CHECK(took < 3.0);
            slowest = std::max(slowest, took);
            const double worst = rig.settledPhaseError(2.0);
            CHECK(worst < 0.06);
            CHECK(rig.clock.active() == rig.following());
        }
        std::printf("%s tempo jumps 120, 60, 120, 90, 240, 40, 120, 180, 60: the slowest return to a locked clock took %.2f s, source changes %d\n", plugin ? "plugin" : "link", slowest, rig.sourceChanges);

        Rig rapid(plugin);
        rapid.run(4.0);
        for (int i = 0; i < 40; ++i) {
            rapid.peer->bpm = i % 2 == 0 ? 60.0 : 120.0;
            rapid.run(0.5);
        }
        rapid.peer->bpm = 120.0;
        const bool settled = rapid.until([&]() { return near(rapid.clock.bpm(), 120.0, 0.3) && rapid.clock.locked(); }, 8.0);
        CHECK(settled);
        CHECK(rapid.clock.active() == rapid.following());
        CHECK(rapid.sourceChanges <= 2);
        const double worst = rapid.settledPhaseError(2.0);
        CHECK(worst < 0.06);
        std::printf("%s forty tempo jumps between 60 and 120 BPM, one every 0.5 s: back on the peer tempo, phase error %.4f beats, source changes %d\n", plugin ? "plugin" : "link", worst, rapid.sourceChanges);

        Rig phase(plugin);
        phase.run(5.0);
        for (double shift : {0.4, 1.3, 2.7, -0.9, 3.9}) {
            phase.peer->beat += shift;
            const bool back = phase.until([&]() { return phase.phaseError() < 0.05 && phase.clock.locked(); }, 3.0);
            CHECK(back);
            phase.run(1.0);
        }
        CHECK(phase.clock.active() == phase.following());
    }
}

void testSourceLadder() {
    const std::array<nvj::SyncSource, 8> order = {nvj::SyncSource::Network, nvj::SyncSource::DjLink, nvj::SyncSource::Mixxx, nvj::SyncSource::Timecode, nvj::SyncSource::Plugin, nvj::SyncSource::Link,
        nvj::SyncSource::MidiClock, nvj::SyncSource::Audio};
    const std::array<double, 8> timeouts = {2.0, 2.0, 1.0, 0.5, 1.5, 1.0, 1.0, 3.0};
    nvj::BeatClock clock;
    const double dt = 1.0 / 60.0;
    std::array<bool, 8> present = {true, true, true, true, true, true, true, true};
    std::array<double, 8> lastReport = {};
    double now = 0.0;
    auto tempoOf = [](int index) { return 100.0 + 5.0 * static_cast<double>(index); };
    auto frame = [&]() {
        now += dt;
        for (size_t i = 0; i < order.size(); ++i) {
            if (present[i]) {
                nvj::SyncObservation o;
                o.source = order[i];
                o.hasTempo = true;
                o.bpm = tempoOf(static_cast<int>(i));
                clock.report(o);
                lastReport[i] = now;
            }
        }
        clock.advance(dt, true);
    };
    for (int i = 0; i < 120; ++i) {
        frame();
    }
    CHECK(clock.active() == nvj::SyncSource::Network);
    CHECK(near(clock.bpm(), tempoOf(0), 0.5));
    for (size_t gone = 0; gone < order.size(); ++gone) {
        present[gone] = false;
        const double lastSeen = lastReport[gone];
        const nvj::SyncSource expected = gone + 1 < order.size() ? order[gone + 1] : nvj::SyncSource::Manual;
        double fellAfter = -1.0;
        for (int i = 0; i < 60 * 8 && fellAfter < 0.0; ++i) {
            frame();
            if (clock.active() != order[gone]) {
                fellAfter = now - lastSeen;
            }
        }
        CHECK(clock.active() == expected);
        CHECK(fellAfter > timeouts[gone] - 0.05 && fellAfter < timeouts[gone] + 0.1);
        if (gone + 1 < order.size()) {
            for (int i = 0; i < 90; ++i) {
                frame();
            }
            CHECK(near(clock.bpm(), tempoOf(static_cast<int>(gone) + 1), 0.5));
        }
        std::printf("source ladder: %s gone, %s took over after %.2f s (timeout %.2f s)\n", nvj::syncSourceName(order[gone]), nvj::syncSourceName(clock.active()), fellAfter, timeouts[gone]);
    }
    for (size_t back = order.size(); back-- > 0;) {
        present[back] = true;
        frame();
        CHECK(clock.active() == order[back]);
    }
    for (int i = 0; i < 90; ++i) {
        frame();
    }
    CHECK(clock.active() == nvj::SyncSource::Network);
    CHECK(near(clock.bpm(), tempoOf(0), 0.5));

    const nvj::SyncMode modes[] = {nvj::SyncMode::Audio, nvj::SyncMode::MidiClock, nvj::SyncMode::Timecode, nvj::SyncMode::DjLink, nvj::SyncMode::Network, nvj::SyncMode::Link, nvj::SyncMode::Mixxx, nvj::SyncMode::Plugin};
    for (nvj::SyncMode mode : modes) {
        const nvj::SyncSource forced = nvj::modeSource(mode);
        clock.setMode(mode);
        for (int i = 0; i < 30; ++i) {
            frame();
        }
        CHECK(clock.active() == forced);
        size_t index = 0;
        for (size_t i = 0; i < order.size(); ++i) {
            index = order[i] == forced ? i : index;
        }
        present[index] = false;
        for (int i = 0; i < 60 * 5; ++i) {
            frame();
        }
        CHECK(clock.active() == nvj::SyncSource::Manual);
        CHECK(clock.state() == nvj::LockState::Lost);
        present[index] = true;
        for (int i = 0; i < 10; ++i) {
            frame();
        }
        CHECK(clock.active() == forced);
    }
    clock.setMode(nvj::SyncMode::Auto);
    for (int i = 0; i < 30; ++i) {
        frame();
    }
    CHECK(clock.active() == nvj::SyncSource::Network);
}

struct Scenario {
    const char* name;
    bool plugin;
    Mood mood;
    nvj::SyncMode mode;
    bool sendTempo;
    bool startStop;
};

struct Counts {
    int tempo = 0;
    int transport = 0;
    int ownTempo = 0;
    int ownTransport = 0;
};

Counts runLoopScenario(const Scenario& scenario, int& midTempo, int& midTransport) {
    Rig rig(scenario.plugin);
    rig.peer->mood = scenario.mood;
    rig.config.mode = scenario.mode;
    rig.sendTempo(scenario.sendTempo);
    rig.startStop(scenario.startStop);
    rig.run(2.0);
    rig.clock.setTempo(100.0);
    rig.run(4.0);
    rig.paused = true;
    rig.run(4.0);
    rig.paused = false;
    rig.run(4.0);
    rig.peer->bpm = 90.0;
    rig.run(4.0);
    rig.peer->playing = !rig.peer->playing;
    rig.run(4.0);
    rig.clock.setTempo(140.0);
    rig.run(4.0);
    rig.paused = true;
    rig.run(4.0);
    rig.paused = false;
    rig.run(4.0);
    midTempo = rig.peer->tempoRequests;
    midTransport = rig.peer->transportRequests;
    rig.run(30.0);
    Counts counts;
    counts.tempo = rig.peer->tempoRequests;
    counts.transport = rig.peer->transportRequests;
    counts.ownTempo = rig.peer->ownTempoChanges;
    counts.ownTransport = rig.peer->ownTransportChanges;
    CHECK(std::isfinite(rig.clock.bpm()));
    return counts;
}

void testNoEndlessLoops() {
    const Mood moods[] = {Mood::Obedient, Mood::Fighter, Mood::Inverter, Mood::Deaf};
    const char* moodNames[] = {"obedient", "fighter", "inverter", "deaf"};
    const nvj::SyncMode modes[] = {nvj::SyncMode::Auto, nvj::SyncMode::Manual};
    int worstTempo = 0;
    int worstTransport = 0;
    int worstOwn = 0;
    int runs = 0;
    for (bool plugin : {false, true}) {
        for (int m = 0; m < 4; ++m) {
            for (nvj::SyncMode mode : modes) {
                for (int send = 0; send < 2; ++send) {
                    for (int transport = 0; transport < 2; ++transport) {
                        Scenario scenario{moodNames[m], plugin, moods[m], mode, send != 0, transport != 0};
                        int midTempo = 0;
                        int midTransport = 0;
                        const Counts counts = runLoopScenario(scenario, midTempo, midTransport);
                        ++runs;
                        CHECK(counts.tempo == midTempo);
                        CHECK(counts.transport == midTransport);
                        CHECK(counts.tempo <= 4);
                        CHECK(counts.transport <= 6);
                        CHECK(counts.ownTempo <= counts.tempo);
                        CHECK(counts.ownTransport <= counts.transport);
                        worstTempo = std::max(worstTempo, counts.tempo);
                        worstTransport = std::max(worstTransport, counts.transport);
                        worstOwn = std::max(worstOwn, counts.ownTempo + counts.ownTransport);
                    }
                }
            }
        }
    }
    std::printf("endless loop check: %d runs of 58 s with an obedient, a fighting, an inverting and a deaf peer, sending on and off, Automatic and Manual: at most %d tempo requests, %d transport requests and %d answers of the peer, none in the last 30 s of any run\n",
        runs, worstTempo, worstTransport, worstOwn);
}

void testTwoProgramsOnOneSession() {
    for (bool plugin : {false, true}) {
        auto peer = std::make_shared<Peer>();
        Rig a(plugin, peer);
        Rig b(plugin, peer);
        a.sendTempo(true);
        b.sendTempo(true);
        a.startStop(true);
        b.startStop(true);
        const double dt = 1.0 / 60.0;
        double time = 0.0;
        int toggles = 0;
        auto tick = [&]() {
            peer->advance(dt);
            a.step();
            b.step();
            time += dt;
        };
        for (int i = 0; i < 60 * 3; ++i) {
            tick();
        }
        for (int round = 0; round < 12; ++round) {
            Rig& who = round % 2 == 0 ? a : b;
            who.paused = !who.paused;
            ++toggles;
            for (int i = 0; i < 60 * 3; ++i) {
                tick();
            }
        }
        const int requestsAfterToggles = peer->transportRequests;
        for (int i = 0; i < 60 * 20; ++i) {
            tick();
        }
        CHECK(peer->transportRequests == requestsAfterToggles);
        CHECK(peer->tempoRequests <= 2);
        CHECK(a.paused == b.paused);
        CHECK(peer->transportRequests <= toggles + 2);
        std::printf("%s: two programs on one session, %d local play and pause changes, %d transport requests and %d tempo requests in total, none in the last 20 s, both end %s\n", plugin ? "plugin" : "link", toggles,
            peer->transportRequests, peer->tempoRequests, a.paused ? "paused" : "running");
    }
}

void testFlappingNetwork() {
    for (bool plugin : {false, true}) {
        Rig rig(plugin);
        Random random(plugin ? 77 : 33);
        rig.run(6.0);
        CHECK(rig.clock.active() == rig.following());
        int relocked = 0;
        double slowest = 0.0;
        double worstAfter = 0.0;
        bool finite = true;
        for (int cycle = 0; cycle < 20; ++cycle) {
            const double outage = random.between(0.2, 5.0);
            const double end = rig.now + outage;
            if (plugin) {
                rig.provider->frozen = true;
            } else {
                rig.peer->peers = 0;
            }
            while (rig.now < end) {
                rig.step(random.between(0.008, 0.030));
                finite = finite && std::isfinite(rig.clock.beat()) && std::isfinite(rig.clock.bpm());
            }
            if (plugin) {
                rig.provider->frozen = false;
            } else {
                rig.peer->peers = 1;
            }
            rig.peer->beat += random.between(0.0, 4.0);
            const double start = rig.now;
            const bool back = rig.until([&]() { return rig.clock.active() == rig.following() && rig.clock.locked() && rig.phaseError() < 0.06; }, 6.0);
            if (back) {
                ++relocked;
                slowest = std::max(slowest, rig.now - start);
            }
            double worst = 0.0;
            const double settle = rig.now + 2.0;
            while (rig.now < settle) {
                rig.step(random.between(0.008, 0.030));
                worst = std::max(worst, rig.phaseError());
            }
            worstAfter = std::max(worstAfter, worst);
        }
        CHECK(finite);
        CHECK(relocked == 20);
        CHECK(worstAfter < 0.12);
        CHECK(near(rig.clock.bpm(), 120.0, 0.2));
        std::printf("%s: 20 outages of 0.2 to 5 s with frame times of 8 to 30 ms, relocked %d times, the slowest after %.2f s, the worst phase error in the 2 s after a return %.4f beats\n", plugin ? "plugin" : "link", relocked, slowest,
            worstAfter);
    }
}

void testMusicDelay() {
    Rig rig(true);
    rig.peer->bpm = 128.0;
    rig.config.musicDelaySeconds = 2.5;
    rig.clock.setTempo(120.0);
    rig.run(2.4);
    CHECK(rig.clock.active() != rig.following() && near(rig.clock.bpm(), 120.0, 1.0e-9));
    rig.run(9.0);
    CHECK(rig.clock.active() == rig.following() && rig.clock.locked());
    const double behind = circular(rig.clock.beat(), std::fmod(rig.peer->beat + rig.stepSeconds * 128.0 / 60.0 - 2.5 * 128.0 / 60.0 + 400.0, 4.0), 4.0);
    std::printf("a plugin peer delayed by 2.5 s: the clock is %.4f beats from the delayed beat\n", behind);
    CHECK(behind < 0.06);
    rig.peer->bpm = 140.0;
    rig.run(2.3);
    CHECK(near(rig.clock.bpm(), 128.0, 0.1));
    rig.run(3.0);
    CHECK(near(rig.clock.bpm(), 140.0, 0.1));
    rig.config.musicDelaySeconds = 0.0;
    rig.run(6.0);
    CHECK(rig.clock.locked() && rig.settledPhaseError(1.0) < 0.06);
}

void testLongMusicDelayAtHighFrameRates() {
    Rig rig(true);
    rig.peer->bpm = 128.0;
    rig.stepSeconds = 1.0 / 500.0;
    rig.config.musicDelaySeconds = 30.0;
    rig.clock.setTempo(120.0);
    rig.run(36.0);
    std::printf("a plugin peer delayed by 30 s at 500 pictures a second: %.2f BPM\n", rig.clock.bpm());
    CHECK(rig.clock.active() == rig.following() && near(rig.clock.bpm(), 128.0, 0.1));
}

void testStageLinqNeverDrivesTheClock() {
    nvj::SyncSystem system;
    nvj::BeatClock clock;
    nvj::SyncConfig config;
    config.mode = nvj::SyncMode::Auto;
    config.stageLinq = true;
    system.configure(config);
    if (!system.stageLinqListening()) {
        std::printf("StageLinq in the sync system: not run, port %d could not be opened (%s)\n", nvj::kStageLinqDiscoveryPort, system.stageLinqError().c_str());
        return;
    }
    const std::vector<unsigned char> howdy = sltest::howdy(9, "Prime Go");
    CHECK(nvj::UdpSocket::sendLoopback(nvj::kStageLinqDiscoveryPort, howdy.data(), static_cast<int>(howdy.size())));
    double now = 50.0;
    for (int i = 0; i < 400 && system.stageLinq().deviceCount() == 0; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        now += 0.005;
        system.update(0.005, {}, clock, now);
    }
    CHECK(system.stageLinq().deviceCount() == 1);
    CHECK(system.stageLinq().devices()[0].deviceName == "Prime Go");
    const double before = clock.bpm();
    for (int i = 0; i < 600; ++i) {
        now += 0.005;
        const std::vector<unsigned char> repeat = sltest::howdy(9, "Prime Go");
        if (i % 50 == 0) {
            nvj::UdpSocket::sendLoopback(nvj::kStageLinqDiscoveryPort, repeat.data(), static_cast<int>(repeat.size()));
        }
        system.update(0.005, {}, clock, now);
        clock.advance(0.005, true);
    }
    CHECK(clock.active() == nvj::SyncSource::Manual);
    CHECK(near(clock.bpm(), before, 1.0e-9));
    for (int i = 0; i < static_cast<int>(nvj::kSyncSourceCount); ++i) {
        const nvj::SyncSource source = static_cast<nvj::SyncSource>(i);
        if (source != nvj::SyncSource::Manual) {
            CHECK(!clock.present(source));
        }
    }
    CHECK(system.stageLinq().frames() >= 1);
    std::printf("StageLinq in the sync system: %llu datagrams on port %d, %zu device listed, the beat clock stayed on Manual at %.3f BPM and no source was present\n", system.stageLinqDatagrams(), nvj::kStageLinqDiscoveryPort,
        system.stageLinq().deviceCount(), clock.bpm());
}

}

int main() {
    testSupportedTempos();
    testUnsupportedTempos();
    testTempoJumps();
    testSourceLadder();
    testNoEndlessLoops();
    testTwoProgramsOnOneSession();
    testFlappingNetwork();
    testMusicDelay();
    testLongMusicDelayAtHighFrameRates();
    testStageLinqNeverDrivesTheClock();
    return testing::finish();
}
