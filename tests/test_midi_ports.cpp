#include "check.hpp"

#include "control/control_system.hpp"
#include "control/midi_bytes.hpp"
#include "control/midi_feedback.hpp"
#include "control/midi_ports.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace nvj;

namespace {

struct Desk {
    std::vector<std::string> inputs;
    std::vector<std::string> outputs;
    std::map<std::string, std::vector<MidiMessage>> incoming;
    std::vector<MidiMessage> sent;
    std::vector<std::vector<std::uint8_t>> bytes;
    int opened = 0;
};

class DeskInput final : public MidiInput {
public:
    explicit DeskInput(Desk& desk) : desk_(desk) {}
    std::vector<std::string> listDevices() override { return desk_.inputs; }
    bool start(const std::string& name, std::string& error) override {
        if (std::find(desk_.inputs.begin(), desk_.inputs.end(), name) == desk_.inputs.end()) {
            error = "The MIDI device was not found";
            return false;
        }
        name_ = name;
        ++desk_.opened;
        return true;
    }
    void stop() override { name_.clear(); }
    bool running() const override { return !name_.empty(); }
    void drain(std::vector<MidiMessage>& messages) override {
        std::vector<MidiMessage>& waiting = desk_.incoming[name_];
        messages.insert(messages.end(), waiting.begin(), waiting.end());
        waiting.clear();
    }

private:
    Desk& desk_;
    std::string name_;
};

class DeskOutput final : public MidiOutput {
public:
    explicit DeskOutput(Desk& desk) : desk_(desk) {}
    std::vector<std::string> listDevices() override { return desk_.outputs; }
    bool open(const std::string& name, std::string& error) override {
        open_ = std::find(desk_.outputs.begin(), desk_.outputs.end(), name) != desk_.outputs.end();
        if (!open_) {
            error = "The MIDI output device was not found";
        }
        return open_;
    }
    void close() override { open_ = false; }
    bool isOpen() const override { return open_; }
    bool send(const MidiMessage& message) override {
        desk_.sent.push_back(message);
        return true;
    }
    bool sendBytes(const std::vector<std::uint8_t>& bytes) override {
        desk_.bytes.push_back(bytes);
        return true;
    }

private:
    Desk& desk_;
    bool open_ = false;
};

struct Bench {
    std::vector<int> plugged;
    std::map<int, std::vector<MidiMessage>> incoming;
};

class BenchInput final : public MidiInput {
public:
    explicit BenchInput(Bench& bench) : bench_(bench) {}
    std::vector<std::string> listDevices() override { return uniqueMidiNames(std::vector<std::string>(bench_.plugged.size(), "Pad")); }
    bool start(const std::string& name, std::string& error) override {
        const std::vector<std::string> names = listDevices();
        const auto found = std::find(names.begin(), names.end(), name);
        if (found == names.end()) {
            error = "The MIDI device was not found";
            return false;
        }
        unit_ = bench_.plugged[static_cast<size_t>(found - names.begin())];
        return true;
    }
    void stop() override { unit_ = 0; }
    bool running() const override { return unit_ != 0; }
    void drain(std::vector<MidiMessage>& messages) override {
        std::vector<MidiMessage>& waiting = bench_.incoming[unit_];
        messages.insert(messages.end(), waiting.begin(), waiting.end());
        waiting.clear();
    }

private:
    Bench& bench_;
    int unit_ = 0;
};

class LiveHost final : public ControlHost {
public:
    void triggerClip(int layer, int column) override { started.push_back({layer, column}); }
    void triggerColumn(int column) override { columns.push_back(column); }
    void clearLayer(int layer) override { cleared.push_back(layer); }
    void switchDeck(int) override {}
    void tap() override {}
    void resync() override {}
    bool blackout() const override { return dark; }
    void setBlackout(bool on) override { dark = on; }
    int controlPage(bool) const override { return page; }
    void changeControlPage(bool, int how) override { page = how; }
    bool clipWaiting(int layer, int column) const override { return layer == waitLayer && column == waitColumn; }
    float liveValue(ControlItem item, int index) const override {
        if (item == ControlItem::RecordStart || item == ControlItem::RecordStop || item == ControlItem::RecordToggle) {
            return recording ? 1.0f : 0.0f;
        }
        const auto found = live.find({item, index});
        return found != live.end() ? found->second : 0.0f;
    }
    void setLive(ControlItem item, int index, float value) override {
        live[{item, index}] = value;
        calls.push_back(item);
        if (item == ControlItem::RecordStart) {
            recording = true;
        } else if (item == ControlItem::RecordStop) {
            recording = false;
        } else if (item == ControlItem::RecordToggle) {
            recording = !recording;
        }
    }

