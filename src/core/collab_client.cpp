#include "core/collab_session.hpp"

#include <algorithm>

namespace nvj::collab {

namespace {

constexpr size_t kFramesPerPump = 128;

}

Client::Client(const ClientConfig& config, RandomSource random) : config_(config), random_(std::move(random)) {}

Client::~Client() {
    if (link_) {
        link_->close();
    }
}

void Client::pushEvent(Event::Kind kind, int site, const std::string& name, const std::string& detail, double now) {
    if (events_.size() >= 128) {
        events_.erase(events_.begin());
    }
    Event event;
    event.kind = kind;
    event.site = site;
    event.name = name;
    event.detail = detail;
    event.time = now;
    events_.push_back(std::move(event));
}

void Client::forgetSession() {
    session_.clear();
    seq_ = 0;
    synced_ = false;
    doc_ = Document();
    members_.clear();
}

void Client::connect(std::unique_ptr<Link> link, double now) {
    if (link_) {
        link_->close();
    }
    link_ = std::move(link);
    channel_ = Channel(false);
    reject_ = RejectInfo{};
    inFlight_ = false;
    waitingResync_ = false;
    haveReport_ = false;
    members_.clear();
    if (!link_) {
        state_ = State::Lost;
        return;
    }
    unsigned char bytes[kNonceBytes] = {};
    if (!random_(bytes, sizeof(bytes))) {
        state_ = State::Lost;
        link_->close();
        return;
    }
    clientNonce_ = hexEncode(bytes, sizeof(bytes));
    state_ = State::Handshake;
    connectedAt_ = now;
    lastReceived_ = now;
    lastSent_ = now;
    Json hello = message("hello");
    hello["minV"] = kMinProtocolVersion;
    hello["user"] = config_.userId;
    hello["cn"] = clientNonce_;
    if (synced_) {
        Json resume;
        resume["session"] = session_;
        resume["seq"] = seq_;
        hello["resume"] = resume;
    }
    send(hello, false);
}

void Client::disconnect(double now) {
    if (link_ && state_ == State::Online) {
        Json bye = message("bye");
        send(bye, true);
    }
    if (link_) {
        link_->close();
    }
    if (state_ != State::Rejected) {
        state_ = State::Idle;
    }
    inFlight_ = false;
    lastSent_ = now;
}

void Client::send(const Json& node, bool secure) {
    if (!link_) {
        return;
    }
    const std::string body = jsonText(node);
    if (body.size() + 1 + kTagBytes > kMaxFrameBytes) {
        return;
    }
    const std::string payload = secure ? channel_.seal(body) : channel_.sealPlain(body);
    ++stats_.framesOut;
    stats_.bytesOut += payload.size();
    if (!link_->send(payload)) {
        state_ = state_ == State::Rejected ? state_ : State::Lost;
    }
}

void Client::lose(double now, const std::string& text) {
    if (state_ == State::Rejected || state_ == State::Idle) {
        return;
    }
    state_ = State::Lost;
    inFlight_ = false;
    if (link_) {
        link_->close();
    }
    pushEvent(Event::Kind::Left, site_, std::string(), text, now);
}

void Client::update(double now) {
    if (!link_ || (state_ != State::Handshake && state_ != State::Online)) {
        return;
    }
    std::string payload;
    for (size_t i = 0; i < kFramesPerPump && link_ && (state_ == State::Handshake || state_ == State::Online) && link_->receive(payload); ++i) {
        handle(payload, now);
    }
    if (state_ == State::Handshake && now - connectedAt_ > config_.handshakeSeconds) {
        lose(now, "timeout");
        return;
    }
    if (state_ == State::Online) {
        if (now - lastReceived_ > config_.idleSeconds) {
            lose(now, "timeout");
            return;
        }
        if (now - lastSent_ >= config_.pingSeconds) {
            send(message("ping"), true);
            lastSent_ = now;
        }
    }
    if ((state_ == State::Handshake || state_ == State::Online) && link_ && !link_->open()) {
        std::string rest;
        if (!link_->receive(rest)) {
            lose(now, "closed");
        } else {
            handle(rest, now);
        }
    }
}

void Client::handle(const std::string& payload, double now) {
    std::string body;
    std::string error;
    bool plain = false;
    if (!channel_.open(payload, body, plain, error)) {
        ++stats_.malformed;
        lose(now, error);
        return;
    }
    ++stats_.framesIn;
    stats_.bytesIn += payload.size();
    lastReceived_ = now;
    const Json node = Json::parse(body, nullptr, false);
    std::string type;
    if (node.is_discarded() || !messageType(node, type)) {
        ++stats_.malformed;
        lose(now, "malformed");
        return;
    }
    if (plain) {
        if (type == "challenge" && state_ == State::Handshake && !channel_.isSecure()) {
            onChallenge(node, now);
        } else if (type == "reject" && state_ == State::Handshake) {
            onReject(node, now);
        } else {
            ++stats_.malformed;
            lose(now, "unexpected");
        }
        return;
    }
    if (type == "welcome" && state_ == State::Handshake) {
        onWelcome(node, now);
    } else if (state_ != State::Online) {
        ++stats_.malformed;
        lose(now, "unexpected");
    } else if (type == "change") {
        onChange(node, now);
    } else if (type == "result") {
        onResult(node, now);
    } else if (type == "snapshot") {
        onSnapshot(node, now);
    } else if (type == "roster") {
        onRoster(node);
    } else if (type == "pong") {
        return;
    } else if (type == "bye") {
        std::string why;
        readString(node, "why", why, 24);
        if (why == "kicked") {
            pushEvent(Event::Kind::Kicked, site_, std::string(), why, now);
        }
        lose(now, why.empty() ? "closed" : why);
    }
}

void Client::onChallenge(const Json& node, double now) {
    std::string hostNonce;
    std::vector<unsigned char> raw;
    if (!readString(node, "hn", hostNonce, kNonceBytes * 2) || hostNonce.size() != kNonceBytes * 2 || !hexDecode(hostNonce, raw)) {
        ++stats_.malformed;
        lose(now, "malformed");
        return;
    }
    const netsync::Bytes proof = authProof(config_.key, config_.userId, clientNonce_, hostNonce);
    channel_.secure(sessionKey(config_.key, config_.userId, clientNonce_, hostNonce));
    Json auth = message("auth");
    auth["proof"] = hexEncode(proof.data(), proof.size());
    send(auth, false);
}

void Client::onReject(const Json& node, double now) {
    RejectInfo info;
    std::string code;
    if (readString(node, "code", code, 16)) {
        rejectFromName(code, info.code);
    }
    readString(node, "text", info.text, 160);
    std::int64_t low = 0;
    std::int64_t high = 0;
    if (readInt(node, "min", low) && readInt(node, "max", high)) {
        info.minVersion = static_cast<int>(low);
        info.maxVersion = static_cast<int>(high);
    }
    info.valid = true;
    reject_ = info;
    state_ = State::Rejected;
    inFlight_ = false;
    if (link_) {
        link_->close();
    }
    pushEvent(Event::Kind::Rejected, 0, std::string(), rejectName(info.code), now);
}

void Client::onWelcome(const Json& node, double now) {
    std::int64_t site = 0;
    std::int64_t seq = 0;
    std::string roleText;
    std::string session;
    std::string mode;
    Role role = Role::Viewer;
    if (!readInt(node, "site", site) || !readInt(node, "seq", seq) || seq < 0 || !readString(node, "role", roleText, 16) || !roleFromName(roleText, role) || !readString(node, "session", session, 40) || !readString(node, "mode", mode, 12)) {
        ++stats_.malformed;
        lose(now, "malformed");
        return;
    }
    const bool sameSession = synced_ && session == session_;
    role_ = role;
    site_ = static_cast<int>(site);
    readString(node, "host", hostName_, kMaxNameBytes);
    state_ = State::Online;
    lastSent_ = now;
    const auto members = node.find("members");
    if (members != node.end()) {
        Json wrapper;
        wrapper["members"] = *members;
        onRoster(wrapper);
    }
    if (mode == "snapshot") {
        const auto doc = node.find("doc");
        std::string reason;
        Document fresh;
        if (doc == node.end() || !fresh.replaceRoot(*doc, reason)) {
            ++stats_.malformed;
            lose(now, "malformed");
            return;
        }
        doc_ = std::move(fresh);
        seq_ = static_cast<std::uint64_t>(seq);
        if (synced_) {
            resynced_ = true;
            ++stats_.resyncs;
            pushEvent(Event::Kind::Resynced, 0, std::string(), sameSession ? "gap" : "session", now);
        }
    } else if (mode == "log" && sameSession) {
        const auto entries = node.find("entries");
        if (entries == node.end() || !entries->is_array()) {
            ++stats_.malformed;
            lose(now, "malformed");
            return;
        }
        for (const Json& entry : *entries) {
            applyEntry(entry, now);
        }
        if (seq_ != static_cast<std::uint64_t>(seq)) {
            requestResync(now);
        }
    } else {
        ++stats_.malformed;
        lose(now, "malformed");
        return;
    }
    session_ = session;
    synced_ = true;
}

void Client::applyEntry(const Json& entry, double now) {
    std::int64_t seq = 0;
    std::int64_t site = 0;
    const auto list = entry.find("o");
    if (!entry.is_object() || !readInt(entry, "q", seq) || !readInt(entry, "s", site) || list == entry.end() || !list->is_array() || seq < 0) {
        ++stats_.malformed;
        requestResync(now);
        return;
    }
    const std::uint64_t number = static_cast<std::uint64_t>(seq);
    if (number <= seq_) {
        ++stats_.duplicates;
        return;
    }
    if (number != seq_ + 1) {
        requestResync(now);
        return;
    }
    RemoteChange change;
    change.seq = number;
    change.site = static_cast<int>(site);
    change.name = memberName(change.site);
    const auto flags = entry.find("x");
    bool diverged = false;
    size_t index = 0;
    for (const Json& item : *list) {
        Op op;
        std::string reason;
        if (!opFromJson(item, op, reason)) {
            diverged = true;
            break;
        }
        ApplyInfo info;
        const Outcome outcome = doc_.apply(op, Policy::Force, info);
        if (outcome == Outcome::Stale || outcome == Outcome::Invalid) {
            diverged = true;
            break;
        }
        if (flags != entry.end() && flags->is_array() && index < flags->size() && (*flags)[index].is_number_integer() && (*flags)[index].get<int>() != 0) {
            change.overwrote = true;
        }
        change.ops.push_back(std::move(op));
        ++index;
    }
    if (diverged) {
        requestResync(now);
        return;
    }
    seq_ = number;
    if (changes_.size() >= 256) {
        changes_.erase(changes_.begin());
    }
    changes_.push_back(std::move(change));
}

void Client::onChange(const Json& node, double now) {
    const auto entry = node.find("e");
    if (entry == node.end()) {
        ++stats_.malformed;
        requestResync(now);
        return;
    }
    if (waitingResync_) {
        return;
    }
    applyEntry(*entry, now);
}

void Client::onResult(const Json& node, double now) {
    std::int64_t id = 0;
    std::int64_t seq = 0;
    const auto outcomes = node.find("r");
    const auto reasons = node.find("why");
    if (!readInt(node, "id", id) || !readInt(node, "seq", seq) || seq < 0 || outcomes == node.end() || !outcomes->is_array() || reasons == node.end() || !reasons->is_array()) {
        ++stats_.malformed;
        requestResync(now);
        return;
    }
    if (!inFlight_ || static_cast<std::uint64_t>(id) != flightId_) {
        ++stats_.duplicates;
        return;
    }
    SubmitReport report;
    report.id = flightId_;
    report.ops = flightOps_;
    report.seq = static_cast<std::uint64_t>(seq);
    readString(node, "err", report.error, 16);
    bool appliedAny = false;
    for (size_t i = 0; i < flightOps_.size(); ++i) {
        Outcome outcome = Outcome::Invalid;
        std::string text;
        if (i < outcomes->size() && (*outcomes)[i].is_string()) {
            outcomeFromName((*outcomes)[i].get<std::string>(), outcome);
        }
        if (i < reasons->size() && (*reasons)[i].is_string()) {
            text = (*reasons)[i].get<std::string>();
            text = cleanText(text, 160, false);
        }
        report.outcomes.push_back(outcome);
        report.reasons.push_back(text);
        appliedAny = appliedAny || outcomeApplied(outcome);
    }
    inFlight_ = false;
    if (appliedAny) {
        if (waitingResync_) {
            report_ = std::move(report);
            haveReport_ = true;
            return;
        }
        if (report.seq != seq_ + 1) {
            if (report.seq <= seq_) {
                ++stats_.duplicates;
            } else {
                requestResync(now);
            }
        } else {
            for (size_t i = 0; i < flightOps_.size(); ++i) {
                if (outcomeApplied(report.outcomes[i])) {
                    ApplyInfo info;
                    doc_.apply(flightOps_[i], Policy::Force, info);
                }
            }
            seq_ = report.seq;
        }
    }
    report_ = std::move(report);
    haveReport_ = true;
}

void Client::onSnapshot(const Json& node, double now) {
    std::int64_t seq = 0;
    std::string session;
    const auto doc = node.find("doc");
    std::string reason;
    Document fresh;
    if (!readInt(node, "seq", seq) || seq < 0 || !readString(node, "session", session, 40) || doc == node.end() || !fresh.replaceRoot(*doc, reason)) {
        ++stats_.malformed;
        lose(now, "malformed");
        return;
    }
    doc_ = std::move(fresh);
    seq_ = static_cast<std::uint64_t>(seq);
    session_ = session;
    waitingResync_ = false;
    resynced_ = true;
    ++stats_.resyncs;
    pushEvent(Event::Kind::Resynced, 0, std::string(), "snapshot", now);
}

void Client::onRoster(const Json& node) {
    const auto list = node.find("members");
    if (list == node.end() || !list->is_array() || list->size() > kMaxUsers + 1) {
        return;
    }
    std::vector<Member> members;
    for (const Json& entry : *list) {
        if (!entry.is_object()) {
            return;
        }
        Member member;
        std::int64_t site = 0;
        std::int64_t colour = 0;
        std::string roleText;
        if (!readInt(entry, "s", site) || !readString(entry, "n", member.name, kMaxNameBytes) || !readString(entry, "r", roleText, 16) || !roleFromName(roleText, member.role) || !readInt(entry, "c", colour) || !readBool(entry, "o", member.online) || !readString(entry, "f", member.focus, kMaxFocusBytes) || !readBool(entry, "e", member.editing)) {
            return;
        }
        member.site = static_cast<int>(site);
        member.colour = static_cast<int>(colour & 7);
        members.push_back(std::move(member));
    }
    members_ = std::move(members);
    for (const Member& member : members_) {
        if (member.site == site_) {
            role_ = member.role;
        }
    }
}

void Client::requestResync(double now) {
    if (waitingResync_ || state_ != State::Online) {
        return;
    }
    waitingResync_ = true;
    send(message("resync"), true);
    lastSent_ = now;
}

std::string Client::memberName(int site) const {
    for (const Member& member : members_) {
        if (member.site == site) {
            return member.name;
        }
    }
    return std::string();
}

bool Client::submit(std::vector<Op> ops, Policy policy, double now) {
    if (!mayEdit() || inFlight_ || waitingResync_ || ops.empty() || ops.size() > kMaxOpsPerBatch) {
        return false;
    }
    Json node = message("submit");
    flightId_ = nextId_++;
    node["id"] = flightId_;
    node["pol"] = policy == Policy::Force ? "force" : "hold";
    Json list = Json::array();
    for (const Op& op : ops) {
        list.push_back(opToJson(op));
    }
    node["ops"] = list;
    flightOps_ = std::move(ops);
    flightPolicy_ = policy;
    inFlight_ = true;
    send(node, true);
    lastSent_ = now;
    if (state_ != State::Online) {
        inFlight_ = false;
        return false;
    }
    return true;
}

bool Client::takeReport(SubmitReport& report) {
    if (!haveReport_) {
        return false;
    }
    report = std::move(report_);
    haveReport_ = false;
    return true;
}

void Client::setPresence(const std::string& focus, bool editing, double now) {
    if (state_ != State::Online || now - lastPresence_ < config_.presenceInterval) {
        return;
    }
    for (const Member& member : members_) {
        if (member.site == site_ && member.focus == focus && member.editing == editing) {
            return;
        }
    }
    lastPresence_ = now;
    Json node = message("presence");
    node["focus"] = cleanText(focus, kMaxFocusBytes, false);
    node["editing"] = editing;
    send(node, true);
    lastSent_ = now;
}

std::vector<RemoteChange> Client::takeChanges() {
    std::vector<RemoteChange> out;
    out.swap(changes_);
    return out;
}

std::vector<Event> Client::takeEvents() {
    std::vector<Event> out;
    out.swap(events_);
    return out;
}

bool Client::takeResynced() {
    const bool value = resynced_;
    resynced_ = false;
    return value;
}

}
