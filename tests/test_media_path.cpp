#include "check.hpp"

#include "media/copy_ledger.hpp"
#include "media/video_decoder.hpp"
#include "media/video_hardware.hpp"
#include "media/video_path.hpp"

#ifdef NYREXVJ_HAVE_FFMPEG
#include "media/video_hardware_internal.hpp"
#endif

#include <nlohmann/json.hpp>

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

nvj::GpuAdapter card(const std::string& name, unsigned vendor, unsigned long long bytes, int index, const std::string& node = std::string(), bool software = false) {
    nvj::GpuAdapter adapter;
    adapter.name = name;
    adapter.vendorId = vendor;
    adapter.dedicatedBytes = bytes;
    adapter.index = index;
    adapter.node = node;
    adapter.software = software;
    return adapter;
}

constexpr unsigned long long kGb = 1024ull * 1024ull * 1024ull;

nvj::GpuAdapter rtx4080(int index = 0) {
    return card("NVIDIA GeForce RTX 4080", nvj::kVendorNvidia, 16 * kGb, index);
}

nvj::GpuAdapter intelGraphics(int index = 0) {
    return card("Intel(R) UHD Graphics 770", nvj::kVendorIntel, kGb / 2, index);
}

nvj::GpuAdapter radeon(int index = 0) {
    return card("AMD Radeon RX 7900 XT", nvj::kVendorAmd, 20 * kGb, index);
}

nvj::RendererIdentity drawing(const std::string& vendor = std::string(), const std::string& renderer = std::string()) {
    nvj::RendererIdentity identity;
    identity.vendor = vendor;
    identity.renderer = renderer;
    return identity;
}

nvj::RendererIdentity drawsOnNvidia() {
    return drawing("NVIDIA Corporation", "NVIDIA GeForce RTX 4080/PCIe/SSE2");
}

nvj::VideoPathQuery query(nvj::PathPlatform platform, const std::string& codec, int width, int height, const std::string& pixelFormat, nvj::VideoDecodeMode mode, std::vector<nvj::GpuAdapter> adapters) {
    nvj::VideoPathQuery q;
    q.platform = platform;
    q.codec = codec;
    q.width = width;
    q.height = height;
    q.pixelFormat = pixelFormat;
    q.mode = mode;
    q.adapters = std::move(adapters);
    return q;
}

void testNamesAndPlatforms() {
    CHECK(std::string(nvj::pathKindName(nvj::PathKind::None)) == "none");
    CHECK(std::string(nvj::pathKindName(nvj::PathKind::Software)) == "software");
    CHECK(std::string(nvj::pathKindName(nvj::PathKind::HardwareReadback)) == "hardware-readback");
    CHECK(std::string(nvj::pathKindName(nvj::PathKind::GpuFrame)) == "gpu-frame");
    CHECK(std::string(nvj::pathKindName(nvj::PathKind::HapCompressed)) == "hap-compressed");
    const nvj::PathKind kinds[] = {nvj::PathKind::None, nvj::PathKind::Software, nvj::PathKind::HardwareReadback, nvj::PathKind::GpuFrame, nvj::PathKind::HapCompressed};
    for (const nvj::PathKind kind : kinds) {
        const std::string text = std::string(nvj::pathKindName(kind)) + " " + nvj::pathKindText(kind);
        CHECK(text.find("zero copy") == std::string::npos);
        CHECK(text.find("interop") == std::string::npos);
        CHECK(std::string(nvj::pathKindText(kind)).size() > 5);
    }
#ifdef _WIN32
    CHECK(nvj::kGpuFrameBuilt);
#else
    CHECK(!nvj::kGpuFrameBuilt);
#endif
    CHECK(std::string(nvj::adapterMatchName(nvj::AdapterMatch::Same)) == "same");
    CHECK(std::string(nvj::adapterMatchName(nvj::AdapterMatch::Different)) == "different");
    CHECK(std::string(nvj::adapterMatchName(nvj::AdapterMatch::Unknown)) == "unknown");
    CHECK(std::string(nvj::hardwareFormatName(nvj::HardwareFormat::Nv12)) == "NV12");
    CHECK(std::string(nvj::hardwareFormatName(nvj::HardwareFormat::P010)) == "P010");
    CHECK(std::string(nvj::pathPlatformName(nvj::PathPlatform::Windows)) == "Windows");

    const std::vector<std::string> windows = {"d3d11va", "dxva2", "cuda", "qsv"};
    const std::vector<std::string> other = {"cuda", "vaapi", "qsv", "vdpau"};
    CHECK(nvj::hardwareBackendOrderFor(nvj::PathPlatform::Windows) == windows);
    CHECK(nvj::hardwareBackendOrderFor(nvj::PathPlatform::Linux) == other);
    CHECK(nvj::hardwareBackendOrderFor(nvj::PathPlatform::Other) == other);
    CHECK(nvj::hardwareBackendOrderFor(nvj::PathPlatform::Mac) == std::vector<std::string>{"videotoolbox"});
    CHECK(std::string(nvj::pathPlatformName(nvj::PathPlatform::Mac)) == "macOS");
    CHECK(nvj::hardwareBackendLabel("videotoolbox") == "VideoToolbox");
    CHECK(nvj::hardwareBackendOrder() == nvj::hardwareBackendOrderFor(nvj::currentPathPlatform()));
#ifdef _WIN32
    CHECK(nvj::currentPathPlatform() == nvj::PathPlatform::Windows);
#elif defined(__linux__)
    CHECK(nvj::currentPathPlatform() == nvj::PathPlatform::Linux);
#endif
}

void testFormatsAndWorth() {
    struct Row {
        const char* format;
        nvj::HardwareFormat expected;
    };
    const Row formats[] = {
        {"yuv420p", nvj::HardwareFormat::Nv12},
        {"yuvj420p", nvj::HardwareFormat::Nv12},
        {"nv12", nvj::HardwareFormat::Nv12},
        {"yuv420p10le", nvj::HardwareFormat::P010},
        {"p010le", nvj::HardwareFormat::P010},
        {"yuv422p", nvj::HardwareFormat::Other},
        {"yuv422p10le", nvj::HardwareFormat::Other},
        {"yuv444p", nvj::HardwareFormat::Other},
        {"yuv420p12le", nvj::HardwareFormat::Other},
        {"yuva420p", nvj::HardwareFormat::Other},
        {"rgba", nvj::HardwareFormat::Other},
        {"", nvj::HardwareFormat::Unknown},
    };
    for (const Row& row : formats) {
        CHECK(nvj::expectedHardwareFormat(row.format) == row.expected);
    }
    struct Worth {
        const char* codec;
        int width;
        int height;
        bool worth;
    };
    const Worth rows[] = {
        {"h264", 1920, 1080, true},
        {"h264", 1280, 720, true},
        {"h264", 1280, 719, false},
        {"h264", 1024, 576, false},
        {"h264", 128, 72, false},
        {"hevc", 3840, 2160, true},
        {"av1", 1920, 1080, true},
        {"vp9", 1920, 1080, true},
        {"mpeg4", 1920, 1080, false},
        {"mjpeg", 3840, 2160, false},
        {"prores", 1920, 1080, false},
        {"hap", 1920, 1080, false},
        {"", 1920, 1080, false},
    };
    for (const Worth& row : rows) {
        CHECK(nvj::worthHardware(row.codec, row.width, row.height) == row.worth);
    }
}

