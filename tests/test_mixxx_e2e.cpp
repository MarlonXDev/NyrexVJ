#include "check.hpp"
#include "control/mixxx_input.hpp"
#include "control/sync_system.hpp"
#include "core/beat_clock.hpp"
#include "core/mixxx_bridge.hpp"
#include "mixxx/fake_port.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace {

struct Message {
    double time = 0.0;
    int status = 0;
    int data1 = 0;
    int data2 = 0;
};

struct TruthDeck {
    std::vector<int> phase;
    std::vector<int> bpm;
    std::vector<int> flags;
};

struct Session {
    bool ok = false;
    std::string name;
    int durationMs = 0;
    int truthStepMs = 0;
    int sent = 0;
    int dropped = 0;
    bool emulated = false;
    std::vector<Message> messages;
    std::vector<TruthDeck> truth;
};

Session loadSession(const std::string& name) {
    Session session;
    session.name = name;
    std::ifstream file(std::string(NYREXVJ_TEST_DATA) + "/mixxx/session_" + name + ".json", std::ios::binary);
    std::ostringstream text;
    text << file.rdbuf();
    const nlohmann::json json = nlohmann::json::parse(text.str(), nullptr, false);
    if (!json.is_object() || !json.contains("messages") || !json.contains("messageFields") || !json.contains("truth")) {
        return session;
    }
    session.emulated = json.value("emulated", false);
    session.durationMs = json.value("durationMs", 0);
    session.sent = json.value("sent", 0);
    session.dropped = json.value("dropped", 0);
    int column[4] = {-1, -1, -1, -1};
    const char* names[4] = {"ms", "status", "data1", "data2"};
    const nlohmann::json& fields = json["messageFields"];
    for (size_t i = 0; i < fields.size(); ++i) {
        for (int k = 0; k < 4; ++k) {
            if (fields[i].get<std::string>() == names[k]) {
                column[k] = static_cast<int>(i);
            }
        }
    }
    if (column[0] < 0 || column[1] < 0 || column[2] < 0 || column[3] < 0) {
        return session;
    }
    for (const nlohmann::json& row : json["messages"]) {
        session.messages.push_back({row[static_cast<size_t>(column[0])].get<int>() / 1000.0, row[static_cast<size_t>(column[1])].get<int>(),
            row[static_cast<size_t>(column[2])].get<int>(), row[static_cast<size_t>(column[3])].get<int>()});
    }
    session.truthStepMs = json["truth"].value("stepMs", 0);
    for (const nlohmann::json& deck : json["truth"]["decks"]) {
        session.truth.push_back({deck["phase"].get<std::vector<int>>(), deck["bpm"].get<std::vector<int>>(), deck["flags"].get<std::vector<int>>()});
    }
    session.ok = session.emulated && !session.messages.empty() && session.truthStepMs > 0 && !session.truth.empty();
    return session;
}

double circular(double a, double b, double modulus) {
    double d = std::fmod(a - b, modulus);
    if (d < 0.0) {
        d += modulus;
    }
    return std::min(d, modulus - d);
}

struct Percentiles {
    size_t count = 0;
    double p50 = 0.0;
    double p95 = 0.0;
    double p99 = 0.0;
    double max = 0.0;
};

Percentiles percentiles(std::vector<double> values) {
    Percentiles result;
    result.count = values.size();
    if (values.empty()) {
        return result;
    }
    std::sort(values.begin(), values.end());
    auto rank = [&](double p) {
        const size_t index = static_cast<size_t>(std::ceil(p * static_cast<double>(values.size())));
        return values[std::min(index == 0 ? size_t(0) : index - 1, values.size() - 1)];
    };
    result.p50 = rank(0.50);
    result.p95 = rank(0.95);
    result.p99 = rank(0.99);
    result.max = values.back();
    return result;
}

struct Meter {
    std::vector<double> phase;
    std::vector<double> clockBpm;
    std::vector<double> decodedBpm;
};

