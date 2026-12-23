#include "app/app.hpp"
#include "core/log.hpp"
#include <filesystem>
#include <fstream>
#include "nyrexvj_build_info.h"
#include "control/mcp_bundle.hpp"

#include "app/shortcut_keys.hpp"
#include "app/ui_common.hpp"
#include "app/ui_scene_look.hpp"
#include "app/ui_targets.hpp"
#include "control/api_security.hpp"
#include "core/exposure.hpp"
#include "core/i18n.hpp"
#include "core/text_search.hpp"
#include "core/transform_control.hpp"
#include "core/utf.hpp"
#include "platform/platform.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cfloat>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

namespace {

const ImVec4 kGood(0.45f, 0.85f, 0.45f, 1.0f);
const ImVec4 kBad(1.0f, 0.45f, 0.35f, 1.0f);

bool isGlobalItem(ControlItem item) {
    return item == ControlItem::DeckSelect || item == ControlItem::DeckNext || item == ControlItem::DeckPrevious || item == ControlItem::ColumnTrigger || item == ControlItem::Macro || item == ControlItem::Crossfader || item == ControlItem::CrossfaderToA || item == ControlItem::CrossfaderToB;
}

const char* audioFxParamName(AudioFxParam param) {
    switch (param) {
    case AudioFxParam::Bypass:
        return tr("Bypass");
    case AudioFxParam::CompressorEnabled:
        return tr("Compressor");
    case AudioFxParam::CompressorThreshold:
        return tr("Threshold");
    case AudioFxParam::CompressorRatio:
        return tr("Ratio");
    case AudioFxParam::CompressorAttack:
        return tr("Attack time");
    case AudioFxParam::CompressorRelease:
        return tr("Release time");
    case AudioFxParam::CompressorKnee:
        return tr("Knee");
    case AudioFxParam::CompressorMakeup:
        return tr("Makeup");
    case AudioFxParam::CompressorMix:
        return tr("Dry/Wet");
    case AudioFxParam::DelayEnabled:
        return tr("Delay");
    case AudioFxParam::DelayTime:
        return tr("Time");
    case AudioFxParam::DelayFeedback:
        return tr("Feedback");
    case AudioFxParam::DelayTone:
        return tr("Tone");
    case AudioFxParam::DelayPingPong:
        return tr("Ping-pong");
    case AudioFxParam::DelayMix:
        return tr("Dry/Wet");
    case AudioFxParam::ReverbEnabled:
        return tr("Reverb");
    case AudioFxParam::ReverbSize:
        return tr("Size");
    case AudioFxParam::ReverbDamping:
        return tr("Damping");
    case AudioFxParam::ReverbPreDelay:
        return tr("Pre-delay");
    case AudioFxParam::ReverbMix:
        return tr("Dry/Wet");
    default:
        return "";
    }
}

const char* audioFxEffectName(AudioFxParam param) {
    switch (param) {
    case AudioFxParam::CompressorEnabled:
    case AudioFxParam::CompressorThreshold:
    case AudioFxParam::CompressorRatio:
    case AudioFxParam::CompressorAttack:
    case AudioFxParam::CompressorRelease:
    case AudioFxParam::CompressorKnee:
    case AudioFxParam::CompressorMakeup:
    case AudioFxParam::CompressorMix:
        return tr("Compressor");
    case AudioFxParam::DelayEnabled:
    case AudioFxParam::DelayTime:
    case AudioFxParam::DelayFeedback:
    case AudioFxParam::DelayTone:
    case AudioFxParam::DelayPingPong:
    case AudioFxParam::DelayMix:
        return tr("Delay");
    case AudioFxParam::ReverbEnabled:
    case AudioFxParam::ReverbSize:
    case AudioFxParam::ReverbDamping:
    case AudioFxParam::ReverbPreDelay:
    case AudioFxParam::ReverbMix:
        return tr("Reverb");
    default:
        return "";
    }
}

std::string audioFxItemName(const ControlTarget& target) {
    const AudioFxParam param = static_cast<AudioFxParam>(target.param);
    std::string text = tr("Effects");
    const char* effect = audioFxEffectName(param);
    if (effect[0] != '\0') {
        text += std::string(" / ") + effect;
    }
    const bool isSwitch = param == AudioFxParam::CompressorEnabled || param == AudioFxParam::DelayEnabled || param == AudioFxParam::ReverbEnabled;
    text += isSwitch ? std::string(" / ") + tr("Enable") : std::string(" / ") + audioFxParamName(param);
    return text;
}

std::string itemName(const ControlTarget& target) {
    switch (target.item) {
    case ControlItem::Level:
        return tr("Level");
    case ControlItem::Blackout:
        return tr("Blackout");
    case ControlItem::Bpm:
        return "BPM";
    case ControlItem::Tap:
        return tr("Tap tempo");
    case ControlItem::Resync:
        return tr("Resync");
    case ControlItem::Hue:
        return tr("Hue");
    case ControlItem::Saturation:
        return tr("Saturation");
    case ControlItem::Brightness:
        return tr("Brightness");
    case ControlItem::Contrast:
        return tr("Contrast");
    case ControlItem::Opacity:
        return tr("Opacity");
    case ControlItem::Speed:
        return tr("Speed");
    case ControlItem::Scale:
        return tr("Scale");
    case ControlItem::CameraOrbit:
        return tr("Camera orbit");
    case ControlItem::CameraTilt:
        return tr("Camera tilt");
    case ControlItem::CameraFov:
        return tr("Camera field of view");
    case ControlItem::GlassRefraction:
        return tr("Glass refraction");
    case ControlItem::GlassDispersion:
        return tr("Glass dispersion");
    case ControlItem::SceneLook:
        return sceneui::layerControlLabel(sceneLayerControls()[static_cast<size_t>(target.index)]);
    case ControlItem::WorldX:
        return tr("World position X");
    case ControlItem::WorldY:
        return tr("World position Y");
    case ControlItem::WorldZ:
        return tr("World position Z");
    case ControlItem::WorldYaw:
        return tr("World turn");
    case ControlItem::Bypass:
        return tr("Bypass");
    case ControlItem::Solo:
        return tr("Solo");
    case ControlItem::ClearLayer:
        return tr("Clear layer");
    case ControlItem::ClipTrigger:
        return target.index < 0 ? std::string(tr("Play")) : std::string(tr("Clip")) + " " + std::to_string(target.index + 1);
    case ControlItem::ColumnTrigger:
        return tr("Column ") + std::to_string(target.index + 1);
    case ControlItem::DeckSelect:
        return std::string(tr("Deck")) + " " + std::to_string(target.index + 1);
    case ControlItem::DeckNext:
        return tr("Next deck");
    case ControlItem::DeckPrevious:
        return tr("Previous deck");
    case ControlItem::EffectEnable:
        return std::string(tr("Effect")) + " " + std::to_string(target.slot + 1) + " / " + tr("Enable");
    case ControlItem::EffectOpacity:
        return std::string(tr("Effect")) + " " + std::to_string(target.slot + 1) + " / " + tr("Opacity");
    case ControlItem::EffectParam:
        return std::string(tr("Effect")) + " " + std::to_string(target.slot + 1) + " / " + tr("Parameter") + " " + std::to_string(target.param + 1);
    case ControlItem::Macro:
        return std::string(tr("Macro")) + " " + std::to_string(target.index + 1);
    case ControlItem::FeedbackFreeze:
        return tr("Freeze feedback");
    case ControlItem::FeedbackReset:
        return tr("Reset feedback");
    case ControlItem::Crossfader:
        return tr("Crossfader");
    case ControlItem::CrossfaderToA:
        return tr("Crossfader to A");
    case ControlItem::CrossfaderToB:
        return tr("Crossfader to B");
    case ControlItem::SoundLevel:
        return tr("Sound level");
    case ControlItem::SoundMute:
        return tr("Sound mute");
    case ControlItem::SoundSolo:
        return tr("Sound solo");
    case ControlItem::LayerMix:
    case ControlItem::MasterMix:
        return tr("Master fader (audio and video)");
    case ControlItem::BusA:
        return tr("Crossfader side A");
    case ControlItem::BusB:
        return tr("Crossfader side B");
    case ControlItem::PreviousClip:
        return tr("Previous clip");
    case ControlItem::NextClip:
        return tr("Next clip");
    case ControlItem::AutopilotNext:
        return tr("Auto Pilot next");
    case ControlItem::AutopilotPrevious:
        return tr("Auto Pilot previous");
    case ControlItem::AutopilotRandom:
        return tr("Auto Pilot random");
    case ControlItem::LayerTransitionTime:
        return tr("Transition time");
    case ControlItem::StopAll:
        return tr("Stop all clips");
    case ControlItem::AudioFx:
        return audioFxItemName(target);
    case ControlItem::CuePoint:
        return std::string(tr("Cue point")) + " " + std::to_string(target.index + 1);
    case ControlItem::RandomJump:
        return target.index == 1 ? tr("Random jump on the beat") : tr("Random jump");
    case ControlItem::ControlPage: {
        const std::string what = target.slot == 1 ? tr("Key page") : tr("MIDI page");
        if (target.index == -1) {
            return what + " " + tr("next");
        }
        if (target.index == -2) {
            return what + " " + tr("previous");
        }
        return what + " " + std::to_string(target.index);
    }
    case ControlItem::Continue:
        return tr("Continue after a pause mark");
    case ControlItem::ClipSelect:
        return tr("Clip by value (0 to 127)");
    case ControlItem::ColumnSelect:
        return tr("Column by value (0 to 127)");
    case ControlItem::ColumnStop:
        return tr("Stop the column");
    case ControlItem::ColumnNext:
        return tr("Next column");
    case ControlItem::ColumnPrevious:
        return tr("Previous column");
    case ControlItem::ClipOpacity:
        return tr("Clip opacity");
    case ControlItem::ClipSpeed:
        return tr("Clip speed");
    case ControlItem::BlendSelect:
        return tr("Blend mode by value");
    case ControlItem::BlendNext:
        return tr("Next blend mode");
    case ControlItem::BlendPrevious:
        return tr("Previous blend mode");
    case ControlItem::BlendRandom:
        return tr("Random blend mode");
    case ControlItem::LoopSelect:
        return tr("Loop mode by value");
    case ControlItem::LoopNext:
        return tr("Next loop mode");
    case ControlItem::Reverse:
        return tr("Play backwards");
    case ControlItem::LayerTransform:
    case ControlItem::GroupTransform:
    case ControlItem::MasterTransform:
        return std::string(tr("Transform")) + " / " + tr(transformPartLabel(static_cast<TransformPart>(target.param)));
    case ControlItem::ClipTransform:
        return std::string(tr("Clip transform")) + " / " + tr(transformPartLabel(static_cast<TransformPart>(target.param)));
    case ControlItem::SourceValue:
        return std::string(tr("Source")) + " / " + tr("Parameter") + " " + std::to_string(target.param + 1);
    default:
        break;
    }
    return "";
}

std::string liveItemName(const ControlTarget& target) {
    const std::string timeline = std::string(tr("Timeline")) + " / ";
    const std::string group = std::string(tr("Group")) + " " + std::to_string(target.index + 1) + " / ";
    switch (target.item) {
    case ControlItem::GroupOpacity:
        return group + tr("Opacity");
    case ControlItem::GroupBypass:
        return group + tr("Bypass");
    case ControlItem::GroupSolo:
        return group + tr("Solo");
    case ControlItem::GroupEject:
        return group + tr("Eject");
    case ControlItem::Playing:
        return tr("Play or pause");
    case ControlItem::TempoHalve:
        return tr("Halve the tempo");
    case ControlItem::TempoDouble:
        return tr("Double the tempo");
    case ControlItem::TempoNudgeDown:
        return tr("Beat clock slower while held");
    case ControlItem::TempoNudgeUp:
        return tr("Beat clock faster while held");
    case ControlItem::CrossfaderToCenter:
        return tr("Crossfader to the center");
    case ControlItem::ColumnRandom:
        return tr("Random column");
    case ControlItem::RecordStart:
        return tr("Start recording");
    case ControlItem::RecordStop:
        return tr("Stop recording (hold)");
    case ControlItem::RecordToggle:
        return tr("Start recording, hold to stop");
    case ControlItem::StreamStart:
        return tr("Start the stream");
    case ControlItem::StreamStop:
        return tr("Stop the stream (hold)");
    case ControlItem::StreamToggle:
        return tr("Start the stream, hold to stop");
    case ControlItem::OutputFreeze:
        return target.index == 0 ? std::string(tr("Still picture")) : std::string(tr("Output")) + " " + std::to_string(target.index) + " / " + tr("Freeze");
    case ControlItem::TimelinePlay:
        return timeline + tr("Play");
    case ControlItem::TimelineStop:
        return timeline + tr("Stop");
    case ControlItem::TimelineNextCue:
        return timeline + tr("Next cue");
    case ControlItem::TimelinePreviousCue:
        return timeline + tr("Previous cue");
    case ControlItem::TimelinePosition:
        return timeline + tr("Position");
    case ControlItem::LightMaster:
        return tr("Light master");
    case ControlItem::LightBlackout:
        return tr("Light blackout");
    case ControlItem::LookRecall:
        return std::string(tr("Look")) + " " + std::to_string(target.index + 1);
    case ControlItem::LookNext:
        return tr("Next look");
    case ControlItem::LookPrevious:
        return tr("Previous look");
    case ControlItem::LookBlend:
        return tr("Blend of two looks");
    case ControlItem::SliceEnable:
        return std::string(tr("Output")) + " " + std::to_string(target.index / kMaxSlices + 1) + " / " + tr("Slice") + " " + std::to_string(target.index % kMaxSlices + 1);
    case ControlItem::VenueRecall:
        return std::string(tr("Venue setup")) + " " + std::to_string(target.index + 1);
    case ControlItem::EmergencyPicture:
        return tr("Emergency picture");
    case ControlItem::DjNext:
        return tr("Next DJ");
    case ControlItem::DjPrevious:
        return tr("Previous DJ");
    case ControlItem::DeckPrepare:
        return tr("Prepare a deck");
    case ControlItem::DeckTake:
        return tr("Take on air");
    default:
        return "";
    }
}

}

