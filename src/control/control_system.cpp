#include "control/control_system.hpp"

#include <cmath>
#include <cstdlib>

#include "core/edit_history.hpp"
#include "core/log.hpp"
#include "core/recovery.hpp"
#include "core/utf.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace nvj {

namespace {

constexpr const char* kOscPrefix = "/nyrex/";
constexpr const char* kPingAddress = "/nyrex/ping";
constexpr size_t kMaxPendingPings = 8;
constexpr int kMaxPingId = 16777215;
constexpr int kMaxPacketsPerUpdate = 512;
constexpr double kSaveDelay = 0.5;
constexpr size_t kMaxSyncMessages = 8192;
constexpr double kFeedbackQuietSeconds = 0.3;

std::filesystem::path bindingsPath() {
    return std::filesystem::path(userDataDir()) / "controls.json";
}

std::filesystem::path dmxPath() {
    return std::filesystem::path(userDataDir()) / "dmxinput.json";
}

}

ControlSystem::ControlSystem(Composition& comp, ControlHost& host) : host_(host), router_(comp, host), midi_(createMidiInput()), output_(createMidiOutput()) {
    comp_ = &comp;
    router_.setObserver(this);
}

void ControlSystem::controlWritten(int target, float value) {
    if (history_ != nullptr && comp_ != nullptr && source_ != WriteSource::Hand) {
        const ControlTarget& written = controlTargets()[static_cast<size_t>(target)];
        if (written.item == ControlItem::AudioFx) {
            history_->followAudioFx(*comp_, written.index, static_cast<AudioFxParam>(written.param));
        }
    }
    if (listener_ != nullptr) {
        listener_->controlWritten(target, value, source_);
    }
}

ControlSystem::~ControlSystem() {
    if (dirty_) {
        saveBindings();
    }
    if (dmxDirty_) {
        saveDmxBindings();
    }
}

void ControlSystem::refreshMidiDevices() {
    midiDevices_ = midi_->listDevices();
}

void ControlSystem::refreshMidiOutDevices() {
    midiOutDevices_ = output_->listDevices();
}

void ControlSystem::useMidiOutput(std::unique_ptr<MidiOutput> output) {
    output_->close();
    output_ = std::move(output);
    feedback_.reset();
    midiOutError_.clear();
    appliedOutDevice_.clear();
}

void ControlSystem::configure(const ControlConfig& config) {
    const bool socketWanted = config.oscEnabled;
    if (!configured_ || socketWanted != socketWantsOpen_ || config.oscPort != socketPort_ || config.oscAllowRemote != socketRemote_) {
        socket_.close();
        oscError_.clear();
        if (socketWanted) {
            socket_.open(config.oscPort, config.oscAllowRemote, oscError_);
        }
        socketWantsOpen_ = socketWanted;
        socketPort_ = config.oscPort;
        socketRemote_ = config.oscAllowRemote;
    }
    if (!configured_ || config.midiDevice != appliedMidiDevice_) {
        midi_->stop();
        for (auto& extra : extraMidi_) {
            extra->stop();
        }
        extraMidi_.clear();
        midiError_.clear();
        if (config.midiDevice == kAnyMidiDevice) {
            const std::vector<std::string> all = midi_->listDevices();
            for (size_t i = 0; i < all.size() && i < 16; ++i) {
                if (i == 0) {
                    midi_->start(all[i], midiError_);
                    continue;
                }
                std::unique_ptr<MidiInput> extra = createMidiInput();
                std::string error;
                if (extra && extra->start(all[i], error)) {
                    extraMidi_.push_back(std::move(extra));
                }
            }
        } else if (!config.midiDevice.empty()) {
            midi_->start(config.midiDevice, midiError_);
        }
        appliedMidiDevice_ = config.midiDevice;
        refreshMidiDevices();
    }
    dmxLoops_ = dmxLoopIssues(config.dmxEnabled, config.dmxPort, config.dmxAllowRemote, config.dmxSenders);
    const bool dmxBlocked = config.dmxEnabled && dmxHasLoop(dmxLoops_);
    const bool dmxWanted = config.dmxEnabled && !dmxBlocked;
    if (!configured_ || dmxWanted != dmxWanted_ || config.dmxPort != dmxWantedPort_ || config.dmxAllowRemote != dmxRemote_) {
        dmxSocket_.close();
        dmxError_.clear();
        dmxBank_.clear();
        std::fill(dmxLast_.begin(), dmxLast_.end(), -1);
        if (dmxWanted) {
            dmxSocket_.openExclusive(config.dmxPort, config.dmxAllowRemote, dmxError_);
        }
        dmxWanted_ = dmxWanted;
        dmxWantedPort_ = config.dmxPort;
        dmxRemote_ = config.dmxAllowRemote;
    }
    if (dmxBlocked) {
        dmxError_ = "The DMX input stays off because an output sends into its port";
    } else if (!config.dmxEnabled) {
        dmxError_.clear();
    }
    const std::string wantedOut = config.midiFeedback ? config.midiOutDevice : std::string();
    if (!configured_ || wantedOut != appliedOutDevice_) {
        output_->close();
        midiOutError_.clear();
        feedback_.reset();
        if (!wantedOut.empty()) {
            output_->open(wantedOut, midiOutError_);
        }
        appliedOutDevice_ = wantedOut;
        refreshMidiOutDevices();
    }
    config_ = config;
    configured_ = true;
}

