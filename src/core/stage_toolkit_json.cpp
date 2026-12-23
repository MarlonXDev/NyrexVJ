#include "core/stage_toolkit.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

using Json = nlohmann::json;

bool readInt(const Json& item, const char* key, int low, int high, int& out) {
    const auto it = item.find(key);
    if (it == item.end()) {
        return true;
    }
    if (!it->is_number_integer()) {
        return false;
    }
    const long long value = it->get<long long>();
    if (value < low || value > high) {
        return false;
    }
    out = static_cast<int>(value);
    return true;
}

bool readUnit(const Json& item, const char* key, float& out) {
    const auto it = item.find(key);
    if (it == item.end()) {
        return true;
    }
    if (!it->is_number()) {
        return false;
    }
    const double value = it->get<double>();
    if (!std::isfinite(value) || value < 0.0 || value > 1.0) {
        return false;
    }
    out = static_cast<float>(value);
    return true;
}

bool readBool(const Json& item, const char* key, bool& out) {
    const auto it = item.find(key);
    if (it == item.end()) {
        return true;
    }
    if (!it->is_boolean()) {
        return false;
    }
    out = it->get<bool>();
    return true;
}

bool readText(const Json& item, const char* key, size_t limit, std::string& out) {
    const auto it = item.find(key);
    if (it == item.end()) {
        return true;
    }
    if (!it->is_string()) {
        return false;
    }
    const std::string value = it->get<std::string>();
    if (value.size() > limit) {
        return false;
    }
    out = value;
    return true;
}

Json bindingJson(const SourceBinding& binding) {
    Json doc;
    doc["source"] = binding.source;
    doc["fixed"] = binding.fixed;
    doc["low"] = binding.low;
    doc["high"] = binding.high;
    doc["invert"] = binding.invert;
    return doc;
}

bool readBinding(const Json& item, SourceBinding& binding) {
    return readInt(item, "source", 0, stageSourceCount() - 1, binding.source) && readUnit(item, "fixed", binding.fixed) && readUnit(item, "low", binding.low) && readUnit(item, "high", binding.high) && readBool(item, "invert", binding.invert);
}

bool readDmx(const Json& doc, bool targets, DmxConfig& dmx) {
    if (!doc.is_object()) {
        return false;
    }
    if (!readInt(doc, "net", 0, 127, dmx.artnetNet) || !readInt(doc, "firstUniverse", 0, 255, dmx.artnetFirstUniverse) || !readInt(doc, "rate", 1, 44, dmx.artnetRate) || !readBool(doc, "stripAtTop", dmx.stripAtTop) || !readBool(doc, "stripPadUniverses", dmx.stripPadUniverses)) {
        return false;
    }
    int side = 0;
    int size = 0;
    if (!readInt(doc, "stripSide", 0, 2, side) || !readInt(doc, "stripSize", 0, 2, size) || !readUnit(doc, "stripOffset", dmx.stripOffset) || !readBool(doc, "stripRgb", dmx.stripRgb)) {
        return false;
    }
    dmx.stripSide = static_cast<StripSide>(side);
    dmx.stripSize = static_cast<StripSize>(size);
    if (targets) {
        if (!readText(doc, "host", 64, dmx.artnetHost) || !validStageHost(dmx.artnetHost) || !readInt(doc, "port", 1, 65535, dmx.artnetPort)) {
            return false;
        }
    }
    const auto lanes = doc.find("lanes");
    if (lanes != doc.end()) {
        if (!lanes->is_array() || lanes->size() > kMaxDmxLanes) {
            return false;
        }
        for (const Json& entry : *lanes) {
            if (!entry.is_object()) {
                return false;
            }
            DmxLane lane;
            if (!readText(entry, "name", 48, lane.name) || !readInt(entry, "universe", 1, kDmxUniverses, lane.universe) || !readInt(entry, "channel", 1, kDmxChannels, lane.channel) || !readBool(entry, "fine", lane.fine) || !readBool(entry, "light", lane.followsLight) || !readBinding(entry, lane.binding)) {
                return false;
            }
            dmx.lanes.push_back(lane);
        }
    }
    return true;
}

bool readVrchat(const Json& doc, bool targets, VrchatConfig& vrchat) {
    if (!doc.is_object()) {
        return false;
    }
    if (!readInt(doc, "rate", 1, 60, vrchat.rate)) {
        return false;
    }
    if (targets) {
        if (!readText(doc, "host", 64, vrchat.host) || !validStageHost(vrchat.host) || !readInt(doc, "port", 1, 65535, vrchat.port)) {
            return false;
        }
    }
    const auto params = doc.find("params");
    if (params != doc.end()) {
        if (!params->is_array() || params->size() > kMaxVrchatParams) {
            return false;
        }
        for (const Json& entry : *params) {
            if (!entry.is_object()) {
                return false;
            }
            VrchatParam param;
            int type = 0;
            if (!readText(entry, "name", 64, param.name) || !validVrchatName(param.name) || !readInt(entry, "type", 0, 2, type) || !readBinding(entry, param.binding)) {
                return false;
            }
            param.type = static_cast<VrchatType>(type);
            const bool duplicate = std::any_of(vrchat.params.begin(), vrchat.params.end(), [&param](const VrchatParam& other) { return other.name == param.name; });
            if (duplicate) {
                return false;
            }
            vrchat.params.push_back(param);
        }
    }
    return true;
}

}

