#include "check.hpp"
#include "control/mixxx_input.hpp"
#include "control/sync_system.hpp"
#include "core/beat_clock.hpp"
#include "core/mixxx_bridge.hpp"
#include "mixxx/fake_port.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

struct Message {
    double time = 0.0;
    int status = 0;
    int data1 = 0;
    int data2 = 0;
};

struct Stimulus {
    double time = 0.0;
    std::string label;
    nlohmann::json expect;
};

struct Segment {
    double start = 0.0;
    double end = 0.0;
};

struct Recording {
    bool ok = false;
    std::string kind;
    std::string version;
    std::string transport;
    std::string audio;
    std::vector<Message> messages;
    std::vector<Stimulus> stimuli;
    std::vector<Segment> segments;
};

Recording loadRecording() {
    Recording recording;
    std::ifstream file(std::string(NYREXVJ_TEST_DATA) + "/mixxx/real_session_mixxx_2_4_0.json", std::ios::binary);
    std::ostringstream text;
    text << file.rdbuf();
    const nlohmann::json json = nlohmann::json::parse(text.str(), nullptr, false);
    if (!json.is_object() || !json.contains("messages") || !json.contains("stimuli") || !json.contains("segments")) {
        return recording;
    }
    recording.kind = json.value("kind", "");
    recording.version = json.value("mixxx", "");
    recording.transport = json.value("transport", "");
    recording.audio = json.value("audio", "");
    for (const nlohmann::json& row : json["messages"]) {
        recording.messages.push_back({row[0].get<double>() / 1000.0, row[1].get<int>(), row[2].get<int>(), row[3].get<int>()});
    }
    for (const nlohmann::json& item : json["stimuli"]) {
        recording.stimuli.push_back({item["ms"].get<double>() / 1000.0, item["label"].get<std::string>(), item["expect"]});
    }
    for (const nlohmann::json& item : json["segments"]) {
        recording.segments.push_back({item["startMs"].get<double>() / 1000.0, item["endMs"].get<double>() / 1000.0});
    }
    recording.ok = !recording.messages.empty() && recording.segments.size() == 2;
    return recording;
}

const Recording& recording() {
    static const Recording loaded = loadRecording();
    return loaded;
}

const Stimulus* stimulus(const std::string& label) {
    for (const Stimulus& item : recording().stimuli) {
        if (item.label == label) {
            return &item;
        }
    }
    return nullptr;
}

bool near(double a, double b, double tolerance) {
    return std::fabs(a - b) <= tolerance;
}

double wrapHalf(double value) {
    double r = std::fmod(value, 1.0);
    if (r >= 0.5) {
        r -= 1.0;
    } else if (r < -0.5) {
        r += 1.0;
    }
    return r;
}

struct Percentiles {
    size_t count = 0;
    double p50 = 0.0;
    double p95 = 0.0;
    double max = 0.0;
};

Percentiles percentiles(std::vector<double> values) {
    Percentiles result;
    result.count = values.size();
    if (values.empty()) {
        return result;
    }
    std::sort(values.begin(), values.end());
    result.p50 = values[values.size() / 2];
    result.p95 = values[std::min(values.size() - 1, static_cast<size_t>(std::ceil(0.95 * static_cast<double>(values.size()))) - 1)];
    result.max = values.back();
    return result;
}

struct Rig {
    nvj::SyncSystem system;
    nvj::BeatClock clock;
    std::shared_ptr<mixxxtest::Port> port = std::make_shared<mixxxtest::Port>();
    nvj::SyncConfig config;
    size_t next = 0;
    long step = 0;
    const double origin = 1000.0;
    const double dt = 0.005;
    double now = 1000.0;

    Rig() {
        system.mixxxInput().setFactory(mixxxtest::factoryFor(port));
        config.mode = nvj::SyncMode::Auto;
        config.mixxx = true;
        config.mixxxDevice = "NyrexVJ Bridge";
        config.mixxxDeck = 0;
        system.configure(config);
    }

    double time() const { return now - origin; }

    const nvj::MixxxTracker& mixxx() const { return system.mixxx(); }

    void advance() {
        ++step;
        now = origin + static_cast<double>(step) * dt;
        port->now = now;
        while (next < recording().messages.size() && origin + recording().messages[next].time <= now) {
            const Message& m = recording().messages[next++];
            port->queue.push_back({m.status, m.data1, m.data2, origin + m.time});
        }
        system.configure(config);
        system.update(dt, {}, clock, now);
        clock.advance(dt, true);
    }

    void runTo(double seconds) {
        while (time() < seconds) {
            advance();
        }
    }
};

