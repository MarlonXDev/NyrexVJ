#include "control/twitch_chat.hpp"

#include "core/guarded.hpp"
#include "control/tcp_socket.hpp"
#include "core/log.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <random>

namespace nvj {

namespace {

constexpr size_t kMaxQueuedLines = 200;
constexpr size_t kMaxLineBytes = 4096;

bool waitWhileRunning(const std::atomic<bool>& running, int milliseconds) {
    for (int waited = 0; waited < milliseconds && running.load(); waited += 100) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    return running.load();
}

bool sendText(TcpConnection& connection, const std::string& text) {
    size_t sent = 0;
    int waits = 0;
    while (sent < text.size()) {
        const int written = connection.send(text.data() + sent, static_cast<int>(text.size() - sent));
        if (written < 0) {
            return false;
        }
        if (written == 0) {
            if (++waits > 200) {
                return false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }
        sent += static_cast<size_t>(written);
    }
    return true;
}

}

bool parseTwitchPrivmsg(const std::string& line, TwitchLine& out) {
    if (line.size() > kMaxLineBytes) {
        return false;
    }
    size_t at = 0;
    if (!line.empty() && line[0] == '@') {
        const size_t space = line.find(' ');
        if (space == std::string::npos) {
            return false;
        }
        at = space + 1;
    }
    if (at >= line.size() || line[at] != ':') {
        return false;
    }
    const size_t bang = line.find('!', at);
    const size_t command = line.find(" PRIVMSG #", at);
    if (bang == std::string::npos || command == std::string::npos || bang > command) {
        return false;
    }
    const size_t text = line.find(" :", command + 10);
    if (text == std::string::npos) {
        return false;
    }
    out.user = line.substr(at + 1, bang - at - 1);
    out.text = line.substr(text + 2);
    while (!out.text.empty() && (out.text.back() == '\r' || out.text.back() == '\n')) {
        out.text.pop_back();
    }
    return !out.user.empty();
}

std::string normalizeTwitchCommand(const std::string& command) {
    std::string out;
    for (const char c : command) {
        if (c == '!' && out.empty()) {
            continue;
        }
        const char lower = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
        if ((lower >= 'a' && lower <= 'z') || (lower >= '0' && lower <= '9') || lower == '_') {
            out += lower;
        } else {
            return std::string();
        }
        if (out.size() > kMaxTwitchCommandText) {
            return std::string();
        }
    }
    return out;
}

std::string twitchChatCommand(const std::string& text) {
    if (text.empty() || text[0] != '!') {
        return std::string();
    }
    const size_t end = text.find(' ');
    return normalizeTwitchCommand(text.substr(1, end == std::string::npos ? std::string::npos : end - 1));
}

bool validTwitchChannel(const std::string& channel) {
    if (channel.size() < 3 || channel.size() > 25) {
        return false;
    }
    for (const char c : channel) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
        if (!ok) {
            return false;
        }
    }
    return true;
}

TwitchChat::~TwitchChat() {
    stop();
}

void TwitchChat::stop() {
    running_ = false;
    if (thread_.joinable()) {
        thread_.join();
    }
    connected_ = false;
}

void TwitchChat::configure(bool enabled, const std::string& channel, const std::string& host, int port) {
    std::string lowered = channel;
    std::transform(lowered.begin(), lowered.end(), lowered.begin(), [](unsigned char c) { return static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c); });
    if (enabled == enabled_ && lowered == channel_ && host == host_ && port == port_) {
        return;
    }
    stop();
    enabled_ = enabled;
    channel_ = lowered;
    host_ = host;
    port_ = port;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        lines_.clear();
        status_ = enabled ? (validTwitchChannel(lowered) ? "Connecting" : "The channel name is not valid") : "Off";
    }
    if (!enabled || !validTwitchChannel(lowered)) {
        return;
    }
    running_ = true;
    thread_ = std::thread(guarded("Twitch chat", [this, lowered, host, port]() { run(lowered, host, port); }));
}

void TwitchChat::take(std::vector<TwitchLine>& out) {
    std::lock_guard<std::mutex> lock(mutex_);
    out.insert(out.end(), lines_.begin(), lines_.end());
    lines_.clear();
}

std::string TwitchChat::status() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return status_;
}

void TwitchChat::run(std::string channel, std::string host, int port) {
    std::mt19937 random(static_cast<unsigned>(std::chrono::steady_clock::now().time_since_epoch().count()));
    while (running_.load()) {
        std::string error;
        std::unique_ptr<TcpConnection> connection = tcpConnect(host, port, 5000, error, [this]() { return !running_.load(); });
        if (!connection || !connection->isOpen()) {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                status_ = "Cannot reach Twitch: " + error;
            }
            if (!waitWhileRunning(running_, 10000)) {
                break;
            }
            continue;
        }
        const std::string nick = "justinfan" + std::to_string(10000 + random() % 80000);
        if (!sendText(*connection, "NICK " + nick + "\r\nJOIN #" + channel + "\r\n")) {
            connection->close();
            continue;
        }
        connected_ = true;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            status_ = "Connected to #" + channel;
        }
        logLine("Twitch chat connected to #" + channel);
        std::string pending;
        char buffer[4096];
        while (running_.load() && connection->isOpen()) {
            std::vector<TcpPollEntry> entries(1);
            entries[0].connection = connection.get();
            tcpPoll(entries, 200);
            if (entries[0].broken) {
                break;
            }
            if (!entries[0].readable) {
                continue;
            }
            const int got = connection->receive(buffer, static_cast<int>(sizeof(buffer)));
            if (got < 0) {
                break;
            }
            if (got == 0) {
                continue;
            }
            pending.append(buffer, static_cast<size_t>(got));
            if (pending.size() > 65536) {
                pending.clear();
            }
            size_t end = 0;
            while ((end = pending.find("\r\n")) != std::string::npos) {
                const std::string line = pending.substr(0, end);
                pending.erase(0, end + 2);
                if (line.rfind("PING", 0) == 0) {
                    sendText(*connection, "PONG" + line.substr(4) + "\r\n");
                    continue;
                }
                TwitchLine parsed;
                if (parseTwitchPrivmsg(line, parsed)) {
                    std::lock_guard<std::mutex> lock(mutex_);
                    if (lines_.size() < kMaxQueuedLines) {
                        lines_.push_back(std::move(parsed));
                    }
                }
            }
        }
        connection->close();
        connected_ = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            status_ = "The connection to Twitch ended, trying again";
        }
        if (!waitWhileRunning(running_, 5000)) {
            break;
        }
    }
}

}
