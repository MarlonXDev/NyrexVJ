#include "media/video_path.hpp"

#include "core/hardware_sync.hpp"
#include "core/redact.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace nvj {

namespace {

std::string lowered(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

bool contains(const std::string& text, const std::string& part) {
    return !part.empty() && lowered(text).find(lowered(part)) != std::string::npos;
}

GraphicsVendor vendorOfAdapter(const GpuAdapter& adapter) {
    switch (adapter.vendorId) {
    case kVendorNvidia:
        return GraphicsVendor::Nvidia;
    case kVendorAmd:
        return GraphicsVendor::Amd;
    case kVendorIntel:
        return GraphicsVendor::Intel;
    default:
        return GraphicsVendor::Other;
    }
}

const GpuAdapter* findAdapter(const std::vector<GpuAdapter>& adapters, const std::string& name) {
    if (name.empty()) {
        return nullptr;
    }
    for (const GpuAdapter& adapter : adapters) {
        if (!adapter.software && adapter.name == name) {
            return &adapter;
        }
    }
    return nullptr;
}

std::string number(double value) {
    char text[32];
    std::snprintf(text, sizeof(text), "%.2f", value);
    return text;
}

std::string megabytes(unsigned long long bytes) {
    char text[32];
    std::snprintf(text, sizeof(text), "%.1f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    return text;
}

const char* gpuFrameReason(const std::string& code) {
    if (code == "gpu-frame-not-built") {
        return "the hand-over of the decoded picture to OpenGL is not built in this program, or it is switched off (Settings, Performance, Keep hardware pictures on the graphics card)";
    }
    if (code == "gpu-frame-format") {
        return "only 8 bit NV12 pictures are handed over, this stream gives another format (P010 and 10 bit stay on the copy through memory)";
    }
    if (code == "gpu-frame-no-route") {
        return "no hand-over route exists for this interface and graphics card";
    }
    if (code == "adapter-mismatch") {
        return "the decoding card is not the card that draws, the picture stays on the copy through memory";
    }
    if (code == "adapter-unknown") {
        return "it cannot be told whether the decoding card is the card that draws, the picture stays on the copy through memory";
    }
    if (code == "gpu-frame") {
        return "the decoded picture is handed to OpenGL on the card that decodes it";
    }
    return "";
}

std::vector<std::string> splitDetail(const std::string& detail) {
    std::vector<std::string> lines;
    size_t start = 0;
    while (start < detail.size()) {
        size_t end = detail.find("; ", start);
        if (end == std::string::npos) {
            end = detail.size();
        }
        lines.push_back(detail.substr(start, end - start));
        start = end + 2;
    }
    return lines;
}

}

PathPlatform currentPathPlatform() {
#ifdef _WIN32
    return PathPlatform::Windows;
#elif defined(__linux__)
    return PathPlatform::Linux;
#elif defined(__APPLE__)
    return PathPlatform::Mac;
#else
    return PathPlatform::Other;
#endif
}

const char* pathPlatformName(PathPlatform platform) {
    switch (platform) {
    case PathPlatform::Windows:
        return "Windows";
    case PathPlatform::Linux:
        return "Linux";
    case PathPlatform::Mac:
        return "macOS";
    default:
        return "other";
    }
}

const char* pathKindName(PathKind kind) {
    switch (kind) {
    case PathKind::Software:
        return "software";
    case PathKind::HardwareReadback:
        return "hardware-readback";
    case PathKind::GpuFrame:
        return "gpu-frame";
    case PathKind::HapCompressed:
        return "hap-compressed";
    default:
        return "none";
    }
}

const char* pathKindText(PathKind kind) {
    switch (kind) {
    case PathKind::Software:
        return "the processor decodes and the picture is uploaded from memory";
    case PathKind::HardwareReadback:
        return "the graphics card decodes, the picture is copied to memory and uploaded again";
    case PathKind::GpuFrame:
        return "the graphics card decodes and the picture is handed to OpenGL";
    case PathKind::HapCompressed:
        return "the compressed HAP pictures are uploaded as they are";
    default:
        return "nothing is open";
    }
}

const char* adapterMatchName(AdapterMatch match) {
    switch (match) {
    case AdapterMatch::Same:
        return "same";
    case AdapterMatch::Different:
        return "different";
    default:
        return "unknown";
    }
}

const char* hardwareFormatName(HardwareFormat format) {
    switch (format) {
    case HardwareFormat::Nv12:
        return "NV12";
    case HardwareFormat::P010:
        return "P010";
    case HardwareFormat::Other:
        return "other";
    default:
        return "unknown";
    }
}

std::vector<std::string> hardwareBackendOrderFor(PathPlatform platform) {
    if (platform == PathPlatform::Windows) {
        return {"d3d11va", "dxva2", "cuda", "qsv"};
    }
    if (platform == PathPlatform::Mac) {
        return {"videotoolbox"};
    }
    return {"cuda", "vaapi", "qsv", "vdpau"};
}

bool worthHardware(const std::string& codec, int width, int height) {
    const bool heavyCodec = codec == "h264" || codec == "hevc" || codec == "av1" || codec == "vp9";
    return heavyCodec && static_cast<long long>(width) * static_cast<long long>(height) >= 1280ll * 720ll;
}

HardwareFormat expectedHardwareFormat(const std::string& pixelFormat) {
    if (pixelFormat.empty()) {
        return HardwareFormat::Unknown;
    }
    static const char* const eightBit[] = {"yuv420p", "yuvj420p", "nv12"};
    static const char* const tenBit[] = {"yuv420p10le", "yuv420p10be", "p010le", "p010be", "p010"};
    for (const char* name : eightBit) {
        if (pixelFormat == name) {
            return HardwareFormat::Nv12;
        }
    }
    for (const char* name : tenBit) {
        if (pixelFormat == name) {
            return HardwareFormat::P010;
        }
    }
    return HardwareFormat::Other;
}

AdapterMatch matchAdapters(const GpuAdapter* decoder, const RendererIdentity& renderer, const std::vector<GpuAdapter>& adapters, std::string* explanation) {
    const auto say = [explanation](const char* text) {
        if (explanation != nullptr) {
            *explanation = text;
        }
    };
    if (decoder == nullptr) {
        say("the decoding card is not named");
        return AdapterMatch::Unknown;
    }
    if (renderer.vendor.empty() && renderer.renderer.empty()) {
        say("the card that draws is not known");
        return AdapterMatch::Unknown;
    }
    const GraphicsVendor drawing = classifyVendor(renderer.vendor, renderer.renderer);
    if (drawing == GraphicsVendor::Software) {
        say("a software renderer draws, the decoding card is another device");
        return AdapterMatch::Different;
    }
    if (drawing == GraphicsVendor::Unknown || drawing == GraphicsVendor::Other) {
        say("the vendor of the card that draws is not recognised");
        return AdapterMatch::Unknown;
    }
    if (drawing != vendorOfAdapter(*decoder)) {
        say("the card that draws is from another vendor");
        return AdapterMatch::Different;
    }
    int sameVendor = 0;
    for (const GpuAdapter& adapter : adapters) {
        if (!adapter.software && vendorOfAdapter(adapter) == drawing) {
            ++sameVendor;
        }
    }
    if (sameVendor <= 1) {
        say("only one card of this vendor is in the computer");
        return AdapterMatch::Same;
    }
    const GpuAdapter* named = nullptr;
    int namedCount = 0;
    for (const GpuAdapter& adapter : adapters) {
        if (!adapter.software && vendorOfAdapter(adapter) == drawing && contains(renderer.renderer, adapter.name)) {
            named = &adapter;
            ++namedCount;
        }
    }
    if (namedCount == 1) {
        if (named->index == decoder->index && named->name == decoder->name) {
            say("the name of the card that draws matches the decoding card");
            return AdapterMatch::Same;
        }
        say("the name of the card that draws matches another card of the same vendor");
        return AdapterMatch::Different;
    }
    say("several cards of this vendor are in the computer and the name does not tell them apart");
    return AdapterMatch::Unknown;
}

bool gpuFrameRouteExists(PathPlatform platform, const std::string& backend, unsigned vendorId) {
    return platform == PathPlatform::Windows && backend == "d3d11va" && vendorId == kVendorNvidia;
}

VideoPathChoice chooseVideoPath(const VideoPathQuery& query) {
    VideoPathChoice choice;
    choice.format = expectedHardwareFormat(query.pixelFormat);
    const auto software = [&choice](const char* code, const std::string& reason) {
        choice.kind = PathKind::Software;
        choice.tryHardware = false;
        choice.code = code;
        choice.reason = reason;
        return choice;
    };
    if (query.codec == "hap") {
        if (!query.hap.optionOn) {
            return software("hap-option-off", "HAP direct upload is turned off");
        }
        if (!query.hap.compressedTextures) {
            return software("hap-no-textures", "this graphics driver cannot show compressed textures");
        }
        if (!query.hap.variantKnown) {
            return software("hap-variant", "this HAP variant is not handled by the direct path");
        }
        if (!query.hap.framesDirect) {
            return software("hap-frames", "the frames of this HAP file need the processor path");
        }
        choice.kind = PathKind::HapCompressed;
        choice.code = "hap-direct";
        choice.reason = "the compressed HAP pictures go to the graphics card as they are";
        return choice;
    }
    if (!softwareOnlyCodecLabel(query.codec).empty()) {
        return software("software-only-codec", softwareOnlyReason(query.codec));
    }
    if (query.mode == VideoDecodeMode::ForceSoftware) {
        return software("mode-software", "Force software is selected, the graphics card is not used for decoding");
    }
    if (query.streamHasAlpha) {
        return software("alpha-plane", "this video has an alpha channel and the pictures of a hardware decoder (NV12, P010) have none");
    }
    if (query.mode == VideoDecodeMode::Auto && !worthHardware(query.codec, query.width, query.height)) {
        const bool heavy = query.codec == "h264" || query.codec == "hevc" || query.codec == "av1" || query.codec == "vp9";
        if (heavy) {
            return software("small-picture", "Automatic keeps pictures under 1280 x 720 on the processor, the copy back would cost more than the decoder saves");
        }
        return software("light-codec", "Automatic keeps this codec on the processor, the copy back would cost more than the decoder saves");
    }
    choice.tryHardware = true;
    choice.kind = PathKind::HardwareReadback;
    choice.code = "hardware-readback";
    choice.reason = "the graphics card is asked to decode, the picture is copied to memory and uploaded again";
    const HardwarePlan plan = planHardware(query.adapters, query.gpu, hardwareBackendOrderFor(query.platform));
    const GpuAdapter* firstCard = nullptr;
    if (!plan.attempts.empty()) {
        choice.firstBackend = plan.attempts.front().backend;
        choice.firstCard = plan.attempts.front().card;
        firstCard = findAdapter(query.adapters, choice.firstCard);
    }
    choice.adapter = matchAdapters(firstCard, query.renderer, query.adapters);
    if (!query.gpuFrameBuilt) {
        choice.gpuFrameCode = "gpu-frame-not-built";
    } else if (choice.format != HardwareFormat::Nv12) {
        choice.gpuFrameCode = "gpu-frame-format";
    } else if (firstCard == nullptr || !gpuFrameRouteExists(query.platform, choice.firstBackend, firstCard->vendorId)) {
        choice.gpuFrameCode = "gpu-frame-no-route";
    } else if (choice.adapter == AdapterMatch::Different) {
        choice.gpuFrameCode = "adapter-mismatch";
    } else if (choice.adapter == AdapterMatch::Unknown) {
        choice.gpuFrameCode = "adapter-unknown";
    } else {
        choice.gpuFrameCode = "gpu-frame";
        choice.kind = PathKind::GpuFrame;
        choice.code = "gpu-frame";
        choice.reason = gpuFrameReason("gpu-frame");
    }
    choice.gpuFrameNote = gpuFrameReason(choice.gpuFrameCode);
    return choice;
}

PathKind pathKindOf(DecodePath path) {
    switch (path) {
    case DecodePath::Hardware:
        return PathKind::HardwareReadback;
    case DecodePath::HardwareGpuFrame:
        return PathKind::GpuFrame;
    case DecodePath::HapGpu:
        return PathKind::HapCompressed;
    case DecodePath::Software:
    case DecodePath::HapCpu:
        return PathKind::Software;
    default:
        return PathKind::None;
    }
}

VideoPathReport makeVideoPathReport(const VideoStatus& status, const UploadStats& upload, const RendererIdentity& renderer, const std::vector<GpuAdapter>& adapters) {
    VideoPathReport report;
    report.kind = pathKindOf(status.path);
    report.kindText = pathKindText(report.kind);
    report.code = status.pathCode;
    report.reason = status.pathReason;
    report.fallbackReason = status.fallbackReason;
    report.fallbackLines = splitDetail(status.fallbackDetail);
    report.codec = status.codec;
    report.pixelFormat = status.pixelFormat;
    report.decoder = status.decoder;
    report.backend = status.backend;
    report.card = status.card;
    report.copyRoute = copyRouteName(status.copyRoute);
    report.copiesPerPicture = status.copiesPerPicture;
    report.copiesCounted = copiesCounted(status);
    report.presented = status.presented;
    report.firstPictureMs = status.firstPictureMs;
    report.uploadP95Ms = upload.p95Ms;
    report.uploadP99Ms = upload.p99Ms;
    PathStage decode;
    decode.key = "decode";
    decode.count = status.decoded;
    decode.ms = status.decodeMs;
    decode.timed = status.decodeMs > 0.0;
    report.stages.push_back(decode);
    PathStage readback;
    readback.key = "readback";
    readback.count = status.hardwareDownloads;
    readback.bytes = status.downloadBytes;
    readback.ms = status.downloadMs;
    readback.timed = status.hardwareDownloads > 0;
    readback.insideOf = "decode";
    report.stages.push_back(readback);
    PathStage conversion;
    conversion.key = "processor-conversion";
    conversion.count = status.cpuConversions;
    conversion.insideOf = "decode";
    report.stages.push_back(conversion);
    PathStage staging;
    staging.key = "staging-copy";
    staging.count = status.stagingCopies;
    staging.ms = status.stagingMs;
    staging.timed = status.stagingCopies > 0;
    staging.insideOf = "upload";
    report.stages.push_back(staging);
    PathStage uploaded;
    uploaded.key = "upload";
    uploaded.count = status.textureUploads;
    uploaded.bytes = status.uploadBytes;
    uploaded.ms = upload.averageMs;
    uploaded.timed = upload.frames > 0;
    report.stages.push_back(uploaded);
    PathStage pass;
    pass.key = "conversion-pass";
    pass.count = status.conversionPasses;
    report.stages.push_back(pass);
    report.latencyKnown = decode.timed && uploaded.timed;
    report.latencyMs = report.latencyKnown ? decode.ms + uploaded.ms : 0.0;
    if (report.kind == PathKind::HardwareReadback) {
        const GpuAdapter* decoder = findAdapter(adapters, status.card);
        std::string why;
        report.adapter = matchAdapters(decoder, renderer, adapters, &why);
        report.adapterText = why;
    } else {
        report.adapter = AdapterMatch::Unknown;
        report.adapterText = "no graphics card decodes this video";
    }
    report.zeroCopy = false;
    report.zeroCopyText = report.kind == PathKind::GpuFrame ? "no, one copy inside the graphics card remains" : "no, every picture is copied through memory";
    return report;
}

namespace {

const char* stageLabel(const std::string& key) {
    if (key == "decode") {
        return "decode step per picture";
    }
    if (key == "readback") {
        return "read back from the graphics card";
    }
    if (key == "processor-conversion") {
        return "conversion to RGBA on the processor";
    }
    if (key == "staging-copy") {
        return "copy into the upload buffer";
    }
    if (key == "upload") {
        return "upload call per picture";
    }
    if (key == "conversion-pass") {
        return "conversion pass on the graphics card";
    }
    return key.c_str();
}

}

std::string videoPathText(const std::string& clip, const VideoPathReport& report) {
    std::string text = "Clip: " + clip + "\n";
    text += "  Codec: " + (report.codec.empty() ? std::string("-") : report.codec);
    if (!report.pixelFormat.empty()) {
        text += ", picture format " + report.pixelFormat;
    }
    text += "\n";
    text += std::string("  Path: ") + pathKindName(report.kind) + " (" + report.kindText + ")\n";
    if (!report.decoder.empty()) {
        text += "  Decoder: " + report.decoder;
        if (!report.backend.empty()) {
            text += " (" + report.backend + (report.card.empty() ? std::string() : ", " + report.card) + ")";
        }
        text += "\n";
    }
    if (!report.reason.empty()) {
        text += "  Why this path: " + report.reason + (report.code.empty() ? std::string() : " [" + report.code + "]") + "\n";
    }
    if (!report.fallbackReason.empty()) {
        text += "  Fallback reason: " + report.fallbackReason + "\n";
        for (const std::string& line : report.fallbackLines) {
            text += "    " + line + "\n";
        }
    } else {
        text += "  Fallback reason: none\n";
    }
    text += "  Zero copy: " + report.zeroCopyText + "\n";
    text += "  Copy route: " + report.copyRoute + ", copies per picture " + (report.presented > 0 ? number(report.copiesPerPicture) : std::string("not measured yet")) + ", copies counted " + std::to_string(report.copiesCounted) + ", pictures presented " + std::to_string(report.presented) + "\n";
    text += "  Stages:\n";
    for (const PathStage& stage : report.stages) {
        text += std::string("    ") + stageLabel(stage.key) + ": " + std::to_string(stage.count);
        if (stage.bytes > 0) {
            text += ", " + megabytes(stage.bytes);
        }
        if (stage.timed) {
            text += ", " + number(stage.ms) + " ms";
        } else if (stage.key == "conversion-pass") {
            text += ", time not measured";
        } else if (stage.count == 0) {
            text += ", not used on this path";
        } else {
            text += ", time not measured yet";
        }
        if (!stage.insideOf.empty()) {
            text += " (inside the " + std::string(stageLabel(stage.insideOf)) + ")";
        }
        text += "\n";
    }
    if (report.latencyKnown) {
        text += "  Latency along the path: " + number(report.latencyMs) + " ms (decode step plus upload call, smoothed means; the wait in the picture queue and the graphics time of the conversion pass are not included)\n";
    } else {
        text += "  Latency along the path: not measured yet\n";
    }
    if (report.presented > 0) {
        text += "  Upload call, 95th percentile " + number(report.uploadP95Ms) + " ms, 99th percentile " + number(report.uploadP99Ms) + " ms\n";
    }
    if (report.firstPictureMs > 0.0) {
        text += "  First picture after opening: " + number(report.firstPictureMs) + " ms\n";
    }
    text += std::string("  Decoding card and drawing card: ") + adapterMatchName(report.adapter) + " (" + report.adapterText + ")\n";
    return text;
}

std::string videoPathJson(const VideoPathReport& report) {
    nlohmann::json out;
    out["path"] = pathKindName(report.kind);
    out["pathText"] = report.kindText;
    out["reasonCode"] = report.code;
    out["reason"] = report.reason;
    out["fallbackReason"] = report.fallbackReason;
    out["fallbackLines"] = report.fallbackLines;
    out["codec"] = report.codec;
    out["pixelFormat"] = report.pixelFormat;
    out["decoder"] = report.decoder;
    out["backend"] = report.backend;
    out["card"] = report.card;
    out["copyRoute"] = report.copyRoute;
    out["copiesPerPicture"] = report.copiesPerPicture;
    out["copiesCounted"] = report.copiesCounted;
    out["presented"] = report.presented;
    out["zeroCopy"] = report.zeroCopy;
    nlohmann::json stages = nlohmann::json::array();
    for (const PathStage& stage : report.stages) {
        nlohmann::json item;
        item["stage"] = stage.key;
        item["count"] = stage.count;
        item["bytes"] = stage.bytes;
        if (stage.timed) {
            item["ms"] = stage.ms;
        } else {
            item["ms"] = nullptr;
        }
        item["insideOf"] = stage.insideOf;
        stages.push_back(std::move(item));
    }
    out["stages"] = std::move(stages);
    if (report.latencyKnown) {
        out["latencyMs"] = report.latencyMs;
    } else {
        out["latencyMs"] = nullptr;
    }
    out["uploadP95Ms"] = report.uploadP95Ms;
    out["uploadP99Ms"] = report.uploadP99Ms;
    out["firstPictureMs"] = report.firstPictureMs;
    out["adapterMatch"] = adapterMatchName(report.adapter);
    out["adapterNote"] = report.adapterText;
    return out.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

std::string videoPathReportText(const std::string& version, const std::string& platform, const RendererIdentity& renderer, const std::vector<std::pair<std::string, VideoPathReport>>& clips) {
    std::string text = "NyrexVJ video path report, version " + version + ", " + platform + "\n";
    text += "Drawing card: " + (renderer.renderer.empty() ? std::string("not known") : renderer.renderer);
    if (!renderer.vendor.empty()) {
        text += " (" + renderer.vendor + ")";
    }
    if (isSoftwareRenderer(renderer.vendor, renderer.renderer)) {
        text += ", a software renderer: the numbers say nothing about a graphics card";
    }
    text += "\n";
    text += std::string("Hand-over to OpenGL on the graphics card built (one copy inside the card, not zero copy): ") + (kGpuFrameBuilt ? "yes" : "no") + "\n";
    if (clips.empty()) {
        text += "No video is loaded.\n";
    }
    for (const auto& clip : clips) {
        text += "\n" + videoPathText(clip.first, clip.second);
    }
    return redact::redactSecrets(text);
}

}