struct PhaseLine {
    bool ok = false;
    double intercept = 0.0;
    double slope = 0.0;
    double origin = 0.0;
    size_t samples = 0;
    double residualMax = 0.0;
};

PhaseLine fitPhase(int deckStatus, double from, double to) {
    PhaseLine line;
    std::vector<std::pair<double, double>> points;
    int high = -1;
    double previous = 0.0;
    double unwrapped = 0.0;
    bool first = true;
    for (const Message& m : recording().messages) {
        if (m.status != deckStatus || m.time < from || m.time > to) {
            continue;
        }
        if (m.data1 == nvj::kMixxxCcPhaseHigh) {
            high = m.data2;
        } else if (m.data1 == nvj::kMixxxCcPhaseLow && high >= 0) {
            const double phase = static_cast<double>((high << 7) | m.data2) / 16383.0;
            if (first) {
                unwrapped = phase;
                first = false;
            } else {
                unwrapped += wrapHalf(phase - previous);
            }
            previous = phase;
            points.push_back({m.time, unwrapped});
        }
    }
    if (points.size() < 20) {
        return line;
    }
    line.origin = points.front().first;
    double sumX = 0.0;
    double sumY = 0.0;
    double sumXX = 0.0;
    double sumXY = 0.0;
    for (const auto& p : points) {
        const double x = p.first - line.origin;
        sumX += x;
        sumY += p.second;
        sumXX += x * x;
        sumXY += x * p.second;
    }
    const double n = static_cast<double>(points.size());
    line.slope = (n * sumXY - sumX * sumY) / (n * sumXX - sumX * sumX);
    line.intercept = (sumY - line.slope * sumX) / n;
    for (const auto& p : points) {
        line.residualMax = std::max(line.residualMax, std::fabs(p.second - (line.intercept + line.slope * (p.first - line.origin))));
    }
    line.samples = points.size();
    line.ok = true;
    return line;
}

double lineAt(const PhaseLine& line, double time) {
    return line.intercept + line.slope * (time - line.origin);
}

void testProvenance() {
    const Recording& r = recording();
    CHECK(r.ok);
    CHECK(r.kind == "recording of a real Mixxx");
    CHECK(r.version == "2.4.0");
    CHECK(r.transport.find("no operating system MIDI port") != std::string::npos);
    CHECK(r.audio.find("without a sound device") != std::string::npos);
    CHECK(r.messages.size() > 2500);
    CHECK(r.segments.size() == 2);
    CHECK(r.segments[1].start - r.segments[0].end > 3.0);
    for (size_t i = 1; i < r.messages.size(); ++i) {
        if (r.messages[i].time < r.messages[i - 1].time) {
            CHECK(false);
            break;
        }
    }
    std::printf("mixxx real recording: Mixxx %s, %zu messages in %.1f s, %zu stimuli, transport and audio device as in the file (%s; %s)\n", r.version.c_str(), r.messages.size(),
        r.messages.empty() ? 0.0 : r.messages.back().time, r.stimuli.size(), r.transport.c_str(), r.audio.c_str());
}

void testVocabulary() {
    std::set<std::pair<int, int>> seen;
    size_t outside = 0;
    for (const Message& m : recording().messages) {
        seen.insert({m.status, m.data1});
        const bool global = m.status == 0xB0 + nvj::kMixxxGlobalChannel && (m.data1 == nvj::kMixxxCcHeartbeat || m.data1 == nvj::kMixxxCcCrossfaderHigh || m.data1 == nvj::kMixxxCcCrossfaderLow);
        const bool deck = m.status >= 0xB0 && m.status <= 0xB3 && m.data1 >= nvj::kMixxxCcBpmHigh && m.data1 <= nvj::kMixxxCcOrientation;
        if (!global && !deck) {
            ++outside;
        }
        CHECK(m.data2 >= 0 && m.data2 <= 127);
    }
    CHECK(outside == 0);
    CHECK(seen.count({0xBF, nvj::kMixxxCcHeartbeat}) == 1);
    CHECK(seen.count({0xB0, nvj::kMixxxCcPhaseLow}) == 1);
    CHECK(seen.count({0xB1, nvj::kMixxxCcPhaseLow}) == 1);
    CHECK(seen.count({0xB2, nvj::kMixxxCcFlags}) == 1);
    CHECK(seen.count({0xB3, nvj::kMixxxCcFlags}) == 1);
    CHECK(seen.count({0xB2, nvj::kMixxxCcPhaseLow}) == 0);
    CHECK(seen.count({0xB3, nvj::kMixxxCcPhaseLow}) == 0);
    for (const Message& m : recording().messages) {
        if (m.status == 0xB2 || m.status == 0xB3) {
            if (m.data1 == nvj::kMixxxCcFlags) {
                CHECK((m.data2 & (nvj::kMixxxFlagLoaded | nvj::kMixxxFlagPlaying)) == 0);
            }
        }
    }
    std::printf("mixxx real recording: %zu distinct (status, controller) pairs, %zu outside the documented protocol\n", seen.size(), outside);
}

