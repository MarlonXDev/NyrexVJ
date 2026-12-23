#include "core/ndi_runtime.hpp"

#include "core/log.hpp"

#include <chrono>
#include <cstdlib>
#include <mutex>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace nvj {
namespace ndi {

namespace {

#ifdef _WIN32
using Handle = HMODULE;
Handle openLibrary(const std::string& path) {
    return LoadLibraryA(path.c_str());
}
std::string openFailure() {
    return "Windows error " + std::to_string(static_cast<unsigned long>(GetLastError()));
}
void* findSymbol(Handle handle, const char* name) {
    return reinterpret_cast<void*>(GetProcAddress(handle, name));
}
#else
using Handle = void*;
Handle openLibrary(const std::string& path) {
    return dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
}
std::string openFailure() {
    const char* text = dlerror();
    return text != nullptr ? std::string(text) : std::string();
}
void* findSymbol(Handle handle, const char* name) {
    return dlsym(handle, name);
}
#endif

struct State {
    Handle handle = nullptr;
    std::string path;
    std::string version;
    bool captureV3 = false;
    Api api;
    bool initialized = false;

    ~State() {
        if (initialized && api.destroy) {
            api.destroy();
        }
    }
};

std::mutex stateMutex;
State state;
bool loaded = false;
std::string loadErrorText;
std::string libraryOverride;

std::vector<std::string> candidates() {
    std::vector<std::string> list;
    if (!libraryOverride.empty()) {
        list.push_back(libraryOverride);
        return list;
    }
    if (const char* env = std::getenv("NYREXVJ_NDI_LIB")) {
        if (*env) {
            list.push_back(env);
            return list;
        }
    }
#ifdef _WIN32
    const char* file = "Processing.NDI.Lib.x64.dll";
    if (const char* redist = std::getenv("NDILIB_REDIST_FOLDER")) {
        if (*redist) {
            std::string dir = redist;
            if (dir.back() != '\\' && dir.back() != '/') {
                dir += '\\';
            }
            list.push_back(dir + file);
        }
    }
    list.push_back(file);
#elif defined(__APPLE__)
    list.push_back("libndi.dylib");
    list.push_back("/usr/local/lib/libndi.dylib");
    list.push_back("/Library/NDI SDK for Apple/lib/macOS/libndi.dylib");
#else
    for (const char* variable : {"NDI_RUNTIME_DIR_V6", "NDI_RUNTIME_DIR_V5"}) {
        if (const char* dir = std::getenv(variable)) {
            if (*dir) {
                list.push_back(std::string(dir) + "/libndi.so.6");
                list.push_back(std::string(dir) + "/libndi.so.5");
            }
        }
    }
    list.push_back("libndi.so.6");
    list.push_back("libndi.so.5");
    list.push_back("libndi.so");
#endif
    return list;
}

template <typename Fn>
Fn symbol(Handle handle, const char* name) {
    return reinterpret_cast<Fn>(findSymbol(handle, name));
}

std::string lastLoggedFailure;
std::vector<std::string> failedCandidates;
std::chrono::steady_clock::time_point failedAt;
constexpr auto kFailedLoadPause = std::chrono::seconds(3);

void logFailureOnce(const std::string& text) {
    if (text != lastLoggedFailure) {
        lastLoggedFailure = text;
        logLine("NDI runtime: " + text);
    }
}

bool loadLocked() {
    if (loaded) {
        return true;
    }
    const std::vector<std::string> names = candidates();
    if (!failedCandidates.empty() && names == failedCandidates && std::chrono::steady_clock::now() - failedAt < kFailedLoadPause) {
        return false;
    }
    loadErrorText.clear();
    std::string loaderTexts;
    for (const std::string& candidate : names) {
        Handle handle = openLibrary(candidate);
        if (!handle) {
            const std::string reason = openFailure();
            if (!reason.empty()) {
                loaderTexts += (loaderTexts.empty() ? "" : "; ") + reason;
            }
            continue;
        }
        State next;
        next.handle = handle;
        next.path = candidate;
        Api& api = next.api;
        api.version = symbol<VersionFn>(handle, "NDIlib_version");
        api.initialize = symbol<InitializeFn>(handle, "NDIlib_initialize");
        api.destroy = symbol<DestroyFn>(handle, "NDIlib_destroy");
        api.sendCreate = symbol<SendCreateFn>(handle, "NDIlib_send_create");
        api.sendDestroy = symbol<SendDestroyFn>(handle, "NDIlib_send_destroy");
        api.sendVideo = symbol<SendVideoFn>(handle, "NDIlib_send_send_video_v2");
        api.sendConnections = symbol<ConnectionsFn>(handle, "NDIlib_send_get_no_connections");
        api.findCreate = symbol<FindCreateFn>(handle, "NDIlib_find_create_v2");
        api.findDestroy = symbol<FindDestroyFn>(handle, "NDIlib_find_destroy");
        api.findWait = symbol<FindWaitFn>(handle, "NDIlib_find_wait_for_sources");
        api.findSources = symbol<FindSourcesFn>(handle, "NDIlib_find_get_current_sources");
        api.recvCreate = symbol<RecvCreateFn>(handle, "NDIlib_recv_create_v3");
        api.recvDestroy = symbol<RecvDestroyFn>(handle, "NDIlib_recv_destroy");
        api.recvCapture = symbol<RecvCaptureFn>(handle, "NDIlib_recv_capture_v2");
        api.recvFreeVideo = symbol<RecvFreeVideoFn>(handle, "NDIlib_recv_free_video_v2");
        api.recvConnections = symbol<RecvConnectionsFn>(handle, "NDIlib_recv_get_no_connections");
        api.ptzSupported = symbol<PtzSupportedFn>(handle, "NDIlib_recv_ptz_is_supported");
        api.ptzPanTilt = symbol<PtzTwoFn>(handle, "NDIlib_recv_ptz_pan_tilt");
        api.ptzPanTiltSpeed = symbol<PtzTwoFn>(handle, "NDIlib_recv_ptz_pan_tilt_speed");
        api.ptzZoom = symbol<PtzOneFn>(handle, "NDIlib_recv_ptz_zoom");
        api.ptzZoomSpeed = symbol<PtzOneFn>(handle, "NDIlib_recv_ptz_zoom_speed");
        api.ptzStore = symbol<PtzPresetFn>(handle, "NDIlib_recv_ptz_store_preset");
        api.ptzRecall = symbol<PtzRecallFn>(handle, "NDIlib_recv_ptz_recall_preset");
        api.ptzAutoFocus = symbol<PtzSupportedFn>(handle, "NDIlib_recv_ptz_auto_focus");
        if (api.recvCapture == nullptr) {
            api.recvCapture = symbol<RecvCaptureFn>(handle, "NDIlib_recv_capture_v3");
            next.captureV3 = api.recvCapture != nullptr;
        }
        if (!api.initialize || (!api.canSend() && !api.canReceive())) {
            loadErrorText = candidate + ": functions missing";
            continue;
        }
        if (!api.initialize()) {
            loadErrorText = candidate + ": NDI is not supported on this computer";
            continue;
        }
        next.initialized = true;
        state.handle = next.handle;
        state.path = next.path;
        state.captureV3 = next.captureV3;
        state.version = api.version != nullptr ? sanitizeVersion(api.version()) : std::string();
        state.api = next.api;
        state.initialized = true;
        next.initialized = false;
        loaded = true;
        logLine("NDI runtime loaded: " + candidate + (state.version.empty() ? std::string(" (no version reported)") : " (" + state.version + ")") + (state.captureV3 ? std::string(", capture through NDIlib_recv_capture_v3") : std::string()));
        return true;
    }
    if (loadErrorText.empty()) {
        loadErrorText = "NDI runtime not found. Looked for: ";
        for (size_t i = 0; i < names.size(); ++i) {
            loadErrorText += (i == 0 ? "" : ", ") + names[i];
        }
        logFailureOnce(loadErrorText + (loaderTexts.empty() ? std::string() : " (" + loaderTexts + ")"));
    } else {
        logFailureOnce(loadErrorText);
    }
    failedCandidates = names;
    failedAt = std::chrono::steady_clock::now();
    return false;
}

}

std::string sanitizeVersion(const char* text) {
    std::string clean;
    if (text == nullptr) {
        return clean;
    }
    for (size_t i = 0; text[i] != '\0' && i < 160; ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c >= 0x20 && c < 0x7f) {
            clean += static_cast<char>(c);
        } else if (c == '\t' || c == '\n' || c == '\r') {
            clean += ' ';
        }
    }
    while (!clean.empty() && clean.back() == ' ') {
        clean.pop_back();
    }
    return clean;
}

