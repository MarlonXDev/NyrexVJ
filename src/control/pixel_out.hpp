#pragma once

#include "control/udp_socket.hpp"
#include "core/pixel_map.hpp"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace nvj {

struct PixelStats {
    int universes = 0;
    int pixels = 0;
    int channels = 0;
    int effectiveRate = 0;
    unsigned long long frames = 0;
    unsigned long long packets = 0;
    unsigned long long skipped = 0;
    unsigned long long bytes = 0;
    unsigned long long offlinePackets = 0;
    unsigned long long blackouts = 0;
    unsigned long long failedSends = 0;
    double composeMicros = 0.0;
    double composeMicrosAverage = 0.0;
    double composeMicrosMax = 0.0;
    double latencyMs = 0.0;
    double latencyMsMax = 0.0;
    float powerScale = 1.0f;
    float level = 0.0f;
    int peak = 0;
    int lit = 0;
};

class PixelOutput {
public:
    void setMode(PixelMode mode);
    PixelMode mode() const { return mode_; }
    void setQuiet(bool quiet);
    bool quiet() const { return quiet_; }
    void setConfig(const PixelMapConfig& config);
    const PixelMapConfig& config() const { return config_; }
    void setAspect(float aspect);
    void setTest(PixelTest test);
    PixelTest test() const { return test_; }
    void setSource(const PixelSource& source, double capturedAt);
    void clearSource();
    bool wantsSource() const;
    void update(double dt, double now);
    void stop();
    void resetStats();

    const PixelPlan& plan() const { return plan_; }
    const std::vector<PixelDot>& dots() const { return dots_; }
    const std::vector<std::uint8_t>& channels() const { return channels_; }
    const PixelStats& stats() const { return stats_; }
    const std::string& error() const { return error_; }
    bool socketOpen() const { return socket_.isOpen(); }
    int localPort() const { return socket_.localPort(); }
    bool sending() const { return mode_ == PixelMode::Live && socket_.isOpen() && !quiet_; }
    int effectiveRate() const { return stats_.effectiveRate; }

private:
    void rebuild();
    void ensureSocket();
    void compose();
    void sendFrame(double now);
    void sendZeros(const std::vector<int>& universes, int frames);
    void blackout();
    int nextSequence(int universe);

    PixelMode mode_ = PixelMode::Off;
    bool quiet_ = false;
    bool waitForPicture_ = false;
    PixelMapConfig config_;
    float aspect_ = 16.0f / 9.0f;
    PixelTest test_ = PixelTest::Off;
    PixelPlan plan_;
    PixelStats stats_;
    UdpSocket socket_;
    std::string socketHost_;
    int socketPort_ = 0;
    std::string error_;
    std::vector<PixelDot> dots_;
    std::vector<std::uint8_t> channels_;
    std::vector<std::uint8_t> last_;
    std::vector<double> lastSend_;
    std::vector<bool> sentOnce_;
    std::vector<std::uint8_t> picture_;
    PixelTest pictureTest_ = PixelTest::Off;
    PixelSource source_;
    bool haveSource_ = false;
    double sourceTime_ = 0.0;
    double accumulator_ = 0.0;
    double testClock_ = 0.0;
    std::map<int, std::uint8_t> sequence_;
    bool everSent_ = false;
};

}