    std::vector<std::pair<int, int>> started;
    std::vector<int> columns;
    std::vector<int> cleared;
    std::map<std::pair<ControlItem, int>, float> live;
    std::vector<ControlItem> calls;
    bool dark = false;
    bool recording = false;
    int page = 1;
    int waitLayer = -1;
    int waitColumn = -1;
};

int target(const std::string& id) {
    return controlTargetIndex(id);
}

bool near(float a, float b, float reach = 0.005f) {
    return std::fabs(a - b) <= reach;
}

MidiBinding bind(MidiKind kind, int number, const std::string& id, MidiMode mode = MidiMode::Auto) {
    MidiBinding binding;
    binding.kind = kind;
    binding.channel = 1;
    binding.number = number;
    binding.target = id;
    binding.mode = mode;
    return binding;
}

MidiMessage cc(int number, int value) {
    return {0xB0, number, value};
}

MidiMessage note(int number, int velocity) {
    return {velocity > 0 ? 0x90 : 0x80, number, velocity};
}

void useScratchFolder() {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "nyrexvj_midi_ports_test";
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::filesystem::create_directories(dir, ec);
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", dir.string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", dir.string().c_str(), 1);
#endif
}

void testReconnect() {
    Desk desk;
    desk.inputs = {"Pad"};
    desk.outputs = {"Pad"};
    MidiPorts ports;
    ports.useInputs([&desk]() { return std::make_unique<DeskInput>(desk); });
    ports.useOutput(std::make_unique<DeskOutput>(desk));
    ports.configure("Pad", "Pad");
    CHECK(ports.openInputs() == 1 && ports.outputOpen() && ports.outputEpoch() == 1);
    desk.incoming["Pad"].push_back(cc(1, 5));
    std::vector<MidiMessage> messages;
    ports.drain(messages);
    CHECK(messages.size() == 1 && messages[0].source > 0 && ports.sourceName(messages[0].source) == "Pad");

    desk.inputs.clear();
    desk.outputs.clear();
    ports.service();
    CHECK(ports.openInputs() == 0 && !ports.outputOpen() && !ports.inputError().empty() && !ports.outputError().empty());
    CHECK(!ports.send(cc(1, 1)));
    ports.service();
    desk.inputs = {"Pad"};
    desk.outputs = {"Pad"};
    ports.service();
    CHECK(ports.openInputs() == 1 && ports.outputOpen() && ports.outputEpoch() == 2 && ports.inputError().empty() && ports.outputError().empty());

    ports.configure(kAnyMidiInput, "");
    CHECK(ports.openInputs() == 1 && !ports.outputOpen());
    desk.inputs = {"Pad", "Knobs"};
    ports.service();
    CHECK(ports.openInputs() == 2);
    desk.inputs = {"Knobs"};
    ports.service();
    CHECK(ports.openInputs() == 1);
    CHECK(uniqueMidiNames({"A", "A", "", "A"}) == std::vector<std::string>({"A", "A (2)", "MIDI", "A (3)"}));
}

