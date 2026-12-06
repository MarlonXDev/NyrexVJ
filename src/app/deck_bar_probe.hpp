#pragma once

namespace nvj {

struct DeckBarProbe {
    int tabs = 0;
    bool compact = false;
    bool plus = false;
    float narrowest = 0.0f;
    bool numbered = false;
};

inline DeckBarProbe g_deckBarProbe;

}
