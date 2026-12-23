#pragma once

#include <array>

namespace nvj {

struct DeckBarProbe {
    int tabs = 0;
    bool compact = false;
    bool plus = false;
    float narrowest = 0.0f;
    bool numbered = false;
    float plusX = 0.0f;
    float plusY = 0.0f;
};

inline DeckBarProbe g_deckBarProbe;

struct DeckGridProbe {
    float cellW = 0.0f;
    float cellH = 0.0f;
    float labelH = 0.0f;
    float headerH = 0.0f;
    float compH = 0.0f;
    float firstLeft = 0.0f;
    float lastRight = 0.0f;
    float stripRow = 0.0f;
    float stripFont = 0.0f;
    float compRow = 0.0f;
    float compFont = 0.0f;
    bool plannedTimeCut = false;
    std::array<float, 16> rowTop{};
};

struct BrowserProbe {
    float factoryRow = 0.0f;
    float presetRow = 0.0f;
    float clipX = 0.0f;
    float clipY = 0.0f;
    int clip = -1;
};

inline DeckGridProbe g_deckGridProbe;
inline BrowserProbe g_browserProbe;

}