void testAdapterMatch() {
    const std::vector<nvj::GpuAdapter> single = {rtx4080()};
    std::string why;
    CHECK(nvj::matchAdapters(&single[0], drawsOnNvidia(), single, &why) == nvj::AdapterMatch::Same);
    CHECK(!why.empty());

    const std::vector<nvj::GpuAdapter> hybrid = {intelGraphics(0), rtx4080(1)};
    CHECK(nvj::matchAdapters(&hybrid[1], drawing("Intel", "Mesa Intel(R) UHD Graphics 770 (ADL-S GT1)"), hybrid, &why) == nvj::AdapterMatch::Different);
    CHECK(!why.empty());
    CHECK(nvj::matchAdapters(&hybrid[1], drawsOnNvidia(), hybrid, &why) == nvj::AdapterMatch::Same);
    CHECK(nvj::matchAdapters(&hybrid[0], drawsOnNvidia(), hybrid, &why) == nvj::AdapterMatch::Different);

    const std::vector<nvj::GpuAdapter> twoNvidia = {rtx4080(0), card("NVIDIA GeForce RTX 3060", nvj::kVendorNvidia, 12 * kGb, 1)};
    CHECK(nvj::matchAdapters(&twoNvidia[0], drawsOnNvidia(), twoNvidia, &why) == nvj::AdapterMatch::Same);
    CHECK(nvj::matchAdapters(&twoNvidia[1], drawsOnNvidia(), twoNvidia, &why) == nvj::AdapterMatch::Different);

    const std::vector<nvj::GpuAdapter> identical = {rtx4080(0), rtx4080(1)};
    CHECK(nvj::matchAdapters(&identical[0], drawsOnNvidia(), identical, &why) == nvj::AdapterMatch::Unknown);
    CHECK(!why.empty());

    const std::vector<nvj::GpuAdapter> nodes = {card("NVIDIA (renderD128)", nvj::kVendorNvidia, 0, 0, "/dev/dri/renderD128"), card("NVIDIA (renderD129)", nvj::kVendorNvidia, 0, 1, "/dev/dri/renderD129")};
    CHECK(nvj::matchAdapters(&nodes[0], drawsOnNvidia(), nodes, &why) == nvj::AdapterMatch::Unknown);

    CHECK(nvj::matchAdapters(&single[0], drawing("Mesa", "llvmpipe (LLVM 15.0.7, 256 bits)"), single, &why) == nvj::AdapterMatch::Different);
    CHECK(nvj::matchAdapters(&single[0], drawing("Microsoft Corporation", "GDI Generic"), single, &why) == nvj::AdapterMatch::Different);
    CHECK(nvj::matchAdapters(&single[0], drawing(), single, &why) == nvj::AdapterMatch::Unknown);
    CHECK(nvj::matchAdapters(nullptr, drawsOnNvidia(), single, &why) == nvj::AdapterMatch::Unknown);
    CHECK(nvj::matchAdapters(&single[0], drawing("Apple", "Apple M2"), single, &why) == nvj::AdapterMatch::Unknown);

    const std::vector<nvj::GpuAdapter> amdIntel = {radeon(0), intelGraphics(1)};
    CHECK(nvj::matchAdapters(&amdIntel[0], drawing("AMD", "AMD Radeon RX 7900 XT (radeonsi, navi31)"), amdIntel, &why) == nvj::AdapterMatch::Same);
    CHECK(nvj::matchAdapters(&amdIntel[0], drawing("Intel", "Mesa Intel(R) UHD Graphics 770"), amdIntel, &why) == nvj::AdapterMatch::Different);
    CHECK(nvj::matchAdapters(&amdIntel[1], drawing("AMD", "AMD Radeon RX 7900 XT"), amdIntel, &why) == nvj::AdapterMatch::Different);

    CHECK(nvj::gpuFrameRouteExists(nvj::PathPlatform::Windows, "d3d11va", nvj::kVendorNvidia));
    CHECK(!nvj::gpuFrameRouteExists(nvj::PathPlatform::Windows, "d3d11va", nvj::kVendorAmd));
    CHECK(!nvj::gpuFrameRouteExists(nvj::PathPlatform::Windows, "d3d11va", nvj::kVendorIntel));
    CHECK(!nvj::gpuFrameRouteExists(nvj::PathPlatform::Windows, "cuda", nvj::kVendorNvidia));
    CHECK(!nvj::gpuFrameRouteExists(nvj::PathPlatform::Linux, "d3d11va", nvj::kVendorNvidia));
    CHECK(!nvj::gpuFrameRouteExists(nvj::PathPlatform::Linux, "vaapi", nvj::kVendorIntel));
}

struct Expect {
    const char* name;
    nvj::VideoPathQuery query;
    nvj::PathKind kind;
    const char* code;
    bool tryHardware;
};

