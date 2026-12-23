#include "app/app.hpp"
#include "control/media_sync.hpp"
#include "nyrexvj_build_info.h"

#include "app/ui_common.hpp"
#include "app/ui_targets.hpp"
#include "core/cue_list.hpp"
#include "core/guarded.hpp"
#include "core/log.hpp"
#include "core/plugin_table.hpp"
#include "core/timecode.hpp"
#include "core/utf.hpp"

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

namespace {

const ImVec4 kGood(0.45f, 0.85f, 0.45f, 1.0f);
const ImVec4 kBad(1.0f, 0.4f, 0.35f, 1.0f);
const ImVec4 kWarn(1.0f, 0.65f, 0.2f, 1.0f);

const SyncMode kModes[] = {SyncMode::Auto, SyncMode::Manual, SyncMode::Audio, SyncMode::MidiClock, SyncMode::Timecode, SyncMode::DjLink, SyncMode::Network, SyncMode::Link, SyncMode::Mixxx, SyncMode::Plugin};

const SyncSource kRealSources[] = {SyncSource::Network, SyncSource::DjLink, SyncSource::Mixxx, SyncSource::Timecode, SyncSource::Plugin, SyncSource::Link, SyncSource::MidiClock, SyncSource::Audio};

const char* sourceLabel(SyncSource source) {
    switch (source) {
    case SyncSource::Audio:
        return tr("Audio");
    case SyncSource::MidiClock:
        return tr("MIDI clock");
    case SyncSource::Timecode:
        return tr("Timecode");
    case SyncSource::DjLink:
        return "Pro DJ Link";
    case SyncSource::Network:
        return tr("Network");
    case SyncSource::Link:
        return "Ableton Link";
    case SyncSource::Mixxx:
        return "Mixxx";
    case SyncSource::Plugin:
        return tr("Plugin sync");
    default:
        return tr("Manual");
    }
}

const char* modeLabel(SyncMode mode) {
    if (mode == SyncMode::Auto) {
        return tr("Automatic");
    }
    return sourceLabel(modeSource(mode));
}

const char* lockLabel(LockState state) {
    switch (state) {
    case LockState::Searching:
        return tr("Searching");
    case LockState::Acquiring:
        return tr("Acquiring");
    case LockState::Locked:
        return tr("Locked");
    case LockState::Lost:
        return tr("Lost");
    default:
        return tr("Free running");
    }
}

ImVec4 lockColor(LockState state) {
    switch (state) {
    case LockState::Locked:
        return kGood;
    case LockState::Lost:
        return kBad;
    case LockState::Searching:
    case LockState::Acquiring:
        return kWarn;
    default:
        return ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled);
    }
}

const char* rateText(FrameRate rate) {
    switch (rate) {
    case FrameRate::Fps24:
        return "24 fps";
    case FrameRate::Fps25:
        return "25 fps";
    case FrameRate::Fps2997Drop:
        return "29.97 fps DF";
    default:
        return "30 fps";
    }
}

std::string lower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

void warnText(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, kWarn);
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}

void rowLabel(const char* label) {
    ui::fieldLabel(label);
}

void valueRow(const char* label, const char* value, const ImVec4* color = nullptr) {
    rowLabel(label);
    if (color != nullptr) {
        ImGui::TextColored(*color, "%s", value);
    } else {
        ImGui::TextUnformatted(value);
    }
}

std::string number(unsigned long long value) {
    return std::to_string(value);
}

std::string fixed(double value, int digits) {
    char buffer[48];
    std::snprintf(buffer, sizeof(buffer), "%.*f", digits, value);
    return buffer;
}

const char* mixxxHintText(MixxxHint hint) {
    switch (hint) {
    case MixxxHint::OpenFailed:
        return tr("NyrexVJ could not open this MIDI port. Check that the port still exists and that no other program has it open exclusively, or choose another port.");
    case MixxxHint::NoMessages:
        return tr("The port is open, but nothing arrives. In Mixxx, open Preferences, Controllers, and check that NyrexVJ Bridge is enabled on this port and that its script loaded without an error.");
    case MixxxHint::NoHeartbeat:
        return tr("MIDI messages arrive, but none from the bridge script. Another device probably uses this port. Choose the port that the NyrexVJ Bridge mapping in Mixxx sends to.");
    case MixxxHint::WrongVersion:
        return tr("The script in Mixxx has a different protocol version than this NyrexVJ. Install the two mapping files that come with this NyrexVJ again, as the manual describes, and reload the controller in Mixxx.");
    case MixxxHint::Lost:
        return tr("The heartbeat of the script stopped. Mixxx was closed, the controller was switched off or reloaded, or the port was lost. NyrexVJ keeps trying.");
    case MixxxHint::DeckNotReported:
        return tr("This deck is not reported. The script reads the number of decks only when it starts, so reload the controller in Mixxx after you change the number of decks.");
    case MixxxHint::NoDeckLoaded:
        return tr("Connected. Load a track into a deck in Mixxx.");
    case MixxxHint::NoDeckPlaying:
        return tr("Connected. Start a track in Mixxx.");
    case MixxxHint::NoTempo:
        return tr("A deck is playing but reports no usable tempo. This happens with a track that has no beat grid, so analyze it in Mixxx first.");
    default:
        return nullptr;
    }
}

const char* mixxxStatusLabel(MixxxStatus status) {
    switch (status) {
    case MixxxStatus::Following:
        return tr("Following");
    case MixxxStatus::Idle:
        return tr("Connected, no deck playing");
    case MixxxStatus::Lost:
        return tr("Lost, trying again");
    case MixxxStatus::Incompatible:
        return tr("Wrong script version");
    case MixxxStatus::Waiting:
        return tr("Waiting for Mixxx");
    default:
        return tr("Off");
    }
}

std::string intervalSummary(const MixxxInterval& interval) {
    if (interval.count == 0) {
        return "-";
    }
    return fixed(interval.mean * 1000.0, 1) + " / " + fixed(interval.p95 * 1000.0, 1) + " / " + fixed(interval.max * 1000.0, 1) + " ms";
}

const char* platformLabel() {
#if defined(_WIN32)
    return "windows";
#elif defined(__linux__)
    return "linux";
#else
    return "other";
#endif
}

}

void App::drawSyncPage() {
    if (ui::section(tr("Beat clock"))) {
        drawSyncClockSection();
        ImGui::Spacing();
    }
    if (ui::section(tr("MIDI clock"))) {
        drawSyncMidiSection();
        ImGui::Spacing();
    }
    if (ui::section(tr("Timecode"))) {
        drawSyncTimecodeSection();
        ImGui::Spacing();
    }
    if (ui::switchSection("Pro DJ Link", settings_.djLinkEnabled)) {
        drawSyncDjLinkSection();
        ImGui::Spacing();
    }
    if (ui::switchSection("StageLinq", settings_.stageLinqEnabled)) {
        drawSyncStageLinqSection();
        ImGui::Spacing();
    }
    if (ui::switchSection("Ableton Link", settings_.linkEnabled)) {
        drawSyncLinkSection();
        ImGui::Spacing();
    }
    if (ui::switchSection("Mixxx", settings_.mixxxEnabled)) {
        drawSyncMixxxSection();
        ImGui::Spacing();
    }
    if (ui::section(tr("Plugin sync"))) {
        drawSyncPluginSection();
        ImGui::Spacing();
    }
    if (ui::switchSection(tr("Network sync"), settings_.netSyncRole != "off")) {
        drawSyncNetworkSection();
        ImGui::Spacing();
    }
    if (ui::section(tr("Cue list"))) {
        drawSyncCueSection();
    }
}

