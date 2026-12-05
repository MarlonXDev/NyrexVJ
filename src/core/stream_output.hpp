#pragma once

#include "core/record_plan.hpp"
#include "core/stream_url.hpp"

#include <string>
#include <utility>
#include <vector>

namespace nvj {
namespace streamout {

enum class Role { SrtCaller, SrtListener, RtspPublisher };

struct ProfileSpec {
    const char* name;
    long long srtLatencyMicros;
    double keyframeSeconds;
    int queueFrames;
    long long writeTimeoutMicros;
};

struct Settings {
    std::string url;
    int profile = 1;
    std::string codec = "h264";
    int width = 1280;
    int height = 720;
    int fps = 30;
    int quality = 60;

    bool operator==(const Settings&) const = default;
};

struct Target {
    Role role = Role::SrtCaller;
    std::string url;
    std::string display;
    std::string muxer;
    std::string protocolWhitelist;
    std::vector<std::pair<std::string, std::string>> headerOptions;
    std::vector<std::pair<std::string, std::string>> secretOptions;
    stream::SrtFacts srt;
    bool opensPort = false;
    int port = 0;
    long long writeTimeoutMicros = 0;
    double keyframeSeconds = 1.0;
    int queueFrames = 6;
};

struct Check {
    bool ok = false;
    std::string error;
    Target target;
};

constexpr int kMinQueueFrames = 2;
constexpr int kMaxQueueFrames = 12;
constexpr int kMaxCodecs = 3;

const ProfileSpec& outputSpec(stream::Profile profile);
const char* roleName(Role role);
const char* roleLabel(Role role);
Check checkTarget(const std::string& address, stream::Profile profile);
Settings normalize(const Settings& requested);
bool codecProfile(const std::string& id, RecordProfile& profile);
const char* codecId(RecordProfile profile);
const char* codecLabel(const std::string& id);
RecordSettings toRecordSettings(const Settings& settings, const Target& target);
long long estimatedBitrate(const Settings& settings);

}
}
