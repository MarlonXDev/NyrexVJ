#include "render/gl_dx_interop.hpp"

#ifdef _WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <unordered_map>

namespace nvj {

namespace {

constexpr GLenum kAccessReadOnly = 0x0000;
constexpr unsigned long long kEvictAfterCopies = 240;

using OpenDeviceFn = HANDLE(WINAPI*)(void*);
using CloseDeviceFn = BOOL(WINAPI*)(HANDLE);
using RegisterObjectFn = HANDLE(WINAPI*)(HANDLE, void*, GLuint, GLenum, GLenum);
using UnregisterObjectFn = BOOL(WINAPI*)(HANDLE, HANDLE);
using LockObjectsFn = BOOL(WINAPI*)(HANDLE, GLint, HANDLE*);
using UnlockObjectsFn = BOOL(WINAPI*)(HANDLE, GLint, HANDLE*);

template <typename T>
T loadWgl(const char* name) {
    return reinterpret_cast<T>(reinterpret_cast<void*>(wglGetProcAddress(name)));
}

}

struct DxInterop::Impl {
    bool loaded = false;
    bool usable = false;
    OpenDeviceFn openDevice = nullptr;
    CloseDeviceFn closeDevice = nullptr;
    RegisterObjectFn registerObject = nullptr;
    UnregisterObjectFn unregisterObject = nullptr;
    LockObjectsFn lockObjects = nullptr;
    UnlockObjectsFn unlockObjects = nullptr;
    void* dxDevice = nullptr;
    HANDLE device = nullptr;
    GLuint readFramebuffer = 0;
    GLuint drawFramebuffer = 0;
    unsigned long long copies = 0;

    struct Entry {
        HANDLE object = nullptr;
        GLuint texture = 0;
        unsigned long long lastUse = 0;
        std::shared_ptr<void> keep;
    };
    std::unordered_map<unsigned long long, Entry> entries;

    void load() {
        if (loaded) {
            return;
        }
        loaded = true;
        openDevice = loadWgl<OpenDeviceFn>("wglDXOpenDeviceNV");
        closeDevice = loadWgl<CloseDeviceFn>("wglDXCloseDeviceNV");
        registerObject = loadWgl<RegisterObjectFn>("wglDXRegisterObjectNV");
        unregisterObject = loadWgl<UnregisterObjectFn>("wglDXUnregisterObjectNV");
        lockObjects = loadWgl<LockObjectsFn>("wglDXLockObjectsNV");
        unlockObjects = loadWgl<UnlockObjectsFn>("wglDXUnlockObjectsNV");
        usable = openDevice && closeDevice && registerObject && unregisterObject && lockObjects && unlockObjects;
    }

    void drop(Entry& entry) {
        if (entry.object != nullptr && device != nullptr) {
            unregisterObject(device, entry.object);
        }
        if (entry.texture != 0) {
            glDeleteTextures(1, &entry.texture);
        }
        entry = Entry{};
    }

    void closeAll() {
        for (auto& item : entries) {
            drop(item.second);
        }
        entries.clear();
        if (device != nullptr) {
            closeDevice(device);
            device = nullptr;
        }
        dxDevice = nullptr;
    }

    void evict() {
        for (auto it = entries.begin(); it != entries.end();) {
            if (copies - it->second.lastUse > kEvictAfterCopies) {
                drop(it->second);
                it = entries.erase(it);
            } else {
                ++it;
            }
        }
    }
};

DxInterop::DxInterop() : impl_(std::make_unique<Impl>()) {}

DxInterop::~DxInterop() {
    release();
}

bool DxInterop::built() {
    return true;
}

void DxInterop::release() {
    if (!impl_) {
        return;
    }
    if (impl_->usable) {
        impl_->closeAll();
    }
    if (impl_->readFramebuffer != 0) {
        glDeleteFramebuffers(1, &impl_->readFramebuffer);
        impl_->readFramebuffer = 0;
    }
    if (impl_->drawFramebuffer != 0) {
        glDeleteFramebuffers(1, &impl_->drawFramebuffer);
        impl_->drawFramebuffer = 0;
    }
}

bool DxInterop::copyInto(const GpuSurface& surface, GLuint target, std::string& error) {
    Impl& d = *impl_;
    if (surface.kind != GpuSurfaceKind::D3D11Bgra || surface.device == nullptr || surface.texture == nullptr || target == 0) {
        error = "the picture is not a Direct3D 11 texture";
        return false;
    }
    d.load();
    if (!d.usable) {
        error = "the OpenGL driver does not offer WGL_NV_DX_interop";
        return false;
    }
    if (d.dxDevice != surface.device) {
        d.closeAll();
        d.device = d.openDevice(surface.device);
        if (d.device == nullptr) {
            error = "the OpenGL driver cannot share pictures with the Direct3D device of the decoder";
            return false;
        }
        d.dxDevice = surface.device;
    }
    ++d.copies;
    auto found = d.entries.find(surface.generation);
    if (found == d.entries.end()) {
        Impl::Entry entry;
        glGenTextures(1, &entry.texture);
        entry.object = d.registerObject(d.device, surface.texture, entry.texture, GL_TEXTURE_2D, kAccessReadOnly);
        if (entry.object == nullptr) {
            glDeleteTextures(1, &entry.texture);
            error = "the OpenGL driver cannot register the picture texture";
            return false;
        }
        entry.keep = surface.textureRef;
        found = d.entries.emplace(surface.generation, std::move(entry)).first;
    }
    found->second.lastUse = d.copies;
    HANDLE object = found->second.object;
    if (!d.lockObjects(d.device, 1, &object)) {
        error = "the picture texture could not be locked for OpenGL";
        return false;
    }
    if (d.readFramebuffer == 0) {
        glGenFramebuffers(1, &d.readFramebuffer);
    }
    if (d.drawFramebuffer == 0) {
        glGenFramebuffers(1, &d.drawFramebuffer);
    }
    GLint previousRead = 0;
    GLint previousDraw = 0;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &previousRead);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &previousDraw);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, d.readFramebuffer);
    glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, found->second.texture, 0);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, d.drawFramebuffer);
    glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target, 0);
    const bool complete = glCheckFramebufferStatus(GL_READ_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE && glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    if (complete) {
        glBlitFramebuffer(0, 0, surface.width, surface.height, 0, 0, surface.width, surface.height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }
    glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
    glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(previousRead));
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(previousDraw));
    d.unlockObjects(d.device, 1, &object);
    if (!complete) {
        error = "the shared picture texture cannot be read by OpenGL";
        return false;
    }
    d.evict();
    return true;
}

}

#else

namespace nvj {

struct DxInterop::Impl {};

DxInterop::DxInterop() = default;
DxInterop::~DxInterop() = default;

bool DxInterop::built() {
    return false;
}

bool DxInterop::copyInto(const GpuSurface&, GLuint, std::string& error) {
    error = "the hand-over of decoded pictures to OpenGL is only built for Windows";
    return false;
}

void DxInterop::release() {}

}

#endif
