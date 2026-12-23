#include "app/app.hpp"
#include "app/id_audit.hpp"
#include "app/settings_index.hpp"
#include "app/ui_common.hpp"
#include "core/i18n.hpp"
#include "core/log.hpp"
#include "render/output_keys.hpp"

#include <GLFW/glfw3.h>
#include <imgui_internal.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

namespace {

ImGuiWindow* settingsPageWindow() {
    const char* parent = "###settingsWindow/";
    for (ImGuiWindow* window : ImGui::GetCurrentContext()->Windows) {
        const char* found = std::strstr(window->Name, parent);
        if (found == nullptr) {
            continue;
        }
        const char* child = found + std::strlen(parent);
        if (std::strncmp(child, "settingsPage", std::strlen("settingsPage")) == 0 && std::strchr(child, '/') == nullptr) {
            return window;
        }
    }
    return nullptr;
}

std::string rectText(const ImRect& rect) {
    return std::to_string(static_cast<int>(rect.Min.x)) + "," + std::to_string(static_cast<int>(rect.Min.y)) + " to " + std::to_string(static_cast<int>(rect.Max.x)) + "," + std::to_string(static_cast<int>(rect.Max.y));
}

std::string placeText(const ImGuiWindow* window) {
    return window == nullptr ? std::string("missing") : rectText(window->Rect());
}

bool closeTo(const ImVec2& a, const ImVec2& b) {
    return std::fabs(a.x - b.x) < 1.5f && std::fabs(a.y - b.y) < 1.5f;
}

}

