#include "app/app.hpp"
#include "app/audio_plugin_sync.hpp"

#include "app/ui_common.hpp"
#include "audio/clip_audio_output.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace nvj {

namespace {

constexpr double kOutputListEverySeconds = 15.0;
const ImVec4 kSoundWarn(1.0f, 0.65f, 0.2f, 1.0f);
const ImVec4 kSoundBad(1.0f, 0.4f, 0.35f, 1.0f);

std::string outputName(const std::vector<OutputDevice>& devices, const std::string& id, const char* none) {
    if (id.empty()) {
        return none;
    }
    for (const OutputDevice& device : devices) {
        if (device.id == id) {
            return device.name;
        }
    }
    return devices.empty() ? none : tr("not connected");
}

const char* filterLabel(StripFilter filter) {
    switch (filter) {
    case StripFilter::LowPass:
        return tr("Low-pass");
    case StripFilter::HighPass:
        return tr("High-pass");
    default:
        return tr("Off");
    }
}

std::string peakText(float peak) {
    if (peak <= 0.000001f) {
        return "-inf dB";
    }
    char text[32];
    std::snprintf(text, sizeof(text), "%.1f dB", 20.0f * std::log10(peak));
    return text;
}

void meter(float peak) {
    const float db = peak <= 0.000001f ? -60.0f : std::max(20.0f * std::log10(peak), -60.0f);
    const float fill = (db + 60.0f) / 60.0f;
    ImGui::ProgressBar(std::clamp(fill, 0.0f, 1.0f), ImVec2(ui::px(120.0f), ui::px(10.0f)), "");
}

void drawStrip(AudioStrip& strip, bool withSolo, float peak) {
    ui::sliderFloat(tr("Level"), &strip.gainDb, kMinStripDb, kMaxStripDb, "%.1f dB");
    ImGui::SetItemTooltip("%s", tr("-60 dB is silent. 0 dB leaves the sound as it is."));
    ui::sliderFloat(tr("Pan"), &strip.pan, -1.0f, 1.0f, strip.pan == 0.0f ? "C" : (strip.pan < 0.0f ? "L %.2f" : "R %.2f"));
    ImGui::SetItemTooltip("%s", tr("Moves the sound to the left or the right. A double click puts it back in the middle."));
    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
        strip.pan = 0.0f;
    }
    ui::toggleButton(tr("Mute"), strip.mute);
    if (withSolo) {
        ImGui::SameLine();
        ui::toggleButton(tr("Solo"), strip.solo);
    }
    ImGui::SameLine();
    meter(peak);
    ImGui::SameLine();
    ImGui::TextDisabled("%s", peakText(peak).c_str());
    ui::sliderFloat(tr("Low"), &strip.eqLowDb, -kMaxEqDb, kMaxEqDb, "%.1f dB");
    ui::sliderFloat(tr("Mid"), &strip.eqMidDb, -kMaxEqDb, kMaxEqDb, "%.1f dB");
    ui::sliderFloat(tr("High"), &strip.eqHighDb, -kMaxEqDb, kMaxEqDb, "%.1f dB");
    ImGui::SetNextItemWidth(ui::px(140.0f));
    if (ui::beginCombo(tr("Filter"), filterLabel(strip.filter))) {
        for (const StripFilter option : {StripFilter::Off, StripFilter::LowPass, StripFilter::HighPass}) {
            if (ImGui::Selectable(filterLabel(option), strip.filter == option)) {
                strip.filter = option;
            }
        }
        ImGui::EndCombo();
    }
    if (strip.filter != StripFilter::Off) {
        ui::sliderFloat(tr("Cutoff"), &strip.filterHz, kMinFilterHz, kMaxFilterHz, "%.0f Hz", ImGuiSliderFlags_Logarithmic);
    }
    strip = sanitisedStrip(strip);
}

using LearnFunction = std::function<void(const std::string&)>;

