#pragma once

#include "audio/audio_input.hpp"
#include "audio/pulse_api.hpp"
#include "audio/stream_blend.hpp"

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace nvj {

struct PulseProgram {
    std::uint32_t stream = 0;
    std::string program;
    std::string name;
    bool playing = false;
    bool own = false;
};

std::vector<PulseProgram> listPulsePrograms(const pulse::Api& api, pulse::Session& session);
void appendPrograms(const std::vector<PulseProgram>& programs, std::vector<AudioDevice>& devices);

class PulseProgramCapture {
public:
    explicit PulseProgramCapture(const pulse::Api& api) : api_(api) {}
    ~PulseProgramCapture() { stop(); }
    PulseProgramCapture(const PulseProgramCapture&) = delete;
    PulseProgramCapture& operator=(const PulseProgramCapture&) = delete;

    bool start(const ProgramSource& source, std::string& error);
    void stop();
    bool running() const { return running_.load(); }
    bool waiting() const { return waiting_.load(); }
    void drain(std::vector<float>& stereo);

private:
    struct Stream {
        std::uint32_t index = 0;
        void* handle = nullptr;
        bool failed = false;
    };

    void run();
    void connectAndServe();
    void serve(pulse::Session& session);
    void follow(pulse::Session& session, const std::vector<PulseProgram>& programs);
    void readStreams();
    void closeStreams();
    void closeStream(Stream& stream);
    void publish(double now);
    static void onChange(void* context, int event, std::uint32_t index, void* user);

    const pulse::Api& api_;
    ProgramSource source_;
    std::thread thread_;
    std::atomic<bool> stopFlag_{false};
    std::atomic<bool> running_{false};
    std::atomic<bool> waiting_{true};
    bool changed_ = false;
    std::vector<Stream> streams_;
    StreamBlend blend_;
    std::vector<float> piece_;
    std::mutex mutex_;
    std::vector<float> samples_;
};

}
