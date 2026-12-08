#pragma once

#include "control/collab_net.hpp"
#include "control/tls_session.hpp"
#include "control/sync_system.hpp"
#include "core/collab_bridge.hpp"
#include "core/collab_session.hpp"
#include "render/engine.hpp"

#include <nlohmann/json.hpp>

#include <deque>
#include <memory>
#include <string>
#include <vector>

namespace nvj {

constexpr int kDefaultCollabPort = 9040;
constexpr size_t kMaxCollabEventLines = 200;

struct CollabSettings {
    bool enabled = false;
    int port = kDefaultCollabPort;
    bool allowRemote = false;
    std::string host = "127.0.0.1";
    std::string name;
    bool autoShare = false;
    bool protectLive = true;
    bool tls = true;
    std::string tlsCert;
    std::string tlsKey;
    bool joinTls = false;
    bool operator==(const CollabSettings&) const = default;
};

enum class CollabMode { Off, Host, Guest };

struct CollabEventLine {
    double time = 0.0;
    collab::Event event;
};

class CollabSystem {
public:
    CollabSystem(Engine& engine, SyncSystem& sync);
    ~CollabSystem();
    CollabSystem(const CollabSystem&) = delete;
    CollabSystem& operator=(const CollabSystem&) = delete;

    void configure(const CollabSettings& settings);
    const CollabSettings& settings() const { return settings_; }
    void load();

    bool startHost(double now, std::string& error);
    bool join(const std::string& address, int port, const std::string& invite, bool takeShared, double now, std::string& error);
    void leave(double now);
    void update(double now, bool freezeShow);
    void shutdown(double now);

    CollabMode mode() const { return mode_; }
    bool active() const { return mode_ != CollabMode::Off; }
    bool online() const;
    bool mayEdit() const;
    std::string stateText() const;
    const std::string& error() const { return error_; }
    int port() const { return net_.port(); }
    bool listening() const { return net_.listening(); }
    bool listeningForOthers() const { return net_.remote(); }
    collab::Role role() const;
    std::string hostName() const;
    std::string sessionId() const;
    std::uint64_t seq() const;
    std::vector<collab::Member> members() const;
    const std::deque<CollabEventLine>& events() const { return events_; }
    const collab::SessionStats& stats() const;
    collab::NetStats netStats() const { return net_.stats(); }
    size_t onlineCount() const;
    const collab::Client* client() const { return client_.get(); }
    const collab::Host* host() const { return host_.get(); }

    collab::Bridge& bridge() { return bridge_; }
    const collab::Bridge& bridge() const { return bridge_; }
    void shareNow() { bridge_.requestShare(); }
    void takeIntoShow() { bridge_.requestTakeLive(); }
    collab::UndoResult undo();
    collab::UndoResult redo();

    const collab::UserTable& users() const { return users_; }
    bool addUser(const std::string& name, collab::Role role, collab::UserRecord& made, std::string& error);
    bool removeUser(const std::string& id, double now);
    bool setUserRole(const std::string& id, collab::Role role);
    void kickUser(const std::string& id, double now);
    std::string inviteFor(const std::string& id) const;
    bool hostEncrypted() const { return net_.tlsListening(); }
    std::string tlsFingerprint() const { return identityReady_ ? identity_.fingerprint : std::string(); }
    const tls::Identity& tlsIdentity() const { return identity_; }
    const std::string& tlsProblem() const { return tlsProblem_; }
    collab::Security guestSecurity() const { return net_.clientSecurity(); }
    bool guestUsesTls() const { return guestTls_ != nullptr; }
    bool guestPinned() const { return guestPinned_; }
    bool importUsers(const std::string& text, std::string& error);
    std::string usersPath() const;
    void setUsersPath(const std::string& path) { usersPathOverride_ = path; }

    nlohmann::json report() const;

private:
    collab::Endpoint* endpoint() const;
    void saveUsers();
    void pump(double now);
    void harvest(double now);
    void stopNetwork();
    bool prepareIdentity(std::string& error) const;

    Engine& engine_;
    SyncSystem& sync_;
    CollabSettings settings_;
    CollabMode mode_ = CollabMode::Off;
    collab::UserTable users_;
    collab::Net net_;
    std::unique_ptr<collab::Host> host_;
    std::unique_ptr<collab::Client> client_;
    collab::Bridge bridge_;
    std::deque<CollabEventLine> events_;
    std::string error_;
    std::string address_;
    int guestPort_ = 0;
    bool takeShared_ = true;
    bool joinPending_ = false;
    double retryAt_ = 0.0;
    double retryDelay_ = 1.0;
    double lastOutgoingChange_ = -1.0e9;
    size_t lastOutgoing_ = 0;
    bool usersLoaded_ = false;
    std::string usersPathOverride_;
    mutable tls::Identity identity_;
    mutable bool identityReady_ = false;
    mutable std::string identityFor_;
    std::string tlsProblem_;
    std::shared_ptr<tls::Context> guestTls_;
    bool guestPinned_ = false;
};

}
