#include "app/app.hpp"
#include "platform/platform.hpp"

#include "app/ui_common.hpp"
#include "app/value_column.hpp"
#include "core/log.hpp"
#include "core/pixel_map.hpp"
#include "core/settings.hpp"
#include "core/utf.hpp"

#include <algorithm>
#include <array>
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
const ImVec4 kNote(0.62f, 0.72f, 0.85f, 1.0f);

constexpr float kLabelColumn = 210.0f;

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

const ImVec4& levelColor(StageLevel level) {
    if (level == StageLevel::Problem) {
        return kBad;
    }
    return level == StageLevel::Warning ? kWarn : kNote;
}

std::string placeText(int universe, int channel) {
    return std::to_string(universe) + "/" + std::to_string(channel);
}

std::string blockText(int cell) {
    if (cell < 0) {
        return "-";
    }
    int column = 0;
    int row = 0;
    vrslPixel(cell, column, row);
    return std::to_string(column + 1) + "/" + std::to_string(row + 1);
}

std::string placeIn(StripShape shape, bool pad, int universe, int channel) {
    shape.pad = pad;
    const std::string place = stripPlace(shape, universe, channel);
    return place.empty() ? std::string("-") : place;
}

const char* layoutName(bool pad) {
    return pad ? tr("40 columns per universe (520 cells)") : tr("Universes back to back (512 cells)");
}

const char* testName(StageTest test) {
    switch (test) {
    case StageTest::Full:
        return tr("All 255");
    case StageTest::Ramp:
        return tr("Ramp");
    case StageTest::Chase:
        return tr("Chase");
    case StageTest::Single:
        return tr("Single channel");
    case StageTest::Sector:
        return tr("Sector");
    case StageTest::Corners:
        return tr("Strip corners");
    case StageTest::Off:
        break;
    }
    return tr("Off");
}

const char* paramTypeName(VrchatType type) {
    if (type == VrchatType::Int) {
        return tr("Int");
    }
    return type == VrchatType::Bool ? tr("Bool") : tr("Float");
}

std::string issueText(const ToolIssue& issue) {
    std::string text = trMessage(issue.text);
    if (!issue.detail.empty()) {
        text += issue.text.back() == ' ' ? issue.detail : " (" + issue.detail + ")";
    }
    return text;
}

const char* targetKind(const std::string& host) {
    if (!validStageHost(host)) {
        return tr("Not a valid address");
    }
    if (isBroadcastHost(host)) {
        return tr("Looks like a broadcast address");
    }
    return isLoopbackHost(host) ? tr("This computer") : tr("Another computer");
}

bool stepButtons(int& value, int low, int high) {
    bool changed = false;
    ImGui::SameLine();
    if (ImGui::Button("<") && value > low) {
        --value;
        changed = true;
    }
    ImGui::SameLine();
    if (ImGui::Button(">") && value < high) {
        ++value;
        changed = true;
    }
    return changed;
}

const char* placeName(const DmxConfig& dmx) {
    if (dmx.stripSide != StripSide::None) {
        return dmx.stripSide == StripSide::Left ? tr("Left edge") : tr("Right edge");
    }
    return dmx.stripAtTop ? tr("Top edge") : tr("Bottom edge");
}

void drawStripGrid(const char* id, const std::uint8_t* pixels, const StripShape& shape, const DmxConfig& dmx, int highlightLane) {
    std::array<int, kVrslCells> laneAt;
    laneAt.fill(-1);
    for (size_t i = 0; i < dmx.lanes.size(); ++i) {
        const DmxLane& lane = dmx.lanes[i];
        int color = 0;
        const int cell = stripCell(shape, lane.universe, lane.channel, color);
        if (cell >= 0) {
            laneAt[static_cast<size_t>(cell)] = static_cast<int>(i);
        }
        if (lane.fine && lane.channel < kDmxChannels) {
            const int low = stripCell(shape, lane.universe, lane.channel + 1, color);
            if (low >= 0) {
                laneAt[static_cast<size_t>(low)] = static_cast<int>(i);
            }
        }
    }
    const float available = ImGui::GetContentRegionAvail().x;
    const float cell = std::max(3.0f, std::floor(available / static_cast<float>(kVrslColumns)));
    const ImVec2 size(cell * static_cast<float>(kVrslColumns), cell * static_cast<float>(kVrslRows));
    ImGui::PushID(id);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImGui::Dummy(size);
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const int stride = shape.pad ? kVrslSectorsPerUniverse * kVrslRows : kDmxChannels;
    const int sectors = shape.vertical() ? kVrslVerticalSectors : kVrslColumns;
    const ImU32 accent = ImGui::GetColorU32(ui::kAccent);
    for (int row = 0; row < kVrslRows; ++row) {
        for (int column = 0; column < sectors; ++column) {
            const int index = column * kVrslRows + row;
            const std::uint8_t* pixel = pixels + (row * kVrslColumns + column) * kVrslColors;
            const int value = std::max({pixel[0], pixel[1], pixel[2]});
            const int lane = laneAt[static_cast<size_t>(index)];
            const ImVec2 low(origin.x + cell * static_cast<float>(column), origin.y + cell * static_cast<float>(row));
            const ImVec2 high(low.x + cell - 1.0f, low.y + cell - 1.0f);
            ImU32 fill = IM_COL32(pixel[0], pixel[1], pixel[2], 255);
            if (lane >= 0 && value == 0) {
                fill = IM_COL32(70, 40, 10, 255);
            } else if (value == 0) {
                fill = IM_COL32(18, 18, 18, 255);
            }
            draw->AddRectFilled(low, high, fill);
            if (lane >= 0) {
                draw->AddRect(low, high, lane == highlightLane ? IM_COL32(255, 235, 60, 255) : accent, 0.0f, 0, lane == highlightLane ? 2.0f : 1.0f);
            }
            if (index > 0 && index % stride == 0) {
                draw->AddLine(ImVec2(low.x - 1.0f, low.y), ImVec2(low.x - 1.0f, low.y + cell), IM_COL32(80, 200, 255, 255), 2.0f);
            }
        }
    }
    if (ImGui::IsMouseHoveringRect(origin, ImVec2(origin.x + size.x, origin.y + size.y))) {
        const ImVec2 mouse = ImGui::GetMousePos();
        const int column = std::clamp(static_cast<int>((mouse.x - origin.x) / cell), 0, kVrslColumns - 1);
        const int row = std::clamp(static_cast<int>((mouse.y - origin.y) / cell), 0, kVrslRows - 1);
        const int index = column * kVrslRows + row;
        int universe = 0;
        int channel = 0;
        ImGui::BeginTooltip();
        ImGui::Text("%s %d / %d", tr("Block"), column + 1, row + 1);
        if (column < sectors && vrslChannelOfCell(index, shape.pad, universe, channel)) {
            ImGui::Text("%s %s", tr("Channel"), placeText(universe, channel).c_str());
        } else {
            ImGui::TextUnformatted(tr("No channel belongs to this block"));
        }
        const std::uint8_t* pixel = pixels + (row * kVrslColumns + column) * kVrslColors;
        if (shape.rgb) {
            ImGui::Text("%s %d / %d / %d", tr("Value"), static_cast<int>(pixel[0]), static_cast<int>(pixel[1]), static_cast<int>(pixel[2]));
        } else {
            ImGui::Text("%s %d", tr("Value"), static_cast<int>(pixel[0]));
        }
        const int lane = laneAt[static_cast<size_t>(index)];
        if (lane >= 0) {
            ImGui::Text("%s %s", tr("Row"), dmx.lanes[static_cast<size_t>(lane)].name.c_str());
        }
        ImGui::EndTooltip();
    }
    ImGui::PopID();
}

}

