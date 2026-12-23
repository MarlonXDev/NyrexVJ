#include "core/show_timeline.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

constexpr double kStartEpsilon = 1.0e-9;
constexpr double kCueEdge = 1.0e-6;
constexpr int kMaxJsonDepth = 16;
constexpr int kTimelineFileVersion = 1;

double roundSix(double value) {
    return std::round(value * 1.0e6) / 1.0e6;
}

bool finiteIn(double value, double low, double high) {
    return std::isfinite(value) && value >= low && value <= high;
}

bool shallowEnough(const std::string& text) {
    int depth = 0;
    bool inString = false;
    bool escaped = false;
    for (char c : text) {
        if (inString) {
            if (escaped) {
                escaped = false;
            } else if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                inString = false;
            }
            continue;
        }
        if (c == '"') {
            inString = true;
        } else if (c == '[' || c == '{') {
            if (++depth > kMaxJsonDepth) {
                return false;
            }
        } else if (c == ']' || c == '}') {
            --depth;
        }
    }
    return true;
}

size_t keyIndexAfter(const std::vector<Keyframe>& keys, double seconds) {
    return static_cast<size_t>(std::upper_bound(keys.begin(), keys.end(), seconds, [](double t, const Keyframe& key) { return t < key.seconds; }) - keys.begin());
}

bool sameKey(const Keyframe& a, const Keyframe& b) {
    return a.seconds == b.seconds && a.value == b.value && a.shape == b.shape;
}

bool sameCue(const Cue& a, const Cue& b) {
    return a.seconds == b.seconds && a.target == b.target && a.value == b.value;
}

}

const char* keyShapeName(KeyShape shape) {
    switch (shape) {
    case KeyShape::Hold:
        return "hold";
    case KeyShape::Smooth:
        return "smooth";
    default:
        return "linear";
    }
}

KeyShape keyShapeFromName(const std::string& name) {
    if (name == "hold") {
        return KeyShape::Hold;
    }
    if (name == "smooth") {
        return KeyShape::Smooth;
    }
    return KeyShape::Linear;
}

size_t keySegment(const std::vector<Keyframe>& keys, double seconds) {
    if (!std::isfinite(seconds)) {
        return 0;
    }
    return keyIndexAfter(keys, seconds);
}

double easeAlong(KeyShape shape, double u) {
    u = std::clamp(u, 0.0, 1.0);
    if (shape == KeyShape::Hold) {
        return u >= 1.0 ? 1.0 : 0.0;
    }
    if (shape == KeyShape::Smooth) {
        return u * u * (3.0 - 2.0 * u);
    }
    return u;
}

float evaluateKeys(const std::vector<Keyframe>& keys, double seconds, bool stepsOnly) {
    if (keys.empty()) {
        return 0.0f;
    }
    const size_t after = keySegment(keys, seconds);
    if (after == 0) {
        return keys.front().value;
    }
    if (after >= keys.size()) {
        return keys.back().value;
    }
    const Keyframe& a = keys[after - 1];
    const Keyframe& b = keys[after];
    if (stepsOnly || a.shape == KeyShape::Hold) {
        return a.value;
    }
    const double span = b.seconds - a.seconds;
    const double u = easeAlong(a.shape, span > 0.0 ? (seconds - a.seconds) / span : 1.0);
    return a.value + (b.value - a.value) * static_cast<float>(u);
}

size_t timelineKeyCount(const ShowTimeline& timeline) {
    size_t total = 0;
    for (const Lane& lane : timeline.lanes) {
        total += lane.keys.size();
    }
    return total;
}

