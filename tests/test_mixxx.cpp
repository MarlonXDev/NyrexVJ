#include "check.hpp"
#include "control/mixxx_input.hpp"
#include "control/sync_system.hpp"
#include "core/beat_clock.hpp"
#include "core/mixxx_bridge.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <memory>
#include <sstream>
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

std::string readFile(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    std::ostringstream text;
    text << file.rdbuf();
    return text.str();
}

struct Event {
    double time = 0.0;
    int status = 0;
    int data1 = 0;
    int data2 = 0;
};

std::vector<Event> loadSession() {
    std::vector<Event> events;
    const nlohmann::json json = nlohmann::json::parse(readFile(std::string(NYREXVJ_TEST_DATA) + "/mixxx/bridge_session.json"), nullptr, false);
    if (!json.is_object() || !json.contains("messages")) {
        return events;
    }
    for (const nlohmann::json& m : json["messages"]) {
        events.push_back({m.value("ms", 0) / 1000.0, m.value("status", 0), m.value("data1", 0), m.value("data2", 0)});
    }
    return events;
}

nvj::SyncObservation presence(nvj::SyncSource source, double bpm) {
    nvj::SyncObservation o;
    o.source = source;
    o.hasTempo = true;
    o.bpm = bpm;
    return o;
}

struct Port {
    std::vector<nvj::MidiMessage> queue;
    std::vector<std::string> devices{"Loop A", "NyrexVJ Bridge"};
    double now = 0.0;
    bool open = true;
    bool failStart = false;
    int starts = 0;
    int stops = 0;
    std::string lastDevice;
};

class FakeMidi : public nvj::MidiInput {
public:
    explicit FakeMidi(std::shared_ptr<Port> port) : port_(std::move(port)) {}

    std::vector<std::string> listDevices() override { return port_->devices; }

    bool start(const std::string& name, std::string& error) override {
        ++port_->starts;
        port_->lastDevice = name;
        if (port_->failStart) {
            error = "The MIDI port could not be opened: " + name;
            return false;
        }
        running_ = true;
        port_->open = true;
        return true;
    }

    void stop() override {
        if (running_) {
            ++port_->stops;
        }
        running_ = false;
    }

    bool running() const override { return running_ && port_->open; }

    void drain(std::vector<nvj::MidiMessage>& messages) override {
        std::vector<nvj::MidiMessage> keep;
        for (const nvj::MidiMessage& m : port_->queue) {
            if (m.time <= port_->now) {
                messages.push_back(m);
            } else {
                keep.push_back(m);
            }
        }
        port_->queue = keep;
    }

private:
    std::shared_ptr<Port> port_;
    bool running_ = false;
};

nvj::MixxxInput::Factory factoryFor(const std::shared_ptr<Port>& port) {
    return [port]() { return std::unique_ptr<nvj::MidiInput>(new FakeMidi(port)); };
}

void heartbeat(nvj::MixxxTracker& t, double now, int value = nvj::kMixxxHeartbeatValue) {
    t.onControlChange(nvj::kMixxxGlobalChannel, nvj::kMixxxCcHeartbeat, value, now);
}

void sendBpm(nvj::MixxxTracker& t, int channel, double bpm, double now) {
    const int raw = static_cast<int>(std::lround(bpm * 1000.0));
    t.onControlChange(channel, nvj::kMixxxCcBpmHigh, (raw >> 14) & 0x7F, now);
    t.onControlChange(channel, nvj::kMixxxCcBpmMiddle, (raw >> 7) & 0x7F, now);
    t.onControlChange(channel, nvj::kMixxxCcBpmLow, raw & 0x7F, now);
}

void sendPhase(nvj::MixxxTracker& t, int channel, double phase, double now) {
    const int raw = std::clamp(static_cast<int>(phase * 16384.0), 0, 16383);
    t.onControlChange(channel, nvj::kMixxxCcPhaseHigh, (raw >> 7) & 0x7F, now);
    t.onControlChange(channel, nvj::kMixxxCcPhaseLow, raw & 0x7F, now);
}

void sendFlags(nvj::MixxxTracker& t, int channel, int flags, double now) {
    t.onControlChange(channel, nvj::kMixxxCcFlags, flags, now);
}

void sendVolume(nvj::MixxxTracker& t, int channel, int value, double now) {
    t.onControlChange(channel, nvj::kMixxxCcVolume, value, now);
}

void sendOrientation(nvj::MixxxTracker& t, int channel, int value, double now) {
    t.onControlChange(channel, nvj::kMixxxCcOrientation, value, now);
}

void sendCrossfader(nvj::MixxxTracker& t, double x, double now) {
    const int raw = std::clamp(static_cast<int>(std::lround(x * 16383.0)), 0, 16383);
    t.onControlChange(nvj::kMixxxGlobalChannel, nvj::kMixxxCcCrossfaderHigh, (raw >> 7) & 0x7F, now);
    t.onControlChange(nvj::kMixxxGlobalChannel, nvj::kMixxxCcCrossfaderLow, raw & 0x7F, now);
}

constexpr int kPlayLoaded = nvj::kMixxxFlagPlaying | nvj::kMixxxFlagLoaded;

nvj::MixxxTracker makeTracker(double now = 0.0) {
    nvj::MixxxTracker t;
    t.setEnabled(true);
    heartbeat(t, now);
    t.update(now);
    return t;
}

void startDeck(nvj::MixxxTracker& t, int channel, double bpm, double now, int flags = kPlayLoaded) {
    sendBpm(t, channel, bpm, now);
    sendFlags(t, channel, flags, now);
    sendPhase(t, channel, 0.2, now);
}

