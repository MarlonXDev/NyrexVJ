#include "core/record_name.hpp"

#include "core/utf.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <string_view>

namespace nvj {

namespace {

bool joins(char c) {
    return c == '_' || c == '-' || c == ' ' || c == '.' || c == ',';
}

std::string numbers(const char* format, int a, int b, int c) {
    char text[48];
    std::snprintf(text, sizeof(text), format, a, b, c);
    return text;
}

void trimJoins(std::string& text) {
    while (!text.empty() && joins(text.back())) {
        text.pop_back();
    }
}

bool reservedOnWindows(const std::string& name) {
    static const std::string_view kReserved[] = {"con", "prn", "aux", "nul", "com1", "com2", "com3", "com4", "com5", "com6", "com7", "com8", "com9", "lpt1", "lpt2", "lpt3", "lpt4", "lpt5", "lpt6", "lpt7", "lpt8", "lpt9"};
    std::string stem = name.substr(0, name.find('.'));
    std::transform(stem.begin(), stem.end(), stem.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return std::find(std::begin(kReserved), std::end(kReserved), stem) != std::end(kReserved);
}

}

std::string safeFileName(const std::string& text, size_t maxBytes) {
    static constexpr std::string_view kForbidden = "<>:\"/\\|?*";
    std::string name;
    for (const char c : utf::repaired(text)) {
        const unsigned char byte = static_cast<unsigned char>(c);
        const bool bad = byte < 0x20 || byte == 0x7F || kForbidden.find(c) != std::string_view::npos;
        if (bad && (name.empty() || name.back() == ' ')) {
            continue;
        }
        name += bad ? ' ' : c;
    }
    name = utf::cut(name, maxBytes);
    while (!name.empty() && (name.back() == ' ' || name.back() == '.')) {
        name.pop_back();
    }
    const size_t first = name.find_first_not_of(' ');
    name = first == std::string::npos ? std::string() : name.substr(first);
    return reservedOnWindows(name) ? "_" + name : name;
}

std::string recordNameFromPattern(const std::string& pattern, const RecordNameParts& parts, const std::string& extension) {
    const std::string wanted = pattern.empty() ? std::string(kDefaultRecordName) : utf::cut(pattern, kMaxRecordNamePattern);
    std::string name;
    size_t at = 0;
    while (at < wanted.size()) {
        const size_t close = wanted[at] == '{' ? wanted.find('}', at) : std::string::npos;
        if (close == std::string::npos) {
            name += wanted[at++];
            continue;
        }
        const std::string token = wanted.substr(at + 1, close - at - 1);
        std::string value;
        bool known = true;
        if (token == "date") {
            value = numbers("%04d-%02d-%02d", parts.year, parts.month, parts.day);
        } else if (token == "time") {
            value = numbers("%02d-%02d-%02d", parts.hour, parts.minute, parts.second);
        } else if (token == "dj") {
            value = safeFileName(parts.dj, 80);
        } else if (token == "show") {
            value = safeFileName(parts.show, 80);
        } else {
            known = false;
        }
        if (!known) {
            name += wanted[at++];
            continue;
        }
        at = close + 1;
        if (value.empty()) {
            trimJoins(name);
            while (name.empty() && at < wanted.size() && joins(wanted[at])) {
                ++at;
            }
            continue;
        }
        name += value;
    }
    name = safeFileName(name, kMaxRecordNameBytes);
    trimJoins(name);
    name = reservedOnWindows(name) ? "_" + name : name;
    if (name.empty()) {
        name = "NyrexVJ_" + numbers("%04d-%02d-%02d", parts.year, parts.month, parts.day) + "_" + numbers("%02d-%02d-%02d", parts.hour, parts.minute, parts.second);
    }
    return name + "." + extension;
}

}