std::vector<Expect> choiceTable() {
    using nvj::PathKind;
    using nvj::PathPlatform;
    using nvj::VideoDecodeMode;
    const std::vector<nvj::GpuAdapter> one = {rtx4080()};
    std::vector<Expect> rows;
    rows.push_back({"4K H.264 on Windows with one card", query(PathPlatform::Windows, "h264", 3840, 2160, "yuv420p", VideoDecodeMode::Auto, one), PathKind::HardwareReadback, "hardware-readback", true});
    rows.push_back({"1080p HEVC 10 bit, prefer hardware", query(PathPlatform::Windows, "hevc", 1920, 1080, "yuv420p10le", VideoDecodeMode::PreferHardware, one), PathKind::HardwareReadback, "hardware-readback", true});
    rows.push_back({"4K AV1", query(PathPlatform::Windows, "av1", 3840, 2160, "yuv420p", VideoDecodeMode::Auto, one), PathKind::HardwareReadback, "hardware-readback", true});
    rows.push_back({"720p is the lower edge of Automatic", query(PathPlatform::Linux, "h264", 1280, 720, "yuv420p", VideoDecodeMode::Auto, one), PathKind::HardwareReadback, "hardware-readback", true});
    rows.push_back({"576p stays on the processor", query(PathPlatform::Linux, "h264", 1024, 576, "yuv420p", VideoDecodeMode::Auto, one), PathKind::Software, "small-picture", false});
    rows.push_back({"576p with prefer hardware is tried", query(PathPlatform::Linux, "h264", 1024, 576, "yuv420p", VideoDecodeMode::PreferHardware, one), PathKind::HardwareReadback, "hardware-readback", true});
    rows.push_back({"a light codec stays on the processor", query(PathPlatform::Linux, "mpeg4", 1920, 1080, "yuv420p", VideoDecodeMode::Auto, one), PathKind::Software, "light-codec", false});
    rows.push_back({"a light codec with prefer hardware is tried", query(PathPlatform::Linux, "mpeg4", 1920, 1080, "yuv420p", VideoDecodeMode::PreferHardware, one), PathKind::HardwareReadback, "hardware-readback", true});
    rows.push_back({"ProRes is never tried", query(PathPlatform::Windows, "prores", 3840, 2160, "yuv422p10le", VideoDecodeMode::PreferHardware, one), PathKind::Software, "software-only-codec", false});
    rows.push_back({"DXV is never tried", query(PathPlatform::Windows, "dxv", 1920, 1080, "rgba", VideoDecodeMode::Auto, one), PathKind::Software, "software-only-codec", false});
    rows.push_back({"DNxHD is never tried", query(PathPlatform::Linux, "dnxhd", 1920, 1080, "yuv422p", VideoDecodeMode::PreferHardware, one), PathKind::Software, "software-only-codec", false});
    rows.push_back({"force software", query(PathPlatform::Windows, "h264", 3840, 2160, "yuv420p", VideoDecodeMode::ForceSoftware, one), PathKind::Software, "mode-software", false});
    {
        nvj::VideoPathQuery alpha = query(PathPlatform::Windows, "h264", 1920, 1080, "yuva420p", VideoDecodeMode::Auto, one);
        alpha.streamHasAlpha = true;
        rows.push_back({"an alpha plane stays on the processor", alpha, PathKind::Software, "alpha-plane", false});
        alpha.mode = VideoDecodeMode::PreferHardware;
        rows.push_back({"an alpha plane with prefer hardware", alpha, PathKind::Software, "alpha-plane", false});
    }
    rows.push_back({"no card listed on Linux still asks the default devices", query(PathPlatform::Linux, "h264", 3840, 2160, "yuv420p", VideoDecodeMode::Auto, {}), PathKind::HardwareReadback, "hardware-readback", true});
    rows.push_back({"only the software adapter on Windows still asks the default device", query(PathPlatform::Windows, "h264", 1920, 1080, "yuv420p", VideoDecodeMode::Auto, {card("Microsoft Basic Render Driver", nvj::kVendorMicrosoft, 0, 0, std::string(), true)}), PathKind::HardwareReadback, "hardware-readback", true});
    rows.push_back({"a 4:2:2 stream is still tried", query(PathPlatform::Windows, "hevc", 1920, 1080, "yuv422p10le", VideoDecodeMode::Auto, one), PathKind::HardwareReadback, "hardware-readback", true});
    rows.push_back({"other platform", query(PathPlatform::Other, "h264", 1920, 1080, "yuv420p", VideoDecodeMode::Auto, {}), PathKind::HardwareReadback, "hardware-readback", true});
    {
        nvj::VideoPathQuery hap = query(PathPlatform::Windows, "hap", 1920, 1080, "", VideoDecodeMode::Auto, one);
        rows.push_back({"HAP direct", hap, PathKind::HapCompressed, "hap-direct", false});
        hap.mode = VideoDecodeMode::ForceSoftware;
        rows.push_back({"HAP direct does not depend on the decoder mode", hap, PathKind::HapCompressed, "hap-direct", false});
        hap.mode = VideoDecodeMode::Auto;
        hap.hap.optionOn = false;
        rows.push_back({"HAP with the option off", hap, PathKind::Software, "hap-option-off", false});
        hap.hap.optionOn = true;
        hap.hap.compressedTextures = false;
        rows.push_back({"HAP without compressed textures", hap, PathKind::Software, "hap-no-textures", false});
        hap.hap.compressedTextures = true;
        hap.hap.variantKnown = false;
        rows.push_back({"HAP variant not known", hap, PathKind::Software, "hap-variant", false});
        hap.hap.variantKnown = true;
        hap.hap.framesDirect = false;
        rows.push_back({"HAP frames need the processor", hap, PathKind::Software, "hap-frames", false});
    }
    return rows;
}

void testChoiceTable() {
    const std::vector<Expect> rows = choiceTable();
    for (const Expect& row : rows) {
        const nvj::VideoPathChoice choice = nvj::chooseVideoPath(row.query);
        const bool ok = choice.kind == row.kind && choice.code == row.code && choice.tryHardware == row.tryHardware && !choice.reason.empty();
        if (!ok) {
            std::fprintf(stderr, "choice table row failed: %s (kind %s, code %s)\n", row.name, nvj::pathKindName(choice.kind), choice.code.c_str());
        }
        CHECK(ok);
        CHECK(choice.kind != nvj::PathKind::GpuFrame);
        if (choice.tryHardware) {
            CHECK(choice.gpuFrameCode == "gpu-frame-not-built");
            CHECK(!choice.gpuFrameNote.empty());
            CHECK(choice.reason.find("zero") == std::string::npos);
        } else {
            CHECK(choice.gpuFrameCode.empty());
        }
    }
    const nvj::VideoPathChoice prores = nvj::chooseVideoPath(query(nvj::PathPlatform::Windows, "prores", 1920, 1080, "yuv422p10le", nvj::VideoDecodeMode::Auto, {}));
    CHECK(prores.reason == nvj::softwareOnlyReason("prores"));

    const nvj::VideoPathChoice windows = nvj::chooseVideoPath(query(nvj::PathPlatform::Windows, "h264", 3840, 2160, "yuv420p", nvj::VideoDecodeMode::Auto, {rtx4080()}));
    CHECK(windows.firstBackend == "d3d11va" && windows.firstCard == "NVIDIA GeForce RTX 4080");
    CHECK(windows.format == nvj::HardwareFormat::Nv12);
    const nvj::VideoPathChoice tenBit = nvj::chooseVideoPath(query(nvj::PathPlatform::Windows, "hevc", 3840, 2160, "yuv420p10le", nvj::VideoDecodeMode::Auto, {rtx4080()}));
    CHECK(tenBit.format == nvj::HardwareFormat::P010);
    const nvj::VideoPathChoice linuxNoCard = nvj::chooseVideoPath(query(nvj::PathPlatform::Linux, "h264", 3840, 2160, "yuv420p", nvj::VideoDecodeMode::Auto, {}));
    CHECK(linuxNoCard.firstBackend == "cuda" && linuxNoCard.firstCard.empty());
    CHECK(linuxNoCard.adapter == nvj::AdapterMatch::Unknown);
    const nvj::VideoPathChoice windowsNoCard = nvj::chooseVideoPath(query(nvj::PathPlatform::Windows, "h264", 3840, 2160, "yuv420p", nvj::VideoDecodeMode::Auto, {}));
    CHECK(windowsNoCard.firstBackend == "d3d11va" && windowsNoCard.firstCard.empty());

    nvj::VideoPathQuery chosen = query(nvj::PathPlatform::Linux, "h264", 3840, 2160, "yuv420p", nvj::VideoDecodeMode::Auto, {card("Intel (renderD128)", nvj::kVendorIntel, 0, 0, "/dev/dri/renderD128"), card("NVIDIA (renderD129)", nvj::kVendorNvidia, 0, 1, "/dev/dri/renderD129")});
    chosen.gpu = "Intel (renderD128)";
    const nvj::VideoPathChoice intel = nvj::chooseVideoPath(chosen);
    CHECK(intel.firstBackend == "vaapi" && intel.firstCard == "Intel (renderD128)");
    chosen.gpu = "NVIDIA (renderD129)";
    const nvj::VideoPathChoice nvidia = nvj::chooseVideoPath(chosen);
    CHECK(nvidia.firstBackend == "cuda" && nvidia.firstCard == "NVIDIA (renderD129)");
    chosen.gpu = "A card that is gone";
    const nvj::VideoPathChoice gone = nvj::chooseVideoPath(chosen);
    CHECK(gone.kind == nvj::PathKind::HardwareReadback && gone.tryHardware);
}

