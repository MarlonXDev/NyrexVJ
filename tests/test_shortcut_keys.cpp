#include "check.hpp"

#include "app/shortcut_keys.hpp"
#include "core/shortcuts.hpp"
#include "render/output_keys.hpp"

#include <GLFW/glfw3.h>
#include <imgui.h>

#include <functional>
#include <set>
#include <string>
#include <vector>

namespace {

namespace sc = nvj::shortcuts;

ImGuiContext* makeContext() {
    ImGuiContext* context = ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(800.0f, 600.0f);
    io.DeltaTime = 1.0f / 60.0f;
    io.ConfigInputTrickleEventQueue = false;
    io.ConfigMacOSXBehaviors = false;
    unsigned char* pixels = nullptr;
    int width = 0;
    int height = 0;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
    return context;
}

void frame(const std::function<void()>& body) {
    ImGui::NewFrame();
    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(400.0f, 300.0f), ImGuiCond_Always);
    ImGui::Begin("Probe");
    if (body) {
        body();
    }
    ImGui::End();
    ImGui::Render();
}

void release(ImGuiKey key, bool ctrl, bool shift, bool alt) {
    ImGuiIO& io = ImGui::GetIO();
    io.AddKeyEvent(key, false);
    if (ctrl) {
        io.AddKeyEvent(ImGuiMod_Ctrl, false);
    }
    if (shift) {
        io.AddKeyEvent(ImGuiMod_Shift, false);
    }
    if (alt) {
        io.AddKeyEvent(ImGuiMod_Alt, false);
    }
    frame(nullptr);
}

bool tap(ImGuiKey key, bool ctrl, bool shift, bool alt, const std::function<bool()>& query) {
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
    bool result = false;
    frame([&]() { result = query(); });
    release(key, ctrl, shift, alt);
    return result;
}

bool editorTap(sc::Action action, ImGuiKey key, bool ctrl = false, bool shift = false, bool alt = false, bool repeat = false) {
    return tap(key, ctrl, shift, alt, [&]() { return nvj::editorShortcutPressed(action, repeat); });
}

void testKeyMapping() {
    std::set<int> seen;
    for (const std::string& name : sc::keyNames()) {
        const ImGuiKey key = nvj::imguiKeyFor(name);
        CHECK(key != ImGuiKey_None);
        CHECK(seen.insert(static_cast<int>(key)).second);
    }
    CHECK(nvj::imguiKeyFor("Delete") == ImGuiKey_Delete);
    CHECK(nvj::imguiKeyFor("Backspace") == ImGuiKey_Backspace);
    CHECK(nvj::imguiKeyFor("Enter") == ImGuiKey_Enter);
    CHECK(nvj::imguiKeyFor("Tab") == ImGuiKey_Tab);
    CHECK(nvj::imguiKeyFor("Left") == ImGuiKey_LeftArrow);
    CHECK(nvj::imguiKeyFor("Right") == ImGuiKey_RightArrow);
    CHECK(nvj::imguiKeyFor("Up") == ImGuiKey_UpArrow);
    CHECK(nvj::imguiKeyFor("Down") == ImGuiKey_DownArrow);
    CHECK(nvj::imguiKeyFor("Escape") == ImGuiKey_None);
    CHECK(nvj::imguiKeyFor("LeftArrow") == ImGuiKey_None);
    CHECK(nvj::imguiKeyFor("") == ImGuiKey_None);
}

