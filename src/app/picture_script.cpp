#include "app/app.hpp"

#include "app/deck_bar_probe.hpp"
#include "app/id_audit.hpp"
#include "app/ui_common.hpp"
#include "core/i18n.hpp"
#include "core/log.hpp"
#include "core/utf.hpp"

#include <glad/gl.h>
#include <imgui.h>
#include <imgui_internal.h>
#include <stb_image_write.h>

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

namespace {

using Words = std::vector<std::string>;

constexpr int kSettleFrames = 6;
constexpr int kLabelFrames = 240;
constexpr float kDoubleClickSeconds = 60.0f;

Words wordsOf(const std::string& line) {
    Words words;
    std::string word;
    bool quoted = false;
    bool open = false;
    for (const char c : line) {
        if (c == '"') {
            quoted = !quoted;
            open = true;
        } else if (!quoted && std::isspace(static_cast<unsigned char>(c)) != 0) {
            if (open) {
                words.push_back(std::exchange(word, std::string()));
            }
            open = false;
        } else {
            word += c;
            open = true;
        }
    }
    if (open) {
        words.push_back(word);
    }
    return words;
}

std::string wordAt(const Words& words, size_t index) {
    return index < words.size() ? words[index] : std::string();
}

float numberAt(const Words& words, size_t index, float fallback) {
    const std::string word = wordAt(words, index);
    char* end = nullptr;
    const float value = std::strtof(word.c_str(), &end);
    return word.empty() || end == word.c_str() ? fallback : value;
}

bool hasWord(const Words& words, const char* wanted) {
    return std::find(words.begin(), words.end(), wanted) != words.end();
}

std::string inLanguage(const std::string& text) {
    const size_t cut = text.find('|');
    if (cut == std::string::npos) {
        return text;
    }
    return currentLanguage() == Language::German ? text.substr(cut + 1) : text.substr(0, cut);
}

std::string labelText(const std::string& text) {
    return text.rfind('=', 0) == 0 ? inLanguage(text.substr(1)) : std::string(tr(text.c_str()));
}

ImGuiWindow* shownWindow(const std::string& name) {
    ImGuiWindow* found = nullptr;
    for (ImGuiWindow* window : ImGui::GetCurrentContext()->Windows) {
        if (window->WasActive && !window->Hidden && std::strstr(window->Name, name.c_str()) != nullptr) {
            found = window;
        }
    }
    return found;
}

ImGuiKey keyNamed(const std::string& name) {
    for (int key = ImGuiKey_NamedKey_BEGIN; key < ImGuiKey_NamedKey_END; ++key) {
        const char* known = ImGui::GetKeyName(static_cast<ImGuiKey>(key));
        if (std::equal(name.begin(), name.end(), known, known + std::strlen(known), [](char a, char b) { return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b)); })) {
            return static_cast<ImGuiKey>(key);
        }
    }
    return ImGuiKey_None;
}

ImVec2 cellCentre(int layer, int column) {
    const float pitch = g_deckGridProbe.cellW + 3.0f * ui::scale();
    return ImVec2(g_deckGridProbe.firstLeft + pitch * static_cast<float>(column) + g_deckGridProbe.cellW * 0.6f, g_deckGridProbe.rowTop[static_cast<size_t>(layer)] + g_deckGridProbe.cellH * 0.4f);
}

std::string picturePath(const std::string& name) {
    const char* folder = std::getenv("NYREXVJ_UITEST_SHOTS");
    return folder == nullptr ? std::string() : utf::fromPath(utf::toPath(folder) / name);
}

void writeAreas(const std::string& name) {
    std::ofstream file(utf::toPath(picturePath("areas.txt")), std::ios::app | std::ios::binary);
    for (const ImGuiWindow* window : ImGui::GetCurrentContext()->Windows) {
        const bool own = (window->Flags & ImGuiWindowFlags_ChildWindow) == 0 || window->DockIsActive;
        if (window->WasActive && !window->Hidden && own) {
            file << name << '\t' << window->Name << '\t' << window->Pos.x << '\t' << window->Pos.y << '\t' << window->Size.x << '\t' << window->Size.y << '\n';
        }
    }
}

bool writeTexture(GLuint texture, const std::string& path) {
    GLint width = 0;
    GLint height = 0;
    if (texture == 0 || path.empty()) {
        return false;
    }
    glBindTexture(GL_TEXTURE_2D, texture);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &height);
    std::vector<unsigned char> pixels(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glBindTexture(GL_TEXTURE_2D, 0);
    for (size_t i = 3; i < pixels.size(); i += 4) {
        pixels[i] = 255;
    }
    stbi_flip_vertically_on_write(1);
    const bool written = stbi_write_png(path.c_str(), width, height, 4, pixels.data(), width * 4) != 0;
    stbi_flip_vertically_on_write(0);
    return written;
}

}

