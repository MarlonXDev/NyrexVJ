#pragma once

#include "core/text_tokens.hpp"

#include <cstddef>
#include <optional>
#include <string>

namespace nvj {

constexpr size_t kChatboxUnits = 144;
constexpr size_t kChatboxLines = 9;
constexpr double kChatboxGapSeconds = 2.0;
constexpr double kChatboxRepeatSeconds = 22.0;

std::string fitChatbox(const std::string& text);
std::string chatboxText(const std::string& pattern, const TokenValues& values, long long wallSeconds);

class ChatboxClock {
public:
    std::optional<std::string> next(double now, const std::string& text);
    void forget();
    const std::string& shown() const { return shown_; }

private:
    std::string shown_;
    double sentAt_ = -1.0e9;
};

}
