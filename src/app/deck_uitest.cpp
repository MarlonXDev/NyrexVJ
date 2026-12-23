#include "app/app.hpp"

#include "app/deck_bar_probe.hpp"
#include "app/ui_common.hpp"
#include "core/composition_shape.hpp"
#include "core/log.hpp"
#include "core/preset.hpp"
#include "core/utf.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"

#include <imgui.h>
#include <imgui_internal.h>
#include <stb_image_write.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

namespace {

namespace fs = std::filesystem;

constexpr const char* kShow = "Bühne Uitest";
constexpr const char* kFullShow = "Volle Show Uitest";

struct DeckTestState {
    std::unique_ptr<Composition> saved;
    std::string loadedShow;
    bool singleClick = false;
    int clip = -1;
    int clipBefore = -1;
    std::string filter;
    float doubleClickTime = 0.3f;
    std::pair<int, int> masterEffects{0, 0};
};

int effectsIn(const EffectChain& chain) {
    return static_cast<int>(std::count_if(chain.begin(), chain.end(), [](const EffectSlot& slot) { return slot.effect >= 0; }));
}

ImVec2 cellAt(int layer, int column) {
    const float pitch = g_deckGridProbe.cellW + 3.0f * ui::scale();
    return ImVec2(g_deckGridProbe.firstLeft + pitch * static_cast<float>(column) + g_deckGridProbe.cellW * 0.6f, g_deckGridProbe.rowTop[static_cast<size_t>(layer)] + g_deckGridProbe.cellH * 0.4f);
}

ImVec2 browserRow(float top) {
    const ImGuiWindow* browser = ImGui::FindWindowByName("###browser");
    return ImVec2(browser != nullptr ? browser->Pos.x + 40.0f * ui::scale() : 0.0f, top + ImGui::GetTextLineHeight() * 0.5f);
}

void scrollBrowserTo(float row) {
    if (ImGuiWindow* browser = ImGui::FindWindowByName("###browser")) {
        ImGui::SetScrollY(browser, std::max(row - browser->Pos.y + browser->Scroll.y - 200.0f, 0.0f));
    }
}

bool popupOpen(const char* text) {
    for (const ImGuiPopupData& popup : ImGui::GetCurrentContext()->OpenPopupStack) {
        if (popup.Window != nullptr && std::string(popup.Window->Name).find(text) != std::string::npos) {
            return true;
        }
    }
    return false;
}

const ImGuiWindow* windowNamed(const char* text) {
    for (const ImGuiWindow* window : ImGui::GetCurrentContext()->Windows) {
        if (window->Active && std::string(window->Name).find(text) != std::string::npos) {
            return window;
        }
    }
    return nullptr;
}

void writePicture(const fs::path& file, int shade) {
    std::vector<unsigned char> pixels(32u * 18u * 3u, static_cast<unsigned char>(shade));
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    stbi_write_png(utf::fromPath(file).c_str(), 32, 18, 3, pixels.data(), 32 * 3);
}

}

