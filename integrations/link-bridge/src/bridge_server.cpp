#include "bridge_server.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <thread>
#include <vector>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace linkbridge {

namespace {

using Clock = std::chrono::steady_clock;

#if defined(_WIN32)
using Handle = SOCKET;
const Handle kInvalid = INVALID_SOCKET;
#else
using Handle = int;
const Handle kInvalid = -1;
#endif

constexpr std::size_t kOutSoftLimit = 1024;
constexpr double kSlowClientSeconds = 2.0;
constexpr double kFloodWindow = 0.25;
constexpr unsigned kFloodFrames = 500;
constexpr unsigned kRequestsPerSecond = 20;
constexpr double kMinTempo = 20.0;
constexpr double kMaxTempo = 999.0;

double since(Clock::time_point from, Clock::time_point to) {
    return std::chrono::duration<double>(to - from).count();
}

void closeHandle(Handle handle) {
#if defined(_WIN32)
    closesocket(handle);
#else
    ::close(handle);
#endif
}

bool wouldBlock() {
#if defined(_WIN32)
    const int code = WSAGetLastError();
    return code == WSAEWOULDBLOCK || code == WSAEINPROGRESS || code == WSAEINTR;
#else
    return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR;
#endif
}

bool prepare(Handle handle) {
    const int enable = 1;
#if defined(_WIN32)
    u_long nonblocking = 1;
    if (ioctlsocket(handle, FIONBIO, &nonblocking) != 0) {
        return false;
    }
#else
    const int flags = ::fcntl(handle, F_GETFL, 0);
    if (flags < 0 || ::fcntl(handle, F_SETFL, flags | O_NONBLOCK) != 0) {
        return false;
    }
    ::fcntl(handle, F_SETFD, FD_CLOEXEC);
#endif
    ::setsockopt(handle, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&enable), sizeof(enable));
    return true;
}

bool validQuantum(double value) {
    return value >= 1.0 && value <= 16.0;
}

struct Client {
    Handle handle = kInvalid;
    NvjLinkIpcReader reader;
    std::vector<std::uint8_t> out;
    std::uint32_t sequence = 0;
    bool gotHello = false;
    double quantum = 4.0;
    Clock::time_point accepted;
    Clock::time_point lastRx;
    Clock::time_point lastProgress;
    Clock::time_point floodStart;
    unsigned floodFrames = 0;
    Clock::time_point requestWindow;
    unsigned tempoRequests = 0;
    unsigned transportRequests = 0;
};

}

struct BridgeServer::Impl {
    LinkBackend& backend;
    ServerOptions options;
    std::function<void(const std::string&)> log;
    ServerStats stats;
    Handle listener = kInvalid;
    int port = 0;
    std::atomic<bool> stopping{false};
    std::atomic<bool> connected{false};
    std::thread thread;
    bool socketsStarted = false;
    std::unique_ptr<Client> client;

    Impl(LinkBackend& backendRef, ServerOptions optionsValue, std::function<void(const std::string&)> logValue) : backend(backendRef), options(std::move(optionsValue)), log(std::move(logValue)) {}

    void say(const std::string& text) const {
        if (log) {
            log(text);
        }
    }

    void queue(Client& c, std::uint16_t type, const std::uint8_t* payload, std::uint32_t length) {
        std::uint8_t frame[NVJ_LINK_IPC_HEADER_BYTES + NVJ_LINK_IPC_MAX_PAYLOAD];
        c.sequence += 1;
        const std::size_t size = nvj_link_ipc_frame(frame, sizeof(frame), type, c.sequence, payload, length);
        if (size > 0) {
            c.out.insert(c.out.end(), frame, frame + size);
        }
    }

    void queueHello(Client& c) {
        NvjLinkIpcHello hello;
        std::memset(&hello, 0, sizeof(hello));
        hello.protocol = static_cast<std::uint16_t>(NVJ_LINK_IPC_VERSION);
        hello.caps = (options.allowTempo ? NVJ_LINK_IPC_CAP_TEMPO : 0u) | (options.startStop ? NVJ_LINK_IPC_CAP_TRANSPORT : 0u);
        hello.quantum = options.quantum;
        std::strncpy(hello.name, "nyrexvj-link-bridge", sizeof(hello.name) - 1);
        std::uint8_t payload[NVJ_LINK_IPC_HELLO_BYTES];
        nvj_link_ipc_encode_hello(payload, &hello);
        queue(c, NVJ_LINK_IPC_HELLO, payload, NVJ_LINK_IPC_HELLO_BYTES);
    }

