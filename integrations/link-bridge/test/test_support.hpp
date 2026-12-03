#pragma once

#include "nyrexvj_link_ipc.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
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
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace support {

inline int gFailures = 0;
inline int gChecks = 0;

inline void check(bool ok, const char* expression, const char* file, int line) {
    ++gChecks;
    if (!ok) {
        ++gFailures;
        std::fprintf(stderr, "FAILED %s:%d %s\n", file, line, expression);
    }
}

#define CHECK(expression) ::support::check((expression), #expression, __FILE__, __LINE__)

inline double now() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

inline void pause(int milliseconds) {
    std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
}

template <typename Predicate>
bool waitUntil(Predicate done, double seconds) {
    const double end = now() + seconds;
    while (now() < end) {
        if (done()) {
            return true;
        }
        pause(5);
    }
    return done();
}

struct Sockets {
    Sockets() {
#if defined(_WIN32)
        WSADATA data;
        WSAStartup(MAKEWORD(2, 2), &data);
#endif
    }
    ~Sockets() {
#if defined(_WIN32)
        WSACleanup();
#endif
    }
};

struct Received {
    std::uint16_t type = 0;
    std::uint32_t sequence = 0;
    std::vector<std::uint8_t> payload;
    double at = 0.0;
};

class TestClient {
public:
    ~TestClient() { close(); }

    bool connect(int port) {
        close();
#if defined(_WIN32)
        handle_ = ::socket(AF_INET, SOCK_STREAM, 0);
        if (handle_ == INVALID_SOCKET) {
            return false;
        }
#else
        handle_ = ::socket(AF_INET, SOCK_STREAM, 0);
        if (handle_ < 0) {
            return false;
        }
#endif
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(static_cast<unsigned short>(port));
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        if (::connect(handle_, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
            close();
            return false;
        }
        const int enable = 1;
        ::setsockopt(handle_, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&enable), sizeof(enable));
        nvj_link_ipc_reader_init(&reader_);
        sequence_ = 0;
        return true;
    }

    void close() {
        if (open()) {
#if defined(_WIN32)
            closesocket(handle_);
            handle_ = INVALID_SOCKET;
#else
            ::close(handle_);
            handle_ = -1;
#endif
        }
    }

    bool open() const {
#if defined(_WIN32)
        return handle_ != INVALID_SOCKET;
#else
        return handle_ >= 0;
#endif
    }

    bool sendRaw(const std::uint8_t* data, std::size_t size) {
        std::size_t done = 0;
        while (done < size) {
            int flags = 0;
#ifdef MSG_NOSIGNAL
            flags |= MSG_NOSIGNAL;
#endif
            const int sent = static_cast<int>(::send(handle_, reinterpret_cast<const char*>(data + done), static_cast<int>(size - done), flags));
            if (sent <= 0) {
                return false;
            }
            done += static_cast<std::size_t>(sent);
        }
        return true;
    }

    bool send(std::uint16_t type, const std::uint8_t* payload, std::uint32_t length) {
        std::uint8_t frame[NVJ_LINK_IPC_HEADER_BYTES + NVJ_LINK_IPC_MAX_PAYLOAD];
        ++sequence_;
        const std::size_t size = nvj_link_ipc_frame(frame, sizeof(frame), type, sequence_, payload, length);
        return size > 0 && sendRaw(frame, size);
    }

    bool sendHello(double quantum, std::uint16_t protocol = NVJ_LINK_IPC_VERSION) {
        NvjLinkIpcHello hello;
        std::memset(&hello, 0, sizeof(hello));
        hello.protocol = protocol;
        hello.quantum = quantum;
        std::strcpy(hello.name, "test-client");
        std::uint8_t payload[NVJ_LINK_IPC_HELLO_BYTES];
        nvj_link_ipc_encode_hello(payload, &hello);
        return send(NVJ_LINK_IPC_HELLO, payload, NVJ_LINK_IPC_HELLO_BYTES);
    }

    bool sendDouble(std::uint16_t type, double value) {
        std::uint8_t payload[8];
        nvj_link_ipc_put_f64(payload, value);
        return send(type, payload, 8);
    }

    bool sendPlaying(std::uint8_t value) {
        return send(NVJ_LINK_IPC_REQUEST_PLAYING, &value, 1);
    }

    bool closedByPeer() const { return closed_; }

    int pump(int timeoutMs, std::vector<Received>& out) {
        if (!open()) {
            return -1;
        }
#if defined(_WIN32)
        WSAPOLLFD item;
        item.fd = handle_;
        item.events = POLLIN;
        item.revents = 0;
        const int ready = WSAPoll(&item, 1, timeoutMs);
#else
        pollfd item;
        item.fd = handle_;
        item.events = POLLIN;
        item.revents = 0;
        const int ready = ::poll(&item, 1, timeoutMs);
#endif
        if (ready <= 0) {
            return 0;
        }
        if (nvj_link_ipc_reader_space(&reader_) == 0) {
            closed_ = true;
            return -1;
        }
        const int count = static_cast<int>(::recv(handle_, reinterpret_cast<char*>(nvj_link_ipc_reader_tail(&reader_)), static_cast<int>(nvj_link_ipc_reader_space(&reader_)), 0));
        if (count <= 0) {
            closed_ = true;
            return -1;
        }
        nvj_link_ipc_reader_advance(&reader_, static_cast<std::size_t>(count));
        int frames = 0;
        NvjLinkIpcFrame frame;
        while (nvj_link_ipc_reader_next(&reader_, &frame) == NVJ_LINK_IPC_OK) {
            Received received;
            received.type = frame.type;
            received.sequence = frame.sequence;
            received.payload.assign(frame.payload, frame.payload + frame.length);
            received.at = now();
            out.push_back(std::move(received));
            ++frames;
        }
        return frames;
    }

    std::vector<Received> collect(double seconds) {
        std::vector<Received> frames;
        const double end = now() + seconds;
        while (now() < end && !closed_) {
            pump(10, frames);
        }
        return frames;
    }

    bool waitForFrame(std::uint16_t type, double seconds, Received& out) {
        const double end = now() + seconds;
        while (now() < end) {
            std::vector<Received> frames;
            if (pump(10, frames) < 0 && frames.empty()) {
                return false;
            }
            for (const Received& frame : frames) {
                if (frame.type == type) {
                    out = frame;
                    return true;
                }
            }
        }
        return false;
    }

    bool waitForClose(double seconds) {
        const double end = now() + seconds;
        while (now() < end && !closed_) {
            std::vector<Received> frames;
            pump(10, frames);
        }
        return closed_;
    }

private:
#if defined(_WIN32)
    SOCKET handle_ = INVALID_SOCKET;
#else
    int handle_ = -1;
#endif
    NvjLinkIpcReader reader_;
    std::uint32_t sequence_ = 0;
    bool closed_ = false;
};

inline bool decodeState(const Received& frame, NvjLinkIpcState& out) {
    return frame.type == NVJ_LINK_IPC_STATE && nvj_link_ipc_decode_state(frame.payload.data(), frame.payload.size(), &out) != 0;
}

}
