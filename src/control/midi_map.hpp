#pragma once

#include "control/control_targets.hpp"

#include <map>
#include <string>
#include <vector>

namespace nvj {

struct MidiMessage {
    int status = 0;
    int data1 = 0;
    int data2 = 0;
    double time = 0.0;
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
    int colorOff = 0;
    int colorOn = 127;
    int colorEmpty = 0;
    MidiCycleOrder cycleOrder = MidiCycleOrder::Next;
    std::vector<std::string> options;
    int page = 0;
    float curve = 1.0f;
};

constexpr float kMinMidiCurve = 0.2f;
constexpr float kMaxMidiCurve = 5.0f;
float shapeMidiValue(float amount, float curve);
std::string midiNoteName(int note, bool middleCIsC4);
void setMidiMiddleC4(bool c4);
bool midiMiddleC4();

inline bool bindingOnPage(int bindingPage, int page) { return bindingPage <= 0 || page <= 0 || bindingPage == page; }

struct MidiState {
    std::map<size_t, float> raw;
    std::map<size_t, bool> latched;
    std::map<size_t, int> cycle;
    unsigned long long random = 0x9E3779B97F4A7C15ull;
};

const char* midiModeName(MidiMode mode);
MidiMode midiModeFromName(const std::string& name);
int relativeSteps(int raw);

MidiEvent decodeMidi(const MidiMessage& message);
std::string describeMidi(const MidiMessage& message);
const std::vector<std::string>& builtinControllerProfiles();
bool builtinControllerProfile(const std::string& name, std::vector<MidiBinding>& out);

bool applyMidi(const std::vector<MidiBinding>& bindings, const MidiEvent& event, ControlRouter& router, MidiState* state = nullptr, int page = 0);

constexpr size_t kMaxProfileBytes = 256u * 1024u;
constexpr size_t kMaxProfileBindings = 1024;

std::string sanitizeProfileName(const std::string& name);
std::string profileToJson(const std::string& name, const std::vector<MidiBinding>& bindings);
bool profileFromJson(const std::string& text, std::vector<MidiBinding>& bindings, std::string& error);

std::string bindingsToJson(const std::vector<MidiBinding>& bindings);
bool bindingsFromJson(const std::string& text, std::vector<MidiBinding>& bindings);

}
