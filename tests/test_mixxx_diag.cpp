#include "check.hpp"
#include "control/mixxx_input.hpp"
#include "core/mixxx_bridge.hpp"
#include "mixxx/fake_port.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace {

bool near(double a, double b, double tolerance) {
    return std::fabs(a - b) <= tolerance;
}

bool has(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

struct Env {
    std::shared_ptr<mixxxtest::Port> port = std::make_shared<mixxxtest::Port>();
    nvj::MixxxInput input;
    nvj::MixxxTracker tracker;

    Env() {
        input.setFactory(mixxxtest::factoryFor(port));
        tracker.setEnabled(true);
    }

    void send(int status, int data1, int data2, double time) { port->queue.push_back({status, data1, data2, time}); }

    void control(int channel, int controller, int value, double time) { send(0xB0 | channel, controller, value, time); }

    void heartbeat(double time, int value = nvj::kMixxxHeartbeatValue) { control(nvj::kMixxxGlobalChannel, nvj::kMixxxCcHeartbeat, value, time); }

    void deck(int channel, int flags, double bpm, double time) {
        const int raw = static_cast<int>(std::lround(bpm * 1000.0));
        control(channel, nvj::kMixxxCcBpmHigh, (raw >> 14) & 0x7F, time);
        control(channel, nvj::kMixxxCcBpmMiddle, (raw >> 7) & 0x7F, time);
        control(channel, nvj::kMixxxCcBpmLow, raw & 0x7F, time);
        control(channel, nvj::kMixxxCcFlags, flags, time);
    }

    void step(double now) {
        port->now = now;
        input.poll(tracker, now);
        tracker.update(now);
    }

    nvj::MixxxDiagnostics diagnose(double now) const { return input.diagnose(tracker, now); }

    nvj::MixxxHint hint(double now) const { return nvj::mixxxSetupHint(diagnose(now)); }
};

constexpr int kPlayLoaded = nvj::kMixxxFlagPlaying | nvj::kMixxxFlagLoaded;

void testHintTable() {
    nvj::MixxxDiagnostics d;
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::Off);
    d.enabled = true;
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::ChoosePort);
    d.portChosen = true;
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::None);
    d.openAttempts = 2;
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::OpenFailed);
    d.portOpen = true;
    d.status = nvj::MixxxStatus::Waiting;
    d.sincePortOpened = 1.0;
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::None);
    d.sincePortOpened = 3.5;
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::NoMessages);
    d.portMessages = 12;
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::NoHeartbeat);
    d.status = nvj::MixxxStatus::Incompatible;
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::WrongVersion);
    d.status = nvj::MixxxStatus::Lost;
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::Lost);
    d.status = nvj::MixxxStatus::Following;
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::None);
    d.status = nvj::MixxxStatus::Idle;
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::None);
    d.deckSetting = 2;
    d.sinceConnected = 1.0;
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::None);
    d.sinceConnected = 3.0;
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::DeckNotReported);
    d.scopeReported = 2;
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::NoDeckLoaded);
    d.scopeLoaded = 1;
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::NoDeckPlaying);
    d.scopePlaying = 1;
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::NoTempo);
    d.scopeTempo = 1;
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::None);
    d.enabled = false;
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::Off);

    std::set<std::string> names;
    for (int i = 0; i <= static_cast<int>(nvj::MixxxHint::NoTempo); ++i) {
        const std::string name = nvj::mixxxHintName(static_cast<nvj::MixxxHint>(i));
        CHECK(!name.empty());
        names.insert(name);
    }
    CHECK(names.size() == static_cast<size_t>(nvj::MixxxHint::NoTempo) + 1);
}

void testNoPortAndOpenFailure() {
    Env e;
    e.tracker.setEnabled(false);
    CHECK(e.hint(0.0) == nvj::MixxxHint::Off);
    e.tracker.setEnabled(true);
    CHECK(e.hint(0.0) == nvj::MixxxHint::ChoosePort);
    e.input.configure(true, "");
    e.step(0.5);
    CHECK(e.hint(0.5) == nvj::MixxxHint::ChoosePort);
    CHECK(e.port->starts == 0);

    e.port->failStart = true;
    e.input.configure(true, "NyrexVJ Bridge");
    CHECK(e.hint(1.0) == nvj::MixxxHint::None);
    e.step(1.0);
    nvj::MixxxDiagnostics d = e.diagnose(1.0);
    CHECK(!d.portOpen);
    CHECK(d.portChosen);
    CHECK(d.openAttempts == 1);
    CHECK(has(d.openError, "could not be opened"));
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::OpenFailed);

    e.port->failStart = false;
    e.step(2.5);
    d = e.diagnose(2.5);
    CHECK(d.portOpen);
    CHECK(d.openError.empty());
    CHECK(d.portOpened == 1);
    CHECK(near(d.sincePortOpened, 0.0, 1.0e-9));
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::None);
}

