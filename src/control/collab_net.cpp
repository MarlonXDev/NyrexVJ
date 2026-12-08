#include "control/collab_net.hpp"

#include "control/tcp_socket.hpp"
#include "control/tls_session.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <deque>
#include <mutex>
#include <thread>

namespace nvj::collab {

namespace {

constexpr size_t kFrameSlack = 1024;
constexpr size_t kReadChunk = 64 * 1024;
constexpr size_t kWriteChunk = 256 * 1024;
constexpr double kCloseGraceSeconds = 1.5;

double nowSeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

}

struct Conn {
    std::mutex mutex;
    std::deque<std::string> inbox;
    size_t inboxBytes = 0;
    std::deque<std::string> outbox;
    size_t outboxBytes = 0;
    bool closeRequested = false;
    bool dead = false;
    std::uint32_t address = 0;

    std::unique_ptr<TcpConnection> socket;
    std::string readBuffer;
    std::string writeBuffer;
    size_t writeOffset = 0;
    double closeStarted = 0.0;
    bool connecting = false;
    std::string host;
    int port = 0;

    bool serverSide = false;
    bool sniffed = false;
    std::shared_ptr<tls::Context> clientTls;
    std::unique_ptr<tls::Session> tls;
    std::string cipherOut;
    size_t cipherOffset = 0;
    bool securityPublished = false;
    Security security;
};

struct Net::State {
    std::mutex mutex;
    std::vector<std::shared_ptr<Conn>> conns;
    std::vector<std::shared_ptr<Conn>> accepted;
    std::unique_ptr<TcpListener> listener;
    std::atomic<bool> stop{false};
    std::atomic<std::uint64_t> bytesIn{0};
    std::atomic<std::uint64_t> bytesOut{0};
    std::atomic<std::uint64_t> framesIn{0};
    std::atomic<std::uint64_t> framesOut{0};
    std::atomic<std::uint64_t> acceptedCount{0};
    std::atomic<std::uint64_t> refused{0};
    std::atomic<std::uint64_t> dropped{0};
    std::atomic<std::uint64_t> connectFailures{0};
    std::string error;
    std::string tlsError;
    int port = 0;
    bool remote = false;
    std::shared_ptr<tls::Context> serverTls;
    std::weak_ptr<Conn> lastClient;
    std::atomic<std::uint64_t> tlsSessions{0};
    std::atomic<std::uint64_t> tlsFailures{0};
    std::atomic<std::uint64_t> plainLocal{0};
    std::atomic<std::uint64_t> plainRefused{0};
};

namespace {

class TcpLink : public Link {
public:
    explicit TcpLink(std::shared_ptr<Conn> conn) : conn_(std::move(conn)) {}

    ~TcpLink() override {
        close();
    }

    bool send(const std::string& payload) override {
        std::lock_guard<std::mutex> lock(conn_->mutex);
        if (conn_->dead || conn_->closeRequested || payload.size() > kMaxFrameBytes + kFrameSlack) {
            return false;
        }
        if (conn_->outboxBytes + payload.size() > kMaxQueuedBytes) {
            conn_->dead = true;
            return false;
        }
        conn_->outbox.push_back(payload);
        conn_->outboxBytes += payload.size();
        return true;
    }

    bool receive(std::string& payload) override {
        std::lock_guard<std::mutex> lock(conn_->mutex);
        if (conn_->inbox.empty()) {
            return false;
        }
        payload = std::move(conn_->inbox.front());
        conn_->inbox.pop_front();
        conn_->inboxBytes -= std::min(conn_->inboxBytes, payload.size());
        return true;
    }

    bool open() const override {
        std::lock_guard<std::mutex> lock(conn_->mutex);
        return !(conn_->dead && conn_->inbox.empty());
    }

    void close() override {
        std::lock_guard<std::mutex> lock(conn_->mutex);
        conn_->closeRequested = true;
    }

