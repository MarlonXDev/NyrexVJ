#include "check.hpp"

#include "control/midi_input.hpp"
#include "control/mixxx_input.hpp"
#include "core/mixxx_bridge.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#define CHECK(expr) testing::check((expr), #expr, __LINE__)

extern "C" {
void fake_alsa_reset();
void fake_alsa_fail_open(int value);
void fake_alsa_set_present(int client, int port, int present);
void fake_alsa_push(int type, int channel, int a, int b, int value);
int fake_alsa_opened();
int fake_alsa_closed();
int fake_alsa_connected_client();
int fake_alsa_connected_port();
int fake_alsa_ports_created();
int fake_alsa_ports_deleted();
const char* fake_alsa_client_name();
}

namespace {

constexpr int kNoteOn = 6;
constexpr int kNoteOff = 7;
constexpr int kController = 10;
constexpr int kProgram = 11;
constexpr int kChannelPress = 12;
constexpr int kPitchBend = 13;
constexpr int kClock = 36;
constexpr int kStart = 30;
constexpr int kContinue = 31;
constexpr int kStop = 32;
constexpr int kSongPosition = 20;
constexpr int kQuarterFrame = 22;
constexpr int kTick = 37;

void useFake() {
    setenv("NYREXVJ_ALSA_LIB", NYREXVJ_FAKE_ALSA_PATH, 1);
    fake_alsa_reset();
}

std::vector<nvj::MidiMessage> collect(nvj::MidiInput& input, size_t wanted, int timeoutMs) {
    std::vector<nvj::MidiMessage> all;
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (all.size() < wanted && std::chrono::steady_clock::now() < end) {
        input.drain(all);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return all;
}

void testMissingLibrary() {
    setenv("NYREXVJ_ALSA_LIB", "/nonexistent/libasound_missing.so.2", 1);
    std::unique_ptr<nvj::MidiInput> input = nvj::createMidiInput();
    CHECK(input->listDevices().empty());
    std::string error;
    CHECK(!input->start("anything", error));
    CHECK(error.find("ALSA") != std::string::npos);
    CHECK(!input->running());
    std::vector<nvj::MidiMessage> messages;
    input->drain(messages);
    CHECK(messages.empty());
}

void testDevices() {
    useFake();
    std::unique_ptr<nvj::MidiInput> input = nvj::createMidiInput();
    const std::vector<std::string> names = input->listDevices();
    CHECK(names.size() == 3);
    if (names.size() == 3) {
        CHECK(names[0] == "Midi Through:Midi Through Port-0");
        CHECK(names[1] == "Test Controller:Test Controller MIDI 1");
        CHECK(names[2] == "Test Controller:Test Controller MIDI 1 #2");
    }
    CHECK(fake_alsa_opened() == 1);
    CHECK(fake_alsa_closed() == 1);
}

void testListFailure() {
    useFake();
    fake_alsa_fail_open(1);
    std::unique_ptr<nvj::MidiInput> input = nvj::createMidiInput();
    CHECK(input->listDevices().empty());
    std::string error;
    CHECK(!input->start("", error));
    CHECK(error.find("another program") != std::string::npos);
    CHECK(!input->running());
}

void testConnect() {
    useFake();
    std::unique_ptr<nvj::MidiInput> input = nvj::createMidiInput();
    std::string error;
    CHECK(input->start("Test Controller:Test Controller MIDI 1 #2", error));
    CHECK(input->running());
    CHECK(fake_alsa_connected_client() == 21);
    CHECK(fake_alsa_connected_port() == 0);
    CHECK(std::string(fake_alsa_client_name()) == "NyrexVJ");
    CHECK(fake_alsa_ports_created() == 1);
    input->stop();
    CHECK(!input->running());
    CHECK(fake_alsa_ports_deleted() == 1);
    CHECK(fake_alsa_closed() == fake_alsa_opened());
}

void testFirstDeviceWhenEmpty() {
    useFake();
    std::unique_ptr<nvj::MidiInput> input = nvj::createMidiInput();
    std::string error;
    CHECK(input->start("", error));
    CHECK(fake_alsa_connected_client() == 14);
    input->stop();
}

void testUnknownDevice() {
    useFake();
    std::unique_ptr<nvj::MidiInput> input = nvj::createMidiInput();
    std::string error;
    CHECK(!input->start("Does Not Exist", error));
    CHECK(error.find("not found") != std::string::npos);
    CHECK(!input->running());
    CHECK(fake_alsa_closed() == fake_alsa_opened());
    CHECK(fake_alsa_ports_created() == 0);
}

void testTranslation() {
    useFake();
    std::unique_ptr<nvj::MidiInput> input = nvj::createMidiInput();
    std::string error;
    CHECK(input->start("Test Controller:Test Controller MIDI 1", error));
    fake_alsa_push(kNoteOn, 2, 60, 100, 0);
    fake_alsa_push(kNoteOff, 2, 60, 0, 0);
    fake_alsa_push(kController, 0, 7, 0, 64);
    fake_alsa_push(kClock, 0, 0, 0, 0);
    fake_alsa_push(kController, 5, 1, 0, 200);
    fake_alsa_push(kPitchBend, 1, 0, 0, -8192);
    fake_alsa_push(kPitchBend, 1, 0, 0, 8191);
    fake_alsa_push(kProgram, 3, 0, 0, 5);
    fake_alsa_push(kChannelPress, 4, 0, 0, 90);
    const std::vector<nvj::MidiMessage> messages = collect(*input, 9, 2000);
    CHECK(messages.size() == 9);
    if (messages.size() == 9) {
        CHECK(messages[0].status == 0x92 && messages[0].data1 == 60 && messages[0].data2 == 100);
        CHECK(messages[1].status == 0x82 && messages[1].data1 == 60 && messages[1].data2 == 0);
        CHECK(messages[2].status == 0xB0 && messages[2].data1 == 7 && messages[2].data2 == 64);
        CHECK(messages[3].status == 0xF8);
        CHECK(messages[4].status == 0xB5 && messages[4].data1 == 1 && messages[4].data2 == 127);
        CHECK(messages[5].status == 0xE1 && messages[5].data1 == 0 && messages[5].data2 == 0);
        CHECK(messages[6].status == 0xE1 && messages[6].data1 == 127 && messages[6].data2 == 127);
        CHECK(messages[7].status == 0xC3 && messages[7].data1 == 5);
        CHECK(messages[8].status == 0xD4 && messages[8].data1 == 90);
    }
    input->stop();
}

void testSystemMessages() {
    useFake();
    std::unique_ptr<nvj::MidiInput> input = nvj::createMidiInput();
    std::string error;
    CHECK(input->start("Test Controller:Test Controller MIDI 1", error));
    const double before = nvj::midiNow();
    fake_alsa_push(kStart, 0, 0, 0, 0);
    fake_alsa_push(kClock, 0, 0, 0, 0);
    fake_alsa_push(kTick, 0, 0, 0, 0);
    fake_alsa_push(kStop, 0, 0, 0, 0);
    fake_alsa_push(kContinue, 0, 0, 0, 0);
    fake_alsa_push(kSongPosition, 0, 0, 0, 300);
    fake_alsa_push(kSongPosition, 0, 0, 0, 99999);
    fake_alsa_push(kQuarterFrame, 0, 0, 0, 0x35);
    fake_alsa_push(kQuarterFrame, 0, 0, 0, 0x7A);
    fake_alsa_push(kNoteOn, 1, 64, 90, 0);
    const std::vector<nvj::MidiMessage> messages = collect(*input, 9, 2000);
    const double after = nvj::midiNow();
    CHECK(messages.size() == 9);
    if (messages.size() == 9) {
        CHECK(messages[0].status == 0xFA);
        CHECK(messages[1].status == 0xF8);
        CHECK(messages[2].status == 0xFC);
        CHECK(messages[3].status == 0xFB);
        CHECK(messages[4].status == 0xF2 && messages[4].data1 == (300 & 0x7F) && messages[4].data2 == ((300 >> 7) & 0x7F));
        CHECK(messages[5].status == 0xF2 && messages[5].data1 == 0x7F && messages[5].data2 == 0x7F);
        CHECK(messages[6].status == 0xF1 && messages[6].data1 == 0x35);
        CHECK(messages[7].status == 0xF1 && messages[7].data1 == 0x7A);
        CHECK(messages[8].status == 0x91 && messages[8].data1 == 64);
        bool stamped = true;
        double previous = before;
        for (const nvj::MidiMessage& message : messages) {
            if (message.time < previous || message.time > after) {
                stamped = false;
            }
            previous = message.time;
        }
        CHECK(stamped);
        for (const nvj::MidiMessage& message : messages) {
            CHECK(nvj::isSystemMidi(message) == (message.status >= 0xF0));
        }
    }
    input->stop();
}

void testLateEvent() {
    useFake();
    std::unique_ptr<nvj::MidiInput> input = nvj::createMidiInput();
    std::string error;
    CHECK(input->start("", error));
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    std::vector<nvj::MidiMessage> none;
    input->drain(none);
    CHECK(none.empty());
    fake_alsa_push(kNoteOn, 0, 48, 90, 0);
    const std::vector<nvj::MidiMessage> messages = collect(*input, 1, 1000);
    CHECK(messages.size() == 1);
    input->stop();
    std::vector<nvj::MidiMessage> after;
    input->drain(after);
    CHECK(after.empty());
}

void testRestartAndDestructor() {
    useFake();
    {
        std::unique_ptr<nvj::MidiInput> input = nvj::createMidiInput();
        std::string error;
        CHECK(input->start("", error));
        CHECK(input->start("", error));
        CHECK(input->running());
        CHECK(fake_alsa_ports_created() == 2);
        CHECK(fake_alsa_ports_deleted() == 1);
    }
    CHECK(fake_alsa_ports_deleted() == 2);
    CHECK(fake_alsa_closed() == fake_alsa_opened());
}

struct SessionMessage {
    int status = 0;
    int data1 = 0;
    int data2 = 0;
};

std::vector<SessionMessage> loadBridgeSession() {
    std::vector<SessionMessage> messages;
    std::ifstream file(std::string(NYREXVJ_TEST_DATA) + "/mixxx/bridge_session.json", std::ios::binary);
    std::ostringstream text;
    text << file.rdbuf();
    const nlohmann::json json = nlohmann::json::parse(text.str(), nullptr, false);
    if (!json.is_object() || !json.contains("messages")) {
        return messages;
    }
    for (const nlohmann::json& m : json["messages"]) {
        messages.push_back({m.value("status", 0), m.value("data1", 0), m.value("data2", 0)});
    }
    return messages;
}

void pushControl(int status, int controller, int value) {
    fake_alsa_push(kController, status & 0x0F, controller, 0, value);
}

bool waitReceived(nvj::MixxxInput& input, nvj::MixxxTracker& tracker, double now, unsigned long long wanted, int timeoutMs) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (input.received() < wanted && std::chrono::steady_clock::now() < end) {
        input.poll(tracker, now);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return input.received() >= wanted;
}

double percentile(std::vector<double> values, double p) {
    if (values.empty()) {
        return 0.0;
    }
    std::sort(values.begin(), values.end());
    const size_t index = static_cast<size_t>(std::ceil(p * static_cast<double>(values.size())));
    return values[std::min(index == 0 ? size_t(0) : index - 1, values.size() - 1)];
}

void testMixxxSessionThroughAlsa() {
    useFake();
    const std::vector<SessionMessage> session = loadBridgeSession();
    CHECK(session.size() > 1000);
    nvj::MixxxInput input;
    nvj::MixxxTracker tracker;
    tracker.setEnabled(true);
    nvj::MixxxTracker direct;
    direct.setEnabled(true);
    input.configure(true, "Midi Through:Midi Through Port-0");
    input.poll(tracker, nvj::midiNow());
    CHECK(input.running());
    CHECK(fake_alsa_connected_client() == 14);
    CHECK(std::string(fake_alsa_client_name()) == "NyrexVJ");
    size_t pushed = 0;
    bool delivered = true;
    while (pushed < session.size()) {
        const size_t end = std::min(pushed + 256, session.size());
        for (; pushed < end; ++pushed) {
            pushControl(session[pushed].status, session[pushed].data1, session[pushed].data2);
        }
        delivered = waitReceived(input, tracker, nvj::midiNow(), pushed, 3000) && delivered;
    }
    CHECK(delivered);
    CHECK(input.received() == session.size());
    CHECK(input.foreign() == 0);
    double stamp = 0.0;
    for (const SessionMessage& m : session) {
        stamp += 0.001;
        direct.onControlChange(m.status & 0x0F, m.data1, m.data2, stamp);
    }
    CHECK(tracker.messages() == direct.messages());
    CHECK(tracker.messages() == session.size());
    CHECK(tracker.ignored() == 0);
    CHECK(tracker.incompatible() == 0);
    CHECK(tracker.crossfaderKnown() && direct.crossfaderKnown());
    CHECK(std::fabs(tracker.crossfader() - direct.crossfader()) < 1.0e-12);
    for (int i = 0; i < nvj::kMixxxDecks; ++i) {
        const nvj::MixxxDeck& a = tracker.deck(i);
        const nvj::MixxxDeck& b = direct.deck(i);
        CHECK(a.seen == b.seen);
        CHECK(std::fabs(a.bpm - b.bpm) < 1.0e-12);
        CHECK(std::fabs(a.phase - b.phase) < 1.0e-12);
        CHECK(a.playing == b.playing && a.loaded == b.loaded && a.leader == b.leader && a.cue == b.cue);
        CHECK(a.volume == b.volume && a.orientation == b.orientation);
    }
    CHECK(tracker.deck(1).seen && std::fabs(tracker.deck(1).bpm - 130.0) < 1.0e-9);
    std::printf("mixxx emulated session through the fake ALSA library (not a real port, not Mixxx): %zu messages, channel 16 and CC 33 included, decoded identically to a direct feed\n", session.size());
    input.configure(false, "");
    input.poll(tracker, nvj::midiNow());
    CHECK(!input.running());
    CHECK(fake_alsa_closed() == fake_alsa_opened());
}

void testMixxxOtherMessagesCounted() {
    useFake();
    nvj::MixxxInput input;
    nvj::MixxxTracker tracker;
    tracker.setEnabled(true);
    input.configure(true, "Midi Through:Midi Through Port-0");
    input.poll(tracker, nvj::midiNow());
    CHECK(input.running());
    fake_alsa_push(kNoteOn, 0, 60, 100, 0);
    fake_alsa_push(kClock, 0, 0, 0, 0);
    fake_alsa_push(kPitchBend, 1, 0, 0, 100);
    pushControl(0xB0, 7, 64);
    CHECK(waitReceived(input, tracker, nvj::midiNow(), 4, 2000));
    CHECK(input.received() == 4);
    CHECK(input.foreign() == 3);
    CHECK(tracker.ignored() == 1);
    CHECK(tracker.messages() == 0);
    nvj::MixxxDiagnostics diagnostics = input.diagnose(tracker, nvj::midiNow() + 4.0);
    CHECK(diagnostics.portOpen);
    CHECK(diagnostics.portMessages == 4 && diagnostics.portOtherMessages == 3);
    CHECK(nvj::mixxxSetupHint(diagnostics) == nvj::MixxxHint::NoHeartbeat);
    input.configure(false, "");
    input.poll(tracker, nvj::midiNow());
}

void testMixxxHotplugThroughAlsa() {
    useFake();
    nvj::MixxxInput input;
    nvj::MixxxTracker tracker;
    tracker.setEnabled(true);
    input.configure(true, "Midi Through:Midi Through Port-0");
    auto later = [](double seconds) { return nvj::midiNow() + seconds; };
    auto heartbeat = [&]() {
        const unsigned long long before = input.received();
        pushControl(0xBF, nvj::kMixxxCcHeartbeat, nvj::kMixxxHeartbeatValue);
        CHECK(waitReceived(input, tracker, nvj::midiNow(), before + 1, 2000));
    };
    input.poll(tracker, nvj::midiNow());
    tracker.update(nvj::midiNow());
    CHECK(input.running());
    CHECK(tracker.status() == nvj::MixxxStatus::Waiting);
    heartbeat();
    tracker.update(nvj::midiNow());
    CHECK(tracker.status() == nvj::MixxxStatus::Idle);
    CHECK(tracker.reconnects() == 0);

    fake_alsa_set_present(14, 0, 0);
    const unsigned long long acceptedBefore = tracker.messages();
    pushControl(0xBF, nvj::kMixxxCcHeartbeat, nvj::kMixxxHeartbeatValue);
    std::this_thread::sleep_for(std::chrono::milliseconds(60));
    input.poll(tracker, nvj::midiNow());
    CHECK(tracker.messages() == acceptedBefore);
    CHECK(input.running());

    tracker.update(later(3.5));
    input.poll(tracker, later(3.5));
    CHECK(tracker.status() == nvj::MixxxStatus::Lost);
    CHECK(input.running());
    CHECK(nvj::mixxxSetupHint(input.diagnose(tracker, later(3.5))) == nvj::MixxxHint::Lost);

    input.poll(tracker, later(6.0));
    tracker.update(later(6.0));
    CHECK(tracker.status() == nvj::MixxxStatus::Lost);
    CHECK(input.running());
    const unsigned long long attemptsBefore = input.attempts();

    input.poll(tracker, later(9.0));
    tracker.update(later(9.0));
    CHECK(!input.running());
    input.poll(tracker, later(9.05));
    CHECK(!input.running());
    CHECK(input.attempts() == attemptsBefore + 1);
    CHECK(input.error().find("not found") != std::string::npos);
    CHECK(nvj::mixxxSetupHint(input.diagnose(tracker, later(9.05))) == nvj::MixxxHint::OpenFailed);

    fake_alsa_set_present(14, 0, 1);
    input.poll(tracker, later(9.5));
    CHECK(!input.running());
    CHECK(input.attempts() == attemptsBefore + 1);
    input.poll(tracker, later(10.2));
    CHECK(input.running());
    CHECK(input.attempts() == attemptsBefore + 2);
    CHECK(input.error().empty());
    heartbeat();
    CHECK(tracker.messages() == acceptedBefore + 1);
    tracker.update(nvj::midiNow());
    CHECK(tracker.status() == nvj::MixxxStatus::Idle);
    CHECK(tracker.reconnects() == 1);
    CHECK(fake_alsa_ports_created() == fake_alsa_ports_deleted() + 1);
    input.configure(false, "");
    input.poll(tracker, nvj::midiNow());
    CHECK(fake_alsa_closed() == fake_alsa_opened());
    std::printf("mixxx hotplug through the fake ALSA library (not a real port): the backend kept running() true after the port vanished, the heartbeat timeout reported Lost, the port was closed and opened again after 5 s of loss, the first attempt failed with the port gone and the script was followed again after the port came back\n");
}

void testMixxxReopenCost() {
    useFake();
    nvj::MixxxInput input;
    nvj::MixxxTracker tracker;
    tracker.setEnabled(true);
    input.configure(true, "Midi Through:Midi Through Port-0");
    const double base = nvj::midiNow();
    auto at = [&](double t) { return base + t; };
    input.poll(tracker, at(0.0));
    pushControl(0xBF, nvj::kMixxxCcHeartbeat, nvj::kMixxxHeartbeatValue);
    CHECK(waitReceived(input, tracker, at(0.1), 1, 2000));
    tracker.update(at(0.1));
    tracker.update(at(3.5));
    CHECK(tracker.status() == nvj::MixxxStatus::Lost);
    std::vector<double> closing;
    std::vector<double> opening;
    double t = 3.5;
    const int cycles = 30;
    for (int i = 0; i < cycles; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(25 + (i * 7) % 13));
        t += 5.1;
        auto start = std::chrono::steady_clock::now();
        input.poll(tracker, at(t));
        closing.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
        tracker.update(at(t));
        t += 0.01;
        start = std::chrono::steady_clock::now();
        input.poll(tracker, at(t));
        opening.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
        tracker.update(at(t));
    }
    CHECK(input.opened() == static_cast<unsigned long long>(cycles) + 1);
    CHECK(input.running());
    CHECK(fake_alsa_ports_created() == cycles + 1);
    std::printf("mixxx reopen of a lost port, %d cycles through the fake ALSA library, time spent inside MixxxInput::poll (the frame thread): closing p50 %.2f ms p95 %.2f ms p99 %.2f ms max %.2f ms; opening p50 %.2f ms p95 %.2f ms p99 %.2f ms max %.2f ms (fake library, real input thread; a real sequencer is not measured)\n",
        cycles, percentile(closing, 0.50), percentile(closing, 0.95), percentile(closing, 0.99), percentile(closing, 1.0), percentile(opening, 0.50), percentile(opening, 0.95),
        percentile(opening, 0.99), percentile(opening, 1.0));
    input.configure(false, "");
    input.poll(tracker, at(t + 1.0));
    CHECK(fake_alsa_closed() == fake_alsa_opened());
}

}

int main() {
    testMissingLibrary();
    testDevices();
    testListFailure();
    testConnect();
    testFirstDeviceWhenEmpty();
    testUnknownDevice();
    testTranslation();
    testSystemMessages();
    testLateEvent();
    testRestartAndDestructor();
    testMixxxSessionThroughAlsa();
    testMixxxOtherMessagesCounted();
    testMixxxHotplugThroughAlsa();
    testMixxxReopenCost();
    return testing::finish();
}