Json stageProfileToJson(const StageProfile& input) {
    StageProfile profile = input;
    normalizeStageProfile(profile);
    Json doc;
    doc["name"] = profile.name;
    doc["note"] = profile.note;
    doc["targets"] = profile.targets;
    Json dmx;
    dmx["net"] = profile.dmx.artnetNet;
    dmx["firstUniverse"] = profile.dmx.artnetFirstUniverse;
    dmx["rate"] = profile.dmx.artnetRate;
    dmx["stripAtTop"] = profile.dmx.stripAtTop;
    dmx["stripPadUniverses"] = profile.dmx.stripPadUniverses;
    if (profile.dmx.stripSide != StripSide::None) {
        dmx["stripSide"] = static_cast<int>(profile.dmx.stripSide);
    }
    if (profile.dmx.stripSize != StripSize::Full) {
        dmx["stripSize"] = static_cast<int>(profile.dmx.stripSize);
    }
    if (profile.dmx.stripOffset > 0.0f) {
        dmx["stripOffset"] = profile.dmx.stripOffset;
    }
    if (profile.dmx.stripRgb) {
        dmx["stripRgb"] = true;
    }
    if (profile.targets) {
        dmx["host"] = profile.dmx.artnetHost;
        dmx["port"] = profile.dmx.artnetPort;
    }
    Json lanes = Json::array();
    for (const DmxLane& lane : profile.dmx.lanes) {
        Json entry = bindingJson(lane.binding);
        entry["name"] = lane.name;
        entry["universe"] = lane.universe;
        entry["channel"] = lane.channel;
        entry["fine"] = lane.fine;
        if (!lane.followsLight) {
            entry["light"] = false;
        }
        lanes.push_back(entry);
    }
    dmx["lanes"] = lanes;
    doc["dmx"] = dmx;
    Json vrchat;
    vrchat["rate"] = profile.vrchat.rate;
    if (profile.targets) {
        vrchat["host"] = profile.vrchat.host;
        vrchat["port"] = profile.vrchat.port;
    }
    Json params = Json::array();
    for (const VrchatParam& param : profile.vrchat.params) {
        Json entry = bindingJson(param.binding);
        entry["name"] = param.name;
        entry["type"] = static_cast<int>(param.type);
        params.push_back(entry);
    }
    vrchat["params"] = params;
    doc["vrchat"] = vrchat;
    return doc;
}

bool stageProfileFromJson(const Json& doc, StageProfile& profile) {
    if (!doc.is_object()) {
        return false;
    }
    StageProfile parsed;
    parsed.name.clear();
    if (!readText(doc, "name", kStageProfileNameMax, parsed.name) || cleanStageProfileName(parsed.name).empty() || cleanStageProfileName(parsed.name) != parsed.name) {
        return false;
    }
    if (!readText(doc, "note", kStageProfileNoteMax, parsed.note) || !readBool(doc, "targets", parsed.targets)) {
        return false;
    }
    const auto dmx = doc.find("dmx");
    if (dmx != doc.end() && !readDmx(*dmx, parsed.targets, parsed.dmx)) {
        return false;
    }
    const auto vrchat = doc.find("vrchat");
    if (vrchat != doc.end() && !readVrchat(*vrchat, parsed.targets, parsed.vrchat)) {
        return false;
    }
    normalizeStageProfile(parsed);
    profile = parsed;
    return true;
}

std::string stageProfilesToJson(const StageProfileSet& set) {
    Json doc;
    doc["format"] = kStageProfilesFormat;
    doc["version"] = kStageProfileVersion;
    Json list = Json::array();
    for (const StageProfile& profile : set.profiles) {
        list.push_back(stageProfileToJson(profile));
    }
    doc["profiles"] = list;
    return doc.dump(1, ' ', false, nlohmann::json::error_handler_t::replace);
}

bool stageProfilesFromJson(const std::string& text, StageProfileSet& set) {
    if (text.size() > kStageProfilesFileMax) {
        return false;
    }
    const Json doc = Json::parse(text, nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) {
        return false;
    }
    const auto format = doc.find("format");
    const auto version = doc.find("version");
    if (format == doc.end() || !format->is_string() || format->get<std::string>() != kStageProfilesFormat || version == doc.end() || !version->is_number_integer() || version->get<long long>() != kStageProfileVersion) {
        return false;
    }
    const auto list = doc.find("profiles");
    if (list == doc.end() || !list->is_array() || list->size() > static_cast<size_t>(kStageProfileMax)) {
        return false;
    }
    StageProfileSet parsed;
    for (const Json& entry : *list) {
        StageProfile profile;
        if (!stageProfileFromJson(entry, profile) || parsed.find(profile.name) >= 0) {
            return false;
        }
        parsed.profiles.push_back(profile);
    }
    set = parsed;
    return true;
}

std::string stageProfileExport(const StageProfile& profile) {
    Json doc;
    doc["format"] = kStageProfileFormat;
    doc["version"] = kStageProfileVersion;
    doc["profile"] = stageProfileToJson(profile);
    return doc.dump(1, ' ', false, nlohmann::json::error_handler_t::replace);
}

bool stageProfileImport(const std::string& text, StageProfile& profile) {
    if (text.size() > kStageProfileOneMax) {
        return false;
    }
    const Json doc = Json::parse(text, nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) {
        return false;
    }
    const auto format = doc.find("format");
    const auto version = doc.find("version");
    if (format == doc.end() || !format->is_string() || format->get<std::string>() != kStageProfileFormat || version == doc.end() || !version->is_number_integer() || version->get<long long>() != kStageProfileVersion) {
        return false;
    }
    const auto item = doc.find("profile");
    if (item == doc.end()) {
        return false;
    }
    return stageProfileFromJson(*item, profile);
}

}
