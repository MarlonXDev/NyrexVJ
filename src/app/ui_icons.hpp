#pragma once

#include <imgui.h>

namespace nvj::ui {

enum class Icon {
    Select,
    Move,
    Rotate,
    Scale,
    Grid,
    Snap,
    Play,
    Pause,
    Restart,
    Add,
    Duplicate,
    Delete,
    Up,
    Down,
    Eye,
    EyeClosed,
    Mesh,
    Light,
    Scene,
    Camera,
    Graph,
    Model,
    Scissors,
    Marker,
    Lock,
    Unlock,
    Mute,
    Track
};

void drawIcon(ImDrawList* list, Icon icon, ImVec2 center, float size, ImU32 colour);
bool iconButton(const char* id, Icon icon, bool active, float size, const char* tip);
bool iconToggle(const char* id, Icon on, Icon off, bool& value, float size, const char* tip);

}
