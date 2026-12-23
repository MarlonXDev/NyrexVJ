#include "app/app.hpp"
#include "nyrexvj_build_info.h"

#include "app/deck_bar_probe.hpp"
#include "app/fault_point.hpp"
#include "app/id_audit.hpp"
#include "app/node_editor.hpp"
#include "app/theme.hpp"
#include "app/ui_common.hpp"
#include "control/tcp_socket.hpp"
#include "control/udp_socket.hpp"
#include "core/archive.hpp"
#include "core/graph_clipboard.hpp"
#include "core/graph_workspace.hpp"
#include "core/library_kind.hpp"
#include "core/log.hpp"
#include "core/node_graph.hpp"
#include "core/node_transition.hpp"
#include "core/preset.hpp"
#include "core/shortcuts.hpp"
#include "core/workspace.hpp"
#include "render/recorder.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"
#include "core/show_timeline.hpp"
#include "render/transition_library.hpp"
#include "scene3d/geometry_graph.hpp"
#include "scene3d/scene_doc.hpp"
#include "scene3d/scene_pack.hpp"

#include <GLFW/glfw3.h>
#include <glad/gl.h>

#include <imgui.h>
#include <imgui_internal.h>
#include <stb_image_write.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace nvj {

void setCreatorWorkspace(int workspace);
bool officialPluginsContacted();

namespace {

namespace fs = std::filesystem;
namespace sc = shortcuts;

struct UiFakeDeck {
    std::mutex mutex;
    std::vector<std::vector<std::uint8_t>> input;
    unsigned long long writes = 0;
};

class UiFakeDeckTransport final : public HidTransport {
public:
    explicit UiFakeDeckTransport(std::shared_ptr<UiFakeDeck> deck) : deck_(std::move(deck)) {}
    bool write(const std::vector<std::uint8_t>&) override {
        std::lock_guard<std::mutex> lock(deck_->mutex);
        ++deck_->writes;
        return true;
    }
    bool sendFeature(const std::vector<std::uint8_t>&) override { return true; }
    int read(std::uint8_t* buffer, int capacity, int timeoutMs) override {
        {
            std::lock_guard<std::mutex> lock(deck_->mutex);
            if (!deck_->input.empty()) {
                const std::vector<std::uint8_t> report = deck_->input.front();
                deck_->input.erase(deck_->input.begin());
                const int n = std::min(capacity, static_cast<int>(report.size()));
                std::copy(report.begin(), report.begin() + n, buffer);
                return n;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(std::min(timeoutMs, 5)));
        return 0;
    }

private:
    std::shared_ptr<UiFakeDeck> deck_;
};

constexpr int kMaxFrames = 20000;
constexpr int kPaceTurns = 15;
constexpr int kPaceFrames = 6;
constexpr int kPaceSettle = 2;

const char* const kPanels[] = {"###deck", "###output", "###preview", "###master", "###clip", "###browser", "###trigger", "###audio", "###status"};
constexpr size_t kPanelCount = sizeof(kPanels) / sizeof(kPanels[0]);

struct Rects {
    std::array<ImVec4, kPanelCount> value;
    std::array<ImGuiID, kPanelCount> dock;
    bool valid = false;
};

ImGuiWindow* panel(size_t index) {
    return ImGui::FindWindowByName(kPanels[index]);
}

Rects captureRects() {
    Rects rects;
    rects.valid = true;
    for (size_t i = 0; i < kPanelCount; ++i) {
        const ImGuiWindow* window = panel(i);
        if (!window) {
            rects.valid = false;
            continue;
        }
        rects.value[i] = ImVec4(window->Pos.x, window->Pos.y, window->Size.x, window->Size.y);
        rects.dock[i] = window->DockId;
    }
    return rects;
}

bool sameRects(const Rects& a, const Rects& b, float tolerance, std::string& detail) {
    if (!a.valid || !b.valid) {
        detail = "a panel is missing";
        return false;
    }
    for (size_t i = 0; i < kPanelCount; ++i) {
        const ImVec4& p = a.value[i];
        const ImVec4& q = b.value[i];
        if (std::fabs(p.x - q.x) > tolerance || std::fabs(p.y - q.y) > tolerance || std::fabs(p.z - q.z) > tolerance || std::fabs(p.w - q.w) > tolerance || a.dock[i] != b.dock[i]) {
            detail = std::string(kPanels[i] + 3) + " differs: " + std::to_string(static_cast<int>(p.x)) + "," + std::to_string(static_cast<int>(p.y)) + " " + std::to_string(static_cast<int>(p.z)) + "x" + std::to_string(static_cast<int>(p.w)) + " against " + std::to_string(static_cast<int>(q.x)) + "," + std::to_string(static_cast<int>(q.y)) + " " + std::to_string(static_cast<int>(q.z)) + "x" + std::to_string(static_cast<int>(q.w));
            return false;
        }
    }
    detail = "all " + std::to_string(kPanelCount) + " panels match";
    return true;
}

bool insideMainWindow(const ImGuiWindow* window, float tolerance) {
    if (!window) {
        return false;
    }
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    return window->Pos.x >= viewport->Pos.x - tolerance && window->Pos.y >= viewport->Pos.y - tolerance && window->Pos.x + window->Size.x <= viewport->Pos.x + viewport->Size.x + tolerance && window->Pos.y + window->Size.y <= viewport->Pos.y + viewport->Size.y + tolerance;
}

std::string describe(const ImGuiWindow* window) {
    if (!window) {
        return "missing";
    }
    return std::to_string(static_cast<int>(window->Pos.x)) + "," + std::to_string(static_cast<int>(window->Pos.y)) + " " + std::to_string(static_cast<int>(window->Size.x)) + "x" + std::to_string(static_cast<int>(window->Size.y));
}

bool allPanelsUsable(std::string& detail) {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    for (size_t i = 0; i < kPanelCount; ++i) {
        const ImGuiWindow* window = panel(i);
        if (window && window->DockNode && window->DockNode->Windows.Size > 1 && !window->DockTabIsVisible) {
            continue;
        }
        if (!window || window->Size.x < 24.0f || window->Size.y < 24.0f || !insideMainWindow(window, 2.0f)) {
            detail = std::string(kPanels[i] + 3) + " " + describe(window) + " in " + std::to_string(static_cast<int>(viewport->Size.x)) + "x" + std::to_string(static_cast<int>(viewport->Size.y));
            return false;
        }
    }
    detail = std::to_string(static_cast<int>(viewport->Size.x)) + "x" + std::to_string(static_cast<int>(viewport->Size.y));
    return true;
}

float measuredFrameHeight() {
    const ImGuiWindow* window = ImGui::FindWindowByName("###deck");
    const float font = window ? window->FontRefSize : ImGui::GetFontSize();
    return font + ImGui::GetStyle().FramePadding.y * 2.0f;
}

std::string readText(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

void writeText(const fs::path& path, const std::string& text) {
    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << text;
}

bool saveShot(const std::string& name) {
    const char* folder = std::getenv("NYREXVJ_UITEST_SHOTS");
    if (!folder || !*folder) {
        return false;
    }
    int width = 0;
    int height = 0;
    GLFWwindow* window = glfwGetCurrentContext();
    if (!window) {
        return false;
    }
    glfwGetFramebufferSize(window, &width, &height);
    if (width <= 0 || height <= 0) {
        return false;
    }
    std::vector<unsigned char> pixels(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glReadBuffer(GL_BACK);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    for (size_t i = 3; i < pixels.size(); i += 4) {
        pixels[i] = 255;
    }
    std::error_code ec;
    fs::create_directories(folder, ec);
    stbi_flip_vertically_on_write(1);
    const int written = stbi_write_png((fs::path(folder) / (name + ".png")).string().c_str(), width, height, 4, pixels.data(), width * 4);
    stbi_flip_vertically_on_write(0);
    return written != 0;
}

}

void writeToneWav(const fs::path& path, double seconds, int rate, double amplitude) {
    const int frames = static_cast<int>(seconds * rate);
    std::vector<int16_t> samples(static_cast<size_t>(frames));
    for (int i = 0; i < frames; ++i) {
        samples[static_cast<size_t>(i)] = static_cast<int16_t>(std::lround(std::sin(6.283185307179586 * 440.0 * i / rate) * amplitude * 32767.0));
    }
    const uint32_t dataBytes = static_cast<uint32_t>(frames) * 2u;
    const auto put32 = [](std::ofstream& out, uint32_t v) { out.write(reinterpret_cast<const char*>(&v), 4); };
    const auto put16 = [](std::ofstream& out, uint16_t v) { out.write(reinterpret_cast<const char*>(&v), 2); };
    std::ofstream out(path, std::ios::binary);
    out.write("RIFF", 4);
    put32(out, 36u + dataBytes);
    out.write("WAVEfmt ", 8);
    put32(out, 16u);
    put16(out, 1);
    put16(out, 1);
    put32(out, static_cast<uint32_t>(rate));
    put32(out, static_cast<uint32_t>(rate) * 2u);
    put16(out, 2);
    put16(out, 16);
    out.write("data", 4);
    put32(out, dataBytes);
    out.write(reinterpret_cast<const char*>(samples.data()), static_cast<std::streamsize>(dataBytes));
}


namespace {

void writeTestPng(const fs::path& path, int width, int height, int seed) {
    std::vector<unsigned char> pixels(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            unsigned char* p = &pixels[(static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4u];
            p[0] = static_cast<unsigned char>((x * 7 + seed * 31) & 255);
            p[1] = static_cast<unsigned char>((y * 5 + seed * 17) & 255);
            p[2] = static_cast<unsigned char>(((x + y) * 3 + seed * 53) & 255);
            p[3] = 255;
        }
    }
    std::vector<unsigned char> encoded;
    stbi_write_png_to_func([](void* context, void* data, int size) {
        std::vector<unsigned char>* out = static_cast<std::vector<unsigned char>*>(context);
        const unsigned char* bytes = static_cast<const unsigned char*>(data);
        out->insert(out->end(), bytes, bytes + size);
    }, &encoded, width, height, 4, pixels.data(), width * 4);
    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(encoded.data()), static_cast<std::streamsize>(encoded.size()));
}

struct MediaTestState {
    std::unique_ptr<Composition> saved;
    fs::path base;
    fs::path goneFile;
    fs::path twinA;
    fs::path twinB;
    fs::path farFile;
    fs::path collectFolder;
    std::string goneName;
    int gone = -1;
    int twinAClip = -1;
    int twinBClip = -1;
    std::array<Layer, kLayerCount> before;
    std::vector<double> openTimes;
    std::vector<double> closedTimes;
    std::chrono::steady_clock::time_point last;
};

}

void App::startInterfaceTest() {
    interfaceTest_ = ShaderEditorUiTest{};
    interfaceTest_.active = true;
}

std::string App::interfaceTestReport() const {
    nlohmann::json report;
    nlohmann::json checks = nlohmann::json::array();
    for (const ShaderEditorUiTest::Item& item : interfaceTest_.items) {
        nlohmann::json entry;
        entry["name"] = item.name;
        entry["passed"] = item.passed;
        entry["detail"] = item.detail;
        checks.push_back(entry);
    }
    report["checks"] = checks;
    report["failed"] = interfaceTest_.failed;
    report["passed"] = interfaceTest_.failed == 0 && !interfaceTest_.items.empty();
    report["frames"] = interfaceTest_.totalFrames;
    report["version"] = NYREXVJ_VERSION;
    return report.dump(2);
}

int App::tickInterfaceTest() {
    ShaderEditorUiTest& t = interfaceTest_;
    if (!t.active) {
        return 0;
    }
    if (t.steps.empty()) {
        buildInterfaceTest();
    }
    ++t.totalFrames;
    if (t.totalFrames > kMaxFrames) {
        t.items.push_back({"the script finishes in time", "stopped at step " + std::to_string(t.index), false});
        ++t.failed;
        t.active = false;
        return 2;
    }
    if (t.index >= t.steps.size()) {
        t.active = false;
        return t.failed == 0 ? 1 : 2;
    }
    ShaderEditorUiTest::Step& step = t.steps[t.index];
    if (!t.started) {
        t.started = true;
        t.waited = 0;
        if (step.act) {
            step.act();
        }
        return 0;
    }
    ++t.waited;
    const bool done = step.until ? (step.until() || t.waited >= step.frames) : t.waited >= step.frames;
    if (done) {
        if (step.check) {
            step.check();
        }
        ++t.index;
        t.started = false;
    }
    return 0;
}

void App::buildInterfaceTest() {
    ShaderEditorUiTest& t = interfaceTest_;
    using Step = ShaderEditorUiTest::Step;

    const auto record = [this](const std::string& name, bool passed, const std::string& detail) {
        interfaceTest_.items.push_back({name, detail, passed});
        interfaceTest_.failed += passed ? 0 : 1;
        logLine("Interface UI test " + name + ": " + (passed ? "passed" : "FAILED") + " (" + detail + ")");
    };
    const auto add = [&t](std::function<void()> act, int frames, std::function<bool()> until = nullptr, std::function<void()> check = nullptr) {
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
        }, 4);
    };
    const auto shot = [&add](const std::string& name) {
        add([name]() { saveShot(name); }, 1);
    };
    if (const char* script = std::getenv("NYREXVJ_UITEST_SCRIPT"); script != nullptr && *script) {
        frameRateShown_ = false;
        add(nullptr, 20);
        buildPictureScript(script, shot);
        return;
    }
    const auto tidyUp = [this, &add]() {
        add([this]() {
            bool* const windows[] = {
                &animationsOpen_, &batchOpen_, &bigTimecodeOpen_, &clipAudioOpen_, &clipClockOpen_, &collabOpen_, &creatorOpen_, &dashboardOpen_, &djShowOpen_,
                &eventsOpen_, &failoverOpen_, &findInDecksOpen_, &laserOpen_, &levelMeterOpen_, &liveDrawOpen_, &lineUpWindow_.open, &manualOpen_, &mediaManagerOpen_,
                &messagesOpen_, &monitorOpen_, &multiviewOpen_, &nodesOpen_, &notesOpen_, &offlineOpen_, &pixelsOpen_, &preShowOpen_, &qrOpen_, &routingOpen_,
                &scheduleOpen_, &scopesOpen_, &settingsOpen_, &sharedPlayheadOpen_, &stageOpen_, &stageToolOpen_, &timelineOpen_, &undoStepsOpen_, &welcomeOpen_,
            };
            for (bool* open : windows) {
                *open = false;
            }
            settings_.monitors.fill(-1);
            engine_.setStillPicture(false);
            engine_.setEmergencyPicture(false);
        }, 4);
    };
    const auto resizeTo = [this, &add](int width, int height) {
        add([this, width, height]() { glfwSetWindowSize(window_, width, height); }, 40, [width, height]() {
            const ImVec2 size = ImGui::GetIO().DisplaySize;
            return std::fabs(size.x - static_cast<float>(width)) < 1.5f && std::fabs(size.y - static_cast<float>(height)) < 1.5f;
        });
        add(nullptr, 4);
    };
    const auto original = std::make_shared<Rects>();
    const auto messed = std::make_shared<Rects>();
    const auto baseFrame = std::make_shared<float>(0.0f);
    const auto basePadding = std::make_shared<float>(0.0f);

    add(nullptr, 20);
    add([this]() {
        settings_.uiScale = 1.0f;
        settings_.uiAutoScale = false;
        settings_.uiContrast = "standard";
        settings_.uiKeyboardNav = false;
        dpiOverride_ = 0.0f;
        shortcuts_.resetAll();
        needsLayout_ = true;
    }, 8);
    add(nullptr, 6, nullptr, [original, baseFrame, basePadding, record]() {
        *original = captureRects();
        std::string detail;
        const bool usable = allPanelsUsable(detail);
        record("the default layout shows the six panels inside the window", usable, detail);
        const ImGuiWindow* master = ImGui::FindWindowByName("###master");
        const ImGuiWindow* layer = ImGui::FindWindowByName("###layer");
        const ImGuiWindow* clip = ImGui::FindWindowByName("###clip");
        record("Master and Layer are tabs of one panel", layer && master && layer->DockId == master->DockId && master->DockId != 0, master ? "dock " + std::to_string(master->DockId) : "missing");
        record("the Clip panel sits to the right of Layer and Master", clip && master && clip->DockId != master->DockId && clip->Pos.x >= master->Pos.x + master->Size.x - 2.0f, clip ? describe(clip) : "missing");
        const ImGuiWindow* gridWindow = ImGui::FindWindowByName("###deck");
        record("the clip grid has no tab strip of its own", gridWindow && gridWindow->DockNode && (gridWindow->DockNode->LocalFlags & ImGuiDockNodeFlags_NoTabBar) != 0 && gridWindow->DockNode->Windows.Size == 1, gridWindow && gridWindow->DockNode ? "flags " + std::to_string(gridWindow->DockNode->LocalFlags) + ", windows " + std::to_string(gridWindow->DockNode->Windows.Size) : "missing");
        const ImGuiWindow* browserWindow = ImGui::FindWindowByName("###browser");
        const ImGuiWindow* audioWindow = ImGui::FindWindowByName("###audio");
        const ImGuiWindow* statusWindow = ImGui::FindWindowByName("###status");
        record("the right column has three tabs: Browser, Audio and Status", browserWindow && audioWindow && statusWindow && browserWindow->DockId != 0 && audioWindow->DockId == browserWindow->DockId && statusWindow->DockId == browserWindow->DockId && browserWindow->DockNode && browserWindow->DockNode->Windows.Size == 3, browserWindow && browserWindow->DockNode ? std::to_string(browserWindow->DockNode->Windows.Size) + " windows" : "missing");
        record("the five old strip windows are gone", ImGui::FindWindowByName("###stripMaster") == nullptr && ImGui::FindWindowByName("###stripAudio") == nullptr && ImGui::FindWindowByName("###stripNetwork") == nullptr && ImGui::FindWindowByName("###stripMidi") == nullptr && ImGui::FindWindowByName("###stripOsc") == nullptr, "");
        record("the Status window holds the five sections one below the other", statusWindow && statusWindow->ContentSize.y > ImGui::GetFrameHeight() * 10.0f, statusWindow ? "content height " + std::to_string(statusWindow->ContentSize.y) : "missing");
        *baseFrame = measuredFrameHeight();
        *basePadding = ImGui::GetStyle().FramePadding.y;
        ImGuiWindow* deck = ImGui::FindWindowByName("###deck");
        const ImGuiTable* grid = deck ? ImGui::TableFindByID(deck->GetID("deck")) : nullptr;
        const float pitch = grid && grid->ColumnsCount > 3 ? grid->Columns[3].MinX - grid->Columns[2].MinX : 0.0f;
        record("the clip grid keeps three pixels between two tiles", std::fabs(pitch - (g_deckGridProbe.cellW + 3.0f * ui::scale())) < 0.6f, "tile pitch " + std::to_string(pitch) + ", tile " + std::to_string(g_deckGridProbe.cellW));
        float narrowest = 1000.0f;
        int tabsSeen = 0;
        for (const ImGuiWindow* window : {master, layer, clip}) {
            const ImGuiTabBar* bar = window && window->DockNode ? window->DockNode->TabBar : nullptr;
            for (int i = 0; bar && i < bar->Tabs.Size; ++i) {
                narrowest = std::min(narrowest, bar->Tabs[i].Width);
                ++tabsSeen;
            }
        }
        record("every dock tab is at least as wide as the minimum so the labels sit centred", tabsSeen >= 3 && narrowest >= ImGui::GetStyle().TabMinWidthBase - 0.6f, "narrowest " + std::to_string(narrowest) + " of " + std::to_string(tabsSeen));
    });
    shot("default-100");

    const auto conflicts = std::make_shared<std::string>();
    for (int row = 0; row < 2; ++row) {
        for (int step = 0; step < 64; ++step) {
            add([row, step]() {
                const ImGuiWindow* deck = ImGui::FindWindowByName("###deck");
                if (deck) {
                    ImGui::GetIO().AddMousePosEvent(deck->Pos.x + 8.0f + static_cast<float>(step) * 16.0f, deck->Pos.y + deck->Size.y - (row == 0 ? 41.0f : 18.0f));
                }
            }, 2, nullptr, [conflicts, row, step]() {
                if (ImGui::GetCurrentContext()->DebugDrawIdConflictsId != 0 && conflicts->empty()) {
                    *conflicts = "row " + std::to_string(row) + ", position " + std::to_string(step);
                }
            });
        }
    }
    add(nullptr, 1, nullptr, [conflicts, record]() {
        record("no two buttons in the deck bar and the transport bar share an identifier", conflicts->empty(), conflicts->empty() ? "none found while moving the mouse along both rows" : *conflicts);
    });

    add([this]() {
        workspaceName_[0] = '\0';
        saveWorkspaceAs("uitest-one");
    }, 3, nullptr, [this, record]() {
        refreshWorkspaces();
        bool found = false;
        for (const workspace::Entry& entry : workspaces_) {
            if (entry.name == "uitest-one" && entry.valid && entry.width > 0 && entry.height > 0) {
                found = true;
            }
        }
        record("a workspace is saved and listed with its screen size", found, std::to_string(workspaces_.size()) + " entries");
    });

    const auto stripColumn = []() {
        ImGuiWindow* deck = ImGui::FindWindowByName("###deck");
        if (!deck) {
            return -1.0f;
        }
        const ImGuiTable* table = ImGui::TableFindByID(deck->GetID("deck"));
        return table && table->ColumnsCount > 0 ? table->Columns[0].WidthGiven : -1.0f;
    };
    add(nullptr, 6, nullptr, [this, record, stripColumn]() {
        const float width = stripColumn();
        record("The layer strip next to the clip matrix is 130 to 160 pixels wide by default", width >= 130.0f && width <= 160.0f, std::to_string(width) + " px");
    });
    add([this]() {
        layerStrip_.collapsed = true;
    }, 6, nullptr, [this, record, stripColumn]() {
        const float width = stripColumn();
        record("The narrow layer strip is much slimmer than the default", width > 0.0f && width <= 70.0f, std::to_string(width) + " px");
    });
    add([this]() {
        layerStrip_.collapsed = false;
        layerStrip_.width = 200.0f;
    }, 6, nullptr, [this, record, stripColumn]() {
        const float width = stripColumn();
        record("The layer strip follows its width setting", std::fabs(width - 200.0f) <= 1.5f, std::to_string(width) + " px");
        layerStrip_ = LayerStripState{};
    });
    add([this]() {
        layerStrip_.collapsed = true;
        layerStrip_.width = 180.0f;
        layerStrip_.scale = 1.1f;
        layerStrip_.showComposition = false;
        ImGui::MarkIniSettingsDirty();
        saveWorkspaceAs("uitest-strip");
    }, 3, nullptr, [this, record]() {
        size_t size = 0;
        const char* data = ImGui::SaveIniSettingsToMemory(&size);
        const std::string text(data ? data : "", data ? size : 0);
        record("The layer strip settings are written into the saved layout", text.find("[NyrexLayerStrip][Strip]") != std::string::npos && text.find("Collapsed=1") != std::string::npos && text.find("Width=180") != std::string::npos, "layout of " + std::to_string(text.size()) + " bytes");
        record("A layout with the layer strip section passes the workspace check", workspace::inspectLayout(text).ok, workspace::inspectLayout(text).reason);
    });
    add([this]() {
        layerStrip_ = LayerStripState{};
        requestWorkspace("uitest-strip");
    }, 4, nullptr, [this, record]() {
        record("Loading a workspace restores the layer strip", layerStrip_.collapsed && layerStrip_.width == 180.0f && std::fabs(layerStrip_.scale - 1.1f) < 0.01f && !layerStrip_.showComposition, std::to_string(layerStrip_.width) + " px, scale " + std::to_string(layerStrip_.scale));
        layerStrip_ = LayerStripState{};
    });
    add([this]() {
        layerStrip_.collapsed = true;
        size_t size = 0;
        const char* data = ImGui::SaveIniSettingsToMemory(&size);
        std::string text(data ? data : "", data ? size : 0);
        const size_t at = text.find("[NyrexLayerStrip][Strip]");
        if (at != std::string::npos) {
            const size_t end = text.find("\n\n", at);
            text.erase(at, end == std::string::npos ? std::string::npos : end - at + 2);
        }
        const ImVec2 view = ImGui::GetMainViewport()->Size;
        workspace::save(userDataDir(), "uitest-old", text, static_cast<int>(view.x), static_cast<int>(view.y), "NyrexVJ test");
        requestWorkspace("uitest-old");
    }, 4, nullptr, [this, record]() {
        record("A workspace from before the layer strip existed restores the default strip", layerStrip_ == LayerStripState{}, layerStrip_.collapsed ? "still narrow" : "default");
    });

    add([this]() {
        showAllWindows();
    }, 4);
    auto statusDock = std::make_shared<ImGuiID>(0);
    add([this, statusDock]() {
        const ImGuiWindow* status = ImGui::FindWindowByName("###status");
        *statusDock = status ? status->DockId : 0;
        size_t size = 0;
        const char* data = ImGui::SaveIniSettingsToMemory(&size);
        std::string text(data ? data : "", data ? size : 0);
        const size_t at = text.find("[Window][status]");
        if (at != std::string::npos) {
            text.replace(at, std::string("[Window][status]").size(), "[Window][stripMaster]");
        }
        const ImVec2 view = ImGui::GetMainViewport()->Size;
        workspace::save(userDataDir(), "uitest-pre104", text, static_cast<int>(view.x), static_cast<int>(view.y), "NyrexVJ 0.103.0");
        if (ImGuiWindow* window = ImGui::FindWindowByName("###status")) {
            ImGui::DockContextQueueUndockWindow(ImGui::GetCurrentContext(), window);
        }
    }, 4, nullptr, [statusDock, record]() {
        const ImGuiWindow* status = ImGui::FindWindowByName("###status");
        record("The Status window floats before a workspace from before 0.104.0 is loaded", *statusDock != 0 && status && status->DockId == 0, status ? (status->DockId == 0 ? "floating" : "docked") : "missing");
    });
    add([this]() {
        requestWorkspace("uitest-pre104");
    }, 6, nullptr, [statusDock, record]() {
        const ImGuiWindow* status = ImGui::FindWindowByName("###status");
        record("A workspace from before 0.104.0 docks the Status window where Master level was", status && *statusDock != 0 && status->DockId == *statusDock, status ? (status->DockId == *statusDock ? "docked at the old place" : (status->DockId == 0 ? "floating" : "docked elsewhere")) : "missing");
    });
    add([this]() {
        setWindowShown("master", false);
        setWindowShown("status", false);
    }, 5, nullptr, [this, record]() {
        const ImGuiWindow* master = ImGui::FindWindowByName("###master");
        const ImGuiWindow* layer = ImGui::FindWindowByName("###layer");
        const ImGuiWindow* status = ImGui::FindWindowByName("###status");
        record("A window that is switched off in View, Windows is not drawn", master && status && !master->Active && !status->Active, master ? (master->Active ? "master still drawn" : "master hidden") : "missing");
        record("The other windows stay when two are switched off", layer && layer->Active && ImGui::FindWindowByName("###deck") && ImGui::FindWindowByName("###deck")->Active, layer ? (layer->Active ? "layer drawn" : "layer hidden") : "missing");
        record("Switching a window off does not draw the others twice or move them out of the window", layer && layer->Pos.x >= -1.0f && layer->Pos.x + layer->Size.x <= ImGui::GetMainViewport()->Size.x + 1.0f, layer ? describe(layer) : "missing");
        size_t size = 0;
        const char* data = ImGui::SaveIniSettingsToMemory(&size);
        const std::string text(data ? data : "", data ? size : 0);
        record("The windows that are switched off are written into the saved layout", text.find("[NyrexWindows][Hidden]") != std::string::npos && text.find("windows=master,status") != std::string::npos, text.find("[NyrexWindows]") != std::string::npos ? "section found" : "section missing");
        record("A layout with the windows section passes the workspace check", workspace::inspectLayout(text).ok, workspace::inspectLayout(text).reason);
        saveWorkspaceAs("uitest-hidden");
    });
    add([this]() {
        showAllWindows();
    }, 5, nullptr, [this, record]() {
        const ImGuiWindow* master = ImGui::FindWindowByName("###master");
        const ImGuiWindow* layer = ImGui::FindWindowByName("###layer");
        record("Switching a window on again puts it back in its tab group", master && layer && master->Active && master->DockId != 0 && master->DockId == layer->DockId, master ? "dock " + std::to_string(master->DockId) : "missing");
        size_t size = 0;
        const char* data = ImGui::SaveIniSettingsToMemory(&size);
        const std::string text(data ? data : "", data ? size : 0);
        record("A layout with every window on has no windows section", text.find("[NyrexWindows]") == std::string::npos, "no section expected");
    });
    add([this]() {
        requestWorkspace("uitest-hidden");
    }, 5, nullptr, [this, record]() {
        const ImGuiWindow* master = ImGui::FindWindowByName("###master");
        record("Loading a workspace brings back the windows that were off when it was saved", !windowShown("master") && !windowShown("status") && windowShown("layer") && master && !master->Active, hiddenWindows_.empty() ? "nothing hidden" : "restored");
    });
    add([this]() {
        requestWorkspace("uitest-old");
    }, 5, nullptr, [this, record]() {
        record("A workspace without the windows section shows every window", hiddenWindows_.empty(), std::to_string(hiddenWindows_.size()) + " hidden");
    });
    add([this]() {
        setWindowShown("browser", false);
        resetWindowLayout();
    }, 6, nullptr, [this, record]() {
        const ImGuiWindow* browser = ImGui::FindWindowByName("###browser");
        record("Reset window layout shows every window again", hiddenWindows_.empty() && browser && browser->Active, hiddenWindows_.empty() ? "all shown" : "still hidden");
    });
    add([]() { ImGui::SetWindowFocus("###audio"); }, 4, nullptr, [this]() { saveWorkspaceAs("uitest-front"); });
    add([]() { ImGui::SetWindowFocus("###status"); }, 4);
    add([this]() { requestWorkspace("uitest-front"); }, 6, nullptr, [record]() {
        const ImGuiWindow* audio = ImGui::FindWindowByName("###audio");
        const ImGuiWindow* status = ImGui::FindWindowByName("###status");
        record("Loading a workspace brings the tab to the front that was in front when it was saved", audio && status && audio->DockTabIsVisible && !status->DockTabIsVisible, audio && audio->DockTabIsVisible ? "Audio in front" : (status && status->DockTabIsVisible ? "Status in front" : "another tab in front"));
    });
    add([this]() { resetWindowLayout(); }, 6);

    add([]() {
        ui::testValueCellLabel = "Level###masterLevel";
        ImGui::SetWindowFocus("###master");
    }, 6);
    add([]() {
        const ImRect cell = ui::testValueCellRect;
        ImGuiIO& io = ImGui::GetIO();
        io.MouseDoubleClickTime = 8.0f;
        io.AddMousePosEvent((cell.Min.x + cell.Max.x) * 0.5f, (cell.Min.y + cell.Max.y) * 0.5f);
    }, 4);
    add([]() { ImGui::GetIO().AddMouseButtonEvent(0, true); }, 3);
    add([]() { ImGui::GetIO().AddMouseButtonEvent(0, false); }, 3);
    add([]() { ImGui::GetIO().AddMouseButtonEvent(0, true); }, 3);
    add([]() { ImGui::GetIO().AddMouseButtonEvent(0, false); }, 4, nullptr, [record]() {
        const ImRect cell = ui::testValueCellRect;
        record("A double-click on the number of a slider opens a field to type a number", ui::testValueCellId != 0 && ImGui::TempInputIsActive(ui::testValueCellId), cell.GetWidth() > 0.0f ? "cell " + std::to_string(cell.GetWidth()) + " px wide" : "the number was not found");
    });
    add([]() {
        ImGui::GetIO().AddInputCharactersUTF8("0.25");
    }, 3);
    press(ImGuiKey_Enter, false, false);
    add(nullptr, 4, nullptr, [this, record]() {
        record("The number typed into the slider is used", std::fabs(engine_.comp.master.level - 0.25f) < 0.006f, std::to_string(engine_.comp.master.level));
        record("The field for the number closes after Enter", !ImGui::TempInputIsActive(ui::testValueCellId), "closed");
        engine_.comp.master.level = 1.0f;
        ImGui::GetIO().MouseDoubleClickTime = 0.30f;
        ui::testValueCellLabel = nullptr;
    });

    add([this]() {
        const fs::path out = fs::path(userDataDir()) / "uitest-layout-share";
        std::error_code ec;
        fs::remove_all(out, ec);
        fs::create_directories(out, ec);
        std::snprintf(workspaceExportFolder_, sizeof(workspaceExportFolder_), "%s", pathToUtf8(out).c_str());
        exportWorkspace("uitest-one", false);
    }, 2, nullptr, [this, record]() {
        const fs::path file = fs::path(userDataDir()) / "uitest-layout-share" / "uitest-one.nyxlayout";
        std::error_code ec;
        record("Export writes a .nyxlayout file for a saved workspace", fs::is_regular_file(file, ec) && workspace::inspectFile(readText(file)).ok, workspaceMessage_);
    });
    add([this]() {
        importWorkspaceFile(pathToUtf8(fs::path(userDataDir()) / "uitest-layout-share" / "uitest-one.nyxlayout"));
    }, 2, nullptr, [this, record]() {
        refreshWorkspaces();
        bool original = false;
        bool copy = false;
        for (const workspace::Entry& entry : workspaces_) {
            original = original || (entry.name == "uitest-one" && entry.valid);
            copy = copy || (entry.name == "uitest-one 2" && entry.valid && entry.width > 0);
        }
        record("Import adds the file under a free name and keeps the original", original && copy, workspaceMessage_);
    });
    add([this]() {
        queueDroppedFiles({pathToUtf8(fs::path(userDataDir()) / "uitest-layout-share" / "uitest-one.nyxlayout")});
    }, 2, nullptr, [this, record]() {
        refreshWorkspaces();
        bool dropped = false;
        for (const workspace::Entry& entry : workspaces_) {
            dropped = dropped || (entry.name == "uitest-one 3" && entry.valid);
        }
        record("Dropping a .nyxlayout file onto the window imports it", dropped, workspaceMessage_);
    });
    add([this]() {
        writeText(fs::path(userDataDir()) / "uitest-layout-share" / "garbage.nyxlayout", "this is not a layout\n");
        refreshWorkspaces();
        importWorkspaceFile(pathToUtf8(fs::path(userDataDir()) / "uitest-layout-share" / "garbage.nyxlayout"));
    }, 2, nullptr, [this, record]() {
        const size_t count = workspaces_.size();
        refreshWorkspaces();
        record("Importing a file that is not a layout is refused and adds nothing", workspaces_.size() == count && !workspaceMessage_.empty(), workspaceMessage_);
        workspaceDeleteArmed_.clear();
        deleteWorkspace("uitest-one 2");
        deleteWorkspace("uitest-one 3");
        workspaceExportFolder_[0] = '\0';
        std::error_code ec;
        fs::remove_all(fs::path(userDataDir()) / "uitest-layout-share", ec);
    });

    add([messed]() {
        const ImGuiWindow* deck = panel(0);
        ImGui::DockBuilderDockWindow("###browser", deck->DockId);
        *messed = Rects{};
    }, 6, nullptr, [original, messed, record]() {
        *messed = captureRects();
        const ImGuiWindow* deck = panel(0);
        const ImGuiWindow* browser = panel(5);
        record("moving a panel into another dock changes the layout", deck && browser && browser->DockId == deck->DockId && browser->DockId != original->dock[5], browser ? "browser dock " + std::to_string(browser->DockId) : "missing");
    });
    shot("rearranged");

    add([this]() { requestWorkspace("uitest-one"); }, 8, nullptr, [original, record]() {
        std::string detail;
        const Rects now = captureRects();
        record("loading the workspace puts every panel back where it was", sameRects(*original, now, 2.0f, detail), detail);
    });

    add([this]() {
        writeText(fs::path(userDataDir()) / "workspaces" / "damaged.ini", "this is not a layout\n\x01\x02 garbage = = =\n");
        workspacesStale_ = true;
        refreshWorkspaces();
        requestWorkspace("damaged");
    }, 6, nullptr, [this, original, record]() {
        bool listedAsDamaged = false;
        for (const workspace::Entry& entry : workspaces_) {
            if (entry.name == "damaged" && !entry.valid && !entry.problem.empty()) {
                listedAsDamaged = true;
            }
        }
        std::string detail;
        const Rects now = captureRects();
        record("a damaged workspace file is listed as damaged", listedAsDamaged, std::to_string(workspaces_.size()) + " entries");
        record("loading it is refused and the layout stays", sameRects(*original, now, 2.0f, detail) && !workspaceMessage_.empty(), workspaceMessage_.empty() ? detail : workspaceMessage_);
    });

    add([this]() {
        ImGui::DockBuilderDockWindow("###browser", panel(0)->DockId);
    }, 6);
    add([this]() { resetWindowLayout(); }, 8, nullptr, [original, record]() {
        std::string detail;
        const Rects now = captureRects();
        record("Reset window layout restores the default arrangement", sameRects(*original, now, 2.0f, detail), detail);
    });

