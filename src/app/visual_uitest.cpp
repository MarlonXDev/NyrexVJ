#include "app/app.hpp"

#include "app/look_window.hpp"
#include "app/slice_view.hpp"
#include "app/transition_window.hpp"
#include "app/ui_common.hpp"
#include "app/ui_targets.hpp"
#include "core/log.hpp"
#include "core/utf.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"
#include "render/recorder.hpp"
#include "render/strobe_look.hpp"
#include "render/transition_library.hpp"

#include <imgui.h>
#include <imgui_internal.h>
#include <stb_image_write.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nvj {

namespace {

namespace fs = std::filesystem;

constexpr const char* kDropped =
    "// Author: Uitest\n"
    "// License: MIT\n"
    "uniform float strength; // = 0.5\n"
    "vec4 transition(vec2 uv) {\n"
    "    return mix(getFromColor(uv), getToColor(uv), smoothstep(0.5 - strength * 0.5, 0.5 + strength * 0.5, progress));\n"
    "}\n";

struct VisualTestState {
    std::unique_ptr<Composition> saved;
    std::array<OutputSpec, kMaxOutputs> specs;
    int settingsPage = 0;
    float keyRepeatDelay = 0.0f;
    std::string dropped;
    std::vector<unsigned char> before;
};

std::string underMouse() {
    const ImGuiContext& g = *ImGui::GetCurrentContext();
    return "mouse at " + std::to_string(static_cast<int>(g.IO.MousePos.x)) + "," + std::to_string(static_cast<int>(g.IO.MousePos.y)) + " over " + (g.HoveredWindow != nullptr ? std::string(g.HoveredWindow->Name) : std::string("nothing"));
}

ImGuiWindow* activeWindow(const char* text) {
    ImGuiWindow* found = nullptr;
    for (ImGuiWindow* window : ImGui::GetCurrentContext()->Windows) {
        if (window->Active && std::strstr(window->Name, text) != nullptr) {
            found = window;
        }
    }
    return found;
}

ImGuiWindow* shownSettingsPage() {
    constexpr const char* kPage = "/settingsPage_";
    for (ImGuiWindow* window : ImGui::GetCurrentContext()->Windows) {
        const char* child = std::strrchr(window->Name, '/');
        if (window->WasActive && child != nullptr && std::strncmp(child, kPage, std::strlen(kPage)) == 0) {
            return window;
        }
    }
    return nullptr;
}

ImVec2 inside(const char* window, float x, float y) {
    const ImGuiWindow* found = activeWindow(window);
    return found == nullptr ? ImVec2(-100.0f, -100.0f) : ImVec2(found->Pos.x + ui::px(x), found->Pos.y + ui::px(y));
}

void placeWindow(const char* name, float x, float y, float width, float height) {
    const ImVec2 origin = ImGui::GetMainViewport()->Pos;
    ImGui::SetWindowPos(name, ImVec2(origin.x + ui::px(x), origin.y + ui::px(y)));
    ImGui::SetWindowSize(name, ImVec2(ui::px(width), ui::px(height)));
    ImGui::SetWindowFocus(name);
}

std::vector<unsigned char> texturePixels(GLuint texture, int& width, int& height) {
    GLint side[2] = {0, 0};
    std::vector<unsigned char> pixels;
    if (texture == 0) {
        return pixels;
    }
    glBindTexture(GL_TEXTURE_2D, texture);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &side[0]);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &side[1]);
    width = side[0];
    height = side[1];
    pixels.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glBindTexture(GL_TEXTURE_2D, 0);
    return pixels;
}

void savePicture(GLuint texture, const std::string& name) {
    const char* folder = std::getenv("NYREXVJ_UITEST_SHOTS");
    int width = 0;
    int height = 0;
    const std::vector<unsigned char> pixels = texturePixels(texture, width, height);
    if (folder == nullptr || pixels.empty()) {
        return;
    }
    stbi_flip_vertically_on_write(1);
    stbi_write_png(utf::fromPath(utf::toPath(folder) / (name + ".png")).c_str(), width, height, 4, pixels.data(), width * 4);
    stbi_flip_vertically_on_write(0);
}