bool ControlSystem::handleOsc(const OscMessage& message, std::uint32_t replyAddress, std::uint16_t replyPort) {
    ++oscCount_;
    lastOsc_ = describeOsc(message);
    monitor_.add(MonitorKind::Osc, false, lastOsc_);
    if (tap_ != nullptr) {
        tap_->osc(message);
    }
    const std::string prefix = kOscPrefix;
    if (message.address.compare(0, prefix.size(), prefix) != 0) {
        return false;
    }
    if (message.address == kPingAddress) {
        if (message.arguments.size() == 1 && message.arguments[0].type == OscArgument::Type::Int) {
            const float id = message.arguments[0].number;
            if (id >= 0.0f && id <= static_cast<float>(kMaxPingId) && pings_.size() < kMaxPendingPings) {
                pings_.push_back(static_cast<std::int32_t>(id));
                ++pingCount_;
                return true;
            }
        }
        return false;
    }
    std::string path = message.address.substr(prefix.size());
    if (path.compare(0, 5, "node/") == 0) {
        const int slot = std::atoi(path.c_str() + 5);
        if (slot >= 1 && slot <= 16 && !message.arguments.empty() && std::isfinite(message.arguments[0].number)) {
            nodeOsc_[static_cast<size_t>(slot - 1)] = std::clamp(message.arguments[0].number, 0.0f, 1.0f);
            return true;
        }
        return false;
    }
    const std::string selected = "selectedlayer/";
    if (path.compare(0, selected.size(), selected) == 0) {
        path = "layer/" + std::to_string(std::max(selectedLayer_, 0) + 1) + "/" + path.substr(selected.size());
    } else if (path == "selectedlayer") {
        path = "layer/" + std::to_string(std::max(selectedLayer_, 0) + 1);
    }
    const int target = controlTargetIndex(path);
    if (target < 0) {
        return oscNamed_ && oscNamed_(path, message.arguments);
    }
    const ControlTarget& info = controlTargets()[static_cast<size_t>(target)];
    const OscArgument* value = nullptr;
    std::string op;
    for (const OscArgument& argument : message.arguments) {
        if (argument.type == OscArgument::Type::Text && op.empty() && value == nullptr) {
            op = argument.text;
            continue;
        }
        if (argument.type != OscArgument::Type::Text && argument.type != OscArgument::Type::Nil) {
            value = &argument;
            break;
        }
    }
    if (op == "?") {
        ++oscQueries_;
        if (replyAddress != 0 && replyPort != 0 && socket_.isOpen()) {
            OscMessage reply;
            reply.address = message.address;
            const float current = info.kind == ControlKind::Toggle ? (router_.state(target) ? 1.0f : 0.0f) : router_.value(target);
            reply.arguments.push_back(OscArgument::fromFloat(current));
            monitor_.add(MonitorKind::Osc, true, describeOsc(reply));
            const std::vector<unsigned char> bytes = encodeOscMessage(reply);
            socket_.sendTo(replyAddress, replyPort, bytes.data(), static_cast<int>(bytes.size()));
        }
        return true;
    }
    if ((op == "+" || op == "-" || op == "*") && value != nullptr && info.kind != ControlKind::Trigger) {
        const float current = info.kind == ControlKind::Toggle ? (router_.state(target) ? 1.0f : 0.0f) : router_.value(target);
        float next = current;
        if (op == "+") {
            next = current + value->number;
        } else if (op == "-") {
            next = current - value->number;
        } else {
            next = current * value->number;
        }
        if (!std::isfinite(next)) {
            return false;
        }
        return router_.set(target, std::clamp(next, 0.0f, 1.0f), false);
    }
    if (!op.empty() && op != "+" && op != "-" && op != "*") {
        float textValue = 0.0f;
        if (value == nullptr && info.kind != ControlKind::Trigger && textControlValue(info, op, textValue)) {
            return router_.set(target, textValue, false);
        }
        return oscNamed_ && oscNamed_(path, message.arguments);
    }
    if (value == nullptr) {
        if (info.kind == ControlKind::Trigger) {
            return router_.set(target, 1.0f, false);
        }
        if (info.kind == ControlKind::Toggle) {
            return router_.toggle(target);
        }
        return false;
    }
    return router_.set(target, value->number, false);
}

