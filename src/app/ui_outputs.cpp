#include "app/app.hpp"

#include "app/audio_plugin_sync.hpp"
#include "app/slice_view.hpp"
#include "app/ui_common.hpp"
#include "core/display_path.hpp"
#include "core/genlock_status.hpp"
#include "core/swap_group.hpp"
#include "core/mask_images.hpp"
#include "core/ndi_sender.hpp"
#include "core/output_map.hpp"
#include "core/slice_layout.hpp"
#include "core/utf.hpp"
#include "core/venue_setup.hpp"
#include "platform/platform.hpp"
#include "render/output_window.hpp"
#include "scene3d/scene_pack.hpp"
#include "scene3d/image_decode.hpp"

#include <cstring>
#include <glad/gl.h>

#include <algorithm>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <future>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

namespace {

bool percentSlider(const char* label, float& value, float low, float high) {
    float shown = value * 100.0f;
    ImGui::SetNextItemWidth(-FLT_MIN);
    const bool changed = ui::sliderFloat(label, &shown, low * 100.0f, high * 100.0f, "%.1f %%");
    if (changed) {
        value = shown / 100.0f;
    }
    return changed;
}

Vec2f toCanvas(const ImVec2& mouse, const ImVec2& origin, const ImVec2& size) {
    return {(mouse.x - origin.x) / size.x, (mouse.y - origin.y) / size.y};
}

std::string outputLabel(int index) {
    return std::string(tr("Output")) + " " + std::to_string(index + 1);
}

void drawSwapTiming(const OutputManager& outputs) {
    if (outputs.openCount() < 1) {
        return;
    }
    const TimingSnapshot snapshot = outputs.timing().snapshot();
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", tr("Refresh rate and swap timing"));
    ImGui::SetItemTooltip("%s", tr("Display is the refresh rate the system reports for the screen the window is on, in whole hertz. Measured is how often the swap call returned per second over the last 240 swaps, missed frames included. Drift is how fast the swap time of an output moves away from the first output, in parts per million, with the uncertainty of the estimate. Phase is the average delay after the first output. Outliers are swaps in that window that came more than half a frame early or late."));
    if (ImGui::BeginTable("swapTiming", 6, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoSavedSettings)) {
        ImGui::TableSetupColumn(tr("Output"));
        ImGui::TableSetupColumn(tr("Display"));
        ImGui::TableSetupColumn(tr("Measured"));
        ImGui::TableSetupColumn(tr("Drift"));
        ImGui::TableSetupColumn(tr("Phase"));
        ImGui::TableSetupColumn(tr("Outliers"));
        ImGui::TableHeadersRow();
        for (int i = 0; i < kTimingOutputs; ++i) {
            const OutputTiming& timing = snapshot.outputs[static_cast<size_t>(i)];
            if (!timing.active) {
                continue;
            }
            char text[96];
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(outputLabel(i).c_str());
            ImGui::TableNextColumn();
            if (timing.nominalHz > 0) {
                std::snprintf(text, sizeof(text), "%d Hz", timing.nominalHz);
                ImGui::TextUnformatted(text);
            } else {
                ImGui::TextUnformatted("-");
            }
            ImGui::TableNextColumn();
            if (timing.rateKnown) {
                std::snprintf(text, sizeof(text), "%.2f Hz", timing.measuredHz);
                ImGui::TextUnformatted(text);
            } else {
                ImGui::TextUnformatted("-");
            }
            ImGui::TableNextColumn();
            if (timing.reference) {
                ImGui::TextUnformatted(tr("Reference"));
            } else if (timing.driftKnown) {
                std::snprintf(text, sizeof(text), "%+.0f +/- %.0f ppm", timing.driftPpm, timing.driftErrorPpm);
                ImGui::TextUnformatted(text);
            } else {
                ImGui::TextUnformatted("-");
            }
            ImGui::TableNextColumn();
            if (timing.phaseKnown) {
                std::snprintf(text, sizeof(text), "%+.2f ms", timing.phaseMs);
                ImGui::TextUnformatted(text);
            } else {
                ImGui::TextUnformatted("-");
            }
            ImGui::TableNextColumn();
            if (timing.samples >= 2) {
                std::snprintf(text, sizeof(text), "%d", timing.outliers);
                ImGui::TextUnformatted(text);
            } else {
                ImGui::TextUnformatted("-");
            }
        }
        ImGui::EndTable();
    }
    if (snapshot.warning != TimingWarning::None) {
        ImGui::PushTextWrapPos(0.0f);
        const char* warning = snapshot.warning == TimingWarning::RefreshRatesDiffer
            ? tr("The outputs sit on screens with different refresh rates. The software frame lock cannot keep them in step, so expect tearing or repeated frames on some of them.")
            : tr("The swap times of the outputs drift apart. Film the sync bars to see how far apart the pictures really are.");
        ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "%s", warning);
        ImGui::PopTextWrapPos();
    }
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("Measured when the swap call returns to NyrexVJ, not when the screen changes its picture. Drift of the screens themselves shows only in the sync bars filmed with a camera."));
    ImGui::PopTextWrapPos();
}

float distanceToSegmentSquared(const Vec2f& p, const Vec2f& a, const Vec2f& b) {
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    const float lengthSquared = dx * dx + dy * dy;
    float t = lengthSquared > 0.0f ? ((p.x - a.x) * dx + (p.y - a.y) * dy) / lengthSquared : 0.0f;
    t = std::clamp(t, 0.0f, 1.0f);
    const float ex = a.x + t * dx - p.x;
    const float ey = a.y + t * dy - p.y;
    return ex * ex + ey * ey;
}

void colorControls(OutputColor& color, const char* id) {
    ImGui::PushID(id);
    percentSlider(trId("Red", "cr"), color.red, 0.0f, 1.5f);
    percentSlider(trId("Green", "cg"), color.green, 0.0f, 1.5f);
    percentSlider(trId("Blue", "cb"), color.blue, 0.0f, 1.5f);
    percentSlider(trId("Saturation", "cs"), color.saturation, 0.0f, 2.0f);
    percentSlider(trId("Contrast", "cc"), color.contrast, 0.25f, 2.0f);
    ImGui::SetNextItemWidth(-FLT_MIN);
    ui::sliderFloat(trId("Gamma", "cgm"), &color.gamma, 0.4f, 2.5f, "%.2f");
    percentSlider(trId("Black lift", "ck"), color.black, 0.0f, 0.3f);
    ImGui::SetItemTooltip("%s", tr("Raises black to match a projector that cannot show a deep black"));
    if (std::string(id) == "outputColor") {
        percentSlider(trId("Brightness limit", "cl"), color.limit, 0.2f, 1.0f);
        ImGui::SetItemTooltip("%s", tr("No colour channel of this output goes above this value, for LED walls that are too bright or rooms where people are close to the screen"));
    }
    ImGui::BeginDisabled(isDefaultColor(color));
    if (ImGui::SmallButton(tr("Reset colour"))) {
        color = OutputColor{};
    }
    ImGui::EndDisabled();
    ImGui::PopID();
    normalizeColor(color);
}

std::string megabytes(size_t bytes) {
    char text[32];
    std::snprintf(text, sizeof(text), "%.1f MiB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    return text;
}

}

