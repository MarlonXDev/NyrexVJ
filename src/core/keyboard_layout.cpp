#include "core/keyboard_layout.hpp"

#include <cctype>

namespace nvj::keyboard {

namespace {

std::string lowerAscii(const std::string& text) {
    std::string out = text;
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    return out;
}

}

const char* layoutName(Layout layout) {
    switch (layout) {
    case Layout::Qwerty:
        return "QWERTY";
    case Layout::Qwertz:
        return "QWERTZ";
    case Layout::Azerty:
        return "AZERTY";
    case Layout::Other:
        return "Other";
    default:
        return "Unknown";
    }
}

Layout detect(const std::string& q, const std::string& w, const std::string& y, const std::string& z) {
    const std::string lq = lowerAscii(q);
    const std::string lw = lowerAscii(w);
    const std::string ly = lowerAscii(y);
    const std::string lz = lowerAscii(z);
    if (lq.empty() && lw.empty() && ly.empty() && lz.empty()) {
        return Layout::Unknown;
    }
    if (lq == "a" && lw == "z") {
        return Layout::Azerty;
    }
    if (lq == "q" && lw == "w" && ly == "z" && lz == "y") {
        return Layout::Qwertz;
    }
    if (lq == "q" && lw == "w" && ly == "y" && lz == "z") {
        return Layout::Qwerty;
    }
    return Layout::Other;
}

bool translateLayoutChar(const std::string& layoutChar, std::string& shortcutName) {
    shortcutName.clear();
    if (layoutChar.size() != 1) {
        return false;
    }
    const char c = layoutChar[0];
    if (c >= '0' && c <= '9') {
        shortcutName = std::string(1, c);
        return true;
    }
    if (c >= 'A' && c <= 'Z') {
        shortcutName = std::string(1, c);
        return true;
    }
    if (c >= 'a' && c <= 'z') {
        shortcutName = std::string(1, static_cast<char>(c - 'a' + 'A'));
        return true;
    }
    switch (c) {
    case '-':
        shortcutName = "Minus";
        return true;
    case '=':
        shortcutName = "Equal";
        return true;
    case ',':
        shortcutName = "Comma";
        return true;
    case ';':
        shortcutName = "Semicolon";
        return true;
    case '.':
        shortcutName = "Period";
        return true;
    case '/':
        shortcutName = "Slash";
        return true;
    case '`':
    case '[':
    case ']':
    case '\\':
    case '\'':
        return true;
    default:
        return false;
    }
}

std::string capLabel(const std::string& layoutChar) {
    if (layoutChar.size() == 1 && layoutChar[0] >= 'a' && layoutChar[0] <= 'z') {
        return std::string(1, static_cast<char>(layoutChar[0] - 'a' + 'A'));
    }
    if (layoutChar.size() == 2 && static_cast<unsigned char>(layoutChar[0]) == 0xC3) {
        const unsigned char second = static_cast<unsigned char>(layoutChar[1]);
        if (second >= 0xA0 && second <= 0xBE && second != 0xB7) {
            std::string upper = layoutChar;
            upper[1] = static_cast<char>(second - 0x20);
            return upper;
        }
    }
    return layoutChar;
}

bool sameLabel(const std::string& a, const std::string& b) {
    return lowerAscii(a) == lowerAscii(b);
}

}
