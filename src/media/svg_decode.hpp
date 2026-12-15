#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nvj {

struct SvgImage {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> rgba;
};

bool looksLikeSvg(const std::uint8_t* data, std::size_t size);
bool decodeSvg(const std::uint8_t* data, std::size_t size, int maxDimension, SvgImage& out, std::string& error);

}
