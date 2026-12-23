#include "app/slice_view.hpp"

#include "app/app.hpp"
#include "core/routing.hpp"
#include "core/utf.hpp"

#include <glad/gl.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace nvj {

namespace {

using sliceedit::Grip;
using sliceedit::Rect;

constexpr float kSmallestZoom = 0.5f;
constexpr float kLargestZoom = 64.0f;
constexpr float kLowest = 140.0f;
constexpr float kTallest = 420.0f;
constexpr float kGripReach = 7.0f;
constexpr float kSnapReach = 7.0f;
constexpr float kPasteShift = 0.02f;

ImGuiMouseCursor cursorFor(Grip grip) {
    switch (grip) {
    case Grip::TopLeft:
    case Grip::BottomRight:
        return ImGuiMouseCursor_ResizeNWSE;
    case Grip::TopRight:
    case Grip::BottomLeft:
        return ImGuiMouseCursor_ResizeNESW;
    case Grip::Left:
    case Grip::Right:
        return ImGuiMouseCursor_ResizeEW;
    case Grip::Top:
    case Grip::Bottom:
        return ImGuiMouseCursor_ResizeNS;
    case Grip::Move:
        return ImGuiMouseCursor_ResizeAll;
    case Grip::None:
        break;
    }
    return ImGuiMouseCursor_Arrow;
}

Rect onPixels(const Rect& rect, int width, int height) {
    sliceedit::PixelRect pixels = sliceedit::toPixels(rect, width, height);
    const double right = std::round(pixels.x + pixels.width);
    const double bottom = std::round(pixels.y + pixels.height);
    pixels.x = std::round(pixels.x);
    pixels.y = std::round(pixels.y);
    pixels.width = std::max(right - pixels.x, 1.0);
    pixels.height = std::max(bottom - pixels.y, 1.0);
    return sliceedit::fromPixels(pixels, width, height);
}

float pixelFieldWidth(const char* label) {
    return ImGui::CalcTextSize(label).x + ui::px(76.0f);
}

bool pixelField(const char* id, const char* label, double& value, double low, double high) {
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine(0.0f, ui::px(4.0f));
    ImGui::SetNextItemWidth(ui::px(72.0f));
    double shown = value;
    if (!ImGui::InputDouble(id, &shown, 0.0, 0.0, std::fabs(shown - std::round(shown)) < 0.005 ? "%.0f" : "%.2f")) {
        return false;
    }
    value = std::clamp(shown, low, high);
    return true;
}

}

ImVec2 SliceView::toScreen(float x, float y) const {
    return ImVec2(viewFrom.x + viewSize.x * 0.5f + (x - middle.x) * pictureSize.x * zoom, viewFrom.y + viewSize.y * 0.5f + (y - middle.y) * pictureSize.y * zoom);
}

Vec2f SliceView::toPicture(const ImVec2& at) const {
    return {(at.x - viewFrom.x - viewSize.x * 0.5f) / (pictureSize.x * zoom) + middle.x, (at.y - viewFrom.y - viewSize.y * 0.5f) / (pictureSize.y * zoom) + middle.y};
}

SliceView::Picture SliceView::pictureOf(const std::string& name) const {
    Picture picture;
    picture.texture = app.engine_.outputTexture();
    picture.width = std::max(app.engine_.width(), 1);
    picture.height = std::max(app.engine_.height(), 1);
    GLuint own = 0;
    routing::Source routed;
    if (name == kPreviewSliceSource) {
        own = app.engine_.previewTexture();
    } else if (name.rfind(kOutputSliceSourcePrefix, 0) == 0) {
        own = app.outputs_.frameTexture(std::atoi(name.c_str() + std::strlen(kOutputSliceSourcePrefix)) - 1);
    } else if (!name.empty() && routing::parseSourceName(name, routed)) {
        own = app.engine_.sliceSourceTexture(routed);
    }
    if (own != 0) {
        GLint width = 0;
        GLint height = 0;
        glBindTexture(GL_TEXTURE_2D, own);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &height);
        glBindTexture(GL_TEXTURE_2D, 0);
        if (width > 0 && height > 0) {
            picture = {own, width, height};
        }
    }
    return picture;
}