void testNames() {
    CHECK(nvj::kSyncSourceCount == 8);
    CHECK(nvj::syncModeFromName("mixxx") == nvj::SyncMode::Mixxx);
    CHECK(std::string(nvj::syncModeName(nvj::SyncMode::Mixxx)) == "mixxx");
    CHECK(nvj::modeSource(nvj::SyncMode::Mixxx) == nvj::SyncSource::Mixxx);
    CHECK(std::string(nvj::syncSourceName(nvj::SyncSource::Mixxx)) == "Mixxx");
    for (int i = 0; i <= static_cast<int>(nvj::SyncMode::Mixxx); ++i) {
        const nvj::SyncMode mode = static_cast<nvj::SyncMode>(i);
        CHECK(nvj::syncModeFromName(nvj::syncModeName(mode)) == mode);
    }
    CHECK(nvj::syncModeFromName("link") == nvj::SyncMode::Link);
    CHECK(std::string(nvj::mixxxStatusName(nvj::MixxxStatus::Following)) == "Following");
    CHECK(std::string(nvj::mixxxStatusName(nvj::MixxxStatus::Incompatible)) == "Incompatible");
}

void testScriptAgreesWithCode() {
    const std::string script = readFile(std::string(NYREXVJ_SOURCE_DIR) + "/integrations/mixxx/NyrexVJ-Bridge-scripts.js");
    const std::string mapping = readFile(std::string(NYREXVJ_SOURCE_DIR) + "/integrations/mixxx/NyrexVJ-Bridge.midi.xml");
    CHECK(!script.empty());
    CHECK(!mapping.empty());
    auto has = [&](const std::string& text) { return script.find(text) != std::string::npos; };
    CHECK(has("NyrexBridge.protocol = " + std::to_string(nvj::kMixxxProtocol) + ";"));
    CHECK(has("NyrexBridge.maxDecks = " + std::to_string(nvj::kMixxxDecks) + ";"));
    CHECK(has("NyrexBridge.globalChannel = " + std::to_string(nvj::kMixxxGlobalChannel) + ";"));
    CHECK(has("crossfaderHigh: " + std::to_string(nvj::kMixxxCcCrossfaderHigh) + ","));
    CHECK(has("heartbeat: " + std::to_string(nvj::kMixxxCcHeartbeat) + ","));
    CHECK(has("bpmHigh: " + std::to_string(nvj::kMixxxCcBpmHigh) + ","));
    CHECK(has("bpmMiddle: " + std::to_string(nvj::kMixxxCcBpmMiddle) + ","));
    CHECK(has("bpmLow: " + std::to_string(nvj::kMixxxCcBpmLow) + ","));
    CHECK(has("phaseHigh: " + std::to_string(nvj::kMixxxCcPhaseHigh) + ","));
    CHECK(has("phaseLow: " + std::to_string(nvj::kMixxxCcPhaseLow) + ","));
    CHECK(has("flags: " + std::to_string(nvj::kMixxxCcFlags) + ","));
    CHECK(has("volume: " + std::to_string(nvj::kMixxxCcVolume) + ","));
    CHECK(has("orientation: " + std::to_string(nvj::kMixxxCcOrientation) + ","));
    CHECK(has("crossfaderLow: " + std::to_string(nvj::kMixxxCcCrossfaderLow)));
    CHECK(has("flags |= " + std::to_string(nvj::kMixxxFlagPlaying) + ";"));
    CHECK(has("flags |= " + std::to_string(nvj::kMixxxFlagLoaded) + ";"));
    CHECK(has("flags |= " + std::to_string(nvj::kMixxxFlagLeader) + ";"));
    CHECK(has("flags |= " + std::to_string(nvj::kMixxxFlagCue) + ";"));
    CHECK(has("64 + NyrexBridge.protocol"));
    CHECK(mapping.find("filename=\"NyrexVJ-Bridge-scripts.js\"") != std::string::npos);
    CHECK(mapping.find("functionprefix=\"NyrexBridge\"") != std::string::npos);
    CHECK(script.find("midi.sendShortMsg(0xB0") != std::string::npos);
    CHECK(script.find("setValue") == std::string::npos);
    CHECK(script.find("midi.sendSysexMsg") == std::string::npos);
}

void testDisabled() {
    nvj::MixxxTracker t;
    heartbeat(t, 1.0);
    sendBpm(t, 0, 124.0, 1.0);
    t.update(1.0);
    CHECK(t.status() == nvj::MixxxStatus::Off);
    CHECK(t.messages() == 0);
    CHECK(!t.signals().valid);
    CHECK(!t.connected());
    t.setEnabled(true);
    CHECK(t.status() == nvj::MixxxStatus::Waiting);
    heartbeat(t, 2.0);
    t.update(2.0);
    CHECK(t.status() == nvj::MixxxStatus::Idle);
    t.setEnabled(false);
    CHECK(t.status() == nvj::MixxxStatus::Off);
    CHECK(t.messages() == 0);
    CHECK(t.secondsSinceHeartbeat(3.0) < 0.0);
}

