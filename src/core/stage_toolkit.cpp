#include "core/stage_toolkit.hpp"

#include "core/utf.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace nvj {

namespace {

constexpr const char* kDefaultHost = "127.0.0.1";

std::string place(int universe, int channel) {
    return std::to_string(universe) + "/" + std::to_string(channel);
}

std::string safeText(const unsigned char* data, size_t size) {
    std::string out;
    for (size_t i = 0; i < size && data[i] != 0; ++i) {
        out.push_back(data[i] >= 0x20 && data[i] < 0x7f ? static_cast<char>(data[i]) : '?');
    }
    return out;
}

int rank(StageLevel level) {
    return static_cast<int>(level);
}

}

int StageMapReport::laneAtChannel(int universe, int channel) const {
    if (universe < 1 || universe > kDmxUniverses || channel < 1 || channel > kDmxChannels) {
        return -1;
    }
    const size_t index = static_cast<size_t>(universe - 1) * kDmxChannels + static_cast<size_t>(channel - 1);
    return index < owner.size() ? owner[index] : -1;
}

StageMapReport buildStageMapReport(const DmxConfig& input) {
    DmxConfig dmx = input;
    normalizeDmx(dmx);
    StageMapReport report;
    const StripShape shape = stripShape(dmx);
    report.padUniverses = shape.pad;
    report.owner.assign(static_cast<size_t>(kDmxUniverses) * kDmxChannels, -1);
    const StageLevel noBlockLevel = dmx.stripEnabled ? StageLevel::Warning : StageLevel::Info;
    std::vector<char> lit(static_cast<size_t>(kVrslCells), 0);

    auto claim = [&](int lane, int universe, int channel, bool low) {
        const size_t index = static_cast<size_t>(universe - 1) * kDmxChannels + static_cast<size_t>(channel - 1);
        const int previous = report.owner[index];
        if (previous >= 0 && previous != lane) {
            ToolIssue issue;
            issue.level = StageLevel::Warning;
            issue.lane = lane;
            issue.text = low ? "A 16 bit row also writes the next channel, which another row uses" : "Two rows write the same channel";
            issue.detail = dmx.lanes[static_cast<size_t>(previous)].name + " + " + dmx.lanes[static_cast<size_t>(lane)].name + " (" + place(universe, channel) + ")";
            report.issues.push_back(issue);
        }
        report.owner[index] = lane;
    };

    for (size_t i = 0; i < dmx.lanes.size(); ++i) {
        const DmxLane& lane = dmx.lanes[i];
        StageMapRow row;
        row.lane = static_cast<int>(i);
        row.name = lane.name;
        row.universe = lane.universe;
        row.channel = lane.channel;
        row.fine = lane.fine;
        row.artnetUniverse = artnetUniverse(dmx, lane.universe - 1);
        int color = 0;
        row.cell = stripCell(shape, lane.universe, lane.channel, color);
        if (row.cell >= 0) {
            vrslPixel(row.cell, row.column, row.row);
            lit[static_cast<size_t>(row.cell)] = 1;
            if (shape.pad && vrslUnreadable(lane.universe, lane.channel, shape.rgb)) {
                ToolIssue issue;
                issue.level = noBlockLevel;
                issue.lane = static_cast<int>(i);
                issue.text = "VRSL cannot read this channel";
                issue.detail = lane.name + " (" + place(lane.universe, lane.channel) + ")";
                report.issues.push_back(issue);
            }
        } else {
            ToolIssue issue;
            issue.level = noBlockLevel;
            issue.lane = static_cast<int>(i);
            issue.text = "This channel has no block in the strip with this layout";
            issue.detail = lane.name + " (" + place(lane.universe, lane.channel) + ")";
            report.issues.push_back(issue);
        }
        claim(static_cast<int>(i), lane.universe, lane.channel, false);
        if (lane.fine && lane.channel < kDmxChannels) {
            row.fineCell = stripCell(shape, lane.universe, lane.channel + 1, color);
            if (row.fineCell >= 0) {
                lit[static_cast<size_t>(row.fineCell)] = 1;
            } else {
                ToolIssue issue;
                issue.level = noBlockLevel;
                issue.lane = static_cast<int>(i);
                issue.text = "The second byte of this 16 bit row has no block in the strip with this layout";
                issue.detail = lane.name + " (" + place(lane.universe, lane.channel + 1) + ")";
                report.issues.push_back(issue);
            }
            claim(static_cast<int>(i), lane.universe, lane.channel + 1, true);
        }
        report.rows.push_back(row);
    }

    for (int u = 0; u < kDmxUniverses; ++u) {
        bool any = false;
        for (int c = 0; c < kDmxChannels; ++c) {
            if (report.owner[static_cast<size_t>(u) * kDmxChannels + static_cast<size_t>(c)] >= 0) {
                ++report.usedChannels;
                any = true;
            }
        }
        if (any) {
            ++report.usedUniverses;
        }
    }
    report.usedCells = static_cast<int>(std::count(lit.begin(), lit.end(), static_cast<char>(1)));
    return report;
}