bool SliceView::takesKeys() const {
    return keysFrame >= ImGui::GetFrameCount() - 1;
}

bool SliceView::chosen(int slice) const {
    return std::find(selection.begin(), selection.end(), slice) != selection.end();
}

void SliceView::choose(int slice, bool add) {
    if (!add) {
        selection = {slice};
    } else if (chosen(slice) && selection.size() > 1) {
        std::erase(selection, slice);
    } else if (!chosen(slice)) {
        selection.push_back(slice);
    }
    app.selectedSlice_ = selection.back();
}

void SliceView::keepSelection(const OutputSpec& spec) {
    const int count = sliceCount(spec);
    std::erase_if(selection, [count](int slice) { return slice < 0 || slice >= count; });
    if (output != app.selectedOutput_ || !chosen(app.selectedSlice_)) {
        output = app.selectedOutput_;
        selection = {std::clamp(app.selectedSlice_, 0, count - 1)};
        grip = Grip::None;
        banding = false;
    }
    const std::string& wanted = sliceMapping(spec, app.selectedSlice_).source;
    if (wanted != source) {
        source = wanted;
        zoom = 1.0f;
        middle = {0.5f, 0.5f};
    }
    std::erase_if(selection, [this, &spec](int slice) { return slice != app.selectedSlice_ && sliceMapping(spec, slice).source != source; });
}

std::vector<Rect> SliceView::areas(const OutputSpec& spec) const {
    std::vector<Rect> rects;
    for (int i = 0; i < sliceCount(spec); ++i) {
        rects.push_back(sliceMapping(spec, i).slice);
    }
    return rects;
}

void SliceView::place(OutputSpec& spec, const std::vector<int>& slices, const std::vector<Rect>& rects, const Picture& picture, bool round) {
    for (size_t i = 0; i < slices.size() && i < rects.size(); ++i) {
        if (slices[i] < sliceCount(spec)) {
            sliceedit::place(sliceMapping(spec, slices[i]), sliceedit::fitted(round ? onPixels(rects[i], picture.width, picture.height) : rects[i]));
        }
    }
}

void SliceView::copySlices(const OutputSpec& spec) {
    copied.clear();
    for (const int slice : selection) {
        OutputSlice item;
        item.name = sliceName(spec, slice);
        item.enabled = sliceShown(spec, slice);
        item.map = sliceMapping(spec, slice);
        item.map.fill = false;
        copied.push_back(item);
    }
}

void SliceView::pasteSlices(OutputSpec& spec) {
    std::vector<Rect> places;
    for (const OutputSlice& item : copied) {
        places.push_back(item.map.slice);
    }
    const auto covers = [&]() {
        for (size_t p = 0; p < copied.size(); ++p) {
            for (int i = 0; i < sliceCount(spec); ++i) {
                if (sliceMapping(spec, i).slice == places[p] && sliceMapping(spec, i).source == copied[p].map.source) {
                    return true;
                }
            }
        }
        return false;
    };
    for (int tries = 0; tries < kMaxSlices && covers(); ++tries) {
        places = sliceedit::moved(places, kPasteShift, kPasteShift);
    }
    std::vector<int> pasted;
    for (const OutputSlice& item : copied) {
        if (!addSlice(spec)) {
            app.warn(std::string(tr("At most slices per output:")) + " " + std::to_string(kMaxSlices));
            break;
        }
        OutputSlice& fresh = spec.slices.back();
        fresh.name = item.name;
        fresh.enabled = item.enabled;
        fresh.map = item.map;
        sliceedit::place(fresh.map, places[pasted.size()]);
        pasted.push_back(sliceCount(spec) - 1);
    }
    if (!pasted.empty()) {
        selection = pasted;
        app.selectedSlice_ = pasted.back();
    }
}