void ControlSystem::takePings(std::vector<std::int32_t>& out) {
    out.insert(out.end(), pings_.begin(), pings_.end());
    pings_.clear();
}

void ControlSystem::injectMidi(const MidiMessage& message) {
    injected_.push_back(message);
}

void ControlSystem::takeSyncMessages(std::vector<MidiMessage>& out) {
    out.insert(out.end(), sync_.begin(), sync_.end());
    sync_.clear();
}

bool ControlSystem::setTarget(int target, float value) {
    return router_.set(target, value, false);
}

bool ControlSystem::fireTarget(const std::string& id, float value) {
    const int target = controlTargetIndex(id);
    if (target < 0) {
        return false;
    }
    return router_.set(target, value, false);
}

void ControlSystem::startLearn(int bindingIndex, const std::string& target) {
    learning_ = true;
    learnIndex_ = bindingIndex;
    learnTarget_ = target;
}

void ControlSystem::cancelLearn() {
    learning_ = false;
    learnIndex_ = -1;
    learnTarget_.clear();
}

void ControlSystem::finishLearn(const MidiEvent& event) {
    if (learnIndex_ >= 0 && learnIndex_ < static_cast<int>(bindings_.size())) {
        MidiBinding& binding = bindings_[static_cast<size_t>(learnIndex_)];
        binding.kind = event.kind;
        binding.channel = event.channel;
        binding.number = event.number;
    } else {
        bindings_.erase(std::remove_if(bindings_.begin(), bindings_.end(), [&](const MidiBinding& existing) {
            return existing.kind == event.kind && existing.number == event.number && existing.channel == event.channel && existing.target == learnTarget_;
        }), bindings_.end());
        MidiBinding binding;
        binding.kind = event.kind;
        binding.channel = event.channel;
        binding.number = event.number;
        binding.target = learnTarget_;
        bindings_.push_back(binding);
    }
    cancelLearn();
    markDirty();
}

void ControlSystem::handleMidi(const MidiMessage& message) {
    if (tap_ != nullptr && !learning_) {
        tap_->midi(message);
    }
    const MidiEvent event = decodeMidi(message);
    if (!event.valid) {
        return;
    }
    ++midiCount_;
    lastMidi_ = describeMidi(message);
    monitor_.add(MonitorKind::Midi, false, lastMidi_);
    if (learning_) {
        if (event.kind == MidiKind::ControlChange || event.value > 0.0f) {
            finishLearn(event);
        }
        return;
    }
    applyMidi(bindings_, event, router_, &midiState_, router_.page(false));
}

