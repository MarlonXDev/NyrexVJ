#pragma once

#include <string>

namespace nvj::keyboard {

enum class Layout {
    Unknown,
    Qwerty,
    Qwertz,
    Azerty,
    Other,
};

const char* layoutName(Layout layout);
Layout detect(const std::string& q, const std::string& w, const std::string& y, const std::string& z);
bool translateLayoutChar(const std::string& layoutChar, std::string& shortcutName);
std::string capLabel(const std::string& layoutChar);
bool sameLabel(const std::string& a, const std::string& b);

}
