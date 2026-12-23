#include "app/app.hpp"

#include "app/ui_common.hpp"
#include "app/ui_targets.hpp"
#include "core/output_map.hpp"
#include "core/transform_control.hpp"
#include "render/effect_library.hpp"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <memory>
#include <string>

namespace nvj {

namespace {

constexpr float kHandleRadius = 7.0f;
constexpr int kMasterChain = -1;
constexpr int kNoChain = -2;
constexpr float kPi = 3.14159265358979f;

float wrapDegrees(float degrees) {
    float wrapped = std::fmod(degrees, 360.0f);
    if (wrapped > 180.0f) {
        wrapped -= 360.0f;
    } else if (wrapped <= -180.0f) {
        wrapped += 360.0f;
    }
    return wrapped;
}

float distance(const ImVec2& a, const ImVec2& b) {
    return std::hypot(a.x - b.x, a.y - b.y);
}

std::string layerTitle(int layer) {
    return tr("Layer ") + std::to_string(layer + 1);
}

std::vector<LearnEntry> transformEntries(const std::string& base) {
    std::vector<LearnEntry> entries;
    for (int p = 0; p < kTransformPartCount; ++p) {
        const TransformPart part = static_cast<TransformPart>(p);
        entries.push_back({tr(transformPartLabel(part)), base + transformPartId(part)});
    }
    return entries;
}

bool insideQuad(const std::array<ImVec2, 4>& quad, const ImVec2& point) {
    bool inside = false;
    for (size_t i = 0, j = 3; i < 4; j = i++) {
        const ImVec2& a = quad[i];
        const ImVec2& b = quad[j];
        if (((a.y > point.y) != (b.y > point.y)) && (point.x < (b.x - a.x) * (point.y - a.y) / (b.y - a.y) + a.x)) {
            inside = !inside;
        }
    }
    return inside;
}

}

LearnList layerTransformLearn(int layer) {
    return [layer]() { return std::vector<LearnGroup>{{layerTitle(layer), transformEntries("layer/" + std::to_string(layer + 1) + "/transform/")}, {tr("Selected layer"), transformEntries("selected/transform/")}}; };
}

LearnList clipTransformLearn(int layer) {
    return [layer]() { return std::vector<LearnGroup>{{layerTitle(layer), transformEntries("layer/" + std::to_string(layer + 1) + "/clip-transform/")}, {tr("Selected clip"), transformEntries("selected-clip/transform/")}}; };
}

LearnList groupTransformLearn(int group) {
    return [group]() { return std::vector<LearnGroup>{{std::string(), transformEntries("group/" + std::to_string(group + 1) + "/transform/")}}; };
}

LearnList sourceLearn(int layer, std::shared_ptr<const ShaderPlan> plan) {
    return [layer, plan]() {
        const auto entriesFor = [&](const std::string& base) {
            static const char* const kPointParts[] = {"X", "Y"};
            static const char* const kColorParts[] = {"R", "G", "B", "A"};
            std::vector<LearnEntry> entries;
            for (const ShaderParam& param : plan->params) {
                for (int c = 0; c < param.count; ++c) {
                    const char* part = param.kind == ShaderParamKind::Color ? kColorParts[c & 3] : kPointParts[c & 1];
                    entries.push_back({param.scalar() ? param.label : param.label + " " + part, base + std::to_string(param.slot + c + 1)});
                }
            }
            return entries;
        };
        return std::vector<LearnGroup>{{layerTitle(layer), entriesFor("layer/" + std::to_string(layer + 1) + "/source/")}, {tr("Selected clip"), entriesFor("selected-clip/source/")}};
    };
}

LearnList masterTransformLearn() {
    return []() { return std::vector<LearnGroup>{{std::string(), transformEntries("master/transform/")}}; };
}

void App::drawLearnButton(const char* id, const LearnList& list) {
    if (!list) {
        return;
    }
    const ImGuiStyle& style = ImGui::GetStyle();
    const float needed = ImGui::CalcTextSize(tr("MIDI learn")).x + style.FramePadding.x * 2.0f + style.ItemSpacing.x;
    if (ImGui::GetItemRectMax().x + needed <= ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x) {
        ImGui::SameLine();
    }
    ImGui::PushID(id);
    if (ImGui::SmallButton(tr("MIDI learn"))) {
        ImGui::OpenPopup("##learnMenu");
    }
    if (ImGui::BeginPopup("##learnMenu")) {
        const auto drawEntries = [this](const LearnGroup& group) {
            for (const LearnEntry& entry : group.entries) {
                ImGui::PushID(entry.target.c_str());
                if (ImGui::MenuItem(entry.label.c_str())) {
                    learnTarget(entry.target);
                }
                ImGui::PopID();
            }
        };
        for (const LearnGroup& group : list()) {
            if (group.title.empty()) {
                drawEntries(group);
            } else if (ImGui::BeginMenu(group.title.c_str())) {
                drawEntries(group);
                ImGui::EndMenu();
            }
        }
        ImGui::EndPopup();
    }
    ImGui::PopID();
}

int App::chainControlLayer(const EffectChain& slots) const {
    if (&slots == &engine_.comp.master.fx) {
        return kMasterChain;
    }
    for (int layer = 0; layer < kLayerCount; ++layer) {
        if (&slots == &engine_.comp.layers[static_cast<size_t>(layer)].fx) {
            return layer;
        }
    }
    return kNoChain;
}

LearnList App::effectLearn(const EffectChain& slots, int slot) const {
    const int chain = chainControlLayer(slots);
    const int effect = slots[static_cast<size_t>(slot)].effect;
    if (chain == kNoChain || effect < 0) {
        return {};
    }
    return [chain, slot, effect]() {
        const EffectDef& def = effectLibrary()[static_cast<size_t>(effect)];
        const auto entriesFor = [&](const std::string& start) {
            const std::string base = start + "fx/" + std::to_string(slot + 1) + "/";
            std::vector<LearnEntry> entries;
            for (int p = 0; p < kParamCount; ++p) {
                if (const char* name = def.paramNames[static_cast<size_t>(p)]) {
                    entries.push_back({tr(name), base + "param/" + std::to_string(p + 1)});
                }
            }
            entries.push_back({tr("Opacity"), base + "opacity"});
            entries.push_back({tr("Enable"), base + "enable"});
            return entries;
        };
        if (chain == kMasterChain) {
            return std::vector<LearnGroup>{{std::string(), entriesFor("master/")}};
        }
        return std::vector<LearnGroup>{{layerTitle(chain), entriesFor("layer/" + std::to_string(chain + 1) + "/")}, {tr("Selected layer"), entriesFor("selected/")}};
    };
}

bool App::drawTransformFields(Transform& transform, const TransformFields& options) {
    const Transform before = transform;
    const auto field = [&](TransformPart part, float shownScale, float low, float high, const char* format, ImGuiSliderFlags flags) {
        const bool animated = (options.animated & (1u << static_cast<unsigned>(part))) != 0;
        const std::string label = std::string(tr(transformPartLabel(part))) + (animated ? " ~" : "");
        float value = transformPartValue(transform, part) * shownScale;
        ImGui::BeginDisabled(animated);
        if (ui::sliderFloat(label.c_str(), &value, low, high, format, flags)) {
            setTransformPart(transform, part, value / shownScale);
        }
        ImGui::EndDisabled();
        if (!animated && ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
            const Transform neutral;
            if (part == TransformPart::Scale) {
                transform.scaleX = neutral.scaleX;
                transform.scaleY = neutral.scaleY;
            } else {
                setTransformPart(transform, part, transformPartValue(neutral, part));
            }
        }
        return animated;
    };
    const auto tip = [](bool animated, const char* text) {
        if (animated) {
            ImGui::SetItemTooltip("%s", tr("This value is animated. Change it under Animation below."));
        } else if (text != nullptr) {
            ImGui::SetItemTooltip("%s", text);
        }
    };
    const char* placeTip = tr("Position as a share of the picture size. Positive Y moves up. Right-click resets a value.");
    tip(field(TransformPart::X, 100.0f, -kTransformMaxShift * 100.0f, kTransformMaxShift * 100.0f, "%.1f %%", 0), placeTip);
    tip(field(TransformPart::Y, 100.0f, -kTransformMaxShift * 100.0f, kTransformMaxShift * 100.0f, "%.1f %%", 0), placeTip);

    const bool sidesAnimated = (options.animated & ((1u << static_cast<unsigned>(TransformPart::ScaleX)) | (1u << static_cast<unsigned>(TransformPart::ScaleY)))) != 0;
    if (transformLinkScale_ && !sidesAnimated) {
        tip(field(TransformPart::Scale, 1.0f, kTransformMinScale, kTransformMaxScale, "%.2f", ImGuiSliderFlags_Logarithmic), nullptr);
    } else {
        tip(field(TransformPart::ScaleX, 1.0f, kTransformMinScale, kTransformMaxScale, "%.2f", ImGuiSliderFlags_Logarithmic), nullptr);
        tip(field(TransformPart::ScaleY, 1.0f, kTransformMinScale, kTransformMaxScale, "%.2f", ImGuiSliderFlags_Logarithmic), nullptr);
    }
    ui::fieldLabel("");
    ImGui::Checkbox(tr("Link scale"), &transformLinkScale_);

    tip(field(TransformPart::Rotation, 1.0f, -kTransformMaxRotation, kTransformMaxRotation, tr("%.1f deg"), 0), nullptr);
    tip(field(TransformPart::RotationX, 1.0f, -kTransformMaxRotation, kTransformMaxRotation, tr("%.1f deg"), 0), tr("Tilts the picture backwards or forwards in perspective. Right click resets."));
    tip(field(TransformPart::RotationY, 1.0f, -kTransformMaxRotation, kTransformMaxRotation, tr("%.1f deg"), 0), tr("Turns the picture to the left or right in perspective. Right click resets."));
    ui::sliderFloat(tr("Anchor X"), &transform.anchorX, 0.0f, 1.0f, "%.2f");
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
        transform.anchorX = 0.5f;
    }
    ui::sliderFloat(tr("Anchor Y"), &transform.anchorY, 0.0f, 1.0f, "%.2f");
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
        transform.anchorY = 0.5f;
    }
    ImGui::SetItemTooltip("%s", tr("The point the picture turns and scales around, from 0 to 1 across the picture."));

    if (options.fit) {
        ui::fieldLabel(tr("Fit mode"));
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ui::beginCombo("##transformFit", tr(fitModeLabel(static_cast<int>(transform.fit))))) {
            for (int i = 0; i < kFitModeCount; ++i) {
                if (ImGui::Selectable(tr(fitModeLabel(i)), static_cast<int>(transform.fit) == i)) {
                    transform.fit = static_cast<FitMode>(i);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Fit keeps the whole picture, Fill covers the whole area and crops, Stretch ignores the aspect ratio, Original size shows the pixels one to one."));
    }
    ui::fieldLabel("");
    if (ImGui::SmallButton(tr("Reset transform"))) {
        const FitMode keep = transform.fit;
        transform = Transform{};
        transform.fit = options.fit ? FitMode::Fit : keep;
    }
    drawLearnButton("transformLearn", options.learn);
    normalizeTransform(transform);
    return !(transform == before);
}

void App::drawTransformSection(Transform& transform, const char* title, const char* id, const TransformFields& options) {
    if (ui::collapsingHeader(title)) {
        ImGui::PushID(id);
        drawTransformFields(transform, options);
        ImGui::PopID();
    }
}

namespace {

constexpr std::uint32_t kEverySlice = (1u << static_cast<unsigned>(kMaxSlices)) - 1u;

}

void App::drawSliceTarget(EffectSlot& slot) {
    const std::array<OutputSpec, kMaxOutputs>& specs = outputs_.specs();
    if (slot.sliceId == 0) {
        slot.sliceOutput = 0;
        slot.sliceId = sliceIdOf(specs[0], 0);
    }
    slot.sliceOutput = std::clamp(slot.sliceOutput, 0, kMaxOutputs - 1);
    const bool known = engine_.sliceKnown(slot.sliceOutput, slot.sliceId);
    std::string preview = tr("No slice");
    if (known) {
        const OutputSpec& spec = specs[static_cast<size_t>(slot.sliceOutput)];
        const int index = findSliceById(spec, slot.sliceId);
        preview = std::string(tr("Output")) + " " + std::to_string(slot.sliceOutput + 1) + " / " + (index >= 0 ? sliceName(spec, index) : std::string());
    } else {
        preview = std::string(tr("Output")) + " " + std::to_string(slot.sliceOutput + 1) + " / #" + std::to_string(slot.sliceId);
    }
    ui::fieldLabel(tr("Slice"));
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ui::beginCombo("##sliceTarget", preview.c_str())) {
        for (int output = 0; output < kMaxOutputs; ++output) {
            const OutputSpec& spec = specs[static_cast<size_t>(output)];
            const int count = sliceCount(spec);
            for (int i = 0; i < count; ++i) {
                const std::uint32_t id = sliceIdOf(spec, i);
                const std::string label = std::string(tr("Output")) + " " + std::to_string(output + 1) + " / " + sliceName(spec, i);
                ImGui::PushID(output * 1000 + i);
                if (ImGui::Selectable(label.c_str(), slot.sliceOutput == output && slot.sliceId == id)) {
                    slot.sliceOutput = output;
                    slot.sliceId = id;
                }
                ImGui::PopID();
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("%s", tr("The slice of an output this effect works on. The picture is placed inside the slice and cut by its mask. The link stays when the slice is moved or renamed."));
    if (!known && slot.sliceTarget == 0) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.3f, 1.0f), "%s", tr("This slice no longer exists. The picture passes through unchanged."));
        ImGui::PopTextWrapPos();
    }
    const char* targets[] = {tr("This slice"), tr("Several slices of the output"), tr("Whole output"), tr("A slice group of the output")};
    ui::fieldLabel(tr("Works on"));
    ImGui::SetNextItemWidth(-FLT_MIN);
    int target = std::clamp(slot.sliceTarget, 0, 3);
    if (ImGui::Combo("##sliceTargetMode", &target, targets, 4)) {
        slot.sliceTarget = target;
    }
    if (slot.sliceTarget == 3) {
        const OutputSpec& spec = specs[static_cast<size_t>(slot.sliceOutput)];
        if (spec.sliceGroups.empty()) {
            ImGui::TextDisabled("%s", tr("This output has no slice groups yet. Make them in the slice list of the output."));
        } else {
            const int group = std::clamp(slot.sliceGroup, 0, static_cast<int>(spec.sliceGroups.size()) - 1);
            ui::fieldLabel(tr("Group"));
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ui::beginCombo("##sliceGroup", spec.sliceGroups[static_cast<size_t>(group)].name.c_str())) {
                for (int g = 0; g < static_cast<int>(spec.sliceGroups.size()); ++g) {
                    if (ImGui::Selectable(spec.sliceGroups[static_cast<size_t>(g)].name.c_str(), g == slot.sliceGroup)) {
                        slot.sliceGroup = g;
                    }
                }
                ImGui::EndCombo();
            }
        }
    }
    ImGui::SetItemTooltip("%s", tr("This slice: only the slice above. Several slices: every slice of the same output, each gets the picture; B turns one off, S keeps only that one. Whole output: the picture is placed over the area of all slices of the output together."));
    if (slot.sliceTarget == 1) {
        const OutputSpec& spec = specs[static_cast<size_t>(slot.sliceOutput)];
        const int count = std::min(sliceCount(spec), kMaxSlices);
        for (int i = 0; i < count; ++i) {
            ImGui::PushID(i);
            const std::uint32_t bit = 1u << static_cast<unsigned>(i);
            const bool skipped = (slot.sliceSkip & bit) != 0;
            ImGui::PushStyleColor(ImGuiCol_Button, skipped ? ImVec4(0.55f, 0.2f, 0.2f, 1.0f) : ImGui::GetStyleColorVec4(ImGuiCol_Button));
            if (ImGui::SmallButton("B")) {
                slot.sliceSkip ^= bit;
            }
            ImGui::PopStyleColor();
            ImGui::SetItemTooltip("%s", tr("Bypass: this slice does not get the picture"));
            ImGui::SameLine();
            const bool solo = slot.sliceSkip == (kEverySlice & ~bit);
            ImGui::PushStyleColor(ImGuiCol_Button, solo ? ImVec4(0.2f, 0.45f, 0.25f, 1.0f) : ImGui::GetStyleColorVec4(ImGuiCol_Button));
            if (ImGui::SmallButton("S")) {
                slot.sliceSkip = solo ? 0u : (kEverySlice & ~bit);
            }
            ImGui::PopStyleColor();
            ImGui::SetItemTooltip("%s", tr("Solo: only this slice gets the picture. Press again to give it back to all."));
            ImGui::SameLine();
            ImGui::TextUnformatted(sliceName(spec, i).c_str());
            ImGui::PopID();
        }
    }
    const char* mirrors[] = {tr("No mirror"), tr("Mirror left/right"), tr("Mirror up/down"), tr("Mirror both")};
    ui::fieldLabel(tr("Mirror"));
    ImGui::SetNextItemWidth(-FLT_MIN);
    int mirror = std::clamp(slot.sliceMirror, 0, 3);
    if (ImGui::Combo("##sliceMirror", &mirror, mirrors, 4)) {
        slot.sliceMirror = mirror;
    }
    const char* modes[] = {tr("Place in slice"), tr("Mask"), tr("Inverted mask")};
    ui::fieldLabel(tr("Mode"));
    ImGui::SetNextItemWidth(-FLT_MIN);
    int mode = std::clamp(slot.sliceMode, 0, 2);
    if (ImGui::Combo("##sliceMode", &mode, modes, 3)) {
        slot.sliceMode = mode;
    }
    ImGui::SetItemTooltip("%s", tr("Place in slice moves and scales the picture into the slice. Mask keeps the picture where it is and shows it only inside the slices. Inverted mask shows it only outside."));
}

