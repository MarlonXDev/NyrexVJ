#pragma once

#include "core/laser.hpp"

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace nvj {

enum class LaserDacKind { None = 0, EtherDream = 1, Helios = 2 };

enum class LaserStop { None = 0, EmergencyStop = 1, ConnectionLost = 2 };

constexpr int kEtherDreamEmergencyStop = 3;

const char* laserDacKindName(LaserDacKind kind);
LaserDacKind laserDacKindFromName(const std::string& name);

struct LaserDacInfo {
    LaserDacKind kind = LaserDacKind::None;
    std::string id;
    std::string name;
    int bufferCapacity = 0;
    std::uint32_t maxPointRate = 0;
};

struct LaserOutputStatus {
    bool connected = false;
    bool playing = false;
    std::string error;
    std::string detail;
    unsigned long long frames = 0;
    unsigned long long points = 0;
    int bufferFullness = 0;
    int bufferCapacity = 0;
    int lightEngine = 0;
    int playback = 0;
};

constexpr double kLaserTimeLimit = 0.5;

class LaserPointStream {
public:
    void setDark(bool dark) { dark_.store(dark); }
    void submit(const laser::Frame& frame);
    size_t take(laser::Point* out, size_t count);
    bool takeFrame(laser::Frame& out);
    unsigned long long framesStarted() const { return started_; }
    void clear();
    bool expired() const;

private:
    bool lit() const;

    std::atomic<bool> dark_{false};
    std::atomic<double> submitted_{-1.0};
    std::mutex mutex_;
    laser::Frame pending_;
    bool hasPending_ = false;
    laser::Frame current_;
    size_t index_ = 0;
    unsigned long long started_ = 0;
};

class EtherDreamFinder {
public:
    bool start(int port, std::string& error);
    void stop();
    bool running() const { return thread_.joinable(); }
    std::vector<LaserDacInfo> found() const;
    void note(std::uint32_t address, const laser::DacBroadcast& broadcast);
    ~EtherDreamFinder();

private:
    struct Entry {
        LaserDacInfo info;
        double seen = 0.0;
    };
    mutable std::mutex mutex_;
    std::vector<Entry> entries_;
    std::thread thread_;
    std::atomic<bool> stop_{false};
};

std::vector<LaserDacInfo> listHeliosDacs(std::string& error);
std::string libusbLoadError();

class HeliosFinder {
public:
    ~HeliosFinder();
    void look(bool wanted);
    void stop();
    std::vector<LaserDacInfo> found(std::string& error) const;

private:
    mutable std::mutex mutex_;
    std::vector<LaserDacInfo> list_;
    std::string error_;
    std::thread thread_;
    std::atomic<bool> stop_{false};
    std::atomic<bool> wanted_{false};
};

class LaserOutput {
public:
    LaserOutput();
    ~LaserOutput();
    LaserOutput(const LaserOutput&) = delete;
    LaserOutput& operator=(const LaserOutput&) = delete;

    void configure(LaserDacKind kind, const std::string& id, int port = laser::kEtherDreamPort);
    void setArmed(bool armed);
    bool armed() const { return armed_.load(); }
    LaserStop stoppedBy() const { return stoppedBy_.load(); }
    void setPointRate(int pps) { pps_.store(pps); }
    void submit(const laser::Frame& frame) { stream_.submit(frame); }
    void setDark(bool dark) { stream_.setDark(dark); }
    void stop();
    LaserDacKind kind() const { return kind_; }
    const std::string& id() const { return id_; }
    LaserOutputStatus status() const;

private:
    void runEtherDream(std::string host, int port);
    void runHelios(std::string id);
    void disarm(LaserStop reason);
    void setStatus(const LaserOutputStatus& status);
    void rest(int ms);

    LaserDacKind kind_ = LaserDacKind::None;
    std::string id_;
    int port_ = laser::kEtherDreamPort;
    LaserPointStream stream_;
    std::thread thread_;
    std::atomic<bool> stop_{false};
    bool wanted_ = false;
    std::atomic<bool> armed_{false};
    std::atomic<LaserStop> stoppedBy_{LaserStop::None};
    std::atomic<int> pps_{30000};
    mutable std::mutex statusMutex_;
    LaserOutputStatus status_;
};

}