void App::drawMappingCanvas(OutputSpec& spec, int index) {
    selectedSlice_ = std::clamp(selectedSlice_, 0, sliceCount(spec) - 1);
    OutputMapping& map = sliceMapping(spec, selectedSlice_);
    const bool maskMode = canvasMode_ == 1 && !maskIsImage(map.mask);
    const bool freehand = canvasMode_ == 2;
    int pixelsWide = 0;
    int pixelsHigh = 0;
    const sliceedit::Rect area = sliceView_->outputArea(index, pixelsWide, pixelsHigh);
    const float aspect = std::clamp(area[2] * static_cast<float>(std::max(pixelsWide, 1)) / (area[3] * static_cast<float>(std::max(pixelsHigh, 1))), 0.1f, 20.0f);
    const float width = std::max(160.0f, std::min({ImGui::GetContentRegionAvail().x, aspect > 2.5f ? 1200.0f : 560.0f, 560.0f * aspect}));
    const ImVec2 size(width, width / aspect);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImVec2 end(origin.x + size.x, origin.y + size.y);
    ImGui::InvisibleButton("mapcanvas", size);
    const bool hovered = ImGui::IsItemHovered();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(origin, end, IM_COL32(10, 10, 12, 255));
    draw->PushClipRect(origin, end, true);

    const auto screen = [&](const Vec2f& p) { return ImVec2(origin.x + p.x * size.x, origin.y + p.y * size.y); };
    constexpr int kDiv = 16;
    const std::vector<MeshVertex> mesh = buildMesh(map, kDiv);
    const ImTextureID texture = ui::texId(sliceView_->textureOf(map.source));
    for (int j = 0; j < kDiv; ++j) {
        for (int i = 0; i < kDiv; ++i) {
            const MeshVertex& a = mesh[static_cast<size_t>(j * (kDiv + 1) + i)];
            const MeshVertex& b = mesh[static_cast<size_t>(j * (kDiv + 1) + i + 1)];
            const MeshVertex& c = mesh[static_cast<size_t>((j + 1) * (kDiv + 1) + i + 1)];
            const MeshVertex& d = mesh[static_cast<size_t>((j + 1) * (kDiv + 1) + i)];
            draw->AddImageQuad(texture, screen({a.x, a.y}), screen({b.x, b.y}), screen({c.x, c.y}), screen({d.x, d.y}), ImVec2(a.u, a.v), ImVec2(b.u, b.v), ImVec2(c.u, c.v), ImVec2(d.u, d.v), IM_COL32(255, 255, 255, 230));
        }
    }

    if (!spec.guideImage.empty() && spec.guideOpacity > 0.0f) {
        const unsigned int guide = guideTextureFor(spec.guideImage);
        if (guide != 0) {
            draw->AddImage(ui::texId(guide), origin, end, ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), IM_COL32(255, 255, 255, static_cast<int>(spec.guideOpacity * 255.0f)));
        }
    }
    if (spec.ledColumns > 0 && spec.ledRows > 0) {
        const ImU32 ledColor = IM_COL32(255, 200, 60, 120);
        for (int c = 1; c < spec.ledColumns; ++c) {
            const float x = origin.x + size.x * static_cast<float>(c) / static_cast<float>(spec.ledColumns);
            draw->AddLine(ImVec2(x, origin.y), ImVec2(x, end.y), ledColor);
        }
        for (int r = 1; r < spec.ledRows; ++r) {
            const float y = origin.y + size.y * static_cast<float>(r) / static_cast<float>(spec.ledRows);
            draw->AddLine(ImVec2(origin.x, y), ImVec2(end.x, y), ledColor);
        }
    }

    for (int k = 0; k < sliceCount(spec); ++k) {
        if (k == selectedSlice_ || !sliceShown(spec, k)) {
            continue;
        }
        const OutputMapping& other = sliceMapping(spec, k);
        const ImVec2 outline[4] = {screen(mapPoint(other, 0.0f, 0.0f)), screen(mapPoint(other, 1.0f, 0.0f)), screen(mapPoint(other, 1.0f, 1.0f)), screen(mapPoint(other, 0.0f, 1.0f))};
        draw->AddPolyline(outline, 4, IM_COL32(120, 160, 255, 170), ImDrawFlags_Closed, 1.0f);
        const std::string otherName = sliceName(spec, k);
        draw->AddText(ImVec2(outline[0].x + 4.0f, outline[0].y + 2.0f), IM_COL32(150, 185, 255, 220), otherName.c_str());
    }

    for (const SliceMask& extra : map.extraMasks) {
        if (!maskIsImage(extra) && extra.points.size() >= 3) {
            const std::vector<Vec2f> curve = maskOutline(extra);
            std::vector<ImVec2> outline;
            outline.reserve(curve.size());
            for (const Vec2f& point : curve) {
                outline.push_back(screen(point));
            }
            draw->AddPolyline(outline.data(), static_cast<int>(outline.size()), extra.enabled ? IM_COL32(90, 200, 130, 140) : IM_COL32(120, 120, 120, 120), ImDrawFlags_Closed, 1.0f);
        }
    }
    const SliceMask& shown = map.mask;
    if (maskIsImage(shown)) {
        const MaskImages& images = MaskImages::instance();
        std::string state = shown.image;
        if (!images.error(shown.image).empty()) {
            state += " - " + trMessage(images.error(shown.image));
        } else if (images.loading(shown.image)) {
            state += " - " + std::string(tr("loading"));
        }
        draw->AddText(ImVec2(origin.x + 6.0f, origin.y + 4.0f), shown.enabled ? IM_COL32(90, 255, 140, 235) : IM_COL32(150, 150, 150, 200), state.c_str());
    } else if (!shown.points.empty()) {
        const std::vector<Vec2f> curve = maskOutline(shown);
        std::vector<ImVec2> outline;
        outline.reserve(curve.size());
        for (const Vec2f& point : curve) {
            outline.push_back(screen(point));
        }
        if (maskUsable(shown) && outline.size() >= 3) {
            draw->AddConcavePolyFilled(outline.data(), static_cast<int>(outline.size()), shown.invert ? IM_COL32(255, 70, 70, 55) : IM_COL32(70, 255, 120, 45));
        }
        draw->AddPolyline(outline.data(), static_cast<int>(outline.size()), shown.enabled ? IM_COL32(90, 255, 140, 235) : IM_COL32(150, 150, 150, 200), ImDrawFlags_Closed, 1.5f);
    }
    if (freehand && maskStroke_.size() >= 2) {
        std::vector<ImVec2> stroke;
        stroke.reserve(maskStroke_.size());
        for (const Vec2f& point : maskStroke_) {
            stroke.push_back(screen(point));
        }
        draw->AddPolyline(stroke.data(), static_cast<int>(stroke.size()), IM_COL32(255, 230, 80, 255), ImDrawFlags_None, 2.0f);
    }

    const ImU32 blendColor = IM_COL32(80, 200, 255, 200);
    if (map.blend.left > 0.0f) {
        draw->AddLine(ImVec2(origin.x + map.blend.left * size.x, origin.y), ImVec2(origin.x + map.blend.left * size.x, end.y), blendColor);
    }
    if (map.blend.right > 0.0f) {
        draw->AddLine(ImVec2(end.x - map.blend.right * size.x, origin.y), ImVec2(end.x - map.blend.right * size.x, end.y), blendColor);
    }
    if (map.blend.top > 0.0f) {
        draw->AddLine(ImVec2(origin.x, origin.y + map.blend.top * size.y), ImVec2(end.x, origin.y + map.blend.top * size.y), blendColor);
    }
    if (map.blend.bottom > 0.0f) {
        draw->AddLine(ImVec2(origin.x, end.y - map.blend.bottom * size.y), ImVec2(end.x, end.y - map.blend.bottom * size.y), blendColor);
    }

    const ImU32 lineColor = IM_COL32(255, 140, 30, 220);
    const int columns = map.warpColumns;
    const int rows = map.warpRows;
    std::vector<ImVec2> nodes(static_cast<size_t>(columns) * static_cast<size_t>(rows));
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < columns; ++c) {
            const float s = static_cast<float>(c) / static_cast<float>(columns - 1);
            const float t = static_cast<float>(r) / static_cast<float>(rows - 1);
            nodes[static_cast<size_t>(r) * static_cast<size_t>(columns) + static_cast<size_t>(c)] = screen(mapPoint(map, s, t));
        }
    }
    const bool warpCurves = warpHasHandles(map);
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < columns; ++c) {
            const ImVec2 here = nodes[static_cast<size_t>(r) * static_cast<size_t>(columns) + static_cast<size_t>(c)];
            if (warpCurves) {
                const float s0 = static_cast<float>(c) / static_cast<float>(columns - 1);
                const float t0 = static_cast<float>(r) / static_cast<float>(rows - 1);
                for (int axis = 0; axis < 2; ++axis) {
                    if ((axis == 0 && c + 1 >= columns) || (axis == 1 && r + 1 >= rows)) {
                        continue;
                    }
                    ImVec2 last = here;
                    for (int k = 1; k <= 8; ++k) {
                        const float f = static_cast<float>(k) / 8.0f;
                        const float s = axis == 0 ? s0 + f / static_cast<float>(columns - 1) : s0;
                        const float t = axis == 1 ? t0 + f / static_cast<float>(rows - 1) : t0;
                        const ImVec2 next = screen(mapPoint(map, s, t));
                        draw->AddLine(last, next, lineColor, 1.0f);
                        last = next;
                    }
                }
                continue;
            }
            if (c + 1 < columns) {
                draw->AddLine(here, nodes[static_cast<size_t>(r) * static_cast<size_t>(columns) + static_cast<size_t>(c + 1)], lineColor, 1.0f);
            }
            if (r + 1 < rows) {
                draw->AddLine(here, nodes[static_cast<size_t>((r + 1)) * static_cast<size_t>(columns) + static_cast<size_t>(c)], lineColor, 1.0f);
            }
        }
    }
    selectedWarp_ = selectedWarp_ >= 0 && selectedWarp_ < columns * rows ? selectedWarp_ : -1;
    OutputMapping flatWarp = map;
    resetWarp(flatWarp);
    flatWarp.warpHandles.clear();
    const auto warpBaseStep = [&](int c, int r, int axis) {
        const float s = static_cast<float>(c) / static_cast<float>(columns - 1);
        const float t = static_cast<float>(r) / static_cast<float>(rows - 1);
        const float ds = axis == 0 ? 1.0f / static_cast<float>(columns - 1) : 0.0f;
        const float dt = axis == 1 ? 1.0f / static_cast<float>(rows - 1) : 0.0f;
        const Vec2f a = mapPoint(flatWarp, s, t);
        const Vec2f b = mapPoint(flatWarp, s + ds, t + dt);
        return Vec2f{b.x - a.x, b.y - a.y};
    };
    const auto warpHandlePoint = [&](int index, int handle) {
        const int r = index / columns;
        const int c = index % columns;
        const Vec2f at = mapPoint(map, static_cast<float>(c) / static_cast<float>(columns - 1), static_cast<float>(r) / static_cast<float>(rows - 1));
        const Vec2f m = warpTangent(map, c, r, handle / 2);
        const Vec2f base = warpBaseStep(c, r, handle / 2);
        const float sign = (handle % 2) == 0 ? 1.0f : -1.0f;
        return Vec2f{at.x + sign * (base.x + m.x) / 3.0f, at.y + sign * (base.y + m.y) / 3.0f};
    };

    const auto isCorner = [&](int r, int c) { return (r == 0 || r == rows - 1) && (c == 0 || c == columns - 1); };
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    int hot = -1;
    int hotWarp = -1;
    int hotMask = -1;
    int hotHandle = -1;
    float best = 14.0f * 14.0f;
    const bool curved = maskMode && maskHasCurves(map.mask) && map.mask.handles.size() == map.mask.points.size();
    if (maskMode) {
        for (size_t k = 0; k < map.mask.points.size(); ++k) {
            const ImVec2 p = screen(map.mask.points[k]);
            const float d2 = (p.x - mouse.x) * (p.x - mouse.x) + (p.y - mouse.y) * (p.y - mouse.y);
            if (d2 < best) {
                best = d2;
                hotMask = static_cast<int>(k);
                hotHandle = -1;
            }
            if (curved) {
                for (int side = 0; side < 2; ++side) {
                    const Vec2f offset = side == 0 ? map.mask.handles[k].in : map.mask.handles[k].out;
                    const ImVec2 h = screen({map.mask.points[k].x + offset.x, map.mask.points[k].y + offset.y});
                    const float hd2 = (h.x - mouse.x) * (h.x - mouse.x) + (h.y - mouse.y) * (h.y - mouse.y);
                    if (hd2 < best) {
                        best = hd2;
                        hotMask = -1;
                        hotHandle = static_cast<int>(k) * 2 + side;
                    }
                }
            }
        }
    } else if (!freehand) {
        for (int k = 0; k < 4; ++k) {
            const ImVec2 p = screen(map.corners[static_cast<size_t>(k)]);
            const float d2 = (p.x - mouse.x) * (p.x - mouse.x) + (p.y - mouse.y) * (p.y - mouse.y);
            if (d2 < best) {
                best = d2;
                hot = k;
                hotWarp = -1;
            }
        }
        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < columns; ++c) {
                if (isCorner(r, c)) {
                    continue;
                }
                const ImVec2 p = nodes[static_cast<size_t>(r) * static_cast<size_t>(columns) + static_cast<size_t>(c)];
                const float d2 = (p.x - mouse.x) * (p.x - mouse.x) + (p.y - mouse.y) * (p.y - mouse.y);
                if (d2 < best) {
                    best = d2;
                    hot = -1;
                    hotWarp = r * columns + c;
                }
            }
        }
    }

    if (freehand) {
        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            maskStroke_.clear();
            maskStroke_.push_back(toCanvas(mouse, origin, size));
        } else if (!maskStroke_.empty() && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            Vec2f p = toCanvas(mouse, origin, size);
            p.x = std::clamp(p.x, -0.5f, 1.5f);
            p.y = std::clamp(p.y, -0.5f, 1.5f);
            const Vec2f& last = maskStroke_.back();
            if ((p.x - last.x) * (p.x - last.x) + (p.y - last.y) * (p.y - last.y) > 0.0025f * 0.0025f && maskStroke_.size() < 4096) {
                maskStroke_.push_back(p);
            }
        } else if (!maskStroke_.empty()) {
            if (maskFromStroke(map.mask, maskStroke_)) {
                canvasMode_ = 1;
            }
            maskStroke_.clear();
        }
    } else if (!maskStroke_.empty()) {
        maskStroke_.clear();
    }
    std::vector<Vec2f> anchors;
    if (snapToSlices_) {
        anchors = {{0.0f, 0.0f}, {1.0f, 1.0f}, {0.5f, 0.5f}};
        for (int k = 0; k < sliceCount(spec); ++k) {
            if (k == selectedSlice_ || !sliceShown(spec, k)) {
                continue;
            }
            const OutputMapping& other = sliceMapping(spec, k);
            for (const Vec2f& corner : other.corners) {
                anchors.push_back(corner);
            }
        }
    }
    const float snapRadius = 8.0f / std::max(size.x, 1.0f);
    const bool snapping = !ImGui::GetIO().KeyShift && (snapGrid_ > 0.0f || snapToSlices_);
    const auto snapped = [&](Vec2f p) { return snapping ? snapMapPoint(p, snapGrid_, anchors, snapRadius) : p; };
    const auto inSelection = [&](int k) { return std::find(maskSelection_.begin(), maskSelection_.end(), k) != maskSelection_.end(); };
    if (maskMode && hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && hotMask < 0 && hotHandle < 0) {
        lassoActive_ = true;
        lassoStart_ = toCanvas(mouse, origin, size);
        lassoEnd_ = lassoStart_;
        maskSelection_.clear();
    }
    if (lassoActive_) {
        lassoEnd_ = toCanvas(mouse, origin, size);
        const ImVec2 a = screen(lassoStart_);
        const ImVec2 b = screen(lassoEnd_);
        draw->AddRect(ImVec2(std::min(a.x, b.x), std::min(a.y, b.y)), ImVec2(std::max(a.x, b.x), std::max(a.y, b.y)), IM_COL32(255, 255, 255, 200), 0.0f, 0, 1.0f);
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            lassoActive_ = false;
            const float x0 = std::min(lassoStart_.x, lassoEnd_.x);
            const float x1 = std::max(lassoStart_.x, lassoEnd_.x);
            const float y0 = std::min(lassoStart_.y, lassoEnd_.y);
            const float y1 = std::max(lassoStart_.y, lassoEnd_.y);
            for (size_t k = 0; k < map.mask.points.size(); ++k) {
                const Vec2f& p = map.mask.points[k];
                if (p.x >= x0 && p.x <= x1 && p.y >= y0 && p.y <= y1) {
                    maskSelection_.push_back(static_cast<int>(k));
                }
            }
        }
    }
    if (!maskMode) {
        maskSelection_.clear();
        lassoActive_ = false;
    }
    maskSelection_.erase(std::remove_if(maskSelection_.begin(), maskSelection_.end(), [&](int k) { return k < 0 || k >= static_cast<int>(map.mask.points.size()); }), maskSelection_.end());
    if (maskMode && !maskSelection_.empty() && ImGui::IsWindowFocused() && !ImGui::GetIO().WantTextInput) {
        Vec2f nudge{0.0f, 0.0f};
        const float step = ImGui::GetIO().KeyShift ? 0.01f : 0.001f;
        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) {
            nudge.x = -step;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) {
            nudge.x = step;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) {
            nudge.y = -step;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) {
            nudge.y = step;
        }
        for (int k : maskSelection_) {
            Vec2f& p = map.mask.points[static_cast<size_t>(k)];
            p.x = std::clamp(p.x + nudge.x, -0.5f, 1.5f);
            p.y = std::clamp(p.y + nudge.y, -0.5f, 1.5f);
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Delete) && map.mask.points.size() - maskSelection_.size() >= static_cast<size_t>(kMinMaskPoints)) {
            std::vector<int> order = maskSelection_;
            std::sort(order.rbegin(), order.rend());
            for (int k : order) {
                maskRemovePoint(map.mask, k);
            }
            maskSelection_.clear();
        }
    }
    int hotWarpHandle = -1;
    if (!maskMode && !freehand && warpCurves && selectedWarp_ >= 0) {
        for (int handle = 0; handle < 4; ++handle) {
            const ImVec2 p = screen(warpHandlePoint(selectedWarp_, handle));
            const float d2 = (p.x - mouse.x) * (p.x - mouse.x) + (p.y - mouse.y) * (p.y - mouse.y);
            if (d2 < 7.0f * 7.0f) {
                hotWarpHandle = handle;
                hot = -1;
                hotWarp = -1;
            }
        }
    }
    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        draggedWarpHandle_ = hotWarpHandle;
        if (hotWarp >= 0) {
            selectedWarp_ = hotWarp;
        } else if (hot >= 0) {
            const int cornerRow = hot == 0 || hot == 1 ? 0 : rows - 1;
            const int cornerColumn = hot == 0 || hot == 3 ? 0 : columns - 1;
            selectedWarp_ = cornerRow * columns + cornerColumn;
        }
        draggedPoint_ = hot;
        draggedWarp_ = hotWarp;
        draggedMask_ = hotMask;
        draggedHandle_ = hotHandle;
        groupDragFrom_ = toCanvas(mouse, origin, size);
        if (hotMask >= 0 && !inSelection(hotMask)) {
            maskSelection_.clear();
        }
    }
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        draggedPoint_ = -1;
        draggedWarp_ = -1;
        draggedMask_ = -1;
        draggedHandle_ = -1;
        draggedWarpHandle_ = -1;
    }
    if (draggedWarpHandle_ >= 0 && selectedWarp_ >= 0 && warpCurves) {
        const int r = selectedWarp_ / columns;
        const int c = selectedWarp_ % columns;
        const int axis = draggedWarpHandle_ / 2;
        const float sign = (draggedWarpHandle_ % 2) == 0 ? 1.0f : -1.0f;
        const Vec2f at = mapPoint(map, static_cast<float>(c) / static_cast<float>(columns - 1), static_cast<float>(r) / static_cast<float>(rows - 1));
        const Vec2f p = toCanvas(mouse, origin, size);
        const Vec2f base = warpBaseStep(c, r, axis);
        const Vec2f wanted{3.0f * sign * (p.x - at.x) - base.x, 3.0f * sign * (p.y - at.y) - base.y};
        const Vec2f automatic = warpAutoTangent(map, c, r, axis);
        Vec2f& extra = map.warpHandles[static_cast<size_t>(selectedWarp_) * 2u + static_cast<size_t>(axis)];
        extra = {std::clamp(wanted.x - automatic.x, -0.5f, 0.5f), std::clamp(wanted.y - automatic.y, -0.5f, 0.5f)};
        draggedWarp_ = -1;
        draggedPoint_ = -1;
    }
    if (maskMode && hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right) && hotMask >= 0) {
        maskRemovePoint(map.mask, hotMask);
        draggedMask_ = -1;
        hotMask = -1;
    }
    if (maskMode && hovered && hotMask < 0 && draggedMask_ < 0 && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && map.mask.points.size() < static_cast<size_t>(kMaxMaskPoints)) {
        Vec2f p = toCanvas(mouse, origin, size);
        p.x = std::clamp(p.x, -0.5f, 1.5f);
        p.y = std::clamp(p.y, -0.5f, 1.5f);
        std::vector<Vec2f>& points = map.mask.points;
        size_t insertAt = points.size();
        if (points.size() >= 2) {
            float nearest = FLT_MAX;
            for (size_t k = 0; k < points.size(); ++k) {
                const float d = distanceToSegmentSquared(p, points[k], points[(k + 1) % points.size()]);
                if (d < nearest) {
                    nearest = d;
                    insertAt = k + 1;
                }
            }
        }
        points.insert(points.begin() + static_cast<std::ptrdiff_t>(insertAt), p);
        if (!map.mask.handles.empty()) {
            map.mask.handles.insert(map.mask.handles.begin() + static_cast<std::ptrdiff_t>(insertAt), MaskHandle{});
        }
        if (points.size() >= static_cast<size_t>(kMinMaskPoints)) {
            map.mask.enabled = true;
        }
    }
    if (draggedHandle_ >= 0 && map.mask.handles.size() == map.mask.points.size() && draggedHandle_ / 2 < static_cast<int>(map.mask.points.size())) {
        const size_t k = static_cast<size_t>(draggedHandle_ / 2);
        const Vec2f p = toCanvas(mouse, origin, size);
        const Vec2f offset = {std::clamp(p.x - map.mask.points[k].x, -0.5f, 0.5f), std::clamp(p.y - map.mask.points[k].y, -0.5f, 0.5f)};
        const bool outHandle = (draggedHandle_ % 2) == 1;
        (outHandle ? map.mask.handles[k].out : map.mask.handles[k].in) = offset;
        if (!ImGui::GetIO().KeyAlt) {
            (outHandle ? map.mask.handles[k].in : map.mask.handles[k].out) = {-offset.x, -offset.y};
        }
    } else if (draggedMask_ >= 0 && draggedMask_ < static_cast<int>(map.mask.points.size()) && inSelection(draggedMask_) && maskSelection_.size() > 1) {
        const Vec2f now = toCanvas(mouse, origin, size);
        const Vec2f delta{now.x - groupDragFrom_.x, now.y - groupDragFrom_.y};
        groupDragFrom_ = now;
        for (int k : maskSelection_) {
            Vec2f& p = map.mask.points[static_cast<size_t>(k)];
            p.x = std::clamp(p.x + delta.x, -0.5f, 1.5f);
            p.y = std::clamp(p.y + delta.y, -0.5f, 1.5f);
        }
    } else if (draggedMask_ >= 0 && draggedMask_ < static_cast<int>(map.mask.points.size())) {
        Vec2f p = snapped(toCanvas(mouse, origin, size));
        p.x = std::clamp(p.x, -0.5f, 1.5f);
        p.y = std::clamp(p.y, -0.5f, 1.5f);
        map.mask.points[static_cast<size_t>(draggedMask_)] = p;
    } else if (draggedPoint_ >= 0) {
        Vec2f p = snapped(toCanvas(mouse, origin, size));
        p.x = std::clamp(p.x, -0.5f, 1.5f);
        p.y = std::clamp(p.y, -0.5f, 1.5f);
        map.corners[static_cast<size_t>(draggedPoint_)] = p;
    } else if (draggedWarp_ >= 0 && draggedWarp_ < columns * rows) {
        const int r = draggedWarp_ / columns;
        const int c = draggedWarp_ % columns;
        OutputMapping flat = map;
        resetWarp(flat);
        const Vec2f base = mapPoint(flat, static_cast<float>(c) / static_cast<float>(columns - 1), static_cast<float>(r) / static_cast<float>(rows - 1));
        const Vec2f p = toCanvas(mouse, origin, size);
        map.warp[static_cast<size_t>(draggedWarp_)] = {std::clamp(p.x - base.x, -0.5f, 0.5f), std::clamp(p.y - base.y, -0.5f, 0.5f)};
    }

    if (maskMode) {
        for (size_t k = 0; k < map.mask.points.size(); ++k) {
            const ImVec2 p = screen(map.mask.points[k]);
            const bool active = draggedMask_ == static_cast<int>(k) || inSelection(static_cast<int>(k)) || (draggedMask_ < 0 && hotMask == static_cast<int>(k) && hovered);
            const float half = active ? 6.5f : 5.0f;
            draw->AddCircleFilled(p, half, active ? IM_COL32(255, 255, 255, 255) : IM_COL32(90, 255, 140, 255));
            draw->AddCircle(p, half, IM_COL32(0, 0, 0, 255));
            if (curved) {
                for (int side = 0; side < 2; ++side) {
                    const Vec2f offset = side == 0 ? map.mask.handles[k].in : map.mask.handles[k].out;
                    const ImVec2 h = screen({map.mask.points[k].x + offset.x, map.mask.points[k].y + offset.y});
                    const bool handleActive = draggedHandle_ == static_cast<int>(k) * 2 + side || (draggedHandle_ < 0 && draggedMask_ < 0 && hotHandle == static_cast<int>(k) * 2 + side && hovered);
                    draw->AddLine(p, h, IM_COL32(120, 200, 255, 150), 1.0f);
                    draw->AddRectFilled(ImVec2(h.x - 3.5f, h.y - 3.5f), ImVec2(h.x + 3.5f, h.y + 3.5f), handleActive ? IM_COL32(255, 255, 255, 255) : IM_COL32(120, 200, 255, 255));
                    draw->AddRect(ImVec2(h.x - 3.5f, h.y - 3.5f), ImVec2(h.x + 3.5f, h.y + 3.5f), IM_COL32(0, 0, 0, 255));
                }
            }
        }
    } else if (!freehand) {
        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < columns; ++c) {
                if (isCorner(r, c)) {
                    continue;
                }
                const ImVec2 p = nodes[static_cast<size_t>(r) * static_cast<size_t>(columns) + static_cast<size_t>(c)];
                const bool active = draggedWarp_ == r * columns + c || (draggedWarp_ < 0 && draggedPoint_ < 0 && hotWarp == r * columns + c && hovered);
                draw->AddCircleFilled(p, active ? 6.0f : 4.5f, active ? IM_COL32(255, 255, 255, 255) : IM_COL32(255, 200, 120, 255));
                draw->AddCircle(p, active ? 6.0f : 4.5f, IM_COL32(0, 0, 0, 255));
            }
        }
        if (warpCurves && selectedWarp_ >= 0) {
            const ImVec2 centre = nodes[static_cast<size_t>(selectedWarp_)];
            for (int handle = 0; handle < 4; ++handle) {
                const ImVec2 h = screen(warpHandlePoint(selectedWarp_, handle));
                const bool handleActive = draggedWarpHandle_ == handle || (draggedWarpHandle_ < 0 && hotWarpHandle == handle && hovered);
                draw->AddLine(centre, h, IM_COL32(120, 200, 255, 160), 1.0f);
                draw->AddRectFilled(ImVec2(h.x - 3.5f, h.y - 3.5f), ImVec2(h.x + 3.5f, h.y + 3.5f), handleActive ? IM_COL32(255, 255, 255, 255) : IM_COL32(120, 200, 255, 255));
                draw->AddRect(ImVec2(h.x - 3.5f, h.y - 3.5f), ImVec2(h.x + 3.5f, h.y + 3.5f), IM_COL32(0, 0, 0, 255));
            }
        }
        for (int k = 0; k < 4; ++k) {
            const ImVec2 p = screen(map.corners[static_cast<size_t>(k)]);
            const bool active = draggedPoint_ == k || (draggedPoint_ < 0 && draggedWarp_ < 0 && hot == k && hovered);
            const float half = active ? 8.0f : 6.0f;
            draw->AddRectFilled(ImVec2(p.x - half, p.y - half), ImVec2(p.x + half, p.y + half), active ? IM_COL32(255, 255, 255, 255) : ImGui::ColorConvertFloat4ToU32(ui::kAccent));
            draw->AddRect(ImVec2(p.x - half, p.y - half), ImVec2(p.x + half, p.y + half), IM_COL32(0, 0, 0, 255));
        }
    }
    draw->PopClipRect();
    draw->AddRect(origin, end, IM_COL32(90, 90, 100, 255));
}