void testSameNames() {
    Bench bench;
    bench.plugged = {1, 2};
    MidiPorts ports;
    ports.useInputs([&bench]() { return std::make_unique<BenchInput>(bench); });
    const auto heard = [&bench, &ports](int unit) {
        bench.incoming[unit].push_back(cc(1, unit));
        std::vector<MidiMessage> messages;
        ports.drain(messages);
        return messages.size() == 1 && messages[0].data2 == unit;
    };
    ports.configure(kAnyMidiInput, "");
    CHECK(ports.openInputs() == 2 && heard(1) && heard(2));
    bench.plugged = {2};
    ports.service();
    CHECK(ports.openInputs() == 1 && heard(2));
    bench.plugged = {3, 2};
    ports.service();
    CHECK(ports.openInputs() == 2 && heard(2) && heard(3));
    ports.service();
    CHECK(ports.openInputs() == 2 && heard(2) && heard(3));
    ports.configure("Pad", "");
    CHECK(ports.openInputs() == 1 && heard(3));
    bench.plugged = {2};
    ports.service();
    CHECK(ports.openInputs() == 1 && heard(2));
}

void testWorkerThread() {
    MidiPorts ports;
    ports.configure("A device that does not exist", "");
    ports.refresh();
    std::vector<MidiMessage> messages;
    ports.drain(messages);
    CHECK(messages.empty() && ports.openInputs() == 0);
}

void testClockGate() {
    MidiSourceGate gate;
    const auto clock = [](int source) {
        MidiMessage message;
        message.status = 0xF8;
        message.source = source;
        return message;
    };
    CHECK(gate.accept(clock(1), 0.0) && !gate.accept(clock(2), 0.01) && gate.accept(clock(1), 0.02));
    MidiMessage start = clock(2);
    start.status = 0xFA;
    CHECK(!gate.accept(start, 0.03));
    MidiMessage quarter = clock(2);
    quarter.status = 0xF1;
    CHECK(gate.accept(quarter, 0.04));
    CHECK(gate.accept(clock(2), 3.0) && !gate.accept(clock(1), 3.1));
}

void testVelocity() {
    Composition comp;
    LiveHost host;
    ControlRouter router(comp, host);
    std::vector<MidiBinding> bindings = {bind(MidiKind::Note, 10, "layer/1/opacity"), bind(MidiKind::Note, 11, "layer/1/clip/3"), bind(MidiKind::Note, 12, "layer/2/bypass")};
    MidiState state;
    applyMidi(bindings, decodeMidi(note(10, 64)), router, &state);
    CHECK(near(comp.layers[0].opacity, 64.0f / 127.0f));
    bindings[0].velocity = false;
    applyMidi(bindings, decodeMidi(note(10, 0)), router, &state);
    applyMidi(bindings, decodeMidi(note(10, 20)), router, &state);
    CHECK(near(comp.layers[0].opacity, 1.0f));
    applyMidi(bindings, decodeMidi(note(11, 3)), router, &state);
    CHECK(host.started.size() == 1);
    applyMidi(bindings, decodeMidi(note(12, 1)), router, &state);
    CHECK(comp.layers[1].bypass);
    applyMidi(bindings, decodeMidi(note(12, 0)), router, &state);
    CHECK(!comp.layers[1].bypass);

    std::vector<MidiBinding> old;
    CHECK(bindingsFromJson(R"({"bindings":[{"type":"note","channel":1,"number":10,"target":"layer/1/opacity"},{"type":"cc","channel":1,"number":7,"target":"layer/1/opacity"}]})", old) && old.size() == 2);
    CHECK(old.size() == 2 && !old[0].velocity && old[1].velocity);
    bindings[0].velocity = true;
    std::vector<MidiBinding> back;
    CHECK(bindingsFromJson(bindingsToJson(bindings), back) && back.size() == bindings.size() && back[0].velocity);
}