void testHeartbeatGate() {
    nvj::MixxxTracker t;
    t.setEnabled(true);
    sendBpm(t, 0, 124.0, 1.0);
    sendFlags(t, 0, kPlayLoaded, 1.0);
    sendCrossfader(t, 0.5, 1.0);
    t.update(1.0);
    CHECK(t.status() == nvj::MixxxStatus::Waiting);
    CHECK(!t.deck(0).seen);
    CHECK(!t.crossfaderKnown());
    CHECK(t.messages() == 0);
    CHECK(t.ignored() == 6);
    heartbeat(t, 1.1);
    sendBpm(t, 0, 124.0, 1.1);
    t.update(1.1);
    CHECK(t.status() == nvj::MixxxStatus::Idle);
    CHECK(t.deck(0).seen);
    CHECK(near(t.deck(0).bpm, 124.0, 1.0e-9));
    CHECK(near(t.secondsSinceHeartbeat(1.6), 0.5, 1.0e-9));
}

void testWrongVersion() {
    nvj::MixxxTracker t;
    t.setEnabled(true);
    heartbeat(t, 1.0, 66);
    sendBpm(t, 0, 124.0, 1.0);
    t.update(1.0);
    CHECK(t.status() == nvj::MixxxStatus::Incompatible);
    CHECK(t.incompatible() == 1);
    CHECK(!t.deck(0).seen);
    CHECK(!t.connected());
    t.update(5.0);
    CHECK(t.status() == nvj::MixxxStatus::Waiting);
    heartbeat(t, 5.1);
    t.update(5.1);
    CHECK(t.status() == nvj::MixxxStatus::Idle);
}

void testDecode() {
    nvj::MixxxTracker t = makeTracker();
    sendBpm(t, 0, 124.0, 0.1);
    CHECK(near(t.deck(0).bpm, 124.0, 1.0e-9));
    sendBpm(t, 0, 87.653, 0.2);
    CHECK(near(t.deck(0).bpm, 87.653, 1.0e-9));
    sendBpm(t, 3, 174.5, 0.2);
    CHECK(near(t.deck(3).bpm, 174.5, 1.0e-9));
    sendPhase(t, 1, 0.25, 0.3);
    CHECK(near(t.deck(1).phase, 0.25, 1.0e-9));
    sendPhase(t, 1, 0.999, 0.4);
    CHECK(near(t.deck(1).phase, std::floor(0.999 * 16384.0) / 16384.0, 1.0e-9));
    sendCrossfader(t, 0.0, 0.5);
    CHECK(t.crossfaderKnown());
    CHECK(near(t.crossfader(), 0.0, 1.0e-9));
    sendCrossfader(t, 1.0, 0.5);
    CHECK(near(t.crossfader(), 1.0, 1.0e-9));
    sendCrossfader(t, 0.5, 0.5);
    CHECK(near(t.crossfader(), 0.5, 1.0e-4));
    sendFlags(t, 2, kPlayLoaded | nvj::kMixxxFlagLeader | nvj::kMixxxFlagCue, 0.6);
    CHECK(t.deck(2).playing && t.deck(2).loaded && t.deck(2).leader && t.deck(2).cue);
    sendFlags(t, 2, nvj::kMixxxFlagLoaded, 0.7);
    CHECK(!t.deck(2).playing && t.deck(2).loaded && !t.deck(2).leader && !t.deck(2).cue);
    sendOrientation(t, 0, 0, 0.8);
    CHECK(t.deck(0).orientation == nvj::MixxxOrientation::Left);
    sendOrientation(t, 0, 64, 0.8);
    CHECK(t.deck(0).orientation == nvj::MixxxOrientation::Center);
    sendOrientation(t, 0, 127, 0.8);
    CHECK(t.deck(0).orientation == nvj::MixxxOrientation::Right);
    sendVolume(t, 0, 90, 0.9);
    CHECK(t.deck(0).volume == 90);
    t.onControlChange(0, 99, 1, 1.0);
    t.onControlChange(7, nvj::kMixxxCcBpmLow, 1, 1.0);
    t.onControlChange(nvj::kMixxxGlobalChannel, 77, 1, 1.0);
    CHECK(t.ignored() == 3);
    CHECK(t.deck(-1).bpm == 0.0);
    CHECK(t.deck(9).bpm == 0.0);
}

void testObservation() {
    nvj::MixxxTracker t = makeTracker(10.0);
    nvj::SyncObservation o;
    CHECK(!t.takeObservation(o, 10.0));
    startDeck(t, 0, 128.0, 10.1);
    t.update(10.1);
    CHECK(t.status() == nvj::MixxxStatus::Following);
    CHECK(t.selected() == 1);
    CHECK(t.takeObservation(o, 10.1));
    CHECK(o.source == nvj::SyncSource::Mixxx);
    CHECK(o.hasTempo && o.hasPhase);
    CHECK(near(o.bpm, 128.0, 1.0e-9));
    CHECK(o.modulus == 1);
    CHECK(near(o.beat, 0.2, 1.0e-3));
    CHECK(near(o.age, 0.0, 1.0e-9));
    CHECK(o.jump);
    CHECK(!t.takeObservation(o, 10.1));

    double phase = 0.2;
    for (int i = 1; i <= 20; ++i) {
        const double now = 10.1 + i * 0.033;
        phase = std::fmod(0.2 + i * 0.033 * 128.0 / 60.0, 1.0);
        sendPhase(t, 0, phase, now);
        t.update(now);
        CHECK(t.takeObservation(o, now));
        CHECK(!o.jump);
    }
    CHECK(t.observations() == 21);
    CHECK(t.jumps() == 0);

    const double now = 10.1 + 21 * 0.033;
    sendPhase(t, 0, std::fmod(phase + 0.45, 1.0), now);
    t.update(now);
    CHECK(t.takeObservation(o, now));
    CHECK(o.jump);
    CHECK(t.jumps() == 1);

    sendPhase(t, 0, 0.5, now + 0.7);
    t.update(now + 0.7);
    CHECK(t.takeObservation(o, now + 0.7));
    CHECK(o.jump);
}

