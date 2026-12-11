#include "app/color_tools.hpp"

#include "core/i18n.hpp"

#include <glad/gl.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace nvj::colortools {

namespace {

struct State {
    std::vector<std::string>* palette = nullptr;
    std::vector<std::string>* sets = nullptr;
    char setName[40] = {};
    bool picking = false;
    ImGuiID armed = 0;
    bool clickPending = false;
    ImVec2 click{0.0f, 0.0f};
    bool resultReady = false;
    ImGuiID resultId = 0;
    float result[3] = {0.0f, 0.0f, 0.0f};
};

State& state() {
    static State value;
    return value;
}

int hexDigit(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

bool swatch(const char* id, const std::string& hex, float* rgb, bool& removeRequested) {
    float color[3];
    if (!parseHex(hex, color)) {
        return false;
    }
    bool clicked = ImGui::ColorButton(id, ImVec4(color[0], color[1], color[2], 1.0f), ImGuiColorEditFlags_NoTooltip, ImVec2(ImGui::GetFrameHeight(), ImGui::GetFrameHeight()));
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
        removeRequested = true;
    }
    if (clicked) {
        rgb[0] = color[0];
        rgb[1] = color[1];
        rgb[2] = color[2];
    }
    return clicked;
}

bool tools(ImGuiID id, float* rgb) {
    State& s = state();
    bool changed = false;
    if (s.resultReady && s.resultId == id) {
        rgb[0] = s.result[0];
        rgb[1] = s.result[1];
        rgb[2] = s.result[2];
        s.resultReady = false;
        changed = true;
    }
    ImGui::PushID(static_cast<int>(id));
    ImGui::SameLine();
    const bool armedHere = s.picking && s.armed == id;
    if (armedHere) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
    }
    if (ImGui::SmallButton(tr("Eyedropper"))) {
        s.picking = true;
        s.armed = id;
        s.clickPending = false;
    }
    if (armedHere) {
        ImGui::PopStyleColor();
    }
    ImGui::SetItemTooltip("%s", tr("Eyedropper: click anywhere in the NyrexVJ window, for example on the output preview, to take that colour. Esc cancels."));
    ImGui::SameLine();
    if (ImGui::SmallButton(tr("Palette"))) {
        ImGui::OpenPopup("colorPalette");
    }
    if (ImGui::BeginPopup("colorPalette")) {
        float hsv[3] = {0.0f, 0.0f, 0.0f};
        ImGui::ColorConvertRGBtoHSV(rgb[0], rgb[1], rgb[2], hsv[0], hsv[1], hsv[2]);
        ImGui::TextDisabled("%s", tr("Hue, saturation and brightness"));
        bool hsvChanged = false;
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14.0f);
        hsvChanged |= ImGui::SliderFloat(tr("Hue"), &hsv[0], 0.0f, 1.0f, "%.3f");
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14.0f);
        hsvChanged |= ImGui::SliderFloat(tr("Saturation"), &hsv[1], 0.0f, 1.0f, "%.3f");
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14.0f);
        hsvChanged |= ImGui::SliderFloat(tr("Brightness"), &hsv[2], 0.0f, 1.0f, "%.3f");
        if (hsvChanged) {
            ImGui::ColorConvertHSVtoRGB(hsv[0], hsv[1], hsv[2], rgb[0], rgb[1], rgb[2]);
            changed = true;
        }
        ImGui::Separator();
        ImGui::TextDisabled("%s", tr("Your colours"));
        int removeAt = -1;
        int updateAt = -1;
        bool clearAll = false;
        int sortMode = 0;
        bool flip = false;
        if (s.palette != nullptr) {
            for (size_t i = 0; i < s.palette->size(); ++i) {
                if (i % 8 != 0) {
                    ImGui::SameLine();
                }
                bool unusedRight = false;
                char key[32];
                std::snprintf(key, sizeof(key), "##own%zu", i);
                if (swatch(key, (*s.palette)[i], rgb, unusedRight)) {
                    changed = true;
                }
                char menuId[32];
                std::snprintf(menuId, sizeof(menuId), "##ownmenu%zu", i);
                if (ImGui::BeginPopupContextItem(menuId)) {
                    if (ImGui::MenuItem(tr("Use the current colour here"))) {
                        updateAt = static_cast<int>(i);
                    }
                    if (ImGui::MenuItem(tr("Remove this colour"))) {
                        removeAt = static_cast<int>(i);
                    }
                    ImGui::Separator();
                    if (ImGui::MenuItem(tr("Sort by brightness"))) {
                        sortMode = 1;
                    }
                    if (ImGui::MenuItem(tr("Sort by hue"))) {
                        sortMode = 2;
                    }
                    if (ImGui::MenuItem(tr("Reverse the order"))) {
                        flip = true;
                    }
                    if (ImGui::MenuItem(tr("Remove all colours"))) {
                        clearAll = true;
                    }
                    ImGui::EndPopup();
                }
            }
            if (s.palette->empty()) {
                ImGui::TextDisabled("%s", tr("None yet"));
            }
            if (updateAt >= 0) {
                (*s.palette)[static_cast<size_t>(updateAt)] = toHex(rgb);
            }
            if (removeAt >= 0) {
                s.palette->erase(s.palette->begin() + removeAt);
            }
            if (clearAll) {
                s.palette->clear();
            }
            if (sortMode != 0) {
                std::stable_sort(s.palette->begin(), s.palette->end(), [sortMode](const std::string& a, const std::string& b) {
                    float ca[3] = {0.0f, 0.0f, 0.0f};
                    float cb[3] = {0.0f, 0.0f, 0.0f};
                    parseHex(a, ca);
                    parseHex(b, cb);
                    float ha[3];
                    float hb[3];
                    ImGui::ColorConvertRGBtoHSV(ca[0], ca[1], ca[2], ha[0], ha[1], ha[2]);
                    ImGui::ColorConvertRGBtoHSV(cb[0], cb[1], cb[2], hb[0], hb[1], hb[2]);
                    return sortMode == 1 ? ha[2] < hb[2] : ha[0] < hb[0];
                });
            }
            if (flip) {
                std::reverse(s.palette->begin(), s.palette->end());
            }
            const std::string current = toHex(rgb);
            const bool known = std::find(s.palette->begin(), s.palette->end(), current) != s.palette->end();
            ImGui::BeginDisabled(known || s.palette->size() >= 32);
            if (ImGui::SmallButton(tr("Add this colour"))) {
                s.palette->push_back(current);
            }
            ImGui::EndDisabled();
            ImGui::SetItemTooltip("%s", tr("Up to 32 colours. Right click a colour for more."));
            ImGui::SameLine();
            if (ImGui::BeginMenu(tr("Add a set"))) {
                const char* setNames[] = {tr("Neon"), tr("Fire"), tr("Ice"), tr("Pastel"), tr("Grey")};
                for (size_t p = 0; p < presets().size(); ++p) {
                    if (ImGui::MenuItem(p < sizeof(setNames) / sizeof(setNames[0]) ? setNames[p] : presets()[p].name)) {
                        for (const std::string& hex : presets()[p].colors) {
                            if (s.palette->size() < 32 && std::find(s.palette->begin(), s.palette->end(), hex) == s.palette->end()) {
                                s.palette->push_back(hex);
                            }
                        }
                    }
                }
                if (s.sets != nullptr && !s.sets->empty()) {
                    ImGui::Separator();
                    for (const std::string& entry : *s.sets) {
                        const size_t eq = entry.find('=');
                        if (eq == std::string::npos) {
                            continue;
                        }
                        if (ImGui::MenuItem((entry.substr(0, eq) + "##userset").c_str())) {
                            size_t start = eq + 1;
                            while (start < entry.size()) {
                                const size_t comma = entry.find(',', start);
                                const std::string hex = entry.substr(start, comma == std::string::npos ? std::string::npos : comma - start);
                                float probe[3];
                                if (parseHex(hex, probe) && s.palette->size() < 32 && std::find(s.palette->begin(), s.palette->end(), hex) == s.palette->end()) {
                                    s.palette->push_back(hex);
                                }
                                start = comma == std::string::npos ? entry.size() : comma + 1;
                            }
                        }
                    }
                }
                ImGui::EndMenu();
            }
            if (s.sets != nullptr) {
                ImGui::SameLine();
                if (ImGui::BeginMenu(tr("Your sets"))) {
                    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 10.0f);
                    ImGui::InputTextWithHint("##setName", tr("Name of the set"), s.setName, sizeof(s.setName));
                    ImGui::SameLine();
                    const std::string name = s.setName;
                    const bool usable = !name.empty() && name.find('=') == std::string::npos && name.find(',') == std::string::npos && !s.palette->empty();
                    ImGui::BeginDisabled(!usable || s.sets->size() >= 16);
                    if (ImGui::SmallButton(tr("Save your colours"))) {
                        std::string entry = name + "=";
                        for (size_t i = 0; i < s.palette->size(); ++i) {
                            entry += (i > 0 ? "," : "") + (*s.palette)[i];
                        }
                        s.sets->erase(std::remove_if(s.sets->begin(), s.sets->end(), [&](const std::string& other) { return other.rfind(name + "=", 0) == 0; }), s.sets->end());
                        s.sets->push_back(entry);
                        s.setName[0] = '\0';
                    }
                    ImGui::EndDisabled();
                    ImGui::SetItemTooltip("%s", tr("Saves the colours above as a set. Up to 16 sets."));
                    int drop = -1;
                    for (size_t i = 0; i < s.sets->size(); ++i) {
                        const std::string& entry = (*s.sets)[i];
                        const size_t eq = entry.find('=');
                        if (ImGui::MenuItem((std::string(tr("Remove")) + " " + entry.substr(0, eq) + "##dropset" + std::to_string(i)).c_str())) {
                            drop = static_cast<int>(i);
                        }
                    }
                    if (drop >= 0) {
                        s.sets->erase(s.sets->begin() + drop);
                    }
                    ImGui::EndMenu();
                }
            }
        }
        ImGui::Separator();
        const char* names[] = {tr("Neon"), tr("Fire"), tr("Ice"), tr("Pastel"), tr("Grey")};
        for (size_t p = 0; p < presets().size(); ++p) {
            const Preset& preset = presets()[p];
            ImGui::TextDisabled("%s", p < sizeof(names) / sizeof(names[0]) ? names[p] : preset.name);
            for (size_t i = 0; i < preset.colors.size(); ++i) {
                if (i > 0) {
                    ImGui::SameLine();
                }
                bool unused = false;
                char key[32];
                std::snprintf(key, sizeof(key), "##preset%zu_%zu", p, i);
                if (swatch(key, preset.colors[i], rgb, unused)) {
                    changed = true;
                }
            }
        }
        ImGui::EndPopup();
    }
    ImGui::PopID();
    return changed;
}

}

