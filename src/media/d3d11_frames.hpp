#pragma once

#include "media/gpu_surface.hpp"

#include <memory>
#include <string>

struct AVFrame;

namespace nvj {

class D3D11FrameConverter {
public:
    D3D11FrameConverter();
    ~D3D11FrameConverter();
    D3D11FrameConverter(const D3D11FrameConverter&) = delete;
    D3D11FrameConverter& operator=(const D3D11FrameConverter&) = delete;

    static bool built();
    bool convert(const AVFrame& frame, std::shared_ptr<GpuSurface>& out, std::string& error);
    void release();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}