void testStaleAndPause() {
    nvj::MixxxTracker t = makeTracker(0.0);
    startDeck(t, 0, 124.0, 0.1);
    t.update(0.1);
    nvj::SyncObservation o;
    CHECK(!t.takeObservation(o, 0.7));
    sendPhase(t, 0, 0.3, 0.8);
    CHECK(t.takeObservation(o, 0.8));
    sendPhase(t, 0, 0.4, 0.9);
    sendFlags(t, 0, nvj::kMixxxFlagLoaded, 0.91);
    t.update(0.91);
    CHECK(t.status() == nvj::MixxxStatus::Idle);
    CHECK(!t.takeObservation(o, 0.92));
    CHECK(t.signals().valid);
    CHECK(t.signals().playing == 0.0f);
    sendFlags(t, 0, kPlayLoaded, 1.0);
    sendPhase(t, 0, 0.6, 1.0);
    t.update(1.0);
    CHECK(t.takeObservation(o, 1.0));
    CHECK(o.jump);
}

void testTempoRange() {
    nvj::MixxxTracker t = makeTracker(0.0);
    startDeck(t, 0, 0.0, 0.1);
    t.update(0.1);
    CHECK(t.status() == nvj::MixxxStatus::Idle);
    sendBpm(t, 0, 20.0, 0.2);
    t.update(0.2);
    CHECK(t.status() == nvj::MixxxStatus::Idle);
    sendBpm(t, 0, 400.0, 0.3);
    t.update(0.3);
    CHECK(t.status() == nvj::MixxxStatus::Idle);
    sendBpm(t, 0, 128.0, 0.4);
    t.update(0.4);
    CHECK(t.status() == nvj::MixxxStatus::Following);
    nvj::MixxxTracker unloaded = makeTracker(0.0);
    startDeck(unloaded, 0, 128.0, 0.1, nvj::kMixxxFlagPlaying);
    unloaded.update(0.1);
    CHECK(unloaded.status() == nvj::MixxxStatus::Idle);
}

void testAutoSelection() {
    nvj::MixxxTracker t = makeTracker(0.0);
    sendOrientation(t, 0, 0, 0.0);
    sendOrientation(t, 1, 127, 0.0);
    sendCrossfader(t, 0.0, 0.0);
    startDeck(t, 0, 124.0, 0.1);
    startDeck(t, 1, 128.0, 0.1);
    t.update(0.1);
    CHECK(t.selected() == 1);
    CHECK(t.status() == nvj::MixxxStatus::Following);
    const unsigned long long before = t.switches();
    sendCrossfader(t, 0.55, 0.2);
    t.update(0.2);
    CHECK(t.selected() == 1);
    sendCrossfader(t, 0.62, 0.3);
    t.update(0.3);
    CHECK(t.selected() == 1);
    sendCrossfader(t, 0.7, 0.4);
    t.update(0.4);
    CHECK(t.selected() == 2);
    CHECK(t.switches() == before + 1);
    sendCrossfader(t, 0.45, 0.5);
    t.update(0.5);
    CHECK(t.selected() == 2);
    sendCrossfader(t, 0.1, 0.6);
    t.update(0.6);
    CHECK(t.selected() == 1);

    nvj::MixxxTracker even = makeTracker(0.0);
    startDeck(even, 0, 124.0, 0.1);
    startDeck(even, 1, 124.0, 0.1);
    sendVolume(even, 0, 127, 0.1);
    sendVolume(even, 1, 127, 0.1);
    even.update(0.1);
    const int first = even.selected();
    CHECK(first >= 1);
    for (int i = 0; i < 200; ++i) {
        sendVolume(even, 1 - (first - 1), 120, 0.2 + i * 0.01);
        even.update(0.2 + i * 0.01);
    }
    CHECK(even.selected() == first);
    CHECK(even.switches() == 1);
    sendVolume(even, first - 1, 40, 3.0);
    even.update(3.0);
    CHECK(even.selected() != first);

    nvj::MixxxTracker leader = makeTracker(0.0);
    startDeck(leader, 0, 124.0, 0.1);
    startDeck(leader, 2, 124.0, 0.1, kPlayLoaded | nvj::kMixxxFlagLeader);
    leader.update(0.1);
    CHECK(leader.selected() == 3);

    nvj::MixxxTracker silent = makeTracker(0.0);
    startDeck(silent, 0, 124.0, 0.1);
    sendVolume(silent, 0, 0, 0.1);
    silent.update(0.1);
    CHECK(silent.selected() == 1);
    CHECK(silent.status() == nvj::MixxxStatus::Following);
}

void testFixedDeck() {
    nvj::MixxxTracker t = makeTracker(0.0);
    t.setDeck(2);
    CHECK(t.deckSetting() == 2);
    startDeck(t, 0, 124.0, 0.1);
    sendVolume(t, 0, 127, 0.1);
    sendVolume(t, 1, 10, 0.1);
    sendFlags(t, 1, nvj::kMixxxFlagLoaded, 0.1);
    sendBpm(t, 1, 100.0, 0.1);
    t.update(0.1);
    CHECK(t.selected() == 2);
    CHECK(t.status() == nvj::MixxxStatus::Idle);
    sendFlags(t, 1, kPlayLoaded, 0.2);
    sendPhase(t, 1, 0.5, 0.2);
    t.update(0.2);
    CHECK(t.selected() == 2);
    CHECK(t.status() == nvj::MixxxStatus::Following);
    nvj::SyncObservation o;
    CHECK(t.takeObservation(o, 0.2));
    CHECK(near(o.bpm, 100.0, 1.0e-9));
    t.setDeck(9);
    CHECK(t.deckSetting() == 0);
    t.setDeck(-3);
    CHECK(t.deckSetting() == 0);
    t.setDeck(4);
    CHECK(t.deckSetting() == 4);
    t.update(0.3);
    CHECK(t.selected() == 0);
}

