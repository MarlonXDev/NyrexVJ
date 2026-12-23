#include "app/app.hpp"

#include "app/deck_bar_probe.hpp"
#include "app/prepared_scope.hpp"
#include "app/ui_common.hpp"
#include "core/i18n.hpp"
#include "core/lineup_json.hpp"
#include "core/log.hpp"
#include "core/preset.hpp"
#include "core/record_plan.hpp"
#include "core/show_schedule.hpp"
#include "core/text_doc.hpp"
#include "core/utf.hpp"
#include "render/clip_library.hpp"
#include "scene3d/scene_doc.hpp"
#include "scene3d/scene_pack.hpp"

#include <glad/gl.h>
#include <imgui.h>
#include <imgui_internal.h>
#include <stb_image_write.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

namespace nvj {

namespace {

namespace fs = std::filesystem;

using Pixel = std::array<int, 3>;

constexpr Pixel kRed{220, 30, 30};
constexpr Pixel kGreen{30, 200, 40};
constexpr Pixel kBlue{40, 60, 220};
constexpr Pixel kGrey{120, 120, 120};
constexpr const char* kNames[] = {"Event Red", "Event Green", "Event Blue", "Event Grey"};
constexpr const char* kListName = "Event Uitest";
constexpr const char* kList = "21:00 Warm-up Crew\n22:00 DJ Nachtlicht\n23:30 Süße Bässe b2b Ærø\nClosing";

struct EventTestState {
    Settings settings;
    std::unique_ptr<Composition> comp;
    EventGraph graph;
    std::array<int, 4> clips{-1, -1, -1, -1};
    int stage = -1;
    Language language = Language::English;
    fs::path recordings;
    std::string recordFolder;
    bool records = false;
};

fs::path stageFile() {
    return pathFromUtf8(clipsDirectory()) / "Event Stage.nyxclip";
}

fs::path listFile() {
    return fs::path(userDataDir()) / "lineups" / (std::string(kListName) + kLineUpExtension);
}

fs::path pictureFile(const char* name) {
    return pathFromUtf8(mediaDirectory()) / (std::string(name) + ".png");
}

void writePlain(const char* name, const Pixel& color) {
    constexpr int kWidth = 64;
    constexpr int kHeight = 36;
    std::vector<unsigned char> pixels;
    for (int i = 0; i < kWidth * kHeight; ++i) {
        for (const int part : color) {
            pixels.push_back(static_cast<unsigned char>(part));
        }
    }
    std::error_code ec;
    fs::create_directories(pictureFile(name).parent_path(), ec);
    stbi_write_png(pathToUtf8(pictureFile(name)).c_str(), kWidth, kHeight, 3, pixels.data(), kWidth * 3);
}

Pixel centreOf(GLuint texture) {
    if (texture == 0) {
        return {-1, -1, -1};
    }
    GLint width = 0;
    GLint height = 0;
    GLint before = 0;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &before);
    glBindTexture(GL_TEXTURE_2D, texture);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &height);
    glBindTexture(GL_TEXTURE_2D, 0);
    GLuint fbo = 0;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    unsigned char rgba[4] = {};
    glReadPixels(width / 2, height / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(before));
    glDeleteFramebuffers(1, &fbo);
    return {rgba[0], rgba[1], rgba[2]};
}

bool isColor(const Pixel& pixel, const Pixel& wanted) {
    return std::abs(pixel[0] - wanted[0]) < 14 && std::abs(pixel[1] - wanted[1]) < 14 && std::abs(pixel[2] - wanted[2]) < 14;
}

std::string textOf(const Pixel& pixel) {
    return std::to_string(pixel[0]) + " " + std::to_string(pixel[1]) + " " + std::to_string(pixel[2]);
}

ImVec2 cellAt(int layer, int column) {
    const float pitch = g_deckGridProbe.cellW + 3.0f * ui::scale();
    return ImVec2(g_deckGridProbe.firstLeft + pitch * static_cast<float>(column) + g_deckGridProbe.cellW * 0.6f, g_deckGridProbe.rowTop[static_cast<size_t>(layer)] + g_deckGridProbe.cellH * 0.4f);
}

void place(const char* window, const ImVec2& at, const ImVec2& size) {
    const ImVec2 origin = ImGui::GetMainViewport()->Pos;
    ImGui::SetWindowPos(window, ImVec2(origin.x + at.x, origin.y + at.y));
    ImGui::SetWindowSize(window, size);
    ImGui::SetWindowFocus(window);
}

}

