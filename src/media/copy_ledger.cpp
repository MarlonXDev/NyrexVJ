#include "media/copy_ledger.hpp"

namespace nvj {

const char* copyRouteName(CopyRoute route) {
    switch (route) {
    case CopyRoute::CpuDownload:
        return "cpu-download";
    case CopyRoute::CpuDecode:
        return "cpu-decode";
    default:
        return "none";
    }
}

CopyRoute copyRouteFor(DecodePath path) {
    switch (path) {
    case DecodePath::Hardware:
        return CopyRoute::CpuDownload;
    case DecodePath::Software:
    case DecodePath::HapGpu:
    case DecodePath::HapCpu:
        return CopyRoute::CpuDecode;
    default:
        return CopyRoute::None;
    }
}

void UploadLedger::record(const UploadWork& work, double presentMs, unsigned long long bytes) {
    const bool first = stats_.frames == 0;
    stats_.lastMs = presentMs;
    stats_.averageMs = first ? presentMs : stats_.averageMs * 0.9 + presentMs * 0.1;
    stats_.stagingMs = first ? work.stagingMs : stats_.stagingMs * 0.9 + work.stagingMs * 0.1;
    samples_.add(presentMs);
    const FrameSummary spread = samples_.summary();
    stats_.p50Ms = spread.p50;
    stats_.p95Ms = spread.p95;
    stats_.p99Ms = spread.p99;
    stats_.maxMs = spread.max;
    stats_.lastBytes = bytes;
    stats_.uploadBytes += bytes;
    stats_.stagingCopies += work.stagingCopies;
    stats_.textureUploads += work.textureUploads;
    stats_.conversionPasses += work.conversionPasses;
    ++stats_.frames;
}

void UploadLedger::reset() {
    stats_ = UploadStats{};
    samples_.clear();
}

unsigned long long copiesCounted(const VideoStatus& status) {
    return status.hardwareDownloads + status.stagingCopies + status.textureUploads;
}

void applyUploadStats(VideoStatus& status, const UploadStats& upload) {
    status.presented = upload.frames;
    status.stagingCopies = upload.stagingCopies;
    status.textureUploads = upload.textureUploads;
    status.conversionPasses = upload.conversionPasses;
    status.uploadBytes = upload.uploadBytes;
    status.stagingMs = upload.stagingMs;
    status.copiesPerPicture = 0.0;
    if (upload.frames == 0) {
        return;
    }
    const double presented = static_cast<double>(upload.frames);
    double perPicture = static_cast<double>(upload.stagingCopies + upload.textureUploads) / presented;
    if (status.decoded > 0) {
        perPicture += static_cast<double>(status.hardwareDownloads) / static_cast<double>(status.decoded);
    }
    status.copiesPerPicture = perPicture;
}

OpenMemory openMemoryDelta(const gpudiag::DriverMemory& before, const gpudiag::DriverMemory& after) {
    OpenMemory result;
    if (!before.measured() || !after.measured() || before.source != after.source) {
        return result;
    }
    result.measured = true;
    result.deltaBytes = static_cast<long long>(before.freeBytes) - static_cast<long long>(after.freeBytes);
    result.source = gpudiag::memorySourceName(after.source);
    return result;
}

void applyOpenMemory(VideoStatus& status, const OpenMemory& memory) {
    status.vramMeasured = memory.measured;
    status.vramOpenDeltaBytes = memory.measured ? memory.deltaBytes : 0;
    status.vramSource = memory.measured ? memory.source : std::string();
}

}
