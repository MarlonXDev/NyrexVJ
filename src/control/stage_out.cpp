#include "control/stage_out.hpp"

#include "core/stage_toolkit.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <random>

namespace nvj {

namespace {

constexpr int kEndRepeats = 3;
constexpr double kReopenSeconds = 2.0;
constexpr double kSendAtOnce = 1.0e9;
constexpr double kChatAskSeconds = 0.25;
const std::array<std::uint8_t, kDmxChannels> kZeros{};

double steadySeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

}

StageOutput::StageOutput() {
    std::random_device device;
    for (std::uint8_t& byte : cid_) {
        byte = static_cast<std::uint8_t>(device() & 0xff);
    }
    cid_[6] = static_cast<std::uint8_t>((cid_[6] & 0x0f) | 0x40);
    cid_[8] = static_cast<std::uint8_t>((cid_[8] & 0x3f) | 0x80);
}

StageOutput::~StageOutput() {
    stop();
}

void StageOutput::setQuiet(bool quiet) {
    if (quiet == quiet_) {
        return;
    }
    quiet_ = quiet;
    artnetActive_.fill(false);
    sacnActive_.fill(false);
    artnetAccumulator_ = kSendAtOnce;
    sacnAccumulator_ = kSendAtOnce;
    chat_.forget();
}

void StageOutput::configure(const DmxConfig& dmxIn, const VrchatConfig& vrchatIn) {
    DmxConfig dmx = dmxIn;
    VrchatConfig vrchat = vrchatIn;
    normalizeDmx(dmx);
    normalizeVrchat(vrchat);
    if (configured_ && dmx == dmx_ && vrchat == vrchat_) {
        return;
    }
    const bool sacnChanged = !configured_ || !sacnOpen_ || dmx.sacnEnabled != dmx_.sacnEnabled || dmx.sacnMulticast != dmx_.sacnMulticast || dmx.sacnHost != dmx_.sacnHost || dmx.sacnFirstUniverse != dmx_.sacnFirstUniverse || dmx.sacnBind != dmx_.sacnBind;
    const bool artnetTargetChanged = !configured_ || !artnetSocket_.isOpen() || dmx.artnetHost != dmx_.artnetHost || dmx.artnetPort != dmx_.artnetPort || dmx.artnetEnabled != dmx_.artnetEnabled || dmx.artnetBind != dmx_.artnetBind;
    const bool vrchatTargetChanged = !configured_ || !vrchatSocket_.isOpen() || vrchat.host != vrchat_.host || vrchat.port != vrchat_.port || vrchat.enabled != vrchat_.enabled;
    const bool paramsChanged = !configured_ || vrchat.params != vrchat_.params;
    if (!dmx.artnetEnabled || artnetTargetChanged || dmx.artnetNet != dmx_.artnetNet || dmx.artnetFirstUniverse != dmx_.artnetFirstUniverse) {
        for (size_t u = 0; u < artnetActive_.size(); ++u) {
            endArtnet(u);
        }
    }
    if (!dmx.sacnEnabled || sacnChanged) {
        closeSacn();
    }
    if (vrchat.host != vrchat_.host || vrchat.port != vrchat_.port) {
        clearChat();
    }
    dmx_ = dmx;
    vrchat_ = vrchat;
    configured_ = true;
    mixer_.configure(dmx_.input);

    if (!dmx_.artnetEnabled) {
        artnetSocket_.close();
        artnetError_.clear();
    } else if (artnetTargetChanged) {
        openArtnet();
        artnetAccumulator_ = 0.0;
    }

    if (!dmx_.sacnEnabled) {
        sacnError_.clear();
    } else if (sacnChanged) {
        openSacn();
        sacnAccumulator_ = 0.0;
    }

    if (!vrchat_.enabled && !vrchat_.chat && chat_.shown().empty()) {
        vrchatSocket_.close();
        vrchatError_.clear();
    } else if (vrchatTargetChanged) {
        openVrchat();
        vrchatAccumulator_ = 0.0;
        vrchatRefresh_ = 0.0;
    }
    if (paramsChanged || vrchatTargetChanged) {
        memory_.assign(vrchat_.params.size(), Memory{});
        vrchatRefresh_ = 0.0;
    }
}

void StageOutput::openVrchat() {
    vrchatSocket_.close();
    vrchatError_.clear();
    if (!validStageHost(vrchat_.host)) {
        vrchatError_ = "The VRChat address must be an IPv4 address or localhost";
        return;
    }
    std::string error;
    if (!vrchatSocket_.connectTo(vrchat_.host, vrchat_.port, error)) {
        vrchatError_ = error;
    }
}

void StageOutput::openArtnet() {
    artnetSocket_.close();
    artnetError_.clear();
    artnetFailed_ = false;
    if (!validStageHost(dmx_.artnetHost)) {
        artnetError_ = "The Art-Net address must be an IPv4 address or localhost";
        return;
    }
    std::string error;
    if (!artnetSocket_.connectFrom(dmx_.artnetHost, dmx_.artnetPort, dmx_.artnetBind, error)) {
        artnetError_ = error;
    }
}

void StageOutput::openSacn() {
    sacnOpen_ = false;
    sacnError_.clear();
    sacnFailed_ = false;
    if (!dmx_.sacnMulticast && !validStageHost(dmx_.sacnHost)) {
        sacnError_ = "The sACN address must be an IPv4 address or localhost";
        return;
    }
    for (int u = 0; u < kDmxUniverses; ++u) {
        const std::string host = dmx_.sacnMulticast ? sacnMulticastHost(sacnUniverse(dmx_, u)) : dmx_.sacnHost;
        std::string error;
        if (sacnSockets_[static_cast<size_t>(u)].connectFrom(host, kSacnPort, dmx_.sacnBind, error)) {
            sacnOpen_ = true;
        } else if (sacnError_.empty()) {
            sacnError_ = error;
        }
    }
}

void StageOutput::reopenLost(double dt) {
    const bool artnetLost = dmx_.artnetEnabled && (!artnetSocket_.isOpen() || artnetFailed_);
    const bool sacnLost = dmx_.sacnEnabled && (!sacnOpen_ || sacnFailed_);
    lostFor_ = artnetLost || sacnLost ? lostFor_ + dt : 0.0;
    if (lostFor_ < kReopenSeconds) {
        return;
    }
    lostFor_ = 0.0;
    if (artnetLost) {
        openArtnet();
    }
    if (sacnLost) {
        openSacn();
    }
}

void StageOutput::setTestParams(const StageTestParams& params) {
    testParams_.universe = std::clamp(params.universe, 1, kDmxUniverses);
    testParams_.channel = std::clamp(params.channel, 1, kDmxChannels);
    testParams_.sector = std::clamp(params.sector, 1, kVrslColumns);
    testParams_.value = std::clamp(params.value, 0, 255);
}

bool StageOutput::universeUsed(int index) const {
    if (test_ != StageTest::Off) {
        return true;
    }
    if (dmx_.input.toOutputs && mixer_.present(index)) {
        return true;
    }
    return std::any_of(dmx_.lanes.begin(), dmx_.lanes.end(), [index](const DmxLane& lane) { return lane.universe - 1 == index; });
}

void StageOutput::computeUniverses(double dt, const SourceFunction& source) {
    const StripShape shape = stripShape(dmx_);
    switch (test_) {
    case StageTest::Full:
        fillDmxFull(own_);
        break;
    case StageTest::Ramp:
        fillDmxRamp(own_);
        break;
    case StageTest::Chase:
        chaseClock_ += std::max(dt, 0.0);
        fillDmxChase(own_, static_cast<int>(chaseClock_ * 24.0), kDmxChannels);
        break;
    case StageTest::Single:
        fillDmxSingle(own_, testParams_.universe, testParams_.channel, testParams_.value);
        break;
    case StageTest::Sector:
        fillDmxSector(own_, testParams_.sector, shape.pad, testParams_.value);
        break;
    case StageTest::Corners:
        fillDmxCorners(own_, shape.pad, testParams_.value);
        if (shape.vertical()) {
            for (const int cell : {(kVrslVerticalSectors - 1) * kVrslRows, kVrslVerticalSectors * kVrslRows - 1}) {
                int universe = 0;
                int channel = 0;
                if (vrslChannelOfCell(cell, shape.pad, universe, channel)) {
                    own_[static_cast<size_t>(universe - 1)][static_cast<size_t>(channel - 1)] = static_cast<std::uint8_t>(testParams_.value);
                }
            }
        }
        break;
    case StageTest::Off:
        computeDmx(dmx_, source, own_, dark() ? 0.0f : dmx_.lightLevel);
        break;
    }
    mixer_.update(light_.now, light_.input);
    if (test_ == StageTest::Off) {
        mixer_.apply(own_, dmx_.lightLevel, dark(), universes_);
    } else {
        if (shape.rgb && (test_ == StageTest::Sector || test_ == StageTest::Corners)) {
            for (size_t u = 3; u < own_.size(); ++u) {
                own_[u] = own_[u % 3];
            }
        }
        if (dark()) {
            own_ = DmxUniverses{};
        }
        universes_ = own_;
    }
    sent_ = dmx_.input.toOutputs ? universes_ : own_;
    renderStrip(universes_, shape, strip_.data());
}

void StageOutput::sendArtnetUniverse(size_t index, const std::uint8_t* data) {
    sequence_[index] = static_cast<std::uint8_t>(sequence_[index] == 255 ? 1 : sequence_[index] + 1);
    const std::vector<std::uint8_t> packet = artnetDmxPacket(artnetUniverse(dmx_, static_cast<int>(index)), sequence_[index], data, kDmxChannels);
    artnetFailed_ = !artnetSocket_.send(packet.data(), static_cast<int>(packet.size()));
    if (!artnetFailed_) {
        ++artnetPackets_;
    }
}

void StageOutput::sendSacnUniverse(size_t index, const std::uint8_t* data, bool terminated) {
    sacnSequence_[index] = static_cast<std::uint8_t>(sacnSequence_[index] + 1);
    const std::vector<std::uint8_t> packet = sacnDataPacket(sacnUniverse(dmx_, static_cast<int>(index)), sacnSequence_[index], dmx_.sacnPriority, cid_.data(), "NyrexVJ", data, kDmxChannels, terminated);
    sacnFailed_ = !sacnSockets_[index].send(packet.data(), static_cast<int>(packet.size()));
    if (!sacnFailed_) {
        ++sacnPackets_;
    }
}

void StageOutput::endArtnet(size_t index) {
    if (!artnetActive_[index]) {
        return;
    }
    artnetActive_[index] = false;
    if (!artnetSocket_.isOpen()) {
        return;
    }
    for (int i = 0; i < kEndRepeats; ++i) {
        sendArtnetUniverse(index, kZeros.data());
    }
}

void StageOutput::endSacn(size_t index) {
    if (!sacnActive_[index]) {
        return;
    }
    sacnActive_[index] = false;
    if (!sacnSockets_[index].isOpen()) {
        return;
    }
    sendSacnUniverse(index, kZeros.data(), false);
    for (int i = 0; i < kEndRepeats; ++i) {
        sendSacnUniverse(index, kZeros.data(), true);
    }
}

void StageOutput::closeArtnet() {
    for (size_t u = 0; u < artnetActive_.size(); ++u) {
        endArtnet(u);
    }
    artnetSocket_.close();
}

void StageOutput::closeSacn() {
    for (size_t u = 0; u < sacnActive_.size(); ++u) {
        endSacn(u);
        sacnSockets_[u].close();
    }
    sacnOpen_ = false;
}

void StageOutput::sendArtnet() {
    for (size_t u = 0; u < sent_.size(); ++u) {
        if (!universeUsed(static_cast<int>(u))) {
            endArtnet(u);
            continue;
        }
        artnetActive_[u] = true;
        sendArtnetUniverse(u, sent_[u].data());
    }
    if (dmx_.artSync) {
        const std::vector<std::uint8_t> sync = artSyncPacket();
        artnetSocket_.send(sync.data(), static_cast<int>(sync.size()));
    }
}

void StageOutput::sendSacn() {
    for (size_t u = 0; u < sent_.size(); ++u) {
        if (!sacnSockets_[u].isOpen()) {
            continue;
        }
        if (!universeUsed(static_cast<int>(u))) {
            endSacn(u);
            continue;
        }
        sacnActive_[u] = true;
        sendSacnUniverse(u, sent_[u].data(), false);
    }
}

std::vector<OscMessage> StageOutput::composeVrchat(const SourceFunction& source, bool refresh) {
    std::vector<OscMessage> out;
    if (memory_.size() != vrchat_.params.size()) {
        memory_.assign(vrchat_.params.size(), Memory{});
    }
    for (size_t i = 0; i < vrchat_.params.size(); ++i) {
        const VrchatParam& param = vrchat_.params[i];
        const float value = evaluateBinding(param.binding, source);
        Memory& memory = memory_[i];
        OscMessage message;
        message.address = vrchatAddress(param.name);
        const VrchatWire wire = vrchatWire(param.type, value);
        bool changed = false;
        if (param.type == VrchatType::Float) {
            changed = memory.lastFloat < 0.0f || std::fabs(value - memory.lastFloat) >= 0.002f;
            message.arguments.push_back(OscArgument::fromFloat(wire.number));
            if (changed || refresh) {
                memory.lastFloat = value;
            }
        } else if (param.type == VrchatType::Int) {
            changed = wire.whole != memory.lastInt;
            message.arguments.push_back(OscArgument::fromInt(wire.whole));
            if (changed || refresh) {
                memory.lastInt = wire.whole;
            }
        } else {
            const int on = wire.on ? 1 : 0;
            changed = on != memory.lastBool;
            message.arguments.push_back(OscArgument::fromBool(wire.on));
            if (changed || refresh) {
                memory.lastBool = on;
            }
        }
        if (changed || refresh) {
            out.push_back(std::move(message));
        }
    }
    return out;
}

void StageOutput::sendVrchat(const SourceFunction& source) {
    const bool refresh = vrchatRefresh_ <= 0.0;
    if (refresh) {
        vrchatRefresh_ = 1.0;
    }
    const std::vector<OscMessage> messages = composeVrchat(source, refresh);
    if (messages.empty()) {
        return;
    }
    std::vector<OscMessage> chunk;
    size_t bytes = 16;
    auto flush = [this, &chunk, &bytes]() {
        if (!chunk.empty()) {
            const std::vector<unsigned char> packet = encodeOscBundle(chunk);
            if (vrchatSocket_.send(packet.data(), static_cast<int>(packet.size()))) {
                ++vrchatPackets_;
            }
            chunk.clear();
            bytes = 16;
        }
    };
    for (const OscMessage& item : messages) {
        const size_t size = encodeOscMessage(item).size() + 4;
        if (!chunk.empty() && bytes + size > 1400) {
            flush();
        }
        chunk.push_back(item);
        bytes += size;
    }
    flush();
}

void StageOutput::update(double dt, const SourceFunction& source) {
    if (!configured_) {
        return;
    }
    dt = std::max(dt, 0.0);
    computeUniverses(dt, source);
    reopenLost(dt);

    if (dmx_.artnetEnabled && artnetSending()) {
        const double interval = 1.0 / static_cast<double>(dmx_.artnetRate);
        artnetAccumulator_ += dt;
        if (artnetAccumulator_ >= interval) {
            artnetAccumulator_ -= interval;
            if (artnetAccumulator_ >= interval) {
                artnetAccumulator_ = 0.0;
            }
            sendArtnet();
        }
    }

    if (dmx_.sacnEnabled && sacnSending()) {
        const double interval = 1.0 / static_cast<double>(dmx_.artnetRate);
        sacnAccumulator_ += dt;
        if (sacnAccumulator_ >= interval) {
            sacnAccumulator_ -= interval;
            if (sacnAccumulator_ >= interval) {
                sacnAccumulator_ = 0.0;
            }
            sendSacn();
        }
    }

    if (vrchat_.enabled && vrchatSocket_.isOpen()) {
        const double interval = 1.0 / static_cast<double>(vrchat_.rate);
        vrchatAccumulator_ += dt;
        vrchatRefresh_ -= dt;
        if (vrchatAccumulator_ >= interval) {
            vrchatAccumulator_ -= interval;
            if (vrchatAccumulator_ >= interval) {
                vrchatAccumulator_ = 0.0;
            }
            sendVrchat(source);
        }
    }
    updateChat();
}

bool StageOutput::wantsChat() const {
    return vrchat_.chat && !quiet_ && vrchatSocket_.isOpen() && steadySeconds() - chatAskedAt_ >= kChatAskSeconds;
}

void StageOutput::setChat(const std::string& text) {
    chatAskedAt_ = steadySeconds();
    chatText_ = text;
}

void StageOutput::updateChat() {
    if (quiet_ || !vrchatSocket_.isOpen()) {
        return;
    }
    const std::optional<std::string> text = chat_.next(steadySeconds(), vrchat_.chat ? chatText_ : std::string());
    if (text && !sendChat(*text)) {
        chat_.forget();
    }
    if (!vrchat_.enabled && !vrchat_.chat && chat_.shown().empty()) {
        vrchatSocket_.close();
    }
}

bool StageOutput::sendChat(const std::string& text) {
    OscMessage message;
    message.address = "/chatbox/input";
    message.arguments = {OscArgument::fromText(text), OscArgument::fromBool(true), OscArgument::fromBool(false)};
    const std::vector<unsigned char> packet = encodeOscMessage(message);
    if (!vrchatSocket_.send(packet.data(), static_cast<int>(packet.size()))) {
        return false;
    }
    ++vrchatPackets_;
    return true;
}

void StageOutput::clearChat() {
    if (!chat_.shown().empty() && !quiet_ && vrchatSocket_.isOpen()) {
        sendChat(std::string());
    }
    chat_.forget();
}

void StageOutput::stop() {
    closeArtnet();
    closeSacn();
    clearChat();
    vrchatSocket_.close();
    configured_ = false;
}

}
