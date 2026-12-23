#include "app/app.hpp"
#include "app/canvas_tools.hpp"

#include "app/ui_common.hpp"
#include "app/ui_targets.hpp"
#include "core/graph_clipboard.hpp"
#include "core/log.hpp"
#include "core/utf.hpp"

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cstdio>
#include <string>
#include <vector>

namespace nvj {

namespace {

const ImVec4 kGood(0.45f, 0.85f, 0.45f, 1.0f);
const ImVec4 kBad(1.0f, 0.4f, 0.35f, 1.0f);
const ImVec4 kWarn(1.0f, 0.65f, 0.2f, 1.0f);

constexpr float kLabelColumn = 210.0f;
constexpr size_t kTraceRows = 40;

std::string fixed(double value, int digits) {
    char buffer[48];
    std::snprintf(buffer, sizeof(buffer), "%.*f", digits, value);
    return buffer;
}

std::string lowerCase(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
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
    ImGui::TextUnformatted(value.c_str());
    if (color != nullptr) {
        ImGui::PopStyleColor();
    }
}

void warnText(const std::string& text) {
    ImGui::PushStyleColor(ImGuiCol_Text, kWarn);
    ImGui::TextWrapped("%s", text.c_str());
    ImGui::PopStyleColor();
}

const char* typeLabel(EventNodeType type) {
    switch (type) {
    case EventNodeType::Event:
        return tr("Event");
    case EventNodeType::Condition:
        return tr("Condition");
    case EventNodeType::Compare:
        return tr("Compare");
    case EventNodeType::Delay:
        return tr("Delay");
    case EventNodeType::Gate:
        return tr("Gate");
    case EventNodeType::State:
        return tr("State");
    case EventNodeType::Action:
        return tr("Action");
    }
    return "";
}

const char* typeHelp(EventNodeType type) {
    switch (type) {
    case EventNodeType::Event:
        return tr("Starts a chain. It fires when a control changes, on every beat or bar, on a jump in time or when the rules start.");
    case EventNodeType::Condition:
        return tr("Combines two switches with and, or, exactly one, or turns one switch around. It fires when the result changes.");
    case EventNodeType::Compare:
        return tr("Checks the value of an event against a number. It only passes the event on when the check is true.");
    case EventNodeType::Delay:
        return tr("Passes an event on later, after some seconds or beats. A jump in time throws waiting events away.");
    case EventNodeType::Gate:
        return tr("Lets an event through only while a switch is on, or only while it is off.");
    case EventNodeType::State:
        return tr("Remembers things: a latch stays on until it is reset, a toggle flips with every event, a counter fires on every n-th event.");
    case EventNodeType::Action:
        return tr("Moves a control. Hand moves win over the timeline, the timeline wins over this.");
    }
    return "";
}

const char* kindLabel(EventKind kind) {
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
    }
    return "";
}

const char* sourceLabel(EventSource source) {
    switch (source) {
    case EventSource::Any:
        return tr("Anyone");
    case EventSource::Hand:
        return tr("By hand");
    case EventSource::Timeline:
        return tr("From the timeline");
    }
    return "";
}

const char* compareLabel(CompareOp op) {
    switch (op) {
    case CompareOp::Greater:
        return tr("is greater than");
    case CompareOp::GreaterEqual:
        return tr("is at least");
    case CompareOp::Less:
        return tr("is less than");
    case CompareOp::LessEqual:
        return tr("is at most");
    case CompareOp::Equal:
        return tr("equals");
    case CompareOp::NotEqual:
        return tr("differs from");
    }
    return "";
}

const char* logicLabel(LogicOp op) {
    switch (op) {
    case LogicOp::And:
        return tr("Both are on");
    case LogicOp::Or:
        return tr("At least one is on");
    case LogicOp::Xor:
        return tr("Exactly one is on");
    case LogicOp::Not:
        return tr("The switch is off");
    }
    return "";
}

const char* unitLabel(DelayUnit unit) {
    return unit == DelayUnit::Seconds ? tr("Seconds") : tr("Beats");
}

const char* stateModeLabel(StateMode mode) {
    switch (mode) {
    case StateMode::Latch:
        return tr("Latch, on until reset");
    case StateMode::Toggle:
        return tr("Toggle");
    case StateMode::Counter:
        return tr("Counter");
    }
    return "";
}

const char* actionModeLabel(ActionMode mode) {
    switch (mode) {
    case ActionMode::Value:
        return tr("Set a value");
    case ActionMode::Pulse:
        return tr("Pass the value on");
    case ActionMode::Toggle:
        return tr("Switch over");
    case ActionMode::Url:
        return tr("Call a web address");
    }
    return "";
}

const char* whenLabel(ActionWhen when) {
    switch (when) {
    case ActionWhen::Any:
        return tr("Always");
    case ActionWhen::On:
        return tr("Only when on");
    case ActionWhen::Off:
        return tr("Only when off");
    }
    return "";
}

const char* traceLabel(TraceKind kind) {
    switch (kind) {
    case TraceKind::Armed:
        return tr("Started");
    case TraceKind::Stopped:
        return tr("Stopped");
    case TraceKind::Tripped:
        return tr("Stopped: too many events");
    case TraceKind::Pulse:
        return tr("Event");
    case TraceKind::ActionWritten:
        return tr("Action written");
    case TraceKind::ActionDry:
        return tr("Action in dry run");
    case TraceKind::BlockedTimeline:
        return tr("Blocked by the timeline");
    case TraceKind::BlockedHand:
        return tr("Blocked by a hand move");
    case TraceKind::ActionLimit:
        return tr("Action limit reached");
    case TraceKind::Redundant:
        return tr("Already at the value");
    case TraceKind::EventsDropped:
        return tr("Events dropped");
    case TraceKind::QueueFull:
        return tr("Delay queue full");
    case TraceKind::QueueCleared:
        return tr("Delays cleared");
    case TraceKind::Seek:
        return tr("A jump in time");
    case TraceKind::Rebased:
        return tr("Clock re-aligned");
    }
    return "";
}

const char* modeLabel(EventMode mode) {
    switch (mode) {
    case EventMode::Off:
        return tr("Off");
    case EventMode::DryRun:
        return tr("Dry run");
    case EventMode::Live:
        return tr("Live");
    }
    return "";
}

const char* stateLabel(EventState state) {
    switch (state) {
    case EventState::Off:
        return tr("Off");
    case EventState::Invalid:
        return tr("The rules have errors");
    case EventState::Paused:
        return tr("Paused while following the network sync");
    case EventState::Tripped:
        return tr("Stopped: too many events");
    case EventState::DryRun:
        return tr("Dry run");
    case EventState::Live:
        return tr("Live");
    }
    return "";
}

const char* inputName(const EventNode& node, size_t slot) {
    switch (node.type) {
    case EventNodeType::Condition:
        if (node.logic == LogicOp::Not) {
            return tr("Switch");
        }
        return slot == 0 ? tr("First switch") : tr("Second switch");
    case EventNodeType::Gate:
        return slot == 0 ? tr("Event") : tr("Switch");
    case EventNodeType::State:
        return slot == 0 ? tr("Event") : tr("Reset (optional)");
    default:
        return tr("Event");
    }
}

std::string nodeTitle(const EventNode& node) {
    std::string title = "#" + std::to_string(node.id) + "  " + typeLabel(node.type);
    if (!node.label.empty()) {
        title += "  -  " + node.label;
    } else if (node.type == EventNodeType::Event) {
        title += "  -  " + std::string(kindLabel(node.kind));
        if (eventKindNeedsTarget(node.kind) && !node.target.empty()) {
            title += ": " + targetLabelById(node.target);
        }
    } else if (node.type == EventNodeType::Action && !node.target.empty()) {
        title += "  -  " + targetLabelById(node.target);
    }
    return title;
}

ImU32 eventAccent(EventNodeType type) {
    switch (type) {
    case EventNodeType::Event:
        return IM_COL32(70, 120, 170, 255);
    case EventNodeType::Condition:
        return IM_COL32(120, 100, 170, 255);
    case EventNodeType::Compare:
        return IM_COL32(150, 110, 70, 255);
    case EventNodeType::Delay:
        return IM_COL32(90, 140, 110, 255);
    case EventNodeType::Gate:
        return IM_COL32(150, 90, 120, 255);
    case EventNodeType::State:
        return IM_COL32(100, 130, 140, 255);
    case EventNodeType::Action:
        return IM_COL32(170, 90, 70, 255);
    }
    return IM_COL32(90, 90, 100, 255);
}

std::string nodeSubtitle(const EventNode& node) {
    std::string text = "#" + std::to_string(node.id);
    if (!node.label.empty()) {
        return text + "  " + node.label;
    }
    if (node.type == EventNodeType::Event) {
        text += "  " + std::string(kindLabel(node.kind));
    } else if (node.type == EventNodeType::Action && !node.target.empty()) {
        text += "  " + targetLabelById(node.target);
    }
    return text;
}

std::vector<int> eventIdsOf(const EventGraph& graph, const std::vector<int>& indexes) {
    std::vector<int> ids;
    for (int index : indexes) {
        if (index >= 0 && static_cast<size_t>(index) < graph.nodes.size()) {
            ids.push_back(graph.nodes[static_cast<size_t>(index)].id);
        }
    }
    return ids;
}

std::vector<int> eventIndexesOf(const EventGraph& graph, const std::vector<int>& ids) {
    std::vector<int> indexes;
    for (int id : ids) {
        const int index = eventNodeIndex(graph, id);
        if (index >= 0) {
            indexes.push_back(index);
        }
    }
    return indexes;
}

}

