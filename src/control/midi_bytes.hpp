#pragma once

#include "control/midi_map.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nvj {

int midiDataLength(int status);
std::vector<std::uint8_t> midiMessageBytes(const MidiMessage& message);
std::vector<std::uint8_t> midiBytesFromHex(const std::string& text);
std::vector<std::string> uniqueMidiNames(const std::vector<std::string>& names);

class MidiByteParser {
public:
    void reset();
    void feed(const std::uint8_t* bytes, size_t size, double time, std::vector<MidiMessage>& out);

private:
    int running_ = 0;
    int expected_ = 0;
    int have_ = 0;
    int data_[2] = {0, 0};
    bool sysex_ = false;
};

}