void testTempoAndTransport() {
    const Recording& r = recording();
    const Stimulus* play = stimulus("play deck 1");
    CHECK(play != nullptr);
    if (play == nullptr) {
        return;
    }
    Rig rig;
    rig.runTo(play->time + 0.002);
    CHECK(rig.mixxx().status() == nvj::MixxxStatus::Idle);
    CHECK(rig.mixxx().decksLoaded() == 2);
    CHECK(near(rig.mixxx().deck(0).bpm, 120.0, 0.0015));
    CHECK(near(rig.mixxx().deck(1).bpm, 128.0, 0.0015));
    CHECK(!rig.mixxx().deck(0).playing);

    rig.runTo(play->time + 1.0);
    CHECK(rig.mixxx().status() == nvj::MixxxStatus::Following);
    CHECK(rig.mixxx().selected() == 1);
    CHECK(rig.clock.active() == nvj::SyncSource::Mixxx);
    CHECK(near(rig.clock.bpm(), 120.0, 0.3));

    int points = 0;
    for (const Stimulus& item : r.stimuli) {
        if (!item.expect.contains("bpm") || item.expect.value("deck", 0) != 1) {
            continue;
        }
        const double wanted = item.expect["bpm"].get<double>();
        rig.runTo(item.time + 1.1);
        CHECK(near(rig.mixxx().deck(0).bpm, wanted, 0.0015));
        CHECK(near(rig.clock.bpm(), wanted, 0.2));
        CHECK(rig.clock.active() == nvj::SyncSource::Mixxx);
        ++points;
    }
    CHECK(points == 5);

    const Stimulus* jump = stimulus("tempo jump from rate -0.5 to +1.0 on deck 1");
    CHECK(jump != nullptr);
    if (jump != nullptr) {
        Rig fresh;
        fresh.runTo(jump->time - 0.1);
        const double before = fresh.clock.bpm();
        double reached = -1.0;
        while (fresh.time() < jump->time + 1.5) {
            fresh.advance();
            if (reached < 0.0 && near(fresh.clock.bpm(), 110.4, 0.2)) {
                reached = fresh.time() - jump->time;
            }
        }
        CHECK(near(before, 124.8, 0.3));
        CHECK(reached > 0.0 && reached < 1.0);
        CHECK(fresh.clock.active() == nvj::SyncSource::Mixxx);
        std::printf("mixxx real recording: tempo jump of %.1f BPM (124.8 to 110.4), the beat clock was within 0.2 BPM after %.2f s\n", before - 110.4, reached);
    }

    const Stimulus* stop = stimulus("stop deck 1");
    CHECK(stop != nullptr);
    if (stop != nullptr) {
        rig.runTo(stop->time + 1.0);
        CHECK(!rig.mixxx().deck(0).playing);
        CHECK(rig.mixxx().deck(1).playing);
        CHECK(rig.mixxx().deck(1).leader);
        CHECK(rig.mixxx().selected() == 2);
        CHECK(rig.mixxx().decksPlaying() == 1);
        CHECK(near(rig.mixxx().deck(1).bpm, 130.56, 0.0015));
    }
    CHECK(rig.mixxx().ignored() == 0);
    CHECK(rig.mixxx().incompatible() == 0);
    std::printf("mixxx real recording: decks reported %d, loaded %d, playing %d\n", rig.mixxx().decksReported(), rig.mixxx().decksLoaded(), rig.mixxx().decksPlaying());
    CHECK(rig.mixxx().decksReported() >= 2);
    CHECK(rig.mixxx().decksLoaded() == 2);
}

void testCrossfaderAndVolume() {
    const Stimulus* cross = stimulus("crossfader 8 of 8");
    const Stimulus* volume = stimulus("volume of deck 1 to 0");
    CHECK(cross != nullptr && volume != nullptr);
    if (cross == nullptr || volume == nullptr) {
        return;
    }
    Rig rig;
    rig.runTo(cross->time + 0.8);
    CHECK(rig.mixxx().crossfaderKnown());
    CHECK(near(rig.mixxx().crossfader(), 1.0, 1.0e-3));
    rig.runTo(volume->time + 1.0);
    CHECK(rig.mixxx().deck(0).volume == 0);
    const nvj::MixxxSignals signals = rig.mixxx().signals();
    CHECK(signals.valid);
    CHECK(near(signals.crossfader, 1.0f, 1.0e-3));
}

