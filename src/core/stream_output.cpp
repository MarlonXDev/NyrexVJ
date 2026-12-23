#include "core/stream_output.hpp"

#include "core/output_map.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace nvj {
namespace streamout {

namespace {

constexpr ProfileSpec kProfiles[] = {
    {"Low latency", 120000, 0.5, 3, 1500000, 0.6},
    {"Balanced", 250000, 1.0, 6, 3000000, 1.5},
    {"Smooth", 800000, 2.0, 10, 6000000, 4.0},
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

bool keyUsable(const std::string& key) {
    if (key.empty() || key.size() > kMaxKeyBytes) {
        return false;
    }
    return std::all_of(key.begin(), key.end(), [](char c) {
        const unsigned char u = static_cast<unsigned char>(c);
        return u > 0x20 && u < 0x7f;
    });
}

bool startsWithRtmp(const std::string& url) {
    std::string head;
    for (size_t i = 0; i < url.size() && i < 8; ++i) {
        head += static_cast<char>(std::tolower(static_cast<unsigned char>(url[i])));
    }
    return head.rfind("rtmp://", 0) == 0 || head == "rtmps://";
}

std::string cutText(const std::string& text, size_t bytes) {
    if (text.size() <= bytes) {
        return text;
    }
    size_t end = bytes;
    while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0u) == 0x80u) {
        --end;
    }
    return text.substr(0, end);
}

Check fail(const std::string& error) {
    Check check;
    check.error = error;
    return check;
}

bool sameEncoderFits(const Settings& settings, const Target& target, std::string& error) {
    if (target.role == Role::RtmpPublisher && settings.codec == "hevc-gpu") {
        error = "An RTMP server takes H.264 only. Choose another codec";
        return false;
    }
    return true;
}

}

void Settings::setFirstUrl(const std::string& url) {
    if (targets.empty()) {
        targets.emplace_back();
    }
    targets.front().url = url;
}

bool Settings::anyAddress() const {
    return std::any_of(targets.begin(), targets.end(), [](const TargetEntry& entry) { return entry.on && !entry.url.empty(); });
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
    case Role::RtmpPublisher:
        return "rtmp-publisher";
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
    case Role::RtmpPublisher:
        return "RTMP, publishes to a streaming service";
    }
    return "";
}

std::string targetLabel(const TargetEntry& entry, int slot) {
    if (!entry.name.empty()) {
        return entry.name;
    }
    const stream::ParseResult parsed = stream::parseOutputUrl(entry.url);
    if (parsed.ok && !parsed.url.host.empty()) {
        return parsed.url.host;
    }
    return std::to_string(slot + 1);
}

bool splitRtmpKey(std::string& url, std::string& key) {
    if (!startsWithRtmp(url)) {
        return false;
    }
    const size_t pathStart = url.find('/', url.find("://") + 3);
    if (pathStart == std::string::npos) {
        return false;
    }
    const size_t appEnd = url.find('/', pathStart + 1);
    if (appEnd == std::string::npos || appEnd + 1 >= url.size()) {
        return false;
    }
    const size_t query = url.find('?', pathStart);
    const size_t slash = url.rfind('/', query == std::string::npos ? std::string::npos : query);
    const std::string last = url.substr(slash + 1);
    if (last.empty() || (!key.empty() && key != last)) {
        return false;
    }
    key = last;
    url.erase(slash);
    return true;
}

void enterAddress(TargetEntry& entry, const std::string& url, const std::string& key) {
    const std::string address = trimmed(url);
    const bool changed = address != entry.url;
    std::string pasted;
    entry.url = address;
    entry.key = trimmed(key);
    if (changed && splitRtmpKey(entry.url, pasted)) {
        entry.key = pasted;
        return;
    }
    splitRtmpKey(entry.url, entry.key);
}