void testEncoders() {
    CHECK(relativeSteps(1) == 1 && relativeSteps(127) == -1 && relativeSteps(65) == -63 && relativeSteps(64) == 0 && relativeSteps(0) == 0);
    CHECK(relativeSteps(1, MidiEncoder::SignBit) == 1 && relativeSteps(65, MidiEncoder::SignBit) == -1 && relativeSteps(67, MidiEncoder::SignBit) == -3);
    CHECK(relativeSteps(65, MidiEncoder::Offset) == 1 && relativeSteps(63, MidiEncoder::Offset) == -1 && relativeSteps(64, MidiEncoder::Offset) == 0);
    CHECK(relativeSteps(2, MidiEncoder::Automatic) == 2 && relativeSteps(126, MidiEncoder::Automatic) == -2 && relativeSteps(66, MidiEncoder::Automatic) == -2);
    using Result = MidiEncoderDetector::Result;
    const auto run = [](const std::vector<int>& values, MidiEncoder* encoder) {
        MidiEncoderDetector detector;
        detector.start();
        Result result = Result::Undecided;
        for (const int value : values) {
            result = detector.feed(value);
            if (result != Result::Undecided) {
                break;
            }
        }
        if (encoder != nullptr) {
            *encoder = detector.encoder();
        }
        return result;
    };
    MidiEncoder encoder = MidiEncoder::TwosComplement;
    CHECK(run({1, 1, 1}, &encoder) == Result::Relative && encoder == MidiEncoder::Automatic);
    CHECK(run({65, 65, 65}, &encoder) == Result::Relative && encoder == MidiEncoder::Offset);
    CHECK(run({127, 127, 127}, &encoder) == Result::Relative && encoder == MidiEncoder::TwosComplement);
    CHECK(run({1, 65}, &encoder) == Result::Relative && encoder == MidiEncoder::SignBit);
    CHECK(run({40}, nullptr) == Result::Absolute);
    CHECK(run({1, 2, 3, 4}, nullptr) == Result::Absolute);
    CHECK(run({127, 126, 125, 124}, nullptr) == Result::Absolute);
    CHECK(run({62, 63, 64, 65}, nullptr) == Result::Absolute);
    CHECK(run({127, 0}, nullptr) == Result::Absolute);
}

void testLearnDetects() {
    Composition comp;
    LiveHost host;
    ControlSystem system(comp, host);
    system.configure(ControlConfig());
    comp.layers[0].opacity = 0.5f;
    system.startLearn(-1, "layer/1/opacity");
    for (int i = 0; i < 3; ++i) {
        system.injectMidi(cc(20, 65));
        system.update(0.01);
    }
    CHECK(system.bindings().size() == 1 && system.bindings()[0].mode == MidiMode::Relative && system.bindings()[0].encoder == MidiEncoder::Offset);
    CHECK(near(comp.layers[0].opacity, 0.5f));
    system.injectMidi(cc(20, 66));
    system.update(0.01);
    CHECK(near(comp.layers[0].opacity, 0.54f));
    system.injectMidi(cc(20, 1));
    system.update(0.01);
    CHECK(system.bindings()[0].encoder == MidiEncoder::SignBit);

    system.startLearn(-1, "layer/2/opacity");
    system.injectMidi(cc(21, 30));
    system.injectMidi(cc(21, 31));
    system.update(0.01);
    CHECK(system.bindings().size() == 2 && system.bindings()[1].mode == MidiMode::Auto);
    CHECK(near(comp.layers[1].opacity, 31.0f / 127.0f));
}

void testPickup() {
    Composition comp;
    LiveHost host;
    ControlRouter router(comp, host);
    comp.layers[0].opacity = 0.8f;
    const std::vector<MidiBinding> bindings = {bind(MidiKind::ControlChange, 7, "layer/1/opacity"), bind(MidiKind::ControlChange, 8, "layer/1/bypass")};
    MidiState state;
    const auto move = [&](int number, int value) { applyMidi(bindings, decodeMidi(cc(number, value)), router, &state, 0, true); };
    move(7, 10);
    CHECK(near(comp.layers[0].opacity, 0.8f));
    move(7, 60);
    CHECK(near(comp.layers[0].opacity, 0.8f) && state.pickup[0].seen && !state.pickup[0].holding);
    move(7, 110);
    CHECK(near(comp.layers[0].opacity, 110.0f / 127.0f) && state.pickup[0].holding);
    move(7, 20);
    CHECK(near(comp.layers[0].opacity, 20.0f / 127.0f));
    comp.layers[0].opacity = 0.9f;
    move(7, 25);
    CHECK(near(comp.layers[0].opacity, 0.9f));
    move(7, 114);
    CHECK(near(comp.layers[0].opacity, 114.0f / 127.0f));
    move(8, 127);
    CHECK(comp.layers[0].bypass);
    comp.layers[0].opacity = 0.2f;
    applyMidi(bindings, decodeMidi(cc(7, 127)), router, &state, 0, false);
    CHECK(near(comp.layers[0].opacity, 1.0f));
}