void App::pollSliceLayoutLibrary() {
    if (!sliceLayoutStarted_) {
        sliceLayoutStarted_ = true;
        sliceLayoutLoad_ = std::async(std::launch::async, [] {
            SliceLayoutLoad result;
            loadSliceLayoutLibrary(result.list, result.skipped, result.damaged);
            return result;
        });
    }
    if (sliceLayoutLoad_.valid() && sliceLayoutLoad_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        SliceLayoutLoad result = sliceLayoutLoad_.get();
        sliceLayouts_ = std::move(result.list);
        sliceLayoutDamaged_ = result.damaged;
        sliceLayoutSkipped_ = result.skipped;
        sliceLayoutReady_ = true;
    }
}

void App::saveSliceLayoutsLater() {
    if (sliceLayoutSave_.valid()) {
        sliceLayoutSave_.get();
    }
    sliceLayoutSave_ = std::async(std::launch::async, [list = sliceLayouts_] { return saveSliceLayoutLibrary(list); });
}

void App::drawSliceLayouts(OutputSpec& spec) {
    pollSliceLayoutLibrary();
    if (!ui::collapsingHeader(trId("Slice layouts", "hdrSliceLayouts"))) {
        return;
    }
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("A slice layout is a set of picture areas with names, for example left, middle and right. Using one sets the picture area of the slices in order and adds slices when it needs more. Corners, warp, mask, colour and blending of slices that already exist stay as they are."));
    ImGui::PopTextWrapPos();
    const std::vector<SliceLayout>& builtin = builtinSliceLayouts();
    const int builtinCount = static_cast<int>(builtin.size());
    const int total = builtinCount + static_cast<int>(sliceLayouts_.size());
    sliceLayoutPick_ = std::clamp(sliceLayoutPick_, 0, std::max(0, total - 1));
    const bool fromLibrary = sliceLayoutPick_ >= builtinCount;
    const SliceLayout& picked = fromLibrary ? sliceLayouts_[static_cast<size_t>(sliceLayoutPick_ - builtinCount)] : builtin[static_cast<size_t>(sliceLayoutPick_)];
    const std::string shown = fromLibrary ? picked.name : std::string(tr(picked.name.c_str()));
    ImGui::SetNextItemWidth(ui::px(240.0f));
    if (ui::beginCombo(tr("Layout"), shown.c_str())) {
        for (int i = 0; i < total; ++i) {
            const bool own = i >= builtinCount;
            const SliceLayout& entry = own ? sliceLayouts_[static_cast<size_t>(i - builtinCount)] : builtin[static_cast<size_t>(i)];
            if (i == builtinCount && own) {
                ImGui::Separator();
            }
            const std::string label = own ? entry.name : std::string(tr(entry.name.c_str()));
            if (ImGui::Selectable(label.c_str(), i == sliceLayoutPick_)) {
                sliceLayoutPick_ = i;
            }
        }
        ImGui::EndCombo();
    }
    const SliceCoverage coverage = sliceLayoutCoverage(picked);
    char info[160];
    std::snprintf(info, sizeof(info), tr("%d slices. Covered: %.0f%%, covered twice: %.0f%%"), static_cast<int>(picked.cells.size()), coverage.covered * 100.0f, coverage.overlapped * 100.0f);
    ImGui::TextDisabled("%s", info);

    SliceLayout toApply = picked;
    if (!fromLibrary) {
        for (SliceCell& cell : toApply.cells) {
            cell.name = tr(cell.name.c_str());
        }
    }
    if (ImGui::Button(tr("Use the picture areas"))) {
        const SliceApplyResult result = applySliceLayout(spec, toApply, SliceApplyMode::KeepOthers);
        sliceLayoutMessage_ = result.ok ? std::string() : std::string(tr("The layout could not be used."));
        selectedSlice_ = std::clamp(selectedSlice_, 0, sliceCount(spec) - 1);
    }
    ImGui::SetItemTooltip("%s", tr("Slices that the layout does not reach stay as they are."));
    ui::sameLineIfRoom(ui::buttonWidth(tr("Use and remove other slices")));
    if (ImGui::Button(tr("Use and remove other slices"))) {
        const SliceApplyResult result = applySliceLayout(spec, toApply, SliceApplyMode::RemoveOthers);
        sliceLayoutMessage_ = result.ok ? std::string() : std::string(tr("The layout could not be used."));
        selectedSlice_ = std::clamp(selectedSlice_, 0, sliceCount(spec) - 1);
    }
    ImGui::SetItemTooltip("%s", tr("Slices after the last one of the layout are removed, with their warp, mask and colour."));
    if (fromLibrary) {
        ui::sameLineIfRoom(ui::buttonWidth(tr("Delete from the library")));
        if (ImGui::Button(tr("Delete from the library"))) {
            sliceLayouts_.erase(sliceLayouts_.begin() + (sliceLayoutPick_ - builtinCount));
            saveSliceLayoutsLater();
        }
    }

    ImGui::SetNextItemWidth(ui::px(240.0f));
    ImGui::InputText(tr("Name of the layout"), sliceLayoutName_, sizeof(sliceLayoutName_));
    ui::sameLineIfRoom(ui::buttonWidth(tr("Save the slices as a layout")));
    ImGui::BeginDisabled(!sliceLayoutReady_ || sliceLayouts_.size() >= kSliceLayoutMaxLibrary);
    if (ImGui::Button(tr("Save the slices as a layout"))) {
        const std::string name = uniqueSliceLayoutName(sliceLayouts_, sliceLayoutName_[0] != '\0' ? std::string(sliceLayoutName_) : std::string(tr("Slice layout")));
        sliceLayouts_.push_back(sliceLayoutFromOutput(spec, name));
        sliceLayoutPick_ = builtinCount + static_cast<int>(sliceLayouts_.size()) - 1;
        sliceLayoutName_[0] = '\0';
        saveSliceLayoutsLater();
    }
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("%s", tr("Keeps the names and picture areas of the slices of this output. Everything else of the slices is not part of a layout."));
    if (sliceLayoutDamaged_) {
        ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s", tr("The slice layout file could not be read. A copy was kept as slicelayouts.json.damaged."));
    }
    if (sliceLayoutSkipped_ > 0) {
        ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s %d", tr("Layouts of the library that were skipped:"), sliceLayoutSkipped_);
    }
    if (!sliceLayoutMessage_.empty()) {
        ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s", sliceLayoutMessage_.c_str());
    }
    ImGui::TextDisabled("%s", tr("The library is saved as slicelayouts.json in the user data folder."));
}