nvj::VideoPathQuery frameQuery(nvj::PathPlatform platform, const std::string& codec, const std::string& pixelFormat, std::vector<nvj::GpuAdapter> adapters, const nvj::RendererIdentity& renderer) {
    nvj::VideoPathQuery q = query(platform, codec, 3840, 2160, pixelFormat, nvj::VideoDecodeMode::Auto, std::move(adapters));
    q.renderer = renderer;
    q.gpuFrameBuilt = true;
    return q;
}

void testGpuFrameRulesAreRefusedUnlessEverythingMatches() {
    using nvj::PathPlatform;
    struct Row {
        const char* name;
        nvj::VideoPathQuery query;
        nvj::PathKind kind;
        const char* frameCode;
    };
    std::vector<Row> rows;
    rows.push_back({"same NVIDIA card, D3D11VA, NV12", frameQuery(PathPlatform::Windows, "h264", "yuv420p", {rtx4080()}, drawsOnNvidia()), nvj::PathKind::GpuFrame, "gpu-frame"});
    rows.push_back({"10 bit P010 stays on the copy path", frameQuery(PathPlatform::Windows, "hevc", "yuv420p10le", {rtx4080()}, drawsOnNvidia()), nvj::PathKind::HardwareReadback, "gpu-frame-format"});
    rows.push_back({"hybrid laptop, Intel draws, NVIDIA decodes", frameQuery(PathPlatform::Windows, "h264", "yuv420p", {intelGraphics(0), rtx4080(1)}, drawing("Intel", "Intel(R) UHD Graphics 770")), nvj::PathKind::HardwareReadback, "adapter-mismatch"});
    rows.push_back({"the drawing card is not known", frameQuery(PathPlatform::Windows, "h264", "yuv420p", {rtx4080()}, drawing()), nvj::PathKind::HardwareReadback, "adapter-unknown"});
    rows.push_back({"two identical cards", frameQuery(PathPlatform::Windows, "h264", "yuv420p", {rtx4080(0), rtx4080(1)}, drawsOnNvidia()), nvj::PathKind::HardwareReadback, "adapter-unknown"});
    rows.push_back({"a software renderer draws", frameQuery(PathPlatform::Windows, "h264", "yuv420p", {rtx4080()}, drawing("Mesa", "llvmpipe (LLVM 15.0.7, 256 bits)")), nvj::PathKind::HardwareReadback, "adapter-mismatch"});
    rows.push_back({"4:2:2 is not NV12", frameQuery(PathPlatform::Windows, "hevc", "yuv422p10le", {rtx4080()}, drawsOnNvidia()), nvj::PathKind::HardwareReadback, "gpu-frame-format"});
    rows.push_back({"12 bit is not NV12", frameQuery(PathPlatform::Windows, "hevc", "yuv420p12le", {rtx4080()}, drawsOnNvidia()), nvj::PathKind::HardwareReadback, "gpu-frame-format"});
    rows.push_back({"AMD on Windows has no route", frameQuery(PathPlatform::Windows, "h264", "yuv420p", {radeon()}, drawing("AMD", "AMD Radeon RX 7900 XT")), nvj::PathKind::HardwareReadback, "gpu-frame-no-route"});
    rows.push_back({"Intel on Windows has no route", frameQuery(PathPlatform::Windows, "h264", "yuv420p", {intelGraphics()}, drawing("Intel", "Intel(R) UHD Graphics 770")), nvj::PathKind::HardwareReadback, "gpu-frame-no-route"});
    rows.push_back({"NVIDIA on Linux has no route", frameQuery(PathPlatform::Linux, "h264", "yuv420p", {rtx4080()}, drawsOnNvidia()), nvj::PathKind::HardwareReadback, "gpu-frame-no-route"});
    rows.push_back({"no card listed has no route", frameQuery(PathPlatform::Windows, "h264", "yuv420p", {}, drawsOnNvidia()), nvj::PathKind::HardwareReadback, "gpu-frame-no-route"});
    {
        nvj::VideoPathQuery alpha = frameQuery(PathPlatform::Windows, "h264", "yuva420p", {rtx4080()}, drawsOnNvidia());
        alpha.streamHasAlpha = true;
        rows.push_back({"alpha never takes the route", alpha, nvj::PathKind::Software, ""});
        nvj::VideoPathQuery forced = frameQuery(PathPlatform::Windows, "h264", "yuv420p", {rtx4080()}, drawsOnNvidia());
        forced.mode = nvj::VideoDecodeMode::ForceSoftware;
        rows.push_back({"force software never takes the route", forced, nvj::PathKind::Software, ""});
        nvj::VideoPathQuery hap = frameQuery(PathPlatform::Windows, "hap", "", {rtx4080()}, drawsOnNvidia());
        rows.push_back({"HAP never takes the route", hap, nvj::PathKind::HapCompressed, ""});
    }
    for (const Row& row : rows) {
        const nvj::VideoPathChoice choice = nvj::chooseVideoPath(row.query);
        const bool ok = choice.kind == row.kind && choice.gpuFrameCode == row.frameCode;
        if (!ok) {
            std::fprintf(stderr, "gpu frame row failed: %s (kind %s, code %s)\n", row.name, nvj::pathKindName(choice.kind), choice.gpuFrameCode.c_str());
        }
        CHECK(ok);
        nvj::VideoPathQuery built = row.query;
        built.gpuFrameBuilt = false;
        const nvj::VideoPathChoice shipped = nvj::chooseVideoPath(built);
        CHECK(shipped.kind != nvj::PathKind::GpuFrame);
        if (shipped.tryHardware) {
            CHECK(shipped.kind == nvj::PathKind::HardwareReadback && shipped.gpuFrameCode == "gpu-frame-not-built");
        }
    }
    const nvj::VideoPathQuery defaults;
    CHECK(!defaults.gpuFrameBuilt);
    nvj::VideoPathQuery shippedQuery = query(PathPlatform::Windows, "h264", 3840, 2160, "yuv420p", nvj::VideoDecodeMode::Auto, {rtx4080()});
    shippedQuery.renderer = drawsOnNvidia();
    CHECK(nvj::chooseVideoPath(shippedQuery).kind == nvj::PathKind::HardwareReadback);
}

nvj::VideoStatus softwareStatus() {
    nvj::VideoStatus status;
    status.path = nvj::DecodePath::Software;
    status.codec = "h264";
    status.pixelFormat = "yuv420p";
    status.decoder = "h264";
    status.backend = "software";
    status.pathCode = "small-picture";
    status.pathReason = "Automatic keeps pictures under 1280 x 720 on the processor, the copy back would cost more than the decoder saves";
    status.decoded = 120;
    status.decodeMs = 2.5;
    status.stagingCopies = 118;
    status.stagingMs = 0.25;
    status.textureUploads = 118;
    status.uploadBytes = 118ull * 1920ull * 1080ull * 3ull / 2ull;
    status.conversionPasses = 118;
    status.presented = 118;
    status.copiesPerPicture = 2.0;
    status.copyRoute = nvj::CopyRoute::CpuDecode;
    status.firstPictureMs = 14.0;
    return status;
}

nvj::UploadStats uploadStatsOf(unsigned long long frames, double average) {
    nvj::UploadStats upload;
    upload.frames = frames;
    upload.averageMs = average;
    upload.p50Ms = average;
    upload.p95Ms = average * 1.5;
    upload.p99Ms = average * 2.0;
    upload.maxMs = average * 3.0;
    return upload;
}