Check checkTarget(const std::string& address, stream::Profile profile, const std::string& streamKey) {
    std::string text = trimmed(address);
    std::string key = trimmed(streamKey);
    if (text.empty()) {
        return fail("No address is entered");
    }
    splitRtmpKey(text, key);
    const stream::ParseResult parsed = stream::parseOutputUrl(text);
    if (!parsed.ok) {
        return fail(parsed.error);
    }
    Check check;
    const stream::ParsedUrl& url = parsed.url;
    const ProfileSpec& spec = outputSpec(profile);
    Target& target = check.target;
    target.writeTimeoutMicros = spec.writeTimeoutMicros;
    target.keyframeSeconds = spec.keyframeSeconds;
    target.queueFrames = std::clamp(spec.queueFrames, kMinQueueFrames, kMaxQueueFrames);
    target.sendQueueSeconds = spec.sendQueueSeconds;
    target.display = stream::maskUrl(text);
    target.port = url.port;
    if (url.scheme == stream::Scheme::Rtsp) {
        if (url.path.empty() || url.path == "/") {
            return fail("An RTSP output needs a path on the server, for example rtsp://server:8554/live");
        }
        if (url.path.find('?') != std::string::npos) {
            return fail("An RTSP output address takes no options");
        }
        target.role = Role::RtspPublisher;
        target.muxer = "rtsp";
        target.protocolWhitelist = "rtsp,rtp,tcp";
        target.headerOptions.emplace_back("rtsp_transport", "tcp");
        target.login = url.hasCredentials;
        target.opensPort = false;
    } else if (stream::isRtmp(url.scheme)) {
        std::string app = url.path;
        while (!app.empty() && app.front() == '/') {
            app.erase(app.begin());
        }
        while (!app.empty() && app.back() == '/') {
            app.pop_back();
        }
        if (app.empty()) {
            return fail("An RTMP address needs the application of the server, for example rtmp://server/live");
        }
        if (key.empty()) {
            return fail("Enter the stream key of the server");
        }
        if (!keyUsable(key)) {
            return fail("The stream key contains a character that is not allowed");
        }
        target.role = Role::RtmpPublisher;
        target.muxer = "flv";
        target.tls = url.scheme == stream::Scheme::Rtmps;
        target.login = true;
        target.protocolWhitelist = target.tls ? "rtmps,rtmp,tls,tcp" : "rtmp,tcp";
        target.headerOptions.emplace_back("flvflags", "no_duration_filesize");
        target.ioOptions.emplace_back("rtmp_app", app);
        target.ioOptions.emplace_back("tcp_nodelay", "1");
        if (target.tls) {
            target.ioOptions.emplace_back("tls_verify", "1");
        }
        target.secretOptions.emplace_back("rtmp_playpath", key);
        target.url = std::string(stream::schemeName(url.scheme)) + "://" + url.host + (url.port > 0 ? ":" + std::to_string(url.port) : std::string()) + "/" + app;
        check.ok = true;
        return check;
    } else {
        target.role = url.listener ? Role::SrtListener : Role::SrtCaller;
        target.muxer = "mpegts";
        target.protocolWhitelist = "srt";
        target.opensPort = url.listener;
    }
    const stream::OpenPlan plan = stream::makeOpenPlan(url, profile);
    target.url = plan.url;
    target.secretOptions = plan.secretOptions;
    target.srt = plan.srt;
    target.login = target.login || plan.srt.encrypted;
    check.ok = true;
    return check;
}

Plan planTargets(const Settings& settings) {
    Plan plan;
    for (size_t i = 0; i < settings.targets.size() && i < static_cast<size_t>(kMaxTargets); ++i) {
        const TargetEntry& entry = settings.targets[i];
        if (!entry.on || trimmed(entry.url).empty()) {
            continue;
        }
        Check check = checkTarget(entry.url, stream::profileFromInt(settings.profile), entry.key);
        if (check.ok) {
            sameEncoderFits(settings, check.target, check.error);
        }
        if (!check.error.empty()) {
            plan.error = check.error;
            return plan;
        }
        check.target.slot = static_cast<int>(i);
        check.target.name = targetLabel(entry, static_cast<int>(i));
        plan.targets.push_back(std::move(check.target));
    }
    if (plan.targets.empty()) {
        plan.error = "No address is entered";
    }
    return plan;
}

const std::vector<Service>& services() {
    static const std::vector<Service> list = {
        {"vrchat", "VRChat", "", 1920, 1080, 30, 4000, 0, 1000, 192, "Suggested values for a world that plays the stream of a media server. More kbit/s looks better and can add delay."},
        {"vrcdn", "VRCDN", "", 1920, 1080, 30, 3500, 0, 1000, 192, "3500 kbit/s is a common suggestion and not an official limit. The server and the stream key are in your VRCDN account."},
        {"topazchat", "TopazChat", "rtmp://topaz.chat/live", 1280, 720, 30, 2000, 2000, 1000, 320, "TopazChat takes up to 2000 kbit/s. You choose the stream key yourself. The world opens rtspt://topaz.chat/live/ followed by the key."},
        {"twitch", "Twitch", "rtmp://live.twitch.tv/app", 1920, 1080, 30, 6000, 6000, 2000, 160, "Suggested are up to 6000 kbit/s and a key frame every 2 seconds. The server and the stream key are in your Twitch dashboard."},
    };
    return list;
}

const Service* findService(const std::string& id) {
    for (const Service& service : services()) {
        if (id == service.id) {
            return &service;
        }
    }
    return nullptr;
}