void testLostAndReconnect() {
    nvj::MixxxTracker t = makeTracker(0.0);
    startDeck(t, 0, 124.0, 0.1);
    t.update(0.1);
    nvj::SyncObservation o;
    CHECK(t.takeObservation(o, 0.1));
    heartbeat(t, 1.0);
    t.update(3.9);
    CHECK(t.connected());
    t.update(4.1);
    CHECK(t.status() == nvj::MixxxStatus::Lost);
    CHECK(!t.connected());
    CHECK(!t.signals().valid);
    CHECK(near(t.lostFor(6.1), 2.0, 1.0e-9));
    sendPhase(t, 0, 0.5, 4.2);
    CHECK(!t.takeObservation(o, 4.2));
    heartbeat(t, 7.0);
    t.update(7.0);
    CHECK(t.reconnects() == 1);
    CHECK(t.connected());
    CHECK(t.lostFor(7.0) == 0.0);
    sendPhase(t, 0, 0.7, 7.05);
    t.update(7.05);
    CHECK(t.takeObservation(o, 7.05));
    CHECK(o.jump);
}

void testSignals() {
    nvj::MixxxTracker t = makeTracker(0.0);
    CHECK(t.signals().valid);
    CHECK(t.signals().playing == 0.0f);
    sendCrossfader(t, 1.0, 0.1);
    CHECK(near(t.signals().crossfader, 1.0, 1.0e-6));
    startDeck(t, 0, 124.0, 0.2, kPlayLoaded | nvj::kMixxxFlagCue);
    t.update(0.2);
    CHECK(t.signals().playing == 1.0f);
    CHECK(t.signals().cue == 1.0f);
    sendFlags(t, 0, kPlayLoaded, 0.3);
    CHECK(t.signals().cue == 0.0f);
    t.update(5.0);
    CHECK(!t.signals().valid);
    CHECK(t.signals().crossfader == 0.0f);
}

void testInput() {
    auto port = std::make_shared<Port>();
    nvj::MixxxInput input;
    input.setFactory(factoryFor(port));
    nvj::MixxxTracker t;
    t.setEnabled(true);

    input.poll(t, 10.0);
    CHECK(input.attempts() == 0);
    input.configure(true, "");
    input.poll(t, 10.0);
    CHECK(input.attempts() == 0);
    CHECK(!input.running());

    input.refreshDevices();
    CHECK(input.devices().size() == 2);
    CHECK(input.devices()[1] == "NyrexVJ Bridge");

    input.configure(true, "NyrexVJ Bridge");
    port->now = 10.0;
    port->queue.push_back({0xBF, nvj::kMixxxCcHeartbeat, nvj::kMixxxHeartbeatValue, 9.99});
    port->queue.push_back({0x90, 60, 100, 9.99});
    port->queue.push_back({0xE0, 0, 64, 9.99});
    port->queue.push_back({0xB0, nvj::kMixxxCcBpmHigh, 7, 0.0});
    port->queue.push_back({0xF8, 0, 0, 9.99});
    input.poll(t, 10.0);
    CHECK(input.attempts() == 1);
    CHECK(input.opened() == 1);
    CHECK(input.running());
    CHECK(port->lastDevice == "NyrexVJ Bridge");
    CHECK(t.messages() == 2);
    CHECK(t.ignored() == 0);
    CHECK(near(t.secondsSinceHeartbeat(10.0), 0.01, 1.0e-9));
    CHECK(port->queue.empty());

    port->queue.push_back({0xB0, nvj::kMixxxCcBpmMiddle, 72, 50.0});
    port->now = 10.5;
    input.poll(t, 10.5);
    CHECK(t.messages() == 2);
    port->now = 60.0;
    input.poll(t, 60.0);
    CHECK(t.messages() == 3);

    port->open = false;
    port->now = 61.0;
    input.poll(t, 61.0);
    CHECK(input.attempts() == 2);
    CHECK(input.running());
    CHECK(input.opened() == 2);

    input.configure(true, "Loop A");
    input.poll(t, 62.0);
    CHECK(port->lastDevice == "Loop A");
    CHECK(input.running());
    input.configure(false, "Loop A");
    const int stopsBefore = port->stops;
    input.poll(t, 63.0);
    CHECK(!input.running());
    CHECK(port->stops >= stopsBefore);
}

void testInputBackoff() {
    auto port = std::make_shared<Port>();
    port->failStart = true;
    nvj::MixxxInput input;
    input.setFactory(factoryFor(port));
    nvj::MixxxTracker t;
    t.setEnabled(true);
    input.configure(true, "NyrexVJ Bridge");
    input.poll(t, 0.0);
    CHECK(input.attempts() == 1);
    CHECK(!input.running());
    CHECK(!input.error().empty());
    input.poll(t, 0.5);
    CHECK(input.attempts() == 1);
    input.poll(t, 1.0);
    CHECK(input.attempts() == 2);
    input.poll(t, 2.9);
    CHECK(input.attempts() == 2);
    input.poll(t, 3.0);
    CHECK(input.attempts() == 3);
    input.poll(t, 6.9);
    CHECK(input.attempts() == 3);
    port->failStart = false;
    input.poll(t, 7.0);
    CHECK(input.attempts() == 4);
    CHECK(input.running());
    CHECK(input.error().empty());
    CHECK(input.opened() == 1);

    nvj::MixxxInput slow;
    slow.setFactory(factoryFor(port));
    port->failStart = true;
    slow.configure(true, "NyrexVJ Bridge");
    double now = 0.0;
    for (int i = 0; i < 400; ++i) {
        slow.poll(t, now);
        now += 0.5;
    }
    CHECK(slow.attempts() <= 20);
    CHECK(slow.attempts() >= 10);
}

