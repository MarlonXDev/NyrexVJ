#include "core/collab_session.hpp"

#include <algorithm>

namespace nvj::collab {

namespace {

constexpr size_t kFramesPerPump = 128;
constexpr size_t kMaxFailureEntries = 256;
constexpr int kMaxOddFrames = 20;
constexpr size_t kMaxWelcomeLogBytes = 1024 * 1024;
constexpr double kAddressLimitEventSeconds = 5.0;

std::string cleanFocus(const std::string& text) {
    return cleanText(text, kMaxFocusBytes, false);
}

}

struct Host::Peer {
    enum class Stage { Fresh, Challenged, Ready };

    std::unique_ptr<Link> link;
    Channel channel{true};
    Stage stage = Stage::Fresh;
    std::string userId;
    std::string clientNonce;
    std::string hostNonce;
    Key userKey{};
    bool known = false;
    int site = 0;
    Role role = Role::Viewer;
    std::string name;
    std::uint32_t address = 0;
    double connectedAt = 0.0;
    double lastReceived = 0.0;
    double lastPresence = -1.0;
    int odd = 0;
    bool resume = false;
    std::string resumeSession;
    std::uint64_t resumeSeq = 0;
    bool dead = false;
};

Host::Host(const HostConfig& config, UserTable& users, RandomSource random) : config_(config), users_(users), random_(std::move(random)) {}

Host::~Host() = default;

bool Host::start(Json root, std::string& error) {
    if (started_) {
        stop();
    }
    if (!doc_.replaceRoot(std::move(root), error)) {
        return false;
    }
    session_ = makeUserId(random_) + makeUserId(random_);
    if (session_.size() != kUserIdChars * 2) {
        error = "No secure random numbers are available";
        return false;
    }
    seq_ = 0;
    log_.clear();
    members_.clear();
    userLimits_.clear();
    Member owner;
    owner.site = kOwnerSite;
    owner.userId = "owner";
    owner.name = config_.name;
    owner.role = Role::Owner;
    owner.online = true;
    members_.push_back(owner);
    ownerChanges_.clear();
    started_ = true;
    rosterDirty_ = true;
    return true;
}

void Host::stop() {
    for (const auto& peer : peers_) {
        if (peer->stage == Peer::Stage::Ready) {
            Json bye = message("bye");
            bye["why"] = "closed";
            sendSecure(*peer, bye);
        }
        peer->link->close();
    }
    peers_.clear();
    started_ = false;
    for (Member& member : members_) {
        member.online = false;
    }
}

bool Host::replaceDocument(Json root, std::string& error) {
    if (!started_) {
        error = "The collaboration is not running";
        return false;
    }
    if (!doc_.replaceRoot(std::move(root), error)) {
        return false;
    }
    session_ = makeUserId(random_) + makeUserId(random_);
    seq_ = 0;
    log_.clear();
    for (const auto& peer : peers_) {
        if (peer->stage == Peer::Stage::Ready) {
            Json node = message("snapshot");
            node["session"] = session_;
            node["seq"] = seq_;
            node["doc"] = doc_.root();
            sendSecure(*peer, node);
        }
    }
    return true;
}

void Host::addLink(std::unique_ptr<Link> link, double now) {
    if (!link) {
        return;
    }
    if (!started_ || peers_.size() >= config_.maxLinks) {
        ++stats_.rejected;
        link->close();
        return;
    }
    size_t unfinished = 0;
    for (const auto& other : peers_) {
        if (!other->dead && other->stage != Peer::Stage::Ready && other->address == link->address()) {
            ++unfinished;
        }
    }
    if (unfinished >= config_.maxUnfinishedPerAddress) {
        ++stats_.rejected;
        if (now - lastAddressLimitEvent_ >= kAddressLimitEventSeconds) {
            lastAddressLimitEvent_ = now;
            pushEvent(Event::Kind::Rejected, 0, std::string(), "connections", now);
        }
        link->close();
        return;
    }
    auto peer = std::make_unique<Peer>();
    peer->address = link->address();
    peer->link = std::move(link);
    peer->connectedAt = now;
    peer->lastReceived = now;
    peers_.push_back(std::move(peer));
}

size_t Host::onlineCount() const {
    size_t count = 0;
    for (const Member& member : members_) {
        if (member.online && member.site != kOwnerSite) {
            ++count;
        }
    }
    return count;
}

void Host::pushEvent(Event::Kind kind, int site, const std::string& name, const std::string& detail, double now) {
    if (events_.size() >= 256) {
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

Member* Host::memberBySite(int site) {
    for (Member& member : members_) {
        if (member.site == site) {
            return &member;
        }
    }
    return nullptr;
}

Member* Host::memberByUser(const std::string& userId) {
    for (Member& member : members_) {
        if (member.userId == userId) {
            return &member;
        }
    }
    return nullptr;
}

void Host::sendPlain(Peer& peer, const Json& node) {
    const std::string payload = peer.channel.sealPlain(jsonText(node));
    ++stats_.framesOut;
    stats_.bytesOut += payload.size();
    if (!peer.link->send(payload)) {
        peer.dead = true;
    }
}

void Host::sendSecure(Peer& peer, const Json& node) {
    const std::string body = jsonText(node);
    if (body.size() + 1 + kTagBytes > kMaxFrameBytes) {
        peer.dead = true;
        return;
    }
    const std::string payload = peer.channel.seal(body);
    ++stats_.framesOut;
    stats_.bytesOut += payload.size();
    if (!peer.link->send(payload)) {
        peer.dead = true;
    }
}

void Host::reject(Peer& peer, RejectCode code, const std::string& text) {
    ++stats_.rejected;
    Json node = message("reject");
    node["code"] = rejectName(code);
    node["text"] = text;
    node["min"] = kMinProtocolVersion;
    node["max"] = kProtocolVersion;
    sendPlain(peer, node);
    peer.dead = true;
    peer.link->close();
}

void Host::leave(Peer& peer, double now) {
    for (const auto& other : peers_) {
        if (other.get() != &peer && !other->dead && other->stage == Peer::Stage::Ready && other->site == peer.site) {
            return;
        }
    }
    if (Member* member = memberBySite(peer.site)) {
        if (member->online) {
            member->online = false;
            member->editing = false;
            pushEvent(Event::Kind::Left, member->site, member->name, std::string(), now);
            rosterDirty_ = true;
        }
    }
}

void Host::drop(Peer& peer, double now, bool announce) {
    const bool wasReady = peer.stage == Peer::Stage::Ready;
    peer.dead = true;
    peer.link->close();
    if (announce && wasReady) {
        leave(peer, now);
    }
}

void Host::violation(Peer& peer, const std::string& text, double now) {
    ++stats_.malformed;
    pushEvent(Event::Kind::Malformed, peer.site, peer.name, text, now);
    if (peer.stage != Peer::Stage::Ready) {
        reject(peer, RejectCode::Frame, text);
        return;
    }
    Json bye = message("bye");
    bye["why"] = "frame";
    sendSecure(peer, bye);
    drop(peer, now, true);
}

bool Host::lockedOut(std::uint32_t address, double now) {
    const auto it = failures_.find(address);
    return it != failures_.end() && it->second.lockedUntil > now;
}

void Host::noteFailure(std::uint32_t address, double now) {
    ++stats_.authFailures;
    if (failures_.size() >= kMaxFailureEntries && failures_.find(address) == failures_.end()) {
        for (auto it = failures_.begin(); it != failures_.end();) {
            if (it->second.lockedUntil <= now && now - it->second.first > config_.failureWindow) {
                it = failures_.erase(it);
            } else {
                ++it;
            }
        }
        if (failures_.size() >= kMaxFailureEntries) {
            failures_.erase(failures_.begin());
        }
    }
    Failure& failure = failures_[address];
    if (failure.count == 0 || now - failure.first > config_.failureWindow) {
        failure.count = 0;
        failure.first = now;
    }
    ++failure.count;
    if (failure.count >= config_.failureLimit) {
        failure.lockedUntil = now + config_.lockSeconds;
        failure.count = 0;
    }
}

void Host::update(double now) {
    if (!started_) {
        return;
    }
    for (size_t i = 0; i < peers_.size(); ++i) {
        Peer& peer = *peers_[i];
        if (!peer.dead) {
            pump(peer, now);
        }
        if (!peer.dead && peer.stage != Peer::Stage::Ready && now - peer.connectedAt > config_.handshakeSeconds) {
            drop(peer, now, false);
        }
        if (!peer.dead && peer.stage == Peer::Stage::Ready && now - peer.lastReceived > config_.idleSeconds) {
            drop(peer, now, true);
        }
        if (!peer.dead && !peer.link->open()) {
            drop(peer, now, true);
        }
    }
    for (const auto& peer : peers_) {
        if (peer->dead && peer->stage == Peer::Stage::Ready) {
            leave(*peer, now);
        }
    }
    peers_.erase(std::remove_if(peers_.begin(), peers_.end(), [](const std::unique_ptr<Peer>& peer) { return peer->dead; }), peers_.end());
    if (rosterDirty_ && now - lastRoster_ >= config_.presenceInterval) {
        broadcastRoster();
        lastRoster_ = now;
        rosterDirty_ = false;
    }
}

void Host::pump(Peer& peer, double now) {
    std::string payload;
    for (size_t i = 0; i < kFramesPerPump && !peer.dead && peer.link->receive(payload); ++i) {
        handle(peer, payload, now);
    }
}

void Host::handle(Peer& peer, const std::string& payload, double now) {
    std::string body;
    std::string error;
    bool plain = false;
    if (!peer.channel.open(payload, body, plain, error)) {
        violation(peer, error, now);
        return;
    }
    ++stats_.framesIn;
    stats_.bytesIn += payload.size();
    peer.lastReceived = now;
    const Json node = Json::parse(body, nullptr, false);
    std::string type;
    if (node.is_discarded() || !messageType(node, type)) {
        violation(peer, "The message cannot be read", now);
        return;
    }
    if (plain) {
        if (peer.stage == Peer::Stage::Fresh && type == "hello") {
            onHello(peer, node, now);
        } else if (peer.stage == Peer::Stage::Challenged && type == "auth") {
            onAuth(peer, node, now);
        } else {
            violation(peer, "This message is not allowed here", now);
        }
        return;
    }
    if (peer.stage != Peer::Stage::Ready) {
        violation(peer, "This message is not allowed here", now);
        return;
    }
    if (type == "submit") {
        onSubmit(peer, node, now);
    } else if (type == "presence") {
        onPresence(peer, node, now);
    } else if (type == "ping") {
        sendSecure(peer, message("pong"));
    } else if (type == "pong") {
        return;
    } else if (type == "resync") {
        Json snapshot = message("snapshot");
        snapshot["session"] = session_;
        snapshot["seq"] = seq_;
        snapshot["doc"] = doc_.root();
        sendSecure(peer, snapshot);
    } else if (type == "bye") {
        drop(peer, now, true);
    } else if (++peer.odd > kMaxOddFrames) {
        violation(peer, "Too many unknown messages", now);
    }
}

void Host::onHello(Peer& peer, const Json& node, double now) {
    std::int64_t version = 0;
    std::int64_t minVersion = 0;
    std::string user;
    std::string nonce;
    if (!readInt(node, "v", version) || !readString(node, "user", user, kUserIdChars) || !readString(node, "cn", nonce, kNonceBytes * 2)) {
        violation(peer, "The first message is not valid", now);
        return;
    }
    if (!readInt(node, "minV", minVersion)) {
        minVersion = version;
    }
    std::vector<unsigned char> raw;
    if (!validUserId(user) || nonce.size() != kNonceBytes * 2 || !hexDecode(nonce, raw)) {
        violation(peer, "The first message is not valid", now);
        return;
    }
    if (lockedOut(peer.address, now)) {
        pushEvent(Event::Kind::Locked, 0, std::string(), std::to_string(peer.address), now);
        reject(peer, RejectCode::Locked, "Too many wrong attempts, try again later");
        return;
    }
    if (version < kMinProtocolVersion || minVersion > kProtocolVersion || minVersion > version) {
        pushEvent(Event::Kind::VersionMismatch, 0, std::string(), std::to_string(minVersion) + "-" + std::to_string(version), now);
        reject(peer, RejectCode::Version, "The versions do not fit");
        return;
    }
    peer.userId = user;
    peer.clientNonce = nonce;
    const UserRecord* record = users_.find(user);
    peer.known = record != nullptr;
    if (record != nullptr) {
        peer.userKey = record->key;
    } else if (!random_(peer.userKey.data(), peer.userKey.size())) {
        reject(peer, RejectCode::Closed, "No secure random numbers are available");
        return;
    }
    unsigned char bytes[kNonceBytes] = {};
    if (!random_(bytes, sizeof(bytes))) {
        reject(peer, RejectCode::Closed, "No secure random numbers are available");
        return;
    }
    peer.hostNonce = hexEncode(bytes, sizeof(bytes));
    const auto resume = node.find("resume");
    if (resume != node.end() && resume->is_object()) {
        std::int64_t seq = 0;
        if (readString(*resume, "session", peer.resumeSession, 40) && readInt(*resume, "seq", seq) && seq >= 0) {
            peer.resume = true;
            peer.resumeSeq = static_cast<std::uint64_t>(seq);
        }
    }
    peer.stage = Peer::Stage::Challenged;
    Json challenge = message("challenge");
    challenge["hn"] = peer.hostNonce;
    challenge["session"] = session_;
    sendPlain(peer, challenge);
}

void Host::onAuth(Peer& peer, const Json& node, double now) {
    std::string proofText;
    std::vector<unsigned char> proof;
    if (!readString(node, "proof", proofText, 64) || !hexDecode(proofText, proof) || proof.size() != 32) {
        noteFailure(peer.address, now);
        pushEvent(Event::Kind::AuthFailed, 0, peer.userId, std::string(), now);
        reject(peer, RejectCode::Auth, "The invite or the key is wrong");
        return;
    }
    const netsync::Bytes expected = authProof(peer.userKey, peer.userId, peer.clientNonce, peer.hostNonce);
    const bool match = netsync::constantTimeEqual(expected.data(), proof.data(), 32);
    const UserRecord* record = users_.find(peer.userId);
    if (!match || !peer.known || record == nullptr) {
        noteFailure(peer.address, now);
        pushEvent(Event::Kind::AuthFailed, 0, peer.userId, std::string(), now);
        reject(peer, RejectCode::Auth, "The invite or the key is wrong");
        return;
    }
    failures_.erase(peer.address);

    auto limitIt = userLimits_.find(peer.userId);
    if (limitIt == userLimits_.end()) {
        UserLimit fresh;
        fresh.tokens = config_.opsBurst;
        fresh.tokenTime = now;
        limitIt = userLimits_.emplace(peer.userId, fresh).first;
    }
    UserLimit& userLimit = limitIt->second;
    if (userLimit.signIns == 0 || now - userLimit.signInStart > config_.userSignInWindow) {
        userLimit.signIns = 0;
        userLimit.signInStart = now;
    }
    if (userLimit.signIns >= config_.maxSignInsPerUser) {
        pushEvent(Event::Kind::Rejected, 0, record->name, "signins", now);
        reject(peer, RejectCode::Locked, "Too many sign-ins for this person, try again later");
        return;
    }
    ++userLimit.signIns;

    for (const auto& other : peers_) {
        if (other.get() != &peer && other->stage == Peer::Stage::Ready && other->userId == peer.userId && !other->dead) {
            Json bye = message("bye");
            bye["why"] = "replaced";
            sendSecure(*other, bye);
            other->dead = true;
            other->link->close();
            pushEvent(Event::Kind::Replaced, other->site, other->name, std::string(), now);
        }
    }

    Member* member = memberByUser(peer.userId);
    if (member == nullptr) {
        if (members_.size() > kMaxUsers) {
            reject(peer, RejectCode::Full, "The session is full");
            return;
        }
        Member created;
        int site = kOwnerSite + 1;
        for (const Member& existing : members_) {
            site = std::max(site, existing.site + 1);
        }
        created.site = site;
        created.userId = peer.userId;
        created.colour = site % 8;
        members_.push_back(created);
        member = &members_.back();
    }
    member->name = record->name;
    member->role = record->role;
    member->online = true;
    member->focus.clear();
    member->editing = false;
    peer.site = member->site;
    peer.name = member->name;
    peer.role = member->role;
    peer.channel.secure(sessionKey(peer.userKey, peer.userId, peer.clientNonce, peer.hostNonce));
    peer.stage = Peer::Stage::Ready;
    ++stats_.accepted;

    Json welcome = message("welcome");
    welcome["site"] = peer.site;
    welcome["role"] = roleName(peer.role);
    welcome["name"] = peer.name;
    welcome["host"] = config_.name;
    welcome["session"] = session_;
    welcome["seq"] = seq_;
    welcome["members"] = rosterJson()["members"];
    bool useLog = false;
    if (peer.resume && peer.resumeSession == session_ && peer.resumeSeq <= seq_) {
        const std::uint64_t first = log_.empty() ? seq_ + 1 : log_.front().seq;
        useLog = peer.resumeSeq + 1 >= first;
    }
    Json entries = Json::array();
    if (useLog) {
        size_t bytes = 0;
        for (const LogEntry& entry : log_) {
            if (entry.seq > peer.resumeSeq) {
                Json item = entryJson(entry);
                bytes += jsonText(item).size();
                entries.push_back(std::move(item));
            }
        }
        useLog = bytes <= kMaxWelcomeLogBytes;
    }
    if (useLog) {
        welcome["mode"] = "log";
        welcome["entries"] = entries;
    } else {
        welcome["mode"] = "snapshot";
        welcome["doc"] = doc_.root();
    }
    sendSecure(peer, welcome);
    pushEvent(Event::Kind::Joined, peer.site, peer.name, useLog ? "log" : "snapshot", now);
    rosterDirty_ = true;
}

void Host::onPresence(Peer& peer, const Json& node, double now) {
    if (peer.lastPresence >= 0.0 && now - peer.lastPresence < config_.presenceInterval * 0.5) {
        return;
    }
    peer.lastPresence = now;
    std::string focus;
    bool editing = false;
    if (!readString(node, "focus", focus, kMaxFocusBytes) || !readBool(node, "editing", editing)) {
        violation(peer, "The presence message is not valid", now);
        return;
    }
    Member* member = memberBySite(peer.site);
    if (member == nullptr) {
        return;
    }
    focus = cleanFocus(focus);
    if (member->focus != focus || member->editing != editing) {
        member->focus = focus;
        member->editing = editing && roleMayEdit(member->role);
        rosterDirty_ = true;
    }
}

void Host::onSubmit(Peer& peer, const Json& node, double now) {
    std::int64_t id = 0;
    std::string policyText;
    const auto list = node.find("ops");
    if (!readInt(node, "id", id) || id < 0 || !readString(node, "pol", policyText, 8) || list == node.end() || !list->is_array() || list->empty() || list->size() > kMaxOpsPerBatch || (policyText != "force" && policyText != "hold")) {
        violation(peer, "The edit message is not valid", now);
        return;
    }
    std::vector<Op> ops;
    std::vector<std::string> parseReasons;
    ops.reserve(list->size());
    parseReasons.reserve(list->size());
    for (const Json& item : *list) {
        Op op;
        std::string reason;
        if (opFromJson(item, op, reason)) {
            ops.push_back(std::move(op));
            parseReasons.emplace_back();
        } else {
            ops.push_back(Op{});
            parseReasons.push_back(reason);
        }
    }
    Member* member = memberBySite(peer.site);
    if (member != nullptr) {
        peer.role = member->role;
    }
    SubmitReport report = process(peer.site, peer.name, peer.role, ops, policyText == "force" ? Policy::Force : Policy::Hold, now, static_cast<std::uint64_t>(id));
    for (size_t i = 0; i < parseReasons.size() && i < report.outcomes.size(); ++i) {
        if (!parseReasons[i].empty()) {
            report.outcomes[i] = Outcome::Invalid;
            report.reasons[i] = parseReasons[i];
        }
    }
    Json result = message("result");
    result["id"] = id;
    result["seq"] = report.seq;
    if (!report.error.empty()) {
        result["err"] = report.error;
    }
    Json outcomes = Json::array();
    Json reasons = Json::array();
    for (size_t i = 0; i < report.outcomes.size(); ++i) {
        outcomes.push_back(outcomeName(report.outcomes[i]));
        reasons.push_back(report.reasons[i]);
    }
    result["r"] = outcomes;
    result["why"] = reasons;
    sendSecure(peer, result);
}

SubmitReport Host::process(int site, const std::string& name, Role role, const std::vector<Op>& ops, Policy policy, double now, std::uint64_t id) {
    SubmitReport report;
    report.id = id;
    report.ops = ops;
    report.outcomes.assign(ops.size(), Outcome::Invalid);
    report.reasons.assign(ops.size(), std::string());
    if (!roleMayEdit(role)) {
        report.error = "role";
        for (std::string& reason : report.reasons) {
            reason = "This person may only watch";
        }
        stats_.opsRefused += ops.size();
        pushEvent(Event::Kind::Denied, site, name, "role", now);
        return report;
    }
    if (site != kOwnerSite) {
        Peer* peer = nullptr;
        for (const auto& candidate : peers_) {
            if (candidate->site == site && candidate->stage == Peer::Stage::Ready && !candidate->dead) {
                peer = candidate.get();
            }
        }
        if (peer != nullptr) {
            auto limitIt = userLimits_.find(peer->userId);
            if (limitIt == userLimits_.end()) {
                UserLimit fresh;
                fresh.tokens = config_.opsBurst;
                fresh.tokenTime = now;
                limitIt = userLimits_.emplace(peer->userId, fresh).first;
            }
            UserLimit& userLimit = limitIt->second;
            userLimit.tokens = std::min(config_.opsBurst, userLimit.tokens + std::max(0.0, now - userLimit.tokenTime) * config_.opsPerSecond);
            userLimit.tokenTime = now;
            if (userLimit.tokens < static_cast<double>(ops.size())) {
                report.error = "rate";
                for (std::string& reason : report.reasons) {
                    reason = "Too many edits, slow down";
                }
                ++stats_.rateLimited;
                stats_.opsRefused += ops.size();
                pushEvent(Event::Kind::RateLimited, site, name, std::string(), now);
                return report;
            }
            userLimit.tokens -= static_cast<double>(ops.size());
        }
    }
    LogEntry entry;
    entry.site = site;
    entry.time = now;
    bool overwrote = false;
    std::string conflictPath;
    for (size_t i = 0; i < ops.size(); ++i) {
        ApplyInfo info;
        const Outcome outcome = doc_.apply(ops[i], policy, info);
        report.outcomes[i] = outcome;
        report.reasons[i] = info.reason;
        if (outcomeApplied(outcome)) {
            entry.ops.push_back(ops[i]);
            entry.replaced.push_back(info.replaced);
            entry.hadReplaced.push_back(info.hadReplaced);
            entry.overwrote.push_back(outcome == Outcome::Overwrote);
            overwrote = overwrote || outcome == Outcome::Overwrote;
            ++stats_.opsApplied;
        }
        if (outcome == Outcome::Overwrote || outcome == Outcome::Conflict) {
            ++stats_.conflicts;
            if (conflictPath.empty()) {
                conflictPath = ops[i].path;
            }
        }
        if (outcome == Outcome::Conflict || outcome == Outcome::Stale || outcome == Outcome::Invalid) {
            ++stats_.opsRefused;
        }
    }
    if (!entry.ops.empty()) {
        entry.seq = ++seq_;
        report.seq = entry.seq;
        log_.push_back(entry);
        while (log_.size() > config_.maxLog) {
            log_.pop_front();
        }
        broadcastChange(entry, site);
        if (site != kOwnerSite) {
            RemoteChange change;
            change.seq = entry.seq;
            change.site = site;
            change.name = name;
            change.ops = entry.ops;
            change.overwrote = overwrote;
            if (ownerChanges_.size() >= 256) {
                ownerChanges_.erase(ownerChanges_.begin());
            }
            ownerChanges_.push_back(std::move(change));
        }
    }
    if (!conflictPath.empty()) {
        pushEvent(Event::Kind::Conflict, site, name, conflictPath, now);
    }
    return report;
}

Json Host::entryJson(const LogEntry& entry) const {
    Json node;
    node["q"] = entry.seq;
    node["s"] = entry.site;
    Json ops = Json::array();
    Json flags = Json::array();
    for (size_t i = 0; i < entry.ops.size(); ++i) {
        Op op = entry.ops[i];
        op.was = Json();
        op.wasMissing = true;
        ops.push_back(opToJson(op));
        flags.push_back(i < entry.overwrote.size() && entry.overwrote[i] ? 1 : 0);
    }
    node["o"] = ops;
    node["x"] = flags;
    return node;
}

void Host::broadcastChange(const LogEntry& entry, int exceptSite) {
    Json node = message("change");
    node["e"] = entryJson(entry);
    for (const auto& peer : peers_) {
        if (peer->stage == Peer::Stage::Ready && !peer->dead && peer->site != exceptSite) {
            sendSecure(*peer, node);
        }
    }
}

Json Host::rosterJson() const {
    Json node = message("roster");
    Json list = Json::array();
    for (const Member& member : members_) {
        Json entry;
        entry["s"] = member.site;
        entry["n"] = member.name;
        entry["r"] = roleName(member.role);
        entry["c"] = member.colour;
        entry["o"] = member.online;
        entry["f"] = member.focus;
        entry["e"] = member.editing;
        list.push_back(entry);
    }
    node["members"] = list;
    return node;
}

void Host::broadcastRoster() {
    const Json node = rosterJson();
    for (const auto& peer : peers_) {
        if (peer->stage == Peer::Stage::Ready && !peer->dead) {
            sendSecure(*peer, node);
        }
    }
}

void Host::setRole(const std::string& userId, Role role) {
    if (!users_.setRole(userId, role)) {
        return;
    }
    if (Member* member = memberByUser(userId)) {
        member->role = role;
        if (!roleMayEdit(role)) {
            member->editing = false;
        }
        rosterDirty_ = true;
    }
    for (const auto& peer : peers_) {
        if (peer->userId == userId) {
            peer->role = role;
        }
    }
}

void Host::kick(const std::string& userId, double now) {
    for (const auto& peer : peers_) {
        if (peer->userId == userId && peer->stage == Peer::Stage::Ready && !peer->dead) {
            Json bye = message("bye");
            bye["why"] = "kicked";
            sendSecure(*peer, bye);
            pushEvent(Event::Kind::Kicked, peer->site, peer->name, std::string(), now);
            drop(*peer, now, true);
        }
    }
}

void Host::setOwnerName(const std::string& name) {
    const std::string clean = UserTable::cleanName(name);
    if (clean.empty()) {
        return;
    }
    config_.name = clean;
    if (Member* owner = memberBySite(kOwnerSite)) {
        owner->name = clean;
        rosterDirty_ = true;
    }
}

void Host::setOwnerPresence(const std::string& focus, bool editing) {
    Member* owner = memberBySite(kOwnerSite);
    if (owner == nullptr) {
        return;
    }
    const std::string clean = cleanFocus(focus);
    if (owner->focus != clean || owner->editing != editing) {
        owner->focus = clean;
        owner->editing = editing;
        rosterDirty_ = true;
    }
}

bool Host::submit(std::vector<Op> ops, Policy policy, double now) {
    if (!started_ || ops.empty() || ops.size() > kMaxOpsPerBatch) {
        return false;
    }
    lastReport_ = process(kOwnerSite, config_.name, Role::Owner, ops, policy, now, nextId_++);
    haveReport_ = true;
    return true;
}

bool Host::takeReport(SubmitReport& report) {
    if (!haveReport_) {
        return false;
    }
    report = std::move(lastReport_);
    haveReport_ = false;
    return true;
}

std::vector<Member> Host::members() const {
    return members_;
}

std::vector<RemoteChange> Host::takeChanges() {
    std::vector<RemoteChange> out;
    out.swap(ownerChanges_);
    return out;
}

std::vector<Event> Host::takeEvents() {
    std::vector<Event> out;
    out.swap(events_);
    return out;
}

bool SubmitReport::anyApplied() const {
    for (const Outcome outcome : outcomes) {
        if (outcomeApplied(outcome)) {
            return true;
        }
    }
    return false;
}

bool SubmitReport::anyRefused() const {
    if (!error.empty()) {
        return true;
    }
    for (const Outcome outcome : outcomes) {
        if (outcome == Outcome::Conflict || outcome == Outcome::Stale || outcome == Outcome::Invalid) {
            return true;
        }
    }
    return false;
}

}
