#pragma once

#include "core/stoppable_thread.hpp"

#include <cstdint>
#include <memory>
#include <string>

namespace nvj::tunnel {

constexpr size_t kBridgeMaxConnections = 16;
constexpr size_t kBridgeMaxMessageBytes = 256 * 1024;
constexpr size_t kBridgeBufferLimit = 1024 * 1024;
constexpr double kBridgeHandshakeSeconds = 5.0;

struct BridgeStats {
    std::uint64_t accepted = 0;
    std::uint64_t relayed = 0;
    std::uint64_t refused = 0;
    std::uint64_t pages = 0;
    std::uint64_t bytesToHost = 0;
    std::uint64_t bytesFromHost = 0;
    size_t active = 0;
};

class WsBridge {
public:
    WsBridge();
    ~WsBridge();
    WsBridge(const WsBridge&) = delete;
    WsBridge& operator=(const WsBridge&) = delete;

    bool start(int listenPort, int targetPort, std::string& error);
    void stop();

    bool running() const;
    int port() const;
    int targetPort() const;
    BridgeStats stats() const;

    struct State;

private:
    std::shared_ptr<State> state_;
    StoppableThread thread_;
};

}