void testPhaseTracking() {
    const Stimulus* play = stimulus("play deck 1");
    const Stimulus* rate = stimulus("rate -1.0 on deck 1");
    CHECK(play != nullptr && rate != nullptr);
    if (play == nullptr || rate == nullptr) {
        return;
    }
    const double from = play->time + 1.0;
    const double to = rate->time - 0.1;
    const PhaseLine line = fitPhase(0xB0, from, to);
    CHECK(line.ok);
    if (!line.ok) {
        return;
    }
    const double lineBpm = line.slope * 60.0;
    CHECK(near(lineBpm, 120.0, 0.1));
    Rig rig;
    rig.runTo(from);
    std::vector<double> errors;
    while (rig.time() < to) {
        rig.advance();
        if (rig.clock.active() == nvj::SyncSource::Mixxx && rig.mixxx().status() == nvj::MixxxStatus::Following) {
            errors.push_back(std::fabs(wrapHalf(rig.clock.beat() - lineAt(line, rig.time()))));
        }
    }
    const Percentiles p = percentiles(errors);
    CHECK(p.count > 400);
    CHECK(rig.clock.locked());
    CHECK(p.p95 < 0.1);
    CHECK(p.max < 0.15);
    std::printf("mixxx real recording: phase of the recorded deck, %zu samples over %.1f s, straight line fitted through %zu reports gives %.3f BPM against the reported 120.000 and at most %.3f beats of residual\n",
        p.count, to - from, line.samples, lineBpm, line.residualMax);
    std::printf("  beat clock against the fitted line of the recorded phase, in beats: p50 %.4f p95 %.4f max %.4f (a real Mixxx without a sound device, not a measurement of a sound card)\n", p.p50, p.p95, p.max);
}

void testPhaseStaircase() {
    const Stimulus* play = stimulus("play deck 1");
    const Stimulus* rate = stimulus("rate -1.0 on deck 1");
    if (play == nullptr || rate == nullptr) {
        CHECK(false);
        return;
    }
    std::vector<double> increments;
    int high = -1;
    double previousPhase = 0.0;
    double previousTime = 0.0;
    bool have = false;
    for (const Message& m : recording().messages) {
        if (m.status != 0xB0 || m.time < play->time + 1.0 || m.time > rate->time - 0.1) {
            continue;
        }
        if (m.data1 == nvj::kMixxxCcPhaseHigh) {
            high = m.data2;
        } else if (m.data1 == nvj::kMixxxCcPhaseLow && high >= 0) {
            const double phase = static_cast<double>((high << 7) | m.data2) / 16383.0;
            if (have) {
                increments.push_back(wrapHalf(phase - previousPhase) - (m.time - previousTime) * 2.0);
            }
            previousPhase = phase;
            previousTime = m.time;
            have = true;
        }
    }
    std::vector<double> magnitude;
    for (double value : increments) {
        magnitude.push_back(std::fabs(value));
    }
    const Percentiles p = percentiles(magnitude);
    CHECK(p.count > 80);
    CHECK(p.p50 > 0.005);
    CHECK(p.p95 < 0.05);
    std::printf("mixxx real recording: two consecutive phase reports of a deck at 120 BPM differ from the ideal advance by p50 %.4f p95 %.4f max %.4f beats (the position moves in steps of the audio cycle of Mixxx)\n", p.p50, p.p95,
        p.max);
}

void testReportRates() {
    const Recording& r = recording();
    std::vector<double> heartbeat;
    std::vector<double> phase;
    double lastHeartbeat = -1.0;
    double lastPhase = -1.0;
    for (const Message& m : r.messages) {
        if (m.status == 0xBF && m.data1 == nvj::kMixxxCcHeartbeat) {
            if (lastHeartbeat >= 0.0 && m.time - lastHeartbeat < 3.0) {
                heartbeat.push_back((m.time - lastHeartbeat) * 1000.0);
            }
            lastHeartbeat = m.time;
        }
        if (m.status == 0xB0 && m.data1 == nvj::kMixxxCcPhaseLow) {
            if (lastPhase >= 0.0 && m.time - lastPhase < 0.2) {
                phase.push_back((m.time - lastPhase) * 1000.0);
            }
            lastPhase = m.time;
        }
    }
    const Percentiles h = percentiles(heartbeat);
    const Percentiles p = percentiles(phase);
    CHECK(h.count > 20);
    CHECK(p.count > 500);
    CHECK(near(h.p50, 1000.0, 20.0));
    CHECK(near(p.p50, 32.0, 3.0));
    CHECK(h.max < 1200.0);
    CHECK(p.max < 80.0);
    std::printf("mixxx real recording: heartbeat every %.1f ms (p95 %.1f, max %.1f, %zu intervals), phase of deck 1 every %.1f ms (p95 %.1f, max %.1f, %zu intervals)\n", h.p50, h.p95, h.max, h.count, p.p50, p.p95, p.max,
        p.count);
}