struct Rig {
    nvj::SyncSystem system;
    nvj::BeatClock clock;
    std::shared_ptr<mixxxtest::Port> port = std::make_shared<mixxxtest::Port>();
    nvj::SyncConfig config;
    const Session& session;
    size_t next = 0;
    long step = 0;
    const double origin = 1000.0;
    const double dt = 0.005;
    double now = 1000.0;
    Meter* meter = nullptr;

    explicit Rig(const Session& s, int deck = 0) : session(s) {
        system.mixxxInput().setFactory(mixxxtest::factoryFor(port));
        config.mode = nvj::SyncMode::Auto;
        config.mixxx = true;
        config.mixxxDevice = "NyrexVJ Bridge";
        config.mixxxDeck = deck;
        system.configure(config);
    }

    double time() const { return now - origin; }

    const nvj::MixxxTracker& mixxx() const { return system.mixxx(); }

    nvj::MixxxDiagnostics diagnostics() { return system.mixxxInput().diagnose(system.mixxx(), now); }

    void advance() {
        ++step;
        now = origin + static_cast<double>(step) * dt;
        port->now = now;
        while (next < session.messages.size() && origin + session.messages[next].time <= now) {
            const Message& m = session.messages[next++];
            port->queue.push_back({m.status, m.data1, m.data2, origin + m.time});
        }
        system.configure(config);
        system.update(dt, {}, clock, now);
        clock.advance(dt, true);
        if (meter != nullptr) {
            sample();
        }
    }

    void runTo(double seconds) {
        while (time() < seconds) {
            advance();
        }
    }

    void sample() {
        const long every = session.truthStepMs / 5;
        if (every <= 0 || step % every != 0) {
            return;
        }
        const size_t index = static_cast<size_t>(step / every);
        const nvj::MixxxTracker& m = system.mixxx();
        if (m.status() != nvj::MixxxStatus::Following || clock.active() != nvj::SyncSource::Mixxx) {
            return;
        }
        const size_t deck = static_cast<size_t>(m.selected() - 1);
        if (deck >= session.truth.size() || index >= session.truth[deck].phase.size()) {
            return;
        }
        const TruthDeck& truth = session.truth[deck];
        if ((truth.flags[index] & 3) != 3 || truth.bpm[index] <= 0) {
            return;
        }
        meter->phase.push_back(circular(clock.beat(), truth.phase[index] / 10000.0, 1.0));
        meter->clockBpm.push_back(std::fabs(clock.bpm() - truth.bpm[index] / 1000.0));
        meter->decodedBpm.push_back(std::fabs(m.deck(m.selected() - 1).bpm - truth.bpm[index] / 1000.0));
    }
};

bool near(double a, double b, double tolerance) {
    return std::fabs(a - b) <= tolerance;
}

void report(const Session& session, const Meter& meter) {
    const Percentiles phase = percentiles(meter.phase);
    const Percentiles clockBpm = percentiles(meter.clockBpm);
    const Percentiles decoded = percentiles(meter.decodedBpm);
    size_t glitches = 0;
    for (double error : meter.decodedBpm) {
        glitches += error > 1.0 ? 1 : 0;
    }
    std::printf("mixxx emulated %s, not a Mixxx measurement, %zu samples while following, %d messages sent and %d dropped by the emulated port\n", session.name.c_str(), phase.count, session.sent,
        session.dropped);
    std::printf("  phase error of the beat clock against the emulated deck, in beats: p50 %.4f p95 %.4f p99 %.4f max %.4f\n", phase.p50, phase.p95, phase.p99, phase.max);
    std::printf("  tempo of the beat clock against the emulated deck, in BPM: p50 %.3f p95 %.3f p99 %.3f max %.3f\n", clockBpm.p50, clockBpm.p95, clockBpm.p99, clockBpm.max);
    std::printf("  tempo as decoded from the messages against the emulated deck, in BPM: p50 %.3f p95 %.3f p99 %.3f max %.3f, %zu samples off by more than 1 BPM\n", decoded.p50, decoded.p95, decoded.p99,
        decoded.max, glitches);
}