void SliceView::removeSlices(OutputSpec& spec) {
    std::vector<int> order = selection;
    std::sort(order.rbegin(), order.rend());
    for (const int slice : order) {
        removeSlice(spec, slice);
    }
    app.selectedSlice_ = std::clamp(app.selectedSlice_, 0, sliceCount(spec) - 1);
    selection = {app.selectedSlice_};
}

void SliceView::drawTools(OutputSpec& spec, const Picture& picture) {
    ImGui::Checkbox(trId("Snap", "sliceSnap"), &snap);
    ImGui::SetItemTooltip("%s", tr("Edges stop at the edges and middles of other slices and of the picture. Hold Alt to place freely."));
    ui::sameLineIfRoom(ui::buttonWidth(trId("Copy", "sliceCopy")));
    if (ImGui::SmallButton(trId("Copy", "sliceCopy"))) {
        copySlices(spec);
    }
    ui::sameLineIfRoom(ui::buttonWidth(trId("Paste", "slicePaste")));
    ImGui::BeginDisabled(copied.empty() || sliceCount(spec) >= kMaxSlices);
    if (ImGui::SmallButton(trId("Paste", "slicePaste"))) {
        pasteSlices(spec);
    }
    ImGui::EndDisabled();
    ui::sameLineIfRoom(ui::buttonWidth(tr("Align...")));
    ImGui::BeginDisabled(selection.size() < 2);
    if (ImGui::SmallButton(tr("Align..."))) {
        ImGui::OpenPopup("alignSlices");
    }
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("%s", tr("Pick several slices with Ctrl and a click, or draw a box around them"));
    if (ImGui::BeginPopup("alignSlices")) {
        std::vector<Rect> rects;
        for (const int slice : selection) {
            rects.push_back(sliceMapping(spec, slice).slice);
        }
        const std::pair<const char*, sliceedit::Align> ways[] = {{tr("Left"), sliceedit::Align::Left}, {tr("Middle"), sliceedit::Align::CenterX}, {tr("Right"), sliceedit::Align::Right}, {tr("Top"), sliceedit::Align::Top}, {tr("Middle"), sliceedit::Align::CenterY}, {tr("Bottom"), sliceedit::Align::Bottom}};
        bool changed = false;
        for (size_t i = 0; i < std::size(ways); ++i) {
            const bool across = i < 3;
            if (i % 3 == 0) {
                ImGui::SeparatorText(across ? tr("Horizontal alignment") : tr("Vertical alignment"));
            }
            ImGui::PushID(static_cast<int>(i));
            if (ImGui::MenuItem(ways[i].first)) {
                sliceedit::align(rects, ways[i].second);
                changed = true;
            }
            if (i % 3 == 2 && ImGui::MenuItem(tr("Same gaps"), nullptr, false, rects.size() > 2)) {
                sliceedit::distribute(rects, across);
                changed = true;
            }
            ImGui::PopID();
        }
        if (changed) {
            place(spec, selection, rects, picture, true);
        }
        ImGui::EndPopup();
    }
    ui::sameLineIfRoom(ui::buttonWidth(tr("Show all")));
    if (ImGui::SmallButton(tr("Show all"))) {
        zoom = 1.0f;
        middle = {0.5f, 0.5f};
    }
    ImGui::SetItemTooltip("%s", tr("The mouse wheel zooms, the middle mouse button moves the view"));
    ImGui::SameLine();
    ImGui::TextDisabled("%d x %d   %.0f %%", picture.width, picture.height, static_cast<double>(zoom * pictureSize.x / static_cast<float>(picture.width) * 100.0f));
}