void App::drawTransformGizmo(const ImVec2& imageMin, const ImVec2& imageSize) {
    if (gizmo_.mode == 0 || imageSize.x < 8.0f || imageSize.y < 8.0f) {
        return;
    }
    selectedLayer_ = std::clamp(selectedLayer_, 0, kLayerCount - 1);
    selectedColumn_ = std::clamp(selectedColumn_, 0, kColumnCount - 1);
    Layer& layer = engine_.comp.layers[static_cast<size_t>(selectedLayer_)];
    const bool clipMode = gizmo_.mode == 1;
    if (clipMode && layer.cells[static_cast<size_t>(selectedColumn_)] < 0) {
        return;
    }
    Transform& stage = clipMode ? layer.clipTransform[static_cast<size_t>(selectedColumn_)] : layer.transform;
    const Transform& downstream = layer.transform;
    const bool useDownstream = clipMode && !transformIsIdentity(downstream);
    const float width = static_cast<float>(std::max(engine_.width(), 1));
    const float height = static_cast<float>(std::max(engine_.height(), 1));
    const TransformFrame frame = canvasFrame(width, height);

    const auto toScreen = [&](const std::array<float, 2>& canvas) {
        std::array<float, 2> point = canvas;
        if (useDownstream) {
            point = transformForward(downstream, frame, canvas[0] / width, canvas[1] / height);
        }
        return ImVec2(imageMin.x + point[0] / width * imageSize.x, imageMin.y + (1.0f - point[1] / height) * imageSize.y);
    };
    const auto toStage = [&](const ImVec2& screen) {
        std::array<float, 2> point = {(screen.x - imageMin.x) / imageSize.x * width, (1.0f - (screen.y - imageMin.y) / imageSize.y) * height};
        if (useDownstream) {
            const std::array<float, 2> uv = transformBackward(downstream, frame, point[0], point[1]);
            point = {uv[0] * width, uv[1] * height};
        }
        return point;
    };

    const std::array<std::array<float, 2>, 4> corners = transformCorners(stage, frame);
    std::array<ImVec2, 4> quad;
    for (size_t i = 0; i < 4; ++i) {
        quad[i] = toScreen(corners[i]);
    }
    const std::array<float, 2> pivotCanvas = transformForward(stage, frame, stage.anchorX, stage.anchorY);
    const ImVec2 pivot = toScreen(pivotCanvas);
    const ImVec2 topMiddle((quad[2].x + quad[3].x) * 0.5f, (quad[2].y + quad[3].y) * 0.5f);
    const ImVec2 bottomMiddle((quad[0].x + quad[1].x) * 0.5f, (quad[0].y + quad[1].y) * 0.5f);
    ImVec2 outward(topMiddle.x - bottomMiddle.x, topMiddle.y - bottomMiddle.y);
    const float outwardLength = std::max(std::hypot(outward.x, outward.y), 1e-3f);
    outward = ImVec2(outward.x / outwardLength, outward.y / outwardLength);
    const ImVec2 rotateHandle(topMiddle.x + outward.x * 26.0f, topMiddle.y + outward.y * 26.0f);

    ImGui::SetCursorScreenPos(imageMin);
    ImGui::InvisibleButton("##transformGizmo", imageSize);
    const bool hovered = ImGui::IsItemHovered();
    const ImVec2 mouse = ImGui::GetMousePos();

    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        gizmo_.op = 0;
        if (distance(mouse, pivot) <= kHandleRadius + 2.0f) {
            gizmo_.op = 4;
        } else if (distance(mouse, rotateHandle) <= kHandleRadius + 2.0f) {
            gizmo_.op = 3;
        } else {
            for (size_t i = 0; i < 4; ++i) {
                if (distance(mouse, quad[i]) <= kHandleRadius + 2.0f) {
                    gizmo_.op = 2;
                    break;
                }
            }
            if (gizmo_.op == 0 && insideQuad(quad, mouse)) {
                gizmo_.op = 1;
            }
        }
        if (gizmo_.op != 0) {
            gizmo_.start = stage;
            gizmo_.press = toStage(mouse);
        }
    }
    if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && gizmo_.op == 1) {
        const FitMode keep = stage.fit;
        stage = Transform{};
        stage.fit = keep;
        gizmo_.op = 0;
    }
    if (gizmo_.op != 0 && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        const std::array<float, 2> now = toStage(mouse);
        const std::array<float, 2> origin = transformForward(gizmo_.start, frame, gizmo_.start.anchorX, gizmo_.start.anchorY);
        Transform next = gizmo_.start;
        if (gizmo_.op == 1) {
            next.x = gizmo_.start.x + (now[0] - gizmo_.press[0]) / width;
            next.y = gizmo_.start.y + (now[1] - gizmo_.press[1]) / height;
        } else if (gizmo_.op == 2) {
            const float pressed = std::max(std::hypot(gizmo_.press[0] - origin[0], gizmo_.press[1] - origin[1]), 1.0f);
            const float ratio = std::hypot(now[0] - origin[0], now[1] - origin[1]) / pressed;
            next.scaleX = gizmo_.start.scaleX * ratio;
            next.scaleY = gizmo_.start.scaleY * ratio;
        } else if (gizmo_.op == 3) {
            const float from = std::atan2(gizmo_.press[1] - origin[1], gizmo_.press[0] - origin[0]);
            const float to = std::atan2(now[1] - origin[1], now[0] - origin[0]);
            float degrees = gizmo_.start.rotation + (to - from) * 180.0f / kPi;
            if (ImGui::GetIO().KeyShift) {
                degrees = std::round(degrees / 15.0f) * 15.0f;
            }
            next.rotation = wrapDegrees(degrees);
        } else if (gizmo_.op == 4) {
            const std::array<float, 2> uv = transformBackward(gizmo_.start, frame, now[0], now[1]);
            const std::array<float, 2> keep = transformForward(gizmo_.start, frame, 0.5f, 0.5f);
            next.anchorX = std::clamp(uv[0], 0.0f, 1.0f);
            next.anchorY = std::clamp(uv[1], 0.0f, 1.0f);
            const std::array<float, 2> moved = transformForward(next, frame, 0.5f, 0.5f);
            next.x += (keep[0] - moved[0]) / width;
            next.y += (keep[1] - moved[1]) / height;
        }
        normalizeTransform(next);
        stage = next;
    }
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        gizmo_.op = 0;
    }

    const std::array<float, 2> shownPivot = transformForward(stage, frame, stage.anchorX, stage.anchorY);
    const std::array<std::array<float, 2>, 4> shownCorners = transformCorners(stage, frame);
    std::array<ImVec2, 4> shown;
    for (size_t i = 0; i < 4; ++i) {
        shown[i] = toScreen(shownCorners[i]);
    }
    const ImVec2 shownPivotScreen = toScreen(shownPivot);
    const ImVec2 shownTop((shown[2].x + shown[3].x) * 0.5f, (shown[2].y + shown[3].y) * 0.5f);
    const ImVec2 shownRotate(shownTop.x + outward.x * 26.0f, shownTop.y + outward.y * 26.0f);
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImU32 line = IM_COL32(255, 230, 80, 235);
    draw->PushClipRect(imageMin, ImVec2(imageMin.x + imageSize.x, imageMin.y + imageSize.y), true);
    draw->AddPolyline(shown.data(), 4, line, ImDrawFlags_Closed, 1.5f);
    draw->AddLine(shownTop, shownRotate, line, 1.0f);
    draw->AddCircleFilled(shownRotate, kHandleRadius * 0.8f, line);
    for (const ImVec2& corner : shown) {
        draw->AddRectFilled(ImVec2(corner.x - 4.0f, corner.y - 4.0f), ImVec2(corner.x + 4.0f, corner.y + 4.0f), line);
    }
    draw->AddCircle(shownPivotScreen, kHandleRadius, IM_COL32(90, 255, 140, 240), 20, 2.0f);
    draw->AddLine(ImVec2(shownPivotScreen.x - 4.0f, shownPivotScreen.y), ImVec2(shownPivotScreen.x + 4.0f, shownPivotScreen.y), IM_COL32(90, 255, 140, 240), 1.0f);
    draw->AddLine(ImVec2(shownPivotScreen.x, shownPivotScreen.y - 4.0f), ImVec2(shownPivotScreen.x, shownPivotScreen.y + 4.0f), IM_COL32(90, 255, 140, 240), 1.0f);
    draw->PopClipRect();
}

}