void App::drawSyncClockSection() {
    auto persist = [this]() { saveSettings(settings_); };
    const BeatClock& clock = engine_.beatClock();
    const SyncMode current = syncModeFromName(settings_.syncMode.c_str());

    rowLabel(tr("Clock source"));
    ImGui::SetNextItemWidth(ui::rowFieldWidth());
    if (ui::beginCombo("##syncMode", modeLabel(current))) {
        for (SyncMode mode : kModes) {
            if (ImGui::Selectable(modeLabel(mode), mode == current)) {
                settings_.syncMode = syncModeName(mode);
                persist();
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("%s", tr("Automatic uses the best source that is present: Network, Pro DJ Link, Mixxx, timecode, a sync plugin, Ableton Link, MIDI clock, audio and finally manual."));

    rowLabel(tr("Latency"));
    ImGui::SetNextItemWidth(ui::rowFieldWidth());
    ui::sliderFloat("##syncLatency", &settings_.syncLatencyMs, -500.0f, 500.0f, "%.0f ms");
    if (ui::editCommitted()) {
        settings_.syncLatencyMs = std::clamp(settings_.syncLatencyMs, -500.0f, 500.0f);
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("Positive values move the beat forward, negative values hold it back. Use this to make up for delay in cables, network or screens."));

    if (ImGui::Checkbox(trId("Align to the bar start", "syncBarAlign"), &settings_.syncBarAlign)) {
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("Sources that report the position inside the bar also set the bar start. Turn this off to only follow the tempo and the beat."));

    const TempoFold fold = tempoFoldFromName(settings_.syncTempoFold.c_str());
    const char* foldLabels[] = {tr("Automatic"), tr("Off"), tr("Half time"), tr("Double time")};
    rowLabel(tr("Half and double time"));
    ImGui::SetNextItemWidth(ui::rowFieldWidth());
    if (ui::beginCombo("##syncTempoFold", foldLabels[static_cast<int>(fold)])) {
        for (int i = 0; i < 4; ++i) {
            const TempoFold option = static_cast<TempoFold>(i);
            if (ImGui::Selectable(foldLabels[i], option == fold)) {
                settings_.syncTempoFold = tempoFoldName(option);
                persist();
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("%s", tr("For Ableton Link and sync plugins. Automatic follows a session outside 40 to 240 BPM at double or half its tempo. Half time and Double time always do. Off treats such a session as not present."));
    ImGui::Spacing();
    const SyncSource active = clock.active();
    const LockState state = clock.state();
    const ImVec4 stateColor = lockColor(state);
    valueRow(tr("Active source"), sourceLabel(active));
    valueRow(tr("State"), lockLabel(state), &stateColor);
    valueRow("BPM", fixed(clock.bpm(), 2).c_str());
    const double errorMs = clock.phaseError() * 60.0 / std::max(1.0, clock.bpm()) * 1000.0;
    valueRow(tr("Phase error"), (fixed(errorMs, 1) + " ms").c_str());
    rowLabel(tr("Lock quality"));
    ImGui::ProgressBar(static_cast<float>(std::clamp(clock.lockQuality(), 0.0, 1.0)), ImVec2(ui::rowFieldWidth(), 0.0f), "");

    for (SyncSource source : kRealSources) {
        if (!clock.present(source)) {
            continue;
        }
        const std::string text = source == active ? std::string(tr("Present")) + " (" + tr("active") + ")" : std::string(tr("Present"));
        valueRow(sourceLabel(source), text.c_str(), &kGood);
    }
}

void App::drawSyncTrackerStatus(const LinkTracker& tracker, SyncSource source) {
    const BeatClock& clock = engine_.beatClock();
    const ImVec4 good = kGood;
    const ImVec4 warn = kWarn;
    const ImVec4 bad = kBad;
    if (!tracker.enabled()) {
        return;
    }
    const bool active = clock.active() == source;
    if (tracker.tempoRefused()) {
        valueRow(tr("Clock"), tr("Not followed: tempo outside 40 to 240 BPM"), &bad);
    } else if (tracker.stale()) {
        valueRow(tr("Clock"), tr("Not followed: the beat stands still"), &bad);
    } else if (!tracker.connected()) {
        valueRow(tr("Clock"), tr("Not followed: no peers"), &warn);
    } else if (!active) {
        valueRow(tr("Clock"), tr("Not followed: another source is active"), &warn);
    } else if (tracker.beatState() == LinkBeatState::Paused) {
        valueRow(tr("Clock"), tr("Tempo only: the source is stopped"), &warn);
    } else if (clock.locked()) {
        valueRow(tr("Clock"), tr("Locked"), &good);
    } else {
        valueRow(tr("Clock"), tr("Following, not locked yet"), &warn);
    }
    if (tracker.connected() && tracker.bpm() > 0.0) {
        std::string tempo = fixed(tracker.bpm(), 2) + " BPM";
        if (tracker.scale() != 1.0 && !tracker.tempoRefused()) {
            tempo += " -> " + fixed(tracker.clockBpm(), 2) + " BPM (" + (tracker.scale() < 1.0 ? std::string(tr("half time")) : std::string(tr("double time"))) + ")";
        }
        valueRow(tr("Peer tempo"), tempo.c_str());
        valueRow(tr("Beats per bar"), number(static_cast<unsigned long long>(tracker.quantum())).c_str());
        valueRow(tr("Beat position"), (fixed(tracker.phase() + 1.0, 2) + " / " + number(static_cast<unsigned long long>(tracker.quantum()))).c_str());
    }
    if (active) {
        const double errorMs = clock.phaseError() * 60.0 / std::max(1.0, clock.bpm()) * 1000.0;
        valueRow(tr("Phase error"), (fixed(clock.phaseError(), 3) + " " + tr("beats") + " (" + fixed(errorMs, 1) + " ms)").c_str());
    }
    valueRow(tr("Data age"), (fixed(tracker.dataAge() * 1000.0, 1) + " ms").c_str(), tracker.dataAge() > 0.25 ? &warn : nullptr);
    if (tracker.stale()) {
        valueRow(tr("Beat standing still for"), (fixed(tracker.stillFor(), 1) + " s").c_str(), &bad);
    }
    if (tracker.staleEvents() > 0) {
        valueRow(tr("Beat stood still / recovered"), (number(tracker.staleEvents()) + " / " + number(tracker.recoveries())).c_str());
    }
    if (tracker.foldChanges() > 0) {
        valueRow(tr("Half or double time changes"), number(tracker.foldChanges()).c_str());
    }
    if (sync_.sendingLocked()) {
        valueRow(tr("Sending tempo"), tr("Paused, Link and a sync plugin are both on"), &warn);
    } else if (tracker.sendTempo()) {
        valueRow(tr("Sending tempo"), (std::string(tr("On")) + ", " + number(tracker.tempoSent()) + " " + tr("sent")).c_str());
    } else {
        valueRow(tr("Sending tempo"), tr("Off"));
    }
    if (tracker.startStop()) {
        valueRow(tr("Start and stop"), (std::string(tr("On")) + ", " + number(tracker.transportSent()) + " " + tr("sent") + ", " + number(tracker.starts()) + " / " + number(tracker.stops()) + " " + tr("received")).c_str());
    } else {
        valueRow(tr("Start and stop"), tr("Off"));
    }
}

void App::drawSyncMidiSection() {
    const MidiClockTracker& midi = sync_.midiClock();
    const bool active = midi.active(sync_.midiNowSeconds());
    const ImVec4 good = kGood;
    valueRow(tr("Clock"), active ? tr("Receiving") : tr("Not receiving"), active ? &good : nullptr);
    if (active) {
        valueRow("BPM", fixed(midi.bpm(), 2).c_str());
        valueRow(tr("Transport"), midi.running() ? tr("Running") : tr("Stopped"));
        valueRow(tr("Position"), midi.positionKnown() ? tr("Known") : tr("Unknown, tempo only"));
    }
    valueRow(tr("Ticks"), number(midi.ticks()).c_str());
    if (midi.gaps() > 0) {
        valueRow(tr("Gaps"), number(midi.gaps()).c_str());
    }
    ImGui::TextDisabled("%s", tr("Choose the MIDI device on the Control page. Clock, start, stop and MTC use the same port."));
    if (settings_.midiDevice.empty()) {
        warnText(tr("No MIDI device is selected."));
    }
}

void App::drawSyncTimecodeSection() {
    auto persist = [this]() { saveSettings(settings_); };

    ImGui::PushFont(nullptr, 26.0f);
    if (sync_.timecodeActive()) {
        ImGui::TextColored(ui::kAccent, "%s", formatTimecode(sync_.timecode()).c_str());
    } else {
        ImGui::TextDisabled("--:--:--:--");
    }
    ImGui::PopFont();
    ImGui::SameLine();
    if (sync_.timecodeActive()) {
        const char* kind = sync_.timecodeSource() == TimecodeSource::Ltc ? "LTC" : sync_.timecodeSource() == TimecodeSource::Network ? tr("Network") : "MTC";
        const std::string text = std::string(kind) + "  " + rateText(sync_.timecode().rate);
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(kGood, "%s", text.c_str());
    } else {
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("%s", tr("No timecode"));
    }

    ImGui::Spacing();
    if (ltcDeviceListedFrame_ < 0) {
        sync_.refreshLtcDevices();
        ltcDeviceListedFrame_ = 0;
    }
    const std::vector<AudioDevice>& devices = sync_.ltcDevices();
    std::string currentName = tr("Off");
    if (!settings_.ltcDevice.empty()) {
        currentName = settings_.ltcDevice;
        for (const AudioDevice& device : devices) {
            if (device.id == settings_.ltcDevice) {
                currentName = device.name;
            }
        }
    }
    rowLabel(tr("LTC input"));
    const float ltcRefresh = ui::buttonWidth(tr("Refresh"));
    ImGui::SetNextItemWidth(ui::rowFieldWidthBeside(ltcRefresh));
    if (ui::beginCombo("##ltcDevice", currentName.c_str())) {
        if (ImGui::Selectable(tr("Off"), settings_.ltcDevice.empty())) {
            settings_.ltcDevice.clear();
            persist();
        }
        for (const AudioDevice& device : devices) {
            if (device.loopback) {
                continue;
            }
            ImGui::PushID(device.id.c_str());
            if (ImGui::Selectable(device.name.c_str(), device.id == settings_.ltcDevice)) {
                settings_.ltcDevice = device.id;
                persist();
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    ui::besideField(ltcRefresh);
    if (ImGui::Button(trId("Refresh", "ltcRefresh"))) {
        sync_.refreshLtcDevices();
    }

    if (!settings_.ltcDevice.empty()) {
        if (!sync_.ltcError().empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, kBad);
            ImGui::TextWrapped("%s", trMessage(sync_.ltcError()).c_str());
            ImGui::PopStyleColor();
        } else if (sync_.ltcRunning()) {
            const bool signal = sync_.ltc().signalSeen();
            const ImVec4 good = kGood;
            valueRow(tr("Input"), signal ? tr("Signal detected") : tr("No signal"), signal ? &good : nullptr);
            const std::string counts = number(sync_.ltc().frames()) + " " + tr("frames") + "   " + number(sync_.ltc().resyncs()) + " " + tr("resyncs") + "   " + number(sync_.ltc().rejected()) + " " + tr("rejected");
            valueRow("LTC", counts.c_str());
        }
    }
    rowLabel(tr("LTC input 2"));
    {
        std::string secondName = tr("Off");
        for (const AudioDevice& device : devices) {
            if (!settings_.ltcDevice2.empty() && device.id == settings_.ltcDevice2) {
                secondName = device.name;
            }
        }
        if (!settings_.ltcDevice2.empty() && secondName == tr("Off")) {
            secondName = settings_.ltcDevice2;
        }
        ImGui::SetNextItemWidth(ui::rowFieldWidth());
        if (ui::beginCombo("##ltcDevice2", secondName.c_str())) {
            if (ImGui::Selectable(tr("Off"), settings_.ltcDevice2.empty())) {
                settings_.ltcDevice2.clear();
                persist();
            }
            for (const AudioDevice& device : devices) {
                if (device.loopback) {
                    continue;
                }
                ImGui::PushID(device.id.c_str());
                if (ImGui::Selectable(device.name.c_str(), device.id == settings_.ltcDevice2)) {
                    settings_.ltcDevice2 = device.id;
                    persist();
                }
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("A second timecode only for clips that follow Timecode 2. It does not drive the clock, the cue list or the timeline."));
    }
    if (!settings_.ltcDevice2.empty()) {
        if (!sync_.ltc2Error().empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, kBad);
            ImGui::TextWrapped("%s", trMessage(sync_.ltc2Error()).c_str());
            ImGui::PopStyleColor();
        } else if (sync_.ltc2Running()) {
            const bool signal = sync_.ltc2().signalSeen();
            const ImVec4 good = kGood;
            valueRow(tr("Input 2"), signal ? tr("Signal detected") : tr("No signal"), signal ? &good : nullptr);
        }
    }
    ImGui::TextDisabled("%s", tr("LTC is read from its own audio input. Use a line input that only carries the timecode signal."));

    ImGui::Spacing();
    const TimecodeTracker& mtc = sync_.mtcTracker();
    const bool mtcRunning = mtc.running();
    const ImVec4 good = kGood;
    valueRow("MTC", mtcRunning ? tr("Receiving") : tr("Not receiving"), mtcRunning ? &good : nullptr);
    if (mtc.fixes() > 0) {
        const std::string counts = number(mtc.fixes()) + " " + tr("fixes") + "   " + number(mtc.jumps()) + " " + tr("jumps") + "   " + number(sync_.mtc().dropped()) + " " + tr("dropped");
        valueRow(tr("MTC statistics"), counts.c_str());
    }
    ImGui::TextDisabled("%s", tr("If LTC and MTC both run, LTC is used."));
}

void App::drawSyncDjLinkSection() {
    auto persist = [this]() { saveSettings(settings_); };
    if (ImGui::Checkbox(trId("Listen for Pro DJ Link beats", "djLinkEnable"), &settings_.djLinkEnabled)) {
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("Opens a UDP listener on port 50001 in your local network and follows the beat packets of the players."));

    ImGui::BeginDisabled(!settings_.djLinkEnabled);
    const int selected = std::clamp(settings_.djLinkPlayer, 0, kDjLinkMaxPlayer);
    const std::string playerText = selected == 0 ? std::string(tr("Automatic")) : std::string(tr("Player ")) + std::to_string(selected);
    rowLabel(tr("Follow player"));
    ImGui::SetNextItemWidth(ui::rowFieldWidth());
    if (ui::beginCombo("##djPlayer", playerText.c_str())) {
        for (int i = 0; i <= kDjLinkMaxPlayer; ++i) {
            const std::string label = i == 0 ? std::string(tr("Automatic")) : std::string(tr("Player ")) + std::to_string(i);
            if (ImGui::Selectable(label.c_str(), selected == i)) {
                settings_.djLinkPlayer = i;
                persist();
            }
        }
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();

    if (!settings_.djLinkEnabled) {
        ImGui::TextDisabled("%s", tr("Off. NyrexVJ does not listen on the network."));
        return;
    }
    if (!sync_.djLinkError().empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, kBad);
        ImGui::TextWrapped("%s", trMessage(sync_.djLinkError()).c_str());
        ImGui::PopStyleColor();
        return;
    }

    const DjLinkTracker& dj = sync_.djLink();
    const ImVec4 good = kGood;
    valueRow(tr("Listener"), sync_.djLinkListening() ? tr("Listening") : tr("Not listening"), sync_.djLinkListening() ? &good : nullptr);
    valueRow(tr("Beats"), dj.active() ? tr("Receiving") : tr("Not receiving"), dj.active() ? &good : nullptr);
    if (dj.active()) {
        valueRow(tr("Following"), (std::string(tr("Player ")) + std::to_string(dj.followed())).c_str());
        valueRow("BPM", fixed(dj.bpm(), 2).c_str());
        if (dj.beatInBar() > 0) {
            valueRow(tr("Beat in bar"), std::to_string(dj.beatInBar()).c_str());
        }
    }
    std::string seen;
    for (int i = 1; i <= kDjLinkMaxPlayer; ++i) {
        if (dj.playerSeen(i)) {
            seen += (seen.empty() ? "" : ", ") + std::to_string(i);
        }
    }
    valueRow(tr("Players seen"), seen.empty() ? "-" : seen.c_str());
    const std::string counts = number(dj.packets()) + " " + tr("packets") + "   " + number(dj.ignored()) + " " + tr("ignored") + "   " + number(dj.malformed()) + " " + tr("malformed");
    valueRow(tr("Packets"), counts.c_str());
    ImGui::TextDisabled("%s", tr("Only the beat packets are used. NyrexVJ never announces itself as a player and gets no play state."));
}

void App::drawSyncStageLinqSection() {
    auto persist = [this]() { saveSettings(settings_); };
    if (ImGui::Checkbox(trId("Listen for StageLinq devices", "stageLinqEnable"), &settings_.stageLinqEnabled)) {
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("Opens a UDP listener on port 51337 in your local network and lists the Denon DJ devices that announce themselves. NyrexVJ sends nothing. Off by default."));
    if (!settings_.stageLinqEnabled) {
        ImGui::TextDisabled("%s", tr("Off. NyrexVJ does not listen on the network."));
        return;
    }
    if (!sync_.stageLinqError().empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, kBad);
        ImGui::TextWrapped("%s", trMessage(sync_.stageLinqError()).c_str());
        ImGui::PopStyleColor();
        return;
    }

    const StageLinqTracker& tracker = sync_.stageLinq();
    const ImVec4 good = kGood;
    valueRow(tr("Listener"), sync_.stageLinqListening() ? tr("Listening") : tr("Not listening"), sync_.stageLinqListening() ? &good : nullptr);
    if (tracker.devices().empty()) {
        ImGui::TextDisabled("%s", tr("No device has announced itself yet."));
    }
    for (const StageLinqDevice& device : tracker.devices()) {
        const std::uint32_t address = device.address;
        const std::string where = std::to_string((address >> 24) & 255u) + "." + std::to_string((address >> 16) & 255u) + "." + std::to_string((address >> 8) & 255u) + "." + std::to_string(address & 255u) + ":" + std::to_string(device.servicePort);
        const std::string software = device.softwareName.empty() && device.softwareVersion.empty() ? std::string("-") : device.softwareName + " " + device.softwareVersion;
        const std::string text = where + "   " + software + "   " + fixed(tracker.secondsSince(device), 0) + " s";
        valueRow(device.deviceName.empty() ? tr("(no name)") : device.deviceName.c_str(), text.c_str(), &good);
    }
    const unsigned long long refused = tracker.dropped() + tracker.limited();
    const std::string counts = number(tracker.frames()) + " " + tr("frames") + "   " + number(tracker.other()) + " " + tr("ignored") + "   " + number(tracker.malformed()) + " " + tr("malformed") + "   " + number(refused) + " " + tr("dropped");
    valueRow(tr("Packets"), counts.c_str());
    ImGui::TextDisabled("%s", tr("Only the announcements of the devices are read, to show that they are there. No beats are read and nothing is sent."));
}

void App::drawSyncLinkSection() {
    auto persist = [this]() { saveSettings(settings_); };
    if (!sync_.linkBuilt()) {
        drawSyncLinkBridge();
        return;
    }
    if (ImGui::Checkbox(trId("Follow Ableton Link", "linkEnable"), &settings_.linkEnabled)) {
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("Joins a Link session in your local network and follows its tempo and beat. Link finds other apps with multicast UDP. Off by default. Nothing is sent to the other apps unless you turn on one of the two options below."));

    ImGui::BeginDisabled(!settings_.linkEnabled);
    rowLabel(tr("Beats per bar"));
    ImGui::SetNextItemWidth(ui::rowFieldWidth());
    if (ui::sliderInt("##linkQuantum", &settings_.linkQuantum, 1, 16, tr("%d beats"))) {
        settings_.linkQuantum = std::clamp(settings_.linkQuantum, 1, 16);
    }
    if (ui::editCommitted()) {
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("The number of beats in one bar of the Link session. Link peers agree on the position inside this length. 4 is the usual value."));
    if (ImGui::Checkbox(trId("Send my tempo to Link", "linkSendTempo"), &settings_.linkSendTempo)) {
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("Off by default. When on, the tempo of NyrexVJ is shared with every peer once, and again each time you change it, unless Link itself is the active source. The beat position of the peers is never changed."));
    if (ImGui::Checkbox(trId("Share play and pause", "linkStartStop"), &settings_.linkStartStop)) {
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("Off by default. Play and pause of NyrexVJ follow start and stop in the Link session and the other way round. Only peers that also have start/stop sync on take part."));
    ImGui::EndDisabled();
    if (sync_.sendingLocked()) {
        warnText(tr("Ableton Link and a sync plugin are both on, so neither of them sends tempo or play and pause. Turn one of them off to send again."));
    }

    if (!settings_.linkEnabled) {
        ImGui::TextDisabled("%s", tr("Off. NyrexVJ does not announce itself to Link peers."));
        return;
    }

    const LinkTracker& link = sync_.link();
    const ImVec4 good = kGood;
    const ImVec4 warn = kWarn;
    switch (sync_.linkStatus()) {
    case LinkStatus::Connected:
        valueRow(tr("Status"), tr("Connected"), &good);
        break;
    case LinkStatus::Alone:
        valueRow(tr("Status"), tr("No peers"), &warn);
        break;
    case LinkStatus::Unavailable:
        valueRow(tr("Status"), tr("Not available"), &warn);
        break;
    default:
        valueRow(tr("Status"), tr("Off"));
        break;
    }
    if (link.connected()) {
        valueRow(tr("Peers"), number(static_cast<unsigned long long>(link.peers())).c_str());
        valueRow(tr("Tempo"), (fixed(link.bpm(), 2) + " BPM").c_str());
        valueRow(tr("Beat in bar"), fixed(link.phase() + 1.0, 2).c_str());
        if (settings_.linkStartStop) {
            valueRow(tr("Transport"), link.playing() ? tr("Playing") : tr("Stopped"));
        }
    }
    drawSyncTrackerStatus(link, SyncSource::Link);
    const std::string seen = number(link.joins()) + " / " + number(link.leaves());
    valueRow(tr("Joined / left"), seen.c_str());
    valueRow(tr("Tempo changes"), number(link.tempoChanges()).c_str());
    valueRow(tr("Phase jumps"), number(link.jumps()).c_str());
    ImGui::TextDisabled("%s", tr("Other apps in the Link session can see this PC. Nothing is sent to them unless you turn on one of the options above."));
}

void App::drawSyncPluginSection() {
    if (!plugins_) {
        ImGui::TextDisabled("%s", tr("Plugins are switched off for this session."));
        return;
    }
    PluginHost& host = *plugins_;
    PluginSyncConfig choice = host.config().sync;
    std::vector<std::pair<std::string, std::string>> providers;
    for (const PluginInfo& info : host.plugins()) {
        if (info.state != PluginState::Loaded) {
            continue;
        }
        for (const PluginSourceDesc& source : info.sources) {
            if (source.kind == kPluginSourceKindSync) {
                providers.emplace_back(source.key, info.entry.manifest.name + ": " + source.name);
            }
        }
    }
    std::string preview = tr("None");
    if (!choice.source.empty()) {
        preview = choice.source;
        for (const auto& item : providers) {
            if (item.first == choice.source) {
                preview = item.second;
            }
        }
    }
    bool changed = false;
    rowLabel(tr("Sync provider"));
    ImGui::SetNextItemWidth(ui::px(280.0f));
    if (ui::beginCombo("##pluginSyncSource", preview.c_str())) {
        if (ImGui::Selectable(tr("None"), choice.source.empty())) {
            choice.source.clear();
            changed = true;
        }
        for (const auto& item : providers) {
            if (ImGui::Selectable(item.second.c_str(), choice.source == item.first)) {
                choice.source = item.first;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("%s", tr("A plugin of the category sync.provider can pass tempo, beat position and play state from another program or device. It is only followed when the clock source is Automatic or Plugin sync."));
    if (providers.empty()) {
        ImGui::TextDisabled("%s", tr("No sync provider plugin is loaded. Enable one in Settings, Plugins."));
    }
    if (choice.source.empty()) {
        if (changed) {
            host.setSyncChoice(choice);
            host.saveConfig();
        }
        ImGui::TextDisabled("%s", tr("Off. No plugin supplies the clock."));
        return;
    }

    rowLabel(tr("Beats per bar"));
    ImGui::SetNextItemWidth(ui::rowFieldWidth());
    if (ui::sliderInt("##pluginSyncQuantum", &choice.quantum, 1, 16, tr("%d beats"))) {
        choice.quantum = std::clamp(choice.quantum, 1, 16);
    }
    if (ui::editCommitted()) {
        changed = true;
    }
    ImGui::SetItemTooltip("%s", tr("The number of beats in one bar that is passed to the plugin. 4 is the usual value."));
    if (ImGui::Checkbox(trId("Send my tempo to the plugin", "pluginSyncSendTempo"), &choice.sendTempo)) {
        changed = true;
    }
    ImGui::SetItemTooltip("%s", tr("Off by default. When on, the tempo of NyrexVJ is passed to the plugin once, and again each time you change it, unless the plugin itself is the active source. The beat position of the plugin is never changed."));
    if (ImGui::Checkbox(trId("Share play and pause", "pluginSyncTransport"), &choice.transport)) {
        changed = true;
    }
    ImGui::SetItemTooltip("%s", tr("Off by default. Play and pause of NyrexVJ follow the transport of the plugin and the other way round, as far as the plugin supports it."));
    if (sync_.sendingLocked()) {
        warnText(tr("Ableton Link and a sync plugin are both on, so neither of them sends tempo or play and pause. Turn one of them off to send again."));
    }
    if (changed) {
        host.setSyncChoice(choice);
        host.saveConfig();
    }

    const ImVec4 good = kGood;
    const ImVec4 warn = kWarn;
    const ImVec4 bad = kBad;
    PluginSyncState state;
    double receivedAt = 0.0;
    unsigned long long sequence = 0;
    const bool hasState = pluginSyncProvider_ && pluginSyncProvider_->latest(state, receivedAt, sequence);
    const bool stale = pluginSyncProvider_ && steadyNowSeconds() - pluginSyncChangedAt_ > plugintable::kPluginSyncStale;
    if (!pluginSyncProvider_) {
        valueRow(tr("Status"), pluginSyncFailedKey_.empty() ? tr("Not available") : tr("Failed"), pluginSyncFailedKey_.empty() ? &warn : &bad);
    } else if (stale || !hasState) {
        valueRow(tr("Status"), tr("No answer"), &warn);
    } else if (state.status == NVJ_SYNC_OFFLINE) {
        valueRow(tr("Status"), tr("Offline"), &warn);
    } else if (state.status == NVJ_SYNC_CONNECTING) {
        valueRow(tr("Status"), tr("Connecting"), &warn);
    } else if (state.status == NVJ_SYNC_ALONE) {
        valueRow(tr("Status"), tr("No peers"), &warn);
    } else {
        valueRow(tr("Status"), tr("Connected"), &good);
    }
    if (pluginSyncProvider_ && hasState && !stale) {
        const bool usable = state.status == NVJ_SYNC_ALONE || state.status == NVJ_SYNC_ACTIVE;
        if (usable) {
            valueRow(tr("Participants"), number(state.participants).c_str());
            if ((state.flags & NVJ_SYNC_HAS_TEMPO) != 0u) {
                valueRow(tr("Tempo"), (fixed(state.bpm, 2) + " BPM").c_str());
            }
            if ((state.flags & NVJ_SYNC_HAS_BEAT) != 0u) {
                const double bar = std::max(1.0, static_cast<double>(choice.quantum));
                valueRow(tr("Beat in bar"), fixed(std::fmod(std::max(0.0, state.beat), bar) + 1.0, 2).c_str());
            }
            if ((state.flags & NVJ_SYNC_HAS_TRANSPORT) != 0u) {
                valueRow(tr("Transport"), state.playing != 0u ? tr("Playing") : tr("Stopped"));
            }
        }
    }
    if (pluginSyncProvider_) {
        valueRow(tr("Mode"), pluginSyncProvider_->isolated() ? tr("Own process") : tr("In NyrexVJ"));
        valueRow(tr("Last call"), (fixed(pluginSyncProvider_->lastCallMs(), 2) + " ms").c_str());
        if (pluginSyncProvider_->restarts() > 0) {
            valueRow(tr("Restarts"), number(pluginSyncProvider_->restarts()).c_str());
        }
        valueRow(tr("Tempo sent / transport sent"), (number(pluginSyncProvider_->tempoRequests()) + " / " + number(pluginSyncProvider_->transportRequests())).c_str());
    }
    const LinkTracker& tracker = sync_.pluginTracker();
    drawSyncTrackerStatus(tracker, SyncSource::Plugin);
    valueRow(tr("Joined / left"), (number(tracker.joins()) + " / " + number(tracker.leaves())).c_str());
    valueRow(tr("Tempo changes"), number(tracker.tempoChanges()).c_str());
    valueRow(tr("Phase jumps"), number(tracker.jumps()).c_str());
    if (!pluginSyncMessage_.empty()) {
        warnText(trMessage(pluginSyncMessage_).c_str());
    }
    if (!pluginSyncProvider_ || !pluginSyncFailedKey_.empty()) {
        if (ImGui::SmallButton(tr("Try again"))) {
            pluginSyncFailedKey_.clear();
            pluginSyncRetryAt_ = 0.0;
        }
        ImGui::SetItemTooltip("%s", tr("A plugin that failed stays switched off until NyrexVJ is restarted. This only helps when the plugin was not loaded yet."));
    }
    ImGui::TextDisabled("%s", tr("The plugin runs native code. Turn on Run in its own process in Settings, Plugins so that a crash only stops the plugin."));
}

void App::drawSyncMixxxSection() {
    auto persist = [this]() { saveSettings(settings_); };
    if (ImGui::Checkbox(trId("Follow Mixxx", "mixxxEnable"), &settings_.mixxxEnabled)) {
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("Reads the tempo, beat position, play state and crossfader of the Mixxx decks from a MIDI port. Mixxx needs the NyrexVJ mapping for this, the manual shows how to install it. Off by default. NyrexVJ sends nothing to Mixxx."));
    if (!settings_.mixxxEnabled) {
        ImGui::TextDisabled("%s", tr("Off. NyrexVJ does not open a MIDI port for Mixxx."));
        return;
    }

    MixxxInput& input = sync_.mixxxInput();
    if (!mixxxDevicesReady_) {
        input.refreshDevices();
        mixxxDevicesReady_ = true;
    }
    const std::vector<std::string>& devices = input.devices();
    rowLabel(tr("MIDI port"));
    const float refresh = ui::buttonWidth(tr("Refresh devices"));
    ImGui::SetNextItemWidth(ui::rowFieldWidthBeside(refresh));
    const std::string current = settings_.mixxxDevice.empty() ? std::string(tr("None")) : settings_.mixxxDevice;
    if (ui::beginCombo("##mixxxDevice", current.c_str())) {
        if (ImGui::Selectable(tr("None"), settings_.mixxxDevice.empty())) {
            settings_.mixxxDevice.clear();
            persist();
        }
        for (size_t i = 0; i < devices.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));
            if (ImGui::Selectable(devices[i].c_str(), devices[i] == settings_.mixxxDevice)) {
                settings_.mixxxDevice = devices[i];
                persist();
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("%s", tr("The MIDI port that the Mixxx mapping sends to. Use a port of its own: a loopback port on Windows, Midi Through or a virtual port on Linux. Not the port of your controller."));
    ui::besideField(refresh);
    if (ImGui::Button(trId("Refresh devices", "mixxxRefresh"))) {
        input.refreshDevices();
    }

    rowLabel(tr("Deck"));
    ImGui::SetNextItemWidth(ui::rowFieldWidth());
    const char* deckNames[] = {tr("Automatic"), "Deck 1", "Deck 2", "Deck 3", "Deck 4"};
    if (ui::beginCombo("##mixxxDeck", deckNames[std::clamp(settings_.mixxxDeck, 0, 4)])) {
        for (int i = 0; i <= 4; ++i) {
            if (ImGui::Selectable(deckNames[i], i == settings_.mixxxDeck)) {
                settings_.mixxxDeck = i;
                persist();
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("%s", tr("Automatic follows the playing deck that is the most audible, judged by its channel fader and the crossfader. A fixed deck is followed whether or not it is audible."));

    const MixxxTracker& mixxx = sync_.mixxx();
    const ImVec4 good = kGood;
    const ImVec4 warn = kWarn;
    switch (mixxx.status()) {
    case MixxxStatus::Following:
        valueRow(tr("Status"), tr("Following"), &good);
        break;
    case MixxxStatus::Idle:
        valueRow(tr("Status"), tr("Connected, no deck playing"), &warn);
        break;
    case MixxxStatus::Lost:
        valueRow(tr("Status"), tr("Lost, trying again"), &warn);
        break;
    case MixxxStatus::Incompatible:
        valueRow(tr("Status"), tr("Wrong script version"), &warn);
        break;
    default:
        valueRow(tr("Status"), tr("Waiting for Mixxx"), &warn);
        break;
    }
    if (settings_.mixxxDevice.empty()) {
        ImGui::TextDisabled("%s", tr("Choose the MIDI port that Mixxx sends to."));
    } else if (!input.running() && !input.error().empty()) {
        ImGui::TextColored(kBad, "%s", trMessage(input.error()).c_str());
    }
    const MixxxDiagnostics diagnostics = input.diagnose(mixxx, sync_.midiNowSeconds());
    if (const char* hint = mixxxHintText(mixxxSetupHint(diagnostics))) {
        warnText(hint);
    }
    if (mixxx.selected() >= 1) {
        const MixxxDeck& deck = mixxx.deck(mixxx.selected() - 1);
        valueRow(tr("Deck"), (std::string("Deck ") + std::to_string(mixxx.selected())).c_str());
        valueRow(tr("Tempo"), deck.bpm > 0.0 ? (fixed(deck.bpm, 2) + " BPM").c_str() : "-");
        valueRow(tr("Beat position"), fixed(deck.phase, 2).c_str());
        valueRow(tr("Transport"), deck.playing ? tr("Playing") : tr("Stopped"));
        valueRow(tr("Track loaded"), deck.loaded ? tr("Yes") : tr("No"));
        valueRow(tr("Sync leader"), deck.leader ? tr("Yes") : tr("No"));
        valueRow(tr("Cue"), deck.cue ? tr("On") : tr("Off"));
    }
    if (mixxx.crossfaderKnown()) {
        valueRow(tr("Crossfader"), fixed(mixxx.crossfader() * 2.0 - 1.0, 2).c_str());
    }
    valueRow(tr("Messages"), number(mixxx.messages()).c_str());
    valueRow(tr("Ignored"), number(mixxx.ignored()).c_str());
    valueRow(tr("Deck changes"), number(mixxx.switches()).c_str());
    valueRow(tr("Reconnects"), number(mixxx.reconnects()).c_str());
    valueRow(tr("Phase jumps"), number(mixxx.jumps()).c_str());
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ui::helpText(tr("All values come from Mixxx. NyrexVJ sends nothing to Mixxx. Mixxx does not report bars, so only the beat is aligned. Mixxx gives no track name or ID to scripts."));
    ImGui::PopStyleColor();
    if (ui::collapsingHeader(tr("Mixxx diagnostics"))) {
        valueRow(tr("Messages on the port"), number(diagnostics.portMessages).c_str());
        valueRow(tr("Other MIDI messages"), number(diagnostics.portOtherMessages).c_str());
        valueRow(tr("Since the last message"), diagnostics.sinceLastMessage >= 0.0 ? (fixed(diagnostics.sinceLastMessage, 1) + " s").c_str() : "-");
        valueRow(tr("Heartbeat interval (mean / p95 / max)"), intervalSummary(diagnostics.heartbeatInterval).c_str());
        valueRow(tr("Phase interval (mean / p95 / max)"), intervalSummary(diagnostics.phaseInterval).c_str());
        valueRow(tr("Decks reported (loaded / playing)"),
            (std::to_string(diagnostics.decksReported) + " (" + std::to_string(diagnostics.decksLoaded) + " / " + std::to_string(diagnostics.decksPlaying) + ")").c_str());
        for (size_t i = diagnostics.history.size(); i-- > 0;) {
            const MixxxStatusChange& change = diagnostics.history[i];
            const std::string line = fixed(std::max(diagnostics.now - change.time, 0.0), 1) + " s  " + mixxxStatusLabel(change.status);
            valueRow(i + 1 == diagnostics.history.size() ? tr("Status history (age)") : "", line.c_str());
        }
    }
    if (ImGui::Button(trId("Copy diagnostics", "mixxxCopyDiagnostics"))) {
        ImGui::SetClipboardText(mixxxDiagnosticsText(diagnostics, NYREXVJ_VERSION, platformLabel()).c_str());
        toast(tr("Copied"));
    }
    ImGui::SetItemTooltip("%s", tr("Copies the port, the counters, the intervals and the status history as text for a bug report. It contains the name of the MIDI port."));
}

void App::drawSyncNetworkSection() {
    auto persist = [this]() { saveSettings(settings_); };
    if (!netTextsReady_) {
        utf::copyTo(netHostText_, settings_.netSyncHost);
        utf::copyTo(netNameText_, settings_.netSyncName);
        netTextsReady_ = true;
    }
    const netsync::Role current = netsync::roleFromName(settings_.netSyncRole);
    const char* roleLabels[] = {tr("Off"), tr("Master"), tr("Follower")};
    const netsync::Role roles[] = {netsync::Role::Off, netsync::Role::Master, netsync::Role::Follower};
    int selected = 0;
    for (int i = 0; i < 3; ++i) {
        if (roles[i] == current) {
            selected = i;
        }
    }
    rowLabel(tr("Role"));
    ImGui::SetNextItemWidth(ui::rowFieldWidth());
    if (ui::beginCombo("##netRole", roleLabels[selected])) {
        for (int i = 0; i < 3; ++i) {
            if (ImGui::Selectable(roleLabels[i], i == selected)) {
                settings_.netSyncRole = netsync::roleName(roles[i]);
                persist();
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("%s", tr("The master sends beat, tempo, timecode and the show state. A follower takes them over. Media files are never sent: every PC needs its own copy."));

    if (current == netsync::Role::Off) {
        ImGui::TextDisabled("%s", tr("Off. NyrexVJ does not open a network port for the sync."));
        return;
    }

    rowLabel(tr("Name of this PC"));
    ImGui::SetNextItemWidth(ui::rowFieldWidth());
    ImGui::InputTextWithHint("##netName", "NyrexVJ", netNameText_, sizeof(netNameText_));
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        settings_.netSyncName = netNameText_;
        persist();
    }

    if (current == netsync::Role::Follower) {
        rowLabel(tr("Address of the master"));
        ImGui::SetNextItemWidth(ui::rowFieldWidth());
        ImGui::InputTextWithHint("##netHost", "192.168.1.20", netHostText_, sizeof(netHostText_));
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            settings_.netSyncHost = netHostText_;
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("The IPv4 address of the master PC, for example 192.168.1.20. For two programs on one PC use 127.0.0.1."));
        drawMediaSyncSection();
    }

    rowLabel(tr("Port"));
    int port = settings_.netSyncPort;
    ImGui::SetNextItemWidth(ui::px(120.0f));
    ImGui::InputInt("##netPort", &port, 0, 0);
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        settings_.netSyncPort = std::clamp(port, 1024, 65535);
        persist();
    }

    if (current == netsync::Role::Master) {
        if (ImGui::Checkbox(trId("Allow other PCs in the network", "netAllowRemote"), &settings_.netSyncAllowRemote)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("Off: only programs on this PC can connect. On: PCs in your network that have the key can connect."));
        if (settings_.netSyncAllowRemote) {
            warnText(tr("The port is open to your network. Only PCs with the key can take part, but the traffic is signed, not encrypted. Use it in a network you trust."));
        }
    } else {
        if (ImGui::Checkbox(trId("Follow the controls", "netFollowControls"), &settings_.netSyncFollowControls)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("Levels, colour, effects, macros and blackout of the master. The timeline and the cue list of this PC are paused while this is on."));
        if (ImGui::Checkbox(trId("Follow decks and clips", "netFollowClips"), &settings_.netSyncFollowClips)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("Starts the same clips and switches to the same deck as the master, when this PC has them."));
        if (ImGui::Checkbox(trId("Follow beat, tempo and timecode", "netFollowClock"), &settings_.netSyncFollowClock)) {
            persist();
        }
        ImGui::SetItemTooltip("%s", tr("Takes the beat clock and the timecode from the master and mirrors its play and pause."));
    }

    ImGuiStorage* storage = ImGui::GetStateStorage();
    const ImGuiID showId = ImGui::GetID("netShowKey");
    const bool showKey = storage->GetBool(showId, false);
    const std::string fingerprint = netSync_.keyFingerprint();
    rowLabel(tr("Key"));
    if (current == netsync::Role::Master) {
        char keyText[96] = {};
        utf::copyTo(keyText, netSync_.keyHex());
        ImGui::SetNextItemWidth(ui::px(260.0f));
        ImGui::InputText("##netKey", keyText, sizeof(keyText), ImGuiInputTextFlags_ReadOnly | (showKey ? 0 : ImGuiInputTextFlags_Password));
        ImGui::SameLine();
        if (ImGui::Button(showKey ? trId("Hide", "netKeyHide") : trId("Show", "netKeyShow"))) {
            storage->SetBool(showId, !showKey);
        }
        ImGui::SameLine();
        if (ImGui::Button(trId("Copy key", "netKeyCopy"))) {
            ImGui::SetClipboardText(netSync_.keyHex().c_str());
            toast(tr("Copied"));
        }
        ImGui::SameLine();
        if (ImGui::Button(trId("New key", "netKeyNew"))) {
            netSync_.regenerateKey();
        }
        ImGui::SetItemTooltip("%s", tr("A new key disconnects every follower until it gets the new key."));
        ImGui::TextDisabled("%s", tr("Copy the key to every follower PC. Do not share it or show it on a stream."));
    } else {
        ImGui::SetNextItemWidth(ui::px(260.0f));
        ImGui::InputTextWithHint("##netKeyPaste", tr("Paste the key of the master"), netKeyText_, sizeof(netKeyText_), ImGuiInputTextFlags_Password);
        ImGui::SameLine();
        if (ImGui::Button(trId("Use this key", "netKeyUse"))) {
            if (netSync_.importKey(netKeyText_)) {
                toast(tr("Key saved"));
                std::memset(netKeyText_, 0, sizeof(netKeyText_));
            } else {
                toast(tr("This is not a valid key"));
            }
        }
    }
    if (!fingerprint.empty()) {
        valueRow(tr("Key check code"), fingerprint.c_str());
        ImGui::SetItemTooltip("%s", tr("Both PCs must show the same code. It is not the key and is safe to read out loud."));
    } else if (current == netsync::Role::Follower) {
        warnText(tr("No key yet. Paste the key of the master and press the button."));
    }

    if (!netSync_.error().empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, kBad);
        ImGui::TextWrapped("%s", trMessage(netSync_.error()).c_str());
        ImGui::PopStyleColor();
    }
    if (!netSync_.warning().empty()) {
        warnText(trMessage(netSync_.warning()).c_str());
    }
    if (!netSync_.running()) {
        return;
    }

    const ImVec4 good = kGood;
    const ImVec4 warn = kWarn;
    const ImVec4 bad = kBad;
    if (current == netsync::Role::Master) {
        const netsync::Master* master = netSync_.master();
        const std::string listening = std::string(tr("Listening on port ")) + std::to_string(netSync_.localPort());
        valueRow(tr("Status"), listening.c_str(), &good);
        const std::vector<netsync::FollowerInfo> followers = master != nullptr ? master->followers() : std::vector<netsync::FollowerInfo>{};
        valueRow(tr("Followers"), std::to_string(followers.size()).c_str());
        for (const netsync::FollowerInfo& info : followers) {
            std::string state = info.compat == netsync::Compat::ClockOnly ? tr("Clock only (other version)") : info.live ? tr("In sync") : tr("Connecting");
            state += "   " + fixed(info.rtt * 1000.0, 1) + " ms";
            const std::string label = info.name.empty() ? std::string("?") : info.name;
            const ImVec4& color = info.compat == netsync::Compat::ClockOnly ? warn : info.live ? good : warn;
            valueRow(label.c_str(), state.c_str(), &color);
        }
        if (master != nullptr) {
            const netsync::Stats& s = master->stats();
            const std::string counts = number(s.received) + " " + tr("received") + "   " + number(s.sent) + " " + tr("sent") + "   " + number(s.badAuth + s.malformed + s.replays) + " " + tr("refused");
            valueRow(tr("Packets"), counts.c_str());
        }
        ImGui::TextDisabled("%s", tr("Followers cannot change the show on the master. They only send greetings, time pings and requests to resend."));
    } else {
        const netsync::Follower* follower = netSync_.follower();
        if (follower == nullptr) {
            return;
        }
        const netsync::FollowerPhase phase = follower->phase();
        const char* phaseText = tr("Connecting");
        const ImVec4* phaseColor = &warn;
        if (phase == netsync::FollowerPhase::Live) {
            phaseText = follower->compat() == netsync::Compat::ClockOnly ? tr("Clock only") : tr("In sync");
            phaseColor = follower->compat() == netsync::Compat::ClockOnly ? &warn : &good;
        } else if (phase == netsync::FollowerPhase::Syncing) {
            phaseText = tr("Getting the show state");
        } else if (phase == netsync::FollowerPhase::Lost) {
            phaseText = tr("Master lost, holding the last state");
            phaseColor = &bad;
        }
        valueRow(tr("Status"), phaseText, phaseColor);
        if (follower->lastReject() == netsync::RejectCode::Version) {
            warnText(tr("The master speaks a different protocol version. Update the older program."));
        } else if (follower->lastReject() == netsync::RejectCode::Full) {
            warnText(tr("The master has no free place for another follower."));
        }
        if (!follower->masterName().empty()) {
            const std::string master = follower->masterName() + "  (" + follower->masterVersion() + ")";
            valueRow(tr("Master"), master.c_str());
        }
        if (phase == netsync::FollowerPhase::Live && follower->compat() == netsync::Compat::ClockOnly) {
            warnText(tr("The master has a different program version with another show layout. Only the beat clock is followed, controls and clips are not."));
        }
        const netsync::ClockView view = netSync_.followingClock() ? follower->clock(steadyNowSeconds()) : netsync::ClockView{};
        if (view.valid) {
            valueRow(tr("Clock"), view.locked ? tr("Locked") : tr("Adjusting"), view.locked ? &good : &warn);
            const std::string detail = fixed(view.offset * 1000.0, 1) + " ms " + tr("offset") + "   " + fixed(view.roundTrip * 1000.0, 1) + " ms " + tr("round trip") + "   " + fixed(view.jitter * 1000.0, 1) + " ms " + tr("jitter") + "   " + fixed(view.driftPpm, 0) + " ppm";
            valueRow(tr("Measured"), detail.c_str());
            valueRow(tr("Tempo"), (fixed(view.bpm, 2) + " BPM" + (view.running ? "" : std::string("  ") + tr("paused"))).c_str());
        } else if (settings_.netSyncFollowClock && phase == netsync::FollowerPhase::Live) {
            valueRow(tr("Clock"), tr("Waiting for the clock of the master"), &warn);
        }
        const SyncMode mode = syncModeFromName(settings_.syncMode.c_str());
        if (settings_.netSyncFollowClock && mode != SyncMode::Auto && mode != SyncMode::Manual && mode != SyncMode::Network) {
            warnText(tr("The clock source of this PC is set to something else, so the network clock is not used. Choose Automatic or Network as clock source."));
        }
        const netsync::ApplyStats& applied = netSync_.applyStats();
        const std::string counts = number(applied.controls) + " " + tr("controls") + "   " + number(applied.clipsStarted) + " " + tr("clips") + "   " + number(applied.decksSwitched) + " " + tr("deck switches");
        valueRow(tr("Applied"), counts.c_str());
        const std::vector<netsync::Mismatch>& mismatches = netSync_.mismatches();
        if (!mismatches.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, kWarn);
            const std::string title = std::string(tr("Different from the master")) + " (" + std::to_string(mismatches.size()) + ")";
            ImGui::TextUnformatted(title.c_str());
            ImGui::PopStyleColor();
            ImGui::SetItemTooltip("%s", tr("These clips and decks are not the same on this PC. Clips that do not match are not started."));
            int shown = 0;
            for (const netsync::Mismatch& mismatch : mismatches) {
                if (shown++ >= 10) {
                    break;
                }
                std::string line;
                if (mismatch.kind == netsync::MismatchKind::MissingDeck || mismatch.kind == netsync::MismatchKind::DifferentDeck) {
                    line = std::string(tr("Deck ")) + std::to_string(mismatch.deck + 1) + ": " + mismatch.name + " " + (mismatch.kind == netsync::MismatchKind::MissingDeck ? tr("is not in use here") : tr("has another name here"));
                } else {
                    line = std::string(tr("Layer ")) + std::to_string(mismatch.layer + 1) + " / " + tr("column ") + std::to_string(mismatch.column + 1) + ": " + mismatch.name + " " + (mismatch.kind == netsync::MismatchKind::MissingClip ? tr("is missing on this PC") : tr("is another clip here"));
                }
                ImGui::BulletText("%s", line.c_str());
            }
            if (mismatches.size() > 10) {
                ImGui::TextDisabled("+ %zu", mismatches.size() - 10);
            }
        }
        if (phase == netsync::FollowerPhase::Lost) {
            ImGui::TextDisabled("%s", tr("The tempo keeps running at the last value. Local timeline and cues stay paused. It reconnects on its own."));
        }
    }
    ImGui::TextDisabled("%s", tr("This follows beat, tempo and show state over the network. It is not a hardware frame lock: two outputs can differ by about one frame."));
}

void App::drawSyncCueSection() {
    auto persist = [this]() { saveSettings(settings_); };
    std::vector<Cue>& cues = sync_.cues();

    if (ImGui::Checkbox(trId("Run cues", "cuesEnable"), &settings_.cuesEnabled)) {
        persist();
    }
    ImGui::SetItemTooltip("%s", tr("Fires each cue once when the timecode passes its time. Cues do not fire after large jumps."));

    const CueRunner& runner = sync_.cueRunner();
    if (settings_.cuesEnabled) {
        if (runner.tracking()) {
            valueRow(tr("Position"), formatTimecode(sync_.timecode()).c_str());
        } else {
            valueRow(tr("Position"), tr("Waiting for timecode"));
        }
        if (runner.skipped() > 0) {
            valueRow(tr("Skipped after jumps"), number(runner.skipped()).c_str());
        }
    }

    FrameRate rate = FrameRate::Fps25;
    if (sync_.timecodeSource() == TimecodeSource::Network) {
        rate = sync_.networkTracker().rate();
    } else if (sync_.timecodeSource() == TimecodeSource::Ltc) {
        rate = sync_.ltcTracker().rate();
    } else if (sync_.timecodeSource() == TimecodeSource::Mtc) {
        rate = sync_.mtcTracker().rate();
    } else if (sync_.ltcTracker().everSeen()) {
        rate = sync_.ltcTracker().rate();
    } else if (sync_.mtcTracker().everSeen()) {
        rate = sync_.mtcTracker().rate();
    }

    ImGui::Spacing();
    bool openPicker = false;
    bool needSort = false;
    int removeRow = -1;
    if (cues.empty()) {
        ImGui::TextDisabled("%s", tr("No cues yet. Add a cue to trigger a clip, column or value at a timecode."));
    } else {
        const float height = std::min(260.0f, 34.0f + static_cast<float>(cues.size()) * 28.0f);
        const ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY;
        if (ImGui::BeginTable("##cueTable", 4, flags, ImVec2(0.0f, height))) {
            ImGui::TableSetupColumn(tr("Time"), ImGuiTableColumnFlags_WidthFixed, 120.0f);
            ImGui::TableSetupColumn(tr("Action"), ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn(tr("Value"), ImGuiTableColumnFlags_WidthFixed, 110.0f);
            ImGui::TableSetupColumn("##cueButtons", ImGuiTableColumnFlags_WidthFixed, 110.0f);
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableHeadersRow();
            for (size_t i = 0; i < cues.size(); ++i) {
                Cue& cue = cues[i];
                const int row = static_cast<int>(i);
                ImGui::PushID(row);
                ImGui::TableNextRow();

                ImGui::TableSetColumnIndex(0);
                char text[24];
                if (cueEditRow_ == row) {
                    std::memcpy(text, cueTimeBuffer_, sizeof(text));
                } else {
                    std::snprintf(text, sizeof(text), "%s", formatTimecode(timecodeFromSeconds(cue.seconds, rate)).c_str());
                }
                ImGui::SetNextItemWidth(-FLT_MIN);
                ImGui::InputText("##time", text, sizeof(text));
                if (ImGui::IsItemActive()) {
                    cueEditRow_ = row;
                    std::memcpy(cueTimeBuffer_, text, sizeof(cueTimeBuffer_));
                }
                if (ImGui::IsItemDeactivatedAfterEdit()) {
                    Timecode parsed;
                    if (parseTimecode(text, rate, parsed)) {
                        cue.seconds = timecodeToSeconds(parsed);
                        needSort = true;
                        sync_.markCuesDirty();
                    }
                }
                if (!ImGui::IsItemActive() && cueEditRow_ == row) {
                    cueEditRow_ = -1;
                }

                ImGui::TableSetColumnIndex(1);
                const std::string label = targetLabelById(cue.target);
                if (ImGui::Selectable(label.c_str())) {
                    cueTargetPick_ = row;
                    cueFilter_[0] = '\0';
                    openPicker = true;
                }

                ImGui::TableSetColumnIndex(2);
                const int targetIndex = controlTargetIndex(cue.target);
                const ControlKind kind = targetIndex >= 0 ? controlTargets()[static_cast<size_t>(targetIndex)].kind : ControlKind::Continuous;
                if (kind == ControlKind::Trigger) {
                    ImGui::AlignTextToFramePadding();
                    ImGui::TextDisabled("%s", tr("trigger"));
                } else if (kind == ControlKind::Toggle) {
                    bool on = cue.value > 0.5f;
                    if (ImGui::Checkbox("##on", &on)) {
                        cue.value = on ? 1.0f : 0.0f;
                        sync_.markCuesDirty();
                    }
                } else {
                    ImGui::SetNextItemWidth(-FLT_MIN);
                    if (ImGui::DragFloat("##value", &cue.value, 0.005f, 0.0f, 1.0f, "%.2f")) {
                        cue.value = std::clamp(cue.value, 0.0f, 1.0f);
                        sync_.markCuesDirty();
                    }
                }

                ImGui::TableSetColumnIndex(3);
                if (ImGui::SmallButton(trId("Test", "cueTest"))) {
                    control_.fireTarget(cue.target, cue.value);
                }
                ImGui::SameLine();
                if (ImGui::SmallButton(trId("Delete", "cueDelete"))) {
                    removeRow = row;
                }
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
    }

    if (removeRow >= 0 && removeRow < static_cast<int>(cues.size())) {
        cues.erase(cues.begin() + removeRow);
        cueEditRow_ = -1;
        sync_.markCuesDirty();
    }
    if (needSort) {
        sortCues(cues);
        cueEditRow_ = -1;
    }

    ImGui::BeginDisabled(cues.size() >= kMaxCues);
    if (ImGui::Button(trId("Add cue", "cueAdd"))) {
        cueTargetPick_ = -1;
        cueFilter_[0] = '\0';
        openPicker = true;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::TextDisabled("%s", sync_.timecodeActive() ? tr("The new cue is placed at the current timecode.") : tr("Without timecode the new cue is placed after the last one."));
    if (cues.size() >= kMaxCues) {
        warnText(tr("The cue list is full."));
    }

    if (openPicker) {
        ImGui::OpenPopup("##pickCueTarget");
    }
    ui::setNextWindowSize(ImVec2(420.0f, 360.0f), ImGuiCond_Appearing);
    if (ImGui::BeginPopup("##pickCueTarget")) {
        ImGui::TextColored(ui::kAccent, "%s", tr("Choose what the cue does"));
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::IsWindowAppearing()) {
            ImGui::SetKeyboardFocusHere();
        }
        ImGui::InputTextWithHint("##cueFilter", tr("Search"), cueFilter_, sizeof(cueFilter_));
        const std::string filter = lower(cueFilter_);
        const auto& targets = controlTargets();
        std::vector<std::pair<int, std::string>> shown;
        for (size_t i = 0; i < targets.size(); ++i) {
            std::string entry = targetLabel(targets[i]);
            if (filter.empty() || lower(entry).find(filter) != std::string::npos || lower(targets[i].id).find(filter) != std::string::npos) {
                shown.emplace_back(static_cast<int>(i), std::move(entry));
            }
        }
        ImGui::BeginChild("##cuePickList", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders);
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(shown.size()));
        while (clipper.Step()) {
            for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
                const auto& entry = shown[static_cast<size_t>(row)];
                ImGui::PushID(row);
                if (ImGui::Selectable(entry.second.c_str())) {
                    const std::string& id = targets[static_cast<size_t>(entry.first)].id;
                    if (cueTargetPick_ >= 0 && cueTargetPick_ < static_cast<int>(cues.size())) {
                        cues[static_cast<size_t>(cueTargetPick_)].target = id;
                    } else if (cues.size() < kMaxCues) {
                        Cue cue;
                        cue.target = id;
                        cue.value = 1.0f;
                        if (sync_.timecodeActive()) {
                            cue.seconds = sync_.timecodeSeconds();
                        } else if (!cues.empty()) {
                            cue.seconds = cues.back().seconds + 1.0;
                        }
                        cues.push_back(cue);
                        sortCues(cues);
                    }
                    sync_.markCuesDirty();
                    ImGui::CloseCurrentPopup();
                }
                ImGui::PopID();
            }
        }
        ImGui::EndChild();
        ImGui::EndPopup();
    }
}

}

namespace nvj {

void App::drawMediaSyncSection() {
    if (!ImGui::TreeNode(tr("Missing media from the master"))) {
        return;
    }
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("Copies the media this PC is missing from the master into the media folder. On the master the web API must be on and open to the network."));
    ImGui::PopTextWrapPos();
    rowLabel(tr("API port of the master"));
    ImGui::SetNextItemWidth(ui::px(120.0f));
    ImGui::InputInt("##mediaSyncPort", &mediaSyncPort_, 0, 0);
    mediaSyncPort_ = std::clamp(mediaSyncPort_, 1, 65535);
    rowLabel(tr("API key of the master"));
    ImGui::SetNextItemWidth(ui::rowFieldWidth());
    ImGui::InputTextWithHint("##mediaSyncKey", tr("only when the master asks for one"), mediaSyncKey_, sizeof(mediaSyncKey_), ImGuiInputTextFlags_Password);
    int missing = 0;
    for (const ClipDef& clip : clipLibrary()) {
        missing += clip.isFilePlaceholder() && (clip.kind == ClipKind::VideoFile || clip.kind == ClipKind::ImageFile || clip.kind == ClipKind::AudioFile) ? 1 : 0;
    }
    ImGui::Text(tr("Missing here: %d"), missing);
    if (mediaSync_.running.load()) {
        const unsigned long long total = std::max<unsigned long long>(mediaSync_.total.load(), 1ull);
        char overlay[96];
        std::snprintf(overlay, sizeof(overlay), "%d / %d", mediaSync_.filesDone.load(), mediaSync_.filesTotal.load());
        ImGui::ProgressBar(static_cast<float>(static_cast<double>(mediaSync_.done.load()) / static_cast<double>(total)), ImVec2(ui::px(260.0f), 0.0f), overlay);
        if (ImGui::SmallButton(trId("Cancel", "mediaSyncCancel"))) {
            mediaSync_.cancel = true;
        }
    } else {
        ImGui::BeginDisabled(missing == 0 || settings_.netSyncHost.empty());
        if (ImGui::Button(tr("Get the missing media"))) {
            startMediaSync();
        }
        ImGui::EndDisabled();
    }
    {
        std::lock_guard<std::mutex> lock(mediaSync_.mutex);
        if (!mediaSync_.status.empty()) {
            ImGui::TextWrapped("%s", mediaSync_.status.c_str());
        }
    }
    ImGui::TreePop();
}

void App::startMediaSync() {
    stopMediaSync();
    std::vector<std::string> names;
    for (const ClipDef& clip : clipLibrary()) {
        if (clip.isFilePlaceholder() && (clip.kind == ClipKind::VideoFile || clip.kind == ClipKind::ImageFile || clip.kind == ClipKind::AudioFile)) {
            names.push_back(clip.name);
        }
    }
    if (names.empty()) {
        return;
    }
    const std::string host = settings_.netSyncHost;
    const int port = mediaSyncPort_;
    const std::string key = mediaSyncKey_;
    const std::filesystem::path folder = std::filesystem::path(userDataDir()) / "cache" / "from-master";
    mediaSync_.cancel = false;
    mediaSync_.running = true;
    mediaSync_.done = 0;
    mediaSync_.total = 0;
    mediaSync_.filesDone = 0;
    mediaSync_.filesTotal = static_cast<int>(names.size());
    mediaSync_.collected = false;
    {
        std::lock_guard<std::mutex> lock(mediaSync_.mutex);
        mediaSync_.status = tr("Copying from the master...");
        mediaSync_.fetched.clear();
    }
    mediaSync_.worker = std::thread(guarded("Media sync", [this, names, host, port, key, folder]() {
        int ok = 0;
        std::string lastError;
        for (const std::string& name : names) {
            if (mediaSync_.cancel.load()) {
                break;
            }
            const mediasync::Fetcher fetcher = [&](const std::string& clip, unsigned long long offset, mediasync::Chunk& chunk, std::string& error) {
                return mediasync::fetchChunk(host, port, key, clip, offset, chunk, error);
            };
            std::filesystem::path saved;
            std::string error;
            const unsigned long long base = mediaSync_.done.load();
            const bool fetched = mediasync::fetchFile(fetcher, name, folder, saved, [&](unsigned long long done, unsigned long long total) {
                mediaSync_.total = std::max<unsigned long long>(mediaSync_.total.load(), base + total);
                mediaSync_.done = base + done;
                return !mediaSync_.cancel.load();
            }, error);
            if (fetched) {
                ++ok;
                std::lock_guard<std::mutex> lock(mediaSync_.mutex);
                mediaSync_.fetched.emplace_back(name, pathToUtf8(saved));
            } else {
                lastError = name + ": " + trMessage(error);
                logLine("Media from the master: " + lastError);
            }
            ++mediaSync_.filesDone;
        }
        std::lock_guard<std::mutex> lock(mediaSync_.mutex);
        mediaSync_.status = std::to_string(ok) + " / " + std::to_string(names.size()) + (lastError.empty() ? std::string() : "  " + lastError);
        mediaSync_.running = false;
    }));
}

void App::serviceMediaSync() {
    if (mediaSync_.running.load() || mediaSync_.collected || !mediaManager_.idle()) {
        return;
    }
    if (mediaSync_.worker.joinable()) {
        mediaSync_.worker.join();
    }
    mediaSync_.collected = true;
    std::vector<std::pair<std::string, std::string>> pairs;
    {
        std::lock_guard<std::mutex> lock(mediaSync_.mutex);
        pairs = mediaSync_.fetched;
    }
    if (!pairs.empty()) {
        mediaManager_.startRelink(pairs, mediaDirectory());
        toast(std::to_string(pairs.size()) + " " + tr("files copied from the master and linked"));
    }
}

void App::stopMediaSync() {
    mediaSync_.cancel = true;
    if (mediaSync_.worker.joinable()) {
        mediaSync_.worker.join();
    }
    mediaSync_.running = false;
}

}