void testLights() {
    Composition comp;
    LiveHost host;
    ControlRouter router(comp, host);
    comp.layers[0].cells[0] = 1;
    comp.layers[0].cells[1] = 2;
    comp.layers[0].activeColumn = 0;
    std::vector<MidiBinding> bindings = {bind(MidiKind::Note, 1, "layer/1/clip/1"), bind(MidiKind::Note, 2, "layer/1/clip/2"), bind(MidiKind::Note, 3, "layer/1/clip/3")};
    for (MidiBinding& binding : bindings) {
        binding.colorEmpty = 0;
        binding.colorOff = 20;
        binding.colorOn = 90;
        binding.page = 1;
    }
    bindings[1].colorWaiting = 77;
    bindings[1].lightChannels = {7, 2, 7, 14};
    MidiFeedback feedback;
    std::vector<MidiMessage> out;
    MidiFeedbackView view;
    view.page = 1;
    feedback.compute(bindings, router, out, view);
    CHECK(out.size() == 3 && out[0].data2 == 90 && out[1].data2 == 20 && out[1].status == 0x91 && out[2].data2 == 0);
    out.clear();
    host.waitLayer = 0;
    host.waitColumn = 1;
    feedback.compute(bindings, router, out, view);
    CHECK(out.size() == 1 && out[0].status == 0x9D && out[0].data2 == 77);
    out.clear();
    host.waitColumn = 0;
    view.blinkOn = false;
    feedback.compute(bindings, router, out, view);
    CHECK(out.size() == 2 && out[0].data1 == 1 && out[0].data2 == 20);
    host.waitColumn = -1;
    out.clear();
    view.page = 2;
    feedback.compute(bindings, router, out, view);
    CHECK(out.size() == 2 && std::all_of(out.begin(), out.end(), [](const MidiMessage& message) { return message.data2 == 0; }) && feedback.tracked() == 0);
    out.clear();
    view.page = 1;
    feedback.compute(bindings, router, out, view);
    CHECK(out.size() == 3);
    out.clear();
    feedback.darken(out);
    CHECK(out.size() == 2 && feedback.tracked() == 0);
}

