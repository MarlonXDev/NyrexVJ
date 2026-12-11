#pragma once

#include <string>

namespace nvj {

constexpr float kLayerStripMinWidth = 100.0f;
constexpr float kLayerStripDefaultWidth = 144.0f;
constexpr float kLayerStripMaxWidth = 240.0f;
constexpr float kLayerStripCollapsedWidth = 58.0f;
constexpr float kLayerStripMinScale = 0.8f;
constexpr float kLayerStripMaxScale = 1.25f;

struct LayerStripState {
    bool collapsed = false;
    bool showComposition = true;
    bool showSpeed = true;
    bool cellCountdown = true;
    float width = kLayerStripDefaultWidth;
    float scale = 1.0f;
    bool operator==(const LayerStripState&) const = default;
};

LayerStripState sanitizeLayerStrip(const LayerStripState& state);
float layerStripWidth(const LayerStripState& state, float unit = 1.0f);
bool applyLayerStripSetting(LayerStripState& state, const std::string& key, const std::string& value);
std::string formatLayerStrip(const LayerStripState& state);

struct StripFaderGeometry {
    float x = 0.0f;
    float width = 0.0f;
};

struct StripLayout {
    float leftWidth = 0.0f;
    StripFaderGeometry master;
    StripFaderGeometry audio;
    StripFaderGeometry video;
    bool faders = false;
};

StripLayout layoutLayerStrip(const LayerStripState& state, float spacing, float unit = 1.0f);

const char* layerBusLabel(int bus);
int nextLayerBus(int bus);

}