void testInputReopenWhenLost() {
    auto port = std::make_shared<Port>();
    nvj::MixxxInput input;
    input.setFactory(factoryFor(port));
    nvj::MixxxTracker t;
    t.setEnabled(true);
    input.configure(true, "NyrexVJ Bridge");
    port->now = 0.0;
    port->queue.push_back({0xBF, nvj::kMixxxCcHeartbeat, nvj::kMixxxHeartbeatValue, 0.0});
    input.poll(t, 0.0);
    CHECK(port->starts == 1);
    for (double now = 0.5; now < 12.0; now += 0.5) {
        port->now = now;
        t.update(now);
        input.poll(t, now);
    }
    CHECK(t.status() == nvj::MixxxStatus::Lost);
    CHECK(port->starts >= 2);
    CHECK(port->starts <= 4);
    CHECK(input.running());
}

struct Rig {
    nvj::SyncSystem system;
    nvj::BeatClock clock;
    std::shared_ptr<Port> port = std::make_shared<Port>();
    nvj::SyncConfig config;
    std::vector<Event> events;
    size_t next = 0;
    double origin = 1000.0;
    double now = 1000.0;
    const double dt = 0.005;

    explicit Rig(bool enabled = true) {
        events = loadSession();
        system.mixxxInput().setFactory(factoryFor(port));
        config.mode = nvj::SyncMode::Auto;
        config.mixxx = enabled;
        config.mixxxDevice = "NyrexVJ Bridge";
        system.configure(config);
    }

    void runTo(double seconds) {
        while (now - origin < seconds) {
            now += dt;
            port->now = now;
            while (next < events.size() && origin + events[next].time <= now) {
                const Event& e = events[next++];
                port->queue.push_back({e.status, e.data1, e.data2, origin + e.time});
            }
            system.configure(config);
            system.update(dt, {}, clock, now);
            clock.advance(dt, true);
        }
    }

    double expectedPhase(double startAt, double startBeat, double bpm) const {
        return std::fmod(startBeat + (now - origin - startAt) * bpm / 60.0, 1.0);
    }
};

void testSessionReplay() {
    Rig rig;
    CHECK(rig.events.size() > 1000);
    CHECK(nvj::kSyncSourceCount == 8);

    rig.runTo(0.5);
    CHECK(rig.system.mixxx().status() == nvj::MixxxStatus::Idle);
    CHECK(rig.system.mixxx().selected() == 0);
    CHECK(near(rig.system.mixxx().deck(0).bpm, 124.0, 1.0e-9));
    CHECK(near(rig.system.mixxx().deck(1).bpm, 128.0, 1.0e-9));
    CHECK(rig.system.mixxx().deck(0).loaded && !rig.system.mixxx().deck(0).playing);
    CHECK(rig.system.mixxx().deck(0).orientation == nvj::MixxxOrientation::Left);
    CHECK(rig.system.mixxx().deck(1).orientation == nvj::MixxxOrientation::Right);
    CHECK(rig.system.mixxx().crossfaderKnown());
    CHECK(rig.clock.active() != nvj::SyncSource::Mixxx);
    CHECK(rig.system.mixxx().signals().valid);
    CHECK(rig.system.mixxxInput().running());

    rig.runTo(2.9);
    CHECK(rig.system.mixxx().status() == nvj::MixxxStatus::Following);
    CHECK(rig.system.mixxx().selected() == 1);
    CHECK(rig.clock.active() == nvj::SyncSource::Mixxx);
    CHECK(near(rig.clock.bpm(), 124.0, 0.1));
    CHECK(circular(rig.clock.beat(), rig.expectedPhase(1.0, 0.3, 124.0), 1.0) < 0.06);
    CHECK(rig.system.mixxx().signals().playing == 1.0f);
    CHECK(near(rig.system.mixxx().signals().crossfader, 0.0, 1.0e-6));

    rig.runTo(3.2);
    CHECK(rig.system.mixxx().deck(0).cue);
    CHECK(rig.system.mixxx().signals().cue == 1.0f);
    rig.runTo(3.8);
    CHECK(!rig.system.mixxx().deck(0).cue);
    CHECK(rig.system.mixxx().signals().cue == 0.0f);

    rig.runTo(4.6);
    CHECK(rig.system.mixxx().selected() == 1);
    CHECK(rig.system.mixxx().deck(1).leader);
    CHECK(near(rig.system.mixxx().crossfader(), 0.3, 0.02));

    rig.runTo(6.9);
    CHECK(rig.system.mixxx().selected() == 2);
    CHECK(rig.clock.active() == nvj::SyncSource::Mixxx);
    CHECK(near(rig.clock.bpm(), 128.0, 0.2));
    CHECK(circular(rig.clock.beat(), rig.expectedPhase(4.0, 0.6, 128.0), 1.0) < 0.06);
    CHECK(near(rig.system.mixxx().crossfader(), 1.0, 1.0e-3));
    CHECK(rig.system.mixxx().switches() == 2);

    rig.runTo(7.5);
    CHECK(!rig.system.mixxx().deck(0).playing);
    CHECK(rig.system.mixxx().selected() == 2);

    rig.runTo(8.9);
    CHECK(near(rig.system.mixxx().deck(1).bpm, 130.0, 1.0e-9));
    CHECK(near(rig.clock.bpm(), 130.0, 0.2));

    rig.runTo(9.8);
    CHECK(rig.system.mixxx().status() == nvj::MixxxStatus::Idle);
    CHECK(rig.system.mixxx().selected() == 0);
    CHECK(rig.system.mixxx().signals().valid);
    CHECK(rig.system.mixxx().signals().playing == 0.0f);

    rig.runTo(12.5);
    CHECK(rig.system.mixxx().status() == nvj::MixxxStatus::Idle);
    CHECK(rig.clock.active() != nvj::SyncSource::Mixxx);

    rig.runTo(13.6);
    CHECK(rig.system.mixxx().status() == nvj::MixxxStatus::Lost);
    CHECK(!rig.system.mixxx().signals().valid);
    CHECK(rig.clock.active() != nvj::SyncSource::Mixxx);

    rig.runTo(14.6);
    CHECK(rig.system.mixxx().connected());
    CHECK(rig.system.mixxx().reconnects() == 1);
    CHECK(rig.system.mixxx().signals().valid);

    const unsigned long long jumpsBefore = rig.clock.jumps();
    rig.runTo(17.0);
    CHECK(rig.system.mixxx().status() == nvj::MixxxStatus::Following);
    CHECK(rig.system.mixxx().selected() == 2);
    CHECK(rig.clock.active() == nvj::SyncSource::Mixxx);
    CHECK(near(rig.clock.bpm(), 130.0, 0.2));
    CHECK(rig.clock.jumps() >= jumpsBefore);
    CHECK(circular(rig.clock.beat(), rig.expectedPhase(15.0, 0.1, 130.0), 1.0) < 0.06);
    CHECK(rig.system.mixxx().incompatible() == 0);
    CHECK(rig.system.mixxx().ignored() == 0);
}

