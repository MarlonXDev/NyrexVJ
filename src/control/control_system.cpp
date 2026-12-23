#include "control/control_system.hpp"

#include "control/midi_bytes.hpp"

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
constexpr size_t kMaxInjected = 16384;
constexpr double kSocketRetrySeconds = 2.0;
constexpr double kFeedbackQuietSeconds = 0.3;
constexpr double kBlinkSeconds = 0.25;
constexpr double kEncoderWait = 0.8;
constexpr double kEncoderWatch = 8.0;

std::filesystem::path bindingsPath() {
    return std::filesystem::path(userDataDir()) / "controls.json";
}

std::filesystem::path dmxPath() {
    return std::filesystem::path(userDataDir()) / "dmxinput.json";
}

template <class T>
void dropEntry(std::map<size_t, T>& entries, size_t index) {
    std::map<size_t, T> kept;
    for (const auto& [at, entry] : entries) {
        if (at != index) {
            kept.emplace(at > index ? at - 1 : at, entry);
        }
    }
    entries = std::move(kept);
}

}

ControlSystem::ControlSystem(Composition& comp, ControlHost& host) : host_(host), router_(comp, host) {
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
    if (ports_.outputOpen()) {
        darkenLights();
        runDeviceSetup(deviceSetup_.leave);
    }
    if (dirty_) {
        saveBindings();
    }
    if (dmxDirty_) {
        saveDmxBindings();
    }
}

void ControlSystem::refreshMidiDevices() {
    ports_.refresh();
}

void ControlSystem::refreshMidiOutDevices() {
    ports_.refresh();
}

void ControlSystem::useMidiOutput(std::unique_ptr<MidiOutput> output) {
    ports_.useOutput(std::move(output));
    feedback_.reset();
}

void ControlSystem::runDeviceSetup(const std::string& text) {
    const std::vector<std::uint8_t> bytes = midiBytesFromHex(text);
    if (!bytes.empty()) {
        ports_.sendBytes(bytes);
    }
}

void ControlSystem::darkenLights() {
    std::vector<MidiMessage> dark;
    feedback_.darken(dark);
    for (const MidiMessage& message : dark) {
        ports_.send(message);
    }
}

void ControlSystem::changeDeviceSetup(const MidiDeviceSetup& setup) {
    darkenLights();
    runDeviceSetup(deviceSetup_.leave);
    deviceSetup_ = setup;
    runDeviceSetup(deviceSetup_.enter);
}

void ControlSystem::markDirty() {
    dirty_ = true;
    dirtyFor_ = 0.0;
    midiState_.pickup.clear();
}

void ControlSystem::replaceBindings(std::vector<MidiBinding> bindings) {
    bindings_ = std::move(bindings);
    midiState_ = MidiState{};
    encoderBinding_ = -1;
    cancelLearn();
    markDirty();
}

void ControlSystem::removeBinding(size_t index) {
    if (index >= bindings_.size()) {
        return;
    }
    bindings_.erase(bindings_.begin() + static_cast<std::ptrdiff_t>(index));
    dropEntry(midiState_.raw, index);
    dropEntry(midiState_.latched, index);
    dropEntry(midiState_.cycle, index);
    encoderBinding_ = -1;
    if (learning_ && learnIndex_ == static_cast<int>(index)) {
        cancelLearn();
    } else if (learnIndex_ > static_cast<int>(index)) {
        --learnIndex_;
    }
    markDirty();
}

bool ControlSystem::midiWaiting(size_t binding) const {
    const auto found = midiState_.pickup.find(binding);
    return config_.midiPickup && found != midiState_.pickup.end() && found->second.seen && !found->second.holding;
}

bool ControlSystem::useBuiltinProfile(const std::string& name) {
    std::vector<MidiBinding> made;
    if (!builtinControllerProfile(name, made)) {
        return false;
    }
    replaceBindings(std::move(made));
    changeDeviceSetup(builtinControllerSetup(name));
    return true;
}

