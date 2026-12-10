#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nvj {

struct TiffImage {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> rgba;
};

bool isTiff(const std::uint8_t* data, size_t size);
bool decodeTiff(const std::uint8_t* data, size_t size, int maxDimension, size_t maxBytes, TiffImage& out, std::string& error);

}
