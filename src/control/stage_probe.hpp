#pragma once

#include "control/udp_socket.hpp"
#include "core/stage_toolkit.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace nvj {

constexpr double kArtPollWait = 3.0;
constexpr double kVrchatListenMin = 1.0;
constexpr double kVrchatListenMax = 60.0;
constexpr double kProbeMinGap = 2.0;
constexpr double kOscTestGap = 0.5;
constexpr size_t kProbeMaxNodes = 16;
constexpr size_t kProbeMaxAddresses = 256;
constexpr int kProbeDatagramsPerUpdate = 256;
constexpr int kProbeFallbackFirst = 49300;
constexpr int kProbeFallbackCount = 40;

enum class NetProbeKind { None, ArtPoll, VrchatListen };
enum class NetProbeState { Idle, Running, Done, Failed };

struct VrchatSeen {
    std::string address;
    std::string value;
    unsigned long long count = 0;
    double lastAt = 0.0;
};

struct NetProbeResult {
    NetProbeKind kind = NetProbeKind::None;
    NetProbeState state = NetProbeState::Idle;
    std::string message;
    double elapsed = 0.0;
    double limit = 0.0;
    std::string target;
    int listenPort = 0;
    bool sharedPort = false;
    std::vector<ArtNodeInfo> nodes;
    bool targetReplied = false;
    bool discovery = false;
    unsigned long long packets = 0;
    unsigned long long messages = 0;
    unsigned long long ignored = 0;
    std::string avatar;
    std::vector<VrchatSeen> seen;
};

class StageProbe {
public:
    bool startArtPoll(const std::string& host, int port, std::string& error);
    bool startArtDiscovery(const std::string& broadcast, int port, std::string& error);
    bool startVrchatListen(int port, bool allowRemote, double seconds, std::string& error);
    bool sendOscTest(const std::string& host, int port, const std::string& name, float value, std::string& error);
    void cancel();
    void clear();
    void update(double dt);

    bool running() const { return result_.state == NetProbeState::Running; }
    bool socketOpen() const { return socket_.isOpen(); }
    const NetProbeResult& result() const { return result_; }
    bool seenAddress(const std::string& address) const;
    unsigned long long testsSent() const { return testsSent_; }
    unsigned long long pollsSent() const { return pollsSent_; }

private:
    void readPoll();
    void readVrchat();
    void finish(const std::string& message);

    NetProbeResult result_;
    UdpSocket socket_;
    std::uint32_t pollTarget_ = 0;
    double clock_ = 0.0;
    double lastPoll_ = -100.0;
    double lastTest_ = -100.0;
    unsigned long long testsSent_ = 0;
    unsigned long long pollsSent_ = 0;
};

}