void testSilentPortAndForeignMidi() {
    Env silent;
    silent.input.configure(true, "NyrexVJ Bridge");
    silent.step(10.0);
    silent.step(11.0);
    CHECK(silent.hint(11.0) == nvj::MixxxHint::None);
    silent.step(13.2);
    nvj::MixxxDiagnostics d = silent.diagnose(13.2);
    CHECK(d.portOpen);
    CHECK(d.portMessages == 0);
    CHECK(d.sinceLastMessage < 0.0);
    CHECK(near(d.sincePortOpened, 3.2, 1.0e-9));
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::NoMessages);

    Env foreign;
    foreign.input.configure(true, "NyrexVJ Bridge");
    foreign.step(10.0);
    foreign.send(0x90, 60, 100, 10.5);
    foreign.send(0xF8, 0, 0, 10.5);
    foreign.control(0, 7, 64, 10.6);
    foreign.step(10.7);
    CHECK(foreign.hint(10.7) == nvj::MixxxHint::None);
    foreign.step(13.2);
    d = foreign.diagnose(13.2);
    CHECK(d.portMessages == 3);
    CHECK(d.portOtherMessages == 2);
    CHECK(d.ignored == 1);
    CHECK(d.accepted == 0);
    CHECK(!d.heartbeatSeen);
    CHECK(near(d.sinceLastMessage, 13.2 - 10.6, 1.0e-9));
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::NoHeartbeat);
}

void testWrongVersion() {
    Env e;
    e.input.configure(true, "NyrexVJ Bridge");
    e.step(10.0);
    e.heartbeat(10.5, 66);
    e.step(10.6);
    nvj::MixxxDiagnostics d = e.diagnose(10.6);
    CHECK(d.status == nvj::MixxxStatus::Incompatible);
    CHECK(d.heartbeatValue == 66);
    CHECK(!d.heartbeatSeen);
    CHECK(d.incompatible == 1);
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::WrongVersion);
    const std::string text = nvj::mixxxDiagnosticsText(d, "9.9.9", "linux");
    CHECK(has(text, "Heartbeat: not accepted, value 66 (expected 65)"));
    CHECK(has(text, "Hint: wrong-version"));
    CHECK(has(text, "Status: Incompatible"));
}

void testDeckStatesAndLoss() {
    Env e;
    e.input.configure(true, "NyrexVJ Bridge");
    e.step(10.0);
    e.heartbeat(10.1);
    e.step(10.2);
    nvj::MixxxDiagnostics d = e.diagnose(10.2);
    CHECK(d.status == nvj::MixxxStatus::Idle);
    CHECK(d.heartbeatSeen && d.heartbeatValue == nvj::kMixxxHeartbeatValue);
    CHECK(d.decksReported == 0);
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::None);

    e.deck(0, 0, 0.0, 10.3);
    e.deck(1, 0, 0.0, 10.3);
    e.step(10.4);
    d = e.diagnose(10.4);
    CHECK(d.decksReported == 2 && d.decksLoaded == 0 && d.decksPlaying == 0);
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::NoDeckLoaded);

    e.deck(0, nvj::kMixxxFlagLoaded, 124.0, 10.5);
    e.step(10.6);
    d = e.diagnose(10.6);
    CHECK(d.decksLoaded == 1 && d.decksPlaying == 0 && d.scopeLoaded == 1);
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::NoDeckPlaying);

    e.deck(0, kPlayLoaded, 0.0, 10.7);
    e.step(10.8);
    d = e.diagnose(10.8);
    CHECK(d.decksPlaying == 1 && d.scopeTempo == 0);
    CHECK(d.status == nvj::MixxxStatus::Idle);
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::NoTempo);

    e.deck(0, kPlayLoaded, 124.0, 10.9);
    e.control(0, nvj::kMixxxCcPhaseHigh, 10, 10.9);
    e.control(0, nvj::kMixxxCcPhaseLow, 20, 10.9);
    e.step(11.0);
    d = e.diagnose(11.0);
    CHECK(d.status == nvj::MixxxStatus::Following);
    CHECK(d.selected == 1);
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::None);

    for (double t = 11.1; t < 13.5; t += 1.0) {
        e.heartbeat(t);
        e.step(t + 0.01);
    }
    e.step(17.0);
    d = e.diagnose(17.0);
    CHECK(d.status == nvj::MixxxStatus::Lost);
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::Lost);
    CHECK(d.sinceHeartbeat > 3.0);
    CHECK(d.sinceConnected < 0.0);

    e.heartbeat(18.0);
    e.step(18.1);
    d = e.diagnose(18.1);
    CHECK(d.status == nvj::MixxxStatus::Following);
    CHECK(d.reconnects == 1);
    CHECK(near(d.sinceConnected, 0.0, 1.0e-6));
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::None);
}

