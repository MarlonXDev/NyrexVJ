#include "check.hpp"
#include "control/key_map.hpp"
#include "control/midi_feedback.hpp"

#include "control/control_system.hpp"
#include "control/osc_out.hpp"
#include "control/oscquery.hpp"
#include "control/tcp_socket.hpp"
#include "control/twitch_chat.hpp"
#include "core/settings.hpp"
#include "core/stage_toolkit.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"

#include <nlohmann/json.hpp>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace nvj;

class FakeHost final : public ControlHost {
public:
    void triggerClip(int layer, int column) override { clips.emplace_back(layer, column); }
    void triggerColumn(int column) override { columns.push_back(column); }
    void clearLayer(int layer) override { cleared.push_back(layer); }
    void switchDeck(int index) override { decks.push_back(index); }
    void tap() override { ++taps; }
    void resync() override { ++resyncs; }
    bool blackout() const override { return blackoutOn; }
    void setBlackout(bool on) override { blackoutOn = on; }
    int selectedLayer() const override { return selected; }
    int selectedColumn() const override { return column; }
    void jumpToCue(int layer, int cue) override { cues.emplace_back(layer, cue); }
    void jumpRandom(int layer, bool onBeat) override { jumps.emplace_back(layer, onBeat); }
    void continueLayer(int layer) override { continued.push_back(layer); }
    void setLive(ControlItem item, int index, float) override {
        if (item == ControlItem::DeckSelect) {
            missingDecks.push_back(index);
        }
    }
    int controlPage(bool keys) const override { return keys ? keyPage : midiPage; }
    void changeControlPage(bool keys, int how) override {
        int& page = keys ? keyPage : midiPage;
        page = how == -1 ? page % kControlPages + 1 : how == -2 ? (page + kControlPages - 2) % kControlPages + 1 : how;
    }
    std::vector<int> continued;
    int midiPage = 0;
    int keyPage = 1;
    std::vector<std::pair<int, int>> cues;
    std::vector<std::pair<int, bool>> jumps;

    int selected = 0;
    int column = 0;
    std::vector<std::pair<int, int>> clips;
    std::vector<int> columns;
    std::vector<int> cleared;
    std::vector<int> decks;
    std::vector<int> missingDecks;
    int taps = 0;
    int resyncs = 0;
    bool blackoutOn = false;
};

bool near(float a, float b) {
    return std::fabs(a - b) < 0.001f;
}

int index(const std::string& id) {
    return controlTargetIndex(id);
}

void setDataDirectory(const std::string& path) {
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", path.c_str());
#else
    setenv("NYREXVJ_DATA_DIR", path.c_str(), 1);
#endif
}

void clearDataDirectory() {
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", "");
#else
    unsetenv("NYREXVJ_DATA_DIR");
#endif
}

std::vector<unsigned char> bytes(const OscMessage& message) {
    return encodeOscMessage(message);
}

OscMessage message(const std::string& address, std::vector<OscArgument> arguments = {}) {
    OscMessage result;
    result.address = address;
    result.arguments = std::move(arguments);
    return result;
}

const OscMessage* find(const std::vector<OscMessage>& list, const std::string& address) {
    for (const OscMessage& item : list) {
        if (item.address == address) {
            return &item;
        }
    }
    return nullptr;
}

void testRouterValues() {
    Composition comp;
    FakeHost host;
    ControlRouter router(comp, host);
    const char* ids[] = {"master/level", "master/bpm", "master/hue", "master/saturation", "master/brightness", "master/contrast", "layer/1/opacity", "layer/2/speed", "layer/3/scale", "layer/1/fx/2/param/3", "layer/4/hue", "macro/1", "macro/5", "macro/8"};
    for (const char* id : ids) {
        for (const float value : {0.0f, 0.25f, 0.5f, 1.0f}) {
            CHECK(router.set(index(id), value, false));
            CHECK(near(router.value(index(id)), value));
        }
    }
    CHECK(router.set(index("layer/1/bypass"), 1.0f, false));
    CHECK(near(router.value(index("layer/1/bypass")), 1.0f));
    CHECK(router.set(index("layer/1/bypass"), 0.0f, false));
    CHECK(near(router.value(index("layer/1/bypass")), 0.0f));
    CHECK(near(router.value(index("master/tap")), 0.0f));
    CHECK(near(router.value(-1), 0.0f));
    CHECK(near(router.value(100000), 0.0f));
}

void testTransformTargets() {
    Composition comp;
    FakeHost host;
    ControlRouter router(comp, host);
    comp.layers[1].setCell(3, 0);
    comp.layers[1].setCell(5, 0);
    comp.layers[1].activeColumn = 3;
    comp.layers[1].clipTransform[5].x = 0.4f;
    const char* parts[] = {"x", "y", "scale", "scale-x", "scale-y", "rotation", "rotation-x", "rotation-y"};
    for (const char* prefix : {"layer/2/transform/", "layer/2/clip-transform/", "group/3/transform/", "master/transform/", "selected/transform/", "layer/16/transform/", "group/8/transform/"}) {
        for (const char* part : parts) {
            const int target = index(std::string(prefix) + part);
            CHECK(target >= 0);
            CHECK(near(router.value(target), 0.5f));
            CHECK(router.centred(target));
            for (const float value : {0.0f, 0.3f, 1.0f, 0.5f}) {
                CHECK(router.set(target, value, false));
                CHECK(near(router.value(target), value));
            }
            router.set(target, 0.5f, false);
        }
    }
    CHECK(comp.layers[1].transform == Transform{} && comp.master.transform == Transform{} && comp.groups[2].transform == Transform{});
    router.set(index("layer/2/transform/x"), 0.75f, false);
    router.set(index("layer/2/clip-transform/rotation"), 0.75f, false);
    router.set(index("group/3/transform/scale-x"), 1.0f, false);
    router.set(index("master/transform/y"), 0.0f, false);
    CHECK(comp.layers[1].transform.x == 0.5f);
    CHECK(comp.layers[1].clipTransform[3].rotation == 90.0f && comp.layers[1].clipTransform[5].rotation == 0.0f && comp.layers[1].clipTransform[5].x == 0.4f);
    CHECK(near(comp.groups[2].transform.scaleX, 8.0f) && comp.groups[2].transform.scaleY == 1.0f);
    CHECK(comp.master.transform.y == -1.0f);
    CHECK(comp.layers[1].scale == 1.0f && near(router.value(index("layer/2/scale")), 0.5f));

    comp.layers[1].activeColumn = -1;
    const Layer before = comp.layers[1];
    CHECK(router.set(index("layer/2/clip-transform/x"), 0.9f, false));
    CHECK(comp.layers[1] == before && near(router.value(index("layer/2/clip-transform/x")), 0.5f));
    comp.layers[1].activeColumn = 7;
    router.set(index("layer/2/clip-transform/x"), 0.9f, false);
    CHECK(comp.layers[1].clipTransform[7] == Transform{});

    host.selected = 1;
    host.column = 5;
    router.set(index("selected-clip/transform/x"), 0.75f, false);
    CHECK(comp.layers[1].clipTransform[5].x == 0.5f);
    router.set(index("selected/transform/rotation"), 1.0f, false);
    CHECK(comp.layers[1].transform.rotation == 180.0f);
    CHECK(index("layer/17/transform/x") < 0 && index("group/9/transform/x") < 0 && index("layer/1/transform/width") < 0);
}

void testTransformEffectTargets() {
    Composition comp;
    FakeHost host;
    ControlRouter router(comp, host);
    setEffect(comp.layers[0].fx[1], effectIndexByName("Transform"));
    setEffect(comp.master.fx[0], effectIndexByName("Smooth Transform"));
    CHECK(near(router.value(index("layer/1/fx/2/param/1")), 0.5f));
    router.set(index("layer/1/fx/2/param/1"), 0.75f, false);
    router.set(index("layer/1/fx/2/param/3"), 1.0f, false);
    router.set(index("layer/1/fx/2/param/4"), 0.25f, false);
    CHECK(comp.layers[0].fx[1].transform.x == 0.5f && near(comp.layers[0].fx[1].transform.scaleX, 8.0f) && comp.layers[0].fx[1].transform.rotation == -90.0f);
    CHECK(near(router.value(index("layer/1/fx/2/param/4")), 0.25f));
    router.set(index("master/fx/1/param/1"), 0.2f, false);
    router.set(index("master/fx/1/param/2"), 0.25f, false);
    CHECK(near(comp.master.fx[0].params[0], 0.2f) && comp.master.fx[0].transform.x == -0.5f);
    CHECK(router.centred(index("layer/1/fx/2/param/1")) && !router.centred(index("layer/1/fx/1/param/1")) && !router.centred(index("master/fx/1/param/1")) && router.centred(index("master/fx/1/param/2")));
    CHECK(!router.centred(index("layer/1/opacity")) && !router.centred(-1));
}

void testCentredKnob() {
    Composition comp;
    FakeHost host;
    ControlRouter router(comp, host);
    std::vector<MidiBinding> bindings(2);
    bindings[0].kind = MidiKind::ControlChange;
    bindings[0].number = 20;
    bindings[0].target = "layer/1/transform/x";
    bindings[1].kind = MidiKind::ControlChange;
    bindings[1].number = 21;
    bindings[1].target = "layer/1/opacity";
    const auto turn = [&](int number, int raw) {
        MidiEvent event;
        event.valid = true;
        event.kind = MidiKind::ControlChange;
        event.channel = 1;
        event.number = number;
        event.value = static_cast<float>(raw) / 127.0f;
        CHECK(applyMidi(bindings, event, router));
    };
    turn(20, 0);
    CHECK(comp.layers[0].transform.x == -1.0f);
    turn(20, 127);
    CHECK(comp.layers[0].transform.x == 1.0f);
    turn(20, 64);
    CHECK(std::fabs(comp.layers[0].transform.x) < 1e-6f);
    turn(21, 64);
    CHECK(near(comp.layers[0].opacity, 64.0f / 127.0f));
    float last = -1.0f;
    for (int raw = 0; raw < 128; ++raw) {
        const float value = centredMidiValue(static_cast<float>(raw) / 127.0f);
        CHECK(value > last);
        last = value;
    }
}

void testSourceTargets() {
    const std::filesystem::path root = std::filesystem::temp_directory_path() / "nyrexvj_source_targets";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    std::filesystem::create_directories(root / "shaders", ec);
    setDataDirectory(root.string());
    {
        std::ofstream out(root / "shaders" / "controls.fs", std::ios::binary);
        out << "/*{ \"ISFVSN\": \"2\", \"INPUTS\": [ {\"NAME\": \"amount\", \"TYPE\": \"float\", \"MIN\": 2.0, \"MAX\": 6.0, \"DEFAULT\": 3.0}, {\"NAME\": \"tint\", \"TYPE\": \"color\", \"DEFAULT\": [0.0, 0.25, 1.0, 1.0]}, {\"NAME\": \"on\", \"TYPE\": \"bool\", \"DEFAULT\": true} ] }*/\nvoid main() { gl_FragColor = tint * amount * (on ? 1.0 : 0.5); }\n";
    }
    rescanLibrary();
    int clip = -1;
    for (size_t i = 0; i < clipLibrary().size(); ++i) {
        const ClipDef& def = clipLibrary()[i];
        if (def.plan && def.name.find("controls") != std::string::npos) {
            clip = static_cast<int>(i);
        }
    }
    CHECK(clip >= 0);
    Composition comp;
    FakeHost host;
    ControlRouter router(comp, host);
    comp.layers[0].setCell(0, clip);
    comp.layers[0].setCell(1, clip);
    comp.layers[0].setCell(2, 0);
    comp.layers[0].activeColumn = 0;
    CHECK(near(router.value(index("layer/1/source/1")), 0.25f));
    CHECK(near(router.value(index("layer/1/source/3")), 0.25f) && near(router.value(index("layer/1/source/4")), 1.0f));
    CHECK(near(router.value(index("layer/1/source/6")), 1.0f));
    router.set(index("layer/1/source/1"), 1.0f, false);
    router.set(index("layer/1/source/2"), 0.5f, false);
    router.set(index("layer/1/source/6"), 0.0f, false);
    CHECK(near(comp.layers[0].playback[0].values[0], 6.0f) && near(comp.layers[0].playback[0].values[1], 0.5f) && comp.layers[0].playback[0].values[5] == 0.0f);
    CHECK(comp.layers[0].playback[0].values[2] == kClipValueUnset && comp.layers[0].playback[1].values[0] == kClipValueUnset);
    host.column = 1;
    router.set(index("selected-clip/source/1"), 0.5f, false);
    CHECK(near(comp.layers[0].playback[1].values[0], 4.0f));
    const Layer before = comp.layers[0];
    router.set(index("layer/1/source/12"), 0.7f, false);
    CHECK(comp.layers[0] == before && router.value(index("layer/1/source/12")) == 0.0f);
    comp.layers[0].activeColumn = 2;
    router.set(index("layer/1/source/1"), 0.7f, false);
    CHECK(comp.layers[0].playback[2].values[0] == kClipValueUnset);
    CHECK(index("layer/1/source/17") < 0);
    clearDataDirectory();
    std::filesystem::remove_all(root, ec);
    rescanLibrary();
}

