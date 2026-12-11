#include "control/stage_probe.hpp"

#include "control/osc.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace nvj {

namespace {

std::string safeLine(const std::string& text, size_t limit) {
    std::string out;
    for (const char c : text) {
        if (out.size() >= limit) {
            break;
        }
        const unsigned char u = static_cast<unsigned char>(c);
        out.push_back(u >= 0x20 && u < 0x7f ? c : '?');
    }
    return out;
}

std::string argumentText(const OscMessage& message) {
    if (message.arguments.empty()) {
        return std::string();
    }
    const OscArgument& argument = message.arguments.front();
    char text[48];
    switch (argument.type) {
    case OscArgument::Type::Float:
        std::snprintf(text, sizeof(text), "%.3f", static_cast<double>(argument.number));
        return text;
    case OscArgument::Type::Int:
        std::snprintf(text, sizeof(text), "%d", static_cast<int>(std::lround(argument.number)));
        return text;
    case OscArgument::Type::True:
        return "true";
    case OscArgument::Type::False:
        return "false";
    case OscArgument::Type::Nil:
        return "nil";
    case OscArgument::Type::Text:
        return safeLine(argument.text, 64);
    case OscArgument::Type::Color:
        std::snprintf(text, sizeof(text), "rgba %.2f %.2f %.2f %.2f", static_cast<double>(argument.rgba[0]), static_cast<double>(argument.rgba[1]), static_cast<double>(argument.rgba[2]), static_cast<double>(argument.rgba[3]));
        return text;
    }
    return std::string();
}

}

void StageProbe::clear() {
    cancel();
    result_ = NetProbeResult{};
}

void StageProbe::cancel() {
    if (result_.state == NetProbeState::Running) {
        result_.state = NetProbeState::Done;
        result_.message = "Stopped";
    }
    socket_.close();
}

void StageProbe::finish(const std::string& message) {
    result_.state = NetProbeState::Done;
    result_.message = message;
    socket_.close();
}

bool StageProbe::startArtPoll(const std::string& host, int port, std::string& error) {
    if (running()) {
        error = "Another test is running";
        return false;
    }
    if (!validStageHost(host) || isBroadcastHost(host)) {
        error = "Polling needs the address of one node, not a broadcast address";
        return false;
    }
    if (port < 1 || port > 65535) {
        error = "The port must be between 1 and 65535";
        return false;
    }
    if (clock_ - lastPoll_ < kProbeMinGap) {
        error = "Please wait a moment before the next poll";
        return false;
    }
    std::uint32_t address = 0;
    if (!UdpSocket::parseIpv4(host, address)) {
        error = "The address must be an IPv4 address or localhost";
        return false;
    }
    result_ = NetProbeResult{};
    result_.kind = NetProbeKind::ArtPoll;
    result_.target = host + ":" + std::to_string(port);
    socket_.close();
    std::string openError;
    if (socket_.openShared(kArtNetPort, openError)) {
        result_.sharedPort = true;
        result_.listenPort = kArtNetPort;
    } else {
        bool opened = false;
        for (int candidate = kProbeFallbackFirst; candidate < kProbeFallbackFirst + kProbeFallbackCount && !opened; ++candidate) {
            std::string fallbackError;
            opened = socket_.open(candidate, true, fallbackError);
            result_.listenPort = candidate;
        }
        if (!opened) {
            result_.listenPort = 0;
            result_.state = NetProbeState::Failed;
            result_.message = "No port to listen for replies could be opened";
            error = result_.message;
            return false;
        }
    }
    const std::vector<std::uint8_t> packet = artPollPacket();
    lastPoll_ = clock_;
    if (!socket_.sendTo(address, static_cast<std::uint16_t>(port), packet.data(), static_cast<int>(packet.size()))) {
        socket_.close();
        result_.state = NetProbeState::Failed;
        result_.message = "The poll could not be sent";
        error = result_.message;
        return false;
    }
    ++pollsSent_;
    pollTarget_ = address;
    result_.state = NetProbeState::Running;
    result_.limit = kArtPollWait;
    result_.message = result_.sharedPort ? "Waiting for replies" : "Port 6454 is in use by another program. Waiting for replies on another port, nodes answer to 6454 and may not be seen";
    return true;
}

