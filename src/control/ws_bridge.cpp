#include "control/ws_bridge.hpp"

#include "control/tcp_socket.hpp"
#include "core/http_message.hpp"
#include "core/ws_codec.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <memory>
#include <mutex>
#include <vector>

namespace nvj::tunnel {

namespace {

constexpr int kReadChunk = 16 * 1024;
constexpr double kClosingSeconds = 2.0;
constexpr double kLingerSeconds = 0.15;
constexpr int kPollMs = 50;

double nowSeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

std::string lowerCopy(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

bool headerHasToken(const std::string* value, const std::string& token) {
    if (value == nullptr) {
        return false;
    }
    const std::string text = lowerCopy(*value);
    size_t start = 0;
    while (start <= text.size()) {
        size_t end = text.find(',', start);
        if (end == std::string::npos) {
            end = text.size();
        }
        size_t from = start;
        size_t to = end;
        while (from < to && text[from] == ' ') {
            ++from;
        }
        while (to > from && text[to - 1] == ' ') {
            --to;
        }
        if (text.compare(from, to - from, token) == 0 && to - from == token.size()) {
            return true;
        }
        start = end + 1;
    }
    return false;
}

std::string simpleResponse(int status, const char* reason, const std::string& body) {
    std::string out = "HTTP/1.1 " + std::to_string(status) + " " + reason + "\r\nContent-Type: text/plain; charset=utf-8\r\nContent-Length: " + std::to_string(body.size()) + "\r\nConnection: close\r\nCache-Control: no-store\r\n\r\n";
    out += body;
    return out;
}

enum class Stage { Handshake, Relay, Closing };

struct Pair {
    std::unique_ptr<TcpConnection> ws;
    std::unique_ptr<TcpConnection> target;
    Stage stage = Stage::Handshake;
    double started = 0.0;
    double closingSince = 0.0;
    HttpRequestParser http;
    ws::FrameParser frames{kBridgeMaxMessageBytes, true};
    std::string toWs;
    std::string toTarget;
    bool lingering = false;
    double lingerUntil = 0.0;
    bool dead = false;
};

struct Turned {
    std::unique_ptr<TcpConnection> connection;
    std::string pending;
    double until = 0.0;
    bool shut = false;
    bool done = false;
};

}

struct WsBridge::State {
    mutable std::mutex mutex;
    std::atomic<bool> stop{false};
    std::atomic<bool> running{false};
    std::atomic<int> port{0};
    std::atomic<int> targetPort{0};
    std::atomic<std::uint64_t> accepted{0};
    std::atomic<std::uint64_t> relayed{0};
    std::atomic<std::uint64_t> refused{0};
    std::atomic<std::uint64_t> pages{0};
    std::atomic<std::uint64_t> bytesToHost{0};
    std::atomic<std::uint64_t> bytesFromHost{0};
    std::atomic<size_t> active{0};
    std::unique_ptr<TcpListener> listener;

    void close(Pair& pair, std::uint16_t code, const char* reason) {
        if (pair.stage == Stage::Closing) {
            return;
        }
        pair.toWs += ws::encodeClose(code, reason);
        pair.stage = Stage::Closing;
        pair.closingSince = nowSeconds();
    }

    void answerAndClose(Pair& pair, const std::string& response) {
        pair.toWs += response;
        pair.stage = Stage::Closing;
        pair.closingSince = nowSeconds();
    }

    void handshake(Pair& pair) {
        const HttpRequest& request = pair.http.request();
        const bool upgrade = headerHasToken(request.header("connection"), "upgrade") && headerHasToken(request.header("upgrade"), "websocket");
        if (request.method != "GET") {
            ++refused;
            answerAndClose(pair, simpleResponse(405, "Method Not Allowed", "This address only takes a WebSocket connection from NyrexVJ."));
            return;
        }
        if (!upgrade) {
            ++pages;
            answerAndClose(pair, simpleResponse(200, "OK", "NyrexVJ collaboration. This address is for the NyrexVJ program, not for a browser.\n"));
            return;
        }
        const std::string* key = request.header("sec-websocket-key");
        const std::string* version = request.header("sec-websocket-version");
        if (key == nullptr || !ws::validClientKey(*key) || version == nullptr || *version != "13") {
            ++refused;
            answerAndClose(pair, simpleResponse(400, "Bad Request", "The WebSocket request is not valid."));
            return;
        }
        if (pair.http.extraBytes() > 0) {
            ++refused;
            answerAndClose(pair, simpleResponse(400, "Bad Request", "Nothing may follow the request before the answer."));
            return;
        }
        std::string error;
        pair.target = tcpConnectLoopback(targetPort.load(), error);
        if (!pair.target) {
            ++refused;
            answerAndClose(pair, simpleResponse(503, "Service Unavailable", "The session is not open."));
            return;
        }
        pair.toWs += "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: " + ws::acceptKey(*key) + "\r\n\r\n";
        pair.stage = Stage::Relay;
        ++relayed;
    }