    add([this]() {
        timelineOpen_ = true;
        timelineDockRequest_ = 1;
    }, 10, nullptr, [record]() {
        const ImGuiWindow* timeline = ImGui::FindWindowByName("###timeline");
        const ImGuiWindow* deck = panel(0);
        const bool docked = timeline && timeline->DockId != 0 && deck && timeline->Pos.y >= deck->Pos.y + deck->Size.y - 2.0f && insideMainWindow(timeline, 2.0f);
        std::string detail;
        record("the timeline docks at the bottom of the window", docked && allPanelsUsable(detail), timeline ? describe(timeline) : "missing");
    });
    shot("timeline-bottom");
    add([this]() { timelineDockRequest_ = 2; }, 10, nullptr, [record]() {
        const ImGuiWindow* timeline = ImGui::FindWindowByName("###timeline");
        const ImGuiWindow* deck = panel(0);
        const bool docked = timeline && timeline->DockId != 0 && deck && timeline->Pos.x >= deck->Pos.x + deck->Size.x - 2.0f && insideMainWindow(timeline, 2.0f);
        std::string detail;
        record("the timeline docks on the right of the window", docked && allPanelsUsable(detail), timeline ? describe(timeline) : "missing");
    });
    shot("timeline-right");
    add([this]() { timelineDockRequest_ = 3; }, 10, nullptr, [original, record]() {
        const ImGuiWindow* timeline = ImGui::FindWindowByName("###timeline");
        std::string detail;
        record("the timeline can float again as a window", timeline && timeline->DockId == 0 && insideMainWindow(timeline, 2.0f) && allPanelsUsable(detail), timeline ? describe(timeline) : "missing");
        std::string sizes;
        const Rects now = captureRects();
        record("the other panels get their old sizes back when the timeline leaves its dock", sameRects(*original, now, 8.0f, sizes), sizes);
    });
    add([this]() { timelineDockRequest_ = 1; }, 10);
    add([this]() { timelineOpen_ = false; }, 10, nullptr, [original, record]() {
        std::string sizes;
        const Rects now = captureRects();
        record("the other panels get their old sizes back when the docked timeline is closed", sameRects(*original, now, 8.0f, sizes), sizes);
    });
    add([this]() {
        timelineOpen_ = false;
        resetWindowLayout();
    }, 8, nullptr, [original, record]() {
        std::string detail;
        const Rects now = captureRects();
        record("Reset window layout also takes the timeline out of the layout", sameRects(*original, now, 2.0f, detail), detail);
    });