void testBindingPressed() {
    const sc::Binding ctrlK{"K", true, false, false};
    const auto query = [&]() { return nvj::bindingPressed(ctrlK, false); };
    CHECK(tap(ImGuiKey_K, true, false, false, query));
    CHECK(!tap(ImGuiKey_K, false, false, false, query));
    CHECK(!tap(ImGuiKey_K, true, true, false, query));
    CHECK(!tap(ImGuiKey_K, true, false, true, query));
    CHECK(!tap(ImGuiKey_J, true, false, false, query));
    CHECK(!tap(ImGuiKey_K, false, true, false, query));
    CHECK(!tap(ImGuiKey_K, false, false, true, query));
    CHECK(!tap(ImGuiKey_K, true, true, true, query));

    const sc::Binding plain{"Delete", false, false, false};
    const auto plainQuery = [&]() { return nvj::bindingPressed(plain, false); };
    CHECK(tap(ImGuiKey_Delete, false, false, false, plainQuery));
    CHECK(!tap(ImGuiKey_Delete, false, true, false, plainQuery));
    CHECK(!tap(ImGuiKey_Delete, true, false, false, plainQuery));
    CHECK(!tap(ImGuiKey_Backspace, false, false, false, plainQuery));

    const auto emptyQuery = []() { return nvj::bindingPressed(sc::Binding{}, false); };
    CHECK(!tap(ImGuiKey_K, false, false, false, emptyQuery));
    const auto unknownQuery = []() { return nvj::bindingPressed(sc::Binding{"Nope", false, false, false}, false); };
    CHECK(!tap(ImGuiKey_K, false, false, false, unknownQuery));

    const sc::Binding enter{"Enter", true, false, false};
    const auto enterQuery = [&]() { return nvj::bindingPressed(enter, true); };
    CHECK(tap(ImGuiKey_Enter, true, false, false, enterQuery));
    CHECK(tap(ImGuiKey_KeypadEnter, true, false, false, enterQuery));
    CHECK(!tap(ImGuiKey_Enter, false, false, false, enterQuery));
    const sc::Binding arrow{"Left", false, false, false};
    const auto arrowQuery = [&]() { return nvj::bindingPressed(arrow, true); };
    CHECK(tap(ImGuiKey_LeftArrow, false, false, false, arrowQuery));
    CHECK(!tap(ImGuiKey_RightArrow, false, false, false, arrowQuery));
}

void testRepeat() {
    ImGuiIO& io = ImGui::GetIO();
    const sc::Binding equal{"Equal", false, false, false};
    int single = 0;
    int repeating = 0;
    io.AddKeyEvent(ImGuiKey_Equal, true);
    for (int i = 0; i < 60; ++i) {
        frame([&]() {
            single += nvj::bindingPressed(equal, false) ? 1 : 0;
            repeating += nvj::bindingPressed(equal, true) ? 1 : 0;
        });
    }
    release(ImGuiKey_Equal, false, false, false);
    CHECK(single == 1);
    CHECK(repeating >= 8 && repeating <= 20);
}