void App::drawOutputSlices(OutputSpec& spec) {
    if (ui::section(tr("Slices of this output"))) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("A slice shows a part of the picture in a part of this output. Add slices to feed several surfaces from one output. Later slices are drawn on top of earlier ones."));
        ImGui::PopTextWrapPos();
        selectedSlice_ = std::clamp(selectedSlice_, 0, sliceCount(spec) - 1);
        const int count = sliceCount(spec);
        const float available = ImGui::GetContentRegionAvail().x;
        float used = 0.0f;
        for (int i = 0; i < count; ++i) {
            const std::string label = sliceName(spec, i);
            const float width = ImGui::CalcTextSize(label.c_str()).x + 18.0f;
            if (i > 0 && used + width + ImGui::GetStyle().ItemSpacing.x <= available) {
                ImGui::SameLine();
                used += width + ImGui::GetStyle().ItemSpacing.x;
            } else {
                used = width;
            }
            const bool hidden = !sliceShown(spec, i);
            ImGui::PushID(i);
            if (hidden) {
                ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.5f);
            }
            if (ImGui::Selectable(label.c_str(), selectedSlice_ == i, 0, ImVec2(width, 0.0f))) {
                selectedSlice_ = i;
                draggedPoint_ = -1;
                draggedWarp_ = -1;
                draggedMask_ = -1;
                draggedHandle_ = -1;
                maskStroke_.clear();
            }
            if (hidden) {
                ImGui::PopStyleVar();
            }
            ImGui::PopID();
        }
        ImGui::BeginDisabled(count >= kMaxSlices);
        if (ImGui::SmallButton(tr("Add slice")) && addSlice(spec)) {
            selectedSlice_ = sliceCount(spec) - 1;
        }
        ui::sameLineIfRoom(ui::buttonWidth(tr("Duplicate")));
        if (ImGui::SmallButton(tr("Duplicate")) && duplicateSlice(spec, selectedSlice_)) {
            selectedSlice_ = sliceCount(spec) - 1;
        }
        ImGui::EndDisabled();
        ui::sameLineIfRoom(ui::buttonWidth(tr("Remove")));
        ImGui::BeginDisabled(count <= 1);
        if (ImGui::SmallButton(tr("Remove")) && removeSlice(spec, selectedSlice_)) {
            selectedSlice_ = std::clamp(selectedSlice_, 0, sliceCount(spec) - 1);
        }
        ui::sameLineIfRoom(ui::buttonWidth(tr("Move to output...")));
        if (ImGui::SmallButton(tr("Move to output..."))) {
            ImGui::OpenPopup("##sliceToOutput");
        }
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("%s", tr("Moves this slice to another output."));
        if (ImGui::BeginPopup("##sliceToOutput")) {
            auto& all = outputs_.specs();
            for (int o = 0; o < kMaxOutputs; ++o) {
                OutputSpec& other = all[static_cast<size_t>(o)];
                if (&other == &spec) {
                    continue;
                }
                const std::string label = outputLabel(o) + (other.enabled || o == 0 ? std::string() : std::string(" (") + tr("off") + ")");
                if (ImGui::MenuItem(label.c_str(), nullptr, false, sliceCount(other) < kMaxSlices) && moveSliceToOutput(spec, selectedSlice_, other)) {
                    selectedSlice_ = std::clamp(selectedSlice_, 0, sliceCount(spec) - 1);
                    toast(std::string(tr("Slice moved to ")) + outputLabel(o));
                }
            }
            ImGui::EndPopup();
        }
        const bool repeatKey = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::GetIO().WantTextInput && ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_D, false);
        ImGui::BeginDisabled(count >= kMaxSlices);
        if ((ImGui::SmallButton(tr("Repeat")) || (repeatKey && count < kMaxSlices)) && repeatSlice(spec, selectedSlice_)) {
            selectedSlice_ = sliceCount(spec) - 1;
        }
        ImGui::SetItemTooltip("%s", tr("Ctrl+D. Makes a copy next to this slice, moved by its own width in the picture and on the output, for rows of equal screens."));
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(selectedSlice_ < 2);
        if (ImGui::ArrowButton("##sliceUp", ImGuiDir_Left) && moveSlice(spec, selectedSlice_, -1)) {
            --selectedSlice_;
        }
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("%s", tr("Draw this slice earlier, so later slices cover it"));
        ImGui::SameLine();
        ImGui::BeginDisabled(selectedSlice_ < 1 || selectedSlice_ >= count - 1);
        if (ImGui::ArrowButton("##sliceDown", ImGuiDir_Right) && moveSlice(spec, selectedSlice_, 1)) {
            ++selectedSlice_;
        }
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("%s", tr("Draw this slice later, on top of the others"));
        {
            OutputMapping& active = sliceMapping(spec, selectedSlice_);
            if (ImGui::SmallButton(tr("Center"))) {
                centerSlice(active);
            }
            ImGui::SetItemTooltip("%s", tr("Moves the slice to the middle of the output without changing its size or shape"));
            ui::sameLineIfRoom(ui::buttonWidth(trId("Mirror left/right", "sliceMirrorX")));
            if (ImGui::SmallButton(trId("Mirror left/right", "sliceMirrorX"))) {
                mirrorSlicePosition(active, true);
            }
            ImGui::SetItemTooltip("%s", tr("Moves the slice to the mirrored place on the output. The picture itself is not flipped."));
            ui::sameLineIfRoom(ui::buttonWidth(trId("Mirror up/down", "sliceMirrorY")));
            if (ImGui::SmallButton(trId("Mirror up/down", "sliceMirrorY"))) {
                mirrorSlicePosition(active, false);
            }
            ui::sameLineIfRoom(ui::buttonWidth(tr("Match input")));
            if (ImGui::SmallButton(tr("Match input"))) {
                fitSliceToInput(active);
            }
            ImGui::SetItemTooltip("%s", tr("Puts the output corners exactly where the input area is, so the slice shows the picture one to one"));
            ImGui::BeginDisabled(isPolySlice(active));
            if (ImGui::SmallButton(tr("Turn left"))) {
                turnSlice(active, false);
            }
            ImGui::SetItemTooltip("%s", tr("Turns the picture of this slice by 90 degrees, for a screen that hangs on its side. With a portrait composition, also turn on Fill the whole window."));
            ui::sameLineIfRoom(ui::buttonWidth(tr("Turn right")));
            if (ImGui::SmallButton(tr("Turn right"))) {
                turnSlice(active, true);
            }
            ImGui::SetItemTooltip("%s", tr("Turns the picture of this slice by 90 degrees, for a screen that hangs on its side. With a portrait composition, also turn on Fill the whole window."));
            ImGui::EndDisabled();
        }
        if (selectedSlice_ == 0 && count > 1) {
            ImGui::Checkbox(tr("Show this slice"), &spec.firstSliceShown);
        }
        if (selectedSlice_ > 0) {
            OutputSlice& slice = spec.slices[static_cast<size_t>(selectedSlice_ - 1)];
            char buffer[48];
            utf::copyTo(buffer, slice.name);
            ImGui::SetNextItemWidth(ui::px(170.0f));
            if (ImGui::InputText("##slicename", buffer, sizeof(buffer))) {
                slice.name = buffer;
            }
            ui::sameLineIfRoom(ui::checkboxWidth(tr("Show this slice")));
            ImGui::Checkbox(tr("Show this slice"), &slice.enabled);
        }
        if (ImGui::TreeNode(tr("Slice groups"))) {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled("%s", tr("Groups keep slices together: turn them on and off at once, give them one colour, or let a Slice Transform work on a group."));
            ImGui::PopTextWrapPos();
            const std::uint32_t current = sliceIdOf(spec, selectedSlice_);
            int removeGroup = -1;
            for (int g = 0; g < static_cast<int>(spec.sliceGroups.size()); ++g) {
                SliceGroup& group = spec.sliceGroups[static_cast<size_t>(g)];
                ImGui::PushID(g);
                bool member = sliceInGroup(spec, g, current);
                if (ImGui::Checkbox("##member", &member)) {
                    setSliceInGroup(spec, g, current, member);
                }
                ImGui::SetItemTooltip("%s", tr("The selected slice belongs to this group"));
                ImGui::SameLine();
                char name[48];
                utf::copyTo(name, group.name);
                ImGui::SetNextItemWidth(ui::px(130.0f));
                if (ImGui::InputText("##groupName", name, sizeof(name))) {
                    group.name = name;
                }
                ImGui::SameLine();
                ImGui::Text("%zu", group.ids.size());
                ui::sameLineIfRoom(ui::buttonWidth(tr("On")));
                if (ImGui::SmallButton(tr("On"))) {
                    setGroupEnabled(spec, g, true);
                }
                ui::sameLineIfRoom(ui::buttonWidth(tr("Off")));
                if (ImGui::SmallButton(tr("Off"))) {
                    setGroupEnabled(spec, g, false);
                }
                ui::sameLineIfRoom(ui::buttonWidth(tr("Same colour")));
                if (ImGui::SmallButton(tr("Same colour"))) {
                    setGroupColor(spec, g, sliceMapping(spec, selectedSlice_).sliceColor);
                }
                ImGui::SetItemTooltip("%s", tr("Gives every slice of the group the colour settings of the selected slice"));
                ui::sameLineIfRoom(ui::buttonWidth(tr("Delete")));
                if (ImGui::SmallButton(tr("Delete"))) {
                    removeGroup = g;
                }
                ImGui::PopID();
            }
            if (removeGroup >= 0) {
                spec.sliceGroups.erase(spec.sliceGroups.begin() + removeGroup);
            }
            ImGui::BeginDisabled(static_cast<int>(spec.sliceGroups.size()) >= kMaxSliceGroups);
            if (ImGui::SmallButton(tr("New group with the selected slice"))) {
                const int made = addSliceGroup(spec, std::string());
                setSliceInGroup(spec, made, current, true);
            }
            ImGui::EndDisabled();
            ImGui::TreePop();
        }
        {
            OutputMapping& sourced = sliceMapping(spec, selectedSlice_);
            routing::Source current;
            const bool own = !sourced.source.empty() && routing::parseSourceName(sourced.source, current);
            const bool fromPreview = sourced.source == kPreviewSliceSource;
            const bool fromOutput = sourced.source.rfind(kOutputSliceSourcePrefix, 0) == 0;
            const std::string outputLabel = fromOutput ? std::string(tr("Output")) + " " + sourced.source.substr(std::strlen(kOutputSliceSourcePrefix)) : std::string();
            ui::fieldLabel(tr("Picture from"));
            ImGui::SetNextItemWidth(ui::px(220.0f));
            if (ui::beginCombo("##sliceSource", fromOutput ? outputLabel.c_str() : (fromPreview ? tr("Preview") : (own ? routing::senderLabel(current).c_str() : tr("Composition"))))) {
                if (ImGui::Selectable(tr("Composition"), !own && !fromPreview)) {
                    sourced.source.clear();
                }
                if (ImGui::Selectable(tr("Preview"), fromPreview)) {
                    sourced.source = kPreviewSliceSource;
                }
                for (int o = 0; o < kMaxOutputs; ++o) {
                    if (o == selectedOutput_) {
                        continue;
                    }
                    const std::string name = std::string(kOutputSliceSourcePrefix) + std::to_string(o + 1);
                    const std::string label = std::string(tr("Output")) + " " + std::to_string(o + 1);
                    if (ImGui::Selectable(label.c_str(), sourced.source == name)) {
                        sourced.source = name;
                    }
                }
                for (const routing::Source& choice : routing::senderChoices()) {
                    if (choice.kind == routing::SourceKind::Master) {
                        continue;
                    }
                    if (ImGui::Selectable(routing::senderLabel(choice).c_str(), own && current == choice)) {
                        sourced.source = routing::sourceName(choice);
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::SetItemTooltip("%s", tr("A slice can show one layer or one group instead of the whole composition, for example the drums on the side screens. The picture is taken before the master effects."));
        }
        if (ImGui::TreeNode(tr("Polygon slice"))) {
            OutputMapping& poly = sliceMapping(spec, selectedSlice_);
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled("%s", tr("Each point takes the picture at its input point and puts it at its output point."));
            ImGui::PopTextWrapPos();
            struct Shape {
                const char* label;
                int corners;
                bool star;
            };
            const Shape shapes[] = {{tr("Triangle"), 3, false}, {tr("Pentagon"), 5, false}, {tr("Hexagon"), 6, false}, {tr("Star"), 5, true}, {tr("Circle"), 24, false}};
            for (size_t k = 0; k < sizeof(shapes) / sizeof(shapes[0]); ++k) {
                if (k > 0) {
                    ui::sameLineIfRoom(ui::buttonWidth(shapes[k].label));
                }
                if (ImGui::SmallButton(shapes[k].label)) {
                    makePolySlice(poly, shapes[k].corners, shapes[k].star);
                }
            }
            if (isPolySlice(poly)) {
                if (ImGui::SmallButton(tr("Back to a rectangle"))) {
                    poly.polyIn.clear();
                    poly.polyOut.clear();
                }
                ui::sameLineIfRoom(ui::buttonWidth(tr("Output like input")));
                if (ImGui::SmallButton(tr("Output like input"))) {
                    poly.polyOut = poly.polyIn;
                }
                ui::sameLineIfRoom(ui::buttonWidth(tr("Add a point")));
                ImGui::BeginDisabled(poly.polyOut.size() >= static_cast<size_t>(kMaxPolyPoints));
                if (ImGui::SmallButton(tr("Add a point"))) {
                    const Vec2f a = poly.polyIn.back();
                    const Vec2f b = poly.polyIn.front();
                    const Vec2f c = poly.polyOut.back();
                    const Vec2f d = poly.polyOut.front();
                    poly.polyIn.push_back({(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f});
                    poly.polyOut.push_back({(c.x + d.x) * 0.5f, (c.y + d.y) * 0.5f});
                }
                ImGui::EndDisabled();
                int removePoint = -1;
                if (ImGui::BeginTable("##polyPoints", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_RowBg)) {
                    ImGui::TableSetupColumn("#", ImGuiTableColumnFlags_WidthFixed);
                    ImGui::TableSetupColumn(tr("Input (picture)"));
                    ImGui::TableSetupColumn(tr("Output"));
                    ImGui::TableHeadersRow();
                    for (size_t k = 0; k < poly.polyOut.size(); ++k) {
                        ImGui::PushID(static_cast<int>(k));
                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0);
                        ImGui::BeginDisabled(poly.polyOut.size() <= 3);
                        if (ImGui::SmallButton("x")) {
                            removePoint = static_cast<int>(k);
                        }
                        ImGui::EndDisabled();
                        ImGui::TableSetColumnIndex(1);
                        ImGui::SetNextItemWidth(-FLT_MIN);
                        ImGui::DragFloat2("##in", &poly.polyIn[k].x, 0.001f, -0.5f, 1.5f, "%.3f");
                        ImGui::TableSetColumnIndex(2);
                        ImGui::SetNextItemWidth(-FLT_MIN);
                        ImGui::DragFloat2("##out", &poly.polyOut[k].x, 0.001f, -0.5f, 1.5f, "%.3f");
                        ImGui::PopID();
                    }
                    ImGui::EndTable();
                }
                if (removePoint >= 0) {
                    poly.polyIn.erase(poly.polyIn.begin() + removePoint);
                    poly.polyOut.erase(poly.polyOut.begin() + removePoint);
                }
                ImGui::TextDisabled("%s", tr("0,0 is the top left. Warp and edge blending do not apply to a polygon slice."));
            }
            ImGui::TreePop();
        }
        if (ImGui::TreeNode(tr("Slice grid"))) {
            ImGui::SetNextItemWidth(ui::px(70.0f));
            ImGui::InputInt(trId("Columns", "sliceGridC"), &sliceGridColumns_);
            ui::sameLineIfRoom(ui::labelledWidth(ui::px(70.0f), trId("Rows", "sliceGridR")));
            ImGui::SetNextItemWidth(ui::px(70.0f));
            ImGui::InputInt(trId("Rows", "sliceGridR"), &sliceGridRows_);
            sliceGridColumns_ = std::clamp(sliceGridColumns_, 1, kMaxSlices);
            sliceGridRows_ = std::clamp(sliceGridRows_, 1, kMaxSlices);
            const bool fits = sliceGridColumns_ * sliceGridRows_ <= kMaxSlices;
            ImGui::BeginDisabled(!fits);
            if (ImGui::Button(tr("Make slice grid")) && splitIntoSliceGrid(spec, sliceGridColumns_, sliceGridRows_)) {
                selectedSlice_ = 0;
            }
            ImGui::EndDisabled();
            ImGui::SetItemTooltip("%s", tr("Replaces all slices of this output with a grid of equal slices, each showing its own part of the picture."));
            if (!fits) {
                ImGui::TextDisabled("%s %d", tr("At most slices per output:"), kMaxSlices);
            }
            ImGui::TreePop();
        }
        if (ImGui::TreeNode(tr("Guide image and LED grid"))) {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled("%s", tr("Only shown here in the editor, never on the output. Use a photo or plan of the stage to place the slices."));
            ImGui::PopTextWrapPos();
            if (guideInput_[0] == '\0' && !spec.guideImage.empty()) {
                utf::copyTo(guideInput_, spec.guideImage);
            }
            ImGui::SetNextItemWidth(ui::px(-90.0f));
            ImGui::InputTextWithHint("##guidePath", tr("Image file path"), guideInput_, sizeof(guideInput_));
            ImGui::SameLine();
            browseButton("guidePathBrowse", guideInput_, sizeof(guideInput_), platform::PickKind::OpenFile, "Pictures", "*.png;*.jpg;*.jpeg;*.bmp;*.tga");
            ui::sameLineIfRoom(ui::buttonWidth(trId("Use", "guideUse")));
            if (ImGui::Button(trId("Use", "guideUse"))) {
                spec.guideImage = guideInput_;
            }
            if (!spec.guideImage.empty()) {
                ImGui::SetNextItemWidth(ui::px(160.0f));
                float opacity = spec.guideOpacity;
                if (ImGui::SliderFloat(tr("Guide opacity"), &opacity, 0.0f, 1.0f, "%.2f")) {
                    spec.guideOpacity = opacity;
                }
                ui::sameLineIfRoom(ui::buttonWidth(trId("Remove", "guideRemove")));
                if (ImGui::SmallButton(trId("Remove", "guideRemove"))) {
                    spec.guideImage.clear();
                    guideInput_[0] = '\0';
                }
                if (!guideError_.empty() && guideLoaded_ == spec.guideImage) {
                    ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.3f, 1.0f), "%s", trMessage(guideError_).c_str());
                }
            }
            ImGui::TextUnformatted(tr("LED panels"));
            ImGui::SameLine();
            ImGui::SetNextItemWidth(ui::px(70.0f));
            ImGui::InputInt(trId("Across", "ledC"), &spec.ledColumns);
            ui::sameLineIfRoom(ui::labelledWidth(ui::px(70.0f), trId("Down", "ledR")));
            ImGui::SetNextItemWidth(ui::px(70.0f));
            ImGui::InputInt(trId("Down", "ledR"), &spec.ledRows);
            spec.ledColumns = std::clamp(spec.ledColumns, 0, 64);
            spec.ledRows = std::clamp(spec.ledRows, 0, 64);
            ImGui::SetItemTooltip("%s", tr("Draws the borders of the LED panels over the canvas, for example 8 across and 4 down. 0 turns it off."));
            ImGui::TreePop();
        }
        drawSliceLayouts(spec);
    }
}

unsigned int App::guideTextureFor(const std::string& path) {
    if (guideJob_.valid() && guideJob_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        std::pair<SceneImage, std::string> result = guideJob_.get();
        guideLoaded_ = guidePending_;
        guideError_ = result.second;
        if (guideTexture_ != 0) {
            glDeleteTextures(1, &guideTexture_);
            guideTexture_ = 0;
        }
        if (result.second.empty() && result.first.width > 0) {
            glGenTextures(1, &guideTexture_);
            glBindTexture(GL_TEXTURE_2D, guideTexture_);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, result.first.width, result.first.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, result.first.rgba.data());
            glBindTexture(GL_TEXTURE_2D, 0);
        }
    }
    if (path != guideLoaded_ && !guideJob_.valid()) {
        guidePending_ = path;
        guideJob_ = std::async(std::launch::async, [path]() {
            std::pair<SceneImage, std::string> result;
            std::ifstream in(std::filesystem::u8path(path), std::ios::binary);
            if (!in) {
                result.second = "The guide image could not be opened";
                return result;
            }
            std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            if (bytes.empty() || bytes.size() > 64u * 1024u * 1024u) {
                result.second = "The guide image is empty or larger than 64 MiB";
                return result;
            }
            std::string error;
            if (!decodeMediaImage(bytes.data(), bytes.size(), 4096, 64u * 1024u * 1024u, result.first, error)) {
                result.second = error.empty() ? std::string("The guide image could not be read") : error;
            }
            return result;
        });
    }
    return path == guideLoaded_ ? guideTexture_ : 0;
}

void App::drawMaskImage(SliceMask& mask) {
    ImGui::TextUnformatted(tr("Mask from image"));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("Uses a picture as the mask: bright or opaque parts show the slice, dark or transparent parts hide it. The picture is stretched over the whole output. PNG, JPG, BMP and TGA up to 16 MiB."));
    ImGui::PopTextWrapPos();
    MaskImages& images = MaskImages::instance();
    if (maskIsImage(mask)) {
        ImGui::TextUnformatted(mask.image.c_str());
        const std::string failure = images.error(mask.image);
        if (!failure.empty()) {
            ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.3f, 1.0f), "%s", trMessage(failure).c_str());
        } else if (images.loading(mask.image)) {
            ImGui::TextDisabled("%s", tr("loading"));
        } else if (images.get(mask.image)) {
            ImGui::TextDisabled("%s", tr("Mask image loaded"));
        }
        if (ImGui::SmallButton(tr("Reload image"))) {
            images.reload(mask.image);
        }
        ui::sameLineIfRoom(ui::buttonWidth(tr("Remove image")));
        if (ImGui::SmallButton(tr("Remove image"))) {
            mask.image.clear();
            mask.enabled = mask.points.size() >= static_cast<size_t>(kMinMaskPoints) && mask.enabled;
        }
    }
    ImGui::SetNextItemWidth(ui::px(-90.0f));
    ImGui::InputTextWithHint("##maskImagePath", tr("Image file path"), maskImagePath_, sizeof(maskImagePath_));
    ImGui::SetItemTooltip("%s", tr("Full path of a picture on this computer. It is copied into the mask folder of NyrexVJ, so the original can be moved afterwards."));
    ImGui::SameLine();
    browseButton("maskImagePathBrowse", maskImagePath_, sizeof(maskImagePath_), platform::PickKind::OpenFile, "Pictures", "*.png;*.jpg;*.jpeg;*.bmp;*.tga;*.svg");
    ui::sameLineIfRoom(ui::buttonWidth(tr("Use image")));
    ImGui::BeginDisabled(maskImagePath_[0] == '\0');
    if (ImGui::Button(tr("Use image"))) {
        std::string name;
        std::string error;
        if (images.importFile(maskImagePath_, name, error)) {
            mask.image = name;
            mask.enabled = true;
            maskImagePath_[0] = '\0';
            canvasMode_ = 1;
            toast(std::string(tr("Mask image imported: ")) + name);
        } else {
            warn(trMessage(error));
        }
    }
    ImGui::EndDisabled();
}