void SliceView::drawSlices(ImDrawList* draw, const OutputSpec& spec) const {
    const std::vector<Rect> rects = areas(spec);
    for (int i = 0; i < sliceCount(spec); ++i) {
        const OutputMapping& map = sliceMapping(spec, i);
        const Rect& rect = rects[static_cast<size_t>(i)];
        const bool same = map.source == source;
        const bool on = chosen(i);
        const ImU32 color = !same ? IM_COL32(110, 110, 110, 110) : (on ? IM_COL32(255, 150, 40, 255) : (sliceShown(spec, i) ? IM_COL32(120, 170, 255, 220) : IM_COL32(150, 150, 150, 150)));
        std::vector<ImVec2> outline;
        if (isPolySlice(map)) {
            for (const Vec2f& point : map.polyIn) {
                outline.push_back(toScreen(point.x, point.y));
            }
        } else {
            const ImVec2 center = toScreen(rect[0] + rect[2] * 0.5f, rect[1] + rect[3] * 0.5f);
            const float turn = map.inputRotation * 0.0174532925f;
            for (const Vec2f& corner : {Vec2f{rect[0], rect[1]}, Vec2f{rect[0] + rect[2], rect[1]}, Vec2f{rect[0] + rect[2], rect[1] + rect[3]}, Vec2f{rect[0], rect[1] + rect[3]}}) {
                const ImVec2 at = toScreen(corner.x, corner.y);
                const float x = at.x - center.x;
                const float y = at.y - center.y;
                outline.push_back(ImVec2(center.x + x * std::cos(turn) - y * std::sin(turn), center.y + x * std::sin(turn) + y * std::cos(turn)));
            }
        }
        if (on) {
            draw->AddConcavePolyFilled(outline.data(), static_cast<int>(outline.size()), IM_COL32(255, 150, 40, 28));
        }
        draw->AddPolyline(outline.data(), static_cast<int>(outline.size()), color, ImDrawFlags_Closed, on ? 2.0f : 1.0f);
        const ImVec2 corner = toScreen(rect[0], rect[1]);
        const ImVec2 label(corner.x + ui::px(4.0f), corner.y + ui::px(3.0f));
        const std::string name = sliceName(spec, i);
        const ImVec2 room = ImGui::CalcTextSize(name.c_str());
        draw->AddRectFilled(ImVec2(label.x - ui::px(2.0f), label.y - ui::px(1.0f)), ImVec2(label.x + room.x + ui::px(2.0f), label.y + room.y + ui::px(1.0f)), IM_COL32(0, 0, 0, 170));
        draw->AddText(label, color, name.c_str());
    }
    std::vector<Rect> picked;
    for (const int slice : selection) {
        picked.push_back(rects[static_cast<size_t>(slice)]);
    }
    const Rect box = sliceedit::boundsOf(picked);
    if (picked.size() > 1) {
        draw->AddRect(toScreen(box[0], box[1]), toScreen(box[0] + box[2], box[1] + box[3]), IM_COL32(255, 255, 255, 130));
    }
    const float half = ui::px(3.5f);
    for (int gx = 0; gx < 3; ++gx) {
        for (int gy = 0; gy < 3; ++gy) {
            if (gx == 1 && gy == 1) {
                continue;
            }
            const ImVec2 at = toScreen(box[0] + box[2] * 0.5f * static_cast<float>(gx), box[1] + box[3] * 0.5f * static_cast<float>(gy));
            draw->AddRectFilled(ImVec2(at.x - half, at.y - half), ImVec2(at.x + half, at.y + half), IM_COL32(255, 150, 40, 255));
        }
    }
    for (const float x : guidesX) {
        draw->AddLine(ImVec2(toScreen(x, 0.0f).x, viewFrom.y), ImVec2(toScreen(x, 0.0f).x, viewFrom.y + viewSize.y), IM_COL32(255, 80, 200, 220));
    }
    for (const float y : guidesY) {
        draw->AddLine(ImVec2(viewFrom.x, toScreen(0.0f, y).y), ImVec2(viewFrom.x + viewSize.x, toScreen(0.0f, y).y), IM_COL32(255, 80, 200, 220));
    }
}