void testFixedDeckNotReported() {
    Env e;
    e.tracker.setDeck(3);
    e.input.configure(true, "NyrexVJ Bridge");
    e.step(10.0);
    e.heartbeat(10.1);
    e.deck(0, kPlayLoaded, 124.0, 10.1);
    e.deck(1, nvj::kMixxxFlagLoaded, 128.0, 10.1);
    e.step(10.2);
    nvj::MixxxDiagnostics d = e.diagnose(10.2);
    CHECK(d.status == nvj::MixxxStatus::Idle);
    CHECK(d.decksReported == 2 && d.scopeReported == 0);
    CHECK(nvj::mixxxSetupHint(d) == nvj::MixxxHint::None);
    e.step(11.0);
    CHECK(e.hint(11.0) == nvj::MixxxHint::None);
    e.heartbeat(11.1);
    e.step(12.0);
    e.heartbeat(12.1);
    e.step(12.8);
    CHECK(e.hint(12.8) == nvj::MixxxHint::DeckNotReported);
    e.deck(2, nvj::kMixxxFlagLoaded, 126.0, 12.9);
    e.step(13.0);
    CHECK(e.hint(13.0) == nvj::MixxxHint::NoDeckPlaying);
    e.deck(2, kPlayLoaded, 126.0, 13.1);
    e.control(2, nvj::kMixxxCcPhaseHigh, 5, 13.1);
    e.control(2, nvj::kMixxxCcPhaseLow, 5, 13.1);
    e.step(13.2);
    CHECK(e.hint(13.2) == nvj::MixxxHint::None);
    CHECK(e.diagnose(13.2).status == nvj::MixxxStatus::Following);
}

void testIntervals() {
    nvj::MixxxTracker t;
    t.setEnabled(true);
    CHECK(t.heartbeatInterval().count == 0);
    CHECK(t.phaseInterval().count == 0);
    for (int i = 0; i < 20; ++i) {
        t.onControlChange(nvj::kMixxxGlobalChannel, nvj::kMixxxCcHeartbeat, nvj::kMixxxHeartbeatValue, static_cast<double>(i));
    }
    nvj::MixxxInterval beats = t.heartbeatInterval();
    CHECK(beats.count == 19);
    CHECK(near(beats.min, 1.0, 1.0e-6) && near(beats.mean, 1.0, 1.0e-6) && near(beats.p95, 1.0, 1.0e-6) && near(beats.max, 1.0, 1.0e-6));
    t.onControlChange(nvj::kMixxxGlobalChannel, nvj::kMixxxCcHeartbeat, nvj::kMixxxHeartbeatValue, 40.0);
    CHECK(t.heartbeatInterval().count == 19);
    t.onControlChange(nvj::kMixxxGlobalChannel, nvj::kMixxxCcHeartbeat, nvj::kMixxxHeartbeatValue, 42.5);
    beats = t.heartbeatInterval();
    CHECK(beats.count == 20 && near(beats.max, 2.5, 1.0e-6));

    nvj::MixxxTracker spread;
    spread.setEnabled(true);
    double now = 0.0;
    spread.onControlChange(nvj::kMixxxGlobalChannel, nvj::kMixxxCcHeartbeat, nvj::kMixxxHeartbeatValue, now);
    for (int k = 1; k <= 100; ++k) {
        now += k * 0.001;
        spread.onControlChange(nvj::kMixxxGlobalChannel, nvj::kMixxxCcHeartbeat, nvj::kMixxxHeartbeatValue, now);
    }
    beats = spread.heartbeatInterval();
    CHECK(beats.count == 100);
    CHECK(near(beats.min, 0.001, 1.0e-6));
    CHECK(near(beats.max, 0.100, 1.0e-6));
    CHECK(near(beats.mean, 0.0505, 1.0e-6));
    CHECK(near(beats.p95, 0.095, 1.0e-6));

    nvj::MixxxTracker wrap;
    wrap.setEnabled(true);
    now = 0.0;
    wrap.onControlChange(nvj::kMixxxGlobalChannel, nvj::kMixxxCcHeartbeat, nvj::kMixxxHeartbeatValue, now);
    for (int k = 0; k < 100; ++k) {
        now += 1.0;
        wrap.onControlChange(nvj::kMixxxGlobalChannel, nvj::kMixxxCcHeartbeat, nvj::kMixxxHeartbeatValue, now);
    }
    for (int k = 0; k < nvj::kMixxxIntervalSamples; ++k) {
        now += 2.0;
        wrap.onControlChange(nvj::kMixxxGlobalChannel, nvj::kMixxxCcHeartbeat, nvj::kMixxxHeartbeatValue, now);
    }
    beats = wrap.heartbeatInterval();
    CHECK(beats.count == 100 + nvj::kMixxxIntervalSamples);
    CHECK(near(beats.min, 2.0, 1.0e-6) && near(beats.max, 2.0, 1.0e-6));

    nvj::MixxxTracker phase;
    phase.setEnabled(true);
    phase.onControlChange(nvj::kMixxxGlobalChannel, nvj::kMixxxCcHeartbeat, nvj::kMixxxHeartbeatValue, 0.0);
    auto phaseAt = [&](int channel, double time) {
        phase.onControlChange(channel, nvj::kMixxxCcPhaseHigh, 3, time);
        phase.onControlChange(channel, nvj::kMixxxCcPhaseLow, 3, time);
    };
    for (int k = 0; k < 50; ++k) {
        phaseAt(0, 1.0 + k * 0.033);
    }
    phaseAt(0, 1.0 + 49 * 0.033 + 0.9);
    phaseAt(0, 1.0 + 49 * 0.033 + 3.5);
    const nvj::MixxxInterval gaps = phase.phaseInterval();
    CHECK(gaps.count == 50);
    CHECK(near(gaps.min, 0.033, 1.0e-4));
    CHECK(near(gaps.max, 0.9, 1.0e-4));
}

