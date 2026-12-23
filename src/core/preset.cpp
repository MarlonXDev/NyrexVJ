#include "core/preset.hpp"

#include "audio/audio_routing.hpp"
#include "core/show_schedule.hpp"
#include "core/preset_json.hpp"

#include "render/clip_library.hpp"
#include "render/effect_library.hpp"
#include "core/effect_json.hpp"
#include "core/log.hpp"
#include "core/look_json.hpp"
#include "core/mixer.hpp"
#include "core/launch_quantizer.hpp"
#include "core/lineup_json.hpp"
#include "core/recovery.hpp"
#include "core/utf.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace nvj {

namespace {

using json = nlohmann::json;
namespace fs = std::filesystem;

constexpr int kPresetFormat = 2;

float readNumber(const json& node, const char* key, float fallback, float low, float high) {
    if (!node.is_object()) {
        return fallback;
    }
    auto it = node.find(key);
    if (it == node.end() || !it->is_number()) {
        return fallback;
    }
    return std::clamp(it->get<float>(), low, high);
}

bool readBool(const json& node, const char* key, bool fallback) {
    if (!node.is_object()) {
        return fallback;
    }
    auto it = node.find(key);
    if (it == node.end() || !it->is_boolean()) {
        return fallback;
    }
    return it->get<bool>();
}

std::string readString(const json& node, const char* key) {
    if (!node.is_object()) {
        return std::string();
    }
    auto it = node.find(key);
    if (it == node.end() || !it->is_string()) {
        return std::string();
    }
    return it->get<std::string>();
}

json gradeToJson(const ColorGrade& grade) {
    return json{{"hue", grade.hue}, {"saturation", grade.saturation}, {"brightness", grade.brightness}, {"contrast", grade.contrast}};
}

ColorGrade gradeFromJson(const json& node) {
    ColorGrade grade;
    grade.hue = readNumber(node, "hue", 0.0f, -0.5f, 0.5f);
    grade.saturation = readNumber(node, "saturation", 1.0f, 0.0f, 2.0f);
    grade.brightness = readNumber(node, "brightness", 0.0f, -0.5f, 0.5f);
    grade.contrast = readNumber(node, "contrast", 1.0f, 0.5f, 2.0f);
    return grade;
}

json modsToJson(const std::array<AudioMod, kModSlots>& mods) {
    json list = json::array();
    for (const AudioMod& mod : mods) {
        json entry{{"band", audioBandName(mod.band)}, {"target", modTargetName(mod.target)}, {"amount", mod.amount}};
        if (mod.delay > 0.0f) {
            entry["delay"] = mod.delay;
        }
        list.push_back(entry);
    }
    return list;
}

void modsFromJson(const json& node, std::array<AudioMod, kModSlots>& mods) {
    mods = std::array<AudioMod, kModSlots>{};
    if (!node.is_array()) {
        return;
    }
    for (size_t i = 0; i < node.size() && i < static_cast<size_t>(kModSlots); ++i) {
        const json& entry = node[i];
        mods[i].band = audioBandFromName(readString(entry, "band"));
        mods[i].target = modTargetFromName(readString(entry, "target"));
        mods[i].amount = readNumber(entry, "amount", 0.5f, 0.0f, 1.0f);
        mods[i].delay = readNumber(entry, "delay", 0.0f, 0.0f, 1.0f);
    }
}

std::array<float, 3> colorFromJson(const json& node, const char* key, const std::array<float, 3>& fallback) {
    std::array<float, 3> color = fallback;
    if (!node.is_object()) {
        return color;
    }
    auto it = node.find(key);
    if (it == node.end() || !it->is_array() || it->size() < 3) {
        return color;
    }
    for (size_t i = 0; i < 3; ++i) {
        if ((*it)[i].is_number()) {
            color[i] = std::clamp((*it)[i].get<float>(), 0.0f, 1.0f);
        }
    }
    return color;
}

bool readTextFile(const fs::path& path, std::string& text) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return false;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    text = buffer.str();
    return true;
}

fs::path presetPath(const std::string& name) {
    return fs::path(presetsDirectory()) / utf::toPath(sanitizePresetName(name) + ".json");
}

json masterToJson(const Master& master) {
    json node;
    node["level"] = master.level;
    if (master.mix != 1.0f) {
        node["mix"] = master.mix;
    }
    if (!transformIsDefault(master.transform)) {
        node["transform"] = transformToJson(master.transform);
    }
    node["grade"] = gradeToJson(master.grade);
    node["mods"] = modsToJson(master.mods);
    node["fx"] = effectsToJson(master.fx);
    json columns = json::array();
    size_t used = 0;
    for (size_t c = 0; c < static_cast<size_t>(kColumnCount); ++c) {
        if (!master.columnNames[c].empty() || master.columnColors[c] != 0 || customColorSet(master.columnColorRgb[c]) || master.columnQuantize[c] != 0 || master.columnPlan[c] != 0 || !master.columnNotes[c].empty()) {
            used = c + 1;
        }
    }
    for (size_t c = 0; c < used; ++c) {
        json column;
        if (!master.columnNames[c].empty()) {
            column["name"] = master.columnNames[c];
        }
        if (master.columnColors[c] != 0) {
            column["color"] = master.columnColors[c];
        }
        if (customColorSet(master.columnColorRgb[c])) {
            column["colorRgb"] = customColorHex(master.columnColorRgb[c]);
        }
        if (master.columnQuantize[c] != 0) {
            column["quantize"] = quantizeGridName(static_cast<QuantizeGrid>(master.columnQuantize[c] - 1));
        }
        if (master.columnPlan[c] != 0) {
            column["plan"] = planTimeText(static_cast<int>(master.columnPlan[c]) - 1);
        }
        if (!master.columnNotes[c].empty()) {
            column["note"] = master.columnNotes[c];
        }
        columns.push_back(column);
    }
    if (!columns.empty()) {
        node["columns"] = columns;
    }
    return node;
}

json playbackToJson(const ClipPlayback& playback) {
    json node;
    node["in"] = playback.in;
    node["out"] = playback.out;
    node["loop"] = loopModeName(playback.loop);
    node["speed"] = playback.speed;
    node["beats"] = playback.syncBeats;
    if (playback.loop == LoopMode::Random || playback.randomBeats != 1.0f || playback.randomDistance != 1.0f) {
        node["randomBeats"] = playback.randomBeats;
        node["randomDistance"] = playback.randomDistance;
    }
    if (std::any_of(playback.values.begin(), playback.values.end(), [](float value) { return value != kClipValueUnset; })) {
        json values = json::array();
        size_t count = 16;
        for (size_t i = 0; i < playback.values.size(); ++i) {
            if (playback.values[i] != kClipValueUnset) {
                count = std::max(count, i + 1);
            }
        }
        for (size_t i = 0; i < count && i < playback.values.size(); ++i) {
            const float value = playback.values[i];
            values.push_back(value == kClipValueUnset ? json(nullptr) : json(value));
        }
        node["values"] = values;
    }
    if (std::any_of(playback.cues.begin(), playback.cues.end(), [](double cue) { return cue >= 0.0; })) {
        json cues = json::array();
        for (const double cue : playback.cues) {
            cues.push_back(cue >= 0.0 ? json(cue) : json(nullptr));
        }
        node["cues"] = cues;
    }
    if (playback.pauseCues != 0) {
        node["pauseCues"] = playback.pauseCues;
    }
    if (playback.loopFade > 0.0f) {
        node["loopFade"] = playback.loopFade;
    }
    if (playback.timecode > 0) {
        node["timecode"] = playback.timecode;
        node["timecodeOffset"] = playback.timecodeOffset;
        node["timecodeDelay"] = playback.timecodeDelay;
    }
    return node;
}

ClipPlayback playbackFromJson(const json& node) {
    ClipPlayback playback;
    if (!node.is_object()) {
        return playback;
    }
    playback.in = readNumber(node, "in", 0.0f, 0.0f, 1.0e7f);
    playback.out = readNumber(node, "out", 0.0f, 0.0f, 1.0e7f);
    playback.loop = loopModeFromName(readString(node, "loop"));
    playback.speed = readNumber(node, "speed", 1.0f, kMinPlaySpeed, kMaxPlaySpeed);
    playback.syncBeats = readNumber(node, "beats", 0.0f, 0.0f, 128.0f);
    playback.randomBeats = readNumber(node, "randomBeats", 1.0f, kMinRandomBeats, kMaxRandomBeats);
    playback.randomDistance = readNumber(node, "randomDistance", 1.0f, 0.0f, 1.0f);
    if (node.contains("values") && node["values"].is_array()) {
        const json& values = node["values"];
        for (size_t i = 0; i < values.size() && i < playback.values.size(); ++i) {
            if (values[i].is_number()) {
                const double value = values[i].get<double>();
                playback.values[i] = std::isfinite(value) && std::fabs(value) <= 1.0e6 ? static_cast<float>(value) : kClipValueUnset;
            }
        }
    }
    playback.timecode = static_cast<int>(readNumber(node, "timecode", 0.0f, 0.0f, static_cast<float>(kClipTimecodeInputs)));
    if (node.contains("timecodeOffset") && node["timecodeOffset"].is_number()) {
        playback.timecodeOffset = node["timecodeOffset"].get<double>();
    }
    playback.timecodeDelay = static_cast<int>(readNumber(node, "timecodeDelay", 0.0f, static_cast<float>(-kMaxTimecodeDelayFrames), static_cast<float>(kMaxTimecodeDelayFrames)));
    if (node.contains("cues") && node["cues"].is_array()) {
        const json& cues = node["cues"];
        for (size_t i = 0; i < cues.size() && i < playback.cues.size(); ++i) {
            if (cues[i].is_number()) {
                playback.cues[i] = cues[i].get<double>();
            }
        }
    }
    playback.pauseCues = static_cast<std::uint8_t>(readNumber(node, "pauseCues", 0.0f, 0.0f, 255.0f));
    playback.loopFade = readNumber(node, "loopFade", 0.0f, 0.0f, kMaxLoopFade);
    return clampedPlayback(playback);
}

json followToJson(const FollowAction& follow) {
    json node;
    node["kind"] = followKindName(follow.kind);
    node["time"] = followTimeName(follow.time);
    node["amount"] = follow.amount;
    node["repeats"] = follow.repeats;
    node["target"] = follow.target;
    return node;
}

FollowAction followFromJson(const json& node) {
    FollowAction follow;
    if (!node.is_object()) {
        return follow;
    }
    follow.kind = followKindFromName(readString(node, "kind"));
    follow.time = followTimeFromName(readString(node, "time"));
    follow.amount = static_cast<int>(readNumber(node, "amount", 8.0f, 1.0f, static_cast<float>(kMaxFollowAmount)));
    follow.repeats = static_cast<int>(readNumber(node, "repeats", 1.0f, 1.0f, static_cast<float>(kMaxFollowRepeats)));
    follow.target = static_cast<int>(readNumber(node, "target", 0.0f, 0.0f, static_cast<float>(kColumnCount - 1)));
    return clampedFollow(follow, kColumnCount);
}

