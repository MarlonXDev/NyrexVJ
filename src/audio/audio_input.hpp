#pragma once

#include "audio/audio_channels.hpp"

#include <memory>
#include <string>
#include <vector>

namespace nvj {

enum class AudioDeviceKind { Input = 0, System, Program };

struct AudioDevice {
    std::string id;
    std::string name;
    bool loopback = false;
    AudioDeviceKind kind = AudioDeviceKind::Input;
    std::string program;
    bool playing = false;
};

enum class ProgramSoundSupport { Available, OldWindows, NotOnThisSystem, NoServer };

struct ProgramSource {
    std::string program;
    bool everythingElse = false;

    bool valid() const { return !program.empty(); }
};

ProgramSource programSourceFromId(const std::string& id);
std::string programSourceId(const std::string& program, bool everythingElse);
bool sameProgram(const std::string& a, const std::string& b);
const char* programSoundNote(ProgramSoundSupport support);

class AudioInput {
public:
    virtual ~AudioInput() = default;
    virtual std::vector<AudioDevice> listDevices() = 0;
    virtual bool start(const std::string& id, std::string& error) = 0;
    virtual void stop() = 0;
    virtual bool running() const = 0;
    virtual bool waiting() const { return false; }
    virtual int sampleRate() const = 0;
    virtual void drain(std::vector<float>& stereo) = 0;
    virtual ProgramSoundSupport programSupport() { return ProgramSoundSupport::NotOnThisSystem; }
};

std::unique_ptr<AudioInput> createAudioInput();

}