void App::buildEventNightTest(const UiTestAdd& step, const UiTestRecord& write, const UiTestShot& shot) {
    const auto state = std::make_shared<EventTestState>();
    const auto record = [write](const std::string& name, bool passed, const std::string& detail) { write("event: " + name, passed, detail); };
    const auto add = [step](std::function<void()> act, int frames, std::function<bool()> until = nullptr, std::function<void()> check = nullptr) { step(std::move(act), frames, std::move(until), std::move(check)); };
    const auto both = [this, add, shot, state](const std::string& name) {
        add([]() { ImGui::GetIO().AddMousePosEvent(ImGui::GetIO().DisplaySize.x - 4.0f, 4.0f); }, 3);
        shot(name);
        add([this]() { setLanguage(Language::German); }, 6);
        shot(name + "-de");
        add([this, state]() { setLanguage(state->language); }, 4);
    };
    const auto press = [add](ImGuiKey key, bool ctrl, bool shift) {
        add([key, ctrl, shift]() {
            ImGuiIO& io = ImGui::GetIO();
            io.AddKeyEvent(ImGuiMod_Ctrl, ctrl);
            io.AddKeyEvent(ImGuiMod_Shift, shift);
            io.AddKeyEvent(key, true);
        }, 2);
        add([key]() {
            ImGuiIO& io = ImGui::GetIO();
            io.AddKeyEvent(key, false);
            io.AddKeyEvent(ImGuiMod_Ctrl, false);
            io.AddKeyEvent(ImGuiMod_Shift, false);
        }, 3);
    };
    const auto click = [add](std::function<ImVec2()> where) {
        add([where]() {
            const ImVec2 at = where();
            ImGui::GetIO().AddMousePosEvent(at.x, at.y);
        }, 3);
        add([]() { ImGui::GetIO().AddMouseButtonEvent(0, true); }, 1);
        add([]() { ImGui::GetIO().AddMouseButtonEvent(0, false); }, 4);
    };
    const auto air = [this]() { return centreOf(engine_.outputTexture()); };
    const auto playing = [this]() { return playingDjName(); };

    add([this, state]() {
        state->settings = settings_;
        state->comp = std::make_unique<Composition>(engine_.comp);
        state->graph = events_.graph();
        state->language = currentLanguage();
        const Pixel colors[] = {kRed, kGreen, kBlue, kGrey};
        for (size_t i = 0; i < std::size(kNames); ++i) {
            writePlain(kNames[i], colors[i]);
        }
        rescanLibrary();
        engine_.syncLibrary();
        for (size_t i = 0; i < std::size(kNames); ++i) {
            state->clips[i] = clipIndexByName(imageClipName(kNames[i]));
        }
        settings_.lineUpMode = "off";
        settings_.scheduleMode = "off";
        settings_.softShowLoad = true;
        settings_.cover = CoverSettings{};
        auto fresh = std::make_unique<Composition>();
        fresh->name = "Club Uitest";
        fresh->deckSettings.seconds = 0.2f;
        fresh->layers[0].setCell(0, state->clips[0]);
        fresh->layers[0].setCell(1, state->clips[3]);
        const auto fill = [&](int deck, int column, int clip) {
            fresh->decks[static_cast<size_t>(deck)] = DeckData{};
            fresh->decks[static_cast<size_t>(deck)].layers[0].setCell(column, clip);
            fresh->deckUsed[static_cast<size_t>(deck)] = true;
        };
        fill(1, 0, state->clips[1]);
        fill(2, 2, state->clips[2]);
        fresh->decks[1].layers[0].setCell(1, state->clips[3]);
        fresh->deckNames[0] = "Warm-up";
        fresh->deckNames[1] = "Nachtlicht";
        fresh->deckNames[2] = "Bässe";
        engine_.applyComposition(*fresh);
        history_.reset(engine_.comp);
        loadedShow_.clear();
        engine_.trigger(0, 0);
        needsLayout_ = true;
        ImGui::SetWindowFocus("###deck");
    }, 60, [air]() { return isColor(air(), kRed); }, [state, record, air]() {
        record("the test pictures are there and deck 1 is on air", state->clips[0] >= 0 && state->clips[3] >= 0 && isColor(air(), kRed), textOf(air()));
    });

    add([this]() {
        lineUpWindow_.open = true;
        ImGui::SetClipboardText(kList);
    }, 6);
    add([]() { place("###lineUpWindow", ImVec2(420.0f, 60.0f), ImVec2(900.0f, 800.0f)); }, 4);
    both("event-lineup-empty");
    add([this]() {
        lineUpWindow_.pasteText = kList;
        lineUpWindow_.pasteRequested = true;
    }, 8);
    both("event-lineup-paste");
    add([this]() {
        if (ImGui::GetCurrentContext()->OpenPopupStack.Size > 0) {
            ImGui::ClosePopupToLevel(0, false);
        }
        EditHistory::Transaction batch(history_, engine_.comp);
        takeLineUpText(engine_.comp.lineup, parseLineUpText(kList), false);
    }, 4, nullptr, [this, record]() {
        const std::vector<LineUpEntry>& entries = engine_.comp.lineup.entries;
        record("a pasted list becomes a line-up", entries.size() == 4 && entries[1].name == "DJ Nachtlicht" && entries[1].minutes == 22 * 60 && entries[3].name == "Closing" && entries[3].minutes < 0, std::to_string(entries.size()) + " entries");
    });
    add([this]() { history_.undo(engine_.comp, static_cast<int>(clipLibrary().size())); }, 2, nullptr, [this, record]() {
        record("undo takes the pasted list away", engine_.comp.lineup.entries.empty(), std::to_string(engine_.comp.lineup.entries.size()));
    });
    add([this, state]() {
        history_.redo(engine_.comp, static_cast<int>(clipLibrary().size()));
        std::vector<LineUpEntry>& entries = engine_.comp.lineup.entries;
        if (entries.size() == 4) {
            entries[0].deck = 0;
            entries[0].column = 0;
            entries[1].deck = 1;
            entries[1].column = 0;
            entries[1].logo = clipLibrary()[static_cast<size_t>(std::max(state->clips[2], 0))].name;
            entries[1].ownColors = true;
            entries[1].colorA = {0.9f, 0.2f, 0.6f};
            entries[1].colorB = {0.1f, 0.6f, 0.9f};
            entries[1].note = "Kommt über den Stream, erst um 21:55 da";
            entries[2].deck = 2;
            entries[2].column = 2;
            entries[3].deck = 5;
        }
    }, 40);
    const auto savedList = []() {
        std::ifstream in(listFile(), std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    };
    const auto saveWithNote = [this](const char* note) {
        engine_.comp.lineup.entries.back().note = note;
        utf::copyTo(lineUpWindow_.search, kListName);
        saveLineUpFile();
    };
    add([saveWithNote]() {
        std::error_code ec;
        fs::remove(listFile(), ec);
        saveWithNote("first");
    }, 400, [savedList]() { return savedList().find("first") != std::string::npos; });
    add(nullptr, 4);
    add([saveWithNote]() { saveWithNote("second"); }, 400, [this]() { return questionOpen_; }, [this, record, savedList]() {
        record("saving a line-up under a name that exists asks first", questionOpen_ && question_.text == kListName && savedList().find("first") != std::string::npos, question_.title);
    });
    both("event-lineup-replace");
    press(ImGuiKey_Escape, false, false);
    add(nullptr, 20, nullptr, [this, record, savedList]() { record("Cancel keeps the file as it was", !questionOpen_ && savedList().find("first") != std::string::npos, ""); });
    add([saveWithNote]() { saveWithNote("second"); }, 400, [this]() { return questionOpen_; });
    add(nullptr, 3);
    press(ImGuiKey_Enter, false, false);
    add(nullptr, 400, [savedList]() { return savedList().find("second") != std::string::npos; }, [this, record, savedList]() {
        record("a yes replaces it", !questionOpen_ && savedList().find("second") != std::string::npos, "");
        std::error_code ec;
        fs::remove(listFile(), ec);
        engine_.comp.lineup.entries.back().note.clear();
        ImGui::SetWindowFocus("###deck");
    });
    press(ImGuiKey_PageDown, true, false);
    add(nullptr, 80, [this, playing]() { return playing() == "Warm-up Crew"; }, [this, record, playing, air]() {
        record("the key for the next DJ starts the first one", playing() == "Warm-up Crew" && engine_.comp.activeDeck == 0 && isColor(air(), kRed), playing() + ", " + textOf(air()));
        record("the text values follow the line-up", engine_.lineUpShown().tokens.dj == "Warm-up Crew" && engine_.lineUpShown().tokens.next == "DJ Nachtlicht", engine_.lineUpShown().tokens.dj + " / " + engine_.lineUpShown().tokens.next);
    });
    add([this]() {
        lineUpWindow_.selected = engine_.comp.lineup.entries[1].id;
        ImGui::SetWindowFocus("###lineUpWindow");
    }, 400, [this]() { return !lineUpIssues(3).empty(); }, [this, record]() {
        const std::vector<LineUpIssue>& ready = lineUpIssues(1);
        const std::vector<LineUpIssue>& empty = lineUpIssues(3);
        const auto blocks = [](const std::vector<LineUpIssue>& issues) { return std::any_of(issues.begin(), issues.end(), [](const LineUpIssue& issue) { return lineUpIssueBlocks(issue.problem); }); };
        record("a DJ with an empty deck is not ready, one with clips is", !blocks(ready) && blocks(empty), std::to_string(ready.size()) + " and " + std::to_string(empty.size()) + " notes");
    });
    both("event-lineup");

    add([this]() {
        lineUpWindow_.open = false;
        prepareDeckNumber(1);
        ImGui::SetWindowFocus("###deck");
    }, 40, [this]() { return engine_.preparedPicture() != 0 && isColor(centreOf(engine_.preparedPicture()), kGreen); }, [this, record, air]() {
        record("a deck is prepared while the other one stays on air", engine_.preparedDeck() == 1 && engine_.comp.activeDeck == 0 && isColor(air(), kRed), textOf(air()));
        record("the preview shows the prepared deck", isColor(centreOf(engine_.preparedPicture()), kGreen), textOf(centreOf(engine_.preparedPicture())));
    });
    click([]() { return cellAt(0, 1); });
    add(nullptr, 20, [this]() { return isColor(centreOf(engine_.preparedPicture()), kGrey); }, [this, record, air]() {
        const int cued = engine_.comp.decks[1].layers[0].activeColumn;
        record("a click in the prepared deck only selects the clip there", cued == 1 && engine_.comp.layers[0].activeColumn == 0 && isColor(air(), kRed), "prepared column " + std::to_string(cued + 1) + ", on air column " + std::to_string(engine_.comp.layers[0].activeColumn + 1));
        record("the preview follows the click", isColor(centreOf(engine_.preparedPicture()), kGrey), textOf(centreOf(engine_.preparedPicture())));
    });
    press(ImGuiKey_Delete, false, false);
    add(nullptr, 3, nullptr, [this, record]() {
        record("Delete clears the cell of the prepared deck", engine_.comp.decks[1].layers[0].cells[1] < 0 && engine_.comp.layers[0].cells[1] >= 0, std::to_string(engine_.comp.decks[1].layers[0].cells[1]) + ", " + std::to_string(engine_.comp.layers[0].cells[1]));
    });
    press(ImGuiKey_Z, true, false);
    add(nullptr, 40, [this]() { return isColor(centreOf(engine_.preparedPicture()), kGrey); }, [this, state, record, air]() {
        record("undo brings it back and leaves the deck on air alone", engine_.comp.decks[1].layers[0].cells[1] == state->clips[3] && engine_.comp.activeDeck == 0 && engine_.preparedDeck() == 1 && isColor(air(), kRed), textOf(air()));
        record("the clip that was chosen for the start is chosen again", isColor(centreOf(engine_.preparedPicture()), kGrey), textOf(centreOf(engine_.preparedPicture())));
    });
    both("event-prepare");
    add([this]() {
        lineUpRun_.changedAt = -10.0;
        control_.fireTarget("deck/take", 1.0f);
    }, 200, [this]() { return engine_.comp.activeDeck == 1 && !engine_.transitioning() && engine_.preparedDeck() < 0; }, [this, record, playing]() {
        record("taking the prepared deck of the next DJ starts this DJ", engine_.comp.activeDeck == 1 && playing() == "DJ Nachtlicht" && engine_.preparedDeck() < 0, playing() + ", deck " + std::to_string(engine_.comp.activeDeck + 1));
    });
    add(nullptr, 20, nullptr, [this, state, record]() {
        const Layer& layer = engine_.comp.layers[0];
        record("the DJ brings the own colors", std::fabs(layer.colorA[0] - 0.9f) < 0.01f && std::fabs(layer.colorB[2] - 0.9f) < 0.01f, std::to_string(layer.colorA[0]) + ", " + std::to_string(layer.colorB[2]));
        record("the deck starts with the clip that was chosen", isColor(centreOf(engine_.outputTexture()), kGrey), textOf(centreOf(engine_.outputTexture())));
    });
    add([this]() {
        engine_.comp.layers[2].setCell(6, clipIndexByName(kLineUpClipNames[0]));
        engine_.trigger(2, 6);
    }, 60, [air]() { return isColor(air(), kBlue); }, [this, state, record, air]() {
        record("the clip with the logo shows the picture of this DJ", engine_.lineUpClipShown(0) == state->clips[2] && isColor(air(), kBlue), textOf(air()));
    });
    add([this]() {
        engine_.comp.layers[3].setCell(6, clipIndexByName(textClipName(text::readyTexts().front().name)));
        engine_.trigger(3, 6);
    }, 60, [this]() { return engine_.layerLive(3); }, [this, record]() { record("the ready text clip draws the name of the DJ", engine_.layerLive(3), playingDjName()); });
    add([]() { ImGui::GetIO().AddMousePosEvent(ImGui::GetIO().DisplaySize.x - 4.0f, 4.0f); }, 60);
    shot("event-dj-name");
    add([this]() {
        for (const size_t layer : {size_t{2}, size_t{3}}) {
            engine_.clearLayer(static_cast<int>(layer));
            engine_.comp.layers[layer].setCell(6, -1);
        }
        lineUpRun_.changedAt = -10.0;
        control_.fireTarget("dj/previous", 1.0f);
    }, 200, [this, playing]() { return playing() == "Warm-up Crew" && !engine_.transitioning(); }, [record, playing, air]() {
        record("the control target for the previous DJ goes back", playing() == "Warm-up Crew" && isColor(air(), kRed), playing() + ", " + textOf(air()));
    });

    add([this]() {
        LineUpEntry& next = engine_.comp.lineup.entries[1];
        next.column = 5;
        next.minutes = (static_cast<int>(localDaySeconds() / 60.0) + 5) % kMinutesPerDay;
        lineUpWindow_.open = true;
        lineUpWindow_.selected = 0;
    }, 200, [this]() { return !lineUpIssues(1).empty(); }, [this, record]() {
        const std::vector<LineUpIssue>& issues = lineUpIssues(1);
        record("the next DJ with an empty start column is not ready", !issues.empty() && issues.front().problem == LineUpProblem::ColumnEmpty, issues.empty() ? std::string("no notes") : lineUpIssueText(issues.front()));
    });
    add([]() { place("###lineUpWindow", ImVec2(420.0f, 60.0f), ImVec2(620.0f, 700.0f)); }, 6);
    both("event-not-ready");
    add([this]() {
        engine_.comp.lineup.entries[1].column = 0;
        engine_.comp.lineup.entries[1].minutes = 22 * 60;
        lineUpWindow_.open = false;
    }, 40);

    press(ImGuiKey_F, true, true);
    add([this]() { engine_.trigger(0, 1); }, 200, [this]() { return isColor(centreOf(engine_.livePicture()), kGrey); }, [this, record, air]() {
        record("the still picture holds the way out while the show goes on", engine_.stillPicture() && isColor(air(), kRed) && isColor(centreOf(engine_.livePicture()), kGrey), "out " + textOf(air()) + ", show " + textOf(centreOf(engine_.livePicture())));
    });
    both("event-still");
    press(ImGuiKey_F, true, true);
    add(nullptr, 200, [this]() { return !engine_.pictureCovered(); }, [this, record, air]() {
        record("the second press goes on with the real picture", !engine_.stillPicture() && isColor(air(), kGrey), textOf(air()));
    });

    add([this, state]() {
        settings_.cover.clip = clipLibrary()[static_cast<size_t>(std::max(state->clips[2], 0))].name;
        settings_.cover.fade = 0.2f;
    }, 60, [this]() { return engine_.emergencyReady(); }, [this, record]() { record("the emergency picture is loaded ahead", engine_.emergencyReady() && !engine_.emergencyPicture(), ""); });
    press(ImGuiKey_E, true, true);
    add(nullptr, 3, nullptr, [this, record, air]() { record("the emergency picture is there at once", engine_.emergencyPicture() && isColor(air(), kBlue), textOf(air())); });
    both("event-emergency");
    add([this]() { control_.fireTarget("output/emergency", 0.0f); }, 200, [this]() { return !engine_.pictureCovered(); }, [record, air]() {
        record("it goes away with a fade", isColor(air(), kGrey), textOf(air()));
    });
    add([this]() {
        settings_.cover.byItself = true;
        settings_.cover.afterSeconds = 0.5f;
        Layer& layer = engine_.comp.layers[1];
        for (size_t i = 0; i < clipLibrary().size(); ++i) {
            if (clipLibrary()[i].kind == ClipKind::StreamSource) {
                layer.setCell(0, static_cast<int>(i));
                break;
            }
        }
        engine_.trigger(1, 0);
    }, 60, nullptr, [this, record]() {
        record("a live source that was only just opened gets time to connect", !engine_.emergencyPicture() && !coverRun_.inputs.empty() && !coverRun_.inputs.front().picture, std::to_string(coverRun_.inputs.size()) + " sources watched");
        for (int second = 0; second < static_cast<int>(kSignalOpeningSeconds); ++second) {
            coverRun_.guard.update(coverRun_.inputs, -1.0, 1.0);
        }
    });
    add(nullptr, 400, [this]() { return engine_.emergencyPicture(); }, [this, record]() {
        record("a live source without a picture switches the emergency picture on by itself", engine_.emergencyPicture() && !coverRun_.guard.coveredInput().empty(), coverRun_.guard.coveredInput());
    });
    add([this]() { engine_.clearLayer(1); }, 400, [this]() { return !engine_.pictureCovered(); }, [this, record]() {
        record("it goes away again when the source is no longer needed", !engine_.emergencyPicture(), "");
        settings_.cover.byItself = false;
    });

    add([this]() {
        settings_.lineUpMode = "ask";
        lineUpRun_.planMode = "ask";
        lineUpRun_.plan.forget();
        const int now = static_cast<int>(localDaySeconds() / 60.0);
        engine_.comp.lineup.entries[1].minutes = now;
        engine_.comp.lineup.entries[2].minutes = -1;
        lineUpRun_.startsAt = -10.0;
    }, 120, [this]() { return lineUpRun_.plan.notice().step == PlanStep::Asking; }, [this, record, playing]() {
        record("a planned change asks and does nothing by itself", lineUpRun_.plan.notice().step == PlanStep::Asking && playing() == "Warm-up Crew", playing());
    });
    both("event-plan-question");
    add([this]() { lineUpRun_.plan.accept(); }, 200, [this, playing]() { return playing() == "DJ Nachtlicht" && !engine_.transitioning(); }, [this, record, playing]() {
        record("saying yes starts the DJ", playing() == "DJ Nachtlicht", playing());
        settings_.lineUpMode = "off";
    });

    add([this]() {
        EventGraph graph;
        const int lost = addEventRule(graph, EventKind::InputLost);
        const int clock = addEventRule(graph, EventKind::ClockTime);
        const int quiet = addEventRule(graph, EventKind::Silence);
        const auto action = [&graph](int event, const char* target) {
            const int index = simpleRuleAction(graph, static_cast<size_t>(eventNodeIndex(graph, event)));
            graph.nodes[static_cast<size_t>(index)].target = target;
        };
        action(lost, "output/emergency");
        action(clock, "dj/next");
        action(quiet, "");
        events_.setGraph(graph);
        settings_.eventMode = eventModeName(EventMode::Live);
        eventsOpen_ = true;
    }, 10);
    add([]() { place("###eventWindow", ImVec2(420.0f, 60.0f), ImVec2(760.0f, 820.0f)); }, 6);
    both("event-rules");
    add([this]() { coverRun_.signals.push_back({EventKind::InputLost, "Stream 1"}); }, 10, [this]() { return engine_.emergencyPicture(); }, [this, record]() {
        record("a simple rule reacts to a lost source, an unfinished rule does no harm", engine_.emergencyPicture() && events_.runner().plan().valid(), std::to_string(events_.runner().plan().errors.size()) + " errors");
    });
    add([this]() {
        engine_.setEmergencyPicture(false);
        eventsOpen_ = false;
        settings_.eventMode = eventModeName(EventMode::Off);
    }, 60, [this]() { return !engine_.pictureCovered(); });

    add([this, state]() {
        const int minute = static_cast<int>(localDaySeconds() / 60.0);
        engine_.comp.master.columnPlan[2] = static_cast<std::uint16_t>(minute + 1);
        engine_.comp.layers[0].setCell(2, state->clips[2]);
        settings_.scheduleMode = "auto";
        scheduleRun_ = ScheduleRun{};
        scheduleRun_.planMode = "auto";
        scheduleOpen_ = true;
    }, 200, [this, air]() { return engine_.comp.layers[0].activeColumn == 2 && isColor(air(), kBlue); }, [this, record, air]() {
        record("a planned column starts by itself when this is switched on", engine_.comp.layers[0].activeColumn == 2 && isColor(air(), kBlue), textOf(air()));
    });
    add([]() { place("###showScheduleWindow", ImVec2(420.0f, 60.0f), ImVec2(620.0f, 320.0f)); }, 6);
    both("event-schedule");
    add([this]() {
        scheduleOpen_ = false;
        settings_.scheduleMode = "off";
    }, 4);

    add([this, state]() {
        std::error_code ec;
        state->recordings = fs::temp_directory_path() / "nvj_event_recordings";
        state->recordFolder = recordFolder_;
        fs::remove_all(state->recordings, ec);
        settings_.recordPerDj = true;
        settings_.recordName = "{dj}";
        settings_.recordProfile = recordProfileInfo(RecordProfile::MotionJpeg).id;
        settings_.recordWidth = 320;
        settings_.recordHeight = 180;
        settings_.recordFps = 24;
        settings_.recordAudio = false;
        utf::copyTo(recordFolder_, utf::fromPath(state->recordings));
        startRecordProbe();
    }, 900, [this]() { return recordCapsKnown_; }, [this, state]() { state->records = recordCaps_.available(RecordProfile::MotionJpeg) && startRecording(); });
    add(nullptr, 900, [this, state]() { return !state->records || recorder_.status().frames > 8; }, nullptr);
    add([this]() {
        lineUpRun_.changedAt = -10.0;
        nextDj();
    }, 900, [this, state, playing]() { return playing() != "DJ Nachtlicht" && (!state->records || (!recorder_.splitting() && recorder_.partsClosing() == 0 && recorder_.status().frames > 2)); }, [this, state, record, playing]() {
        record("the next DJ gets an own recording file without a stop", playing() == "Süße Bässe b2b Ærø" && (!state->records || recorder_.recording()), state->records ? recorder_.status().path : std::string("no encoder here"));
        stopRecording();
    });
    add(nullptr, 900, [this]() { return !recorder_.active(); }, [state, record]() {
        std::error_code ec;
        std::string sizes;
        bool good = true;
        for (const char* name : {"DJ Nachtlicht", "Süße Bässe b2b Ærø"}) {
            const auto bytes = fs::file_size(state->recordings / utf::toPath(std::string(name) + "." + recordProfileInfo(RecordProfile::MotionJpeg).extension), ec);
            good = good && !ec && bytes > 1000;
            sizes += (ec ? ec.message() : std::to_string(bytes)) + " ";
        }
        record("both files carry the name of their DJ", good || !state->records, state->records ? sizes : std::string("no encoder here"));
        fs::remove_all(state->recordings, ec);
    });

    add([this, state]() {
        auto other = std::make_unique<Composition>();
        other->name = "Next show";
        other->layers[0].setCell(0, state->clips[1]);
        other->layers[0].activeColumn = 0;
        engine_.comp.deckSettings.seconds = 0.2f;
        loadComposition(*other, "Next show");
    }, 1, nullptr, [this, record, air]() {
        record("another show loads behind the held picture", engine_.holdingForNewShow() && engine_.comp.name == "Next show" && !isColor(air(), kGreen), textOf(air()));
    });
    add(nullptr, 400, [this]() { return !engine_.pictureCovered(); }, [this, record, air]() {
        record("then its first clip comes with the transition", isColor(air(), kGreen) && !engine_.stillPicture(), textOf(air()));
        record("the line-up of this evening goes on in the new show", engine_.comp.lineup.entries.size() == 4 && playingDjName() == "Süße Bässe b2b Ærø", playingDjName());
    });

    add([this, state]() {
        auto passing = std::make_unique<Composition>();
        passing->name = "Passing show";
        auto last = std::make_unique<Composition>();
        last->name = "Last show";
        last->layers[0].setCell(0, state->clips[0]);
        last->layers[0].activeColumn = 0;
        loadComposition(*passing, "Passing show");
        loadComposition(*last, "Last show");
    }, 1);
    add(nullptr, 400, [this]() { return !engine_.pictureCovered(); }, [this, record, air]() {
        record("two shows in a row do not leave the held picture on the output", isColor(air(), kRed) && !engine_.stillPicture() && engine_.comp.name == "Last show", textOf(air()));
    });
    add([this, state]() {
        auto other = std::make_unique<Composition>();
        other->name = "Behind the still picture";
        other->layers[0].setCell(0, state->clips[1]);
        other->layers[0].activeColumn = 0;
        loadComposition(*other, "Behind the still picture");
        toggleStillPicture();
    }, 60, nullptr, [this, record, air]() {
        record("the still picture that is switched on while a show loads stays on", isColor(air(), kRed) && engine_.stillPicture() && !engine_.holdingForNewShow(), textOf(air()));
        toggleStillPicture();
    });
    add(nullptr, 400, [this]() { return !engine_.pictureCovered(); }, [this, record, air]() {
        record("and lets the loaded show through when it is switched off", isColor(air(), kGreen), textOf(air()));
    });
    add([this, state]() {
        auto passing = std::make_unique<Composition>();
        passing->name = "Passing show";
        auto last = std::make_unique<Composition>();
        last->name = "Last show";
        last->layers[0].setCell(0, state->clips[0]);
        last->layers[0].activeColumn = 0;
        loadComposition(*passing, "Passing show");
        settings_.softShowLoad = false;
        loadComposition(*last, "Last show");
        settings_.softShowLoad = true;
    }, 1);
    add(nullptr, 400, [this]() { return !engine_.pictureCovered(); }, [this, record, air]() {
        record("the held picture also ends when shows no longer load with a transition", isColor(air(), kRed) && !engine_.stillPicture() && engine_.comp.name == "Last show", textOf(air()));
    });

    add([this]() { openSettingsAt(SettingsHit{SettingsOutput, "Still picture and emergency picture", "Emergency picture"}); }, 40);
    both("event-settings");

    const auto namesBuilt = [this, state]() {
        ScenePlayer* player = engine_.scenePlayer(state->stage);
        return player != nullptr ? player->texts().builds() : static_cast<size_t>(0);
    };
    add([this, state]() {
        ScenePack pack;
        pack.doc = makeDefaultDoc();
        pack.doc.objects = {makeDefaultObject(PrimitiveKind::Text)};
        pack.doc.objects.front().text.text = "{dj}";
        std::error_code ec;
        std::string error;
        fs::create_directories(stageFile().parent_path(), ec);
        writeScenePackFile(stageFile(), pack, error);
        rescanLibrary();
        engine_.syncLibrary();
        state->stage = clipIndexByName(packClipName("Event Stage"));
        engine_.comp.layers[1].setCell(0, state->stage);
        engine_.comp.decks[1] = DeckData{};
        engine_.comp.decks[1].layers[0].setCell(0, state->clips[3]);
        engine_.comp.decks[1].layers[1].setCell(0, state->stage);
        engine_.comp.deckUsed[1] = true;
        engine_.comp.lineup.entries.back().deck = 1;
        engine_.comp.lineup.entries.back().column = 0;
        engine_.comp.deckSettings.seconds = 1.0f;
        engine_.trigger(1, 0);
    }, 400, [namesBuilt]() { return namesBuilt() > 0; }, [this, record, namesBuilt]() {
        record("a 3D text shows the name of the DJ", namesBuilt() == 1, std::to_string(namesBuilt()) + " texts built");
        prepareDeckNumber(1);
    });
    add(nullptr, 40, nullptr, [this, record, namesBuilt]() {
        record("the deck of the next DJ is prepared with the same 3D scene and the text on air stays", engine_.preparedPicture() != 0 && namesBuilt() == 1, std::to_string(namesBuilt()) + " texts built");
        lineUpRun_.changedAt = -10.0;
        nextDj();
    });
    add(nullptr, 400, [this]() { return engine_.comp.activeDeck == 1 && !engine_.transitioning(); });
    add(nullptr, 20, nullptr, [record, namesBuilt, playing]() {
        record("the name changes once while both decks show the 3D scene", playing() == "Closing" && namesBuilt() == 2, playing() + ", " + std::to_string(namesBuilt()) + " texts built");
    });
    add([this]() {
        engine_.comp.lineupNow = LineUpProgress{};
        auto plain = std::make_unique<Composition>();
        plain->name = "Show without a line-up";
        loadComposition(*plain, plain->name);
    }, 4, nullptr, [this, record, playing]() {
        const std::vector<LineUpEntry>& entries = engine_.comp.lineup.entries;
        record("a show without a line-up keeps the one that is there, also before the first DJ", entries.size() == 4 && entries[1].name == "DJ Nachtlicht" && entries[1].deck < 0 && playing().empty(), std::to_string(entries.size()) + " entries");
    });
    add([this]() { undoEdit(); }, 4, nullptr, [this, record]() {
        const std::vector<LineUpEntry>& entries = engine_.comp.lineup.entries;
        record("undo brings the show back with its decks", engine_.comp.name != "Show without a line-up" && entries.size() == 4 && entries.back().deck == 1, engine_.comp.name);
    });

    add([this, state]() {
        settingsOpen_ = false;
        lineUpWindow_ = LineUpWindow{};
        events_.setGraph(state->graph);
        settings_ = state->settings;
        utf::copyTo(recordFolder_, state->recordFolder);
        engine_.setStillPicture(false);
        engine_.setEmergencyPicture(false);
        engine_.applyComposition(*state->comp);
        history_.reset(engine_.comp);
        lineUpRun_ = LineUpRun{};
        scheduleRun_ = ScheduleRun{};
        state->comp.reset();
        std::error_code ec;
        for (const char* name : kNames) {
            fs::remove(pictureFile(name), ec);
        }
        fs::remove(stageFile(), ec);
        rescanLibrary();
        engine_.syncLibrary();
        needsLayout_ = true;
    }, 30);
}

}