bool isLoopbackHost(const std::string& host) {
    return host == "localhost" || host.rfind("127.", 0) == 0;
}

bool isBroadcastHost(const std::string& host) {
    if (!validStageHost(host) || host == "localhost") {
        return false;
    }
    const size_t dot = host.rfind('.');
    return dot != std::string::npos && host.substr(dot + 1) == "255";
}

std::vector<ToolIssue> buildStageChecks(const StageCheckInput& input) {
    std::vector<ToolIssue> out;
    auto add = [&out](StageLevel level, const std::string& text, const std::string& detail = std::string()) {
        ToolIssue issue;
        issue.level = level;
        issue.text = text;
        issue.detail = detail;
        out.push_back(issue);
    };
    const DmxConfig* dmx = input.dmx;
    const VrchatConfig* vrchat = input.vrchat;
    if (input.testRunning) {
        add(StageLevel::Warning, "A test pattern is running. The channels below are ignored.");
    }
    if (dmx != nullptr) {
        if (dmx->stripEnabled && input.outputWidth % kVrslColumns != 0) {
            add(StageLevel::Warning, "The output width is not a multiple of 120, so the blocks will not be whole pixels. 1920 x 1080 fits exactly.", std::to_string(input.outputWidth) + " px");
        }
        if (dmx->artnetEnabled) {
            if (isBroadcastHost(dmx->artnetHost)) {
                add(StageLevel::Warning, "The Art-Net address looks like a broadcast address, so every node in that network gets the data", dmx->artnetHost);
            } else if (!isLoopbackHost(dmx->artnetHost)) {
                add(StageLevel::Info, "Data is sent to another address. Only use addresses in a network you trust.", dmx->artnetHost + ":" + std::to_string(dmx->artnetPort));
            }
            if (dmx->artnetPort != kArtNetPort) {
                add(StageLevel::Info, "The Art-Net port is not the usual 6454", std::to_string(dmx->artnetPort));
            }
        }
        if (dmx->stripEnabled && !dmx->stripPadUniverses && !dmx->stripRgb) {
            add(StageLevel::Warning, "The strip uses the old channel layout. VRSL and HNode read 40 columns per universe.");
        }
        if ((dmx->artnetEnabled || dmx->stripEnabled) && dmx->lanes.empty() && dmx->input.kind == DmxInputKind::Off && !input.testRunning) {
            add(StageLevel::Warning, "Art-Net or the strip is on, but no channel rows are set");
        }
    }
    if (vrchat != nullptr && (vrchat->enabled || vrchat->chat)) {
        if (vrchat->params.empty() && !vrchat->chat) {
            add(StageLevel::Warning, "VRChat output is on, but no parameters are set");
        }
        if (!isLoopbackHost(vrchat->host)) {
            add(StageLevel::Info, "Data is sent to another address. Only use addresses in a network you trust.", vrchat->host + ":" + std::to_string(vrchat->port));
        }
        if (vrchat->port != kVrchatDefaultInPort) {
            add(StageLevel::Info, "VRChat listens on port 9000 unless it was started with the --osc option", std::to_string(vrchat->port));
        }
    }
    for (const std::string& conflict : input.pixelConflicts) {
        add(StageLevel::Warning, "An Art-Net universe is also used by the DMX channels in Settings, Stage: ", conflict);
    }
    if (input.map != nullptr) {
        for (const ToolIssue& issue : input.map->issues) {
            out.push_back(issue);
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const ToolIssue& a, const ToolIssue& b) { return rank(a.level) > rank(b.level); });
    ToolIssue fixed;
    fixed.level = StageLevel::Info;
    fixed.text = "The block order follows the public VRSL shader and HNode. It was not tried in a real VRSL world.";
    out.push_back(fixed);
    return out;
}

