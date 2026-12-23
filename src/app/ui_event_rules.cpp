#include "app/ui_event_rules.hpp"

#include "app/app.hpp"
#include "app/ui_common.hpp"
#include "app/ui_targets.hpp"
#include "core/i18n.hpp"
#include "core/show_schedule.hpp"
#include "core/utf.hpp"
#include "render/clip_library.hpp"

#include <imgui.h>

#include <array>
#include <cfloat>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

namespace {

constexpr EventKind kMusicKinds[] = {EventKind::Beat, EventKind::Bar, EventKind::AudioBeat, EventKind::Snare, EventKind::HiHat, EventKind::BuildUp, EventKind::Breakdown, EventKind::Drop, EventKind::Silence, EventKind::SoundBack};
constexpr EventKind kTimeKinds[] = {EventKind::ClockTime, EventKind::Interval, EventKind::Seek, EventKind::TimecodeFound, EventKind::TimecodeLost};
constexpr EventKind kShowKinds[] = {EventKind::StreamStarted, EventKind::StreamStopped, EventKind::StreamFailed, EventKind::RecordStarted, EventKind::RecordStopped, EventKind::RecordFailed, EventKind::InputLost, EventKind::InputBack, EventKind::DjChange};
constexpr EventKind kOtherKinds[] = {EventKind::Target, EventKind::Start};
static_assert(std::size(kMusicKinds) + std::size(kTimeKinds) + std::size(kShowKinds) + std::size(kOtherKinds) == static_cast<size_t>(kEventKindCount));

constexpr int kMostInputsShown = 100;

template <typename Item>
void eachKind(Item item) {
    const auto group = [&item](const char* title, const auto& kinds) {
        ImGui::SeparatorText(title);
        for (const EventKind kind : kinds) {
            ImGui::PushID(static_cast<int>(kind));
            item(kind);
            ImGui::PopID();
        }
    };
    group(tr("Time"), kTimeKinds);
    group((std::string(tr("Stream")) + ", " + tr("Recording") + ", " + tr("DJ")).c_str(), kShowKinds);
    group(tr("Music"), kMusicKinds);
    group(tr("Other"), kOtherKinds);
}

bool isWatchedInput(const ClipDef& def) {
    return def.isLive() || def.kind == ClipKind::SpoutSource;
}

bool drawInputChoice(EventNode& node) {
    bool changed = false;
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (!ui::beginCombo("##eventInput", node.input.empty() ? tr("Any live source") : node.input.c_str())) {
        return false;
    }
    if (ImGui::Selectable(tr("Any live source"), node.input.empty())) {
        node.input.clear();
        changed = true;
    }
    int shown = 0;
    for (const ClipDef& def : clipLibrary()) {
        if (!isWatchedInput(def) || shown >= kMostInputsShown) {
            continue;
        }
        ImGui::PushID(shown++);
        if (ImGui::Selectable(def.name.c_str(), def.name == node.input)) {
            node.input = utf::cut(def.name, kEventMaxInput);
            changed = true;
        }
        ImGui::PopID();
    }
    ImGui::EndCombo();
    return changed;
}

bool drawClockField(EventNode& node) {
    char text[8];
    utf::copyTo(text, planTimeText(node.clock));
    ImGui::SetNextItemWidth(ui::px(80.0f));
    ImGui::InputTextWithHint("##eventClock", "22:00", text, sizeof(text));
    if (!ImGui::IsItemDeactivatedAfterEdit()) {
        return false;
    }
    const int minutes = parsePlanTime(text);
    if (minutes < 0 || minutes == node.clock) {
        return false;
    }
    node.clock = minutes;
    return true;
}

bool drawSpanField(EventNode& node) {
    ImGui::SetNextItemWidth(ui::px(110.0f));
    const bool minutes = node.kind == EventKind::Interval;
    ImGui::DragFloat("##eventSpan", &node.span, minutes ? 0.5f : 0.25f, kEventMinSpan, kEventMaxSpan, minutes ? "%.1f min" : "%.1f s", ImGuiSliderFlags_AlwaysClamp);
    const bool done = ImGui::IsItemDeactivatedAfterEdit();
    if (node.kind == EventKind::SoundBack) {
        ImGui::SetItemTooltip("%s", tr("The sound has to be silent for this long before."));
    }
    return done;
}

}