void App::drawSliceMask(OutputMapping& map) {
    ui::sectionHeader(tr("Mask"));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("Cuts the slice to a shape, for example around a screen or a pillar. Choose Mask above the canvas, then drag the green points, double-click to add a point and right-click a point to remove it. Choose Freehand to draw the shape with the mouse."));
    ImGui::PopTextWrapPos();
    {
        const int total = 1 + static_cast<int>(map.extraMasks.size());
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(tr("Masks"));
        ImGui::SameLine();
        ImGui::TextDisabled("1/%d", total);
        ImGui::SetItemTooltip("%s", tr("The mask you edit is always number 1. Next swaps it with the next mask. All masks cut the slice together, so an inverted mask makes a hole."));
        ui::sameLineIfRoom(ui::buttonWidth(trId("Next", "maskNext")));
        ImGui::BeginDisabled(total < 2);
        if (ImGui::SmallButton(trId("Next", "maskNext"))) {
            std::rotate(map.extraMasks.begin(), map.extraMasks.begin() + 1, map.extraMasks.end());
            std::swap(map.mask, map.extraMasks.back());
            draggedMask_ = -1;
            draggedHandle_ = -1;
        }
        ImGui::EndDisabled();
        ui::sameLineIfRoom(ui::buttonWidth(trId("Add mask", "maskAdd")));
        ImGui::BeginDisabled(map.extraMasks.size() >= kMaxExtraMasks);
        if (ImGui::SmallButton(trId("Add mask", "maskAdd"))) {
            map.extraMasks.push_back(map.mask);
            map.mask = maskRectangle(0.3f, 0.3f, 0.7f, 0.7f);
            map.mask.invert = true;
            canvasMode_ = 1;
            draggedMask_ = -1;
        }
        ImGui::EndDisabled();
        ui::sameLineIfRoom(ui::buttonWidth(trId("Remove this mask", "maskRemove")));
        ImGui::BeginDisabled(total < 2);
        if (ImGui::SmallButton(trId("Remove this mask", "maskRemove"))) {
            map.mask = map.extraMasks.back();
            map.extraMasks.pop_back();
            draggedMask_ = -1;
        }
        ImGui::EndDisabled();
    }
    SliceMask& mask = map.mask;
    const auto preset = [&](const SliceMask& shape) {
        const float feather = mask.feather;
        const bool invert = mask.invert;
        mask = shape;
        mask.feather = feather;
        mask.invert = invert;
        mask.enabled = true;
        canvasMode_ = 1;
    };
    bool enabled = mask.enabled;
    if (ImGui::Checkbox(tr("Use mask"), &enabled)) {
        if (enabled && !maskIsImage(mask) && mask.points.size() < static_cast<size_t>(kMinMaskPoints)) {
            preset(maskRectangle(0.1f, 0.1f, 0.9f, 0.9f));
        }
        mask.enabled = enabled;
        if (enabled) {
            canvasMode_ = 1;
        }
    }
    ui::sameLineIfRoom(ui::checkboxWidth(tr("Invert")));
    ImGui::Checkbox(tr("Invert"), &mask.invert);
    ImGui::SetItemTooltip("%s", tr("Hides the inside of the shape and shows the rest"));
    if (ImGui::SmallButton(tr("Rectangle"))) {
        preset(maskRectangle(0.1f, 0.1f, 0.9f, 0.9f));
    }
    ui::sameLineIfRoom(ui::buttonWidth(tr("Ellipse")));
    if (ImGui::SmallButton(tr("Ellipse"))) {
        preset(maskEllipse(0.5f, 0.5f, 0.45f, 0.45f, 32));
    }
    ui::sameLineIfRoom(ui::buttonWidth(tr("Triangle")));
    if (ImGui::SmallButton(tr("Triangle"))) {
        preset(maskPolygon(0.5f, 0.55f, 0.45f, 0.45f, 3));
    }
    ui::sameLineIfRoom(ui::buttonWidth(tr("Hexagon")));
    if (ImGui::SmallButton(tr("Hexagon"))) {
        preset(maskPolygon(0.5f, 0.5f, 0.45f, 0.45f, 6));
    }
    ui::sameLineIfRoom(ui::buttonWidth(tr("Freehand")));
    ImGui::PushID("maskFreehand");
    if (ImGui::SmallButton(tr("Freehand"))) {
        mask.image.clear();
        canvasMode_ = 2;
    }
    ImGui::PopID();
    ImGui::SetItemTooltip("%s", tr("Draw the shape with the mouse on the canvas. It is simplified to at most 32 points that you can edit afterwards."));
    ui::sameLineIfRoom(ui::buttonWidth(tr("Add point")));
    ImGui::BeginDisabled(maskIsImage(mask) || mask.points.size() >= static_cast<size_t>(kMaxMaskPoints));
    if (ImGui::SmallButton(tr("Add point"))) {
        maskInsertPoint(mask);
        canvasMode_ = 1;
    }
    ImGui::EndDisabled();
    ui::sameLineIfRoom(ui::buttonWidth(tr("Clear")));
    if (ImGui::SmallButton(tr("Clear"))) {
        mask.points.clear();
        mask.handles.clear();
        mask.image.clear();
        mask.enabled = false;
    }
    if (!maskIsImage(mask)) {
        ImGui::SameLine();
        ImGui::TextDisabled("%d / %d", static_cast<int>(mask.points.size()), kMaxMaskPoints);
        ImGui::BeginDisabled(mask.points.size() < static_cast<size_t>(kMinMaskPoints));
        if (ImGui::SmallButton(tr("Smooth edges"))) {
            maskSmooth(mask, 1.0f);
            canvasMode_ = 1;
        }
        ImGui::SetItemTooltip("%s", tr("Turns the corners into curves. Drag the blue squares to bend each edge. Hold Alt to move one handle on its own."));
        ImGui::EndDisabled();
        ui::sameLineIfRoom(ui::buttonWidth(tr("Straight edges")));
        ImGui::BeginDisabled(!maskHasCurves(mask));
        if (ImGui::SmallButton(tr("Straight edges"))) {
            maskClearCurves(mask);
        }
        ImGui::EndDisabled();
    }
    percentSlider(trId("Soft edge", "maskFeather"), mask.feather, 0.0f, kMaxMaskFeather);
    ImGui::SetItemTooltip("%s", tr("Softens the edge of the mask, in percent of the picture height"));
    drawMaskImage(mask);
    normalizeMask(mask);
}

void App::drawOutputColor(OutputSpec& spec, int index) {
    if (ui::section(tr("Colour of this output"))) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Matches the colour of this projector to its neighbours. It applies to all slices of this output but not to the test pattern."));
        ImGui::PopTextWrapPos();
        colorControls(spec.color, "outputColor");
    }
    if (ui::section(tr("Display of this output"))) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Tells NyrexVJ what this screen or projector expects. The default is sRGB with Rec.709 colours and changes nothing. Other settings convert the picture for this output only. PQ and HLG write an HDR signal into this window, the operating system and the screen are not told about it."));
        ImGui::PopTextWrapPos();
        ImGui::PushID("outputDisplay");
        ui::rowLabel(tr("Colour gamut"));
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ui::beginCombo("##gamut", tr(primariesLabel(spec.display.gamut)))) {
            const Primaries choices[] = {Primaries::Rec709, Primaries::DisplayP3, Primaries::Rec2020};
            for (const Primaries choice : choices) {
                if (ImGui::Selectable(tr(primariesLabel(choice)), choice == spec.display.gamut)) {
                    spec.display.gamut = choice;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("The colours the screen can show. Pick Display P3 or Rec.2020 only if the screen really is set to that gamut, otherwise colours look too dull."));
        ui::rowLabel(tr("Transfer"));
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ui::beginCombo("##transfer", tr(transferLabel(spec.display.transfer)))) {
            for (int i = 0; i < kOutputTransferCount; ++i) {
                const Transfer choice = outputTransferAt(i);
                if (ImGui::Selectable(tr(transferLabel(choice)), choice == spec.display.transfer)) {
                    if (isHdrSignal(choice) && !isHdrSignal(spec.display.transfer)) {
                        spec.display.gamut = Primaries::Rec2020;
                    }
                    spec.display.transfer = choice;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("The brightness curve of the screen. Most monitors use sRGB, many video projectors and TVs use gamma 2.4. PQ and HLG are HDR signals: SDR white is placed at 203 nits (BT.2408). Use them only for a screen, LED processor or capture device that is set by hand to take PQ or HLG on this input."));
        if (ImGui::Checkbox(tr("Ask for 10 bits per channel"), &spec.tenBit) && outputs_.isOpen(index)) {
            const bool full = outputs_.isFullscreen(index);
            outputs_.close(index);
            spec.fullscreen = full;
            outputs_.open(index, window_);
        }
        ImGui::SetItemTooltip("%s", tr("Opens the window of this output with a 10 bit frame buffer if the driver offers one. The picture of NyrexVJ stays 8 bit; 10 bits help the PQ and HLG curves and the display conversion to show fewer bands. The window is opened again when you change this."));
        ImGui::PopID();
        ImGui::BeginDisabled(spec.display.isDefault());
        if (ImGui::SmallButton(tr("Reset display"))) {
            spec.display = DisplayColor{};
        }
        ImGui::EndDisabled();
        spec.display = sanitized(spec.display);
        ImGui::PushTextWrapPos(0.0f);
        const DisplayPath* path = outputs_.displayPath(index);
        if (path != nullptr) {
            ImGui::TextDisabled("%s: %s, %s", tr("Window format"), describeDisplayDepth(*path).c_str(), tr(displayPathVerdict(*path)));
            ImGui::SetItemTooltip("%s", tr("What the graphics card reports for the window of this output when it was opened. It does not tell what the screen, the cable or the projector shows."));
            if (outputs_.tenBitRefused(index)) {
                ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s", tr("10 bits were asked for, the driver refused the window, it was made with 8 bits"));
            } else if (outputs_.tenBitRequested(index) && path->depthMeasured && path->red < 10) {
                ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s", tr("10 bits were asked for, the driver gave fewer"));
            }
        }
        {
            const DisplayColor shown = sanitized(spec.display);
            const bool hdr = isHdrSignal(shown.transfer);
            const int bits = path != nullptr && path->depthMeasured ? path->red : 0;
            const std::string bitsText = bits > 0 ? std::to_string(bits) + " " + tr("bit") : std::string(tr("bit depth not known"));
            if (hdr) {
                ImGui::TextDisabled("%s: %s, %s, %s", tr("Signal of this window"), tr(transferLabel(shown.transfer)), tr(primariesLabel(shown.gamut)), bitsText.c_str());
                ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s", tr("No HDR metadata is sent. Windows, Linux and the screen are not told that this is an HDR signal, so the screen or device has to be set to PQ or HLG by hand."));
                if (bits > 0 && bits < 10) {
                    ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s", tr("An HDR curve in 8 bits shows bands in soft gradients. Ask for 10 bits per channel."));
                }
                if (spec.ndi) {
                    ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s", tr("The NDI of this output sends this window as 8 bit SDR video, so it carries the HDR curve without saying so."));
                }
            } else {
                ImGui::TextDisabled("%s: %s, %s, %s, %s", tr("Signal of this window"), tr("SDR"), tr(transferLabel(shown.transfer)), tr(primariesLabel(shown.gamut)), bitsText.c_str());
            }
            ImGui::TextDisabled("%s", tr("Spout, the main NDI output and recordings stay 8 bit SDR with sRGB and Rec.709 colours, the display setting of a window does not reach them."));
        }
        if (path != nullptr) {
            ImGui::TextDisabled("%s: %s", tr("Driver offers"), describeDisplayExtensions(*path).c_str());
            ImGui::SetItemTooltip("%s", tr("Extensions that the driver lists. A listed extension is not proof that a 10 bit or HDR picture reaches the screen."));
        }
        ImGui::PopTextWrapPos();
    }
}

void App::drawSliceColor(OutputMapping& map) {
    ui::sectionHeader(tr("Colour of this slice"));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("Corrects the colour of this slice only, for example when two surfaces on one output look different. It is applied first, then the colour of the output. The test pattern is not changed."));
    ImGui::PopTextWrapPos();
    colorControls(map.sliceColor, "sliceColor");
}

void App::drawOutputBudget() {
    const std::array<OutputSpec, kMaxOutputs>& specs = outputs_.specs();
    const OutputBudget planned = estimateOutputBudget(specs, engine_.width(), engine_.height(), 1920, 1080);
    const size_t used = outputs_.gpuBytes();
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", tr("Output memory"));
    ImGui::SameLine();
    const std::string line = megabytes(used) + " / " + megabytes(outputs_.budgetBytes());
    ImGui::TextUnformatted(line.c_str());
    ImGui::SetItemTooltip("%s", tr("Graphics memory used by the output windows, masks, delay and NDI readback. NDI readback is not started when it would go over the limit."));
    if (planned.total() > outputs_.budgetBytes()) {
        ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "%s %s", tr("The current setup needs about"), megabytes(planned.total()).c_str());
    }
}

void App::drawOutputNdi(OutputSpec& spec, int index) {
    if (ui::switchSection(tr("NDI output"), spec.ndi)) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Sends this output exactly as the window shows it, with slices, warp, masks, blending and colour, as its own NDI source. It only reads the picture back while a receiver is connected."));
        ImGui::PopTextWrapPos();
        ImGui::Checkbox(tr("Send this output as NDI"), &spec.ndi);
        if (ndiOutputNameFor_ != index) {
            utf::copyTo(ndiOutputName_, spec.ndiName);
            ndiOutputNameFor_ = index;
        }
        ImGui::BeginDisabled(!spec.ndi);
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::InputTextWithHint("##ndiOutputName", defaultNdiName(index).c_str(), ndiOutputName_, sizeof(ndiOutputName_))) {
            spec.ndiName = ndiOutputName_;
        }
        ImGui::SetItemTooltip("%s", tr("Name of the NDI source. Empty uses the default name. A changed name restarts the sender."));
        ImGui::Checkbox(tr("Send with transparency"), &spec.ndiAlpha);
        ImGui::SetItemTooltip("%s", tr("Sends RGBA instead of RGBX. Areas outside the slices and masked parts arrive transparent when the graphics driver gives the window an alpha channel."));
        ImGui::Checkbox(tr("Send in 16 bit"), &spec.ndi16);
        ImGui::SetItemTooltip("%s", tr("Sends P216 instead of 8 bit RGB. The detail is as deep as the output window, 10 bit with 10 bit output on."));
        ImGui::EndDisabled();
        if (spec.ndi) {
            const OutputNdiStatus& status = outputs_.ndiStatus(index);
            if (!outputs_.isOpen(index)) {
                ImGui::TextDisabled("%s", tr("Open this output to start sending."));
            } else if (!status.error.empty()) {
                ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.3f, 1.0f), "%s", trMessage(status.error).c_str());
            } else if (status.tooLarge) {
                ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "%s", tr("The window is larger than 4096 pixels, so no NDI picture is sent."));
            } else if (status.overBudget) {
                ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "%s", tr("Not enough graphics memory budget for the NDI readback."));
            } else if (status.active && status.connections > 0) {
                ImGui::TextDisabled("%s: %d", tr("Receivers connected"), status.connections);
            } else if (status.active) {
                ImGui::TextDisabled("%s", tr("Waiting for a receiver."));
            } else {
                ImGui::TextDisabled("%s", tr("Starting NDI..."));
            }
        }
    }
}

