#pragma once

#include "control/tcp_socket.hpp"
#include "core/ws_codec.hpp"

#include <memory>
#include <random>
#include <string>

namespace nvj::ws {

class Client {
public:
    Client();

    bool connect(int port, const std::string& extraHeaders, const std::string& protocols, int timeoutMs);
    bool sendText(const std::string& text);
    bool sendFrame(Opcode opcode, const std::string& payload);
    bool sendRaw(const std::string& bytes);
    bool read(Message& message, int timeoutMs);
    bool readText(std::string& text, int timeoutMs);
    void close();

    bool connected() const { return connection_ != nullptr && !closed_; }
    bool closed() const { return closed_; }
    int status() const { return status_; }
    const std::string& response() const { return response_; }
    bool acceptOk() const { return acceptOk_; }
    std::uint16_t peerCloseCode() const { return peerCloseCode_; }
    bool gotClose() const { return gotClose_; }

private:
    bool pump(int timeoutMs);

    std::unique_ptr<TcpConnection> connection_;
    FrameParser parser_;
    std::mt19937 random_;
    std::string response_;
    int status_ = 0;
    bool acceptOk_ = false;
    bool closed_ = false;
    bool gotClose_ = false;
    std::uint16_t peerCloseCode_ = 0;
};

}