void App::buildSettingsTest(const std::function<void(const std::string&)>& shot) {
    using Step = ShaderEditorUiTest::Step;
    namespace sc = shortcuts;
    ShaderEditorUiTest& t = interfaceTest_;
    const auto record = [this](const std::string& name, bool passed, const std::string& detail) {
        interfaceTest_.items.push_back({name, detail, passed});
        interfaceTest_.failed += passed ? 0 : 1;
        logLine("Interface UI test " + name + ": " + (passed ? "passed" : "FAILED") + " (" + detail + ")");
    };
    const auto add = [&t](std::function<void()> act, int frames, std::function<void()> check = nullptr, std::function<bool()> until = nullptr) {
        Step step;
        step.act = std::move(act);
        step.frames = frames;
        step.until = std::move(until);
        step.check = std::move(check);
        t.steps.push_back(std::move(step));
    };
    const auto press = [&add](ImGuiKey key, bool ctrl, bool shift) {
        add([key, ctrl, shift]() {
            ImGuiIO& io = ImGui::GetIO();
            if (ctrl) {
                io.AddKeyEvent(ImGuiMod_Ctrl, true);
            }
            if (shift) {
                io.AddKeyEvent(ImGuiMod_Shift, true);
            }
            io.AddKeyEvent(key, true);
            io.AddKeyEvent(key, false);
            if (shift) {
                io.AddKeyEvent(ImGuiMod_Shift, false);
            }
            if (ctrl) {
                io.AddKeyEvent(ImGuiMod_Ctrl, false);
            }
        }, 5);
    };
    const auto type = [&add](const char* text) {
        add([text]() { ImGui::GetIO().AddInputCharactersUTF8(text); }, 5);
    };

    add([this]() {
        for (int layer = 0; layer < kLayerCount; ++layer) {
            engine_.clearLayer(layer);
        }
        engine_.setResolutionIndex(0);
        settings_.uiScale = 1.0f;
        settings_.uiAutoScale = false;
        settings_.uiKeyboardNav = false;
        shortcuts_.resetAll();
        shortcutCapture_ = -1;
        engine_.blackout = false;
        setLanguage(Language::English);
        resetWindowLayout();
        openSettings(SettingsAudio);
    }, 10, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###settingsWindow");
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        const bool inside = window != nullptr && window->Pos.x >= viewport->Pos.x && window->Pos.y >= viewport->Pos.y && window->Pos.x + window->Size.x <= viewport->Pos.x + viewport->Size.x + 1.0f && window->Pos.y + window->Size.y <= viewport->Pos.y + viewport->Size.y + 1.0f;
        record("settings: the window opens inside the main window and can be docked", inside && (window->Flags & ImGuiWindowFlags_NoDocking) == 0, placeText(window));
        record("settings: the Audio page is the first one", settingsPage_ == SettingsAudio, settingsPageInfo(settingsPage_).title);
    });

    const auto missing = std::make_shared<std::string>();
    const auto unknown = std::make_shared<std::string>();
    const auto labels = std::make_shared<std::vector<std::string>>();
    const auto sections = std::make_shared<std::vector<std::string>>();
    const auto counted = std::make_shared<int>(0);
    for (int page = 0; page < SettingsPageCount; ++page) {
        add([this, page, labels, sections]() {
            openSettings(page);
            labels->clear();
            sections->clear();
            ui::labelFinder.openAll = true;
            ui::labelFinder.seen = labels.get();
            ui::labelFinder.seenSections = sections.get();
        }, 8, [page, labels, sections, missing, unknown, counted]() {
            ui::labelFinder.openAll = false;
            ui::labelFinder.seen = nullptr;
            ui::labelFinder.seenSections = nullptr;
            const std::set<std::string> shown(labels->begin(), labels->end());
            const std::set<std::string> headers(sections->begin(), sections->end());
            std::set<std::string> listed;
            for (const SettingsEntry& entry : settingsIndex()) {
                if (entry.page != page) {
                    continue;
                }
                listed.insert(tr(entry.section));
                ++*counted;
                if (!entry.always) {
                    continue;
                }
                if (entry.section[0] != '\0' && headers.count(tr(entry.section)) == 0) {
                    *missing += std::string(settingsPageInfo(page).title) + ": section " + entry.section + "; ";
                } else if (entry.label != nullptr && shown.count(tr(entry.label)) == 0) {
                    *missing += std::string(settingsPageInfo(page).title) + ": " + entry.label + "; ";
                }
            }
            for (const std::string& header : headers) {
                if (page != SettingsShortcuts && page != SettingsReport && page != SettingsAbout && listed.count(header) == 0) {
                    *unknown += std::string(settingsPageInfo(page).title) + ": " + header + "; ";
                }
            }
        });
        shot("settings-page-" + std::to_string(page));
    }
    add(nullptr, 1, [record, missing, unknown, counted]() {
        if (!idaudit::compiledIn()) {
            return;
        }
        record("settings: every setting the search knows is on its page", missing->empty() && *counted > 100, missing->empty() ? std::to_string(*counted) + " entries" : *missing);
        record("settings: the search knows every section of every page", unknown->empty(), unknown->empty() ? "all found" : *unknown);
    });

    const char* second = std::getenv("NYREXVJ_UITEST_LANG");
    if (second != nullptr && *second != '\0') {
        const Language language = languageFromCode(second);
        for (int page = 0; page < SettingsPageCount; ++page) {
            add([this, page, language]() {
                setLanguage(language);
                openSettings(page);
            }, 4);
            shot(std::string("settings-") + second + "-page-" + std::to_string(page));
        }
        add([]() { setLanguage(Language::English); }, 4);
    }

    add([this]() {
        openSettings(SettingsGeneral);
        ImGui::SetWindowFocus("###settingsWindow");
    }, 6);
    press(ImGuiKey_F, true, false);
    type("vsync");
    add(nullptr, 3, [this, record]() {
        const bool hit = !settingsHits_.empty() && settingsHits_.front().label == tr("Sync to display refresh (VSync)");
        record("settings: Ctrl+F puts the cursor into the search and typing finds a single setting", std::string(settingsQuery_) == "vsync" && hit, std::string(settingsQuery_) + ", " + std::to_string(settingsHits_.size()) + " hits");
    });
    shot("settings-search-results");
    const auto jumped = [this]() { return ui::labelFinder.active && !settingsTargetScroll_ && settingsTargetFrames_ > 4; };
    press(ImGuiKey_Enter, false, false);
    add(nullptr, 40, [this, record]() {
        const ImGuiWindow* page = settingsPageWindow();
        const ImRect rect = ui::labelFinder.rect;
        const bool visible = page != nullptr && rect.GetHeight() > 1.0f && page->InnerRect.Contains(rect.GetCenter());
        record("settings: Enter opens the page of the hit, scrolls to it and marks it", settingsPage_ == SettingsOutput && ui::labelFinder.active && !settingsTargetScroll_ && visible, rectText(rect) + " in " + placeText(page));
    }, jumped);
    shot("settings-search-jump");
    add([this]() {
        SettingsHit hit;
        hit.page = SettingsPerformance;
        hit.section = tr("Render graph");
        hit.label = tr("Skip passes that only copy");
        openSettingsAt(hit);
    }, 40, [record]() {
        const ImGuiWindow* page = settingsPageWindow();
        const ImRect rect = ui::labelFinder.rect;
        record("settings: a hit in a closed section far down opens the section and scrolls to the setting", page != nullptr && rect.GetHeight() > 1.0f && page->InnerRect.Contains(rect.GetCenter()), rectText(rect) + " in " + placeText(page));
    }, jumped);
    shot("settings-search-closed-section");
    add([this]() {
        SettingsHit hit;
        hit.page = SettingsControl;
        hit.section = tr("Twitch chat");
        hit.label = tr("Let the chat trigger actions");
        openSettingsAt(hit);
    }, 40, [record]() {
        const ImGuiWindow* page = settingsPageWindow();
        const ImRect rect = ui::labelFinder.rect;
        record("settings: the jump also works on the long Control page", page != nullptr && rect.GetHeight() > 1.0f && page->InnerRect.Contains(rect.GetCenter()), rectText(rect) + " in " + placeText(page));
    }, jumped);
    add([this]() {
        settingsQuery_[0] = '\0';
        settingsTargetUntil_ = 0.0;
        settingsTargetFrames_ = 20;
    }, 4, [record]() { record("settings: the mark goes away again", !ui::labelFinder.active, ""); });

    add([this]() {
        settings_.audioGain = 3.0f;
        openSettings(SettingsAudio);
    }, 6);
    const auto pressReset = [&add]() {
        add([]() {
            if (ImGuiWindow* page = settingsPageWindow()) {
                ImGui::SetScrollY(page, 0.0f);
                ImGui::ActivateItemByID(page->GetID("###settingsReset"));
            }
        }, 6);
    };
    pressReset();
    add(nullptr, 1, [this, record]() { record("settings: Reset this page asks first and changes nothing yet", questionOpen_ && settings_.audioGain == 3.0f, question_.title); });
    shot("settings-reset-question");
    press(ImGuiKey_Escape, false, false);
    add(nullptr, 4, [this, record]() { record("settings: Esc closes the question without a change and leaves the settings open", !questionOpen_ && settingsOpen_ && settings_.audioGain == 3.0f, std::to_string(settings_.audioGain) + (settingsOpen_ ? ", window open" : ", window closed")); });
    pressReset();
    press(ImGuiKey_Enter, false, false);
    add(nullptr, 4, [this, record]() {
        const Settings fresh;
        record("settings: a yes puts the values of this page back", !questionOpen_ && settings_.audioGain == fresh.audioGain, std::to_string(settings_.audioGain));
    });

    const auto place = std::make_shared<ImRect>();
    add([]() {
        const ImVec2 origin = ImGui::GetMainViewport()->Pos;
        ImGui::SetWindowPos("###settingsWindow", ImVec2(origin.x + 120.0f, origin.y + 90.0f));
        ImGui::SetWindowSize("###settingsWindow", ImVec2(720.0f, 480.0f));
    }, 4, [place]() {
        if (const ImGuiWindow* window = ImGui::FindWindowByName("###settingsWindow")) {
            *place = window->Rect();
        }
    });
    add([this]() { settingsOpen_ = false; }, 4);
    add([this]() { openSettings(-1); }, 6, [place, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###settingsWindow");
        record("settings: the window opens again where it was and as large as it was", window != nullptr && closeTo(window->Rect().Min, place->Min) && closeTo(window->Rect().Max, place->Max), placeText(window) + ", before " + rectText(*place));
    });
    const auto cutOff = std::make_shared<std::string>();
    for (const float width : {420.0f, 560.0f, 760.0f}) {
        for (int page = 0; page < SettingsPageCount; ++page) {
            add([this, page, width]() {
                ImGui::SetWindowSize("###settingsWindow", ImVec2(width, 480.0f));
                openSettings(page);
                ui::labelFinder.openAll = true;
            }, 6, [page, width, cutOff]() {
                ui::labelFinder.openAll = false;
                const ImGuiWindow* window = settingsPageWindow();
                if (window == nullptr) {
                    *cutOff += std::string(settingsPageInfo(page).title) + ": no page; ";
                    return;
                }
                for (const std::string& label : idaudit::labelsPast(window->ID, window->WorkRect.Max.x + ImGui::GetStyle().ItemSpacing.x)) {
                    *cutOff += std::string(settingsPageInfo(page).title) + " at " + std::to_string(static_cast<int>(width)) + ": " + label + "; ";
                }
            });
        }
    }
    add(nullptr, 1, [record, cutOff]() {
        if (idaudit::compiledIn()) {
            record("settings: nothing sticks out of a page in a narrow window", cutOff->empty(), cutOff->empty() ? "three widths, every page" : *cutOff);
        }
    });
    add([this]() {
        ImGui::SetWindowSize("###settingsWindow", ImVec2(420.0f, 480.0f));
        openSettings(SettingsControl);
    }, 6);
    shot("settings-narrow");
    add([]() {
        const ImGuiWindow* browser = ImGui::FindWindowByName("###browser");
        if (browser != nullptr) {
            ImGui::DockBuilderDockWindow("###settingsWindow", browser->DockId);
        }
    }, 8, [record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###settingsWindow");
        const ImGuiWindow* browser = ImGui::FindWindowByName("###browser");
        record("settings: the window can sit in a dock next to the Browser", window != nullptr && browser != nullptr && window->DockId != 0 && window->DockId == browser->DockId, placeText(window));
    });
    shot("settings-docked");
    add([this]() { resetWindowLayout(); }, 10, [record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###settingsWindow");
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        record("settings: resetting the window layout puts the window back to its first place and size", window != nullptr && window->DockId == 0 && window->Size.x < viewport->Size.x * 0.75f && window->Pos.x > viewport->Pos.x + viewport->Size.x * 0.2f, placeText(window));
    });
    add([this]() { settingsOpen_ = false; }, 4);

    struct EditorWindow {
        const char* name;
        const char* id;
        std::function<void()> open;
        std::function<void()> close;
    };
    const std::array<EditorWindow, 5> editors = {{
        {"Clip Creator", "###creator", [this]() { openCreator(); }, [this]() { creatorOpen_ = false; }},
        {"node editor", "###nodeeditor", [this]() { openNodeEditorNew(); }, [this]() { nodesOpen_ = false; }},
        {"shader editor", "###shaderEditorWindow", [this]() { openShaderEditor(std::string()); }, [this]() { shaderEditor_.open = false; }},
        {"timeline", "###timeline", [this]() { timelineOpen_ = true; timelineFocus_ = true; }, [this]() { timelineOpen_ = false; }},
        {"pixel mapping", "###pixelWindow", [this]() { pixelsOpen_ = true; }, [this]() { pixelsOpen_ = false; }},
    }};
    const auto before = std::make_shared<std::array<int, kLayerCount>>();
    const auto playing = [this]() {
        std::array<int, kLayerCount> columns{};
        for (int layer = 0; layer < kLayerCount; ++layer) {
            columns[static_cast<size_t>(layer)] = engine_.comp.layers[static_cast<size_t>(layer)].activeColumn;
        }
        return columns;
    };
    for (const EditorWindow& editor : editors) {
        const std::string name = editor.name;
        const std::string id = editor.id;
        add(editor.open, 16);
        add([this, id, before, playing]() {
            ImGui::SetWindowFocus(id.c_str());
            engine_.blackout = false;
            *before = playing();
        }, 4);
        press(ImGuiKey_B, false, false);
        press(ImGuiKey_1, false, false);
        press(ImGuiKey_2, false, false);
        press(ImGuiKey_PageDown, false, false);
        press(ImGuiKey_Space, false, false);
        add(nullptr, 6, [this, name, id, before, playing, record]() {
            const ImGuiWindow* window = ImGui::FindWindowByName(id.c_str());
            const ImGuiWindow* focus = ImGui::GetCurrentContext()->NavWindow;
            record("live safety: single keys do nothing to the show while the " + name + " is in front", window != nullptr && window->Active && !engine_.blackout && playing() == *before, focus != nullptr ? std::string("focus in ") + focus->Name : "no focus");
        });
        press(ImGuiKey_B, true, true);
        add(nullptr, 2, [this, name, record]() { record("live safety: Ctrl+Shift+B turns the picture black while the " + name + " is in front", engine_.blackout, ""); });
        press(ImGuiKey_B, true, true);
        add([this, close = editor.close]() {
            close();
            engine_.blackout = false;
            ImGui::ClosePopupsOverWindow(nullptr, false);
        }, 6);
    }
    add([]() { ImGui::SetWindowFocus("###deck"); }, 4);
    press(ImGuiKey_B, false, false);
    add(nullptr, 2, [this, record]() { record("live safety: B turns the picture black while the deck is in front", engine_.blackout, ""); });
    press(ImGuiKey_B, false, false);
    const auto pressInOutput = [&add](int key) {
        add([key]() {
            const int scancode = glfwGetKeyScancode(key);
            outputKeyEvent(nullptr, key, scancode, GLFW_PRESS, 0);
            outputKeyEvent(nullptr, key, scancode, GLFW_RELEASE, 0);
        }, 5);
    };
    pressInOutput(GLFW_KEY_B);
    add(nullptr, 2, [this, record]() { record("live safety: a key that an output window gets reaches the program", engine_.blackout, ""); });
    pressInOutput(GLFW_KEY_B);
    add([this]() { openSettings(SettingsAudio); }, 5);
    press(ImGuiKey_F, true, false);
    const auto typing = std::make_shared<bool>(false);
    add([typing]() { *typing = ImGui::GetIO().WantTextInput; }, 1);
    pressInOutput(GLFW_KEY_B);
    add(nullptr, 2, [this, typing, record]() { record("live safety: a key in an output window acts although the cursor was in a text field", *typing && engine_.blackout, *typing ? "typing before" : "no text field"); });
    pressInOutput(GLFW_KEY_B);
    add([this]() {
        openSettings(SettingsShortcuts);
        engine_.blackout = false;
    }, 6);
    add([this]() { shortcutCapture_ = static_cast<int>(sc::Action::Tap); }, 3);
    press(ImGuiKey_Escape, false, false);
    add(nullptr, 2, [this, record]() { record("settings: Esc ends the recording of a key and leaves the window open", shortcutCapture_ < 0 && settingsOpen_, settingsOpen_ ? "open" : "closed"); });
    add([this]() { shortcutCapture_ = static_cast<int>(sc::Action::Tap); }, 3);
    add([this]() { settingsOpen_ = false; }, 4);
    press(ImGuiKey_B, true, true);
    add(nullptr, 2, [this, record]() { record("live safety: Blackout works after the settings were closed while they waited for a key", shortcutCapture_ < 0 && engine_.blackout, ""); });
    press(ImGuiKey_B, true, true);
    add([this]() {
        engine_.blackout = false;
        uiLockPin_ = "1234";
        uiLocked_ = true;
        ImGui::GetIO().AddKeyEvent(ImGuiKey_B, true);
        ImGui::GetIO().AddKeyEvent(ImGuiKey_B, false);
    }, 6, [this, record]() {
        record("live safety: no key reaches the show while the interface is locked", uiLocked_ && !engine_.blackout, "");
        uiLocked_ = false;
        uiLockPin_.clear();
        ImGui::ClosePopupsOverWindow(nullptr, false);
    });
    const auto secondColumn = [playing]() {
        const std::array<int, kLayerCount> columns = playing();
        return std::find(columns.begin(), columns.end(), 1) != columns.end();
    };
    const auto secondCell = std::make_shared<int>(-1);
    add([this, secondCell]() {
        Layer& layer = engine_.comp.layers[0];
        *secondCell = layer.cells[1];
        layer.setCell(1, std::max(*secondCell, 0));
        ImGui::SetWindowFocus("###deck");
    }, 4);
    press(ImGuiKey_2, false, false);
    add(nullptr, 60, [secondColumn, record]() { record("live safety: the key 2 plays column 2 while the deck is in front", secondColumn(), ""); }, secondColumn);
    add([this]() {
        for (int layer = 0; layer < kLayerCount; ++layer) {
            engine_.clearLayer(layer);
        }
        ImGui::SetWindowFocus(nullptr);
    }, 4);
    press(ImGuiKey_2, false, false);
    add(nullptr, 60, [this, secondColumn, secondCell, record]() {
        const ImGuiWindow* focus = ImGui::GetCurrentContext()->NavWindow;
        record("live safety: the key 2 also plays column 2 when no window has the focus, as after a start", secondColumn() && focus == nullptr, focus != nullptr ? std::string("focus in ") + focus->Name : "no focus");
        engine_.clearLayer(0);
        engine_.comp.layers[0].setCell(1, *secondCell);
    }, secondColumn);

    add([this]() {
        openSettings(SettingsShortcuts);
        sc::Binding none;
        for (int column = 0; column < sc::kColumnKeyCount; ++column) {
            shortcuts_.set(sc::columnAction(column), none);
        }
    }, 5);
    shot("settings-shortcuts-top");
    add([this, before, playing]() {
        settingsOpen_ = false;
        ImGui::SetWindowFocus("###deck");
        *before = playing();
    }, 5);
    press(ImGuiKey_1, false, false);
    add(nullptr, 6, [before, playing, record]() { record("live safety: with the column keys off a digit does nothing", playing() == *before, ""); });
    add([this]() { shortcuts_.resetAll(); }, 3);

    add([this]() { outputs_.openWindowed(0, window_); }, 8);
    press(ImGuiKey_F8, false, false);
    add(nullptr, 3, [this, record]() { record("live safety: F8 asks before it closes the outputs", questionOpen_ && outputs_.anyOpen(), question_.title); });
    shot("question-close-outputs");
    press(ImGuiKey_Escape, false, false);
    add(nullptr, 4, [this, record]() { record("live safety: Cancel keeps the outputs open", !questionOpen_ && outputs_.anyOpen(), ""); });
    add([this]() { settings_.uiKeyboardNav = true; }, 3);
    press(ImGuiKey_F8, false, false);
    press(ImGuiKey_RightArrow, false, false);
    press(ImGuiKey_Enter, false, false);
    add(nullptr, 4, [this, record]() {
        record("live safety: with keyboard navigation Enter on Cancel is a no", !questionOpen_ && outputs_.anyOpen(), outputs_.anyOpen() ? "open" : "closed");
        settings_.uiKeyboardNav = false;
    });
    add(nullptr, 3);
    press(ImGuiKey_F8, false, false);
    press(ImGuiKey_Enter, false, false);
    add(nullptr, 6, [this, record]() { record("live safety: after a yes the outputs are closed", !outputs_.anyOpen(), ""); });

    add([this]() {
        notices_.clear();
        warningText_.clear();
        for (int i = 0; i < 25; ++i) {
            toast("Test message " + std::to_string(i));
        }
        warn("Test warning about a file that could not be written", "test");
    }, 3, [this, record]() {
        record("messages: the last 20 messages are kept, the newest first", notices_.size() == 20 && notices_.front().warning && notices_.back().text == "Test message 6", std::to_string(notices_.size()) + ", oldest " + (notices_.empty() ? std::string() : notices_.back().text));
        toastUntil_ = 0.0;
    });
    add([this]() { messagesOpen_ = true; }, 6, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###messagesWindow");
        record("messages: a warning stays until it is closed and the list of messages opens", warningText_.rfind("Test warning", 0) == 0 && window != nullptr && window->Active, placeText(window));
    });
    shot("messages-list");
    add([this]() { warningOver("other", "Something else is fine"); }, 2, [this, record]() { record("messages: good news about something else keeps the warning", !warningText_.empty(), warningText_); });
    add([this]() { warningOver("test", "The file could be written"); }, 2, [this, record]() {
        record("messages: a warning goes away when its problem is over", warningText_.empty(), warningText_);
        messagesOpen_ = false;
        notices_.clear();
        toastUntil_ = 0.0;
    });

    const auto problems = std::make_shared<std::string>();
    const std::vector<ToolWindow> windows = toolWindows();
    for (size_t i = 0; i < windows.size(); ++i) {
        if (!windows[i].inMenu) {
            continue;
        }
        const std::string name = windows[i].label;
        add([this, i]() {
            const std::vector<ToolWindow> now = toolWindows();
            if (!now[i].open) {
                now[i].toggle();
            }
        }, 4, [this, i, name, problems]() {
            const std::vector<ToolWindow> now = toolWindows();
            if (!now[i].open) {
                *problems += name + " did not open; ";
            } else {
                now[i].toggle();
            }
        });
        add(nullptr, 2, [this, i, name, problems]() {
            if (toolWindows()[i].open) {
                *problems += name + " did not close; ";
            }
        });
    }
    add(nullptr, 1, [record, problems]() { record("window menu: every window opens and closes", problems->empty(), problems->empty() ? "all of them" : *problems); });

    add([this]() { paletteRequest_ = true; }, 5);
    type("beat sens");
    add(nullptr, 4);
    shot("find-action-setting");
    press(ImGuiKey_Enter, false, false);
    add(nullptr, 10, [this, record]() { record("find action: a single setting opens on its page", settingsOpen_ && settingsPage_ == SettingsAudio, settingsPageInfo(settingsPage_).title); });
    add([this]() {
        settingsOpen_ = false;
        paletteRequest_ = true;
    }, 5);
    type("schedule");
    press(ImGuiKey_Enter, false, false);
    add(nullptr, 6, [this, record]() {
        record("find action: a window opens by its name", scheduleOpen_, "");
        paletteRequest_ = true;
    });
    add(nullptr, 5);
    type("schedule");
    press(ImGuiKey_Enter, false, false);
    add(nullptr, 6, [this, record]() {
        const ImGuiWindow* window = ImGui::GetCurrentContext()->NavWindow;
        record("find action: a window that is open already comes to the front", scheduleOpen_ && window != nullptr && std::strstr(window->Name, tr("Show schedule")) != nullptr, window != nullptr ? window->Name : "no focus");
        scheduleOpen_ = false;
    });

    if (idaudit::compiledIn()) {
        add(nullptr, 1, [record]() { record("settings: no two items in one window shared an ID", idaudit::duplicates().empty(), idaudit::duplicates().empty() ? std::to_string(idaudit::itemsSeen()) + " items" : idaudit::summary(10)); });
    }
    add([this]() {
        shortcuts_.resetAll();
        saveShortcuts();
        engine_.blackout = false;
        settingsOpen_ = false;
        resetWindowLayout();
        saveSettings(settings_);
    }, 6);
}

}
