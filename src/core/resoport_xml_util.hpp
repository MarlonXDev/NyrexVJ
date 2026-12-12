#pragma once

#include "core/float_chars.hpp"
#include "core/resoport.hpp"

#include <charconv>
#include <cmath>
#include <string>
#include <vector>

namespace nvj::resoport::xmlutil {

inline const std::string& blank() {
    static const std::string value;
    return value;
}

inline const std::string& attrOf(const XmlDocument& xml, int node, const char* name) {
    if (node < 0) {
        return blank();
    }
    const std::string* value = xml.nodes[static_cast<size_t>(node)].attribute(name);
    return value ? *value : blank();
}

inline bool hasAttr(const XmlDocument& xml, int node, const char* name) {
    return node >= 0 && xml.nodes[static_cast<size_t>(node)].attribute(name) != nullptr;
}

inline int childOf(const XmlDocument& xml, int node, const char* tag) {
    if (node < 0) {
        return -1;
    }
    for (int item : xml.nodes[static_cast<size_t>(node)].children) {
        if (xml.nodes[static_cast<size_t>(item)].tag == tag) {
            return item;
        }
    }
    return -1;
}

inline bool parseNumber(const std::string& text, double& value) {
    if (text.empty()) {
        return false;
    }
    double parsed = 0.0;
    const auto result = floatFromChars(text.data(), text.data() + text.size(), parsed);
    if (result.ec != std::errc() || result.ptr != text.data() + text.size() || !std::isfinite(parsed)) {
        return false;
    }
    value = parsed;
    return true;
}

inline bool parseWhole(const std::string& text, long long& value) {
    if (text.empty()) {
        return false;
    }
    long long parsed = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), parsed);
    if (result.ec != std::errc() || result.ptr != text.data() + text.size()) {
        return false;
    }
    value = parsed;
    return true;
}

inline std::string shortText(const std::string& text, size_t limit) {
    std::string out;
    for (unsigned char c : text) {
        if (c >= 0x20 && c != 0x7F) {
            out.push_back(static_cast<char>(c));
        }
        if (out.size() >= limit) {
            out += "...";
            break;
        }
    }
    return out;
}

inline bool paramTag(const std::string& tag) {
    return tag == "Param" || tag == "ParamRange" || tag == "ParamChoice" || tag == "ParamColor" || tag == "ParamText";
}

inline int paramsBelow(const XmlDocument& xml, int node) {
    int count = 0;
    std::vector<int> pending{node};
    while (!pending.empty()) {
        const int current = pending.back();
        pending.pop_back();
        const XmlNode& item = xml.nodes[static_cast<size_t>(current)];
        if (current != node && paramTag(item.tag)) {
            ++count;
        }
        for (int child : item.children) {
            pending.push_back(child);
        }
    }
    return count;
}

}
