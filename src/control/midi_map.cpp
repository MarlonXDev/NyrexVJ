#include "control/midi_map.hpp"

#include "control/midi_bytes.hpp"

#include <atomic>
#include <cmath>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>

namespace nvj {

MidiEvent decodeMidi(const MidiMessage& message) {
    MidiEvent event;
    const int type = message.status & 0xF0;
    event.channel = (message.status & 0x0F) + 1;
    event.number = message.data1 & 0x7F;
    if (type == 0xB0) {
        event.valid = true;
        event.kind = MidiKind::ControlChange;
        event.value = static_cast<float>(message.data2 & 0x7F) / 127.0f;
    } else if (type == 0x90) {
        event.valid = true;
        event.kind = MidiKind::Note;
        event.value = static_cast<float>(message.data2 & 0x7F) / 127.0f;
    } else if (type == 0x80) {
        event.valid = true;
        event.kind = MidiKind::Note;
        event.value = 0.0f;
    }
    return event;
}

namespace {

std::atomic<bool>& middleCIsC4() {
    static std::atomic<bool> value{false};
    return value;
}

}

void setMidiMiddleC4(bool c4) {
    middleCIsC4().store(c4);
}

bool midiMiddleC4() {
    return middleCIsC4().load();
}

std::string midiNoteName(int note, bool c4) {
    static const char* const names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    if (note < 0 || note > 127) {
        return "";
    }
    const int octave = note / 12 - (c4 ? 1 : 2);
    return std::string(names[note % 12]) + std::to_string(octave);
}

std::string describeMidi(const MidiMessage& message) {
    const MidiEvent event = decodeMidi(message);
    if (!event.valid) {
        return "";
    }
    const std::string kind = event.kind == MidiKind::ControlChange ? "CC" : "Note";
    const std::string name = event.kind == MidiKind::ControlChange ? std::string() : " (" + midiNoteName(event.number, midiMiddleC4()) + ")";
    return kind + " " + std::to_string(event.number) + name + "  ch " + std::to_string(event.channel) + "  " + std::to_string(message.data2 & 0x7F);
}

namespace {

const char* const kModeNames[kMidiModeCount] = {"auto", "toggle", "hold", "value", "relative", "cycle"};
const char* const kEncoderNames[kMidiEncoderCount] = {"twos", "sign", "offset", "auto"};
constexpr float kPickupReach = 0.03f;
constexpr float kPickupMoved = 0.015f;
constexpr int kEncoderSamples = 4;

bool pickedUp(MidiPickup& memory, float incoming, float current) {
    const bool moved = std::fabs(current - memory.written) > kPickupMoved;
    if (memory.holding && moved) {
        memory.holding = false;
        memory.seen = false;
    }
    if (!memory.holding) {
        const bool near = std::fabs(incoming - current) <= kPickupReach;
        const bool crossed = memory.seen && (memory.incoming - current) * (incoming - current) <= 0.0f;
        memory.holding = near || crossed;
    }
    memory.seen = true;
    memory.incoming = incoming;
    return memory.holding;
}

const char* const kOrderNames[kMidiCycleOrderCount] = {"next", "previous", "random"};

}

const char* midiModeName(MidiMode mode) {
    const int index = static_cast<int>(mode);
    return index >= 0 && index < kMidiModeCount ? kModeNames[index] : kModeNames[0];
}

MidiMode midiModeFromName(const std::string& name) {
    for (int i = 0; i < kMidiModeCount; ++i) {
        if (name == kModeNames[i]) {
            return static_cast<MidiMode>(i);
        }
    }
    return MidiMode::Auto;
}

const char* midiEncoderName(MidiEncoder encoder) {
    const int index = static_cast<int>(encoder);
    return kEncoderNames[index >= 0 && index < kMidiEncoderCount ? index : 0];
}

MidiEncoder midiEncoderFromName(const std::string& name) {
    for (int i = 0; i < kMidiEncoderCount; ++i) {
        if (name == kEncoderNames[i]) {
            return static_cast<MidiEncoder>(i);
        }
    }
    return MidiEncoder::TwosComplement;
}

int relativeSteps(int raw, MidiEncoder encoder) {
    if (raw < 0 || raw > 127) {
        return 0;
    }
    switch (encoder) {
    case MidiEncoder::Offset:
        return raw - 64;
    case MidiEncoder::SignBit:
        return raw < 64 ? raw : 64 - raw;
    case MidiEncoder::Automatic:
        if (raw > 64 && raw < 96) {
            return 64 - raw;
        }
        break;
    case MidiEncoder::TwosComplement:
        break;
    }
    if (raw == 64) {
        return 0;
    }
    return raw < 64 ? raw : raw - 128;
}

void MidiEncoderDetector::start() {
    *this = MidiEncoderDetector{};
}

MidiEncoderDetector::Result MidiEncoderDetector::feed(int raw) {
    ++count_;
    if (previous_ >= 0) {
        const int direction = raw > previous_ ? 1 : (raw < previous_ ? -1 : 0);
        repeats_ += direction == 0 || direction * direction_ < 0 ? 1 : 0;
        direction_ = direction != 0 ? direction : direction_;
    }
    previous_ = raw;
    low_ = low_ || (raw >= 1 && raw <= 16);
    below_ = below_ || (raw >= 48 && raw <= 63);
    above_ = above_ || (raw >= 65 && raw <= 80);
    high_ = high_ || raw >= 112;
    wide_ = wide_ || raw == 0 || (raw > 16 && raw < 48) || (raw > 80 && raw < 112);
    if (wide_) {
        return Result::Absolute;
    }
    if (count_ >= 3 && repeats_ >= 2) {
        return Result::Relative;
    }
    if ((low_ && (above_ || high_)) || (below_ && above_ && repeats_ > 0)) {
        return Result::Relative;
    }
    return (count_ >= kEncoderSamples && repeats_ == 0) || count_ >= kEncoderSamples * 4 ? Result::Absolute : Result::Undecided;
}

MidiEncoder MidiEncoderDetector::encoder() const {
    if (low_ && above_) {
        return MidiEncoder::SignBit;
    }
    if (high_) {
        return MidiEncoder::TwosComplement;
    }
    if (below_ || above_) {
        return MidiEncoder::Offset;
    }
    return MidiEncoder::Automatic;
}

float centredMidiValue(float value) {
    const float raw = value * 127.0f;
    return raw <= 64.0f ? raw / 128.0f : 0.5f + (raw - 64.0f) / 126.0f;
}

float shapeMidiValue(float amount, float curve) {
    amount = std::clamp(amount, 0.0f, 1.0f);
    if (!(curve > 0.0f) || std::fabs(curve - 1.0f) < 1e-4f) {
        return amount;
    }
    return std::pow(amount, std::clamp(curve, kMinMidiCurve, kMaxMidiCurve));
}

bool applyMidi(const std::vector<MidiBinding>& bindings, const MidiEvent& event, ControlRouter& router, MidiState* state, int page, bool pickup) {
    if (!event.valid) {
        return false;
    }
    MidiState scratch;
    MidiState& memory = state != nullptr ? *state : scratch;
    bool matched = false;
    for (size_t b = 0; b < bindings.size(); ++b) {
        const MidiBinding& binding = bindings[b];
        if (binding.kind != event.kind || binding.number != event.number || !bindingOnPage(binding.page, page)) {
            continue;
        }
        if (binding.channel != 0 && binding.channel != event.channel) {
            continue;
        }
        const int target = controlTargetIndex(binding.target);
        if (target < 0 && binding.mode != MidiMode::Cycle) {
            continue;
        }
        const float before = memory.raw.count(b) != 0 ? memory.raw[b] : 0.0f;
        memory.raw[b] = event.value;
        const bool pressed = event.value >= 0.5f || (event.kind == MidiKind::Note && event.value > 0.0f);
        const bool wasPressed = before >= 0.5f || (event.kind == MidiKind::Note && before > 0.0f);
        const bool rising = pressed && !wasPressed;
        const float low = binding.low;
        const float high = binding.high;
        matched = true;
        if (target >= 0 && binding.mode != MidiMode::Cycle && binding.mode != MidiMode::Relative && controlNeedsHold(controlTargets()[static_cast<size_t>(target)])) {
            if (pressed != wasPressed) {
                router.set(target, pressed ? 1.0f : 0.0f, false);
            }
            continue;
        }
        switch (binding.mode) {
        case MidiMode::Auto: {
            const bool continuous = controlTargets()[static_cast<size_t>(target)].kind == ControlKind::Continuous;
            const bool plainKey = event.kind == MidiKind::Note && (!binding.velocity || !continuous);
            const float knob = event.kind == MidiKind::ControlChange && router.centred(target) ? centredMidiValue(event.value) : event.value;
            const float amount = plainKey ? (event.value > 0.0f ? 1.0f : 0.0f) : shapeMidiValue(knob, binding.curve);
            const float value = low + (high - low) * amount;
            if (pickup && continuous && event.kind == MidiKind::ControlChange) {
                MidiPickup& catching = memory.pickup[b];
                if (!pickedUp(catching, value, router.value(target))) {
                    break;
                }
                router.set(target, value, true);
                catching.written = router.value(target);
                break;
            }
            router.set(target, value, true);
            break;
        }
        case MidiMode::Toggle:
            if (rising) {
                const ControlKind kind = controlTargets()[static_cast<size_t>(target)].kind;
                if (kind == ControlKind::Toggle) {
                    router.toggle(target);
                } else if (kind == ControlKind::Trigger) {
                    router.set(target, 1.0f, false);
                } else {
                    bool& on = memory.latched[b];
                    on = !on;
                    router.set(target, on ? high : low, false);
                }
            }
            break;
        case MidiMode::Hold:
            if (pressed != wasPressed) {
                router.set(target, pressed ? high : low, false);
            }
            break;
        case MidiMode::Value:
            if (rising) {
                router.set(target, binding.fixed, false);
            }
            break;
        case MidiMode::Relative: {
            const int steps = relativeSteps(static_cast<int>(std::lround(event.value * 127.0f)), binding.encoder);
            if (steps != 0) {
                const float from = std::min(low, high);
                const float to = std::max(low, high);
                const float next = std::clamp(router.value(target) + static_cast<float>(steps) * binding.step, from, to);
                router.set(target, next, false);
            }
            break;
        }
        case MidiMode::Cycle: {
            if (!rising) {
                break;
            }
            std::vector<int> usable;
            for (const std::string& option : binding.options) {
                const int index = controlTargetIndex(option);
                if (index >= 0) {
                    usable.push_back(index);
                }
            }
            if (usable.empty()) {
                break;
            }
            const int count = static_cast<int>(usable.size());
            int& position = memory.cycle[b];
            if (binding.cycleOrder == MidiCycleOrder::Previous) {
                position = (position - 1 + count) % count;
            } else if (binding.cycleOrder == MidiCycleOrder::Random) {
                memory.random = memory.random * 6364136223846793005ull + 1442695040888963407ull;
                position = static_cast<int>((memory.random >> 33) % static_cast<unsigned long long>(count));
            } else {
                position = (position + 1) % count;
            }
            const int chosen = usable[static_cast<size_t>(std::clamp(position, 0, count - 1))];
            router.set(chosen, std::max(high, 0.5f), false);
            break;
        }
        }
    }
    return matched;
}

namespace {

bool velocityMatters(const MidiBinding& binding) {
    const int target = controlTargetIndex(binding.target);
    return binding.kind == MidiKind::Note && target >= 0 && controlTargets()[static_cast<size_t>(target)].kind == ControlKind::Continuous;
}

}

std::string bindingsToJson(const std::vector<MidiBinding>& bindings, const MidiDeviceSetup& setup) {
    nlohmann::json doc;
    doc["version"] = 1;
    if (!setup.enter.empty()) {
        doc["deviceStart"] = setup.enter;
    }
    if (!setup.leave.empty()) {
        doc["deviceEnd"] = setup.leave;
    }
    nlohmann::json list = nlohmann::json::array();
    for (const MidiBinding& binding : bindings) {
        nlohmann::json entry;
        entry["type"] = binding.kind == MidiKind::ControlChange ? "cc" : "note";
        entry["channel"] = binding.channel;
        entry["number"] = binding.number;
        entry["target"] = binding.target;
        entry["low"] = binding.low;
        entry["high"] = binding.high;
        if (binding.mode != MidiMode::Auto) {
            entry["mode"] = midiModeName(binding.mode);
        }
        if (velocityMatters(binding) || !binding.velocity) {
            entry["velocity"] = binding.velocity;
        }
        if (binding.mode == MidiMode::Value) {
            entry["fixed"] = binding.fixed;
        }
        if (binding.mode == MidiMode::Relative) {
            entry["step"] = binding.step;
            if (binding.encoder != MidiEncoder::TwosComplement) {
                entry["encoder"] = midiEncoderName(binding.encoder);
            }
        }
        if (binding.colorOff != 0 || binding.colorOn != 127 || binding.colorEmpty != 0) {
            entry["colors"] = {binding.colorEmpty, binding.colorOff, binding.colorOn};
        }
        if (binding.colorWaiting >= 0) {
            entry["colorWaiting"] = binding.colorWaiting;
        }
        if (binding.lightChannels != std::array<int, 4>{}) {
            entry["lightChannels"] = binding.lightChannels;
        }
        if (binding.mode == MidiMode::Cycle) {
            entry["order"] = kOrderNames[static_cast<int>(binding.cycleOrder)];
            entry["options"] = binding.options;
        }
        if (binding.page > 0) {
            entry["page"] = binding.page;
        }
        if (std::fabs(binding.curve - 1.0f) > 1e-4f) {
            entry["curve"] = binding.curve;
        }
        list.push_back(entry);
    }
    doc["bindings"] = list;
    return doc.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
}

bool bindingsFromJson(const std::string& text, std::vector<MidiBinding>& bindings) {
    nlohmann::json doc = nlohmann::json::parse(text, nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) {
        return false;
    }
    const auto fileVersion = doc.find("version");
    if (fileVersion != doc.end() && fileVersion->is_number_integer() && fileVersion->get<long long>() > 1) {
        return false;
    }
    auto list = doc.find("bindings");
    if (list == doc.end() || !list->is_array()) {
        return false;
    }
    std::vector<MidiBinding> result;
    for (const auto& entry : *list) {
        if (!entry.is_object()) {
            continue;
        }
        auto type = entry.find("type");
        auto channel = entry.find("channel");
        auto number = entry.find("number");
        auto target = entry.find("target");
        if (type == entry.end() || !type->is_string() || channel == entry.end() || !channel->is_number_integer() || number == entry.end() || !number->is_number_integer() || target == entry.end() || !target->is_string()) {
            continue;
        }
        MidiBinding binding;
        const std::string kind = type->get<std::string>();
        if (kind == "cc") {
            binding.kind = MidiKind::ControlChange;
        } else if (kind == "note") {
            binding.kind = MidiKind::Note;
        } else {
            continue;
        }
        binding.channel = channel->get<int>();
        binding.number = number->get<int>();
        binding.target = target->get<std::string>();
        const auto modeField = entry.find("mode");
        if (modeField != entry.end() && modeField->is_string()) {
            binding.mode = midiModeFromName(modeField->get<std::string>());
        }
        if (binding.mode == MidiMode::Cycle) {
            const auto options = entry.find("options");
            if (options != entry.end() && options->is_array()) {
                for (const auto& option : *options) {
                    if (option.is_string() && controlTargetIndex(option.get<std::string>()) >= 0 && binding.options.size() < kMaxMidiCycleOptions) {
                        binding.options.push_back(option.get<std::string>());
                    }
                }
            }
            const auto order = entry.find("order");
            if (order != entry.end() && order->is_string()) {
                for (int i = 0; i < kMidiCycleOrderCount; ++i) {
                    if (order->get<std::string>() == kOrderNames[i]) {
                        binding.cycleOrder = static_cast<MidiCycleOrder>(i);
                    }
                }
            }
        }
        const bool targetOk = controlTargetIndex(binding.target) >= 0 || (binding.mode == MidiMode::Cycle && binding.target.empty());
        if (binding.channel < 0 || binding.channel > 16 || binding.number < 0 || binding.number > 127 || !targetOk) {
            continue;
        }
        const auto velocity = entry.find("velocity");
        binding.velocity = velocity != entry.end() && velocity->is_boolean() ? velocity->get<bool>() : !velocityMatters(binding);
        const auto page = entry.find("page");
        if (page != entry.end() && page->is_number_integer()) {
            binding.page = std::clamp(page->get<int>(), 0, kControlPages);
        }
        const auto curve = entry.find("curve");
        if (curve != entry.end() && curve->is_number() && std::isfinite(curve->get<float>())) {
            binding.curve = std::clamp(curve->get<float>(), kMinMidiCurve, kMaxMidiCurve);
        }
        const auto fixed = entry.find("fixed");
        if (fixed != entry.end() && fixed->is_number()) {
            binding.fixed = std::clamp(fixed->get<float>(), 0.0f, 1.0f);
        }
        const auto step = entry.find("step");
        if (step != entry.end() && step->is_number()) {
            binding.step = std::clamp(step->get<float>(), 0.001f, 0.25f);
        }
        const auto encoder = entry.find("encoder");
        if (encoder != entry.end() && encoder->is_string()) {
            binding.encoder = midiEncoderFromName(encoder->get<std::string>());
        }
        const auto waiting = entry.find("colorWaiting");
        if (waiting != entry.end() && waiting->is_number_integer()) {
            binding.colorWaiting = std::clamp(waiting->get<int>(), -1, 127);
        }
        const auto channels = entry.find("lightChannels");
        if (channels != entry.end() && channels->is_array() && channels->size() == binding.lightChannels.size()) {
            for (size_t c = 0; c < binding.lightChannels.size(); ++c) {
                if ((*channels)[c].is_number_integer()) {
                    binding.lightChannels[c] = std::clamp((*channels)[c].get<int>(), 0, 16);
                }
            }
        }
        const auto colors = entry.find("colors");
        if (colors != entry.end() && colors->is_array() && colors->size() == 3) {
            int* fields[3] = {&binding.colorEmpty, &binding.colorOff, &binding.colorOn};
            for (size_t c = 0; c < 3; ++c) {
                if ((*colors)[c].is_number_integer()) {
                    *fields[c] = std::clamp((*colors)[c].get<int>(), 0, 127);
                }
            }
        }
        auto low = entry.find("low");
        auto high = entry.find("high");
        if (low != entry.end() && low->is_number()) {
            binding.low = std::clamp(low->get<float>(), 0.0f, 1.0f);
        }
        if (high != entry.end() && high->is_number()) {
            binding.high = std::clamp(high->get<float>(), 0.0f, 1.0f);
        }
        result.push_back(binding);
    }
    bindings = result;
    return true;
}

MidiDeviceSetup deviceSetupFromJson(const std::string& text) {
    MidiDeviceSetup setup;
    const nlohmann::json doc = nlohmann::json::parse(text, nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) {
        return setup;
    }
    const auto read = [&doc](const char* key, std::string& out) {
        const auto it = doc.find(key);
        if (it != doc.end() && it->is_string() && !midiBytesFromHex(it->get<std::string>()).empty()) {
            out = it->get<std::string>();
        }
    };
    read("deviceStart", setup.enter);
    read("deviceEnd", setup.leave);
    return setup;
}

std::string sanitizeProfileName(const std::string& name) {
    std::string out;
    for (char c : name) {
        const unsigned char u = static_cast<unsigned char>(c);
        const bool allowed = (u >= '0' && u <= '9') || (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || u >= 0x80 || c == '_' || c == '-' || c == '.' || c == ' ';
        if (allowed) {
            out.push_back(c);
        }
    }
    size_t begin = 0;
    while (begin < out.size() && (out[begin] == ' ' || out[begin] == '.')) {
        ++begin;
    }
    size_t end = out.size();
    while (end > begin && (out[end - 1] == ' ' || out[end - 1] == '.')) {
        --end;
    }
    out = out.substr(begin, end - begin);
    if (out.size() > 48) {
        size_t cut = 48;
        while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xC0) == 0x80) {
            --cut;
        }
        out.resize(cut);
    }
    std::string upper = out;
    for (char& c : upper) {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    const size_t dot = upper.find('.');
    const std::string stem = dot == std::string::npos ? upper : upper.substr(0, dot);
    static const char* const reserved[] = {"CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"};
    for (const char* word : reserved) {
        if (stem == word) {
            return std::string();
        }
    }
    return out;
}

std::string profileToJson(const std::string& name, const std::vector<MidiBinding>& bindings, const MidiDeviceSetup& setup) {
    nlohmann::json doc = nlohmann::json::parse(bindingsToJson(bindings, setup));
    doc["format"] = "nyrexvj-midi-profile";
    doc["name"] = name;
    return doc.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
}

bool profileFromJson(const std::string& text, std::vector<MidiBinding>& bindings, std::string& error) {
    if (text.size() > kMaxProfileBytes) {
        error = "The profile file is too large";
        return false;
    }
    const nlohmann::json doc = nlohmann::json::parse(text, nullptr, false);
    const auto format = doc.is_object() ? doc.find("format") : doc.end();
    if (!doc.is_object() || format == doc.end() || !format->is_string() || format->get<std::string>() != "nyrexvj-midi-profile") {
        error = "This is not a controller profile";
        return false;
    }
    const auto version = doc.find("version");
    if (version == doc.end() || !version->is_number_integer() || version->get<long long>() < 1) {
        error = "The profile has no valid version";
        return false;
    }
    if (version->get<long long>() > 1) {
        error = "The profile was written by a newer version of NyrexVJ";
        return false;
    }
    std::vector<MidiBinding> parsed;
    if (!bindingsFromJson(text, parsed)) {
        error = "The profile has no list of mappings";
        return false;
    }
    if (parsed.size() > kMaxProfileBindings) {
        error = "The profile has too many mappings";
        return false;
    }
    bindings = parsed;
    return true;
}


namespace {

MidiBinding bindingFor(MidiKind kind, int channel, int number, const std::string& target, MidiMode mode = MidiMode::Auto) {
    MidiBinding binding;
    binding.kind = kind;
    binding.channel = channel;
    binding.number = number;
    binding.target = target;
    binding.mode = mode;
    return binding;
}

std::string num(int value) {
    return std::to_string(value);
}

}

const std::vector<std::string>& builtinControllerProfiles() {
    static const std::vector<std::string> names = {"Akai APC mini", "Akai APC mini mk2", "Akai APC40 mk2", "Korg nanoKONTROL2", "Novation Launchpad X", "Novation Launchpad Mini mk3"};
    return names;
}

MidiDeviceSetup builtinControllerSetup(const std::string& name) {
    if (name == "Novation Launchpad X") {
        return {"F0 00 20 29 02 0C 0E 01 F7", "F0 00 20 29 02 0C 0E 00 F7"};
    }
    if (name == "Novation Launchpad Mini mk3") {
        return {"F0 00 20 29 02 0D 0E 01 F7", "F0 00 20 29 02 0D 0E 00 F7"};
    }
    return {};
}

bool builtinControllerProfile(const std::string& name, std::vector<MidiBinding>& out) {
    out.clear();
    if (name == "Akai APC mini") {
        for (int row = 0; row < 8; ++row) {
            for (int column = 0; column < 8; ++column) {
                MidiBinding clip = bindingFor(MidiKind::Note, 1, row * 8 + column, "layer/" + num(row + 1) + "/clip/" + num(column + 1));
                clip.colorOff = 1;
                clip.colorOn = 5;
                clip.colorEmpty = 0;
                out.push_back(clip);
            }
        }
        for (int fader = 0; fader < 8; ++fader) {
            out.push_back(bindingFor(MidiKind::ControlChange, 1, 48 + fader, "layer/" + num(fader + 1) + "/opacity"));
            out.push_back(bindingFor(MidiKind::Note, 1, 64 + fader, "layer/" + num(fader + 1) + "/clear"));
            out.push_back(bindingFor(MidiKind::Note, 1, 82 + fader, "column/" + num(fader + 1)));
        }
        out.push_back(bindingFor(MidiKind::ControlChange, 1, 56, "master/level"));
        return true;
    }
    if (name == "Akai APC mini mk2") {
        for (int row = 0; row < 8; ++row) {
            for (int column = 0; column < 8; ++column) {
                MidiBinding clip = bindingFor(MidiKind::Note, 1, row * 8 + column, "layer/" + num(row + 1) + "/clip/" + num(column + 1));
                clip.colorEmpty = 0;
                clip.colorOff = 41;
                clip.colorOn = 87;
                clip.colorWaiting = 87;
                clip.lightChannels = {7, 2, 7, 14};
                out.push_back(clip);
            }
        }
        for (int fader = 0; fader < 8; ++fader) {
            out.push_back(bindingFor(MidiKind::ControlChange, 1, 48 + fader, "layer/" + num(fader + 1) + "/opacity"));
            MidiBinding clear = bindingFor(MidiKind::Note, 1, 100 + fader, "layer/" + num(fader + 1) + "/clear");
            clear.colorOn = 1;
            out.push_back(clear);
            MidiBinding column = bindingFor(MidiKind::Note, 1, 112 + fader, "column/" + num(fader + 1));
            column.colorOn = 1;
            out.push_back(column);
        }
        out.push_back(bindingFor(MidiKind::ControlChange, 1, 56, "master/level"));
        return true;
    }
    if (name == "Novation Launchpad X" || name == "Novation Launchpad Mini mk3") {
        for (int row = 0; row < 8; ++row) {
            for (int column = 0; column < 8; ++column) {
                MidiBinding clip = bindingFor(MidiKind::Note, 1, (row + 1) * 10 + column + 1, "layer/" + num(row + 1) + "/clip/" + num(column + 1));
                clip.colorEmpty = 0;
                clip.colorOff = 43;
                clip.colorOn = 21;
                clip.colorWaiting = 21;
                clip.lightChannels = {1, 1, 1, 2};
                out.push_back(clip);
            }
            MidiBinding clear = bindingFor(MidiKind::ControlChange, 1, (row + 1) * 10 + 9, "layer/" + num(row + 1) + "/clear");
            clear.colorOff = 7;
            clear.colorOn = 5;
            out.push_back(clear);
        }
        for (int column = 0; column < 8; ++column) {
            MidiBinding start = bindingFor(MidiKind::ControlChange, 1, 91 + column, "column/" + num(column + 1));
            start.colorOff = 1;
            start.colorOn = 21;
            out.push_back(start);
        }
        return true;
    }
    if (name == "Akai APC40 mk2") {
        for (int row = 0; row < 5; ++row) {
            for (int column = 0; column < 8; ++column) {
                MidiBinding clip = bindingFor(MidiKind::Note, 1, row * 8 + column, "layer/" + num(row + 1) + "/clip/" + num(column + 1));
                clip.colorOff = 1;
                clip.colorOn = 21;
                clip.colorEmpty = 0;
                out.push_back(clip);
            }
        }
        for (int track = 0; track < 8; ++track) {
            const std::string layer = "layer/" + num(track + 1) + "/";
            out.push_back(bindingFor(MidiKind::ControlChange, track + 1, 7, layer + "opacity"));
            out.push_back(bindingFor(MidiKind::Note, track + 1, 50, layer + "bypass", MidiMode::Toggle));
            out.push_back(bindingFor(MidiKind::Note, track + 1, 49, layer + "solo", MidiMode::Toggle));
            out.push_back(bindingFor(MidiKind::Note, track + 1, 52, layer + "clear"));
            out.push_back(bindingFor(MidiKind::ControlChange, 1, 48 + track, layer + "speed"));
            out.push_back(bindingFor(MidiKind::ControlChange, 1, 16 + track, "macro/" + num(track + 1)));
        }
        for (int scene = 0; scene < 5; ++scene) {
            out.push_back(bindingFor(MidiKind::Note, 1, 82 + scene, "column/" + num(scene + 1)));
        }
        out.push_back(bindingFor(MidiKind::ControlChange, 1, 14, "master/level"));
        out.push_back(bindingFor(MidiKind::ControlChange, 1, 15, "mixer/crossfader"));
        out.push_back(bindingFor(MidiKind::Note, 1, 81, "master/stop"));
        out.push_back(bindingFor(MidiKind::Note, 1, 99, "master/tap"));
        out.push_back(bindingFor(MidiKind::Note, 1, 97, "deck/previous"));
        out.push_back(bindingFor(MidiKind::Note, 1, 96, "deck/next"));
        return true;
    }
    if (name == "Korg nanoKONTROL2") {
        for (int strip = 0; strip < 8; ++strip) {
            const std::string layer = "layer/" + num(strip + 1) + "/";
            out.push_back(bindingFor(MidiKind::ControlChange, 1, strip, layer + "opacity"));
            out.push_back(bindingFor(MidiKind::ControlChange, 1, 16 + strip, layer + "speed"));
            out.push_back(bindingFor(MidiKind::ControlChange, 1, 32 + strip, layer + "solo", MidiMode::Toggle));
            out.push_back(bindingFor(MidiKind::ControlChange, 1, 48 + strip, layer + "bypass", MidiMode::Toggle));
            out.push_back(bindingFor(MidiKind::ControlChange, 1, 64 + strip, layer + "clear"));
        }
        out.push_back(bindingFor(MidiKind::ControlChange, 1, 41, "master/tap"));
        out.push_back(bindingFor(MidiKind::ControlChange, 1, 42, "master/stop"));
        out.push_back(bindingFor(MidiKind::ControlChange, 1, 46, "master/resync"));
        out.push_back(bindingFor(MidiKind::ControlChange, 1, 58, "deck/previous"));
        out.push_back(bindingFor(MidiKind::ControlChange, 1, 59, "deck/next"));
        out.push_back(bindingFor(MidiKind::ControlChange, 1, 61, "selected/previous"));
        out.push_back(bindingFor(MidiKind::ControlChange, 1, 62, "selected/next"));
        out.push_back(bindingFor(MidiKind::ControlChange, 1, 43, "mixer/to-a"));
        out.push_back(bindingFor(MidiKind::ControlChange, 1, 44, "mixer/to-b"));
        return true;
    }
    return false;
}

}
