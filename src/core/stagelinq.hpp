#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nvj {

constexpr int kStageLinqDiscoveryPort = 51337;
constexpr size_t kStageLinqTokenSize = 16;
constexpr size_t kStageLinqMaxString = 256;
constexpr size_t kStageLinqMaxFrame = 1500;
constexpr size_t kStageLinqMaxDevices = 32;
constexpr int kStageLinqMaxFramesPerSecond = 200;
constexpr double kStageLinqDeviceTimeout = 10.0;

enum class StageLinqAnnouncement { Ready, Leaving };

struct StageLinqFrame {
    std::array<unsigned char, kStageLinqTokenSize> token{};
    std::string connectionType;
    std::string deviceName;
    std::string softwareName;
    std::string softwareVersion;
    int servicePort = 0;
    StageLinqAnnouncement announcement = StageLinqAnnouncement::Ready;
};

enum class StageLinqParse { Frame, NotStageLinq, Other, Malformed };

StageLinqParse parseStageLinqFrame(const unsigned char* data, size_t size, StageLinqFrame& out);
bool utf16BeToUtf8(const unsigned char* data, size_t bytes, std::string& out);
std::string stageLinqTokenText(const std::array<unsigned char, kStageLinqTokenSize>& token);

struct StageLinqDevice {
    std::array<unsigned char, kStageLinqTokenSize> token{};
    std::string deviceName;
    std::string softwareName;
    std::string softwareVersion;
    int servicePort = 0;
    std::uint32_t address = 0;
    double firstSeen = 0.0;
    double lastSeen = 0.0;
    unsigned long long frames = 0;
};

class StageLinqTracker {
public:
    void advance(double dt);
    void onFrame(const StageLinqFrame& frame, std::uint32_t address);
    void onMalformed();
    void onOther();
    void reset();

    const std::vector<StageLinqDevice>& devices() const { return devices_; }
    size_t deviceCount() const { return devices_.size(); }
    double secondsSince(const StageLinqDevice& device) const;
    unsigned long long frames() const { return frames_; }
    unsigned long long malformed() const { return malformed_; }
    unsigned long long other() const { return other_; }
    unsigned long long dropped() const { return dropped_; }
    unsigned long long limited() const { return limited_; }
    unsigned long long left() const { return left_; }
    unsigned long long expired() const { return expired_; }

private:
    bool takeBudget();

    double time_ = 0.0;
    double budgetStart_ = 0.0;
    int budgetUsed_ = 0;
    std::vector<StageLinqDevice> devices_;
    unsigned long long frames_ = 0;
    unsigned long long malformed_ = 0;
    unsigned long long other_ = 0;
    unsigned long long dropped_ = 0;
    unsigned long long limited_ = 0;
    unsigned long long left_ = 0;
    unsigned long long expired_ = 0;
};

}
