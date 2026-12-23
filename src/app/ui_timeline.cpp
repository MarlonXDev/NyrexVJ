#include "app/app.hpp"
#include "app/shortcut_keys.hpp"

#include "app/ui_common.hpp"
#include "app/ui_icons.hpp"
#include "app/ui_targets.hpp"
#include "core/show_timeline.hpp"
#include "core/utf.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"
#include "render/media_player.hpp"

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

namespace {

constexpr float kLabelWidth = 214.0f;
constexpr float kRulerHeight = 28.0f;
constexpr float kCueHeight = 36.0f;
constexpr float kLaneHeight = 62.0f;
constexpr float kTrackHeightSizes[3] = {30.0f, 42.0f, 64.0f};
static_assert(kTimelineLayers == kLayerCount, "timeline layer limit follows the composition");
constexpr float kEdgeGrab = 6.0f;
constexpr float kLanePad = 8.0f;
constexpr float kHitRadius = 9.0f;
constexpr float kMinPixelsPerSecond = 2.0f;
constexpr float kMaxPixelsPerSecond = 4000.0f;

const ImVec4 kGood(0.45f, 0.85f, 0.45f, 1.0f);
const ImVec4 kBad(1.0f, 0.4f, 0.35f, 1.0f);
const ImVec4 kWarn(1.0f, 0.65f, 0.2f, 1.0f);

std::string lowerText(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

std::string clockText(double seconds) {
    if (!std::isfinite(seconds) || seconds < 0.0) {
        seconds = 0.0;
    }
    const long long total = static_cast<long long>(std::llround(seconds * 1000.0));
    const long long millis = total % 1000;
    const long long whole = total / 1000;
    const long long secs = whole % 60;
    const long long mins = (whole / 60) % 60;
    const long long hours = whole / 3600;
    char buffer[48];
    if (hours > 0) {
        std::snprintf(buffer, sizeof(buffer), "%lld:%02lld:%02lld.%03lld", hours, mins, secs, millis);
    } else {
        std::snprintf(buffer, sizeof(buffer), "%lld:%02lld.%03lld", mins, secs, millis);
    }
    return buffer;
}

const char* stateLabel(TimelineState state) {
    switch (state) {
    case TimelineState::Waiting:
        return tr("Waiting for timecode");
    case TimelineState::Stopped:
        return tr("Stopped");
    case TimelineState::Paused:
        return tr("Paused");
    case TimelineState::Playing:
        return tr("Playing");
    case TimelineState::Following:
        return tr("Following the timecode");
    case TimelineState::LostHolding:
        return tr("Timecode lost, holding the position");
    case TimelineState::LostRunning:
        return tr("Timecode lost, running on");
    default:
        return tr("Off");
    }
}

ImVec4 stateColor(TimelineState state) {
    switch (state) {
    case TimelineState::Playing:
    case TimelineState::Following:
        return kGood;
    case TimelineState::LostHolding:
    case TimelineState::LostRunning:
        return kBad;
    case TimelineState::Waiting:
        return kWarn;
    default:
        return ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled);
    }
}

const char* shapeLabel(KeyShape shape) {
    switch (shape) {
    case KeyShape::Hold:
        return tr("Hold");
    case KeyShape::Smooth:
        return tr("Smooth");
    default:
        return tr("Linear");
    }
}

const char* sourceLabel(TimelineSourceChoice choice) {
    switch (choice) {
    case TimelineSourceChoice::Timecode:
        return tr("Timecode only");
    case TimelineSourceChoice::Transport:
        return tr("Own transport only");
    default:
        return tr("Automatic");
    }
}

const char* lostLabel(LostPolicy policy) {
    return policy == LostPolicy::Continue ? tr("Keep running on its own transport") : tr("Hold the position");
}

const char* overrideLabel(OverridePolicy policy) {
    return policy == OverridePolicy::UntilReleased ? tr("Until I release it") : tr("Until the next keyframe segment");
}

ImU32 withAlpha(const ImVec4& color, float alpha) {
    return ImGui::GetColorU32(ImVec4(color.x, color.y, color.z, alpha));
}

struct Geometry {
    float x0 = 0.0f;
    float x1 = 0.0f;
    double start = 0.0;
    float pps = 40.0f;

    float toX(double seconds) const { return x0 + static_cast<float>((seconds - start) * pps); }
    double toTime(float x) const { return start + static_cast<double>(x - x0) / pps; }
    double visible() const { return static_cast<double>(x1 - x0) / pps; }
};

double roundMillis(double seconds) {
    return std::round(seconds * 1000.0) / 1000.0;
}

double clampSeconds(double seconds) {
    if (!std::isfinite(seconds)) {
        return 0.0;
    }
    return std::clamp(seconds, 0.0, kMaxTimelineSeconds);
}

const char* trackKindLabel(TrackKind kind) {
    switch (kind) {
    case TrackKind::Effect:
        return tr("Effect track");
    case TrackKind::Column:
        return tr("Column track");
    case TrackKind::Audio:
        return tr("Sound track");
    default:
        return tr("Clip track");
    }
}

const char* trackBadge(TrackKind kind) {
    switch (kind) {
    case TrackKind::Effect:
        return "FX";
    case TrackKind::Column:
        return "C";
    case TrackKind::Audio:
        return "A";
    default:
        return "V";
    }
}

TrackKind trackKindForItem(TimelineItemKind kind) {
    switch (kind) {
    case TimelineItemKind::Audio:
        return TrackKind::Audio;
    case TimelineItemKind::Effect:
        return TrackKind::Effect;
    case TimelineItemKind::Column:
        return TrackKind::Column;
    default:
        return TrackKind::Clip;
    }
}

int moveCue(std::vector<Cue>& cues, size_t index, double seconds) {
    if (index >= cues.size()) {
        return -1;
    }
    Cue cue = cues[index];
    cue.seconds = clampSeconds(roundMillis(seconds));
    cues.erase(cues.begin() + static_cast<std::ptrdiff_t>(index));
    const auto at = std::upper_bound(cues.begin(), cues.end(), cue.seconds, [](double value, const Cue& other) { return value < other.seconds; });
    const auto inserted = cues.insert(at, cue);
    return static_cast<int>(inserted - cues.begin());
}

}

void App::timelineBeginEdit() {
    if (timelineView_.editing) {
        return;
    }
    timelineView_.before = timeline_.capture(sync_);
    timelineView_.editing = true;
}

void App::timelineEndEdit() {
    if (!timelineView_.editing) {
        return;
    }
    timelineView_.editing = false;
    timeline_.commit(timelineView_.before, sync_);
    timelineView_.before = TimelineDoc();
}

void App::timelineUndo() {
    timelineEndEdit();
    if (timeline_.undo(sync_)) {
        toast(tr("Timeline edit undone"));
    } else {
        toast(tr("Nothing to undo"));
    }
    timelineView_.selectKey = -1;
    timelineView_.selectCue = -1;
    timelineView_.selectLane = -1;
}

void App::timelineRedo() {
    timelineEndEdit();
    if (timeline_.redo(sync_)) {
        toast(tr("Timeline edit redone"));
    } else {
        toast(tr("Nothing to redo"));
    }
    timelineView_.selectKey = -1;
    timelineView_.selectCue = -1;
    timelineView_.selectLane = -1;
}

void App::updateTimeline(double dt) {
    TimelineConfig config;
    config.enabled = settings_.timelineEnabled && !netSync_.suppressesAutomation();
    config.source = timelineSourceFromName(settings_.timelineSource);
    config.lost = lostPolicyFromName(settings_.timelineLost);
    config.override = overridePolicyFromName(settings_.timelineOverride);
    config.cues = settings_.cuesEnabled && !netSync_.suppressesAutomation();
    timeline_.configure(config);
    if (config.enabled && !timelineWasOn_) {
        timeline_.runner().seek(timelineView_.cursor);
    }
    timelineWasOn_ = config.enabled;
    const double soundLead = clipAudio_.running() && clipAudio_.outputOpen() ? clipAudio_.driver().heardDelaySeconds() : 0.0;
    timeline_.update(dt, timelineInputs(sync_, engine_.beatClock().time(), !engine_.paused), sync_, control_, soundLead, &timelineBlocks_);
    const TimelineRunner& runner = timeline_.runner();
    FollowTick tick;
    tick.position = runner.position();
    tick.wall = steadyNowSeconds();
    tick.advancing = runner.advancing();
    tick.external = runner.following();
    if (timelineBlocks_.update(timeline_.timeline(), tick, config.enabled && runner.engaged())) {
        timeline_.writeAgain(control_, soundLead);
    }
}

namespace {

float toolWidth(const char* text) {
    return ImGui::CalcTextSize(text).x + ImGui::GetStyle().FramePadding.x * 2.0f;
}

void nextTool(float width, float gap = -1.0f) {
    ImGui::SameLine(0.0f, gap);
    if (ImGui::GetContentRegionAvail().x < width) {
        ImGui::NewLine();
    }
}

bool transportButton(const char* id, int kind, bool on, const char* tip) {
    const float h = ImGui::GetFrameHeight();
    const ImVec2 size(std::round(h * 1.25f), h);
    ImGui::InvisibleButton(id, size);
    const bool hovered = ImGui::IsItemHovered();
    const bool clicked = ImGui::IsItemClicked();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 a = ImGui::GetItemRectMin();
    const ImVec2 b = ImGui::GetItemRectMax();
    const ImU32 fill = on ? ImGui::GetColorU32(ui::kAccentDim) : ImGui::GetColorU32(hovered ? ImGuiCol_ButtonHovered : ImGuiCol_Button);
    draw->AddRectFilled(a, b, fill, 3.0f);
    draw->AddRect(a, b, on ? ImGui::GetColorU32(ui::kAccent) : ImGui::GetColorU32(ImGuiCol_Border), 3.0f);
    const ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
    const float u = h * 0.18f;
    const ImU32 ink = ImGui::GetColorU32(hovered || on ? ImGuiCol_Text : ImGuiCol_Text, hovered || on ? 1.0f : 0.85f);
    switch (kind) {
    case 0:
        draw->AddRectFilled(ImVec2(c.x - u * 1.5f, c.y - u * 1.2f), ImVec2(c.x - u * 1.0f, c.y + u * 1.2f), ink);
        draw->AddTriangleFilled(ImVec2(c.x + u * 1.3f, c.y - u * 1.2f), ImVec2(c.x + u * 1.3f, c.y + u * 1.2f), ImVec2(c.x - u * 0.8f, c.y), ink);
        break;
    case 1:
        draw->AddTriangleFilled(ImVec2(c.x - u * 0.9f, c.y - u * 1.4f), ImVec2(c.x - u * 0.9f, c.y + u * 1.4f), ImVec2(c.x + u * 1.4f, c.y), ink);
        break;
    case 2:
        draw->AddRectFilled(ImVec2(c.x - u * 1.1f, c.y - u * 1.3f), ImVec2(c.x - u * 0.35f, c.y + u * 1.3f), ink);
        draw->AddRectFilled(ImVec2(c.x + u * 0.35f, c.y - u * 1.3f), ImVec2(c.x + u * 1.1f, c.y + u * 1.3f), ink);
        break;
    case 3:
        draw->AddRectFilled(ImVec2(c.x - u * 1.1f, c.y - u * 1.1f), ImVec2(c.x + u * 1.1f, c.y + u * 1.1f), ink);
        break;
    default:
        draw->AddTriangleFilled(ImVec2(c.x - u * 1.3f, c.y - u * 1.2f), ImVec2(c.x - u * 1.3f, c.y + u * 1.2f), ImVec2(c.x + u * 0.8f, c.y), ink);
        draw->AddRectFilled(ImVec2(c.x + u * 1.0f, c.y - u * 1.2f), ImVec2(c.x + u * 1.5f, c.y + u * 1.2f), ink);
        break;
    }
    if (tip != nullptr) {
        ImGui::SetItemTooltip("%s", tip);
    }
    return clicked;
}

}

double App::timelinePosition() const {
    const TimelineRunner& runner = timeline_.runner();
    return settings_.timelineEnabled ? runner.position() : timelineView_.cursor;
}

void App::timelineSeek(double seconds) {
    const double at = clampSeconds(seconds);
    timelineView_.cursor = at;
    if (settings_.timelineEnabled) {
        timeline_.runner().seek(at);
    }
}

void App::timelineFit(float width) {
    TimelineView& view = timelineView_;
    const ShowTimeline& tl = timeline_.timeline();
    double end = std::max(tl.length, 10.0);
    view.pixelsPerSecond = std::clamp(static_cast<float>(std::max(width, 120.0f) / end), kMinPixelsPerSecond, kMaxPixelsPerSecond);
    view.viewStart = 0.0;
}

void App::drawTimelineToolbar() {
    TimelineRunner& runner = timeline_.runner();
    TimelineView& view = timelineView_;
    const bool on = settings_.timelineEnabled;
    const TimelineState state = runner.state();
    const bool following = state == TimelineState::Following || state == TimelineState::LostHolding || state == TimelineState::LostRunning;
    const bool timecodeOnly = timelineSourceFromName(settings_.timelineSource) == TimelineSourceChoice::Timecode;
    const bool transportLocked = !on || following || timecodeOnly;
    ShowTimeline& tl = timeline_.timeline();

    if (ImGui::Checkbox(trId("Run the timeline", "timelineRun"), &settings_.timelineEnabled)) {
        saveSettings(settings_);
    }
    ImGui::SetItemTooltip("%s", tr("Off by default. While it is off nothing is written and no cue is fired by the timeline. Your keyframes stay as they are."));
    ImGui::SameLine(0.0f, ui::px(14.0f));

    const bool playing = state == TimelineState::Playing;
    if (transportButton("##tlToStart", 0, false, tr("To the start"))) {
        timelineSeek(0.0);
    }
    ImGui::SameLine(0.0f, ui::px(3.0f));
    ImGui::BeginDisabled(transportLocked);
    if (transportButton("##tlPlay", playing ? 2 : 1, playing, playing ? tr("Pause") : tr("Play"))) {
        runner.toggle();
    }
    ImGui::SameLine(0.0f, ui::px(3.0f));
    if (transportButton("##tlStop", 3, false, tr("Stop"))) {
        runner.stop();
        view.cursor = 0.0;
    }
    ImGui::EndDisabled();
    ImGui::SameLine(0.0f, ui::px(3.0f));
    if (transportButton("##tlToEnd", 4, false, tr("Playhead to the end of the last block"))) {
        timelineSeek(timelineLength(tl));
    }
    if (transportLocked && on) {
        ImGui::SetItemTooltip("%s", following ? tr("The timecode sets the position. The play and stop buttons are ignored while a timecode is present.") : tr("The source is set to timecode only."));
    }
    ImGui::SameLine(0.0f, ui::px(12.0f));

    ImGui::PushFont(nullptr, 24.0f);
    ImGui::TextColored(ui::kAccent, "%s", clockText(timelinePosition()).c_str());
    ImGui::PopFont();
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(stateColor(state), "%s", stateLabel(state));

    if (on && runner.overriddenCount() > 0) {
        ImGui::SameLine();
        const std::string label = std::string(tr("Release hand moves")) + " (" + std::to_string(runner.overriddenCount()) + ")";
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(kWarn.x * 0.5f, kWarn.y * 0.5f, kWarn.z * 0.3f, 1.0f));
        if (ImGui::Button(label.c_str())) {
            runner.releaseAll();
        }
        ImGui::PopStyleColor();
        ImGui::SetItemTooltip("%s", tr("You moved these controls by hand, so the timeline lets go of them. Release hands them back."));
    }

    ImGui::SameLine(0.0f, ui::px(18.0f));
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", tr("Show length"));
    ImGui::SameLine();
    int minutes = static_cast<int>(std::lround(tl.length / 60.0));
    ImGui::SetNextItemWidth(ui::px(80.0f));
    if (ImGui::DragInt("##tlLength", &minutes, 0.2f, 1, 1440, tr("%d min"))) {
        timelineBeginEdit();
        setShowLength(tl, static_cast<double>(std::clamp(minutes, 1, 1440)) * 60.0);
    }
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        timelineEndEdit();
    }
    ImGui::SetItemTooltip("%s", tr("How long the show is. Moving a block past the end makes the show longer by itself."));
    for (const auto& quick : {std::pair<const char*, double>{"10 min", 600.0}, {"30 min", 1800.0}, {"1 h", 3600.0}, {"2 h", 7200.0}}) {
        ImGui::SameLine(0.0f, ui::px(3.0f));
        if (ImGui::SmallButton(quick.first)) {
            timelineBeginEdit();
            setShowLength(tl, quick.second);
            timelineEndEdit();
        }
    }
    ImGui::SameLine(0.0f, ui::px(3.0f));
    if (ImGui::SmallButton(trId("Fit to the blocks", "timelineFitLength"))) {
        timelineBeginEdit();
        setShowLength(tl, std::max(kMinShowLength, std::ceil((timelineLength(tl) + 5.0) / 10.0) * 10.0));
        timelineEndEdit();
    }
    ImGui::SetItemTooltip("%s", tr("Makes the show end a few seconds after the last block or keyframe"));

    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", tr("Zoom"));
    ImGui::SameLine();
    float zoom = view.pixelsPerSecond;
    ImGui::SetNextItemWidth(ui::px(120.0f));
    if (ImGui::SliderFloat("##tlZoom", &zoom, kMinPixelsPerSecond, kMaxPixelsPerSecond, "", ImGuiSliderFlags_Logarithmic)) {
        view.pixelsPerSecond = zoom;
    }
    ImGui::SetItemTooltip("%s", tr("Ctrl and the mouse wheel zoom around the mouse"));
    ImGui::SameLine();
    if (ImGui::Button(trId("Fit", "timelineFit"))) {
        view.fitRequest = true;
    }
    ImGui::SetItemTooltip("%s", tr("Shows the whole show"));
    ImGui::SameLine();
    ui::toggleButton(trId("Snap", "timelineSnap"), view.snapping);
    ImGui::SetItemTooltip("%s", tr("Blocks, keyframes and cues snap to the grid, the playhead and other blocks. Hold Alt while dragging to do the opposite."));
    ImGui::SameLine(0.0f, ui::px(3.0f));
    drawTimelineGridChoice(ui::px(92.0f));
    ImGui::SameLine();
    ui::toggleButton(trId("Follow", "timelineFollow"), view.followPlayhead);
    ImGui::SetItemTooltip("%s", tr("Scrolls the view along with the playhead."));
    ImGui::SameLine();
    if (ImGui::Button(trId("Split blocks", "timelineSplit"))) {
        timelineSplitSelection(timelinePosition());
    }
    ImGui::SetItemTooltip("%s", tr("Cuts the selected blocks at the playhead, or every block under it on the chosen track"));
    ImGui::SameLine();
    ImGui::BeginDisabled(tl.tracks.size() >= kMaxTimelineTracks);
    if (ImGui::Button(trId("Add track", "timelineAddTrack"))) {
        ImGui::OpenPopup("##tlAddTrack");
    }
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("%s", tr("Tracks hold coloured blocks like in a video editor: clips that play on a layer without a cell, effects on a layer or the master, or columns of the deck."));
    if (ImGui::BeginPopup("##tlAddTrack")) {
        const int layer = std::clamp(selectedLayer_ + 1, 1, kLayerCount);
        if (ImGui::MenuItem(tr("Clip track"))) {
            timelineBeginEdit();
            view.targetTrack = addTrack(tl, TrackKind::Clip, std::string(), layer);
            timelineEndEdit();
        }
        if (ImGui::MenuItem(tr("Sound track"))) {
            timelineBeginEdit();
            view.targetTrack = addTrack(tl, TrackKind::Audio, std::string(), kLayerCount);
            timelineEndEdit();
        }
        if (ImGui::MenuItem(tr("Effect track"))) {
            timelineBeginEdit();
            view.targetTrack = addTrack(tl, TrackKind::Effect, std::string(), 0);
            timelineEndEdit();
        }
        if (ImGui::MenuItem(tr("Column track"))) {
            timelineBeginEdit();
            view.targetTrack = addTrack(tl, TrackKind::Column, std::string(), 1);
            timelineEndEdit();
        }
        ImGui::EndPopup();
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(tl.lanes.size() >= kMaxTimelineLanes);
    if (ImGui::Button(trId("Add lane", "timelineAddLane"))) {
        view.pickMode = 0;
        view.filter[0] = '\0';
        view.openPick = true;
    }
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("%s", tr("A lane automates one control with keyframes. Triggers such as clips and columns are cues, not lanes."));
    ImGui::SameLine();
    ImGui::BeginDisabled(sync_.cues().size() >= kMaxCues);
    if (ImGui::Button(trId("Add cue", "timelineAddCue"))) {
        view.pickMode = 1;
        view.pickSeconds = clampSeconds(roundMillis(timelinePosition()));
        view.filter[0] = '\0';
        view.openPick = true;
    }
    ImGui::EndDisabled();
    nextTool(toolWidth(tr("Loop")) + ImGui::GetFrameHeight());
    bool loopOn = tl.loop.enabled;
    if (ImGui::Checkbox(trId("Loop", "timelineLoop"), &loopOn)) {
        timelineBeginEdit();
        double start = tl.loop.start;
        double end = tl.loop.end;
        if (loopOn && end - start < kMinLoopLength) {
            start = clampSeconds(roundMillis(timelinePosition()));
            end = clampSeconds(start + 8.0);
        }
        setLoop(tl, loopOn, start, end);
        timelineEndEdit();
    }
    ImGui::SetItemTooltip("%s", tr("Repeats the region marked on the ruler. Hold Shift and drag on the ruler to mark it. It only applies to the timeline's own transport, never to a timecode."));
    nextTool(toolWidth(tr("Library")) + toolWidth(tr("Inspector")) + toolWidth(tr("Settings")) + ImGui::GetStyle().ItemSpacing.x * 2.0f, ui::px(14.0f));
    ui::toggleButton(trId("Library", "timelineShowLibrary"), view.showLibrary);
    ImGui::SameLine();
    ui::toggleButton(trId("Inspector", "timelineShowInspector"), view.showInspector);
    ImGui::SameLine();
    if (ui::accentButton(trId("Settings", "timelineSettings"), view.settingsOpen)) {
        view.settingsOpen = !view.settingsOpen;
    }
    ImGui::SetItemTooltip("%s", tr("Opens the timeline settings in their own window"));
    nextTool(toolWidth(tr("Undo")) + toolWidth(tr("Redo")) + ImGui::GetStyle().ItemSpacing.x, ui::px(14.0f));
    ImGui::BeginDisabled(!timeline_.history().canUndo());
    if (ImGui::Button(trId("Undo", "timelineUndo"))) {
        timelineUndo();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!timeline_.history().canRedo());
    if (ImGui::Button(trId("Redo", "timelineRedo"))) {
        timelineRedo();
    }
    ImGui::EndDisabled();
    drawTimelineSettings();
}