void testEditorShortcuts() {
    nvj::bindShortcutTable(nullptr, nullptr);
    using sc::Action;
    CHECK(editorTap(Action::NodeDelete, ImGuiKey_Delete));
    CHECK(editorTap(Action::NodeDeleteAlt, ImGuiKey_Backspace));
    CHECK(!editorTap(Action::NodeDelete, ImGuiKey_Backspace));
    CHECK(!editorTap(Action::NodeDelete, ImGuiKey_Delete, false, true));
    CHECK(editorTap(Action::NodeUndo, ImGuiKey_Z, true));
    CHECK(editorTap(Action::GraphUndo, ImGuiKey_Z, true));
    CHECK(editorTap(Action::TimelineUndo, ImGuiKey_Z, true));
    CHECK(editorTap(Action::CreatorUndo, ImGuiKey_Z, true, false, false, true));
    CHECK(!editorTap(Action::NodeUndo, ImGuiKey_Z, true, true));
    CHECK(!editorTap(Action::NodeRedo, ImGuiKey_Z, true, true));
    CHECK(editorTap(Action::NodeRedo, ImGuiKey_Y, true));
    CHECK(editorTap(Action::NodeZoomIn, ImGuiKey_Equal, false, false, false, true));
    CHECK(!editorTap(Action::NodeZoomIn, ImGuiKey_Equal, true, false, false, true));
    CHECK(editorTap(Action::NodeZoomReset, ImGuiKey_0));
    CHECK(!editorTap(Action::NodeZoomReset, ImGuiKey_0, true));
    CHECK(editorTap(Action::GraphFit, ImGuiKey_F));
    CHECK(!editorTap(Action::GraphFit, ImGuiKey_F, false, true));
    CHECK(editorTap(Action::TimelinePlay, ImGuiKey_Space));
    CHECK(editorTap(Action::TimelineStop, ImGuiKey_Home));
    CHECK(editorTap(Action::ShaderSave, ImGuiKey_S, true));
    CHECK(!editorTap(Action::ShaderSave, ImGuiKey_S, true, true));
    CHECK(editorTap(Action::ShaderCompile, ImGuiKey_F5));
    CHECK(!editorTap(Action::ShaderCompile, ImGuiKey_F5, true));
    CHECK(editorTap(Action::ShaderCompileAlt, ImGuiKey_Enter, true, false, false, true));
    CHECK(editorTap(Action::ShaderCompileAlt, ImGuiKey_KeypadEnter, true, false, false, true));
    CHECK(!editorTap(Action::ShaderCompileAlt, ImGuiKey_Enter, false, false, false, true));
    CHECK(editorTap(Action::PixelmapLeft, ImGuiKey_LeftArrow, false, false, false, true));
    CHECK(!editorTap(Action::PixelmapLeft, ImGuiKey_LeftArrow, false, true, false, true));
    CHECK(editorTap(Action::PixelmapSelectAll, ImGuiKey_A, true, false, false, true));

    CHECK(tap(ImGuiKey_Z, true, true, false, []() { return nvj::fixedRedoPressed(); }));
    CHECK(!tap(ImGuiKey_Z, true, false, false, []() { return nvj::fixedRedoPressed(); }));
    CHECK(!tap(ImGuiKey_Z, true, true, true, []() { return nvj::fixedRedoPressed(); }));
    CHECK(!tap(ImGuiKey_Y, true, true, false, []() { return nvj::fixedRedoPressed(); }));

    sc::Table table;
    CHECK(table.set(Action::NodeCopy, sc::Binding{"C", true, true, false}).ok);
    CHECK(table.set(Action::NodeDelete, sc::Binding{}).ok);
    CHECK(table.set(Action::PixelmapDelete, sc::Binding{"X", false, false, false}).ok);
    int capture = -1;
    nvj::bindShortcutTable(&table, &capture);
    CHECK(!editorTap(Action::NodeCopy, ImGuiKey_C, true));
    CHECK(editorTap(Action::NodeCopy, ImGuiKey_C, true, true));
    CHECK(!editorTap(Action::NodeDelete, ImGuiKey_Delete));
    CHECK(editorTap(Action::NodeDeleteAlt, ImGuiKey_Backspace));
    CHECK(editorTap(Action::PixelmapDelete, ImGuiKey_X, false, false, false, true));
    CHECK(!editorTap(Action::PixelmapDelete, ImGuiKey_Delete, false, false, false, true));
    capture = static_cast<int>(Action::Blackout);
    CHECK(!editorTap(Action::NodeCopy, ImGuiKey_C, true, true));
    CHECK(!editorTap(Action::NodeDeleteAlt, ImGuiKey_Backspace));
    capture = -1;
    CHECK(editorTap(Action::NodeCopy, ImGuiKey_C, true, true));
    CHECK(nvj::editorShortcutText(Action::NodeCopy) == "Ctrl+Shift+C");
    CHECK(nvj::editorShortcutText(Action::NodeDelete).empty());
    CHECK(nvj::editorShortcutHint(Action::NodeDelete).empty());
    CHECK(nvj::editorShortcutHint(Action::NodeCopy).find("Ctrl+Shift+C") != std::string::npos);
    nvj::bindShortcutTable(nullptr, nullptr);
    CHECK(nvj::editorShortcutText(Action::NodeCopy) == "Ctrl+C");
    CHECK(editorTap(Action::NodeCopy, ImGuiKey_C, true));
}

