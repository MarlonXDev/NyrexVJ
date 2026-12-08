#pragma once

#include "core/sdi_format.hpp"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace nvj {

struct SdiDevice {
    std::string name;
    std::string description;
};

struct SdiDevices {
    bool available = false;
    std::string problem;
    std::vector<SdiDevice> devices;
};

SdiDevices listSdiDevices();

enum class SdiState { Off, Opening, Running, Lost, Failed };

struct SdiOutputStatus {
    SdiState state = SdiState::Off;
    std::string device;
    std::string mode;
    std::string error;
    unsigned long long framesWritten = 0;
    unsigned long long framesRepeated = 0;
    unsigned long long framesDropped = 0;
    unsigned long long reconnects = 0;
    bool scaled = false;
};

const char* sdiStateName(SdiState state);

class SdiOutputSender {
public:
    SdiOutputSender();
    ~SdiOutputSender();
    SdiOutputSender(const SdiOutputSender&) = delete;
    SdiOutputSender& operator=(const SdiOutputSender&) = delete;

    bool start(const std::string& device, int modeIndex, std::string& error, const std::string& muxerOverride = std::string());
    void stop();
    bool running() const;
    void submitRgbaBottomUp(const std::uint8_t* pixels, int width, int height);
    SdiOutputStatus status() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}