const Session& session(const std::string& name) {
    static std::vector<std::unique_ptr<Session>> loaded;
    for (const std::unique_ptr<Session>& item : loaded) {
        if (item->name == name) {
            return *item;
        }
    }
    loaded.push_back(std::unique_ptr<Session>(new Session(loadSession(name))));
    return *loaded.back();
}

unsigned long long countMessages(const Session& s, int status, int controller, double from, double to) {
    unsigned long long count = 0;
    for (const Message& m : s.messages) {
        if (m.time >= from && m.time < to && m.status == status && m.data1 == controller) {
            ++count;
        }
    }
    return count;
}

void testSessionsAreEmulated() {
    const char* names[] = {"four_decks", "pitch_ramp", "empty_track", "cue_preview", "controller_reload", "steady", "jitter", "message_loss"};
    for (const char* name : names) {
        const Session& s = session(name);
        CHECK(s.ok);
        CHECK(s.emulated);
        CHECK(s.messages.size() > 300);
        CHECK(s.durationMs >= 12000);
        CHECK(s.sent >= static_cast<int>(s.messages.size()));
        for (size_t i = 1; i < s.messages.size(); ++i) {
            if (s.messages[i].time < s.messages[i - 1].time) {
                CHECK(false);
                break;
            }
        }
    }
    CHECK(session("steady").dropped == 0);
    CHECK(session("jitter").dropped == 0);
    CHECK(session("message_loss").dropped > 0);
}

void testFourDecks() {
    const Session& s = session("four_decks");
    Rig rig(s);
    Meter meter;
    rig.meter = &meter;
    rig.runTo(0.5);
    CHECK(rig.mixxx().status() == nvj::MixxxStatus::Idle);
    CHECK(rig.mixxx().decksReported() == 4);
    CHECK(rig.mixxx().decksLoaded() == 4);
    CHECK(rig.mixxx().selected() == 0);
    CHECK(rig.mixxx().deck(2).orientation == nvj::MixxxOrientation::Left);
    CHECK(rig.mixxx().deck(3).orientation == nvj::MixxxOrientation::Right);
    CHECK(near(rig.mixxx().deck(2).bpm, 126.0, 1.0e-9));
    CHECK(near(rig.mixxx().deck(3).bpm, 132.0, 1.0e-9));

    rig.runTo(2.5);
    CHECK(rig.mixxx().status() == nvj::MixxxStatus::Following);
    CHECK(rig.mixxx().selected() == 3);
    CHECK(rig.clock.active() == nvj::SyncSource::Mixxx);
    CHECK(near(rig.clock.bpm(), 126.0, 0.2));
    CHECK(rig.mixxx().deck(2).playing);
    CHECK(!rig.mixxx().deck(0).playing);

    rig.runTo(3.8);
    CHECK(rig.mixxx().decksPlaying() == 2);
    CHECK(rig.mixxx().selected() == 3);
    CHECK(rig.mixxx().switches() == 1);

    rig.runTo(5.5);
    CHECK(rig.mixxx().selected() == 1);
    CHECK(near(rig.clock.bpm(), 124.0, 0.2));
    rig.runTo(6.5);
    CHECK(rig.mixxx().deck(2).volume == 0);
    CHECK(rig.mixxx().selected() == 1);

    rig.runTo(7.5);
    CHECK(rig.mixxx().deck(3).playing && rig.mixxx().deck(3).leader);
    CHECK(rig.mixxx().selected() == 1);

    rig.runTo(11.5);
    CHECK(rig.mixxx().selected() == 4);
    CHECK(near(rig.clock.bpm(), 132.0, 0.2));
    CHECK(near(rig.mixxx().crossfader(), 1.0, 1.0e-3));

    rig.runTo(12.5);
    CHECK(rig.mixxx().deck(1).playing);
    CHECK(rig.mixxx().selected() == 4);

    rig.runTo(14.5);
    CHECK(rig.mixxx().selected() == 2);
    CHECK(rig.clock.active() == nvj::SyncSource::Mixxx);
    CHECK(near(rig.clock.bpm(), 128.0, 0.2));
    CHECK(rig.mixxx().switches() == 4);
    CHECK(rig.mixxx().ignored() == 0);
    CHECK(rig.mixxx().incompatible() == 0);
    CHECK(rig.mixxx().reconnects() == 0);
    report(s, meter);

    Rig fixed(s, 4);
    fixed.runTo(2.5);
    CHECK(fixed.mixxx().selected() == 4);
    CHECK(fixed.mixxx().status() == nvj::MixxxStatus::Idle);
    CHECK(nvj::mixxxSetupHint(fixed.diagnostics()) == nvj::MixxxHint::NoDeckPlaying);
    fixed.runTo(8.0);
    CHECK(fixed.mixxx().status() == nvj::MixxxStatus::Following);
    CHECK(near(fixed.clock.bpm(), 132.0, 0.2));
    CHECK(nvj::mixxxSetupHint(fixed.diagnostics()) == nvj::MixxxHint::None);
}

