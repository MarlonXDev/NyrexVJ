#pragma once

#include "app/ui_common.hpp"
#include "core/output_map.hpp"
#include "core/slice_edit.hpp"

#include <string>
#include <vector>

namespace nvj {

class App;

struct SliceView {
    explicit SliceView(App& owner) : app(owner) {}

    void draw(OutputSpec& spec);
    void drawOutputPixels(OutputMapping& map, int output);
    sliceedit::Rect outputArea(int output, int& width, int& height) const;
    void choose(int slice, bool add);
    bool chosen(int slice) const;
    bool takesKeys() const;
    unsigned int textureOf(const std::string& source) const { return pictureOf(source).texture; }
    ImVec2 toScreen(float x, float y) const;

    App& app;
    float zoom = 1.0f;
    Vec2f middle{0.5f, 0.5f};
    bool snap = true;
    std::vector<int> selection;
    std::vector<OutputSlice> copied;
    ImVec2 viewFrom{0.0f, 0.0f};
    ImVec2 viewSize{0.0f, 0.0f};
    ImVec2 pictureSize{0.0f, 0.0f};

private:
    struct Picture {
        unsigned int texture = 0;
        int width = 16;
        int height = 9;
    };

    Picture pictureOf(const std::string& source) const;
    void keepSelection(const OutputSpec& spec);
    std::vector<sliceedit::Rect> areas(const OutputSpec& spec) const;
    void place(OutputSpec& spec, const std::vector<int>& slices, const std::vector<sliceedit::Rect>& rects, const Picture& picture, bool round);
    void drawTools(OutputSpec& spec, const Picture& picture);
    void drawPixels(OutputSpec& spec, const Picture& picture);
    void drawSlices(ImDrawList* draw, const OutputSpec& spec) const;
    void handleMouse(OutputSpec& spec, const Picture& picture, bool hovered);
    void handleKeys(OutputSpec& spec, const Picture& picture);
    void copySlices(const OutputSpec& spec);
    void pasteSlices(OutputSpec& spec);
    void removeSlices(OutputSpec& spec);
    Vec2f toPicture(const ImVec2& at) const;

    int output = -1;
    int keysFrame = -10;
    std::string source;
    sliceedit::Grip grip = sliceedit::Grip::None;
    bool banding = false;
    bool pressWaits = false;
    Vec2f pressedAt;
    std::vector<int> dragSlices;
    std::vector<sliceedit::Rect> dragStart;
    std::vector<float> guidesX;
    std::vector<float> guidesY;
};

}
