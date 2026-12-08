#include "app/collab_system.hpp"

#include "control/api_security.hpp"
#include "core/log.hpp"
#include "core/redact.hpp"
#include "render/recorder.hpp"

#include <algorithm>
#include <filesystem>

namespace nvj {

namespace {

using json = nlohmann::json;

constexpr double kRetryFirst = 1.0;
constexpr double kRetryLimit = 15.0;
constexpr double kEditingHold = 2.0;

collab::BridgeConfig bridgeConfig(const CollabSettings& settings) {
    collab::BridgeConfig config;
    config.protectLive = settings.protectLive;
    config.autoShare = settings.autoShare;
    return config;
}

void hideKey(const collab::Key& key) {
    redact::registerSecret(collab::hexEncode(key.data(), key.size()));
}

void hideUsers(const collab::UserTable& users) {
    for (const collab::UserRecord& user : users.all()) {
        hideKey(user.key);
    }
}

std::string ownerName(const CollabSettings& settings) {
    const std::string cleaned = collab::UserTable::cleanName(settings.name);
    return cleaned.empty() ? std::string("Owner") : cleaned;
}

}

CollabSystem::CollabSystem(Engine& engine, SyncSystem& sync) : engine_(engine), sync_(sync), bridge_(collab::systemRandom(), collab::BridgeConfig()) {}

CollabSystem::~CollabSystem() {
    net_.stop();
}

std::string CollabSystem::usersPath() const {
    if (!usersPathOverride_.empty()) {
        return usersPathOverride_;
    }
    return (std::filesystem::path(userDataDir()) / "collab_users.json").string();
}

void CollabSystem::configure(const CollabSettings& settings) {
    settings_ = settings;
    bridge_.configure(bridgeConfig(settings_));
}

void CollabSystem::load() {
    usersLoaded_ = true;
    std::string text;
    if (!api::loadSecretFile(usersPath(), text)) {
        return;
    }
    std::string error;
    if (!users_.fromJson(text, error)) {
        logLine("Collaboration users file ignored: " + error);
    }
    hideUsers(users_);
}

void CollabSystem::saveUsers() {
    if (!api::saveSecretFile(usersPath(), users_.toJson())) {
        logLine("Collaboration users file could not be saved");
    }
}

collab::Endpoint* CollabSystem::endpoint() const {
    if (mode_ == CollabMode::Host) {
        return host_.get();
    }
    if (mode_ == CollabMode::Guest) {
        return client_.get();
    }
    return nullptr;
}

bool CollabSystem::online() const {
    const collab::Endpoint* ep = endpoint();
    return ep != nullptr && ep->online();
}

bool CollabSystem::mayEdit() const {
    const collab::Endpoint* ep = endpoint();
    return ep != nullptr && ep->mayEdit();
}

collab::Role CollabSystem::role() const {
    if (mode_ == CollabMode::Host) {
        return collab::Role::Owner;
    }
    return client_ ? client_->role() : collab::Role::Viewer;
}

std::string CollabSystem::hostName() const {
    if (mode_ == CollabMode::Host) {
        return ownerName(settings_);
    }
    return client_ ? client_->hostName() : std::string();
}

std::string CollabSystem::sessionId() const {
    if (mode_ == CollabMode::Host && host_) {
        return host_->sessionId();
    }
    return client_ ? client_->sessionId() : std::string();
}

std::uint64_t CollabSystem::seq() const {
    const collab::Endpoint* ep = endpoint();
    return ep != nullptr ? ep->seq() : 0;
}

std::vector<collab::Member> CollabSystem::members() const {
    const collab::Endpoint* ep = endpoint();
    return ep != nullptr ? ep->members() : std::vector<collab::Member>();
}

const collab::SessionStats& CollabSystem::stats() const {
    static const collab::SessionStats empty;
    if (mode_ == CollabMode::Host && host_) {
        return host_->stats();
    }
    return client_ ? client_->stats() : empty;
}

size_t CollabSystem::onlineCount() const {
    return mode_ == CollabMode::Host && host_ ? host_->onlineCount() : 0;
}

std::string CollabSystem::stateText() const {
    if (mode_ == CollabMode::Off) {
        return "Not in a session";
    }
    if (mode_ == CollabMode::Host) {
        return "Hosting";
    }
    if (!client_) {
        return "Not in a session";
    }
    switch (client_->state()) {
    case collab::Client::State::Idle:
        return "Not in a session";
    case collab::Client::State::Handshake:
        return "Connecting";
    case collab::Client::State::Online:
        return "Connected";
    case collab::Client::State::Rejected:
        return "Refused";
    case collab::Client::State::Lost:
        return "Connection lost, trying again";
    }
    return "Not in a session";
}

bool CollabSystem::prepareIdentity(std::string& error) const {
    const std::string wanted = settings_.tlsCert + "\n" + settings_.tlsKey;
    if (identityReady_ && identityFor_ == wanted) {
        return true;
    }
    identityReady_ = false;
    tls::Identity identity;
    bool ok = false;
    if (!settings_.tlsCert.empty() || !settings_.tlsKey.empty()) {
        if (settings_.tlsCert.empty() || settings_.tlsKey.empty()) {
            error = "Give both the certificate file and the key file, or leave both empty";
            return false;
        }
        const auto utf8Path = [](const std::string& text) { return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(text.data()), text.size())); };
        ok = tls::loadIdentity(utf8Path(settings_.tlsCert), utf8Path(settings_.tlsKey), identity, error);
    } else {
        ok = tls::ownIdentity(std::filesystem::path(userDataDir()) / "collab-tls", "NyrexVJ " + ownerName(settings_), identity, error);
    }
    if (!ok) {
        return false;
    }
    identity_ = identity;
    identityFor_ = wanted;
    identityReady_ = true;
    return true;
}