bool ControlSystem::midiRunning() const {
    if (midi_->running()) {
        return true;
    }
    for (const auto& extra : extraMidi_) {
        if (extra->running()) {
            return true;
        }
    }
    return false;
}

void ControlSystem::update(double dt) {
    std::vector<MidiMessage> messages;
    messages.swap(injected_);
    midi_->drain(messages);
    for (auto& extra : extraMidi_) {
        extra->drain(messages);
    }
    for (const MidiMessage& message : messages) {
        if (isSystemMidi(message)) {
            if (sync_.size() < kMaxSyncMessages) {
                sync_.push_back(message);
            }
        } else {
            handleMidi(message);
        }
    }

    quietFor_ += dt;
    for (const MidiMessage& message : messages) {
        if ((message.status & 0xF0) == 0xB0) {
            quietFor_ = 0.0;
            if (message.data1 >= 0 && message.data1 < 128) {
                nodeMidi_[static_cast<size_t>(message.data1)] = std::clamp(static_cast<float>(message.data2) / 127.0f, 0.0f, 1.0f);
            }
        }
    }
    if (output_->isOpen()) {
        std::vector<MidiMessage> feedback;
        feedback_.compute(bindings_, router_, feedback, quietFor_ > kFeedbackQuietSeconds, router_.page(false));
        for (const MidiMessage& message : feedback) {
            if (output_->send(message)) {
                ++feedbackSent_;
                if (monitor_.enabled()) {
                    monitor_.add(MonitorKind::Midi, true, describeMidi(message));
                }
            } else {
                midiOutError_ = "The MIDI output stopped answering";
                output_->close();
                break;
            }
        }
    }

    if (socket_.isOpen()) {
        unsigned char buffer[2048];
        std::vector<OscMessage> parsed;
        for (int packets = 0; packets < kMaxPacketsPerUpdate; ++packets) {
            std::uint32_t from = 0;
            std::uint16_t fromPort = 0;
            const int received = socket_.receiveFrom(buffer, static_cast<int>(sizeof(buffer)), from, fromPort);
            if (received <= 0) {
                break;
            }
            parsed.clear();
            if (parseOscPacket(buffer, static_cast<size_t>(received), parsed)) {
                for (const OscMessage& message : parsed) {
                    handleOsc(message, from, fromPort);
                }
            }
        }
    }

    if (dmxSocket_.isOpen()) {
        unsigned char buffer[1024];
        std::uint32_t address = 0;
        std::uint16_t port = 0;
        for (int packets = 0; packets < kMaxPacketsPerUpdate; ++packets) {
            const int received = dmxSocket_.receiveFrom(buffer, static_cast<int>(sizeof(buffer)), address, port);
            if (received <= 0) {
                break;
            }
            ArtDmxFrame frame;
            if (parseArtDmx(buffer, static_cast<size_t>(received), frame)) {
                ++dmxPackets_;
                handleDmx(frame);
            } else if (isArtPoll(buffer, static_cast<size_t>(received))) {
                ++artPolls_;
                int universe = 0;
                if (!dmxBindings_.empty()) {
                    universe = dmxBindings_.front().universe;
                }
                const std::vector<std::uint8_t> reply = buildArtPollReply(0, "NyrexVJ", "NyrexVJ DMX input", universe);
                dmxSocket_.sendTo(address, port, reply.data(), static_cast<int>(reply.size()));
            } else {
                ++dmxRejected_;
            }
        }
    }

    if (dirty_) {
        dirtyFor_ += dt;
        if (dirtyFor_ >= kSaveDelay) {
            saveBindings();
        }
    }
    if (dmxDirty_) {
        dmxDirtyFor_ += dt;
        if (dmxDirtyFor_ >= kSaveDelay) {
            saveDmxBindings();
        }
    }
}

void ControlSystem::injectDmx(const ArtDmxFrame& frame) {
    ++dmxPackets_;
    handleDmx(frame);
}

