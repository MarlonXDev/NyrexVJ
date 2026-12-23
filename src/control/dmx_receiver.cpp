#include "control/dmx_receiver.hpp"

#include "control/dmx_map.hpp"

#include <algorithm>

namespace nvj {

namespace {

constexpr int kMaxPackets = 512;
constexpr double kRetrySeconds = 2.0;
constexpr double kRejoinSeconds = 10.0;

std::string sourceText(std::uint32_t address) {
    return std::to_string((address >> 24) & 0xff) + "." + std::to_string((address >> 16) & 0xff) + "." + std::to_string((address >> 8) & 0xff) + "." + std::to_string(address & 0xff);
}

std::uint32_t sacnGroup(int universe) {
    return (239u << 24) | (255u << 16) | static_cast<std::uint32_t>(universe & 0xffff);
}

}

void DmxReceiver::configure(const DmxReceiverConfig& config) {
    if (configured_ && config == config_) {
        return;
    }
    const DmxReceiverConfig before = config_;
    const bool first = !configured_;
    config_ = config;
    configured_ = true;
    table_.prefer(DmxInputKind::ArtNet, config.polledUniverses);
    table_.prefer(DmxInputKind::Sacn, config.sacnUniverses);
    if (first || config.artnet != before.artnet || config.artnetPort != before.artnetPort || config.artnetRemote != before.artnetRemote) {
        artSocket_.close();
        artError_.clear();
        table_.clear();
        if (config.artnet) {
            openArtnet();
        }
    }
    if (first || config.sacn != before.sacn || config.sacnBind != before.sacnBind) {
        sacnSocket_.close();
        sacnError_.clear();
        joined_.clear();
        if (config.sacn) {
            openSacn();
        }
    } else if (config.sacn && config.sacnUniverses != before.sacnUniverses) {
        joinGroups();
    }
    retryAt_ = 0.0;
}

void DmxReceiver::openArtnet() {
    if (!artSocket_.openExclusive(config_.artnetPort, config_.artnetRemote, artError_) && config_.artnetPort >= 1 && config_.artnetPort <= 65535) {
        artError_ = "The Art-Net port is in use by another program, for example HNode or QLC+. Close that program or choose another port here and in the light program.";
    }
}

void DmxReceiver::openSacn() {
    if (!sacnSocket_.openShared(kSacnPort, sacnError_)) {
        sacnError_ = "The sACN port 5568 is in use by another program that does not share it.";
        return;
    }
    joinGroups();
}

void DmxReceiver::joinGroups() {
    std::vector<std::uint32_t> wanted;
    for (const int universe : config_.sacnUniverses) {
        const std::uint32_t group = sacnGroup(universe);
        if (universe >= 1 && universe <= 63999 && std::find(wanted.begin(), wanted.end(), group) == wanted.end()) {
            wanted.push_back(group);
        }
    }
    for (const std::uint32_t group : joined_) {
        if (std::find(wanted.begin(), wanted.end(), group) == wanted.end()) {
            sacnSocket_.leaveGroup(group, config_.sacnBind);
        }
    }
    std::vector<std::uint32_t> kept;
    bool failed = false;
    for (const std::uint32_t group : wanted) {
        if (std::find(joined_.begin(), joined_.end(), group) != joined_.end() || sacnSocket_.joinGroup(group, config_.sacnBind)) {
            kept.push_back(group);
        } else {
            failed = true;
        }
    }
    joined_ = std::move(kept);
    sacnError_ = failed ? "The network card does not accept sACN multicast. Packets sent straight to this computer still arrive." : std::string();
}

void DmxReceiver::keepGroups(double now) {
    if (joinAt_ <= 0.0 || now < joinAt_ - kRejoinSeconds) {
        joinAt_ = now + kRejoinSeconds;
        sacnHeard_ = now;
    }
    if (now < joinAt_) {
        return;
    }
    joinAt_ = now + kRejoinSeconds;
    if (now - sacnHeard_ < kRejoinSeconds) {
        return;
    }
    for (const std::uint32_t group : joined_) {
        sacnSocket_.leaveGroup(group, config_.sacnBind);
    }
    joined_.clear();
    joinGroups();
}

void DmxReceiver::close() {
    artSocket_.close();
    sacnSocket_.close();
    joined_.clear();
    table_.clear();
    configured_ = false;
}

void DmxReceiver::answerPoll(std::uint32_t address, std::uint16_t port) {
    ++polls_;
    for (const std::vector<std::uint8_t>& reply : buildArtPollReplies(UdpSocket::localAddressTowards(address), "NyrexVJ", "NyrexVJ DMX input", config_.polledUniverses)) {
        artSocket_.sendTo(address, port, reply.data(), static_cast<int>(reply.size()));
    }
}

bool DmxReceiver::sentHere(std::uint32_t address, std::uint16_t port) {
    if (std::find(ownPorts_.begin(), ownPorts_.end(), static_cast<int>(port)) == ownPorts_.end()) {
        return false;
    }
    if (address != ownAddress_ && UdpSocket::localAddressTowards(address) == address) {
        ownAddress_ = address;
    }
    return address == ownAddress_;
}

void DmxReceiver::readArtnet(double now, const ArtHandler& handler) {
    unsigned char buffer[1024];
    std::uint32_t address = 0;
    std::uint16_t port = 0;
    for (int packets = 0; packets < kMaxPackets; ++packets) {
        const int received = artSocket_.receiveFrom(buffer, static_cast<int>(sizeof(buffer)), address, port);
        if (received <= 0) {
            break;
        }
        if (sentHere(address, port)) {
            continue;
        }
        ArtDmxFrame frame;
        if (parseArtDmx(buffer, static_cast<size_t>(received), frame)) {
            ++artPackets_;
            DmxPacket packet;
            packet.kind = DmxInputKind::ArtNet;
            packet.universe = frame.universe;
            packet.sequence = frame.sequence;
            packet.source = sourceText(address);
            packet.name = packet.source;
            packet.data = frame.data;
            packet.length = frame.length;
            table_.store(packet, now);
            if (handler) {
                handler(buffer, static_cast<size_t>(received));
            }
        } else if (isArtPoll(buffer, static_cast<size_t>(received))) {
            answerPoll(address, port);
        } else {
            ++rejected_;
        }
    }
}

void DmxReceiver::readSacn(double now) {
    unsigned char buffer[1024];
    std::uint32_t address = 0;
    std::uint16_t port = 0;
    for (int packets = 0; packets < kMaxPackets; ++packets) {
        const int received = sacnSocket_.receiveFrom(buffer, static_cast<int>(sizeof(buffer)), address, port);
        if (received <= 0) {
            break;
        }
        SacnFrame frame;
        if (!parseSacn(buffer, static_cast<size_t>(received), frame)) {
            ++rejected_;
            continue;
        }
        if (frame.preview || frame.cid == ownCid_) {
            continue;
        }
        ++sacnPackets_;
        sacnHeard_ = now;
        DmxPacket packet;
        packet.kind = DmxInputKind::Sacn;
        packet.universe = frame.universe;
        packet.sequence = frame.sequence;
        packet.priority = frame.priority;
        packet.terminated = frame.terminated;
        packet.source.assign(reinterpret_cast<const char*>(frame.cid.data()), frame.cid.size());
        packet.name = frame.name.empty() ? sourceText(address) : frame.name;
        packet.data = frame.data;
        packet.length = frame.length;
        table_.store(packet, now);
    }
}

void DmxReceiver::update(double now, const ArtHandler& handler) {
    if ((config_.artnet && !artSocket_.isOpen()) || (config_.sacn && !sacnSocket_.isOpen())) {
        if (retryAt_ <= 0.0 || now < retryAt_ - kRetrySeconds) {
            retryAt_ = now + kRetrySeconds;
        } else if (now >= retryAt_) {
            retryAt_ = now + kRetrySeconds;
            if (config_.artnet && !artSocket_.isOpen()) {
                artError_.clear();
                openArtnet();
            }
            if (config_.sacn && !sacnSocket_.isOpen()) {
                sacnError_.clear();
                openSacn();
            }
        }
    }
    if (artSocket_.isOpen()) {
        readArtnet(now, handler);
    }
    if (sacnSocket_.isOpen()) {
        readSacn(now);
        keepGroups(now);
    }
    table_.update(now);
}

}