void testPitchRamp() {
    const Session& s = session("pitch_ramp");
    Rig rig(s);
    Meter meter;
    rig.meter = &meter;
    rig.runTo(2.5);
    CHECK(rig.mixxx().status() == nvj::MixxxStatus::Following);
    CHECK(near(rig.clock.bpm(), 124.0, 0.05));
    double previous = rig.clock.bpm();
    bool monotonic = true;
    double lag = 0.0;
    while (rig.time() < 9.0) {
        rig.advance();
        if (rig.time() > 3.2 && rig.clock.bpm() + 1.0e-9 < previous) {
            monotonic = false;
        }
        previous = rig.clock.bpm();
        if (rig.time() > 3.5) {
            const double truth = 124.0 + (rig.time() - 3.0);
            lag = std::max(lag, truth - rig.clock.bpm());
        }
    }
    CHECK(monotonic);
    CHECK(lag > 0.0);
    rig.runTo(9.8);
    CHECK(near(rig.clock.bpm(), 130.0, 0.05));
    CHECK(near(rig.mixxx().deck(0).bpm, 130.0, 1.0e-9));
    rig.runTo(11.5);
    CHECK(near(rig.clock.bpm(), 126.0, 0.05));
    CHECK(rig.mixxx().jumps() == 0);
    CHECK(rig.mixxx().switches() == 1);
    CHECK(rig.mixxx().ignored() == 0);
    const unsigned long long updates = countMessages(s, 0xB0, nvj::kMixxxCcBpmLow, 3.0, 9.5);
    const unsigned long long fast = countMessages(s, 0xB0, nvj::kMixxxCcBpmLow, 10.0, 11.0);
    CHECK(updates >= 120);
    CHECK(fast >= 24);
    std::printf("mixxx emulated pitch_ramp: the script sent %llu tempo updates (3 control changes each, %llu messages) for the six second ramp, %.1f updates per second, and %llu updates for the half second ramp; the script has no rate limit; the beat clock trailed the ramp by at most %.2f BPM\n",
        updates, updates * 3, static_cast<double>(updates) / 6.0, fast, lag);
    report(s, meter);
}