void ControlSystem::handleDmx(const ArtDmxFrame& frame) {
    monitor_.addDmx(frame.universe, frame.data, frame.length, false);
    if (dmxLearning_) {
        const int channel = dmxFirstMovement(dmxBank_.find(frame.universe), frame, kDmxInLearnStep);
        dmxBank_.store(frame);
        if (channel > 0) {
            finishDmxLearn(frame.universe, channel);
        }
        return;
    }
    dmxBank_.store(frame);
    dmxChanges_ += static_cast<unsigned long long>(applyDmxFrame(dmxBindings_, dmxBlocked_, dmxLast_, frame, router_).changed);
}

void ControlSystem::startDmxLearn(int bindingIndex, const std::string& target) {
    dmxLearning_ = true;
    dmxLearnIndex_ = bindingIndex;
    dmxLearnTarget_ = target;
    dmxLearnMessage_.clear();
}

void ControlSystem::cancelDmxLearn() {
    dmxLearning_ = false;
    dmxLearnIndex_ = -1;
    dmxLearnTarget_.clear();
}

void ControlSystem::finishDmxLearn(int universe, int channel) {
    DmxBinding candidate;
    int ignore = -1;
    if (dmxLearnIndex_ >= 0 && dmxLearnIndex_ < static_cast<int>(dmxBindings_.size())) {
        ignore = dmxLearnIndex_;
        candidate = dmxBindings_[static_cast<size_t>(ignore)];
    } else {
        candidate.target = dmxLearnTarget_;
    }
    candidate.universe = universe;
    candidate.channel = channel;
    if (candidate.wide && candidate.channel >= kDmxInChannels) {
        candidate.wide = false;
    }
    const int blocking = dmxBlockingBinding(dmxBindings_, candidate, ignore);
    if (blocking >= 0) {
        dmxLearnMessage_ = "That channel is already used by another mapping";
        cancelDmxLearn();
        return;
    }
    if (ignore >= 0) {
        dmxBindings_[static_cast<size_t>(ignore)] = candidate;
    } else if (dmxBindings_.size() < kDmxInMaxBindings && dmxBindingValid(candidate)) {
        dmxBindings_.push_back(candidate);
    } else {
        dmxLearnMessage_ = "There is no room for another mapping";
        cancelDmxLearn();
        return;
    }
    dmxLearnMessage_.clear();
    cancelDmxLearn();
    markDmxDirty();
}

void ControlSystem::markDmxDirty() {
    dmxDirty_ = true;
    dmxDirtyFor_ = 0.0;
    dmxLast_.assign(dmxBindings_.size(), -1);
    dmxBlocked_ = dmxBlockedBindings(dmxBindings_);
}

void ControlSystem::removeDmxBinding(size_t index) {
    if (index >= dmxBindings_.size()) {
        return;
    }
    dmxBindings_.erase(dmxBindings_.begin() + static_cast<std::ptrdiff_t>(index));
    markDmxDirty();
}

bool ControlSystem::addDmxBinding(const DmxBinding& binding, std::string& error) {
    if (dmxBindings_.size() >= kDmxInMaxBindings) {
        error = "There is no room for another mapping";
        return false;
    }
    if (!dmxBindingValid(binding)) {
        error = "That mapping is not valid";
        return false;
    }
    if (dmxBlockingBinding(dmxBindings_, binding, -1) >= 0) {
        error = "That channel is already used by another mapping";
        return false;
    }
    dmxBindings_.push_back(binding);
    markDmxDirty();
    return true;
}

bool ControlSystem::loadDmxBindings() {
    dmxDamaged_ = false;
    dmxSkipped_ = 0;
    std::error_code sizeError;
    const auto fileSize = std::filesystem::file_size(dmxPath(), sizeError);
    if (sizeError) {
        return false;
    }
    std::string text;
    if (fileSize <= kDmxInMaxFileBytes && !readWholeFile(dmxPath(), text)) {
        return false;
    }
    std::vector<DmxBinding> parsed;
    std::string error;
    if (fileSize > kDmxInMaxFileBytes || !dmxBindingsFromJson(text, parsed, dmxSkipped_, error)) {
        dmxDamaged_ = true;
        std::filesystem::path copy = dmxPath();
        copy += ".damaged";
        std::error_code ec;
        std::filesystem::copy_file(dmxPath(), copy, std::filesystem::copy_options::overwrite_existing, ec);
        return false;
    }
    dmxBindings_ = std::move(parsed);
    dmxLast_.assign(dmxBindings_.size(), -1);
    dmxBlocked_ = dmxBlockedBindings(dmxBindings_);
    return true;
}

