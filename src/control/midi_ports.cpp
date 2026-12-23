#include "control/midi_ports.hpp"

#include "core/log.hpp"

#include <algorithm>
#include <chrono>
#include <exception>

namespace nvj {

namespace {

constexpr auto kScanInterval = std::chrono::milliseconds(1000);
constexpr auto kSettleTime = std::chrono::milliseconds(60);
constexpr size_t kMaxOutgoing = 2048;
constexpr double kClockSilence = 2.0;

bool contains(const std::vector<std::string>& names, const std::string& name) {
    return std::find(names.begin(), names.end(), name) != names.end();
}

std::string baseName(const std::string& name) {
    const bool bracket = !name.empty() && name.back() == ')';
    const size_t end = name.size() - (bracket ? 1 : 0);
    size_t digits = end;
    while (digits > 0 && name[digits - 1] >= '0' && name[digits - 1] <= '9') {
        --digits;
    }
    const std::string lead = bracket ? " (" : " #";
    if (digits == end || digits <= lead.size() || name.compare(digits - lead.size(), lead.size(), lead) != 0) {
        return name;
    }
    return name.substr(0, digits - lead.size());
}

int sameNamed(const std::vector<std::string>& names, const std::string& name) {
    const std::string base = baseName(name);
    return static_cast<int>(std::count_if(names.begin(), names.end(), [&base](const std::string& other) { return baseName(other) == base; }));
}

}

bool MidiSourceGate::accept(const MidiMessage& message, double now) {
    if (message.status == 0xF1) {
        if (timecode_.source != message.source && timecode_.source >= 0 && now - timecode_.seen < kClockSilence) {
            return false;
        }
        timecode_ = {message.source, now};
        return true;
    }
    if (message.status < 0xF8 && message.status != 0xF2) {
        return true;
    }
    if (clock_.source != message.source && clock_.source >= 0 && now - clock_.seen < kClockSilence) {
        return false;
    }
    clock_ = {message.source, now};
    return true;
}

void MidiSourceGate::reset() {
    clock_ = {};
    timecode_ = {};
}

MidiPorts::MidiPorts() : makeInput_([]() { return createMidiInput(); }), scanner_(createMidiInput()), output_(createMidiOutput()) {
    outputSupported_ = output_->supported();
}

MidiPorts::~MidiPorts() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
    }
    wake_.notify_all();
    if (worker_.joinable()) {
        worker_.join();
    }
    flush();
    for (OpenInput& input : open_) {
        input.port->stop();
    }
    output_->close();
}

void MidiPorts::useInputs(InputMaker maker) {
    manual_ = true;
    makeInput_ = std::move(maker);
    scanner_ = makeInput_();
}

void MidiPorts::useOutput(std::unique_ptr<MidiOutput> output) {
    manual_ = true;
    output_->close();
    output_ = std::move(output);
    outputSupported_ = output_->supported();
    outputOpen_ = false;
    outputError_.clear();
    appliedOutput_.clear();
}

void MidiPorts::ensureWorker() {
    if (!manual_ && !worker_.joinable()) {
        worker_ = std::thread([this]() {
            try {
                run();
            } catch (const std::exception& problem) {
                logLine(std::string("MIDI stopped after an error: ") + problem.what());
            }
        });
    }
}

void MidiPorts::configure(const std::string& input, const std::string& output) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (input == wantedInput_ && output == wantedOutput_) {
            return;
        }
        if (input != wantedInput_) {
            inputError_.clear();
        }
        if (output != wantedOutput_) {
            outputError_.clear();
        }
        wantedInput_ = input;
        wantedOutput_ = output;
        changed_ = true;
    }
    if (manual_) {
        service();
        return;
    }
    ensureWorker();
    wake_.notify_all();
}

void MidiPorts::refresh() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        scanWanted_ = true;
    }
    if (manual_) {
        service();
        return;
    }
    ensureWorker();
    wake_.notify_all();
}

void MidiPorts::run() {
    std::unique_lock<std::mutex> lock(mutex_);
    auto nextScan = std::chrono::steady_clock::now();
    while (!stop_) {
        const bool scanning = !wantedInput_.empty() || !wantedOutput_.empty();
        const auto due = [this]() { return stop_ || changed_ || scanWanted_ || !outgoing_.empty(); };
        if (scanning) {
            wake_.wait_until(lock, nextScan, due);
        } else {
            wake_.wait(lock, due);
        }
        if (stop_) {
            break;
        }
        const bool scan = changed_ || scanWanted_ || (scanning && std::chrono::steady_clock::now() >= nextScan);
        lock.unlock();
        flush();
        if (scan) {
            service();
            nextScan = std::chrono::steady_clock::now() + kScanInterval;
        }
        lock.lock();
    }
}

void MidiPorts::service() {
    std::string input;
    std::string output;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        input = wantedInput_;
        output = wantedOutput_;
        changed_ = false;
        scanWanted_ = false;
    }
    const std::vector<std::string> inputs = scanner_->listDevices();
    const std::vector<std::string> outputs = output_->listDevices();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        inputNames_ = inputs;
        outputNames_ = outputs;
    }
    serviceInputs(input, input != appliedInput_);
    serviceOutput(output, output != appliedOutput_);
    appliedInput_ = input;
    appliedOutput_ = output;
}