    bool flush(Client& c) {
        while (!c.out.empty()) {
            int flags = 0;
#ifdef MSG_NOSIGNAL
            flags |= MSG_NOSIGNAL;
#endif
            const int sent = static_cast<int>(::send(c.handle, reinterpret_cast<const char*>(c.out.data()), static_cast<int>(c.out.size()), flags));
            if (sent < 0) {
                return wouldBlock();
            }
            if (sent == 0) {
                return true;
            }
            c.out.erase(c.out.begin(), c.out.begin() + sent);
            c.lastProgress = Clock::now();
        }
        return true;
    }

    void dropClient(const char* reason, std::uint16_t goodbye) {
        if (!client) {
            return;
        }
        if (goodbye != 0) {
            std::uint8_t payload[2];
            nvj_link_ipc_put_u16(payload, goodbye);
            queue(*client, NVJ_LINK_IPC_GOODBYE, payload, 2);
            flush(*client);
        }
        closeHandle(client->handle);
        client.reset();
        connected.store(false);
        say(std::string("client left: ") + reason);
    }

    void refuse(Handle handle) {
        std::uint8_t payload[2];
        nvj_link_ipc_put_u16(payload, static_cast<std::uint16_t>(NVJ_LINK_IPC_GOODBYE_BUSY));
        std::uint8_t frame[NVJ_LINK_IPC_HEADER_BYTES + 2];
        const std::size_t size = nvj_link_ipc_frame(frame, sizeof(frame), NVJ_LINK_IPC_GOODBYE, 1, payload, 2);
        int flags = 0;
#ifdef MSG_NOSIGNAL
        flags |= MSG_NOSIGNAL;
#endif
        stats.refusedBusy.fetch_add(1);
        ::send(handle, reinterpret_cast<const char*>(frame), static_cast<int>(size), flags);
        closeHandle(handle);
    }

    void acceptAll() {
        for (;;) {
            sockaddr_in remote{};
#if defined(_WIN32)
            int length = static_cast<int>(sizeof(remote));
#else
            socklen_t length = sizeof(remote);
#endif
            const Handle handle = ::accept(listener, reinterpret_cast<sockaddr*>(&remote), &length);
            if (handle == kInvalid) {
                return;
            }
            if (!prepare(handle)) {
                closeHandle(handle);
                continue;
            }
            const auto now = Clock::now();
            if (client && since(client->lastRx, now) > options.clientSilenceSeconds) {
                stats.timeoutDrops.fetch_add(1);
                dropClient("silent for too long", NVJ_LINK_IPC_GOODBYE_TIMEOUT);
            }
            if (client) {
                refuse(handle);
                continue;
            }
            client = std::make_unique<Client>();
            client->handle = handle;
            nvj_link_ipc_reader_init(&client->reader);
            client->quantum = options.quantum;
            client->accepted = now;
            client->lastRx = now;
            client->lastProgress = now;
            client->floodStart = now;
            client->requestWindow = now;
            stats.accepted.fetch_add(1);
            connected.store(true);
            queueHello(*client);
            flush(*client);
            say("client connected");
        }
    }

    void handleFrame(const NvjLinkIpcFrame& frame) {
        Client& c = *client;
        switch (frame.type) {
        case NVJ_LINK_IPC_HELLO: {
            if (c.gotHello) {
                break;
            }
            NvjLinkIpcHello hello;
            if (!nvj_link_ipc_decode_hello(frame.payload, frame.length, &hello) || hello.protocol != NVJ_LINK_IPC_VERSION) {
                stats.protocolDrops.fetch_add(1);
                dropClient("hello with another protocol version", NVJ_LINK_IPC_GOODBYE_PROTOCOL);
                return;
            }
            c.quantum = validQuantum(hello.quantum) ? hello.quantum : options.quantum;
            c.gotHello = true;
            stats.handshakes.fetch_add(1);
            break;
        }
        case NVJ_LINK_IPC_SET_QUANTUM: {
            if (!c.gotHello || frame.length < 8) {
                break;
            }
            const double quantum = nvj_link_ipc_get_f64(frame.payload);
            if (validQuantum(quantum) && quantum != c.quantum) {
                c.quantum = quantum;
                stats.quantumChanges.fetch_add(1);
            }
            break;
        }
        case NVJ_LINK_IPC_REQUEST_TEMPO: {
            if (!c.gotHello) {
                break;
            }
            const double bpm = frame.length >= 8 ? nvj_link_ipc_get_f64(frame.payload) : std::nan("");
            const bool allowed = options.allowTempo && std::isfinite(bpm) && bpm >= kMinTempo && bpm <= kMaxTempo && c.tempoRequests < kRequestsPerSecond;
            c.tempoRequests += 1;
            if (allowed) {
                backend.requestTempo(bpm);
                stats.tempoApplied.fetch_add(1);
            } else {
                stats.tempoRejected.fetch_add(1);
            }
            break;
        }
        case NVJ_LINK_IPC_REQUEST_PLAYING: {
            if (!c.gotHello) {
                break;
            }
            const bool valid = frame.length >= 1 && frame.payload[0] <= 1;
            const bool allowed = options.startStop && valid && c.transportRequests < kRequestsPerSecond;
            c.transportRequests += 1;
            if (allowed) {
                backend.requestPlaying(frame.payload[0] != 0);
                stats.transportApplied.fetch_add(1);
            } else {
                stats.transportRejected.fetch_add(1);
            }
            break;
        }
        case NVJ_LINK_IPC_GOODBYE:
            dropClient("the client said goodbye", 0);
            break;
        default:
            break;
        }
    }

