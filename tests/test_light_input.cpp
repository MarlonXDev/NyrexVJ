#include "check.hpp"

#include "control/body_motion.hpp"
#include "control/dmx_map.hpp"
#include "control/dmx_receiver.hpp"
#include "control/stage_out.hpp"
#include "core/dmx_input.hpp"
#include "core/stage.hpp"
#include "core/stage_toolkit.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <numeric>
#include <random>
#include <string>
#include <thread>
#include <vector>

#ifndef _WIN32
#include <sys/mman.h>
#include <sys/resource.h>
#include <unistd.h>
#endif

using namespace nvj;

namespace {

DmxCid cidOf(std::uint8_t value) {
    DmxCid cid{};
    cid.fill(value);
    return cid;
}

DmxPacket packetOf(DmxInputKind kind, int universe, const std::string& source, const std::array<std::uint8_t, 512>& data, int sequence, int priority = 100) {
    DmxPacket packet;
    packet.kind = kind;
    packet.universe = universe;
    packet.sequence = sequence;
    packet.priority = priority;
    packet.source = source;
    packet.name = source;
    packet.data = data.data();
    packet.length = 512;
    return packet;
}

void testParseSacn() {
    std::array<std::uint8_t, 512> data{};
    data[0] = 9;
    data[511] = 200;
    const DmxCid cid = cidOf(3);
    std::vector<std::uint8_t> bytes = sacnDataPacket(513, 77, 150, cid.data(), "Desk", data.data(), 512);
    SacnFrame frame;
    CHECK(parseSacn(bytes.data(), bytes.size(), frame));
    CHECK(frame.universe == 513 && frame.sequence == 77 && frame.priority == 150 && frame.name == "Desk" && frame.cid == cid);
    CHECK(frame.length == 512 && frame.data[0] == 9 && frame.data[511] == 200 && !frame.terminated && !frame.preview);
    CHECK(!parseSacn(bytes.data(), bytes.size() - 1, frame));
    CHECK(!parseSacn(bytes.data(), 100, frame));
    std::vector<std::uint8_t> broken = bytes;
    broken[125] = 0xdd;
    CHECK(!parseSacn(broken.data(), broken.size(), frame));
    broken = bytes;
    broken[4] = 'X';
    CHECK(!parseSacn(broken.data(), broken.size(), frame));
    broken = bytes;
    broken[123] = 0xff;
    CHECK(!parseSacn(broken.data(), broken.size(), frame));
    bytes = sacnDataPacket(1, 0, 100, cid.data(), "Desk", data.data(), 512, true);
    CHECK(parseSacn(bytes.data(), bytes.size(), frame) && frame.terminated);
}

void testChannelSet() {
    DmxChannelSet set;
    CHECK(parseChannelSet("", set) && set.all());
    CHECK(parseChannelSet("1-3, 10", set) && set.count() == 4 && set[0] && set[2] && set[9] && !set[3]);
    CHECK(parseChannelSet("6/13", set) && set[5] && set[18] && set[31] && set.count() == 39);
    CHECK(parseChannelSet("6-8/13", set) && set[5] && set[7] && set[20] && !set[8]);
    const DmxChannelSet before = set;
    for (const char* bad : {"0", "513", "5-2", "x", "1-", "4/0", "1-600", "3a"}) {
        CHECK(!parseChannelSet(bad, set));
    }
    CHECK(set == before);
}

void testTable() {
    DmxInputTable table;
    std::array<std::uint8_t, 512> a{};
    std::array<std::uint8_t, 512> b{};
    a[0] = 100;
    a[1] = 10;
    b[0] = 50;
    b[1] = 60;
    CHECK(table.store(packetOf(DmxInputKind::Sacn, 1, "a", a, 1), 0.0));
    CHECK(table.store(packetOf(DmxInputKind::Sacn, 1, "b", b, 1), 0.0));
    const DmxLiveUniverse* live = table.find(DmxInputKind::Sacn, 1);
    CHECK(live != nullptr && live->data[0] == 100 && live->data[1] == 60 && live->sources.size() == 2);
    CHECK(table.store(packetOf(DmxInputKind::Sacn, 1, "b", b, 2, 150), 0.1));
    CHECK(live->data[0] == 50 && live->data[1] == 60);
    CHECK(!table.store(packetOf(DmxInputKind::Sacn, 1, "a", a, 1), 0.1));
    CHECK(!table.store(packetOf(DmxInputKind::Sacn, 1, "a", a, 0), 0.1));
    CHECK(table.store(packetOf(DmxInputKind::Sacn, 1, "a", a, 2), 0.2));
    DmxPacket end;
    end.kind = DmxInputKind::Sacn;
    end.universe = 1;
    end.source = "b";
    end.terminated = true;
    CHECK(table.store(end, 0.3));
    live = table.find(DmxInputKind::Sacn, 1);
    CHECK(live->data[0] == 100 && !live->ended);
    end.source = "a";
    CHECK(table.store(end, 0.3));
    CHECK(live->ended && live->data[0] == 100);
    CHECK(table.find(DmxInputKind::ArtNet, 1) == nullptr);
    CHECK(table.store(packetOf(DmxInputKind::ArtNet, 9, "10.0.0.2", a, 0), 1.0));
    CHECK(table.store(packetOf(DmxInputKind::ArtNet, 9, "10.0.0.2", b, 0), 1.1));
    CHECK(table.find(DmxInputKind::ArtNet, 9)->data[0] == 50);
    for (int i = 0; i < 200; ++i) {
        table.store(packetOf(DmxInputKind::ArtNet, 100 + i, "x", a, 0), 1.2);
    }
    CHECK(table.universes().size() == kMaxLiveUniverses && table.ignored() > 0);
    CHECK(!table.store(packetOf(DmxInputKind::ArtNet, 500, "x", b, 0), 1.3) && table.find(DmxInputKind::ArtNet, 500) == nullptr);
    table.prefer(DmxInputKind::ArtNet, {500, 501});
    CHECK(table.store(packetOf(DmxInputKind::ArtNet, 500, "x", b, 0), 1.3) && table.find(DmxInputKind::ArtNet, 500) != nullptr);
    CHECK(!table.store(packetOf(DmxInputKind::ArtNet, 700, "x", a, 0), 1.3));
    CHECK(table.store(packetOf(DmxInputKind::ArtNet, 700, "x", a, 0), 1.3 + kDmxUniverseTimeout) && table.find(DmxInputKind::ArtNet, 500) != nullptr);
    CHECK(table.universes().size() == kMaxLiveUniverses);
}

void testMixer() {
    DmxInputConfig config;
    config.kind = DmxInputKind::ArtNet;
    config.artnetFirst = 4;
    config.feeds.fill(DmxFeed::Own);
    config.feeds[0] = DmxFeed::Input;
    config.feeds[1] = DmxFeed::Merge;
    config.loss = DmxLoss::Fade;
    config.lossSeconds = 1.0f;
    config.fadeSeconds = 2.0f;
    config.followers = "1-10";
    DmxInputTable table;
    std::array<std::uint8_t, 512> data{};
    data[0] = 200;
    data[20] = 80;
    table.store(packetOf(DmxInputKind::ArtNet, 4, "s", data, 0), 0.0);
    table.store(packetOf(DmxInputKind::ArtNet, 5, "s", data, 0), 0.0);
    DmxUniverses own{};
    own[0][0] = 10;
    own[1][0] = 250;
    own[1][1] = 30;
    own[2][0] = 77;
    DmxUniverses out{};
    DmxInputMixer mixer;
    mixer.configure(config);
    mixer.apply(own, 1.0f, false, out);
    CHECK(out[0][0] == 0 && out[1][0] == 250 && out[2][0] == 77);
    mixer.update(0.0, &table);
    CHECK(mixer.state(0) == DmxFeedState::Live && mixer.state(2) == DmxFeedState::Off);
    mixer.apply(own, 1.0f, false, out);
    CHECK(out[0][0] == 200 && out[0][20] == 80 && out[1][0] == 250 && out[1][1] == 30 && out[2][0] == 77);
    mixer.apply(own, 0.5f, false, out);
    CHECK(out[0][0] == 100 && out[0][20] == 80);
    mixer.apply(own, 1.0f, true, out);
    CHECK(out[0][0] == 0 && out[0][20] == 80);
    mixer.update(1.5, &table);
    CHECK(mixer.state(0) == DmxFeedState::Fading);
    mixer.update(2.5, &table);
    mixer.apply(own, 1.0f, false, out);
    CHECK(out[0][0] == 100 && out[0][20] == 80);
    mixer.update(4.0, &table);
    CHECK(mixer.state(0) == DmxFeedState::Dark && mixer.present(0));
    mixer.apply(own, 1.0f, false, out);
    CHECK(out[0][0] == 0);
    table.store(packetOf(DmxInputKind::ArtNet, 4, "s", data, 0), 5.0);
    mixer.update(5.0, &table);
    CHECK(mixer.state(0) == DmxFeedState::Live);
    config.loss = DmxLoss::Hold;
    mixer.configure(config);
    mixer.update(60.0, &table);
    CHECK(mixer.state(0) == DmxFeedState::Holding);
    mixer.apply(own, 1.0f, false, out);
    CHECK(out[0][0] == 200);
}

void testReceiverArtnet() {
    DmxReceiver receiver;
    DmxReceiverConfig config;
    config.artnet = true;
    config.artnetPort = 46811;
    config.polledUniverses = {0, 1, 2, 3, 4};
    receiver.configure(config);
    CHECK(receiver.artnetOpen() && receiver.artnetError().empty());
    std::array<std::uint8_t, 512> data{};
    data[3] = 44;
    const std::vector<std::uint8_t> packet = artnetDmxPacket(2, 1, data.data(), 512);
    CHECK(UdpSocket::sendLoopback(46811, packet.data(), static_cast<int>(packet.size())));
    UdpSocket poller;
    std::string error;
    CHECK(poller.openExclusive(46812, false, error));
    const std::vector<std::uint8_t> poll = artPollPacket();
    CHECK(poller.sendTo(0x7f000001u, 46811, poll.data(), static_cast<int>(poll.size())));
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    int seen = 0;
    receiver.update(1.0, [&seen](const std::uint8_t*, size_t) { ++seen; });
    CHECK(seen == 1 && receiver.artPackets() == 1 && receiver.pollsAnswered() == 1);
    const DmxLiveUniverse* live = receiver.table().find(DmxInputKind::ArtNet, 2);
    CHECK(live != nullptr && live->data[3] == 44 && live->sources[0].name == "127.0.0.1");
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    unsigned char buffer[600];
    int replies = 0;
    std::vector<int> outputs;
    for (int size = poller.receive(buffer, sizeof(buffer)); size > 0; size = poller.receive(buffer, sizeof(buffer))) {
        ArtNodeInfo node;
        CHECK(parseArtPollReply(buffer, static_cast<size_t>(size), node));
        CHECK(node.ip == "127.0.0.1" && node.inputs.empty());
        outputs.insert(outputs.end(), node.outputs.begin(), node.outputs.end());
        ++replies;
    }
    CHECK(replies == 2 && outputs == std::vector<int>({0, 1, 2, 3, 4}));

    DmxReceiver second;
    second.configure(config);
    CHECK(!second.artnetOpen() && second.artnetError().find("HNode") != std::string::npos);
    second.update(1.0, nullptr);
    receiver.close();
    second.update(2.0, nullptr);
    CHECK(!second.artnetOpen());
    second.update(3.5, nullptr);
    CHECK(second.artnetOpen() && second.artnetError().empty());
}

void testReceiverSacn() {
    DmxReceiver receiver;
    DmxReceiverConfig config;
    config.sacn = true;
    config.sacnUniverses = {1, 2};
    receiver.configure(config);
    CHECK(receiver.sacnOpen());
    receiver.setOwnCid(cidOf(9));
    std::array<std::uint8_t, 512> data{};
    data[0] = 12;
    const std::vector<std::uint8_t> mine = sacnDataPacket(1, 1, 100, cidOf(9).data(), "Self", data.data(), 512);
    data[0] = 90;
    const std::vector<std::uint8_t> theirs = sacnDataPacket(2, 1, 100, cidOf(4).data(), "Magic", data.data(), 512);
    CHECK(UdpSocket::sendLoopback(kSacnPort, mine.data(), static_cast<int>(mine.size())));
    CHECK(UdpSocket::sendLoopback(kSacnPort, theirs.data(), static_cast<int>(theirs.size())));
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    receiver.update(1.0, nullptr);
    CHECK(receiver.table().find(DmxInputKind::Sacn, 1) == nullptr);
    const DmxLiveUniverse* live = receiver.table().find(DmxInputKind::Sacn, 2);
    CHECK(live != nullptr && live->data[0] == 90 && live->sources[0].name == "Magic");
    config.sacnUniverses = {2, 3};
    receiver.configure(config);
    CHECK(receiver.sacnOpen());
    const std::string before = receiver.sacnError();
    receiver.update(12.0, nullptr);
    receiver.update(24.0, nullptr);
    CHECK(receiver.sacnOpen() && receiver.sacnError() == before);
}

void testOwnPackets() {
    DmxReceiver receiver;
    DmxReceiverConfig config;
    config.artnet = true;
    config.artnetPort = 46814;
    receiver.configure(config);
    DmxConfig dmx;
    dmx.artnetEnabled = true;
    dmx.artnetPort = 46814;
    dmx.input.kind = DmxInputKind::ArtNet;
    dmx.input.toOutputs = true;
    DmxLane lamp;
    lamp.channel = 1;
    lamp.binding.fixed = 1.0f;
    dmx.lanes = {lamp};
    StageOutput output;
    StageLight light;
    light.input = &receiver.table();
    double now = 0.0;
    const auto run = [&](int frames) {
        for (int i = 0; i < frames; ++i) {
            now += 0.05;
            receiver.setOwnPorts({output.artnetLocalPort()});
            receiver.update(now, nullptr);
            light.now = now;
            output.setLight(light);
            output.configure(dmx, VrchatConfig{});
            output.update(0.05, nullptr);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    };
    run(10);
    CHECK(output.artnetLocalPort() > 0 && output.artnetPackets() >= 8);
    CHECK(output.universes()[0][0] == 255 && receiver.artPackets() == 0 && receiver.table().universes().empty());
    dmx.lanes[0].binding.fixed = 0.0f;
    run(5);
    CHECK(output.universes()[0][0] == 0 && output.sentUniverses()[0][0] == 0);
    std::array<std::uint8_t, 512> data{};
    data[7] = 66;
    const std::vector<std::uint8_t> desk = artnetDmxPacket(0, 1, data.data(), 512);
    CHECK(UdpSocket::sendLoopback(46814, desk.data(), static_cast<int>(desk.size())));
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    run(2);
    CHECK(receiver.artPackets() == 1 && output.sentUniverses()[0][7] == 66);
}

#ifndef _WIN32
class EdgeBuffer {
public:
    EdgeBuffer() : page_(static_cast<size_t>(::sysconf(_SC_PAGESIZE))) {
        base_ = static_cast<std::uint8_t*>(::mmap(nullptr, page_ * 2, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0));
        ::mprotect(base_ + page_, page_, PROT_NONE);
    }
    ~EdgeBuffer() { ::munmap(base_, page_ * 2); }
    const std::uint8_t* put(const std::vector<std::uint8_t>& bytes, size_t size) {
        std::uint8_t* at = base_ + page_ - size;
        std::copy(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size), at);
        return at;
    }

private:
    size_t page_;
    std::uint8_t* base_ = nullptr;
};

void testCutPackets() {
    EdgeBuffer edge;
    std::array<std::uint8_t, 512> data{};
    data.fill(200);
    OscMessage bone;
    bone.address = "/VMC/Ext/Bone/Pos";
    bone.arguments = {OscArgument::fromText("Hips"), OscArgument::fromFloat(0.1f), OscArgument::fromFloat(1.0f), OscArgument::fromFloat(0.2f), OscArgument::fromFloat(0.0f), OscArgument::fromFloat(0.0f), OscArgument::fromFloat(0.0f), OscArgument::fromFloat(1.0f)};
    const std::vector<std::vector<std::uint8_t>> good = {artnetDmxPacket(3, 1, data.data(), 512), artPollPacket(), buildArtPollReply(0x0a000001u, "Node", "Node", {1, 2}), sacnDataPacket(9, 1, 100, cidOf(2).data(), "Desk", data.data(), 512), encodeOscMessage(bone), encodeOscBundle({bone, bone})};
    BodyMotion body;
    double now = 0.0;
    bool finite = true;
    const auto feed = [&](const std::vector<std::uint8_t>& bytes, size_t size) {
        const std::uint8_t* at = edge.put(bytes, size);
        int understood = isArtPoll(at, size) ? 1 : 0;
        ArtDmxFrame art;
        if (parseArtDmx(at, size, art)) {
            understood += std::accumulate(art.data, art.data + art.length, 1) > 0 ? 1 : 0;
        }
        SacnFrame sacn;
        if (parseSacn(at, size, sacn)) {
            understood += std::accumulate(sacn.data, sacn.data + sacn.length, 1) > 0 ? 1 : 0;
        }
        ArtNodeInfo node;
        understood += parseArtPollReply(at, size, node) ? 1 : 0;
        std::vector<OscMessage> messages;
        understood += parseOscPacket(at, size, messages) ? 1 : 0;
        now += 0.01;
        for (const OscMessage& message : messages) {
            body.take(message, now);
        }
        body.update(now);
        for (const std::string& point : BodyMotion::bodyPoints()) {
            float value = 0.0f;
            finite = finite && (!body.value(point, BodyValue::Speed, value) || std::isfinite(value)) && (!body.value(point, BodyValue::Height, value) || std::isfinite(value));
        }
        return understood;
    };
    for (const std::vector<std::uint8_t>& bytes : good) {
        CHECK(feed(bytes, bytes.size()) == 1);
        for (size_t size = 0; size < bytes.size(); ++size) {
            feed(bytes, size);
        }
    }
    std::mt19937 random(7);
    for (int i = 0; i < 120000; ++i) {
        std::vector<std::uint8_t> bytes = good[static_cast<size_t>(i) % good.size()];
        for (unsigned change = random() % 4 + 1; change > 0; --change) {
            bytes[random() % bytes.size()] = static_cast<std::uint8_t>(random());
        }
        feed(bytes, i % 3 == 0 ? random() % (bytes.size() + 1) : bytes.size());
    }
    CHECK(finite);
}

void testReopen() {
    UdpSocket artnet;
    UdpSocket sacn;
    std::string error;
    CHECK(artnet.openExclusive(46815, false, error));
    CHECK(sacn.openShared(kSacnPort, error));
    DmxConfig dmx;
    dmx.artnetEnabled = true;
    dmx.artnetPort = 46815;
    dmx.sacnEnabled = true;
    dmx.sacnMulticast = false;
    DmxLane lamp;
    lamp.binding.fixed = 1.0f;
    dmx.lanes = {lamp};
    StageOutput output;
    rlimit before{};
    CHECK(::getrlimit(RLIMIT_NOFILE, &before) == 0);
    rlimit none = before;
    none.rlim_cur = 0;
    CHECK(::setrlimit(RLIMIT_NOFILE, &none) == 0);
    output.configure(dmx, VrchatConfig{});
    output.update(2.5, nullptr);
    CHECK(::setrlimit(RLIMIT_NOFILE, &before) == 0);
    CHECK(!output.artnetSending() && !output.sacnSending() && !output.artnetError().empty() && !output.sacnError().empty());
    output.configure(dmx, VrchatConfig{});
    output.update(0.5, nullptr);
    CHECK(!output.artnetSending());
    output.update(2.0, nullptr);
    CHECK(output.artnetSending() && output.sacnSending() && output.artnetError().empty() && output.sacnError().empty());
    output.update(0.1, nullptr);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    unsigned char buffer[2048];
    CHECK(artnet.receive(buffer, sizeof(buffer)) == 530 && buffer[18] == 255);
    CHECK(sacn.receive(buffer, sizeof(buffer)) > 0);
}
#endif

std::vector<std::vector<std::uint8_t>> drainAll(UdpSocket& socket) {
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    std::vector<std::vector<std::uint8_t>> packets;
    unsigned char buffer[2048];
    for (int size = socket.receive(buffer, sizeof(buffer)); size > 0; size = socket.receive(buffer, sizeof(buffer))) {
        packets.emplace_back(buffer, buffer + size);
    }
    return packets;
}

void testOutputLight() {
    UdpSocket artnet;
    UdpSocket sacn;
    std::string error;
    CHECK(artnet.openExclusive(46813, false, error));
    CHECK(sacn.openShared(kSacnPort, error));
    DmxConfig dmx;
    dmx.artnetEnabled = true;
    dmx.artnetPort = 46813;
    dmx.artnetRate = 40;
    dmx.sacnEnabled = true;
    dmx.sacnMulticast = false;
    dmx.sacnHost = "127.0.0.1";
    dmx.input.kind = DmxInputKind::ArtNet;
    dmx.input.toOutputs = true;
    DmxLane dimmer;
    dimmer.channel = 1;
    dimmer.binding.fixed = 1.0f;
    DmxLane pan;
    pan.channel = 2;
    pan.binding.fixed = 1.0f;
    pan.followsLight = false;
    dmx.lanes = {dimmer, pan};
    dmx.lightLevel = 0.5f;
    DmxInputTable table;
    std::array<std::uint8_t, 512> data{};
    data[4] = 100;
    table.store(packetOf(DmxInputKind::ArtNet, 1, "x", data, 0), 0.0);
    {
        StageOutput output;
        output.configure(dmx, VrchatConfig{});
        StageLight light;
        light.input = &table;
        output.setLight(light);
        output.update(0.05, nullptr);
        CHECK(output.universes()[0][0] == 128 && output.universes()[0][1] == 255 && output.universes()[1][4] == 50);
        std::vector<std::vector<std::uint8_t>> art = drainAll(artnet);
        CHECK(art.size() == 2 && art[0][14] == 0 && art[0][18] == 128 && art[1][14] == 1 && art[1][18 + 4] == 50);
        CHECK(drainAll(sacn).size() == 2);

        light.pictureDark = true;
        output.setLight(light);
        output.update(0.05, nullptr);
        CHECK(output.dark() && output.universes()[0][0] == 0 && output.universes()[0][1] == 255 && output.universes()[1][4] == 0);
        dmx.blackoutLight = false;
        output.configure(dmx, VrchatConfig{});
        output.update(0.05, nullptr);
        CHECK(!output.dark() && output.universes()[0][0] == 128);
        light.pictureDark = false;
        light.lightDark = true;
        output.setLight(light);
        output.update(0.05, nullptr);
        CHECK(output.dark() && output.universes()[0][0] == 0);
        light.lightDark = false;
        output.setLight(light);

        dmx.input.toOutputs = false;
        output.configure(dmx, VrchatConfig{});
        drainAll(artnet);
        drainAll(sacn);
        output.update(0.05, nullptr);
        CHECK(output.universes()[1][4] == 50 && output.sentUniverses()[1][4] == 0);
        art = drainAll(artnet);
        const long zeros = std::count_if(art.begin(), art.end(), [](const std::vector<std::uint8_t>& packet) { return packet[14] == 1 && packet[18 + 4] == 0; });
        CHECK(zeros == 3 && art.size() == 4);
        drainAll(sacn);
    }
    const std::vector<std::vector<std::uint8_t>> art = drainAll(artnet);
    CHECK(art.size() == 3);
    for (const std::vector<std::uint8_t>& packet : art) {
        CHECK(packet[14] == 0 && std::all_of(packet.begin() + 18, packet.end(), [](std::uint8_t value) { return value == 0; }));
    }
    const std::vector<std::vector<std::uint8_t>> last = drainAll(sacn);
    CHECK(last.size() == 4);
    int terminated = 0;
    for (const std::vector<std::uint8_t>& packet : last) {
        SacnFrame frame;
        CHECK(parseSacn(packet.data(), packet.size(), frame) && frame.data[0] == 0 && frame.data[1] == 0);
        terminated += frame.terminated ? 1 : 0;
    }
    CHECK(terminated == 3);
}

void testQuietStandby() {
    UdpSocket artnet;
    UdpSocket sacn;
    std::string error;
    CHECK(artnet.openExclusive(46817, false, error));
    CHECK(sacn.openShared(kSacnPort, error));
    DmxConfig dmx;
    dmx.artnetEnabled = true;
    dmx.artnetPort = 46817;
    dmx.artSync = true;
    dmx.sacnEnabled = true;
    dmx.sacnMulticast = false;
    dmx.sacnHost = "127.0.0.1";
    DmxLane lamp;
    lamp.binding.fixed = 1.0f;
    dmx.lanes = {lamp};
    DmxCid cid{};
    const auto streams = [&]() {
        std::vector<std::vector<std::uint8_t>> packets = drainAll(sacn);
        std::erase_if(packets, [&](const std::vector<std::uint8_t>& packet) {
            SacnFrame frame;
            return !parseSacn(packet.data(), packet.size(), frame) || frame.cid != cid;
        });
        return packets;
    };
    const auto silent = [&]() {
        const bool noArtnet = drainAll(artnet).empty();
        return streams().empty() && noArtnet;
    };
    {
        StageOutput output;
        cid = output.cid();
        output.setQuiet(true);
        output.configure(dmx, VrchatConfig{});
        for (int i = 0; i < 20; ++i) {
            output.update(0.05, nullptr);
        }
        CHECK(silent());
        CHECK(output.quiet() && !output.artnetSending() && !output.sacnSending() && output.artnetPackets() == 0 && output.sacnPackets() == 0);
        CHECK(output.universes()[0][0] == 255);

        output.setQuiet(false);
        output.configure(dmx, VrchatConfig{});
        output.update(0.001, nullptr);
        const std::vector<std::vector<std::uint8_t>> art = drainAll(artnet);
        CHECK(art.size() == 2 && art[0].size() == 530 && art[0][18] == 255);
        const std::vector<std::vector<std::uint8_t>> stream = streams();
        SacnFrame frame;
        CHECK(stream.size() == 1 && parseSacn(stream[0].data(), stream[0].size(), frame) && frame.data[0] == 255 && !frame.terminated);

        output.setQuiet(true);
        output.update(0.05, nullptr);
        dmx.artnetFirstUniverse = 4;
        dmx.sacnFirstUniverse = 9;
        output.configure(dmx, VrchatConfig{});
        output.setTest(StageTest::Full);
        output.update(0.05, nullptr);
        output.setTest(StageTest::Off);
        dmx.lanes.clear();
        output.configure(dmx, VrchatConfig{});
        output.update(0.05, nullptr);
        dmx.artnetEnabled = false;
        dmx.sacnEnabled = false;
        output.configure(dmx, VrchatConfig{});
        output.update(0.05, nullptr);
        dmx.artnetEnabled = true;
        dmx.sacnEnabled = true;
        dmx.lanes = {lamp};
        output.configure(dmx, VrchatConfig{});
        output.update(0.05, nullptr);
        CHECK(silent());
    }
    CHECK(silent());
}

}

int main() {
    testParseSacn();
    testChannelSet();
    testTable();
    testMixer();
    testReceiverArtnet();
    testReceiverSacn();
    testOwnPackets();
#ifndef _WIN32
    testCutPackets();
    testReopen();
#endif
    testOutputLight();
    testQuietStandby();
    return testing::finish();
}
