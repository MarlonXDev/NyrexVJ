#include "app/app.hpp"

#include "app/ui_common.hpp"
#include "app/ui_targets.hpp"
#include "core/log.hpp"
#include "core/timecode.hpp"
#include "platform/platform.hpp"
#include "render/clip_library.hpp"
#include "scene3d/scene_pack.hpp"

#include <imgui.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

namespace nvj {

namespace {

std::string stampNow() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char text[40];
    std::strftime(text, sizeof(text), "%Y-%m-%d %H-%M-%S", &local);
    return text;
}

std::string htmlEscape(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (const char c : text) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            default: out += c; break;
        }
    }
    return out;
}

std::string csvField(const std::string& text) {
    std::string out = "\"";
    for (const char c : text) {
        out += c == '"' ? std::string("\"\"") : std::string(1, c);
    }
    return out + "\"";
}

std::string safeFileStem(const std::string& name) {
    std::string out;
    for (const char c : name) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '_' || c == '.' || (static_cast<unsigned char>(c) >= 0x80);
        out += ok ? c : '_';
    }
    while (!out.empty() && (out.back() == ' ' || out.back() == '.')) {
        out.pop_back();
    }
    return out.empty() ? std::string("Show") : out.substr(0, 80);
}

std::string lowerText(const std::string& text) {
    std::string out = text;
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    return out;
}

float fitFont(float width, float height, size_t glyphs, float minimum, float maximum) {
    const float byWidth = width / (std::max(static_cast<float>(glyphs), 3.0f) * 0.62f);
    return std::clamp(std::min(byWidth, height * 0.8f), minimum, maximum);
}

}

std::string showOverviewHtml(const Composition& comp) {
    const std::vector<ClipDef>& library = clipLibrary();
    std::string html = "<!DOCTYPE html>\n<html><head><meta charset=\"utf-8\"><title>" + htmlEscape(comp.name) + "</title>\n";
    html += "<style>body{font-family:sans-serif;margin:24px;color:#111}table{border-collapse:collapse;margin-bottom:28px}td,th{border:1px solid #bbb;padding:4px 8px;font-size:13px;vertical-align:top}th{background:#eee;text-align:left}h2{margin-top:32px}</style></head><body>\n";
    html += "<h1>" + htmlEscape(comp.name) + "</h1>\n<p>" + std::to_string(static_cast<int>(std::lround(comp.bpm))) + " BPM</p>\n";
    for (int d = 0; d < kDeckCount; ++d) {
        if (!comp.deckUsed[static_cast<size_t>(d)]) {
            continue;
        }
        const DeckData deck = d == comp.activeDeck ? captureDeck(comp) : comp.decks[static_cast<size_t>(d)];
        int lastColumn = -1;
        for (const Layer& layer : deck.layers) {
            for (int c = 0; c < kColumnCount; ++c) {
                if (layer.cells[static_cast<size_t>(c)] >= 0) {
                    lastColumn = std::max(lastColumn, c);
                }
            }
        }
        html += "<h2>" + htmlEscape(deckDisplayName(comp, d)) + "</h2>\n";
        if (lastColumn < 0) {
            html += "<p>-</p>\n";
            continue;
        }
        html += "<table><tr><th></th>";
        for (int c = 0; c <= lastColumn; ++c) {
            const std::string& name = deck.master.columnNames[static_cast<size_t>(c)];
            html += "<th>" + std::to_string(c + 1) + (name.empty() ? std::string() : " " + htmlEscape(name)) + "</th>";
        }
        html += "</tr>\n";
        for (int l = kLayerCount - 1; l >= 0; --l) {
            const Layer& layer = deck.layers[static_cast<size_t>(l)];
            bool any = false;
            for (int c = 0; c <= lastColumn; ++c) {
                any = any || layer.cells[static_cast<size_t>(c)] >= 0;
            }
            if (!any) {
                continue;
            }
            html += "<tr><th>" + std::to_string(l + 1) + (layer.name.empty() ? std::string() : " " + htmlEscape(layer.name)) + "</th>";
            for (int c = 0; c <= lastColumn; ++c) {
                const int clip = layer.cells[static_cast<size_t>(c)];
                const std::string name = clip >= 0 && static_cast<size_t>(clip) < library.size() ? library[static_cast<size_t>(clip)].name : std::string();
                html += "<td>" + htmlEscape(name) + "</td>";
            }
            html += "</tr>\n";
        }
        html += "</table>\n";
    }
    if (!comp.notes.empty()) {
        html += "<h2>Notes</h2>\n<pre>" + htmlEscape(comp.notes) + "</pre>\n";
    }
    html += "</body></html>\n";
    return html;
}

