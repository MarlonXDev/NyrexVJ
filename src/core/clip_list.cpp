#include "core/clip_list.hpp"

#include "core/generator_files.hpp"
#include "core/json_field.hpp"
#include "core/recovery.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <system_error>

namespace nvj::cliplist {

namespace {

using json = nlohmann::json;
namespace fs = std::filesystem;

float number(const json& node, const char* key, float fallback, float low, float high) {
    const auto it = node.find(key);
    if (it == node.end() || !it->is_number()) {
        return fallback;
    }
    const double value = it->get<double>();
    if (!std::isfinite(value)) {
        return fallback;
    }
    return std::clamp(static_cast<float>(value), low, high);
}

}

std::string toJson(const Doc& doc) {
    json node;
    node["format"] = kFormat;
    node["version"] = kVersion;
    node["mode"] = doc.mode == Mode::Stack ? "stack" : "sequence";
    json items = json::array();
    for (const Item& item : doc.items) {
        json entry{{"clip", item.clip}};
        if (doc.mode == Mode::Sequence) {
            entry["beats"] = item.beats;
        } else {
            entry["opacity"] = item.opacity;
            entry["blend"] = blendName(item.blend);
        }
        items.push_back(entry);
    }
    node["items"] = items;
    return node.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
}

bool fromJson(const std::string& text, Doc& doc, std::string& error) {
    if (text.size() > gen::kMaxDocBytes) {
        error = "The file is too large";
        return false;
    }
    const json node = json::parse(text, nullptr, false);
    if (!node.is_object() || field::text(node, "format") != kFormat) {
        error = "The file is damaged";
        return false;
    }
    const auto version = node.find("version");
    if (version == node.end() || !version->is_number_integer() || version->get<int>() < 1 || version->get<int>() > kVersion) {
        error = "This file was made by a newer version of NyrexVJ";
        return false;
    }
    Doc result;
    result.mode = field::text(node, "mode") == "stack" ? Mode::Stack : Mode::Sequence;
    const auto items = node.find("items");
    if (items != node.end() && items->is_array()) {
        for (const json& entry : *items) {
            if (!entry.is_object() || static_cast<int>(result.items.size()) >= kMaxItems) {
                continue;
            }
            Item item;
            const auto clip = entry.find("clip");
            if (clip == entry.end() || !clip->is_string() || clip->get<std::string>().empty() || clip->get<std::string>().size() > 200) {
                continue;
            }
            item.clip = clip->get<std::string>();
            item.beats = number(entry, "beats", 16.0f, 0.0f, kMaxItemBeats);
            item.opacity = number(entry, "opacity", 1.0f, 0.0f, 1.0f);
            const auto blend = entry.find("blend");
            if (blend != entry.end() && blend->is_string()) {
                const int mode = blendFromName(blend->get<std::string>());
                item.blend = mode >= 0 && mode < BlendModeCount ? mode : BlendNormal;
            }
            result.items.push_back(std::move(item));
        }
    }
    doc = std::move(result);
    return true;
}

std::string directory() {
    return gen::folderPath(kFolder).string();
}

fs::path pathOf(const std::string& name) {
    return gen::folderPath(kFolder) / (name + kExtension);
}

std::vector<std::string> list(Mode mode) {
    std::vector<std::string> out;
    for (const std::string& stem : gen::listStems(gen::folderPath(kFolder), kExtension)) {
        Doc doc;
        std::string error;
        if (load(stem, doc, error) && doc.mode == mode) {
            out.push_back(stem);
        }
    }
    return out;
}

bool save(const std::string& name, const Doc& doc, std::string& error) {
    if (!gen::nameIsUsable(name)) {
        error = "The name is not valid";
        return false;
    }
    if (doc.items.empty()) {
        error = "The list has no clips";
        return false;
    }
    std::error_code ec;
    fs::create_directories(gen::folderPath(kFolder), ec);
    if (!writeFileAtomic(pathOf(name), toJson(doc))) {
        error = "The file could not be saved";
        return false;
    }
    return true;
}

bool load(const std::string& name, Doc& doc, std::string& error) {
    if (!gen::nameIsUsable(name)) {
        error = "The name is not valid";
        return false;
    }
    std::string text;
    if (!gen::readLimited(pathOf(name), text, error)) {
        return false;
    }
    return fromJson(text, doc, error);
}

bool remove(const std::string& name) {
    if (!gen::nameIsUsable(name)) {
        return false;
    }
    std::error_code ec;
    return fs::remove(pathOf(name), ec) && !ec;
}

Pick pickSequence(const std::vector<double>& lengths, double elapsedBeats) {
    Pick pick;
    double total = 0.0;
    for (const double length : lengths) {
        total += std::max(length, 0.0);
    }
    if (!(total > 0.0) || !std::isfinite(elapsedBeats)) {
        if (!lengths.empty()) {
            pick.item = 0;
        }
        return pick;
    }
    double at = std::fmod(std::max(elapsedBeats, 0.0), total);
    for (size_t i = 0; i < lengths.size(); ++i) {
        const double length = std::max(lengths[i], 0.0);
        if (at < length || i + 1 == lengths.size()) {
            pick.item = static_cast<int>(i);
            pick.localBeats = std::min(at, length);
            pick.itemBeats = length;
            return pick;
        }
        at -= length;
    }
    return pick;
}

std::string clipName(Mode mode, const std::string& stem) {
    return std::string(mode == Mode::Stack ? "Stack: " : "Sequence: ") + stem;
}

}
