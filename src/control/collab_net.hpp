#pragma once

#include "core/collab_wire.hpp"
#include "core/stoppable_thread.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nvj::tls {
class Context;
}

namespace nvj::collab {

constexpr size_t kMaxQueuedBytes = 8 * 1024 * 1024;
constexpr size_t kMaxConnections = 32;
constexpr int kConnectTimeoutMs = 3000;

struct NetStats {
    std::uint64_t bytesIn = 0;
    std::uint64_t bytesOut = 0;
    std::uint64_t framesIn = 0;
    std::uint64_t framesOut = 0;
    std::uint64_t accepted = 0;
    std::uint64_t refused = 0;
    std::uint64_t dropped = 0;
    std::uint64_t connectFailures = 0;
    std::uint64_t tlsSessions = 0;
    std::uint64_t tlsFailures = 0;
    std::uint64_t plainLocal = 0;
    std::uint64_t plainRefused = 0;
};

struct Security {
    bool tls = false;
    bool established = false;
    bool failed = false;
    std::string protocol;
    std::string cipher;
    std::string fingerprint;
    std::string error;
};

bool plainAllowed(bool tlsRequired, std::uint32_t address);

class Net {
public:
    Net();
    ~Net();
    Net(const Net&) = delete;
    Net& operator=(const Net&) = delete;

    bool listen(int port, bool allowRemote, std::string& error);
    bool listen(int port, bool allowRemote, std::shared_ptr<tls::Context> tls, std::string& error);
    std::unique_ptr<Link> connect(const std::string& host, int port, std::shared_ptr<tls::Context> tls = nullptr);
    Security clientSecurity() const;
    bool tlsListening() const;
    std::string lastTlsError() const;
    std::vector<std::unique_ptr<Link>> takeAccepted();
    void stop();

    bool listening() const;
    bool remote() const;
    int port() const;
    size_t connections() const;
    NetStats stats() const;
    std::string lastError() const;

    struct State;

private:
    void ensureWorker();

    std::shared_ptr<State> state_;
    StoppableThread thread_;
    bool running_ = false;
};

}