void testEmptyTrack() {
    const Session& s = session("empty_track");
    Rig rig(s);
    Meter meter;
    rig.meter = &meter;
    rig.runTo(2.0);
    CHECK(rig.mixxx().status() == nvj::MixxxStatus::Following);
    CHECK(rig.mixxx().selected() == 2);
    CHECK(rig.mixxx().decksReported() == 2);
    CHECK(rig.mixxx().decksLoaded() == 1);
    CHECK(!rig.mixxx().deck(0).loaded);
    CHECK(rig.mixxx().deck(0).bpm == 0.0);

    rig.runTo(3.5);
    CHECK(rig.mixxx().status() == nvj::MixxxStatus::Idle);
    CHECK(nvj::mixxxSetupHint(rig.diagnostics()) == nvj::MixxxHint::NoDeckPlaying);

    rig.runTo(4.2);
    CHECK(rig.mixxx().deck(0).loaded);
    CHECK(rig.mixxx().decksLoaded() == 2);

    rig.runTo(6.0);
    CHECK(rig.mixxx().deck(0).playing);
    CHECK(rig.mixxx().deck(0).bpm == 0.0);
    CHECK(rig.mixxx().status() == nvj::MixxxStatus::Idle);
    CHECK(rig.mixxx().selected() == 0);
    CHECK(rig.clock.active() != nvj::SyncSource::Mixxx);
    CHECK(nvj::mixxxSetupHint(rig.diagnostics()) == nvj::MixxxHint::NoTempo);

    rig.runTo(8.2);
    CHECK(rig.mixxx().status() == nvj::MixxxStatus::Following);
    CHECK(rig.mixxx().selected() == 1);
    CHECK(near(rig.clock.bpm(), 122.0, 0.2));
    CHECK(nvj::mixxxSetupHint(rig.diagnostics()) == nvj::MixxxHint::None);

    rig.runTo(10.2);
    CHECK(rig.mixxx().status() == nvj::MixxxStatus::Idle);
    CHECK(!rig.mixxx().deck(0).loaded);
    CHECK(rig.mixxx().deck(0).bpm == 0.0);
    CHECK(rig.mixxx().decksLoaded() == 1);
    CHECK(nvj::mixxxSetupHint(rig.diagnostics()) == nvj::MixxxHint::NoDeckPlaying);

    rig.runTo(12.8);
    CHECK(rig.mixxx().status() == nvj::MixxxStatus::Following);
    CHECK(rig.mixxx().selected() == 1);
    CHECK(near(rig.clock.bpm(), 128.0, 0.2));
    CHECK(rig.mixxx().ignored() == 0);
    CHECK(rig.mixxx().jumps() == 0);
    report(s, meter);

    Rig fixed(s, 1);
    fixed.runTo(2.0);
    CHECK(nvj::mixxxSetupHint(fixed.diagnostics()) == nvj::MixxxHint::NoDeckLoaded);
    fixed.runTo(4.5);
    CHECK(nvj::mixxxSetupHint(fixed.diagnostics()) == nvj::MixxxHint::NoDeckPlaying);
    fixed.runTo(6.0);
    CHECK(nvj::mixxxSetupHint(fixed.diagnostics()) == nvj::MixxxHint::NoTempo);
    fixed.runTo(8.5);
    CHECK(fixed.mixxx().status() == nvj::MixxxStatus::Following);
    fixed.runTo(10.2);
    CHECK(nvj::mixxxSetupHint(fixed.diagnostics()) == nvj::MixxxHint::NoDeckLoaded);
}

void testCuePreview() {
    const Session& s = session("cue_preview");
    Rig rig(s);
    Meter meter;
    rig.meter = &meter;
    rig.runTo(2.5);
    CHECK(rig.mixxx().selected() == 1);
    CHECK(rig.mixxx().status() == nvj::MixxxStatus::Following);

    rig.runTo(4.0);
    CHECK(rig.mixxx().deck(1).playing && rig.mixxx().deck(1).cue);
    CHECK(rig.mixxx().selected() == 1);
    CHECK(rig.mixxx().signals().cue == 0.0f);
    CHECK(near(rig.clock.bpm(), 124.0, 0.2));

    rig.runTo(5.5);
    CHECK(!rig.mixxx().deck(1).playing && !rig.mixxx().deck(1).cue);
    CHECK(rig.mixxx().selected() == 1);

    rig.runTo(7.0);
    CHECK(rig.mixxx().deck(1).playing && rig.mixxx().deck(1).cue);
    CHECK(rig.mixxx().selected() == 1);
    CHECK(rig.mixxx().switches() == 1);
    CHECK(near(rig.clock.bpm(), 124.0, 0.2));

    rig.runTo(8.5);
    CHECK(rig.mixxx().status() == nvj::MixxxStatus::Idle);
    CHECK(rig.mixxx().selected() == 0);

    rig.runTo(10.0);
    CHECK(rig.mixxx().status() == nvj::MixxxStatus::Following);
    CHECK(rig.mixxx().selected() == 2);
    CHECK(rig.mixxx().deck(1).cue);
    CHECK(rig.mixxx().signals().cue == 1.0f);
    CHECK(rig.clock.active() == nvj::SyncSource::Mixxx);
    CHECK(near(rig.clock.bpm(), 128.0, 0.2));

    rig.runTo(11.5);
    CHECK(rig.mixxx().status() == nvj::MixxxStatus::Idle);
    CHECK(rig.mixxx().ignored() == 0);
    std::printf("mixxx emulated cue_preview: a deck in cue preview (play and cue indicator on) was ignored while the crossfader cut it and while it was as loud as the playing deck, and it took the clock only when it was the only deck that ran; whether it should is an open question for the maintainer\n");
    report(s, meter);
}

