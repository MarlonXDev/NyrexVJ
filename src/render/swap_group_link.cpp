#include "render/swap_group_link.hpp"

#include <glad/gl.h>
#include <GLFW/glfw3.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#endif

namespace nvj {

namespace {

constexpr unsigned kGroup = 1;
constexpr unsigned kBarrier = 1;

#ifdef _WIN32
using JoinFn = BOOL(WINAPI*)(HDC, GLuint);
using BindFn = BOOL(WINAPI*)(GLuint, GLuint);
using MaxFn = BOOL(WINAPI*)(HDC, GLuint*, GLuint*);
using CountFn = BOOL(WINAPI*)(HDC, GLuint*);
#else
using JoinFn = int (*)(void*, unsigned long, GLuint);
using BindFn = int (*)(void*, GLuint, GLuint);
using MaxFn = int (*)(void*, int, GLuint*, GLuint*);
using CountFn = int (*)(void*, int, GLuint*);
#endif

struct Functions {
    JoinFn join = nullptr;
    BindFn bind = nullptr;
    MaxFn max = nullptr;
    CountFn count = nullptr;
};

Functions& functions() {
    static Functions f;
    return f;
}

}

#if defined(__APPLE__)
namespace {

void* glfwGetX11Display() {
    return nullptr;
}

unsigned long glfwGetGLXWindow(GLFWwindow*) {
    return 0;
}

}
#elif !defined(_WIN32)
extern "C" void* glfwGetX11Display(void);
extern "C" unsigned long glfwGetGLXWindow(GLFWwindow* window);
#endif

bool SwapGroupLink::load(std::string& reason) {
    Functions& f = functions();
    if (loaded_) {
        if (f.join == nullptr || f.bind == nullptr || f.max == nullptr) {
            reason = loadReason_;
            return false;
        }
        return true;
    }
    loaded_ = true;
    const bool ok = loadFunctions(reason);
    loadReason_ = reason;
    if (!ok) {
        f = Functions{};
    }
    return ok;
}

bool SwapGroupLink::loadFunctions(std::string& reason) {
    Functions& f = functions();
#ifdef _WIN32
    if (glfwExtensionSupported("WGL_NV_swap_group") != GLFW_TRUE) {
        reason = "the driver does not list WGL_NV_swap_group";
        return false;
    }
    f.join = reinterpret_cast<JoinFn>(glfwGetProcAddress("wglJoinSwapGroupNV"));
    f.bind = reinterpret_cast<BindFn>(glfwGetProcAddress("wglBindSwapBarrierNV"));
    f.max = reinterpret_cast<MaxFn>(glfwGetProcAddress("wglQueryMaxSwapGroupsNV"));
    f.count = reinterpret_cast<CountFn>(glfwGetProcAddress("wglQueryFrameCountNV"));
#else
    if (glfwGetPlatform() != GLFW_PLATFORM_X11) {
        reason = "the swap group functions exist only for X11 with GLX on Linux";
        return false;
    }
    if (glfwExtensionSupported("GLX_NV_swap_group") != GLFW_TRUE) {
        reason = "the driver does not list GLX_NV_swap_group";
        return false;
    }
    f.join = reinterpret_cast<JoinFn>(glfwGetProcAddress("glXJoinSwapGroupNV"));
    f.bind = reinterpret_cast<BindFn>(glfwGetProcAddress("glXBindSwapBarrierNV"));
    f.max = reinterpret_cast<MaxFn>(glfwGetProcAddress("glXQueryMaxSwapGroupsNV"));
    f.count = reinterpret_cast<CountFn>(glfwGetProcAddress("glXQueryFrameCountNV"));
#endif
    if (f.join == nullptr || f.bind == nullptr || f.max == nullptr) {
        reason = "the driver does not give the swap group functions";
        return false;
    }
    return true;
}

bool SwapGroupLink::join(GLFWwindow* window, bool barrier, SwapGroupStatus& status) {
    status.group = 0;
    status.barrier = 0;
    status.counterRead = false;
    status.counterRunning = false;
    if (window == nullptr) {
        status.state = SwapGroupState::NoWindow;
        return false;
    }
    std::string reason;
    if (!load(reason)) {
        status.state = SwapGroupState::NotOffered;
        status.reason = reason;
        return false;
    }
    Functions& f = functions();
    GLuint maxGroups = 0;
    GLuint maxBarriers = 0;
#ifdef _WIN32
    HDC dc = GetDC(glfwGetWin32Window(window));
    const bool queried = dc != nullptr && f.max(dc, &maxGroups, &maxBarriers) != FALSE;
#else
    void* display = glfwGetX11Display();
    const unsigned long drawable = glfwGetGLXWindow(window);
    const bool queried = display != nullptr && f.max(display, 0, &maxGroups, &maxBarriers) != 0;
#endif
    status.maxGroups = maxGroups;
    status.maxBarriers = maxBarriers;
    if (!queried || maxGroups < kGroup) {
        status.state = SwapGroupState::NoGroups;
        status.reason = queried ? "the driver reports no swap group; a sync board and its setup in the driver are needed" : "the driver did not answer the question for swap groups";
#ifdef _WIN32
        if (dc != nullptr) {
            ReleaseDC(glfwGetWin32Window(window), dc);
        }
#endif
        return false;
    }
#ifdef _WIN32
    const bool ok = f.join(dc, kGroup) != FALSE;
    ReleaseDC(glfwGetWin32Window(window), dc);
#else
    const bool ok = drawable != 0 && f.join(display, drawable, kGroup) != 0;
#endif
    if (!ok) {
        status.state = SwapGroupState::Failed;
        status.reason = "the driver refused to put the output window into swap group 1";
        return false;
    }
    joined_ = true;
    status.group = kGroup;
    status.state = SwapGroupState::Joined;
    status.reason.clear();
    if (barrier) {
        if (maxBarriers < kBarrier) {
            status.reason = "the driver reports no swap barrier, so other systems are not synchronised";
            return true;
        }
#ifdef _WIN32
        const bool bound = f.bind(kGroup, kBarrier) != FALSE;
#else
        const bool bound = f.bind(display, kGroup, kBarrier) != 0;
#endif
        if (!bound) {
            status.reason = "the driver refused to bind swap group 1 to barrier 1";
            return true;
        }
        bound_ = true;
        status.barrier = kBarrier;
        status.state = SwapGroupState::Bound;
    }
    return true;
}

void SwapGroupLink::leave(GLFWwindow* window) {
    if (!joined_ || window == nullptr) {
        joined_ = false;
        bound_ = false;
        return;
    }
    Functions& f = functions();
#ifdef _WIN32
    if (bound_ && f.bind != nullptr) {
        f.bind(kGroup, 0);
    }
    HDC dc = GetDC(glfwGetWin32Window(window));
    if (dc != nullptr && f.join != nullptr) {
        f.join(dc, 0);
        ReleaseDC(glfwGetWin32Window(window), dc);
    }
#else
    void* display = glfwGetX11Display();
    if (bound_ && f.bind != nullptr) {
        f.bind(display, kGroup, 0);
    }
    if (f.join != nullptr) {
        f.join(display, glfwGetGLXWindow(window), 0);
    }
#endif
    joined_ = false;
    bound_ = false;
}

bool SwapGroupLink::readCounter(GLFWwindow* window, unsigned long long& count) {
    Functions& f = functions();
    if (!joined_ || window == nullptr || f.count == nullptr) {
        return false;
    }
    GLuint value = 0;
#ifdef _WIN32
    HDC dc = GetDC(glfwGetWin32Window(window));
    const bool ok = dc != nullptr && f.count(dc, &value) != FALSE;
    if (dc != nullptr) {
        ReleaseDC(glfwGetWin32Window(window), dc);
    }
#else
    const bool ok = f.count(glfwGetX11Display(), 0, &value) != 0;
#endif
    if (ok) {
        count = value;
    }
    return ok;
}

}