void App::buildPictureScript(const std::string& path, const std::function<void(const std::string&)>& shot) {
    using Step = ShaderEditorUiTest::Step;
    ShaderEditorUiTest& t = interfaceTest_;
    const auto add = [&t](std::function<void()> act, int frames, std::function<bool()> until = nullptr) {
        t.steps.push_back(Step{std::move(act), std::move(until), frames, nullptr});
    };
    const auto problem = [this](const std::string& text) {
        interfaceTest_.items.push_back({"picture script", text, false});
        ++interfaceTest_.failed;
        logLine("Picture script: " + text);
    };
    const auto place = [problem](const std::string& label, const std::string& window, size_t index) {
        const std::vector<idaudit::Place> places = idaudit::placesOf(labelText(label), window);
        if (index >= places.size()) {
            problem("not on the screen: " + label + " in " + window);
            return ImVec2(-FLT_MAX, -FLT_MAX);
        }
        return ImVec2(places[index].x, places[index].y);
    };
    const auto pointAt = [&add](std::function<ImVec2()> where) {
        add([where = std::move(where)]() {
            const ImVec2 at = where();
            ImGui::GetIO().AddMousePosEvent(at.x, at.y);
        }, 4);
    };
    const auto press = [&add](const Words& words) {
        const int button = hasWord(words, "right") ? 1 : 0;
        const bool twice = hasWord(words, "double");
        const bool ctrl = hasWord(words, "ctrl");
        add([twice, ctrl]() {
            ImGui::GetIO().MouseDoubleClickTime = twice ? kDoubleClickSeconds : 0.0f;
            ImGui::GetIO().AddKeyEvent(ImGuiMod_Ctrl, ctrl);
        }, 2);
        for (int i = 0; i < (twice ? 2 : 1); ++i) {
            add([button]() { ImGui::GetIO().AddMouseButtonEvent(button, true); }, 2);
            add([button]() { ImGui::GetIO().AddMouseButtonEvent(button, false); }, 2);
        }
        add([]() {
            ImGui::GetIO().AddKeyEvent(ImGuiMod_Ctrl, false);
            ImGui::GetIO().MouseDoubleClickTime = 0.0f;
        }, kSettleFrames);
    };
    const auto labelled = [this, &add, place, pointAt](const Words& words) {
        const std::string label = wordAt(words, 1);
        const std::string window = wordAt(words, 2);
        const size_t index = static_cast<size_t>(std::max(numberAt(words, 3, 0.0f), 0.0f));
        add(nullptr, kLabelFrames, [label, window, index]() { return idaudit::placesOf(labelText(label), window).size() > index; });
        pointAt([place, label, window, index]() { return place(label, window, index); });
    };
    const auto inWindow = [problem](const Words& words) {
        return [problem, name = wordAt(words, 1), x = numberAt(words, 2, 0.0f), y = numberAt(words, 3, 0.0f)]() {
            if (name == "screen") {
                return ImVec2(x, y);
            }
            const ImGuiWindow* window = shownWindow(name);
            if (window == nullptr) {
                problem("no window: " + name);
                return ImVec2(-FLT_MAX, -FLT_MAX);
            }
            return ImVec2(window->Pos.x + x, window->Pos.y + y);
        };
    };
    const auto cell = [](const Words& words) {
        return [layer = static_cast<int>(numberAt(words, 1, 1.0f)) - 1, column = static_cast<int>(numberAt(words, 2, 1.0f)) - 1]() { return cellCentre(std::clamp(layer, 0, kLayerCount - 1), column); };
    };

    std::ifstream file(utf::toPath(path), std::ios::binary);
    if (!file) {
        problem("the file cannot be read: " + path);
    }
    std::string line;
    while (std::getline(file, line)) {
        const Words words = wordsOf(line);
        const std::string verb = wordAt(words, 0);
        if (verb.empty()) {
            continue;
        }
        if (verb == "wait") {
            add(nullptr, static_cast<int>(numberAt(words, 1, 1.0f)));
        } else if (verb == "seconds") {
            const auto end = std::make_shared<std::chrono::steady_clock::time_point>();
            const float seconds = numberAt(words, 1, 1.0f);
            add([end, seconds]() { *end = std::chrono::steady_clock::now() + std::chrono::milliseconds(static_cast<int>(seconds * 1000.0f)); }, 100000, [end]() { return std::chrono::steady_clock::now() >= *end; });
        } else if (verb == "open" || verb == "close") {
            add([this, problem, label = wordAt(words, 1), wanted = verb == "open"]() {
                for (const ToolWindow& window : toolWindows()) {
                    if (label == window.label) {
                        if (window.open != wanted) {
                            window.toggle();
                        }
                        return;
                    }
                }
                problem("unknown window: " + label);
            }, kSettleFrames);
        } else if (verb == "closeall") {
            add([this]() {
                if (ImGui::GetCurrentContext()->OpenPopupStack.Size > 0) {
                    ImGui::ClosePopupToLevel(0, true);
                }
                for (const ToolWindow& window : toolWindows()) {
                    if (window.open) {
                        window.toggle();
                    }
                }
                settingsOpen_ = false;
            }, kSettleFrames);
        } else if (verb == "settings") {
            add([this, page = static_cast<int>(numberAt(words, 1, 0.0f)), section = wordAt(words, 2), label = wordAt(words, 3)]() {
                if (section.empty()) {
                    openSettings(page);
                } else {
                    openSettingsAt(SettingsHit{page, section, label});
                }
            }, kSettleFrames);
        } else if (verb == "place") {
            add([name = wordAt(words, 1), x = numberAt(words, 2, 0.0f), y = numberAt(words, 3, 0.0f), width = numberAt(words, 4, 400.0f), height = numberAt(words, 5, 300.0f)]() {
                ImGui::SetWindowPos(name.c_str(), ImVec2(x, y));
                ImGui::SetWindowSize(name.c_str(), ImVec2(width, height));
                ImGui::SetWindowFocus(name.c_str());
            }, kSettleFrames);
        } else if (verb == "front") {
            add([name = wordAt(words, 1)]() { ImGui::SetWindowFocus(name.c_str()); }, kSettleFrames);
        } else if (verb == "scroll") {
            add([place, problem, name = wordAt(words, 1), label = wordAt(words, 2), above = numberAt(words, 3, 0.0f)]() {
                ImGuiWindow* window = shownWindow(name);
                if (window == nullptr) {
                    problem("no window: " + name);
                    return;
                }
                const std::vector<idaudit::Place> places = idaudit::placesOf(labelText(label), window->Name);
                if (places.empty()) {
                    problem("not on the screen: " + label + " in " + name);
                    return;
                }
                ImGui::SetScrollY(window, window->Scroll.y + places[0].y - window->Pos.y - above);
            }, kSettleFrames);
        } else if (verb == "scrollto") {
            add([problem, name = wordAt(words, 1), y = numberAt(words, 2, 0.0f)]() {
                if (ImGuiWindow* window = shownWindow(name)) {
                    ImGui::SetScrollY(window, y);
                } else {
                    problem("no window: " + name);
                }
            }, kSettleFrames);
        } else if (verb == "away") {
            pointAt([]() { return ImVec2(-FLT_MAX, -FLT_MAX); });
        } else if (verb == "point") {
            labelled(words);
        } else if (verb == "click") {
            labelled(words);
            press(words);
        } else if (verb == "pointat") {
            pointAt(inWindow(words));
        } else if (verb == "clickat") {
            pointAt(inWindow(words));
            press(words);
        } else if (verb == "pointcell") {
            pointAt(cell(words));
        } else if (verb == "clickcell") {
            pointAt(cell(words));
            press(words);
        } else if (verb == "hold" || verb == "release") {
            add([down = verb == "hold"]() { ImGui::GetIO().AddMouseButtonEvent(0, down); }, 3);
        } else if (verb == "wheel") {
            const float turn = numberAt(words, 1, 1.0f);
            for (int i = 0; i < static_cast<int>(std::fabs(turn)); ++i) {
                add([turn]() { ImGui::GetIO().AddMouseWheelEvent(0.0f, turn > 0.0f ? 1.0f : -1.0f); }, 2);
            }
        } else if (verb == "key") {
            std::string name = wordAt(words, 1);
            std::vector<ImGuiKey> chord;
            for (const auto& [prefix, mod] : {std::pair{"Ctrl+", ImGuiMod_Ctrl}, std::pair{"Shift+", ImGuiMod_Shift}, std::pair{"Alt+", ImGuiMod_Alt}}) {
                if (name.rfind(prefix, 0) == 0) {
                    chord.push_back(mod);
                    name.erase(0, std::strlen(prefix));
                }
            }
            chord.push_back(keyNamed(name));
            if (chord.back() == ImGuiKey_None) {
                problem("unknown key: " + wordAt(words, 1));
                continue;
            }
            add([chord]() {
                for (const ImGuiKey key : chord) {
                    ImGui::GetIO().AddKeyEvent(key, true);
                }
            }, 2);
            add([chord]() {
                for (auto key = chord.rbegin(); key != chord.rend(); ++key) {
                    ImGui::GetIO().AddKeyEvent(*key, false);
                }
            }, kSettleFrames);
        } else if (verb == "type") {
            add([text = inLanguage(wordAt(words, 1))]() { ImGui::GetIO().AddInputCharactersUTF8(text.c_str()); }, kSettleFrames);
        } else if (verb == "send") {
            add([this, problem, id = wordAt(words, 1), value = numberAt(words, 2, 1.0f)]() {
                if (!control_.fireTarget(id, value)) {
                    problem("unknown control: " + id);
                }
            }, kSettleFrames);
        } else if (verb == "size") {
            add([this, width = static_cast<int>(numberAt(words, 1, 1920.0f)), height = static_cast<int>(numberAt(words, 2, 1080.0f))]() { setPictureSize(width, height); }, kSettleFrames);
        } else if (verb == "output") {
            add([this, problem, name = wordAt(words, 1)]() {
                if (!writeTexture(engine_.outputTexture(), picturePath(name + ".png"))) {
                    problem("the output could not be saved: " + name);
                }
            }, 1);
        } else if (verb == "picture") {
            add([name = wordAt(words, 1)]() { writeAreas(name); }, 1);
            shot(wordAt(words, 1));
        } else {
            problem("unknown word: " + verb);
        }
    }
}

}
