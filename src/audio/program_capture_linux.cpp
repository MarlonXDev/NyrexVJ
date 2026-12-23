#include "audio/program_capture_linux.hpp"

#include "core/log.hpp"

#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>

namespace nvj {

namespace {

constexpr int kSampleRate = 48000;
constexpr std::uint32_t kChunkBytes = 480 * 2 * sizeof(float);
constexpr size_t kMaxBuffered = static_cast<size_t>(kSampleRate) * 2 * 2;
constexpr size_t kMaxStreams = 32;
constexpr auto kConnectTime = std::chrono::milliseconds(2500);
constexpr auto kListTime = std::chrono::milliseconds(1500);
constexpr double kLookAgainSeconds = 1.0;
constexpr double kReconnectSeconds = 1.0;

double nowSeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

struct Listing {
    const pulse::Api* api = nullptr;
    std::vector<PulseProgram> programs;
};

std::string firstText(const pulse::Api& api, void* properties, std::initializer_list<const char*> keys) {
    if (properties != nullptr) {
        for (const char* key : keys) {
            const char* text = api.propertyText(properties, key);
            if (text != nullptr && *text != '\0') {
                return text;
            }
        }
    }
    return {};
}

void collectProgram(void*, const pulse::SinkInputInfo* info, int end, void* user) {
    if (end != 0 || info == nullptr) {
        return;
    }
    Listing& listing = *static_cast<Listing*>(user);
    if (listing.programs.size() >= 256) {
        return;
    }
    PulseProgram program;
    program.stream = info->index;
    program.program = firstText(*listing.api, info->properties, {"application.process.binary", "application.name", "node.name"});
    program.name = firstText(*listing.api, info->properties, {"application.name", "application.process.binary", "node.name"});
    program.playing = info->corked == 0;
    const std::string process = firstText(*listing.api, info->properties, {"application.process.id"});
    program.own = !process.empty() && std::strtol(process.c_str(), nullptr, 10) == static_cast<long>(getpid());
    if (!program.program.empty()) {
        listing.programs.push_back(std::move(program));
    }
}

}

std::vector<PulseProgram> listPulsePrograms(const pulse::Api& api, pulse::Session& session) {
    Listing listing;
    listing.api = &api;
    if (!api.canCapturePrograms() || !session.finish(api.sinkInputList(session.context(), &collectProgram, &listing), kListTime)) {
        session.close();
        return {};
    }
    return std::move(listing.programs);
}

void appendPrograms(const std::vector<PulseProgram>& programs, std::vector<AudioDevice>& devices) {
    const size_t first = devices.size();
    for (const PulseProgram& program : programs) {
        if (program.own) {
            continue;
        }
        const auto known = std::find_if(devices.begin() + static_cast<std::ptrdiff_t>(first), devices.end(), [&](const AudioDevice& device) { return sameProgram(device.program, program.program); });
        if (known != devices.end()) {
            known->playing = known->playing || program.playing;
            continue;
        }
        AudioDevice device;
        device.id = programSourceId(program.program, false);
        device.name = program.name;
        device.loopback = true;
        device.kind = AudioDeviceKind::Program;
        device.program = program.program;
        device.playing = program.playing;
        devices.push_back(std::move(device));
    }
}

bool PulseProgramCapture::start(const ProgramSource& source, std::string& error) {
    stop();
    if (!api_.canCapturePrograms()) {
        error = programSoundNote(ProgramSoundSupport::NoServer);
        return false;
    }
    {
        pulse::Session probe(api_);
        if (!probe.open(kConnectTime)) {
            error = "Could not open the audio input: no connection to PulseAudio or PipeWire";
            return false;
        }
    }
    source_ = source;
    stopFlag_.store(false);
    waiting_.store(!source.everythingElse);
    running_.store(true);
    thread_ = std::thread([this]() { run(); });
    return true;
}

void PulseProgramCapture::stop() {
    stopFlag_.store(true);
    if (thread_.joinable()) {
        thread_.join();
    }
    running_.store(false);
    std::lock_guard<std::mutex> lock(mutex_);
    samples_.clear();
}

void PulseProgramCapture::drain(std::vector<float>& stereo) {
    stereo.clear();
    std::lock_guard<std::mutex> lock(mutex_);
    stereo.swap(samples_);
}

void PulseProgramCapture::onChange(void*, int, std::uint32_t, void* user) {
    static_cast<PulseProgramCapture*>(user)->changed_ = true;
}

void PulseProgramCapture::run() {
    try {
        connectAndServe();
    } catch (...) {
        logLine("Program sound stopped after an error");
        closeStreams();
    }
    running_.store(false);
}

void PulseProgramCapture::connectAndServe() {
    bool reported = false;
    while (!stopFlag_.load()) {
        {
            pulse::Session session(api_);
            if (session.open(kConnectTime)) {
                reported = false;
                serve(session);
            } else if (!reported) {
                reported = true;
                logLine("Program sound: no connection to PulseAudio or PipeWire, trying again");
            }
            closeStreams();
        }
        waiting_.store(!source_.everythingElse);
        const double until = nowSeconds() + kReconnectSeconds;
        while (!stopFlag_.load() && nowSeconds() < until) {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
    }
}

void PulseProgramCapture::serve(pulse::Session& session) {
    if (api_.contextSetSubscribe != nullptr && api_.contextSubscribe != nullptr) {
        api_.contextSetSubscribe(session.context(), &PulseProgramCapture::onChange, this);
        if (void* operation = api_.contextSubscribe(session.context(), pulse::kSubscribeSinkInputs, nullptr, nullptr)) {
            api_.operationUnref(operation);
        }
    }
    Listing listing;
    listing.api = &api_;
    void* operation = nullptr;
    double nextLook = 0.0;
    changed_ = true;
    while (!stopFlag_.load() && session.alive()) {
        const double now = nowSeconds();
        if (operation == nullptr && (changed_ || now >= nextLook)) {
            changed_ = false;
            nextLook = now + kLookAgainSeconds;
            listing.programs.clear();
            operation = api_.sinkInputList(session.context(), &collectProgram, &listing);
        }
        if (!session.pump()) {
            break;
        }
        if (operation != nullptr && api_.operationState(operation) != pulse::kOperationRunning) {
            api_.operationUnref(operation);
            operation = nullptr;
            follow(session, listing.programs);
        }
        readStreams();
        publish(nowSeconds());
    }
    if (operation != nullptr) {
        api_.operationUnref(operation);
    }
    closeStreams();
    session.close();
}

void PulseProgramCapture::follow(pulse::Session& session, const std::vector<PulseProgram>& programs) {
    const auto wanted = [&](const PulseProgram& program) { return sameProgram(program.program, source_.program) != source_.everythingElse; };
    bool found = source_.everythingElse;
    for (const PulseProgram& program : programs) {
        found = found || wanted(program);
    }
    waiting_.store(!found);
    for (Stream& stream : streams_) {
        const bool still = std::any_of(programs.begin(), programs.end(), [&](const PulseProgram& program) { return program.stream == stream.index && wanted(program); });
        if (!still || stream.failed) {
            closeStream(stream);
        }
    }
    std::erase_if(streams_, [](const Stream& stream) { return stream.handle == nullptr; });
    for (const PulseProgram& program : programs) {
        const bool open = std::any_of(streams_.begin(), streams_.end(), [&](const Stream& stream) { return stream.index == program.stream; });
        if (open || !wanted(program) || streams_.size() >= kMaxStreams) {
            continue;
        }
        const pulse::SampleSpec spec{pulse::kSampleFloat32, static_cast<std::uint32_t>(kSampleRate), 2};
        const pulse::BufferAttr attributes{UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX, kChunkBytes};
        Stream stream;
        stream.index = program.stream;
        stream.handle = api_.streamNew(session.context(), "Program sound", &spec, nullptr);
        if (stream.handle == nullptr) {
            continue;
        }
        if (api_.streamMonitor(stream.handle, program.stream) < 0 || api_.streamConnectRecord(stream.handle, nullptr, &attributes, pulse::kStreamAdjustLatency | pulse::kStreamDontMove) < 0) {
            api_.streamUnref(stream.handle);
            continue;
        }
        blend_.add(stream.index);
        streams_.push_back(stream);
    }
}

void PulseProgramCapture::readStreams() {
    const double now = nowSeconds();
    for (Stream& stream : streams_) {
        const int state = api_.streamState(stream.handle);
        if (state == pulse::kStreamFailed || state == pulse::kStreamTerminated) {
            stream.failed = true;
            blend_.remove(stream.index);
            continue;
        }
        if (state != pulse::kStreamReady) {
            continue;
        }
        for (int round = 0; round < 64; ++round) {
            const size_t readable = api_.streamReadable(stream.handle);
            if (readable == 0 || readable == static_cast<size_t>(-1)) {
                break;
            }
            const void* data = nullptr;
            size_t bytes = 0;
            if (api_.streamPeek(stream.handle, &data, &bytes) < 0 || bytes == 0) {
                break;
            }
            blend_.feed(stream.index, static_cast<const float*>(data), bytes / (2 * sizeof(float)), now);
            api_.streamDrop(stream.handle);
        }
    }
}

void PulseProgramCapture::publish(double now) {
    piece_.clear();
    blend_.take(now, piece_);
    if (piece_.empty()) {
        return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    if (samples_.size() + piece_.size() > kMaxBuffered) {
        samples_.clear();
    }
    samples_.insert(samples_.end(), piece_.begin(), piece_.end());
}

void PulseProgramCapture::closeStream(Stream& stream) {
    if (stream.handle != nullptr) {
        api_.streamDisconnect(stream.handle);
        api_.streamUnref(stream.handle);
        stream.handle = nullptr;
    }
    blend_.remove(stream.index);
}

void PulseProgramCapture::closeStreams() {
    for (Stream& stream : streams_) {
        closeStream(stream);
    }
    streams_.clear();
    blend_.clear();
}

}