void testOscOutCompose() {
    CHECK(validOscParamName("glow"));
    CHECK(validOscParamName("Layer-1_a"));
    CHECK(!validOscParamName(""));
    CHECK(!validOscParamName("a b"));
    CHECK(!validOscParamName("a/b"));
    CHECK(!validOscParamName(std::string(33, 'a')));
    CHECK(validOscParamName(std::string(32, 'a')));

    Composition comp;
    FakeHost host;
    ControlRouter router(comp, host);
    router.set(index("layer/1/opacity"), 0.75f, false);
    router.set(index("master/level"), 0.5f, false);

    OscOutConfig config;
    config.enabled = true;
    config.version = "9.9.9";
    config.inputPort = 9010;
    config.params = {{"opa", "layer/1/opacity"}, {"lvl", "master/level"}, {"bad name", "master/level"}, {"unknown", "no/such/target"}, {"trig", "master/tap"}, {"opa", "layer/2/opacity"}, {"ok", "layer/2/opacity"}};
    OscSender sender;
    sender.configure(config);
    CHECK(sender.parameterCount() == 3);

    AudioFeatures audio;
    audio.bass = 0.4f;
    audio.mid = 2.0f;
    audio.high = -1.0f;
    audio.level = 0.9f;
    audio.kick = 0.1f;
    audio.beatCount = 5;
    for (int i = 0; i < kSpectrumBins; ++i) {
        audio.spectrum[static_cast<size_t>(i)] = i < 4 ? 0.8f : 0.0f;
    }
    OscOutFrame frame;
    frame.audio = audio;
    frame.bpm = 128.0f;
    frame.beat = 3.25;

    std::vector<OscMessage> first = sender.compose(frame, router, true);
    const OscMessage* a = find(first, "/nyrex/out/audio");
    CHECK(a != nullptr && a->arguments.size() == 5);
    if (a != nullptr && a->arguments.size() == 5) {
        CHECK(near(a->arguments[0].number, 0.4f));
        CHECK(near(a->arguments[1].number, 1.0f));
        CHECK(near(a->arguments[2].number, 0.0f));
        CHECK(near(a->arguments[3].number, 0.9f));
        CHECK(near(a->arguments[4].number, 0.1f));
    }
    const OscMessage* spectrum = find(first, "/nyrex/out/spectrum");
    CHECK(spectrum != nullptr && spectrum->arguments.size() == static_cast<size_t>(kOscSpectrumBands));
    if (spectrum != nullptr && spectrum->arguments.size() == static_cast<size_t>(kOscSpectrumBands)) {
        CHECK(near(spectrum->arguments[0].number, 0.8f));
        CHECK(near(spectrum->arguments[1].number, 0.0f));
    }
    const OscMessage* clock = find(first, "/nyrex/out/clock");
    CHECK(clock != nullptr && clock->arguments.size() == 3);
    if (clock != nullptr && clock->arguments.size() == 3) {
        CHECK(near(clock->arguments[0].number, 128.0f));
        CHECK(clock->arguments[1].type == OscArgument::Type::Int && static_cast<int>(clock->arguments[1].number) == 3);
        CHECK(near(clock->arguments[2].number, 0.25f));
    }
    const OscMessage* opa = find(first, "/nyrex/out/param/opa");
    CHECK(opa != nullptr && opa->arguments.size() == 1 && near(opa->arguments[0].number, 0.75f));
    const OscMessage* lvl = find(first, "/nyrex/out/param/lvl");
    CHECK(lvl != nullptr && near(lvl->arguments[0].number, 0.5f));
    CHECK(find(first, "/nyrex/out/param/ok") != nullptr);
    CHECK(find(first, "/nyrex/out/param/trig") == nullptr);
    CHECK(find(first, "/nyrex/out/beat") == nullptr);
    CHECK(find(first, "/nyrex/out/onset") == nullptr);

    frame.beat = 3.9;
    CHECK(find(sender.compose(frame, router, true), "/nyrex/out/beat") == nullptr);
    frame.beat = 4.05;
    audio.beatCount = 6;
    frame.audio = audio;
    std::vector<OscMessage> events = sender.compose(frame, router, false);
    CHECK(events.size() == 2);
    const OscMessage* beat = find(events, "/nyrex/out/beat");
    CHECK(beat != nullptr && beat->arguments.size() == 2);
    if (beat != nullptr && beat->arguments.size() == 2) {
        CHECK(static_cast<int>(beat->arguments[0].number) == 4);
        CHECK(static_cast<int>(beat->arguments[1].number) == 0);
    }
    const OscMessage* onset = find(events, "/nyrex/out/onset");
    CHECK(onset != nullptr && onset->arguments.size() == 1 && static_cast<int>(onset->arguments[0].number) == 6);
    CHECK(sender.compose(frame, router, false).empty());
    frame.beat = 1.0;
    CHECK(sender.compose(frame, router, false).empty());
    frame.beat = 2.1;
    CHECK(find(sender.compose(frame, router, false), "/nyrex/out/beat") != nullptr);

    std::vector<OscMessage> greeting = sender.hello();
    CHECK(greeting.size() == 1 && greeting[0].address == "/nyrex/out/hello" && greeting[0].arguments.size() == 4);
    if (greeting[0].arguments.size() == 4) {
        CHECK(greeting[0].arguments[0].text == "NyrexVJ");
        CHECK(static_cast<int>(greeting[0].arguments[1].number) == kOscSchema);
        CHECK(greeting[0].arguments[2].text == "9.9.9");
        CHECK(static_cast<int>(greeting[0].arguments[3].number) == 9010);
    }
    std::vector<OscMessage> goodbye = sender.bye();
    CHECK(goodbye.size() == 1 && goodbye[0].address == "/nyrex/out/bye");

    OscOutConfig fullConfig = config;
    fullConfig.clips = true;
    fullConfig.allChanges = true;
    OscSender everything;
    everything.configure(fullConfig);
    OscOutFrame playing = frame;
    playing.clips[2] = 4;
    playing.positions[2] = 0.25f;
    bool sawOpacity = false;
    std::vector<OscMessage> sweep;
    for (int pass = 0; pass < 40; ++pass) {
        std::vector<OscMessage> part = everything.compose(playing, router, true);
        sawOpacity = sawOpacity || find(part, "/nyrex/out/layer/1/opacity") != nullptr;
        if (pass == 0) {
            sweep = part;
        }
    }
    const OscMessage* started = find(sweep, "/nyrex/out/layer/3/clip");
    CHECK(started != nullptr && started->arguments.size() == 1 && static_cast<int>(started->arguments[0].number) == 5);
    const OscMessage* stopped = find(sweep, "/nyrex/out/layer/1/clip");
    CHECK(stopped != nullptr && static_cast<int>(stopped->arguments[0].number) == 0);
    const OscMessage* where = find(sweep, "/nyrex/out/layer/3/position");
    CHECK(where != nullptr && std::fabs(where->arguments[0].number - 0.25f) < 0.001f);
    CHECK(sawOpacity);
    CHECK(find(everything.compose(playing, router, false), "/nyrex/out/layer/3/clip") == nullptr);
    playing.clips[2] = -1;
    const std::vector<OscMessage> after = everything.compose(playing, router, false);
    const OscMessage* ended = find(after, "/nyrex/out/layer/3/clip");
    CHECK(ended != nullptr && static_cast<int>(ended->arguments[0].number) == 0);

    OscOutConfig liveConfig = config;
    liveConfig.live = true;
    OscSender liveSender;
    liveSender.configure(liveConfig);
    OscOutFrame liveFrame = frame;
    liveFrame.live[1] = {0.5f, 1.25f, 2.0f};
    const std::vector<OscMessage> liveFirst = liveSender.compose(liveFrame, router, true);
    const OscMessage* liveMessage = find(liveFirst, "/nyrex/out/layer/2/live");
    CHECK(liveMessage != nullptr && liveMessage->arguments.size() == 3 && std::fabs(liveMessage->arguments[0].number - 0.5f) < 0.001f && std::fabs(liveMessage->arguments[1].number - 1.25f) < 0.001f && std::fabs(liveMessage->arguments[2].number - 2.0f) < 0.001f);
    CHECK(find(liveFirst, "/nyrex/out/layer/1/live") == nullptr);
    CHECK(find(liveSender.compose(liveFrame, router, true), "/nyrex/out/layer/2/live") == nullptr);
    liveFrame.live[1][0] = 0.75f;
    CHECK(find(liveSender.compose(liveFrame, router, true), "/nyrex/out/layer/2/live") != nullptr);
    CHECK(find(everything.compose(liveFrame, router, true), "/nyrex/out/layer/2/live") == nullptr);

    std::vector<OscMessage> decoded;
    std::vector<unsigned char> packet = encodeOscBundle(first);
    CHECK(parseOscPacket(packet.data(), packet.size(), decoded));
    CHECK(decoded.size() == first.size());

    OscOutConfig full = config;
    full.params.clear();
    for (int i = 0; i < 30; ++i) {
        full.params.push_back({"p" + std::to_string(i), "master/level"});
    }
    sender.configure(full);
    CHECK(sender.parameterCount() == kOscMaxParams);
    full.spectrum = false;
    sender.configure(full);
    CHECK(find(sender.compose(frame, router, true), "/nyrex/out/spectrum") == nullptr);
}

void testOscOutSettings() {
    std::filesystem::path dir = std::filesystem::temp_directory_path() / "nyrexvj_oscout_test_data";
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::filesystem::create_directories(dir, ec);
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", dir.string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", dir.string().c_str(), 1);
#endif
    Settings settings;
    CHECK(!settings.oscOutEnabled);
    CHECK(settings.oscOutHost == "127.0.0.1");
    CHECK(settings.oscOutPort == 9011);
    CHECK(settings.oscOutRate == 60);
    CHECK(settings.oscOutSpectrum);
    settings.oscOutEnabled = true;
    settings.oscOutHost = "192.168.1.20";
    settings.oscOutPort = 7000;
    settings.oscOutRate = 30;
    settings.oscOutSpectrum = false;
    settings.oscOutParams = {{"glow", "layer/1/opacity"}, {"speed", "layer/2/speed"}};
    settings.spoutInputs[1] = "Unreal Main";
    CHECK(saveSettings(settings));
    Settings loaded;
    CHECK(loadSettings(loaded));
    CHECK(loaded.oscOutEnabled);
    CHECK(loaded.oscOutHost == "192.168.1.20");
    CHECK(loaded.oscOutPort == 7000);
    CHECK(loaded.oscOutRate == 30);
    CHECK(!loaded.oscOutSpectrum);
    CHECK(loaded.oscOutParams.size() == 2 && loaded.oscOutParams[0].name == "glow" && loaded.oscOutParams[1].target == "layer/2/speed");
    CHECK(loaded.spoutInputs[0].empty() && loaded.spoutInputs[1] == "Unreal Main");
    std::filesystem::remove_all(dir, ec);
}