    std::uint32_t address() const override {
        std::lock_guard<std::mutex> lock(conn_->mutex);
        return conn_->address;
    }

private:
    std::shared_ptr<Conn> conn_;
};

void markDead(Conn& conn) {
    std::lock_guard<std::mutex> lock(conn.mutex);
    conn.dead = true;
    conn.outbox.clear();
    conn.outboxBytes = 0;
}

void publishSecurity(Net::State& state, Conn& conn) {
    if (!conn.tls) {
        return;
    }
    const tls::State now = conn.tls->state();
    if (now == tls::State::Handshake) {
        return;
    }
    bool first = false;
    {
        std::lock_guard<std::mutex> lock(conn.mutex);
        if (conn.securityPublished && !(now == tls::State::Failed && !conn.security.failed)) {
            return;
        }
        first = !conn.securityPublished;
        conn.securityPublished = true;
        conn.security.tls = true;
        conn.security.established = now == tls::State::Established;
        conn.security.failed = now == tls::State::Failed;
        conn.security.protocol = conn.tls->protocol();
        conn.security.cipher = conn.tls->cipher();
        conn.security.fingerprint = conn.tls->peerFingerprint();
        conn.security.error = conn.tls->error();
    }
    if (now == tls::State::Established && first) {
        ++state.tlsSessions;
    } else if (now == tls::State::Failed) {
        ++state.tlsFailures;
        std::lock_guard<std::mutex> lock(state.mutex);
        state.tlsError = conn.tls->error();
    }
}

bool takeRaw(Net::State& state, Conn& conn, const char* data, size_t size) {
    if (conn.serverSide && state.serverTls && !conn.sniffed) {
        conn.sniffed = true;
        if (tls::looksLikeTlsHello(data, size)) {
            std::string error;
            conn.tls = tls::Session::server(state.serverTls, error);
            if (!conn.tls) {
                std::lock_guard<std::mutex> lock(state.mutex);
                state.tlsError = error;
                return false;
            }
        } else if (plainAllowed(true, conn.address)) {
            ++state.plainLocal;
        } else {
            ++state.plainRefused;
            return false;
        }
    }
    if (!conn.tls) {
        conn.readBuffer.append(data, size);
        return true;
    }
    const bool fed = conn.tls->feed(data, size);
    char plain[kReadChunk];
    while (fed) {
        const int got = conn.tls->read(plain, static_cast<int>(sizeof(plain)));
        if (got <= 0) {
            break;
        }
        conn.readBuffer.append(plain, static_cast<size_t>(got));
    }
    publishSecurity(state, conn);
    return conn.tls->state() != tls::State::Failed && conn.tls->state() != tls::State::Closed;
}

bool readConn(Net::State& state, Conn& conn) {
    char buffer[kReadChunk];
    bool closed = false;
    for (int round = 0; round < 4; ++round) {
        const int got = conn.socket->receive(buffer, static_cast<int>(sizeof(buffer)));
        if (got < 0) {
            closed = true;
            break;
        }
        if (got == 0) {
            break;
        }
        state.bytesIn += static_cast<std::uint64_t>(got);
        if (!takeRaw(state, conn, buffer, static_cast<size_t>(got))) {
            return false;
        }
    }
    while (conn.readBuffer.size() >= 4) {
        const unsigned char* head = reinterpret_cast<const unsigned char*>(conn.readBuffer.data());
        const size_t length = (static_cast<size_t>(head[0]) << 24) | (static_cast<size_t>(head[1]) << 16) | (static_cast<size_t>(head[2]) << 8) | static_cast<size_t>(head[3]);
        if (length > kMaxFrameBytes + kFrameSlack) {
            return false;
        }
        if (conn.readBuffer.size() < 4 + length) {
            break;
        }
        std::string frame = conn.readBuffer.substr(4, length);
        conn.readBuffer.erase(0, 4 + length);
        std::lock_guard<std::mutex> lock(conn.mutex);
        if (conn.inboxBytes + frame.size() > kMaxQueuedBytes) {
            return false;
        }
        conn.inboxBytes += frame.size();
        conn.inbox.push_back(std::move(frame));
        ++state.framesIn;
    }
    return !closed;
}

bool writeConn(Net::State& state, Conn& conn) {
    if (conn.writeOffset >= conn.writeBuffer.size()) {
        conn.writeBuffer.clear();
        conn.writeOffset = 0;
        std::lock_guard<std::mutex> lock(conn.mutex);
        while (!conn.outbox.empty() && conn.writeBuffer.size() < kWriteChunk) {
            const std::string& frame = conn.outbox.front();
            const std::uint32_t length = static_cast<std::uint32_t>(frame.size());
            conn.writeBuffer.push_back(static_cast<char>((length >> 24) & 0xff));
            conn.writeBuffer.push_back(static_cast<char>((length >> 16) & 0xff));
            conn.writeBuffer.push_back(static_cast<char>((length >> 8) & 0xff));
            conn.writeBuffer.push_back(static_cast<char>(length & 0xff));
            conn.writeBuffer.append(frame);
            conn.outboxBytes -= std::min(conn.outboxBytes, frame.size());
            conn.outbox.pop_front();
            ++state.framesOut;
        }
    }
    if (conn.tls) {
        if (conn.tls->established() && conn.writeOffset < conn.writeBuffer.size()) {
            if (!conn.tls->write(conn.writeBuffer.data() + conn.writeOffset, conn.writeBuffer.size() - conn.writeOffset)) {
                publishSecurity(state, conn);
                return false;
            }
            conn.writeOffset = conn.writeBuffer.size();
        }
        if (conn.cipherOffset >= conn.cipherOut.size()) {
            conn.cipherOut.clear();
            conn.cipherOffset = 0;
        }
        char cipher[kReadChunk];
        while (conn.cipherOut.size() < kWriteChunk * 2) {
            const int got = conn.tls->takeCipher(cipher, static_cast<int>(sizeof(cipher)));
            if (got <= 0) {
                break;
            }
            conn.cipherOut.append(cipher, static_cast<size_t>(got));
        }
        while (conn.cipherOffset < conn.cipherOut.size()) {
            const size_t remaining = conn.cipherOut.size() - conn.cipherOffset;
            const int chunk = static_cast<int>(std::min<size_t>(remaining, 1 << 20));
            const int sent = conn.socket->send(conn.cipherOut.data() + conn.cipherOffset, chunk);
            if (sent < 0) {
                return false;
            }
            if (sent == 0) {
                break;
            }
            conn.cipherOffset += static_cast<size_t>(sent);
            state.bytesOut += static_cast<std::uint64_t>(sent);
        }
        return conn.tls->state() != tls::State::Failed;
    }
    while (conn.writeOffset < conn.writeBuffer.size()) {
        const size_t remaining = conn.writeBuffer.size() - conn.writeOffset;
        const int chunk = static_cast<int>(std::min<size_t>(remaining, 1 << 20));
        const int sent = conn.socket->send(conn.writeBuffer.data() + conn.writeOffset, chunk);
        if (sent < 0) {
            return false;
        }
        if (sent == 0) {
            break;
        }
        conn.writeOffset += static_cast<size_t>(sent);
        state.bytesOut += static_cast<std::uint64_t>(sent);
    }
    return true;
}

bool pendingOutput(Conn& conn) {
    if (conn.tls && (conn.cipherOffset < conn.cipherOut.size() || conn.tls->pendingCipher() > 0)) {
        return true;
    }
    if (conn.writeOffset < conn.writeBuffer.size() && (!conn.tls || conn.tls->established())) {
        return true;
    }
    std::lock_guard<std::mutex> lock(conn.mutex);
    return !conn.outbox.empty();
}

void connectJobs(Net::State& state, const std::vector<std::shared_ptr<Conn>>& list) {
    for (const std::shared_ptr<Conn>& conn : list) {
        if (state.stop.load()) {
            return;
        }
        std::string host;
        int port = 0;
        std::shared_ptr<tls::Context> clientTls;
        {
            std::lock_guard<std::mutex> lock(conn->mutex);
            clientTls = conn->clientTls;
            if (!conn->connecting || conn->dead) {
                continue;
            }
            if (conn->closeRequested) {
                conn->dead = true;
                conn->connecting = false;
                continue;
            }
            host = conn->host;
            port = conn->port;
        }
        std::string error;
        std::unique_ptr<TcpConnection> socket = tcpConnect(host, port, kConnectTimeoutMs, error);
        std::unique_ptr<tls::Session> session;
        if (socket && clientTls) {
            session = tls::Session::client(clientTls, host, error);
            if (!session) {
                socket->close();
                socket.reset();
            }
        }
        const bool failed = !socket;
        {
            std::lock_guard<std::mutex> lock(conn->mutex);
            conn->connecting = false;
            if (failed) {
                conn->dead = true;
            } else {
                conn->address = socket->peer().address;
                conn->socket = std::move(socket);
                conn->tls = std::move(session);
                conn->security.tls = conn->tls != nullptr;
            }
        }
        if (failed) {
            ++state.connectFailures;
            std::lock_guard<std::mutex> outer(state.mutex);
            state.error = error;
        }
    }
}

void pump(Net::State& state, const std::vector<std::shared_ptr<Conn>>& list, double now, bool draining) {
    for (const std::shared_ptr<Conn>& conn : list) {
        if (!conn->socket) {
            continue;
        }
        bool alive = true;
        bool wantClose = false;
        {
            std::lock_guard<std::mutex> lock(conn->mutex);
            wantClose = conn->closeRequested || draining;
            if (conn->dead) {
                alive = false;
            }
        }
        bool failed = false;
        if (alive && !draining) {
            alive = readConn(state, *conn);
            failed = !alive;
        }
        if (alive) {
            alive = writeConn(state, *conn);
            failed = failed || !alive;
        }
        if (failed && !wantClose) {
            ++state.dropped;
        }
        if (alive && wantClose) {
            if (conn->closeStarted == 0.0) {
                conn->closeStarted = now;
            }
            if (!pendingOutput(*conn) || now - conn->closeStarted > kCloseGraceSeconds) {
                conn->socket->shutdownWrite();
                alive = false;
            }
        }
        if (!alive) {
            conn->socket->close();
            markDead(*conn);
        }
    }
}

void run(std::shared_ptr<Net::State> state) {
    while (!state->stop.load()) {
        std::vector<std::shared_ptr<Conn>> list;
        TcpListener* listener = nullptr;
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            list = state->conns;
            listener = state->listener.get();
        }
        connectJobs(*state, list);
        std::vector<TcpPollEntry> entries;
        std::vector<Conn*> owners;
        if (listener != nullptr && listener->isOpen()) {
            TcpPollEntry entry;
            entry.listener = listener;
            entries.push_back(entry);
            owners.push_back(nullptr);
        }
        for (const std::shared_ptr<Conn>& conn : list) {
            if (conn->socket && conn->socket->isOpen()) {
                TcpPollEntry entry;
                entry.connection = conn->socket.get();
                entry.wantWrite = pendingOutput(*conn);
                entries.push_back(entry);
                owners.push_back(conn.get());
            }
        }
        const int timeout = entries.empty() ? 40 : 10;
        if (!entries.empty()) {
            tcpPoll(entries, timeout);
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(timeout));
        }
        if (state->stop.load()) {
            break;
        }
        if (listener != nullptr && listener->isOpen()) {
            for (int i = 0; i < 16; ++i) {
                std::unique_ptr<TcpConnection> socket = listener->accept();
                if (!socket) {
                    break;
                }
                std::lock_guard<std::mutex> lock(state->mutex);
                size_t live = 0;
                for (const std::shared_ptr<Conn>& conn : state->conns) {
                    std::lock_guard<std::mutex> inner(conn->mutex);
                    live += conn->dead ? 0 : 1;
                }
                if (live >= kMaxConnections) {
                    ++state->refused;
                    continue;
                }
                auto conn = std::make_shared<Conn>();
                conn->address = socket->peer().address;
                conn->socket = std::move(socket);
                conn->serverSide = true;
                state->conns.push_back(conn);
                state->accepted.push_back(conn);
                ++state->acceptedCount;
            }
        }
        std::vector<std::shared_ptr<Conn>> active;
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            active = state->conns;
        }
        pump(*state, active, nowSeconds(), false);
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            state->conns.erase(std::remove_if(state->conns.begin(), state->conns.end(), [](const std::shared_ptr<Conn>& conn) {
                std::lock_guard<std::mutex> inner(conn->mutex);
                return conn->dead && !conn->connecting;
            }), state->conns.end());
        }
    }
    const double started = nowSeconds();
    while (nowSeconds() - started < kCloseGraceSeconds) {
        std::vector<std::shared_ptr<Conn>> active;
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            active = state->conns;
        }
        bool open = false;
        for (const std::shared_ptr<Conn>& conn : active) {
            std::lock_guard<std::mutex> lock(conn->mutex);
            open = open || (!conn->dead && conn->socket);
        }
        if (!open) {
            break;
        }
        pump(*state, active, nowSeconds(), true);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    std::vector<std::shared_ptr<Conn>> rest;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        rest = state->conns;
        state->conns.clear();
    }
    for (const std::shared_ptr<Conn>& conn : rest) {
        if (conn->socket) {
            conn->socket->close();
        }
        markDead(*conn);
    }
}

}