bool CollabSystem::startHost(double now, std::string& error) {
    if (!settings_.enabled) {
        error = "Collaboration is switched off in the settings";
        return false;
    }
    leave(now);
    collab::HostConfig config;
    config.name = ownerName(settings_);
    host_ = std::make_unique<collab::Host>(config, users_, collab::systemRandom());
    bridge_.reset();
    const json root = bridge_.capture(engine_.comp, sync_.cues());
    if (!host_->start(root, error)) {
        host_.reset();
        return false;
    }
    std::shared_ptr<tls::Context> serverTls;
    tlsProblem_.clear();
    if (settings_.tls) {
        std::string reason;
        if (!tls::available(&reason)) {
            tlsProblem_ = reason;
            logLine("Collaboration TLS is not available: " + reason + ", the session is not encrypted");
        } else {
            std::string tlsError;
            if (!prepareIdentity(tlsError)) {
                host_.reset();
                error = "TLS could not be set up: " + tlsError;
                return false;
            }
            serverTls = tls::serverContext(identity_, tlsError);
            if (!serverTls) {
                host_.reset();
                error = "TLS could not be set up: " + tlsError;
                return false;
            }
        }
    }
    if (!net_.listen(settings_.port, settings_.allowRemote, serverTls, error)) {
        host_.reset();
        return false;
    }
    host_->setOwnerName(ownerName(settings_));
    bridge_.configure(bridgeConfig(settings_));
    bridge_.join(engine_.comp, sync_.cues(), host_->project().root(), collab::JoinMode::Host);
    mode_ = CollabMode::Host;
    error_.clear();
    logLine("Collaboration hosting started on port " + std::to_string(net_.port()) + (settings_.allowRemote ? " for other computers" : " on this computer only") + (serverTls ? ", TLS with certificate " + tls::fingerprintText(identity_.fingerprint) : std::string(", not encrypted")));
    return true;
}

