#pragma once

#include "core/looks.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace nvj {

class App;

struct LookWindow {
    explicit LookWindow(App& owner) : app(owner) {}

    void draw();
    void noteGaps(std::uint32_t look, std::vector<LookGap> left);

    App& app;
    bool open = false;
    std::uint32_t selected = 0;
    std::uint32_t renaming = 0;
    char name[96] = {};
    std::uint32_t gapsOf = 0;
    std::vector<LookGap> gaps;

private:
    void drawButtons();
    void drawMenu(int index);
    void drawDetails(Look& look);
    void drawParts(Look& look);
    void drawGaps();
    void drawBlend();
    void storeNew();
};

}
