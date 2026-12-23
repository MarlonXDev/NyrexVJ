#include "check.hpp"

#include "app/id_audit.hpp"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

namespace {

bool gMeasureFlag = false;

ImGuiContext* makeContext() {
    ImGuiContext* context = ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(1000.0f, 700.0f);
    io.DeltaTime = 1.0f / 60.0f;
    unsigned char* pixels = nullptr;
    int width = 0;
    int height = 0;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
    return context;
}

void runFrames(int frames, const std::function<void()>& body) {
    for (int i = 0; i < frames; ++i) {
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(800.0f, 600.0f), ImGuiCond_Always);
        ImGui::Begin("Probe", nullptr, ImGuiWindowFlags_MenuBar);
        body();
        ImGui::End();
        ImGui::Render();
    }
}

void testTwoButtons() {
    nvj::idaudit::reset();
    runFrames(1, []() {
        ImGui::Button("Fullscreen");
        ImGui::SameLine();
        ImGui::Button("Fullscreen");
    });
    const auto& found = nvj::idaudit::duplicates();
    CHECK(found.size() == 1);
    if (found.size() == 1) {
        CHECK(found[0].window == "Probe");
        CHECK(found[0].first == "Fullscreen");
        CHECK(found[0].second == "Fullscreen");
        CHECK(found[0].extraItems == 1);
        CHECK(found[0].frames == 1);
        CHECK(!nvj::idaudit::describe(found[0]).empty());
    }
    CHECK(nvj::idaudit::itemsSeen() >= 2);
    CHECK(nvj::idaudit::framesSeen() == 1);
}

void testAcrossFrames() {
    nvj::idaudit::reset();
    runFrames(5, []() {
        ImGui::Button("Same");
        ImGui::Button("Same");
        ImGui::Button("Same");
    });
    const auto& found = nvj::idaudit::duplicates();
    CHECK(found.size() == 1);
    if (found.size() == 1) {
        CHECK(found[0].frames == 5);
        CHECK(found[0].extraItems == 10);
    }
    CHECK(nvj::idaudit::framesSeen() == 5);
}

void testPushIdFixes() {
    nvj::idaudit::reset();
    runFrames(2, []() {
        ImGui::PushID("first");
        ImGui::Button("Fullscreen");
        ImGui::PopID();
        ImGui::SameLine();
        ImGui::PushID("second");
        ImGui::Button("Fullscreen");
        ImGui::PopID();
    });
    CHECK(nvj::idaudit::duplicates().empty());
}

void testLoopWithoutPushId() {
    nvj::idaudit::reset();
    const std::vector<std::string> names = {"Camera", "Camera", "Other"};
    runFrames(1, [&names]() {
        for (const std::string& name : names) {
            ImGui::Selectable(name.c_str());
        }
    });
    CHECK(nvj::idaudit::duplicates().size() == 1);
    nvj::idaudit::reset();
    runFrames(1, [&names]() {
        for (size_t i = 0; i < names.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));
            ImGui::Selectable(names[i].c_str());
            ImGui::PopID();
        }
    });
    CHECK(nvj::idaudit::duplicates().empty());
}

void testWindowsAreSeparate() {
    nvj::idaudit::reset();
    ImGui::NewFrame();
    for (const char* name : {"One", "Two"}) {
        ImGui::Begin(name);
        ImGui::Button("Open");
        ImGui::End();
    }
    ImGui::Render();
    CHECK(nvj::idaudit::duplicates().empty());

    nvj::idaudit::reset();
    ImGui::NewFrame();
    ImGui::Begin("Parent");
    ImGui::BeginChild("a", ImVec2(100.0f, 50.0f));
    ImGui::Button("Open");
    ImGui::EndChild();
    ImGui::BeginChild("b", ImVec2(100.0f, 50.0f));
    ImGui::Button("Open");
    ImGui::EndChild();
    ImGui::Button("Open");
    ImGui::End();
    ImGui::Render();
    CHECK(nvj::idaudit::duplicates().empty());

    nvj::idaudit::reset();
    ImGui::NewFrame();
    ImGui::Begin("Parent");
    ImGui::BeginChild("a", ImVec2(100.0f, 50.0f));
    ImGui::Button("Open");
    ImGui::Button("Open");
    ImGui::EndChild();
    ImGui::End();
    ImGui::Render();
    CHECK(nvj::idaudit::duplicates().size() == 1);
    if (nvj::idaudit::duplicates().size() == 1) {
        CHECK(nvj::idaudit::duplicates()[0].window.find("Parent") != std::string::npos);
    }
}

void testAllowDuplicate() {
    nvj::idaudit::reset();
    runFrames(1, []() {
        ImGui::PushItemFlag(ImGuiItemFlags_AllowDuplicateId, true);
        ImGui::Button("Twin");
        ImGui::Button("Twin");
        ImGui::PopItemFlag();
    });
    CHECK(nvj::idaudit::duplicates().empty());
}

