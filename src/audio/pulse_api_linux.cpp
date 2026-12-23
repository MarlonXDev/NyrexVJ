#include "audio/pulse_api.hpp"

#include <dlfcn.h>

#include <cstdlib>
#include <thread>

namespace nvj::pulse {

namespace {

constexpr auto kIdleWait = std::chrono::milliseconds(3);

template <class T>
void resolve(T& target, void* handle, const char* name) {
    target = handle != nullptr ? reinterpret_cast<T>(dlsym(handle, name)) : nullptr;
}

}

Api::~Api() {
    if (core != nullptr) {
        dlclose(core);
    }
    if (simple != nullptr) {
        dlclose(simple);
    }
}

bool Api::load(std::string& error) {
    if (simple != nullptr && canCapture()) {
        return true;
    }
    const char* env = std::getenv("NYREXVJ_PULSE_LIB");
    const std::string chosen = env != nullptr ? env : "";
    const std::string simpleName = chosen.empty() ? "libpulse-simple.so.0" : chosen;
    const std::string coreName = chosen.empty() ? "libpulse.so.0" : chosen;
    simple = dlopen(simpleName.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (simple == nullptr) {
        error = "PulseAudio is not available (" + simpleName + " not found). Install PulseAudio or PipeWire with its PulseAudio server.";
        return false;
    }
    resolve(simpleNew, simple, "pa_simple_new");
    resolve(simpleRead, simple, "pa_simple_read");
    resolve(simpleFree, simple, "pa_simple_free");
    resolve(strError, simple, "pa_strerror");
    if (!canCapture()) {
        dlclose(simple);
        simple = nullptr;
        error = simpleName + ": the capture functions are missing";
        return false;
    }
    core = dlopen(coreName.c_str(), RTLD_NOW | RTLD_LOCAL);
    resolve(mainloopNew, core, "pa_mainloop_new");
    resolve(mainloopFree, core, "pa_mainloop_free");
    resolve(mainloopApi, core, "pa_mainloop_get_api");
    resolve(mainloopIterate, core, "pa_mainloop_iterate");
    resolve(contextNew, core, "pa_context_new");
    resolve(contextConnect, core, "pa_context_connect");
    resolve(contextState, core, "pa_context_get_state");
    resolve(contextDisconnect, core, "pa_context_disconnect");
    resolve(contextUnref, core, "pa_context_unref");
    resolve(contextSetSubscribe, core, "pa_context_set_subscribe_callback");
    resolve(contextSubscribe, core, "pa_context_subscribe");
    resolve(sourceList, core, "pa_context_get_source_info_list");
    resolve(sinkInputList, core, "pa_context_get_sink_input_info_list");
    resolve(operationState, core, "pa_operation_get_state");
    resolve(operationUnref, core, "pa_operation_unref");
    resolve(propertyText, core, "pa_proplist_gets");
    resolve(streamNew, core, "pa_stream_new");
    resolve(streamMonitor, core, "pa_stream_set_monitor_stream");
    resolve(streamConnectRecord, core, "pa_stream_connect_record");
    resolve(streamState, core, "pa_stream_get_state");
    resolve(streamReadable, core, "pa_stream_readable_size");
    resolve(streamPeek, core, "pa_stream_peek");
    resolve(streamDrop, core, "pa_stream_drop");
    resolve(streamDisconnect, core, "pa_stream_disconnect");
    resolve(streamUnref, core, "pa_stream_unref");
    return true;
}

bool Api::canList() const {
    return mainloopNew && mainloopFree && mainloopApi && mainloopIterate && contextNew && contextConnect && contextState && contextDisconnect && contextUnref && sourceList && operationState && operationUnref;
}

bool Api::canCapturePrograms() const {
    return canList() && sinkInputList && propertyText && streamNew && streamMonitor && streamConnectRecord && streamState && streamReadable && streamPeek && streamDrop && streamDisconnect && streamUnref;
}

const char* Api::text(int code) const {
    const char* message = strError != nullptr ? strError(code) : nullptr;
    return message != nullptr ? message : "unknown error";
}

bool Session::open(std::chrono::milliseconds timeout) {
    close();
    loop_ = api_.mainloopNew();
    if (loop_ == nullptr) {
        return false;
    }
    context_ = api_.contextNew(api_.mainloopApi(loop_), "NyrexVJ");
    if (context_ == nullptr || api_.contextConnect(context_, nullptr, 0, nullptr) < 0) {
        close();
        return false;
    }
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline) {
        const int state = api_.contextState(context_);
        if (state == kContextReady) {
            return true;
        }
        if (state == kContextFailed || state == kContextTerminated || !pump()) {
            break;
        }
    }
    close();
    return false;
}

void Session::close() {
    if (context_ != nullptr) {
        api_.contextDisconnect(context_);
        api_.contextUnref(context_);
        context_ = nullptr;
    }
    if (loop_ != nullptr) {
        api_.mainloopFree(loop_);
        loop_ = nullptr;
    }
}

bool Session::pump() {
    if (loop_ == nullptr) {
        return false;
    }
    int ret = 0;
    int handled = 0;
    for (int round = 0; round < 64; ++round) {
        handled = api_.mainloopIterate(loop_, 0, &ret);
        if (handled <= 0) {
            break;
        }
    }
    if (handled < 0) {
        return false;
    }
    std::this_thread::sleep_for(kIdleWait);
    return true;
}

bool Session::alive() const {
    return context_ != nullptr && api_.contextState(context_) == kContextReady;
}

bool Session::finish(void* operation, std::chrono::milliseconds timeout) {
    if (operation == nullptr) {
        return false;
    }
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (api_.operationState(operation) == kOperationRunning && std::chrono::steady_clock::now() < deadline && pump() && alive()) {
    }
    const bool done = api_.operationState(operation) != kOperationRunning;
    api_.operationUnref(operation);
    return done;
}

}