bool available() {
    std::lock_guard<std::mutex> lock(stateMutex);
    return loadLocked();
}

void recheck() {
    std::lock_guard<std::mutex> lock(stateMutex);
    if (!loaded) {
        failedCandidates.clear();
        loadLocked();
    }
}

std::string loadedLibrary() {
    std::lock_guard<std::mutex> lock(stateMutex);
    return loaded ? state.path : std::string();
}

RuntimeInfo runtimeInfo() {
    std::lock_guard<std::mutex> lock(stateMutex);
    RuntimeInfo info;
    if (loaded) {
        info.library = state.path;
        info.version = state.version;
        info.captureV3 = state.captureV3;
    }
    return info;
}

std::string loadError() {
    std::lock_guard<std::mutex> lock(stateMutex);
    return loaded ? std::string() : loadErrorText;
}

void setLibraryOverride(const std::string& path) {
    std::lock_guard<std::mutex> lock(stateMutex);
    libraryOverride = path;
}

bool load(Api& out) {
    std::lock_guard<std::mutex> lock(stateMutex);
    if (!loadLocked()) {
        return false;
    }
    out = state.api;
    return true;
}

bool loadForSending(Api& out, std::string& error) {
    if (!load(out)) {
        error = loadError();
        return false;
    }
    if (!out.canSend()) {
        error = "This NDI runtime cannot send";
        return false;
    }
    return true;
}

bool loadForReceiving(Api& out, std::string& error) {
    if (!load(out)) {
        error = loadError();
        return false;
    }
    if (!out.canReceive()) {
        error = "This NDI runtime cannot receive";
        return false;
    }
    return true;
}

}
}
