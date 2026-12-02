#include "media/gpu_adapters.hpp"

namespace nvj {

std::vector<GpuAdapter> listGpuAdapters() {
    return listRenderNodes("/sys/class/drm");
}

}
