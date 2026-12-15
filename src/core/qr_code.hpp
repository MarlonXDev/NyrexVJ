#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace nvj {

struct QrPicture {
    int size = 0;
    int modules = 0;
    std::vector<std::uint8_t> rgba;
};

constexpr std::size_t kMaxQrText = 1000;

bool makeQrPicture(const std::string& text, int pixelSize, bool inverted, QrPicture& out, std::string& error);
std::string qrFileName(const std::string& text);

}