const nvj::PathStage* stageOf(const nvj::VideoPathReport& report, const std::string& key) {
    for (const nvj::PathStage& stage : report.stages) {
        if (stage.key == key) {
            return &stage;
        }
    }
    return nullptr;
}

void testReportFromStatuses() {
    const nvj::VideoPathReport software = nvj::makeVideoPathReport(softwareStatus(), uploadStatsOf(118, 1.5), drawsOnNvidia(), {rtx4080()});
    CHECK(software.kind == nvj::PathKind::Software);
    CHECK(software.code == "small-picture" && !software.reason.empty());
    CHECK(software.latencyKnown && std::abs(software.latencyMs - 4.0) < 1e-9);
    CHECK(software.stages.size() == 6);
    CHECK(stageOf(software, "decode") != nullptr && stageOf(software, "decode")->timed && stageOf(software, "decode")->count == 120);
    CHECK(stageOf(software, "readback") != nullptr && !stageOf(software, "readback")->timed && stageOf(software, "readback")->count == 0);
    CHECK(stageOf(software, "staging-copy") != nullptr && stageOf(software, "staging-copy")->insideOf == "upload");
    CHECK(stageOf(software, "upload") != nullptr && stageOf(software, "upload")->bytes == softwareStatus().uploadBytes);
    CHECK(stageOf(software, "conversion-pass") != nullptr && !stageOf(software, "conversion-pass")->timed && stageOf(software, "conversion-pass")->count == 118);
    CHECK(software.adapter == nvj::AdapterMatch::Unknown && !software.adapterText.empty());
    CHECK(!software.zeroCopy);
    CHECK(software.copyRoute == "cpu-decode" && software.copiesCounted == 118u + 118u);

    nvj::VideoStatus hardware = softwareStatus();
    hardware.path = nvj::DecodePath::Hardware;
    hardware.backend = "d3d11va";
    hardware.decoder = "h264";
    hardware.card = "NVIDIA GeForce RTX 4080";
    hardware.pathCode = "hardware-readback";
    hardware.pathReason = "the graphics card is asked to decode, the picture is copied to memory and uploaded again";
    hardware.hardwareDownloads = 121;
    hardware.downloadBytes = 121ull * 3840ull * 2160ull * 3ull / 2ull;
    hardware.downloadMs = 1.2;
    hardware.copyRoute = nvj::CopyRoute::CpuDownload;
    hardware.copiesPerPicture = 3.0;
    const nvj::VideoPathReport hw = nvj::makeVideoPathReport(hardware, uploadStatsOf(118, 1.5), drawsOnNvidia(), {rtx4080()});
    CHECK(hw.kind == nvj::PathKind::HardwareReadback);
    CHECK(hw.adapter == nvj::AdapterMatch::Same);
    CHECK(stageOf(hw, "readback")->timed && stageOf(hw, "readback")->insideOf == "decode" && stageOf(hw, "readback")->count == 121);
    CHECK(hw.copyRoute == "cpu-download" && hw.copiesCounted == 121u + 118u + 118u);
    CHECK(std::abs(hw.copiesPerPicture - 3.0) < 1e-9);
    CHECK(!hw.zeroCopy);
    const nvj::VideoPathReport mismatch = nvj::makeVideoPathReport(hardware, uploadStatsOf(118, 1.5), drawing("Intel", "Intel(R) UHD Graphics 770"), {intelGraphics(0), rtx4080(1)});
    CHECK(mismatch.adapter == nvj::AdapterMatch::Different);
    const nvj::VideoPathReport unknownRenderer = nvj::makeVideoPathReport(hardware, uploadStatsOf(118, 1.5), drawing(), {rtx4080()});
    CHECK(unknownRenderer.adapter == nvj::AdapterMatch::Unknown);

    nvj::VideoStatus nothingYet = hardware;
    nothingYet.presented = 0;
    nothingYet.decodeMs = 0.0;
    nothingYet.decoded = 0;
    nothingYet.copiesPerPicture = 0.0;
    const nvj::VideoPathReport early = nvj::makeVideoPathReport(nothingYet, uploadStatsOf(0, 0.0), drawsOnNvidia(), {rtx4080()});
    CHECK(!early.latencyKnown && early.latencyMs == 0.0);
    CHECK(!stageOf(early, "decode")->timed && !stageOf(early, "upload")->timed);
    const std::string earlyText = nvj::videoPathText("early", early);
    CHECK(earlyText.find("Latency along the path: not measured yet") != std::string::npos);
    CHECK(earlyText.find("copies per picture not measured yet") != std::string::npos);

    nvj::VideoStatus failed = softwareStatus();
    failed.pathCode = "hardware-failed";
    failed.fallbackReason = "no hardware decoder worked on this computer";
    failed.fallbackDetail = "Video: h264 3840x2160 yuv420p; D3D11VA - NVIDIA GeForce RTX 4080: D3D11VA is not available on this computer (Operation not permitted); NVDEC (CUDA): the graphics card did not take over the decoding";
    failed.pathReason = failed.fallbackReason;
    const nvj::VideoPathReport fallback = nvj::makeVideoPathReport(failed, uploadStatsOf(118, 1.5), drawsOnNvidia(), {rtx4080()});
    CHECK(fallback.fallbackLines.size() == 3);
    CHECK(fallback.fallbackLines[0] == "Video: h264 3840x2160 yuv420p");
    CHECK(fallback.fallbackLines[2] == "NVDEC (CUDA): the graphics card did not take over the decoding");
    const std::string fallbackText = nvj::videoPathText("fallback", fallback);
    CHECK(fallbackText.find("Fallback reason: no hardware decoder worked on this computer") != std::string::npos);
    CHECK(fallbackText.find("    D3D11VA - NVIDIA GeForce RTX 4080: D3D11VA is not available on this computer (Operation not permitted)") != std::string::npos);
    CHECK(fallbackText.find("Path: software (") != std::string::npos);
    CHECK(fallbackText.find("Zero copy: no, every picture is copied through memory") != std::string::npos);
    CHECK(fallbackText.find("Latency along the path: 4.00 ms") != std::string::npos);
    CHECK(fallbackText.find("Decoding card and drawing card: unknown") != std::string::npos);

    nvj::VideoStatus hap = softwareStatus();
    hap.path = nvj::DecodePath::HapGpu;
    hap.decoder = "HAP direct upload";
    hap.backend = "gpu";
    hap.pathCode = "hap-direct";
    hap.conversionPasses = 0;
    const nvj::VideoPathReport hapReport = nvj::makeVideoPathReport(hap, uploadStatsOf(118, 0.4), drawsOnNvidia(), {rtx4080()});
    CHECK(hapReport.kind == nvj::PathKind::HapCompressed);
    CHECK(stageOf(hapReport, "conversion-pass")->count == 0);
    CHECK(nvj::videoPathText("hap", hapReport).find("Path: hap-compressed (") != std::string::npos);

    const nvj::VideoPathReport empty = nvj::makeVideoPathReport(nvj::VideoStatus(), nvj::UploadStats(), nvj::RendererIdentity(), {});
    CHECK(empty.kind == nvj::PathKind::None);
    CHECK(nvj::videoPathText("nothing", empty).find("nothing is open") != std::string::npos);
}