void testLossAndReturn() {
    const Recording& r = recording();
    const double closed = r.segments[0].end;
    const double restarted = r.segments[1].start;
    const Stimulus* playAgain = stimulus("play deck 1 after the restart");
    CHECK(playAgain != nullptr);
    if (playAgain == nullptr) {
        return;
    }
    Rig rig;
    rig.runTo(closed - 0.2);
    CHECK(rig.mixxx().status() == nvj::MixxxStatus::Following || rig.mixxx().status() == nvj::MixxxStatus::Idle);
    const double tempoBefore = rig.clock.bpm();
    double lostAt = -1.0;
    double fellBackAt = -1.0;
    while (rig.time() < restarted - 0.05) {
        rig.advance();
        if (lostAt < 0.0 && rig.mixxx().status() == nvj::MixxxStatus::Lost) {
            lostAt = rig.time() - closed;
        }
        if (fellBackAt < 0.0 && rig.clock.active() != nvj::SyncSource::Mixxx) {
            fellBackAt = rig.time() - closed;
        }
    }
    CHECK(lostAt > 0.0 && lostAt < 4.0);
    CHECK(fellBackAt > 0.0 && fellBackAt < 3.5);
    CHECK(rig.mixxx().status() == nvj::MixxxStatus::Lost);
    CHECK(rig.clock.active() == nvj::SyncSource::Manual);
    CHECK(near(rig.clock.bpm(), tempoBefore, 0.5));
    CHECK(rig.mixxx().signals().valid == false);
    CHECK(rig.mixxx().history().size() >= 2);

    rig.runTo(restarted + 0.6);
    CHECK(rig.mixxx().connected());
    CHECK(rig.mixxx().reconnects() >= 1);
    rig.runTo(playAgain->time);
    CHECK(near(rig.mixxx().deck(0).bpm, 120.0, 0.0015));
    rig.runTo(playAgain->time + 1.5);
    CHECK(rig.mixxx().status() == nvj::MixxxStatus::Following);
    CHECK(rig.clock.active() == nvj::SyncSource::Mixxx);
    CHECK(near(rig.clock.bpm(), 120.0, 0.3));
    CHECK(rig.mixxx().ignored() == 0);
    CHECK(rig.mixxx().incompatible() == 0);
    std::printf("mixxx real recording: Mixxx closed, %.1f s later the page showed Lost and %.1f s later the clock left Mixxx (recording: %.1f s without a message), after the restart the clock followed Mixxx again %.1f s after Mixxx played\n",
        lostAt, fellBackAt, restarted - closed, 1.5);
}

void testDiagnosticsOnRealData() {
    Rig rig;
    rig.runTo(recording().segments[0].end - 0.5);
    const nvj::MixxxDiagnostics d = rig.system.mixxxInput().diagnose(rig.system.mixxx(), rig.now);
    CHECK(d.heartbeatInterval.count > 10);
    CHECK(near(d.heartbeatInterval.mean * 1000.0, 1000.0, 20.0) || near(d.heartbeatInterval.mean, 1000.0, 20.0));
    CHECK(d.phaseInterval.count > 50);
    CHECK(d.ignored == 0);
    CHECK(d.incompatible == 0);
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::None);
    std::printf("mixxx real recording: diagnostics after the first run: heartbeat interval mean %.4f p95 %.4f max %.4f (%llu), phase interval mean %.4f p95 %.4f max %.4f (%llu), hint %d\n", d.heartbeatInterval.mean,
        d.heartbeatInterval.p95, d.heartbeatInterval.max, d.heartbeatInterval.count, d.phaseInterval.mean, d.phaseInterval.p95, d.phaseInterval.max, d.phaseInterval.count, static_cast<int>(nvj::mixxxSetupHint(d)));
}

}

int main() {
    testProvenance();
    testVocabulary();
    testTempoAndTransport();
    testCrossfaderAndVolume();
    testReportRates();
    testPhaseStaircase();
    testPhaseTracking();
    testLossAndReturn();
    testDiagnosticsOnRealData();
    return testing::finish();
}
