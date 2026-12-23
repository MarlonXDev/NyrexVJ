#include "check.hpp"

#include "control/control_system.hpp"
#include "control/dmx_map.hpp"
#include "core/log.hpp"
#include "core/settings.hpp"
#include "core/stage.hpp"

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace nvj;
namespace fs = std::filesystem;

class FakeHost final : public ControlHost {
public:
    void triggerClip(int, int) override {}
    void triggerColumn(int) override {}
    void clearLayer(int) override {}
    void switchDeck(int) override {}
    void tap() override { ++taps; }
    void resync() override {}
    bool blackout() const override { return false; }
    void setBlackout(bool) override {}
    int taps = 0;
};

bool near(float a, float b) {
    return std::fabs(a - b) < 0.002f;
}

void useDataDir(const std::string& name) {
    const fs::path dir = fs::temp_directory_path() / name;
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", dir.string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", dir.string().c_str(), 1);
#endif
}

std::string readFile(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

void writeFile(const fs::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << text;
}

std::vector<std::uint8_t> packet(int universe, int sequence, const std::vector<std::uint8_t>& channels) {
    return artnetDmxPacket(universe, static_cast<std::uint8_t>(sequence), channels.data(), static_cast<int>(channels.size()));
}

std::vector<std::uint8_t> levels(int length, int channel, int value) {
    std::vector<std::uint8_t> data(static_cast<size_t>(length), 0);
    data[static_cast<size_t>(channel - 1)] = static_cast<std::uint8_t>(value);
    return data;
}

ArtDmxFrame frameOf(const std::vector<std::uint8_t>& channels, int universe) {
    ArtDmxFrame frame;
    frame.universe = universe;
    frame.length = static_cast<int>(channels.size());
    frame.data = channels.data();
    return frame;
}

DmxBinding bind(int universe, int channel, const std::string& target, bool wide = false) {
    DmxBinding binding;
    binding.universe = universe;
    binding.channel = channel;
    binding.target = target;
    binding.wide = wide;
    return binding;
}

void testParse() {
    const std::vector<std::uint8_t> channels = levels(512, 7, 200);
    std::vector<std::uint8_t> good = packet(5, 9, channels);
    ArtDmxFrame frame;
    CHECK(parseArtDmx(good.data(), good.size(), frame));
    CHECK(frame.universe == 5 && frame.sequence == 9 && frame.length == 512);
    CHECK(frame.data[6] == 200);
    CHECK(frame.data == good.data() + 18);

    std::vector<std::uint8_t> high = packet(0x1234, 0, levels(16, 1, 1));
    CHECK(parseArtDmx(high.data(), high.size(), frame));
    CHECK(frame.universe == 0x1234 && frame.length == 16);
    high[15] |= 0x80;
    CHECK(parseArtDmx(high.data(), high.size(), frame));
    CHECK(frame.universe == 0x1234);

    std::vector<std::uint8_t> top = packet(32767, 0, levels(2, 1, 1));
    CHECK(parseArtDmx(top.data(), top.size(), frame) && frame.universe == 32767);

    CHECK(!parseArtDmx(nullptr, 100, frame));
    CHECK(!parseArtDmx(good.data(), 0, frame));
    CHECK(!parseArtDmx(good.data(), 19, frame));
    CHECK(!parseArtDmx(good.data(), 18 + 511, frame));

    std::vector<std::uint8_t> bad = good;
    bad[0] = 'X';
    CHECK(!parseArtDmx(bad.data(), bad.size(), frame));
    bad = good;
    bad[9] = 0x20;
    CHECK(!parseArtDmx(bad.data(), bad.size(), frame));
    bad = good;
    bad[8] = 0x01;
    CHECK(!parseArtDmx(bad.data(), bad.size(), frame));
    bad = good;
    bad[10] = 0;
    bad[11] = 13;
    CHECK(!parseArtDmx(bad.data(), bad.size(), frame));
    bad[11] = 14;
    CHECK(parseArtDmx(bad.data(), bad.size(), frame));
    bad = good;
    bad[16] = 0;
    bad[17] = 1;
    CHECK(!parseArtDmx(bad.data(), bad.size(), frame));
    bad[17] = 0;
    CHECK(!parseArtDmx(bad.data(), bad.size(), frame));
    bad[16] = 0x02;
    bad[17] = 0x01;
    CHECK(!parseArtDmx(bad.data(), bad.size(), frame));
    bad[16] = 0xff;
    bad[17] = 0xff;
    CHECK(!parseArtDmx(bad.data(), bad.size(), frame));

    std::vector<std::uint8_t> shortPayload = packet(1, 0, levels(512, 1, 1));
    shortPayload.resize(18 + 100);
    CHECK(!parseArtDmx(shortPayload.data(), shortPayload.size(), frame));
}

void testBank() {
    DmxBank bank;
    CHECK(bank.universeCount() == 0 && bank.find(0) == nullptr);
    const std::vector<std::uint8_t> first = levels(100, 10, 50);
    CHECK(bank.store(frameOf(first, 3)));
    const DmxUniverseData* stored = bank.find(3);
    CHECK(stored != nullptr && stored->length == 100 && stored->data[9] == 50);
    const std::vector<std::uint8_t> shorter = levels(8, 2, 9);
    CHECK(bank.store(frameOf(shorter, 3)));
    stored = bank.find(3);
    CHECK(stored != nullptr && stored->length == 8 && stored->data[1] == 9 && stored->data[9] == 0);
    CHECK(bank.universeCount() == 1);

    for (int u = 10; u < 10 + kDmxInMaxUniverses - 1; ++u) {
        CHECK(bank.store(frameOf(first, u)));
    }
    CHECK(bank.universeCount() == static_cast<size_t>(kDmxInMaxUniverses));
    CHECK(!bank.store(frameOf(first, 999)));
    CHECK(bank.ignored() == 1);
    CHECK(bank.find(999) == nullptr);
    CHECK(bank.store(frameOf(first, 3)));

    ArtDmxFrame empty;
    CHECK(!bank.store(empty));
    bank.clear();
    CHECK(bank.universeCount() == 0 && bank.ignored() == 0);
}

void testMovementAndValues() {
    DmxBank bank;
    const std::vector<std::uint8_t> before = levels(64, 20, 100);
    const ArtDmxFrame same = frameOf(before, 0);
    CHECK(dmxFirstMovement(nullptr, same, 6) == 0);
    bank.store(same);
    CHECK(dmxFirstMovement(bank.find(0), same, 6) == 0);
    std::vector<std::uint8_t> small = before;
    small[19] = 105;
    CHECK(dmxFirstMovement(bank.find(0), frameOf(small, 0), 6) == 0);
    small[19] = 106;
    CHECK(dmxFirstMovement(bank.find(0), frameOf(small, 0), 6) == 20);
    std::vector<std::uint8_t> down = before;
    down[19] = 0;
    down[40] = 255;
    CHECK(dmxFirstMovement(bank.find(0), frameOf(down, 0), 6) == 20);
    std::vector<std::uint8_t> shorter(10, 0);
    CHECK(dmxFirstMovement(bank.find(0), frameOf(shorter, 0), 6) == 0);

    std::vector<std::uint8_t> values(16, 0);
    values[3] = 0x12;
    values[4] = 0x34;
    values[15] = 77;
    const ArtDmxFrame frame = frameOf(values, 0);
    CHECK(dmxRawValue(bind(0, 4, "master/level"), frame) == 0x12);
    CHECK(dmxRawValue(bind(0, 4, "master/level", true), frame) == 0x1234);
    CHECK(dmxRawValue(bind(0, 16, "master/level"), frame) == 77);
    CHECK(dmxRawValue(bind(0, 16, "master/level", true), frame) == -1);
    CHECK(dmxRawValue(bind(0, 17, "master/level"), frame) == -1);
    CHECK(dmxRawValue(bind(0, 0, "master/level"), frame) == -1);
    ArtDmxFrame none;
    CHECK(dmxRawValue(bind(0, 1, "master/level"), none) == -1);
}

void testApply() {
    auto comp = std::make_unique<Composition>();
    FakeHost host;
    ControlRouter router(*comp, host);

    std::vector<DmxBinding> bindings;
    bindings.push_back(bind(0, 1, "layer/1/opacity"));
    DmxBinding inverted = bind(0, 2, "layer/2/opacity");
    inverted.low = 1.0f;
    inverted.high = 0.0f;
    bindings.push_back(inverted);
    bindings.push_back(bind(0, 3, "layer/3/opacity", true));
    bindings.push_back(bind(0, 5, "master/tap"));
    bindings.push_back(bind(7, 1, "layer/4/opacity"));
    DmxBinding ranged = bind(0, 6, "layer/1/speed");
    ranged.low = 0.25f;
    ranged.high = 0.75f;
    bindings.push_back(ranged);
    const std::vector<char> blocked = dmxBlockedBindings(bindings);
    CHECK(blocked.size() == bindings.size());
    for (const char flag : blocked) {
        CHECK(flag == 0);
    }

    std::vector<int> last;
    std::vector<std::uint8_t> a(16, 0);
    a[0] = 10;
    a[1] = 20;
    const float startOpacity = comp->layers[0].opacity;
    comp->layers[0].opacity = 0.123f;
    DmxApplyResult result = applyDmxFrame(bindings, blocked, last, frameOf(a, 0), router);
    CHECK(result.matched == 5 && result.changed == 0);
    CHECK(near(comp->layers[0].opacity, 0.123f));
    CHECK(host.taps == 0);
    (void)startOpacity;

    result = applyDmxFrame(bindings, blocked, last, frameOf(a, 0), router);
    CHECK(result.matched == 5 && result.changed == 0);
    CHECK(near(comp->layers[0].opacity, 0.123f));

    std::vector<std::uint8_t> b = a;
    b[0] = 255;
    result = applyDmxFrame(bindings, blocked, last, frameOf(b, 0), router);
    CHECK(result.changed == 1);
    CHECK(near(comp->layers[0].opacity, 1.0f));

    comp->layers[0].opacity = 0.5f;
    result = applyDmxFrame(bindings, blocked, last, frameOf(b, 0), router);
    CHECK(result.changed == 0);
    CHECK(near(comp->layers[0].opacity, 0.5f));

    std::vector<std::uint8_t> c = b;
    c[1] = 255;
    result = applyDmxFrame(bindings, blocked, last, frameOf(c, 0), router);
    CHECK(result.changed == 1);
    CHECK(near(comp->layers[1].opacity, 0.0f));
    c[1] = 0;
    applyDmxFrame(bindings, blocked, last, frameOf(c, 0), router);
    CHECK(near(comp->layers[1].opacity, 1.0f));

    std::vector<std::uint8_t> d = c;
    d[2] = 0x80;
    d[3] = 0x00;
    applyDmxFrame(bindings, blocked, last, frameOf(d, 0), router);
    CHECK(near(comp->layers[2].opacity, 32768.0f / 65535.0f));
    d[2] = 0xff;
    d[3] = 0xff;
    applyDmxFrame(bindings, blocked, last, frameOf(d, 0), router);
    CHECK(near(comp->layers[2].opacity, 1.0f));

    std::vector<std::uint8_t> e = d;
    e[5] = 255;
    applyDmxFrame(bindings, blocked, last, frameOf(e, 0), router);
    CHECK(near(router.value(controlTargetIndex("layer/1/speed")), 0.75f));
    e[5] = 0;
    applyDmxFrame(bindings, blocked, last, frameOf(e, 0), router);
    CHECK(near(router.value(controlTargetIndex("layer/1/speed")), 0.25f));

    std::vector<std::uint8_t> trigger = e;
    trigger[4] = 255;
    applyDmxFrame(bindings, blocked, last, frameOf(trigger, 0), router);
    CHECK(host.taps == 1);
    applyDmxFrame(bindings, blocked, last, frameOf(trigger, 0), router);
    CHECK(host.taps == 1);
    trigger[4] = 200;
    applyDmxFrame(bindings, blocked, last, frameOf(trigger, 0), router);
    CHECK(host.taps == 1);
    trigger[4] = 0;
    applyDmxFrame(bindings, blocked, last, frameOf(trigger, 0), router);
    trigger[4] = 255;
    applyDmxFrame(bindings, blocked, last, frameOf(trigger, 0), router);
    CHECK(host.taps == 2);

    comp->layers[3].opacity = 0.4f;
    std::vector<std::uint8_t> other(16, 255);
    result = applyDmxFrame(bindings, blocked, last, frameOf(other, 3), router);
    CHECK(result.matched == 0 && result.changed == 0);
    CHECK(near(comp->layers[3].opacity, 0.4f));
    std::vector<std::uint8_t> seven(16, 0);
    applyDmxFrame(bindings, blocked, last, frameOf(seven, 7), router);
    seven[0] = 255;
    result = applyDmxFrame(bindings, blocked, last, frameOf(seven, 7), router);
    CHECK(result.changed == 1 && near(comp->layers[3].opacity, 1.0f));

    std::vector<std::uint8_t> tiny(2, 0);
    comp->layers[2].opacity = 0.9f;
    result = applyDmxFrame(bindings, blocked, last, frameOf(tiny, 0), router);
    CHECK(result.matched == 2);
    CHECK(near(comp->layers[2].opacity, 0.9f));

    std::vector<DmxBinding> overlapping;
    overlapping.push_back(bind(0, 10, "layer/1/opacity", true));
    overlapping.push_back(bind(0, 11, "layer/2/opacity"));
    overlapping.push_back(bind(0, 10, "layer/3/opacity", true));
    overlapping.push_back(bind(0, 12, "layer/4/opacity"));
    const std::vector<char> flags = dmxBlockedBindings(overlapping);
    CHECK(flags[0] == 0 && flags[1] == 1 && flags[2] == 0 && flags[3] == 0);
    std::vector<int> lastOverlap;
    std::vector<std::uint8_t> bytes(32, 0);
    applyDmxFrame(overlapping, flags, lastOverlap, frameOf(bytes, 0), router);
    comp->layers[1].opacity = 0.3f;
    bytes[10] = 255;
    result = applyDmxFrame(overlapping, flags, lastOverlap, frameOf(bytes, 0), router);
    CHECK(near(comp->layers[1].opacity, 0.3f));

    std::vector<DmxBinding> broken;
    broken.push_back(bind(0, 1, "no/such/target"));
    broken.push_back(bind(40000, 1, "layer/1/opacity"));
    broken.push_back(bind(0, 512, "layer/1/opacity", true));
    broken.push_back(bind(0, 0, "layer/1/opacity"));
    const std::vector<char> brokenFlags = dmxBlockedBindings(broken);
    for (const char flag : brokenFlags) {
        CHECK(flag == 1);
    }
}

void testIssues() {
    CHECK(dmxBindingValid(bind(0, 1, "master/level")));
    CHECK(dmxBindingValid(bind(32767, 512, "master/level")));
    CHECK(dmxBindingValid(bind(0, 511, "master/level", true)));
    CHECK(!dmxBindingValid(bind(0, 512, "master/level", true)));
    CHECK(!dmxBindingValid(bind(-1, 1, "master/level")));
    CHECK(!dmxBindingValid(bind(32768, 1, "master/level")));
    CHECK(!dmxBindingValid(bind(0, 0, "master/level")));
    CHECK(!dmxBindingValid(bind(0, 513, "master/level")));
    CHECK(!dmxBindingValid(bind(0, 1, "")));
    CHECK(!dmxBindingValid(bind(0, 1, "layer/99/opacity")));
    DmxBinding odd = bind(0, 1, "master/level");
    odd.low = -0.1f;
    CHECK(!dmxBindingValid(odd));
    odd.low = 0.0f;
    odd.high = 1.5f;
    CHECK(!dmxBindingValid(odd));
    odd.high = std::nanf("");
    CHECK(!dmxBindingValid(odd));

    CHECK(describeDmxBinding(bind(3, 12, "master/level")) == "3 / 12");
    CHECK(describeDmxBinding(bind(3, 12, "master/level", true)) == "3 / 12-13");

    const std::vector<MidiBinding> none;
    CHECK(dmxBindingIssues({}, none).empty());
    CHECK(dmxBindingIssues({bind(0, 1, "master/level"), bind(0, 2, "master/bpm"), bind(1, 1, "master/hue")}, none).empty());

    std::vector<DmxIssue> issues = dmxBindingIssues({bind(0, 1, "master/level"), bind(0, 1, "master/level")}, none);
    CHECK(issues.size() == 1 && !issues[0].error && issues[0].binding == 1 && issues[0].text == "The same channel is mapped twice to the same control: ");

    issues = dmxBindingIssues({bind(0, 1, "master/level"), bind(0, 1, "master/bpm")}, none);
    CHECK(issues.size() == 1 && !issues[0].error && issues[0].text == "One channel drives two controls: ");

    issues = dmxBindingIssues({bind(0, 1, "master/level", true), bind(0, 2, "master/bpm")}, none);
    CHECK(issues.size() == 1 && issues[0].error && issues[0].text == "Two mappings use overlapping channels: ");

    issues = dmxBindingIssues({bind(0, 1, "master/level"), bind(0, 9, "master/level")}, none);
    CHECK(issues.size() == 1 && !issues[0].error && issues[0].text == "One control is driven by two channels: ");

    issues = dmxBindingIssues({bind(0, 1, "master/level"), bind(1, 1, "master/level", true)}, none);
    CHECK(issues.size() == 1 && issues[0].text == "One control is driven by two channels: ");

    issues = dmxBindingIssues({bind(0, 500, "master/level", true), bind(0, 512, "master/bpm", true)}, none);
    bool invalid = false;
    for (const DmxIssue& issue : issues) {
        invalid = invalid || (issue.error && issue.text == "A mapping is not valid: " && issue.binding == 1);
    }
    CHECK(invalid);

    MidiBinding midi;
    midi.target = "master/level";
    issues = dmxBindingIssues({bind(0, 1, "master/level"), bind(0, 2, "master/bpm")}, {midi});
    CHECK(issues.size() == 1 && !issues[0].error && issues[0].binding == 0 && issues[0].text == "This control is also driven by a MIDI mapping: ");

    const std::vector<DmxBinding> existing = {bind(0, 10, "master/level", true), bind(0, 20, "master/bpm")};
    CHECK(dmxBlockingBinding(existing, bind(0, 11, "master/hue"), -1) == 0);
    CHECK(dmxBlockingBinding(existing, bind(0, 9, "master/hue", true), -1) == 0);
    CHECK(dmxBlockingBinding(existing, bind(0, 8, "master/hue", true), -1) == -1);
    CHECK(dmxBlockingBinding(existing, bind(1, 11, "master/hue"), -1) == -1);
    CHECK(dmxBlockingBinding(existing, bind(0, 20, "master/hue"), -1) == -1);
    CHECK(dmxBlockingBinding(existing, bind(0, 20, "master/bpm"), -1) == 1);
    CHECK(dmxBlockingBinding(existing, bind(0, 20, "master/bpm"), 1) == -1);
    CHECK(dmxBlockingBinding(existing, bind(0, 20, "master/hue", true), -1) == 1);
}

void testLoops() {
    CHECK(dmxHostIsThisComputer("127.0.0.1"));
    CHECK(dmxHostIsThisComputer("127.1.2.3"));
    CHECK(dmxHostIsThisComputer("localhost"));
    CHECK(dmxHostIsThisComputer("LOCALHOST"));
    CHECK(dmxHostIsThisComputer("::1"));
    CHECK(dmxHostIsThisComputer("0.0.0.0"));
    CHECK(!dmxHostIsThisComputer("192.168.1.20"));
    CHECK(!dmxHostIsThisComputer("1127.0.0.1"));
    CHECK(!dmxHostIsThisComputer(""));
    CHECK(dmxHostIsBroadcast("255.255.255.255"));
    CHECK(dmxHostIsBroadcast("2.255.255.255"));
    CHECK(dmxHostIsBroadcast("192.168.1.255"));
    CHECK(!dmxHostIsBroadcast("192.168.1.25"));
    CHECK(!dmxHostIsBroadcast("127.0.0.1"));

    std::vector<DmxSender> senders;
    senders.push_back({"Art-Net output", true, "127.0.0.1", 6454});
    senders.push_back({"LED pixel mapping", true, "192.168.1.20", 6454});
    std::vector<DmxIssue> issues = dmxLoopIssues(true, 6454, false, senders);
    CHECK(issues.size() == 1 && issues[0].error && issues[0].detail == "Art-Net output" && dmxHasLoop(issues));
    CHECK(dmxLoopIssues(false, 6454, false, senders).empty());
    CHECK(dmxLoopIssues(true, 6455, false, senders).empty());
    senders[0].enabled = false;
    CHECK(dmxLoopIssues(true, 6454, false, senders).empty());
    CHECK(!dmxHasLoop({}));

    senders.push_back({"Broadcast", true, "2.255.255.255", 6454});
    issues = dmxLoopIssues(true, 6454, false, senders);
    CHECK(issues.empty());
    issues = dmxLoopIssues(true, 6454, true, senders);
    CHECK(issues.size() == 1 && !issues[0].error && !dmxHasLoop(issues) && issues[0].detail == "Broadcast");
}

void testJson() {
    std::vector<DmxBinding> bindings;
    bindings.push_back(bind(0, 1, "layer/1/opacity"));
    DmxBinding wide = bind(300, 17, "master/level", true);
    wide.low = 1.0f;
    wide.high = 0.25f;
    bindings.push_back(wide);
    const std::string text = dmxBindingsToJson(bindings);
    CHECK(text.find("\"wide\"") != std::string::npos);

    std::vector<DmxBinding> loaded;
    int skipped = -1;
    std::string error;
    CHECK(dmxBindingsFromJson(text, loaded, skipped, error));
    CHECK(skipped == 0);
    CHECK(loaded == bindings);
    CHECK(dmxBindingsToJson(loaded) == text);

    CHECK(!dmxBindingsFromJson("", loaded, skipped, error) && error == "This is not a DMX input file");
    CHECK(!dmxBindingsFromJson("[]", loaded, skipped, error));
    CHECK(!dmxBindingsFromJson("{\"format\":\"other\",\"version\":1,\"bindings\":[]}", loaded, skipped, error));
    CHECK(!dmxBindingsFromJson("{\"format\":5,\"version\":1,\"bindings\":[]}", loaded, skipped, error) && error == "This is not a DMX input file");
    CHECK(!dmxBindingsFromJson("{\"format\":\"nyrexvj-dmx-input\",\"bindings\":[]}", loaded, skipped, error) && error == "The DMX input file has no valid version");
    CHECK(!dmxBindingsFromJson("{\"format\":\"nyrexvj-dmx-input\",\"version\":0,\"bindings\":[]}", loaded, skipped, error));
    CHECK(!dmxBindingsFromJson("{\"format\":\"nyrexvj-dmx-input\",\"version\":2,\"bindings\":[]}", loaded, skipped, error) && error == "The DMX input file was written by a newer version of NyrexVJ");
    CHECK(!dmxBindingsFromJson("{\"format\":\"nyrexvj-dmx-input\",\"version\":1}", loaded, skipped, error) && error == "The DMX input file has no list of mappings");
    CHECK(loaded == bindings);

    const std::string mixed =
        "{\"format\":\"nyrexvj-dmx-input\",\"version\":1,\"bindings\":["
        "{\"universe\":1,\"channel\":2,\"target\":\"master/level\"},"
        "{\"universe\":1,\"channel\":2,\"target\":\"nothing/here\"},"
        "{\"universe\":1,\"channel\":512,\"wide\":true,\"target\":\"master/level\"},"
        "{\"universe\":-1,\"channel\":2,\"target\":\"master/level\"},"
        "{\"universe\":1,\"channel\":2},"
        "{\"universe\":\"1\",\"channel\":2,\"target\":\"master/level\"},"
        "{\"universe\":2,\"channel\":3,\"target\":\"master/bpm\",\"low\":2.0},"
        "5,"
        "{\"universe\":3,\"channel\":4,\"target\":\"master/hue\",\"low\":0.5,\"high\":0.75,\"wide\":\"yes\"}]}";
    CHECK(dmxBindingsFromJson(mixed, loaded, skipped, error));
    CHECK(skipped == 7);
    CHECK(loaded.size() == 2);
    CHECK(loaded[0] == bind(1, 2, "master/level"));
    CHECK(loaded[1].universe == 3 && loaded[1].channel == 4 && !loaded[1].wide && near(loaded[1].low, 0.5f) && near(loaded[1].high, 0.75f));

    std::string many = "{\"format\":\"nyrexvj-dmx-input\",\"version\":1,\"bindings\":[";
    for (size_t i = 0; i <= kDmxInMaxBindings; ++i) {
        many += std::string(i == 0 ? "" : ",") + "{\"universe\":0,\"channel\":1,\"target\":\"master/level\"}";
    }
    many += "]}";
    CHECK(!dmxBindingsFromJson(many, loaded, skipped, error) && error == "The DMX input file has too many mappings");
    CHECK(!dmxBindingsFromJson(std::string(kDmxInMaxFileBytes + 1, ' '), loaded, skipped, error) && error == "The DMX input file is too large");
}

void pump(ControlSystem& system, int rounds = 20) {
    for (int i = 0; i < rounds; ++i) {
        system.update(0.016);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
}

void testSystem() {
    useDataDir("nyrexvj_dmx_input_system");
    auto comp = std::make_unique<Composition>();
    FakeHost host;
    {
        ControlSystem system(*comp, host);
        ControlConfig config;
        system.configure(config);
        CHECK(!system.dmxListening());
        CHECK(system.dmxError().empty());
        CHECK(system.dmxLoops().empty());

        config.dmxEnabled = true;
        config.dmxPort = 0;
        system.configure(config);
        CHECK(system.dmxListening());
        const int port = system.dmxPort();
        CHECK(port > 0);

        std::string error;
        CHECK(system.addDmxBinding(bind(2, 3, "layer/1/opacity"), error));
        CHECK(!system.addDmxBinding(bind(2, 3, "layer/1/opacity"), error) && error == "That channel is already used by another mapping");
        CHECK(!system.addDmxBinding(bind(2, 99999, "layer/1/opacity"), error) && error == "That mapping is not valid");
        CHECK(system.addDmxBinding(bind(2, 3, "layer/2/opacity"), error));
        CHECK(system.dmxBindings().size() == 2);

        auto send = [&](const std::vector<std::uint8_t>& bytes) { return UdpSocket::sendLoopback(port, bytes.data(), static_cast<int>(bytes.size())); };
        comp->layers[0].opacity = 0.2f;
        comp->layers[1].opacity = 0.2f;
        CHECK(send(packet(2, 0, levels(32, 3, 0))));
        pump(system);
        CHECK(system.dmxPackets() == 1);
        CHECK(near(comp->layers[0].opacity, 0.2f));
        CHECK(system.dmxChanges() == 0);

        CHECK(send(packet(2, 1, levels(32, 3, 255))));
        pump(system);
        CHECK(system.dmxPackets() == 2);
        CHECK(system.dmxChanges() == 2);
        CHECK(near(comp->layers[0].opacity, 1.0f) && near(comp->layers[1].opacity, 1.0f));

        const unsigned char garbage[] = {0xde, 0xad, 0xbe, 0xef};
        CHECK(UdpSocket::sendLoopback(port, garbage, sizeof(garbage)));
        std::vector<std::uint8_t> poll = packet(2, 0, levels(32, 3, 0));
        poll[9] = 0x20;
        CHECK(send(poll));
        pump(system);
        CHECK(system.dmxRejected() == 1);
        CHECK(system.artPollsAnswered() == 1);
        CHECK(system.dmxPackets() == 2);
        CHECK(system.dmxBank().universeCount() == 1);

        system.startDmxLearn(-1, "layer/3/opacity");
        CHECK(system.dmxLearning() && system.dmxLearnTarget() == "layer/3/opacity");
        system.injectDmx(frameOf(levels(64, 9, 0), 5));
        CHECK(system.dmxLearning());
        const std::vector<std::uint8_t> wiggle = levels(64, 9, 4);
        system.injectDmx(frameOf(wiggle, 5));
        CHECK(system.dmxLearning());
        const std::vector<std::uint8_t> moved = levels(64, 9, 120);
        system.injectDmx(frameOf(moved, 5));
        CHECK(!system.dmxLearning());
        CHECK(system.dmxBindings().size() == 3);
        CHECK(system.dmxBindings()[2] == bind(5, 9, "layer/3/opacity"));
        CHECK(system.dmxLearnMessage().empty());

        system.startDmxLearn(-1, "layer/3/opacity");
        system.injectDmx(frameOf(levels(64, 9, 0), 5));
        system.injectDmx(frameOf(levels(64, 9, 200), 5));
        CHECK(!system.dmxLearning());
        CHECK(system.dmxBindings().size() == 3);
        CHECK(system.dmxLearnMessage() == "That channel is already used by another mapping");
        system.clearDmxLearnMessage();
        CHECK(system.dmxLearnMessage().empty());

        system.dmxBindings()[0].wide = true;
        system.markDmxDirty();
        CHECK(system.dmxBindings()[0].wide);
        system.startDmxLearn(2, "layer/3/opacity");
        system.injectDmx(frameOf(levels(64, 20, 0), 9));
        system.injectDmx(frameOf(levels(64, 20, 90), 9));
        CHECK(!system.dmxLearning());
        CHECK(system.dmxBindings()[2] == bind(9, 20, "layer/3/opacity"));

        system.startDmxLearn(0, "layer/1/opacity");
        system.injectDmx(frameOf(levels(64, 3, 0), 11));
        system.injectDmx(frameOf(levels(64, 4, 0), 11));
        CHECK(system.dmxLearning());
        system.cancelDmxLearn();
        CHECK(!system.dmxLearning() && system.dmxLearnTarget().empty());

        system.startDmxLearn(1, "layer/2/opacity");
        system.removeDmxBinding(1);
        CHECK(!system.dmxLearning());
        CHECK(system.dmxBindings().size() == 2);
        system.startDmxLearn(1, "layer/3/opacity");
        system.injectDmx(frameOf(levels(64, 20, 0), 12));
        const std::vector<DmxBinding> kept = system.dmxBindings();
        system.dmxBindings().insert(system.dmxBindings().begin(), bind(1, 1, "layer/4/opacity"));
        system.startDmxLearn(2, "layer/3/opacity");
        system.removeDmxBinding(0);
        system.injectDmx(frameOf(levels(64, 20, 90), 12));
        CHECK(!system.dmxLearning() && system.dmxBindings().size() == 2);
        CHECK(system.dmxBindings()[0] == kept[0] && system.dmxBindings()[1] == bind(12, 20, "layer/3/opacity"));
        system.dmxBindings()[1] = kept[1];
        system.markDmxDirty();
        system.removeDmxBinding(99);
        CHECK(system.dmxBindings().size() == 2);
        CHECK(system.saveDmxBindings());
    }
    const fs::path file = fs::path(userDataDir()) / "dmxinput.json";
    CHECK(fs::exists(file));
    {
        ControlSystem again(*comp, host);
        CHECK(again.loadDmxBindings());
        CHECK(again.dmxBindings().size() == 2);
        CHECK(!again.dmxDamaged());
        CHECK(again.dmxSkipped() == 0);
        CHECK(again.dmxBindings()[1] == bind(9, 20, "layer/3/opacity"));
    }

    writeFile(file, "{\"format\":\"nyrexvj-dmx-input\",\"version\":1,\"bindings\":[{\"universe\":0,\"channel\":1,\"target\":\"master/level\"},{\"universe\":0,\"channel\":1,\"target\":\"nothing\"}]}");
    {
        ControlSystem again(*comp, host);
        CHECK(again.loadDmxBindings());
        CHECK(again.dmxBindings().size() == 1 && again.dmxSkipped() == 1);
    }
    writeFile(file, "{ this is not json");
    {
        ControlSystem again(*comp, host);
        CHECK(!again.loadDmxBindings());
        CHECK(again.dmxDamaged());
        CHECK(again.dmxBindings().empty());
        CHECK(readFile(fs::path(userDataDir()) / "dmxinput.json.damaged") == "{ this is not json");
    }
    writeFile(file, std::string(kDmxInMaxFileBytes + 10, ' '));
    {
        ControlSystem again(*comp, host);
        CHECK(!again.loadDmxBindings() && again.dmxDamaged());
    }
    std::error_code ec;
    fs::remove(file, ec);
    {
        ControlSystem again(*comp, host);
        CHECK(!again.loadDmxBindings() && !again.dmxDamaged());
    }
}

void testSystemLoopProtection() {
    useDataDir("nyrexvj_dmx_input_loop");
    auto comp = std::make_unique<Composition>();
    FakeHost host;
    ControlSystem system(*comp, host);
    ControlConfig config;
    config.dmxEnabled = true;
    config.dmxPort = 47454;
    config.dmxSenders.push_back({"Art-Net output in Settings, Stage", true, "127.0.0.1", 47454});
    config.dmxSenders.push_back({"LED pixel mapping", false, "127.0.0.1", 47454});
    system.configure(config);
    CHECK(!system.dmxListening());
    CHECK(system.dmxLoops().size() == 1 && system.dmxLoops()[0].error);
    CHECK(system.dmxError() == "The DMX input stays off because an output sends into its port");

    config.dmxSenders[0].port = 6454;
    system.configure(config);
    CHECK(system.dmxLoops().empty());
    CHECK(system.dmxListening() && system.dmxError().empty());
    CHECK(system.dmxPort() == 47454);

    config.dmxSenders[0].port = 47454;
    system.configure(config);
    CHECK(!system.dmxListening() && !system.dmxError().empty());

    config.dmxSenders[0].enabled = false;
    config.dmxEnabled = false;
    system.configure(config);
    CHECK(!system.dmxListening() && system.dmxError().empty() && system.dmxLoops().empty());

    config.dmxEnabled = true;
    config.dmxSenders.clear();
    system.configure(config);
    CHECK(system.dmxListening());
    ControlSystem second(*comp, host);
    second.configure(config);
    CHECK(!second.dmxListening());
    CHECK(second.dmxError().find("in use by another program") != std::string::npos);
    config.dmxEnabled = false;
    system.configure(config);
    CHECK(!system.dmxListening());
    second.configure(config);
    config.dmxEnabled = true;
    second.configure(config);
    CHECK(second.dmxListening());
}

void testSettings() {
    useDataDir("nyrexvj_dmx_input_settings");
    Settings defaults;
    CHECK(!defaults.dmxInEnabled && defaults.dmxInPort == 6454 && !defaults.dmxInAllowRemote);
    CHECK(saveSettings(defaults));
    const std::string plain = readFile(fs::path(userDataDir()) / "settings.json");
    CHECK(plain.find("dmxIn") == std::string::npos);

    Settings changed;
    changed.dmxInEnabled = true;
    changed.dmxInPort = 6500;
    changed.dmxInAllowRemote = true;
    CHECK(saveSettings(changed));
    Settings loaded;
    CHECK(loadSettings(loaded));
    CHECK(loaded.dmxInEnabled && loaded.dmxInPort == 6500 && loaded.dmxInAllowRemote);

    writeFile(fs::path(userDataDir()) / "settings.json", "{\"dmxInEnabled\":true,\"dmxInPort\":0,\"dmxInAllowRemote\":\"yes\"}");
    Settings clamped;
    CHECK(loadSettings(clamped));
    CHECK(clamped.dmxInEnabled && clamped.dmxInPort == 1 && !clamped.dmxInAllowRemote);
    writeFile(fs::path(userDataDir()) / "settings.json", "{\"dmxInPort\":99999}");
    Settings top;
    CHECK(loadSettings(top));
    CHECK(top.dmxInPort == 65535 && !top.dmxInEnabled);
    writeFile(fs::path(userDataDir()) / "settings.json", "{}");
    Settings old;
    CHECK(loadSettings(old));
    CHECK(!old.dmxInEnabled && old.dmxInPort == 6454);
}

}

int main() {
    testParse();
    testBank();
    testMovementAndValues();
    testApply();
    testIssues();
    testLoops();
    testJson();
    testSystem();
    testSystemLoopProtection();
    testSettings();
    return testing::finish();
}
