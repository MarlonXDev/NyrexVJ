#include "check.hpp"

#include "control/midi_bytes.hpp"

#include <cstdint>
#include <vector>

int main() {
    using nvj::MidiByteParser;
    using nvj::MidiMessage;
    CHECK(nvj::midiDataLength(0x90) == 2);
    CHECK(nvj::midiDataLength(0xC3) == 1);
    CHECK(nvj::midiDataLength(0xD0) == 1);
    CHECK(nvj::midiDataLength(0xF2) == 2);
    CHECK(nvj::midiDataLength(0xF8) == 0);
    CHECK(nvj::midiDataLength(0x40) == -1);

    MidiByteParser parser;
    std::vector<MidiMessage> out;
    const std::uint8_t notes[] = {0x90, 60, 100, 62, 90, 0xF8, 0xB0, 7, 127};
    parser.feed(notes, sizeof(notes), 1.5, out);
    CHECK(out.size() == 4);
    CHECK(out[0].status == 0x90 && out[0].data1 == 60 && out[0].data2 == 100 && out[0].time == 1.5);
    CHECK(out[1].status == 0x90 && out[1].data1 == 62 && out[1].data2 == 90);
    CHECK(out[2].status == 0xF8);
    CHECK(out[3].status == 0xB0 && out[3].data1 == 7 && out[3].data2 == 127);

    out.clear();
    const std::uint8_t split1[] = {0xC2};
    const std::uint8_t split2[] = {5, 9};
    parser.feed(split1, sizeof(split1), 2.0, out);
    CHECK(out.empty());
    parser.feed(split2, sizeof(split2), 2.1, out);
    CHECK(out.size() == 2);
    CHECK(out[0].status == 0xC2 && out[0].data1 == 5 && out[0].data2 == 0);
    CHECK(out[1].status == 0xC2 && out[1].data1 == 9);

    out.clear();
    const std::uint8_t sysex[] = {0xF0, 0x7E, 0x01, 0xF8, 0x02, 0xF7, 0x80, 64, 0, 0xFA, 0xF2, 0x10, 0x02, 0x33};
    parser.feed(sysex, sizeof(sysex), 3.0, out);
    CHECK(out.size() == 4);
    CHECK(out[0].status == 0xF8);
    CHECK(out[1].status == 0x80 && out[1].data1 == 64 && out[1].data2 == 0);
    CHECK(out[2].status == 0xFA);
    CHECK(out[3].status == 0xF2 && out[3].data1 == 0x10 && out[3].data2 == 0x02);

    MidiMessage message;
    message.status = 0x91;
    message.data1 = 200;
    message.data2 = 64;
    CHECK(nvj::midiMessageBytes(message) == std::vector<std::uint8_t>({0x91, 72, 64}));
    message.status = 0xC0;
    CHECK(nvj::midiMessageBytes(message).size() == 2);
    message.status = 0xF8;
    CHECK(nvj::midiMessageBytes(message) == std::vector<std::uint8_t>({0xF8}));
    message.status = 0xF0;
    CHECK(nvj::midiMessageBytes(message).empty());
    return testing::finish();
}