Net::Net() : state_(std::make_shared<State>()) {}

Net::~Net() {
    stop();
}

void Net::ensureWorker() {
    if (running_) {
        return;
    }
    state_->stop = false;
    const std::shared_ptr<State> state = state_;
    thread_.start([state]() { run(state); });
    running_ = true;
}

bool plainAllowed(bool tlsRequired, std::uint32_t address) {
    return !tlsRequired || (address >> 24) == 127u;
}

bool Net::listen(int port, bool allowRemote, std::string& error) {
    return listen(port, allowRemote, nullptr, error);
}

bool Net::listen(int port, bool allowRemote, std::shared_ptr<tls::Context> tls, std::string& error) {
    if (state_->listener != nullptr) {
        error = "Collaboration is already listening";
        return false;
    }
    auto listener = std::make_unique<TcpListener>();
    if (!listener->open(port, allowRemote, error)) {
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(state_->mutex);
        state_->port = listener->port();
        state_->remote = allowRemote;
        state_->serverTls = std::move(tls);
        state_->tlsError.clear();
        state_->listener = std::move(listener);
    }
    ensureWorker();
    return true;
}

std::unique_ptr<Link> Net::connect(const std::string& host, int port, std::shared_ptr<tls::Context> tls) {
    auto conn = std::make_shared<Conn>();
    conn->connecting = true;
    conn->host = host;
    conn->port = port;
    conn->clientTls = std::move(tls);
    conn->security.tls = conn->clientTls != nullptr;
    {
        std::lock_guard<std::mutex> lock(state_->mutex);
        state_->lastClient = conn;
        if (state_->conns.size() >= kMaxConnections) {
            conn->connecting = false;
            conn->dead = true;
            return std::make_unique<TcpLink>(conn);
        }
        state_->conns.push_back(conn);
    }
    ensureWorker();
    return std::make_unique<TcpLink>(conn);
}