void ControlSystem::configureDmx(const ControlConfig& config) {
    const bool stageArt = config.stageInput.kind == DmxInputKind::ArtNet;
    const bool listening = config.dmxEnabled || stageArt;
    dmxLoops_ = dmxLoopIssues(listening, config.dmxPort, config.dmxAllowRemote, config.dmxSenders);
    const bool blocked = listening && dmxHasLoop(dmxLoops_);
    DmxReceiverConfig receiver;
    receiver.artnet = listening && !blocked;
    receiver.artnetPort = config.dmxPort;
    receiver.artnetRemote = config.dmxAllowRemote;
    receiver.sacn = config.stageInput.kind == DmxInputKind::Sacn;
    receiver.sacnBind = config.stageInput.sacnBind;
    for (int u = 0; u < kDmxUniverses; ++u) {
        if (config.stageInput.feeds[static_cast<size_t>(u)] == DmxFeed::Own) {
            continue;
        }
        const int universe = DmxInputMixer::inputUniverse(config.stageInput, u);
        if (receiver.sacn) {
            receiver.sacnUniverses.push_back(universe);
        } else if (stageArt) {
            receiver.polledUniverses.push_back(universe);
        }
    }
    if (config.dmxEnabled) {
        for (const DmxBinding& binding : dmxBindings_) {
            receiver.polledUniverses.push_back(binding.universe);
        }
    }
    std::sort(receiver.polledUniverses.begin(), receiver.polledUniverses.end());
    receiver.polledUniverses.erase(std::unique(receiver.polledUniverses.begin(), receiver.polledUniverses.end()), receiver.polledUniverses.end());
    receiver_.configure(receiver);
    if (dmxMapping_ != config.dmxEnabled || !receiver.artnet) {
        dmxBank_.clear();
        std::fill(dmxLast_.begin(), dmxLast_.end(), -1);
    }
    dmxMapping_ = config.dmxEnabled;
    dmxError_ = blocked ? "The DMX input stays off because an output sends into its port" : std::string();
}