std::string targetLabel(const ControlTarget& target) {
    if (const std::string live = liveItemName(target); !live.empty()) {
        return live;
    }
    if (target.item == ControlItem::AudioFx) {
        std::string strip = tr("Master");
        if (target.index < kAudioFxMasterBus) {
            strip = std::string(tr("Group")) + " " + std::to_string(target.index + 1);
        } else if (target.index >= kAudioFxLayerBusBase) {
            strip = tr("Layer ") + std::to_string(target.index - kAudioFxLayerBusBase + 1);
        }
        return strip + " / " + itemName(target);
    }
    if (target.item == ControlItem::SoundLevel || target.item == ControlItem::SoundMute || target.item == ControlItem::SoundSolo) {
        std::string strip = tr("Master");
        if (target.index < kClipAudioLayers) {
            strip = tr("Layer ") + std::to_string(target.index + 1);
        } else if (target.index < kClipAudioLayers + kClipAudioGroups) {
            strip = std::string(tr("Group")) + " " + std::to_string(target.index - kClipAudioLayers + 1);
        }
        return strip + " / " + itemName(target);
    }
    std::string prefix;
    if (target.item == ControlItem::GroupTransform) {
        prefix = std::string(tr("Group")) + " " + std::to_string(target.index + 1) + " / ";
    } else if (target.layer == kSelectedLayerTarget && target.index == kSelectedColumnTarget) {
        prefix = std::string(tr("Selected clip")) + " / ";
    } else if (target.layer == kSelectedLayerTarget) {
        prefix = std::string(tr("Selected layer")) + " / ";
    } else if (target.layer >= 0) {
        prefix = tr("Layer ") + std::to_string(target.layer + 1) + " / ";
    } else if (!isGlobalItem(target.item)) {
        prefix = std::string(tr("Master")) + " / ";
    }
    return prefix + itemName(target);
}

std::string targetLabelById(const std::string& id) {
    const int index = controlTargetIndex(id);
    if (index < 0) {
        return id;
    }
    return targetLabel(controlTargets()[static_cast<size_t>(index)]);
}

namespace {

struct TargetSearch {
    std::string query;
    std::vector<int> found;
    bool filled = false;
};

struct TargetNames {
    Language language = Language::English;
    std::vector<std::string> names;
    std::vector<textsearch::Haystack> texts;
    std::array<TargetSearch, 4> searches;
    size_t next = 0;
};

TargetNames& targetNameCache() {
    static TargetNames cache;
    return cache;
}

TargetNames& targetNames() {
    TargetNames& cache = targetNameCache();
    const std::vector<ControlTarget>& targets = controlTargets();
    if (cache.names.size() == targets.size() && cache.language == currentLanguage()) {
        return cache;
    }
    cache = TargetNames{};
    cache.language = currentLanguage();
    cache.names.reserve(targets.size());
    cache.texts.reserve(targets.size());
    for (const ControlTarget& target : targets) {
        cache.names.push_back(targetLabel(target));
        cache.texts.emplace_back(cache.names.back() + " " + target.id);
    }
    return cache;
}

}

void forgetTargetNames() {
    targetNameCache() = TargetNames{};
}

const std::string& targetName(int index) {
    return targetNames().names[static_cast<size_t>(index)];
}

const std::vector<int>& targetsMatching(const char* query) {
    TargetNames& cache = targetNames();
    for (const TargetSearch& search : cache.searches) {
        if (search.filled && search.query == query) {
            return search.found;
        }
    }
    TargetSearch& search = cache.searches[cache.next];
    cache.next = (cache.next + 1) % cache.searches.size();
    search = TargetSearch{query, {}, true};
    const std::vector<std::string> words = textsearch::words(query);
    for (size_t i = 0; i < cache.texts.size(); ++i) {
        if (textsearch::matchesAll(cache.texts[i], words)) {
            search.found.push_back(static_cast<int>(i));
        }
    }
    const std::string phrase = textsearch::fold(query);
    std::stable_partition(search.found.begin(), search.found.end(), [&cache, &phrase](int index) { return cache.texts[static_cast<size_t>(index)].contains(phrase); });
    return search.found;
}

bool targetPickButton(const char* id, std::string& target, bool onlyValues) {
    static char filter[64] = {};
    ImGui::PushID(id);
    if (ImGui::ArrowButton("##open", ImGuiDir_Down)) {
        filter[0] = '\0';
        ImGui::OpenPopup("##list");
    }
    ImGui::SetItemTooltip("%s", tr("Choose what to control"));
    bool picked = false;
    ui::setNextWindowSize(ImVec2(420.0f, 360.0f), ImGuiCond_Appearing);
    if (ImGui::BeginPopup("##list")) {
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::IsWindowAppearing()) {
            ImGui::SetKeyboardFocusHere();
        }
        ImGui::InputTextWithHint("##filter", tr("Search"), filter, sizeof(filter));
        const std::vector<ControlTarget>& targets = controlTargets();
        std::vector<int> shown = targetsMatching(filter);
        if (onlyValues) {
            std::erase_if(shown, [&targets](int index) { return targets[static_cast<size_t>(index)].kind != ControlKind::Continuous; });
        }
        ImGui::BeginChild("##rows", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders);
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(shown.size()));
        while (clipper.Step()) {
            for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
                const int index = shown[static_cast<size_t>(row)];
                const std::string& choice = targets[static_cast<size_t>(index)].id;
                ImGui::PushID(index);
                if (ImGui::Selectable(targetName(index).c_str(), choice == target)) {
                    target = choice;
                    picked = true;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::PopID();
            }
        }
        ImGui::EndChild();
        ImGui::EndPopup();
    }
    ImGui::PopID();
    return picked;
}

namespace {

bool drawRange(const char* id, float& low, float& high) {
    const bool flipped = low > high;
    float from = std::min(low, high) * 100.0f;
    float to = std::max(low, high) * 100.0f;
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (!ImGui::DragFloatRange2(id, &from, &to, 0.5f, 0.0f, 100.0f, "%.0f%%", "%.0f%%", ImGuiSliderFlags_AlwaysClamp)) {
        return false;
    }
    from = std::clamp(from, 0.0f, 100.0f) / 100.0f;
    to = std::clamp(to, 0.0f, 100.0f) / 100.0f;
    low = flipped ? to : from;
    high = flipped ? from : to;
    return true;
}

const char* kindLabel(ControlKind kind) {
    switch (kind) {
    case ControlKind::Toggle:
        return tr("on / off");
    case ControlKind::Trigger:
        return tr("trigger");
    default:
        return tr("value");
    }
}

}

void App::drawControlPage() {
    if (control_.learning() && !ImGui::IsPopupOpen("##pickTarget")) {
        ImGui::BeginChild("learnBox", ImVec2(0.0f, ui::px(52.0f)), ImGuiChildFlags_Borders);
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(ui::kAccent, "%s", tr("Move a knob or press a key for"));
        ImGui::SameLine();
        ImGui::Text("%s", targetLabelById(control_.learnTarget()).c_str());
        ImGui::SameLine(std::max(ImGui::GetCursorPosX() + ui::px(16.0f), ImGui::GetWindowWidth() - ui::px(110.0f)));
        if (ImGui::Button(trId("Cancel", "learnCancel"), ImVec2(ui::px(90.0f), 0.0f))) {
            control_.cancelLearn();
        }
        ImGui::EndChild();
        ImGui::Spacing();
    }
    if (ui::section("MIDI")) {
        drawMidiSection();
    }
    if (ui::section(tr("Mappings"))) {
        drawBindingsSection();
    }
    if (ui::section(tr("Controller profiles"), false)) {
        drawProfilesSection();
    }
    if (ui::section(tr("Keys on controls"), !settings_.keyBindings.empty())) {
        drawKeyMapSection();
    }
    if (ui::switchSection("Stream Deck", settings_.streamDeck.enabled)) {
        drawStreamDeckSection();
    }
    if (ui::switchSection(tr("Gamepad"), settings_.gamepadInput)) {
        if (ImGui::Checkbox(tr("Use gamepads and joysticks"), &settings_.gamepadInput)) {
            saveSettings(settings_);
        }
        ui::helpText(tr("Buttons and sticks of up to four gamepads become MIDI messages on channel 16, so they can be learned like a MIDI controller: buttons are notes, sticks and triggers are controllers. Gamepad 1 uses notes 0 to 14 and controllers 0 to 5, gamepad 2 starts at note 16 and controller 8, and so on."));
        ImGui::TextDisabled("%s", gamepadStatus_.empty() ? tr("No gamepad found") : gamepadStatus_.c_str());
    }
    if (ui::switchSection("OSC", settings_.oscEnabled)) {
        drawOscSection();
    }
    if (ui::switchSection(tr("Web interface"), settings_.apiEnabled)) {
        drawApiSection();
    }
    if (ui::section(tr("OSC and body motion as sources"))) {
        drawRemoteInputsSection();
    }
    if (ui::switchSection(tr("OSC output"), settings_.oscOutEnabled)) {
        drawOscOutSection();
    }
    if (ui::switchSection(tr("Twitch chat"), settings_.twitchEnabled)) {
        drawTwitchSection();
    }
    if (ui::switchSection(tr("DMX input"), settings_.dmxInEnabled)) {
        drawDmxInputSection();
    }
    if (ui::section(tr("Network access"))) {
        drawNetworkAccessSection();
    }
}