void testControllerReload() {
    const Session& s = session("controller_reload");
    Rig rig(s);
    Meter meter;
    rig.meter = &meter;
    rig.runTo(2.5);
    CHECK(rig.mixxx().status() == nvj::MixxxStatus::Following);
    CHECK(rig.clock.active() == nvj::SyncSource::Mixxx);
    CHECK(rig.mixxx().decksReported() == 2);

    rig.runTo(3.5);
    CHECK(rig.mixxx().status() == nvj::MixxxStatus::Following);
    CHECK(rig.clock.active() == nvj::SyncSource::Mixxx);
    rig.runTo(4.6);
    CHECK(rig.mixxx().status() == nvj::MixxxStatus::Following);
    CHECK(rig.clock.active() == nvj::SyncSource::Mixxx);
    CHECK(rig.mixxx().reconnects() == 0);

    rig.runTo(7.0);
    CHECK(rig.mixxx().status() == nvj::MixxxStatus::Following);
    CHECK(rig.clock.active() != nvj::SyncSource::Mixxx);
    rig.runTo(8.5);
    CHECK(rig.mixxx().status() == nvj::MixxxStatus::Lost);
    CHECK(!rig.mixxx().signals().valid);
    CHECK(nvj::mixxxSetupHint(rig.diagnostics()) == nvj::MixxxHint::Lost);

    rig.runTo(9.6);
    CHECK(rig.mixxx().status() == nvj::MixxxStatus::Following);
    CHECK(rig.mixxx().reconnects() == 1);
    CHECK(rig.clock.active() == nvj::SyncSource::Mixxx);
    CHECK(rig.mixxx().selected() == 1);

    rig.runTo(11.3);
    CHECK(rig.mixxx().decksReported() == 2);
    CHECK(!rig.mixxx().deck(2).seen);
    CHECK(rig.mixxx().selected() == 1);

    rig.runTo(12.5);
    CHECK(rig.mixxx().decksReported() == 4);
    CHECK(rig.mixxx().deck(2).seen && rig.mixxx().deck(2).playing);
    CHECK(rig.mixxx().selected() == 1);
    CHECK(rig.mixxx().reconnects() == 1);

    rig.runTo(14.5);
    CHECK(rig.mixxx().selected() == 3);
    CHECK(rig.mixxx().status() == nvj::MixxxStatus::Following);
    CHECK(near(rig.clock.bpm(), 126.0, 0.2));
    CHECK(rig.mixxx().ignored() == 0);
    CHECK(rig.mixxx().incompatible() == 0);
    report(s, meter);

    Rig fixed(s, 3);
    fixed.runTo(2.9);
    CHECK(fixed.mixxx().status() == nvj::MixxxStatus::Idle);
    CHECK(fixed.mixxx().selected() == 0);
    CHECK(!fixed.mixxx().deck(2).seen);
    CHECK(nvj::mixxxSetupHint(fixed.diagnostics()) == nvj::MixxxHint::DeckNotReported);
    fixed.runTo(13.0);
    CHECK(fixed.mixxx().deck(2).seen);
    CHECK(fixed.mixxx().status() == nvj::MixxxStatus::Following);
    CHECK(fixed.mixxx().selected() == 3);
    CHECK(nvj::mixxxSetupHint(fixed.diagnostics()) == nvj::MixxxHint::None);
}