void App::drawOutputOmt(OutputSpec& spec, int index) {
    if (!ui::switchSection(tr("OMT output"), spec.omt)) {
        return;
    }
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("Sends this output over Open Media Transport, an open way to send video over the network like NDI. It only reads the picture back while a receiver is connected."));
    ImGui::PopTextWrapPos();
    ImGui::Checkbox(tr("Send this output as OMT"), &spec.omt);
    char name[64];
    utf::copyTo(name, spec.omtName);
    ImGui::BeginDisabled(!spec.omt);
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::InputTextWithHint("##omtOutputName", defaultNdiName(index).c_str(), name, sizeof(name), ImGuiInputTextFlags_EnterReturnsTrue)) {
        spec.omtName = name;
    }
    ImGui::SetItemTooltip("%s", tr("Name of the OMT source. Empty uses the default name. Press Enter to apply."));
    const char* const qualities[] = {tr("Automatic"), tr("Fast"), tr("Balanced"), tr("Fine")};
    const int values[] = {0, 1, 50, 100};
    int pick = 0;
    for (int q = 0; q < 4; ++q) {
        if (values[q] == spec.omtQuality) {
            pick = q;
        }
    }
    ImGui::SetNextItemWidth(ui::px(160.0f));
    if (ui::beginCombo(tr("Quality"), qualities[pick])) {
        for (int q = 0; q < 4; ++q) {
            if (ImGui::Selectable(qualities[q], pick == q)) {
                spec.omtQuality = values[q];
            }
        }
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();
    if (!spec.omt) {
        return;
    }
    const OutputNdiStatus& status = outputs_.omtStatus(index);
    if (!outputs_.isOpen(index)) {
        ImGui::TextDisabled("%s", tr("Open this output to start sending."));
    } else if (!status.error.empty()) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.3f, 1.0f), "%s", trMessage(status.error).c_str());
        ImGui::PopTextWrapPos();
    } else if (status.tooLarge) {
        ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "%s", tr("The window is larger than 4096 pixels, so no OMT picture is sent."));
    } else if (status.overBudget) {
        ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "%s", tr("Not enough graphics memory budget for the OMT readback."));
    } else if (status.active) {
        const std::string address = outputs_.omtAddress(index);
        if (!address.empty()) {
            ImGui::TextDisabled("%s %s", tr("OMT address:"), address.c_str());
        }
        if (status.connections > 0) {
            ImGui::TextDisabled("%s: %d", tr("Receivers connected"), status.connections);
        } else {
            ImGui::TextDisabled("%s", tr("Waiting for a receiver."));
        }
    }
}

void App::drawOutputSpout(OutputSpec& spec, int index) {
    if (!SpoutOutput::supported()) {
        return;
    }
    if (ui::switchSection(tr("Spout output"), spec.spout)) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Sends this output with all slices, warp and masks as its own Spout sender, for example to a media server or OBS on this computer."));
        ImGui::PopTextWrapPos();
        ImGui::Checkbox(tr("Send this output with Spout"), &spec.spout);
        char name[64];
        utf::copyTo(name, spec.spoutName);
        ImGui::BeginDisabled(!spec.spout);
        ImGui::SetNextItemWidth(-FLT_MIN);
        const std::string hint = std::string("NyrexVJ Output ") + std::to_string(index + 1);
        if (ImGui::InputTextWithHint("##spoutOutputName", hint.c_str(), name, sizeof(name))) {
            spec.spoutName = name;
        }
        ImGui::EndDisabled();
        if (spec.spout && !outputs_.isOpen(index)) {
            ImGui::TextDisabled("%s", tr("Open this output to start sending."));
        }
    }
}

void App::drawOutputMapping(int index) {
    OutputSpec& spec = outputs_.specs()[static_cast<size_t>(index)];
    drawOutputSlices(spec);

    const bool areaShown = ui::section(tr("Picture area"));
    if (areaShown) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Which part of the composition this slice shows. Use it to split one picture over several projectors."));
        ImGui::PopTextWrapPos();
        sliceView_->draw(spec);
    }
    OutputMapping& map = sliceMapping(spec, selectedSlice_);
    if (areaShown) {
        const sliceedit::Rect before = map.slice;
        if (ImGui::SmallButton(tr("Whole picture"))) {
            map.slice = {0.0f, 0.0f, 1.0f, 1.0f};
        }
        ui::sameLineIfRoom(ui::buttonWidth(tr("Left half")));
        if (ImGui::SmallButton(tr("Left half"))) {
            map.slice = {0.0f, 0.0f, 0.5f, 1.0f};
            if (selectedSlice_ == 0) {
                map.fill = true;
            }
        }
        ui::sameLineIfRoom(ui::buttonWidth(tr("Right half")));
        if (ImGui::SmallButton(tr("Right half"))) {
            map.slice = {0.5f, 0.0f, 0.5f, 1.0f};
            if (selectedSlice_ == 0) {
                map.fill = true;
            }
        }
        ui::sameLineIfRoom(ui::buttonWidth(tr("Top half")));
        if (ImGui::SmallButton(tr("Top half"))) {
            map.slice = {0.0f, 0.0f, 1.0f, 0.5f};
            if (selectedSlice_ == 0) {
                map.fill = true;
            }
        }
        ui::sameLineIfRoom(ui::buttonWidth(tr("Bottom half")));
        if (ImGui::SmallButton(tr("Bottom half"))) {
            map.slice = {0.0f, 0.5f, 1.0f, 0.5f};
            if (selectedSlice_ == 0) {
                map.fill = true;
            }
        }
        ImGui::PushID("slice");
        percentSlider(trId("Left", "sx"), map.slice[0], 0.0f, 1.0f - kMinSliceSide);
        percentSlider(trId("Top", "sy"), map.slice[1], 0.0f, 1.0f - kMinSliceSide);
        percentSlider(trId("Width", "sw"), map.slice[2], kMinSliceSide, 1.0f);
        percentSlider(trId("Height", "sh"), map.slice[3], kMinSliceSide, 1.0f);
        if (map.slice != before) {
            sliceedit::place(map, std::exchange(map.slice, before));
        }
        ImGui::SetNextItemWidth(-FLT_MIN);
        ui::sliderFloat(trId("Rotation", "sr"), &map.inputRotation, -180.0f, 180.0f, tr("%.1f deg"));
        ImGui::SetItemTooltip("%s", tr("Turns the input area around its middle, for screens that hang at an angle in the stage design. You can type calculations like 90/4 in every field here."));
        ImGui::PopID();
        if (selectedSlice_ == 0) {
            ImGui::Checkbox(tr("Fill the whole window"), &map.fill);
            ImGui::SetItemTooltip("%s", tr("Off: the picture keeps its proportions and gets black bars. On: it is stretched over the whole window, which is right for projectors."));
            ui::sameLineIfRoom(ui::checkboxWidth(tr("Mirror horizontally")));
        }
        ImGui::Checkbox(tr("Mirror horizontally"), &map.flipX);
        ui::sameLineIfRoom(ui::checkboxWidth(tr("Mirror vertically")));
        ImGui::Checkbox(tr("Mirror vertically"), &map.flipY);
        if (selectedSlice_ > 0) {
            ImGui::Checkbox(tr("Black background"), &map.blackBackground);
            ImGui::SetItemTooltip("%s", tr("The slice covers what lies under it, also where its picture is transparent."));
            ui::sameLineIfRoom(ui::checkboxWidth(tr("Is key")));
            ImGui::Checkbox(tr("Is key"), &map.isKey);
            ImGui::SetItemTooltip("%s", tr("The slice is not shown. Its picture works as a mask for the slices under it: white keeps them, black hides them."));
        }

        drawSpatialMapping(spec, index, map);
    }

    if (ui::section(tr("Corners and warp"))) {
        ImGui::PushTextWrapPos(0.0f);
        if (map.spatial.enabled) {
            ImGui::TextDisabled("%s", tr("Not used while 3D mapping is on for this slice. The mask below is still drawn on the output."));
            if (canvasMode_ == 0) {
                canvasMode_ = 1;
            }
        } else {
            ImGui::TextDisabled("%s", tr("Drag the orange squares to fit the picture onto the surface. Drag the round points to bend it."));
        }
        ImGui::PopTextWrapPos();
        if (!map.spatial.enabled) {
            ImGui::RadioButton(tr("Corners and warp"), &canvasMode_, 0);
            ui::sameLineIfRoom(ui::checkboxWidth(tr("Mask")));
        }
        ImGui::RadioButton(tr("Mask"), &canvasMode_, 1);
        ui::sameLineIfRoom(ui::checkboxWidth(tr("Freehand")));
        ImGui::RadioButton(tr("Freehand"), &canvasMode_, 2);
        drawMappingCanvas(spec, index);
        {
            const char* grids[] = {tr("Off"), "1 %", "2.5 %", "5 %", "10 %"};
            const float values[] = {0.0f, 0.01f, 0.025f, 0.05f, 0.1f};
            int grid = 0;
            for (int g = 0; g < 5; ++g) {
                grid = std::fabs(snapGrid_ - values[g]) < 1e-5f ? g : grid;
            }
            ImGui::SetNextItemWidth(ui::px(90.0f));
            if (ImGui::Combo(tr("Snap to grid"), &grid, grids, 5)) {
                snapGrid_ = values[std::clamp(grid, 0, 4)];
            }
            ui::sameLineIfRoom(ui::checkboxWidth(tr("Snap to other slices")));
            ImGui::Checkbox(tr("Snap to other slices"), &snapToSlices_);
            ImGui::SetItemTooltip("%s", tr("Hold Shift while dragging to place a point freely. In Mask mode, drag on an empty spot to select several points, then drag them together, move them with the arrow keys or remove them with Delete."));
        }
        if (!map.spatial.enabled && canvasMode_ == 0 && ImGui::TreeNode(tr("Corners as numbers"))) {
            const char* names[4] = {tr("Top left"), tr("Top right"), tr("Bottom right"), tr("Bottom left")};
            for (int k = 0; k < 4; ++k) {
                float xy[2] = {map.corners[static_cast<size_t>(k)].x * 100.0f, map.corners[static_cast<size_t>(k)].y * 100.0f};
                ImGui::SetNextItemWidth(ui::px(180.0f));
                if (ImGui::DragFloat2(names[k], xy, 0.05f, -50.0f, 150.0f, "%.2f %%")) {
                    map.corners[static_cast<size_t>(k)] = {std::clamp(xy[0], -50.0f, 150.0f) / 100.0f, std::clamp(xy[1], -50.0f, 150.0f) / 100.0f};
                }
            }
            sliceView_->drawOutputPixels(map, index);
            if (ImGui::SmallButton(tr("Corners from the input area"))) {
                map.corners = {{{map.slice[0], map.slice[1]}, {map.slice[0] + map.slice[2], map.slice[1]}, {map.slice[0] + map.slice[2], map.slice[1] + map.slice[3]}, {map.slice[0], map.slice[1] + map.slice[3]}}};
            }
            ImGui::SetItemTooltip("%s", tr("The output shape gets the same place and size as the input area, like Match Output Shape."));
            ui::sameLineIfRoom(ui::buttonWidth(tr("Input area from the corners")));
            if (ImGui::SmallButton(tr("Input area from the corners"))) {
                float x0 = 1.0f;
                float y0 = 1.0f;
                float x1 = 0.0f;
                float y1 = 0.0f;
                for (const Vec2f& corner : map.corners) {
                    x0 = std::min(x0, corner.x);
                    y0 = std::min(y0, corner.y);
                    x1 = std::max(x1, corner.x);
                    y1 = std::max(y1, corner.y);
                }
                x0 = std::clamp(x0, 0.0f, 0.98f);
                y0 = std::clamp(y0, 0.0f, 0.98f);
                map.slice = {x0, y0, std::clamp(x1 - x0, 0.02f, 1.0f - x0), std::clamp(y1 - y0, 0.02f, 1.0f - y0)};
            }
            ImGui::SetItemTooltip("%s", tr("The input area takes the box around the output corners, like Match Input Shape."));
            ImGui::TreePop();
        }
        if (!map.spatial.enabled) {
            ImGui::SetNextItemWidth(ui::px(120.0f));
            if (ui::beginCombo(tr("Warp points"), (std::to_string(map.warpColumns) + " x " + std::to_string(map.warpRows)).c_str())) {
                for (int n = kMinWarpPoints; n <= kMaxWarpPoints; ++n) {
                    const std::string label = std::to_string(n) + " x " + std::to_string(n);
                    if (ImGui::Selectable(label.c_str(), map.warpColumns == n && map.warpRows == n)) {
                        resizeWarp(map, n, n);
                    }
                }
                ImGui::EndCombo();
            }
            ui::sameLineIfRoom(ui::buttonWidth(tr("Reset corners")));
            if (ImGui::SmallButton(tr("Reset corners"))) {
                resetCorners(map);
            }
            ui::sameLineIfRoom(ui::buttonWidth(tr("Reset warp")));
            if (ImGui::SmallButton(tr("Reset warp"))) {
                resetWarp(map);
                if (warpHasHandles(map)) {
                    setWarpHandles(map, false);
                    setWarpHandles(map, true);
                }
            }
            bool handles = warpHasHandles(map);
            if (ImGui::Checkbox(tr("Bezier handles"), &handles)) {
                setWarpHandles(map, handles);
            }
            ImGui::SetItemTooltip("%s", tr("Click a warp point or a corner and drag its blue handles to bend the lines through it."));
        }

        drawSliceMask(map);
        drawSliceColor(map);
    }

    if (ui::section(tr("Edge blending"))) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Fades the edge where two projectors overlap, in percent of this output. Set the same overlap on both neighbours."));
        ImGui::PopTextWrapPos();
        ImGui::PushID("blend");
        percentSlider(trId("Soft edge", "feather"), map.feather, 0.0f, 0.25f);
        ImGui::SetItemTooltip("%s", tr("Fades the picture towards the outline of this slice, whatever its shape."));
        percentSlider(trId("Left", "bl"), map.blend.left, 0.0f, 0.5f);
        percentSlider(trId("Right", "br"), map.blend.right, 0.0f, 0.5f);
        percentSlider(trId("Top", "bt"), map.blend.top, 0.0f, 0.5f);
        percentSlider(trId("Bottom", "bb"), map.blend.bottom, 0.0f, 0.5f);
        ImGui::SetNextItemWidth(-FLT_MIN);
        ui::sliderFloat(trId("Curve", "bp"), &map.blend.power, 1.0f, 4.0f, "%.2f");
        ImGui::SetNextItemWidth(-FLT_MIN);
        ui::sliderFloat(trId("Gamma", "bg"), &map.blend.gamma, 1.0f, 3.0f, "%.2f");
        percentSlider(trId("Luminance", "blum"), map.blend.luminance, 0.05f, 0.95f);
        ImGui::SetItemTooltip("%s", tr("Brightness in the middle of the overlap. Neutral at 50%. Raise it if the middle of the overlap looks too dark."));
        ui::rowLabel(tr("Gamma R/G/B"));
        {
            float rgb[3] = {map.blend.gammaRed, map.blend.gammaGreen, map.blend.gammaBlue};
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::DragFloat3("##bgrgb", rgb, 0.005f, 0.5f, 2.0f, "%.3f")) {
                map.blend.gammaRed = std::clamp(rgb[0], 0.5f, 2.0f);
                map.blend.gammaGreen = std::clamp(rgb[1], 0.5f, 2.0f);
                map.blend.gammaBlue = std::clamp(rgb[2], 0.5f, 2.0f);
            }
            if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
                map.blend.gammaRed = map.blend.gammaGreen = map.blend.gammaBlue = 1.0f;
            }
            ImGui::SetItemTooltip("%s", tr("Fine gamma for red, green and blue in the overlap, multiplied with Gamma. Use it when the overlap shows a colour tint. Right click sets all three to 1."));
        }
        percentSlider(trId("Black level", "bk"), map.blend.blackLevel, 0.0f, 0.3f);
        ImGui::SetItemTooltip("%s", tr("Projectors never show a true black, so the overlap looks brighter. This lifts the rest of the slice to the same level. It only works together with edge blending."));
        ImGui::PopID();
    }

    if (ui::section(tr("Brightness"))) {
        percentSlider("##brightness", map.brightness, 0.0f, 1.0f);
        ImGui::SetItemTooltip("%s", tr("Lower it to match this projector to a darker neighbour"));
        normalizeMapping(map);

        drawOutputColor(spec, index);

        if (ImGui::SmallButton(tr("Reset everything for this output"))) {
            spec.map = OutputMapping{};
            spec.slices.clear();
            spec.color = OutputColor{};
            selectedSlice_ = 0;
            draggedPoint_ = -1;
            draggedWarp_ = -1;
            draggedMask_ = -1;
            draggedHandle_ = -1;
            maskStroke_.clear();
        }
    }
}