    void readClient() {
        for (int turn = 0; turn < 32 && client; ++turn) {
            Client& c = *client;
            const std::size_t space = nvj_link_ipc_reader_space(&c.reader);
            if (space == 0) {
                stats.protocolDrops.fetch_add(1);
                dropClient("receive buffer full", NVJ_LINK_IPC_GOODBYE_PROTOCOL);
                return;
            }
            const int received = static_cast<int>(::recv(c.handle, reinterpret_cast<char*>(nvj_link_ipc_reader_tail(&c.reader)), static_cast<int>(space), 0));
            if (received == 0) {
                dropClient("connection closed", 0);
                return;
            }
            if (received < 0) {
                if (wouldBlock()) {
                    return;
                }
                dropClient("connection broke", 0);
                return;
            }
            nvj_link_ipc_reader_advance(&c.reader, static_cast<std::size_t>(received));
            const auto now = Clock::now();
            NvjLinkIpcFrame frame;
            int status;
            while (client && (status = nvj_link_ipc_reader_next(&c.reader, &frame)) == NVJ_LINK_IPC_OK) {
                c.lastRx = now;
                if (since(c.floodStart, now) > kFloodWindow) {
                    c.floodStart = now;
                    c.floodFrames = 0;
                }
                c.floodFrames += 1;
                if (c.floodFrames > kFloodFrames) {
                    stats.floodDrops.fetch_add(1);
                    dropClient("too many frames", NVJ_LINK_IPC_GOODBYE_PROTOCOL);
                    return;
                }
                handleFrame(frame);
            }
            if (!client) {
                return;
            }
            if (status < 0) {
                stats.protocolDrops.fetch_add(1);
                dropClient(status == NVJ_LINK_IPC_BAD_VERSION ? "another protocol version" : "data that is not part of the protocol", NVJ_LINK_IPC_GOODBYE_PROTOCOL);
                return;
            }
        }
    }

    void publish() {
        Client& c = *client;
        if (c.out.size() > kOutSoftLimit) {
            stats.statesSkipped.fetch_add(1);
            return;
        }
        const auto sampled = Clock::now();
        const BackendSample sample = backend.sample(c.quantum);
        NvjLinkIpcState state;
        std::memset(&state, 0, sizeof(state));
        if (!sample.enabled) {
            state.status = NVJ_LINK_IPC_STATUS_OFFLINE;
        } else {
            state.status = sample.peers > 0 ? NVJ_LINK_IPC_STATUS_ACTIVE : NVJ_LINK_IPC_STATUS_ALONE;
            state.flags = NVJ_LINK_IPC_FLAG_TEMPO | NVJ_LINK_IPC_FLAG_BEAT;
            if (options.startStop) {
                state.flags |= NVJ_LINK_IPC_FLAG_TRANSPORT | NVJ_LINK_IPC_FLAG_CAN_SET_TRANSPORT;
            }
            if (options.allowTempo) {
                state.flags |= NVJ_LINK_IPC_FLAG_CAN_SET_TEMPO;
            }
            state.playing = options.startStop && sample.playing ? 1 : 0;
            state.peers = static_cast<std::uint32_t>(std::min<std::size_t>(sample.peers, 0xFFFFu));
            state.tempo = sample.tempo;
            state.beat = sample.beat;
            state.quantum = c.quantum;
        }
        state.age = since(sampled, Clock::now());
        std::uint8_t payload[NVJ_LINK_IPC_STATE_BYTES];
        nvj_link_ipc_encode_state(payload, &state);
        queue(c, NVJ_LINK_IPC_STATE, payload, NVJ_LINK_IPC_STATE_BYTES);
        stats.statesSent.fetch_add(1);
    }

    void run() {
        const double hz = options.publishHz >= 1.0 && options.publishHz <= 1000.0 ? options.publishHz : static_cast<double>(NVJ_LINK_IPC_STATE_RATE_HZ);
        const auto period = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1.0 / hz));
        auto next = Clock::now() + period;
        while (!stopping.load()) {
            auto now = Clock::now();
            int timeoutMs = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(next - now).count());
            timeoutMs = std::clamp(timeoutMs, 0, 10);
#if defined(_WIN32)
            WSAPOLLFD items[2];
#else
            pollfd items[2];