void applyService(Settings& settings, const std::string& id) {
    const Service* service = findService(id);
    settings.service = service != nullptr ? id : std::string();
    if (service == nullptr) {
        return;
    }
    settings.profile = 1;
    if (settings.codec == "hevc-gpu") {
        settings.codec = "h264-gpu";
    }
    settings.mainProfile = false;
    settings.width = service->width;
    settings.height = service->height;
    settings.fps = service->fps;
    settings.rateMode = static_cast<int>(RateMode::Constant);
    settings.bitrate = service->bitrate;
    settings.keyframeMillis = service->keyframeMillis;
    settings.soundBitrate = service->soundBitrate;
    if (service->server[0] != '\0' && settings.firstUrl().empty()) {
        settings.setFirstUrl(service->server);
    }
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
    if (out.targets.size() > static_cast<size_t>(kMaxTargets)) {
        out.targets.resize(static_cast<size_t>(kMaxTargets));
    }
    for (TargetEntry& entry : out.targets) {
        entry.name = cutText(trimmed(entry.name), kMaxTargetNameBytes);
        entry.url = trimmed(entry.url);
        entry.key = trimmed(entry.key);
        if (entry.url.size() > stream::kMaxUrlBytes) {
            entry.url.clear();
        }
        if (entry.key.size() > kMaxKeyBytes) {
            entry.key.clear();
        }
        splitRtmpKey(entry.url, entry.key);
    }
    if (findService(out.service) == nullptr) {
        out.service.clear();
    }
    if (!pictureSourceValid(out.from)) {
        out.from.clear();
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
    out.rateMode = std::clamp(out.rateMode, 0, 1);
    out.bitrate = std::clamp(out.bitrate, kMinBitrate, kMaxBitrate);
    out.keyframeMillis = out.keyframeMillis <= 0 ? 0 : std::clamp(out.keyframeMillis, kMinKeyframeMillis, kMaxKeyframeMillis);
    out.sound = cutText(trimmed(out.sound), 200);
    out.soundBitrate = std::clamp(out.soundBitrate, kMinSoundBitrate, kMaxSoundBitrate);
    out.soundOffsetMs = std::clamp(out.soundOffsetMs, -kMaxSoundOffsetMs, kMaxSoundOffsetMs);
    return out;
}

bool untouched(const Settings& clean) {
    Settings plain;
    if (clean.targets.size() == 1 && clean.targets.front() == TargetEntry{}) {
        plain.targets.emplace_back();
    }
    return clean == plain;
}

double keyframeSeconds(const Settings& settings) {
    if (settings.keyframeMillis > 0) {
        return static_cast<double>(settings.keyframeMillis) / 1000.0;
    }
    return outputSpec(stream::profileFromInt(settings.profile)).keyframeSeconds;
}

RecordSettings toRecordSettings(const Settings& settings) {
    const Settings clean = normalize(settings);
    RecordSettings record;
    record.profile = RecordProfile::H264Software;
    codecProfile(clean.codec, record.profile);
    record.width = clean.width;
    record.height = clean.height;
    record.fps = clean.fps;
    record.quality = clean.quality;
    record.audio = !clean.sound.empty();
    record.audioChannels = 2;
    record.audioBitrate = clean.soundBitrate;
    record.alpha = false;
    record.crashSafe = false;
    record.live = clean.profile == 0 ? LiveTuning::Latency : LiveTuning::Quality;
    record.constantBitrate = clean.rateMode == static_cast<int>(RateMode::Constant) ? clean.bitrate : 0;
    record.mainProfile = clean.mainProfile;
    record.fullRange = clean.fullRange;
    record.keyframeInterval = std::max(1, static_cast<int>(std::lround(static_cast<double>(clean.fps) * keyframeSeconds(clean))));
    return record;
}

long long estimatedBitrate(const Settings& settings) {
    const Settings clean = normalize(settings);
    if (clean.rateMode == static_cast<int>(RateMode::Constant)) {
        return static_cast<long long>(clean.bitrate) * 1000;
    }
    RecordSettings record;
    codecProfile(clean.codec, record.profile);
    record.width = clean.width;
    record.height = clean.height;
    record.fps = clean.fps;
    record.quality = clean.quality;
    return recordTargetBitrate(record, record.profile == RecordProfile::HevcHardware ? 0.7 : 1.0);
}

std::string refusalText(Role role, bool login) {
    if (role == Role::RtmpPublisher) {
        return "The server refuses the stream. Check the stream key and the address";
    }
    if (login || role == Role::RtspPublisher) {
        return "The server refuses the login. Check the user name, the password and the address";
    }
    return "The receiver refuses the connection. Check the address";
}

bool pictureSourceValid(const std::string& name) {
    return name.empty() || name == "bus:a" || name == "bus:b" || pictureSourceOutput(name) >= 0;
}

int pictureSourceOutput(const std::string& name) {
    const size_t length = std::strlen(kOutputSliceSourcePrefix);
    if (name.rfind(kOutputSliceSourcePrefix, 0) != 0 || name.size() != length + 1) {
        return -1;
    }
    const int index = name[length] - '1';
    return index >= 0 && index < kMaxOutputs ? index : -1;
}

}
}