std::vector<std::unique_ptr<Link>> Net::takeAccepted() {
    std::vector<std::shared_ptr<Conn>> taken;
    {
        std::lock_guard<std::mutex> lock(state_->mutex);
        taken.swap(state_->accepted);
    }
    std::vector<std::unique_ptr<Link>> links;
    links.reserve(taken.size());
    for (const std::shared_ptr<Conn>& conn : taken) {
        links.push_back(std::make_unique<TcpLink>(conn));
    }
    return links;
}

void Net::stop() {
    if (!running_ && state_->listener == nullptr) {
        return;
    }
    state_->stop = true;
    thread_.stop(4.0);
    running_ = false;
    std::lock_guard<std::mutex> lock(state_->mutex);
    if (state_->listener != nullptr) {
        state_->listener->close();
        state_->listener.reset();
    }
    state_->port = 0;
    state_->accepted.clear();
    state_->serverTls.reset();
}

Security Net::clientSecurity() const {
    std::shared_ptr<Conn> conn;
    {
        std::lock_guard<std::mutex> lock(state_->mutex);
        conn = state_->lastClient.lock();
    }
    if (!conn) {
        return Security{};
    }
    std::lock_guard<std::mutex> lock(conn->mutex);
    return conn->security;
}

bool Net::tlsListening() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->listener != nullptr && state_->listener->isOpen() && state_->serverTls != nullptr;
}

std::string Net::lastTlsError() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->tlsError;
}

bool Net::listening() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->listener != nullptr && state_->listener->isOpen();
}

bool Net::remote() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->listener != nullptr && state_->listener->isOpen() && state_->remote;
}

int Net::port() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->port;
}

size_t Net::connections() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    size_t live = 0;
    for (const std::shared_ptr<Conn>& conn : state_->conns) {
        std::lock_guard<std::mutex> inner(conn->mutex);
        live += conn->dead ? 0 : 1;
    }
    return live;
}

NetStats Net::stats() const {
    NetStats stats;
    stats.bytesIn = state_->bytesIn;
    stats.bytesOut = state_->bytesOut;
    stats.framesIn = state_->framesIn;
    stats.framesOut = state_->framesOut;
    stats.accepted = state_->acceptedCount;
    stats.refused = state_->refused;
    stats.dropped = state_->dropped;
    stats.connectFailures = state_->connectFailures;
    stats.tlsSessions = state_->tlsSessions;
    stats.tlsFailures = state_->tlsFailures;
    stats.plainLocal = state_->plainLocal;
    stats.plainRefused = state_->plainRefused;
    return stats;
}

std::string Net::lastError() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->error;
}

}