void testBarStartKept() {
    Rig rig;
    rig.runTo(2.9);
    const double before = rig.clock.beat();
    rig.clock.shift(1.0);
    rig.runTo(4.5);
    const double elapsed = rig.now - rig.origin - 2.9;
    const double expected = before + 1.0 + elapsed * 124.0 / 60.0;
    CHECK(rig.clock.active() == nvj::SyncSource::Mixxx);
    CHECK(circular(rig.clock.beat(), expected, 4.0) < 0.08);
    CHECK(circular(rig.clock.beat(), expected - 1.0, 4.0) > 0.5);
}

void testTimings() {
    Rig rig;
    double followAt = -1.0;
    double activeAt = -1.0;
    double lockedAt = -1.0;
    double tempoAt = -1.0;
    double lostAt = -1.0;
    double backAt = -1.0;
    double secondFollowAt = -1.0;
    double secondLockedAt = -1.0;
    double worstPhase = 0.0;
    while (rig.now - rig.origin < 17.5) {
        rig.runTo(rig.now - rig.origin + rig.dt);
        const double t = rig.now - rig.origin;
        const nvj::MixxxTracker& m = rig.system.mixxx();
        if (followAt < 0.0 && t >= 1.0 && m.status() == nvj::MixxxStatus::Following) {
            followAt = t - 1.0;
        }
        if (activeAt < 0.0 && t >= 1.0 && rig.clock.active() == nvj::SyncSource::Mixxx) {
            activeAt = t - 1.0;
        }
        if (lockedAt < 0.0 && t >= 1.0 && rig.clock.active() == nvj::SyncSource::Mixxx && rig.clock.locked()) {
            lockedAt = t - 1.0;
        }
        if (t >= 2.5 && t < 3.0 + 3.0 && rig.clock.active() == nvj::SyncSource::Mixxx && m.selected() == 1) {
            worstPhase = std::max(worstPhase, circular(rig.clock.beat(), rig.expectedPhase(1.0, 0.3, 124.0), 1.0));
        }
        if (tempoAt < 0.0 && t >= 8.0 && t < 9.0 && near(rig.clock.bpm(), 130.0, 0.05)) {
            tempoAt = t - 8.0;
        }
        if (lostAt < 0.0 && t >= 10.0 && m.status() == nvj::MixxxStatus::Lost) {
            lostAt = t - 10.0;
        }
        if (backAt < 0.0 && t >= 14.0 && m.connected()) {
            backAt = t - 14.0;
        }
        if (secondFollowAt < 0.0 && t >= 15.0 && m.status() == nvj::MixxxStatus::Following) {
            secondFollowAt = t - 15.0;
        }
        if (secondLockedAt < 0.0 && t >= 15.0 && rig.clock.active() == nvj::SyncSource::Mixxx && rig.clock.locked()) {
            secondLockedAt = t - 15.0;
        }
    }
    std::printf("mixxx follow after play: tracker %.2f s, clock source %.2f s, locked %.2f s\n", followAt, activeAt, lockedAt);
    std::printf("mixxx tempo change 128 to 130 BPM followed within 0.05 BPM after %.2f s\n", tempoAt);
    std::printf("mixxx script stopped at 10 s (last heartbeat), reported lost after %.2f s, connected again %.2f s after the script came back, following %.2f s and locked %.2f s after play\n", lostAt, backAt, secondFollowAt, secondLockedAt);
    std::printf("mixxx worst phase error while following the first deck: %.3f beats\n", worstPhase);
    CHECK(followAt >= 0.0 && followAt < 0.2);
    CHECK(activeAt >= 0.0 && activeAt < 0.5);
    CHECK(lockedAt >= 0.0 && lockedAt < 3.0);
    CHECK(tempoAt >= 0.0 && tempoAt < 1.5);
    CHECK(lostAt > 2.9 && lostAt < 3.2);
    CHECK(backAt >= 0.0 && backAt < 0.1);
    CHECK(secondFollowAt >= 0.0 && secondFollowAt < 0.2);
    CHECK(secondLockedAt >= 0.0 && secondLockedAt < 3.0);
    CHECK(worstPhase < 0.06);
}