std::vector<StageParamRow> previewVrchatParams(const VrchatConfig& config, const SourceFunction& source) {
    std::vector<StageParamRow> rows;
    for (const VrchatParam& param : config.params) {
        if (!validVrchatName(param.name)) {
            continue;
        }
        StageParamRow row;
        row.name = param.name;
        row.address = vrchatAddress(param.name);
        row.type = param.type;
        row.value = evaluateBinding(param.binding, source);
        row.sent = describeVrchatWire(vrchatWire(param.type, row.value));
        rows.push_back(row);
    }
    return rows;
}

std::array<int, 4> stripCornerCells() {
    return {0, kVrslRows - 1, (kVrslColumns - 1) * kVrslRows, (kVrslColumns - 1) * kVrslRows + kVrslRows - 1};
}

void fillDmxSingle(DmxUniverses& out, int universe, int channel, int value) {
    for (auto& u : out) {
        u.fill(0);
    }
    if (universe < 1 || universe > kDmxUniverses || channel < 1 || channel > kDmxChannels) {
        return;
    }
    out[static_cast<size_t>(universe - 1)][static_cast<size_t>(channel - 1)] = static_cast<std::uint8_t>(std::clamp(value, 0, 255));
}

void fillDmxSector(DmxUniverses& out, int sector, bool padUniverses, int value) {
    for (auto& u : out) {
        u.fill(0);
    }
    if (sector < 1 || sector > kStageSectors) {
        return;
    }
    const std::uint8_t level = static_cast<std::uint8_t>(std::clamp(value, 0, 255));
    for (int r = 0; r < kVrslRows; ++r) {
        int universe = 0;
        int channel = 0;
        if (vrslChannelOfCell((sector - 1) * kVrslRows + r, padUniverses, universe, channel)) {
            out[static_cast<size_t>(universe - 1)][static_cast<size_t>(channel - 1)] = level;
        }
    }
}

void fillDmxCorners(DmxUniverses& out, bool padUniverses, int value) {
    for (auto& u : out) {
        u.fill(0);
    }
    const std::uint8_t level = static_cast<std::uint8_t>(std::clamp(value, 0, 255));
    for (const int cell : stripCornerCells()) {
        int universe = 0;
        int channel = 0;
        if (vrslChannelOfCell(cell, padUniverses, universe, channel)) {
            out[static_cast<size_t>(universe - 1)][static_cast<size_t>(channel - 1)] = level;
        }
    }
}

int stripSectorChannels(int sector, bool padUniverses, int& firstUniverse, int& firstChannel, int& lastUniverse, int& lastChannel) {
    int count = 0;
    firstUniverse = firstChannel = lastUniverse = lastChannel = 0;
    if (sector < 1 || sector > kStageSectors) {
        return 0;
    }
    for (int r = 0; r < kVrslRows; ++r) {
        int universe = 0;
        int channel = 0;
        if (!vrslChannelOfCell((sector - 1) * kVrslRows + r, padUniverses, universe, channel)) {
            continue;
        }
        if (count == 0) {
            firstUniverse = universe;
            firstChannel = channel;
        }
        lastUniverse = universe;
        lastChannel = channel;
        ++count;
    }
    return count;
}

int StageProfileSet::find(const std::string& name) const {
    for (size_t i = 0; i < profiles.size(); ++i) {
        if (profiles[i].name == name) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

std::string cleanStageProfileName(const std::string& name) {
    std::string out;
    for (const char c : name) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 0x20 || u == 0x7f) {
            continue;
        }
        out.push_back(c);
    }
    const size_t first = out.find_first_not_of(' ');
    if (first == std::string::npos) {
        return std::string();
    }
    const size_t last = out.find_last_not_of(' ');
    out = out.substr(first, last - first + 1);
    if (out.size() > kStageProfileNameMax) {
        utf::clamp(out, kStageProfileNameMax);
        const size_t end = out.find_last_not_of(' ');
        out = end == std::string::npos ? std::string() : out.substr(0, end + 1);
    }
    return out;
}

