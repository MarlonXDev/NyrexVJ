#pragma once

#include "core/frame_stats.hpp"
#include "core/gpu_diag.hpp"
#include "media/video_types.hpp"

#include <cstddef>
#include <string>

namespace nvj {

struct UploadStats {
    double lastMs = 0.0;
    double averageMs = 0.0;
    double p50Ms = 0.0;
    double p95Ms = 0.0;
    double p99Ms = 0.0;
    double maxMs = 0.0;
    double stagingMs = 0.0;
    unsigned long long lastBytes = 0;
    unsigned long long frames = 0;
    unsigned long long uploadBytes = 0;
    unsigned long long stagingCopies = 0;
    unsigned long long textureUploads = 0;
    unsigned long long conversionPasses = 0;
    unsigned long long cardCopies = 0;
};

struct UploadWork {
    unsigned long long stagingCopies = 0;
    unsigned long long textureUploads = 0;
    unsigned long long conversionPasses = 0;
    unsigned long long cardCopies = 0;
    double stagingMs = 0.0;
};

class UploadLedger {
public:
    static constexpr size_t kWindow = 120;

    void record(const UploadWork& work, double presentMs, unsigned long long bytes);
    void reset();
    const UploadStats& stats() const { return stats_; }

private:
    UploadStats stats_;
    FrameStats samples_{kWindow};
};

enum class Held { PictureOwner, PoolBuffer, Decoder, HardwareDevice };

constexpr size_t kHeldKinds = 4;

struct HeldCount {
    unsigned long long created = 0;
    unsigned long long released = 0;

    long long live() const { return static_cast<long long>(created) - static_cast<long long>(released); }
};

void noteHeld(Held what, bool created);
HeldCount heldCount(Held what);
const char* heldName(Held what);

struct OpenMemory {
    bool measured = false;
    long long deltaBytes = 0;
    std::string source;
};

CopyRoute copyRouteFor(DecodePath path);
unsigned long long copiesCounted(const VideoStatus& status);
void applyUploadStats(VideoStatus& status, const UploadStats& upload);
OpenMemory openMemoryDelta(const gpudiag::DriverMemory& before, const gpudiag::DriverMemory& after);
void applyOpenMemory(VideoStatus& status, const OpenMemory& memory);

}