void App::updateEvents(double dt) {
    events_.configure(eventModeFromName(settings_.eventMode));
    EventFrame frame;
    frame.dt = dt;
    frame.time = engine_.beatClock().time();
    frame.beat = engine_.beatClock().beat();
    frame.beatsPerBar = engine_.comp.beatsPerBar;
    frame.running = !engine_.paused;
    frame.timecodeValid = sync_.timecodeActive();
    frame.timecodeSeconds = sync_.timecodeSeconds();
    const AudioFeatures& audio = engine_.audio();
    frame.audioBeat = audio.beatNow;
    frame.snare = audio.snareNow;
    frame.hiHat = audio.hatNow;
    frame.buildUp = audio.buildUpNow;
    frame.breakdown = audio.breakdownNow;
    frame.drop = audio.dropNow;
    frame.clockJumps = engine_.beatClock().jumps();
    frame.allowed = !netSync_.suppressesAutomation();
    events_.update(frame);
}

void App::drawEventTargetPick() {
    ui::setNextWindowSize(ImVec2(420.0f, 360.0f), ImGuiCond_Appearing);
    if (!ImGui::BeginPopup("##pickEventTarget")) {
        return;
    }
    const int nodeIndex = eventNodeIndex(eventEdit_, eventPickNode_);
    if (nodeIndex < 0) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return;
    }
    EventNode& node = eventEdit_.nodes[static_cast<size_t>(nodeIndex)];
    ImGui::TextColored(ui::kAccent, "%s", node.type == EventNodeType::Action ? tr("Choose the control to move") : tr("Choose the control to watch"));
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::IsWindowAppearing()) {
        ImGui::SetKeyboardFocusHere();
    }
    ImGui::InputTextWithHint("##eventFilter", tr("Search"), eventFilter_, sizeof(eventFilter_));
    const std::string filter = lowerCase(eventFilter_);
    const auto& targets = controlTargets();
    std::vector<std::pair<int, std::string>> shown;
    for (size_t i = 0; i < targets.size(); ++i) {
        std::string entry = targetLabel(targets[i]);
        if (filter.empty() || lowerCase(entry).find(filter) != std::string::npos || lowerCase(targets[i].id).find(filter) != std::string::npos) {
            shown.emplace_back(static_cast<int>(i), std::move(entry));
        }
    }
    ImGui::BeginChild("##eventPickList", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders);
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(shown.size()));
    while (clipper.Step()) {
        for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
            const auto& entry = shown[static_cast<size_t>(row)];
            const ControlTarget& info = targets[static_cast<size_t>(entry.first)];
            const bool refused = node.type == EventNodeType::Action && info.item == ControlItem::Bpm;
            ImGui::PushID(row);
            ImGui::BeginDisabled(refused);
            if (ImGui::Selectable(entry.second.c_str(), info.id == node.target)) {
                node.target = info.id;
                events_.setGraph(eventEdit_);
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndDisabled();
            if (refused) {
                ImGui::SetItemTooltip("%s", tr("A rule may not change the tempo."));
            }
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
    ImGui::EndPopup();
}

void App::drawEventNode(size_t index, bool& changed) {
    EventNode& node = eventEdit_.nodes[index];
    const auto commitWhenDone = [&]() {
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            changed = true;
        }
    };
    const auto commitNow = [&]() { changed = true; };

    ImGui::TextWrapped("%s", typeHelp(node.type));
    char label[kEventMaxLabel + 1] = {};
    utf::copyTo(label, node.label);
    ImGui::SetNextItemWidth(ui::px(220.0f));
    if (ImGui::InputText(tr("Name"), label, sizeof(label))) {
        node.label = label;
    }
    commitWhenDone();

    switch (node.type) {
    case EventNodeType::Event:
        if (ui::beginCombo(tr("Fires when"), kindLabel(node.kind))) {
            for (int i = 0; i < 8; ++i) {
                const EventKind kind = static_cast<EventKind>(i);
                if (ImGui::Selectable(kindLabel(kind), kind == node.kind)) {
                    node.kind = kind;
                    commitNow();
                }
            }
            ImGui::EndCombo();
        }
        if (eventKindNeedsTarget(node.kind)) {
            rowLabel(tr("Control"));
            const std::string shown = node.target.empty() ? std::string(tr("Choose...")) : targetLabelById(node.target);
            if (ImGui::Button((shown + "##eventTarget").c_str())) {
                eventPickNode_ = node.id;
                eventFilter_[0] = '\0';
                eventPickRequest_ = true;
            }
            if (ui::beginCombo(tr("Moved"), sourceLabel(node.source))) {
                for (int i = 0; i < 3; ++i) {
                    const EventSource source = static_cast<EventSource>(i);
                    if (ImGui::Selectable(sourceLabel(source), source == node.source)) {
                        node.source = source;
                        commitNow();
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::SetItemTooltip("%s", tr("By hand means MIDI, OSC, the web page and the interface. From the timeline means the keyframes and cues. What a rule writes itself never fires an event."));
        }
        ui::sliderFloat(tr("Shortest gap (seconds)"), &node.interval, 0.0f, kEventMaxInterval, "%.2f s", ImGuiSliderFlags_Logarithmic);
        commitWhenDone();
        ImGui::SetItemTooltip("%s", tr("Events that come faster than this are merged. The newest value is kept."));
        break;
    case EventNodeType::Compare:
        if (ui::beginCombo(tr("The value"), compareLabel(node.compare))) {
            for (int i = 0; i < 6; ++i) {
                const CompareOp op = static_cast<CompareOp>(i);
                if (ImGui::Selectable(compareLabel(op), op == node.compare)) {
                    node.compare = op;
                    commitNow();
                }
            }
            ImGui::EndCombo();
        }
        ui::sliderFloat(tr("Number"), &node.constant, 0.0f, 1.0f, "%.3f");
        commitWhenDone();
        break;
    case EventNodeType::Condition:
        if (ui::beginCombo(tr("Result is on when"), logicLabel(node.logic))) {
            for (int i = 0; i < 4; ++i) {
                const LogicOp op = static_cast<LogicOp>(i);
                if (ImGui::Selectable(logicLabel(op), op == node.logic)) {
                    node.logic = op;
                    if (op == LogicOp::Not) {
                        node.in[1] = 0;
                    }
                    commitNow();
                }
            }
            ImGui::EndCombo();
        }
        break;
    case EventNodeType::Delay:
        if (ui::beginCombo(tr("Counted in"), unitLabel(node.unit))) {
            for (int i = 0; i < 2; ++i) {
                const DelayUnit unit = static_cast<DelayUnit>(i);
                if (ImGui::Selectable(unitLabel(unit), unit == node.unit)) {
                    node.unit = unit;
                    node.amount = std::min(node.amount, unit == DelayUnit::Seconds ? static_cast<float>(kEventMaxDelaySeconds) : static_cast<float>(kEventMaxDelayBeats));
                    commitNow();
                }
            }
            ImGui::EndCombo();
        }
        ui::sliderFloat(node.unit == DelayUnit::Seconds ? tr("Wait (seconds)") : tr("Wait (beats)"), &node.amount, 0.0f, node.unit == DelayUnit::Seconds ? static_cast<float>(kEventMaxDelaySeconds) : static_cast<float>(kEventMaxDelayBeats), "%.2f", ImGuiSliderFlags_Logarithmic);
        commitWhenDone();
        ImGui::SetItemTooltip("%s", tr("Beats follow the tempo and stand still while the clock is paused. Seconds keep running."));
        break;
    case EventNodeType::Gate:
        if (ImGui::Checkbox(tr("Let events through while the switch is off"), &node.invert)) {
            commitNow();
        }
        break;
    case EventNodeType::State:
        if (ui::beginCombo(tr("Kind"), stateModeLabel(node.mode))) {
            for (int i = 0; i < 3; ++i) {
                const StateMode mode = static_cast<StateMode>(i);
                if (ImGui::Selectable(stateModeLabel(mode), mode == node.mode)) {
                    node.mode = mode;
                    commitNow();
                }
            }
            ImGui::EndCombo();
        }
        if (node.mode == StateMode::Counter) {
            ui::sliderInt(tr("Fires on every n-th event"), &node.count, kEventMinCount, kEventMaxCount);
            commitWhenDone();
        }
        break;
    case EventNodeType::Action: {
        if (node.action == ActionMode::Url) {
            rowLabel(tr("Web address"));
            char url[kMaxActionUrl + 1];
            utf::copyTo(url, node.target);
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::InputTextWithHint("##eventUrl", "http://...", url, sizeof(url))) {
                node.target = url;
            }
            commitWhenDone();
            ImGui::SetItemTooltip("%s", tr("Calls this address with a GET request when the action runs, for example to switch a light in a home automation system. At most four calls run at the same time."));
        } else {
            rowLabel(tr("Control"));
            const std::string shown = node.target.empty() ? std::string(tr("Choose...")) : targetLabelById(node.target);
            if (ImGui::Button((shown + "##eventTarget").c_str())) {
                eventPickNode_ = node.id;
                eventFilter_[0] = '\0';
                eventPickRequest_ = true;
            }
        }
        if (ui::beginCombo(tr("It does"), actionModeLabel(node.action))) {
            for (int i = 0; i < kActionModeCount; ++i) {
                const ActionMode mode = static_cast<ActionMode>(i);
                if (ImGui::Selectable(actionModeLabel(mode), mode == node.action)) {
                    if ((mode == ActionMode::Url) != (node.action == ActionMode::Url)) {
                        node.target.clear();
                    }
                    node.action = mode;
                    commitNow();
                }
            }
            ImGui::EndCombo();
        }
        if (node.action == ActionMode::Value) {
            ui::sliderFloat(tr("Value"), &node.value, 0.0f, 1.0f, "%.3f");
            commitWhenDone();
        }
        if (ui::beginCombo(tr("Runs"), whenLabel(node.when))) {
            for (int i = 0; i < 3; ++i) {
                const ActionWhen when = static_cast<ActionWhen>(i);
                if (ImGui::Selectable(whenLabel(when), when == node.when)) {
                    node.when = when;
                    commitNow();
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Only when on reacts to events with a value of one half or more, only when off to the others."));
        break;
    }
    }

    const int inputs = eventInputCount(node);
    for (int slot = 0; slot < inputs; ++slot) {
        const EventNode& current = eventEdit_.nodes[index];
        const int wanted = current.in[static_cast<size_t>(slot)];
        std::string preview = tr("(none)");
        const int found = eventNodeIndex(eventEdit_, wanted);
        if (found >= 0) {
            preview = nodeTitle(eventEdit_.nodes[static_cast<size_t>(found)]);
        }
        ImGui::PushID(slot);
        if (ui::beginCombo(inputName(current, static_cast<size_t>(slot)), preview.c_str())) {
            if (ImGui::Selectable(tr("(none)"), wanted == 0)) {
                eventEdit_.nodes[index].in[static_cast<size_t>(slot)] = 0;
                commitNow();
            }
            for (const EventNode& candidate : eventEdit_.nodes) {
                if (!eventInputAllowed(eventEdit_, index, static_cast<size_t>(slot), candidate.id)) {
                    continue;
                }
                ImGui::PushID(candidate.id);
                if (ImGui::Selectable(nodeTitle(candidate).c_str(), candidate.id == wanted)) {
                    eventEdit_.nodes[index].in[static_cast<size_t>(slot)] = candidate.id;
                    commitNow();
                }
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
        ImGui::PopID();
    }
}

void App::drawEventCanvas(bool& changed) {
    if (std::any_of(eventEdit_.nodes.begin(), eventEdit_.nodes.end(), [](const EventNode& n) { return !n.placed; })) {
        eventAutoLayout(eventEdit_, true);
        eventRecorded_ = true;
        changed = true;
        eventCanvas_.fitRequest = true;
    }
    const double now = ImGui::GetTime();
    if (now - eventPasteCheck_ > 0.5) {
        eventPasteCheck_ = now;
        const char* clip = ImGui::GetClipboardText();
        eventPasteReady_ = clip && fragmentKind(clip) == "event";
    }
    const std::vector<GraphIssue> issues = eventGraphIssues(eventEdit_);
    CanvasModel model;
    for (size_t i = 0; i < eventEdit_.nodes.size(); ++i) {
        const EventNode& node = eventEdit_.nodes[i];
        CanvasNodeView view;
        view.title = typeLabel(node.type);
        view.subtitle = nodeSubtitle(node);
        view.x = node.x;
        view.y = node.y;
        for (int slot = 0; slot < eventInputCount(node); ++slot) {
            view.inputs.push_back(inputName(node, static_cast<size_t>(slot)));
            const int from = eventNodeIndex(eventEdit_, node.in[static_cast<size_t>(slot)]);
            if (from >= 0) {
                model.edges.push_back({from, static_cast<int>(i), slot});
            }
        }
        view.output = node.type != EventNodeType::Action;
        view.accent = eventAccent(node.type);
        view.bypass = node.bypass;
        view.canBypass = true;
        for (const GraphIssue& issue : issues) {
            if (issue.node == std::to_string(node.id)) {
                view.severity = std::max(view.severity, issue.level == IssueLevel::Error ? 2 : 1);
                view.note = trMessage(issue.message);
            }
        }
        model.nodes.push_back(std::move(view));
    }
    for (int i = 0; i < 7; ++i) {
        model.addChoices.push_back(typeLabel(static_cast<EventNodeType>(i)));
    }
    model.canAdd = eventEdit_.nodes.size() < kEventMaxNodes;
    model.canComment = eventEdit_.comments.size() < kMaxGraphComments;
    model.canPaste = eventPasteReady_;
    model.canUndo = eventHistory_.canUndo();
    model.canRedo = eventHistory_.canRedo();

    bool undo = false;
    bool redo = false;
    bool layout = false;
    ImGui::BeginDisabled(!model.canUndo);
    if (ImGui::Button(tr("Undo"))) {
        undo = true;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!model.canRedo);
    if (ImGui::Button(tr("Redo"))) {
        redo = true;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button(tr("Arrange the nodes"))) {
        layout = true;
    }
    ImGui::SameLine();
    if (ImGui::Button(tr("Show everything"))) {
        eventCanvas_.fitRequest = true;
    }
    drawCanvasToggles(eventCanvas_.snap, eventCanvas_.overview, eventCanvas_.openFind);
    nextTool(ui::px(60.0f));
    ImGui::TextDisabled("%zu / %zu", eventEdit_.nodes.size(), kEventMaxNodes);
    if (!eventCanvasStatus_.empty() && now < eventCanvasStatusUntil_) {
        ImGui::TextColored(kWarn, "%s", eventCanvasStatus_.c_str());
    }

    const auto before = [this]() {
        eventHistory_.record(eventEdit_);
        eventRecorded_ = true;
        eventGesture_ = true;
    };
    const float height = std::max(ImGui::GetContentRegionAvail().y * 0.0f + ui::px(340.0f), 200.0f);
    CanvasOutput out = drawGraphCanvas("eventCanvas", eventCanvas_, model, eventEdit_.comments, ImVec2(-FLT_MIN, height), before);
    if (out.commentsChanged) {
        changed = true;
    }
    const auto say = [&](const std::string& text) {
        eventCanvasStatus_ = text;
        eventCanvasStatusUntil_ = ImGui::GetTime() + 4.0;
    };
    for (const CanvasMove& move : out.moves) {
        if (move.node >= 0 && static_cast<size_t>(move.node) < eventEdit_.nodes.size()) {
            EventNode& node = eventEdit_.nodes[static_cast<size_t>(move.node)];
            node.x = move.x;
            node.y = move.y;
            node.placed = true;
            changed = true;
        }
    }
    if (out.linkMade && out.linkTo >= 0 && out.linkFrom >= 0 && static_cast<size_t>(out.linkTo) < eventEdit_.nodes.size() && static_cast<size_t>(out.linkFrom) < eventEdit_.nodes.size()) {
        const int sourceId = eventEdit_.nodes[static_cast<size_t>(out.linkFrom)].id;
        if (eventInputAllowed(eventEdit_, static_cast<size_t>(out.linkTo), static_cast<size_t>(out.linkPort), sourceId)) {
            eventEdit_.nodes[static_cast<size_t>(out.linkTo)].in[static_cast<size_t>(out.linkPort)] = sourceId;
            changed = true;
        } else {
            say(tr("These two nodes cannot be connected: the kind does not fit or it would make a loop."));
        }
    }
    if (out.edgeRemoved && out.edgeTo >= 0 && static_cast<size_t>(out.edgeTo) < eventEdit_.nodes.size() && out.edgePort >= 0 && out.edgePort < 2) {
        eventEdit_.nodes[static_cast<size_t>(out.edgeTo)].in[static_cast<size_t>(out.edgePort)] = 0;
        changed = true;
    }
    if (!out.removeNodes.empty()) {
        for (int id : eventIdsOf(eventEdit_, out.removeNodes)) {
            removeEventNode(eventEdit_, id);
        }
        changed = true;
    }
    if (out.addChoice >= 0 && out.addChoice < 7) {
        eventHistory_.record(eventEdit_);
        eventRecorded_ = true;
        if (addEventNode(eventEdit_, static_cast<EventNodeType>(out.addChoice))) {
            EventNode& created = eventEdit_.nodes.back();
            created.x = out.addAt.x;
            created.y = out.addAt.y;
            created.placed = true;
            if (out.addInto.to >= 0 && static_cast<size_t>(out.addInto.to) < eventEdit_.nodes.size() - 1) {
                if (!insertEventNode(eventEdit_, eventEdit_.nodes.size() - 1, static_cast<size_t>(out.addInto.to), static_cast<size_t>(out.addInto.port))) {
                    say(tr("This node does not fit into that wire"));
                }
            } else if (out.addFrom >= 0 && static_cast<size_t>(out.addFrom) < eventEdit_.nodes.size() - 1 && eventInputCount(created) > 0) {
                const int sourceId = eventEdit_.nodes[static_cast<size_t>(out.addFrom)].id;
                if (eventInputAllowed(eventEdit_, eventEdit_.nodes.size() - 1, 0, sourceId)) {
                    created.in[0] = sourceId;
                }
            }
            eventCanvas_.nodes = {static_cast<int>(eventEdit_.nodes.size()) - 1};
            eventCanvas_.comments.clear();
            changed = true;
        }
    }
    if (out.insertNode >= 0 && out.insertInto.to >= 0 && out.insertInto.port >= 0) {
        if (insertEventNode(eventEdit_, static_cast<size_t>(out.insertNode), static_cast<size_t>(out.insertInto.to), static_cast<size_t>(out.insertInto.port))) {
            say(tr("Inserted into the wire"));
            changed = true;
        } else {
            say(tr("This node does not fit into that wire"));
        }
    }
    if (!out.bypassNodes.empty()) {
        EventGraph work = eventEdit_;
        bool on = false;
        for (const int index : out.bypassNodes) {
            on = on || !work.nodes[static_cast<size_t>(index)].bypass;
        }
        for (const int index : out.bypassNodes) {
            work.nodes[static_cast<size_t>(index)].bypass = on;
        }
        if (on && compileEventGraph(eventEdit_).valid() && !compileEventGraph(work).valid()) {
            say(tr("These nodes cannot be bypassed here, the nodes after them need what they give."));
        } else {
            eventHistory_.record(eventEdit_);
            eventRecorded_ = true;
            eventEdit_ = std::move(work);
            say(on ? tr("Passing the first input through") : tr("Bypass off"));
            changed = true;
        }
    }
    const std::vector<int> selectedIds = eventIdsOf(eventEdit_, eventCanvas_.nodes);
    if (out.copy || out.cut) {
        if (selectedIds.empty() && eventCanvas_.comments.empty()) {
            say(tr("Select nodes first."));
        } else {
            ImGui::SetClipboardText(copyEventFragment(eventEdit_, selectedIds, eventCanvas_.comments).c_str());
            eventPasteReady_ = true;
            if (out.cut) {
                eventHistory_.record(eventEdit_);
                eventRecorded_ = true;
                for (int id : selectedIds) {
                    removeEventNode(eventEdit_, id);
                }
                for (int cid : eventCanvas_.comments) {
                    removeGraphComment(eventEdit_.comments, cid);
                }
                eventCanvas_.nodes.clear();
                eventCanvas_.comments.clear();
                changed = true;
            }
        }
    }
    if (out.duplicate && (!selectedIds.empty() || !eventCanvas_.comments.empty())) {
        const std::string fragment = copyEventFragment(eventEdit_, selectedIds, eventCanvas_.comments);
        float minX = 1.0e9f;
        float minY = 1.0e9f;
        for (int id : selectedIds) {
            const EventNode& node = eventEdit_.nodes[static_cast<size_t>(eventNodeIndex(eventEdit_, id))];
            minX = std::min(minX, node.x);
            minY = std::min(minY, node.y);
        }
        for (int cid : eventCanvas_.comments) {
            const GraphComment* c = findGraphComment(eventEdit_.comments, cid);
            if (c) {
                minX = std::min(minX, c->x);
                minY = std::min(minY, c->y);
            }
        }
        out.paste = true;
        out.pasteAt = ImVec2(minX + 40.0f, minY + 40.0f);
        const PasteResult duplicate = [&]() {
            EventGraph work = eventEdit_;
            return pasteEventFragment(work, fragment, out.pasteAt.x, out.pasteAt.y);
        }();
        if (duplicate.ok) {
            eventHistory_.record(eventEdit_);
            eventRecorded_ = true;
            const PasteResult done = pasteEventFragment(eventEdit_, fragment, out.pasteAt.x, out.pasteAt.y);
            eventCanvas_.nodes = eventIndexesOf(eventEdit_, done.nodes);
            eventCanvas_.comments = done.comments;
            changed = true;
        } else {
            say(trMessage(duplicate.error));
        }
        out.paste = false;
    }
    if (out.paste) {
        const char* clip = ImGui::GetClipboardText();
        EventGraph work = eventEdit_;
        const PasteResult result = pasteEventFragment(work, clip ? clip : "", out.pasteAt.x, out.pasteAt.y);
        if (result.ok) {
            eventHistory_.record(eventEdit_);
            eventRecorded_ = true;
            eventEdit_ = std::move(work);
            eventCanvas_.nodes = eventIndexesOf(eventEdit_, result.nodes);
            eventCanvas_.comments = result.comments;
            changed = true;
            if (result.skipped > 0) {
                say(tr("Some parts could not be pasted."));
            }
        } else {
            say(trMessage(result.error));
        }
    }
    undo = undo || out.undo;
    redo = redo || out.redo;
    if (undo && eventHistory_.undo(eventEdit_)) {
        eventRecorded_ = true;
        changed = true;
        eventCanvas_.nodes.clear();
        eventCanvas_.comments.clear();
    } else if (redo && eventHistory_.redo(eventEdit_)) {
        eventRecorded_ = true;
        changed = true;
        eventCanvas_.nodes.clear();
        eventCanvas_.comments.clear();
    }
    if (layout || out.layout) {
        eventHistory_.record(eventEdit_);
        eventRecorded_ = true;
        eventAutoLayout(eventEdit_, false);
        eventCanvas_.fitRequest = true;
        changed = true;
    }
    if (eventCanvas_.nodes.size() == 1 && static_cast<size_t>(eventCanvas_.nodes[0]) < eventEdit_.nodes.size()) {
        const size_t index = static_cast<size_t>(eventCanvas_.nodes[0]);
        ImGui::PushID(eventEdit_.nodes[index].id);
        ImGui::SeparatorText(nodeTitle(eventEdit_.nodes[index]).c_str());
        drawEventNode(index, changed);
        ImGui::PopID();
    } else {
        ImGui::TextDisabled("%s", tr("Click a node to edit it. Right click on empty space adds a node or a comment."));
    }
}

void App::drawEventWindow() {
    if (!eventsOpen_) {
        return;
    }
    ui::setNextWindowSize(ImVec2(680.0f, 780.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("Event automation")) + "###eventWindow";
    if (!ui::beginTool(title.c_str(), &eventsOpen_)) {
        ImGui::End();
        return;
    }
    EventRunner& runner = events_.runner();
    if (!ImGui::IsAnyItemActive() && !ImGui::IsPopupOpen("##pickEventTarget") && !(eventEdit_ == events_.graph())) {
        eventEdit_ = events_.graph();
    }
    if (!eventGesture_ && !ImGui::IsAnyItemActive() && !ImGui::IsMouseDown(ImGuiMouseButton_Left) && !(eventBefore_ == eventEdit_)) {
        eventBefore_ = eventEdit_;
    }

    ImGui::TextWrapped("%s", tr("Rules that react to events and move controls: a beat, a bar, a control that moves, a jump in time. They use the same controls as MIDI, OSC and the timeline. Off by default. What you move by hand always wins, then the timeline, then these rules."));

    const EventMode mode = eventModeFromName(settings_.eventMode);
    if (ui::section(tr("Mode"))) {
        if (ui::beginCombo(tr("Run the rules"), modeLabel(mode))) {
            for (const EventMode choice : {EventMode::Off, EventMode::DryRun, EventMode::Live}) {
                if (ImGui::Selectable(modeLabel(choice), choice == mode)) {
                    settings_.eventMode = eventModeName(choice);
                    saveSettings(settings_);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Off does nothing. Dry run follows the rules and only lists what would happen, nothing is moved. Live moves the controls."));
        if (mode == EventMode::Live) {
            warnText(tr("Live: the rules move controls. A control you move by hand is left alone until you give it back."));
        }
    }

    if (ui::section(tr("Status"))) {
        const EventState state = runner.state();
        const ImVec4* stateColor = state == EventState::Live || state == EventState::DryRun ? &kGood : (state == EventState::Off ? nullptr : &kWarn);
        valueRow(tr("State"), stateLabel(state), stateColor);
        const EventCounters& counters = runner.counters();
        if (mode != EventMode::Off) {
            valueRow(tr("Events"), std::to_string(counters.eventPulses));
            valueRow(tr("Actions written"), std::to_string(counters.actionsWritten));
            valueRow(tr("Actions in dry run"), std::to_string(counters.actionsDry));
            valueRow(tr("Blocked by the timeline"), std::to_string(counters.blockedTimeline));
            valueRow(tr("Blocked by a hand move"), std::to_string(counters.blockedHand));
            valueRow(tr("Already at the value"), std::to_string(counters.redundant));
            const unsigned long long dropped = counters.droppedRate + counters.droppedBudget + counters.droppedActions + counters.droppedQueue + counters.droppedWrites;
            valueRow(tr("Dropped because of limits"), std::to_string(dropped), dropped > 0 ? &kWarn : nullptr);
            valueRow(tr("Waiting delays"), std::to_string(runner.queueLength()));
            valueRow(tr("Controls left to your hand"), std::to_string(runner.overriddenCount()));
        }
        if (state == EventState::Paused) {
            warnText(tr("This PC follows the controls of another PC, so its own rules wait. They start again when the sync ends."));
        }
        if (state == EventState::Tripped) {
            warnText(tr("The rules were stopped because more events came than the limits allow for a longer time. Look at the log, fix the cause, then start them again."));
        }
        ImGui::BeginDisabled(mode == EventMode::Off);
        if (ImGui::Button(tr("Start again"))) {
            runner.rearm();
        }
        ImGui::SetItemTooltip("%s", tr("Clears a stop caused by too many events and starts the rules fresh."));
        ImGui::SameLine();
        ImGui::BeginDisabled(runner.overriddenCount() == 0);
        if (ImGui::Button(tr("Give controls back"))) {
            runner.releaseAll();
        }
        ImGui::SetItemTooltip("%s", tr("Lets the rules move controls again that you moved by hand."));
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button(tr("Clear the log"))) {
            runner.clearTrace();
        }
        ImGui::EndDisabled();
    }

    if (ui::section(tr("Rules"))) {
        const EventPlan& plan = runner.plan();
        if (!plan.valid()) {
            for (const std::string& error : plan.errors) {
                warnText(trMessage(error));
            }
        }
        bool changed = false;
        if (ImGui::RadioButton(tr("List"), !eventCanvasView_)) {
            eventCanvasView_ = false;
        }
        ImGui::SameLine();
        if (ImGui::RadioButton(tr("Canvas"), eventCanvasView_)) {
            eventCanvasView_ = true;
            eventCanvas_.fitRequest = true;
        }
        int removeId = 0;
        if (eventCanvasView_) {
            drawEventCanvas(changed);
        }
        for (size_t i = 0; i < (eventCanvasView_ ? 0 : eventEdit_.nodes.size()); ++i) {
            const int id = eventEdit_.nodes[i].id;
            ImGui::PushID(id);
            const std::string header = nodeTitle(eventEdit_.nodes[i]) + "###node";
            if (eventsExpandAll_) {
                ImGui::SetNextItemOpen(true, ImGuiCond_Always);
            }
            if (ImGui::CollapsingHeader(header.c_str())) {
                ImGui::Indent();
                drawEventNode(i, changed);
                if (ImGui::Button(tr("Remove this node"))) {
                    removeId = id;
                }
                ImGui::Unindent();
            }
            ImGui::PopID();
        }
        if (removeId != 0) {
            eventHistory_.record(eventEdit_);
            eventRecorded_ = true;
            removeEventNode(eventEdit_, removeId);
            changed = true;
        }
        if (!eventCanvasView_) {
            ImGui::BeginDisabled(eventEdit_.nodes.size() >= kEventMaxNodes);
            if (ImGui::Button(tr("Add a node..."))) {
                ImGui::OpenPopup("##addEventNode");
            }
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::TextDisabled("%zu / %zu", eventEdit_.nodes.size(), kEventMaxNodes);
        }
        if (ImGui::BeginPopup("##addEventNode")) {
            for (int i = 0; i < 7; ++i) {
                const EventNodeType type = static_cast<EventNodeType>(i);
                if (ImGui::MenuItem(typeLabel(type))) {
                    eventHistory_.record(eventEdit_);
                    eventRecorded_ = true;
                    if (addEventNode(eventEdit_, type)) {
                        changed = true;
                    }
                }
                ImGui::SetItemTooltip("%s", typeHelp(type));
            }
            ImGui::EndPopup();
        }
        if (eventPickRequest_) {
            eventPickRequest_ = false;
            ImGui::OpenPopup("##pickEventTarget");
        }
        drawEventTargetPick();
        if (changed) {
            if (!eventRecorded_ && !eventGesture_) {
                eventHistory_.record(eventBefore_);
            }
            eventGesture_ = true;
            events_.setGraph(eventEdit_);
        }
        eventRecorded_ = false;
        if (eventGesture_ && !ImGui::IsAnyItemActive() && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            eventGesture_ = false;
            eventBefore_ = eventEdit_;
        }
    }

    if (ui::section(tr("Debug view"))) {
        if (eventEdit_.nodes.empty() || !(eventEdit_ == events_.graph())) {
            ImGui::TextDisabled("%s", tr("Nothing to show yet."));
        } else if (ImGui::BeginTable("##eventStats", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableSetupColumn(tr("Node"));
            ImGui::TableSetupColumn(tr("Events"));
            ImGui::TableSetupColumn(tr("Last value"));
            ImGui::TableSetupColumn(tr("Switch"));
            ImGui::TableSetupColumn(tr("Last seen"));
            ImGui::TableHeadersRow();
            const double wall = runner.wallTime();
            for (size_t i = 0; i < events_.graph().nodes.size(); ++i) {
                const EventNode& node = events_.graph().nodes[i];
                const EventNodeStats& stats = runner.stats(i);
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(nodeTitle(node).c_str());
                ImGui::TableNextColumn();
                ImGui::Text("%llu", stats.pulses);
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(stats.lastTime < 0.0 ? "-" : fixed(stats.lastValue, 3).c_str());
                ImGui::TableNextColumn();
                if (eventNodeGivesLevel(node)) {
                    ImGui::TextColored(stats.level ? kGood : ImGui::GetStyle().Colors[ImGuiCol_TextDisabled], "%s", stats.level ? tr("On") : tr("Off"));
                } else {
                    ImGui::TextDisabled("-");
                }
                ImGui::TableNextColumn();
                if (stats.lastTime < 0.0) {
                    ImGui::TextDisabled("%s", tr("never"));
                } else {
                    ImGui::TextUnformatted((fixed(std::max(wall - stats.lastTime, 0.0), 1) + " s").c_str());
                }
            }
            ImGui::EndTable();
        }
    }

    if (ui::section(tr("Log"))) {
        if (runner.traceCount() == 0) {
            ImGui::TextDisabled("%s", tr("Nothing logged yet."));
        } else if (ImGui::BeginTable("##eventTrace", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableSetupColumn(tr("Age"));
            ImGui::TableSetupColumn(tr("What"));
            ImGui::TableSetupColumn(tr("Node"));
            ImGui::TableSetupColumn(tr("Value"));
            ImGui::TableHeadersRow();
            const double wall = runner.wallTime();
            size_t shownRows = 0;
            for (size_t i = runner.traceCount(); i > 0 && shownRows < kTraceRows; --i, ++shownRows) {
                const TraceEntry& entry = runner.traceAt(i - 1);
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::TextDisabled("%s", (fixed(std::max(wall - entry.time, 0.0), 1) + " s").c_str());
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(traceLabel(entry.kind));
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(entry.node > 0 ? ("#" + std::to_string(entry.node)).c_str() : "-");
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(fixed(entry.value, 3).c_str());
            }
            ImGui::EndTable();
        }
        ImGui::Spacing();
        ImGui::TextDisabled("%s", tr("The rules are saved as events.json in the user data folder."));
    }
    ImGui::End();
}

}
