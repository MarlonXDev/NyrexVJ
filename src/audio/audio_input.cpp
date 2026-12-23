#include "audio/audio_input.hpp"

#include <algorithm>
#include <cctype>

namespace nvj {

namespace {

constexpr const char* kOnlyPrefix = "app:";
constexpr const char* kExceptPrefix = "except:";
constexpr size_t kMaxProgramName = 260;

std::string lowered(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

}

ProgramSource programSourceFromId(const std::string& id) {
    ProgramSource source;
    if (id.rfind(kOnlyPrefix, 0) == 0) {
        source.program = id.substr(4);
    } else if (id.rfind(kExceptPrefix, 0) == 0) {
        source.program = id.substr(7);
        source.everythingElse = true;
    }
    if (source.program.size() > kMaxProgramName) {
        source.program.clear();
    }
    return source;
}

std::string programSourceId(const std::string& program, bool everythingElse) {
    return std::string(everythingElse ? kExceptPrefix : kOnlyPrefix) + lowered(program);
}

bool sameProgram(const std::string& a, const std::string& b) {
    return lowered(a) == lowered(b);
}

const char* programSoundNote(ProgramSoundSupport support) {
    switch (support) {
    case ProgramSoundSupport::OldWindows:
        return "Listening to a single program needs Windows 10 version 2004 or newer.";
    case ProgramSoundSupport::NotOnThisSystem:
        return "Listening to a single program is not available on macOS. Send the program to a virtual sound device such as BlackHole and choose that device here.";
    case ProgramSoundSupport::NoServer:
        return "Listening to a single program needs PulseAudio or PipeWire with its PulseAudio server.";
    default:
        return "";
    }
}

}
