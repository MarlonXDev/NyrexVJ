#include "app/app.hpp"

#include "app/color_tools.hpp"
#include "app/ui_common.hpp"
#include "core/background_value.hpp"
#include "core/cell_files.hpp"
#include "core/i18n.hpp"
#include "core/lineup_json.hpp"
#include "core/log.hpp"
#include "core/preset.hpp"
#include "core/recovery.hpp"
#include "core/show_schedule.hpp"
#include "core/text_search.hpp"
#include "core/utf.hpp"
#include "platform/platform.hpp"
#include "render/clip_library.hpp"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

namespace {

using ui::kOnAir;
const ImVec4 kReady(0.45f, 0.85f, 0.45f, 1.0f);
const ImVec4 kNotReady(1.0f, 0.65f, 0.2f, 1.0f);
constexpr double kHurrySeconds = 120.0;
constexpr double kPostponeSeconds = 300.0;
constexpr int kMostClipsShown = 200;
constexpr double kNamesSeconds = 2.0;

std::filesystem::path lineUpFolder() {
    return std::filesystem::path(userDataDir()) / "lineups";
}

std::string spanText(double seconds) {
    const long long whole = std::llround(std::fabs(seconds));
    char text[32];
    if (whole >= 3600) {
        std::snprintf(text, sizeof(text), "%lld:%02lld:%02lld", whole / 3600, whole / 60 % 60, whole % 60);
    } else {
        std::snprintf(text, sizeof(text), "%lld:%02lld", whole / 60, whole % 60);
    }
    return text;
}

std::string distanceText(int minutes) {
    const double offset = planOffsetSeconds(minutes, localDaySeconds());
    if (offset > 0.0) {
        return spanText(offset) + " " + tr("late");
    }
    char text[96];
    std::snprintf(text, sizeof(text), tr("in %s"), spanText(offset).c_str());
    return text;
}

ImVec4 distanceColor(int minutes) {
    const double offset = planOffsetSeconds(minutes, localDaySeconds());
    return offset > 0.0 ? kOnAir : offset > -kHurrySeconds ? kNotReady : ImGui::GetStyleColorVec4(ImGuiCol_Text);
}

void bigText(const std::string& text, float size, const ImVec4& color, float room) {
    const float base = ImGui::GetStyle().FontSizeBase;
    ImGui::PushFont(nullptr, base * size);
    const float wide = ImGui::CalcTextSize(text.c_str()).x;
    ImGui::PopFont();
    const float fitting = wide > room && wide > 1.0f ? std::max(size * room / wide, 1.1f) : size;
    ImGui::PushFont(nullptr, base * fitting);
    ImGui::PushStyleColor(ImGuiCol_Text, color);
    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImGui::PushClipRect(at, ImVec2(at.x + room, at.y + ImGui::GetTextLineHeight() * 1.2f), true);
    ImGui::TextUnformatted(text.c_str());
    ImGui::PopClipRect();
    ImGui::PopStyleColor();
    ImGui::PopFont();
}

bool bigButton(const char* label, bool strong, const ImVec2& size) {
    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.35f);
    const bool pressed = ui::accentButton(label, strong, size);
    ImGui::PopFont();
    return pressed;
}

const char* planModeLabel(PlanMode mode) {
    switch (mode) {
    case PlanMode::Ask:
        return tr("Ask me");
    case PlanMode::Auto:
        return tr("Start by itself");
    default:
        return tr("Do nothing");
    }
}

bool blocked(const std::vector<LineUpIssue>& issues) {
    return std::any_of(issues.begin(), issues.end(), [](const LineUpIssue& issue) { return lineUpIssueBlocks(issue.problem); });
}

std::string columnLabel(const Master& master, int column) {
    const std::string& name = master.columnNames[static_cast<size_t>(column)];
    return name.empty() ? std::string(tr("Column ")) + std::to_string(column + 1) : name;
}

enum class Written { Failed, Done, NameTaken };

struct LineUpFiles {
    BackgroundValue<std::vector<std::string>> names;
    BackgroundValue<Written> written;
    BackgroundValue<std::string> text;
    std::string writing;
    std::string content;
    std::string reading;
};

LineUpFiles& lineUpFiles() {
    static LineUpFiles files;
    return files;
}

bool writeLineUpFile(const std::string& name, const std::string& text, bool replace) {
    LineUpFiles& files = lineUpFiles();
    const std::filesystem::path file = lineUpFolder() / pathFromUtf8(name + kLineUpExtension);
    const bool begun = files.written.refresh(steadyNowSeconds(), 0.0, [file, text, replace]() {
        std::error_code ec;
        std::filesystem::create_directories(file.parent_path(), ec);
        if (!replace && std::filesystem::exists(file, ec)) {
            return Written::NameTaken;
        }
        return writeFileAtomic(file, text) ? Written::Done : Written::Failed;
    });
    if (begun) {
        files.writing = name;
        files.content = text;
    }
    return begun;
}