void App::closeStageTool() {
    StageToolUi& tool = stageTool_;
    if (!tool.active) {
        return;
    }
    tool.probe.clear();
    if (tool.profiles.dirty()) {
        tool.profiles.save();
    }
    if (tool.startedTest && stage_.test() != StageTest::Off) {
        stage_.setTest(StageTest::Off);
    }
    tool.startedTest = false;
    tool.reportValid = false;
    tool.report = StageMapReport{};
    tool.checks.clear();
    tool.active = false;
}

void App::applyToolProfile(const StageProfile& profile) {
    StageToolUi& tool = stageTool_;
    const StageApplyReport report = applyStageProfile(profile, settings_.dmx, settings_.vrchat);
    stageDirty_ = true;
    std::string text = std::string(tr("Profile applied")) + ": " + std::to_string(report.lanesAfter) + " " + tr("channel rows") + ", " + std::to_string(report.paramsAfter) + " " + tr("parameters");
    if (report.artnetSwitchedOff) {
        text += ". " + std::string(tr("Art-Net was switched off because its address changed"));
    }
    if (report.vrchatSwitchedOff) {
        text += ". " + std::string(tr("VRChat output was switched off because its address changed"));
    }
    tool.profileMessage = text;
    tool.profileMessageGood = true;
}