bool StageProbe::startArtDiscovery(const std::string& host, int port, std::string& error) {
    if (running()) {
        error = "Another test is running";
        return false;
    }
    if (!isBroadcastHost(host)) {
        error = "A search needs a broadcast address that ends in .255";
        return false;
    }
    if (port < 1 || port > 65535) {
        error = "The port must be between 1 and 65535";
        return false;
    }
    if (clock_ - lastPoll_ < kProbeMinGap) {
        error = "Please wait a moment before the next poll";
        return false;
    }
    std::uint32_t address = 0;
    if (!UdpSocket::parseIpv4(host, address)) {
        error = "The address must be an IPv4 address or localhost";
        return false;
    }
    result_ = NetProbeResult{};
    result_.kind = NetProbeKind::ArtPoll;
    result_.discovery = true;
    result_.target = host + ":" + std::to_string(port);
    socket_.close();
    std::string openError;
    if (socket_.openShared(kArtNetPort, openError)) {
        result_.sharedPort = true;
        result_.listenPort = kArtNetPort;
    } else {
        bool opened = false;
        for (int candidate = kProbeFallbackFirst; candidate < kProbeFallbackFirst + kProbeFallbackCount && !opened; ++candidate) {
            std::string fallbackError;
            opened = socket_.open(candidate, true, fallbackError);
            result_.listenPort = candidate;
        }
        if (!opened) {
            result_.listenPort = 0;
            result_.state = NetProbeState::Failed;
            result_.message = "No port to listen for replies could be opened";
            error = result_.message;
            return false;
        }
    }
    if (!socket_.allowBroadcast()) {
        socket_.close();
        result_.state = NetProbeState::Failed;
        result_.message = "This network does not allow broadcast packets";
        error = result_.message;
        return false;
    }
    const std::vector<std::uint8_t> packet = artPollPacket();
    lastPoll_ = clock_;
    if (!socket_.sendTo(address, static_cast<std::uint16_t>(port), packet.data(), static_cast<int>(packet.size()))) {
        socket_.close();
        result_.state = NetProbeState::Failed;
        result_.message = "The poll could not be sent";
        error = result_.message;
        return false;
    }
    ++pollsSent_;
    pollTarget_ = 0;
    result_.state = NetProbeState::Running;
    result_.limit = kArtPollWait;
    result_.message = result_.sharedPort ? "Waiting for replies" : "Port 6454 is in use by another program. Waiting for replies on another port, nodes answer to 6454 and may not be seen";
    return true;
}

bool StageProbe::startVrchatListen(int port, bool allowRemote, double seconds, std::string& error) {
    if (running()) {
        error = "Another test is running";
        return false;
    }
    if (port < 1 || port > 65535) {
        error = "The port must be between 1 and 65535";
        return false;
    }
    result_ = NetProbeResult{};
    result_.kind = NetProbeKind::VrchatListen;
    result_.target = std::to_string(port);
    result_.listenPort = port;
    socket_.close();
    std::string openError;
    if (!socket_.openExclusive(port, allowRemote, openError)) {
        result_.state = NetProbeState::Failed;
        result_.message = "The port is already in use by another program";
        error = result_.message;
        return false;
    }
    result_.state = NetProbeState::Running;
    result_.limit = std::clamp(seconds, kVrchatListenMin, kVrchatListenMax);
    result_.message = "Listening";
    return true;
}

bool StageProbe::sendOscTest(const std::string& host, int port, const std::string& name, float value, std::string& error) {
    if (!validStageHost(host)) {
        error = "The address must be an IPv4 address or localhost";
        return false;
    }
    if (port < 1 || port > 65535) {
        error = "The port must be between 1 and 65535";
        return false;
    }
    if (!validVrchatName(name)) {
        error = "Invalid name";
        return false;
    }
    if (clock_ - lastTest_ < kOscTestGap) {
        error = "Please wait a moment before the next test value";
        return false;
    }
    OscMessage message;
    message.address = vrchatAddress(name);
    message.arguments.push_back(OscArgument::fromFloat(std::clamp(std::isfinite(value) ? value : 0.0f, 0.0f, 1.0f)));
    const std::vector<unsigned char> packet = encodeOscMessage(message);
    UdpSocket socket;
    std::string connectError;
    if (!socket.connectTo(host, port, connectError)) {
        error = connectError.empty() ? std::string("The test value could not be sent") : connectError;
        return false;
    }
    lastTest_ = clock_;
    if (!socket.send(packet.data(), static_cast<int>(packet.size()))) {
        error = "The test value could not be sent";
        return false;
    }
    ++testsSent_;
    return true;
}

