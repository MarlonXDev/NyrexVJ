#pragma once

#include "control/control_targets.hpp"
#include "control/tcp_socket.hpp"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace nvj {

constexpr const char* kOscQueryRoot = "/nyrex";
constexpr int kDefaultOscQueryPort = 9012;

struct HttpRequestLine {
    std::string method;
    std::string path;
    std::string query;
};

bool parseHttpRequestLine(const std::string& request, HttpRequestLine& out);
std::string oscQueryTree(const std::vector<ControlTarget>& targets, const std::string& path, const std::function<float(int)>& value, const std::function<std::string(const ControlTarget&)>& label, bool& found);
std::string oscQueryHostInfo(const std::string& name, int oscPort);

class OscQueryServer {
public:
    using Answer = std::function<std::string(const HttpRequestLine& request, int& status)>;

    OscQueryServer() = default;
    ~OscQueryServer();
    OscQueryServer(const OscQueryServer&) = delete;
    OscQueryServer& operator=(const OscQueryServer&) = delete;

    bool start(int port, bool allowRemote, std::string& error);
    void stop();
    bool running() const { return listener_.isOpen(); }
    int port() const { return listener_.port(); }
    void service(const Answer& answer);
    unsigned long long answered() const { return answered_; }

private:
    struct Client {
        std::unique_ptr<TcpConnection> connection;
        std::string input;
        std::string output;
        size_t sent = 0;
        int age = 0;
    };
    TcpListener listener_;
    std::vector<Client> clients_;
    unsigned long long answered_ = 0;
};

}
