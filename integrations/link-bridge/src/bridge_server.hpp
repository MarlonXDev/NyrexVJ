#pragma once

#include "link_backend.hpp"
#include "nyrexvj_link_ipc.h"

#include <atomic>
#include <functional>
#include <memory>
#include <string>

namespace linkbridge {

struct ServerOptions {
    int port = static_cast<int>(NVJ_LINK_IPC_DEFAULT_PORT);
    double quantum = 4.0;
    bool allowTempo = false;
    bool startStop = false;
    double publishHz = static_cast<double>(NVJ_LINK_IPC_STATE_RATE_HZ);
    double clientSilenceSeconds = 5.0;
    double helloSeconds = 2.0;
};

struct ServerStats {
    std::atomic<unsigned long long> accepted{0};
    std::atomic<unsigned long long> refusedBusy{0};
    std::atomic<unsigned long long> handshakes{0};
    std::atomic<unsigned long long> statesSent{0};
    std::atomic<unsigned long long> statesSkipped{0};
    std::atomic<unsigned long long> tempoApplied{0};
    std::atomic<unsigned long long> tempoRejected{0};
    std::atomic<unsigned long long> transportApplied{0};
    std::atomic<unsigned long long> transportRejected{0};
    std::atomic<unsigned long long> quantumChanges{0};
    std::atomic<unsigned long long> protocolDrops{0};
    std::atomic<unsigned long long> timeoutDrops{0};
    std::atomic<unsigned long long> floodDrops{0};
};

class BridgeServer {
public:
    BridgeServer(LinkBackend& backend, ServerOptions options, std::function<void(const std::string&)> log = {});
    ~BridgeServer();
    BridgeServer(const BridgeServer&) = delete;
    BridgeServer& operator=(const BridgeServer&) = delete;

    bool start(std::string& error);
    void stop();
    int port() const;
    bool clientConnected() const;
    const ServerStats& stats() const;

    struct Impl;

private:
    std::unique_ptr<Impl> impl_;
};

}
