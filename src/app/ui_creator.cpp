#include "app/app.hpp"
#include "app/creator.hpp"
#include "app/graph_canvas.hpp"
#include "app/shortcut_keys.hpp"
#include "app/ui_common.hpp"

#include "audio/audio_features.hpp"
#include "core/graph_clipboard.hpp"
#include "core/log.hpp"
#include "platform/platform.hpp"
#include "scene3d/builtin_docs.hpp"
#include "scene3d/geometry_graph.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cfloat>
#include <cstdio>
#include <cmath>
#include <cstring>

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
    std::strncpy(buffer, value.c_str(), sizeof(buffer) - 1);
    buffer[sizeof(buffer) - 1] = 0;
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
    return ImGui::ColorEdit3(label, color.data(), ImGuiColorEditFlags_NoInputs);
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

AssetFolders assetFolders() {
    return AssetFolders{pathFromUtf8(modelDirectory()), pathFromUtf8(texturesDirectory())};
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
    if (stem.size() > 64) {
        stem.resize(64);
    }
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
    constexpr int kObjectTargets = 10;
    constexpr BindTarget objectTargets[kObjectTargets] = {BindTarget::Scale, BindTarget::Emissive, BindTarget::Twist, BindTarget::Lift, BindTarget::Hue, BindTarget::Roughness, BindTarget::UvX, BindTarget::UvY, BindTarget::Inflate, BindTarget::Ripple};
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
            changed |= ImGui::DragFloat("##speed", &a.speed, 0.005f, -8.0f, 8.0f, tr("Speed %.2f turns/s"));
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
        const char* kinds[7];
        for (int k = 0; k < 7; ++k) {
            kinds[k] = tr(primitiveLabel(static_cast<PrimitiveKind>(k)));
        }
        int kind = std::clamp(static_cast<int>(n.primitive), 0, 6);
        if (comboList(tr("Shape"), kind, kinds, 7)) {
            n.primitive = static_cast<PrimitiveKind>(kind);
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
    if (now - state.pasteCheck > 0.5) {
        state.pasteCheck = now;
        const char* clip = ImGui::GetClipboardText();
        state.pasteReady = clip && fragmentKind(clip) == "geometry";
    }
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
    ImGui::SameLine();
    if (result->ok) {
        ImGui::TextDisabled("%zu / %zu  -  %.1f ms", graph.nodes.size(), kGeoMaxNodes, result->milliseconds);
    } else {
        ImGui::TextDisabled("%zu / %zu", graph.nodes.size(), kGeoMaxNodes);
    }
    ImGui::SameLine();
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
        state.canvas.nodes = {static_cast<int>(graph.nodes.size()) - 1};
        state.canvas.comments.clear();
        changed = true;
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
    if (o.kind != PrimitiveKind::Model && ui::collapsingHeader(tr("Material"), ImGuiTreeNodeFlags_DefaultOpen)) {
        DocMaterial& m = o.material;
        const int graphIndex = o.kind == PrimitiveKind::Graph ? docGraphIndex(cs.doc, o.graph) : -1;
        const bool graphMaterial = graphIndex >= 0 && evaluateGeometryGraphCached(cs.doc.graphs[static_cast<size_t>(graphIndex)])->hasMaterial;
        if (graphMaterial) {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled("%s", tr("The Material node of the graph replaces these values."));
            ImGui::PopTextWrapPos();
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
        if (!graphMaterial) {
            changed |= ui::sliderFloat(tr("Opacity"), &m.opacity, 0.0f, 1.0f, "%.2f");
            ImGui::SetItemTooltip("%s", tr("Below 1 the object is drawn translucent, after the solid objects and sorted by distance. Two translucent objects that cut through each other can show in the wrong order."));
        }
    }
    if (ui::collapsingHeader(tr("Animation"), ImGuiTreeNodeFlags_DefaultOpen)) {
        changed |= animationEditor(o.animations);
    }
    if (ui::collapsingHeader(tr("Audio"), ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("Sound moves this object: size, glow, twist and lift, and also colour, roughness, texture shift, inflate and ripple. Four rows at most."));
        ImGui::PopTextWrapPos();
        changed |= bindingEditor(o.bindings, false, false);
    }
    return changed;
}

bool lightInspector(DocLight& l) {
    bool changed = false;
    const char* types[] = {tr("Directional"), tr("Point")};
    changed |= inputString(tr("Name"), l.name, kDocMaxNameBytes);
    int type = l.point ? 1 : 0;
    if (comboList(tr("Type"), type, types, 2)) {
        l.point = type == 1;
        changed = true;
    }
    changed |= dragVec3(l.point ? tr("Position") : tr("Direction (towards the light)"), l.position, 0.02f, -500.0f, 500.0f);
    changed |= colorEdit(tr("Color"), l.color);
    changed |= ImGui::DragFloat(tr("Intensity"), &l.intensity, 0.05f, 0.0f, 100.0f, "%.2f");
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
                        docCameraAt(doc, added).name = name.substr(0, kDocMaxNameBytes);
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
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", tr("The sky lights the scene and is reflected by shiny objects. It is not drawn as the background."));
        ImGui::PopTextWrapPos();
    }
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

}

void openGeometryCanvas(bool open) {
    geoCanvasUi().open = open;
}

CreatorState::CreatorState() : source(AssetFolders{pathFromUtf8(modelDirectory()), pathFromUtf8(texturesDirectory())}) {
    doc = makeDefaultDoc();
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
        loadInto(cs, makeDefaultDoc(), nullptr, std::filesystem::path());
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
        toast(tr("The scene could not be saved"));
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
    const std::string title = std::string(tr("Clip Creator")) + (cs.dirty ? " *" : "") + "###creator";
    if (!ui::beginTool(title.c_str(), &creatorOpen_, ImGuiWindowFlags_NoDocking)) {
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

    if (ImGui::Button(tr("New"))) {
        request(CreatorAction::New, -1);
    }
    ImGui::SameLine();
    if (ImGui::Button(tr("Open"))) {
        cs.packs = listPackAssets();
        cs.models = listModelAssets();
        cs.textures = listTextureAssets();
        ImGui::OpenPopup("creatorOpen");
    }
    if (ImGui::BeginPopup("creatorOpen")) {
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
        ImGui::EndPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button(tr("Save"))) {
        creatorSave(false, false);
    }
    ImGui::SetItemTooltip("%s", tr("Saves the scene as a .nyxclip file in the clips folder"));
    ImGui::SameLine();
    if (ImGui::Button(tr("Save copy"))) {
        creatorSave(true, false);
    }
    ImGui::SameLine();
    if (ui::accentButton(tr("Use as clip"), true)) {
        creatorSave(false, true);
    }
    ImGui::SetItemTooltip("%s", tr("Saves the scene and puts it into the selected cell of the deck"));
    ImGui::SameLine();
    ImGui::BeginDisabled(cs.undo.empty());
    if (ImGui::Button(tr("Undo"))) {
        cs.redo.push_back(cs.doc);
        cs.doc = cs.undo.back();
        cs.undo.pop_back();
        markChanged(cs);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(cs.redo.empty());
    if (ImGui::Button(tr("Redo"))) {
        cs.undo.push_back(cs.doc);
        cs.doc = cs.redo.back();
        cs.redo.pop_back();
        markChanged(cs);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::TextDisabled("%s", cs.file.empty() ? tr("not saved yet") : pathToUtf8(cs.file.filename()).c_str());
    if (!cs.status.empty() && ImGui::GetTime() < cs.statusUntil) {
        ImGui::SameLine();
        ImGui::TextColored(ui::kAccent, "%s", cs.status.c_str());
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
    ImGui::Separator();

    const SceneDoc before = cs.doc;
    bool changed = false;
    const auto snapshot = [&]() { pushUndo(cs, cs.doc); };

    if (ImGui::BeginTable("creatorLayout", 3, ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_NoSavedSettings)) {
        ImGui::TableSetupColumn("list", ImGuiTableColumnFlags_WidthFixed, 230.0f);
        ImGui::TableSetupColumn("view", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("inspector", ImGuiTableColumnFlags_WidthFixed, 340.0f);
        ImGui::TableNextRow();

        ImGui::TableSetColumnIndex(0);
        ImGui::BeginChild("creatorList", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
        if (ImGui::Selectable(tr("Scene, camera and sky"), cs.selectKind == CreatorSelect::Scene)) {
            cs.selectKind = CreatorSelect::Scene;
        }
        ui::sectionHeader(tr("Objects"));
        const std::vector<int> listOrder = docObjectOrder(cs.doc);
        for (const int i : listOrder) {
            const DocObject& o = cs.doc.objects[static_cast<size_t>(i)];
            const int depth = docObjectDepth(cs.doc, i);
            ImGui::PushID(i);
            if (depth > 0) {
                ImGui::Indent(14.0f * static_cast<float>(depth));
            }
            const std::string label = o.name + (o.visible ? "" : std::string("  (") + tr("hidden") + ")");
            if (ImGui::Selectable(label.c_str(), cs.selectKind == CreatorSelect::Object && cs.selectIndex == i)) {
                cs.selectKind = CreatorSelect::Object;
                cs.selectIndex = i;
            }
            if (depth > 0) {
                ImGui::Unindent(14.0f * static_cast<float>(depth));
            }
            ImGui::PopID();
        }
        ui::sectionHeader(tr("Lights"));
        for (int i = 0; i < static_cast<int>(cs.doc.lights.size()); ++i) {
            ImGui::PushID(1000 + i);
            if (ImGui::Selectable(cs.doc.lights[static_cast<size_t>(i)].name.c_str(), cs.selectKind == CreatorSelect::Light && cs.selectIndex == i)) {
                cs.selectKind = CreatorSelect::Light;
                cs.selectIndex = i;
            }
            ImGui::PopID();
        }
        ImGui::Spacing();
        ImGui::Separator();
        if (ImGui::Button(tr("Add object"), ImVec2(-FLT_MIN, 0.0f))) {
            ImGui::OpenPopup("creatorAddObject");
        }
        if (ImGui::BeginPopup("creatorAddObject")) {
            const char* labels[] = {tr("Sphere"), tr("Cube"), tr("Cylinder"), tr("Cone"), tr("Plane"), tr("Torus"), tr("Torus Knot")};
            for (int k = 0; k < 7; ++k) {
                if (ImGui::MenuItem(labels[k]) && cs.doc.objects.size() < kDocMaxObjects) {
                    snapshot();
                    DocObject object = makeDefaultObject(static_cast<PrimitiveKind>(k));
                    object.id = docNewObjectId(cs.doc);
                    object.name = labels[k];
                    cs.doc.objects.push_back(object);
                    cs.selectKind = CreatorSelect::Object;
                    cs.selectIndex = static_cast<int>(cs.doc.objects.size()) - 1;
                    markChanged(cs);
                }
            }
            ImGui::Separator();
            if (ImGui::MenuItem(tr("Geometry graph")) && cs.doc.objects.size() < kDocMaxObjects) {
                snapshot();
                if (cs.doc.graphs.empty()) {
                    docAddGraph(cs.doc, makeDefaultGeometryGraph());
                }
                DocObject object = makeDefaultObject(PrimitiveKind::Graph);
                object.id = docNewObjectId(cs.doc);
                object.name = tr("Geometry graph");
                object.graph = cs.doc.graphs.empty() ? std::string() : cs.doc.graphs[0].name;
                cs.doc.objects.push_back(object);
                cs.selectKind = CreatorSelect::Object;
                cs.selectIndex = static_cast<int>(cs.doc.objects.size()) - 1;
                markChanged(cs);
            }
            if (ImGui::BeginMenu(tr("Model from the library"))) {
                bool any = false;
                for (const AssetFile& asset : cs.models) {
                    if (!isModelAssetName(asset.name)) {
                        continue;
                    }
                    any = true;
                    if (ImGui::MenuItem(asset.name.c_str()) && cs.doc.objects.size() < kDocMaxObjects) {
                        snapshot();
                        DocObject object = makeDefaultObject(PrimitiveKind::Model);
                        object.id = docNewObjectId(cs.doc);
                        object.model = asset.name;
                        object.name = pathToUtf8(pathFromUtf8(asset.name).stem());
                        cs.doc.objects.push_back(object);
                        cs.selectKind = CreatorSelect::Object;
                        cs.selectIndex = static_cast<int>(cs.doc.objects.size()) - 1;
                        markChanged(cs);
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
            ImGui::EndPopup();
        }
        if (ImGui::Button(tr("Add light"), ImVec2(-FLT_MIN, 0.0f))) {
            ImGui::OpenPopup("creatorAddLight");
        }
        if (ImGui::BeginPopup("creatorAddLight")) {
            const bool full = cs.doc.lights.size() >= kDocMaxLights;
            if (ImGui::MenuItem(tr("Directional light"), nullptr, false, !full)) {
                snapshot();
                cs.doc.lights.push_back(makeDefaultLight(false));
                cs.selectKind = CreatorSelect::Light;
                cs.selectIndex = static_cast<int>(cs.doc.lights.size()) - 1;
                markChanged(cs);
            }
            if (ImGui::MenuItem(tr("Point light"), nullptr, false, !full)) {
                snapshot();
                cs.doc.lights.push_back(makeDefaultLight(true));
                cs.selectKind = CreatorSelect::Light;
                cs.selectIndex = static_cast<int>(cs.doc.lights.size()) - 1;
                markChanged(cs);
            }
            if (full) {
                ImGui::TextDisabled("%s", tr("At most 4 lights"));
            }
            ImGui::EndPopup();
        }
        const bool haveSelection = cs.selectKind != CreatorSelect::Scene;
        ImGui::BeginDisabled(!haveSelection);
        const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
        if (ImGui::Button(tr("Duplicate"), ImVec2(half, 0.0f)) && haveSelection) {
            if (cs.selectKind == CreatorSelect::Object && cs.doc.objects.size() < kDocMaxObjects) {
                snapshot();
                DocObject copy = cs.doc.objects[static_cast<size_t>(cs.selectIndex)];
                copy.id = docNewObjectId(cs.doc);
                copy.name += " 2";
                cs.doc.objects.insert(cs.doc.objects.begin() + cs.selectIndex + 1, copy);
                ++cs.selectIndex;
                markChanged(cs);
            } else if (cs.selectKind == CreatorSelect::Light && cs.doc.lights.size() < kDocMaxLights) {
                snapshot();
                DocLight copy = cs.doc.lights[static_cast<size_t>(cs.selectIndex)];
                copy.name += " 2";
                cs.doc.lights.insert(cs.doc.lights.begin() + cs.selectIndex + 1, copy);
                ++cs.selectIndex;
                markChanged(cs);
            }
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Delete"), ImVec2(half, 0.0f)) && haveSelection) {
            snapshot();
            if (cs.selectKind == CreatorSelect::Object) {
                docRemoveObject(cs.doc, cs.selectIndex);
            } else {
                cs.doc.lights.erase(cs.doc.lights.begin() + cs.selectIndex);
            }
            markChanged(cs);
        }
        const std::vector<int> moveOrder = docObjectOrder(cs.doc);
        const auto shownAt = std::find(moveOrder.begin(), moveOrder.end(), cs.selectIndex);
        const int shownPos = shownAt == moveOrder.end() ? -1 : static_cast<int>(shownAt - moveOrder.begin());
        if (ImGui::Button(tr("Move up"), ImVec2(half, 0.0f)) && cs.selectKind == CreatorSelect::Object && shownPos > 0) {
            snapshot();
            const int other = moveOrder[static_cast<size_t>(shownPos - 1)];
            std::swap(cs.doc.objects[static_cast<size_t>(cs.selectIndex)], cs.doc.objects[static_cast<size_t>(other)]);
            cs.selectIndex = other;
            markChanged(cs);
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Move down"), ImVec2(half, 0.0f)) && cs.selectKind == CreatorSelect::Object && shownPos >= 0 && shownPos + 1 < static_cast<int>(moveOrder.size())) {
            snapshot();
            const int other = moveOrder[static_cast<size_t>(shownPos + 1)];
            std::swap(cs.doc.objects[static_cast<size_t>(cs.selectIndex)], cs.doc.objects[static_cast<size_t>(other)]);
            cs.selectIndex = other;
            markChanged(cs);
        }
        ImGui::EndDisabled();
        ImGui::EndChild();

        ImGui::TableSetColumnIndex(1);
        ImGui::BeginChild("creatorView", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
        const float availW = ImGui::GetContentRegionAvail().x;
        const float imageW = std::max(availW, 64.0f);
        const ImVec2 imageSize(imageW, imageW * 9.0f / 16.0f);
        ScenePlayer* shown = cs.shown.get();
        if (shown != nullptr && shown->state() == SceneState::Ready && engine_.sceneRenderer().ready()) {
            AudioFeatures audio = cs.simulateAudio ? virtualAudio(cs.time * 2.0, cs.time) : engine_.audio();
            SceneFrame frame;
            frame.time = static_cast<float>(cs.time);
            frame.setAudio(audio, cs.simulateAudio ? cs.time * 2.0 : engine_.beat());
            frame.materialBindings = engine_.sceneMaterialBindings();
            frame.cameraMoves = engine_.sceneCameraMoves();
            frame.editor = true;
            frame.editorCamera = cs.freeCamera;
            frame.editYaw = cs.yaw;
            frame.editPitch = cs.pitch;
            frame.editDistance = cs.distance;
            const Layer& layer = engine_.comp.layers[static_cast<size_t>(std::clamp(selectedLayer_, 0, kLayerCount - 1))];
            frame.colorA = layer.colorA;
            frame.colorB = layer.colorB;
            frame.rainbow = layer.rainbow;
            engine_.sceneRenderer().draw(*shown, frame, cs.target);
        }
        const ImVec2 imagePos = ImGui::GetCursorScreenPos();
        ImGui::InvisibleButton("creatorPreview", imageSize);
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
        if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0.0f) && cs.freeCamera) {
            const ImVec2 delta = ImGui::GetIO().MouseDelta;
            cs.yaw -= delta.x * 0.01f;
            cs.pitch = std::clamp(cs.pitch + delta.y * 0.01f, -1.45f, 1.45f);
        }
        if (ImGui::IsItemHovered() && cs.freeCamera) {
            const float wheel = ImGui::GetIO().MouseWheel;
            if (wheel != 0.0f) {
                cs.distance = std::clamp(cs.distance * std::exp(-wheel * 0.1f), 0.05f, 20.0f);
            }
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", cs.freeCamera ? tr("Drag: orbit, mouse wheel: zoom") : tr("Playing with the camera of the scene. Switch on Free camera to look around."));
        }
        if (cs.shown == nullptr || cs.shown->state() != SceneState::Ready) {
            const char* text = cs.buildError.empty() ? tr("Building the preview...") : tr("The scene cannot be shown");
            const ImVec2 size = ImGui::CalcTextSize(text);
            ImGui::GetWindowDrawList()->AddText(ImVec2(imagePos.x + (imageSize.x - size.x) * 0.5f, imagePos.y + (imageSize.y - size.y) * 0.5f), IM_COL32(190, 190, 195, 255), text);
        }
        if (ImGui::Button(cs.playing ? tr("Pause") : tr("Play"))) {
            cs.playing = !cs.playing;
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Restart"))) {
            cs.time = 0.0;
        }
        ImGui::SameLine();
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

        ImGui::TableSetColumnIndex(2);
        ImGui::BeginChild("creatorInspector", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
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
        ImGui::EndTable();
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
        }
    }
    ImGui::End();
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
