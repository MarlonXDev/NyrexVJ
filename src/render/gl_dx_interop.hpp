#pragma once

#include "media/gpu_surface.hpp"
#include "render/gl_util.hpp"

#include <memory>
#include <string>

namespace nvj {

class DxInterop {
public:
    DxInterop();
    ~DxInterop();
    DxInterop(const DxInterop&) = delete;
    DxInterop& operator=(const DxInterop&) = delete;

    static bool built();
    bool copyInto(const GpuSurface& surface, GLuint target, std::string& error);
    void release();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}
