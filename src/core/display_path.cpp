#include "core/display_path.hpp"

namespace nvj {

bool tenBitMeasured(const DisplayPath& path) {
    return path.depthMeasured && !path.floating && path.red >= 10 && path.green >= 10 && path.blue >= 10;
}

bool floatMeasured(const DisplayPath& path) {
    return path.depthMeasured && path.floating;
}

std::string describeDisplayDepth(const DisplayPath& path) {
    if (!path.depthMeasured) {
        return "unknown";
    }
    std::string text = std::to_string(path.red) + "/" + std::to_string(path.green) + "/" + std::to_string(path.blue);
    if (path.alpha > 0) {
        text += "/" + std::to_string(path.alpha);
    }
    text += path.floating ? " bit float" : " bit";
    return text;
}

std::string describeDisplayExtensions(const DisplayPath& path) {
    std::string text;
    const auto add = [&text](bool present, const char* name) {
        if (present) {
            if (!text.empty()) {
                text += ", ";
            }
            text += name;
        }
    };
    add(path.pixelFormatExtension, "pixel format");
    add(path.floatFormatExtension, "float format");
    add(path.srgbFramebufferExtension, "sRGB framebuffer");
    add(path.colorspaceExtension, "colour space");
    return text.empty() ? std::string("none") : text;
}

const char* displayPathVerdict(const DisplayPath& path) {
    if (!path.contextKnown || !path.depthMeasured) {
        return "unknown";
    }
    if (floatMeasured(path)) {
        return "float picture reported";
    }
    if (tenBitMeasured(path)) {
        return "10 bit picture reported";
    }
    return "8 bit";
}

}