void App::trackOutputUndo(bool focused) {
    outputEditorFocused_ = focused;
    outputFocusFrame_ = ImGui::GetFrameCount();
    const std::array<OutputSpec, kMaxOutputs>& specs = outputs_.specs();
    if (!outputStableSet_) {
        outputStable_ = specs;
        outputStableSet_ = true;
    }
    const auto held = [](ImGuiKey key) { return ImGui::IsKeyDown(key); };
    const bool nudging = held(ImGuiKey_LeftArrow) || held(ImGuiKey_RightArrow) || held(ImGuiKey_UpArrow) || held(ImGuiKey_DownArrow);
    const bool settled = !ImGui::IsAnyItemActive() && !ImGui::IsMouseDown(ImGuiMouseButton_Left) && !nudging;
    if (settled && !(specs == outputStable_)) {
        outputUndo_.push_back(outputStable_);
        if (outputUndo_.size() > 64) {
            outputUndo_.erase(outputUndo_.begin());
        }
        outputRedo_.clear();
        outputStable_ = specs;
    }
    const bool typing = ImGui::GetIO().WantTextInput;
    const bool undoKey = focused && !typing && ImGui::GetIO().KeyCtrl && !ImGui::GetIO().KeyShift && ImGui::IsKeyPressed(ImGuiKey_Z, false);
    const bool redoKey = focused && !typing && ImGui::GetIO().KeyCtrl && (ImGui::IsKeyPressed(ImGuiKey_Y, false) || (ImGui::GetIO().KeyShift && ImGui::IsKeyPressed(ImGuiKey_Z, false)));
    ImGui::BeginDisabled(outputUndo_.empty());
    if ((ImGui::SmallButton(trId("Undo", "outputUndo")) || (undoKey && !outputUndo_.empty())) && settled && !outputUndo_.empty()) {
        outputRedo_.push_back(specs);
        const std::array<OutputSpec, kMaxOutputs> back = outputUndo_.back();
        outputUndo_.pop_back();
        applyVenue(back);
        outputStable_ = outputs_.specs();
    }
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("%s", tr("Ctrl+Z while this window is in front. The output editor keeps its own list of 64 steps, separate from the show."));
    ui::sameLineIfRoom(ui::buttonWidth(trId("Redo", "outputRedo")));
    ImGui::BeginDisabled(outputRedo_.empty());
    if ((ImGui::SmallButton(trId("Redo", "outputRedo")) || (redoKey && !outputRedo_.empty())) && settled && !outputRedo_.empty()) {
        outputUndo_.push_back(specs);
        const std::array<OutputSpec, kMaxOutputs> forward = outputRedo_.back();
        outputRedo_.pop_back();
        applyVenue(forward);
        outputStable_ = outputs_.specs();
    }
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("%s", tr("Ctrl+Y while this window is in front"));
}

void App::applyVenue(const std::array<OutputSpec, kMaxOutputs>& set) {
    std::array<OutputSpec, kMaxOutputs>& specs = outputs_.specs();
    for (int i = 0; i < kMaxOutputs; ++i) {
        const bool wasOpen = outputs_.isOpen(i);
        const OutputSpec before = specs[static_cast<size_t>(i)];
        specs[static_cast<size_t>(i)] = set[static_cast<size_t>(i)];
        if (i == 0) {
            specs[0].enabled = true;
        }
        if (wasOpen) {
            const OutputSpec& now = specs[static_cast<size_t>(i)];
            const bool otherKind = now.virtualScreen != before.virtualScreen;
            const bool otherSize = now.virtualScreen && (now.virtualWidth != before.virtualWidth || now.virtualHeight != before.virtualHeight);
            if (!now.enabled) {
                outputs_.close(i);
            } else if (otherKind || otherSize) {
                outputs_.close(i);
                outputs_.open(i, window_);
            } else {
                outputs_.setFullscreen(i, now.fullscreen);
            }
        }
    }
    selectedSlice_ = 0;
    draggedPoint_ = -1;
    draggedWarp_ = -1;
    draggedMask_ = -1;
    draggedHandle_ = -1;
    maskStroke_.clear();
    ndiOutputNameFor_ = -1;
}

bool App::importDroppedVenue(const std::string& path) {
    std::string imported;
    std::string error;
    if (!importVenue(venuesDirectory(), pathFromUtf8(path), imported, error)) {
        warn(trMessage(error));
        return false;
    }
    venueListDirty_ = true;
    toast(std::string(tr("Venue setup imported: ")) + imported);
    return true;
}

void App::drawVenueControls() {
    if (ui::section(tr("Venue setups"))) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Saves the whole layout of all outputs (displays, slices, masks, warp, blending and colour) under a name so you can switch between venues. You can also drop a venue file onto the window to import it."));
        ImGui::PopTextWrapPos();
        const std::filesystem::path directory = venuesDirectory();
        if (venueListDirty_) {
            venueList_ = listVenues(directory);
            venueListDirty_ = false;
        }
        if (selectedVenue_ >= static_cast<int>(venueList_.size())) {
            selectedVenue_ = -1;
        }
        const std::string preview = selectedVenue_ >= 0 ? venueList_[static_cast<size_t>(selectedVenue_)] : std::string(tr("(none saved)"));
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ui::beginCombo("##venues", preview.c_str())) {
            for (int i = 0; i < static_cast<int>(venueList_.size()); ++i) {
                if (ImGui::Selectable(venueList_[static_cast<size_t>(i)].c_str(), i == selectedVenue_)) {
                    selectedVenue_ = i;
                    utf::copyTo(venueName_, venueList_[static_cast<size_t>(i)]);
                }
            }
            ImGui::EndCombo();
        }
        const std::string chosen = selectedVenue_ >= 0 ? venueList_[static_cast<size_t>(selectedVenue_)] : std::string();
        ImGui::BeginDisabled(selectedVenue_ < 0);
        if (ImGui::Button(tr("Load"))) {
            std::array<OutputSpec, kMaxOutputs> set;
            std::string error;
            if (loadVenue(directory, chosen, set, error)) {
                applyVenue(set);
                toast(std::string(tr("Venue setup loaded: ")) + chosen);
            } else {
                warn(trMessage(error));
            }
        }
        ui::sameLineIfRoom(ui::buttonWidth(tr("Duplicate")));
        ImGui::PushID("venueDuplicate");
        if (ImGui::Button(tr("Duplicate"))) {
            std::string error;
            if (duplicateVenue(directory, chosen, std::string(), error)) {
                venueListDirty_ = true;
                toast(std::string(tr("Venue setup duplicated: ")) + chosen);
            } else {
                warn(trMessage(error));
            }
        }
        ImGui::PopID();
        ui::sameLineIfRoom(ui::buttonWidth(tr("Delete")));
        if (ImGui::Button(tr("Delete"))) {
            ImGui::OpenPopup("deleteVenue");
        }
        ImGui::EndDisabled();
        ui::sameLineIfRoom(ui::buttonWidth(tr("Open folder")));
        if (ImGui::Button(tr("Open folder"))) {
            platform::openFolder(pathToUtf8(directory));
        }
        if (ImGui::BeginPopupModal("deleteVenue", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::Text("%s", tr("Delete this venue setup?"));
            ImGui::TextDisabled("%s", chosen.c_str());
            if (ImGui::Button(tr("Delete"))) {
                std::string error;
                if (deleteVenue(directory, chosen, error)) {
                    selectedVenue_ = -1;
                    venueListDirty_ = true;
                    toast(std::string(tr("Venue setup deleted: ")) + chosen);
                } else {
                    warn(trMessage(error));
                }
                ImGui::CloseCurrentPopup();
            }
            ui::sameLineIfRoom(ui::buttonWidth(tr("Cancel")));
            if (ImGui::Button(tr("Cancel"))) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        ImGui::SetNextItemWidth(ui::px(220.0f));
        ImGui::InputTextWithHint("##venueName", tr("Name"), venueName_, sizeof(venueName_));
        const bool exists = venueExists(directory, venueName_);
        ui::sameLineIfRoom(ui::buttonWidth(exists ? tr("Overwrite") : tr("Save as")));
        if (ImGui::Button(exists ? tr("Overwrite") : tr("Save as"))) {
            std::string error;
            if (saveVenue(directory, venueName_, outputs_.specs(), error)) {
                venueListDirty_ = true;
                toast(std::string(tr("Venue setup saved: ")) + sanitizeVenueName(venueName_));
                venueList_ = listVenues(directory);
                venueListDirty_ = false;
                const std::string saved = sanitizeVenueName(venueName_);
                selectedVenue_ = -1;
                for (size_t i = 0; i < venueList_.size(); ++i) {
                    if (venueList_[i] == saved) {
                        selectedVenue_ = static_cast<int>(i);
                    }
                }
            } else {
                warn(trMessage(error));
            }
        }

        ImGui::SetNextItemWidth(ui::px(-130.0f));
        ImGui::InputTextWithHint("##venuePath", tr("File path"), venuePath_, sizeof(venuePath_));
        ImGui::SetItemTooltip("%s", tr("Where to export the selected venue setup to, or which venue file to import"));
        ImGui::SameLine();
        browseButton("venuePathBrowse", venuePath_, sizeof(venuePath_), platform::PickKind::OpenFile, nullptr, "*.*");
        ui::sameLineIfRoom(ui::buttonWidth(tr("Export")));
        ImGui::BeginDisabled(selectedVenue_ < 0 || venuePath_[0] == '\0');
        if (ImGui::Button(tr("Export"))) {
            std::string error;
            if (exportVenue(directory, chosen, pathFromUtf8(venuePath_), error)) {
                toast(tr("Venue setup exported"));
            } else {
                warn(trMessage(error));
            }
        }
        ImGui::EndDisabled();
        ui::sameLineIfRoom(ui::buttonWidth(tr("Import")));
        ImGui::BeginDisabled(venuePath_[0] == '\0');
        if (ImGui::Button(tr("Import"))) {
            importDroppedVenue(venuePath_);
        }
        ImGui::EndDisabled();
    }
}

void App::serviceDisplayChanges() {
    const DisplayChanges changes = outputs_.takeDisplayChanges();
    if (changes.lost > 0) {
        warn(tr("An output display was disconnected. The window waits for it."), "display");
    } else if (changes.shared > 0) {
        warn(tr("Two outputs are on the same display. Check the display of each output."), "display");
    } else if (changes.returned > 0) {
        warningOver("display", tr("An output display is connected again"));
    }
}

