#pragma once

#include "control/api_hub.hpp"
#include "core/ws_codec.hpp"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace nvj::api {

constexpr int kWsSchemaVersion = 1;
constexpr const char* kWsSubprotocol = "nyrexvj.v1";
constexpr const char* kWsPath = "/api/v1/ws";

struct WsLimits {
    size_t maxMessageBytes = 8192;
    double messagesPerSecond = 50.0;
    double messageBurst = 100.0;
    int strikesToClose = 100;
    double strikeWindow = 10.0;
    int invalidToClose = 10;
    size_t maxPending = 16;
    size_t maxSubscriptions = 16;
    size_t maxTopicsPerMessage = 16;
    size_t highWaterBytes = 262144;
    size_t closeWaterBytes = 1048576;
    double slowSeconds = 10.0;
    double authSeconds = 5.0;
    double pingSeconds = 20.0;
    double pongSeconds = 10.0;
    double commandSeconds = 1.0;
    double closeSeconds = 2.0;
    int defaultRate = 10;
    int maxRate = 30;
};

struct WsConfig {
    std::string token;
    std::string appVersion;
    bool allowWrite = false;
    WsLimits limits;
};

struct WsCounters {
    std::uint64_t messagesIn = 0;
    std::uint64_t messagesOut = 0;
    std::uint64_t bytesIn = 0;
    std::uint64_t bytesOut = 0;
    std::uint64_t dropped = 0;
    std::uint64_t errors = 0;
    std::uint64_t commands = 0;
    std::uint64_t states = 0;
    std::uint64_t deltas = 0;
};

enum class WsAuthEvent { None, Failed, Succeeded };

class WsSession {
public:
    WsSession(Hub& hub, const WsConfig& config, bool authenticated, double now);
    ~WsSession();
    WsSession(const WsSession&) = delete;
    WsSession& operator=(const WsSession&) = delete;

    void receive(const char* data, size_t size, double now);
    void update(double now);
    void shutdown(std::uint16_t code, const std::string& reason, double now);

    const char* output() const { return out_.data() + outOffset_; }
    size_t outputSize() const { return out_.size() - outOffset_; }
    void consume(size_t bytes);

    bool closing() const { return closing_; }
    bool finished(double now) const;
    bool authenticated() const { return authenticated_; }
    WsAuthEvent takeAuthEvent();
    std::uint16_t closeCode() const { return closeCode_; }
    const std::string& closeReason() const { return closeReason_; }
    const WsCounters& counters() const { return counters_; }
    size_t subscriptions() const { return subscriptions_.size(); }
    size_t pendingCommands() const { return pending_.size(); }
    int rate() const { return rate_; }

private:
    enum class Topic { Status, Layers, Decks, Outputs, Controls };

    struct Subscription {
        Topic topic = Topic::Status;
        std::string name;
        std::string prefix;
        std::vector<int> indexes;
        std::vector<std::int64_t> lastControls;
        std::map<std::string, nlohmann::json> lastMap;
        std::uint64_t seq = 0;
    };

    struct Pending {
        std::shared_ptr<Ticket> ticket;
        nlohmann::json id;
        std::string control;
        double started = 0.0;
    };

    using json = nlohmann::json;

    void handleMessage(const ws::Message& message, double now);
    void handleText(const std::string& text, double now);
    void handleAuth(const json& message, const json& id, double now);
    void handleSubscribe(const json& message, const json& id);
    void handleUnsubscribe(const json& message, const json& id);
    void handleControl(const json& message, const json& id, double now);
    void handleTitle(const json& message, const json& id, double now);
    void submitCommand(const Command& command, const std::string& name, const json& id, double now);
    void handleResync(const json& id);
    bool admit(double now);
    void queueJson(const json& message);
    void queueFrame(ws::Opcode opcode, const std::string& payload);
    void queueError(const json& id, const std::string& code, const std::string& message);
    void queueAck(const json& id, json extra);
    void queueHello();
    void close(std::uint16_t code, const std::string& reason, double now);
    void invalid(const json& id, const std::string& code, const std::string& message, double now);
    bool parseId(const json& message, json& id);
    void sendState(Subscription& subscription, const Snapshot& snapshot);
    void sendDelta(Subscription& subscription, const Snapshot& snapshot);
    void pollPending(double now);
    void pollDeltas(double now);
    bool buildSubscription(const std::string& name, Subscription& out, std::string& error);

    Hub& hub_;
    WsConfig config_;
    ws::FrameParser parser_;
    bool authenticated_ = false;
    WsAuthEvent authEvent_ = WsAuthEvent::None;
    bool closing_ = false;
    bool peerClosed_ = false;
    std::uint16_t closeCode_ = 0;
    std::string closeReason_;
    double closeStarted_ = 0.0;
    double created_ = 0.0;
    double lastActivity_ = 0.0;
    double pingSent_ = 0.0;
    bool awaitingPong_ = false;
    std::uint64_t pings_ = 0;
    double tokens_ = 0.0;
    double tokensUpdated_ = 0.0;
    int strikes_ = 0;
    double strikeStart_ = 0.0;
    double lastLimitedReply_ = -10.0;
    int invalidInRow_ = 0;
    double slowSince_ = -1.0;
    int rate_ = 10;
    double nextDelta_ = 0.0;
    std::uint64_t lastRevision_ = 0;
    std::string out_;
    size_t outOffset_ = 0;
    std::vector<Subscription> subscriptions_;
    std::vector<Pending> pending_;
    WsCounters counters_;
};

std::vector<std::string> wsTopicNames();

}
