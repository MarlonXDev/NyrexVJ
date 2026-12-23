#include "core/video_transition.hpp"

#include "core/generator_files.hpp"
#include "core/recovery.hpp"
#include "core/utf.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <system_error>

namespace nvj::videotrans {

namespace {

using json = nlohmann::json;

constexpr size_t kMaxClipName = 260;

float number(const json& node, const char* key, float fallback, float low, float high) {
    const auto found = node.find(key);
    if (found == node.end() || !found->is_number()) {
        return fallback;
    }
    const double value = found->get<double>();
    return std::isfinite(value) ? std::clamp(static_cast<float>(value), low, high) : fallback;
}

bool flag(const json& node, const char* key, bool fallback) {
    const auto found = node.find(key);
    return found != node.end() && found->is_boolean() ? found->get<bool>() : fallback;
}

std::string word(const json& node, const char* key) {
    const auto found = node.find(key);
    return found != node.end() && found->is_string() ? found->get<std::string>() : std::string();
}

float smooth(float low, float high, float x) {
    if (high <= low) {
        return x < low ? 0.0f : 1.0f;
    }
    const float t = std::clamp((x - low) / (high - low), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

const char* const kFitNames[] = {"none", "fit", "fill", "stretch"};

}

void clampDoc(Doc& doc) {
    utf::clamp(doc.clip, kMaxClipName);
    const auto within = [](float value, float low, float high, float fallback) { return std::isfinite(value) ? std::clamp(value, low, high) : fallback; };
    doc.cut = within(doc.cut, 0.0f, 1.0f, 0.5f);
    doc.softCut = within(doc.softCut, 0.0f, kMaxSoftCut, 0.0f);
    doc.edge = within(doc.edge, 0.0f, 0.5f, 0.08f);
    doc.soundDb = within(doc.soundDb, kMinSoundDb, kMaxSoundDb, 0.0f);
}

std::string toJson(const Doc& source) {
    Doc doc = source;
    clampDoc(doc);
    json node{{"format", kFormat}, {"version", kVersion}, {"kind", doc.kind == Kind::Matte ? "matte" : "stinger"}, {"clip", doc.clip}};
    if (doc.kind == Kind::Stinger) {
        node["cut"] = doc.cut;
        node["softCut"] = doc.softCut;
        node["blackIsClear"] = doc.blackIsClear;
    } else {
        node["reveal"] = doc.reveal == Reveal::Picture ? "picture" : "brightness";
        node["edge"] = doc.edge;
        node["invert"] = doc.invert;
    }
    node["fit"] = kFitNames[std::clamp(static_cast<int>(doc.fit), 0, 3)];
    node["ownLength"] = doc.ownLength;
    node["sound"] = doc.sound;
    node["soundDb"] = doc.soundDb;
    return node.dump(2, ' ', false, json::error_handler_t::replace);
}

bool fromJson(const std::string& text, Doc& doc, std::string& error) {
    if (text.size() > gen::kMaxDocBytes) {
        error = "The file is too large";
        return false;
    }
    const json node = json::parse(text, nullptr, false);
    if (!node.is_object() || word(node, "format") != kFormat) {
        error = "This file is not a transition";
        return false;
    }
    const auto version = node.find("version");
    if (version == node.end() || !version->is_number_integer() || version->get<long long>() < 1) {
        error = "This file is not a transition";
        return false;
    }
    if (version->get<long long>() > kVersion) {
        error = "This file was made by a newer version of NyrexVJ";
        return false;
    }
    Doc result;
    result.kind = word(node, "kind") == "matte" ? Kind::Matte : Kind::Stinger;
    result.clip = word(node, "clip");
    if (result.clip.empty() || result.clip.find('\0') != std::string::npos) {
        error = "This file is not a transition";
        return false;
    }
    result.cut = number(node, "cut", result.cut, 0.0f, 1.0f);
    result.softCut = number(node, "softCut", result.softCut, 0.0f, kMaxSoftCut);
    result.blackIsClear = flag(node, "blackIsClear", false);
    result.reveal = word(node, "reveal") == "picture" ? Reveal::Picture : Reveal::Brightness;
    result.edge = number(node, "edge", result.edge, 0.0f, 0.5f);
    result.invert = flag(node, "invert", false);
    const std::string fit = word(node, "fit");
    for (int i = 0; i < 4; ++i) {
        if (fit == kFitNames[i]) {
            result.fit = static_cast<FitMode>(i);
        }
    }
    result.ownLength = flag(node, "ownLength", true);
    result.sound = flag(node, "sound", false);
    result.soundDb = number(node, "soundDb", 0.0f, kMinSoundDb, kMaxSoundDb);
    clampDoc(result);
    doc = result;
    return true;
}

double lengthOf(const Doc& doc, double clipSeconds, double wantedSeconds) {
    const bool own = doc.ownLength && std::isfinite(clipSeconds) && clipSeconds > 0.0;
    const double seconds = own ? clipSeconds : wantedSeconds;
    return std::isfinite(seconds) ? std::clamp(seconds, kMinLength, kMaxLength) : kMinLength;
}

double playSpeed(const Doc& doc, double clipSeconds, double wantedSeconds) {
    if (!std::isfinite(clipSeconds) || clipSeconds <= 0.0) {
        return 1.0;
    }
    return std::clamp(clipSeconds / lengthOf(doc, clipSeconds, wantedSeconds), 0.1, 10.0);
}

float shareOfNew(const Doc& doc, float progress) {
    const float p = std::clamp(progress, 0.0f, 1.0f);
    if (doc.softCut <= 0.0f) {
        return p < doc.cut || p <= 0.0f ? 0.0f : 1.0f;
    }
    const float low = std::max(doc.cut - doc.softCut * 0.5f, 0.0f);
    const float high = std::min(doc.cut + doc.softCut * 0.5f, 1.0f);
    return p <= low ? 0.0f : (p >= high ? 1.0f : smooth(low, high, p));
}

float matteShare(const Doc& doc, float brightness, float progress) {
    const float p = std::clamp(progress, 0.0f, 1.0f);
    if (p <= 0.0f || p >= 1.0f) {
        return p <= 0.0f ? 0.0f : 1.0f;
    }
    const float light = doc.invert ? 1.0f - brightness : brightness;
    if (doc.reveal == Reveal::Picture) {
        return std::clamp(light, 0.0f, 1.0f);
    }
    const float order = 1.0f - std::clamp(light, 0.0f, 1.0f);
    const float edge = std::max(doc.edge, 0.002f);
    const float threshold = p * (1.0f + 2.0f * edge) - edge;
    return smooth(order - edge, order + edge, threshold);
}

bool saveDoc(const std::filesystem::path& folder, const std::string& name, const Doc& doc, std::string& error) {
    if (!gen::nameIsUsable(name)) {
        error = "The name is not valid";
        return false;
    }
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    if (!writeFileAtomic(folder / utf::toPath(name + kExtension), toJson(doc))) {
        error = "The file could not be saved";
        return false;
    }
    return true;
}

}