void testPing() {
    std::filesystem::path dir = std::filesystem::temp_directory_path() / "nyrexvj_ping_test_data";
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::filesystem::create_directories(dir, ec);
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", dir.string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", dir.string().c_str(), 1);
#endif
    Composition comp;
    FakeHost host;
    ControlSystem system(comp, host);
    const float opacity = comp.layers[0].opacity;

    CHECK(system.handleOsc(message("/nyrex/ping", {OscArgument::fromInt(5)})));
    CHECK(system.handleOsc(message("/nyrex/ping", {OscArgument::fromInt(0)})));
    CHECK(system.handleOsc(message("/nyrex/ping", {OscArgument::fromInt(16777215)})));
    CHECK(system.pingCount() == 3);
    std::vector<std::int32_t> pings;
    system.takePings(pings);
    CHECK(pings.size() == 3 && pings[0] == 5 && pings[1] == 0 && pings[2] == 16777215);
    pings.clear();
    system.takePings(pings);
    CHECK(pings.empty());

    CHECK(!system.handleOsc(message("/nyrex/ping")));
    CHECK(!system.handleOsc(message("/nyrex/ping", {OscArgument::fromFloat(3.0f)})));
    CHECK(!system.handleOsc(message("/nyrex/ping", {OscArgument::fromText("7")})));
    CHECK(!system.handleOsc(message("/nyrex/ping", {OscArgument::fromInt(-1)})));
    CHECK(!system.handleOsc(message("/nyrex/ping", {OscArgument::fromInt(16777216)})));
    CHECK(!system.handleOsc(message("/nyrex/ping", {OscArgument::fromInt(1), OscArgument::fromInt(2)})));
    CHECK(!system.handleOsc(message("/nyrex/pingx", {OscArgument::fromInt(1)})));
    CHECK(!system.handleOsc(message("/nyrex/ping/1", {OscArgument::fromInt(1)})));
    system.takePings(pings);
    CHECK(pings.empty());
    CHECK(system.pingCount() == 3);

    for (int i = 1; i <= 20; ++i) {
        system.handleOsc(message("/nyrex/ping", {OscArgument::fromInt(i)}));
    }
    system.takePings(pings);
    CHECK(pings.size() == 8 && pings.front() == 1 && pings.back() == 8);

    CHECK(near(comp.layers[0].opacity, opacity));
    CHECK(system.oscCount() == 31);

    std::filesystem::remove_all(dir, ec);
}

void testPongCompose() {
    OscOutConfig config;
    config.enabled = true;
    OscSender sender;
    const std::vector<OscMessage> answer = sender.pong(42);
    CHECK(answer.size() == 1);
    CHECK(answer[0].address == "/nyrex/out/pong");
    CHECK(answer[0].arguments.size() == 1);
    CHECK(answer[0].arguments[0].type == OscArgument::Type::Int);
    CHECK(near(answer[0].arguments[0].number, 42.0f));
    const std::vector<unsigned char> wire = encodeOscMessage(answer[0]);
    std::vector<OscMessage> decoded;
    CHECK(parseOscPacket(wire.data(), wire.size(), decoded));
    CHECK(decoded.size() == 1 && decoded[0].address == "/nyrex/out/pong" && decoded[0].arguments.size() == 1 && decoded[0].arguments[0].type == OscArgument::Type::Int);

    sender.queuePong(1);
    CHECK(!sender.sending());
}

void testOscParser() {
    {
        std::vector<OscMessage> parsed;
        const auto data = bytes(message("/nyrex/layer/1/opacity", {OscArgument::fromFloat(0.25f)}));
        CHECK(parseOscPacket(data.data(), data.size(), parsed));
        CHECK(parsed.size() == 1);
        CHECK(parsed[0].address == "/nyrex/layer/1/opacity");
        CHECK(parsed[0].arguments.size() == 1);
        CHECK(parsed[0].arguments[0].type == OscArgument::Type::Float);
        CHECK(near(parsed[0].arguments[0].number, 0.25f));
    }
    {
        std::vector<OscMessage> parsed;
        const auto data = bytes(message("/a", {OscArgument::fromInt(-7), OscArgument::fromBool(true), OscArgument::fromBool(false), OscArgument::fromText("hello"), OscArgument()}));
        CHECK(parseOscPacket(data.data(), data.size(), parsed));
        CHECK(parsed.size() == 1);
        CHECK(parsed[0].arguments.size() == 5);
        CHECK(parsed[0].arguments[0].type == OscArgument::Type::Int);
        CHECK(near(parsed[0].arguments[0].number, -7.0f));
        CHECK(parsed[0].arguments[1].type == OscArgument::Type::True);
        CHECK(parsed[0].arguments[2].type == OscArgument::Type::False);
        CHECK(parsed[0].arguments[3].text == "hello");
        CHECK(parsed[0].arguments[4].type == OscArgument::Type::Nil);
    }
    {
        std::vector<OscMessage> parsed;
        const auto data = encodeOscBundle({message("/one", {OscArgument::fromFloat(1.0f)}), message("/two"), message("/three", {OscArgument::fromInt(3)})});
        CHECK(parseOscPacket(data.data(), data.size(), parsed));
        CHECK(parsed.size() == 3);
        CHECK(parsed[1].address == "/two");
        CHECK(parsed[1].arguments.empty());
        CHECK(parsed[2].arguments[0].type == OscArgument::Type::Int);
    }
    {
        std::vector<OscMessage> parsed;
        const unsigned char plain[] = {'/', 'x', 0, 0};
        CHECK(parseOscPacket(plain, sizeof(plain), parsed));
        CHECK(parsed.size() == 1 && parsed[0].arguments.empty());
    }
    {
        std::vector<OscMessage> parsed;
        auto data = bytes(message("/nyrex/master/level", {OscArgument::fromFloat(0.5f)}));
        CHECK(!parseOscPacket(data.data(), data.size() - 2, parsed));
        CHECK(parsed.empty());
        const unsigned char noSlash[] = {'a', 'b', 0, 0};
        CHECK(!parseOscPacket(noSlash, sizeof(noSlash), parsed));
        const unsigned char unterminated[] = {'/', 'a', 'b', 'c'};
        CHECK(!parseOscPacket(unterminated, sizeof(unterminated), parsed));
        const unsigned char badTag[] = {'/', 'a', 0, 0, ',', 'q', 0, 0};
        CHECK(!parseOscPacket(badTag, sizeof(badTag), parsed));
        CHECK(!parseOscPacket(nullptr, 0, parsed));
        unsigned char brokenBundle[] = {'#', 'b', 'u', 'n', 'd', 'l', 'e', 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 200, '/', 'a', 0, 0};
        CHECK(!parseOscPacket(brokenBundle, sizeof(brokenBundle), parsed));
        CHECK(parsed.empty());
    }
    {
        std::vector<OscMessage> parsed;
        auto data = bytes(message("/x", {OscArgument::fromFloat(1.0f)}));
        for (size_t cut = 0; cut < data.size(); ++cut) {
            parsed.clear();
            parseOscPacket(data.data(), cut, parsed);
        }
        CHECK(true);
    }
    CHECK(describeOsc(message("/a", {OscArgument::fromFloat(0.5f), OscArgument::fromBool(true)})) == "/a 0.50 true");
}

void testTargets() {
    const auto& targets = controlTargets();
    CHECK(targets.size() > 200);
    std::set<std::string> ids;
    for (size_t i = 0; i < targets.size(); ++i) {
        ids.insert(targets[i].id);
        CHECK(controlTargetIndex(targets[i].id) == static_cast<int>(i));
    }
    CHECK(ids.size() == targets.size());
    CHECK(index("master/level") >= 0);
    CHECK(index("macro/1") >= 0 && index("macro/64") >= 0);
    CHECK(index("macro/0") < 0 && index("macro/65") < 0);
    CHECK(index("layer/4/fx/4/param/4") >= 0);
    CHECK(index("master/fx/1/enable") >= 0);
    CHECK(index("master/fx/1/opacity") >= 0 && index("layer/4/fx/4/opacity") >= 0);
    CHECK(index("master/fx/33/opacity") < 0 && index("layer/1/fx/0/opacity") < 0);
    CHECK(targets[static_cast<size_t>(index("layer/2/fx/3/opacity"))].kind == ControlKind::Continuous);
    CHECK(index("deck/16") >= 0);
    CHECK(index("deck/17") < 0);
    CHECK(index("layer/16/opacity") >= 0 && index("layer/17/opacity") < 0);
    CHECK(index("layer/1/clip/8") >= 0);
    CHECK(index("") < 0);
    CHECK(targets[static_cast<size_t>(index("master/blackout"))].kind == ControlKind::Toggle);
    CHECK(targets[static_cast<size_t>(index("column/3"))].kind == ControlKind::Trigger);
    CHECK(targets[static_cast<size_t>(index("layer/2/speed"))].kind == ControlKind::Continuous);
}

void testEffectOpacityTarget() {
    Composition comp;
    FakeHost host;
    ControlRouter router(comp, host);
    for (const char* id : {"master/fx/1/opacity", "layer/1/fx/2/opacity", "layer/4/fx/4/opacity"}) {
        CHECK(near(router.value(index(id)), 1.0f));
        for (const float value : {0.0f, 0.25f, 0.5f, 1.0f}) {
            CHECK(router.set(index(id), value, false));
            CHECK(near(router.value(index(id)), value));
        }
    }
    CHECK(router.set(index("layer/1/fx/2/opacity"), 0.4f, false));
    CHECK(near(comp.layers[0].fx[1].opacity, 0.4f));
    CHECK(near(comp.layers[0].fx[0].opacity, 1.0f) && near(comp.layers[1].fx[1].opacity, 1.0f));
    CHECK(router.set(index("master/fx/1/opacity"), 0.7f, false));
    CHECK(near(comp.master.fx[0].opacity, 0.7f));
    router.set(index("layer/1/fx/2/opacity"), 9.0f, false);
    CHECK(near(comp.layers[0].fx[1].opacity, 1.0f));
    router.set(index("layer/1/fx/2/opacity"), -3.0f, false);
    CHECK(near(comp.layers[0].fx[1].opacity, 0.0f));
    CHECK(!router.set(index("layer/1/fx/2/opacity"), std::nanf(""), false));
    CHECK(near(comp.layers[0].fx[1].opacity, 0.0f));
}

void testSoundTargets() {
    Composition comp;
    FakeHost host;
    ControlRouter router(comp, host);
    CHECK(index("sound/layer/1/level") >= 0 && index("sound/layer/4/solo") >= 0 && index("sound/layer/3/mute") >= 0);
    CHECK(index("sound/layer/0/level") < 0 && index("sound/layer/16/level") >= 0 && index("sound/layer/17/level") < 0);
    CHECK(index("sound/group/1/level") >= 0 && index("sound/group/2/solo") >= 0);
    CHECK(index("sound/group/8/level") >= 0 && index("sound/group/9/level") < 0);
    CHECK(index("sound/master/level") >= 0 && index("sound/master/mute") >= 0);
    CHECK(index("sound/master/solo") < 0);
    const auto& targets = controlTargets();
    CHECK(targets[static_cast<size_t>(index("sound/layer/1/level"))].kind == ControlKind::Continuous);
    CHECK(targets[static_cast<size_t>(index("sound/group/1/mute"))].kind == ControlKind::Toggle);
    CHECK(near(router.value(index("sound/layer/1/level")), 60.0f / 72.0f));
    CHECK(router.set(index("sound/layer/2/level"), 0.5f, false));
    CHECK(near(comp.audioMix.layers[1].gainDb, -24.0f));
    CHECK(near(router.value(index("sound/layer/2/level")), 0.5f));
    router.set(index("sound/layer/2/level"), 1.0f, false);
    CHECK(near(comp.audioMix.layers[1].gainDb, 12.0f));
    router.set(index("sound/layer/2/level"), 0.0f, false);
    CHECK(near(comp.audioMix.layers[1].gainDb, -60.0f));
    router.set(index("sound/layer/2/level"), 7.0f, false);
    CHECK(near(comp.audioMix.layers[1].gainDb, 12.0f));
    CHECK(!router.set(index("sound/layer/2/level"), std::nanf(""), false));
    CHECK(near(comp.audioMix.layers[1].gainDb, 12.0f));
    router.set(index("sound/group/2/level"), 0.25f, false);
    CHECK(near(comp.audioMix.groups[1].gainDb, -42.0f));
    router.set(index("sound/master/level"), 0.75f, false);
    CHECK(near(comp.audioMix.master.gainDb, -6.0f));
    CHECK(router.set(index("sound/layer/3/mute"), 1.0f, false));
    CHECK(comp.audioMix.layers[2].mute && near(router.value(index("sound/layer/3/mute")), 1.0f));
    router.set(index("sound/layer/3/mute"), 0.2f, false);
    CHECK(!comp.audioMix.layers[2].mute);
    router.set(index("sound/layer/4/solo"), 0.9f, false);
    CHECK(comp.audioMix.layers[3].solo && !comp.audioMix.layers[0].solo);
    router.set(index("sound/group/1/solo"), 1.0f, false);
    CHECK(comp.audioMix.groups[0].solo && !comp.audioMix.groups[1].solo);
    router.set(index("sound/master/mute"), 1.0f, false);
    CHECK(comp.audioMix.master.mute && !comp.audioMix.master.solo);
    CHECK(!comp.audioMix.isDefault());
}