void fxLearnMenu(int bus, AudioFxParam param, const LearnFunction& learn) {
    if (ImGui::BeginPopupContextItem()) {
        if (ImGui::MenuItem(tr("MIDI learn"))) {
            learn(audioFxTargetId(bus, param));
        }
        ImGui::TextDisabled("/nyrex/%s", audioFxTargetId(bus, param).c_str());
        ImGui::EndPopup();
    }
}

void fxSlider(const char* label, float* value, float low, float high, const char* format, ImGuiSliderFlags flags, int bus, AudioFxParam param, const LearnFunction& learn) {
    ui::sliderFloat(label, value, low, high, format, flags);
    fxLearnMenu(bus, param, learn);
}

void fxCheckbox(const char* label, bool* value, int bus, AudioFxParam param, const LearnFunction& learn) {
    ImGui::Checkbox(label, value);
    fxLearnMenu(bus, param, learn);
}

void drawFxChain(AudioFxChainSettings& chain, float reductionDb, int bus, const LearnFunction& learn) {
    const bool open = ui::collapsingHeader((std::string(tr("Effects")) + "###soundFx").c_str());
    ImGui::SetItemTooltip("%s", tr("The effects run in the order chosen below, compressor, delay, reverb at first. Dry/Wet 0 leaves the sound as it is, 1 plays only the effect. The effects add no delay."));
    if (!open) {
        return;
    }
    ImGui::SetNextItemWidth(220.0f);
    if (ui::beginCombo(tr("Order"), tr(audioFxOrderLabel(chain.order)))) {
        for (int i = 0; i < kAudioFxOrderCount; ++i) {
            if (ImGui::Selectable(tr(audioFxOrderLabel(i)), chain.order == i)) {
                chain.order = static_cast<std::uint8_t>(i);
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("%s", tr("The order of the three effects in this chain. A change fades the effects out over 15 ms, swaps them and fades them in again, so it does not click."));
    fxCheckbox(tr("Bypass"), &chain.bypass, bus, AudioFxParam::Bypass, learn);
    ImGui::SetItemTooltip("%s", tr("Plays the sound without the effects. The switch fades over 15 ms, so it does not click."));

    ImGui::PushID(0);
    CompressorSettings& compressor = chain.compressor;
    fxCheckbox(tr("Compressor"), &compressor.enabled, bus, AudioFxParam::CompressorEnabled, learn);
    if (compressor.enabled) {
        fxSlider(tr("Threshold"), &compressor.thresholdDb, kFxThresholdMinDb, kFxThresholdMaxDb, "%.1f dB", 0, bus, AudioFxParam::CompressorThreshold, learn);
        fxSlider(tr("Ratio"), &compressor.ratio, kFxRatioMin, kFxRatioMax, "%.1f : 1", ImGuiSliderFlags_Logarithmic, bus, AudioFxParam::CompressorRatio, learn);
        fxSlider(tr("Attack time"), &compressor.attackMs, kFxAttackMinMs, kFxAttackMaxMs, "%.1f ms", ImGuiSliderFlags_Logarithmic, bus, AudioFxParam::CompressorAttack, learn);
        fxSlider(tr("Release time"), &compressor.releaseMs, kFxReleaseMinMs, kFxReleaseMaxMs, "%.0f ms", ImGuiSliderFlags_Logarithmic, bus, AudioFxParam::CompressorRelease, learn);
        fxSlider(tr("Knee"), &compressor.kneeDb, 0.0f, kFxKneeMaxDb, "%.1f dB", 0, bus, AudioFxParam::CompressorKnee, learn);
        fxSlider(tr("Makeup"), &compressor.makeupDb, 0.0f, kFxMakeupMaxDb, "%.1f dB", 0, bus, AudioFxParam::CompressorMakeup, learn);
        fxSlider(tr("Dry/Wet"), &compressor.mix, 0.0f, 1.0f, "%.2f", 0, bus, AudioFxParam::CompressorMix, learn);
        ImGui::TextDisabled("%s: %.1f dB", tr("Reduction"), reductionDb);
    }
    ImGui::PopID();

    ImGui::PushID(1);
    DelaySettings& delay = chain.delay;
    fxCheckbox(tr("Delay"), &delay.enabled, bus, AudioFxParam::DelayEnabled, learn);
    if (delay.enabled) {
        fxSlider(tr("Time"), &delay.timeMs, kFxDelayMinMs, kFxDelayMaxMs, "%.0f ms", ImGuiSliderFlags_Logarithmic, bus, AudioFxParam::DelayTime, learn);
        fxSlider(tr("Feedback"), &delay.feedback, 0.0f, kFxFeedbackMax, "%.2f", 0, bus, AudioFxParam::DelayFeedback, learn);
        fxSlider(tr("Tone"), &delay.toneHz, kFxToneMinHz, kFxToneMaxHz, "%.0f Hz", ImGuiSliderFlags_Logarithmic, bus, AudioFxParam::DelayTone, learn);
        fxCheckbox(tr("Ping-pong"), &delay.pingPong, bus, AudioFxParam::DelayPingPong, learn);
        fxSlider(tr("Dry/Wet"), &delay.mix, 0.0f, 1.0f, "%.2f", 0, bus, AudioFxParam::DelayMix, learn);
    }
    ImGui::PopID();

    ImGui::PushID(2);
    ReverbSettings& reverb = chain.reverb;
    fxCheckbox(tr("Reverb"), &reverb.enabled, bus, AudioFxParam::ReverbEnabled, learn);
    if (reverb.enabled) {
        fxSlider(tr("Size"), &reverb.size, 0.0f, 1.0f, "%.2f", 0, bus, AudioFxParam::ReverbSize, learn);
        fxSlider(tr("Damping"), &reverb.damping, 0.0f, 1.0f, "%.2f", 0, bus, AudioFxParam::ReverbDamping, learn);
        fxSlider(tr("Pre-delay"), &reverb.preDelayMs, 0.0f, kFxPreDelayMaxMs, "%.0f ms", 0, bus, AudioFxParam::ReverbPreDelay, learn);
        fxSlider(tr("Dry/Wet"), &reverb.mix, 0.0f, 1.0f, "%.2f", 0, bus, AudioFxParam::ReverbMix, learn);
    }
    ImGui::PopID();
    chain = sanitisedFxChain(chain);
}

const char* stateLabel(const LayerAudioStatus& status, bool wanted) {
    if (status.feed.failed) {
        return tr("Cannot play");
    }
    if (!wanted) {
        return tr("No clip sound");
    }
    if (!status.audible) {
        return tr("Silent");
    }
    if (!status.primed) {
        return tr("Starting");
    }
    return tr("Playing");
}

}

bool App::clipAudioFeedsAnalysis() const {
    for (int i = 0; i <= kExtraAudioInputs; ++i) {
        const AudioSystem& input = audioHub_.input(i);
        const std::string& selected = input.selected();
        if (selected.empty()) {
            continue;
        }
        if (const ProgramSource source = programSourceFromId(selected); source.valid()) {
            if (source.everythingElse) {
                return true;
            }
            continue;
        }
        for (const AudioDevice& device : input.devices()) {
            if (device.id == selected && outputFeedsInput(settings_.clipAudioDevice, device.id, device.loopback)) {
                return true;
            }
        }
    }
    return false;
}

void App::drawExtraSoundOutputs() {
    const auto channelLabel = [](int channel) { return std::string(tr("Channels")) + " " + std::to_string(channel) + "/" + std::to_string(channel + 1); };
    const auto channelCombo = [&](const char* label, int& channel) {
        ImGui::SetNextItemWidth(ui::px(160.0f));
        if (ui::beginCombo(label, channelLabel(normalizedOutputChannel(channel)).c_str())) {
            for (int c = 1; c < kMaxOutputChannels; c += 2) {
                if (ImGui::Selectable(channelLabel(c).c_str(), normalizedOutputChannel(channel) == c)) {
                    channel = c;
                }
            }
            ImGui::EndCombo();
        }
    };
    if (!ui::collapsingHeader((std::string(tr("More sound outputs")) + "###moreSoundOutputs").c_str())) {
        return;
    }
    ImGui::TextWrapped("%s", tr("Each layer can play on its own output or on its own pair of channels, for example a Dante Virtual Soundcard or a sound card with many outputs. Pick the output of a layer with Heard on."));
    channelCombo(tr("Main output channels"), settings_.clipAudioChannel);
    ImGui::SetItemTooltip("%s", tr("The pair of channels of the main sound output. Channels above 1/2 need a device with that many channels."));
    if (clipAudioChannels_ > 0) {
        ImGui::TextDisabled("%s %d", tr("Channels of this device:"), clipAudioChannels_);
    }
    for (int k = 0; k < kExtraAudioOutputs; ++k) {
        ImGui::PushID(900 + k);
        ExtraAudioOutputConfig& output = settings_.clipAudioOutputs[static_cast<size_t>(k)];
        ImGui::SeparatorText((std::string(tr("Output")) + " " + std::to_string(k + 2)).c_str());
        ImGui::SetNextItemWidth(ui::px(300.0f));
        if (ui::beginCombo(tr("Device"), outputName(clipAudioDevices_, output.device, tr("Off")).c_str())) {
            if (ImGui::Selectable(tr("Off"), output.device.empty())) {
                output.device.clear();
            }
            for (const OutputDevice& device : clipAudioDevices_) {
                if (ImGui::Selectable((device.name + "##out" + device.id).c_str(), device.id == output.device)) {
                    output.device = device.id;
                }
            }
            ImGui::EndCombo();
        }
        if (!output.device.empty()) {
            channelCombo(tr("Channels"), output.channel);
            output.channel = normalizedOutputChannel(output.channel);
            ImGui::SetNextItemWidth(ui::px(200.0f));
            ui::sliderFloat(tr("Level"), &output.levelDb, kMinStripDb, kMaxStripDb, "%.1f dB");
            ImGui::SameLine();
            ImGui::Checkbox(tr("Mute"), &output.mute);
            if (!clipAudio_.extraMessage(k).empty()) {
                ImGui::PushStyleColor(ImGuiCol_Text, kSoundBad);
                ImGui::TextWrapped("%s", clipAudio_.extraMessage(k).c_str());
                ImGui::PopStyleColor();
            } else if (clipAudio_.extraRunning(k)) {
                ImGui::TextDisabled("%s", clipAudio_.extraDescription(k).c_str());
            }
        }
        ImGui::PopID();
    }
}

void App::keepOutputListFresh() {
    const std::string& device = settings_.clipAudioDevice;
    const double now = ImGui::GetTime();
    const bool moved = clipAudioChannelsOf_ != device;
    if (moved) {
        clipAudioChannelsOf_ = device;
        clipAudioChannels_ = 0;
    }
    if (moved || now - clipAudioDevicesAt_ > kOutputListEverySeconds) {
        clipAudioDevicesAt_ = now;
        outputScanner_.request(device);
    }
    OutputList found;
    if (outputScanner_.take(found)) {
        clipAudioDevices_ = std::move(found.devices);
        clipAudioDevices_.push_back({ClipAudioSystem::simulatedId(), tr("Simulated output (no sound device)")});
        if (found.channelsOf == device) {
            clipAudioChannels_ = found.channels;
        }
    }
}

void App::drawClipAudioWindow() {
    if (!clipAudioOpen_) {
        return;
    }
    ui::setNextWindowSize(ImVec2(620.0f, 820.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("Clip sound")) + "###clipAudioWindow";
    if (!ui::beginTool(title.c_str(), &clipAudioOpen_)) {
        ImGui::End();
        return;
    }
    ImGui::TextWrapped("%s", tr("The sound of video clips and audio files, mixed on its own and sent to a sound output. It is off by default. The picture stays as it is: the sound follows the position, speed and loop of the clip, and plays forward only."));
    ImGui::Checkbox(tr("Play sound from clips"), &settings_.clipAudio);

    keepOutputListFresh();
    ImGui::SetNextItemWidth(ui::px(300.0f));
    if (ui::beginCombo(tr("Sound output"), outputName(clipAudioDevices_, settings_.clipAudioDevice, tr("Default output")).c_str())) {
        for (const OutputDevice& device : clipAudioDevices_) {
            const bool selected = device.id == settings_.clipAudioDevice;
            if (ImGui::Selectable((device.name + "##" + device.id).c_str(), selected)) {
                settings_.clipAudioDevice = device.id;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    if (ImGui::SmallButton(tr("Refresh"))) {
        clipAudioDevicesAt_ = -100.0;
    }
    {
        ImGui::SetNextItemWidth(ui::px(300.0f));
        if (ui::beginCombo(tr("Cue output"), outputName(clipAudioDevices_, settings_.cueAudioDevice, tr("Off")).c_str())) {
            if (ImGui::Selectable(tr("Off"), settings_.cueAudioDevice.empty())) {
                settings_.cueAudioDevice.clear();
            }
            for (const OutputDevice& device : clipAudioDevices_) {
                if (device.id == ClipAudioSystem::simulatedId()) {
                    continue;
                }
                if (ImGui::Selectable((device.name + "##cue" + device.id).c_str(), device.id == settings_.cueAudioDevice)) {
                    settings_.cueAudioDevice = device.id;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("A second sound output for headphones. It plays only the layers with Cue on, at full level, so you can listen before the crowd hears it."));
        if (!clipAudio_.cueMessage().empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, kSoundBad);
            ImGui::TextWrapped("%s", clipAudio_.cueMessage().c_str());
            ImGui::PopStyleColor();
        } else if (clipAudio_.cueRunning()) {
            ImGui::TextDisabled("%s: %s", tr("Cue"), clipAudio_.cueDescription().c_str());
        }
        drawExtraSoundOutputs();
        int buffer = settings_.clipAudioBufferMs;
        ImGui::SetNextItemWidth(ui::px(200.0f));
        if (ui::sliderInt(tr("Sound buffer"), &buffer, 0, 200, buffer == 0 ? tr("Automatic") : "%d ms")) {
            settings_.clipAudioBufferMs = std::clamp(buffer, 0, 200);
        }
        ImGui::SetItemTooltip("%s", tr("Smaller is quicker, larger is safer against dropouts. Applies when the output starts again."));
        int rate = settings_.clipAudioRate == 44100 ? 1 : 0;
        const char* rates[] = {"48 kHz", "44.1 kHz"};
        ImGui::SetNextItemWidth(ui::px(200.0f));
        if (ImGui::Combo(tr("Sample rate"), &rate, rates, 2)) {
            settings_.clipAudioRate = rate == 1 ? 44100 : 48000;
        }
        ImGui::SetItemTooltip("%s", tr("The rate the sound card is opened with. Choose 44.1 kHz when an audio interface or a DJ setup runs at 44.1 kHz. Applies when the output starts again."));
    }
    ui::sliderFloat(tr("Output delay to make up"), &settings_.clipAudioOffsetMs, -500.0f, 500.0f, "%.0f ms");
    ImGui::SetItemTooltip("%s", tr("The delay that your speakers or headphones add on top of what NyrexVJ measures, for example Bluetooth. The sound is sent this much earlier. Raise it if the sound comes too late, lower it if it comes too early."));
    ImGui::Checkbox(tr("Metronome"), &settings_.metronome);
    ImGui::SetItemTooltip("%s", tr("Plays a click on every beat of the beat clock through the clip sound output, with a higher click on the first beat of each bar. It needs the clip sound output to be on."));
    if (settings_.metronome) {
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ui::px(140.0f));
        float volume = settings_.metronomeVolume * 100.0f;
        if (ui::sliderFloat("##metronomeVolume", &volume, 0.0f, 100.0f, "%.0f %%")) {
            settings_.metronomeVolume = std::clamp(volume / 100.0f, 0.0f, 1.0f);
        }
    }

    ClipAudioDriver& driver = clipAudio_.driver();
    if (settings_.clipAudio) {
        if (clipAudio_.running() && driver.outputRunning()) {
            ImGui::TextDisabled("%s: %s, %d ms", tr("Output"), driver.outputDescription().c_str(), static_cast<int>(std::lround(driver.outputLatency() * 1000.0)));
        } else if (!clipAudio_.message().empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, kSoundBad);
            ImGui::TextWrapped("%s", clipAudio_.message().c_str());
            ImGui::PopStyleColor();
        } else if (clipAudio_.running()) {
            ImGui::PushStyleColor(ImGuiCol_Text, kSoundBad);
            ImGui::TextWrapped("%s", tr("The sound output stopped. It is opened again by itself."));
            ImGui::PopStyleColor();
        }
    }
    if (settings_.clipAudio && clipAudioFeedsAnalysis()) {
        ImGui::PushStyleColor(ImGuiCol_Text, kSoundWarn);
        ImGui::TextWrapped("%s", tr("An audio input listens to this sound output. The sound of the clips would drive the visuals, and a knob that moves a sound level from an audio band could feed back. Pick another input or another output."));
        ImGui::PopStyleColor();
    }
    ImGui::Spacing();

    ClipAudioMix& mix = engine_.comp.audioMix;
    const MixerStats stats = driver.mixerStats();
    const LearnFunction learnEffect = [this](const std::string& id) { learnTarget(id); };
    const auto drawPluginSlot = [this](int bus) {
        if (!audioplug::Host::instance().enabled()) {
            return;
        }
        ImGui::PushID(500 + bus);
        AudioPluginSlot& slot = engine_.comp.audioPlugins[static_cast<size_t>(bus)];
        const std::vector<audioplug::PluginDesc>& plugins = audioplug::Host::instance().plugins();
        std::string current = tr("No audio plugin");
        for (const audioplug::PluginDesc& desc : plugins) {
            if (desc.key == slot.plugin) {
                current = desc.name;
            }
        }
        if (!slot.plugin.empty() && current == tr("No audio plugin")) {
            current = slot.plugin;
        }
        ui::fieldLabel(tr("Audio plugin"));
        ImGui::SetNextItemWidth(ui::px(200.0f));
        if (ui::beginCombo("##audioPlugin", current.c_str())) {
            if (ImGui::Selectable(tr("No audio plugin"), slot.plugin.empty())) {
                EditHistory::Transaction batch(history_, engine_.comp);
                slot = AudioPluginSlot{};
            }
            for (const audioplug::PluginDesc& desc : plugins) {
                if (!desc.effect || !desc.error.empty()) {
                    continue;
                }
                const std::string label = desc.vendor.empty() ? desc.name : desc.name + " (" + desc.vendor + ")";
                ImGui::PushID(desc.key.c_str());
                if (ImGui::Selectable(label.c_str(), desc.key == slot.plugin)) {
                    EditHistory::Transaction batch(history_, engine_.comp);
                    slot.plugin = desc.key;
                    slot.state.clear();
                    slot.bypass = false;
                }
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
        if (!slot.plugin.empty()) {
            ImGui::SameLine();
            ImGui::Checkbox(trId("Bypass", "audioPluginBypass"), &slot.bypass);
            const std::string& problem = audioPluginError(bus);
            if (!problem.empty()) {
                ImGui::TextColored(kSoundWarn, "%s", trMessage(problem).c_str());
            }
            std::shared_ptr<audioplug::Instance> instance = clipAudio_.driver().mixer().plugin(bus);
            if (instance && instance->key() == slot.plugin) {
                const std::vector<audioplug::ParamDesc>& params = instance->params();
                const int shown = std::min<int>(static_cast<int>(params.size()), 24);
                for (int p = 0; p < shown; ++p) {
                    const audioplug::ParamDesc& param = params[static_cast<size_t>(p)];
                    float value = static_cast<float>(param.value);
                    ImGui::PushID(static_cast<int>(param.id));
                    const float low = static_cast<float>(std::min(param.low, param.high));
                    const float high = static_cast<float>(std::max(param.low, param.high));
                    bool changed = false;
                    if (param.stepped) {
                        int step = static_cast<int>(std::lround(value));
                        changed = ImGui::SliderInt(param.name.c_str(), &step, static_cast<int>(low), static_cast<int>(high));
                        value = static_cast<float>(step);
                    } else {
                        changed = ImGui::SliderFloat(param.name.c_str(), &value, low, high, "%.3f");
                    }
                    if (changed) {
                        instance->setParam(param.id, static_cast<double>(value));
                    }
                    if (ImGui::IsItemDeactivatedAfterEdit()) {
                        std::string encoded;
                        if (instance->saveState(encoded) && encoded.size() <= kMaxAudioPluginState) {
                            slot.state = encoded;
                        }
                    }
                    ImGui::PopID();
                }
                if (static_cast<int>(params.size()) > shown) {
                    ImGui::TextDisabled("%s %d", tr("More controls in the plugin:"), static_cast<int>(params.size()) - shown);
                }
            }
        }
        ImGui::PopID();
    };
    for (int i = 0; i < kClipAudioLayers; ++i) {
        const int route = effectiveAudioRoute(engine_.comp.layers[static_cast<size_t>(i)].audioOutput, clipAudio_.routeUse());
        const ClipAudioDriver* routedDriver = route > 0 ? clipAudio_.extraDriver(route - 1) : nullptr;
        const LayerAudioStatus status = routedDriver != nullptr ? routedDriver->status(i) : driver.status(i);
        const ClipAudioLayerInfo& info = clipAudio_.layerInfo(i);
        const bool hasSound = info.audio || info.video;
        ImGui::PushID(i);
        std::string header = std::string(tr("Layer ")) + std::to_string(i + 1) + ": " + (hasSound ? stateLabel(status, true) : tr("No clip sound")) + "###soundLayer" + std::to_string(i);
        if (ui::collapsingHeader(header.c_str(), i == 0 ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
            if (hasSound) {
                ImGui::TextDisabled("%s", info.name.c_str());
            }
            if (!info.note.empty()) {
                ImGui::PushStyleColor(ImGuiCol_Text, kSoundWarn);
                ImGui::TextWrapped("%s", info.note.c_str());
                ImGui::PopStyleColor();
            }
            {
                Layer& layer = engine_.comp.layers[static_cast<size_t>(i)];
                const auto routeLabel = [](int r) { return r == 0 ? std::string(tr("Main output")) : std::string(tr("Output")) + " " + std::to_string(r + 1); };
                ImGui::SetNextItemWidth(ui::px(200.0f));
                if (ui::beginCombo(tr("Heard on"), routeLabel(clampedAudioRoute(layer.audioOutput)).c_str())) {
                    for (int r = 0; r < kAudioRoutes; ++r) {
                        if (ImGui::Selectable(routeLabel(r).c_str(), clampedAudioRoute(layer.audioOutput) == r)) {
                            EditHistory::Transaction batch(history_, engine_.comp);
                            layer.audioOutput = r;
                        }
                    }
                    ImGui::EndCombo();
                }
                ImGui::SetItemTooltip("%s", tr("The sound output this layer plays on. Set up Output 2 to 5 under More sound outputs. A layer on an output without a device plays on the main output."));
            }
            drawStrip(mix.layers[static_cast<size_t>(i)], true, stats.layerPeak[static_cast<size_t>(i)]);
            const int fxBus = kAudioFxLayerBusBase + i;
            drawFxChain(mix.fx.layers[static_cast<size_t>(i)], stats.fxReductionDb[static_cast<size_t>(fxBus)], fxBus, learnEffect);
            drawPluginSlot(fxBus);
        }
        ImGui::PopID();
    }
    for (int g = 0; g < kClipAudioGroups; ++g) {
        ImGui::PushID(100 + g);
        const std::string header = std::string(tr("Group")) + " " + std::to_string(g + 1) + "###soundGroup" + std::to_string(g);
        if (ui::collapsingHeader(header.c_str())) {
            drawStrip(mix.groups[static_cast<size_t>(g)], true, 0.0f);
            drawFxChain(mix.fx.groups[static_cast<size_t>(g)], stats.fxReductionDb[static_cast<size_t>(g)], g, learnEffect);
            drawPluginSlot(g);
        }
        ImGui::PopID();
    }
    ImGui::PushID(200);
    if (ui::collapsingHeader((std::string(tr("Master")) + "###soundMaster").c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
        drawStrip(mix.master, false, std::max(stats.peakLeft, stats.peakRight));
        ImGui::Checkbox(tr("Limiter"), &mix.limiter);
        ImGui::SetItemTooltip("%s", tr("Keeps the sum under the ceiling so loud mixes do not clip. It adds 2 ms of delay."));
        if (mix.limiter) {
            ui::sliderFloat(tr("Ceiling"), &mix.ceilingDb, kMinCeilingDb, kMaxCeilingDb, "%.1f dB");
            ImGui::TextDisabled("%s: %.1f dB", tr("Reduction"), stats.limiterReductionDb);
        }
        drawFxChain(mix.fx.master, stats.fxReductionDb[static_cast<size_t>(kAudioFxMasterBus)], kAudioFxMasterBus, learnEffect);
        drawPluginSlot(kAudioFxMasterBus);
        mix = sanitisedMix(mix);
    }
    ImGui::PopID();

    if (ui::collapsingHeader(tr("Details"))) {
        for (int i = 0; i < kClipAudioLayers; ++i) {
            const LayerAudioStatus status = driver.status(i);
            if (!status.wanted && status.path.empty()) {
                continue;
            }
            ImGui::TextDisabled("%s %d: %s, %s %.0f ms, %s %.3f, %s %llu, %s %llu", tr("Layer"), i + 1, stateLabel(status, status.wanted), tr("offset"), status.drift * 1000.0, tr("speed"), status.rate, tr("jumps"), status.restarts, tr("gaps"), status.underruns);
            if (status.feed.open) {
                ImGui::TextDisabled("    %s, %d Hz, %d ch, %.1f s", status.feed.codec.c_str(), status.feed.sampleRate, status.feed.channels, status.feed.duration);
            }
        }
        ImGui::TextDisabled("%s: %.1f %% (%s %.1f %%)", tr("Mixing load"), stats.loadPercent, tr("highest"), stats.maxLoadPercent);
        ImGui::TextDisabled("%s: %llu, %s: %llu", tr("Limited samples"), stats.limitedSamples, tr("Clipped samples"), stats.clippedSamples);
        ImGui::TextDisabled("%s: %.1f ms", tr("Mixer latency"), 1000.0 * static_cast<double>(stats.latencyFrames) / static_cast<double>(std::max(1, driver.mixer().rate())));
        ImGui::TextDisabled("%s: %llu, %llu, %llu", tr("Effect events (applied, late, dropped)"), stats.fxEventsApplied, stats.fxEventsLate, stats.fxEventsDropped);
        ImGui::TextDisabled("%s: %llu", tr("Effect resets after damaged samples"), stats.fxNonFiniteBlocks);
        if (ImGui::SmallButton(tr("Reset statistics"))) {
            driver.mixer().clearStats();
        }
    }
    ImGui::End();
}

}