void setPaletteStorage(std::vector<std::string>* storage) {
    state().palette = storage;
}

void setPaletteSetStorage(std::vector<std::string>* storage) {
    state().sets = storage;
}

bool parseHex(const std::string& hex, float* rgb) {
    if (hex.size() != 7 || hex[0] != '#') {
        return false;
    }
    for (int i = 0; i < 3; ++i) {
        const int high = hexDigit(hex[static_cast<size_t>(1 + i * 2)]);
        const int low = hexDigit(hex[static_cast<size_t>(2 + i * 2)]);
        if (high < 0 || low < 0) {
            return false;
        }
        rgb[i] = static_cast<float>(high * 16 + low) / 255.0f;
    }
    return true;
}

std::string toHex(const float* rgb) {
    char text[8];
    const auto byte = [](float v) { return static_cast<int>(std::lround(std::clamp(std::isfinite(v) ? v : 0.0f, 0.0f, 1.0f) * 255.0f)); };
    std::snprintf(text, sizeof(text), "#%02x%02x%02x", byte(rgb[0]), byte(rgb[1]), byte(rgb[2]));
    return text;
}

const std::vector<Preset>& presets() {
    static const std::vector<Preset> list = {
        {"Neon", {"#ff2bd6", "#00f0ff", "#7cff00", "#ffe600", "#8a2bff", "#ff5a00"}},
        {"Fire", {"#2a0000", "#8b0000", "#ff2a00", "#ff7a00", "#ffc400", "#fff3b0"}},
        {"Ice", {"#00111f", "#003a6b", "#0077c8", "#42b8ff", "#a8e6ff", "#ffffff"}},
        {"Pastel", {"#ffb3c7", "#ffd6a5", "#fdffb6", "#caffbf", "#9bf6ff", "#bdb2ff"}},
        {"Grey", {"#000000", "#333333", "#666666", "#999999", "#cccccc", "#ffffff"}},
    };
    return list;
}