void App::drawOutputControls() {
    if (ui::section(tr("Output windows"))) {
        if (ImGui::Button(outputs_.anyOpen() ? tr("Close all") : tr("Open all"))) {
            if (outputs_.anyOpen()) {
                requestCloseOutputs();
            } else {
                openOutputWindowsNormally();
            }
        }
        ui::sameLineIfRoom(ui::buttonWidth(outputs_.anyFullscreen() ? tr("Windowed") : tr("Fullscreen")));
        ImGui::BeginDisabled(!outputs_.anyOpen());
        ImGui::PushID("allOutputsFullscreen");
        if (ImGui::Button(outputs_.anyFullscreen() ? tr("Windowed") : tr("Fullscreen"))) {
            outputs_.toggleFullscreen(window_);
        }
        ImGui::PopID();
        ImGui::EndDisabled();
        ui::sameLineIfRoom(ImGui::CalcTextSize(tr("F11 fullscreen, Esc leaves it")).x);
        ImGui::TextDisabled("%s", tr("F11 fullscreen, Esc leaves it"));

        trackOutputUndo(ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows));
        std::array<OutputSpec, kMaxOutputs>& specs = outputs_.specs();
        selectedOutput_ = std::clamp(selectedOutput_, 0, kMaxOutputs - 1);
        if (ImGui::BeginTabBar("outputTabs")) {
            for (int i = 0; i < kMaxOutputs; ++i) {
                const OutputSpec& spec = specs[static_cast<size_t>(i)];
                const bool used = spec.enabled || i == 0;
                std::string label = outputLabel(i);
                if (outputs_.isOpen(i)) {
                    label += " *";
                } else if (!used) {
                    label += " (-)";
                }
                label += "###out" + std::to_string(i);
                ImGuiTabItemFlags flags = ImGuiTabItemFlags_None;
                if (selectedOutput_ == i && outputTabForce_ > 0) {
                    flags |= ImGuiTabItemFlags_SetSelected;
                }
                if (ImGui::BeginTabItem(label.c_str(), nullptr, flags)) {
                    selectedOutput_ = i;
                    ImGui::EndTabItem();
                }
            }
            outputTabForce_ = std::max(0, outputTabForce_ - 1);
            ImGui::EndTabBar();
        }

        const int index = selectedOutput_;
        OutputSpec& spec = specs[static_cast<size_t>(index)];
        if (index > 0) {
            if (ImGui::Checkbox(tr("Use this output"), &spec.enabled) && !spec.enabled) {
                outputs_.close(index);
            }
        } else {
            spec.enabled = true;
        }
        if (ImGui::Checkbox(tr("Virtual screen"), &spec.virtualScreen)) {
            outputs_.close(index);
        }
        ImGui::SetItemTooltip("%s", tr("A virtual screen has no window. The recording, the stream, SDI, the monitors and other outputs can take its picture with Picture from."));
        if (spec.virtualScreen) {
            ui::sameLineIfRoom(ui::px(150.0f));
            int size[2] = {spec.virtualWidth, spec.virtualHeight};
            ImGui::SetNextItemWidth(ui::px(150.0f));
            if (ImGui::InputInt2("##virtualSize", size, ImGuiInputTextFlags_EnterReturnsTrue)) {
                spec.virtualWidth = std::clamp(size[0], 16, 8192);
                spec.virtualHeight = std::clamp(size[1], 16, 8192);
                outputs_.close(index);
            }
        }
        const bool used = spec.enabled || index == 0;
        ImGui::BeginDisabled(!used);

        ImGui::BeginDisabled(!used);
        if (ImGui::Button(outputs_.isOpen(index) ? tr("Close") : tr("Open"))) {
            if (outputs_.isOpen(index)) {
                outputs_.close(index);
            } else if (!outputs_.openWindowed(index, window_)) {
                warn(tr("Could not open the output window"));
            }
        }
        ui::sameLineIfRoom(ui::buttonWidth(outputs_.isFullscreen(index) ? tr("Windowed") : tr("Fullscreen")));
        ImGui::BeginDisabled(!outputs_.isOpen(index));
        ImGui::PushID("selectedOutputFullscreen");
        if (ImGui::Button(outputs_.isFullscreen(index) ? tr("Windowed") : tr("Fullscreen"))) {
            outputs_.setFullscreen(index, !outputs_.isFullscreen(index));
        }
        ImGui::PopID();
        ImGui::EndDisabled();
        ui::sameLineIfRoom(ui::checkboxWidth(tr("Test pattern")));
        bool pattern = outputs_.testPattern(index);
        if (ImGui::Checkbox(tr("Test pattern"), &pattern)) {
            outputs_.setTestPattern(index, pattern);
        }
        ImGui::SetItemTooltip("%s", tr("Shows a grid instead of the picture to line up projectors and see the corners, warp and blending"));
        ui::sameLineIfRoom(ui::checkboxWidth(tr("Freeze")));
        bool frozenOutput = outputs_.frozen(index);
        if (ImGui::Checkbox(tr("Freeze"), &frozenOutput)) {
            outputs_.setFrozen(index, frozenOutput);
        }
        ImGui::SetItemTooltip("%s", tr("Holds the last picture on this output while you change things. The other outputs keep running."));
        ImGui::EndDisabled();

        const std::vector<MonitorInfo> displays = OutputWindow::monitors();
        if (displays.empty()) {
            ImGui::TextDisabled("%s", tr("No display found"));
        } else {
            const MonitorResolution shown = outputs_.displayOf(index, displays);
            const std::string missingName = spec.monitorId.known() ? describeMonitorId(spec.monitorId) : std::string(tr("Display")) + " " + std::to_string(spec.monitor + 1);
            const std::string preview = shown.found() ? monitorLabel(shown.index, displays[static_cast<size_t>(shown.index)]) : missingName + " (" + tr("not connected") + ")";
            ui::fieldLabel(tr("Display"));
            ImGui::SetNextItemWidth(ui::rowFieldWidth());
            if (ui::beginCombo("##display", preview.c_str())) {
                for (int i = 0; i < static_cast<int>(displays.size()); ++i) {
                    const std::string label = monitorLabel(i, displays[static_cast<size_t>(i)]);
                    if (ImGui::Selectable(label.c_str(), shown.found() && i == shown.index)) {
                        outputs_.chooseMonitor(index, i);
                    }
                }
                ImGui::EndCombo();
            }
            ui::fieldLabel("");
            if (ImGui::SmallButton(trId("Display info", "displayInfo"))) {
                ImGui::OpenPopup("##displayInfoPopup");
            }
            ImGui::SetItemTooltip("%s", tr("Shows what the system reports about every display and the graphics card."));
            if (ImGui::BeginPopup("##displayInfoPopup")) {
                drawDisplayInfo();
                ImGui::EndPopup();
            }
            if (!shown.found()) {
                ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "%s: %s", tr("Display missing"), missingName.c_str());
                ImGui::SetItemTooltip("%s", tr("This output remembers its display by name and size and never moves to another display on its own. Connect the display again or choose another one from the list."));
            }
            for (int other = 0; other < kMaxOutputs; ++other) {
                const OutputSpec& o = specs[static_cast<size_t>(other)];
                const MonitorResolution otherShown = outputs_.displayOf(other, displays);
                if (other != index && (o.enabled || other == 0) && shown.found() && otherShown.index == shown.index) {
                    ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "%s %s", tr("Same display as"), outputLabel(other).c_str());
                    break;
                }
            }
        }

        ui::fieldLabel(tr("Delay"));
        ImGui::SetNextItemWidth(ui::px(160.0f));
        ui::sliderInt("##delayFrames", &spec.delayFrames, 0, kMaxDelayFrames, "%d");
        spec.delayFrames = clampDelay(spec.delayFrames);
        ImGui::SameLine();
        if (spec.delayFrames > 0 && ImGui::GetIO().Framerate > 1.0f) {
            ImGui::TextDisabled(tr("frames, about %.0f ms"), 1000.0 * spec.delayFrames / ImGui::GetIO().Framerate);
        } else {
            ImGui::TextDisabled("%s", tr("frames"));
        }
        ImGui::SetItemTooltip("%s", tr("Delays this output by whole frames to match outputs that show their picture later, for example projectors with more processing delay. While a delay is set, extra graphics memory is used."));
        if (outputs_.historyActive()) {
            char memory[64];
            std::snprintf(memory, sizeof(memory), "%.1f MiB", static_cast<double>(outputs_.historyBytes()) / (1024.0 * 1024.0));
            ImGui::TextDisabled("%s: %s", tr("Delay memory"), memory);
        }

        drawOutputNdi(spec, index);
        drawOutputOmt(spec, index);
        drawOutputSpout(spec, index);
        drawOutputBudget();

        drawOutputMapping(index);
        ImGui::EndDisabled();
    }

    if (ui::section(tr("Frame lock"), false)) {
        if (ImGui::Checkbox(trId("Show the same frame on all outputs", "frameLock"), &settings_.outputFrameLock)) {
            saveSettings(settings_);
        }
        ImGui::SetItemTooltip("%s", tr("Draws all output windows first and then swaps them one right after the other, so they change their picture at nearly the same time. Turn this off to swap each window right after drawing it."));
        bool bars = outputs_.syncBars();
        if (ImGui::Checkbox(trId("Sync bars", "syncBars"), &bars)) {
            outputs_.setSyncBars(bars);
        }
        ImGui::SetItemTooltip("%s", tr("Shows a frame counter, a flash and a moving bar on every open output instead of the picture. Film several screens at once to see how far apart they are. The counter includes the delay of each output."));
        const SkewTracker& skew = outputs_.skew();
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("%s", tr("Swap skew (last / average / longest)"));
        ImGui::SameLine();
        if (outputs_.openCount() < 2) {
            ImGui::TextDisabled("%s", tr("Open two or more outputs to measure it."));
        } else if (skew.count() == 0) {
            ImGui::TextUnformatted("-");
        } else {
            char values[96];
            std::snprintf(values, sizeof(values), "%.2f / %.2f / %.2f ms", skew.last(), skew.average(), skew.maximum());
            ImGui::TextUnformatted(values);
        }
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Measured when the swap is handed to the graphics driver. Delay inside projectors and screens is not included."));
        ImGui::PopTextWrapPos();
        drawSwapTiming(outputs_);

        const GenlockReport genlock = describeGenlock(engine_.hardwareSync(), settings_.outputFrameLock);
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("%s", tr("Genlock"));
        ImGui::SameLine();
        ImGui::TextUnformatted(genlock.state.c_str());
        ImGui::SetItemTooltip("%s", tr("Hardware frame lock and genlock need a professional graphics card with a sync board (for example NVIDIA Quadro Sync or AMD FirePro S400), cables and a setup in the driver's control panel. This line only shows whether the driver lists the swap group extensions. It cannot tell whether a board is connected or locked. NyrexVJ changes no driver setting; the software frame lock above runs either way."));
        ImGui::PushTextWrapPos(0.0f);
        if (genlock.warning) {
            ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "%s", genlock.because.c_str());
        } else {
            ImGui::TextDisabled("%s", genlock.because.c_str());
        }
        if (!genlock.extensions.empty()) {
            ImGui::TextDisabled("%s: %s", tr("Driver extensions"), genlock.extensions.c_str());
        }
        ImGui::TextDisabled("%s", genlock.software.c_str());
        ImGui::PopTextWrapPos();

        bool group = settings_.hardwareSwapGroup;
        if (ImGui::Checkbox(trId("Join a hardware swap group", "swapGroup"), &group)) {
            settings_.hardwareSwapGroup = group;
            outputs_.setSwapGroup(settings_.hardwareSwapGroup, settings_.swapGroupBarrier);
            saveSettings(settings_);
        }
        ImGui::SetItemTooltip("%s", tr("Puts the first open output window into swap group 1 of the graphics driver (WGL_NV_swap_group on Windows, GLX_NV_swap_group on Linux with X11) and turns on vertical sync for that window. Only one window joins, because several windows of one program in one group can stall each other. Needs a professional graphics card with a sync board that is set up in the driver. If the driver refuses, the software frame lock is used."));
        ImGui::BeginDisabled(!settings_.hardwareSwapGroup);
        bool barrier = settings_.swapGroupBarrier;
        if (ImGui::Checkbox(trId("Bind the group to the barrier of the sync board", "swapBarrier"), &barrier)) {
            settings_.swapGroupBarrier = barrier;
            outputs_.setSwapGroup(settings_.hardwareSwapGroup, settings_.swapGroupBarrier);
            saveSettings(settings_);
        }
        ImGui::SetItemTooltip("%s", tr("Binds swap group 1 to barrier 1, so the swaps wait for the other computers connected to the same sync network. Turn it on on every computer that should swap together."));
        ImGui::EndDisabled();
        const SwapGroupStatus swapGroup = outputs_.swapGroup();
        const SyncKinds kinds = describeSyncKinds(settings_.outputFrameLock, swapGroup);
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("%s", tr("Swap group"));
        ImGui::SameLine();
        ImGui::TextUnformatted(tr(swapGroupStateName(swapGroup.state)));
        ImGui::PushTextWrapPos(0.0f);
        if (!swapGroup.reason.empty()) {
            ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "%s", tr(swapGroup.reason.c_str()));
        }
        if (swapGroup.state == SwapGroupState::Joined || swapGroup.state == SwapGroupState::Bound) {
            ImGui::TextDisabled(tr("Output %d, group %u, barrier %u, the driver offers %u groups and %u barriers"), swapGroup.output + 1, swapGroup.group, swapGroup.barrier, swapGroup.maxGroups, swapGroup.maxBarriers);
            if (swapGroup.counterRead) {
                ImGui::TextDisabled(tr("Frame counter of the barrier: %llu"), swapGroup.frameCount);
            } else {
                ImGui::TextDisabled("%s", tr("Frame counter of the barrier: not read yet or not offered"));
            }
        }
        ImGui::TextUnformatted(tr(kinds.pacing));
        if (kinds.hardwareSwapSync) {
            ImGui::TextUnformatted(tr(kinds.swapSync));
        } else {
            ImGui::TextDisabled("%s", tr(kinds.swapSync));
        }
        ImGui::TextDisabled("%s", tr(kinds.genlock));
        ImGui::PopTextWrapPos();
    }

    if (ui::section(tr("Several projectors"))) {
        std::array<OutputSpec, kMaxOutputs>& specs = outputs_.specs();
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Splits the picture over a grid of outputs with the right overlap and edge blending. It turns the outputs on and replaces their picture area and blending."));
        ImGui::PopTextWrapPos();
        ImGui::SetNextItemWidth(ui::px(80.0f));
        ui::sliderInt(tr("Columns"), &gridColumns_, 1, kMaxOutputs);
        gridRows_ = std::clamp(gridRows_, 1, kMaxOutputs);
        gridColumns_ = std::clamp(gridColumns_, 1, kMaxOutputs);
        if (gridColumns_ * gridRows_ > kMaxOutputs) {
            gridRows_ = std::max(1, kMaxOutputs / gridColumns_);
        }
        ImGui::SetNextItemWidth(ui::px(80.0f));
        ui::sliderInt(tr("Rows"), &gridRows_, 1, kMaxOutputs);
        if (gridColumns_ * gridRows_ > kMaxOutputs) {
            gridColumns_ = std::max(1, kMaxOutputs / gridRows_);
        }
        ui::fieldLabel(tr("Overlap"));
        ImGui::SetNextItemWidth(ui::px(160.0f));
        percentSlider("##gridOverlap", gridOverlap_, 0.0f, 0.4f);
        ImGui::SetItemTooltip("%s", tr("Overlap between neighbouring projectors, in percent of the whole picture"));
        if (ui::button(tr("Arrange outputs"))) {
            std::vector<OutputMapping> maps;
            layoutGrid(gridColumns_, gridRows_, gridOverlap_, maps);
            for (size_t i = 0; i < maps.size() && i < specs.size(); ++i) {
                OutputMapping keep = specs[i].map;
                maps[i].mask = keep.mask;
                maps[i].blend.blackLevel = keep.blend.blackLevel;
                maps[i].blend.luminance = keep.blend.luminance;
                maps[i].blend.gammaRed = keep.blend.gammaRed;
                maps[i].blend.gammaGreen = keep.blend.gammaGreen;
                maps[i].blend.gammaBlue = keep.blend.gammaBlue;
                maps[i].corners = keep.corners;
                maps[i].warpColumns = keep.warpColumns;
                maps[i].warpRows = keep.warpRows;
                maps[i].warp = keep.warp;
                maps[i].brightness = keep.brightness;
                maps[i].sliceColor = keep.sliceColor;
                specs[i].map = maps[i];
                specs[i].enabled = true;
            }
            for (size_t i = maps.size(); i < specs.size(); ++i) {
                if (i > 0 && outputs_.isOpen(static_cast<int>(i))) {
                    outputs_.close(static_cast<int>(i));
                }
                if (i > 0) {
                    specs[i].enabled = false;
                }
            }
            toast(tr("Outputs arranged"));
        }

        drawVenueControls();

    }

    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left) && settings_.outputs != savedOutputs_) {
        saveSettings(settings_);
        savedOutputs_ = settings_.outputs;
    }
}

void App::followShapeChange() {
    const ShapeChange change = followShape(engine_.comp, shapeWatch_);
    if (change.empty()) {
        return;
    }
    engine_.followShape(change);
    followShowTargets(change);
    if (change.layers.empty()) {
        return;
    }
    followAudioPlugins(change.layers, clipAudio_.driver().mixer());
    std::vector<int> map = change.layers;
    for (int& moved : map) {
        moved = moved < engine_.comp.layerCount ? moved : -1;
    }
    for (OutputSpec& spec : outputs_.specs()) {
        for (int i = 0; i < sliceCount(spec); ++i) {
            OutputMapping& map0 = sliceMapping(spec, i);
            map0.source = routing::renumberLayerSource(map0.source, map);
        }
    }
    settings_.senderSpout = routing::renumberSenderKey(settings_.senderSpout, map);
    settings_.senderNdi = routing::renumberSenderKey(settings_.senderNdi, map);
    settings_.senderRecord = routing::renumberSenderKey(settings_.senderRecord, map);
}

void App::syncSlices() {
    const std::array<OutputSpec, kMaxOutputs>& specs = outputs_.specs();
    if (sliceSourceSet_ && specs == sliceSource_) {
        return;
    }
    sliceSource_ = specs;
    sliceSourceSet_ = true;
    std::vector<Engine::SliceInfo> list;
    for (int output = 0; output < kMaxOutputs; ++output) {
        const OutputSpec& spec = specs[static_cast<size_t>(output)];
        const int count = sliceCount(spec);
        for (int i = 0; i < count; ++i) {
            const OutputMapping& map = sliceMapping(spec, i);
            Engine::SliceInfo info;
            info.output = output;
            info.id = sliceIdOf(spec, i);
            info.enabled = sliceShown(spec, i);
            info.rect = map.slice;
            info.map = map;
            info.name = sliceName(spec, i);
            info.groups = sliceGroupMask(spec, info.id);
            list.push_back(std::move(info));
        }
    }
    engine_.setSlices(std::move(list));
    std::vector<routing::Source> sources;
    for (const OutputSpec& spec : specs) {
        for (int i = 0; i < sliceCount(spec); ++i) {
            routing::Source source;
            const std::string& name = sliceMapping(spec, i).source;
            if (!name.empty() && routing::parseSourceName(name, source) && std::find(sources.begin(), sources.end(), source) == sources.end()) {
                sources.push_back(source);
            }
        }
    }
    engine_.setSliceSources(sources);
}

void App::drawDisplayInfo() {
    const auto glText = [](GLenum name) {
        const GLubyte* text = glGetString(name);
        return text != nullptr ? std::string(reinterpret_cast<const char*>(text)) : std::string("?");
    };
    GLint maxTexture = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTexture);
    ImGui::TextUnformatted(tr("Graphics card"));
    ImGui::Separator();
    ImGui::Text("%s: %s", tr("Maker"), glText(GL_VENDOR).c_str());
    ImGui::Text("%s: %s", tr("Model"), glText(GL_RENDERER).c_str());
    ImGui::Text("%s: %s", tr("OpenGL"), glText(GL_VERSION).c_str());
    ImGui::Text("%s: %d x %d", tr("Largest texture"), maxTexture, maxTexture);
    ImGui::Spacing();
    const std::vector<MonitorDetails> details = OutputWindow::monitorDetails();
    for (size_t i = 0; i < details.size(); ++i) {
        const MonitorDetails& d = details[i];
        ImGui::PushID(static_cast<int>(i));
        ImGui::Text("%s %d: %s%s", tr("Display"), static_cast<int>(i) + 1, d.name.c_str(), d.primary ? (std::string("  (") + tr("main display") + ")").c_str() : "");
        ImGui::Separator();
        ImGui::Text("%s: %d x %d, %d Hz (%s %d Hz)", tr("Mode"), d.width, d.height, d.refreshHz, tr("up to"), d.maxRefreshHz);
        ImGui::Text("%s: %d/%d/%d %s", tr("Colour depth"), d.redBits, d.greenBits, d.blueBits, tr("bits"));
        if (d.widthMm > 0 && d.heightMm > 0) {
            const double inches = std::sqrt(static_cast<double>(d.widthMm) * d.widthMm + static_cast<double>(d.heightMm) * d.heightMm) / 25.4;
            const double ppi = d.width > 0 ? d.width / (d.widthMm / 25.4) : 0.0;
            ImGui::Text("%s: %d x %d mm, %.1f\", %.0f ppi", tr("Size"), d.widthMm, d.heightMm, inches, ppi);
        } else {
            ImGui::Text("%s: %s", tr("Size"), tr("not reported"));
        }
        ImGui::Text("%s: %.0f%%   %s: %d, %d   %s: %d", tr("Scaling"), d.scaleX * 100.0f, tr("Position"), d.x, d.y, tr("Modes"), d.modeCount);
        ImGui::Spacing();
        ImGui::PopID();
    }
    ImGui::TextDisabled("%s", tr("Name, size and modes come from the display's EDID as the system passes it on. NyrexVJ does not read the raw EDID block."));
}

}
