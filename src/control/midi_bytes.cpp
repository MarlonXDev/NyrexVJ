#include "control/midi_bytes.hpp"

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
