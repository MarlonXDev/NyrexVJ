#include "core/text_tokens.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>

namespace nvj {

bool textHasTokens(const std::string& text) {
    static const char* const kTokens[] = {"{time}", "{seconds}", "{date}", "{bpm}", "{beat}", "{bar}", "{timecode}", "{title}", "{dj}", "{djtime}", "{next}", "{nexttime}", "{countdown ", "{subtitle ", "{web "};
    for (const char* token : kTokens) {
        if (text.find(token) != std::string::npos) {
            return true;
        }
    }
    return false;
}

std::string expandTextTokens(const std::string& text, const TokenValues& frame, long long wallSeconds) {
    std::tm local{};
    const std::time_t now = static_cast<std::time_t>(wallSeconds);
#if defined(_WIN32)
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    const auto two = [](int value) {
        char out[8];
        std::snprintf(out, sizeof(out), "%02d", std::clamp(value, 0, 99));
        return std::string(out);
    };
    std::string out;
    out.reserve(text.size() + 16);
    size_t i = 0;
    while (i < text.size()) {
        if (text[i] != '{') {
            out += text[i++];
            continue;
        }
        const size_t close = text.find('}', i);
        const bool longToken = text.compare(i, 10, "{subtitle ") == 0 || text.compare(i, 5, "{web ") == 0;
        if (close == std::string::npos || close - i > (longToken ? 520u : 24u)) {
            out += text[i++];
            continue;
        }
        const std::string token = text.substr(i + 1, close - i - 1);
        std::string value;
        bool known = true;
        if (token == "time") {
            value = two(local.tm_hour) + ":" + two(local.tm_min);
        } else if (token == "seconds") {
            value = two(local.tm_hour) + ":" + two(local.tm_min) + ":" + two(local.tm_sec);
        } else if (token == "date") {
            value = two(local.tm_mday) + "." + two(local.tm_mon + 1) + "." + std::to_string(local.tm_year + 1900);
        } else if (token == "bpm") {
            char buffer[16];
            std::snprintf(buffer, sizeof(buffer), "%.1f", static_cast<double>(frame.bpm));
            value = buffer;
        } else if (token == "beat") {
            const int per = std::max(frame.beatsPerBar, 1);
            const long long whole = static_cast<long long>(std::floor(std::max(frame.beat, 0.0)));
            value = std::to_string(whole % per + 1);
        } else if (token == "bar") {
            const int per = std::max(frame.beatsPerBar, 1);
            const long long whole = static_cast<long long>(std::floor(std::max(frame.beat, 0.0)));
            value = std::to_string(whole / per + 1);
        } else if (token == "timecode") {
            if (frame.timecodeSeconds < 0.0 || !std::isfinite(frame.timecodeSeconds)) {
                value = "--:--:--:--";
            } else {
                const double fps = std::clamp(frame.timecodeFps, 1.0, 120.0);
                const long long total = static_cast<long long>(std::floor(frame.timecodeSeconds));
                const int frames = static_cast<int>(std::floor((frame.timecodeSeconds - static_cast<double>(total)) * fps));
                value = two(static_cast<int>(total / 3600 % 100)) + ":" + two(static_cast<int>(total / 60 % 60)) + ":" + two(static_cast<int>(total % 60)) + ":" + two(frames);
            }
        } else if (token == "title") {
            value = frame.title;
        } else if (token == "dj") {
            value = frame.lineup.dj;
        } else if (token == "djtime") {
            value = frame.lineup.time;
        } else if (token == "next") {
            value = frame.lineup.next;
        } else if (token == "nexttime") {
            value = frame.lineup.nextTime;
        } else if (token.rfind("countdown ", 0) == 0 && token.size() == 15 && token[12] == ':') {
            const int hour = std::atoi(token.substr(10, 2).c_str());
            const int minute = std::atoi(token.substr(13, 2).c_str());
            long long left = static_cast<long long>(hour) * 3600 + minute * 60 - (static_cast<long long>(local.tm_hour) * 3600 + local.tm_min * 60 + local.tm_sec);
            if (left < -43200) {
                left += 86400;
            }
            left = std::max(left, 0LL);
            value = (left >= 3600 ? two(static_cast<int>(left / 3600)) + ":" : std::string()) + two(static_cast<int>(left / 60 % 60)) + ":" + two(static_cast<int>(left % 60));
        } else if (frame.resolve && (token.rfind("subtitle ", 0) == 0 || token.rfind("web ", 0) == 0)) {
            known = frame.resolve(token, value);
        } else {
            known = false;
        }
        if (known) {
            out += value;
            i = close + 1;
        } else {
            out += text[i++];
        }
    }
    return out;
}

}