void testSystemCost() {
    auto measure = [](bool enabled) {
        Rig rig(enabled);
        rig.runTo(2.0);
        const int steps = 40000;
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < steps; ++i) {
            rig.system.update(rig.dt, {}, rig.clock, rig.now);
        }
        return std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / steps;
    };
    const double off = measure(false);
    const double on = measure(true);
    std::printf("mixxx sync system step: %.3f us with Mixxx off, %.3f us with Mixxx on, the port open and a deck followed (no message arrives in the step)\n", off, on);
    CHECK(off < 50.0);
    CHECK(on < 50.0);
}

void testOffByDefault() {
    Rig rig(false);
    rig.runTo(6.0);
    CHECK(rig.system.mixxx().status() == nvj::MixxxStatus::Off);
    CHECK(rig.system.mixxxInput().attempts() == 0);
    CHECK(rig.port->starts == 0);
    CHECK(rig.clock.active() == nvj::SyncSource::Manual);
    CHECK(!rig.system.mixxx().signals().valid);
    CHECK(rig.system.mixxx().messages() == 0);

    nvj::SyncConfig defaults;
    CHECK(!defaults.mixxx);
    CHECK(defaults.mixxxDevice.empty());
    CHECK(defaults.mixxxDeck == 0);

    Rig noPort(true);
    noPort.config.mixxxDevice.clear();
    noPort.runTo(4.0);
    CHECK(noPort.port->starts == 0);
    CHECK(noPort.clock.active() == nvj::SyncSource::Manual);
}

void testPriority() {
    Rig rig;
    rig.runTo(3.0);
    CHECK(rig.clock.active() == nvj::SyncSource::Mixxx);
    auto hold = [&](nvj::SyncSource source, double seconds) {
        const double end = rig.now - rig.origin + seconds;
        while (rig.now - rig.origin < end) {
            rig.clock.report(presence(source, 100.0));
            rig.runTo(rig.now - rig.origin + rig.dt);
        }
    };
    hold(nvj::SyncSource::MidiClock, 0.5);
    hold(nvj::SyncSource::Audio, 0.5);
    hold(nvj::SyncSource::Link, 0.5);
    CHECK(rig.clock.active() == nvj::SyncSource::Mixxx);
    hold(nvj::SyncSource::Timecode, 0.4);
    CHECK(rig.clock.active() == nvj::SyncSource::Mixxx);
    hold(nvj::SyncSource::DjLink, 0.4);
    CHECK(rig.clock.active() == nvj::SyncSource::DjLink);
    hold(nvj::SyncSource::Network, 0.4);
    CHECK(rig.clock.active() == nvj::SyncSource::Network);
    rig.runTo(rig.now - rig.origin + 2.8);
    CHECK(rig.clock.active() == nvj::SyncSource::Mixxx);

    rig.config.mode = nvj::SyncMode::Manual;
    rig.runTo(rig.now - rig.origin + 0.5);
    CHECK(rig.clock.active() == nvj::SyncSource::Manual);
    rig.config.mode = nvj::SyncMode::Mixxx;
    rig.runTo(rig.now - rig.origin + 0.5);
    CHECK(rig.clock.active() == nvj::SyncSource::Mixxx);
}

void testCost() {
    nvj::MixxxTracker t = makeTracker(0.0);
    startDeck(t, 0, 128.0, 0.0);
    startDeck(t, 1, 126.0, 0.0);
    nvj::SyncObservation o;
    const int rounds = 20000;
    const auto start = std::chrono::steady_clock::now();
    double now = 0.0;
    unsigned long long taken = 0;
    for (int i = 0; i < rounds; ++i) {
        now += 0.033;
        heartbeat(t, now);
        sendPhase(t, 0, std::fmod(now * 128.0 / 60.0, 1.0), now);
        sendPhase(t, 1, std::fmod(now * 126.0 / 60.0, 1.0), now);
        sendCrossfader(t, 0.5, now);
        t.update(now);
        if (t.takeObservation(o, now)) {
            ++taken;
        }
    }
    const double micros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / rounds;
    std::printf("mixxx tracker cost per round with 8 messages: %.2f us\n", micros);
    CHECK(taken == static_cast<unsigned long long>(rounds));
    CHECK(micros < 50.0);
}

}

int main() {
    testNames();
    testScriptAgreesWithCode();
    testDisabled();
    testHeartbeatGate();
    testWrongVersion();
    testDecode();
    testObservation();
    testStaleAndPause();
    testTempoRange();
    testAutoSelection();
    testFixedDeck();
    testLostAndReconnect();
    testSignals();
    testInput();
    testInputBackoff();
    testInputReopenWhenLost();
    testSessionReplay();
    testBarStartKept();
    testTimings();
    testSystemCost();
    testOffByDefault();
    testPriority();
    testCost();
    return testing::finish();
}