json transportToJson(const ClipTransport& transport) {
    json node;
    node["mode"] = triggerModeName(transport.mode);
    node["start"] = startModeName(transport.start);
    node["quantize"] = transport.quantize < 0 ? json("deck") : json(quantizeGridName(static_cast<QuantizeGrid>(transport.quantize)));
    node["ignoreColumn"] = transport.ignoreColumn;
    node["follow"] = followToJson(transport.follow);
    if (transport.blend != kClipInherit) {
        node["blend"] = blendName(transport.blend);
    }
    if (transport.transition != kClipInherit) {
        node["transition"] = transitionName(transport.transition);
    }
    if (transport.transitionSeconds != kClipSecondsInherit) {
        node["transitionSeconds"] = transport.transitionSeconds;
    }
    if (transport.muteAudio) {
        node["muteAudio"] = true;
    }
    if (transport.hideVideo) {
        node["hideVideo"] = true;
    }
    if (transport.skipLayerFx) {
        node["skipLayerFx"] = true;
    }
    if (transport.redOff) {
        node["redOff"] = true;
    }
    if (transport.greenOff) {
        node["greenOff"] = true;
    }
    if (transport.blueOff) {
        node["blueOff"] = true;
    }
    if (transport.straightAlpha) {
        node["straightAlpha"] = true;
    }
    if (transport.alphaOff) {
        node["alphaOff"] = true;
    }
    if (transport.target != ClipTarget::Own) {
        node["target"] = clipTargetName(transport.target);
    }
    if (transport.persistent) {
        node["persistent"] = true;
    }
    if (transport.routeFollow) {
        node["routeFollow"] = true;
    }
    return node;
}

ClipTransport transportFromJson(const json& node) {
    ClipTransport transport;
    if (!node.is_object()) {
        return transport;
    }
    transport.mode = triggerModeFromName(readString(node, "mode"));
    transport.start = startModeFromName(readString(node, "start"));
    const std::string grid = readString(node, "quantize");
    transport.quantize = grid.empty() || grid == "deck" ? kTransportGridInherit : static_cast<int>(quantizeGridFromName(grid.c_str()));
    transport.ignoreColumn = readBool(node, "ignoreColumn", false);
    auto follow = node.find("follow");
    if (follow != node.end()) {
        transport.follow = followFromJson(*follow);
    }
    const std::string blend = readString(node, "blend");
    transport.blend = blend.empty() ? kClipInherit : blendFromName(blend);
    const std::string transition = readString(node, "transition");
    transport.transition = transition.empty() ? kClipInherit : transitionFromName(transition);
    transport.transitionSeconds = node.contains("transitionSeconds") ? readNumber(node, "transitionSeconds", 0.0f, 0.0f, kMaxLayerTransitionSeconds) : kClipSecondsInherit;
    transport.muteAudio = readBool(node, "muteAudio", false);
    transport.hideVideo = readBool(node, "hideVideo", false);
    transport.skipLayerFx = readBool(node, "skipLayerFx", false);
    transport.redOff = readBool(node, "redOff", false);
    transport.greenOff = readBool(node, "greenOff", false);
    transport.blueOff = readBool(node, "blueOff", false);
    transport.alphaOff = readBool(node, "alphaOff", false);
    transport.straightAlpha = readBool(node, "straightAlpha", false);
    transport.target = clipTargetFromName(readString(node, "target"));
    transport.persistent = readBool(node, "persistent", false);
    transport.routeFollow = readBool(node, "routeFollow", false);
    return clampedTransport(transport, kColumnCount);
}

json pilotToJson(const ColumnPilot& pilot) {
    json node;
    node["on"] = pilot.on;
    node["order"] = pilotOrderName(pilot.order);
    node["timing"] = pilotTimingName(pilot.timing);
    node["seconds"] = pilot.seconds;
    node["beats"] = pilot.beats;
    node["loop"] = pilot.loop;
    if (pilot.timing == PilotTiming::ClipLayer) {
        node["masterLayer"] = pilot.masterLayer;
    }
    if (pilotHasColumnRules(pilot)) {
        json rules = json::array();
        for (int c = 0; c < kPilotColumns; ++c) {
            const auto at = static_cast<size_t>(c);
            if (pilot.actions[at] == 0 && pilot.beatsAt[at] <= 0.0f) {
                continue;
            }
            json rule{{"column", c}, {"action", pilotActionName(static_cast<PilotAction>(pilot.actions[at]))}};
            if (static_cast<PilotAction>(pilot.actions[at]) == PilotAction::Goto) {
                rule["target"] = pilot.targets[at];
            }
            if (pilot.beatsAt[at] > 0.0f) {
                rule["length"] = pilot.beatsAt[at];
            }
            rules.push_back(std::move(rule));
        }
        node["columns"] = std::move(rules);
    }
    return node;
}

ColumnPilot pilotFromJson(const json& node) {
    ColumnPilot pilot;
    if (!node.is_object()) {
        return pilot;
    }
    pilot.on = readBool(node, "on", false);
    pilot.order = pilotOrderFromName(readString(node, "order"));
    pilot.timing = pilotTimingFromName(readString(node, "timing"));
    pilot.seconds = readNumber(node, "seconds", 8.0f, kMinPilotSeconds, kMaxPilotSeconds);
    pilot.beats = readNumber(node, "beats", 16.0f, kMinPilotBeats, kMaxPilotBeats);
    pilot.loop = readBool(node, "loop", true);
    pilot.masterLayer = static_cast<int>(readNumber(node, "masterLayer", 0.0f, 0.0f, static_cast<float>(kLayerCount - 1)));
    const auto rules = node.find("columns");
    if (rules != node.end() && rules->is_array()) {
        for (const json& rule : *rules) {
            if (!rule.is_object()) {
                continue;
            }
            const int c = static_cast<int>(readNumber(rule, "column", -1.0f, -1.0f, static_cast<float>(kPilotColumns - 1)));
            if (c < 0) {
                continue;
            }
            pilot.actions[static_cast<size_t>(c)] = static_cast<std::uint8_t>(pilotActionFromName(readString(rule, "action")));
            pilot.targets[static_cast<size_t>(c)] = static_cast<std::uint8_t>(readNumber(rule, "target", 0.0f, 0.0f, static_cast<float>(kPilotColumns - 1)));
            pilot.beatsAt[static_cast<size_t>(c)] = readNumber(rule, "length", 0.0f, 0.0f, kMaxPilotBeats);
        }
    }
    return clampedPilot(pilot);
}

json groupsToJson(const std::array<LayerGroup, kGroupCount>& source) {
    json groups = json::array();
    for (const LayerGroup& group : source) {
        json entry;
        entry["bus"] = mixBusName(group.bus);
        entry["opacity"] = group.opacity;
        entry["blend"] = blendName(group.blend);
        entry["bypass"] = group.bypass;
        if (!transformIsDefault(group.transform)) {
            entry["transform"] = transformToJson(group.transform);
        }
        entry["fx"] = effectsToJson(group.fx);
        if (!(group.pilot == ColumnPilot{})) {
            entry["pilot"] = pilotToJson(group.pilot);
        }
        if (group.solo) {
            entry["solo"] = true;
        }
        if (group.ignoreColumn) {
            entry["ignoreColumn"] = true;
        }
        if (group.speed != 1.0f) {
            entry["speed"] = group.speed;
        }
        groups.push_back(entry);
    }
    while (groups.size() > 2 && source[groups.size() - 1] == LayerGroup{}) {
        groups.erase(groups.size() - 1);
    }
    return groups;
}

void groupsFromJson(const json& node, std::array<LayerGroup, kGroupCount>& result, std::vector<std::string>* warnings) {
    result = std::array<LayerGroup, kGroupCount>{};
    if (!node.is_array()) {
        return;
    }
    for (size_t g = 0; g < node.size() && g < static_cast<size_t>(kGroupCount); ++g) {
        const json& entry = node[g];
        if (!entry.is_object()) {
            continue;
        }
        LayerGroup& group = result[g];
        group.bus = mixBusFromName(readString(entry, "bus").c_str(), MixBus::Neutral);
        group.opacity = readNumber(entry, "opacity", 1.0f, 0.0f, 1.0f);
        group.blend = blendFromName(readString(entry, "blend"));
        group.bypass = readBool(entry, "bypass", false);
        if (entry.contains("transform")) {
            group.transform = transformFromJson(entry["transform"]);
        }
        if (entry.contains("fx")) {
            effectsFromJson(entry["fx"], group.fx, warnings);
        }
        if (entry.contains("pilot")) {
            group.pilot = pilotFromJson(entry["pilot"]);
        }
        group.solo = readBool(entry, "solo", false);
        group.ignoreColumn = readBool(entry, "ignoreColumn", false);
        group.speed = readNumber(entry, "speed", 1.0f, 0.1f, 4.0f);
        group = clampedGroup(group);
    }
}

bool groupsAreDefault(const std::array<LayerGroup, kGroupCount>& groups) {
    return groups == std::array<LayerGroup, kGroupCount>{};
}

json crossfaderToJson(const Crossfader& fader) {
    json node;
    node["position"] = fader.position;
    node["curve"] = crossfaderCurveName(fader.curve);
    node["neutralBelow"] = fader.neutralBelow;
    if (fader.behavior != CrossfaderBehavior::Jump) {
        node["behavior"] = crossfaderBehaviorName(fader.behavior);
    }
    if (fader.fadeSeconds != 1.0f) {
        node["fadeSeconds"] = fader.fadeSeconds;
    }
    if (fader.blend >= 0) {
        node["blend"] = blendName(fader.blend);
    }
    return node;
}

Crossfader crossfaderFromJson(const json& node) {
    Crossfader fader;
    if (!node.is_object()) {
        return fader;
    }
    fader.position = readNumber(node, "position", 0.5f, 0.0f, 1.0f);
    fader.curve = crossfaderCurveFromName(readString(node, "curve").c_str(), CrossfaderCurve::Linear);
    fader.neutralBelow = readBool(node, "neutralBelow", false);
    fader.behavior = crossfaderBehaviorFromName(readString(node, "behavior"));
    fader.fadeSeconds = readNumber(node, "fadeSeconds", 1.0f, 0.05f, 30.0f);
    const std::string blend = readString(node, "blend");
    fader.blend = blend.empty() ? -1 : blendFromName(blend);
    return clampedCrossfader(fader);
}

json audioStripToJson(const AudioStrip& strip) {
    json node = json::object();
    if (strip.gainDb != 0.0f) {
        node["gainDb"] = strip.gainDb;
    }
    if (strip.mute) {
        node["mute"] = true;
    }
    if (strip.solo) {
        node["solo"] = true;
    }
    if (strip.eqLowDb != 0.0f) {
        node["eqLowDb"] = strip.eqLowDb;
    }
    if (strip.eqMidDb != 0.0f) {
        node["eqMidDb"] = strip.eqMidDb;
    }
    if (strip.eqHighDb != 0.0f) {
        node["eqHighDb"] = strip.eqHighDb;
    }
    if (strip.filter != StripFilter::Off) {
        node["filter"] = stripFilterName(strip.filter);
        node["filterHz"] = strip.filterHz;
    }
    if (strip.pan != 0.0f) {
        node["pan"] = strip.pan;
    }
    return node;
}