void App::drawStageToolOverview() {
    StageToolUi& tool = stageTool_;
    const DmxConfig& dmx = settings_.dmx;
    const VrchatConfig& vrchat = settings_.vrchat;
    ImGui::TextWrapped("%s", tr("This view shows what the Art-Net output, the VRSL strip and the VRChat parameters are doing right now. It only reads. Nothing is sent from here unless you press a button on the Connection tab."));

    if (ui::section(tr("State"))) {
        if (!dmx.artnetEnabled) {
            valueRow(tr("Art-Net"), tr("Off, nothing is sent"));
        } else if (!stage_.artnetError().empty()) {
            valueRow(tr("Art-Net"), trMessage(stage_.artnetError()), &kBad);
        } else if (stage_.quiet()) {
            valueRow(tr("Art-Net"), tr("Standby (follower)"));
        } else {
            valueRow(tr("Art-Net"), std::string(tr("Sending to ")) + dmx.artnetHost + ":" + std::to_string(dmx.artnetPort) + ", " + fixed(tool.artnetRate, 1) + " " + tr("packets per second") + ", " + std::to_string(stage_.artnetPackets()) + " " + tr("packets"), &kGood);
        }
        if (!dmx.stripEnabled) {
            valueRow(tr("VRSL strip"), tr("Off"));
        } else {
            const StripShape shape = stripShape(dmx);
            const StripArea area = stripArea(shape, engine_.width(), engine_.height());
            valueRow(tr("VRSL strip"), std::string(tr("On")) + ", " + placeName(dmx) + ", " + layoutName(shape.pad) + ", " + fixed(area.width, 0) + " x " + fixed(area.height, 0) + " px", &kGood);
        }
        if (!vrchat.enabled && !vrchat.chat) {
            valueRow(tr("VRChat OSC"), tr("Off, nothing is sent"));
        } else if (!stage_.vrchatError().empty()) {
            valueRow(tr("VRChat OSC"), trMessage(stage_.vrchatError()), &kBad);
        } else {
            valueRow(tr("VRChat OSC"), std::string(tr("Sending to ")) + vrchat.host + ":" + std::to_string(vrchat.port) + ", " + fixed(tool.vrchatRate, 1) + " " + tr("packets per second") + ", " + std::to_string(stage_.vrchatPackets()) + " " + tr("packets"), &kGood);
        }
        if (stage_.test() != StageTest::Off) {
            valueRow(tr("Test pattern"), testName(stage_.test()), &kWarn);
        } else {
            valueRow(tr("Test pattern"), tr("None"));
        }
        if (ImGui::Button(tr("Open Stage settings"))) {
            openSettings(SettingsStage);
        }
    }

    if (ui::section(tr("Checks"))) {
        for (const ToolIssue& issue : tool.checks) {
            const char* label = issue.level == StageLevel::Problem ? tr("Problem") : (issue.level == StageLevel::Warning ? tr("Warning") : tr("Note"));
            ImGui::PushStyleColor(ImGuiCol_Text, levelColor(issue.level));
            ImGui::TextWrapped("%s: %s", label, issueText(issue).c_str());
            ImGui::PopStyleColor();
        }
    }

    if (ui::section(tr("Universes"))) {
        if (ImGui::BeginTable("##toolUniverses", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableSetupColumn(tr("Universe"));
            ImGui::TableSetupColumn(tr("Art-Net universe"));
            ImGui::TableSetupColumn(tr("Rows"));
            ImGui::TableSetupColumn(tr("Channels above 0"));
            ImGui::TableHeadersRow();
            for (int u = 0; u < kDmxUniverses; ++u) {
                int rows = 0;
                for (const DmxLane& lane : dmx.lanes) {
                    rows += lane.universe == u + 1 ? 1 : 0;
                }
                int active = 0;
                for (const std::uint8_t value : stage_.universes()[static_cast<size_t>(u)]) {
                    active += value != 0 ? 1 : 0;
                }
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::Text("%d", u + 1);
                ImGui::TableNextColumn();
                ImGui::Text("%d", artnetUniverse(dmx, u));
                ImGui::TableNextColumn();
                ImGui::Text("%d", rows);
                ImGui::TableNextColumn();
                ImGui::Text("%d", active);
            }
            ImGui::EndTable();
        }
    }

    if (ui::section(tr("VRChat parameters"))) {
        const std::vector<StageParamRow> rows = previewVrchatParams(vrchat, [this](int id) { return engine_.sourceValue(id); });
        if (rows.empty()) {
            ImGui::TextDisabled("%s", tr("No parameters are set"));
        } else if (ImGui::BeginTable("##toolParams", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableSetupColumn(tr("Address"));
            ImGui::TableSetupColumn(tr("Type"));
            ImGui::TableSetupColumn(tr("Value"));
            ImGui::TableSetupColumn(tr("Would send"));
            ImGui::TableHeadersRow();
            for (const StageParamRow& row : rows) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(row.address.c_str());
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(paramTypeName(row.type));
                ImGui::TableNextColumn();
                ImGui::Text("%.3f", static_cast<double>(row.value));
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(row.sent.c_str());
            }
            ImGui::EndTable();
        }
        ImGui::TextDisabled("%s", tr("VRChat decides which parameters of an avatar it accepts. A name that the avatar does not have is ignored."));
    }
}

void App::drawStageToolStrip() {
    StageToolUi& tool = stageTool_;
    const DmxConfig& dmx = settings_.dmx;
    ImGui::TextWrapped("%s", tr("The VRSL strip as the program computes it. Blocks with an outline belong to a channel row. A blue line marks where the next universe starts."));
    const int highlight = tool.highlightLane;
    tool.highlightLane = -1;
    const StripShape used = stripShape(dmx);
    StripShape other = used;
    other.pad = !used.pad;
    for (const StripShape& shape : {used, other}) {
        const bool inUse = shape == used;
        if (!inUse && used.rgb) {
            break;
        }
        std::vector<std::uint8_t>& grid = inUse ? tool.gridUsed : tool.gridOther;
        renderStrip(stage_.universes(), shape, grid.data());
        ImGui::Spacing();
        ImGui::TextUnformatted(layoutName(shape.pad));
        if (inUse) {
            ImGui::SameLine();
            ImGui::TextColored(kGood, "%s", tr("(in use)"));
        }
        drawStripGrid(inUse ? "used" : "other", grid.data(), shape, dmx, highlight);
    }
    if (!used.vertical()) {
        ImGui::TextDisabled("%s", tr("120 columns by 13 rows. Cells run down a column first."));
    }

    if (ui::section(tr("Channel rows"))) {
        if (dmx.lanes.empty()) {
            ImGui::TextDisabled("%s", tr("No channel rows are set"));
            return;
        }
        if (ImGui::BeginTable("##toolRows", used.rgb ? 5 : 6, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_ScrollY, ImVec2(0.0f, ui::px(220.0f)))) {
            ImGui::TableSetupColumn(tr("Name"));
            ImGui::TableSetupColumn(tr("Universe / channel"));
            ImGui::TableSetupColumn(tr("Art-Net universe"));
            if (!used.rgb) {
                ImGui::TableSetupColumn(tr("Back to back"));
            }
            ImGui::TableSetupColumn(tr("40 columns"));
            ImGui::TableSetupColumn(tr("Value"));
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableHeadersRow();
            for (const StageMapRow& row : tool.report.rows) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::PushID(row.lane);
                ImGui::Selectable(row.name.c_str(), highlight == row.lane, ImGuiSelectableFlags_SpanAllColumns);
                if (ImGui::IsItemHovered()) {
                    tool.highlightLane = row.lane;
                }
                ImGui::PopID();
                ImGui::TableNextColumn();
                ImGui::TextUnformatted((placeText(row.universe, row.channel) + (row.fine ? " + 16 bit" : "")).c_str());
                ImGui::TableNextColumn();
                ImGui::Text("%d", row.artnetUniverse);
                if (!used.rgb) {
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(placeIn(used, false, row.universe, row.channel).c_str());
                }
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(placeIn(used, true, row.universe, row.channel).c_str());
                ImGui::TableNextColumn();
                ImGui::Text("%d", static_cast<int>(stage_.universes()[static_cast<size_t>(row.universe - 1)][static_cast<size_t>(row.channel - 1)]));
            }
            ImGui::EndTable();
        }
        for (const ToolIssue& issue : tool.report.issues) {
            coloredText(issueText(issue), levelColor(issue.level));
        }
    }
}