const char* eventKindLabel(EventKind kind) {
    switch (kind) {
    case EventKind::Target:
        return tr("A control changes");
    case EventKind::Beat:
        return tr("Every beat");
    case EventKind::Bar:
        return tr("Every bar");
    case EventKind::AudioBeat:
        return tr("A beat from the audio");
    case EventKind::Seek:
        return tr("A jump in time");
    case EventKind::TimecodeFound:
        return tr("Timecode found");
    case EventKind::TimecodeLost:
        return tr("Timecode lost");
    case EventKind::Start:
        return tr("The rules start");
    case EventKind::Snare:
        return tr("A snare from the audio");
    case EventKind::HiHat:
        return tr("A hi-hat from the audio");
    case EventKind::BuildUp:
        return tr("A build-up in the music");
    case EventKind::Breakdown:
        return tr("A breakdown in the music");
    case EventKind::Drop:
        return tr("The drop in the music");
    case EventKind::ClockTime:
        return tr("At a time of day");
    case EventKind::Interval:
        return tr("Every few minutes");
    case EventKind::Silence:
        return tr("The sound is silent");
    case EventKind::SoundBack:
        return tr("The sound is back");
    case EventKind::StreamStarted:
        return tr("The stream starts");
    case EventKind::StreamStopped:
        return tr("The stream stops");
    case EventKind::StreamFailed:
        return tr("The stream fails");
    case EventKind::RecordStarted:
        return tr("The recording starts");
    case EventKind::RecordStopped:
        return tr("The recording stops");
    case EventKind::RecordFailed:
        return tr("The recording fails");
    case EventKind::InputLost:
        return tr("A live source drops out");
    case EventKind::InputBack:
        return tr("A live source is back");
    case EventKind::DjChange:
        return tr("Another DJ starts");
    }
    return "";
}

void App::drawEventKind(EventNode& node, const char* label, bool& changed) {
    if (ui::beginCombo(label, eventKindLabel(node.kind), ImGuiComboFlags_HeightLarge)) {
        eachKind([&](EventKind kind) {
            if (ImGui::Selectable(eventKindLabel(kind), kind == node.kind)) {
                node.kind = kind;
                changed = true;
            }
        });
        ImGui::EndCombo();
    }
    if (node.kind == EventKind::ClockTime) {
        changed = drawClockField(node) || changed;
    } else if (eventKindHasSpan(node.kind)) {
        changed = drawSpanField(node) || changed;
    } else if (eventKindHasInput(node.kind)) {
        changed = drawInputChoice(node) || changed;
    }
}

bool App::drawEventTargetButton(const EventNode& node, float width) {
    const std::string shown = node.target.empty() ? std::string(tr("Choose...")) : targetLabelById(node.target);
    if (!ImGui::Button((shown + "##eventTarget").c_str(), ImVec2(width, 0.0f))) {
        return false;
    }
    eventPickNode_ = node.id;
    eventFilter_[0] = '\0';
    eventPickRequest_ = true;
    return true;
}

void App::drawSimpleRuleAction(EventNode& node, bool& changed) {
    if (node.action == ActionMode::Url) {
        ImGui::TextWrapped("%s: %s", tr("Call a web address"), node.target.c_str());
        return;
    }
    drawEventTargetButton(node, -FLT_MIN);
    const int target = controlTargetIndex(node.target);
    if (target < 0) {
        return;
    }
    const ControlKind kind = controlTargets()[static_cast<size_t>(target)].kind;
    if (kind == ControlKind::Trigger) {
        return;
    }
    if (kind == ControlKind::Continuous) {
        if (node.action == ActionMode::Value) {
            ImGui::SetNextItemWidth(-FLT_MIN);
            ui::sliderFloat("##eventValue", &node.value, 0.0f, 1.0f, "%.2f");
            changed = ImGui::IsItemDeactivatedAfterEdit() || changed;
        }
        return;
    }
    const auto state = [&node]() { return node.action != ActionMode::Value ? tr("Switch over") : node.value >= 0.5f ? tr("On") : tr("Off"); };
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ui::beginCombo("##eventSwitch", state())) {
        const auto choice = [&](const char* text, ActionMode mode, float value) {
            if (ImGui::Selectable(text)) {
                node.action = mode;
                node.value = value;
                changed = true;
            }
        };
        choice(tr("On"), ActionMode::Value, 1.0f);
        choice(tr("Off"), ActionMode::Value, 0.0f);
        choice(tr("Switch over"), ActionMode::Toggle, 1.0f);
        ImGui::EndCombo();
    }
}

