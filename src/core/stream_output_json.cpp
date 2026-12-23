#include "core/stream_output_json.hpp"

#include <nlohmann/json.hpp>

#include <cstdlib>

namespace nvj {
namespace streamout {

namespace {

std::string text(const nlohmann::json& doc, const char* key, const std::string& fallback) {
    const auto it = doc.find(key);
    return it != doc.end() && it->is_string() ? it->get<std::string>() : fallback;
}

int number(const nlohmann::json& doc, const char* key, int fallback) {
    const auto it = doc.find(key);
    if (it == doc.end() || !it->is_number()) {
        return fallback;
    }
    const double value = it->get<double>();
    return value >= -1.0e9 && value <= 1.0e9 ? static_cast<int>(value) : fallback;
}

bool flag(const nlohmann::json& doc, const char* key, bool fallback) {
    const auto it = doc.find(key);
    return it != doc.end() && it->is_boolean() ? it->get<bool>() : fallback;
}

std::string savedUrl(const std::map<std::string, std::string>& saved, size_t index) {
    const auto it = saved.find(streamsecrets::outputSlot(static_cast<int>(index)));
    return it == saved.end() ? std::string() : it->second;
}

}

void collectSecrets(const Settings& clean, std::map<std::string, std::string>& addresses, std::map<int, std::string>& keys) {
    for (size_t i = 0; i < clean.targets.size(); ++i) {
        addresses[streamsecrets::outputSlot(static_cast<int>(i))] = clean.targets[i].url;
        keys[static_cast<int>(i)] = clean.targets[i].key;
    }
}

nlohmann::json settingsToJson(const Settings& clean, const std::map<std::string, std::string>& savedAddresses) {
    const Settings plain;
    nlohmann::json doc = {{"url", savedUrl(savedAddresses, 0)}, {"profile", clean.profile}, {"codec", clean.codec}, {"width", clean.width}, {"height", clean.height}, {"fps", clean.fps}, {"quality", clean.quality}};
    bool list = clean.targets.size() > 1;
    for (const TargetEntry& entry : clean.targets) {
        list = list || !entry.on || !entry.name.empty();
    }
    if (list) {
        nlohmann::json targets = nlohmann::json::array();
        for (size_t i = 0; i < clean.targets.size(); ++i) {
            nlohmann::json item = {{"url", savedUrl(savedAddresses, i)}, {"on", clean.targets[i].on}};
            if (!clean.targets[i].name.empty()) {
                item["name"] = clean.targets[i].name;
            }
            targets.push_back(item);
        }
        doc["targets"] = targets;
    }
    if (!clean.service.empty()) {
        doc["service"] = clean.service;
    }
    if (!clean.from.empty()) {
        doc["from"] = clean.from;
    }
    if (clean.mainProfile) {
        doc["h264Main"] = true;
    }
    if (clean.fullRange) {
        doc["fullRange"] = true;
    }
    if (clean.rateMode != plain.rateMode) {
        doc["rateMode"] = clean.rateMode;
    }
    if (clean.bitrate != plain.bitrate) {
        doc["bitrate"] = clean.bitrate;
    }
    if (clean.keyframeMillis != plain.keyframeMillis) {
        doc["keyframeMs"] = clean.keyframeMillis;
    }
    if (!clean.sound.empty()) {
        doc["sound"] = clean.sound;
    }
    if (clean.soundBitrate != plain.soundBitrate) {
        doc["soundBitrate"] = clean.soundBitrate;
    }
    if (clean.soundOffsetMs != plain.soundOffsetMs) {
        doc["soundOffsetMs"] = clean.soundOffsetMs;
    }
    return doc;
}

Settings settingsFromJson(const nlohmann::json& doc, const streamsecrets::Store& store) {
    Settings loaded;
    if (!doc.is_object()) {
        return loaded;
    }
    const auto add = [&](const std::string& savedAddress, const std::string& name, bool on) {
        const int index = static_cast<int>(loaded.targets.size());
        TargetEntry entry;
        entry.name = name;
        entry.on = on;
        entry.url = savedAddress.size() > stream::kMaxUrlBytes ? std::string() : streamsecrets::restore(store, streamsecrets::outputSlot(index), savedAddress);
        entry.key = streamsecrets::restoreKey(store, index, savedAddress);
        if (!entry.url.empty() && !stream::parseOutputUrl(entry.url).ok) {
            entry.url.clear();
            entry.key.clear();
        }
        loaded.targets.push_back(entry);
    };
    const auto targets = doc.find("targets");
    if (targets != doc.end() && targets->is_array()) {
        for (const nlohmann::json& item : *targets) {
            if (loaded.targets.size() >= static_cast<size_t>(kMaxTargets)) {
                break;
            }
            if (item.is_object()) {
                add(text(item, "url", std::string()), text(item, "name", std::string()), flag(item, "on", true));
            }
        }
    } else {
        const std::string url = text(doc, "url", std::string());
        if (!url.empty()) {
            add(url, std::string(), true);
        }
    }
    loaded.service = text(doc, "service", loaded.service);
    loaded.from = text(doc, "from", loaded.from);
    loaded.profile = number(doc, "profile", loaded.profile);
    loaded.codec = text(doc, "codec", loaded.codec);
    loaded.mainProfile = flag(doc, "h264Main", loaded.mainProfile);
    loaded.fullRange = flag(doc, "fullRange", loaded.fullRange);
    loaded.width = number(doc, "width", loaded.width);
    loaded.height = number(doc, "height", loaded.height);
    loaded.fps = number(doc, "fps", loaded.fps);
    loaded.rateMode = number(doc, "rateMode", loaded.rateMode);
    loaded.bitrate = number(doc, "bitrate", loaded.bitrate);
    loaded.quality = number(doc, "quality", loaded.quality);
    loaded.keyframeMillis = number(doc, "keyframeMs", loaded.keyframeMillis);
    loaded.sound = text(doc, "sound", loaded.sound);
    loaded.soundBitrate = number(doc, "soundBitrate", loaded.soundBitrate);
    loaded.soundOffsetMs = number(doc, "soundOffsetMs", loaded.soundOffsetMs);
    return normalize(loaded);
}

}
}
