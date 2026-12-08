#include "check.hpp"

#include "core/gpu_diag.hpp"
#include "media/copy_ledger.hpp"
#include "media/playback_driver.hpp"
#include "media/video_decoder.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace {

namespace fs = std::filesystem;

const fs::path kData = NYREXVJ_TEST_DATA;

bool videoAvailable() {
    const nvj::VideoSupport support = nvj::videoSupport();
    return support.compiled && support.loaded;
}

bool videoRequired() {
    const char* value = std::getenv("NYREXVJ_REQUIRE_VIDEO");
    return value != nullptr && *value != '\0';
}

nvj::VideoOptions softwareGpuConversion() {
    nvj::VideoOptions options;
    options.mode = nvj::VideoDecodeMode::ForceSoftware;
    return options;
}

nvj::VideoOptions softwareProcessorConversion() {
    nvj::VideoOptions options;
    options.mode = nvj::VideoDecodeMode::ForceSoftware;
    options.gpuConversion = false;
    options.hapDirect = false;
    options.compressedTextures = false;
    return options;
}

unsigned long long tightBytes(const nvj::VideoFrame& frame) {
    unsigned long long bytes = 0;
    for (int i = 0; i < frame.planeCount; ++i) {
        const nvj::VideoPlane& plane = frame.planes[static_cast<size_t>(i)];
        if (frame.layout == nvj::VideoLayout::Compressed) {
            bytes += static_cast<unsigned long long>(plane.stride) * static_cast<unsigned long long>((plane.height + 3) / 4);
        } else {
            bytes += static_cast<unsigned long long>(plane.width) * static_cast<unsigned long long>(plane.channels) * static_cast<unsigned long long>(plane.bytes) * static_cast<unsigned long long>(plane.height);
        }
    }
    return bytes;
}

struct MirroredUploader {
    nvj::UploadLedger ledger;
    unsigned long long lastId = 0;
    unsigned long long distinctPictures = 0;
    unsigned long long expectedBytes = 0;
    unsigned long long expectedPasses = 0;

    bool present(const nvj::VideoFrame& frame) {
        if (frame.id == lastId) {
            return false;
        }
        lastId = frame.id;
        nvj::UploadWork work;
        work.stagingCopies = 1;
        work.textureUploads = 1;
        const bool converts = frame.layout != nvj::VideoLayout::Rgba && frame.layout != nvj::VideoLayout::Compressed;
        work.conversionPasses = converts ? 1 : 0;
        work.stagingMs = 0.01;
        ledger.record(work, 0.2, tightBytes(frame));
        ++distinctPictures;
        expectedBytes += tightBytes(frame);
        expectedPasses += work.conversionPasses;
        return true;
    }
};

std::shared_ptr<const nvj::VideoFrame> fetchAt(nvj::VideoDecoder& decoder, double time) {
    const auto start = std::chrono::steady_clock::now();
    while (std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() < 8.0) {
        const std::shared_ptr<const nvj::VideoFrame> frame = decoder.frameAt(time + 0.0005);
        if (frame && std::abs(frame->time - time) < 0.0015) {
            return frame;
        }
        if (decoder.failed()) {
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(3));
    }
    return nullptr;
}

std::shared_ptr<const nvj::VideoFrame> fetchNear(nvj::VideoDecoder& decoder, double seconds, double period) {
    const auto start = std::chrono::steady_clock::now();
    while (std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() < 8.0) {
        const std::shared_ptr<const nvj::VideoFrame> frame = decoder.frameAt(seconds);
        if (frame && frame->time <= seconds + 1.0e-6 && seconds - frame->time < period + 1.0e-6) {
            return frame;
        }
        if (decoder.failed()) {
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(3));
    }
    return nullptr;
}

nvj::VideoStatus combined(const nvj::VideoDecoder& decoder, const MirroredUploader& uploader) {
    nvj::VideoStatus status = decoder.status();
    nvj::applyUploadStats(status, uploader.ledger.stats());
    return status;
}

