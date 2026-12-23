#include "app/app.hpp"

#include "app/ui_common.hpp"
#include "app/ui_targets.hpp"
#include "control/knob_host.hpp"
#include "core/modulation.hpp"
#include "core/utf.hpp"

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace nvj {

namespace {

const ImVec4 kKnobWarn(1.0f, 0.65f, 0.2f, 1.0f);
const ImVec4 kKnobBad(1.0f, 0.4f, 0.35f, 1.0f);

std::string lowerText(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

const char* scopeLabel(KnobScope scope) {
    switch (scope) {
    case KnobScope::Deck:
        return tr("Deck");
    case KnobScope::Layer:
        return tr("Layer");
    case KnobScope::Master:
        return tr("Master");
    case KnobScope::Group:
        return tr("Group");
    case KnobScope::Clip:
        return tr("Clip");
    default:
        return tr("Project");
    }
}

const char* statusLabel(KnobStatus status) {
    switch (status) {
    case KnobStatus::Overridden:
        return tr("Moved by hand");
    case KnobStatus::Inactive:
        return tr("Waits for its deck");
    case KnobStatus::Unusable:
        return tr("Cannot be moved");
    case KnobStatus::OutOfScope:
        return tr("Outside the scope");
    case KnobStatus::Loop:
        return tr("Would loop");
    case KnobStatus::Taken:
        return tr("Another knob moves it");
    case KnobStatus::Held:
        return tr("The timeline moves it");
    case KnobStatus::Paused:
        return tr("Paused");
    default:
        return nullptr;
    }
}

const char* refusalLabel(BindingRefusal refusal) {
    switch (refusal) {
    case BindingRefusal::Scope:
        return tr("This control is outside the scope of the knob.");
    case BindingRefusal::Loop:
        return tr("A knob cannot move itself, or a knob that moves it back.");
    case BindingRefusal::Taken:
        return tr("Another knob already moves this control.");
    case BindingRefusal::Full:
        return tr("A knob moves up to 16 controls.");
    case BindingRefusal::Duplicate:
        return tr("This knob already moves this control.");
    default:
        return tr("This control cannot be added.");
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

std::string knobTitle(const Knob& knob, int index) {
    if (!knob.name.empty()) {
        return std::to_string(index + 1) + "  " + knob.name;
    }
    return std::string(tr("Macro")) + " " + std::to_string(index + 1);
}

bool sourceChoice(int band, unsigned inputMask, int current) {
    if (band == current || band == BandOff) {
        return true;
    }
    if (isAudioInputSource(band)) {
        return ((inputMask >> static_cast<unsigned>(audioInputBandOffset(band) / kInputBandCount)) & 1u) != 0u;
    }
    if (band >= BandRemote1 && band <= BandRemote8) {
        return remoteBandVisible(band, current);
    }
    return isAudioSource(band) || (band >= BandLfo1 && band <= BandLfo4) || band == BandBeat || band == BandBar;
}

const char* sourceLabel(int band) {
    return band == BandOff ? tr("Hand, MIDI, OSC or timeline") : tr(audioBandName(band));
}

}

void App::updateKnobs(double) {
    KnobSet& knobs = engine_.comp.modulators.knobs;
    if (!knobsInUse(knobs)) {
        knobs_.idle();
        return;
    }
    ControlKnobHost host(
        control_, [this](int band) { return engine_.sourceValue(band); }, [this](const std::string& id) { return timelineHolds(timeline_.runner(), timeline_.timeline(), id); });
    knobs_.update(knobs, engine_.comp.activeDeck, !netSync_.suppressesAutomation(), host);
}

void App::drawKnobCurve(int knobIndex, size_t bindingIndex) {
    Knob& knob = engine_.comp.modulators.knobs[static_cast<size_t>(knobIndex)];
    KnobBinding& binding = knob.bindings[bindingIndex];
    const float width = std::max(ImGui::GetContentRegionAvail().x - ui::px(8.0f), ui::px(120.0f));
    const ImVec2 size(width, ui::px(130.0f));
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##curve", size);
    const bool hovered = ImGui::IsItemHovered();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const auto toScreen = [&](double x, float y) { return ImVec2(origin.x + static_cast<float>(x) * size.x, origin.y + (1.0f - y) * size.y); };

    std::vector<Keyframe> keys = binding.curve.empty() ? straightCurve() : binding.curve;
    ImGuiIO& io = ImGui::GetIO();
    const float reach = ui::px(9.0f);
    const auto pick = [&]() {
        int best = -1;
        float bestDistance = reach * reach;
        for (size_t i = 0; i < keys.size(); ++i) {
            const ImVec2 point = toScreen(keys[i].seconds, keys[i].value);
            const float dx = point.x - io.MousePos.x;
            const float dy = point.y - io.MousePos.y;
            const float distance = dx * dx + dy * dy;
            if (distance <= bestDistance) {
                bestDistance = distance;
                best = static_cast<int>(i);
            }
        }
        return best;
    };

    if (ImGui::IsItemActivated()) {
        const int hit = pick();
        if (hit >= 0) {
            knobCurveSelected_ = hit;
            knobCurveDrag_ = hit;
        } else if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && keys.size() < kMaxCurveKeys) {
            Keyframe added;
            added.seconds = std::clamp(static_cast<double>((io.MousePos.x - origin.x) / size.x), 0.0, 1.0);
            added.value = std::clamp(1.0f - (io.MousePos.y - origin.y) / size.y, 0.0f, 1.0f);
            added.shape = KeyShape::Linear;
            keys.push_back(added);
            std::stable_sort(keys.begin(), keys.end(), [](const Keyframe& a, const Keyframe& b) { return a.seconds < b.seconds; });
            for (size_t i = 0; i < keys.size(); ++i) {
                if (keys[i].seconds == added.seconds && keys[i].value == added.value) {
                    knobCurveSelected_ = static_cast<int>(i);
                    knobCurveDrag_ = static_cast<int>(i);
                }
            }
            binding.curve = keys;
        }
    }
    if (knobCurveDrag_ >= 0 && ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left) && static_cast<size_t>(knobCurveDrag_) < keys.size()) {
        const size_t d = static_cast<size_t>(knobCurveDrag_);
        const float y = std::clamp(1.0f - (io.MousePos.y - origin.y) / size.y, 0.0f, 1.0f);
        if (d > 0 && d + 1 < keys.size()) {
            const double x = static_cast<double>((io.MousePos.x - origin.x) / size.x);
            keys[d].seconds = std::clamp(x, keys[d - 1].seconds + kMinCurveGap, keys[d + 1].seconds - kMinCurveGap);
        }
        keys[d].value = y;
        binding.curve = keys;
    }
    if (ImGui::IsItemDeactivated()) {
        knobCurveDrag_ = -1;
        normalizeCurve(binding.curve);
        keys = binding.curve.empty() ? straightCurve() : binding.curve;
        knobCurveSelected_ = std::clamp(knobCurveSelected_, 0, static_cast<int>(keys.size()) - 1);
    }
    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
        const int hit = pick();
        if (hit > 0 && static_cast<size_t>(hit) + 1 < keys.size()) {
            keys.erase(keys.begin() + hit);
            binding.curve = keys;
            normalizeCurve(binding.curve);
            keys = binding.curve.empty() ? straightCurve() : binding.curve;
            knobCurveSelected_ = 0;
        }
    }
    knobCurveSelected_ = std::clamp(knobCurveSelected_, 0, static_cast<int>(keys.size()) - 1);

    draw->AddRectFilled(origin, ImVec2(origin.x + size.x, origin.y + size.y), IM_COL32(18, 18, 20, 255));
    for (int q = 1; q < 4; ++q) {
        const float f = static_cast<float>(q) * 0.25f;
        draw->AddLine(ImVec2(origin.x + size.x * f, origin.y), ImVec2(origin.x + size.x * f, origin.y + size.y), IM_COL32(48, 48, 52, 255));
        draw->AddLine(ImVec2(origin.x, origin.y + size.y * f), ImVec2(origin.x + size.x, origin.y + size.y * f), IM_COL32(48, 48, 52, 255));
    }
    draw->AddRect(origin, ImVec2(origin.x + size.x, origin.y + size.y), IM_COL32(90, 90, 96, 255));
    const ImU32 line = ImGui::GetColorU32(ui::kAccent);
    ImVec2 previous = toScreen(0.0, curveValue(keys, 0.0f));
    for (int step = 1; step <= 64; ++step) {
        const float x = static_cast<float>(step) / 64.0f;
        const ImVec2 next = toScreen(static_cast<double>(x), curveValue(keys, x));
        draw->AddLine(previous, next, line, 2.0f);
        previous = next;
    }
    for (size_t i = 0; i < keys.size(); ++i) {
        const ImVec2 point = toScreen(keys[i].seconds, keys[i].value);
        const bool selected = static_cast<int>(i) == knobCurveSelected_;
        draw->AddCircleFilled(point, ui::px(selected ? 5.0f : 4.0f), selected ? IM_COL32(255, 255, 255, 255) : line);
        draw->AddCircle(point, ui::px(selected ? 5.0f : 4.0f), IM_COL32(0, 0, 0, 255));
    }
    const float input = knobs_.lastInput(knobIndex);
    const ImVec2 top = toScreen(static_cast<double>(input), 1.0f);
    draw->AddLine(top, ImVec2(top.x, origin.y + size.y), IM_COL32(120, 200, 255, 200));
    const ImVec2 mark = toScreen(static_cast<double>(input), curveValue(keys, input));
    draw->AddCircleFilled(mark, ui::px(3.0f), IM_COL32(120, 200, 255, 255));

    const KeyShape shape = keys[static_cast<size_t>(knobCurveSelected_)].shape;
    if (static_cast<size_t>(knobCurveSelected_) + 1 < keys.size()) {
        ImGui::SetNextItemWidth(ui::px(110.0f));
        if (ui::beginCombo(tr("Shape to the next point"), shapeLabel(shape))) {
            for (const KeyShape choice : {KeyShape::Linear, KeyShape::Smooth, KeyShape::Hold}) {
                if (ImGui::Selectable(shapeLabel(choice), choice == shape)) {
                    keys[static_cast<size_t>(knobCurveSelected_)].shape = choice;
                    binding.curve = keys;
                    normalizeCurve(binding.curve);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
    }
    if (!binding.curve.empty() && ImGui::SmallButton(trId("Straight line", "knobStraight"))) {
        binding.curve.clear();
        knobCurveSelected_ = 0;
    }
    ImGui::SetItemTooltip("%s", tr("Drag a point to bend the curve. Double click to add a point. Right click a point to remove it. The first and the last point stay at the ends."));
    char readout[64];
    std::snprintf(readout, sizeof(readout), "%.2f > %.2f", input, bindingValue(binding, input));
    ImGui::SameLine();
    ImGui::TextDisabled("%s", readout);
}

void App::drawKnobTargetPick() {
    ui::setNextWindowSize(ImVec2(420.0f, 360.0f), ImGuiCond_Appearing);
    if (!ImGui::BeginPopup("##pickKnobTarget")) {
        return;
    }
    KnobSet& knobs = engine_.comp.modulators.knobs;
    const int knob = std::clamp(knobPick_, 0, kKnobCount - 1);
    ImGui::TextColored(ui::kAccent, "%s", tr("Choose the control this knob moves"));
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::IsWindowAppearing()) {
        ImGui::SetKeyboardFocusHere();
    }
    ImGui::InputTextWithHint("##knobFilter", tr("Search"), knobFilter_, sizeof(knobFilter_));
    const std::string filter = lowerText(knobFilter_);
    const auto& targets = controlTargets();
    std::vector<std::pair<int, std::string>> shown;
    for (size_t i = 0; i < targets.size(); ++i) {
        std::string entry = targetLabel(targets[i]);
        if (filter.empty() || lowerText(entry).find(filter) != std::string::npos || lowerText(targets[i].id).find(filter) != std::string::npos) {
            shown.emplace_back(static_cast<int>(i), std::move(entry));
        }
    }
    ImGui::BeginChild("##knobPickList", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders);
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(shown.size()));
    while (clipper.Step()) {
        for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
            const auto& entry = shown[static_cast<size_t>(row)];
            const ControlTarget& info = targets[static_cast<size_t>(entry.first)];
            const bool usable = knobTargetUsable(info.id);
            const BindingRefusal refusal = usable ? checkNewBinding(knobs, knob, info.id) : BindingRefusal::None;
            const bool blocked = !usable || refusal != BindingRefusal::None;
            ImGui::PushID(row);
            ImGui::BeginDisabled(blocked);
            if (ImGui::Selectable(entry.second.c_str(), false)) {
                BindingRefusal why = BindingRefusal::None;
                if (addBinding(knobs, knob, info.id, &why)) {
                    ImGui::CloseCurrentPopup();
                } else {
                    toast(refusalLabel(why));
                }
            }
            ImGui::EndDisabled();
            if (blocked) {
                ImGui::SetItemTooltip("%s", usable ? refusalLabel(refusal) : tr("Triggers and the tempo cannot be moved by a knob."));
            }
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
    ImGui::EndPopup();
}

void App::drawScopedKnobs(KnobScope scope, int index) {
    const KnobSet& knobs = engine_.comp.modulators.knobs;
    bool any = false;
    for (int i = 0; i < kKnobCount; ++i) {
        const Knob& knob = knobs[static_cast<size_t>(i)];
        if (knob.scope != scope || knob.scopeIndex != index || knobIsDefault(knob)) {
            continue;
        }
        const int target = controlTargetIndex("macro/" + std::to_string(i + 1));
        if (target < 0) {
            continue;
        }
        if (any) {
            ImGui::SameLine();
        }
        any = true;
        ImGui::PushID(i);
        float value = control_.router().value(target);
        ImGui::BeginGroup();
        ImGui::BeginDisabled(engine_.viewingPreparedDeck());
        if (ImGui::VSliderFloat("##scopedKnob", ImVec2(ui::px(34.0f), ui::px(70.0f)), &value, 0.0f, 1.0f, "")) {
            control_.router().set(target, value, false);
        }
        ImGui::EndDisabled();
        const std::string name = knob.name.empty() ? std::string(tr("Knob")) + " " + std::to_string(i + 1) : knob.name;
        ImGui::TextUnformatted(utf::cut(name, 8).c_str());
        ImGui::EndGroup();
        ImGui::SetItemTooltip("%s  %.2f", name.c_str(), value);
        ImGui::PopID();
    }
    if (scope == KnobScope::Project || scope == KnobScope::Master) {
        return;
    }
    const int owned = knobsOwnedBy(knobs, scope, index);
    const int free = freeKnob(knobs);
    if (owned < kKnobsPerOwner && free >= 0) {
        if (any) {
            ImGui::SameLine();
        }
        ImGui::PushID(static_cast<int>(scope) * 1000 + index);
        if (ImGui::SmallButton(trId("+ Knob", "addScopedKnob"))) {
            Knob& made = engine_.comp.modulators.knobs[static_cast<size_t>(free)];
            made = Knob{};
            made.scope = scope;
            made.scopeIndex = index;
            made.name = std::string(tr("Knob")) + " " + std::to_string(owned + 1);
            normalizeKnob(made);
            dashboardOpen_ = true;
            dashboardUsedOnly_ = false;
            dashboardPage_ = free / kKnobPage;
        }
        ImGui::SetItemTooltip("%s", tr("Adds a knob that belongs to this place and opens it in the dashboard. Up to eight per layer, group or clip."));
        ImGui::PopID();
    }
}

void App::drawDashboardWindow() {
    if (!dashboardOpen_) {
        return;
    }
    ui::setNextWindowSize(ImVec2(660.0f, 800.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("Dashboard")) + "###dashboardWindow";
    if (!ui::beginTool(title.c_str(), &dashboardOpen_)) {
        ImGui::End();
        return;
    }
    KnobSet& knobs = engine_.comp.modulators.knobs;
    ImGui::TextWrapped("%s", tr("64 named knobs in pages of eight. A knob belongs to the whole project, a deck, a layer, a group or a clip, and each of them can have eight of its own. One knob moves any number of controls, each with its own range, direction and curve. What you move by hand always wins, then the timeline, then the knobs."));
    for (int page = 0; page < kKnobCount / kKnobPage; ++page) {
        if (page > 0) {
            ImGui::SameLine();
        }
        int used = 0;
        for (int k = page * kKnobPage; k < (page + 1) * kKnobPage; ++k) {
            used += knobIsDefault(knobs[static_cast<size_t>(k)]) ? 0 : 1;
        }
        const std::string label = std::to_string(page * kKnobPage + 1) + "-" + std::to_string((page + 1) * kKnobPage) + (used > 0 ? "*" : "") + "###knobPage" + std::to_string(page);
        if (ImGui::RadioButton(label.c_str(), dashboardPage_ == page && !dashboardUsedOnly_)) {
            dashboardPage_ = page;
            dashboardUsedOnly_ = false;
        }
    }
    ImGui::SameLine();
    if (ImGui::RadioButton(trId("In use", "knobUsedOnly"), dashboardUsedOnly_)) {
        dashboardUsedOnly_ = true;
    }
    ImGui::SetItemTooltip("%s", tr("Shows every knob that has a name, a scope, a source or a control. A star marks a page with knobs in use."));
    if (knobs_.overriddenCount() > 0) {
        ImGui::PushStyleColor(ImGuiCol_Text, kKnobWarn);
        ImGui::TextWrapped("%s", tr("Controls you moved by hand stay with you until you give them back."));
        ImGui::PopStyleColor();
        if (ImGui::SmallButton(trId("Give back all", "knobGiveAll"))) {
            knobs_.releaseAll();
        }
    }
    ImGui::Spacing();

    for (int i = 0; i < kKnobCount; ++i) {
        Knob& knob = knobs[static_cast<size_t>(i)];
        if (dashboardUsedOnly_ ? knobIsDefault(knob) : i / kKnobPage != dashboardPage_) {
            continue;
        }
        ImGui::PushID(i);
        const std::string header = knobTitle(knob, i) + "###knob" + std::to_string(i);
        if (dashboardExpandAll_) {
            ImGui::SetNextItemOpen(true);
        }
        if (ui::collapsingHeader(header.c_str())) {
            ui::sliderFloat(tr("Value"), &engine_.comp.modulators.macros[static_cast<size_t>(i)], 0.0f, 1.0f, "%.2f");
            ImGui::SetItemTooltip("%s", tr("The value of the knob. MIDI, OSC and the timeline move it through the control macro/N."));

            char name[kMaxKnobName + 1] = {};
            utf::copyTo(name, knob.name);
            ImGui::SetNextItemWidth(ui::px(220.0f));
            if (ImGui::InputText(tr("Name"), name, sizeof(name))) {
                knob.name = name;
            }
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                normalizeKnob(knob);
            }

            ImGui::SetNextItemWidth(ui::px(140.0f));
            if (ui::beginCombo(tr("Scope"), scopeLabel(knob.scope))) {
                for (int s = 0; s < kKnobScopeCount; ++s) {
                    const KnobScope scope = static_cast<KnobScope>(s);
                    if (ImGui::Selectable(scopeLabel(scope), scope == knob.scope)) {
                        knob.scope = scope;
                        normalizeKnob(knob);
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::SetItemTooltip("%s", tr("Project: any control, always on. Deck: any control, only while that deck is shown. Layer: only the controls of that layer. Master: only the master and the mixer. Group and Clip: the knob also shows at the top of that group or clip."));
            if (knob.scope == KnobScope::Group) {
                ImGui::SameLine();
                ImGui::SetNextItemWidth(ui::px(70.0f));
                const std::string current = std::to_string(knob.scopeIndex + 1);
                if (ui::beginCombo("##knobGroup", current.c_str())) {
                    for (int n = 0; n < kGroupCount; ++n) {
                        if (ImGui::Selectable(std::to_string(n + 1).c_str(), n == knob.scopeIndex)) {
                            knob.scopeIndex = n;
                        }
                    }
                    ImGui::EndCombo();
                }
            } else if (knob.scope == KnobScope::Clip) {
                int layer = knob.scopeIndex / kColumnCount + 1;
                int column = knob.scopeIndex % kColumnCount + 1;
                ImGui::SameLine();
                ImGui::SetNextItemWidth(ui::px(90.0f));
                bool moved = ImGui::SliderInt("##knobClipLayer", &layer, 1, kLayerCount, tr("Layer %d"));
                ImGui::SameLine();
                ImGui::SetNextItemWidth(ui::px(100.0f));
                moved |= ImGui::SliderInt("##knobClipColumn", &column, 1, kColumnCount, tr("Column %d"));
                if (moved) {
                    knob.scopeIndex = (std::clamp(layer, 1, kLayerCount) - 1) * kColumnCount + std::clamp(column, 1, kColumnCount) - 1;
                }
            }
            if (knob.scope == KnobScope::Deck || knob.scope == KnobScope::Layer) {
                const bool isDeck = knob.scope == KnobScope::Deck;
                const int count = isDeck ? kDeckCount : kLayerCount;
                ImGui::SameLine();
                ImGui::SetNextItemWidth(ui::px(70.0f));
                const std::string current = std::to_string(knob.scopeIndex + 1);
                if (ui::beginCombo(isDeck ? "##knobDeck" : "##knobLayer", current.c_str())) {
                    for (int n = 0; n < count; ++n) {
                        if (ImGui::Selectable(std::to_string(n + 1).c_str(), n == knob.scopeIndex)) {
                            knob.scopeIndex = n;
                        }
                    }
                    ImGui::EndCombo();
                }
            }

            ImGui::SetNextItemWidth(ui::px(260.0f));
            if (ui::beginCombo(tr("Source"), sourceLabel(knob.source))) {
                for (int band = 0; band < AudioBandCount; ++band) {
                    if (!sourceChoice(band, audioInputMask(), knob.source)) {
                        continue;
                    }
                    if (band == BandBass || band == BandLfo1 || band == BandBeat || band == BandAudio1Bass || band == BandRemote1 || band == BandSnare) {
                        ImGui::Separator();
                    }
                    if (ImGui::Selectable(sourceLabel(band), band == knob.source)) {
                        knob.source = band;
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::SetItemTooltip("%s", tr("With an audio band or an LFO, the knob follows it. A knob you move by hand stays with your hand until you give it back."));
            const KnobStatus sourceState = knobs_.sourceStatus(i);
            if (knob.source != BandOff && statusLabel(sourceState) != nullptr) {
                ImGui::SameLine();
                ImGui::PushStyleColor(ImGuiCol_Text, sourceState == KnobStatus::Overridden ? kKnobWarn : kKnobBad);
                ImGui::TextUnformatted(statusLabel(sourceState));
                ImGui::PopStyleColor();
            }

            ui::sliderFloat(tr("Input from"), &knob.inLow, 0.0f, std::max(knob.inHigh - kMinKnobRange, 0.0f), "%.2f");
            ui::sliderFloat(tr("Input to"), &knob.inHigh, std::min(knob.inLow + kMinKnobRange, 1.0f), 1.0f, "%.2f");
            ImGui::SetItemTooltip("%s", tr("The part of the knob that counts. Below the first value the controls stay at their start, above the second at their end."));

            ImGui::Spacing();
            ImGui::TextDisabled("%s", tr("Moves these controls"));
            int removeAt = -1;
            for (size_t b = 0; b < knob.bindings.size(); ++b) {
                KnobBinding& binding = knob.bindings[b];
                ImGui::PushID(static_cast<int>(b));
                ImGui::Separator();
                ImGui::TextUnformatted(targetLabelById(binding.target).c_str());
                const KnobStatus state = knobs_.bindingStatus(i, b);
                if (statusLabel(state) != nullptr) {
                    ImGui::SameLine();
                    ImGui::PushStyleColor(ImGuiCol_Text, state == KnobStatus::Overridden || state == KnobStatus::Held || state == KnobStatus::Inactive || state == KnobStatus::Paused ? kKnobWarn : kKnobBad);
                    ImGui::Text("(%s)", statusLabel(state));
                    ImGui::PopStyleColor();
                }
                ImGui::SameLine(std::max(ImGui::GetContentRegionMax().x - ui::px(70.0f), ui::px(200.0f)));
                if (ImGui::SmallButton(trId("Remove", "knobRemove"))) {
                    removeAt = static_cast<int>(b);
                }
                ui::sliderFloat(tr("Output from"), &binding.outLow, 0.0f, 1.0f, "%.2f");
                ui::sliderFloat(tr("Output to"), &binding.outHigh, 0.0f, 1.0f, "%.2f");
                {
                    float dial[2] = {binding.dialLow, binding.dialHigh};
                    ImGui::SetNextItemWidth(ui::px(220.0f));
                    if (ImGui::DragFloat2(tr("Dial range"), dial, 0.005f, 0.0f, 1.0f, "%.2f")) {
                        binding.dialLow = std::clamp(dial[0], 0.0f, 1.0f - kMinKnobRange);
                        binding.dialHigh = std::clamp(dial[1], binding.dialLow + kMinKnobRange, 1.0f);
                    }
                    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
                        binding.dialLow = 0.0f;
                        binding.dialHigh = 1.0f;
                    }
                    ImGui::SetItemTooltip("%s", tr("Which part of the knob moves this control. 0 to 0.5 moves it in the first half and keeps it at the end in the second half, so one knob can move several controls one after another. Right click sets 0 to 1."));
                }
                ImGui::Checkbox(tr("Invert"), &binding.invert);
                ImGui::SameLine();
                const bool open = knobCurveKnob_ == i && knobCurveBinding_ == static_cast<int>(b);
                std::string curveLabel = std::string(tr("Curve")) + (binding.curve.empty() ? "" : " *") + (open ? "  -" : "  +") + "###curveToggle";
                if (ImGui::SmallButton(curveLabel.c_str())) {
                    knobCurveKnob_ = open ? -1 : i;
                    knobCurveBinding_ = open ? -1 : static_cast<int>(b);
                    knobCurveSelected_ = 0;
                    knobCurveDrag_ = -1;
                }
                ImGui::SetItemTooltip("%s", tr("Shape how the knob maps to this control. A star means the curve is not a straight line."));
                if (open) {
                    drawKnobCurve(i, b);
                }
                ImGui::PopID();
            }
            if (removeAt >= 0) {
                knob.bindings.erase(knob.bindings.begin() + removeAt);
                if (knobCurveKnob_ == i) {
                    knobCurveKnob_ = -1;
                    knobCurveBinding_ = -1;
                }
            }
            ImGui::Separator();
            ImGui::BeginDisabled(knob.bindings.size() >= kMaxKnobBindings);
            if (ImGui::SmallButton(trId("Add a control...", "knobAdd"))) {
                knobPick_ = i;
                knobPickRequest_ = true;
                knobFilter_[0] = '\0';
            }
            ImGui::EndDisabled();
            if (knobs_.knobOverridden(i)) {
                ImGui::SameLine();
                if (ImGui::SmallButton(trId("Give back", "knobGive"))) {
                    knobs_.release(i);
                }
            }
            if (!knobIsDefault(knob)) {
                ImGui::SameLine();
                if (ImGui::SmallButton(trId("Clear this knob", "knobClear"))) {
                    knob = Knob{};
                    if (knobCurveKnob_ == i) {
                        knobCurveKnob_ = -1;
                        knobCurveBinding_ = -1;
                    }
                }
            }
        }
        ImGui::PopID();
    }
    if (knobPickRequest_) {
        ImGui::OpenPopup("##pickKnobTarget");
        knobPickRequest_ = false;
    }
    drawKnobTargetPick();
    ImGui::End();
}

}