void testNoFalsePositives() {
    nvj::idaudit::reset();
    static float value = 0.5f;
    static int number = 3;
    static bool flag = true;
    static char text[64] = "text";
    static char multi[256] = "multi\nline";
    static float color[4] = {0.2f, 0.4f, 0.6f, 1.0f};
    static float curve[8] = {1, 2, 3, 2, 1, 2, 3, 2};
    static int choice = 1;
    runFrames(6, []() {
        if (ImGui::BeginMenuBar()) {
            if (ImGui::BeginMenu("File")) {
                ImGui::MenuItem("Open");
                ImGui::MenuItem("Save", "Ctrl+S", &flag);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Edit")) {
                ImGui::MenuItem("Undo");
                ImGui::EndMenu();
            }
            ImGui::EndMenuBar();
        }
        ImGui::Button("Button");
        ImGui::SmallButton("Small");
        ImGui::ArrowButton("arrow", ImGuiDir_Left);
        ImGui::InvisibleButton("invisible", ImVec2(20.0f, 20.0f));
        ImGui::Checkbox("Check", &flag);
        ImGui::RadioButton("Radio A", &choice, 0);
        ImGui::RadioButton("Radio B", &choice, 1);
        ImGui::SliderFloat("Slider", &value, 0.0f, 1.0f);
        ImGui::DragFloat("Drag", &value, 0.01f);
        ImGui::DragInt("Drag int", &number);
        ImGui::InputInt("Input int", &number);
        ImGui::InputFloat("Input float", &value);
        ImGui::InputText("Text", text, sizeof(text));
        ImGui::InputTextMultiline("Multi", multi, sizeof(multi), ImVec2(200.0f, 60.0f));
        ImGui::ColorEdit4("Colour", color);
        ImGui::ColorButton("Swatch", ImVec4(1, 0, 0, 1));
        ImGui::PlotLines("Curve", curve, 8);
        ImGui::ProgressBar(0.3f);
        if (ImGui::BeginCombo("Combo", "one")) {
            ImGui::Selectable("one");
            ImGui::Selectable("two");
            ImGui::EndCombo();
        }
        if (ImGui::TreeNode("Tree")) {
            ImGui::Text("leaf");
            ImGui::TreePop();
        }
        if (ImGui::CollapsingHeader("Header")) {
            ImGui::Text("body");
        }
        if (ImGui::BeginTabBar("tabs")) {
            if (ImGui::BeginTabItem("Tab one")) {
                ImGui::Button("In tab one");
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Tab two")) {
                ImGui::Button("In tab two");
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        if (ImGui::BeginTable("table", 3, ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg, ImVec2(0.0f, 120.0f))) {
            ImGui::TableSetupColumn("A");
            ImGui::TableSetupColumn("B");
            ImGui::TableSetupColumn("C");
            ImGui::TableHeadersRow();
            for (int row = 0; row < 4; ++row) {
                ImGui::TableNextRow();
                for (int column = 0; column < 3; ++column) {
                    ImGui::TableSetColumnIndex(column);
                    ImGui::PushID(row * 3 + column);
                    ImGui::Button("cell");
                    ImGui::PopID();
                }
            }
            ImGui::EndTable();
        }
        if (ImGui::BeginListBox("List")) {
            ImGui::Selectable("a");
            ImGui::Selectable("b");
            ImGui::EndListBox();
        }
        ImGui::OpenPopup("popup");
        if (ImGui::BeginPopup("popup")) {
            ImGui::Button("In popup");
            ImGui::EndPopup();
        }
        ImGui::BeginChild("child", ImVec2(0.0f, 60.0f), ImGuiChildFlags_Borders);
        ImGui::Button("In child");
        ImGui::EndChild();
        ImGui::SetItemTooltip("tip");
    });
    for (const nvj::idaudit::Duplicate& duplicate : nvj::idaudit::duplicates()) {
        std::fprintf(stderr, "  unexpected: %s\n", nvj::idaudit::describe(duplicate).c_str());
    }
    CHECK(nvj::idaudit::duplicates().empty());
    CHECK(nvj::idaudit::itemsSeen() > 100);
}

void testOffCostsNothing() {
    nvj::idaudit::setActive(false);
    nvj::idaudit::reset();
    CHECK(!nvj::idaudit::active());
    CHECK(!ImGui::GetCurrentContext()->TestEngineHookItems);
    runFrames(3, []() {
        ImGui::Button("Fullscreen");
        ImGui::Button("Fullscreen");
    });
    CHECK(nvj::idaudit::itemsSeen() == 0);
    CHECK(nvj::idaudit::framesSeen() == 0);
    CHECK(nvj::idaudit::duplicates().empty());
    nvj::idaudit::setActive(true);
    CHECK(nvj::idaudit::active());
    CHECK(ImGui::GetCurrentContext()->TestEngineHookItems);
}

void testSummary() {
    nvj::idaudit::reset();
    runFrames(1, []() {
        ImGui::Button("A");
        ImGui::Button("A");
        ImGui::Button("B");
        ImGui::Button("B");
        ImGui::Button("C");
        ImGui::Button("C");
    });
    CHECK(nvj::idaudit::duplicates().size() == 3);
    const std::string summary = nvj::idaudit::summary(2);
    CHECK(summary.find("and 1 more") != std::string::npos);
    CHECK(nvj::idaudit::summary(10).find("window \"Probe\"") != std::string::npos);
    CHECK(nvj::idaudit::summary(0) == "and 3 more");
}

void testPlaces() {
    nvj::idaudit::reset();
    static char multi[64] = "one\ntwo";
    static float color[3] = {0.2f, 0.4f, 0.6f};
    runFrames(3, []() {
        ImGui::Button("Open##first");
        ImGui::InputTextMultiline("##lines", multi, sizeof(multi), ImVec2(200.0f, 60.0f));
        ImGui::ColorEdit3("##colour", color);
        ImGui::Button("Open##second");
    });
    CHECK(nvj::idaudit::placesOf("##lines").size() == 1);
    CHECK(nvj::idaudit::placesOf("##lines", "Probe").size() == 1);
    CHECK(nvj::idaudit::placesOf("##lines", "Elsewhere").empty());
    CHECK(nvj::idaudit::placesOf("##X", "Probe").size() == 1);
    CHECK(nvj::idaudit::placesOf("Nothing").empty());
    const std::vector<nvj::idaudit::Place> open = nvj::idaudit::placesOf("Open", "Probe");
    CHECK(open.size() == 2);
    if (open.size() == 2) {
        CHECK(open[0].y < open[1].y);
        CHECK(open[0].window == "Probe");
    }
    CHECK(nvj::idaudit::placesOf("Open##second").size() == 1);
    CHECK(nvj::idaudit::duplicates().empty());
}

double percentile(std::vector<double>& values, double fraction) {
    std::sort(values.begin(), values.end());
    const size_t index = std::min(values.size() - 1, static_cast<size_t>(fraction * static_cast<double>(values.size())));
    return values[index];
}

void measureFrames(const char* label, bool active) {
    nvj::idaudit::setActive(active);
    nvj::idaudit::reset();
    std::vector<double> milliseconds;
    for (int i = 0; i < 2200; ++i) {
        const auto start = std::chrono::steady_clock::now();
        runFrames(1, []() {
            for (int row = 0; row < 400; ++row) {
                ImGui::PushID(row);
                ImGui::Button("Button");
                ImGui::SameLine();
                ImGui::Checkbox("Check", &gMeasureFlag);
                ImGui::PopID();
            }
        });
        milliseconds.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    }
    milliseconds.erase(milliseconds.begin(), milliseconds.begin() + 200);
    const double p50 = percentile(milliseconds, 0.50);
    const double p95 = percentile(milliseconds, 0.95);
    const double p99 = percentile(milliseconds, 0.99);
    std::printf("audit %-8s: 2000 frames of 800 items, build and render of the draw lists without a graphics card, p50 %.3f ms, p95 %.3f ms, p99 %.3f ms (software number on this computer)\n", nvj::idaudit::compiledIn() ? label : "no hooks", p50, p95, p99);
}

void reportCost() {
    const char* value = std::getenv("NYREXVJ_AUDIT_COST");
    if (value == nullptr || value[0] != '1') {
        return;
    }
    measureFrames("off", false);
    measureFrames("on", true);
    measureFrames("off", false);
    nvj::idaudit::setActive(true);
}

}

int main() {
    if (!nvj::idaudit::compiledIn()) {
        std::printf("the Dear ImGui hooks are not compiled into this build, the audit is not available: skipped\n");
        CHECK(!nvj::idaudit::active());
        nvj::idaudit::setActive(true);
        CHECK(!nvj::idaudit::active());
        ImGuiContext* plain = makeContext();
        reportCost();
        ImGui::DestroyContext(plain);
        return testing::finish();
    }
    ImGuiContext* context = makeContext();
    nvj::idaudit::attach(context, true);
    testTwoButtons();
    testAcrossFrames();
    testPushIdFixes();
    testLoopWithoutPushId();
    testWindowsAreSeparate();
    testAllowDuplicate();
    testNoFalsePositives();
    testOffCostsNothing();
    testSummary();
    testPlaces();
    reportCost();
    ImGui::DestroyContext(context);
    return testing::finish();
}