bool notBelow(const nvj::VideoStatus& before, const nvj::VideoStatus& after) {
    return after.decoded >= before.decoded && after.hardwareDownloads >= before.hardwareDownloads && after.downloadBytes >= before.downloadBytes && after.cpuConversions >= before.cpuConversions && after.presented >= before.presented && after.stagingCopies >= before.stagingCopies && after.textureUploads >= before.textureUploads && after.conversionPasses >= before.conversionPasses && after.uploadBytes >= before.uploadBytes && after.seeks >= before.seeks;
}

void checkUploadSide(const nvj::VideoStatus& status, const MirroredUploader& uploader) {
    CHECK(status.presented == uploader.distinctPictures);
    CHECK(status.stagingCopies == status.presented);
    CHECK(status.textureUploads == status.presented);
    CHECK(status.conversionPasses == uploader.expectedPasses);
    CHECK(status.uploadBytes == uploader.expectedBytes);
    CHECK(status.presented <= status.decoded);
}

void checkSoftwareRoute(const nvj::VideoStatus& status) {
    CHECK(status.path == nvj::DecodePath::Software);
    CHECK(status.copyRoute == nvj::CopyRoute::CpuDecode);
    CHECK(std::string(nvj::copyRouteName(status.copyRoute)) == "cpu-decode");
    CHECK(status.hardwareDownloads == 0 && status.downloadBytes == 0 && status.downloadMs == 0.0);
    CHECK(status.presented > 0);
    CHECK(std::abs(status.copiesPerPicture - 2.0) < 1.0e-9);
    CHECK(nvj::copiesCounted(status) == status.presented * 2);
}

void testNamesAndDefaults() {
    CHECK(std::string(nvj::copyRouteName(nvj::CopyRoute::None)) == "none");
    CHECK(std::string(nvj::copyRouteName(nvj::CopyRoute::CpuDownload)) == "cpu-download");
    CHECK(std::string(nvj::copyRouteName(nvj::CopyRoute::CpuDecode)) == "cpu-decode");
    for (const nvj::CopyRoute route : {nvj::CopyRoute::None, nvj::CopyRoute::CpuDownload, nvj::CopyRoute::CpuDecode}) {
        const std::string name = nvj::copyRouteName(route);
        CHECK(name.find("zero") == std::string::npos && name.find("interop") == std::string::npos);
    }
    CHECK(nvj::copyRouteFor(nvj::DecodePath::None) == nvj::CopyRoute::None);
    CHECK(nvj::copyRouteFor(nvj::DecodePath::Hardware) == nvj::CopyRoute::CpuDownload);
    CHECK(nvj::copyRouteFor(nvj::DecodePath::Software) == nvj::CopyRoute::CpuDecode);
    CHECK(nvj::copyRouteFor(nvj::DecodePath::HapGpu) == nvj::CopyRoute::CpuDecode);
    CHECK(nvj::copyRouteFor(nvj::DecodePath::HapCpu) == nvj::CopyRoute::CpuDecode);

    const nvj::VideoStatus fresh;
    CHECK(fresh.copyRoute == nvj::CopyRoute::None);
    CHECK(fresh.presented == 0 && fresh.stagingCopies == 0 && fresh.textureUploads == 0 && fresh.conversionPasses == 0 && fresh.uploadBytes == 0);
    CHECK(fresh.stagingMs == 0.0 && fresh.copiesPerPicture == 0.0);
    CHECK(!fresh.vramMeasured && fresh.vramOpenDeltaBytes == 0 && fresh.vramSource.empty());
    CHECK(nvj::copiesCounted(fresh) == 0);

    const nvj::VideoOptions options;
    CHECK(options.maxDimension == 1920 && options.mode == nvj::VideoDecodeMode::Auto && options.gpu == "auto");
    CHECK(options.gpuConversion && options.hapDirect && options.compressedTextures && options.hardwareFailure.empty());
    const nvj::UploadStats stats;
    CHECK(stats.frames == 0 && stats.p50Ms == 0.0 && stats.p95Ms == 0.0 && stats.p99Ms == 0.0 && stats.maxMs == 0.0);
}

