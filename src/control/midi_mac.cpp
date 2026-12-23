#include "control/midi_bytes.hpp"
#include "control/midi_input.hpp"
#include "control/midi_output.hpp"

#include <CoreFoundation/CoreFoundation.h>
#include <CoreMIDI/CoreMIDI.h>

#include <algorithm>
#include <mutex>
#include <string>
#include <vector>

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

namespace nvj {

namespace {

std::string toUtf8(CFStringRef text) {
    if (text == nullptr) {
        return std::string();
    }
    const CFIndex length = CFStringGetLength(text);
    const CFIndex size = CFStringGetMaximumSizeForEncoding(length, kCFStringEncodingUTF8) + 1;
    std::string out(static_cast<size_t>(size), '\0');
    if (!CFStringGetCString(text, out.data(), size, kCFStringEncodingUTF8)) {
        return std::string();
    }
    out.resize(std::char_traits<char>::length(out.c_str()));
    return out;
}

std::string endpointName(MIDIEndpointRef endpoint) {
    CFStringRef name = nullptr;
    if (MIDIObjectGetStringProperty(endpoint, kMIDIPropertyDisplayName, &name) != noErr || name == nullptr) {
        if (MIDIObjectGetStringProperty(endpoint, kMIDIPropertyName, &name) != noErr || name == nullptr) {
            return std::string();
        }
    }
    const std::string text = toUtf8(name);
    CFRelease(name);
    return text;
}

std::vector<std::string> sourceNames() {
    std::vector<std::string> raw;
    const ItemCount count = MIDIGetNumberOfSources();
    for (ItemCount i = 0; i < count; ++i) {
        raw.push_back(endpointName(MIDIGetSource(i)));
    }
    return uniqueMidiNames(raw);
}

std::vector<std::string> destinationNames() {
    std::vector<std::string> raw;
    const ItemCount count = MIDIGetNumberOfDestinations();
    for (ItemCount i = 0; i < count; ++i) {
        raw.push_back(endpointName(MIDIGetDestination(i)));
    }
    return uniqueMidiNames(raw);
}

MIDIClientRef sharedClient() {
    static std::once_flag once;
    static MIDIClientRef client = 0;
    std::call_once(once, []() {
        if (MIDIClientCreate(CFSTR("NyrexVJ"), nullptr, nullptr, &client) != noErr) {
            client = 0;
        }
    });
    return client;
}

class CoreMidiInput final : public MidiInput {
public:
    CoreMidiInput() { sharedClient(); }
    ~CoreMidiInput() override { stop(); }

    std::vector<std::string> listDevices() override { return sourceNames(); }

    bool start(const std::string& name, std::string& error) override {
        stop();
        const std::vector<std::string> names = sourceNames();
        ItemCount index = 0;
        bool found = false;
        for (size_t i = 0; i < names.size(); ++i) {
            if (names[i] == name) {
                index = static_cast<ItemCount>(i);
                found = true;
                break;
            }
        }
        if (!found) {
            error = "The MIDI device was not found";
            return false;
        }
        const MIDIClientRef client = sharedClient();
        if (client == 0) {
            error = "Could not open the MIDI device, another program may be using it";
            return false;
        }
        if (MIDIInputPortCreate(client, CFSTR("NyrexVJ input"), &CoreMidiInput::onPackets, this, &port_) != noErr) {
            port_ = 0;
            error = "Could not open the MIDI device, another program may be using it";
            return false;
        }
        source_ = MIDIGetSource(index);
        if (MIDIPortConnectSource(port_, source_, nullptr) != noErr) {
            MIDIPortDispose(port_);
            port_ = 0;
            source_ = 0;
            error = "Could not open the MIDI device, another program may be using it";
            return false;
        }
        {
            std::lock_guard<std::mutex> lock(mutex_);
            parser_.reset();
            queue_.clear();
        }
        return true;
    }

    void stop() override {
        if (port_ != 0) {
            if (source_ != 0) {
                MIDIPortDisconnectSource(port_, source_);
            }
            MIDIPortDispose(port_);
        }
        port_ = 0;
        source_ = 0;
        std::lock_guard<std::mutex> lock(mutex_);
        queue_.clear();
    }

