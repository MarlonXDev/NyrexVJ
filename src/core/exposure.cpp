#include "core/exposure.hpp"

#include <algorithm>

namespace nvj {
namespace exposure {

namespace {

void add(std::vector<Entry>& out, const Listener& listener, Channel channel, Protection protection, bool webSocket) {
    if (!listener.listening || !listener.forOthers) {
        return;
    }
    Entry entry;
    entry.channel = channel;
    entry.port = listener.port;
    entry.protection = protection;
    entry.webSocket = webSocket;
    entry.encrypted = channel == Channel::CollaborationTunnel;
    out.push_back(entry);
}

}

std::vector<Entry> reachableFromOthers(const Input& input) {
    std::vector<Entry> out;
    add(out, input.web, Channel::WebInterface, Protection::Token, input.webSocket);
    add(out, input.collaboration, Channel::Collaboration, Protection::SignedFrames, false);
    add(out, input.sync, Channel::NetworkSync, Protection::SignedFrames, false);
    add(out, input.osc, Channel::OscInput, Protection::None, false);
    add(out, input.dmx, Channel::DmxInput, Protection::None, false);
    add(out, input.sacn, Channel::SacnInput, Protection::None, false);
    add(out, input.motion, Channel::MotionInput, Protection::None, false);
    add(out, input.tunnel, Channel::CollaborationTunnel, Protection::SignedFrames, false);
    return out;
}

bool anyUnencrypted(const std::vector<Entry>& entries) {
    return std::any_of(entries.begin(), entries.end(), [](const Entry& entry) { return !entry.encrypted; });
}

}
}