void testLedgerPercentiles() {
    nvj::UploadWork work;
    work.stagingCopies = 1;
    work.textureUploads = 1;
    work.conversionPasses = 1;
    work.stagingMs = 0.5;
    nvj::UploadLedger ledger;
    for (int i = 1; i <= 100; ++i) {
        ledger.record(work, static_cast<double>(i), 1000);
    }
    CHECK(ledger.stats().frames == 100);
    CHECK(ledger.stats().p50Ms == 50.0 && ledger.stats().p95Ms == 95.0 && ledger.stats().p99Ms == 99.0 && ledger.stats().maxMs == 100.0);
    CHECK(ledger.stats().stagingCopies == 100 && ledger.stats().textureUploads == 100 && ledger.stats().conversionPasses == 100);
    CHECK(ledger.stats().uploadBytes == 100000 && ledger.stats().lastBytes == 1000 && ledger.stats().lastMs == 100.0);
    CHECK(std::abs(ledger.stats().stagingMs - 0.5) < 1.0e-9);
    for (int i = 101; i <= 200; ++i) {
        ledger.record(work, static_cast<double>(i), 1000);
    }
    CHECK(ledger.stats().frames == 200);
    CHECK(ledger.stats().p50Ms == 140.0 && ledger.stats().p95Ms == 194.0 && ledger.stats().p99Ms == 198.0 && ledger.stats().maxMs == 200.0);
    CHECK(ledger.stats().uploadBytes == 200000);

    nvj::UploadLedger noisy;
    unsigned int seed = 12345;
    for (int i = 0; i < 500; ++i) {
        seed = seed * 1664525u + 1013904223u;
        noisy.record(work, 0.1 + static_cast<double>(seed >> 16) / 6553.6, 64);
        const nvj::UploadStats& s = noisy.stats();
        CHECK(s.p50Ms <= s.p95Ms && s.p95Ms <= s.p99Ms && s.p99Ms <= s.maxMs);
    }

    nvj::UploadLedger single;
    single.record(work, 7.0, 10);
    CHECK(single.stats().p50Ms == 7.0 && single.stats().p95Ms == 7.0 && single.stats().p99Ms == 7.0 && single.stats().averageMs == 7.0);
}

void testLedgerReset() {
    nvj::UploadWork work;
    work.stagingCopies = 1;
    work.textureUploads = 1;
    nvj::UploadLedger ledger;
    for (int i = 0; i < 30; ++i) {
        ledger.record(work, 40.0, 500);
    }
    ledger.reset();
    const nvj::UploadStats& cleared = ledger.stats();
    CHECK(cleared.frames == 0 && cleared.stagingCopies == 0 && cleared.textureUploads == 0 && cleared.conversionPasses == 0 && cleared.uploadBytes == 0 && cleared.lastBytes == 0);
    CHECK(cleared.lastMs == 0.0 && cleared.averageMs == 0.0 && cleared.p50Ms == 0.0 && cleared.p95Ms == 0.0 && cleared.p99Ms == 0.0 && cleared.maxMs == 0.0 && cleared.stagingMs == 0.0);
    ledger.record(work, 2.0, 100);
    CHECK(ledger.stats().frames == 1 && ledger.stats().p50Ms == 2.0 && ledger.stats().maxMs == 2.0 && ledger.stats().averageMs == 2.0);
}

nvj::UploadStats uploadsOf(unsigned long long pictures, unsigned long long passesPerPicture) {
    nvj::UploadWork work;
    work.stagingCopies = 1;
    work.textureUploads = 1;
    work.conversionPasses = passesPerPicture;
    work.stagingMs = 0.3;
    nvj::UploadLedger ledger;
    for (unsigned long long i = 0; i < pictures; ++i) {
        ledger.record(work, 0.5, 4096);
    }
    return ledger.stats();
}