int findLane(const ShowTimeline& timeline, const std::string& target) {
    for (size_t i = 0; i < timeline.lanes.size(); ++i) {
        if (timeline.lanes[i].target == target) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

int addLane(ShowTimeline& timeline, const std::string& target) {
    if (target.empty() || target.size() > kMaxTargetText) {
        return -1;
    }
    const int existing = findLane(timeline, target);
    if (existing >= 0) {
        return existing;
    }
    if (timeline.lanes.size() >= kMaxTimelineLanes) {
        return -1;
    }
    Lane lane;
    lane.target = target;
    timeline.lanes.push_back(std::move(lane));
    return static_cast<int>(timeline.lanes.size() - 1);
}

bool removeLane(ShowTimeline& timeline, size_t lane) {
    if (lane >= timeline.lanes.size()) {
        return false;
    }
    timeline.lanes.erase(timeline.lanes.begin() + static_cast<std::ptrdiff_t>(lane));
    return true;
}

int insertKey(ShowTimeline& timeline, size_t lane, const Keyframe& key) {
    if (lane >= timeline.lanes.size() || !std::isfinite(key.seconds) || !std::isfinite(key.value)) {
        return -1;
    }
    Lane& target = timeline.lanes[lane];
    if (target.keys.size() >= kMaxLaneKeys || timelineKeyCount(timeline) >= kMaxTimelineKeys) {
        return -1;
    }
    Keyframe clamped = key;
    clamped.seconds = std::clamp(key.seconds, 0.0, kMaxTimelineSeconds);
    clamped.value = std::clamp(key.value, 0.0f, 1.0f);
    const size_t at = keyIndexAfter(target.keys, clamped.seconds);
    target.keys.insert(target.keys.begin() + static_cast<std::ptrdiff_t>(at), clamped);
    return static_cast<int>(at);
}

int moveKey(ShowTimeline& timeline, size_t lane, size_t key, double seconds, float value) {
    if (lane >= timeline.lanes.size() || key >= timeline.lanes[lane].keys.size() || !std::isfinite(seconds) || !std::isfinite(value)) {
        return -1;
    }
    std::vector<Keyframe>& keys = timeline.lanes[lane].keys;
    Keyframe moved = keys[key];
    moved.seconds = std::clamp(seconds, 0.0, kMaxTimelineSeconds);
    moved.value = std::clamp(value, 0.0f, 1.0f);
    keys.erase(keys.begin() + static_cast<std::ptrdiff_t>(key));
    const size_t at = keyIndexAfter(keys, moved.seconds);
    keys.insert(keys.begin() + static_cast<std::ptrdiff_t>(at), moved);
    return static_cast<int>(at);
}

bool removeKey(ShowTimeline& timeline, size_t lane, size_t key) {
    if (lane >= timeline.lanes.size() || key >= timeline.lanes[lane].keys.size()) {
        return false;
    }
    std::vector<Keyframe>& keys = timeline.lanes[lane].keys;
    keys.erase(keys.begin() + static_cast<std::ptrdiff_t>(key));
    return true;
}

bool setKeyShape(ShowTimeline& timeline, size_t lane, size_t key, KeyShape shape) {
    if (lane >= timeline.lanes.size() || key >= timeline.lanes[lane].keys.size()) {
        return false;
    }
    timeline.lanes[lane].keys[key].shape = shape;
    return true;
}

void setLoop(ShowTimeline& timeline, bool enabled, double start, double end) {
    start = std::isfinite(start) ? std::clamp(start, 0.0, kMaxTimelineSeconds) : 0.0;
    end = std::isfinite(end) ? std::clamp(end, 0.0, kMaxTimelineSeconds) : 0.0;
    if (end < start) {
        std::swap(start, end);
    }
    timeline.loop.enabled = enabled;
    timeline.loop.start = start;
    timeline.loop.end = end;
}


namespace {

bool overlapsOthers(const TimelineTrack& track, size_t self, double start, double end) {
    for (size_t i = 0; i < track.blocks.size(); ++i) {
        if (i == self) {
            continue;
        }
        const TimelineBlock& other = track.blocks[i];
        if (start < other.end() - 1.0e-9 && other.start < end - 1.0e-9) {
            return true;
        }
    }
    return false;
}

void sortBlocks(TimelineTrack& track) {
    std::stable_sort(track.blocks.begin(), track.blocks.end(), [](const TimelineBlock& a, const TimelineBlock& b) { return a.start < b.start; });
}

std::string clampText(std::string text, size_t limit = kMaxBlockText) {
    if (text.size() > limit) {
        text.resize(limit);
        while (!text.empty() && (static_cast<unsigned char>(text.back()) & 0xC0) == 0x80) {
            text.pop_back();
        }
        if (!text.empty() && static_cast<unsigned char>(text.back()) >= 0xC0) {
            text.pop_back();
        }
    }
    return text;
}

void cleanBlock(TimelineBlock& block) {
    block.start = std::clamp(std::isfinite(block.start) ? block.start : 0.0, 0.0, kMaxTimelineSeconds - kMinBlockLength);
    block.length = std::clamp(std::isfinite(block.length) ? block.length : 4.0, kMinBlockLength, std::max(kMinBlockLength, kMaxTimelineSeconds - block.start));
    block.fadeIn = std::clamp(std::isfinite(block.fadeIn) ? block.fadeIn : 0.0, 0.0, block.length);
    block.fadeOut = std::clamp(std::isfinite(block.fadeOut) ? block.fadeOut : 0.0, 0.0, block.length - block.fadeIn);
    block.offset = std::clamp(std::isfinite(block.offset) ? block.offset : 0.0, 0.0, kMaxTimelineSeconds);
    for (float& c : block.color) {
        c = std::clamp(std::isfinite(c) ? c : 0.5f, 0.0f, 1.0f);
    }
    block.source = clampText(block.source, kMaxBlockSource);
    block.label = clampText(block.label);
}

int indexOfId(const TimelineTrack& track, std::uint32_t id) {
    for (size_t i = 0; i < track.blocks.size(); ++i) {
        if (track.blocks[i].id == id) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

}

const char* trackKindName(TrackKind kind) {
    switch (kind) {
    case TrackKind::Effect:
        return "effect";
    case TrackKind::Column:
        return "column";
    case TrackKind::Audio:
        return "audio";
    default:
        return "clip";
    }
}

TrackKind trackKindFromName(const std::string& name, bool& known) {
    known = true;
    if (name == "clip") {
        return TrackKind::Clip;
    }
    if (name == "effect") {
        return TrackKind::Effect;
    }
    if (name == "column") {
        return TrackKind::Column;
    }
    if (name == "audio") {
        return TrackKind::Audio;
    }
    known = false;
    return TrackKind::Clip;
}

const std::vector<TimelineLabel>& timelineLabels() {
    static const std::vector<TimelineLabel> labels = {
        {"Violet", {0.62f, 0.50f, 0.88f}},
        {"Iris", {0.43f, 0.55f, 0.94f}},
        {"Caribbean", {0.11f, 0.78f, 0.65f}},
        {"Lavender", {0.89f, 0.52f, 0.91f}},
        {"Cerulean", {0.10f, 0.66f, 0.87f}},
        {"Forest", {0.37f, 0.65f, 0.21f}},
        {"Rose", {0.90f, 0.39f, 0.50f}},
        {"Mango", {0.94f, 0.60f, 0.18f}},
        {"Purple", {0.56f, 0.22f, 0.78f}},
        {"Blue", {0.23f, 0.33f, 0.91f}},
        {"Teal", {0.18f, 0.64f, 0.65f}},
        {"Magenta", {0.91f, 0.18f, 0.64f}},
        {"Tan", {0.81f, 0.65f, 0.49f}},
        {"Green", {0.23f, 0.64f, 0.23f}},
        {"Brown", {0.58f, 0.35f, 0.17f}},
        {"Yellow", {0.89f, 0.83f, 0.21f}}};
    return labels;
}

std::array<float, 3> trackDefaultColor(TrackKind kind) {
    const std::vector<TimelineLabel>& labels = timelineLabels();
    switch (kind) {
    case TrackKind::Effect:
        return labels[7].color;
    case TrackKind::Column:
        return labels[2].color;
    case TrackKind::Audio:
        return labels[5].color;
    default:
        return labels[0].color;
    }
}

int addTrack(ShowTimeline& timeline, TrackKind kind, const std::string& name, int target) {
    if (timeline.tracks.size() >= kMaxTimelineTracks) {
        return -1;
    }
    TimelineTrack track;
    track.kind = kind;
    track.name = clampText(name);
    track.color = trackDefaultColor(kind);
    track.target = std::clamp(target, kind == TrackKind::Effect ? 0 : 1, kTimelineLayers);
    timeline.tracks.push_back(std::move(track));
    return static_cast<int>(timeline.tracks.size()) - 1;
}

bool removeTrack(ShowTimeline& timeline, size_t track) {
    if (track >= timeline.tracks.size()) {
        return false;
    }
    timeline.tracks.erase(timeline.tracks.begin() + static_cast<std::ptrdiff_t>(track));
    return true;
}

int placeBlock(ShowTimeline& timeline, size_t track, TimelineBlock block) {
    if (track >= timeline.tracks.size() || timeline.tracks[track].blocks.size() >= kMaxTrackBlocks) {
        return -1;
    }
    TimelineTrack& t = timeline.tracks[track];
    cleanBlock(block);
    if (block.id == 0 || indexOfId(t, block.id) >= 0) {
        block.id = timeline.nextBlockId++;
        if (timeline.nextBlockId == 0) {
            timeline.nextBlockId = 1;
        }
    }
    const size_t none = t.blocks.size();
    double start = block.start;
    for (int guard = 0; guard < static_cast<int>(kMaxTrackBlocks) + 2 && overlapsOthers(t, none, start, start + block.length); ++guard) {
        double next = start;
        for (const TimelineBlock& other : t.blocks) {
            if (start < other.end() && other.start < start + block.length) {
                next = std::max(next, other.end());
            }
        }
        start = next;
    }
    if (start + block.length > kMaxTimelineSeconds || overlapsOthers(t, none, start, start + block.length)) {
        return -1;
    }
    block.start = start;
    const std::uint32_t id = block.id;
    if (block.end() > timeline.length) {
        timeline.length = std::min(kMaxTimelineSeconds, std::ceil(block.end() / 60.0) * 60.0);
    }
    t.blocks.push_back(std::move(block));
    sortBlocks(t);
    return indexOfId(t, id);
}

int moveBlock(ShowTimeline& timeline, size_t track, size_t block, double start, double length, double offset) {
    if (track >= timeline.tracks.size() || block >= timeline.tracks[track].blocks.size()) {
        return -1;
    }
    TimelineTrack& t = timeline.tracks[track];
    TimelineBlock moved = t.blocks[block];
    moved.start = start;
    moved.length = length;
    if (offset >= 0.0) {
        moved.offset = offset;
    }
    cleanBlock(moved);
    if (overlapsOthers(t, block, moved.start, moved.end())) {
        return static_cast<int>(block);
    }
    const std::uint32_t id = moved.id;
    if (moved.end() > timeline.length) {
        timeline.length = std::min(kMaxTimelineSeconds, std::ceil(moved.end() / 60.0) * 60.0);
    }
    t.blocks[block] = moved;
    sortBlocks(t);
    return indexOfId(t, id);
}

int splitBlock(ShowTimeline& timeline, size_t track, size_t block, double at) {
    if (track >= timeline.tracks.size() || block >= timeline.tracks[track].blocks.size() || timeline.tracks[track].blocks.size() >= kMaxTrackBlocks) {
        return -1;
    }
    TimelineTrack& t = timeline.tracks[track];
    TimelineBlock first = t.blocks[block];
    if (!(at - first.start >= kMinBlockLength && first.end() - at >= kMinBlockLength)) {
        return -1;
    }
    TimelineBlock second = first;
    second.id = timeline.nextBlockId++;
    if (timeline.nextBlockId == 0) {
        timeline.nextBlockId = 1;
    }
    second.start = at;
    second.length = first.end() - at;
    second.offset = t.kind == TrackKind::Effect ? 0.0 : first.offset + (at - first.start);
    second.fadeIn = 0.0;
    second.fadeOut = std::min(first.fadeOut, second.length);
    first.length = at - first.start;
    first.fadeOut = 0.0;
    first.fadeIn = std::min(first.fadeIn, first.length);
    t.blocks[block] = first;
    const std::uint32_t id = second.id;
    t.blocks.push_back(second);
    sortBlocks(t);
    return indexOfId(t, id);
}

bool removeBlock(ShowTimeline& timeline, size_t track, size_t block) {
    if (track >= timeline.tracks.size() || block >= timeline.tracks[track].blocks.size()) {
        return false;
    }
    TimelineTrack& t = timeline.tracks[track];
    t.blocks.erase(t.blocks.begin() + static_cast<std::ptrdiff_t>(block));
    return true;
}

int blockAt(const TimelineTrack& track, double seconds) {
    for (size_t i = 0; i < track.blocks.size(); ++i) {
        if (seconds >= track.blocks[i].start && seconds < track.blocks[i].end()) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

int findBlockById(const TimelineTrack& track, std::uint32_t id) {
    return indexOfId(track, id);
}

float blockFade(const TimelineBlock& block, double seconds) {
    double amount = 1.0;
    if (block.fadeIn > 1.0e-6) {
        amount = std::min(amount, (seconds - block.start) / block.fadeIn);
    }
    if (block.fadeOut > 1.0e-6) {
        amount = std::min(amount, (block.end() - seconds) / block.fadeOut);
    }
    return static_cast<float>(std::clamp(amount, 0.0, 1.0));
}

void blockRoom(const TimelineTrack& track, size_t block, double& low, double& high) {
    low = 0.0;
    high = kMaxTimelineSeconds;
    if (block >= track.blocks.size()) {
        return;
    }
    const TimelineBlock& self = track.blocks[block];
    for (size_t i = 0; i < track.blocks.size(); ++i) {
        if (i == block) {
            continue;
        }
        const TimelineBlock& other = track.blocks[i];
        if (other.end() <= self.start + 1.0e-9) {
            low = std::max(low, other.end());
        } else if (other.start >= self.end() - 1.0e-9) {
            high = std::min(high, other.start);
        }
    }
}

double timelineLength(const ShowTimeline& timeline) {
    double end = 0.0;
    for (const Lane& lane : timeline.lanes) {
        if (!lane.keys.empty()) {
            end = std::max(end, lane.keys.back().seconds);
        }
    }
    for (const TimelineTrack& track : timeline.tracks) {
        for (const TimelineBlock& block : track.blocks) {
            end = std::max(end, block.end());
        }
    }
    return end;
}

bool sameDoc(const TimelineDoc& a, const TimelineDoc& b) {
    if (a.timeline.loop.enabled != b.timeline.loop.enabled || a.timeline.loop.start != b.timeline.loop.start || a.timeline.loop.end != b.timeline.loop.end || a.timeline.length != b.timeline.length || !(a.timeline.grid == b.timeline.grid)) {
        return false;
    }
    if (a.timeline.lanes.size() != b.timeline.lanes.size() || a.cues.size() != b.cues.size() || a.timeline.tracks != b.timeline.tracks) {
        return false;
    }
    for (size_t i = 0; i < a.timeline.lanes.size(); ++i) {
        const Lane& x = a.timeline.lanes[i];
        const Lane& y = b.timeline.lanes[i];
        if (x.target != y.target || x.muted != y.muted || x.keys.size() != y.keys.size()) {
            return false;
        }
        for (size_t k = 0; k < x.keys.size(); ++k) {
            if (!sameKey(x.keys[k], y.keys[k])) {
                return false;
            }
        }
    }
    for (size_t i = 0; i < a.cues.size(); ++i) {
        if (!sameCue(a.cues[i], b.cues[i])) {
            return false;
        }
    }
    return true;
}

size_t docBytes(const TimelineDoc& doc) {
    size_t total = sizeof(TimelineDoc);
    for (const Lane& lane : doc.timeline.lanes) {
        total += sizeof(Lane) + lane.target.capacity() + lane.keys.size() * sizeof(Keyframe);
    }
    for (const Cue& cue : doc.cues) {
        total += sizeof(Cue) + cue.target.capacity();
    }
    for (const TimelineTrack& track : doc.timeline.tracks) {
        total += sizeof(TimelineTrack) + track.name.capacity();
        for (const TimelineBlock& block : track.blocks) {
            total += sizeof(TimelineBlock) + block.source.capacity() + block.label.capacity();
        }
    }
    return total;
}

std::string timelineToJson(const ShowTimeline& timeline, int indent) {
    nlohmann::json doc;
    doc["version"] = kTimelineFileVersion;
    nlohmann::json loop;
    loop["enabled"] = timeline.loop.enabled;
    loop["start"] = roundSix(timeline.loop.start);
    loop["end"] = roundSix(timeline.loop.end);
    doc["loop"] = loop;
    if (std::fabs(timeline.length - fitShowLength(timeline)) > 1.0e-6) {
        doc["length"] = roundSix(timeline.length);
    }
    if (!(timeline.grid == TimelineGrid{})) {
        doc["grid"] = gridToJson(timeline.grid);
    }
    nlohmann::json lanes = nlohmann::json::array();
    for (const Lane& lane : timeline.lanes) {
        nlohmann::json item;
        item["target"] = lane.target;
        item["muted"] = lane.muted;
        nlohmann::json keys = nlohmann::json::array();
        for (const Keyframe& key : lane.keys) {
            nlohmann::json entry;
            entry["seconds"] = roundSix(key.seconds);
            entry["value"] = roundSix(static_cast<double>(key.value));
            entry["shape"] = keyShapeName(key.shape);
            keys.push_back(entry);
        }
        item["keys"] = keys;
        lanes.push_back(item);
    }
    doc["lanes"] = lanes;
    if (!timeline.tracks.empty()) {
        nlohmann::json tracks = nlohmann::json::array();
        for (const TimelineTrack& track : timeline.tracks) {
            nlohmann::json item;
            item["name"] = track.name;
            item["kind"] = trackKindName(track.kind);
            item["target"] = track.target;
            if (track.muted) {
                item["muted"] = true;
            }
            if (track.locked) {
                item["locked"] = true;
            }
            item["color"] = {roundSix(track.color[0]), roundSix(track.color[1]), roundSix(track.color[2])};
            nlohmann::json blocks = nlohmann::json::array();
            for (const TimelineBlock& block : track.blocks) {
                nlohmann::json entry;
                entry["start"] = roundSix(block.start);
                entry["length"] = roundSix(block.length);
                entry["source"] = block.source;
                if (!block.label.empty()) {
                    entry["label"] = block.label;
                }
                entry["color"] = {roundSix(block.color[0]), roundSix(block.color[1]), roundSix(block.color[2])};
                if (block.fadeIn > 0.0) {
                    entry["fadeIn"] = roundSix(block.fadeIn);
                }
                if (block.fadeOut > 0.0) {
                    entry["fadeOut"] = roundSix(block.fadeOut);
                }
                if (block.offset > 0.0) {
                    entry["offset"] = roundSix(block.offset);
                }
                blocks.push_back(entry);
            }
            item["blocks"] = blocks;
            tracks.push_back(item);
        }
        doc["tracks"] = tracks;
    }
    return doc.dump(indent, ' ', false, nlohmann::json::error_handler_t::replace);
}

bool timelineFromJson(const std::string& text, ShowTimeline& timeline) {
    if (text.empty() || text.size() > kMaxTimelineText || !shallowEnough(text)) {
        return false;
    }
    const nlohmann::json doc = nlohmann::json::parse(text, nullptr, false);
    if (!doc.is_object()) {
        return false;
    }
    const auto version = doc.find("version");
    if (version != doc.end() && version->is_number_integer() && version->get<int>() > kTimelineFileVersion) {
        return false;
    }
    ShowTimeline parsed;
    const auto loop = doc.find("loop");
    if (loop != doc.end() && loop->is_object()) {
        const auto enabled = loop->find("enabled");
        const auto start = loop->find("start");
        const auto end = loop->find("end");
        if (start != loop->end() && end != loop->end() && start->is_number() && end->is_number()) {
            const double a = start->get<double>();
            const double b = end->get<double>();
            if (finiteIn(a, 0.0, kMaxTimelineSeconds) && finiteIn(b, 0.0, kMaxTimelineSeconds)) {
                setLoop(parsed, enabled != loop->end() && enabled->is_boolean() && enabled->get<bool>(), a, b);
            }
        }
    }
    const auto lengthIt = doc.find("length");
    const bool hasLength = lengthIt != doc.end() && lengthIt->is_number() && finiteIn(lengthIt->get<double>(), kMinShowLength, kMaxTimelineSeconds);
    if (hasLength) {
        parsed.length = lengthIt->get<double>();
    }
    const auto grid = doc.find("grid");
    if (grid != doc.end()) {
        parsed.grid = gridFromJson(*grid);
    }
    const auto lanes = doc.find("lanes");
    if (lanes == doc.end() || !lanes->is_array()) {
        return false;
    }
    {
        size_t totalKeys = 0;
        for (const nlohmann::json& item : *lanes) {
            if (!item.is_object() || parsed.lanes.size() >= kMaxTimelineLanes) {
                continue;
            }
            const auto target = item.find("target");
            if (target == item.end() || !target->is_string()) {
                continue;
            }
            Lane lane;
            lane.target = target->get<std::string>();
            if (lane.target.empty() || lane.target.size() > kMaxTargetText || findLane(parsed, lane.target) >= 0) {
                continue;
            }
            const auto muted = item.find("muted");
            lane.muted = muted != item.end() && muted->is_boolean() && muted->get<bool>();
            const auto keys = item.find("keys");
            if (keys != item.end() && keys->is_array()) {
                for (const nlohmann::json& entry : *keys) {
                    if (!entry.is_object() || lane.keys.size() >= kMaxLaneKeys || totalKeys >= kMaxTimelineKeys) {
                        continue;
                    }
                    const auto seconds = entry.find("seconds");
                    const auto value = entry.find("value");
                    if (seconds == entry.end() || value == entry.end() || !seconds->is_number() || !value->is_number()) {
                        continue;
                    }
                    const double t = seconds->get<double>();
                    const double v = value->get<double>();
                    if (!finiteIn(t, 0.0, kMaxTimelineSeconds) || !std::isfinite(v)) {
                        continue;
                    }
                    Keyframe key;
                    key.seconds = t;
                    key.value = std::clamp(static_cast<float>(v), 0.0f, 1.0f);
                    const auto shape = entry.find("shape");
                    if (shape != entry.end() && shape->is_string()) {
                        key.shape = keyShapeFromName(shape->get<std::string>());
                    }
                    lane.keys.push_back(key);
                    ++totalKeys;
                }
                std::stable_sort(lane.keys.begin(), lane.keys.end(), [](const Keyframe& a, const Keyframe& b) { return a.seconds < b.seconds; });
            }
            parsed.lanes.push_back(std::move(lane));
        }
    }
    const auto tracks = doc.find("tracks");
    if (tracks != doc.end() && tracks->is_array()) {
        for (const nlohmann::json& item : *tracks) {
            if (!item.is_object() || parsed.tracks.size() >= kMaxTimelineTracks) {
                continue;
            }
            const auto kindIt = item.find("kind");
            bool known = false;
            const TrackKind kind = kindIt != item.end() && kindIt->is_string() ? trackKindFromName(kindIt->get<std::string>(), known) : TrackKind::Clip;
            if (!known) {
                continue;
            }
            const auto nameIt = item.find("name");
            const auto targetIt = item.find("target");
            const int target = targetIt != item.end() && targetIt->is_number_integer() ? targetIt->get<int>() : 1;
            const int index = addTrack(parsed, kind, nameIt != item.end() && nameIt->is_string() ? nameIt->get<std::string>() : std::string(), target);
            if (index < 0) {
                continue;
            }
            TimelineTrack& track = parsed.tracks[static_cast<size_t>(index)];
            const auto mutedIt = item.find("muted");
            track.muted = mutedIt != item.end() && mutedIt->is_boolean() && mutedIt->get<bool>();
            const auto lockedIt = item.find("locked");
            track.locked = lockedIt != item.end() && lockedIt->is_boolean() && lockedIt->get<bool>();
            const auto trackColor = item.find("color");
            if (trackColor != item.end() && trackColor->is_array() && trackColor->size() == 3) {
                for (size_t c = 0; c < 3; ++c) {
                    if ((*trackColor)[c].is_number()) {
                        const double value = (*trackColor)[c].get<double>();
                        track.color[c] = std::isfinite(value) ? static_cast<float>(std::clamp(value, 0.0, 1.0)) : track.color[c];
                    }
                }
            }
            const auto blocks = item.find("blocks");
            if (blocks == item.end() || !blocks->is_array()) {
                continue;
            }
            for (const nlohmann::json& entry : *blocks) {
                if (!entry.is_object()) {
                    continue;
                }
                const auto start = entry.find("start");
                const auto length = entry.find("length");
                const auto source = entry.find("source");
                if (start == entry.end() || length == entry.end() || !start->is_number() || !length->is_number() || source == entry.end() || !source->is_string()) {
                    continue;
                }
                TimelineBlock block;
                block.start = start->get<double>();
                block.length = length->get<double>();
                if (!finiteIn(block.start, 0.0, kMaxTimelineSeconds) || !finiteIn(block.length, kMinBlockLength, kMaxTimelineSeconds)) {
                    continue;
                }
                block.source = source->get<std::string>();
                const auto label = entry.find("label");
                if (label != entry.end() && label->is_string()) {
                    block.label = label->get<std::string>();
                }
                const auto color = entry.find("color");
                if (color != entry.end() && color->is_array() && color->size() == 3) {
                    for (size_t c = 0; c < 3; ++c) {
                        if ((*color)[c].is_number()) {
                            block.color[c] = static_cast<float>((*color)[c].get<double>());
                        }
                    }
                }
                const auto fadeIn = entry.find("fadeIn");
                if (fadeIn != entry.end() && fadeIn->is_number()) {
                    block.fadeIn = fadeIn->get<double>();
                }
                const auto fadeOut = entry.find("fadeOut");
                if (fadeOut != entry.end() && fadeOut->is_number()) {
                    block.fadeOut = fadeOut->get<double>();
                }
                const auto offset = entry.find("offset");
                if (offset != entry.end() && offset->is_number()) {
                    block.offset = offset->get<double>();
                }
                placeBlock(parsed, static_cast<size_t>(index), block);
            }
        }
    }
    if (!hasLength) {
        parsed.length = fitShowLength(parsed);
    }
    timeline = std::move(parsed);
    return true;
}

bool tracksMatch(TrackKind a, TrackKind b) {
    return a == b;
}

namespace {

struct BlockSpan {
    double start = 0.0;
    double end = 0.0;
    bool moved = false;
};

bool roomForMoved(std::vector<BlockSpan>& spans) {
    std::sort(spans.begin(), spans.end(), [](const BlockSpan& a, const BlockSpan& b) { return a.start < b.start; });
    double movedEnd = 0.0;
    double stayingEnd = 0.0;
    for (const BlockSpan& span : spans) {
        const double taken = span.moved ? std::max(movedEnd, stayingEnd) : movedEnd;
        if (span.start < taken - 1.0e-9) {
            return false;
        }
        double& end = span.moved ? movedEnd : stayingEnd;
        end = std::max(end, span.end);
    }
    return true;
}

bool planGroup(const ShowTimeline& timeline, const std::vector<GroupMove>& moves, std::vector<std::vector<TimelineBlock>>& placed) {
    const size_t count = timeline.tracks.size();
    placed.assign(count, {});
    std::vector<std::vector<std::uint32_t>> leaving(count);
    for (const GroupMove& move : moves) {
        if (move.ref.track >= count) {
            return false;
        }
        const TimelineTrack& from = timeline.tracks[move.ref.track];
        const int index = indexOfId(from, move.ref.id);
        if (index < 0 || from.locked) {
            return false;
        }
        const long long target = static_cast<long long>(move.ref.track) + move.trackShift;
        if (target < 0 || target >= static_cast<long long>(count)) {
            return false;
        }
        const TimelineTrack& to = timeline.tracks[static_cast<size_t>(target)];
        if (to.locked || !tracksMatch(from.kind, to.kind)) {
            return false;
        }
        TimelineBlock block = from.blocks[static_cast<size_t>(index)];
        if (!std::isfinite(move.start) || move.start < 0.0 || move.start + block.length > kMaxTimelineSeconds) {
            return false;
        }
        block.start = move.start;
        placed[static_cast<size_t>(target)].push_back(block);
        leaving[move.ref.track].push_back(move.ref.id);
    }
    for (size_t t = 0; t < count; ++t) {
        if (placed[t].empty()) {
            continue;
        }
        std::sort(leaving[t].begin(), leaving[t].end());
        std::vector<BlockSpan> spans;
        spans.reserve(placed[t].size() + timeline.tracks[t].blocks.size());
        for (const TimelineBlock& block : placed[t]) {
            spans.push_back({block.start, block.end(), true});
        }
        for (const TimelineBlock& other : timeline.tracks[t].blocks) {
            if (!std::binary_search(leaving[t].begin(), leaving[t].end(), other.id)) {
                spans.push_back({other.start, other.end(), false});
            }
        }
        if (spans.size() > kMaxTrackBlocks || !roomForMoved(spans)) {
            return false;
        }
    }
    return true;
}

}

bool canMoveGroup(const ShowTimeline& timeline, const std::vector<GroupMove>& moves) {
    std::vector<std::vector<TimelineBlock>> placed;
    return !moves.empty() && planGroup(timeline, moves, placed);
}

bool moveGroup(ShowTimeline& timeline, const std::vector<GroupMove>& moves, std::vector<BlockRef>* moved) {
    std::vector<std::vector<TimelineBlock>> placed;
    if (moves.empty() || !planGroup(timeline, moves, placed)) {
        return false;
    }
    std::vector<std::vector<std::uint32_t>> leaving(timeline.tracks.size());
    for (const GroupMove& move : moves) {
        leaving[move.ref.track].push_back(move.ref.id);
    }
    for (size_t t = 0; t < leaving.size(); ++t) {
        std::sort(leaving[t].begin(), leaving[t].end());
        std::erase_if(timeline.tracks[t].blocks, [&ids = leaving[t]](const TimelineBlock& block) { return std::binary_search(ids.begin(), ids.end(), block.id); });
    }
    if (moved != nullptr) {
        moved->clear();
    }
    for (size_t t = 0; t < placed.size(); ++t) {
        for (TimelineBlock& block : placed[t]) {
            cleanBlock(block);
            if (moved != nullptr) {
                moved->push_back(BlockRef{t, block.id});
            }
            timeline.tracks[t].blocks.push_back(block);
        }
        sortBlocks(timeline.tracks[t]);
    }
    double end = 0.0;
    for (const auto& list : placed) {
        for (const TimelineBlock& block : list) {
            end = std::max(end, block.end());
        }
    }
    if (end > timeline.length) {
        timeline.length = std::min(kMaxTimelineSeconds, std::ceil(end / 60.0) * 60.0);
    }
    return true;
}

bool moveTrack(ShowTimeline& timeline, size_t from, size_t to) {
    if (from >= timeline.tracks.size() || to >= timeline.tracks.size() || from == to) {
        return false;
    }
    TimelineTrack track = std::move(timeline.tracks[from]);
    timeline.tracks.erase(timeline.tracks.begin() + static_cast<std::ptrdiff_t>(from));
    timeline.tracks.insert(timeline.tracks.begin() + static_cast<std::ptrdiff_t>(to), std::move(track));
    return true;
}

void setShowLength(ShowTimeline& timeline, double seconds) {
    if (!std::isfinite(seconds)) {
        return;
    }
    timeline.length = std::clamp(seconds, kMinShowLength, kMaxTimelineSeconds);
}

double fitShowLength(const ShowTimeline& timeline) {
    double end = timelineLength(timeline);
    if (timeline.loop.enabled) {
        end = std::max(end, timeline.loop.end);
    }
    if (end <= kDefaultShowLength) {
        return kDefaultShowLength;
    }
    return std::min(kMaxTimelineSeconds, std::ceil(end / 60.0) * 60.0);
}

const char* timelineSourceName(TimelineSourceChoice choice) {
    switch (choice) {
    case TimelineSourceChoice::Timecode:
        return "timecode";
    case TimelineSourceChoice::Transport:
        return "transport";
    default:
        return "auto";
    }
}

TimelineSourceChoice timelineSourceFromName(const std::string& name) {
    if (name == "timecode") {
        return TimelineSourceChoice::Timecode;
    }
    if (name == "transport") {
        return TimelineSourceChoice::Transport;
    }
    return TimelineSourceChoice::Auto;
}

const char* lostPolicyName(LostPolicy policy) {
    return policy == LostPolicy::Continue ? "continue" : "hold";
}

LostPolicy lostPolicyFromName(const std::string& name) {
    return name == "continue" ? LostPolicy::Continue : LostPolicy::Hold;
}

const char* overridePolicyName(OverridePolicy policy) {
    return policy == OverridePolicy::UntilReleased ? "released" : "segment";
}

OverridePolicy overridePolicyFromName(const std::string& name) {
    return name == "released" ? OverridePolicy::UntilReleased : OverridePolicy::NextSegment;
}

void TimelineRunner::configure(const TimelineConfig& config) {
    const bool wasEnabled = config_.enabled;
    const TimelineSourceChoice oldSource = config_.source;
    config_ = config;
    if (!config_.enabled || !wasEnabled) {
        following_ = false;
        lost_ = false;
        wantPlay_ = false;
        advancing_ = false;
        engaged_ = false;
        havePosition_ = false;
        armStart_ = true;
        seekPending_ = false;
        needAnchor_ = true;
        lanes_.clear();
        return;
    }
    if (config_.source != oldSource) {
        if (config_.source == TimelineSourceChoice::Transport) {
            following_ = false;
            lost_ = false;
        }
        if (config_.source == TimelineSourceChoice::Timecode) {
            wantPlay_ = false;
        }
        needAnchor_ = true;
    }
}

void TimelineRunner::play() {
    if (!config_.enabled || following_ || config_.source == TimelineSourceChoice::Timecode) {
        return;
    }
    wantPlay_ = true;
    needAnchor_ = true;
    lost_ = false;
    engaged_ = true;
}

void TimelineRunner::pause() {
    if (!config_.enabled || following_ || config_.source == TimelineSourceChoice::Timecode) {
        return;
    }
    wantPlay_ = false;
    armStart_ = false;
    lost_ = false;
}

void TimelineRunner::toggle() {
    if (wantPlay_) {
        pause();
    } else {
        play();
    }
}

void TimelineRunner::stop() {
    if (!config_.enabled || following_ || config_.source == TimelineSourceChoice::Timecode) {
        return;
    }
    wantPlay_ = false;
    lost_ = false;
    seekPending_ = true;
    seekTo_ = 0.0;
    armStart_ = true;
    engaged_ = true;
}

void TimelineRunner::seek(double seconds) {
    if (!config_.enabled || following_ || config_.source == TimelineSourceChoice::Timecode || !std::isfinite(seconds)) {
        return;
    }
    seekPending_ = true;
    seekTo_ = std::clamp(seconds, 0.0, kMaxTimelineSeconds);
    armStart_ = true;
    needAnchor_ = true;
    engaged_ = true;
}

TimelineState TimelineRunner::state() const {
    if (!config_.enabled) {
        return TimelineState::Off;
    }
    if (following_) {
        return TimelineState::Following;
    }
    if (lost_) {
        return wantPlay_ ? TimelineState::LostRunning : TimelineState::LostHolding;
    }
    if (config_.source == TimelineSourceChoice::Timecode) {
        return TimelineState::Waiting;
    }
    if (wantPlay_) {
        return advancing_ ? TimelineState::Playing : TimelineState::Paused;
    }
    return armStart_ ? TimelineState::Stopped : TimelineState::Paused;
}

LaneStatus TimelineRunner::laneStatus(const std::string& target) const {
    const auto found = lanes_.find(target);
    return found == lanes_.end() ? LaneStatus::Idle : found->second.status;
}

bool TimelineRunner::overridden(const std::string& target) const {
    const auto found = lanes_.find(target);
    return found != lanes_.end() && found->second.overridden;
}

void TimelineRunner::release(const std::string& target) {
    const auto found = lanes_.find(target);
    if (found != lanes_.end()) {
        found->second.overridden = false;
        found->second.hasWritten = false;
    }
}

void TimelineRunner::releaseAll() {
    lanes_.clear();
}

size_t TimelineRunner::overriddenCount() const {
    size_t count = 0;
    for (const auto& entry : lanes_) {
        if (entry.second.overridden) {
            ++count;
        }
    }
    return count;
}

void TimelineRunner::anchorAt(double position, double clock) {
    anchorPosition_ = position;
    anchorClock_ = clock;
}

void TimelineRunner::fireRange(const std::vector<Cue>& cues, double from, double to, double late, TimelineHost& host) {
    for (size_t index : dueCues(cues, from, to)) {
        host.fireLate(cues[index], std::max(to - cues[index].seconds + late, 0.0));
        ++cuesFired_;
    }
}

size_t TimelineRunner::countCues(const std::vector<Cue>& cues, double from, double to) const {
    return dueCues(cues, from, to).size();
}

void TimelineRunner::pruneRuntime(const ShowTimeline& timeline) {
    for (auto it = lanes_.begin(); it != lanes_.end();) {
        if (findLane(timeline, it->first) < 0) {
            it = lanes_.erase(it);
        } else {
            ++it;
        }
    }
}

void TimelineRunner::driveLanes(const ShowTimeline& timeline, TimelineHost& host) {
    if (lanes_.size() > timeline.lanes.size()) {
        pruneRuntime(timeline);
    }
    for (const Lane& lane : timeline.lanes) {
        LaneRuntime& runtime = lanes_[lane.target];
        if (lane.muted) {
            runtime.status = LaneStatus::Muted;
            runtime.hasWritten = false;
            runtime.overridden = false;
            continue;
        }
        const LaneKind kind = host.laneKind(lane.target);
        if (kind == LaneKind::Refused) {
            runtime.status = LaneStatus::Unavailable;
            continue;
        }
        if (lane.keys.empty()) {
            runtime.status = LaneStatus::Idle;
            continue;
        }
        const int subject = host.subject(lane.target);
        if (subject != runtime.subject) {
            runtime.subject = subject;
            runtime.hasWritten = false;
            runtime.overridden = false;
        }
        const bool toggle = kind == LaneKind::Toggle;
        const double lead = advancing_ ? std::clamp(host.leadSeconds(lane.target), 0.0, kMaxLaneLead) : 0.0;
        double at = position_ + lead;
        if (lead > 0.0 && timeline.loop.usable() && position_ < timeline.loop.end && at >= timeline.loop.end) {
            at = timeline.loop.start + std::fmod(at - timeline.loop.end, timeline.loop.end - timeline.loop.start);
        }
        float wanted = evaluateKeys(lane.keys, at, toggle);
        if (toggle) {
            wanted = wanted >= 0.5f ? 1.0f : 0.0f;
        }
        float current = 0.0f;
        const bool haveCurrent = host.read(lane.target, current);
        if (runtime.overridden) {
            if (config_.override == OverridePolicy::NextSegment && keySegment(lane.keys, at) != runtime.segment) {
                runtime.overridden = false;
                runtime.hasWritten = false;
            } else {
                runtime.status = LaneStatus::Overridden;
                continue;
            }
        }
        if (runtime.hasWritten && haveCurrent && std::fabs(current - runtime.lastRead) > kOverrideTolerance) {
            runtime.overridden = true;
            runtime.segment = keySegment(lane.keys, at);
            runtime.status = LaneStatus::Overridden;
            ++overrides_;
            continue;
        }
        if (!runtime.hasWritten || std::fabs(wanted - runtime.lastWanted) > kWriteTolerance) {
            if (host.write(lane.target, wanted)) {
                float after = wanted;
                if (!host.read(lane.target, after)) {
                    after = wanted;
                }
                runtime.lastRead = after;
                runtime.lastWanted = wanted;
                runtime.hasWritten = true;
                ++writes_;
            }
        }
        runtime.status = LaneStatus::Following;
    }
}

void TimelineRunner::writeAgain(const ShowTimeline& timeline, TimelineHost& host) {
    if (!config_.enabled || !engaged_) {
        return;
    }
    for (auto& entry : lanes_) {
        entry.second.hasWritten = false;
    }
    driveLanes(timeline, host);
}

void TimelineRunner::update(const TimelineInputs& inputs, const ShowTimeline& timeline, const std::vector<Cue>& cues, TimelineHost& host) {
    if (!config_.enabled) {
        return;
    }
    const bool hadPosition = havePosition_;
    const double previous = position_;
    bool discontinuity = false;
    bool wrapped = false;
    double wrapFrom = 0.0;
    double wrapTo = 0.0;
    const bool clockOk = std::isfinite(inputs.clock);
    const bool timecodeOk = config_.source != TimelineSourceChoice::Transport && inputs.timecodeValid && std::isfinite(inputs.timecodeSeconds) && inputs.timecodeSeconds >= 0.0;

    if (timecodeOk) {
        if (!following_) {
            following_ = true;
            lost_ = false;
            wantPlay_ = false;
            if (hadPosition) {
                ++clockChanges_;
                discontinuity = true;
            }
        }
        position_ = std::min(inputs.timecodeSeconds, kMaxTimelineSeconds);
        advancing_ = true;
        engaged_ = true;
        armStart_ = false;
        seekPending_ = false;
    } else {
        if (following_) {
            following_ = false;
            lost_ = true;
            ++timecodeLosses_;
            wantPlay_ = config_.lost == LostPolicy::Continue;
            needAnchor_ = true;
            armStart_ = false;
            advancing_ = false;
        }
        if (config_.source == TimelineSourceChoice::Timecode && !lost_) {
            advancing_ = false;
        } else {
            if (seekPending_) {
                position_ = seekTo_;
                seekPending_ = false;
                discontinuity = true;
                needAnchor_ = true;
            }
            const bool shouldAdvance = wantPlay_ && inputs.running && clockOk;
            if (shouldAdvance) {
                if (!advancing_ || needAnchor_ || inputs.clock < anchorClock_) {
                    anchorAt(position_, inputs.clock);
                }
                needAnchor_ = false;
                position_ = std::clamp(anchorPosition_ + (inputs.clock - anchorClock_), 0.0, kMaxTimelineSeconds);
                if (timeline.loop.usable() && hadPosition && !discontinuity && previous < timeline.loop.end && position_ >= timeline.loop.end) {
                    const double length = timeline.loop.end - timeline.loop.start;
                    const double over = std::fmod(position_ - timeline.loop.end, length);
                    wrapFrom = previous;
                    wrapTo = timeline.loop.start + over;
                    wrapped = true;
                    position_ = wrapTo;
                    anchorAt(position_, inputs.clock);
                    ++loopWraps_;
                }
            } else {
                needAnchor_ = true;
            }
            advancing_ = shouldAdvance;
        }
    }
    havePosition_ = true;

    if (hadPosition && !discontinuity && !wrapped) {
        const double step = position_ - previous;
        if (step < 0.0 || step > kTimelineMaxStep) {
            discontinuity = true;
        }
    }
    if (discontinuity && hadPosition) {
        ++seeks_;
        if (!following_ && config_.cues && advancing_ && position_ > previous) {
            cuesSkipped_ += countCues(cues, previous + kCueEdge, position_ + kCueEdge);
        }
    }

    const bool ownsCues = config_.cues && advancing_ && !following_;
    if (ownsCues) {
        if (wrapped) {
            fireRange(cues, wrapFrom + kCueEdge, timeline.loop.end, wrapTo - timeline.loop.start, host);
            fireRange(cues, timeline.loop.start - kStartEpsilon, wrapTo + kCueEdge, 0.0, host);
        } else if (armStart_) {
            fireRange(cues, position_ - kStartEpsilon, position_ + kCueEdge, 0.0, host);
        } else if (!discontinuity) {
            fireRange(cues, previous + kCueEdge, position_ + kCueEdge, 0.0, host);
        }
    }
    if (advancing_) {
        armStart_ = false;
    }

    if (engaged_) {
        driveLanes(timeline, host);
    }
}

void TimelineHistory::reset() {
    undo_.clear();
    redo_.clear();
    bytes_ = 0;
}

void TimelineHistory::trim() {
    while (undo_.size() > kLimit) {
        undo_.erase(undo_.begin());
    }
    while (redo_.size() > kLimit) {
        redo_.erase(redo_.begin());
    }
    auto total = [this]() {
        size_t sum = 0;
        for (const TimelineDoc& doc : undo_) {
            sum += docBytes(doc);
        }
        for (const TimelineDoc& doc : redo_) {
            sum += docBytes(doc);
        }
        return sum;
    };
    bytes_ = total();
    while (bytes_ > kBudgetBytes && undo_.size() + redo_.size() > 1) {
        if (!undo_.empty()) {
            undo_.erase(undo_.begin());
        } else {
            redo_.erase(redo_.begin());
        }
        bytes_ = total();
    }
}

void TimelineHistory::rewrite(const std::function<void(TimelineDoc&)>& change) {
    for (std::vector<TimelineDoc>* docs : {&undo_, &redo_}) {
        for (TimelineDoc& doc : *docs) {
            change(doc);
        }
    }
    trim();
}

bool TimelineHistory::commit(const TimelineDoc& before, const TimelineDoc& after) {
    if (sameDoc(before, after)) {
        return false;
    }
    undo_.push_back(before);
    redo_.clear();
    trim();
    return true;
}

bool TimelineHistory::undo(TimelineDoc& current) {
    if (undo_.empty()) {
        return false;
    }
    redo_.push_back(std::move(current));
    current = std::move(undo_.back());
    undo_.pop_back();
    trim();
    return true;
}

bool TimelineHistory::redo(TimelineDoc& current) {
    if (redo_.empty()) {
        return false;
    }
    undo_.push_back(std::move(current));
    current = std::move(redo_.back());
    redo_.pop_back();
    trim();
    return true;
}

bool timelineHolds(const TimelineRunner& runner, const ShowTimeline& timeline, const std::string& target) {
    if (!runner.config().enabled || !runner.engaged()) {
        return false;
    }
    const int lane = findLane(timeline, target);
    if (lane < 0) {
        return false;
    }
    const Lane& entry = timeline.lanes[static_cast<size_t>(lane)];
    return !entry.muted && !entry.keys.empty();
}

}
