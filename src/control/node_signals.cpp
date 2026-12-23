#include "control/node_signals.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

float NodeSignals::since(double at) const {
    return at < 0.0 ? kSignalNever : static_cast<float>(std::clamp(now_ - at, 0.0, static_cast<double>(kSignalNever)));
}

void NodeSignals::press(size_t channel, size_t note, float velocity) {
    for (const size_t slot : {size_t{0}, channel}) {
        Note& entry = notes_[slot][note];
        if (!entry.held) {
            ++heldCount_[slot];
        }
        entry.held = true;
        entry.velocity = velocity;
        entry.at = now_;
        ++entry.presses;
        last_[slot] = LastNote{static_cast<int>(note), velocity, now_};
    }
    lastPressed_.number = static_cast<int>(note);
    lastPressed_.channel = static_cast<int>(channel);
    ++lastPressed_.count;
}

void NodeSignals::release(size_t channel, size_t note) {
    Note& own = notes_[channel][note];
    if (!own.held) {
        return;
    }
    own.held = false;
    --heldCount_[channel];
    bool elsewhere = false;
    for (size_t c = 1; c < kChannels; ++c) {
        elsewhere = elsewhere || notes_[c][note].held;
    }
    if (!elsewhere && notes_[0][note].held) {
        notes_[0][note].held = false;
        --heldCount_[0];
    }
}

void NodeSignals::midi(const MidiMessage& message) {
    if (message.status < 0x80 || message.status >= 0xF0) {
        return;
    }
    const size_t channel = static_cast<size_t>(message.status & 0x0F) + 1;
    const size_t number = static_cast<size_t>(message.data1 & 0x7F);
    const int data = message.data2 & 0x7F;
    switch (message.status & 0xF0) {
    case 0x90:
        if (data > 0) {
            press(channel, number, static_cast<float>(data) / 127.0f);
        } else {
            release(channel, number);
        }
        break;
    case 0x80:
        release(channel, number);
        break;
    case 0xB0:
        if (number == 120 || number == 123) {
            for (size_t n = 0; n < 128; ++n) {
                release(channel, n);
            }
        }
        for (const size_t slot : {size_t{0}, channel}) {
            controllers_[slot][number] = static_cast<float>(data) / 127.0f;
        }
        lastController_.number = static_cast<int>(number);
        lastController_.channel = static_cast<int>(channel);
        ++lastController_.count;
        break;
    case 0xE0: {
        const int raw = (data << 7) | static_cast<int>(number);
        const float bend = std::clamp(static_cast<float>(raw - 8192) / (raw >= 8192 ? 8191.0f : 8192.0f), -1.0f, 1.0f);
        bend_[0] = bend;
        bend_[channel] = bend;
        break;
    }
    default:
        break;
    }
}

NodeSignals::Address* NodeSignals::roomFor(const std::string& address) {
    const auto found = addresses_.find(address);
    if (found != addresses_.end()) {
        return &found->second;
    }
    if (addresses_.size() >= kMaxSignalAddresses) {
        constexpr double kStillWanted = 5.0;
        auto oldest = addresses_.end();
        for (auto it = addresses_.begin(); it != addresses_.end(); ++it) {
            if (now_ - it->second.wantedAt > kStillWanted && (oldest == addresses_.end() || it->second.at < oldest->second.at)) {
                oldest = it;
            }
        }
        if (oldest == addresses_.end()) {
            return nullptr;
        }
        addresses_.erase(oldest);
    }
    return &addresses_[address];
}

void NodeSignals::osc(const OscMessage& message) {
    if (message.address.empty() || message.address.size() > 128) {
        return;
    }
    Address* entry = roomFor(message.address);
    if (entry == nullptr) {
        return;
    }
    size_t count = 0;
    for (const OscArgument& argument : message.arguments) {
        if (count >= kMaxSignalArguments) {
            break;
        }
        float value = argument.number;
        if (argument.type == OscArgument::Type::True) {
            value = 1.0f;
        } else if (argument.type == OscArgument::Type::False || argument.type == OscArgument::Type::Nil) {
            value = 0.0f;
        } else if (argument.type == OscArgument::Type::Text || argument.type == OscArgument::Type::Color) {
            value = argument.type == OscArgument::Type::Color ? argument.rgba[0] : entry->values[count];
        }
        entry->values[count] = std::isfinite(value) ? value : 0.0f;
        ++count;
    }
    if (message.arguments.empty()) {
        entry->values[0] = 1.0f;
        count = 1;
    }
    entry->count = count;
    entry->at = now_;
    ++entry->messages;
}

NodeSignalValue NodeSignals::nodeSignal(const NodeSignal& signal) {
    const size_t channel = static_cast<size_t>(std::clamp(signal.channel, 0, static_cast<int>(kChannels) - 1));
    const size_t number = static_cast<size_t>(std::clamp(signal.number, 0, 127));
    switch (signal.kind) {
    case NodeSignalKind::MidiController:
        return {controllers_[channel][number], 0.0f, 0.0f, 0.0f};
    case NodeSignalKind::MidiNote: {
        const Note& note = notes_[channel][number];
        return {note.held ? 1.0f : 0.0f, note.velocity, since(note.at), static_cast<float>(note.presses % 1000000ull)};
    }
    case NodeSignalKind::MidiLastNote: {
        const LastNote& last = last_[channel];
        return {static_cast<float>(std::max(last.note, 0)), last.velocity, heldCount_[channel] > 0 ? 1.0f : 0.0f, since(last.at)};
    }
    case NodeSignalKind::MidiBend:
        return {bend_[channel], 0.0f, 0.0f, 0.0f};
    case NodeSignalKind::OscSlot: {
        const auto found = addresses_.find("/nyrex/node/" + std::to_string(std::clamp(signal.number, 1, 16)));
        if (found == addresses_.end()) {
            return {};
        }
        found->second.wantedAt = now_;
        return {std::clamp(found->second.values[0], 0.0f, 1.0f), 1.0f, since(found->second.at), 0.0f};
    }
    case NodeSignalKind::OscAddress: {
        const auto found = addresses_.find(signal.name);
        const size_t argument = static_cast<size_t>(std::clamp(signal.number - 1, 0, static_cast<int>(kMaxSignalArguments) - 1));
        if (found == addresses_.end() || argument >= found->second.count) {
            return {0.0f, 0.0f, kSignalNever, 0.0f};
        }
        found->second.wantedAt = now_;
        return {found->second.values[argument], 1.0f, since(found->second.at), static_cast<float>(found->second.messages % 1000000ull)};
    }
    default:
        return {};
    }
}

std::vector<std::pair<std::string, NodeSignals::Address>> NodeSignals::addresses() const {
    std::vector<std::pair<std::string, Address>> list(addresses_.begin(), addresses_.end());
    std::sort(list.begin(), list.end(), [](const auto& a, const auto& b) { return a.second.at != b.second.at ? a.second.at > b.second.at : a.first < b.first; });
    return list;
}

}