void App::drawTimelineGridChoice(float width) {
    ShowTimeline& tl = timeline_.timeline();
    ImGui::SetNextItemWidth(width);
    if (ui::beginCombo("##tlGridUnit", tr(gridUnitLabel(tl.grid.unit)))) {
        for (int i = 0; i < kGridUnitCount; ++i) {
            const GridUnit unit = static_cast<GridUnit>(i);
            if (ImGui::Selectable(tr(gridUnitLabel(unit)), unit == tl.grid.unit)) {
                timelineBeginEdit();
                tl.grid.unit = unit;
                timelineEndEdit();
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("%s", tr("The lines that blocks and keyframes snap to: seconds, or bars and beats of a tempo that you choose"));
    if (!tl.grid.musical()) {
        return;
    }
    ImGui::SameLine(0.0f, ui::px(3.0f));
    double bpm = tl.grid.bpm;
    ImGui::SetNextItemWidth(width);
    if (ImGui::DragScalar("##tlGridTempo", ImGuiDataType_Double, &bpm, 0.05f, &kMinGridBpm, &kMaxGridBpm, "%.2f BPM", ImGuiSliderFlags_AlwaysClamp)) {
        timelineBeginEdit();
        tl.grid.bpm = bpm;
        tl.grid = cleanGrid(tl.grid);
    }
    if (ImGui::IsItemDeactivated()) {
        timelineEndEdit();
    }
    ImGui::SetItemTooltip("%s", tr("Tempo"));
}

void App::drawTimelineGridFields() {
    ShowTimeline& tl = timeline_.timeline();
    ImGui::SetNextItemWidth(ui::px(110.0f));
    int beats = tl.grid.beatsPerBar;
    if (ImGui::DragInt(tr("Beats per bar"), &beats, 0.05f, 1, kMaxGridBeats, "%d", ImGuiSliderFlags_AlwaysClamp)) {
        timelineBeginEdit();
        tl.grid.beatsPerBar = beats;
        tl.grid = cleanGrid(tl.grid);
    }
    if (ImGui::IsItemDeactivated()) {
        timelineEndEdit();
    }
    ImGui::SetNextItemWidth(ui::px(110.0f));
    double first = tl.grid.first;
    if (ImGui::DragScalar(tr("First beat"), ImGuiDataType_Double, &first, 0.01f, nullptr, nullptr, "%.3f s")) {
        timelineBeginEdit();
        tl.grid.first = roundMillis(std::max(first, 0.0));
        tl.grid = cleanGrid(tl.grid);
    }
    if (ImGui::IsItemDeactivated()) {
        timelineEndEdit();
    }
    ImGui::SetItemTooltip("%s", tr("Where bar 1 begins. A right click on the ruler sets it too."));
    if (ImGui::Button(tr("Use the current tempo"))) {
        timelineBeginEdit();
        tl.grid.bpm = engine_.beatClock().bpm();
        tl.grid = cleanGrid(tl.grid);
        timelineEndEdit();
    }
}

void App::drawTimelineSettings() {
    TimelineView& view = timelineView_;
    ShowTimeline& tl = timeline_.timeline();
    if (view.settingsOpen) {
        ui::setNextWindowSize(ImVec2(480.0f, 640.0f), ImGuiCond_FirstUseEver);
        const std::string settingsTitle = std::string(tr("Timeline settings")) + "###timelineSettings";
        const bool settingsShown = ui::beginTool(settingsTitle.c_str(), &view.settingsOpen);
        if (settingsShown) {
        ui::sectionHeader(tr("Look"));
        const char* sizes[] = {tr("Small"), tr("Medium"), tr("Large")};
        ImGui::SetNextItemWidth(ui::px(200.0f));
        ImGui::Combo(tr("Track height"), &view.trackSize, sizes, 3);
        ImGui::Checkbox(tr("Show fades on the blocks"), &view.showFades);
        ImGui::Checkbox(tr("Show the length on the blocks"), &view.showLengths);
        ImGui::Checkbox(tr("Stripes inside the blocks"), &view.showStripes);
        ImGui::Checkbox(tr("Show a preview inside the blocks"), &view.showPreviews);
        ImGui::Checkbox(tr("Show counters"), &view.showCounters);
        ui::sectionHeader(tr("Editing"));
        ImGui::Checkbox(tr("Snap blocks to the grid, the playhead and other blocks"), &view.snapping);
        ImGui::SetItemTooltip("%s", tr("Hold Alt while dragging to do the opposite"));
        ImGui::Checkbox(tr("Scroll along with the playhead"), &view.followPlayhead);
        ui::sectionHeader(tr("Grid"));
        drawTimelineGridChoice(ui::px(110.0f));
        if (tl.grid.musical()) {
            drawTimelineGridFields();
        }
        if (!tl.tracks.empty()) {
            ui::sectionHeader(tr("Track colours"));
            const std::vector<TimelineLabel>& labels = timelineLabels();
            for (size_t ti = 0; ti < tl.tracks.size(); ++ti) {
                TimelineTrack& track = tl.tracks[ti];
                ImGui::PushID(static_cast<int>(ti));
                float rgb[3] = {track.color[0], track.color[1], track.color[2]};
                if (ImGui::ColorEdit3("##trackcolour", rgb, ImGuiColorEditFlags_NoInputs)) {
                    timelineBeginEdit();
                    track.color = {rgb[0], rgb[1], rgb[2]};
                }
                if (ImGui::IsItemDeactivatedAfterEdit()) {
                    timelineEndEdit();
                }
                ImGui::SameLine();
                ImGui::SetNextItemWidth(ui::px(130.0f));
                int picked = -1;
                for (size_t c = 0; c < labels.size(); ++c) {
                    if (labels[c].color == track.color) {
                        picked = static_cast<int>(c);
                    }
                }
                if (ui::beginCombo("##tracklabel", picked >= 0 ? tr(labels[static_cast<size_t>(picked)].name) : tr("Own colour"))) {
                    for (size_t c = 0; c < labels.size(); ++c) {
                        if (ImGui::Selectable(tr(labels[c].name), static_cast<int>(c) == picked)) {
                            timelineBeginEdit();
                            track.color = labels[c].color;
                            timelineEndEdit();
                        }
                    }
                    ImGui::EndCombo();
                }
                ImGui::SameLine();
                const std::string trackName = track.name.empty() ? std::string(trackKindLabel(track.kind)) + " " + std::to_string(ti + 1) : track.name;
                ImGui::TextUnformatted(trackName.c_str());
                ImGui::PopID();
            }
        }
        ui::sectionHeader(tr("Playback"));
        const TimelineSourceChoice source = timelineSourceFromName(settings_.timelineSource);
        ImGui::SetNextItemWidth(ui::px(230.0f));
        if (ui::beginCombo(tr("Position source"), sourceLabel(source))) {
            for (TimelineSourceChoice choice : {TimelineSourceChoice::Auto, TimelineSourceChoice::Timecode, TimelineSourceChoice::Transport}) {
                if (ImGui::Selectable(sourceLabel(choice), choice == source)) {
                    settings_.timelineSource = timelineSourceName(choice);
                    saveSettings(settings_);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Automatic follows the timecode when one is present and otherwise uses the timeline's own transport."));
        const LostPolicy lost = lostPolicyFromName(settings_.timelineLost);
        ImGui::SetNextItemWidth(ui::px(230.0f));
        if (ui::beginCombo(tr("When the timecode is lost"), lostLabel(lost))) {
            for (LostPolicy policy : {LostPolicy::Hold, LostPolicy::Continue}) {
                if (ImGui::Selectable(lostLabel(policy), policy == lost)) {
                    settings_.timelineLost = lostPolicyName(policy);
                    saveSettings(settings_);
                }
            }
            ImGui::EndCombo();
        }
        const OverridePolicy override = overridePolicyFromName(settings_.timelineOverride);
        ImGui::SetNextItemWidth(ui::px(230.0f));
        if (ui::beginCombo(tr("How long a hand move wins"), overrideLabel(override))) {
            for (OverridePolicy policy : {OverridePolicy::NextSegment, OverridePolicy::UntilReleased}) {
                if (ImGui::Selectable(overrideLabel(policy), policy == override)) {
                    settings_.timelineOverride = overridePolicyName(policy);
                    saveSettings(settings_);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("If you move a controlled slider yourself, the timeline stops writing to it until the playhead enters a new keyframe segment or you release it."));
        ImGui::Spacing();
        double loopStart = tl.loop.start;
        double loopEnd = tl.loop.end;
        ImGui::SetNextItemWidth(ui::px(140.0f));
        bool loopChanged = ImGui::InputDouble(tr("Loop start (s)"), &loopStart, 0.0, 0.0, "%.3f", ImGuiInputTextFlags_EnterReturnsTrue);
        loopChanged = ImGui::IsItemDeactivatedAfterEdit() || loopChanged;
        ImGui::SetNextItemWidth(ui::px(140.0f));
        bool endChanged = ImGui::InputDouble(tr("Loop end (s)"), &loopEnd, 0.0, 0.0, "%.3f", ImGuiInputTextFlags_EnterReturnsTrue);
        endChanged = ImGui::IsItemDeactivatedAfterEdit() || endChanged;
        if (loopChanged || endChanged) {
            timelineBeginEdit();
            setLoop(tl, tl.loop.enabled, loopStart, loopEnd);
            timelineEndEdit();
        }
        if (!settings_.cuesEnabled) {
            ImGui::Spacing();
            ImGui::PushStyleColor(ImGuiCol_Text, kWarn);
            ImGui::TextWrapped("%s", tr("Cues are switched off in Settings, Sync. The timeline will not fire them."));
            ImGui::PopStyleColor();
        }
        }
        ImGui::End();
    }
}

void App::drawTimelineTargetPicker() {
    TimelineView& view = timelineView_;
    ShowTimeline& tl = timeline_.timeline();
    ui::setNextWindowSize(ImVec2(440.0f, 380.0f), ImGuiCond_Appearing);
    if (!ImGui::BeginPopup("##tlPick")) {
        return;
    }
    ControlTimelineHost host(control_);
    const bool laneMode = view.pickMode == 0;
    ImGui::TextColored(ui::kAccent, "%s", laneMode ? tr("Choose the control for the new lane") : tr("Choose what the cue does"));
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::IsWindowAppearing()) {
        ImGui::SetKeyboardFocusHere();
    }
    ImGui::InputTextWithHint("##tlFilter", tr("Search"), view.filter, sizeof(view.filter));
    const std::string filter = lowerText(view.filter);
    const auto& targets = controlTargets();
    std::vector<std::pair<int, std::string>> shown;
    for (size_t i = 0; i < targets.size(); ++i) {
        if (laneMode && host.laneKind(targets[i].id) == LaneKind::Refused) {
            continue;
        }
        std::string entry = targetLabel(targets[i]);
        if (filter.empty() || lowerText(entry).find(filter) != std::string::npos || lowerText(targets[i].id).find(filter) != std::string::npos) {
            shown.emplace_back(static_cast<int>(i), std::move(entry));
        }
    }
    ImGui::BeginChild("##tlPickList", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders);
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(shown.size()));
    while (clipper.Step()) {
        for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
            const auto& entry = shown[static_cast<size_t>(row)];
            const std::string& id = targets[static_cast<size_t>(entry.first)].id;
            const bool taken = laneMode && findLane(tl, id) >= 0;
            ImGui::PushID(row);
            ImGui::BeginDisabled(taken);
            if (ImGui::Selectable(entry.second.c_str())) {
                timelineBeginEdit();
                if (laneMode) {
                    const int lane = addLane(tl, id);
                    view.selectLane = lane;
                    view.selectKey = -1;
                } else if (sync_.cues().size() < kMaxCues) {
                    Cue cue;
                    cue.seconds = view.pickSeconds;
                    cue.target = id;
                    cue.value = 1.0f;
                    std::vector<Cue>& cues = sync_.cues();
                    const auto at = std::upper_bound(cues.begin(), cues.end(), cue.seconds, [](double value, const Cue& other) { return value < other.seconds; });
                    const auto inserted = cues.insert(at, cue);
                    view.selectCue = static_cast<int>(inserted - cues.begin());
                    view.selectKey = -1;
                    sync_.markCuesDirty();
                }
                timelineEndEdit();
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndDisabled();
            if (taken) {
                ImGui::SetItemTooltip("%s", tr("This control already has a lane."));
            }
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
    ImGui::EndPopup();
}

namespace {

constexpr float kHeadWidth = 214.0f;
constexpr float kCueRow = 30.0f;
constexpr float kAddRow = 36.0f;
constexpr float kScrollBar = 22.0f;
constexpr float kTitleStrip = 16.0f;
constexpr float kFadeHandle = 7.0f;

bool picked(const TimelineView& view, size_t track, std::uint32_t id) {
    for (const BlockRef& ref : view.picked) {
        if (ref.track == track && ref.id == id) {
            return true;
        }
    }
    return false;
}

const TimelineBlock* blockOf(const ShowTimeline& tl, const BlockRef& ref) {
    if (ref.track >= tl.tracks.size()) {
        return nullptr;
    }
    const int index = findBlockById(tl.tracks[ref.track], ref.id);
    return index >= 0 ? &tl.tracks[ref.track].blocks[static_cast<size_t>(index)] : nullptr;
}

void prunePicked(TimelineView& view, const ShowTimeline& tl) {
    view.picked.erase(std::remove_if(view.picked.begin(), view.picked.end(), [&](const BlockRef& ref) { return blockOf(tl, ref) == nullptr; }), view.picked.end());
    if (view.selectTrack >= static_cast<int>(tl.tracks.size())) {
        view.selectTrack = -1;
        view.selectBlock = -1;
    }
    if (view.selectTrack >= 0 && view.selectBlock >= static_cast<int>(tl.tracks[static_cast<size_t>(view.selectTrack)].blocks.size())) {
        view.selectBlock = -1;
    }
    if (tl.tracks.empty()) {
        view.targetTrack = 0;
    } else {
        view.targetTrack = std::clamp(view.targetTrack, 0, static_cast<int>(tl.tracks.size()) - 1);
    }
}

std::string blockTitle(const TimelineTrack& track, const TimelineBlock& block) {
    if (!block.label.empty()) {
        return block.label;
    }
    if (track.kind == TrackKind::Column) {
        return std::string(tr("Column")) + " " + block.source;
    }
    return block.source;
}

std::string trackSubtitle(const TimelineTrack& track) {
    std::string text;
    switch (track.kind) {
    case TrackKind::Clip:
        text = std::string(tr("Layer")) + " " + std::to_string(track.target);
        break;
    case TrackKind::Audio:
        text = std::string(tr("Sound on layer")) + " " + std::to_string(track.target);
        break;
    case TrackKind::Effect:
        text = track.target == 0 ? std::string(tr("Master")) : std::string(tr("Layer")) + " " + std::to_string(track.target);
        break;
    default:
        text = tr("Columns");
        break;
    }
    char count[48];
    std::snprintf(count, sizeof(count), tr("%d blocks"), static_cast<int>(track.blocks.size()));
    return text + "  \xC2\xB7  " + count;
}

ImU32 scaled(const std::array<float, 3>& rgb, float k, float alpha = 1.0f) {
    return ImGui::GetColorU32(ImVec4(std::clamp(rgb[0] * k, 0.0f, 1.0f), std::clamp(rgb[1] * k, 0.0f, 1.0f), std::clamp(rgb[2] * k, 0.0f, 1.0f), alpha));
}

void hatch(ImDrawList* draw, const ImVec2& a, const ImVec2& b) {
    const float h = b.y - a.y;
    for (float x = a.x - std::fmod(a.x, 14.0f); x < b.x; x += 14.0f) {
        draw->AddLine(ImVec2(x, b.y), ImVec2(x + h, a.y), IM_COL32(255, 255, 255, 10));
    }
}

}

void App::timelineSelectOnly(size_t track, std::uint32_t id) {
    TimelineView& view = timelineView_;
    view.picked.clear();
    view.picked.push_back(BlockRef{track, id});
    const ShowTimeline& tl = timeline_.timeline();
    view.selectTrack = static_cast<int>(track);
    view.selectBlock = track < tl.tracks.size() ? findBlockById(tl.tracks[track], id) : -1;
    view.targetTrack = static_cast<int>(track);
    view.selectLane = -1;
    view.selectKey = -1;
    view.selectCue = -1;
}

void App::timelineClearSelection() {
    TimelineView& view = timelineView_;
    view.picked.clear();
    view.selectBlock = -1;
}

void App::timelineSelectAll() {
    TimelineView& view = timelineView_;
    const ShowTimeline& tl = timeline_.timeline();
    view.picked.clear();
    for (size_t t = 0; t < tl.tracks.size(); ++t) {
        if (tl.tracks[t].locked) {
            continue;
        }
        for (const TimelineBlock& block : tl.tracks[t].blocks) {
            view.picked.push_back(BlockRef{t, block.id});
        }
    }
    if (!view.picked.empty()) {
        const BlockRef& last = view.picked.back();
        view.selectTrack = static_cast<int>(last.track);
        view.selectBlock = findBlockById(tl.tracks[last.track], last.id);
    }
}

void App::timelineDeleteSelection() {
    TimelineView& view = timelineView_;
    ShowTimeline& tl = timeline_.timeline();
    std::vector<BlockRef> refs = view.picked;
    if (refs.empty() && view.selectTrack >= 0 && view.selectTrack < static_cast<int>(tl.tracks.size()) && view.selectBlock >= 0 && view.selectBlock < static_cast<int>(tl.tracks[static_cast<size_t>(view.selectTrack)].blocks.size())) {
        refs.push_back(BlockRef{static_cast<size_t>(view.selectTrack), tl.tracks[static_cast<size_t>(view.selectTrack)].blocks[static_cast<size_t>(view.selectBlock)].id});
    }
    if (refs.empty()) {
        return;
    }
    timelineBeginEdit();
    for (const BlockRef& ref : refs) {
        if (ref.track >= tl.tracks.size() || tl.tracks[ref.track].locked) {
            continue;
        }
        const int index = findBlockById(tl.tracks[ref.track], ref.id);
        if (index >= 0) {
            removeBlock(tl, ref.track, static_cast<size_t>(index));
        }
    }
    timelineEndEdit();
    view.picked.clear();
    view.selectBlock = -1;
}

void App::timelineCopySelection() {
    TimelineView& view = timelineView_;
    const ShowTimeline& tl = timeline_.timeline();
    if (view.picked.empty()) {
        return;
    }
    double first = kMaxTimelineSeconds;
    size_t top = tl.tracks.size();
    for (const BlockRef& ref : view.picked) {
        if (const TimelineBlock* block = blockOf(tl, ref)) {
            first = std::min(first, block->start);
            top = std::min(top, ref.track);
        }
    }
    view.clipboard.clear();
    for (const BlockRef& ref : view.picked) {
        if (const TimelineBlock* block = blockOf(tl, ref)) {
            TimelineClipboardBlock item;
            item.trackShift = static_cast<int>(ref.track) - static_cast<int>(top);
            item.kind = tl.tracks[ref.track].kind;
            item.block = *block;
            item.block.start -= first;
            item.block.id = 0;
            view.clipboard.push_back(item);
        }
    }
    toast(std::string(tr("Blocks copied: ")) + std::to_string(view.clipboard.size()));
}

void App::timelinePaste(double at) {
    TimelineView& view = timelineView_;
    ShowTimeline& tl = timeline_.timeline();
    if (view.clipboard.empty() || tl.tracks.empty()) {
        return;
    }
    const int base = std::clamp(view.targetTrack, 0, static_cast<int>(tl.tracks.size()) - 1);
    timelineBeginEdit();
    std::vector<BlockRef> placed;
    int skipped = 0;
    for (const TimelineClipboardBlock& item : view.clipboard) {
        int track = base + item.trackShift;
        if (track < 0 || track >= static_cast<int>(tl.tracks.size()) || tl.tracks[static_cast<size_t>(track)].kind != item.kind || tl.tracks[static_cast<size_t>(track)].locked) {
            track = -1;
            for (int t = 0; t < static_cast<int>(tl.tracks.size()); ++t) {
                if (tl.tracks[static_cast<size_t>(t)].kind == item.kind && !tl.tracks[static_cast<size_t>(t)].locked) {
                    track = t;
                    break;
                }
            }
        }
        if (track < 0) {
            ++skipped;
            continue;
        }
        TimelineBlock block = item.block;
        block.start = clampSeconds(at + item.block.start);
        const int index = placeBlock(tl, static_cast<size_t>(track), block);
        if (index >= 0) {
            placed.push_back(BlockRef{static_cast<size_t>(track), tl.tracks[static_cast<size_t>(track)].blocks[static_cast<size_t>(index)].id});
        } else {
            ++skipped;
        }
    }
    timelineEndEdit();
    if (!placed.empty()) {
        view.picked = placed;
        view.selectTrack = static_cast<int>(placed.back().track);
        view.selectBlock = findBlockById(tl.tracks[placed.back().track], placed.back().id);
    }
    if (skipped > 0) {
        toast(std::string(tr("Blocks without a matching track: ")) + std::to_string(skipped));
    }
}

void App::timelineDuplicateSelection() {
    TimelineView& view = timelineView_;
    ShowTimeline& tl = timeline_.timeline();
    if (view.picked.empty()) {
        return;
    }
    double first = kMaxTimelineSeconds;
    double last = 0.0;
    for (const BlockRef& ref : view.picked) {
        if (const TimelineBlock* block = blockOf(tl, ref)) {
            first = std::min(first, block->start);
            last = std::max(last, block->end());
        }
    }
    const std::vector<BlockRef> source = view.picked;
    timelineBeginEdit();
    std::vector<BlockRef> placed;
    for (const BlockRef& ref : source) {
        const TimelineBlock* block = blockOf(tl, ref);
        if (block == nullptr || tl.tracks[ref.track].locked) {
            continue;
        }
        TimelineBlock copy = *block;
        copy.id = 0;
        copy.start = block->start - first + last;
        const int index = placeBlock(tl, ref.track, copy);
        if (index >= 0) {
            placed.push_back(BlockRef{ref.track, tl.tracks[ref.track].blocks[static_cast<size_t>(index)].id});
        }
    }
    timelineEndEdit();
    if (!placed.empty()) {
        view.picked = placed;
        view.selectTrack = static_cast<int>(placed.back().track);
        view.selectBlock = findBlockById(tl.tracks[placed.back().track], placed.back().id);
    }
}

void App::timelineSplitSelection(double at) {
    TimelineView& view = timelineView_;
    ShowTimeline& tl = timeline_.timeline();
    std::vector<BlockRef> refs = view.picked;
    if (refs.empty() && view.targetTrack >= 0 && view.targetTrack < static_cast<int>(tl.tracks.size())) {
        const TimelineTrack& track = tl.tracks[static_cast<size_t>(view.targetTrack)];
        const int index = blockAt(track, at);
        if (index >= 0) {
            refs.push_back(BlockRef{static_cast<size_t>(view.targetTrack), track.blocks[static_cast<size_t>(index)].id});
        }
    }
    int done = 0;
    timelineBeginEdit();
    std::vector<BlockRef> after;
    for (const BlockRef& ref : refs) {
        if (ref.track >= tl.tracks.size() || tl.tracks[ref.track].locked) {
            continue;
        }
        const int index = findBlockById(tl.tracks[ref.track], ref.id);
        if (index < 0) {
            continue;
        }
        const TimelineBlock& block = tl.tracks[ref.track].blocks[static_cast<size_t>(index)];
        if (at <= block.start + kMinBlockLength || at >= block.end() - kMinBlockLength) {
            after.push_back(ref);
            continue;
        }
        const int second = splitBlock(tl, ref.track, static_cast<size_t>(index), roundMillis(at));
        if (second >= 0) {
            ++done;
            after.push_back(BlockRef{ref.track, tl.tracks[ref.track].blocks[static_cast<size_t>(second)].id});
        }
    }
    timelineEndEdit();
    if (done == 0) {
        toast(tr("No block lies under the playhead"));
        return;
    }
    view.picked = after;
}

void App::timelineNudgeSelection(int steps) {
    TimelineView& view = timelineView_;
    ShowTimeline& tl = timeline_.timeline();
    double first = -1.0;
    for (const BlockRef& ref : view.picked) {
        if (const TimelineBlock* block = blockOf(tl, ref)) {
            first = first < 0.0 ? block->start : std::min(first, block->start);
        }
    }
    if (first < 0.0) {
        return;
    }
    const double seconds = std::max(nextOnGrid(tl.grid, first, steps, view.pixelsPerSecond), 0.0) - first;
    std::vector<GroupMove> moves;
    for (const BlockRef& ref : view.picked) {
        if (const TimelineBlock* block = blockOf(tl, ref)) {
            moves.push_back(GroupMove{ref, roundMillis(std::max(0.0, block->start + seconds)), 0});
        }
    }
    if (!canMoveGroup(tl, moves)) {
        return;
    }
    timelineBeginEdit();
    std::vector<BlockRef> moved;
    moveGroup(tl, moves, &moved);
    timelineEndEdit();
    view.picked = moved;
}

int App::timelineAddItem(TimelineItemKind kind, const std::string& name, double at, int track) {
    TimelineView& view = timelineView_;
    ShowTimeline& tl = timeline_.timeline();
    const TrackKind wanted = trackKindForItem(kind);
    timelineBeginEdit();
    if (track < 0 || track >= static_cast<int>(tl.tracks.size()) || tl.tracks[static_cast<size_t>(track)].kind != wanted || tl.tracks[static_cast<size_t>(track)].locked) {
        track = -1;
        if (view.targetTrack >= 0 && view.targetTrack < static_cast<int>(tl.tracks.size()) && tl.tracks[static_cast<size_t>(view.targetTrack)].kind == wanted && !tl.tracks[static_cast<size_t>(view.targetTrack)].locked) {
            track = view.targetTrack;
        }
        for (int t = 0; track < 0 && t < static_cast<int>(tl.tracks.size()); ++t) {
            if (tl.tracks[static_cast<size_t>(t)].kind == wanted && !tl.tracks[static_cast<size_t>(t)].locked) {
                track = t;
            }
        }
        if (track < 0) {
            const int layer = wanted == TrackKind::Effect ? 0 : (wanted == TrackKind::Audio ? kLayerCount : std::clamp(selectedLayer_ + 1, 1, kLayerCount));
            track = addTrack(tl, wanted, std::string(), layer);
        }
    }
    if (track < 0) {
        timelineEndEdit();
        toast(tr("No more tracks fit into the timeline"));
        return -1;
    }
    TimelineBlock block;
    block.start = clampSeconds(roundMillis(at));
    block.source = name;
    block.color = tl.tracks[static_cast<size_t>(track)].color;
    block.length = std::max(kMinBlockLength, roundMillis(wholeBars(tl.grid, wanted == TrackKind::Column ? 4.0 : 8.0)));
    if (wanted == TrackKind::Audio || wanted == TrackKind::Clip) {
        const int clip = clipIndexByName(name);
        if (clip >= 0 && !clipLibrary()[static_cast<size_t>(clip)].path.empty() && (wanted == TrackKind::Audio || clipLibrary()[static_cast<size_t>(clip)].kind == ClipKind::VideoFile)) {
            const std::string& path = clipLibrary()[static_cast<size_t>(clip)].path;
            if (wanted == TrackKind::Audio) {
                if (std::shared_ptr<const AudioPeaks> peaks = audioPeaks_.peaks(path)) {
                    block.length = std::max(kMinBlockLength, peaks->duration);
                }
            } else if (MediaPlayer* player = engine_.mediaPlayer(clip)) {
                if (player->state() == MediaState::Ready && player->videoInfo().duration > 0.0) {
                    block.length = std::max(kMinBlockLength, player->videoInfo().duration);
                }
            }
        }
    }
    const int index = placeBlock(tl, static_cast<size_t>(track), block);
    timelineEndEdit();
    if (index >= 0) {
        timelineSelectOnly(static_cast<size_t>(track), tl.tracks[static_cast<size_t>(track)].blocks[static_cast<size_t>(index)].id);
    }
    return index;
}

void App::drawTimelineLibrary() {
    TimelineView& view = timelineView_;
    const char* tabs[] = {tr("Clips"), tr("Sound"), tr("Effects"), tr("Columns")};
    for (int i = 0; i < 4; ++i) {
        if (i > 0) {
            ImGui::SameLine(0.0f, ui::px(2.0f));
        }
        bool on = view.libraryTab == i;
        ImGui::PushID(i);
        if (ui::toggleButton(tabs[i], on)) {
            view.libraryTab = i;
        }
        ImGui::PopID();
    }
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputTextWithHint("##tlLibFilter", tr("Search"), view.libraryFilter, sizeof(view.libraryFilter));
    const std::string filter = lowerText(view.libraryFilter);
    ImGui::TextDisabled("%s", tr("Drag onto a track, or double click to add at the playhead"));
    ImGui::BeginChild("##tlLibList", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
    const TimelineItemKind kind = static_cast<TimelineItemKind>(view.libraryTab);
    std::vector<std::pair<std::string, int>> entries;
    if (kind == TimelineItemKind::Clip || kind == TimelineItemKind::Audio) {
        const std::vector<ClipDef>& clips = clipLibrary();
        for (size_t i = 0; i < clips.size(); ++i) {
            const ClipDef& clip = clips[i];
            if (clip.missing || clip.isAudio() != (kind == TimelineItemKind::Audio)) {
                continue;
            }
            entries.emplace_back(clip.name, static_cast<int>(i));
        }
    } else if (kind == TimelineItemKind::Effect) {
        const std::vector<EffectDef>& effects = effectLibrary();
        for (size_t i = 0; i < effects.size(); ++i) {
            entries.emplace_back(effects[i].name, static_cast<int>(i));
        }
    } else {
        for (int c = 1; c <= std::clamp(engine_.comp.columnCount, 1, kColumnCount); ++c) {
            entries.emplace_back(std::to_string(c), c);
        }
    }
    if (entries.empty()) {
        ImGui::TextWrapped("%s", kind == TimelineItemKind::Audio ? tr("No sound files in the library yet. Put .wav, .mp3, .flac or .ogg files into the media folder.") : tr("Nothing here"));
    }
    const float rowHeight = kind == TimelineItemKind::Clip ? ui::px(30.0f) : ImGui::GetFrameHeight();
    for (const auto& entry : entries) {
        const std::string label = kind == TimelineItemKind::Column ? std::string(tr("Column")) + " " + entry.first : entry.first;
        if (!filter.empty() && lowerText(label).find(filter) == std::string::npos) {
            continue;
        }
        ImGui::PushID(label.c_str());
        const ImVec2 at = ImGui::GetCursorScreenPos();
        const bool chosen = ImGui::Selectable("##item", false, ImGuiSelectableFlags_AllowDoubleClick, ImVec2(0.0f, rowHeight));
        if (chosen && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            timelineAddItem(kind, entry.first, timelinePosition(), view.targetTrack);
        }
        if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_None)) {
            TimelineDragItem item;
            item.kind = static_cast<int>(kind);
            utf::copyTo(item.name, entry.first);
            ImGui::SetDragDropPayload("NVJ_TL_ITEM", &item, sizeof(item));
            ImGui::TextUnformatted(label.c_str());
            ImGui::EndDragDropSource();
        }
        ImDrawList* draw = ImGui::GetWindowDrawList();
        float textX = at.x + ui::px(6.0f);
        if (kind == TimelineItemKind::Clip) {
            const unsigned int texture = clipThumbnailTexture(entry.second);
            const float h = rowHeight - ui::px(4.0f);
            const ImVec2 t0(at.x + ui::px(2.0f), at.y + ui::px(2.0f));
            const ImVec2 t1(t0.x + h * 16.0f / 9.0f, t0.y + h);
            if (texture != 0) {
                draw->AddImage(ui::texId(texture), t0, t1, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
            } else {
                draw->AddRectFilled(t0, t1, IM_COL32(40, 40, 46, 255));
            }
            textX = t1.x + ui::px(8.0f);
        } else {
            const std::array<float, 3> color = trackDefaultColor(trackKindForItem(kind));
            draw->AddRectFilled(ImVec2(at.x + ui::px(2.0f), at.y + ui::px(4.0f)), ImVec2(at.x + ui::px(6.0f), at.y + rowHeight - ui::px(4.0f)), scaled(color, 1.0f));
            textX = at.x + ui::px(12.0f);
        }
        draw->AddText(ImVec2(textX, at.y + (rowHeight - ImGui::GetFontSize()) * 0.5f), ImGui::GetColorU32(ImGuiCol_Text), label.c_str());
        ImGui::PopID();
    }
    ImGui::EndChild();
}

void App::drawTimelineInspector() {
    TimelineView& view = timelineView_;
    ShowTimeline& tl = timeline_.timeline();
    TimelineRunner& runner = timeline_.runner();
    prunePicked(view, tl);
    if (view.picked.size() > 1) {
        ImGui::TextColored(ui::kAccent, tr("%d blocks selected"), static_cast<int>(view.picked.size()));
        ImGui::TextWrapped("%s", tr("Drag one of them to move all. Shift or Ctrl and a click adds or removes a block."));
        if (ImGui::Button(tr("Duplicate"))) {
            timelineDuplicateSelection();
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Split blocks"))) {
            timelineSplitSelection(timelinePosition());
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Delete"))) {
            timelineDeleteSelection();
        }
        ui::sectionHeader(tr("Colour"));
        const std::vector<TimelineLabel>& labels = timelineLabels();
        for (size_t c = 0; c < labels.size(); ++c) {
            ImGui::PushID(static_cast<int>(c));
            if (c % 8 != 0) {
                ImGui::SameLine(0.0f, 3.0f);
            }
            const std::array<float, 3>& rgb = labels[c].color;
            if (ImGui::ColorButton("##multiswatch", ImVec4(rgb[0], rgb[1], rgb[2], 1.0f), ImGuiColorEditFlags_NoTooltip, ImVec2(18.0f, 18.0f))) {
                timelineBeginEdit();
                for (const BlockRef& ref : view.picked) {
                    if (ref.track < tl.tracks.size()) {
                        const int index = findBlockById(tl.tracks[ref.track], ref.id);
                        if (index >= 0) {
                            tl.tracks[ref.track].blocks[static_cast<size_t>(index)].color = rgb;
                        }
                    }
                }
                timelineEndEdit();
            }
            ImGui::SetItemTooltip("%s", tr(labels[c].name));
            ImGui::PopID();
        }
        return;
    }
    if (view.picked.size() == 1) {
        const BlockRef ref = view.picked.front();
        const int index = findBlockById(tl.tracks[ref.track], ref.id);
        TimelineTrack& track = tl.tracks[ref.track];
        TimelineBlock& block = track.blocks[static_cast<size_t>(index)];
        ImGui::TextColored(ui::kAccent, "%s", tr("Block"));
        ImGui::SameLine();
        ImGui::TextDisabled("%s", trackKindLabel(track.kind));
        ImGui::TextUnformatted(block.source.empty() ? "-" : (track.kind == TrackKind::Column ? (std::string(tr("Column")) + " " + block.source).c_str() : block.source.c_str()));
        if (ImGui::SmallButton(tr("Replace..."))) {
            view.pickTrack = static_cast<int>(ref.track);
            view.pickSeconds = block.start;
            view.blockFilter[0] = '\0';
            view.openBlockRename = true;
            view.openBlockPick = true;
        }
        ImGui::SetItemTooltip("%s", tr("Puts another clip, effect or column into this block and keeps its place"));
        char name[68];
        utf::copyTo(name, block.label);
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::InputTextWithHint("##inspName", tr("Name on the block"), name, sizeof(name))) {
            timelineBeginEdit();
            block.label = name;
        }
        if (ImGui::IsItemDeactivated()) {
            timelineEndEdit();
        }
        ui::sectionHeader(tr("Time"));
        double start = block.start;
        double length = block.length;
        double end = block.end();
        const float field = ui::px(110.0f);
        ImGui::SetNextItemWidth(field);
        const bool startChanged = ImGui::DragScalar(tr("Start"), ImGuiDataType_Double, &start, 0.05f, nullptr, nullptr, "%.3f s");
        const bool startDone = ImGui::IsItemDeactivated();
        ImGui::SetNextItemWidth(field);
        const bool lengthChanged = ImGui::DragScalar(tr("Length"), ImGuiDataType_Double, &length, 0.05f, nullptr, nullptr, "%.3f s");
        const bool lengthDone = ImGui::IsItemDeactivated();
        ImGui::SetNextItemWidth(field);
        const bool endChanged = ImGui::DragScalar(tr("End"), ImGuiDataType_Double, &end, 0.05f, nullptr, nullptr, "%.3f s");
        const bool endDone = ImGui::IsItemDeactivated();
        if (startChanged || lengthChanged || endChanged) {
            timelineBeginEdit();
            if (endChanged) {
                length = end - start;
            }
            const int moved = moveBlock(tl, ref.track, static_cast<size_t>(index), roundMillis(std::max(0.0, start)), roundMillis(std::max(kMinBlockLength, length)));
            view.selectBlock = moved;
        }
        if (startDone || lengthDone || endDone) {
            timelineEndEdit();
        }
        if (track.kind != TrackKind::Effect) {
            double offset = block.offset;
            ImGui::SetNextItemWidth(field);
            if (ImGui::DragScalar(tr("Clip start"), ImGuiDataType_Double, &offset, 0.05f, nullptr, nullptr, "%.3f s")) {
                timelineBeginEdit();
                block.offset = clampSeconds(roundMillis(offset));
            }
            if (ImGui::IsItemDeactivated()) {
                timelineEndEdit();
            }
            ImGui::SetItemTooltip("%s", tr("The block plays the clip from this position on. Dragging the left edge of the block changes it too."));
        }
        if (track.kind != TrackKind::Column) {
            float fadeIn = static_cast<float>(block.fadeIn);
            float fadeOut = static_cast<float>(block.fadeOut);
            ImGui::SetNextItemWidth(field);
            if (ImGui::DragFloat(tr("Fade in"), &fadeIn, 0.02f, 0.0f, static_cast<float>(block.length), "%.2f s")) {
                timelineBeginEdit();
                block.fadeIn = std::clamp(static_cast<double>(fadeIn), 0.0, block.length - block.fadeOut);
            }
            if (ImGui::IsItemDeactivated()) {
                timelineEndEdit();
            }
            ImGui::SetNextItemWidth(field);
            if (ImGui::DragFloat(tr("Fade out"), &fadeOut, 0.02f, 0.0f, static_cast<float>(block.length), "%.2f s")) {
                timelineBeginEdit();
                block.fadeOut = std::clamp(static_cast<double>(fadeOut), 0.0, block.length - block.fadeIn);
            }
            if (ImGui::IsItemDeactivated()) {
                timelineEndEdit();
            }
        }
        ui::sectionHeader(tr("Colour"));
        const std::vector<TimelineLabel>& labels = timelineLabels();
        for (size_t c = 0; c < labels.size(); ++c) {
            ImGui::PushID(static_cast<int>(c));
            if (c % 8 != 0) {
                ImGui::SameLine(0.0f, 3.0f);
            }
            const std::array<float, 3>& rgb = labels[c].color;
            const bool same = block.color == rgb;
            if (same) {
                ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
            }
            if (ImGui::ColorButton("##swatch", ImVec4(rgb[0], rgb[1], rgb[2], 1.0f), ImGuiColorEditFlags_NoTooltip | (same ? 0 : ImGuiColorEditFlags_NoBorder), ImVec2(18.0f, 18.0f))) {
                timelineBeginEdit();
                block.color = rgb;
                timelineEndEdit();
            }
            if (same) {
                ImGui::PopStyleColor();
            }
            ImGui::SetItemTooltip("%s", tr(labels[c].name));
            ImGui::PopID();
        }
        float colour[3] = {block.color[0], block.color[1], block.color[2]};
        if (ImGui::ColorEdit3(tr("Own colour"), colour, ImGuiColorEditFlags_NoInputs)) {
            timelineBeginEdit();
            block.color = {colour[0], colour[1], colour[2]};
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            timelineEndEdit();
        }
        ImGui::Spacing();
        if (ImGui::Button(tr("Duplicate"))) {
            timelineDuplicateSelection();
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Split blocks"))) {
            timelineSplitSelection(timelinePosition());
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Delete"))) {
            timelineDeleteSelection();
        }
        if (ImGui::Button(tr("Playhead to the start of the block"))) {
            timelineSeek(block.start);
        }
        return;
    }
    if (view.selectLane >= 0 && view.selectLane < static_cast<int>(tl.lanes.size()) && view.selectKey >= 0 && view.selectKey < static_cast<int>(tl.lanes[static_cast<size_t>(view.selectLane)].keys.size())) {
        const size_t laneIndex = static_cast<size_t>(view.selectLane);
        const size_t keyIndex = static_cast<size_t>(view.selectKey);
        const Keyframe key = tl.lanes[laneIndex].keys[keyIndex];
        ImGui::TextColored(ui::kAccent, "%s", tr("Keyframe"));
        ImGui::TextWrapped("%s", targetLabelById(tl.lanes[laneIndex].target).c_str());
        ImGui::SetNextItemWidth(ui::px(120.0f));
        double seconds = key.seconds;
        bool timeChanged = ImGui::InputDouble("##keyTime", &seconds, 0.0, 0.0, "%.3f s", ImGuiInputTextFlags_EnterReturnsTrue);
        timeChanged = ImGui::IsItemDeactivatedAfterEdit() || timeChanged;
        ImGui::SetNextItemWidth(-FLT_MIN);
        float value = key.value;
        const bool valueChanged = ui::sliderFloat("##keyValue", &value, 0.0f, 1.0f, "%.3f");
        const bool valueDone = ImGui::IsItemDeactivated();
        if (timeChanged || valueChanged) {
            timelineBeginEdit();
            view.selectKey = moveKey(tl, laneIndex, keyIndex, clampSeconds(seconds), std::clamp(value, 0.0f, 1.0f));
        }
        if ((timeChanged && !valueChanged) || valueDone) {
            timelineEndEdit();
        }
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ui::beginCombo("##keyShape", shapeLabel(key.shape))) {
            for (KeyShape candidate : {KeyShape::Linear, KeyShape::Smooth, KeyShape::Hold}) {
                if (ImGui::Selectable(shapeLabel(candidate), candidate == key.shape)) {
                    timelineBeginEdit();
                    setKeyShape(tl, laneIndex, keyIndex, candidate);
                    timelineEndEdit();
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("The shape applies from this keyframe to the next one. On / off controls always switch at the keyframe."));
        if (ImGui::Button(tr("Delete keyframe"))) {
            timelineBeginEdit();
            removeKey(tl, laneIndex, keyIndex);
            timelineEndEdit();
            view.selectKey = -1;
        }
        return;
    }
    if (view.selectCue >= 0 && view.selectCue < static_cast<int>(sync_.cues().size())) {
        std::vector<Cue>& cues = sync_.cues();
        const size_t cueIndex = static_cast<size_t>(view.selectCue);
        const Cue cue = cues[cueIndex];
        ImGui::TextColored(ui::kAccent, "%s", tr("Cue"));
        ImGui::TextWrapped("%s", targetLabelById(cue.target).c_str());
        ImGui::SetNextItemWidth(ui::px(120.0f));
        double seconds = cue.seconds;
        bool timeChanged = ImGui::InputDouble("##cueTime", &seconds, 0.0, 0.0, "%.3f s", ImGuiInputTextFlags_EnterReturnsTrue);
        timeChanged = ImGui::IsItemDeactivatedAfterEdit() || timeChanged;
        if (timeChanged) {
            timelineBeginEdit();
            view.selectCue = moveCue(cues, cueIndex, seconds);
            sync_.markCuesDirty();
            timelineEndEdit();
        }
        const int cueTargetIndex = controlTargetIndex(cue.target);
        const bool continuous = cueTargetIndex >= 0 && controlTargets()[static_cast<size_t>(cueTargetIndex)].kind == ControlKind::Continuous;
        if (continuous && view.selectCue >= 0) {
            ImGui::SetNextItemWidth(-FLT_MIN);
            float value = cues[static_cast<size_t>(view.selectCue)].value;
            if (ui::sliderFloat("##cueValue", &value, 0.0f, 1.0f, "%.2f")) {
                timelineBeginEdit();
                cues[static_cast<size_t>(view.selectCue)].value = value;
                sync_.markCuesDirty();
            }
            if (ImGui::IsItemDeactivated()) {
                timelineEndEdit();
            }
        }
        if (ImGui::Button(tr("Fire this cue now"))) {
            control_.fireTarget(cue.target, cue.value);
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Delete cue"))) {
            timelineBeginEdit();
            cues.erase(cues.begin() + view.selectCue);
            sync_.markCuesDirty();
            timelineEndEdit();
            view.selectCue = -1;
        }
        return;
    }
    if (!tl.tracks.empty() && view.targetTrack >= 0 && view.targetTrack < static_cast<int>(tl.tracks.size())) {
        TimelineTrack& track = tl.tracks[static_cast<size_t>(view.targetTrack)];
        ImGui::TextColored(ui::kAccent, "%s", tr("Track"));
        ImGui::SameLine();
        ImGui::TextDisabled("%s", trackKindLabel(track.kind));
        char name[68];
        utf::copyTo(name, track.name);
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::InputTextWithHint("##inspTrackName", tr("Track name"), name, sizeof(name))) {
            timelineBeginEdit();
            track.name = name;
        }
        if (ImGui::IsItemDeactivated()) {
            timelineEndEdit();
        }
        if (track.kind != TrackKind::Column) {
            int target = track.target;
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::SliderInt("##inspTrackLayer", &target, track.kind == TrackKind::Effect ? 0 : 1, kLayerCount, track.kind == TrackKind::Effect && target == 0 ? tr("Master") : tr("Layer %d"))) {
                timelineBeginEdit();
                track.target = target;
            }
            if (ImGui::IsItemDeactivated()) {
                timelineEndEdit();
            }
        }
        bool muted = track.muted;
        if (ImGui::Checkbox(tr("Muted"), &muted)) {
            timelineBeginEdit();
            track.muted = muted;
            timelineEndEdit();
        }
        ImGui::SameLine();
        bool locked = track.locked;
        if (ImGui::Checkbox(tr("Lock track"), &locked)) {
            timelineBeginEdit();
            track.locked = locked;
            timelineEndEdit();
        }
        ImGui::Spacing();
    }
    ImGui::TextColored(ui::kAccent, "%s", tr("Keys"));
    if (ImGui::BeginTable("##tlKeys", 2, ImGuiTableFlags_SizingFixedFit)) {
        const shortcuts::Action rows[] = {shortcuts::Action::TimelinePlay, shortcuts::Action::TimelineSplit, shortcuts::Action::TimelineUndo, shortcuts::Action::TimelineRedo, shortcuts::Action::TimelineCopy, shortcuts::Action::TimelineCut, shortcuts::Action::TimelinePaste, shortcuts::Action::TimelineDuplicate, shortcuts::Action::TimelineSelectAll, shortcuts::Action::TimelineDelete, shortcuts::Action::TimelineZoomIn, shortcuts::Action::TimelineZoomOut, shortcuts::Action::TimelineFit, shortcuts::Action::TimelineStepBack, shortcuts::Action::TimelineStepForward, shortcuts::Action::TimelineJumpBack, shortcuts::Action::TimelineJumpForward, shortcuts::Action::TimelinePreviousBlock, shortcuts::Action::TimelineNextBlock, shortcuts::Action::TimelineNudgeLeft, shortcuts::Action::TimelineNudgeRight, shortcuts::Action::TimelineAddCue, shortcuts::Action::TimelineSnap, shortcuts::Action::TimelineToEnd};
        for (shortcuts::Action action : rows) {
            const std::string key = editorShortcutText(action);
            if (key.empty()) {
                continue;
            }
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(key.c_str());
            ImGui::TableNextColumn();
            ImGui::TextDisabled("%s", tr(shortcuts::info(action).label));
        }
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::Text("%s%s", tr("Shift+"), tr("Click"));
        ImGui::TableNextColumn();
        ImGui::TextDisabled("%s", tr("Add a block to the selection"));
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(tr("Right drag"));
        ImGui::TableNextColumn();
        ImGui::TextDisabled("%s", tr("Move the view"));
        ImGui::EndTable();
    }
    (void)runner;
}

void App::drawTimelineCanvas() {
    const float kTrackHeight = ui::px(kTrackHeightSizes[std::clamp(timelineView_.trackSize, 0, 2)]);
    const float headW = ui::px(kHeadWidth);
    const float rulerH = ui::px(kRulerHeight);
    const float cueH = ui::px(kCueRow);
    const float addH = ui::px(kAddRow);
    const float laneH = ui::px(kLaneHeight);
    const float barH = ui::px(kScrollBar);
    const float stripH = ui::px(kTitleStrip);
    TimelineView& view = timelineView_;
    TimelineRunner& runner = timeline_.runner();
    ShowTimeline& tl = timeline_.timeline();
    std::vector<Cue>& cues = sync_.cues();
    ControlTimelineHost host(control_);
    ImGuiIO& io = ImGui::GetIO();
    prunePicked(view, tl);

    const bool on = settings_.timelineEnabled;
    ImGui::BeginChild("##tlCanvas", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoScrollbar);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const float width = std::max(200.0f, avail.x);
    const float height = std::max(160.0f, avail.y);
    Geometry geo;
    geo.x0 = origin.x + headW;
    geo.x1 = origin.x + width;
    const float areaWidth = geo.x1 - geo.x0;
    if (view.fitRequest) {
        view.fitRequest = false;
        timelineFit(areaWidth);
    }
    geo.pps = std::clamp(view.pixelsPerSecond, kMinPixelsPerSecond, kMaxPixelsPerSecond);
    view.pixelsPerSecond = geo.pps;
    const double position = timelinePosition();
    const double showLength = std::max(tl.length, kMinShowLength);
    const double visible = static_cast<double>(areaWidth) / geo.pps;
    if (view.followPlayhead && on && runner.advancing() && view.drag == TimelineDrag::None && !view.rightDown) {
        if (position < view.viewStart || position > view.viewStart + visible * 0.94) {
            view.viewStart = std::max(0.0, position - visible * 0.06);
        }
    }
    view.viewStart = std::clamp(view.viewStart, 0.0, std::max(0.0, std::max(showLength, position) - visible * 0.5));
    geo.start = view.viewStart;

    const float top = origin.y;
    const float bodyTop = top + rulerH;
    const float bodyBottom = top + height - barH;
    const float cueTop = bodyTop - view.vscroll;
    const float tracksTop = cueTop + cueH;
    const float addTop = tracksTop + static_cast<float>(tl.tracks.size()) * kTrackHeight;
    const float lanesTop = addTop + addH;
    const float contentH = cueH + static_cast<float>(tl.tracks.size()) * kTrackHeight + addH + static_cast<float>(tl.lanes.size()) * laneH + ui::px(12.0f);
    view.vscroll = std::clamp(view.vscroll, 0.0f, std::max(0.0f, contentH - (bodyBottom - bodyTop)));
    view.geoX0 = geo.x0;
    view.geoTracksTop = tracksTop;
    view.geoTrackHeight = kTrackHeight;
    view.geoStrip = stripH;
    view.geoLanesTop = lanesTop;
    view.geoLaneHeight = laneH;
    view.geoPps = geo.pps;
    view.geoStart = geo.start;

    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImU32 lineColor = ImGui::GetColorU32(ImGuiCol_Border);
    const ImU32 textColor = ImGui::GetColorU32(ImGuiCol_Text);
    const ImU32 dimColor = ImGui::GetColorU32(ImGuiCol_TextDisabled);
    const ImU32 accent = ImGui::GetColorU32(ui::kAccent);
    const ImU32 deep = IM_COL32(14, 14, 16, 255);

    draw->AddRectFilled(ImVec2(origin.x, top), ImVec2(geo.x1, top + height), IM_COL32(20, 20, 23, 255));
    draw->AddRectFilled(ImVec2(origin.x, top), ImVec2(geo.x1, bodyTop), IM_COL32(30, 30, 34, 255));

    gridLines(tl.grid, geo.start, geo.toTime(geo.x1), geo.pps, view.gridLines);
    {
        draw->PushClipRect(ImVec2(geo.x0, bodyTop), ImVec2(geo.x1, bodyBottom), true);
        draw->AddRectFilled(ImVec2(geo.x0, cueTop), ImVec2(geo.x1, tracksTop), IM_COL32(26, 26, 30, 255));
        for (size_t ti = 0; ti < tl.tracks.size(); ++ti) {
            const ImVec2 la(geo.x0, tracksTop + static_cast<float>(ti) * kTrackHeight);
            const ImVec2 lb(geo.x1, la.y + kTrackHeight);
            draw->AddRectFilled(la, lb, ti % 2 == 0 ? IM_COL32(24, 24, 27, 255) : IM_COL32(21, 21, 24, 255));
            if (static_cast<int>(ti) == view.targetTrack) {
                draw->AddRectFilled(la, lb, withAlpha(ui::kAccent, 0.05f));
            }
        }
        draw->AddRectFilled(ImVec2(geo.x0, addTop), ImVec2(geo.x1, lanesTop), IM_COL32(18, 18, 21, 255));
        for (size_t i = 0; i < tl.lanes.size(); ++i) {
            const float laneTop = lanesTop + static_cast<float>(i) * laneH;
            draw->AddRectFilled(ImVec2(geo.x0, laneTop), ImVec2(geo.x1, laneTop + laneH), i % 2 == 0 ? IM_COL32(22, 22, 26, 255) : IM_COL32(25, 25, 29, 255));
        }
        draw->PopClipRect();
        draw->PushClipRect(ImVec2(geo.x0, top), ImVec2(geo.x1, bodyBottom), true);
        constexpr float kTicks[] = {3.5f, 7.0f, 12.0f};
        constexpr int kShades[] = {9, 16, 30};
        for (const GridLine& line : view.gridLines) {
            const float x = std::floor(geo.toX(line.seconds)) + 0.5f;
            const size_t rank = static_cast<size_t>(std::clamp(line.rank, 0, 2));
            draw->AddLine(ImVec2(x, bodyTop - kTicks[rank]), ImVec2(x, bodyTop), rank == 2 ? ImGui::GetColorU32(ImGuiCol_Text, 0.6f) : lineColor);
            draw->AddLine(ImVec2(x, bodyTop), ImVec2(x, bodyBottom), IM_COL32(255, 255, 255, kShades[rank]));
            if (!line.label.empty()) {
                draw->AddText(ImVec2(x + 3.0f, top + 3.0f), ImGui::GetColorU32(ImGuiCol_Text, rank == 2 ? 0.8f : 0.55f), line.label.c_str());
            }
        }
        if (tl.loop.end - tl.loop.start > 0.0) {
            const float lx0 = geo.toX(tl.loop.start);
            const float lx1 = geo.toX(tl.loop.end);
            const ImVec4 loopColor = tl.loop.usable() ? ui::kAccent : ImVec4(0.6f, 0.6f, 0.6f, 1.0f);
            draw->AddRectFilled(ImVec2(lx0, bodyTop - 8.0f), ImVec2(lx1, bodyTop), withAlpha(loopColor, tl.loop.enabled ? 0.65f : 0.25f));
            draw->AddRectFilled(ImVec2(lx0, bodyTop), ImVec2(lx1, bodyBottom), withAlpha(loopColor, tl.loop.enabled ? 0.06f : 0.025f));
        }
        draw->PopClipRect();
    }
    {
        const std::string now = clockText(position);
        const ImVec2 at(origin.x + 10.0f, top + (rulerH - ImGui::GetFontSize()) * 0.5f);
        draw->AddText(ImGui::GetFont(), ImGui::GetFontSize() * 1.05f, at, accent, now.c_str());
        if (tl.grid.musical()) {
            const std::string bar = gridLabel(tl.grid, std::floor((position - tl.grid.first) / tl.grid.beatSeconds() + 1.0e-6));
            draw->AddText(ImVec2(at.x + ImGui::CalcTextSize(now.c_str()).x * 1.05f + 14.0f, at.y), dimColor, bar.c_str());
        }
    }
    draw->AddLine(ImVec2(origin.x, bodyTop), ImVec2(geo.x1, bodyTop), lineColor);

    const ImVec2 lanesMin(geo.x0, bodyTop);
    const ImVec2 lanesMax(geo.x1, bodyBottom);
    const ImVec2 headsMin(origin.x, bodyTop);
    const ImVec2 headsMax(geo.x0, bodyBottom);

    draw->PushClipRect(lanesMin, lanesMax, true);
    draw->AddLine(ImVec2(geo.x0, tracksTop), ImVec2(geo.x1, tracksTop), deep);
    for (size_t i = 0; i < cues.size(); ++i) {
        const float x = geo.toX(cues[i].seconds);
        if (x < geo.x0 - 12.0f || x > geo.x1 + 12.0f) {
            continue;
        }
        const float cy = cueTop + cueH * 0.5f;
        const bool selected = static_cast<int>(i) == view.selectCue;
        const ImU32 fill = selected ? accent : ImGui::GetColorU32(ImVec4(0.55f, 0.75f, 1.0f, 1.0f));
        draw->AddQuadFilled(ImVec2(x, cy - 8.0f), ImVec2(x + 7.0f, cy), ImVec2(x, cy + 8.0f), ImVec2(x - 7.0f, cy), fill);
        draw->AddQuad(ImVec2(x, cy - 8.0f), ImVec2(x + 7.0f, cy), ImVec2(x, cy + 8.0f), ImVec2(x - 7.0f, cy), IM_COL32(0, 0, 0, 200));
        if (geo.pps * 0.5 > 40.0 || selected) {
            const std::string label = targetLabelById(cues[i].target);
            draw->AddText(ImVec2(x + 10.0f, cy - ImGui::GetFontSize() * 0.5f), selected ? textColor : dimColor, label.c_str());
        }
    }

    struct BlockHit {
        ImVec2 a;
        ImVec2 b;
        size_t track = 0;
        size_t block = 0;
        std::uint32_t id = 0;
    };
    std::vector<BlockHit> hits;
    const bool draggingMove = view.drag == TimelineDrag::BlockMove;
    const ImVec2 mouse = io.MousePos;
    for (size_t ti = 0; ti < tl.tracks.size(); ++ti) {
        const TimelineTrack& track = tl.tracks[ti];
        const float y = tracksTop + static_cast<float>(ti) * kTrackHeight;
        if (y > bodyBottom || y + kTrackHeight < bodyTop) {
            continue;
        }
        const ImVec2 la(geo.x0, y);
        const ImVec2 lb(geo.x1, y + kTrackHeight);
        if (track.locked) {
            hatch(draw, la, lb);
        }
        draw->AddLine(ImVec2(la.x, lb.y), lb, deep);
        for (size_t bi = 0; bi < track.blocks.size(); ++bi) {
            const TimelineBlock& block = track.blocks[bi];
            const float bx0 = geo.toX(block.start);
            const float bx1 = geo.toX(block.end());
            if (bx1 < geo.x0 - 2.0f || bx0 > geo.x1 + 2.0f) {
                continue;
            }
            const ImVec2 b0(bx0, y + 4.0f);
            const ImVec2 b1(std::max(bx0 + 3.0f, bx1), y + kTrackHeight - 4.0f);
            hits.push_back(BlockHit{b0, b1, ti, bi, block.id});
            const bool sel = picked(view, ti, block.id);
            const bool playing = on && position >= block.start && position < block.end() && !track.muted;
            const float dim = track.muted ? 0.35f : 1.0f;
            draw->AddRectFilled(b0, b1, scaled(block.color, 0.75f * dim), 3.0f);
            const float strip = std::min(stripH, (b1.y - b0.y) * 0.5f);
            draw->AddRectFilled(b0, ImVec2(b1.x, b0.y + strip), IM_COL32(0, 0, 0, 50), 3.0f, ImDrawFlags_RoundCornersTop);
            const ImVec2 body0(b0.x, b0.y + strip);
            draw->AddRectFilled(body0, b1, IM_COL32(0, 0, 0, 55), 3.0f, ImDrawFlags_RoundCornersBottom);
            if (view.showStripes && b1.y - body0.y > 6.0f) {
                for (float x = b0.x + 6.0f; x < b1.x - 2.0f; x += 9.0f) {
                    draw->AddLine(ImVec2(x, body0.y + 3.0f), ImVec2(x, b1.y - 3.0f), IM_COL32(0, 0, 0, 28));
                }
            }
            const float vis0 = std::max(b0.x, geo.x0);
            const float vis1 = std::min(b1.x, geo.x1);
            if (view.showPreviews && b1.y - body0.y > 6.0f && vis1 > vis0) {
                draw->PushClipRect(ImVec2(vis0 + 1.0f, body0.y + 1.0f), ImVec2(vis1 - 1.0f, b1.y - 1.0f), true);
                const float bodyH = b1.y - body0.y - 2.0f;
                if (track.kind == TrackKind::Clip) {
                    const int clip = clipIndexByName(block.source);
                    const unsigned int texture = clip >= 0 ? clipThumbnailTexture(clip) : 0u;
                    if (texture != 0 && bodyH > 4.0f) {
                        const float tileW = std::max(8.0f, bodyH * 16.0f / 9.0f);
                        float x = b0.x + 1.0f;
                        if (x < vis0) {
                            x += std::floor((vis0 - x) / tileW) * tileW;
                        }
                        for (; x < vis1; x += tileW) {
                            draw->AddImage(ui::texId(texture), ImVec2(x, body0.y + 1.0f), ImVec2(x + tileW, body0.y + 1.0f + bodyH), ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f), IM_COL32(255, 255, 255, static_cast<int>(200 * dim)));
                            draw->AddLine(ImVec2(x, body0.y + 1.0f), ImVec2(x, body0.y + 1.0f + bodyH), IM_COL32(0, 0, 0, 90));
                        }
                    }
                } else if (track.kind == TrackKind::Audio) {
                    const int clip = clipIndexByName(block.source);
                    const std::string path = clip >= 0 ? clipLibrary()[static_cast<size_t>(clip)].path : std::string();
                    std::shared_ptr<const AudioPeaks> peaks = path.empty() ? nullptr : audioPeaks_.peaks(path);
                    const float mid = body0.y + 1.0f + bodyH * 0.5f;
                    if (peaks) {
                        const double rate = engine_.layerRate(track.target - 1);
                        const double span = 2.0 / geo.pps * rate;
                        for (float x = vis0; x < vis1; x += 2.0f) {
                            const double heard = (geo.toTime(x) - block.start + block.offset) * rate;
                            const double t0 = peaks->duration > 0.0 ? std::fmod(std::max(heard, 0.0), peaks->duration) : heard;
                            const float p = peaks->peakOver(t0, t0 + span) * bodyH * 0.48f;
                            if (p > 0.3f) {
                                draw->AddLine(ImVec2(x, mid - p), ImVec2(x, mid + p), IM_COL32(255, 255, 255, static_cast<int>(170 * dim)));
                            }
                        }
                    } else {
                        draw->AddLine(ImVec2(vis0, mid), ImVec2(vis1, mid), IM_COL32(255, 255, 255, 60));
                        draw->AddText(ImVec2(vis0 + 6.0f, mid - ImGui::GetFontSize() * 0.5f), IM_COL32(255, 255, 255, 110), path.empty() ? tr("Sound file missing") : tr("Reading the sound..."));
                    }
                } else if (track.kind == TrackKind::Effect) {
                    const float yTop = body0.y + 3.0f;
                    const float yBottom = b1.y - 3.0f;
                    const float fx0 = geo.toX(block.start + block.fadeIn);
                    const float fx1 = geo.toX(block.end() - block.fadeOut);
                    const ImVec2 env[4] = {ImVec2(b0.x, yBottom), ImVec2(fx0, yTop), ImVec2(fx1, yTop), ImVec2(b1.x, yBottom)};
                    draw->AddPolyline(env, 4, IM_COL32(255, 255, 255, 120), ImDrawFlags_None, 1.5f);
                } else if (track.kind == TrackKind::Column && bodyH > ImGui::GetFontSize()) {
                    const std::string big = std::string("C") + block.source;
                    draw->AddText(ImGui::GetFont(), std::min(bodyH, ImGui::GetFontSize() * 2.0f), ImVec2(vis0 + 6.0f, body0.y + (bodyH - std::min(bodyH, ImGui::GetFontSize() * 2.0f)) * 0.5f), IM_COL32(255, 255, 255, 70), big.c_str());
                }
                draw->PopClipRect();
            }
            const float fw0 = static_cast<float>(block.fadeIn * geo.pps);
            const float fw1 = static_cast<float>(block.fadeOut * geo.pps);
            if (view.showFades && fw0 > 1.0f) {
                const float fx = b0.x + std::min(fw0, b1.x - b0.x);
                draw->AddTriangleFilled(ImVec2(b0.x, b1.y), ImVec2(fx, body0.y), ImVec2(b0.x, body0.y), IM_COL32(0, 0, 0, 110));
                draw->AddLine(ImVec2(b0.x, b1.y), ImVec2(fx, body0.y), IM_COL32(255, 255, 255, 120));
            }
            if (view.showFades && fw1 > 1.0f) {
                const float fx = b1.x - std::min(fw1, b1.x - b0.x);
                draw->AddTriangleFilled(ImVec2(b1.x, b1.y), ImVec2(b1.x, body0.y), ImVec2(fx, body0.y), IM_COL32(0, 0, 0, 110));
                draw->AddLine(ImVec2(b1.x, b1.y), ImVec2(fx, body0.y), IM_COL32(255, 255, 255, 120));
            }
            const bool hoverBlock = mouse.x >= b0.x && mouse.x <= b1.x && mouse.y >= b0.y && mouse.y <= b1.y;
            if (track.kind != TrackKind::Column && (sel || hoverBlock) && b1.x - b0.x > 34.0f && !track.locked) {
                for (float hx : {b0.x + std::clamp(fw0, 5.0f, b1.x - b0.x - 6.0f), b1.x - std::clamp(fw1, 5.0f, b1.x - b0.x - 6.0f)}) {
                    const ImVec2 h0(hx - kFadeHandle * 0.5f, body0.y - kFadeHandle * 0.5f);
                    draw->AddRectFilled(h0, ImVec2(h0.x + kFadeHandle, h0.y + kFadeHandle), IM_COL32(255, 255, 255, 255));
                    draw->AddRect(h0, ImVec2(h0.x + kFadeHandle, h0.y + kFadeHandle), IM_COL32(0, 0, 0, 255));
                }
            }
            if (b1.x - b0.x > 24.0f) {
                const std::string name = blockTitle(track, block);
                draw->PushClipRect(ImVec2(vis0 + 2.0f, b0.y), ImVec2(vis1 - 2.0f, b1.y), true);
                const float tx = vis0 + 5.0f;
                const float ty = b0.y + (strip - ImGui::GetFontSize()) * 0.5f;
                draw->AddText(ImVec2(tx, ty), IM_COL32(255, 255, 255, static_cast<int>(255 * std::max(dim, 0.6f))), name.c_str());
                const float nameEnd = tx + ImGui::CalcTextSize(name.c_str()).x;
                if (view.showLengths) {
                    const std::string len = clockText(block.length);
                    const float lw = ImGui::CalcTextSize(len.c_str()).x * 0.85f;
                    if (vis1 - nameEnd > lw + 24.0f) {
                        draw->AddText(ImGui::GetFont(), ImGui::GetFontSize() * 0.85f, ImVec2(vis1 - lw - 6.0f, ty + ImGui::GetFontSize() * 0.08f), IM_COL32(255, 255, 255, 160), len.c_str());
                    }
                }
                draw->PopClipRect();
            }
            draw->AddRect(b0, b1, sel ? IM_COL32(255, 255, 255, 255) : (playing ? IM_COL32(255, 255, 255, 140) : IM_COL32(0, 0, 0, 160)), 3.0f, 0, sel ? 2.0f : 1.0f);
        }
    }
    if (draggingMove && mouse.y >= tracksTop && mouse.y < addTop) {
        const int ti = static_cast<int>((mouse.y - tracksTop) / kTrackHeight);
        const float y = tracksTop + static_cast<float>(ti) * kTrackHeight;
        draw->AddRect(ImVec2(geo.x0, y), ImVec2(geo.x1, y + kTrackHeight), withAlpha(ui::kAccent, 0.7f));
    }

    for (size_t i = 0; i < tl.lanes.size(); ++i) {
        const float laneTop = lanesTop + static_cast<float>(i) * laneH;
        draw->AddLine(ImVec2(geo.x0, laneTop + laneH), ImVec2(geo.x1, laneTop + laneH), deep);
    }
    for (size_t li = 0; li < tl.lanes.size(); ++li) {
        const Lane& lane = tl.lanes[li];
        const float laneTop = lanesTop + static_cast<float>(li) * laneH;
        const float innerTop = laneTop + kLanePad;
        const float innerBottom = laneTop + laneH - kLanePad;
        if (laneTop > bodyBottom || laneTop + laneH < bodyTop) {
            continue;
        }
        const LaneKind kind = host.laneKind(lane.target);
        const bool toggle = kind == LaneKind::Toggle;
        const LaneStatus status = on ? runner.laneStatus(lane.target) : LaneStatus::Idle;
        const bool selectedLane = static_cast<int>(li) == view.selectLane;
        ImVec4 base = ImVec4(0.55f, 0.78f, 1.0f, 1.0f);
        if (lane.muted || kind == LaneKind::Refused) {
            base = ImVec4(0.55f, 0.55f, 0.55f, 1.0f);
        } else if (status == LaneStatus::Overridden) {
            base = kWarn;
        }
        const ImU32 curve = withAlpha(base, lane.muted ? 0.5f : 0.95f);
        if (selectedLane) {
            draw->AddRect(ImVec2(geo.x0, laneTop + 1.0f), ImVec2(geo.x1, laneTop + laneH - 1.0f), withAlpha(ui::kAccent, 0.35f));
        }
        if (!lane.keys.empty()) {
            std::vector<ImVec2> points;
            points.emplace_back(geo.x0, innerBottom);
            for (float x = geo.x0; x <= geo.x1 + 2.0f; x += 2.0f) {
                const float value = evaluateKeys(lane.keys, geo.toTime(x), toggle);
                points.emplace_back(x, innerBottom - value * (innerBottom - innerTop));
            }
            points.emplace_back(geo.x1 + 2.0f, innerBottom);
            for (size_t p = 1; p + 2 < points.size(); ++p) {
                draw->AddQuadFilled(ImVec2(points[p].x, innerBottom), points[p], points[p + 1], ImVec2(points[p + 1].x, innerBottom), withAlpha(base, 0.08f));
            }
            draw->AddPolyline(points.data() + 1, static_cast<int>(points.size()) - 2, curve, ImDrawFlags_None, 2.0f);
        } else {
            draw->AddText(ImVec2(geo.x0 + 8.0f, laneTop + laneH * 0.5f - ImGui::GetFontSize() * 0.5f), dimColor, tr("Double click to add a keyframe"));
        }
        for (size_t ki = 0; ki < lane.keys.size(); ++ki) {
            const Keyframe& key = lane.keys[ki];
            const float x = geo.toX(key.seconds);
            if (x < geo.x0 - 12.0f || x > geo.x1 + 12.0f) {
                continue;
            }
            const float y = innerBottom - key.value * (innerBottom - innerTop);
            const bool selected = selectedLane && static_cast<int>(ki) == view.selectKey;
            const ImU32 fill = selected ? IM_COL32(255, 255, 255, 255) : curve;
            if (key.shape == KeyShape::Hold) {
                draw->AddRectFilled(ImVec2(x - 5.0f, y - 5.0f), ImVec2(x + 5.0f, y + 5.0f), fill);
            } else if (key.shape == KeyShape::Smooth) {
                draw->AddCircleFilled(ImVec2(x, y), 5.5f, fill);
            } else {
                draw->AddQuadFilled(ImVec2(x, y - 6.0f), ImVec2(x + 6.0f, y), ImVec2(x, y + 6.0f), ImVec2(x - 6.0f, y), fill);
            }
        }
    }
    const float endX = geo.toX(showLength);
    if (endX < geo.x1) {
        draw->AddRectFilled(ImVec2(std::max(endX, geo.x0), bodyTop), ImVec2(geo.x1, bodyBottom), IM_COL32(0, 0, 0, 110));
        draw->AddLine(ImVec2(endX, bodyTop), ImVec2(endX, bodyBottom), withAlpha(ui::kAccent, 0.35f));
    }
    draw->PopClipRect();

    if (view.snapLine >= 0.0) {
        const float x = geo.toX(view.snapLine);
        if (x >= geo.x0 && x <= geo.x1) {
            draw->AddLine(ImVec2(x, bodyTop), ImVec2(x, bodyBottom), accent);
            draw->AddTriangleFilled(ImVec2(x - 5.0f, bodyTop), ImVec2(x + 5.0f, bodyTop), ImVec2(x, bodyTop + 6.0f), accent);
            draw->AddTriangleFilled(ImVec2(x - 5.0f, bodyBottom), ImVec2(x + 5.0f, bodyBottom), ImVec2(x, bodyBottom - 6.0f), accent);
        }
    }
    {
        const float px = geo.toX(position);
        if (px >= geo.x0 - 8.0f && px <= geo.x1 + 8.0f) {
            draw->PushClipRect(ImVec2(geo.x0 - 8.0f, top), ImVec2(geo.x1 + 8.0f, bodyBottom), true);
            draw->AddLine(ImVec2(px, bodyTop), ImVec2(px, bodyBottom), accent, 1.5f);
            const ImVec2 head[5] = {ImVec2(px - 7.0f, top + rulerH * 0.42f), ImVec2(px + 7.0f, top + rulerH * 0.42f), ImVec2(px + 7.0f, top + rulerH * 0.72f), ImVec2(px, bodyTop), ImVec2(px - 7.0f, top + rulerH * 0.72f)};
            draw->AddConvexPolyFilled(head, 5, accent);
            draw->PopClipRect();
        }
    }

    draw->PushClipRect(headsMin, headsMax, true);
    draw->AddRectFilled(ImVec2(origin.x, cueTop), ImVec2(geo.x0, tracksTop), IM_COL32(34, 34, 38, 255));
    draw->AddText(ImVec2(origin.x + 10.0f, cueTop + (cueH - ImGui::GetFontSize()) * 0.5f), dimColor, tr("Cues"));
    draw->AddLine(ImVec2(origin.x, tracksTop), ImVec2(geo.x0, tracksTop), deep);
    draw->PopClipRect();

    int headAction = -1;
    int headTrack = -1;
    for (size_t ti = 0; ti < tl.tracks.size(); ++ti) {
        TimelineTrack& track = tl.tracks[ti];
        const float y = tracksTop + static_cast<float>(ti) * kTrackHeight;
        if (y > bodyBottom || y + kTrackHeight < bodyTop) {
            continue;
        }
        const ImVec2 h0(origin.x, y);
        const ImVec2 h1(geo.x0, y + kTrackHeight);
        draw->PushClipRect(headsMin, headsMax, true);
        draw->AddRectFilled(h0, h1, IM_COL32(34, 34, 38, 255));
        draw->AddRectFilled(ImVec2(h0.x, h0.y + 1.0f), ImVec2(h0.x + 3.0f, h1.y - 1.0f), scaled(track.color, 1.0f));
        draw->AddLine(ImVec2(h0.x, h1.y), h1, deep);
        const bool target = static_cast<int>(ti) == view.targetTrack;
        int number = 1;
        for (size_t other = 0; other < ti; ++other) {
            number += tl.tracks[other].kind == track.kind ? 1 : 0;
        }
        const std::string badge = std::string(trackBadge(track.kind)) + std::to_string(number);
        const float cy = (h0.y + h1.y) * 0.5f;
        const ImVec2 bd0(h0.x + 10.0f, cy - 11.0f);
        const ImVec2 bd1(bd0.x + std::max(30.0f, ImGui::CalcTextSize(badge.c_str()).x + 10.0f), cy + 11.0f);
        draw->AddRectFilled(bd0, bd1, target ? scaled(track.color, 1.0f) : IM_COL32(52, 52, 58, 255), 3.0f);
        const ImVec2 badgeSize = ImGui::CalcTextSize(badge.c_str());
        draw->AddText(ImVec2((bd0.x + bd1.x - badgeSize.x) * 0.5f, cy - badgeSize.y * 0.5f), target ? IM_COL32(255, 255, 255, 255) : textColor, badge.c_str());
        const ImVec2 eye(bd1.x + 16.0f, cy);
        const ImVec2 lock(eye.x + 22.0f, cy);
        ui::drawIcon(draw, track.muted ? ui::Icon::EyeClosed : ui::Icon::Eye, eye, 16.0f, track.muted ? dimColor : textColor);
        ui::drawIcon(draw, track.locked ? ui::Icon::Lock : ui::Icon::Unlock, lock, 16.0f, track.locked ? ImGui::GetColorU32(kWarn) : dimColor);
        const float nameX = lock.x + 16.0f;
        const bool renaming = view.renameTrack == static_cast<int>(ti);
        const std::string title = track.name.empty() ? std::string(trackKindLabel(track.kind)) + " " + std::to_string(number) : track.name;
        draw->PushClipRect(ImVec2(nameX, h0.y), ImVec2(h1.x - 22.0f, h1.y), true);
        if (!renaming) {
            draw->AddText(ImVec2(nameX, cy - ImGui::GetFontSize() - 1.0f), ImGui::GetColorU32(ImGuiCol_Text), title.c_str());
        }
        const std::string sub = trackSubtitle(track);
        draw->AddText(ImGui::GetFont(), ImGui::GetFontSize() * 0.85f, ImVec2(nameX, cy + 2.0f), dimColor, sub.c_str());
        draw->PopClipRect();
        const bool overHead = mouse.x >= h0.x && mouse.x < h1.x && mouse.y >= std::max(h0.y, bodyTop) && mouse.y < std::min(h1.y, bodyBottom) && ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows);
        const ImVec2 xc(h1.x - 12.0f, cy);
        if (overHead) {
            draw->AddLine(ImVec2(xc.x - 4.0f, xc.y - 4.0f), ImVec2(xc.x + 4.0f, xc.y + 4.0f), dimColor, 1.3f);
            draw->AddLine(ImVec2(xc.x - 4.0f, xc.y + 4.0f), ImVec2(xc.x + 4.0f, xc.y - 4.0f), dimColor, 1.3f);
        }
        draw->PopClipRect();
        if (overHead && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && view.renameTrack < 0) {
            headTrack = static_cast<int>(ti);
            if (std::fabs(mouse.x - eye.x) < 10.0f && std::fabs(mouse.y - eye.y) < 10.0f) {
                headAction = 1;
            } else if (std::fabs(mouse.x - lock.x) < 10.0f && std::fabs(mouse.y - lock.y) < 10.0f) {
                headAction = 2;
            } else if (std::fabs(mouse.x - xc.x) < 9.0f && std::fabs(mouse.y - xc.y) < 9.0f) {
                headAction = 3;
            } else if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && mouse.x >= nameX) {
                headAction = 4;
            } else {
                headAction = 0;
            }
        } else if (overHead && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
            view.menuTrack = static_cast<int>(ti);
            view.targetTrack = static_cast<int>(ti);
            utf::copyTo(view.blockName, track.name);
            ImGui::OpenPopup("##tlTrackMenu");
        }
        if (renaming) {
            ImGui::SetCursorScreenPos(ImVec2(nameX, cy - ImGui::GetFrameHeight() - 1.0f));
            ImGui::SetNextItemWidth(std::max(40.0f, h1.x - 24.0f - nameX));
            if (view.renameFocus) {
                ImGui::SetKeyboardFocusHere();
                view.renameFocus = false;
            }
            const bool done = ImGui::InputText("##tlRename", view.renameText, sizeof(view.renameText), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
            if (done || ImGui::IsItemDeactivated()) {
                if (!ImGui::IsKeyPressed(ImGuiKey_Escape)) {
                    timelineBeginEdit();
                    track.name = view.renameText;
                    timelineEndEdit();
                }
                view.renameTrack = -1;
            }
        }
    }
    if (headTrack >= 0 && headTrack < static_cast<int>(tl.tracks.size())) {
        TimelineTrack& track = tl.tracks[static_cast<size_t>(headTrack)];
        switch (headAction) {
        case 1:
            timelineBeginEdit();
            track.muted = !track.muted;
            timelineEndEdit();
            break;
        case 2:
            timelineBeginEdit();
            track.locked = !track.locked;
            timelineEndEdit();
            break;
        case 3:
            timelineBeginEdit();
            removeTrack(tl, static_cast<size_t>(headTrack));
            timelineEndEdit();
            view.picked.clear();
            view.selectTrack = -1;
            view.selectBlock = -1;
            break;
        case 4:
            view.renameTrack = headTrack;
            view.renameFocus = true;
            utf::copyTo(view.renameText, track.name);
            break;
        default:
            view.targetTrack = headTrack;
            view.selectLane = -1;
            view.selectKey = -1;
            view.selectCue = -1;
            timelineClearSelection();
            break;
        }
    }
    if (ImGui::BeginPopup("##tlTrackMenu")) {
        if (view.menuTrack >= 0 && view.menuTrack < static_cast<int>(tl.tracks.size())) {
            const size_t ti = static_cast<size_t>(view.menuTrack);
            TimelineTrack& track = tl.tracks[ti];
            ImGui::SetNextItemWidth(180.0f);
            if (ImGui::InputTextWithHint("##trackname", tr("Track name"), view.blockName, sizeof(view.blockName)) || ImGui::IsItemDeactivatedAfterEdit()) {
                timelineBeginEdit();
                track.name = view.blockName;
                timelineEndEdit();
            }
            if (track.kind != TrackKind::Column) {
                int target = track.target;
                ImGui::SetNextItemWidth(180.0f);
                if (ImGui::SliderInt(track.kind == TrackKind::Effect ? tr("Layer (0 = master)") : tr("Layer"), &target, track.kind == TrackKind::Effect ? 0 : 1, kLayerCount)) {
                    timelineBeginEdit();
                    track.target = target;
                    timelineEndEdit();
                }
            }
            ImGui::TextDisabled("%s", tr("Track colour"));
            const std::vector<TimelineLabel>& labels = timelineLabels();
            for (size_t c = 0; c < labels.size(); ++c) {
                ImGui::PushID(static_cast<int>(c));
                if (c % 8 != 0) {
                    ImGui::SameLine(0.0f, 3.0f);
                }
                const std::array<float, 3>& rgb = labels[c].color;
                if (ImGui::ColorButton("##trackswatch", ImVec4(rgb[0], rgb[1], rgb[2], 1.0f), ImGuiColorEditFlags_NoTooltip, ImVec2(18.0f, 18.0f))) {
                    timelineBeginEdit();
                    track.color = rgb;
                    timelineEndEdit();
                }
                ImGui::SetItemTooltip("%s", tr(labels[c].name));
                ImGui::PopID();
            }
            if (ImGui::MenuItem(tr("Give all blocks the track colour"), nullptr, false, !track.blocks.empty())) {
                timelineBeginEdit();
                for (TimelineBlock& block : track.blocks) {
                    block.color = track.color;
                }
                timelineEndEdit();
            }
            ImGui::Separator();
            if (ImGui::MenuItem(tr("Add a block at the playhead"))) {
                view.pickTrack = static_cast<int>(ti);
                view.pickSeconds = roundMillis(timelinePosition());
                view.blockFilter[0] = '\0';
                view.openBlockPick = true;
            }
            if (ImGui::MenuItem(tr("Select all blocks of this track"), nullptr, false, !track.blocks.empty())) {
                view.picked.clear();
                for (const TimelineBlock& block : track.blocks) {
                    view.picked.push_back(BlockRef{ti, block.id});
                }
            }
            if (ImGui::MenuItem(tr("Move the track up"), nullptr, false, ti > 0)) {
                timelineBeginEdit();
                moveTrack(tl, ti, ti - 1);
                timelineEndEdit();
                view.picked.clear();
                view.targetTrack = static_cast<int>(ti) - 1;
            }
            if (ImGui::MenuItem(tr("Move the track down"), nullptr, false, ti + 1 < tl.tracks.size())) {
                timelineBeginEdit();
                moveTrack(tl, ti, ti + 1);
                timelineEndEdit();
                view.picked.clear();
                view.targetTrack = static_cast<int>(ti) + 1;
            }
            if (ImGui::MenuItem(tr("Duplicate the track"), nullptr, false, tl.tracks.size() < kMaxTimelineTracks)) {
                timelineBeginEdit();
                TimelineTrack copy = track;
                tl.tracks.push_back(copy);
                TimelineTrack& added = tl.tracks.back();
                added.blocks.clear();
                for (TimelineBlock block : copy.blocks) {
                    block.id = 0;
                    placeBlock(tl, tl.tracks.size() - 1, block);
                }
                timelineEndEdit();
            }
            ImGui::Separator();
            if (ImGui::MenuItem(tr("Delete track"))) {
                timelineBeginEdit();
                removeTrack(tl, ti);
                timelineEndEdit();
                view.picked.clear();
                view.selectTrack = -1;
                view.selectBlock = -1;
            }
        }
        ImGui::EndPopup();
    }

    if (addTop + addH > bodyTop && addTop < bodyBottom) {
        draw->PushClipRect(headsMin, headsMax, true);
        const ImVec2 a0(origin.x + 8.0f, addTop + 6.0f);
        const ImVec2 a1(geo.x0 - 8.0f, addTop + addH - 6.0f);
        const bool hover = mouse.x >= a0.x && mouse.x <= a1.x && mouse.y >= a0.y && mouse.y <= a1.y && mouse.y >= bodyTop && mouse.y < bodyBottom && ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows);
        draw->AddRectFilled(a0, a1, ImGui::GetColorU32(hover ? ImGuiCol_ButtonHovered : ImGuiCol_Button), 3.0f);
        draw->AddRect(a0, a1, lineColor, 3.0f);
        const char* addText = tr("+ Add track");
        const ImVec2 ts = ImGui::CalcTextSize(addText);
        draw->AddText(ImVec2((a0.x + a1.x - ts.x) * 0.5f, (a0.y + a1.y - ts.y) * 0.5f), textColor, addText);
        draw->PopClipRect();
        if (hover && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && tl.tracks.size() < kMaxTimelineTracks) {
            ImGui::OpenPopup("##tlAddTrackRow");
        }
    }
    if (ImGui::BeginPopup("##tlAddTrackRow")) {
        const int layer = std::clamp(selectedLayer_ + 1, 1, kLayerCount);
        const std::pair<const char*, TrackKind> kinds[] = {{tr("Clip track"), TrackKind::Clip}, {tr("Sound track"), TrackKind::Audio}, {tr("Effect track"), TrackKind::Effect}, {tr("Column track"), TrackKind::Column}};
        for (const auto& kind : kinds) {
            if (ImGui::MenuItem(kind.first)) {
                timelineBeginEdit();
                view.targetTrack = addTrack(tl, kind.second, std::string(), kind.second == TrackKind::Effect ? 0 : (kind.second == TrackKind::Audio ? kLayerCount : layer));
                timelineEndEdit();
            }
        }
        ImGui::EndPopup();
    }

    for (size_t li = 0; li < tl.lanes.size(); ++li) {
        const Lane& lane = tl.lanes[li];
        const float laneTop = lanesTop + static_cast<float>(li) * laneH;
        if (laneTop + laneH < bodyTop || laneTop > bodyBottom) {
            continue;
        }
        const LaneKind kind = host.laneKind(lane.target);
        const LaneStatus status = on ? runner.laneStatus(lane.target) : LaneStatus::Idle;
        draw->PushClipRect(headsMin, headsMax, true);
        draw->AddRectFilled(ImVec2(origin.x, laneTop), ImVec2(geo.x0, laneTop + laneH), IM_COL32(30, 30, 34, 255));
        draw->AddRectFilled(ImVec2(origin.x, laneTop + 1.0f), ImVec2(origin.x + 3.0f, laneTop + laneH - 1.0f), IM_COL32(140, 200, 255, 255));
        draw->AddLine(ImVec2(origin.x, laneTop + laneH), ImVec2(geo.x0, laneTop + laneH), deep);
        draw->PopClipRect();
        ImGui::PushClipRect(headsMin, headsMax, true);
        ImGui::SetCursorScreenPos(ImVec2(origin.x + 8.0f, laneTop + 4.0f));
        ImGui::PushID(static_cast<int>(li));
        bool muted = lane.muted;
        if (ImGui::Checkbox("##mute", &muted)) {
            timelineBeginEdit();
            tl.lanes[li].muted = muted;
            timelineEndEdit();
        }
        ImGui::SetItemTooltip("%s", tr("Mute this lane"));
        ImGui::SameLine();
        const std::string label = targetLabelById(lane.target);
        const float nameWidth = headW - 70.0f;
        ImGui::AlignTextToFramePadding();
        if (ImGui::Selectable(label.c_str(), static_cast<int>(li) == view.selectLane, ImGuiSelectableFlags_None, ImVec2(nameWidth, 0.0f))) {
            view.selectLane = static_cast<int>(li);
            view.selectKey = -1;
            view.selectCue = -1;
            timelineClearSelection();
        }
        ImGui::SetItemTooltip("%s", lane.target.c_str());
        ImGui::SetCursorScreenPos(ImVec2(geo.x0 - 26.0f, laneTop + 4.0f));
        bool removed = false;
        if (ImGui::SmallButton("x")) {
            timelineBeginEdit();
            removeLane(tl, li);
            timelineEndEdit();
            view.selectLane = -1;
            view.selectKey = -1;
            removed = true;
        }
        ImGui::SetItemTooltip("%s", tr("Remove this lane"));
        if (!removed) {
            ImGui::SetCursorScreenPos(ImVec2(origin.x + 10.0f, laneTop + laneH - ImGui::GetFrameHeight() - 2.0f));
            const char* text = nullptr;
            ImVec4 color = ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled);
            if (kind == LaneKind::Refused) {
                text = tr("Not available");
                color = kBad;
            } else if (lane.muted) {
                text = tr("Muted");
            } else if (!on) {
                text = kind == LaneKind::Toggle ? tr("On / off") : tr("Value");
            } else if (status == LaneStatus::Overridden) {
                text = tr("Moved by hand");
                color = kWarn;
            } else if (status == LaneStatus::Following) {
                text = tr("Following");
                color = kGood;
            } else {
                text = tr("Waiting");
            }
            ImGui::AlignTextToFramePadding();
            ImGui::TextColored(color, "%s", text);
            if (on && status == LaneStatus::Overridden) {
                ImGui::SameLine();
                if (ImGui::SmallButton(tr("Release"))) {
                    runner.release(lane.target);
                }
            }
        }
        ImGui::PopID();
        ImGui::PopClipRect();
        if (removed) {
            break;
        }
    }

    {
        const ImVec2 bar0(geo.x0, bodyBottom + 5.0f);
        const ImVec2 bar1(geo.x1 - 8.0f, bodyBottom + barH - 5.0f);
        draw->AddRectFilled(ImVec2(origin.x, bodyBottom), ImVec2(geo.x1, top + height), IM_COL32(26, 26, 30, 255));
        draw->AddRectFilled(bar0, bar1, IM_COL32(36, 36, 40, 255), 6.0f);
        const double total = std::max(showLength, position + 1.0);
        const float fracW = static_cast<float>(std::min(1.0, visible / total));
        const float fracX = static_cast<float>(std::clamp(view.viewStart / total, 0.0, 1.0));
        const float barW = bar1.x - bar0.x;
        const ImVec2 t0(bar0.x + fracX * barW, bar0.y);
        const ImVec2 t1(std::min(bar1.x, t0.x + std::max(24.0f, fracW * barW)), bar1.y);
        ImGui::SetCursorScreenPos(bar0);
        ImGui::InvisibleButton("##tlHBar", ImVec2(std::max(1.0f, barW), std::max(1.0f, bar1.y - bar0.y)));
        const bool barActive = ImGui::IsItemActive();
        const bool barHover = ImGui::IsItemHovered();
        draw->AddRectFilled(t0, t1, barActive || barHover ? IM_COL32(120, 120, 130, 255) : IM_COL32(70, 70, 78, 255), 6.0f);
        draw->AddCircleFilled(ImVec2(t0.x + 5.0f, (t0.y + t1.y) * 0.5f), 2.5f, IM_COL32(150, 150, 160, 255));
        draw->AddCircleFilled(ImVec2(t1.x - 5.0f, (t0.y + t1.y) * 0.5f), 2.5f, IM_COL32(150, 150, 160, 255));
        if (barActive && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0.0f)) {
            view.viewStart = std::max(0.0, view.viewStart + static_cast<double>(io.MouseDelta.x / barW) * total);
        } else if (ImGui::IsItemClicked()) {
            view.viewStart = std::max(0.0, static_cast<double>((mouse.x - bar0.x) / barW) * total - visible * 0.5);
        }
        char lengthText[96];
        std::snprintf(lengthText, sizeof(lengthText), tr("Show length %s"), clockText(showLength).c_str());
        draw->AddText(ImVec2(origin.x + 10.0f, bodyBottom + (barH - ImGui::GetFontSize()) * 0.5f), dimColor, lengthText);
    }
    draw->AddLine(ImVec2(geo.x0, top), ImVec2(geo.x0, bodyBottom), deep);

    ImGui::SetCursorScreenPos(ImVec2(geo.x0, top));
    ImGui::InvisibleButton("##tlArea", ImVec2(std::max(1.0f, areaWidth), std::max(1.0f, bodyBottom - top)), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle);
    const bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) && mouse.y < bodyBottom;
    const bool areaActive = ImGui::IsItemActive();
    const bool areaActivated = ImGui::IsItemActivated();
    const bool areaDeactivated = ImGui::IsItemDeactivated();

    struct Hit {
        int region = 0;
        int lane = -1;
        int key = -1;
        int cue = -1;
        double seconds = 0.0;
        float value = 0.0f;
        int track = -1;
        int block = -1;
        int edge = 0;
    };
    auto probe = [&](const ImVec2& at) {
        Hit hit;
        hit.seconds = clampSeconds(geo.toTime(at.x));
        if (at.y < bodyTop) {
            hit.region = 1;
            return hit;
        }
        if (at.y < tracksTop) {
            hit.region = 2;
            float best = kHitRadius;
            for (size_t i = 0; i < cues.size(); ++i) {
                const float distance = std::fabs(geo.toX(cues[i].seconds) - at.x);
                if (distance <= best) {
                    best = distance;
                    hit.cue = static_cast<int>(i);
                }
            }
            return hit;
        }
        if (at.y < addTop) {
            hit.region = 4;
            hit.track = std::clamp(static_cast<int>((at.y - tracksTop) / kTrackHeight), 0, std::max(0, static_cast<int>(tl.tracks.size()) - 1));
            for (auto it = hits.rbegin(); it != hits.rend(); ++it) {
                if (static_cast<int>(it->track) == hit.track && at.x >= it->a.x - 1.0f && at.x <= it->b.x + 1.0f && at.y >= it->a.y && at.y <= it->b.y) {
                    hit.block = static_cast<int>(it->block);
                    const float w = it->b.x - it->a.x;
                    const TimelineBlock& block = tl.tracks[it->track].blocks[it->block];
                    const float fw0 = static_cast<float>(block.fadeIn * geo.pps);
                    const float fw1 = static_cast<float>(block.fadeOut * geo.pps);
                    const float stripY = it->a.y + std::min(stripH, (it->b.y - it->a.y) * 0.5f);
                    const ImVec2 hin(it->a.x + std::clamp(fw0, 5.0f, std::max(5.0f, w - 6.0f)), stripY);
                    const ImVec2 hout(it->b.x - std::clamp(fw1, 5.0f, std::max(5.0f, w - 6.0f)), stripY);
                    const bool fades = tl.tracks[it->track].kind != TrackKind::Column && w > 34.0f;
                    if (fades && std::fabs(at.x - hin.x) < kFadeHandle && std::fabs(at.y - hin.y) < kFadeHandle) {
                        hit.edge = 3;
                    } else if (fades && std::fabs(at.x - hout.x) < kFadeHandle && std::fabs(at.y - hout.y) < kFadeHandle) {
                        hit.edge = 4;
                    } else if (at.x - it->a.x < kEdgeGrab && w > 16.0f) {
                        hit.edge = 1;
                    } else if (it->b.x - at.x < kEdgeGrab && w > 16.0f) {
                        hit.edge = 2;
                    }
                    break;
                }
            }
            if (tl.tracks.empty()) {
                hit.region = 5;
            }
            return hit;
        }
        if (at.y < lanesTop) {
            hit.region = 5;
            return hit;
        }
        const int row = static_cast<int>((at.y - lanesTop) / laneH);
        if (row < 0 || row >= static_cast<int>(tl.lanes.size())) {
            hit.region = 0;
            return hit;
        }
        hit.region = 3;
        hit.lane = row;
        const float laneTop = lanesTop + static_cast<float>(row) * laneH;
        const float innerTop = laneTop + kLanePad;
        const float innerBottom = laneTop + laneH - kLanePad;
        hit.value = std::clamp((innerBottom - at.y) / (innerBottom - innerTop), 0.0f, 1.0f);
        float best = kHitRadius * kHitRadius;
        const Lane& lane = tl.lanes[static_cast<size_t>(row)];
        for (size_t k = 0; k < lane.keys.size(); ++k) {
            const float x = geo.toX(lane.keys[k].seconds);
            const float y = innerBottom - lane.keys[k].value * (innerBottom - innerTop);
            const float distance = (x - at.x) * (x - at.x) + (y - at.y) * (y - at.y);
            if (distance <= best) {
                best = distance;
                hit.key = static_cast<int>(k);
            }
        }
        return hit;
    };

    const bool overHeads = mouse.x >= origin.x && mouse.x < geo.x0 && mouse.y >= bodyTop && mouse.y < bodyBottom && ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows);
    if ((hovered || overHeads) && !io.WantTextInput) {
        if (io.KeyCtrl && io.MouseWheel != 0.0f && hovered) {
            const double anchorTime = geo.toTime(mouse.x);
            const float factor = std::pow(1.18f, io.MouseWheel);
            view.pixelsPerSecond = std::clamp(view.pixelsPerSecond * factor, kMinPixelsPerSecond, kMaxPixelsPerSecond);
            view.viewStart = std::clamp(anchorTime - static_cast<double>(mouse.x - geo.x0) / view.pixelsPerSecond, 0.0, kMaxTimelineSeconds);
        } else if ((io.KeyShift || overHeads) && io.MouseWheel != 0.0f) {
            view.vscroll -= io.MouseWheel * 48.0f;
        } else if (io.MouseWheel != 0.0f) {
            view.viewStart = std::clamp(view.viewStart - static_cast<double>(io.MouseWheel) * 90.0 / view.pixelsPerSecond, 0.0, kMaxTimelineSeconds);
        }
        if (io.MouseWheelH != 0.0f) {
            view.viewStart = std::clamp(view.viewStart - static_cast<double>(io.MouseWheelH) * 90.0 / view.pixelsPerSecond, 0.0, kMaxTimelineSeconds);
        }
    }

    const bool draggingBlock = view.drag == TimelineDrag::BlockMove || view.drag == TimelineDrag::BlockLeft || view.drag == TimelineDrag::BlockRight || view.drag == TimelineDrag::FadeIn || view.drag == TimelineDrag::FadeOut;
    std::vector<std::uint32_t> movingIds;
    if (draggingBlock) {
        for (const BlockRef& ref : view.picked) {
            movingIds.push_back(ref.id);
        }
        std::sort(movingIds.begin(), movingIds.end());
    }
    const bool snapping = io.KeyAlt != view.snapping;
    const auto snapMark = [&](double t, double& mark) {
        std::vector<double>& marks = view.snapMarks;
        marks.assign({position, 0.0, showLength});
        if (tl.loop.end > tl.loop.start && view.drag != TimelineDrag::Loop) {
            marks.push_back(tl.loop.start);
            marks.push_back(tl.loop.end);
        }
        for (size_t i = 0; i < cues.size(); ++i) {
            if (view.drag != TimelineDrag::Cue || static_cast<int>(i) != view.selectCue) {
                marks.push_back(cues[i].seconds);
            }
        }
        for (const TimelineTrack& other : tl.tracks) {
            for (const TimelineBlock& b : other.blocks) {
                if (std::binary_search(movingIds.begin(), movingIds.end(), b.id)) {
                    continue;
                }
                marks.push_back(b.start);
                marks.push_back(b.end());
            }
        }
        double reach = 8.0 / geo.pps;
        bool found = false;
        for (double m : marks) {
            const double d = std::fabs(m - t);
            if (d < reach) {
                reach = d;
                mark = m;
                found = true;
            }
        }
        return found;
    };
    const auto snapTime = [&](double t, double* edge) {
        if (edge != nullptr) {
            *edge = -1.0;
        }
        if (!snapping) {
            return t;
        }
        double mark = 0.0;
        if (snapMark(t, mark)) {
            if (edge != nullptr) {
                *edge = mark;
            }
            return mark;
        }
        return snapToGrid(tl.grid, t, geo.pps);
    };
    const auto snapFade = [&](double t, double from) {
        double mark = 0.0;
        if (snapping && snapMark(t, mark)) {
            view.snapLine = mark;
            return std::fabs(mark - from);
        }
        if (snapping && tl.grid.musical()) {
            return std::fabs(snapToGrid(tl.grid, t, geo.pps) - from);
        }
        return std::round(std::fabs(t - from) * (snapping ? 10.0 : 100.0)) / (snapping ? 10.0 : 100.0);
    };

    if (areaActivated) {
        const Hit hit = probe(mouse);
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Middle)) {
            view.drag = TimelineDrag::Pan;
            view.dragMouseStart = mouse.x;
            view.dragMouseStartY = mouse.y;
            view.dragViewStart = view.viewStart;
            view.dragScrollStart = view.vscroll;
        } else if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            const bool doubleClick = ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
            const bool additive = io.KeyShift || io.KeyCtrl;
            if (hit.region == 1) {
                if (io.KeyShift) {
                    view.drag = TimelineDrag::Loop;
                    view.dragAnchor = clampSeconds(roundMillis(snapTime(hit.seconds, nullptr)));
                    timelineBeginEdit();
                    setLoop(tl, true, view.dragAnchor, view.dragAnchor);
                } else {
                    view.drag = TimelineDrag::Scrub;
                    timelineSeek(hit.seconds);
                }
            } else if (hit.region == 2) {
                view.selectLane = -1;
                view.selectKey = -1;
                timelineClearSelection();
                if (hit.cue >= 0) {
                    view.selectCue = hit.cue;
                    view.drag = TimelineDrag::Cue;
                    view.dragAnchor = cues[static_cast<size_t>(hit.cue)].seconds - hit.seconds;
                    timelineBeginEdit();
                } else {
                    view.selectCue = -1;
                    if (doubleClick && cues.size() < kMaxCues) {
                        view.pickMode = 1;
                        view.pickSeconds = clampSeconds(roundMillis(snapTime(hit.seconds, nullptr)));
                        view.filter[0] = '\0';
                        view.openPick = true;
                    }
                }
            } else if (hit.region == 4 && hit.track >= 0 && hit.track < static_cast<int>(tl.tracks.size())) {
                view.selectLane = -1;
                view.selectKey = -1;
                view.selectCue = -1;
                const size_t ti = static_cast<size_t>(hit.track);
                const TimelineTrack& track = tl.tracks[ti];
                view.targetTrack = hit.track;
                if (hit.block >= 0) {
                    const TimelineBlock& block = track.blocks[static_cast<size_t>(hit.block)];
                    const bool already = picked(view, ti, block.id);
                    if (!already) {
                        if (additive) {
                            view.picked.push_back(BlockRef{ti, block.id});
                        } else {
                            view.picked.clear();
                            view.picked.push_back(BlockRef{ti, block.id});
                        }
                    } else if (additive && !doubleClick) {
                        view.picked.erase(std::remove(view.picked.begin(), view.picked.end(), BlockRef{ti, block.id}), view.picked.end());
                        view.dragAnchor = -1.0;
                    }
                    view.selectTrack = hit.track;
                    view.selectBlock = hit.block;
                    if (doubleClick) {
                        view.menuTrack = hit.track;
                        view.menuBlock = hit.block;
                        utf::copyTo(view.blockName, block.label);
                        ImGui::OpenPopup("##tlBlockMenu");
                    } else if (!track.locked && picked(view, ti, block.id)) {
                        view.drag = hit.edge == 1 ? TimelineDrag::BlockLeft : (hit.edge == 2 ? TimelineDrag::BlockRight : (hit.edge == 3 ? TimelineDrag::FadeIn : (hit.edge == 4 ? TimelineDrag::FadeOut : TimelineDrag::BlockMove)));
                        view.blockGrab = hit.seconds - block.start;
                        view.blockStart = block.start;
                        view.blockLength = block.length;
                        view.blockOffset = block.offset;
                        view.groupTrack = hit.track;
                        view.groupFrom.clear();
                        if (view.drag == TimelineDrag::BlockMove) {
                            for (const BlockRef& ref : view.picked) {
                                if (ref.track < tl.tracks.size() && !tl.tracks[ref.track].locked) {
                                    if (const TimelineBlock* b = blockOf(tl, ref)) {
                                        view.groupFrom.push_back(GroupMove{ref, b->start, 0});
                                    }
                                }
                            }
                            view.picked.clear();
                            for (const GroupMove& move : view.groupFrom) {
                                view.picked.push_back(move.ref);
                            }
                        } else {
                            view.picked.clear();
                            view.picked.push_back(BlockRef{ti, block.id});
                        }
                        timelineBeginEdit();
                    }
                } else if (doubleClick && !track.locked) {
                    view.pickTrack = hit.track;
                    view.pickSeconds = clampSeconds(roundMillis(snapTime(hit.seconds, nullptr)));
                    view.blockFilter[0] = '\0';
                    view.openBlockPick = true;
                } else {
                    if (!additive) {
                        timelineClearSelection();
                    }
                    view.drag = TimelineDrag::Marquee;
                    view.marqueeFrom = mouse;
                    view.marqueeBase = view.picked;
                    view.dragMouseStart = mouse.x;
                    view.dragMouseStartY = mouse.y;
                }
            } else if (hit.region == 3) {
                view.selectLane = hit.lane;
                view.selectCue = -1;
                timelineClearSelection();
                Lane& lane = tl.lanes[static_cast<size_t>(hit.lane)];
                if (hit.key >= 0) {
                    view.selectKey = hit.key;
                    view.drag = TimelineDrag::Key;
                    view.dragAnchor = lane.keys[static_cast<size_t>(hit.key)].seconds - hit.seconds;
                    timelineBeginEdit();
                } else {
                    view.selectKey = -1;
                    if (doubleClick && host.laneKind(lane.target) != LaneKind::Refused) {
                        Keyframe key;
                        key.seconds = clampSeconds(roundMillis(snapTime(hit.seconds, nullptr)));
                        key.value = host.laneKind(lane.target) == LaneKind::Toggle ? (hit.value >= 0.5f ? 1.0f : 0.0f) : hit.value;
                        key.shape = KeyShape::Linear;
                        timelineBeginEdit();
                        view.selectKey = insertKey(tl, static_cast<size_t>(hit.lane), key);
                        timelineEndEdit();
                    }
                }
            } else {
                view.selectLane = -1;
                view.selectKey = -1;
                view.selectCue = -1;
                timelineClearSelection();
                if (hit.region == 5 || hit.region == 0) {
                    timelineSeek(hit.seconds);
                }
            }
        }
    }

    view.snapLine = -1.0;
    if (areaActive) {
        const double now = clampSeconds(geo.toTime(mouse.x));
        switch (view.drag) {
        case TimelineDrag::Scrub:
            timelineSeek(now);
            break;
        case TimelineDrag::Loop: {
            const double at = clampSeconds(roundMillis(snapTime(now, &view.snapLine)));
            setLoop(tl, true, std::min(view.dragAnchor, at), std::max(view.dragAnchor, at));
            break;
        }
        case TimelineDrag::Key:
            if (view.selectLane >= 0 && view.selectLane < static_cast<int>(tl.lanes.size()) && view.selectKey >= 0 && view.selectKey < static_cast<int>(tl.lanes[static_cast<size_t>(view.selectLane)].keys.size())) {
                const size_t laneIndex = static_cast<size_t>(view.selectLane);
                const Keyframe current = tl.lanes[laneIndex].keys[static_cast<size_t>(view.selectKey)];
                const float laneTop = lanesTop + static_cast<float>(laneIndex) * laneH;
                const float innerTop = laneTop + kLanePad;
                const float innerBottom = laneTop + laneH - kLanePad;
                float value = std::clamp((innerBottom - mouse.y) / (innerBottom - innerTop), 0.0f, 1.0f);
                if (host.laneKind(tl.lanes[laneIndex].target) == LaneKind::Toggle) {
                    value = value >= 0.5f ? 1.0f : 0.0f;
                }
                double seconds = clampSeconds(roundMillis(snapTime(now + view.dragAnchor, &view.snapLine)));
                if (io.KeyShift) {
                    value = current.value;
                }
                if (io.KeyCtrl) {
                    seconds = current.seconds;
                }
                view.selectKey = moveKey(tl, laneIndex, static_cast<size_t>(view.selectKey), seconds, value);
            }
            break;
        case TimelineDrag::Cue:
            if (view.selectCue >= 0 && view.selectCue < static_cast<int>(cues.size())) {
                view.selectCue = moveCue(cues, static_cast<size_t>(view.selectCue), snapTime(now + view.dragAnchor, &view.snapLine));
                sync_.markCuesDirty();
            }
            break;
        case TimelineDrag::Pan:
            view.viewStart = std::clamp(view.dragViewStart - static_cast<double>(mouse.x - view.dragMouseStart) / geo.pps, 0.0, kMaxTimelineSeconds);
            view.vscroll = view.dragScrollStart - (mouse.y - view.dragMouseStartY);
            break;
        case TimelineDrag::Marquee: {
            const ImVec2 a(std::min(view.marqueeFrom.x, mouse.x), std::min(view.marqueeFrom.y, mouse.y));
            const ImVec2 b(std::max(view.marqueeFrom.x, mouse.x), std::max(view.marqueeFrom.y, mouse.y));
            draw->PushClipRect(lanesMin, lanesMax, true);
            draw->AddRectFilled(a, b, withAlpha(ui::kAccent, 0.12f));
            draw->AddRect(a, b, accent);
            draw->PopClipRect();
            std::vector<BlockRef> chosen = view.marqueeBase;
            for (const BlockHit& h : hits) {
                if (h.b.x >= a.x && h.a.x <= b.x && h.b.y >= a.y && h.a.y <= b.y && !tl.tracks[h.track].locked) {
                    const BlockRef ref{h.track, h.id};
                    if (std::find(chosen.begin(), chosen.end(), ref) == chosen.end()) {
                        chosen.push_back(ref);
                    }
                }
            }
            view.picked = chosen;
            break;
        }
        case TimelineDrag::BlockMove: {
            if (view.groupFrom.empty() || view.picked.size() != view.groupFrom.size()) {
                break;
            }
            const double raw = std::max(0.0, now - view.blockGrab);
            double edgeA = -1.0;
            double edgeB = -1.0;
            const double a = snapTime(raw, &edgeA);
            const double b0 = snapTime(raw + view.blockLength, &edgeB);
            double start = a;
            if (edgeB >= 0.0 && (edgeA < 0.0 || std::fabs(b0 - view.blockLength - raw) < std::fabs(a - raw))) {
                start = b0 - view.blockLength;
                view.snapLine = edgeB;
            } else if (edgeA >= 0.0) {
                view.snapLine = edgeA;
            }
            double minStart = kMaxTimelineSeconds;
            for (const GroupMove& move : view.groupFrom) {
                minStart = std::min(minStart, move.start);
            }
            const double dt = std::max(start - view.blockStart, -minStart);
            int shift = 0;
            if (mouse.y >= tracksTop && !tl.tracks.empty()) {
                shift = std::clamp(static_cast<int>((mouse.y - tracksTop) / kTrackHeight), 0, static_cast<int>(tl.tracks.size()) - 1) - view.groupTrack;
            }
            const auto attempt = [&](int trackShift) {
                std::vector<GroupMove> moves;
                for (size_t i = 0; i < view.groupFrom.size(); ++i) {
                    const BlockRef current = view.picked[i];
                    const long long wanted = static_cast<long long>(view.groupFrom[i].ref.track) + trackShift;
                    moves.push_back(GroupMove{current, roundMillis(std::max(0.0, view.groupFrom[i].start + dt)), static_cast<int>(wanted - static_cast<long long>(current.track))});
                }
                if (!canMoveGroup(tl, moves)) {
                    return false;
                }
                std::vector<BlockRef> moved;
                if (moveGroup(tl, moves, &moved) && moved.size() == view.picked.size()) {
                    std::vector<BlockRef> ordered;
                    for (const GroupMove& move : moves) {
                        const size_t target = static_cast<size_t>(static_cast<long long>(move.ref.track) + move.trackShift);
                        ordered.push_back(BlockRef{target, move.ref.id});
                    }
                    view.picked = ordered;
                }
                return true;
            };
            if (!attempt(shift)) {
                const int currentShift = static_cast<int>(view.picked.front().track) - static_cast<int>(view.groupFrom.front().ref.track);
                attempt(currentShift);
            }
            break;
        }
        case TimelineDrag::BlockLeft:
        case TimelineDrag::BlockRight:
        case TimelineDrag::FadeIn:
        case TimelineDrag::FadeOut:
            if (!view.picked.empty()) {
                const BlockRef ref = view.picked.front();
                if (ref.track < tl.tracks.size()) {
                    const int bi = findBlockById(tl.tracks[ref.track], ref.id);
                    if (bi >= 0) {
                        TimelineBlock& block = tl.tracks[ref.track].blocks[static_cast<size_t>(bi)];
                        double low = 0.0;
                        double high = kMaxTimelineSeconds;
                        blockRoom(tl.tracks[ref.track], static_cast<size_t>(bi), low, high);
                        if (view.drag == TimelineDrag::FadeIn) {
                            block.fadeIn = now <= block.start ? 0.0 : std::clamp(roundMillis(snapFade(now, block.start)), 0.0, std::max(0.0, block.length - block.fadeOut));
                            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
                        } else if (view.drag == TimelineDrag::FadeOut) {
                            block.fadeOut = now >= block.end() ? 0.0 : std::clamp(roundMillis(snapFade(now, block.end())), 0.0, std::max(0.0, block.length - block.fadeIn));
                            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
                        } else {
                            double edge = -1.0;
                            const double snapped = snapTime(now, &edge);
                            view.snapLine = edge;
                            double start = view.blockStart;
                            double length = view.blockLength;
                            double offset = -1.0;
                            if (view.drag == TimelineDrag::BlockLeft) {
                                const double end = view.blockStart + view.blockLength;
                                start = std::clamp(snapped, low, end - kMinBlockLength);
                                length = end - start;
                                if (tl.tracks[ref.track].kind != TrackKind::Effect) {
                                    offset = roundMillis(std::max(view.blockOffset + start - view.blockStart, 0.0));
                                }
                            } else {
                                const double end = std::clamp(snapped, view.blockStart + kMinBlockLength, high);
                                length = end - view.blockStart;
                            }
                            moveBlock(tl, ref.track, static_cast<size_t>(bi), roundMillis(start), roundMillis(length), offset);
                            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
                        }
                    }
                }
            }
            break;
        default:
            break;
        }
    }
    if (areaDeactivated) {
        if (view.drag == TimelineDrag::Marquee && view.picked.empty()) {
            view.selectBlock = -1;
        }
        if (view.drag == TimelineDrag::Marquee && std::fabs(mouse.x - view.dragMouseStart) < 3.0f && std::fabs(mouse.y - view.dragMouseStartY) < 3.0f) {
            timelineSeek(clampSeconds(geo.toTime(mouse.x)));
        }
        view.drag = TimelineDrag::None;
        view.groupFrom.clear();
        timelineEndEdit();
    }
    if (hovered && view.drag == TimelineDrag::None) {
        const Hit hit = probe(mouse);
        if (hit.region == 4 && hit.block >= 0 && hit.edge != 0 && !tl.tracks[static_cast<size_t>(hit.track)].locked) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
        }
    }

    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
        view.rightDown = true;
        view.rightMoved = false;
        view.rightFrom = mouse;
        view.dragViewStart = view.viewStart;
        view.dragScrollStart = view.vscroll;
    }
    if (view.rightDown) {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Right)) {
            if (!view.rightMoved && (std::fabs(mouse.x - view.rightFrom.x) > 4.0f || std::fabs(mouse.y - view.rightFrom.y) > 4.0f)) {
                view.rightMoved = true;
            }
            if (view.rightMoved) {
                view.viewStart = std::clamp(view.dragViewStart - static_cast<double>(mouse.x - view.rightFrom.x) / geo.pps, 0.0, kMaxTimelineSeconds);
                view.vscroll = view.dragScrollStart - (mouse.y - view.rightFrom.y);
                ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
            }
        } else {
            view.rightDown = false;
            if (!view.rightMoved) {
                const Hit hit = probe(view.rightFrom);
                view.menuLane = hit.lane;
                view.menuKey = hit.key;
                view.menuCue = hit.cue;
                view.menuSeconds = clampSeconds(roundMillis(snapTime(hit.seconds, nullptr)));
                view.menuValue = hit.value;
                if (hit.region == 4) {
                    view.menuTrack = hit.track;
                    view.menuBlock = hit.block;
                    view.targetTrack = hit.track;
                    if (hit.block >= 0) {
                        const TimelineBlock& block = tl.tracks[static_cast<size_t>(hit.track)].blocks[static_cast<size_t>(hit.block)];
                        if (!picked(view, static_cast<size_t>(hit.track), block.id)) {
                            timelineSelectOnly(static_cast<size_t>(hit.track), block.id);
                        }
                        view.selectTrack = hit.track;
                        view.selectBlock = hit.block;
                        utf::copyTo(view.blockName, block.label);
                        ImGui::OpenPopup("##tlBlockMenu");
                    } else {
                        ImGui::OpenPopup("##tlEmptyMenu");
                    }
                } else if (hit.region == 3 && hit.key >= 0) {
                    view.selectLane = hit.lane;
                    view.selectKey = hit.key;
                    view.selectCue = -1;
                    ImGui::OpenPopup("##tlKeyMenu");
                } else if (hit.region == 3) {
                    view.selectLane = hit.lane;
                    ImGui::OpenPopup("##tlLaneMenu");
                } else if (hit.region == 2 && hit.cue >= 0) {
                    view.selectCue = hit.cue;
                    view.selectKey = -1;
                    ImGui::OpenPopup("##tlCueMenu");
                } else if (hit.region == 2) {
                    ImGui::OpenPopup("##tlCueAddMenu");
                } else if (hit.region == 1) {
                    view.rulerSeconds = hit.seconds;
                    ImGui::OpenPopup("##tlRulerMenu");
                } else if (hit.region == 5) {
                    ImGui::OpenPopup("##tlAddTrackRow");
                }
            }
        }
    }

    ImGui::SetCursorScreenPos(ImVec2(geo.x0, top));
    ImGui::Dummy(ImVec2(std::max(1.0f, areaWidth), std::max(1.0f, bodyBottom - top)));
    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("NVJ_TL_ITEM", ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect)) {
            const TimelineDragItem* item = static_cast<const TimelineDragItem*>(payload->Data);
            const TimelineItemKind kind = static_cast<TimelineItemKind>(std::clamp(item->kind, 0, 3));
            double edge = -1.0;
            const double at = snapTime(std::max(0.0, geo.toTime(mouse.x)), &edge);
            int track = -1;
            if (mouse.y >= tracksTop && mouse.y < addTop) {
                track = static_cast<int>((mouse.y - tracksTop) / kTrackHeight);
            }
            const bool fits = track >= 0 && track < static_cast<int>(tl.tracks.size()) && tl.tracks[static_cast<size_t>(track)].kind == trackKindForItem(kind) && !tl.tracks[static_cast<size_t>(track)].locked;
            draw->PushClipRect(lanesMin, lanesMax, true);
            const float x = geo.toX(at);
            if (fits) {
                const float y = tracksTop + static_cast<float>(track) * kTrackHeight;
                draw->AddRectFilled(ImVec2(x, y + 4.0f), ImVec2(x + std::max(20.0f, 8.0f * geo.pps), y + kTrackHeight - 4.0f), withAlpha(ui::kAccent, 0.35f), 3.0f);
            } else {
                draw->AddRectFilled(ImVec2(geo.x0, addTop), ImVec2(geo.x1, lanesTop), withAlpha(ui::kAccent, 0.12f));
                draw->AddText(ImVec2(x + 6.0f, addTop + (addH - ImGui::GetFontSize()) * 0.5f), accent, tr("Drop to make a new track"));
            }
            draw->AddLine(ImVec2(x, bodyTop), ImVec2(x, bodyBottom), accent);
            draw->PopClipRect();
            if (payload->IsDelivery()) {
                timelineAddItem(kind, item->name, at, fits ? track : -1);
            }
        }
        ImGui::EndDragDropTarget();
    }

    if (ImGui::BeginPopup("##tlEmptyMenu")) {
        if (ImGui::MenuItem(tr("Add a block here"), nullptr, false, view.menuTrack >= 0 && view.menuTrack < static_cast<int>(tl.tracks.size()) && !tl.tracks[static_cast<size_t>(view.menuTrack)].locked)) {
            view.pickTrack = view.menuTrack;
            view.pickSeconds = view.menuSeconds;
            view.blockFilter[0] = '\0';
            view.openBlockPick = true;
        }
        if (ImGui::MenuItem(tr("Paste here"), editorShortcutText(shortcuts::Action::TimelinePaste).c_str(), false, !view.clipboard.empty())) {
            timelinePaste(view.menuSeconds);
        }
        if (ImGui::MenuItem(tr("Move the playhead here"))) {
            timelineSeek(view.menuSeconds);
        }
        ImGui::EndPopup();
    }
    if (ImGui::BeginPopup("##tlBlockMenu")) {
        if (view.menuTrack >= 0 && view.menuTrack < static_cast<int>(tl.tracks.size()) && view.menuBlock >= 0 && view.menuBlock < static_cast<int>(tl.tracks[static_cast<size_t>(view.menuTrack)].blocks.size())) {
            const size_t ti = static_cast<size_t>(view.menuTrack);
            const size_t bi = static_cast<size_t>(view.menuBlock);
            TimelineBlock& block = tl.tracks[ti].blocks[bi];
            ImGui::TextDisabled("%s", block.source.c_str());
            ImGui::SetNextItemWidth(200.0f);
            if (ImGui::InputTextWithHint("##blockname", tr("Name on the block"), view.blockName, sizeof(view.blockName))) {
                timelineBeginEdit();
                block.label = view.blockName;
                timelineEndEdit();
            }
            ImGui::TextDisabled("%s", tr("Label"));
            const std::vector<TimelineLabel>& labels = timelineLabels();
            for (size_t c = 0; c < labels.size(); ++c) {
                ImGui::PushID(static_cast<int>(c));
                if (c % 8 != 0) {
                    ImGui::SameLine(0.0f, 3.0f);
                }
                const std::array<float, 3>& rgb = labels[c].color;
                if (ImGui::ColorButton("##swatch", ImVec4(rgb[0], rgb[1], rgb[2], 1.0f), ImGuiColorEditFlags_NoTooltip, ImVec2(18.0f, 18.0f))) {
                    timelineBeginEdit();
                    block.color = rgb;
                    timelineEndEdit();
                }
                ImGui::SetItemTooltip("%s", tr(labels[c].name));
                ImGui::PopID();
            }
            if (ImGui::MenuItem(tr("Use the track colour"))) {
                timelineBeginEdit();
                block.color = tl.tracks[ti].color;
                timelineEndEdit();
            }
            ImGui::Separator();
            const double cut = timelinePosition();
            if (ImGui::MenuItem(tr("Split at the playhead"), editorShortcutText(shortcuts::Action::TimelineSplit).c_str(), false, cut > block.start && cut < block.end())) {
                timelineSplitSelection(cut);
            }
            if (ImGui::MenuItem(tr("Duplicate after it"), editorShortcutText(shortcuts::Action::TimelineDuplicate).c_str())) {
                timelineDuplicateSelection();
            }
            if (ImGui::MenuItem(tr("Copy"), editorShortcutText(shortcuts::Action::TimelineCopy).c_str())) {
                timelineCopySelection();
            }
            if (ImGui::MenuItem(tr("Playhead to the start of the block"))) {
                timelineSeek(block.start);
            }
            if (ImGui::MenuItem(tr("Delete block"), editorShortcutText(shortcuts::Action::TimelineDelete).c_str())) {
                timelineDeleteSelection();
            }
        }
        ImGui::EndPopup();
    }
    if (view.openBlockPick) {
        ImGui::OpenPopup("##tlBlockPick");
        view.openBlockPick = false;
    }
    if (ImGui::BeginPopup("##tlBlockPick")) {
        if (view.pickTrack >= 0 && view.pickTrack < static_cast<int>(tl.tracks.size())) {
            const size_t ti = static_cast<size_t>(view.pickTrack);
            const TrackKind kind = tl.tracks[ti].kind;
            const bool replacing = view.openBlockRename && !view.picked.empty() && view.picked.front().track == ti;
            std::vector<std::string> names;
            if (kind == TrackKind::Clip || kind == TrackKind::Audio) {
                for (const ClipDef& clip : clipLibrary()) {
                    if (!clip.missing && clip.isAudio() == (kind == TrackKind::Audio)) {
                        names.push_back(clip.name);
                    }
                }
            } else if (kind == TrackKind::Effect) {
                for (const EffectDef& effect : effectLibrary()) {
                    names.push_back(effect.name);
                }
            } else {
                for (int c = 1; c <= std::clamp(engine_.comp.columnCount, 1, kColumnCount); ++c) {
                    names.push_back(std::to_string(c));
                }
            }
            ImGui::TextDisabled("%s %s", replacing ? tr("Replace the block at") : tr("Add at"), clockText(view.pickSeconds).c_str());
            if (kind != TrackKind::Column) {
                if (ImGui::IsWindowAppearing()) {
                    ImGui::SetKeyboardFocusHere();
                }
                ImGui::SetNextItemWidth(240.0f);
                ImGui::InputTextWithHint("##blockfilter", tr("Search"), view.blockFilter, sizeof(view.blockFilter));
            }
            const std::string filter = lowerText(view.blockFilter);
            ImGui::BeginChild("##blockpicklist", ImVec2(260.0f, 240.0f));
            for (const std::string& name : names) {
                if (!filter.empty() && lowerText(name).find(filter) == std::string::npos) {
                    continue;
                }
                const std::string label = kind == TrackKind::Column ? std::string(tr("Column")) + " " + name : name;
                if (ImGui::Selectable(label.c_str())) {
                    timelineBeginEdit();
                    if (replacing) {
                        const int bi = findBlockById(tl.tracks[ti], view.picked.front().id);
                        if (bi >= 0) {
                            tl.tracks[ti].blocks[static_cast<size_t>(bi)].source = name;
                        }
                    } else {
                        TimelineBlock block;
                        block.start = view.pickSeconds;
                        block.length = std::max(kMinBlockLength, roundMillis(wholeBars(tl.grid, secondsScale(geo.pps) * (kind == TrackKind::Column ? 1.0 : 2.0))));
                        block.source = name;
                        block.color = tl.tracks[ti].color;
                        const int index = placeBlock(tl, ti, block);
                        if (index >= 0) {
                            timelineSelectOnly(ti, tl.tracks[ti].blocks[static_cast<size_t>(index)].id);
                        }
                    }
                    timelineEndEdit();
                    view.openBlockRename = false;
                    ImGui::CloseCurrentPopup();
                }
            }
            ImGui::EndChild();
        }
        ImGui::EndPopup();
    } else {
        view.openBlockRename = false;
    }

    if (ImGui::BeginPopup("##tlKeyMenu")) {
        if (view.menuLane >= 0 && view.menuLane < static_cast<int>(tl.lanes.size()) && view.menuKey >= 0 && view.menuKey < static_cast<int>(tl.lanes[static_cast<size_t>(view.menuLane)].keys.size())) {
            const size_t laneIndex = static_cast<size_t>(view.menuLane);
            const size_t keyIndex = static_cast<size_t>(view.menuKey);
            const KeyShape shape = tl.lanes[laneIndex].keys[keyIndex].shape;
            for (KeyShape candidate : {KeyShape::Linear, KeyShape::Smooth, KeyShape::Hold}) {
                if (ImGui::MenuItem(shapeLabel(candidate), nullptr, shape == candidate)) {
                    timelineBeginEdit();
                    setKeyShape(tl, laneIndex, keyIndex, candidate);
                    timelineEndEdit();
                }
            }
            ImGui::Separator();
            if (ImGui::MenuItem(tr("Delete keyframe"))) {
                timelineBeginEdit();
                removeKey(tl, laneIndex, keyIndex);
                timelineEndEdit();
                view.selectKey = -1;
            }
        }
        ImGui::EndPopup();
    }
    if (ImGui::BeginPopup("##tlLaneMenu")) {
        if (view.menuLane >= 0 && view.menuLane < static_cast<int>(tl.lanes.size())) {
            const Lane& lane = tl.lanes[static_cast<size_t>(view.menuLane)];
            const bool allowed = host.laneKind(lane.target) != LaneKind::Refused;
            if (ImGui::MenuItem(tr("Add keyframe here"), nullptr, false, allowed)) {
                Keyframe key;
                key.seconds = view.menuSeconds;
                key.value = host.laneKind(lane.target) == LaneKind::Toggle ? (view.menuValue >= 0.5f ? 1.0f : 0.0f) : view.menuValue;
                timelineBeginEdit();
                view.selectKey = insertKey(tl, static_cast<size_t>(view.menuLane), key);
                timelineEndEdit();
            }
            if (ImGui::MenuItem(tr("Add keyframe at the playhead"), nullptr, false, allowed)) {
                Keyframe key;
                key.seconds = clampSeconds(roundMillis(timelinePosition()));
                float current = 0.0f;
                host.read(lane.target, current);
                key.value = current;
                timelineBeginEdit();
                view.selectKey = insertKey(tl, static_cast<size_t>(view.menuLane), key);
                timelineEndEdit();
            }
        }
        ImGui::EndPopup();
    }
    if (ImGui::BeginPopup("##tlCueMenu")) {
        if (view.menuCue >= 0 && view.menuCue < static_cast<int>(cues.size())) {
            const Cue cue = cues[static_cast<size_t>(view.menuCue)];
            if (ImGui::MenuItem(tr("Fire this cue now"))) {
                control_.fireTarget(cue.target, cue.value);
            }
            if (ImGui::MenuItem(tr("Delete cue"))) {
                timelineBeginEdit();
                cues.erase(cues.begin() + view.menuCue);
                sync_.markCuesDirty();
                timelineEndEdit();
                view.selectCue = -1;
            }
        }
        ImGui::EndPopup();
    }
    if (ImGui::BeginPopup("##tlCueAddMenu")) {
        if (ImGui::MenuItem(tr("Add cue here"), nullptr, false, cues.size() < kMaxCues)) {
            view.pickMode = 1;
            view.pickSeconds = view.menuSeconds;
            view.filter[0] = '\0';
            view.openPick = true;
        }
        ImGui::EndPopup();
    }
    if (ImGui::BeginPopup("##tlRulerMenu")) {
        const bool enabledLoop = tl.loop.enabled;
        if (ImGui::MenuItem(tr("Set loop start here"))) {
            timelineBeginEdit();
            const double end = std::max(tl.loop.end, view.menuSeconds + 1.0);
            setLoop(tl, enabledLoop, view.menuSeconds, end);
            timelineEndEdit();
        }
        if (ImGui::MenuItem(tr("Set loop end here"))) {
            timelineBeginEdit();
            setLoop(tl, enabledLoop, std::min(tl.loop.start, view.menuSeconds), view.menuSeconds);
            timelineEndEdit();
        }
        if (ImGui::MenuItem(tr("Clear the loop"))) {
            timelineBeginEdit();
            setLoop(tl, false, 0.0, 0.0);
            timelineEndEdit();
        }
        ImGui::Separator();
        if (ImGui::MenuItem(tr("Move the playhead here"))) {
            timelineSeek(view.menuSeconds);
        }
        if (ImGui::MenuItem(tr("End the show here"))) {
            timelineBeginEdit();
            setShowLength(tl, view.menuSeconds);
            timelineEndEdit();
        }
        ImGui::Separator();
        if (ImGui::BeginMenu(tr("Grid"))) {
            for (int i = 0; i < kGridUnitCount; ++i) {
                const GridUnit unit = static_cast<GridUnit>(i);
                if (ImGui::MenuItem(tr(gridUnitLabel(unit)), nullptr, unit == tl.grid.unit)) {
                    timelineBeginEdit();
                    tl.grid.unit = unit;
                    timelineEndEdit();
                }
            }
            ImGui::EndMenu();
        }
        if (ImGui::MenuItem(tr("First beat here"), nullptr, false, tl.grid.musical())) {
            timelineBeginEdit();
            tl.grid.first = roundMillis(view.rulerSeconds);
            tl.grid = cleanGrid(tl.grid);
            timelineEndEdit();
        }
        ImGui::EndPopup();
    }
    ImGui::EndChild();
}