void testReportTextAndJson() {
    const nvj::VideoPathReport report = nvj::makeVideoPathReport(softwareStatus(), uploadStatsOf(118, 1.5), drawing("Mesa", "llvmpipe (LLVM 15.0.7, 256 bits)"), {});
    const std::string text = nvj::videoPathReportText("0.109.0", "Linux", drawing("Mesa", "llvmpipe (LLVM 15.0.7, 256 bits)"), {{"clip one", report}});
    CHECK(text.find("NyrexVJ video path report, version 0.109.0, Linux") != std::string::npos);
    CHECK(text.find("a software renderer: the numbers say nothing about a graphics card") != std::string::npos);
    CHECK(text.find(std::string("Hand-over to OpenGL on the graphics card built (one copy inside the card, not zero copy): ") + (nvj::kGpuFrameBuilt ? "yes" : "no")) != std::string::npos);
    CHECK(text.find("Clip: clip one") != std::string::npos);
    CHECK(text.find("Why this path: Automatic keeps pictures under 1280 x 720 on the processor") != std::string::npos);
    CHECK(text.find("[small-picture]") != std::string::npos);
    CHECK(text.find("Zero copy: yes") == std::string::npos);
    const std::string empty = nvj::videoPathReportText("0.109.0", "Linux", nvj::RendererIdentity(), {});
    CHECK(empty.find("No video is loaded.") != std::string::npos && empty.find("Drawing card: not known") != std::string::npos);

    const nlohmann::json json = nlohmann::json::parse(nvj::videoPathJson(report));
    CHECK(json["path"] == "software");
    CHECK(json["zeroCopy"] == false);
    CHECK(json["reasonCode"] == "small-picture");
    CHECK(json["stages"].is_array() && json["stages"].size() == 6);
    CHECK(json["latencyMs"].is_number() && std::abs(json["latencyMs"].get<double>() - 4.0) < 1e-9);
    CHECK(json["copyRoute"] == "cpu-decode");
    CHECK(json["adapterMatch"] == "unknown");
    bool decodeFound = false;
    for (const nlohmann::json& stage : json["stages"]) {
        if (stage["stage"] == "conversion-pass") {
            CHECK(stage["ms"].is_null());
        }
        if (stage["stage"] == "decode") {
            decodeFound = stage["count"] == 120 && stage["ms"].is_number();
        }
    }
    CHECK(decodeFound);
    const nvj::VideoPathReport early = nvj::makeVideoPathReport(nvj::VideoStatus(), nvj::UploadStats(), nvj::RendererIdentity(), {});
    const nlohmann::json earlyJson = nlohmann::json::parse(nvj::videoPathJson(early));
    CHECK(earlyJson["latencyMs"].is_null() && earlyJson["path"] == "none");
}

void testHeldCounters() {
    const nvj::HeldCount before = nvj::heldCount(nvj::Held::PoolBuffer);
    nvj::noteHeld(nvj::Held::PoolBuffer, true);
    nvj::noteHeld(nvj::Held::PoolBuffer, true);
    CHECK(nvj::heldCount(nvj::Held::PoolBuffer).live() == before.live() + 2);
    nvj::noteHeld(nvj::Held::PoolBuffer, false);
    nvj::noteHeld(nvj::Held::PoolBuffer, false);
    CHECK(nvj::heldCount(nvj::Held::PoolBuffer).live() == before.live());
    CHECK(nvj::heldCount(nvj::Held::PoolBuffer).created == before.created + 2);
    CHECK(nvj::heldCount(nvj::Held::PoolBuffer).released == before.released + 2);
    CHECK(std::string(nvj::heldName(nvj::Held::PictureOwner)) == "picture-owner");
    CHECK(std::string(nvj::heldName(nvj::Held::PoolBuffer)) == "pool-buffer");
    CHECK(std::string(nvj::heldName(nvj::Held::Decoder)) == "decoder");
    CHECK(std::string(nvj::heldName(nvj::Held::HardwareDevice)) == "hardware-device");
}

std::shared_ptr<const nvj::VideoFrame> playFor(nvj::VideoDecoder& decoder, double seconds, double from = 0.0) {
    const auto start = std::chrono::steady_clock::now();
    std::shared_ptr<const nvj::VideoFrame> last;
    unsigned long long lastId = 0;
    unsigned long long seen = 0;
    while (std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() < seconds) {
        const double now = from + std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        std::shared_ptr<const nvj::VideoFrame> frame = decoder.frameAt(now);
        if (frame && frame->id != lastId) {
            lastId = frame->id;
            last = frame;
            ++seen;
        }
        if (decoder.failed()) {
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(4));
    }
    return seen > 0 ? last : nullptr;
}