void testCopyAccounts() {
    {
        nvj::VideoStatus status;
        status.path = nvj::DecodePath::Hardware;
        status.copyRoute = nvj::copyRouteFor(status.path);
        status.decoded = 100;
        status.hardwareDownloads = 100;
        status.downloadBytes = 100u * 3110400u;
        status.downloadMs = 1.5;
        nvj::applyUploadStats(status, uploadsOf(100, 1));
        CHECK(status.copyRoute == nvj::CopyRoute::CpuDownload);
        CHECK(status.presented == 100 && status.stagingCopies == 100 && status.textureUploads == 100 && status.conversionPasses == 100);
        CHECK(nvj::copiesCounted(status) == 300);
        CHECK(std::abs(status.copiesPerPicture - 3.0) < 1.0e-9);
        CHECK(status.hardwareDownloads == 100 && status.decoded == 100 && status.downloadBytes == 100u * 3110400u && status.downloadMs == 1.5);
        CHECK(status.uploadBytes == 100u * 4096u && std::abs(status.stagingMs - 0.3) < 1.0e-9);
    }
    {
        nvj::VideoStatus status;
        status.path = nvj::DecodePath::Hardware;
        status.decoded = 100;
        status.hardwareDownloads = 120;
        nvj::applyUploadStats(status, uploadsOf(80, 1));
        CHECK(std::abs(status.copiesPerPicture - 3.2) < 1.0e-9);
        CHECK(nvj::copiesCounted(status) == 120 + 80 + 80);
    }
    {
        nvj::VideoStatus status;
        status.path = nvj::DecodePath::Software;
        status.decoded = 50;
        nvj::applyUploadStats(status, uploadsOf(50, 1));
        CHECK(std::abs(status.copiesPerPicture - 2.0) < 1.0e-9 && status.conversionPasses == 50);
    }
    {
        nvj::VideoStatus status;
        status.path = nvj::DecodePath::Software;
        status.decoded = 50;
        status.cpuConversions = 50;
        nvj::applyUploadStats(status, uploadsOf(50, 0));
        CHECK(std::abs(status.copiesPerPicture - 2.0) < 1.0e-9 && status.conversionPasses == 0 && status.cpuConversions == 50);
    }
    {
        nvj::VideoStatus status;
        status.path = nvj::DecodePath::HapGpu;
        status.decoded = 20;
        nvj::applyUploadStats(status, uploadsOf(20, 0));
        CHECK(std::abs(status.copiesPerPicture - 2.0) < 1.0e-9 && status.conversionPasses == 0);
    }
    {
        nvj::VideoStatus status;
        status.path = nvj::DecodePath::Hardware;
        status.decoded = 5;
        status.hardwareDownloads = 5;
        nvj::applyUploadStats(status, nvj::UploadStats{});
        CHECK(status.presented == 0 && status.copiesPerPicture == 0.0);
        CHECK(status.hardwareDownloads == 5);
    }
    {
        nvj::VideoStatus status;
        status.path = nvj::DecodePath::HardwareGpuFrame;
        status.copyRoute = nvj::copyRouteFor(status.path);
        status.decoded = 60;
        nvj::UploadLedger ledger;
        nvj::UploadWork work;
        work.conversionPasses = 1;
        work.cardCopies = 1;
        for (int i = 0; i < 60; ++i) {
            ledger.record(work, 0.2, 0);
        }
        nvj::applyUploadStats(status, ledger.stats());
        CHECK(status.copyRoute == nvj::CopyRoute::GpuInterop);
        CHECK(std::string(nvj::copyRouteName(status.copyRoute)) == "gpu-interop");
        CHECK(status.cardCopies == 60 && status.stagingCopies == 0 && status.textureUploads == 0 && status.hardwareDownloads == 0);
        CHECK(std::abs(status.copiesPerPicture - 1.0) < 1.0e-9);
        CHECK(nvj::copiesCounted(status) == 60);
    }
    for (const nvj::DecodePath path : {nvj::DecodePath::Software, nvj::DecodePath::Hardware, nvj::DecodePath::HapGpu, nvj::DecodePath::HapCpu}) {
        for (const unsigned long long pictures : {1ull, 2ull, 17ull, 400ull}) {
            nvj::VideoStatus status;
            status.path = path;
            status.decoded = pictures;
            status.hardwareDownloads = path == nvj::DecodePath::Hardware ? pictures : 0;
            nvj::applyUploadStats(status, uploadsOf(pictures, 1));
            CHECK(status.copiesPerPicture >= 2.0 - 1.0e-9);
            CHECK(status.copiesPerPicture > 0.0);
        }
    }
}