bool CollabSystem::join(const std::string& address, int port, const std::string& invite, bool takeShared, double now, std::string& error) {
    if (!settings_.enabled) {
        error = "Collaboration is switched off in the settings";
        return false;
    }
    std::string id;
    collab::Key key{};
    std::string pin;
    if (!collab::UserTable::parseInvite(invite, id, key, pin)) {
        error = "The invitation is not valid";
        return false;
    }
    if (address.empty() || port < 1 || port > 65535) {
        error = "The address is not valid";
        return false;
    }
    std::shared_ptr<tls::Context> clientTls;
    if (!pin.empty() || settings_.joinTls) {
        std::string reason;
        if (!tls::available(&reason)) {
            error = "This connection needs TLS, but " + reason;
            return false;
        }
        clientTls = tls::clientContext(pin, error);
        if (!clientTls) {
            return false;
        }
    }
    leave(now);
    hideKey(key);
    collab::ClientConfig config;
    config.userId = id;
    config.key = key;
    client_ = std::make_unique<collab::Client>(config, collab::systemRandom());
    bridge_.reset();
    bridge_.configure(bridgeConfig(settings_));
    address_ = address;
    guestPort_ = port;
    takeShared_ = takeShared;
    joinPending_ = true;
    retryDelay_ = kRetryFirst;
    retryAt_ = now + retryDelay_;
    guestTls_ = clientTls;
    guestPinned_ = !pin.empty();
    client_->connect(net_.connect(address_, guestPort_, guestTls_), now);
    mode_ = CollabMode::Guest;
    error_.clear();
    logLine("Collaboration joining " + address_ + ":" + std::to_string(guestPort_) + (guestTls_ ? (guestPinned_ ? " with TLS, certificate from the invitation" : " with TLS, certificate checked by this computer") : std::string(" without encryption")));
    return true;
}

void CollabSystem::stopNetwork() {
    net_.stop();
}

void CollabSystem::leave(double now) {
    if (mode_ == CollabMode::Off && !host_ && !client_) {
        return;
    }
    if (client_) {
        client_->disconnect(now);
    }
    if (host_) {
        for (int i = 0; i < 3; ++i) {
            host_->update(now);
        }
        host_->stop();
    }
    stopNetwork();
    host_.reset();
    client_.reset();
    bridge_.reset();
    mode_ = CollabMode::Off;
    joinPending_ = false;
    lastOutgoing_ = 0;
    guestTls_.reset();
    guestPinned_ = false;
    logLine("Collaboration session ended");
}

void CollabSystem::shutdown(double now) {
    leave(now);
    net_.stop();
}

void CollabSystem::harvest(double now) {
    collab::Endpoint* ep = endpoint();
    if (ep == nullptr) {
        return;
    }
    for (collab::Event& event : ep->takeEvents()) {
        CollabEventLine line;
        line.time = now;
        line.event = std::move(event);
        events_.push_back(std::move(line));
        while (events_.size() > kMaxCollabEventLines) {
            events_.pop_front();
        }
    }
}

void CollabSystem::update(double now, bool freezeShow) {
    if (mode_ == CollabMode::Off) {
        return;
    }
    if (!settings_.enabled) {
        leave(now);
        return;
    }
    bridge_.configure(bridgeConfig(settings_));
    if (mode_ == CollabMode::Host && host_) {
        for (std::unique_ptr<collab::Link>& link : net_.takeAccepted()) {
            host_->addLink(std::move(link), now);
        }
        host_->update(now);
    } else if (mode_ == CollabMode::Guest && client_) {
        client_->update(now);
        if (client_->state() == collab::Client::State::Lost && now >= retryAt_) {
            client_->connect(net_.connect(address_, guestPort_, guestTls_), now);
            retryDelay_ = std::min(retryDelay_ * 2.0, kRetryLimit);
            retryAt_ = now + retryDelay_;
        } else if (client_->online()) {
            retryDelay_ = kRetryFirst;
            retryAt_ = now + retryDelay_;
        }
        if (joinPending_ && client_->online()) {
            bridge_.join(engine_.comp, sync_.cues(), client_->project().root(), takeShared_ ? collab::JoinMode::TakeShared : collab::JoinMode::KeepMine);
            joinPending_ = false;
        }
    }
    collab::Endpoint* ep = endpoint();
    if (ep == nullptr) {
        return;
    }
    if (!freezeShow && !joinPending_) {
        bridge_.update(engine_.comp, sync_.cues(), *ep, now);
        const size_t outgoing = bridge_.status().outgoing;
        if (outgoing != lastOutgoing_) {
            lastOutgoing_ = outgoing;
            lastOutgoingChange_ = now;
        }
    }
    if (ep->online()) {
        const std::string focus = "decks/" + std::to_string(engine_.comp.activeDeck);
        ep->setPresence(focus, now - lastOutgoingChange_ < kEditingHold, now);
    }
    harvest(now);
}

