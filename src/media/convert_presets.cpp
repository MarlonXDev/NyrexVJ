#include "media/convert_presets.hpp"
#include "core/utf.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <map>

namespace nvj::convertpreset {

namespace {

std::string cleanName(std::string text) {
    std::string out;
    for (const char c : text) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 0x20 || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') {
            continue;
        }
        out.push_back(c);
    }
    while (!out.empty() && (out.back() == ' ' || out.back() == '.')) {
        out.pop_back();
    }
    return utf::cut(out, 120);
}

void replaceAll(std::string& text, const std::string& from, const std::string& to) {
    size_t at = 0;
    while ((at = text.find(from, at)) != std::string::npos) {
        text.replace(at, from.size(), to);
        at += to.size();
    }
}

bool isImageExtension(std::string extension) {
    std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return extension == ".png" || extension == ".jpg" || extension == ".jpeg" || extension == ".tif" || extension == ".tiff" || extension == ".bmp" || extension == ".exr" || extension == ".tga" || extension == ".dpx";
}

}

std::string presetsToJson(const std::vector<Preset>& presets) {
    nlohmann::json list = nlohmann::json::array();
    for (const Preset& p : presets) {
        list.push_back({{"name", p.name}, {"size", p.size}, {"width", p.width}, {"height", p.height}, {"fit", p.fit}, {"format", p.format}, {"trimIn", p.trimIn}, {"trimOut", p.trimOut}, {"folderMode", static_cast<int>(p.folderMode)}, {"folder", p.folder}, {"pattern", p.pattern}, {"sequenceFps", p.sequenceFps}});
    }
    return nlohmann::json{{"format", "nyrexvj-convert-presets"}, {"version", 1}, {"presets", list}}.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
}

std::vector<Preset> presetsFromJson(const std::string& text) {
    std::vector<Preset> out;
    const nlohmann::json doc = nlohmann::json::parse(text, nullptr, false);
    if (!doc.is_object() || !doc.contains("presets") || !doc["presets"].is_array()) {
        return out;
    }
    for (const nlohmann::json& item : doc["presets"]) {
        if (!item.is_object() || !item.contains("name") || !item["name"].is_string()) {
            continue;
        }
        Preset p;
        p.name = cleanName(item["name"].get<std::string>());
        if (p.name.empty()) {
            continue;
        }
        const auto number = [&item](const char* key, double fallback, double low, double high) {
            if (!item.contains(key) || !item[key].is_number()) {
                return fallback;
            }
            const double v = item[key].get<double>();
            return std::isfinite(v) ? std::clamp(v, low, high) : fallback;
        };
        p.size = static_cast<int>(number("size", 0, 0, 4));
        p.width = static_cast<int>(number("width", 1920, 16, 8192));
        p.height = static_cast<int>(number("height", 1080, 16, 8192));
        p.fit = static_cast<int>(number("fit", 0, 0, 2));
        p.format = static_cast<int>(number("format", 0, 0, 3));
        p.trimIn = static_cast<float>(number("trimIn", 0, 0, 36000));
        p.trimOut = static_cast<float>(number("trimOut", 0, 0, 36000));
        p.folderMode = static_cast<FolderMode>(static_cast<int>(number("folderMode", 0, 0, 2)));
        p.sequenceFps = static_cast<float>(number("sequenceFps", 25, 1, 240));
        if (item.contains("folder") && item["folder"].is_string()) {
            p.folder = utf::cut(item["folder"].get<std::string>(), 1024);
        }
        if (item.contains("pattern") && item["pattern"].is_string()) {
            p.pattern = utf::cut(item["pattern"].get<std::string>(), 120);
        }
        out.push_back(p);
        if (out.size() >= 64) {
            break;
        }
    }
    return out;
}

std::string outputName(const std::string& pattern, const std::string& sourceStem, const std::string& presetName, int width, int height) {
    std::string name = pattern.empty() ? std::string("{name}_hap") : pattern;
    replaceAll(name, "{name}", sourceStem);
    replaceAll(name, "{preset}", presetName.empty() ? std::string("HAP") : presetName);
    replaceAll(name, "{size}", width > 0 && height > 0 ? std::to_string(width) + "x" + std::to_string(height) : std::string("original"));
    name = cleanName(name);
    return name.empty() ? cleanName(sourceStem) + "_hap" : name;
}

std::string targetPath(const Preset& preset, const std::string& source) {
    namespace fs = std::filesystem;
    const fs::path path = fs::u8path(source);
    const bool sequence = source.find('%') != std::string::npos;
    std::u8string stemText = sequence ? path.parent_path().filename().u8string() : path.stem().u8string();
    const std::string stem(stemText.begin(), stemText.end());
    fs::path folder = path.parent_path();
    if (sequence) {
        folder = folder.parent_path();
    }
    if (preset.folderMode == FolderMode::Fixed && !preset.folder.empty()) {
        folder = fs::u8path(preset.folder);
    } else if (preset.folderMode == FolderMode::PresetSubfolder) {
        const std::string sub = cleanName(preset.name.empty() ? std::string("HAP") : preset.name);
        folder = folder / fs::u8path(sub.empty() ? std::string("HAP") : sub);
    }
    const bool sized = preset.size != 0;
    const std::string name = outputName(preset.pattern, stem, preset.name, sized ? preset.width : 0, sized ? preset.height : 0);
    const std::u8string out = (folder / fs::u8path(name + ".mov")).u8string();
    return std::string(out.begin(), out.end());
}

bool findImageSequence(const std::vector<std::string>& fileNames, Sequence& out) {
    struct Run {
        std::string prefix;
        std::string extension;
        size_t digits = 0;
        std::vector<int> numbers;
    };
    std::map<std::string, Run> runs;
    for (const std::string& file : fileNames) {
        const size_t dot = file.find_last_of('.');
        if (dot == std::string::npos || !isImageExtension(file.substr(dot))) {
            continue;
        }
        size_t end = dot;
        size_t start = end;
        while (start > 0 && std::isdigit(static_cast<unsigned char>(file[start - 1]))) {
            --start;
        }
        if (start == end || end - start > 9) {
            continue;
        }
        const std::string prefix = file.substr(0, start);
        const std::string extension = file.substr(dot);
        const std::string key = prefix + "|" + std::to_string(end - start) + "|" + extension;
        Run& run = runs[key];
        run.prefix = prefix;
        run.extension = extension;
        run.digits = end - start;
        run.numbers.push_back(std::stoi(file.substr(start, end - start)));
    }
    const Run* best = nullptr;
    for (const auto& item : runs) {
        if (item.second.numbers.size() >= 2 && (best == nullptr || item.second.numbers.size() > best->numbers.size())) {
            best = &item.second;
        }
    }
    if (best == nullptr) {
        return false;
    }
    std::vector<int> numbers = best->numbers;
    std::sort(numbers.begin(), numbers.end());
    out.first = numbers.front();
    out.count = static_cast<int>(numbers.size());
    std::string escaped;
    for (const char c : best->prefix) {
        escaped += c;
        if (c == '%') {
            escaped += '%';
        }
    }
    out.pattern = escaped + "%0" + std::to_string(best->digits) + "d" + best->extension;
    out.name = best->prefix;
    while (!out.name.empty() && (out.name.back() == '_' || out.name.back() == '-' || out.name.back() == '.' || out.name.back() == ' ')) {
        out.name.pop_back();
    }
    return true;
}

}
