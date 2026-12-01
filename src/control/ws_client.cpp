#include "control/ws_client.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <vector>

namespace nvj::ws {

namespace {

double secondsSince(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

}

Client::Client() : parser_(4u * 1024u * 1024u, false), random_(std::random_device{}()) {}

bool Client::pump(int timeoutMs) {
    if (!connection_ || closed_) {
        return false;
    }
    std::vector<TcpPollEntry> entries(1);
    entries[0].connection = connection_.get();
    tcpPoll(entries, timeoutMs);
    bool any = false;
    char buffer[8192];
    for (int round = 0; round < 8; ++round) {
        const int got = connection_->receive(buffer, sizeof(buffer));
        if (got > 0) {
            parser_.feed(buffer, static_cast<size_t>(got));
            any = true;
        } else if (got < 0) {
            closed_ = true;
            break;
        } else {
            break;
        }
    }
    return any;
}

bool Client::connect(int port, const std::string& extraHeaders, const std::string& protocols, int timeoutMs) {
    close();
    closed_ = false;
    gotClose_ = false;
    peerCloseCode_ = 0;
    status_ = 0;
    acceptOk_ = false;
    response_.clear();
    parser_ = FrameParser(4u * 1024u * 1024u, false);
    std::string error;
    connection_ = tcpConnectLoopback(port, error);
    if (!connection_) {
        return false;
    }
    std::string raw(16, '\0');
    for (char& c : raw) {
        c = static_cast<char>(random_() & 255);
    }
    const std::string key = base64Encode(raw);
    std::string request = "GET /api/v1/ws HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string(port) + "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: " + key + "\r\nSec-WebSocket-Version: 13\r\n";
    if (!protocols.empty()) {
        request += "Sec-WebSocket-Protocol: " + protocols + "\r\n";
    }
    request += extraHeaders + "\r\n";
    if (!sendRaw(request)) {
        return false;
    }
    const auto start = std::chrono::steady_clock::now();
    std::string head;
    while (secondsSince(start) * 1000.0 < timeoutMs && !closed_) {
        std::vector<TcpPollEntry> entries(1);
        entries[0].connection = connection_.get();
        tcpPoll(entries, 20);
        char buffer[4096];
        const int got = connection_->receive(buffer, sizeof(buffer));
        if (got > 0) {
            head.append(buffer, static_cast<size_t>(got));
        } else if (got < 0) {
            closed_ = true;
        }
        const size_t split = head.find("\r\n\r\n");
        if (split != std::string::npos) {
            response_ = head.substr(0, split + 4);
            if (response_.compare(0, 9, "HTTP/1.1 ") == 0 && response_.size() >= 12) {
                status_ = std::atoi(response_.substr(9, 3).c_str());
            }
            const std::string expected = "Sec-WebSocket-Accept: " + acceptKey(key) + "\r\n";
            acceptOk_ = response_.find(expected) != std::string::npos;
            const std::string rest = head.substr(split + 4);
            if (status_ == 101) {
                if (!rest.empty()) {
                    parser_.feed(rest.data(), rest.size());
                }
                return true;
            }
            response_ += rest;
            return false;
        }
    }
    return false;
}

bool Client::sendRaw(const std::string& bytes) {
    if (!connection_ || closed_) {
        return false;
    }
    size_t sent = 0;
    const auto start = std::chrono::steady_clock::now();
    while (sent < bytes.size() && secondsSince(start) < 5.0) {
        std::vector<TcpPollEntry> entries(1);
        entries[0].connection = connection_.get();
        entries[0].wantWrite = true;
        tcpPoll(entries, 20);
        const int wrote = connection_->send(bytes.data() + sent, static_cast<int>(std::min<size_t>(bytes.size() - sent, 16384)));
        if (wrote > 0) {
            sent += static_cast<size_t>(wrote);
        } else if (wrote < 0) {
            closed_ = true;
            return false;
        }
    }
    return sent == bytes.size();
}

bool Client::sendFrame(Opcode opcode, const std::string& payload) {
    unsigned char mask[4];
    for (unsigned char& value : mask) {
        value = static_cast<unsigned char>(random_() & 255);
    }
    return sendRaw(maskFrame(opcode, payload, mask));
}

bool Client::sendText(const std::string& text) {
    return sendFrame(Opcode::Text, text);
}

bool Client::read(Message& message, int timeoutMs) {
    const auto start = std::chrono::steady_clock::now();
    while (true) {
        if (parser_.next(message)) {
            if (message.opcode == Opcode::Close) {
                gotClose_ = true;
                std::uint16_t code = 0;
                std::string reason;
                decodeClose(message.payload, code, reason);
                peerCloseCode_ = code;
            }
            return true;
        }
        if (closed_ || parser_.failed()) {
            return false;
        }
        const int left = timeoutMs - static_cast<int>(secondsSince(start) * 1000.0);
        if (left <= 0) {
            return false;
        }
        pump(std::min(left, 20));
    }
}

bool Client::readText(std::string& text, int timeoutMs) {
    const auto start = std::chrono::steady_clock::now();
    Message message;
    while (true) {
        const int left = timeoutMs - static_cast<int>(secondsSince(start) * 1000.0);
        if (left <= 0 || !read(message, left)) {
            return false;
        }
        if (message.opcode == Opcode::Text) {
            text = std::move(message.payload);
            return true;
        }
        if (message.opcode == Opcode::Ping) {
            sendFrame(Opcode::Pong, message.payload);
        }
        if (message.opcode == Opcode::Close) {
            return false;
        }
    }
}

void Client::close() {
    if (connection_) {
        connection_->close();
        connection_.reset();
    }
}

}