std::string showOverviewCsv(const Composition& comp) {
    const std::vector<ClipDef>& library = clipLibrary();
    std::string csv = "deck,layer,layer name,column,column name,clip\n";
    for (int d = 0; d < kDeckCount; ++d) {
        if (!comp.deckUsed[static_cast<size_t>(d)]) {
            continue;
        }
        const DeckData deck = d == comp.activeDeck ? captureDeck(comp) : comp.decks[static_cast<size_t>(d)];
        for (int l = 0; l < kLayerCount; ++l) {
            const Layer& layer = deck.layers[static_cast<size_t>(l)];
            for (int c = 0; c < kColumnCount; ++c) {
                const int clip = layer.cells[static_cast<size_t>(c)];
                if (clip < 0 || static_cast<size_t>(clip) >= library.size()) {
                    continue;
                }
                csv += csvField(deckDisplayName(comp, d)) + "," + std::to_string(l + 1) + "," + csvField(layer.name) + "," + std::to_string(c + 1) + "," + csvField(deck.master.columnNames[static_cast<size_t>(c)]) + "," + csvField(library[static_cast<size_t>(clip)].name) + "\n";
            }
        }
    }
    return csv;
}

void App::exportShowOverview() {
    std::error_code ec;
    const std::filesystem::path folder = std::filesystem::path(userDataDir()) / "exports";
    std::filesystem::create_directories(folder, ec);
    const std::string stem = safeFileStem(engine_.comp.name) + " overview " + stampNow();
    const std::filesystem::path html = folder / pathFromUtf8(stem + ".html");
    const std::filesystem::path csv = folder / pathFromUtf8(stem + ".csv");
    bool ok = true;
    {
        std::ofstream out(html, std::ios::binary | std::ios::trunc);
        out << showOverviewHtml(engine_.comp);
        ok = ok && static_cast<bool>(out);
    }
    {
        std::ofstream out(csv, std::ios::binary | std::ios::trunc);
        out << showOverviewCsv(engine_.comp);
        ok = ok && static_cast<bool>(out);
    }
    if (!ok) {
        toast(tr("The show overview could not be saved"));
        return;
    }
    logLine("Show overview saved to " + html.string());
    toast(std::string(tr("Show overview saved: ")) + stem);
    platform::openFolder(folder.string());
}

