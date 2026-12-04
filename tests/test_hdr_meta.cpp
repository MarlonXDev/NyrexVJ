#include "check.hpp"

#include "core/hdr_metadata.hpp"
#include "media/video_decoder.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>

namespace {

namespace fs = std::filesystem;

const fs::path kData = NYREXVJ_TEST_DATA;

bool videoRequired() {
    const char* value = std::getenv("NYREXVJ_REQUIRE_VIDEO");
    return value != nullptr && *value != '\0';
}

nvj::VideoOptions cpuOptions() {
    nvj::VideoOptions options;
    options.gpuConversion = false;
    options.hapDirect = false;
    options.compressedTextures = false;
    options.mode = nvj::VideoDecodeMode::ForceSoftware;
    return options;
}

nvj::VideoOptions gpuOptions() {
    nvj::VideoOptions options;
    options.mode = nvj::VideoDecodeMode::ForceSoftware;
    return options;
}

std::shared_ptr<const nvj::VideoFrame> firstFrame(nvj::VideoDecoder& decoder, double time) {
    const auto start = std::chrono::steady_clock::now();
    while (std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() < 5.0) {
        std::shared_ptr<const nvj::VideoFrame> frame = decoder.frameAt(time);
        if (frame) {
            return frame;
        }
        if (decoder.failed()) {
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return nullptr;
}

void testMetadataClip(const nvj::VideoOptions& options, bool expectFrameCopy) {
    nvj::VideoDecoder decoder;
    std::string error;
    CHECK(decoder.open((kData / "test_hdr_pq_meta.mp4").string(), error, options));
    const std::shared_ptr<const nvj::VideoFrame> frame = firstFrame(decoder, 0.0);
    CHECK(frame != nullptr);
    const std::shared_ptr<const nvj::VideoFrame> later = firstFrame(decoder, 0.5);
    CHECK(later != nullptr);
    const nvj::VideoStatus status = decoder.status();
    CHECK(status.transfer == "PQ");
    CHECK(status.primariesCode == 9);
    CHECK(status.hdr.known());
    CHECK(status.hdr.hasContentLight && status.hdr.maxCll == 900 && status.hdr.maxFall == 300);
    CHECK(status.hdr.hasMasteringLuminance && status.hdr.masteringMaxNits == 4000.0 && status.hdr.masteringMinNits == 0.005);
    CHECK(status.hdr.hasMasteringPrimaries);
    CHECK(nvj::hdrMasteringGamut(status.hdr) == nvj::Primaries::DisplayP3);
    CHECK(nvj::hdrContentPeakNits(status.hdr) == 900.0);
    CHECK(nvj::hdrSummaryText(status.transfer, status.primariesCode, status.hdr) == "PQ, BT.2020, 900 nit");
    if (expectFrameCopy && frame && later) {
        CHECK(frame->transfer == 16 && frame->primaries == 9);
        CHECK(frame->hdr == status.hdr);
        CHECK(later->hdr == status.hdr);
        const nvj::HdrToSdr applied = nvj::applyHdrMetadata(nvj::HdrToSdr{}, frame->primaries, frame->hdr);
        CHECK(applied.peak == 900.0 && applied.primaries == nvj::Primaries::Rec2020);
    }
}

void testHlgMetadataClip() {
    nvj::VideoDecoder decoder;
    std::string error;
    CHECK(decoder.open((kData / "test_hdr_hlg_meta.mp4").string(), error, gpuOptions()));
    const std::shared_ptr<const nvj::VideoFrame> frame = firstFrame(decoder, 0.0);
    CHECK(frame != nullptr);
    const nvj::VideoStatus status = decoder.status();
    CHECK(status.transfer == "HLG" && status.primariesCode == 9);
    CHECK(status.hdr.hasContentLight && status.hdr.maxCll == 500 && status.hdr.maxFall == 200);
    CHECK(!status.hdr.hasMasteringLuminance && !status.hdr.hasMasteringPrimaries);
    CHECK(nvj::hdrContentPeakNits(status.hdr) == 500.0);
    CHECK(nvj::hdrSummaryText(status.transfer, status.primariesCode, status.hdr) == "HLG, BT.2020, 500 nit");
    if (frame) {
        CHECK(frame->transfer == 18 && frame->hdr == status.hdr);
    }
}

void testClipWithoutSideData(const char* file, const char* transfer, int primariesCode, nvj::Primaries expectedPrimaries) {
    nvj::VideoDecoder decoder;
    std::string error;
    CHECK(decoder.open((kData / file).string(), error, gpuOptions()));
    const std::shared_ptr<const nvj::VideoFrame> frame = firstFrame(decoder, 0.0);
    CHECK(frame != nullptr);
    const nvj::VideoStatus status = decoder.status();
    CHECK(status.transfer == transfer);
    CHECK(status.primariesCode == primariesCode);
    CHECK(!status.hdr.known());
    CHECK(status.hdr == nvj::HdrStreamInfo{});
    if (frame) {
        CHECK(!frame->hdr.known());
        const nvj::HdrToSdr base;
        const nvj::HdrToSdr applied = nvj::applyHdrMetadata(base, frame->primaries, frame->hdr);
        CHECK(applied.peak == base.peak && applied.primaries == expectedPrimaries);
    }
}

void testSdrClip() {
    nvj::VideoDecoder decoder;
    std::string error;
    CHECK(decoder.open((kData / "test_h264.mp4").string(), error, gpuOptions()));
    const std::shared_ptr<const nvj::VideoFrame> frame = firstFrame(decoder, 0.0);
    CHECK(frame != nullptr);
    const nvj::VideoStatus status = decoder.status();
    CHECK(status.transfer.empty());
    CHECK(!status.hdr.known());
    if (frame) {
        CHECK(!frame->hdr.known());
    }
}

void testReopenForgets() {
    nvj::VideoDecoder decoder;
    std::string error;
    CHECK(decoder.open((kData / "test_hdr_pq_meta.mp4").string(), error, gpuOptions()));
    CHECK(firstFrame(decoder, 0.0) != nullptr);
    CHECK(decoder.status().hdr.known());
    decoder.close();
    CHECK(decoder.open((kData / "test_hdr_hlg.mp4").string(), error, gpuOptions()));
    CHECK(firstFrame(decoder, 0.0) != nullptr);
    const nvj::VideoStatus status = decoder.status();
    CHECK(status.transfer == "HLG");
    CHECK(!status.hdr.known());
}

}

int main() {
    const nvj::VideoSupport support = nvj::videoSupport();
    if (!support.compiled) {
        CHECK(!videoRequired());
        std::printf("HDR metadata from video skipped: built without the FFmpeg headers\n");
        return testing::finish();
    }
    if (!support.loaded) {
        CHECK(!videoRequired());
        std::printf("HDR metadata from video skipped: FFmpeg libraries not found (%s)\n", support.problem.c_str());
        return testing::finish();
    }
    testMetadataClip(gpuOptions(), true);
    testMetadataClip(cpuOptions(), false);
    testHlgMetadataClip();
    testClipWithoutSideData("test_hdr_pq.mp4", "PQ", 9, nvj::Primaries::Rec2020);
    testClipWithoutSideData("test_hdr_hlg.mp4", "HLG", 9, nvj::Primaries::Rec2020);
    testClipWithoutSideData("test_hdr_pq_709.mp4", "PQ", 1, nvj::Primaries::Rec709);
    testSdrClip();
    testReopenForgets();
    return testing::finish();
}