void App::buildDeckTest(const std::function<void(const std::string&)>& shot) {
    using Step = ShaderEditorUiTest::Step;
    ShaderEditorUiTest& t = interfaceTest_;
    const auto state = std::make_shared<DeckTestState>();
    const auto record = [this](const std::string& name, bool passed, const std::string& detail) {
        interfaceTest_.items.push_back({"deck: " + name, detail, passed});
        interfaceTest_.failed += passed ? 0 : 1;
        logLine("Interface UI test deck: " + name + ": " + (passed ? "passed" : "FAILED") + " (" + detail + ")");
    };
    const auto add = [&t](std::function<void()> act, int frames, std::function<bool()> until = nullptr, std::function<void()> check = nullptr) {
        t.steps.push_back(Step{std::move(act), std::move(until), frames, std::move(check)});
    };
    const auto keys = [](bool shift, bool ctrl) {
        ImGuiIO& io = ImGui::GetIO();
        io.AddKeyEvent(ImGuiMod_Shift, shift);
        io.AddKeyEvent(ImGuiMod_Ctrl, ctrl);
    };
    const auto press = [&add, keys](ImGuiKey key, bool ctrl) {
        add([key, ctrl, keys]() {
            keys(false, ctrl);
            ImGui::GetIO().AddKeyEvent(key, true);
        }, 2);
        add([key, keys]() {
            ImGui::GetIO().AddKeyEvent(key, false);
            keys(false, false);
        }, 4);
    };
    const auto click = [&add, keys](std::function<ImVec2()> where, int button, int times, bool shift, bool ctrl) {
        add([where, shift, ctrl, keys]() {
            keys(shift, ctrl);
            const ImVec2 p = where();
            ImGui::GetIO().AddMousePosEvent(p.x, p.y);
        }, 3);
        for (int i = 0; i < times; ++i) {
            add([button]() { ImGui::GetIO().AddMouseButtonEvent(button, true); }, 1);
            add([button]() { ImGui::GetIO().AddMouseButtonEvent(button, false); }, 1);
        }
        add([keys]() { keys(false, false); }, 6);
        add([]() {
            ImGuiIO& io = ImGui::GetIO();
            io.AddMousePosEvent(io.MousePos.x + 12.0f, io.MousePos.y + 1.0f);
        }, 3);
    };
    const auto drag = [&add, &shot, keys](std::pair<int, int> from, std::pair<int, int> to, bool ctrl, const std::string& picture) {
        add([from]() {
            const ImVec2 p = cellAt(from.first, from.second);
            ImGui::GetIO().AddMousePosEvent(p.x, p.y);
        }, 3);
        add([]() { ImGui::GetIO().AddMouseButtonEvent(0, true); }, 2);
        for (int i = 1; i <= 5; ++i) {
            add([from, to, i]() {
                const ImVec2 a = cellAt(from.first, from.second);
                const ImVec2 b = cellAt(to.first, to.second);
                const float u = static_cast<float>(i) / 5.0f;
                ImGui::GetIO().AddMousePosEvent(a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u);
            }, 2);
        }
        add([ctrl, keys]() { keys(false, ctrl); }, 3);
        if (!picture.empty()) {
            shot(picture);
        }
        add([]() { ImGui::GetIO().AddMouseButtonEvent(0, false); }, 3);
        add([keys]() { keys(false, false); }, 3);
    };
    const auto cells = [this]() {
        std::string text;
        for (const Layer& layer : engine_.comp.layers) {
            for (int c = 0; c < 6; ++c) {
                text += std::to_string(layer.cells[static_cast<size_t>(c)]) + " ";
            }
            text += "| ";
        }
        return text;
    };

    add([this, state]() {
        state->saved = std::make_unique<Composition>(engine_.comp);
        state->loadedShow = loadedShow_;
        state->singleClick = settings_.browserSingleClick;
        settings_.browserSingleClick = false;
        state->doubleClickTime = ImGui::GetIO().MouseDoubleClickTime;
        ImGui::GetIO().MouseDoubleClickTime = 4.0f;
        auto fresh = std::make_unique<Composition>();
        fresh->name = "Uitest";
        fresh->layers[2].setCell(0, 1);
        fresh->layers[2].notes[0] = "Intro";
        fresh->layers[2].playback[0].speed = 1.5f;
        fresh->layers[1].setCell(1, 2);
        fresh->layers[0].setCell(3, 3);
        fresh->deckUsed[1] = true;
        engine_.applyComposition(*fresh);
        history_.reset(engine_.comp);
        loadedShow_.clear();
        cellSelection_.clear();
        selectedLayer_ = 0;
        selectedColumn_ = 0;
        needsLayout_ = true;
        ImGui::SetWindowFocus("###deck");
    }, 30);

    click([]() { return cellAt(2, 0); }, 0, 1, false, true);
    click([]() { return cellAt(1, 1); }, 0, 1, true, true);
    press(ImGuiKey_C, true);
    add(nullptr, 2, nullptr, [this, record, cells]() {
        record("two cells are selected and copied", cellSelection_.size() == 2 && clipboardKind() == editclip::Kind::Cells, std::to_string(cellSelection_.size()) + ", " + cells());
    });
    shot("deck-two-cells-selected");
    add([this]() { engine_.requestSwitchDeck(1); }, 60, [this]() { return engine_.comp.activeDeck == 1 && !engine_.transitioning(); });
    click([]() { return cellAt(3, 2); }, 0, 1, false, true);
    press(ImGuiKey_V, true);
    add(nullptr, 2, nullptr, [this, record, cells]() {
        const auto& layers = engine_.comp.layers;
        record("the copied cells are pasted into another deck with their settings", engine_.comp.activeDeck == 1 && layers[3].cells[2] == 1 && layers[2].cells[3] == 2 && layers[3].notes[2] == "Intro" && layers[3].playback[2].speed == 1.5f, cells());
    });
    press(ImGuiKey_Delete, false);
    add(nullptr, 2, nullptr, [this, record, cells]() {
        record("Delete clears the selected cells", engine_.comp.layers[3].cells[2] < 0 && engine_.comp.layers[2].cells[3] < 0, cells());
    });
    press(ImGuiKey_Z, true);
    add(nullptr, 2, nullptr, [this, record, cells]() {
        record("undo brings the cleared cells back", engine_.comp.layers[3].cells[2] == 1 && engine_.comp.layers[2].cells[3] == 2, cells());
    });
    click([]() { return cellAt(3, 2); }, 0, 1, false, true);
    drag({3, 2}, {2, 3}, false, "deck-drag-swap");
    add(nullptr, 2, nullptr, [this, record, cells]() {
        const auto& layers = engine_.comp.layers;
        record("dragging a cell onto a filled cell swaps both", layers[3].cells[2] == 2 && layers[2].cells[3] == 1 && layers[2].notes[3] == "Intro" && layers[3].notes[2].empty(), cells());
    });
    drag({2, 3}, {3, 2}, true, "deck-drag-copy");
    add(nullptr, 2, nullptr, [this, record, cells]() {
        record("dragging with Ctrl copies the clip", engine_.comp.layers[3].cells[2] == 1 && engine_.comp.layers[2].cells[3] == 1, cells());
    });
    click([]() { return cellAt(2, 3); }, 1, 1, false, false);
    shot("deck-cell-menu");
    add([this]() {
        if (ImGui::GetCurrentContext()->OpenPopupStack.Size > 0) {
            ImGui::ClosePopupToLevel(0, false);
        }
        renameCell_ = media::Cell{2, 3};
        utf::copyTo(cellName_, "Übergang für die Bühne");
        renameCellRequested_ = true;
    }, 6);
    shot("deck-cell-rename");
    press(ImGuiKey_Enter, false);
    add(nullptr, 2, nullptr, [this, record]() {
        const std::string label = engine_.comp.layers[2].labelFor(3, clipLibrary()[1].name);
        record("a cell gets its own name", label == "Übergang für die Bühne", label);
    });
    add([this]() {
        engine_.comp.layers[2].playback[3].speed = 0.5f;
        replaceCell_ = media::Cell{2, 3};
        replaceCellRequested_ = true;
    }, 6);
    shot("deck-clip-replace");
    press(ImGuiKey_Enter, false);
    add(nullptr, 2, nullptr, [this, record, cells]() {
        record("replacing a clip keeps the settings of the cell", engine_.comp.layers[2].cells[3] != 1 && engine_.comp.layers[2].cells[3] >= 0 && engine_.comp.layers[2].playback[3].speed == 0.5f, cells());
    });

    add([this]() {
        engine_.comp.animations.clear();
        TargetAnimation item;
        item.target = "layer/3/opacity";
        item.anim.source = AnimTime;
        item.anim.seconds = 0.5f;
        engine_.comp.animations.push_back(item);
        history_.checkpoint(engine_.comp);
        engine_.comp.layers[0].speed = 2.0f;
    }, 60);
    press(ImGuiKey_Z, true);
    add(nullptr, 60, nullptr, [this, record]() {
        record("undo works while an animation runs and redo stays", engine_.comp.layers[0].speed == 1.0f && history_.canRedo(), "speed " + std::to_string(engine_.comp.layers[0].speed) + ", redo " + std::to_string(history_.redoCount()));
        engine_.comp.animations.clear();
    });

    add([]() { ImGui::SetWindowFocus("###deck"); }, 4);
    press(ImGuiKey_S, true);
    add(nullptr, 4, nullptr, [record]() { record("Ctrl+S asks for a name the first time", popupOpen("###saveShow"), ""); });
    add([]() { ImGui::GetIO().AddInputCharactersUTF8(kShow); }, 4);
    shot("deck-save-show");
    press(ImGuiKey_Enter, false);
    add(nullptr, 200, [this]() { return userPresetExists(kShow) && !showSaveJob_.valid(); }, [this, record]() {
        record("the show is saved under this name", userPresetExists(kShow) && loadedShow_ == kShow, toastText_);
    });
    add([this]() { engine_.comp.layers[0].opacity = 0.35f; }, 4);
    press(ImGuiKey_S, true);
    add(nullptr, 200, [this]() { return !showSaveJob_.valid(); }, [this, record]() {
        auto loaded = std::make_unique<Composition>();
        std::string error;
        const bool read = loadUserPreset(kShow, *loaded, error);
        record("Ctrl+S then saves without a question", read && !popupOpen("###saveShow") && loaded->layers[0].opacity == 0.35f, error);
    });

    add([this]() {
        focusTab_ = 0;
        focusTabAge_ = 0;
        engine_.comp.layers[0].opacity = 0.9f;
        ImGui::SetWindowFocus("###browser");
    }, 12);
    add([]() { scrollBrowserTo(g_browserProbe.factoryRow); }, 6);
    click([]() { return browserRow(g_browserProbe.factoryRow); }, 0, 1, false, false);
    add(nullptr, 2, nullptr, [this, record]() {
        record("one click on a look only selects it", factoryPicked_ == 0 && engine_.comp.layers[0].opacity == 0.9f, "look " + std::to_string(factoryPicked_) + ", opacity " + std::to_string(engine_.comp.layers[0].opacity) + ", row at " + std::to_string(g_browserProbe.factoryRow));
    });
    add([this]() { prepareDeckNumber(0); }, 20);
    click([]() { return ImVec2(g_deckBarProbe.plusX + 8.0f, g_deckBarProbe.plusY + 8.0f); }, 0, 1, false, false);
    add(nullptr, 20, nullptr, [this, record]() {
        record("the plus button makes a new deck to prepare and leaves the deck on air", engine_.comp.activeDeck == 1 && engine_.preparedDeck() == 2 && engine_.comp.layers[0].opacity == 0.9f, "deck " + std::to_string(engine_.comp.activeDeck + 1) + " on air, deck " + std::to_string(engine_.preparedDeck() + 1) + " prepared");
        ImGui::SetWindowFocus("###browser");
    });
    add([]() { scrollBrowserTo(g_browserProbe.factoryRow); }, 6);
    click([]() { return browserRow(g_browserProbe.factoryRow); }, 0, 2, false, false);
    add(nullptr, 6, nullptr, [this, record, cells]() {
        const std::array<Layer, kLayerCount>& prepared = engine_.comp.decks[2].layers;
        const bool filled = std::any_of(prepared.begin(), prepared.end(), [](const Layer& layer) { return std::any_of(layer.cells.begin(), layer.cells.end(), [](int cell) { return cell >= 0; }); });
        record("a double click on a look fills the prepared deck, not the one on air", filled && engine_.comp.activeDeck == 1 && engine_.comp.layers[0].opacity == 0.9f && engine_.comp.layers[3].cells[2] == 1, cells());
    });
    add([this, state]() {
        state->masterEffects = {effectsIn(engine_.comp.master.fx), effectsIn(engine_.comp.decks[2].master.fx)};
        addEffectToMaster(0);
    }, 4, nullptr, [this, state, record]() {
        const std::pair<int, int> now{effectsIn(engine_.comp.master.fx), effectsIn(engine_.comp.decks[2].master.fx)};
        record("an effect for the master goes to the prepared deck", now.first == state->masterEffects.first && now.second == state->masterEffects.second + 1, std::to_string(now.first) + " on air, " + std::to_string(now.second) + " prepared");
    });
    shot("deck-look-while-preparing");
    add([this]() {
        engine_.prepareDeck(-1);
        engine_.removeDeck(2);
        history_.reset(engine_.comp);
    }, 6);
    add([]() { scrollBrowserTo(g_browserProbe.presetRow); }, 6);
    click([]() { return browserRow(g_browserProbe.presetRow); }, 0, 1, false, false);
    add(nullptr, 2, nullptr, [this, record]() {
        record("one click on a preset only selects it", selectedUserPreset_ == kShow && engine_.comp.layers[0].opacity == 0.9f, selectedUserPreset_);
        loadedShow_.clear();
        engine_.comp.notes = "Before";
    });
    shot("deck-presets");
    click([]() { return browserRow(g_browserProbe.presetRow); }, 0, 2, false, false);
    add(nullptr, 2, nullptr, [this, record]() {
        record("a double click loads the preset", engine_.comp.layers[0].opacity == 0.35f && loadedShow_ == kShow, std::to_string(engine_.comp.layers[0].opacity));
    });
    add([this]() { undoEdit(); }, 4, nullptr, [this, record]() {
        record("undoing the load brings the whole show back that was open, with its own file for Ctrl+S", engine_.comp.layers[0].opacity == 0.9f && engine_.comp.notes == "Before" && loadedShow_.empty(), engine_.comp.notes + " " + loadedShow_);
    });
    add([this]() { redoEdit(); }, 4, nullptr, [this, record]() {
        record("redoing the load leads back to its file", engine_.comp.layers[0].opacity == 0.35f && engine_.comp.notes != "Before" && loadedShow_ == kShow, engine_.comp.notes + " " + loadedShow_);
        presetToDelete_ = kShow;
    });
    add(nullptr, 6);
    shot("deck-delete-preset");
    add(nullptr, 1, nullptr, [record]() {
        record("deleting a preset asks first", popupOpen("###deletePreset") && userPresetExists(kShow), "");
        deleteUserPreset(kShow);
        std::string restored;
        const bool back = restoreTrashedPreset(kShow, restored);
        record("a deleted preset comes back from the trash", back && userPresetExists(kShow), restored);
    });
    press(ImGuiKey_Escape, false);
    add(nullptr, 2, nullptr, [this, record]() { record("Esc closes the question", !popupOpen("###deletePreset") && presetToDelete_.empty(), ""); });

    click([]() { return browserRow(g_browserProbe.presetRow + ImGui::GetTextLineHeightWithSpacing()); }, 0, 1, false, false);
    add(nullptr, 1, nullptr, [record]() { record("the trash opens and lists what was deleted", popupOpen("##Popup"), ""); });
    shot("deck-preset-trash");
    click([]() { return ImVec2(200.0f, 800.0f); }, 0, 1, false, false);
    click([]() { return browserRow(g_browserProbe.presetRow - ImGui::GetFrameHeightWithSpacing() - ImGui::GetTextLineHeightWithSpacing()); }, 0, 1, false, false);
    add(nullptr, 1, nullptr, [this, record]() { record("filling all decks with looks asks first", popupOpen("##Popup") && engine_.comp.name == kShow, engine_.comp.name); });
    shot("deck-factory-bank-question");
    click([]() { return ImVec2(200.0f, 800.0f); }, 0, 1, false, false);

    add([this]() {
        engine_.comp.master.columnNames[2] = "Opener";
        engine_.comp.master.columnPlan[2] = 21 * 60 + 1;
        engine_.comp.decks[0].master.columnPlan[0] = 23 * 60 + 31;
        engine_.comp.decks[0].master.columnNames[0] = "Closing";
        findInDecksOpen_ = true;
        utf::copyTo(findInDecksQuery_, clipLibrary()[1].name);
        scheduleOpen_ = true;
    }, 8);
    add([]() {
        const ImVec2 origin = ImGui::GetMainViewport()->Pos;
        ImGui::SetWindowPos("###findInDecksWindow", ImVec2(origin.x + 560.0f, origin.y + 60.0f));
        ImGui::SetWindowSize("###findInDecksWindow", ImVec2(420.0f, 260.0f));
        ImGui::SetWindowPos("###showScheduleWindow", ImVec2(origin.x + 60.0f, origin.y + 60.0f));
        ImGui::SetWindowSize("###showScheduleWindow", ImVec2(460.0f, 260.0f));
        ImGui::SetWindowFocus("###findInDecksWindow");
    }, 8);
    click([]() {
        const ImGuiWindow* list = windowNamed("findInDecksList");
        return list != nullptr ? ImVec2(list->Pos.x + 60.0f, list->Pos.y + ImGui::GetTextLineHeight() * 0.6f) : ImVec2(0.0f, 0.0f);
    }, 0, 1, false, false);
    add(nullptr, 40, nullptr, [this, record]() {
        record("finding a clip in another deck selects it and leaves the live deck alone", findInDecksPick_.deck == 0 && engine_.comp.activeDeck == 1, "found in deck " + std::to_string(findInDecksPick_.deck + 1) + ", live deck " + std::to_string(engine_.comp.activeDeck + 1));
        record("the head of a planned column shows its whole time", !g_deckGridProbe.plannedTimeCut, "");
    });
    shot("deck-find-and-schedule");
    add([this]() {
        Layer& layer = engine_.comp.layers[2];
        layer.labels.set(3, "Übergang für die Bühne", clipLibrary()[static_cast<size_t>(layer.cells[3])].name);
        utf::copyTo(findInDecksQuery_, "ubergang buhne");
    }, 6);
    click([]() {
        const ImGuiWindow* list = windowNamed("findInDecksList");
        return list != nullptr ? ImVec2(list->Pos.x + 60.0f, list->Pos.y + ImGui::GetTextLineHeight() * 0.6f) : ImVec2(0.0f, 0.0f);
    }, 0, 1, false, false);
    add(nullptr, 4, nullptr, [this, record]() {
        record("a clip is found by the name that its cell got", findInDecksPick_.deck == 1 && findInDecksPick_.layer == 2 && findInDecksPick_.column == 3, "deck " + std::to_string(findInDecksPick_.deck + 1) + ", layer " + std::to_string(findInDecksPick_.layer + 1) + ", column " + std::to_string(findInDecksPick_.column + 1));
    });
    add([this]() {
        findInDecksOpen_ = false;
        findInDecksQuery_[0] = '\0';
        scheduleOpen_ = false;
    }, 4);

    add([this, state]() {
        focusTab_ = 1;
        focusTabAge_ = 0;
        libraryMode_ = 0;
        state->filter = libraryFilter_;
        state->clip = 4;
        utf::copyTo(libraryFilter_, clipLibrary()[4].name);
        g_browserProbe.clip = state->clip;
        g_browserProbe.clipX = 0.0f;
        selectedLayer_ = 0;
        selectedColumn_ = 5;
        state->clipBefore = engine_.comp.layers[0].cells[5];
        ImGui::SetWindowFocus("###browser");
    }, 20);
    click([]() { return ImVec2(g_browserProbe.clipX, g_browserProbe.clipY); }, 0, 1, false, false);
    add(nullptr, 2, nullptr, [this, state, record, cells]() {
        record("one click on a clip in the library only selects it", g_browserProbe.clipX > 0.0f && selectedLibraryClip_ == state->clip && engine_.comp.layers[0].cells[5] == state->clipBefore, cells());
    });
    shot("deck-library");
    click([]() { return ImVec2(g_browserProbe.clipX, g_browserProbe.clipY); }, 0, 2, false, false);
    add(nullptr, 2, nullptr, [this, state, record, cells]() {
        record("a double click puts the clip into the selected cell and plays it", engine_.comp.layers[0].cells[5] == state->clip && engine_.comp.layers[0].activeColumn == 5, cells());
        utf::copyTo(libraryFilter_, state->filter);
        g_browserProbe.clip = -1;
    });

    add([this]() {
        const fs::path folder = fs::temp_directory_path() / "nvj_uitest_folder" / utf::toPath("Süßer Abend");
        writePicture(folder / "Uitest eins.png", 60);
        writePicture(folder / "Uitest zwei.png", 180);
        queueDroppedFiles({utf::fromPath(folder)});
    }, 600, [this]() { return !importJob_.running() && std::find(engine_.comp.deckNames.begin(), engine_.comp.deckNames.end(), "Süßer Abend") != engine_.comp.deckNames.end(); }, [this, record]() {
        const auto& names = engine_.comp.deckNames;
        const auto found = std::find(names.begin(), names.end(), "Süßer Abend");
        const size_t deck = found != names.end() ? static_cast<size_t>(found - names.begin()) : 0;
        const bool filled = found != names.end() && engine_.comp.decks[deck].layers[0].cells[0] >= 0 && engine_.comp.decks[deck].layers[0].cells[1] >= 0 && engine_.comp.decks[deck].layers[0].cells[2] < 0;
        record("dropping a folder makes a deck with its clips and does not go live", filled && static_cast<int>(deck) != engine_.comp.activeDeck, toastText_);
    });
    add(nullptr, 20);
    shot("deck-from-folder");

    const auto guest = std::make_shared<int>(0);
    add([this, guest]() {
        Composition& comp = engine_.comp;
        *guest = comp.activeDeck == 2 ? 3 : 2;
        comp.deckUsed[static_cast<size_t>(*guest)] = true;
        LineUpEntry entry;
        entry.name = "DJ with a deck";
        entry.deck = *guest;
        addLineUpEntry(comp.lineup, entry);
        history_.checkpoint(comp);
        prepareDeckNumber(*guest);
        moveDeckTo(*guest, 5);
    }, 4, nullptr, [this, record]() {
        const std::vector<LineUpEntry>& entries = engine_.comp.lineup.entries;
        record("a DJ and the preparation keep their deck when its tab is moved", !entries.empty() && entries.back().deck == 5 && engine_.preparedDeck() == 5, "line-up " + std::to_string(entries.empty() ? -1 : entries.back().deck + 1) + ", prepared " + std::to_string(engine_.preparedDeck() + 1));
    });
    add([this]() { undoEdit(); }, 4, nullptr, [this, record, guest]() {
        const std::vector<LineUpEntry>& entries = engine_.comp.lineup.entries;
        record("undo of the move takes both back", !entries.empty() && entries.back().deck == *guest && engine_.preparedDeck() == *guest, "line-up " + std::to_string(entries.empty() ? -1 : entries.back().deck + 1) + ", prepared " + std::to_string(engine_.preparedDeck() + 1));
        prepareDeckNumber(-1);
    });
    const auto onAir = std::make_shared<int>(0);
    add([this, onAir]() {
        *onAir = engine_.comp.activeDeck;
        control_.fireTarget("deck/16", 1.0f);
    }, 4, nullptr, [this, record, onAir]() {
        record("a control for a deck that does not exist leaves the picture alone and says so", engine_.comp.activeDeck == *onAir && !engine_.comp.deckUsed[15] && toastText_.rfind(tr("The deck is missing"), 0) == 0, "deck " + std::to_string(engine_.comp.activeDeck + 1) + " on air, " + toastText_);
    });

    const auto loading = std::make_shared<std::pair<double, double>>();
    add([this, loading]() {
        auto full = std::make_unique<Composition>();
        full->layerCount = kLayerCount;
        full->columnCount = kColumnCount;
        const int clips = static_cast<int>(clipLibrary().size());
        const int effects = static_cast<int>(effectLibrary().size());
        for (int d = 0; d < kDeckCount; ++d) {
            full->deckUsed[static_cast<size_t>(d)] = true;
            std::array<Layer, kLayerCount>& layers = d == full->activeDeck ? full->layers : full->decks[static_cast<size_t>(d)].layers;
            for (int l = 0; l < kLayerCount; ++l) {
                Layer& layer = layers[static_cast<size_t>(l)];
                layer.triggerFirst = false;
                for (int c = 0; c < kColumnCount; ++c) {
                    layer.setCell(static_cast<size_t>(c), (d * 31 + l * 7 + c) % clips);
                    layer.playback[static_cast<size_t>(c)].speed = 1.25f;
                }
                for (int e = 0; e < 3; ++e) {
                    setEffect(layer.fx[static_cast<size_t>(e)], (d + l + e) % effects);
                    layer.fx[static_cast<size_t>(e)].enabled = false;
                }
            }
        }
        std::string error;
        saveUserPresetText(kFullShow, compositionToJson(*full), error);
        history_.checkpoint(engine_.comp);
        const double start = steadyNowSeconds();
        loadPresetByName(kFullShow);
        loading->first = (steadyNowSeconds() - start) * 1000.0;
        const double step = steadyNowSeconds();
        history_.checkpoint(engine_.comp);
        loading->second = (steadyNowSeconds() - step) * 1000.0;
    }, 4, nullptr, [this, record, loading]() {
        const bool there = engine_.comp.layerCount == kLayerCount && engine_.comp.decks[15].layers[15].cells[31] >= 0;
        record("a show with 16 full decks is loaded without a long stop", there && loading->first < 3000.0, std::to_string(static_cast<int>(loading->first)) + " ms, the step for undo " + std::to_string(static_cast<int>(loading->second)) + " ms");
        deleteUserPreset(kFullShow);
        undoEdit();
    });

    add([this, state]() {
        std::error_code ec;
        fs::remove_all(fs::temp_directory_path() / "nvj_uitest_folder", ec);
        deleteUserPreset(kShow);
        refreshUserPresets();
        settings_.browserSingleClick = state->singleClick;
        ImGui::GetIO().MouseDoubleClickTime = state->doubleClickTime;
        engine_.applyComposition(*state->saved);
        loadedShow_ = state->loadedShow;
        history_.reset(engine_.comp);
        cellSelection_.clear();
        state->saved.reset();
    }, 6);
}

}