AudioStrip audioStripFromJson(const json& node) {
    AudioStrip strip;
    if (!node.is_object()) {
        return strip;
    }
    strip.gainDb = readNumber(node, "gainDb", 0.0f, kMinStripDb, kMaxStripDb);
    strip.mute = readBool(node, "mute", false);
    strip.solo = readBool(node, "solo", false);
    strip.eqLowDb = readNumber(node, "eqLowDb", 0.0f, -kMaxEqDb, kMaxEqDb);
    strip.eqMidDb = readNumber(node, "eqMidDb", 0.0f, -kMaxEqDb, kMaxEqDb);
    strip.eqHighDb = readNumber(node, "eqHighDb", 0.0f, -kMaxEqDb, kMaxEqDb);
    strip.filter = stripFilterFromName(readString(node, "filter"));
    strip.filterHz = readNumber(node, "filterHz", 1000.0f, kMinFilterHz, kMaxFilterHz);
    strip.pan = readNumber(node, "pan", 0.0f, -1.0f, 1.0f);
    return sanitisedStrip(strip);
}

json audioFxChainToJson(const AudioFxChainSettings& chain) {
    json node = json::object();
    for (int i = 0; i < kAudioFxParamCount; ++i) {
        const AudioFxParam param = static_cast<AudioFxParam>(i);
        const AudioFxParamInfo& info = audioFxParamInfo(param);
        const float value = audioFxParamValue(chain, param);
        if (value == info.fallback) {
            continue;
        }
        json& target = info.group[0] == '\0' ? node : node[info.group];
        if (info.toggle) {
            target[info.key] = value >= 0.5f;
        } else {
            target[info.key] = value;
        }
    }
    if (chain.order != 0) {
        node["order"] = audioFxOrderName(chain.order);
    }
    return node;
}

AudioFxChainSettings audioFxChainFromJson(const json& node) {
    AudioFxChainSettings chain;
    if (!node.is_object()) {
        return chain;
    }
    for (int i = 0; i < kAudioFxParamCount; ++i) {
        const AudioFxParam param = static_cast<AudioFxParam>(i);
        const AudioFxParamInfo& info = audioFxParamInfo(param);
        const json& source = info.group[0] == '\0' ? node : (node.contains(info.group) ? node[info.group] : json());
        if (info.toggle) {
            setAudioFxParam(chain, param, readBool(source, info.key, info.fallback >= 0.5f) ? 1.0f : 0.0f);
        } else {
            setAudioFxParam(chain, param, readNumber(source, info.key, info.fallback, info.low, info.high));
        }
    }
    const int order = audioFxOrderFromName(readString(node, "order"));
    chain.order = static_cast<std::uint8_t>(order > 0 ? order : 0);
    return chain;
}

template <typename Item, size_t N>
size_t usedLength(const std::array<Item, N>& items, size_t minimum) {
    size_t used = std::min(minimum, N);
    for (size_t i = used; i < N; ++i) {
        if (!(items[i] == Item{})) {
            used = i + 1;
        }
    }
    return used;
}

json audioFxToJson(const AudioFxSettings& fx) {
    json node = json::object();
    node["version"] = kAudioFxVersion;
    if (!fx.master.isDefault()) {
        node["master"] = audioFxChainToJson(fx.master);
    }
    bool anyGroup = false;
    for (const AudioFxChainSettings& chain : fx.groups) {
        anyGroup = anyGroup || !chain.isDefault();
    }
    if (anyGroup) {
        json groups = json::array();
        for (size_t i = 0; i < usedLength(fx.groups, 2); ++i) {
            groups.push_back(audioFxChainToJson(fx.groups[i]));
        }
        node["groups"] = groups;
    }
    bool anyLayer = false;
    for (const AudioFxChainSettings& chain : fx.layers) {
        anyLayer = anyLayer || !chain.isDefault();
    }
    if (anyLayer) {
        json layers = json::array();
        for (size_t i = 0; i < usedLength(fx.layers, 4); ++i) {
            layers.push_back(audioFxChainToJson(fx.layers[i]));
        }
        node["layers"] = layers;
    }
    return node;
}

AudioFxSettings audioFxFromJson(const json& node, std::vector<std::string>* warnings) {
    AudioFxSettings fx;
    if (!node.is_object()) {
        if (warnings) {
            warnings->push_back("Audio effects were not loaded: the audio.fx entry is damaged");
        }
        return fx;
    }
    const auto version = node.find("version");
    if (version == node.end() || !version->is_number_integer()) {
        if (warnings) {
            warnings->push_back("Audio effects were not loaded: the audio.fx entry has no version");
        }
        return fx;
    }
    if (version->get<long long>() != kAudioFxVersion) {
        if (warnings) {
            warnings->push_back("Audio effects were not loaded: version " + std::to_string(version->get<long long>()) + " is not known to this program (it reads version " + std::to_string(kAudioFxVersion) + ")");
        }
        return fx;
    }
    bool damaged = false;
    if (node.contains("master")) {
        damaged = damaged || !node["master"].is_object();
        fx.master = audioFxChainFromJson(node["master"]);
    }
    const auto groups = node.find("groups");
    if (groups != node.end()) {
        damaged = damaged || !groups->is_array();
        if (groups->is_array()) {
            for (size_t i = 0; i < fx.groups.size() && i < groups->size(); ++i) {
                damaged = damaged || !(*groups)[i].is_object();
                fx.groups[i] = audioFxChainFromJson((*groups)[i]);
            }
        }
    }
    const auto layerFx = node.find("layers");
    if (layerFx != node.end()) {
        damaged = damaged || !layerFx->is_array();
        if (layerFx->is_array()) {
            for (size_t i = 0; i < fx.layers.size() && i < layerFx->size(); ++i) {
                damaged = damaged || !(*layerFx)[i].is_object();
                fx.layers[i] = audioFxChainFromJson((*layerFx)[i]);
            }
        }
    }
    if (damaged && warnings) {
        warnings->push_back("Audio effects: damaged entries in audio.fx were replaced by the defaults");
    }
    return sanitisedFx(fx);
}

json audioMixToJson(const ClipAudioMix& mix) {
    json node = json::object();
    json layers = json::array();
    for (size_t i = 0; i < usedLength(mix.layers, 4); ++i) {
        layers.push_back(audioStripToJson(mix.layers[i]));
    }
    node["layers"] = layers;
    json groups = json::array();
    for (size_t i = 0; i < usedLength(mix.groups, 2); ++i) {
        groups.push_back(audioStripToJson(mix.groups[i]));
    }
    node["groups"] = groups;
    node["master"] = audioStripToJson(mix.master);
    if (!mix.limiter) {
        node["limiter"] = false;
    }
    if (mix.ceilingDb != kDefaultCeilingDb) {
        node["ceilingDb"] = mix.ceilingDb;
    }
    if (!mix.fx.isDefault()) {
        node["fx"] = audioFxToJson(mix.fx);
    }
    return node;
}

ClipAudioMix audioMixFromJson(const json& node, std::vector<std::string>* warnings) {
    ClipAudioMix mix;
    if (!node.is_object()) {
        return mix;
    }
    const auto layers = node.find("layers");
    if (layers != node.end() && layers->is_array()) {
        for (size_t i = 0; i < mix.layers.size() && i < layers->size(); ++i) {
            mix.layers[i] = audioStripFromJson((*layers)[i]);
        }
    }
    const auto groups = node.find("groups");
    if (groups != node.end() && groups->is_array()) {
        for (size_t i = 0; i < mix.groups.size() && i < groups->size(); ++i) {
            mix.groups[i] = audioStripFromJson((*groups)[i]);
        }
    }
    if (node.contains("master")) {
        mix.master = audioStripFromJson(node["master"]);
    }
    mix.limiter = readBool(node, "limiter", true);
    mix.ceilingDb = readNumber(node, "ceilingDb", kDefaultCeilingDb, kMinCeilingDb, kMaxCeilingDb);
    if (node.contains("fx")) {
        mix.fx = audioFxFromJson(node["fx"], warnings);
    }
    return sanitisedMix(mix);
}

json layersToJsonFull(const std::array<Layer, kLayerCount>& source);

json trimmedLayers(json list, int layers, int columns) {
    if (!list.is_array()) {
        return list;
    }
    static const json blank = [] {
        const auto empty = std::make_unique<std::array<Layer, kLayerCount>>();
        const json all = layersToJsonFull(*empty);
        return all.empty() ? json::object() : all[0];
    }();
    size_t keepLayers = static_cast<size_t>(std::clamp(layers, 1, kLayerCount));
    for (size_t i = keepLayers; i < list.size(); ++i) {
        if (list[i] != blank) {
            keepLayers = i + 1;
        }
    }
    const char* const keys[] = {"cells", "labels", "playback", "transport", "cellColors", "clipTransforms", "notes"};
    size_t keepColumns = static_cast<size_t>(std::clamp(columns, 1, kColumnCount));
    for (size_t l = 0; l < list.size() && l < keepLayers; ++l) {
        const json& entry = list[l];
        if (!entry.is_object()) {
            continue;
        }
        for (const char* key : keys) {
            const auto it = entry.find(key);
            const auto plain = blank.find(key);
            if (it == entry.end() || !it->is_array()) {
                continue;
            }
            for (size_t c = keepColumns; c < it->size(); ++c) {
                const bool same = plain != blank.end() && plain->is_array() && c < plain->size() && (*it)[c] == (*plain)[c];
                if (!same && !(*it)[c].is_null()) {
                    keepColumns = c + 1;
                }
            }
        }
    }
    if (list.size() > keepLayers) {
        list.erase(list.begin() + static_cast<std::ptrdiff_t>(keepLayers), list.end());
    }
    for (json& entry : list) {
        if (!entry.is_object()) {
            continue;
        }
        for (const char* key : keys) {
            auto it = entry.find(key);
            if (it != entry.end() && it->is_array() && it->size() > keepColumns) {
                it->erase(it->begin() + static_cast<std::ptrdiff_t>(keepColumns), it->end());
            }
        }
        auto active = entry.find("active");
        if (active != entry.end() && active->is_number_integer() && active->get<int>() >= static_cast<int>(keepColumns)) {
            *active = -1;
        }
    }
    return list;
}

json layersToJson(const std::array<Layer, kLayerCount>& source, int layers = kLayerCount, int columns = kColumnCount) {
    return trimmedLayers(layersToJsonFull(source), layers, columns);
}