void testNavigationKeysStayWithTheFocusRing() {
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    const auto navigation = [&](const sc::Binding& binding, bool visible) {
        io.AddKeyEvent(nvj::imguiKeyFor(binding.key), true);
        if (binding.ctrl) {
            io.AddKeyEvent(ImGuiMod_Ctrl, true);
        }
        bool result = false;
        frame([&]() {
            io.NavActive = visible;
            io.NavVisible = visible;
            result = nvj::bindingPressed(binding, false);
        });
        release(nvj::imguiKeyFor(binding.key), binding.ctrl, false, false);
        return result;
    };
    CHECK(!navigation(sc::Binding{"Space", false, false, false}, true));
    CHECK(!navigation(sc::Binding{"Enter", false, false, false}, true));
    CHECK(!navigation(sc::Binding{"Tab", false, false, false}, true));
    CHECK(!navigation(sc::Binding{"Left", false, false, false}, true));
    CHECK(!navigation(sc::Binding{"Down", false, false, false}, true));
    CHECK(navigation(sc::Binding{"Space", false, false, false}, false));
    CHECK(navigation(sc::Binding{"Left", false, false, false}, false));
    CHECK(navigation(sc::Binding{"Delete", false, false, false}, true));
    CHECK(navigation(sc::Binding{"Backspace", false, false, false}, true));
    CHECK(!navigation(sc::Binding{"Home", false, false, false}, true));
    CHECK(!navigation(sc::Binding{"End", false, false, false}, true));
    CHECK(!navigation(sc::Binding{"PageDown", false, false, false}, true));
    CHECK(!navigation(sc::Binding{"PageUp", false, false, false}, true));
    CHECK(navigation(sc::Binding{"PageDown", false, false, false}, false));
    CHECK(navigation(sc::Binding{"PageDown", true, false, false}, true));
    CHECK(navigation(sc::Binding{"Space", true, false, false}, true));
    CHECK(navigation(sc::Binding{"Left", true, false, false}, true));
    io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableKeyboard;
    CHECK(navigation(sc::Binding{"Space", false, false, false}, true));
    CHECK(navigation(sc::Binding{"Left", false, false, false}, true));
}

struct SeenKey {
    int key;
    bool down;
    int mods;
};

std::vector<SeenKey> seenKeys;

void seeKey(int key, int, bool down, int mods) {
    seenKeys.push_back({key, down, mods});
}

bool sawLast(int key, bool down, int mods) {
    return !seenKeys.empty() && seenKeys.back().key == key && seenKeys.back().down == down && seenKeys.back().mods == mods;
}

void testKeysWhileMinimised() {
    ImGuiIO& io = ImGui::GetIO();
    sc::Table table;
    frame(nullptr);
    CHECK(nvj::takeKeysWhileMinimised(table).empty());
    const auto tap = [&io](ImGuiKey key, bool ctrl, bool shift) {
        io.AddKeyEvent(ImGuiMod_Ctrl, ctrl);
        io.AddKeyEvent(ImGuiMod_Shift, shift);
        io.AddKeyEvent(key, true);
        io.AddKeyEvent(key, false);
        io.AddKeyEvent(ImGuiMod_Ctrl, false);
        io.AddKeyEvent(ImGuiMod_Shift, false);
    };
    tap(ImGuiKey_B, true, true);
    tap(ImGuiKey_B, false, false);
    tap(ImGuiKey_1, false, false);
    tap(ImGuiKey_E, true, true);
    tap(ImGuiKey_B, true, true);
    CHECK((nvj::takeKeysWhileMinimised(table) == std::vector<sc::Action>{sc::Action::BlackoutAnywhere, sc::Action::EmergencyAnywhere, sc::Action::BlackoutAnywhere}));
    CHECK(nvj::takeKeysWhileMinimised(table).empty());
    bool late = false;
    for (int i = 0; i < 4; ++i) {
        frame([&]() { late = late || ImGui::IsKeyPressed(ImGuiKey_B, false) || ImGui::IsKeyPressed(ImGuiKey_1, false) || ImGui::IsKeyDown(ImGuiKey_E); });
    }
    CHECK(!late);

    io.AddKeyEvent(ImGuiMod_Ctrl, true);
    CHECK(nvj::takeKeysWhileMinimised(table).empty());
    io.AddKeyEvent(ImGuiMod_Ctrl, true);
    io.AddKeyEvent(ImGuiMod_Shift, true);
    io.AddKeyEvent(ImGuiKey_B, true);
    CHECK(nvj::takeKeysWhileMinimised(table).size() == 1);
    table.set(sc::Action::BlackoutAnywhere, sc::Binding{"F12", false, false, false});
    tap(ImGuiKey_B, true, true);
    CHECK(nvj::takeKeysWhileMinimised(table).empty());
    tap(ImGuiKey_F12, false, false);
    CHECK(nvj::takeKeysWhileMinimised(table).size() == 1);
    frame(nullptr);

    table = sc::Table();
    const auto pressInOutput = [&tap](ImGuiKey key, bool ctrl, bool shift) {
        tap(key, ctrl, shift);
        nvj::noteOutputPress(key, ctrl, shift, false);
    };
    pressInOutput(ImGuiKey_B, false, false);
    pressInOutput(ImGuiKey_F, true, true);
    pressInOutput(ImGuiKey_PageDown, true, false);
    pressInOutput(ImGuiKey_B, true, true);
    pressInOutput(ImGuiKey_1, false, false);
    pressInOutput(ImGuiKey_S, true, false);
    CHECK((nvj::takeKeysWhileMinimised(table) == std::vector<sc::Action>{sc::Action::BlackoutAnywhere, sc::Action::Blackout, sc::Action::StillPicture, sc::Action::NextDj}));
    CHECK(nvj::takeKeysWhileMinimised(table).empty());
    late = false;
    for (int i = 0; i < 4; ++i) {
        frame([&]() { late = late || ImGui::IsKeyPressed(ImGuiKey_B, false) || ImGui::IsKeyPressed(ImGuiKey_F, false) || ImGui::IsKeyPressed(ImGuiKey_PageDown, false); });
    }
    CHECK(!late);

    nvj::noteOutputPress(ImGuiKey_B, false, false, false);
    frame(nullptr);
    CHECK(nvj::takeKeysWhileMinimised(table).empty());
    for (int i = 0; i < 100; ++i) {
        nvj::noteOutputPress(ImGuiKey_B, false, false, false);
    }
    CHECK(nvj::takeKeysWhileMinimised(table).size() == 32);
    frame(nullptr);
}

