#include "control/midi_bytes.hpp"

#include <algorithm>

namespace nvj {

int midiDataLength(int status) {
    if (status < 0x80) {
        return -1;
    }
    if (status < 0xF0) {
        const int kind = status & 0xF0;
        return kind == 0xC0 || kind == 0xD0 ? 1 : 2;
    }
    switch (status) {
    case 0xF1:
    case 0xF3:
        return 1;
    case 0xF2:
        return 2;
    default:
        return 0;
    }
}

std::vector<std::uint8_t> midiMessageBytes(const MidiMessage& message) {
    const int status = message.status & 0xFF;
    const int length = midiDataLength(status);
    if (length < 0 || status == 0xF0 || status == 0xF7) {
        return {};
    }
    std::vector<std::uint8_t> bytes;
    bytes.push_back(static_cast<std::uint8_t>(status));
    if (length >= 1) {
        bytes.push_back(static_cast<std::uint8_t>(message.data1 & 0x7F));
    }
    if (length >= 2) {
        bytes.push_back(static_cast<std::uint8_t>(message.data2 & 0x7F));
    }
    return bytes;
}

std::vector<std::uint8_t> midiBytesFromHex(const std::string& text) {
    std::vector<std::uint8_t> bytes;
    int digits = 0;
    int value = 0;
    for (size_t i = 0; i <= text.size(); ++i) {
        const char c = i < text.size() ? text[i] : ' ';
        int digit = -1;
        if (c >= '0' && c <= '9') {
            digit = c - '0';
        } else if (c >= 'a' && c <= 'f') {
            digit = c - 'a' + 10;
        } else if (c >= 'A' && c <= 'F') {
            digit = c - 'A' + 10;
        } else if (c != ' ') {
            return {};
        }
        if (digit >= 0) {
            value = value * 16 + digit;
            ++digits;
        }
        if (digits == 2 || (digits > 0 && digit < 0)) {
            bytes.push_back(static_cast<std::uint8_t>(value));
            digits = 0;
            value = 0;
        }
    }
    if (bytes.size() < 3 || bytes.size() > 128 || bytes.front() != 0xF0 || bytes.back() != 0xF7) {
        return {};
    }
    return std::all_of(bytes.begin() + 1, bytes.end() - 1, [](std::uint8_t byte) { return byte < 0x80; }) ? bytes : std::vector<std::uint8_t>{};
}

std::vector<std::string> uniqueMidiNames(const std::vector<std::string>& names) {
    std::vector<std::string> unique;
    for (const std::string& name : names) {
        std::string candidate = name.empty() ? std::string("MIDI") : name;
        const std::string base = candidate;
        for (int copy = 2; std::find(unique.begin(), unique.end(), candidate) != unique.end(); ++copy) {
            candidate = base + " (" + std::to_string(copy) + ")";
        }
        unique.push_back(candidate);
    }
    return unique;
}

void MidiByteParser::reset() {
    running_ = 0;
    expected_ = 0;
    have_ = 0;
    data_[0] = 0;
    data_[1] = 0;
    sysex_ = false;
}

void MidiByteParser::feed(const std::uint8_t* bytes, size_t size, double time, std::vector<MidiMessage>& out) {
    for (size_t i = 0; i < size; ++i) {
        const int byte = bytes[i];
        if (byte >= 0xF8) {
            MidiMessage message;
            message.status = byte;
            message.time = time;
            out.push_back(message);
            continue;
        }
        if (byte == 0xF0) {
            sysex_ = true;
            running_ = 0;
            have_ = 0;
            continue;
        }
        if (byte == 0xF7) {
            sysex_ = false;
            continue;
        }
        if (byte >= 0x80) {
            sysex_ = false;
            have_ = 0;
            expected_ = midiDataLength(byte);
            if (expected_ == 0) {
                MidiMessage message;
                message.status = byte;
                message.time = time;
                out.push_back(message);
                running_ = 0;
                continue;
            }
            running_ = byte;
            continue;
        }
        if (sysex_ || running_ == 0) {
            continue;
        }
        data_[have_++] = byte;
        if (have_ >= expected_) {
            MidiMessage message;
            message.status = running_;
            message.data1 = data_[0];
            message.data2 = expected_ >= 2 ? data_[1] : 0;
            message.time = time;
            out.push_back(message);
            have_ = 0;
            if (running_ >= 0xF0) {
                running_ = 0;
            }
        }
    }
}

}
