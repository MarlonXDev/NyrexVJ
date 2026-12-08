#pragma once

#include <atomic>
#include <memory>

namespace nvj {

enum class GpuSurfaceKind { None, D3D11Bgra };

struct GpuSurface {
    GpuSurfaceKind kind = GpuSurfaceKind::None;
    void* device = nullptr;
    void* texture = nullptr;
    unsigned long long generation = 0;
    int width = 0;
    int height = 0;
    std::shared_ptr<void> textureRef;
    std::shared_ptr<void> slot;
    std::shared_ptr<std::atomic<bool>> refused;
};

}
