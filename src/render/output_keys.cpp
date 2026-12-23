#include "render/output_keys.hpp"

#include <GLFW/glfw3.h>

#include <algorithm>
#include <cstddef>
#include <vector>

namespace nvj {

namespace {

struct HeldKey {
    GLFWwindow* window;
    int key;
    int scancode;
};

OutputKeyReceiver gReceiver = nullptr;
std::vector<HeldKey> gHeld;

int heldModifiers() {
    int mods = 0;
    for (const HeldKey& held : gHeld) {
        if (held.key == GLFW_KEY_LEFT_CONTROL || held.key == GLFW_KEY_RIGHT_CONTROL) {
            mods |= GLFW_MOD_CONTROL;
        } else if (held.key == GLFW_KEY_LEFT_SHIFT || held.key == GLFW_KEY_RIGHT_SHIFT) {
            mods |= GLFW_MOD_SHIFT;
        } else if (held.key == GLFW_KEY_LEFT_ALT || held.key == GLFW_KEY_RIGHT_ALT) {
            mods |= GLFW_MOD_ALT;
        } else if (held.key == GLFW_KEY_LEFT_SUPER || held.key == GLFW_KEY_RIGHT_SUPER) {
            mods |= GLFW_MOD_SUPER;
        }
    }
    return mods;
}

}

void setOutputKeyReceiver(OutputKeyReceiver receiver) {
    gReceiver = receiver;
    gHeld.clear();
}

void outputKeyEvent(GLFWwindow* window, int key, int scancode, int action, int mods) {
    if (gReceiver == nullptr || (action != GLFW_PRESS && action != GLFW_RELEASE)) {
        return;
    }
    const auto found = std::find_if(gHeld.begin(), gHeld.end(), [&](const HeldKey& held) { return held.window == window && held.key == key && held.scancode == scancode; });
    if (action == GLFW_PRESS) {
        if (found == gHeld.end()) {
            gHeld.push_back({window, key, scancode});
        }
        gReceiver(key, scancode, true, mods | heldModifiers());
        return;
    }
    if (found == gHeld.end()) {
        return;
    }
    gHeld.erase(found);
    gReceiver(key, scancode, false, heldModifiers());
}

void releaseOutputKeys(GLFWwindow* window) {
    for (size_t i = gHeld.size(); i > 0; --i) {
        const HeldKey held = gHeld[i - 1];
        if (held.window != window) {
            continue;
        }
        gHeld.erase(gHeld.begin() + static_cast<std::ptrdiff_t>(i - 1));
        if (gReceiver != nullptr) {
            gReceiver(held.key, held.scancode, false, heldModifiers());
        }
    }
}

}