void App::drawStageToolPatterns() {
    StageToolUi& tool = stageTool_;
    const DmxConfig& dmx = settings_.dmx;
    ImGui::TextWrapped("%s", tr("Test patterns replace the channel rows on Art-Net and in the strip until you pick Off. They are not saved. While one runs, all universes are sent if Art-Net is on."));
    const StageTest current = stage_.test();
    const struct {
        StageTest test;
        const char* label;
    } buttons[] = {{StageTest::Off, "Off"}, {StageTest::Full, "All 255"}, {StageTest::Ramp, "Ramp"}, {StageTest::Chase, "Chase"}, {StageTest::Single, "Single channel"}, {StageTest::Sector, "Sector"}, {StageTest::Corners, "Strip corners"}};
    for (size_t i = 0; i < 7; ++i) {
        if (i > 0 && i != 4) {
            ImGui::SameLine();
        }
        const bool active = current == buttons[i].test;
        if (active) {
            ImGui::PushStyleColor(ImGuiCol_Button, ui::kAccentDim);
        }
        if (ImGui::Button(tr(buttons[i].label))) {
            stage_.setTest(buttons[i].test);
            tool.startedTest = buttons[i].test != StageTest::Off;
        }
        if (active) {
            ImGui::PopStyleColor();
        }
    }
    valueRow(tr("Art-Net"), dmx.artnetEnabled ? tr("On, the pattern is sent") : tr("Off, the pattern does not leave the program"), dmx.artnetEnabled ? &kWarn : nullptr);
    valueRow(tr("VRSL strip"), dmx.stripEnabled ? tr("On, the pattern is drawn into the video") : tr("Off, the pattern is not drawn"));

    const StripShape shape = stripShape(dmx);
    StageTestParams params = stage_.testParams();
    bool changed = false;
    if (current == StageTest::Single) {
        if (ui::section(tr("Single channel"))) {
            ImGui::TextWrapped("%s", tr("Lights one channel. Send the same channel from HNode and compare which block lights up in the strip."));
            ImGui::SetNextItemWidth(ui::px(80.0f));
            changed |= ImGui::InputInt(tr("Universe"), &params.universe, 0, 0);
            ImGui::SetNextItemWidth(ui::px(120.0f));
            changed |= ImGui::InputInt(tr("Channel"), &params.channel, 1, 10);
            changed |= stepButtons(params.channel, 1, kDmxChannels);
            ImGui::SetNextItemWidth(ui::px(220.0f));
            changed |= ui::sliderInt(tr("Value"), &params.value, 0, 255);
            params.universe = std::clamp(params.universe, 1, kDmxUniverses);
            params.channel = std::clamp(params.channel, 1, kDmxChannels);
            if (!shape.rgb) {
                valueRow(tr("Back to back"), placeIn(shape, false, params.universe, params.channel));
            }
            valueRow(tr("40 columns"), placeIn(shape, true, params.universe, params.channel));
        }
    } else if (current == StageTest::Sector) {
        if (ui::section(tr("Sector"))) {
            ImGui::TextWrapped("%s", tr("Lights the 13 blocks of one column. A fixture that uses 13 channels reads one column."));
            ImGui::SetNextItemWidth(ui::px(120.0f));
            changed |= ImGui::InputInt(tr("Sector"), &params.sector, 1, 10);
            changed |= stepButtons(params.sector, 1, kStageSectors);
            ImGui::SetNextItemWidth(ui::px(220.0f));
            changed |= ui::sliderInt(tr("Value"), &params.value, 0, 255);
            params.sector = std::clamp(params.sector, 1, kStageSectors);
            for (const bool pad : {false, true}) {
                int fu = 0;
                int fc = 0;
                int lu = 0;
                int lc = 0;
                const int count = stripSectorChannels(params.sector, pad, fu, fc, lu, lc);
                std::string text = count == 0 ? std::string(tr("No channel belongs to this column")) : placeText(fu, fc) + " - " + placeText(lu, lc) + " (" + std::to_string(count) + " " + tr("channels") + ")";
                valueRow(layoutName(pad), text);
            }
        }
    } else if (current == StageTest::Corners) {
        if (ui::section(tr("Strip corners"))) {
            ImGui::TextWrapped("%s", tr("Lights the four corner blocks of the strip. Use it to check the size and the orientation of the strip in the video."));
            ImGui::SetNextItemWidth(ui::px(220.0f));
            changed |= ui::sliderInt(tr("Value"), &params.value, 0, 255);
            std::array<int, 4> corners = stripCornerCells();
            if (shape.vertical()) {
                corners[2] = (kVrslVerticalSectors - 1) * kVrslRows;
                corners[3] = kVrslVerticalSectors * kVrslRows - 1;
            }
            for (const int cell : corners) {
                std::string text;
                for (const bool pad : {false, true}) {
                    if (!pad && shape.rgb) {
                        continue;
                    }
                    int universe = 0;
                    int channel = 0;
                    text += std::string(pad ? "   " : "") + (pad ? tr("40 columns") : tr("Back to back")) + ": " + (vrslChannelOfCell(cell, pad, universe, channel) ? placeText(universe, channel) : std::string(tr("no channel")));
                }
                valueRow((std::string(tr("Block")) + " " + (shape.vertical() ? std::to_string(cell % kVrslRows + 1) + "/" + std::to_string(cell / kVrslRows + 1) : blockText(cell))).c_str(), text);
            }
        }
    }
    if (changed) {
        stage_.setTestParams(params);
    }

    if (ui::section(tr("How to compare with HNode"))) {
        ImGui::TextWrapped("%s", tr("1. Use the same Art-Net universe in HNode and here. 2. Pick Single channel, send the same channel from HNode and look at the strip. 3. If the lit block differs, open an issue with a picture of both strips."));
    }
}

