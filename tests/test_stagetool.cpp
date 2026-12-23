#include "check.hpp"

#include "control/osc.hpp"
#include "control/stage_out.hpp"
#include "control/stage_probe.hpp"
#include "control/stage_profile_store.hpp"
#include "control/udp_socket.hpp"
#include "core/pixel_map.hpp"
#include "core/stage_toolkit.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace nvj;

DmxLane lane(const std::string& name, int universe, int channel, bool fine = false, int source = 0, float fixed = 0.0f) {
    DmxLane item;
    item.name = name;
    item.universe = universe;
    item.channel = channel;
    item.fine = fine;
    item.binding.source = source;
    item.binding.fixed = fixed;
    return item;
}

VrchatParam param(const std::string& name, VrchatType type, int source = 0, float fixed = 0.0f) {
    VrchatParam item;
    item.name = name;
    item.type = type;
    item.binding.source = source;
    item.binding.fixed = fixed;
    return item;
}

bool hasIssue(const std::vector<ToolIssue>& issues, const std::string& text) {
    return std::any_of(issues.begin(), issues.end(), [&text](const ToolIssue& item) { return item.text == text; });
}

const ToolIssue* findIssue(const std::vector<ToolIssue>& issues, const std::string& text) {
    for (const ToolIssue& item : issues) {
        if (item.text == text) {
            return &item;
        }
    }
    return nullptr;
}