void testHistory() {
    nvj::MixxxTracker t;
    t.setEnabled(true);
    CHECK(t.history().empty());
    t.update(1.0);
    t.onControlChange(nvj::kMixxxGlobalChannel, nvj::kMixxxCcHeartbeat, nvj::kMixxxHeartbeatValue, 2.0);
    t.update(2.0);
    t.update(2.5);
    t.onControlChange(0, nvj::kMixxxCcFlags, nvj::kMixxxFlagPlaying | nvj::kMixxxFlagLoaded, 3.0);
    const int raw = 124000;
    t.onControlChange(0, nvj::kMixxxCcBpmHigh, (raw >> 14) & 0x7F, 3.0);
    t.onControlChange(0, nvj::kMixxxCcBpmMiddle, (raw >> 7) & 0x7F, 3.0);
    t.onControlChange(0, nvj::kMixxxCcBpmLow, raw & 0x7F, 3.0);
    t.update(3.0);
    t.update(9.0);
    std::vector<nvj::MixxxStatusChange> history = t.history();
    CHECK(history.size() == 4);
    if (history.size() == 4) {
        CHECK(history[0].status == nvj::MixxxStatus::Waiting && near(history[0].time, 1.0, 1.0e-9));
        CHECK(history[1].status == nvj::MixxxStatus::Idle && near(history[1].time, 2.0, 1.0e-9));
        CHECK(history[2].status == nvj::MixxxStatus::Following && near(history[2].time, 3.0, 1.0e-9));
        CHECK(history[3].status == nvj::MixxxStatus::Lost && near(history[3].time, 9.0, 1.0e-9));
    }

    for (int i = 0; i < 40; ++i) {
        const double base = 20.0 + i * 10.0;
        t.onControlChange(nvj::kMixxxGlobalChannel, nvj::kMixxxCcHeartbeat, nvj::kMixxxHeartbeatValue, base);
        t.update(base);
        t.update(base + 5.0);
    }
    history = t.history();
    CHECK(history.size() == static_cast<size_t>(nvj::kMixxxHistory));
    CHECK(history.back().status == nvj::MixxxStatus::Lost);
    CHECK(near(history.back().time, 20.0 + 39 * 10.0 + 5.0, 1.0e-9));
    for (size_t i = 1; i < history.size(); ++i) {
        CHECK(history[i].time > history[i - 1].time);
        CHECK(history[i].status != history[i - 1].status);
    }
    t.reset();
    CHECK(t.history().empty());
    CHECK(t.heartbeatInterval().count == 0);
    CHECK(t.heartbeatValue() == -1);
}

