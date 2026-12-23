#include "app/ui_icons.hpp"
#include "app/app.hpp"
#include "app/canvas_tools.hpp"
#include "app/color_tools.hpp"
#include "app/creator.hpp"
#include "app/graph_canvas.hpp"
#include "app/shortcut_keys.hpp"
#include "app/ui_common.hpp"
#include "app/ui_scene_look.hpp"

#include "audio/audio_features.hpp"
#include "core/graph_clipboard.hpp"
#include "core/log.hpp"
#include "core/utf.hpp"
#include "platform/platform.hpp"
#include "scene3d/builtin_docs.hpp"
#include "scene3d/geometry_examples.hpp"
#include "scene3d/geometry_graph.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cfloat>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <fstream>
#include <map>
#include <functional>

namespace nvj {

namespace {

constexpr size_t kUndoLimit = 64;
constexpr int kPreviewWidth = 960;
constexpr int kPreviewHeight = 540;

void premultipliedPreview(const ImDrawList*, const ImDrawCmd*) {
    glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
}

void drawPreviewChecker(ImDrawList* list, ImVec2 low, ImVec2 high) {
    constexpr float kCell = 16.0f;
    list->AddRectFilled(low, high, IM_COL32(58, 58, 62, 255));
    int row = 0;
    for (float y = low.y; y < high.y; y += kCell, ++row) {
        int column = row;
        for (float x = low.x; x < high.x; x += kCell, ++column) {
            if ((column & 1) != 0) {
                list->AddRectFilled(ImVec2(x, y), ImVec2(std::min(x + kCell, high.x), std::min(y + kCell, high.y)), IM_COL32(92, 92, 98, 255));
            }
        }
    }
}

bool inputString(const char* label, std::string& value, size_t capacity) {
    char buffer[160];
    utf::copyTo(buffer, value);
    if (capacity > sizeof(buffer) - 1) {
        capacity = sizeof(buffer) - 1;
    }
    if (ImGui::InputText(label, buffer, capacity + 1)) {
        value = buffer;
        return true;
    }
    return false;
}

bool dragVec3(const char* label, Vec3& v, float speed, float lo, float hi, const char* format = "%.2f") {
    float values[3] = {v.x, v.y, v.z};
    if (ImGui::DragFloat3(label, values, speed, lo, hi, format)) {
        v = {values[0], values[1], values[2]};
        return true;
    }
    return false;
}

bool colorEdit(const char* label, std::array<float, 3>& color) {
    return colortools::edit3(label, color.data(), ImGuiColorEditFlags_NoInputs);
}

void shareWidthWithNames() {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    window->DC.ItemWidthDefault = std::floor(ImGui::GetContentRegionAvail().x * 0.5f);
    window->DC.ItemWidth = window->DC.ItemWidthDefault;
}

bool comboList(const char* label, int& index, const char* const* items, int count) {
    bool changed = false;
    if (ui::beginCombo(label, items[std::clamp(index, 0, count - 1)])) {
        for (int i = 0; i < count; ++i) {
            if (ImGui::Selectable(items[i], i == index)) {
                index = i;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

bool assetCombo(const char* label, std::string& value, const std::vector<AssetFile>& assets, bool modelsOnly, const ScenePack* pack) {
    bool changed = false;
    const std::string preview = value.empty() ? std::string(tr("(none)")) : value;
    if (ui::beginCombo(label, preview.c_str())) {
        if (ImGui::Selectable(tr("(none)"), value.empty())) {
            value.clear();
            changed = true;
        }
        for (const AssetFile& asset : assets) {
            const bool usable = modelsOnly ? isModelAssetName(asset.name) : isTextureAssetName(asset.name);
            ImGui::BeginDisabled(!usable);
            if (ImGui::Selectable(asset.name.c_str(), asset.name == value)) {
                value = asset.name;
                changed = true;
            }
            ImGui::EndDisabled();
            if (!usable && modelsOnly) {
                ImGui::SetItemTooltip("%s", tr("Only .glb files can be stored in a pack"));
            }
        }
        if (pack != nullptr) {
            const auto& packed = modelsOnly ? pack->models : pack->textures;
            for (const auto& entry : packed) {
                const bool inFolder = std::any_of(assets.begin(), assets.end(), [&](const AssetFile& a) { return a.name == entry.first; });
                if (!inFolder && ImGui::Selectable((entry.first + "  (" + tr("stored in this scene") + ")").c_str(), entry.first == value)) {
                    value = entry.first;
                    changed = true;
                }
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

void setStatus(CreatorState& cs, const std::string& text) {
    cs.status = text;
    cs.statusUntil = ImGui::GetTime() + 6.0;
}

void pushUndo(CreatorState& cs, const SceneDoc& before) {
    cs.undo.push_back(before);
    while (cs.undo.size() > kUndoLimit) {
        cs.undo.pop_front();
    }
    cs.redo.clear();
}

void markChanged(CreatorState& cs) {
    cs.dirty = true;
    cs.rebuild = true;
}

void clampSelection(CreatorState& cs) {
    if (cs.selectKind != CreatorSelect::Object) {
        cs.selectedIds.clear();
    }
    if (cs.selectKind == CreatorSelect::Object) {
        if (cs.doc.objects.empty()) {
            cs.selectKind = CreatorSelect::Scene;
            cs.selectIndex = 0;
        } else {
            cs.selectIndex = std::clamp(cs.selectIndex, 0, static_cast<int>(cs.doc.objects.size()) - 1);
        }
    } else if (cs.selectKind == CreatorSelect::Light) {
        if (cs.doc.lights.empty()) {
            cs.selectKind = CreatorSelect::Scene;
            cs.selectIndex = 0;
        } else {
            cs.selectIndex = std::clamp(cs.selectIndex, 0, static_cast<int>(cs.doc.lights.size()) - 1);
        }
    }
}

struct CreatorClipboard {
    std::vector<DocObject> objects;
    std::vector<GeometryGraph> graphs;
    std::vector<DocLight> lights;
};

CreatorClipboard& creatorClipboard() {
    static CreatorClipboard clipboard;
    return clipboard;
}

bool objectSelected(const CreatorState& cs, int index) {
    if (index < 0 || index >= static_cast<int>(cs.doc.objects.size()) || cs.selectKind != CreatorSelect::Object) {
        return false;
    }
    if (cs.selectIndex == index) {
        return true;
    }
    const std::string& id = cs.doc.objects[static_cast<size_t>(index)].id;
    return !id.empty() && std::find(cs.selectedIds.begin(), cs.selectedIds.end(), id) != cs.selectedIds.end();
}

std::vector<int> selectedObjects(const CreatorState& cs) {
    std::vector<int> out;
    if (cs.selectKind != CreatorSelect::Object) {
        return out;
    }
    for (const int i : docObjectOrder(cs.doc)) {
        if (objectSelected(cs, i)) {
            out.push_back(i);
        }
    }
    return out;
}

void selectObjects(CreatorState& cs, const std::vector<int>& indexes, int active) {
    cs.selectedIds.clear();
    const int count = static_cast<int>(cs.doc.objects.size());
    for (const int i : indexes) {
        if (i < 0 || i >= count) {
            continue;
        }
        DocObject& o = cs.doc.objects[static_cast<size_t>(i)];
        if (o.id.empty()) {
            o.id = docNewObjectId(cs.doc);
        }
        cs.selectedIds.push_back(o.id);
    }
    if (active < 0 || active >= count) {
        active = -1;
        for (const int i : indexes) {
            if (i >= 0 && i < count) {
                active = i;
                break;
            }
        }
    }
    if (active >= 0) {
        cs.selectKind = CreatorSelect::Object;
        cs.selectIndex = active;
    } else {
        cs.selectKind = CreatorSelect::Scene;
        cs.selectIndex = 0;
    }
}

void toggleObject(CreatorState& cs, int index) {
    std::vector<int> current = selectedObjects(cs);
    const auto found = std::find(current.begin(), current.end(), index);
    if (found != current.end()) {
        current.erase(found);
        const int active = cs.selectIndex == index ? (current.empty() ? -1 : current.back()) : cs.selectIndex;
        selectObjects(cs, current, active);
    } else {
        current.push_back(index);
        selectObjects(cs, current, index);
    }
}

AssetFolders assetFolders() {
    return AssetFolders{pathFromUtf8(modelDirectory()), pathFromUtf8(texturesDirectory()), pathFromUtf8(shaderDirectory())};
}

void loadInto(CreatorState& cs, const SceneDoc& doc, std::shared_ptr<ScenePack> pack, const std::filesystem::path& file) {
    cs.doc = doc;
    cs.cameraSelect = std::clamp(doc.activeCamera, 0, docCameraCount(doc) - 1);
    cs.pack = pack;
    cs.file = file;
    cs.source = pack ? AssetSource(assetFolders(), pack) : AssetSource(assetFolders());
    cs.undo.clear();
    cs.redo.clear();
    cs.dirty = false;
    cs.editing = false;
    cs.selectKind = CreatorSelect::Object;
    cs.selectIndex = 0;
    cs.selectedIds.clear();
    cs.collapsed.clear();
    cs.renameIndex = -1;
    cs.rebuild = true;
}

void startRebuild(CreatorState& cs) {
    const SceneDoc copy = cs.doc;
    const AssetSource source = cs.source;
    cs.pending = std::make_unique<ScenePlayer>(copy.name, [copy, source](const GltfLimits& limits) { return buildSceneFromDoc(copy, source.assets(), limits); });
    cs.pending->start();
    cs.rebuild = false;
}

void pollPreview(CreatorState& cs) {
    if (!cs.pending) {
        return;
    }
    const SceneState state = cs.pending->poll();
    if (state == SceneState::Ready) {
        cs.warnings = cs.pending->warnings();
        cs.buildError.clear();
        cs.shown = std::move(cs.pending);
    } else if (state == SceneState::Failed) {
        cs.buildError = cs.pending->error();
        cs.warnings.clear();
        cs.pending.reset();
        if (cs.doc.objects.empty()) {
            cs.shown.reset();
        }
    }
}

std::string safeStem(const std::string& name) {
    std::string stem;
    for (const char c : name) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (std::isalnum(u) || c == ' ' || c == '-' || c == '_' || c == '(' || c == ')') {
            stem.push_back(c);
        } else {
            stem.push_back('_');
        }
    }
    while (!stem.empty() && (stem.back() == ' ' || stem.back() == '.')) {
        stem.pop_back();
    }
    const auto first = stem.find_first_not_of(' ');
    stem = first == std::string::npos ? std::string() : stem.substr(first);
    utf::clamp(stem, 64);
    return stem.empty() ? std::string("Scene") : stem;
}

const char* bindTargetLabel(BindTarget target) {
    switch (target) {
    case BindTarget::Scale:
        return tr("Size");
    case BindTarget::Emissive:
        return tr("Glow");
    case BindTarget::Twist:
        return tr("Twist");
    case BindTarget::Lift:
        return tr("Lift");
    case BindTarget::Light:
        return tr("Light intensity");
    case BindTarget::Zoom:
        return tr("Zoom");
    case BindTarget::Hue:
        return tr("Colour shift");
    case BindTarget::Roughness:
        return tr("Roughness");
    case BindTarget::UvX:
        return tr("Texture shift X");
    case BindTarget::UvY:
        return tr("Texture shift Y");
    case BindTarget::Inflate:
        return tr("Inflate");
    case BindTarget::Ripple:
        return tr("Ripple");
    case BindTarget::Orbit:
        return tr("Orbit");
    case BindTarget::Tilt:
        return tr("Tilt");
    case BindTarget::Roll:
        return tr("Roll");
    case BindTarget::Fov:
        return tr("Field of view");
    case BindTarget::MoveX:
        return tr("Move X");
    case BindTarget::MoveY:
        return tr("Move Y");
    case BindTarget::MoveZ:
        return tr("Move Z");
    case BindTarget::Refraction:
        return tr("Glass refraction");
    case BindTarget::Dispersion:
        return tr("Glass dispersion");
    case BindTarget::Fresnel:
        return tr("Edge reflection");
    case BindTarget::Tint:
        return tr("Tint strength");
    case BindTarget::ShaderA:
        return tr("Shader value A");
    case BindTarget::ShaderB:
        return tr("Shader value B");
    }
    return tr("Size");
}

const char* bindSourceLabel(BindSource source) {
    static char bandLabels[kSceneBands][24];
    switch (source) {
    case BindSource::Bass:
        return tr("Bass");
    case BindSource::Mid:
        return tr("Mid");
    case BindSource::High:
        return tr("High");
    case BindSource::Level:
        return tr("Level");
    case BindSource::Kick:
        return tr("Kick");
    case BindSource::Beat:
        return tr("Beat");
    default:
        break;
    }
    const int band = std::clamp(static_cast<int>(source) - static_cast<int>(BindSource::Band1), 0, kSceneBands - 1);
    std::snprintf(bandLabels[band], sizeof(bandLabels[band]), tr("Band %d"), band + 1);
    return bandLabels[band];
}

bool bindingEditor(DocBindings& bindings, bool light, bool camera) {
    const char* sources[kBindSourceCount];
    for (int i = 0; i < kBindSourceCount; ++i) {
        sources[i] = bindSourceLabel(static_cast<BindSource>(i));
    }
    constexpr int kObjectTargets = 16;
    constexpr BindTarget objectTargets[kObjectTargets] = {BindTarget::Scale, BindTarget::Emissive, BindTarget::Twist, BindTarget::Lift, BindTarget::Hue, BindTarget::Roughness, BindTarget::UvX, BindTarget::UvY, BindTarget::Inflate, BindTarget::Ripple, BindTarget::Refraction, BindTarget::Dispersion, BindTarget::Fresnel, BindTarget::Tint, BindTarget::ShaderA, BindTarget::ShaderB};
    const char* targets[kObjectTargets];
    for (int i = 0; i < kObjectTargets; ++i) {
        targets[i] = bindTargetLabel(objectTargets[i]);
    }
    constexpr int kCameraTargets = 8;
    constexpr BindTarget cameraTargets[kCameraTargets] = {BindTarget::Zoom, BindTarget::Orbit, BindTarget::Tilt, BindTarget::Roll, BindTarget::Fov, BindTarget::MoveX, BindTarget::MoveY, BindTarget::MoveZ};
    const char* cameraLabels[kCameraTargets];
    for (int i = 0; i < kCameraTargets; ++i) {
        cameraLabels[i] = bindTargetLabel(cameraTargets[i]);
    }
    bool changed = false;
    ImGui::PushID("bindingRows");
    for (size_t i = 0; i < bindings.size(); ++i) {
        DocBinding& b = bindings[i];
        ImGui::PushID(static_cast<int>(i));
        changed |= ImGui::Checkbox("##on", &b.enabled);
        ImGui::SameLine();
        ImGui::BeginDisabled(!b.enabled);
        ImGui::SetNextItemWidth(ui::px(78.0f));
        int source = std::clamp(static_cast<int>(b.source), 0, kBindSourceCount - 1);
        if (comboList("##source", source, sources, kBindSourceCount)) {
            b.source = static_cast<BindSource>(source);
            changed = true;
        }
        ImGui::SameLine();
        if (light) {
            ImGui::TextUnformatted(bindTargetLabel(BindTarget::Light));
        } else if (camera) {
            ImGui::SetNextItemWidth(ui::px(128.0f));
            int target = 0;
            for (int t = 0; t < kCameraTargets; ++t) {
                if (cameraTargets[t] == b.target) {
                    target = t;
                }
            }
            if (comboList("##target", target, cameraLabels, kCameraTargets)) {
                b.target = cameraTargets[target];
                changed = true;
            }
        } else {
            ImGui::SetNextItemWidth(ui::px(128.0f));
            int target = 0;
            for (int t = 0; t < kObjectTargets; ++t) {
                if (objectTargets[t] == b.target) {
                    target = t;
                }
            }
            if (comboList("##target", target, targets, kObjectTargets)) {
                b.target = objectTargets[target];
                changed = true;
            }
        }
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-FLT_MIN);
        changed |= ImGui::DragFloat("##amount", &b.amount, 0.01f, -20.0f, 20.0f, "%.2f");
        ImGui::EndDisabled();
        ImGui::PopID();
    }
    ImGui::PopID();
    return changed;
}

bool animationEditor(std::array<DocAnimation, 2>& animations) {
    const char* kinds[] = {tr("Spin"), tr("Bob"), tr("Orbit"), tr("Pulse"), tr("Sway")};
    const char* axes[] = {"X", "Y", "Z"};
    bool changed = false;
    ImGui::PushID("animationRows");
    for (size_t i = 0; i < animations.size(); ++i) {
        DocAnimation& a = animations[i];
        ImGui::PushID(static_cast<int>(i));
        changed |= ImGui::Checkbox("##on", &a.enabled);
        ImGui::SameLine();
        ImGui::BeginDisabled(!a.enabled);
        ImGui::SetNextItemWidth(-FLT_MIN);
        int kind = static_cast<int>(a.kind);
        if (comboList("##kind", kind, kinds, 5)) {
            a.kind = static_cast<MotionKind>(kind);
            if (a.kind == MotionKind::Bob) {
                a.amount = 0.25f;
            } else if (a.kind == MotionKind::Orbit) {
                a.amount = 1.0f;
            } else if (a.kind == MotionKind::Pulse) {
                a.amount = 0.2f;
            } else if (a.kind == MotionKind::Sway) {
                a.amount = 20.0f;
            }
            changed = true;
        }
        if (a.enabled) {
            ImGui::Indent(24.0f);
            ImGui::SetNextItemWidth(-FLT_MIN);
            changed |= ImGui::DragFloat("##speed", &a.speed, 0.005f, -8.0f, 8.0f, a.beats ? tr("Speed %.3f turns per beat") : tr("Speed %.2f turns/s"));
            changed |= ImGui::Checkbox(trId("In time with the beat", "motionBeats"), &a.beats);
            if (a.kind != MotionKind::Spin) {
                const char* format = a.kind == MotionKind::Bob ? tr("Height %.2f") : (a.kind == MotionKind::Orbit ? tr("Radius %.2f") : (a.kind == MotionKind::Pulse ? tr("Strength %.2f") : tr("Angle %.0f deg")));
                ImGui::SetNextItemWidth(-FLT_MIN);
                changed |= ImGui::DragFloat("##amount", &a.amount, 0.01f, -50.0f, 50.0f, format);
            }
            if (a.kind == MotionKind::Spin || a.kind == MotionKind::Sway) {
                ImGui::SetNextItemWidth(-FLT_MIN);
                changed |= comboList("##axis", a.axis, axes, 3);
            }
            ImGui::SetNextItemWidth(-FLT_MIN);
            changed |= ImGui::DragFloat("##phase", &a.phase, 0.005f, -4.0f, 4.0f, tr("Offset per copy %.3f"));
            ImGui::Unindent(24.0f);
        }
        ImGui::EndDisabled();
        ImGui::PopID();
    }
    ImGui::PopID();
    return changed;
}

bool parentCombo(SceneDoc& doc, int index) {
    bool changed = false;
    const DocObject& self = doc.objects[static_cast<size_t>(index)];
    const int current = docObjectById(doc, self.parent);
    const std::string preview = current >= 0 ? doc.objects[static_cast<size_t>(current)].name : std::string(tr("(none)"));
    if (ui::beginCombo(tr("Parent"), preview.c_str())) {
        if (ImGui::Selectable(tr("(none)"), current < 0)) {
            changed = docSetParent(doc, index, -1);
        }
        for (int i = 0; i < static_cast<int>(doc.objects.size()); ++i) {
            if (i == index || !docCanParent(doc, index, i)) {
                continue;
            }
            ImGui::PushID(i);
            if (ImGui::Selectable(doc.objects[static_cast<size_t>(i)].name.c_str(), i == current)) {
                changed = docSetParent(doc, index, i);
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("%s", tr("The object moves, turns and scales with its parent and takes the music reactions of its parent on top of its own. Objects can be nested up to 8 levels. Deleting a parent moves its children up one level."));
    return changed;
}

bool geoInputPicker(GeometryGraph& graph, int index, size_t slot) {
    GeoNode& self = graph.nodes[static_cast<size_t>(index)];
    const std::string& current = self.inputs[slot];
    const int currentIndex = geoNodeIndex(graph, current);
    std::string preview = current.empty() ? std::string(tr("(none)")) : current;
    if (currentIndex >= 0) {
        preview = std::string(tr(geoNodeLabel(graph.nodes[static_cast<size_t>(currentIndex)].type))) + "  " + current;
    }
    bool changed = false;
    if (ui::beginCombo(slot == 0 ? tr("Input") : tr("Second input"), preview.c_str())) {
        if (ImGui::Selectable(tr("(none)"), current.empty())) {
            self.inputs[slot].clear();
            changed = true;
        }
        for (int i = 0; i < static_cast<int>(graph.nodes.size()); ++i) {
            const GeoNode& candidate = graph.nodes[static_cast<size_t>(i)];
            if (i == index || candidate.type == GeoNodeType::Output || geoInputWouldLoop(graph, index, candidate.id)) {
                continue;
            }
            ImGui::PushID(i);
            const std::string label = std::string(tr(geoNodeLabel(candidate.type))) + "  " + candidate.id;
            if (ImGui::Selectable(label.c_str(), candidate.id == current)) {
                self.inputs[slot] = candidate.id;
                changed = true;
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    return changed;
}

bool geoNodeParameters(GeoNode& n) {
    bool changed = false;
    switch (n.type) {
    case GeoNodeType::Primitive: {
        static const PrimitiveKind shapes[] = {PrimitiveKind::Sphere, PrimitiveKind::Cube, PrimitiveKind::Cylinder, PrimitiveKind::Cone, PrimitiveKind::Plane, PrimitiveKind::Torus, PrimitiveKind::TorusKnot,
                                               PrimitiveKind::Capsule, PrimitiveKind::Pyramid, PrimitiveKind::Ring, PrimitiveKind::Tube, PrimitiveKind::Disc, PrimitiveKind::Prism, PrimitiveKind::Icosphere};
        constexpr int shapeCount = static_cast<int>(sizeof(shapes) / sizeof(shapes[0]));
        const char* kinds[shapeCount];
        int kind = 0;
        for (int k = 0; k < shapeCount; ++k) {
            kinds[k] = tr(primitiveLabel(shapes[k]));
            if (shapes[k] == n.primitive) {
                kind = k;
            }
        }
        if (comboList(tr("Shape"), kind, kinds, shapeCount)) {
            n.primitive = shapes[kind];
            changed = true;
        }
        break;
    }
    case GeoNodeType::Subdivide:
        changed |= ui::sliderInt(tr("Levels"), &n.levels, 1, kGeoMaxLevels);
        break;
    case GeoNodeType::Transform:
        changed |= dragVec3(tr("Position"), n.move, 0.02f, -100.0f, 100.0f);
        changed |= dragVec3(tr("Rotation (degrees)"), n.rotate, 0.5f, -720.0f, 720.0f, "%.1f");
        changed |= dragVec3(tr("Scale"), n.scale, 0.01f, -100.0f, 100.0f);
        break;
    case GeoNodeType::Noise:
        changed |= ui::sliderFloat(tr("Amount"), &n.amount, -1.0f, 1.0f, "%.2f");
        changed |= ui::sliderFloat(tr("Frequency"), &n.frequency, 0.05f, 16.0f, "%.2f");
        changed |= ui::sliderInt(tr("Octaves"), &n.octaves, 1, kGeoMaxOctaves);
        changed |= ImGui::DragInt(tr("Seed"), &n.seed, 1.0f, 0, 99999);
        break;
    case GeoNodeType::Twist:
        changed |= ImGui::DragFloat(tr("Twist (degrees per unit)"), &n.amount, 0.5f, -720.0f, 720.0f, "%.1f");
        break;
    case GeoNodeType::Instance: {
        const char* kinds[kGeoInstanceKindCount];
        for (int k = 0; k < kGeoInstanceKindCount; ++k) {
            kinds[k] = tr(geoInstanceLabel(static_cast<GeoInstanceKind>(k)));
        }
        int kind = std::clamp(static_cast<int>(n.instance), 0, kGeoInstanceKindCount - 1);
        if (comboList(tr("Pattern"), kind, kinds, kGeoInstanceKindCount)) {
            n.instance = static_cast<GeoInstanceKind>(kind);
            changed = true;
        }
        changed |= ui::sliderInt(tr("Count"), &n.count, 1, static_cast<int>(kGeoMaxInstances));
        if (n.instance == GeoInstanceKind::Ring || n.instance == GeoInstanceKind::Scatter) {
            changed |= ImGui::DragFloat(tr("Radius"), &n.radius, 0.02f, 0.0f, 50.0f, "%.2f");
        } else {
            changed |= ImGui::DragFloat(tr("Spacing"), &n.spacing, 0.02f, 0.0f, 50.0f, "%.2f");
        }
        changed |= ui::sliderFloat(tr("Size variation"), &n.jitter, 0.0f, 1.0f, "%.2f");
        if (n.instance == GeoInstanceKind::Scatter || n.jitter > 0.0f) {
            changed |= ImGui::DragInt(tr("Seed"), &n.seed, 1.0f, 0, 99999);
        }
        break;
    }
    case GeoNodeType::Material:
        changed |= colorEdit(tr("Color"), n.color);
        changed |= ui::sliderFloat(tr("Metallic"), &n.metallic, 0.0f, 1.0f, "%.2f");
        changed |= ui::sliderFloat(tr("Roughness"), &n.roughness, 0.04f, 1.0f, "%.2f");
        changed |= colorEdit(tr("Glow color"), n.emissive);
        changed |= ui::sliderFloat(tr("Glow strength"), &n.emissiveStrength, 0.0f, 6.0f, "%.2f");
        changed |= ImGui::Checkbox(tr("Follow the layer colors"), &n.followPalette);
        break;
    case GeoNodeType::Audio: {
        const char* sources[kBindSourceCount];
        for (int i = 0; i < kBindSourceCount; ++i) {
            sources[i] = bindSourceLabel(static_cast<BindSource>(i));
        }
        const char* targets[kGeoAudioTargetCount];
        int target = 0;
        for (int i = 0; i < kGeoAudioTargetCount; ++i) {
            targets[i] = bindTargetLabel(kGeoAudioTargets[i]);
            if (kGeoAudioTargets[i] == n.target) {
                target = i;
            }
        }
        int source = std::clamp(static_cast<int>(n.source), 0, kBindSourceCount - 1);
        if (comboList(tr("Source"), source, sources, kBindSourceCount)) {
            n.source = static_cast<BindSource>(source);
            changed = true;
        }
        if (comboList(tr("Reaction"), target, targets, kGeoAudioTargetCount)) {
            n.target = kGeoAudioTargets[target];
            changed = true;
        }
        changed |= ImGui::DragFloat(tr("Amount"), &n.bindAmount, 0.01f, -4.0f, 4.0f, "%.2f");
        break;
    }
    case GeoNodeType::Merge:
    case GeoNodeType::Output:
        break;
    }
    return changed;
}

struct GeoCanvasUi {
    CanvasState canvas;
    bool open = false;
    std::string graph;
    bool pasteReady = false;
    double pasteCheck = -1.0e9;
    std::string status;
    double statusUntil = 0.0;
};

GeoCanvasUi& geoCanvasUi() {
    static GeoCanvasUi ui;
    return ui;
}

ImU32 geoAccent(GeoNodeType type) {
    static const ImU32 palette[kGeoNodeTypeCount] = {
        IM_COL32(70, 120, 170, 255), IM_COL32(100, 140, 110, 255), IM_COL32(120, 100, 170, 255), IM_COL32(150, 110, 70, 255),
        IM_COL32(150, 90, 120, 255), IM_COL32(100, 130, 140, 255), IM_COL32(90, 140, 110, 255), IM_COL32(170, 130, 70, 255),
        IM_COL32(140, 90, 160, 255), IM_COL32(170, 90, 70, 255)};
    const int index = static_cast<int>(type);
    return palette[index >= 0 && index < kGeoNodeTypeCount ? index : 0];
}

std::vector<std::string> geoIdsOf(const GeometryGraph& graph, const std::vector<int>& indexes) {
    std::vector<std::string> ids;
    for (int index : indexes) {
        if (index >= 0 && static_cast<size_t>(index) < graph.nodes.size()) {
            ids.push_back(graph.nodes[static_cast<size_t>(index)].id);
        }
    }
    return ids;
}

std::vector<int> geoIndexesOf(const GeometryGraph& graph, const std::vector<std::string>& ids) {
    std::vector<int> indexes;
    for (const std::string& id : ids) {
        const int index = geoNodeIndex(graph, id);
        if (index >= 0) {
            indexes.push_back(index);
        }
    }
    return indexes;
}

bool geoCanvasWindow(GeometryGraph& graph) {
    GeoCanvasUi& state = geoCanvasUi();
    if (!state.open) {
        return false;
    }
    if (state.graph != graph.name) {
        state.graph = graph.name;
        state.canvas = CanvasState();
        state.canvas.fitRequest = true;
    }
    ui::setNextWindowSize(ImVec2(760.0f, 640.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("Geometry graph canvas")) + "###geoCanvasWindow";
    if (!ui::beginTool(title.c_str(), &state.open)) {
        ImGui::End();
        return false;
    }
    bool changed = false;
    const double now = ImGui::GetTime();
    checkPaste("geometry", state.pasteCheck, state.pasteReady);
    GeometryGraph shown = graph;
    const bool anyUnplaced = std::any_of(shown.nodes.begin(), shown.nodes.end(), [](const GeoNode& n) { return !n.placed; });
    if (anyUnplaced) {
        geoAutoLayout(shown, true);
    }
    const std::shared_ptr<const GeoResult> result = evaluateGeometryGraphCached(graph);
    const std::vector<GraphIssue> issues = geometryGraphIssues(graph);

    std::vector<GeoNodeType> addTypes;
    bool hasOutput = false;
    for (const GeoNode& n : graph.nodes) {
        hasOutput = hasOutput || n.type == GeoNodeType::Output;
    }
    CanvasModel model;
    for (int k = 0; k < kGeoNodeTypeCount; ++k) {
        const GeoNodeType type = static_cast<GeoNodeType>(k);
        if (type == GeoNodeType::Output && hasOutput) {
            continue;
        }
        addTypes.push_back(type);
        model.addChoices.push_back(tr(geoNodeLabel(type)));
    }
    for (size_t i = 0; i < shown.nodes.size(); ++i) {
        const GeoNode& n = shown.nodes[i];
        CanvasNodeView view;
        view.title = tr(geoNodeLabel(n.type));
        view.subtitle = n.id;
        view.x = n.x;
        view.y = n.y;
        for (int slot = 0; slot < geoInputCount(n.type) && slot < 2; ++slot) {
            view.inputs.push_back(slot == 0 ? tr("Input") : tr("Second input"));
            const int from = geoNodeIndex(shown, n.inputs[static_cast<size_t>(slot)]);
            if (from >= 0) {
                model.edges.push_back({from, static_cast<int>(i), slot});
            }
        }
        view.output = n.type != GeoNodeType::Output;
        view.accent = geoAccent(n.type);
        view.bypass = n.bypass;
        view.canBypass = geoCanBypass(n.type);
        for (const GraphIssue& issue : issues) {
            if (issue.node == n.id) {
                view.severity = std::max(view.severity, issue.level == IssueLevel::Error ? 2 : 1);
                view.note = trMessage(issue.message);
            }
        }
        model.nodes.push_back(std::move(view));
    }
    model.canAdd = graph.nodes.size() < kGeoMaxNodes;
    model.canComment = graph.comments.size() < kMaxGraphComments;
    model.canPaste = state.pasteReady;
    if (ImGui::Button(tr("Arrange the nodes"))) {
        geoAutoLayout(graph, false);
        state.canvas.fitRequest = true;
        changed = true;
    }
    ImGui::SameLine();
    if (ImGui::Button(tr("Show everything"))) {
        state.canvas.fitRequest = true;
    }
    drawCanvasToggles(state.canvas.snap, state.canvas.overview, state.canvas.openFind);
    nextTool(buttonWidth(tr("Examples")));
    if (ImGui::Button(trId("Examples", "geoExamples"))) {
        ImGui::OpenPopup("##geoExampleList");
    }
    if (ImGui::BeginPopup("##geoExampleList")) {
        for (const GeometryExample& example : geometryExamples()) {
            if (ImGui::MenuItem(example.name)) {
                const std::string name = graph.name;
                graph = example.build();
                graph.name = name;
                geoAutoLayout(graph, false);
                state.canvas.nodes.clear();
                state.canvas.comments.clear();
                state.canvas.fitRequest = true;
                changed = true;
            }
            ImGui::SetItemTooltip("%s", tr(example.about));
        }
        ImGui::Separator();
        ImGui::TextDisabled("%s", tr("An example replaces the nodes of this graph. Undo brings them back."));
        ImGui::EndPopup();
    }
    nextTool(ui::px(130.0f));
    if (result->ok) {
        ImGui::TextDisabled("%zu / %zu  -  %.1f ms", graph.nodes.size(), kGeoMaxNodes, result->milliseconds);
    } else {
        ImGui::TextDisabled("%zu / %zu", graph.nodes.size(), kGeoMaxNodes);
    }
    nextTool(ImGui::CalcTextSize(tr("Undo and redo work like in the rest of the creator.")).x);
    ImGui::TextDisabled("%s", tr("Undo and redo work like in the rest of the creator."));
    if (!state.status.empty() && now < state.statusUntil) {
        ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s", state.status.c_str());
    }
    const auto say = [&](const std::string& text) {
        state.status = text;
        state.statusUntil = ImGui::GetTime() + 4.0;
    };
    const auto materialise = [&]() {
        if (anyUnplaced) {
            for (size_t i = 0; i < graph.nodes.size() && i < shown.nodes.size(); ++i) {
                graph.nodes[i].x = shown.nodes[i].x;
                graph.nodes[i].y = shown.nodes[i].y;
                graph.nodes[i].placed = true;
            }
        }
    };
    const float height = std::max(ImGui::GetContentRegionAvail().y - ui::px(250.0f), ui::px(220.0f));
    CanvasOutput out = drawGraphCanvas("geoCanvas", state.canvas, model, graph.comments, ImVec2(-FLT_MIN, height), nullptr);
    if (out.commentsChanged) {
        changed = true;
    }
    if (!out.moves.empty()) {
        materialise();
        for (const CanvasMove& move : out.moves) {
            if (move.node >= 0 && static_cast<size_t>(move.node) < graph.nodes.size()) {
                GeoNode& n = graph.nodes[static_cast<size_t>(move.node)];
                n.x = move.x;
                n.y = move.y;
                n.placed = true;
                changed = true;
            }
        }
    }
    if (out.linkMade && out.linkFrom >= 0 && out.linkTo >= 0 && static_cast<size_t>(out.linkFrom) < graph.nodes.size() && static_cast<size_t>(out.linkTo) < graph.nodes.size() && out.linkPort >= 0 && out.linkPort < 2) {
        const GeoNode& source = graph.nodes[static_cast<size_t>(out.linkFrom)];
        if (source.type != GeoNodeType::Output && !geoInputWouldLoop(graph, out.linkTo, source.id)) {
            graph.nodes[static_cast<size_t>(out.linkTo)].inputs[static_cast<size_t>(out.linkPort)] = source.id;
            changed = true;
        } else {
            say(tr("These two nodes cannot be connected: it would make a loop."));
        }
    }
    if (out.edgeRemoved && out.edgeTo >= 0 && static_cast<size_t>(out.edgeTo) < graph.nodes.size() && out.edgePort >= 0 && out.edgePort < 2) {
        graph.nodes[static_cast<size_t>(out.edgeTo)].inputs[static_cast<size_t>(out.edgePort)].clear();
        changed = true;
    }
    if (!out.removeNodes.empty()) {
        std::vector<int> descending = out.removeNodes;
        std::sort(descending.rbegin(), descending.rend());
        for (int index : descending) {
            geoRemoveNode(graph, index);
        }
        changed = true;
    }
    if (out.addChoice >= 0 && static_cast<size_t>(out.addChoice) < addTypes.size() && graph.nodes.size() < kGeoMaxNodes) {
        materialise();
        GeoNode created = makeGeoNode(addTypes[static_cast<size_t>(out.addChoice)], geoNewNodeId(graph));
        created.x = out.addAt.x;
        created.y = out.addAt.y;
        created.placed = true;
        if (out.addFrom >= 0 && static_cast<size_t>(out.addFrom) < graph.nodes.size() && geoInputCount(created.type) > 0 && graph.nodes[static_cast<size_t>(out.addFrom)].type != GeoNodeType::Output) {
            created.inputs[0] = graph.nodes[static_cast<size_t>(out.addFrom)].id;
        }
        graph.nodes.push_back(std::move(created));
        if (out.addInto.to >= 0 && out.addInto.port >= 0 && !geoInsertNode(graph, static_cast<int>(graph.nodes.size()) - 1, out.addInto.to, static_cast<size_t>(out.addInto.port))) {
            say(tr("This node does not fit into that wire"));
        }
        state.canvas.nodes = {static_cast<int>(graph.nodes.size()) - 1};
        state.canvas.comments.clear();
        changed = true;
    }
    if (out.insertNode >= 0 && out.insertInto.port >= 0) {
        if (geoInsertNode(graph, out.insertNode, out.insertInto.to, static_cast<size_t>(out.insertInto.port))) {
            say(tr("Inserted into the wire"));
            changed = true;
        } else {
            say(tr("This node does not fit into that wire"));
        }
    }
    if (!out.bypassNodes.empty()) {
        bool on = false;
        bool any = false;
        for (const int index : out.bypassNodes) {
            const GeoNode& n = graph.nodes[static_cast<size_t>(index)];
            on = on || (geoCanBypass(n.type) && !n.bypass);
        }
        for (const int index : out.bypassNodes) {
            GeoNode& n = graph.nodes[static_cast<size_t>(index)];
            if (geoCanBypass(n.type)) {
                n.bypass = on;
                any = true;
            }
        }
        say(any ? (on ? tr("Passing the first input through") : tr("Bypass off")) : tr("Only nodes with an input and an output can be bypassed"));
        changed = changed || any;
    }
    const std::vector<std::string> selectedIds = geoIdsOf(graph, state.canvas.nodes);
    if (out.copy || out.cut) {
        if (selectedIds.empty() && state.canvas.comments.empty()) {
            say(tr("Select nodes first."));
        } else {
            ImGui::SetClipboardText(copyGeoFragment(graph, selectedIds, state.canvas.comments).c_str());
            state.pasteReady = true;
            if (out.cut) {
                std::vector<int> descending = state.canvas.nodes;
                std::sort(descending.rbegin(), descending.rend());
                for (int index : descending) {
                    geoRemoveNode(graph, index);
                }
                for (int cid : state.canvas.comments) {
                    removeGraphComment(graph.comments, cid);
                }
                state.canvas.nodes.clear();
                state.canvas.comments.clear();
                changed = true;
            }
        }
    }
    if (out.duplicate && (!selectedIds.empty() || !state.canvas.comments.empty())) {
        const std::string fragment = copyGeoFragment(graph, selectedIds, state.canvas.comments);
        float minX = 1.0e9f;
        float minY = 1.0e9f;
        for (const GeoNode& n : shown.nodes) {
            if (std::find(selectedIds.begin(), selectedIds.end(), n.id) != selectedIds.end()) {
                minX = std::min(minX, n.x);
                minY = std::min(minY, n.y);
            }
        }
        for (int cid : state.canvas.comments) {
            const GraphComment* c = findGraphComment(graph.comments, cid);
            if (c) {
                minX = std::min(minX, c->x);
                minY = std::min(minY, c->y);
            }
        }
        materialise();
        GeometryGraph work = graph;
        const PasteResult duplicate = pasteGeoFragment(work, fragment, minX + 40.0f, minY + 40.0f);
        if (duplicate.ok) {
            graph = std::move(work);
            state.canvas.nodes = geoIndexesOf(graph, duplicate.keys);
            state.canvas.comments = duplicate.comments;
            changed = true;
        } else {
            say(trMessage(duplicate.error));
        }
    }
    if (out.paste) {
        const char* clip = ImGui::GetClipboardText();
        materialise();
        GeometryGraph work = graph;
        const PasteResult pasted = pasteGeoFragment(work, clip ? clip : "", out.pasteAt.x, out.pasteAt.y);
        if (pasted.ok) {
            graph = std::move(work);
            state.canvas.nodes = geoIndexesOf(graph, pasted.keys);
            state.canvas.comments = pasted.comments;
            changed = true;
            if (pasted.skipped > 0) {
                say(tr("Some parts could not be pasted."));
            }
        } else {
            say(trMessage(pasted.error));
        }
    }
    if (out.layout) {
        geoAutoLayout(graph, false);
        state.canvas.fitRequest = true;
        changed = true;
    }
    if (state.canvas.nodes.size() == 1 && static_cast<size_t>(state.canvas.nodes[0]) < graph.nodes.size()) {
        const size_t index = static_cast<size_t>(state.canvas.nodes[0]);
        ImGui::PushID(static_cast<int>(index));
        ImGui::SeparatorText((std::string(tr(geoNodeLabel(graph.nodes[index].type))) + "  " + graph.nodes[index].id).c_str());
        ImGui::BeginChild("##geoCanvasParams", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
        for (size_t slot = 0; slot < static_cast<size_t>(geoInputCount(graph.nodes[index].type)); ++slot) {
            ImGui::PushID(static_cast<int>(slot));
            changed |= geoInputPicker(graph, static_cast<int>(index), slot);
            ImGui::PopID();
        }
        changed |= geoNodeParameters(graph.nodes[index]);
        ImGui::EndChild();
        ImGui::PopID();
    } else {
        ImGui::TextDisabled("%s", tr("Click a node to edit it. Right click on empty space adds a node or a comment."));
        for (const GraphIssue& issue : issues) {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextColored(issue.level == IssueLevel::Error ? ImVec4(1.0f, 0.4f, 0.35f, 1.0f) : ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "%s", trMessage(issue.message).c_str());
            ImGui::PopTextWrapPos();
        }
    }
    ImGui::End();
    return changed;
}

bool geometryGraphEditor(GeometryGraph& graph) {
    bool changed = false;
    if (ImGui::Button(tr("Open the canvas"))) {
        geoCanvasUi().open = true;
    }
    ImGui::SetItemTooltip("%s", tr("Shows the nodes on a canvas with connections, comments and copy and paste."));
    changed |= geoCanvasWindow(graph);
    const std::shared_ptr<const GeoResult> result = evaluateGeometryGraphCached(graph);
    if (result->ok) {
        ImGui::TextDisabled("%zu %s, %zu %s, %zu %s, %.1f ms", result->vertices, tr("vertices"), result->indices / 3, tr("triangles"), std::max<size_t>(result->instances.size(), 1), tr("instances"), result->milliseconds);
    }
    for (const std::string& error : result->errors) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.35f, 1.0f), "%s", trMessage(error).c_str());
        ImGui::PopTextWrapPos();
    }
    for (const std::string& note : result->notes) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "%s", trMessage(note).c_str());
        ImGui::PopTextWrapPos();
    }
    int removeIndex = -1;
    for (int i = 0; i < static_cast<int>(graph.nodes.size()); ++i) {
        GeoNode& n = graph.nodes[static_cast<size_t>(i)];
        ImGui::PushID(i);
        const std::string header = std::string(tr(geoNodeLabel(n.type))) + "  " + n.id + "###geoNode";
        const bool open = ui::collapsingHeader(header.c_str(), n.type == GeoNodeType::Output ? 0 : ImGuiTreeNodeFlags_DefaultOpen);
        if (open) {
            for (size_t slot = 0; slot < static_cast<size_t>(geoInputCount(n.type)); ++slot) {
                ImGui::PushID(static_cast<int>(slot));
                changed |= geoInputPicker(graph, i, slot);
                ImGui::PopID();
            }
            changed |= geoNodeParameters(n);
            if (ImGui::Button(tr("Remove node"))) {
                removeIndex = i;
            }
        }
        ImGui::PopID();
    }
    if (removeIndex >= 0) {
        changed |= geoRemoveNode(graph, removeIndex);
    }
    ImGui::Spacing();
    if (graph.nodes.size() >= kGeoMaxNodes) {
        ImGui::TextDisabled("%s", tr("The graph has reached its limit of nodes"));
    } else if (ImGui::Button(tr("Add node"), ImVec2(-FLT_MIN, 0.0f))) {
        ImGui::OpenPopup("geoAddNode");
    }
    if (ImGui::BeginPopup("geoAddNode")) {
        bool hasOutput = false;
        std::string last;
        for (const GeoNode& n : graph.nodes) {
            hasOutput = hasOutput || n.type == GeoNodeType::Output;
            if (n.type != GeoNodeType::Output) {
                last = n.id;
            }
        }
        for (int k = 0; k < kGeoNodeTypeCount; ++k) {
            const GeoNodeType type = static_cast<GeoNodeType>(k);
            ImGui::BeginDisabled(type == GeoNodeType::Output && hasOutput);
            if (ImGui::MenuItem(tr(geoNodeLabel(type)))) {
                GeoNode created = makeGeoNode(type, geoNewNodeId(graph));
                if (geoInputCount(type) > 0) {
                    created.inputs[0] = last;
                }
                graph.nodes.push_back(created);
                changed = true;
            }
            ImGui::EndDisabled();
        }
        ImGui::EndPopup();
    }
    return changed;
}

bool graphObjectSection(CreatorState& cs, DocObject& o) {
    bool changed = false;
    SceneDoc& doc = cs.doc;
    int index = docGraphIndex(doc, o.graph);
    const std::string preview = index >= 0 ? o.graph : std::string(tr("(none)"));
    if (ui::beginCombo(tr("Graph"), preview.c_str())) {
        if (ImGui::Selectable(tr("(none)"), index < 0)) {
            o.graph.clear();
            changed = true;
        }
        for (int i = 0; i < static_cast<int>(doc.graphs.size()); ++i) {
            ImGui::PushID(i);
            if (ImGui::Selectable(doc.graphs[static_cast<size_t>(i)].name.c_str(), i == index)) {
                o.graph = doc.graphs[static_cast<size_t>(i)].name;
                changed = true;
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("%s", tr("Edit the graph below, every object that uses it follows."));
    const bool full = doc.graphs.size() >= kGeoMaxGraphs;
    ImGui::BeginDisabled(full);
    if (ImGui::Button(tr("New graph"))) {
        GeometryGraph fresh = makeDefaultGeometryGraph();
        fresh.name = docNewGraphName(doc);
        const int added = docAddGraph(doc, fresh);
        if (added >= 0) {
            o.graph = doc.graphs[static_cast<size_t>(added)].name;
            changed = true;
        }
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(index < 0);
    if (ImGui::Button(tr("Duplicate graph"))) {
        const int added = docDuplicateGraph(doc, index);
        if (added >= 0) {
            o.graph = doc.graphs[static_cast<size_t>(added)].name;
            changed = true;
        }
    }
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(index < 0);
    if (ImGui::Button(tr("Delete graph"))) {
        changed |= docRemoveGraph(doc, index);
        index = -1;
    }
    ImGui::EndDisabled();
    index = docGraphIndex(doc, o.graph);
    if (index >= 0) {
        std::string name = doc.graphs[static_cast<size_t>(index)].name;
        if (inputString(tr("Graph name"), name, kGeoMaxNameBytes)) {
            changed |= docRenameGraph(doc, index, name);
        }
        if (ui::collapsingHeader(tr("Geometry graph"), ImGuiTreeNodeFlags_DefaultOpen)) {
            changed |= geometryGraphEditor(doc.graphs[static_cast<size_t>(index)]);
        }
    } else {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Pick a graph or make a new one."));
        ImGui::PopTextWrapPos();
    }
    return changed;
}

struct CreatorLayout {
    int workspace = 0;
    float playbar = 0.0f;
    float shading = 0.0f;
};

CreatorLayout& creatorLayout() {
    static CreatorLayout layout;
    return layout;
}

void areaSplitter(const char* id, float& below) {
    const float thickness = ui::px(6.0f);
    ImGui::InvisibleButton(id, ImVec2(-FLT_MIN, thickness));
    const bool hot = ImGui::IsItemHovered() || ImGui::IsItemActive();
    if (hot) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
    }
    if (ImGui::IsItemActive()) {
        below -= ImGui::GetIO().MouseDelta.y;
    }
    ImGui::SetItemTooltip("%s", tr("Drag to make the areas above and below bigger or smaller"));
    const ImVec2 low = ImGui::GetItemRectMin();
    const ImVec2 high = ImGui::GetItemRectMax();
    const float middle = (low.y + high.y) * 0.5f;
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(low.x, middle - 1.0f), ImVec2(high.x, middle + 1.0f), hot ? ImGui::GetColorU32(ui::kAccent) : IM_COL32(70, 70, 76, 255));
}

struct MaterialPreset {
    const char* name;
    std::array<float, 3> color;
    float metallic;
    float roughness;
    std::array<float, 3> glow;
    float glowStrength;
    float opacity;
};

constexpr MaterialPreset kMaterialPresets[] = {
    {"White plastic", {0.92f, 0.92f, 0.92f}, 0.0f, 0.35f, {0.0f, 0.0f, 0.0f}, 0.0f, 1.0f},
    {"Black plastic", {0.04f, 0.04f, 0.045f}, 0.0f, 0.30f, {0.0f, 0.0f, 0.0f}, 0.0f, 1.0f},
    {"Clay", {0.72f, 0.60f, 0.52f}, 0.0f, 0.90f, {0.0f, 0.0f, 0.0f}, 0.0f, 1.0f},
    {"Rubber", {0.12f, 0.12f, 0.13f}, 0.0f, 1.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 1.0f},
    {"Chrome", {0.95f, 0.95f, 0.97f}, 1.0f, 0.08f, {0.0f, 0.0f, 0.0f}, 0.0f, 1.0f},
    {"Gold", {1.0f, 0.78f, 0.34f}, 1.0f, 0.20f, {0.0f, 0.0f, 0.0f}, 0.0f, 1.0f},
    {"Copper", {0.95f, 0.55f, 0.38f}, 1.0f, 0.30f, {0.0f, 0.0f, 0.0f}, 0.0f, 1.0f},
    {"Glass", {0.85f, 0.95f, 1.0f}, 0.0f, 0.05f, {0.0f, 0.0f, 0.0f}, 0.0f, 0.30f},
    {"Neon pink", {1.0f, 0.15f, 0.60f}, 0.0f, 0.40f, {1.0f, 0.15f, 0.60f}, 3.0f, 1.0f},
    {"Neon cyan", {0.10f, 0.90f, 1.0f}, 0.0f, 0.40f, {0.10f, 0.90f, 1.0f}, 3.0f, 1.0f},
    {"Neon green", {0.30f, 1.0f, 0.20f}, 0.0f, 0.40f, {0.30f, 1.0f, 0.20f}, 3.0f, 1.0f},
    {"Lava", {0.30f, 0.05f, 0.02f}, 0.0f, 0.80f, {1.0f, 0.35f, 0.05f}, 2.5f, 1.0f},
};

ImU32 shadeColor(const std::array<float, 3>& color, float factor, float alpha) {
    return ImGui::GetColorU32(ImVec4(std::clamp(color[0] * factor, 0.0f, 1.0f), std::clamp(color[1] * factor, 0.0f, 1.0f), std::clamp(color[2] * factor, 0.0f, 1.0f), alpha));
}

void drawMaterialBall(ImDrawList* list, ImVec2 center, float radius, const std::array<float, 3>& color, float metallic, float roughness, const std::array<float, 3>& glow, float glowStrength, float opacity) {
    std::array<float, 3> base = color;
    if (glowStrength > 0.0f) {
        const float mixAmount = std::clamp(glowStrength / 3.0f, 0.0f, 1.0f) * 0.7f;
        for (size_t i = 0; i < 3; ++i) {
            base[i] = base[i] * (1.0f - mixAmount) + glow[i] * mixAmount;
        }
        list->AddCircle(center, radius + 2.0f, shadeColor(glow, 1.0f, 0.75f), 0, 3.0f);
    }
    const float alpha = std::clamp(0.35f + opacity * 0.65f, 0.0f, 1.0f);
    list->AddCircleFilled(center, radius, shadeColor(base, 0.45f, alpha));
    list->AddCircleFilled(ImVec2(center.x - radius * 0.10f, center.y - radius * 0.10f), radius * 0.84f, shadeColor(base, 0.80f, alpha));
    list->AddCircleFilled(ImVec2(center.x - radius * 0.20f, center.y - radius * 0.20f), radius * 0.60f, shadeColor(base, 1.0f, alpha));
    const float shine = std::clamp(1.0f - roughness, 0.0f, 1.0f);
    const float spot = radius * (0.12f + roughness * 0.22f);
    const std::array<float, 3> white{1.0f, 1.0f, 1.0f};
    list->AddCircleFilled(ImVec2(center.x - radius * 0.38f, center.y - radius * 0.40f), spot, shadeColor(metallic > 0.5f ? base : white, metallic > 0.5f ? 1.6f : 1.0f, 0.25f + shine * 0.7f));
}

std::vector<std::string> listMaterialShaderFiles() {
    std::vector<std::string> out;
    std::error_code ec;
    const std::filesystem::path folder = pathFromUtf8(shaderDirectory());
    for (std::filesystem::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code entryEc;
        if (!it->is_regular_file(entryEc) || entryEc) {
            continue;
        }
        const std::string name = pathToUtf8(it->path().filename());
        if (!isShaderAssetName(name)) {
            continue;
        }
        std::ifstream stream(it->path(), std::ios::binary);
        char head[200] = {};
        stream.read(head, sizeof(head) - 1);
        if (isMaterialShaderText(std::string_view(head, static_cast<size_t>(std::max<std::streamsize>(stream.gcount(), 0))))) {
            out.push_back(name);
        }
        if (out.size() >= 200) {
            break;
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

const MaterialShaderInfo* creatorShaderInfo(CreatorState& cs, const std::string& name) {
    if (name.empty()) {
        return nullptr;
    }
    auto found = cs.shaderInfos.find(name);
    double& checkedAt = cs.shaderCheckedAt.try_emplace(name, -1.0).first->second;
    if (found != cs.shaderInfos.end() && checkedAt >= 0.0 && ImGui::GetTime() - checkedAt < 0.5) {
        return &found->second.second;
    }
    checkedAt = ImGui::GetTime();
    const std::filesystem::path path = pathFromUtf8(shaderDirectory()) / pathFromUtf8(name);
    std::error_code ec;
    const auto time = std::filesystem::last_write_time(path, ec);
    const long long stamp = ec ? -1 : static_cast<long long>(time.time_since_epoch().count());
    if (found != cs.shaderInfos.end() && found->second.first == stamp && stamp != -1) {
        return &found->second.second;
    }
    std::string text;
    bool have = false;
    if (stamp != -1) {
        std::vector<uint8_t> bytes;
        std::string error;
        if (readFileBytes(path, kMaterialMaxShaderBytes + 1, bytes, error)) {
            text.assign(bytes.begin(), bytes.end());
            have = true;
        }
    }
    if (!have && cs.pack) {
        const auto packed = cs.pack->shaders.find(name);
        if (packed != cs.pack->shaders.end()) {
            text.assign(packed->second.begin(), packed->second.end());
            have = true;
        }
    }
    MaterialShaderInfo info;
    if (have) {
        info = parseMaterialShader(text);
    } else {
        info.error = "The shader file is gone";
    }
    cs.shaderInfos[name] = {stamp, std::move(info)};
    return &cs.shaderInfos[name].second;
}

std::filesystem::path materialPresetFile() {
    return pathFromUtf8(userDataDir()) / "material_presets.json";
}

void loadMaterialPresets(CreatorState& cs) {
    if (cs.materialPresetsLoaded) {
        return;
    }
    cs.materialPresetsLoaded = true;
    std::vector<uint8_t> bytes;
    std::string error;
    if (!readFileBytes(materialPresetFile(), 1024u * 1024u, bytes, error)) {
        return;
    }
    if (!materialPresetsFromJson(std::string(bytes.begin(), bytes.end()), cs.materialPresets, error)) {
        logLine("Material presets could not be read: " + error);
    }
}

bool saveMaterialPresets(const CreatorState& cs) {
    const std::filesystem::path file = materialPresetFile();
    std::error_code ec;
    std::filesystem::create_directories(file.parent_path(), ec);
    std::filesystem::path temp = file;
    temp += ".tmp";
    {
        std::ofstream stream(temp, std::ios::binary | std::ios::trunc);
        const std::string text = materialPresetsToJson(cs.materialPresets);
        stream.write(text.data(), static_cast<std::streamsize>(text.size()));
        if (!stream) {
            return false;
        }
    }
    std::filesystem::rename(temp, file, ec);
    return !ec;
}

std::string newShaderFileName(const std::string& stem) {
    const std::filesystem::path folder = pathFromUtf8(shaderDirectory());
    for (int i = 1; i < 1000; ++i) {
        const std::string name = stem + (i == 1 ? std::string() : "_" + std::to_string(i)) + ".glsl";
        std::error_code ec;
        if (!std::filesystem::exists(folder / pathFromUtf8(name), ec)) {
            return name;
        }
    }
    return std::string();
}

bool glassEditor(DocMaterial& m) {
    bool changed = false;
    GlassSettings& g = m.glass;
    if (ImGui::BeginCombo(tr("Glass preset"), tr("Choose a look..."))) {
        for (const GlassPreset& preset : glassPresets()) {
            if (ImGui::Selectable(tr(preset.name))) {
                g = preset.settings;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    changed |= ui::sliderFloat(tr("Index of refraction"), &g.ior, kGlassMinIor, kGlassMaxIor, "%.2f");
    ImGui::SetItemTooltip("%s", tr("How much the glass bends the picture behind it. 1.0 is air and bends nothing, 1.5 is window glass, 2.4 is diamond."));
    changed |= ui::sliderFloat(tr("Refraction strength"), &g.refraction, 0.0f, kGlassMaxRefraction, "%.2f");
    ImGui::SetItemTooltip("%s", tr("Scales how far the picture behind the glass shifts. 0 shows it straight through."));
    changed |= ui::sliderFloat(tr("Dispersion"), &g.dispersion, 0.0f, 1.0f, "%.2f");
    ImGui::SetItemTooltip("%s", tr("Splits the colours like a prism: red, green and blue bend by a different amount."));
    changed |= ui::sliderFloat(tr("Edge reflection"), &g.fresnel, 0.0f, 1.0f, "%.2f");
    ImGui::SetItemTooltip("%s", tr("How much of the sky the glass reflects where you look at it from a flat angle (Fresnel)."));
    changed |= colorEdit(tr("Tint"), g.tint);
    changed |= ui::sliderFloat(tr("Transmission"), &g.transmission, 0.0f, 1.0f, "%.2f");
    ImGui::SetItemTooltip("%s", tr("How much light gets through. Lower values make the glass darker."));
    changed |= ui::sliderFloat(tr("Frost"), &g.blur, 0.0f, 1.0f, "%.2f");
    ImGui::SetItemTooltip("%s", tr("Blurs the picture behind the glass like frosted glass."));
    if (changed) {
        clampGlass(g);
    }
    return changed;
}

bool customShaderEditor(CreatorState& cs, DocMaterial& m) {
    bool changed = false;
    if (ImGui::BeginCombo(tr("Shader file"), m.shader.empty() ? tr("Choose a shader file...") : m.shader.c_str())) {
        if (ImGui::IsWindowAppearing()) {
            cs.materialShaders = listMaterialShaderFiles();
        }
        for (const std::string& name : cs.materialShaders) {
            if (ImGui::Selectable(name.c_str(), name == m.shader)) {
                m.shader = name;
                changed = true;
            }
        }
        if (cs.materialShaders.empty()) {
            ImGui::TextDisabled("%s", tr("No material shaders in the shader folder yet"));
        }
        ImGui::EndCombo();
    }
    if (ImGui::SmallButton(tr("Reload"))) {
        cs.shaderInfos.erase(m.shader);
        changed = true;
    }
    ImGui::SetItemTooltip("%s", tr("Reads the shader file again and builds the scene with it"));
    ImGui::SameLine();
    ImGui::BeginDisabled(m.shader.empty());
    if (ImGui::SmallButton(tr("Open in the shader editor"))) {
        cs.requestShaderEditor = m.shader;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::SmallButton(tr("New shader from the glass"))) {
        const std::string name = newShaderFileName("my_glass");
        if (!name.empty()) {
            std::error_code ec;
            std::filesystem::create_directories(pathFromUtf8(shaderDirectory()), ec);
            std::ofstream stream(pathFromUtf8(shaderDirectory()) / pathFromUtf8(name), std::ios::binary | std::ios::trunc);
            stream << glassShaderText();
            if (stream) {
                m.shader = name;
                cs.materialShaders = listMaterialShaderFiles();
                cs.requestShaderEditor = name;
                changed = true;
            }
        }
    }
    ImGui::SetItemTooltip("%s", tr("Copies the built-in glass shader into a new file in the shader folder and opens it"));
    const MaterialShaderInfo* info = creatorShaderInfo(cs, m.shader);
    ImGui::PushTextWrapPos(0.0f);
    if (info == nullptr) {
        ImGui::TextDisabled("%s", tr("Pick a material shader file. Material shaders start with the line // nyrexvj-material 1."));
    } else if (!info->ok) {
        char text[400];
        if (info->errorLine > 0) {
            std::snprintf(text, sizeof(text), tr("Error on line %d: %s"), info->errorLine, trMessage(info->error).c_str());
        } else {
            utf::copyTo(text, trMessage(info->error));
        }
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.35f, 1.0f), "%s", text);
        ImGui::TextDisabled("%s", tr("The object uses the standard material until the shader works."));
    } else {
        if (!info->name.empty()) {
            ImGui::TextDisabled("%s", info->name.c_str());
        }
        for (const MaterialParam& param : info->params) {
            ImGui::PushID(param.name.c_str());
            const DocShaderValue* stored = findShaderValue(m, param.name);
            std::array<float, 4> value = stored != nullptr ? stored->value : param.fallback;
            const std::string label = param.label + "##value";
            if (param.kind == MaterialParamKind::Color) {
                std::array<float, 3> color{std::clamp(value[0], 0.0f, 1.0f), std::clamp(value[1], 0.0f, 1.0f), std::clamp(value[2], 0.0f, 1.0f)};
                if (colorEdit(label.c_str(), color)) {
                    setShaderValue(m, param.name, {color[0], color[1], color[2], 1.0f});
                    changed = true;
                }
            } else {
                float v = clampParamValue(param, value[0]);
                if (ui::sliderFloat(label.c_str(), &v, param.low, param.high, "%.3f")) {
                    setShaderValue(m, param.name, {v, 0.0f, 0.0f, 0.0f});
                    changed = true;
                }
            }
            ImGui::PopID();
        }
        if (!info->params.empty() && ImGui::SmallButton(tr("Default values"))) {
            m.shaderValues.clear();
            changed = true;
        }
    }
    if (!cs.materialError.empty()) {
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.35f, 1.0f), "%s", tr("The graphics driver does not accept this shader:"));
        ImGui::TextUnformatted(cs.materialError.c_str());
        ImGui::TextDisabled("%s", tr("The show keeps the last working version of this shader, or the standard material when it never worked."));
    }
    ImGui::PopTextWrapPos();
    return changed;
}

bool materialPresetsEditor(CreatorState& cs, DocMaterial& m) {
    bool changed = false;
    loadMaterialPresets(cs);
    ui::sectionHeader(tr("Saved presets"));
    int remove = -1;
    if (ImGui::BeginCombo(tr("Load"), tr("Load a saved preset..."))) {
        for (size_t i = 0; i < cs.materialPresets.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));
            if (ImGui::Selectable(cs.materialPresets[i].name.c_str(), false, ImGuiSelectableFlags_AllowOverlap)) {
                applyMaterialPreset(m, cs.materialPresets[i].material);
                changed = true;
            }
            ImGui::SameLine(ImGui::GetContentRegionAvail().x + ImGui::GetCursorPosX() - ui::px(22.0f));
            if (ImGui::SmallButton("x")) {
                remove = static_cast<int>(i);
            }
            ImGui::SetItemTooltip("%s", tr("Delete preset"));
            ImGui::PopID();
        }
        if (cs.materialPresets.empty()) {
            ImGui::TextDisabled("%s", tr("No saved presets yet"));
        }
        ImGui::EndCombo();
    }
    if (remove >= 0) {
        cs.materialPresets.erase(cs.materialPresets.begin() + remove);
        saveMaterialPresets(cs);
    }
    inputString(tr("Preset name"), cs.materialPresetName, kMaterialMaxNameBytes);
    ImGui::BeginDisabled(cs.materialPresetName.empty());
    if (ImGui::Button(tr("Save as preset"))) {
        DocMaterialPreset preset;
        preset.name = cs.materialPresetName;
        applyMaterialPreset(preset.material, m);
        bool replaced = false;
        for (DocMaterialPreset& existing : cs.materialPresets) {
            if (existing.name == preset.name) {
                existing = preset;
                replaced = true;
            }
        }
        if (!replaced && cs.materialPresets.size() < kDocMaxMaterialPresets) {
            cs.materialPresets.push_back(preset);
        }
        setStatus(cs, saveMaterialPresets(cs) ? tr("Preset saved") : tr("The preset could not be saved"));
    }
    ImGui::EndDisabled();
    return changed;
}

bool wireEditor(DocMaterial& m) {
    bool changed = ImGui::Checkbox(trId("Wireframe", "docWire"), &m.wireframe);
    if (m.wireframe) {
        changed |= ui::sliderFloat(trId("Line width", "docWireWidth"), &m.wireWidth, 1.0f, kWireMaxWidth, "%.1f");
    }
    return changed;
}

bool shadingEditor(CreatorState& cs, DocObject& o) {
    bool changed = false;
    DocMaterial& m = o.material;
    const bool model = o.kind == PrimitiveKind::Model;
    const char* types[] = {model ? tr("Original glTF material") : tr("Standard PBR"), tr("Glass refraction"), tr("Custom GLSL")};
    int type = std::clamp(static_cast<int>(m.shading), 0, kMaterialShadingCount - 1);
    if (comboList(tr("Material type"), type, types, kMaterialShadingCount)) {
        m.shading = static_cast<MaterialShading>(type);
        if (m.shading == MaterialShading::Custom && m.shader.empty()) {
            cs.materialShaders = listMaterialShaderFiles();
            if (!cs.materialShaders.empty()) {
                m.shader = cs.materialShaders.front();
            }
        }
        changed = true;
    }
    ImGui::SetItemTooltip("%s", tr("Glass refraction bends the picture of the layers below. Custom GLSL runs your own material shader from the shader folder. The original files stay as they are."));
    if (model) {
        std::string preview = m.slot < 0 ? std::string(tr("All material slots")) : std::string(tr("Slot")) + " " + std::to_string(m.slot + 1);
        if (ImGui::BeginCombo(tr("Material slot"), preview.c_str())) {
            if (ImGui::Selectable(tr("All material slots"), m.slot < 0)) {
                m.slot = -1;
                changed = true;
            }
            for (int slot = 0; slot < kDocMaxMaterialSlots; ++slot) {
                const std::string label = std::string(tr("Slot")) + " " + std::to_string(slot + 1);
                if (ImGui::Selectable(label.c_str(), m.slot == slot)) {
                    m.slot = slot;
                    changed = true;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("A model with several materials can get the new material on one slot only. Slot 1 is the first material in the file."));
    }
    if (m.shading == MaterialShading::Standard) {
        if (model) {
            changed |= wireEditor(m);
        }
        return changed;
    }
    bool needsBackground = m.shading == MaterialShading::Glass;
    if (m.shading == MaterialShading::Glass) {
        changed |= glassEditor(m);
    } else {
        changed |= customShaderEditor(cs, m);
        const MaterialShaderInfo* info = creatorShaderInfo(cs, m.shader);
        needsBackground = info != nullptr && info->ok && info->background;
    }
    if (!model && m.shading == MaterialShading::Glass) {
        changed |= ImGui::Checkbox(tr("Double sided"), &m.doubleSided);
        ImGui::SetItemTooltip("%s", tr("Draws the back faces too. For closed glass objects leave it off, the front faces are enough."));
    }
    ImGui::PushTextWrapPos(0.0f);
    if (needsBackground) {
        ImGui::TextDisabled("%s", tr("Uses the picture behind it: the layers below this layer, as they look before this layer is mixed in. Here in the Clip Creator a test pattern stands in for them."));
        if (!cs.doc.background.transparent) {
            ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s", tr("The scene background is not transparent, so the glass only shows this scene."));
            if (ImGui::SmallButton(tr("Make the background transparent"))) {
                cs.doc.background.transparent = true;
                changed = true;
            }
        }
    } else {
        ImGui::TextDisabled("%s", tr("Does not use the picture behind it, no extra copy is made."));
    }
    ImGui::PopTextWrapPos();
    changed |= materialPresetsEditor(cs, m);
    if (ImGui::Button(model ? tr("Back to the original material") : tr("Back to the standard material"))) {
        m.shading = MaterialShading::Standard;
        changed = true;
    }
    return changed;
}

bool materialPresetPanel(DocMaterial& m) {
    bool changed = false;
    ui::sectionHeader(tr("Material presets"));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("Click a preset to put its values on the object. Textures stay."));
    ImGui::PopTextWrapPos();
    const float size = ui::px(58.0f);
    const float cell = ui::px(88.0f);
    const float labelHeight = ImGui::GetTextLineHeight();
    const float gap = ImGui::GetStyle().ItemSpacing.x;
    const int perRow = std::max(1, static_cast<int>((ImGui::GetContentRegionAvail().x + gap) / (cell + gap)));
    int index = 0;
    for (const MaterialPreset& preset : kMaterialPresets) {
        if (index % perRow != 0) {
            ImGui::SameLine();
        }
        ImGui::PushID(index);
        ImGui::InvisibleButton("##materialPreset", ImVec2(cell, size + labelHeight));
        const bool hovered = ImGui::IsItemHovered();
        const ImVec2 low = ImGui::GetItemRectMin();
        ImDrawList* list = ImGui::GetWindowDrawList();
        if (hovered) {
            list->AddRectFilled(low, ImGui::GetItemRectMax(), IM_COL32(255, 255, 255, 18), ui::px(4.0f));
        }
        drawMaterialBall(list, ImVec2(low.x + cell * 0.5f, low.y + size * 0.5f), size * 0.38f, preset.color, preset.metallic, preset.roughness, preset.glow, preset.glowStrength, preset.opacity);
        const char* label = tr(preset.name);
        list->PushClipRect(ImVec2(low.x, low.y + size), ImVec2(low.x + cell, low.y + size + labelHeight), true);
        const float labelWidth = ImGui::CalcTextSize(label).x;
        list->AddText(ImVec2(low.x + std::max(0.0f, (cell - labelWidth) * 0.5f), low.y + size), hovered ? IM_COL32(255, 255, 255, 255) : IM_COL32(185, 185, 192, 255), label);
        list->PopClipRect();
        ImGui::SetItemTooltip("%s", label);
        if (ImGui::IsItemClicked()) {
            m.color = preset.color;
            m.metallic = preset.metallic;
            m.roughness = preset.roughness;
            m.emissive = preset.glow;
            m.emissiveStrength = preset.glowStrength;
            m.opacity = preset.opacity;
            changed = true;
        }
        ImGui::PopID();
        ++index;
    }
    ui::sectionHeader(tr("Colors"));
    static const std::array<std::array<float, 3>, 16> kQuickColors = {{
        {1.0f, 1.0f, 1.0f}, {0.62f, 0.62f, 0.64f}, {0.25f, 0.25f, 0.27f}, {0.02f, 0.02f, 0.02f},
        {1.0f, 0.13f, 0.13f}, {1.0f, 0.48f, 0.0f}, {1.0f, 0.86f, 0.0f}, {0.55f, 1.0f, 0.0f},
        {0.0f, 0.85f, 0.35f}, {0.0f, 0.95f, 0.85f}, {0.0f, 0.6f, 1.0f}, {0.15f, 0.25f, 1.0f},
        {0.55f, 0.2f, 1.0f}, {0.95f, 0.2f, 1.0f}, {1.0f, 0.3f, 0.6f}, {0.55f, 0.32f, 0.18f},
    }};
    const float swatch = ui::px(24.0f);
    const int colorsPerRow = std::max(1, static_cast<int>((ImGui::GetContentRegionAvail().x + gap) / (swatch + gap)));
    for (size_t i = 0; i < kQuickColors.size(); ++i) {
        if (static_cast<int>(i) % colorsPerRow != 0) {
            ImGui::SameLine();
        }
        ImGui::PushID(static_cast<int>(i));
        const std::array<float, 3>& c = kQuickColors[i];
        if (ImGui::ColorButton("##quickColor", ImVec4(c[0], c[1], c[2], 1.0f), ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoDragDrop, ImVec2(swatch, swatch))) {
            m.color = c;
            changed = true;
        }
        ImGui::PopID();
    }
    return changed;
}

bool materialEditor(CreatorState& cs, DocObject& o) {
    bool changed = shadingEditor(cs, o);
    DocMaterial& m = o.material;
    if (m.shading == MaterialShading::Glass) {
        changed |= assetCombo(tr("Normal map"), m.normalTexture, cs.textures, false, cs.pack.get());
        return changed;
    }
    if (m.shading == MaterialShading::Custom) {
        ui::sectionHeader(tr("Colors and textures for the shader"));
    }
    const int graphIndex = o.kind == PrimitiveKind::Graph ? docGraphIndex(cs.doc, o.graph) : -1;
    const bool graphMaterial = graphIndex >= 0 && evaluateGeometryGraphCached(cs.doc.graphs[static_cast<size_t>(graphIndex)])->hasMaterial;
    if (graphMaterial) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("The Material node of the graph replaces these values."));
        ImGui::PopTextWrapPos();
    }
    struct Preset {
        const char* name;
        std::array<float, 3> color;
        float metallic;
        float roughness;
        float glow;
        float opacity;
    };
    static const Preset presets[] = {
        {"Matte", {0.8f, 0.8f, 0.8f}, 0.0f, 0.9f, 0.0f, 1.0f},
        {"Plastic", {0.85f, 0.2f, 0.2f}, 0.0f, 0.35f, 0.0f, 1.0f},
        {"Rubber", {0.08f, 0.08f, 0.09f}, 0.0f, 0.75f, 0.0f, 1.0f},
        {"Metal", {0.62f, 0.63f, 0.66f}, 1.0f, 0.35f, 0.0f, 1.0f},
        {"Chrome", {0.95f, 0.95f, 0.97f}, 1.0f, 0.05f, 0.0f, 1.0f},
        {"Gold", {1.0f, 0.77f, 0.34f}, 1.0f, 0.25f, 0.0f, 1.0f},
        {"Glass", {0.75f, 0.88f, 1.0f}, 0.0f, 0.05f, 0.0f, 0.3f},
        {"Neon", {1.0f, 0.2f, 0.8f}, 0.0f, 0.5f, 3.0f, 1.0f},
    };
    if (ImGui::BeginCombo(tr("Preset"), tr("Choose a look..."))) {
        for (const Preset& preset : presets) {
            if (ImGui::Selectable(tr(preset.name))) {
                m.color = preset.color;
                m.metallic = preset.metallic;
                m.roughness = preset.roughness;
                m.emissiveStrength = preset.glow;
                if (preset.glow > 0.0f) {
                    m.emissive = preset.color;
                }
                m.opacity = graphMaterial ? m.opacity : preset.opacity;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    changed |= colorEdit(tr("Color"), m.color);
    changed |= ui::sliderFloat(tr("Metallic"), &m.metallic, 0.0f, 1.0f, "%.2f");
    changed |= ui::sliderFloat(tr("Roughness"), &m.roughness, 0.04f, 1.0f, "%.2f");
    changed |= colorEdit(tr("Glow color"), m.emissive);
    changed |= ui::sliderFloat(tr("Glow strength"), &m.emissiveStrength, 0.0f, 6.0f, "%.2f");
    changed |= assetCombo(tr("Texture"), m.texture, cs.textures, false, cs.pack.get());
    changed |= assetCombo(tr("Normal map"), m.normalTexture, cs.textures, false, cs.pack.get());
    changed |= assetCombo(tr("Glow map"), m.emissiveTexture, cs.textures, false, cs.pack.get());
    changed |= ImGui::Checkbox(tr("Follow the layer colors"), &m.followPalette);
    ImGui::SetItemTooltip("%s", tr("The object takes the colors of the layer it plays on"));
    changed |= ImGui::Checkbox(tr("Double sided"), &m.doubleSided);
    changed |= wireEditor(m);
    if (!graphMaterial) {
        changed |= ui::sliderFloat(tr("Opacity"), &m.opacity, 0.0f, 1.0f, "%.2f");
        ImGui::SetItemTooltip("%s", tr("Below 1 the object is drawn translucent, after the solid objects and sorted by distance. Two translucent objects that cut through each other can show in the wrong order."));
    }
    return changed;
}

bool materialSection(CreatorState& cs, DocObject& o) {
    bool changed = o.kind == PrimitiveKind::Model ? shadingEditor(cs, o) : materialEditor(cs, o);
    if (o.material.shading != MaterialShading::Glass) {
        const DocPicture& picture = o.material.picture;
        changed |= sceneui::pictureEditor(o.material.picture, cs.pictureProblem ? cs.pictureProblem({picture.kind, picture.clip}) : nullptr);
    }
    return changed;
}

bool objectInspector(CreatorState& cs, DocObject& o) {
    bool changed = false;
    const char* repeatKinds[] = {tr("Off"), tr("Ring"), tr("Line")};
    changed |= inputString(tr("Name"), o.name, kDocMaxNameBytes);
    if (o.kind == PrimitiveKind::Model) {
        changed |= assetCombo(tr("Model"), o.model, cs.models, true, cs.pack.get());
    } else {
        ImGui::TextDisabled("%s", tr(primitiveLabel(o.kind)));
    }
    if (o.kind == PrimitiveKind::Graph) {
        changed |= graphObjectSection(cs, o);
    }
    if (o.kind == PrimitiveKind::Text) {
        changed |= sceneui::textEditor(o.text);
    }
    changed |= ImGui::Checkbox(tr("Visible"), &o.visible);
    ImGui::SameLine();
    changed |= ImGui::Checkbox(tr("Counts for camera framing"), &o.framing);
    if (cs.selectIndex >= 0 && cs.selectIndex < static_cast<int>(cs.doc.objects.size()) && &cs.doc.objects[static_cast<size_t>(cs.selectIndex)] == &o && cs.doc.objects.size() > 1) {
        changed |= parentCombo(cs.doc, cs.selectIndex);
    }

    if (ui::collapsingHeader(tr("Transform"), ImGuiTreeNodeFlags_DefaultOpen)) {
        changed |= dragVec3(tr("Position"), o.position, 0.02f, -1000.0f, 1000.0f);
        changed |= dragVec3(tr("Rotation (degrees)"), o.rotation, 0.5f, -100000.0f, 100000.0f, "%.1f");
        changed |= dragVec3(tr("Scale"), o.scale, 0.01f, -1000.0f, 1000.0f);
        int repeat = static_cast<int>(o.repeat.kind);
        if (comboList(tr("Repeat"), repeat, repeatKinds, 3)) {
            o.repeat.kind = static_cast<RepeatKind>(repeat);
            if (o.repeat.kind != RepeatKind::None && o.repeat.count < 2) {
                o.repeat.count = 6;
            }
            changed = true;
        }
        if (o.repeat.kind != RepeatKind::None) {
            changed |= ui::sliderInt(tr("Copies"), &o.repeat.count, 2, kSceneMaxRepeat);
            if (o.repeat.kind == RepeatKind::Ring) {
                changed |= ImGui::DragFloat(tr("Ring radius"), &o.repeat.radius, 0.02f, 0.0f, 500.0f, "%.2f");
            } else {
                changed |= ImGui::DragFloat(tr("Spacing"), &o.repeat.spacing, 0.02f, -500.0f, 500.0f, "%.2f");
            }
        }
    }
    if (ui::collapsingHeader(tr("Material"), ImGuiTreeNodeFlags_DefaultOpen)) {
        changed |= materialSection(cs, o);
    }
    if (ui::collapsingHeader(tr("Animation"), ImGuiTreeNodeFlags_DefaultOpen)) {
        changed |= animationEditor(o.animations);
    }
    if (ui::collapsingHeader(tr("Audio"), ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Sound moves this object: size, glow, twist and lift, and also colour, roughness, texture shift, inflate and ripple. Glass also follows refraction, dispersion, edge reflection and tint strength, roughness makes it frosted and ripple makes its surface wobble. Shader value A and B move the first two values of a custom shader. Four rows at most."));
        ImGui::PopTextWrapPos();
        changed |= bindingEditor(o.bindings, false, false);
    }
    return changed;
}

bool lightInspector(DocLight& l) {
    bool changed = false;
    const char* types[] = {tr("Directional"), tr("Point"), tr("Spotlight")};
    changed |= inputString(tr("Name"), l.name, kDocMaxNameBytes);
    int type = static_cast<int>(l.kind);
    if (comboList(tr("Type"), type, types, kLightKindCount)) {
        l.kind = static_cast<LightKind>(type);
        changed = true;
    }
    changed |= dragVec3(l.kind == LightKind::Directional ? tr("Direction (towards the light)") : tr("Position"), l.position, 0.02f, -500.0f, 500.0f);
    if (l.kind == LightKind::Spot) {
        changed |= dragVec3(tr("Points at"), l.target, 0.02f, -500.0f, 500.0f);
        changed |= ImGui::SliderFloat(tr("Angle"), &l.angle, kSpotMinAngle, kSpotMaxAngle, "%.0f", ImGuiSliderFlags_AlwaysClamp);
        changed |= ImGui::SliderFloat(tr("Softness"), &l.softness, 0.0f, 1.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    }
    changed |= colorEdit(tr("Color"), l.color);
    changed |= ImGui::DragFloat(tr("Intensity"), &l.intensity, l.kind == LightKind::Directional ? 0.05f : 0.5f, 0.0f, kDocMaxLightIntensity, "%.2f");
    if (l.kind != LightKind::Point) {
        changed |= ImGui::Checkbox(tr("Casts shadows"), &l.shadow);
        ImGui::SetItemTooltip("%s", tr("One directional light and two spotlights can cast shadows at the same time. Glass and see-through objects cast none."));
    }
    if (l.kind == LightKind::Spot) {
        changed |= ImGui::SliderFloat(tr("Light beam"), &l.beam, 0.0f, kBeamMaxStrength, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::SetItemTooltip("%s", tr("Shows the light in the air, also without fog. Four beams at most."));
    }
    if (ui::collapsingHeader(tr("Audio"), ImGuiTreeNodeFlags_DefaultOpen)) {
        changed |= bindingEditor(l.bindings, true, false);
    }
    return changed;
}

bool sceneInspector(SceneDoc& doc, int& cameraSelect, const ScenePlayer* shown) {
    bool changed = false;
    changed |= inputString(tr("Scene name"), doc.name, kDocMaxNameBytes);
    if (ui::collapsingHeader(tr("Cameras"), ImGuiTreeNodeFlags_DefaultOpen)) {
        const int count = docCameraCount(doc);
        cameraSelect = std::clamp(cameraSelect, 0, count - 1);
        for (int i = 0; i < count; ++i) {
            ImGui::PushID(i);
            const bool playing = doc.cutBeats <= 0.0f && doc.activeCamera == i;
            if (ImGui::Selectable(docCameraAt(doc, i).name.c_str(), cameraSelect == i)) {
                cameraSelect = i;
                if (doc.activeCamera != i) {
                    doc.activeCamera = i;
                    changed = true;
                }
            }
            if (playing) {
                ImGui::SameLine();
                ImGui::TextDisabled("%s", tr("playing"));
            }
            ImGui::PopID();
        }
        if (static_cast<size_t>(count) < kDocMaxCameras) {
            if (ImGui::Button(tr("New"))) {
                cameraSelect = docAddCamera(doc, DocCamera{});
                doc.activeCamera = cameraSelect;
                changed = true;
            }
            ImGui::SameLine();
            if (ImGui::Button(tr("Duplicate"))) {
                cameraSelect = docAddCamera(doc, docCameraAt(doc, cameraSelect));
                doc.activeCamera = cameraSelect;
                changed = true;
            }
            ImGui::SameLine();
        }
        ImGui::BeginDisabled(count <= 1);
        if (ImGui::Button(tr("Delete"))) {
            if (docRemoveCamera(doc, cameraSelect)) {
                cameraSelect = doc.activeCamera;
                changed = true;
            }
        }
        ImGui::EndDisabled();
        cameraSelect = std::clamp(cameraSelect, 0, docCameraCount(doc) - 1);
        ImGui::BeginDisabled(docCameraCount(doc) <= 1);
        changed |= ui::sliderFloat(tr("Cut (beats)"), &doc.cutBeats, 0.0f, 32.0f, "%.1f");
        ImGui::SetItemTooltip("%s", tr("Switches between all cameras of the scene after this many beats. 0 keeps the selected camera."));
        ImGui::BeginDisabled(doc.cutBeats <= 0.0f);
        changed |= ui::sliderFloat(tr("Glide into the next camera"), &doc.glide, 0.0f, 1.0f, "%.2f");
        ImGui::SetItemTooltip("%s", tr("The share of each shot that is used to move to the next camera. 0 cuts at once like before, 1 glides all the time."));
        int curve = doc.glideShape == CameraGlide::Linear ? 1 : 0;
        const char* curves[] = {tr("Smooth"), tr("Linear")};
        ImGui::BeginDisabled(doc.glide <= 0.0f);
        if (comboList(tr("Glide curve"), curve, curves, 2)) {
            doc.glideShape = curve == 1 ? CameraGlide::Linear : CameraGlide::Smooth;
            changed = true;
        }
        ImGui::EndDisabled();
        ImGui::EndDisabled();
        ImGui::EndDisabled();
        ImGui::Separator();
        DocCamera& c = docCameraAt(doc, cameraSelect);
        changed |= inputString(tr("Camera name"), c.name, kDocMaxNameBytes);
        changed |= ui::sliderFloat(tr("Distance"), &c.distance, 0.2f, 4.0f, "%.2f");
        changed |= ui::sliderFloat(tr("Height angle"), &c.pitchDegrees, -80.0f, 80.0f, "%.0f");
        changed |= ImGui::DragFloat(tr("Start angle"), &c.yawDegrees, 0.5f, -720.0f, 720.0f, "%.0f");
        changed |= ui::sliderFloat(tr("Field of view"), &c.fovDegrees, 15.0f, 110.0f, "%.0f");
        changed |= ui::sliderFloat(tr("Orbit speed"), &c.orbitSpeed, -2.0f, 2.0f, "%.2f");
        changed |= ui::sliderFloat(tr("Height sway"), &c.pitchSway, 0.0f, 30.0f, "%.0f");
        changed |= ui::sliderFloat(tr("Roll"), &c.rollDegrees, -180.0f, 180.0f, "%.0f");
        changed |= ui::sliderFloat(tr("Move X"), &c.move.x, -kSceneMaxMove, kSceneMaxMove, "%.2f");
        changed |= ui::sliderFloat(tr("Move Y"), &c.move.y, -kSceneMaxMove, kSceneMaxMove, "%.2f");
        changed |= ui::sliderFloat(tr("Move Z"), &c.move.z, -kSceneMaxMove, kSceneMaxMove, "%.2f");
        ImGui::BeginDisabled(docCameraCount(doc) <= 1 || doc.cutBeats <= 0.0f);
        changed |= ui::sliderFloat(tr("Shot length (beats)"), &c.beats, 0.0f, 32.0f, "%.1f");
        ImGui::SetItemTooltip("%s", tr("How many beats this camera stays before the next one. 0 uses the Cut value."));
        ImGui::EndDisabled();
        if (shown != nullptr && shown->state() == SceneState::Ready && !shown->scene().fileCameras.empty() && static_cast<size_t>(docCameraCount(doc)) < kDocMaxCameras) {
            ImGui::TextDisabled("%s", tr("Cameras in the models"));
            const std::vector<SceneFileCamera>& files = shown->scene().fileCameras;
            for (size_t i = 0; i < files.size(); ++i) {
                ImGui::PushID(static_cast<int>(i));
                const SceneFileCamera& file = files[i];
                const std::string name = file.name.empty() ? std::string(tr("Camera")) + " " + std::to_string(i + 1) : file.name;
                if (file.orthographic) {
                    ImGui::BeginDisabled();
                    ImGui::SmallButton((name + " (" + tr("orthographic") + ")").c_str());
                    ImGui::EndDisabled();
                    ImGui::SetItemTooltip("%s", tr("Orthographic cameras cannot be used."));
                } else {
                    char label[160];
                    std::snprintf(label, sizeof(label), tr("Use camera %s"), name.c_str());
                    if (ImGui::SmallButton(label)) {
                        const int added = docAddCamera(doc, docCameraFromScene(sceneCameraFromFile(file, shown->fitCenter(), shown->fitRadius()), name));
                        docCameraAt(doc, added).name = utf::cut(name, kDocMaxNameBytes);
                        cameraSelect = added;
                        doc.activeCamera = added;
                        changed = true;
                    }
                    ImGui::SetItemTooltip("%s", tr("Copies this camera of the model file into the scene as a normal camera. Its view is stored relative to the centre and size of the whole scene, so it follows the scene and not the model."));
                }
                ImGui::PopID();
            }
        }
        ImGui::TextDisabled("%s", tr("Audio"));
        changed |= bindingEditor(c.bindings, false, true);
    }
    if (ui::collapsingHeader(tr("Sky and exposure"), ImGuiTreeNodeFlags_DefaultOpen)) {
        changed |= colorEdit(tr("Sky top"), doc.sky.top);
        changed |= colorEdit(tr("Horizon"), doc.sky.horizon);
        changed |= colorEdit(tr("Ground"), doc.sky.ground);
        changed |= ui::sliderFloat(tr("Sky brightness"), &doc.sky.intensity, 0.0f, 3.0f, "%.2f");
        changed |= ui::sliderFloat(tr("Exposure"), &doc.exposure, 0.2f, 3.0f, "%.2f");
        changed |= sceneui::skySwitch(doc);
    }
    changed |= sceneui::lookSections(doc);
    if (ui::collapsingHeader(tr("Background"), ImGuiTreeNodeFlags_DefaultOpen)) {
        changed |= ImGui::Checkbox(tr("Transparent background"), &doc.background.transparent);
        ImGui::SetItemTooltip("%s", tr("Switch on to draw the scene without a background, so the layers below show through. Off fills the background with the color below."));
        ImGui::BeginDisabled(doc.background.transparent);
        changed |= colorEdit(tr("Background color"), doc.background.color);
        ImGui::EndDisabled();
        changed |= ui::sliderFloat(tr("Scene opacity"), &doc.background.opacity, 0.0f, 1.0f, "%.2f");
        ImGui::SetItemTooltip("%s", tr("Fades the whole scene, background included, like the opacity of a layer, but stored in the clip."));
        int translucency = static_cast<int>(doc.translucency);
        const char* translucencyItems[] = {tr("Sorted per object"), tr("Sorted per object, stable order"), tr("Weighted blended, no sorting")};
        if (comboList(tr("Translucent objects"), translucency, translucencyItems, 3)) {
            doc.translucency = static_cast<TranslucentOrder>(std::clamp(translucency, 0, 2));
            changed = true;
        }
        ImGui::SetItemTooltip("%s", tr("How translucent objects are drawn over each other. Sorted per object draws them from far to near by the distance of their centre and uses the order of the list when two are equally far. The stable order decides such ties by the objects themselves, so the order of the list never changes the picture. Weighted blended draws all translucent objects in one pass with weights by depth: no sorting and no dependence on the list, but the result is an approximation, and a graphics card without float render targets falls back to the stable order."));
    }
    return changed;
}

ImU32 gizmoAxisColor(gizmo::Axis axis, bool hot, float alpha = 1.0f) {
    const int a = static_cast<int>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f);
    if (hot) {
        return IM_COL32(255, 214, 64, a);
    }
    switch (axis) {
    case gizmo::Axis::X:
        return IM_COL32(236, 72, 78, a);
    case gizmo::Axis::Y:
        return IM_COL32(126, 204, 62, a);
    case gizmo::Axis::Z:
        return IM_COL32(66, 136, 246, a);
    default:
        return IM_COL32(230, 230, 235, a);
    }
}

struct GizmoFrame {
    bool valid = false;
    bool object = false;
    int index = -1;
    gizmo::Viewport view;
    gizmo::Screen origin;
    Vec3 worldOrigin;
    float length = 1.0f;
    std::array<Vec3, 3> axes{};
    std::array<gizmo::Screen, 3> tips{};
    std::array<std::array<ImVec2, 49>, 3> rings{};
    std::array<bool, 3> towardViewer{};
};

Vec3 ringBasis(gizmo::Axis axis, int which) {
    switch (axis) {
    case gizmo::Axis::X:
        return which == 0 ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{0.0f, 0.0f, 1.0f};
    case gizmo::Axis::Y:
        return which == 0 ? Vec3{0.0f, 0.0f, 1.0f} : Vec3{1.0f, 0.0f, 0.0f};
    default:
        return which == 0 ? Vec3{1.0f, 0.0f, 0.0f} : Vec3{0.0f, 1.0f, 0.0f};
    }
}

GizmoFrame buildGizmoFrame(const CreatorState& cs, const SceneRenderer& renderer, ImVec2 pos, ImVec2 size) {
    GizmoFrame f;
    if (!renderer.lastEditorValid() || cs.tool == gizmo::Tool::Select) {
        return f;
    }
    if (cs.selectKind == CreatorSelect::Object && cs.selectIndex >= 0 && cs.selectIndex < static_cast<int>(cs.doc.objects.size())) {
        f.object = true;
        f.index = cs.selectIndex;
        f.worldOrigin = gizmo::objectWorldPosition(cs.doc, cs.selectIndex);
    } else if (cs.selectKind == CreatorSelect::Light && cs.selectIndex >= 0 && cs.selectIndex < static_cast<int>(cs.doc.lights.size()) && cs.tool == gizmo::Tool::Move) {
        f.object = false;
        f.index = cs.selectIndex;
        f.worldOrigin = cs.doc.lights[static_cast<size_t>(cs.selectIndex)].position;
    } else {
        return f;
    }
    f.view = gizmo::Viewport{pos.x, pos.y, size.x, size.y};
    const Mat4& viewProj = renderer.lastEditorViewProj();
    f.origin = gizmo::project(viewProj, f.view, f.worldOrigin);
    if (!f.origin.visible) {
        return f;
    }
    const float probe = std::max(renderer.lastEditorRadius(), 0.05f) * 0.2f;
    float widest = 0.0f;
    for (int a = 0; a < 3; ++a) {
        const gizmo::Axis axis = static_cast<gizmo::Axis>(a);
        f.axes[static_cast<size_t>(a)] = cs.tool == gizmo::Tool::Scale && f.object ? gizmo::objectWorldAxis(cs.doc, f.index, axis) : gizmo::axisVector(axis);
        const gizmo::Screen tip = gizmo::project(viewProj, f.view, f.worldOrigin + f.axes[static_cast<size_t>(a)] * probe);
        if (tip.visible) {
            widest = std::max(widest, std::hypot(tip.x - f.origin.x, tip.y - f.origin.y));
        }
    }
    if (widest < 1.0f) {
        return f;
    }
    const float wanted = cs.tool == gizmo::Tool::Rotate ? ui::px(70.0f) : ui::px(84.0f);
    f.length = probe * wanted / widest;
    for (int a = 0; a < 3; ++a) {
        const size_t k = static_cast<size_t>(a);
        f.tips[k] = gizmo::project(viewProj, f.view, f.worldOrigin + f.axes[k] * f.length);
        f.towardViewer[k] = f.tips[k].visible && f.tips[k].depth < f.origin.depth;
        const gizmo::Axis axis = static_cast<gizmo::Axis>(a);
        const Vec3 u = ringBasis(axis, 0);
        const Vec3 v = ringBasis(axis, 1);
        for (int i = 0; i <= 48; ++i) {
            const float t = static_cast<float>(i) / 48.0f * 6.2831853f;
            const Vec3 p = f.worldOrigin + (u * std::cos(t) + v * std::sin(t)) * f.length;
            const gizmo::Screen s = gizmo::project(viewProj, f.view, p);
            f.rings[k][static_cast<size_t>(i)] = ImVec2(s.x, s.y);
        }
    }
    f.valid = true;
    return f;
}

gizmo::Axis hoveredGizmoAxis(const CreatorState& cs, const GizmoFrame& f, ImVec2 mouse) {
    if (!f.valid) {
        return gizmo::Axis::None;
    }
    const float reach = ui::px(8.0f);
    if (cs.tool == gizmo::Tool::Scale && std::hypot(mouse.x - f.origin.x, mouse.y - f.origin.y) < reach * 1.4f) {
        return gizmo::Axis::Free;
    }
    gizmo::Axis best = gizmo::Axis::None;
    float bestDistance = reach;
    for (int a = 0; a < 3; ++a) {
        const size_t k = static_cast<size_t>(a);
        float distance = 1e9f;
        if (cs.tool == gizmo::Tool::Rotate) {
            for (size_t i = 0; i + 1 < f.rings[k].size(); ++i) {
                distance = std::min(distance, gizmo::distanceToSegment(mouse.x, mouse.y, f.rings[k][i].x, f.rings[k][i].y, f.rings[k][i + 1].x, f.rings[k][i + 1].y));
            }
        } else if (f.tips[k].visible) {
            distance = gizmo::distanceToSegment(mouse.x, mouse.y, f.origin.x, f.origin.y, f.tips[k].x, f.tips[k].y);
        }
        if (distance < bestDistance) {
            bestDistance = distance;
            best = static_cast<gizmo::Axis>(a);
        }
    }
    return best;
}

void drawGizmo(const CreatorState& cs, const GizmoFrame& f, ImDrawList* list) {
    if (!f.valid) {
        return;
    }
    const gizmo::Axis hot = cs.dragging ? cs.dragAxis : cs.hoverAxis;
    const float thick = ui::px(2.5f);
    const ImVec2 o(f.origin.x, f.origin.y);
    if (cs.tool == gizmo::Tool::Rotate) {
        for (int a = 0; a < 3; ++a) {
            const size_t k = static_cast<size_t>(a);
            const bool isHot = hot == static_cast<gizmo::Axis>(a);
            list->AddPolyline(f.rings[k].data(), static_cast<int>(f.rings[k].size()), gizmoAxisColor(static_cast<gizmo::Axis>(a), isHot), ImDrawFlags_None, isHot ? thick * 1.5f : thick);
        }
        list->AddCircle(o, ui::px(5.0f), IM_COL32(240, 240, 245, 220), 16, ui::px(1.5f));
        if (cs.dragging) {
            char text[48];
            std::snprintf(text, sizeof(text), "%+.1f\xC2\xB0", cs.dragAccumAngle * 57.2957795f);
            list->AddText(ImVec2(o.x + ui::px(12.0f), o.y - ui::px(28.0f)), IM_COL32(255, 255, 255, 235), text);
        }
        return;
    }
    for (int a = 0; a < 3; ++a) {
        const size_t k = static_cast<size_t>(a);
        if (!f.tips[k].visible) {
            continue;
        }
        const bool isHot = hot == static_cast<gizmo::Axis>(a) || (cs.tool == gizmo::Tool::Scale && hot == gizmo::Axis::Free);
        const ImU32 color = gizmoAxisColor(static_cast<gizmo::Axis>(a), isHot);
        const ImVec2 tip(f.tips[k].x, f.tips[k].y);
        list->AddLine(o, tip, color, isHot ? thick * 1.5f : thick);
        const float dx = tip.x - o.x;
        const float dy = tip.y - o.y;
        const float len = std::max(std::hypot(dx, dy), 0.001f);
        const ImVec2 dir(dx / len, dy / len);
        const ImVec2 side(-dir.y, dir.x);
        if (cs.tool == gizmo::Tool::Move) {
            const float head = ui::px(12.0f);
            const float wide = ui::px(6.0f);
            list->AddTriangleFilled(ImVec2(tip.x + dir.x * head, tip.y + dir.y * head), ImVec2(tip.x + side.x * wide, tip.y + side.y * wide), ImVec2(tip.x - side.x * wide, tip.y - side.y * wide), color);
        } else {
            const float box = ui::px(5.0f);
            list->AddRectFilled(ImVec2(tip.x - box, tip.y - box), ImVec2(tip.x + box, tip.y + box), color);
        }
        const char* letter = a == 0 ? "X" : (a == 1 ? "Y" : "Z");
        list->AddText(ImVec2(tip.x + dir.x * ui::px(20.0f) - ui::px(4.0f), tip.y + dir.y * ui::px(20.0f) - ui::px(7.0f)), color, letter);
    }
    if (cs.tool == gizmo::Tool::Scale) {
        const float box = ui::px(6.0f);
        list->AddRectFilled(ImVec2(o.x - box, o.y - box), ImVec2(o.x + box, o.y + box), gizmoAxisColor(gizmo::Axis::Free, hot == gizmo::Axis::Free));
    } else {
        list->AddCircleFilled(o, ui::px(4.0f), IM_COL32(240, 240, 245, 230), 12);
    }
}

void drawGrid(const CreatorState& cs, const SceneRenderer& renderer, ImVec2 pos, ImVec2 size, ImDrawList* list) {
    if (!cs.showGrid || !renderer.lastEditorValid()) {
        return;
    }
    const gizmo::Viewport view{pos.x, pos.y, size.x, size.y};
    const Mat4& viewProj = renderer.lastEditorViewProj();
    const float radius = std::max(renderer.lastEditorRadius(), 0.05f);
    const float step = std::pow(10.0f, std::floor(std::log10(radius * 0.5f)));
    const float extent = std::ceil(radius * 2.5f / step) * step;
    const Vec3 c = renderer.lastEditorCenter();
    const float cx = std::round(c.x / step) * step;
    const float cz = std::round(c.z / step) * step;
    const auto line = [&](Vec3 from, Vec3 to, ImU32 color, float width) {
        constexpr int pieces = 16;
        for (int i = 0; i < pieces; ++i) {
            const float t0 = static_cast<float>(i) / pieces;
            const float t1 = static_cast<float>(i + 1) / pieces;
            const gizmo::Screen a = gizmo::project(viewProj, view, from + (to - from) * t0);
            const gizmo::Screen b = gizmo::project(viewProj, view, from + (to - from) * t1);
            if (a.visible && b.visible) {
                list->AddLine(ImVec2(a.x, a.y), ImVec2(b.x, b.y), color, width);
            }
        }
    };
    list->PushClipRect(pos, ImVec2(pos.x + size.x, pos.y + size.y), true);
    const int count = static_cast<int>(std::round(extent / step));
    for (int i = -count; i <= count; ++i) {
        const float x = cx + static_cast<float>(i) * step;
        const float z = cz + static_cast<float>(i) * step;
        line({x, 0.0f, cz - extent}, {x, 0.0f, cz + extent}, IM_COL32(255, 255, 255, 26), 1.0f);
        line({cx - extent, 0.0f, z}, {cx + extent, 0.0f, z}, IM_COL32(255, 255, 255, 26), 1.0f);
    }
    line({cx - extent, 0.0f, 0.0f}, {cx + extent, 0.0f, 0.0f}, gizmoAxisColor(gizmo::Axis::X, false, 0.55f), ui::px(1.5f));
    line({0.0f, 0.0f, cz - extent}, {0.0f, 0.0f, cz + extent}, gizmoAxisColor(gizmo::Axis::Z, false, 0.55f), ui::px(1.5f));
    list->PopClipRect();
}

void drawSpotCone(const DocLight& light, const Mat4& viewProj, const gizmo::Viewport& view, ImU32 color, bool whole, ImDrawList* list) {
    const auto line = [&](Vec3 from, Vec3 to) {
        const gizmo::Screen a = gizmo::project(viewProj, view, from);
        const gizmo::Screen b = gizmo::project(viewProj, view, to);
        if (a.visible && b.visible) {
            list->AddLine(ImVec2(a.x, a.y), ImVec2(b.x, b.y), color, ui::px(1.2f));
        }
    };
    line(light.position, light.target);
    if (!whole) {
        return;
    }
    const Vec3 aim = normalize(light.target - light.position);
    const Vec3 side = normalize(cross(aim, std::fabs(aim.y) > 0.95f ? Vec3{1.0f, 0.0f, 0.0f} : Vec3{0.0f, 1.0f, 0.0f}));
    const Vec3 up = cross(side, aim);
    const float reach = length(light.target - light.position) * std::tan(std::min(light.angle, 140.0f) * 0.5f * kSceneRadians);
    constexpr int pieces = 32;
    const auto rim = [&](int step) {
        const float t = static_cast<float>(step) / pieces * 6.2831853f;
        return light.target + side * (std::cos(t) * reach) + up * (std::sin(t) * reach);
    };
    for (int i = 0; i < pieces; ++i) {
        line(rim(i), rim(i + 1));
        if (i % 8 == 0) {
            line(light.position, rim(i));
        }
    }
}

void drawMarkers(const CreatorState& cs, const SceneRenderer& renderer, ImVec2 pos, ImVec2 size, ImDrawList* list) {
    if (!renderer.lastEditorValid()) {
        return;
    }
    const gizmo::Viewport view{pos.x, pos.y, size.x, size.y};
    const Mat4& viewProj = renderer.lastEditorViewProj();
    list->PushClipRect(pos, ImVec2(pos.x + size.x, pos.y + size.y), true);
    for (int i = 0; i < static_cast<int>(cs.doc.objects.size()); ++i) {
        const gizmo::Screen s = gizmo::project(viewProj, view, gizmo::objectWorldPosition(cs.doc, i));
        if (!s.visible) {
            continue;
        }
        const bool selected = cs.selectKind == CreatorSelect::Object && cs.selectIndex == i;
        list->AddCircleFilled(ImVec2(s.x, s.y), ui::px(selected ? 4.5f : 3.0f), selected ? IM_COL32(255, 160, 40, 255) : IM_COL32(220, 220, 225, 150), 12);
    }
    for (int i = 0; i < static_cast<int>(cs.doc.lights.size()); ++i) {
        const gizmo::Screen s = gizmo::project(viewProj, view, cs.doc.lights[static_cast<size_t>(i)].position);
        if (!s.visible) {
            continue;
        }
        const bool selected = cs.selectKind == CreatorSelect::Light && cs.selectIndex == i;
        const ImVec2 c(s.x, s.y);
        const ImU32 color = selected ? IM_COL32(255, 160, 40, 255) : IM_COL32(255, 230, 120, 200);
        list->AddCircle(c, ui::px(6.0f), color, 16, ui::px(1.5f));
        for (int r = 0; r < 8; ++r) {
            const float t = static_cast<float>(r) / 8.0f * 6.2831853f;
            list->AddLine(ImVec2(c.x + std::cos(t) * ui::px(8.0f), c.y + std::sin(t) * ui::px(8.0f)), ImVec2(c.x + std::cos(t) * ui::px(11.0f), c.y + std::sin(t) * ui::px(11.0f)), color, ui::px(1.2f));
        }
        if (cs.doc.lights[static_cast<size_t>(i)].kind == LightKind::Spot) {
            drawSpotCone(cs.doc.lights[static_cast<size_t>(i)], viewProj, view, selected ? color : IM_COL32(255, 230, 120, 90), selected, list);
        }
    }
    list->PopClipRect();
}

int drawAxisWidget(const SceneRenderer& renderer, ImVec2 pos, ImVec2 size, ImDrawList* list) {
    if (!renderer.lastEditorValid()) {
        return -1;
    }
    const gizmo::Viewport view{pos.x, pos.y, size.x, size.y};
    const Mat4& viewProj = renderer.lastEditorViewProj();
    const Vec3 c = renderer.lastEditorCenter();
    const float r = std::max(renderer.lastEditorRadius(), 0.05f) * 0.05f;
    const gizmo::Screen center = gizmo::project(viewProj, view, c);
    if (!center.visible) {
        return -1;
    }
    const ImVec2 anchor(pos.x + size.x - ui::px(44.0f), pos.y + ui::px(8.0f) + ui::px(24.0f) + ui::px(16.0f) + ui::px(34.0f));
    list->AddCircleFilled(anchor, ui::px(32.0f), IM_COL32(0, 0, 0, 90), 24);
    struct Entry {
        gizmo::Axis axis;
        ImVec2 dir;
        float depth;
    };
    std::array<Entry, 3> entries{};
    float longest = 0.0001f;
    for (int a = 0; a < 3; ++a) {
        const gizmo::Axis axis = static_cast<gizmo::Axis>(a);
        const gizmo::Screen tip = gizmo::project(viewProj, view, c + gizmo::axisVector(axis) * r);
        const ImVec2 dir(tip.x - center.x, tip.y - center.y);
        longest = std::max(longest, std::hypot(dir.x, dir.y));
        entries[static_cast<size_t>(a)] = Entry{axis, dir, tip.depth};
    }
    const float limit = ui::px(22.0f);
    for (Entry& e : entries) {
        e.dir = ImVec2(e.dir.x / longest * limit, e.dir.y / longest * limit);
    }
    std::sort(entries.begin(), entries.end(), [](const Entry& x, const Entry& y) { return x.depth > y.depth; });
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    int hovered = -1;
    for (const Entry& e : entries) {
        const ImVec2 end(anchor.x + e.dir.x, anchor.y + e.dir.y);
        const ImVec2 back(anchor.x - e.dir.x * 0.75f, anchor.y - e.dir.y * 0.75f);
        const ImU32 color = gizmoAxisColor(e.axis, false);
        list->AddCircle(back, ui::px(5.0f), color, 16, ui::px(1.5f));
        list->AddLine(anchor, end, color, ui::px(2.0f));
        const bool hot = std::hypot(mouse.x - end.x, mouse.y - end.y) < ui::px(8.0f);
        if (hot) {
            hovered = static_cast<int>(e.axis);
        }
        list->AddCircleFilled(end, ui::px(hot ? 8.5f : 7.0f), color, 16);
        const char* letter = e.axis == gizmo::Axis::X ? "X" : (e.axis == gizmo::Axis::Y ? "Y" : "Z");
        const ImVec2 textSize = ImGui::CalcTextSize(letter);
        list->AddText(ImVec2(end.x - textSize.x * 0.5f, end.y - textSize.y * 0.5f), IM_COL32(20, 20, 24, 255), letter);
    }
    return hovered;
}

bool applyGizmoDrag(CreatorState& cs, const GizmoFrame& f, ImVec2 mouse) {
    if (!f.valid || !cs.dragging) {
        return false;
    }
    const float totalX = mouse.x - cs.dragStartMouseX;
    const float totalY = mouse.y - cs.dragStartMouseY;
    const bool snap = cs.snap != ImGui::GetIO().KeyCtrl;
    const gizmo::Axis axis = cs.dragAxis;
    if (cs.tool == gizmo::Tool::Move && axis != gizmo::Axis::None && axis != gizmo::Axis::Free) {
        const size_t k = static_cast<size_t>(axis);
        float amount = gizmo::moveAmount(totalX, totalY, f.origin, f.tips[k], f.length);
        if (snap) {
            amount = gizmo::snapped(amount, cs.snapStep);
        }
        if (f.object) {
            cs.doc.objects[static_cast<size_t>(f.index)].position = gizmo::moveAlongWorldAxis(cs.doc, f.index, cs.dragStartPosition, axis, amount);
        } else {
            cs.doc.lights[static_cast<size_t>(f.index)].position = cs.dragStartPosition + gizmo::axisVector(axis) * amount;
        }
        return true;
    }
    if (cs.tool == gizmo::Tool::Rotate && f.object && axis != gizmo::Axis::None && axis != gizmo::Axis::Free) {
        const float angle = gizmo::screenAngle(f.origin.x, f.origin.y, mouse.x, mouse.y);
        cs.dragAccumAngle += gizmo::wrappedAngleDelta(cs.dragPrevAngle, angle);
        cs.dragPrevAngle = angle;
        float radians = f.towardViewer[static_cast<size_t>(axis)] ? -cs.dragAccumAngle : cs.dragAccumAngle;
        if (snap) {
            radians = gizmo::snapped(radians, cs.angleStep * 0.017453292f);
        }
        cs.doc.objects[static_cast<size_t>(f.index)].rotation = gizmo::rotateAroundWorldAxis(cs.doc, f.index, cs.dragStartRotation, axis, radians);
        return true;
    }
    if (cs.tool == gizmo::Tool::Scale && f.object && axis != gizmo::Axis::None) {
        float factor = 1.0f;
        if (axis == gizmo::Axis::Free) {
            factor = std::exp(totalX / ui::px(160.0f));
        } else {
            const size_t k = static_cast<size_t>(axis);
            factor = 1.0f + gizmo::moveAmount(totalX, totalY, f.origin, f.tips[k], 1.0f);
        }
        Vec3 scale = gizmo::scaleAlongAxis(cs.dragStartScale, axis, factor);
        if (snap) {
            scale = {gizmo::snapped(scale.x, cs.snapStep), gizmo::snapped(scale.y, cs.snapStep), gizmo::snapped(scale.z, cs.snapStep)};
            const auto keep = [](float v) { return std::fabs(v) < 0.1f ? (v < 0.0f ? -0.1f : 0.1f) : v; };
            scale = {keep(scale.x), keep(scale.y), keep(scale.z)};
        }
        cs.doc.objects[static_cast<size_t>(f.index)].scale = scale;
        return true;
    }
    return false;
}

int pickLight(const SceneDoc& doc, const Mat4& viewProj, const gizmo::Viewport& view, float px, float py, float reach) {
    int best = -1;
    float bestDistance = reach;
    for (int i = 0; i < static_cast<int>(doc.lights.size()); ++i) {
        const gizmo::Screen s = gizmo::project(viewProj, view, doc.lights[static_cast<size_t>(i)].position);
        if (!s.visible) {
            continue;
        }
        const float d = std::hypot(s.x - px, s.y - py);
        if (d < bestDistance) {
            bestDistance = d;
            best = i;
        }
    }
    return best;
}

}

void openGeometryCanvas(bool open) {
    geoCanvasUi().open = open;
}

CanvasState& geometryCanvas() {
    return geoCanvasUi().canvas;
}

CreatorState::CreatorState() : source(AssetFolders{pathFromUtf8(modelDirectory()), pathFromUtf8(texturesDirectory()), pathFromUtf8(shaderDirectory())}) {
    doc = makeFreshDoc();
}

void App::openCreator() {
    if (!creator_) {
        creator_ = std::make_unique<CreatorState>();
    }
    creatorOpen_ = true;
    creatorFocus_ = true;
    creator_->models = listModelAssets();
    creator_->textures = listTextureAssets();
    creator_->packs = listPackAssets();
}

void App::openCreatorWith(const std::string& name) {
    openCreator();
    CreatorState& cs = *creator_;
    if (name.empty()) {
        loadInto(cs, makeFreshDoc(), nullptr, std::filesystem::path());
        return;
    }
    for (const BuiltinDocInfo& info : builtinDocs()) {
        if (name == info.name) {
            loadInto(cs, info.make(), nullptr, std::filesystem::path());
            return;
        }
    }
    for (const AssetFile& pack : cs.packs) {
        if (packClipName(pathToUtf8(pathFromUtf8(pack.path).stem())) == name) {
            ScenePack loaded;
            std::string error;
            if (readScenePackFile(pathFromUtf8(pack.path), loaded, error)) {
                const SceneDoc doc = loaded.doc;
                loadInto(cs, doc, std::make_shared<ScenePack>(std::move(loaded)), pathFromUtf8(pack.path));
            } else {
                setStatus(cs, std::string(tr("The scene could not be opened: ")) + trMessage(error));
            }
            return;
        }
    }
}

bool App::creatorSave(bool copy, bool useAsClip) {
    CreatorState& cs = *creator_;
    sanitizeDoc(cs.doc);
    std::filesystem::path path = cs.file;
    if (copy || path.empty()) {
        const std::filesystem::path folder = pathFromUtf8(clipsDirectory());
        const std::string stem = safeStem(cs.doc.name);
        path = folder / pathFromUtf8(stem + ".nyxclip");
        std::error_code ec;
        for (int n = 2; std::filesystem::exists(path, ec) && n < 1000; ++n) {
            path = folder / pathFromUtf8(stem + " " + std::to_string(n) + ".nyxclip");
        }
    }
    ScenePack pack;
    std::vector<std::string> warnings;
    cs.source.collect(cs.doc, pack, warnings);
    std::string error;
    if (!writeScenePackFile(path, pack, error)) {
        setStatus(cs, std::string(tr("Saving failed: ")) + trMessage(error));
        warn(tr("The scene could not be saved"));
        return false;
    }
    cs.file = path;
    cs.dirty = false;
    cs.pack = std::make_shared<ScenePack>(pack);
    cs.source = AssetSource(assetFolders(), cs.pack);
    rescanLibrary();
    engine_.syncLibrary();
    cs.packs = listPackAssets();
    const int clip = clipIndexByName(packClipName(pathToUtf8(path.stem())));
    if (clip >= 0) {
        engine_.reloadScene(clip);
        if (useAsClip) {
            assignClipToSelectedCell(clip);
        }
    }
    std::string message = std::string(tr("Saved: ")) + pathToUtf8(path.filename());
    if (!warnings.empty()) {
        message += "  (" + std::to_string(warnings.size()) + " " + tr("warnings") + ")";
    }
    setStatus(cs, message);
    toast(message);
    return true;
}

std::vector<int> App::materialPresetTargets() const {
    std::vector<int> targets;
    if (!creator_ || !creatorOpen_ || creator_->selectKind != CreatorSelect::Object) {
        return targets;
    }
    const CreatorState& cs = *creator_;
    targets = selectedObjects(cs);
    if (targets.empty() && cs.selectIndex >= 0 && cs.selectIndex < static_cast<int>(cs.doc.objects.size())) {
        targets.push_back(cs.selectIndex);
    }
    return targets;
}

int App::applyMaterialPresetToSelection(const DocMaterial* saved, const GlassSettings* glass) {
    const std::vector<int> targets = materialPresetTargets();
    if (targets.empty() || (saved == nullptr && glass == nullptr)) {
        return 0;
    }
    CreatorState& cs = *creator_;
    pushUndo(cs, cs.doc);
    int count = 0;
    for (int index : targets) {
        if (index < 0 || index >= static_cast<int>(cs.doc.objects.size())) {
            continue;
        }
        DocMaterial& m = cs.doc.objects[static_cast<size_t>(index)].material;
        if (saved != nullptr) {
            applyMaterialPreset(m, *saved);
        } else {
            m.shading = MaterialShading::Glass;
            m.glass = *glass;
        }
        ++count;
    }
    markChanged(cs);
    return count;
}

void App::drawMaterialPresetSection() {
    if (!ui::section(tr("3D material presets"))) {
        return;
    }
    if (!creator_) {
        creator_ = std::make_unique<CreatorState>();
    }
    CreatorState& cs = *creator_;
    loadMaterialPresets(cs);
    const bool ready = !materialPresetTargets().empty();
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", ready ? tr("A click puts the preset on the selected objects in the Clip Creator. Undo takes it back.") : tr("Open the Clip Creator and select an object to put a material preset on it."));
    ImGui::PopTextWrapPos();
    ui::sectionHeader(tr("Glass"));
    ImGui::BeginDisabled(!ready);
    for (const GlassPreset& preset : glassPresets()) {
        ImGui::PushID(preset.key);
        if (ImGui::Selectable(tr(preset.name)) && applyMaterialPresetToSelection(nullptr, &preset.settings) > 0) {
            toast(std::string(tr("Material preset: ")) + tr(preset.name));
        }
        ImGui::PopID();
    }
    ImGui::EndDisabled();
    ui::sectionHeader(tr("Saved presets"));
    int remove = -1;
    for (size_t i = 0; i < cs.materialPresets.size(); ++i) {
        ImGui::PushID(static_cast<int>(i) + 100);
        ImGui::BeginDisabled(!ready);
        if (ImGui::Selectable(cs.materialPresets[i].name.c_str(), false, ImGuiSelectableFlags_AllowOverlap)) {
            const DocMaterialPreset preset = cs.materialPresets[i];
            if (applyMaterialPresetToSelection(&preset.material, nullptr) > 0) {
                toast(std::string(tr("Material preset: ")) + preset.name);
            }
        }
        ImGui::EndDisabled();
        ImGui::SameLine(ImGui::GetContentRegionAvail().x + ImGui::GetCursorPosX() - ui::px(22.0f));
        if (ImGui::SmallButton("x")) {
            remove = static_cast<int>(i);
        }
        ImGui::SetItemTooltip("%s", tr("Delete preset"));
        ImGui::PopID();
    }
    if (cs.materialPresets.empty()) {
        ImGui::TextDisabled("%s", tr("No saved presets yet"));
    }
    if (remove >= 0) {
        const std::string name = cs.materialPresets[static_cast<size_t>(remove)].name;
        cs.materialPresets.erase(cs.materialPresets.begin() + remove);
        saveMaterialPresets(cs);
        toast(std::string(tr("Deleted ")) + name);
    }
}

void App::drawCreator() {
    if (!creator_) {
        return;
    }
    CreatorState& cs = *creator_;
    if (!creatorOpen_) {
        if (cs.shown || cs.pending || cs.target.fbo) {
            cs.pending.reset();
            cs.shown.reset();
            cs.target.destroy();
            cs.rebuild = true;
        }
        return;
    }
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ui::setNextWindowSize(ImVec2(std::min(1320.0f, viewport->WorkSize.x * 0.96f), std::min(780.0f, viewport->WorkSize.y * 0.92f)), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f, viewport->WorkPos.y + viewport->WorkSize.y * 0.5f), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
    if (creatorFocus_) {
        ImGui::SetNextWindowFocus();
        creatorFocus_ = false;
    }
    cs.pictureProblem = [this](const PictureSource& source) { return engine_.scenePictureProblem(source, -1); };
    const std::string title = std::string(tr("Clip Creator")) + (cs.dirty ? " *" : "") + "###creator";
    if (!ui::beginTool(title.c_str(), &creatorOpen_, ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_MenuBar)) {
        ImGui::End();
        return;
    }

    if (!cs.target.fbo) {
        cs.target.create(kPreviewWidth, kPreviewHeight);
    }
    if (cs.playing) {
        cs.time += static_cast<double>(ImGui::GetIO().DeltaTime);
    }
    pollPreview(cs);
    if (cs.rebuild && !cs.pending) {
        startRebuild(cs);
    }
    clampSelection(cs);

    const auto discardAndRun = [&]() {
        const CreatorAction action = cs.action;
        const int index = cs.actionIndex;
        cs.action = CreatorAction::None;
        if (action == CreatorAction::New) {
            openCreatorWith(std::string());
        } else if (action == CreatorAction::Template && index >= 0 && index < static_cast<int>(builtinDocs().size())) {
            openCreatorWith(builtinDocs()[static_cast<size_t>(index)].name);
        } else if (action == CreatorAction::Pack && index >= 0 && index < static_cast<int>(cs.packs.size())) {
            openCreatorWith(packClipName(pathToUtf8(pathFromUtf8(cs.packs[static_cast<size_t>(index)].path).stem())));
        }
    };
    const auto request = [&](CreatorAction action, int index) {
        cs.action = action;
        cs.actionIndex = index;
        if (cs.dirty) {
            cs.confirmOpen = true;
        } else {
            discardAndRun();
        }
    };

    const SceneDoc before = cs.doc;
    bool changed = false;
    const auto snapshot = [&]() { pushUndo(cs, cs.doc); };
    const auto doUndo = [&]() {
        if (!cs.undo.empty()) {
            cs.redo.push_back(cs.doc);
            cs.doc = cs.undo.back();
            cs.undo.pop_back();
            markChanged(cs);
        }
    };
    const auto doRedo = [&]() {
        if (!cs.redo.empty()) {
            cs.undo.push_back(cs.doc);
            cs.doc = cs.redo.back();
            cs.redo.pop_back();
            markChanged(cs);
        }
    };
    const auto resetView = [&]() {
        cs.yaw = 0.6f;
        cs.pitch = 0.32f;
        cs.distance = 1.0f;
    };
    const auto useViewAsCamera = [&]() {
        snapshot();
        DocCamera& target = docCameraAt(cs.doc, cs.cameraSelect);
        target.yawDegrees = cs.yaw * 57.2957795f;
        target.pitchDegrees = cs.pitch * 57.2957795f;
        target.distance = cs.distance;
        markChanged(cs);
    };
    const auto duplicateSelection = [&]() {
        const std::vector<int> objects = selectedObjects(cs);
        if (!objects.empty()) {
            if (cs.doc.objects.size() >= kDocMaxObjects) {
                setStatus(cs, tr("The scene is full, 256 objects at most"));
                return;
            }
            snapshot();
            const std::vector<int> copies = docDuplicateObjects(cs.doc, objects);
            selectObjects(cs, copies, copies.empty() ? -1 : copies.front());
            setStatus(cs, std::string(tr("Duplicated")) + ": " + std::to_string(copies.size()));
            markChanged(cs);
        } else if (cs.selectKind == CreatorSelect::Light && cs.selectIndex >= 0 && cs.selectIndex < static_cast<int>(cs.doc.lights.size()) && cs.doc.lights.size() < kDocMaxLights) {
            snapshot();
            DocLight copy = cs.doc.lights[static_cast<size_t>(cs.selectIndex)];
            copy.name += " 2";
            cs.doc.lights.insert(cs.doc.lights.begin() + cs.selectIndex + 1, copy);
            ++cs.selectIndex;
            markChanged(cs);
        }
    };
    const auto deleteSelection = [&]() {
        const std::vector<int> objects = selectedObjects(cs);
        if (!objects.empty()) {
            snapshot();
            docRemoveObjects(cs.doc, objects);
            selectObjects(cs, {}, -1);
            markChanged(cs);
        } else if (cs.selectKind == CreatorSelect::Light && cs.selectIndex >= 0 && cs.selectIndex < static_cast<int>(cs.doc.lights.size())) {
            snapshot();
            cs.doc.lights.erase(cs.doc.lights.begin() + cs.selectIndex);
            markChanged(cs);
        }
    };
    const auto deleteHierarchy = [&]() {
        const std::vector<int> objects = docWithDescendants(cs.doc, selectedObjects(cs));
        if (!objects.empty()) {
            snapshot();
            docRemoveObjects(cs.doc, objects);
            selectObjects(cs, {}, -1);
            markChanged(cs);
        }
    };
    const auto copySelection = [&]() {
        CreatorClipboard& clipboard = creatorClipboard();
        const std::vector<int> objects = docWithDescendants(cs.doc, selectedObjects(cs));
        if (!objects.empty()) {
            clipboard = CreatorClipboard{};
            for (const int i : objects) {
                clipboard.objects.push_back(cs.doc.objects[static_cast<size_t>(i)]);
            }
            clipboard.graphs = docGraphsFor(cs.doc, clipboard.objects);
            setStatus(cs, std::string(tr("Copied")) + ": " + std::to_string(objects.size()));
        } else if (cs.selectKind == CreatorSelect::Light && cs.selectIndex >= 0 && cs.selectIndex < static_cast<int>(cs.doc.lights.size())) {
            clipboard = CreatorClipboard{};
            clipboard.lights.push_back(cs.doc.lights[static_cast<size_t>(cs.selectIndex)]);
            setStatus(cs, std::string(tr("Copied")) + ": 1");
        }
    };
    const auto pasteClipboard = [&]() {
        const CreatorClipboard& clipboard = creatorClipboard();
        if (!clipboard.objects.empty()) {
            snapshot();
            const std::vector<int> added = docPasteObjects(cs.doc, clipboard.objects, clipboard.graphs);
            if (added.empty()) {
                cs.undo.pop_back();
                setStatus(cs, tr("The scene is full, 256 objects at most"));
                return;
            }
            selectObjects(cs, added, added.front());
            setStatus(cs, std::string(tr("Pasted")) + ": " + std::to_string(added.size()));
            markChanged(cs);
        } else if (!clipboard.lights.empty()) {
            if (cs.doc.lights.size() >= kDocMaxLights) {
                setStatus(cs, tr("At most 8 lights"));
                return;
            }
            snapshot();
            cs.doc.lights.push_back(clipboard.lights.front());
            cs.selectedIds.clear();
            cs.selectKind = CreatorSelect::Light;
            cs.selectIndex = static_cast<int>(cs.doc.lights.size()) - 1;
            markChanged(cs);
        }
    };
    const auto addPrimitive = [&](PrimitiveKind kind, const char* label) {
        if (cs.doc.objects.size() >= kDocMaxObjects) {
            setStatus(cs, tr("The scene is full, 256 objects at most"));
            return;
        }
        snapshot();
        DocObject object = makeDefaultObject(kind);
        object.id = docNewObjectId(cs.doc);
        object.name = label;
        cs.doc.objects.push_back(object);
        const int last = static_cast<int>(cs.doc.objects.size()) - 1;
        selectObjects(cs, {last}, last);
        markChanged(cs);
    };
    const auto addLight = [&](LightKind kind) {
        if (cs.doc.lights.size() >= kDocMaxLights) {
            setStatus(cs, tr("At most 8 lights"));
            return;
        }
        snapshot();
        DocLight light = makeDefaultLight(kind);
        light.name = kind == LightKind::Spot ? tr("Spotlight") : (kind == LightKind::Point ? tr("Point light") : tr("Directional light"));
        cs.doc.lights.push_back(light);
        cs.selectedIds.clear();
        cs.selectKind = CreatorSelect::Light;
        cs.selectIndex = static_cast<int>(cs.doc.lights.size()) - 1;
        markChanged(cs);
    };
    const auto frameSelected = [&]() {
        const SceneRenderer& renderer = engine_.sceneRenderer();
        const std::vector<int> objects = selectedObjects(cs);
        if (objects.empty() || !renderer.lastEditorValid()) {
            cs.focus = Vec3{};
            cs.distance = 1.0f;
            return;
        }
        const Vec3 center = renderer.lastEditorCenter();
        const float radius = std::max(renderer.lastEditorRadius(), 0.001f);
        Vec3 sum{};
        float size = 0.0f;
        for (const int i : objects) {
            sum = sum + gizmo::objectWorldPosition(cs.doc, i);
            const Vec3& sc = cs.doc.objects[static_cast<size_t>(i)].scale;
            size = std::max({size, std::fabs(sc.x), std::fabs(sc.y), std::fabs(sc.z)});
        }
        const Vec3 middle = sum * (1.0f / static_cast<float>(objects.size()));
        cs.focus = (middle - center) * (1.0f / radius);
        cs.distance = std::clamp(size * 0.9f / radius + 0.15f, 0.1f, 3.0f);
    };
    const auto setView = [&](float yaw, float pitch) {
        cs.freeCamera = true;
        cs.yaw = yaw;
        cs.pitch = pitch;
    };
    const auto isolateToggle = [&]() {
        if (!cs.isolated.empty()) {
            snapshot();
            for (DocObject& o : cs.doc.objects) {
                if (std::find(cs.isolated.begin(), cs.isolated.end(), o.id) != cs.isolated.end()) {
                    o.visible = true;
                }
            }
            cs.isolated.clear();
            markChanged(cs);
            return;
        }
        const std::vector<int> keep = docWithDescendants(cs.doc, selectedObjects(cs));
        if (keep.empty()) {
            setStatus(cs, tr("Select the objects to keep in view first"));
            return;
        }
        snapshot();
        for (size_t i = 0; i < cs.doc.objects.size(); ++i) {
            DocObject& o = cs.doc.objects[i];
            if (std::find(keep.begin(), keep.end(), static_cast<int>(i)) == keep.end() && o.visible) {
                o.visible = false;
                cs.isolated.push_back(o.id);
            }
        }
        markChanged(cs);
    };
    const auto dropToFloor = [&]() {
        const std::vector<int> objects = selectedObjects(cs);
        if (objects.empty()) {
            return;
        }
        snapshot();
        for (const int i : objects) {
            DocObject& o = cs.doc.objects[static_cast<size_t>(i)];
            const bool flat = o.kind == PrimitiveKind::Plane || o.kind == PrimitiveKind::Disc;
            o.position.y = flat ? 0.0f : 0.5f * std::fabs(o.scale.y);
        }
        markChanged(cs);
    };
    const auto toCenter = [&]() {
        const std::vector<int> objects = selectedObjects(cs);
        if (objects.empty()) {
            return;
        }
        snapshot();
        for (const int i : objects) {
            DocObject& o = cs.doc.objects[static_cast<size_t>(i)];
            o.position.x = 0.0f;
            o.position.z = 0.0f;
        }
        markChanged(cs);
    };
    const auto mirrorCopy = [&]() {
        const std::vector<int> objects = selectedObjects(cs);
        if (objects.empty()) {
            return;
        }
        if (cs.doc.objects.size() + objects.size() > kDocMaxObjects) {
            setStatus(cs, tr("The scene is full, 256 objects at most"));
            return;
        }
        snapshot();
        std::vector<int> added;
        for (const int i : objects) {
            DocObject copy = cs.doc.objects[static_cast<size_t>(i)];
            copy.id = docNewObjectId(cs.doc);
            copy.name = copy.name + " " + tr("mirrored");
            copy.parent.clear();
            copy.position.x = -copy.position.x;
            copy.rotation.y = -copy.rotation.y;
            copy.rotation.z = -copy.rotation.z;
            if (copy.kind == PrimitiveKind::Graph) {
                copy.kind = PrimitiveKind::Cube;
                copy.graph.clear();
            }
            cs.doc.objects.push_back(copy);
            added.push_back(static_cast<int>(cs.doc.objects.size()) - 1);
        }
        selectObjects(cs, added, added.back());
        setStatus(cs, tr("Mirrored copies on the other side of X"));
        markChanged(cs);
    };
    const auto makeArray = [&]() {
        const std::vector<int> objects = selectedObjects(cs);
        if (objects.empty()) {
            return;
        }
        const int copies = std::clamp(cs.arrayCount, 1, 64);
        if (cs.doc.objects.size() + objects.size() * static_cast<size_t>(copies) > kDocMaxObjects) {
            setStatus(cs, tr("The scene is full, 256 objects at most"));
            return;
        }
        snapshot();
        std::vector<int> added;
        for (const int i : objects) {
            for (int k = 1; k <= copies; ++k) {
                DocObject copy = cs.doc.objects[static_cast<size_t>(i)];
                if (copy.kind == PrimitiveKind::Graph) {
                    continue;
                }
                copy.id = docNewObjectId(cs.doc);
                copy.name = copy.name + " " + std::to_string(k + 1);
                copy.position = copy.position + cs.arrayOffset * static_cast<float>(k);
                cs.doc.objects.push_back(copy);
                added.push_back(static_cast<int>(cs.doc.objects.size()) - 1);
            }
        }
        if (!added.empty()) {
            selectObjects(cs, added, added.back());
        }
        markChanged(cs);
    };
    const auto selectAll = [&]() {
        std::vector<int> all = docObjectOrder(cs.doc);
        const int active = cs.selectKind == CreatorSelect::Object ? cs.selectIndex : -1;
        selectObjects(cs, all, active);
    };
    const auto selectNone = [&]() {
        selectObjects(cs, {}, -1);
    };
    const auto selectChildren = [&]() {
        const std::vector<int> tree = docWithDescendants(cs.doc, selectedObjects(cs));
        if (!tree.empty()) {
            selectObjects(cs, tree, cs.selectIndex);
        }
    };
    const auto invertSelection = [&]() {
        std::vector<int> others;
        for (const int i : docObjectOrder(cs.doc)) {
            if (!objectSelected(cs, i)) {
                others.push_back(i);
            }
        }
        selectObjects(cs, others, -1);
    };
    const auto setHidden = [&](bool hidden, bool all) {
        const std::vector<int> objects = all ? docObjectOrder(cs.doc) : selectedObjects(cs);
        bool any = false;
        for (const int i : objects) {
            any |= cs.doc.objects[static_cast<size_t>(i)].visible == hidden;
        }
        if (!any) {
            return;
        }
        snapshot();
        for (const int i : objects) {
            cs.doc.objects[static_cast<size_t>(i)].visible = !hidden;
        }
        markChanged(cs);
    };
    const auto parentToActive = [&]() {
        const std::vector<int> objects = selectedObjects(cs);
        if (objects.size() < 2 || cs.selectKind != CreatorSelect::Object) {
            setStatus(cs, tr("Select the children first and the new parent last (Ctrl + click)"));
            return;
        }
        snapshot();
        int moved = 0;
        for (const int i : objects) {
            if (i != cs.selectIndex && docSetParent(cs.doc, i, cs.selectIndex)) {
                ++moved;
            }
        }
        if (moved == 0) {
            cs.undo.pop_back();
            setStatus(cs, tr("That would put an object into itself or go deeper than 8 levels"));
            return;
        }
        cs.collapsed.erase(cs.doc.objects[static_cast<size_t>(cs.selectIndex)].id);
        markChanged(cs);
    };
    const auto clearParent = [&]() {
        const std::vector<int> objects = selectedObjects(cs);
        bool any = false;
        for (const int i : objects) {
            any |= !cs.doc.objects[static_cast<size_t>(i)].parent.empty();
        }
        if (!any) {
            return;
        }
        snapshot();
        for (const int i : objects) {
            docSetParent(cs.doc, i, -1);
        }
        markChanged(cs);
    };
    const auto startRename = [&]() {
        if (cs.selectKind == CreatorSelect::Object && cs.selectIndex >= 0 && cs.selectIndex < static_cast<int>(cs.doc.objects.size())) {
            cs.renameIndex = cs.selectIndex;
            cs.renameFocus = true;
            utf::copyTo(cs.renameBuffer, cs.doc.objects[static_cast<size_t>(cs.selectIndex)].name);
        }
    };
    const auto reparentDropped = [&](int dragged, int parent) {
        std::vector<int> moving = objectSelected(cs, dragged) ? selectedObjects(cs) : std::vector<int>{dragged};
        snapshot();
        int moved = 0;
        for (const int i : moving) {
            if (i != parent && docSetParent(cs.doc, i, parent)) {
                ++moved;
            }
        }
        if (moved == 0) {
            cs.undo.pop_back();
            setStatus(cs, tr("That would put an object into itself or go deeper than 8 levels"));
            return;
        }
        if (parent >= 0) {
            cs.collapsed.erase(cs.doc.objects[static_cast<size_t>(parent)].id);
        }
        markChanged(cs);
    };
    const auto selectNewObject = [&]() {
        const int last = static_cast<int>(cs.doc.objects.size()) - 1;
        selectObjects(cs, {last}, last);
        markChanged(cs);
    };
    const auto addMenuItems = [&]() {
        const bool roomForObject = cs.doc.objects.size() < kDocMaxObjects;
        if (ImGui::BeginMenu(tr("Mesh"))) {
            const std::pair<PrimitiveKind, const char*> meshes[] = {
                {PrimitiveKind::Plane, tr("Plane")}, {PrimitiveKind::Cube, tr("Cube")}, {PrimitiveKind::Sphere, tr("Sphere")}, {PrimitiveKind::Icosphere, tr("Icosphere")},
                {PrimitiveKind::Cylinder, tr("Cylinder")}, {PrimitiveKind::Cone, tr("Cone")}, {PrimitiveKind::Capsule, tr("Capsule")}, {PrimitiveKind::Pyramid, tr("Pyramid")},
                {PrimitiveKind::Prism, tr("Prism")}, {PrimitiveKind::Disc, tr("Disc")}, {PrimitiveKind::Ring, tr("Ring")}, {PrimitiveKind::Tube, tr("Tube")},
                {PrimitiveKind::Torus, tr("Torus")}, {PrimitiveKind::TorusKnot, tr("Torus Knot")},
            };
            for (const auto& mesh : meshes) {
                if (ImGui::MenuItem(mesh.second, nullptr, false, roomForObject)) {
                    addPrimitive(mesh.first, mesh.second);
                }
            }
            ImGui::EndMenu();
        }
        if (ImGui::MenuItem(trId("Text", "addText3d"), nullptr, false, roomForObject)) {
            addPrimitive(PrimitiveKind::Text, tr("Text"));
        }
        if (ImGui::MenuItem(tr("Geometry graph"), nullptr, false, roomForObject)) {
            snapshot();
            if (cs.doc.graphs.empty()) {
                docAddGraph(cs.doc, makeDefaultGeometryGraph());
            }
            DocObject object = makeDefaultObject(PrimitiveKind::Graph);
            object.id = docNewObjectId(cs.doc);
            object.name = tr("Geometry graph");
            object.graph = cs.doc.graphs.empty() ? std::string() : cs.doc.graphs[0].name;
            cs.doc.objects.push_back(object);
            selectNewObject();
        }
        if (ImGui::BeginMenu(tr("Model from the library"))) {
            if (ImGui::IsWindowAppearing()) {
                cs.models = listModelAssets();
            }
            bool any = false;
            for (const AssetFile& asset : cs.models) {
                if (!isModelAssetName(asset.name)) {
                    continue;
                }
                any = true;
                if (ImGui::MenuItem(asset.name.c_str(), nullptr, false, roomForObject)) {
                    snapshot();
                    DocObject object = makeDefaultObject(PrimitiveKind::Model);
                    object.id = docNewObjectId(cs.doc);
                    object.model = asset.name;
                    object.name = pathToUtf8(pathFromUtf8(asset.name).stem());
                    cs.doc.objects.push_back(object);
                    selectNewObject();
                }
            }
            if (!any) {
                ImGui::TextDisabled("%s", tr("No .glb models in the models folder"));
            }
            ImGui::Separator();
            if (ImGui::MenuItem(tr("Open models folder"))) {
                platform::openFolder(modelDirectory());
            }
            if (ImGui::MenuItem(tr("Refresh"))) {
                cs.models = listModelAssets();
                cs.source.clearCache();
            }
            ImGui::EndMenu();
        }
        if (ImGui::MenuItem(tr("Glass prism model (example .glb)"), nullptr, false, roomForObject)) {
            const std::filesystem::path file = pathFromUtf8(modelDirectory()) / pathFromUtf8(kGlassPrismModelName);
            std::error_code ec;
            bool ready = std::filesystem::exists(file, ec);
            if (!ready) {
                std::filesystem::create_directories(file.parent_path(), ec);
                const std::vector<uint8_t> bytes = glassPrismGlb();
                std::ofstream stream(file, std::ios::binary | std::ios::trunc);
                stream.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
                ready = static_cast<bool>(stream);
            }
            if (ready) {
                snapshot();
                DocObject object = makeDefaultObject(PrimitiveKind::Model);
                object.id = docNewObjectId(cs.doc);
                object.model = kGlassPrismModelName;
                object.name = tr("Glass prism");
                object.material.shading = MaterialShading::Glass;
                object.material.glass = glassPresets()[static_cast<size_t>(glassPresetIndex("crystal"))].settings;
                cs.doc.objects.push_back(object);
                cs.doc.background.transparent = true;
                cs.models = listModelAssets();
                cs.source.clearCache();
                selectNewObject();
            } else {
                setStatus(cs, tr("The example model could not be written to the models folder"));
            }
        }
        ImGui::SetItemTooltip("%s", tr("Writes glass_prism.glb into the models folder, adds it and gives it the Crystal Prism glass"));
        ImGui::Separator();
        if (ImGui::BeginMenu(tr("Light"))) {
            const bool full = cs.doc.lights.size() >= kDocMaxLights;
            if (ImGui::MenuItem(tr("Directional light"), nullptr, false, !full)) {
                addLight(LightKind::Directional);
            }
            if (ImGui::MenuItem(tr("Point light"), nullptr, false, !full)) {
                addLight(LightKind::Point);
            }
            if (ImGui::MenuItem(tr("Spotlight"), nullptr, false, !full)) {
                addLight(LightKind::Spot);
            }
            if (cs.shown && cs.shown->state() == SceneState::Ready && !cs.shown->scene().fileLights.empty()) {
                const std::vector<SceneLight>& lights = cs.shown->scene().fileLights;
                ImGui::Separator();
                ImGui::TextDisabled("%s", tr("Lights in the models"));
                for (size_t i = 0; i < lights.size(); ++i) {
                    ImGui::PushID(static_cast<int>(i));
                    const std::string name = lights[i].name.empty() ? std::string(tr("Light")) + " " + std::to_string(i + 1) : lights[i].name;
                    if (ImGui::MenuItem(name.c_str(), nullptr, false, !full)) {
                        snapshot();
                        cs.doc.lights.push_back(docLightFromScene(lights[i], cs.shown->fitCenter(), fileLightScale(lights, cs.shown->fitCenter())));
                        cs.selectedIds.clear();
                        cs.selectKind = CreatorSelect::Light;
                        cs.selectIndex = static_cast<int>(cs.doc.lights.size()) - 1;
                        markChanged(cs);
                    }
                    ImGui::PopID();
                }
            }
            if (full) {
                ImGui::TextDisabled("%s", tr("At most 8 lights"));
            }
            ImGui::EndMenu();
        }
    };

    CreatorLayout& layout = creatorLayout();
    const bool haveSelection = cs.selectKind != CreatorSelect::Scene;
    if (ImGui::BeginMenuBar()) {
        const std::string saveKey = shortcuts::format(shortcuts_.get(shortcuts::Action::CreatorSave));
        const std::string undoKey = shortcuts::format(shortcuts_.get(shortcuts::Action::CreatorUndo));
        const std::string redoKey = shortcuts::format(shortcuts_.get(shortcuts::Action::CreatorRedo));
        const std::string duplicateKey = shortcuts::format(shortcuts_.get(shortcuts::Action::CreatorDuplicate));
        const std::string deleteKey = shortcuts::format(shortcuts_.get(shortcuts::Action::CreatorDelete));
        const std::string addKey = shortcuts::format(shortcuts_.get(shortcuts::Action::CreatorAddMenu));
        if (ImGui::BeginMenu(tr("File"))) {
            if (ImGui::MenuItem(tr("New"))) {
                request(CreatorAction::New, -1);
            }
            if (ImGui::BeginMenu(tr("Open"))) {
                if (ImGui::IsWindowAppearing()) {
                    cs.packs = listPackAssets();
                    cs.models = listModelAssets();
                    cs.textures = listTextureAssets();
                }
                ui::sectionHeader(tr("Templates"));
                for (int i = 0; i < static_cast<int>(builtinDocs().size()); ++i) {
                    if (ImGui::MenuItem(builtinDocs()[static_cast<size_t>(i)].name)) {
                        request(CreatorAction::Template, i);
                    }
                }
                ui::sectionHeader(tr("Your scenes"));
                if (cs.packs.empty()) {
                    ImGui::TextDisabled("%s", tr("No saved scenes yet"));
                }
                for (int i = 0; i < static_cast<int>(cs.packs.size()); ++i) {
                    if (ImGui::MenuItem(pathToUtf8(pathFromUtf8(cs.packs[static_cast<size_t>(i)].path).stem()).c_str())) {
                        request(CreatorAction::Pack, i);
                    }
                }
                ImGui::EndMenu();
            }
            ImGui::Separator();
            if (ImGui::MenuItem(tr("Save"), saveKey.empty() ? nullptr : saveKey.c_str())) {
                creatorSave(false, false);
            }
            ImGui::SetItemTooltip("%s", tr("Saves the scene as a .nyxclip file in the clips folder"));
            if (ImGui::MenuItem(tr("Save copy"))) {
                creatorSave(true, false);
            }
            if (ImGui::MenuItem(tr("Use as clip"))) {
                creatorSave(false, true);
            }
            ImGui::SetItemTooltip("%s", tr("Saves the scene and puts it into the selected cell of the deck"));
            ImGui::EndMenu();
        }
        const auto keyOf = [&](shortcuts::Action action) { return shortcuts::format(shortcuts_.get(action)); };
        const auto item = [&](const char* label, shortcuts::Action action, bool enabled) {
            const std::string key = keyOf(action);
            return ImGui::MenuItem(label, key.empty() ? nullptr : key.c_str(), false, enabled);
        };
        const bool haveObjects = !selectedObjects(cs).empty();
        const CreatorClipboard& clipboard = creatorClipboard();
        if (ImGui::BeginMenu(tr("Edit"))) {
            if (ImGui::MenuItem(tr("Undo"), undoKey.empty() ? nullptr : undoKey.c_str(), false, !cs.undo.empty())) {
                doUndo();
            }
            if (ImGui::MenuItem(tr("Redo"), redoKey.empty() ? nullptr : redoKey.c_str(), false, !cs.redo.empty())) {
                doRedo();
            }
            ImGui::Separator();
            if (item(tr("Copy"), shortcuts::Action::CreatorCopy, haveSelection)) {
                copySelection();
            }
            if (item(tr("Paste"), shortcuts::Action::CreatorPaste, !clipboard.objects.empty() || !clipboard.lights.empty())) {
                pasteClipboard();
            }
            if (ImGui::MenuItem(tr("Duplicate"), duplicateKey.empty() ? nullptr : duplicateKey.c_str(), false, haveSelection)) {
                duplicateSelection();
            }
            ImGui::Separator();
            if (item(tr("Rename"), shortcuts::Action::CreatorRename, cs.selectKind == CreatorSelect::Object)) {
                startRename();
            }
            if (ImGui::MenuItem(tr("Delete"), deleteKey.empty() ? nullptr : deleteKey.c_str(), false, haveSelection)) {
                deleteSelection();
            }
            if (ImGui::MenuItem(tr("Delete with everything inside"), nullptr, false, haveObjects)) {
                deleteHierarchy();
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu(tr("Add to scene"))) {
            if (!addKey.empty()) {
                ImGui::TextDisabled("%s", addKey.c_str());
            }
            addMenuItems();
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu(tr("Select"))) {
            if (item(tr("All"), shortcuts::Action::CreatorSelectAll, !cs.doc.objects.empty())) {
                selectAll();
            }
            if (item(tr("None"), shortcuts::Action::CreatorSelectNone, true)) {
                selectNone();
            }
            if (ImGui::MenuItem(tr("Invert"), nullptr, false, !cs.doc.objects.empty())) {
                invertSelection();
            }
            ImGui::Separator();
            if (ImGui::MenuItem(tr("Children"), nullptr, false, haveObjects)) {
                selectChildren();
            }
            if (ImGui::MenuItem(tr("Parent"), nullptr, false, cs.selectKind == CreatorSelect::Object && cs.selectIndex >= 0 && cs.selectIndex < static_cast<int>(cs.doc.objects.size()) && !cs.doc.objects[static_cast<size_t>(cs.selectIndex)].parent.empty())) {
                const int parent = docObjectById(cs.doc, cs.doc.objects[static_cast<size_t>(cs.selectIndex)].parent);
                selectObjects(cs, {parent}, parent);
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu(tr("Object"))) {
            if (item(tr("Put the selection into the active object"), shortcuts::Action::CreatorParent, selectedObjects(cs).size() > 1)) {
                parentToActive();
            }
            if (item(tr("Take out of the parent"), shortcuts::Action::CreatorClearParent, haveObjects)) {
                clearParent();
            }
            ImGui::Separator();
            if (item(tr("Hide selected"), shortcuts::Action::CreatorHide, haveObjects)) {
                setHidden(true, false);
            }
            if (item(tr("Show all"), shortcuts::Action::CreatorUnhide, !cs.doc.objects.empty())) {
                setHidden(false, true);
            }
            ImGui::Separator();
            if (ImGui::MenuItem(tr("Reset position"), nullptr, false, haveObjects)) {
                snapshot();
                for (const int i : selectedObjects(cs)) {
                    cs.doc.objects[static_cast<size_t>(i)].position = Vec3{};
                }
                markChanged(cs);
            }
            if (ImGui::MenuItem(tr("Reset rotation"), nullptr, false, haveObjects)) {
                snapshot();
                for (const int i : selectedObjects(cs)) {
                    cs.doc.objects[static_cast<size_t>(i)].rotation = Vec3{};
                }
                markChanged(cs);
            }
            if (ImGui::MenuItem(tr("Reset scale"), nullptr, false, haveObjects)) {
                snapshot();
                for (const int i : selectedObjects(cs)) {
                    cs.doc.objects[static_cast<size_t>(i)].scale = Vec3{1.0f, 1.0f, 1.0f};
                }
                markChanged(cs);
            }
            ImGui::Separator();
            if (item(tr("Put on the floor"), shortcuts::Action::CreatorDropToFloor, haveObjects)) {
                dropToFloor();
            }
            if (item(tr("Move to the middle"), shortcuts::Action::CreatorToCenter, haveObjects)) {
                toCenter();
            }
            if (item(tr("Mirrored copy on X"), shortcuts::Action::CreatorMirrorX, haveObjects)) {
                mirrorCopy();
            }
            if (item(tr("Row of copies..."), shortcuts::Action::CreatorArray, haveObjects)) {
                cs.openArray = true;
            }
            if (item(cs.isolated.empty() ? tr("Show only the selection") : tr("Show everything again"), shortcuts::Action::CreatorIsolate, haveObjects || !cs.isolated.empty())) {
                isolateToggle();
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu(tr("View"))) {
            ImGui::MenuItem(tr("Grid"), shortcuts::format(shortcuts_.get(shortcuts::Action::CreatorToggleGrid)).c_str(), &cs.showGrid);
            ImGui::MenuItem(tr("Snap"), shortcuts::format(shortcuts_.get(shortcuts::Action::CreatorSnapToggle)).c_str(), &cs.snap);
            ImGui::MenuItem(tr("Wireframe"), shortcuts::format(shortcuts_.get(shortcuts::Action::CreatorToggleWire)).c_str(), &cs.wireframe);
            if (ImGui::BeginMenu(tr("Snap steps"))) {
                for (const float step : {0.05f, 0.1f, 0.25f, 0.5f, 1.0f}) {
                    char label[32];
                    std::snprintf(label, sizeof(label), "%.2f", step);
                    if (ImGui::MenuItem(label, nullptr, std::fabs(cs.snapStep - step) < 0.001f)) {
                        cs.snapStep = step;
                    }
                }
                ImGui::Separator();
                for (const float angle : {5.0f, 15.0f, 30.0f, 45.0f, 90.0f}) {
                    char label[32];
                    std::snprintf(label, sizeof(label), "%.0f\xC2\xB0", angle);
                    if (ImGui::MenuItem(label, nullptr, std::fabs(cs.angleStep - angle) < 0.01f)) {
                        cs.angleStep = angle;
                    }
                }
                ImGui::EndMenu();
            }
            ImGui::Separator();
            if (ImGui::MenuItem(tr("Front"), shortcuts::format(shortcuts_.get(shortcuts::Action::CreatorViewFront)).c_str())) {
                setView(0.0f, 0.0f);
            }
            if (ImGui::MenuItem(tr("Side"), shortcuts::format(shortcuts_.get(shortcuts::Action::CreatorViewSide)).c_str())) {
                setView(1.5707963f, 0.0f);
            }
            if (ImGui::MenuItem(tr("Top"), shortcuts::format(shortcuts_.get(shortcuts::Action::CreatorViewTop)).c_str())) {
                setView(0.0f, 1.45f);
            }
            if (ImGui::MenuItem(tr("Through the scene camera"), shortcuts::format(shortcuts_.get(shortcuts::Action::CreatorViewCamera)).c_str(), !cs.freeCamera)) {
                cs.freeCamera = !cs.freeCamera;
            }
            if (ImGui::MenuItem(tr("Frame the selection"), shortcuts::format(shortcuts_.get(shortcuts::Action::CreatorFrameSelected)).c_str())) {
                frameSelected();
            }
            ImGui::Separator();
            ImGui::Separator();
            if (ImGui::MenuItem(cs.playing ? tr("Pause") : tr("Play"))) {
                cs.playing = !cs.playing;
            }
            if (ImGui::MenuItem(tr("Restart"))) {
                cs.time = 0.0;
            }
            ImGui::MenuItem(tr("Simulate audio"), nullptr, &cs.simulateAudio);
            ImGui::Separator();
            ImGui::MenuItem(tr("Free camera"), nullptr, &cs.freeCamera);
            if (ImGui::MenuItem(tr("Reset camera"), nullptr, false, cs.freeCamera)) {
                resetView();
            }
            if (ImGui::MenuItem(tr("Use this view as the clip camera"), nullptr, false, cs.freeCamera)) {
                useViewAsCamera();
            }
            ImGui::EndMenu();
        }
        ImGui::Dummy(ImVec2(ui::px(18.0f), 1.0f));
        const char* workspaces[] = {tr("Layout"), tr("Shading")};
        for (int w = 0; w < 2; ++w) {
            ImGui::PushID(w);
            const bool on = layout.workspace == w;
            ImGui::PushStyleColor(ImGuiCol_Button, on ? ImVec4(0.30f, 0.30f, 0.34f, 1.0f) : ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
            ImGui::PushStyleColor(ImGuiCol_Text, on ? ImVec4(1.0f, 1.0f, 1.0f, 1.0f) : ImVec4(0.72f, 0.72f, 0.76f, 1.0f));
            if (ImGui::Button(workspaces[w])) {
                layout.workspace = w;
            }
            ImGui::PopStyleColor(2);
            ImGui::PopID();
        }
        ImGui::SetItemTooltip("%s", tr("Layout: objects, picture and settings. Shading: picture and materials."));
        ImGui::Dummy(ImVec2(ui::px(18.0f), 1.0f));
        ImGui::TextDisabled("%s", cs.file.empty() ? tr("not saved yet") : pathToUtf8(cs.file.filename()).c_str());
        if (!cs.status.empty() && ImGui::GetTime() < cs.statusUntil) {
            ImGui::TextColored(ui::kAccent, "%s", cs.status.c_str());
        }
        ImGui::EndMenuBar();
    }
    if (cs.confirmOpen) {
        ImGui::OpenPopup("creatorConfirm");
        cs.confirmOpen = false;
    }
    if (ImGui::BeginPopupModal("creatorConfirm", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted(tr("The scene has unsaved changes. Discard them?"));
        if (ImGui::Button(tr("Discard"))) {
            discardAndRun();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Cancel"))) {
            cs.action = CreatorAction::None;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    if (cs.openAddMenu) {
        ImGui::OpenPopup("creatorAddObject");
        cs.openAddMenu = false;
    }
    if (ImGui::BeginPopup("creatorAddObject")) {
        ui::sectionHeader(tr("Add to scene"));
        addMenuItems();
        ImGui::EndPopup();
    }

    const auto drawOutliner = [&]() {
        const float tool = ui::px(22.0f);
        const float gap = ui::px(2.0f);
        const std::vector<int> moveOrder = docObjectOrder(cs.doc);
        const auto shownAt = std::find(moveOrder.begin(), moveOrder.end(), cs.selectIndex);
        const int shownPos = shownAt == moveOrder.end() ? -1 : static_cast<int>(shownAt - moveOrder.begin());
        if (ui::iconButton("##outAdd", ui::Icon::Add, false, tool, tr("Add to scene"))) {
            cs.openAddMenu = true;
        }
        ImGui::BeginDisabled(!haveSelection);
        ImGui::SameLine(0.0f, gap);
        if (ui::iconButton("##outDup", ui::Icon::Duplicate, false, tool, tr("Duplicate")) && haveSelection) {
            duplicateSelection();
        }
        ImGui::SameLine(0.0f, gap);
        if (ui::iconButton("##outDel", ui::Icon::Delete, false, tool, tr("Delete")) && haveSelection) {
            deleteSelection();
        }
        ImGui::SameLine(0.0f, gap * 4.0f);
        if (ui::iconButton("##outUp", ui::Icon::Up, false, tool, tr("Move up")) && cs.selectKind == CreatorSelect::Object && shownPos > 0) {
            snapshot();
            const int other = moveOrder[static_cast<size_t>(shownPos - 1)];
            std::swap(cs.doc.objects[static_cast<size_t>(cs.selectIndex)], cs.doc.objects[static_cast<size_t>(other)]);
            cs.selectIndex = other;
            markChanged(cs);
        }
        ImGui::SameLine(0.0f, gap);
        if (ui::iconButton("##outDown", ui::Icon::Down, false, tool, tr("Move down")) && cs.selectKind == CreatorSelect::Object && shownPos >= 0 && shownPos + 1 < static_cast<int>(moveOrder.size())) {
            snapshot();
            const int other = moveOrder[static_cast<size_t>(shownPos + 1)];
            std::swap(cs.doc.objects[static_cast<size_t>(cs.selectIndex)], cs.doc.objects[static_cast<size_t>(other)]);
            cs.selectIndex = other;
            markChanged(cs);
        }
        ImGui::EndDisabled();
        ImGui::BeginChild("creatorList", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders);
        const float rowHeight = ImGui::GetFrameHeight();
        int row = 0;
        int dropParent = -2;
        int dropped = -1;
        std::function<void()> pending;
        enum RowResult { RowNone = 0, RowClick = 1, RowDouble = 2 };
        const auto acceptDrop = [&](int parent) {
            if (parent >= -1 && ImGui::BeginDragDropTarget()) {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("NVJ_CREATOR_OBJECT")) {
                    dropParent = parent;
                    dropped = *static_cast<const int*>(payload->Data);
                }
                ImGui::EndDragDropTarget();
            }
        };
        const auto rowMenu = [&](int object) {
            if (!ImGui::BeginPopupContextItem("##rowMenu")) {
                return;
            }
            if (object >= 0 && !objectSelected(cs, object)) {
                selectObjects(cs, {object}, object);
            }
            const std::string copyKey = shortcuts::format(shortcuts_.get(shortcuts::Action::CreatorCopy));
            const std::string pasteKey = shortcuts::format(shortcuts_.get(shortcuts::Action::CreatorPaste));
            const std::string dupKey = shortcuts::format(shortcuts_.get(shortcuts::Action::CreatorDuplicateLinked));
            const std::string delKey = shortcuts::format(shortcuts_.get(shortcuts::Action::CreatorDelete));
            const std::string renameKey = shortcuts::format(shortcuts_.get(shortcuts::Action::CreatorRename));
            const std::string parentKey = shortcuts::format(shortcuts_.get(shortcuts::Action::CreatorParent));
            const std::string clearKey = shortcuts::format(shortcuts_.get(shortcuts::Action::CreatorClearParent));
            const std::string hideKey = shortcuts::format(shortcuts_.get(shortcuts::Action::CreatorHide));
            const bool isObject = object >= 0;
            if (ImGui::MenuItem(tr("Copy"), copyKey.c_str())) {
                pending = copySelection;
            }
            const CreatorClipboard& clipboard = creatorClipboard();
            if (ImGui::MenuItem(tr("Paste"), pasteKey.c_str(), false, !clipboard.objects.empty() || !clipboard.lights.empty())) {
                pending = pasteClipboard;
            }
            if (ImGui::MenuItem(tr("Duplicate"), dupKey.c_str())) {
                pending = duplicateSelection;
            }
            ImGui::Separator();
            if (ImGui::MenuItem(tr("Rename"), renameKey.c_str(), false, isObject)) {
                pending = startRename;
            }
            if (isObject) {
                if (ImGui::MenuItem(tr("Select children"))) {
                    pending = selectChildren;
                }
                if (ImGui::MenuItem(tr("Put the selection into the active object"), parentKey.c_str(), false, selectedObjects(cs).size() > 1)) {
                    pending = parentToActive;
                }
                if (ImGui::MenuItem(tr("Take out of the parent"), clearKey.c_str(), false, !cs.doc.objects[static_cast<size_t>(object)].parent.empty())) {
                    pending = clearParent;
                }
                if (ImGui::MenuItem(cs.doc.objects[static_cast<size_t>(object)].visible ? tr("Hide") : tr("Show"), hideKey.c_str())) {
                    const bool hide = cs.doc.objects[static_cast<size_t>(object)].visible;
                    pending = [&setHidden, hide]() { setHidden(hide, false); };
                }
            }
            ImGui::Separator();
            if (ImGui::MenuItem(tr("Delete"), delKey.c_str())) {
                pending = deleteSelection;
            }
            if (isObject && ImGui::MenuItem(tr("Delete with everything inside"))) {
                pending = deleteHierarchy;
            }
            ImGui::EndPopup();
        };
        const auto outlinerRow = [&](const char* id, ui::Icon icon, ImU32 iconColour, const std::string& name, int depth, bool selected, bool* visible, int object, int children) {
            const ImVec2 pos = ImGui::GetCursorScreenPos();
            const float width = ImGui::GetContentRegionAvail().x;
            ImDrawList* list = ImGui::GetWindowDrawList();
            if (row % 2 == 1) {
                list->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + rowHeight), IM_COL32(255, 255, 255, 6));
            }
            ++row;
            int result = RowNone;
            ImGui::PushID(id);
            const float eye = visible ? rowHeight : 0.0f;
            if (ImGui::Selectable("##row", selected, ImGuiSelectableFlags_AllowOverlap | ImGuiSelectableFlags_AllowDoubleClick, ImVec2(width - eye, rowHeight))) {
                result = ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) ? RowDouble : RowClick;
            }
            rowMenu(object);
            if (object >= 0 && ImGui::BeginDragDropSource(ImGuiDragDropFlags_None)) {
                ImGui::SetDragDropPayload("NVJ_CREATOR_OBJECT", &object, sizeof(object));
                const size_t count = objectSelected(cs, object) ? selectedObjects(cs).size() : 1;
                ImGui::TextUnformatted(name.c_str());
                if (count > 1) {
                    ImGui::TextDisabled("+%zu", count - 1);
                }
                ImGui::TextDisabled("%s", tr("Drop on another object to put it inside, on the scene row to take it out"));
                ImGui::EndDragDropSource();
            }
            acceptDrop(object);
            const float indent = ui::px(6.0f) + ui::px(14.0f) * static_cast<float>(depth);
            if (children > 0 && object >= 0) {
                const std::string& key = cs.doc.objects[static_cast<size_t>(object)].id;
                const bool open = cs.collapsed.count(key) == 0;
                const ImVec2 arrow(pos.x + indent - ui::px(8.0f), pos.y + rowHeight * 0.5f);
                const float a = rowHeight * 0.18f;
                if (open) {
                    list->AddTriangleFilled(ImVec2(arrow.x - a, arrow.y - a * 0.5f), ImVec2(arrow.x + a, arrow.y - a * 0.5f), ImVec2(arrow.x, arrow.y + a * 0.7f), IM_COL32(190, 190, 196, 255));
                } else {
                    list->AddTriangleFilled(ImVec2(arrow.x - a * 0.5f, arrow.y - a), ImVec2(arrow.x - a * 0.5f, arrow.y + a), ImVec2(arrow.x + a * 0.7f, arrow.y), IM_COL32(190, 190, 196, 255));
                }
                const ImVec2 after = ImGui::GetCursorScreenPos();
                ImGui::SetCursorScreenPos(ImVec2(arrow.x - rowHeight * 0.4f, pos.y));
                if (ImGui::InvisibleButton("##fold", ImVec2(rowHeight * 0.8f, rowHeight))) {
                    if (open) {
                        cs.collapsed.insert(key);
                    } else {
                        cs.collapsed.erase(key);
                    }
                }
                ImGui::SetItemTooltip("%s", open ? tr("Fold in") : tr("Fold out"));
                ImGui::SetCursorScreenPos(after);
            }
            ui::drawIcon(list, icon, ImVec2(pos.x + indent + rowHeight * 0.4f, pos.y + rowHeight * 0.5f), rowHeight * 0.55f, iconColour);
            const bool hidden = visible && !*visible;
            const float textX = pos.x + indent + rowHeight * 0.95f;
            if (object >= 0 && cs.renameIndex == object) {
                const ImVec2 after = ImGui::GetCursorScreenPos();
                ImGui::SetCursorScreenPos(ImVec2(textX - ImGui::GetStyle().FramePadding.x, pos.y));
                ImGui::SetNextItemWidth(std::max(ui::px(60.0f), pos.x + width - eye - textX));
                if (cs.renameFocus) {
                    ImGui::SetKeyboardFocusHere();
                    cs.renameFocus = false;
                }
                const bool enter = ImGui::InputText("##rename", cs.renameBuffer, sizeof(cs.renameBuffer), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
                const bool cancel = ImGui::IsItemActive() && ImGui::IsKeyPressed(ImGuiKey_Escape, false);
                if (cancel) {
                    cs.renameIndex = -1;
                } else if (enter || ImGui::IsItemDeactivated()) {
                    const std::string fresh = cs.renameBuffer;
                    const int target = cs.renameIndex;
                    cs.renameIndex = -1;
                    if (!fresh.empty() && target < static_cast<int>(cs.doc.objects.size()) && fresh != cs.doc.objects[static_cast<size_t>(target)].name) {
                        pending = [&cs, &snapshot, target, fresh]() {
                            snapshot();
                            cs.doc.objects[static_cast<size_t>(target)].name = utf::cut(fresh, kDocMaxNameBytes);
                            markChanged(cs);
                        };
                    }
                }
                ImGui::SetCursorScreenPos(after);
            } else {
                list->AddText(ImVec2(textX, pos.y + (rowHeight - ImGui::GetFontSize()) * 0.5f), hidden ? IM_COL32(130, 130, 136, 255) : IM_COL32(225, 225, 230, 255), name.c_str());
                if (children > 0) {
                    char count[16];
                    std::snprintf(count, sizeof(count), "%d", children);
                    const float nameWidth = ImGui::CalcTextSize(name.c_str()).x;
                    list->AddText(ImGui::GetFont(), ImGui::GetFontSize() * 0.8f, ImVec2(textX + nameWidth + ui::px(6.0f), pos.y + (rowHeight - ImGui::GetFontSize() * 0.8f) * 0.5f), IM_COL32(140, 140, 150, 255), count);
                }
            }
            if (visible) {
                ImGui::SetCursorScreenPos(ImVec2(pos.x + width - eye, pos.y));
                if (ImGui::InvisibleButton("##eye", ImVec2(eye, rowHeight))) {
                    snapshot();
                    *visible = !*visible;
                    markChanged(cs);
                }
                ImGui::SetItemTooltip("%s", tr("Show or hide in the picture"));
                ui::drawIcon(list, *visible ? ui::Icon::Eye : ui::Icon::EyeClosed, ImVec2(pos.x + width - eye * 0.5f, pos.y + rowHeight * 0.5f), rowHeight * 0.55f, ImGui::IsItemHovered() ? IM_COL32(255, 255, 255, 255) : IM_COL32(170, 170, 176, 255));
            }
            ImGui::PopID();
            return result;
        };
        if (outlinerRow("scene", ui::Icon::Scene, IM_COL32(150, 180, 220, 255), tr("Scene, camera and sky"), 0, cs.selectKind == CreatorSelect::Scene, nullptr, -1, 0) != RowNone) {
            cs.selectKind = CreatorSelect::Scene;
        }
        const std::vector<int> listOrder = docObjectOrder(cs.doc);
        std::map<std::string, int> childCount;
        for (const DocObject& o : cs.doc.objects) {
            if (!o.parent.empty()) {
                ++childCount[o.parent];
            }
        }
        const auto folded = [&](int index) {
            int at = docObjectById(cs.doc, cs.doc.objects[static_cast<size_t>(index)].parent);
            int steps = 0;
            while (at >= 0 && steps <= kDocMaxDepth + 1) {
                if (cs.collapsed.count(cs.doc.objects[static_cast<size_t>(at)].id) != 0) {
                    return true;
                }
                at = docObjectById(cs.doc, cs.doc.objects[static_cast<size_t>(at)].parent);
                ++steps;
            }
            return false;
        };
        const ImGuiIO& io = ImGui::GetIO();
        for (const int i : listOrder) {
            if (folded(i)) {
                continue;
            }
            DocObject& o = cs.doc.objects[static_cast<size_t>(i)];
            const ui::Icon icon = o.kind == PrimitiveKind::Model ? ui::Icon::Model : (o.kind == PrimitiveKind::Graph ? ui::Icon::Graph : ui::Icon::Mesh);
            const std::string id = "o" + std::to_string(i);
            const auto children = childCount.find(o.id);
            const int count = o.id.empty() || children == childCount.end() ? 0 : children->second;
            const bool active = cs.selectKind == CreatorSelect::Object && cs.selectIndex == i;
            const int result = outlinerRow(id.c_str(), icon, active ? IM_COL32(255, 190, 110, 255) : IM_COL32(230, 160, 90, 255), o.name, docObjectDepth(cs.doc, i) + 1, objectSelected(cs, i), &o.visible, i, count);
            if (result == RowDouble) {
                selectObjects(cs, {i}, i);
                startRename();
            } else if (result == RowClick) {
                if (io.KeyCtrl || io.KeyShift) {
                    toggleObject(cs, i);
                } else {
                    selectObjects(cs, {i}, i);
                }
            }
        }
        for (int i = 0; i < static_cast<int>(cs.doc.lights.size()); ++i) {
            const std::string id = "l" + std::to_string(i);
            if (outlinerRow(id.c_str(), ui::Icon::Light, IM_COL32(240, 220, 120, 255), cs.doc.lights[static_cast<size_t>(i)].name, 1, cs.selectKind == CreatorSelect::Light && cs.selectIndex == i, nullptr, -2, 0) != RowNone) {
                cs.selectKind = CreatorSelect::Light;
                cs.selectIndex = i;
            }
        }
        if (cs.doc.objects.empty() && cs.doc.lights.empty()) {
            ImGui::TextDisabled("%s", tr("Empty scene. Add something with +."));
        }
        const ImVec2 rest = ImGui::GetContentRegionAvail();
        if (rest.y > 4.0f) {
            ImGui::InvisibleButton("##outlinerEmpty", ImVec2(std::max(1.0f, rest.x), rest.y));
            if (ImGui::IsItemClicked() && !io.KeyCtrl && !io.KeyShift) {
                selectNone();
            }
            acceptDrop(-1);
        }
        ImGui::EndChild();
        if (dropParent >= -1 && dropped >= 0 && dropped < static_cast<int>(cs.doc.objects.size())) {
            reparentDropped(dropped, dropParent);
        }
        if (pending) {
            pending();
        }
    };
    const auto drawViewport = [&](float height) {
        ImGui::BeginChild("creatorView", ImVec2(0.0f, height), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        const ImVec2 area = ImGui::GetContentRegionAvail();
        const ImVec2 areaPos = ImGui::GetCursorScreenPos();
        ImGui::GetWindowDrawList()->AddRectFilledMultiColor(areaPos, ImVec2(areaPos.x + area.x, areaPos.y + area.y), IM_COL32(58, 58, 62, 255), IM_COL32(58, 58, 62, 255), IM_COL32(34, 34, 37, 255), IM_COL32(34, 34, 37, 255));
        const float imageW = std::max(64.0f, std::min(area.x, area.y * 16.0f / 9.0f));
        const ImVec2 imageSize(imageW, imageW * 9.0f / 16.0f);
        ImGui::SetCursorScreenPos(ImVec2(areaPos.x + std::max(0.0f, (area.x - imageSize.x) * 0.5f), areaPos.y + std::max(0.0f, (area.y - imageSize.y) * 0.5f)));
        ScenePlayer* shown = cs.shown.get();
        if (shown != nullptr && shown->state() == SceneState::Ready && engine_.sceneRenderer().ready()) {
            AudioFeatures audio = cs.simulateAudio ? virtualAudio(cs.time * 2.0, cs.time) : engine_.audio();
            SceneFrame frame;
            frame.time = static_cast<float>(cs.time);
            frame.setAudio(audio, cs.simulateAudio ? cs.time * 2.0 : engine_.beat());
            frame.materialBindings = engine_.sceneMaterialBindings();
            frame.cameraMoves = engine_.sceneCameraMoves();
            frame.editor = true;
            frame.steady = cs.tool != gizmo::Tool::Select;
            frame.editorCamera = cs.freeCamera;
            frame.editYaw = cs.yaw;
            frame.editPitch = cs.pitch;
            frame.editDistance = cs.distance;
            frame.editMove = cs.focus;
            frame.wireframe = cs.wireframe;
            const Layer& layer = engine_.comp.layers[static_cast<size_t>(std::clamp(selectedLayer_, 0, kLayerCount - 1))];
            frame.colorA = layer.colorA;
            frame.colorB = layer.colorB;
            frame.rainbow = layer.rainbow;
            engine_.prepareScenePreview(*shown, frame);
            engine_.sceneRenderer().draw(*shown, frame, cs.target);
        }
        const ImVec2 imagePos = ImGui::GetCursorScreenPos();
        const GizmoFrame gizmoFrame = buildGizmoFrame(cs, engine_.sceneRenderer(), imagePos, imageSize);
        ImGui::SetNextItemAllowOverlap();
        ImGui::InvisibleButton("creatorPreview", imageSize);
        const bool previewHovered = ImGui::IsItemHovered();
        const bool previewPressed = ImGui::IsItemActivated();
        const bool previewActive = ImGui::IsItemActive();
        const bool previewReleased = ImGui::IsItemDeactivated();
        const ImVec2 mouse = ImGui::GetIO().MousePos;
        if (!cs.dragging) {
            cs.hoverAxis = previewHovered ? hoveredGizmoAxis(cs, gizmoFrame, mouse) : gizmo::Axis::None;
        }
        if (previewPressed) {
            cs.pressX = mouse.x;
            cs.pressY = mouse.y;
            cs.orbiting = false;
            if (cs.hoverAxis != gizmo::Axis::None && gizmoFrame.valid) {
                snapshot();
                cs.dragging = true;
                cs.dragAxis = cs.hoverAxis;
                cs.dragStartMouseX = mouse.x;
                cs.dragStartMouseY = mouse.y;
                cs.dragAccumAngle = 0.0f;
                cs.dragPrevAngle = gizmo::screenAngle(gizmoFrame.origin.x, gizmoFrame.origin.y, mouse.x, mouse.y);
                if (gizmoFrame.object) {
                    const DocObject& o = cs.doc.objects[static_cast<size_t>(gizmoFrame.index)];
                    cs.dragStartPosition = o.position;
                    cs.dragStartRotation = o.rotation;
                    cs.dragStartScale = o.scale;
                } else {
                    cs.dragStartPosition = cs.doc.lights[static_cast<size_t>(gizmoFrame.index)].position;
                }
            }
        }
        if (cs.dragging && previewActive && applyGizmoDrag(cs, gizmoFrame, mouse)) {
            markChanged(cs);
        }
        if (previewReleased) {
            const bool wasDragging = cs.dragging;
            cs.dragging = false;
            cs.dragAxis = gizmo::Axis::None;
            const bool click = std::hypot(mouse.x - cs.pressX, mouse.y - cs.pressY) < ui::px(4.0f);
            if (!wasDragging && click && !cs.axisHot && engine_.sceneRenderer().lastEditorValid()) {
                const gizmo::Viewport view{imagePos.x, imagePos.y, imageSize.x, imageSize.y};
                const Mat4& viewProj = engine_.sceneRenderer().lastEditorViewProj();
                const int light = pickLight(cs.doc, viewProj, view, mouse.x, mouse.y, ui::px(14.0f));
                const int picked = gizmo::pickObject(cs.doc, viewProj, view, mouse.x, mouse.y, ui::px(28.0f));
                const ImGuiIO& io = ImGui::GetIO();
                if (light >= 0) {
                    cs.selectKind = CreatorSelect::Light;
                    cs.selectIndex = light;
                } else if (picked >= 0 && (io.KeyShift || io.KeyCtrl)) {
                    toggleObject(cs, picked);
                } else if (picked >= 0) {
                    selectObjects(cs, {picked}, picked);
                } else if (!io.KeyShift && !io.KeyCtrl) {
                    selectNone();
                }
            }
        }
        const bool previewHasAlpha = shown != nullptr && shown->state() == SceneState::Ready && (shown->scene().background.transparent || shown->scene().background.opacity < 0.999f);
        const ImVec2 imageEnd(imagePos.x + imageSize.x, imagePos.y + imageSize.y);
        if (previewHasAlpha) {
            drawPreviewChecker(ImGui::GetWindowDrawList(), imagePos, imageEnd);
        } else {
            ImGui::GetWindowDrawList()->AddRectFilled(imagePos, imageEnd, IM_COL32(0, 0, 0, 255));
        }
        if (shown != nullptr && shown->state() == SceneState::Ready) {
            if (previewHasAlpha) {
                ImGui::GetWindowDrawList()->AddCallback(premultipliedPreview, nullptr);
            }
            ImGui::GetWindowDrawList()->AddImage(ui::texId(cs.target.texture), imagePos, imageEnd, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f), IM_COL32_WHITE);
            if (previewHasAlpha) {
                ImGui::GetWindowDrawList()->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
            }
        }
        const bool orbitButton = ImGui::IsMouseDragging(ImGuiMouseButton_Middle, 0.0f) || ImGui::IsMouseDragging(ImGuiMouseButton_Right, 0.0f);
        if (cs.freeCamera && !cs.dragging && !cs.axisHot && ((previewActive && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0.0f)) || (previewHovered && orbitButton))) {
            const ImVec2 delta = ImGui::GetIO().MouseDelta;
            cs.yaw -= delta.x * 0.01f;
            cs.pitch = std::clamp(cs.pitch + delta.y * 0.01f, -1.45f, 1.45f);
            cs.orbiting = true;
        }
        if (previewHovered && cs.freeCamera) {
            const float wheel = ImGui::GetIO().MouseWheel;
            if (wheel != 0.0f) {
                cs.distance = std::clamp(cs.distance * std::exp(-wheel * 0.1f), 0.05f, 20.0f);
            }
        }
        {
            ImDrawList* overlay = ImGui::GetWindowDrawList();
            overlay->PushClipRect(imagePos, imageEnd, true);
            drawGrid(cs, engine_.sceneRenderer(), imagePos, imageSize, overlay);
            drawMarkers(cs, engine_.sceneRenderer(), imagePos, imageSize, overlay);
            drawGizmo(cs, gizmoFrame, overlay);
            cs.axisHot = false;
            if (cs.freeCamera) {
                const int axis = drawAxisWidget(engine_.sceneRenderer(), imagePos, imageSize, overlay);
                if (axis >= 0) {
                    cs.axisHot = true;
                    ImGui::SetTooltip("%s", tr("Click to look along this axis"));
                    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                        cs.yaw = axis == 0 ? 1.5707963f : 0.0f;
                        cs.pitch = axis == 1 ? 1.45f : 0.0f;
                    }
                }
            }
            overlay->PopClipRect();
        }
        if (previewHovered && !cs.dragging && cs.hoverAxis == gizmo::Axis::None) {
            ImGui::SetTooltip("%s", cs.freeCamera ? tr("Click: select. Drag: orbit, mouse wheel: zoom. Drag an arrow, ring or handle to move, turn or scale.") : tr("Playing with the camera of the scene. Switch on Free camera to look around."));
        }
        const ImVec2 afterPreview = ImGui::GetCursorScreenPos();
        {
            const float button = ui::px(28.0f);
            const float gap = ui::px(2.0f);
            struct ToolButton {
                gizmo::Tool tool;
                ui::Icon icon;
                const char* tip;
                shortcuts::Action action;
            };
            const ToolButton tools[] = {
                {gizmo::Tool::Select, ui::Icon::Select, tr("Select: click an object or a light in the picture"), shortcuts::Action::CreatorToolSelect},
                {gizmo::Tool::Move, ui::Icon::Move, tr("Move: drag a red, green or blue arrow"), shortcuts::Action::CreatorToolMove},
                {gizmo::Tool::Rotate, ui::Icon::Rotate, tr("Rotate: drag a red, green or blue ring"), shortcuts::Action::CreatorToolRotate},
                {gizmo::Tool::Scale, ui::Icon::Scale, tr("Scale: drag a handle, the white box in the middle scales evenly"), shortcuts::Action::CreatorToolScale},
            };
            const ImVec2 shelf(imagePos.x + ui::px(8.0f), imagePos.y + ui::px(8.0f));
            ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(shelf.x - ui::px(3.0f), shelf.y - ui::px(3.0f)), ImVec2(shelf.x + button + ui::px(3.0f), shelf.y + (button + gap) * 4.0f + ui::px(1.0f)), IM_COL32(30, 30, 33, 210), ui::px(5.0f));
            for (int i = 0; i < 4; ++i) {
                const ToolButton& t = tools[i];
                ImGui::SetCursorScreenPos(ImVec2(shelf.x, shelf.y + static_cast<float>(i) * (button + gap)));
                const std::string key = shortcuts::format(shortcuts_.get(t.action));
                const std::string tip = std::string(t.tip) + (key.empty() ? "" : "\n" + key);
                ImGui::PushID(i);
                if (ui::iconButton("##tool", t.icon, cs.tool == t.tool, button, tip.c_str())) {
                    cs.tool = t.tool;
                }
                ImGui::PopID();
            }
            const float headerRight = imagePos.x + imageSize.x - ui::px(8.0f);
            const float headerTop = imagePos.y + ui::px(8.0f);
            const float small = ui::px(24.0f);
            ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(headerRight - small * 3.0f - gap * 2.0f - ui::px(4.0f), headerTop - ui::px(3.0f)), ImVec2(headerRight + ui::px(3.0f), headerTop + small + ui::px(3.0f)), IM_COL32(30, 30, 33, 210), ui::px(5.0f));
            ImGui::SetCursorScreenPos(ImVec2(headerRight - small * 3.0f - gap * 2.0f, headerTop));
            if (ui::iconButton("##grid", ui::Icon::Grid, cs.showGrid, small, tr("Shows the floor grid with the red X and the blue Z axis"))) {
                cs.showGrid = !cs.showGrid;
            }
            ImGui::SameLine(0.0f, gap);
            if (ui::iconButton("##snap", ui::Icon::Snap, cs.snap, small, tr("Moves in steps of 0.1, turns in steps of 15 degrees and scales in steps of 0.1. Holding Ctrl while dragging does the opposite."))) {
                cs.snap = !cs.snap;
            }
            ImGui::SameLine(0.0f, gap);
            if (ui::iconButton("##freecam", ui::Icon::Camera, !cs.freeCamera, small, cs.freeCamera ? tr("Free camera: look around. Click to look through the camera of the scene.") : tr("Looking through the camera of the scene. Click for the free camera."))) {
                cs.freeCamera = !cs.freeCamera;
            }
            const std::string viewText = cs.freeCamera ? std::string(tr("User Perspective")) : std::string(tr("Scene Camera"));
            ImGui::GetWindowDrawList()->AddText(ImVec2(shelf.x + button + ui::px(12.0f), shelf.y), IM_COL32(220, 220, 225, 230), viewText.c_str());
            std::string selectedText = tr("Scene");
            if (cs.selectKind == CreatorSelect::Object && cs.selectIndex >= 0 && cs.selectIndex < static_cast<int>(cs.doc.objects.size())) {
                selectedText = cs.doc.objects[static_cast<size_t>(cs.selectIndex)].name;
            } else if (cs.selectKind == CreatorSelect::Light && cs.selectIndex >= 0 && cs.selectIndex < static_cast<int>(cs.doc.lights.size())) {
                selectedText = cs.doc.lights[static_cast<size_t>(cs.selectIndex)].name;
            }
            ImGui::GetWindowDrawList()->AddText(ImVec2(shelf.x + button + ui::px(12.0f), shelf.y + ImGui::GetFontSize() + ui::px(2.0f)), IM_COL32(170, 170, 176, 210), ("(" + selectedText + ")").c_str());
        }
        ImGui::SetCursorScreenPos(afterPreview);
        ImGui::Dummy(ImVec2(0.0f, 0.0f));
        if (cs.shown == nullptr || cs.shown->state() != SceneState::Ready) {
            const char* text = cs.buildError.empty() ? tr("Building the preview...") : tr("The scene cannot be shown");
            const ImVec2 size = ImGui::CalcTextSize(text);
            ImGui::GetWindowDrawList()->AddText(ImVec2(imagePos.x + (imageSize.x - size.x) * 0.5f, imagePos.y + (imageSize.y - size.y) * 0.5f), IM_COL32(190, 190, 195, 255), text);
        }
        ImGui::EndChild();
    };
    const auto drawPlaybar = [&]() {
        ImGui::BeginChild("creatorPlaybar", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
        const float play = ui::px(24.0f);
        if (ui::iconButton("##restart", ui::Icon::Restart, false, play, tr("Restart"))) {
            cs.time = 0.0;
        }
        ImGui::SameLine(0.0f, ui::px(2.0f));
        if (ui::iconButton("##play", cs.playing ? ui::Icon::Pause : ui::Icon::Play, cs.playing, play, cs.playing ? tr("Pause") : tr("Play"))) {
            cs.playing = !cs.playing;
        }
        ImGui::SameLine();
        {
            const int total = static_cast<int>(cs.time * 10.0);
            char clock[32];
            std::snprintf(clock, sizeof(clock), "%02d:%02d.%d", (total / 600) % 100, (total / 10) % 60, total % 10);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(clock);
        }
        ImGui::SameLine(0.0f, ui::px(16.0f));
        ImGui::Checkbox(tr("Free camera"), &cs.freeCamera);
        ImGui::SameLine();
        ImGui::Checkbox(tr("Simulate audio"), &cs.simulateAudio);
        ImGui::SetItemTooltip("%s", tr("Plays a demo beat so you can see the audio reactions. Off: uses the audio source of the program."));
        ImGui::BeginDisabled(!cs.freeCamera);
        if (ImGui::Button(tr("Reset camera"))) {
            cs.yaw = 0.6f;
            cs.pitch = 0.32f;
            cs.distance = 1.0f;
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Use this view as the clip camera"))) {
            snapshot();
            DocCamera& target = docCameraAt(cs.doc, cs.cameraSelect);
            target.yawDegrees = cs.yaw * 57.2957795f;
            target.pitchDegrees = cs.pitch * 57.2957795f;
            target.distance = cs.distance;
            markChanged(cs);
        }
        ImGui::EndDisabled();
        if (!cs.buildError.empty()) {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.35f, 1.0f), "%s", trMessage(cs.buildError).c_str());
            ImGui::PopTextWrapPos();
        }
        if (cs.shown) {
            const SceneStats& stats = cs.shown->stats();
            ImGui::TextDisabled("%zu %s, %zu %s, %zu KiB", stats.vertices, tr("vertices"), stats.triangles, tr("triangles"), stats.gpuBytes / 1024);
        }
        for (const std::string& warning : cs.warnings) {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "%s", trMessage(warning).c_str());
            ImGui::PopTextWrapPos();
        }
        ImGui::EndChild();
    };
    const auto drawInspector = [&]() {
        ImGui::BeginChild("creatorInspector", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
        shareWidthWithNames();
        const size_t many = selectedObjects(cs).size();
        if (many > 1) {
            ImGui::TextColored(ui::kAccent, "%zu %s", many, tr("objects selected"));
            ImGui::TextDisabled("%s", tr("The settings below belong to the active object (lighter in the list)."));
            ImGui::Separator();
        }
        if (cs.selectKind == CreatorSelect::Object && cs.selectIndex >= 0 && cs.selectIndex < static_cast<int>(cs.doc.objects.size())) {
            ImGui::PushID(cs.selectIndex);
            changed |= objectInspector(cs, cs.doc.objects[static_cast<size_t>(cs.selectIndex)]);
            ImGui::PopID();
        } else if (cs.selectKind == CreatorSelect::Light && cs.selectIndex >= 0 && cs.selectIndex < static_cast<int>(cs.doc.lights.size())) {
            ImGui::PushID(1000 + cs.selectIndex);
            changed |= lightInspector(cs.doc.lights[static_cast<size_t>(cs.selectIndex)]);
            ImGui::PopID();
        } else {
            changed |= sceneInspector(cs.doc, cs.cameraSelect, cs.shown.get());
        }
        ImGui::EndChild();
    };
    const auto drawMaterialArea = [&]() {
        ImGui::BeginChild("creatorMaterialArea", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
        shareWidthWithNames();
        if (cs.selectKind == CreatorSelect::Object && cs.selectIndex >= 0 && cs.selectIndex < static_cast<int>(cs.doc.objects.size())) {
            DocObject& object = cs.doc.objects[static_cast<size_t>(cs.selectIndex)];
            ImGui::PushID(cs.selectIndex);
            if (object.kind == PrimitiveKind::Model) {
                ui::sectionHeader(tr("Material"));
                changed |= materialSection(cs, object);
            } else if (ImGui::BeginTable("creatorMaterialSplit", 2, ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV)) {
                ImGui::TableSetupColumn("presets", ImGuiTableColumnFlags_WidthStretch, 1.0f);
                ImGui::TableSetupColumn("values", ImGuiTableColumnFlags_WidthStretch, 1.2f);
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::BeginChild("creatorMaterialPresets", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
                ImGui::TextUnformatted(object.name.c_str());
                changed |= materialPresetPanel(object.material);
                ImGui::EndChild();
                ImGui::TableSetColumnIndex(1);
                ImGui::BeginChild("creatorMaterialValues", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
                shareWidthWithNames();
                ui::sectionHeader(tr("Material"));
                changed |= materialSection(cs, object);
                ImGui::EndChild();
                ImGui::EndTable();
            }
            ImGui::PopID();
        } else if (cs.selectKind == CreatorSelect::Light && cs.selectIndex >= 0 && cs.selectIndex < static_cast<int>(cs.doc.lights.size())) {
            ImGui::PushID(1000 + cs.selectIndex);
            changed |= lightInspector(cs.doc.lights[static_cast<size_t>(cs.selectIndex)]);
            ImGui::PopID();
        } else {
            ImGui::TextDisabled("%s", tr("Select an object in the list or in the picture to change its material."));
        }
        ImGui::EndChild();
    };
    const auto viewHeight = [&](float& below, float total, float fallback) {
        const float minBelow = ui::px(60.0f);
        const float minView = ui::px(120.0f);
        if (below <= 0.0f) {
            below = fallback;
        }
        below = std::clamp(below, minBelow, std::max(minBelow, total - minView));
        return std::max(ui::px(40.0f), total - below - ui::px(6.0f) - ImGui::GetStyle().ItemSpacing.y * 2.0f);
    };

    if (cs.selectKind == CreatorSelect::Object && cs.selectIndex >= 0 && cs.selectIndex < static_cast<int>(cs.doc.objects.size())) {
        const DocMaterial& selectedMaterial = cs.doc.objects[static_cast<size_t>(cs.selectIndex)].material;
        cs.materialError = selectedMaterial.shading == MaterialShading::Custom ? engine_.sceneRenderer().materialShaderError(selectedMaterial.shader) : std::string();
    }
    if (layout.workspace == 0) {
        if (ImGui::BeginTable("creatorLayout", 3, ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV)) {
            ImGui::TableSetupColumn("list", ImGuiTableColumnFlags_WidthFixed, ui::px(230.0f));
            ImGui::TableSetupColumn("view", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn("inspector", ImGuiTableColumnFlags_WidthFixed, ui::px(340.0f));
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            drawOutliner();
            ImGui::TableSetColumnIndex(1);
            const float total = ImGui::GetContentRegionAvail().y;
            drawViewport(viewHeight(layout.playbar, total, ui::px(118.0f)));
            areaSplitter("##creatorPlaybarSplit", layout.playbar);
            drawPlaybar();
            ImGui::TableSetColumnIndex(2);
            drawInspector();
            ImGui::EndTable();
        }
    } else {
        if (ImGui::BeginTable("creatorShading", 3, ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV)) {
            ImGui::TableSetupColumn("list", ImGuiTableColumnFlags_WidthFixed, ui::px(200.0f));
            ImGui::TableSetupColumn("view", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn("world", ImGuiTableColumnFlags_WidthFixed, ui::px(320.0f));
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            drawOutliner();
            ImGui::TableSetColumnIndex(1);
            const float total = ImGui::GetContentRegionAvail().y;
            drawViewport(viewHeight(layout.shading, total, total * 0.45f));
            areaSplitter("##creatorShadingSplit", layout.shading);
            drawMaterialArea();
            ImGui::TableSetColumnIndex(2);
            ImGui::BeginChild("creatorWorld", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
            shareWidthWithNames();
            ui::sectionHeader(tr("World"));
            changed |= sceneInspector(cs.doc, cs.cameraSelect, cs.shown.get());
            ImGui::EndChild();
            ImGui::EndTable();
        }
    }
    if (!cs.requestShaderEditor.empty()) {
        const std::string name = cs.requestShaderEditor;
        cs.requestShaderEditor.clear();
        openShaderEditor(name);
    }

    if (changed) {
        if (!cs.editing) {
            pushUndo(cs, before);
            cs.editing = true;
        }
        markChanged(cs);
    }
    if (cs.editing && !ImGui::IsAnyItemActive()) {
        cs.editing = false;
    }
    creatorHasFocus_ = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
    if (creatorHasFocus_ && !ImGui::IsAnyItemActive()) {
        if (shortcutPressed(shortcuts::Action::CreatorUndo, true) && !cs.undo.empty()) {
            cs.redo.push_back(cs.doc);
            cs.doc = cs.undo.back();
            cs.undo.pop_back();
            markChanged(cs);
        } else if ((shortcutPressed(shortcuts::Action::CreatorRedo, true) || fixedRedoPressed()) && !cs.redo.empty()) {
            cs.undo.push_back(cs.doc);
            cs.doc = cs.redo.back();
            cs.redo.pop_back();
            markChanged(cs);
        } else if (shortcutPressed(shortcuts::Action::CreatorSave, true)) {
            creatorSave(false, false);
        } else if (shortcutPressed(shortcuts::Action::CreatorToolSelect)) {
            cs.tool = gizmo::Tool::Select;
        } else if (shortcutPressed(shortcuts::Action::CreatorToolMove)) {
            cs.tool = gizmo::Tool::Move;
        } else if (shortcutPressed(shortcuts::Action::CreatorToolRotate)) {
            cs.tool = gizmo::Tool::Rotate;
        } else if (shortcutPressed(shortcuts::Action::CreatorToolScale)) {
            cs.tool = gizmo::Tool::Scale;
        } else if (shortcutPressed(shortcuts::Action::CreatorDelete)) {
            deleteSelection();
        } else if (shortcutPressed(shortcuts::Action::CreatorDuplicate) || shortcutPressed(shortcuts::Action::CreatorDuplicateLinked)) {
            duplicateSelection();
        } else if (shortcutPressed(shortcuts::Action::CreatorCopy)) {
            copySelection();
        } else if (shortcutPressed(shortcuts::Action::CreatorPaste)) {
            pasteClipboard();
        } else if (shortcutPressed(shortcuts::Action::CreatorSelectAll)) {
            selectAll();
        } else if (shortcutPressed(shortcuts::Action::CreatorSelectNone)) {
            selectNone();
        } else if (shortcutPressed(shortcuts::Action::CreatorHide)) {
            setHidden(true, false);
        } else if (shortcutPressed(shortcuts::Action::CreatorUnhide)) {
            setHidden(false, true);
        } else if (shortcutPressed(shortcuts::Action::CreatorParent)) {
            parentToActive();
        } else if (shortcutPressed(shortcuts::Action::CreatorClearParent)) {
            clearParent();
        } else if (shortcutPressed(shortcuts::Action::CreatorRename)) {
            startRename();
        } else if (shortcutPressed(shortcuts::Action::CreatorAddMenu)) {
            cs.openAddMenu = true;
        } else if (shortcutPressed(shortcuts::Action::CreatorResetView)) {
            cs.yaw = 0.6f;
            cs.pitch = 0.32f;
            cs.distance = 1.0f;
            cs.focus = Vec3{};
        } else if (shortcutPressed(shortcuts::Action::CreatorFrameSelected)) {
            frameSelected();
        } else if (shortcutPressed(shortcuts::Action::CreatorViewFront)) {
            setView(0.0f, 0.0f);
        } else if (shortcutPressed(shortcuts::Action::CreatorViewSide)) {
            setView(1.5707963f, 0.0f);
        } else if (shortcutPressed(shortcuts::Action::CreatorViewTop)) {
            setView(0.0f, 1.45f);
        } else if (shortcutPressed(shortcuts::Action::CreatorViewCamera)) {
            cs.freeCamera = !cs.freeCamera;
        } else if (shortcutPressed(shortcuts::Action::CreatorToggleWire)) {
            cs.wireframe = !cs.wireframe;
        } else if (shortcutPressed(shortcuts::Action::CreatorToggleGrid)) {
            cs.showGrid = !cs.showGrid;
        } else if (shortcutPressed(shortcuts::Action::CreatorSnapToggle)) {
            cs.snap = !cs.snap;
            setStatus(cs, cs.snap ? tr("Snapping on") : tr("Snapping off"));
        } else if (shortcutPressed(shortcuts::Action::CreatorMirrorX)) {
            mirrorCopy();
        } else if (shortcutPressed(shortcuts::Action::CreatorDropToFloor)) {
            dropToFloor();
        } else if (shortcutPressed(shortcuts::Action::CreatorToCenter)) {
            toCenter();
        } else if (shortcutPressed(shortcuts::Action::CreatorArray)) {
            cs.openArray = true;
        } else if (shortcutPressed(shortcuts::Action::CreatorIsolate)) {
            isolateToggle();
        } else if (shortcutPressed(shortcuts::Action::CreatorAddCube)) {
            addPrimitive(PrimitiveKind::Cube, tr("Cube"));
        } else if (shortcutPressed(shortcuts::Action::CreatorAddSphere)) {
            addPrimitive(PrimitiveKind::Sphere, tr("Sphere"));
        } else if (shortcutPressed(shortcuts::Action::CreatorAddLight)) {
            addLight(LightKind::Point);
        }
    }
    if (cs.openArray) {
        ImGui::OpenPopup("##creatorArray");
        cs.openArray = false;
    }
    if (ImGui::BeginPopup("##creatorArray")) {
        ImGui::TextColored(ui::kAccent, "%s", tr("Row of copies"));
        ImGui::SetNextItemWidth(ui::px(160.0f));
        ImGui::SliderInt(tr("Copies"), &cs.arrayCount, 1, 32);
        float offset[3] = {cs.arrayOffset.x, cs.arrayOffset.y, cs.arrayOffset.z};
        ImGui::SetNextItemWidth(ui::px(220.0f));
        if (ImGui::DragFloat3(tr("Step"), offset, 0.01f, -10.0f, 10.0f, "%.2f")) {
            cs.arrayOffset = Vec3{offset[0], offset[1], offset[2]};
        }
        if (ImGui::Button(tr("Make the copies"))) {
            makeArray();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::End();
}

void setCreatorWorkspace(int workspace) {
    creatorLayout().workspace = std::clamp(workspace, 0, 1);
}

bool App::creatorUnsaved() const {
    return creator_ != nullptr && creator_->dirty;
}

std::string App::creatorDocJson() const {
    return creator_ ? docToJson(creator_->doc) : std::string();
}

void App::restoreCreatorDoc(const SceneDoc& doc) {
    openCreator();
    loadInto(*creator_, doc, nullptr, std::filesystem::path());
    creator_->dirty = true;
}

void App::shutdownCreator() {
    if (creator_) {
        creator_->pending.reset();
        creator_->shown.reset();
        creator_->target.destroy();
        creator_.reset();
    }
}

}