void App::drawKeyMapSection() {
    auto persist = [this]() { saveSettings(settings_); };
    std::vector<KeyBinding>& bindings = settings_.keyBindings;
    ui::helpText(tr("Put a key on any control. Mouse X and Mouse Y move the control with the mouse while the key is held."));
    drawControlPageSwitch(true);
    if (ui::button(trId("Add a key", "keyAdd")) && bindings.size() < kMaxKeyBindings) {
        KeyBinding binding;
        binding.key = "K";
        binding.target = "layer/1/opacity";
        bindings.push_back(binding);
        keyLearn_ = static_cast<int>(bindings.size()) - 1;
        persist();
    }
    if (keyLearn_ >= 0 && keyLearn_ < static_cast<int>(bindings.size())) {
        ImGui::SameLine();
        ImGui::TextColored(kGood, "%s", tr("Press the key now..."));
        for (int k = ImGuiKey_NamedKey_BEGIN; k < ImGuiKey_NamedKey_END; ++k) {
            const ImGuiKey key = static_cast<ImGuiKey>(k);
            if (key == ImGuiKey_MouseLeft || key == ImGuiKey_MouseRight || key == ImGuiKey_MouseMiddle || key == ImGuiKey_MouseX1 || key == ImGuiKey_MouseX2 || key == ImGuiKey_MouseWheelX || key == ImGuiKey_MouseWheelY) {
                continue;
            }
            if (key == ImGuiKey_LeftCtrl || key == ImGuiKey_RightCtrl || key == ImGuiKey_LeftShift || key == ImGuiKey_RightShift || key == ImGuiKey_LeftAlt || key == ImGuiKey_RightAlt || key == ImGuiKey_ReservedForModCtrl || key == ImGuiKey_ReservedForModShift || key == ImGuiKey_ReservedForModAlt || key == ImGuiKey_ReservedForModSuper) {
                continue;
            }
            if (ImGui::IsKeyPressed(key, false)) {
                KeyBinding& binding = bindings[static_cast<size_t>(keyLearn_)];
                binding.key = ImGui::GetKeyName(key);
                const ImGuiIO& io = ImGui::GetIO();
                binding.ctrl = io.KeyCtrl;
                binding.shift = io.KeyShift;
                binding.alt = io.KeyAlt;
                keyLearn_ = -1;
                persist();
                break;
            }
        }
    }
    int remove = -1;
    if (!bindings.empty() && ImGui::BeginTable("keyBindings", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn(tr("Key"), ImGuiTableColumnFlags_WidthFixed, ui::px(120.0f));
        ImGui::TableSetupColumn(tr("Controls"), ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn(tr("Mode"), ImGuiTableColumnFlags_WidthFixed, ui::px(110.0f));
        ImGui::TableSetupColumn(tr("Value"), ImGuiTableColumnFlags_WidthFixed, ui::px(140.0f));
        ImGui::TableSetupColumn("##keyRow", ImGuiTableColumnFlags_WidthFixed, ui::px(130.0f));
        ImGui::TableHeadersRow();
        for (size_t i = 0; i < bindings.size(); ++i) {
            KeyBinding& binding = bindings[i];
            ImGui::PushID(static_cast<int>(i));
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            const std::string keyText = shortcuts::format(shortcuts::Binding{binding.key, binding.ctrl, binding.shift, binding.alt});
            const int shortcut = shortcutOnKey(shortcuts_, binding);
            ImGui::AlignTextToFramePadding();
            if (shortcut >= 0) {
                ImGui::TextColored(ui::kWarn, "%s", keyText.c_str());
                ImGui::SetItemTooltip("%s: %s", tr("That shortcut is already used"), tr(shortcuts::info(static_cast<shortcuts::Action>(shortcut)).label));
            } else {
                ImGui::TextUnformatted(keyText.c_str());
            }
            ImGui::TableNextColumn();
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ui::beginCombo("##keyTarget", targetLabelById(binding.target).c_str())) {
                static char filter[64] = {};
                ImGui::SetNextItemWidth(-FLT_MIN);
                ImGui::InputTextWithHint("##keyFilter", tr("Search"), filter, sizeof(filter));
                const std::vector<int>& shown = targetsMatching(filter);
                for (size_t row = 0; row < shown.size() && row < 200; ++row) {
                    const std::string& candidate = controlTargets()[static_cast<size_t>(shown[row])].id;
                    ImGui::PushID(shown[row]);
                    if (ImGui::Selectable(targetName(shown[row]).c_str(), candidate == binding.target)) {
                        binding.target = candidate;
                        persist();
                    }
                    ImGui::PopID();
                }
                ImGui::EndCombo();
            }
            ImGui::TableNextColumn();
            const char* modes[kKeyModeCount] = {tr("Press"), tr("Toggle"), tr("Hold"), tr("Set value"), tr("Mouse X"), tr("Mouse Y")};
            int mode = static_cast<int>(binding.mode);
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ui::combo("##keyMode", &mode, modes, kKeyModeCount)) {
                binding.mode = static_cast<KeyMode>(std::clamp(mode, 0, kKeyModeCount - 1));
                persist();
            }
            if (ImGui::BeginPopupContextItem("##keyModeMore")) {
                if (drawBindingPage(binding.page)) {
                    persist();
                }
                ImGui::EndPopup();
            }
            if (binding.page > 0) {
                ImGui::SetItemTooltip(tr("Only on key page %d. Right click to change."), binding.page);
            } else {
                ImGui::SetItemTooltip("%s", tr("Right click to put this key on one key page only."));
            }
            ImGui::TableNextColumn();
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (binding.mode == KeyMode::Value) {
                if (ImGui::SliderFloat("##keyValue", &binding.value, 0.0f, 1.0f, "%.2f")) {
                    persist();
                }
            } else {
                if (ImGui::DragFloatRange2("##keyRange", &binding.low, &binding.high, 0.005f, 0.0f, 1.0f, "%.2f", "%.2f", ImGuiSliderFlags_AlwaysClamp)) {
                    persist();
                }
            }
            ImGui::TableNextColumn();
            if (ImGui::SmallButton(trId("Learn", "keyLearn"))) {
                keyLearn_ = static_cast<int>(i);
            }
            ui::sameLineIfRoom(ui::buttonWidth(trId("Remove", "keyRemove")));
            if (ImGui::SmallButton(trId("Remove", "keyRemove"))) {
                remove = static_cast<int>(i);
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    if (remove >= 0) {
        bindings.erase(bindings.begin() + remove);
        keyLearn_ = -1;
        persist();
    }
}

void App::drawNetworkAccessSection() {
    exposure::Input input;
    input.web = {api_.running(), api_.allowRemote(), api_.port()};
    input.webSocket = api_.webSocketActive();
    input.collaboration = {collab_.listening(), collab_.listeningForOthers(), collab_.port()};
    input.sync = {netSync_.running() && netSync_.role() == netsync::Role::Master, settings_.netSyncAllowRemote, netSync_.localPort()};
    input.osc = {control_.oscListening(), settings_.oscAllowRemote, settings_.oscPort};
    input.dmx = {control_.dmxListening(), settings_.dmxInAllowRemote, settings_.dmxInPort};
    input.sacn = {control_.dmxReceiver().sacnOpen(), true, kSacnPort};
    input.motion = {control_.remoteInputs().listening(), settings_.remoteInputs.motionRemote, settings_.remoteInputs.motionPort};
    input.tunnel = {tunnel_.role() == TunnelRole::Host && tunnel_.state() == TunnelState::Running, true, tunnel_.localPort()};
    const std::vector<exposure::Entry> entries = exposure::reachableFromOthers(input);
    std::vector<exposure::Entry> plain;
    bool viaCloudflare = false;
    bool collabEncrypted = false;
    for (const exposure::Entry& entry : entries) {
        if (entry.channel == exposure::Channel::CollaborationTunnel) {
            viaCloudflare = true;
        } else if (entry.channel == exposure::Channel::Collaboration && collab_.hostEncrypted()) {
            collabEncrypted = true;
        } else {
            plain.push_back(entry);
        }
    }
    if (plain.empty() && !viaCloudflare && !collabEncrypted) {
        ImGui::TextWrapped("%s", tr("Nothing that is checked here accepts connections from other computers right now. Checked: web interface, collaboration, network sync, OSC input and DMX input."));
        return;
    }
    const ImVec4 warn(1.0f, 0.65f, 0.2f, 1.0f);
    if (!plain.empty()) {
        ImGui::TextColored(warn, "%s", tr("These parts of NyrexVJ accept connections from other computers, and none of them is encrypted:"));
    }
    for (const exposure::Entry& entry : plain) {
        const char* name = tr("Web interface");
        switch (entry.channel) {
        case exposure::Channel::WebInterface:
            name = entry.webSocket ? tr("Web interface and WebSocket stream") : tr("Web interface");
            break;
        case exposure::Channel::Collaboration:
            name = tr("Collaboration");
            break;
        case exposure::Channel::NetworkSync:
            name = tr("Network sync");
            break;
        case exposure::Channel::OscInput:
            name = tr("OSC input");
            break;
        case exposure::Channel::DmxInput:
            name = tr("DMX input");
            break;
        case exposure::Channel::SacnInput:
            name = tr("sACN input");
            break;
        case exposure::Channel::MotionInput:
            name = tr("Body motion");
            break;
        case exposure::Channel::CollaborationTunnel:
            break;
        }
        const char* protection = tr("no password, anyone on the network can send to it");
        if (entry.protection == exposure::Protection::Token) {
            protection = tr("needs the token");
        } else if (entry.protection == exposure::Protection::SignedFrames) {
            protection = tr("needs a key, messages are signed");
        }
        ImGui::BulletText("%s, %s %d: %s", name, tr("Port"), entry.port, protection);
    }
    if (!plain.empty()) {
        ImGui::TextWrapped("%s", tr("These parts have no TLS of their own. Use a network you trust, a VPN, an SSH tunnel or a TLS proxy in front of them."));
    }
    if (collabEncrypted) {
        ImGui::TextWrapped("%s", tr("This part accepts connections from other computers only with TLS:"));
        ImGui::BulletText("%s, %s %d: %s", tr("Collaboration"), tr("Port"), collab_.port(), tr("TLS with the certificate in the invitations, needs a key, messages are signed"));
    }
    if (viaCloudflare) {
        if (collab_.hostEncrypted()) {
            ImGui::TextWrapped("%s", tr("A public address is open through Cloudflare. Guests whose invitation carries the certificate fingerprint talk TLS with this computer through it, so Cloudflare cannot read the project:"));
        } else {
            ImGui::TextColored(warn, "%s", tr("A public address is open through Cloudflare. The traffic is encrypted on the way, but Cloudflare can read it:"));
        }
        ImGui::BulletText("%s, %s: %s", tr("Collaboration"), tunnel_.address().c_str(), tr("needs a key, messages are signed"));
    }
}

void App::drawApiSection() {
    auto persist = [this]() { saveSettings(settings_); };
    ui::helpText(tr("Control NyrexVJ from a web page in your browser. It stays off until you turn it on, and every request needs the token below."));
    if (ImGui::Checkbox(trId("Turn on the web interface", "apiEnable"), &settings_.apiEnabled)) {
        persist();
    }
    ImGui::BeginDisabled(!settings_.apiEnabled);
    ui::fieldLabel("Port");
    int port = settings_.apiPort;
    ImGui::SetNextItemWidth(ui::rowFieldWidth());
    ImGui::InputInt("##apiPort", &port, 0, 0);
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        settings_.apiPort = std::clamp(port, 1024, 65535);
        persist();
    }
    if (ImGui::Checkbox(trId("Allow other devices on the network", "apiRemote"), &settings_.apiAllowRemote)) {
        persist();
    }
    if (ImGui::Checkbox(trId("Turn on the WebSocket stream", "apiWs"), &settings_.apiWebSocket)) {
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("Apps and tools can follow the live state and send controls over one open connection. They sign in with the same token. Nothing can be changed until you allow it."));
    ImGui::BeginDisabled(!settings_.apiWebSocket);
    ImGui::Indent();
    if (ImGui::Checkbox(trId("Allow changes through the WebSocket", "apiWsWrite"), &settings_.apiWebSocketWrite)) {
        persist();
    }
    ImGui::Unindent();
    ImGui::EndDisabled();
    ui::fieldLabel(tr("Allowed web origins"));
    char originText[512] = {};
    utf::copyTo(originText, settings_.apiAllowedOrigins);
    ImGui::SetNextItemWidth(ui::rowFieldWidth());
    ImGui::InputText("##apiOrigins", originText, sizeof(originText));
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        settings_.apiAllowedOrigins = originText;
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("Addresses of web pages that may use the web interface and the WebSocket stream from a browser, separated by spaces or commas, for example https://control.example.com. Leave it empty to allow only the page that NyrexVJ serves itself. The token is still needed. Only add sites you control."));
    const api::OriginList origins = api::parseAllowedOrigins(settings_.apiAllowedOrigins);
    if (!origins.origins.empty()) {
        ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s: %d", tr("Allowed web origins in use"), static_cast<int>(origins.origins.size()));
    }
    for (const std::string& rejected : origins.invalid) {
        ImGui::TextColored(kBad, "%s: %s", tr("Not understood and ignored"), rejected.c_str());
    }
    ImGui::EndDisabled();
    if (settings_.apiEnabled && settings_.apiAllowRemote) {
        ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s", tr("Anyone on your network who has the token can then control NyrexVJ. The connection is not encrypted. Only turn this on in a network you trust."));
    }

    ImGui::Spacing();
    if (!settings_.apiEnabled) {
        ImGui::TextDisabled("%s", tr("The web interface is off"));
        return;
    }
    if (api_.running()) {
        ImGui::TextColored(kGood, "%s%d", tr("Listening on port "), api_.port());
        ImGui::TextDisabled("%s", api_.allowRemote() ? tr("Other devices on the network can reach it with the IP address of this computer") : tr("Only this computer can reach it"));
    } else if (!api_.error().empty()) {
        ImGui::TextColored(kBad, "%s", trMessage(api_.error()).c_str());
        if (ImGui::Button(trId("Try again", "apiRetry"))) {
            api_.restart();
        }
    }
    if (!api_.warning().empty()) {
        ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s", trMessage(api_.warning()).c_str());
    }
    if (!api_.running()) {
        return;
    }
    if (api_.webSocketActive()) {
        const api::ServerStats sockets = api_.serverStats();
        ImGui::TextDisabled("%s: ws://127.0.0.1:%d/api/v1/ws", tr("Address"), api_.port());
        ImGui::TextDisabled("%s: %d   %s: %llu   %s: %llu   %s: %llu", tr("Clients"), sockets.webSockets, tr("Sent"), static_cast<unsigned long long>(sockets.wsMessagesOut), tr("Received"), static_cast<unsigned long long>(sockets.wsMessagesIn), tr("Closed as too slow"), static_cast<unsigned long long>(sockets.wsSlowClosed));
        ImGui::TextDisabled("%s", tr("There is no built-in TLS. For wss:// put a reverse proxy with TLS in front of it."));
    }

    ImGuiStorage* storage = ImGui::GetStateStorage();
    const ImGuiID showId = ImGui::GetID("apiShowToken");
    bool showToken = storage->GetBool(showId, false);
    ui::fieldLabel(tr("Token"));
    char tokenText[96] = {};
    utf::copyTo(tokenText, api_.token());
    ImGui::SetNextItemWidth(std::min(ui::rowFieldWidth(), ui::px(220.0f)));
    ImGui::InputText("##apiToken", tokenText, sizeof(tokenText), ImGuiInputTextFlags_ReadOnly | (showToken ? 0 : ImGuiInputTextFlags_Password));
    ui::sameLineIfRoom(ui::buttonWidth(showToken ? trId("Hide", "apiHide") : trId("Show", "apiShow")));
    if (ImGui::Button(showToken ? trId("Hide", "apiHide") : trId("Show", "apiShow"))) {
        storage->SetBool(showId, !showToken);
    }
    ui::sameLineIfRoom(ui::buttonWidth(trId("Copy token", "apiCopy")));
    if (ImGui::Button(trId("Copy token", "apiCopy"))) {
        ImGui::SetClipboardText(api_.token().c_str());
        toast(tr("Copied"));
    }
    if (ImGui::Button(trId("Open web interface", "apiOpen"))) {
        platform::openUrl(api_.browserUrl());
    }
    ui::sameLineIfRoom(ui::buttonWidth(trId("New token", "apiNewToken")));
    if (ImGui::Button(trId("New token", "apiNewToken"))) {
        api_.regenerateToken();
    }
    ImGui::SetItemTooltip("%s", tr("A new token signs out every open web page."));
    ImGui::TextDisabled("%s", tr("The token is saved in a separate file. Do not share it or show it on a stream."));
    {
        const std::string mcpUrl = "http://127.0.0.1:" + std::to_string(settings_.apiPort) + "/api/v1/mcp";
        if (ImGui::Button(trId("Save package for Claude Desktop", "mcpBundle"))) {
            const std::vector<unsigned char> bundle = mcpbundle::buildBundle(mcpUrl, api_.token(), NYREXVJ_VERSION);
            const std::filesystem::path file = std::filesystem::u8path(userDataDir()) / "NyrexVJ.mcpb";
            std::ofstream out(file, std::ios::binary | std::ios::trunc);
            out.write(reinterpret_cast<const char*>(bundle.data()), static_cast<std::streamsize>(bundle.size()));
            out.close();
            if (out) {
                toast(std::string(tr("Created: ")) + userDataDir() + "/NyrexVJ.mcpb");
                platform::openFolder(userDataDir());
            } else {
                warn(tr("The file could not be written"));
            }
        }
        ImGui::SetItemTooltip("%s", tr("Writes NyrexVJ.mcpb into the data folder. Open it with Claude Desktop to connect it to NyrexVJ. The file contains your token, so do not pass it on."));
        ui::sameLineIfRoom(ui::buttonWidth(trId("Copy command for Codex", "mcpCodex")));
        if (ImGui::Button(trId("Copy command for Codex", "mcpCodex"))) {
            ImGui::SetClipboardText(mcpbundle::codexCommand(mcpUrl, api_.token()).c_str());
            toast(tr("Copied"));
        }
        ImGui::SetItemTooltip("%s", tr("Copies a codex mcp add command. It uses npx and mcp-remote, so Node.js has to be installed."));
        ui::sameLineIfRoom(ui::buttonWidth(trId("Copy settings for other apps", "mcpJson")));
        if (ImGui::Button(trId("Copy settings for other apps", "mcpJson"))) {
            ImGui::SetClipboardText(mcpbundle::desktopConfig(mcpUrl, api_.token()).c_str());
            toast(tr("Copied"));
        }
        ImGui::SetItemTooltip("%s", tr("Copies an mcpServers block for apps that read MCP settings from a JSON file."));
    }
    const api::ServerStats server = api_.serverStats();
    const api::Stats* stats = api_.routerStats();
    if (stats != nullptr) {
        ImGui::TextDisabled("%s: %llu   %s: %llu   %s: %zu", tr("Requests"), static_cast<unsigned long long>(stats->requests.load()), tr("Refused"), static_cast<unsigned long long>(stats->authFailures.load() + stats->rejected.load() + stats->limited.load() + server.refused), tr("Waiting"), api_.queued());
    }
}

void App::drawOscOutSection() {
    auto persist = [this]() { saveSettings(settings_); };
    ui::helpText(tr("OSC output sends tempo, beats, audio levels and chosen values to other programs, for example Unreal Engine. All messages start with /nyrex/out/."));
    if (ImGui::Checkbox(trId("Send OSC data", "oscOutEnable"), &settings_.oscOutEnabled)) {
        persist();
    }
    ImGui::BeginDisabled(!settings_.oscOutEnabled);
    ui::fieldLabel(tr("Address"));
    char host[64] = {};
    utf::copyTo(host, settings_.oscOutHost);
    const float portWidth = ImGui::CalcTextSize("Port").x + ImGui::GetStyle().ItemSpacing.x + ui::px(90.0f);
    ImGui::SetNextItemWidth(ui::rowFieldWidthBeside(portWidth));
    ImGui::InputText("##oscOutHost", host, sizeof(host));
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        settings_.oscOutHost = host[0] ? host : "127.0.0.1";
        persist();
    }
    ui::besideField(portWidth);
    ImGui::TextUnformatted("Port");
    ImGui::SameLine();
    int port = settings_.oscOutPort;
    ImGui::SetNextItemWidth(ui::px(90.0f));
    ImGui::InputInt("##oscOutPort", &port, 0, 0);
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        settings_.oscOutPort = std::clamp(port, 1, 65535);
        persist();
    }
    int rate = settings_.oscOutRate;
    ImGui::SetNextItemWidth(ui::px(160.0f));
    if (ui::sliderInt(trId("Updates per second", "oscOutRate"), &rate, 10, 120)) {
        settings_.oscOutRate = rate;
    }
    if (ui::editCommitted()) {
        persist();
    }
    if (ImGui::Checkbox(trId("Send spectrum bands", "oscOutSpectrum"), &settings_.oscOutSpectrum)) {
        persist();
    }
    if (ImGui::Checkbox(trId("Pack the messages of a frame into one bundle", "oscOutBundles"), &settings_.oscOutBundles)) {
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("Off sends every message as its own packet, for receivers that do not read OSC bundles."));
    if (ImGui::Checkbox(trId("Send clip starts and play position", "oscOutClips"), &settings_.oscOutClips)) {
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("Sends /nyrex/out/layer/N/clip with the column number (0 when the layer stops) whenever a clip starts, and /nyrex/out/layer/N/position from 0 to 1 for videos."));
    if (ImGui::Checkbox(trId("Send live layer values", "oscOutLive"), &settings_.oscOutLive)) {
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("Sends /nyrex/out/layer/N/live with opacity, scale and speed of every playing layer as they are drawn, after LFOs, audio reaction and fades. The values change with the music, unlike the control values."));
    if (ImGui::Checkbox(trId("Send every change of a control", "oscOutAll"), &settings_.oscOutAllChanges)) {
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("Sends /nyrex/out/ followed by the control name, for example /nyrex/out/layer/1/opacity, whenever a value changes. Controllers with motor faders or lit buttons can follow the show this way. Checks a few hundred controls per frame, so a change can take a moment to go out."));
    ImGui::EndDisabled();
    if (settings_.oscOutEnabled && settings_.oscOutHost != "127.0.0.1" && settings_.oscOutHost != "localhost") {
        ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s", tr("Data is sent to another address. Only use addresses in a network you trust."));
    }

    ImGui::Spacing();
    if (!settings_.oscOutEnabled) {
        ImGui::TextDisabled("%s", tr("OSC output is off"));
    } else if (oscOut_.sending()) {
        ImGui::TextColored(kGood, "%s%s:%d", tr("Sending to "), settings_.oscOutHost.c_str(), settings_.oscOutPort);
        ImGui::SameLine();
        ImGui::TextDisabled("(%llu %s)", oscOut_.packets(), tr("packets"));
    } else if (!oscOut_.error().empty()) {
        ImGui::TextColored(kBad, "%s", trMessage(oscOut_.error()).c_str());
    }

    if (ImGui::TreeNode(trId("Parameters to send", "oscOutParams"))) {
        ui::helpText(tr("Each parameter sends the 0 to 1 value of one control as /nyrex/out/param/<name>."));
        const auto& targets = controlTargets();
        int removeIndex = -1;
        for (size_t i = 0; i < settings_.oscOutParams.size(); ++i) {
            OscOutParam& param = settings_.oscOutParams[i];
            ImGui::PushID(static_cast<int>(i));
            char name[40] = {};
            utf::copyTo(name, param.name);
            ImGui::SetNextItemWidth(ui::px(120.0f));
            ImGui::InputText("##name", name, sizeof(name));
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                std::string clean;
                for (const char* c = name; *c; ++c) {
                    if (validOscParamName(std::string(1, *c))) {
                        clean += *c;
                    }
                }
                param.name = clean.empty() ? "param" : utf::cut(clean, 32);
                persist();
            }
            ImGui::SameLine();
            const int index = controlTargetIndex(param.target);
            const std::string label = index < 0 ? param.target : targetLabel(targets[static_cast<size_t>(index)]);
            if (ImGui::Button((label + "##pick").c_str(), ImVec2(std::max(120.0f, ImGui::GetContentRegionAvail().x - 70.0f), 0.0f))) {
                oscOutPick_ = static_cast<int>(i);
                oscOutFilter_[0] = '\0';
                ImGui::OpenPopup("##pickOutTarget");
            }
            ui::sameLineIfRoom(ui::buttonWidth(tr("Remove")));
            if (ImGui::SmallButton(tr("Remove"))) {
                removeIndex = static_cast<int>(i);
            }
            ImGui::TextDisabled("/nyrex/out/param/%s", param.name.c_str());
            ImGui::PopID();
        }
        if (removeIndex >= 0) {
            settings_.oscOutParams.erase(settings_.oscOutParams.begin() + removeIndex);
            persist();
        }
        ImGui::BeginDisabled(settings_.oscOutParams.size() >= kOscMaxParams);
        if (ImGui::Button(trId("Add parameter", "oscOutAdd"))) {
            settings_.oscOutParams.push_back({"param" + std::to_string(settings_.oscOutParams.size() + 1), "master/level"});
            persist();
        }
        ImGui::EndDisabled();

        ui::setNextWindowSize(ImVec2(420.0f, 360.0f), ImGuiCond_Appearing);
        if (ImGui::BeginPopup("##pickOutTarget")) {
            ImGui::TextColored(ui::kAccent, "%s", tr("Choose the value to send"));
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::IsWindowAppearing()) {
                ImGui::SetKeyboardFocusHere();
            }
            ImGui::InputTextWithHint("##pickOutFilter", tr("Search"), oscOutFilter_, sizeof(oscOutFilter_));
            std::vector<int> shown = targetsMatching(oscOutFilter_);
            std::erase_if(shown, [&targets](int index) { return targets[static_cast<size_t>(index)].kind == ControlKind::Trigger; });
            ImGui::BeginChild("pickOutList", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders);
            ImGuiListClipper clipper;
            clipper.Begin(static_cast<int>(shown.size()));
            while (clipper.Step()) {
                for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
                    const int index = shown[static_cast<size_t>(row)];
                    ImGui::PushID(row);
                    if (ImGui::Selectable(targetName(index).c_str()) && oscOutPick_ >= 0 && oscOutPick_ < static_cast<int>(settings_.oscOutParams.size())) {
                        settings_.oscOutParams[static_cast<size_t>(oscOutPick_)].target = targets[static_cast<size_t>(index)].id;
                        persist();
                        ImGui::CloseCurrentPopup();
                    }
                    ImGui::PopID();
                }
            }
            ImGui::EndChild();
            ImGui::EndPopup();
        }
        ImGui::TreePop();
    }
}

