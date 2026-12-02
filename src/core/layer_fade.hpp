#pragma once

namespace nvj {

struct LayerFade {
    int clip = -1;
    int column = -1;
    bool haveLast = false;
    bool running = false;
    double start = 0.0;
    float seconds = 0.0f;
    int type = 0;
};

struct LayerFadeStep {
    bool swapToFrom = false;
    bool blend = false;
    float progress = 0.0f;
    int type = 0;
    bool capture = false;
};

LayerFadeStep stepLayerFade(LayerFade& fade, int clip, int column, float seconds, int type, double now);

}
