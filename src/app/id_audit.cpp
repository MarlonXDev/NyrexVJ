#include "app/id_audit.hpp"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <map>
#include <unordered_map>
#include <utility>

namespace nvj::idaudit {

namespace {

struct Seen {
    std::uint32_t labelOffset = 0;
    std::uint32_t labelLength = 0;
    bool allowDuplicate = false;
    int x = 0;
    int y = 0;
    float middleX = 0.0f;
    float middleY = 0.0f;
    float right = 0.0f;
};

struct State {
    bool active = false;
    LabelObserver observer = nullptr;
    long long frame = -1;
    std::unordered_map<std::uint64_t, Seen> seen;
    std::string labels;
    std::uint64_t lastKey = 0;
    bool lastValid = false;
    bool lastIsDuplicate = false;
    size_t lastDuplicate = 0;
    long long lastCountedFrame = -1;
    std::vector<Duplicate> found;
    std::map<std::pair<std::string, unsigned int>, size_t> foundIndex;
    std::vector<long long> foundLastFrame;
    unsigned long long items = 0;
    unsigned long long frames = 0;
};

State& state() {
    static State instance;
    return instance;
}

std::uint64_t keyOf(unsigned int windowId, unsigned int id) {
    return (static_cast<std::uint64_t>(windowId) << 32) | id;
}

std::string labelOf(const State& s, const Seen& seen) {
    return seen.labelLength == 0 ? std::string() : s.labels.substr(seen.labelOffset, seen.labelLength);
}

}

bool compiledIn() {
#ifdef IMGUI_ENABLE_TEST_ENGINE
    return true;
#else
    return false;
#endif
}

void attach(ImGuiContext* context, bool on) {
    State& s = state();
    s.active = on && compiledIn();
    if (context != nullptr) {
        context->TestEngineHookItems = s.active || s.observer != nullptr;
    }
    s.frame = -1;
    s.seen.clear();
    s.labels.clear();
    s.lastValid = false;
}

void setActive(bool on) {
    attach(ImGui::GetCurrentContext(), on);
}

bool active() {
    return state().active;
}

void observeLabels(LabelObserver observer) {
    State& s = state();
    s.observer = compiledIn() ? observer : nullptr;
    if (ImGuiContext* context = ImGui::GetCurrentContext()) {
        context->TestEngineHookItems = s.active || s.observer != nullptr;
    }
}

void reset() {
    State& s = state();
    s.frame = -1;
    s.seen.clear();
    s.labels.clear();
    s.lastValid = false;
    s.found.clear();
    s.foundIndex.clear();
    s.foundLastFrame.clear();
    s.items = 0;
    s.frames = 0;
}

const std::vector<Duplicate>& duplicates() {
    return state().found;
}

unsigned long long itemsSeen() {
    return state().items;
}

unsigned long long framesSeen() {
    return state().frames;
}

std::vector<Place> placesOf(const std::string& label, const std::string& window) {
    const State& s = state();
    std::vector<Place> places;
    for (const auto& [key, seen] : s.seen) {
        const std::string text = labelOf(s, seen);
        if (text != label && text.substr(0, text.find("##")) != label) {
            continue;
        }
        const ImGuiWindow* owner = ImGui::FindWindowByID(static_cast<ImGuiID>(key >> 32));
        if (owner != nullptr && std::string(owner->Name).find(window) != std::string::npos) {
            places.push_back({owner->Name, seen.middleX, seen.middleY});
        }
    }
    std::sort(places.begin(), places.end(), [](const Place& a, const Place& b) { return a.y != b.y ? a.y < b.y : a.x < b.x; });
    return places;
}

std::vector<std::string> labelsPast(unsigned int window, float right) {
    const State& s = state();
    ImGuiWindow* owner = ImGui::FindWindowByID(window);
    const std::uint64_t bar = owner != nullptr ? keyOf(window, ImGui::GetWindowScrollbarID(owner, ImGuiAxis_Y)) : 0;
    std::vector<std::string> labels;
    for (const auto& [key, seen] : s.seen) {
        if (static_cast<unsigned int>(key >> 32) == window && key != bar && seen.right > right) {
            const std::string label = seen.labelLength > 0 ? labelOf(s, seen) : "the item at " + std::to_string(seen.x) + "," + std::to_string(seen.y);
            labels.push_back(label + " (" + std::to_string(static_cast<int>(seen.right - right)) + ")");
        }
    }
    std::sort(labels.begin(), labels.end());
    return labels;
}

std::string describe(const Duplicate& duplicate) {
    char head[160];
    std::snprintf(head, sizeof(head), "id 0x%08X, %d extra item(s) in %d frame(s), first in frame %lld, at %d,%d and %d,%d in the window", duplicate.id, duplicate.extraItems, duplicate.frames, duplicate.firstFrame, duplicate.firstX, duplicate.firstY, duplicate.secondX, duplicate.secondY);
    std::string text = "window \"" + duplicate.window + "\", \"" + duplicate.first + "\"";
    if (!duplicate.second.empty() && duplicate.second != duplicate.first) {
        text += " and \"" + duplicate.second + "\"";
    }
    return text + " (" + head + ")";
}

std::string summary(size_t limit) {
    const State& s = state();
    std::string text;
    size_t shown = 0;
    for (const Duplicate& duplicate : s.found) {
        if (shown >= limit) {
            text += (text.empty() ? "" : "; ") + std::string("and ") + std::to_string(s.found.size() - shown) + " more";
            break;
        }
        if (shown > 0) {
            text += "; ";
        }
        text += describe(duplicate);
        ++shown;
    }
    return text;
}

}

