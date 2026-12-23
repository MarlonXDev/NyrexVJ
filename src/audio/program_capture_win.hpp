#pragma once

#include "audio/audio_input.hpp"
#include "audio/wasapi_util.hpp"

#include <atomic>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace nvj {

ProgramSoundSupport windowsProgramSupport();
void appendWindowsPrograms(IMMDeviceEnumerator* enumerator, std::vector<AudioDevice>& devices);

class WindowsProgramCapture {
public:
    static constexpr int kSampleRate = 48000;

    WindowsProgramCapture() = default;
    ~WindowsProgramCapture() { stop(); }
    WindowsProgramCapture(const WindowsProgramCapture&) = delete;
    WindowsProgramCapture& operator=(const WindowsProgramCapture&) = delete;

    bool start(const ProgramSource& source, std::string& error);
    void stop();
    bool running() const { return running_.load(); }
    bool waiting() const { return waiting_.load(); }
    void drain(std::vector<float>& stereo);

private:
    enum class Ending { Stopped, ProgramChanged, Failed };

    void run(std::shared_ptr<std::promise<std::string>> ready);
    void follow(const std::shared_ptr<std::promise<std::string>>& ready, bool& announced);
    Ending capture(DWORD target, bool programFound, const std::shared_ptr<std::promise<std::string>>& ready, bool& announced);
    DWORD pickTarget(DWORD current, bool currentSilent) const;
    bool pause(DWORD milliseconds) const;
    void store(const std::vector<float>& stereo);

    ProgramSource source_;
    wasapi::Handle stopEvent_;
    std::thread thread_;
    std::atomic<bool> running_{false};
    std::atomic<bool> waiting_{false};
    std::mutex mutex_;
    std::vector<float> samples_;
};

}