json layersToJsonFull(const std::array<Layer, kLayerCount>& source) {
    const std::vector<ClipDef>& clips = clipLibrary();
    json layers = json::array();
    for (const Layer& layer : source) {
        json entry;
        json cells = json::array();
        for (size_t c = 0; c < layer.cells.size(); ++c) {
            const int cell = layer.cells[c];
            if (cell >= 0 && cell < static_cast<int>(clips.size()) && layer.guestOf[c] == 0) {
                cells.push_back(clips[static_cast<size_t>(cell)].name);
            } else {
                cells.push_back(nullptr);
            }
        }
        entry["cells"] = cells;
        {
            json labels = json::array();
            bool anyLabel = false;
            for (size_t c = 0; c < static_cast<size_t>(kColumnCount); ++c) {
                const int cell = layer.cells[c];
                if (cell >= 0 && cell < static_cast<int>(clips.size()) && !layer.labelFor(c, clips[static_cast<size_t>(cell)].name).empty()) {
                    labels.push_back(layer.labels[c].text);
                    anyLabel = true;
                } else {
                    labels.push_back(nullptr);
                }
            }
            if (anyLabel) {
                entry["labels"] = labels;
            }
        }
        if (std::any_of(layer.notes.begin(), layer.notes.end(), [](const std::string& note) { return !note.empty(); })) {
            json notes = json::array();
            for (const std::string& note : layer.notes) {
                notes.push_back(note.empty() ? json(nullptr) : json(note));
            }
            entry["notes"] = notes;
        }
        bool anyPlayback = false;
        json playback = json::array();
        for (const ClipPlayback& item : layer.playback) {
            anyPlayback = anyPlayback || !item.isDefault();
            playback.push_back(item.isDefault() ? json(nullptr) : playbackToJson(item));
        }
        if (anyPlayback) {
            entry["playback"] = playback;
        }
        bool anyTransport = false;
        json transport = json::array();
        for (const ClipTransport& item : layer.transport) {
            anyTransport = anyTransport || !item.isDefault();
            transport.push_back(item.isDefault() ? json(nullptr) : transportToJson(item));
        }
        if (anyTransport) {
            entry["transport"] = transport;
        }
        if (layer.autopilot.kind != FollowKind::Hold) {
            entry["autopilot"] = followToJson(layer.autopilot);
        }
        entry["active"] = layer.activeColumn;
        entry["opacity"] = layer.opacity;
        entry["blend"] = blendName(layer.blend);
        if (!layer.mixer.empty()) {
            entry["mixer"] = layer.mixer;
        }
        if (layer.cue) {
            entry["cue"] = true;
        }
        if (layer.audioOutput > 0 && layer.audioOutput < kAudioRoutes) {
            entry["audioOutput"] = soundOutputName(layer.audioOutput);
        }
        entry["bypass"] = layer.bypass;
        entry["solo"] = layer.solo;
        if (layer.resolution != 0) {
            entry["resolution"] = layer.resolution;
            if (layer.resolution == 5) {
                entry["size"] = {layer.customWidth, layer.customHeight};
                if (layer.sizeFit != 0) {
                    entry["sizeFit"] = layer.sizeFit == 1 ? "fit" : "fill";
                }
            }
        }
        if (layer.faderStop) {
            entry["faderStop"] = true;
        }
        if (layer.ignoreColumn) {
            entry["ignoreColumn"] = true;
        }
        if (layer.faderStart) {
            entry["faderStart"] = true;
        }
        if (layer.locked) {
            entry["locked"] = true;
        }
        if (layer.lockedCells != 0) {
            entry["lockedCells"] = layer.lockedCells;
        }
        if (layer.keepOnDeckSwitch) {
            entry["keepOnDeckSwitch"] = true;
        }
        if (!layer.name.empty()) {
            entry["name"] = layer.name;
        }
        if (layer.color != 0) {
            entry["color"] = layer.color;
        }
        if (customColorSet(layer.colorRgb)) {
            entry["colorRgb"] = customColorHex(layer.colorRgb);
        }
        if (layer.folded) {
            entry["folded"] = true;
        }
        if (layer.triggerFirst) {
            entry["triggerFirst"] = true;
        }
        if (layer.maskMode == MaskAllBelow) {
            entry["mask"] = "all";
        } else if (layer.maskMode == MaskOneBelow) {
            entry["mask"] = "below";
        }
        if (layer.cellColors != std::array<std::uint8_t, kColumnCount>{}) {
            json colors = json::array();
            for (std::uint8_t color : layer.cellColors) {
                colors.push_back(static_cast<int>(color));
            }
            entry["cellColors"] = colors;
        }
        if (layer.mix != 1.0f) {
            entry["mix"] = layer.mix;
        }
        if (layer.transitionSeconds > 0.0f) {
            entry["transition"] = transitionName(layer.transitionType);
            entry["transitionSeconds"] = layer.transitionSeconds;
            if (layer.transitionRandom) {
                entry["transitionRandom"] = true;
            }
            if (layer.pilotEarly) {
                entry["pilotEarly"] = true;
            }
        }
        if (layer.bus != MixBus::Neutral) {
            entry["bus"] = mixBusName(layer.bus);
        }
        if (layer.group != 0) {
            entry["group"] = layer.group;
        }
        entry["colorA"] = json::array({layer.colorA[0], layer.colorA[1], layer.colorA[2]});
        entry["colorB"] = json::array({layer.colorB[0], layer.colorB[1], layer.colorB[2]});
        entry["rainbow"] = layer.rainbow;
        if (layer.paletteBeats > 0.0f) {
            entry["paletteBeats"] = layer.paletteBeats;
            entry["paletteBlend"] = layer.paletteBlend;
        }
        entry["speed"] = layer.speed;
        entry["scale"] = layer.scale;
        if (!transformIsDefault(layer.transform)) {
            entry["transform"] = transformToJson(layer.transform);
        }
        {
            json clipTransforms = json::object();
            for (size_t c = 0; c < static_cast<size_t>(kColumnCount); ++c) {
                if (!transformIsDefault(layer.clipTransform[c])) {
                    clipTransforms[std::to_string(c)] = transformToJson(layer.clipTransform[c]);
                }
            }
            if (!clipTransforms.empty()) {
                entry["clipTransforms"] = clipTransforms;
            }
            json clipEffects = json::object();
            json clipOpacity = json::object();
            for (size_t c = 0; c < static_cast<size_t>(kColumnCount); ++c) {
                if (!layer.clipFx[c].empty()) {
                    clipEffects[std::to_string(c)] = effectsToJson(layer.clipFx[c]);
                }
                if (layer.clipOpacity[c] != 1.0f) {
                    clipOpacity[std::to_string(c)] = layer.clipOpacity[c];
                }
            }
            if (!clipEffects.empty()) {
                entry["clipEffects"] = clipEffects;
            }
            if (!clipOpacity.empty()) {
                entry["clipOpacity"] = clipOpacity;
            }
            json cellAudio = json::object();
            for (size_t c = 0; c < static_cast<size_t>(kColumnCount); ++c) {
                const int sound = layer.cellAudio[c];
                if (sound >= 0 && sound < static_cast<int>(clipLibrary().size()) && layer.cells[c] >= 0) {
                    cellAudio[std::to_string(c)] = clipLibrary()[static_cast<size_t>(sound)].name;
                }
            }
            if (!cellAudio.empty()) {
                entry["cellAudio"] = cellAudio;
            }
        }
        if (layer.cameraOrbit != 0.0f) {
            entry["cameraOrbit"] = layer.cameraOrbit;
        }
        if (layer.cameraTilt != 0.0f) {
            entry["cameraTilt"] = layer.cameraTilt;
        }
        if (layer.glassRefraction != 1.0f) {
            entry["glassRefraction"] = layer.glassRefraction;
        }
        if (layer.glassDispersion != 1.0f) {
            entry["glassDispersion"] = layer.glassDispersion;
        }
        for (const SceneLayerControl& control : sceneLayerControls()) {
            if (layer.sceneLook.*control.value != control.neutral) {
                entry[control.key] = layer.sceneLook.*control.value;
            }
        }
        if (layer.cameraFov != 0.0f) {
            entry["cameraFov"] = layer.cameraFov;
        }
        if (layer.world != 0) {
            entry["world"] = layer.world;
        }
        if (layer.worldX != 0.0f) {
            entry["worldX"] = layer.worldX;
        }
        if (layer.worldY != 0.0f) {
            entry["worldY"] = layer.worldY;
        }
        if (layer.worldZ != 0.0f) {
            entry["worldZ"] = layer.worldZ;
        }
        if (layer.worldYaw != 0.0f) {
            entry["worldYaw"] = layer.worldYaw;
        }
        if (layer.worldScale != 1.0f) {
            entry["worldScale"] = layer.worldScale;
        }
        entry["grade"] = gradeToJson(layer.grade);
        entry["mods"] = modsToJson(layer.mods);
        entry["fx"] = effectsToJson(layer.fx);
        layers.push_back(entry);
    }
    return layers;
}

void masterFromJson(const json& node, Master& master, std::vector<std::string>* warnings) {
    master = Master{};
    if (!node.is_object()) {
        return;
    }
    master.level = readNumber(node, "level", 1.0f, 0.0f, 1.0f);
    master.mix = readNumber(node, "mix", 1.0f, 0.0f, 1.0f);
    if (node.contains("transform")) {
        master.transform = transformFromJson(node["transform"]);
    }
    if (node.contains("grade")) {
        master.grade = gradeFromJson(node["grade"]);
    }
    if (node.contains("mods")) {
        modsFromJson(node["mods"], master.mods);
    }
    if (node.contains("fx")) {
        effectsFromJson(node["fx"], master.fx, warnings);
    }
    const auto columns = node.find("columns");
    if (columns != node.end() && columns->is_array()) {
        for (size_t c = 0; c < columns->size() && c < static_cast<size_t>(kColumnCount); ++c) {
            const json& column = (*columns)[c];
            if (!column.is_object()) {
                continue;
            }
            std::string name = readString(column, "name");
            utf::clamp(name, 40);
            master.columnNames[c] = name;
            master.columnColors[c] = static_cast<std::uint8_t>(readNumber(column, "color", 0.0f, 0.0f, static_cast<float>(kCellColorCount - 1)));
            master.columnColorRgb[c] = customColorFromHex(readString(column, "colorRgb"));
            const std::string grid = readString(column, "quantize");
            master.columnQuantize[c] = grid.empty() ? 0 : static_cast<std::uint8_t>(static_cast<int>(quantizeGridFromName(grid.c_str())) + 1);
            const int plan = parsePlanTime(readString(column, "plan"));
            master.columnPlan[c] = plan >= 0 ? static_cast<std::uint16_t>(plan + 1) : 0;
            std::string note = readString(column, "note");
            clampCellNote(note);
            master.columnNotes[c] = note;
        }
    }
}