void ControlSystem::configure(const ControlConfig& config) {
    const bool socketWanted = config.oscEnabled;
    if (!configured_ || socketWanted != socketWantsOpen_ || config.oscPort != socketPort_ || config.oscAllowRemote != socketRemote_) {
        socket_.close();
        oscError_.clear();
        if (socketWanted) {
            socket_.open(config.oscPort, config.oscAllowRemote, oscError_);
        }
        socketRetryAt_ = clock_ + kSocketRetrySeconds;
        socketWantsOpen_ = socketWanted;
        socketPort_ = config.oscPort;
        socketRemote_ = config.oscAllowRemote;
    }
    const std::string wantedOut = config.midiFeedback ? config.midiOutDevice : std::string();
    const std::string previousOut = config_.midiFeedback ? config_.midiOutDevice : std::string();
    if (configured_ && wantedOut != previousOut && ports_.outputOpen()) {
        darkenLights();
        runDeviceSetup(deviceSetup_.leave);
    }
    ports_.configure(config.midiDevice, wantedOut);
    configureDmx(config);
    remote_.configure(config.remote);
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
    remote_.take(message, clock_, router_);
    if (signals_ != nullptr) {
        signals_->osc(message);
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
    if (injected_.size() >= kMaxInjected) {
        injected_.erase(injected_.begin(), injected_.begin() + static_cast<std::ptrdiff_t>(kMaxInjected / 2));
    }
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
    return router_.set(target, value, false, source_ != WriteSource::Hand);
}

void ControlSystem::startLearn(int bindingIndex, const std::string& target, double seconds) {
    learning_ = true;
    learnIndex_ = bindingIndex;
    learnTarget_ = target;
    learnUntil_ = seconds > 0.0 ? clock_ + seconds : 0.0;
}

void ControlSystem::cancelLearn() {
    learning_ = false;
    learnIndex_ = -1;
    learnTarget_.clear();
    learnUntil_ = 0.0;
}

void ControlSystem::stopLearning() {
    cancelLearn();
    cancelDmxLearn();
    remote_.cancelLearn();
}

void ControlSystem::finishLearn(const MidiEvent& event) {
    if (learnIndex_ >= 0 && learnIndex_ < static_cast<int>(bindings_.size())) {
        MidiBinding& binding = bindings_[static_cast<size_t>(learnIndex_)];
        encoderBinding_ = learnIndex_;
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
        encoderBinding_ = static_cast<int>(bindings_.size()) - 1;
    }
    const int target = controlTargetIndex(bindings_[static_cast<size_t>(encoderBinding_)].target);
    if (event.kind != MidiKind::ControlChange || target < 0 || controlTargets()[static_cast<size_t>(target)].kind != ControlKind::Continuous) {
        encoderBinding_ = -1;
    }
    encoder_.start();
    encoderDecided_ = false;
    encoderUntil_ = clock_ + kEncoderWait;
    midiState_ = MidiState{};
    cancelLearn();
    markDirty();
    watchEncoder(event);
}

void ControlSystem::watchEncoder(const MidiEvent& event) {
    if (encoderBinding_ < 0 || encoderBinding_ >= static_cast<int>(bindings_.size())) {
        encoderBinding_ = -1;
        return;
    }
    MidiBinding& binding = bindings_[static_cast<size_t>(encoderBinding_)];
    if (event.kind != binding.kind || event.number != binding.number || event.channel != binding.channel) {
        return;
    }
    const MidiEncoderDetector::Result result = encoder_.feed(static_cast<int>(std::lround(event.value * 127.0f)));
    if (result == MidiEncoderDetector::Result::Absolute) {
        encoderBinding_ = -1;
        return;
    }
    if (result == MidiEncoderDetector::Result::Relative && (!encoderDecided_ || binding.encoder != encoder_.encoder())) {
        binding.mode = MidiMode::Relative;
        binding.encoder = encoder_.encoder();
        encoderUntil_ = clock_ + kEncoderWatch;
        encoderDecided_ = true;
        markDirty();
    }
}

void ControlSystem::handleMidi(const MidiMessage& message) {
    if (tap_ != nullptr && !learning_) {
        tap_->midi(message);
    }
    if (signals_ != nullptr) {
        signals_->midi(message);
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
    if (encoderBinding_ >= 0) {
        const bool deciding = !encoderDecided_;
        const int watched = encoderBinding_;
        watchEncoder(event);
        if (deciding && encoderBinding_ == watched && event.kind == MidiKind::ControlChange && watched < static_cast<int>(bindings_.size()) && bindings_[static_cast<size_t>(watched)].number == event.number) {
            return;
        }
    }
    applyMidi(bindings_, event, router_, &midiState_, router_.page(false), config_.midiPickup);
}

void ControlSystem::sendFeedback() {
    if (!ports_.outputOpen()) {
        return;
    }
    if (ports_.outputEpoch() != outputEpoch_) {
        outputEpoch_ = ports_.outputEpoch();
        feedback_.reset();
        runDeviceSetup(deviceSetup_.enter);
    }
    MidiFeedbackView view;
    view.allowContinuous = quietFor_ > kFeedbackQuietSeconds;
    view.page = router_.page(false);
    view.blinkOn = std::fmod(clock_, kBlinkSeconds * 2.0) < kBlinkSeconds;
    std::vector<MidiMessage> feedback;
    feedback_.compute(bindings_, router_, feedback, view);
    for (const MidiMessage& message : feedback) {
        if (!ports_.send(message)) {
            break;
        }
        ++feedbackSent_;
        if (monitor_.enabled()) {
            monitor_.add(MonitorKind::Midi, true, describeMidi(message));
        }
    }
}

void ControlSystem::update(double dt) {
    clock_ += std::max(dt, 0.0);
    router_.advance(dt);
    if (encoderBinding_ >= 0 && clock_ >= encoderUntil_) {
        encoderBinding_ = -1;
    }
    if (learning_ && learnUntil_ > 0.0 && clock_ >= learnUntil_) {
        cancelLearn();
    }
    std::vector<MidiMessage>& messages = arrived_;
    messages.clear();
    messages.swap(injected_);
    ports_.drain(messages);
    for (const MidiMessage& message : messages) {
        if (isSystemMidi(message)) {
            if (syncGate_.accept(message, clock_) && sync_.size() < kMaxSyncMessages) {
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
    sendFeedback();

    if (socketWantsOpen_ && !socket_.isOpen() && clock_ >= socketRetryAt_) {
        socketRetryAt_ = clock_ + kSocketRetrySeconds;
        oscError_.clear();
        socket_.open(socketPort_, socketRemote_, oscError_);
    }
    if (socket_.isOpen()) {
        static thread_local std::array<unsigned char, 65536> buffer;
        std::vector<OscMessage> parsed;
        for (int packets = 0; packets < kMaxPacketsPerUpdate; ++packets) {
            std::uint32_t from = 0;
            std::uint16_t fromPort = 0;
            const int received = socket_.receiveFrom(buffer.data(), static_cast<int>(buffer.size()), from, fromPort);
            if (received <= 0) {
                break;
            }
            parsed.clear();
            if (parseOscPacket(buffer.data(), static_cast<size_t>(received), parsed)) {
                for (const OscMessage& message : parsed) {
                    handleOsc(message, from, fromPort);
                }
            }
        }
    }

    remote_.update(clock_, router_);
    receiver_.update(clock_, [this](const std::uint8_t* data, size_t size) {
        ArtDmxFrame frame;
        if (dmxMapping_ && parseArtDmx(data, size, frame)) {
            handleDmx(frame);
        }
    });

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
            configureDmx(config_);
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
    if (dmxLearning_ && dmxLearnIndex_ == static_cast<int>(index)) {
        cancelDmxLearn();
    } else if (dmxLearnIndex_ > static_cast<int>(index)) {
        --dmxLearnIndex_;
    }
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
        deviceSetup_ = deviceSetupFromJson(text);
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
    return writeFileAtomic(bindingsPath(), bindingsToJson(bindings_, deviceSetup_));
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
        out << profileToJson(clean, bindings_, deviceSetup_);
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
    replaceBindings(std::move(parsed));
    const MidiDeviceSetup setup = deviceSetupFromJson(buffer.str());
    if (setup != deviceSetup_) {
        changeDeviceSetup(setup);
    }
    return true;
}

}