void testDeviceSetup() {
    CHECK(midiBytesFromHex("F0 00 20 F7") == std::vector<std::uint8_t>({0xF0, 0x00, 0x20, 0xF7}));
    CHECK(midiBytesFromHex("f0 1 f7") == std::vector<std::uint8_t>({0xF0, 0x01, 0xF7}));
    CHECK(midiBytesFromHex("90 01 7F").empty() && midiBytesFromHex("F0 80 F7").empty() && midiBytesFromHex("F0 zz F7").empty() && midiBytesFromHex("").empty());
    for (const std::string& name : builtinControllerProfiles()) {
        std::vector<MidiBinding> made;
        CHECK(builtinControllerProfile(name, made) && !made.empty());
        std::set<std::string> keys;
        for (const MidiBinding& binding : made) {
            CHECK(target(binding.target) >= 0);
            CHECK(keys.insert(std::to_string(static_cast<int>(binding.kind)) + "/" + std::to_string(binding.channel) + "/" + std::to_string(binding.number)).second);
        }
        const MidiDeviceSetup setup = builtinControllerSetup(name);
        CHECK(setup.enter.empty() || !midiBytesFromHex(setup.enter).empty());
        CHECK(deviceSetupFromJson(profileToJson(name, made, setup)) == setup);
        std::vector<MidiBinding> back;
        std::string error;
        CHECK(profileFromJson(profileToJson(name, made, setup), back, error) && back.size() == made.size());
        CHECK(back[0].lightChannels == made[0].lightChannels && back[0].colorWaiting == made[0].colorWaiting);
    }
    Desk desk;
    desk.outputs = {"Launchpad"};
    Composition comp;
    LiveHost host;
    {
        ControlSystem system(comp, host);
        system.useMidiOutput(std::make_unique<DeskOutput>(desk));
        CHECK(system.useBuiltinProfile("Novation Launchpad X"));
        ControlConfig config;
        config.midiFeedback = true;
        config.midiOutDevice = "Launchpad";
        system.configure(config);
        system.update(0.1);
        CHECK(desk.bytes.size() == 1 && desk.bytes[0].size() == 9 && desk.bytes[0][5] == 0x0C && desk.bytes[0][7] == 1);
        CHECK(!desk.sent.empty());
        desk.outputs.clear();
        system.midiPorts().service();
        CHECK(!system.midiOutOpen());
        desk.outputs = {"Launchpad"};
        system.midiPorts().service();
        const size_t before = desk.sent.size();
        system.update(0.1);
        CHECK(desk.bytes.size() == 2 && desk.sent.size() > before);
    }
    CHECK(desk.bytes.size() == 3 && desk.bytes.back()[7] == 0);
}

void testProfileChangeDarkens() {
    Desk desk;
    desk.outputs = {"Pads"};
    Composition comp;
    LiveHost host;
    comp.layers[0].cells[0] = 1;
    ControlSystem system(comp, host);
    system.useMidiOutput(std::make_unique<DeskOutput>(desk));
    MidiBinding pad = bind(MidiKind::Note, 100, "layer/1/clip/1");
    pad.colorOff = 20;
    system.bindings() = {pad};
    ControlConfig config;
    config.midiFeedback = true;
    config.midiOutDevice = "Pads";
    system.configure(config);
    system.update(0.1);
    const auto dark = [&desk](int number) {
        const auto last = std::find_if(desk.sent.rbegin(), desk.sent.rend(), [number](const MidiMessage& message) { return message.data1 == number; });
        return last != desk.sent.rend() && last->data2 == 0;
    };
    CHECK(desk.sent.size() == 1 && desk.sent[0].data1 == 100 && desk.sent[0].data2 == 20);
    CHECK(system.useBuiltinProfile("Novation Launchpad X"));
    system.update(0.1);
    CHECK(dark(100));
    CHECK(!dark(11));
    std::string error;
    system.bindings() = {pad};
    system.markDirty();
    CHECK(system.saveProfile("Pads", error));
    CHECK(system.useBuiltinProfile("Korg nanoKONTROL2"));
    CHECK(system.loadProfile("Pads", error));
    system.update(0.1);
    CHECK(!dark(100));
    CHECK(dark(11));
}

void testRemoveMapping() {
    Composition comp;
    LiveHost host;
    ControlSystem system(comp, host);
    system.configure(ControlConfig());
    const std::vector<MidiBinding> three = {bind(MidiKind::ControlChange, 1, "layer/1/opacity"), bind(MidiKind::ControlChange, 2, "layer/2/bypass", MidiMode::Toggle), bind(MidiKind::ControlChange, 3, "layer/3/opacity")};
    system.bindings() = three;
    system.injectMidi(cc(1, 127));
    system.update(0.01);
    system.removeBinding(0);
    system.injectMidi(cc(2, 127));
    system.update(0.01);
    CHECK(system.bindings().size() == 2 && comp.layers[1].bypass);

    system.bindings() = three;
    system.startLearn(1, three[1].target);
    system.removeBinding(0);
    system.injectMidi(cc(50, 90));
    system.update(0.01);
    CHECK(system.bindings().size() == 2 && system.bindings()[0].target == three[1].target && system.bindings()[0].number == 50);
    CHECK(system.bindings()[1].target == three[2].target && system.bindings()[1].number == 3);

    system.bindings() = three;
    system.startLearn(1, three[1].target);
    system.removeBinding(1);
    CHECK(!system.learning());
    system.startLearn(1, three[2].target);
    CHECK(system.useBuiltinProfile("Akai APC mini") && !system.learning());
    system.removeBinding(100000);
}

