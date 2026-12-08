#pragma once

#include "core/collab_doc.hpp"
#include "core/collab_wire.hpp"

#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace nvj::collab {

constexpr int kOwnerSite = 1;
constexpr size_t kDefaultLogEntries = 2048;

RandomSource systemRandom();

struct UserRecord {
    std::string id;
    std::string name;
    Role role = Role::Editor;
    Key key{};
};

class UserTable {
public:
    bool add(const std::string& name, Role role, const RandomSource& random, UserRecord& created, std::string& error);
    const UserRecord* find(const std::string& id) const;
    bool remove(const std::string& id);
    bool setRole(const std::string& id, Role role);
    const std::vector<UserRecord>& all() const { return users_; }
    std::string toJson() const;
    bool fromJson(const std::string& text, std::string& error);

    static std::string inviteText(const UserRecord& user);
    static std::string inviteText(const UserRecord& user, const std::string& tlsFingerprint);
    static bool parseInvite(const std::string& text, std::string& id, Key& key);
    static bool parseInvite(const std::string& text, std::string& id, Key& key, std::string& tlsFingerprint);
    static std::string cleanName(const std::string& name);

private:
    std::vector<UserRecord> users_;
};

struct Member {
    int site = 0;
    std::string userId;
    std::string name;
    Role role = Role::Viewer;
    int colour = 0;
    bool online = false;
    std::string focus;
    bool editing = false;
};

struct LogEntry {
    std::uint64_t seq = 0;
    int site = 0;
    double time = 0.0;
    std::vector<Op> ops;
    std::vector<Json> replaced;
    std::vector<bool> hadReplaced;
    std::vector<bool> overwrote;
};

struct RemoteChange {
    std::uint64_t seq = 0;
    int site = 0;
    std::string name;
    std::vector<Op> ops;
    bool overwrote = false;
};

struct SubmitReport {
    std::uint64_t id = 0;
    std::uint64_t seq = 0;
    std::string error;
    std::vector<Op> ops;
    std::vector<Outcome> outcomes;
    std::vector<std::string> reasons;
    bool anyApplied() const;
    bool anyRefused() const;
};

struct Event {
    enum class Kind { Joined, Left, Kicked, AuthFailed, Locked, VersionMismatch, Denied, RateLimited, Malformed, Replaced, Conflict, Resynced, Rejected };
    Kind kind = Kind::Joined;
    int site = 0;
    std::string name;
    std::string detail;
    double time = 0.0;
};

struct SessionStats {
    std::uint64_t accepted = 0;
    std::uint64_t rejected = 0;
    std::uint64_t authFailures = 0;
    std::uint64_t framesIn = 0;
    std::uint64_t framesOut = 0;
    std::uint64_t bytesIn = 0;
    std::uint64_t bytesOut = 0;
    std::uint64_t opsApplied = 0;
    std::uint64_t opsRefused = 0;
    std::uint64_t conflicts = 0;
    std::uint64_t malformed = 0;
    std::uint64_t rateLimited = 0;
    std::uint64_t duplicates = 0;
    std::uint64_t resyncs = 0;
};

class Endpoint {
public:
    virtual ~Endpoint() = default;
    virtual bool online() const = 0;
    virtual bool mayEdit() const = 0;
    virtual const Document& project() const = 0;
    virtual std::uint64_t seq() const = 0;
    virtual bool busy() const = 0;
    virtual bool submit(std::vector<Op> ops, Policy policy, double now) = 0;
    virtual bool takeReport(SubmitReport& report) = 0;
    virtual void setPresence(const std::string& focus, bool editing, double now) = 0;
    virtual std::vector<Member> members() const = 0;
    virtual std::vector<RemoteChange> takeChanges() = 0;
    virtual std::vector<Event> takeEvents() = 0;
    virtual bool takeResynced() = 0;
    virtual int site() const = 0;
};

