#include "core/effect_presets.hpp"

#include "core/recovery.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <system_error>

namespace nvj::effectpresets {

namespace {

constexpr const char* kExtension = ".nyxfxp";

bool safeChar(unsigned char c) {
    return c >= 0x80 || std::isalnum(c) || c == ' ' || c == '-' || c == '_' || c == '.' || c == '(' || c == ')' || c == '+';
}

std::filesystem::path presetPath(const std::filesystem::path& root, const std::string& effectName, const std::string& presetName) {
    return root / folderName(effectName) / (presetName + kExtension);
}

}

std::string folderName(const std::string& effectName) {
    std::string out;
    for (unsigned char c : effectName) {
        out.push_back(safeChar(c) && c != '.' ? static_cast<char>(c) : '_');
    }
    while (!out.empty() && (out.back() == ' ' || out.back() == '_')) {
        out.pop_back();
    }
    if (out.empty()) {
        out = "effect";
    }
    if (out.size() > 64) {
        out.resize(64);
    }
    return out;
}

bool validName(const std::string& name) {
    if (name.empty() || name.size() > kMaxPresetName || name.front() == ' ' || name.back() == ' ' || name.front() == '.') {
        return false;
    }
    for (unsigned char c : name) {
        if (!safeChar(c)) {
            return false;
        }
    }
    std::string upper = name;
    std::transform(upper.begin(), upper.end(), upper.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    for (const char* reserved : {"CON", "PRN", "AUX", "NUL", "COM1", "LPT1"}) {
        if (upper == reserved) {
            return false;
        }
    }
    return true;
}

std::vector<std::string> list(const std::filesystem::path& root, const std::string& effectName) {
    std::vector<std::string> names;
    std::error_code ec;
    const std::filesystem::path folder = root / folderName(effectName);
    if (!std::filesystem::is_directory(folder, ec)) {
        return names;
    }
    for (const auto& entry : std::filesystem::directory_iterator(folder, ec)) {
        if (names.size() >= kMaxPresets) {
            break;
        }
        if (entry.is_regular_file(ec) && entry.path().extension() == kExtension) {
            names.push_back(entry.path().stem().string());
        }
    }
    std::sort(names.begin(), names.end());
    return names;
}

bool save(const std::filesystem::path& root, const std::string& effectName, const std::string& presetName, const std::string& text, std::string& error) {
    if (!validName(presetName)) {
        error = "Use up to 40 letters, numbers, spaces, - or _ for the name";
        return false;
    }
    if (text.empty() || text.size() > kMaxPresetBytes) {
        error = "There is nothing to save";
        return false;
    }
    std::error_code ec;
    std::filesystem::create_directories(root / folderName(effectName), ec);
    if (!writeFileAtomic(presetPath(root, effectName, presetName), text)) {
        error = "The preset could not be saved";
        return false;
    }
    return true;
}

bool load(const std::filesystem::path& root, const std::string& effectName, const std::string& presetName, std::string& text) {
    if (!validName(presetName)) {
        return false;
    }
    const std::filesystem::path file = presetPath(root, effectName, presetName);
    std::error_code ec;
    const auto size = std::filesystem::file_size(file, ec);
    if (ec || size == 0 || size > kMaxPresetBytes) {
        return false;
    }
    std::ifstream stream(file, std::ios::binary);
    std::stringstream buffer;
    buffer << stream.rdbuf();
    text = buffer.str();
    return !text.empty();
}

bool remove(const std::filesystem::path& root, const std::string& effectName, const std::string& presetName) {
    if (!validName(presetName)) {
        return false;
    }
    std::error_code ec;
    return std::filesystem::remove(presetPath(root, effectName, presetName), ec);
}

}