void App::drawSimpleRules(bool& changed) {
    std::vector<std::pair<size_t, size_t>> rules;
    for (size_t i = 0; i < eventEdit_.nodes.size(); ++i) {
        if (const int action = simpleRuleAction(eventEdit_, i); action >= 0) {
            rules.emplace_back(i, static_cast<size_t>(action));
        }
    }
    ImGui::PushID("simpleRules");
    if (rules.empty()) {
        ImGui::TextWrapped("%s", tr("A rule does one thing when something happens, for example the emergency picture when the stream of a DJ drops out."));
    } else if (settings_.eventMode == eventModeName(EventMode::Off)) {
        ImGui::PushStyleColor(ImGuiCol_Text, ui::kWarn);
        ImGui::TextWrapped("%s", tr("The rules are off. Choose Live above so that they run."));
        ImGui::PopStyleColor();
    }
    std::pair<int, int> removed{0, 0};
    if (!rules.empty() && ImGui::BeginTable("##rules", 3, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchSame)) {
        ImGui::TableSetupColumn(tr("When"), ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn(tr("Then"), ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("##remove", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFrameHeight());
        ImGui::TableHeadersRow();
        for (const auto& [event, action] : rules) {
            EventNode& when = eventEdit_.nodes[event];
            EventNode& then = eventEdit_.nodes[action];
            ImGui::PushID(when.id);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::SetNextItemWidth(-FLT_MIN);
            drawEventKind(when, "##eventKind", changed);
            if (eventKindNeedsTarget(when.kind)) {
                drawEventTargetButton(when, -FLT_MIN);
            }
            ImGui::TableNextColumn();
            ImGui::PushID("then");
            drawSimpleRuleAction(then, changed);
            ImGui::PopID();
            ImGui::TableNextColumn();
            if (ImGui::Button("X", ImVec2(ImGui::GetFrameHeight(), 0.0f))) {
                removed = {when.id, then.id};
            }
            ImGui::SetItemTooltip("%s", tr("Remove"));
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    if (removed.first != 0) {
        eventHistory_.record(eventEdit_);
        eventRecorded_ = true;
        removeEventNode(eventEdit_, removed.first);
        removeEventNode(eventEdit_, removed.second);
        changed = true;
    }
    ImGui::BeginDisabled(eventEdit_.nodes.size() + 2 > kEventMaxNodes);
    if (ImGui::Button(tr("Add a rule..."))) {
        ImGui::OpenPopup("##addRule");
    }
    ImGui::EndDisabled();
    const auto step = [this, &changed](const char* label, bool possible, bool back) {
        ImGui::SameLine();
        ImGui::BeginDisabled(!possible);
        if (ImGui::Button(label) && (back ? eventHistory_.undo(eventEdit_) : eventHistory_.redo(eventEdit_))) {
            eventRecorded_ = true;
            changed = true;
            eventCanvas_.nodes.clear();
            eventCanvas_.comments.clear();
        }
        ImGui::EndDisabled();
    };
    step(tr("Undo"), eventHistory_.canUndo(), true);
    step(tr("Redo"), eventHistory_.canRedo(), false);
    if (ImGui::BeginPopup("##addRule")) {
        eachKind([&](EventKind kind) {
            if (!ImGui::MenuItem(eventKindLabel(kind))) {
                return;
            }
            eventHistory_.record(eventEdit_);
            eventRecorded_ = true;
            const int event = addEventRule(eventEdit_, kind);
            const int index = eventNodeIndex(eventEdit_, event);
            const int action = index >= 0 ? simpleRuleAction(eventEdit_, static_cast<size_t>(index)) : -1;
            if (action >= 0) {
                eventPickNode_ = eventEdit_.nodes[static_cast<size_t>(action)].id;
                eventFilter_[0] = '\0';
                eventPickRequest_ = true;
                changed = true;
            }
        });
        ImGui::EndPopup();
    }
    ImGui::PopID();
}

}
