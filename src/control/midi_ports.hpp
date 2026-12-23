#pragma once

#include "control/midi_input.hpp"
#include "control/midi_output.hpp"

#include <array>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace nvj {

constexpr const char* kAnyMidiInput = "*";
constexpr size_t kMaxOpenMidiInputs = 16;

class MidiSourceGate {
public:
    bool accept(const MidiMessage& message, double now);
    void reset();

private:
    struct Owner {
        int source = -1;
        double seen = 0.0;
    };
    Owner clock_;
    Owner timecode_;
};

class MidiPorts {
public:
    using InputMaker = std::function<std::unique_ptr<MidiInput>()>;

    MidiPorts();
    ~MidiPorts();
    MidiPorts(const MidiPorts&) = delete;
    MidiPorts& operator=(const MidiPorts&) = delete;

    void useInputs(InputMaker maker);
    void useOutput(std::unique_ptr<MidiOutput> output);
    void configure(const std::string& input, const std::string& output);
    void refresh();
    void service();

    void drain(std::vector<MidiMessage>& messages);
    bool send(const MidiMessage& message);
    bool sendBytes(const std::vector<std::uint8_t>& bytes);

    std::vector<std::string> inputNames() const;
    std::vector<std::string> outputNames() const;
    size_t openInputs() const;
    bool outputOpen() const;
    unsigned outputEpoch() const;
    std::string inputError() const;
    std::string outputError() const;
    std::string sourceName(int source) const;
    bool outputSupported() const { return outputSupported_; }

private:
    struct OpenInput {
        std::string name;
        int source = 0;
        int twins = 1;
        std::shared_ptr<MidiInput> port;
    };
    struct Outgoing {
        MidiMessage message;
        std::vector<std::uint8_t> bytes;
    };

    void ensureWorker();
    void run();
    void flush();
    void serviceInputs(const std::string& wanted, bool fresh);
    void serviceOutput(const std::string& wanted, bool fresh);
    void closeOutput(const std::string& error);
    int sourceFor(const std::string& name);

    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::thread worker_;
    bool stop_ = false;
    bool manual_ = false;
    bool changed_ = false;
    bool scanWanted_ = false;
    std::string wantedInput_;
    std::string wantedOutput_;
    std::string appliedInput_;
    std::string appliedOutput_;
    std::vector<std::string> inputNames_;
    std::vector<std::string> outputNames_;
    std::string inputError_;
    std::string outputError_;
    std::vector<OpenInput> open_;
    std::vector<std::pair<int, std::shared_ptr<MidiInput>>> draining_;
    std::vector<Outgoing> outgoing_;
    std::map<std::string, int> sources_;
    bool outputOpen_ = false;
    unsigned outputEpoch_ = 0;
    bool outputSupported_ = true;

    InputMaker makeInput_;
    std::unique_ptr<MidiInput> scanner_;
    std::unique_ptr<MidiOutput> output_;
};

}