bool edit3(const char* label, float* rgb, ImGuiColorEditFlags flags) {
    const ImGuiID id = ImGui::GetID(label);
    bool changed = ImGui::ColorEdit3(label, rgb, flags);
    changed |= tools(id, rgb);
    return changed;
}

bool edit4(const char* label, float* rgba, ImGuiColorEditFlags flags) {
    const ImGuiID id = ImGui::GetID(label);
    bool changed = ImGui::ColorEdit4(label, rgba, flags);
    changed |= tools(id, rgba);
    return changed;
}

bool picking() {
    return state().picking;
}

void cancelPick() {
    State& s = state();
    s.picking = false;
    s.clickPending = false;
}

void drawOverlay() {
    State& s = state();
    if (!s.picking) {
        return;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Escape) || ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
        cancelPick();
        return;
    }
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(viewport->Size);
    ImGui::SetNextWindowViewport(viewport->ID);
    ImGui::SetNextWindowFocus();
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoNav;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    if (ImGui::Begin("##colorPickOverlay", nullptr, flags)) {
        ImGui::InvisibleButton("##pickArea", viewport->Size);
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
            s.clickPending = true;
            s.click = ImGui::GetIO().MousePos;
        }
        ImDrawList* draw = ImGui::GetForegroundDrawList(viewport);
        const ImVec2 mouse = ImGui::GetIO().MousePos;
        const char* hint = tr("Click to take this colour, Esc cancels");
        const ImVec2 size = ImGui::CalcTextSize(hint);
        const ImVec2 at(mouse.x + 18.0f, mouse.y + 18.0f);
        draw->AddRectFilled(ImVec2(at.x - 4.0f, at.y - 3.0f), ImVec2(at.x + size.x + 4.0f, at.y + size.y + 3.0f), IM_COL32(20, 20, 24, 230), 3.0f);
        draw->AddText(at, IM_COL32(240, 240, 240, 255), hint);
        draw->AddCircle(mouse, 7.0f, IM_COL32(255, 255, 255, 230), 16, 1.5f);
    }
    ImGui::End();
    ImGui::PopStyleVar();
}

void afterRender(int framebufferWidth, int framebufferHeight) {
    State& s = state();
    if (!s.clickPending) {
        return;
    }
    s.clickPending = false;
    s.picking = false;
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
    const int x = static_cast<int>((s.click.x - viewport->Pos.x) * scale.x);
    const int y = framebufferHeight - 1 - static_cast<int>((s.click.y - viewport->Pos.y) * scale.y);
    if (x < 0 || y < 0 || x >= framebufferWidth || y >= framebufferHeight) {
        return;
    }
    unsigned char pixel[4] = {0, 0, 0, 0};
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    s.result[0] = static_cast<float>(pixel[0]) / 255.0f;
    s.result[1] = static_cast<float>(pixel[1]) / 255.0f;
    s.result[2] = static_cast<float>(pixel[2]) / 255.0f;
    s.resultId = s.armed;
    s.resultReady = true;
}

}
