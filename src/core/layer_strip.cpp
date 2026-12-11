#include "core/layer_strip.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace nvj {

namespace {

float finiteOr(float value, float fallback) {
    return std::isfinite(value) ? value : fallback;
}

bool parseFloat(const std::string& text, float& out) {
    if (text.empty() || text.size() > 24) {
        return false;
    }
    char* end = nullptr;
    const double value = std::strtod(text.c_str(), &end);
    if (end == text.c_str() || *end != '\0' || !std::isfinite(value)) {
        return false;
    }
    out = static_cast<float>(value);
    return true;
}

bool parseBool(const std::string& text, bool& out) {
    if (text == "1") {
        out = true;
        return true;
    }
    if (text == "0") {
        out = false;
        return true;
    }
    return false;
}

}

LayerStripState sanitizeLayerStrip(const LayerStripState& state) {
    LayerStripState out = state;
    out.width = std::clamp(finiteOr(state.width, kLayerStripDefaultWidth), kLayerStripMinWidth, kLayerStripMaxWidth);
    out.scale = std::clamp(finiteOr(state.scale, 1.0f), kLayerStripMinScale, kLayerStripMaxScale);
    return out;
}

float layerStripWidth(const LayerStripState& state, float unit) {
    const LayerStripState clean = sanitizeLayerStrip(state);
    const float factor = std::clamp(finiteOr(unit, 1.0f), 0.25f, 8.0f);
    return (clean.collapsed ? kLayerStripCollapsedWidth * clean.scale : clean.width * clean.scale) * factor;
}

bool applyLayerStripSetting(LayerStripState& state, const std::string& key, const std::string& value) {
    float number = 0.0f;
    bool flag = false;
    if (key == "Width" && parseFloat(value, number)) {
        state.width = number;
    } else if (key == "Scale" && parseFloat(value, number)) {
        state.scale = number;
    } else if (key == "Collapsed" && parseBool(value, flag)) {
        state.collapsed = flag;
    } else if (key == "Composition" && parseBool(value, flag)) {
        state.showComposition = flag;
    } else if (key == "Speed" && parseBool(value, flag)) {
        state.showSpeed = flag;
    } else if (key == "Countdown" && parseBool(value, flag)) {
        state.cellCountdown = flag;
    } else {
        return false;
    }
    state = sanitizeLayerStrip(state);
    return true;
}

std::string formatLayerStrip(const LayerStripState& state) {
    const LayerStripState clean = sanitizeLayerStrip(state);
    char buffer[200];
    std::snprintf(buffer, sizeof(buffer), "Width=%.0f\nScale=%.2f\nCollapsed=%d\nComposition=%d\nSpeed=%d\nCountdown=%d\n", static_cast<double>(clean.width), static_cast<double>(clean.scale), clean.collapsed ? 1 : 0, clean.showComposition ? 1 : 0, clean.showSpeed ? 1 : 0, clean.cellCountdown ? 1 : 0);
    return buffer;
}

StripLayout layoutLayerStrip(const LayerStripState& state, float spacing, float unit) {
    const LayerStripState clean = sanitizeLayerStrip(state);
    StripLayout layout;
    const float factor = std::clamp(finiteOr(unit, 1.0f), 0.25f, 8.0f);
    const float total = clean.width * clean.scale * factor;
    const float gap = std::max(0.0f, finiteOr(spacing, 2.0f));
    if (clean.collapsed) {
        layout.leftWidth = kLayerStripCollapsedWidth * clean.scale * factor;
        return layout;
    }
    layout.faders = true;
    const float faderWidth = std::round(16.0f * clean.scale * factor);
    const float block = faderWidth * 3.0f + gap * 2.0f;
    layout.leftWidth = std::max(40.0f * factor, total - block - gap * 2.0f);
    const float start = layout.leftWidth + gap * 2.0f;
    layout.master = {start, faderWidth};
    layout.audio = {start + faderWidth + gap, faderWidth};
    layout.video = {start + (faderWidth + gap) * 2.0f, faderWidth};
    return layout;
}

const char* layerBusLabel(int bus) {
    switch (bus) {
    case 1:
        return "A";
    case 2:
        return "B";
    default:
        return "-";
    }
}

int nextLayerBus(int bus) {
    if (bus < 0 || bus > 2) {
        return 0;
    }
    return (bus + 1) % 3;
}

}