void testLostMiddleByteGivesWrongTempoUntilRefresh() {
    nvj::MixxxTracker t;
    t.setEnabled(true);
    t.onControlChange(nvj::kMixxxGlobalChannel, nvj::kMixxxCcHeartbeat, nvj::kMixxxHeartbeatValue, 0.0);
    auto bpm = [&](double value, bool dropMiddle, double now) {
        const int raw = static_cast<int>(std::lround(value * 1000.0));
        t.onControlChange(0, nvj::kMixxxCcBpmHigh, (raw >> 14) & 0x7F, now);
        if (!dropMiddle) {
            t.onControlChange(0, nvj::kMixxxCcBpmMiddle, (raw >> 7) & 0x7F, now);
        }
        t.onControlChange(0, nvj::kMixxxCcBpmLow, raw & 0x7F, now);
    };
    bpm(124.0, false, 0.1);
    CHECK(near(t.deck(0).bpm, 124.0, 1.0e-9));
    bpm(128.0, true, 0.2);
    CHECK(near(t.deck(0).bpm, 123.904, 1.0e-9));
    bpm(128.0, false, 0.3);
    CHECK(near(t.deck(0).bpm, 128.0, 1.0e-9));
    std::printf("mixxx emulated message loss at the decoder: a tempo update whose middle control change (CC 21) is lost decodes to 123.904 BPM instead of 128.000 until the next complete update or the full refresh of the script (every 2 s); a lost low part (CC 22) keeps the old tempo\n");
}

void testSteadyAndJitter() {
    const Session& base = session("steady");
    const Session& shaken = session("jitter");
    Meter baseMeter;
    Meter shakenMeter;
    int states[2][4] = {};
    const Session* sessions[2] = {&base, &shaken};
    Meter* meters[2] = {&baseMeter, &shakenMeter};
    Percentiles heartbeat[2];
    Percentiles phaseGaps[2];
    for (int k = 0; k < 2; ++k) {
        Rig rig(*sessions[k]);
        rig.meter = meters[k];
        rig.runTo(3.0);
        states[k][0] = rig.mixxx().selected();
        CHECK(rig.mixxx().status() == nvj::MixxxStatus::Following);
        CHECK(rig.clock.active() == nvj::SyncSource::Mixxx);
        CHECK(near(rig.clock.bpm(), 124.0, 0.2));
        rig.runTo(7.9);
        CHECK(near(rig.clock.bpm(), 126.0, 0.2));
        rig.runTo(10.5);
        states[k][1] = rig.mixxx().selected();
        CHECK(rig.mixxx().selected() == 2);
        CHECK(near(rig.clock.bpm(), 128.0, 0.2));
        rig.runTo(13.0);
        states[k][2] = rig.mixxx().selected();
        CHECK(rig.mixxx().selected() == 2);
        CHECK(rig.mixxx().ignored() == 0);
        CHECK(rig.mixxx().incompatible() == 0);
        CHECK(rig.mixxx().reconnects() == 0);
        CHECK(rig.mixxx().jumps() == 0);
        rig.runTo(15.5);
        const nvj::MixxxDiagnostics d = rig.diagnostics();
        heartbeat[k].count = d.heartbeatInterval.count;
        heartbeat[k].p50 = d.heartbeatInterval.mean;
        heartbeat[k].p95 = d.heartbeatInterval.p95;
        heartbeat[k].max = d.heartbeatInterval.max;
        phaseGaps[k].count = d.phaseInterval.count;
        phaseGaps[k].p50 = d.phaseInterval.mean;
        phaseGaps[k].p95 = d.phaseInterval.p95;
        phaseGaps[k].max = d.phaseInterval.max;
        CHECK(d.heartbeatInterval.count >= 14);
        CHECK(d.phaseInterval.count > 100);
    }
    CHECK(states[0][0] == states[1][0] && states[0][1] == states[1][1] && states[0][2] == states[1][2]);
    CHECK(shaken.messages.size() == static_cast<size_t>(shaken.sent));
    report(base, baseMeter);
    report(shaken, shakenMeter);
    for (int k = 0; k < 2; ++k) {
        std::printf("mixxx emulated %s: interval between heartbeats mean %.1f ms p95 %.1f ms max %.1f ms; interval between phase messages of a deck mean %.1f ms p95 %.1f ms max %.1f ms (as measured by the diagnostics of the tracker)\n",
            sessions[k]->name.c_str(), heartbeat[k].p50 * 1000.0, heartbeat[k].p95 * 1000.0, heartbeat[k].max * 1000.0, phaseGaps[k].p50 * 1000.0, phaseGaps[k].p95 * 1000.0, phaseGaps[k].max * 1000.0);
    }
}

