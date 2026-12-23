#include "app/app.hpp"

#include "app/ui_common.hpp"
#include "app/ui_targets.hpp"
#include "core/crash_handler.hpp"
#include "core/log.hpp"
#include "core/qr_code.hpp"
#include "core/show_schedule.hpp"
#include "core/timecode.hpp"
#include "core/utf.hpp"
#include "platform/platform.hpp"
#include "render/clip_library.hpp"
#include "scene3d/scene_pack.hpp"

#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <stb_image_write.h>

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
    return out.empty() ? std::string("Show") : utf::cut(out, 80);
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
        const DeckData deck = storedDeck(comp, d);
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
        const DeckData deck = storedDeck(comp, d);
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
        {"Level meter", &levelMeterOpen_}, {"Undo steps", &undoStepsOpen_}, {"Pre-show check", &preShowOpen_}, {"Find a clip in all decks", &findInDecksOpen_}, {"Show schedule", &scheduleOpen_}, {"Scopes", &scopesOpen_}, {"Multiview", &multiviewOpen_}, {"Draw on the output", &liveDrawOpen_}, {"Make a QR code", &qrOpen_},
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
    const PathFact disk = PathFacts::instance().look(std::filesystem::path(userDataDir()));
    if (disk.spaceKnown) {
        const double gigabytes = static_cast<double>(disk.freeBytes) / (1024.0 * 1024.0 * 1024.0);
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

void App::armCrashRestart() {
    const bool allowed = settings_.autoRestart && restartCount_ < 5;
    setCrashRestart(platform::currentExePath(), settings_.autoRestartDelay, restartCount_ + 1, allowed);
    if (settings_.autoRestart && restartCount_ >= 5) {
        logLine("Automatic restart after a crash is paused: the program crashed 5 times in a row");
    }
}

void App::trackRecentClips() {
    const std::vector<ClipDef>& library = clipLibrary();
    for (int l = 0; l < kLayerCount; ++l) {
        const Layer& layer = engine_.comp.layers[static_cast<size_t>(l)];
        const int column = layer.activeColumn;
        const int clip = column >= 0 && column < kColumnCount ? layer.cells[static_cast<size_t>(column)] : -1;
        if (clip == recentSeen_[static_cast<size_t>(l)]) {
            continue;
        }
        recentSeen_[static_cast<size_t>(l)] = clip;
        if (clip < 0 || static_cast<size_t>(clip) >= library.size()) {
            continue;
        }
        const std::string& name = library[static_cast<size_t>(clip)].name;
        const auto found = std::find(recentClips_.begin(), recentClips_.end(), name);
        if (found != recentClips_.end()) {
            recentClips_.erase(found);
        }
        recentClips_.push_front(name);
        while (recentClips_.size() > 32) {
            recentClips_.pop_back();
        }
    }
}

void App::drawFindInDecksWindow() {
    if (!findInDecksOpen_) {
        return;
    }
    ui::setNextWindowSize(ImVec2(460.0f, 380.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("Find a clip in all decks")) + "###findInDecksWindow";
    if (!ui::beginTool(title.c_str(), &findInDecksOpen_)) {
        ImGui::End();
        return;
    }
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::IsWindowAppearing()) {
        ImGui::SetKeyboardFocusHere();
    }
    ImGui::InputTextWithHint("##findInDecks", tr("Part of the clip name"), findInDecksQuery_, sizeof(findInDecksQuery_));
    const std::string query = lowerText(findInDecksQuery_);
    const std::vector<ClipDef>& library = clipLibrary();
    Composition& comp = engine_.comp;
    int found = 0;
    const bool elsewhere = findInDecksPick_.deck >= 0 && findInDecksPick_.deck != comp.activeDeck && comp.deckUsed[static_cast<size_t>(findInDecksPick_.deck)];
    ImGui::BeginDisabled(!elsewhere);
    const std::string goLabel = (elsewhere ? std::string(tr("Switch live to deck")) + ": " + deckDisplayName(comp, findInDecksPick_.deck) : std::string(tr("Switch live to deck"))) + "###findInDecksGo";
    if (ImGui::Button(goLabel.c_str())) {
        switchDeckTo(findInDecksPick_.deck);
        selectedLayer_ = findInDecksPick_.layer;
        selectedColumn_ = findInDecksPick_.column;
        cellSelection_.set(findInDecksPick_.layer, findInDecksPick_.column);
    }
    ImGui::EndDisabled();
    ImGui::BeginChild("##findInDecksList", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
    if (!query.empty()) {
        for (int d = 0; d < kDeckCount && found < 200; ++d) {
            if (!comp.deckUsed[static_cast<size_t>(d)]) {
                continue;
            }
            const DeckData deck = storedDeck(comp, d);
            for (int l = 0; l < kLayerCount && found < 200; ++l) {
                const Layer& layer = deck.layers[static_cast<size_t>(l)];
                for (int c = 0; c < kColumnCount && found < 200; ++c) {
                    const int clip = layer.cells[static_cast<size_t>(c)];
                    if (clip < 0 || static_cast<size_t>(clip) >= library.size()) {
                        continue;
                    }
                    const std::string& name = library[static_cast<size_t>(clip)].name;
                    if (lowerText(name).find(query) == std::string::npos) {
                        continue;
                    }
                    ++found;
                    const std::string label = deckDisplayName(comp, d) + " / " + tr("Layer ") + std::to_string(l + 1) + " / " + tr("Column") + " " + std::to_string(c + 1) + ":  " + name + "##found" + std::to_string(d) + "_" + std::to_string(l) + "_" + std::to_string(c);
                    const bool picked = findInDecksPick_.deck == d && findInDecksPick_.layer == l && findInDecksPick_.column == c;
                    if (ImGui::Selectable(label.c_str(), picked)) {
                        findInDecksPick_ = {d, l, c};
                        if (d == comp.activeDeck) {
                            selectedLayer_ = l;
                            selectedColumn_ = c;
                            cellSelection_.set(l, c);
                        }
                    }
                }
            }
        }
        if (found == 0) {
            ImGui::TextDisabled("%s", tr("Nothing found"));
        }
    } else {
        ImGui::TextDisabled("%s", tr("Searches the clips of every deck. A click on a result selects it. The picture only changes with the button above."));
    }
    ImGui::EndChild();
    ImGui::End();
}

void App::pollGamepads() {
    if (!settings_.gamepadInput) {
        gamepadStatus_.clear();
        return;
    }
    std::string status;
    for (int pad = 0; pad < 4; ++pad) {
        const int jid = GLFW_JOYSTICK_1 + pad;
        std::array<int, 24>& last = gamepadLast_[static_cast<size_t>(pad)];
        if (!glfwJoystickPresent(jid)) {
            last.fill(-1);
            continue;
        }
        const char* name = glfwJoystickIsGamepad(jid) ? glfwGetGamepadName(jid) : glfwGetJoystickName(jid);
        status += (status.empty() ? "" : ", ") + std::to_string(pad + 1) + ": " + (name ? name : "?");
        std::array<int, 15> buttons{};
        std::array<float, 6> axes{};
        GLFWgamepadstate state{};
        if (glfwJoystickIsGamepad(jid) && glfwGetGamepadState(jid, &state)) {
            for (int b = 0; b < 15; ++b) {
                buttons[static_cast<size_t>(b)] = state.buttons[b] == GLFW_PRESS ? 1 : 0;
            }
            for (int a = 0; a < 6; ++a) {
                axes[static_cast<size_t>(a)] = state.axes[a];
            }
        } else {
            int buttonCount = 0;
            int axisCount = 0;
            const unsigned char* rawButtons = glfwGetJoystickButtons(jid, &buttonCount);
            const float* rawAxes = glfwGetJoystickAxes(jid, &axisCount);
            for (int b = 0; b < std::min(buttonCount, 15); ++b) {
                buttons[static_cast<size_t>(b)] = rawButtons[b] == GLFW_PRESS ? 1 : 0;
            }
            for (int a = 0; a < std::min(axisCount, 6); ++a) {
                axes[static_cast<size_t>(a)] = rawAxes[a];
            }
        }
        for (int b = 0; b < 15; ++b) {
            const int value = buttons[static_cast<size_t>(b)];
            int& before = last[static_cast<size_t>(b)];
            if (before >= 0 && value != before) {
                MidiMessage message;
                message.status = value ? 0x9F : 0x8F;
                message.data1 = pad * 16 + b;
                message.data2 = value ? 127 : 0;
                message.time = midiNow();
                control_.injectMidi(message);
            }
            before = value;
        }
        for (int a = 0; a < 6; ++a) {
            const float raw = std::clamp(axes[static_cast<size_t>(a)], -1.0f, 1.0f);
            const int value = static_cast<int>(std::lround((raw * 0.5f + 0.5f) * 127.0f));
            int& before = last[static_cast<size_t>(15 + a)];
            if (before >= 0 && std::abs(value - before) >= 2) {
                MidiMessage message;
                message.status = 0xBF;
                message.data1 = pad * 8 + a;
                message.data2 = std::clamp(value, 0, 127);
                message.time = midiNow();
                control_.injectMidi(message);
                before = value;
            } else if (before < 0) {
                before = value;
            }
        }
    }
    gamepadStatus_ = status;
}

void App::serviceTwitch() {
    twitch_.configure(settings_.twitchEnabled, settings_.twitchChannel);
    std::vector<TwitchLine> lines;
    twitch_.take(lines);
    const double now = steadyNowSeconds();
    for (const TwitchLine& line : lines) {
        const std::string command = twitchChatCommand(line.text);
        if (command.empty()) {
            continue;
        }
        for (const ChatCommand& mapping : settings_.twitchCommands) {
            if (normalizeTwitchCommand(mapping.command) != command) {
                continue;
            }
            const auto last = twitchLast_.find(command);
            if (last != twitchLast_.end() && now - last->second < static_cast<double>(settings_.twitchCooldown)) {
                continue;
            }
            const int target = controlTargetIndex(mapping.target);
            if (target < 0) {
                continue;
            }
            twitchLast_[command] = now;
            const ControlTarget& info = controlTargets()[static_cast<size_t>(target)];
            if (info.kind == ControlKind::Toggle) {
                control_.router().toggle(target);
            } else {
                control_.fireTarget(mapping.target, 1.0f);
            }
            twitchRecent_.insert(twitchRecent_.begin(), line.user + ": !" + command);
            if (twitchRecent_.size() > 6) {
                twitchRecent_.pop_back();
            }
        }
    }
}

void App::drawTwitchSection() {
    bool changed = false;
    changed |= ImGui::Checkbox(tr("Let the chat trigger actions"), &settings_.twitchEnabled);
    char channel[32];
    utf::copyTo(channel, settings_.twitchChannel);
    ImGui::SetNextItemWidth(ui::px(200.0f));
    if (ImGui::InputTextWithHint(tr("Channel"), tr("your channel name"), channel, sizeof(channel))) {
        settings_.twitchChannel = channel;
        changed = true;
    }
    ImGui::SetNextItemWidth(ui::px(200.0f));
    changed |= ImGui::SliderFloat(tr("Wait between two uses"), &settings_.twitchCooldown, 0.0f, 120.0f, tr("%.0f s"));
    ImGui::TextWrapped("%s", tr("NyrexVJ reads the chat without logging in and sends nothing. A message that starts with one of the commands below runs its action. Only controls that trigger or switch something can be used."));
    ImGui::TextDisabled("%s", twitch_.status().c_str());
    int remove = -1;
    for (int i = 0; i < static_cast<int>(settings_.twitchCommands.size()); ++i) {
        ChatCommand& mapping = settings_.twitchCommands[static_cast<size_t>(i)];
        ImGui::PushID(i);
        char text[40];
        utf::copyTo(text, mapping.command);
        ImGui::SetNextItemWidth(ui::px(120.0f));
        if (ImGui::InputTextWithHint("##twitchCommand", "!strobe", text, sizeof(text))) {
            mapping.command = normalizeTwitchCommand(text);
            changed = true;
        }
        ImGui::SameLine();
        const std::string shown = mapping.target.empty() ? std::string(tr("Choose...")) : targetLabelById(mapping.target);
        if (ImGui::Button((shown + "##twitchTarget").c_str())) {
            twitchPickRow_ = i;
            twitchPickFilter_[0] = '\0';
            ImGui::OpenPopup("##twitchPick");
        }
        if (ImGui::BeginPopup("##twitchPick")) {
            ImGui::SetNextItemWidth(ui::px(260.0f));
            if (ImGui::IsWindowAppearing()) {
                ImGui::SetKeyboardFocusHere();
            }
            ImGui::InputTextWithHint("##twitchPickFilter", tr("Search"), twitchPickFilter_, sizeof(twitchPickFilter_));
            const std::string query = lowerText(twitchPickFilter_);
            ImGui::BeginChild("##twitchPickList", ImVec2(ui::px(360.0f), ui::px(260.0f)));
            const std::vector<ControlTarget>& targets = controlTargets();
            int shownCount = 0;
            for (const ControlTarget& target : targets) {
                if (target.kind == ControlKind::Continuous || target.layer == kSelectedLayerTarget) {
                    continue;
                }
                const std::string label = targetLabel(target);
                if (!query.empty() && lowerText(label).find(query) == std::string::npos) {
                    continue;
                }
                if (++shownCount > 300) {
                    break;
                }
                if (ImGui::Selectable((label + "##" + target.id).c_str()) && twitchPickRow_ >= 0 && twitchPickRow_ < static_cast<int>(settings_.twitchCommands.size())) {
                    settings_.twitchCommands[static_cast<size_t>(twitchPickRow_)].target = target.id;
                    changed = true;
                    ImGui::CloseCurrentPopup();
                }
            }
            ImGui::EndChild();
            ImGui::EndPopup();
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("X")) {
            remove = i;
        }
        ImGui::PopID();
    }
    if (remove >= 0) {
        settings_.twitchCommands.erase(settings_.twitchCommands.begin() + remove);
        changed = true;
    }
    ImGui::BeginDisabled(settings_.twitchCommands.size() >= kMaxTwitchCommands);
    if (ImGui::SmallButton(tr("Add a command"))) {
        settings_.twitchCommands.push_back({});
        changed = true;
    }
    ImGui::EndDisabled();
    for (const std::string& recent : twitchRecent_) {
        ImGui::TextDisabled("%s", recent.c_str());
    }
    if (changed) {
        saveSettings(settings_);
    }
}

namespace {

double localDaySeconds() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    return local.tm_hour * 3600.0 + local.tm_min * 60.0 + local.tm_sec;
}

std::string clockText(double daySeconds) {
    const long long whole = static_cast<long long>(daySeconds) % 86400;
    char out[16];
    std::snprintf(out, sizeof(out), "%02lld:%02lld:%02lld", whole / 3600, whole / 60 % 60, whole % 60);
    return out;
}

std::string differenceText(double seconds) {
    const long long whole = std::llround(std::fabs(seconds));
    if (whole < 30) {
        return tr("on time");
    }
    char amount[32];
    if (whole >= 3600) {
        std::snprintf(amount, sizeof(amount), "%lld:%02lld h", whole / 3600, whole / 60 % 60);
    } else {
        std::snprintf(amount, sizeof(amount), "%lld:%02lld min", whole / 60, whole % 60);
    }
    return std::string(amount) + " " + (seconds > 0.0 ? tr("late") : tr("early"));
}

}

void App::serviceSchedule() {
    const Composition& comp = engine_.comp;
    if (scheduleStart_.deck >= 0 && ImGui::GetTime() > scheduleStartUntil_) {
        scheduleStart_.deck = -1;
    }
    if (scheduleStart_.deck == comp.activeDeck) {
        scheduleStart_.deck = -1;
        engine_.requestTriggerColumn(scheduleStart_.column);
    }
    int playing = -1;
    for (const Layer& layer : comp.layers) {
        if (layer.activeColumn >= 0 && layer.activeColumn < kColumnCount) {
            playing = layer.activeColumn;
            break;
        }
    }
    if (playing != scheduleLastColumn_ || comp.activeDeck != scheduleLastDeck_) {
        if (playing >= 0 && comp.master.columnPlan[static_cast<size_t>(playing)] != 0) {
            scheduleStarted_[static_cast<size_t>(comp.activeDeck)][static_cast<size_t>(playing)] = localDaySeconds();
        }
        scheduleLastColumn_ = playing;
        scheduleLastDeck_ = comp.activeDeck;
    }
}

void App::drawScheduleWindow() {
    if (!scheduleOpen_) {
        return;
    }
    ui::setNextWindowSize(ImVec2(520.0f, 360.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("Show schedule")) + "###showScheduleWindow";
    if (!ui::beginTool(title.c_str(), &scheduleOpen_)) {
        ImGui::End();
        return;
    }
    const Composition& comp = engine_.comp;
    const std::vector<PlannedColumn> plan = plannedColumns(comp);
    const bool severalDecks = std::any_of(plan.begin(), plan.end(), [&comp](const PlannedColumn& row) { return row.deck != comp.activeDeck; });
    const auto masterOf = [&comp](int deck) -> const Master& { return deck == comp.activeDeck ? comp.master : std::as_const(comp.decks)[static_cast<size_t>(deck)].master; };
    const double now = localDaySeconds();
    const float base = ImGui::GetStyle().FontSizeBase;
    ImGui::PushFont(nullptr, base * 2.2f);
    ImGui::TextUnformatted(clockText(now).c_str());
    ImGui::PopFont();
    const auto columnLabel = [&](int deck, int c) {
        const std::string& name = masterOf(deck).columnNames[static_cast<size_t>(c)];
        const std::string column = name.empty() ? std::string(tr("Column ")) + std::to_string(c + 1) : name;
        return severalDecks ? deckDisplayName(comp, deck) + " / " + column : column;
    };
    if (plan.empty()) {
        ImGui::TextWrapped("%s", tr("No column has a planned time yet. Right click a column header and type a time like 21:30."));
        ImGui::End();
        return;
    }
    const std::array<double, kColumnCount>& startedHere = scheduleStarted_[static_cast<size_t>(comp.activeDeck)];
    if (scheduleLastColumn_ >= 0 && comp.master.columnPlan[static_cast<size_t>(scheduleLastColumn_)] != 0 && startedHere[static_cast<size_t>(scheduleLastColumn_)] >= 0.0) {
        const int planned = static_cast<int>(comp.master.columnPlan[static_cast<size_t>(scheduleLastColumn_)]) - 1;
        const double offset = planOffsetSeconds(planned, startedHere[static_cast<size_t>(scheduleLastColumn_)]);
        const ImVec4 colour = std::fabs(offset) < 30.0 ? ui::kAccent : offset > 0.0 ? ImVec4(1.0f, 0.55f, 0.3f, 1.0f) : ImVec4(0.5f, 0.8f, 1.0f, 1.0f);
        ImGui::TextColored(colour, "%s: %s", columnLabel(comp.activeDeck, scheduleLastColumn_).c_str(), differenceText(offset).c_str());
    }
    const int next = nextPlannedIndex(plan, now);
    if (next >= 0) {
        const double wait = -planOffsetSeconds(plan[static_cast<size_t>(next)].minutes, now);
        ImGui::Text("%s %s %s %s", tr("Next:"), columnLabel(plan[static_cast<size_t>(next)].deck, plan[static_cast<size_t>(next)].column).c_str(), planTimeText(plan[static_cast<size_t>(next)].minutes).c_str(), (std::string("(") + tr("in") + " " + clockText(wait) + ")").c_str());
        ImGui::SameLine();
        const PlannedColumn& upcoming = plan[static_cast<size_t>(next)];
        if (upcoming.deck == comp.activeDeck) {
            if (ImGui::SmallButton(tr("Start it now"))) {
                engine_.requestTriggerColumn(upcoming.column);
            }
        } else if (ImGui::SmallButton(tr("Switch the deck and start"))) {
            scheduleStart_ = upcoming;
            scheduleStartUntil_ = ImGui::GetTime() + 40.0;
            switchDeckTo(upcoming.deck);
        }
    }
    if (ImGui::BeginTable("##schedule", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollY)) {
        ImGui::TableSetupColumn(tr("Planned"), ImGuiTableColumnFlags_WidthFixed, ui::px(70.0f));
        ImGui::TableSetupColumn(tr("Column"), ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn(tr("Started"), ImGuiTableColumnFlags_WidthFixed, ui::px(80.0f));
        ImGui::TableSetupColumn(tr("Difference"), ImGuiTableColumnFlags_WidthFixed, ui::px(130.0f));
        ImGui::TableHeadersRow();
        for (size_t i = 0; i < plan.size(); ++i) {
            const PlannedColumn& row = plan[i];
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(planTimeText(row.minutes).c_str());
            ImGui::TableSetColumnIndex(1);
            const bool current = row.column == scheduleLastColumn_ && row.deck == comp.activeDeck;
            if (current) {
                ImGui::TextColored(ui::kAccent, "%s", columnLabel(row.deck, row.column).c_str());
            } else {
                ImGui::TextUnformatted(columnLabel(row.deck, row.column).c_str());
            }
            const std::string& note = masterOf(row.deck).columnNotes[static_cast<size_t>(row.column)];
            if (!note.empty()) {
                ImGui::SetItemTooltip("%s", note.c_str());
                ImGui::TextDisabled("%s", note.c_str());
            }
            const double started = scheduleStarted_[static_cast<size_t>(row.deck)][static_cast<size_t>(row.column)];
            ImGui::TableSetColumnIndex(2);
            ImGui::TextUnformatted(started >= 0.0 ? clockText(started).c_str() : "-");
            ImGui::TableSetColumnIndex(3);
            ImGui::TextUnformatted(started >= 0.0 ? differenceText(planOffsetSeconds(row.minutes, started)).c_str() : "-");
        }
        ImGui::EndTable();
    }
    ImGui::End();
}

void App::releaseScopes() {
    scopesReadback_.release();
    if (scopesFbo_ != 0) {
        glDeleteFramebuffers(1, &scopesFbo_);
        scopesFbo_ = 0;
    }
    if (scopesReadFbo_ != 0) {
        glDeleteFramebuffers(1, &scopesReadFbo_);
        scopesReadFbo_ = 0;
    }
    if (scopesTexture_ != 0) {
        glDeleteTextures(1, &scopesTexture_);
        scopesTexture_ = 0;
    }
}

void App::drawScopesWindow() {
    if (!scopesOpen_) {
        if (scopesFbo_ != 0) {
            releaseScopes();
        }
        return;
    }
    constexpr int kWidth = 128;
    constexpr int kHeight = 72;
    const GLuint source = scopesSource_ < 0 ? engine_.outputTexture() : engine_.layerPreview(scopesSource_);
    if (source != 0 && (++scopesFrame_ % 4) == 1) {
        GLint previousRead = 0;
        GLint previousDraw = 0;
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &previousRead);
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &previousDraw);
        if (scopesFbo_ == 0) {
            glGenTextures(1, &scopesTexture_);
            glBindTexture(GL_TEXTURE_2D, scopesTexture_);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, kWidth, kHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glBindTexture(GL_TEXTURE_2D, 0);
            glGenFramebuffers(1, &scopesFbo_);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, scopesFbo_);
            glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, scopesTexture_, 0);
            glGenFramebuffers(1, &scopesReadFbo_);
        }
        GLint sourceWidth = 0;
        GLint sourceHeight = 0;
        glBindTexture(GL_TEXTURE_2D, source);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &sourceWidth);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &sourceHeight);
        glBindTexture(GL_TEXTURE_2D, 0);
        if (sourceWidth > 0 && sourceHeight > 0) {
            glBindFramebuffer(GL_READ_FRAMEBUFFER, scopesReadFbo_);
            glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, source, 0);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, scopesFbo_);
            glBlitFramebuffer(0, 0, sourceWidth, sourceHeight, 0, 0, kWidth, kHeight, GL_COLOR_BUFFER_BIT, GL_LINEAR);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, scopesFbo_);
            if (scopesReadback_.prepare(kWidth, kHeight, false)) {
                scopesReadback_.readBoundFramebuffer(false);
            }
        }
        glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(previousRead));
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(previousDraw));
    }
    if (scopesReadback_.copyNext(scopesPixels_)) {
        computeScopes(scopesPixels_.data(), kWidth, kHeight, scopes_);
    }
    ui::setNextWindowSize(ImVec2(560.0f, 420.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("Scopes")) + "###scopesWindow";
    if (!ui::beginTool(title.c_str(), &scopesOpen_)) {
        ImGui::End();
        return;
    }
    ImGui::SetNextItemWidth(ui::px(160.0f));
    const std::string current = scopesSource_ < 0 ? std::string(tr("Output")) : std::string(tr("Layer")) + " " + std::to_string(scopesSource_ + 1);
    if (ui::beginCombo(tr("Source"), current.c_str())) {
        if (ImGui::Selectable(tr("Output"), scopesSource_ < 0)) {
            scopesSource_ = -1;
        }
        for (int l = 0; l < engine_.comp.layerCount && l < kLayerCount; ++l) {
            const std::string label = std::string(tr("Layer")) + " " + std::to_string(l + 1);
            if (ImGui::Selectable(label.c_str(), scopesSource_ == l)) {
                scopesSource_ = l;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    ImGui::TextDisabled(tr("Average brightness %.0f%%, clipped %.1f%%"), scopes_.averageLuma * 100.0f, scopes_.clipped * 100.0f);
    if (scopes_.width <= 0) {
        ImGui::TextDisabled("%s", tr("Waiting for a picture"));
        ImGui::End();
        return;
    }
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const float gap = ui::px(8.0f);
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const float boxH = std::max(ui::px(80.0f), (avail.y - gap) * 0.5f);
    const float halfW = std::max(ui::px(120.0f), (avail.x - gap) * 0.5f);
    const ImU32 frame = IM_COL32(60, 60, 66, 255);
    const ImU32 back = IM_COL32(12, 12, 14, 255);
    const ImVec2 histo = ImGui::GetCursorScreenPos();
    draw->AddRectFilled(histo, ImVec2(histo.x + halfW, histo.y + boxH), back);
    const auto curve = [&](const std::array<float, kScopeBins>& values, ImU32 colour) {
        for (int i = 0; i + 1 < kScopeBins; ++i) {
            const float x0 = histo.x + halfW * static_cast<float>(i) / static_cast<float>(kScopeBins - 1);
            const float x1 = histo.x + halfW * static_cast<float>(i + 1) / static_cast<float>(kScopeBins - 1);
            draw->AddLine(ImVec2(x0, histo.y + boxH * (1.0f - values[static_cast<size_t>(i)])), ImVec2(x1, histo.y + boxH * (1.0f - values[static_cast<size_t>(i + 1)])), colour, 1.5f);
        }
    };
    curve(scopes_.red, IM_COL32(230, 70, 70, 200));
    curve(scopes_.green, IM_COL32(70, 210, 90, 200));
    curve(scopes_.blue, IM_COL32(80, 130, 255, 200));
    curve(scopes_.luma, IM_COL32(235, 235, 235, 255));
    draw->AddRect(histo, ImVec2(histo.x + halfW, histo.y + boxH), frame);
    draw->AddText(ImVec2(histo.x + 4.0f, histo.y + 2.0f), IM_COL32(160, 160, 170, 255), tr("Histogram"));

    const ImVec2 vec(histo.x + halfW + gap, histo.y);
    const float side = std::min(halfW, boxH);
    draw->AddRectFilled(vec, ImVec2(vec.x + side, vec.y + side), back);
    const float cell = side / static_cast<float>(kVectorSize);
    for (int y = 0; y < kVectorSize; ++y) {
        for (int x = 0; x < kVectorSize; ++x) {
            const float v = scopes_.vector[static_cast<size_t>(y * kVectorSize + x)];
            if (v > 0.0f) {
                const int a = static_cast<int>(std::min(255.0f, 40.0f + v * 215.0f));
                draw->AddRectFilled(ImVec2(vec.x + cell * x, vec.y + cell * y), ImVec2(vec.x + cell * (x + 1), vec.y + cell * (y + 1)), IM_COL32(120, 230, 140, a));
            }
        }
    }
    draw->AddCircle(ImVec2(vec.x + side * 0.5f, vec.y + side * 0.5f), side * 0.5f, frame, 48);
    draw->AddLine(ImVec2(vec.x + side * 0.5f, vec.y), ImVec2(vec.x + side * 0.5f, vec.y + side), frame);
    draw->AddLine(ImVec2(vec.x, vec.y + side * 0.5f), ImVec2(vec.x + side, vec.y + side * 0.5f), frame);
    draw->AddText(ImVec2(vec.x + 4.0f, vec.y + 2.0f), IM_COL32(160, 160, 170, 255), tr("Vectorscope"));

    const ImVec2 wave(histo.x, histo.y + boxH + gap);
    const float waveW = halfW * 2.0f + gap;
    draw->AddRectFilled(wave, ImVec2(wave.x + waveW, wave.y + boxH), back);
    const float columnW = waveW / static_cast<float>(scopes_.width);
    const float rowH = boxH / static_cast<float>(kWaveRows);
    for (int r = 0; r < kWaveRows; ++r) {
        for (int x = 0; x < scopes_.width; ++x) {
            const float v = scopes_.wave[static_cast<size_t>(r) * static_cast<size_t>(scopes_.width) + static_cast<size_t>(x)];
            if (v > 0.0f) {
                const int a = static_cast<int>(std::min(255.0f, 40.0f + v * 215.0f));
                const float top = wave.y + boxH - rowH * static_cast<float>(r + 1);
                draw->AddRectFilled(ImVec2(wave.x + columnW * x, top), ImVec2(wave.x + columnW * (x + 1), top + rowH), IM_COL32(150, 230, 160, a));
            }
        }
    }
    draw->AddRect(wave, ImVec2(wave.x + waveW, wave.y + boxH), frame);
    draw->AddText(ImVec2(wave.x + 4.0f, wave.y + 2.0f), IM_COL32(160, 160, 170, 255), tr("Waveform"));
    ImGui::Dummy(ImVec2(waveW, boxH * 2.0f + gap));
    ImGui::End();
}

void App::drawMultiviewWindow() {
    if (!multiviewOpen_) {
        return;
    }
    ui::setNextWindowSize(ImVec2(900.0f, 560.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("Multiview")) + "###multiviewWindow";
    if (!ui::beginTool(title.c_str(), &multiviewOpen_)) {
        ImGui::End();
        return;
    }
    struct Tile {
        std::string label;
        GLuint texture = 0;
        bool live = false;
        bool program = false;
        int width = 0;
        int height = 0;
    };
    std::vector<Tile> tiles;
    tiles.push_back({tr("Program"), engine_.outputTexture(), true, true});
    tiles.push_back({tr("Preview"), engine_.previewTexture(), engine_.previewTexture() != 0, false});
    const Composition& comp = engine_.comp;
    const std::vector<ClipDef>& library = clipLibrary();
    for (int l = 0; l < comp.layerCount && l < kLayerCount; ++l) {
        const Layer& layer = comp.layers[static_cast<size_t>(l)];
        std::string label = layer.name.empty() ? std::string(tr("Layer")) + " " + std::to_string(l + 1) : layer.name;
        if (layer.activeColumn >= 0 && layer.activeColumn < kColumnCount) {
            const int clip = layer.cells[static_cast<size_t>(layer.activeColumn)];
            if (clip >= 0 && clip < static_cast<int>(library.size())) {
                label += ": " + library[static_cast<size_t>(clip)].name;
            }
        }
        const bool live = engine_.layerLive(l);
        tiles.push_back({label, live ? engine_.layerPreview(l) : 0, live, false});
    }
    for (int o = 0; o < kMaxOutputs; ++o) {
        if (outputs_.isOpen(o)) {
            const std::string source = std::string(kOutputSliceSourcePrefix) + std::to_string(o + 1);
            const PictureFrom picture = pictureFrom(source);
            tiles.push_back({pictureFromLabel(source, ""), picture.texture, true, false, picture.width, picture.height});
        }
    }
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const int count = static_cast<int>(tiles.size());
    const float aspect = engine_.height() > 0 ? static_cast<float>(engine_.width()) / static_cast<float>(engine_.height()) : 16.0f / 9.0f;
    int columns = 1;
    float best = 0.0f;
    for (int c = 1; c <= count; ++c) {
        const int rows = (count + c - 1) / c;
        const float w = std::min(avail.x / static_cast<float>(c), (avail.y / static_cast<float>(rows)) * aspect);
        if (w > best) {
            best = w;
            columns = c;
        }
    }
    const float gap = ui::px(4.0f);
    const float tileW = std::max(ui::px(60.0f), best - gap);
    const float tileH = tileW / aspect;
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    for (int i = 0; i < count; ++i) {
        const Tile& tile = tiles[static_cast<size_t>(i)];
        const ImVec2 pos(origin.x + static_cast<float>(i % columns) * (tileW + gap), origin.y + static_cast<float>(i / columns) * (tileH + gap));
        const ImVec2 max(pos.x + tileW, pos.y + tileH);
        draw->AddRectFilled(pos, max, IM_COL32(8, 8, 10, 255));
        if (tile.texture != 0) {
            ImVec2 size(tileW, tileH);
            const float shape = tile.width > 0 && tile.height > 0 ? static_cast<float>(tile.width) / static_cast<float>(tile.height) : aspect;
            if (shape > aspect) {
                size.y = tileW / shape;
            } else {
                size.x = tileH * shape;
            }
            const ImVec2 corner(pos.x + (tileW - size.x) * 0.5f, pos.y + (tileH - size.y) * 0.5f);
            draw->AddImage(ui::texId(tile.texture), corner, ImVec2(corner.x + size.x, corner.y + size.y), ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
        }
        const float labelH = ImGui::GetFontSize() + ui::px(4.0f);
        draw->AddRectFilled(ImVec2(pos.x, max.y - labelH), max, IM_COL32(0, 0, 0, 190));
        draw->PushClipRect(pos, max, true);
        draw->AddText(ImVec2(pos.x + ui::px(4.0f), max.y - labelH + ui::px(2.0f)), tile.live ? IM_COL32(235, 235, 235, 255) : IM_COL32(130, 130, 130, 255), tile.label.c_str());
        draw->PopClipRect();
        draw->AddRect(pos, max, tile.program ? IM_COL32(220, 60, 50, 255) : (tile.live ? ImGui::GetColorU32(ui::kAccent) : IM_COL32(50, 50, 58, 255)), 0.0f, 0, tile.program ? 3.0f : 1.5f);
    }
    const int rows = (count + columns - 1) / columns;
    ImGui::Dummy(ImVec2(static_cast<float>(columns) * (tileW + gap), static_cast<float>(rows) * (tileH + gap)));
    ImGui::End();
}

void App::drawLiveDrawingWindow() {
    if (!liveDrawOpen_) {
        drawing_ = false;
        return;
    }
    ui::setNextWindowSize(ImVec2(820.0f, 600.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("Draw on the output")) + "###liveDrawWindow";
    if (!ui::beginTool(title.c_str(), &liveDrawOpen_)) {
        ImGui::End();
        return;
    }
    ImGui::SetNextItemWidth(ui::px(120.0f));
    ImGui::ColorEdit3(tr("Colour"), drawColor_, ImGuiColorEditFlags_NoInputs);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ui::px(140.0f));
    ImGui::SliderFloat(tr("Line width"), &drawWidth_, 0.002f, 0.06f, "%.3f", ImGuiSliderFlags_Logarithmic);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ui::px(140.0f));
    if (ImGui::SliderFloat(tr("Fade out"), &drawFade_, 0.0f, 30.0f, drawFade_ <= 0.0f ? tr("stays") : "%.1f s")) {
        drawFade_ = std::clamp(drawFade_, 0.0f, 30.0f);
        drawChanged_ = true;
        drawBaseDirty_ = true;
    }
    ImGui::SetItemTooltip("%s", tr("0 keeps every line until you clear it. Otherwise each line fades away after this many seconds."));
    ImGui::SameLine();
    ImGui::BeginDisabled(drawStrokes_.empty());
    if (ImGui::Button(tr("Undo line"))) {
        drawStrokes_.pop_back();
        drawing_ = false;
        drawChanged_ = true;
        drawBaseDirty_ = true;
    }
    ImGui::SameLine();
    if (ImGui::Button(tr("Clear"))) {
        drawStrokes_.clear();
        drawing_ = false;
        drawChanged_ = true;
        drawBaseDirty_ = true;
    }
    ImGui::EndDisabled();
    ImGui::TextDisabled("%s", tr("Draw with the left mouse button. The drawing lies on top of the output while this window is open."));
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const float aspect = engine_.height() > 0 ? static_cast<float>(engine_.width()) / static_cast<float>(engine_.height()) : 16.0f / 9.0f;
    float canvasW = std::max(ui::px(80.0f), avail.x);
    float canvasH = canvasW / aspect;
    if (canvasH > avail.y && avail.y > ui::px(40.0f)) {
        canvasH = avail.y;
        canvasW = canvasH * aspect;
    }
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const ImVec2 max(pos.x + canvasW, pos.y + canvasH);
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(pos, max, IM_COL32(8, 8, 10, 255));
    if (engine_.outputTexture() != 0) {
        draw->AddImage(ui::texId(engine_.outputTexture()), pos, max, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
    }
    draw->AddRect(pos, max, IM_COL32(60, 60, 70, 255));
    ImGui::InvisibleButton("##drawCanvas", ImVec2(canvasW, canvasH));
    const bool active = ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left);
    if (active) {
        const ImVec2 mouse = ImGui::GetIO().MousePos;
        const DrawPoint point{std::clamp((mouse.x - pos.x) / canvasW, 0.0f, 1.0f), std::clamp((mouse.y - pos.y) / canvasH, 0.0f, 1.0f)};
        const bool full = drawing_ && !drawStrokes_.empty() && drawStrokes_.back().points.size() >= kMaxStrokePoints;
        if (!drawing_ || full) {
            if (full) {
                drawBaseDirty_ = true;
            }
            DrawStroke stroke;
            stroke.color = {static_cast<std::uint8_t>(std::lround(drawColor_[0] * 255.0f)), static_cast<std::uint8_t>(std::lround(drawColor_[1] * 255.0f)), static_cast<std::uint8_t>(std::lround(drawColor_[2] * 255.0f))};
            stroke.width = drawWidth_;
            stroke.born = steadyNowSeconds();
            if (full) {
                stroke.points.push_back(drawStrokes_.back().points.back());
            }
            stroke.points.push_back(point);
            drawStrokes_.push_back(std::move(stroke));
            drawing_ = true;
            drawChanged_ = true;
            if (drawStrokes_.size() > kMaxDrawStrokes) {
                drawStrokes_.erase(drawStrokes_.begin());
                drawBaseDirty_ = true;
            }
        } else {
            DrawStroke& stroke = drawStrokes_.back();
            const DrawPoint last = stroke.points.back();
            if (std::fabs(point.x - last.x) + std::fabs(point.y - last.y) > 0.0015f) {
                stroke.points.push_back(point);
                stroke.born = steadyNowSeconds();
                drawChanged_ = true;
            }
        }
    } else if (drawing_) {
        drawing_ = false;
        drawBaseDirty_ = true;
        drawChanged_ = true;
    }
    ImGui::End();
}

void App::serviceLiveDrawing() {
    const double now = steadyNowSeconds();
    if (drawFade_ > 0.0f && !drawStrokes_.empty()) {
        const size_t before = drawStrokes_.size();
        std::vector<DrawStroke> kept;
        if (drawing_) {
            kept.push_back(drawStrokes_.back());
            drawStrokes_.pop_back();
        }
        dropFadedStrokes(drawStrokes_, now, drawFade_);
        for (DrawStroke& stroke : kept) {
            drawStrokes_.push_back(std::move(stroke));
        }
        if (drawStrokes_.size() != before) {
            drawChanged_ = true;
        }
    }
    if (!liveDrawOpen_ || drawStrokes_.empty()) {
        engine_.setDrawingOverlay(0);
        if (!liveDrawOpen_ && drawTexture_ != 0) {
            glDeleteTextures(1, &drawTexture_);
            drawTexture_ = 0;
            drawTexW_ = drawTexH_ = 0;
            drawBase_.clear();
            drawPixels_.clear();
            drawBaseDirty_ = true;
        }
        return;
    }
    const int outW = std::max(1, engine_.width());
    const int outH = std::max(1, engine_.height());
    const int width = std::min(960, outW);
    const int height = std::max(1, static_cast<int>(std::lround(static_cast<double>(width) * outH / outW)));
    const bool resized = width != drawTexW_ || height != drawTexH_;
    if (resized) {
        drawBaseDirty_ = true;
        drawChanged_ = true;
    }
    bool upload = false;
    if (drawFade_ > 0.0f) {
        if (drawChanged_ || now - drawLastRaster_ >= 1.0 / 15.0) {
            rasterizeStrokes(drawStrokes_, now, drawFade_, width, height, drawPixels_);
            drawLastRaster_ = now;
            upload = true;
        }
    } else if (drawChanged_) {
        const size_t finished = drawing_ ? drawStrokes_.size() - 1 : drawStrokes_.size();
        if (drawBaseDirty_) {
            drawBase_.assign(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u, 0);
            for (size_t i = 0; i < finished; ++i) {
                paintStroke(drawStrokes_[i], 1.0f, width, height, drawBase_);
            }
            drawBaseDirty_ = false;
        }
        drawPixels_ = drawBase_;
        if (drawing_) {
            paintStroke(drawStrokes_.back(), 1.0f, width, height, drawPixels_);
        }
        upload = true;
    }
    drawChanged_ = false;
    if (upload) {
        if (drawTexture_ == 0) {
            glGenTextures(1, &drawTexture_);
        }
        glBindTexture(GL_TEXTURE_2D, drawTexture_);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        if (resized) {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, drawPixels_.data());
            drawTexW_ = width;
            drawTexH_ = height;
        } else {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, drawPixels_.data());
        }
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    engine_.setDrawingOverlay(drawTexture_);
}

void App::drawQrWindow() {
    if (!qrOpen_) {
        if (qrTexture_ != 0) {
            glDeleteTextures(1, &qrTexture_);
            qrTexture_ = 0;
            qrShown_.clear();
        }
        return;
    }
    ui::setNextWindowSize(ImVec2(460.0f, 520.0f), ImGuiCond_FirstUseEver);
    const std::string title = std::string(tr("Make a QR code")) + "###qrWindow";
    if (!ui::beginTool(title.c_str(), &qrOpen_)) {
        ImGui::End();
        return;
    }
    ImGui::TextWrapped("%s", tr("Type a link or a text, for example your Discord invite or a donation page. The QR code is saved as a picture in the media folder and then shows up as a clip in the library."));
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputTextWithHint("##qrText", "https://", qrText_, sizeof(qrText_));
    ImGui::SetNextItemWidth(ui::px(160.0f));
    const char* sizes[] = {"512", "1024", "2048"};
    int pick = qrSize_ <= 512 ? 0 : qrSize_ <= 1024 ? 1 : 2;
    if (ImGui::Combo(tr("Size in pixels"), &pick, sizes, 3)) {
        qrSize_ = pick == 0 ? 512 : pick == 1 ? 1024 : 2048;
    }
    ImGui::Checkbox(tr("White on black"), &qrInverted_);
    ImGui::SetItemTooltip("%s", tr("Some phones read only dark codes on a light background. Test it with your phone before the show."));
    QrPicture picture;
    std::string error;
    const bool ok = qrText_[0] != '\0' && makeQrPicture(qrText_, 256, qrInverted_, picture, error);
    const std::string key = std::string(qrText_) + (qrInverted_ ? "|i" : "|n");
    if (ok && key != qrShown_) {
        if (qrTexture_ == 0) {
            glGenTextures(1, &qrTexture_);
        }
        glBindTexture(GL_TEXTURE_2D, qrTexture_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, picture.size, picture.size, 0, GL_RGBA, GL_UNSIGNED_BYTE, picture.rgba.data());
        glBindTexture(GL_TEXTURE_2D, 0);
        qrShown_ = key;
    }
    if (ok && qrTexture_ != 0) {
        const float side = std::min(ImGui::GetContentRegionAvail().x, ui::px(260.0f));
        ImGui::Image(ui::texId(qrTexture_), ImVec2(side, side));
    } else if (!error.empty()) {
        ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.4f, 1.0f), "%s", trMessage(error).c_str());
    }
    ImGui::BeginDisabled(!ok);
    if (ImGui::Button(tr("Save to the media folder"))) {
        QrPicture full;
        if (makeQrPicture(qrText_, qrSize_, qrInverted_, full, error)) {
            const std::filesystem::path folder = std::filesystem::u8path(mediaDirectory());
            std::error_code ec;
            std::filesystem::create_directories(folder, ec);
            const std::string name = qrFileName(qrText_);
            std::filesystem::path file = folder / std::filesystem::u8path(name);
            for (int n = 2; std::filesystem::exists(file, ec) && n < 100; ++n) {
                file = folder / std::filesystem::u8path(name.substr(0, name.size() - 4) + " " + std::to_string(n) + ".png");
            }
            if (stbi_write_png(file.string().c_str(), full.size, full.size, 4, full.rgba.data(), full.size * 4) != 0) {
                const std::u8string written = file.filename().u8string();
                qrMessage_ = std::string(tr("Saved: ")) + std::string(written.begin(), written.end());
                rescanModels_ = true;
                rescanQuiet_ = true;
                logLine("QR code saved: " + file.string());
            } else {
                qrMessage_ = tr("The picture could not be saved");
            }
        } else {
            qrMessage_ = trMessage(error);
        }
    }
    ImGui::EndDisabled();
    if (!qrMessage_.empty()) {
        ImGui::TextDisabled("%s", qrMessage_.c_str());
    }
    ImGui::End();
}

void App::serviceBackground(double dt) {
    serviceTwitch();
    if (restartCount_ > 0) {
        crashFreeSeconds_ += dt;
        if (crashFreeSeconds_ > 600.0) {
            restartCount_ = 0;
            armCrashRestart();
        }
    }
    trackRecentClips();
    serviceSchedule();
    pollGamepads();
    serviceLiveDrawing();
    serviceMediaSync();
}

void App::drawRound4Windows() {
    drawFindInDecksWindow();
    drawBigTimecodeWindow();
    drawLevelMeterWindow();
    drawUndoStepsWindow();
    drawPreShowCheckWindow();
    drawScheduleWindow();
    drawScopesWindow();
    drawMultiviewWindow();
    drawLiveDrawingWindow();
    drawClipListEditor();
    drawSharedPlayheadWindow();
    drawLaserWindow();
    drawQrWindow();
    drawCommandPalette();
    drawUiLock();
}

void App::drawSharedPlayheadWindow() {
    if (!sharedPlayheadOpen_) {
        return;
    }
    ImGui::SetNextWindowSize(ImVec2(ui::px(460.0f), ui::px(220.0f)), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin(trId("Shared playhead", "sharedPlayhead"), &sharedPlayheadOpen_)) {
        ImGui::End();
        return;
    }
    Composition& comp = engine_.comp;
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr("All other layers follow the play head of the clip on the lead layer. Move, pause or loop it and the whole show follows."));
    ImGui::PopTextWrapPos();
    const std::string current = comp.leadLayer >= 0 ? std::string(tr("Layer ")) + std::to_string(comp.leadLayer + 1) : std::string(tr("Off"));
    ImGui::SetNextItemWidth(ui::px(200.0f));
    if (ui::beginCombo(tr("Lead layer"), current.c_str())) {
        if (ImGui::Selectable(tr("Off"), comp.leadLayer < 0)) {
            history_.checkpoint(comp);
            comp.leadLayer = -1;
        }
        for (int l = 0; l < std::max(comp.layerCount, 1); ++l) {
            const std::string label = std::string(tr("Layer ")) + std::to_string(l + 1) + (comp.layers[static_cast<size_t>(l)].name.empty() ? std::string() : "  " + comp.layers[static_cast<size_t>(l)].name);
            if (ImGui::Selectable(label.c_str(), comp.leadLayer == l)) {
                history_.checkpoint(comp);
                comp.leadLayer = l;
            }
        }
        ImGui::EndCombo();
    }
    if (comp.leadLayer >= 0 && comp.leadLayer < kLayerCount) {
        Layer& lead = comp.layers[static_cast<size_t>(comp.leadLayer)];
        if (lead.activeColumn < 0) {
            ImGui::TextDisabled("%s", tr("The lead layer plays nothing, so the layers run on their own."));
        } else {
            ImGui::Text("%s %.2f s", tr("Play head"), engine_.leadSeconds());
            const int clip = lead.cells[static_cast<size_t>(lead.activeColumn)];
            MediaPlayer* player = engine_.mediaPlayer(clip);
            ClipPlayback& playback = lead.playback[static_cast<size_t>(lead.activeColumn)];
            if (ImGui::Button(playback.speed == 0.0f ? trId("Play", "leadPlay") : trId("Pause", "leadPause"))) {
                history_.checkpoint(comp);
                playback.speed = playback.speed == 0.0f ? 1.0f : 0.0f;
            }
            if (player != nullptr && player->controllable()) {
                const double duration = player->videoInfo().duration;
                float at = static_cast<float>(player->position());
                ImGui::SameLine();
                ImGui::SetNextItemWidth(-FLT_MIN);
                if (ImGui::SliderFloat("##leadScrub", &at, 0.0f, static_cast<float>(duration), "%.2f s")) {
                    player->scrubTo(static_cast<double>(at));
                }
            } else {
                ImGui::SameLine();
                ImGui::TextDisabled("%s", tr("Moving the play head works when the lead clip is a video."));
            }
        }
    }
    ImGui::End();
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
    if (ImGui::MenuItem(tr("Make a QR code..."), nullptr, qrOpen_)) {
        qrOpen_ = !qrOpen_;
    }
    if (ImGui::MenuItem(tr("Multiview..."), nullptr, multiviewOpen_)) {
        multiviewOpen_ = !multiviewOpen_;
    }
    if (ImGui::MenuItem(tr("Draw on the output..."), nullptr, liveDrawOpen_)) {
        liveDrawOpen_ = !liveDrawOpen_;
    }
    if (ImGui::MenuItem(tr("Scopes..."), nullptr, scopesOpen_)) {
        scopesOpen_ = !scopesOpen_;
    }
    if (ImGui::MenuItem(tr("Shared playhead..."), nullptr, sharedPlayheadOpen_)) {
        sharedPlayheadOpen_ = !sharedPlayheadOpen_;
    }
    if (ImGui::MenuItem(tr("Laser output..."), nullptr, laserOpen_)) {
        laserOpen_ = !laserOpen_;
    }
    if (ImGui::MenuItem(tr("Show schedule..."), nullptr, scheduleOpen_)) {
        scheduleOpen_ = !scheduleOpen_;
    }
    if (ImGui::MenuItem(tr("Find a clip in all decks..."), nullptr, findInDecksOpen_)) {
        findInDecksOpen_ = !findInDecksOpen_;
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
