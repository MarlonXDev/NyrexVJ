#include "control/oscquery.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdlib>

namespace nvj {

namespace {

constexpr size_t kMaxRequestBytes = 8192;
constexpr size_t kMaxClients = 8;
constexpr int kClientFrames = 600;

using json = nlohmann::json;

std::string statusText(int status) {
    switch (status) {
    case 200:
        return "OK";
    case 204:
        return "No Content";
    case 404:
        return "Not Found";
    case 405:
        return "Method Not Allowed";
    default:
        return "Bad Request";
    }
}

std::string decodePath(const std::string& path) {
    std::string out;
    for (size_t i = 0; i < path.size(); ++i) {
        if (path[i] == '%' && i + 2 < path.size()) {
            const std::string hex = path.substr(i + 1, 2);
            char* end = nullptr;
            const long value = std::strtol(hex.c_str(), &end, 16);
            if (end == hex.c_str() + 2 && value > 0 && value < 128) {
                out += static_cast<char>(value);
                i += 2;
                continue;
            }
        }
        out += path[i];
    }
    return out;
}

}

bool parseHttpRequestLine(const std::string& request, HttpRequestLine& out) {
    out = HttpRequestLine{};
    const size_t end = request.find("\r\n");
    if (end == std::string::npos || end > 2048) {
        return false;
    }
    const std::string line = request.substr(0, end);
    const size_t first = line.find(' ');
    const size_t second = first == std::string::npos ? std::string::npos : line.find(' ', first + 1);
    if (first == std::string::npos || second == std::string::npos || line.compare(second + 1, 5, "HTTP/") != 0) {
        return false;
    }
    out.method = line.substr(0, first);
    std::string target = line.substr(first + 1, second - first - 1);
    if (target.empty() || target[0] != '/') {
        return false;
    }
    const size_t question = target.find('?');
    if (question != std::string::npos) {
        out.query = target.substr(question + 1);
        target = target.substr(0, question);
    }
    out.path = decodePath(target);
    while (out.path.size() > 1 && out.path.back() == '/') {
        out.path.pop_back();
    }
    return true;
}

std::string oscQueryTree(const std::vector<ControlTarget>& targets, const std::string& path, const std::function<float(int)>& value, const std::function<std::string(const ControlTarget&)>& label, bool& found) {
    json root;
    root["FULL_PATH"] = "/";
    root["CONTENTS"] = json::object();
    const std::string base = kOscQueryRoot;
    for (size_t i = 0; i < targets.size(); ++i) {
        const ControlTarget& target = targets[i];
        if (target.id.empty()) {
            continue;
        }
        const std::string full = base + "/" + target.id;
        json* node = &root;
        std::string walked;
        size_t start = 1;
        while (start <= full.size()) {
            size_t slash = full.find('/', start);
            if (slash == std::string::npos) {
                slash = full.size();
            }
            const std::string part = full.substr(start, slash - start);
            walked += "/" + part;
            json& contents = (*node)["CONTENTS"];
            json& child = contents[part];
            if (!child.contains("FULL_PATH")) {
                child["FULL_PATH"] = walked;
            }
            node = &child;
            start = slash + 1;
        }
        json& leaf = *node;
        leaf["TYPE"] = "f";
        leaf["ACCESS"] = 3;
        leaf["RANGE"] = json::array({json{{"MIN", 0.0}, {"MAX", 1.0}}});
        leaf["VALUE"] = json::array({value ? value(static_cast<int>(i)) : 0.0f});
        if (label) {
            leaf["DESCRIPTION"] = label(target);
        }
        if (target.kind == ControlKind::Trigger) {
            leaf["CLIPMODE"] = "both";
        }
    }
    found = true;
    if (path.empty() || path == "/") {
        return root.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    }
    const json* node = &root;
    size_t start = 1;
    while (start <= path.size()) {
        size_t slash = path.find('/', start);
        if (slash == std::string::npos) {
            slash = path.size();
        }
        const std::string part = path.substr(start, slash - start);
        const auto contents = node->find("CONTENTS");
        if (contents == node->end() || !contents->contains(part)) {
            found = false;
            return std::string();
        }
        node = &(*contents)[part];
        start = slash + 1;
    }
    return node->dump();
}

std::string oscQueryHostInfo(const std::string& name, int oscPort) {
    json info;
    info["NAME"] = name;
    info["OSC_PORT"] = oscPort;
    info["OSC_TRANSPORT"] = "UDP";
    info["EXTENSIONS"] = {{"ACCESS", true}, {"VALUE", true}, {"RANGE", true}, {"DESCRIPTION", true}, {"TYPE", true}, {"CLIPMODE", true}, {"LISTEN", false}, {"PATH_CHANGED", false}};
    return info.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

OscQueryServer::~OscQueryServer() {
    stop();
}

bool OscQueryServer::start(int port, bool allowRemote, std::string& error) {
    stop();
    return listener_.open(port, allowRemote, error);
}

void OscQueryServer::stop() {
    clients_.clear();
    listener_.close();
}

void OscQueryServer::service(const Answer& answer) {
    if (!listener_.isOpen()) {
        return;
    }
    for (int i = 0; i < 4 && clients_.size() < kMaxClients; ++i) {
        std::unique_ptr<TcpConnection> connection = listener_.accept();
        if (!connection) {
            break;
        }
        Client client;
        client.connection = std::move(connection);
        clients_.push_back(std::move(client));
    }
    char buffer[2048];
    for (Client& client : clients_) {
        ++client.age;
        if (client.output.empty()) {
            const int got = client.connection->receive(buffer, static_cast<int>(sizeof(buffer)));
            if (got < 0) {
                client.connection->close();
                continue;
            }
            if (got > 0) {
                client.input.append(buffer, static_cast<size_t>(got));
            }
            if (client.input.size() > kMaxRequestBytes) {
                client.connection->close();
                continue;
            }
            if (client.input.find("\r\n\r\n") == std::string::npos) {
                continue;
            }
            HttpRequestLine request;
            int status = 200;
            std::string body;
            std::string type = "application/json";
            if (!parseHttpRequestLine(client.input, request)) {
                status = 400;
                body = "{}";
            } else if (request.method != "GET") {
                status = 405;
                body = "{}";
            } else {
                body = answer ? answer(request, status) : std::string();
                if (status != 200 && body.empty()) {
                    body = "{}";
                }
            }
            client.output = "HTTP/1.1 " + std::to_string(status) + " " + statusText(status) + "\r\nContent-Type: " + type + "\r\nContent-Length: " + std::to_string(body.size()) + "\r\nAccess-Control-Allow-Origin: *\r\nConnection: close\r\n\r\n" + body;
            ++answered_;
        }
        while (client.sent < client.output.size()) {
            const int written = client.connection->send(client.output.data() + client.sent, static_cast<int>(std::min<size_t>(client.output.size() - client.sent, 65536)));
            if (written < 0) {
                client.connection->close();
                break;
            }
            if (written == 0) {
                break;
            }
            client.sent += static_cast<size_t>(written);
        }
        if (!client.output.empty() && client.sent >= client.output.size()) {
            client.connection->shutdownWrite();
            client.connection->close();
        }
    }
    clients_.erase(std::remove_if(clients_.begin(), clients_.end(), [](const Client& client) { return !client.connection->isOpen() || client.age > kClientFrames; }), clients_.end());
}

}