void SliceView::handleMouse(OutputSpec& spec, const Picture& picture, bool hovered) {
    const ImGuiIO& io = ImGui::GetIO();
    const Vec2f mouse = toPicture(io.MousePos);
    const float reachX = ui::px(kGripReach) / (pictureSize.x * zoom);
    const float reachY = ui::px(kGripReach) / (pictureSize.y * zoom);
    const std::vector<Rect> rects = areas(spec);
    std::vector<Rect> picked;
    for (const int slice : selection) {
        picked.push_back(rects[static_cast<size_t>(slice)]);
    }
    const Rect box = sliceedit::boundsOf(picked);
    guidesX.clear();
    guidesY.clear();
    const bool pageScrolls = ImGui::GetCurrentContext()->WheelingWindow != nullptr;
    if (!pageScrolls) {
        ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);
    }
    if (hovered && !pageScrolls && io.MouseWheel != 0.0f) {
        zoom = std::clamp(zoom * std::pow(1.2f, io.MouseWheel), kSmallestZoom, kLargestZoom);
        const Vec2f after = toPicture(io.MousePos);
        middle.x += mouse.x - after.x;
        middle.y += mouse.y - after.y;
    }
    if (hovered && ImGui::IsMouseDragging(ImGuiMouseButton_Middle, 0.0f)) {
        middle.x -= io.MouseDelta.x / (pictureSize.x * zoom);
        middle.y -= io.MouseDelta.y / (pictureSize.y * zoom);
    }
    middle.x = std::clamp(middle.x, -0.2f, 1.2f);
    middle.y = std::clamp(middle.y, -0.2f, 1.2f);
    const Grip under = sliceedit::gripAt(box, mouse.x, mouse.y, reachX, reachY);
    if (hovered && grip == Grip::None && !banding) {
        ImGui::SetMouseCursor(cursorFor(under));
    }
    const bool pressed = hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
    if (std::exchange(pressWaits, pressed && io.WantTextInput) || (pressed && !pressWaits)) {
        std::vector<bool> free;
        for (int i = 0; i < sliceCount(spec); ++i) {
            free.push_back(sliceMapping(spec, i).source == source);
        }
        const int hit = sliceedit::pick(rects, free, mouse.x, mouse.y);
        const bool add = io.KeyCtrl || io.KeyShift;
        const bool onEdge = under != Grip::None && under != Grip::Move;
        pressedAt = mouse;
        if (!onEdge && hit >= 0 && (add || !chosen(hit))) {
            choose(hit, add);
        }
        if (onEdge || (hit >= 0 && chosen(hit))) {
            grip = onEdge ? under : Grip::Move;
            dragSlices = selection;
            dragStart.clear();
            for (const int slice : dragSlices) {
                dragStart.push_back(rects[static_cast<size_t>(slice)]);
            }
        } else if (hit < 0) {
            banding = true;
        }
    }
    if (grip != Grip::None && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        const Rect start = sliceedit::boundsOf(dragStart);
        const bool dragging = ImGui::IsMouseDragging(ImGuiMouseButton_Left, ui::px(3.0f));
        Rect target = dragging ? sliceedit::dragged(start, grip, mouse.x - pressedAt.x, mouse.y - pressedAt.y, io.KeyShift) : start;
        if (dragging && snap && !io.KeyAlt) {
            std::vector<Rect> others;
            for (int i = 0; i < sliceCount(spec); ++i) {
                if (sliceMapping(spec, i).source == source && std::find(dragSlices.begin(), dragSlices.end(), i) == dragSlices.end()) {
                    others.push_back(rects[static_cast<size_t>(i)]);
                }
            }
            const sliceedit::Snap x = sliceedit::snapEdges(sliceedit::snapLines(others, true), sliceedit::movingEdges(target, grip, true), ui::px(kSnapReach) / (pictureSize.x * zoom));
            const sliceedit::Snap y = sliceedit::snapEdges(sliceedit::snapLines(others, false), sliceedit::movingEdges(target, grip, false), ui::px(kSnapReach) / (pictureSize.y * zoom));
            target = sliceedit::dragged(target, grip, x.shift, y.shift, false);
            if (x.hit) {
                guidesX.push_back(x.line);
            }
            if (y.hit) {
                guidesY.push_back(y.line);
            }
        }
        if (dragging) {
            place(spec, dragSlices, sliceedit::stretched(dragStart, start, target), picture, !io.KeyAlt);
        }
    }
    if (banding && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        const float left = std::min(pressedAt.x, mouse.x);
        const float right = std::max(pressedAt.x, mouse.x);
        const float top = std::min(pressedAt.y, mouse.y);
        const float bottom = std::max(pressedAt.y, mouse.y);
        ImGui::GetWindowDrawList()->AddRect(toScreen(left, top), toScreen(right, bottom), IM_COL32(255, 255, 255, 180));
        std::vector<int> inside;
        for (int i = 0; i < sliceCount(spec); ++i) {
            const Rect& rect = rects[static_cast<size_t>(i)];
            if (sliceMapping(spec, i).source == source && rect[0] >= left && rect[1] >= top && rect[0] + rect[2] <= right && rect[1] + rect[3] <= bottom) {
                inside.push_back(i);
            }
        }
        if (!inside.empty()) {
            selection = inside;
            app.selectedSlice_ = inside.back();
        }
    }
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        grip = Grip::None;
        banding = false;
    }
}