void App::drawStageToolConnection() {
    StageToolUi& tool = stageTool_;
    StageProbe& probe = tool.probe;
    const DmxConfig& dmx = settings_.dmx;
    const VrchatConfig& vrchat = settings_.vrchat;
    ImGui::TextWrapped("%s", tr("Every test here runs only when you press its button, stops by itself and sends nothing else. Nothing runs while this window is closed."));

    if (ui::section(tr("Art-Net node"))) {
        valueRow(tr("Address"), dmx.artnetHost + ":" + std::to_string(dmx.artnetPort));
        valueRow(tr("Kind"), targetKind(dmx.artnetHost));
        ImGui::TextDisabled("%s", tr("An ArtPoll is one small packet to this address. A node that answers shows its name and the universes it outputs. Polling a broadcast address is not offered."));
        const bool artnetOk = validStageHost(dmx.artnetHost) && !isBroadcastHost(dmx.artnetHost);
        ImGui::BeginDisabled(!artnetOk || probe.running());
        if (ImGui::Button(tr("Send one ArtPoll"))) {
            std::string error;
            tool.artnetNote.clear();
            if (!probe.startArtPoll(dmx.artnetHost, dmx.artnetPort, error)) {
                tool.artnetNote = error;
            }
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ui::px(130.0f));
        ImGui::InputText("##artDiscovery", tool.discoveryAddress, sizeof(tool.discoveryAddress));
        ImGui::SetItemTooltip("%s", tr("Broadcast address of your network, for example 2.255.255.255 or 192.168.1.255"));
        ImGui::SameLine();
        ImGui::BeginDisabled(probe.running());
        if (ImGui::Button(tr("Find all nodes"))) {
            std::string error;
            tool.artnetNote.clear();
            if (!probe.startArtDiscovery(tool.discoveryAddress, dmx.artnetPort, error)) {
                tool.artnetNote = error;
            }
        }
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("%s", tr("Sends one ArtPoll to the broadcast address and lists every node that answers within three seconds."));
        if (!tool.artnetNote.empty()) {
            coloredText(trMessage(tool.artnetNote), kBad);
        }
        const NetProbeResult& result = probe.result();
        if (result.kind == NetProbeKind::ArtPoll) {
            ImGui::TextUnformatted(trMessage(result.message).c_str());
            if (result.state == NetProbeState::Running) {
                ImGui::ProgressBar(static_cast<float>(result.elapsed / std::max(result.limit, 0.001)), ImVec2(ui::px(260.0f), 0.0f));
            }
            if (result.state != NetProbeState::Idle) {
                ImGui::TextDisabled("%s %d, %llu %s", tr("Listening on port"), result.listenPort, result.packets, tr("packets"));
            }
            if (result.state == NetProbeState::Done && !result.discovery && !result.nodes.empty() && !result.targetReplied) {
                coloredText(tr("The node at the polled address did not answer, but other nodes did."), kWarn);
            }
            for (const ArtNodeInfo& node : result.nodes) {
                ImGui::Separator();
                ImGui::Text("%s  (%s)", node.shortName.c_str(), node.ip.c_str());
                if (node.ip != dmx.artnetHost) {
                    ImGui::SameLine();
                    ImGui::PushID(node.ip.c_str());
                    if (ImGui::SmallButton(tr("Send DMX here"))) {
                        settings_.dmx.artnetHost = node.ip;
                        stageDirty_ = true;
                        toast(std::string(tr("Art-Net address set to ")) + node.ip);
                    }
                    ImGui::PopID();
                }
                if (!node.longName.empty()) {
                    ImGui::TextDisabled("%s", node.longName.c_str());
                }
                if (!node.report.empty()) {
                    ImGui::TextDisabled("%s", node.report.c_str());
                }
                std::string outputs;
                for (const int universe : node.outputs) {
                    outputs += (outputs.empty() ? "" : ", ") + std::to_string(universe);
                }
                valueRow(tr("Outputs Art-Net universes"), outputs.empty() ? std::string(tr("none reported")) : outputs);
                std::string wanted;
                for (int u = 0; u < kDmxUniverses; ++u) {
                    bool used = false;
                    for (const DmxLane& lane : dmx.lanes) {
                        used = used || lane.universe == u + 1;
                    }
                    if (used) {
                        const int universe = artnetUniverse(dmx, u);
                        const bool found = std::find(node.outputs.begin(), node.outputs.end(), universe) != node.outputs.end();
                        wanted += (wanted.empty() ? "" : ", ") + std::to_string(universe) + (found ? " ok" : " ?");
                    }
                }
                if (!wanted.empty()) {
                    valueRow(tr("Your universes on this node"), wanted);
                }
            }
        }
        ImGui::TextDisabled("%s", tr("The reply format follows the Art-Net 4 specification and was only tried against a simulated node, not a real one."));
    }

    if (ui::section(tr("VRChat"))) {
        const NetProbeResult& result = probe.result();
        valueRow(tr("Address"), vrchat.host + ":" + std::to_string(vrchat.port));
        valueRow(tr("Kind"), targetKind(vrchat.host));
        ImGui::TextWrapped("%s", tr("VRChat receives OSC on port 9000 and sends its own values to port 9001 unless it was started with the --osc option."));

        ImGui::TextUnformatted(tr("Listen for what VRChat sends"));
        ImGui::SetNextItemWidth(ui::px(100.0f));
        ImGui::InputInt(tr("Port"), &tool.listenPort, 0, 0);
        tool.listenPort = std::clamp(tool.listenPort, 1, 65535);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ui::px(160.0f));
        ui::sliderInt(tr("Seconds"), &tool.listenSeconds, 5, 60);
        ImGui::Checkbox(tr("Also accept from other computers"), &tool.listenRemote);
        ImGui::BeginDisabled(probe.running());
        if (ImGui::Button(tr("Listen"))) {
            std::string error;
            tool.oscNote.clear();
            if (!probe.startVrchatListen(tool.listenPort, tool.listenRemote, static_cast<double>(tool.listenSeconds), error)) {
                tool.oscNote = error;
                tool.oscNoteGood = false;
            }
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!probe.running());
        if (ImGui::Button(tr("Stop"))) {
            probe.cancel();
        }
        ImGui::EndDisabled();
        if (result.kind == NetProbeKind::VrchatListen) {
            ImGui::TextUnformatted(trMessage(result.message).c_str());
            if (result.state == NetProbeState::Running) {
                ImGui::ProgressBar(static_cast<float>(result.elapsed / std::max(result.limit, 0.001)), ImVec2(ui::px(260.0f), 0.0f));
            }
            if (result.state != NetProbeState::Failed) {
                ImGui::TextDisabled("%llu %s, %llu %s, %llu %s", result.packets, tr("packets"), result.messages, tr("messages"), result.ignored, tr("ignored"));
                if (!result.avatar.empty()) {
                    valueRow(tr("Avatar"), result.avatar);
                }
                if (!vrchat.params.empty()) {
                    int found = 0;
                    for (const VrchatParam& param : vrchat.params) {
                        found += probe.seenAddress(vrchatAddress(param.name)) ? 1 : 0;
                    }
                    valueRow(tr("Your parameters seen"), std::to_string(found) + " / " + std::to_string(vrchat.params.size()));
                }
                ImGui::Checkbox(tr("Only my parameters"), &tool.onlyMine);
                if (ImGui::BeginTable("##toolSeen", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_ScrollY, ImVec2(0.0f, ui::px(180.0f)))) {
                    ImGui::TableSetupColumn(tr("Address"));
                    ImGui::TableSetupColumn(tr("Value"));
                    ImGui::TableSetupColumn(tr("Count"));
                    ImGui::TableSetupScrollFreeze(0, 1);
                    ImGui::TableHeadersRow();
                    for (const VrchatSeen& item : result.seen) {
                        if (tool.onlyMine) {
                            const bool mine = std::any_of(vrchat.params.begin(), vrchat.params.end(), [&item](const VrchatParam& param) { return vrchatAddress(param.name) == item.address; });
                            if (!mine) {
                                continue;
                            }
                        }
                        ImGui::TableNextRow();
                        ImGui::TableNextColumn();
                        ImGui::TextUnformatted(item.address.c_str());
                        ImGui::TableNextColumn();
                        ImGui::TextUnformatted(item.value.c_str());
                        ImGui::TableNextColumn();
                        ImGui::Text("%llu", item.count);
                    }
                    ImGui::EndTable();
                }
            }
        }
        if (!tool.oscNote.empty()) {
            coloredText(trMessage(tool.oscNote), tool.oscNoteGood ? kGood : kBad);
        }
        ImGui::TextDisabled("%s", tr("VRChat only reports values that changed, so a missing name does not prove that it was rejected. Only one program can listen on port 9001."));

        ImGui::Spacing();
        ImGui::TextUnformatted(tr("Send one test value"));
        ImGui::TextDisabled("%s", tr("Sends a single OSC message to the VRChat address above. A running VRChat output overwrites the value on its next update."));
        if (tool.testName[0] == '\0' && !vrchat.params.empty()) {
            utf::copyTo(tool.testName, vrchat.params.front().name);
        }
        ImGui::SetNextItemWidth(ui::px(220.0f));
        ImGui::InputText(tr("Parameter name"), tool.testName, sizeof(tool.testName));
        if (!vrchat.params.empty()) {
            ImGui::SameLine();
            if (ui::beginCombo("##toolTestPick", tr("Pick"))) {
                for (const VrchatParam& param : vrchat.params) {
                    if (ImGui::Selectable(param.name.c_str(), false)) {
                        utf::copyTo(tool.testName, param.name);
                    }
                }
                ImGui::EndCombo();
            }
        }
        ImGui::SetNextItemWidth(ui::px(220.0f));
        ui::sliderFloat(tr("Value"), &tool.testValue, 0.0f, 1.0f, "%.2f");
        ImGui::BeginDisabled(!validStageHost(vrchat.host) || !validVrchatName(tool.testName));
        if (ImGui::Button(tr("Send once"))) {
            std::string error;
            if (probe.sendOscTest(vrchat.host, vrchat.port, tool.testName, tool.testValue, error)) {
                tool.oscNote = "Test value sent";
                tool.oscNoteGood = true;
            } else {
                tool.oscNote = error;
                tool.oscNoteGood = false;
            }
        }
        ImGui::EndDisabled();
    }
}