void App::drawOscSection() {
    auto persist = [this]() { saveSettings(settings_); };
    if (ImGui::Checkbox(trId("Receive OSC messages", "oscEnable"), &settings_.oscEnabled)) {
        persist();
    }
    ImGui::BeginDisabled(!settings_.oscEnabled);
    ui::fieldLabel("Port");
    int port = settings_.oscPort;
    ImGui::SetNextItemWidth(ui::rowFieldWidth());
    ImGui::InputInt("##oscPort", &port, 0, 0);
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        settings_.oscPort = std::clamp(port, 1, 65535);
        persist();
    }
    if (ImGui::Checkbox(trId("Accept messages from other computers", "oscRemote"), &settings_.oscAllowRemote)) {
        persist();
    }
    ImGui::BeginDisabled(!settings_.oscAllowRemote);
    if (ImGui::Checkbox(trId("Announce in the network (Zeroconf/Bonjour)", "oscZeroconf"), &settings_.oscZeroconf)) {
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("Lets apps like TouchOSC or Lemur find NyrexVJ in their list of OSC hosts. Uses mDNS on port 5353 and only works while messages from other computers are accepted."));
    ImGui::EndDisabled();
    if (ImGui::Checkbox(trId("OSCQuery: show all controls to other apps", "oscQuery"), &settings_.oscQueryEnabled)) {
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("Apps like TouchOSC, Chataigne or Vezér read the list of all controls with their names and values from this port and can then build their controls by themselves. Other computers can only reach it while messages from other computers are accepted."));
    ui::sameLineIfRoom(ui::px(90.0f));
    ImGui::SetNextItemWidth(ui::px(90.0f));
    if (ImGui::InputInt("##oscQueryPort", &settings_.oscQueryPort, 0, 0)) {
        settings_.oscQueryPort = std::clamp(settings_.oscQueryPort, 1024, 65535);
        persist();
    }
    if (oscQuery_.running()) {
        ImGui::TextColored(kGood, tr("OSCQuery on port %d, %llu requests answered"), oscQuery_.port(), oscQuery_.answered());
    } else if (settings_.oscQueryEnabled && !oscQueryError_.empty()) {
        ImGui::TextColored(kBad, "%s", trMessage(oscQueryError_).c_str());
    }
    if (oscAnnounce_.running()) {
        ImGui::TextColored(kGood, "%s %s", tr("Announced as"), oscAnnounce_.service().instance.c_str());
    } else if (settings_.oscZeroconf && !oscAnnounceError_.empty()) {
        ImGui::TextColored(kBad, "%s", trMessage(oscAnnounceError_).c_str());
    }
    ImGui::EndDisabled();
    if (settings_.oscEnabled && settings_.oscAllowRemote) {
        ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s", tr("Anyone on your network can then control NyrexVJ. Only turn this on in a network you trust."));
    }

    ImGui::Spacing();
    const bool wanted = settings_.oscEnabled || oscOverridePort_ > 0;
    if (!wanted) {
        ImGui::TextDisabled("%s", tr("OSC is off"));
    } else if (control_.oscListening()) {
        ImGui::TextColored(kGood, "%s%d", tr("Listening on port "), control_.oscPort());
    } else if (!control_.oscError().empty()) {
        ImGui::TextColored(kBad, "%s", trMessage(control_.oscError()).c_str());
    }
    if (wanted) {
        if (control_.lastOsc().empty()) {
            ImGui::TextDisabled("%s", tr("Nothing received yet"));
        } else {
            ImGui::TextDisabled("%s: %s", tr("Last message"), control_.lastOsc().c_str());
            ImGui::SameLine();
            ImGui::TextDisabled("(%llu)", control_.oscCount());
        }
    }

    if (ImGui::TreeNode(trId("OSC addresses", "oscAddresses"))) {
        ui::helpText(tr("Every address starts with /nyrex/. Send a value from 0 to 1. Click an address to copy it."));
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputTextWithHint("##oscFilter", tr("Search"), targetFilter_, sizeof(targetFilter_));
        const auto& targets = controlTargets();
        const std::vector<int>& shown = targetsMatching(targetFilter_);
        ImGui::BeginChild("oscList", ImVec2(0.0f, ui::px(190.0f)), ImGuiChildFlags_Borders);
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(shown.size()));
        while (clipper.Step()) {
            for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
                const ControlTarget& target = targets[static_cast<size_t>(shown[static_cast<size_t>(row)])];
                ImGui::PushID(row);
                const std::string address = "/nyrex/" + target.id;
                if (ImGui::Selectable(address.c_str())) {
                    ImGui::SetClipboardText(address.c_str());
                    toast(tr("Copied"));
                }
                ImGui::SameLine(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - 70.0f);
                ImGui::TextDisabled("%s", kindLabel(target.kind));
                ImGui::PopID();
            }
        }
        ImGui::EndChild();
        ImGui::TreePop();
    }
}