void layersFromJson(const json& layers, std::array<Layer, kLayerCount>& result, std::vector<std::string>* warnings) {
    for (Layer& layer : result) {
        layer = Layer{};
    }
    if (!layers.is_array()) {
        return;
    }
    for (size_t l = 0; l < layers.size() && l < static_cast<size_t>(kLayerCount); ++l) {
        const json& entry = layers[l];
        Layer& layer = result[l];
        if (!entry.is_object()) {
            continue;
        }
        auto cells = entry.find("cells");
        if (cells != entry.end() && cells->is_array()) {
            for (size_t c = 0; c < cells->size() && c < static_cast<size_t>(kColumnCount); ++c) {
                const json& cell = (*cells)[c];
                if (!cell.is_string()) {
                    continue;
                }
                int index = clipIndexOrMissing(cell.get<std::string>());
                if ((index < 0 || clipLibrary()[static_cast<size_t>(index)].missing) && warnings) {
                    warnings->push_back("Unknown clip '" + cell.get<std::string>() + "'");
                }
                layer.cells[c] = index;
            }
        }
        auto labels = entry.find("labels");
        if (labels != entry.end() && labels->is_array()) {
            for (size_t c = 0; c < labels->size() && c < static_cast<size_t>(kColumnCount); ++c) {
                const json& label = (*labels)[c];
                const int index = layer.cells[c];
                if (!label.is_string() || index < 0 || index >= static_cast<int>(clipLibrary().size())) {
                    continue;
                }
                std::string text = label.get<std::string>();
                clampCellLabel(text);
                if (text.empty()) {
                    continue;
                }
                layer.labels.set(c, std::move(text), clipLibrary()[static_cast<size_t>(index)].name);
            }
        }
        auto notes = entry.find("notes");
        if (notes != entry.end() && notes->is_array()) {
            for (size_t c = 0; c < notes->size() && c < static_cast<size_t>(kColumnCount); ++c) {
                if ((*notes)[c].is_string()) {
                    std::string text = (*notes)[c].get<std::string>();
                    clampCellNote(text);
                    layer.notes[c] = std::move(text);
                }
            }
        }
        auto playback = entry.find("playback");
        if (playback != entry.end() && playback->is_array()) {
            for (size_t c = 0; c < playback->size() && c < static_cast<size_t>(kColumnCount); ++c) {
                layer.playback[c] = playbackFromJson((*playback)[c]);
            }
        }
        auto transport = entry.find("transport");
        if (transport != entry.end() && transport->is_array()) {
            for (size_t c = 0; c < transport->size() && c < static_cast<size_t>(kColumnCount); ++c) {
                layer.transport[c] = transportFromJson((*transport)[c]);
            }
        }
        auto autopilot = entry.find("autopilot");
        if (autopilot != entry.end() && autopilot->is_object()) {
            layer.autopilot = followFromJson(*autopilot);
        }
        int active = -1;
        auto activeIt = entry.find("active");
        if (activeIt != entry.end() && activeIt->is_number_integer()) {
            active = activeIt->get<int>();
        }
        layer.activeColumn = (active >= 0 && active < kColumnCount && layer.cells[static_cast<size_t>(active)] >= 0) ? active : -1;
        layer.opacity = readNumber(entry, "opacity", 1.0f, 0.0f, 1.0f);
        layer.blend = blendFromName(readString(entry, "blend"));
        layer.mixer = utf::cut(readString(entry, "mixer"), 64);
        layer.cue = readBool(entry, "cue", false);
        layer.audioOutput = soundOutputFromName(readString(entry, "audioOutput"), 0);
        layer.bypass = readBool(entry, "bypass", false);
        layer.solo = readBool(entry, "solo", false);
        layer.faderStart = readBool(entry, "faderStart", false);
        layer.faderStop = readBool(entry, "faderStop", false);
        layer.resolution = static_cast<int>(readNumber(entry, "resolution", 0.0f, 0.0f, 5.0f));
        auto layerSize = entry.find("size");
        if (layerSize != entry.end() && layerSize->is_array() && layerSize->size() == 2 && (*layerSize)[0].is_number_integer() && (*layerSize)[1].is_number_integer()) {
            layer.customWidth = std::clamp((*layerSize)[0].get<int>(), 16, 8192);
            layer.customHeight = std::clamp((*layerSize)[1].get<int>(), 16, 8192);
        }
        const std::string sizeFit = readString(entry, "sizeFit");
        layer.sizeFit = sizeFit == "fit" ? 1 : (sizeFit == "fill" ? 2 : 0);
        layer.ignoreColumn = readBool(entry, "ignoreColumn", false);
        layer.locked = readBool(entry, "locked", false);
        {
            const auto lockedCells = entry.find("lockedCells");
            layer.lockedCells = lockedCells != entry.end() && lockedCells->is_number_unsigned() ? static_cast<std::uint32_t>(std::min<std::uint64_t>(lockedCells->get<std::uint64_t>(), 0xFFFFFFFFull)) : 0u;
        }
        layer.keepOnDeckSwitch = readBool(entry, "keepOnDeckSwitch", false);
        layer.name = readString(entry, "name");
        if (layer.name.size() > kMaxLayerName || layer.name.find('\0') != std::string::npos) {
            layer.name.clear();
        }
        layer.color = static_cast<std::uint8_t>(readNumber(entry, "color", 0.0f, 0.0f, static_cast<float>(kCellColorCount - 1)));
        layer.colorRgb = customColorFromHex(readString(entry, "colorRgb"));
        layer.folded = readBool(entry, "folded", false);
        layer.triggerFirst = readBool(entry, "triggerFirst", false);
        {
            const std::string mask = readString(entry, "mask");
            layer.maskMode = mask == "all" ? MaskAllBelow : (mask == "below" ? MaskOneBelow : MaskOff);
        }
        layer.cellColors.fill(0);
        auto cellColors = entry.find("cellColors");
        if (cellColors != entry.end() && cellColors->is_array()) {
            for (size_t c = 0; c < cellColors->size() && c < static_cast<size_t>(kColumnCount); ++c) {
                const json& value = (*cellColors)[c];
                if (value.is_number_integer() && value.get<int>() > 0 && value.get<int>() < kCellColorCount && layer.cells[c] >= 0) {
                    layer.cellColors[c] = static_cast<std::uint8_t>(value.get<int>());
                }
            }
        }
        layer.mix = readNumber(entry, "mix", 1.0f, 0.0f, 1.0f);
        layer.transitionSeconds = readNumber(entry, "transitionSeconds", 0.0f, 0.0f, kMaxLayerTransitionSeconds);
        layer.transitionType = layer.transitionSeconds > 0.0f ? transitionFromName(readString(entry, "transition")) : static_cast<int>(TransitionFade);
        layer.transitionRandom = layer.transitionSeconds > 0.0f && readBool(entry, "transitionRandom", false);
        layer.pilotEarly = layer.transitionSeconds > 0.0f && readBool(entry, "pilotEarly", false);
        layer.bus = mixBusFromName(readString(entry, "bus").c_str(), MixBus::Neutral);
        layer.group = static_cast<int>(readNumber(entry, "group", 0.0f, 0.0f, static_cast<float>(kGroupCount)));
        layer.colorA = colorFromJson(entry, "colorA", layer.colorA);
        layer.colorB = colorFromJson(entry, "colorB", layer.colorB);
        layer.rainbow = readBool(entry, "rainbow", false);
        layer.paletteBeats = readNumber(entry, "paletteBeats", 0.0f, 0.0f, 64.0f);
        layer.paletteBlend = readBool(entry, "paletteBlend", true);
        layer.speed = readNumber(entry, "speed", 1.0f, 0.1f, 4.0f);
        layer.scale = readNumber(entry, "scale", 1.0f, 0.25f, 4.0f);
        if (entry.contains("transform")) {
            layer.transform = transformFromJson(entry["transform"]);
        }
        auto clipTransforms = entry.find("clipTransforms");
        if (clipTransforms != entry.end() && clipTransforms->is_object()) {
            for (size_t c = 0; c < static_cast<size_t>(kColumnCount); ++c) {
                auto item = clipTransforms->find(std::to_string(c));
                if (item != clipTransforms->end()) {
                    layer.clipTransform[c] = transformFromJson(*item);
                }
            }
        }
        auto clipEffects = entry.find("clipEffects");
        if (clipEffects != entry.end() && clipEffects->is_object()) {
            for (size_t c = 0; c < static_cast<size_t>(kColumnCount); ++c) {
                auto item = clipEffects->find(std::to_string(c));
                if (item != clipEffects->end()) {
                    effectsFromJson(*item, layer.clipFx[c], warnings);
                }
            }
        }
        auto clipOpacity = entry.find("clipOpacity");
        if (clipOpacity != entry.end() && clipOpacity->is_object()) {
            for (size_t c = 0; c < static_cast<size_t>(kColumnCount); ++c) {
                auto item = clipOpacity->find(std::to_string(c));
                if (item != clipOpacity->end() && item->is_number()) {
                    const float value = item->get<float>();
                    layer.clipOpacity[c] = std::isfinite(value) ? std::clamp(value, 0.0f, 1.0f) : 1.0f;
                }
            }
        }
        auto cellAudio = entry.find("cellAudio");
        if (cellAudio != entry.end() && cellAudio->is_object()) {
            for (size_t c = 0; c < static_cast<size_t>(kColumnCount); ++c) {
                auto item = cellAudio->find(std::to_string(c));
                if (item != cellAudio->end() && item->is_string() && layer.cells[c] >= 0) {
                    layer.cellAudio[c] = clipIndexOrMissing(item->get<std::string>());
                }
            }
        }
        layer.cameraOrbit = readNumber(entry, "cameraOrbit", 0.0f, -180.0f, 180.0f);
        layer.cameraTilt = readNumber(entry, "cameraTilt", 0.0f, -60.0f, 60.0f);
        layer.cameraFov = readNumber(entry, "cameraFov", 0.0f, -30.0f, 30.0f);
        layer.glassRefraction = readNumber(entry, "glassRefraction", 1.0f, 0.0f, kLayerGlassMax);
        layer.glassDispersion = readNumber(entry, "glassDispersion", 1.0f, 0.0f, kLayerGlassMax);
        for (const SceneLayerControl& control : sceneLayerControls()) {
            layer.sceneLook.*control.value = readNumber(entry, control.key, control.neutral, control.low, control.high);
        }
        layer.world = static_cast<int>(readNumber(entry, "world", 0.0f, 0.0f, static_cast<float>(kWorldCount)));
        layer.worldX = readNumber(entry, "worldX", 0.0f, -4.0f, 4.0f);
        layer.worldY = readNumber(entry, "worldY", 0.0f, -4.0f, 4.0f);
        layer.worldZ = readNumber(entry, "worldZ", 0.0f, -4.0f, 4.0f);
        layer.worldYaw = readNumber(entry, "worldYaw", 0.0f, -180.0f, 180.0f);
        layer.worldScale = readNumber(entry, "worldScale", 1.0f, 0.1f, 4.0f);
        if (entry.contains("grade")) {
            layer.grade = gradeFromJson(entry["grade"]);
        }
        if (entry.contains("mods")) {
            modsFromJson(entry["mods"], layer.mods);
        }
        if (entry.contains("fx")) {
            effectsFromJson(entry["fx"], layer.fx, warnings);
        }
    }
}

json knobToJson(const Knob& knob) {
    json node = json::object();
    if (!knob.name.empty()) {
        node["name"] = knob.name;
    }
    if (knob.scope != KnobScope::Project) {
        node["scope"] = knobScopeName(knob.scope);
        if (knob.scopeIndex != 0) {
            node["scopeIndex"] = knob.scopeIndex;
        }
    }
    if (knob.source != BandOff) {
        node["source"] = audioBandName(knob.source);
    }
    if (knob.inLow != 0.0f) {
        node["inLow"] = knob.inLow;
    }
    if (knob.inHigh != 1.0f) {
        node["inHigh"] = knob.inHigh;
    }
    if (!knob.bindings.empty()) {
        json bindings = json::array();
        for (const KnobBinding& binding : knob.bindings) {
            json entry{{"target", binding.target}};
            if (binding.outLow != 0.0f) {
                entry["outLow"] = binding.outLow;
            }
            if (binding.outHigh != 1.0f) {
                entry["outHigh"] = binding.outHigh;
            }
            if (binding.invert) {
                entry["invert"] = true;
            }
            if (binding.dialLow != 0.0f || binding.dialHigh != 1.0f) {
                entry["dial"] = {binding.dialLow, binding.dialHigh};
            }
            if (!binding.curve.empty()) {
                json keys = json::array();
                for (const Keyframe& key : binding.curve) {
                    keys.push_back({{"x", static_cast<float>(key.seconds)}, {"y", key.value}, {"shape", keyShapeName(key.shape)}});
                }
                entry["curve"] = keys;
            }
            bindings.push_back(std::move(entry));
        }
        node["bindings"] = std::move(bindings);
    }
    return node;
}

