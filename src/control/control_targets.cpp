#include "control/control_targets.hpp"
#include "core/composition_shape.hpp"
#include "core/output_map.hpp"
#include "core/transform_control.hpp"
#include "render/clip_library.hpp"
#include "render/shader_source.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cmath>

namespace nvj {

namespace {

std::string number(int value) {
    return std::to_string(value);
}

ControlTarget make(const std::string& id, ControlKind kind, ControlItem item, int layer = -1, int index = 0, int slot = 0, int param = 0) {
    ControlTarget target;
    target.id = id;
    target.kind = kind;
    target.item = item;
    target.layer = layer;
    target.index = index;
    target.slot = slot;
    target.param = param;
    return target;
}

void addGrade(std::vector<ControlTarget>& list, const std::string& prefix, int layer) {
    list.push_back(make(prefix + "hue", ControlKind::Continuous, ControlItem::Hue, layer));
    list.push_back(make(prefix + "saturation", ControlKind::Continuous, ControlItem::Saturation, layer));
    list.push_back(make(prefix + "brightness", ControlKind::Continuous, ControlItem::Brightness, layer));
    list.push_back(make(prefix + "contrast", ControlKind::Continuous, ControlItem::Contrast, layer));
}

void addEffects(std::vector<ControlTarget>& list, const std::string& prefix, int layer) {
    for (int slot = 0; slot < kMaxEffectSlots; ++slot) {
        const std::string base = prefix + "fx/" + number(slot + 1) + "/";
        list.push_back(make(base + "enable", ControlKind::Toggle, ControlItem::EffectEnable, layer, 0, slot));
        list.push_back(make(base + "opacity", ControlKind::Continuous, ControlItem::EffectOpacity, layer, 0, slot));
        for (int param = 0; param < kParamCount; ++param) {
            list.push_back(make(base + "param/" + number(param + 1), ControlKind::Continuous, ControlItem::EffectParam, layer, 0, slot, param));
        }
    }
}

void addTransform(std::vector<ControlTarget>& list, const std::string& prefix, ControlItem item, int layer, int index) {
    for (int part = 0; part < kTransformPartCount; ++part) {
        list.push_back(make(prefix + transformPartId(static_cast<TransformPart>(part)), ControlKind::Continuous, item, layer, index, 0, part));
    }
}

void addSource(std::vector<ControlTarget>& list, const std::string& prefix, int layer, int column) {
    for (int value = 0; value < kClipValueCount; ++value) {
        list.push_back(make(prefix + number(value + 1), ControlKind::Continuous, ControlItem::SourceValue, layer, column, 0, value));
    }
}

const ShaderParam* sourceParam(const Layer& layer, int column, int slot, int& component) {
    if (column < 0 || column >= kColumnCount) {
        return nullptr;
    }
    const std::vector<ClipDef>& library = clipLibrary();
    const int clip = layer.cells[static_cast<size_t>(column)];
    if (clip < 0 || clip >= static_cast<int>(library.size()) || !library[static_cast<size_t>(clip)].plan) {
        return nullptr;
    }
    for (const ShaderParam& param : library[static_cast<size_t>(clip)].plan->params) {
        if (slot >= param.slot && slot < param.slot + param.count) {
            component = slot - param.slot;
            return &param;
        }
    }
    return nullptr;
}

float sourceUnit(const ShaderParam& param, int component, float value) {
    const size_t c = static_cast<size_t>(std::clamp(component, 0, 3));
    if (value == kClipValueUnset) {
        value = param.def[c];
    }
    if (param.scalar()) {
        return shaderControlFromParam(param, value);
    }
    const float range = param.max[c] - param.min[c];
    return range > 0.0f ? std::clamp((value - param.min[c]) / range, 0.0f, 1.0f) : 0.0f;
}

float sourceFromUnit(const ShaderParam& param, int component, float unit) {
    const size_t c = static_cast<size_t>(std::clamp(component, 0, 3));
    return param.scalar() ? shaderParamFromControl(param, unit) : param.min[c] + unit * (param.max[c] - param.min[c]);
}

std::vector<ControlTarget> buildTargets() {
    std::vector<ControlTarget> list;
    list.push_back(make("master/level", ControlKind::Continuous, ControlItem::Level));
    list.push_back(make("master/blackout", ControlKind::Toggle, ControlItem::Blackout));
    list.push_back(make("master/bpm", ControlKind::Continuous, ControlItem::Bpm));
    list.push_back(make("master/tap", ControlKind::Trigger, ControlItem::Tap));
    list.push_back(make("master/resync", ControlKind::Trigger, ControlItem::Resync));
    addGrade(list, "master/", -1);
    for (int macro = 0; macro < kMacroCount; ++macro) {
        list.push_back(make("macro/" + number(macro + 1), ControlKind::Continuous, ControlItem::Macro, -1, macro));
    }
    for (int deck = 0; deck < kDeckCount; ++deck) {
        list.push_back(make("deck/" + number(deck + 1), ControlKind::Trigger, ControlItem::DeckSelect, -1, deck));
    }
    list.push_back(make("deck/next", ControlKind::Trigger, ControlItem::DeckNext));
    list.push_back(make("deck/previous", ControlKind::Trigger, ControlItem::DeckPrevious));
    for (int column = 0; column < kColumnCount; ++column) {
        list.push_back(make("column/" + number(column + 1), ControlKind::Trigger, ControlItem::ColumnTrigger, -1, column));
    }
    for (int column = 0; column < kColumnCount; ++column) {
        list.push_back(make("column/" + number(column + 1) + "/stop", ControlKind::Trigger, ControlItem::ColumnStop, -1, column));
    }
    list.push_back(make("column/next", ControlKind::Trigger, ControlItem::ColumnNext));
    list.push_back(make("column/previous", ControlKind::Trigger, ControlItem::ColumnPrevious));
    for (int layer = 0; layer < kLayerCount; ++layer) {
        const std::string prefix = "layer/" + number(layer + 1) + "/";
        list.push_back(make(prefix + "opacity", ControlKind::Continuous, ControlItem::Opacity, layer));
        list.push_back(make(prefix + "speed", ControlKind::Continuous, ControlItem::Speed, layer));
        list.push_back(make(prefix + "scale", ControlKind::Continuous, ControlItem::Scale, layer));
        list.push_back(make(prefix + "camera-orbit", ControlKind::Continuous, ControlItem::CameraOrbit, layer));
        list.push_back(make(prefix + "camera-tilt", ControlKind::Continuous, ControlItem::CameraTilt, layer));
        list.push_back(make(prefix + "camera-fov", ControlKind::Continuous, ControlItem::CameraFov, layer));
        list.push_back(make(prefix + "glass-refraction", ControlKind::Continuous, ControlItem::GlassRefraction, layer));
        list.push_back(make(prefix + "glass-dispersion", ControlKind::Continuous, ControlItem::GlassDispersion, layer));
        for (int look = 0; look < kSceneLayerControls; ++look) {
            list.push_back(make(prefix + sceneLayerControls()[static_cast<size_t>(look)].target, ControlKind::Continuous, ControlItem::SceneLook, layer, look));
        }
        list.push_back(make(prefix + "world-x", ControlKind::Continuous, ControlItem::WorldX, layer));
        list.push_back(make(prefix + "world-y", ControlKind::Continuous, ControlItem::WorldY, layer));
        list.push_back(make(prefix + "world-z", ControlKind::Continuous, ControlItem::WorldZ, layer));
        list.push_back(make(prefix + "world-yaw", ControlKind::Continuous, ControlItem::WorldYaw, layer));
        addGrade(list, prefix, layer);
        list.push_back(make(prefix + "bypass", ControlKind::Toggle, ControlItem::Bypass, layer));
        list.push_back(make(prefix + "solo", ControlKind::Toggle, ControlItem::Solo, layer));
        list.push_back(make(prefix + "clear", ControlKind::Trigger, ControlItem::ClearLayer, layer));
        for (int column = 0; column < kColumnCount; ++column) {
            list.push_back(make(prefix + "clip/" + number(column + 1), ControlKind::Trigger, ControlItem::ClipTrigger, layer, column));
        }
        addEffects(list, prefix, layer);
    }
    addEffects(list, "master/", -1);
    list.push_back(make("master/feedback-freeze", ControlKind::Toggle, ControlItem::FeedbackFreeze));
    list.push_back(make("master/feedback-reset", ControlKind::Trigger, ControlItem::FeedbackReset));
    list.push_back(make("mixer/crossfader", ControlKind::Continuous, ControlItem::Crossfader));
    list.push_back(make("mixer/to-a", ControlKind::Trigger, ControlItem::CrossfaderToA));
    list.push_back(make("mixer/to-b", ControlKind::Trigger, ControlItem::CrossfaderToB));
    for (int strip = 0; strip < kSoundStrips; ++strip) {
        std::string prefix = "sound/master/";
        if (strip < kClipAudioLayers) {
            prefix = "sound/layer/" + number(strip + 1) + "/";
        } else if (strip < kClipAudioLayers + kClipAudioGroups) {
            prefix = "sound/group/" + number(strip - kClipAudioLayers + 1) + "/";
        }
        list.push_back(make(prefix + "level", ControlKind::Continuous, ControlItem::SoundLevel, -1, strip));
        list.push_back(make(prefix + "mute", ControlKind::Toggle, ControlItem::SoundMute, -1, strip));
        if (strip != kSoundMasterStrip) {
            list.push_back(make(prefix + "solo", ControlKind::Toggle, ControlItem::SoundSolo, -1, strip));
        }
    }
    for (int layer = 0; layer < kLayerCount; ++layer) {
        const std::string prefix = "layer/" + number(layer + 1) + "/";
        list.push_back(make(prefix + "mix", ControlKind::Continuous, ControlItem::LayerMix, layer));
        list.push_back(make(prefix + "bus-a", ControlKind::Toggle, ControlItem::BusA, layer));
        list.push_back(make(prefix + "bus-b", ControlKind::Toggle, ControlItem::BusB, layer));
        list.push_back(make(prefix + "previous", ControlKind::Trigger, ControlItem::PreviousClip, layer));
        list.push_back(make(prefix + "next", ControlKind::Trigger, ControlItem::NextClip, layer));
        list.push_back(make(prefix + "autopilot-next", ControlKind::Toggle, ControlItem::AutopilotNext, layer));
        list.push_back(make(prefix + "autopilot-previous", ControlKind::Toggle, ControlItem::AutopilotPrevious, layer));
        list.push_back(make(prefix + "autopilot-random", ControlKind::Toggle, ControlItem::AutopilotRandom, layer));
        list.push_back(make(prefix + "transition-time", ControlKind::Continuous, ControlItem::LayerTransitionTime, layer));
        list.push_back(make(prefix + "clip-select", ControlKind::Continuous, ControlItem::ClipSelect, layer));
        list.push_back(make(prefix + "blend-select", ControlKind::Continuous, ControlItem::BlendSelect, layer));
        list.push_back(make(prefix + "blend-next", ControlKind::Trigger, ControlItem::BlendNext, layer));
        list.push_back(make(prefix + "blend-previous", ControlKind::Trigger, ControlItem::BlendPrevious, layer));
        list.push_back(make(prefix + "blend-random", ControlKind::Trigger, ControlItem::BlendRandom, layer));
        list.push_back(make(prefix + "loop-select", ControlKind::Continuous, ControlItem::LoopSelect, layer));
        list.push_back(make(prefix + "loop-next", ControlKind::Trigger, ControlItem::LoopNext, layer));
        list.push_back(make(prefix + "reverse", ControlKind::Toggle, ControlItem::Reverse, layer));
        list.push_back(make(prefix + "random-jump", ControlKind::Trigger, ControlItem::RandomJump, layer, 0));
        list.push_back(make(prefix + "random-jump-beat", ControlKind::Trigger, ControlItem::RandomJump, layer, 1));
        list.push_back(make(prefix + "continue", ControlKind::Trigger, ControlItem::Continue, layer));
    }
    list.push_back(make("column-select", ControlKind::Continuous, ControlItem::ColumnSelect));
    list.push_back(make("selected/clip-select", ControlKind::Continuous, ControlItem::ClipSelect, kSelectedLayerTarget));
    list.push_back(make("master/mix", ControlKind::Continuous, ControlItem::MasterMix));
    list.push_back(make("master/stop", ControlKind::Trigger, ControlItem::StopAll));
    for (int bus = 0; bus < kAudioFxBuses; ++bus) {
        for (int p = 0; p < kAudioFxParamCount; ++p) {
            const AudioFxParam param = static_cast<AudioFxParam>(p);
            const ControlKind kind = audioFxParamInfo(param).toggle ? ControlKind::Toggle : ControlKind::Continuous;
            list.push_back(make(audioFxTargetId(bus, param), kind, ControlItem::AudioFx, -1, bus, 0, p));
        }
    }
    {
        const int layer = kSelectedLayerTarget;
        const std::string prefix = "selected/";
        list.push_back(make(prefix + "opacity", ControlKind::Continuous, ControlItem::Opacity, layer));
        list.push_back(make(prefix + "speed", ControlKind::Continuous, ControlItem::Speed, layer));
        list.push_back(make(prefix + "scale", ControlKind::Continuous, ControlItem::Scale, layer));
        addGrade(list, prefix, layer);
        list.push_back(make(prefix + "bypass", ControlKind::Toggle, ControlItem::Bypass, layer));
        list.push_back(make(prefix + "solo", ControlKind::Toggle, ControlItem::Solo, layer));
        list.push_back(make(prefix + "clear", ControlKind::Trigger, ControlItem::ClearLayer, layer));
        for (int column = 0; column < kColumnCount; ++column) {
            list.push_back(make(prefix + "clip/" + number(column + 1), ControlKind::Trigger, ControlItem::ClipTrigger, layer, column));
        }
        addEffects(list, prefix, layer);
        list.push_back(make(prefix + "mix", ControlKind::Continuous, ControlItem::LayerMix, layer));
        list.push_back(make(prefix + "previous", ControlKind::Trigger, ControlItem::PreviousClip, layer));
        list.push_back(make(prefix + "next", ControlKind::Trigger, ControlItem::NextClip, layer));
        list.push_back(make(prefix + "transition-time", ControlKind::Continuous, ControlItem::LayerTransitionTime, layer));
    }
    for (int layer = 0; layer < kLayerCount; ++layer) {
        for (int cue = 0; cue < kCuePoints; ++cue) {
            list.push_back(make("layer/" + number(layer + 1) + "/cue/" + number(cue + 1), ControlKind::Trigger, ControlItem::CuePoint, layer, cue));
        }
    }
    for (int cue = 0; cue < kCuePoints; ++cue) {
        list.push_back(make("selected/cue/" + number(cue + 1), ControlKind::Trigger, ControlItem::CuePoint, kSelectedLayerTarget, cue));
    }
    list.push_back(make("selected/blend-select", ControlKind::Continuous, ControlItem::BlendSelect, kSelectedLayerTarget));
    list.push_back(make("selected/blend-next", ControlKind::Trigger, ControlItem::BlendNext, kSelectedLayerTarget));
    list.push_back(make("selected/loop-next", ControlKind::Trigger, ControlItem::LoopNext, kSelectedLayerTarget));
    list.push_back(make("selected/reverse", ControlKind::Toggle, ControlItem::Reverse, kSelectedLayerTarget));
    list.push_back(make("selected/random-jump", ControlKind::Trigger, ControlItem::RandomJump, kSelectedLayerTarget, 0));
    list.push_back(make("selected/continue", ControlKind::Trigger, ControlItem::Continue, kSelectedLayerTarget));
    list.push_back(make("midi-page/next", ControlKind::Trigger, ControlItem::ControlPage, -1, -1, 0));
    list.push_back(make("midi-page/previous", ControlKind::Trigger, ControlItem::ControlPage, -1, -2, 0));
    list.push_back(make("key-page/next", ControlKind::Trigger, ControlItem::ControlPage, -1, -1, 1));
    list.push_back(make("key-page/previous", ControlKind::Trigger, ControlItem::ControlPage, -1, -2, 1));
    for (int p = 1; p <= kControlPages; ++p) {
        list.push_back(make("midi-page/" + std::to_string(p), ControlKind::Trigger, ControlItem::ControlPage, -1, p, 0));
        list.push_back(make("key-page/" + std::to_string(p), ControlKind::Trigger, ControlItem::ControlPage, -1, p, 1));
    }
    list.push_back(make("selected-clip/trigger", ControlKind::Trigger, ControlItem::ClipTrigger, kSelectedLayerTarget, kSelectedColumnTarget));
    list.push_back(make("selected-clip/opacity", ControlKind::Continuous, ControlItem::ClipOpacity, kSelectedLayerTarget, kSelectedColumnTarget));
    list.push_back(make("selected-clip/speed", ControlKind::Continuous, ControlItem::ClipSpeed, kSelectedLayerTarget, kSelectedColumnTarget));
    for (int group = 0; group < kGroupCount; ++group) {
        const std::string prefix = "group/" + number(group + 1) + "/";
        list.push_back(make(prefix + "opacity", ControlKind::Continuous, ControlItem::GroupOpacity, -1, group));
        list.push_back(make(prefix + "bypass", ControlKind::Toggle, ControlItem::GroupBypass, -1, group));
        list.push_back(make(prefix + "solo", ControlKind::Toggle, ControlItem::GroupSolo, -1, group));
        list.push_back(make(prefix + "eject", ControlKind::Trigger, ControlItem::GroupEject, -1, group));
    }
    list.push_back(make("transport/play", ControlKind::Toggle, ControlItem::Playing));
    list.push_back(make("tempo/halve", ControlKind::Trigger, ControlItem::TempoHalve));
    list.push_back(make("tempo/double", ControlKind::Trigger, ControlItem::TempoDouble));
    list.push_back(make("tempo/nudge-down", ControlKind::Toggle, ControlItem::TempoNudgeDown));
    list.push_back(make("tempo/nudge-up", ControlKind::Toggle, ControlItem::TempoNudgeUp));
    list.push_back(make("mixer/to-center", ControlKind::Trigger, ControlItem::CrossfaderToCenter));
    list.push_back(make("column/random", ControlKind::Trigger, ControlItem::ColumnRandom));
    list.push_back(make("record/start", ControlKind::Trigger, ControlItem::RecordStart));
    list.push_back(make("record/stop", ControlKind::Trigger, ControlItem::RecordStop));
    list.push_back(make("record/toggle", ControlKind::Trigger, ControlItem::RecordToggle));
    list.push_back(make("stream/start", ControlKind::Trigger, ControlItem::StreamStart));
    list.push_back(make("stream/stop", ControlKind::Trigger, ControlItem::StreamStop));
    list.push_back(make("stream/toggle", ControlKind::Trigger, ControlItem::StreamToggle));
    list.push_back(make("output/freeze", ControlKind::Toggle, ControlItem::OutputFreeze, -1, 0));
    for (int output = 1; output <= kMaxOutputs; ++output) {
        list.push_back(make("output/" + number(output) + "/freeze", ControlKind::Toggle, ControlItem::OutputFreeze, -1, output));
    }
    list.push_back(make("timeline/play", ControlKind::Toggle, ControlItem::TimelinePlay));
    list.push_back(make("timeline/stop", ControlKind::Trigger, ControlItem::TimelineStop));
    list.push_back(make("timeline/next-cue", ControlKind::Trigger, ControlItem::TimelineNextCue));
    list.push_back(make("timeline/previous-cue", ControlKind::Trigger, ControlItem::TimelinePreviousCue));
    list.push_back(make("timeline/position", ControlKind::Continuous, ControlItem::TimelinePosition));
    list.push_back(make("light/master", ControlKind::Continuous, ControlItem::LightMaster));
    list.push_back(make("light/blackout", ControlKind::Toggle, ControlItem::LightBlackout));
    for (int layer = 0; layer < kLayerCount; ++layer) {
        const std::string prefix = "layer/" + number(layer + 1) + "/";
        addTransform(list, prefix + "transform/", ControlItem::LayerTransform, layer, 0);
        addTransform(list, prefix + "clip-transform/", ControlItem::ClipTransform, layer, kPlayingColumnTarget);
        addSource(list, prefix + "source/", layer, kPlayingColumnTarget);
    }
    addTransform(list, "selected/transform/", ControlItem::LayerTransform, kSelectedLayerTarget, 0);
    addTransform(list, "selected-clip/transform/", ControlItem::ClipTransform, kSelectedLayerTarget, kSelectedColumnTarget);
    addSource(list, "selected-clip/source/", kSelectedLayerTarget, kSelectedColumnTarget);
    for (int group = 0; group < kGroupCount; ++group) {
        addTransform(list, "group/" + number(group + 1) + "/transform/", ControlItem::GroupTransform, -1, group);
    }
    addTransform(list, "master/transform/", ControlItem::MasterTransform, -1, 0);
    for (int look = 0; look < static_cast<int>(kMaxLooks); ++look) {
        list.push_back(make("look/" + number(look + 1), ControlKind::Trigger, ControlItem::LookRecall, -1, look));
    }
    list.push_back(make("look/next", ControlKind::Trigger, ControlItem::LookNext));
    list.push_back(make("look/previous", ControlKind::Trigger, ControlItem::LookPrevious));
    list.push_back(make("look/blend", ControlKind::Continuous, ControlItem::LookBlend));
    for (int output = 0; output < kMaxOutputs; ++output) {
        for (int slice = 0; slice < kMaxSlices; ++slice) {
            list.push_back(make("output/" + number(output + 1) + "/slice/" + number(slice + 1), ControlKind::Toggle, ControlItem::SliceEnable, -1, output * kMaxSlices + slice));
        }
    }
    for (int venue = 0; venue < kVenueTargets; ++venue) {
        list.push_back(make("venue/" + number(venue + 1), ControlKind::Trigger, ControlItem::VenueRecall, -1, venue));
    }
    list.push_back(make("output/emergency", ControlKind::Toggle, ControlItem::EmergencyPicture));
    list.push_back(make("dj/next", ControlKind::Trigger, ControlItem::DjNext));
    list.push_back(make("dj/previous", ControlKind::Trigger, ControlItem::DjPrevious));
    list.push_back(make("deck/prepare", ControlKind::Toggle, ControlItem::DeckPrepare));
    list.push_back(make("deck/take", ControlKind::Trigger, ControlItem::DeckTake));
    return list;
}

float lerp(float low, float high, float t) {
    return low + (high - low) * t;
}

float logRange(float low, float high, float t) {
    return low * std::pow(high / low, t);
}

float unlerp(float low, float high, float value) {
    return std::clamp((value - low) / (high - low), 0.0f, 1.0f);
}

float unlog(float low, float high, float value) {
    return std::clamp(std::log(std::max(value, low) / low) / std::log(high / low), 0.0f, 1.0f);
}

}

std::string audioFxTargetId(int bus, AudioFxParam param) {
    const std::string strip = bus >= kAudioFxLayerBusBase ? "sound/layer/" + number(bus - kAudioFxLayerBusBase + 1) + "/" : (bus >= kAudioFxMasterBus ? std::string("sound/master/") : "sound/group/" + number(std::max(bus, 0) + 1) + "/");
    return strip + "fx/" + audioFxParamInfo(param).control;
}

const std::vector<ControlTarget>& controlTargets() {
    static const std::vector<ControlTarget> targets = buildTargets();
    return targets;
}

bool textControlValue(const ControlTarget& target, const std::string& text, float& value) {
    std::string t;
    for (char c : text) {
        if (c != ' ' && c != '\t') {
            t += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
    }
    if (t.empty() || t.size() > 32) {
        return false;
    }
    if (target.kind == ControlKind::Toggle || target.kind == ControlKind::Trigger) {
        if (t == "on" || t == "true" || t == "yes") {
            value = 1.0f;
            return true;
        }
        if (t == "off" || t == "false" || t == "no") {
            value = 0.0f;
            return true;
        }
    }
    std::string unit;
    while (!t.empty() && std::isalpha(static_cast<unsigned char>(t.back()))) {
        unit.insert(unit.begin(), t.back());
        t.pop_back();
    }
    if (!t.empty() && t.back() == '%') {
        unit = "%";
        t.pop_back();
    }
    if (t.empty()) {
        return false;
    }
    char* end = nullptr;
    const double number = std::strtod(t.c_str(), &end);
    if (end == nullptr || *end != '\0' || !std::isfinite(number)) {
        return false;
    }
    double result = number;
    if (unit == "%") {
        result = number / 100.0;
    } else if (unit == "s" || unit == "ms" || unit == "sec" || unit == "min") {
        if (target.item != ControlItem::LayerTransitionTime) {
            return false;
        }
        const double seconds = unit == "ms" ? number / 1000.0 : (unit == "min" ? number * 60.0 : number);
        result = seconds / static_cast<double>(kControlTransitionSeconds);
    } else if (!unit.empty()) {
        return false;
    }
    value = static_cast<float>(std::clamp(result, 0.0, 1.0));
    return true;
}

int controlTargetIndex(const std::string& id) {
    static const std::unordered_map<std::string, int> lookup = [] {
        std::unordered_map<std::string, int> map;
        const auto& list = controlTargets();
        for (size_t i = 0; i < list.size(); ++i) {
            map.emplace(list[i].id, static_cast<int>(i));
        }
        return map;
    }();
    auto it = lookup.find(id);
    return it == lookup.end() ? -1 : it->second;
}

int ControlRouter::currentColumn() const {
    if (lastColumn_ >= 0) {
        for (const Layer& layer : comp_.layers) {
            if (layer.activeColumn == lastColumn_) {
                return lastColumn_;
            }
        }
    }
    int lowest = -1;
    for (const Layer& layer : comp_.layers) {
        if (layer.activeColumn >= 0 && (lowest < 0 || layer.activeColumn < lowest)) {
            lowest = layer.activeColumn;
        }
    }
    return lowest >= 0 ? lowest : lastColumn_;
}

ControlRouter::ControlRouter(Composition& comp, ControlHost& host) : comp_(comp), host_(host) {}

AudioStrip& ControlRouter::stripFor(const ControlTarget& target) {
    const int strip = std::clamp(target.index, 0, kSoundStrips - 1);
    if (strip < kClipAudioLayers) {
        return comp_.audioMix.layers[static_cast<size_t>(strip)];
    }
    if (strip < kClipAudioLayers + kClipAudioGroups) {
        return comp_.audioMix.groups[static_cast<size_t>(strip - kClipAudioLayers)];
    }
    return comp_.audioMix.master;
}

const AudioStrip& ControlRouter::stripFor(const ControlTarget& target) const {
    const int strip = std::clamp(target.index, 0, kSoundStrips - 1);
    if (strip < kClipAudioLayers) {
        return comp_.audioMix.layers[static_cast<size_t>(strip)];
    }
    if (strip < kClipAudioLayers + kClipAudioGroups) {
        return comp_.audioMix.groups[static_cast<size_t>(strip - kClipAudioLayers)];
    }
    return comp_.audioMix.master;
}

AudioFxChainSettings& ControlRouter::fxChainFor(const ControlTarget& target) {
    return comp_.audioMix.fx.bus(std::clamp(target.index, 0, kAudioFxBuses - 1));
}

const AudioFxChainSettings& ControlRouter::fxChainFor(const ControlTarget& target) const {
    return comp_.audioMix.fx.bus(std::clamp(target.index, 0, kAudioFxBuses - 1));
}

ColorGrade& ControlRouter::gradeFor(const ControlTarget& target) {
    return target.layer >= 0 ? comp_.layers[static_cast<size_t>(target.layer)].grade : comp_.master.grade;
}

EffectSlot& ControlRouter::slotFor(const ControlTarget& target) {
    auto& slots = target.layer >= 0 ? comp_.layers[static_cast<size_t>(target.layer)].fx : comp_.master.fx;
    const size_t slot = static_cast<size_t>(std::clamp(target.slot, 0, kMaxEffectSlots - 1));
    if (slot >= slots.size()) {
        slots.resize(slot + 1);
    }
    return slots[slot];
}

const EffectSlot& ControlRouter::slotFor(const ControlTarget& target) const {
    static const EffectSlot none{};
    const auto& slots = target.layer >= 0 ? comp_.layers[static_cast<size_t>(target.layer)].fx : comp_.master.fx;
    const size_t slot = static_cast<size_t>(std::max(target.slot, 0));
    return slot < slots.size() ? slots[slot] : none;
}

const Transform* ControlRouter::transformFor(const ControlTarget& target) const {
    switch (target.item) {
    case ControlItem::LayerTransform:
        return &comp_.layers[static_cast<size_t>(target.layer)].transform;
    case ControlItem::ClipTransform: {
        const Layer& layer = comp_.layers[static_cast<size_t>(target.layer)];
        const bool loaded = target.index >= 0 && target.index < kColumnCount && layer.cells[static_cast<size_t>(target.index)] >= 0;
        return loaded ? &layer.clipTransform[static_cast<size_t>(target.index)] : nullptr;
    }
    case ControlItem::GroupTransform:
        return &comp_.groups[static_cast<size_t>(std::clamp(target.index, 0, kGroupCount - 1))].transform;
    case ControlItem::MasterTransform:
        return &comp_.master.transform;
    default:
        return nullptr;
    }
}

Transform* ControlRouter::transformFor(const ControlTarget& target) {
    return const_cast<Transform*>(static_cast<const ControlRouter&>(*this).transformFor(target));
}

ControlTarget ControlRouter::resolve(const ControlTarget& target) const {
    ControlTarget resolved = target;
    if (resolved.layer == kSelectedLayerTarget) {
        resolved.layer = std::clamp(host_.selectedLayer(), 0, kLayerCount - 1);
    }
    const bool clipItem = resolved.item == ControlItem::ClipTransform || resolved.item == ControlItem::SourceValue;
    if (resolved.index == kSelectedColumnTarget && (clipItem || resolved.item == ControlItem::ClipTrigger || resolved.item == ControlItem::ClipOpacity || resolved.item == ControlItem::ClipSpeed)) {
        resolved.index = std::clamp(host_.selectedColumn(), 0, kColumnCount - 1);
    }
    if (clipItem && resolved.index == kPlayingColumnTarget) {
        resolved.index = comp_.layers[static_cast<size_t>(resolved.layer)].activeColumn;
    }
    return resolved;
}

bool ControlRouter::pressHeld(int index, const ControlTarget& target, bool down) {
    if (!down) {
        holds_.erase(index);
        return false;
    }
    const bool stops = target.item == ControlItem::RecordStop || target.item == ControlItem::StreamStop || host_.liveValue(target.item, target.index) >= 0.5f;
    const auto found = holds_.find(index);
    if (found != holds_.end() && (!found->second.fired || found->second.seconds < kControlHoldSeconds)) {
        found->second.seconds = found->second.fired ? 0.0 : found->second.seconds;
        return false;
    }
    holds_[index] = {0.0, !stops};
    if (!stops) {
        fire(target);
    }
    return !stops;
}

void ControlRouter::advance(double dt) {
    const auto& targets = controlTargets();
    std::vector<int> due;
    for (auto& [index, hold] : holds_) {
        hold.seconds += std::max(dt, 0.0);
        if (!hold.fired && hold.seconds >= kControlHoldSeconds) {
            hold = {0.0, true};
            due.push_back(index);
        }
    }
    for (const int index : due) {
        fire(targets[static_cast<size_t>(index)]);
        if (observer_ != nullptr) {
            observer_->controlWritten(index, 1.0f);
        }
    }
}

bool ControlRouter::waiting(int index) const {
    const auto& targets = controlTargets();
    if (index < 0 || index >= static_cast<int>(targets.size())) {
        return false;
    }
    const auto held = holds_.find(index);
    if (held != holds_.end() && !held->second.fired) {
        return true;
    }
    const ControlTarget target = resolve(targets[static_cast<size_t>(index)]);
    return target.item == ControlItem::ClipTrigger && host_.clipWaiting(target.layer, target.index);
}

int ControlRouter::randomColumn() {
    std::vector<int> filled;
    const int current = currentColumn();
    for (int column = 0; column < std::clamp(comp_.columnCount, 1, kColumnCount); ++column) {
        const bool used = std::any_of(comp_.layers.begin(), comp_.layers.end(), [column](const Layer& layer) { return layer.cells[static_cast<size_t>(column)] >= 0; });
        if (used && column != current) {
            filled.push_back(column);
        }
    }
    if (filled.empty()) {
        return -1;
    }
    listSeed_ = listSeed_ * 1664525u + 1013904223u;
    return filled[(listSeed_ >> 8) % filled.size()];
}

int ControlRouter::subject(int index) const {
    const auto& targets = controlTargets();
    if (index < 0 || index >= static_cast<int>(targets.size())) {
        return 0;
    }
    const ControlTarget target = resolve(targets[static_cast<size_t>(index)]);
    int column = target.index;
    if (target.item == ControlItem::LoopSelect || target.item == ControlItem::Reverse) {
        column = comp_.layers[static_cast<size_t>(target.layer)].activeColumn;
    } else if (target.item != ControlItem::ClipTransform && target.item != ControlItem::SourceValue) {
        return 0;
    }
    if (column < 0 || column >= kColumnCount) {
        return -1;
    }
    return 1 + column + kColumnCount * (comp_.layers[static_cast<size_t>(target.layer)].cells[static_cast<size_t>(column)] + 1);
}

bool ControlRouter::centred(int index) const {
    const auto& targets = controlTargets();
    if (index < 0 || index >= static_cast<int>(targets.size())) {
        return false;
    }
    const ControlTarget target = resolve(targets[static_cast<size_t>(index)]);
    if (target.item == ControlItem::EffectParam) {
        return transformEffectPart(transformEffectKind(slotFor(target)), target.param) >= 0;
    }
    return transformTarget(target);
}

bool ControlRouter::set(int index, float value, bool edgeOnly, bool immediate) {
    const auto& targets = controlTargets();
    if (index < 0 || index >= static_cast<int>(targets.size())) {
        return false;
    }
    const ControlTarget target = resolve(targets[static_cast<size_t>(index)]);
    if (std::isnan(value)) {
        return false;
    }
    value = std::clamp(value, 0.0f, 1.0f);
    bool announce = true;
    switch (target.kind) {
    case ControlKind::Continuous:
        setContinuous(target, value);
        break;
    case ControlKind::Toggle:
        setToggle(target, value >= 0.5f);
        value = value >= 0.5f ? 1.0f : 0.0f;
        break;
    case ControlKind::Trigger: {
        if (controlNeedsHold(target) && !immediate) {
            announce = pressHeld(index, target, value >= 0.5f);
            break;
        }
        float& previous = previous_[index];
        const bool rising = previous < 0.5f;
        const bool falling = previous >= 0.5f && value < 0.5f;
        previous = value;
        announce = value >= 0.5f && (!edgeOnly || rising);
        if (announce) {
            fire(target);
        } else if (falling && target.item == ControlItem::ClipTrigger) {
            host_.releaseClip(target.layer, target.index);
        }
        break;
    }
    }
    if (announce && observer_ != nullptr) {
        observer_->controlWritten(index, value);
    }
    return true;
}

bool ControlRouter::loaded(int index) const {
    const auto& targets = controlTargets();
    if (index < 0 || index >= static_cast<int>(targets.size())) {
        return false;
    }
    const ControlTarget target = resolve(targets[static_cast<size_t>(index)]);
    if (target.item != ControlItem::ClipTrigger || target.layer < 0 || target.layer >= kLayerCount || target.index < 0 || target.index >= kColumnCount) {
        return true;
    }
    return comp_.layers[static_cast<size_t>(target.layer)].cells[static_cast<size_t>(target.index)] >= 0;
}

bool ControlRouter::state(int index) const {
    const auto& targets = controlTargets();
    if (index < 0 || index >= static_cast<int>(targets.size())) {
        return false;
    }
    const ControlTarget target = resolve(targets[static_cast<size_t>(index)]);
    switch (target.item) {
    case ControlItem::Blackout:
        return host_.blackout();
    case ControlItem::FeedbackFreeze:
        return host_.feedbackFrozen();
    case ControlItem::Bypass:
        return comp_.layers[static_cast<size_t>(target.layer)].bypass;
    case ControlItem::Solo:
        return comp_.layers[static_cast<size_t>(target.layer)].solo;
    case ControlItem::BusA:
        return comp_.layers[static_cast<size_t>(target.layer)].bus == MixBus::A;
    case ControlItem::BusB:
        return comp_.layers[static_cast<size_t>(target.layer)].bus == MixBus::B;
    case ControlItem::Reverse: {
        const Layer& layer = comp_.layers[static_cast<size_t>(target.layer)];
        return layer.activeColumn >= 0 && layer.playback[static_cast<size_t>(layer.activeColumn)].speed < 0.0f;
    }
    case ControlItem::AutopilotNext:
        return comp_.layers[static_cast<size_t>(target.layer)].autopilot.kind == FollowKind::Next;
    case ControlItem::AutopilotPrevious:
        return comp_.layers[static_cast<size_t>(target.layer)].autopilot.kind == FollowKind::Previous;
    case ControlItem::AutopilotRandom:
        return comp_.layers[static_cast<size_t>(target.layer)].autopilot.kind == FollowKind::Random;
    case ControlItem::EffectEnable:
        return slotFor(target).enabled;
    case ControlItem::SoundMute:
        return stripFor(target).mute;
    case ControlItem::SoundSolo:
        return stripFor(target).solo;
    case ControlItem::AudioFx:
        return audioFxParamValue(fxChainFor(target), static_cast<AudioFxParam>(target.param)) >= 0.5f;
    case ControlItem::GroupBypass:
        return comp_.groups[static_cast<size_t>(target.index)].bypass;
    case ControlItem::GroupSolo:
        return comp_.groups[static_cast<size_t>(target.index)].solo;
    case ControlItem::Playing:
    case ControlItem::TempoNudgeDown:
    case ControlItem::TempoNudgeUp:
    case ControlItem::OutputFreeze:
    case ControlItem::TimelinePlay:
    case ControlItem::LightBlackout:
    case ControlItem::SliceEnable:
    case ControlItem::EmergencyPicture:
    case ControlItem::DeckPrepare:
        return host_.liveValue(target.item, target.index) >= 0.5f;
    default:
        return false;
    }
}

bool ControlRouter::lit(int index) const {
    const auto& targets = controlTargets();
    if (index < 0 || index >= static_cast<int>(targets.size())) {
        return false;
    }
    const ControlTarget target = resolve(targets[static_cast<size_t>(index)]);
    switch (target.item) {
    case ControlItem::ClipTrigger: {
        const Layer& layer = comp_.layers[static_cast<size_t>(std::clamp(target.layer, 0, kLayerCount - 1))];
        const int column = std::clamp(target.index, 0, kColumnCount - 1);
        return layer.activeColumn == column && layer.cells[static_cast<size_t>(column)] >= 0;
    }
    case ControlItem::ColumnTrigger: {
        const int column = std::clamp(target.index, 0, kColumnCount - 1);
        for (const Layer& layer : comp_.layers) {
            if (layer.activeColumn == column && layer.cells[static_cast<size_t>(column)] >= 0) {
                return true;
            }
        }
        return false;
    }
    case ControlItem::DeckSelect:
        return comp_.activeDeck == target.index;
    case ControlItem::ControlPage:
        return target.index > 0 && host_.controlPage(target.slot == 1) == target.index;
    case ControlItem::RecordStart:
    case ControlItem::RecordStop:
    case ControlItem::RecordToggle:
    case ControlItem::StreamStart:
    case ControlItem::StreamStop:
    case ControlItem::StreamToggle:
    case ControlItem::DeckTake:
        return host_.liveValue(target.item, target.index) >= 0.5f;
    default:
        return target.kind == ControlKind::Toggle && state(index);
    }
}

float ControlRouter::value(int index) const {
    const auto& targets = controlTargets();
    if (index < 0 || index >= static_cast<int>(targets.size())) {
        return 0.0f;
    }
    const ControlTarget target = resolve(targets[static_cast<size_t>(index)]);
    if (target.kind == ControlKind::Trigger) {
        return 0.0f;
    }
    if (target.kind == ControlKind::Toggle) {
        return state(index) ? 1.0f : 0.0f;
    }
    const ColorGrade& grade = target.layer >= 0 ? comp_.layers[static_cast<size_t>(target.layer)].grade : comp_.master.grade;
    switch (target.item) {
    case ControlItem::Level:
        return std::clamp(comp_.master.level, 0.0f, 1.0f);
    case ControlItem::MasterMix:
        return std::clamp(comp_.master.mix, 0.0f, 1.0f);
    case ControlItem::LayerMix:
        return std::clamp(comp_.layers[static_cast<size_t>(target.layer)].mix, 0.0f, 1.0f);
    case ControlItem::ClipSelect:
        return std::clamp(static_cast<float>(std::max(comp_.layers[static_cast<size_t>(target.layer)].activeColumn, 0)) / 127.0f, 0.0f, 1.0f);
    case ControlItem::ColumnSelect:
        return std::clamp(static_cast<float>(std::max(columnMemory_, 0)) / 127.0f, 0.0f, 1.0f);
    case ControlItem::ClipOpacity:
        return std::clamp(comp_.layers[static_cast<size_t>(target.layer)].clipOpacity[static_cast<size_t>(std::clamp(target.index, 0, kColumnCount - 1))], 0.0f, 1.0f);
    case ControlItem::ClipSpeed:
        return unlog(0.1f, 4.0f, std::max(0.1f, std::fabs(comp_.layers[static_cast<size_t>(target.layer)].playback[static_cast<size_t>(std::clamp(target.index, 0, kColumnCount - 1))].speed)));
    case ControlItem::BlendSelect:
        return static_cast<float>(std::clamp(comp_.layers[static_cast<size_t>(target.layer)].blend, 0, BlendModeCount - 1)) / static_cast<float>(BlendModeCount - 1);
    case ControlItem::LoopSelect: {
        const Layer& layer = comp_.layers[static_cast<size_t>(target.layer)];
        const int loop = layer.activeColumn >= 0 ? static_cast<int>(layer.playback[static_cast<size_t>(layer.activeColumn)].loop) : 0;
        return static_cast<float>(loop) / static_cast<float>(kLoopModeCount - 1);
    }
    case ControlItem::LayerTransitionTime:
        return unlerp(0.0f, kControlTransitionSeconds, comp_.layers[static_cast<size_t>(target.layer)].transitionSeconds);
    case ControlItem::Crossfader:
        return std::clamp(comp_.crossfader.position, 0.0f, 1.0f);
    case ControlItem::Bpm:
        return unlerp(40.0f, 240.0f, comp_.bpm);
    case ControlItem::Hue:
        return unlerp(-0.5f, 0.5f, grade.hue);
    case ControlItem::Saturation:
        return unlerp(0.0f, 2.0f, grade.saturation);
    case ControlItem::Brightness:
        return unlerp(-0.5f, 0.5f, grade.brightness);
    case ControlItem::Contrast:
        return unlerp(0.5f, 2.0f, grade.contrast);
    case ControlItem::Opacity:
        return std::clamp(comp_.layers[static_cast<size_t>(target.layer)].opacity, 0.0f, 1.0f);
    case ControlItem::Speed:
        return unlog(0.1f, 4.0f, comp_.layers[static_cast<size_t>(target.layer)].speed);
    case ControlItem::Scale:
        return unlog(0.25f, 4.0f, comp_.layers[static_cast<size_t>(target.layer)].scale);
    case ControlItem::CameraOrbit:
        return unlerp(-180.0f, 180.0f, comp_.layers[static_cast<size_t>(target.layer)].cameraOrbit);
    case ControlItem::CameraTilt:
        return unlerp(-60.0f, 60.0f, comp_.layers[static_cast<size_t>(target.layer)].cameraTilt);
    case ControlItem::CameraFov:
        return unlerp(-30.0f, 30.0f, comp_.layers[static_cast<size_t>(target.layer)].cameraFov);
    case ControlItem::GlassRefraction:
        return unlerp(0.0f, kLayerGlassMax, comp_.layers[static_cast<size_t>(target.layer)].glassRefraction);
    case ControlItem::GlassDispersion:
        return unlerp(0.0f, kLayerGlassMax, comp_.layers[static_cast<size_t>(target.layer)].glassDispersion);
    case ControlItem::SceneLook: {
        const SceneLayerControl& control = sceneLayerControls()[static_cast<size_t>(target.index)];
        return unlerp(control.low, control.high, comp_.layers[static_cast<size_t>(target.layer)].sceneLook.*control.value);
    }
    case ControlItem::WorldX:
        return unlerp(-4.0f, 4.0f, comp_.layers[static_cast<size_t>(target.layer)].worldX);
    case ControlItem::WorldY:
        return unlerp(-4.0f, 4.0f, comp_.layers[static_cast<size_t>(target.layer)].worldY);
    case ControlItem::WorldZ:
        return unlerp(-4.0f, 4.0f, comp_.layers[static_cast<size_t>(target.layer)].worldZ);
    case ControlItem::WorldYaw:
        return unlerp(-180.0f, 180.0f, comp_.layers[static_cast<size_t>(target.layer)].worldYaw);
    case ControlItem::EffectOpacity:
        return std::clamp(slotFor(target).opacity, 0.0f, 1.0f);
    case ControlItem::EffectParam:
        return effectControl(slotFor(target), target.param);
    case ControlItem::LayerTransform:
    case ControlItem::ClipTransform:
    case ControlItem::GroupTransform:
    case ControlItem::MasterTransform: {
        const Transform* transform = transformFor(target);
        return transform != nullptr ? transformUnit(*transform, static_cast<TransformPart>(target.param)) : 0.5f;
    }
    case ControlItem::SourceValue: {
        const Layer& layer = comp_.layers[static_cast<size_t>(target.layer)];
        int component = 0;
        const ShaderParam* param = sourceParam(layer, target.index, target.param, component);
        return param != nullptr ? sourceUnit(*param, component, layer.playback[static_cast<size_t>(target.index)].values[static_cast<size_t>(target.param)]) : 0.0f;
    }
    case ControlItem::SoundLevel:
        return unlerp(kMinStripDb, kMaxStripDb, stripFor(target).gainDb);
    case ControlItem::AudioFx:
        return audioFxParamToUnit(static_cast<AudioFxParam>(target.param), audioFxParamValue(fxChainFor(target), static_cast<AudioFxParam>(target.param)));
    case ControlItem::Macro:
        return std::clamp(comp_.modulators.macros[static_cast<size_t>(std::clamp(target.index, 0, kMacroCount - 1))], 0.0f, 1.0f);
    case ControlItem::GroupOpacity:
        return std::clamp(comp_.groups[static_cast<size_t>(target.index)].opacity, 0.0f, 1.0f);
    case ControlItem::TimelinePosition:
    case ControlItem::LightMaster:
    case ControlItem::LookBlend:
        return std::clamp(host_.liveValue(target.item, target.index), 0.0f, 1.0f);
    default:
        return 0.0f;
    }
}

bool ControlRouter::toggle(int index) {
    const auto& targets = controlTargets();
    if (index < 0 || index >= static_cast<int>(targets.size()) || targets[static_cast<size_t>(index)].kind != ControlKind::Toggle) {
        return false;
    }
    return set(index, state(index) ? 0.0f : 1.0f, false);
}

void ControlRouter::setToggle(const ControlTarget& target, bool on) {
    switch (target.item) {
    case ControlItem::Reverse: {
        Layer& layer = comp_.layers[static_cast<size_t>(target.layer)];
        if (layer.activeColumn >= 0) {
            float& speed = layer.playback[static_cast<size_t>(layer.activeColumn)].speed;
            const float size = std::max(std::fabs(speed), 0.01f);
            speed = on ? -size : size;
        }
        break;
    }
    case ControlItem::Blackout:
        host_.setBlackout(on);
        break;
    case ControlItem::FeedbackFreeze:
        host_.setFeedbackFrozen(on);
        break;
    case ControlItem::Bypass:
        comp_.layers[static_cast<size_t>(target.layer)].bypass = on;
        break;
    case ControlItem::Solo:
        comp_.layers[static_cast<size_t>(target.layer)].solo = on;
        break;
    case ControlItem::BusA:
    case ControlItem::BusB: {
        Layer& layer = comp_.layers[static_cast<size_t>(target.layer)];
        const MixBus wanted = target.item == ControlItem::BusA ? MixBus::A : MixBus::B;
        if (on) {
            layer.bus = wanted;
        } else if (layer.bus == wanted) {
            layer.bus = MixBus::Neutral;
        }
        break;
    }
    case ControlItem::AutopilotNext:
    case ControlItem::AutopilotPrevious:
    case ControlItem::AutopilotRandom: {
        Layer& layer = comp_.layers[static_cast<size_t>(target.layer)];
        FollowKind wanted = FollowKind::Next;
        if (target.item == ControlItem::AutopilotPrevious) {
            wanted = FollowKind::Previous;
        } else if (target.item == ControlItem::AutopilotRandom) {
            wanted = FollowKind::Random;
        }
        if (on) {
            layer.autopilot.kind = wanted;
        } else if (layer.autopilot.kind == wanted) {
            layer.autopilot.kind = FollowKind::Hold;
        }
        break;
    }
    case ControlItem::EffectEnable:
        slotFor(target).enabled = on;
        break;
    case ControlItem::SoundMute:
        stripFor(target).mute = on;
        break;
    case ControlItem::SoundSolo:
        stripFor(target).solo = on;
        break;
    case ControlItem::AudioFx:
        setAudioFxParam(fxChainFor(target), static_cast<AudioFxParam>(target.param), on ? 1.0f : 0.0f);
        break;
    case ControlItem::GroupBypass:
        comp_.groups[static_cast<size_t>(target.index)].bypass = on;
        break;
    case ControlItem::GroupSolo:
        comp_.groups[static_cast<size_t>(target.index)].solo = on;
        break;
    case ControlItem::Playing:
    case ControlItem::TempoNudgeDown:
    case ControlItem::TempoNudgeUp:
    case ControlItem::OutputFreeze:
    case ControlItem::TimelinePlay:
    case ControlItem::LightBlackout:
    case ControlItem::SliceEnable:
    case ControlItem::EmergencyPicture:
    case ControlItem::DeckPrepare:
        host_.setLive(target.item, target.index, on ? 1.0f : 0.0f);
        break;
    default:
        break;
    }
}

void ControlRouter::setContinuous(const ControlTarget& target, float value) {
    switch (target.item) {
    case ControlItem::Level:
        comp_.master.level = value;
        break;
    case ControlItem::MasterMix:
        comp_.master.mix = value;
        break;
    case ControlItem::LayerMix:
        comp_.layers[static_cast<size_t>(target.layer)].mix = value;
        break;
    case ControlItem::ClipSelect: {
        const int column = std::clamp(static_cast<int>(std::lround(value * 127.0f)), 0, 127);
        const size_t key = static_cast<size_t>(std::clamp(target.layer, 0, kLayerCount - 1));
        if (column != selectMemory_[key] && column < std::clamp(comp_.columnCount, 1, kColumnCount)) {
            selectMemory_[key] = column;
            host_.triggerClip(target.layer, column);
        }
        break;
    }
    case ControlItem::ClipOpacity:
        comp_.layers[static_cast<size_t>(target.layer)].clipOpacity[static_cast<size_t>(std::clamp(target.index, 0, kColumnCount - 1))] = std::clamp(value, 0.0f, 1.0f);
        break;
    case ControlItem::ClipSpeed:
    {
        float& speed = comp_.layers[static_cast<size_t>(target.layer)].playback[static_cast<size_t>(std::clamp(target.index, 0, kColumnCount - 1))].speed;
        speed = std::copysign(logRange(0.1f, 4.0f, value), speed < 0.0f ? -1.0f : 1.0f);
    }
        break;
    case ControlItem::BlendSelect:
        comp_.layers[static_cast<size_t>(target.layer)].blend = std::clamp(static_cast<int>(std::lround(value * static_cast<float>(BlendModeCount - 1))), 0, BlendModeCount - 1);
        break;
    case ControlItem::LoopSelect: {
        Layer& layer = comp_.layers[static_cast<size_t>(target.layer)];
        if (layer.activeColumn >= 0) {
            layer.playback[static_cast<size_t>(layer.activeColumn)].loop = static_cast<LoopMode>(std::clamp(static_cast<int>(std::lround(value * static_cast<float>(kLoopModeCount - 1))), 0, kLoopModeCount - 1));
        }
        break;
    }
    case ControlItem::ColumnSelect: {
        const int column = std::clamp(static_cast<int>(std::lround(value * 127.0f)), 0, 127);
        if (column != columnMemory_ && column < std::clamp(comp_.columnCount, 1, kColumnCount)) {
            columnMemory_ = column;
            host_.triggerColumn(column);
        }
        break;
    }
    case ControlItem::LayerTransitionTime:
        comp_.layers[static_cast<size_t>(target.layer)].transitionSeconds = lerp(0.0f, kControlTransitionSeconds, value);
        break;
    case ControlItem::Crossfader:
        comp_.crossfader.position = std::clamp(value, 0.0f, 1.0f);
        break;
    case ControlItem::Bpm:
        comp_.bpm = lerp(40.0f, 240.0f, value);
        break;
    case ControlItem::Hue:
        gradeFor(target).hue = lerp(-0.5f, 0.5f, value);
        break;
    case ControlItem::Saturation:
        gradeFor(target).saturation = lerp(0.0f, 2.0f, value);
        break;
    case ControlItem::Brightness:
        gradeFor(target).brightness = lerp(-0.5f, 0.5f, value);
        break;
    case ControlItem::Contrast:
        gradeFor(target).contrast = lerp(0.5f, 2.0f, value);
        break;
    case ControlItem::Opacity:
        comp_.layers[static_cast<size_t>(target.layer)].opacity = value;
        break;
    case ControlItem::Speed:
        comp_.layers[static_cast<size_t>(target.layer)].speed = logRange(0.1f, 4.0f, value);
        break;
    case ControlItem::Scale:
        comp_.layers[static_cast<size_t>(target.layer)].scale = logRange(0.25f, 4.0f, value);
        break;
    case ControlItem::CameraOrbit:
        comp_.layers[static_cast<size_t>(target.layer)].cameraOrbit = lerp(-180.0f, 180.0f, value);
        break;
    case ControlItem::CameraTilt:
        comp_.layers[static_cast<size_t>(target.layer)].cameraTilt = lerp(-60.0f, 60.0f, value);
        break;
    case ControlItem::CameraFov:
        comp_.layers[static_cast<size_t>(target.layer)].cameraFov = lerp(-30.0f, 30.0f, value);
        break;
    case ControlItem::GlassRefraction:
        comp_.layers[static_cast<size_t>(target.layer)].glassRefraction = lerp(0.0f, kLayerGlassMax, value);
        break;
    case ControlItem::GlassDispersion:
        comp_.layers[static_cast<size_t>(target.layer)].glassDispersion = lerp(0.0f, kLayerGlassMax, value);
        break;
    case ControlItem::SceneLook: {
        const SceneLayerControl& control = sceneLayerControls()[static_cast<size_t>(target.index)];
        comp_.layers[static_cast<size_t>(target.layer)].sceneLook.*control.value = lerp(control.low, control.high, value);
        break;
    }
    case ControlItem::WorldX:
        comp_.layers[static_cast<size_t>(target.layer)].worldX = lerp(-4.0f, 4.0f, value);
        break;
    case ControlItem::WorldY:
        comp_.layers[static_cast<size_t>(target.layer)].worldY = lerp(-4.0f, 4.0f, value);
        break;
    case ControlItem::WorldZ:
        comp_.layers[static_cast<size_t>(target.layer)].worldZ = lerp(-4.0f, 4.0f, value);
        break;
    case ControlItem::WorldYaw:
        comp_.layers[static_cast<size_t>(target.layer)].worldYaw = lerp(-180.0f, 180.0f, value);
        break;
    case ControlItem::EffectOpacity:
        slotFor(target).opacity = value;
        break;
    case ControlItem::EffectParam:
        setEffectControl(slotFor(target), target.param, value);
        break;
    case ControlItem::LayerTransform:
    case ControlItem::ClipTransform:
    case ControlItem::GroupTransform:
    case ControlItem::MasterTransform:
        if (Transform* transform = transformFor(target)) {
            setTransformUnit(*transform, static_cast<TransformPart>(target.param), value);
        }
        break;
    case ControlItem::SourceValue: {
        Layer& layer = comp_.layers[static_cast<size_t>(target.layer)];
        int component = 0;
        if (const ShaderParam* param = sourceParam(layer, target.index, target.param, component)) {
            layer.playback[static_cast<size_t>(target.index)].values[static_cast<size_t>(target.param)] = sourceFromUnit(*param, component, value);
        }
        break;
    }
    case ControlItem::SoundLevel:
        stripFor(target).gainDb = value <= 0.0f ? kMinStripDb : lerp(kMinStripDb, kMaxStripDb, value);
        break;
    case ControlItem::AudioFx:
        setAudioFxParam(fxChainFor(target), static_cast<AudioFxParam>(target.param), audioFxParamFromUnit(static_cast<AudioFxParam>(target.param), value));
        break;
    case ControlItem::Macro:
        comp_.modulators.macros[static_cast<size_t>(std::clamp(target.index, 0, kMacroCount - 1))] = std::clamp(value, 0.0f, 1.0f);
        break;
    case ControlItem::GroupOpacity:
        comp_.groups[static_cast<size_t>(target.index)].opacity = value;
        break;
    case ControlItem::TimelinePosition:
    case ControlItem::LightMaster:
    case ControlItem::LookBlend:
        host_.setLive(target.item, target.index, value);
        break;
    default:
        break;
    }
}

void ControlRouter::fire(const ControlTarget& target) {
    switch (target.item) {
    case ControlItem::Tap:
        host_.tap();
        break;
    case ControlItem::Resync:
        host_.resync();
        break;
    case ControlItem::FeedbackReset:
        host_.resetFeedback();
        break;
    case ControlItem::CrossfaderToA:
        comp_.crossfader.position = 0.0f;
        break;
    case ControlItem::CrossfaderToB:
        comp_.crossfader.position = 1.0f;
        break;
    case ControlItem::ClipTrigger:
        host_.triggerClip(target.layer, target.index);
        break;
    case ControlItem::ColumnTrigger:
        host_.triggerColumn(target.index);
        lastColumn_ = target.index;
        break;
    case ControlItem::ColumnStop:
        for (int l = 0; l < kLayerCount; ++l) {
            if (comp_.layers[static_cast<size_t>(l)].activeColumn == target.index) {
                host_.clearLayer(l);
            }
        }
        break;
    case ControlItem::ColumnNext:
    case ControlItem::ColumnPrevious: {
        const int next = stepFilledColumn(comp_, currentColumn(), target.item == ControlItem::ColumnNext ? 1 : -1);
        if (next >= 0) {
            host_.triggerColumn(next);
            lastColumn_ = next;
        }
        break;
    }
    case ControlItem::CrossfaderToCenter:
        comp_.crossfader.position = 0.5f;
        break;
    case ControlItem::ColumnRandom: {
        const int column = randomColumn();
        if (column >= 0) {
            host_.triggerColumn(column);
            lastColumn_ = column;
        }
        break;
    }
    case ControlItem::GroupEject:
        for (int layer = 0; layer < kLayerCount; ++layer) {
            if (comp_.layers[static_cast<size_t>(layer)].group == target.index + 1) {
                host_.clearLayer(layer);
            }
        }
        break;
    case ControlItem::TempoHalve:
    case ControlItem::TempoDouble: {
        const float tempo = comp_.bpm * (target.item == ControlItem::TempoHalve ? 0.5f : 2.0f);
        if (tempo >= 40.0f && tempo <= 240.0f) {
            comp_.bpm = tempo;
        }
        break;
    }
    case ControlItem::RecordStart:
    case ControlItem::RecordStop:
    case ControlItem::RecordToggle:
    case ControlItem::StreamStart:
    case ControlItem::StreamStop:
    case ControlItem::StreamToggle:
    case ControlItem::TimelineStop:
    case ControlItem::TimelineNextCue:
    case ControlItem::TimelinePreviousCue:
    case ControlItem::LookRecall:
    case ControlItem::LookNext:
    case ControlItem::LookPrevious:
    case ControlItem::VenueRecall:
    case ControlItem::DjNext:
    case ControlItem::DjPrevious:
    case ControlItem::DeckTake:
        host_.setLive(target.item, target.index, 1.0f);
        break;
    case ControlItem::ClearLayer:
        host_.clearLayer(target.layer);
        break;
    case ControlItem::PreviousClip:
        host_.stepClip(target.layer, -1);
        break;
    case ControlItem::NextClip:
        host_.stepClip(target.layer, 1);
        break;
    case ControlItem::StopAll:
        for (int layer = 0; layer < kLayerCount; ++layer) {
            host_.clearLayer(layer);
        }
        break;
    case ControlItem::CuePoint:
        host_.jumpToCue(target.layer, target.index);
        break;
    case ControlItem::RandomJump:
        host_.jumpRandom(target.layer, target.index == 1);
        break;
    case ControlItem::Continue:
        host_.continueLayer(target.layer);
        break;
    case ControlItem::ControlPage:
        host_.changeControlPage(target.slot == 1, target.index);
        break;
    case ControlItem::BlendNext:
    case ControlItem::BlendPrevious:
    case ControlItem::BlendRandom: {
        int& blend = comp_.layers[static_cast<size_t>(target.layer)].blend;
        if (target.item == ControlItem::BlendRandom) {
            listSeed_ = listSeed_ * 1664525u + 1013904223u;
            const int pick = static_cast<int>((listSeed_ >> 8) % static_cast<std::uint32_t>(BlendModeCount - 1));
            blend = pick >= blend ? pick + 1 : pick;
        } else {
            const int step = target.item == ControlItem::BlendNext ? 1 : -1;
            blend = (std::clamp(blend, 0, BlendModeCount - 1) + step + BlendModeCount) % BlendModeCount;
        }
        break;
    }
    case ControlItem::LoopNext: {
        Layer& layer = comp_.layers[static_cast<size_t>(target.layer)];
        if (layer.activeColumn >= 0) {
            ClipPlayback& playback = layer.playback[static_cast<size_t>(layer.activeColumn)];
            playback.loop = static_cast<LoopMode>((static_cast<int>(playback.loop) + 1) % kLoopModeCount);
        }
        break;
    }
    case ControlItem::DeckSelect:
        if (target.index == comp_.activeDeck || comp_.deckUsed[static_cast<size_t>(target.index)]) {
            host_.switchDeck(target.index);
        } else {
            host_.setLive(target.item, target.index, 1.0f);
        }
        break;
    case ControlItem::DeckNext:
        host_.switchDeck(nextUsedDeck(comp_, comp_.activeDeck, 1));
        break;
    case ControlItem::DeckPrevious:
        host_.switchDeck(nextUsedDeck(comp_, comp_.activeDeck, -1));
        break;
    default:
        break;
    }
}

}