void testDiagnosticsText() {
    Env e;
    e.input.configure(true, "NyrexVJ Bridge");
    e.step(10.0);
    for (double t = 10.1; t < 20.0; t += 1.0) {
        e.heartbeat(t);
        e.deck(0, kPlayLoaded, 126.0, t);
        e.step(t + 0.01);
    }
    e.send(0x90, 60, 100, 19.5);
    e.step(20.0);
    const nvj::MixxxDiagnostics d = e.diagnose(20.0);
    const std::string text = nvj::mixxxDiagnosticsText(d, "1.2.3", "linux");
    CHECK(text.rfind("NyrexVJ Mixxx bridge diagnostics\n", 0) == 0);
    CHECK(has(text, "NyrexVJ: 1.2.3 (linux)\n"));
    CHECK(has(text, "Protocol expected: 1 (heartbeat value 65)\n"));
    CHECK(has(text, "Follow Mixxx: on\n"));
    CHECK(has(text, "MIDI port: NyrexVJ Bridge (open)\n"));
    CHECK(has(text, "Port opened 1 times in 1 attempts\n"));
    CHECK(has(text, "Messages read from the port: 51, other than control changes: 1\n"));
    CHECK(has(text, "Heartbeat: seen, last 0.9 s ago, value 65\n"));
    CHECK(has(text, "Status: Following\n"));
    CHECK(has(text, "Hint: none\n"));
    CHECK(has(text, "Heartbeat interval: 9 seen, last 9: min 1000.0 ms, mean 1000.0 ms, p95 1000.0 ms, max 1000.0 ms\n"));
    CHECK(has(text, "Phase interval: none yet\n"));
    CHECK(has(text, "Status history:\n"));
    CHECK(has(text, "s ago: Following\n"));
    const nvj::MixxxDiagnostics before = e.diagnose(20.0);
    for (int i = 0; i < 100; ++i) {
        e.diagnose(20.0 + i);
    }
    const nvj::MixxxDiagnostics after = e.diagnose(20.0);
    CHECK(before.accepted == after.accepted && before.ignored == after.ignored && before.portMessages == after.portMessages);
    CHECK(nvj::mixxxDiagnosticsText(before, "1.2.3", "linux") == nvj::mixxxDiagnosticsText(after, "1.2.3", "linux"));

    nvj::MixxxDiagnostics empty;
    const std::string none = nvj::mixxxDiagnosticsText(empty, "x", "y");
    CHECK(has(none, "MIDI port: none chosen\n"));
    CHECK(has(none, "Heartbeat: never seen\n"));
    CHECK(has(none, "Last message on the port: none\n"));
    CHECK(has(none, "Hint: off\n"));
}

void testCounterCost() {
    nvj::MixxxTracker t;
    t.setEnabled(true);
    t.onControlChange(nvj::kMixxxGlobalChannel, nvj::kMixxxCcHeartbeat, nvj::kMixxxHeartbeatValue, 0.0);
    t.onControlChange(0, nvj::kMixxxCcFlags, kPlayLoaded, 0.0);
    const int rounds = 20000;
    double now = 0.0;
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < rounds; ++i) {
        now += 0.033;
        t.onControlChange(nvj::kMixxxGlobalChannel, nvj::kMixxxCcHeartbeat, nvj::kMixxxHeartbeatValue, now);
        t.onControlChange(0, nvj::kMixxxCcPhaseHigh, 10, now);
        t.onControlChange(0, nvj::kMixxxCcPhaseLow, 20, now);
        t.update(now);
    }
    const double micros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / rounds;
    const auto snapshotStart = std::chrono::steady_clock::now();
    unsigned long long sink = 0;
    for (int i = 0; i < rounds; ++i) {
        sink += t.heartbeatInterval().count + t.phaseInterval().count + t.history().size();
    }
    const double snapshot = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - snapshotStart).count() / rounds;
    std::printf("mixxx diagnostics cost: %.3f us per round of 3 messages and an update with the interval and history counters, %.3f us for one snapshot of both intervals and the history (taken only while the Mixxx page is open)\n", micros, snapshot);
    CHECK(sink > 0);
}

}

int main() {
    testHintTable();
    testNoPortAndOpenFailure();
    testSilentPortAndForeignMidi();
    testWrongVersion();
    testDeckStatesAndLoss();
    testFixedDeckNotReported();
    testIntervals();
    testHistory();
    testDiagnosticsText();
    testCounterCost();
    return testing::finish();
}
