#include "app/app.hpp"

#include "app/ui_common.hpp"
#include "audio/audio_input.hpp"
#include "audio/live_sound.hpp"
#include "core/i18n.hpp"
#include "core/omt_runtime.hpp"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cstdio>
#include <string>
#include <vector>

namespace nvj {

namespace {

constexpr double kListEverySeconds = 2.0;
const ImVec4 kBad(1.0f, 0.4f, 0.3f, 1.0f);
const ImVec4 kWarn(1.0f, 0.65f, 0.2f, 1.0f);

std::string plainProgram(const std::string& program) {
    const size_t dot = program.rfind('.');
    return dot != std::string::npos && dot > 0 && program.size() - dot == 4 ? program.substr(0, dot) : program;
}

const AudioDevice* findProgram(const std::vector<AudioDevice>& devices, const std::string& program) {
    for (const AudioDevice& device : devices) {
        if (device.kind == AudioDeviceKind::Program && sameProgram(device.program, program)) {
            return &device;
        }
    }
    return nullptr;
}

std::string streamInputName(int slot) {
    return "Stream Input " + std::to_string(slot + 1);
}

std::string liveSoundName(int source) {
    return source == kLiveSoundDj ? tr("Current DJ") : streamInputName(source);
}

std::string liveSoundDjs(int source, const LineUp& lineup, int playing) {
    std::string djs;
    for (int i = 0; i < static_cast<int>(lineup.entries.size()); ++i) {
        const LineUpEntry& entry = lineup.entries[static_cast<size_t>(i)];
        if (source == kLiveSoundDj ? i == playing : entry.source == streamInputName(source)) {
            djs += (djs.empty() ? " (" : ", ") + entry.name;
        }
    }
    return djs.empty() ? djs : djs + ")";
}

std::array<bool, kLiveSoundDj + 1> liveSoundChoices(const Settings& settings, const LineUp& lineup, int chosen) {
    std::array<bool, kLiveSoundDj + 1> offered{};
    for (int slot = 0; slot < kLiveSoundSlots; ++slot) {
        const std::string& address = settings.streamInputs[static_cast<size_t>(slot)];
        if (settings.streamInputEnabled && !address.empty() && !omt::isOmtSource(address)) {
            offered[static_cast<size_t>(slot)] = true;
            offered[kLiveSoundDj] = offered[kLiveSoundDj] || std::any_of(lineup.entries.begin(), lineup.entries.end(), [slot](const LineUpEntry& entry) { return entry.source == streamInputName(slot); });
        }
    }
    if (chosen >= 0) {
        offered[static_cast<size_t>(chosen)] = true;
    }
    return offered;
}

void wrapped(const ImVec4& color, const char* text) {
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextColored(color, "%s", text);
    ImGui::PopTextWrapPos();
}

void valueBar(const char* label, float value) {
    ui::fieldLabel(label);
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 start = ImGui::GetCursorScreenPos();
    const float width = std::max(1.0f, ImGui::GetContentRegionAvail().x);
    const float height = ui::px(8.0f);
    const float top = start.y + (ImGui::GetFrameHeight() - height) * 0.5f;
    draw->AddRectFilled(ImVec2(start.x, top), ImVec2(start.x + width, top + height), IM_COL32(14, 14, 17, 255), 2.0f);
    draw->AddRectFilled(ImVec2(start.x, top), ImVec2(start.x + width * std::clamp(value, 0.0f, 1.0f), top + height), ImGui::GetColorU32(ui::kAccent), 2.0f);
    ImGui::Dummy(ImVec2(width, ImGui::GetFrameHeight()));
}

bool choiceCombo(const char* id, const char* label, const char* const* names, const char* const* shown, int count, std::string& value) {
    int current = 0;
    for (int i = 0; i < count; ++i) {
        if (value == names[i]) {
            current = i;
        }
    }
    bool changed = false;
    ui::fieldLabel(label);
    ImGui::SetNextItemWidth(ui::rowFieldWidth());
    if (ui::beginCombo(id, shown[current])) {
        for (int i = 0; i < count; ++i) {
            if (ImGui::Selectable(shown[i], current == i)) {
                value = names[i];
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

}

std::string audioDeviceLabel(const AudioDevice& device) {
    switch (device.kind) {
    case AudioDeviceKind::Program:
        return std::string(tr("Program: ")) + device.name;
    case AudioDeviceKind::System:
        return std::string(tr("System audio: ")) + device.name;
    default:
        return std::string(device.loopback ? tr("System audio: ") : tr("Input: ")) + device.name;
    }
}

const char* audioRouteTitle(int route) {
    switch (route) {
    case 0:
        return tr("Input 1");
    case 1:
        return tr("Input 2");
    case 2:
        return tr("Input 3");
    case 3:
        return tr("Input 4");
    case 4:
        return tr("Input 5");
    case 5:
        return tr("Input 6");
    case 6:
        return tr("Input 7");
    case 7:
        return tr("Input 8");
    case kAudioRouteClips:
        return tr("Sound of the clips");
    default:
        return tr("Mix of all inputs");
    }
}

std::string App::audioInputLabel(int index) const {
    const AudioSystem& input = audioHub_.input(index);
    const std::string& selected = input.selected();
    if (selected.empty()) {
        return tr("Off");
    }
    if (selected == AudioSystem::demoId()) {
        return tr("Demo signal");
    }
    const ProgramSource source = programSourceFromId(selected);
    if (source.valid()) {
        const AudioDevice* program = findProgram(input.devices(), source.program);
        const std::string name = program != nullptr ? program->name : plainProgram(source.program);
        return std::string(source.everythingElse ? tr("Everything except: ") : tr("Program: ")) + name;
    }
    if (const int live = liveSoundFromId(selected); live >= 0) {
        return std::string(tr("Live source")) + ": " + liveSoundName(live);
    }
    for (const AudioDevice& device : input.devices()) {
        if (device.id == selected) {
            return audioDeviceLabel(device);
        }
    }
    return selected;
}

std::string App::audioSourceLabel() const {
    return audioInputLabel(0);
}

void App::keepAudioListFresh(bool opened) {
    const double now = ImGui::GetTime();
    if (opened || now >= audioListAt_) {
        audioListAt_ = now + kListEverySeconds;
        audioHub_.requestDevices();
    }
}

void App::chooseAudioInput(int index, const std::string& id) {
    audioHub_.input(index).choose(id);
    if (id == AudioSystem::demoId()) {
        return;
    }
    if (index == 0) {
        settings_.audioDevice = id;
    } else {
        settings_.audioExtra[static_cast<size_t>(index - 1)].device = id;
    }
    saveSettings(settings_);
}

void App::drawAudioInputChoices(int index) {
    const AudioSystem& input = audioHub_.input(index);
    const std::string selected = input.selected();
    const ProgramSource source = programSourceFromId(selected);
    const std::vector<AudioDevice> devices = input.devices();
    keepAudioListFresh(ImGui::IsWindowAppearing());
    if (ImGui::Selectable(tr("Off"), selected.empty())) {
        chooseAudioInput(index, "");
    }
    if (index == 0 && ImGui::Selectable(tr("Demo signal"), selected == AudioSystem::demoId())) {
        chooseAudioInput(index, AudioSystem::demoId());
    }

    ui::sectionHeader(tr("One program, for example the browser"));
    const auto programRow = [&](const std::string& program, const std::string& name, const char* state) {
        ImGui::PushID(program.c_str());
        const bool current = source.valid() && sameProgram(source.program, program);
        if (ImGui::Selectable("##program", current)) {
            chooseAudioInput(index, programSourceId(program, current && source.everythingElse));
        }
        const ImVec2 min = ImGui::GetItemRectMin();
        const ImVec2 max = ImGui::GetItemRectMax();
        const float stateWidth = ImGui::CalcTextSize(state).x;
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const float textY = min.y + (max.y - min.y - ImGui::GetTextLineHeight()) * 0.5f;
        draw->PushClipRect(min, ImVec2(max.x - stateWidth - ui::px(12.0f), max.y), true);
        draw->AddText(ImVec2(min.x + ImGui::GetStyle().ItemSpacing.x * 0.5f, textY), ImGui::GetColorU32(ImGuiCol_Text), name.c_str());
        draw->PopClipRect();
        draw->AddText(ImVec2(max.x - stateWidth - ui::px(4.0f), textY), ImGui::GetColorU32(ImGuiCol_TextDisabled), state);
        ImGui::PopID();
    };
    bool anyProgram = false;
    for (const bool playing : {true, false}) {
        for (const AudioDevice& device : devices) {
            if (device.kind == AudioDeviceKind::Program && device.playing == playing) {
                anyProgram = true;
                programRow(device.program, device.name, playing ? tr("playing") : tr("Silent"));
            }
        }
    }
    if (source.valid() && findProgram(devices, source.program) == nullptr) {
        anyProgram = true;
        programRow(source.program, plainProgram(source.program), tr("not running"));
    }
    if (audioHub_.devicesKnown() && audioHub_.programSupport() != ProgramSoundSupport::Available) {
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + std::max(ui::px(260.0f), ImGui::GetContentRegionAvail().x));
        ImGui::TextDisabled("%s", trMessage(programSoundNote(audioHub_.programSupport())).c_str());
        ImGui::PopTextWrapPos();
    } else if (!anyProgram) {
        ImGui::TextDisabled("%s", tr("No program plays sound right now. Start the music, then it appears here."));
    }

    const LineUp& lineup = engine_.comp.lineup;
    const int live = liveSoundFromId(selected);
    const std::array<bool, kLiveSoundDj + 1> offered = liveSoundChoices(settings_, lineup, live);
    if (std::find(offered.begin(), offered.end(), true) != offered.end()) {
        ui::sectionHeader(tr("Live source"));
    }
    for (const int choice : {kLiveSoundDj, 0, 1, 2, 3}) {
        if (!offered[static_cast<size_t>(choice)]) {
            continue;
        }
        ImGui::PushID(choice);
        if (ImGui::Selectable((liveSoundName(choice) + liveSoundDjs(choice, lineup, playingDj())).c_str(), live == choice)) {
            chooseAudioInput(index, liveSoundId(choice));
        }
        ImGui::PopID();
    }

    for (const bool loopback : {true, false}) {
        bool header = false;
        for (const AudioDevice& device : devices) {
            if (device.kind == AudioDeviceKind::Program || device.loopback != loopback) {
                continue;
            }
            if (!header) {
                ui::sectionHeader(loopback ? tr("System audio (what your PC plays)") : tr("Inputs (microphone, line-in)"));
                header = true;
            }
            ImGui::PushID(device.id.c_str());
            if (ImGui::Selectable(device.name.c_str(), selected == device.id)) {
                chooseAudioInput(index, device.id);
            }
            ImGui::PopID();
        }
    }
    float widest = 0.0f;
    for (const char* heading : {tr("One program, for example the browser"), tr("System audio (what your PC plays)"), tr("Inputs (microphone, line-in)")}) {
        widest = std::max(widest, ImGui::CalcTextSize(heading).x);
    }
    ImGui::Dummy(ImVec2(widest + ui::px(30.0f), 0.0f));
}

void App::drawAudioInputState(int index) {
    const AudioSystem& input = audioHub_.input(index);
    const ProgramSource source = programSourceFromId(input.selected());
    if (source.valid()) {
        if (ImGui::RadioButton(trId("Only this program", "audioOnlyProgram"), !source.everythingElse) && source.everythingElse) {
            chooseAudioInput(index, programSourceId(source.program, false));
        }
        if (ImGui::RadioButton(trId("Everything except this program", "audioExceptProgram"), source.everythingElse) && !source.everythingElse) {
            chooseAudioInput(index, programSourceId(source.program, true));
        }
        ImGui::SetItemTooltip("%s", tr("Takes the whole sound of the PC but leaves this program out, for example VRChat."));
    }
    if (input.opening()) {
        ImGui::TextDisabled("%s", tr("Connecting"));
        return;
    }
    if (!input.error().empty()) {
        wrapped(kBad, trMessage(input.error()).c_str());
    }
    if (const int live = liveSoundFromId(input.selected()); live >= 0) {
        const int slot = live == kLiveSoundDj ? liveSound().playingDj() : live;
        const LiveSoundState state = liveSound().state(live);
        if (slot < 0) {
            wrapped(kWarn, tr("The current DJ has no network stream as live source."));
        } else if (!settings_.streamInputEnabled || settings_.streamInputs[static_cast<size_t>(slot)].empty()) {
            wrapped(kWarn, tr("The live source is not set up"));
        } else if (state == LiveSoundState::NoSound || omt::isOmtSource(settings_.streamInputs[static_cast<size_t>(slot)])) {
            wrapped(kWarn, tr("This stream has no sound."));
        } else if (state == LiveSoundState::Closed) {
            wrapped(kWarn, tr("The stream is not connected yet. Its sound comes by itself."));
            const LiveInputInfo info = engine_.liveInfo(LiveKind::Stream, slot);
            const std::string& problem = info.startError.empty() ? info.status.error : info.startError;
            if (!problem.empty()) {
                wrapped(kWarn, trMessage(problem).c_str());
            }
        } else if (input.noSignal()) {
            wrapped(kWarn, tr("This source is silent right now."));
        }
        return;
    }
    if (input.waiting()) {
        wrapped(kWarn, tr("Waiting for this program. The sound connects by itself when it starts."));
    } else if (input.lost()) {
        wrapped(kWarn, input.reconnectEnabled() ? tr("Waiting for the device. It connects again by itself.") : tr("The audio device is no longer available."));
    } else if (input.noSignal()) {
        wrapped(kWarn, source.valid() ? tr("This source is silent right now.") : tr("No sound is arriving on this device. Play something on this output or pick another source."));
    }
}

void App::drawAudioSource() {
    ImGui::PushID("audioMainSource");
    ui::fieldLabel(tr("Source"));
    ImGui::SetNextItemWidth(ui::rowFieldWidth());
    if (ui::beginCombo("##audiosource", audioInputLabel(0).c_str(), ImGuiComboFlags_HeightLarge)) {
        drawAudioInputChoices(0);
        ImGui::EndCombo();
    }
    drawAudioInputState(0);
    if (ImGui::SmallButton(trId("Refresh devices", "audioRefresh"))) {
        keepAudioListFresh(true);
    }
    ImGui::PopID();
}

void App::drawAudioInputs() {
    if (!ui::collapsingHeader(trId("More inputs and mix", "audioMoreInputs"))) {
        return;
    }
    audioHub_.keepMixReady();
    ImGui::PushID("audioInputs");
    ui::fieldLabel(audioRouteTitle(0));
    ImGui::TextDisabled("%s", audioSourceLabel().c_str());
    ImGui::Checkbox(trId("In mix", "audioInMix"), &settings_.audioInput1Mix);
    for (int i = 0; i < kExtraAudioInputs; ++i) {
        ImGui::PushID(i);
        const AudioSystem& input = audioHub_.input(i + 1);
        AudioExtraInput& extra = settings_.audioExtra[static_cast<size_t>(i)];
        ImGui::Separator();
        ui::fieldLabel(audioRouteTitle(i + 1));
        ImGui::SetNextItemWidth(ui::rowFieldWidth());
        if (ui::beginCombo("##source", audioInputLabel(i + 1).c_str(), ImGuiComboFlags_HeightLarge)) {
            drawAudioInputChoices(i + 1);
            ImGui::EndCombo();
        }
        drawAudioInputState(i + 1);
        ui::sliderFloat(trId("Gain", "audioInputGain"), &extra.gain, 0.1f, 8.0f, "%.2f", ImGuiSliderFlags_Logarithmic);
        ImGui::Checkbox(trId("In mix", "audioInMix"), &extra.mix);
        if (input.features().active) {
            ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ui::kAccent);
            ImGui::ProgressBar(std::clamp(input.features().level, 0.0f, 1.0f), ImVec2(-FLT_MIN, ui::px(8.0f)), "");
            ImGui::PopStyleColor();
        }
        ImGui::PopID();
    }
    ImGui::Separator();
    const auto routeCombo = [&](const char* id, const char* label, std::string& route, bool locked) {
        ui::fieldLabel(label);
        const int current = audioRouteFromName(route);
        ImGui::BeginDisabled(locked);
        ImGui::SetNextItemWidth(ui::rowFieldWidth());
        if (ui::beginCombo(id, audioRouteTitle(current))) {
            for (int r = 0; r <= kAudioRouteClips; ++r) {
                if (ImGui::Selectable(audioRouteTitle(r), current == r)) {
                    route = audioRouteName(r);
                    saveSettings(settings_);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();
    };
    routeCombo("##audioMain", tr("Drives the show"), settings_.audioMain, false);
    ImGui::SetItemTooltip("%s", tr("The show follows this input: the audio rows Bass, Mid, High, Level and Kick, the tempo and the beat. The sources Audio 1 to 4 always follow their own input."));
    routeCombo("##audioRecorder", tr("Recorder source"), settings_.audioRecorder, recorder_.active());
    ImGui::SetItemTooltip("%s", tr("The input that goes into a recording. It cannot be changed while recording."));
    ImGui::TextWrapped("%s", tr("The mix adds every input marked In mix in stereo at 48 kHz."));
    ImGui::Checkbox(trId("Connect lost devices again", "audioReconnect"), &settings_.audioReconnect);
    ImGui::SetItemTooltip("%s", tr("Looks for a lost or missing device in the background and connects it again. The picture never waits for this."));
    ImGui::PopID();
}

void App::drawAudioTempoOptions() {
    const char* const rangeNames[kTempoRangeCount] = {"auto", "slow", "fast"};
    const char* const ranges[kTempoRangeCount] = {tr("Automatic"), "60-120 BPM", "100-200 BPM"};
    if (choiceCombo("##audioTempoRange", tr("Tempo range"), rangeNames, ranges, kTempoRangeCount, settings_.audioTempoRange)) {
        saveSettings(settings_);
    }
    ImGui::SetItemTooltip("%s", tr("Automatic finds 80 to 200 BPM. Choose 100-200 BPM for drum and bass or hardcore when only half the tempo is found."));
    const char* const foldNames[kBeatFoldCount] = {"off", "half", "double"};
    const char* const folds[kBeatFoldCount] = {tr("Normal"), tr("Half time"), tr("Double time")};
    if (choiceCombo("##audioTempoFold", tr("Tempo"), foldNames, folds, kBeatFoldCount, settings_.audioTempoFold)) {
        saveSettings(settings_);
    }
}

void App::drawAudioDelay() {
    ui::sliderFloat(trId("Delay", "audioDelay"), &settings_.audioDelaySeconds, 0.0f, 30.0f, "%.1f s");
    const bool committed = ui::editCommitted();
    ImGui::SetItemTooltip("%s", tr("Holds the sound back before the analysis, so that the visuals fit a stream that arrives later. A recording and the network output get the delayed sound too."));
    if (committed) {
        settings_.audioDelaySeconds = std::clamp(settings_.audioDelaySeconds, 0.0f, 30.0f);
        saveSettings(settings_);
    }
    ImGui::BeginDisabled(settings_.audioDelaySeconds <= 0.0f);
    if (ImGui::Checkbox(trId("Delay beat and title from DJ software too", "audioDelayMusicData"), &settings_.audioDelayMusicData)) {
        saveSettings(settings_);
    }
    ImGui::EndDisabled();
}

void App::drawAudioEvents() {
    if (!ui::section(tr("Music events"))) {
        return;
    }
    const AudioFeatures& features = engine_.audio();
    valueBar(tr("Snare"), features.snare);
    valueBar(tr("Hi-hat"), features.hat);
    valueBar(tr("Build-up"), features.buildUp);
    valueBar(tr("Breakdown"), features.breakdown);
    valueBar(tr("Drop"), features.drop);
    ui::sliderFloat(trId("Sensitivity", "audioEventSensitivity"), &settings_.audioEventSensitivity, 0.0f, 1.0f, "%.2f");
    if (ui::editCommitted()) {
        saveSettings(settings_);
    }
    ImGui::SetItemTooltip("%s", tr("Higher finds more hits, breakdowns and drops, but also more wrong ones."));
    ImGui::TextWrapped("%s", tr("Use them as a source in the Audio reactivity rows or as an event in the rules. They are estimates and fit music with a clear bass best."));
}

void App::drawAudioAutoGain() {
    if (ImGui::Checkbox(trId("Automatic gain", "audioAutoGain"), &settings_.audioAutoGain)) {
        saveSettings(settings_);
    }
    ImGui::SetItemTooltip("%s", tr("Brings quiet and loud music to the same level for all values and the beat. Off uses the sound as it comes, only the spectrum and the bands still adjust themselves."));
    if (settings_.audioAutoGain && audioHub_.mainFeatures().active) {
        ImGui::SameLine();
        ImGui::TextDisabled("x %.2f", static_cast<double>(audioHub_.mainAutoGain()));
    }
}

void App::drawAudioTracking() {
    if (ui::section(tr("Beat tracking"))) {
        const char* methods[2] = {tr("Classic"), tr("Improved")};
        const int method = settings_.audioTracking == "improved" ? 1 : 0;
        ui::fieldLabel(tr("Mode"));
        ImGui::SetNextItemWidth(ui::rowFieldWidth());
        if (ui::beginCombo("##audioTracking", methods[method])) {
            for (int i = 0; i < 2; ++i) {
                if (ImGui::Selectable(methods[i], method == i)) {
                    settings_.audioTracking = i == 1 ? "improved" : "classic";
                    saveSettings(settings_);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Improved follows the tempo from every hit, keeps the beat through short breaks and puts the beats on a steady grid. Classic is the earlier detector."));
        if (method == 1) {
            const AudioFeatures& features = audioHub_.mainFeatures();
            if (features.active) {
                ImGui::TextDisabled("%s  %s %d%%  %s %d%%", features.tracking ? tr("Locked") : tr("Searching"), tr("Tempo"), static_cast<int>(features.bpmConfidence * 100.0f), tr("Beat"), static_cast<int>(features.beatConfidence * 100.0f));
            }
            ui::sliderFloat(trId("Audio latency", "audioLatency"), &settings_.audioLatencyMs, -250.0f, 250.0f, "%.0f ms");
            ImGui::SetItemTooltip("%s", tr("How long the sound takes to reach the analysis. Positive values place the beats earlier, negative values later. It only works with Improved."));
        }
        drawAudioTempoOptions();
        drawAudioDelay();
        ui::fieldLabel(tr("Channel"));
        const char* channels[kAudioChannelCount] = {tr("Mix"), tr("Left"), tr("Right")};
        const int channel = static_cast<int>(audioChannelFromName(settings_.audioChannel.c_str()));
        ImGui::SetNextItemWidth(ui::rowFieldWidth());
        if (ui::beginCombo("##audioChannel", channels[channel])) {
            for (int i = 0; i < kAudioChannelCount; ++i) {
                if (ImGui::Selectable(channels[i], channel == i)) {
                    settings_.audioChannel = audioChannelName(static_cast<AudioChannel>(i));
                    saveSettings(settings_);
                }
            }
            ImGui::EndCombo();
        }
        ui::sliderFloat(trId("Bass and mid split", "audioCrossLow"), &settings_.audioCrossLow, 60.0f, 400.0f, "%.0f Hz");
        ImGui::SetItemTooltip("%s", tr("Where the bands Bass, Mid and High meet. The defaults are 150 Hz and 2000 Hz."));
        ui::sliderFloat(trId("Mid and high split", "audioCrossHigh"), &settings_.audioCrossHigh, 800.0f, 6000.0f, "%.0f Hz");
    }
    drawAudioEvents();
}

void App::drawAudioTab() {
    const AudioFeatures& features = engine_.audio();
    ImGui::Spacing();
    drawAudioSource();
    ImGui::Spacing();
    if (!features.active && audioHub_.input(0).selected().empty()) {
        ImGui::TextWrapped("%s", tr("Audio is off. Clips and effects follow the BPM clock instead."));
    }

    ImVec2 size(ImGui::GetContentRegionAvail().x, ui::px(64.0f));
    ImVec2 origin = ImGui::GetCursorScreenPos();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(origin, ImVec2(origin.x + size.x, origin.y + size.y), IM_COL32(14, 14, 17, 255));
    const float barWidth = size.x / static_cast<float>(kSpectrumBins);
    for (int i = 0; i < kSpectrumBins; ++i) {
        const float value = std::clamp(features.spectrum[static_cast<size_t>(i)], 0.0f, 1.0f);
        const float x0 = origin.x + barWidth * static_cast<float>(i);
        const float t = static_cast<float>(i) / static_cast<float>(kSpectrumBins - 1);
        const ImU32 color = IM_COL32(static_cast<int>(255.0f - 255.0f * t), static_cast<int>(115.0f + 85.0f * t), static_cast<int>(0.0f + 255.0f * t), 255);
        draw->AddRectFilled(ImVec2(x0, origin.y + size.y * (1.0f - value)), ImVec2(x0 + std::max(1.0f, barWidth - 1.0f), origin.y + size.y), color);
    }
    ImGui::Dummy(size);

    valueBar(tr("Bass"), features.bass);
    valueBar(tr("Mid"), features.mid);
    valueBar(tr("High"), features.high);
    valueBar(tr("Level"), features.level);

    ImVec2 dot = ImGui::GetCursorScreenPos();
    const float kick = std::clamp(features.kick, 0.0f, 1.0f);
    draw->AddCircleFilled(ImVec2(dot.x + ui::px(8.0f), dot.y + ui::px(9.0f)), ui::px(7.0f), ImGui::GetColorU32(ImVec4(ui::kAccent.x, ui::kAccent.y + (1.0f - ui::kAccent.y) * 0.5f * kick, ui::kAccent.z + (1.0f - ui::kAccent.z) * 0.5f * kick, 0.25f + 0.75f * kick)));
    ImGui::Dummy(ImVec2(ui::px(18.0f), ui::px(18.0f)));
    ImGui::SameLine();
    if (features.active && features.bpm > 0.0f) {
        ImGui::Text("%s %.1f BPM", tr("Detected tempo"), features.bpm);
        ImGui::SameLine();
        ImGui::TextDisabled("(%d%%)", static_cast<int>(features.bpmConfidence * 100.0f));
        ImGui::SameLine();
        if (ImGui::SmallButton(trId("Use", "audioUseBpm"))) {
            engine_.comp.bpm = std::clamp(features.bpm, 40.0f, 240.0f);
        }
    } else if (features.active) {
        ImGui::TextDisabled("%s", tr("Listening for the beat..."));
    } else {
        ImGui::TextDisabled("%s", tr("Beat"));
    }
    ImGui::Checkbox(trId("Sync BPM to audio", "audioSyncBpm"), &settings_.audioSyncBpm);

    if (ui::section(tr("Analysis"))) {
        drawAudioAutoGain();
        ui::sliderFloat(trId("Gain", "audioGain"), &settings_.audioGain, 0.1f, 8.0f, "%.2f", ImGuiSliderFlags_Logarithmic);
        ui::sliderFloat(trId("Smoothing", "audioSmoothing"), &settings_.audioSmoothing, 0.0f, 1.0f, "%.2f");
        ui::sliderFloat(trId("Beat sensitivity", "audioSensitivity"), &settings_.audioBeatSensitivity, 0.0f, 1.0f, "%.2f");
        drawAudioTracking();
        drawAudioInputs();

        ImGui::Spacing();
        ImGui::TextWrapped("%s", tr("System audio listens to everything your PC plays, for example a DJ program or a music player. Inputs are microphones, line-in and audio interfaces."));
        ImGui::TextWrapped("%s", tr("Use the Audio reactivity rows on layers, the master and effects to let values follow Bass, Mid, High, Level or Kick."));
    }
}

}