    bool running() const override { return port_ != 0; }

    void drain(std::vector<MidiMessage>& messages) override {
        std::lock_guard<std::mutex> lock(mutex_);
        messages.insert(messages.end(), queue_.begin(), queue_.end());
        queue_.clear();
    }

private:
    static void onPackets(const MIDIPacketList* list, void* user, void*) {
        auto* self = static_cast<CoreMidiInput*>(user);
        if (self == nullptr || list == nullptr) {
            return;
        }
        const double now = midiNow();
        std::lock_guard<std::mutex> lock(self->mutex_);
        const MIDIPacket* packet = &list->packet[0];
        for (UInt32 i = 0; i < list->numPackets; ++i) {
            self->scratch_.clear();
            self->parser_.feed(packet->data, packet->length, now, self->scratch_);
            for (const MidiMessage& message : self->scratch_) {
                if (self->queue_.size() < 4096) {
                    self->queue_.push_back(message);
                }
            }
            packet = MIDIPacketNext(packet);
        }
    }

    MIDIPortRef port_ = 0;
    MIDIEndpointRef source_ = 0;
    std::mutex mutex_;
    MidiByteParser parser_;
    std::vector<MidiMessage> scratch_;
    std::vector<MidiMessage> queue_;
};

class CoreMidiOutput final : public MidiOutput {
public:
    ~CoreMidiOutput() override { close(); }

    std::vector<std::string> listDevices() override { return destinationNames(); }

    bool open(const std::string& name, std::string& error) override {
        close();
        const std::vector<std::string> names = destinationNames();
        for (size_t i = 0; i < names.size(); ++i) {
            if (names[i] != name) {
                continue;
            }
            const MIDIClientRef client = sharedClient();
            if (client == 0 || MIDIOutputPortCreate(client, CFSTR("NyrexVJ output"), &port_) != noErr) {
                port_ = 0;
                error = "Could not open the MIDI output, another program may be using it";
                return false;
            }
            destination_ = MIDIGetDestination(static_cast<ItemCount>(i));
            return true;
        }
        error = "The MIDI device was not found";
        return false;
    }

    void close() override {
        if (port_ != 0) {
            MIDIPortDispose(port_);
        }
        port_ = 0;
        destination_ = 0;
    }

    bool isOpen() const override { return port_ != 0 && destination_ != 0; }

    bool send(const MidiMessage& message) override {
        if (!isOpen()) {
            return false;
        }
        const std::vector<std::uint8_t> bytes = midiMessageBytes(message);
        if (bytes.empty()) {
            return false;
        }
        Byte storage[64];
        MIDIPacketList* list = reinterpret_cast<MIDIPacketList*>(storage);
        MIDIPacket* packet = MIDIPacketListInit(list);
        packet = MIDIPacketListAdd(list, sizeof(storage), packet, 0, bytes.size(), bytes.data());
        if (packet == nullptr) {
            return false;
        }
        return MIDISend(port_, destination_, list) == noErr;
    }

    bool sendBytes(const std::vector<std::uint8_t>& bytes) override {
        if (!isOpen() || bytes.empty() || bytes.size() > 256) {
            return false;
        }
        Byte storage[512];
        MIDIPacketList* list = reinterpret_cast<MIDIPacketList*>(storage);
        MIDIPacket* packet = MIDIPacketListInit(list);
        packet = MIDIPacketListAdd(list, sizeof(storage), packet, 0, bytes.size(), bytes.data());
        return packet != nullptr && MIDISend(port_, destination_, list) == noErr;
    }

private:
    MIDIPortRef port_ = 0;
    MIDIEndpointRef destination_ = 0;
};

}

std::unique_ptr<MidiInput> createMidiInput() {
    return std::make_unique<CoreMidiInput>();
}

std::unique_ptr<MidiOutput> createMidiOutput() {
    return std::make_unique<CoreMidiOutput>();
}

}

#pragma clang diagnostic pop
