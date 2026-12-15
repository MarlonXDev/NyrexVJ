#include "control/stage_out.hpp"

#include "core/stage_toolkit.hpp"

#include <algorithm>
#include <cmath>
#include <random>

namespace nvj {

void StageOutput::configure(const DmxConfig& dmxIn, const VrchatConfig& vrchatIn) {
    DmxConfig dmx = dmxIn;
    VrchatConfig vrchat = vrchatIn;
    normalizeDmx(dmx);
    normalizeVrchat(vrchat);
    if (configured_ && dmx == dmx_ && vrchat == vrchat_) {
        return;
    }
    const bool sacnChanged = !configured_ || !sacnSockets_[0].isOpen() || dmx.sacnEnabled != dmx_.sacnEnabled || dmx.sacnMulticast != dmx_.sacnMulticast || dmx.sacnHost != dmx_.sacnHost || dmx.sacnFirstUniverse != dmx_.sacnFirstUniverse || dmx.sacnBind != dmx_.sacnBind;
    const bool artnetTargetChanged = !configured_ || !artnetSocket_.isOpen() || dmx.artnetHost != dmx_.artnetHost || dmx.artnetPort != dmx_.artnetPort || dmx.artnetEnabled != dmx_.artnetEnabled || dmx.artnetBind != dmx_.artnetBind;
    const bool vrchatTargetChanged = !configured_ || !vrchatSocket_.isOpen() || vrchat.host != vrchat_.host || vrchat.port != vrchat_.port || vrchat.enabled != vrchat_.enabled;
    const bool paramsChanged = !configured_ || vrchat.params != vrchat_.params;
    dmx_ = dmx;
    vrchat_ = vrchat;
    configured_ = true;

    if (!dmx_.artnetEnabled) {
        artnetSocket_.close();
        artnetError_.clear();
    } else if (artnetTargetChanged) {
        artnetSocket_.close();
        artnetError_.clear();
        if (!validStageHost(dmx_.artnetHost)) {
            artnetError_ = "The Art-Net address must be an IPv4 address or localhost";
        } else {
            std::string error;
            if (!artnetSocket_.connectFrom(dmx_.artnetHost, dmx_.artnetPort, dmx_.artnetBind, error)) {
                artnetError_ = error;
            }
        }
        artnetAccumulator_ = 0.0;
    }

    if (!dmx_.sacnEnabled) {
        for (UdpSocket& socket : sacnSockets_) {
            socket.close();
        }
        sacnError_.clear();
    } else if (sacnChanged) {
        sacnError_.clear();
        if (!dmx_.sacnMulticast && !validStageHost(dmx_.sacnHost)) {
            sacnError_ = "The sACN address must be an IPv4 address or localhost";
            for (UdpSocket& socket : sacnSockets_) {
                socket.close();
            }
        } else {
            for (int u = 0; u < kDmxUniverses; ++u) {
                UdpSocket& socket = sacnSockets_[u];
                socket.close();
                const std::string host = dmx_.sacnMulticast ? sacnMulticastHost(sacnUniverse(dmx_, u)) : dmx_.sacnHost;
                std::string error;
                if (!socket.connectFrom(host, kSacnPort, dmx_.sacnBind, error) && sacnError_.empty()) {
                    sacnError_ = error;
                }
            }
        }
        if (cid_[0] == 0 && cid_[1] == 0) {
            std::random_device device;
            for (std::uint8_t& byte : cid_) {
                byte = static_cast<std::uint8_t>(device() & 0xff);
            }
            cid_[6] = static_cast<std::uint8_t>((cid_[6] & 0x0f) | 0x40);
            cid_[8] = static_cast<std::uint8_t>((cid_[8] & 0x3f) | 0x80);
        }
        sacnAccumulator_ = 0.0;
    }

    if (!vrchat_.enabled) {
        vrchatSocket_.close();
        vrchatError_.clear();
    } else if (vrchatTargetChanged) {
        vrchatSocket_.close();
        vrchatError_.clear();
        if (!validStageHost(vrchat_.host)) {
            vrchatError_ = "The VRChat address must be an IPv4 address or localhost";
        } else {
            std::string error;
            if (!vrchatSocket_.connectTo(vrchat_.host, vrchat_.port, error)) {
                vrchatError_ = error;
            }
        }
        vrchatAccumulator_ = 0.0;
        vrchatRefresh_ = 0.0;
    }
    if (paramsChanged || vrchatTargetChanged) {
        memory_.assign(vrchat_.params.size(), Memory{});
        vrchatRefresh_ = 0.0;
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
    return std::any_of(dmx_.lanes.begin(), dmx_.lanes.end(), [index](const DmxLane& lane) { return lane.universe - 1 == index; });
}

void StageOutput::computeUniverses(double dt, const SourceFunction& source) {
    switch (test_) {
    case StageTest::Full:
        fillDmxFull(universes_);
        break;
    case StageTest::Ramp:
        fillDmxRamp(universes_);
        break;
    case StageTest::Chase:
        chaseClock_ += std::max(dt, 0.0);
        fillDmxChase(universes_, static_cast<int>(chaseClock_ * 24.0), kDmxChannels);
        break;
    case StageTest::Single:
        fillDmxSingle(universes_, testParams_.universe, testParams_.channel, testParams_.value);
        break;
    case StageTest::Sector:
        fillDmxSector(universes_, testParams_.sector, dmx_.stripPadUniverses, testParams_.value);
        break;
    case StageTest::Corners:
        fillDmxCorners(universes_, dmx_.stripPadUniverses, testParams_.value);
        break;
    case StageTest::Off:
        computeDmx(dmx_, source, universes_);
        break;
    }
    renderVrslGrid(universes_, dmx_.stripPadUniverses, grid_.data());
}

void StageOutput::sendArtnet() {
    for (int u = 0; u < kDmxUniverses; ++u) {
        if (!universeUsed(u)) {
            continue;
        }
        sequence_[u] = static_cast<std::uint8_t>(sequence_[u] == 255 ? 1 : sequence_[u] + 1);
        const std::vector<std::uint8_t> packet = artnetDmxPacket(artnetUniverse(dmx_, u), sequence_[u], universes_[static_cast<size_t>(u)].data(), kDmxChannels);
        if (artnetSocket_.send(packet.data(), static_cast<int>(packet.size()))) {
            ++artnetPackets_;
        }
    }
    if (dmx_.artSync) {
        const std::vector<std::uint8_t> sync = artSyncPacket();
        artnetSocket_.send(sync.data(), static_cast<int>(sync.size()));
    }
}

void StageOutput::sendSacn() {
    for (int u = 0; u < kDmxUniverses; ++u) {
        if (!universeUsed(u)) {
            continue;
        }
        if (!sacnSockets_[u].isOpen()) {
            continue;
        }
        const int universe = sacnUniverse(dmx_, u);
        sacnSequence_[u] = static_cast<std::uint8_t>(sacnSequence_[u] + 1);
        const std::vector<std::uint8_t> packet = sacnDataPacket(universe, sacnSequence_[u], dmx_.sacnPriority, cid_, "NyrexVJ", universes_[static_cast<size_t>(u)].data(), kDmxChannels);
        if (sacnSockets_[u].send(packet.data(), static_cast<int>(packet.size()))) {
            ++sacnPackets_;
        }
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

    if (dmx_.artnetEnabled && artnetSocket_.isOpen()) {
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

    if (dmx_.sacnEnabled && sacnSockets_[0].isOpen()) {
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
}

void StageOutput::stop() {
    artnetSocket_.close();
    vrchatSocket_.close();
    for (UdpSocket& socket : sacnSockets_) {
        socket.close();
    }
}

}