bool ControlSystem::saveDmxBindings() {
    dmxDirty_ = false;
    dmxDirtyFor_ = 0.0;
    return writeFileAtomic(dmxPath(), dmxBindingsToJson(dmxBindings_));
}

bool ControlSystem::loadBindings() {
    std::ifstream file(bindingsPath(), std::ios::binary);
    if (!file) {
        return false;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    file.close();
    const std::string text = buffer.str();
    if (bindingsFromJson(text, bindings_)) {
        return true;
    }
    if (keepNewerCopy(bindingsPath(), "version", 1)) {
        logLine("controls.json was made with a newer version of NyrexVJ and is not used. A copy was kept as controls.json.newer");
    } else if (!text.empty()) {
        std::filesystem::path copy = bindingsPath();
        copy += ".damaged";
        std::error_code ec;
        std::filesystem::copy_file(bindingsPath(), copy, std::filesystem::copy_options::overwrite_existing, ec);
        logLine("controls.json could not be read. A copy was kept as controls.json.damaged");
    }
    return false;
}

bool ControlSystem::saveBindings() {
    dirty_ = false;
    dirtyFor_ = 0.0;
    return writeFileAtomic(bindingsPath(), bindingsToJson(bindings_));
}

std::filesystem::path ControlSystem::profileDirectory() {
    return std::filesystem::path(userDataDir()) / "midi_profiles";
}

std::vector<std::string> ControlSystem::listProfiles() const {
    std::vector<std::string> names;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(profileDirectory(), ec)) {
        if (entry.is_regular_file(ec) && entry.path().extension() == ".json") {
            const std::string stem = utf::fromPath(entry.path().stem());
            if (sanitizeProfileName(stem) == stem) {
                names.push_back(stem);
            }
        }
        if (names.size() >= 256) {
            break;
        }
    }
    std::sort(names.begin(), names.end());
    return names;
}

bool ControlSystem::saveProfile(const std::string& name, std::string& error) {
    const std::string clean = sanitizeProfileName(name);
    if (clean.empty()) {
        error = "Choose a name with letters or numbers";
        return false;
    }
    std::error_code ec;
    std::filesystem::create_directories(profileDirectory(), ec);
    std::filesystem::path file = profileDirectory() / utf::toPath(clean + ".json");
    if (keepNewerCopy(file, "version", 1)) {
        logLine("The profile " + clean + " was made with a newer version of NyrexVJ. A copy was kept as " + clean + ".json.newer");
    }
    std::filesystem::path temporary = file;
    temporary += ".tmp";
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out) {
            error = "The profile could not be written";
            return false;
        }
        out << profileToJson(clean, bindings_);
        if (!out.good()) {
            error = "The profile could not be written";
            return false;
        }
    }
    std::filesystem::rename(temporary, file, ec);
    if (ec) {
        std::filesystem::remove(temporary, ec);
        error = "The profile could not be replaced";
        return false;
    }
    return true;
}

bool ControlSystem::loadProfile(const std::string& name, std::string& error) {
    const std::string clean = sanitizeProfileName(name);
    if (clean.empty() || clean != name) {
        error = "This is not a valid profile name";
        return false;
    }
    const std::filesystem::path file = profileDirectory() / utf::toPath(clean + ".json");
    std::error_code ec;
    const auto size = std::filesystem::file_size(file, ec);
    if (ec) {
        error = "The profile was not found";
        return false;
    }
    if (size > kMaxProfileBytes) {
        error = "The profile file is too large";
        return false;
    }
    std::ifstream in(file, std::ios::binary);
    std::ostringstream buffer;
    buffer << in.rdbuf();
    std::vector<MidiBinding> parsed;
    if (!profileFromJson(buffer.str(), parsed, error)) {
        return false;
    }
    bindings_ = parsed;
    feedback_.reset();
    markDirty();
    return true;
}

}