int brightPixels(const std::vector<unsigned char>& pixels, int width, int height, float left, float top, float right, float bottom) {
    int count = 0;
    for (int y = static_cast<int>(top * static_cast<float>(height)); y < static_cast<int>(bottom * static_cast<float>(height)); ++y) {
        for (int x = static_cast<int>(left * static_cast<float>(width)); x < static_cast<int>(right * static_cast<float>(width)); ++x) {
            const size_t at = (static_cast<size_t>(height - 1 - y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4u;
            count += pixels[at] > 240 && pixels[at + 1] > 240 && pixels[at + 2] > 240 ? 1 : 0;
        }
    }
    return count;
}

struct FrameTimes {
    double last = 0.0;
    std::vector<double> before;
    std::vector<double> preparing;
    std::vector<double> running;
};

void noteFrame(FrameTimes& times, std::vector<double>& list) {
    const double now = steadyNowSeconds();
    if (times.last > 0.0) {
        list.push_back((now - times.last) * 1000.0);
    }
    times.last = now;
}

std::string frameTimesText(std::vector<double> list) {
    if (list.empty()) {
        return "none";
    }
    const double longest = *std::max_element(list.begin(), list.end());
    std::nth_element(list.begin(), list.begin() + static_cast<std::ptrdiff_t>(list.size() / 2), list.end());
    char text[80];
    std::snprintf(text, sizeof(text), "%.0f ms, longest %.0f ms in %zu", list[list.size() / 2], longest, list.size());
    return text;
}

std::string number(float value) {
    char text[32];
    std::snprintf(text, sizeof(text), "%.4f", static_cast<double>(value));
    return text;
}

std::string areaText(const std::array<float, 4>& rect) {
    return number(rect[0]) + " " + number(rect[1]) + " " + number(rect[2]) + " " + number(rect[3]);
}

}

void App::buildVisualTest(const std::function<void(const std::string&)>& shot) {
    using Step = ShaderEditorUiTest::Step;
    ShaderEditorUiTest& t = interfaceTest_;
    const auto state = std::make_shared<VisualTestState>();
    const auto record = [this](const std::string& name, bool passed, const std::string& detail) {
        interfaceTest_.items.push_back({"visual: " + name, detail, passed});
        interfaceTest_.failed += passed ? 0 : 1;
        logLine("Interface UI test visual: " + name + ": " + (passed ? "passed" : "FAILED") + " (" + detail + ")");
    };
    const auto add = [&t](std::function<void()> act, int frames, std::function<bool()> until = nullptr, std::function<void()> check = nullptr) {
        t.steps.push_back(Step{std::move(act), std::move(until), frames, std::move(check)});
    };
    const auto keys = [](bool shift, bool ctrl) {
        ImGui::GetIO().AddKeyEvent(ImGuiMod_Shift, shift);
        ImGui::GetIO().AddKeyEvent(ImGuiMod_Ctrl, ctrl);
    };
    const auto press = [&add, keys](ImGuiKey key, bool shift, bool ctrl) {
        add([key, shift, ctrl, keys]() {
            keys(shift, ctrl);
            ImGui::GetIO().AddKeyEvent(key, true);
        }, 2);
        add([key, keys]() {
            ImGui::GetIO().AddKeyEvent(key, false);
            keys(false, false);
        }, 3);
    };
    const auto moveTo = [&add](std::function<ImVec2()> where) {
        add([where]() {
            const ImVec2 at = where();
            ImGui::GetIO().AddMousePosEvent(at.x, at.y);
        }, 3);
    };
    const auto click = [&add, moveTo, keys](std::function<ImVec2()> where, bool ctrl) {
        moveTo(std::move(where));
        add([ctrl, keys]() { keys(false, ctrl); }, 1);
        add([]() { ImGui::GetIO().AddMouseButtonEvent(0, true); }, 1);
        add([]() { ImGui::GetIO().AddMouseButtonEvent(0, false); }, 1);
        add([keys]() { keys(false, false); }, 6);
    };
    const auto drag = [&add, moveTo](std::function<ImVec2()> from, std::function<ImVec2()> to) {
        const auto start = std::make_shared<ImVec2>();
        const auto end = std::make_shared<ImVec2>();
        add([from, to, start, end]() {
            *start = from();
            *end = to();
            ImGui::GetIO().AddMousePosEvent(start->x, start->y);
        }, 3);
        add([]() { ImGui::GetIO().AddMouseButtonEvent(0, true); }, 2);
        for (int i = 1; i <= 4; ++i) {
            add([start, end, i]() {
                const float share = static_cast<float>(i) / 4.0f;
                ImGui::GetIO().AddMousePosEvent(start->x + (end->x - start->x) * share, start->y + (end->y - start->y) * share);
            }, 2);
        }
        add([]() { ImGui::GetIO().AddMouseButtonEvent(0, false); }, 4);
    };

    const auto toEnd = [](const char* name) {
        if (ImGuiWindow* window = activeWindow(name)) {
            ImGui::SetScrollY(window, window->ScrollMax.y);
        }
    };
    add([this, state]() {
        state->saved = std::make_unique<Composition>(engine_.comp);
        state->specs = outputs_.specs();
        state->keyRepeatDelay = std::exchange(ImGui::GetIO().KeyRepeatDelay, 60.0f);
        state->settingsPage = settingsPage_;
        auto fresh = std::make_unique<Composition>();
        fresh->name = "Visual";
        fresh->layers[0].setCell(0, clipIndexByName("Plasma"));
        fresh->layers[1].setCell(0, clipIndexByName(kStrobeName));
        fresh->layers[1].opacity = 0.0f;
        setEffect(fresh->layers[0].fx[0], effectIndexByName(kStrobeName));
        fresh->layers[0].fx[0].enabled = false;
        fresh->deckUsed[1] = true;
        engine_.applyComposition(*fresh);
        engine_.trigger(0, 0);
        history_.reset(engine_.comp);
        settings_.uiScale = 1.0f;
        welcomeOpen_ = false;
        needsLayout_ = true;
        openTransitionWindow(-1, -1);
    }, 30);
    add([]() { placeWindow("###transitionsWindow", 330.0f, 30.0f, 1240.0f, 860.0f); }, 90);
    shot("visual-transitions");
    add(nullptr, 1, nullptr, [this, record]() {
        size_t shipped = 0;
        for (const TransitionDef& def : transitionLibrary()) {
            shipped += def.origin == TransitionOrigin::Collection ? 1u : 0u;
        }
        record("the list shows all built-in and shipped transitions", shipped > 200 && transitionWindow_->shown.size() >= shipped + static_cast<size_t>(TransitionTypeCount), std::to_string(transitionWindow_->shown.size()) + " shown, " + std::to_string(shipped) + " shipped");
    });
    add([this]() {
        utf::copyTo(transitionWindow_->search, "wave");
    }, 8);
    click([]() { return inside("transitionGrid", 60.0f, 40.0f); }, false);
    moveTo([]() { return inside("transitionGrid", 60.0f, 700.0f); });
    add(nullptr, 40);
    shot("visual-transition-search");
    add(nullptr, 1, nullptr, [this, record]() {
        record("a search keeps only the matching ones and a click picks one", !transitionWindow_->shown.empty() && transitionWindow_->shown.size() < 40 && !transitionWindow_->selected.empty() && transitionWindow_->entries[transitionWindow_->shown[0]].name == transitionWindow_->selected, std::to_string(transitionWindow_->shown.size()) + " found, picked " + transitionWindow_->selected);
    });
    add([this]() { useTransition(transitionWindow_->selected, -1, -1); }, 400, [this]() { return engine_.transitionReady(engine_.comp.deckSettings.customTransition); }, [this, record]() {
        const std::string& name = engine_.comp.deckSettings.customTransition;
        record("a picked transition is used for the decks and compiled ahead", !name.empty() && engine_.customTransitionError(name).empty() && engine_.transitionReady(name), name + " " + engine_.customTransitionError(name));
    });
    add([this]() { useTransition(transitionKey(TransitionWipe), 0, 0); }, 1, nullptr, [this, record]() {
        Layer& target = engine_.comp.layers[0];
        ClipTransport& clip = target.transport[0];
        record("a transition picked for one clip gets a time when its layer has none", target.transitionSeconds <= 0.0f && clip.transition == TransitionWipe && clip.transitionSeconds > 0.0f, transitionLabel(clip.transition) + " " + number(clip.transitionSeconds) + " s");
        clip.transition = kClipInherit;
        clip.transitionSeconds = kClipSecondsInherit;
    });
    add([this]() {
        engine_.comp.deckSettings.seconds = 3.0f;
        engine_.comp.deckSettings.syncBeats = false;
        engine_.requestSwitchDeck(1);
    }, 60, [this]() { return engine_.transitioning(); }, [this, record]() {
        record("the deck change runs with it", engine_.transitioning() && engine_.activeCustomTransition() == engine_.comp.deckSettings.customTransition, engine_.activeCustomTransition());
    });
    add(nullptr, 300, [this]() { return !engine_.transitioning(); });
    add([this]() { engine_.requestSwitchDeck(0); }, 300, [this]() { return engine_.comp.activeDeck == 0 && !engine_.transitioning(); });

    for (const char* name : {"Transition: gl/Directional", "Transition: gl/AccretionDisk", "Transition: gl/PuzzleCube"}) {
        const auto times = std::make_shared<FrameTimes>();
        add([times]() { times->last = 0.0; }, 30, [times]() {
            noteFrame(*times, times->before);
            return times->before.size() >= 24;
        });
        add([this, name]() { useTransition(name, -1, -1); }, 900, [this, times, name]() {
            noteFrame(*times, times->preparing);
            return engine_.transitionReady(name);
        });
        const auto way = std::make_shared<int>(0);
        add([this, way]() {
            *way = engine_.comp.activeDeck;
            engine_.requestSwitchDeck(1 - *way);
        }, 600, [this, times, way]() {
            noteFrame(*times, times->running);
            return engine_.comp.activeDeck != *way && !engine_.transitioning();
        }, [record, times, name]() {
            record(std::string("frame times with ") + name, times->running.size() > 1, "before " + frameTimesText(times->before) + "; while it compiles " + frameTimesText(times->preparing) + "; while it runs " + frameTimesText(times->running));
        });
    }
    add([this]() { engine_.requestSwitchDeck(0); }, 300, [this]() { return engine_.comp.activeDeck == 0 && !engine_.transitioning(); });

    add([this, state]() {
        transitionWindow_->search[0] = '\0';
        transitionWindow_->filter = TransitionWindow::Filter::Own;
        const fs::path file = fs::temp_directory_path() / "nvj_visual" / "Uitest Blend.glsl";
        std::error_code ec;
        fs::create_directories(file.parent_path(), ec);
        std::ofstream(file, std::ios::binary) << kDropped;
        state->dropped = utf::fromPath(file);
        queueDroppedFiles({state->dropped});
    }, 600, []() { return customTransitionIndex("Transition: Uitest Blend") >= 0; }, [record]() {
        const int index = customTransitionIndex("Transition: Uitest Blend");
        const bool found = index >= 0 && transitionLibrary()[static_cast<size_t>(index)].usable();
        std::error_code ec;
        record("a GL transition dropped onto the window lands in the transitions folder and is ready", found && fs::exists(utf::toPath(transitionDirectory()) / "Uitest Blend.glsl", ec), found ? transitionLibrary()[static_cast<size_t>(index)].path : "missing");
    });
    add([this]() { transitionWindow_->select("Transition: Uitest Blend"); }, 60);
    shot("visual-transition-own");

    add([this]() {
        const fs::path folder = fs::temp_directory_path() / "nvj_visual";
        std::vector<unsigned char> logo(192u * 108u * 4u, 0);
        for (int y = 20; y < 88; ++y) {
            for (int x = 50; x < 142; ++x) {
                const size_t at = static_cast<size_t>(y * 192 + x) * 4u;
                logo[at] = 255;
                logo[at + 1] = 140;
                logo[at + 2] = 20;
                logo[at + 3] = 255;
            }
        }
        const fs::path file = folder / "Uitest Logo.png";
        stbi_write_png(utf::fromPath(file).c_str(), 192, 108, 4, logo.data(), 192 * 4);
        queueDroppedFiles({utf::fromPath(file)});
    }, 600, []() { return clipIndexByName(imageClipName("Uitest Logo")) >= 0; });
    add([this]() {
        videotrans::Doc doc;
        doc.clip = imageClipName("Uitest Logo");
        doc.fit = FitMode::Fit;
        addVideoTransition("Uitest Stinger", doc);
        transitionWindow_->refresh();
        transitionWindow_->filter = TransitionWindow::Filter::Video;
        transitionWindow_->select(videoTransitionName("Uitest Stinger"));
        useTransition(videoTransitionName("Uitest Stinger"), -1, -1);
    }, 600, [this]() { return engine_.transitionReady(videoTransitionName("Uitest Stinger")); }, [this, record]() {
        record("a video transition is loaded ahead", engine_.transitionReady(videoTransitionName("Uitest Stinger")), engine_.customTransitionError(videoTransitionName("Uitest Stinger")));
    });
    add(nullptr, 60);
    shot("visual-transition-stinger");
    const auto covered = std::make_shared<bool>(false);
    add([this]() {
        engine_.comp.deckSettings.seconds = 6.0f;
        engine_.requestSwitchDeck(1);
    }, 90, [this, covered]() {
        int width = 0;
        int height = 0;
        const std::vector<unsigned char> pixels = texturePixels(engine_.outputTexture(), width, height);
        const size_t middle = (static_cast<size_t>(height / 2) * static_cast<size_t>(width) + static_cast<size_t>(width / 2)) * 4u;
        const bool logo = pixels.size() > middle && pixels[middle] > 240 && std::abs(static_cast<int>(pixels[middle + 1]) - 140) < 12 && pixels[middle + 2] < 40;
        *covered = engine_.transitioning() && logo;
        return *covered;
    }, [this, record, covered]() {
        record("the stinger covers the picture while the decks change", *covered, engine_.activeCustomTransition());
        savePicture(engine_.outputTexture(), "visual-stinger-picture");
    });
    add(nullptr, 900, [this]() { return !engine_.transitioning(); });
    add([this]() {
        engine_.comp.deckSettings.seconds = 0.3f;
        engine_.requestSwitchDeck(0);
        transitionWindow_->open = false;
    }, 300, [this]() { return engine_.comp.activeDeck == 0 && !engine_.transitioning(); });

    add([this]() {
        lookWindow_->open = true;
        engine_.comp.layers[0].opacity = 1.0f;
        engine_.comp.layers[0].grade.hue = 0.0f;
        history_.checkpoint(engine_.comp);
    }, 6);
    add([]() { placeWindow("###looksWindow", 1000.0f, 110.0f, 580.0f, 620.0f); }, 6);
    shot("visual-looks-empty");
    click([]() { return inside("###looksWindow", 35.0f, 35.0f); }, false);
    press(ImGuiKey_Enter, false, false);
    add([this]() {
        engine_.comp.layers[0].opacity = 0.2f;
        engine_.comp.layers[0].grade.hue = 0.4f;
        engine_.comp.layers[1].opacity = 0.6f;
        history_.checkpoint(engine_.comp);
    }, 4);
    click([]() { return inside("###looksWindow", 35.0f, 35.0f); }, false);
    press(ImGuiKey_Enter, false, false);
    add(nullptr, 2, nullptr, [this, record]() {
        const LookBook& book = engine_.comp.looks;
        record("two clicks on New look store two looks", book.list.size() == 2 && book.list[0].name != book.list[1].name, std::to_string(book.list.size()) + " looks");
        if (book.list.size() == 2) {
            engine_.comp.looks.list[0].time = 20.0f;
            engine_.comp.looks.list[1].color = 4;
            engine_.comp.looks.from = book.list[0].id;
            engine_.comp.looks.to = book.list[1].id;
        }
        history_.checkpoint(engine_.comp);
    });
    shot("visual-looks");
    click([]() { return inside("###looksWindow", 60.0f, 65.0f); }, false);
    add(nullptr, 1, nullptr, [this, record]() {
        const float opacity = engine_.comp.layers[0].opacity;
        record("a click on a look goes there softly", looks_.running() && opacity > 0.2f && opacity < 1.0f, "opacity " + number(opacity));
    });
    shot("visual-looks-running");
    add([this]() { settleLooks(); }, 2, nullptr, [this, record]() {
        record("the look is reached", engine_.comp.layers[0].opacity == 1.0f && engine_.comp.layers[1].opacity == 0.0f, "opacity " + number(engine_.comp.layers[0].opacity) + " and " + number(engine_.comp.layers[1].opacity));
        history_.undo(engine_.comp, static_cast<int>(clipLibrary().size()));
        record("undo takes the whole change back", engine_.comp.layers[0].opacity == 0.2f && engine_.comp.layers[1].opacity == 0.6f, "opacity " + number(engine_.comp.layers[0].opacity) + " and " + number(engine_.comp.layers[1].opacity));
        blendLooks(0.5f);
        record("the blend of two looks lies between both", std::fabs(engine_.comp.layers[0].opacity - 0.6f) < 0.001f && std::fabs(engine_.comp.layers[1].opacity - 0.3f) < 0.001f, "opacity " + number(engine_.comp.layers[0].opacity) + " and " + number(engine_.comp.layers[1].opacity));
        setEffect(engine_.comp.layers[0].fx[0], -1);
        recallLook(0, true);
    });
    add(nullptr, 1, nullptr, [record]() {
        size_t unnamed = 0;
        std::string first;
        for (const ControlTarget& target : controlTargets()) {
            const std::string label = targetLabel(target);
            if (label.empty() || label.ends_with(" / ")) {
                first = unnamed == 0 ? target.id : first;
                ++unnamed;
            }
        }
        record("every target for MIDI, OSC and keys has a name", unnamed == 0, std::to_string(unnamed) + " without a name " + first);
    });
    add([this]() {
        settleLooks();
        lookWindow_->selected = engine_.comp.looks.list.empty() ? 0 : engine_.comp.looks.list[0].id;
    }, 6);
    shot("visual-looks-missing-effect");
    add([this]() {
        lookWindow_->open = false;
        setEffect(engine_.comp.layers[0].fx[0], effectIndexByName(kStrobeName));
        engine_.comp.layers[1].opacity = 1.0f;
        selectedLayer_ = 0;
        selectedColumn_ = 0;
        ImGui::SetWindowFocus("###layer");
    }, 10);
    add([toEnd]() { toEnd("###layer"); }, 10);
    shot("visual-strobe-effect");
    add([this]() {
        selectedLayer_ = 1;
        engine_.trigger(1, 0);
        ImGui::SetWindowFocus("###clip");
    }, 10);
    add([toEnd]() { toEnd("###clip"); }, 10);
    shot("visual-strobe-clip");
    add([this]() {
        engine_.comp.layers[1].opacity = 0.0f;
        engine_.comp.layers[0].fx[0].enabled = false;
        openGeneratorStudio(0, std::string());
        text::TextDoc doc;
        doc.text = "NYREX\nVISUAL";
        doc.size = 0.32f;
        doc.color = text::ColorMode::Gradient;
        doc.outline = 0.6f;
        doc.outlineColor = {0.05f, 0.05f, 0.15f};
        doc.glow = 0.8f;
        doc.animation = text::Animation::LineByLine;
        doc.animOnBeat = true;
        doc.animSpeed = 4.0f;
        generatorDialog_.textDoc = doc;
        generatorDialog_.textReady = false;
    }, 10);
    add([]() { placeWindow("###generatorWindow", 260.0f, 24.0f, 1200.0f, 870.0f); }, 200, [this]() { return engine_.textEditorPlayer() != nullptr && engine_.textEditorPlayer()->state() == GeneratorState::Ready; });
    add(nullptr, 30);
    shot("visual-text");
    add([this]() { generatorDialog_.textDoc.animation = text::Animation::None; }, 30, nullptr, [this]() { savePicture(engine_.generatorPreviewTexture(), "visual-text-picture"); });
    add([this]() { generatorDialog_.open = false; }, 4);

    add([this]() {
        outputs_.closeAll();
        outputs_.specs() = defaultOutputs();
        OutputSpec& spec = outputs_.specs()[0];
        spec.enabled = true;
        spec.virtualScreen = true;
        spec.virtualWidth = 1920;
        spec.virtualHeight = 540;
        spec.map.fill = true;
        spec.map.slice = {0.0f, 0.0f, 0.25f, 0.5f};
        sliceedit::setCornersFrom(spec.map, {0.0f, 0.0f, 0.5f, 1.0f});
        addSlice(spec);
        spec.slices[0].name = "Tower right";
        spec.slices[0].map.slice = {0.5f, 0.25f, 0.2f, 0.4f};
        sliceedit::setCornersFrom(spec.slices[0].map, {0.55f, 0.1f, 0.4f, 0.8f});
        selectedOutput_ = 0;
        selectedSlice_ = 0;
        settings_.monitors = {0, -1, -1, -1};
        settings_.monitors[0] = monitorSourceOfOutput(0);
        multiviewOpen_ = true;
        openSettings(SettingsOutput);
    }, 90, [this]() { return outputs_.isOpen(0) && outputs_.frameTexture(0) != 0; });
    add([this]() {
        multiviewOpen_ = false;
        placeWindow("###settingsWindow", 240.0f, 30.0f, 1300.0f, 860.0f);
    }, 8);
    const auto areaIsShown = [this]() {
        const ImGuiWindow* page = shownSettingsPage();
        const float top = sliceView_->viewFrom.y - ui::px(40.0f);
        const float bottom = sliceView_->viewFrom.y + sliceView_->viewSize.y + ui::px(60.0f);
        return page != nullptr && sliceView_->viewSize.x > 0.0f && top >= page->Pos.y && bottom <= page->Pos.y + page->Size.y;
    };
    const auto scrollToArea = [this, areaIsShown]() {
        ImGuiWindow* page = shownSettingsPage();
        if (page != nullptr && !areaIsShown()) {
            ImGui::SetScrollY(page, std::max(page->Scroll.y + sliceView_->viewFrom.y - page->Pos.y - ui::px(120.0f), 0.0f));
        }
        return areaIsShown();
    };
    const auto showArea = [this, &add, record, areaIsShown, scrollToArea](const std::string& name) {
        add([]() { ui::labelFinder.active = false; }, 60, scrollToArea);
        add(nullptr, 6, nullptr, [this, record, areaIsShown, name]() {
            const ImGuiWindow* page = shownSettingsPage();
            record(name, areaIsShown(), "area at " + std::to_string(static_cast<int>(sliceView_->viewFrom.y)) + (page == nullptr ? std::string(", no page") : ", page at " + std::to_string(static_cast<int>(page->Pos.y)) + " scrolled by " + std::to_string(static_cast<int>(page->Scroll.y))));
        });
    };
    showArea("the page of the settings scrolls to the picture area");
    shot("visual-slices");
    click([this]() { return sliceView_->toScreen(0.6f, 0.45f); }, false);
    add(nullptr, 1, nullptr, [this, record]() { record("a click picks the slice under the mouse", selectedSlice_ == 1 && sliceView_->selection == std::vector<int>{1}, "slice " + std::to_string(selectedSlice_ + 1) + ", " + underMouse()); });
    drag([this]() { return sliceView_->toScreen(0.6f, 0.45f); }, [this]() { return sliceView_->toScreen(0.7f, 0.55f); });
    add(nullptr, 1, nullptr, [this, record]() {
        const auto& rect = outputs_.specs()[0].slices[0].map.slice;
        record("dragging moves the slice", rect[0] > 0.57f && rect[0] < 0.63f && rect[1] > 0.32f && rect[1] < 0.38f && std::fabs(rect[2] - 0.2f) < 0.002f, areaText(rect));
    });
    const auto corner = [this](float x, float y) { return [this, x, y]() {
        const auto& rect = outputs_.specs()[0].slices[0].map.slice;
        return sliceView_->toScreen(rect[0] + rect[2] * x, rect[1] + rect[3] * y);
    }; };
    drag(corner(1.0f, 1.0f), [this]() { return sliceView_->toScreen(0.995f, 0.993f); });
    add(nullptr, 1, nullptr, [this, record]() {
        const auto& rect = outputs_.specs()[0].slices[0].map.slice;
        record("dragging a corner scales it and it snaps to the edge of the picture", std::fabs(rect[0] + rect[2] - 1.0f) < 0.0005f && std::fabs(rect[1] + rect[3] - 1.0f) < 0.0005f, areaText(rect));
    });
    click([this]() { return ImVec2(sliceView_->viewFrom.x + ui::px(45.0f), sliceView_->viewFrom.y + sliceView_->viewSize.y + ImGui::GetStyle().ItemSpacing.y + ImGui::GetFrameHeight() * 0.5f); }, false);
    add([]() { ImGui::GetIO().AddInputCharactersUTF8("120"); }, 4);
    click([this]() { return sliceView_->toScreen(0.1f, 0.1f); }, false);
    add(nullptr, 1, nullptr, [this, record]() {
        const float width = static_cast<float>(engine_.width());
        const float first = outputs_.specs()[0].map.slice[0] * width;
        const float second = outputs_.specs()[0].slices[0].map.slice[0] * width;
        record("a typed number stays with its slice when the next slice is clicked", selectedSlice_ == 0 && std::fabs(first) < 0.05f && std::fabs(second - 120.0f) < 0.05f, "slice " + std::to_string(selectedSlice_ + 1) + ", left " + number(first) + " and " + number(second));
    });
    add([this]() {
        outputs_.specs()[0].map.slice = {0.0f, 0.0f, 0.25f, 0.5f};
        outputs_.specs()[0].slices[0].map.slice = {0.5f, 0.25f, 0.2f, 0.4f};
    }, 2);
    click([this]() { return sliceView_->toScreen(0.6f, 0.45f); }, false);
    press(ImGuiKey_LeftArrow, false, false);
    press(ImGuiKey_DownArrow, true, false);
    add(nullptr, 1, nullptr, [this, record]() {
        const auto& rect = outputs_.specs()[0].slices[0].map.slice;
        const float x = rect[0] * static_cast<float>(engine_.width());
        const float y = rect[1] * static_cast<float>(engine_.height());
        record("the arrow keys move one pixel and ten with Shift", std::fabs(x - (0.5f * static_cast<float>(engine_.width()) - 1.0f)) < 0.05f && std::fabs(y - (0.25f * static_cast<float>(engine_.height()) + 10.0f)) < 0.05f, number(x) + " " + number(y));
    });
    press(ImGuiKey_C, false, true);
    press(ImGuiKey_V, false, true);
    click([this]() { return sliceView_->toScreen(0.1f, 0.1f); }, true);
    add(nullptr, 1, nullptr, [this, record]() {
        record("copy and paste adds a slice and Ctrl picks several", sliceCount(outputs_.specs()[0]) == 3 && sliceView_->selection.size() == 2, std::to_string(sliceCount(outputs_.specs()[0])) + " slices, " + std::to_string(sliceView_->selection.size()) + " picked");
    });
    shot("visual-slices-picked");
    add([this]() {
        OutputSpec& spec = outputs_.specs()[0];
        while (spec.slices.size() < 2) {
            addSlice(spec);
        }
        spec.slices[1].name = "Floor";
        sliceedit::setCornersFrom(spec.slices[1].map, {0.3f, 0.55f, 0.2f, 0.3f});
        outputs_.setTestPattern(0, true);
        settings_.monitors[0] = monitorSourceOfOutput(0);
        multiviewOpen_ = true;
        settingsOpen_ = false;
    }, 60, nullptr, [this, record]() {
        int width = 0;
        int height = 0;
        const std::vector<unsigned char> pixels = texturePixels(outputs_.frameTexture(0), width, height);
        const int first = pixels.empty() ? 0 : brightPixels(pixels, width, height, 0.17f, 0.4f, 0.33f, 0.54f);
        const int second = pixels.empty() ? 0 : brightPixels(pixels, width, height, 0.66f, 0.4f, 0.84f, 0.6f);
        record("the test picture names the slices with their size", first > 300 && second > 300, std::to_string(first) + " and " + std::to_string(second) + " white pixels");
        savePicture(outputs_.frameTexture(0), "visual-test-picture");
        outputs_.setTestPattern(0, false);
    });
    add([this]() {
        settings_.monitors = {0, -1, -1, -1};
        multiviewOpen_ = false;
        setPictureSize(1080, 1920);
        openSettings(SettingsOutput);
    }, 30, nullptr, [this, record]() {
        record("the picture can stand upright", engine_.width() == 1080 && engine_.height() == 1920, std::to_string(engine_.width()) + " x " + std::to_string(engine_.height()));
    });
    showArea("the page of the settings scrolls to the upright picture area");
    shot("visual-portrait");
    add([this]() { settingsOpen_ = false; }, 10);
    shot("visual-portrait-main");

    add([this, state]() {
        std::error_code ec;
        fs::remove(utf::toPath(transitionDirectory()) / "Uitest Blend.glsl", ec);
        fs::remove(utf::toPath(transitionDirectory()) / "Uitest Stinger.nyxwipe", ec);
        fs::remove_all(fs::temp_directory_path() / "nvj_visual", ec);
        fs::remove(utf::toPath(mediaDirectory()) / "Uitest Logo.png", ec);
        outputs_.closeAll();
        outputs_.specs() = state->specs;
        ImGui::GetIO().KeyRepeatDelay = state->keyRepeatDelay;
        engine_.applyComposition(*state->saved);
        settingsPage_ = state->settingsPage;
        settingsOpen_ = false;
        history_.reset(engine_.comp);
        state->saved.reset();
    }, 10);
}

}
