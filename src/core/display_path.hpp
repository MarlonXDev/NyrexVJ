#pragma once

#include <string>

namespace nvj {

struct DisplayPath {
    bool contextKnown = false;
    std::string renderer;
    bool depthMeasured = false;
    int red = 0;
    int green = 0;
    int blue = 0;
    int alpha = 0;
    bool floating = false;
    bool pixelFormatExtension = false;
    bool floatFormatExtension = false;
    bool srgbFramebufferExtension = false;
    bool colorspaceExtension = false;
};

bool tenBitMeasured(const DisplayPath& path);
bool floatMeasured(const DisplayPath& path);
std::string describeDisplayDepth(const DisplayPath& path);
std::string describeDisplayExtensions(const DisplayPath& path);
const char* displayPathVerdict(const DisplayPath& path);

}