void testMessageLoss() {
    const Session& s = session("message_loss");
    Rig rig(s);
    Meter meter;
    rig.meter = &meter;
    double lostAt = -1.0;
    double backAt = -1.0;
    double followAt = -1.0;
    double sourceBackAt = -1.0;
    double lastHeartbeat = 0.0;
    for (const Message& m : s.messages) {
        if (m.status == 0xBF && m.data1 == nvj::kMixxxCcHeartbeat && m.time < 9.0) {
            lastHeartbeat = m.time;
        }
    }
    while (rig.time() < 16.0) {
        rig.advance();
        const double t = rig.time();
        if (lostAt < 0.0 && rig.mixxx().status() == nvj::MixxxStatus::Lost) {
            lostAt = t;
        }
        if (lostAt >= 0.0 && backAt < 0.0 && rig.mixxx().connected()) {
            backAt = t;
        }
        if (backAt >= 0.0 && followAt < 0.0 && rig.mixxx().status() == nvj::MixxxStatus::Following) {
            followAt = t;
        }
        if (backAt >= 0.0 && sourceBackAt < 0.0 && rig.clock.active() == nvj::SyncSource::Mixxx) {
            sourceBackAt = t;
        }
    }
    CHECK(lostAt > 9.0 && lostAt < 13.0);
    CHECK(backAt >= 13.0 && backAt < 14.0);
    CHECK(followAt >= backAt);
    CHECK(sourceBackAt >= backAt);
    CHECK(rig.mixxx().reconnects() == 1);
    CHECK(rig.mixxx().incompatible() == 0);
    CHECK(rig.mixxx().ignored() == 0);
    CHECK(rig.mixxx().selected() == 2);
    CHECK(near(rig.clock.bpm(), 128.0, 0.2));
    CHECK(rig.mixxx().status() == nvj::MixxxStatus::Following);
    std::printf("mixxx emulated message_loss: no message arrived between 9 s and 13 s, the last heartbeat arrived at %.2f s, Lost was shown at %.2f s (%.2f s after it), the heartbeat came back at %.2f s, Following again at %.2f s and the clock took Mixxx again at %.2f s; the rest of the run lost 5 percent of the messages at random\n",
        lastHeartbeat, lostAt, lostAt - lastHeartbeat, backAt, followAt, sourceBackAt);
    report(s, meter);
}

void testDiagnosticsNeverClaimMixxx() {
    const Session& s = session("steady");
    Rig rig(s);
    rig.runTo(4.0);
    const nvj::MixxxDiagnostics d = rig.diagnostics();
    const std::string text = nvj::mixxxDiagnosticsText(d, "test", "linux");
    CHECK(text.find("Status: Following") != std::string::npos);
    CHECK(text.find("Hint: none") != std::string::npos);
    CHECK(text.find("Decks reported 2, loaded 2, playing 1") != std::string::npos);
    CHECK(text.find("Heartbeat interval: ") != std::string::npos);
    CHECK(text.find("Status history:") != std::string::npos);
    CHECK(rig.mixxx().observations() > 0);
    CHECK(d.portMessages == rig.system.mixxxInput().received());
    CHECK(d.portOtherMessages == 0);
}

}

int main() {
    testSessionsAreEmulated();
    testFourDecks();
    testPitchRamp();
    testEmptyTrack();
    testCuePreview();
    testControllerReload();
    testLostMiddleByteGivesWrongTempoUntilRefresh();
    testSteadyAndJitter();
    testMessageLoss();
    testDiagnosticsNeverClaimMixxx();
    return testing::finish();
}