#ifdef IMGUI_ENABLE_TEST_ENGINE

namespace {

void onItem(ImGuiContext* context, ImGuiID id, const ImRect& bounds, const ImGuiLastItemData* data) {
    using namespace nvj::idaudit;
    State& s = state();
    if (!s.active) {
        return;
    }
    ++s.items;
    const long long frame = context->FrameCount;
    if (frame != s.frame) {
        s.frame = frame;
        s.seen.clear();
        s.labels.clear();
        ++s.frames;
    }
    s.lastValid = false;
    const ImGuiWindow* window = context->CurrentWindow;
    if (window == nullptr || id == 0 || id == window->ID || context->WithinEndChildID != 0) {
        return;
    }
    const bool allow = data != nullptr && (data->ItemFlags & ImGuiItemFlags_AllowDuplicateId) != 0;
    const std::uint64_t key = keyOf(window->ID, id);
    const auto inserted = s.seen.try_emplace(key);
    s.lastKey = key;
    s.lastValid = true;
    s.lastIsDuplicate = false;
    Seen& seen = inserted.first->second;
    const int boundsX = static_cast<int>(bounds.Min.x - window->Pos.x + window->Scroll.x);
    const int boundsY = static_cast<int>(bounds.Min.y - window->Pos.y + window->Scroll.y);
    if (inserted.second) {
        seen.allowDuplicate = allow;
        seen.x = boundsX;
        seen.y = boundsY;
        seen.middleX = (bounds.Min.x + bounds.Max.x) * 0.5f;
        seen.middleY = (bounds.Min.y + bounds.Max.y) * 0.5f;
        seen.right = bounds.Max.x;
        return;
    }
    if (allow || seen.allowDuplicate) {
        s.lastValid = false;
        return;
    }
    const std::pair<std::string, unsigned int> name(window->Name != nullptr ? window->Name : "", id);
    auto found = s.foundIndex.find(name);
    if (found == s.foundIndex.end()) {
        Duplicate entry;
        entry.window = name.first;
        entry.id = id;
        entry.first = labelOf(s, seen);
        entry.firstFrame = frame;
        entry.firstX = seen.x;
        entry.firstY = seen.y;
        entry.secondX = boundsX;
        entry.secondY = boundsY;
        s.found.push_back(entry);
        s.foundLastFrame.push_back(-1);
        found = s.foundIndex.emplace(name, s.found.size() - 1).first;
    }
    Duplicate& entry = s.found[found->second];
    ++entry.extraItems;
    if (s.foundLastFrame[found->second] != frame) {
        s.foundLastFrame[found->second] = frame;
        ++entry.frames;
    }
    s.lastIsDuplicate = true;
    s.lastDuplicate = found->second;
}

}

void ImGuiTestEngineHook_ItemAdd(ImGuiContext* context, ImGuiID id, const ImRect& bounds, const ImGuiLastItemData* data) {
    onItem(context, id, bounds, data);
}

void ImGuiTestEngineHook_ItemInfo(ImGuiContext* context, ImGuiID id, const char* label, ImGuiItemStatusFlags) {
    using namespace nvj::idaudit;
    State& s = state();
    if (s.observer != nullptr && label != nullptr) {
        s.observer(label);
    }
    if (!s.active || label == nullptr) {
        return;
    }
    const bool last = s.lastValid && (s.lastKey & 0xFFFFFFFFull) == id;
    if (last && s.lastIsDuplicate) {
        Duplicate& entry = s.found[s.lastDuplicate];
        if (entry.second.empty()) {
            entry.second = label;
        }
        return;
    }
    if (!last && (context->CurrentWindow == nullptr || context->FrameCount != s.frame)) {
        return;
    }
    const auto it = s.seen.find(last ? s.lastKey : keyOf(context->CurrentWindow->ID, id));
    if (it != s.seen.end() && it->second.labelLength == 0) {
        const std::string text(label);
        it->second.labelOffset = static_cast<std::uint32_t>(s.labels.size());
        it->second.labelLength = static_cast<std::uint32_t>(text.size());
        s.labels += text;
    }
}

void ImGuiTestEngineHook_Log(ImGuiContext*, const char*, ...) {
}

const char* ImGuiTestEngine_FindItemDebugLabel(ImGuiContext*, ImGuiID) {
    return nullptr;
}

#endif
