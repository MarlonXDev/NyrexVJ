#include "core/stage_json.hpp"
#include "core/utf.hpp"

#include <algorithm>

namespace nvj {

namespace {

nlohmann::json bindingToJson(const SourceBinding& binding) {
    nlohmann::json doc;
    doc["source"] = binding.source;
    doc["fixed"] = binding.fixed;
    doc["low"] = binding.low;
    doc["high"] = binding.high;
    doc["invert"] = binding.invert;
    return doc;
}

void bindingFromJson(const nlohmann::json& doc, SourceBinding& binding) {
    if (!doc.is_object()) {
        return;
    }
    auto integer = [&doc](const char* key, int& target) {
        auto it = doc.find(key);
        if (it != doc.end() && it->is_number_integer()) {
            target = it->get<int>();
        }
    };
    auto number = [&doc](const char* key, float& target) {
        auto it = doc.find(key);
        if (it != doc.end() && it->is_number()) {
            target = it->get<float>();
        }
    };
    integer("source", binding.source);
    number("fixed", binding.fixed);
    number("low", binding.low);
    number("high", binding.high);
    auto invert = doc.find("invert");
    if (invert != doc.end() && invert->is_boolean()) {
        binding.invert = invert->get<bool>();
    }
}

bool boolean(const nlohmann::json& doc, const char* key, bool& target) {
    auto it = doc.find(key);
    if (it != doc.end() && it->is_boolean()) {
        target = it->get<bool>();
        return true;
    }
    return false;
}

bool integer(const nlohmann::json& doc, const char* key, int& target) {
    auto it = doc.find(key);
    if (it != doc.end() && it->is_number_integer()) {
        target = it->get<int>();
        return true;
    }
    return false;
}

bool number(const nlohmann::json& doc, const char* key, float& target) {
    auto it = doc.find(key);
    if (it != doc.end() && it->is_number()) {
        target = it->get<float>();
        return true;
    }
    return false;
}

bool text(const nlohmann::json& doc, const char* key, std::string& target, size_t limit) {
    auto it = doc.find(key);
    if (it != doc.end() && it->is_string()) {
        target = utf::cut(it->get<std::string>(), limit);
        return true;
    }
    return false;
}

const char* const kFeedNames[] = {"own", "input", "merge"};
const char* const kInputNames[] = {"off", "artnet", "sacn"};

int named(const nlohmann::json& value, const char* const* names, int count, int fallback) {
    if (value.is_string()) {
        const std::string wanted = value.get<std::string>();
        for (int i = 0; i < count; ++i) {
            if (wanted == names[i]) {
                return i;
            }
        }
    }
    return fallback;
}

nlohmann::json inputToJson(const DmxInputConfig& input) {
    nlohmann::json doc;
    doc["kind"] = kInputNames[static_cast<int>(input.kind)];
    doc["artnetFirst"] = input.artnetFirst;
    doc["sacnFirst"] = input.sacnFirst;
    if (!input.sacnBind.empty()) {
        doc["sacnBind"] = input.sacnBind;
    }
    nlohmann::json feeds = nlohmann::json::array();
    for (const DmxFeed feed : input.feeds) {
        feeds.push_back(kFeedNames[static_cast<int>(feed)]);
    }
    doc["universes"] = feeds;
    if (!input.followers.empty()) {
        doc["lightChannels"] = input.followers;
    }
    doc["loss"] = input.loss == DmxLoss::Fade ? "fade" : "hold";
    doc["lossSeconds"] = input.lossSeconds;
    doc["fadeSeconds"] = input.fadeSeconds;
    doc["toOutputs"] = input.toOutputs;
    return doc;
}

void inputFromJson(const nlohmann::json& doc, DmxInputConfig& input) {
    if (!doc.is_object()) {
        return;
    }
    const auto kind = doc.find("kind");
    if (kind != doc.end()) {
        input.kind = static_cast<DmxInputKind>(named(*kind, kInputNames, 3, 0));
    }
    integer(doc, "artnetFirst", input.artnetFirst);
    integer(doc, "sacnFirst", input.sacnFirst);
    text(doc, "sacnBind", input.sacnBind, 64);
    const auto feeds = doc.find("universes");
    if (feeds != doc.end() && feeds->is_array()) {
        for (size_t i = 0; i < feeds->size() && i < input.feeds.size(); ++i) {
            input.feeds[i] = static_cast<DmxFeed>(named((*feeds)[i], kFeedNames, 3, static_cast<int>(DmxFeed::Merge)));
        }
    }
    text(doc, "lightChannels", input.followers, kMaxFollowerText);
    std::string loss;
    if (text(doc, "loss", loss, 8)) {
        input.loss = loss == "fade" ? DmxLoss::Fade : DmxLoss::Hold;
    }
    number(doc, "lossSeconds", input.lossSeconds);
    number(doc, "fadeSeconds", input.fadeSeconds);
    boolean(doc, "toOutputs", input.toOutputs);
}

bool blackoutLightWithoutKey(const DmxConfig& config) {
    return config.lanes.empty() && !config.artnetEnabled && !config.sacnEnabled && !config.stripEnabled;
}

}

nlohmann::json dmxToJson(const DmxConfig& config) {
    nlohmann::json doc;
    doc["artnetEnabled"] = config.artnetEnabled;
    doc["artnetHost"] = config.artnetHost;
    if (!config.artnetBind.empty()) {
        doc["artnetBind"] = config.artnetBind;
    }
    if (!config.sacnBind.empty()) {
        doc["sacnBind"] = config.sacnBind;
    }
    doc["artnetPort"] = config.artnetPort;
    doc["artnetNet"] = config.artnetNet;
    doc["artnetFirstUniverse"] = config.artnetFirstUniverse;
    doc["artnetRate"] = config.artnetRate;
    doc["stripEnabled"] = config.stripEnabled;
    doc["stripAtTop"] = config.stripAtTop;
    doc["stripPadUniverses"] = config.stripPadUniverses;
    if (config.stripSide != StripSide::None) {
        doc["stripSide"] = config.stripSide == StripSide::Left ? "left" : "right";
    }
    if (config.stripSize != StripSize::Full) {
        doc["stripSize"] = static_cast<int>(config.stripSize);
    }
    if (config.stripOffset > 0.0f) {
        doc["stripOffset"] = config.stripOffset;
    }
    if (config.stripRgb) {
        doc["stripRgb"] = true;
    }
    if (config.lightLevel != 1.0f) {
        doc["lightLevel"] = config.lightLevel;
    }
    if (config.blackoutLight != blackoutLightWithoutKey(config)) {
        doc["blackoutLight"] = config.blackoutLight;
    }
    if (config.input != DmxInputConfig{}) {
        doc["input"] = inputToJson(config.input);
    }
    if (config.stripOutput != 0) {
        doc["stripOutput"] = config.stripOutput;
    }
    if (config.artSync) {
        doc["artSync"] = true;
    }
    if (config.sacnEnabled) {
        doc["sacnEnabled"] = true;
    }
    if (!config.sacnMulticast) {
        doc["sacnMulticast"] = false;
    }
    if (config.sacnHost != "127.0.0.1") {
        doc["sacnHost"] = config.sacnHost;
    }
    if (config.sacnFirstUniverse != 1) {
        doc["sacnFirstUniverse"] = config.sacnFirstUniverse;
    }
    if (config.sacnPriority != 100) {
        doc["sacnPriority"] = config.sacnPriority;
    }
    nlohmann::json lanes = nlohmann::json::array();
    for (const DmxLane& lane : config.lanes) {
        nlohmann::json entry = bindingToJson(lane.binding);
        entry["name"] = lane.name;
        entry["universe"] = lane.universe;
        entry["channel"] = lane.channel;
        entry["fine"] = lane.fine;
        if (!lane.followsLight) {
            entry["light"] = false;
        }
        lanes.push_back(entry);
    }
    doc["lanes"] = lanes;
    return doc;
}

void dmxFromJson(const nlohmann::json& doc, DmxConfig& config) {
    config = DmxConfig{};
    if (!doc.is_object()) {
        return;
    }
    boolean(doc, "artnetEnabled", config.artnetEnabled);
    text(doc, "artnetHost", config.artnetHost, 64);
    text(doc, "artnetBind", config.artnetBind, 64);
    text(doc, "sacnBind", config.sacnBind, 64);
    integer(doc, "artnetPort", config.artnetPort);
    integer(doc, "artnetNet", config.artnetNet);
    integer(doc, "artnetFirstUniverse", config.artnetFirstUniverse);
    integer(doc, "artnetRate", config.artnetRate);
    boolean(doc, "stripEnabled", config.stripEnabled);
    boolean(doc, "stripAtTop", config.stripAtTop);
    config.stripPadUniverses = false;
    boolean(doc, "stripPadUniverses", config.stripPadUniverses);
    std::string side;
    if (text(doc, "stripSide", side, 8)) {
        config.stripSide = side == "left" ? StripSide::Left : (side == "right" ? StripSide::Right : StripSide::None);
    }
    int size = 0;
    if (integer(doc, "stripSize", size)) {
        config.stripSize = static_cast<StripSize>(std::clamp(size, 0, 2));
    }
    number(doc, "stripOffset", config.stripOffset);
    boolean(doc, "stripRgb", config.stripRgb);
    number(doc, "lightLevel", config.lightLevel);
    const auto input = doc.find("input");
    if (input != doc.end()) {
        inputFromJson(*input, config.input);
    }
    integer(doc, "stripOutput", config.stripOutput);
    boolean(doc, "artSync", config.artSync);
    boolean(doc, "sacnEnabled", config.sacnEnabled);
    boolean(doc, "sacnMulticast", config.sacnMulticast);
    text(doc, "sacnHost", config.sacnHost, 64);
    integer(doc, "sacnFirstUniverse", config.sacnFirstUniverse);
    integer(doc, "sacnPriority", config.sacnPriority);
    auto lanes = doc.find("lanes");
    if (lanes != doc.end() && lanes->is_array()) {
        for (const nlohmann::json& entry : *lanes) {
            if (config.lanes.size() >= kMaxDmxLanes || !entry.is_object()) {
                continue;
            }
            DmxLane lane;
            text(entry, "name", lane.name, 48);
            integer(entry, "universe", lane.universe);
            integer(entry, "channel", lane.channel);
            boolean(entry, "fine", lane.fine);
            boolean(entry, "light", lane.followsLight);
            bindingFromJson(entry, lane.binding);
            config.lanes.push_back(lane);
        }
    }
    if (!boolean(doc, "blackoutLight", config.blackoutLight)) {
        config.blackoutLight = blackoutLightWithoutKey(config);
    }
    normalizeDmx(config);
}

nlohmann::json vrchatToJson(const VrchatConfig& config) {
    nlohmann::json doc;
    doc["enabled"] = config.enabled;
    doc["host"] = config.host;
    doc["port"] = config.port;
    doc["rate"] = config.rate;
    nlohmann::json params = nlohmann::json::array();
    for (const VrchatParam& param : config.params) {
        nlohmann::json entry = bindingToJson(param.binding);
        entry["name"] = param.name;
        entry["type"] = static_cast<int>(param.type);
        params.push_back(entry);
    }
    doc["params"] = params;
    if (config.chat) {
        doc["chat"] = true;
    }
    if (config.chatText != kDefaultVrchatChat) {
        doc["chatText"] = config.chatText;
    }
    return doc;
}

void vrchatFromJson(const nlohmann::json& doc, VrchatConfig& config) {
    config = VrchatConfig{};
    if (!doc.is_object()) {
        return;
    }
    boolean(doc, "enabled", config.enabled);
    text(doc, "host", config.host, 64);
    integer(doc, "port", config.port);
    integer(doc, "rate", config.rate);
    boolean(doc, "chat", config.chat);
    text(doc, "chatText", config.chatText, kMaxVrchatChat);
    auto params = doc.find("params");
    if (params != doc.end() && params->is_array()) {
        for (const nlohmann::json& entry : *params) {
            if (config.params.size() >= kMaxVrchatParams * 2 || !entry.is_object()) {
                continue;
            }
            VrchatParam param;
            text(entry, "name", param.name, 64);
            int type = 0;
            integer(entry, "type", type);
            param.type = static_cast<VrchatType>(std::clamp(type, 0, 2));
            bindingFromJson(entry, param.binding);
            config.params.push_back(param);
        }
    }
    normalizeVrchat(config);
}

}