void testLearnEnds() {
    Composition comp;
    LiveHost host;
    ControlSystem system(comp, host);
    system.configure(ControlConfig());
    system.startLearn(-1, "layer/1/opacity", 1.0);
    system.update(0.6);
    CHECK(system.learning());
    system.update(0.6);
    CHECK(!system.learning());
    system.startLearn(-1, "layer/1/opacity");
    system.startDmxLearn(-1, "layer/1/opacity");
    system.remoteInputs().startLearn(2);
    system.update(60.0);
    CHECK(system.learning() && system.dmxLearning() && system.remoteInputs().learnSlot() == 2);
    system.stopLearning();
    CHECK(!system.learning() && !system.dmxLearning() && system.remoteInputs().learnSlot() < 0);
}

void testProfileTypes() {
    std::vector<MidiBinding> made;
    std::string error;
    CHECK(!profileFromJson(R"({"format":7,"version":1,"bindings":[]})", made, error) && error == "This is not a controller profile");
    CHECK(!profileFromJson(R"({"format":"nyrexvj-midi-profile","version":"1","bindings":[]})", made, error) && error == "The profile has no valid version");
    CHECK(!profileFromJson(R"({"format":"nyrexvj-midi-profile","version":2,"bindings":[]})", made, error) && error == "The profile was written by a newer version of NyrexVJ");
    CHECK(!profileFromJson("[1]", made, error) && !profileFromJson("{", made, error) && !profileFromJson("null", made, error));
    CHECK(profileFromJson(R"({"format":"nyrexvj-midi-profile","version":1,"bindings":[]})", made, error));
}

void testOscPortRetry() {
    UdpSocket blocker;
    std::string error;
    CHECK(blocker.openExclusive(46831, false, error));
    Composition comp;
    LiveHost host;
    ControlSystem system(comp, host);
    ControlConfig config;
    config.oscEnabled = true;
    config.oscPort = 46831;
    system.configure(config);
    system.update(2.5);
    CHECK(!system.oscListening() && !system.oscError().empty());
    blocker.close();
    system.configure(config);
    system.update(0.1);
    CHECK(!system.oscListening());
    system.update(2.5);
    CHECK(system.oscListening() && system.oscError().empty());
}