int MidiPorts::sourceFor(const std::string& name) {
    const auto found = sources_.find(name);
    if (found != sources_.end()) {
        return found->second;
    }
    const int id = static_cast<int>(sources_.size()) + 1;
    sources_[name] = id;
    return id;
}

void MidiPorts::serviceInputs(const std::string& wanted, bool fresh) {
    std::vector<std::string> names;
    if (wanted == kAnyMidiInput) {
        names = inputNames_;
        if (names.size() > kMaxOpenMidiInputs) {
            names.resize(kMaxOpenMidiInputs);
        }
    } else if (!wanted.empty()) {
        names.push_back(wanted);
    }
    std::vector<OpenInput> closing;
    std::string before;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        before = inputError_;
        for (auto it = open_.begin(); it != open_.end();) {
            if (contains(names, it->name) && contains(inputNames_, it->name) && it->twins == sameNamed(inputNames_, it->name) && it->port->running()) {
                ++it;
            } else {
                closing.push_back(std::move(*it));
                it = open_.erase(it);
            }
        }
    }
    for (OpenInput& input : closing) {
        input.port->stop();
    }
    std::string error;
    for (const std::string& name : names) {
        const bool already = std::any_of(open_.begin(), open_.end(), [&name](const OpenInput& input) { return input.name == name; });
        if (already) {
            continue;
        }
        if (!contains(inputNames_, name) && !fresh) {
            error = before.empty() ? "The MIDI device was not found" : before;
            continue;
        }
        std::shared_ptr<MidiInput> port = makeInput_();
        std::string problem;
        if (port && port->start(name, problem)) {
            std::lock_guard<std::mutex> lock(mutex_);
            open_.push_back({name, sourceFor(name), sameNamed(inputNames_, name), std::move(port)});
        } else if (error.empty()) {
            error = problem;
        }
    }
    std::lock_guard<std::mutex> lock(mutex_);
    inputError_ = wanted == kAnyMidiInput && !open_.empty() ? std::string() : error;
}

void MidiPorts::closeOutput(const std::string& error) {
    output_->close();
    std::lock_guard<std::mutex> lock(mutex_);
    outputOpen_ = false;
    outputError_ = error;
    outgoing_.clear();
}

void MidiPorts::serviceOutput(const std::string& wanted, bool fresh) {
    if (fresh && output_->isOpen()) {
        flush();
        closeOutput(std::string());
    }
    if (wanted.empty()) {
        return;
    }
    const bool present = contains(outputNames_, wanted);
    if (output_->isOpen()) {
        if (!present) {
            closeOutput("The MIDI output device was not found");
        }
        return;
    }
    if (!present && !fresh) {
        return;
    }
    std::string error;
    const bool opened = output_->open(wanted, error);
    std::lock_guard<std::mutex> lock(mutex_);
    outputOpen_ = opened;
    outputError_ = opened ? std::string() : error;
    if (opened) {
        ++outputEpoch_;
        outgoing_.clear();
    }
}

void MidiPorts::flush() {
    std::vector<Outgoing> batch;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        batch.swap(outgoing_);
    }
    for (const Outgoing& item : batch) {
        if (!output_->isOpen()) {
            break;
        }
        const bool sent = item.bytes.empty() ? output_->send(item.message) : output_->sendBytes(item.bytes);
        if (!sent && item.bytes.empty()) {
            closeOutput("The MIDI output stopped answering");
            break;
        }
        if (!item.bytes.empty() && !manual_) {
            std::this_thread::sleep_for(kSettleTime);
        }
    }
}

bool MidiPorts::send(const MidiMessage& message) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!outputOpen_ || outgoing_.size() >= kMaxOutgoing) {
            return false;
        }
        outgoing_.push_back({message, {}});
    }
    if (manual_) {
        flush();
        return outputOpen();
    }
    wake_.notify_all();
    return true;
}

bool MidiPorts::sendBytes(const std::vector<std::uint8_t>& bytes) {
    if (bytes.empty()) {
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!outputOpen_ || outgoing_.size() >= kMaxOutgoing) {
            return false;
        }
        outgoing_.push_back({MidiMessage{}, bytes});
    }
    if (manual_) {
        flush();
    } else {
        wake_.notify_all();
    }
    return true;
}

void MidiPorts::drain(std::vector<MidiMessage>& messages) {
    draining_.clear();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const OpenInput& input : open_) {
            draining_.emplace_back(input.source, input.port);
        }
    }
    for (const auto& [source, port] : draining_) {
        const size_t before = messages.size();
        port->drain(messages);
        for (size_t i = before; i < messages.size(); ++i) {
            messages[i].source = source;
        }
    }
    draining_.clear();
}

std::vector<std::string> MidiPorts::inputNames() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return inputNames_;
}

std::vector<std::string> MidiPorts::outputNames() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return outputNames_;
}

size_t MidiPorts::openInputs() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return open_.size();
}

bool MidiPorts::outputOpen() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return outputOpen_;
}

unsigned MidiPorts::outputEpoch() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return outputEpoch_;
}

std::string MidiPorts::inputError() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return inputError_;
}

std::string MidiPorts::outputError() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return outputError_;
}

std::string MidiPorts::sourceName(int source) const {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& [name, id] : sources_) {
        if (id == source) {
            return name;
        }
    }
    return std::string();
}

}