void App::drawTimeline() {
    if (!timelineOpen_) {
        timelineHasFocus_ = false;
        if (timelineView_.editing) {
            timelineEndEdit();
        }
        applyTimelineDock();
        return;
    }
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ui::setNextWindowSize(ImVec2(std::min(1320.0f, viewport->WorkSize.x * 0.94f), std::min(620.0f, viewport->WorkSize.y * 0.72f)), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f, viewport->WorkPos.y + viewport->WorkSize.y * 0.62f), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
    if (timelineFocus_) {
        ImGui::SetNextWindowFocus();
        timelineFocus_ = false;
    }
    applyTimelineDock();
    const std::string title = std::string(tr("Show timeline")) + "###timeline";
    if (!ui::beginTool(title.c_str(), &timelineOpen_)) {
        ImGui::End();
        timelineHasFocus_ = false;
        return;
    }
    timelineHasFocus_ = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
    ImGuiIO& io = ImGui::GetIO();
    TimelineView& view = timelineView_;
    TimelineRunner& runner = timeline_.runner();
    ShowTimeline& tl = timeline_.timeline();
    using shortcuts::Action;

    if (timelineHasFocus_ && !io.WantTextInput && view.drag == TimelineDrag::None && view.renameTrack < 0) {
        const double here = timelinePosition();
        if (shortcutPressed(Action::TimelineUndo)) {
            timelineUndo();
        } else if (shortcutPressed(Action::TimelineRedo) || fixedRedoPressed()) {
            timelineRedo();
        } else if (shortcutPressed(Action::TimelinePlay) && settings_.timelineEnabled) {
            runner.toggle();
        } else if (shortcutPressed(Action::TimelineStop)) {
            if (settings_.timelineEnabled) {
                runner.stop();
            }
            view.cursor = 0.0;
        } else if (shortcutPressed(Action::TimelineDelete) || shortcutPressed(Action::TimelineDeleteAlt)) {
            if (view.selectLane >= 0 && view.selectLane < static_cast<int>(tl.lanes.size()) && view.selectKey >= 0) {
                timelineBeginEdit();
                removeKey(tl, static_cast<size_t>(view.selectLane), static_cast<size_t>(view.selectKey));
                timelineEndEdit();
                view.selectKey = -1;
            } else if (!view.picked.empty()) {
                timelineDeleteSelection();
            } else if (view.selectCue >= 0 && view.selectCue < static_cast<int>(sync_.cues().size())) {
                timelineBeginEdit();
                sync_.cues().erase(sync_.cues().begin() + view.selectCue);
                sync_.markCuesDirty();
                timelineEndEdit();
                view.selectCue = -1;
            }
        } else if (shortcutPressed(Action::TimelineSplit)) {
            timelineSplitSelection(here);
        } else if (shortcutPressed(Action::TimelineSelectAll)) {
            timelineSelectAll();
        } else if (shortcutPressed(Action::TimelineCopy)) {
            timelineCopySelection();
        } else if (shortcutPressed(Action::TimelineCut)) {
            timelineCopySelection();
            timelineDeleteSelection();
        } else if (shortcutPressed(Action::TimelinePaste)) {
            timelinePaste(here);
        } else if (shortcutPressed(Action::TimelineDuplicate)) {
            timelineDuplicateSelection();
        } else if (shortcutPressed(Action::TimelineZoomIn, true)) {
            view.pixelsPerSecond = std::clamp(view.pixelsPerSecond * 1.5f, kMinPixelsPerSecond, kMaxPixelsPerSecond);
        } else if (shortcutPressed(Action::TimelineZoomOut, true)) {
            view.pixelsPerSecond = std::clamp(view.pixelsPerSecond / 1.5f, kMinPixelsPerSecond, kMaxPixelsPerSecond);
        } else if (shortcutPressed(Action::TimelineFit)) {
            view.fitRequest = true;
        } else if (shortcutPressed(Action::TimelineStepBack, true)) {
            timelineSeek(here - 1.0);
        } else if (shortcutPressed(Action::TimelineStepForward, true)) {
            timelineSeek(here + 1.0);
        } else if (shortcutPressed(Action::TimelineJumpBack, true)) {
            timelineSeek(here - 10.0);
        } else if (shortcutPressed(Action::TimelineJumpForward, true)) {
            timelineSeek(here + 10.0);
        } else if (shortcutPressed(Action::TimelineToEnd)) {
            timelineSeek(timelineLength(tl));
        } else if (shortcutPressed(Action::TimelineAddCue) && sync_.cues().size() < kMaxCues) {
            view.pickMode = 1;
            view.pickSeconds = clampSeconds(roundMillis(here));
            view.filter[0] = '\0';
            view.openPick = true;
        } else if (shortcutPressed(Action::TimelineSnap)) {
            view.snapping = !view.snapping;
            toast(view.snapping ? tr("Snapping on") : tr("Snapping off"));
        } else if (shortcutPressed(Action::TimelineNudgeLeft, true)) {
            timelineNudgeSelection(-1);
        } else if (shortcutPressed(Action::TimelineNudgeRight, true)) {
            timelineNudgeSelection(1);
        } else if (shortcutPressed(Action::TimelineNextBlock, true) || shortcutPressed(Action::TimelinePreviousBlock, true)) {
            const bool next = shortcutPressed(Action::TimelineNextBlock, true);
            double best = next ? kMaxTimelineSeconds : -1.0;
            for (const TimelineTrack& track : tl.tracks) {
                for (const TimelineBlock& block : track.blocks) {
                    for (double edge : {block.start, block.end()}) {
                        if (next && edge > here + 1.0e-4 && edge < best) {
                            best = edge;
                        } else if (!next && edge < here - 1.0e-4 && edge > best) {
                            best = edge;
                        }
                    }
                }
            }
            if (best >= 0.0 && best < kMaxTimelineSeconds) {
                timelineSeek(best);
            }
        } else if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
            timelineClearSelection();
            view.selectKey = -1;
            view.selectCue = -1;
        }
    }

    drawTimelineToolbar();
    if (!settings_.timelineEnabled) {
        ImGui::PushStyleColor(ImGuiCol_Text, kWarn);
        ImGui::TextWrapped("%s", tr("The timeline is off. You can prepare lanes and keyframes, but nothing runs until you switch it on."));
        ImGui::PopStyleColor();
    }
    const float splitter = ui::px(5.0f);
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const float countersH = view.showCounters ? ImGui::GetTextLineHeightWithSpacing() : 0.0f;
    const float bodyH = std::max(160.0f, avail.y - countersH);
    view.libraryWidth = std::clamp(view.libraryWidth, ui::px(170.0f), std::max(ui::px(170.0f), avail.x * 0.35f));
    view.inspectorWidth = std::clamp(view.inspectorWidth, ui::px(220.0f), std::max(ui::px(220.0f), avail.x * 0.35f));
    if (view.showLibrary) {
        ImGui::BeginChild("##tlLibrary", ImVec2(view.libraryWidth, bodyH), ImGuiChildFlags_Borders);
        drawTimelineLibrary();
        ImGui::EndChild();
        ImGui::SameLine(0.0f, 0.0f);
        ImGui::InvisibleButton("##tlSplitLeft", ImVec2(splitter, bodyH));
        if (ImGui::IsItemHovered() || ImGui::IsItemActive()) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
        }
        if (ImGui::IsItemActive()) {
            view.libraryWidth += io.MouseDelta.x;
        }
        ImGui::SameLine(0.0f, 0.0f);
    }
    const float centerW = std::max(200.0f, ImGui::GetContentRegionAvail().x - (view.showInspector ? view.inspectorWidth + splitter : 0.0f));
    ImGui::BeginChild("##tlCenter", ImVec2(centerW, bodyH), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    drawTimelineCanvas();
    ImGui::EndChild();
    if (view.showInspector) {
        ImGui::SameLine(0.0f, 0.0f);
        ImGui::InvisibleButton("##tlSplitRight", ImVec2(splitter, bodyH));
        if (ImGui::IsItemHovered() || ImGui::IsItemActive()) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
        }
        if (ImGui::IsItemActive()) {
            view.inspectorWidth -= io.MouseDelta.x;
        }
        ImGui::SameLine(0.0f, 0.0f);
        ImGui::BeginChild("##tlInspector", ImVec2(0.0f, bodyH), ImGuiChildFlags_Borders);
        drawTimelineInspector();
        ImGui::EndChild();
    }
    if (view.openPick) {
        view.openPick = false;
        ImGui::OpenPopup("##tlPick");
    }
    drawTimelineTargetPicker();

    if (view.showCounters) {
        const std::string counters = std::string(tr("Jumps")) + " " + std::to_string(runner.seeks()) + "   " + tr("Cues skipped") + " " + std::to_string(runner.cuesSkipped()) + "   " + tr("Cues fired") + " " + std::to_string(runner.cuesFired()) + "   " + tr("Loop passes") + " " + std::to_string(runner.loopWraps()) + "   " + tr("Source changes") + " " + std::to_string(runner.clockChanges()) + "   " + tr("Timecode lost") + " " + std::to_string(runner.timecodeLosses()) + "   " + tr("Hand moves") + " " + std::to_string(runner.overrides()) + "   " + tr("Writes") + " " + std::to_string(runner.writes());
        ImGui::TextDisabled("%s", counters.c_str());
    }

    if (view.editing && !ImGui::IsAnyItemActive() && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        timelineEndEdit();
    }
    ImGui::End();
}

}
