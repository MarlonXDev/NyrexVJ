#pragma once

#include "control/control_targets.hpp"

#include <array>
#include <map>
#include <string>
#include <vector>

namespace nvj {

struct MidiMessage {
    int status = 0;
    int data1 = 0;
    int data2 = 0;
    double time = 0.0;
    int source = 0;
};

inline bool isSystemMidi(const MidiMessage& message) {
    return message.status >= 0xF0;
}

enum class MidiKind { ControlChange, Note };

struct MidiEvent {
    bool valid = false;
    MidiKind kind = MidiKind::ControlChange;
    int channel = 1;
    int number = 0;
    float value = 0.0f;
};

enum class MidiMode { Auto = 0, Toggle, Hold, Value, Relative, Cycle };
constexpr int kMidiModeCount = 6;
enum class MidiEncoder { TwosComplement = 0, SignBit, Offset, Automatic };
constexpr int kMidiEncoderCount = 4;
enum class MidiCycleOrder { Next = 0, Previous, Random };
constexpr int kMidiCycleOrderCount = 3;
constexpr size_t kMaxMidiCycleOptions = 32;

struct MidiBinding {
    MidiKind kind = MidiKind::ControlChange;
    int channel = 0;
    int number = 0;
    std::string target;
    float low = 0.0f;
    float high = 1.0f;
    MidiMode mode = MidiMode::Auto;
    bool velocity = true;
    float fixed = 1.0f;
    float step = 0.02f;
    MidiEncoder encoder = MidiEncoder::TwosComplement;
    int colorOff = 0;
    int colorOn = 127;
    int colorEmpty = 0;
    int colorWaiting = -1;
    std::array<int, 4> lightChannels{};
    MidiCycleOrder cycleOrder = MidiCycleOrder::Next;
    std::vector<std::string> options;
    int page = 0;
    float curve = 1.0f;
};

constexpr float kMinMidiCurve = 0.2f;
constexpr float kMaxMidiCurve = 5.0f;
float centredMidiValue(float value);
float shapeMidiValue(float amount, float curve);
std::string midiNoteName(int note, bool middleCIsC4);
void setMidiMiddleC4(bool c4);
bool midiMiddleC4();

inline bool bindingOnPage(int bindingPage, int page) { return bindingPage <= 0 || page <= 0 || bindingPage == page; }

struct MidiPickup {
    bool seen = false;
    bool holding = false;
    float incoming = 0.0f;
    float written = 0.0f;
};

struct MidiState {
    std::map<size_t, float> raw;
    std::map<size_t, MidiPickup> pickup;
    std::map<size_t, bool> latched;
    std::map<size_t, int> cycle;
    unsigned long long random = 0x9E3779B97F4A7C15ull;
};

const char* midiModeName(MidiMode mode);
MidiMode midiModeFromName(const std::string& name);
const char* midiEncoderName(MidiEncoder encoder);
MidiEncoder midiEncoderFromName(const std::string& name);
int relativeSteps(int raw, MidiEncoder encoder = MidiEncoder::TwosComplement);

class MidiEncoderDetector {
public:
    enum class Result { Undecided, Absolute, Relative };

    void start();
    Result feed(int raw);
    MidiEncoder encoder() const;

private:
    int previous_ = -1;
    int count_ = 0;
    int repeats_ = 0;
    int direction_ = 0;
    bool wide_ = false;
    bool low_ = false;
    bool below_ = false;
    bool above_ = false;
    bool high_ = false;
};

MidiEvent decodeMidi(const MidiMessage& message);
std::string describeMidi(const MidiMessage& message);
const std::vector<std::string>& builtinControllerProfiles();
bool builtinControllerProfile(const std::string& name, std::vector<MidiBinding>& out);

struct MidiDeviceSetup {
    std::string enter;
    std::string leave;
    bool operator==(const MidiDeviceSetup&) const = default;
};

MidiDeviceSetup builtinControllerSetup(const std::string& name);

bool applyMidi(const std::vector<MidiBinding>& bindings, const MidiEvent& event, ControlRouter& router, MidiState* state = nullptr, int page = 0, bool pickup = false);

constexpr size_t kMaxProfileBytes = 256u * 1024u;
constexpr size_t kMaxProfileBindings = 1024;

std::string sanitizeProfileName(const std::string& name);
std::string profileToJson(const std::string& name, const std::vector<MidiBinding>& bindings, const MidiDeviceSetup& setup = {});
bool profileFromJson(const std::string& text, std::vector<MidiBinding>& bindings, std::string& error);

std::string bindingsToJson(const std::vector<MidiBinding>& bindings, const MidiDeviceSetup& setup = {});
MidiDeviceSetup deviceSetupFromJson(const std::string& text);
bool bindingsFromJson(const std::string& text, std::vector<MidiBinding>& bindings);

}