std::string readLineUpFile(const std::filesystem::path& file) {
    std::error_code ec;
    const auto size = std::filesystem::file_size(file, ec);
    if (ec || size > kLineUpFileMax) {
        return std::string();
    }
    std::ifstream in(file, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

int deckNamed(const Composition& comp, const std::string& name) {
    for (int d = 0; d < kDeckCount; ++d) {
        if ((comp.deckUsed[static_cast<size_t>(d)] || d == comp.activeDeck) && deckDisplayName(comp, d) == name) {
            return d;
        }
    }
    return -1;
}

const Master& masterOf(const Composition& comp, int deck) {
    return deck < 0 || deck == comp.activeDeck ? comp.master : std::as_const(comp.decks)[static_cast<size_t>(deck)].master;
}

void forgetRemovedDj(Composition& comp) {
    if (comp.lineup.indexOf(comp.lineupNow.playing) < 0) {
        comp.lineupNow = LineUpProgress{};
    }
}

std::string playsText(const LineUpEntry& entry, const Composition& comp) {
    std::string text = entry.deck < 0 ? std::string(tr("The deck on air stays")) : deckDisplayName(comp, entry.deck);
    if (entry.column >= 0) {
        text += ", " + columnLabel(masterOf(comp, entry.deck), entry.column);
    }
    return text;
}

}

bool App::drawPlanSettings(std::string& mode, const char* id) {
    bool changed = false;
    ImGui::PushID(id);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(tr("At the planned time"));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ui::px(150.0f));
    const PlanMode now = planModeFromName(mode);
    if (ui::beginCombo("##planMode", planModeLabel(now))) {
        for (const PlanMode choice : {PlanMode::Off, PlanMode::Ask, PlanMode::Auto}) {
            if (ImGui::Selectable(planModeLabel(choice), choice == now)) {
                mode = planModeName(choice);
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    if (now != PlanMode::Off) {
        const auto seconds = [&changed](const char* label, const char* tip, int& value, int low, int high) {
            const float field = ui::px(64.0f);
            ImGui::SameLine(0.0f, ui::px(14.0f));
            if (ImGui::GetContentRegionAvail().x < ImGui::CalcTextSize(label).x + ImGui::GetStyle().ItemSpacing.x + field) {
                ImGui::NewLine();
                ImGui::AlignTextToFramePadding();
            }
            ImGui::TextUnformatted(label);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(field);
            ImGui::PushID(label);
            ImGui::DragInt("##seconds", &value, 1.0f, low, high, "%d s", ImGuiSliderFlags_AlwaysClamp);
            changed = ImGui::IsItemDeactivatedAfterEdit() || changed;
            ImGui::PopID();
            if (tip != nullptr) {
                ImGui::SetItemTooltip("%s", tip);
            }
        };
        seconds(tr("Notice before"), nullptr, settings_.planWarnSeconds, static_cast<int>(kPlanMinWarnSeconds), static_cast<int>(kPlanMaxWarnSeconds));
        seconds(tr("Not later than"), tr("A start that is missed by more than this is left out."), settings_.planGraceSeconds, static_cast<int>(kPlanMinGraceSeconds), static_cast<int>(kPlanMaxGraceSeconds));
    }
    ImGui::PopID();
    if (changed) {
        saveSettings(settings_);
    }
    return changed;
}

void App::drawLineUpNow(float width) {
    const Composition& comp = engine_.comp;
    const LineUp& lineup = comp.lineup;
    const int playing = playingDj();
    const int next = upcomingDj();
    const double day = localDaySeconds();
    const bool wide = width > ui::px(600.0f);
    const float room = wide ? width * 0.5f - ui::px(12.0f) : width;
    const float top = ImGui::GetCursorPosY();

    ImGui::BeginGroup();
    ImGui::TextColored(kOnAir, "%s", tr("ON AIR"));
    bigText(playing >= 0 ? lineup.entries[static_cast<size_t>(playing)].name : std::string(tr("Nobody yet")), 2.6f, playing >= 0 ? ImGui::GetStyleColorVec4(ImGuiCol_Text) : ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled), room);
    if (playing >= 0 && comp.lineupNow.since > 0) {
        const double played = std::max(static_cast<double>(std::time(nullptr)) - static_cast<double>(comp.lineupNow.since), 0.0);
        bigText(std::string(tr("plays since")) + " " + spanText(played), 1.3f, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled), room);
    }
    ImGui::EndGroup();
    if (wide) {
        ImGui::SameLine(width * 0.5f + ui::px(12.0f));
    } else {
        ImGui::Spacing();
    }
    ImGui::BeginGroup();
    ImGui::TextColored(ui::kAccentHover, "%s", tr("NEXT"));
    if (!wide || room > ui::px(260.0f)) {
        char clock[16];
        const long long whole = static_cast<long long>(day);
        std::snprintf(clock, sizeof(clock), "%02lld:%02lld:%02lld", whole / 3600, whole / 60 % 60, whole % 60);
        const float clockWidth = ImGui::CalcTextSize(clock).x;
        ImGui::SameLine(0.0f, std::max(ui::px(12.0f), room - clockWidth - ImGui::GetItemRectSize().x));
        ImGui::TextDisabled("%s", clock);
    }
    if (next >= 0) {
        const LineUpEntry& entry = lineup.entries[static_cast<size_t>(next)];
        bigText(entry.name, 2.0f, ImGui::GetStyleColorVec4(ImGuiCol_Text), room);
        if (entry.minutes >= 0) {
            bigText(planTimeText(entry.minutes) + "   " + distanceText(entry.minutes), 1.7f, distanceColor(entry.minutes), room);
        } else {
            ImGui::TextDisabled("%s", tr("No planned time"));
        }
        const std::vector<LineUpIssue>& issues = lineUpIssues(next);
        if (!blocked(issues)) {
            bigText(tr("Ready"), 1.3f, kReady, room);
        } else {
            bigText(tr("Not ready"), 1.3f, kNotReady, room);
        }
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + room);
        for (const LineUpIssue& issue : issues) {
            ImGui::TextColored(lineUpIssueBlocks(issue.problem) ? kNotReady : ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled), "%s", lineUpIssueText(issue).c_str());
        }
        if (!entry.note.empty()) {
            ImGui::TextUnformatted(entry.note.c_str());
        }
        ImGui::PopTextWrapPos();
    } else {
        bigText(lineup.entries.empty() ? tr("The line-up is empty") : "-", 2.0f, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled), room);
    }
    ImGui::EndGroup();

    const float spacing = ImGui::GetStyle().ItemSpacing.y;
    const float reserved = wide ? ImGui::GetFontSize() * 8.0f + spacing * 5.0f : 0.0f;
    const float missing = top + reserved - ImGui::GetCursorPosY() - spacing;
    if (missing > 0.0f) {
        ImGui::Dummy(ImVec2(0.0f, missing));
    }
    ImGui::Spacing();
    const float height = ImGui::GetFrameHeight() * 2.0f;
    const float gap = ImGui::GetStyle().ItemSpacing.x;
    const bool canPrepare = next >= 0 && deckCanBeViewed(comp, lineup.entries[static_cast<size_t>(next)].deck);
    const float each = (width - gap * 2.0f) / 4.0f;
    ImGui::BeginDisabled(playing <= 0 || lineUpRun_.wanted != 0);
    if (bigButton(trId("Previous DJ", "lineUpPrevious"), false, ImVec2(each, height))) {
        previousDj();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!canPrepare);
    const bool preparing = canPrepare && engine_.preparedDeck() == lineup.entries[static_cast<size_t>(next)].deck;
    if (bigButton(preparing ? trId("Done", "lineUpPrepare") : trId("Prepare", "lineUpPrepare"), false, ImVec2(each, height))) {
        prepareDeckNumber(preparing ? -1 : lineup.entries[static_cast<size_t>(next)].deck);
    }
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("%s", tr("Opens a deck for editing while the deck on air plays on. Clicks then only choose what will start."));
    ImGui::SameLine();
    ImGui::BeginDisabled(next < 0 || lineUpRun_.wanted != 0);
    if (bigButton(lineUpRun_.wanted != 0 ? trId("Waiting", "lineUpNext") : trId("Next DJ", "lineUpNext"), true, ImVec2(width - (each + gap) * 2.0f, height))) {
        nextDj();
    }
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("%s  %s", tr("Changes the deck with its transition, the colors, the name, the logo and, if switched on, the recording file."), shortcuts::format(shortcuts_.get(shortcuts::Action::NextDj)).c_str());
}

