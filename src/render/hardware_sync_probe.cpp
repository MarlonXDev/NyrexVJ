#include "render/hardware_sync_probe.hpp"
#include "core/utf.hpp"

#include <glad/gl.h>

#include <GLFW/glfw3.h>

#include <cstdio>

namespace nvj {

namespace {

bool readString(GLenum name, std::string& out) {
    const GLubyte* text = glGetString(name);
    if (text == nullptr) {
        return false;
    }
    out = utf::cut(std::string(reinterpret_cast<const char*>(text)), kHardwareSyncMaxText);
    return true;
}

bool namesReadable() {
    GLFWwindow* window = glfwGetCurrentContext();
    if (window == nullptr) {
        return false;
    }
    if (glfwGetPlatform() == GLFW_PLATFORM_WAYLAND) {
        return false;
    }
    return glfwGetWindowAttrib(window, GLFW_CONTEXT_CREATION_API) == GLFW_NATIVE_CONTEXT_API;
}

std::string takeError() {
    const char* description = nullptr;
    const int code = glfwGetError(&description);
    if (code == GLFW_NO_ERROR) {
        return std::string();
    }
    if (description != nullptr && description[0] != '\0') {
        return utf::cut(std::string(description), kHardwareSyncMaxText);
    }
    char text[48];
    std::snprintf(text, sizeof(text), "GLFW error 0x%X", static_cast<unsigned>(code));
    return text;
}

}

DriverQueries realDriverQueries() {
    DriverQueries queries;
    queries.contextCurrent = [] { return glfwGetCurrentContext() != nullptr; };
    queries.namesReadable = namesReadable;
    queries.vendor = [](std::string& out) { return readString(GL_VENDOR, out); };
    queries.renderer = [](std::string& out) { return readString(GL_RENDERER, out); };
    queries.listed = [](const char* name) { return glfwExtensionSupported(name) == GLFW_TRUE; };
    queries.takeError = takeError;
    return queries;
}

HardwareSyncProbe readHardwareSyncProbe() {
    return readProbe(realDriverQueries());
}

}
