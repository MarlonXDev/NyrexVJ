#include "app/ui_scene_look.hpp"

#include "app/app.hpp"
#include "app/color_tools.hpp"
#include "app/ui_common.hpp"
#include "core/text_font.hpp"
#include "core/utf.hpp"
#include "render/clip_library.hpp"
#include "render/scene_targets.hpp"

#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace nvj {

namespace {

constexpr int kSampleSteps[] = {0, 2, 4, 8};

const char* samplesLabel(int samples) {
    switch (clampSamples(samples)) {
    case 2:
        return "2x";
    case 4:
        return "4x";
    case 8:
        return "8x";
    default:
        return tr("Off");
    }
}

bool samplesItems(int& samples) {
    bool changed = false;
    for (const int step : kSampleSteps) {
        if (step <= sceneSampleLimit() && ImGui::Selectable(samplesLabel(step), samples == step)) {
            samples = step;
            changed = true;
        }
    }
    return changed;
}

const char* effectsLabel(SceneEffects effects) {
    switch (effects) {
    case SceneEffects::Full:
        return tr("Full quality");
    case SceneEffects::Reduced:
        return tr("Reduced");
    case SceneEffects::Off:
        return tr("Off");
    default:
        return tr("Automatic");
    }
}

std::string lowered(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

bool choice(const char* label, const char* id, int& index, const char* const* items, int count) {
    bool changed = false;
    if (ui::beginCombo(trId(label, id), items[std::clamp(index, 0, count - 1)])) {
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

bool clipItems(DocPicture& picture) {
    static char filter[64] = "";
    if (ImGui::IsWindowAppearing()) {
        filter[0] = 0;
    }
    bool changed = false;
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputTextWithHint("##pictureClip", tr("Search a clip"), filter, sizeof(filter));
    const std::string needle = lowered(filter);
    bool any = false;
    for (const ClipDef& def : clipLibrary()) {
        const bool scene = def.kind == ClipKind::BuiltinScene || def.kind == ClipKind::ModelFile || def.kind == ClipKind::ScenePack;
        if (scene || def.isClipList() || def.isAudio() || (!needle.empty() && lowered(def.name).find(needle) == std::string::npos)) {
            continue;
        }
        any = true;
        const bool current = picture.kind == PictureKind::Clip && picture.clip == def.name;
        if (ImGui::Selectable(def.name.c_str(), current)) {
            picture.kind = PictureKind::Clip;
            picture.clip = def.name;
            changed = true;
        }
    }
    if (!any) {
        ImGui::TextDisabled("%s", tr("No clip matches"));
    }
    return changed;
}

bool slider(const char* label, const char* id, float& value, float low, float high) {
    return ImGui::SliderFloat(trId(label, id), &value, low, high, "%.2f", ImGuiSliderFlags_AlwaysClamp);
}

}

namespace sceneui {

bool lookSections(SceneDoc& doc) {
    bool changed = false;
    SceneLook& look = doc.look;
    if (ui::collapsingHeader(tr("Look"), ImGuiTreeNodeFlags_DefaultOpen)) {
        if (ui::beginCombo(trId("Smooth edges", "docAntialias"), samplesLabel(look.antialias))) {
            changed |= samplesItems(look.antialias);
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Smooths the edges of all objects in this scene. A higher step looks better and costs more graphics time and memory."));
        changed |= ImGui::Checkbox(trId("Glow", "docGlow"), &look.glow.enabled);
        ImGui::SetItemTooltip("%s", tr("Bright places shine over their edges. Raise the glow strength of a material above 1 to make an object shine."));
        ImGui::BeginDisabled(!look.glow.enabled);
        changed |= slider("Strength", "docGlowStrength", look.glow.strength, 0.0f, kGlowMaxStrength);
        changed |= slider("Threshold", "docGlowThreshold", look.glow.threshold, 0.0f, kGlowMaxThreshold);
        ImGui::SetItemTooltip("%s", tr("Only light above this value glows. 1 leaves everything out that is not brighter than a lit white surface."));
        changed |= slider("Radius", "docGlowRadius", look.glow.radius, 0.0f, 1.0f);
        ImGui::EndDisabled();
        ui::sectionHeader(tr("Shadows"));
        bool shadows = false;
        for (const DocLight& light : doc.lights) {
            shadows = shadows || (light.shadow && light.kind != LightKind::Point);
        }
        ImGui::BeginDisabled(!shadows);
        char size[24];
        std::snprintf(size, sizeof(size), "%d", look.shadow.size);
        if (ui::beginCombo(trId("Resolution", "docShadowSize"), size)) {
            for (int step = kShadowMinSize; step <= kShadowMaxSize; step *= 2) {
                std::snprintf(size, sizeof(size), "%d", step);
                if (ImGui::Selectable(size, look.shadow.size == step)) {
                    look.shadow.size = step;
                    changed = true;
                }
            }
            ImGui::EndCombo();
        }
        changed |= slider("Softness", "docShadowSoftness", look.shadow.softness, 0.0f, 1.0f);
        ImGui::EndDisabled();
    }
    if (ui::collapsingHeader(tr("Fog"), ImGuiTreeNodeFlags_DefaultOpen)) {
        changed |= ImGui::Checkbox(trId("Fog", "docFog"), &look.fog.enabled);
        ImGui::BeginDisabled(!look.fog.enabled);
        changed |= colortools::edit3(trId("Color", "docFogColor"), look.fog.color.data(), ImGuiColorEditFlags_NoInputs);
        changed |= slider("Density", "docFogDensity", look.fog.density, 0.0f, kFogMaxDensity);
        changed |= slider("Start", "docFogStart", look.fog.start, 0.0f, 4.0f);
        ImGui::SetItemTooltip("%s", tr("How far from the camera the fog begins. 1 is half the size of the scene."));
        changed |= slider("Height", "docFogHeight", look.fog.height, 0.0f, 4.0f);
        ImGui::SetItemTooltip("%s", tr("0 fills everything. Above 0 the fog lies on the ground and gets thinner upwards."));
        ImGui::EndDisabled();
    }
    return changed;
}

bool skySwitch(SceneDoc& doc) {
    ImGui::BeginDisabled(doc.background.transparent);
    const bool changed = ImGui::Checkbox(trId("Sky as background", "docSky"), &doc.look.sky);
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("%s", tr("Draws the sky behind the objects instead of the background color. Needs a background that is not transparent."));
    return changed;
}

bool pictureEditor(DocPicture& picture, const char* problem) {
    bool changed = false;
    const char* shown = picture.kind == PictureKind::None ? tr("None") : (picture.kind == PictureKind::Below ? tr("Layers below") : picture.clip.c_str());
    if (ui::beginCombo(trId("Picture", "docPicture"), shown, ImGuiComboFlags_HeightLarge)) {
        for (const PictureKind kind : {PictureKind::None, PictureKind::Below}) {
            if (ImGui::Selectable(kind == PictureKind::None ? tr("None") : tr("Layers below"), picture.kind == kind)) {
                picture.kind = kind;
                picture.clip.clear();
                changed = true;
            }
        }
        ImGui::Separator();
        changed |= clipItems(picture);
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("%s", tr("Shows a video, a live input or the layers below on this object, so an LED wall in the scene plays the show. Up to four different pictures per scene."));
    if (picture.kind == PictureKind::None) {
        return changed;
    }
    const char* uses[] = {tr("LED wall"), tr("Color"), tr("Both")};
    int use = picture.use == PictureUse::Light ? 0 : (picture.use == PictureUse::Color ? 1 : 2);
    if (choice("Shown as", "docPictureUse", use, uses, 3)) {
        picture.use = use == 0 ? PictureUse::Light : (use == 1 ? PictureUse::Color : PictureUse::Both);
        changed = true;
    }
    ImGui::SetItemTooltip("%s", tr("LED wall shines by itself. Color is the color of the object and needs light. Both does the two together."));
    const char* fits[] = {tr("Stretch"), tr("Fit"), tr("Fill")};
    int fit = static_cast<int>(picture.fit);
    if (choice("Fit mode", "docPictureFit", fit, fits, kPictureFitCount)) {
        picture.fit = static_cast<PictureFit>(fit);
        changed = true;
    }
    if (picture.use != PictureUse::Color) {
        changed |= slider("Brightness", "docPictureLight", picture.light, 0.0f, 4.0f);
    }
    changed |= ImGui::Checkbox(trId("Mirror left/right", "docPictureMirror"), &picture.mirror);
    ImGui::SameLine();
    changed |= ImGui::Checkbox(trId("Mirror up/down", "docPictureUpside"), &picture.upsideDown);
    ImGui::PushTextWrapPos(0.0f);
    if (problem != nullptr) {
        ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s", trMessage(problem).c_str());
    } else if (picture.kind == PictureKind::Below) {
        ImGui::TextDisabled("%s", tr("A test pattern stands in for the layers below here."));
    }
    ImGui::PopTextWrapPos();
    return changed;
}

bool textEditor(DocText& text) {
    static std::vector<text::FontEntry> fonts;
    bool changed = false;
    char buffer[kText3dMaxBytes + 1];
    utf::copyTo(buffer, text.text);
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::InputTextMultiline("##text3d", buffer, sizeof(buffer), ImVec2(-FLT_MIN, ImGui::GetTextLineHeight() * 3.5f))) {
        text.text = buffer;
        changed = true;
    }
    ImGui::SetItemTooltip("%s\n%s", tr("Up to 256 letters. The live values of text clips work here too: {time}, {seconds}, {date}, {bpm}, {beat}, {bar}, {timecode}, {title}, {countdown 22:00}, {subtitle name.srt} and {web https://address}."), tr("From the line-up: {dj}, {djtime}, {next} and {nexttime}. {title} is the song that plays."));
    Text3dStyle& style = text.style;
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ui::beginCombo("##docTextFont", style.font.c_str())) {
        if (ImGui::IsWindowAppearing()) {
            fonts = text::availableFonts();
        }
        for (const text::FontEntry& font : fonts) {
            const std::string label = font.user ? font.name + "  (" + tr("your font") + ")" : font.name;
            if (ImGui::Selectable(label.c_str(), font.name == style.font)) {
                style.font = font.name;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("%s", tr("Font. Put .ttf, .otf or .ttc files into the fonts folder to use your own fonts."));
    changed |= slider("Depth", "docTextDepth", style.depth, 0.0f, 2.0f);
    changed |= ImGui::SliderFloat(trId("Bevel", "docTextBevel"), &style.bevel, 0.0f, kText3dMaxBevel, "%.3f", ImGuiSliderFlags_AlwaysClamp);
    const char* sides[] = {tr("Left"), tr("Center"), tr("Right")};
    int align = static_cast<int>(style.align);
    if (choice("Horizontal alignment", "docTextAlign", align, sides, kTextAlignCount)) {
        style.align = static_cast<TextAlign>(align);
        changed = true;
    }
    changed |= slider("Line spacing", "docTextLines", style.lineSpacing, 0.5f, 3.0f);
    changed |= slider("Letter spacing", "docTextSpacing", style.spacing, -0.3f, 1.0f);
    return changed;
}

std::string layerControlLabel(const SceneLayerControl& control) {
    const std::string label = control.label;
    const size_t split = label.find('/');
    if (split == std::string::npos) {
        return tr(control.label);
    }
    return std::string(tr(label.substr(0, split).c_str())) + ": " + tr(label.substr(split + 1).c_str());
}

void layerLook(SceneLayerLook& look) {
    for (const SceneLayerControl& control : sceneLayerControls()) {
        ui::sliderFloat((layerControlLabel(control) + "###" + control.key).c_str(), &(look.*control.value), control.low, control.high, "%.2f");
        ImGui::SetItemTooltip("%s", tr("Works on top of the look of the scene. Light, sky, light beam and fog height at 1 and the other values at 0 leave the scene as it is. MIDI, OSC, DMX and the timeline can move these."));
    }
}

}

void App::drawSceneQualitySettings() {
    SceneEffects effects = SceneEffects::Automatic;
    sceneEffectsFromKey(settings_.sceneEffects.c_str(), effects);
    if (ui::beginCombo(trId("3D effects", "optSceneEffects"), effectsLabel(effects))) {
        for (int i = 0; i < kSceneEffectsCount; ++i) {
            const SceneEffects option = static_cast<SceneEffects>(i);
            if (ImGui::Selectable(effectsLabel(option), option == effects)) {
                settings_.sceneEffects = sceneEffectsKey(option);
                saveSettings(settings_);
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("%s", tr("Smooth edges, shadows, light beams and glow of 3D scenes. Automatic lowers them in small steps only while a frame takes longer than the budget, before the layer resolution is touched. Off draws 3D scenes without them."));
    if (effects == SceneEffects::Automatic && engine_.sceneEffectsStep() > 0) {
        ImGui::TextDisabled(tr("3D effects are lowered by %d of %d steps"), engine_.sceneEffectsStep(), kSceneQualityLevels - 1);
    }
    const char* chosen = settings_.sceneAntialias < 0 ? tr("As set in the scene") : samplesLabel(settings_.sceneAntialias);
    if (ui::beginCombo(trId("Smooth 3D edges", "optSceneAntialias"), chosen)) {
        if (ImGui::Selectable(tr("As set in the scene"), settings_.sceneAntialias < 0)) {
            settings_.sceneAntialias = -1;
            saveSettings(settings_);
        }
        if (samplesItems(settings_.sceneAntialias)) {
            saveSettings(settings_);
        }
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("%s", tr("Smooths the edges of every 3D clip, also of models and of the scenes that come with the program."));
}

}