void App::drawLineUpMenu() {
    LineUpWindow& view = lineUpWindow_;
    Composition& comp = engine_.comp;
    if (ImGui::MenuItem(tr("Copy"), nullptr, false, !comp.lineup.entries.empty())) {
        ImGui::SetClipboardText(lineUpAsText(comp.lineup).c_str());
        toast(tr("Copied"));
    }
    if (ImGui::BeginMenu(tr("Save"), !comp.lineup.entries.empty())) {
        if (ImGui::IsWindowAppearing()) {
            utf::copyTo(view.search, comp.lineup.title.empty() ? comp.name : comp.lineup.title);
        }
        ImGui::SetNextItemWidth(ui::px(220.0f));
        const bool enter = ImGui::InputText("##lineUpFile", view.search, sizeof(view.search), ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SameLine();
        ImGui::BeginDisabled(sanitizePresetName(view.search).empty());
        if (ImGui::Button(tr("Save")) || enter) {
            saveLineUpFile();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndDisabled();
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu(tr("Load"))) {
        LineUpFiles& files = lineUpFiles();
        files.names.refresh(steadyNowSeconds(), kNamesSeconds, []() { return cellfile::listSaved(lineUpFolder(), kLineUpExtension); });
        const std::vector<std::string> names = files.names.value();
        if (names.empty()) {
            ImGui::TextDisabled("%s", tr("Nothing saved yet"));
        }
        for (const std::string& name : names) {
            if (ImGui::MenuItem(name.c_str())) {
                loadLineUpFile(pathToUtf8(lineUpFolder() / pathFromUtf8(name + kLineUpExtension)));
            }
        }
        ImGui::EndMenu();
    }
    ImGui::Separator();
    if (ImGui::MenuItem(tr("Start again"), nullptr, false, comp.lineupNow.playing != 0)) {
        comp.lineupNow = LineUpProgress{};
        lineUpRun_.startsAt = -10.0;
    }
    ImGui::SetItemTooltip("%s", tr("Sets the line-up back to the start of the evening."));
    if (ImGui::MenuItem(tr("Clear"), nullptr, false, !comp.lineup.entries.empty())) {
        EditHistory::Transaction batch(history_, comp);
        comp.lineup.entries.clear();
    }
}

void App::saveLineUpFile() {
    const std::string name = sanitizePresetName(lineUpWindow_.search);
    if (name.empty()) {
        return;
    }
    const Composition& comp = engine_.comp;
    const std::string text = lineUpFileText(comp.lineup, [&comp](int deck) { return deck >= 0 && deck < kDeckCount ? deckDisplayName(comp, deck) : std::string(); });
    if (!writeLineUpFile(name, text, false)) {
        warn(tr("The file could not be saved"));
    }
}

void App::loadLineUpFile(const std::string& path) {
    const std::filesystem::path file = pathFromUtf8(path);
    LineUpFiles& files = lineUpFiles();
    if (files.text.refresh(steadyNowSeconds(), 0.0, [file]() { return readLineUpFile(file); })) {
        files.reading = utf::fromPath(file.stem());
    }
}

void App::drawLineUpList() {
    LineUpWindow& view = lineUpWindow_;
    Composition& comp = engine_.comp;
    LineUp& lineup = comp.lineup;
    ImGui::BeginDisabled(lineup.full());
    if (ImGui::Button(trId("Add a DJ", "lineUpAdd"))) {
        EditHistory::Transaction batch(history_, comp);
        forgetRemovedDj(comp);
        LineUpEntry entry;
        entry.name = "DJ " + std::to_string(lineup.entries.size() + 1);
        const int added = addLineUpEntry(lineup, entry);
        view.selected = added >= 0 ? lineup.entries[static_cast<size_t>(added)].id : view.selected;
    }
    ImGui::SameLine();
    if (ImGui::Button(trId("Paste a list...", "lineUpPaste"))) {
        const char* clip = ImGui::GetClipboardText();
        view.pasteText = clip != nullptr ? utf::cut(clip, kMaxLineUpText) : std::string();
        view.pasteRequested = true;
    }
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("%s", tr("One DJ in each line, for example 22:00 DJ Name. Times like 10 PM and the time stamps of Discord work too."));
    ImGui::SameLine();
    const int selected = lineup.indexOf(view.selected);
    ImGui::BeginDisabled(selected < 0 || lineup.full());
    if (ImGui::Button(trId("Duplicate", "lineUpDuplicate"))) {
        EditHistory::Transaction batch(history_, comp);
        forgetRemovedDj(comp);
        const int copy = duplicateLineUpEntry(lineup, selected);
        view.selected = copy >= 0 ? lineup.entries[static_cast<size_t>(copy)].id : view.selected;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(selected < 0 || selected == playingDj());
    if (ImGui::Button(trId("Remove", "lineUpRemove"))) {
        EditHistory::Transaction batch(history_, comp);
        removeLineUpEntry(lineup, selected);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button(trId("More", "lineUpMore"))) {
        ImGui::OpenPopup("##lineUpMenu");
    }
    if (ImGui::BeginPopup("##lineUpMenu")) {
        drawLineUpMenu();
        ImGui::EndPopup();
    }
    drawPlanSettings(settings_.lineUpMode, "lineUpPlan");

    if (lineup.entries.empty()) {
        ImGui::Spacing();
        ImGui::TextWrapped("%s", tr("Write down who plays tonight. Every DJ can have a start time, an own deck and start column, a logo, colors and a live source. Next DJ then changes everything at once."));
        return;
    }
    const float below = view.selected != 0 && lineup.indexOf(view.selected) >= 0 ? ui::px(250.0f) : 0.0f;
    const float height = std::max(ImGui::GetContentRegionAvail().y - below, ui::px(140.0f));
    if (!ImGui::BeginTable("##lineUp", 4, ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_NoSavedSettings, ImVec2(0.0f, height))) {
        return;
    }
    const float base = ImGui::GetStyle().FontSizeBase;
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn(tr("Time"), ImGuiTableColumnFlags_WidthFixed, ui::px(86.0f));
    ImGui::TableSetupColumn(tr("DJ"), ImGuiTableColumnFlags_WidthStretch, 1.1f);
    ImGui::TableSetupColumn(tr("Plays"), ImGuiTableColumnFlags_WidthStretch, 1.0f);
    ImGui::TableSetupColumn(tr("State"), ImGuiTableColumnFlags_WidthStretch, 0.9f);
    ImGui::TableHeadersRow();
    const int playing = playingDj();
    const int next = upcomingDj();
    int moveFrom = -1;
    int moveTo = -1;
    int removeAt = -1;
    int copyAt = -1;
    int startAt = -1;
    for (int i = 0; i < static_cast<int>(lineup.entries.size()); ++i) {
        const LineUpEntry& entry = lineup.entries[static_cast<size_t>(i)];
        ImGui::PushID(static_cast<int>(entry.id));
        ImGui::TableNextRow();
        if (i == playing) {
            ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, IM_COL32(150, 32, 28, 120));
        } else if (i == next) {
            ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, IM_COL32(150, 90, 20, 90));
        }
        ImGui::PushFont(nullptr, base * 1.2f);
        ImGui::TableSetColumnIndex(0);
        const std::string time = entry.minutes >= 0 ? planTimeText(entry.minutes) : std::string("--:--");
        if (ImGui::Selectable((time + "##row").c_str(), entry.id == view.selected, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap)) {
            view.selected = entry.id == view.selected ? 0 : entry.id;
        }
        if (ImGui::BeginDragDropSource()) {
            ImGui::SetDragDropPayload("NVJ_LINEUP", &i, sizeof(int));
            ImGui::TextUnformatted(entry.name.c_str());
            ImGui::EndDragDropSource();
        }
        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("NVJ_LINEUP")) {
                std::memcpy(&moveFrom, payload->Data, sizeof(int));
                moveTo = i;
            }
            ImGui::EndDragDropTarget();
        }
        if (ImGui::BeginPopupContextItem("##lineUpRow")) {
            ImGui::TextDisabled("%s", entry.name.c_str());
            ImGui::Separator();
            if (ImGui::MenuItem(tr("Start now"))) {
                startAt = i;
            }
            if (ImGui::MenuItem(tr("Prepare"), nullptr, false, deckCanBeViewed(comp, entry.deck))) {
                prepareDeckNumber(entry.deck);
            }
            ImGui::Separator();
            if (ImGui::MenuItem(tr("Move up"), nullptr, false, i > 0)) {
                moveFrom = i;
                moveTo = i - 1;
            }
            if (ImGui::MenuItem(tr("Move down"), nullptr, false, i + 1 < static_cast<int>(lineup.entries.size()))) {
                moveFrom = i;
                moveTo = i + 1;
            }
            if (ImGui::MenuItem(tr("Duplicate"), nullptr, false, !lineup.full())) {
                copyAt = i;
            }
            if (ImGui::MenuItem(tr("Remove"), nullptr, false, i != playing)) {
                removeAt = i;
            }
            ImGui::EndPopup();
        }
        ImGui::TableSetColumnIndex(1);
        if (entry.ownColors) {
            const ImVec2 at = ImGui::GetCursorScreenPos();
            const float side = ImGui::GetTextLineHeight();
            const auto swatch = [&](const std::array<float, 3>& rgb, float x) {
                ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(at.x + x, at.y + side * 0.15f), ImVec2(at.x + x + side * 0.4f, at.y + side * 0.85f), ImGui::ColorConvertFloat4ToU32(ImVec4(rgb[0], rgb[1], rgb[2], 1.0f)));
            };
            swatch(entry.colorA, 0.0f);
            swatch(entry.colorB, side * 0.45f);
            ImGui::Dummy(ImVec2(side, side));
            ImGui::SameLine();
        }
        ImGui::TextUnformatted(entry.name.c_str());
        ImGui::PopFont();
        ImGui::TableSetColumnIndex(2);
        ImGui::TextUnformatted(playsText(entry, comp).c_str());
        if (!entry.source.empty()) {
            ImGui::TextDisabled("%s", entry.source.c_str());
        }
        ImGui::TableSetColumnIndex(3);
        if (i == playing) {
            ImGui::TextColored(kOnAir, "%s", tr("ON AIR"));
        } else if (i < playing) {
            ImGui::TextDisabled("%s", tr("Done"));
        }
        const std::vector<LineUpIssue>& issues = lineUpIssues(i);
        if (i >= playing && blocked(issues)) {
            for (const LineUpIssue& issue : issues) {
                if (lineUpIssueBlocks(issue.problem)) {
                    ImGui::PushTextWrapPos(0.0f);
                    ImGui::TextColored(kNotReady, "%s", lineUpIssueText(issue).c_str());
                    ImGui::PopTextWrapPos();
                }
            }
        } else if (i > playing) {
            ImGui::TextColored(kReady, "%s", tr("Ready"));
        }
        ImGui::PopID();
    }
    ImGui::EndTable();
    if (moveFrom >= 0 && moveTo >= 0 && moveFrom != moveTo) {
        EditHistory::Transaction batch(history_, comp);
        moveLineUpEntry(lineup, moveFrom, moveTo);
    }
    if (copyAt >= 0) {
        EditHistory::Transaction batch(history_, comp);
        forgetRemovedDj(comp);
        duplicateLineUpEntry(lineup, copyAt);
    }
    if (removeAt >= 0) {
        EditHistory::Transaction batch(history_, comp);
        removeLineUpEntry(lineup, removeAt);
    }
    if (startAt >= 0) {
        startLineUpEntry(startAt);
    }
}

