#include "app/app.hpp"

#include "app/shortcut_keys.hpp"
#include "app/ui_common.hpp"
#include "app/value_column.hpp"
#include "render/recorder.hpp"
#include "core/utf.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <future>
#include <string>
#include <vector>

namespace nvj {

namespace {

const ImVec4 kGood(0.45f, 0.85f, 0.45f, 1.0f);
const ImVec4 kBad(1.0f, 0.4f, 0.35f, 1.0f);
const ImVec4 kWarn(1.0f, 0.65f, 0.2f, 1.0f);

constexpr float kLabelColumn = 270.0f;

std::string fixed(double value, int digits) {
    char buffer[48];
    std::snprintf(buffer, sizeof(buffer), "%.*f", digits, value);
    return buffer;
}

void rowLabel(const char* label) {
    ImGui::TextDisabled("%s", label);
    ui::toValueColumn(kLabelColumn);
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

bool comboChoice(const char* label, int& value, const std::vector<const char*>& names) {
    bool changed = false;
    const int safe = std::clamp(value, 0, static_cast<int>(names.size()) - 1);
    if (ui::beginCombo(label, names[static_cast<size_t>(safe)])) {
        for (int i = 0; i < static_cast<int>(names.size()); ++i) {
            if (ImGui::Selectable(names[static_cast<size_t>(i)], i == safe)) {
                value = i;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

const char* modeLabel(PixelMode mode) {
    switch (mode) {
    case PixelMode::Offline:
        return tr("Offline test");
    case PixelMode::Live:
        return tr("Live");
    case PixelMode::Off:
        break;
    }
    return tr("Off");
}

const char* testLabel(PixelTest test) {
    switch (test) {
    case PixelTest::White:
        return tr("All white");
    case PixelTest::Red:
        return tr("All red");
    case PixelTest::Green:
        return tr("All green");
    case PixelTest::Blue:
        return tr("All blue");
    case PixelTest::WireChase:
        return tr("Chase along the wire");
    case PixelTest::WireRamp:
        return tr("Ramp along the wire");
    case PixelTest::FirstPixels:
        return tr("First pixels");
    case PixelTest::Bars:
        return tr("Colour bars");
    case PixelTest::Corners:
        return tr("Corner marks");
    case PixelTest::MovingBar:
        return tr("Moving bar");
    case PixelTest::Off:
        break;
    }
    return tr("Off");
}

const char* kindLabel(FixtureKind kind) {
    switch (kind) {
    case FixtureKind::Strip:
        return tr("Strip");
    case FixtureKind::Points:
        return tr("Ring or points");
    case FixtureKind::Matrix:
        break;
    }
    return tr("Matrix");
}

constexpr float kGridValues[] = {0.0f, 1.0f / 64.0f, 1.0f / 32.0f, 1.0f / 16.0f, 1.0f / 8.0f, 1.0f / 4.0f};
constexpr int kGridCount = 6;

const char* gridLabel(int choice) {
    switch (choice) {
    case 1:
        return "1/64";
    case 2:
        return "1/32";
    case 3:
        return "1/16";
    case 4:
        return "1/8";
    case 5:
        return "1/4";
    default:
        break;
    }
    return tr("Off");
}

float gridValue(int choice) {
    return kGridValues[std::clamp(choice, 0, kGridCount - 1)];
}

bool gridCombo(int& choice) {
    bool changed = false;
    choice = std::clamp(choice, 0, kGridCount - 1);
    if (ui::beginCombo(tr("Snap to the grid"), gridLabel(choice))) {
        for (int i = 0; i < kGridCount; ++i) {
            if (ImGui::Selectable(gridLabel(i), i == choice)) {
                choice = i;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("%s", tr("Moved points and fixtures land on this grid. Off moves freely."));
    return changed;
}

const char* roleLabel(ChannelRole role) {
    switch (role) {
    case ChannelRole::Red:
        return tr("Red");
    case ChannelRole::Green:
        return tr("Green");
    case ChannelRole::Blue:
        return tr("Blue");
    case ChannelRole::White:
        return tr("White");
    case ChannelRole::Intensity:
        return tr("Dimmer");
    case ChannelRole::Fixed:
        return tr("Fixed value");
    case ChannelRole::Off:
        break;
    case ChannelRole::Cyan:
        return tr("Cyan");
    case ChannelRole::Magenta:
        return tr("Magenta");
    case ChannelRole::Yellow:
        return tr("Yellow");
    case ChannelRole::Amber:
        return tr("Amber");
    case ChannelRole::Luminance:
        return tr("Brightness (L)");
    }
    return tr("Not used");
}

bool contains(const std::vector<int>& list, int value) {
    return std::find(list.begin(), list.end(), value) != list.end();
}

std::string fixtureTitle(const PixelFixture& fixture, size_t index) {
    const std::string name = fixture.name.empty() ? std::string(tr("Fixture")) + " " + std::to_string(index + 1) : fixture.name;
    return name + "  -  " + kindLabel(fixture.kind);
}

}

void App::updatePixelMap(double dt) {
    const PixelMode mode = pixelModeFromName(settings_.pixelMapMode);
    PixelOutput& output = pixels_.output();
    output.setQuiet(failover_.holding());
    pixels_.configure(mode);
    const double now = steadyNowSeconds();
    if (mode == PixelMode::Off) {
        pixelSampler_.release();
        output.clearSource();
        pixels_.update(dt, now);
        return;
    }
    if (engine_.height() > 0) {
        output.setAspect(static_cast<float>(engine_.width()) / static_cast<float>(engine_.height()));
    }
    if (output.wantsSource()) {
        if (pixelSampler_.capture(engine_.outputTexture(), engine_.width(), engine_.height(), output.config().sampleWidth, now)) {
            PixelSource source;
            source.width = pixelSampler_.planeWidth();
            source.height = pixelSampler_.planeHeight();
            source.rgba = pixelSampler_.plane();
            source.bottomUp = true;
            output.setSource(source, pixelSampler_.capturedAt());
        }
    } else {
        pixelSampler_.release();
        output.clearSource();
    }
    pixels_.update(dt, now);
}

void App::drawPixelPreview(const PixelMapConfig& config) {
    (void)config;
    const PixelOutput& output = pixels_.output();
    const PixelPlan& plan = output.plan();
    const float aspect = engine_.height() > 0 ? static_cast<float>(engine_.width()) / static_cast<float>(engine_.height()) : 16.0f / 9.0f;
    float height = std::min(ui::px(300.0f), std::max(ImGui::GetContentRegionAvail().x, 120.0f) / aspect);
    float width = height * aspect;
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##pixelPreview", ImVec2(width, height));
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 end(origin.x + width, origin.y + height);
    draw->AddRectFilled(origin, end, IM_COL32(12, 12, 14, 255));
    draw->PushClipRect(origin, end, true);
    const std::vector<PixelDot>& dots = output.dots();
    const bool live = !dots.empty() && dots.size() == plan.pixels.size();
    const float radius = std::clamp(0.35f * std::sqrt(width * height / static_cast<float>(std::max<size_t>(plan.pixels.size(), 1))), 1.0f, ui::px(5.0f));
    for (size_t i = 0; i < plan.pixels.size(); ++i) {
        const float x = origin.x + plan.pixels[i].u * width;
        const float y = origin.y + plan.pixels[i].v * height;
        ImU32 color = IM_COL32(40, 40, 46, 255);
        if (live) {
            const PixelDot& dot = dots[i];
            color = (dot.r | dot.g | dot.b) == 0 ? IM_COL32(26, 26, 30, 255) : IM_COL32(dot.r, dot.g, dot.b, 255);
        }
        draw->AddRectFilled(ImVec2(x - radius, y - radius), ImVec2(x + radius, y + radius), color);
    }
    for (const PixelFixturePlan& entry : plan.fixtures) {
        if (!contains(pixelPicked_, entry.fixture) || entry.count <= 0) {
            continue;
        }
        float left = 1e9f;
        float right = -1e9f;
        float top = 1e9f;
        float bottom = -1e9f;
        for (int i = 0; i < entry.count; ++i) {
            const PixelCompiled& pixel = plan.pixels[static_cast<size_t>(entry.first + i)];
            left = std::min(left, pixel.u);
            right = std::max(right, pixel.u);
            top = std::min(top, pixel.v);
            bottom = std::max(bottom, pixel.v);
        }
        draw->AddRect(ImVec2(origin.x + left * width - radius - 1.0f, origin.y + top * height - radius - 1.0f), ImVec2(origin.x + right * width + radius + 1.0f, origin.y + bottom * height + radius + 1.0f), ImGui::GetColorU32(entry.fixture == pixelSelected_ ? ui::kAccent : ui::kAccentDim), 0.0f, 0, 1.5f);
    }
    draw->PopClipRect();
    draw->AddRect(origin, end, IM_COL32(70, 70, 78, 255));
}

void App::drawPixelFixture(PixelFixture& fixture, bool& changed) {
    const auto commitWhenDone = [&]() {
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            changed = true;
        }
    };

    char name[kPixelMaxNameLength + 1] = {};
    utf::copyTo(name, fixture.name);
    ImGui::SetNextItemWidth(ui::px(220.0f));
    if (ImGui::InputText(tr("Name"), name, sizeof(name))) {
        fixture.name = name;
    }
    commitWhenDone();
    if (ImGui::Checkbox(tr("Send this fixture"), &fixture.enabled)) {
        changed = true;
    }
    static const char* const groupNames[] = {"-", "1", "2", "3", "4", "5", "6", "7", "8"};
    if (comboChoice(tr("Group"), fixture.group, std::vector<const char*>(groupNames, groupNames + 9))) {
        changed = true;
    }
    ImGui::SetItemTooltip("%s", tr("Fixtures in a group follow the level of that group."));

    if (ui::section(tr("Layout"))) {
        rowLabel(tr("Kind"));
        ImGui::TextUnformatted(kindLabel(fixture.kind));
        if (fixture.kind == FixtureKind::Matrix) {
            if (ui::sliderInt(tr("Columns"), &fixture.columns, 1, kPixelMaxSide)) {
                changed = true;
            }
            if (ui::sliderInt(tr("Rows"), &fixture.rows, 1, kPixelMaxSide)) {
                changed = true;
            }
            int corner = static_cast<int>(fixture.start);
            if (comboChoice(tr("The cable starts at"), corner, {tr("Top left"), tr("Top right"), tr("Bottom left"), tr("Bottom right")})) {
                fixture.start = static_cast<StartCorner>(corner);
                changed = true;
            }
            int axis = static_cast<int>(fixture.axis);
            if (comboChoice(tr("The cable runs along"), axis, {tr("Rows"), tr("Columns")})) {
                fixture.axis = static_cast<WireAxis>(axis);
                changed = true;
            }
            if (ImGui::Checkbox(tr("Serpentine"), &fixture.serpentine)) {
                changed = true;
            }
            ImGui::SetItemTooltip("%s", tr("Every second line runs the other way, as on most LED panels."));
            int turn = fixture.rotation / 90;
            if (comboChoice(tr("The panel is turned by"), turn, {tr("0 degrees"), tr("90 degrees"), tr("180 degrees"), tr("270 degrees")})) {
                fixture.rotation = turn * 90;
                changed = true;
            }
            ImGui::SetItemTooltip("%s", tr("Turn this to match how the panel hangs. The picture is read turned the same way."));
            if (ImGui::Checkbox(tr("Mirror left and right"), &fixture.flipX)) {
                changed = true;
            }
            if (ImGui::Checkbox(tr("Mirror top and bottom"), &fixture.flipY)) {
                changed = true;
            }
        } else if (fixture.kind == FixtureKind::Strip) {
            if (ui::sliderInt(tr("Pixels"), &fixture.columns, 1, kPixelMaxPerFixture)) {
                changed = true;
            }
            int end = fixture.start == StartCorner::TopRight ? 1 : 0;
            if (comboChoice(tr("The cable starts at"), end, {tr("Left end"), tr("Right end")})) {
                fixture.start = end == 1 ? StartCorner::TopRight : StartCorner::TopLeft;
                changed = true;
            }
            if (ImGui::Checkbox(tr("Mirror top and bottom"), &fixture.flipY)) {
                changed = true;
            }
        } else {
            rowLabel(tr("Pixels"));
            ImGui::TextUnformatted(std::to_string(fixture.points.size()).c_str());
            ImGui::SetNextItemWidth(ui::px(160.0f));
            ImGui::InputInt(tr("Pixels in the ring"), &pixelRingCount_);
            pixelRingCount_ = std::clamp(pixelRingCount_, 1, kPixelMaxPerFixture);
            if (ImGui::Button(tr("Make a ring"))) {
                const PixelFixture ring = makePixelRing(pixelRingCount_);
                fixture.points = ring.points;
                changed = true;
            }
            ImGui::SameLine();
            if (ImGui::Button(tr("Clear the points"))) {
                fixture.points.clear();
                pixelPointsPicked_.clear();
                changed = true;
            }
            drawPixelPointEditor(fixture, changed);
        }

        if (fixture.kind != FixtureKind::Points) {
            if (ui::section(tr("Place in the picture"))) {
                if (ui::sliderFloat(tr("Left"), &fixture.x, 0.0f, 1.0f, "%.3f")) {
                    changed = true;
                }
                if (ui::sliderFloat(tr("Top"), &fixture.y, 0.0f, 1.0f, "%.3f")) {
                    changed = true;
                }
                if (ui::sliderFloat(tr("Width"), &fixture.w, 0.01f, 1.0f, "%.3f")) {
                    changed = true;
                }
                if (ui::sliderFloat(tr("Height"), &fixture.h, 0.01f, 1.0f, "%.3f")) {
                    changed = true;
                }
                if (ui::sliderFloat(tr("Angle (degrees)"), &fixture.angle, -180.0f, 180.0f, "%.1f")) {
                    changed = true;
                }
                ImGui::SetItemTooltip("%s", tr("Turns the part of the picture that the fixture reads around its middle."));
            }
        }
    }

    if (ui::section(tr("Patch"))) {
        ImGui::SetNextItemWidth(ui::px(160.0f));
        ImGui::InputInt(tr("Art-Net universe"), &fixture.universe);
        commitWhenDone();
        ImGui::SetNextItemWidth(ui::px(160.0f));
        ImGui::InputInt(tr("First channel"), &fixture.channel);
        commitWhenDone();
        {
            const unsigned bits = dmxDipSwitches(fixture.channel);
            ImDrawList* list = ImGui::GetWindowDrawList();
            const float w = ui::px(14.0f);
            const float h = ui::px(26.0f);
            const float gap = ui::px(3.0f);
            const ImVec2 origin = ImGui::GetCursorScreenPos();
            for (int i = 0; i < 9; ++i) {
                const ImVec2 a(origin.x + static_cast<float>(i) * (w + gap), origin.y);
                const ImVec2 b(a.x + w, a.y + h);
                const bool on = (bits >> i) & 1u;
                list->AddRectFilled(a, b, ImGui::GetColorU32(ImGuiCol_FrameBg), ui::px(2.0f));
                const float knob = h * 0.45f;
                const ImVec2 k0(a.x + ui::px(2.0f), on ? a.y + ui::px(2.0f) : b.y - ui::px(2.0f) - knob);
                list->AddRectFilled(k0, ImVec2(b.x - ui::px(2.0f), k0.y + knob), on ? ImGui::GetColorU32(ImGuiCol_CheckMark) : ImGui::GetColorU32(ImGuiCol_TextDisabled), ui::px(1.5f));
                const std::string number = std::to_string(i + 1);
                const ImVec2 size = ImGui::CalcTextSize(number.c_str());
                list->AddText(ImVec2(a.x + (w - size.x) * 0.5f, b.y + ui::px(1.0f)), ImGui::GetColorU32(ImGuiCol_TextDisabled), number.c_str());
            }
            ImGui::Dummy(ImVec2(9.0f * (w + gap), h + ImGui::GetTextLineHeight() + ui::px(2.0f)));
            ImGui::SameLine();
            ImGui::TextDisabled("%s", tr("DIP switches (up is on)"));
            ImGui::SetItemTooltip("%s", tr("The first channel as it is set on fixtures with DIP switches: switch 1 counts 1, switch 2 counts 2, switch 3 counts 4 and so on up to switch 9 for 256."));
        }
        drawPixelPersonalityPick(fixture, changed);
        int wrap = static_cast<int>(fixture.wrap);
        if (comboChoice(tr("At the end of a universe"), wrap, {tr("Whole pixels only"), tr("Run on across the border")})) {
            fixture.wrap = static_cast<UniverseWrap>(wrap);
            changed = true;
        }
        ImGui::SetItemTooltip("%s", tr("Whole pixels only starts a pixel in the next universe when it would not fit. Run on lets one pixel use channels of two universes."));
        if (ui::sliderFloat(tr("Fixture brightness"), &fixture.brightness, 0.0f, 1.0f, "%.2f")) {
            changed = true;
        }
    }
}

void App::startFixtureLibraryLoad() {
    if (!fixtureLibraryStarted_) {
        fixtureLibraryStarted_ = true;
        fixtureLibraryLoad_ = std::async(std::launch::async, [] {
            FixtureLibraryLoad result;
            result.found = loadFixtureLibrary(result.list, result.skipped, result.damaged);
            return result;
        });
    }
    if (fixtureLibraryLoad_.valid() && fixtureLibraryLoad_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        FixtureLibraryLoad result = fixtureLibraryLoad_.get();
        fixtureLibrary_ = std::move(result.list);
        fixtureLibraryDamaged_ = result.damaged;
        fixtureLibrarySkipped_ = result.skipped;
        fixtureLibraryReady_ = true;
    }
}

void App::saveFixtureLibraryLater() {
    if (fixtureLibrarySave_.valid()) {
        fixtureLibrarySave_.get();
    }
    fixtureLibrarySave_ = std::async(std::launch::async, [list = fixtureLibrary_] { return saveFixtureLibrary(list); });
}

void App::drawPixelPersonalityPick(PixelFixture& fixture, bool& changed) {
    startFixtureLibraryLoad();
    const std::string current = personalityNameOf(fixture);
    const bool known = resolvePersonality(pixelEdit_, fixture) != nullptr;
    const std::string shown = known ? current : current + " (" + tr("missing") + ")";
    if (ui::beginCombo(tr("Fixture type"), shown.c_str())) {
        for (const Personality& entry : builtinPersonalities()) {
            if (ImGui::Selectable(entry.name.c_str(), known && entry.name == current)) {
                assignPersonality(fixture, entry.name);
                changed = true;
            }
        }
        if (!pixelEdit_.personalities.empty()) {
            ImGui::Separator();
            for (const Personality& entry : pixelEdit_.personalities) {
                if (ImGui::Selectable(entry.name.c_str(), known && entry.name == current)) {
                    assignPersonality(fixture, entry.name);
                    changed = true;
                }
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("%s", tr("Says which channel carries what. The usual colour orders and dimmer layouts are built in; your own types are made under Fixture types below."));
    const Personality* shownType = resolvePersonality(pixelEdit_, fixture);
    if (shownType != nullptr) {
        std::string line;
        for (const PersonalityChannel& entry : shownType->channels) {
            line += (line.empty() ? "" : "  ") + std::string(roleLabel(entry.role));
        }
        ImGui::TextDisabled("%s", line.c_str());
    } else {
        warnText(tr("This fixture uses a type that is not in this layout."));
        for (const Personality& entry : fixtureLibrary_) {
            if (entry.name == fixture.personality) {
                if (ImGui::Button(tr("Take it from the library"))) {
                    if (addMapPersonality(pixelEdit_, entry)) {
                        changed = true;
                    }
                }
                break;
            }
        }
    }
}

void App::drawPixelPersonalities(bool& changed) {
    startFixtureLibraryLoad();
    ImGui::TextWrapped("%s", tr("A fixture type says which channel of a fixture carries red, green, blue, white or the dimmer, and which channels stay fixed or unused. Own types are saved with this layout. The library keeps them for other layouts."));

    if (ui::section(tr("Types in this layout"))) {
        if (pixelEdit_.personalities.empty()) {
            ImGui::TextDisabled("%s", tr("None yet. The built-in types are always there."));
        }
        int removeIndex = -1;
        for (size_t i = 0; i < pixelEdit_.personalities.size(); ++i) {
            const Personality& entry = pixelEdit_.personalities[i];
            const bool used = pixelPersonalityInUse(pixelEdit_, entry.name);
            ImGui::PushID(static_cast<int>(i));
            ImGui::TextUnformatted(entry.name.c_str());
            ui::toValueColumn(kLabelColumn);
            ImGui::TextDisabled("%d %s", static_cast<int>(entry.channels.size()), tr("channels"));
            ImGui::SameLine();
            if (ImGui::SmallButton(tr("Edit"))) {
                personalityDraft_ = entry;
                personalityOriginal_ = entry.name;
                personalityEditing_ = true;
                personalityToLibrary_ = false;
                personalityMessage_.clear();
            }
            ImGui::SameLine();
            ImGui::BeginDisabled(!fixtureLibraryReady_ || fixtureLibrary_.size() >= kLibraryMaxPersonalities);
            if (ImGui::SmallButton(tr("To the library"))) {
                auto found = std::find_if(fixtureLibrary_.begin(), fixtureLibrary_.end(), [&](const Personality& other) { return other.name == entry.name; });
                if (found != fixtureLibrary_.end()) {
                    *found = entry;
                } else {
                    fixtureLibrary_.push_back(entry);
                }
                saveFixtureLibraryLater();
            }
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::BeginDisabled(used);
            if (ImGui::SmallButton(tr("Remove"))) {
                removeIndex = static_cast<int>(i);
            }
            ImGui::EndDisabled();
            if (used) {
                ImGui::SetItemTooltip("%s", tr("A fixture still uses this type."));
            }
            ImGui::PopID();
        }
        if (removeIndex >= 0) {
            pixelEdit_.personalities.erase(pixelEdit_.personalities.begin() + removeIndex);
            changed = true;
        }
        ImGui::BeginDisabled(pixelEdit_.personalities.size() >= kPersonalityMaxPerMap || personalityEditing_);
        if (ImGui::Button(tr("New fixture type"))) {
            personalityDraft_ = Personality{};
            personalityDraft_.name = uniquePersonalityName(pixelEdit_.personalities, tr("Fixture type"));
            personalityDraft_.channels = {{ChannelRole::Red, 0}, {ChannelRole::Green, 0}, {ChannelRole::Blue, 0}};
            personalityOriginal_.clear();
            personalityEditing_ = true;
            personalityToLibrary_ = false;
            personalityMessage_.clear();
        }
        ImGui::EndDisabled();

        if (personalityEditing_) {
            ImGui::Separator();
            char name[kPersonalityMaxNameLength + 1] = {};
            utf::copyTo(name, personalityDraft_.name);
            ImGui::SetNextItemWidth(ui::px(220.0f));
            if (ImGui::InputText(tr("Name of the type"), name, sizeof(name))) {
                personalityDraft_.name = name;
            }
            int swapFrom = -1;
            int swapTo = -1;
            int dropIndex = -1;
            for (size_t i = 0; i < personalityDraft_.channels.size(); ++i) {
                PersonalityChannel& channel = personalityDraft_.channels[i];
                ImGui::PushID(2000 + static_cast<int>(i));
                ImGui::TextDisabled("%d", static_cast<int>(i) + 1);
                ImGui::SameLine(ui::px(40.0f));
                ImGui::SetNextItemWidth(ui::px(150.0f));
                int roleIndex = static_cast<int>(channel.role);
                if (comboChoice("##role", roleIndex, {roleLabel(ChannelRole::Red), roleLabel(ChannelRole::Green), roleLabel(ChannelRole::Blue), roleLabel(ChannelRole::White), roleLabel(ChannelRole::Intensity), roleLabel(ChannelRole::Fixed), roleLabel(ChannelRole::Off), roleLabel(ChannelRole::Cyan), roleLabel(ChannelRole::Magenta), roleLabel(ChannelRole::Yellow), roleLabel(ChannelRole::Amber), roleLabel(ChannelRole::Luminance)})) {
                    channel.role = static_cast<ChannelRole>(roleIndex);
                    if (channel.role != ChannelRole::Fixed) {
                        channel.value = 0;
                    }
                }
                if (channel.role == ChannelRole::Fixed) {
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(ui::px(90.0f));
                    ImGui::InputInt("##value", &channel.value, 0, 0);
                    channel.value = std::clamp(channel.value, 0, 255);
                }
                ImGui::SameLine();
                ImGui::BeginDisabled(i == 0);
                if (ImGui::SmallButton(tr("Up"))) {
                    swapFrom = static_cast<int>(i);
                    swapTo = static_cast<int>(i) - 1;
                }
                ImGui::EndDisabled();
                ImGui::SameLine();
                ImGui::BeginDisabled(i + 1 >= personalityDraft_.channels.size());
                if (ImGui::SmallButton(tr("Down"))) {
                    swapFrom = static_cast<int>(i);
                    swapTo = static_cast<int>(i) + 1;
                }
                ImGui::EndDisabled();
                ImGui::SameLine();
                ImGui::BeginDisabled(personalityDraft_.channels.size() <= 1);
                if (ImGui::SmallButton(tr("Remove"))) {
                    dropIndex = static_cast<int>(i);
                }
                ImGui::EndDisabled();
                ImGui::PopID();
            }
            if (swapFrom >= 0) {
                std::swap(personalityDraft_.channels[static_cast<size_t>(swapFrom)], personalityDraft_.channels[static_cast<size_t>(swapTo)]);
            }
            if (dropIndex >= 0) {
                personalityDraft_.channels.erase(personalityDraft_.channels.begin() + dropIndex);
            }
            ImGui::BeginDisabled(personalityDraft_.channels.size() >= static_cast<size_t>(kPersonalityMaxChannels));
            if (ImGui::Button(tr("Add a channel"))) {
                personalityDraft_.channels.push_back(PersonalityChannel{});
            }
            ImGui::EndDisabled();
            ImGui::SetNextItemWidth(ui::px(160.0f));
            ImGui::SliderFloat(tr("Gamma"), &personalityDraft_.gamma, kMinFixtureGamma, kMaxFixtureGamma, "%.2f");
            ImGui::SetItemTooltip("%s", tr("Bends the curve of the colour channels. 1 sends the values as they are; above 1 makes dark parts darker, which suits many LED fixtures."));

            Personality candidate = personalityDraft_;
            normalizePersonality(candidate);
            std::string why;
            bool ok = personalityValid(candidate, why);
            if (ok) {
                if (isBuiltinPersonalityName(candidate.name)) {
                    ok = false;
                    why = "A built-in type already has this name";
                } else {
                    for (const Personality& other : pixelEdit_.personalities) {
                        if (other.name == candidate.name && other.name != personalityOriginal_) {
                            ok = false;
                            why = "Another type in this layout has this name";
                        }
                    }
                }
            }
            if (!ok) {
                warnText(tr(why.c_str()));
            }
            ImGui::Checkbox(tr("Also keep it in the library"), &personalityToLibrary_);
            ImGui::BeginDisabled(!ok);
            if (ImGui::Button(tr("Save the type"))) {
                bool stored = false;
                if (personalityOriginal_.empty()) {
                    stored = addMapPersonality(pixelEdit_, candidate);
                } else {
                    for (Personality& other : pixelEdit_.personalities) {
                        if (other.name == personalityOriginal_) {
                            other = candidate;
                            stored = true;
                        }
                    }
                    if (stored && candidate.name != personalityOriginal_) {
                        for (PixelFixture& fixture : pixelEdit_.fixtures) {
                            if (fixture.personality == personalityOriginal_) {
                                fixture.personality = candidate.name;
                            }
                        }
                    }
                }
                if (stored) {
                    changed = true;
                    if (personalityToLibrary_ && fixtureLibraryReady_) {
                        auto found = std::find_if(fixtureLibrary_.begin(), fixtureLibrary_.end(), [&](const Personality& other) { return other.name == candidate.name; });
                        if (found != fixtureLibrary_.end()) {
                            *found = candidate;
                            saveFixtureLibraryLater();
                        } else if (fixtureLibrary_.size() < kLibraryMaxPersonalities) {
                            fixtureLibrary_.push_back(candidate);
                            saveFixtureLibraryLater();
                        }
                    }
                    personalityEditing_ = false;
                } else {
                    personalityMessage_ = tr("The type could not be saved.");
                }
            }
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Button(tr("Cancel"))) {
                personalityEditing_ = false;
            }
        }
        if (!personalityMessage_.empty()) {
            warnText(personalityMessage_);
        }
    }

    if (ui::section(tr("Library"))) {
        if (!fixtureLibraryReady_) {
            ImGui::TextDisabled("%s", tr("Loading the library."));
        } else {
            if (fixtureLibraryDamaged_) {
                warnText(tr("The fixture library file could not be read. A copy was kept as fixtures.json.damaged."));
            }
            if (fixtureLibrarySkipped_ > 0) {
                warnText(std::string(tr("Entries of the library that were skipped: ")) + std::to_string(fixtureLibrarySkipped_));
            }
            if (fixtureLibrary_.empty()) {
                ImGui::TextDisabled("%s", tr("The library is empty."));
            }
            int dropLibrary = -1;
            for (size_t i = 0; i < fixtureLibrary_.size(); ++i) {
                const Personality& entry = fixtureLibrary_[i];
                ImGui::PushID(1000 + static_cast<int>(i));
                ImGui::TextUnformatted(entry.name.c_str());
                ui::toValueColumn(kLabelColumn);
                ImGui::TextDisabled("%d %s", static_cast<int>(entry.channels.size()), tr("channels"));
                ImGui::SameLine();
                const bool here = std::any_of(pixelEdit_.personalities.begin(), pixelEdit_.personalities.end(), [&](const Personality& other) { return other.name == entry.name; });
                ImGui::BeginDisabled(here || pixelEdit_.personalities.size() >= kPersonalityMaxPerMap);
                if (ImGui::SmallButton(tr("Use here"))) {
                    if (addMapPersonality(pixelEdit_, entry)) {
                        changed = true;
                    }
                }
                ImGui::EndDisabled();
                ImGui::SameLine();
                if (ImGui::SmallButton(tr("Delete from the library"))) {
                    dropLibrary = static_cast<int>(i);
                }
                ImGui::PopID();
            }
            if (dropLibrary >= 0) {
                fixtureLibrary_.erase(fixtureLibrary_.begin() + dropLibrary);
                saveFixtureLibraryLater();
            }
        }
        ImGui::TextDisabled("%s", tr("The library is saved as fixtures.json in the user data folder."));
    }
}

void App::drawPixelPointEditor(PixelFixture& fixture, bool& changed) {
    std::vector<PixelPoint>& points = fixture.points;
    pixelPointsPicked_ = cleanSelection(pixelPointsPicked_, points.size());
    if (ui::section(tr("Place the points"))) {
        gridCombo(pixelGridChoice_);
        const float grid = gridValue(pixelGridChoice_);
        const float aspect = engine_.height() > 0 ? static_cast<float>(engine_.width()) / static_cast<float>(engine_.height()) : 16.0f / 9.0f;

        const float canvasWidth = std::clamp(ImGui::GetContentRegionAvail().x, ui::px(160.0f), ui::px(560.0f));
        const float canvasHeight = canvasWidth / aspect;
        const ImVec2 origin = ImGui::GetCursorScreenPos();
        ImGui::InvisibleButton("##pointCanvas", ImVec2(canvasWidth, canvasHeight), ImGuiButtonFlags_MouseButtonLeft);
        const bool hovered = ImGui::IsItemHovered();
        const ImGuiIO& io = ImGui::GetIO();
        const ImVec2 mouse = io.MousePos;

        if (pixelPointDrag_ && (pixelPointOrigin_.size() != points.size() || pixelPointsPicked_.empty())) {
            pixelPointDrag_ = false;
        }

        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            std::vector<PixelPoint> onScreen(points.size());
            for (size_t i = 0; i < points.size(); ++i) {
                onScreen[i] = PixelPoint{points[i].x * canvasWidth, points[i].y * canvasHeight};
            }
            const int hit = nearestPoint(onScreen, mouse.x - origin.x, mouse.y - origin.y, ui::px(9.0f));
            if (hit >= 0) {
                if (io.KeyCtrl) {
                    pixelPointsPicked_ = toggleInSelection(pixelPointsPicked_, hit, points.size());
                } else if (!contains(pixelPointsPicked_, hit)) {
                    pixelPointsPicked_ = {hit};
                }
                if (contains(pixelPointsPicked_, hit)) {
                    pixelPointDrag_ = true;
                    pixelPointStart_ = mouse;
                    pixelPointOrigin_ = points;
                }
            } else if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                if (points.size() < static_cast<size_t>(kPixelMaxPerFixture)) {
                    PixelPoint added = snapPoint(PixelPoint{(mouse.x - origin.x) / canvasWidth, (mouse.y - origin.y) / canvasHeight}, grid);
                    points.push_back(added);
                    pixelPointsPicked_ = {static_cast<int>(points.size()) - 1};
                    changed = true;
                }
            } else {
                pixelPointBox_ = true;
                pixelPointStart_ = mouse;
                if (!io.KeyShift && !io.KeyCtrl) {
                    pixelPointsPicked_.clear();
                }
            }
        }

        if (pixelPointDrag_) {
            if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                points = pixelPointOrigin_;
                movePoints(points, pixelPointsPicked_, (mouse.x - pixelPointStart_.x) / canvasWidth, (mouse.y - pixelPointStart_.y) / canvasHeight, grid);
            } else {
                pixelPointDrag_ = false;
                changed = true;
            }
        }
        ImVec2 boxMin(0.0f, 0.0f);
        ImVec2 boxMax(0.0f, 0.0f);
        if (pixelPointBox_) {
            boxMin = ImVec2(std::min(pixelPointStart_.x, mouse.x), std::min(pixelPointStart_.y, mouse.y));
            boxMax = ImVec2(std::max(pixelPointStart_.x, mouse.x), std::max(pixelPointStart_.y, mouse.y));
            if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                pixelPointBox_ = false;
                const std::vector<int> found = pointsInRect(points, (boxMin.x - origin.x) / canvasWidth, (boxMin.y - origin.y) / canvasHeight, (boxMax.x - origin.x) / canvasWidth, (boxMax.y - origin.y) / canvasHeight);
                std::vector<int> merged = pixelPointsPicked_;
                merged.insert(merged.end(), found.begin(), found.end());
                pixelPointsPicked_ = cleanSelection(merged, points.size());
            }
        }

        if (hovered && !pixelPointDrag_) {
            const float step = grid > 0.0f ? grid : 1.0f / 256.0f;
            float dx = 0.0f;
            float dy = 0.0f;
            if (shortcutPressed(shortcuts::Action::PixelmapLeft, true)) {
                dx = -step;
            } else if (shortcutPressed(shortcuts::Action::PixelmapRight, true)) {
                dx = step;
            } else if (shortcutPressed(shortcuts::Action::PixelmapUp, true)) {
                dy = -step;
            } else if (shortcutPressed(shortcuts::Action::PixelmapDown, true)) {
                dy = step;
            }
            if ((dx != 0.0f || dy != 0.0f) && !pixelPointsPicked_.empty()) {
                movePoints(points, pixelPointsPicked_, dx, dy, 0.0f);
                changed = true;
            }
            if (shortcutPressed(shortcuts::Action::PixelmapDelete, true) && !pixelPointsPicked_.empty()) {
                pixelPointsPicked_ = deletePoints(points, pixelPointsPicked_);
                changed = true;
            }
            if (shortcutPressed(shortcuts::Action::PixelmapSelectAll, true)) {
                pixelPointsPicked_.clear();
                for (size_t i = 0; i < points.size(); ++i) {
                    pixelPointsPicked_.push_back(static_cast<int>(i));
                }
            }
        }

        ImDrawList* draw = ImGui::GetWindowDrawList();
        const ImVec2 end(origin.x + canvasWidth, origin.y + canvasHeight);
        draw->AddRectFilled(origin, end, IM_COL32(12, 12, 14, 255));
        draw->PushClipRect(origin, end, true);
        if (grid > 0.0f && grid * canvasWidth >= 6.0f) {
            const int lines = static_cast<int>(std::lround(1.0f / grid));
            for (int i = 1; i < lines; ++i) {
                const float x = origin.x + static_cast<float>(i) * grid * canvasWidth;
                const float y = origin.y + static_cast<float>(i) * grid * canvasHeight;
                draw->AddLine(ImVec2(x, origin.y), ImVec2(x, end.y), IM_COL32(40, 40, 48, 255));
                draw->AddLine(ImVec2(origin.x, y), ImVec2(end.x, y), IM_COL32(40, 40, 48, 255));
            }
        }
        for (size_t i = 1; i < points.size(); ++i) {
            draw->AddLine(ImVec2(origin.x + points[i - 1].x * canvasWidth, origin.y + points[i - 1].y * canvasHeight), ImVec2(origin.x + points[i].x * canvasWidth, origin.y + points[i].y * canvasHeight), IM_COL32(60, 60, 72, 255));
        }
        const float half = ui::px(3.5f);
        for (size_t i = 0; i < points.size(); ++i) {
            const float x = origin.x + points[i].x * canvasWidth;
            const float y = origin.y + points[i].y * canvasHeight;
            const bool picked = contains(pixelPointsPicked_, static_cast<int>(i));
            ImU32 color = IM_COL32(150, 150, 160, 255);
            if (picked) {
                color = ImGui::GetColorU32(ui::kAccent);
            } else if (i == 0) {
                color = IM_COL32(110, 210, 110, 255);
            }
            const float size = picked ? half * 1.4f : half;
            draw->AddRectFilled(ImVec2(x - size, y - size), ImVec2(x + size, y + size), color);
        }
        if (pixelPointBox_) {
            draw->AddRect(boxMin, boxMax, ImGui::GetColorU32(ui::kAccent));
        }
        draw->PopClipRect();
        draw->AddRect(origin, end, IM_COL32(70, 70, 78, 255));
        ImGui::TextDisabled("%s", tr("Click a point to pick it, drag to move it, drag on empty space to pick several. Double click on empty space adds a point. Ctrl adds to the picked points, Delete removes them, arrow keys nudge them."));
        drawChangedKeysNote(shortcuts::Scope::Pixelmap);

        const bool anyPicked = !pixelPointsPicked_.empty();
        const bool severalPicked = pixelPointsPicked_.size() >= 2;
        if (ImGui::Button(tr("Pick all"))) {
            pixelPointsPicked_.clear();
            for (size_t i = 0; i < points.size(); ++i) {
                pixelPointsPicked_.push_back(static_cast<int>(i));
            }
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(!anyPicked);
        if (ImGui::Button(tr("Pick none"))) {
            pixelPointsPicked_.clear();
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Delete the points"))) {
            pixelPointsPicked_ = deletePoints(points, pixelPointsPicked_);
            changed = true;
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Copy the points"))) {
            pixelPointsPicked_ = duplicatePoints(points, pixelPointsPicked_, 0.02f, 0.02f, static_cast<size_t>(kPixelMaxPerFixture));
            changed = true;
        }
        if (ImGui::Button(tr("Mirror left and right"))) {
            mirrorPoints(points, pixelPointsPicked_, true);
            changed = true;
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Mirror top and bottom"))) {
            mirrorPoints(points, pixelPointsPicked_, false);
            changed = true;
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Turn 90 degrees"))) {
            rotatePoints(points, pixelPointsPicked_, 90.0f, aspect);
            changed = true;
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Bigger"))) {
            scalePoints(points, pixelPointsPicked_, 1.1f, 1.1f);
            changed = true;
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Smaller"))) {
            scalePoints(points, pixelPointsPicked_, 1.0f / 1.1f, 1.0f / 1.1f);
            changed = true;
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(grid <= 0.0f);
        if (ImGui::Button(tr("Snap the points"))) {
            snapSelectedPoints(points, pixelPointsPicked_, grid);
            changed = true;
        }
        ImGui::EndDisabled();
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!severalPicked);
        int align = std::clamp(pixelAlignChoice_, 0, 5);
        ImGui::SetNextItemWidth(ui::px(150.0f));
        if (comboChoice(tr("Line up"), align, {tr("To the left"), tr("To the right"), tr("To the top"), tr("To the bottom"), tr("Horizontal middle"), tr("Vertical middle")})) {
            pixelAlignChoice_ = align;
        }
        ImGui::SameLine();
        if (ImGui::Button(trId("Line up the points", "pixelLineUp"))) {
            alignPoints(points, pixelPointsPicked_, static_cast<PointAlign>(align));
            changed = true;
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Spread evenly across"))) {
            distributePoints(points, pixelPointsPicked_, true);
            changed = true;
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Spread evenly down"))) {
            distributePoints(points, pixelPointsPicked_, false);
            changed = true;
        }
        ImGui::EndDisabled();
        if (ImGui::Button(tr("Reverse the wire order"))) {
            reversePointOrder(points);
            pixelPointsPicked_.clear();
            changed = true;
        }
        ImGui::SetItemTooltip("%s", tr("The first point is the first pixel on the cable. This turns the whole order around."));
        if (pixelPointsPicked_.size() == 1) {
            PixelPoint& point = points[static_cast<size_t>(pixelPointsPicked_.front())];
            if (ui::sliderFloat(tr("Point left"), &point.x, 0.0f, 1.0f, "%.3f")) {
                changed = true;
            }
            if (ui::sliderFloat(tr("Point top"), &point.y, 0.0f, 1.0f, "%.3f")) {
                changed = true;
            }
        } else if (anyPicked) {
            ImGui::TextDisabled("%s", (std::to_string(pixelPointsPicked_.size()) + " " + tr("points picked")).c_str());
        }
    }
}

void App::drawPixelMultiEdit(bool& changed) {
    if (ui::section(tr("Edit the picked fixtures together"))) {
        ImGui::TextDisabled("%s", (std::to_string(pixelPicked_.size()) + " " + tr("fixtures picked. Ctrl and click picks more.")).c_str());
        const auto apply = [&](const PixelMultiEdit& edit) {
            if (applyMultiEdit(pixelEdit_, pixelPicked_, edit)) {
                changed = true;
            }
        };
        if (ImGui::Button(tr("Send these"))) {
            PixelMultiEdit edit;
            edit.setEnabled = true;
            edit.enabled = true;
            apply(edit);
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Do not send these"))) {
            PixelMultiEdit edit;
            edit.setEnabled = true;
            edit.enabled = false;
            apply(edit);
        }
        static const char* const groupNames[] = {"-", "1", "2", "3", "4", "5", "6", "7", "8"};
        comboChoice(tr("Group"), pixelMultiGroup_, std::vector<const char*>(groupNames, groupNames + 9));
        ImGui::SameLine();
        if (ImGui::Button(tr("Set the group"))) {
            PixelMultiEdit edit;
            edit.setGroup = true;
            edit.group = pixelMultiGroup_;
            apply(edit);
        }
        ui::sliderFloat(tr("Fixture brightness"), &pixelMulti_.brightness, 0.0f, 1.0f, "%.2f");
        ui::fieldLabel("");
        if (ImGui::Button(tr("Set the brightness"))) {
            PixelMultiEdit edit;
            edit.setBrightness = true;
            edit.brightness = pixelMulti_.brightness;
            apply(edit);
        }
        const std::string typeShown = pixelMulti_.personality.empty() ? std::string("RGB") : pixelMulti_.personality;
        if (ui::beginCombo(tr("Fixture type"), typeShown.c_str())) {
            for (const Personality& entry : builtinPersonalities()) {
                if (ImGui::Selectable(entry.name.c_str(), entry.name == typeShown)) {
                    pixelMulti_.personality = entry.name;
                }
            }
            for (const Personality& entry : pixelEdit_.personalities) {
                if (ImGui::Selectable(entry.name.c_str(), entry.name == typeShown)) {
                    pixelMulti_.personality = entry.name;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Set the type"))) {
            PixelMultiEdit edit;
            edit.setPersonality = true;
            edit.personality = typeShown;
            apply(edit);
        }
        gridCombo(pixelGridChoice_);
        const float grid = gridValue(pixelGridChoice_);
        const float step = grid > 0.0f ? grid : 0.01f;
        const auto move = [&](float dx, float dy) {
            if (moveFixtures(pixelEdit_, pixelPicked_, dx, dy, grid) > 0) {
                changed = true;
            }
        };
        if (ImGui::Button(tr("Left"))) {
            move(-step, 0.0f);
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Right"))) {
            move(step, 0.0f);
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Up"))) {
            move(0.0f, -step);
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Down"))) {
            move(0.0f, step);
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(grid <= 0.0f);
        if (ImGui::Button(tr("Snap the fixtures"))) {
            if (snapFixtures(pixelEdit_, pixelPicked_, grid) > 0) {
                changed = true;
            }
        }
        ImGui::EndDisabled();
        ImGui::SetNextItemWidth(ui::px(160.0f));
        ImGui::InputInt(tr("First universe"), &pixelRepatchUniverse_);
        pixelRepatchUniverse_ = std::clamp(pixelRepatchUniverse_, 0, kPixelMaxArtnetUniverse);
        ImGui::SameLine();
        if (ImGui::Button(tr("Patch one after the other"))) {
            if (repatchFixtures(pixelEdit_, pixelPicked_, pixelRepatchUniverse_) > 0) {
                changed = true;
            }
        }
        ImGui::SetItemTooltip("%s", tr("Every picked fixture starts at channel 1 of its own universe, in the order of the list."));
    }
}

void App::drawPixelMapWindow() {
    if (!pixelsOpen_) {
        return;
    }
    ui::setNextWindowSize(ImVec2(680.0f, 780.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("Pixel mapping")) + "###pixelWindow";
    if (!ui::beginTool(title.c_str(), &pixelsOpen_)) {
        ImGui::End();
        return;
    }
    PixelOutput& output = pixels_.output();
    if (!ImGui::IsAnyItemActive() && !(pixelEdit_ == output.config())) {
        pixelEdit_ = output.config();
    }
    bool changed = false;
    const auto commitWhenDone = [&]() {
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            changed = true;
        }
    };

    ImGui::TextWrapped("%s", tr("Sends the finished picture to LED matrices and strips over Art-Net. Every fixture reads its own part of the picture and gets its place in the Art-Net universes. Off by default."));
    {
        const bool focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::GetIO().WantTextInput;
        const bool undoKey = focused && ImGui::GetIO().KeyCtrl && !ImGui::GetIO().KeyShift && ImGui::IsKeyPressed(ImGuiKey_Z, false);
        const bool redoKey = focused && ImGui::GetIO().KeyCtrl && (ImGui::IsKeyPressed(ImGuiKey_Y, false) || (ImGui::GetIO().KeyShift && ImGui::IsKeyPressed(ImGuiKey_Z, false)));
        ImGui::BeginDisabled(pixelUndo_.empty());
        if ((ImGui::SmallButton(trId("Undo", "pixelUndo")) || undoKey) && !pixelUndo_.empty()) {
            pixelRedo_.push_back(output.config());
            pixelEdit_ = pixelUndo_.back();
            pixelUndo_.pop_back();
            pixels_.setConfig(pixelEdit_);
        }
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("%s", tr("Pixel mapping has its own list of 64 steps."));
        ImGui::SameLine();
        ImGui::BeginDisabled(pixelRedo_.empty());
        if ((ImGui::SmallButton(trId("Redo", "pixelRedo")) || redoKey) && !pixelRedo_.empty()) {
            pixelUndo_.push_back(output.config());
            pixelEdit_ = pixelRedo_.back();
            pixelRedo_.pop_back();
            pixels_.setConfig(pixelEdit_);
        }
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("%s", tr("Ctrl+Y while this window is in front"));
    }

    const PixelMode mode = pixelModeFromName(settings_.pixelMapMode);
    const PixelPlan& plan = output.plan();
    if (ui::section(tr("Mode"))) {
        if (ui::beginCombo(tr("Pixel output"), modeLabel(mode))) {
            for (const PixelMode choice : {PixelMode::Off, PixelMode::Offline, PixelMode::Live}) {
                if (ImGui::Selectable(modeLabel(choice), choice == mode)) {
                    settings_.pixelMapMode = pixelModeName(choice);
                    saveSettings(settings_);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SetItemTooltip("%s", tr("Off does nothing. Offline test works everything out and shows it below, but sends nothing. Live sends Art-Net to the address below."));
        if (mode == PixelMode::Live) {
            warnText(tr("Live: Art-Net goes to the address below, and the lights follow the picture. When you switch off, a black picture is sent first."));
        }
    }

    if (ui::section(tr("Preview"))) {
        drawPixelPreview(pixelEdit_);
        ImGui::TextDisabled("%s", mode == PixelMode::Off ? tr("Switch on Offline test or Live to see the colours. The squares show where each pixel reads the picture.") : tr("What is sent, drawn where each pixel reads the picture."));
    }

    if (ui::section(trId("Status", "pixelStatus"))) {
        const PixelStats& stats = output.stats();
        const ImVec4* stateColor = nullptr;
        std::string stateText = modeLabel(mode);
        if (mode == PixelMode::Live) {
            if (!output.error().empty()) {
                stateText = tr(output.error().c_str());
                stateColor = &kBad;
            } else if (output.quiet()) {
                stateText = tr("Standby (follower)");
            } else if (output.sending()) {
                stateColor = &kGood;
            } else {
                stateColor = &kWarn;
            }
        } else if (mode == PixelMode::Offline) {
            stateColor = &kWarn;
        }
        valueRow(tr("State"), stateText, stateColor);
        valueRow(tr("Pixels"), std::to_string(stats.pixels));
        valueRow(tr("Channels"), std::to_string(stats.channels));
        valueRow(tr("Universes"), std::to_string(stats.universes));
        if (mode != PixelMode::Off) {
            const bool lowered = stats.effectiveRate < pixelEdit_.rate;
            valueRow(tr("Packets per second"), std::to_string(stats.effectiveRate) + (lowered ? std::string("  (") + tr("lowered") + ")" : std::string()), lowered ? &kWarn : nullptr);
            valueRow(tr("Packets sent"), std::to_string(mode == PixelMode::Live ? stats.packets : stats.offlinePackets));
            valueRow(tr("Skipped, nothing changed"), std::to_string(stats.skipped));
            valueRow(tr("Data sent (KiB)"), fixed(static_cast<double>(stats.bytes) / 1024.0, 1));
            valueRow(tr("Work per frame (microseconds)"), fixed(stats.composeMicrosAverage, 0));
            if (mode == PixelMode::Live && pixelEdit_.fixtures.size() > 0 && output.test() == PixelTest::Off) {
                valueRow(tr("Delay from picture to packet (ms)"), fixed(stats.latencyMs, 1) + "  /  " + fixed(stats.latencyMsMax, 1));
            }
            const bool reduced = stats.powerScale < 0.999f;
            valueRow(tr("Brightness lowered by the power limit"), reduced ? fixed((1.0f - stats.powerScale) * 100.0f, 0) + " %" : std::string("-"), reduced ? &kWarn : nullptr);
            valueRow(tr("Picture memory (KiB)"), fixed(static_cast<double>(pixelSampler_.bytes()) / 1024.0, 0));
            if (ImGui::Button(tr("Reset the counters"))) {
                output.resetStats();
            }
        }
    }

    if (ui::section(tr("Output"))) {
        char host[65] = {};
        utf::copyTo(host, pixelEdit_.host);
        ImGui::SetNextItemWidth(ui::px(200.0f));
        if (ImGui::InputText(tr("Art-Net address"), host, sizeof(host))) {
            pixelEdit_.host = host;
        }
        commitWhenDone();
        ImGui::SetItemTooltip("%s", tr("An IPv4 address or localhost. Use the address of the LED controller; a broadcast address also works."));
        ImGui::SetNextItemWidth(ui::px(160.0f));
        ImGui::InputInt(tr("Port"), &pixelEdit_.port);
        commitWhenDone();
        if (ui::sliderInt(tr("Frames per second"), &pixelEdit_.rate, 1, kPixelMaxRate)) {
            changed = true;
        }
        ImGui::SetItemTooltip("%s", tr("How often the picture is sent. It is lowered on its own when the universes would send more than 1,500 packets per second."));
        if (ui::sliderFloat(tr("Brightness"), &pixelEdit_.master, 0.0f, 1.0f, "%.2f")) {
            changed = true;
        }
        if (ui::sliderFloat(tr("Highest level"), &pixelEdit_.maxLevel, kPixelMinLimit, 1.0f, "%.2f")) {
            changed = true;
        }
        ImGui::SetItemTooltip("%s", tr("No colour channel goes above this level."));
        if (ui::sliderFloat(tr("Power limit"), &pixelEdit_.powerLimit, kPixelMinLimit, 1.0f, "%.2f")) {
            changed = true;
        }
        ImGui::SetItemTooltip("%s", tr("Lowers all pixels together when the sum of all channels would pass this share of full white, to protect the power supplies."));
        if (ui::sliderFloat(tr("Gamma"), &pixelEdit_.gamma, 1.0f, 3.0f, "%.2f")) {
            changed = true;
        }
        ImGui::SetItemTooltip("%s", tr("1.0 leaves the picture as it is. 2.2 is common for LEDs so that dark and middle tones look right."));
        if (ImGui::Checkbox(tr("Take white out of the colour"), &pixelEdit_.extractWhite)) {
            changed = true;
        }
        ImGui::SetItemTooltip("%s", tr("For RGBW pixels the white part of a colour goes to the white channel and is taken away from red, green and blue."));
        if (ui::sliderInt(tr("Picture detail (width)"), &pixelEdit_.sampleWidth, kPixelMinSampleWidth, kPixelMaxSampleWidth)) {
            changed = true;
        }
        ImGui::SetItemTooltip("%s", tr("The width of the small picture that the fixtures read. Wider reads finer detail and costs a little more."));
    }

    if (ui::section(tr("Test pattern"))) {
        std::vector<const char*> tests;
        for (int i = 0; i < kPixelTestCount; ++i) {
            tests.push_back(testLabel(static_cast<PixelTest>(i)));
        }
        pixelTestChoice_ = static_cast<int>(output.test());
        if (comboChoice(tr("Pattern"), pixelTestChoice_, tests)) {
            output.setTest(static_cast<PixelTest>(pixelTestChoice_));
        }
        ImGui::SetItemTooltip("%s", tr("Test patterns replace the picture, are not saved and are off at every start. The wire patterns follow the cable and show the patch. The picture patterns are read through the layout and show position, turn and direction."));
        if (output.test() != PixelTest::Off && mode == PixelMode::Off) {
            warnText(tr("Switch on Offline test or Live to see the pattern."));
        }

        if (ui::collapsingHeader(tr("Groups"))) {
            for (int i = 0; i < kPixelGroups; ++i) {
                const std::string label = std::string(tr("Group")) + " " + std::to_string(i + 1);
                if (ui::sliderFloat(label.c_str(), &pixelEdit_.groups[static_cast<size_t>(i)], 0.0f, 1.0f, "%.2f")) {
                    changed = true;
                }
            }
        }
    }

    if (ui::section(tr("Fixtures"))) {
        const bool room = pixelEdit_.fixtures.size() < kPixelMaxFixtures;
        ImGui::BeginDisabled(!room);
        auto addFixture = [&](PixelFixture fixture) {
            fixture.universe = pixelNextUniverse(pixelEdit_);
            pixelEdit_.fixtures.push_back(fixture);
            pixelSelected_ = static_cast<int>(pixelEdit_.fixtures.size()) - 1;
            pixelPicked_ = {pixelSelected_};
            pixelPointsPicked_.clear();
            changed = true;
        };
        if (ImGui::Button(tr("Add a matrix"))) {
            PixelFixture fixture = makePixelMatrix(16, 16);
            fixture.name = tr("Matrix");
            addFixture(fixture);
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Add a strip"))) {
            PixelFixture fixture = makePixelStrip(60);
            fixture.name = tr("Strip");
            addFixture(fixture);
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Add a ring"))) {
            PixelFixture fixture = makePixelRing(pixelRingCount_);
            fixture.name = tr("Ring");
            addFixture(fixture);
        }
        ImGui::EndDisabled();
        pixelSelected_ = std::clamp(pixelSelected_, 0, std::max(0, static_cast<int>(pixelEdit_.fixtures.size()) - 1));
        pixelPicked_ = cleanSelection(pixelPicked_, pixelEdit_.fixtures.size());
        if (pixelPicked_.empty()) {
            pixelPicked_ = {pixelSelected_};
        } else if (!contains(pixelPicked_, pixelSelected_)) {
            pixelSelected_ = pixelPicked_.front();
        }
        const bool any = !pixelEdit_.fixtures.empty();
        ImGui::BeginDisabled(!any || !room);
        ImGui::SameLine();
        if (ImGui::Button(tr("Duplicate"))) {
            PixelFixture copy = pixelEdit_.fixtures[static_cast<size_t>(pixelSelected_)];
            copy.universe = pixelNextUniverse(pixelEdit_);
            pixelEdit_.fixtures.push_back(copy);
            pixelSelected_ = static_cast<int>(pixelEdit_.fixtures.size()) - 1;
            pixelPicked_ = {pixelSelected_};
            pixelPointsPicked_.clear();
            changed = true;
        }
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!any);
        ImGui::SameLine();
        if (ImGui::Button(tr("Remove"))) {
            std::vector<int> removed = pixelPicked_;
            for (auto it = removed.rbegin(); it != removed.rend(); ++it) {
                pixelEdit_.fixtures.erase(pixelEdit_.fixtures.begin() + *it);
            }
            pixelSelected_ = std::max(0, removed.front() - 1);
            pixelPicked_ = {pixelSelected_};
            pixelPointsPicked_.clear();
            changed = true;
        }
        ImGui::EndDisabled();
        if (!any) {
            ImGui::TextDisabled("%s", tr("No fixtures yet. Add a matrix, a strip or a ring."));
        }
        for (size_t i = 0; i < pixelEdit_.fixtures.size(); ++i) {
            bool failed = false;
            for (const PixelIssue& issue : plan.issues) {
                failed = failed || (issue.error && issue.fixture == static_cast<int>(i));
            }
            ImGui::PushID(static_cast<int>(i));
            if (failed) {
                ImGui::PushStyleColor(ImGuiCol_Text, kBad);
            } else if (!pixelEdit_.fixtures[i].enabled) {
                ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyle().Colors[ImGuiCol_TextDisabled]);
            }
            if (ImGui::Selectable(fixtureTitle(pixelEdit_.fixtures[i], i).c_str(), contains(pixelPicked_, static_cast<int>(i)))) {
                if (ImGui::GetIO().KeyCtrl) {
                    pixelPicked_ = toggleInSelection(pixelPicked_, static_cast<int>(i), pixelEdit_.fixtures.size());
                    if (pixelPicked_.empty()) {
                        pixelPicked_ = {static_cast<int>(i)};
                    }
                    pixelSelected_ = contains(pixelPicked_, static_cast<int>(i)) ? static_cast<int>(i) : pixelPicked_.front();
                } else {
                    pixelSelected_ = static_cast<int>(i);
                    pixelPicked_ = {pixelSelected_};
                }
                pixelPointsPicked_.clear();
            }
            if (failed || !pixelEdit_.fixtures[i].enabled) {
                ImGui::PopStyleColor();
            }
            ImGui::PopID();
        }
        if (any && pixelPicked_.size() > 1) {
            ImGui::Separator();
            drawPixelMultiEdit(changed);
        }
        if (any) {
            PixelFixture& selected = pixelEdit_.fixtures[static_cast<size_t>(pixelSelected_)];
            ImGui::Separator();
            ImGui::PushID(pixelSelected_);
            drawPixelFixture(selected, changed);
            ImGui::PopID();
            for (const PixelFixturePlan& entry : plan.fixtures) {
                if (entry.fixture != pixelSelected_) {
                    continue;
                }
                int first = 1 << 30;
                int last = 0;
                for (int i = 0; i < entry.count; ++i) {
                    const PixelCompiled& pixel = plan.pixels[static_cast<size_t>(entry.first + i)];
                    for (int k = 0; k < entry.channels; ++k) {
                        const int universeIndex = static_cast<int>(pixel.slot[static_cast<size_t>(k)] / kPixelChannels);
                        const int universe = plan.universes[static_cast<size_t>(universeIndex)];
                        first = std::min(first, universe);
                        last = std::max(last, universe);
                    }
                }
                char line[160];
                std::snprintf(line, sizeof(line), tr("%d pixels, %d channels, universes %d to %d"), entry.count, entry.count * entry.channels, first, last);
                ImGui::TextDisabled("%s", line);
            }
        }

        if (ui::collapsingHeader(trId("Fixture types", "hdrFixtureTypes"))) {
            drawPixelPersonalities(changed);
        }
    }

    if (ui::section(tr("Checks"))) {
        const std::vector<std::string> conflicts = pixelDmxConflicts(plan, pixelEdit_, settings_.dmx);
        if (plan.issues.empty() && conflicts.empty()) {
            ImGui::TextDisabled("%s", tr("No problems found."));
        }
        for (const PixelIssue& issue : plan.issues) {
            const std::string text = std::string(tr(issue.text.c_str())) + issue.detail;
            if (issue.error) {
                ImGui::PushStyleColor(ImGuiCol_Text, kBad);
                ImGui::TextWrapped("%s", text.c_str());
                ImGui::PopStyleColor();
            } else {
                warnText(text);
            }
        }
        if (!conflicts.empty()) {
            std::string list;
            for (const std::string& universe : conflicts) {
                list += (list.empty() ? "" : ", ") + universe;
            }
            warnText(std::string(tr("An Art-Net universe is also used by the DMX channels in Settings, Stage: ")) + list);
        }
        ImGui::Spacing();
        ImGui::TextDisabled("%s", tr("The layout is saved as pixelmap.json in the user data folder."));

    }

    if (changed) {
        if (!(pixelEdit_ == output.config())) {
            pixelUndo_.push_back(output.config());
            if (pixelUndo_.size() > 64) {
                pixelUndo_.erase(pixelUndo_.begin());
            }
            pixelRedo_.clear();
        }
        pixels_.setConfig(pixelEdit_);
    }
    ImGui::End();
}

}