void testRouter() {
    Composition comp;
    FakeHost host;
    ControlRouter router(comp, host);

    CHECK(router.set(index("layer/2/opacity"), 0.5f, false));
    CHECK(near(comp.layers[1].opacity, 0.5f));
    router.set(index("layer/2/opacity"), 3.0f, false);
    CHECK(near(comp.layers[1].opacity, 1.0f));
    router.set(index("layer/2/opacity"), -1.0f, false);
    CHECK(near(comp.layers[1].opacity, 0.0f));
    router.set(index("layer/2/opacity"), std::nanf(""), false);
    CHECK(near(comp.layers[1].opacity, 0.0f));

    router.set(index("layer/1/speed"), 0.0f, false);
    CHECK(near(comp.layers[0].speed, 0.1f));
    router.set(index("layer/1/speed"), 1.0f, false);
    CHECK(near(comp.layers[0].speed, 4.0f));
    router.set(index("layer/3/scale"), 0.0f, false);
    CHECK(near(comp.layers[2].scale, 0.25f));
    router.set(index("layer/3/scale"), 1.0f, false);
    CHECK(near(comp.layers[2].scale, 4.0f));
    router.set(index("master/bpm"), 0.0f, false);
    CHECK(near(comp.bpm, 40.0f));
    router.set(index("master/bpm"), 1.0f, false);
    CHECK(near(comp.bpm, 240.0f));
    router.set(index("master/hue"), 0.0f, false);
    CHECK(near(comp.master.grade.hue, -0.5f));
    router.set(index("layer/4/saturation"), 1.0f, false);
    CHECK(near(comp.layers[3].grade.saturation, 2.0f));
    router.set(index("layer/4/contrast"), 0.0f, false);
    CHECK(near(comp.layers[3].grade.contrast, 0.5f));
    router.set(index("master/level"), 0.3f, false);
    CHECK(near(comp.master.level, 0.3f));
    router.set(index("layer/2/fx/3/param/2"), 0.8f, false);
    CHECK(near(comp.layers[1].fx[2].params[1], 0.8f));
    router.set(index("master/fx/4/param/4"), 0.1f, false);
    CHECK(near(comp.master.fx[3].params[3], 0.1f));

    router.set(index("layer/1/bypass"), 1.0f, false);
    CHECK(comp.layers[0].bypass);
    router.set(index("layer/1/bypass"), 0.2f, false);
    CHECK(!comp.layers[0].bypass);
    router.set(index("layer/2/solo"), 0.9f, false);
    CHECK(comp.layers[1].solo);
    router.set(index("master/fx/2/enable"), 0.0f, false);
    CHECK(!comp.master.fx[1].enabled);
    CHECK(router.toggle(index("master/fx/2/enable")));
    CHECK(comp.master.fx[1].enabled);
    CHECK(router.toggle(index("master/blackout")));
    CHECK(host.blackoutOn);
    CHECK(router.toggle(index("master/blackout")));
    CHECK(!host.blackoutOn);
    CHECK(!router.toggle(index("master/level")));
    CHECK(router.state(index("master/fx/2/enable")));

    router.set(index("column/3"), 1.0f, true);
    CHECK(host.columns.size() == 1 && host.columns[0] == 2);
    router.set(index("column/3"), 1.0f, true);
    CHECK(host.columns.size() == 1);
    router.set(index("column/3"), 0.0f, true);
    router.set(index("column/3"), 1.0f, true);
    CHECK(host.columns.size() == 2);
    router.set(index("column/3"), 1.0f, false);
    router.set(index("column/3"), 1.0f, false);
    CHECK(host.columns.size() == 4);
    router.set(index("column/3"), 0.2f, false);
    CHECK(host.columns.size() == 4);

    router.set(index("layer/3/clip/5"), 1.0f, false);
    CHECK(host.clips.size() == 1 && host.clips[0].first == 2 && host.clips[0].second == 4);
    router.set(index("layer/2/clear"), 1.0f, false);
    CHECK(host.cleared.size() == 1 && host.cleared[0] == 1);
    router.set(index("master/tap"), 1.0f, false);
    router.set(index("master/resync"), 1.0f, false);
    CHECK(host.taps == 1 && host.resyncs == 1);
    router.set(index("deck/7"), 1.0f, false);
    CHECK(host.decks.empty() && host.missingDecks == std::vector<int>{6});
    comp.deckUsed[6] = true;
    router.set(index("deck/7"), 1.0f, false);
    CHECK(host.decks.size() == 1 && host.decks[0] == 6 && host.missingDecks.size() == 1);

    comp.deckUsed.fill(false);
    comp.deckUsed[0] = true;
    comp.deckUsed[3] = true;
    comp.deckUsed[9] = true;
    comp.activeDeck = 3;
    router.set(index("deck/next"), 1.0f, false);
    CHECK(host.decks.back() == 9);
    router.set(index("deck/previous"), 1.0f, false);
    CHECK(host.decks.back() == 0);
    CHECK(!router.set(-1, 1.0f, false));
    CHECK(!router.set(100000, 1.0f, false));
}

void testMidi() {
    CHECK(!decodeMidi({0xF8, 0, 0}).valid);
    CHECK(!decodeMidi({0xC0, 5, 0}).valid);
    MidiEvent cc = decodeMidi({0xB2, 7, 127});
    CHECK(cc.valid && cc.kind == MidiKind::ControlChange && cc.channel == 3 && cc.number == 7 && near(cc.value, 1.0f));
    MidiEvent on = decodeMidi({0x90, 36, 100});
    CHECK(on.valid && on.kind == MidiKind::Note && on.channel == 1 && near(on.value, 100.0f / 127.0f));
    CHECK(near(decodeMidi({0x90, 36, 0}).value, 0.0f));
    CHECK(near(decodeMidi({0x80, 36, 64}).value, 0.0f));
    CHECK(describeMidi({0xB0, 7, 64}) == "CC 7  ch 1  64");
    CHECK(midiNoteName(60, false) == "C3" && midiNoteName(60, true) == "C4" && midiNoteName(61, false) == "C#3" && midiNoteName(0, false) == "C-2" && midiNoteName(128, false).empty());
    CHECK(describeMidi({0x90, 60, 100}) == "Note 60 (C3)  ch 1  100");
    setMidiMiddleC4(true);
    CHECK(describeMidi({0x90, 60, 100}) == "Note 60 (C4)  ch 1  100");
    setMidiMiddleC4(false);

    Composition comp;
    FakeHost host;
    ControlRouter router(comp, host);
    std::vector<MidiBinding> bindings;
    MidiBinding fader;
    fader.kind = MidiKind::ControlChange;
    fader.channel = 0;
    fader.number = 7;
    fader.target = "layer/1/opacity";
    bindings.push_back(fader);
    MidiBinding inverted = fader;
    inverted.number = 8;
    inverted.target = "layer/2/opacity";
    inverted.low = 1.0f;
    inverted.high = 0.0f;
    bindings.push_back(inverted);
    MidiBinding channelTwo = fader;
    channelTwo.number = 9;
    channelTwo.channel = 2;
    channelTwo.target = "master/level";
    bindings.push_back(channelTwo);
    MidiBinding pad;
    pad.kind = MidiKind::Note;
    pad.number = 40;
    pad.target = "column/2";
    bindings.push_back(pad);
    MidiBinding hold;
    hold.kind = MidiKind::Note;
    hold.number = 41;
    hold.target = "layer/1/bypass";
    bindings.push_back(hold);
    MidiBinding broken = fader;
    broken.number = 50;
    broken.target = "nonsense";
    bindings.push_back(broken);

    CHECK(applyMidi(bindings, decodeMidi({0xB5, 7, 127}), router));
    CHECK(near(comp.layers[0].opacity, 1.0f));
    CHECK(applyMidi(bindings, decodeMidi({0xB0, 7, 0}), router));
    CHECK(near(comp.layers[0].opacity, 0.0f));
    CHECK(applyMidi(bindings, decodeMidi({0xB0, 8, 127}), router));
    CHECK(near(comp.layers[1].opacity, 0.0f));
    CHECK(applyMidi(bindings, decodeMidi({0xB0, 8, 0}), router));
    CHECK(near(comp.layers[1].opacity, 1.0f));
    comp.master.level = 0.0f;
    CHECK(!applyMidi(bindings, decodeMidi({0xB0, 9, 127}), router));
    CHECK(near(comp.master.level, 0.0f));
    CHECK(applyMidi(bindings, decodeMidi({0xB1, 9, 127}), router));
    CHECK(near(comp.master.level, 1.0f));
    CHECK(applyMidi(bindings, decodeMidi({0x90, 40, 30}), router));
    CHECK(applyMidi(bindings, decodeMidi({0x90, 40, 30}), router));
    CHECK(host.columns.size() == 1 && host.columns[0] == 1);
    applyMidi(bindings, decodeMidi({0x80, 40, 0}), router);
    applyMidi(bindings, decodeMidi({0x90, 40, 99}), router);
    CHECK(host.columns.size() == 2);
    applyMidi(bindings, decodeMidi({0x90, 41, 100}), router);
    CHECK(comp.layers[0].bypass);
    applyMidi(bindings, decodeMidi({0x80, 41, 0}), router);
    CHECK(!comp.layers[0].bypass);
    CHECK(!applyMidi(bindings, decodeMidi({0xB0, 50, 127}), router));
    CHECK(!applyMidi(bindings, decodeMidi({0xB0, 99, 127}), router));

    const std::string json = bindingsToJson(bindings);
    std::vector<MidiBinding> loaded;
    CHECK(bindingsFromJson(json, loaded));
    CHECK(loaded.size() == bindings.size() - 1);
    CHECK(loaded[1].target == "layer/2/opacity" && near(loaded[1].low, 1.0f) && near(loaded[1].high, 0.0f));
    CHECK(loaded[2].channel == 2);
    CHECK(loaded[3].kind == MidiKind::Note && loaded[3].number == 40);
    CHECK(!bindingsFromJson("not json", loaded));
    CHECK(!bindingsFromJson("{\"bindings\": 5}", loaded));
    CHECK(bindingsFromJson("{\"bindings\":[{\"type\":\"cc\",\"channel\":99,\"number\":1,\"target\":\"master/level\"},{\"type\":\"cc\",\"channel\":1,\"number\":300,\"target\":\"master/level\"},{\"type\":\"pitch\",\"channel\":1,\"number\":1,\"target\":\"master/level\"},{\"type\":\"cc\",\"channel\":1,\"number\":1,\"target\":\"master/level\",\"low\":-4,\"high\":9}]}", loaded));
    CHECK(loaded.size() == 1 && near(loaded[0].low, 0.0f) && near(loaded[0].high, 1.0f));
}