Knob knobFromJson(const json& node) {
    Knob knob;
    if (!node.is_object()) {
        return knob;
    }
    knob.name = readString(node, "name");
    knob.scope = knobScopeFromName(readString(node, "scope"));
    knob.scopeIndex = static_cast<int>(readNumber(node, "scopeIndex", 0.0f, 0.0f, static_cast<float>(kLayerCount * kColumnCount - 1)));
    const std::string source = readString(node, "source");
    knob.source = source.empty() ? BandOff : audioBandFromName(source);
    knob.inLow = readNumber(node, "inLow", 0.0f, 0.0f, 1.0f);
    knob.inHigh = readNumber(node, "inHigh", 1.0f, 0.0f, 1.0f);
    const auto bindings = node.find("bindings");
    if (bindings != node.end() && bindings->is_array()) {
        for (const json& entry : *bindings) {
            if (!entry.is_object() || knob.bindings.size() >= kMaxKnobBindings) {
                continue;
            }
            KnobBinding binding;
            binding.target = readString(entry, "target");
            binding.outLow = readNumber(entry, "outLow", 0.0f, 0.0f, 1.0f);
            binding.outHigh = readNumber(entry, "outHigh", 1.0f, 0.0f, 1.0f);
            binding.invert = readBool(entry, "invert", false);
            const auto dial = entry.find("dial");
            if (dial != entry.end() && dial->is_array() && dial->size() == 2 && (*dial)[0].is_number() && (*dial)[1].is_number()) {
                binding.dialLow = std::clamp((*dial)[0].get<float>(), 0.0f, 1.0f);
                binding.dialHigh = std::clamp((*dial)[1].get<float>(), 0.0f, 1.0f);
            }
            const auto curve = entry.find("curve");
            if (curve != entry.end() && curve->is_array()) {
                for (const json& item : *curve) {
                    if (!item.is_object() || binding.curve.size() >= 4 * kMaxCurveKeys) {
                        continue;
                    }
                    Keyframe key;
                    key.seconds = readNumber(item, "x", 0.0f, 0.0f, 1.0f);
                    key.value = readNumber(item, "y", 0.0f, 0.0f, 1.0f);
                    key.shape = keyShapeFromName(readString(item, "shape"));
                    binding.curve.push_back(key);
                }
            }
            knob.bindings.push_back(std::move(binding));
        }
    }
    normalizeKnob(knob);
    return knob;
}

json modulatorsToJson(const Modulators& modulators) {
    json lfos = json::array();
    for (const Lfo& lfo : modulators.lfos) {
        json entry{{"shape", lfoShapeName(lfo.shape)}, {"rate", lfo.rate}, {"phase", lfo.phase}};
        if (lfo.stepCount != Lfo{}.stepCount || lfo.steps != Lfo{}.steps) {
            entry["stepCount"] = lfo.stepCount;
            entry["steps"] = lfo.steps;
        }
        lfos.push_back(entry);
    }
    size_t macroCount = static_cast<size_t>(kKnobPage);
    for (size_t i = macroCount; i < modulators.macros.size(); ++i) {
        if (modulators.macros[i] != 0.0f) {
            macroCount = i + 1;
        }
    }
    json macros = json::array();
    for (size_t i = 0; i < macroCount && i < modulators.macros.size(); ++i) {
        macros.push_back(modulators.macros[i]);
    }
    json node{{"lfos", lfos}, {"macros", macros}};
    if (!knobsAreDefault(modulators.knobs)) {
        json knobs = json::array();
        for (const Knob& knob : modulators.knobs) {
            knobs.push_back(knobToJson(knob));
        }
        node["knobs"] = std::move(knobs);
    }
    return node;
}

void modulatorsFromJson(const json& node, Modulators& modulators) {
    if (!node.is_object()) {
        return;
    }
    const auto lfos = node.find("lfos");
    if (lfos != node.end() && lfos->is_array()) {
        for (size_t i = 0; i < lfos->size() && i < static_cast<size_t>(kLfoCount); ++i) {
            const json& entry = (*lfos)[i];
            if (!entry.is_object()) {
                continue;
            }
            Lfo& lfo = modulators.lfos[i];
            lfo.shape = lfoShapeFromName(readString(entry, "shape"));
            lfo.rate = static_cast<int>(readNumber(entry, "rate", 4.0f, 0.0f, static_cast<float>(kLfoRateCount - 1)));
            lfo.phase = readNumber(entry, "phase", 0.0f, 0.0f, 1.0f);
            lfo.stepCount = static_cast<int>(readNumber(entry, "stepCount", 8.0f, 1.0f, static_cast<float>(kMaxLfoSteps)));
            const auto steps = entry.find("steps");
            if (steps != entry.end() && steps->is_array()) {
                for (size_t s = 0; s < steps->size() && s < lfo.steps.size(); ++s) {
                    if ((*steps)[s].is_number()) {
                        const float value = (*steps)[s].get<float>();
                        lfo.steps[s] = std::isfinite(value) ? std::clamp(value, 0.0f, 1.0f) : 0.0f;
                    }
                }
            }
        }
    }
    const auto macros = node.find("macros");
    if (macros != node.end() && macros->is_array()) {
        for (size_t i = 0; i < macros->size() && i < static_cast<size_t>(kMacroCount); ++i) {
            if ((*macros)[i].is_number()) {
                modulators.macros[i] = std::clamp((*macros)[i].get<float>(), 0.0f, 1.0f);
            }
        }
    }
    const auto knobs = node.find("knobs");
    if (knobs != node.end() && knobs->is_array()) {
        for (size_t i = 0; i < knobs->size() && i < static_cast<size_t>(kKnobCount); ++i) {
            modulators.knobs[i] = knobFromJson((*knobs)[i]);
        }
    }
}

json transitionValuesToJson(const std::array<float, kClipValueCount>& stored) {
    json values = json::array();
    size_t count = 16;
    for (size_t i = 0; i < stored.size(); ++i) {
        if (stored[i] != kClipValueUnset) {
            count = std::max(count, i + 1);
        }
    }
    for (size_t i = 0; i < count && i < stored.size(); ++i) {
        values.push_back(stored[i] == kClipValueUnset ? json(nullptr) : json(stored[i]));
    }
    return values;
}

void transitionValuesFromJson(const json& values, std::array<float, kClipValueCount>& stored) {
    if (!values.is_array()) {
        return;
    }
    for (size_t i = 0; i < values.size() && i < stored.size(); ++i) {
        if (values[i].is_number()) {
            const double value = values[i].get<double>();
            stored[i] = std::isfinite(value) && std::fabs(value) <= 1.0e6 ? static_cast<float>(value) : kClipValueUnset;
        }
    }
}

bool anyTransitionValue(const std::array<float, kClipValueCount>& values) {
    return std::any_of(values.begin(), values.end(), [](float value) { return value != kClipValueUnset; });
}

json deckSettingsToJson(const DeckSettings& settings) {
    json node{{"transition", transitionName(settings.transition)}, {"seconds", settings.seconds}, {"beats", settings.beats}, {"syncBeats", settings.syncBeats}, {"autoCycle", settings.autoCycle}, {"cycleBeats", settings.cycleBeats}};
    if (!settings.customTransition.empty()) {
        node["customTransition"] = settings.customTransition;
        if (anyTransitionValue(settings.transitionValues)) {
            node["transitionValues"] = transitionValuesToJson(settings.transitionValues);
        }
    }
    json setups = json::array();
    for (const TransitionSetup& setup : settings.transitionSetups) {
        if (anyTransitionValue(setup.values)) {
            setups.push_back({{"name", setup.name}, {"values", transitionValuesToJson(setup.values)}});
        }
    }
    if (!setups.empty()) {
        node["transitionSetups"] = setups;
    }
    return node;
}

DeckSettings deckSettingsFromJson(const json& node) {
    DeckSettings settings;
    settings.transition = transitionFromName(readString(node, "transition"));
    if (isNamedTransition(settings.transition)) {
        settings.transition = TransitionFade;
    }
    settings.seconds = readNumber(node, "seconds", 1.5f, 0.0f, 10.0f);
    settings.beats = static_cast<int>(readNumber(node, "beats", 4.0f, 1.0f, 32.0f));
    settings.syncBeats = readBool(node, "syncBeats", false);
    settings.autoCycle = readBool(node, "autoCycle", false);
    settings.cycleBeats = static_cast<int>(readNumber(node, "cycleBeats", 16.0f, 4.0f, 128.0f));
    const std::string custom = readString(node, "customTransition");
    if (isTransitionLibraryName(custom)) {
        settings.customTransition = custom;
        if (node.contains("transitionValues")) {
            transitionValuesFromJson(node["transitionValues"], settings.transitionValues);
        }
    }
    if (node.is_object() && node.contains("transitionSetups") && node["transitionSetups"].is_array()) {
        for (const json& entry : node["transitionSetups"]) {
            const std::string name = readString(entry, "name");
            if (!isTransitionLibraryName(name) || settings.transitionSetups.size() >= kMaxTransitionSetups || !entry.contains("values")) {
                continue;
            }
            TransitionSetup setup;
            setup.name = name;
            transitionValuesFromJson(entry["values"], setup.values);
            settings.transitionSetups.push_back(setup);
        }
    }
    return settings;
}

}