std::string uniqueStageProfileName(const StageProfileSet& set, const std::string& base) {
    std::string root = cleanStageProfileName(base);
    if (root.empty()) {
        root = "Profile";
    }
    if (set.find(root) < 0) {
        return root;
    }
    for (int n = 2; n < 1000; ++n) {
        const std::string suffix = " " + std::to_string(n);
        std::string candidate = root;
        if (candidate.size() + suffix.size() > kStageProfileNameMax) {
            candidate.resize(kStageProfileNameMax - suffix.size());
        }
        candidate += suffix;
        if (set.find(candidate) < 0) {
            return candidate;
        }
    }
    return root;
}

void normalizeStageProfile(StageProfile& profile) {
    profile.name = cleanStageProfileName(profile.name);
    if (profile.name.empty()) {
        profile.name = "Profile";
    }
    std::string note;
    for (const char c : profile.note) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u >= 0x20 && u != 0x7f) {
            note.push_back(c);
        }
    }
    utf::clamp(note, kStageProfileNoteMax);
    profile.note = note;
    normalizeDmx(profile.dmx);
    normalizeVrchat(profile.vrchat);
    profile.dmx.artnetEnabled = false;
    profile.dmx.stripEnabled = false;
    profile.dmx.input = DmxInputConfig{};
    profile.dmx.lightLevel = 1.0f;
    profile.dmx.blackoutLight = true;
    profile.vrchat.enabled = false;
    profile.vrchat.chat = false;
    profile.vrchat.chatText = kDefaultVrchatChat;
    if (!profile.targets) {
        profile.dmx.artnetHost = kDefaultHost;
        profile.dmx.artnetPort = kArtNetPort;
        profile.vrchat.host = kDefaultHost;
        profile.vrchat.port = kVrchatDefaultInPort;
    }
}

StageProfile captureStageProfile(const std::string& name, const std::string& note, const DmxConfig& dmx, const VrchatConfig& vrchat, bool targets) {
    StageProfile profile;
    profile.name = name;
    profile.note = note;
    profile.targets = targets;
    profile.dmx = dmx;
    profile.vrchat = vrchat;
    normalizeStageProfile(profile);
    return profile;
}

bool addStageProfile(StageProfileSet& set, const StageProfile& input, bool replace) {
    StageProfile profile = input;
    normalizeStageProfile(profile);
    const int existing = set.find(profile.name);
    if (existing >= 0) {
        if (!replace) {
            return false;
        }
        set.profiles[static_cast<size_t>(existing)] = profile;
        return true;
    }
    if (set.profiles.size() >= static_cast<size_t>(kStageProfileMax)) {
        return false;
    }
    set.profiles.push_back(profile);
    return true;
}

bool removeStageProfile(StageProfileSet& set, const std::string& name) {
    const int index = set.find(name);
    if (index < 0) {
        return false;
    }
    set.profiles.erase(set.profiles.begin() + index);
    return true;
}

bool renameStageProfile(StageProfileSet& set, const std::string& from, const std::string& to) {
    const std::string clean = cleanStageProfileName(to);
    const int index = set.find(from);
    if (index < 0 || clean.empty()) {
        return false;
    }
    const int other = set.find(clean);
    if (other >= 0 && other != index) {
        return false;
    }
    set.profiles[static_cast<size_t>(index)].name = clean;
    return true;
}

