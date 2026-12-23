#pragma once

#include <vector>

namespace nvj {
namespace exposure {

enum class Channel { WebInterface, Collaboration, NetworkSync, OscInput, DmxInput, SacnInput, MotionInput, CollaborationTunnel };
enum class Protection { None, Token, SignedFrames };

struct Listener {
    bool listening = false;
    bool forOthers = false;
    int port = 0;
};

struct Input {
    Listener web;
    bool webSocket = false;
    Listener collaboration;
    Listener sync;
    Listener osc;
    Listener dmx;
    Listener sacn;
    Listener motion;
    Listener tunnel;
};

struct Entry {
    Channel channel = Channel::WebInterface;
    int port = 0;
    Protection protection = Protection::None;
    bool encrypted = false;
    bool webSocket = false;
};

std::vector<Entry> reachableFromOthers(const Input& input);
bool anyUnencrypted(const std::vector<Entry>& entries);

}
}