void App::drawMidiSection() {
    auto persist = [this]() { saveSettings(settings_); };
    const std::vector<std::string>& devices = control_.midiDevices();
    ui::fieldLabel(tr("Device"));
    const float refresh = ui::buttonWidth(tr("Refresh devices"));
    ImGui::SetNextItemWidth(ui::rowFieldWidthBeside(refresh));
    const bool anyDevice = settings_.midiDevice == ControlSystem::kAnyMidiDevice;
    const std::string current = settings_.midiDevice.empty() ? std::string(tr("None")) : (anyDevice ? std::string(tr("All devices")) : settings_.midiDevice);
    if (ui::beginCombo("##midiDevice", current.c_str())) {
        if (ImGui::IsWindowAppearing()) {
            control_.refreshMidiDevices();
        }
        if (ImGui::Selectable(tr("None"), settings_.midiDevice.empty())) {
            settings_.midiDevice.clear();
            persist();
        }
        if (ImGui::Selectable(tr("All devices"), anyDevice)) {
            settings_.midiDevice = ControlSystem::kAnyMidiDevice;
            persist();
        }
        for (size_t i = 0; i < devices.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));
            if (ImGui::Selectable(devices[i].c_str(), devices[i] == settings_.midiDevice)) {
                settings_.midiDevice = devices[i];
                persist();
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    ui::besideField(refresh);
    if (ImGui::Button(trId("Refresh devices", "midiRefresh"))) {
        control_.refreshMidiDevices();
    }

    if (control_.midiRunning()) {
        ImGui::TextColored(kGood, "%s%s", tr("Receiving from "), anyDevice ? tr("All devices") : settings_.midiDevice.c_str());
    } else if (!control_.midiError().empty()) {
        ImGui::TextColored(kBad, "%s", trMessage(control_.midiError()).c_str());
        ImGui::TextDisabled("%s", tr("It connects by itself as soon as it is plugged in."));
    } else if (devices.empty()) {
        ImGui::TextDisabled("%s", tr("No MIDI devices found"));
    } else {
        ImGui::TextDisabled("%s", tr("MIDI is off"));
    }
    if (!control_.lastMidi().empty()) {
        ImGui::TextDisabled("%s: %s", tr("Last message"), control_.lastMidi().c_str());
        ImGui::SameLine();
        ImGui::TextDisabled("(%llu)", control_.midiCount());
    }

    {
        int middle = settings_.midiMiddleC4 ? 1 : 0;
        const char* names[] = {tr("Middle C is C3"), tr("Middle C is C4")};
        ImGui::SetNextItemWidth(ui::px(200.0f));
        if (ui::combo(tr("Note names"), &middle, names, 2)) {
            settings_.midiMiddleC4 = middle == 1;
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("MIDI note 60 is called C3 in many DJ and VJ programs and C4 in others. This only changes how notes are named."));
    }
    if (ImGui::Checkbox(trId("Faders pick up the value first", "midiPickup"), &settings_.midiPickup)) {
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("A fader or knob only takes over when it reaches the current value, so nothing jumps after a page change or after moving the control with the mouse."));
    ImGui::Spacing();
    if (ImGui::Checkbox(trId("Send feedback to the controller", "midiFeedback"), &settings_.midiFeedback)) {
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("Lights pads and moves faders on a controller that has an output port. Pads light while their clip, column, deck or switch is active, faders follow the value."));
    if (!control_.midiOutSupported()) {
        ImGui::TextDisabled("%s", tr("MIDI feedback works on Windows and macOS."));
    }
    ImGui::BeginDisabled(!settings_.midiFeedback || !control_.midiOutSupported());
    ui::fieldLabel(tr("Feedback device"));
    ImGui::SetNextItemWidth(ui::rowFieldWidthBeside(refresh));
    const std::vector<std::string>& outputs = control_.midiOutDevices();
    const std::string currentOut = settings_.midiOutDevice.empty() ? std::string(tr("None")) : settings_.midiOutDevice;
    if (ui::beginCombo("##midiOutDevice", currentOut.c_str())) {
        if (ImGui::IsWindowAppearing()) {
            control_.refreshMidiOutDevices();
        }
        if (ImGui::Selectable(tr("None"), settings_.midiOutDevice.empty())) {
            settings_.midiOutDevice.clear();
            persist();
        }
        for (size_t i = 0; i < outputs.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));
            if (ImGui::Selectable(outputs[i].c_str(), outputs[i] == settings_.midiOutDevice)) {
                settings_.midiOutDevice = outputs[i];
                persist();
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    ui::besideField(refresh);
    if (ImGui::Button(trId("Refresh devices", "midiOutRefresh"))) {
        control_.refreshMidiOutDevices();
    }
    ImGui::EndDisabled();
    if (settings_.midiFeedback && control_.midiOutSupported()) {
        if (control_.midiOutOpen()) {
            ImGui::TextColored(kGood, "%s%s", tr("Sending feedback to "), settings_.midiOutDevice.c_str());
        } else if (!control_.midiOutError().empty()) {
            ImGui::TextColored(kBad, "%s", trMessage(control_.midiOutError()).c_str());
        } else if (settings_.midiOutDevice.empty()) {
            ImGui::TextDisabled("%s", tr("Choose the device that receives the feedback"));
        }
    }
}

void App::drawProfilesSection() {
    ui::helpText(tr("A profile saves all your mappings under a name, so you can switch controllers or share the file. Loading a profile replaces the current mappings."));
    ImGui::SetNextItemWidth(ui::px(220.0f));
    ImGui::InputTextWithHint("##profileName", tr("Profile name"), profileName_, sizeof(profileName_));
    ui::sameLineIfRoom(ui::buttonWidth(trId("Save profile", "profileSave")));
    bool saved = false;
    if (ImGui::Button(trId("Save profile", "profileSave"))) {
        std::string error;
        if (control_.saveProfile(profileName_, error)) {
            saved = true;
            profileMessage_ = tr("Profile saved");
            profileMessageGood_ = true;
        } else {
            profileMessage_ = trMessage(error);
            profileMessageGood_ = false;
        }
    }
    ImGui::TextDisabled("%s", tr("Ready-made profiles"));
    for (const std::string& name : builtinControllerProfiles()) {
        ImGui::PushID(name.c_str());
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(name.c_str());
        ImGui::SameLine(ui::px(260.0f));
        if (ImGui::SmallButton(trId("Load", "builtinProfileLoad"))) {
            if (control_.useBuiltinProfile(name)) {
                profileMessage_ = std::string(tr("Profile loaded")) + ": " + name;
                profileMessageGood_ = true;
            }
        }
        ImGui::SetItemTooltip("%s", tr("Replaces your MIDI mappings with this layout. Clip pads, faders and scene buttons are set up for 8 layers. Save it as your own profile to change it."));
        ImGui::PopID();
    }
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("The profiles for the APC mini mk2 and the Launchpads follow the manufacturer documents and were not tried on the devices. Turn on feedback so that the pads light up."));
    ImGui::PopTextWrapPos();
    ImGui::TextDisabled("%s", tr("Your profiles"));
    static std::vector<std::string> profiles;
    static double profilesAt = -10.0;
    if (ImGui::GetTime() - profilesAt > 2.0 || saved) {
        profiles = control_.listProfiles();
        profilesAt = ImGui::GetTime();
    }
    for (size_t i = 0; i < profiles.size(); ++i) {
        ImGui::PushID(static_cast<int>(i));
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(profiles[i].c_str());
        ImGui::SameLine(ui::px(260.0f));
        if (ImGui::SmallButton(trId("Load", "profileLoad"))) {
            std::string error;
            if (control_.loadProfile(profiles[i], error)) {
                profileMessage_ = tr("Profile loaded");
                profileMessageGood_ = true;
                utf::copyTo(profileName_, profiles[i]);
            } else {
                profileMessage_ = trMessage(error);
                profileMessageGood_ = false;
            }
        }
        ImGui::PopID();
    }
    if (profiles.empty()) {
        ImGui::TextDisabled("%s", tr("No profiles yet"));
    }
    if (!profileMessage_.empty()) {
        ImGui::TextColored(profileMessageGood_ ? kGood : kBad, "%s", profileMessage_.c_str());
    }
    ImGui::TextDisabled("%s", ControlSystem::profileDirectory().string().c_str());
}

void App::drawControlPageSwitch(bool keys) {
    ui::fieldLabel(keys ? tr("Key page") : tr("MIDI page"));
    ImGui::PushID(keys ? "keyPages" : "midiPages");
    for (int p = 1; p <= kControlPages; ++p) {
        if (p > 1) {
            ImGui::SameLine(0.0f, 2.0f);
        }
        const bool active = controlHost_.controlPage(keys) == p;
        if (active) {
            ImGui::PushStyleColor(ImGuiCol_Button, ui::kAccentDim);
        }
        if (ImGui::SmallButton(std::to_string(p).c_str())) {
            controlHost_.changeControlPage(keys, p);
        }
        if (active) {
            ImGui::PopStyleColor();
        }
    }
    ImGui::PopID();
    ImGui::SetItemTooltip("%s", tr("Mappings set to All pages always work. The others only work on their page. Switch pages with these buttons or with the controls MIDI page and Key page."));
}

bool App::drawBindingPage(int& page) {
    ImGui::SetNextItemWidth(ui::px(160.0f));
    const std::string current = page <= 0 ? std::string(tr("All pages")) : std::string(tr("Page")) + " " + std::to_string(page);
    bool changed = false;
    if (ui::beginCombo(tr("Page"), current.c_str())) {
        for (int p = 0; p <= kControlPages; ++p) {
            const std::string label = p == 0 ? std::string(tr("All pages")) : std::string(tr("Page")) + " " + std::to_string(p);
            if (ImGui::Selectable(label.c_str(), page == p)) {
                page = p;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

void App::drawBindingsSection() {
    drawControlPageSwitch(false);
    if (ImGui::Button(trId("Add mapping", "mapAdd"))) {
        targetFilter_[0] = '\0';
        ImGui::OpenPopup("##pickTarget");
    }

    ui::setNextWindowSize(ImVec2(420.0f, 360.0f), ImGuiCond_Appearing);
    if (ImGui::BeginPopup("##pickTarget")) {
        ImGui::TextColored(ui::kAccent, "%s", tr("Choose what to control"));
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::IsWindowAppearing()) {
            ImGui::SetKeyboardFocusHere();
        }
        ImGui::InputTextWithHint("##pickFilter", tr("Search"), targetFilter_, sizeof(targetFilter_));
        const auto& targets = controlTargets();
        const std::vector<int>& shown = targetsMatching(targetFilter_);
        ImGui::BeginChild("pickList", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders);
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(shown.size()));
        while (clipper.Step()) {
            for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
                const int index = shown[static_cast<size_t>(row)];
                ImGui::PushID(row);
                if (ImGui::Selectable(targetName(index).c_str())) {
                    control_.startLearn(-1, targets[static_cast<size_t>(index)].id);
                    ImGui::CloseCurrentPopup();
                }
                ImGui::SameLine(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - 70.0f);
                ImGui::TextDisabled("%s", kindLabel(targets[static_cast<size_t>(index)].kind));
                ImGui::PopID();
            }
        }
        ImGui::EndChild();
        ImGui::EndPopup();
    }

    std::vector<MidiBinding>& bindings = control_.bindings();
    if (bindings.empty()) {
        ImGui::Spacing();
        ImGui::TextWrapped("%s", tr("No mappings yet. Add one, pick what it controls, then move a knob or press a key on your controller."));
        return;
    }

    ImGui::Spacing();
    int removeIndex = -1;
    if (ImGui::BeginTable("bindings", 7, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn(tr("Source"), ImGuiTableColumnFlags_WidthFixed, ui::px(120.0f));
        ImGui::TableSetupColumn(tr("Controls"), ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn(tr("Mode"), ImGuiTableColumnFlags_WidthFixed, ui::px(108.0f));
        ImGui::TableSetupColumn(tr("Range"), ImGuiTableColumnFlags_WidthFixed, ui::px(112.0f));
        ImGui::TableSetupColumn(tr("Invert"), ImGuiTableColumnFlags_WidthFixed, ui::px(58.0f));
        ImGui::TableSetupColumn("##learn", ImGuiTableColumnFlags_WidthFixed, ui::px(64.0f));
        ImGui::TableSetupColumn("##remove", ImGuiTableColumnFlags_WidthFixed, ui::px(80.0f));
        ImGui::TableHeadersRow();
        for (size_t i = 0; i < bindings.size(); ++i) {
            MidiBinding& binding = bindings[i];
            ImGui::PushID(static_cast<int>(i));
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            const std::string kind = binding.kind == MidiKind::ControlChange ? "CC" : "Note";
            const std::string channel = binding.channel == 0 ? std::string(tr("any")) : std::to_string(binding.channel);
            if (binding.kind == MidiKind::ControlChange) {
                ImGui::Text("%s %d  ch %s", kind.c_str(), binding.number, channel.c_str());
            } else {
                ImGui::Text("%s %d (%s)  ch %s", kind.c_str(), binding.number, midiNoteName(binding.number, settings_.midiMiddleC4).c_str(), channel.c_str());
            }
            if (control_.midiWaiting(i)) {
                ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s", tr("waits for the value"));
            }
            ImGui::TableNextColumn();
            if (binding.mode == MidiMode::Cycle) {
                ImGui::Text(tr("Steps through %d targets"), static_cast<int>(binding.options.size()));
            } else {
                ImGui::TextUnformatted(targetLabelById(binding.target).c_str());
            }
            ImGui::TableNextColumn();
            {
                const char* modes[kMidiModeCount] = {tr("Automatic"), tr("Toggle"), tr("Hold"), tr("Set value"), tr("Endless knob"), tr("Step through")};
                ImGui::SetNextItemWidth(-FLT_MIN);
                if (ui::beginCombo("##midiMode", modes[static_cast<int>(binding.mode)])) {
                    for (int m = 0; m < kMidiModeCount; ++m) {
                        if (ImGui::Selectable(modes[m], static_cast<int>(binding.mode) == m)) {
                            binding.mode = static_cast<MidiMode>(m);
                            if (binding.mode == MidiMode::Cycle && binding.options.empty() && !binding.target.empty()) {
                                binding.options.push_back(binding.target);
                            }
                            control_.markDirty();
                        }
                    }
                    ImGui::EndCombo();
                }
                ImGui::SetItemTooltip("%s", tr("Automatic: knobs set the value, keys press. Toggle: every press switches between on and off. Hold: on while held. Set value: a press sets one value. Endless knob: a relative encoder moves the value up or down. Step through: every press starts the next of several targets. Right click for more settings."));
                if (ImGui::BeginPopupContextItem("##midiModeMore")) {
                    if (drawBindingPage(binding.page)) {
                        control_.markDirty();
                    }
                    if (binding.mode == MidiMode::Auto) {
                        ImGui::SetNextItemWidth(ui::px(160.0f));
                        if (ImGui::SliderFloat(tr("Curve"), &binding.curve, kMinMidiCurve, kMaxMidiCurve, "%.2f", ImGuiSliderFlags_Logarithmic)) {
                            control_.markDirty();
                        }
                        ImGui::SetItemTooltip("%s", tr("1 is straight. Above 1 the knob is finer at the bottom, below 1 finer at the top. Invert turns the direction around."));
                    }
                    if (binding.kind == MidiKind::Note) {
                        if (ImGui::Checkbox(tr("Use velocity"), &binding.velocity)) {
                            control_.markDirty();
                        }
                    }
                    if (binding.mode == MidiMode::Value) {
                        ImGui::SetNextItemWidth(ui::px(160.0f));
                        if (ImGui::SliderFloat(tr("Value"), &binding.fixed, 0.0f, 1.0f, "%.2f")) {
                            control_.markDirty();
                        }
                    }
                    if (binding.mode == MidiMode::Relative) {
                        ImGui::SetNextItemWidth(ui::px(160.0f));
                        if (ImGui::SliderFloat(tr("Step"), &binding.step, 0.001f, 0.25f, "%.3f", ImGuiSliderFlags_Logarithmic)) {
                            control_.markDirty();
                        }
                        const char* encoders[kMidiEncoderCount] = {tr("Two's complement (1 / 127)"), tr("Sign bit (1 / 65)"), tr("Offset (65 / 63)"), tr("Automatic")};
                        int encoder = static_cast<int>(binding.encoder);
                        ImGui::SetNextItemWidth(ui::px(220.0f));
                        if (ImGui::Combo(tr("Knob sends"), &encoder, encoders, kMidiEncoderCount)) {
                            binding.encoder = static_cast<MidiEncoder>(std::clamp(encoder, 0, kMidiEncoderCount - 1));
                            control_.markDirty();
                        }
                        ImGui::SetItemTooltip("%s", tr("The values for one step to the right and one step to the left. Learn finds this out by itself when you turn the knob to the right."));
                    }
                    if (binding.mode == MidiMode::Cycle) {
                        const char* orders[kMidiCycleOrderCount] = {tr("Next"), tr("Previous"), tr("Random")};
                        int order = static_cast<int>(binding.cycleOrder);
                        ImGui::SetNextItemWidth(ui::px(160.0f));
                        if (ImGui::Combo(tr("Order"), &order, orders, kMidiCycleOrderCount)) {
                            binding.cycleOrder = static_cast<MidiCycleOrder>(order);
                            control_.markDirty();
                        }
                        int dropOption = -1;
                        for (size_t o = 0; o < binding.options.size(); ++o) {
                            ImGui::PushID(static_cast<int>(o));
                            ImGui::TextUnformatted(targetLabelById(binding.options[o]).c_str());
                            ui::sameLineIfRoom(ui::buttonWidth(tr("Remove")));
                            if (ImGui::SmallButton(tr("Remove"))) {
                                dropOption = static_cast<int>(o);
                            }
                            ImGui::PopID();
                        }
                        if (dropOption >= 0) {
                            binding.options.erase(binding.options.begin() + dropOption);
                            control_.markDirty();
                        }
                        static char optionFilter[64] = {};
                        ImGui::SetNextItemWidth(ui::px(200.0f));
                        ImGui::InputTextWithHint("##optionFilter", tr("Add a target..."), optionFilter, sizeof(optionFilter));
                        if (optionFilter[0] != '\0' && binding.options.size() < kMaxMidiCycleOptions) {
                            const std::vector<int>& shown = targetsMatching(optionFilter);
                            for (size_t row = 0; row < shown.size() && row < 12; ++row) {
                                ImGui::PushID(shown[row]);
                                if (ImGui::Selectable(targetName(shown[row]).c_str())) {
                                    binding.options.push_back(controlTargets()[static_cast<size_t>(shown[row])].id);
                                    optionFilter[0] = '\0';
                                    control_.markDirty();
                                }
                                ImGui::PopID();
                            }
                        }
                    }
                    ImGui::Separator();
                    ImGui::TextDisabled("%s", tr("Feedback values for the lights of the controller"));
                    if (ImGui::BeginTable("##lights", 3, ImGuiTableFlags_SizingFixedFit)) {
                        ImGui::TableSetupColumn(tr("State"), ImGuiTableColumnFlags_WidthFixed, ui::px(90.0f));
                        ImGui::TableSetupColumn(tr("Value"), ImGuiTableColumnFlags_WidthFixed, ui::px(130.0f));
                        ImGui::TableSetupColumn(tr("Channel"), ImGuiTableColumnFlags_WidthFixed, ui::px(130.0f));
                        ImGui::TableHeadersRow();
                        const char* states[] = {tr("Empty"), tr("Loaded"), tr("Playing"), tr("Waiting")};
                        int* colors[] = {&binding.colorEmpty, &binding.colorOff, &binding.colorOn, &binding.colorWaiting};
                        for (size_t light = 0; light < 4; ++light) {
                            ImGui::PushID(static_cast<int>(light));
                            ImGui::TableNextRow();
                            ImGui::TableNextColumn();
                            ImGui::AlignTextToFramePadding();
                            ImGui::TextUnformatted(states[light]);
                            ImGui::TableNextColumn();
                            ImGui::SetNextItemWidth(-FLT_MIN);
                            if (ImGui::SliderInt("##lightValue", colors[light], light == 3 ? -1 : 0, 127, light == 3 && binding.colorWaiting < 0 ? tr("blinks") : "%d")) {
                                control_.markDirty();
                            }
                            ImGui::TableNextColumn();
                            ImGui::SetNextItemWidth(-FLT_MIN);
                            int& lightChannel = binding.lightChannels[light];
                            if (ImGui::SliderInt("##lightChannel", &lightChannel, 0, 16, lightChannel == 0 ? "-" : "%d")) {
                                control_.markDirty();
                            }
                            ImGui::PopID();
                        }
                        ImGui::EndTable();
                    }
                    ImGui::TextDisabled("%s", tr("Some controllers choose brightness, blinking or pulsing with the MIDI channel."));
                    ImGui::EndPopup();
                }
            }
            ImGui::TableNextColumn();
            if (drawRange("##midiRange", binding.low, binding.high)) {
                control_.markDirty();
            }
            ImGui::TableNextColumn();
            bool inverted = binding.low > binding.high;
            if (ImGui::Checkbox("##invert", &inverted)) {
                std::swap(binding.low, binding.high);
                control_.markDirty();
            }
            ImGui::TableNextColumn();
            if (ImGui::SmallButton(trId("Learn", "mapLearn"))) {
                control_.startLearn(static_cast<int>(i), binding.target);
            }
            ImGui::TableNextColumn();
            if (ImGui::SmallButton(trId("Remove", "mapRemove"))) {
                removeIndex = static_cast<int>(i);
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    if (removeIndex >= 0) {
        control_.removeBinding(static_cast<size_t>(removeIndex));
    }
}

void App::drawDmxInputSection() {
    auto persist = [this]() { saveSettings(settings_); };
    const ImVec4 warn(1.0f, 0.65f, 0.2f, 1.0f);
    if (ImGui::Checkbox(trId("Receive DMX over Art-Net", "dmxInEnable"), &settings_.dmxInEnabled)) {
        persist();
    }
    ImGui::BeginDisabled(!settings_.dmxInEnabled);
    ui::fieldLabel("Port");
    int port = settings_.dmxInPort;
    ImGui::SetNextItemWidth(ui::rowFieldWidth());
    ImGui::InputInt("##dmxInPort", &port, 0, 0);
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        settings_.dmxInPort = std::clamp(port, 1, 65535);
        persist();
    }
    if (ImGui::Checkbox(trId("Accept packets from other computers", "dmxInRemote"), &settings_.dmxInAllowRemote)) {
        persist();
    }
    ImGui::EndDisabled();
    if (settings_.dmxInEnabled && settings_.dmxInAllowRemote) {
        ImGui::TextColored(warn, "%s", tr("Anyone on your network can then control NyrexVJ. Only turn this on in a network you trust."));
    }
    ImGui::TextDisabled("%s", tr("This only receives. It is separate from the Art-Net output and sends nothing back. Universes are the Art-Net numbers 0 to 32767. A control stays where it is until its channel changes."));

    ImGui::Spacing();
    if (!settings_.dmxInEnabled) {
        ImGui::TextDisabled("%s", tr("DMX input is off"));
    } else if (control_.dmxListening()) {
        ImGui::TextColored(kGood, "%s%d", tr("Listening on port "), control_.dmxPort());
        char counts[160];
        std::snprintf(counts, sizeof(counts), tr("%llu packets, %llu other packets, %llu changes"), control_.dmxPackets(), control_.dmxRejected(), control_.dmxChanges());
        ImGui::TextDisabled("%s", counts);
        if (control_.dmxIgnored() > 0) {
            ImGui::TextColored(warn, "%s", tr("More than 16 universes arrive. The extra ones cannot be learned, mappings still work."));
        }
    } else if (!control_.dmxError().empty()) {
        ImGui::TextColored(kBad, "%s", trMessage(control_.dmxError()).c_str());
    }
    for (const DmxIssue& issue : control_.dmxLoops()) {
        const std::string text = std::string(tr(issue.text.c_str())) + tr(issue.detail.c_str());
        ImGui::TextColored(issue.error ? kBad : warn, "%s", text.c_str());
    }
    if (control_.dmxDamaged()) {
        ImGui::TextColored(kBad, "%s", tr("dmxinput.json was damaged. A copy was kept as dmxinput.json.damaged and the list is empty."));
    } else if (control_.dmxSkipped() > 0) {
        ImGui::TextColored(warn, "%s%d", tr("Mappings skipped when the file was read: "), control_.dmxSkipped());
    }

    ImGui::Spacing();
    if (control_.dmxLearning() && !ImGui::IsPopupOpen("##pickDmxTarget")) {
        ImGui::BeginChild("dmxLearnBox", ImVec2(0.0f, ui::px(52.0f)), ImGuiChildFlags_Borders);
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(ui::kAccent, "%s", tr("Move a fader on your DMX controller for"));
        ImGui::SameLine();
        ImGui::Text("%s", targetLabelById(control_.dmxLearnTarget()).c_str());
        ImGui::SameLine(std::max(ImGui::GetCursorPosX() + ui::px(16.0f), ImGui::GetWindowWidth() - ui::px(110.0f)));
        if (ImGui::Button(trId("Cancel", "dmxLearnCancel"), ImVec2(ui::px(90.0f), 0.0f))) {
            control_.cancelDmxLearn();
        }
        ImGui::EndChild();
        if (!control_.dmxListening()) {
            ImGui::TextColored(warn, "%s", tr("The DMX input is not listening, so nothing can be learned."));
        }
    }
    if (!control_.dmxLearnMessage().empty()) {
        ImGui::TextColored(warn, "%s", trMessage(control_.dmxLearnMessage()).c_str());
        ui::sameLineIfRoom(ui::buttonWidth(trId("OK", "dmxLearnOk")));
        if (ImGui::SmallButton(trId("OK", "dmxLearnOk"))) {
            control_.clearDmxLearnMessage();
        }
    }

    ImGui::BeginDisabled(control_.dmxBindings().size() >= kDmxInMaxBindings);
    if (ImGui::Button(trId("Add DMX mapping", "dmxAdd"))) {
        dmxPickByHand_ = false;
        targetFilter_[0] = '\0';
        ImGui::OpenPopup("##pickDmxTarget");
    }
    ui::sameLineIfRoom(ui::buttonWidth(trId("Add by number", "dmxAddByHand")));
    if (ImGui::Button(trId("Add by number", "dmxAddByHand"))) {
        dmxPickByHand_ = true;
        targetFilter_[0] = '\0';
        ImGui::OpenPopup("##pickDmxTarget");
    }
    ImGui::EndDisabled();

    ui::setNextWindowSize(ImVec2(420.0f, 360.0f), ImGuiCond_Appearing);
    if (ImGui::BeginPopup("##pickDmxTarget")) {
        ImGui::TextColored(ui::kAccent, "%s", tr("Choose what to control"));
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::IsWindowAppearing()) {
            ImGui::SetKeyboardFocusHere();
        }
        ImGui::InputTextWithHint("##pickDmxFilter", tr("Search"), targetFilter_, sizeof(targetFilter_));
        const auto& targets = controlTargets();
        const std::vector<int>& shown = targetsMatching(targetFilter_);
        ImGui::BeginChild("pickDmxList", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders);
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(shown.size()));
        while (clipper.Step()) {
            for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
                const int index = shown[static_cast<size_t>(row)];
                ImGui::PushID(row);
                if (ImGui::Selectable(targetName(index).c_str())) {
                    const std::string& id = targets[static_cast<size_t>(index)].id;
                    if (dmxPickByHand_) {
                        DmxBinding binding;
                        binding.target = id;
                        std::string error;
                        for (int channel = 1; channel <= kDmxInChannels; ++channel) {
                            binding.channel = channel;
                            if (dmxBlockingBinding(control_.dmxBindings(), binding, -1) < 0) {
                                break;
                            }
                        }
                        if (!control_.addDmxBinding(binding, error)) {
                            this->warn(trMessage(error));
                        }
                    } else {
                        control_.startDmxLearn(-1, id);
                    }
                    ImGui::CloseCurrentPopup();
                }
                ImGui::SameLine(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - 70.0f);
                ImGui::TextDisabled("%s", kindLabel(targets[static_cast<size_t>(index)].kind));
                ImGui::PopID();
            }
        }
        ImGui::EndChild();
        ImGui::EndPopup();
    }

    std::vector<DmxBinding>& bindings = control_.dmxBindings();
    if (bindings.empty()) {
        ImGui::Spacing();
        ImGui::TextWrapped("%s", tr("No DMX mappings yet. Add one, pick what it controls, then move a fader on your DMX controller, or add it by number."));
        return;
    }

    const std::vector<DmxIssue> issues = dmxBindingIssues(bindings, control_.bindings());
    ImGui::Spacing();
    int removeIndex = -1;
    bool edited = false;
    if (ImGui::BeginTable("dmxBindings", 8, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn(tr("Universe"), ImGuiTableColumnFlags_WidthFixed, ui::px(68.0f));
        ImGui::TableSetupColumn(tr("Channel"), ImGuiTableColumnFlags_WidthFixed, ui::px(62.0f));
        ImGui::TableSetupColumn(tr("16 bit"), ImGuiTableColumnFlags_WidthFixed, ui::px(48.0f));
        ImGui::TableSetupColumn(tr("Controls"), ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn(tr("Range"), ImGuiTableColumnFlags_WidthFixed, ui::px(116.0f));
        ImGui::TableSetupColumn(tr("Invert"), ImGuiTableColumnFlags_WidthFixed, ui::px(58.0f));
        ImGui::TableSetupColumn("##dmxLearn", ImGuiTableColumnFlags_WidthFixed, ui::px(64.0f));
        ImGui::TableSetupColumn("##dmxRemove", ImGuiTableColumnFlags_WidthFixed, ui::px(80.0f));
        ImGui::TableHeadersRow();
        for (size_t i = 0; i < bindings.size(); ++i) {
            DmxBinding& binding = bindings[i];
            bool failed = false;
            bool warned = false;
            for (const DmxIssue& issue : issues) {
                if (issue.binding == static_cast<int>(i)) {
                    failed = failed || issue.error;
                    warned = warned || !issue.error;
                }
            }
            ImGui::PushID(static_cast<int>(i));
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            int universe = binding.universe;
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::InputInt("##universe", &universe, 0, 0);
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                binding.universe = std::clamp(universe, 0, kDmxInMaxUniverse);
                edited = true;
            }
            ImGui::TableNextColumn();
            int channel = binding.channel;
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::InputInt("##channel", &channel, 0, 0);
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                binding.channel = std::clamp(channel, 1, binding.wide ? kDmxInChannels - 1 : kDmxInChannels);
                edited = true;
            }
            ImGui::TableNextColumn();
            bool wide = binding.wide;
            if (ImGui::Checkbox("##wide", &wide)) {
                binding.wide = wide;
                binding.channel = std::clamp(binding.channel, 1, wide ? kDmxInChannels - 1 : kDmxInChannels);
                edited = true;
            }
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            if (failed) {
                ImGui::PushStyleColor(ImGuiCol_Text, kBad);
            } else if (warned) {
                ImGui::PushStyleColor(ImGuiCol_Text, warn);
            }
            ImGui::TextUnformatted(targetLabelById(binding.target).c_str());
            if (failed || warned) {
                ImGui::PopStyleColor();
            }
            ImGui::TableNextColumn();
            {
                const bool flipped = binding.low > binding.high;
                float from = std::min(binding.low, binding.high) * 100.0f;
                float to = std::max(binding.low, binding.high) * 100.0f;
                ImGui::SetNextItemWidth(-FLT_MIN);
                if (ImGui::DragFloatRange2("##dmxRange", &from, &to, 0.5f, 0.0f, 100.0f, "%.0f%%", "%.0f%%", ImGuiSliderFlags_AlwaysClamp)) {
                    from = std::clamp(from, 0.0f, 100.0f) / 100.0f;
                    to = std::clamp(to, 0.0f, 100.0f) / 100.0f;
                    binding.low = flipped ? to : from;
                    binding.high = flipped ? from : to;
                }
                if (ImGui::IsItemDeactivatedAfterEdit()) {
                    edited = true;
                }
                ImGui::SetItemTooltip("%s", tr("The part of the control that the DMX channel moves. 0 on the desk gives the left value, full gives the right value."));
            }
            ImGui::TableNextColumn();
            bool inverted = binding.low > binding.high;
            if (ImGui::Checkbox("##dmxInvert", &inverted)) {
                std::swap(binding.low, binding.high);
                edited = true;
            }
            ImGui::TableNextColumn();
            if (ImGui::SmallButton(trId("Learn", "dmxMapLearn"))) {
                control_.startDmxLearn(static_cast<int>(i), binding.target);
            }
            ImGui::TableNextColumn();
            if (ImGui::SmallButton(trId("Remove", "dmxMapRemove"))) {
                removeIndex = static_cast<int>(i);
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    if (removeIndex >= 0) {
        control_.removeDmxBinding(static_cast<size_t>(removeIndex));
    } else if (edited) {
        control_.markDmxDirty();
    }
    for (const DmxIssue& issue : issues) {
        const std::string text = std::string(tr(issue.text.c_str())) + tr(issue.detail.c_str());
        ImGui::TextColored(issue.error ? kBad : warn, "%s", text.c_str());
    }
}

}