void testOpenMemory() {
    const nvj::gpudiag::DriverMemory none;
    nvj::gpudiag::NvxRaw before;
    before.dedicatedKb = 8ll * 1024 * 1024;
    before.availableKb = 6ll * 1024 * 1024;
    before.evictedKb = 0;
    before.evictionCount = 0;
    nvj::gpudiag::NvxRaw after = before;
    after.availableKb = before.availableKb - 512ll * 1024;
    const nvj::gpudiag::DriverMemory nvxBefore = nvj::gpudiag::fromNvx(before);
    const nvj::gpudiag::DriverMemory nvxAfter = nvj::gpudiag::fromNvx(after);

    const nvj::OpenMemory used = nvj::openMemoryDelta(nvxBefore, nvxAfter);
    CHECK(used.measured && used.deltaBytes == 512ll * 1024 * 1024 && used.source == "GL_NVX_gpu_memory_info");
    const nvj::OpenMemory freed = nvj::openMemoryDelta(nvxAfter, nvxBefore);
    CHECK(freed.measured && freed.deltaBytes == -512ll * 1024 * 1024);
    const nvj::OpenMemory same = nvj::openMemoryDelta(nvxBefore, nvxBefore);
    CHECK(same.measured && same.deltaBytes == 0);

    CHECK(!nvj::openMemoryDelta(none, nvxAfter).measured);
    CHECK(!nvj::openMemoryDelta(nvxBefore, none).measured);
    CHECK(!nvj::openMemoryDelta(none, none).measured);
    CHECK(nvj::openMemoryDelta(none, none).deltaBytes == 0 && nvj::openMemoryDelta(none, none).source.empty());

    const nvj::gpudiag::DriverMemory ati = nvj::gpudiag::fromAti({2048ll * 1024, 0, 0, 0});
    const nvj::gpudiag::DriverMemory atiAfter = nvj::gpudiag::fromAti({1024ll * 1024, 0, 0, 0});
    const nvj::OpenMemory atiDelta = nvj::openMemoryDelta(ati, atiAfter);
    CHECK(atiDelta.measured && atiDelta.deltaBytes == 1024ll * 1024 * 1024 && atiDelta.source == "GL_ATI_meminfo");
    CHECK(!nvj::openMemoryDelta(nvxBefore, atiAfter).measured);

    nvj::VideoStatus status;
    nvj::applyOpenMemory(status, used);
    CHECK(status.vramMeasured && status.vramOpenDeltaBytes == 512ll * 1024 * 1024 && status.vramSource == "GL_NVX_gpu_memory_info");
    nvj::applyOpenMemory(status, nvj::OpenMemory{});
    CHECK(!status.vramMeasured && status.vramOpenDeltaBytes == 0 && status.vramSource.empty());
}