    void readWs(Pair& pair) {
        char buffer[kReadChunk];
        const int got = pair.ws->receive(buffer, sizeof(buffer));
        if (got < 0) {
            pair.dead = true;
            return;
        }
        if (got == 0) {
            return;
        }
        if (pair.lingering) {
            pair.lingerUntil = nowSeconds() + kLingerSeconds;
            return;
        }
        if (pair.stage == Stage::Handshake) {
            const HttpParseState state = pair.http.feed(buffer, static_cast<size_t>(got));
            if (state == HttpParseState::Failed) {
                ++refused;
                answerAndClose(pair, simpleResponse(pair.http.errorStatus() > 0 ? pair.http.errorStatus() : 400, "Bad Request", "The request is not valid."));
            } else if (state == HttpParseState::Complete) {
                handshake(pair);
            }
            return;
        }
        if (pair.stage != Stage::Relay) {
            return;
        }
        if (!pair.frames.feed(buffer, static_cast<size_t>(got))) {
            close(pair, pair.frames.closeCode() != 0 ? pair.frames.closeCode() : ws::kCloseProtocol, "invalid frame");
            return;
        }
        ws::Message message;
        while (pair.stage == Stage::Relay && pair.frames.next(message)) {
            switch (message.opcode) {
            case ws::Opcode::Binary:
                bytesToHost += message.payload.size();
                pair.toTarget += message.payload;
                break;
            case ws::Opcode::Ping:
                pair.toWs += ws::encodeFrame(ws::Opcode::Pong, message.payload);
                break;
            case ws::Opcode::Pong:
                break;
            case ws::Opcode::Close: {
                std::uint16_t code = ws::kCloseNormal;
                std::string reason;
                if (!message.payload.empty() && !ws::decodeClose(message.payload, code, reason)) {
                    code = ws::kCloseProtocol;
                }
                close(pair, ws::validCloseCode(code) ? code : ws::kCloseProtocol, "");
                break;
            }
            default:
                close(pair, ws::kCloseUnsupported, "binary only");
                break;
            }
        }
        if (pair.toTarget.size() > kBridgeBufferLimit * 8) {
            close(pair, ws::kCloseTooBig, "too much data");
        }
    }

    void readTarget(Pair& pair) {
        char buffer[kReadChunk];
        const int got = pair.target->receive(buffer, sizeof(buffer));
        if (got < 0) {
            close(pair, ws::kCloseNormal, "the session ended");
            return;
        }
        if (got == 0) {
            return;
        }
        bytesFromHost += static_cast<std::uint64_t>(got);
        pair.toWs += ws::encodeFrame(ws::Opcode::Binary, std::string(buffer, static_cast<size_t>(got)));
    }

    static bool flush(TcpConnection& connection, std::string& data) {
        while (!data.empty()) {
            const int chunk = static_cast<int>(std::min<size_t>(data.size(), 64 * 1024));
            const int sent = connection.send(data.data(), chunk);
            if (sent < 0) {
                return false;
            }
            if (sent == 0) {
                return true;
            }
            data.erase(0, static_cast<size_t>(sent));
        }
        return true;
    }

    static void serviceTurned(Turned& turned, bool readable, double now) {
        if (readable) {
            char scratch[kReadChunk];
            for (int round = 0; round < 4; ++round) {
                const int got = turned.connection->receive(scratch, sizeof(scratch));
                if (got < 0) {
                    turned.done = true;
                    return;
                }
                if (got == 0) {
                    break;
                }
            }
        }
        if (!flush(*turned.connection, turned.pending)) {
            turned.done = true;
            return;
        }
        if (turned.pending.empty() && !turned.shut) {
            turned.connection->shutdownWrite();
            turned.shut = true;
        }
        if (now > turned.until) {
            turned.done = true;
        }
    }

