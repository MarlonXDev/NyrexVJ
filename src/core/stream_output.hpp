#pragma once

#include "core/record_plan.hpp"
#include "core/stream_url.hpp"

#include <string>
#include <utility>
#include <vector>

namespace nvj {
namespace streamout {

enum class Role { SrtCaller, SrtListener, RtspPublisher, RtmpPublisher };

enum class RateMode { Quality = 0, Constant = 1 };

constexpr int kMaxTargets = 4;
constexpr size_t kMaxKeyBytes = 512;
constexpr size_t kMaxTargetNameBytes = 60;
constexpr int kMinBitrate = 200;
constexpr int kMaxBitrate = 60000;
constexpr int kMinSoundBitrate = 96;
constexpr int kMaxSoundBitrate = 320;
constexpr int kMaxSoundOffsetMs = 5000;
constexpr int kSoundRate = 48000;
constexpr int kMinKeyframeMillis = 500;
constexpr int kMaxKeyframeMillis = 10000;

struct ProfileSpec {
    const char* name;
    long long srtLatencyMicros;
    double keyframeSeconds;
    int queueFrames;
    long long writeTimeoutMicros;
    double sendQueueSeconds;
};

struct TargetEntry {
    std::string name;
    std::string url;
    std::string key;
    bool on = true;

    bool operator==(const TargetEntry&) const = default;
};

struct Settings {
    std::vector<TargetEntry> targets;
    std::string service;
    std::string from;
    int profile = 1;
    std::string codec = "h264";
    bool mainProfile = false;
    bool fullRange = false;
    int width = 1280;
    int height = 720;
    int fps = 30;
    int rateMode = 0;
    int bitrate = 3500;
    int quality = 60;
    int keyframeMillis = 0;
    std::string sound;
    int soundBitrate = 192;
    int soundOffsetMs = 0;

    std::string firstUrl() const { return targets.empty() ? std::string() : targets.front().url; }
    void setFirstUrl(const std::string& url);
    bool anyAddress() const;
    bool operator==(const Settings&) const = default;
};

struct Service {
    const char* id;
    const char* label;
    const char* server;
    int width;
    int height;
    int fps;
    int bitrate;
    int maxBitrate;
    int keyframeMillis;
    int soundBitrate;
    const char* hint;
};

struct Target {
    Role role = Role::SrtCaller;
    int slot = 0;
    std::string name;
    std::string url;
    std::string display;
    std::string muxer;
    std::string protocolWhitelist;
    std::vector<std::pair<std::string, std::string>> headerOptions;
    std::vector<std::pair<std::string, std::string>> ioOptions;
    std::vector<std::pair<std::string, std::string>> secretOptions;
    stream::SrtFacts srt;
    bool tls = false;
    bool login = false;
    bool opensPort = false;
    int port = 0;
    long long writeTimeoutMicros = 0;
    double keyframeSeconds = 1.0;
    int queueFrames = 6;
    double sendQueueSeconds = 1.5;
};

struct Check {
    bool ok = false;
    std::string error;
    Target target;
};

struct Plan {
    std::vector<Target> targets;
    std::string error;
    bool ok() const { return error.empty() && !targets.empty(); }
};

constexpr int kMinQueueFrames = 2;
constexpr int kMaxQueueFrames = 12;
constexpr int kMaxCodecs = 3;

const ProfileSpec& outputSpec(stream::Profile profile);
const char* roleName(Role role);
const char* roleLabel(Role role);
std::string targetLabel(const TargetEntry& entry, int slot);
bool splitRtmpKey(std::string& url, std::string& key);
void enterAddress(TargetEntry& entry, const std::string& url, const std::string& key);
Check checkTarget(const std::string& address, stream::Profile profile, const std::string& key = std::string());
Plan planTargets(const Settings& settings);
Settings normalize(const Settings& requested);
bool untouched(const Settings& clean);
const std::vector<Service>& services();
const Service* findService(const std::string& id);
void applyService(Settings& settings, const std::string& id);
bool codecProfile(const std::string& id, RecordProfile& profile);
const char* codecId(RecordProfile profile);
const char* codecLabel(const std::string& id);
double keyframeSeconds(const Settings& settings);
RecordSettings toRecordSettings(const Settings& settings);
long long estimatedBitrate(const Settings& settings);
std::string refusalText(Role role, bool login);

bool pictureSourceValid(const std::string& name);
int pictureSourceOutput(const std::string& name);

}
}
