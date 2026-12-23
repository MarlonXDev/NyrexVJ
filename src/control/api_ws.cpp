#include "control/api_ws.hpp"

#include "control/api_json.hpp"
#include "control/api_security.hpp"
#include "control/control_targets.hpp"

#include <algorithm>
#include <cmath>
#include <set>

namespace nvj::api {

using json = nlohmann::json;

namespace {

constexpr size_t kMaxIdBytes = 64;
constexpr size_t kMaxTopicBytes = 80;
constexpr size_t kMaxPrefixBytes = 64;
constexpr size_t kMaxControlIdBytes = 128;

std::string dump(const json& message) {
    return message.dump(-1, ' ', false, json::error_handler_t::replace);
}

float valueAt(const Snapshot& snapshot, int index) {
    return index >= 0 && static_cast<size_t>(index) < snapshot.controlValues.size() ? snapshot.controlValues[static_cast<size_t>(index)] : 0.0f;
}

std::int64_t quantize(float value) {
    if (!std::isfinite(value)) {
        return 0;
    }
    return static_cast<std::int64_t>(std::llround(static_cast<double>(value) * 10000.0));
}

std::map<std::string, json> statusMap(const Snapshot& snapshot) {
    std::map<std::string, json> map;
    map["version"] = snapshot.appVersion;
    map["composition"] = snapshot.composition;
    map["bpm"] = num(snapshot.bpm);
    map["beatsPerBar"] = snapshot.beatsPerBar;
    map["activeDeck"] = snapshot.activeDeck + 1;
    map["blackout"] = snapshot.blackout;
    map["masterLevel"] = num(snapshot.masterLevel);
    map["fps"] = static_cast<int>(std::lround(static_cast<double>(snapshot.fps)));
    map["width"] = snapshot.width;
    map["height"] = snapshot.height;
    map["audioActive"] = snapshot.audioActive;
    return map;
}

std::map<std::string, json> layersMap(const Snapshot& snapshot) {
    std::map<std::string, json> map;
    for (int layer = 0; layer < std::clamp(snapshot.layerCount, 1, kLayers); ++layer) {
        json node = layerJson(snapshot, layer);
        node.erase("index");
        map[std::to_string(layer + 1)] = std::move(node);
    }
    return map;
}

std::map<std::string, json> decksMap(const Snapshot& snapshot) {
    std::map<std::string, json> map;
    for (int deck = 0; deck < kDecks; ++deck) {
        json node = deckJson(snapshot, deck);
        node.erase("index");
        std::string key = std::to_string(deck + 1);
        if (key.size() < 2) {
            key = "0" + key;
        }
        map[key] = std::move(node);
    }
    return map;
}

std::map<std::string, json> outputsMap(const Snapshot& snapshot) {
    std::map<std::string, json> map;
    int number = 0;
    for (const OutputInfo& output : snapshot.outputs) {
        json node = outputJson(output, ++number);
        node.erase("index");
        map[std::to_string(number)] = std::move(node);
    }
    return map;
}

}

std::vector<std::string> wsTopicNames() {
    return {"status", "layers", "decks", "outputs", "controls"};
}

WsSession::WsSession(Hub& hub, const WsConfig& config, bool authenticated, double now)
    : hub_(hub), config_(config), parser_(config.limits.maxMessageBytes, true), authenticated_(authenticated) {
    created_ = now;
    lastActivity_ = now;
    tokensUpdated_ = now;
    tokens_ = config_.limits.messageBurst;
    strikeStart_ = now;
    rate_ = std::clamp(config_.limits.defaultRate, 1, std::max(1, config_.limits.maxRate));
    if (authenticated_) {
        authEvent_ = WsAuthEvent::Succeeded;
        queueHello();
    }
}

WsSession::~WsSession() {
    for (Pending& item : pending_) {
        item.ticket->cancel();
    }
}

WsAuthEvent WsSession::takeAuthEvent() {
    const WsAuthEvent event = authEvent_;
    authEvent_ = WsAuthEvent::None;
    return event;
}

bool WsSession::finished(double now) const {
    return closing_ && (outputSize() == 0 || now - closeStarted_ >= config_.limits.closeSeconds);
}

void WsSession::consume(size_t bytes) {
    outOffset_ = std::min(out_.size(), outOffset_ + bytes);
    counters_.bytesOut += bytes;
    if (outOffset_ == out_.size()) {
        out_.clear();
        outOffset_ = 0;
    } else if (outOffset_ > 65536) {
        out_.erase(0, outOffset_);
        outOffset_ = 0;
    }
}

void WsSession::queueFrame(ws::Opcode opcode, const std::string& payload) {
    out_ += ws::encodeFrame(opcode, payload);
    ++counters_.messagesOut;
}

void WsSession::queueJson(const json& message) {
    queueFrame(ws::Opcode::Text, dump(message));
}

void WsSession::queueError(const json& id, const std::string& code, const std::string& message) {
    json node;
    node["type"] = "error";
    node["code"] = code;
    node["message"] = message;
    if (!id.is_null()) {
        node["id"] = id;
    }
    ++counters_.errors;
    queueJson(node);
}

void WsSession::queueAck(const json& id, json extra) {
    json node = extra.is_object() ? std::move(extra) : json::object();
    node["type"] = "ack";
    node["ok"] = true;
    if (!id.is_null()) {
        node["id"] = id;
    }
    queueJson(node);
}

void WsSession::queueHello() {
    json node;
    node["type"] = "hello";
    node["version"] = kWsSchemaVersion;
    node["apiVersion"] = kApiVersion;
    node["app"] = config_.appVersion;
    node["rights"] = config_.allowWrite ? json::array({"read", "write"}) : json::array({"read"});
    node["topics"] = wsTopicNames();
    node["rate"] = rate_;
    node["limits"]["maxMessageBytes"] = config_.limits.maxMessageBytes;
    node["limits"]["messagesPerSecond"] = config_.limits.messagesPerSecond;
    node["limits"]["maxSubscriptions"] = config_.limits.maxSubscriptions;
    node["limits"]["maxPending"] = config_.limits.maxPending;
    node["limits"]["maxRate"] = config_.limits.maxRate;
    const std::shared_ptr<const Snapshot> snapshot = hub_.snapshot();
    node["revision"] = snapshot ? snapshot->revision : 0;
    queueJson(node);
}

void WsSession::close(std::uint16_t code, const std::string& reason, double now) {
    if (closing_) {
        return;
    }
    closing_ = true;
    closeCode_ = code;
    closeReason_ = reason;
    closeStarted_ = now;
    for (Pending& item : pending_) {
        item.ticket->cancel();
    }
    pending_.clear();
    out_ += ws::encodeClose(code, reason);
    ++counters_.messagesOut;
}

void WsSession::shutdown(std::uint16_t code, const std::string& reason, double now) {
    close(code, reason, now);
}

bool WsSession::admit(double now) {
    const double elapsed = std::max(0.0, now - tokensUpdated_);
    tokensUpdated_ = now;
    tokens_ = std::min(config_.limits.messageBurst, tokens_ + elapsed * config_.limits.messagesPerSecond);
    if (tokens_ >= 1.0) {
        tokens_ -= 1.0;
        return true;
    }
    ++counters_.dropped;
    if (now - strikeStart_ > config_.limits.strikeWindow) {
        strikeStart_ = now;
        strikes_ = 0;
    }
    if (++strikes_ >= config_.limits.strikesToClose) {
        close(ws::kClosePolicy, "Too many messages", now);
        return false;
    }
    if (now - lastLimitedReply_ >= 1.0) {
        lastLimitedReply_ = now;
        queueError(nullptr, "rate_limited", "Too many messages, slow down");
    }
    return false;
}

void WsSession::receive(const char* data, size_t size, double now) {
    if (closing_) {
        return;
    }
    counters_.bytesIn += size;
    const bool ok = parser_.feed(data, size);
    ws::Message message;
    while (!closing_ && parser_.next(message)) {
        handleMessage(message, now);
    }
    if (!ok && !closing_) {
        close(parser_.closeCode(), parser_.error(), now);
    }
}

void WsSession::handleMessage(const ws::Message& message, double now) {
    ++counters_.messagesIn;
    awaitingPong_ = false;
    lastActivity_ = now;
    if (message.opcode == ws::Opcode::Close) {
        std::uint16_t code = 1005;
        std::string reason;
        ws::decodeClose(message.payload, code, reason);
        peerClosed_ = true;
        close(code == 1005 ? ws::kCloseNormal : code, "", now);
        return;
    }
    if (!admit(now)) {
        return;
    }
    switch (message.opcode) {
    case ws::Opcode::Ping:
        queueFrame(ws::Opcode::Pong, message.payload);
        break;
    case ws::Opcode::Pong:
        break;
    case ws::Opcode::Binary:
        close(ws::kCloseUnsupported, "Only text messages are supported", now);
        break;
    case ws::Opcode::Text:
        handleText(message.payload, now);
        break;
    default:
        break;
    }
}

bool WsSession::parseId(const json& message, json& id) {
    id = nullptr;
    const auto found = message.find("id");
    if (found == message.end()) {
        return true;
    }
    if (found->is_string() && found->get_ref<const std::string&>().size() <= kMaxIdBytes) {
        id = *found;
        return true;
    }
    if (found->is_number_integer()) {
        id = *found;
        return true;
    }
    return false;
}

void WsSession::invalid(const json& id, const std::string& code, const std::string& message, double now) {
    queueError(id, code, message);
    if (++invalidInRow_ >= config_.limits.invalidToClose) {
        close(ws::kClosePolicy, "Too many invalid messages", now);
    }
}

void WsSession::handleText(const std::string& text, double now) {
    json message;
    bool good = jsonDepthOk(text);
    if (good) {
        message = json::parse(text, nullptr, false);
        good = !message.is_discarded() && message.is_object();
    }
    if (!good) {
        if (!authenticated_) {
            close(ws::kClosePolicy, "Authenticate first", now);
            return;
        }
        invalid(nullptr, "bad_json", "The message must be a JSON object that is not nested too deeply", now);
        return;
    }
    json id;
    if (!parseId(message, id)) {
        if (!authenticated_) {
            close(ws::kClosePolicy, "Authenticate first", now);
            return;
        }
        invalid(nullptr, "bad_message", "The id must be a string of at most 64 bytes or an integer", now);
        return;
    }
    const auto type = message.find("type");
    if (type == message.end() || !type->is_string()) {
        if (!authenticated_) {
            close(ws::kClosePolicy, "Authenticate first", now);
            return;
        }
        invalid(id, "bad_message", "The message needs a type", now);
        return;
    }
    const std::string& name = type->get_ref<const std::string&>();
    if (!authenticated_) {
        if (name != "auth") {
            close(ws::kClosePolicy, "Authenticate first", now);
            return;
        }
        handleAuth(message, id, now);
        return;
    }
    invalidInRow_ = 0;
    if (name == "auth") {
        queueAck(id, json::object());
    } else if (name == "subscribe") {
        handleSubscribe(message, id);
    } else if (name == "unsubscribe") {
        handleUnsubscribe(message, id);
    } else if (name == "control") {
        handleControl(message, id, now);
    } else if (name == "title") {
        handleTitle(message, id, now);
    } else if (name == "resync") {
        handleResync(id);
    } else if (name == "ping") {
        json node;
        node["type"] = "pong";
        if (!id.is_null()) {
            node["id"] = id;
        }
        queueJson(node);
    } else {
        invalid(id, "unknown_type", "This message type is not known", now);
    }
}

void WsSession::handleAuth(const json& message, const json& id, double now) {
    const auto token = message.find("token");
    const bool match = token != message.end() && token->is_string() && !config_.token.empty() && constantTimeEqual(token->get_ref<const std::string&>(), config_.token);
    if (!match) {
        authEvent_ = WsAuthEvent::Failed;
        queueError(id, "unauthorized", "A valid token is required");
        close(ws::kClosePolicy, "unauthorized", now);
        return;
    }
    authenticated_ = true;
    authEvent_ = WsAuthEvent::Succeeded;
    queueHello();
    queueAck(id, json::object());
}

bool WsSession::buildSubscription(const std::string& name, Subscription& out, std::string& error) {
    out = Subscription();
    out.name = name;
    if (name.empty() || name.size() > kMaxTopicBytes) {
        error = "The topic name is not valid";
        return false;
    }
    if (name == "status") {
        out.topic = Topic::Status;
    } else if (name == "layers") {
        out.topic = Topic::Layers;
    } else if (name == "decks") {
        out.topic = Topic::Decks;
    } else if (name == "outputs") {
        out.topic = Topic::Outputs;
    } else if (name == "controls" || name.compare(0, 9, "controls:") == 0) {
        out.topic = Topic::Controls;
        out.prefix = name.size() > 9 ? name.substr(9) : std::string();
        if (name != "controls" && (out.prefix.empty() || out.prefix.size() > kMaxPrefixBytes)) {
            error = "The prefix of the controls is not valid";
            return false;
        }
        const auto& targets = controlTargets();
        for (size_t i = 0; i < targets.size(); ++i) {
            const ControlTarget& target = targets[i];
            const bool asked = out.prefix.find("/fx/") != std::string::npos || (transformTarget(target) && out.prefix.find("transform") != std::string::npos) || (sourceTarget(target) && out.prefix.find("source") != std::string::npos);
            if (deepEffectTarget(target) && !asked) {
                continue;
            }
            if (out.prefix.empty() || target.id.compare(0, out.prefix.size(), out.prefix) == 0) {
                out.indexes.push_back(static_cast<int>(i));
            }
        }
        if (out.indexes.empty()) {
            error = "No control starts with this prefix";
            return false;
        }
    } else {
        error = "This topic is not known";
        return false;
    }
    return true;
}

void WsSession::sendState(Subscription& subscription, const Snapshot& snapshot) {
    json data = json::object();
    if (subscription.topic == Topic::Controls) {
        const auto& targets = controlTargets();
        subscription.lastControls.assign(subscription.indexes.size(), 0);
        for (size_t i = 0; i < subscription.indexes.size(); ++i) {
            const float value = valueAt(snapshot, subscription.indexes[i]);
            subscription.lastControls[i] = quantize(value);
            data[targets[static_cast<size_t>(subscription.indexes[i])].id] = num(value);
        }
    } else {
        std::map<std::string, json> map;
        switch (subscription.topic) {
        case Topic::Status:
            map = statusMap(snapshot);
            break;
        case Topic::Layers:
            map = layersMap(snapshot);
            break;
        case Topic::Decks:
            map = decksMap(snapshot);
            break;
        default:
            map = outputsMap(snapshot);
            break;
        }
        for (const auto& entry : map) {
            data[entry.first] = entry.second;
        }
        subscription.lastMap = std::move(map);
    }
    json node;
    node["type"] = "state";
    node["topic"] = subscription.name;
    node["seq"] = ++subscription.seq;
    node["revision"] = snapshot.revision;
    node["data"] = std::move(data);
    ++counters_.states;
    queueJson(node);
}

void WsSession::sendDelta(Subscription& subscription, const Snapshot& snapshot) {
    json changes = json::object();
    size_t total = 0;
    if (subscription.topic == Topic::Controls) {
        const auto& targets = controlTargets();
        total = subscription.indexes.size();
        std::vector<std::int64_t> current(total);
        for (size_t i = 0; i < total; ++i) {
            const float value = valueAt(snapshot, subscription.indexes[i]);
            current[i] = quantize(value);
            if (current[i] != subscription.lastControls[i]) {
                changes[targets[static_cast<size_t>(subscription.indexes[i])].id] = num(value);
            }
        }
        if (changes.empty()) {
            return;
        }
        if (changes.size() >= 16 && changes.size() * 2 > total) {
            sendState(subscription, snapshot);
            return;
        }
        subscription.lastControls = std::move(current);
    } else {
        std::map<std::string, json> map;
        switch (subscription.topic) {
        case Topic::Status:
            map = statusMap(snapshot);
            break;
        case Topic::Layers:
            map = layersMap(snapshot);
            break;
        case Topic::Decks:
            map = decksMap(snapshot);
            break;
        default:
            map = outputsMap(snapshot);
            break;
        }
        total = map.size();
        for (const auto& entry : map) {
            const auto known = subscription.lastMap.find(entry.first);
            if (known == subscription.lastMap.end() || known->second != entry.second) {
                changes[entry.first] = entry.second;
            }
        }
        if (changes.empty()) {
            return;
        }
        subscription.lastMap = std::move(map);
    }
    json node;
    node["type"] = "delta";
    node["topic"] = subscription.name;
    node["seq"] = ++subscription.seq;
    node["revision"] = snapshot.revision;
    node["changes"] = std::move(changes);
    ++counters_.deltas;
    queueJson(node);
}

void WsSession::handleSubscribe(const json& message, const json& id) {
    const auto topics = message.find("topics");
    if (topics == message.end() || !topics->is_array() || topics->empty() || topics->size() > config_.limits.maxTopicsPerMessage) {
        queueError(id, "bad_message", "topics must be a list of 1 to " + std::to_string(config_.limits.maxTopicsPerMessage) + " topic names");
        return;
    }
    int newRate = rate_;
    const auto rate = message.find("rate");
    if (rate != message.end()) {
        if (!rate->is_number_integer() || rate->get<long long>() < 1 || rate->get<long long>() > config_.limits.maxRate) {
            queueError(id, "bad_rate", "rate must be a whole number from 1 to " + std::to_string(config_.limits.maxRate));
            return;
        }
        newRate = static_cast<int>(rate->get<long long>());
    }
    std::vector<Subscription> fresh;
    std::set<std::string> seen;
    for (const json& entry : *topics) {
        if (!entry.is_string()) {
            queueError(id, "bad_message", "A topic name must be a string");
            return;
        }
        const std::string& name = entry.get_ref<const std::string&>();
        if (!seen.insert(name).second) {
            continue;
        }
        Subscription subscription;
        std::string error;
        if (!buildSubscription(name, subscription, error)) {
            queueError(id, "unknown_topic", error);
            return;
        }
        fresh.push_back(std::move(subscription));
    }
    size_t kept = 0;
    for (const Subscription& existing : subscriptions_) {
        if (!seen.count(existing.name)) {
            ++kept;
        }
    }
    if (kept + fresh.size() > config_.limits.maxSubscriptions) {
        queueError(id, "too_many_subscriptions", "At most " + std::to_string(config_.limits.maxSubscriptions) + " topics can be subscribed");
        return;
    }
    const std::shared_ptr<const Snapshot> snapshot = hub_.snapshot();
    if (!snapshot) {
        queueError(id, "starting", "The state is not available yet");
        return;
    }
    if (newRate != rate_) {
        nextDelta_ = 0.0;
    }
    rate_ = newRate;
    json names = json::array();
    for (Subscription& subscription : fresh) {
        names.push_back(subscription.name);
        std::uint64_t seq = 0;
        for (auto it = subscriptions_.begin(); it != subscriptions_.end(); ++it) {
            if (it->name == subscription.name) {
                seq = it->seq;
                subscriptions_.erase(it);
                break;
            }
        }
        subscription.seq = seq;
        subscriptions_.push_back(std::move(subscription));
    }
    json extra;
    extra["topics"] = names;
    extra["rate"] = rate_;
    queueAck(id, std::move(extra));
    for (Subscription& subscription : subscriptions_) {
        if (seen.count(subscription.name)) {
            sendState(subscription, *snapshot);
        }
    }
    lastRevision_ = snapshot->revision;
}

void WsSession::handleUnsubscribe(const json& message, const json& id) {
    const auto topics = message.find("topics");
    if (topics == message.end() || !topics->is_array() || topics->size() > config_.limits.maxTopicsPerMessage) {
        queueError(id, "bad_message", "topics must be a list of topic names");
        return;
    }
    json removed = json::array();
    for (const json& entry : *topics) {
        if (!entry.is_string()) {
            queueError(id, "bad_message", "A topic name must be a string");
            return;
        }
        const std::string& name = entry.get_ref<const std::string&>();
        for (auto it = subscriptions_.begin(); it != subscriptions_.end(); ++it) {
            if (it->name == name) {
                subscriptions_.erase(it);
                removed.push_back(name);
                break;
            }
        }
    }
    json extra;
    extra["topics"] = removed;
    queueAck(id, std::move(extra));
}

void WsSession::handleResync(const json& id) {
    const std::shared_ptr<const Snapshot> snapshot = hub_.snapshot();
    if (!snapshot) {
        queueError(id, "starting", "The state is not available yet");
        return;
    }
    json extra;
    extra["topics"] = json::array();
    for (const Subscription& subscription : subscriptions_) {
        extra["topics"].push_back(subscription.name);
    }
    queueAck(id, std::move(extra));
    for (Subscription& subscription : subscriptions_) {
        sendState(subscription, *snapshot);
    }
    lastRevision_ = snapshot->revision;
}

void WsSession::handleControl(const json& message, const json& id, double now) {
    if (!config_.allowWrite) {
        queueError(id, "forbidden", "This connection is read only. Allow changes in Settings, Control, Web interface");
        return;
    }
    const auto control = message.find("control");
    if (control == message.end() || !control->is_string() || control->get_ref<const std::string&>().empty() || control->get_ref<const std::string&>().size() > kMaxControlIdBytes) {
        queueError(id, "bad_message", "control must be the id of a control");
        return;
    }
    const std::string& controlId = control->get_ref<const std::string&>();
    const int index = controlTargetIndex(controlId);
    if (index < 0) {
        queueError(id, "unknown_control", "This control does not exist");
        return;
    }
    float value = 1.0f;
    bool given = false;
    const auto raw = message.find("value");
    if (raw != message.end()) {
        if (raw->is_boolean()) {
            value = raw->get<bool>() ? 1.0f : 0.0f;
        } else if (raw->is_number()) {
            const double number = raw->get<double>();
            if (!std::isfinite(number) || number < 0.0 || number > 1.0) {
                queueError(id, "value_out_of_range", "The value must be between 0 and 1");
                return;
            }
            value = static_cast<float>(number);
        } else {
            queueError(id, "invalid_value", "The value must be a number or true or false");
            return;
        }
        given = true;
    }
    if (!given && controlTargets()[static_cast<size_t>(index)].kind != ControlKind::Trigger) {
        queueError(id, "missing_value", "This control needs a value");
        return;
    }
    if (pending_.size() >= config_.limits.maxPending) {
        queueError(id, "too_many_pending", "Wait for the answers to the commands that are still open");
        return;
    }
    Command command;
    command.type = CommandType::Control;
    command.control = index;
    command.value = value;
    submitCommand(command, controlId, id, now);
}

void WsSession::submitCommand(const Command& command, const std::string& name, const json& id, double now) {
    std::shared_ptr<Ticket> ticket = hub_.submit(command);
    if (!ticket) {
        queueError(id, "busy", "Too many commands are waiting");
        return;
    }
    ++counters_.commands;
    Pending item;
    item.ticket = std::move(ticket);
    item.id = id;
    item.control = name;
    item.started = now;
    pending_.push_back(std::move(item));
}

void WsSession::handleTitle(const json& message, const json& id, double now) {
    if (!config_.allowWrite) {
        queueError(id, "forbidden", "This connection is read only. Allow changes in Settings, Control, Web interface");
        return;
    }
    Command command;
    command.type = CommandType::Title;
    command.value = 1.0f;
    std::string error;
    if (!titleFromJson(message, command.text, error)) {
        queueError(id, "bad_message", error);
        return;
    }
    if (pending_.size() >= config_.limits.maxPending) {
        queueError(id, "too_many_pending", "Wait for the answers to the commands that are still open");
        return;
    }
    submitCommand(command, "title", id, now);
}

void WsSession::pollPending(double now) {
    for (size_t i = 0; i < pending_.size();) {
        Pending& item = pending_[i];
        Result result;
        bool done = false;
        bool timedOut = false;
        if (item.ticket->poll(result)) {
            done = true;
        } else if (now - item.started > config_.limits.commandSeconds) {
            if (item.ticket->cancel()) {
                timedOut = true;
            } else if (now - item.started > config_.limits.commandSeconds + 2.0) {
                timedOut = true;
            }
        }
        if (!done && !timedOut) {
            ++i;
            continue;
        }
        if (done && result.ok) {
            json node;
            node["type"] = "result";
            node["ok"] = true;
            node["control"] = item.control;
            node["value"] = num(result.value);
            if (!item.id.is_null()) {
                node["id"] = item.id;
            }
            queueJson(node);
        } else if (done) {
            queueError(item.id, result.code.empty() ? "failed" : result.code, result.message.empty() ? "The command failed" : result.message);
        } else {
            queueError(item.id, "timeout", "The program did not answer in time");
        }
        pending_.erase(pending_.begin() + static_cast<std::ptrdiff_t>(i));
    }
}

void WsSession::pollDeltas(double now) {
    if (subscriptions_.empty() || now < nextDelta_) {
        return;
    }
    if (outputSize() > config_.limits.highWaterBytes) {
        return;
    }
    const std::shared_ptr<const Snapshot> snapshot = hub_.snapshot();
    if (!snapshot || snapshot->revision == lastRevision_) {
        return;
    }
    for (Subscription& subscription : subscriptions_) {
        sendDelta(subscription, *snapshot);
    }
    lastRevision_ = snapshot->revision;
    nextDelta_ = now + 1.0 / static_cast<double>(std::max(1, rate_));
}

void WsSession::update(double now) {
    if (closing_) {
        return;
    }
    if (!authenticated_) {
        if (now - created_ > config_.limits.authSeconds) {
            close(ws::kClosePolicy, "Authentication timeout", now);
        }
        return;
    }
    pollPending(now);
    const size_t pendingBytes = outputSize();
    if (pendingBytes > config_.limits.closeWaterBytes) {
        close(ws::kCloseTryAgain, "Too slow to read", now);
        return;
    }
    if (pendingBytes > config_.limits.highWaterBytes) {
        if (slowSince_ < 0.0) {
            slowSince_ = now;
        } else if (now - slowSince_ > config_.limits.slowSeconds) {
            close(ws::kCloseTryAgain, "Too slow to read", now);
            return;
        }
    } else {
        slowSince_ = -1.0;
    }
    if (awaitingPong_) {
        if (now - pingSent_ > config_.limits.pongSeconds) {
            close(ws::kCloseGoingAway, "Ping timeout", now);
            return;
        }
    } else if (now - lastActivity_ >= config_.limits.pingSeconds) {
        queueFrame(ws::Opcode::Ping, std::to_string(++pings_));
        awaitingPong_ = true;
        pingSent_ = now;
    }
    pollDeltas(now);
}

}
