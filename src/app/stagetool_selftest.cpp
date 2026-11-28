#include "app/stagetool_selftest.hpp"

#include "control/osc.hpp"
#include "control/stage_out.hpp"
#include "control/stage_probe.hpp"
#include "control/stage_profile_store.hpp"
#include "control/udp_socket.hpp"
#include "core/log.hpp"
#include "core/stage_toolkit.hpp"
#include "render/engine.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

namespace nvj {

namespace {

using json = nlohmann::json;
using Clock = std::chrono::steady_clock;

class CheckList {
public:
    void check(const std::string& name, bool ok, const std::string& detail = std::string()) {
        json item = json::object();
        item["name"] = name;
        item["ok"] = ok;
        if (!detail.empty()) {
            item["detail"] = detail;
        }
        items_.push_back(item);
        if (!ok) {
            ++failed_;
            logLine("Stage toolkit self test failed: " + name + (detail.empty() ? std::string() : " (" + detail + ")"));
        }
    }

    int failed() const { return failed_; }
    const json& items() const { return items_; }

private:
    json items_ = json::array();
    int failed_ = 0;
};

std::string number(double value, int digits = 2) {
    char text[48];
    std::snprintf(text, sizeof(text), "%.*f", digits, value);
    return text;
}

double microsSince(Clock::time_point start) {
    return std::chrono::duration<double, std::micro>(Clock::now() - start).count();
}

int freePort() {
    static int next = 47300;
    for (int tries = 0; tries < 400; ++tries) {
        const int port = next++;
        if (next > 49200) {
            next = 47300;
        }
        UdpSocket socket;
        std::string error;
        if (socket.open(port, false, error)) {
            socket.close();
            return port;
        }
    }
    return 0;
}

int drain(UdpSocket& socket, std::vector<std::vector<unsigned char>>& packets) {
    unsigned char buffer[2048];
    int count = 0;
    for (;;) {
        std::uint32_t from = 0;
        std::uint16_t port = 0;
        const int size = socket.receiveFrom(buffer, static_cast<int>(sizeof(buffer)), from, port);
        if (size <= 0) {
            break;
        }
        packets.emplace_back(buffer, buffer + size);
        ++count;
    }
    return count;
}

bool waitFor(UdpSocket& socket, std::vector<std::vector<unsigned char>>& packets, size_t wanted, double seconds) {
    const auto start = Clock::now();
    while (packets.size() < wanted && microsSince(start) < seconds * 1.0e6) {
        if (drain(socket, packets) == 0) {
            std::this_thread::sleep_for(std::chrono::microseconds(200));
        }
    }
    return packets.size() >= wanted;
}

void runProbe(StageProbe& probe, double seconds) {
    const auto start = Clock::now();
    while (microsSince(start) < seconds * 1.0e6) {
        probe.update(0.005);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
}

DmxLane lane(const std::string& name, int universe, int channel, bool fine, int source) {
    DmxLane item;
    item.name = name;
    item.universe = universe;
    item.channel = channel;
    item.fine = fine;
    item.binding.source = source;
    return item;
}

VrchatParam param(const std::string& name, VrchatType type, int source) {
    VrchatParam item;
    item.name = name;
    item.type = type;
    item.binding.source = source;
    return item;
}

DmxConfig sampleDmx(int artnetPort) {
    DmxConfig dmx;
    dmx.artnetHost = "127.0.0.1";
    dmx.artnetPort = artnetPort;
    dmx.artnetEnabled = true;
    dmx.artnetRate = 40;
    dmx.lanes.push_back(lane("Bass", 1, 1, false, 1));
    dmx.lanes.push_back(lane("Mid", 1, 2, true, 2));
    dmx.lanes.push_back(lane("Treble", 2, 10, false, 3));
    dmx.lanes.push_back(lane("Beat", 4, 512, false, 4));
    return dmx;
}

VrchatConfig sampleVrchat(int port) {
    VrchatConfig vrchat;
    vrchat.host = "127.0.0.1";
    vrchat.port = port;
    vrchat.enabled = true;
    vrchat.rate = 30;
    vrchat.params.push_back(param("NVJ_Bass", VrchatType::Float, 1));
    vrchat.params.push_back(param("NVJ_Mode", VrchatType::Int, 2));
    vrchat.params.push_back(param("NVJ_Beat", VrchatType::Bool, 3));
    return vrchat;
}

std::vector<unsigned char> pollReply(const unsigned char ip[4], const std::string& shortName, int numPorts, const unsigned char types[4], const unsigned char swOut[4]) {
    std::vector<unsigned char> p(239, 0);
    std::memcpy(p.data(), "Art-Net", 8);
    p[8] = 0x00;
    p[9] = 0x21;
    for (int i = 0; i < 4; ++i) {
        p[10 + i] = ip[i];
    }
    p[14] = 0x36;
    p[15] = 0x19;
    p[23] = 0xd2;
    std::memcpy(p.data() + 26, shortName.data(), std::min<size_t>(shortName.size(), 17));
    std::memcpy(p.data() + 44, "Loopback node of the self test", 30);
    p[172] = static_cast<unsigned char>(numPorts >> 8);
    p[173] = static_cast<unsigned char>(numPorts & 0xff);
    for (int i = 0; i < 4; ++i) {
        p[174 + i] = types[i];
        p[190 + i] = swOut[i];
    }
    return p;
}

void testArtnetPath(Engine& engine, CheckList& recorder, json& report) {
    UdpSocket node;
    std::string error;
    const int port = freePort();
    recorder.check("artnet: the fake node opens a port", port > 0 && node.open(port, false, error), error);
    DmxConfig dmx = sampleDmx(port);
    VrchatConfig vrchat = sampleVrchat(1);
    vrchat.enabled = false;
    StageOutput output;
    output.configure(dmx, vrchat);
    const SourceFunction source = [&engine](int id) { return engine.sourceValue(id); };

    std::vector<std::vector<unsigned char>> packets;
    std::vector<double> latencies;
    for (int round = 0; round < 40; ++round) {
        packets.clear();
        drain(node, packets);
        packets.clear();
        const auto start = Clock::now();
        output.update(0.05, source);
        const bool got = waitFor(node, packets, 3, 0.25);
        if (got) {
            latencies.push_back(microsSince(start));
        }
        recorder.check("artnet: round " + std::to_string(round) + " delivers the three used universes", got, std::to_string(packets.size()) + " packets");
        if (!got) {
            break;
        }
    }
    packets.clear();
    drain(node, packets);
    packets.clear();
    output.update(0.05, source);
    waitFor(node, packets, 3, 0.25);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    drain(node, packets);
    std::vector<int> universes;
    for (const std::vector<unsigned char>& packet : packets) {
        if (packet.size() >= 18) {
            universes.push_back(packet[14] | (packet[15] << 8));
        }
    }
    std::sort(universes.begin(), universes.end());
    const std::vector<int> expected = {artnetUniverse(dmx, 0), artnetUniverse(dmx, 1), artnetUniverse(dmx, 3)};
    recorder.check("artnet: only the used universes go out and the unused third stays silent", universes == expected);
    recorder.check("artnet: the real sender writes through the socket", output.artnetSending() && output.artnetPackets() >= 3);
    std::sort(latencies.begin(), latencies.end());
    const double median = latencies.empty() ? 0.0 : latencies[latencies.size() / 2];
    const double worst = latencies.empty() ? 0.0 : latencies.back();
    report["artnetLatencyMedianMicros"] = median;
    report["artnetLatencyWorstMicros"] = worst;
    recorder.check("artnet: compose, send and receive over loopback stays under 20 ms", !latencies.empty() && median < 20000.0, number(median, 0) + " us median, " + number(worst, 0) + " us worst");

    packets.clear();
    drain(node, packets);
    packets.clear();
    output.setTest(StageTest::Single);
    StageTestParams params;
    params.universe = 2;
    params.channel = 100;
    params.value = 200;
    output.setTestParams(params);
    output.update(0.05, source);
    waitFor(node, packets, 3, 0.25);
    bool found = false;
    for (const std::vector<unsigned char>& packet : packets) {
        if (packet.size() < 18 + 100) {
            continue;
        }
        const int universe = packet[14] | (packet[15] << 8);
        if (universe == artnetUniverse(dmx, 1)) {
            int lit = 0;
            for (int i = 0; i < 512; ++i) {
                lit += packet[18 + static_cast<size_t>(i)] != 0 ? 1 : 0;
            }
            found = packet[18 + 99] == 200 && lit == 1;
        }
    }
    recorder.check("artnet: the single channel pattern lights exactly one channel on the wire", found);
    output.setTest(StageTest::Off);
    output.stop();
    recorder.check("artnet: stopping closes the socket", !output.artnetSending());
}

void testVrchatPath(Engine& engine, CheckList& recorder, json& report) {
    UdpSocket vrchatPort;
    std::string error;
    const int port = freePort();
    recorder.check("vrchat: the fake VRChat opens a port", port > 0 && vrchatPort.open(port, false, error), error);
    DmxConfig dmx;
    VrchatConfig vrchat = sampleVrchat(port);
    StageOutput output;
    output.configure(dmx, vrchat);
    const SourceFunction source = [&engine](int id) { return engine.sourceValue(id); };
    std::vector<std::vector<unsigned char>> packets;
    std::vector<double> latencies;
    bool decoded = true;
    for (int round = 0; round < 20; ++round) {
        packets.clear();
        drain(vrchatPort, packets);
        packets.clear();
        const auto start = Clock::now();
        output.update(0.1, [round](int id) { return id == 1 ? static_cast<float>((round % 10)) / 10.0f : 0.3f; });
        if (waitFor(vrchatPort, packets, 1, 0.25)) {
            latencies.push_back(microsSince(start));
        }
        for (const std::vector<unsigned char>& packet : packets) {
            std::vector<OscMessage> messages;
            if (!parseOscPacket(packet.data(), packet.size(), messages)) {
                decoded = false;
                continue;
            }
            for (const OscMessage& message : messages) {
                decoded = decoded && message.address.rfind("/avatar/parameters/NVJ_", 0) == 0 && message.arguments.size() == 1;
            }
        }
    }
    recorder.check("vrchat: every packet is valid OSC with the avatar parameter address", decoded);
    recorder.check("vrchat: values reach the fake VRChat", !latencies.empty() && output.vrchatPackets() > 0);
    std::sort(latencies.begin(), latencies.end());
    const double median = latencies.empty() ? 0.0 : latencies[latencies.size() / 2];
    report["vrchatLatencyMedianMicros"] = median;
    recorder.check("vrchat: compose, send and receive over loopback stays under 20 ms", !latencies.empty() && median < 20000.0, number(median, 0) + " us median");
    (void)source;
    output.stop();
}

void testProbes(CheckList& recorder, json& report) {
    std::string error;
    StageProbe probe;
    recorder.check("probe: nothing is open before a button is pressed", !probe.socketOpen() && !probe.running() && probe.pollsSent() == 0 && probe.testsSent() == 0);
    recorder.check("probe: a broadcast address is refused", !probe.startArtPoll("192.168.0.255", 6454, error) && !probe.socketOpen());

    UdpSocket node;
    const int nodePort = freePort();
    recorder.check("probe: the fake node opens a port", node.open(nodePort, false, error), error);
    recorder.check("probe: ArtPoll starts for one node", probe.startArtPoll("127.0.0.1", nodePort, error), error);
    unsigned char buffer[2048];
    std::uint32_t from = 0;
    std::uint16_t fromPort = 0;
    int size = 0;
    const auto waitStart = Clock::now();
    while (size <= 0 && microsSince(waitStart) < 1.0e6) {
        size = node.receiveFrom(buffer, sizeof(buffer), from, fromPort);
        if (size <= 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
    recorder.check("probe: the node receives exactly the 14 byte ArtPoll", size == 14 && std::memcmp(buffer, artPollPacket().data(), 14) == 0, std::to_string(size));
    const unsigned char ip[4] = {127, 0, 0, 1};
    const unsigned char types[4] = {0x80, 0x80, 0, 0};
    const unsigned char swOut[4] = {0x00, 0x01, 0, 0};
    const std::vector<unsigned char> reply = pollReply(ip, "Self test node", 2, types, swOut);
    const auto replyStart = Clock::now();
    node.sendTo(from, fromPort, reply.data(), static_cast<int>(reply.size()));
    double replySeen = -1.0;
    while (microsSince(replyStart) < 1.0e6 && replySeen < 0.0) {
        probe.update(0.002);
        if (!probe.result().nodes.empty()) {
            replySeen = microsSince(replyStart);
        }
        std::this_thread::sleep_for(std::chrono::microseconds(500));
    }
    report["artPollReplyMicros"] = replySeen;
    const NetProbeResult& result = probe.result();
    recorder.check("probe: the reply is read into a node entry", result.nodes.size() == 1 && result.nodes[0].shortName == "Self test node", number(replySeen, 0) + " us");
    recorder.check("probe: the node reports its outputs", result.nodes.size() == 1 && result.nodes[0].outputs.size() == 2);
    recorder.check("probe: the polled node counts as answered", result.targetReplied);
    probe.cancel();
    recorder.check("probe: cancel closes the socket", !probe.socketOpen() && !probe.running());

    const int listenPort = freePort();
    recorder.check("probe: listening starts on a free port", probe.startVrchatListen(listenPort, false, 5.0, error), error);
    OscMessage bass;
    bass.address = "/avatar/parameters/NVJ_Bass";
    bass.arguments.push_back(OscArgument::fromFloat(0.25f));
    OscMessage change;
    change.address = "/avatar/change";
    change.arguments.push_back(OscArgument::fromText("avtr_self-test"));
    for (const OscMessage& message : {change, bass}) {
        const std::vector<unsigned char> bytes = encodeOscMessage(message);
        UdpSocket::sendLoopback(listenPort, bytes.data(), static_cast<int>(bytes.size()));
    }
    runProbe(probe, 0.3);
    recorder.check("probe: the avatar id and the parameter are seen", probe.result().avatar == "avtr_self-test" && probe.seenAddress("/avatar/parameters/NVJ_Bass"));
    probe.clear();
    recorder.check("probe: clearing closes everything", !probe.socketOpen() && probe.result().state == NetProbeState::Idle);

    const int testPort = freePort();
    UdpSocket target;
    target.open(testPort, false, error);
    recorder.check("probe: a single test value is sent on request", probe.sendOscTest("127.0.0.1", testPort, "NVJ_Bass", 0.75f, error), error);
    std::vector<std::vector<unsigned char>> packets;
    waitFor(target, packets, 1, 0.5);
    bool good = false;
    if (!packets.empty()) {
        std::vector<OscMessage> messages;
        good = parseOscPacket(packets[0].data(), packets[0].size(), messages) && messages.size() == 1 && messages[0].address == "/avatar/parameters/NVJ_Bass";
    }
    recorder.check("probe: the test value arrives as one avatar parameter message", good && packets.size() == 1);
    recorder.check("probe: no socket stays open after the test value", !probe.socketOpen());
}

void testNothingUnasked(CheckList& recorder) {
    UdpSocket artnet;
    UdpSocket vrchat;
    std::string error;
    const int artnetPort = freePort();
    const int vrchatPort = freePort();
    artnet.open(artnetPort, false, error);
    vrchat.open(vrchatPort, false, error);
    DmxConfig dmx = sampleDmx(artnetPort);
    VrchatConfig config = sampleVrchat(vrchatPort);
    dmx.artnetEnabled = false;
    config.enabled = false;
    StageOutput output;
    StageProbe probe;
    StageProfileSet set;
    addStageProfile(set, captureStageProfile("Quiet", "", dmx, config, true), false);
    applyStageProfile(set.profiles[0], dmx, config);
    output.configure(dmx, config);
    output.setTest(StageTest::Full);
    for (int i = 0; i < 100; ++i) {
        output.update(0.02, [](int) { return 1.0f; });
        probe.update(0.02);
    }
    std::vector<std::vector<unsigned char>> packets;
    const int seen = drain(artnet, packets) + drain(vrchat, packets);
    recorder.check("nothing unasked: switched off outputs, a test pattern and a profile send nothing", seen == 0 && output.artnetPackets() == 0 && output.vrchatPackets() == 0);
    recorder.check("nothing unasked: no socket is open without a request", !output.artnetSending() && !output.vrchatSending() && !probe.socketOpen());
    DmxConfig other = sampleDmx(artnetPort);
    VrchatConfig otherConfig = sampleVrchat(vrchatPort);
    StageProfile profile = captureStageProfile("Far", "", other, otherConfig, true);
    profile.dmx.artnetHost = "10.9.8.7";
    profile.vrchat.host = "10.9.8.6";
    const StageApplyReport applied = applyStageProfile(profile, other, otherConfig);
    recorder.check("nothing unasked: a profile with other addresses switches both senders off", applied.artnetSwitchedOff && applied.vrchatSwitchedOff && !other.artnetEnabled && !otherConfig.enabled);
}

void testProfileStore(CheckList& recorder, json& report) {
    const std::filesystem::path directory = std::filesystem::temp_directory_path() / "nvj-stagetool-selftest";
    std::error_code ec;
    std::filesystem::remove_all(directory, ec);
    std::filesystem::create_directories(directory, ec);
    const std::filesystem::path file = directory / "stageprofiles.json";
    DmxConfig dmx = sampleDmx(6454);
    VrchatConfig vrchat = sampleVrchat(9000);
    {
        StageProfileStore store(file);
        const bool missingLoad = store.load();
        recorder.check("store: a missing file gives an empty list without a damaged mark", !missingLoad && store.loaded() && store.set().profiles.empty() && !store.damaged());
        StageProfileSet set = store.set();
        addStageProfile(set, captureStageProfile("Club", "main room", dmx, vrchat, true), false);
        addStageProfile(set, captureStageProfile("Festival", "", dmx, vrchat, false), false);
        store.setSet(set);
        recorder.check("store: an edit marks the store dirty", store.dirty());
        const auto start = Clock::now();
        const bool saved = store.save();
        report["profileSaveMicros"] = microsSince(start);
        recorder.check("store: saving writes the file", saved && std::filesystem::exists(file) && !store.dirty());
    }
    {
        StageProfileStore store(file);
        const auto start = Clock::now();
        const bool loaded = store.load();
        report["profileLoadMicros"] = microsSince(start);
        recorder.check("store: a second store reads the profiles back", loaded && store.set().profiles.size() == 2 && store.set().profiles[0].name == "Club" && store.set().profiles[0].dmx.lanes.size() == dmx.lanes.size());
    }
    {
        std::ofstream out(file, std::ios::trunc);
        out << "{ this is not a profile file";
    }
    {
        StageProfileStore store(file);
        const bool loaded = store.load();
        recorder.check("store: a damaged file gives an empty list and a kept copy", !loaded && store.damaged() && store.set().profiles.empty() && std::filesystem::exists(directory / "stageprofiles.json.damaged"));
    }
    {
        const std::filesystem::path single = directory / "one.json";
        std::string error;
        StageProfile profile = captureStageProfile("Export me", "note", dmx, vrchat, true);
        recorder.check("store: a profile is exported", StageProfileStore::exportProfile(single, profile, error), error);
        StageProfile back;
        recorder.check("store: the exported profile is imported again", StageProfileStore::importProfile(single, back, error) && back.name == "Export me" && back.dmx.lanes.size() == dmx.lanes.size(), error);
        {
            std::ofstream out(single, std::ios::trunc);
            out << "{\"format\":\"something-else\",\"version\":1}";
        }
        recorder.check("store: a foreign file is refused", !StageProfileStore::importProfile(single, back, error) && !error.empty());
    }
    std::filesystem::remove_all(directory, ec);
}

void testWindowCost(CheckList& recorder, json& report) {
    DmxConfig dmx;
    for (size_t i = 0; i < kMaxDmxLanes; ++i) {
        dmx.lanes.push_back(lane("L" + std::to_string(i), 1 + static_cast<int>(i % 4), 1 + static_cast<int>(i * 3 % 512), i % 5 == 0, 4));
    }
    VrchatConfig vrchat;
    for (size_t i = 0; i < kMaxVrchatParams; ++i) {
        vrchat.params.push_back(param("P" + std::to_string(i), VrchatType::Float, 4));
    }
    const SourceFunction source = [](int) { return 0.5f; };
    volatile size_t sink = 0;
    const auto start = Clock::now();
    for (int i = 0; i < 1000; ++i) {
        const StageMapReport map = buildStageMapReport(dmx);
        StageCheckInput input;
        input.dmx = &dmx;
        input.vrchat = &vrchat;
        input.map = &map;
        sink = sink + buildStageChecks(input).size() + previewVrchatParams(vrchat, source).size();
    }
    const double perRound = microsSince(start) / 1000.0;
    report["reportChecksPreviewMicros"] = perRound;
    recorder.check("timing: report, checks and preview for 128 rows and 32 parameters stay under 2 ms", perRound < 2000.0, number(perRound, 1) + " us");
    StageProbe idle;
    const auto idleStart = Clock::now();
    for (int i = 0; i < 100000; ++i) {
        idle.update(0.016);
    }
    const double idleMicros = microsSince(idleStart) / 100000.0;
    report["idleProbeUpdateMicros"] = idleMicros;
    recorder.check("timing: an idle probe costs next to nothing per frame", idleMicros < 5.0, number(idleMicros, 3) + " us");
    (void)sink;
}

}

int runStageToolSelfTest(Engine& engine, const std::string& outputPath) {
    json report = json::object();
    CheckList recorder;
    testArtnetPath(engine, recorder, report);
    testVrchatPath(engine, recorder, report);
    testProbes(recorder, report);
    testNothingUnasked(recorder);
    testProfileStore(recorder, report);
    testWindowCost(recorder, report);

    report["checks"] = recorder.items();
    report["failed"] = recorder.failed();
    report["passed"] = recorder.failed() == 0;
    report["notTested"] = json::array({"real VRChat", "HNode", "a VRSL world", "a real Art-Net node", "the strip after video compression", "a parallel run with VRChat"});
    const std::string text = report.dump(2);
    logLine("Stage toolkit self test result:\n" + text);
    if (!outputPath.empty()) {
        std::ofstream out(outputPath);
        out << text << '\n';
    }
    return recorder.failed() == 0 ? 0 : 1;
}

}
