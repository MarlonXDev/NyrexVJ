#include "media/gpu_adapters.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <dxgi.h>

#include <utility>

namespace nvj {

namespace {

using CreateFactoryFunction = HRESULT(WINAPI*)(REFIID, void**);

std::string utf8(const wchar_t* text) {
    const int size = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
    if (size <= 1) {
        return std::string();
    }
    std::string result(static_cast<size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, -1, result.data(), size, nullptr, nullptr);
    result.resize(static_cast<size_t>(size) - 1);
    return result;
}

}

std::vector<GpuAdapter> listGpuAdapters() {
    std::vector<GpuAdapter> result;
    HMODULE module = LoadLibraryW(L"dxgi.dll");
    if (module == nullptr) {
        return result;
    }
    CreateFactoryFunction create = reinterpret_cast<CreateFactoryFunction>(reinterpret_cast<void*>(GetProcAddress(module, "CreateDXGIFactory1")));
    IDXGIFactory1* factory = nullptr;
    if (create != nullptr && SUCCEEDED(create(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory))) && factory != nullptr) {
        for (UINT i = 0; i < 16; ++i) {
            IDXGIAdapter1* adapter = nullptr;
            if (factory->EnumAdapters1(i, &adapter) != S_OK || adapter == nullptr) {
                break;
            }
            DXGI_ADAPTER_DESC1 description = {};
            if (SUCCEEDED(adapter->GetDesc1(&description))) {
                GpuAdapter entry;
                entry.name = utf8(description.Description);
                entry.vendorId = description.VendorId;
                entry.dedicatedBytes = static_cast<unsigned long long>(description.DedicatedVideoMemory);
                entry.index = static_cast<int>(i);
                entry.software = (description.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0 || description.VendorId == kVendorMicrosoft;
                result.push_back(std::move(entry));
            }
            adapter->Release();
        }
        factory->Release();
    }
    FreeLibrary(module);
    return result;
}

}
