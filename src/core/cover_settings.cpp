#include "core/cover_settings.hpp"

#include "core/utf.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>

namespace nvj {

std::string coverSettingsToText(const CoverSettings& settings) {
    nlohmann::json doc;
    doc["clip"] = settings.clip;
    doc["color"] = {settings.color[0], settings.color[1], settings.color[2]};
    doc["fade"] = settings.fade;
    doc["byItself"] = settings.byItself;
    doc["afterSeconds"] = settings.afterSeconds;
    doc["stillFade"] = settings.stillFade;
    doc["inRecording"] = settings.inRecording;
    return doc.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

CoverSettings coverSettingsFromText(const std::string& text) {
    CoverSettings settings;
    const nlohmann::json doc = nlohmann::json::parse(text, nullptr, false);
    if (!doc.is_object()) {
        return settings;
    }
    const auto number = [&doc](const char* key, float fallback, float low, float high) {
        const auto found = doc.find(key);
        if (found == doc.end() || !found->is_number() || !std::isfinite(found->get<double>())) {
            return fallback;
        }
        return static_cast<float>(std::clamp(found->get<double>(), static_cast<double>(low), static_cast<double>(high)));
    };
    const auto flag = [&doc](const char* key, bool fallback) {
        const auto found = doc.find(key);
        return found != doc.end() && found->is_boolean() ? found->get<bool>() : fallback;
    };
    const auto clip = doc.find("clip");
    if (clip != doc.end() && clip->is_string()) {
        settings.clip = utf::cut(clip->get<std::string>(), kMaxCoverClipName);
    }
    const auto color = doc.find("color");
    if (color != doc.end() && color->is_array() && color->size() == settings.color.size()) {
        for (size_t i = 0; i < settings.color.size(); ++i) {
            settings.color[i] = (*color)[i].is_number() ? static_cast<float>(std::clamp((*color)[i].get<double>(), 0.0, 1.0)) : 0.0f;
        }
    }
    settings.fade = number("fade", settings.fade, 0.0f, kMaxCoverFade);
    settings.byItself = flag("byItself", settings.byItself);
    settings.afterSeconds = number("afterSeconds", settings.afterSeconds, kMinCoverWait, kMaxCoverWait);
    settings.stillFade = number("stillFade", settings.stillFade, 0.0f, kMaxCoverFade);
    settings.inRecording = flag("inRecording", settings.inRecording);
    return settings;
}

}