void App::drawStageToolProfiles() {
    StageToolUi& tool = stageTool_;
    ImGui::TextWrapped("%s", tr("A profile keeps the channel rows, the strip layout and the VRChat parameters under a name. Applying a profile never switches Art-Net, the strip or VRChat on. If it carries addresses and they differ, the output concerned is switched off."));
    StageProfileSet set = tool.profiles.set();
    if (tool.profiles.damaged()) {
        coloredText(tr("The profile file could not be read. A copy was kept next to it."), kWarn);
    }

    if (ui::section(tr("Saved profiles"))) {
        if (set.profiles.empty()) {
            ImGui::TextDisabled("%s", tr("No profiles yet"));
        }
        if (tool.selected >= static_cast<int>(set.profiles.size())) {
            tool.selected = -1;
        }
        for (size_t i = 0; i < set.profiles.size(); ++i) {
            const StageProfile& profile = set.profiles[i];
            const std::string label = profile.name + "  (" + std::to_string(profile.dmx.lanes.size()) + " " + tr("channel rows") + ", " + std::to_string(profile.vrchat.params.size()) + " " + tr("parameters") + ")###profile" + std::to_string(i);
            if (ImGui::Selectable(label.c_str(), tool.selected == static_cast<int>(i))) {
                tool.selected = static_cast<int>(i);
                utf::copyTo(tool.profileName, profile.name);
                utf::copyTo(tool.profileNote, profile.note);
                tool.withTargets = profile.targets;
            }
        }
        ImGui::TextDisabled("%zu / %d", set.profiles.size(), kStageProfileMax);
    }

    if (ui::section(tr("Save and apply"))) {
        ImGui::SetNextItemWidth(ui::px(260.0f));
        ImGui::InputTextWithHint("##profileName", tr("Name"), tool.profileName, sizeof(tool.profileName));
        ImGui::SetNextItemWidth(ui::px(420.0f));
        ImGui::InputTextWithHint("##profileNote", tr("Your note"), tool.profileNote, sizeof(tool.profileNote));
        ImGui::Checkbox(tr("Keep addresses and ports in the profile"), &tool.withTargets);
        ImGui::SetItemTooltip("%s", tr("Off: applying a profile leaves your Art-Net and VRChat addresses alone."));

        const bool haveName = !cleanStageProfileName(tool.profileName).empty();
        ImGui::BeginDisabled(!haveName);
        if (ImGui::Button(tr("Save current settings as new profile"))) {
            const std::string name = cleanStageProfileName(tool.profileName);
            if (set.find(name) >= 0) {
                tool.profileMessage = tr("A profile with this name exists. Pick another name or use Update.");
                tool.profileMessageGood = false;
            } else if (set.profiles.size() >= static_cast<size_t>(kStageProfileMax)) {
                tool.profileMessage = tr("The list is full");
                tool.profileMessageGood = false;
            } else {
                addStageProfile(set, captureStageProfile(name, tool.profileNote, settings_.dmx, settings_.vrchat, tool.withTargets), false);
                tool.profiles.setSet(set);
                tool.selected = set.find(name);
                tool.profileMessage = tr("Profile saved");
                tool.profileMessageGood = true;
            }
        }
        ImGui::EndDisabled();

        const bool selected = tool.selected >= 0 && tool.selected < static_cast<int>(set.profiles.size());
        ImGui::BeginDisabled(!selected);
        ImGui::SameLine();
        if (ImGui::Button(tr("Update with current settings")) && selected) {
            const std::string oldName = set.profiles[static_cast<size_t>(tool.selected)].name;
            StageProfile profile = captureStageProfile(oldName, tool.profileNote, settings_.dmx, settings_.vrchat, tool.withTargets);
            set.profiles[static_cast<size_t>(tool.selected)] = profile;
            tool.profiles.setSet(set);
            tool.profileMessage = tr("Profile updated");
            tool.profileMessageGood = true;
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Apply")) && selected) {
            applyToolProfile(set.profiles[static_cast<size_t>(tool.selected)]);
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Rename")) && selected && haveName) {
            const std::string oldName = set.profiles[static_cast<size_t>(tool.selected)].name;
            if (renameStageProfile(set, oldName, tool.profileName)) {
                tool.profiles.setSet(set);
                tool.profileMessage = tr("Profile renamed");
                tool.profileMessageGood = true;
            } else {
                tool.profileMessage = tr("A profile with this name exists. Pick another name or use Update.");
                tool.profileMessageGood = false;
            }
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Duplicate")) && selected && set.profiles.size() < static_cast<size_t>(kStageProfileMax)) {
            StageProfile copy = set.profiles[static_cast<size_t>(tool.selected)];
            copy.name = uniqueStageProfileName(set, copy.name);
            addStageProfile(set, copy, false);
            tool.profiles.setSet(set);
            tool.selected = set.find(copy.name);
            tool.profileMessage = tr("Profile duplicated");
            tool.profileMessageGood = true;
        }
        ImGui::SameLine();
        if (ImGui::Button(tr("Delete")) && selected) {
            tool.confirmDelete = true;
            ImGui::OpenPopup("##profileDelete");
        }
        ImGui::EndDisabled();
        if (ImGui::BeginPopupModal("##profileDelete", &tool.confirmDelete, ImGuiWindowFlags_AlwaysAutoResize)) {
            const bool valid = tool.selected >= 0 && tool.selected < static_cast<int>(set.profiles.size());
            ImGui::TextWrapped("%s", tr("Delete this profile? This cannot be undone."));
            if (valid) {
                ImGui::TextUnformatted(set.profiles[static_cast<size_t>(tool.selected)].name.c_str());
            }
            if (ImGui::Button(tr("Delete")) && valid) {
                removeStageProfile(set, set.profiles[static_cast<size_t>(tool.selected)].name);
                tool.profiles.setSet(set);
                tool.selected = -1;
                tool.profileMessage = tr("Profile deleted");
                tool.profileMessageGood = true;
                tool.confirmDelete = false;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button(tr("Cancel"))) {
                tool.confirmDelete = false;
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        if (selected) {
            const StageProfile& profile = set.profiles[static_cast<size_t>(tool.selected)];
            if (ui::section(tr("Selected profile"))) {
                if (!profile.note.empty()) {
                    ImGui::TextWrapped("%s", profile.note.c_str());
                }
                valueRow(tr("Channel rows"), std::to_string(profile.dmx.lanes.size()) + " (" + tr("now") + " " + std::to_string(settings_.dmx.lanes.size()) + ")");
                valueRow(tr("VRChat parameters"), std::to_string(profile.vrchat.params.size()) + " (" + tr("now") + " " + std::to_string(settings_.vrchat.params.size()) + ")");
                valueRow(tr("Strip layout"), layoutName(profile.dmx.stripPadUniverses));
                valueRow(tr("Art-Net net, first universe"), std::to_string(profile.dmx.artnetNet) + ", " + std::to_string(profile.dmx.artnetFirstUniverse));
                valueRow(tr("Addresses"), profile.targets ? profile.dmx.artnetHost + ":" + std::to_string(profile.dmx.artnetPort) + ", " + profile.vrchat.host + ":" + std::to_string(profile.vrchat.port) : std::string(tr("not kept")));
            }
        }
    }

    if (ui::section(tr("Export and import"))) {
        const bool selected = tool.selected >= 0 && tool.selected < static_cast<int>(set.profiles.size());
        ImGui::TextDisabled("%s", tr("A profile file holds one profile. Importing adds it to the list under a free name and never applies it."));
        if (tool.path[0] == '\0') {
            const std::string defaultPath = (std::filesystem::path(userDataDir()) / "stage-profile.json").string();
            utf::copyTo(tool.path, defaultPath);
        }
        ImGui::SetNextItemWidth(ui::px(-230.0f));
        ImGui::InputTextWithHint("##profilePath", tr("File path"), tool.path, sizeof(tool.path));
        ImGui::SameLine();
        browseButton("profilePathBrowse", tool.path, sizeof(tool.path), platform::PickKind::OpenFile, "Profile", "*.*");
        ImGui::SameLine();
        ImGui::BeginDisabled(tool.path[0] == '\0' || !selected);
        if (ImGui::Button(tr("Export selected")) && selected) {
            std::string error;
            if (StageProfileStore::exportProfile(tool.path, set.profiles[static_cast<size_t>(tool.selected)], error)) {
                tool.profileMessage = tr("Profile exported");
                tool.profileMessageGood = true;
            } else {
                tool.profileMessage = trMessage(error);
                tool.profileMessageGood = false;
            }
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(tool.path[0] == '\0');
        if (ImGui::Button(tr("Import"))) {
            StageProfile profile;
            std::string error;
            if (!StageProfileStore::importProfile(tool.path, profile, error)) {
                tool.profileMessage = trMessage(error);
                tool.profileMessageGood = false;
            } else if (set.profiles.size() >= static_cast<size_t>(kStageProfileMax)) {
                tool.profileMessage = tr("The list is full");
                tool.profileMessageGood = false;
            } else {
                profile.name = uniqueStageProfileName(set, profile.name);
                addStageProfile(set, profile, false);
                tool.profiles.setSet(set);
                tool.selected = set.find(profile.name);
                tool.profileMessage = tr("Profile imported");
                tool.profileMessageGood = true;
            }
        }
        ImGui::EndDisabled();
        if (!tool.profileMessage.empty()) {
            coloredText(tool.profileMessage, tool.profileMessageGood ? kGood : kBad);
        }
    }
}

void App::drawStageToolWindow() {
    StageToolUi& tool = stageTool_;
    if (!stageToolOpen_) {
        closeStageTool();
        return;
    }
    ui::setNextWindowSize(ImVec2(980.0f, 780.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("VRChat stage toolkit")) + "###stageToolWindow";
    const double dt = std::min(static_cast<double>(ImGui::GetIO().DeltaTime), 0.25);
    const auto drawStart = std::chrono::steady_clock::now();
    if (!ui::beginTool(title.c_str(), &stageToolOpen_)) {
        ImGui::End();
        return;
    }
    if (!tool.active) {
        tool.active = true;
        if (!tool.profilesLoaded) {
            tool.profiles.load();
            tool.profilesLoaded = true;
        }
        tool.rateClock = 0.0;
        tool.lastArtnet = stage_.artnetPackets();
        tool.lastVrchat = stage_.vrchatPackets();
        tool.checksClock = 1.0e9;
    }
    tool.rateClock += dt;
    if (tool.rateClock >= 1.0) {
        tool.artnetRate = static_cast<float>(static_cast<double>(stage_.artnetPackets() - tool.lastArtnet) / tool.rateClock);
        tool.vrchatRate = static_cast<float>(static_cast<double>(stage_.vrchatPackets() - tool.lastVrchat) / tool.rateClock);
        tool.lastArtnet = stage_.artnetPackets();
        tool.lastVrchat = stage_.vrchatPackets();
        tool.rateClock = 0.0;
    }
    if (!tool.reportValid || !(tool.reportFor == settings_.dmx)) {
        tool.report = buildStageMapReport(settings_.dmx);
        tool.reportFor = settings_.dmx;
        tool.reportValid = true;
        tool.checksClock = 1.0e9;
    }
    tool.checksClock += dt;
    if (tool.checksClock >= 0.25) {
        StageCheckInput input;
        input.dmx = &settings_.dmx;
        input.vrchat = &settings_.vrchat;
        input.map = &tool.report;
        input.testRunning = stage_.test() != StageTest::Off;
        input.outputWidth = engine_.width();
        input.pixelConflicts = pixelDmxConflicts(pixels_.output().plan(), pixels_.output().config(), settings_.dmx);
        tool.checks = buildStageChecks(input);
        tool.checksClock = 0.0;
    }

    if (ImGui::BeginTabBar("##stageToolTabs")) {
        const auto flagsFor = [&tool](int index) { return tool.requestTab == index ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None; };
        if (ImGui::BeginTabItem(tr("Overview"), nullptr, flagsFor(0))) {
            drawStageToolOverview();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(tr("Strip"), nullptr, flagsFor(1))) {
            drawStageToolStrip();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(tr("Test patterns"), nullptr, flagsFor(2))) {
            drawStageToolPatterns();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(tr("Connection"), nullptr, flagsFor(3))) {
            drawStageToolConnection();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(tr("Profiles"), nullptr, flagsFor(4))) {
            drawStageToolProfiles();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    tool.requestTab = -1;
    ImGui::End();
    tool.drawMicros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - drawStart).count();
}

}
