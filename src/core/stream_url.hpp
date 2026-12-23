#pragma once

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace nvj {
namespace stream {

enum class Scheme { Rtsp, Srt, Udp, Http, Https, Rtmp, Rtmps };

enum class Profile { LowLatency = 0, Balanced = 1, Smooth = 2 };

enum class ListenScope { None, Loopback, Address, Wildcard };

constexpr size_t kMaxUrlBytes = 1024;
constexpr int kMaxStreams = 8;
constexpr int kMaxHttpStreams = 32;
constexpr int kMinPictureSide = 16;
constexpr int kMaxPictureSide = 8192;
constexpr long long kMaxPicturePixels = 8192LL * 4608LL;

struct Query {
    std::string key;
    std::string value;
};

struct ParsedUrl {
    Scheme scheme = Scheme::Rtsp;
    std::string host;
    int port = 0;
    std::string user;
    std::string password;
    std::string path;
    std::vector<Query> query;
    bool listener = false;
    bool hasCredentials = false;
};

struct ParseResult {
    bool ok = false;
    std::string error;
    ParsedUrl url;
};

struct SrtFacts {
    bool caller = false;
    bool encrypted = false;
    bool hostIsName = false;
    int connectTimeoutMillis = 0;
};

struct OpenPlan {
    std::string url;
    std::vector<std::pair<std::string, std::string>> options;
    std::vector<std::pair<std::string, std::string>> secretOptions;
    bool listener = false;
    bool waitsForPeer = false;
    bool paced = false;
    bool tls = false;
    int maxStreams = kMaxStreams;
    SrtFacts srt;
};

struct ProfileSpec {
    const char* name;
    double lagLimitSeconds;
    long long srtLatencyMicros;
    long long probeBytes;
    long long analyzeMicros;
    long long maxDelayMicros;
    int udpFifoPackets;
    bool noBuffer;
};

ParseResult parseUrl(const std::string& text);
ParseResult parseOutputUrl(const std::string& text);
bool isHttp(Scheme scheme);
bool isRtmp(Scheme scheme);
std::string maskUrl(const std::string& text);
const char* schemeName(Scheme scheme);
const ProfileSpec& profileSpec(Profile profile);
Profile profileFromInt(int value);
OpenPlan makeOpenPlan(const ParsedUrl& url, Profile profile);
bool isSecretKey(const std::string& key);
std::string explainServerOpenFailure(const std::string& ffmpegText, bool noVideoStream, bool timedOut);
std::string explainSrtOpenFailure(const SrtFacts& facts, const std::string& ffmpegText, bool inputOutputError, double elapsedSeconds);
ListenScope listenerScope(const ParsedUrl& url);
const char* listenScopeName(ListenScope scope);
std::string listenRefusal(const ParsedUrl& url, bool allowAnyAddress);
std::string withLoopbackHost(const std::string& text);
bool codecAllowed(const std::string& codecName);
bool pictureSizeAllowed(int width, int height);

}
}