void SliceView::handleKeys(OutputSpec& spec, const Picture& picture) {
    const ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput || io.KeyAlt) {
        return;
    }
    const bool command = io.KeyCtrl && !io.KeyShift;
    if (command && ImGui::IsKeyPressed(ImGuiKey_C, false)) {
        copySlices(spec);
    } else if (command && ImGui::IsKeyPressed(ImGuiKey_V, false)) {
        pasteSlices(spec);
    } else if (command && ImGui::IsKeyPressed(ImGuiKey_A, false)) {
        selection.clear();
        for (int i = 0; i < sliceCount(spec); ++i) {
            if (sliceMapping(spec, i).source == source) {
                selection.push_back(i);
            }
        }
        app.selectedSlice_ = selection.back();
    } else if (!io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Delete, false) && sliceCount(spec) > static_cast<int>(selection.size())) {
        removeSlices(spec);
        return;
    }
    if (io.KeyCtrl) {
        return;
    }
    const float step = io.KeyShift ? 10.0f : 1.0f;
    const auto pressed = [](ImGuiKey key) {
        ImGui::SetKeyOwner(key, ImGui::GetItemID());
        return ImGui::IsKeyPressed(key, ImGuiInputFlags_Repeat, ImGui::GetItemID()) ? 1.0f : 0.0f;
    };
    const float dx = (pressed(ImGuiKey_RightArrow) - pressed(ImGuiKey_LeftArrow)) * step;
    const float dy = (pressed(ImGuiKey_DownArrow) - pressed(ImGuiKey_UpArrow)) * step;
    if (dx == 0.0f && dy == 0.0f) {
        return;
    }
    std::vector<Rect> rects;
    for (const int slice : selection) {
        rects.push_back(sliceMapping(spec, slice).slice);
    }
    place(spec, selection, sliceedit::moved(rects, dx / static_cast<float>(picture.width), dy / static_cast<float>(picture.height)), picture, true);
}

void SliceView::drawPixels(OutputSpec& spec, const Picture& picture) {
    std::vector<Rect> rects;
    for (const int slice : selection) {
        rects.push_back(sliceMapping(spec, slice).slice);
    }
    const Rect box = sliceedit::boundsOf(rects);
    sliceedit::PixelRect pixels = sliceedit::toPixels(box, picture.width, picture.height);
    const double width = static_cast<double>(picture.width);
    const double height = static_cast<double>(picture.height);
    bool changed = pixelField("##pixelX", "X", pixels.x, 0.0, width - 1.0);
    ui::sameLineIfRoom(pixelFieldWidth("Y"));
    changed = pixelField("##pixelY", "Y", pixels.y, 0.0, height - 1.0) || changed;
    ui::sameLineIfRoom(pixelFieldWidth(tr("Width")));
    changed = pixelField("##pixelW", tr("Width"), pixels.width, 1.0, width) || changed;
    ui::sameLineIfRoom(pixelFieldWidth(tr("Height")));
    changed = pixelField("##pixelH", tr("Height"), pixels.height, 1.0, height) || changed;
    ui::sameLineIfRoom(ImGui::CalcTextSize(tr("Pixels")).x);
    ImGui::TextDisabled("%s", tr("Pixels"));
    if (changed) {
        place(spec, selection, sliceedit::stretched(rects, box, sliceedit::fitted(sliceedit::fromPixels(pixels, picture.width, picture.height))), picture, false);
    }
}

