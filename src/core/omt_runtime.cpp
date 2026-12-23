#include "core/omt_runtime.hpp"

#include "core/log.hpp"
#include "platform/platform.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <mutex>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace nvj {
namespace omt {

namespace {

#ifdef _WIN32
using Handle = HMODULE;
Handle openLibrary(const std::string& path) {
    const bool full = path.find('\\') != std::string::npos || path.find('/') != std::string::npos;
    return full ? LoadLibraryExA(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH) : LoadLibraryA(path.c_str());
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
    const std::filesystem::path file(path);
    if (file.has_parent_path()) {
#if defined(__APPLE__)
        const std::filesystem::path helper = file.parent_path() / "libvmx.dylib";
#else
        const std::filesystem::path helper = file.parent_path() / "libvmx.so";
#endif
        std::error_code ec;
        if (std::filesystem::exists(helper, ec)) {
            dlopen(helper.string().c_str(), RTLD_NOW | RTLD_GLOBAL);
        }
    }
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

template <typename Fn>
Fn symbol(Handle handle, const char* name) {
    return reinterpret_cast<Fn>(findSymbol(handle, name));
}

std::mutex stateMutex;
bool loaded = false;
Api state;
std::string loadedPath;
std::string errorText;
std::string overridePath;
std::string lastLogged;
std::vector<std::string> failedCandidates;
std::chrono::steady_clock::time_point failedAt;
constexpr auto kFailedLoadPause = std::chrono::seconds(3);

#ifdef _WIN32
constexpr const char* kLibraryFile = "libomt.dll";
#elif defined(__APPLE__)
constexpr const char* kLibraryFile = "libomt.dylib";
#else
constexpr const char* kLibraryFile = "libomt.so";
#endif

bool loadLocked() {
    if (loaded) {
        return true;
    }
    const std::vector<std::string> names = libraryCandidates();
    if (!failedCandidates.empty() && names == failedCandidates && std::chrono::steady_clock::now() - failedAt < kFailedLoadPause) {
        return false;
    }
    errorText.clear();
    std::string reasons;
    for (const std::string& candidate : names) {
        Handle handle = openLibrary(candidate);
        if (!handle) {
            const std::string reason = openFailure();
            if (!reason.empty()) {
                reasons += (reasons.empty() ? "" : "; ") + reason;
            }
            continue;
        }
        Api api;
        api.discovery = symbol<DiscoveryFn>(handle, "omt_discovery_getaddresses");
        api.receiveCreate = symbol<ReceiveCreateFn>(handle, "omt_receive_create");
        api.receiveDestroy = symbol<ReceiveDestroyFn>(handle, "omt_receive_destroy");
        api.receive = symbol<ReceiveFn>(handle, "omt_receive");
        api.sendCreate = symbol<SendCreateFn>(handle, "omt_send_create");
        api.sendInfo = symbol<SendInfoFn>(handle, "omt_send_setsenderinformation");
        api.sendAddress = symbol<SendAddressFn>(handle, "omt_send_getaddress");
        api.sendDestroy = symbol<SendDestroyFn>(handle, "omt_send_destroy");
        api.send = symbol<SendFn>(handle, "omt_send");
        api.sendConnections = symbol<SendConnectionsFn>(handle, "omt_send_connections");
        api.shutdown = symbol<ShutdownFn>(handle, "omt_shutdown");
        if (!api.canSend() && !api.canReceive()) {
            errorText = candidate + ": the OMT functions are missing";
            continue;
        }
        state = api;
        loadedPath = candidate;
        loaded = true;
        logLine("OMT library loaded: " + candidate);
        return true;
    }
    if (errorText.empty()) {
        errorText = "OMT library not found. Looked for: ";
        for (size_t i = 0; i < names.size(); ++i) {
            errorText += (i == 0 ? "" : ", ") + names[i];
        }
    }
    const std::string logged = errorText + (reasons.empty() ? std::string() : " (" + reasons + ")");
    if (logged != lastLogged) {
        lastLogged = logged;
        logLine("OMT: " + logged);
    }
    failedCandidates = names;
    failedAt = std::chrono::steady_clock::now();
    return false;
}

}

std::vector<std::string> libraryCandidates() {
    std::vector<std::string> list;
    if (!overridePath.empty()) {
        list.push_back(overridePath);
        return list;
    }
    if (const char* env = std::getenv("NYREXVJ_OMT_LIB")) {
        if (*env) {
            list.push_back(env);
            return list;
        }
    }
    const std::string data = userDataDir();
    if (!data.empty()) {
        list.push_back((std::filesystem::path(data) / "omt" / kLibraryFile).string());
    }
    const std::string exe = platform::currentExePath();
    if (!exe.empty()) {
        list.push_back((std::filesystem::path(exe).parent_path() / kLibraryFile).string());
    }
    list.push_back(kLibraryFile);
#if defined(__APPLE__)
    list.push_back("/usr/local/lib/libomt.dylib");
    list.push_back("/opt/homebrew/lib/libomt.dylib");
#elif !defined(_WIN32)
    list.push_back("/usr/local/lib/libomt.so");
#endif
    return list;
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
    return loaded ? loadedPath : std::string();
}

std::string loadError() {
    std::lock_guard<std::mutex> lock(stateMutex);
    return loaded ? std::string() : errorText;
}

void setLibraryOverride(const std::string& path) {
    std::lock_guard<std::mutex> lock(stateMutex);
    if (!loaded) {
        overridePath = path;
    }
}

bool load(Api& out, std::string& error) {
    std::lock_guard<std::mutex> lock(stateMutex);
    if (!loadLocked()) {
        error = errorText;
        return false;
    }
    out = state;
    return true;
}

std::vector<std::string> discover() {
    Api api;
    std::string error;
    std::vector<std::string> list;
    if (!load(api, error) || api.discovery == nullptr) {
        return list;
    }
    int count = 0;
    char** addresses = api.discovery(&count);
    for (int i = 0; addresses != nullptr && i < count && i < 256; ++i) {
        if (addresses[i] == nullptr) {
            continue;
        }
        std::string text(addresses[i]);
        if (!text.empty() && text.size() < 512) {
            list.push_back(std::move(text));
        }
    }
    std::sort(list.begin(), list.end());
    list.erase(std::unique(list.begin(), list.end()), list.end());
    return list;
}

bool isOmtSource(const std::string& source) {
    return source.rfind("omt:", 0) == 0;
}

std::string omtAddress(const std::string& source) {
    if (source.rfind("omt://", 0) == 0) {
        return source;
    }
    if (source.rfind("omt:", 0) == 0) {
        return source.substr(4);
    }
    return source;
}

std::string omtSourceFromAddress(const std::string& address) {
    if (address.rfind("omt://", 0) == 0) {
        return address;
    }
    return "omt:" + address;
}

}
}