nvj::KeyBinding controlKey(const char* name, bool ctrl, bool shift) {
    nvj::KeyBinding key;
    key.key = name;
    key.ctrl = ctrl;
    key.shift = shift;
    key.target = "layer/1/opacity";
    return key;
}

void testKeysOnControls() {
    sc::Table table;
    CHECK(nvj::shortcutOnKey(table, controlKey("B", false, false)) == static_cast<int>(sc::Action::Blackout));
    CHECK(nvj::shortcutOnKey(table, controlKey("RightArrow", true, false)) == static_cast<int>(sc::Action::NextColumn));
    CHECK(nvj::shortcutOnKey(table, controlKey("1", false, false)) == static_cast<int>(sc::Action::TriggerColumn1));
    CHECK(nvj::shortcutOnKey(table, controlKey("B", false, true)) == -1);
    CHECK(nvj::shortcutOnKey(table, controlKey("Keypad1", false, false)) == -1);
    CHECK(nvj::shortcutOnKey(table, controlKey("G", false, false)) == -1);
    CHECK(nvj::shortcutOnKey(table, controlKey("", false, false)) == -1);

    CHECK(nvj::leaveKeysToControls(table, {}).empty());
    const std::vector<nvj::KeyBinding> keys = {controlKey("E", true, false), controlKey("Delete", false, false), controlKey("PageDown", true, false), controlKey("B", false, false), controlKey("1", false, false), controlKey("L", true, false)};
    const std::vector<sc::Action> left = nvj::leaveKeysToControls(table, keys);
    CHECK((left == std::vector<sc::Action>{sc::Action::PrepareDeck, sc::Action::ClearCells, sc::Action::NextDj}));
    CHECK(table.get(sc::Action::PrepareDeck).empty() && table.get(sc::Action::ClearCells).empty() && table.get(sc::Action::NextDj).empty());
    CHECK(table.get(sc::Action::Blackout).key == "B" && table.get(sc::Action::TriggerColumn1).key == "1");
    CHECK(table.get(sc::Action::PreviousDj).key == "PageUp");
    CHECK(nvj::leaveKeysToControls(table, keys).empty());

    sc::Table own;
    own.set(sc::Action::PrepareDeck, sc::Binding{});
    CHECK(own.set(sc::Action::TakeDeck, sc::Binding{"E", true, false, false}).ok);
    CHECK(nvj::leaveKeysToControls(own, {controlKey("E", true, false)}).empty());
    CHECK(own.get(sc::Action::TakeDeck).key == "E");
}

