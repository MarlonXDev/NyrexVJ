#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace nvj {

constexpr unsigned kVendorNvidia = 0x10DE;
constexpr unsigned kVendorAmd = 0x1002;
constexpr unsigned kVendorIntel = 0x8086;
constexpr unsigned kVendorMicrosoft = 0x1414;

struct GpuAdapter {
    std::string name;
    unsigned vendorId = 0;
    unsigned long long dedicatedBytes = 0;
    int index = 0;
    std::string node;
    bool software = false;
};

std::vector<GpuAdapter> listGpuAdapters();
std::vector<GpuAdapter> listRenderNodes(const std::filesystem::path& root);
std::vector<GpuAdapter> gpuAdapters(bool refresh = false);
bool gpuAdaptersReady();
std::string gpuVendorName(unsigned vendorId);
std::string gpuAdapterLabel(const GpuAdapter& adapter);

}