collab::UndoResult CollabSystem::undo() {
    collab::Endpoint* ep = endpoint();
    if (ep == nullptr) {
        return collab::UndoResult();
    }
    return bridge_.undo(engine_.comp, sync_.cues(), *ep);
}

collab::UndoResult CollabSystem::redo() {
    collab::Endpoint* ep = endpoint();
    if (ep == nullptr) {
        return collab::UndoResult();
    }
    return bridge_.redo(engine_.comp, sync_.cues(), *ep);
}

bool CollabSystem::addUser(const std::string& name, collab::Role role, collab::UserRecord& made, std::string& error) {
    if (!users_.add(name, role, collab::systemRandom(), made, error)) {
        return false;
    }
    hideKey(made.key);
    saveUsers();
    return true;
}

bool CollabSystem::removeUser(const std::string& id, double now) {
    if (host_) {
        host_->kick(id, now);
    }
    if (!users_.remove(id)) {
        return false;
    }
    saveUsers();
    return true;
}

bool CollabSystem::setUserRole(const std::string& id, collab::Role role) {
    if (!users_.setRole(id, role)) {
        return false;
    }
    if (host_) {
        host_->setRole(id, role);
    }
    saveUsers();
    return true;
}

void CollabSystem::kickUser(const std::string& id, double now) {
    if (host_) {
        host_->kick(id, now);
    }
}

std::string CollabSystem::inviteFor(const std::string& id) const {
    const collab::UserRecord* user = users_.find(id);
    if (user == nullptr) {
        return std::string();
    }
    std::string error;
    if (settings_.tls && tls::available() && prepareIdentity(error)) {
        return collab::UserTable::inviteText(*user, identity_.fingerprint);
    }
    return collab::UserTable::inviteText(*user);
}

bool CollabSystem::importUsers(const std::string& text, std::string& error) {
    collab::UserTable fresh;
    if (!fresh.fromJson(text, error)) {
        return false;
    }
    users_ = std::move(fresh);
    hideUsers(users_);
    saveUsers();
    return true;
}

json CollabSystem::report() const {
    json node;
    node["enabled"] = settings_.enabled;
    node["mode"] = mode_ == CollabMode::Host ? "host" : (mode_ == CollabMode::Guest ? "guest" : "off");
    node["online"] = online();
    node["seq"] = seq();
    node["users"] = users_.all().size();
    const collab::SessionStats& session = stats();
    node["accepted"] = session.accepted;
    node["rejected"] = session.rejected;
    node["authFailures"] = session.authFailures;
    node["opsApplied"] = session.opsApplied;
    node["opsRefused"] = session.opsRefused;
    node["conflicts"] = session.conflicts;
    node["resyncs"] = session.resyncs;
    const collab::BridgeStatus& bridge = bridge_.status();
    node["held"] = bridge.held;
    node["outgoing"] = bridge.outgoing;
    node["conflictsOpen"] = bridge.conflicts;
    node["unmatched"] = bridge.unmatched;
    node["shared"] = bridge.shared;
    node["appliedRemote"] = bridge.appliedRemote;
    node["reconcileMicros"] = bridge.lastMicros;
    node["reconcileWorstMicros"] = bridge.worstMicros;
    const collab::NetStats net = net_.stats();
    node["bytesIn"] = net.bytesIn;
    node["bytesOut"] = net.bytesOut;
    return node;
}

}