    void loop() {
        std::vector<std::unique_ptr<Pair>> pairs;
        std::vector<Turned> turned;
        while (!stop.load()) {
            std::vector<TcpPollEntry> entries;
            entries.reserve(1 + pairs.size() * 2 + turned.size());
            TcpPollEntry listening;
            listening.listener = listener.get();
            entries.push_back(listening);
            for (const std::unique_ptr<Pair>& pair : pairs) {
                TcpPollEntry wsEntry;
                wsEntry.connection = pair->ws.get();
                wsEntry.wantWrite = !pair->toWs.empty();
                entries.push_back(wsEntry);
                TcpPollEntry targetEntry;
                targetEntry.connection = pair->target ? pair->target.get() : pair->ws.get();
                targetEntry.wantWrite = pair->target && !pair->toTarget.empty();
                entries.push_back(targetEntry);
            }
            const size_t polledPairs = pairs.size();
            const size_t polledTurned = turned.size();
            for (const Turned& item : turned) {
                TcpPollEntry entry;
                entry.connection = item.connection.get();
                entry.wantWrite = !item.pending.empty();
                entries.push_back(entry);
            }
            tcpPoll(entries, kPollMs);
            if (stop.load()) {
                break;
            }
            const double now = nowSeconds();
            if (entries[0].readable) {
                while (std::unique_ptr<TcpConnection> connection = listener->accept()) {
                    ++accepted;
                    if (pairs.size() >= kBridgeMaxConnections) {
                        ++refused;
                        std::string busy = simpleResponse(503, "Service Unavailable", "All places are taken.");
                        if (turned.size() >= kBridgeMaxConnections) {
                            connection->send(busy.data(), static_cast<int>(busy.size()));
                            continue;
                        }
                        Turned item;
                        item.connection = std::move(connection);
                        item.pending = std::move(busy);
                        item.until = now + kClosingSeconds;
                        serviceTurned(item, false, now);
                        if (!item.done) {
                            turned.push_back(std::move(item));
                        }
                        continue;
                    }
                    std::unique_ptr<Pair> pair = std::make_unique<Pair>();
                    pair->ws = std::move(connection);
                    pair->started = now;
                    pairs.push_back(std::move(pair));
                }
            }
            for (size_t i = 0; i < pairs.size(); ++i) {
                Pair& pair = *pairs[i];
                if (i >= polledPairs) {
                    continue;
                }
                const TcpPollEntry& wsEntry = entries[1 + i * 2];
                const TcpPollEntry& targetEntry = entries[2 + i * 2];
                if (wsEntry.broken && !wsEntry.readable) {
                    pair.dead = true;
                    continue;
                }
                if (wsEntry.readable && (pair.stage == Stage::Closing || pair.toTarget.size() < kBridgeBufferLimit)) {
                    readWs(pair);
                }
                if (pair.target && targetEntry.readable && pair.stage == Stage::Relay && pair.toWs.size() < kBridgeBufferLimit) {
                    readTarget(pair);
                } else if (pair.target && targetEntry.broken && pair.stage == Stage::Relay) {
                    close(pair, ws::kCloseNormal, "the session ended");
                }
                if (pair.stage == Stage::Handshake && now - pair.started > kBridgeHandshakeSeconds) {
                    ++refused;
                    pair.dead = true;
                }
                if (pair.stage == Stage::Closing && (now - pair.closingSince > kClosingSeconds || (pair.lingering && now > pair.lingerUntil))) {
                    pair.dead = true;
                }
            }
            for (std::unique_ptr<Pair>& pair : pairs) {
                if (pair->dead) {
                    continue;
                }
                if (!flush(*pair->ws, pair->toWs)) {
                    pair->dead = true;
                    continue;
                }
                if (pair->target && !flush(*pair->target, pair->toTarget)) {
                    close(*pair, ws::kCloseNormal, "the session ended");
                    pair->toTarget.clear();
                }
                if (pair->stage == Stage::Closing && pair->toWs.empty() && !pair->lingering) {
                    pair->ws->shutdownWrite();
                    pair->lingering = true;
                    pair->lingerUntil = nowSeconds() + kLingerSeconds;
                }
            }
            for (size_t i = 0; i < turned.size(); ++i) {
                const bool readable = i < polledTurned && entries[1 + polledPairs * 2 + i].readable;
                serviceTurned(turned[i], readable, now);
            }
            turned.erase(std::remove_if(turned.begin(), turned.end(), [](const Turned& item) { return item.done; }), turned.end());
            pairs.erase(std::remove_if(pairs.begin(), pairs.end(), [](const std::unique_ptr<Pair>& pair) { return pair->dead; }), pairs.end());
            active = pairs.size();
        }
        turned.clear();
        pairs.clear();
        active = 0;
    }
};

WsBridge::WsBridge() : state_(std::make_shared<State>()) {}

WsBridge::~WsBridge() {
    stop();
}

bool WsBridge::start(int listenPort, int targetPort, std::string& error) {
    stop();
    if (targetPort < 1 || targetPort > 65535) {
        error = "The port of the session is not valid";
        return false;
    }
    std::unique_ptr<TcpListener> listener = std::make_unique<TcpListener>();
    if (!listener->open(listenPort, false, error)) {
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(state_->mutex);
        state_->listener = std::move(listener);
    }
    state_->stop = false;
    state_->port = state_->listener->port();
    state_->targetPort = targetPort;
    state_->accepted = 0;
    state_->relayed = 0;
    state_->refused = 0;
    state_->pages = 0;
    state_->bytesToHost = 0;
    state_->bytesFromHost = 0;
    state_->running = true;
    thread_.start([keep = state_]() { keep->loop(); });
    return true;
}

void WsBridge::stop() {
    state_->stop = true;
    thread_.stop(5.0);
    std::lock_guard<std::mutex> lock(state_->mutex);
    if (state_->listener) {
        state_->listener->close();
        state_->listener.reset();
    }
    state_->running = false;
    state_->port = 0;
}

bool WsBridge::running() const {
    return state_->running.load();
}

int WsBridge::port() const {
    return state_->port.load();
}

int WsBridge::targetPort() const {
    return state_->targetPort.load();
}

BridgeStats WsBridge::stats() const {
    BridgeStats out;
    out.accepted = state_->accepted.load();
    out.relayed = state_->relayed.load();
    out.refused = state_->refused.load();
    out.pages = state_->pages.load();
    out.bytesToHost = state_->bytesToHost.load();
    out.bytesFromHost = state_->bytesFromHost.load();
    out.active = state_->active.load();
    return out;
}

}
