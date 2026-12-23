#include "core/remote_input.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

constexpr const char* kKindNames[] = {"off", "osc", "body"};
constexpr const char* kValueNames[] = {"height", "side", "depth", "speed"};

int indexOf(const nlohmann::json& entry, const char* key, const char* const* names, int count) {
    const auto it = entry.find(key);
    if (it != entry.end() && it->is_string()) {
        const std::string wanted = it->get<std::string>();
        for (int i = 0; i < count; ++i) {
            if (wanted == names[i]) {
                return i;
            }
        }
    }
    return 0;
}

void readText(const nlohmann::json& entry, const char* key, std::string& out) {
    const auto it = entry.find(key);
    if (it != entry.end() && it->is_string() && it->get<std::string>().size() <= kMaxRemoteText) {
        out = it->get<std::string>();
    }
}

void readNumber(const nlohmann::json& entry, const char* key, float low, float high, float& out) {
    const auto it = entry.find(key);
    if (it != entry.end() && it->is_number() && std::isfinite(it->get<float>())) {
        out = std::clamp(it->get<float>(), low, high);
    }
}

}

float remoteUnit(const RemoteInput& input, float raw) {
    const float span = input.high - input.low;
    if (!std::isfinite(raw) || std::fabs(span) < 1e-6f) {
        return 0.0f;
    }
    return std::clamp((raw - input.low) / span, 0.0f, 1.0f);
}

nlohmann::json remoteInputsToJson(const RemoteInputConfig& config) {
    nlohmann::json doc;
    doc["motion"] = config.motion;
    doc["motionPort"] = config.motionPort;
    doc["motionRemote"] = config.motionRemote;
    nlohmann::json list = nlohmann::json::array();
    for (const RemoteInput& input : config.inputs) {
        nlohmann::json entry;
        entry["kind"] = kKindNames[static_cast<int>(input.kind)];
        if (input != RemoteInput{}) {
            entry["address"] = input.address;
            entry["argument"] = input.argument;
            entry["point"] = input.point;
            entry["value"] = kValueNames[static_cast<int>(input.value)];
            entry["low"] = input.low;
            entry["high"] = input.high;
            entry["smooth"] = input.smooth;
            entry["target"] = input.target;
        }
        list.push_back(entry);
    }
    doc["inputs"] = list;
    return doc;
}

void remoteInputsFromJson(const nlohmann::json& doc, RemoteInputConfig& config) {
    config = RemoteInputConfig{};
    if (!doc.is_object()) {
        return;
    }
    const auto flag = [&doc](const char* key, bool& out) {
        const auto it = doc.find(key);
        if (it != doc.end() && it->is_boolean()) {
            out = it->get<bool>();
        }
    };
    flag("motion", config.motion);
    flag("motionRemote", config.motionRemote);
    const auto port = doc.find("motionPort");
    if (port != doc.end() && port->is_number_integer()) {
        config.motionPort = std::clamp(port->get<int>(), 1, 65535);
    }
    const auto list = doc.find("inputs");
    if (list == doc.end() || !list->is_array()) {
        return;
    }
    for (size_t i = 0; i < list->size() && i < config.inputs.size(); ++i) {
        const nlohmann::json& entry = (*list)[i];
        if (!entry.is_object()) {
            continue;
        }
        RemoteInput& input = config.inputs[i];
        input.kind = static_cast<RemoteKind>(indexOf(entry, "kind", kKindNames, 3));
        input.value = static_cast<BodyValue>(indexOf(entry, "value", kValueNames, kBodyValueCount));
        readText(entry, "address", input.address);
        readText(entry, "point", input.point);
        readText(entry, "target", input.target);
        readNumber(entry, "low", -100000.0f, 100000.0f, input.low);
        readNumber(entry, "high", -100000.0f, 100000.0f, input.high);
        readNumber(entry, "smooth", 0.0f, kMaxRemoteSmooth, input.smooth);
        const auto argument = entry.find("argument");
        if (argument != entry.end() && argument->is_number_integer()) {
            input.argument = std::clamp(argument->get<int>(), 0, 31);
        }
    }
}

}
