#pragma once

#include "core/composition.hpp"

#include <cstdint>

namespace nvj {

class App;

std::uint64_t pictureMemory(PictureSize size, bool deep);

struct PictureSizeForm {
    explicit PictureSizeForm(App& owner) : app(owner) {}

    void drawChoice(const char* id);
    void drawPopup();

    App& app;
    bool wanted = false;
    PictureSize typed;
};

}
