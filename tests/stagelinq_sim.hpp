#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace sltest {

inline void putString16(std::vector<unsigned char>& data, const std::u16string& text, bool terminator = false) {
    const size_t units = text.size() + (terminator ? 1 : 0);
    const unsigned long bytes = static_cast<unsigned long>(units * 2);
    data.push_back(static_cast<unsigned char>((bytes >> 24) & 0xff));
    data.push_back(static_cast<unsigned char>((bytes >> 16) & 0xff));
    data.push_back(static_cast<unsigned char>((bytes >> 8) & 0xff));
    data.push_back(static_cast<unsigned char>(bytes & 0xff));
    for (char16_t unit : text) {
        data.push_back(static_cast<unsigned char>((unit >> 8) & 0xff));
        data.push_back(static_cast<unsigned char>(unit & 0xff));
    }
    if (terminator) {
        data.push_back(0);
        data.push_back(0);
    }
}

inline std::u16string widen(const std::string& text) {
    std::u16string out;
    for (unsigned char c : text) {
        out.push_back(static_cast<char16_t>(c));
    }
    return out;
}

inline std::array<unsigned char, 16> token(unsigned char seed) {
    std::array<unsigned char, 16> value{};
    for (size_t i = 0; i < value.size(); ++i) {
        value[i] = static_cast<unsigned char>((seed * 31 + i * 7) & 0x7f);
    }
    return value;
}

inline std::vector<unsigned char> frame(const std::array<unsigned char, 16>& tokenValue, const std::u16string& name, const std::string& type,
                                        const std::u16string& software, const std::u16string& version, int port, bool terminator = false) {
    std::vector<unsigned char> data = {'a', 'i', 'r', 'D'};
    data.insert(data.end(), tokenValue.begin(), tokenValue.end());
    putString16(data, name, terminator);
    putString16(data, widen(type), terminator);
    putString16(data, software, terminator);
    putString16(data, version, terminator);
    data.push_back(static_cast<unsigned char>((port >> 8) & 0xff));
    data.push_back(static_cast<unsigned char>(port & 0xff));
    return data;
}

inline std::vector<unsigned char> howdy(unsigned char seed, const std::string& name, int port = 51111) {
    return frame(token(seed), widen(name), "DISCOVERER_HOWDY_", widen("JP11"), widen("2.0.0"), port);
}

inline std::vector<unsigned char> exitFrame(unsigned char seed, const std::string& name, int port = 51111) {
    return frame(token(seed), widen(name), "DISCOVERER_EXIT_", widen("JP11"), widen("2.0.0"), port);
}

}