void testSoftwareRoutes() {
    std::string error;
    {
        nvj::VideoDecoder decoder;
        CHECK(decoder.open((kData / "test_index_h264.mp4").string(), error, softwareGpuConversion()));
        MirroredUploader uploader;
        int shown = 0;
        for (int k = 0; k < 40; ++k) {
            const std::shared_ptr<const nvj::VideoFrame> frame = fetchAt(decoder, k * 0.04);
            if (frame && uploader.present(*frame)) {
                ++shown;
            }
        }
        CHECK(shown == 40);
        const nvj::VideoStatus status = combined(decoder, uploader);
        checkSoftwareRoute(status);
        checkUploadSide(status, uploader);
        CHECK(status.presented == 40 && status.cpuConversions == 0);
        CHECK(status.conversionPasses == status.presented);
        CHECK(status.decoded >= status.presented);
    }
    {
        nvj::VideoDecoder decoder;
        CHECK(decoder.open((kData / "test_index_h264.mp4").string(), error, softwareProcessorConversion()));
        MirroredUploader uploader;
        for (int k = 0; k < 40; ++k) {
            const std::shared_ptr<const nvj::VideoFrame> frame = fetchAt(decoder, k * 0.04);
            if (frame) {
                uploader.present(*frame);
            }
        }
        const nvj::VideoStatus status = combined(decoder, uploader);
        checkSoftwareRoute(status);
        checkUploadSide(status, uploader);
        CHECK(status.presented == 40);
        CHECK(status.conversionPasses == 0);
        CHECK(status.cpuConversions >= status.decoded && status.decoded >= status.presented);
    }
    {
        nvj::VideoDecoder decoder;
        CHECK(decoder.open((kData / "test_hap.mov").string(), error, nvj::VideoOptions()));
        MirroredUploader uploader;
        const double period = 1.0 / std::max(decoder.info().fps, 1.0);
        for (int k = 0; k < 10; ++k) {
            const std::shared_ptr<const nvj::VideoFrame> frame = fetchAt(decoder, k * period);
            if (frame) {
                uploader.present(*frame);
            }
        }
        const nvj::VideoStatus status = combined(decoder, uploader);
        CHECK(status.path == nvj::DecodePath::HapGpu);
        CHECK(status.copyRoute == nvj::CopyRoute::CpuDecode);
        CHECK(status.presented == 10 && status.hardwareDownloads == 0 && status.conversionPasses == 0);
        CHECK(std::abs(status.copiesPerPicture - 2.0) < 1.0e-9);
        checkUploadSide(status, uploader);
    }
}

void testSeekKeepsCountersConsistent() {
    std::string error;
    nvj::VideoDecoder decoder;
    CHECK(decoder.open((kData / "test_index_h264.mp4").string(), error, softwareGpuConversion()));
    MirroredUploader uploader;
    nvj::VideoStatus previous = combined(decoder, uploader);
    const double targets[] = {1.0, 0.0, 2.3, 1.2, 0.5, 1.2, 0.08};
    for (const double target : targets) {
        const double aligned = std::floor(target * 25.0 + 1.0e-6) * 0.04;
        const std::shared_ptr<const nvj::VideoFrame> frame = fetchAt(decoder, aligned);
        CHECK(frame != nullptr);
        if (frame) {
            uploader.present(*frame);
        }
        const nvj::VideoStatus now = combined(decoder, uploader);
        CHECK(notBelow(previous, now));
        checkSoftwareRoute(now);
        checkUploadSide(now, uploader);
        previous = now;
    }
    CHECK(previous.seeks > 3);
    CHECK(previous.presented == 7);
    CHECK(!decoder.failed());
}

void testLoopKeepsCountersConsistent() {
    std::string error;
    nvj::VideoDecoder decoder;
    CHECK(decoder.open((kData / "test_index_h264.mp4").string(), error, softwareGpuConversion()));
    nvj::PlaybackDriver driver;
    driver.setPlayback(nvj::ClipPlayback{});
    MirroredUploader uploader;
    nvj::VideoStatus previous = combined(decoder, uploader);
    const double period = 0.04;
    int steps = 0;
    for (int k = 0; k < 90; ++k) {
        double seconds = 0.0;
        if (!driver.drive(decoder, decoder.info(), 0.01 + k * period, 0.0, seconds)) {
            break;
        }
        const std::shared_ptr<const nvj::VideoFrame> frame = fetchNear(decoder, seconds, period);
        if (frame) {
            uploader.present(*frame);
        }
        ++steps;
        if (k % 10 == 9) {
            const nvj::VideoStatus now = combined(decoder, uploader);
            CHECK(notBelow(previous, now));
            checkSoftwareRoute(now);
            checkUploadSide(now, uploader);
            previous = now;
        }
    }
    CHECK(steps == 90);
    const nvj::VideoStatus last = combined(decoder, uploader);
    CHECK(last.presented > 60);
    CHECK(last.decoded >= last.presented);
    checkSoftwareRoute(last);
    checkUploadSide(last, uploader);
    CHECK(!decoder.failed());
}