void testLiveTargets() {
    Composition comp;
    LiveHost host;
    ControlRouter router(comp, host);
    comp.layers[0].group = 2;
    comp.layers[3].group = 2;
    CHECK(router.set(target("group/2/opacity"), 0.25f, false) && near(comp.groups[1].opacity, 0.25f) && near(router.value(target("group/2/opacity")), 0.25f));
    CHECK(router.toggle(target("group/2/bypass")) && comp.groups[1].bypass && router.lit(target("group/2/bypass")));
    CHECK(router.set(target("group/2/solo"), 1.0f, false) && comp.groups[1].solo);
    CHECK(router.set(target("group/2/eject"), 1.0f, false) && host.cleared == std::vector<int>({0, 3}));
    comp.bpm = 150.0f;
    router.set(target("tempo/halve"), 1.0f, false);
    CHECK(near(comp.bpm, 75.0f));
    router.set(target("tempo/halve"), 1.0f, false);
    CHECK(near(comp.bpm, 75.0f));
    router.set(target("tempo/double"), 1.0f, false);
    CHECK(near(comp.bpm, 150.0f));
    comp.crossfader.position = 1.0f;
    router.set(target("mixer/to-center"), 1.0f, false);
    CHECK(near(comp.crossfader.position, 0.5f));
    router.set(target("column/random"), 1.0f, false);
    CHECK(host.columns.empty());
    comp.layers[0].cells[2] = 1;
    comp.layers[1].cells[5] = 1;
    std::set<int> seen;
    for (int i = 0; i < 20; ++i) {
        router.set(target("column/random"), 1.0f, false);
        CHECK(host.columns.size() < 2 || host.columns.back() != host.columns[host.columns.size() - 2]);
        seen.insert(host.columns.back());
    }
    CHECK(seen == std::set<int>({2, 5}));
    CHECK(router.toggle(target("transport/play")) && host.liveValue(ControlItem::Playing, 0) == 1.0f && router.state(target("transport/play")));
    CHECK(router.set(target("light/master"), 0.3f, false) && near(router.value(target("light/master")), 0.3f));
    CHECK(router.toggle(target("light/blackout")) && router.lit(target("light/blackout")));
    CHECK(router.set(target("output/2/freeze"), 1.0f, false) && host.liveValue(ControlItem::OutputFreeze, 2) == 1.0f && !router.state(target("output/freeze")));
    CHECK(router.set(target("timeline/position"), 0.5f, false) && router.set(target("timeline/next-cue"), 1.0f, false) && host.calls.back() == ControlItem::TimelineNextCue);
    CHECK(router.toggle(target("output/emergency")) && router.lit(target("output/emergency")) && router.toggle(target("output/emergency")) && !router.state(target("output/emergency")));
    CHECK(router.set(target("dj/next"), 1.0f, false) && host.calls.back() == ControlItem::DjNext);
    CHECK(router.set(target("dj/previous"), 1.0f, false) && host.calls.back() == ControlItem::DjPrevious);
    CHECK(router.toggle(target("deck/prepare")) && router.state(target("deck/prepare")));
    CHECK(router.set(target("deck/take"), 1.0f, false) && host.calls.back() == ControlItem::DeckTake);
}

void testHold() {
    Composition comp;
    LiveHost host;
    ControlRouter router(comp, host);
    const int start = target("record/start");
    const int stop = target("record/stop");
    const int both = target("record/toggle");
    CHECK(router.set(start, 1.0f, false) && host.recording);
    router.set(stop, 1.0f, false);
    router.advance(0.5);
    CHECK(host.recording && router.waiting(stop) && router.lit(stop));
    router.set(stop, 0.0f, false);
    router.advance(2.0);
    CHECK(host.recording && !router.waiting(stop));
    router.set(stop, 1.0f, false);
    router.advance(0.6);
    router.advance(0.6);
    CHECK(!host.recording);
    router.advance(5.0);
    router.set(stop, 0.0f, false);
    CHECK(!host.recording);

    router.set(both, 1.0f, false);
    CHECK(host.recording);
    router.set(both, 0.0f, false);
    router.set(both, 1.0f, false);
    router.advance(0.3);
    router.set(both, 0.0f, false);
    CHECK(host.recording);
    router.set(both, 1.0f, false);
    router.advance(1.1);
    CHECK(!host.recording);
    router.set(both, 1.0f, false);
    router.advance(0.1);
    CHECK(!host.recording);
    router.advance(1.5);
    router.set(both, 1.0f, false);
    CHECK(host.recording);
    CHECK(router.set(stop, 1.0f, false, true) && !host.recording);

    host.recording = true;
    MidiState state;
    const std::vector<MidiBinding> bindings = {bind(MidiKind::Note, 5, "record/stop", MidiMode::Toggle)};
    applyMidi(bindings, decodeMidi(note(5, 100)), router, &state);
    router.advance(0.4);
    applyMidi(bindings, decodeMidi(note(5, 0)), router, &state);
    router.advance(3.0);
    CHECK(host.recording);
}

}

int main() {
    useScratchFolder();
    testReconnect();
    testSameNames();
    testWorkerThread();
    testClockGate();
    testVelocity();
    testEncoders();
    testLearnDetects();
    testPickup();
    testLights();
    testDeviceSetup();
    testLearnEnds();
    testProfileChangeDarkens();
    testRemoveMapping();
    testOscPortRetry();
    testProfileTypes();
    testLiveTargets();
    testHold();
    return testing::finish();
}