std::shared_ptr<const nvj::VideoFrame> firstPicture(nvj::VideoDecoder& decoder) {
    const auto start = std::chrono::steady_clock::now();
    while (std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() < 5.0) {
        std::shared_ptr<const nvj::VideoFrame> frame = decoder.frameAt(0.0);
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

unsigned long long sumOfFirstPlane(const nvj::VideoFrame& frame) {
    unsigned long long sum = 0;
    if (frame.planeCount > 0 && frame.planes[0].data != nullptr) {
        const nvj::VideoPlane& plane = frame.planes[0];
        const bool compressed = frame.layout == nvj::VideoLayout::Compressed;
        const int rows = compressed ? (plane.height + 3) / 4 : plane.height;
        const int bytes = compressed ? plane.stride : plane.width * plane.channels * plane.bytes;
        for (int y = 0; y < rows; ++y) {
            for (int x = 0; x < bytes; ++x) {
                sum += plane.data[static_cast<size_t>(y) * static_cast<size_t>(plane.stride) + static_cast<size_t>(x)];
            }
        }
    }
    return sum;
}

nvj::VideoOptions software(bool gpuConversion = true) {
    nvj::VideoOptions options;
    options.mode = nvj::VideoDecodeMode::ForceSoftware;
    options.gpuConversion = gpuConversion;
    return options;
}

void testDecoderReasons() {
    std::string error;
    {
        nvj::VideoDecoder decoder;
        CHECK(decoder.open((kData / "test_h264.mp4").string(), error, software()));
        const nvj::VideoStatus status = decoder.status();
        CHECK(status.pathCode == "mode-software" && !status.pathReason.empty());
        CHECK(status.fallbackReason.empty());
        CHECK(firstPicture(decoder) != nullptr);
        const nvj::VideoPathReport report = nvj::makeVideoPathReport(decoder.status(), nvj::UploadStats(), nvj::RendererIdentity(), {});
        CHECK(report.kind == nvj::PathKind::Software && report.code == "mode-software");
        CHECK(stageOf(report, "decode")->count > 0 && stageOf(report, "decode")->timed);
        CHECK(report.copyRoute == "cpu-decode");
        CHECK(!report.latencyKnown);
    }
    {
        nvj::VideoOptions options;
        options.mode = nvj::VideoDecodeMode::Auto;
        nvj::VideoDecoder decoder;
        CHECK(decoder.open((kData / "test_h264.mp4").string(), error, options));
        const nvj::VideoStatus status = decoder.status();
        CHECK(status.path == nvj::DecodePath::Software && !status.hardwareWanted);
        CHECK(status.pathCode == "small-picture" && status.fallbackReason.empty());
    }
    {
        nvj::VideoOptions options;
        options.mode = nvj::VideoDecodeMode::PreferHardware;
        nvj::VideoDecoder decoder;
        CHECK(decoder.open((kData / "test_prores_alpha.mov").string(), error, options));
        const nvj::VideoStatus status = decoder.status();
        CHECK(status.pathCode == "software-only-codec" && status.pathReason == nvj::softwareOnlyReason("prores"));
        CHECK(status.fallbackReason == nvj::softwareOnlyReason("prores") && status.softwareOnly && !status.hardwareWanted);
    }
    {
        nvj::VideoOptions options;
        options.mode = nvj::VideoDecodeMode::PreferHardware;
        nvj::VideoDecoder decoder;
        CHECK(decoder.open((kData / "test_alpha_ffv1.avi").string(), error, options));
        const nvj::VideoStatus status = decoder.status();
        CHECK(decoder.info().hasAlpha);
        CHECK(status.path == nvj::DecodePath::Software && !status.hardwareWanted);
        CHECK(status.pathCode == "alpha-plane");
        CHECK(status.fallbackReason == status.pathReason && !status.fallbackReason.empty());
        CHECK(status.fallbackDetail.empty());
        CHECK(firstPicture(decoder) != nullptr);
        CHECK(decoder.status().hardwareDownloads == 0);
        const nvj::VideoPathReport report = nvj::makeVideoPathReport(decoder.status(), nvj::UploadStats(), nvj::RendererIdentity(), {});
        CHECK(report.kind == nvj::PathKind::Software && report.code == "alpha-plane" && report.fallbackLines.empty());
    }
    {
        nvj::VideoOptions options;
        options.mode = nvj::VideoDecodeMode::Auto;
        nvj::VideoDecoder decoder;
        CHECK(decoder.open((kData / "test_alpha_ffv1.avi").string(), error, options));
        CHECK(decoder.status().pathCode == "alpha-plane" && decoder.status().fallbackReason.empty());
    }
    {
        nvj::VideoOptions options = software();
        options.hardwareFailure = "the driver stopped answering";
        nvj::VideoDecoder decoder;
        CHECK(decoder.open((kData / "test_h264.mp4").string(), error, options));
        const nvj::VideoStatus status = decoder.status();
        CHECK(status.pathCode == "hardware-stopped");
        CHECK(status.fallbackReason == "the hardware decoder stopped working during playback");
        CHECK(status.fallbackDetail == "the driver stopped answering");
        const nvj::VideoPathReport report = nvj::makeVideoPathReport(status, nvj::UploadStats(), nvj::RendererIdentity(), {});
        CHECK(report.fallbackLines.size() == 1 && report.fallbackLines[0] == "the driver stopped answering");
    }
    {
        nvj::VideoOptions options;
        nvj::VideoDecoder decoder;
        CHECK(decoder.open((kData / "test_hap.mov").string(), error, options));
        const nvj::VideoStatus status = decoder.status();
        if (status.path == nvj::DecodePath::HapGpu) {
            CHECK(status.pathCode == "hap-direct" && status.fallbackReason.empty());
        } else {
            CHECK(status.path == nvj::DecodePath::HapCpu);
        }
    }
    {
        nvj::VideoOptions options;
        options.hapDirect = false;
        nvj::VideoDecoder decoder;
        CHECK(decoder.open((kData / "test_hap.mov").string(), error, options));
        const nvj::VideoStatus status = decoder.status();
        CHECK(status.path == nvj::DecodePath::HapCpu && status.pathCode == "hap-option-off");
        CHECK(status.fallbackReason == "HAP direct upload is turned off" && status.fallbackReason == status.pathReason);
    }
    {
        nvj::VideoOptions options;
        options.compressedTextures = false;
        nvj::VideoDecoder decoder;
        CHECK(decoder.open((kData / "test_hap.mov").string(), error, options));
        CHECK(decoder.status().pathCode == "hap-no-textures");
    }
}

void testHardwareFallbackWithoutDevice() {
    const long long devicesBefore = nvj::heldCount(nvj::Held::HardwareDevice).live();
    std::string error;
    {
        nvj::VideoOptions options;
        options.mode = nvj::VideoDecodeMode::PreferHardware;
        nvj::VideoDecoder decoder;
        CHECK(decoder.open((kData / "test_h264.mp4").string(), error, options));
        std::shared_ptr<const nvj::VideoFrame> frame = firstPicture(decoder);
        CHECK(frame != nullptr);
        const nvj::VideoStatus status = decoder.status();
        CHECK(status.hardwareWanted);
        if (status.path == nvj::DecodePath::Hardware) {
            CHECK(status.pathCode == "hardware-readback");
            CHECK(!status.backend.empty() && status.fallbackReason.empty());
            playFor(decoder, 0.3);
            CHECK(decoder.status().hardwareDownloads > 0);
            CHECK(decoder.status().copyRoute == nvj::CopyRoute::CpuDownload);
            std::printf("this computer has a working hardware decoder, the fallback branch was not run\n");
        } else {
            CHECK(status.path == nvj::DecodePath::Software);
            CHECK(status.pathCode == "hardware-failed");
            CHECK(status.fallbackReason == "no hardware decoder worked on this computer");
            CHECK(status.pathReason == status.fallbackReason);
            CHECK(status.fallbackDetail.rfind("Video: h264 128x72 yuv420p", 0) == 0);
            const nvj::VideoPathReport report = nvj::makeVideoPathReport(status, nvj::UploadStats(), nvj::RendererIdentity(), {});
            CHECK(report.fallbackLines.size() >= 2);
            CHECK(report.fallbackLines[0] == "Video: h264 128x72 yuv420p");
            bool everyLineHasAReason = true;
            for (size_t i = 1; i < report.fallbackLines.size(); ++i) {
                const std::string& line = report.fallbackLines[i];
                const size_t colon = line.find(": ");
                everyLineHasAReason = everyLineHasAReason && colon != std::string::npos && colon > 0 && line.size() > colon + 4;
            }
            CHECK(everyLineHasAReason);
            CHECK(status.hardwareDownloads == 0 && decoder.status().hardwareDownloads == 0);
            CHECK(decoder.status().copyRoute == nvj::CopyRoute::CpuDecode);
            CHECK(report.kind == nvj::PathKind::Software && report.code == "hardware-failed");
            CHECK(nvj::videoPathText("fallback", report).find("Fallback reason: no hardware decoder worked on this computer") != std::string::npos);
        }
        CHECK(!decoder.failed());
    }
    CHECK(nvj::heldCount(nvj::Held::HardwareDevice).live() == devicesBefore);
}

#ifdef NYREXVJ_HAVE_FFMPEG
void testPrepareHardwareReasons() {
    std::string problem;
    const nvj::FfmpegApi* api = nvj::ffmpegApi(problem);
    CHECK(api != nullptr);
    if (api == nullptr) {
        return;
    }
    const long long devicesBefore = nvj::heldCount(nvj::Held::HardwareDevice).live();
    struct Row {
        nvj::HardwareAttempt attempt;
        const char* label;
    };
    const Row rows[] = {
        {{"vaapi", "/dev/dri/renderD999", "No such card"}, "VA-API"},
        {{"cuda", "99", "No such NVIDIA card"}, "NVDEC (CUDA)"},
        {{"d3d11va", "99", "No such adapter"}, "D3D11VA"},
        {{"dxva2", "99", "No such adapter"}, "DXVA2"},
        {{"nonsense", "", ""}, "nonsense"},
    };
    for (const Row& row : rows) {
        nvj::HardwareSetup setup;
        std::string reason;
        const bool prepared = nvj::prepareHardware(*api, AV_CODEC_ID_H264, row.attempt, setup, reason);
        if (prepared) {
            nvj::releaseHardware(*api, setup);
            std::printf("%s was prepared on this computer, the failure reason was not checked for it\n", row.label);
            continue;
        }
        CHECK(reason == "not part of this FFmpeg" || reason.rfind("not available on this computer: ", 0) == 0);
        CHECK(setup.device == nullptr);
    }
    CHECK(nvj::heldCount(nvj::Held::HardwareDevice).live() == devicesBefore);
}
#endif

struct Live {
    long long owners = 0;
    long long buffers = 0;
    long long decoders = 0;
    long long devices = 0;
};

Live liveNow() {
    Live live;
    live.owners = nvj::heldCount(nvj::Held::PictureOwner).live();
    live.buffers = nvj::heldCount(nvj::Held::PoolBuffer).live();
    live.decoders = nvj::heldCount(nvj::Held::Decoder).live();
    live.devices = nvj::heldCount(nvj::Held::HardwareDevice).live();
    return live;
}

bool sameLive(const Live& a, const Live& b) {
    return a.owners == b.owners && a.buffers == b.buffers && a.decoders == b.decoders && a.devices == b.devices;
}

void testBuffersAreFreedAfterDecoderSwitch() {
    const Live before = liveNow();
    std::string error;
    std::vector<std::shared_ptr<const nvj::VideoFrame>> kept;
    unsigned long long keptSums = 0;
    unsigned long long opens = 0;
    const nvj::HeldCount decodersBefore = nvj::heldCount(nvj::Held::Decoder);
    {
        nvj::VideoDecoder decoder;
        CHECK(liveNow().decoders == before.decoders + 1);
        struct Step {
            const char* file;
            nvj::VideoOptions options;
        };
        nvj::VideoOptions prefer;
        prefer.mode = nvj::VideoDecodeMode::PreferHardware;
        nvj::VideoOptions hapOptions;
        const Step steps[] = {
            {"test_h264.mp4", software(true)},
            {"test_hevc10.mp4", software(false)},
            {"test_hap.mov", hapOptions},
            {"test_h264.mp4", prefer},
            {"test_hap_alpha.mov", hapOptions},
            {"test_cs_709_full.mp4", software(true)},
        };
        for (int cycle = 0; cycle < 3; ++cycle) {
            for (const Step& step : steps) {
                CHECK(decoder.open((kData / step.file).string(), error, step.options));
                ++opens;
                CHECK(liveNow().decoders == before.decoders + 1);
                std::shared_ptr<const nvj::VideoFrame> frame = playFor(decoder, 0.25);
                CHECK(frame != nullptr);
                if (frame && cycle == 0) {
                    keptSums += sumOfFirstPlane(*frame);
                    kept.push_back(frame);
                }
                CHECK(!decoder.failed());
            }
        }
        CHECK(decoder.open((kData / "test_h264.mp4").string(), error, software(true)));
        ++opens;
        decoder.setDirection(true);
        std::shared_ptr<const nvj::VideoFrame> reversed = playFor(decoder, 0.4, 0.5);
        CHECK(decoder.reversing());
        decoder.setRange(0.2, 0.9);
        playFor(decoder, 0.2, 0.0);
        decoder.setDirection(false);
        playFor(decoder, 0.2, 0.0);
        decoder.close();
        CHECK(liveNow().decoders == before.decoders + 1);
    }
    const Live afterDecoder = liveNow();
    CHECK(afterDecoder.decoders == before.decoders);
    CHECK(nvj::heldCount(nvj::Held::Decoder).created >= decodersBefore.created + opens + 1);
    CHECK(nvj::heldCount(nvj::Held::Decoder).released == nvj::heldCount(nvj::Held::Decoder).created - static_cast<unsigned long long>(before.decoders));
    CHECK(afterDecoder.devices == before.devices);
    CHECK(!kept.empty());
    CHECK(afterDecoder.owners + afterDecoder.buffers > before.owners + before.buffers);
    unsigned long long again = 0;
    for (const std::shared_ptr<const nvj::VideoFrame>& frame : kept) {
        again += sumOfFirstPlane(*frame);
    }
    CHECK(again == keptSums);
    kept.clear();
    CHECK(sameLive(liveNow(), before));
}

void testBuffersAreFreedAfterReset() {
    const Live before = liveNow();
    std::string error;
    {
        std::vector<std::unique_ptr<nvj::VideoDecoder>> many;
        const char* files[] = {"test_h264.mp4", "test_hap.mov", "test_hevc10.mp4", "test_cs_601_limited.mp4"};
        for (const char* file : files) {
            many.push_back(std::make_unique<nvj::VideoDecoder>());
            CHECK(many.back()->open((kData / file).string(), error, software(true)));
        }
        CHECK(liveNow().decoders == before.decoders + 4);
        for (auto& decoder : many) {
            playFor(*decoder, 0.2);
        }
        for (auto& decoder : many) {
            decoder->setRange(0.1, 0.5);
            decoder->frameAt(0.0);
            decoder->setExact(true);
            decoder->frameAt(0.3);
            decoder->setExact(false);
        }
        many.erase(many.begin());
        CHECK(liveNow().decoders == before.decoders + 3);
        many.clear();
    }
    CHECK(sameLive(liveNow(), before));

    const Live beforeProcessor = liveNow();
    {
        nvj::VideoDecoder decoder;
        CHECK(decoder.open((kData / "test_h264.mp4").string(), error, software(false)));
        std::shared_ptr<const nvj::VideoFrame> frame = playFor(decoder, 0.3);
        CHECK(frame != nullptr && frame->layout == nvj::VideoLayout::Rgba);
        CHECK(liveNow().buffers > beforeProcessor.buffers);
        decoder.close();
        CHECK(frame != nullptr && sumOfFirstPlane(*frame) > 0);
        CHECK(liveNow().buffers > beforeProcessor.buffers);
    }
    CHECK(sameLive(liveNow(), beforeProcessor));
}

}

int main() {
    const fs::path scratch = fs::temp_directory_path() / "nyrexvj_media_path_test";
    std::error_code ec;
    fs::remove_all(scratch, ec);
    fs::create_directories(scratch, ec);
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", (scratch / "data").string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", (scratch / "data").string().c_str(), 1);
#endif
    testNamesAndPlatforms();
    testFormatsAndWorth();
    testAdapterMatch();
    testChoiceTable();
    testGpuFrameRulesAreRefusedUnlessEverythingMatches();
    testReportFromStatuses();
    testReportTextAndJson();
    testHeldCounters();
    if (videoAvailable()) {
        testDecoderReasons();
        testHardwareFallbackWithoutDevice();
#ifdef NYREXVJ_HAVE_FFMPEG
        testPrepareHardwareReasons();
#endif
        testBuffersAreFreedAfterDecoderSwitch();
        testBuffersAreFreedAfterReset();
    } else if (videoRequired()) {
        CHECK(videoAvailable());
    } else {
        std::printf("decoder tests skipped: FFmpeg is not available\n");
    }
    fs::remove_all(scratch, ec);
    return testing::finish();
}