#endif
            int count = 0;
            items[count].fd = listener;
            items[count].events = POLLIN;
            items[count].revents = 0;
            ++count;
            if (client) {
                items[count].fd = client->handle;
                items[count].events = static_cast<short>(POLLIN | (client->out.empty() ? 0 : POLLOUT));
                items[count].revents = 0;
                ++count;
            }
#if defined(_WIN32)
            const int ready = WSAPoll(items, static_cast<ULONG>(count), timeoutMs);
#else
            const int ready = ::poll(items, static_cast<nfds_t>(count), timeoutMs);
#endif
            if (ready > 0) {
                if ((items[0].revents & POLLIN) != 0) {
                    acceptAll();
                }
                if (client && count == 2 && (items[1].revents & (POLLIN | POLLHUP | POLLERR)) != 0) {
                    readClient();
                }
            }
            now = Clock::now();
            if (client) {
                if (now >= next) {
                    if (client->gotHello) {
                        publish();
                    }
                    next += period;
                    if (since(next, now) > 0.1) {
                        next = now + period;
                    }
                }
                if (client && !client->out.empty() && !flush(*client)) {
                    dropClient("connection broke", 0);
                }
                if (client) {
                    if (since(client->lastRx, now) > options.clientSilenceSeconds) {
                        stats.timeoutDrops.fetch_add(1);
                        dropClient("silent for too long", NVJ_LINK_IPC_GOODBYE_TIMEOUT);
                    } else if (!client->gotHello && since(client->accepted, now) > options.helloSeconds) {
                        stats.timeoutDrops.fetch_add(1);
                        dropClient("no hello in time", NVJ_LINK_IPC_GOODBYE_TIMEOUT);
                    } else if (!client->out.empty() && since(client->lastProgress, now) > kSlowClientSeconds) {
                        stats.timeoutDrops.fetch_add(1);
                        dropClient("not reading", 0);
                    } else if (since(client->requestWindow, now) >= 1.0) {
                        client->requestWindow = now;
                        client->tempoRequests = 0;
                        client->transportRequests = 0;
                    }
                }
            } else {
                next = now + period;
            }
        }
        if (client) {
            dropClient("the bridge is stopping", NVJ_LINK_IPC_GOODBYE_SHUTDOWN);
        }
    }
};

BridgeServer::BridgeServer(LinkBackend& backend, ServerOptions options, std::function<void(const std::string&)> log) : impl_(std::make_unique<Impl>(backend, std::move(options), std::move(log))) {}

BridgeServer::~BridgeServer() {
    stop();
}

bool BridgeServer::start(std::string& error) {
    if (impl_->thread.joinable()) {
        return true;
    }
    if (impl_->options.port < 0 || impl_->options.port > 65535) {
        error = "The port must be between 0 and 65535";
        return false;
    }
#if defined(_WIN32)
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
        error = "Could not start Winsock";
        return false;
    }
    impl_->socketsStarted = true;
#endif
    const Handle handle = ::socket(AF_INET, SOCK_STREAM, 0);
    if (handle == kInvalid) {
        error = "Could not create the socket";
        return false;
    }
    const int enable = 1;
#if defined(_WIN32)
    ::setsockopt(handle, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&enable), sizeof(enable));
#else
    ::setsockopt(handle, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(enable));
#endif
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<unsigned short>(impl_->options.port));
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (::bind(handle, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
        closeHandle(handle);
        error = "Could not open port " + std::to_string(impl_->options.port) + " on 127.0.0.1, it may be in use";
        return false;
    }
    if (::listen(handle, 4) != 0 || !prepare(handle)) {
        closeHandle(handle);
        error = "Could not listen on the port";
        return false;
    }
    sockaddr_in bound{};
#if defined(_WIN32)
    int length = static_cast<int>(sizeof(bound));
#else
    socklen_t length = sizeof(bound);
#endif
    impl_->port = impl_->options.port;
    if (::getsockname(handle, reinterpret_cast<sockaddr*>(&bound), &length) == 0) {
        impl_->port = ntohs(bound.sin_port);
    }
    impl_->listener = handle;
    impl_->stopping.store(false);
    impl_->thread = std::thread([this]() { impl_->run(); });
    return true;
}

void BridgeServer::stop() {
    impl_->stopping.store(true);
    if (impl_->thread.joinable()) {
        impl_->thread.join();
    }
    if (impl_->listener != kInvalid) {
        closeHandle(impl_->listener);
        impl_->listener = kInvalid;
    }
#if defined(_WIN32)
    if (impl_->socketsStarted) {
        WSACleanup();
        impl_->socketsStarted = false;
    }
#endif
}

int BridgeServer::port() const {
    return impl_->port;
}

bool BridgeServer::clientConnected() const {
    return impl_->connected.load();
}

const ServerStats& BridgeServer::stats() const {
    return impl_->stats;
}

}
