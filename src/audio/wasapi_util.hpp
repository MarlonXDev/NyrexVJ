#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <audioclient.h>
#include <mmdeviceapi.h>
#include <mmreg.h>
#include <objbase.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace nvj::wasapi {

template <class T>
class ComPtr {
public:
    ComPtr() = default;
    ComPtr(const ComPtr&) = delete;
    ComPtr& operator=(const ComPtr&) = delete;
    ~ComPtr() { reset(); }
    void reset(T* next = nullptr) {
        T* old = ptr_;
        ptr_ = next;
        if (old != nullptr) {
            old->Release();
        }
    }
    T** put() {
        reset();
        return &ptr_;
    }
    void** putVoid() { return reinterpret_cast<void**>(put()); }
    void swap(ComPtr& other) noexcept { std::swap(ptr_, other.ptr_); }
    T* get() const { return ptr_; }
    T* operator->() const { return ptr_; }
    explicit operator bool() const { return ptr_ != nullptr; }

private:
    T* ptr_ = nullptr;
};

class ComScope {
public:
    ComScope() {
        const HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        owned_ = result == S_OK || result == S_FALSE;
    }
    ~ComScope() {
        if (owned_) {
            CoUninitialize();
        }
    }
    ComScope(const ComScope&) = delete;
    ComScope& operator=(const ComScope&) = delete;

private:
    bool owned_ = false;
};

class Handle {
public:
    Handle() = default;
    explicit Handle(HANDLE handle) : handle_(handle) {}
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    ~Handle() { reset(); }
    void reset(HANDLE next = nullptr) {
        if (valid()) {
            CloseHandle(handle_);
        }
        handle_ = next;
    }
    HANDLE get() const { return handle_; }
    bool valid() const { return handle_ != nullptr && handle_ != INVALID_HANDLE_VALUE; }

private:
    HANDLE handle_ = nullptr;
};

inline std::string narrow(const std::wstring& text) {
    if (text.empty()) {
        return std::string();
    }
    const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    std::string result(static_cast<size_t>(size > 0 ? size : 0), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size, nullptr, nullptr);
    return result;
}

inline std::wstring widen(const std::string& text) {
    if (text.empty()) {
        return std::wstring();
    }
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring result(static_cast<size_t>(size > 0 ? size : 0), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size);
    return result;
}

struct WaveLayout {
    int channels = 1;
    int bytesPerSample = 4;
    int frameBytes = 4;
    int rate = 48000;
    bool isFloat = true;
};

inline WaveLayout layoutOf(const WAVEFORMATEX& format) {
    WaveLayout layout;
    layout.channels = format.nChannels > 0 ? static_cast<int>(format.nChannels) : 1;
    layout.bytesPerSample = static_cast<int>(format.wBitsPerSample) / 8;
    layout.frameBytes = layout.bytesPerSample * layout.channels;
    layout.rate = static_cast<int>(format.nSamplesPerSec);
    layout.isFloat = format.wFormatTag == WAVE_FORMAT_IEEE_FLOAT;
    if (format.wFormatTag == WAVE_FORMAT_EXTENSIBLE && format.cbSize >= 22) {
        const WAVEFORMATEXTENSIBLE& extensible = reinterpret_cast<const WAVEFORMATEXTENSIBLE&>(format);
        layout.isFloat = extensible.SubFormat.Data1 == WAVE_FORMAT_IEEE_FLOAT;
    }
    return layout;
}

inline float sampleValue(const BYTE* sample, const WaveLayout& layout) {
    if (layout.bytesPerSample == 4 && layout.isFloat) {
        float value = 0.0f;
        std::memcpy(&value, sample, 4);
        return value;
    }
    if (layout.bytesPerSample == 2) {
        std::int16_t raw = 0;
        std::memcpy(&raw, sample, 2);
        return static_cast<float>(raw) / 32768.0f;
    }
    if (layout.bytesPerSample == 3) {
        const std::uint32_t raw = (static_cast<std::uint32_t>(sample[2]) << 24) | (static_cast<std::uint32_t>(sample[1]) << 16) | (static_cast<std::uint32_t>(sample[0]) << 8);
        return static_cast<float>(static_cast<std::int32_t>(raw)) / 2147483648.0f;
    }
    if (layout.bytesPerSample == 4) {
        std::int32_t raw = 0;
        std::memcpy(&raw, sample, 4);
        return static_cast<float>(raw) / 2147483648.0f;
    }
    return 0.0f;
}

inline void readSamples(const BYTE* data, UINT32 frames, bool silent, const WaveLayout& layout, std::vector<float>& interleaved) {
    const size_t count = static_cast<size_t>(frames) * static_cast<size_t>(layout.channels);
    interleaved.assign(count, 0.0f);
    if (silent || data == nullptr) {
        return;
    }
    for (size_t i = 0; i < count; ++i) {
        interleaved[i] = sampleValue(data + i * static_cast<size_t>(layout.bytesPerSample), layout);
    }
}

}
