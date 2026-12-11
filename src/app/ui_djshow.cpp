#include "app/app.hpp"
#include "platform/platform.hpp"

#include "app/ui_common.hpp"
#include "app/ui_targets.hpp"
#include "core/log.hpp"
#include "core/settings.hpp"

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

namespace nvj {

namespace {

const ImVec4 kGood(0.45f, 0.85f, 0.45f, 1.0f);
const ImVec4 kBad(1.0f, 0.4f, 0.35f, 1.0f);
const ImVec4 kWarn(1.0f, 0.65f, 0.2f, 1.0f);

constexpr float kLabelColumn = 210.0f;

std::string fixed(double value, int digits) {
    char buffer[48];
    std::snprintf(buffer, sizeof(buffer), "%.*f", digits, value);
    return buffer;
}

void rowLabel(const char* label) {
    ImGui::TextDisabled("%s", label);
    ImGui::SameLine(ui::px(kLabelColumn));
}

void valueRow(const char* label, const std::string& value, const ImVec4* color = nullptr) {
    rowLabel(label);
    if (color != nullptr) {
        ImGui::PushStyleColor(ImGuiCol_Text, *color);
    }
    ImGui::TextWrapped("%s", value.c_str());
    if (color != nullptr) {
        ImGui::PopStyleColor();
    }
}

void coloredText(const std::string& text, const ImVec4& color) {
    ImGui::PushStyleColor(ImGuiCol_Text, color);
    ImGui::TextWrapped("%s", text.c_str());
    ImGui::PopStyleColor();
}

const char* modeLabel(DjMode mode) {
    switch (mode) {
    case DjMode::Off:
        return tr("Off");
    case DjMode::DryRun:
        return tr("Dry run");
    case DjMode::Live:
        return tr("Live");
    }
    return "";
}

const char* stateLabel(DjState state) {
    switch (state) {
    case DjState::Off:
        return tr("Off");
    case DjState::NoSet:
        return tr("No set chosen");
    case DjState::Idle:
        return tr("Waiting for a song");
    case DjState::Waiting:
        return tr("Waiting for the next bar");
    case DjState::Playing:
        return tr("Following the clock");
    case DjState::Held:
        return tr("Held: cues are skipped");
    case DjState::ClockHeld:
        return tr("Held: the clock is gone");
    }
    return "";
}

const char* commandLabel(DjCommand command) {
    switch (command) {
    case DjCommand::Next:
        return tr("Next song");
    case DjCommand::Previous:
        return tr("Previous song");
    case DjCommand::Restart:
        return tr("Restart song");
    case DjCommand::Hold:
        return tr("Hold");
    case DjCommand::Resume:
        return tr("Resume");
    case DjCommand::Release:
        return tr("Give hand moves back");
    case DjCommand::ManualOnly:
        return tr("Manual only");
    case DjCommand::Automatic:
        return tr("Automatic again");
    }
    return "";
}

const char* startLabel(DjStart start) {
    return start == DjStart::Now ? tr("Right away") : tr("At the next bar line");
}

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

const char* hintLabel(DjTempoHint hint) {
    switch (hint) {
    case DjTempoHint::Matches:
        return tr("Tempo fits");
    case DjTempoHint::MatchesHalfOrDouble:
        return tr("Tempo fits at half or double speed");
    case DjTempoHint::Differs:
        return tr("Tempo differs");
    default:
        return "";
    }
}

const char* issueLabel(DjIssueKind kind) {
    switch (kind) {
    case DjIssueKind::NoSongs:
        return tr("The set has no songs");
    case DjIssueKind::MissingCueSet:
        return tr("The cue set of this song does not exist");
    case DjIssueKind::EmptyCueSet:
        return tr("The cue set of this song has no cues");
    case DjIssueKind::DuplicateTrigger:
        return tr("This song shares a trigger with an earlier song");
    case DjIssueKind::CommandTriggerClash:
        return tr("A song trigger is also bound to a command");
    case DjIssueKind::UnknownTarget:
        return tr("A cue points to a control that does not exist or may not be used");
    case DjIssueKind::EmptyTimecodeWindow:
        return tr("A timecode window is empty");
    case DjIssueKind::NoTriggers:
        return tr("This song has no trigger, so only the buttons can start it");
    }
    return "";
}

const char* traceLabel(DjTraceKind kind) {
    switch (kind) {
    case DjTraceKind::SongChosen:
        return tr("Song chosen");
    case DjTraceKind::SongStarted:
        return tr("Song started");
    case DjTraceKind::SongForced:
        return tr("Song started without a usable bar line");
    case DjTraceKind::Fired:
        return tr("Cue written");
    case DjTraceKind::Dry:
        return tr("Cue in dry run");
    case DjTraceKind::SkippedJump:
        return tr("Cues skipped after a jump");
    case DjTraceKind::SkippedHold:
        return tr("Cue skipped while held");
    case DjTraceKind::BlockedHand:
        return tr("Blocked by a hand move");
    case DjTraceKind::HandMove:
        return tr("Hand move noticed");
    case DjTraceKind::Refused:
        return tr("Cue refused");
    case DjTraceKind::Command:
        return tr("Command");
    case DjTraceKind::ClockLost:
        return tr("Clock lost");
    case DjTraceKind::ClockBack:
        return tr("Clock back");
    case DjTraceKind::Rewind:
        return tr("Rewound");
    case DjTraceKind::Reanchor:
        return tr("Position kept after the clock changed");
    case DjTraceKind::Repeated:
        return tr("Same song again");
    }
    return "";
}

std::string triggerText(const DjTrigger& trigger) {
    switch (trigger.kind) {
    case DjTriggerKind::Midi: {
        const char* kind = trigger.midi == DjMidiKind::Note ? tr("Note") : (trigger.midi == DjMidiKind::Program ? tr("Program change") : tr("Controller"));
        std::string text = std::string(kind) + " " + std::to_string(trigger.number) + ", ";
        text += trigger.channel == 0 ? std::string(tr("any channel")) : std::string(tr("channel")) + " " + std::to_string(trigger.channel);
        return text;
    }
    case DjTriggerKind::Osc:
        return "OSC " + trigger.address;
    case DjTriggerKind::Timecode:
        return std::string(tr("Timecode")) + " " + fixed(trigger.from, 1) + " s - " + fixed(trigger.to, 1) + " s";
    case DjTriggerKind::Title:
        return std::string(tr("Track title contains")) + " \"" + trigger.address + "\"";
    }
    return "";
}

const char* storeError(const std::string& error) {
    if (error == "The set is too large to export") {
        return tr("The set is too large to export");
    }
    if (error == "The file could not be written") {
        return tr("The file could not be written");
    }
    if (error == "The file is too large") {
        return tr("The file is too large");
    }
    if (error == "This is not a DJ show set file") {
        return tr("This is not a DJ show set file");
    }
    return tr("The file could not be read");
}

std::string songTitle(const DjSet& set, int index) {
    if (index < 0 || static_cast<size_t>(index) >= set.songs.size()) {
        return "-";
    }
    return std::to_string(index + 1) + "  " + set.songs[static_cast<size_t>(index)].name;
}

}

void App::updateDjShow(double dt) {
    const DjMode mode = djModeFromName(settings_.djShowMode);
    djShow_.configure(mode, settings_.djShowSet);
    DjFrame frame;
    frame.dt = dt;
    const BeatClock& clock = engine_.beatClock();
    frame.beat = clock.beat();
    frame.bpm = clock.bpm();
    frame.beatsPerBar = engine_.comp.beatsPerBar;
    frame.running = !engine_.paused;
    frame.lock = clock.state();
    frame.source = clock.active();
    frame.clockJumps = clock.jumps();
    frame.phaseError = clock.phaseError();
    frame.timecodeValid = sync_.timecodeActive();
    frame.timecodeSeconds = sync_.timecodeSeconds();
    frame.allowed = !netSync_.suppressesAutomation();
    djShow_.pollTitleFile(settings_.djTitleFile, dt);
    djShow_.update(frame);
}

void App::closeDjShow() {
    if (djUi_.active) {
        djShow_.cancelLearn();
        djUi_.learnFor = DjLearnFor::None;
        djUi_.active = false;
    }
}

void App::drawDjShowWindow() {
    if (!djShowOpen_) {
        closeDjShow();
        return;
    }
    ui::setNextWindowSize(ImVec2(1020.0f, 800.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("DJ show automation")) + "###djShowWindow";
    const auto drawStart = std::chrono::steady_clock::now();
    if (!ui::beginTool(title.c_str(), &djShowOpen_)) {
        ImGui::End();
        return;
    }
    djUi_.active = true;
    if (ImGui::BeginTabBar("##djShowTabs")) {
        const auto flagsFor = [this](int index) { return djUi_.requestTab == index ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None; };
        if (ImGui::BeginTabItem(tr("Live"), nullptr, flagsFor(0))) {
            drawDjShowLive();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(tr("Sets"), nullptr, flagsFor(1))) {
            drawDjShowSets();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(tr("Log"), nullptr, flagsFor(2))) {
            drawDjShowLog();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    djUi_.requestTab = -1;
    ImGui::End();
    djUi_.drawMicros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - drawStart).count();
}

void App::drawDjShowLive() {
    DjShowRunner& runner = djShow_.runner();
    const DjLibrary& library = djShow_.library();
    ImGui::TextWrapped("%s", tr("Follow a DJ set with scenes and cues. You give each song a trigger you choose yourself: a MIDI note, a program change, a controller, an OSC message or a timecode window. Each song has a cue set that is played on the beat clock. Off by default. What you move by hand always wins."));
    ImGui::TextWrapped("%s", tr("NyrexVJ does not recognise tracks. Pro DJ Link only tells it the beats, never the title, and the tempo is shown as a hint only. StageLinq and Rekordbox are not part of this build."));

    const DjMode mode = djModeFromName(settings_.djShowMode);
    if (ui::section(tr("Mode"))) {
        if (ui::beginCombo(tr("Run the show"), modeLabel(mode))) {
            for (const DjMode choice : {DjMode::Off, DjMode::DryRun, DjMode::Live}) {
                if (ImGui::Selectable(modeLabel(choice), choice == mode)) {
                    settings_.djShowMode = djModeName(choice);
                    saveSettings(settings_);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Off does nothing. Dry run follows the show and only lists what would happen, nothing is moved. Live moves the controls."));
        if (mode == DjMode::Live) {
            coloredText(tr("Live: the show moves controls. A control you move by hand is left alone until you give it back."), kWarn);
        }
        const std::string activeName = settings_.djShowSet.empty() ? std::string(tr("None")) : settings_.djShowSet;
        if (ui::beginCombo(tr("Active set"), activeName.c_str())) {
            if (ImGui::Selectable(tr("None"), settings_.djShowSet.empty())) {
                settings_.djShowSet.clear();
                saveSettings(settings_);
            }
            for (const DjSet& entry : library.sets) {
                if (ImGui::Selectable(entry.name.c_str(), entry.name == settings_.djShowSet)) {
                    settings_.djShowSet = entry.name;
                    saveSettings(settings_);
                }
            }
            ImGui::EndCombo();
        }
    }

    const bool djIdle = mode == DjMode::Off || !runner.hasSet();
    if (ui::section(tr("Status"))) {
        const DjState state = runner.state();
        const ImVec4* stateColor = state == DjState::Playing ? &kGood : (state == DjState::Off || state == DjState::Idle ? nullptr : &kWarn);
        valueRow(tr("State"), stateLabel(state), stateColor);
        if (djIdle) {
            if (mode != DjMode::Off && !runner.hasSet()) {
                coloredText(tr("Choose a set above, or make one on the Sets tab."), kWarn);
            }
        } else {
            const DjSet& set = runner.set();
            valueRow(tr("Song"), runner.song() >= 0 ? songTitle(set, runner.song()) : std::string("-"));
            if (runner.pending() >= 0) {
                valueRow(tr("Next song"), songTitle(set, runner.pending()), &kWarn);
            }
            if (runner.song() >= 0) {
                valueRow(tr("Position"), std::string(tr("Bar")) + " " + std::to_string(runner.bar()) + ", " + tr("beat") + " " + std::to_string(runner.beatInBar()) + "  (" + fixed(runner.position(), 2) + " " + tr("beats") + ")");
                const double toNext = runner.beatsToNextCue();
                valueRow(tr("Next cue in"), toNext >= 0.0 ? fixed(toNext, 2) + " " + tr("beats") : std::string(tr("No more cues")));
            }
            const BeatClock& clock = engine_.beatClock();
            valueRow(tr("Beat clock"), std::string(sourceLabel(clock.active())) + ", " + lockLabel(clock.state()) + ", " + fixed(clock.bpm(), 1) + " BPM");
            if (runner.clockLost()) {
                valueRow(tr("Clock lost for"), fixed(runner.lostSeconds(), 1) + " s", &kWarn);
                if (runner.clockAccepted()) {
                    coloredText(tr("You chose to carry on with the free-running clock."), kWarn);
                }
            }
            if (runner.drifting()) {
                coloredText(tr("The clock drifts from the DJ beat. Cues still play. Check the sync tab."), kWarn);
            }
            valueRow(tr("Controls left to your hand"), std::to_string(runner.overriddenCount()), runner.overriddenCount() > 0 ? &kWarn : nullptr);
        }
    }
    if (ui::section(tr("Track titles"))) {
        DjShowUi& titleView = djUi_;
        if (!titleView.titleFileShown) {
            std::snprintf(titleView.titleFile, sizeof(titleView.titleFile), "%s", settings_.djTitleFile.c_str());
            titleView.titleFileShown = true;
        }
        ImGui::SetNextItemWidth(ui::px(420.0f));
        if (ImGui::InputTextWithHint("##djTitleFile", tr("Text file with the playing title"), titleView.titleFile, sizeof(titleView.titleFile), ImGuiInputTextFlags_EnterReturnsTrue) || ImGui::IsItemDeactivatedAfterEdit()) {
            settings_.djTitleFile = titleView.titleFile;
            saveSettings(settings_);
        }
        ImGui::SetItemTooltip("%s", tr("Many now-playing tools for DJ software write the current track into a text file. NyrexVJ reads its first line once per second."));
        ImGui::TextDisabled("%s", (std::string(tr("OSC with a text argument:")) + " " + kDjTitleAddress).c_str());
        const std::string& last = djShow_.lastTitle();
        ImGui::TextUnformatted((std::string(tr("Last title:")) + " " + (last.empty() ? std::string(tr("none yet")) : last)).c_str());
    }
    if (djIdle) {
        return;
    }
    const DjSet& set = runner.set();

    if (ui::section(tr("Buttons"))) {
        if (ImGui::Button(tr("Previous song"))) {
            runner.command(DjCommand::Previous);
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Restart song"))) {
            runner.command(DjCommand::Restart);
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Next song"))) {
            runner.command(DjCommand::Next);
        }
        if (runner.held()) {
            if (ImGui::Button(tr("Resume"))) {
                runner.command(DjCommand::Resume);
            }
        } else if (ImGui::Button(tr("Hold"))) {
            runner.command(DjCommand::Hold);
        }
        ImGui::SetItemTooltip("%s", tr("While held, cues that come due are skipped, never played late."));
        if (runner.state() == DjState::ClockHeld) {
            ImGui::SameLine();
            if (ImGui::Button(tr("Carry on without the clock"))) {
                runner.command(DjCommand::Resume);
            }
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(runner.overriddenCount() == 0);
        if (ImGui::Button(tr("Give hand moves back"))) {
            runner.command(DjCommand::Release);
        }
        ImGui::EndDisabled();
        bool manual = runner.manualOnly();
        if (ImGui::Checkbox(tr("Manual only: songs start only from the buttons and commands"), &manual)) {
            runner.command(manual ? DjCommand::ManualOnly : DjCommand::Automatic);
        }
    }

    if (ui::section(tr("Songs"))) {
        for (size_t i = 0; i < set.songs.size(); ++i) {
            const DjSong& song = set.songs[i];
            ImGui::PushID(static_cast<int>(i));
            const bool current = runner.song() == static_cast<int>(i);
            if (current) {
                ImGui::PushStyleColor(ImGuiCol_Text, ui::kAccent);
            }
            ImGui::Text("%zu  %s", i + 1, song.name.c_str());
            if (current) {
                ImGui::PopStyleColor();
            }
            ImGui::SameLine(ui::px(300.0f));
            if (ImGui::SmallButton(tr("Start"))) {
                runner.select(static_cast<int>(i), DjReason::Manual);
            }
            if (song.bpm > 0.0) {
                ImGui::SameLine();
                const DjTempoHint hint = djTempoHint(song.bpm, engine_.beatClock().bpm());
                ImGui::TextDisabled("%s BPM  %s", fixed(song.bpm, 1).c_str(), hintLabel(hint));
            }
            std::string triggers;
            for (const DjTrigger& trigger : song.triggers) {
                triggers += (triggers.empty() ? "" : "   ") + triggerText(trigger);
            }
            if (!triggers.empty()) {
                ImGui::TextDisabled("    %s", triggers.c_str());
            }
            ImGui::PopID();
        }
    }
}

void App::drawDjShowSets() {
    DjShowUi& view = djUi_;
    DjLibrary library = djShow_.library();
    bool changed = false;
    std::string pickedTarget;

    if (djShow_.store().damaged()) {
        coloredText(tr("The DJ show file could not be read. A copy was kept next to it."), kWarn);
    }
    DjTrigger learned;
    if (view.learnFor != DjLearnFor::None && djShow_.takeLearned(learned)) {
        if (view.selectedSet >= 0 && static_cast<size_t>(view.selectedSet) < library.sets.size()) {
            DjSet& target = library.sets[static_cast<size_t>(view.selectedSet)];
            if (view.learnFor == DjLearnFor::SongTrigger && view.selectedSong >= 0 && static_cast<size_t>(view.selectedSong) < target.songs.size()) {
                DjSong& song = target.songs[static_cast<size_t>(view.selectedSong)];
                if (song.triggers.size() < kDjMaxTriggers) {
                    song.triggers.push_back(learned);
                    changed = true;
                }
            } else if (view.learnFor == DjLearnFor::CommandTrigger) {
                if (view.learnIndex >= 0 && static_cast<size_t>(view.learnIndex) < target.commands.size()) {
                    target.commands[static_cast<size_t>(view.learnIndex)].trigger = learned;
                    changed = true;
                } else if (target.commands.size() < kDjMaxCommands) {
                    DjCommandBinding binding;
                    binding.command = static_cast<DjCommand>(std::clamp(view.newCommand, 0, kDjCommandCount - 1));
                    binding.trigger = learned;
                    target.commands.push_back(binding);
                    changed = true;
                }
            }
        }
        view.learnFor = DjLearnFor::None;
    }
    if (view.learnFor != DjLearnFor::None) {
        coloredText(tr("Waiting for a MIDI note, program change, controller or OSC message. Send it from your controller now."), kWarn);
        if (ImGui::Button(tr("Cancel"))) {
            djShow_.cancelLearn();
            view.learnFor = DjLearnFor::None;
        }
    }

    if (ui::section(tr("Sets"))) {
        if (library.sets.empty()) {
            ImGui::TextDisabled("%s", tr("No sets yet"));
        }
        if (view.selectedSet >= static_cast<int>(library.sets.size())) {
            view.selectedSet = -1;
        }
        for (size_t i = 0; i < library.sets.size(); ++i) {
            const DjSet& entry = library.sets[i];
            const std::string label = entry.name + "  (" + std::to_string(entry.songs.size()) + " " + tr("songs") + ", " + std::to_string(entry.cueSets.size()) + " " + tr("cue sets") + ")###djset" + std::to_string(i);
            if (ImGui::Selectable(label.c_str(), view.selectedSet == static_cast<int>(i))) {
                view.selectedSet = static_cast<int>(i);
                view.selectedSong = -1;
                view.selectedCueSet = -1;
                std::snprintf(view.setName, sizeof(view.setName), "%s", entry.name.c_str());
                std::snprintf(view.setNote, sizeof(view.setNote), "%s", entry.note.c_str());
            }
        }
        ImGui::TextDisabled("%zu / %zu", library.sets.size(), kDjMaxSets);
        if (ImGui::Button(tr("New set"))) {
            if (addDjSet(library, tr("New set"))) {
                view.selectedSet = static_cast<int>(library.sets.size()) - 1;
                view.selectedSong = -1;
                view.selectedCueSet = -1;
                std::snprintf(view.setName, sizeof(view.setName), "%s", library.sets.back().name.c_str());
                view.setNote[0] = '\0';
                changed = true;
            }
        }
        const bool haveSet = view.selectedSet >= 0 && static_cast<size_t>(view.selectedSet) < library.sets.size();
        ImGui::BeginDisabled(!haveSet);
        ImGui::SameLine();
        if (ImGui::Button(tr("Duplicate")) && haveSet && library.sets.size() < kDjMaxSets) {
            DjSet copy = library.sets[static_cast<size_t>(view.selectedSet)];
            std::vector<std::string> taken;
            for (const DjSet& entry : library.sets) {
                taken.push_back(entry.name);
            }
            copy.name = freeDjName(taken, copy.name);
            library.sets.push_back(copy);
            view.selectedSet = static_cast<int>(library.sets.size()) - 1;
            std::snprintf(view.setName, sizeof(view.setName), "%s", copy.name.c_str());
            changed = true;
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Delete"))) {
            view.confirmDelete = true;
            ImGui::OpenPopup("##djDeleteSet");
        }
        ImGui::EndDisabled();
        if (ImGui::BeginPopupModal("##djDeleteSet", &view.confirmDelete, ImGuiWindowFlags_AlwaysAutoResize)) {
            const bool valid = view.selectedSet >= 0 && static_cast<size_t>(view.selectedSet) < library.sets.size();
            ImGui::TextWrapped("%s", tr("Delete this set with all its songs and cues? This cannot be undone."));
            if (valid) {
                ImGui::TextUnformatted(library.sets[static_cast<size_t>(view.selectedSet)].name.c_str());
            }
            if (ImGui::Button(tr("Delete")) && valid) {
                const std::string removed = library.sets[static_cast<size_t>(view.selectedSet)].name;
                library.sets.erase(library.sets.begin() + view.selectedSet);
                if (settings_.djShowSet == removed) {
                    settings_.djShowSet.clear();
                    saveSettings(settings_);
                }
                view.selectedSet = -1;
                view.selectedSong = -1;
                view.selectedCueSet = -1;
                view.confirmDelete = false;
                changed = true;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button(tr("Cancel"))) {
                view.confirmDelete = false;
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        if (view.selectedSet >= 0 && static_cast<size_t>(view.selectedSet) < library.sets.size()) {
            DjSet& set = library.sets[static_cast<size_t>(view.selectedSet)];
            if (ui::section(tr("Selected set"))) {
                ImGui::SetNextItemWidth(ui::px(260.0f));
                ImGui::InputTextWithHint("##djSetName", tr("Name"), view.setName, sizeof(view.setName));
                ImGui::SameLine();
                if (ImGui::Button(tr("Rename"))) {
                    std::string name = view.setName;
                    if (!name.empty() && name.size() <= kDjMaxName && name != set.name && library.find(name) < 0) {
                        if (settings_.djShowSet == set.name) {
                            settings_.djShowSet = name;
                            saveSettings(settings_);
                        }
                        set.name = name;
                        view.message = tr("Set renamed");
                        view.messageGood = true;
                        changed = true;
                    } else {
                        view.message = tr("A set with this name exists, or the name is empty");
                        view.messageGood = false;
                    }
                }
                ImGui::SetNextItemWidth(ui::px(520.0f));
                if (ImGui::InputTextWithHint("##djSetNote", tr("Note"), view.setNote, sizeof(view.setNote)) && std::string(view.setNote).size() <= kDjMaxNote) {
                    set.note = view.setNote;
                    changed = true;
                }
                if (!view.message.empty()) {
                    coloredText(view.message, view.messageGood ? kGood : kBad);
                }
            }

            if (ui::section(tr("Options"))) {
                if (ui::beginCombo(tr("A song starts"), startLabel(set.options.start))) {
                    for (const DjStart choice : {DjStart::NextBar, DjStart::Now}) {
                        if (ImGui::Selectable(startLabel(choice), choice == set.options.start)) {
                            set.options.start = choice;
                            changed = true;
                        }
                    }
                    ImGui::EndCombo();
                }
                ImGui::SetItemTooltip("%s", tr("At the next bar line the cue beats count from a bar of the beat clock. Right away they count from the moment the song is chosen."));
                double loss = set.options.lossSeconds;
                ImGui::SetNextItemWidth(ui::px(140.0f));
                if (ImGui::InputDouble(tr("Hold after the clock is gone (s)"), &loss, 1.0, 5.0, "%.0f")) {
                    set.options.lossSeconds = std::clamp(loss, 0.0, kDjMaxLossSeconds);
                    changed = true;
                }
                ImGui::SetItemTooltip("%s", tr("When the beat clock disappears, cues keep going on the free-running clock for this long, then they are skipped until the clock is back or you carry on."));
                if (ImGui::Checkbox(tr("Launch clips and columns at the exact beat"), &set.options.exactLaunch)) {
                    changed = true;
                }
                ImGui::SetItemTooltip("%s", tr("On: clip and column cues ignore the launch quantize so they land on their own beat. Off: they follow the launch quantize."));
                if (ImGui::Checkbox(tr("Keep hand moves across songs until given back"), &set.options.handUntilReleased)) {
                    changed = true;
                }
            }

            if (ui::section(tr("Songs"))) {
                if (view.selectedSong >= static_cast<int>(set.songs.size())) {
                    view.selectedSong = -1;
                }
                for (size_t i = 0; i < set.songs.size(); ++i) {
                    const std::string label = songTitle(set, static_cast<int>(i)) + "###djsong" + std::to_string(i);
                    if (ImGui::Selectable(label.c_str(), view.selectedSong == static_cast<int>(i))) {
                        view.selectedSong = static_cast<int>(i);
                    }
                }
                ImGui::TextDisabled("%zu / %zu", set.songs.size(), kDjMaxSongs);
                if (ImGui::Button(tr("Add song")) && addDjSong(set)) {
                    view.selectedSong = static_cast<int>(set.songs.size()) - 1;
                    changed = true;
                }
                const bool haveSong = view.selectedSong >= 0 && static_cast<size_t>(view.selectedSong) < set.songs.size();
                ImGui::BeginDisabled(!haveSong);
                ImGui::SameLine();
                if (ImGui::Button(tr("Move up")) && haveSong && view.selectedSong > 0) {
                    std::swap(set.songs[static_cast<size_t>(view.selectedSong)], set.songs[static_cast<size_t>(view.selectedSong) - 1]);
                    --view.selectedSong;
                    changed = true;
                }
                ImGui::SameLine();
                if (ImGui::Button(tr("Move down")) && haveSong && static_cast<size_t>(view.selectedSong) + 1 < set.songs.size()) {
                    std::swap(set.songs[static_cast<size_t>(view.selectedSong)], set.songs[static_cast<size_t>(view.selectedSong) + 1]);
                    ++view.selectedSong;
                    changed = true;
                }
                ImGui::SameLine();
                if (ImGui::Button(tr("Remove song")) && haveSong) {
                    removeDjSong(set, static_cast<size_t>(view.selectedSong));
                    view.selectedSong = -1;
                    changed = true;
                }
                ImGui::EndDisabled();

                if (view.selectedSong >= 0 && static_cast<size_t>(view.selectedSong) < set.songs.size()) {
                    DjSong& song = set.songs[static_cast<size_t>(view.selectedSong)];
                    char nameBuffer[64];
                    std::snprintf(nameBuffer, sizeof(nameBuffer), "%s", song.name.c_str());
                    ImGui::SetNextItemWidth(ui::px(260.0f));
                    if (ImGui::InputTextWithHint("##djSongName", tr("Song name"), nameBuffer, sizeof(nameBuffer)) && nameBuffer[0] != '\0' && std::string(nameBuffer).size() <= kDjMaxName) {
                        song.name = nameBuffer;
                        changed = true;
                    }
                    const std::string cuePreview = song.cueSet.empty() ? std::string(tr("None")) : song.cueSet;
                    if (ui::beginCombo(tr("Cue set"), cuePreview.c_str())) {
                        if (ImGui::Selectable(tr("None"), song.cueSet.empty())) {
                            song.cueSet.clear();
                            changed = true;
                        }
                        for (const DjCueSet& entry : set.cueSets) {
                            if (ImGui::Selectable(entry.name.c_str(), entry.name == song.cueSet)) {
                                song.cueSet = entry.name;
                                changed = true;
                            }
                        }
                        ImGui::EndCombo();
                    }
                    double bpm = song.bpm;
                    ImGui::SetNextItemWidth(ui::px(140.0f));
                    if (ImGui::InputDouble(tr("Tempo hint (BPM, 0 for none)"), &bpm, 1.0, 5.0, "%.1f")) {
                        if (bpm == 0.0 || (bpm >= kMinBpm / 2.0 && bpm <= 400.0)) {
                            song.bpm = bpm;
                            changed = true;
                        }
                    }
                    ImGui::SetItemTooltip("%s", tr("Only shown next to the live tempo. It never chooses a song."));

                    ImGui::TextDisabled("%s", tr("Triggers"));
                    for (size_t i = 0; i < song.triggers.size(); ++i) {
                        ImGui::PushID(static_cast<int>(i));
                        ImGui::BulletText("%s", triggerText(song.triggers[i]).c_str());
                        ImGui::SameLine();
                        if (ImGui::SmallButton(tr("Remove"))) {
                            song.triggers.erase(song.triggers.begin() + static_cast<std::ptrdiff_t>(i));
                            changed = true;
                            ImGui::PopID();
                            break;
                        }
                        ImGui::PopID();
                    }
                    if (song.triggers.empty()) {
                        ImGui::TextDisabled("%s", tr("No triggers yet"));
                    }
                    const bool room = song.triggers.size() < kDjMaxTriggers;
                    ImGui::BeginDisabled(!room || view.learnFor != DjLearnFor::None);
                    if (ImGui::Button(tr("Learn a MIDI or OSC message"))) {
                        djShow_.startLearn();
                        view.learnFor = DjLearnFor::SongTrigger;
                    }
                    ImGui::SetNextItemWidth(ui::px(260.0f));
                    ImGui::InputTextWithHint("##djOsc", tr("OSC address, for example /show/song1"), view.oscAddress, sizeof(view.oscAddress));
                    ImGui::SameLine();
                    if (ImGui::Button(tr("Add OSC trigger"))) {
                        DjTrigger trigger;
                        trigger.kind = DjTriggerKind::Osc;
                        trigger.address = view.oscAddress;
                        if (djTriggerUsable(trigger)) {
                            song.triggers.push_back(trigger);
                            view.oscAddress[0] = '\0';
                            changed = true;
                        }
                    }
                    ImGui::SetNextItemWidth(ui::px(260.0f));
                    ImGui::InputTextWithHint("##djTitle", tr("Part of the track title"), view.titlePart, sizeof(view.titlePart));
                    ImGui::SameLine();
                    if (ImGui::Button(tr("Add title trigger"))) {
                        DjTrigger trigger;
                        trigger.kind = DjTriggerKind::Title;
                        trigger.address = djCleanTitle(view.titlePart);
                        if (djTriggerUsable(trigger)) {
                            song.triggers.push_back(trigger);
                            view.titlePart[0] = '\0';
                            changed = true;
                        }
                    }
                    ImGui::SetItemTooltip("%s", tr("The song starts when the title of the playing track contains this text. Upper and lower case do not matter."));
                    ImGui::SetNextItemWidth(ui::px(110.0f));
                    ImGui::InputDouble("##djTcFrom", &view.timecodeFrom, 0.0, 0.0, "%.1f s");
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(ui::px(110.0f));
                    ImGui::InputDouble("##djTcTo", &view.timecodeTo, 0.0, 0.0, "%.1f s");
                    ImGui::SameLine();
                    if (ImGui::Button(tr("Add timecode window"))) {
                        DjTrigger trigger;
                        trigger.kind = DjTriggerKind::Timecode;
                        trigger.from = view.timecodeFrom;
                        trigger.to = view.timecodeTo;
                        if (djTriggerUsable(trigger)) {
                            song.triggers.push_back(trigger);
                            changed = true;
                        }
                    }
                    ImGui::EndDisabled();
                }
            }

            if (ui::section(tr("Cue sets"))) {
                if (view.selectedCueSet >= static_cast<int>(set.cueSets.size())) {
                    view.selectedCueSet = -1;
                }
                for (size_t i = 0; i < set.cueSets.size(); ++i) {
                    const std::string label = set.cueSets[i].name + "  (" + std::to_string(set.cueSets[i].cues.size()) + " " + tr("cues") + ")###djcueset" + std::to_string(i);
                    if (ImGui::Selectable(label.c_str(), view.selectedCueSet == static_cast<int>(i))) {
                        view.selectedCueSet = static_cast<int>(i);
                        std::snprintf(view.cueSetName, sizeof(view.cueSetName), "%s", set.cueSets[i].name.c_str());
                    }
                }
                if (ImGui::Button(tr("Add cue set")) && addDjCueSet(set, tr("Cue set"))) {
                    view.selectedCueSet = static_cast<int>(set.cueSets.size()) - 1;
                    std::snprintf(view.cueSetName, sizeof(view.cueSetName), "%s", set.cueSets.back().name.c_str());
                    changed = true;
                }
                const bool haveCueSet = view.selectedCueSet >= 0 && static_cast<size_t>(view.selectedCueSet) < set.cueSets.size();
                ImGui::BeginDisabled(!haveCueSet);
                ImGui::SameLine();
                if (ImGui::Button(tr("Remove cue set")) && haveCueSet) {
                    removeDjCueSet(set, static_cast<size_t>(view.selectedCueSet));
                    view.selectedCueSet = -1;
                    changed = true;
                }
                ImGui::EndDisabled();
                if (view.selectedCueSet >= 0 && static_cast<size_t>(view.selectedCueSet) < set.cueSets.size()) {
                    DjCueSet& cueSet = set.cueSets[static_cast<size_t>(view.selectedCueSet)];
                    ImGui::SetNextItemWidth(ui::px(260.0f));
                    ImGui::InputTextWithHint("##djCueSetName", tr("Name"), view.cueSetName, sizeof(view.cueSetName));
                    ImGui::SameLine();
                    if (ImGui::Button(tr("Rename cue set"))) {
                        if (renameDjCueSet(set, static_cast<size_t>(view.selectedCueSet), view.cueSetName)) {
                            changed = true;
                        }
                    }
                    for (size_t i = 0; i < cueSet.cues.size(); ++i) {
                        DjCue& cue = cueSet.cues[i];
                        ImGui::PushID(static_cast<int>(i));
                        double beat = cue.beat;
                        ImGui::SetNextItemWidth(ui::px(90.0f));
                        if (ImGui::InputDouble("##beat", &beat, 0.0, 0.0, "%.2f") && beat >= 0.0 && beat <= kDjMaxBeat && std::isfinite(beat)) {
                            DjCue moved = cue;
                            moved.beat = beat;
                            removeDjCue(cueSet, i);
                            addDjCue(cueSet, moved);
                            changed = true;
                            ImGui::PopID();
                            break;
                        }
                        ImGui::SameLine();
                        const std::string targetText = targetLabelById(cue.target);
                        if (ImGui::Button((targetText + "###target").c_str(), ImVec2(ui::px(320.0f), 0.0f))) {
                            view.pickCue = static_cast<int>(i);
                            view.pickRequest = true;
                        }
                        ImGui::SameLine();
                        ImGui::SetNextItemWidth(ui::px(110.0f));
                        float value = cue.value;
                        if (ImGui::SliderFloat("##value", &value, 0.0f, 1.0f, "%.2f")) {
                            cue.value = value;
                            changed = true;
                        }
                        ImGui::SameLine();
                        if (ImGui::SmallButton(tr("Remove"))) {
                            removeDjCue(cueSet, i);
                            changed = true;
                            ImGui::PopID();
                            break;
                        }
                        ImGui::PopID();
                    }
                    ImGui::SetNextItemWidth(ui::px(110.0f));
                    ImGui::InputDouble("##djNewBeat", &view.newCueBeat, 0.0, 0.0, "%.2f");
                    ImGui::SameLine();
                    if (ImGui::Button(tr("Add cue at this beat"))) {
                        view.pickCue = -2;
                        view.pickRequest = true;
                    }
                    ImGui::TextDisabled("%zu / %zu", cueSet.cues.size(), kDjMaxCues);
                }
            }

            if (ui::section(tr("Commands"))) {
                ImGui::TextDisabled("%s", tr("A command is a trigger of your own that steers the show, for example a pedal for the next song."));
                for (size_t i = 0; i < set.commands.size(); ++i) {
                    ImGui::PushID(static_cast<int>(i));
                    ImGui::Text("%s  -  %s", commandLabel(set.commands[i].command), triggerText(set.commands[i].trigger).c_str());
                    ImGui::SameLine();
                    ImGui::BeginDisabled(view.learnFor != DjLearnFor::None);
                    if (ImGui::SmallButton(tr("Learn again"))) {
                        djShow_.startLearn();
                        view.learnFor = DjLearnFor::CommandTrigger;
                        view.learnIndex = static_cast<int>(i);
                    }
                    ImGui::EndDisabled();
                    ImGui::SameLine();
                    if (ImGui::SmallButton(tr("Remove"))) {
                        set.commands.erase(set.commands.begin() + static_cast<std::ptrdiff_t>(i));
                        changed = true;
                        ImGui::PopID();
                        break;
                    }
                    ImGui::PopID();
                }
                const int commandIndex = std::clamp(view.newCommand, 0, kDjCommandCount - 1);
                ImGui::SetNextItemWidth(ui::px(240.0f));
                if (ui::beginCombo("##djNewCommand", commandLabel(static_cast<DjCommand>(commandIndex)))) {
                    for (int i = 0; i < kDjCommandCount; ++i) {
                        if (ImGui::Selectable(commandLabel(static_cast<DjCommand>(i)), i == commandIndex)) {
                            view.newCommand = i;
                        }
                    }
                    ImGui::EndCombo();
                }
                ImGui::SameLine();
                ImGui::BeginDisabled(set.commands.size() >= kDjMaxCommands || view.learnFor != DjLearnFor::None);
                if (ImGui::Button(tr("Add command: learn a trigger"))) {
                    djShow_.startLearn();
                    view.learnFor = DjLearnFor::CommandTrigger;
                    view.learnIndex = -1;
                }
                ImGui::EndDisabled();
            }

            if (ui::section(tr("Checks"))) {
                const std::vector<DjIssue> issues = checkDjSet(set, [](const std::string& target) { return djTargetKindOf(target); });
                if (issues.empty()) {
                    coloredText(tr("Nothing found"), kGood);
                }
                for (const DjIssue& issue : issues) {
                    std::string text = issueLabel(issue.kind);
                    if (issue.song >= 0 && static_cast<size_t>(issue.song) < set.songs.size()) {
                        text += "  (" + set.songs[static_cast<size_t>(issue.song)].name + ")";
                    }
                    if (issue.cueSet >= 0 && static_cast<size_t>(issue.cueSet) < set.cueSets.size() && issue.cue >= 0) {
                        text += "  (" + set.cueSets[static_cast<size_t>(issue.cueSet)].name + ", " + tr("cue") + " " + std::to_string(issue.cue + 1) + ")";
                    }
                    ImGui::BulletText("%s", text.c_str());
                }
            }

            if (ui::section(tr("Export and import"))) {
                ImGui::TextDisabled("%s", tr("A set file holds one set. Importing adds it under a free name and never switches it on."));
                if (view.path[0] == '\0') {
                    const std::string defaultPath = (std::filesystem::path(userDataDir()) / "dj-set.json").string();
                    std::snprintf(view.path, sizeof(view.path), "%s", defaultPath.c_str());
                }
                ImGui::SetNextItemWidth(ui::px(-250.0f));
                ImGui::InputTextWithHint("##djPath", tr("File path"), view.path, sizeof(view.path));
                ImGui::SameLine();
                browseButton("djPathBrowse", view.path, sizeof(view.path), platform::PickKind::OpenFile, "Files", "*.*");
                ImGui::SameLine();
                if (ImGui::Button(tr("Export selected"))) {
                    std::string error;
                    if (DjShowStore::exportSet(view.path, set, error)) {
                        view.message = tr("Set exported");
                        view.messageGood = true;
                    } else {
                        view.message = storeError(error);
                        view.messageGood = false;
                    }
                }
                ImGui::SameLine();
                if (ImGui::Button(tr("Import"))) {
                    DjSet loaded;
                    std::string error;
                    if (!DjShowStore::importSet(view.path, loaded, error)) {
                        view.message = storeError(error);
                        view.messageGood = false;
                    } else if (library.sets.size() >= kDjMaxSets) {
                        view.message = tr("The list is full");
                        view.messageGood = false;
                    } else {
                        std::vector<std::string> taken;
                        for (const DjSet& entry : library.sets) {
                            taken.push_back(entry.name);
                        }
                        loaded.name = freeDjName(taken, loaded.name);
                        library.sets.push_back(loaded);
                        view.message = tr("Set imported");
                        view.messageGood = true;
                        changed = true;
                    }
                }
            }
        }

        if (view.pickRequest) {
            view.pickRequest = false;
            view.filter[0] = '\0';
            ImGui::OpenPopup("##pickDjTarget");
        }
        ui::setNextWindowSize(ImVec2(420.0f, 360.0f), ImGuiCond_Appearing);
        if (ImGui::BeginPopup("##pickDjTarget")) {
            ImGui::TextColored(ui::kAccent, "%s", tr("Choose the control the cue moves"));
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::IsWindowAppearing()) {
                ImGui::SetKeyboardFocusHere();
            }
            ImGui::InputTextWithHint("##djFilter", tr("Search"), view.filter, sizeof(view.filter));
            std::string filter = view.filter;
            std::transform(filter.begin(), filter.end(), filter.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (ImGui::BeginChild("##djTargets", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders)) {
                for (const ControlTarget& target : controlTargets()) {
                    if (djTargetKindOf(target.id) == DjTargetKind::Unknown) {
                        continue;
                    }
                    const std::string entry = targetLabel(target);
                    std::string lowered = entry + " " + target.id;
                    std::transform(lowered.begin(), lowered.end(), lowered.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                    if (!filter.empty() && lowered.find(filter) == std::string::npos) {
                        continue;
                    }
                    if (ImGui::Selectable((entry + "###" + target.id).c_str())) {
                        pickedTarget = target.id;
                        ImGui::CloseCurrentPopup();
                    }
                }
            }
            ImGui::EndChild();
            ImGui::EndPopup();
        }
        if (!pickedTarget.empty() && view.selectedSet >= 0 && static_cast<size_t>(view.selectedSet) < library.sets.size()) {
            DjSet& set = library.sets[static_cast<size_t>(view.selectedSet)];
            if (view.selectedCueSet >= 0 && static_cast<size_t>(view.selectedCueSet) < set.cueSets.size()) {
                DjCueSet& cueSet = set.cueSets[static_cast<size_t>(view.selectedCueSet)];
                if (view.pickCue == -2) {
                    DjCue added;
                    added.beat = std::clamp(view.newCueBeat, 0.0, kDjMaxBeat);
                    added.target = pickedTarget;
                    added.value = djTargetKindOf(pickedTarget) == DjTargetKind::Continuous ? 0.5f : 1.0f;
                    if (addDjCue(cueSet, added) >= 0) {
                        changed = true;
                    }
                } else if (view.pickCue >= 0 && static_cast<size_t>(view.pickCue) < cueSet.cues.size()) {
                    cueSet.cues[static_cast<size_t>(view.pickCue)].target = pickedTarget;
                    changed = true;
                }
            }
            view.pickCue = -1;
        }

    }

    if (changed) {
        djShow_.setLibrary(library);
    }
}

void App::drawDjShowLog() {
    DjShowRunner& runner = djShow_.runner();
    ImGui::TextWrapped("%s", tr("What the show did, newest first. Nothing here is kept after you close the program."));
    const DjCounters& counters = runner.counters();
    if (ui::section(tr("Counters"))) {
        valueRow(tr("Songs started"), std::to_string(counters.songsStarted));
        valueRow(tr("Songs started without a bar line"), std::to_string(counters.songsForced), counters.songsForced > 0 ? &kWarn : nullptr);
        valueRow(tr("Cues written"), std::to_string(counters.fired));
        valueRow(tr("Cues in dry run"), std::to_string(counters.dry));
        valueRow(tr("Cues refused"), std::to_string(counters.refused), counters.refused > 0 ? &kWarn : nullptr);
        valueRow(tr("Cues skipped after a jump"), std::to_string(counters.skippedJump));
        valueRow(tr("Cues skipped while held"), std::to_string(counters.skippedHold));
        valueRow(tr("Blocked by a hand move"), std::to_string(counters.blockedHand));
        valueRow(tr("Messages seen"), std::to_string(counters.messages));
        valueRow(tr("Messages dropped"), std::to_string(counters.messagesDropped), counters.messagesDropped > 0 ? &kWarn : nullptr);
        valueRow(tr("Same song again"), std::to_string(counters.repeated));
        valueRow(tr("Clock lost"), std::to_string(counters.clockLosses));
        valueRow(tr("Position kept after the clock changed"), std::to_string(counters.reanchors));
        valueRow(tr("Rewound"), std::to_string(counters.rewinds));
        valueRow(tr("Window drawing"), fixed(djUi_.drawMicros, 0) + " us");
    }

    if (ui::section(tr("Recent"))) {
        if (ImGui::Button(tr("Clear the log"))) {
            runner.clearTrace();
        }
        const DjSet& set = runner.set();
        const size_t count = runner.traceCount();
        if (count == 0) {
            ImGui::TextDisabled("%s", tr("Nothing yet"));
        }
        const size_t shown = std::min<size_t>(count, 60);
        for (size_t i = 0; i < shown; ++i) {
            const DjTrace& entry = runner.traceAt(count - 1 - i);
            std::string line = fixed(entry.time, 1) + " s   " + traceLabel(entry.kind);
            if (entry.song >= 0 && static_cast<size_t>(entry.song) < set.songs.size()) {
                line += "   " + set.songs[static_cast<size_t>(entry.song)].name;
            }
            if (entry.kind == DjTraceKind::Fired || entry.kind == DjTraceKind::Dry || entry.kind == DjTraceKind::BlockedHand || entry.kind == DjTraceKind::Refused) {
                const std::vector<DjCue>& cueList = runner.cues();
                if (entry.cue >= 0 && static_cast<size_t>(entry.cue) < cueList.size()) {
                    line += "   " + targetLabelById(cueList[static_cast<size_t>(entry.cue)].target) + " = " + fixed(entry.value, 2);
                }
            }
            ImGui::TextUnformatted(line.c_str());
        }
    }
}

}