void testLearnAndFiles() {
    std::filesystem::path dir = std::filesystem::temp_directory_path() / "nyrexvj_control_test_data";
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::filesystem::create_directories(dir, ec);
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", dir.string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", dir.string().c_str(), 1);
#endif

    Composition comp;
    FakeHost host;
    {
        ControlSystem system(comp, host);
        system.configure(ControlConfig());
        CHECK(!system.oscListening());
        CHECK(!system.midiRunning());
        CHECK(!system.learning());

        system.startLearn(-1, "layer/1/opacity");
        CHECK(system.learning());
        system.injectMidi({0x80, 10, 0});
        system.update(0.016);
        CHECK(system.learning());
        system.injectMidi({0xB3, 21, 64});
        system.update(0.016);
        CHECK(!system.learning());
        CHECK(system.bindings().size() == 1);
        CHECK(system.bindings()[0].kind == MidiKind::ControlChange);
        CHECK(system.bindings()[0].channel == 4 && system.bindings()[0].number == 21);
        CHECK(system.bindings()[0].target == "layer/1/opacity");
        CHECK(near(comp.layers[0].opacity, 1.0f));
        CHECK(system.midiCount() == 2);
        CHECK(system.lastMidi() == "CC 21  ch 4  64");

        system.injectMidi({0xB3, 21, 0});
        system.update(0.016);
        CHECK(near(comp.layers[0].opacity, 0.0f));

        system.startLearn(0, "layer/1/opacity");
        system.injectMidi({0x90, 60, 90});
        system.update(0.016);
        CHECK(system.bindings().size() == 1);
        CHECK(system.bindings()[0].kind == MidiKind::Note && system.bindings()[0].number == 60);

        system.startLearn(-1, "master/level");
        system.cancelLearn();
        CHECK(!system.learning());
        const unsigned long long midiBefore = system.midiCount();
        system.startLearn(0, "layer/1/opacity");
        MidiMessage clock;
        clock.status = 0xF8;
        clock.time = 12.5;
        system.injectMidi(clock);
        system.injectMidi({0xFA, 0, 0});
        system.injectMidi({0xF2, 5, 1});
        system.injectMidi({0xF1, 0x35, 0});
        system.update(0.016);
        CHECK(system.learning());
        system.cancelLearn();
        CHECK(system.midiCount() == midiBefore);
        std::vector<MidiMessage> sync;
        system.takeSyncMessages(sync);
        CHECK(sync.size() == 4);
        if (sync.size() == 4) {
            CHECK(sync[0].status == 0xF8 && near(static_cast<float>(sync[0].time), 12.5f));
            CHECK(sync[1].status == 0xFA);
            CHECK(sync[2].status == 0xF2 && sync[2].data1 == 5 && sync[2].data2 == 1);
            CHECK(sync[3].status == 0xF1 && sync[3].data1 == 0x35);
        }
        std::vector<MidiMessage> again;
        system.takeSyncMessages(again);
        CHECK(again.empty());
        for (int i = 0; i < 20000; ++i) {
            system.injectMidi(clock);
        }
        system.update(0.016);
        std::vector<MidiMessage> flood;
        system.takeSyncMessages(flood);
        CHECK(flood.size() == 8192);
        const unsigned long long beforeFlood = system.midiCount();
        for (int i = 0; i < 40000; ++i) {
            system.injectMidi({0xB0, 98, i % 128});
        }
        system.injectMidi({0xB0, 99, 5});
        system.update(0.016);
        CHECK(system.midiCount() > beforeFlood && system.midiCount() - beforeFlood <= 16384);
        CHECK(system.lastMidi() == "CC 99  ch 1  5");
        system.markDirty();
        system.update(1.0);
    }
    {
        ControlSystem system(comp, host);
        CHECK(system.loadBindings());
        CHECK(system.bindings().size() == 1);
        CHECK(system.bindings()[0].number == 60);
    }

    Settings settings;
    settings.oscEnabled = true;
    settings.oscPort = 12345;
    settings.oscAllowRemote = true;
    settings.midiDevice = "Test Pad";
    CHECK(saveSettings(settings));
    Settings loaded;
    CHECK(loadSettings(loaded));
    CHECK(loaded.oscEnabled && loaded.oscPort == 12345 && loaded.oscAllowRemote && loaded.midiDevice == "Test Pad");
    CHECK(loaded.syncMode == "manual" && loaded.syncLatencyMs == 0.0f && loaded.syncBarAlign && !loaded.djLinkEnabled && loaded.djLinkPlayer == 0 && loaded.ltcDevice.empty() && loaded.cuesEnabled);

    settings.syncMode = "djlink";
    settings.syncLatencyMs = -35.5f;
    settings.syncBarAlign = false;
    settings.djLinkEnabled = true;
    settings.djLinkPlayer = 4;
    settings.ltcDevice = "alsa:ltc";
    settings.cuesEnabled = false;
    CHECK(saveSettings(settings));
    Settings synced;
    CHECK(loadSettings(synced));
    CHECK(synced.syncMode == "djlink" && std::fabs(synced.syncLatencyMs + 35.5f) < 1.0e-4f && !synced.syncBarAlign);
    CHECK(synced.djLinkEnabled && synced.djLinkPlayer == 4 && synced.ltcDevice == "alsa:ltc" && !synced.cuesEnabled);

    settings.syncMode = "nonsense";
    settings.syncLatencyMs = 900.0f;
    settings.djLinkPlayer = 99;
    CHECK(saveSettings(settings));
    Settings clamped;
    CHECK(loadSettings(clamped));
    CHECK(clamped.syncMode == "manual" && clamped.syncLatencyMs == 500.0f && clamped.djLinkPlayer == 6);

    CHECK(loaded.netSyncRole == "off" && loaded.netSyncPort == 9030 && !loaded.netSyncAllowRemote && loaded.netSyncHost == "127.0.0.1" && loaded.netSyncName.empty());
    CHECK(loaded.netSyncFollowControls && loaded.netSyncFollowClips && loaded.netSyncFollowClock);
    Settings network;
    network.syncMode = "network";
    network.netSyncRole = "follower";
    network.netSyncPort = 9100;
    network.netSyncAllowRemote = true;
    network.netSyncHost = "192.168.1.20";
    network.netSyncName = "Stage left";
    network.netSyncFollowControls = false;
    network.netSyncFollowClips = false;
    network.netSyncFollowClock = false;
    CHECK(saveSettings(network));
    Settings networked;
    CHECK(loadSettings(networked));
    CHECK(networked.syncMode == "network" && networked.netSyncRole == "follower" && networked.netSyncPort == 9100 && networked.netSyncAllowRemote);
    CHECK(networked.netSyncHost == "192.168.1.20" && networked.netSyncName == "Stage left");
    CHECK(!networked.netSyncFollowControls && !networked.netSyncFollowClips && !networked.netSyncFollowClock);
    network.netSyncRole = "boss";
    network.netSyncPort = 80;
    network.netSyncHost = std::string(200, 'x');
    network.netSyncName = std::string(200, 'n');
    CHECK(saveSettings(network));
    Settings hostile;
    CHECK(loadSettings(hostile));
    CHECK(hostile.netSyncRole == "off" && hostile.netSyncPort == 1024 && hostile.netSyncHost.size() == 64 && hostile.netSyncName.size() == 60);

    CHECK(!loaded.failoverEnabled && !loaded.failoverAutoTakeover && loaded.failoverHoldOutputs);
    CHECK(loaded.failoverLostAfter == 5.0f && loaded.failoverLeaderPort == 0);
    Settings standby;
    standby.failoverEnabled = true;
    standby.failoverAutoTakeover = true;
    standby.failoverHoldOutputs = false;
    standby.failoverLostAfter = 12.0f;
    standby.failoverLeaderPort = 9200;
    CHECK(saveSettings(standby));
    Settings standbyLoaded;
    CHECK(loadSettings(standbyLoaded));
    CHECK(standbyLoaded.failoverEnabled && standbyLoaded.failoverAutoTakeover && !standbyLoaded.failoverHoldOutputs);
    CHECK(standbyLoaded.failoverLostAfter == 12.0f && standbyLoaded.failoverLeaderPort == 9200);
    standby.failoverLostAfter = 0.5f;
    standby.failoverLeaderPort = 80;
    CHECK(saveSettings(standby));
    Settings tooLow;
    CHECK(loadSettings(tooLow));
    CHECK(tooLow.failoverLostAfter == 3.0f && tooLow.failoverLeaderPort == 0);
    standby.failoverLostAfter = 900.0f;
    standby.failoverLeaderPort = 70000;
    CHECK(saveSettings(standby));
    Settings tooHigh;
    CHECK(loadSettings(tooHigh));
    CHECK(tooHigh.failoverLostAfter == 60.0f && tooHigh.failoverLeaderPort == 0);
}