void testOutputKeys() {
    int first = 0;
    int second = 0;
    GLFWwindow* one = reinterpret_cast<GLFWwindow*>(&first);
    GLFWwindow* two = reinterpret_cast<GLFWwindow*>(&second);
    nvj::outputKeyEvent(one, GLFW_KEY_B, 56, GLFW_PRESS, 0);
    CHECK(seenKeys.empty());

    nvj::setOutputKeyReceiver(&seeKey);
    nvj::outputKeyEvent(one, GLFW_KEY_B, 56, GLFW_RELEASE, 0);
    nvj::outputKeyEvent(one, GLFW_KEY_B, 56, GLFW_REPEAT, 0);
    CHECK(seenKeys.empty());

    nvj::outputKeyEvent(one, GLFW_KEY_LEFT_CONTROL, 37, GLFW_PRESS, 0);
    CHECK(sawLast(GLFW_KEY_LEFT_CONTROL, true, GLFW_MOD_CONTROL));
    nvj::outputKeyEvent(one, GLFW_KEY_RIGHT_SHIFT, 62, GLFW_PRESS, GLFW_MOD_CONTROL);
    CHECK(sawLast(GLFW_KEY_RIGHT_SHIFT, true, GLFW_MOD_CONTROL | GLFW_MOD_SHIFT));
    nvj::outputKeyEvent(one, GLFW_KEY_B, 56, GLFW_PRESS, GLFW_MOD_CONTROL | GLFW_MOD_SHIFT);
    CHECK(sawLast(GLFW_KEY_B, true, GLFW_MOD_CONTROL | GLFW_MOD_SHIFT));
    nvj::outputKeyEvent(one, GLFW_KEY_B, 56, GLFW_RELEASE, GLFW_MOD_CONTROL | GLFW_MOD_SHIFT);
    CHECK(sawLast(GLFW_KEY_B, false, GLFW_MOD_CONTROL | GLFW_MOD_SHIFT));
    nvj::outputKeyEvent(one, GLFW_KEY_LEFT_CONTROL, 37, GLFW_RELEASE, GLFW_MOD_CONTROL | GLFW_MOD_SHIFT);
    CHECK(sawLast(GLFW_KEY_LEFT_CONTROL, false, GLFW_MOD_SHIFT));

    nvj::outputKeyEvent(two, GLFW_KEY_D, 40, GLFW_PRESS, GLFW_MOD_ALT);
    CHECK(sawLast(GLFW_KEY_D, true, GLFW_MOD_ALT | GLFW_MOD_SHIFT));
    seenKeys.clear();
    nvj::releaseOutputKeys(one);
    CHECK(seenKeys.size() == 1 && sawLast(GLFW_KEY_RIGHT_SHIFT, false, 0));
    nvj::releaseOutputKeys(one);
    CHECK(seenKeys.size() == 1);
    nvj::releaseOutputKeys(two);
    CHECK(seenKeys.size() == 2 && sawLast(GLFW_KEY_D, false, 0));

    nvj::outputKeyEvent(two, GLFW_KEY_D, 40, GLFW_PRESS, 0);
    nvj::setOutputKeyReceiver(nullptr);
    seenKeys.clear();
    nvj::releaseOutputKeys(two);
    nvj::outputKeyEvent(two, GLFW_KEY_D, 40, GLFW_RELEASE, 0);
    CHECK(seenKeys.empty());
}

}

int main() {
    testOutputKeys();
    ImGuiContext* context = makeContext();
    testKeyMapping();
    testBindingPressed();
    testRepeat();
    testEditorShortcuts();
    testNavigationKeysStayWithTheFocusRing();
    testKeysWhileMinimised();
    testKeysOnControls();
    ImGui::DestroyContext(context);
    return testing::finish();
}
