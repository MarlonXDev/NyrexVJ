#include "core/stream_output.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace nvj {
namespace streamout {

namespace {

constexpr ProfileSpec kProfiles[] = {
    {"Low latency", 120000, 0.5, 3, 1500000},
    {"Balanced", 250000, 1.0, 6, 3000000},
    {"Smooth", 800000, 2.0, 10, 6000000},
};

struct Codec {
    const char* id;
    const char* label;
    RecordProfile profile;
};

constexpr Codec kCodecs[kMaxCodecs] = {
    {"h264", "H.264", RecordProfile::H264Software},
    {"h264-gpu", "H.264 (graphics card)", RecordProfile::H264Hardware},
    {"hevc-gpu", "HEVC (graphics card)", RecordProfile::HevcHardware},
};

std::string lowerPrefix(const std::string& text, size_t count) {
    std::string out;
    for (size_t i = 0; i < text.size() && i < count; ++i) {
        out += static_cast<char>(std::tolower(static_cast<unsigned char>(text[i])));
    }
    return out;
}

std::string trimmed(const std::string& text) {
    size_t first = 0;
    size_t last = text.size();
    while (first < last && (text[first] == ' ' || text[first] == '\t')) {
        ++first;
    }
    while (last > first && (text[last - 1] == ' ' || text[last - 1] == '\t' || text[last - 1] == '\r' || text[last - 1] == '\n')) {
        --last;
    }
    return text.substr(first, last - first);
}

}

const ProfileSpec& outputSpec(stream::Profile profile) {
    const int index = std::clamp(static_cast<int>(profile), 0, 2);
    return kProfiles[index];
}

const char* roleName(Role role) {
    switch (role) {
    case Role::SrtCaller:
        return "srt-caller";
    case Role::SrtListener:
        return "srt-listener";
    case Role::RtspPublisher:
        return "rtsp-publisher";
    }
    return "srt-caller";
}

const char* roleLabel(Role role) {
    switch (role) {
    case Role::SrtCaller:
        return "SRT, sends to a receiver that listens (caller)";
    case Role::SrtListener:
        return "SRT, waits for a receiver to connect (listener)";
    case Role::RtspPublisher:
        return "RTSP, publishes to an RTSP server (publisher)";
    }
    return "";
}

Check checkTarget(const std::string& address, stream::Profile profile) {
    Check check;
    const std::string text = trimmed(address);
    if (text.empty()) {
        check.error = "No address is entered";
        return check;
    }
    const std::string head = lowerPrefix(text, 7);
    if (head.compare(0, 6, "srt://") != 0 && head != "rtsp://") {
        check.error = "The address of a network output must start with srt:// or rtsp://";
        return check;
    }
    const stream::ParseResult parsed = stream::parseUrl(text);
    if (!parsed.ok) {
        check.error = parsed.error;
        return check;
    }
    const stream::ParsedUrl& url = parsed.url;
    const ProfileSpec& spec = outputSpec(profile);
    Target& target = check.target;
    target.writeTimeoutMicros = spec.writeTimeoutMicros;
    target.keyframeSeconds = spec.keyframeSeconds;
    target.queueFrames = std::clamp(spec.queueFrames, kMinQueueFrames, kMaxQueueFrames);
    target.display = stream::maskUrl(text);
    target.port = url.port;
    if (url.scheme == stream::Scheme::Rtsp) {
        if (url.path.empty() || url.path == "/") {
            check.error = "An RTSP output needs a path on the server, for example rtsp://server:8554/live";
            return check;
        }
        if (url.path.find('?') != std::string::npos) {
            check.error = "An RTSP output address takes no options";
            return check;
        }
        target.role = Role::RtspPublisher;
        target.muxer = "rtsp";
        target.protocolWhitelist = "rtsp,rtp,tcp";
        target.headerOptions.emplace_back("rtsp_transport", "tcp");
        target.opensPort = false;
    } else if (url.scheme == stream::Scheme::Srt) {
        target.role = url.listener ? Role::SrtListener : Role::SrtCaller;
        target.muxer = "mpegts";
        target.protocolWhitelist = "srt";
        target.opensPort = url.listener;
    } else {
        check.error = "The address of a network output must start with srt:// or rtsp://";
        return check;
    }
    const stream::OpenPlan plan = stream::makeOpenPlan(url, profile);
    target.url = plan.url;
    target.secretOptions = plan.secretOptions;
    target.srt = plan.srt;
    check.ok = true;
    return check;
}

bool codecProfile(const std::string& id, RecordProfile& profile) {
    for (const Codec& codec : kCodecs) {
        if (id == codec.id) {
            profile = codec.profile;
            return true;
        }
    }
    return false;
}

const char* codecId(RecordProfile profile) {
    for (const Codec& codec : kCodecs) {
        if (codec.profile == profile) {
            return codec.id;
        }
    }
    return kCodecs[0].id;
}

const char* codecLabel(const std::string& id) {
    for (const Codec& codec : kCodecs) {
        if (id == codec.id) {
            return codec.label;
        }
    }
    return kCodecs[0].label;
}

Settings normalize(const Settings& requested) {
    Settings out = requested;
    out.url = trimmed(out.url);
    if (out.url.size() > stream::kMaxUrlBytes) {
        out.url.clear();
    }
    out.profile = std::clamp(out.profile, 0, 2);
    RecordProfile profile = RecordProfile::H264Software;
    if (!codecProfile(out.codec, profile)) {
        out.codec = kCodecs[0].id;
    }
    if (out.width <= 0 || out.height <= 0) {
        out.width = 1280;
        out.height = 720;
    }
    out.width = std::clamp(out.width, kMinRecordDimension, kMaxRecordDimension);
    out.height = std::clamp(out.height, kMinRecordDimension, kMaxRecordDimension);
    out.width -= out.width % 2;
    out.height -= out.height % 2;
    while (static_cast<long long>(out.width) * out.height > kMaxRecordPixels) {
        out.width = out.width * 3 / 4;
        out.height = out.height * 3 / 4;
        out.width -= out.width % 2;
        out.height -= out.height % 2;
    }
    int best = kRecordFrameRates[0];
    for (int rate : kRecordFrameRates) {
        if (std::abs(rate - out.fps) < std::abs(best - out.fps)) {
            best = rate;
        }
    }
    out.fps = best;
    out.quality = std::clamp(out.quality, 0, 100);
    return out;
}

RecordSettings toRecordSettings(const Settings& settings, const Target& target) {
    const Settings clean = normalize(settings);
    RecordSettings record;
    record.profile = RecordProfile::H264Software;
    codecProfile(clean.codec, record.profile);
    record.width = clean.width;
    record.height = clean.height;
    record.fps = clean.fps;
    record.quality = clean.quality;
    record.audio = false;
    record.alpha = false;
    record.crashSafe = false;
    record.keyframeInterval = std::max(1, static_cast<int>(std::lround(static_cast<double>(clean.fps) * target.keyframeSeconds)));
    return record;
}

long long estimatedBitrate(const Settings& settings) {
    const Settings clean = normalize(settings);
    RecordSettings record;
    codecProfile(clean.codec, record.profile);
    record.width = clean.width;
    record.height = clean.height;
    record.fps = clean.fps;
    record.quality = clean.quality;
    return recordTargetBitrate(record, record.profile == RecordProfile::HevcHardware ? 0.7 : 1.0);
}

}
}
