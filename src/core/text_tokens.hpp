#pragma once

#include "core/lineup.hpp"

#include <functional>
#include <string>

namespace nvj {

struct TokenValues {
    float bpm = 120.0f;
    double beat = 0.0;
    int beatsPerBar = 4;
    double timecodeSeconds = -1.0;
    double timecodeFps = 25.0;
    double clipSeconds = 0.0;
    std::string title;
    LineUpTokens lineup;
    std::function<bool(const std::string& token, std::string& value)> resolve;
};

bool textHasTokens(const std::string& text);
std::string expandTextTokens(const std::string& text, const TokenValues& values, long long wallSeconds);

}
