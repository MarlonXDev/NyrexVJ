#pragma once

#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace nvj {

struct TwitchCommand {
    std::string command;
    std::string target;
    bool operator==(const TwitchCommand&) const = default;
};

struct TwitchLine {
    std::string user;
    std::string text;
};

constexpr size_t kMaxTwitchCommands = 32;
constexpr size_t kMaxTwitchCommandText = 32;

bool parseTwitchPrivmsg(const std::string& line, TwitchLine& out);
std::string twitchChatCommand(const std::string& text);
bool validTwitchChannel(const std::string& channel);
std::string normalizeTwitchCommand(const std::string& command);

class TwitchChat {
public:
    TwitchChat() = default;
    ~TwitchChat();
    TwitchChat(const TwitchChat&) = delete;
    TwitchChat& operator=(const TwitchChat&) = delete;

    void configure(bool enabled, const std::string& channel, const std::string& host = "irc.chat.twitch.tv", int port = 6667);
    void take(std::vector<TwitchLine>& out);
    std::string status() const;
    bool connected() const { return connected_.load(); }

private:
    void stop();
    void run(std::string channel, std::string host, int port);

    std::thread thread_;
    std::atomic<bool> running_{false};
    std::atomic<bool> connected_{false};
    mutable std::mutex mutex_;
    std::vector<TwitchLine> lines_;
    std::string status_;
    bool enabled_ = false;
    std::string channel_;
    std::string host_;
    int port_ = 0;
};

}