void App::drawBigTimecodeWindow() {
    if (!bigTimecodeOpen_) {
        return;
    }
    ui::setNextWindowSize(ImVec2(520.0f, 200.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("Timecode")) + "###bigTimecodeWindow";
    if (!ui::beginTool(title.c_str(), &bigTimecodeOpen_)) {
        ImGui::End();
        return;
    }
    const bool active = sync_.timecodeActive();
    const std::string text = active ? formatTimecode(sync_.timecode()) : std::string("--:--:--:--");
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const float base = ImGui::GetStyle().FontSizeBase;
    ImGui::PushFont(nullptr, fitFont(avail.x, avail.y - ImGui::GetFrameHeightWithSpacing(), text.size(), base * 2.0f, base * 40.0f));
    ImGui::TextColored(active ? ui::kAccent : ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "%s", text.c_str());
    ImGui::PopFont();
    if (active) {
        const char* kind = sync_.timecodeSource() == TimecodeSource::Ltc ? "LTC" : sync_.timecodeSource() == TimecodeSource::Network ? tr("Network") : "MTC";
        ImGui::TextDisabled("%s", kind);
    } else {
        ImGui::TextDisabled("%s", tr("No timecode. Choose a source in the Sync window."));
    }
    ImGui::End();
}

void App::drawLevelMeterWindow() {
    if (!levelMeterOpen_) {
        return;
    }
    ui::setNextWindowSize(ImVec2(360.0f, 320.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("Level meter")) + "###levelMeterWindow";
    if (!ui::beginTool(title.c_str(), &levelMeterOpen_)) {
        ImGui::End();
        return;
    }
    const AudioFeatures& audio = engine_.audio();
    const float now = static_cast<float>(ImGui::GetTime());
    const std::array<float, 4> values = {audio.level, audio.bass, audio.mid, audio.high};
    const std::array<const char*, 4> names = {tr("Level"), tr("Bass"), tr("Mid"), tr("High")};
    for (size_t i = 0; i < values.size(); ++i) {
        const float v = std::clamp(values[i], 0.0f, 1.0f);
        if (v >= levelPeaks_[i] || now - levelPeakTimes_[i] > 1.5f) {
            levelPeaks_[i] = v;
            levelPeakTimes_[i] = now;
        }
    }
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const float labelHeight = ImGui::GetTextLineHeightWithSpacing();
    const float gap = ui::px(10.0f);
    const float barWidth = std::max((avail.x - gap * 3.0f) / 4.0f, 4.0f);
    const float barHeight = std::max(avail.y - labelHeight * 2.0f, 20.0f);
    for (size_t i = 0; i < values.size(); ++i) {
        const float x = origin.x + static_cast<float>(i) * (barWidth + gap);
        const ImVec2 top(x, origin.y);
        const ImVec2 bottom(x + barWidth, origin.y + barHeight);
        draw->AddRectFilled(top, bottom, IM_COL32(30, 30, 34, 255), ui::px(3.0f));
        const float v = std::clamp(values[i], 0.0f, 1.0f);
        const float y = bottom.y - barHeight * v;
        const ImU32 colour = v > 0.9f ? IM_COL32(240, 80, 60, 255) : (v > 0.7f ? IM_COL32(240, 190, 60, 255) : IM_COL32(80, 200, 120, 255));
        draw->AddRectFilled(ImVec2(x, y), bottom, colour, ui::px(3.0f));
        const float peakY = bottom.y - barHeight * levelPeaks_[i];
        draw->AddLine(ImVec2(x, peakY), ImVec2(x + barWidth, peakY), IM_COL32(255, 255, 255, 220), ui::px(2.0f));
        const ImVec2 size = ImGui::CalcTextSize(names[i]);
        draw->AddText(ImVec2(x + (barWidth - size.x) * 0.5f, bottom.y + ui::px(4.0f)), IM_COL32(200, 200, 200, 255), names[i]);
    }
    ImGui::Dummy(ImVec2(avail.x, barHeight + labelHeight));
    if (!audio.active) {
        ImGui::TextDisabled("%s", tr("No audio input is active"));
    }
    ImGui::End();
}

void App::drawUiLock() {
    if (uiLockSetupOpen_) {
        ImGui::OpenPopup("##uiLockSetup");
        uiLockSetupOpen_ = false;
        uiLockPinInput_[0] = '\0';
    }
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (ImGui::BeginPopupModal("##uiLockSetup", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar)) {
        ImGui::TextUnformatted(tr("Lock the interface"));
        ImGui::TextDisabled("%s", tr("Mouse and keyboard do nothing until the PIN is typed. The output, MIDI, OSC and the web interface keep running."));
        ImGui::SetNextItemWidth(ui::px(180.0f));
        if (ImGui::IsWindowAppearing()) {
            ImGui::SetKeyboardFocusHere();
        }
        const bool entered = ImGui::InputText("PIN##uiLockPin", uiLockPinInput_, sizeof(uiLockPinInput_), ImGuiInputTextFlags_Password | ImGuiInputTextFlags_CharsDecimal | ImGuiInputTextFlags_EnterReturnsTrue);
        const bool valid = std::strlen(uiLockPinInput_) >= 4;
        ImGui::BeginDisabled(!valid);
        if (ImGui::Button(tr("Lock")) || (entered && valid)) {
            uiLockPin_ = uiLockPinInput_;
            uiLocked_ = true;
            uiLockPinInput_[0] = '\0';
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button(tr("Cancel")) || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
            uiLockPinInput_[0] = '\0';
            ImGui::CloseCurrentPopup();
        }
        if (!valid) {
            ImGui::TextDisabled("%s", tr("At least 4 digits"));
        }
        ImGui::EndPopup();
    }
    if (!uiLocked_) {
        return;
    }
    if (!ImGui::IsPopupOpen("##uiLocked")) {
        ImGui::OpenPopup("##uiLocked");
        uiLockPinInput_[0] = '\0';
    }
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    if (ImGui::BeginPopupModal("##uiLocked", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove)) {
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.6f);
        ImGui::TextUnformatted(tr("NyrexVJ is locked"));
        ImGui::PopFont();
        ImGui::TextDisabled("%s", tr("Type the PIN to unlock"));
        ImGui::SetNextItemWidth(ui::px(180.0f));
        if (!ImGui::IsAnyItemActive()) {
            ImGui::SetKeyboardFocusHere();
        }
        const bool entered = ImGui::InputText("##uiUnlockPin", uiLockPinInput_, sizeof(uiLockPinInput_), ImGuiInputTextFlags_Password | ImGuiInputTextFlags_CharsDecimal | ImGuiInputTextFlags_EnterReturnsTrue);
        if ((entered || ImGui::Button(tr("Unlock"))) && uiLockPin_ == uiLockPinInput_) {
            uiLocked_ = false;
            uiLockPin_.clear();
            uiLockPinInput_[0] = '\0';
            ImGui::CloseCurrentPopup();
        } else if (entered) {
            uiLockPinInput_[0] = '\0';
            uiLockWrongAt_ = ImGui::GetTime();
        }
        if (uiLockWrongAt_ > 0.0 && ImGui::GetTime() - uiLockWrongAt_ < 2.0) {
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s", tr("Wrong PIN"));
        }
        ImGui::EndPopup();
    }
}

void App::drawCommandPalette() {
    ImGuiIO& io = ImGui::GetIO();
    if (!uiLocked_ && !io.WantTextInput && io.KeyCtrl && io.KeyShift && !io.KeyAlt && ImGui::IsKeyPressed(ImGuiKey_P, false)) {
        paletteRequest_ = true;
    }
    if (paletteRequest_) {
        paletteRequest_ = false;
        paletteQuery_[0] = '\0';
        paletteSelection_ = 0;
        ImGui::OpenPopup("##commandPalette");
    }
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f, viewport->WorkPos.y + viewport->WorkSize.y * 0.18f), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
    ImGui::SetNextWindowSize(ImVec2(std::min(ui::px(620.0f), viewport->WorkSize.x * 0.9f), 0.0f));
    if (!ImGui::BeginPopup("##commandPalette")) {
        return;
    }
    if (ImGui::IsWindowAppearing()) {
        ImGui::SetKeyboardFocusHere();
    }
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputTextWithHint("##paletteQuery", tr("Type to find a window or an action"), paletteQuery_, sizeof(paletteQuery_));
    struct Entry {
        std::string label;
        int target = -1;
        bool* window = nullptr;
    };
    std::vector<Entry> entries;
    const std::vector<std::pair<const char*, bool*>> windows = {
        {"Show notes", &notesOpen_}, {"Clip clock", &clipClockOpen_}, {"Dashboard", &dashboardOpen_}, {"Timecode", &bigTimecodeOpen_},
        {"Level meter", &levelMeterOpen_}, {"Undo steps", &undoStepsOpen_}, {"Pre-show check", &preShowOpen_},
    };
    for (const auto& [name, flag] : windows) {
        entries.push_back({std::string(tr("Window")) + ": " + tr(name), -1, flag});
    }
    const std::vector<ControlTarget>& targets = controlTargets();
    for (size_t i = 0; i < targets.size(); ++i) {
        if (targets[i].kind == ControlKind::Continuous || targets[i].layer == kSelectedLayerTarget) {
            continue;
        }
        entries.push_back({targetLabel(targets[i]), static_cast<int>(i), nullptr});
    }
    const std::string query = lowerText(paletteQuery_);
    std::vector<const Entry*> shown;
    for (const Entry& entry : entries) {
        if (query.empty() || lowerText(entry.label).find(query) != std::string::npos) {
            shown.push_back(&entry);
            if (shown.size() >= 40) {
                break;
            }
        }
    }
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) {
        paletteSelection_ = std::min(paletteSelection_ + 1, static_cast<int>(shown.size()) - 1);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) {
        paletteSelection_ = std::max(paletteSelection_ - 1, 0);
    }
    paletteSelection_ = std::clamp(paletteSelection_, 0, std::max(static_cast<int>(shown.size()) - 1, 0));
    const Entry* chosen = nullptr;
    if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) && !shown.empty()) {
        chosen = shown[static_cast<size_t>(paletteSelection_)];
    }
    ImGui::BeginChild("##paletteList", ImVec2(0.0f, ui::px(320.0f)), ImGuiChildFlags_None);
    for (size_t i = 0; i < shown.size(); ++i) {
        const bool selected = static_cast<int>(i) == paletteSelection_;
        if (ImGui::Selectable((shown[i]->label + "##palette" + std::to_string(i)).c_str(), selected)) {
            chosen = shown[i];
        }
        if (selected && (ImGui::IsKeyPressed(ImGuiKey_DownArrow) || ImGui::IsKeyPressed(ImGuiKey_UpArrow))) {
            ImGui::SetScrollHereY();
        }
    }
    if (shown.empty()) {
        ImGui::TextDisabled("%s", tr("Nothing found"));
    }
    ImGui::EndChild();
    if (chosen != nullptr) {
        if (chosen->window != nullptr) {
            *chosen->window = true;
        } else if (chosen->target >= 0) {
            const ControlTarget& target = targets[static_cast<size_t>(chosen->target)];
            if (target.kind == ControlKind::Toggle) {
                control_.router().toggle(chosen->target);
            } else {
                control_.fireTarget(target.id, 1.0f);
            }
        }
        ImGui::CloseCurrentPopup();
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void App::drawUndoStepsWindow() {
    if (!undoStepsOpen_) {
        return;
    }
    ui::setNextWindowSize(ImVec2(360.0f, 180.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("Undo steps")) + "###undoStepsWindow";
    if (!ui::beginTool(title.c_str(), &undoStepsOpen_)) {
        ImGui::End();
        return;
    }
    const int undo = static_cast<int>(history_.undoCount());
    const int redo = static_cast<int>(history_.redoCount());
    char line[96];
    std::snprintf(line, sizeof(line), tr("%d steps back, %d steps forward"), undo, redo);
    ImGui::TextUnformatted(line);
    ImGui::SetNextItemWidth(ui::px(200.0f));
    undoStepsWanted_ = std::clamp(undoStepsWanted_, -redo, undo);
    ImGui::SliderInt("##undoStepsWanted", &undoStepsWanted_, -redo, undo, undoStepsWanted_ >= 0 ? tr("%d back") : tr("%d forward"));
    ImGui::SameLine();
    ImGui::BeginDisabled(undoStepsWanted_ == 0);
    if (ImGui::Button(tr("Go"))) {
        for (int i = 0; i < undoStepsWanted_; ++i) {
            undoEdit();
        }
        for (int i = 0; i < -undoStepsWanted_; ++i) {
            redoEdit();
        }
        undoStepsWanted_ = 0;
    }
    ImGui::EndDisabled();
    ImGui::BeginDisabled(undo == 0);
    if (ImGui::Button(tr("Undo"))) {
        undoEdit();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(redo == 0);
    if (ImGui::Button(tr("Redo"))) {
        redoEdit();
    }
    ImGui::EndDisabled();
    ImGui::TextDisabled("%s", tr("Up to 64 steps are kept. Playing clips is not a step."));
    ImGui::End();
}

void App::drawPreShowCheckWindow() {
    if (!preShowOpen_) {
        return;
    }
    ui::setNextWindowSize(ImVec2(460.0f, 300.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("Pre-show check")) + "###preShowWindow";
    if (!ui::beginTool(title.c_str(), &preShowOpen_)) {
        ImGui::End();
        return;
    }
    const ImVec4 good(0.4f, 0.85f, 0.5f, 1.0f);
    const ImVec4 warn(1.0f, 0.7f, 0.25f, 1.0f);
    const auto row = [&](bool ok, const std::string& text) {
        ImGui::TextColored(ok ? good : warn, "%s", ok ? "OK" : "!");
        ImGui::SameLine(ui::px(36.0f));
        ImGui::TextWrapped("%s", text.c_str());
    };
    const size_t missing = missingClipCount();
    row(missing == 0, missing == 0 ? std::string(tr("All media files are there")) : std::string(tr("Missing media files: ")) + std::to_string(missing));
    const int outputs = outputs_.openCount();
    row(outputs > 0, outputs > 0 ? std::string(tr("Output windows open: ")) + std::to_string(outputs) : std::string(tr("No output window is open")));
    row(engine_.audio().active, engine_.audio().active ? std::string(tr("Audio input is active")) : std::string(tr("No audio input is active")));
    std::error_code ec;
    const std::filesystem::space_info space = std::filesystem::space(std::filesystem::path(userDataDir()), ec);
    if (!ec) {
        const double gigabytes = static_cast<double>(space.available) / (1024.0 * 1024.0 * 1024.0);
        char text[96];
        std::snprintf(text, sizeof(text), tr("Free disk space: %.1f GB"), gigabytes);
        row(gigabytes >= 5.0, text);
    }
    const float fps = ImGui::GetIO().Framerate;
    char frames[96];
    std::snprintf(frames, sizeof(frames), tr("Interface frame rate: %.0f fps"), static_cast<double>(fps));
    row(fps >= 50.0f, frames);
    row(!engine_.blackout, engine_.blackout ? std::string(tr("Bypass all is on, the output is black")) : std::string(tr("Bypass all is off")));
    if (sync_.timecodeActive()) {
        row(true, std::string(tr("Timecode: ")) + formatTimecode(sync_.timecode()));
    }
    ImGui::End();
}

void App::drawRound4Windows() {
    drawBigTimecodeWindow();
    drawLevelMeterWindow();
    drawUndoStepsWindow();
    drawPreShowCheckWindow();
    drawCommandPalette();
    drawUiLock();
}

void App::drawRound4MenuItems() {
    if (ImGui::MenuItem(tr("Timecode..."), nullptr, bigTimecodeOpen_)) {
        bigTimecodeOpen_ = !bigTimecodeOpen_;
    }
    if (ImGui::MenuItem(tr("Level meter..."), nullptr, levelMeterOpen_)) {
        levelMeterOpen_ = !levelMeterOpen_;
    }
    if (ImGui::MenuItem(tr("Undo steps..."), nullptr, undoStepsOpen_)) {
        undoStepsOpen_ = !undoStepsOpen_;
    }
    if (ImGui::MenuItem(tr("Pre-show check..."), nullptr, preShowOpen_)) {
        preShowOpen_ = !preShowOpen_;
    }
    if (ImGui::MenuItem(tr("Find an action..."), "Ctrl+Shift+P")) {
        paletteRequest_ = true;
    }
    if (ImGui::MenuItem(tr("Lock the interface..."))) {
        uiLockSetupOpen_ = true;
    }
    if (ImGui::MenuItem(tr("Export a show overview"))) {
        exportShowOverview();
    }
}

}