void App::drawLineUpEntry() {
    LineUpWindow& view = lineUpWindow_;
    Composition& comp = engine_.comp;
    const int index = comp.lineup.indexOf(view.selected);
    if (index < 0) {
        return;
    }
    LineUpEntry& entry = comp.lineup.entries[static_cast<size_t>(index)];
    const std::vector<ClipDef>& library = clipLibrary();
    ImGui::PushID(static_cast<int>(entry.id));
    ImGui::BeginChild("##lineUpEntry", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders);
    const bool wide = ImGui::GetContentRegionAvail().x > ui::px(600.0f);
    const float field = wide ? ImGui::GetContentRegionAvail().x * 0.5f - ui::px(120.0f) : ImGui::GetContentRegionAvail().x - ui::px(120.0f);
    const auto label = [](const char* text) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(text);
        ImGui::SameLine(ui::px(100.0f));
    };
    const auto labelRight = [&](const char* text) {
        if (!wide) {
            label(text);
            return;
        }
        const float half = ImGui::GetWindowWidth() * 0.5f;
        ImGui::SameLine(half + ui::px(6.0f));
        ImGui::TextUnformatted(text);
        ImGui::SameLine(half + ui::px(106.0f));
    };

    label(tr("Name"));
    char name[kMaxLineUpName + 1];
    utf::copyTo(name, entry.name);
    ImGui::SetNextItemWidth(field);
    if (ImGui::InputText("##name", name, sizeof(name))) {
        entry.name = name;
    }
    labelRight(tr("Time"));
    ImGui::SetNextItemWidth(ui::px(80.0f));
    if (view.timeFor != entry.id) {
        view.timeFor = entry.id;
        utf::copyTo(view.time, planTimeText(entry.minutes));
    }
    ImGui::InputTextWithHint("##time", "22:00", view.time, sizeof(view.time));
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        const int minutes = parsePlanTime(view.time);
        if (minutes >= 0 || view.time[0] == '\0') {
            entry.minutes = minutes;
            lineUpRun_.startsAt = -10.0;
        }
        view.timeFor = 0;
    } else if (!ImGui::IsItemActive() && planTimeText(entry.minutes) != view.time) {
        view.timeFor = 0;
    }

    label(tr("Deck"));
    ImGui::SetNextItemWidth(field);
    if (ui::beginCombo("##deck", entry.deck < 0 ? tr("The deck on air stays") : deckDisplayName(comp, entry.deck).c_str())) {
        if (ImGui::Selectable(tr("The deck on air stays"), entry.deck < 0)) {
            entry.deck = -1;
        }
        for (int d = 0; d < kDeckCount; ++d) {
            if (!comp.deckUsed[static_cast<size_t>(d)] && d != comp.activeDeck) {
                continue;
            }
            ImGui::PushID(d);
            if (ImGui::Selectable(deckDisplayName(comp, d).c_str(), entry.deck == d)) {
                entry.deck = d;
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    labelRight(tr("Column"));
    ImGui::SetNextItemWidth(field);
    const Master& master = masterOf(comp, entry.deck);
    if (ui::beginCombo("##column", entry.column < 0 ? tr("As the deck was left") : columnLabel(master, entry.column).c_str())) {
        if (ImGui::Selectable(tr("As the deck was left"), entry.column < 0)) {
            entry.column = -1;
        }
        for (int c = 0; c < comp.columnCount; ++c) {
            ImGui::PushID(c);
            if (ImGui::Selectable(columnLabel(master, c).c_str(), entry.column == c)) {
                entry.column = c;
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }

    const auto clipChoice = [&](const char* id, std::string& value, const auto& wanted) {
        ImGui::SetNextItemWidth(field);
        if (ui::beginCombo(id, value.empty() ? tr("None") : value.c_str())) {
            if (ImGui::IsWindowAppearing()) {
                view.search[0] = '\0';
                ImGui::SetKeyboardFocusHere();
            }
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::InputTextWithHint("##clipSearch", tr("Search"), view.search, sizeof(view.search));
            if (ImGui::Selectable(tr("None"), value.empty())) {
                value.clear();
            }
            const std::vector<std::string> words = textsearch::words(view.search);
            int shown = 0;
            for (size_t i = 0; i < library.size() && shown < kMostClipsShown; ++i) {
                if (!wanted(library[i]) || !textsearch::matchesAll(textsearch::Haystack(library[i].name), words)) {
                    continue;
                }
                ++shown;
                ImGui::PushID(static_cast<int>(i));
                if (ImGui::Selectable(library[i].name.c_str(), library[i].name == value)) {
                    value = library[i].name;
                }
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("NVJ_CLIP")) {
                const int clip = *static_cast<const int*>(payload->Data);
                if (clip >= 0 && static_cast<size_t>(clip) < library.size() && wanted(library[static_cast<size_t>(clip)])) {
                    value = library[static_cast<size_t>(clip)].name;
                }
            }
            ImGui::EndDragDropTarget();
        }
    };
    label(tr("Logo"));
    clipChoice("##logo", entry.logo, [](const ClipDef& def) { return def.isMedia() || def.isGenerator(); });
    ImGui::SetItemTooltip("%s", tr("The clip \"Logo of the DJ\" in the library shows this picture and changes with the line-up. Drop a picture from the library here."));
    labelRight(tr("Live source"));
    clipChoice("##source", entry.source, [](const ClipDef& def) { return def.isLive() || def.kind == ClipKind::SpoutSource; });
    ImGui::SetItemTooltip("%s", tr("The stream or camera of this DJ. The clip \"Live picture of the DJ\" shows it, and the window warns when it sends no picture."));

    label(tr("Colors"));
    ImGui::Checkbox("##ownColors", &entry.ownColors);
    ImGui::SetItemTooltip("%s", tr("Sets color A and color B of all layers when this DJ starts."));
    ImGui::SameLine();
    ImGui::BeginDisabled(!entry.ownColors);
    colortools::edit3("A##lineUpA", entry.colorA.data());
    ImGui::SameLine();
    colortools::edit3("B##lineUpB", entry.colorB.data());
    ImGui::EndDisabled();
    label(tr("Note"));
    char note[kMaxLineUpNote + 1];
    utf::copyTo(note, entry.note);
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::InputText("##note", note, sizeof(note))) {
        entry.note = note;
    }
    const std::vector<LineUpIssue>& issues = lineUpIssues(index);
    for (const LineUpIssue& issue : issues) {
        ImGui::TextColored(lineUpIssueBlocks(issue.problem) ? kNotReady : ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled), "%s", (lineUpIssueText(issue) + (issue.detail.empty() ? std::string() : ": " + issue.detail)).c_str());
    }
    ImGui::EndChild();
    ImGui::PopID();
}

void App::drawLineUpPaste() {
    LineUpWindow& view = lineUpWindow_;
    if (std::exchange(view.pasteRequested, false)) {
        ImGui::OpenPopup("###lineUpPasteList");
    }
    ImGui::SetNextWindowSize(ImVec2(ui::px(520.0f), 0.0f));
    if (!ImGui::BeginPopupModal((std::string(tr("Paste a list...")) + "###lineUpPasteList").c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }
    ImGui::TextWrapped("%s", tr("One DJ in each line, for example 22:00 DJ Name. Times like 10 PM and the time stamps of Discord work too."));
    std::string& text = view.pasteText;
    text.resize(std::max(text.size() + 4096, static_cast<size_t>(8192)), '\0');
    ImGui::InputTextMultiline("##lineUpText", text.data(), text.size(), ImVec2(-FLT_MIN, ui::px(180.0f)));
    text.resize(std::strlen(text.c_str()));
    const LineUpText found = parseLineUpText(text);
    ImGui::Text(tr("%zu DJs found"), found.entries.size());
    if (found.skipped > 0) {
        ImGui::SameLine();
        ImGui::TextDisabled(tr("%d lines without a name left out"), found.skipped);
    }
    ImGui::BeginChild("##lineUpFound", ImVec2(0.0f, ui::px(150.0f)), ImGuiChildFlags_Borders);
    for (const LineUpEntry& entry : found.entries) {
        ImGui::Text("%s  %s", entry.minutes >= 0 ? planTimeText(entry.minutes).c_str() : "--:--", entry.name.c_str());
    }
    ImGui::EndChild();
    Composition& comp = engine_.comp;
    const bool filled = !comp.lineup.entries.empty();
    if (filled) {
        ImGui::Checkbox(tr("Replace the list that is there"), &view.pasteReplaces);
    }
    ImGui::BeginDisabled(found.entries.empty());
    if (ImGui::Button(tr("Take over"), ImVec2(ui::px(130.0f), 0.0f))) {
        EditHistory::Transaction batch(history_, comp);
        forgetRemovedDj(comp);
        takeLineUpText(comp.lineup, found, filled && view.pasteReplaces);
        lineUpRun_.startsAt = -10.0;
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button(tr("Cancel")) || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void App::drawLineUpWindow() {
    LineUpWindow& view = lineUpWindow_;
    LineUpFiles& files = lineUpFiles();
    if (!files.writing.empty() && !files.written.busy()) {
        const std::string name = std::exchange(files.writing, std::string());
        const std::string text = std::exchange(files.content, std::string());
        const Written result = files.written.value();
        if (result == Written::Done) {
            toast(std::string(tr("Saved: ")) + name);
        } else if (result == Written::NameTaken) {
            ask({tr("A file with this name already exists"), name, tr("Overwrite"), [this, name, text]() {
                     if (!writeLineUpFile(name, text, true)) {
                         warn(tr("The file could not be saved"));
                     }
                 }, std::string()});
        } else {
            warn(tr("The file could not be saved"));
        }
    }
    if (!files.reading.empty() && !files.text.busy()) {
        const std::string name = std::exchange(files.reading, std::string());
        Composition& comp = engine_.comp;
        LineUp loaded;
        std::string error;
        if (lineUpFromFileText(files.text.value(), [&comp](const std::string& deck) { return deckNamed(comp, deck); }, kDeckCount, kColumnCount, loaded, error)) {
            EditHistory::Transaction batch(history_, comp);
            comp.lineup = std::move(loaded);
            comp.lineupNow = LineUpProgress{};
            lineUpRun_ = LineUpRun{};
            toast(std::string(tr("Loaded ")) + name);
        } else {
            warn(trMessage(error));
        }
    }
    if (!view.open) {
        return;
    }
    ui::setNextWindowSize(ImVec2(780.0f, 700.0f), ImGuiCond_FirstUseEver);
    if (std::exchange(view.focus, false)) {
        ImGui::SetNextWindowFocus();
    }
    const std::string title = std::string(tr("Line-up")) + "###lineUpWindow";
    if (!ui::beginTool(title.c_str(), &view.open)) {
        ImGui::End();
        return;
    }
    drawLineUpNow(ImGui::GetContentRegionAvail().x);
    ImGui::Spacing();
    ImGui::Separator();
    drawLineUpList();
    drawLineUpEntry();
    drawLineUpPaste();
    ImGui::End();
}

void App::drawPlanQuestion() {
    const Composition& comp = engine_.comp;
    struct Shown {
        PlanClock* clock = nullptr;
        std::string text;
        bool automatic = false;
    };
    Shown shown;
    const auto worth = [](const PlanNotice& notice, bool automatic) { return notice.step == PlanStep::Asking || (automatic && notice.step == PlanStep::Soon); };
    const bool autoLineUp = planModeFromName(settings_.lineUpMode) == PlanMode::Auto;
    const bool autoSchedule = planModeFromName(settings_.scheduleMode) == PlanMode::Auto;
    if (worth(lineUpRun_.plan.notice(), autoLineUp)) {
        const std::uint64_t key = lineUpRun_.plan.notice().key;
        const auto entry = std::find_if(comp.lineup.entries.begin(), comp.lineup.entries.end(), [key](const LineUpEntry& item) { return planKey(item.id, item.minutes) == key; });
        if (entry != comp.lineup.entries.end()) {
            shown = {&lineUpRun_.plan, planTimeText(entry->minutes) + "  " + entry->name, autoLineUp};
        }
    }
    if (shown.clock == nullptr && worth(scheduleRun_.plan.notice(), autoSchedule)) {
        const ScheduleRun& run = scheduleRun_;
        for (size_t i = 0; i < run.rows.size() && i < run.starts.size(); ++i) {
            const PlannedColumn& row = run.rows[i];
            if (run.starts[i].key == run.plan.notice().key) {
                shown = {&scheduleRun_.plan, planTimeText(row.minutes) + "  " + deckDisplayName(comp, row.deck) + ", " + columnLabel(masterOf(comp, row.deck), row.column), autoSchedule};
            }
        }
    }
    if (shown.clock == nullptr) {
        return;
    }
    const PlanNotice notice = shown.clock->notice();
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f, viewport->WorkPos.y + ui::px(40.0f)), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
    ImGui::SetNextWindowViewport(viewport->ID);
    ImGui::PushStyleColor(ImGuiCol_Border, notice.step == PlanStep::Asking ? kOnAir : ui::kAccent);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 2.0f);
    const bool visible = ImGui::Begin("###planQuestion", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoMove);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    if (visible) {
        ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
        const float room = ui::px(560.0f);
        bigText(shown.text, 1.8f, ImGui::GetStyleColorVec4(ImGuiCol_Text), room);
        if (notice.step == PlanStep::Asking) {
            bigText(tr("The planned time has come. Start now?"), 1.2f, kNotReady, room);
        } else {
            bigText(std::string(tr("Starts by itself in")) + " " + spanText(notice.secondsLeft), 1.2f, kNotReady, room);
        }
        const ImVec2 size(ui::px(150.0f), ImGui::GetFrameHeight() * 1.6f);
        const std::int64_t wall = static_cast<std::int64_t>(std::time(nullptr));
        if (ui::accentButton(trId("Start now", "planStart"), true, size)) {
            shown.clock->accept();
        }
        ImGui::SameLine();
        if (ImGui::Button(trId("In 5 minutes", "planLater"), size)) {
            shown.clock->postpone(kPostponeSeconds, wall);
        }
        ImGui::SameLine();
        if (ImGui::Button(trId("Leave it out", "planSkip"), size)) {
            shown.clock->skip(wall);
        }
    }
    ImGui::End();
}

}