void SliceView::draw(OutputSpec& spec) {
    keepSelection(spec);
    const Picture picture = pictureOf(source);
    ImGui::PushID("sliceView");
    drawTools(spec, picture);
    const float aspect = static_cast<float>(picture.width) / static_cast<float>(picture.height);
    viewSize.x = std::max(ImGui::GetContentRegionAvail().x, 120.0f);
    viewSize.y = std::clamp(viewSize.x / aspect, ui::px(kLowest), ui::px(kTallest));
    pictureSize.x = std::min(viewSize.x, viewSize.y * aspect);
    pictureSize.y = pictureSize.x / aspect;
    viewFrom = ImGui::GetCursorScreenPos();
    const ImVec2 end(viewFrom.x + viewSize.x, viewFrom.y + viewSize.y);
    ImGui::InvisibleButton("inputCanvas", viewSize, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle);
    const bool hovered = ImGui::IsItemHovered();
    const bool focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && (ImGui::IsItemFocused() || hovered);
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(viewFrom, end, IM_COL32(8, 8, 10, 255));
    draw->PushClipRect(viewFrom, end, true);
    if (picture.texture != 0) {
        draw->AddImage(ui::texId(picture.texture), toScreen(0.0f, 0.0f), toScreen(1.0f, 1.0f), ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f), IM_COL32(255, 255, 255, 190));
    }
    draw->AddRect(toScreen(0.0f, 0.0f), toScreen(1.0f, 1.0f), IM_COL32(200, 200, 200, 120));
    if (focused) {
        keysFrame = ImGui::GetFrameCount();
        handleKeys(spec, picture);
    }
    handleMouse(spec, picture, hovered);
    drawSlices(draw, spec);
    draw->PopClipRect();
    drawPixels(spec, picture);
    ImGui::PopID();
}

Rect SliceView::outputArea(int index, int& width, int& height) const {
    const OutputSpec& spec = app.outputs_.specs()[static_cast<size_t>(index)];
    if (!app.outputs_.pictureSize(index, width, height)) {
        width = spec.virtualWidth;
        height = spec.virtualHeight;
    }
    return sliceedit::viewArea(spec.map, app.engine_.width(), app.engine_.height(), width, height);
}

void SliceView::drawOutputPixels(OutputMapping& map, int index) {
    int width = 0;
    int height = 0;
    const Rect area = outputArea(index, width, height);
    Rect rect{};
    if (width <= 0 || height <= 0 || !sliceedit::uprightRectangle(map, rect)) {
        return;
    }
    sliceedit::PixelRect pixels = sliceedit::toPixels(sliceedit::areaToWindow(rect, area), width, height);
    ImGui::PushID("outputPixels");
    const double wide = static_cast<double>(width);
    const double high = static_cast<double>(height);
    bool changed = pixelField("##outX", "X", pixels.x, -wide * 0.5, wide * 1.5);
    ui::sameLineIfRoom(pixelFieldWidth("Y"));
    changed = pixelField("##outY", "Y", pixels.y, -high * 0.5, high * 1.5) || changed;
    ui::sameLineIfRoom(pixelFieldWidth(tr("Width")));
    changed = pixelField("##outW", tr("Width"), pixels.width, 1.0, wide * 2.0) || changed;
    ui::sameLineIfRoom(pixelFieldWidth(tr("Height")));
    changed = pixelField("##outH", tr("Height"), pixels.height, 1.0, high * 2.0) || changed;
    ui::sameLineIfRoom(ui::px(110.0f));
    ImGui::TextDisabled("%s %d x %d", tr("Pixels"), width, height);
    ImGui::PopID();
    if (changed) {
        sliceedit::setCornersFrom(map, sliceedit::windowToArea(sliceedit::fromPixels(pixels, width, height), area));
        normalizeMapping(map);
    }
}

}