StageApplyReport applyStageProfile(const StageProfile& input, DmxConfig& dmx, VrchatConfig& vrchat) {
    StageProfile profile = input;
    normalizeStageProfile(profile);
    StageApplyReport report;
    report.lanesBefore = static_cast<int>(dmx.lanes.size());
    report.paramsBefore = static_cast<int>(vrchat.params.size());
    report.layoutChanged = dmx.artnetNet != profile.dmx.artnetNet || dmx.artnetFirstUniverse != profile.dmx.artnetFirstUniverse || dmx.stripAtTop != profile.dmx.stripAtTop || dmx.stripPadUniverses != profile.dmx.stripPadUniverses || dmx.stripSide != profile.dmx.stripSide || dmx.stripSize != profile.dmx.stripSize || dmx.stripOffset != profile.dmx.stripOffset || dmx.stripRgb != profile.dmx.stripRgb;
    dmx.lanes = profile.dmx.lanes;
    dmx.artnetNet = profile.dmx.artnetNet;
    dmx.artnetFirstUniverse = profile.dmx.artnetFirstUniverse;
    dmx.artnetRate = profile.dmx.artnetRate;
    dmx.stripAtTop = profile.dmx.stripAtTop;
    dmx.stripPadUniverses = profile.dmx.stripPadUniverses;
    dmx.stripSide = profile.dmx.stripSide;
    dmx.stripSize = profile.dmx.stripSize;
    dmx.stripOffset = profile.dmx.stripOffset;
    dmx.stripRgb = profile.dmx.stripRgb;
    vrchat.params = profile.vrchat.params;
    vrchat.rate = profile.vrchat.rate;
    if (profile.targets) {
        report.targetsApplied = true;
        if (dmx.artnetEnabled && (dmx.artnetHost != profile.dmx.artnetHost || dmx.artnetPort != profile.dmx.artnetPort)) {
            dmx.artnetEnabled = false;
            report.artnetSwitchedOff = true;
        }
        if ((vrchat.enabled || vrchat.chat) && (vrchat.host != profile.vrchat.host || vrchat.port != profile.vrchat.port)) {
            vrchat.enabled = false;
            vrchat.chat = false;
            report.vrchatSwitchedOff = true;
        }
        dmx.artnetHost = profile.dmx.artnetHost;
        dmx.artnetPort = profile.dmx.artnetPort;
        vrchat.host = profile.vrchat.host;
        vrchat.port = profile.vrchat.port;
    }
    normalizeDmx(dmx);
    normalizeVrchat(vrchat);
    report.lanesAfter = static_cast<int>(dmx.lanes.size());
    report.paramsAfter = static_cast<int>(vrchat.params.size());
    return report;
}

std::vector<std::uint8_t> artPollPacket() {
    std::vector<std::uint8_t> packet(static_cast<size_t>(kArtPollSize), 0);
    std::memcpy(packet.data(), "Art-Net", 8);
    packet[8] = 0x00;
    packet[9] = 0x20;
    packet[10] = 0;
    packet[11] = 14;
    packet[12] = 0;
    packet[13] = 0x10;
    return packet;
}

bool parseArtPollReply(const unsigned char* data, size_t size, ArtNodeInfo& node) {
    if (data == nullptr || size < static_cast<size_t>(kArtPollReplyMin)) {
        return false;
    }
    if (std::memcmp(data, "Art-Net", 8) != 0 || data[8] != 0x00 || data[9] != 0x21) {
        return false;
    }
    node = ArtNodeInfo{};
    node.ip = std::to_string(data[10]) + "." + std::to_string(data[11]) + "." + std::to_string(data[12]) + "." + std::to_string(data[13]);
    node.port = data[14] | (data[15] << 8);
    node.net = data[18] & 0x7f;
    node.sub = data[19] & 0x0f;
    node.status1 = data[23];
    node.shortName = safeText(data + 26, 18);
    node.longName = safeText(data + 44, 64);
    node.report = safeText(data + 108, 64);
    node.numPorts = (data[172] << 8) | data[173];
    const int ports = std::clamp(node.numPorts, 0, 4);
    for (int i = 0; i < ports; ++i) {
        const int type = data[174 + i];
        if ((type & 0x80) != 0) {
            node.outputs.push_back((node.net << 8) | (node.sub << 4) | (data[190 + i] & 0x0f));
        }
        if ((type & 0x40) != 0) {
            node.inputs.push_back((node.net << 8) | (node.sub << 4) | (data[186 + i] & 0x0f));
        }
    }
    return true;
}

}