int freePort() {
    static int next = 47000;
    for (int tries = 0; tries < 400; ++tries) {
        const int port = next++;
        if (next > 49200) {
            next = 47000;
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
    auto last = std::chrono::steady_clock::now();
    for (;;) {
        std::uint32_t from = 0;
        std::uint16_t port = 0;
        const int size = socket.receiveFrom(buffer, static_cast<int>(sizeof(buffer)), from, port);
        if (size > 0) {
            packets.emplace_back(buffer, buffer + size);
            ++count;
            last = std::chrono::steady_clock::now();
            continue;
        }
        if (std::chrono::steady_clock::now() - last > std::chrono::milliseconds(40)) {
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return count;
}

std::vector<unsigned char> pollReply(const unsigned char ip[4], int net, int sub, const std::string& shortName, const std::string& longName, const std::string& report, int numPorts, const unsigned char types[4], const unsigned char swOut[4], const unsigned char swIn[4]) {
    std::vector<unsigned char> p(239, 0);
    std::memcpy(p.data(), "Art-Net", 8);
    p[8] = 0x00;
    p[9] = 0x21;
    for (int i = 0; i < 4; ++i) {
        p[10 + i] = ip[i];
    }
    p[14] = 0x36;
    p[15] = 0x19;
    p[18] = static_cast<unsigned char>(net);
    p[19] = static_cast<unsigned char>(sub);
    p[23] = 0xd2;
    std::memcpy(p.data() + 26, shortName.data(), std::min<size_t>(shortName.size(), 17));
    std::memcpy(p.data() + 44, longName.data(), std::min<size_t>(longName.size(), 63));
    std::memcpy(p.data() + 108, report.data(), std::min<size_t>(report.size(), 63));
    p[172] = static_cast<unsigned char>(numPorts >> 8);
    p[173] = static_cast<unsigned char>(numPorts & 0xff);
    for (int i = 0; i < 4; ++i) {
        p[174 + i] = types[i];
        p[186 + i] = swIn[i];
        p[190 + i] = swOut[i];
    }
    return p;
}

void testInverseMapping() {
    for (const bool pad : {false, true}) {
        int hit = 0;
        for (int cell = 0; cell < kVrslCells; ++cell) {
            int universe = 0;
            int channel = 0;
            if (vrslChannelOfCell(cell, pad, universe, channel)) {
                ++hit;
                CHECK(universe >= 1 && universe <= kDmxUniverses);
                CHECK(channel >= 1 && channel <= kDmxChannels);
                CHECK(vrslCell(universe, channel, pad) == cell);
            }
        }
        int forward = 0;
        for (int u = 1; u <= kDmxUniverses; ++u) {
            for (int c = 1; c <= kDmxChannels; ++c) {
                const int cell = vrslCell(u, c, pad);
                if (cell < 0) {
                    continue;
                }
                ++forward;
                int universe = 0;
                int channel = 0;
                CHECK(vrslChannelOfCell(cell, pad, universe, channel));
                CHECK(universe == u && channel == c);
            }
        }
        CHECK(hit == forward);
        CHECK(hit == (pad ? 3 * 512 : kVrslCells));
    }
    int universe = 7;
    int channel = 7;
    CHECK(!vrslChannelOfCell(-1, false, universe, channel));
    CHECK(!vrslChannelOfCell(kVrslCells, false, universe, channel));
    CHECK(!vrslChannelOfCell(kVrslCells + 100, true, universe, channel));
    CHECK(universe == 7 && channel == 7);
    CHECK(vrslChannelOfCell(0, false, universe, channel) && universe == 1 && channel == 1);
    CHECK(vrslChannelOfCell(512, false, universe, channel) && universe == 2 && channel == 1);
    CHECK(vrslChannelOfCell(1559, false, universe, channel) && universe == 4 && channel == 24);
    CHECK(vrslChannelOfCell(520, true, universe, channel) && universe == 2 && channel == 1);
    CHECK(!vrslChannelOfCell(512, true, universe, channel));
    CHECK(!vrslChannelOfCell(519, true, universe, channel));
    CHECK(vrslChannelOfCell(511, true, universe, channel) && universe == 1 && channel == 512);
    CHECK(!vrslChannelOfCell(1559, true, universe, channel));
}

void testMapReport() {
    DmxConfig dmx;
    dmx.artnetNet = 1;
    dmx.artnetFirstUniverse = 5;
    dmx.lanes = {lane("Pan", 1, 1), lane("Tilt", 1, 14), lane("Dim", 2, 3, true), lane("Late", 4, 100)};
    const StageMapReport report = buildStageMapReport(dmx);
    CHECK(report.rows.size() == 4);
    CHECK(report.rows[0].cell == 0 && report.rows[0].column == 0 && report.rows[0].row == 0);
    CHECK(report.rows[1].cell == 13 && report.rows[1].column == 1 && report.rows[1].row == 0);
    CHECK(report.rows[2].cell == 520 + 2 && report.rows[2].fineCell == 520 + 3);
    CHECK(report.rows[2].column == 40 && report.rows[2].row == 2);
    CHECK(report.rows[0].artnetUniverse == ((1 << 8) | 5));
    CHECK(report.rows[2].artnetUniverse == ((1 << 8) | 6));
    CHECK(report.rows[3].artnetUniverse == ((1 << 8) | 8));
    CHECK(report.rows[3].cell == -1);
    CHECK(report.rows[0].fineCell == -1);
    CHECK(report.usedChannels == 5);
    CHECK(report.usedUniverses == 3);
    CHECK(report.usedCells == 4);
    CHECK(report.laneAtChannel(1, 1) == 0);
    CHECK(report.laneAtChannel(2, 3) == 2);
    CHECK(report.laneAtChannel(2, 4) == 2);
    CHECK(report.laneAtChannel(2, 5) == -1);
    CHECK(report.laneAtChannel(0, 1) == -1);
    CHECK(report.laneAtChannel(1, 513) == -1);
    CHECK(report.laneAtChannel(5, 1) == -1);
    const ToolIssue* none = findIssue(report.issues, "This channel has no block in the strip with this layout");
    CHECK(none != nullptr);
    if (none != nullptr) {
        CHECK(none->level == StageLevel::Info);
        CHECK(none->lane == 3);
        CHECK(none->detail == "Late (4/100)");
    }
    dmx.stripEnabled = true;
    const StageMapReport strip = buildStageMapReport(dmx);
    const ToolIssue* warn = findIssue(strip.issues, "This channel has no block in the strip with this layout");
    CHECK(warn != nullptr && warn->level == StageLevel::Warning);

    dmx.stripPadUniverses = true;
    const StageMapReport padded = buildStageMapReport(dmx);
    CHECK(padded.rows[2].cell == 520 + 2);
    CHECK(padded.rows[3].cell == -1);

    DmxConfig clash;
    clash.lanes = {lane("A", 1, 5), lane("B", 1, 5), lane("C", 1, 9, true), lane("D", 1, 10)};
    const StageMapReport clashed = buildStageMapReport(clash);
    const ToolIssue* same = findIssue(clashed.issues, "Two rows write the same channel");
    CHECK(same != nullptr);
    if (same != nullptr) {
        CHECK(same->detail == "A + B (1/5)");
        CHECK(same->lane == 1);
        CHECK(same->level == StageLevel::Warning);
    }
    const ToolIssue* wide = findIssue(clashed.issues, "Two rows write the same channel");
    CHECK(wide != nullptr);
    CHECK(clashed.laneAtChannel(1, 5) == 1);
    CHECK(clashed.laneAtChannel(1, 10) == 3);
    CHECK(clashed.usedChannels == 3);

    DmxConfig low;
    low.lanes = {lane("Pre", 1, 20), lane("Wide", 1, 19, true)};
    const StageMapReport lowReport = buildStageMapReport(low);
    CHECK(hasIssue(lowReport.issues, "A 16 bit row also writes the next channel, which another row uses"));
    CHECK(lowReport.laneAtChannel(1, 20) == 1);

    DmxConfig edge;
    edge.stripEnabled = true;
    edge.stripPadUniverses = false;
    edge.lanes = {lane("Edge", 4, 24, true), lane("Beyond", 4, 25)};
    const StageMapReport edgeReport = buildStageMapReport(edge);
    CHECK(edgeReport.rows[0].cell == 1559);
    CHECK(edgeReport.rows[0].fineCell == -1);
    const ToolIssue* second = findIssue(edgeReport.issues, "The second byte of this 16 bit row has no block in the strip with this layout");
    CHECK(second != nullptr && second->level == StageLevel::Warning);
    if (second != nullptr) {
        CHECK(second->detail == "Edge (4/25)");
    }
    CHECK(hasIssue(edgeReport.issues, "This channel has no block in the strip with this layout"));

    DmxConfig outOfRange;
    outOfRange.lanes = {lane("Wild", 9, 9999)};
    const StageMapReport wild = buildStageMapReport(outOfRange);
    CHECK(wild.rows.size() == 1 && wild.rows[0].universe == kDmxUniverses && wild.rows[0].channel == kDmxChannels);

    DmxConfig many;
    for (int i = 0; i < 400; ++i) {
        many.lanes.push_back(lane("L" + std::to_string(i), 1 + i % 4, 1 + i % 512));
    }
    const StageMapReport capped = buildStageMapReport(many);
    CHECK(capped.rows.size() == kMaxDmxLanes);
    const StageMapReport empty = buildStageMapReport(DmxConfig{});
    CHECK(empty.rows.empty() && empty.issues.empty() && empty.usedChannels == 0 && empty.usedUniverses == 0 && empty.usedCells == 0);
}

void testChecks() {
    DmxConfig dmx;
    VrchatConfig vrchat;
    StageMapReport map = buildStageMapReport(dmx);
    StageCheckInput input;
    input.dmx = &dmx;
    input.vrchat = &vrchat;
    input.map = &map;
    std::vector<ToolIssue> checks = buildStageChecks(input);
    CHECK(checks.size() == 1);
    CHECK(checks.back().text == "The block order follows the public VRSL shader and HNode. It was not tried in a real VRSL world.");
    CHECK(checks.back().level == StageLevel::Info);

    input.testRunning = true;
    checks = buildStageChecks(input);
    CHECK(hasIssue(checks, "A test pattern is running. The channels below are ignored."));
    input.testRunning = false;

    dmx.stripEnabled = true;
    input.outputWidth = 1280;
    checks = buildStageChecks(input);
    CHECK(hasIssue(checks, "The output width is not a multiple of 120, so the blocks will not be whole pixels. 1920 x 1080 fits exactly."));
    CHECK(hasIssue(checks, "Art-Net or the strip is on, but no channel rows are set"));
    input.outputWidth = 1920;
    checks = buildStageChecks(input);
    CHECK(!hasIssue(checks, "The output width is not a multiple of 120, so the blocks will not be whole pixels. 1920 x 1080 fits exactly."));
    dmx.stripEnabled = false;
    input.outputWidth = 1280;
    CHECK(!hasIssue(buildStageChecks(input), "The output width is not a multiple of 120, so the blocks will not be whole pixels. 1920 x 1080 fits exactly."));
    input.outputWidth = 1920;

    dmx.artnetEnabled = true;
    dmx.artnetHost = "192.168.1.255";
    checks = buildStageChecks(input);
    CHECK(hasIssue(checks, "The Art-Net address looks like a broadcast address, so every node in that network gets the data"));
    CHECK(!hasIssue(checks, "Data is sent to another address. Only use addresses in a network you trust."));
    dmx.artnetHost = "192.168.1.20";
    dmx.artnetPort = 6455;
    checks = buildStageChecks(input);
    CHECK(hasIssue(checks, "Data is sent to another address. Only use addresses in a network you trust."));
    CHECK(hasIssue(checks, "The Art-Net port is not the usual 6454"));
    dmx.artnetHost = "localhost";
    dmx.artnetPort = 6454;
    checks = buildStageChecks(input);
    CHECK(!hasIssue(checks, "Data is sent to another address. Only use addresses in a network you trust."));
    CHECK(!hasIssue(checks, "The Art-Net port is not the usual 6454"));
    CHECK(hasIssue(checks, "Art-Net or the strip is on, but no channel rows are set"));
    input.testRunning = true;
    CHECK(!hasIssue(buildStageChecks(input), "Art-Net or the strip is on, but no channel rows are set"));
    input.testRunning = false;
    dmx.artnetEnabled = false;
    dmx.artnetHost = "10.1.2.255";
    CHECK(!hasIssue(buildStageChecks(input), "The Art-Net address looks like a broadcast address, so every node in that network gets the data"));

    vrchat.enabled = true;
    checks = buildStageChecks(input);
    CHECK(hasIssue(checks, "VRChat output is on, but no parameters are set"));
    vrchat.params = {param("Bass", VrchatType::Float)};
    vrchat.host = "192.168.5.9";
    vrchat.port = 9005;
    checks = buildStageChecks(input);
    CHECK(!hasIssue(checks, "VRChat output is on, but no parameters are set"));
    CHECK(hasIssue(checks, "Data is sent to another address. Only use addresses in a network you trust."));
    CHECK(hasIssue(checks, "VRChat listens on port 9000 unless it was started with the --osc option"));
    vrchat.enabled = false;
    checks = buildStageChecks(input);
    CHECK(!hasIssue(checks, "VRChat listens on port 9000 unless it was started with the --osc option"));
    CHECK(!hasIssue(checks, "Data is sent to another address. Only use addresses in a network you trust."));
    vrchat.chat = true;
    vrchat.params.clear();
    checks = buildStageChecks(input);
    CHECK(hasIssue(checks, "Data is sent to another address. Only use addresses in a network you trust."));
    CHECK(!hasIssue(checks, "VRChat output is on, but no parameters are set"));
    vrchat.enabled = true;
    CHECK(!hasIssue(buildStageChecks(input), "VRChat output is on, but no parameters are set"));
    vrchat.enabled = false;
    vrchat.chat = false;

    input.pixelConflicts = {"1, 2"};
    checks = buildStageChecks(input);
    const ToolIssue* conflict = findIssue(checks, "An Art-Net universe is also used by the DMX channels in Settings, Stage: ");
    CHECK(conflict != nullptr && conflict->detail == "1, 2" && conflict->level == StageLevel::Warning);

    DmxConfig busy;
    busy.stripEnabled = true;
    busy.lanes = {lane("A", 1, 5), lane("B", 1, 5), lane("N", 4, 300)};
    StageMapReport busyMap = buildStageMapReport(busy);
    input.dmx = &busy;
    input.map = &busyMap;
    input.testRunning = true;
    input.outputWidth = 1000;
    input.pixelConflicts = {"3"};
    checks = buildStageChecks(input);
    CHECK(checks.size() >= 6);
    for (size_t i = 1; i < checks.size(); ++i) {
        CHECK(static_cast<int>(checks[i - 1].level) >= static_cast<int>(checks[i].level) || i == checks.size() - 1);
    }
    CHECK(checks.back().level == StageLevel::Info);
    CHECK(checks.back().text == "The block order follows the public VRSL shader and HNode. It was not tried in a real VRSL world.");
    input.map = nullptr;
    CHECK(buildStageChecks(input).size() >= 4);
    input.dmx = nullptr;
    input.vrchat = nullptr;
    CHECK(buildStageChecks(input).size() >= 1);

    CHECK(isLoopbackHost("localhost"));
    CHECK(isLoopbackHost("127.0.0.1"));
    CHECK(isLoopbackHost("127.9.9.9"));
    CHECK(!isLoopbackHost("128.0.0.1"));
    CHECK(!isLoopbackHost("10.0.0.1"));
    CHECK(isBroadcastHost("2.255.255.255"));
    CHECK(isBroadcastHost("192.168.0.255"));
    CHECK(!isBroadcastHost("192.168.0.25"));
    CHECK(!isBroadcastHost("localhost"));
    CHECK(!isBroadcastHost("host.255"));
    CHECK(!isBroadcastHost(""));
}

void testWire() {
    VrchatWire a = vrchatWire(VrchatType::Float, 0.4f);
    CHECK(std::fabs(a.number - 0.4f) < 1e-6f && a.whole == 102 && !a.on);
    CHECK(describeVrchatWire(a) == "0.400");
    VrchatWire b = vrchatWire(VrchatType::Int, 1.0f);
    CHECK(b.whole == 255 && b.on);
    CHECK(describeVrchatWire(b) == "255");
    VrchatWire c = vrchatWire(VrchatType::Bool, 0.5f);
    CHECK(c.on);
    CHECK(describeVrchatWire(c) == "true");
    VrchatWire d = vrchatWire(VrchatType::Bool, 0.499f);
    CHECK(!d.on);
    CHECK(describeVrchatWire(d) == "false");
    CHECK(vrchatWire(VrchatType::Int, 0.0f).whole == 0);
    CHECK(vrchatWire(VrchatType::Int, 0.5f).whole == 128);
    CHECK(vrchatAddress("Bass") == "/avatar/parameters/Bass");
}

void testPreviewMatchesSender() {
    VrchatConfig vrchat;
    vrchat.params = {param("Level", VrchatType::Float, 4), param("Kick", VrchatType::Bool, 5), param("Step", VrchatType::Int, 4), param("Fixed", VrchatType::Float, 0, 0.25f), param("Invalid name", VrchatType::Float)};
    vrchat.params[1].binding.invert = true;
    vrchat.params[3].binding.low = 0.2f;
    vrchat.params[3].binding.high = 0.9f;
    for (const float amount : {0.0f, 0.13f, 0.5f, 0.77f, 1.0f}) {
        auto source = [amount](int id) { return id == 4 ? amount : (id == 5 ? 1.0f - amount : 0.0f); };
        const std::vector<StageParamRow> rows = previewVrchatParams(vrchat, source);
        StageOutput output;
        DmxConfig dmx;
        VrchatConfig clean = vrchat;
        output.configure(dmx, clean);
        VrchatConfig normalized = clean;
        normalizeVrchat(normalized);
        const std::vector<OscMessage> sent = output.composeVrchat(source, true);
        CHECK(rows.size() == 4);
        CHECK(sent.size() == 0 || sent.size() == rows.size());
        StageOutput live;
        normalized.enabled = true;
        normalized.port = 9;
        live.configure(dmx, normalized);
        const std::vector<OscMessage> messages = live.composeVrchat(source, true);
        CHECK(messages.size() == rows.size());
        for (size_t i = 0; i < std::min(messages.size(), rows.size()); ++i) {
            CHECK(messages[i].address == rows[i].address);
            CHECK(messages[i].arguments.size() == 1);
            const OscArgument& argument = messages[i].arguments[0];
            if (rows[i].type == VrchatType::Float) {
                CHECK(argument.type == OscArgument::Type::Float);
                char text[32];
                std::snprintf(text, sizeof(text), "%.3f", static_cast<double>(argument.number));
                CHECK(rows[i].sent == text);
            } else if (rows[i].type == VrchatType::Int) {
                CHECK(argument.type == OscArgument::Type::Int);
                CHECK(rows[i].sent == std::to_string(static_cast<int>(std::lround(argument.number))));
            } else {
                CHECK(argument.type == OscArgument::Type::True || argument.type == OscArgument::Type::False);
                CHECK(rows[i].sent == (argument.type == OscArgument::Type::True ? "true" : "false"));
            }
        }
    }
    CHECK(previewVrchatParams(VrchatConfig{}, nullptr).empty());
    VrchatConfig one;
    one.params = {param("A", VrchatType::Float, 3)};
    const std::vector<StageParamRow> noSource = previewVrchatParams(one, nullptr);
    CHECK(noSource.size() == 1 && noSource[0].value == 0.0f && noSource[0].sent == "0.000");
}

void testPatterns() {
    DmxUniverses out{};
    fillDmxSingle(out, 2, 100, 200);
    int lit = 0;
    for (int u = 0; u < kDmxUniverses; ++u) {
        for (int c = 0; c < kDmxChannels; ++c) {
            if (out[static_cast<size_t>(u)][static_cast<size_t>(c)] != 0) {
                ++lit;
                CHECK(u == 1 && c == 99 && out[1][99] == 200);
            }
        }
    }
    CHECK(lit == 1);
    fillDmxSingle(out, kDmxUniverses + 1, 1, 255);
    CHECK(std::all_of(out.begin(), out.end(), [](const auto& universe) { return std::all_of(universe.begin(), universe.end(), [](std::uint8_t v) { return v == 0; }); }));
    fillDmxSingle(out, 1, 600, 255);
    CHECK(out[0][0] == 0 && out[0][511] == 0);
    fillDmxSingle(out, 1, 1, 999);
    CHECK(out[0][0] == 255);
    fillDmxSingle(out, 1, 1, -5);
    CHECK(out[0][0] == 0);

    for (const bool pad : {false, true}) {
        for (int sector = 1; sector <= kStageSectors; ++sector) {
            fillDmxSector(out, sector, pad, 255);
            std::vector<std::uint8_t> grid(static_cast<size_t>(kVrslCells), 0);
            renderVrslGrid(out, pad, grid.data());
            int litCells = 0;
            for (int r = 0; r < kVrslRows; ++r) {
                for (int col = 0; col < kVrslColumns; ++col) {
                    const std::uint8_t value = grid[static_cast<size_t>(r) * kVrslColumns + static_cast<size_t>(col)];
                    if (value != 0) {
                        ++litCells;
                        CHECK(col == sector - 1);
                    }
                }
            }
            int fu = 0;
            int fc = 0;
            int lu = 0;
            int lc = 0;
            const int count = stripSectorChannels(sector, pad, fu, fc, lu, lc);
            CHECK(litCells == count);
            int channelsLit = 0;
            for (const auto& universe : out) {
                for (const std::uint8_t v : universe) {
                    channelsLit += v != 0 ? 1 : 0;
                }
            }
            CHECK(channelsLit == count);
        }
    }
    int fu = 0;
    int fc = 0;
    int lu = 0;
    int lc = 0;
    CHECK(stripSectorChannels(1, false, fu, fc, lu, lc) == 13 && fu == 1 && fc == 1 && lu == 1 && lc == 13);
    CHECK(stripSectorChannels(40, false, fu, fc, lu, lc) == 13 && fu == 1 && fc == 508 && lu == 2 && lc == 8);
    CHECK(stripSectorChannels(40, true, fu, fc, lu, lc) == 5 && fc == 508 && lc == 512);
    CHECK(stripSectorChannels(41, true, fu, fc, lu, lc) == 13 && fu == 2 && fc == 1 && lc == 13);
    CHECK(stripSectorChannels(0, false, fu, fc, lu, lc) == 0);
    CHECK(stripSectorChannels(121, false, fu, fc, lu, lc) == 0);
    CHECK(stripSectorChannels(40, false, fu, fc, lu, lc) == 13);
    fillDmxSector(out, 0, false, 255);
    CHECK(std::all_of(out.begin(), out.end(), [](const auto& universe) { return std::all_of(universe.begin(), universe.end(), [](std::uint8_t v) { return v == 0; }); }));

    const std::array<int, 4> corners = stripCornerCells();
    CHECK(corners[0] == 0 && corners[1] == 12 && corners[2] == 1547 && corners[3] == 1559);
    for (const bool pad : {false, true}) {
        fillDmxCorners(out, pad, 255);
        std::vector<std::uint8_t> grid(static_cast<size_t>(kVrslCells), 0);
        renderVrslGrid(out, pad, grid.data());
        int litCells = 0;
        for (int r = 0; r < kVrslRows; ++r) {
            for (int col = 0; col < kVrslColumns; ++col) {
                if (grid[static_cast<size_t>(r) * kVrslColumns + static_cast<size_t>(col)] != 0) {
                    ++litCells;
                    CHECK((col == 0 || col == kVrslColumns - 1) && (r == 0 || r == kVrslRows - 1));
                }
            }
        }
        CHECK(litCells == (pad ? 3 : 4));
    }
}

void testOutputPatterns() {
    DmxConfig dmx;
    dmx.stripPadUniverses = true;
    VrchatConfig vrchat;
    StageOutput output;
    output.configure(dmx, vrchat);
    auto source = [](int) { return 0.0f; };
    StageTestParams params;
    params.universe = 2;
    params.channel = 7;
    params.value = 180;
    output.setTestParams(params);
    output.setTest(StageTest::Single);
    output.update(0.02, source);
    CHECK(output.universes()[1][6] == 180);
    int lit = 0;
    for (const auto& universe : output.universes()) {
        for (const std::uint8_t v : universe) {
            lit += v != 0 ? 1 : 0;
        }
    }
    CHECK(lit == 1);
    const int cell = vrslCell(2, 7, true);
    int column = 0;
    int row = 0;
    vrslPixel(cell, column, row);
    CHECK(output.strip()[(row * kVrslColumns + column) * 3] == 180);
    int gridLit = 0;
    for (int i = 0; i < kVrslCells; ++i) {
        gridLit += output.strip()[(i) * 3] != 0 ? 1 : 0;
    }
    CHECK(gridLit == 1);

    params.sector = 41;
    params.value = 255;
    output.setTestParams(params);
    output.setTest(StageTest::Sector);
    output.update(0.02, source);
    int sectorLit = 0;
    for (int r = 0; r < kVrslRows; ++r) {
        sectorLit += output.strip()[(r * kVrslColumns + 40) * 3] == 255 ? 1 : 0;
    }
    CHECK(sectorLit == 13);
    CHECK(output.universes()[1][0] == 255 && output.universes()[1][12] == 255 && output.universes()[1][13] == 0);

    output.setTest(StageTest::Corners);
    output.update(0.02, source);
    CHECK(output.strip()[(0) * 3] == 255);
    CHECK(output.strip()[(12 * kVrslColumns) * 3] == 255);
    CHECK(output.strip()[(kVrslColumns - 1) * 3] == 255);
    CHECK(output.strip()[(12 * kVrslColumns + kVrslColumns - 1) * 3] == 0);

    dmx.stripPadUniverses = false;
    output.configure(dmx, vrchat);
    output.update(0.02, source);
    CHECK(output.strip()[(12 * kVrslColumns + kVrslColumns - 1) * 3] == 255);

    DmxConfig upright = dmx;
    upright.stripPadUniverses = true;
    upright.stripSide = StripSide::Right;
    output.configure(upright, vrchat);
    output.update(0.02, source);
    for (const int sector : {0, kVrslVerticalSectors - 1}) {
        CHECK(output.strip()[sector * 3] == 255 && output.strip()[(12 * kVrslColumns + sector) * 3] == 255);
    }
    output.configure(dmx, vrchat);

    StageTestParams wild;
    wild.universe = 99;
    wild.channel = -4;
    wild.sector = 4000;
    wild.value = 9999;
    output.setTestParams(wild);
    CHECK(output.testParams().universe == kDmxUniverses && output.testParams().channel == 1 && output.testParams().sector == kVrslColumns && output.testParams().value == 255);
    wild.universe = -3;
    wild.channel = 9999;
    wild.sector = -1;
    wild.value = -9;
    output.setTestParams(wild);
    CHECK(output.testParams().universe == 1 && output.testParams().channel == kDmxChannels && output.testParams().sector == 1 && output.testParams().value == 0);

    output.setTest(StageTest::Off);
    output.update(0.02, source);
    CHECK(output.test() == StageTest::Off);
    CHECK(std::all_of(output.universes().begin(), output.universes().end(), [](const auto& universe) { return std::all_of(universe.begin(), universe.end(), [](std::uint8_t v) { return v == 0; }); }));

    nvj::UdpSocket receiver;
    std::string error;
    const int port = freePort();
    CHECK(receiver.open(port, false, error));
    DmxConfig sending;
    sending.artnetEnabled = true;
    sending.artnetHost = "127.0.0.1";
    sending.artnetPort = port;
    sending.artnetRate = 44;
    StageOutput sender;
    sender.configure(sending, vrchat);
    sender.setTestParams(params);
    sender.setTest(StageTest::Single);
    sender.update(0.05, source);
    std::vector<std::vector<unsigned char>> packets;
    CHECK(drain(receiver, packets) == kDmxUniverses);
    sender.setTest(StageTest::Off);
    sender.update(0.05, source);
    packets.clear();
    CHECK(drain(receiver, packets) == kDmxUniverses * 3);
    CHECK(std::all_of(packets.begin(), packets.end(), [](const std::vector<unsigned char>& packet) { return packet.size() > 18 && std::all_of(packet.begin() + 18, packet.end(), [](unsigned char v) { return v == 0; }); }));
    sender.update(0.05, source);
    packets.clear();
    CHECK(drain(receiver, packets) == 0);
}

void testOffByDefault() {
    StageOutput output;
    CHECK(!output.artnetSending());
    CHECK(!output.vrchatSending());
    CHECK(output.test() == StageTest::Off);
    DmxConfig dmx;
    VrchatConfig vrchat;
    output.configure(dmx, vrchat);
    output.setTest(StageTest::Corners);
    output.update(0.5, [](int) { return 1.0f; });
    CHECK(!output.artnetSending());
    CHECK(!output.vrchatSending());
    CHECK(output.artnetPackets() == 0 && output.vrchatPackets() == 0);
}

DmxConfig sampleDmx() {
    DmxConfig dmx;
    dmx.artnetEnabled = true;
    dmx.artnetHost = "192.168.4.20";
    dmx.artnetPort = 6454;
    dmx.artnetNet = 2;
    dmx.artnetFirstUniverse = 3;
    dmx.artnetRate = 25;
    dmx.stripEnabled = true;
    dmx.stripAtTop = false;
    dmx.stripPadUniverses = true;
    dmx.lanes = {lane("Dimmer", 1, 1, false, 4), lane("Pan", 1, 2, true, 7), lane("Fixed", 2, 10, false, 0, 0.5f)};
    dmx.lanes[0].binding.low = 0.1f;
    dmx.lanes[0].binding.high = 0.8f;
    dmx.lanes[1].binding.invert = true;
    return dmx;
}

VrchatConfig sampleVrchat() {
    VrchatConfig vrchat;
    vrchat.enabled = true;
    vrchat.host = "192.168.4.30";
    vrchat.port = 9000;
    vrchat.rate = 40;
    vrchat.params = {param("Bass", VrchatType::Float, 1), param("Beat", VrchatType::Bool, 9), param("Mode", VrchatType::Int, 0, 0.5f)};
    return vrchat;
}

void testProfiles() {
    const DmxConfig dmx = sampleDmx();
    const VrchatConfig vrchat = sampleVrchat();
    StageProfile profile = captureStageProfile("  Club A  ", "main room", dmx, vrchat, false);
    CHECK(profile.name == "Club A");
    CHECK(profile.note == "main room");
    CHECK(!profile.dmx.artnetEnabled && !profile.dmx.stripEnabled && !profile.vrchat.enabled);
    CHECK(profile.dmx.artnetHost == "127.0.0.1" && profile.dmx.artnetPort == 6454);
    CHECK(profile.vrchat.host == "127.0.0.1" && profile.vrchat.port == 9000);
    CHECK(profile.dmx.lanes.size() == 3 && profile.vrchat.params.size() == 3);

    StageProfile withTargets = captureStageProfile("Club B", "", dmx, vrchat, true);
    CHECK(withTargets.targets);
    CHECK(withTargets.dmx.artnetHost == "192.168.4.20" && withTargets.vrchat.host == "192.168.4.30");
    CHECK(!withTargets.dmx.artnetEnabled && !withTargets.vrchat.enabled);

    VrchatConfig chatting = vrchat;
    chatting.enabled = false;
    chatting.chat = true;
    chatting.chatText = "{title} {dj}";
    CHECK(captureStageProfile("Club B", "", dmx, chatting, true) == withTargets);
    DmxConfig ignored = dmx;
    const VrchatConfig before = chatting;
    CHECK(!applyStageProfile(profile, ignored, chatting).vrchatSwitchedOff && chatting == before);
    CHECK(!applyStageProfile(withTargets, ignored, chatting).vrchatSwitchedOff && chatting == before);
    chatting.host = "192.168.4.99";
    CHECK(applyStageProfile(withTargets, ignored, chatting).vrchatSwitchedOff);
    CHECK(!chatting.chat && !chatting.enabled && chatting.chatText == "{title} {dj}" && chatting.host == "192.168.4.30");

    DmxConfig liveDmx;
    VrchatConfig liveVrchat;
    liveDmx.artnetEnabled = true;
    liveDmx.artnetHost = "10.0.0.5";
    liveDmx.artnetPort = 6454;
    liveDmx.stripEnabled = true;
    liveVrchat.enabled = true;
    liveVrchat.host = "127.0.0.1";
    liveVrchat.port = 9000;
    liveDmx.lanes = {lane("Old", 4, 4)};
    liveVrchat.params = {param("Old", VrchatType::Float)};

    DmxConfig a = liveDmx;
    VrchatConfig b = liveVrchat;
    StageApplyReport report = applyStageProfile(profile, a, b);
    CHECK(report.lanesBefore == 1 && report.lanesAfter == 3 && report.paramsBefore == 1 && report.paramsAfter == 3);
    CHECK(!report.targetsApplied && !report.artnetSwitchedOff && !report.vrchatSwitchedOff);
    CHECK(report.layoutChanged);
    CHECK(a.artnetEnabled && a.stripEnabled && b.enabled);
    CHECK(a.artnetHost == "10.0.0.5" && b.host == "127.0.0.1");
    CHECK(a.lanes == profile.dmx.lanes);
    CHECK(b.params == profile.vrchat.params);
    CHECK(a.artnetNet == 2 && a.artnetFirstUniverse == 3 && a.artnetRate == 25 && !a.stripAtTop && a.stripPadUniverses);
    CHECK(b.rate == 40);

    a = liveDmx;
    b = liveVrchat;
    report = applyStageProfile(withTargets, a, b);
    CHECK(report.targetsApplied && report.artnetSwitchedOff && report.vrchatSwitchedOff);
    CHECK(!a.artnetEnabled);
    CHECK(a.stripEnabled);
    CHECK(a.artnetHost == "192.168.4.20" && b.host == "192.168.4.30");
    CHECK(b.enabled == false);

    a = liveDmx;
    b = liveVrchat;
    a.artnetHost = "192.168.4.20";
    b.host = "192.168.4.30";
    report = applyStageProfile(withTargets, a, b);
    CHECK(report.targetsApplied && !report.artnetSwitchedOff && !report.vrchatSwitchedOff);
    CHECK(a.artnetEnabled && b.enabled);

    a = liveDmx;
    a.artnetPort = 6455;
    b = liveVrchat;
    report = applyStageProfile(withTargets, a, b);
    CHECK(report.artnetSwitchedOff && !a.artnetEnabled);

    DmxConfig off;
    VrchatConfig offVrchat;
    applyStageProfile(withTargets, off, offVrchat);
    CHECK(!off.artnetEnabled && !off.stripEnabled && !offVrchat.enabled);
    applyStageProfile(profile, off, offVrchat);
    CHECK(!off.artnetEnabled && !off.stripEnabled && !offVrchat.enabled);

    StageProfileSet set;
    CHECK(addStageProfile(set, profile, false));
    CHECK(!addStageProfile(set, profile, false));
    CHECK(set.profiles.size() == 1);
    StageProfile changed = profile;
    changed.note = "second";
    CHECK(addStageProfile(set, changed, true));
    CHECK(set.profiles.size() == 1 && set.profiles[0].note == "second");
    CHECK(set.find("Club A") == 0 && set.find("nope") < 0);
    CHECK(uniqueStageProfileName(set, "Club A") == "Club A 2");
    CHECK(uniqueStageProfileName(set, "  ") == "Profile");
    CHECK(uniqueStageProfileName(set, "Fresh") == "Fresh");
    CHECK(addStageProfile(set, withTargets, false));
    CHECK(renameStageProfile(set, "Club B", "Club C"));
    CHECK(set.find("Club C") == 1 && set.find("Club B") < 0);
    CHECK(!renameStageProfile(set, "Club C", "Club A"));
    CHECK(!renameStageProfile(set, "Club C", "   "));
    CHECK(!renameStageProfile(set, "ghost", "Other"));
    CHECK(renameStageProfile(set, "Club C", "Club C"));
    CHECK(removeStageProfile(set, "Club C"));
    CHECK(!removeStageProfile(set, "Club C"));
    CHECK(set.profiles.size() == 1);

    StageProfileSet full;
    for (int i = 0; i < kStageProfileMax; ++i) {
        StageProfile p = captureStageProfile("P" + std::to_string(i), "", dmx, vrchat, false);
        CHECK(addStageProfile(full, p, false));
    }
    CHECK(full.profiles.size() == static_cast<size_t>(kStageProfileMax));
    CHECK(!addStageProfile(full, captureStageProfile("One more", "", dmx, vrchat, false), false));
    CHECK(addStageProfile(full, captureStageProfile("P3", "again", dmx, vrchat, false), true));
    CHECK(full.profiles.size() == static_cast<size_t>(kStageProfileMax));

    CHECK(cleanStageProfileName("a\tb\n") == "ab");
    CHECK(cleanStageProfileName(std::string(100, 'x')).size() == kStageProfileNameMax);
    CHECK(cleanStageProfileName(std::string(47, 'x') + "   y").size() == 47);
    CHECK(cleanStageProfileName("   ").empty());
    CHECK(cleanStageProfileName("").empty());
    const std::string longBase(48, 'n');
    StageProfileSet longSet;
    addStageProfile(longSet, captureStageProfile(longBase, "", dmx, vrchat, false), false);
    const std::string unique = uniqueStageProfileName(longSet, longBase);
    CHECK(unique.size() == kStageProfileNameMax && unique.substr(unique.size() - 2) == " 2");

    StageProfile messy;
    messy.name = "";
    messy.note = std::string(500, 'z') + "\x01";
    messy.dmx.artnetEnabled = true;
    messy.dmx.stripEnabled = true;
    messy.vrchat.enabled = true;
    messy.dmx.artnetRate = 9000;
    normalizeStageProfile(messy);
    CHECK(messy.name == "Profile");
    CHECK(messy.note.size() == kStageProfileNoteMax);
    CHECK(!messy.dmx.artnetEnabled && !messy.dmx.stripEnabled && !messy.vrchat.enabled);
    CHECK(messy.dmx.artnetRate == 44);
}

void testProfileJson() {
    StageProfileSet set;
    addStageProfile(set, captureStageProfile("Club A", "main room", sampleDmx(), sampleVrchat(), false), false);
    addStageProfile(set, captureStageProfile("Club B", "with targets", sampleDmx(), sampleVrchat(), true), false);
    const std::string text = stageProfilesToJson(set);
    CHECK(text.size() < kStageProfilesFileMax);
    StageProfileSet back;
    CHECK(stageProfilesFromJson(text, back));
    CHECK(back == set);
    CHECK(text.find("192.168.4.20") != std::string::npos);
    const size_t first = text.find("192.168.4.20");
    CHECK(text.find("192.168.4.20", first + 1) == std::string::npos);

    StageProfile one = set.profiles[1];
    const std::string exported = stageProfileExport(one);
    StageProfile imported;
    CHECK(stageProfileImport(exported, imported));
    CHECK(imported == one);
    CHECK(!stageProfileImport(text, imported));
    CHECK(!stageProfilesFromJson(exported, back));
    CHECK(!stageProfilesFromJson("", back));
    CHECK(!stageProfilesFromJson("[]", back));
    CHECK(!stageProfilesFromJson("{}", back));
    CHECK(!stageProfileImport("{\"format\":\"nyrexvj-stage-profile\",\"version\":1}", imported));
    CHECK(!stageProfileImport(std::string(kStageProfileOneMax + 1, ' '), imported));
    CHECK(!stageProfilesFromJson(std::string(kStageProfilesFileMax + 1, ' '), back));

    auto mutate = [&text](const std::string& from, const std::string& to) {
        std::string copy = text;
        const size_t at = copy.find(from);
        if (at != std::string::npos) {
            copy.replace(at, from.size(), to);
        }
        return copy;
    };
    StageProfileSet probe;
    CHECK(stageProfilesFromJson(mutate("\"version\": 1", "\"version\": 1"), probe));
    CHECK(!stageProfilesFromJson(mutate("\"version\": 1", "\"version\": 2"), probe));
    CHECK(!stageProfilesFromJson(mutate("nyrexvj-stage-profiles", "other"), probe));
    CHECK(!stageProfilesFromJson(mutate("\"universe\": 1", "\"universe\": " + std::to_string(kDmxUniverses + 1)), probe));
    CHECK(!stageProfilesFromJson(mutate("\"universe\": 1", "\"universe\": 0"), probe));
    CHECK(!stageProfilesFromJson(mutate("\"channel\": 1", "\"channel\": 513"), probe));
    CHECK(!stageProfilesFromJson(mutate("\"channel\": 1", "\"channel\": \"1\""), probe));
    CHECK(!stageProfilesFromJson(mutate("\"rate\": 25", "\"rate\": 45"), probe));
    CHECK(!stageProfilesFromJson(mutate("\"rate\": 40", "\"rate\": 61"), probe));
    CHECK(!stageProfilesFromJson(mutate("\"net\": 2", "\"net\": 128"), probe));
    CHECK(!stageProfilesFromJson(mutate("\"firstUniverse\": 3", "\"firstUniverse\": 256"), probe));
    CHECK(!stageProfilesFromJson(mutate("\"host\": \"192.168.4.20\"", "\"host\": \"not a host\""), probe));
    CHECK(!stageProfilesFromJson(mutate("\"port\": 6454", "\"port\": 0"), probe));
    CHECK(!stageProfilesFromJson(mutate("\"port\": 6454", "\"port\": 70000"), probe));
    CHECK(!stageProfilesFromJson(mutate("\"source\": 4", "\"source\": " + std::to_string(stageSourceCount())), probe));
    CHECK(!stageProfilesFromJson(mutate("\"source\": 4", "\"source\": -1"), probe));
    CHECK(!stageProfilesFromJson(mutate("\"high\": 0.800", "\"high\": 1.5"), probe));
    CHECK(!stageProfilesFromJson(mutate("\"name\": \"Bass\"", "\"name\": \"Bad Name\""), probe));
    CHECK(!stageProfilesFromJson(mutate("\"name\": \"Beat\"", "\"name\": \"Bass\""), probe));
    CHECK(!stageProfilesFromJson(mutate("\"type\": 1", "\"type\": 3"), probe));
    CHECK(!stageProfilesFromJson(mutate("\"name\": \"Club B\"", "\"name\": \"Club A\""), probe));
    CHECK(!stageProfilesFromJson(mutate("\"name\": \"Club B\"", "\"name\": \" Club B\""), probe));
    CHECK(!stageProfilesFromJson(mutate("\"name\": \"Club B\"", "\"name\": \"\""), probe));
    CHECK(!stageProfilesFromJson(mutate("\"targets\": true", "\"targets\": 1"), probe));
    CHECK(!stageProfilesFromJson(mutate("\"fine\": true", "\"fine\": \"yes\""), probe));
    CHECK(!stageProfilesFromJson(mutate("\"lanes\": [", "\"lanes\": {\"x\": ["), probe));
    CHECK(!stageProfilesFromJson(mutate("\"note\": \"main room\"", "\"note\": 5"), probe));

    {
        std::string longNote(kStageProfileNoteMax + 1, 'n');
        CHECK(!stageProfilesFromJson(mutate("main room", longNote), probe));
        std::string longName(kStageProfileNameMax + 1, 'n');
        CHECK(!stageProfilesFromJson(mutate("\"Club A\"", "\"" + longName + "\""), probe));
    }

    StageProfileSet tooMany;
    nlohmann::json doc;
    doc["format"] = kStageProfilesFormat;
    doc["version"] = kStageProfileVersion;
    doc["profiles"] = nlohmann::json::array();
    for (int i = 0; i < kStageProfileMax + 1; ++i) {
        nlohmann::json item;
        item["name"] = "P" + std::to_string(i);
        doc["profiles"].push_back(item);
    }
    CHECK(!stageProfilesFromJson(doc.dump(), tooMany));
    doc["profiles"].erase(doc["profiles"].end() - 1);
    CHECK(stageProfilesFromJson(doc.dump(), tooMany));
    CHECK(tooMany.profiles.size() == static_cast<size_t>(kStageProfileMax));

    nlohmann::json many;
    many["format"] = kStageProfilesFormat;
    many["version"] = kStageProfileVersion;
    nlohmann::json p;
    p["name"] = "Lanes";
    p["dmx"]["lanes"] = nlohmann::json::array();
    for (size_t i = 0; i < kMaxDmxLanes + 1; ++i) {
        p["dmx"]["lanes"].push_back(nlohmann::json::object());
    }
    many["profiles"] = nlohmann::json::array({p});
    CHECK(!stageProfilesFromJson(many.dump(), tooMany));
    p["dmx"]["lanes"].erase(p["dmx"]["lanes"].end() - 1);
    many["profiles"] = nlohmann::json::array({p});
    CHECK(stageProfilesFromJson(many.dump(), tooMany));
    nlohmann::json params;
    params["format"] = kStageProfilesFormat;
    params["version"] = kStageProfileVersion;
    nlohmann::json q;
    q["name"] = "Params";
    q["vrchat"]["params"] = nlohmann::json::array();
    for (size_t i = 0; i < kMaxVrchatParams + 1; ++i) {
        nlohmann::json item;
        item["name"] = "P" + std::to_string(i);
        q["vrchat"]["params"].push_back(item);
    }
    params["profiles"] = nlohmann::json::array({q});
    CHECK(!stageProfilesFromJson(params.dump(), tooMany));
    q["vrchat"]["params"].erase(q["vrchat"]["params"].end() - 1);
    params["profiles"] = nlohmann::json::array({q});
    CHECK(stageProfilesFromJson(params.dump(), tooMany));

    StageProfileSet maximal;
    DmxConfig bigDmx;
    for (size_t i = 0; i < kMaxDmxLanes; ++i) {
        bigDmx.lanes.push_back(lane(std::string(48, 'a'), 1 + static_cast<int>(i % 4), 1 + static_cast<int>(i % 512), i % 2 == 0, 4, 0.123456f));
    }
    VrchatConfig bigVrchat;
    for (size_t i = 0; i < kMaxVrchatParams; ++i) {
        bigVrchat.params.push_back(param(std::string(60, 'p') + std::to_string(i), VrchatType::Float, 3));
    }
    for (int i = 0; i < kStageProfileMax; ++i) {
        CHECK(addStageProfile(maximal, captureStageProfile("Max " + std::to_string(i), std::string(kStageProfileNoteMax, 'n'), bigDmx, bigVrchat, true), false));
    }
    const std::string big = stageProfilesToJson(maximal);
    CHECK(big.size() < kStageProfilesFileMax);
    StageProfileSet bigBack;
    CHECK(stageProfilesFromJson(big, bigBack));
    CHECK(bigBack == maximal);
    CHECK(stageProfileExport(maximal.profiles[0]).size() < kStageProfileOneMax);

    std::uint32_t state = 12345u;
    auto next = [&state]() {
        state = state * 1664525u + 1013904223u;
        return state >> 8;
    };
    int accepted = 0;
    for (int round = 0; round < 600; ++round) {
        std::string mutated = text;
        const int edits = 1 + static_cast<int>(next() % 4u);
        for (int e = 0; e < edits; ++e) {
            const size_t pos = next() % mutated.size();
            const unsigned kind = next() % 3u;
            if (kind == 0) {
                mutated[pos] = static_cast<char>(next() % 128u);
            } else if (kind == 1) {
                mutated.insert(pos, 1, static_cast<char>('0' + next() % 10u));
            } else {
                mutated.erase(pos, 1);
            }
        }
        StageProfileSet fuzz;
        if (stageProfilesFromJson(mutated, fuzz)) {
            ++accepted;
            CHECK(fuzz.profiles.size() <= static_cast<size_t>(kStageProfileMax));
            for (const StageProfile& item : fuzz.profiles) {
                CHECK(!item.name.empty() && item.name.size() <= kStageProfileNameMax);
                CHECK(item.dmx.lanes.size() <= kMaxDmxLanes && item.vrchat.params.size() <= kMaxVrchatParams);
                CHECK(!item.dmx.artnetEnabled && !item.dmx.stripEnabled && !item.vrchat.enabled);
                CHECK(validStageHost(item.dmx.artnetHost) && validStageHost(item.vrchat.host));
            }
            CHECK(stageProfilesFromJson(stageProfilesToJson(fuzz), fuzz));
        }
    }
    CHECK(accepted >= 0);
}

void testStore() {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "nvj_stagetool_store";
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::filesystem::create_directories(dir, ec);
    const std::filesystem::path file = dir / "stageprofiles.json";
    {
        StageProfileStore store(file);
        CHECK(!store.load());
        CHECK(store.loaded() && !store.damaged());
        CHECK(store.set().profiles.empty());
        CHECK(!std::filesystem::exists(file));
        store.update(5.0);
        CHECK(!std::filesystem::exists(file));
        StageProfileSet set;
        addStageProfile(set, captureStageProfile("Club A", "n", sampleDmx(), sampleVrchat(), false), false);
        store.setSet(set);
        CHECK(store.dirty());
        store.update(0.2);
        CHECK(!std::filesystem::exists(file));
        store.update(0.4);
        CHECK(std::filesystem::exists(file));
        CHECK(!store.dirty());
        CHECK(!std::filesystem::exists(file.string() + ".tmp"));
        store.setSet(set);
        CHECK(!store.dirty());
    }
    {
        StageProfileStore again(file);
        CHECK(again.load());
        CHECK(again.set().profiles.size() == 1 && again.set().profiles[0].name == "Club A");
        CHECK(!again.dirty());
    }
    {
        StageProfileStore pending(file);
        pending.load();
        StageProfileSet set = pending.set();
        addStageProfile(set, captureStageProfile("Club Z", "", sampleDmx(), sampleVrchat(), false), false);
        pending.setSet(set);
    }
    {
        StageProfileStore saved(file);
        CHECK(saved.load() && saved.set().profiles.size() == 2);
    }
    {
        std::ofstream broken(file, std::ios::binary | std::ios::trunc);
        broken << "{\"format\":\"nyrexvj-stage-profiles\",\"version\":1,\"profiles\":[{\"name\":\"X\",\"dmx\":{\"rate\":99}}]}";
    }
    {
        StageProfileStore damaged(file);
        CHECK(!damaged.load());
        CHECK(damaged.damaged() && damaged.loaded());
        CHECK(damaged.set().profiles.empty());
        CHECK(std::filesystem::exists(file.string() + ".damaged"));
    }
    const std::filesystem::path exportPath = dir / "one.json";
    StageProfile profile = captureStageProfile("Export me", "n", sampleDmx(), sampleVrchat(), true);
    std::string error;
    CHECK(StageProfileStore::exportProfile(exportPath, profile, error));
    StageProfile back;
    CHECK(StageProfileStore::importProfile(exportPath, back, error));
    CHECK(back == profile);
    CHECK(!StageProfileStore::importProfile(dir / "missing.json", back, error) && !error.empty());
    {
        std::ofstream junk(dir / "junk.json", std::ios::binary);
        junk << "hello";
    }
    CHECK(!StageProfileStore::importProfile(dir / "junk.json", back, error));
    {
        std::ofstream huge(dir / "huge.json", std::ios::binary);
        huge << std::string(kStageProfileOneMax + 10, ' ');
    }
    CHECK(!StageProfileStore::importProfile(dir / "huge.json", back, error));
    CHECK(!StageProfileStore::exportProfile(dir / "nope" / "deep" / "x.json", profile, error));
    std::filesystem::remove_all(dir, ec);
}

void testArtPoll() {
    const std::vector<std::uint8_t> poll = artPollPacket();
    CHECK(poll.size() == 14);
    CHECK(std::memcmp(poll.data(), "Art-Net\0", 8) == 0);
    CHECK(poll[8] == 0x00 && poll[9] == 0x20);
    CHECK(poll[10] == 0 && poll[11] == 14);
    CHECK(poll[12] == 0);

    const unsigned char ip[4] = {192, 168, 4, 20};
    const unsigned char types[4] = {0x80, 0x80, 0x40, 0x00};
    const unsigned char swOut[4] = {0x01, 0x02, 0x00, 0x00};
    const unsigned char swIn[4] = {0x00, 0x00, 0x07, 0x00};
    std::vector<unsigned char> reply = pollReply(ip, 2, 3, "Node One", "A long node name", "#0001 [0042] ok", 3, types, swOut, swIn);
    ArtNodeInfo node;
    CHECK(parseArtPollReply(reply.data(), reply.size(), node));
    CHECK(node.ip == "192.168.4.20" && node.port == 6454);
    CHECK(node.shortName == "Node One" && node.longName == "A long node name" && node.report == "#0001 [0042] ok");
    CHECK(node.net == 2 && node.sub == 3 && node.numPorts == 3 && node.status1 == 0xd2);
    CHECK(node.outputs.size() == 2 && node.outputs[0] == ((2 << 8) | (3 << 4) | 1) && node.outputs[1] == ((2 << 8) | (3 << 4) | 2));
    CHECK(node.inputs.size() == 1 && node.inputs[0] == ((2 << 8) | (3 << 4) | 7));

    CHECK(!parseArtPollReply(reply.data(), 206, node));
    CHECK(parseArtPollReply(reply.data(), 207, node));
    CHECK(!parseArtPollReply(nullptr, 300, node));
    std::vector<unsigned char> wrong = reply;
    wrong[9] = 0x50;
    CHECK(!parseArtPollReply(wrong.data(), wrong.size(), node));
    wrong = reply;
    wrong[8] = 0x01;
    CHECK(!parseArtPollReply(wrong.data(), wrong.size(), node));
    wrong = reply;
    wrong[0] = 'X';
    CHECK(!parseArtPollReply(wrong.data(), wrong.size(), node));
    wrong = reply;
    wrong[7] = 'x';
    CHECK(!parseArtPollReply(wrong.data(), wrong.size(), node));

    std::vector<unsigned char> control = pollReply(ip, 0, 0, "A\x01" "B\xff" "C", "x\ny", "", 4, types, swOut, swIn);
    CHECK(parseArtPollReply(control.data(), control.size(), node));
    CHECK(node.shortName == "A?B?C");
    CHECK(node.longName == "x?y");
    CHECK(node.numPorts == 4 && node.outputs.size() == 2);

    std::vector<unsigned char> manyPorts = pollReply(ip, 0, 0, "N", "N", "", 300, types, swOut, swIn);
    CHECK(parseArtPollReply(manyPorts.data(), manyPorts.size(), node));
    CHECK(node.numPorts == 300 && node.outputs.size() == 2 && node.inputs.size() == 1);
    const unsigned char none[4] = {0, 0, 0, 0};
    std::vector<unsigned char> noPorts = pollReply(ip, 0, 0, "N", "N", "", 0, types, swOut, swIn);
    CHECK(parseArtPollReply(noPorts.data(), noPorts.size(), node));
    CHECK(node.outputs.empty() && node.inputs.empty());
    std::vector<unsigned char> noTypes = pollReply(ip, 0, 0, "N", "N", "", 4, none, swOut, swIn);
    CHECK(parseArtPollReply(noTypes.data(), noTypes.size(), node));
    CHECK(node.outputs.empty() && node.inputs.empty());
    std::vector<unsigned char> netHigh = pollReply(ip, 0xff, 0xff, "N", "N", "", 1, types, swOut, swIn);
    CHECK(parseArtPollReply(netHigh.data(), netHigh.size(), node));
    CHECK(node.net == 0x7f && node.sub == 0x0f && node.outputs[0] == ((0x7f << 8) | (0x0f << 4) | 1));
    std::vector<unsigned char> longer = reply;
    longer.resize(1000, 0x55);
    CHECK(parseArtPollReply(longer.data(), longer.size(), node));
    std::vector<unsigned char> otherPort = reply;
    otherPort[14] = 0x37;
    otherPort[15] = 0x19;
    CHECK(parseArtPollReply(otherPort.data(), otherPort.size(), node) && node.port == 6455);
}

void runProbe(StageProbe& probe, double seconds, double step = 0.1) {
    for (double t = 0.0; t < seconds; t += step) {
        std::this_thread::sleep_for(std::chrono::milliseconds(3));
        probe.update(step);
    }
}

void testProbeArtPoll() {
    StageProbe probe;
    std::string error;
    CHECK(!probe.running());
    CHECK(probe.result().state == NetProbeState::Idle);
    CHECK(!probe.startArtPoll("2.255.255.255", 6454, error) && !error.empty());
    CHECK(!probe.startArtPoll("192.168.1.255", 6454, error));
    CHECK(!probe.startArtPoll("not.an.address", 6454, error));
    CHECK(!probe.startArtPoll("127.0.0.1", 0, error));
    CHECK(!probe.startArtPoll("127.0.0.1", 70000, error));
    CHECK(!probe.startArtDiscovery("127.0.0.1", 6454, error) && !error.empty());
    CHECK(!probe.startArtDiscovery("192.168.1.255", 0, error));
    CHECK(probe.pollsSent() == 0);
    CHECK(!probe.socketOpen());

    UdpSocket node;
    const int nodePort = freePort();
    CHECK(node.open(nodePort, false, error));
    CHECK(probe.startArtPoll("127.0.0.1", nodePort, error));
    CHECK(probe.running());
    CHECK(probe.pollsSent() == 1);
    CHECK(probe.socketOpen());
    CHECK(probe.result().kind == NetProbeKind::ArtPoll);
    CHECK(probe.result().target == "127.0.0.1:" + std::to_string(nodePort));
    CHECK(!probe.startArtPoll("127.0.0.1", nodePort, error));
    CHECK(!probe.startVrchatListen(freePort(), false, 5.0, error));

    unsigned char buffer[2048];
    std::uint32_t from = 0;
    std::uint16_t fromPort = 0;
    int size = 0;
    const auto giveUp = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (size <= 0 && std::chrono::steady_clock::now() < giveUp) {
        size = node.receiveFrom(buffer, sizeof(buffer), from, fromPort);
        if (size <= 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
    CHECK(size == 14);
    CHECK(size == 14 && std::memcmp(buffer, artPollPacket().data(), 14) == 0);
    if (probe.result().sharedPort) {
        CHECK(fromPort == 6454);
        CHECK(probe.result().listenPort == 6454);
    } else {
        CHECK(probe.result().listenPort > 0);
        CHECK(fromPort == probe.result().listenPort);
    }

    const unsigned char ip[4] = {127, 0, 0, 1};
    const unsigned char types[4] = {0x80, 0x80, 0x00, 0x00};
    const unsigned char swOut[4] = {0x00, 0x01, 0x00, 0x00};
    const unsigned char swIn[4] = {0, 0, 0, 0};
    const std::vector<unsigned char> reply = pollReply(ip, 0, 0, "Fake node", "Fake node for the test", "#0001 [0001] fine", 2, types, swOut, swIn);
    CHECK(node.sendTo(from, fromPort, reply.data(), static_cast<int>(reply.size())));
    const std::vector<unsigned char> second = pollReply(ip, 0, 0, "Fake node", "Fake node for the test", "#0001 [0002] fine", 1, types, swOut, swIn);
    const unsigned char otherTypes[4] = {0x80, 0, 0, 0};
    const unsigned char otherOut[4] = {0x05, 0, 0, 0};
    const std::vector<unsigned char> third = pollReply(ip, 0, 0, "Fake node", "Fake node for the test", "#0001 [0003] fine", 1, otherTypes, otherOut, swIn);
    CHECK(node.sendTo(from, fromPort, third.data(), static_cast<int>(third.size())));
    const unsigned char otherIp[4] = {127, 0, 0, 77};
    const std::vector<unsigned char> stranger = pollReply(otherIp, 0, 0, "Other", "Other", "", 1, types, swOut, swIn);
    CHECK(node.sendTo(from, fromPort, stranger.data(), static_cast<int>(stranger.size())));
    const unsigned char junk[] = {1, 2, 3, 4, 5};
    CHECK(node.sendTo(from, fromPort, junk, sizeof(junk)));
    (void)second;

    runProbe(probe, 0.5);
    CHECK(probe.running());
    CHECK(probe.result().nodes.size() == 2);
    CHECK(probe.result().targetReplied);
    CHECK(probe.result().ignored >= 1);
    CHECK(probe.result().packets >= 4);
    if (probe.result().nodes.size() == 2) {
        const ArtNodeInfo& first = probe.result().nodes[0];
        CHECK(first.ip == "127.0.0.1" && first.shortName == "Fake node");
        CHECK(first.outputs.size() == 3);
        CHECK(std::find(first.outputs.begin(), first.outputs.end(), 5) != first.outputs.end());
        CHECK(std::find(first.outputs.begin(), first.outputs.end(), 0) != first.outputs.end());
        CHECK(std::find(first.outputs.begin(), first.outputs.end(), 1) != first.outputs.end());
        CHECK(probe.result().nodes[1].ip == "127.0.0.77");
    }
    runProbe(probe, 3.0);
    CHECK(!probe.running());
    CHECK(probe.result().state == NetProbeState::Done);
    CHECK(probe.result().message == "Replies received");
    CHECK(!probe.socketOpen());
    CHECK(probe.result().elapsed >= kArtPollWait);

    CHECK(probe.startArtPoll("127.0.0.1", nodePort, error));
    CHECK(probe.pollsSent() == 2);
    runProbe(probe, 3.5);
    CHECK(probe.result().state == NetProbeState::Done);
    CHECK(probe.result().message == "No reply within 3 seconds");
    CHECK(probe.result().nodes.empty() && !probe.result().targetReplied);

    runProbe(probe, 2.0);
    CHECK(probe.startArtPoll("127.0.0.1", nodePort, error));
    probe.cancel();
    CHECK(!probe.running() && !probe.socketOpen());
    CHECK(probe.result().state == NetProbeState::Done && probe.result().message == "Stopped");
    probe.clear();
    CHECK(probe.result().state == NetProbeState::Idle && probe.result().kind == NetProbeKind::None && probe.result().nodes.empty());

    StageProbe gap;
    CHECK(gap.startArtPoll("127.0.0.1", nodePort, error));
    gap.cancel();
    CHECK(!gap.startArtPoll("127.0.0.1", nodePort, error));
    CHECK(error == "Please wait a moment before the next poll");
    gap.update(1.0);
    CHECK(!gap.startArtPoll("127.0.0.1", nodePort, error));
    gap.update(1.1);
    CHECK(gap.startArtPoll("127.0.0.1", nodePort, error));
    gap.cancel();

    StageProbe crowd;
    runProbe(crowd, 0.2);
    CHECK(crowd.startArtPoll("127.0.0.1", nodePort, error));
    for (int i = 0; i < 40; ++i) {
        const unsigned char crowdIp[4] = {10, 0, 0, static_cast<unsigned char>(i + 1)};
        const std::vector<unsigned char> packet = pollReply(crowdIp, 0, 0, "C", "C", "", 1, types, swOut, swIn);
        node.sendTo(0x7f000001u, static_cast<std::uint16_t>(crowd.result().listenPort), packet.data(), static_cast<int>(packet.size()));
    }
    runProbe(crowd, 0.5);
    CHECK(crowd.result().nodes.size() == kProbeMaxNodes);
    CHECK(crowd.result().ignored >= 40 - kProbeMaxNodes);
    crowd.cancel();

    StageProbe localhost;
    runProbe(localhost, 0.2);
    CHECK(localhost.startArtPoll("localhost", nodePort, error));
    localhost.cancel();
}

void testProbeForeignReply() {
#if defined(__linux__)
    StageProbe probe;
    std::string error;
    UdpSocket node;
    const int nodePort = freePort();
    CHECK(node.open(nodePort, true, error));
    CHECK(probe.startArtPoll("127.0.0.2", nodePort, error));
    unsigned char buffer[2048];
    std::uint32_t from = 0;
    std::uint16_t fromPort = 0;
    int size = 0;
    const auto giveUp = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (size <= 0 && std::chrono::steady_clock::now() < giveUp) {
        size = node.receiveFrom(buffer, sizeof(buffer), from, fromPort);
        if (size <= 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
    CHECK(size == 14);
    const unsigned char ip[4] = {127, 0, 0, 2};
    const unsigned char types[4] = {0x80, 0, 0, 0};
    const unsigned char swOut[4] = {0x01, 0, 0, 0};
    const unsigned char swIn[4] = {0, 0, 0, 0};
    const std::vector<unsigned char> reply = pollReply(ip, 0, 0, "Far node", "Far node", "", 1, types, swOut, swIn);
    CHECK(node.sendTo(from, fromPort, reply.data(), static_cast<int>(reply.size())));
    runProbe(probe, 0.5);
    CHECK(probe.result().nodes.size() == 1);
    CHECK(probe.result().nodes.size() == 1 && probe.result().nodes[0].ip == "127.0.0.2");
    CHECK(!probe.result().targetReplied);
    probe.cancel();
#endif
}

void testProbeVrchat() {
    StageProbe probe;
    std::string error;
    CHECK(!probe.startVrchatListen(0, false, 5.0, error));
    CHECK(!probe.startVrchatListen(70000, false, 5.0, error));
    const int port = freePort();
    CHECK(port > 0);
    CHECK(probe.startVrchatListen(port, false, 5.0, error));
    CHECK(probe.running() && probe.socketOpen());
    CHECK(probe.result().kind == NetProbeKind::VrchatListen && probe.result().listenPort == port);
    CHECK(probe.result().limit == 5.0);
    CHECK(!probe.startVrchatListen(port, false, 5.0, error));
    CHECK(!probe.startArtPoll("127.0.0.1", 6454, error));

    StageProbe second;
    CHECK(!second.startVrchatListen(port, false, 5.0, error));
    CHECK(second.result().state == NetProbeState::Failed);
    CHECK(!error.empty());

    OscMessage change;
    change.address = "/avatar/change";
    change.arguments.push_back(OscArgument::fromText("avtr_1234-abcd"));
    OscMessage bass;
    bass.address = "/avatar/parameters/Bass";
    bass.arguments.push_back(OscArgument::fromFloat(0.5f));
    OscMessage beat;
    beat.address = "/avatar/parameters/Beat";
    beat.arguments.push_back(OscArgument::fromBool(true));
    OscMessage mode;
    mode.address = "/avatar/parameters/Mode";
    mode.arguments.push_back(OscArgument::fromInt(7));
    OscMessage nothing;
    nothing.address = "/avatar/parameters/Empty";
    OscMessage text;
    text.address = "/avatar/parameters/Note";
    text.arguments.push_back(OscArgument::fromText("hello\x01world"));
    auto sendMessage = [port](const OscMessage& message) {
        const std::vector<unsigned char> bytes = encodeOscMessage(message);
        return UdpSocket::sendLoopback(port, bytes.data(), static_cast<int>(bytes.size()));
    };
    CHECK(sendMessage(change));
    CHECK(sendMessage(bass));
    CHECK(sendMessage(bass));
    CHECK(sendMessage(mode));
    CHECK(sendMessage(nothing));
    CHECK(sendMessage(text));
    const std::vector<unsigned char> bundle = encodeOscBundle({beat, bass});
    CHECK(UdpSocket::sendLoopback(port, bundle.data(), static_cast<int>(bundle.size())));
    const unsigned char garbage[] = {0xde, 0xad, 0xbe, 0xef};
    CHECK(UdpSocket::sendLoopback(port, garbage, sizeof(garbage)));

    runProbe(probe, 0.5);
    const NetProbeResult& result = probe.result();
    CHECK(result.avatar == "avtr_1234-abcd");
    CHECK(result.seen.size() == 6);
    CHECK(result.packets == 8);
    CHECK(result.messages == 8);
    CHECK(result.ignored == 1);
    CHECK(probe.seenAddress("/avatar/parameters/Bass"));
    CHECK(probe.seenAddress("/avatar/parameters/Beat"));
    CHECK(probe.seenAddress("/avatar/change"));
    CHECK(!probe.seenAddress("/avatar/parameters/Missing"));
    for (const VrchatSeen& item : result.seen) {
        if (item.address == "/avatar/parameters/Bass") {
            CHECK(item.count == 3 && item.value == "0.500");
        } else if (item.address == "/avatar/parameters/Beat") {
            CHECK(item.count == 1 && item.value == "true");
        } else if (item.address == "/avatar/parameters/Mode") {
            CHECK(item.count == 1 && item.value == "7");
        } else if (item.address == "/avatar/parameters/Empty") {
            CHECK(item.value.empty());
        } else if (item.address == "/avatar/parameters/Note") {
            CHECK(item.value == "hello?world");
        }
    }
    runProbe(probe, 5.0);
    CHECK(!probe.running() && !probe.socketOpen());
    CHECK(probe.result().state == NetProbeState::Done && probe.result().message == "Messages received");

    const int quietPort = freePort();
    CHECK(probe.startVrchatListen(quietPort, false, 2.0, error));
    CHECK(probe.result().seen.empty() && probe.result().avatar.empty() && probe.result().messages == 0);
    runProbe(probe, 2.5);
    CHECK(probe.result().state == NetProbeState::Done && probe.result().message == "Nothing received");

    const int crowdPort = freePort();
    CHECK(probe.startVrchatListen(crowdPort, false, 60.0, error));
    for (int i = 0; i < 300; ++i) {
        OscMessage message;
        message.address = "/avatar/parameters/P" + std::to_string(i);
        message.arguments.push_back(OscArgument::fromFloat(0.1f));
        const std::vector<unsigned char> bytes = encodeOscMessage(message);
        UdpSocket::sendLoopback(crowdPort, bytes.data(), static_cast<int>(bytes.size()));
    }
    runProbe(probe, 0.5);
    CHECK(probe.result().seen.size() <= kProbeMaxAddresses);
    CHECK(probe.result().messages + probe.result().ignored >= probe.result().seen.size());
    if (probe.result().messages == 300) {
        CHECK(probe.result().seen.size() == kProbeMaxAddresses);
        CHECK(probe.result().ignored == 300 - kProbeMaxAddresses);
    }
    probe.cancel();
    CHECK(!probe.socketOpen());

    CHECK(probe.startVrchatListen(freePort(), false, 500.0, error));
    CHECK(probe.result().limit == kVrchatListenMax);
    probe.cancel();
    CHECK(probe.startVrchatListen(freePort(), false, -5.0, error));
    CHECK(probe.result().limit == kVrchatListenMin);
    probe.clear();
    CHECK(probe.result().state == NetProbeState::Idle);
}

void testProbeOscTest() {
    StageProbe probe;
    UdpSocket receiver;
    std::string error;
    const int port = freePort();
    CHECK(receiver.open(port, false, error));
    CHECK(!probe.sendOscTest("not.an.address", port, "Bass", 0.5f, error));
    CHECK(!probe.sendOscTest("127.0.0.1", 0, "Bass", 0.5f, error));
    CHECK(!probe.sendOscTest("127.0.0.1", port, "Bad Name", 0.5f, error));
    CHECK(!probe.sendOscTest("127.0.0.1", port, "", 0.5f, error));
    CHECK(probe.testsSent() == 0);
    std::vector<std::vector<unsigned char>> packets;
    CHECK(drain(receiver, packets) == 0);

    CHECK(probe.sendOscTest("127.0.0.1", port, "Bass", 0.75f, error));
    CHECK(probe.testsSent() == 1);
    CHECK(drain(receiver, packets) == 1);
    if (!packets.empty()) {
        std::vector<OscMessage> messages;
        CHECK(parseOscPacket(packets[0].data(), packets[0].size(), messages));
        CHECK(messages.size() == 1);
        if (messages.size() == 1) {
            CHECK(messages[0].address == "/avatar/parameters/Bass");
            CHECK(messages[0].arguments.size() == 1 && messages[0].arguments[0].type == OscArgument::Type::Float);
            CHECK(std::fabs(messages[0].arguments[0].number - 0.75f) < 1e-6f);
        }
    }
    CHECK(!probe.sendOscTest("127.0.0.1", port, "Bass", 0.5f, error));
    CHECK(probe.testsSent() == 1);
    probe.update(0.6);
    CHECK(probe.sendOscTest("127.0.0.1", port, "Bass", 5.0f, error));
    probe.update(0.6);
    CHECK(probe.sendOscTest("127.0.0.1", port, "Bass", std::numeric_limits<float>::quiet_NaN(), error));
    probe.update(0.6);
    CHECK(probe.sendOscTest("localhost", port, "Bass", -3.0f, error));
    packets.clear();
    CHECK(drain(receiver, packets) == 3);
    if (packets.size() == 3) {
        const float expected[3] = {1.0f, 0.0f, 0.0f};
        for (size_t i = 0; i < 3; ++i) {
            std::vector<OscMessage> messages;
            CHECK(parseOscPacket(packets[i].data(), packets[i].size(), messages));
            CHECK(messages.size() == 1 && messages[0].arguments.size() == 1 && std::fabs(messages[0].arguments[0].number - expected[i]) < 1e-6f);
        }
    }
    CHECK(!probe.running() && !probe.socketOpen());
}

void testNothingWithoutAsking() {
    UdpSocket artnet;
    UdpSocket vrchat;
    std::string error;
    const int artnetPort = freePort();
    const int vrchatPort = freePort();
    CHECK(artnet.open(artnetPort, false, error));
    CHECK(vrchat.open(vrchatPort, false, error));
    StageProbe probe;
    for (int i = 0; i < 100; ++i) {
        probe.update(0.1);
    }
    CHECK(!probe.running() && !probe.socketOpen());
    CHECK(probe.pollsSent() == 0 && probe.testsSent() == 0);
    StageProfileSet set;
    DmxConfig dmx = sampleDmx();
    VrchatConfig vrchat2 = sampleVrchat();
    dmx.artnetHost = "127.0.0.1";
    dmx.artnetPort = artnetPort;
    vrchat2.host = "127.0.0.1";
    vrchat2.port = vrchatPort;
    dmx.artnetEnabled = false;
    vrchat2.enabled = false;
    StageOutput output;
    output.configure(dmx, vrchat2);
    StageProfile profile = captureStageProfile("Quiet", "", dmx, vrchat2, true);
    applyStageProfile(profile, dmx, vrchat2);
    output.configure(dmx, vrchat2);
    output.setTest(StageTest::Full);
    for (int i = 0; i < 20; ++i) {
        output.update(0.1, [](int) { return 1.0f; });
    }
    std::vector<std::vector<unsigned char>> packets;
    CHECK(drain(artnet, packets) == 0);
    CHECK(drain(vrchat, packets) == 0);
    CHECK(output.artnetPackets() == 0 && output.vrchatPackets() == 0);
    CHECK(!output.artnetSending() && !output.vrchatSending());
}

void testTimings() {
    DmxConfig dmx;
    for (size_t i = 0; i < kMaxDmxLanes; ++i) {
        dmx.lanes.push_back(lane("L" + std::to_string(i), 1 + static_cast<int>(i % 4), 1 + static_cast<int>(i * 3 % 512), i % 5 == 0, 4));
    }
    VrchatConfig vrchat;
    for (size_t i = 0; i < kMaxVrchatParams; ++i) {
        vrchat.params.push_back(param("P" + std::to_string(i), VrchatType::Float, 4));
    }
    auto source = [](int) { return 0.5f; };
    const auto start = std::chrono::steady_clock::now();
    volatile size_t sink = 0;
    for (int i = 0; i < 2000; ++i) {
        const StageMapReport report = buildStageMapReport(dmx);
        StageCheckInput input;
        input.dmx = &dmx;
        input.vrchat = &vrchat;
        input.map = &report;
        sink = sink + buildStageChecks(input).size() + previewVrchatParams(vrchat, source).size();
    }
    const double perRound = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / 2000.0;
    std::printf("report, checks and preview for 128 rows and 32 parameters: %.1f us per round\n", perRound);
    CHECK(perRound < 2000.0);
    (void)sink;
}

}

int main() {
    testInverseMapping();
    testMapReport();
    testChecks();
    testWire();
    testPreviewMatchesSender();
    testPatterns();
    testOutputPatterns();
    testOffByDefault();
    testProfiles();
    testProfileJson();
    testStore();
    testArtPoll();
    testProbeArtPoll();
    testProbeForeignReply();
    testProbeVrchat();
    testProbeOscTest();
    testNothingWithoutAsking();
    testTimings();
    return testing::finish();
}