struct HostConfig {
    std::string name = "NyrexVJ";
    size_t maxLog = kDefaultLogEntries;
    size_t maxLinks = 16;
    size_t maxUnfinishedPerAddress = 4;
    double handshakeSeconds = 5.0;
    double idleSeconds = 15.0;
    double opsPerSecond = 400.0;
    double opsBurst = 800.0;
    int maxSignInsPerUser = 30;
    double userSignInWindow = 60.0;
    int failureLimit = 5;
    double failureWindow = 60.0;
    double lockSeconds = 60.0;
    double presenceInterval = 0.2;
};

class Host : public Endpoint {
public:
    Host(const HostConfig& config, UserTable& users, RandomSource random);
    ~Host() override;
    Host(const Host&) = delete;
    Host& operator=(const Host&) = delete;

    bool start(Json root, std::string& error);
    void stop();
    bool started() const { return started_; }
    void addLink(std::unique_ptr<Link> link, double now);
    void update(double now);

    void setRole(const std::string& userId, Role role);
    void kick(const std::string& userId, double now);
    void setOwnerName(const std::string& name);
    void setOwnerPresence(const std::string& focus, bool editing);
    std::string sessionId() const { return session_; }
    const std::deque<LogEntry>& log() const { return log_; }
    const HostConfig& config() const { return config_; }
    const SessionStats& stats() const { return stats_; }
    size_t linkCount() const { return peers_.size(); }
    size_t onlineCount() const;
    bool replaceDocument(Json root, std::string& error);

    bool online() const override { return started_; }
    bool mayEdit() const override { return started_; }
    const Document& project() const override { return doc_; }
    std::uint64_t seq() const override { return seq_; }
    bool busy() const override { return false; }
    bool submit(std::vector<Op> ops, Policy policy, double now) override;
    bool takeReport(SubmitReport& report) override;
    void setPresence(const std::string& focus, bool editing, double) override { setOwnerPresence(focus, editing); }
    std::vector<Member> members() const override;
    std::vector<RemoteChange> takeChanges() override;
    std::vector<Event> takeEvents() override;
    bool takeResynced() override { return false; }
    int site() const override { return kOwnerSite; }

private:
    struct Peer;
    struct Failure {
        int count = 0;
        double first = 0.0;
        double lockedUntil = 0.0;
    };
    struct UserLimit {
        double tokens = 0.0;
        double tokenTime = 0.0;
        int signIns = 0;
        double signInStart = 0.0;
    };

    void pump(Peer& peer, double now);
    void handle(Peer& peer, const std::string& payload, double now);
    void onHello(Peer& peer, const Json& node, double now);
    void onAuth(Peer& peer, const Json& node, double now);
    void onSubmit(Peer& peer, const Json& node, double now);
    void onPresence(Peer& peer, const Json& node, double now);
    void sendPlain(Peer& peer, const Json& node);
    void sendSecure(Peer& peer, const Json& node);
    void reject(Peer& peer, RejectCode code, const std::string& text);
    void drop(Peer& peer, double now, bool announce);
    void leave(Peer& peer, double now);
    void violation(Peer& peer, const std::string& text, double now);
    bool lockedOut(std::uint32_t address, double now);
    void noteFailure(std::uint32_t address, double now);
    SubmitReport process(int site, const std::string& name, Role role, const std::vector<Op>& ops, Policy policy, double now, std::uint64_t id);
    void broadcastChange(const LogEntry& entry, int exceptSite);
    void broadcastRoster();
    Json rosterJson() const;
    Json entryJson(const LogEntry& entry) const;
    Member* memberBySite(int site);
    Member* memberByUser(const std::string& userId);
    void pushEvent(Event::Kind kind, int site, const std::string& name, const std::string& detail, double now);

