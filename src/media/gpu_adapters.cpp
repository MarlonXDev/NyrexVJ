#include "media/gpu_adapters.hpp"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <mutex>
#include <utility>

namespace nvj {

namespace {

unsigned long long readNumber(const std::filesystem::path& file) {
    std::ifstream stream(file);
    std::string text;
    if (!stream || !std::getline(stream, text)) {
        return 0;
    }
    return std::strtoull(text.c_str(), nullptr, 0);
}

}

std::vector<GpuAdapter> listRenderNodes(const std::filesystem::path& root) {
    std::vector<GpuAdapter> result;
    std::error_code error;
    std::vector<std::string> nodes;
    for (std::filesystem::directory_iterator it(root, error), end; !error && it != end; it.increment(error)) {
        const std::string name = it->path().filename().string();
        if (name.rfind("renderD", 0) == 0 && nodes.size() < 16) {
            nodes.push_back(name);
        }
    }
    std::sort(nodes.begin(), nodes.end());
    int index = 0;
    for (const std::string& node : nodes) {
        const std::filesystem::path device = root / node / "device";
        GpuAdapter entry;
        entry.vendorId = static_cast<unsigned>(readNumber(device / "vendor"));
        entry.dedicatedBytes = readNumber(device / "mem_info_vram_total");
        entry.index = index++;
        entry.node = "/dev/dri/" + node;
        entry.name = gpuVendorName(entry.vendorId) + " (" + node + ")";
        result.push_back(std::move(entry));
    }
    return result;
}

std::string gpuVendorName(unsigned vendorId) {
    switch (vendorId) {
    case kVendorNvidia:
        return "NVIDIA";
    case kVendorAmd:
        return "AMD";
    case kVendorIntel:
        return "Intel";
    case kVendorMicrosoft:
        return "Microsoft";
    case 0x5143:
        return "Qualcomm";
    default: {
        char text[16];
        std::snprintf(text, sizeof(text), "0x%04X", vendorId);
        return text;
    }
    }
}

std::string gpuAdapterLabel(const GpuAdapter& adapter) {
    std::string label = adapter.name;
    if (adapter.dedicatedBytes > 0) {
        char text[32];
        std::snprintf(text, sizeof(text), "%.1f GB", static_cast<double>(adapter.dedicatedBytes) / (1024.0 * 1024.0 * 1024.0));
        label += " (" + std::string(text) + ")";
    }
    return label;
}

namespace {

std::mutex gCacheMutex;
std::vector<GpuAdapter> gCache;
std::atomic<bool> gLoaded{false};

}

bool gpuAdaptersReady() {
    return gLoaded.load();
}

std::vector<GpuAdapter> gpuAdapters(bool refresh) {
    if (!refresh && gLoaded.load()) {
        std::lock_guard<std::mutex> lock(gCacheMutex);
        return gCache;
    }
    std::vector<GpuAdapter> fresh = listGpuAdapters();
    std::lock_guard<std::mutex> lock(gCacheMutex);
    gCache = std::move(fresh);
    gLoaded.store(true);
    return gCache;
}

}