    const size_t eventCanvasStart = t.steps.size();
    add([this]() {
        EventGraph graph;
        for (const EventNodeType type : {EventNodeType::Event, EventNodeType::Event, EventNodeType::Compare, EventNodeType::Condition, EventNodeType::Delay, EventNodeType::Gate, EventNodeType::State, EventNodeType::Action}) {
            addEventNode(graph, type);
        }
        graph.nodes[0].kind = EventKind::Target;
        graph.nodes[0].target = "macro/1";
        graph.nodes[1].kind = EventKind::Beat;
        graph.nodes[2].in[0] = 1;
        graph.nodes[3].in[0] = 1;
        graph.nodes[3].in[1] = 3;
        graph.nodes[4].in[0] = 2;
        graph.nodes[5].in[0] = 5;
        graph.nodes[5].in[1] = 4;
        graph.nodes[6].in[0] = 6;
        graph.nodes[6].mode = StateMode::Counter;
        graph.nodes[7].in[0] = 7;
        graph.nodes[7].target = "master/level";
        events_.setGraph(graph);
        settings_.eventMode = "dry";
        eventsOpen_ = true;
        eventsExpandAll_ = true;
    }, 12, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###eventWindow");
        const bool shown = window != nullptr && !window->Hidden && insideMainWindow(window, 2.0f);
        record("the event automation window opens inside the main window", shown, window ? describe(window) : "missing");
        record("a graph with every node type is valid and runs in dry run", events_.runner().plan().valid() && events_.runner().state() == EventState::DryRun, std::to_string(events_.runner().plan().errors.size()) + " errors");
        record("the node editors fit in the window without a crash", window != nullptr && window->ContentSize.y > ImGui::GetFrameHeight() * 20.0f, window ? std::to_string(window->ContentSize.y) : "missing");
    });
    shot("event-automation");
    const auto eventBefore = std::make_shared<EventGraph>();
    add([this, eventBefore]() {
        *eventBefore = events_.graph();
        eventCanvas_ = CanvasState();
        eventCanvasView_ = true;
    }, 16, nullptr, [this, record, eventBefore]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###eventWindow");
        const bool shown = window != nullptr && !window->Hidden && insideMainWindow(window, 2.0f);
        const EventGraph& now = events_.graph();
        const bool placed = std::all_of(now.nodes.begin(), now.nodes.end(), [](const EventNode& node) { return node.placed; });
        record("the event canvas draws a graph with every node type inside the window", shown && eventCanvasView_ && eventCanvas_.zoom > 0.05f, window ? describe(window) : "missing");
        record("the canvas places the nodes and leaves the logic of the graph as it was", placed && eventGraphLogicEqual(*eventBefore, now), std::to_string(now.nodes.size()) + " nodes");
        record("placing the nodes on the canvas does not stop the running graph", events_.runner().plan().valid() && events_.runner().state() == EventState::DryRun, std::to_string(events_.runner().plan().errors.size()) + " errors");
    });
    shot("event-canvas");
    const auto canvasTimes = std::make_shared<std::array<std::vector<double>, 2>>();
    const auto canvasFrames = std::make_shared<int>(0);
    const auto canvasLast = std::make_shared<std::chrono::steady_clock::time_point>();
    add([this, canvasTimes, canvasFrames, canvasLast]() {
        EventGraph big;
        for (size_t i = 0; i < kEventMaxNodes; ++i) {
            addEventNode(big, i == 0 ? EventNodeType::Event : (i + 1 == kEventMaxNodes ? EventNodeType::Action : EventNodeType::Delay));
            if (i > 0) {
                big.nodes[i].in[0] = i + 1 == kEventMaxNodes ? big.nodes[1].id : big.nodes[0].id;
            }
        }
        big.nodes[0].kind = EventKind::Beat;
        big.nodes[kEventMaxNodes - 1].target = "master/level";
        events_.setGraph(big);
        eventCanvas_ = CanvasState();
        eventCanvasView_ = true;
        *canvasTimes = {};
        *canvasFrames = 0;
        *canvasLast = std::chrono::steady_clock::now();
    }, kPaceTurns * kPaceFrames * 2, [this, canvasTimes, canvasFrames, canvasLast]() {
        const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
        const int place = (*canvasFrames)++ % kPaceFrames;
        if (place >= kPaceSettle) {
            (*canvasTimes)[eventsOpen_ ? 0 : 1].push_back(std::chrono::duration<double, std::milli>(now - *canvasLast).count());
        }
        if (place + 1 == kPaceFrames) {
            eventsOpen_ = !eventsOpen_;
        }
        *canvasLast = now;
        return false;
    }, [this, record, canvasTimes, eventBefore]() {
        const auto median = [](std::vector<double> values) {
            if (values.empty()) {
                return 0.0;
            }
            std::sort(values.begin(), values.end());
            return values[values.size() / 2];
        };
        const std::vector<double>& open = (*canvasTimes)[0];
        const std::vector<double>& closed = (*canvasTimes)[1];
        constexpr std::ptrdiff_t counted = kPaceFrames - kPaceSettle;
        const bool complete = open.size() == static_cast<size_t>(kPaceTurns * counted) && closed.size() == open.size();
        std::vector<double> added;
        for (std::ptrdiff_t turn = 0; complete && turn < kPaceTurns; ++turn) {
            const double with = median(std::vector<double>(open.begin() + turn * counted, open.begin() + (turn + 1) * counted));
            const double without = median(std::vector<double>(closed.begin() + turn * counted, closed.begin() + (turn + 1) * counted));
            added.push_back(with - without);
        }
        std::sort(added.begin(), added.end());
        const double usual = median(closed);
        const double more = median(added);
        record("the event canvas with 64 nodes draws and the graph still runs", events_.graph().nodes.size() == kEventMaxNodes && events_.runner().plan().valid(), std::to_string(events_.graph().nodes.size()) + " nodes, " + std::to_string(events_.runner().plan().errors.size()) + " errors");
        record("the frame time with the event canvas of 64 nodes open stays close to the frame time with it closed", complete && more < usual * 0.5 + 15.0, "closed " + std::to_string(usual) + " ms, open " + std::to_string(more) + " ms more" + (added.empty() ? std::string(", turns missing") : ", " + std::to_string(added.size()) + " turns from " + std::to_string(added.front()) + " to " + std::to_string(added.back()) + " ms"));
        events_.setGraph(*eventBefore);
        eventsOpen_ = true;
    });
    add([this]() {
        EventGraph broken = events_.graph();
        broken.nodes[7].in[0] = 0;
        events_.setGraph(broken);
    }, 6, nullptr, [this, record]() {
        record("a graph with an open input shows its error and stays off", !events_.runner().plan().valid() && events_.runner().state() == EventState::Invalid, std::to_string(events_.runner().plan().errors.size()) + " errors");
    });
    add([this]() {
        eventCanvasView_ = false;
        eventsExpandAll_ = false;
        eventsOpen_ = false;
        settings_.eventMode = "off";
        events_.setGraph(EventGraph());
    }, 6, nullptr, [this, record]() {
        record("closing the event automation window and switching it off leaves nothing running", events_.runner().state() == EventState::Off && events_.graph().nodes.empty(), "");
    });
    const size_t eventCanvasEnd = t.steps.size();

    const auto geoHash = std::make_shared<uint64_t>(0);
    add([this, geoHash]() {
        openCreator();
        GeometryGraph graph = makeDefaultGeometryGraph();
        graph.name = "Interface graph";
        docAddGraph(creator_->doc, graph);
        DocObject object;
        object.kind = PrimitiveKind::Graph;
        object.name = "Interface object";
        object.graph = "Interface graph";
        creator_->doc.objects.push_back(object);
        creator_->selectKind = CreatorSelect::Object;
        creator_->selectIndex = static_cast<int>(creator_->doc.objects.size()) - 1;
        *geoHash = geometryGraphHash(creator_->doc.graphs.back());
        openGeometryCanvas(true);
    }, 24, nullptr, [this, record, geoHash]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###geoCanvasWindow");
        const bool shown = window != nullptr && !window->Hidden && insideMainWindow(window, 2.0f);
        record("the geometry graph canvas opens inside the main window", shown, window ? describe(window) : "missing");
        record("drawing the geometry graph canvas leaves the graph as it was", !creator_->doc.graphs.empty() && geometryGraphHash(creator_->doc.graphs.back()) == *geoHash, "");
    });
    shot("geometry-canvas");
    add([this]() {
        openGeometryCanvas(false);
        creatorOpen_ = false;
    }, 8);

    const size_t alphaCreatorStart = t.steps.size();
    add([this]() {
        openCreator();
        creator_->doc = makeDefaultDoc();
        creator_->doc.background.transparent = true;
        creator_->doc.background.opacity = 0.6f;
        creator_->selectKind = CreatorSelect::Scene;
        creator_->rebuild = true;
    }, 30, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###creator");
        const bool shown = window != nullptr && !window->Hidden && insideMainWindow(window, 2.0f);
        record("the Clip Creator draws the background controls and the checker preview of a transparent scene", shown && creator_->doc.background.transparent && creator_->doc.background.opacity == 0.6f, window ? describe(window) : "missing");
    });
    shot("creator-transparent");
    add([this]() {
        creator_->doc.background.transparent = false;
        creator_->doc.background.color = {0.2f, 0.4f, 0.6f};
        creator_->doc.background.opacity = 1.0f;
        creator_->rebuild = true;
    }, 20, nullptr, [this, record]() {
        record("the Clip Creator draws a scene with a solid background colour", !creator_->doc.background.transparent && creator_->doc.background.color[2] == 0.6f, "");
    });
    shot("creator-solid");
    add([this]() {
        creator_->doc.background.transparent = true;
        creator_->doc.objects[0].material.opacity = 0.5f;
        creator_->selectKind = CreatorSelect::Object;
        creator_->selectIndex = 0;
        creator_->rebuild = true;
    }, 24, nullptr, [this, record]() {
        record("the Clip Creator draws a translucent object", creator_->doc.objects[0].material.opacity == 0.5f && creator_->selectKind == CreatorSelect::Object, "");
    });
    shot("creator-object-opacity");
    add([this]() {
        creator_->doc.background.transparent = false;
        creator_->doc.objects[0].material.opacity = 1.0f;
        creator_->rebuild = true;
        setCreatorWorkspace(1);
    }, 24, nullptr, [record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###creator");
        bool presets = false;
        bool values = false;
        for (const ImGuiWindow* child : GImGui->Windows) {
            const std::string name = child->Name;
            presets = presets || (name.find("creatorMaterialPresets") != std::string::npos && child->Active);
            values = values || (name.find("creatorMaterialValues") != std::string::npos && child->Active);
        }
        const bool menuBar = window != nullptr && (window->Flags & ImGuiWindowFlags_MenuBar) != 0;
        record("the Clip Creator has a menu bar and its Shading workspace shows the material presets and values of the selected object", menuBar && presets && values, window ? describe(window) : "missing");
    });
    shot("creator-shading");
    const auto scrollMaterialDown = []() {
        for (ImGuiWindow* child : GImGui->Windows) {
            if (child->Active && std::string(child->Name).find("creatorMaterial") != std::string::npos) {
                ImGui::SetScrollY(child, child->ScrollMax.y);
            }
        }
    };
    const auto drawnInShading = [](const char* label) { return !idaudit::placesOf(tr(label), "creatorMaterial").empty(); };
    add([this]() { creator_->doc.objects[0].material.picture.kind = PictureKind::Below; }, 3);
    add(scrollMaterialDown, 4, nullptr, [this, record, drawnInShading]() {
        record("the Shading workspace offers a picture for the surface of an object", drawnInShading("Mirror left/right"), "");
        creator_->doc.objects[0].kind = PrimitiveKind::Model;
    });
    add(nullptr, 3, nullptr, [record, drawnInShading]() { record("the Shading workspace shows the material of a model", drawnInShading("Wireframe"), ""); });
    add(scrollMaterialDown, 4, nullptr, [this, record, drawnInShading]() {
        record("and offers a picture for the model", drawnInShading("Mirror left/right"), "");
        creator_->doc.objects[0].kind = PrimitiveKind::Sphere;
        creator_->doc.objects[0].material.picture = DocPicture{};
    });
    add([this]() { setCreatorWorkspace(0); }, 6, nullptr, [record]() {
        bool presets = false;
        for (const ImGuiWindow* child : GImGui->Windows) {
            presets = presets || (std::string(child->Name).find("creatorMaterialPresets") != std::string::npos && child->Active);
        }
        record("the Clip Creator goes back to the Layout workspace", !presets, "");
    });
    add([this]() { creatorOpen_ = false; }, 4);
    const size_t alphaCreatorEnd = t.steps.size();

    const auto savedComp = std::make_shared<std::unique_ptr<Composition>>();
    const auto savedBlackout = std::make_shared<bool>(false);
    add([this, savedComp, savedBlackout]() {
        *savedComp = std::make_unique<Composition>(engine_.comp);
        *savedBlackout = engine_.blackout;
        KnobSet& knobs = engine_.comp.modulators.knobs;
        knobs = KnobSet{};
        knobs[0].name = "Intro";
        KnobBinding first;
        first.target = "layer/1/opacity";
        first.curve = {Keyframe{0.0, 0.0f, KeyShape::Linear}, Keyframe{0.5, 0.9f, KeyShape::Linear}, Keyframe{1.0, 1.0f, KeyShape::Linear}};
        KnobBinding second;
        second.target = "master/level";
        second.invert = true;
        KnobBinding third;
        third.target = "mixer/crossfader";
        third.outLow = 0.2f;
        third.outHigh = 0.6f;
        knobs[0].bindings = {first, second, third};
        knobs[1].name = "Looks";
        knobs[1].scope = KnobScope::Layer;
        knobs[1].scopeIndex = 1;
        knobs[1].source = BandLfo1;
        KnobBinding looks;
        looks.target = "layer/2/opacity";
        knobs[1].bindings = {looks};
        control_.setTarget(controlTargetIndex("macro/1"), 0.25f);
        dashboardOpen_ = true;
        dashboardExpandAll_ = true;
        knobCurveKnob_ = 0;
        knobCurveBinding_ = 0;
    }, 14, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###dashboardWindow");
        const bool shown = window != nullptr && !window->Hidden && insideMainWindow(window, 2.0f);
        record("the dashboard window opens inside the main window", shown, window ? describe(window) : "missing");
        record("the dashboard knobs fit in the window without a crash", window != nullptr && window->ContentSize.y > ImGui::GetFrameHeight() * 20.0f, window ? std::to_string(window->ContentSize.y) : "missing");
        const float opacity = control_.router().value(controlTargetIndex("layer/1/opacity"));
        const float level = control_.router().value(controlTargetIndex("master/level"));
        const float fade = control_.router().value(controlTargetIndex("mixer/crossfader"));
        const std::string detail = std::to_string(opacity) + " " + std::to_string(level) + " " + std::to_string(fade);
        record("one knob moves three controls through their own curve, direction and range", std::fabs(opacity - 0.45f) < 0.02f && std::fabs(level - 0.75f) < 0.02f && std::fabs(fade - 0.3f) < 0.02f, detail);
        record("the knob statuses are reported as following", knobs_.bindingStatus(0, 0) == KnobStatus::Following && knobs_.writes() > 0, std::to_string(knobs_.writes()) + " writes");
    });
    shot("dashboard");
    add([this]() {
        control_.setTarget(controlTargetIndex("master/level"), 0.1f);
    }, 6, nullptr, [this, record]() {
        const float level = control_.router().value(controlTargetIndex("master/level"));
        record("a control moved by hand stays with the hand and the others keep following", std::fabs(level - 0.1f) < 0.02f && knobs_.bindingStatus(0, 1) == KnobStatus::Overridden && knobs_.bindingStatus(0, 0) == KnobStatus::Following, std::to_string(level));
    });
    add([this]() {
        knobs_.releaseAll();
    }, 6, nullptr, [this, record]() {
        const float level = control_.router().value(controlTargetIndex("master/level"));
        record("giving the controls back lets the knob move them again", std::fabs(level - 0.75f) < 0.02f && knobs_.overriddenCount() == 0, std::to_string(level));
    });
    add([this]() {
        dashboardExpandAll_ = false;
        dashboardOpen_ = false;
        engine_.comp.modulators.knobs = KnobSet{};
        knobs_.releaseAll();
    }, 6, nullptr, [this, record]() {
        record("closing the dashboard and clearing the knobs leaves nothing running", !knobsInUse(engine_.comp.modulators.knobs) && knobs_.overriddenCount() == 0, "");
    });

    add([this, savedComp, savedBlackout]() {
        KnobSet& knobs = engine_.comp.modulators.knobs;
        knobs = KnobSet{};
        size_t knob = 0;
        for (const ControlTarget& target : controlTargets()) {
            if (target.id.rfind("macro/", 0) == 0 || target.kind == ControlKind::Toggle || !knobTargetUsable(target.id)) {
                continue;
            }
            while (knob < knobs.size() && knobs[knob].bindings.size() >= static_cast<size_t>(kMaxKnobBindings)) {
                ++knob;
            }
            if (knob >= knobs.size()) {
                break;
            }
            KnobBinding binding;
            binding.target = target.id;
            binding.outLow = 0.1f;
            binding.outHigh = 0.9f;
            binding.curve = {Keyframe{0.0, 0.0f, KeyShape::Smooth}, Keyframe{0.5, 0.8f, KeyShape::Linear}, Keyframe{1.0, 1.0f, KeyShape::Linear}};
            knobs[knob].bindings.push_back(binding);
        }
        size_t used = 0;
        for (const Knob& entry : knobs) {
            used += entry.bindings.size();
        }
        const int frames = 300;
        const auto begin = std::chrono::steady_clock::now();
        for (int i = 0; i < frames; ++i) {
            for (int m = 0; m < kMacroCount; ++m) {
                control_.setTarget(controlTargetIndex("macro/" + std::to_string(m + 1)), static_cast<float>((i + m * 7) % 100) / 100.0f);
            }
            updateKnobs(0.016);
        }
        const double micros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - begin).count() / frames;
        knobCostMicros_ = micros;
        knobCostBindings_ = used;
        knobs = KnobSet{};
        knobs_.releaseAll();
        updateKnobs(0.016);
        if (*savedComp) {
            engine_.comp = **savedComp;
            savedComp->reset();
        }
        engine_.blackout = *savedBlackout;
    }, 4, nullptr, [this, record]() {
        record("all knobs with every binding and a curve cost less than a millisecond a frame on the real control system", knobCostMicros_ < 1000.0 && knobCostBindings_ >= 100, std::to_string(knobCostBindings_) + " bindings, " + std::to_string(knobCostMicros_) + " microseconds a frame");
    });

    const auto soundState = std::make_shared<std::unique_ptr<Composition>>();
    const auto soundFile = std::make_shared<fs::path>();
    add([this, soundState, soundFile, record]() {
        *soundState = std::make_unique<Composition>(engine_.comp);
        std::error_code ec;
        *soundFile = pathFromUtf8(mediaDirectory()) / "Interface Tone.wav";
        fs::create_directories(soundFile->parent_path(), ec);
        writeToneWav(*soundFile, 40.0, 48000, 0.5);
        rescanLibrary();
        const int clip = clipIndexByName(audioClipName("Interface Tone"));
        record("a wav file in the media folder becomes an audio clip", clip >= 0 && clipLibrary()[static_cast<size_t>(clip)].isAudio(), "clip " + std::to_string(clip));
        engine_.comp.audioMix = ClipAudioMix{};
        engine_.comp.layers[0].cells[0] = clip;
        engine_.trigger(0, 0);
        settings_.clipAudio = true;
        settings_.clipAudioDevice = ClipAudioSystem::simulatedId();
        settings_.clipAudioOffsetMs = 0.0f;
        clipAudioOpen_ = true;
    }, 400, [this]() { return clipAudio_.driver().status(0).audible && clipAudio_.driver().status(0).primed; }, [this, record]() {
        const LayerAudioStatus status = clipAudio_.driver().status(0);
        record("an audio clip on layer 1 starts to play through the simulated output", clipAudio_.running() && status.audible && status.primed && status.feed.open, "audible " + std::to_string(status.audible) + ", primed " + std::to_string(status.primed) + ", " + status.feed.error);
    });
    add([this]() {
        clipAudio_.driver().mixer().clearStats();
    }, 120, nullptr, [this, record]() {
        const LayerAudioStatus status = clipAudio_.driver().status(0);
        const MixerStats stats = clipAudio_.driver().mixerStats();
        record("the sound has a level and follows the layer without gaps", stats.layerPeak[0] > 0.2f && stats.layerPeak[0] < 0.7f && status.underruns == 0, "peak " + std::to_string(stats.layerPeak[0]) + ", gaps " + std::to_string(status.underruns));
        record("the sound stays within 60 ms of the layer clock", std::fabs(status.drift) < 0.06 && status.restarts <= 2, "offset " + std::to_string(status.drift * 1000.0) + " ms, restarts " + std::to_string(status.restarts));
        record("the output reports its latency and the mixer its load", clipAudio_.driver().outputRunning() && clipAudio_.driver().outputLatency() >= 0.0 && stats.maxLoadPercent < 50.0, std::to_string(clipAudio_.driver().outputLatency() * 1000.0) + " ms, load " + std::to_string(stats.maxLoadPercent) + " %");
        const ImGuiWindow* window = ImGui::FindWindowByName("###clipAudioWindow");
        record("the clip sound window opens inside the main window", window != nullptr && !window->Hidden && insideMainWindow(window, 2.0f) && window->ContentSize.y > ImGui::GetFrameHeight() * 10.0f, window ? describe(window) : "missing");
        record("the sound controls exist with their own ids", controlTargetIndex("sound/layer/1/level") >= 0 && controlTargetIndex("sound/group/2/solo") >= 0 && controlTargetIndex("sound/master/mute") >= 0 && controlTargetIndex("sound/master/solo") < 0, "");
    });
    shot("clip-sound");
    add([this]() {
        control_.setTarget(controlTargetIndex("sound/layer/1/mute"), 1.0f);
    }, 30, nullptr, [this, record]() {
        record("muting the layer through its control silences the sound", engine_.comp.audioMix.layers[0].mute && clipAudio_.driver().mixerStats().layerPeak[0] < 0.001f, std::to_string(clipAudio_.driver().mixerStats().layerPeak[0]));
    });
    add([this]() {
        control_.setTarget(controlTargetIndex("sound/layer/1/mute"), 0.0f);
        control_.setTarget(controlTargetIndex("sound/layer/1/level"), 0.0f);
    }, 30, nullptr, [this, record]() {
        record("the level control at its minimum is silent and at 0 dB it returns", engine_.comp.audioMix.layers[0].gainDb <= kMinStripDb + 0.01f && clipAudio_.driver().mixerStats().layerPeak[0] < 0.001f, std::to_string(engine_.comp.audioMix.layers[0].gainDb));
    });
    add([this]() {
        engine_.comp.audioMix.layers[0].gainDb = 12.0f;
        engine_.comp.audioMix.master.gainDb = 12.0f;
        engine_.comp.audioMix.limiter = true;
        engine_.comp.audioMix.ceilingDb = -1.0f;
        clipAudio_.driver().mixer().clearStats();
    }, 90, nullptr, [this, record]() {
        const MixerStats stats = clipAudio_.driver().mixerStats();
        const float ceiling = dbToGain(-1.0f) * 1.0001f;
        record("a very loud mix is held under the ceiling by the limiter without clipping", stats.clippedSamples == 0 && std::max(stats.peakLeft, stats.peakRight) <= ceiling && stats.limiterReductionDb > 3.0f, "peak " + std::to_string(std::max(stats.peakLeft, stats.peakRight)) + ", reduction " + std::to_string(stats.limiterReductionDb) + " dB, clipped " + std::to_string(stats.clippedSamples));
    });
    add([this]() {
        engine_.comp.audioMix.limiter = false;
        clipAudio_.driver().mixer().clearStats();
    }, 60, nullptr, [this, record]() {
        const MixerStats stats = clipAudio_.driver().mixerStats();
        record("without the limiter the clipping is counted instead of hidden", stats.clippedSamples > 0, std::to_string(stats.clippedSamples));
    });
    add([this]() {
        engine_.comp.audioMix = ClipAudioMix{};
        engine_.comp.layers[0].playback[0].speed = 2.0f;
        clipAudio_.driver().mixer().clearStats();
    }, 120, nullptr, [this, record]() {
        const LayerAudioStatus status = clipAudio_.driver().status(0);
        record("the sound follows a layer that plays at double speed", status.audible && std::fabs(status.drift) < 0.08 && status.rate > 1.8 && status.rate < 2.2, "offset " + std::to_string(status.drift * 1000.0) + " ms, speed " + std::to_string(status.rate));
    });
    add([this]() {
        engine_.comp.layers[0].playback[0].speed = 1.0f;
        engine_.comp.layers[0].bypass = true;
    }, 40, nullptr, [this, record]() {
        record("a hidden layer is silent", !clipAudio_.driver().status(0).audible, "");
        engine_.comp.layers[0].bypass = false;
    });
    add([]() {}, 200, [this]() { return clipAudio_.driver().status(0).audible; }, [this, record]() {
        record("the sound resumes when the layer is shown again", clipAudio_.driver().status(0).audible, "restarts " + std::to_string(clipAudio_.driver().status(0).restarts));
    });
    const auto onTimes = std::make_shared<std::vector<double>>();
    const auto offTimes = std::make_shared<std::vector<double>>();
    const auto lastTick = std::make_shared<std::chrono::steady_clock::time_point>();
    const auto percentile = [](std::vector<double> values, double fraction) {
        if (values.empty()) {
            return 0.0;
        }
        std::sort(values.begin(), values.end());
        return values[std::min(values.size() - 1, static_cast<size_t>(static_cast<double>(values.size()) * fraction))];
    };
    add([this]() {
        for (int layer = 1; layer < 4; ++layer) {
            engine_.comp.layers[static_cast<size_t>(layer)].cells[0] = engine_.comp.layers[0].cells[0];
            engine_.trigger(layer, 0);
        }
    }, 400, [this]() {
        for (int layer = 0; layer < 4; ++layer) {
            const LayerAudioStatus status = clipAudio_.driver().status(layer);
            if (!status.audible || !status.primed) {
                return false;
            }
        }
        return true;
    }, [this, record]() {
        int playing = 0;
        for (int layer = 0; layer < 4; ++layer) {
            playing += clipAudio_.driver().status(layer).audible ? 1 : 0;
        }
        record("four layers play the same audio clip at once", playing == 4, std::to_string(playing) + " of 4 layers audible");
    });
    add([this, onTimes, lastTick]() {
        clipAudio_.clearCost();
        clipAudio_.driver().mixer().clearStats();
        onTimes->clear();
        *lastTick = std::chrono::steady_clock::now();
    }, 80, [onTimes, lastTick]() {
        const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
        onTimes->push_back(std::chrono::duration<double, std::milli>(now - *lastTick).count());
        *lastTick = now;
        return false;
    }, [this, record]() {
        const ClipAudioCost cost = clipAudio_.cost();
        const MixerStats stats = clipAudio_.driver().mixerStats();
        unsigned long long gaps = 0;
        for (int layer = 0; layer < 4; ++layer) {
            gaps += clipAudio_.driver().status(layer).underruns;
        }
        record("four layers of sound cost the render thread less than a millisecond a frame", cost.samples >= 40 && cost.p99Micros < 1000.0, std::to_string(cost.samples) + " frames, average " + std::to_string(cost.averageMicros) + " us, p95 " + std::to_string(cost.p95Micros) + " us, p99 " + std::to_string(cost.p99Micros) + " us, highest " + std::to_string(cost.maxMicros) + " us");
        record("four layers of sound mix without gaps and with room to spare", gaps == 0 && stats.maxLoadPercent < 60.0, "gaps " + std::to_string(gaps) + ", mixing load " + std::to_string(stats.loadPercent) + " %, highest " + std::to_string(stats.maxLoadPercent) + " %");
    });
    add([this, offTimes, lastTick]() {
        settings_.clipAudio = false;
        offTimes->clear();
        *lastTick = std::chrono::steady_clock::now();
    }, 80, [offTimes, lastTick]() {
        const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
        offTimes->push_back(std::chrono::duration<double, std::milli>(now - *lastTick).count());
        *lastTick = now;
        return false;
    }, [this, record, onTimes, offTimes, percentile]() {
        record("switching clip sound off stops the output and the feeder", !clipAudio_.running() && !clipAudio_.driver().outputRunning() && !clipAudio_.driver().feeder().status(0).open, "");
        const double onP50 = percentile(*onTimes, 0.5);
        const double onP95 = percentile(*onTimes, 0.95);
        const double onP99 = percentile(*onTimes, 0.99);
        const double offP50 = percentile(*offTimes, 0.5);
        const double offP95 = percentile(*offTimes, 0.95);
        const double offP99 = percentile(*offTimes, 0.99);
        record("the frame time with four layers of sound stays close to the frame time without", onP50 < offP50 * 1.5 + 15.0 && onP95 < offP95 * 1.5 + 30.0, "with sound p50 " + std::to_string(onP50) + " ms, p95 " + std::to_string(onP95) + " ms, p99 " + std::to_string(onP99) + " ms; without p50 " + std::to_string(offP50) + " ms, p95 " + std::to_string(offP95) + " ms, p99 " + std::to_string(offP99) + " ms");
    });
    add([this, soundState, soundFile]() {
        clipAudioOpen_ = false;
        settings_.clipAudioDevice.clear();
        if (*soundState) {
            engine_.comp = **soundState;
            soundState->reset();
        }
        std::error_code ec;
        fs::remove(*soundFile, ec);
    }, 6);

    const auto media = std::make_shared<MediaTestState>();
    const auto settled = [](std::array<Layer, kLayerCount> layers) {
        for (Layer& layer : layers) {
            layer.activeColumn = -1;
        }
        return layers;
    };
    add([this, media, record]() {
        media->saved = std::make_unique<Composition>(engine_.comp);
        std::error_code ec;
        media->base = fs::temp_directory_path() / "nvj_ui_media";
        fs::remove_all(media->base, ec);
        const std::string goneStem = "Interface Café 日本";
        media->goneName = imageClipName(goneStem);
        media->goneFile = media->base / pathFromUtf8("Übung Ordner 日本") / pathFromUtf8("interface café 日本.PNG");
        writeTestPng(media->goneFile, 32, 24, 3);
        const fs::path mediaFolder = pathFromUtf8(mediaDirectory());
        media->twinA = mediaFolder / "Interface Twin A.png";
        media->twinB = mediaFolder / "Interface Twin B.png";
        writeTestPng(media->twinA, 40, 30, 9);
        fs::copy_file(media->twinA, media->twinB, fs::copy_options::overwrite_existing, ec);
        media->farFile = media->base / "Far Away" / "Interface Far.png";
        writeTestPng(media->farFile, 16, 16, 5);
        media->collectFolder = media->base / "Collected";
        media->gone = clipIndexOrMissing(media->goneName);
        rescanLibrary();
        engine_.syncLibrary();
        media->twinAClip = clipIndexByName(imageClipName("Interface Twin A"));
        media->twinBClip = clipIndexByName(imageClipName("Interface Twin B"));
        engine_.comp.deckUsed[2] = true;
        engine_.comp.layers[0].cells[0] = media->gone;
        engine_.comp.layers[0].playback[0].speed = 0.5f;
        engine_.comp.layers[1].cells[2] = media->gone;
        engine_.comp.decks[2].layers[0].cells[3] = media->gone;
        engine_.comp.layers[2].cells[0] = media->twinAClip;
        engine_.comp.layers[2].cells[1] = media->twinBClip;
        engine_.trigger(0, 0);
        mediaManagerOpen_ = true;
        mediaUi_.tab = 0;
        mediaUi_.requestTab = true;
        const std::string json = compositionToJson(engine_.comp);
        auto loaded = std::make_unique<Composition>();
        std::string error;
        std::vector<std::string> warnings;
        const bool parsed = compositionFromJson(json, *loaded, error, &warnings);
        const bool first = parsed && loaded->layers[0].cells[0] == media->gone;
        const bool second = parsed && loaded->layers[1].cells[2] == media->gone;
        const bool otherDeck = parsed && loaded->decks[2].layers[0].cells[3] == media->gone;
        const bool kept = parsed && loaded->layers[0].playback[0].speed == 0.5f;
        record("a clip whose file is missing keeps its name when the project is saved and loaded again", media->gone >= 0 && first && second && otherDeck && kept, error + " first " + std::to_string(first) + ", second " + std::to_string(second) + ", other deck " + std::to_string(otherDeck) + ", speed " + std::to_string(kept));
        record("loading such a project tells which clip has no file", std::any_of(warnings.begin(), warnings.end(), [](const std::string& line) { return line.find("Interface Caf") != std::string::npos; }), warnings.empty() ? "no warning" : warnings.front());
    }, 30, nullptr, [this, media, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###mediaManagerWindow");
        record("the media manager opens inside the main window", window != nullptr && !window->Hidden && insideMainWindow(window, 2.0f), window ? describe(window) : "missing");
        const std::vector<media::MissingItem> missing = media::missingItems(engine_.comp, clipLibrary());
        size_t references = 0;
        bool placeholder = false;
        for (const media::MissingItem& item : missing) {
            if (item.clip == media->gone) {
                references = item.references;
                placeholder = item.placeholder;
            }
        }
        record("the missing clip is listed with all places that use it, also in other decks", references == 3 && placeholder, std::to_string(references) + " places");
        MediaPlayer* player = engine_.mediaPlayer(media->gone);
        record("playing a clip without a file fails quietly and the engine keeps running", player != nullptr && player->state() != MediaState::Ready, player ? std::to_string(static_cast<int>(player->state())) : "no player");
    });
    shot("media-manager-missing");
    add([this, media]() {
        std::vector<media::MissingItem> missing = media::missingItems(engine_.comp, clipLibrary());
        mediaManager_.startFolderScan(std::move(missing), pathToUtf8(media->base));
    }, 600, [this]() { return mediaUi_.scan.has_value(); }, [this, media, record]() {
        bool matched = false;
        std::string found;
        if (mediaUi_.scan) {
            for (const media::Candidate& candidate : mediaUi_.scan->candidates) {
                if (candidate.clip == media->gone) {
                    matched = true;
                    found = candidate.path;
                }
            }
        }
        record("searching a folder finds the file by name, with other letter case, an accent and Japanese letters", matched && !mediaUi_.scan->scan.truncated, found.empty() ? "nothing" : found);
    });
    add([this, media]() {
        mediaManager_.startRelink({{media->goneName, pathToUtf8(media->goneFile)}}, mediaDirectory());
    }, 900, [this, media]() {
        const std::vector<ClipDef>& library = clipLibrary();
        MediaPlayer* player = engine_.mediaPlayer(media->gone);
        return media->gone >= 0 && !library[static_cast<size_t>(media->gone)].missing && player != nullptr && player->poll() == MediaState::Ready;
    }, [this, media, record]() {
        const ClipDef& clip = clipLibrary()[static_cast<size_t>(media->gone)];
        record("linking the file copies it into the media folder and the clip loads without a restart", !clip.missing && fs::exists(pathFromUtf8(clip.path)) && fs::exists(media->goneFile), clip.path);
        record("the cells in every deck keep pointing at the linked clip", engine_.comp.layers[0].cells[0] == media->gone && engine_.comp.layers[1].cells[2] == media->gone && engine_.comp.decks[2].layers[0].cells[3] == media->gone && engine_.comp.layers[0].playback[0].speed == 0.5f, "");
        record("the original file stays where it was", fs::exists(media->goneFile), media->goneFile.string());
    });
    add([this, media]() {
        std::vector<media::HashInput> inputs;
        const std::vector<ClipDef>& library = clipLibrary();
        for (size_t i = 0; i < library.size() && inputs.size() < media::kMaxHashFiles; ++i) {
            if (isFileClipName(library[i].name) && !library[i].missing && !library[i].path.empty()) {
                inputs.push_back({i, library[i].name, library[i].path});
            }
        }
        mediaManager_.startDuplicates(std::move(inputs));
        mediaUi_.tab = 1;
        mediaUi_.requestTab = true;
    }, 600, [this]() { return mediaUi_.duplicates.has_value(); }, [this, media, record]() {
        bool pair = false;
        if (mediaUi_.duplicates) {
            for (const media::DuplicateGroup& group : mediaUi_.duplicates->groups) {
                bool a = false;
                bool b = false;
                for (const media::DuplicateMember& member : group.members) {
                    a = a || static_cast<int>(member.index) == media->twinAClip;
                    b = b || static_cast<int>(member.index) == media->twinBClip;
                }
                pair = pair || (a && b);
            }
        }
        record("two files with the same content under different names are found as duplicates", pair, mediaUi_.duplicates ? std::to_string(mediaUi_.duplicates->groups.size()) + " groups" : "no result");
    });
    shot("media-manager-duplicates");
    add([this, media]() {
        replaceClipEverywhere(engine_.comp, media->twinBClip, media->twinAClip, true);
    }, 50, nullptr, [this, media, record]() {
        record("merging duplicates moves the cells to one clip and leaves both files on the disk", engine_.comp.layers[2].cells[1] == media->twinAClip && fs::exists(media->twinA) && fs::exists(media->twinB), "");
        undoEdit();
    });
    add([]() {}, 6, nullptr, [this, media, record]() {
        record("undo takes the merge back in one step", engine_.comp.layers[2].cells[1] == media->twinBClip, std::to_string(engine_.comp.layers[2].cells[1]));
    });
    add([this, media]() {
        std::vector<media::CollectInput> inputs;
        const std::vector<ClipDef>& library = clipLibrary();
        const std::vector<media::Usage> usage = media::usageByClip(engine_.comp, library.size());
        for (size_t i = 0; i < library.size(); ++i) {
            if (isFileClipName(library[i].name) && usage[i].count > 0) {
                inputs.push_back({i, library[i].name, library[i].missing ? std::string() : library[i].path, usage[i].count});
            }
        }
        mediaManager_.startCollectPlan(std::move(inputs), pathToUtf8(media->collectFolder));
        mediaUi_.tab = 2;
        mediaUi_.requestTab = true;
    }, 600, [this]() { return mediaUi_.plan.has_value(); }, [this, record]() {
        const bool ok = mediaUi_.plan && mediaUi_.plan->count(media::CollectState::Copy) >= 3 && mediaUi_.plan->enoughSpace;
        record("collecting the media of the project first shows what will be copied and checks the free space", ok, mediaUi_.plan ? std::to_string(mediaUi_.plan->count(media::CollectState::Copy)) + " to copy" : "no plan");
        if (mediaUi_.plan) {
            mediaManager_.startCollect(*mediaUi_.plan);
        }
    });
    add([]() {}, 600, [this]() { return mediaUi_.collected.has_value(); }, [this, media, record]() {
        const bool copied = mediaUi_.collected && mediaUi_.collected->copied >= 3 && mediaUi_.collected->failed == 0;
        record("collecting copies the files into the folder and leaves the originals alone", copied && fs::exists(media->collectFolder / "Interface Twin A.png") && fs::exists(media->twinA) && fs::exists(media->goneFile), mediaUi_.collected ? std::to_string(mediaUi_.collected->copied) + " copied" : "no result");
    });
    shot("media-manager-collect");
    add([this, media]() {
        settings_.mediaFolders = {pathToUtf8(media->farFile.parent_path())};
        mediaManager_.startExternals(settings_.mediaFolders);
        mediaUi_.tab = 3;
        mediaUi_.requestTab = true;
    }, 600, [this]() { return clipIndexByName(imageClipName("Interface Far")) >= 0; }, [this, media, record]() {
        const int far = clipIndexByName(imageClipName("Interface Far"));
        record("a file in an extra media folder becomes a clip without being copied", far >= 0 && clipLibrary()[static_cast<size_t>(far)].external && fs::exists(media->farFile), far >= 0 ? clipLibrary()[static_cast<size_t>(far)].path : "no clip");
    });
    shot("media-manager-folders");
    add([this, media]() {
        mediaManager_.startFolderScan({}, pathToUtf8(media->base));
        mediaManager_.cancel();
    }, 600, [this]() { return mediaManager_.idle(); }, [this, record]() {
        record("a search can be cancelled and the manager is ready for the next job", mediaManager_.idle(), "");
    });
    add([this]() {
        mediaUi_.scan.reset();
        for (int layer = 0; layer < 3; ++layer) {
            for (int column = 0; column < 3; ++column) {
                Layer& target = engine_.comp.layers[static_cast<size_t>(layer)];
                target.cells[static_cast<size_t>(column)] = 0;
                target.playback[static_cast<size_t>(column)].speed = 1.0f + static_cast<float>(layer);
                target.transport[static_cast<size_t>(column)] = ClipTransport{};
            }
        }
        cellSelection_.set(0, 0);
        cellSelection_.extend(1, 1);
    }, 60, nullptr, [this, media, record, settled]() {
        media->before = settled(engine_.comp.layers);
        record("a rectangle of cells can be selected from one corner to the other", cellSelection_.size() == 4 && cellSelection_.contains(1, 1) && !cellSelection_.contains(2, 2), std::to_string(cellSelection_.size()));
        media::CellSelection placed;
        const size_t moved = media::applyCellMove(engine_.comp.layers, cellSelection_, 2, 4, false, &placed);
        cellSelection_ = placed;
        record("moving the selected cells takes the clips and their settings along", moved == 4 && engine_.comp.layers[2].cells[4] == 0 && engine_.comp.layers[2].playback[4].speed == 1.0f && engine_.comp.layers[0].cells[0] == -1, std::to_string(moved));
    });
    add([]() {}, 40, nullptr, [this]() {
        undoEdit();
    });
    add([]() {}, 6, nullptr, [this, media, record, settled]() {
        record("undo puts all moved cells back in a single step", settled(engine_.comp.layers) == media->before, "");
        media::CellPatch patch;
        patch.setSpeed = true;
        patch.speed = 2.5f;
        patch.setLoop = true;
        patch.loop = LoopMode::PingPong;
        cellSelection_.set(0, 0);
        cellSelection_.extend(1, 1);
        const size_t changed = media::applyPatch(engine_.comp.layers, cellSelection_, patch);
        record("shared settings change all selected clips at once", changed == 4 && engine_.comp.layers[1].playback[1].speed == 2.5f && engine_.comp.layers[0].playback[0].loop == LoopMode::PingPong && engine_.comp.layers[2].playback[0].speed == 3.0f, std::to_string(changed));
    });
    add([]() {}, 40, nullptr, [this]() {
        undoEdit();
    });
    add([]() {}, 6, nullptr, [this, media, record, settled]() {
        record("undo takes the shared settings back in a single step", settled(engine_.comp.layers) == media->before, "");
    });
    add([this, media]() {
        media->openTimes.clear();
        media->last = std::chrono::steady_clock::now();
        mediaManagerOpen_ = true;
        mediaUi_.tab = 0;
        mediaUi_.requestTab = true;
    }, 90, [media]() {
        const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
        media->openTimes.push_back(std::chrono::duration<double, std::milli>(now - media->last).count());
        media->last = now;
        return false;
    });
    add([this, media]() {
        media->closedTimes.clear();
        media->last = std::chrono::steady_clock::now();
        mediaManagerOpen_ = false;
    }, 90, [media]() {
        const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
        media->closedTimes.push_back(std::chrono::duration<double, std::milli>(now - media->last).count());
        media->last = now;
        return false;
    }, [this, media, record, percentile]() {
        const double openP50 = percentile(media->openTimes, 0.5);
        const double openP95 = percentile(media->openTimes, 0.95);
        const double openP99 = percentile(media->openTimes, 0.99);
        const double closedP50 = percentile(media->closedTimes, 0.5);
        const double closedP95 = percentile(media->closedTimes, 0.95);
        const double closedP99 = percentile(media->closedTimes, 0.99);
        record("the frame time with the media manager open stays close to the frame time with it closed", openP50 < closedP50 * 1.5 + 15.0 && openP95 < closedP95 * 1.5 + 30.0, "open p50 " + std::to_string(openP50) + " ms, p95 " + std::to_string(openP95) + " ms, p99 " + std::to_string(openP99) + " ms; closed p50 " + std::to_string(closedP50) + " ms, p95 " + std::to_string(closedP95) + " ms, p99 " + std::to_string(closedP99) + " ms");
    });
    add([this, media]() {
        settings_.mediaFolders.clear();
        setExternalMediaFiles({});
        mediaManager_.shutdown();
        mediaUi_ = MediaManagerUi{};
        cellSelection_.clear();
        if (media->saved) {
            engine_.comp = *media->saved;
            media->saved.reset();
        }
        std::error_code ec;
        fs::remove(media->twinA, ec);
        fs::remove(media->twinB, ec);
        const ClipDef& gone = clipLibrary()[static_cast<size_t>(media->gone)];
        if (gone.external == false && !gone.path.empty()) {
            fs::remove(pathFromUtf8(gone.path), ec);
        }
        fs::remove_all(media->base, ec);
    }, 6);

    add([this]() {
        DjSet set;
        set.name = "Interface";
        DjCueSet cues;
        cues.name = "Main";
        for (int i = 0; i < 24; ++i) {
            DjCue cue;
            cue.beat = static_cast<double>(i * 4);
            cue.target = i % 2 == 0 ? "layer/1/opacity" : "master/blackout";
            cue.value = i % 2 == 0 ? 0.5f : 1.0f;
            cues.cues.push_back(cue);
        }
        set.cueSets.push_back(cues);
        for (int i = 0; i < 6; ++i) {
            DjSong song;
            song.name = "Song " + std::to_string(i + 1);
            song.cueSet = "Main";
            DjTrigger trigger;
            trigger.kind = DjTriggerKind::Midi;
            trigger.midi = DjMidiKind::Note;
            trigger.channel = 1;
            trigger.number = 36 + i;
            song.triggers.push_back(trigger);
            set.songs.push_back(song);
        }
        DjLibrary library;
        library.sets.push_back(set);
        djShow_.setLibrary(library);
        settings_.djShowSet = "Interface";
        settings_.djShowMode = "dry";
        djShowOpen_ = true;
        djUi_.requestTab = 0;
    }, 12, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###djShowWindow");
        const bool shown = window != nullptr && !window->Hidden && insideMainWindow(window, 2.0f);
        record("the DJ show window opens inside the main window", shown, window ? describe(window) : "missing");
        record("a set with songs and cues is valid and waits in dry run", djShow_.runner().hasSet() && djShow_.runner().mode() == DjMode::DryRun && djShow_.runner().state() == DjState::Idle, std::to_string(static_cast<int>(djShow_.runner().state())));
        record("the live tab fits in the window without a crash", window != nullptr && window->ContentSize.y > ImGui::GetFrameHeight() * 8.0f, window ? std::to_string(window->ContentSize.y) : "missing");
    });
    shot("dj-show-live");
    add([this]() {
        djUi_.requestTab = 1;
        djUi_.selectedSet = 0;
        djUi_.selectedSong = 0;
    }, 10, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###djShowWindow");
        record("the sets tab with the song and cue editors fits in the window", window != nullptr && !window->Hidden && insideMainWindow(window, 2.0f) && window->ContentSize.y > ImGui::GetFrameHeight() * 15.0f, window ? std::to_string(window->ContentSize.y) + ", drawing " + std::to_string(djUi_.drawMicros) + " us" : "missing");
    });
    shot("dj-show-sets");
    add([this]() {
        djUi_.requestTab = 2;
    }, 8, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###djShowWindow");
        record("the log tab opens without a crash", window != nullptr && !window->Hidden && insideMainWindow(window, 2.0f), window ? describe(window) : "missing");
    });
    add([this]() {
        djShowOpen_ = false;
        settings_.djShowMode = "off";
        settings_.djShowSet = "";
        djShow_.setLibrary(DjLibrary());
    }, 6, nullptr, [this, record]() {
        record("closing the DJ show window and switching it off leaves nothing running", djShow_.runner().state() == DjState::Off && !djShow_.runner().hasSet(), "");
    });

    add([this]() {
        offlineOpen_ = true;
    }, 10, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###offlineWindow");
        const bool shown = window != nullptr && !window->Hidden && insideMainWindow(window, 2.0f);
        record("the offline render window opens inside the main window", shown, window ? describe(window) : "missing");
        record("offline rendering is off in the settings and no job runs", !settings_.offlineEnabled && !offline_.active(), "");
        record("while it is off the window shows only the switch and the explanation", window != nullptr && window->ContentSize.y < ImGui::GetFrameHeight() * 8.0f, window ? std::to_string(window->ContentSize.y) : "missing");
    });
    shot("offline-render-off");
    add([this]() {
        settings_.offlineEnabled = true;
        configureOffline();
    }, 10, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###offlineWindow");
        const bool shown = window != nullptr && !window->Hidden && insideMainWindow(window, 2.0f);
        record("the new job tab fits in the window without a crash", shown && window->ContentSize.y > ImGui::GetFrameHeight() * 12.0f, window ? std::to_string(window->ContentSize.y) + ", " + describe(window) : "missing");
    });
    shot("offline-render");
    add([this]() {
        offlineOpen_ = false;
        settings_.offlineEnabled = false;
        configureOffline();
    }, 6, nullptr, [this, record]() {
        record("closing the offline render window and switching it off leaves nothing running", !offline_.active() && !engine_.offline() && !settings_.offlineEnabled, "");
    });

    add([this]() {
        collabOpen_ = true;
    }, 10, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###collabWindow");
        const bool shown = window != nullptr && !window->Hidden && insideMainWindow(window, 2.0f);
        record("the collaboration window opens inside the main window", shown, window ? describe(window) : "missing");
        record("collaboration is off in the settings and nothing is open on the network", !settings_.collabEnabled && !collab_.active() && !collab_.listening(), "");
        record("while it is off the window shows only the switch and the explanation", window != nullptr && window->ContentSize.y < ImGui::GetFrameHeight() * 8.0f, window ? std::to_string(window->ContentSize.y) : "missing");
    });
    shot("collaboration-off");
    add([this]() {
        settings_.collabEnabled = true;
        configureCollab();
    }, 10, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###collabWindow");
        const bool shown = window != nullptr && !window->Hidden && insideMainWindow(window, 2.0f);
        record("the session tab fits in the window without a crash", shown && window->ContentSize.y > ImGui::GetFrameHeight() * 10.0f, window ? std::to_string(window->ContentSize.y) + ", " + describe(window) : "missing");
        record("switching collaboration on opens nothing by itself", !collab_.active() && !collab_.listening(), "");
    });
    shot("collaboration");
    add([this]() {
        const std::filesystem::path folder = std::filesystem::temp_directory_path() / "nyrexvj_collab_uitest";
        std::error_code ec;
        std::filesystem::remove_all(folder, ec);
        std::filesystem::create_directories(folder, ec);
        collab_.setUsersPath((folder / "collab_users.json").string());
        settings_.collabPort = 19042;
        settings_.collabName = "Test";
        configureCollab();
        collab::UserRecord made;
        std::string error;
        collab_.addUser("Guest", collab::Role::Editor, made, error);
        collabShownInvite_ = collab_.inviteFor(made.id);
        collabShownFor_ = made.id;
        collab_.startHost(steadyNowSeconds(), error);
    }, 12, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###collabWindow");
        record("hosting opens the chosen port on this computer only", collab_.mode() == CollabMode::Host && collab_.listening() && collab_.port() == 19042 && !settings_.collabAllowRemote, std::to_string(collab_.port()));
        record("the window keeps working while hosting", window != nullptr && !window->Hidden && insideMainWindow(window, 2.0f), window ? describe(window) : "missing");
        record("hosting opens no public address and downloads nothing by itself", !tunnel_.active() && !tunnel_.downloading() && tunnel_.state() == TunnelState::Off, "");
    });
    shot("collaboration-hosting");
    add([this]() {
        collab_.leave(steadyNowSeconds());
        std::snprintf(collabAddress_, sizeof(collabAddress_), "%s", "https://some-words.trycloudflare.com");
    }, 10, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###collabWindow");
        record("a Cloudflare address in the join field starts no helper program and no download", !tunnel_.active() && !tunnel_.downloading() && !collab_.active(), "");
        record("the window keeps working with a Cloudflare address typed in", window != nullptr && !window->Hidden && insideMainWindow(window, 2.0f), window ? describe(window) : "missing");
    });
    shot("collaboration-cloudflare-join");
    add([this]() {
        std::snprintf(collabAddress_, sizeof(collabAddress_), "%s", "127.0.0.1");
        collab_.leave(steadyNowSeconds());
        collabOpen_ = false;
        collabShownInvite_.clear();
        collabShownFor_.clear();
        settings_.collabEnabled = false;
        settings_.collabPort = 9040;
        settings_.collabName.clear();
        configureCollab();
        std::error_code ec;
        std::filesystem::remove_all(std::filesystem::path(collab_.usersPath()).parent_path(), ec);
        collab_.setUsersPath(std::string());
    }, 6, nullptr, [this, record]() {
        record("closing the collaboration window and switching it off leaves nothing open", !collab_.active() && !collab_.listening() && !settings_.collabEnabled, "");
    });

    add([this]() {
        PixelMapConfig config;
        config.fixtures.push_back(makePixelMatrix(16, 9));
        PixelFixture strip = makePixelStrip(60);
        strip.universe = pixelNextUniverse(config);
        config.fixtures.push_back(strip);
        pixels_.setConfig(config);
        settings_.pixelMapMode = "offline";
        pixelsOpen_ = true;
        pixelSelected_ = 0;
    }, 12, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###pixelWindow");
        const bool shown = window != nullptr && !window->Hidden && insideMainWindow(window, 2.0f);
        record("the pixel mapping window opens inside the main window", shown, window ? describe(window) : "missing");
        const PixelOutput& output = pixels_.output();
        record("an offline mapping works the colours out for every pixel", !output.dots().empty() && output.dots().size() == output.plan().pixels.size() && output.plan().pixels.size() == 204, std::to_string(output.dots().size()) + " of " + std::to_string(output.plan().pixels.size()));
        record("an offline mapping sends nothing and opens no socket", output.stats().packets == 0 && !output.socketOpen() && output.stats().offlinePackets > 0, std::to_string(output.stats().packets));
        record("the fixture editor fits in the window without a crash", window != nullptr && window->ContentSize.y > ImGui::GetFrameHeight() * 20.0f, window ? std::to_string(window->ContentSize.y) : "missing");
    });
    shot("pixel-mapping");
    add([this]() {
        PixelMapConfig config;
        config.fixtures.push_back(makePixelMatrix(16, 9));
        PixelFixture ring = makePixelRing(24);
        ring.universe = pixelNextUniverse(config);
        config.fixtures.push_back(ring);
        PixelFixture strip = makePixelStrip(60);
        strip.universe = pixelNextUniverse(config);
        strip.personality = "Par 4ch";
        config.fixtures.push_back(strip);
        Personality par;
        par.name = "Par 4ch";
        par.channels = {{ChannelRole::Intensity, 0}, {ChannelRole::Red, 0}, {ChannelRole::Green, 0}, {ChannelRole::Blue, 0}};
        addMapPersonality(config, par);
        pixels_.setConfig(config);
        settings_.pixelMapMode = "offline";
        pixelsOpen_ = true;
        pixelSelected_ = 1;
        pixelPicked_ = {0, 1, 2};
        pixelPointsPicked_ = {0, 1, 2, 3};
        pixelGridChoice_ = 3;
        personalityEditing_ = true;
        personalityDraft_ = par;
        personalityOriginal_ = par.name;
        if (ImGuiWindow* window = ImGui::FindWindowByName("###pixelWindow")) {
            window->StateStorage.SetInt(ui::sectionId(window, "###hdrFixtureTypes"), 1);
        }
    }, 14, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###pixelWindow");
        const bool shown = window != nullptr && !window->Hidden && insideMainWindow(window, 2.0f);
        const PixelPlan& plan = pixels_.output().plan();
        record("the pixel mapping window draws the fixture type editor, the point editor and the multi edit panel without a crash", shown && window->ContentSize.y > ImGui::GetFrameHeight() * 60.0f, window ? std::to_string(window->ContentSize.y) : "missing");
        record("a fixture with its own type gets the channel count of that type in the patch", plan.issues.empty() && plan.channelCount == 16 * 9 * 3 + 24 * 3 + 60 * 4, std::to_string(plan.channelCount) + " channels, " + std::to_string(plan.issues.size()) + " issues");
        record("drawing the editors changes neither the layout nor the picked fixtures and points", pixels_.config().fixtures.size() == 3 && pixelPicked_ == std::vector<int>({0, 1, 2}) && pixelPointsPicked_ == std::vector<int>({0, 1, 2, 3}), std::to_string(pixelPicked_.size()) + " fixtures, " + std::to_string(pixelPointsPicked_.size()) + " points");
        record("the fixture library loads on a thread and is ready", fixtureLibraryReady_, "");
    });
    shot("pixel-mapping-types");
    add([this]() {
        personalityEditing_ = false;
        pixelPicked_ = {pixelSelected_};
        pixelPointsPicked_.clear();
        if (ImGuiWindow* window = ImGui::FindWindowByName("###pixelWindow")) {
            window->StateStorage.SetInt(ui::sectionId(window, "###hdrFixtureTypes"), 0);
        }
    }, 4);
    add([this]() {
        pixelsOpen_ = false;
        settings_.pixelMapMode = "off";
        pixels_.setConfig(PixelMapConfig{});
    }, 6, nullptr, [this, record]() {
        const PixelOutput& output = pixels_.output();
        record("closing the pixel mapping window and switching it off leaves nothing running", output.mode() == PixelMode::Off && output.dots().empty() && !output.socketOpen() && !output.wantsSource(), "");
    });

    add([this]() {
        PixelMapConfig config;
        config.fixtures.push_back(makePixelMatrix(16, 9));
        pixels_.setConfig(config);
        settings_.pixelMapMode = "offline";
        OutputSpec& spec = outputs_.specs()[0];
        spec.enabled = true;
        spec.map.spatial = defaultSpatialSetup();
        spec.map.spatial.enabled = true;
        StageSimConfig stage;
        StageWall wall;
        wall.name = "Back wall";
        wall.fixture = 0;
        wall.center = {0.0f, 2.0f, -2.0f};
        wall.width = 4.0f;
        wall.height = 2.25f;
        addStageWall(stage, wall);
        stageStore_.setConfig(stage);
        stageEdit_ = stage;
        stageSceneValid_ = false;
        stageOpen_ = true;
    }, 24, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###stageWindow");
        const bool shown = window != nullptr && !window->Hidden && insideMainWindow(window, 2.0f);
        record("the stage simulator window opens inside the main window", shown, window ? describe(window) : "missing");
        record("the stage simulator makes its own view only while the window is open", stageView_.ready() && stageView_.width() > 0 && stageView_.bytes() > 0, std::to_string(stageView_.bytes()));
        record("the stage simulator places the output with a 3D mapping in the room", stageScene_.projectors.size() == 1 && stageScene_.walls.size() == 1, std::to_string(stageScene_.projectors.size()) + " projectors, " + std::to_string(stageScene_.walls.size()) + " walls");
        record("the stage simulator counts the LED pixels of the wall", stageView_.ledPixels() == 144, std::to_string(stageView_.ledPixels()));
        record("the stage simulator window fits its sections without a crash", window != nullptr && window->ContentSize.y > ImGui::GetFrameHeight() * 20.0f, window ? std::to_string(window->ContentSize.y) : "missing");
    });
    shot("stage-simulator");
    add([this]() {
        stageOpen_ = false;
    }, 8, nullptr, [this, record]() {
        record("closing the stage simulator window releases the view and its video memory", !stageView_.ready() && stageView_.bytes() == 0 && stageView_.texture() == 0, std::to_string(stageView_.bytes()));
    });
    add([this]() {
        outputs_.specs()[0].map.spatial.enabled = false;
        settings_.pixelMapMode = "off";
        pixels_.setConfig(PixelMapConfig{});
        stageStore_.setConfig(StageSimConfig{});
        stageEdit_ = StageSimConfig{};
        stageSceneValid_ = false;
    }, 4);

    add([this]() {
        sliceLayoutPick_ = 5;
        openSettings(SettingsOutput);
        if (ImGuiWindow* window = ImGui::FindWindowByName("###settingsWindow")) {
            window->StateStorage.SetInt(ui::sectionId(window, "###hdrSliceLayouts"), 1);
        }
    }, 12, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###settingsWindow");
        const bool drawn = window != nullptr && !window->Hidden && !window->SkipItems && !window->Collapsed;
        record("the Output settings draw the slice layouts section without a crash", drawn && settingsOpen_, drawn ? "drawn" : "not drawn");
        record("the slice layout library loads on a thread and is ready", sliceLayoutReady_, "");
        record("drawing the slice layouts changes no slice of the output", sliceCount(outputs_.specs()[0]) == 1, std::to_string(sliceCount(outputs_.specs()[0])));
    });
    add([this]() {
        settingsOpen_ = false;
        if (ImGuiWindow* window = ImGui::FindWindowByName("###settingsWindow")) {
            window->StateStorage.SetInt(ui::sectionId(window, "###hdrSliceLayouts"), 0);
        }
    }, 4);
    add([this]() {
        settings_.dmxInEnabled = true;
        settings_.dmxInPort = 0;
        settings_.dmxInAllowRemote = false;
        openSettings(SettingsControl);
    }, 12, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###settingsWindow");
        record("the Control page opens inside the main window with the DMX input block", window && insideMainWindow(window, 2.0f) && settingsPage_ == SettingsControl, describe(window));
        record("turning DMX input on opens a socket and nothing arrives by itself", control_.dmxListening() && control_.dmxPort() > 0 && control_.dmxPackets() == 0 && control_.dmxError().empty(), std::to_string(control_.dmxPort()));
        const int target = controlTargetIndex("layer/1/opacity");
        const float original = engine_.comp.layers[0].opacity;
        engine_.comp.layers[0].opacity = 0.2f;
        const float before = control_.router().value(target);
        DmxBinding binding;
        binding.universe = 3;
        binding.channel = 7;
        binding.target = "layer/1/opacity";
        std::string error;
        const bool added = control_.addDmxBinding(binding, error);
        std::array<std::uint8_t, kDmxInChannels> data{};
        ArtDmxFrame frame;
        frame.universe = 3;
        frame.length = kDmxInChannels;
        frame.data = data.data();
        control_.injectDmx(frame);
        const float afterFirst = control_.router().value(target);
        data[6] = 255;
        control_.injectDmx(frame);
        const float afterSecond = control_.router().value(target);
        record("a DMX channel moves a control after the first packet and not before", added && std::fabs(before - 0.2f) < 0.0001f && std::fabs(afterFirst - 0.2f) < 0.0001f && std::fabs(afterSecond - 1.0f) < 0.0001f, std::to_string(before) + " " + std::to_string(afterFirst) + " " + std::to_string(afterSecond));
        DmxBinding overlapping = binding;
        overlapping.channel = 6;
        overlapping.wide = true;
        overlapping.target = "layer/2/opacity";
        record("a 16 bit mapping that overlaps the channel of another mapping is refused", !control_.addDmxBinding(overlapping, error) && control_.dmxBindings().size() == 1, error);
        DmxBinding twin = binding;
        twin.target = "layer/2/opacity";
        const bool twinAdded = control_.addDmxBinding(twin, error);
        record("the same channel for a second control is allowed and listed as a warning", twinAdded && control_.dmxBindings().size() == 2 && !dmxBindingIssues(control_.dmxBindings(), {}).empty(), std::to_string(control_.dmxBindings().size()));
        engine_.comp.layers[0].opacity = original;
        while (!control_.dmxBindings().empty()) {
            control_.removeDmxBinding(control_.dmxBindings().size() - 1);
        }
    });
    add([this]() {
        settings_.dmxInPort = 46454;
        settings_.dmx.artnetEnabled = true;
        settings_.dmx.artnetHost = "127.0.0.1";
        settings_.dmx.artnetPort = 46454;
    }, 6, nullptr, [this, record]() {
        const bool named = !control_.dmxLoops().empty() && control_.dmxLoops()[0].detail.find("Art-Net output") != std::string::npos;
        record("an Art-Net output that sends into the input port keeps the input closed and is named", !control_.dmxListening() && dmxHasLoop(control_.dmxLoops()) && named, std::to_string(control_.dmxLoops().size()));
    });
    add([this]() {
        settings_.dmx.artnetEnabled = false;
        settings_.dmx.artnetPort = 6454;
        settings_.dmxInEnabled = false;
        settings_.dmxInPort = 6454;
    }, 6, nullptr, [this, record]() {
        record("turning DMX input off closes the socket and leaves no mapping behind", !control_.dmxListening() && control_.dmxBindings().empty(), std::to_string(control_.dmxBindings().size()));
        settingsOpen_ = false;
    });

    add([this]() {
        settings_.dmx = DmxConfig{};
        settings_.vrchat = VrchatConfig{};
        DmxLane bass;
        bass.name = "Bass";
        bass.universe = 1;
        bass.channel = 1;
        DmxLane mid;
        mid.name = "Mid";
        mid.universe = 1;
        mid.channel = 2;
        mid.fine = true;
        DmxLane clash;
        clash.name = "Clash";
        clash.universe = 1;
        clash.channel = 1;
        settings_.dmx.lanes = {bass, mid, clash};
        VrchatParam param;
        param.name = "NVJ_Bass";
        settings_.vrchat.params = {param};
        stageDirty_ = true;
        stageToolOpen_ = true;
        stageTool_.requestTab = 0;
    }, 14, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###stageToolWindow");
        const bool shown = window != nullptr && !window->Hidden && insideMainWindow(window, 2.0f);
        record("the VRChat stage toolkit window opens inside the main window", shown, window ? describe(window) : "missing");
        record("the toolkit works out the channel report and the checks while it is open", stageTool_.active && stageTool_.reportValid && stageTool_.report.rows.size() == 3 && !stageTool_.checks.empty(), std::to_string(stageTool_.report.rows.size()) + " rows, " + std::to_string(stageTool_.checks.size()) + " checks");
        const bool clashFound = std::any_of(stageTool_.report.issues.begin(), stageTool_.report.issues.end(), [](const ToolIssue& issue) { return issue.text == "Two rows write the same channel"; });
        record("two rows on one channel show up as a problem", clashFound, "");
        record("opening the toolkit sends nothing and opens no socket", !stage_.artnetSending() && !stage_.vrchatSending() && !stageTool_.probe.socketOpen() && stage_.artnetPackets() == 0 && stage_.vrchatPackets() == 0, "");
        record("the toolkit window fits its overview without a crash", window != nullptr && window->ContentSize.y > ImGui::GetFrameHeight() * 12.0f, window ? std::to_string(window->ContentSize.y) : "missing");
        record("drawing the toolkit overview stays quick", stageTool_.drawMicros > 0.0 && stageTool_.drawMicros < 30000.0, std::to_string(stageTool_.drawMicros) + " us");
    });
    shot("vrchat-stage-toolkit");
    add([this]() { stageTool_.requestTab = 1; }, 8, nullptr, [this, record]() {
        record("the strip tab draws both channel layouts", stageTool_.gridUsed.size() == static_cast<size_t>(kVrslCells * kVrslColors) && stageTool_.gridOther.size() == stageTool_.gridUsed.size(), std::to_string(stageTool_.gridUsed.size()));
        record("drawing the strip tab stays quick", stageTool_.drawMicros < 40000.0, std::to_string(stageTool_.drawMicros) + " us");
    });
    shot("vrchat-stage-toolkit-strip");
    add([this]() { stageTool_.requestTab = 2; }, 6, nullptr, [this, record]() {
        record("the test pattern tab draws", stageTool_.drawMicros > 0.0 && stageTool_.drawMicros < 30000.0, std::to_string(stageTool_.drawMicros) + " us");
    });
    shot("vrchat-stage-toolkit-patterns");
    add([this]() { stageTool_.requestTab = 3; }, 6, nullptr, [this, record]() {
        record("the connection tab opens no socket by itself", !stageTool_.probe.socketOpen() && !stageTool_.probe.running() && stageTool_.probe.pollsSent() == 0, "");
    });
    shot("vrchat-stage-toolkit-connection");
    add([this]() { stageTool_.requestTab = 4; }, 6, nullptr, [this, record]() {
        record("the toolkit loads the saved profiles the first time it opens", stageTool_.profilesLoaded && stageTool_.profiles.loaded(), "");
    });
    shot("vrchat-stage-toolkit-profiles");
    add([this]() {
        stageToolOpen_ = false;
    }, 8, nullptr, [this, record]() {
        record("closing the toolkit releases its state and leaves no socket open", !stageTool_.active && !stageTool_.probe.socketOpen() && stageTool_.checks.empty() && !stageTool_.reportValid, "");
    });
    add([this]() {
        settings_.dmx = DmxConfig{};
        settings_.vrchat = VrchatConfig{};
        stageDirty_ = true;
    }, 4);

    add([]() {
        ImGui::SetWindowFocus("###status");
    }, 4);
    add([this]() {
        const ImGuiWindow* strip = ImGui::FindWindowByName("###status");
        if (strip) {
            const float label = std::clamp((strip->ContentRegionRect.GetWidth()) * 0.36f, ui::px(56.0f), ui::px(150.0f));
            zoomMouse_ = ImVec2(strip->ContentRegionRect.Min.x + label + ui::px(140.0f), strip->ContentRegionRect.Min.y + ImGui::GetFrameHeight() * 1.5f + ImGui::GetStyle().ItemSpacing.y);
            ImGui::GetIO().AddMousePosEvent(zoomMouse_.x, zoomMouse_.y);
        }
    }, 4);
    add([]() {
        ImGuiIO& io = ImGui::GetIO();
        io.AddKeyEvent(ImGuiMod_Ctrl, true);
        io.AddMouseButtonEvent(0, true);
    }, 2);
    add([]() {
        ImGuiIO& io = ImGui::GetIO();
        io.AddMouseButtonEvent(0, false);
        io.AddKeyEvent(ImGuiMod_Ctrl, false);
    }, 4, nullptr, [record]() {
        const ImGuiID active = ImGui::GetActiveID();
        record("Ctrl+click on a slider opens the field for typing a value", active != 0 && ImGui::TempInputIsActive(active) && ImGui::GetIO().WantTextInput, "active id " + std::to_string(active));
    });
    shot("slider-typing");
    press(ImGuiKey_Escape, false, false);
    add(nullptr, 4, nullptr, [record]() {
        record("Esc closes the field and leaves the value as it was", ImGui::GetActiveID() == 0 || !ImGui::TempInputIsActive(ImGui::GetActiveID()), "active id " + std::to_string(ImGui::GetActiveID()));
    });
    add([this]() {
        engine_.comp.master.level = 0.5f;
        const ImGuiWindow* strip = ImGui::FindWindowByName("###status");
        if (strip) {
            const float label = std::clamp((strip->ContentRegionRect.GetWidth()) * 0.36f, ui::px(56.0f), ui::px(150.0f));
            const float valueWidth = std::max(ui::px(52.0f), ImGui::CalcTextSize("0.50").x + ui::px(14.0f));
            zoomMouse_ = ImVec2(strip->ContentRegionRect.Min.x + label + valueWidth + ui::px(33.0f), strip->ContentRegionRect.Min.y + ImGui::GetFrameHeight() * 1.5f + ImGui::GetStyle().ItemSpacing.y);
            ImGui::GetIO().AddMousePosEvent(zoomMouse_.x, zoomMouse_.y);
        }
    }, 4);
    add([]() { ImGui::GetIO().AddMouseButtonEvent(0, true); }, 2);
    add([]() { ImGui::GetIO().AddMouseButtonEvent(0, false); }, 4, nullptr, [this, record]() {
        const float level = engine_.comp.master.level;
        record("the plus field next to a slider raises it by one percent of the range or more", level > 0.505f && level < 0.9f, std::to_string(level));
    });
    add([this]() { engine_.comp.master.level = 1.0f; }, 2);

    {
        const auto closedHeight = std::make_shared<float>(0.0f);
        add([this]() {
            focusTab_ = 2;
            settings_.audioMain = "1";
            audioHub_.input(1).select("");
            audioHub_.input(2).select("");
            if (ImGuiWindow* audio = ImGui::FindWindowByName("###audio")) {
                audio->StateStorage.SetInt(ui::sectionId(audio, "###audioMoreInputs"), 0);
            }
        }, 8, nullptr, [this, closedHeight]() {
            const ImGuiWindow* audio = ImGui::FindWindowByName("###audio");
            *closedHeight = audio != nullptr ? audio->ContentSize.y : 0.0f;
        });
        add([this]() {
            audioHub_.input(1).select(AudioSystem::demoId());
            audioHub_.input(2).select(AudioSystem::demoId());
            if (ImGuiWindow* audio = ImGui::FindWindowByName("###audio")) {
                audio->StateStorage.SetInt(ui::sectionId(audio, "###audioMoreInputs"), 1);
            }
        }, 40, nullptr, [this, record, closedHeight]() {
            const ImGuiWindow* audio = ImGui::FindWindowByName("###audio");
            const AudioInputBands& bands = engine_.audioInputs();
            record("two more inputs with the demo signal fill their own bands in the engine", bands.active[0] && bands.active[1] && bands.active[2] && !bands.active[3] && bands.band(1, 4) > 0.0f && bands.band(2, 4) > 0.0f, std::to_string(audioHub_.activeInputs()) + " inputs");
            record("the mix of the inputs is running and nothing is recorded", audioHub_.mixActive() && audioHub_.mixer().contributing() == 3 && audioHub_.recorderRoute() == 0, std::to_string(audioHub_.mixer().contributing()) + " in the mix");
            const bool drawn = audio != nullptr && !audio->Hidden && audio->Active;
            record("the Audio window shows the rows of the extra inputs and the routes when the section is open", drawn && audio->ContentSize.y > *closedHeight + ImGui::GetFrameHeight() * 8.0f && insideMainWindow(audio, 2.0f), audio ? std::to_string(*closedHeight) + " to " + std::to_string(audio->ContentSize.y) : "missing");
        });
        add([this]() { settings_.audioMain = "mix"; }, 20, nullptr, [this, record]() {
            record("the show follows the mix when it is chosen", audioHub_.mainRoute() == kAudioRouteMix && engine_.audio().active && audioHub_.mixActive(), std::string(audioRouteName(audioHub_.mainRoute())));
        });
        add([this]() {
            settings_.audioMain = "1";
            audioHub_.input(1).select("");
            audioHub_.input(2).select("");
            settings_.audioExtra[0].device.clear();
            settings_.audioExtra[1].device.clear();
            if (ImGuiWindow* audio = ImGui::FindWindowByName("###audio")) {
                audio->StateStorage.SetInt(ui::sectionId(audio, "###audioMoreInputs"), 0);
            }
            focusTab_ = -1;
        }, 20, nullptr, [this, record]() {
            record("switching the extra inputs off again leaves one input and a quiet mix", audioHub_.activeInputs() == 1 && audioHub_.mainRoute() == 0 && !audioHub_.bands().active[1], std::to_string(audioHub_.activeInputs()) + " inputs");
        });
    }

    add([this]() { openSettings(SettingsAppearance); }, 8, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###settingsWindow");
        record("the Settings window opens inside the main window", window && insideMainWindow(window, 2.0f), describe(window));
        record("the Settings window has a close button in its title bar", window && window->HasCloseButton, describe(window));
    });
    shot("settings-appearance-100");
    add([this]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###settingsWindow");
        if (window) {
            ImGui::GetIO().AddMousePosEvent(window->Pos.x + window->Size.x * 0.6f, window->Pos.y + window->Size.y * 0.6f);
        }
    }, 2);
    for (int i = 0; i < 12; ++i) {
        add([]() { ImGui::GetIO().AddMouseWheelEvent(0.0f, -5.0f); }, 1);
    }
    add(nullptr, 4);
    shot("settings-appearance-workspaces");
    add([]() { ImGui::SetWindowFocus("###settingsWindow"); }, 3);
    press(ImGuiKey_Escape, false, false);
    add(nullptr, 3, nullptr, [this, record]() {
        record("Esc closes the Settings window", !settingsOpen_, settingsOpen_ ? "still open" : "closed");
    });
    add([this]() { settingsOpen_ = false; }, 3);
    add([this]() {
        selectedLayer_ = 0;
        selectedColumn_ = 0;
        Layer& layer = engine_.comp.layers[0];
        layer.cells[0] = 0;
        layer.transport[0] = ClipTransport{};
        layer.autopilot = FollowAction{FollowKind::Hold};
    }, 8, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###clip");
        const Layer& layer = engine_.comp.layers[0];
        const bool drawn = window && !window->Hidden && !window->SkipItems && !window->Collapsed;
        const bool untouched = layer.transport[0].isDefault() && layer.autopilot == FollowAction{FollowKind::Hold} && engine_.comp.autopilotSeed == 1;
        record("the Clip window draws the Transport section for a selected clip and changes no value", drawn && untouched, std::string(drawn ? "drawn" : "not drawn") + (untouched ? ", values unchanged" : ", values changed"));
    });
    add([this]() {
        selectedLayer_ = 0;
        mixMonitor_ = true;
        ImGui::SetWindowFocus("###master");
        if (ImGuiWindow* master = ImGui::FindWindowByName("###master")) {
            master->StateStorage.SetInt(ui::sectionId(master, "###hdrMixer"), 1);
            master->StateStorage.SetInt(ui::sectionId(master, "###hdrGroups"), 1);
        }
    }, 8, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###master");
        const bool drawn = window && !window->Hidden && !window->SkipItems && !window->Collapsed;
        const Composition& comp = engine_.comp;
        bool untouched = comp.crossfader == Crossfader{} && comp.groups[0] == LayerGroup{} && comp.groups[1] == LayerGroup{};
        for (const Layer& layer : comp.layers) {
            untouched = untouched && layer.bus == MixBus::Neutral && layer.group == 0;
        }
        record("the Master window draws the Mixer and Groups sections with the monitor on and changes no value", drawn && untouched && !engine_.mixActive(), std::string(drawn ? "drawn" : "not drawn") + (untouched ? ", values unchanged" : ", values changed") + (engine_.mixActive() ? ", mix active" : ", mix idle"));
    });
    add([this]() {
        engine_.comp.layers[0].bus = MixBus::A;
        engine_.comp.layers[1].bus = MixBus::B;
        engine_.comp.layers[2].group = 1;
        engine_.comp.groups[0].bus = MixBus::B;
        ImGui::SetWindowFocus("###master");
    }, 10, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###master");
        const bool drawn = window && !window->Hidden && !window->SkipItems && !window->Collapsed;
        const Composition& comp = engine_.comp;
        const bool unchanged = comp.layers[0].bus == MixBus::A && comp.layers[1].bus == MixBus::B && comp.layers[2].group == 1 && comp.groups[0].bus == MixBus::B && comp.crossfader == Crossfader{};
        record("with buses and a group set the Master window and the monitor draw and the mix is active", drawn && unchanged && engine_.mixActive(), std::string(drawn ? "drawn" : "not drawn") + (unchanged ? ", values unchanged" : ", values changed") + (engine_.mixActive() ? ", mix active" : ", mix idle"));
    });
    add([this]() {
        mixMonitor_ = false;
        engine_.comp.layers[0].bus = MixBus::Neutral;
        engine_.comp.layers[1].bus = MixBus::Neutral;
        engine_.comp.layers[2].group = 0;
        engine_.comp.groups[0] = LayerGroup{};
        if (ImGuiWindow* master = ImGui::FindWindowByName("###master")) {
            master->StateStorage.SetInt(ui::sectionId(master, "###hdrMixer"), 0);
            master->StateStorage.SetInt(ui::sectionId(master, "###hdrGroups"), 0);
        }
        ImGui::SetWindowFocus("###layer");
    }, 4);
    add([this]() {
        selectedLayer_ = 0;
        selectedColumn_ = 0;
        gizmo_.mode = 1;
        engine_.comp.layers[0].setCell(0, 0);
        engine_.trigger(0, 0);
        for (const char* name : {"###layer", "###clip"}) {
            ImGuiWindow* window = ImGui::FindWindowByName(name);
            if (window == nullptr) {
                continue;
            }
            window->StateStorage.SetInt(ui::sectionId(window, std::string(name) == "###layer" ? "###hdrTransform" : "###hdrClipTransform"), 1);
        }
        if (ImGuiWindow* master = ImGui::FindWindowByName("###master")) {
            master->StateStorage.SetInt(ui::sectionId(master, "###hdrMasterTransform"), 1);
        }
        ImGui::SetWindowFocus("###layer");
    }, 8, nullptr, [this, record]() {
        const ImGuiWindow* layer = ImGui::FindWindowByName("###layer");
        const ImGuiWindow* clip = ImGui::FindWindowByName("###clip");
        const ImGuiWindow* preview = ImGui::FindWindowByName("###preview");
        const bool drawn = layer && !layer->Hidden && !layer->SkipItems && !layer->Collapsed && clip && !clip->Hidden && preview && !preview->Hidden;
        const Composition& comp = engine_.comp;
        bool untouched = comp.master.transform == Transform{} && comp.groups[0].transform == Transform{};
        for (const Layer& item : comp.layers) {
            untouched = untouched && item.transform == Transform{};
            for (const Transform& cell : item.clipTransform) {
                untouched = untouched && cell == Transform{};
            }
        }
        record("the Layer, Clip and Master windows draw their Transform sections and the preview its gizmo without changing a value", drawn && untouched && engine_.transformPassCount() == 0, std::string(drawn ? "drawn" : "not drawn") + (untouched ? ", values untouched" : ", a value changed") + ", passes " + std::to_string(engine_.transformPassCount()));
    });
    add([this]() {
        engine_.comp.layers[0].transform.x = 0.1f;
        engine_.comp.layers[0].clipTransform[0].scaleX = 0.8f;
        engine_.comp.layers[0].clipTransform[0].scaleY = 0.8f;
        engine_.comp.groups[0].transform.rotation = 10.0f;
        engine_.comp.master.transform.y = -0.05f;
        setEffect(engine_.comp.layers[0].fx[0], effectIndexByName("Transform"));
        engine_.comp.layers[0].fx[0].transform.x = 0.05f;
        setEffect(engine_.comp.layers[0].fx[1], effectIndexByName("Slice Transform"));
        engine_.comp.layers[0].fx[1].sliceOutput = 0;
        engine_.comp.layers[0].fx[1].sliceId = 4242;
        gizmo_.mode = 2;
        ImGui::SetWindowFocus("###layer");
    }, 10, nullptr, [this, record]() {
        const ImGuiWindow* layer = ImGui::FindWindowByName("###layer");
        const ImGuiWindow* preview = ImGui::FindWindowByName("###preview");
        const bool drawn = layer && !layer->Hidden && !layer->SkipItems && !layer->Collapsed && preview && !preview->Hidden;
        const Composition& comp = engine_.comp;
        const bool kept = comp.layers[0].transform.x == 0.1f && comp.layers[0].clipTransform[0].scaleX == 0.8f && comp.groups[0].transform.rotation == 10.0f && comp.master.transform.y == -0.05f && comp.layers[0].fx[1].sliceId == 4242 && comp.layers[0].fx[0].transform.x == 0.05f;
        record("with transforms, a Transform effect and a Slice Transform effect that points to a missing slice the windows draw and keep the values, and the render runs", drawn && kept && engine_.transformPassCount() > 0 && !engine_.sliceKnown(0, 4242), std::string(drawn ? "drawn" : "not drawn") + (kept ? ", values kept" : ", a value changed") + ", passes " + std::to_string(engine_.transformPassCount()));
    });
    add([this]() {
        gizmo_.mode = 0;
        engine_.comp.layers[0].transform = Transform{};
        engine_.comp.layers[0].clipTransform[0] = Transform{};
        engine_.comp.groups[0].transform = Transform{};
        engine_.comp.master.transform = Transform{};
        engine_.comp.layers[0].fx[0] = EffectSlot{};
        engine_.comp.layers[0].fx[1] = EffectSlot{};
        for (const char* name : {"###layer", "###clip", "###master"}) {
            if (ImGuiWindow* window = ImGui::FindWindowByName(name)) {
                window->StateStorage.SetInt(ui::sectionId(window, "###hdrTransform"), 0);
                window->StateStorage.SetInt(ui::sectionId(window, "###hdrClipTransform"), 0);
                window->StateStorage.SetInt(ui::sectionId(window, "###hdrMasterTransform"), 0);
            }
        }
        ImGui::SetWindowFocus("###layer");
    }, 4);
    add([this]() {
        settings_.videoGpu = "no-such-graphics-card";
        openSettings(SettingsPerformance);
    }, 8, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###settingsWindow");
        record("the Performance page opens inside the main window with a saved graphics card that is not in this computer", window && insideMainWindow(window, 2.0f) && settingsPage_ == SettingsPerformance, describe(window));
        record("a saved graphics card that is not in this computer is kept as it is and the decoder plan falls back to Automatic with a note", settings_.videoGpu == "no-such-graphics-card" && !planHardware(settings_.videoGpu).note.empty(), settings_.videoGpu);
    });
    add([this]() { settings_.videoGpu = "auto"; }, 4, nullptr, [this, record]() {
        record("with Automatic the decoder plan has no note", planHardware(settings_.videoGpu).note.empty(), settings_.videoGpu);
    });
    add([this]() { openSettings(SettingsPlugins); }, 8, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###settingsWindow");
        record("the Plugins page opens inside the main window with the official plugins block", window && insideMainWindow(window, 2.0f) && settingsPage_ == SettingsPlugins, describe(window));
        record("opening the Plugins page does not load the list of official plugins", !officialPluginsContacted(), "");
    });
    shot("settings-plugins-official");
    add([this]() {
        settings_.linkEnabled = false;
        openSettingsAt(SettingsHit{SettingsSync, "Ableton Link", std::string()});
    }, 40, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###settingsWindow");
        record("the Sync page opens inside the main window with the Ableton Link block", window && insideMainWindow(window, 2.0f) && settingsPage_ == SettingsSync, describe(window));
        record("Ableton Link is off after opening the page and nothing is sent", sync_.linkStatus() == LinkStatus::Off && sync_.link().tempoSent() == 0 && sync_.link().transportSent() == 0, std::to_string(static_cast<int>(sync_.linkStatus())));
    });
    shot("settings-sync-link");
    if (!sync_.linkBuilt()) {
        add([this]() {
            settings_.linkBridgeConsent.clear();
            settings_.linkBridgeEnabled = false;
        }, 4, nullptr, [this, record]() {
            record("without Link in the build the Ableton Link block offers the Link bridge, and nothing is downloaded or started", !linkBridgeSetup_ && !linkBridgeRunner_.started() && !linkBridgeConsentVisible_, linkBridgeProgram_.empty() ? "not installed" : "installed");
        });
        add([this]() { linkBridgeConsentCommand_ = 1; }, 8, nullptr, [this, record]() {
            const std::string text = linkbridge::gplText();
            record("Install Ableton Link opens the license window with the full GPL text", linkBridgeConsentVisible_ && text.find("Version 2, June 1991") != std::string::npos, linkBridgeConsentVisible_ ? "open" : "closed");
            record("the license window does not install anything before the box is ticked and Accept is pressed", !linkBridgeConsentChecked_ && !linkBridgeSetup_ && settings_.linkBridgeConsent.empty() && !linkBridgeRunner_.started(), settings_.linkBridgeConsent);
        });
        shot("settings-sync-link-bridge-license");
        add([this]() { linkBridgeConsentCommand_ = 2; }, 6, nullptr, [this, record]() {
            record("closing the license window leaves the Link bridge not installed and not accepted", !linkBridgeConsentVisible_ && !linkBridgeSetup_ && settings_.linkBridgeConsent.empty(), linkBridgeConsentVisible_ ? "open" : "closed");
        });
    }
    add([this]() { settings_.linkEnabled = true; }, 6, nullptr, [this, record]() {
        const LinkStatus status = sync_.linkStatus();
        const bool expected = sync_.linkBuilt() ? (status == LinkStatus::Alone || status == LinkStatus::Connected) : status == LinkStatus::Unavailable;
        record("turning Follow Ableton Link on shows the state of this build and changes no clock source", expected && engine_.beatClock().active() != SyncSource::Link, std::to_string(static_cast<int>(status)));
    });
    add([this]() {
        settings_.stageLinqEnabled = false;
    }, 6, nullptr, [this, record]() {
        record("StageLinq is off after opening the Sync page, no port is open and nothing was read", !sync_.stageLinqListening() && sync_.stageLinqDatagrams() == 0 && sync_.stageLinq().deviceCount() == 0, std::to_string(sync_.stageLinqDatagrams()));
    });
    add([this]() { settings_.stageLinqEnabled = true; }, 8, nullptr, [this, record]() {
        const bool listening = sync_.stageLinqListening();
        record("turning StageLinq on opens the listener, or says why not, and lists no device", listening ? sync_.stageLinq().deviceCount() == 0 : !sync_.stageLinqError().empty(), listening ? "listening" : sync_.stageLinqError());
    });
    add([this]() {
        std::vector<unsigned char> frame = {'a', 'i', 'r', 'D'};
        for (int i = 0; i < 16; ++i) {
            frame.push_back(static_cast<unsigned char>(0x20 + i));
        }
        const auto put = [&frame](const std::string& text, bool terminator) {
            const size_t bytes = (text.size() + (terminator ? 1 : 0)) * 2;
            frame.push_back(0);
            frame.push_back(0);
            frame.push_back(static_cast<unsigned char>((bytes >> 8) & 255));
            frame.push_back(static_cast<unsigned char>(bytes & 255));
            for (char c : text) {
                frame.push_back(0);
                frame.push_back(static_cast<unsigned char>(c));
            }
            if (terminator) {
                frame.push_back(0);
                frame.push_back(0);
            }
        };
        put("UI Test Deck", false);
        put("DISCOVERER_HOWDY_", false);
        put("JP11", false);
        put("2.0.0", false);
        frame.push_back(0xC8);
        frame.push_back(0xA7);
        UdpSocket::sendLoopback(kStageLinqDiscoveryPort, frame.data(), static_cast<int>(frame.size()));
    }, 10, nullptr, [this, record]() {
        const StageLinqTracker& tracker = sync_.stageLinq();
        const bool listening = sync_.stageLinqListening();
        const bool listed = tracker.deviceCount() == 1 && tracker.devices()[0].deviceName == "UI Test Deck" && tracker.devices()[0].servicePort == 51367 && tracker.devices()[0].address == 0x7F000001u;
        record("an announcement sent to the port is listed with its name, port and address", listening ? listed : true, listening ? std::to_string(tracker.deviceCount()) : std::string("port not available"));
    });
    add([this]() { settings_.stageLinqEnabled = false; }, 6, nullptr, [this, record]() {
        record("turning StageLinq off closes the port and clears the list", !sync_.stageLinqListening() && sync_.stageLinq().deviceCount() == 0, std::to_string(sync_.stageLinq().deviceCount()));
    });
    add([this]() {
        settings_.linkEnabled = false;
        settings_.mixxxEnabled = false;
        settings_.mixxxDevice.clear();
    }, 6, nullptr, [this, record]() {
        record("Mixxx is off after opening the Sync page and no MIDI port was tried", sync_.mixxx().status() == MixxxStatus::Off && sync_.mixxxInput().attempts() == 0 && !sync_.mixxx().signals().valid, std::to_string(static_cast<int>(sync_.mixxx().status())));
    });
    add([this]() { settings_.mixxxEnabled = true; }, 8, nullptr, [this, record]() {
        record("turning Follow Mixxx on waits for Mixxx, tries no port while none is chosen and changes no clock source", sync_.mixxx().status() == MixxxStatus::Waiting && sync_.mixxxInput().attempts() == 0 && engine_.beatClock().active() != SyncSource::Mixxx, std::to_string(static_cast<int>(sync_.mixxx().status())));
    });
    add([]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###settingsWindow");
        if (window) {
            ImGui::GetIO().AddMousePosEvent(window->Pos.x + window->Size.x * 0.6f, window->Pos.y + window->Size.y * 0.6f);
        }
    }, 2);
    for (int i = 0; i < 12; ++i) {
        add([]() { ImGui::GetIO().AddMouseWheelEvent(0.0f, -5.0f); }, 1);
    }
    add(nullptr, 4);
    shot("settings-sync-mixxx");
    add([this]() {
        settings_.mixxxEnabled = false;
        settingsOpen_ = false;
    }, 4);
    add([this]() { openSettings(SettingsAppearance); }, 8);
    add([]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###settingsWindow");
        if (window) {
            const ImGuiStyle& style = ImGui::GetStyle();
            ImGui::GetIO().AddMousePosEvent(window->Pos.x + window->Size.x - style.FramePadding.x - window->FontRefSize * 0.5f, window->Pos.y + style.FramePadding.y + window->FontRefSize * 0.5f);
        }
    }, 3);
    add([]() { ImGui::GetIO().AddMouseButtonEvent(0, true); }, 2);
    add([]() { ImGui::GetIO().AddMouseButtonEvent(0, false); }, 3, nullptr, [this, record]() {
        record("clicking the close button of the Settings window closes it", !settingsOpen_, settingsOpen_ ? "still open" : "closed");
    });
    add([this]() { settingsOpen_ = false; }, 3);

    add([this]() {
        blackoutBefore_ = engine_.blackout;
    }, 1);
    press(ImGuiKey_B, false, false);
    add(nullptr, 2, nullptr, [this, record]() {
        record("the key B toggles the blackout with the default shortcut", engine_.blackout != blackoutBefore_, engine_.blackout ? "on" : "off");
    });
    press(ImGuiKey_B, false, false);
    add(nullptr, 2, nullptr, [this, record]() {
        record("pressing B again switches it back", engine_.blackout == blackoutBefore_, engine_.blackout ? "on" : "off");
    });

    add([this]() {
        sc::Binding binding;
        binding.key = "J";
        binding.ctrl = true;
        shortcuts_.set(sc::Action::Blackout, binding);
        blackoutBefore_ = engine_.blackout;
    }, 1);
    press(ImGuiKey_B, false, false);
    add(nullptr, 2, nullptr, [this, record]() {
        record("after moving Blackout to Ctrl+J the old key B does nothing", engine_.blackout == blackoutBefore_, engine_.blackout ? "on" : "off");
    });
    press(ImGuiKey_J, false, false);
    add(nullptr, 2, nullptr, [this, record]() {
        record("J without Ctrl does nothing", engine_.blackout == blackoutBefore_, engine_.blackout ? "on" : "off");
    });
    press(ImGuiKey_J, true, true);
    add(nullptr, 2, nullptr, [this, record]() {
        record("Ctrl+Shift+J does nothing because the modifiers must match", engine_.blackout == blackoutBefore_, engine_.blackout ? "on" : "off");
    });
    press(ImGuiKey_J, true, false);
    add(nullptr, 2, nullptr, [this, record]() {
        record("Ctrl+J toggles the blackout", engine_.blackout != blackoutBefore_, engine_.blackout ? "on" : "off");
    });
    press(ImGuiKey_J, true, false);
    add([this]() { shortcuts_.resetAll(); }, 2, nullptr, [this, record]() {
        record("Ctrl+J again switches it off and the default can be restored", !engine_.blackout && shortcuts_.isDefault(), engine_.blackout ? "on" : "off");
    });

    add([this]() {
        fs::remove(fs::path(shortcutsPath_));
        openSettings(SettingsShortcuts);
    }, 8);
    shot("settings-shortcuts-100");
    add([this]() {
        shortcutCapture_ = static_cast<int>(sc::Action::Blackout);
    }, 3);
    press(ImGuiKey_J, true, false);
    add(nullptr, 4, nullptr, [this, record]() {
        const sc::Binding& binding = shortcuts_.get(sc::Action::Blackout);
        record("capturing a key combination in the Shortcuts page sets it", binding.key == "J" && binding.ctrl && !binding.shift && !binding.alt && shortcutCapture_ == -1, sc::format(binding));
        const std::string file = readText(fs::path(shortcutsPath_));
        record("the new shortcut is saved to shortcuts.json", file.find("Ctrl+J") != std::string::npos, std::to_string(file.size()) + " bytes");
    });
    add([this]() { shortcutCapture_ = static_cast<int>(sc::Action::Tap); }, 3);
    press(ImGuiKey_J, true, false);
    add(nullptr, 4, nullptr, [this, record]() {
        const sc::Binding& binding = shortcuts_.get(sc::Action::Tap);
        record("a shortcut that is already used is refused with a message", binding.key == "Space" && !shortcutMessage_.empty(), shortcutMessage_);
    });
    add([this]() { shortcutCapture_ = static_cast<int>(sc::Action::Tap); }, 3);
    press(ImGuiKey_3, false, false);
    add(nullptr, 4, nullptr, [this, record]() {
        const sc::Binding& binding = shortcuts_.get(sc::Action::Tap);
        record("a digit that plays a column is refused with the name of the column", binding.key == "Space" && !shortcutMessage_.empty(), shortcutMessage_);
    });
    add([this]() { shortcutCapture_ = static_cast<int>(sc::Action::Tap); }, 3);
    press(ImGuiKey_Escape, false, false);
    add(nullptr, 4, nullptr, [this, record]() {
        record("Esc cancels the capture and keeps the shortcut", shortcutCapture_ == -1 && shortcuts_.get(sc::Action::Tap).key == "Space", sc::format(shortcuts_.get(sc::Action::Tap)));
    });
    add([this]() {
        shortcuts_.resetAll();
        saveShortcuts();
        settingsOpen_ = false;
        shortcutCapture_ = -1;
        shortcutMessage_.clear();
    }, 3);

    add([this, record]() {
        const std::string newer = "{\"version\": 999, \"bindings\": {\"blackout\": \"K\"}}\n";
        writeText(fs::path(shortcutsPath_), newer);
        loadShortcuts();
        const bool defaults = shortcuts_.isDefault();
        sc::Binding binding;
        binding.key = "J";
        binding.ctrl = true;
        shortcuts_.set(sc::Action::Blackout, binding);
        saveShortcuts();
        const fs::path copy = fs::path(shortcutsPath_ + ".bad");
        const bool kept = fs::exists(copy) && readText(copy) == newer;
        const bool written = readText(fs::path(shortcutsPath_)).find("\"version\": 1") != std::string::npos;
        record("a shortcut file from a newer version is ignored and the defaults apply", defaults, defaults ? "defaults" : "not defaults");
        record("changing a shortcut first keeps a copy of the newer file as shortcuts.json.bad", kept && written, std::string("copy ") + (kept ? "kept" : "missing") + ", new file " + (written ? "written" : "missing"));
        shortcuts_.resetAll();
        saveShortcuts();
        std::error_code ec;
        fs::remove(copy, ec);
    }, 3);

    add([this]() { settings_.uiScale = 1.0f; uiScaleEdit_ = 1.0f; }, 3);
    press(ImGuiKey_Equal, true, false);
    add(nullptr, 3, nullptr, [this, record]() {
        record("Ctrl+= makes the interface larger by 10 percent points", std::fabs(settings_.uiScale - 1.1f) < 0.001f, std::to_string(settings_.uiScale));
    });
    press(ImGuiKey_Minus, true, false);
    press(ImGuiKey_Minus, true, false);
    add(nullptr, 3, nullptr, [this, record]() {
        record("Ctrl+- twice makes it smaller", std::fabs(settings_.uiScale - 0.9f) < 0.001f, std::to_string(settings_.uiScale));
    });
    press(ImGuiKey_0, true, false);
    add(nullptr, 3, nullptr, [this, record]() {
        record("Ctrl+0 brings it back to the recommended size for the screen", std::fabs(settings_.uiScale - recommendedInterfaceScale()) < 0.001f, std::to_string(settings_.uiScale) + " against " + std::to_string(recommendedInterfaceScale()));
        record("the text starts at the base size of 13 points", std::fabs(ImGui::GetStyle().FontSizeBase - 13.0f) < 0.01f, std::to_string(ImGui::GetStyle().FontSizeBase));
    });

    for (const float scale : {1.25f, 1.5f, 2.0f}) {
        add([this, scale]() {
            settings_.uiScale = scale;
            settings_.uiAutoScale = false;
            uiScaleEdit_ = scale;
        }, 4, nullptr, [baseFrame, basePadding, scale, record]() {
            const ImGuiStyle& style = ImGui::GetStyle();
            const float frame = measuredFrameHeight();
            const float ratio = *baseFrame > 0.0f ? frame / *baseFrame : 0.0f;
            const float paddingRatio = *basePadding > 0.0f ? style.FramePadding.y / *basePadding : 0.0f;
            char text[160];
            std::snprintf(text, sizeof(text), "frame %.1f against %.1f is x%.2f, padding x%.2f", frame, *baseFrame, ratio, paddingRatio);
            record("interface size " + std::to_string(static_cast<int>(scale * 100.0f)) + " percent scales the controls", std::fabs(ratio - scale) < scale * 0.06f && std::fabs(style.FramePadding.y - *basePadding * scale) <= 1.0f && std::fabs(style.FontScaleMain - scale) < 0.001f, text);
        });
    }
    add([this]() { settings_.uiScale = 1.0f; uiScaleEdit_ = 1.0f; }, 3);

    const size_t scalePlusStart = t.steps.size();
    add([this]() {
        settings_.uiScale = 1.0f;
        settings_.uiAutoScale = false;
        uiScaleEdit_ = 1.0f;
        ui::testStepUpRect = ImRect();
        ui::testValueCellLabel = "###optScale";
        openSettings(SettingsAppearance);
    }, 8);
    add([]() {
        const ImGuiViewport* main = ImGui::GetMainViewport();
        ImGui::SetWindowPos("###settingsWindow", ImVec2(main->Pos.x + 30.0f, main->Pos.y + 30.0f));
        ImGui::SetWindowSize("###settingsWindow", ImVec2(main->Size.x - 60.0f, main->Size.y - 60.0f));
        ImGui::SetWindowFocus("###settingsWindow");
        if (ImGuiWindow* window = ImGui::FindWindowByName("###settingsWindow")) {
            ImGui::BringWindowToDisplayFront(window);
        }
        ui::testScrollToCell = true;
    }, 6);
    add([]() {
        const ImRect plus = ui::testStepUpRect;
        ImGui::GetIO().AddMousePosEvent((plus.Min.x + plus.Max.x) * 0.5f, (plus.Min.y + plus.Max.y) * 0.5f);
    }, 3);
    add([]() {
        const ImRect plus = ui::testStepUpRect;
        ImGui::GetIO().AddMousePosEvent((plus.Min.x + plus.Max.x) * 0.5f, (plus.Min.y + plus.Max.y) * 0.5f);
    }, 3);
    add([]() { ImGui::GetIO().AddMouseButtonEvent(0, true); }, 2);
    add([]() { ImGui::GetIO().AddMouseButtonEvent(0, false); }, 6, nullptr, [this, record]() {
        const ImRect plus = ui::testStepUpRect;
        char text[160];
        const ImGuiWindow* hoveredWindow = ImGui::GetCurrentContext()->HoveredWindow;
        std::snprintf(text, sizeof(text), "interface size %.2f, in the field %.2f, + at %.0f,%.0f, mouse over %s", settings_.uiScale, uiScaleEdit_, plus.Min.x, plus.Min.y, hoveredWindow ? hoveredWindow->Name : "nothing");
        record("the + next to Interface size makes the interface bigger at once", plus.GetWidth() > 0.0f && settings_.uiScale > 1.001f && std::fabs(settings_.uiScale - uiScaleEdit_) < 0.0001f, text);
    });
    add([this]() {
        ui::testValueCellLabel = nullptr;
        settings_.uiScale = 1.0f;
        uiScaleEdit_ = 1.0f;
        settingsOpen_ = false;
    }, 4);
    const size_t scalePlusEnd = t.steps.size();

    for (const float dpi : {1.25f, 1.5f, 2.0f}) {
        add([this, dpi]() {
            settings_.uiAutoScale = true;
            dpiOverride_ = dpi;
        }, 4, nullptr, [this, baseFrame, basePadding, dpi, record]() {
            const ImGuiStyle& style = ImGui::GetStyle();
            const float frame = measuredFrameHeight();
            const float ratio = *baseFrame > 0.0f ? frame / *baseFrame : 0.0f;
            const float paddingRatio = *basePadding > 0.0f ? style.FramePadding.y / *basePadding : 0.0f;
            char text[160];
            std::snprintf(text, sizeof(text), "display scale %.2f, frame x%.2f, padding x%.2f", dpiScale_, ratio, paddingRatio);
            record("a display scale of " + std::to_string(static_cast<int>(dpi * 100.0f)) + " percent is followed when Match the display scale is on", std::fabs(dpiScale_ - dpi) < 0.001f && std::fabs(ratio - dpi) < dpi * 0.06f && std::fabs(style.FramePadding.y - *basePadding * dpi) <= 1.0f, text);
        });
    }
    add([this]() {
        settings_.uiAutoScale = false;
        dpiOverride_ = 0.0f;
    }, 4, nullptr, [this, record]() {
        record("with Match the display scale off the display scale is ignored", std::fabs(ImGui::GetStyle().FontScaleDpi - 1.0f) < 0.001f, std::to_string(ImGui::GetStyle().FontScaleDpi));
    });

    struct Combo {
        int width;
        int height;
        float scale;
        bool display = false;
    };
    const Combo combos[] = {
        {1024, 600, 1.0f}, {1024, 600, 1.5f}, {1024, 600, 2.0f},
        {1280, 720, 1.0f}, {1280, 720, 1.5f}, {1280, 720, 2.0f},
        {1600, 900, 1.25f}, {1600, 900, 2.0f},
        {1920, 1080, 1.0f}, {1920, 1080, 1.5f}, {1920, 1080, 2.0f},
        {2560, 1440, 1.5f}, {2560, 1440, 2.0f},
        {1920, 1080, 1.25f, true}, {1920, 1080, 1.5f, true}, {2560, 1440, 1.5f, true}, {2560, 1440, 2.0f, true},
        {3200, 1800, 2.0f, true}, {3840, 2160, 2.5f, true},
    };
    for (const Combo& combo : combos) {
        const std::string label = std::to_string(combo.width) + "x" + std::to_string(combo.height) + " at " + std::to_string(static_cast<int>(combo.scale * 100.0f)) + (combo.display ? " percent display scale" : " percent");
        const std::string shotTag = std::to_string(static_cast<int>(combo.scale * 100.0f)) + (combo.display ? "d" : "");
        resizeTo(combo.width, combo.height);
        add([this, combo]() {
            settings_.uiScale = combo.display ? 1.0f : combo.scale;
            settings_.uiAutoScale = combo.display;
            dpiOverride_ = combo.display ? combo.scale : 0.0f;
            uiScaleEdit_ = settings_.uiScale;
            resetWindowLayout();
        }, 8, nullptr, [label, record]() {
            std::string detail;
            const bool usable = allPanelsUsable(detail);
            record("the default layout is usable at " + label, usable, detail);
        });
        add([this]() { openSettings(SettingsAppearance); }, 8, nullptr, [label, record]() {
            const ImGuiWindow* window = ImGui::FindWindowByName("###settingsWindow");
            record("the Settings window fits at " + label, window && insideMainWindow(window, 2.0f) && window->Size.x >= 200.0f && window->Size.y >= 120.0f, describe(window));
        });
        shot("settings-" + std::to_string(combo.width) + "x" + std::to_string(combo.height) + "-" + shotTag);
        add([this]() { settingsOpen_ = false; openManual(std::string()); }, 8, nullptr, [label, record]() {
            const ImGuiWindow* window = ImGui::FindWindowByName("###manualWindow");
            record("the manual window fits at " + label, window && insideMainWindow(window, 2.0f) && window->Size.x >= 200.0f && window->Size.y >= 120.0f, describe(window));
        });
        add([this]() { manualOpen_ = false; }, 3);
        shot("main-" + std::to_string(combo.width) + "x" + std::to_string(combo.height) + "-" + shotTag);
    }
    add([this]() {
        settings_.uiScale = 1.0f;
        settings_.uiAutoScale = false;
        dpiOverride_ = 0.0f;
        uiScaleEdit_ = 1.0f;
    }, 3);
    resizeTo(1100, 650);
    add([this]() { requestWorkspace("uitest-one"); }, 10, nullptr, [record]() {
        std::string detail;
        const bool usable = allPanelsUsable(detail);
        record("a workspace saved on a larger window loads into a smaller one and stays inside it", usable, detail);
    });
    resizeTo(1600, 900);
    add([this]() { resetWindowLayout(); }, 8);

    add([this]() {
        settings_.uiContrast = "high";
    }, 4, nullptr, [record]() {
        const ImGuiStyle& style = ImGui::GetStyle();
        record("the high contrast option switches the style", ui::kHighContrast && style.Colors[ImGuiCol_Text].x > 0.99f && style.Colors[ImGuiCol_NavCursor].x > 0.9f && style.Colors[ImGuiCol_NavCursor].z < 0.5f, "text " + std::to_string(style.Colors[ImGuiCol_Text].x) + ", focus ring blue " + std::to_string(style.Colors[ImGuiCol_NavCursor].z));
    });
    add([this]() { openSettings(SettingsAppearance); }, 8);
    shot("settings-high-contrast-100");
    add([this]() { settingsOpen_ = false; settings_.uiContrast = "standard"; }, 4, nullptr, [record]() {
        record("and switching it off restores the standard style", !ui::kHighContrast && ImGui::GetStyle().Colors[ImGuiCol_Text].x < 0.95f, std::to_string(ImGui::GetStyle().Colors[ImGuiCol_Text].x));
    });

    add([this]() {
        settings_.uiKeyboardNav = true;
        shortcuts_.set(sc::Action::Tap, sc::Binding());
        shortcuts_.set(sc::Action::TimelinePlay, sc::Binding());
        sc::Binding space;
        space.key = "Space";
        shortcuts_.set(sc::Action::Blackout, space);
        ImGui::SetWindowFocus("###trigger");
        blackoutBefore_ = engine_.blackout;
        navSeen_.clear();
    }, 6, nullptr, [record]() {
        record("keyboard navigation turns the navigation flag on", (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_NavEnableKeyboard) != 0, "flags " + std::to_string(ImGui::GetIO().ConfigFlags));
    });
    for (int i = 0; i < 6; ++i) {
        press(ImGuiKey_Tab, false, false);
        add([this]() {
            navSeen_.push_back(ImGui::GetCurrentContext()->NavId);
        }, 1);
    }
    add(nullptr, 2, nullptr, [this, record]() {
        std::set<ImGuiID> distinct(navSeen_.begin(), navSeen_.end());
        distinct.erase(0);
        record("Tab moves the focus through different controls", distinct.size() >= 4, std::to_string(distinct.size()) + " different controls in 6 presses" + " in " + std::string(ImGui::GetCurrentContext()->NavWindow ? ImGui::GetCurrentContext()->NavWindow->Name : "no window"));
        record("the focus ring is visible while navigating with the keyboard", ImGui::GetIO().NavActive && ImGui::GetIO().NavVisible, std::string("active ") + (ImGui::GetIO().NavActive ? "yes" : "no") + ", visible " + (ImGui::GetIO().NavVisible ? "yes" : "no"));
    });
    shot("keyboard-focus");
    add([this]() { blackoutBefore_ = engine_.blackout; }, 1);
    press(ImGuiKey_Space, false, false);
    add(nullptr, 3, nullptr, [this, record]() {
        record("Space does not fire a shortcut while a control has the keyboard focus", engine_.blackout == blackoutBefore_, engine_.blackout ? "blackout on" : "blackout off");
    });
    auto afterFirstEsc = std::make_shared<std::string>();
    press(ImGuiKey_Escape, false, false);
    add(nullptr, 3, nullptr, [afterFirstEsc]() {
        const ImGuiIO& io = ImGui::GetIO();
        *afterFirstEsc = std::string("after the first Esc: text input ") + (io.WantTextInput ? "yes" : "no") + ", focus ring " + (io.NavVisible ? "yes" : "no");
    });
    press(ImGuiKey_Escape, false, false);
    add([this]() { blackoutBefore_ = engine_.blackout; }, 3);
    press(ImGuiKey_Space, false, false);
    add(nullptr, 3, nullptr, [this, record, afterFirstEsc]() {
        record("after Esc leaves the control Space fires the shortcut again", engine_.blackout != blackoutBefore_, std::string(engine_.blackout ? "blackout on" : "blackout off") + "; " + *afterFirstEsc);
    });
    add([this]() {
        engine_.blackout = false;
        settings_.uiKeyboardNav = false;
        shortcuts_.resetAll();
    }, 6, nullptr, [record]() {
        record("turning keyboard navigation off clears the navigation flag", (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_NavEnableKeyboard) == 0, "flags " + std::to_string(ImGui::GetIO().ConfigFlags));
    });

    add([this]() {
        ShowTimeline& tl = timeline_.timeline();
        tl.tracks.clear();
        const int clipTrack = addTrack(tl, TrackKind::Clip, "Intro", 2);
        TimelineBlock intro;
        intro.start = 0.0;
        intro.length = 6.0;
        intro.source = clipLibrary().front().name;
        intro.label = "Intro";
        placeBlock(tl, static_cast<size_t>(clipTrack), intro);
        TimelineBlock later = intro;
        later.start = 6.0;
        later.label.clear();
        later.color = {0.92f, 0.52f, 0.18f};
        placeBlock(tl, static_cast<size_t>(clipTrack), later);
        const int fxTrack = addTrack(tl, TrackKind::Effect, "", 0);
        TimelineBlock glow;
        glow.start = 0.5;
        glow.length = 5.0;
        glow.fadeIn = 1.0;
        glow.fadeOut = 1.0;
        glow.source = effectLibrary().front().name;
        glow.color = {0.56f, 0.38f, 0.86f};
        placeBlock(tl, static_cast<size_t>(fxTrack), glow);
        const int columnTrack = addTrack(tl, TrackKind::Column, "", 1);
        TimelineBlock column;
        column.start = 8.0;
        column.length = 2.0;
        column.source = "2";
        column.color = {0.20f, 0.68f, 0.64f};
        placeBlock(tl, static_cast<size_t>(columnTrack), column);
        settings_.timelineEnabled = true;
        timelineOpen_ = true;
    }, 4);
    add([this]() {
        timeline_.runner().seek(2.0);
        timeline_.runner().play();
    }, 30);
    add([]() {
        const ImGuiViewport* main = ImGui::GetMainViewport();
        ImGui::SetWindowPos("###timeline", ImVec2(main->Pos.x + 40.0f, main->Pos.y + 60.0f));
        ImGui::SetWindowSize("###timeline", ImVec2(std::min(1100.0f, main->Size.x - 80.0f), std::min(520.0f, main->Size.y - 120.0f)));
        ImGui::SetWindowFocus("###timeline");
    }, 8, nullptr, [this, record]() {
        const Layer& layer = engine_.comp.layers[1];
        const int column = layer.activeColumn;
        const bool loose = column >= 0 && layer.guestOf[static_cast<size_t>(column)] == Engine::kLooseGuest;
        bool slot = false;
        for (const EffectSlot& fx : engine_.comp.master.fx) {
            slot = slot || fx.loose;
        }
        record("a clip block plays its clip on the layer of its track without a cell", loose, "active column " + std::to_string(column));
        record("an effect block puts its effect on the master while the playhead is inside it", slot, slot ? "slot found" : "no slot");
    });
    shot("timeline-tracks");
    add([this]() {
        timeline_.timeline().tracks.clear();
        timeline_.runner().stop();
        settings_.timelineEnabled = false;
        timelineOpen_ = false;
    }, 8, nullptr, [this, record]() {
        bool slot = false;
        for (const EffectSlot& fx : engine_.comp.master.fx) {
            slot = slot || fx.loose;
        }
        const Layer& layer = engine_.comp.layers[1];
        bool guest = false;
        for (int g : layer.guestOf) {
            guest = guest || g == Engine::kLooseGuest;
        }
        record("removing the tracks takes the block clip and the block effect away again", !slot && !guest, std::string(slot ? "slot left" : "no slot") + ", " + (guest ? "guest left" : "no guest"));
    });

    add([this]() {
        openNodeEditorNew();
    }, 20, [this]() { return nodes_ && nodes_->canvasSize.x > 50.0f && nodes_->hasGraph; });
    add(nullptr, 6);
    add(nullptr, 1, nullptr, [this, record]() {
        record("the node editor opens with a canvas at 100 percent zoom", nodes_ && nodes_->hasGraph && std::fabs(nodes_->zoom - 1.0f) < 0.001f, nodes_ ? std::to_string(nodes_->zoom) : "no editor");
    });
    shot("node-editor-100");
    add([this]() {
        const NodeEditorState& s = *nodes_;
        zoomMouse_ = ImVec2(s.canvasOrigin.x + s.canvasSize.x * 0.3f, s.canvasOrigin.y + s.canvasSize.y * 0.4f);
        const float k = std::clamp(ImGui::GetFontSize() / 16.0f, 0.75f, 2.5f) * s.zoom;
        zoomPoint_ = ImVec2((zoomMouse_.x - s.canvasOrigin.x - s.pan.x) / k, (zoomMouse_.y - s.canvasOrigin.y - s.pan.y) / k);
        ImGuiIO& io = ImGui::GetIO();
        io.AddMousePosEvent(zoomMouse_.x, zoomMouse_.y);
    }, 4);
    add([]() {
        ImGuiIO& io = ImGui::GetIO();
        io.AddKeyEvent(ImGuiMod_Ctrl, true);
        io.AddMouseWheelEvent(0.0f, 1.0f);
    }, 3);
    add([]() { ImGui::GetIO().AddKeyEvent(ImGuiMod_Ctrl, false); }, 3, nullptr, [this, record]() {
        const NodeEditorState& s = *nodes_;
        const float k = std::clamp(ImGui::GetFontSize() / 16.0f, 0.75f, 2.5f) * s.zoom;
        const ImVec2 now((zoomMouse_.x - s.canvasOrigin.x - s.pan.x) / k, (zoomMouse_.y - s.canvasOrigin.y - s.pan.y) / k);
        record("Ctrl and the mouse wheel zoom the node canvas in", std::fabs(s.zoom - 1.1f) < 0.01f, "zoom " + std::to_string(s.zoom));
        record("the point under the mouse stays under the mouse while zooming", std::fabs(now.x - zoomPoint_.x) < 1.0f && std::fabs(now.y - zoomPoint_.y) < 1.0f, "moved by " + std::to_string(now.x - zoomPoint_.x) + ", " + std::to_string(now.y - zoomPoint_.y));
    });
    shot("node-editor-zoomed-in");
    add([]() {
        ImGuiIO& io = ImGui::GetIO();
        io.AddKeyEvent(ImGuiMod_Ctrl, true);
        for (int i = 0; i < 30; ++i) {
            io.AddMouseWheelEvent(0.0f, -1.0f);
        }
    }, 40);
    add([]() { ImGui::GetIO().AddKeyEvent(ImGuiMod_Ctrl, false); }, 3, nullptr, [this, record]() {
        record("zooming out stops at the smallest zoom", std::fabs(nodes_->zoom - kNodeZoomMin) < 0.001f, "zoom " + std::to_string(nodes_->zoom));
    });
    shot("node-editor-zoomed-out");
    add([]() {
        ImGuiIO& io = ImGui::GetIO();
        io.AddKeyEvent(ImGuiMod_Ctrl, true);
        for (int i = 0; i < 60; ++i) {
            io.AddMouseWheelEvent(0.0f, 1.0f);
        }
    }, 70);
    add([]() { ImGui::GetIO().AddKeyEvent(ImGuiMod_Ctrl, false); }, 3, nullptr, [this, record]() {
        record("zooming in stops at the largest zoom", std::fabs(nodes_->zoom - kNodeZoomMax) < 0.001f, "zoom " + std::to_string(nodes_->zoom));
    });
    press(ImGuiKey_0, false, false);
    add(nullptr, 3, nullptr, [this, record]() {
        record("the key 0 resets the canvas zoom to 100 percent", std::fabs(nodes_->zoom - 1.0f) < 0.001f, "zoom " + std::to_string(nodes_->zoom));
    });
    press(ImGuiKey_Minus, false, false);
    add(nullptr, 3, nullptr, [this, record]() {
        record("the key - zooms the canvas out", nodes_->zoom < 1.0f, "zoom " + std::to_string(nodes_->zoom));
    });
    press(ImGuiKey_Equal, false, false);
    press(ImGuiKey_Equal, false, false);
    add(nullptr, 3, nullptr, [this, record]() {
        record("the key = zooms the canvas in", nodes_->zoom > 1.0f, "zoom " + std::to_string(nodes_->zoom));
    });
    press(ImGuiKey_0, false, false);
    add([this]() {
        GraphDocument chain;
        chain.name = nodes_->graph.name;
        const int uv = chain.addNode("uv", 0.0f, 0.0f);
        const int rotate = chain.addNode("rotate", 200.0f, 0.0f);
        const int sample = chain.addNode("sample", 400.0f, 0.0f);
        const int saturation = chain.addNode("saturation", 600.0f, 0.0f);
        const int alpha = chain.addNode("makecoloura", 800.0f, 0.0f);
        const int output = chain.addNode("output", 1000.0f, 0.0f);
        chain.connect(uv, 0, rotate, 0);
        chain.connect(rotate, 0, sample, 0);
        chain.connect(sample, 0, saturation, 0);
        chain.connect(saturation, 0, alpha, 0);
        chain.connect(alpha, 0, output, 0);
        int group = -1;
        groupSelection(chain, {rotate, sample, saturation}, "Interface group", group);
        addGraphComment(chain.comments, 100.0f, -160.0f, "Interface comment");
        nodes_->graph = chain;
        nodes_->picked.clear();
        nodes_->pickedComments.clear();
        nodes_->selected = -1;
    }, 14, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###nodeeditor");
        const bool shown = window != nullptr && !window->Hidden && insideMainWindow(window, 2.0f);
        record("the node editor draws a graph with a group and a comment inside the main window", shown && nodes_->graph.subgraphs.size() == 1 && nodes_->graph.comments.size() == 1 && hasGroupNodes(nodes_->graph), window ? describe(window) : "missing");
        const CompiledGraph compiled = compileGraph(nodes_->graph);
        record("a graph with a group compiles to one shader and drawing it changes nothing", compiled.ok && nodes_->graph.subgraphs.size() == 1 && nodes_->graph.nodes.size() == 4 && nodes_->graph.comments[0].text == "Interface comment", compiled.firstError());
    });
    shot("node-editor-group");
    add([this]() {
        nodesOpen_ = false;
        const fs::path graphs = fs::path(userDataDir()) / "nodes";
        std::error_code ec;
        fs::remove(graphs / "New effect.nyxfx", ec);
    }, 4);

    const auto transitionSaved = std::make_shared<bool>(false);
    add([this, transitionSaved]() {
        GraphDocument transition = newTransitionGraph("Interface transition");
        const CompiledTransition compiled = compileTransitionGraph(transition, transition.name);
        std::string error;
        *transitionSaved = compiled.ok && saveTransitionShader(shaderDirectory(), transition.name, compiled.source, error);
        syncNodeEffects();
    }, 12, nullptr, [this, record, transitionSaved]() {
        bool found = false;
        bool usable = false;
        for (const TransitionDef& def : transitionLibrary()) {
            if (def.path.find(transitionShaderFileName("Interface transition")) != std::string::npos) {
                found = true;
                usable = def.usable();
            }
        }
        record("a transition graph saved as a shader appears in the transition list and is usable", *transitionSaved && found && usable, std::string(*transitionSaved ? "saved" : "not saved") + ", " + (found ? "found" : "missing") + ", " + (usable ? "usable" : "not usable"));
    });
    add([this]() {
        removeTransitionShader(shaderDirectory(), "Interface transition");
        syncNodeEffects();
    }, 8, nullptr, [this, record]() {
        bool usable = false;
        bool known = false;
        for (const TransitionDef& def : transitionLibrary()) {
            if (def.path.find(transitionShaderFileName("Interface transition")) != std::string::npos) {
                known = true;
                usable = def.usable();
            }
        }
        std::error_code ec;
        const bool fileGone = !fs::exists(fs::path(shaderDirectory()) / transitionShaderFileName("Interface transition"), ec);
        record("removing the shader of a transition graph deletes the file and the transition falls back instead of running", fileGone && !usable, std::string(fileGone ? "file gone" : "file still there") + ", " + (known ? (usable ? "still usable" : "marked gone") : "not listed"));
    });

    const auto noticeDir = std::make_shared<fs::path>(fs::path(userDataDir()) / "resoport_notice_uitest");
    const auto noticeCompName = std::make_shared<std::string>();
    const size_t resoNoticeStart = t.steps.size();
    add([this, noticeDir, noticeCompName]() {
        std::error_code ec;
        fs::remove_all(*noticeDir, ec);
        fs::create_directories(*noticeDir, ec);
        const auto le16 = [](std::string& text, unsigned int value) {
            text.push_back(static_cast<char>(value & 0xFF));
            text.push_back(static_cast<char>((value >> 8) & 0xFF));
        };
        const auto le32 = [](std::string& text, unsigned long long value) {
            for (int i = 0; i < 4; ++i) {
                text.push_back(static_cast<char>((value >> (8 * i)) & 0xFF));
            }
        };
        const auto tinyZip = [&](const std::vector<std::pair<std::string, std::string>>& files) {
            std::string out;
            std::string central;
            for (const auto& file : files) {
                const unsigned long long size = file.second.size();
                const unsigned int crc = archive::crc32Update(0, reinterpret_cast<const unsigned char*>(file.second.data()), file.second.size());
                const size_t offset = out.size();
                le32(out, 0x04034B50);
                le16(out, 20);
                le16(out, 0);
                le16(out, 0);
                le16(out, 0);
                le16(out, 0x21);
                le32(out, crc);
                le32(out, size);
                le32(out, size);
                le16(out, static_cast<unsigned int>(file.first.size()));
                le16(out, 0);
                out += file.first;
                out += file.second;
                le32(central, 0x02014B50);
                le16(central, 0x031E);
                le16(central, 20);
                le16(central, 0);
                le16(central, 0);
                le16(central, 0);
                le16(central, 0x21);
                le32(central, crc);
                le32(central, size);
                le32(central, size);
                le16(central, static_cast<unsigned int>(file.first.size()));
                le16(central, 0);
                le16(central, 0);
                le16(central, 0);
                le16(central, 0);
                le32(central, 0x81A40000ull);
                le32(central, offset);
                central += file.first;
            }
            const size_t directoryStart = out.size();
            out += central;
            le32(out, 0x06054B50);
            le16(out, 0);
            le16(out, 0);
            le16(out, static_cast<unsigned int>(files.size()));
            le16(out, static_cast<unsigned int>(files.size()));
            le32(out, central.size());
            le32(out, directoryStart);
            le16(out, 0);
            return out;
        };
        const std::string composition = "<Composition name=\"x\"/>";
        std::ofstream(*noticeDir / "Show.pack", std::ios::binary) << tinyZip({{"Media/clip.txt", "not a video"}, {"show.avc", composition}});
        std::ofstream(*noticeDir / "Other.avc2", std::ios::binary) << "<?xml version=\"1.0\"?>\n<Composition name=\"x\"/>\n";
        std::ofstream(*noticeDir / "plain.zip", std::ios::binary) << tinyZip({{"show.avc", composition}});
        std::ofstream(*noticeDir / "disguised.avc", std::ios::binary) << tinyZip({{"show.avc", composition}});
        std::ofstream(*noticeDir / "escape.zip", std::ios::binary) << tinyZip({{"../escape.avc", composition}});
        std::vector<unsigned char> pixels(8 * 8 * 3, 0);
        for (size_t i = 1; i < pixels.size(); i += 3) {
            pixels[i] = 200;
        }
        const fs::path picture = *noticeDir / "picture.png";
        stbi_write_png(pathToUtf8(picture).c_str(), 8, 8, 3, pixels.data(), 24);
        std::ifstream pictureFile(picture, std::ios::binary);
        const std::string pictureBytes((std::istreambuf_iterator<char>(pictureFile)), std::istreambuf_iterator<char>());
        pictureFile.close();
        std::error_code removeEc;
        fs::remove(picture, removeEc);
        const std::string archived = "<?xml version='1.0' encoding='utf-8'?>\n"
            "<Composition name=\"Archive Import\" numDecks=\"1\" numLayers=\"1\" numColumns=\"2\">\n"
            "<versionInfo name=\"Resolume Arena\" majorVersion=\"7\" minorVersion=\"22\" />\n"
            "<CompositionInfo name=\"Archive Import\" width=\"1280\" height=\"720\" />\n"
            "<Layer layerIndex=\"0\"><VideoTrack /></Layer>\n"
            "<Deck><Params><Param name=\"Name\" value=\"Packed\" /></Params>\n"
            "<Clip layerIndex=\"0\" columnIndex=\"0\"><VideoTrack><PrimarySource><VideoSource type=\"VideoFormatReaderSource\" fileName=\"C:\\Elsewhere\\Archive Green.png\" /></PrimarySource></VideoTrack></Clip>\n"
            "</Deck></Composition>\n";
        std::ofstream(*noticeDir / "import.zip", std::ios::binary) << tinyZip({{"Media/Archive Green.png", pictureBytes}, {"Show/import.avc", archived}});
        *noticeCompName = engine_.comp.name;
        queueDroppedFiles({pathToUtf8(*noticeDir / "Show.pack")});
    }, 300, [this]() { return resoPort_.noticeShown; }, [this, record, noticeCompName]() {
        const bool shown = resoPort_.open && resoPort_.noticeShown && !resoPort_.checked && resoPort_.message.empty();
        record("dropping a .pack file opens ResoPort and shows a notice that names the file and the container instead of reading it", shown && resoPort_.notice.fileName == "Show.pack" && resoPort_.notice.notice == resoport_pack::NoticeKind::UnverifiedName && resoPort_.notice.signature == resoport_pack::Signature::Zip, resoPort_.notice.fileName + ", " + resoport_pack::signatureKey(resoPort_.notice.signature));
        record("the notice changed nothing in the open composition", engine_.comp.name == *noticeCompName && !resoPort_.hasImported && !resoPort_.restorePoint, engine_.comp.name);
    });
    add([]() {}, 4);
    shot("resoport-notice-pack");
    add([this]() {
        const float* button = resoPort_.listButton;
        ImGui::GetIO().AddMousePosEvent(button[0] + button[2] * 0.5f, button[1] + button[3] * 0.5f);
    }, 4);
    add([]() { ImGui::GetIO().AddMouseButtonEvent(0, true); }, 3);
    add([]() { ImGui::GetIO().AddMouseButtonEvent(0, false); }, 300, [this]() { return !resoPort_.listJob.valid() && !resoPort_.listLines.empty(); }, [this, record]() {
        std::string joined;
        for (const std::string& line : resoPort_.listLines) {
            joined += line + "\n";
        }
        record("pressing the list button lists the container and the entries of the file without importing it", joined.find("Container, from the first bytes only: zip") != std::string::npos && joined.find("Media/clip.txt  11 bytes") != std::string::npos && joined.find("Composition files (.avc): 1") != std::string::npos && !resoPort_.checked && !resoPort_.hasImported, std::to_string(resoPort_.listLines.size()) + " lines");
    });
    add([]() {}, 4);
    shot("resoport-notice-list");
    add([this, noticeDir]() {
        queueDroppedFiles({pathToUtf8(*noticeDir / "Other.avc2")});
    }, 300, [this]() { return resoPort_.noticeShown && resoPort_.notice.fileName == "Other.avc2"; }, [this, record]() {
        record("a new check clears the old list and names the next file", resoPort_.noticeShown && resoPort_.listLines.empty() && resoPort_.notice.signature == resoport_pack::Signature::Xml && resoPort_.notice.notice == resoport_pack::NoticeKind::UnverifiedName && resoPort_.notice.firstElement == "Composition", resoPort_.notice.fileName + ", " + resoport_pack::signatureKey(resoPort_.notice.signature));
    });
    const auto archiveStaging = std::make_shared<fs::path>();
    add([this, noticeDir]() {
        queueDroppedFiles({pathToUtf8(*noticeDir / "plain.zip")});
    }, 300, [this]() { return !resoPort_.checkJob.valid() && resoPort_.check.file.find("plain.zip") != std::string::npos; }, [this, record, noticeCompName, archiveStaging]() {
        const bool staged = resoPort_.check.archiveStaging && resoPort_.check.archiveStaging->active() && fs::is_directory(resoPort_.check.archiveStaging->root());
        if (staged) {
            *archiveStaging = resoPort_.check.archiveStaging->directory();
        }
        record("dropping a zip with one composition unpacks it into a staging folder and checks that composition without importing it", resoPort_.checked && !resoPort_.noticeShown && resoPort_.check.archiveComposition == "show.avc" && staged && !resoPort_.hasImported && engine_.comp.name == *noticeCompName, resoPort_.check.archiveComposition + (staged ? ", staged" : ", not staged") + ", " + resoPort_.message);
    });
    add([this, noticeDir]() {
        queueDroppedFiles({pathToUtf8(*noticeDir / "disguised.avc")});
    }, 300, [this]() { return !resoPort_.checkJob.valid() && resoPort_.noticeShown && resoPort_.notice.fileName == "disguised.avc"; }, [this, record, archiveStaging]() {
        std::error_code ec;
        record("a file named .avc whose first bytes are a zip gets the archive notice and is not unpacked", resoPort_.noticeShown && resoPort_.notice.notice == resoport_pack::NoticeKind::Archive && resoPort_.notice.signature == resoport_pack::Signature::Zip && !resoPort_.checked && resoPort_.message.empty() && !resoPort_.check.archiveStaging, resoPort_.notice.fileName);
        record("checking another file removes the staging folder of the archive checked before", !archiveStaging->empty() && !fs::exists(*archiveStaging, ec), pathToUtf8(*archiveStaging));
    });
    add([this, noticeDir]() {
        queueDroppedFiles({pathToUtf8(*noticeDir / "escape.zip")});
    }, 300, [this]() { return !resoPort_.checkJob.valid() && resoPort_.check.file.find("escape.zip") != std::string::npos; }, [this, record, noticeCompName, noticeDir]() {
        std::error_code ec;
        const fs::path staging = fs::path(userDataDir()) / "resoport-import-staging";
        size_t left = 0;
        for (auto it = fs::directory_iterator(staging, ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
            ++left;
        }
        record("a zip with a path that leaves its folder is refused as a whole, says why and leaves no staging folder", !resoPort_.checked && !resoPort_.message.empty() && !resoPort_.check.archiveError.empty() && left == 0 && engine_.comp.name == *noticeCompName && !fs::exists(*noticeDir / ".." / "escape.avc", ec), resoPort_.check.archiveError + ", " + std::to_string(left) + " left");
    });
    add([this, noticeDir]() {
        queueDroppedFiles({pathToUtf8(*noticeDir / "gone.pack")});
    }, 300, [this]() { return !resoPort_.checkJob.valid() && !resoPort_.noticeShown && !resoPort_.message.empty(); }, [this, record]() {
        record("a .pack path that does not exist says so and shows no format notice", !resoPort_.noticeShown && resoPort_.message == tr("The file does not exist"), resoPort_.message);
    });
    const auto importStaging = std::make_shared<fs::path>();
    add([this, noticeDir]() {
        queueDroppedFiles({pathToUtf8(*noticeDir / "import.zip")});
    }, 400, [this]() { return !resoPort_.checkJob.valid() && resoPort_.check.file.find("import.zip") != std::string::npos; }, [this, record, importStaging]() {
        const resoport::Report& r = resoPort_.preview;
        if (resoPort_.check.archiveStaging) {
            *importStaging = resoPort_.check.archiveStaging->directory();
        }
        record("a zip with a composition and its media is checked and finds the media inside the archive", resoPort_.checked && resoPort_.check.document.name == "Archive Import" && resoPort_.check.archiveComposition == "Show/import.avc" && r.clipsImported == 1 && r.clipsMissing == 0, std::to_string(r.clipsImported) + " found, " + std::to_string(r.clipsMissing) + " missing, " + resoPort_.message);
    });
    add([this]() {
        startResoPortImport();
    }, 600, [this]() { return !resoPort_.importJob.valid() && (resoPort_.messageGood || !resoPort_.message.empty()); }, [this, record]() {
        const Composition& comp = engine_.comp;
        const int clip = clipIndexByName(imageClipName("Archive Green"));
        std::error_code ec;
        record("importing from the archive copies the media into the library and builds the composition", resoPort_.messageGood && resoPort_.hasImported && comp.name == "Archive Import" && clip >= 0 && comp.layers[0].cells[0] == clip && fs::exists(pathFromUtf8(mediaDirectory()) / "Archive Green.png", ec), comp.name + ", clip " + std::to_string(clip) + ", " + resoPort_.message);
    });
    add([this]() {
        restoreResoPort();
        resoPort_.check = ResoPortCheck{};
        resoPort_.checked = false;
    }, 6, nullptr, [this, record, importStaging, noticeCompName]() {
        std::error_code ec;
        record("after the import the composition from before can be restored and dropping the check removes the unpacked archive", engine_.comp.name == *noticeCompName && !importStaging->empty() && !fs::exists(*importStaging, ec), engine_.comp.name + ", " + pathToUtf8(*importStaging));
    });
    add([this, noticeDir]() {
        resoPort_.open = false;
        resoPort_.noticeShown = false;
        resoPort_.message.clear();
        resoPort_.file[0] = '\0';
        resoPort_.listLines.clear();
        resoPort_.listText.clear();
        std::error_code ec;
        fs::remove_all(*noticeDir, ec);
    }, 4);
    const size_t resoNoticeEnd = t.steps.size();

    const auto conflictDir = std::make_shared<fs::path>(fs::path(userDataDir()) / "resoport_conflicts_uitest");
    const size_t resoConflictStart = t.steps.size();
    add([this, conflictDir]() {
        std::error_code ec;
        fs::remove_all(*conflictDir, ec);
        fs::create_directories(*conflictDir, ec);
        std::ofstream avc(*conflictDir / "conflicts.avc", std::ios::binary);
        avc << R"avc(<?xml version='1.0' encoding='utf-8'?>
<Composition name="Conflicts" numDecks="2" numLayers="21" numColumns="18">
<versionInfo name="Resolume Arena" majorVersion="7" minorVersion="22" microVersion="4" />
<CompositionInfo name="Conflicts" width="1920" height="1080" />
<TempoController name="TempoController"><ParamRange name="Tempo" T="DOUBLE" default="120" value="300"><PhaseSourceStatic /></ParamRange></TempoController>
<Group name="Group"><VideoTrack><ChoosableMixer name="Blend"><RenderPass name="Screen" type="Screen" baseType="Mixer" /></ChoosableMixer></VideoTrack></Group>
<Layer layerIndex="0" layerGroup="0"><VideoTrack><ChoosableMixer name="Blend"><RenderPass name="Overlay" type="Overlay" baseType="Mixer" /></ChoosableMixer></VideoTrack></Layer>
<Deck><Params name="Params"><Param name="Name" value="First" /></Params>
<Clip name="Clip" layerIndex="0" columnIndex="0"><Params name="Params"><Param name="Name" value="One" /></Params><VideoTrack><PrimarySource><VideoSource type="VideoFormatReaderSource" fileName="C:\x\one.mp4" /></PrimarySource></VideoTrack></Clip>
<Clip name="Clip" layerIndex="0" columnIndex="0"><Params name="Params"><Param name="Name" value="Twin" /></Params><VideoTrack><PrimarySource><VideoSource type="VideoFormatReaderSource" fileName="C:\x\twin.mp4" /></PrimarySource></VideoTrack></Clip>
<Clip name="Clip" layerIndex="20" columnIndex="0"><Params name="Params"><Param name="Name" value="Low" /></Params><VideoTrack><PrimarySource><VideoSource type="VideoFormatReaderSource" fileName="C:\x\low.mp4" /></PrimarySource></VideoTrack></Clip>
</Deck><Deck><Params name="Params"><Param name="Name" value="A deck name that is much longer than forty bytes" /></Params></Deck></Composition>
)avc";
        avc.close();
        queueDroppedFiles({pathToUtf8(*conflictDir / "conflicts.avc")});
    }, 400, [this]() { return resoPort_.checked; }, [this, record]() {
        const auto has = [this](const std::string& part) {
            for (const std::string& line : resoPort_.conflictLines) {
                if (line.find(part) != std::string::npos) {
                    return true;
                }
            }
            return false;
        };
        std::string joined;
        for (const std::string& line : resoPort_.conflictLines) {
            joined += line + " | ";
        }
        record("dropping a file with blend modes that no real Resolume file shows, cells that are not placed, a tempo out of range and a long deck name lists each of them in the dialog before anything is imported",
               resoPort_.open && resoPort_.checked && !resoPort_.hasImported && has("Layer 1: the blend mode Overlay") && has("Layer group 1: the blend mode Screen") && has("the clip 'Twin' shares its cell") && has("the clip 'Low' lies outside") && has("300.00 BPM") && has("1 deck names are longer than 40 bytes"), joined);
        record("the open composition is untouched while the conflicts are shown", resoPort_.mode == static_cast<int>(ResoPortMode::Replace) && !resoPort_.restorePoint && !resoPort_.hasImported, engine_.comp.name);
    });
    add([]() {}, 6);
    shot("resoport-conflicts");
    if (idaudit::compiledIn()) {
        add(nullptr, 1, nullptr, [record]() {
            record("no two items in one window shared an ID while the ResoPort conflict list was drawn", idaudit::duplicates().empty(), idaudit::duplicates().empty() ? std::to_string(idaudit::itemsSeen()) + " items in " + std::to_string(idaudit::framesSeen()) + " frames, none repeated" : idaudit::summary(10));
        });
    }
    add([this, conflictDir]() {
        resoPort_.open = false;
        resoPort_.checked = false;
        resoPort_.file[0] = '\0';
        resoPort_.folder[0] = '\0';
        resoPort_.checkedFile.clear();
        resoPort_.checkedFolder.clear();
        resoPort_.message.clear();
        resoPort_.messageGood = false;
        resoPort_.previewDirty = false;
        resoPort_.conflictLines.clear();
        resoPort_.automationLines.clear();
        resoPort_.check = ResoPortCheck();
        resoPort_.preview = resoport::Report();
        std::error_code ec;
        fs::remove_all(*conflictDir, ec);
    }, 4);
    const size_t resoConflictEnd = t.steps.size();

    const auto resoDir = std::make_shared<fs::path>(fs::path(userDataDir()) / "resoport_uitest");
    add([this, resoDir]() {
        std::error_code ec;
        fs::remove_all(*resoDir, ec);
        fs::create_directories(*resoDir, ec);
        std::vector<unsigned char> pixels(8 * 8 * 3, 0);
        for (size_t i = 0; i < pixels.size(); i += 3) {
            pixels[i] = 220;
        }
        stbi_write_png(pathToUtf8(*resoDir / "Red Square.png").c_str(), 8, 8, 3, pixels.data(), 24);
        std::ofstream avc(*resoDir / "demo.avc", std::ios::binary);
        avc << "<?xml version='1.0' encoding='utf-8'?>\n"
               "<Composition name=\"Demo Import\" numDecks=\"1\" numLayers=\"2\" numColumns=\"3\">\n"
               "<versionInfo name=\"Resolume Arena\" majorVersion=\"7\" minorVersion=\"22\" />\n"
               "<CompositionInfo name=\"Demo Import\" width=\"1280\" height=\"720\" />\n"
               "<Layer layerIndex=\"0\"><VideoTrack><RenderPass name=\"RenderPassChain\"><RenderPass name=\"Transform\" type=\"TransformEffect\" baseType=\"Effect\"><Params><ParamRange name=\"Position X\" T=\"DOUBLE\" default=\"0\" value=\"128\"><PhaseSourceStatic /></ParamRange></Params></RenderPass></RenderPass><ChoosableMixer name=\"Blend\"><RenderPass type=\"Add\" baseType=\"Mixer\"><Params><ParamRange name=\"Opacity\" value=\"0.5\" /></Params></RenderPass></ChoosableMixer></VideoTrack></Layer>\n"
               "<Layer layerIndex=\"1\"><VideoTrack><RenderPass name=\"RenderPassChain\"><RenderPass name=\"Transform\" type=\"TransformEffect\" baseType=\"Effect\"><Params><ParamRange name=\"Position X\" T=\"DOUBLE\" default=\"0\" value=\"64\"><PhaseSourceStatic /></ParamRange><ParamRange name=\"Position Y\" T=\"DOUBLE\" default=\"0\" value=\"10\"><PhaseSourceStatic /></ParamRange></Params></RenderPass></RenderPass><ChoosableMixer name=\"Blend\"><RenderPass type=\"Alpha\" baseType=\"Mixer\" /></ChoosableMixer></VideoTrack></Layer>\n"
               "<Deck><Params><Param name=\"Name\" value=\"Opener\" /></Params>\n"
               "<Clip layerIndex=\"0\" columnIndex=\"0\"><VideoTrack><PrimarySource><VideoSource type=\"VideoFormatReaderSource\" fileName=\"C:\\Elsewhere\\Red Square.png\" /></PrimarySource></VideoTrack></Clip>\n"
               "<Clip layerIndex=\"1\" columnIndex=\"1\"><VideoTrack><PrimarySource><VideoSource type=\"VideoFormatReaderSource\" fileName=\"C:\\Elsewhere\\gone.mp4\" /></PrimarySource></VideoTrack></Clip>\n"
               "<Clip layerIndex=\"1\" columnIndex=\"2\"><VideoTrack><PrimarySource><VideoSource type=\"GeneratorVideoSource\" /></PrimarySource></VideoTrack></Clip>\n"
               "</Deck></Composition>\n";
        avc.close();
        queueDroppedFiles({pathToUtf8(*resoDir / "demo.avc")});
    }, 400, [this]() { return resoPort_.checked; }, [this, record]() {
        const resoport::Report& r = resoPort_.preview;
        record("dropping an .avc file opens ResoPort and checks it", resoPort_.open && resoPort_.checked && resoPort_.check.document.name == "Demo Import", resoPort_.message);
        saveShot("resoport-check");
        record("ResoPort finds the media next to the file and reports what is missing", r.clipsImported == 1 && r.clipsMissing == 1 && r.clipsGenerator == 1 && r.missing.size() == 1 && r.missing[0] == "gone.mp4", std::to_string(r.clipsImported) + " found, " + std::to_string(r.clipsMissing) + " missing, " + std::to_string(r.clipsGenerator) + " generators");
    });
    add([this]() {
        startResoPortImport();
    }, 600, [this]() { return !resoPort_.importJob.valid() && resoPort_.messageGood; }, [this, record, resoDir]() {
        saveShot("resoport-imported");
        const Composition& comp = engine_.comp;
        const int clip = clipIndexByName(imageClipName("Red Square"));
        const bool placed = clip >= 0 && comp.layers[0].cells[0] == clip;
        const int goneIndex = comp.layers[1].cells[1];
        const bool keptMissing = goneIndex >= 0 && clipLibrary()[static_cast<size_t>(goneIndex)].missing && clipLibrary()[static_cast<size_t>(goneIndex)].name == videoClipName("gone");
        record("importing a Resolume composition builds the composition", comp.name == "Demo Import" && placed && comp.deckNames[0] == "Opener", comp.name + ", clip " + std::to_string(clip));
        record("a clip whose file was not found stays in its cell as a missing clip with the recorded name", keptMissing, "cell " + std::to_string(goneIndex));
        record("a successful import says so and lists no problems", resoPort_.messageGood && resoPort_.failures.empty() && resoPort_.hasImported, resoPort_.message);
        const resoport::FieldCounts& fieldCounts = resoPort_.preview.fieldCounts;
        record("with approximate values off no Resolume transform value reaches the composition and the dialog counts what was left out", transformIsDefault(comp.layers[0].transform) && transformIsDefault(comp.layers[1].transform) && fieldCounts.applied == 0 && fieldCounts.switchedOff == 2 && fieldCounts.unsupportedTransform == 1, "applied " + std::to_string(fieldCounts.applied) + ", switched off " + std::to_string(fieldCounts.switchedOff) + ", unsupported " + std::to_string(fieldCounts.unsupportedTransform));
        record("the Resolume layer blend modes and opacity are taken over", comp.layers[0].blend == BlendAdd && std::fabs(comp.layers[0].opacity - 0.5f) < 0.001f && comp.layers[1].blend == BlendNormal && comp.resolution == resolutionIndexFor(1280, 720), "blend " + std::to_string(comp.layers[0].blend) + ", opacity " + std::to_string(comp.layers[0].opacity));
        std::error_code ec;
        record("the media file was copied into the library", fs::exists(pathFromUtf8(mediaDirectory()) / "Red Square.png", ec), mediaDirectory());
    });
    add([]() {}, 400, [this]() { return !resoPort_.reportJob.valid() && !resoPort_.reportMessage.empty(); }, [this, record]() {
        std::string backupName;
        for (const std::string& name : listUserPresets()) {
            if (resoport::isBackupPresetName(name)) {
                backupName = name;
            }
        }
        record("ResoPort saves the open composition as a backup preset before it replaces it", !backupName.empty(), backupName);
        std::error_code ec;
        std::string reportText;
        const fs::path folder = fs::path(userDataDir()) / "resoport-reports";
        fs::path newest;
        for (const auto& entry : fs::directory_iterator(folder, ec)) {
            if (entry.path().extension() == ".txt" && (newest.empty() || entry.path().filename().string() > newest.filename().string())) {
                newest = entry.path();
            }
        }
        if (!newest.empty()) {
            std::ifstream in(newest, std::ios::binary);
            reportText.assign((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        }
        record("ResoPort writes a report with every cell and what was not taken over", resoPort_.reportGood && reportText.find("What was taken over and what was not") != std::string::npos && reportText.find("gone.mp4") != std::string::npos && reportText.find("generator, not imported") != std::string::npos, resoPort_.reportMessage);
        saveShot("resoport-report");
    });
    add([]() {}, 40);
    add([this]() {
        undoEdit();
    }, 6, nullptr, [this, record]() {
        const Composition& comp = engine_.comp;
        const int clip = clipIndexByName(imageClipName("Red Square"));
        record("one undo after a ResoPort import brings back the clips, layers and deck names that were open before", clip >= 0 && comp.layers[0].cells[0] != clip && comp.layers[0].blend != BlendAdd && comp.deckNames[0] != "Opener", "cell " + std::to_string(comp.layers[0].cells[0]) + ", deck name " + comp.deckNames[0]);
    });
    add([this]() {
        redoEdit();
    }, 6, nullptr, [this, record]() {
        const Composition& comp = engine_.comp;
        const int clip = clipIndexByName(imageClipName("Red Square"));
        record("redo brings the imported Resolume composition back", clip >= 0 && comp.layers[0].cells[0] == clip && comp.layers[0].blend == BlendAdd && comp.deckNames[0] == "Opener", "cell " + std::to_string(comp.layers[0].cells[0]));
    });
    add([this]() {
        engine_.comp.name = "Before the second import";
        engine_.setResolutionIndex(resolutionIndexFor(1920, 1080));
        resoPort_.approximate = true;
        resoPort_.mode = static_cast<int>(ResoPortMode::Replace);
        rebuildResoPortPreview();
        resoPort_.message.clear();
        resoPort_.hasImported = false;
        startResoPortImport();
    }, 600, [this]() { return !resoPort_.importJob.valid() && resoPort_.hasImported; }, [this, record]() {
        const Composition& comp = engine_.comp;
        const resoport::FieldCounts& fieldCounts = resoPort_.preview.fieldCounts;
        saveShot("resoport-approximate");
        record("with approximate values on the Position X of a Resolume layer reaches the composition as a share of the picture width", std::fabs(comp.layers[0].transform.x - 0.1f) < 0.0001f && fieldCounts.applied == 1, "x " + std::to_string(comp.layers[0].transform.x) + ", applied " + std::to_string(fieldCounts.applied));
        record("a transform that also sets Position Y is held back and reported", transformIsDefault(comp.layers[1].transform) && fieldCounts.heldBack == 1 && fieldCounts.unsupportedTransform == 1, "held back " + std::to_string(fieldCounts.heldBack));
        record("the import changed the name and the picture size, and keeps a restore point", comp.name == "Demo Import" && comp.resolution == resolutionIndexFor(1280, 720) && resoPort_.restorePoint != nullptr, comp.name + ", size " + std::to_string(comp.resolution));
    });
    add([this]() {
        restoreResoPort();
    }, 6, nullptr, [this, record]() {
        const Composition& comp = engine_.comp;
        record("restoring the composition from before the import brings back its name, its picture size and its transform", comp.name == "Before the second import" && comp.resolution == resolutionIndexFor(1920, 1080) && transformIsDefault(comp.layers[0].transform) && resoPort_.restorePoint == nullptr && resoPort_.messageGood, comp.name + ", size " + std::to_string(comp.resolution) + ", " + resoPort_.message);
    });
    add([this]() {
        undoEdit();
    }, 6, nullptr, [this, record]() {
        const Composition& comp = engine_.comp;
        record("undoing the restore brings the import back with its name and picture size", comp.name == "Demo Import" && comp.resolution == resolutionIndexFor(1280, 720) && std::fabs(comp.layers[0].transform.x - 0.1f) < 0.0001f, comp.name + ", size " + std::to_string(comp.resolution));
    });
    add([this]() {
        undoEdit();
    }, 6, nullptr, [this, record]() {
        const Composition& comp = engine_.comp;
        record("a second undo brings back the name and the picture size that were open before the import, not only the clips", comp.name == "Before the second import" && comp.resolution == resolutionIndexFor(1920, 1080) && transformIsDefault(comp.layers[0].transform) && comp.deckNames[0] == "Opener", comp.name + ", size " + std::to_string(comp.resolution));
        resoPort_.approximate = false;
        resoPort_.hasImported = false;
    });
    add([this]() {
        const std::string folderBefore = resoPort_.folder;
        std::snprintf(resoPort_.folder, sizeof(resoPort_.folder), "%s", "/somewhere/else");
        resoPort_.message.clear();
        startResoPortImport();
        const bool refused = !resoPort_.importJob.valid() && !resoPort_.message.empty() && !resoPort_.messageGood;
        std::snprintf(resoPort_.folder, sizeof(resoPort_.folder), "%s", folderBefore.c_str());
        resoPort_.message = refused ? "refused" : "started";
    }, 4, nullptr, [this, record]() {
        record("changing the media folder after the check stops the import until the file is checked again", resoPort_.message == "refused", resoPort_.message);
    });
    add([this]() {
        resoPort_.mode = static_cast<int>(ResoPortMode::Merge);
        rebuildResoPortPreview();
        resoPort_.message.clear();
        startResoPortImport();
    }, 600, [this]() { return !resoPort_.importJob.valid() && !resoPort_.message.empty(); }, [this, record]() {
        const Composition& comp = engine_.comp;
        const int clip = clipIndexByName(imageClipName("Red Square"));
        record("adding the decks of a Resolume composition puts them into the next free deck and keeps the open one", comp.deckUsed[0] && comp.deckUsed[1] && comp.deckNames[0] == "Opener" && comp.deckNames[1] == "Opener" && clip >= 0 && comp.decks[1].layers[0].cells[0] == clip, comp.deckNames[1]);
    });
    add([this]() {
        resoPort_.mode = static_cast<int>(ResoPortMode::NewPreset);
        std::snprintf(resoPort_.presetName, sizeof(resoPort_.presetName), "%s", "Interface ResoPort Preset");
        rebuildResoPortPreview();
        resoPort_.message.clear();
        startResoPortImport();
    }, 600, [this]() { return !resoPort_.importJob.valid() && !resoPort_.message.empty(); }, [this, record]() {
        bool listed = false;
        for (const std::string& name : listUserPresets()) {
            listed = listed || name == "Interface ResoPort Preset";
        }
        record("saving a Resolume composition as a new preset leaves the open composition untouched", listed && engine_.comp.deckUsed[1] && resoPort_.messageGood, resoPort_.message);
    });
    add([this, resoDir]() {
        resoPort_.open = false;
        resoPort_.mode = static_cast<int>(ResoPortMode::Replace);
        std::error_code cleanEc;
        deleteUserPreset("Interface ResoPort Preset");
        for (const std::string& name : listUserPresets()) {
            if (resoport::isBackupPresetName(name)) {
                deleteUserPreset(name);
            }
        }
        fs::remove_all(fs::path(userDataDir()) / "resoport-reports", cleanEc);
        loadComposition(Composition{}, std::string());
        std::error_code ec;
        fs::remove_all(*resoDir, ec);
        fs::remove(pathFromUtf8(mediaDirectory()) / "Red Square.png", ec);
    }, 6);
    const size_t resoportEnd = t.steps.size();

    const auto hidden = std::make_shared<std::array<double, 2>>();
    add([this, hidden]() {
        (*hidden)[0] = static_cast<double>(engine_.frameCounter());
        (*hidden)[1] = engine_.time();
        for (int i = 0; i < 30; ++i) {
            frame(1.0 / 60.0, false);
        }
    }, 3, nullptr, [this, hidden, record]() {
        const double frames = static_cast<double>(engine_.frameCounter()) - (*hidden)[0];
        const double seconds = engine_.time() - (*hidden)[1];
        record("the engine keeps rendering while no interface is drawn", frames >= 30.0, std::to_string(static_cast<int>(frames)) + " frames");
        record("the show clock keeps running while no interface is drawn", seconds > 0.4, std::to_string(seconds) + " s");
    });
    struct PopupSample {
        float left = 0.0f;
        float right = 0.0f;
        float top = 0.0f;
        float bottom = 0.0f;
        bool ownWindow = false;
    };
    const auto popupSamples = std::make_shared<std::vector<PopupSample>>();
    const auto sampleEffectPopup = [popupSamples]() {
        const ImGuiWindow* popup = ImGui::FindWindowByName("##Combo_00");
        if (popup && popup->Active && !popup->Hidden) {
            popupSamples->push_back({popup->Pos.x, popup->Pos.x + popup->Size.x, popup->Pos.y, popup->Pos.y + popup->Size.y, popup->ViewportOwned});
        }
        return false;
    };
    const auto checkEffectList = [this, &add, &shot, record, popupSamples, sampleEffectPopup](const std::string& label) {
        add([this]() {
            effectComboProbe_ = {};
            ImGuiWindow* master = ImGui::FindWindowByName("###master");
            if (master) {
                ImGui::SetScrollY(master, master->ScrollMax.y);
            }
        }, 8);
        add([this]() {
            const EffectComboProbe& probe = effectComboProbe_;
            ImGui::GetIO().AddMousePosEvent(probe.x + probe.width * 0.5f, probe.y + probe.height * 0.5f);
        }, 4);
        add([]() { ImGui::GetIO().AddMouseButtonEvent(0, true); }, 3);
        add([popupSamples]() {
            ImGui::GetIO().AddMouseButtonEvent(0, false);
            popupSamples->clear();
        }, 20, sampleEffectPopup, [this, record, popupSamples, label]() {
            float left = 1.0e9f;
            float right = -1.0e9f;
            bool ownWindow = false;
            bool inside = true;
            const ImGuiViewport* main = ImGui::GetMainViewport();
            for (const PopupSample& sample : *popupSamples) {
                left = std::min(left, sample.right);
                right = std::max(right, sample.right);
                ownWindow = ownWindow || sample.ownWindow;
                inside = inside && sample.left >= main->Pos.x - 0.5f && sample.top >= main->Pos.y - 0.5f && sample.right <= main->Pos.x + main->Size.x + 0.5f && sample.bottom <= main->Pos.y + main->Size.y + 0.5f;
            }
            const PopupSample first = popupSamples->empty() ? PopupSample() : popupSamples->front();
            const std::string detail = std::to_string(popupSamples->size()) + " frames, first " + std::to_string(static_cast<int>(first.left)) + "," + std::to_string(static_cast<int>(first.top)) + " to " + std::to_string(static_cast<int>(first.right)) + "," + std::to_string(static_cast<int>(first.bottom)) + ", window " + std::to_string(static_cast<int>(main->Size.x)) + "x" + std::to_string(static_cast<int>(main->Size.y));
            record("the effect list opens at least six frames in a row" + label, popupSamples->size() >= 6, detail);
            record("the effect list keeps its right edge from the first visible frame" + label, popupSamples->size() >= 6 && right - left < 0.6f, "right edge between " + std::to_string(left) + " and " + std::to_string(right));
            record("the effect list never becomes a window of its own" + label, !popupSamples->empty() && !ownWindow, detail);
            record("the effect list stays inside the main window" + label, !popupSamples->empty() && inside, detail);
        });
        shot("effect-list-open" + std::string(label == " at double size" ? "-200" : "-100"));
        add([popupSamples]() {
            popupSamples->clear();
            ImGui::GetIO().AddInputCharactersUTF8("blu");
        }, 12, sampleEffectPopup, [record, popupSamples, label]() {
            float left = 1.0e9f;
            float right = -1.0e9f;
            bool ownWindow = false;
            const ImGuiViewport* main = ImGui::GetMainViewport();
            bool inside = true;
            for (const PopupSample& sample : *popupSamples) {
                left = std::min(left, sample.right);
                right = std::max(right, sample.right);
                ownWindow = ownWindow || sample.ownWindow;
                inside = inside && sample.left >= main->Pos.x - 0.5f && sample.top >= main->Pos.y - 0.5f && sample.right <= main->Pos.x + main->Size.x + 0.5f && sample.bottom <= main->Pos.y + main->Size.y + 0.5f;
            }
            record("typing in the search of the effect list keeps its right edge and keeps it inside the window" + label, popupSamples->size() >= 6 && right - left < 0.6f && !ownWindow && inside, std::to_string(popupSamples->size()) + " frames, right edge between " + std::to_string(left) + " and " + std::to_string(right));
        });
        add([]() {
            if (ImGui::GetCurrentContext()->OpenPopupStack.Size > 0) {
                ImGui::ClosePopupToLevel(0, false);
            }
            ImGuiWindow* master = ImGui::FindWindowByName("###master");
            if (master) {
                ImGui::SetScrollY(master, 0.0f);
            }
        }, 4, nullptr, [record, label]() {
            const ImGuiWindow* popup = ImGui::FindWindowByName("##Combo_00");
            record("the effect list is closed again after the check" + label, !popup || !popup->Active, popup && popup->Active ? "open" : "closed");
        });
    };
    resizeTo(1600, 900);
    add([this]() {
        settings_.uiScale = 1.0f;
        uiScaleEdit_ = 1.0f;
        resetWindowLayout();
    }, 10);
    checkEffectList(" at the normal size");
    add([this]() {
        settings_.uiScale = 2.0f;
        uiScaleEdit_ = 2.0f;
        resetWindowLayout();
    }, 10);
    checkEffectList(" at double size");
    add([this]() {
        settings_.uiScale = 1.0f;
        uiScaleEdit_ = 1.0f;
        resetWindowLayout();
    }, 10);
    const auto deckSnapshot = std::make_shared<std::array<bool, kDeckCount>>();
    add([this, deckSnapshot]() {
        for (int d = 0; d < kDeckCount; ++d) {
            (*deckSnapshot)[static_cast<size_t>(d)] = engine_.comp.deckUsed[static_cast<size_t>(d)];
            engine_.comp.deckUsed[static_cast<size_t>(d)] = d < 9;
        }
        settings_.uiScale = 1.5f;
        uiScaleEdit_ = 1.5f;
        resetWindowLayout();
    }, 12, nullptr, [this, record]() {
        const DeckBarProbe probe = g_deckBarProbe;
        record("with nine decks at one and a half times the size the deck bar shows every deck as a tab and keeps the plus button", probe.tabs == 9 && !probe.compact && probe.plus && probe.narrowest >= ui::px(52.0f) - 0.6f, std::to_string(probe.tabs) + " tabs, " + std::string(probe.compact ? "compact" : "tabs") + ", " + std::string(probe.plus ? "plus" : "no plus") + ", narrowest " + std::to_string(probe.narrowest));
    });
    shot("deck-bar-nine-150");
    add([this]() {
        for (int d = 0; d < kDeckCount; ++d) {
            engine_.comp.deckUsed[static_cast<size_t>(d)] = d < 14;
        }
        settings_.uiScale = 2.0f;
        uiScaleEdit_ = 2.0f;
        resetWindowLayout();
    }, 12, nullptr, [this, record]() {
        const DeckBarProbe probe = g_deckBarProbe;
        record("with fourteen decks at double size the plus button is still there, in the tabs or beside the deck picker", probe.plus && (probe.compact || probe.tabs == 14), std::to_string(probe.tabs) + " tabs, " + std::string(probe.compact ? "compact" : "tabs") + ", " + std::string(probe.plus ? "plus" : "no plus"));
    });
    shot("deck-bar-fourteen-200");
    add([this]() {
        for (int d = 0; d < kDeckCount; ++d) {
            engine_.comp.deckUsed[static_cast<size_t>(d)] = d < 8;
        }
        settings_.uiScale = 2.0f;
        uiScaleEdit_ = 2.0f;
        resetWindowLayout();
    }, 12, nullptr, [record]() {
        const DeckBarProbe probe = g_deckBarProbe;
        record("with eight decks at double size every deck stays visible as its own button next to the plus button", probe.tabs == 8 && !probe.compact && probe.plus, std::to_string(probe.tabs) + " buttons, " + std::string(probe.numbered ? "numbers" : (probe.compact ? "compact" : "names")) + ", " + std::string(probe.plus ? "plus" : "no plus"));
    });
    shot("deck-bar-eight-200");
    resizeTo(900, 600);
    add([this]() {
        for (int d = 0; d < kDeckCount; ++d) {
            engine_.comp.deckUsed[static_cast<size_t>(d)] = d < 15;
        }
    }, 12, nullptr, [record]() {
        const DeckBarProbe probe = g_deckBarProbe;
        record("in a narrow window with fifteen decks the deck bar falls back to the deck picker and still offers the plus button", probe.compact && probe.plus, std::string(probe.compact ? "picker" : (probe.numbered ? "numbers" : "names")) + ", " + std::string(probe.plus ? "plus" : "no plus"));
    });
    shot("deck-bar-narrow-200");
    resizeTo(1600, 900);
    add([this]() {
        for (int d = 0; d < kDeckCount; ++d) {
            engine_.comp.deckUsed[static_cast<size_t>(d)] = d < 1;
        }
        settings_.uiScale = 2.0f;
        uiScaleEdit_ = 2.0f;
        resetWindowLayout();
    }, 12, nullptr, [record]() {
        const DeckBarProbe probe = g_deckBarProbe;
        record("with one deck at double size the deck bar still offers the plus button", probe.plus, std::to_string(probe.tabs) + " tabs, " + std::string(probe.compact ? "compact" : "tabs") + ", " + std::string(probe.plus ? "plus" : "no plus"));
    });
    shot("deck-bar-one-200");
    const struct GridCase {
        float scale;
        const char* label;
        const char* shotName;
    } gridCases[] = {
        {1.0f, " at the normal size", "deck-grid-100"},
        {1.25f, " at one and a quarter times the size", "deck-grid-125"},
        {1.5f, " at one and a half times the size", "deck-grid-150"},
        {2.0f, " at double size", "deck-grid-200"},
    };
    for (const GridCase& gridCase : gridCases) {
        const float gridScale = gridCase.scale;
        const std::string gridLabel = gridCase.label;
        add([this, gridScale]() {
            settings_.uiScale = gridScale;
            uiScaleEdit_ = gridScale;
            resetWindowLayout();
        }, 12, nullptr, [this, record, gridLabel]() {
            const DeckGridProbe probe = g_deckGridProbe;
            record("the clip tiles are 108 by 61 points times the interface size" + gridLabel, std::fabs(probe.cellW - std::round(108.0f * ui::scale())) < 0.6f && std::fabs(probe.cellH - std::round(61.0f * ui::scale())) < 0.6f, "tile " + std::to_string(probe.cellW) + " by " + std::to_string(probe.cellH));
            record("the name bar sits on the lower part of each clip picture" + gridLabel, probe.labelH >= ImGui::GetFontSize() && probe.labelH <= probe.cellH * 0.5f, "tile " + std::to_string(probe.cellH) + ", name bar " + std::to_string(probe.labelH));
            const float expectedFont = ImGui::GetStyle().FontSizeBase * ui::scale() * layerStrip_.scale;
            record("the text of the layer strip uses the interface size once" + gridLabel, std::fabs(probe.stripFont - expectedFont) < 0.6f && std::fabs(probe.compFont - expectedFont) < 0.6f, "strip font " + std::to_string(probe.stripFont) + ", comp font " + std::to_string(probe.compFont) + ", expected " + std::to_string(expectedFont));
            record("the rows of the layer strip are as tall as their text" + gridLabel, probe.stripRow >= probe.stripFont && probe.compRow >= probe.compFont, "rows " + std::to_string(probe.stripRow) + " and " + std::to_string(probe.compRow));
        });
        shot(gridCase.shotName);
    }
    add([this, deckSnapshot]() {
        for (int d = 0; d < kDeckCount; ++d) {
            engine_.comp.deckUsed[static_cast<size_t>(d)] = (*deckSnapshot)[static_cast<size_t>(d)];
        }
        settings_.uiScale = 1.0f;
        uiScaleEdit_ = 1.0f;
        resetWindowLayout();
    }, 10);
    add([this]() {
        std::error_code ec;
        fs::remove(fs::path(userDataDir()) / "workspaces" / "damaged.ini", ec);
        fs::remove(fs::path(userDataDir()) / "workspaces" / "uitest-one.ini", ec);
        workspacesStale_ = true;
        settings_.uiScale = 1.0f;
        settings_.uiAutoScale = false;
        saveSettings(settings_);
    }, 4);

    const size_t scaleAuditStart = t.steps.size();
    const auto layoutReport = std::make_shared<nlohmann::json>(nlohmann::json::object());
    const auto rectOf = [](const ImGuiWindow* window) {
        nlohmann::json rect = nlohmann::json::array();
        rect.push_back(static_cast<int>(std::lround(window->Pos.x)));
        rect.push_back(static_cast<int>(std::lround(window->Pos.y)));
        rect.push_back(static_cast<int>(std::lround(window->Size.x)));
        rect.push_back(static_cast<int>(std::lround(window->Size.y)));
        return rect;
    };
    const auto captureLayout = [rectOf, layoutReport](const std::string& key, const char* group, const char* name, const ImGuiWindow* window) {
        if (window != nullptr) {
            (*layoutReport)[key][group][name] = rectOf(window);
        }
    };
    const auto windowFits = [](const ImGuiWindow* window) {
        return window && window->Active && insideMainWindow(window, 2.0f) && window->Size.x >= 200.0f && window->Size.y >= 120.0f;
    };

    add(nullptr, 10);
    add([this]() {
        settings_.uiScale = 1.0f;
        uiScaleEdit_ = 1.0f;
        settings_.uiAutoScale = false;
        settings_.uiContrast = "standard";
        settings_.uiKeyboardNav = false;
        dpiOverride_ = 0.0f;
        settingsOpen_ = false;
        manualOpen_ = false;
        needsLayout_ = true;
    }, 8);
    resizeTo(1600, 900);
    add(nullptr, 8);
    if (idaudit::compiledIn()) {
        add(nullptr, 1, nullptr, [record]() {
            record("the ID audit is active while the interface test runs", idaudit::active() && idaudit::itemsSeen() > 100, std::to_string(idaudit::itemsSeen()) + " items in " + std::to_string(idaudit::framesSeen()) + " frames so far");
        });
    }
    for (int page = 0; page < SettingsPageCount; ++page) {
        add([this, page]() { openSettings(page); }, 6);
    }
    add([this]() { settingsOpen_ = false; }, 3);
    for (int kind = 0; kind < kLibraryKindCount; ++kind) {
        add([this, kind]() {
            libraryMode_ = 0;
            libraryKind_ = kind;
        }, 3);
    }
    for (int mode = 1; mode <= 2; ++mode) {
        add([this, mode]() { libraryMode_ = mode; }, 3);
    }
    add([this]() {
        libraryMode_ = 0;
        libraryKind_ = 0;
    }, 3);
    for (int layer = 0; layer < kLayerCount; ++layer) {
        add([this, layer]() { selectedLayer_ = layer; }, 2);
    }
    add([this]() { selectedLayer_ = 0; }, 2);
    for (size_t i = 0; i < kPanelCount; ++i) {
        add([i]() { ImGui::SetWindowFocus(kPanels[i]); }, 3);
    }
    for (int tab = 0; tab < 3; ++tab) {
        add([this, tab]() { openCommunityPackages(tab); }, 5);
    }
    add([this]() { packDialog_.open = false; }, 2);
    for (int tab = 0; tab < 2; ++tab) {
        add([this, tab]() { openShowPackages(tab); }, 5);
    }
    add([this]() { showDialog_.open = false; }, 2);
    for (int tab = 0; tab < 2; ++tab) {
        add([this, tab]() { openGeneratorStudio(tab, std::string()); }, 5);
    }
    add([this]() { generatorDialog_.open = false; }, 2);
    for (int target = 0; target <= 1; ++target) {
        add([this, target]() { openChainLibrary(target); }, 5);
    }
    add([this]() { chainDialog_.open = false; }, 2);
    add([this]() { openManual(std::string()); }, 6);
    add([this]() { manualOpen_ = false; }, 2);
    add([this]() { openCreator(); }, 8);
    add([this]() { creatorOpen_ = false; }, 2);
    add([this]() { openResoPort(std::string()); }, 6);
    add([this]() { resoPort_.open = false; }, 2);
    add([this]() {
        tabFocusFrames_ = 3;
        openWelcome(true);
    }, 10, nullptr, [this, record]() {
        record("the welcome window stays open on the first start, while the tabs get their places", welcomeOpen_ && ImGui::GetTopMostPopupModal() != nullptr, "");
    });
    add([this]() {
        if (ImGui::GetCurrentContext()->OpenPopupStack.Size > 0) {
            ImGui::ClosePopupToLevel(0, false);
        }
        welcomeOpen_ = false;
    }, 4);
    add([this]() { openWelcome(false); }, 8);
    add([this]() {
        if (ImGui::GetCurrentContext()->OpenPopupStack.Size > 0) {
            ImGui::ClosePopupToLevel(0, false);
        }
        welcomeOpen_ = false;
    }, 4);
    if (idaudit::compiledIn()) {
        add(nullptr, 1, nullptr, [record]() {
            record("no two items in one window share an ID across the settings pages, the library, the deck and the dialogs", idaudit::duplicates().empty(), idaudit::duplicates().empty() ? std::to_string(idaudit::itemsSeen()) + " items in " + std::to_string(idaudit::framesSeen()) + " frames, none repeated" : idaudit::summary(6));
        });
    }

    struct Wide {
        int width;
        int height;
        float scale;
    };
    const Wide matrix[] = {
        {1024, 600, 1.0f}, {1280, 720, 1.0f}, {1280, 720, 2.0f},
        {1600, 900, 1.0f}, {1600, 900, 1.5f},
        {1920, 1080, 1.0f}, {1920, 1080, 2.0f},
        {2560, 1080, 1.0f}, {2560, 1080, 1.5f}, {2560, 1080, 2.0f},
        {3440, 1440, 1.0f}, {3440, 1440, 1.5f}, {3440, 1440, 2.0f},
    };
    for (const Wide& entry : matrix) {
        char keyText[48];
        std::snprintf(keyText, sizeof(keyText), "%dx%d@%.2f", entry.width, entry.height, entry.scale);
        const std::string key = keyText;
        const std::string label = std::to_string(entry.width) + "x" + std::to_string(entry.height) + " at " + std::to_string(static_cast<int>(entry.scale * 100.0f)) + " percent";
        resizeTo(entry.width, entry.height);
        add([this, entry]() {
            settings_.uiScale = entry.scale;
            uiScaleEdit_ = entry.scale;
            resetWindowLayout();
        }, 8, nullptr, [key, label, record, captureLayout]() {
            std::string detail;
            const bool usable = allPanelsUsable(detail);
            record("the default layout is usable at " + label, usable, detail);
            for (size_t i = 0; i < kPanelCount; ++i) {
                captureLayout(key, "panels", kPanels[i] + 3, panel(i));
            }
        });
        add([this]() { openSettings(SettingsAppearance); }, 8, nullptr, [key, label, record, captureLayout, windowFits]() {
            const ImGuiWindow* window = ImGui::FindWindowByName("###settingsWindow");
            record("the Settings window fits at " + label, windowFits(window), describe(window));
            captureLayout(key, "windows", "settings", window);
        });
        add([this]() {
            settingsOpen_ = false;
            openCommunityPackages(0);
        }, 8, nullptr, [key, label, record, captureLayout, windowFits]() {
            const ImGuiWindow* window = ImGui::FindWindowByName("###communityPackagesWindow");
            record("the Community packages window fits at " + label, windowFits(window), describe(window));
            captureLayout(key, "windows", "packs", window);
        });
        add([this]() {
            packDialog_.open = false;
            openShowPackages(0);
        }, 8, nullptr, [key, label, record, captureLayout, windowFits]() {
            const ImGuiWindow* window = ImGui::FindWindowByName("###showPackageWindow");
            record("the Show package window fits at " + label, windowFits(window), describe(window));
            captureLayout(key, "windows", "show", window);
        });
        add([this]() {
            showDialog_.open = false;
            openSettings(SettingsOutput);
        }, 8, nullptr, [key, label, record, captureLayout, windowFits]() {
            const ImGuiWindow* window = ImGui::FindWindowByName("###settingsWindow");
            record("the Settings window shows the Output page inside the window at " + label, windowFits(window), describe(window));
            captureLayout(key, "windows", "settings-output", window);
        });
        add([this]() { settingsOpen_ = false; }, 3);
    }
    add([this]() {
        settings_.uiScale = 1.0f;
        uiScaleEdit_ = 1.0f;
        settingsOpen_ = false;
        packDialog_.open = false;
        showDialog_.open = false;
        resetWindowLayout();
    }, 6);
    resizeTo(1600, 900);
    add(nullptr, 6, nullptr, [layoutReport, record]() {
        const char* outPath = std::getenv("NYREXVJ_UITEST_LAYOUT_OUT");
        if (outPath != nullptr && *outPath != '\0') {
            writeText(outPath, layoutReport->dump(1) + "\n");
        }
        const char* basePath = std::getenv("NYREXVJ_UITEST_LAYOUT_BASELINE");
        if (basePath == nullptr || *basePath == '\0') {
            return;
        }
        const nlohmann::json baseline = nlohmann::json::parse(readText(basePath), nullptr, false);
        if (baseline.is_discarded() || !baseline.is_object() || baseline.empty()) {
            record("the stored layout baseline can be read", false, basePath);
            return;
        }
        int compared = 0;
        std::string problems;
        for (const auto& sizeEntry : baseline.items()) {
            const auto current = layoutReport->find(sizeEntry.key());
            if (current == layoutReport->end()) {
                problems += sizeEntry.key() + " missing; ";
                continue;
            }
            for (const auto& group : sizeEntry.value().items()) {
                for (const auto& item : group.value().items()) {
                    const auto now = (*current).find(group.key());
                    const bool have = now != (*current).end() && now->contains(item.key());
                    if (!have) {
                        problems += sizeEntry.key() + " " + item.key() + " missing; ";
                        continue;
                    }
                    const nlohmann::json& wanted = item.value();
                    const nlohmann::json& got = (*now)[item.key()];
                    const double tolerance = std::max(8.0, 0.02 * std::max(wanted[2].get<double>(), wanted[3].get<double>()));
                    bool same = true;
                    for (int k = 0; k < 4; ++k) {
                        same = same && std::fabs(wanted[static_cast<size_t>(k)].get<double>() - got[static_cast<size_t>(k)].get<double>()) <= tolerance;
                    }
                    ++compared;
                    if (!same) {
                        problems += sizeEntry.key() + " " + item.key() + " " + wanted.dump() + " against " + got.dump() + "; ";
                    }
                }
            }
        }
        record("the window layout matches the stored baseline within 8 pixels or 2 percent", problems.empty() && compared > 0, problems.empty() ? std::to_string(compared) + " window rectangles compared" : problems);
    });
    const size_t editorKeysStart = t.steps.size();
    {
        const auto editorNodes = std::make_shared<size_t>(0);
        add([this]() {
            shortcuts_.resetAll();
            shortcutMessage_.clear();
            shortcutCapture_ = -1;
            openSettings(SettingsShortcuts);
        }, 8);
        add([this]() { shortcutCapture_ = static_cast<int>(sc::Action::NodeZoomReset); }, 3);
        press(ImGuiKey_J, false, false);
        add(nullptr, 4, nullptr, [this, record]() {
            const sc::Binding& binding = shortcuts_.get(sc::Action::NodeZoomReset);
            record("capturing a key for a node editor action in the Shortcuts page sets it", binding.key == "J" && !binding.ctrl && !binding.shift && !binding.alt && shortcutCapture_ == -1, sc::format(binding));
            const std::string file = readText(fs::path(shortcutsPath_));
            record("the editor key is saved in shortcuts.json with the global keys and format version 1", file.find("\"node.zoomreset\": \"J\"") != std::string::npos && file.find("\"blackout\": \"B\"") != std::string::npos && file.find("\"version\": 1") != std::string::npos, std::to_string(file.size()) + " bytes");
        });
        add([this]() { shortcutCapture_ = static_cast<int>(sc::Action::NodeCopy); }, 3);
        press(ImGuiKey_X, true, false);
        add(nullptr, 4, nullptr, [this, record]() {
            const sc::Binding& binding = shortcuts_.get(sc::Action::NodeCopy);
            const bool named = shortcutMessage_.find(tr("Node effect editor")) != std::string::npos && shortcutMessage_.find(tr("Cut")) != std::string::npos;
            record("a key that another action of the same editor uses is refused and the message names the editor and the action", binding.key == "C" && binding.ctrl && named, shortcutMessage_);
        });
        shot("settings-shortcuts-editor-group");
        add([this]() { shortcutCapture_ = static_cast<int>(sc::Action::Blackout); }, 3);
        press(ImGuiKey_D, true, false);
        add(nullptr, 4, nullptr, [this, record]() {
            const sc::Binding& binding = shortcuts_.get(sc::Action::Blackout);
            record("a global action cannot take a key combination that an editor uses", binding.key == "B" && !binding.ctrl && shortcutMessage_.find(tr("Node effect editor")) != std::string::npos, shortcutMessage_);
        });
        add([this]() { shortcutCapture_ = static_cast<int>(sc::Action::Blackout); }, 3);
        press(ImGuiKey_End, false, false);
        add(nullptr, 4, nullptr, [this, record]() {
            const sc::Binding& binding = shortcuts_.get(sc::Action::Blackout);
            record("a single key can belong to the main window and to an editor, because it only works in one of them at a time", binding.key == "End" && !binding.ctrl && shortcutMessage_.empty(), shortcutMessage_.empty() ? sc::format(binding) : shortcutMessage_);
        });
        add([this]() {
            shortcuts_.resetAll();
            saveShortcuts();
            settingsOpen_ = false;
            shortcutCapture_ = -1;
            shortcutMessage_.clear();
            openNodeEditorNew();
        }, 20, [this]() { return nodes_ && nodes_->canvasSize.x > 50.0f && nodes_->hasGraph; });
        add([this, editorNodes]() {
            const int id = nodes_->graph.addNode("saturation", 300.0f, 200.0f);
            nodes_->picked = {id};
            nodes_->selected = id;
            *editorNodes = nodes_->graph.nodes.size();
            ImGui::SetWindowFocus("###nodeeditor");
        }, 4);
        press(ImGuiKey_Delete, false, false);
        add(nullptr, 3, nullptr, [this, record, editorNodes]() {
            record("with the default keys Delete removes the selected node in the node editor", nodes_->graph.nodes.size() + 1 == *editorNodes, std::to_string(nodes_->graph.nodes.size()) + " nodes, " + std::to_string(*editorNodes) + " before");
        });
        add([this, editorNodes]() {
            const int id = nodes_->graph.addNode("saturation", 300.0f, 200.0f);
            nodes_->picked = {id};
            nodes_->selected = id;
            *editorNodes = nodes_->graph.nodes.size();
            shortcuts_.set(sc::Action::NodeDelete, sc::Binding{"K", false, false, false});
            shortcuts_.set(sc::Action::NodeDeleteAlt, sc::Binding());
        }, 3);
        press(ImGuiKey_Delete, false, false);
        press(ImGuiKey_Backspace, false, false);
        add(nullptr, 3, nullptr, [this, record, editorNodes]() {
            record("after moving the delete key of the node editor the old keys Delete and Backspace do nothing there", nodes_->graph.nodes.size() == *editorNodes, std::to_string(nodes_->graph.nodes.size()) + " nodes, " + std::to_string(*editorNodes) + " before");
        });
        press(ImGuiKey_K, false, false);
        add(nullptr, 3, nullptr, [this, record, editorNodes]() {
            record("the new key removes the selected node in the node editor", nodes_->graph.nodes.size() + 1 == *editorNodes, std::to_string(nodes_->graph.nodes.size()) + " nodes, " + std::to_string(*editorNodes) + " before");
        });
        add([this]() {
            shortcuts_.resetAll();
            saveShortcuts();
            nodesOpen_ = false;
            const fs::path graphs = fs::path(userDataDir()) / "nodes";
            std::error_code ec;
            fs::remove(graphs / "New effect.nyxfx", ec);
        }, 4);
    }
    const size_t round4Start = t.steps.size();
    tidyUp();
    struct Round4Window {
        const char* id;
        bool App::*open;
        const char* name;
    };
    const Round4Window round4Windows[] = {
        {"###bigTimecodeWindow", &App::bigTimecodeOpen_, "timecode"},
        {"###levelMeterWindow", &App::levelMeterOpen_, "level-meter"},
        {"###undoStepsWindow", &App::undoStepsOpen_, "undo-steps"},
        {"###preShowWindow", &App::preShowOpen_, "pre-show-check"},
        {"###findInDecksWindow", &App::findInDecksOpen_, "find-in-decks"},
        {"###showScheduleWindow", &App::scheduleOpen_, "show-schedule"},
        {"###scopesWindow", &App::scopesOpen_, "scopes"},
        {"###multiviewWindow", &App::multiviewOpen_, "multiview"},
        {"###qrWindow", &App::qrOpen_, "qr-code"},
        {"###liveDrawWindow", &App::liveDrawOpen_, "draw-on-output"},
        {"###sharedPlayhead", &App::sharedPlayheadOpen_, "shared-playhead"},
    };
    for (const Round4Window& entry : round4Windows) {
        add([this, entry]() { this->*entry.open = true; }, 12, nullptr, [entry, record]() {
            const ImGuiWindow* window = ImGui::FindWindowByName(entry.id);
            const ImVec2 display = ImGui::GetIO().DisplaySize;
            const bool shown = window && window->Active && window->Size.x > 60.0f && window->Size.y > 40.0f;
            const bool inside = window && window->Pos.x < display.x - 20.0f && window->Pos.y < display.y - 20.0f && window->Pos.x + window->Size.x > 20.0f && window->Pos.y + window->Size.y > 20.0f;
            record(std::string("the round 4 window ") + entry.name + " opens and lies on the screen", shown && inside, window ? describe(window) : "missing");
        });
        shot(std::string("round4-") + entry.name);
        if (std::string(entry.name) == "scopes") {
            add(nullptr, 12, nullptr, [this, record]() {
                float total = 0.0f;
                for (float v : scopes_.luma) {
                    total += v;
                }
                record("the scopes measure the program picture", scopes_.width > 0 && total > 0.0f && !scopes_.wave.empty(), "width " + std::to_string(scopes_.width) + ", histogram sum " + std::to_string(total));
            });
        }
        if (std::string(entry.name) == "qr-code") {
            add([this]() { std::snprintf(qrText_, sizeof(qrText_), "%s", "https://example.com/nyrexvj"); }, 6, nullptr, [this, record]() {
                record("the QR window shows a code for a typed link", qrTexture_ != 0 && qrShown_.rfind("https://example.com/nyrexvj", 0) == 0, qrShown_);
            });
            add([this]() { qrText_[0] = '\0'; }, 2);
        }
        if (std::string(entry.name) == "draw-on-output") {
            const auto from = std::make_shared<ImVec2>();
            add([this]() {
                drawStrokes_.clear();
                drawChanged_ = true;
                drawBaseDirty_ = true;
                drawWidth_ = 0.05f;
                drawFade_ = 0.0f;
                drawColor_[0] = drawColor_[1] = drawColor_[2] = 1.0f;
            }, 3);
            for (int step = 0; step <= 10; ++step) {
                add([step, from]() {
                    const ImGuiWindow* window = ImGui::FindWindowByName("###liveDrawWindow");
                    if (!window) {
                        return;
                    }
                    if (step == 0) {
                        *from = ImVec2(window->Pos.x + window->Size.x * 0.3f, window->Pos.y + window->Size.y * 0.65f);
                    }
                    ImGuiIO& io = ImGui::GetIO();
                    io.AddMousePosEvent(from->x + static_cast<float>(step) * window->Size.x * 0.04f, from->y);
                    if (step == 1) {
                        io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
                    }
                    if (step == 10) {
                        io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
                    }
                }, 2);
            }
            add(nullptr, 6, nullptr, [this, record]() {
                const size_t points = drawStrokes_.empty() ? 0 : drawStrokes_.back().points.size();
                record("dragging with the left mouse button on the canvas draws one line", drawStrokes_.size() == 1 && points >= 5 && !drawing_, std::to_string(drawStrokes_.size()) + " lines, " + std::to_string(points) + " points");
                bool white = false;
                std::string detail = "no line";
                const GLuint texture = engine_.outputTexture();
                if (!drawStrokes_.empty() && texture != 0 && engine_.width() > 0 && engine_.height() > 0) {
                    const DrawStroke& stroke = drawStrokes_.back();
                    const DrawPoint mid = stroke.points[stroke.points.size() / 2];
                    const int w = engine_.width();
                    const int h = engine_.height();
                    std::vector<unsigned char> pixels(static_cast<size_t>(w) * static_cast<size_t>(h) * 4u);
                    glBindTexture(GL_TEXTURE_2D, texture);
                    glPixelStorei(GL_PACK_ALIGNMENT, 1);
                    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
                    glBindTexture(GL_TEXTURE_2D, 0);
                    const int x = std::clamp(static_cast<int>(mid.x * static_cast<float>(w)), 0, w - 1);
                    const int y = std::clamp(static_cast<int>((1.0f - mid.y) * static_cast<float>(h)), 0, h - 1);
                    const unsigned char* p = &pixels[(static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)) * 4u];
                    white = p[0] > 240 && p[1] > 240 && p[2] > 240;
                    detail = "output pixel " + std::to_string(p[0]) + "," + std::to_string(p[1]) + "," + std::to_string(p[2]);
                }
                record("the line is drawn white into the output", white, detail);
            });
            shot("round4-draw-on-output-line");
            add([this]() {
                drawStrokes_.clear();
                drawChanged_ = true;
                drawBaseDirty_ = true;
            }, 4, nullptr, [this, record]() {
                record("clearing the drawing removes every line", drawStrokes_.empty(), "lines " + std::to_string(drawStrokes_.size()));
            });
        }
        add([this, entry]() { this->*entry.open = false; }, 4, nullptr, [entry, record]() {
            const ImGuiWindow* window = ImGui::FindWindowByName(entry.id);
            record(std::string("the round 4 window ") + entry.name + " closes", !window || !window->Active, "");
        });
    }
    add(nullptr, 2, nullptr, [this, record]() {
        record("closing the drawing window leaves no overlay texture behind", drawTexture_ == 0, "texture " + std::to_string(drawTexture_));
    });
    const size_t round4End = t.steps.size();
    const size_t round5Start = t.steps.size();
    tidyUp();
    add([this]() {
        settings_.laser = laser::Settings{};
        settings_.laser.source = laser::Source::Shape;
        settings_.laser.shape = laser::Shape::Star;
        laserOpen_ = true;
    }, 12, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###laserWindow");
        const bool shown = window && window->Active && window->Size.x > 60.0f && window->Size.y > 40.0f;
        record("the laser window opens", shown, window ? describe(window) : "missing");
        record("the laser preview draws a star", !laserPreview_.points.empty() && laser::litPoints(laserPreview_) > 20, std::to_string(laserPreview_.points.size()) + " points, " + std::to_string(laser::litPoints(laserPreview_)) + " lit");
        record("the laser is not armed when the window opens", !laserArmed_, "");
    });
    shot("round5-laser-shape");
    add([this]() { settings_.laser.source = laser::Source::Picture; }, 12, nullptr, [this, record]() {
        record("the laser preview fits the point budget for the output picture", laserPreview_.points.size() <= static_cast<size_t>(laser::framePointBudget(laser::sanitised(settings_.laser))) + 8, std::to_string(laserPreview_.points.size()));
    });
    shot("round5-laser-picture");
    add([this]() {
        laserOpen_ = false;
        settings_.laser = laser::Settings{};
    }, 4, nullptr, [this, record]() {
        record("closing the laser window releases the picture sampler", !laserArmed_, "");
    });
    auto fakeDeck = std::make_shared<UiFakeDeck>();
    add([this, fakeDeck]() {
        streamDeck_.setBackend([]() {
            HidInfo info;
            info.path = "ui-fake-deck";
            info.vendor = streamdeck::kVendor;
            info.product = 0x0080;
            info.serial = "UITEST";
            return std::vector<HidInfo>{info};
        }, [fakeDeck](const std::string&, std::string&) -> std::unique_ptr<HidTransport> { return std::make_unique<UiFakeDeckTransport>(fakeDeck); });
        settings_.streamDeck = StreamDeckSettings{};
        settings_.streamDeck.enabled = true;
        openSettings(SettingsControl);
    }, 30, nullptr, [this, record]() {
        record("a Stream Deck is found and opened", streamDeck_.connected() && streamDeckModel_ != nullptr, streamDeck_.deviceName());
        record("the Stream Deck gets a picture for every key", streamDeck_.imagesSent() >= 15, std::to_string(streamDeck_.imagesSent()) + " pictures");
        const ImGuiWindow* window = ImGui::FindWindowByName("###settingsWindow");
        record("the Control settings draw the Stream Deck section", window != nullptr && settingsOpen_ && !window->Hidden, "");
    });
    shot("round5-stream-deck-settings");
    add([this, fakeDeck]() {
        settings_.streamDeck.mode = StreamDeckMode::Buttons;
        settings_.streamDeck.keys = {{"Blackout", "master/blackout", 1.0f}};
        std::lock_guard<std::mutex> lock(fakeDeck->mutex);
        std::vector<std::uint8_t> report(4 + 15, 0);
        report[0] = 1;
        report[4] = 1;
        fakeDeck->input.push_back(report);
        report[4] = 0;
        fakeDeck->input.push_back(report);
    }, 20, nullptr, [this, record]() {
        record("a key of the Stream Deck fires its control", engine_.blackout, engine_.blackout ? "blackout on" : "blackout off");
    });
    add([this, fakeDeck]() {
        std::lock_guard<std::mutex> lock(fakeDeck->mutex);
        std::vector<std::uint8_t> report(4 + 15, 0);
        report[0] = 1;
        report[4] = 1;
        fakeDeck->input.push_back(report);
        report[4] = 0;
        fakeDeck->input.push_back(report);
    }, 20, nullptr, [this, record]() {
        record("a second press of the key switches the control back", !engine_.blackout, engine_.blackout ? "blackout on" : "blackout off");
    });
    add([this]() {
        settings_.streamDeck = StreamDeckSettings{};
        settingsOpen_ = false;
    }, 6, nullptr, [this, record]() {
        record("switching the Stream Deck off closes it", !streamDeck_.connected(), "");
    });
    add([this]() {
        streamDeck_.setBackend([]() { return hidEnumerate(streamdeck::kVendor); }, [](const std::string& path, std::string& error) { return hidOpen(path, error); });
        settings_.clipAudioOutputs[0].channel = 3;
        clipAudioOpen_ = true;
    }, 12, nullptr, [record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###clipAudioWindow");
        record("the Clip sound window draws the extra sound outputs", window != nullptr && window->Active, window ? describe(window) : "missing");
    });
    shot("round5-clip-sound");
    add([this]() {
        settings_.clipAudioOutputs[0] = ExtraAudioOutputConfig{};
        clipAudioOpen_ = false;
    }, 4);
    const size_t round5End = t.steps.size();
    const size_t round6Start = t.steps.size();
    tidyUp();
    const auto clickAt = [&add](std::function<ImVec2()> where, bool shift, bool ctrl, bool alt, bool twice) {
        add([where, shift, ctrl, alt]() {
            ImGuiIO& io = ImGui::GetIO();
            const ImVec2 p = where();
            io.AddKeyEvent(ImGuiMod_Shift, shift);
            io.AddKeyEvent(ImGuiMod_Ctrl, ctrl);
            io.AddKeyEvent(ImGuiMod_Alt, alt);
            io.AddMousePosEvent(p.x, p.y);
        }, 2);
        add([]() {
            ImGui::GetIO().MouseDoubleClickTime = 0.0f;
            ImGui::GetIO().AddMouseButtonEvent(0, true);
        }, 2);
        add([]() { ImGui::GetIO().AddMouseButtonEvent(0, false); }, 2);
        if (twice) {
            add([]() {
                ImGui::GetIO().MouseDoubleClickTime = 8.0f;
                ImGui::GetIO().AddMouseButtonEvent(0, true);
            }, 1);
            add([]() { ImGui::GetIO().AddMouseButtonEvent(0, false); }, 2);
        }
        add([]() {
            ImGuiIO& io = ImGui::GetIO();
            io.MouseDoubleClickTime = 0.30f;
            io.AddKeyEvent(ImGuiMod_Shift, false);
            io.AddKeyEvent(ImGuiMod_Ctrl, false);
            io.AddKeyEvent(ImGuiMod_Alt, false);
        }, 2);
    };
    const auto dragFromTo = [&add](std::function<ImVec2()> from, std::function<ImVec2()> to, bool alt) {
        add([from, alt]() {
            ImGuiIO& io = ImGui::GetIO();
            io.AddKeyEvent(ImGuiMod_Alt, alt);
            const ImVec2 p = from();
            io.AddMousePosEvent(p.x, p.y);
        }, 2);
        add([]() {
            ImGui::GetIO().MouseDoubleClickTime = 0.0f;
            ImGui::GetIO().AddMouseButtonEvent(0, true);
        }, 2);
        for (int i = 1; i <= 6; ++i) {
            add([from, to, i]() {
                const ImVec2 a = from();
                const ImVec2 b = to();
                const float u = static_cast<float>(i) / 6.0f;
                ImGui::GetIO().AddMousePosEvent(a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u);
            }, 2);
        }
        add([]() { ImGui::GetIO().AddMouseButtonEvent(0, false); }, 2);
        add([]() {
            ImGui::GetIO().MouseDoubleClickTime = 0.30f;
            ImGui::GetIO().AddKeyEvent(ImGuiMod_Alt, false);
        }, 2);
    };
    const auto blockPoint = [this](size_t track, size_t block, float along) {
        return [this, track, block, along]() {
            const TimelineView& v = timelineView_;
            const ShowTimeline& tl = timeline_.timeline();
            if (track >= tl.tracks.size() || block >= tl.tracks[track].blocks.size()) {
                return ImVec2(0.0f, 0.0f);
            }
            const TimelineBlock& b = tl.tracks[track].blocks[block];
            const double at = b.start + b.length * along;
            return ImVec2(v.geoX0 + static_cast<float>((at - v.geoStart) * v.geoPps), v.geoTracksTop + (static_cast<float>(track) + 0.62f) * v.geoTrackHeight);
        };
    };
    add([this]() {
        ShowTimeline& tl = timeline_.timeline();
        tl = ShowTimeline{};
        sync_.cues().clear();
        const int clip = addTrack(tl, TrackKind::Clip, "Intro", 1);
        TimelineBlock a;
        a.start = 1.0;
        a.length = 4.0;
        a.source = clipLibrary().front().name;
        a.color = {0.62f, 0.50f, 0.88f};
        placeBlock(tl, static_cast<size_t>(clip), a);
        TimelineBlock b = a;
        b.start = 6.0;
        b.label = "Drop";
        b.color = {0.94f, 0.60f, 0.18f};
        placeBlock(tl, static_cast<size_t>(clip), b);
        addTrack(tl, TrackKind::Clip, "", 2);
        const int fx = addTrack(tl, TrackKind::Effect, "", 0);
        TimelineBlock e;
        e.start = 2.0;
        e.length = 5.0;
        e.fadeIn = 1.0;
        e.fadeOut = 1.5;
        e.source = effectLibrary().front().name;
        e.color = {0.56f, 0.38f, 0.86f};
        placeBlock(tl, static_cast<size_t>(fx), e);
        setShowLength(tl, 60.0);
        timelineView_ = TimelineView{};
        timelineView_.fitRequest = false;
        timelineView_.pixelsPerSecond = 60.0f;
        settings_.timelineEnabled = false;
        timelineOpen_ = true;
        timelineFocus_ = true;
    }, 6);
    add([]() {
        const ImGuiViewport* main = ImGui::GetMainViewport();
        ImGui::SetWindowPos("###timeline", ImVec2(main->Pos.x + 20.0f, main->Pos.y + 40.0f));
        ImGui::SetWindowSize("###timeline", ImVec2(std::min(1500.0f, main->Size.x - 40.0f), std::min(640.0f, main->Size.y - 80.0f)));
        ImGui::SetWindowFocus("###timeline");
    }, 10, nullptr, [this, record]() {
        const ImGuiWindow* window = ImGui::FindWindowByName("###timeline");
        record("round6: the timeline window opens with library, canvas and inspector", window != nullptr && window->Active && timelineView_.geoTrackHeight > 10.0f && timelineView_.geoX0 > window->Pos.x + 150.0f, window ? describe(window) : "missing");
    });
    shot("round6-timeline");
    clickAt(blockPoint(0, 0, 0.5f), false, false, false, false);
    add(nullptr, 2, nullptr, [this, record]() {
        record("round6: a click on a block selects it", timelineView_.picked.size() == 1 && timelineView_.picked.front().track == 0, std::to_string(timelineView_.picked.size()));
    });
    clickAt(blockPoint(0, 1, 0.5f), true, false, false, false);
    add(nullptr, 2, nullptr, [this, record]() {
        record("round6: Shift and a click adds a second block to the selection", timelineView_.picked.size() == 2, std::to_string(timelineView_.picked.size()));
    });
    shot("round6-timeline-two-picked");
    add([this]() { timelineView_.cursor = 20.0; }, 2);
    press(ImGuiKey_D, true, false);
    add(nullptr, 2, nullptr, [this, record]() {
        record("round6: Ctrl+D duplicates both selected blocks after the selection", timeline_.timeline().tracks[0].blocks.size() == 4 && timelineView_.picked.size() == 2, std::to_string(timeline_.timeline().tracks[0].blocks.size()) + " blocks");
    });
    press(ImGuiKey_Z, true, false);
    add(nullptr, 2, nullptr, [this, record]() {
        record("round6: Ctrl+Z takes the duplicates back", timeline_.timeline().tracks[0].blocks.size() == 2, std::to_string(timeline_.timeline().tracks[0].blocks.size()) + " blocks");
    });
    clickAt(blockPoint(0, 0, 0.5f), false, false, false, false);
    dragFromTo(blockPoint(0, 0, 0.5f), [this]() {
        const TimelineView& v = timelineView_;
        return ImVec2(v.geoX0 + static_cast<float>((3.0 + 2.0 - v.geoStart) * v.geoPps) + 0.0f, v.geoTracksTop + 1.62f * v.geoTrackHeight);
    }, false);
    add(nullptr, 2, nullptr, [this, record]() {
        const ShowTimeline& tl = timeline_.timeline();
        const bool moved = tl.tracks[1].blocks.size() == 1 && tl.tracks[0].blocks.size() == 1;
        record("round6: dragging a block moves it onto another clip track", moved, std::to_string(tl.tracks[0].blocks.size()) + " / " + std::to_string(tl.tracks[1].blocks.size()));
        record("round6: the moved block keeps a sensible start", moved && std::fabs(tl.tracks[1].blocks[0].start - 3.0) < 0.6, moved ? std::to_string(tl.tracks[1].blocks[0].start) : "-");
    });
    shot("round6-timeline-moved");
    add([this]() {
        timelineView_.cursor = 7.5;
        timelineClearSelection();
        timelineView_.targetTrack = 0;
    }, 2);
    press(ImGuiKey_K, true, false);
    add(nullptr, 2, nullptr, [this, record]() {
        const ShowTimeline& tl = timeline_.timeline();
        record("round6: Ctrl+K cuts the block under the playhead on the chosen track", tl.tracks[0].blocks.size() == 2 && std::fabs(tl.tracks[0].blocks[1].start - 7.5) < 0.01, std::to_string(tl.tracks[0].blocks.size()) + " blocks");
    });
    press(ImGuiKey_A, true, false);
    add(nullptr, 2, nullptr, [this, record]() {
        record("round6: Ctrl+A selects all blocks", timelineView_.picked.size() == 4, std::to_string(timelineView_.picked.size()));
    });
    press(ImGuiKey_C, true, false);
    add([this]() {
        timelineView_.cursor = 30.0;
        timelineView_.targetTrack = 0;
    }, 2);
    press(ImGuiKey_V, true, false);
    add(nullptr, 2, nullptr, [this, record]() {
        size_t total = 0;
        for (const TimelineTrack& track : timeline_.timeline().tracks) {
            total += track.blocks.size();
        }
        record("round6: copy and paste puts the blocks at the playhead", total == 8 && timelineView_.picked.size() == 4, std::to_string(total) + " blocks");
    });
    press(ImGuiKey_Delete, false, false);
    add(nullptr, 2, nullptr, [this, record]() {
        size_t total = 0;
        for (const TimelineTrack& track : timeline_.timeline().tracks) {
            total += track.blocks.size();
        }
        record("round6: Delete removes the selected blocks", total == 4, std::to_string(total) + " blocks");
    });
    add([this]() {
        timelineAddItem(TimelineItemKind::Column, "2", 12.0, -1);
    }, 4, nullptr, [this, record]() {
        const ShowTimeline& tl = timeline_.timeline();
        record("round6: adding a column from the library makes a column track by itself", tl.tracks.size() == 4 && tl.tracks.back().kind == TrackKind::Column && tl.tracks.back().blocks.size() == 1, std::to_string(tl.tracks.size()) + " tracks");
    });
    add([this]() {
        timelineClearSelection();
        timelineView_.cursor = 6.8;
        settings_.timelineEnabled = true;
    }, 3);
    add([this]() { timeline_.runner().play(); }, 3, nullptr, [this, record]() {
        const Layer& layer = engine_.comp.layers[0];
        const int column = layer.activeColumn;
        std::string blocks;
        for (const TimelineBlock& b : timeline_.timeline().tracks[0].blocks) {
            blocks += " [" + std::to_string(b.start) + "+" + std::to_string(b.length) + " " + b.source + "]";
        }
        record("round6: a clip block plays when the timeline runs", column >= 0 && layer.guestOf[static_cast<size_t>(column)] == Engine::kLooseGuest, std::to_string(column) + " pos " + std::to_string(timeline_.runner().position()) + blocks + " cols " + std::to_string(engine_.comp.columnCount));
        record("round6: a block entered in the middle starts at the matching time", engine_.layerClock(0) > 0.5, std::to_string(engine_.layerClock(0)));
    });
    shot("round6-timeline-running");
    add([this]() {
        timeline_.runner().stop();
        settings_.timelineEnabled = false;
        timeline_.timeline() = ShowTimeline{};
        timelineOpen_ = false;
    }, 8);

    add([this]() { openNodeEditorNew(); }, 20, [this]() { return nodes_ && nodes_->canvasSize.x > 50.0f && nodes_->hasGraph; });
    add([this]() {
        NodeEditorState& s = *nodes_;
        s.graph.nodes.clear();
        s.graph.links.clear();
        const int picture = s.graph.addNode("picture", 0.0f, 0.0f);
        const int hue = s.graph.addNode("hue", 260.0f, 0.0f);
        const int out = s.graph.addNode("output", 520.0f, 0.0f);
        const int loose = s.graph.addNode("number", 0.0f, 260.0f);
        const int other = s.graph.addNode("number", 0.0f, 360.0f);
        s.graph.connect(picture, 0, hue, 0);
        s.graph.connect(hue, 0, out, 0);
        s.picked = {loose, other};
        s.selected = other;
        s.pan = ImVec2(40.0f, 60.0f);
        s.zoom = 1.0f;
        (void)out;
        ImGui::SetWindowFocus("###nodeeditor");
    }, 10);
    shot("round6-nodes-flow");
    press(ImGuiKey_P, true, false);
    add(nullptr, 4, nullptr, [this, record]() {
        const NodeEditorState& s = *nodes_;
        bool made = false;
        for (const GraphNode& node : s.graph.nodes) {
            made = made || node.type == "makevec2";
        }
        record("round6: Ctrl+P packs two numbers into a vector", made && s.graph.links.size() == 4, std::to_string(s.graph.links.size()) + " links");
    });
    press(ImGuiKey_A, true, true);
    add(nullptr, 4, nullptr, [this, record]() {
        const NodeEditorState& s = *nodes_;
        record("round6: Ctrl+Shift+A picks the nodes that do not reach the output", s.picked.size() == 3, std::to_string(s.picked.size()));
    });
    press(ImGuiKey_M, true, false);
    add(nullptr, 4, nullptr, [this, record]() {
        const NodeEditorState& s = *nodes_;
        record("round6: Ctrl+M puts a comment around the selection", !s.graph.comments.empty() && s.graph.comments.back().w > 200.0f, std::to_string(s.graph.comments.size()) + " comments");
    });
    add([this]() {
        NodeEditorState& s = *nodes_;
        for (const GraphNode& node : s.graph.nodes) {
            if (node.type == "hue") {
                s.picked = {node.id};
                s.selected = node.id;
            }
        }
    }, 2);
    add([]() {
        ImGuiIO& io = ImGui::GetIO();
        io.AddKeyEvent(ImGuiMod_Alt, true);
        io.AddKeyEvent(ImGuiKey_B, true);
        io.AddKeyEvent(ImGuiKey_B, false);
        io.AddKeyEvent(ImGuiMod_Alt, false);
    }, 8, nullptr, [this, record]() {
        const NodeEditorState& s = *nodes_;
        bool bypassed = false;
        for (const GraphNode& node : s.graph.nodes) {
            bypassed = bypassed || (node.type == "hue" && node.bypass);
        }
        record("round6: Alt+B bypasses the selected node", bypassed, "");
        record("round6: a bypassed node still compiles and passes its input on", s.compiled.ok && s.compiled.glsl.find("= nfxHue(") == std::string::npos, s.compiled.ok ? "compiled" : s.compiled.firstError());
    });
    shot("round6-nodes-bypass");
    const auto hueLinkMid = [this]() {
        const NodeEditorState& s = *nodes_;
        const float k = std::clamp(ImGui::GetFontSize() / 16.0f, 0.75f, 2.5f) * s.zoom;
        const GraphNode* hue = nullptr;
        const GraphNode* picture = nullptr;
        for (const GraphNode& node : s.graph.nodes) {
            if (node.type == "hue") {
                hue = &node;
            }
            if (node.type == "picture") {
                picture = &node;
            }
        }
        const NodeSpec* pictureSpec = findNodeSpec("picture");
        if (!hue || !picture || !pictureSpec) {
            return ImVec2(0.0f, 0.0f);
        }
        const float row = static_cast<float>(pictureSpec->inputs.size() + pictureSpec->consts.size());
        const ImVec2 from(s.canvasOrigin.x + s.pan.x + (picture->x + kNodeWidth) * k, s.canvasOrigin.y + s.pan.y + (picture->y + kNodeTitleHeight + (row + 0.5f) * kNodeRowHeight) * k);
        const ImVec2 to(s.canvasOrigin.x + s.pan.x + hue->x * k, s.canvasOrigin.y + s.pan.y + (hue->y + kNodeTitleHeight + 0.5f * kNodeRowHeight) * k);
        return ImVec2((from.x + to.x) * 0.5f, (from.y + to.y) * 0.5f);
    };
    add([this]() {
        NodeEditorState& s = *nodes_;
        for (GraphNode& node : s.graph.nodes) {
            node.bypass = false;
            if (node.type == "picture") {
                node.y = 0.0f;
                if (const NodeSpec* spec = findNodeSpec("hue")) {
                    (void)spec;
                }
            }
        }
        s.picked.clear();
        s.selected = -1;
        ImGui::GetIO().MouseDoubleClickTime = 10.0f;
    }, 4);
    clickAt(hueLinkMid, false, false, false, true);
    add(nullptr, 6, nullptr, [this, record]() {
        record("round6: a double click on a wire opens the Add menu to insert a node", nodes_->menuInsertLink >= 0 && ImGui::IsPopupOpen("##addnode", ImGuiPopupFlags_AnyPopupId), std::to_string(nodes_->menuInsertLink));
    });
    shot("round6-nodes-insert-menu");
    add([]() { ImGui::GetIO().AddInputCharactersUTF8("Invert"); }, 4);
    add([]() {
        ImGuiIO& io = ImGui::GetIO();
        io.AddKeyEvent(ImGuiKey_Enter, true);
        io.AddKeyEvent(ImGuiKey_Enter, false);
    }, 6, nullptr, [this, record]() {
        const NodeEditorState& s = *nodes_;
        int into = 0;
        int invert = -1;
        for (const GraphNode& node : s.graph.nodes) {
            if (node.type == "invert") {
                invert = node.id;
            }
        }
        for (const GraphLink& link : s.graph.links) {
            into += (link.toNode == invert || link.fromNode == invert) ? 1 : 0;
        }
        record("round6: the new node goes into the wire", invert >= 0 && into == 2, std::to_string(into) + " links");
        ImGui::GetIO().MouseDoubleClickTime = 0.30f;
    });
    add([this]() {
        nodes_->costsOpen = true;
        nodes_->openFind = true;
    }, 6, nullptr, [record]() {
        const ImGuiWindow* costs = ImGui::FindWindowByName("###nodeCosts");
        record("round6: the cost list opens", costs != nullptr && costs->Active, costs ? describe(costs) : "missing");
        record("round6: Find opens its search", ImGui::IsPopupOpen("##nodefind", ImGuiPopupFlags_AnyPopupId), "");
    });
    shot("round6-nodes-costs-find");
    add([this]() {
        ImGui::ClosePopupsExceptModals();
        nodes_->costsOpen = false;
        NodeEditorState& s = *nodes_;
        const int text = s.graph.addNode("text_picture", 0.0f, 420.0f);
        if (GraphNode* node = s.graph.find(text)) {
            node->code = "HELLO";
        }
        s.graph.addNode("midi_cc", 0.0f, 520.0f);
        s.graph.addNode("heart", 260.0f, 420.0f);
    }, 8, nullptr, [this, record]() {
        const NodeEditorState& s = *nodes_;
        record("round6: graphs with the new nodes still compile", s.compiled.ok, s.compiled.ok ? "ok" : s.compiled.firstError());
    });
    add([this]() { nodesOpen_ = false; }, 4);
    const auto keys = [&add](ImGuiKey key, bool ctrl, bool shift, bool alt) {
        add([key, ctrl, shift, alt]() {
            ImGuiIO& io = ImGui::GetIO();
            if (ctrl) {
                io.AddKeyEvent(ImGuiMod_Ctrl, true);
            }
            if (shift) {
                io.AddKeyEvent(ImGuiMod_Shift, true);
            }
            if (alt) {
                io.AddKeyEvent(ImGuiMod_Alt, true);
            }
            io.AddKeyEvent(key, true);
            io.AddKeyEvent(key, false);
            if (alt) {
                io.AddKeyEvent(ImGuiMod_Alt, false);
            }
            if (shift) {
                io.AddKeyEvent(ImGuiMod_Shift, false);
            }
            if (ctrl) {
                io.AddKeyEvent(ImGuiMod_Ctrl, false);
            }
        }, 4);
    };
    const auto creatorFocus = [&add]() {
        add([]() { ImGui::SetWindowFocus("###creator"); }, 3);
    };
    auto* creatorCount = new size_t(0);
    add([this, creatorCount]() {
        openCreator();
        creator_->doc = makeDefaultDoc();
        DocObject cube = makeDefaultObject(PrimitiveKind::Cube);
        cube.id = docNewObjectId(creator_->doc);
        cube.name = "Test cube";
        cube.position = Vec3{0.3f, 0.2f, 0.0f};
        cube.scale = Vec3{0.4f, 0.4f, 0.4f};
        creator_->doc.objects.push_back(cube);
        creator_->selectedIds = {cube.id};
        creator_->selectKind = CreatorSelect::Object;
        creator_->selectIndex = static_cast<int>(creator_->doc.objects.size()) - 1;
        creator_->freeCamera = true;
        creator_->rebuild = true;
        *creatorCount = creator_->doc.objects.size();
        const ImGuiViewport* main = ImGui::GetMainViewport();
        ImGui::SetWindowPos("###creator", ImVec2(main->Pos.x + 30.0f, main->Pos.y + 40.0f));
        ImGui::SetWindowSize("###creator", ImVec2(main->Size.x - 60.0f, main->Size.y - 80.0f));
    }, 30);
    creatorFocus();
    shot("round6-creator-axis");
    keys(ImGuiKey_Z, false, true, false);
    add(nullptr, 2, nullptr, [this, record]() {
        record("round6: Shift+Z shows the Creator scene as wireframe", creator_ && creator_->wireframe, "");
    });
    shot("round6-creator-wire");
    keys(ImGuiKey_Z, false, true, false);
    keys(ImGuiKey_1, false, false, true);
    add(nullptr, 2, nullptr, [this, record]() {
        record("round6: Alt+1 looks at the scene from the front", creator_ && creator_->freeCamera && creator_->yaw == 0.0f && creator_->pitch == 0.0f, creator_ ? std::to_string(creator_->yaw) + " " + std::to_string(creator_->pitch) : "");
    });
    keys(ImGuiKey_M, true, false, false);
    add(nullptr, 2, nullptr, [this, record, creatorCount]() {
        const bool added = creator_ && creator_->doc.objects.size() == *creatorCount + 1;
        const bool mirrored = added && std::fabs(creator_->doc.objects.back().position.x + 0.3f) < 0.001f;
        record("round6: Ctrl+M makes a mirrored copy on the other side of X", mirrored, creator_ ? std::to_string(creator_->doc.objects.size()) : "");
    });
    keys(ImGuiKey_F, false, true, false);
    add(nullptr, 2, nullptr, [this, record]() {
        const DocObject& o = creator_->doc.objects.back();
        record("round6: Shift+F puts the selection on the floor", std::fabs(o.position.y - 0.2f) < 0.001f, std::to_string(o.position.y));
    });
    keys(ImGuiKey_1, false, true, true);
    add(nullptr, 2, nullptr, [this, record, creatorCount]() {
        const bool added = creator_ && creator_->doc.objects.size() == *creatorCount + 2 && creator_->doc.objects.back().kind == PrimitiveKind::Cube;
        record("round6: Shift+Alt+1 adds a cube", added, creator_ ? std::to_string(creator_->doc.objects.size()) : "");
    });
    keys(ImGuiKey_Slash, false, false, false);
    add(nullptr, 2, nullptr, [this, record]() {
        int hidden = 0;
        for (const DocObject& o : creator_->doc.objects) {
            hidden += o.visible ? 0 : 1;
        }
        record("round6: / shows only the selection", hidden == static_cast<int>(creator_->doc.objects.size()) - 1 && !creator_->isolated.empty(), std::to_string(hidden));
    });
    keys(ImGuiKey_Slash, false, false, false);
    add(nullptr, 2, nullptr, [this, record]() {
        int hidden = 0;
        for (const DocObject& o : creator_->doc.objects) {
            hidden += o.visible ? 0 : 1;
        }
        record("round6: / again shows everything", hidden == 0 && creator_->isolated.empty(), std::to_string(hidden));
    });
    keys(ImGuiKey_D, false, false, true);
    add(nullptr, 2, nullptr, [record]() {
        record("round6: Alt+D opens the row of copies", ImGui::IsPopupOpen("##creatorArray", ImGuiPopupFlags_AnyPopupId), "");
    });
    shot("round6-creator-array");
    add([this]() {
        ImGui::ClosePopupsExceptModals();
        const PrimitiveKind kinds[] = {PrimitiveKind::Capsule, PrimitiveKind::Pyramid, PrimitiveKind::Ring, PrimitiveKind::Tube, PrimitiveKind::Disc, PrimitiveKind::Prism, PrimitiveKind::Icosphere};
        creator_->doc.objects.clear();
        creator_->selectedIds.clear();
        creator_->selectKind = CreatorSelect::Scene;
        creator_->selectIndex = -1;
        creator_->focus = Vec3{};
        float x = -0.9f;
        for (const PrimitiveKind kind : kinds) {
            DocObject o = makeDefaultObject(kind);
            o.id = docNewObjectId(creator_->doc);
            o.name = primitiveLabel(kind);
            o.position = Vec3{x, 0.15f, -0.4f};
            o.scale = Vec3{0.25f, 0.25f, 0.25f};
            creator_->doc.objects.push_back(o);
            x += 0.3f;
        }
        creator_->yaw = 0.6f;
        creator_->pitch = 0.32f;
        creator_->distance = 1.2f;
        creator_->rebuild = true;
    }, 40);
    shot("round6-creator-shapes");
    add([this]() { creatorOpen_ = false; }, 4);
    const size_t round6End = t.steps.size();

    const size_t sceneStageStart = t.steps.size();
    tidyUp();
    {
        struct StageState {
            std::unique_ptr<Composition> saved;
            int picture = -1;
            int scene = -1;
            std::vector<unsigned char> clear;
            std::vector<unsigned char> foggy;
        };
        const auto state = std::make_shared<StageState>();
        const auto packPath = []() { return pathFromUtf8(clipsDirectory()) / "Interface Stage.nyxclip"; };
        const auto readOutput = [this]() {
            std::vector<unsigned char> pixels(static_cast<size_t>(engine_.width()) * static_cast<size_t>(engine_.height()) * 4u);
            glBindTexture(GL_TEXTURE_2D, engine_.outputTexture());
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            glBindTexture(GL_TEXTURE_2D, 0);
            return pixels;
        };
        const auto pixelAt = [this](const std::vector<unsigned char>& pixels, float x, float y) {
            const size_t px = static_cast<size_t>(x * static_cast<float>(engine_.width()));
            const size_t py = static_cast<size_t>(y * static_cast<float>(engine_.height()));
            const size_t at = (py * static_cast<size_t>(engine_.width()) + px) * 4u;
            return at + 2 < pixels.size() ? std::array<int, 3>{pixels[at], pixels[at + 1], pixels[at + 2]} : std::array<int, 3>{-1, -1, -1};
        };
        const auto shown = [](const std::array<int, 3>& c) { return std::to_string(c[0]) + "," + std::to_string(c[1]) + "," + std::to_string(c[2]); };
        const auto savePicture = [this](const char* name, const std::vector<unsigned char>& pixels) {
            const char* folder = std::getenv("NYREXVJ_UITEST_SHOTS");
            if (folder != nullptr && *folder) {
                stbi_flip_vertically_on_write(1);
                stbi_write_png(pathToUtf8(pathFromUtf8(folder) / name).c_str(), engine_.width(), engine_.height(), 4, pixels.data(), engine_.width() * 4);
                stbi_flip_vertically_on_write(0);
            }
        };
        add([this, state, packPath]() {
            state->saved = std::make_unique<Composition>(engine_.comp);
            settings_.sceneEffects = sceneEffectsKey(SceneEffects::Full);
            const fs::path file = pathFromUtf8(mediaDirectory()) / "Stage Picture.png";
            std::error_code ec;
            fs::create_directories(file.parent_path(), ec);
            const int w = 160;
            const int h = 90;
            std::vector<unsigned char> pixels(static_cast<size_t>(w) * h * 3);
            for (int y = 0; y < h; ++y) {
                for (int x = 0; x < w; ++x) {
                    unsigned char* p = &pixels[(static_cast<size_t>(y) * w + static_cast<size_t>(x)) * 3];
                    p[0] = x < w / 2 ? 210 : 40;
                    p[1] = y < h / 2 ? 180 : 40;
                    p[2] = 60;
                }
            }
            stbi_write_png(pathToUtf8(file).c_str(), w, h, 3, pixels.data(), w * 3);
            ScenePack pack;
            pack.doc = makeFreshDoc();
            pack.doc.name = "Interface Stage";
            pack.doc.objects.clear();
            for (int i = 0; i < 3; ++i) {
                DocObject wall = makeDefaultObject(PrimitiveKind::Cube);
                wall.name = "Wall " + std::to_string(i + 1);
                wall.position = {static_cast<float>(i - 1) * 1.75f, 0.0f, 0.0f};
                wall.scale = {1.6f, 0.9f, 0.05f};
                wall.material.picture.kind = i == 0 ? PictureKind::Below : PictureKind::Clip;
                wall.material.picture.clip = i == 0 ? std::string() : (i == 1 ? imageClipName("Stage Picture") : std::string("Not There.mp4"));
                pack.doc.objects.push_back(wall);
            }
            pack.doc.camera.orbitSpeed = 0.0f;
            pack.doc.camera.pitchDegrees = 0.0f;
            pack.doc.look.fog.enabled = false;
            fs::create_directories(packPath().parent_path(), ec);
            std::string error;
            writeScenePackFile(packPath(), pack, error);
            rescanLibrary();
            engine_.syncLibrary();
            state->picture = clipIndexByName(imageClipName("Stage Picture"));
            state->scene = clipIndexByName(packClipName("Interface Stage"));
            Composition& comp = engine_.comp;
            for (int l = 0; l < kLayerCount; ++l) {
                Layer& layer = comp.layers[static_cast<size_t>(l)];
                layer.bypass = l > 1;
                layer.solo = false;
                layer.blend = BlendNormal;
                layer.opacity = 1.0f;
                layer.group = 0;
                layer.fx = EffectChain{};
                layer.transform = Transform{};
                layer.sceneLook = SceneLayerLook{};
            }
            comp.master.fx = EffectChain{};
            comp.master.grade = ColorGrade{};
            comp.master.transform = Transform{};
            comp.layers[0].cells[0] = state->picture;
            comp.layers[1].cells[0] = state->scene;
            engine_.trigger(0, 0);
            engine_.trigger(1, 0);
            selectedLayer_ = 1;
            selectedColumn_ = 0;
        }, 30, [this, state]() {
            ScenePlayer* player = state->scene >= 0 ? engine_.scenePlayer(state->scene) : nullptr;
            return player != nullptr && player->state() == SceneState::Ready;
        }, [this, state, record]() {
            record("scene-stage: the stage scene and its picture are in the library", state->picture >= 0 && state->scene >= 0 && engine_.isSceneClip(state->scene), std::to_string(state->picture) + " " + std::to_string(state->scene));
        });
        add(nullptr, 20, nullptr, [this, state, readOutput, savePicture, pixelAt, shown, record]() {
            state->clear = readOutput();
            const auto below = pixelAt(state->clear, 0.33f, 0.54f);
            const auto clip = pixelAt(state->clear, 0.47f, 0.54f);
            const auto missing = pixelAt(state->clear, 0.64f, 0.5f);
            record("scene-stage: an LED wall shows the layer below", below[0] > 150 && below[1] > 120, shown(below));
            record("scene-stage: an LED wall shows a clip from the library", clip[0] > 150 && clip[1] > 120, shown(clip));
            record("scene-stage: a wall without its clip stays dark", missing[0] < 40 && missing[1] < 40, shown(missing));
            const char* problem = engine_.scenePictureProblem({PictureKind::Clip, "Not There.mp4"}, 1);
            record("scene-stage: the missing clip is named", problem != nullptr && engine_.scenePictureProblem({PictureKind::Clip, imageClipName("Stage Picture")}, 1) == nullptr, problem ? problem : "no message");
            savePicture("scene-stage-output.png", state->clear);
        });
        add([]() {
            if (ImGuiWindow* clip = ImGui::FindWindowByName("###clip")) {
                ImGui::SetScrollY(clip, clip->ScrollMax.y > 0.0f ? clip->ScrollMax.y : 100000.0f);
            }
        }, 3);
        shot("scene-stage-clip-window");
        add([this]() {
            Layer& layer = engine_.comp.layers[1];
            layer.sceneLook.fog = 1.0f;
            layer.sceneLook.fogStart = -2.0f;
            layer.sceneLook.fogColor = 1.0f;
            layer.colorA = {0.1f, 0.5f, 0.9f};
        }, 12, nullptr, [this, state, readOutput, pixelAt, shown, record]() {
            state->foggy = readOutput();
            const auto distant = pixelAt(state->foggy, 0.02f, 0.95f);
            record("scene-stage: the layer control Fog fills the scene with color A", std::abs(distant[0] - 26) < 12 && std::abs(distant[1] - 128) < 12 && std::abs(distant[2] - 230) < 12, shown(distant));
            engine_.comp.layers[1].sceneLook = SceneLayerLook{};
        });
        add([this]() {
            setEffect(engine_.comp.layers[1].fx[0], effectIndexByName("Depth View"));
        }, 12, nullptr, [this, readOutput, pixelAt, shown, record]() {
            const std::vector<unsigned char> depth = readOutput();
            const auto wall = pixelAt(depth, 0.47f, 0.54f);
            const auto empty = pixelAt(depth, 0.02f, 0.95f);
            const bool gray = std::abs(wall[0] - wall[1]) < 4 && std::abs(wall[1] - wall[2]) < 4;
            record("scene-stage: a depth effect uses the depth of the 3D scene", gray && wall[0] > 90 && empty[0] < 10, shown(wall) + " against " + shown(empty));
            engine_.comp.layers[1].fx = EffectChain{};
        });
        add([this]() {
            engine_.comp.layers[0].cells[1] = clipIndexByName("Synthwave");
            engine_.comp.layers[1].cells[1] = clipIndexByName("Club Stage Mesh");
            engine_.trigger(0, 1);
            engine_.trigger(1, 1);
            selectedColumn_ = 1;
        }, 25, [this]() {
            const int clip = clipIndexByName("Club Stage Mesh");
            ScenePlayer* player = clip >= 0 ? engine_.scenePlayer(clip) : nullptr;
            return player != nullptr && player->state() == SceneState::Ready;
        }, [this, readOutput, savePicture, record]() {
            const DrawReport& drawn = engine_.sceneRenderer().lastDraw();
            record("scene-stage: the built-in stage shows the layer below on its walls", drawn.pictures == 3 && drawn.missingPictures == 0 && drawn.beams == 4 && drawn.shadows == 2, std::to_string(drawn.pictures) + " pictures, " + std::to_string(drawn.beams) + " beams, " + std::to_string(drawn.shadows) + " shadows");
            savePicture("scene-stage-club.png", readOutput());
        });
        add([this]() {
            openCreatorWith("");
            CreatorState& cs = *creator_;
            const ImGuiViewport* main = ImGui::GetMainViewport();
            ImGui::SetWindowPos("###creator", ImVec2(main->Pos.x + 30.0f, main->Pos.y + 40.0f));
            ImGui::SetWindowSize("###creator", ImVec2(main->Size.x - 60.0f, main->Size.y - 80.0f));
            cs.selectKind = CreatorSelect::Scene;
            cs.selectIndex = -1;
            cs.selectedIds.clear();
        }, 30, nullptr, [this, record]() {
            const SceneDoc& doc = creator_->doc;
            record("scene-stage: a new scene starts with smooth edges, glow, fog and a shadow", doc.look.antialias == 4 && doc.look.glow.enabled && doc.look.fog.enabled && !doc.lights.empty() && doc.lights[0].shadow, "");
            const DrawReport& drawn = engine_.sceneRenderer().lastDraw();
            record("scene-stage: the preview draws them", drawn.samples > 0 && drawn.glow && drawn.fog && drawn.shadows == 1, "samples " + std::to_string(drawn.samples) + ", shadows " + std::to_string(drawn.shadows));
        });
        shot("scene-stage-scene");
        add([this]() {
            CreatorState& cs = *creator_;
            DocObject floor = makeDefaultObject(PrimitiveKind::Plane);
            floor.id = docNewObjectId(cs.doc);
            cs.doc.objects.push_back(floor);
            DocObject text = makeDefaultObject(PrimitiveKind::Text);
            text.id = docNewObjectId(cs.doc);
            text.name = "Clock";
            text.text.text = "{time}";
            text.position = {0.0f, 1.0f, 0.0f};
            cs.doc.objects.push_back(text);
            DocLight spot = makeDefaultLight(LightKind::Spot);
            cs.doc.lights.push_back(spot);
            cs.selectKind = CreatorSelect::Light;
            cs.selectIndex = 1;
            cs.rebuild = true;
        }, 40, nullptr, [this, record]() {
            const DrawReport& drawn = engine_.sceneRenderer().lastDraw();
            record("scene-stage: a spotlight casts a shadow and shows its beam", drawn.shadows == 2 && drawn.beams == 1, "shadows " + std::to_string(drawn.shadows) + ", beams " + std::to_string(drawn.beams));
            ScenePlayer* player = creator_->shown.get();
            record("scene-stage: a text with a live value is part of the scene", player != nullptr && player->state() == SceneState::Ready && player->scene().texts.size() == 1, "");
        });
        shot("scene-stage-spotlight");
        add([this]() {
            CreatorState& cs = *creator_;
            cs.selectKind = CreatorSelect::Object;
            cs.selectIndex = static_cast<int>(cs.doc.objects.size()) - 1;
            cs.selectedIds = {cs.doc.objects.back().id};
        }, 6);
        shot("scene-stage-text");
        add([this]() {
            CreatorState& cs = *creator_;
            DocObject wall = makeDefaultObject(PrimitiveKind::Cube);
            wall.id = docNewObjectId(cs.doc);
            wall.name = "Wall";
            wall.position = {0.0f, 0.6f, -1.2f};
            wall.scale = {3.2f, 1.8f, 0.1f};
            wall.material.picture.kind = PictureKind::Below;
            cs.doc.objects.push_back(wall);
            cs.selectKind = CreatorSelect::Object;
            cs.selectIndex = static_cast<int>(cs.doc.objects.size()) - 1;
            cs.selectedIds = {wall.id};
            cs.rebuild = true;
        }, 40, nullptr, [this, record]() {
            const DrawReport& drawn = engine_.sceneRenderer().lastDraw();
            record("scene-stage: the preview shows a test pattern for the layers below", drawn.pictures >= 1 && drawn.missingPictures == 0, std::to_string(drawn.pictures));
        });
        shot("scene-stage-wall");
        add(nullptr, 2, nullptr, [record]() {
            record("scene-stage: no two items in one window shared an ID", idaudit::duplicates().empty(), idaudit::duplicates().empty() ? std::to_string(idaudit::itemsSeen()) + " items" : idaudit::summary(10));
        });
        add([this]() {
            creatorOpen_ = false;
            settings_.sceneEffects = sceneEffectsKey(SceneEffects::Automatic);
            SettingsHit hit;
            hit.page = SettingsPerformance;
            hit.section = tr("3D scenes");
            hit.label = tr("Smooth 3D edges");
            openSettingsAt(hit);
            ui::labelFinder.rect = ImRect();
        }, 40, [this]() { return ui::labelFinder.active && !settingsTargetScroll_ && settingsTargetFrames_ > 4; }, [record]() {
            const ImRect row = ui::labelFinder.rect;
            bool visible = false;
            for (const ImGuiWindow* child : GImGui->Windows) {
                visible = visible || (child->Active && std::string(child->Name).find("settingsPage") != std::string::npos && child->InnerRect.Contains(row.GetCenter()));
            }
            record("scene-stage: the settings show the smooth edges of 3D scenes", ui::labelFinder.active && row.GetHeight() > 1.0f && visible, "");
        });
        shot("scene-stage-settings");
        add([this, state, packPath]() {
            settingsOpen_ = false;
            settingsTargetUntil_ = 0.0;
            if (state->saved) {
                engine_.comp = *state->saved;
            }
            std::error_code ec;
            fs::remove(pathFromUtf8(mediaDirectory()) / "Stage Picture.png", ec);
            fs::remove(packPath(), ec);
            rescanLibrary();
            engine_.syncLibrary();
        }, 6);
    }
    const size_t sceneStageEnd = t.steps.size();

    const size_t materialsStart = t.steps.size();
    tidyUp();
    {
        struct MaterialState {
            std::unique_ptr<Composition> saved;
            int stripes = -1;
            int glass = -1;
            std::vector<unsigned char> withGlass;
            std::vector<unsigned char> without;
            std::vector<unsigned char> flat;
        };
        const auto state = std::make_shared<MaterialState>();
        const auto readOutput = [this]() {
            std::vector<unsigned char> pixels;
            const GLuint texture = engine_.outputTexture();
            const int w = engine_.width();
            const int h = engine_.height();
            if (texture == 0 || w <= 0 || h <= 0) {
                return pixels;
            }
            pixels.resize(static_cast<size_t>(w) * static_cast<size_t>(h) * 4u);
            glBindTexture(GL_TEXTURE_2D, texture);
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            glBindTexture(GL_TEXTURE_2D, 0);
            return pixels;
        };
        const auto region = [this](const std::vector<unsigned char>& a, const std::vector<unsigned char>& b, float x0, float x1, float y0, float y1) {
            const int w = engine_.width();
            const int h = engine_.height();
            if (a.size() != b.size() || a.empty() || w <= 0 || h <= 0) {
                return 255.0;
            }
            double sum = 0.0;
            long count = 0;
            for (int y = static_cast<int>(y0 * static_cast<float>(h)); y < static_cast<int>(y1 * static_cast<float>(h)); ++y) {
                for (int x = static_cast<int>(x0 * static_cast<float>(w)); x < static_cast<int>(x1 * static_cast<float>(w)); ++x) {
                    const size_t at = (static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)) * 4u;
                    for (size_t c = 0; c < 3; ++c) {
                        sum += std::abs(static_cast<int>(a[at + c]) - static_cast<int>(b[at + c]));
                        ++count;
                    }
                }
            }
            return count > 0 ? sum / static_cast<double>(count) : 255.0;
        };
        add([this, state]() {
            state->saved = std::make_unique<Composition>(engine_.comp);
            const fs::path file = pathFromUtf8(mediaDirectory()) / "Material Stripes.png";
            std::error_code ec;
            fs::create_directories(file.parent_path(), ec);
            const int w = 256;
            const int h = 144;
            std::vector<unsigned char> pixels(static_cast<size_t>(w) * h * 3);
            for (int y = 0; y < h; ++y) {
                for (int x = 0; x < w; ++x) {
                    unsigned char* p = &pixels[(static_cast<size_t>(y) * w + static_cast<size_t>(x)) * 3];
                    const bool red = (x / 8) % 2 == 0;
                    p[0] = red ? 240 : 30;
                    p[1] = static_cast<unsigned char>(40 + y);
                    p[2] = red ? 30 : 240;
                }
            }
            stbi_write_png(pathToUtf8(file).c_str(), w, h, 3, pixels.data(), w * 3);
            rescanLibrary();
            engine_.syncLibrary();
            state->stripes = clipIndexByName(imageClipName("Material Stripes"));
            state->glass = clipIndexByName("Glass Prism Mesh");
            Composition& comp = engine_.comp;
            for (int l = 0; l < kLayerCount; ++l) {
                Layer& layer = comp.layers[static_cast<size_t>(l)];
                layer.bypass = l > 1;
                layer.solo = false;
                layer.blend = BlendNormal;
                layer.opacity = 1.0f;
                layer.group = 0;
                layer.fx = EffectChain{};
                layer.transform = Transform{};
            }
            comp.master.fx = EffectChain{};
            comp.master.grade = ColorGrade{};
            comp.master.transform = Transform{};
            comp.layers[0].cells[0] = state->stripes;
            comp.layers[1].cells[0] = state->glass;
            comp.layers[1].bypass = false;
            comp.layers[1].glassRefraction = 1.0f;
            comp.layers[1].glassDispersion = 1.0f;
            engine_.trigger(0, 0);
            engine_.trigger(1, 0);
        }, 30, [this, state]() {
            ScenePlayer* player = state->glass >= 0 ? engine_.scenePlayer(state->glass) : nullptr;
            return player != nullptr && player->state() == SceneState::Ready;
        }, [this, state, record]() {
            record("materials: the stripes picture and the Glass Prism Mesh clip are in the library", state->stripes >= 0 && state->glass >= 0 && engine_.isSceneClip(state->glass), "stripes " + std::to_string(state->stripes) + ", glass " + std::to_string(state->glass));
        });
        add(nullptr, 20, nullptr, [this, state, readOutput]() {
            state->withGlass = readOutput();
            const char* folder = std::getenv("NYREXVJ_UITEST_SHOTS");
            if (folder != nullptr && *folder && !state->withGlass.empty()) {
                stbi_flip_vertically_on_write(1);
                stbi_write_png((fs::path(folder) / "materials-output.png").string().c_str(), engine_.width(), engine_.height(), 4, state->withGlass.data(), engine_.width() * 4);
                stbi_flip_vertically_on_write(0);
            }
        });
        shot("materials-glass-over-picture");
        add([this]() { engine_.comp.layers[1].bypass = true; }, 20, nullptr, [state, readOutput]() { state->without = readOutput(); });
        add([this]() {
            engine_.comp.layers[1].bypass = false;
            engine_.comp.layers[1].glassRefraction = 0.0f;
            engine_.comp.layers[1].glassDispersion = 0.0f;
        }, 20, nullptr, [state, readOutput, region, record]() {
            state->flat = readOutput();
            const double centre = region(state->withGlass, state->without, 0.42f, 0.58f, 0.45f, 0.55f);
            const double corner = region(state->withGlass, state->without, 0.0f, 0.06f, 0.0f, 0.06f);
            record("materials: the glass on layer 2 bends the picture of layer 1 behind it", centre > 8.0, "centre difference " + std::to_string(centre));
            record("materials: the picture away from the glass stays as it was", corner < 1.5, "corner difference " + std::to_string(corner));
            const double knob = region(state->withGlass, state->flat, 0.42f, 0.58f, 0.45f, 0.55f);
            record("materials: the layer controls Glass refraction and Glass dispersion change the glass", knob > 4.0, "difference " + std::to_string(knob));
        });
        add([this]() {
            openCreatorWith("");
            CreatorState& cs = *creator_;
            DocObject cube;
            cube.name = "Preset Cube";
            cube.kind = PrimitiveKind::Cube;
            cs.doc.objects.push_back(cube);
            cs.selectKind = CreatorSelect::Object;
            cs.selectIndex = static_cast<int>(cs.doc.objects.size()) - 1;
            cs.selectedIds.clear();
            cs.undo.clear();
            focusTab_ = 0;
            focusTabAge_ = 0;
        }, 6, nullptr, [this, record]() {
            CreatorState& cs = *creator_;
            const std::vector<int> targets = materialPresetTargets();
            const GlassPreset& crystal = glassPresets()[static_cast<size_t>(std::max(glassPresetIndex("crystal"), 0))];
            const size_t undoBefore = cs.undo.size();
            const int applied = applyMaterialPresetToSelection(nullptr, &crystal.settings);
            const DocMaterial& m = cs.doc.objects[static_cast<size_t>(cs.selectIndex)].material;
            record("materials: the Browser puts a glass preset on the object selected in the Clip Creator", applied == 1 && targets.size() == 1 && m.shading == MaterialShading::Glass && m.glass == crystal.settings && cs.undo.size() == undoBefore + 1, "applied " + std::to_string(applied) + ", targets " + std::to_string(targets.size()));
        });
        add(nullptr, 4, nullptr, [this, record]() {
            CreatorState& cs = *creator_;
            DocMaterial saved;
            saved.shading = MaterialShading::Custom;
            saved.shader = "rim_glow.glsl";
            setShaderValue(saved, "rim", {2.0f, 0.0f, 0.0f, 0.0f});
            applyMaterialPresetToSelection(&saved, nullptr);
            const DocMaterial& after = cs.doc.objects[static_cast<size_t>(cs.selectIndex)].material;
            const DocShaderValue* rim = findShaderValue(after, "rim");
            record("materials: a saved preset from the Browser puts its shader and values on the object", after.shading == MaterialShading::Custom && after.shader == "rim_glow.glsl" && rim != nullptr && rim->value[0] == 2.0f, after.shader);
            const ImGuiWindow* browser = ImGui::FindWindowByName("###browser");
            record("materials: the Browser window is drawn while the Clip Creator has an object selected", browser != nullptr && browser->Active, browser ? "found" : "missing");
        });
        add(nullptr, 4, nullptr, [record]() {
            record("materials: no two items in one window shared an ID while the Clip Creator showed a glass and a custom material", idaudit::duplicates().empty(), idaudit::duplicates().empty() ? std::to_string(idaudit::itemsSeen()) + " items in " + std::to_string(idaudit::framesSeen()) + " frames, none repeated" : idaudit::summary(10));
        });
        add(nullptr, 2, nullptr, [this, record]() {
            const GlassPreset& crystal = glassPresets()[static_cast<size_t>(std::max(glassPresetIndex("crystal"), 0))];
            creatorOpen_ = false;
            const bool closed = materialPresetTargets().empty();
            record("materials: with the Clip Creator closed the Browser puts no preset anywhere", closed && applyMaterialPresetToSelection(nullptr, &crystal.settings) == 0, "");
            if (ImGuiWindow* browser = ImGui::FindWindowByName("###browser")) {
                ImGui::SetScrollY(browser, browser->ScrollMax.y > 0.0f ? browser->ScrollMax.y : 100000.0f);
            }
        });
        add(nullptr, 3);
        shot("materials-browser-presets");
        add([this, state]() {
            if (state->saved) {
                engine_.comp = *state->saved;
            }
            std::error_code ec;
            fs::remove(pathFromUtf8(mediaDirectory()) / "Material Stripes.png", ec);
        }, 4);
    }
    const size_t materialsEnd = t.steps.size();
    tidyUp();
    buildDeckTest(shot);
    const size_t deckCellsEnd = t.steps.size();
    tidyUp();
    buildVisualTest(shot);
    const size_t visualEnd = t.steps.size();
    const size_t lightStart = t.steps.size();
    tidyUp();
    buildLightInterfaceTest(add, record, shot);
    const size_t lightEnd = t.steps.size();
    tidyUp();
    buildEventNightTest(add, record, shot);
    const size_t eventEnd = t.steps.size();

    const size_t streamStart = t.steps.size();
    tidyUp();
    {
        struct StreamState {
            Settings saved;
            std::array<OutputSpec, kMaxOutputs> specs;
            std::unique_ptr<Composition> comp;
        };
        const auto state = std::make_shared<StreamState>();
        const auto scrollSettings = [](float fromTop) {
            for (ImGuiWindow* window : GImGui->Windows) {
                if (window->WasActive && std::string(window->Name).find("settingsPage") != std::string::npos) {
                    ImGui::SetScrollY(window, std::min(window->ScrollMax.y, ui::px(fromTop)));
                }
            }
        };
        const auto readTexture = [](GLuint texture, int width, int height) {
            std::vector<unsigned char> pixels(static_cast<size_t>(std::max(width, 0)) * static_cast<size_t>(std::max(height, 0)) * 4u);
            if (texture != 0 && !pixels.empty()) {
                glBindTexture(GL_TEXTURE_2D, texture);
                glPixelStorei(GL_PACK_ALIGNMENT, 1);
                glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
                glBindTexture(GL_TEXTURE_2D, 0);
            }
            return pixels;
        };
        add([this, state]() {
            state->saved = settings_;
            state->specs = outputs_.specs();
            state->comp = std::make_unique<Composition>(engine_.comp);
            welcomeOpen_ = false;
            outputs_.closeAll();
            outputs_.specs() = defaultOutputs();
            OutputSpec& first = outputs_.specs()[0];
            first.virtualScreen = true;
            first.virtualWidth = 1200;
            first.virtualHeight = 1200;
            first.color.contrast = 0.4f;
            first.color.gamma = 1.8f;
            first.map.fill = true;
            settings_.dmx.stripEnabled = true;
            settings_.dmx.stripAtTop = true;
            settings_.dmx.stripOutput = 1;
            stage_.setTest(StageTest::Ramp);
            settings_.monitors = {0, -1, -1, -1};
            settings_.monitors[0] = monitorSourceOfOutput(0);
            multiviewOpen_ = true;
        }, 60, [this]() { return outputs_.isOpen(0) && outputs_.frameTexture(0) != 0; }, [this, record, readTexture]() {
            const PictureFrom picture = pictureFrom("output:1");
            record("output 1 can be a virtual screen and opens by itself for a monitor", outputs_.isOpen(0) && !picture.missing && picture.width == 1200 && picture.height == 1200, std::to_string(picture.width) + "x" + std::to_string(picture.height));
        });
        shot("stream-virtual-output-monitor");
        add(nullptr, 10, nullptr, [this, record, readTexture]() {
            const PictureFrom picture = pictureFrom("output:1");
            const std::vector<unsigned char> output = readTexture(picture.texture, picture.width, picture.height);
            const StripShape shape = stripShape(settings_.dmx);
            const StripArea area = stripArea(shape, picture.width, picture.height);
            const auto blockCenter = [](const StripArea& place, int height, int column, int row) {
                return std::pair<int, int>(static_cast<int>(place.x + (static_cast<float>(column) + 0.5f) * place.block), height - 1 - static_cast<int>(place.y + (static_cast<float>(row) + 0.5f) * place.block));
            };
            const auto cellValue = [this](int column, int row) { return static_cast<int>(stage_.strip()[(row * kVrslColumns + column) * kVrslColors]); };
            int wrong = 0;
            int bright = 0;
            for (int row = 0; row < kVrslRows && !output.empty(); ++row) {
                for (int column = 0; column < kVrslColumns; ++column) {
                    const auto [x, y] = blockCenter(area, picture.height, column, row);
                    const int shown = output[(static_cast<size_t>(y) * static_cast<size_t>(picture.width) + static_cast<size_t>(x)) * 4u];
                    const int wanted = cellValue(column, row);
                    wrong += std::abs(shown - wanted) > 1 ? 1 : 0;
                    bright += wanted > 60 ? 1 : 0;
                }
            }
            record("the strip on an output keeps its exact values below a color correction", !output.empty() && wrong == 0 && bright > 100, std::to_string(wrong) + " wrong cells, " + std::to_string(bright) + " bright cells");
            const std::vector<unsigned char> main = readTexture(engine_.outputTexture(), engine_.width(), engine_.height());
            const StripArea mainArea = stripArea(shape, engine_.width(), engine_.height());
            int same = 0;
            for (int column = 0; column < kVrslColumns && !main.empty(); ++column) {
                const auto [x, y] = blockCenter(mainArea, engine_.height(), column, 0);
                const unsigned char* pixel = &main[(static_cast<size_t>(y) * static_cast<size_t>(engine_.width()) + static_cast<size_t>(x)) * 4u];
                same += std::abs(static_cast<int>(pixel[0]) - cellValue(column, 0)) <= 1 && pixel[0] == pixel[1] && pixel[1] == pixel[2] ? 1 : 0;
            }
            record("the composition stays free of a strip that belongs to an output", same < kVrslColumns / 2, std::to_string(same) + " of 120 cells look like the strip");
        });
        add([this]() {
            multiviewOpen_ = false;
            settings_.monitors = {-1, -1, -1, -1};
            settings_.streamOut = streamout::Settings{};
            streamout::applyService(settings_.streamOut, "topazchat");
            settings_.streamOut.targets.push_back({"Backup", "srt://127.0.0.1:9", "", true});
            settings_.streamOut.targets[0].url = "rtmp://127.0.0.1:1/live";
            settings_.streamOut.targets[0].key = "uitest-stream-key";
            settings_.streamOut.from = "output:1";
            settings_.streamOut.sound = "tone";
            settings_.streamOut.bitrate = 2500;
            openSettings(SettingsStream);
        }, 400, [this]() { return recordCapsKnown_; }, [this, record]() {
            record("the stream page knows the formats of this computer", recordCapsKnown_, "");
        });
        for (const float fromTop : {0.0f, 260.0f}) {
            add([scrollSettings, fromTop]() { scrollSettings(fromTop); }, 6);
            shot(("stream-page-" + std::to_string(static_cast<int>(fromTop))).c_str());
        }
        add([this]() {
            if (recordCaps_.available(RecordProfile::H264Software)) {
                settings_.streamOut.codec = "h264";
                startStreamOut();
            }
        }, 60, nullptr, [this, record]() {
            const RecordStatus status = streamOut_.status();
            const bool possible = recordCaps_.available(RecordProfile::H264Software);
            record("two targets are tried at the same time and nothing is encoded without a connection", !possible || (streamOut_.active() && status.targets.size() == 2 && status.frames == 0), std::to_string(status.targets.size()) + " targets, " + std::to_string(status.frames) + " pictures");
        });
        add([scrollSettings]() { scrollSettings(110.0f); }, 6);
        shot("stream-running");
        add([this]() { toggleStreamTarget(1, false); }, 120, [this]() { return !streamOut_.active() || streamOut_.status().targets.size() == 1; }, [this, record]() {
            const bool possible = recordCaps_.available(RecordProfile::H264Software);
            record("a target can be switched off while the output runs", !possible || (streamOut_.active() && streamOut_.status().targets.size() == 1 && !settings_.streamOut.targets[1].on), std::to_string(streamOut_.status().targets.size()));
        });
        add([this]() { stopStreamOut(); }, 200, [this]() { return !streamOut_.active(); }, [this, record]() {
            record("the network output stops without a connection", !streamOut_.active(), "");
        });
        struct TurnedAway {
            TcpListener server;
            int visits = 0;
            int visitsBefore = 0;

            bool serve() {
                while (server.accept()) {
                    ++visits;
                }
                return visits > visitsBefore;
            }
        };
        const auto away = std::make_shared<TurnedAway>();
        const auto possible = [this]() { return recordCaps_.available(RecordProfile::H264Software); };
        const auto keyField = []() {
            const std::vector<idaudit::Place> places = idaudit::placesOf("##key", "settingsPage");
            return places.empty() ? ImVec2(-100.0f, -100.0f) : ImVec2(places.front().x, places.front().y);
        };
        add([this, away, possible]() {
            std::string error;
            away->server.open(0, false, error);
            settings_.streamOut.targets = {{"Main", "rtmp://127.0.0.1:" + std::to_string(away->server.port()) + "/live", "uitest-wrong-key", true}};
            if (possible()) {
                settings_.streamOut.codec = "h264";
                startStreamOut();
            }
        }, 600, [this, away, possible]() {
            away->serve();
            return !possible() || streamOut_.status().link == LinkState::Refused;
        });
        add([scrollSettings]() { scrollSettings(110.0f); }, 6, nullptr, [this, record, possible]() {
            const RecordStatus status = streamOut_.status();
            const std::string text = trMessage(streamout::refusalText(streamout::Role::RtmpPublisher, true));
            const bool goesOn = streamOut_.active() && status.targets.size() == 1 && status.targets.front().link == LinkState::Refused && !status.targets.front().ending;
            record("a refused target goes on trying and the menu bar says why", !possible() || (goesOn && warningText_ == "Main: " + text), warningText_);
        });
        shot("stream-refused");
        if (idaudit::compiledIn()) {
            clickAt(keyField, false, false, false, false);
            press(ImGuiKey_A, true, false);
            add([]() { ImGui::GetIO().AddInputCharactersUTF8("uitest-right-key"); }, 4);
            press(ImGuiKey_Enter, false, false);
            const auto corrected = [this]() { return settings_.streamOut.targets.front().key == "uitest-right-key"; };
            add(nullptr, 300, [this, away, possible, corrected]() {
                const bool visited = away->serve();
                if (!corrected()) {
                    away->visitsBefore = away->visits;
                }
                return !possible() || (corrected() && visited && streamOut_.active());
            }, [this, record, away, possible, corrected]() {
                record("the key of a refused target can be corrected at once and is used", !possible() || (corrected() && streamOut_.active() && away->visits > away->visitsBefore), std::string(corrected() ? "new key" : "old key") + (streamOut_.active() ? ", output on, " : ", output off, ") + std::to_string(away->visits - away->visitsBefore) + " new attempts");
            });
        }
        add([this]() { stopStreamOut(); }, 200, [this]() { return !streamOut_.active(); }, [this, record, away]() {
            away->server.close();
            record("the network output stops while a server refuses it, and the message goes away", !streamOut_.active() && warningText_.empty(), warningText_);
        });
        add([this, state]() {
            settingsOpen_ = false;
            stage_.setTest(StageTest::Off);
            outputs_.closeAll();
            outputs_.specs() = state->specs;
            settings_ = state->saved;
            for (StreamTargetEdit& edit : streamUi_.edits) {
                edit = StreamTargetEdit{};
            }
            engine_.applyComposition(*state->comp);
            saveSettings(settings_);
        }, 10);
    }
    const size_t streamEnd = t.steps.size();
    const size_t audioStart = t.steps.size();
    tidyUp();
    addAudioUiSteps([](const std::string& name) { saveShot(name); });
    const size_t audioEnd = t.steps.size();

    const size_t settingsStart = t.steps.size();
    tidyUp();
    buildSettingsTest(shot);
    const size_t settingsEnd = t.steps.size();

    const size_t backgroundStart = t.steps.size();
    tidyUp();
    {
        struct BackgroundState {
            std::string folder;
            std::string kept;
            std::string dropped;
            RecordState first = RecordState::Idle;
            RecordState second = RecordState::Idle;
            double clickMs = 0.0;
            bool started = false;
            bool video = false;
        };
        const auto state = std::make_shared<BackgroundState>();
        add([this, state]() {
            state->folder = recordFolder_;
            std::snprintf(recordFolder_, sizeof(recordFolder_), "%s", pathToUtf8(std::filesystem::path(userDataDir()) / "uitest recordings").c_str());
            openSettings(SettingsRecording);
        }, 2000, [this]() { return recordCapsKnown_; }, [this, state]() { state->video = recordCapsKnown_ && recordCaps_.available(recordSettingsFromConfig().profile); });
        add([this, state]() {
            if (!state->video) {
                return;
            }
            const auto began = std::chrono::steady_clock::now();
            state->started = startRecording();
            state->clickMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
            state->first = recorder_.status().state;
            state->kept = recordLastPath_;
        }, 1, nullptr, [state, record]() {
            const bool background = state->first == RecordState::Starting || state->first == RecordState::Recording;
            record("background: Start recording returns at once and opens the encoder in the background", !state->video || (state->started && background && state->clickMs < 250.0), state->video ? std::to_string(state->clickMs) + " ms" : "this FFmpeg cannot record, not run");
        });
        shot("background-recording-starts");
        add(nullptr, 2000, [this, state]() { return !state->video || recorder_.recording() || !recorder_.active(); });
        add(nullptr, 6);
        shot("background-recording-runs");
        add([this]() { stopRecording(); }, 2000, [this]() { return !recorder_.active(); }, [this, state, record]() {
            std::error_code ec;
            const std::uintmax_t bytes = state->video ? std::filesystem::file_size(pathFromUtf8(state->kept), ec) : 0;
            record("background: the recording is saved after Stop", !state->video || (!ec && bytes > 0 && !recordLastFailed_), state->kept + ", " + std::to_string(bytes) + " bytes");
        });
        add(nullptr, 30);
        add([this, state]() {
            if (state->video && startRecording()) {
                state->dropped = recordLastPath_;
                state->second = recorder_.status().state;
                stopRecording();
            }
        }, 2000, [this]() { return !recorder_.active(); }, [state, record]() {
            std::error_code ec;
            const bool gone = !std::filesystem::exists(pathFromUtf8(state->dropped), ec);
            record("background: Stop while the recording is still starting leaves no file", state->second != RecordState::Starting || gone, state->dropped);
        });
        add([this]() {
            settings_.gpuMemoryReserveMb = 1024;
            openSettings(SettingsPerformance);
        }, 8, nullptr, [this, record]() {
            const ImGuiWindow* window = ImGui::FindWindowByName("###settingsWindow");
            record("background: the Performance page opens with memory kept free for other programs", window && insideMainWindow(window, 2.0f) && settingsPage_ == SettingsPerformance && settings_.gpuMemoryReserveMb == 1024, describe(window));
        });
        for (int part = 0; part < 4; ++part) {
            add([part]() {
                for (ImGuiWindow* window : ImGui::GetCurrentContext()->Windows) {
                    if (window->ScrollMax.y > 0.0f && std::strstr(window->Name, "###settingsWindow") != nullptr) {
                        ImGui::SetScrollY(window, window->ScrollMax.y * static_cast<float>(part) / 3.0f);
                    }
                }
            }, 3);
            shot("background-performance-" + std::to_string(part));
        }
        for (const bool greyed : {false, true}) {
            add([this, greyed]() {
                settings_.gpuMemoryReserveMb = greyed ? 0 : 1024;
                faultpoint::arm();
            }, 8, nullptr, [this, record, greyed]() {
                const ImGuiWindow* window = ImGui::FindWindowByName("###settingsWindow");
                const ImDrawData* drawn = ImGui::GetDrawData();
                const int vertices = drawn != nullptr ? drawn->TotalVtxCount : 0;
                const bool whole = window && window->Active && !window->Hidden && vertices > 2000 && ImGui::GetCurrentContext()->DisabledStackSize == 0;
                record(std::string("background: after an error inside ") + (greyed ? "a greyed out block" : "a window") + " the show is saved and the next frames are drawn whole", !faultpoint::armed && frameFailureSaved_.has_value() && whole, describe(window) + ", " + std::to_string(vertices) + " points drawn");
            });
            shot(std::string("background-after-error-") + (greyed ? "greyed" : "window"));
        }
        add([this, state]() {
            settings_.gpuMemoryReserveMb = 0;
            std::snprintf(recordFolder_, sizeof(recordFolder_), "%s", state->folder.c_str());
            std::error_code ec;
            std::filesystem::remove_all(std::filesystem::path(userDataDir()) / "uitest recordings", ec);
        }, 4);
    }
    const size_t backgroundEnd = t.steps.size();
    const size_t nodesStart = t.steps.size();
    tidyUp();
    buildNodesTest(shot);
    const size_t nodesEnd = t.steps.size();
    const size_t timelineStart = t.steps.size();
    tidyUp();
    addTimelineUiSteps([](const std::string& name) { saveShot(name); });
    const size_t timelineEnd = t.steps.size();

    if (idaudit::compiledIn()) {
        add(nullptr, 1, nullptr, [record]() {
            record("no two items in one window shared an ID during the whole interface test", idaudit::duplicates().empty(), idaudit::duplicates().empty() ? std::to_string(idaudit::itemsSeen()) + " items in " + std::to_string(idaudit::framesSeen()) + " frames, none repeated" : idaudit::summary(10));
        });
    }
    add([this]() {
        settings_.uiScale = 1.0f;
        settings_.uiAutoScale = false;
        saveSettings(settings_);
    }, 4);
    const char* onlySection = std::getenv("NYREXVJ_UITEST_SECTION");
    const std::string wanted = onlySection != nullptr ? onlySection : "";
    struct Part {
        const char* name;
        size_t start;
        size_t end;
    };
    const Part parts[] = {
        {"light", lightStart, lightEnd},
        {"event", lightEnd, eventEnd},
        {"event-canvas", eventCanvasStart, eventCanvasEnd},
        {"scale-audit", scaleAuditStart, editorKeysStart},
        {"scale-plus", scalePlusStart, scalePlusEnd},
        {"resoport-notice", resoNoticeStart, resoNoticeEnd},
        {"resoport", resoConflictStart, resoportEnd},
        {"resoport-conflicts", resoConflictStart, resoConflictEnd},
        {"alpha-creator", alphaCreatorStart, alphaCreatorEnd},
        {"round4", round4Start, round4End},
        {"round5", round5Start, round5End},
        {"round6", round6Start, round6End},
        {"materials", materialsStart, materialsEnd},
        {"deck-cells", materialsEnd, deckCellsEnd},
        {"visual", deckCellsEnd, visualEnd},
        {"stream-out", streamStart, streamEnd},
        {"audio", audioStart, audioEnd},
        {"settings", settingsStart, settingsEnd},
        {"background", backgroundStart, backgroundEnd},
        {"nodes", nodesStart, nodesEnd},
        {"scene-stage", sceneStageStart, sceneStageEnd},
        {"timeline", timelineStart, timelineEnd},
        {"editor-keys", editorKeysStart, round4Start},
    };
    const auto find = [&parts](const std::string& name) {
        return std::find_if(std::begin(parts), std::end(parts), [&name](const Part& part) { return name == part.name; });
    };
    const size_t dots = wanted.find("..");
    const Part* first = find(wanted.substr(0, dots));
    const Part* last = dots == std::string::npos ? first : find(wanted.substr(dots + 2));
    if (first != std::end(parts) && last != std::end(parts) && first->start < last->end) {
        t.steps.erase(t.steps.begin() + static_cast<std::ptrdiff_t>(last->end), t.steps.end());
        t.steps.erase(t.steps.begin(), t.steps.begin() + static_cast<std::ptrdiff_t>(first->start));
    }
}

}