bool StageProbe::seenAddress(const std::string& address) const {
    return std::any_of(result_.seen.begin(), result_.seen.end(), [&address](const VrchatSeen& item) { return item.address == address; });
}

void StageProbe::readPoll() {
    unsigned char buffer[2048];
    for (int i = 0; i < kProbeDatagramsPerUpdate; ++i) {
        std::uint32_t from = 0;
        std::uint16_t fromPort = 0;
        const int count = socket_.receiveFrom(buffer, static_cast<int>(sizeof(buffer)), from, fromPort);
        if (count <= 0) {
            return;
        }
        ++result_.packets;
        ArtNodeInfo node;
        if (!parseArtPollReply(buffer, static_cast<size_t>(count), node)) {
            ++result_.ignored;
            continue;
        }
        if (from == pollTarget_) {
            result_.targetReplied = true;
        }
        const auto same = std::find_if(result_.nodes.begin(), result_.nodes.end(), [&node](const ArtNodeInfo& other) { return other.ip == node.ip; });
        if (same != result_.nodes.end()) {
            for (const int universe : node.outputs) {
                if (std::find(same->outputs.begin(), same->outputs.end(), universe) == same->outputs.end()) {
                    same->outputs.push_back(universe);
                }
            }
            for (const int universe : node.inputs) {
                if (std::find(same->inputs.begin(), same->inputs.end(), universe) == same->inputs.end()) {
                    same->inputs.push_back(universe);
                }
            }
            continue;
        }
        if (result_.nodes.size() < kProbeMaxNodes) {
            result_.nodes.push_back(node);
        } else {
            ++result_.ignored;
        }
    }
}

void StageProbe::readVrchat() {
    unsigned char buffer[2048];
    for (int i = 0; i < kProbeDatagramsPerUpdate; ++i) {
        std::uint32_t from = 0;
        std::uint16_t fromPort = 0;
        const int count = socket_.receiveFrom(buffer, static_cast<int>(sizeof(buffer)), from, fromPort);
        if (count <= 0) {
            return;
        }
        ++result_.packets;
        std::vector<OscMessage> messages;
        if (!parseOscPacket(buffer, static_cast<size_t>(count), messages)) {
            ++result_.ignored;
            continue;
        }
        for (const OscMessage& message : messages) {
            ++result_.messages;
            const std::string address = safeLine(message.address, 128);
            if (address == "/avatar/change" && !message.arguments.empty() && message.arguments.front().type == OscArgument::Type::Text) {
                result_.avatar = safeLine(message.arguments.front().text, 80);
            }
            auto it = std::find_if(result_.seen.begin(), result_.seen.end(), [&address](const VrchatSeen& item) { return item.address == address; });
            if (it == result_.seen.end()) {
                if (result_.seen.size() >= kProbeMaxAddresses) {
                    ++result_.ignored;
                    continue;
                }
                VrchatSeen item;
                item.address = address;
                result_.seen.push_back(item);
                it = result_.seen.end() - 1;
            }
            ++it->count;
            it->value = argumentText(message);
            it->lastAt = result_.elapsed;
        }
    }
}

void StageProbe::update(double dt) {
    dt = std::max(dt, 0.0);
    clock_ += dt;
    if (!running()) {
        return;
    }
    if (result_.kind == NetProbeKind::ArtPoll) {
        readPoll();
    } else if (result_.kind == NetProbeKind::VrchatListen) {
        readVrchat();
    }
    result_.elapsed += dt;
    if (result_.elapsed < result_.limit) {
        return;
    }
    if (result_.kind == NetProbeKind::ArtPoll) {
        finish(result_.nodes.empty() ? "No reply within 3 seconds" : "Replies received");
    } else {
        finish(result_.messages == 0 ? "Nothing received" : "Messages received");
    }
}

}