void testClipSwitchStartsFromZero() {
    std::string error;
    MirroredUploader uploader;
    nvj::VideoStatus first;
    {
        nvj::VideoDecoder decoder;
        CHECK(decoder.open((kData / "test_index_h264.mp4").string(), error, softwareGpuConversion()));
        for (int k = 0; k < 12; ++k) {
            const std::shared_ptr<const nvj::VideoFrame> frame = fetchAt(decoder, k * 0.04);
            if (frame) {
                uploader.present(*frame);
            }
        }
        first = combined(decoder, uploader);
        CHECK(first.presented == 12 && first.decoded >= 12);
    }
    uploader.ledger.reset();
    uploader.distinctPictures = 0;
    uploader.expectedBytes = 0;
    uploader.expectedPasses = 0;
    uploader.lastId = 0;
    nvj::VideoDecoder next;
    CHECK(next.open((kData / "test_index_mjpeg.avi").string(), error, softwareGpuConversion()));
    nvj::VideoStatus opened = combined(next, uploader);
    CHECK(opened.presented == 0 && opened.stagingCopies == 0 && opened.textureUploads == 0 && opened.conversionPasses == 0 && opened.uploadBytes == 0);
    CHECK(opened.copiesPerPicture == 0.0);
    CHECK(opened.hardwareDownloads == 0 && opened.cpuConversions == 0);
    for (int k = 0; k < 5; ++k) {
        const std::shared_ptr<const nvj::VideoFrame> frame = fetchAt(next, k * 0.04);
        if (frame) {
            uploader.present(*frame);
        }
    }
    const nvj::VideoStatus after = combined(next, uploader);
    CHECK(after.presented == 5);
    checkSoftwareRoute(after);
    checkUploadSide(after, uploader);
}

void testReopenedDecoderDoesNotInheritCounters() {
    std::string error;
    nvj::VideoDecoder decoder;
    CHECK(decoder.open((kData / "test_index_h264.mp4").string(), error, softwareGpuConversion()));
    for (int k = 0; k < 8; ++k) {
        fetchAt(decoder, k * 0.04);
    }
    CHECK(decoder.status().decoded >= 8);
    decoder.close();
    CHECK(decoder.open((kData / "test_index_h264.mp4").string(), error, softwareGpuConversion()));
    const nvj::VideoStatus status = decoder.status();
    CHECK(status.cpuConversions == 0 && status.hardwareDownloads == 0 && status.downloadBytes == 0);
    CHECK(status.copyRoute == nvj::CopyRoute::CpuDecode);
    CHECK(status.seeks <= 1);
}

}

int main() {
    const fs::path scratch = fs::temp_directory_path() / "nyrexvj_zero_copy_test";
    std::error_code ec;
    fs::remove_all(scratch, ec);
    fs::create_directories(scratch, ec);
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", (scratch / "data").string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", (scratch / "data").string().c_str(), 1);
#endif
    testNamesAndDefaults();
    testLedgerPercentiles();
    testLedgerReset();
    testCopyAccounts();
    testOpenMemory();
    if (videoAvailable()) {
        testSoftwareRoutes();
        testSeekKeepsCountersConsistent();
        testLoopKeepsCountersConsistent();
        testClipSwitchStartsFromZero();
        testReopenedDecoderDoesNotInheritCounters();
    } else if (videoRequired()) {
        CHECK(videoAvailable());
    } else {
        std::printf("decoder tests skipped: FFmpeg is not available\n");
    }
    fs::remove_all(scratch, ec);
    return testing::finish();
}