    HostConfig config_;
    UserTable& users_;
    RandomSource random_;
    Document doc_;
    bool started_ = false;
    std::string session_;
    std::uint64_t seq_ = 0;
    std::deque<LogEntry> log_;
    std::vector<std::unique_ptr<Peer>> peers_;
    std::vector<Member> members_;
    std::map<std::uint32_t, Failure> failures_;
    std::map<std::string, UserLimit> userLimits_;
    std::vector<RemoteChange> ownerChanges_;
    std::vector<Event> events_;
    SubmitReport lastReport_;
    bool haveReport_ = false;
    SessionStats stats_;
    double lastRoster_ = -1.0;
    double lastAddressLimitEvent_ = -1.0e9;
    bool rosterDirty_ = false;
    std::uint64_t nextId_ = 1;
};

struct ClientConfig {
    std::string userId;
    Key key{};
    double handshakeSeconds = 5.0;
    double idleSeconds = 10.0;
    double pingSeconds = 2.0;
    double presenceInterval = 0.2;
};

struct RejectInfo {
    RejectCode code = RejectCode::Closed;
    std::string text;
    int minVersion = 0;
    int maxVersion = 0;
    bool valid = false;
};

class Client : public Endpoint {
public:
    enum class State { Idle, Handshake, Online, Rejected, Lost };

    Client(const ClientConfig& config, RandomSource random);
    ~Client() override;
    Client(const Client&) = delete;
    Client& operator=(const Client&) = delete;

    void connect(std::unique_ptr<Link> link, double now);
    void disconnect(double now);
    void update(double now);
    State state() const { return state_; }
    const RejectInfo& rejection() const { return reject_; }
    const SessionStats& stats() const { return stats_; }
    std::string sessionId() const { return session_; }
    Role role() const { return role_; }
    const std::string& hostName() const { return hostName_; }
    bool everSynced() const { return synced_; }
    void forgetSession();

    bool online() const override { return state_ == State::Online; }
    bool mayEdit() const override { return state_ == State::Online && roleMayEdit(role_); }
    const Document& project() const override { return doc_; }
    std::uint64_t seq() const override { return seq_; }
    bool busy() const override { return inFlight_; }
    bool submit(std::vector<Op> ops, Policy policy, double now) override;
    bool takeReport(SubmitReport& report) override;
    void setPresence(const std::string& focus, bool editing, double now) override;
    std::vector<Member> members() const override { return members_; }
    std::vector<RemoteChange> takeChanges() override;
    std::vector<Event> takeEvents() override;
    bool takeResynced() override;
    int site() const override { return site_; }

private:
    void handle(const std::string& payload, double now);
    void onChallenge(const Json& node, double now);
    void onWelcome(const Json& node, double now);
    void onChange(const Json& node, double now);
    void onResult(const Json& node, double now);
    void onSnapshot(const Json& node, double now);
    void onRoster(const Json& node);
    void onReject(const Json& node, double now);
    void send(const Json& node, bool secure);
    void lose(double now, const std::string& text);
    void requestResync(double now);
    void applyEntry(const Json& entry, double now);
    std::string memberName(int site) const;
    void pushEvent(Event::Kind kind, int site, const std::string& name, const std::string& detail, double now);

    ClientConfig config_;
    RandomSource random_;
    std::unique_ptr<Link> link_;
    Channel channel_{false};
    State state_ = State::Idle;
    RejectInfo reject_;
    Document doc_;
    std::string session_;
    std::uint64_t seq_ = 0;
    bool synced_ = false;
    Role role_ = Role::Viewer;
    int site_ = 0;
    std::string hostName_;
    std::string clientNonce_;
    double connectedAt_ = 0.0;
    double lastReceived_ = 0.0;
    double lastSent_ = 0.0;
    double lastPresence_ = -1.0;
    bool inFlight_ = false;
    std::uint64_t flightId_ = 0;
    std::vector<Op> flightOps_;
    Policy flightPolicy_ = Policy::Hold;
    std::uint64_t nextId_ = 1;
    bool waitingResync_ = false;
    bool resynced_ = false;
    SubmitReport report_;
    bool haveReport_ = false;
    std::vector<Member> members_;
    std::vector<RemoteChange> changes_;
    std::vector<Event> events_;
    SessionStats stats_;
};

}