#ifndef _WIN32
void testUdp() {
    Composition comp;
    comp.deckUsed[1] = true;
    FakeHost host;
    ControlSystem system(comp, host);
    ControlConfig config;
    config.oscEnabled = true;
    int port = 0;
    for (int candidate = 19600; candidate < 19700 && !system.oscListening(); ++candidate) {
        config.oscPort = candidate;
        system.configure(config);
        port = candidate;
    }
    CHECK(system.oscListening());
    CHECK(system.oscPort() == port);

    const auto send = [&](const std::vector<unsigned char>& data) {
        CHECK(UdpSocket::sendLoopback(port, data.data(), static_cast<int>(data.size())));
    };
    send(encodeOscMessage(message("/nyrex/layer/1/opacity", {OscArgument::fromFloat(0.25f)})));
    send(encodeOscBundle({message("/nyrex/master/level", {OscArgument::fromFloat(0.5f)}), message("/nyrex/deck/2"), message("/nyrex/layer/2/bypass", {OscArgument::fromBool(true)}), message("/nyrex/master/blackout"), message("/nyrex/column/4", {OscArgument::fromInt(1)})}));
    const unsigned char garbage[] = {1, 2, 3};
    send(std::vector<unsigned char>(garbage, garbage + 3));
    send(encodeOscMessage(message("/other/thing", {OscArgument::fromFloat(1.0f)})));
    send(encodeOscMessage(message("/nyrex/layer/9/opacity", {OscArgument::fromFloat(1.0f)})));
    send(encodeOscMessage(message("/nyrex/master/level", {OscArgument::fromText("loud")})));

    for (int attempt = 0; attempt < 100 && system.oscCount() < 9; ++attempt) {
        system.update(0.016);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    CHECK(system.oscCount() == 9);
    CHECK(near(comp.layers[0].opacity, 0.25f));
    CHECK(near(comp.master.level, 0.5f));
    CHECK(host.decks.size() == 1 && host.decks[0] == 1);
    CHECK(comp.layers[1].bypass);
    CHECK(host.blackoutOn);
    CHECK(host.columns.size() == 1 && host.columns[0] == 3);

    UdpSocket asker;
    std::string askError;
    for (int candidate = 19800; candidate < 19900 && !asker.isOpen(); ++candidate) {
        asker.open(candidate, false, askError);
    }
    CHECK(asker.isOpen());
    const std::vector<unsigned char> query = encodeOscMessage(message("/nyrex/master/level", {OscArgument::fromText("?")}));
    CHECK(asker.sendTo(0x7f000001u, static_cast<std::uint16_t>(port), query.data(), static_cast<int>(query.size())));
    std::vector<OscMessage> answers;
    for (int attempt = 0; attempt < 100 && answers.empty(); ++attempt) {
        system.update(0.016);
        unsigned char reply[512];
        const int got = asker.receive(reply, static_cast<int>(sizeof(reply)));
        if (got > 0) {
            parseOscPacket(reply, static_cast<size_t>(got), answers);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    CHECK(answers.size() == 1 && answers[0].address == "/nyrex/master/level" && answers[0].arguments.size() == 1 && near(answers[0].arguments[0].number, 0.5f));
    CHECK(near(comp.master.level, 0.5f));

    ControlSystem second(comp, host);
    ControlConfig clash;
    clash.oscEnabled = true;
    clash.oscPort = port;
    second.configure(clash);
    CHECK(second.oscListening() || !second.oscError().empty());

    config.oscEnabled = false;
    system.configure(config);
    CHECK(!system.oscListening());
}

void testOscOutUdp() {
    Composition comp;
    FakeHost host;
    ControlRouter router(comp, host);
    router.set(index("layer/1/opacity"), 0.6f, false);

    UdpSocket listener;
    std::string error;
    int port = 0;
    for (int candidate = 19700; candidate < 19800 && !listener.isOpen(); ++candidate) {
        if (listener.open(candidate, false, error)) {
            port = candidate;
        }
    }
    CHECK(listener.isOpen());

    OscOutConfig config;
    config.enabled = true;
    config.host = "localhost";
    config.port = port;
    config.rate = 120;
    config.version = "1.2.3";
    config.params = {{"opa", "layer/1/opacity"}};
    OscSender sender;
    sender.configure(config);
    CHECK(sender.sending());
    CHECK(sender.error().empty());

    OscOutFrame frame;
    frame.bpm = 140.0f;
    frame.audio.bass = 0.5f;
    std::vector<OscMessage> all;
    for (int step = 0; step < 6; ++step) {
        frame.beat = 1.0 + step * 0.4;
        sender.update(0.01, frame, router);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        unsigned char buffer[2048];
        for (int n = listener.receive(buffer, sizeof(buffer)); n > 0; n = listener.receive(buffer, sizeof(buffer))) {
            std::vector<OscMessage> decoded;
            CHECK(parseOscPacket(buffer, static_cast<size_t>(n), decoded));
            all.insert(all.end(), decoded.begin(), decoded.end());
        }
    }
    CHECK(sender.packets() >= 3);
    CHECK(find(all, "/nyrex/out/hello") != nullptr);
    const OscMessage* audio = find(all, "/nyrex/out/audio");
    CHECK(audio != nullptr && audio->arguments.size() == 5 && near(audio->arguments[0].number, 0.5f));
    const OscMessage* clock = find(all, "/nyrex/out/clock");
    CHECK(clock != nullptr && clock->arguments.size() == 3 && near(clock->arguments[0].number, 140.0f));
    const OscMessage* opa = find(all, "/nyrex/out/param/opa");
    CHECK(opa != nullptr && opa->arguments.size() == 1 && near(opa->arguments[0].number, 0.6f));
    CHECK(find(all, "/nyrex/out/beat") != nullptr);

    config.enabled = false;
    sender.configure(config);
    CHECK(!sender.sending());
    bool bye = false;
    for (int attempt = 0; attempt < 20 && !bye; ++attempt) {
        unsigned char buffer[2048];
        const int n = listener.receive(buffer, sizeof(buffer));
        if (n > 0) {
            std::vector<OscMessage> decoded;
            parseOscPacket(buffer, static_cast<size_t>(n), decoded);
            bye = find(decoded, "/nyrex/out/bye") != nullptr;
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }
    CHECK(bye);

    OscOutConfig bad;
    bad.enabled = true;
    bad.host = "not-an-address";
    OscSender broken;
    broken.configure(bad);
    CHECK(!broken.sending());
    CHECK(!broken.error().empty());
    bad.host = "127.0.0.1";
    bad.port = 0;
    broken.configure(bad);
    CHECK(!broken.sending());
    CHECK(!broken.error().empty());
}

void testPongUdp() {
    Composition comp;
    FakeHost host;
    ControlRouter router(comp, host);

    UdpSocket listener;
    std::string error;
    int port = 0;
    for (int candidate = 19800; candidate < 19900 && !listener.isOpen(); ++candidate) {
        if (listener.open(candidate, false, error)) {
            port = candidate;
        }
    }
    CHECK(listener.isOpen());

    OscOutConfig config;
    config.enabled = true;
    config.host = "localhost";
    config.port = port;
    config.rate = 10;
    OscSender sender;
    sender.configure(config);
    CHECK(sender.sending());

    OscOutFrame frame;
    sender.update(0.001, frame, router);
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    unsigned char buffer[2048];
    for (int n = listener.receive(buffer, sizeof(buffer)); n > 0; n = listener.receive(buffer, sizeof(buffer))) {
    }

    for (int i = 1; i <= 12; ++i) {
        sender.queuePong(i);
    }
    sender.update(0.0001, frame, router);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    std::vector<int> ids;
    for (int n = listener.receive(buffer, sizeof(buffer)); n > 0; n = listener.receive(buffer, sizeof(buffer))) {
        std::vector<OscMessage> decoded;
        CHECK(parseOscPacket(buffer, static_cast<size_t>(n), decoded));
        for (const OscMessage& item : decoded) {
            if (item.address == "/nyrex/out/pong" && item.arguments.size() == 1) {
                ids.push_back(static_cast<int>(item.arguments[0].number));
            }
        }
    }
    CHECK(ids.size() == 8);
    CHECK(!ids.empty() && ids.front() == 1 && ids.back() == 8);

    sender.update(0.0001, frame, router);
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    int again = 0;
    for (int n = listener.receive(buffer, sizeof(buffer)); n > 0; n = listener.receive(buffer, sizeof(buffer))) {
        std::vector<OscMessage> decoded;
        parseOscPacket(buffer, static_cast<size_t>(n), decoded);
        again += find(decoded, "/nyrex/out/pong") != nullptr ? 1 : 0;
    }
    CHECK(again == 0);

    sender.update(2.5, frame, router);
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    for (int n = listener.receive(buffer, sizeof(buffer)); n > 0; n = listener.receive(buffer, sizeof(buffer))) {
    }
    sender.queuePong(31);
    sender.queuePong(32);
    sender.update(2.5, frame, router);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    bool helloSeen = false;
    std::vector<int> withHello;
    for (int n = listener.receive(buffer, sizeof(buffer)); n > 0; n = listener.receive(buffer, sizeof(buffer))) {
        std::vector<OscMessage> decoded;
        CHECK(parseOscPacket(buffer, static_cast<size_t>(n), decoded));
        for (const OscMessage& item : decoded) {
            helloSeen = helloSeen || item.address == "/nyrex/out/hello";
            if (item.address == "/nyrex/out/pong" && item.arguments.size() == 1) {
                withHello.push_back(static_cast<int>(item.arguments[0].number));
            }
        }
    }
    CHECK(helloSeen);
    CHECK(withHello.size() == 2 && withHello[0] == 31 && withHello[1] == 32);

    sender.queuePong(99);
    config.enabled = false;
    sender.configure(config);
    config.enabled = true;
    sender.configure(config);
    sender.update(0.0001, frame, router);
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    int stale = 0;
    for (int n = listener.receive(buffer, sizeof(buffer)); n > 0; n = listener.receive(buffer, sizeof(buffer))) {
        std::vector<OscMessage> decoded;
        parseOscPacket(buffer, static_cast<size_t>(n), decoded);
        for (const OscMessage& item : decoded) {
            if (item.address == "/nyrex/out/pong") {
                ++stale;
            }
        }
    }
    CHECK(stale == 0);
}
#endif

}

void testSelectedLayerTargets() {
    Composition comp;
    FakeHost host;
    ControlRouter router(comp, host);
    CHECK(index("selected/opacity") >= 0 && index("selected/fx/2/param/3") >= 0 && index("selected/clip/4") >= 0);
    host.selected = 2;
    CHECK(router.set(index("selected/opacity"), 0.25f, false));
    CHECK(near(comp.layers[2].opacity, 0.25f) && near(comp.layers[0].opacity, 1.0f));
    host.selected = 1;
    router.set(index("selected/opacity"), 0.75f, false);
    CHECK(near(comp.layers[1].opacity, 0.75f) && near(comp.layers[2].opacity, 0.25f));
    CHECK(near(router.value(index("selected/opacity")), 0.75f));
    router.set(index("selected/clip/4"), 1.0f, false);
    CHECK(!host.clips.empty() && host.clips.back() == std::make_pair(1, 3));
    router.set(index("selected/fx/1/opacity"), 0.4f, false);
    CHECK(near(comp.layers[1].fx[0].opacity, 0.4f));
    host.selected = 99;
    router.set(index("selected/opacity"), 0.5f, false);
    CHECK(near(comp.layers[kLayerCount - 1].opacity, 0.5f));
    CHECK(controlTargets()[static_cast<size_t>(index("selected/opacity"))].layer == kSelectedLayerTarget);
    host.selected = 2;
    router.set(index("layer/1/cue/3"), 1.0f, false);
    router.set(index("selected/cue/8"), 1.0f, false);
    CHECK(host.cues.size() == 2 && host.cues[0] == std::make_pair(0, 2) && host.cues[1] == std::make_pair(2, 7));
    CHECK(index("layer/4/cue/9") < 0);
    router.set(index("layer/3/random-jump"), 1.0f, false);
    router.set(index("layer/5/random-jump-beat"), 1.0f, false);
    router.set(index("selected/random-jump"), 1.0f, false);
    router.set(index("layer/4/continue"), 1.0f, false);
    router.set(index("selected/continue"), 1.0f, false);
    CHECK(host.continued.size() == 2 && host.continued[0] == 3 && host.continued[1] == 2);
    float textValue = -1.0f;
    const ControlTarget& transitionTarget = controlTargets()[static_cast<size_t>(index("layer/1/transition-time"))];
    CHECK(textControlValue(transitionTarget, "5s", textValue) && near(textValue, 0.5f));
    CHECK(textControlValue(transitionTarget, "1200 ms", textValue) && near(textValue, 0.12f));
    CHECK(textControlValue(transitionTarget, "40%", textValue) && near(textValue, 0.4f));
    CHECK(textControlValue(transitionTarget, "99s", textValue) && near(textValue, 1.0f));
    CHECK(!textControlValue(transitionTarget, "5kg", textValue));
    CHECK(!textControlValue(transitionTarget, "abc", textValue));
    const ControlTarget& opacityTarget = controlTargets()[static_cast<size_t>(index("layer/1/opacity"))];
    CHECK(!textControlValue(opacityTarget, "5s", textValue));
    CHECK(textControlValue(opacityTarget, "0.25", textValue) && near(textValue, 0.25f));
    CHECK(textControlValue(controlTargets()[static_cast<size_t>(index("layer/1/bypass"))], "on", textValue) && textValue == 1.0f);
    CHECK(host.jumps.size() == 3 && host.jumps[0] == std::make_pair(2, false) && host.jumps[1] == std::make_pair(4, true) && host.jumps[2] == std::make_pair(2, false));
}

void testMidiModes() {
    Composition comp;
    comp.layers[0].setCell(2, 0);
    FakeHost host;
    ControlRouter router(comp, host);
    MidiState state;
    std::vector<MidiBinding> bindings(1);
    bindings[0].kind = MidiKind::Note;
    bindings[0].number = 40;
    bindings[0].target = "layer/1/opacity";
    bindings[0].mode = MidiMode::Toggle;
    applyMidi(bindings, decodeMidi({0x90, 40, 100}), router, &state);
    CHECK(near(comp.layers[0].opacity, 1.0f));
    applyMidi(bindings, decodeMidi({0x80, 40, 0}), router, &state);
    applyMidi(bindings, decodeMidi({0x90, 40, 100}), router, &state);
    CHECK(near(comp.layers[0].opacity, 0.0f));

    bindings[0].mode = MidiMode::Value;
    bindings[0].fixed = 0.3f;
    applyMidi(bindings, decodeMidi({0x80, 40, 0}), router, &state);
    applyMidi(bindings, decodeMidi({0x90, 40, 20}), router, &state);
    CHECK(near(comp.layers[0].opacity, 0.3f));

    bindings[0].mode = MidiMode::Hold;
    bindings[0].low = 0.1f;
    bindings[0].high = 0.9f;
    applyMidi(bindings, decodeMidi({0x80, 40, 0}), router, &state);
    applyMidi(bindings, decodeMidi({0x90, 40, 1}), router, &state);
    CHECK(near(comp.layers[0].opacity, 0.9f));
    applyMidi(bindings, decodeMidi({0x80, 40, 0}), router, &state);
    CHECK(near(comp.layers[0].opacity, 0.1f));

    bindings[0].mode = MidiMode::Auto;
    bindings[0].low = 0.0f;
    bindings[0].high = 1.0f;
    bindings[0].velocity = false;
    applyMidi(bindings, decodeMidi({0x90, 40, 10}), router, &state);
    CHECK(near(comp.layers[0].opacity, 1.0f));

    std::vector<MidiBinding> knob(1);
    knob[0].kind = MidiKind::ControlChange;
    knob[0].number = 21;
    knob[0].target = "layer/2/opacity";
    knob[0].mode = MidiMode::Relative;
    knob[0].step = 0.1f;
    comp.layers[1].opacity = 0.5f;
    applyMidi(knob, decodeMidi({0xB0, 21, 2}), router, &state);
    CHECK(near(comp.layers[1].opacity, 0.7f));
    applyMidi(knob, decodeMidi({0xB0, 21, 127}), router, &state);
    CHECK(near(comp.layers[1].opacity, 0.6f));
    CHECK(relativeSteps(64) == 0 && relativeSteps(1) == 1 && relativeSteps(120) == -8);

    std::vector<MidiBinding> cycle(1);
    cycle[0].kind = MidiKind::Note;
    cycle[0].number = 50;
    cycle[0].mode = MidiMode::Cycle;
    cycle[0].options = {"layer/1/clip/1", "layer/1/clip/2", "layer/1/clip/3"};
    host.clips.clear();
    MidiState cycleState;
    for (int i = 0; i < 4; ++i) {
        applyMidi(cycle, decodeMidi({0x90, 50, 100}), router, &cycleState);
        applyMidi(cycle, decodeMidi({0x80, 50, 0}), router, &cycleState);
    }
    CHECK(host.clips.size() == 4 && host.clips[0].second == 1 && host.clips[1].second == 2 && host.clips[2].second == 0 && host.clips[3].second == 1);

    const std::string text = bindingsToJson(cycle);
    std::vector<MidiBinding> back;
    CHECK(bindingsFromJson(text, back) && back.size() == 1 && back[0].mode == MidiMode::Cycle && back[0].options.size() == 3);
    knob[0].colorEmpty = 3;
    knob[0].colorOn = 21;
    CHECK(bindingsFromJson(bindingsToJson(knob), back) && back[0].mode == MidiMode::Relative && near(back[0].step, 0.1f) && back[0].colorEmpty == 3 && back[0].colorOn == 21);

    std::vector<MidiBinding> pads(2);
    pads[0].kind = MidiKind::Note;
    pads[0].number = 60;
    pads[0].target = "layer/1/clip/3";
    pads[0].colorEmpty = 0;
    pads[0].colorOff = 5;
    pads[0].colorOn = 21;
    pads[1] = pads[0];
    pads[1].number = 61;
    pads[1].target = "layer/1/clip/4";
    MidiFeedback feedback;
    std::vector<MidiMessage> out;
    feedback.compute(pads, router, out);
    CHECK(out.size() == 2 && out[0].data1 == 60 && out[0].data2 == 5 && out[1].data1 == 61 && out[1].data2 == 0);
    comp.layers[0].activeColumn = 2;
    out.clear();
    feedback.compute(pads, router, out);
    CHECK(out.size() == 1 && out[0].data2 == 21);
}

void testKeyMap() {
    Composition comp;
    FakeHost host;
    ControlRouter router(comp, host);
    std::vector<KeyBinding> keys(4);
    keys[0].key = "A";
    keys[0].target = "layer/1/opacity";
    keys[0].mode = KeyMode::Hold;
    keys[0].low = 0.2f;
    keys[0].high = 0.8f;
    keys[1].key = "B";
    keys[1].target = "layer/2/clip/3";
    keys[2].key = "C";
    keys[2].target = "layer/3/opacity";
    keys[2].mode = KeyMode::MouseX;
    keys[3].key = "D";
    keys[3].target = "layer/4/bypass";
    keys[3].mode = KeyMode::Toggle;
    KeyMapper mapper;
    std::vector<KeyEvent> events(4);
    events[0].pressed = true;
    events[1].pressed = true;
    events[2].held = true;
    events[2].axisX = 0.25f;
    events[3].pressed = true;
    mapper.apply(keys, events, router);
    CHECK(near(comp.layers[0].opacity, 0.8f));
    CHECK(!host.clips.empty() && host.clips.back() == std::make_pair(1, 2));
    CHECK(near(comp.layers[2].opacity, 0.25f));
    CHECK(comp.layers[3].bypass);
    events = std::vector<KeyEvent>(4);
    events[0].released = true;
    events[3].pressed = true;
    mapper.apply(keys, events, router);
    CHECK(near(comp.layers[0].opacity, 0.2f) && !comp.layers[3].bypass);
    comp.layers[0].opacity = 0.9f;
    events = std::vector<KeyEvent>(4);
    events[0].released = true;
    mapper.apply(keys, events, router);
    CHECK(near(comp.layers[0].opacity, 0.9f));
    events[0] = KeyEvent{};
    events[0].pressed = true;
    mapper.apply(keys, events, router);
    CHECK(near(comp.layers[0].opacity, 0.8f));
    events[0] = KeyEvent{};
    mapper.apply(keys, events, router);
    CHECK(near(comp.layers[0].opacity, 0.8f));
    events[0].released = true;
    mapper.apply(keys, events, router);
    CHECK(near(comp.layers[0].opacity, 0.2f));
    keys[1].ctrl = true;
    const std::vector<KeyBinding> back = keyBindingsFromJson(keyBindingsToJson(keys));
    CHECK(back == keys);
    CHECK(keyBindingsFromJson("[{\"key\":\"\",\"target\":\"x\"},{\"key\":\"Q\"},7]").empty());
}

void testArtPollReply() {
    const std::uint8_t poll[14] = {'A', 'r', 't', '-', 'N', 'e', 't', 0, 0x00, 0x20, 0, 14, 0, 0};
    CHECK(isArtPoll(poll, sizeof(poll)));
    CHECK(!isArtPoll(poll, 10));
    const std::vector<std::uint8_t> reply = buildArtPollReply(0xC0A80105u, "NyrexVJ", "NyrexVJ DMX input", {0x123});
    ArtNodeInfo node;
    CHECK(parseArtPollReply(reply.data(), reply.size(), node));
    CHECK(node.ip == "192.168.1.5" && node.shortName == "NyrexVJ" && node.longName == "NyrexVJ DMX input");
    CHECK(node.outputs.size() == 1 && node.outputs[0] == 0x123 && node.inputs.empty());
    const auto replies = buildArtPollReplies(1u, "a", "b", {0x20, 0x0F, 3, 1, 2, 0, 0x11, 3});
    CHECK(replies.size() == 4);
    std::vector<int> announced;
    int page = 0;
    for (const std::vector<std::uint8_t>& one : replies) {
        CHECK(one[211] == ++page);
        CHECK(parseArtPollReply(one.data(), one.size(), node));
        announced.insert(announced.end(), node.outputs.begin(), node.outputs.end());
    }
    CHECK(announced == std::vector<int>({0, 1, 2, 3, 0x0F, 0x11, 0x20}));
    CHECK(buildArtPollReplies(1u, "a", "b", {}).size() == 1);
}

void testControllerProfilesAndSelect() {
    for (const std::string& name : builtinControllerProfiles()) {
        std::vector<MidiBinding> made;
        CHECK(builtinControllerProfile(name, made));
        CHECK(!made.empty());
        std::set<std::string> keys;
        for (const MidiBinding& binding : made) {
            CHECK(index(binding.target) >= 0);
            CHECK(binding.channel >= 1 && binding.channel <= 16 && binding.number >= 0 && binding.number <= 127);
            const std::string key = std::to_string(static_cast<int>(binding.kind)) + "/" + std::to_string(binding.channel) + "/" + std::to_string(binding.number);
            CHECK(keys.insert(key).second);
        }
        const std::string json = profileToJson("Test", made);
        std::vector<MidiBinding> back;
        std::string error;
        CHECK(profileFromJson(json, back, error));
        CHECK(back.size() == made.size());
    }
    std::vector<MidiBinding> none;
    CHECK(!builtinControllerProfile("Unknown", none));

    Composition comp;
    comp.columnCount = 8;
    FakeHost host;
    ControlRouter router(comp, host);
    const int select = index("layer/2/clip-select");
    CHECK(select >= 0);
    CHECK(router.set(select, 3.0f / 127.0f, false));
    CHECK(host.clips.size() == 1 && host.clips[0] == std::make_pair(1, 3));
    CHECK(router.set(select, 3.2f / 127.0f, false));
    CHECK(host.clips.size() == 1);
    CHECK(router.set(select, 100.0f / 127.0f, false));
    CHECK(host.clips.size() == 1);
    CHECK(router.set(select, 0.0f, false));
    CHECK(host.clips.size() == 2 && host.clips[1] == std::make_pair(1, 0));
    const int columns = index("column-select");
    CHECK(columns >= 0);
    CHECK(router.set(columns, 5.0f / 127.0f, false));
    CHECK(host.columns.size() == 1 && host.columns[0] == 5);
    host.selected = 3;
    CHECK(router.set(index("selected/clip-select"), 2.0f / 127.0f, false));
    CHECK(host.clips.size() == 3 && host.clips[2] == std::make_pair(3, 2));
}

void testOscColour() {
    OscMessage message;
    message.address = "/nyrex/layer/1/colorA";
    message.arguments.push_back(OscArgument::fromColor(1.0f, 0.5f, 0.0f, 1.0f));
    const std::vector<unsigned char> data = encodeOscMessage(message);
    std::vector<OscMessage> parsed;
    CHECK(parseOscPacket(data.data(), data.size(), parsed));
    CHECK(parsed.size() == 1 && parsed[0].arguments.size() == 1);
    CHECK(parsed[0].arguments[0].type == OscArgument::Type::Color);
    CHECK(near(parsed[0].arguments[0].rgba[0], 1.0f) && std::fabs(parsed[0].arguments[0].rgba[1] - 0.5f) < 0.01f && near(parsed[0].arguments[0].rgba[2], 0.0f));
    CHECK(describeOsc(parsed[0]).find("rgba(") != std::string::npos);
}

void testTwitchChat() {
    TwitchLine line;
    CHECK(parseTwitchPrivmsg(":fox!fox@fox.tmi.twitch.tv PRIVMSG #nyrex :!strobe now", line));
    CHECK(line.user == "fox");
    CHECK(line.text == "!strobe now");
    CHECK(parseTwitchPrivmsg("@badge-info=;color=#FF0000 :wolf!wolf@wolf.tmi.twitch.tv PRIVMSG #nyrex :hello there\r", line));
    CHECK(line.user == "wolf");
    CHECK(line.text == "hello there");
    CHECK(!parseTwitchPrivmsg(":tmi.twitch.tv 001 justinfan1 :Welcome", line));
    CHECK(!parseTwitchPrivmsg("PING :tmi.twitch.tv", line));
    CHECK(!parseTwitchPrivmsg(std::string(5000, 'x'), line));
    CHECK(twitchChatCommand("!Strobe now") == "strobe");
    CHECK(twitchChatCommand("!next_clip") == "next_clip");
    CHECK(twitchChatCommand("strobe").empty());
    CHECK(twitchChatCommand("!").empty());
    CHECK(twitchChatCommand("!bad-name").empty());
    CHECK(normalizeTwitchCommand("!Strobe") == "strobe");
    CHECK(normalizeTwitchCommand("two words").empty());
    CHECK(validTwitchChannel("nyrexfur"));
    CHECK(validTwitchChannel("Nyrex_Fur"));
    CHECK(!validTwitchChannel("ab"));
    CHECK(!validTwitchChannel("bad channel"));
    CHECK(!validTwitchChannel("#nyrex"));

    TcpListener server;
    std::string error;
    int port = 0;
    for (int candidate = 47110; candidate < 47140 && !server.isOpen(); ++candidate) {
        if (server.open(candidate, false, error)) {
            port = candidate;
        }
    }
    CHECK(server.isOpen());
    if (!server.isOpen()) {
        return;
    }
    TwitchChat chat;
    chat.configure(true, "NyrexFur", "127.0.0.1", port);
    std::unique_ptr<TcpConnection> client;
    for (int i = 0; i < 100 && !client; ++i) {
        client = server.accept();
        if (!client) {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
    }
    CHECK(client != nullptr);
    if (!client) {
        return;
    }
    std::string received;
    char buffer[512];
    for (int i = 0; i < 100 && received.find("JOIN #nyrexfur\r\n") == std::string::npos; ++i) {
        const int got = client->receive(buffer, sizeof(buffer));
        if (got > 0) {
            received.append(buffer, static_cast<size_t>(got));
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
    }
    CHECK(received.find("NICK justinfan") != std::string::npos);
    CHECK(received.find("JOIN #nyrexfur\r\n") != std::string::npos);
    CHECK(received.find("PASS") == std::string::npos);
    const std::string script = "PING :tmi.twitch.tv\r\n:fox!fox@fox.tmi.twitch.tv PRIVMSG #nyrexfur :!strobe\r\n:wolf!wolf@wolf.tmi.twitch.tv PRIVMSG #nyrexfur :just talking\r\n";
    client->send(script.data(), static_cast<int>(script.size()));
    std::vector<TwitchLine> lines;
    for (int i = 0; i < 150 && lines.size() < 2; ++i) {
        chat.take(lines);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    CHECK(lines.size() == 2);
    if (lines.size() == 2) {
        CHECK(lines[0].user == "fox" && lines[0].text == "!strobe");
        CHECK(lines[1].user == "wolf" && lines[1].text == "just talking");
    }
    std::string pong;
    for (int i = 0; i < 100 && pong.find("PONG :tmi.twitch.tv") == std::string::npos; ++i) {
        const int got = client->receive(buffer, sizeof(buffer));
        if (got > 0) {
            pong.append(buffer, static_cast<size_t>(got));
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
    }
    CHECK(pong.find("PONG :tmi.twitch.tv") != std::string::npos);
    CHECK(chat.connected());
    CHECK(chat.status() == "Connected to #nyrexfur");
    chat.configure(false, "");
    CHECK(!chat.connected());
    CHECK(chat.status() == "Off");
    TwitchChat invalid;
    invalid.configure(true, "bad channel");
    CHECK(invalid.status() == "The channel name is not valid");
}

void testControlPages() {
    Composition comp;
    FakeHost host;
    ControlRouter router(comp, host);
    host.midiPage = 1;
    std::vector<MidiBinding> bindings;
    MidiBinding first;
    first.number = 20;
    first.target = "layer/1/opacity";
    first.page = 1;
    bindings.push_back(first);
    MidiBinding second = first;
    second.target = "layer/2/opacity";
    second.page = 2;
    bindings.push_back(second);
    MidiBinding always;
    always.kind = MidiKind::Note;
    always.number = 60;
    always.target = "midi-page/next";
    bindings.push_back(always);
    CHECK(applyMidi(bindings, decodeMidi({0xB0, 20, 0}), router, nullptr, router.page(false)));
    CHECK(near(comp.layers[0].opacity, 0.0f) && near(comp.layers[1].opacity, 1.0f));
    CHECK(applyMidi(bindings, decodeMidi({0x90, 60, 100}), router, nullptr, router.page(false)));
    CHECK(host.midiPage == 2);
    CHECK(applyMidi(bindings, decodeMidi({0xB0, 20, 0}), router, nullptr, router.page(false)));
    CHECK(near(comp.layers[1].opacity, 0.0f));
    comp.layers[0].opacity = 0.5f;
    CHECK(applyMidi(bindings, decodeMidi({0xB0, 20, 127}), router, nullptr, router.page(false)));
    CHECK(near(comp.layers[0].opacity, 0.5f));
    CHECK(applyMidi(bindings, decodeMidi({0xB0, 20, 127}), router, nullptr, 0));
    CHECK(near(comp.layers[0].opacity, 1.0f));
    CHECK(router.lit(index("midi-page/2")) && !router.lit(index("midi-page/1")) && !router.lit(index("key-page/2")) && router.lit(index("key-page/1")));
    router.set(index("midi-page/previous"), 1.0f, false);
    CHECK(host.midiPage == 1);
    router.set(index("midi-page/previous"), 0.0f, false);
    router.set(index("midi-page/previous"), 1.0f, false);
    CHECK(host.midiPage == kControlPages);
    router.set(index("key-page/5"), 1.0f, false);
    CHECK(host.keyPage == 5 && host.midiPage == kControlPages);
    router.set(index("key-page/next"), 1.0f, false);
    CHECK(host.keyPage == 6);
    CHECK(index("midi-page/9") < 0 && index("key-page/8") >= 0);
    CHECK(bindingOnPage(0, 3) && bindingOnPage(3, 3) && !bindingOnPage(2, 3) && bindingOnPage(2, 0));
    CHECK(near(shapeMidiValue(0.5f, 1.0f), 0.5f) && near(shapeMidiValue(0.5f, 2.0f), 0.25f) && near(shapeMidiValue(0.25f, 0.5f), 0.5f));
    CHECK(near(shapeMidiValue(1.0f, 3.0f), 1.0f) && near(shapeMidiValue(0.0f, 3.0f), 0.0f) && near(shapeMidiValue(2.0f, 2.0f), 1.0f) && near(shapeMidiValue(0.5f, 0.0f), 0.5f));
    {
        std::vector<MidiBinding> curved(1);
        curved[0].number = 30;
        curved[0].target = "layer/3/opacity";
        curved[0].curve = 2.0f;
        CHECK(applyMidi(curved, decodeMidi({0xB0, 30, 64}), router));
        CHECK(std::fabs(comp.layers[2].opacity - std::pow(64.0f / 127.0f, 2.0f)) < 1e-3f);
        std::vector<MidiBinding> curvedBack;
        CHECK(bindingsFromJson(bindingsToJson(curved), curvedBack) && near(curvedBack[0].curve, 2.0f));
        curved[0].curve = 1.0f;
        CHECK(bindingsToJson(curved).find("curve") == std::string::npos);
    }
    std::vector<MidiBinding> loaded;
    CHECK(bindingsFromJson(bindingsToJson(bindings), loaded) && loaded.size() == 3 && loaded[0].page == 1 && loaded[1].page == 2 && loaded[2].page == 0);
    CHECK(bindingsToJson({always}).find("\"page\"") == std::string::npos);
    std::vector<KeyBinding> keys(2);
    keys[0].key = "A";
    keys[0].target = "layer/1/opacity";
    keys[0].page = 3;
    keys[1].key = "B";
    keys[1].target = "layer/1/opacity";
    const std::vector<KeyBinding> keysBack = keyBindingsFromJson(keyBindingsToJson(keys));
    CHECK(keysBack.size() == 2 && keysBack[0].page == 3 && keysBack[1].page == 0);
    MidiFeedback feedback;
    std::vector<MidiMessage> lights;
    std::vector<MidiBinding> pads(2);
    pads[0].kind = MidiKind::Note;
    pads[0].number = 70;
    pads[0].target = "master/blackout";
    pads[0].page = 1;
    pads[1] = pads[0];
    pads[1].target = "layer/1/bypass";
    pads[1].page = 2;
    host.blackoutOn = true;
    feedback.compute(pads, router, lights, {true, 2});
    CHECK(lights.size() == 1 && lights[0].data2 == pads[1].colorOff);
    lights.clear();
    MidiFeedback fresh;
    fresh.compute(pads, router, lights, {true, 1});
    CHECK(lights.size() == 1 && lights[0].data2 == pads[0].colorOn);
}

void testOscQuery() {
    HttpRequestLine line;
    CHECK(parseHttpRequestLine("GET /nyrex/layer/1?VALUE HTTP/1.1\r\nHost: x\r\n\r\n", line));
    CHECK(line.method == "GET" && line.path == "/nyrex/layer/1" && line.query == "VALUE");
    CHECK(parseHttpRequestLine("GET /nyrex/layer%2F1/ HTTP/1.0\r\n\r\n", line) && line.path == "/nyrex/layer/1");
    CHECK(!parseHttpRequestLine("garbage", line) && !parseHttpRequestLine("GET nyrex HTTP/1.1\r\n", line));
    std::vector<ControlTarget> targets(3);
    targets[0].id = "layer/1/opacity";
    targets[0].kind = ControlKind::Continuous;
    targets[1].id = "layer/1/bypass";
    targets[1].kind = ControlKind::Toggle;
    targets[2].id = "master/tap";
    targets[2].kind = ControlKind::Trigger;
    bool found = false;
    const std::string tree = oscQueryTree(targets, "/", [](int index) { return index == 0 ? 0.25f : 0.0f; }, [](const ControlTarget& target) { return "Label " + target.id; }, found);
    const nlohmann::json doc = nlohmann::json::parse(tree);
    CHECK(found && doc["FULL_PATH"] == "/");
    const nlohmann::json& opacity = doc["CONTENTS"]["nyrex"]["CONTENTS"]["layer"]["CONTENTS"]["1"]["CONTENTS"]["opacity"];
    CHECK(opacity["FULL_PATH"] == "/nyrex/layer/1/opacity" && opacity["TYPE"] == "f" && opacity["ACCESS"] == 3);
    CHECK(near(opacity["VALUE"][0].get<float>(), 0.25f) && opacity["DESCRIPTION"] == "Label layer/1/opacity");
    CHECK(doc["CONTENTS"]["nyrex"]["CONTENTS"]["master"]["CONTENTS"]["tap"]["CLIPMODE"] == "both");
    const std::string sub = oscQueryTree(targets, "/nyrex/layer/1", nullptr, nullptr, found);
    CHECK(found && nlohmann::json::parse(sub)["CONTENTS"].size() == 2);
    oscQueryTree(targets, "/nyrex/nothing", nullptr, nullptr, found);
    CHECK(!found);
    const nlohmann::json info = nlohmann::json::parse(oscQueryHostInfo("NyrexVJ", 9010));
    CHECK(info["OSC_PORT"] == 9010 && info["OSC_TRANSPORT"] == "UDP");
    CHECK(oscQueryTree(controlTargets(), "/", nullptr, nullptr, found).size() > 1000);

    OscQueryServer server;
    std::string error;
    int port = 0;
    for (int candidate = 47150; candidate < 47180 && !server.running(); ++candidate) {
        if (server.start(candidate, false, error)) {
            port = candidate;
        }
    }
    CHECK(server.running());
    if (!server.running()) {
        return;
    }
    const auto ask = [&](const std::string& request) {
        std::string connectError;
        std::unique_ptr<TcpConnection> client = tcpConnectLoopback(port, connectError);
        if (!client) {
            return std::string();
        }
        client->send(request.data(), static_cast<int>(request.size()));
        std::string reply;
        char buffer[4096];
        for (int i = 0; i < 300; ++i) {
            server.service([&](const HttpRequestLine& r, int& status) {
                if (r.query == "HOST_INFO") {
                    return oscQueryHostInfo("NyrexVJ", 9010);
                }
                bool ok = false;
                std::string body = oscQueryTree(targets, r.path, nullptr, nullptr, ok);
                if (!ok) {
                    status = 404;
                }
                return body;
            });
            const int got = client->receive(buffer, sizeof(buffer));
            if (got > 0) {
                reply.append(buffer, static_cast<size_t>(got));
            } else if (got < 0) {
                break;
            } else {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        }
        return reply;
    };
    const std::string hostInfo = ask("GET /?HOST_INFO HTTP/1.1\r\nHost: localhost\r\n\r\n");
    CHECK(hostInfo.rfind("HTTP/1.1 200 OK", 0) == 0 && hostInfo.find("\"OSC_PORT\":9010") != std::string::npos);
    const std::string missing = ask("GET /nyrex/none HTTP/1.1\r\n\r\n");
    CHECK(missing.rfind("HTTP/1.1 404", 0) == 0);
    const std::string posted = ask("POST / HTTP/1.1\r\n\r\n");
    CHECK(posted.rfind("HTTP/1.1 405", 0) == 0);
    const std::string full = ask("GET / HTTP/1.1\r\n\r\n");
    const size_t bodyAt = full.find("\r\n\r\n");
    CHECK(bodyAt != std::string::npos && nlohmann::json::parse(full.substr(bodyAt + 4), nullptr, false).is_object());
    CHECK(server.answered() == 4);
}

int main() {
    testTransformTargets();
    testTransformEffectTargets();
    testCentredKnob();
    testSourceTargets();
    testOscQuery();
    testControlPages();
    testTwitchChat();
    testOscParser();
    testTargets();
    testEffectOpacityTarget();
    testSoundTargets();
    testRouter();
    testSelectedLayerTargets();
    testMidiModes();
    testKeyMap();
    testArtPollReply();
    testControllerProfilesAndSelect();
    testOscColour();
    testRouterValues();
    testOscOutCompose();
    testOscOutSettings();
    testPing();
    testPongCompose();
    testMidi();
    testLearnAndFiles();
#ifndef _WIN32
    testUdp();
    testOscOutUdp();
    testPongUdp();
#endif
    return testing::finish();
}
