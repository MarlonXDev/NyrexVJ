#include "core/utf.hpp"

#include <cstring>

namespace nvj::utf {

namespace {

bool continuation(char c) {
    return (static_cast<unsigned char>(c) & 0xC0u) == 0x80u;
}

size_t sequenceLength(std::string_view text, size_t at) {
    const unsigned char lead = static_cast<unsigned char>(text[at]);
    if (lead < 0x80) {
        return 1;
    }
    size_t length = 0;
    unsigned char lowest = 0x80;
    unsigned char highest = 0xBF;
    if (lead >= 0xC2 && lead <= 0xDF) {
        length = 2;
    } else if (lead >= 0xE0 && lead <= 0xEF) {
        length = 3;
        lowest = lead == 0xE0 ? 0xA0 : 0x80;
        highest = lead == 0xED ? 0x9F : 0xBF;
    } else if (lead >= 0xF0 && lead <= 0xF4) {
        length = 4;
        lowest = lead == 0xF0 ? 0x90 : 0x80;
        highest = lead == 0xF4 ? 0x8F : 0xBF;
    } else {
        return 0;
    }
    if (at + length > text.size()) {
        return 0;
    }
    const unsigned char second = static_cast<unsigned char>(text[at + 1]);
    if (second < lowest || second > highest) {
        return 0;
    }
    for (size_t i = 2; i < length; ++i) {
        if (!continuation(text[at + i])) {
            return 0;
        }
    }
    return length;
}

}

size_t cutLength(std::string_view text, size_t maxBytes) {
    if (text.size() <= maxBytes) {
        return text.size();
    }
    size_t end = maxBytes;
    for (int back = 0; back < 3 && end > 0 && continuation(text[end]); ++back) {
        --end;
    }
    return end > 0 && continuation(text[end]) ? maxBytes : end;
}

std::string cut(std::string_view text, size_t maxBytes) {
    return std::string(text.substr(0, cutLength(text, maxBytes)));
}

void clamp(std::string& text, size_t maxBytes) {
    text.resize(cutLength(text, maxBytes));
}

bool valid(std::string_view text) {
    for (size_t at = 0; at < text.size();) {
        const size_t length = sequenceLength(text, at);
        if (length == 0) {
            return false;
        }
        at += length;
    }
    return true;
}

std::string repaired(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (size_t at = 0; at < text.size();) {
        const size_t length = sequenceLength(text, at);
        if (length == 0) {
            out += "\xEF\xBF\xBD";
            ++at;
            while (at < text.size() && continuation(text[at])) {
                ++at;
            }
            continue;
        }
        out.append(text.substr(at, length));
        at += length;
    }
    return out;
}

void copyTo(char* buffer, size_t bufferSize, std::string_view text) {
    if (buffer == nullptr || bufferSize == 0) {
        return;
    }
    const size_t length = cutLength(text, bufferSize - 1);
    if (length > 0) {
        std::memcpy(buffer, text.data(), length);
    }
    buffer[length] = '\0';
}

std::filesystem::path toPath(std::string_view text) {
    return std::filesystem::path(std::u8string(text.begin(), text.end()));
}

std::string fromPath(const std::filesystem::path& path) {
    const std::u8string text = path.u8string();
    return std::string(text.begin(), text.end());
}

}