std::string audioFxSettingsText(const AudioFxSettings& fx) {
    return audioFxToJson(fx).dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

bool audioFxSettingsFromText(const std::string& text, AudioFxSettings& fx) {
    const json node = json::parse(text, nullptr, false);
    if (!node.is_object()) {
        return false;
    }
    fx = audioFxFromJson(node, nullptr);
    return true;
}

std::string audioBusName(int bus) {
    if (bus >= kAudioFxLayerBusBase) {
        return "layer/" + std::to_string(bus - kAudioFxLayerBusBase + 1);
    }
    if (bus >= kAudioFxMasterBus) {
        return "master";
    }
    return "group/" + std::to_string(bus + 1);
}

int audioBusFromName(const std::string& name) {
    if (name == "master") {
        return kAudioFxMasterBus;
    }
    const auto numberAfter = [&](const std::string& prefix, int count) {
        if (name.rfind(prefix, 0) != 0 || name.size() <= prefix.size() || name.size() > prefix.size() + 2) {
            return -1;
        }
        int value = 0;
        for (size_t i = prefix.size(); i < name.size(); ++i) {
            if (name[i] < '0' || name[i] > '9') {
                return -1;
            }
            value = value * 10 + (name[i] - '0');
        }
        return value >= 1 && value <= count ? value - 1 : -1;
    };
    const int group = numberAfter("group/", kAudioFxGroupBuses);
    if (group >= 0) {
        return group;
    }
    const int layer = numberAfter("layer/", kAudioFxLayerBuses);
    return layer >= 0 ? kAudioFxLayerBusBase + layer : -1;
}

int legacyAudioBus(int bus) {
    if (bus < 0 || bus > 6) {
        return -1;
    }
    if (bus < 2) {
        return bus;
    }
    return bus == 2 ? kAudioFxMasterBus : kAudioFxLayerBusBase + (bus - 3);
}

std::string compositionToJson(const Composition& comp) {
    return compositionToJsonValue(comp).dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
}

nlohmann::json compositionToJsonValue(const Composition& comp) {
    json doc;
    doc["format"] = kPresetFormat;
    doc["app"] = "NyrexVJ";
    doc["name"] = comp.name;
    doc["bpm"] = comp.bpm;
    doc["beatsPerBar"] = comp.beatsPerBar;
    if (!(comp.columnPilot == ColumnPilot{})) {
        doc["columnPilot"] = pilotToJson(comp.columnPilot);
    }
    if (!comp.animations.empty()) {
        json list = json::array();
        for (const TargetAnimation& item : comp.animations) {
            json anim = json::parse(animationToJson(item.anim), nullptr, false);
            if (anim.is_discarded()) {
                continue;
            }
            list.push_back({{"target", item.target}, {"anim", anim}});
        }
        doc["animations"] = list;
    }
    if (comp.leadLayer >= 0 && comp.leadLayer < kLayerCount) {
        doc["leadLayer"] = comp.leadLayer;
    }
    if (comp.autopilotSeed != 1u) {
        doc["autopilotSeed"] = comp.autopilotSeed;
    }
    doc["modulators"] = modulatorsToJson(comp.modulators);
    const PictureSize picture = pictureSizeOf(comp.resolution);
    doc["resolution"] = json::array({picture.width, picture.height});
    doc["master"] = masterToJson(comp.master);
    const std::unique_ptr<const DeckData> live(hasKeptLayers(comp) ? new DeckData(captureDeck(comp)) : nullptr);
    doc["layers"] = layersToJson(live ? live->layers : comp.layers, comp.layerCount, comp.columnCount);
    if (comp.layerCount != kDefaultLayerCount) {
        doc["layerCount"] = comp.layerCount;
    }
    if (comp.columnCount != kDefaultColumnCount) {
        doc["columnCount"] = comp.columnCount;
    }
    if (!groupsAreDefault(comp.groups)) {
        doc["groups"] = groupsToJson(comp.groups);
    }
    if (!(comp.crossfader == Crossfader{})) {
        doc["crossfader"] = crossfaderToJson(comp.crossfader);
    }
    if (!comp.audioMix.isDefault()) {
        doc["audio"] = audioMixToJson(comp.audioMix);
    }
    {
        json plugins = json::array();
        for (size_t bus = 0; bus < comp.audioPlugins.size(); ++bus) {
            const AudioPluginSlot& slot = comp.audioPlugins[bus];
            if (slot.empty()) {
                continue;
            }
            json entry;
            entry["strip"] = audioBusName(static_cast<int>(bus));
            entry["plugin"] = slot.plugin;
            if (!slot.state.empty()) {
                entry["state"] = slot.state;
            }
            if (slot.bypass) {
                entry["bypass"] = true;
            }
            plugins.push_back(entry);
        }
        if (!plugins.empty()) {
            doc["audioPlugins"] = plugins;
        }
    }
    if (!comp.looks.empty()) {
        doc["looks"] = looksToJson(comp);
    }
    if (!comp.lineup.entries.empty() || !comp.lineup.title.empty()) {
        doc["lineup"] = lineUpToJson(comp.lineup, comp.lineupNow);
    }
    if (!comp.notes.empty()) {
        doc["notes"] = comp.notes;
    }
    if (comp.clipSpeed != 1.0f) {
        doc["clipSpeed"] = comp.clipSpeed;
    }
    if (comp.clipDirection != 1) {
        doc["clipDirection"] = comp.clipDirection;
    }

    json decks;
    decks["active"] = comp.activeDeck;
    decks["settings"] = deckSettingsToJson(comp.deckSettings);
    json slots = json::array();
    for (int i = 0; i < kDeckCount; ++i) {
        const size_t index = static_cast<size_t>(i);
        if (!comp.deckUsed[index] && i != comp.activeDeck) {
            continue;
        }
        json slot;
        slot["slot"] = i;
        slot["name"] = comp.deckNames[index];
        if (comp.deckColors[index] != 0) {
            slot["color"] = comp.deckColors[index];
        }
        if (comp.deckClosed[index] && i != comp.activeDeck) {
            slot["closed"] = true;
        }
        if (i != comp.activeDeck) {
            const bool home = std::find(comp.keptHome.begin(), comp.keptHome.end(), i) != comp.keptHome.end();
            slot["master"] = masterToJson(comp.decks[index].master);
            const std::unique_ptr<const DeckData> own(home ? new DeckData(storedDeck(comp, i)) : nullptr);
            slot["layers"] = layersToJson(own ? own->layers : comp.decks[index].layers, comp.layerCount, comp.columnCount);
            if (!groupsAreDefault(comp.decks[index].groups)) {
                slot["groups"] = groupsToJson(comp.decks[index].groups);
            }
        }
        slots.push_back(slot);
    }
    decks["slots"] = slots;
    for (int l = 0; l < kLayerCount; ++l) {
        if (comp.keptHome[static_cast<size_t>(l)] >= 0) {
            decks["kept"].push_back({{"layer", l}, {"home", comp.keptHome[static_cast<size_t>(l)]}});
        }
    }
    doc["decks"] = decks;
    return doc;
}

bool compositionFromJson(const std::string& text, Composition& comp, std::string& error, std::vector<std::string>* warnings) {
    const json doc = json::parse(text, nullptr, false);
    if (doc.is_discarded()) {
        error = "This file is not a valid preset";
        return false;
    }
    return compositionFromJsonValue(doc, comp, error, warnings);
}

bool compositionFromJsonValue(const nlohmann::json& doc, Composition& comp, std::string& error, std::vector<std::string>* warnings) {
    if (!doc.is_object()) {
        error = "This file is not a valid preset";
        return false;
    }
    {
        const auto format = doc.find("format");
        if (format != doc.end() && format->is_number_integer() && format->get<int>() > kPresetFormat) {
            error = "This preset was made with a newer version of NyrexVJ";
            return false;
        }
    }
    if (!doc.contains("layers") || !doc["layers"].is_array()) {
        error = "This file has no layers";
        return false;
    }

    const auto resultStore = std::make_unique<Composition>();
    Composition& result = *resultStore;
    std::string name = readString(doc, "name");
    if (!name.empty()) {
        result.name = name;
    }
    result.bpm = readNumber(doc, "bpm", 128.0f, 40.0f, 240.0f);
    result.beatsPerBar = static_cast<int>(readNumber(doc, "beatsPerBar", 4.0f, static_cast<float>(kMinBeatsPerBar), static_cast<float>(kMaxBeatsPerBar)));
    {
        auto seed = doc.find("autopilotSeed");
        if (seed != doc.end() && seed->is_number_unsigned() && seed->get<std::uint64_t>() <= 0xFFFFFFFFull) {
            result.autopilotSeed = static_cast<std::uint32_t>(seed->get<std::uint64_t>());
        }
    }
    result.leadLayer = static_cast<int>(readNumber(doc, "leadLayer", -1.0f, -1.0f, static_cast<float>(kLayerCount - 1)));
    if (doc.contains("columnPilot")) {
        result.columnPilot = pilotFromJson(doc["columnPilot"]);
    }
    if (doc.contains("animations") && doc["animations"].is_array()) {
        for (const json& entry : doc["animations"]) {
            if (!entry.is_object() || result.animations.size() >= kMaxTargetAnimations) {
                continue;
            }
            const std::string target = readString(entry, "target");
            const auto anim = entry.find("anim");
            TargetAnimation item;
            item.target = utf::cut(target, 128);
            if (item.target.empty() || anim == entry.end() || !animationFromJson(anim->dump(), item.anim)) {
                continue;
            }
            result.animations.push_back(item);
        }
    }
    if (doc.contains("modulators")) {
        modulatorsFromJson(doc["modulators"], result.modulators);
    }
    auto resolution = doc.find("resolution");
    if (resolution != doc.end() && resolution->is_array() && resolution->size() >= 2 && (*resolution)[0].is_number() && (*resolution)[1].is_number()) {
        const auto side = [](const json& value) { return static_cast<int>(std::clamp(value.get<double>(), 0.0, 1.0e6)); };
        result.resolution = resolutionFor(side((*resolution)[0]), side((*resolution)[1]));
    }

    auto master = doc.find("master");
    if (master != doc.end()) {
        masterFromJson(*master, result.master, warnings);
    }
    layersFromJson(doc["layers"], result.layers, warnings);
    result.layerCount = static_cast<int>(readNumber(doc, "layerCount", static_cast<float>(kDefaultLayerCount), 1.0f, static_cast<float>(kLayerCount)));
    result.columnCount = static_cast<int>(readNumber(doc, "columnCount", static_cast<float>(kDefaultColumnCount), 1.0f, static_cast<float>(kColumnCount)));
    if (doc.contains("groups")) {
        groupsFromJson(doc["groups"], result.groups, warnings);
    }
    if (doc.contains("crossfader")) {
        result.crossfader = crossfaderFromJson(doc["crossfader"]);
    }
    if (doc.contains("audio")) {
        result.audioMix = audioMixFromJson(doc["audio"], warnings);
    }
    if (doc.contains("audioPlugins") && doc["audioPlugins"].is_array()) {
        for (const json& entry : doc["audioPlugins"]) {
            if (!entry.is_object()) {
                continue;
            }
            int bus = -1;
            if (entry.contains("strip") && entry["strip"].is_string()) {
                bus = audioBusFromName(entry["strip"].get<std::string>());
            } else if (entry.contains("bus") && entry["bus"].is_number_integer()) {
                bus = legacyAudioBus(entry["bus"].get<int>());
            }
            if (bus < 0 || bus >= kAudioFxBuses) {
                continue;
            }
            AudioPluginSlot slot;
            slot.plugin = readString(entry, "plugin");
            slot.state = readString(entry, "state");
            slot.bypass = entry.contains("bypass") && entry["bypass"].is_boolean() && entry["bypass"].get<bool>();
            if (slot.plugin.empty() || slot.plugin.size() > kMaxAudioPluginKey || slot.state.size() > kMaxAudioPluginState) {
                if (warnings) {
                    warnings->push_back("A damaged audio plugin entry was left out");
                }
                continue;
            }
            result.audioPlugins[static_cast<size_t>(bus)] = slot;
        }
    }
    if (doc.contains("looks")) {
        looksFromJson(doc["looks"], result, warnings);
    }
    if (doc.contains("lineup")) {
        lineUpFromJson(doc["lineup"], result.lineup, result.lineupNow, kDeckCount, kColumnCount);
    }
    result.notes = readString(doc, "notes");
    utf::clamp(result.notes, kMaxNotesBytes);
    result.clipSpeed = readNumber(doc, "clipSpeed", 1.0f, kMinClipSpeed, kMaxClipSpeed);
    result.clipDirection = static_cast<int>(readNumber(doc, "clipDirection", 1.0f, -1.0f, 1.0f));

    auto decks = doc.find("decks");
    if (decks != doc.end() && decks->is_object()) {
        result.activeDeck = static_cast<int>(readNumber(*decks, "active", 0.0f, 0.0f, static_cast<float>(kDeckCount - 1)));
        if (decks->contains("settings")) {
            result.deckSettings = deckSettingsFromJson((*decks)["settings"]);
        }
        auto slots = decks->find("slots");
        if (slots != decks->end() && slots->is_array()) {
            for (const json& slot : *slots) {
                if (!slot.is_object()) {
                    continue;
                }
                const int index = static_cast<int>(readNumber(slot, "slot", -1.0f, -1.0f, static_cast<float>(kDeckCount - 1)));
                if (index < 0) {
                    continue;
                }
                const size_t i = static_cast<size_t>(index);
                result.deckUsed[i] = true;
                result.deckNames[i] = utf::cut(readString(slot, "name"), 40);
                result.deckColors[i] = static_cast<std::uint8_t>(readNumber(slot, "color", 0.0f, 0.0f, 255.0f));
                result.deckClosed[i] = index != result.activeDeck && readBool(slot, "closed", false);
                if (index != result.activeDeck && slot.contains("layers")) {
                    auto dataStore = std::make_unique<DeckData>();
                    DeckData& data = *dataStore;
                    if (slot.contains("master")) {
                        masterFromJson(slot["master"], data.master, warnings);
                    }
                    layersFromJson(slot["layers"], data.layers, warnings);
                    if (slot.contains("groups")) {
                        groupsFromJson(slot["groups"], data.groups, warnings);
                    }
                    result.decks[i] = data;
                }
            }
        }
    }
    result.deckUsed[0] = result.deckUsed[0] || result.activeDeck == 0;
    normalizeDecks(result);
    if (decks != doc.end() && decks->is_object()) {
        const auto kept = decks->find("kept");
        std::vector<KeptLayer> layers;
        if (kept != decks->end() && kept->is_array()) {
            for (const json& entry : *kept) {
                if (!entry.is_object() || layers.size() >= static_cast<size_t>(kLayerCount)) {
                    continue;
                }
                const int layer = static_cast<int>(readNumber(entry, "layer", -1.0f, -1.0f, static_cast<float>(kLayerCount - 1)));
                const int home = static_cast<int>(readNumber(entry, "home", -1.0f, -1.0f, static_cast<float>(kDeckCount - 1)));
                const bool known = std::any_of(layers.begin(), layers.end(), [layer](const KeptLayer& item) { return item.layer == layer; });
                if (layer >= 0 && home >= 0 && !known && result.deckUsed[static_cast<size_t>(home)] && result.decks[static_cast<size_t>(home)].layers[static_cast<size_t>(layer)].keepOnDeckSwitch) {
                    layers.push_back({layer, home});
                }
            }
        }
        returnKeptLayers(result, layers);
    }
    numberCells(result);

    comp = result;
    return true;
}

std::string sanitizePresetName(const std::string& name) {
    std::string out;
    for (char c : name) {
        if (static_cast<unsigned char>(c) < 32 || std::string("\\/:*?\"<>|").find(c) != std::string::npos) {
            out.push_back('_');
        } else {
            out.push_back(c);
        }
    }
    size_t start = out.find_first_not_of(" .");
    if (start == std::string::npos) {
        return std::string();
    }
    size_t end = out.find_last_not_of(" .");
    return utf::cut(out.substr(start, end - start + 1), 64);
}

std::string presetsDirectory() {
    fs::path dir = fs::path(userDataDir()) / "presets";
    std::error_code ec;
    fs::create_directories(dir, ec);
    return dir.string();
}

std::vector<std::string> listUserPresets() {
    std::vector<std::string> names;
    std::error_code ec;
    for (const fs::directory_entry& entry : fs::directory_iterator(presetsDirectory(), ec)) {
        if (entry.is_regular_file(ec) && entry.path().extension() == ".json") {
            names.push_back(utf::fromPath(entry.path().stem()));
        }
    }
    std::sort(names.begin(), names.end(), [](const std::string& a, const std::string& b) {
        std::string la = a;
        std::string lb = b;
        std::transform(la.begin(), la.end(), la.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        std::transform(lb.begin(), lb.end(), lb.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return la < lb;
    });
    return names;
}

std::vector<std::string> listUserPresetsNewestFirst() {
    std::vector<std::pair<fs::file_time_type, std::string>> items;
    std::error_code ec;
    for (const fs::directory_entry& entry : fs::directory_iterator(presetsDirectory(), ec)) {
        if (entry.is_regular_file(ec) && entry.path().extension() == ".json") {
            std::error_code timeError;
            items.emplace_back(entry.last_write_time(timeError), utf::fromPath(entry.path().stem()));
        }
    }
    std::stable_sort(items.begin(), items.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    std::vector<std::string> names;
    names.reserve(items.size());
    for (auto& item : items) {
        names.push_back(std::move(item.second));
    }
    return names;
}

bool saveUserPresetText(const std::string& name, const std::string& text, std::string& error) {
    const std::string clean = sanitizePresetName(name);
    if (clean.empty()) {
        error = "Please enter a name";
        return false;
    }
    const fs::path file = presetPath(clean);
    if (keepNewerCopy(file, "format", kPresetFormat)) {
        logLine("The preset " + clean + " was made with a newer version of NyrexVJ. A copy was kept as " + clean + ".json.newer");
    }
    if (!writeFileDurable(file, text)) {
        error = "Could not write the preset file";
        return false;
    }
    return true;
}

bool saveUserPreset(const Composition& comp, const std::string& name, std::string& error) {
    const std::string clean = sanitizePresetName(name);
    if (clean.empty()) {
        error = "Please enter a name";
        return false;
    }
    auto copy = std::make_unique<Composition>(comp);
    copy->name = clean;
    return saveUserPresetText(clean, compositionToJson(*copy), error);
}

bool readUserPresetText(const std::string& name, std::string& text, std::string& error) {
    if (!readTextFile(presetPath(name), text)) {
        error = "Could not read the preset file";
        return false;
    }
    return true;
}

bool parseUserPreset(const std::string& name, const std::string& text, Composition& comp, std::string& error, std::vector<std::string>* warnings) {
    if (!compositionFromJson(text, comp, error, warnings)) {
        return false;
    }
    comp.name = sanitizePresetName(name);
    return true;
}

bool loadUserPreset(const std::string& name, Composition& comp, std::string& error, std::vector<std::string>* warnings) {
    std::string text;
    if (!readUserPresetText(name, text, error)) {
        return false;
    }
    return parseUserPreset(name, text, comp, error, warnings);
}

namespace {

constexpr size_t kMaxTrashedPresets = 200;

fs::path presetTrash() {
    return fs::path(presetsDirectory()) / "trash";
}

fs::path freePresetPath(const fs::path& folder, const std::string& name) {
    std::error_code ec;
    fs::path file = folder / utf::toPath(name + ".json");
    for (int number = 2; fs::exists(file, ec) && number < 10000; ++number) {
        const std::string suffix = " (" + std::to_string(number) + ")";
        file = folder / utf::toPath(utf::cut(name, 64 - suffix.size()) + suffix + ".json");
    }
    return file;
}

std::vector<fs::directory_entry> trashedFiles() {
    std::vector<fs::directory_entry> files;
    std::error_code ec;
    for (fs::directory_iterator it(presetTrash(), ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code entryError;
        if (it->is_regular_file(entryError) && it->path().extension() == ".json") {
            files.push_back(*it);
        }
    }
    std::sort(files.begin(), files.end(), [](const fs::directory_entry& a, const fs::directory_entry& b) {
        std::error_code first;
        std::error_code second;
        return a.last_write_time(first) > b.last_write_time(second);
    });
    return files;
}

}

bool userPresetExists(const std::string& name) {
    const std::string clean = sanitizePresetName(name);
    std::error_code ec;
    return !clean.empty() && fs::is_regular_file(presetPath(clean), ec);
}

bool deleteUserPreset(const std::string& name) {
    std::error_code ec;
    const fs::path file = presetPath(name);
    if (!fs::is_regular_file(file, ec)) {
        return false;
    }
    fs::create_directories(presetTrash(), ec);
    const fs::path target = freePresetPath(presetTrash(), sanitizePresetName(name));
    fs::rename(file, target, ec);
    if (ec) {
        return false;
    }
    fs::last_write_time(target, fs::file_time_type::clock::now(), ec);
    const std::vector<fs::directory_entry> files = trashedFiles();
    for (size_t i = kMaxTrashedPresets; i < files.size(); ++i) {
        fs::remove(files[i].path(), ec);
    }
    return true;
}

std::vector<std::string> listTrashedPresets() {
    std::vector<std::string> names;
    for (const fs::directory_entry& file : trashedFiles()) {
        names.push_back(utf::fromPath(file.path().stem()));
    }
    return names;
}

bool restoreTrashedPreset(const std::string& name, std::string& restored) {
    const fs::path source = presetTrash() / utf::toPath(sanitizePresetName(name) + ".json");
    const fs::path target = freePresetPath(fs::path(presetsDirectory()), sanitizePresetName(name));
    std::error_code ec;
    fs::rename(source, target, ec);
    restored = ec ? std::string() : utf::fromPath(target.stem());
    return !ec;
}

bool saveSession(const Composition& comp) {
    return saveSessionText(compositionToJson(comp));
}

bool saveSessionText(const std::string& text) {
    const fs::path file = fs::path(userDataDir()) / "autosave.json";
    static std::string checkedFolder;
    if (checkedFolder != userDataDir()) {
        checkedFolder = userDataDir();
        if (keepNewerCopy(file, "format", kPresetFormat)) {
            logLine("autosave.json was made with a newer version of NyrexVJ. A copy was kept as autosave.json.newer");
        }
    }
    return writeFileDurable(file, text);
}

bool loadSession(Composition& comp) {
    std::string text;
    if (!readTextFile(fs::path(userDataDir()) / "autosave.json", text)) {
        return false;
    }
    std::string error;
    std::vector<std::string> warnings;
    const bool loaded = compositionFromJson(text, comp, error, &warnings);
    for (size_t i = 0; i < warnings.size() && i < 8; ++i) {
        logLine("autosave.json: " + warnings[i]);
    }
    return loaded;
}


nlohmann::json presetMasterJson(const Master& master) {
    return masterToJson(master);
}

nlohmann::json presetLayersJson(const std::array<Layer, kLayerCount>& layers) {
    return layersToJson(layers);
}

void presetLayersFromJson(const nlohmann::json& layers, std::array<Layer, kLayerCount>& result, std::vector<std::string>* warnings) {
    layersFromJson(layers, result, warnings);
}

nlohmann::json presetLfosJson(const Modulators& modulators) {
    return modulatorsToJson(modulators)["lfos"];
}

nlohmann::json presetDeckSettingsJson(const DeckSettings& settings) {
    return deckSettingsToJson(settings);
}

}
