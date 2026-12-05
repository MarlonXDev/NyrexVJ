#include "check.hpp"

#include "core/collab_doc.hpp"
#include "core/collab_session.hpp"
#include "core/collab_wire.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace {

using namespace nvj::collab;

RandomSource seeded(std::uint64_t seed) {
    auto state = std::make_shared<std::uint64_t>(seed * 2862933555777941757ull + 3037000493ull);
    return [state](unsigned char* out, size_t size) {
        for (size_t i = 0; i < size; ++i) {
            *state = *state * 6364136223846793005ull + 1442695040888963407ull;
            out[i] = static_cast<unsigned char>((*state >> 33) & 0xff);
        }
        return true;
    };
}

Json sampleRoot() {
    Json root = Document::emptyRoot();
    root["decks"] = Json::object();
    root["decks"]["0"] = Json{{"name", "Main"}, {"layers", Json::array({Json{{"opacity", 1.0}}, Json{{"opacity", 0.5}}})}};
    return root;
}

Op setOp(const std::string& path, const Json& value) {
    Op op;
    op.path = path;
    op.value = value;
    return op;
}

struct Rig {
    UserTable users;
    HostConfig config;
    std::unique_ptr<Host> host;
    UserRecord ada;
    UserRecord bo;
    UserRecord cy;
    double now = 100.0;

    explicit Rig(const HostConfig& custom = HostConfig(), std::uint64_t seed = 1) : config(custom) {
        std::string error;
        const RandomSource random = seeded(seed);
        users.add("Ada", Role::Editor, random, ada, error);
        users.add("Bo", Role::Viewer, random, bo, error);
        users.add("Cy", Role::Editor, random, cy, error);
        host = std::make_unique<Host>(config, users, seeded(seed + 1000));
        host->start(sampleRoot(), error);
    }

    void step(int count = 1, double dt = 0.05) {
        for (int i = 0; i < count; ++i) {
            now += dt;
            host->update(now);
        }
    }
};

struct RawPeer {
    std::shared_ptr<MemoryLink::Shared> shared;
    std::unique_ptr<MemoryLink> link;
    Channel channel{false};
    std::string clientNonce = "00112233445566778899aabbccddeeff";
    std::string hostNonce;
    Json lastReply;
    bool lastPlain = false;
    std::string authFrame;
    std::string helloFrame;

    RawPeer(Rig& rig, std::uint32_t address) {
        auto pair = MemoryLink::pair(shared, address);
        link = std::move(pair.first);
        rig.host->addLink(std::move(pair.second), rig.now);
    }

    void sendPlain(const Json& node) {
        link->send(channel.sealPlain(node.dump()));
    }

    void sendSecure(const Json& node) {
        link->send(channel.seal(node.dump()));
    }

    bool read(Json& out, bool& plain) {
        std::string payload;
        if (!link->receive(payload)) {
            return false;
        }
        std::string body;
        std::string error;
        if (!channel.open(payload, body, plain, error)) {
            return false;
        }
        out = Json::parse(body, nullptr, false);
        return !out.is_discarded();
    }

    Json hello(const std::string& user) {
        Json node = message("hello");
        node["v"] = 1;
        node["minV"] = 1;
        node["user"] = user;
        node["cn"] = clientNonce;
        return node;
    }

    bool challenge(Rig& rig, const std::string& user) {
        const Json node = hello(user);
        helloFrame = channel.sealPlain(node.dump());
        link->send(helloFrame);
        rig.step(2);
        Json reply;
        bool plain = false;
        if (!read(reply, plain) || !plain || reply["t"] != "challenge") {
            lastReply = reply;
            return false;
        }
        hostNonce = reply["hn"].get<std::string>();
        return true;
    }

    bool login(Rig& rig, const UserRecord& user, const Key* wrongKey = nullptr) {
        if (!challenge(rig, user.id)) {
            return false;
        }
        const Key key = wrongKey != nullptr ? *wrongKey : user.key;
        const nvj::netsync::Bytes proof = authProof(key, user.id, clientNonce, hostNonce);
        Json auth = message("auth");
        auth["proof"] = hexEncode(proof.data(), proof.size());
        authFrame = channel.sealPlain(auth.dump());
        channel.secure(sessionKey(key, user.id, clientNonce, hostNonce));
        link->send(authFrame);
        rig.step(2);
        Json welcome;
        bool plain = false;
        if (!read(welcome, plain)) {
            return false;
        }
        lastReply = welcome;
        lastPlain = plain;
        return !plain && welcome["t"] == "welcome";
    }

    bool readType(const char* type, Json& out) {
        bool plain = false;
        while (read(out, plain)) {
            if (out["t"] == type) {
                return true;
            }
        }
        return false;
    }

    bool closedByHost() const {
        return !link->open();
    }
};

Json submitMessage(std::uint64_t id, double value) {
    Json node = message("submit");
    node["id"] = id;
    node["pol"] = "force";
    node["ops"] = Json::array({opToJson(setOp("decks/0/layers/1/opacity", value))});
    return node;
}

bool hasEvent(Host& host, Event::Kind kind, const std::string& detail = std::string()) {
    bool found = false;
    for (const Event& event : host.takeEvents()) {
        found = found || (event.kind == kind && (detail.empty() || event.detail == detail));
    }
    return found;
}

int submitMany(Rig& rig, RawPeer& peer, int count, std::uint64_t firstId, int& limited) {
    int applied = 0;
    limited = 0;
    for (int i = 0; i < count; ++i) {
        peer.sendSecure(submitMessage(firstId + static_cast<std::uint64_t>(i), 0.1 + 0.001 * i));
    }
    rig.step(2);
    Json reply;
    while (peer.readType("result", reply)) {
        if (reply.contains("err") && reply["err"] == "rate") {
            ++limited;
        } else {
            ++applied;
        }
    }
    return applied;
}

void testAuthReplayAcrossConnections() {
    Rig rig;
    RawPeer first(rig, 0x0a000001u);
    CHECK(first.login(rig, rig.ada));
    CHECK(rig.host->onlineCount() == 1);
    const std::string capturedHello = first.helloFrame;
    const std::string capturedAuth = first.authFrame;
    CHECK(!capturedHello.empty() && !capturedAuth.empty());
    const std::uint64_t failuresBefore = rig.host->stats().authFailures;

    RawPeer replay(rig, 0x0a000002u);
    replay.link->send(capturedHello);
    rig.step(2);
    Json challenge;
    bool plain = false;
    CHECK(replay.read(challenge, plain) && plain && challenge["t"] == "challenge");
    CHECK(challenge["hn"].get<std::string>() != first.hostNonce);
    replay.link->send(capturedAuth);
    rig.step(2);
    Json reject;
    CHECK(replay.read(reject, plain) && plain && reject["t"] == "reject" && reject["code"] == "auth");
    CHECK(replay.closedByHost());
    CHECK(rig.host->stats().authFailures == failuresBefore + 1);
    CHECK(!first.closedByHost());
    CHECK(rig.host->onlineCount() == 1);
    CHECK(!hasEvent(*rig.host, Event::Kind::Replaced));

    RawPeer together(rig, 0x0a000003u);
    together.link->send(capturedHello);
    together.link->send(capturedAuth);
    rig.step(2);
    Json first1;
    CHECK(together.read(first1, plain) && plain);
    CHECK(together.closedByHost());
    CHECK(rig.host->onlineCount() == 1);

    RawPeer bare(rig, 0x0a000004u);
    bare.link->send(capturedAuth);
    rig.step(2);
    CHECK(bare.closedByHost());
    CHECK(rig.host->onlineCount() == 1);
    CHECK(rig.host->seq() == 0);
}

void testSessionFrameReplayOnAnotherConnection() {
    Rig rig;
    RawPeer first(rig, 0x0a000011u);
    CHECK(first.login(rig, rig.ada));
    const std::string captured = first.channel.seal(submitMessage(1, 0.25).dump());
    first.link->send(captured);
    rig.step(2);
    CHECK(rig.host->seq() == 1);
    CHECK(*rig.host->project().find("decks/0/layers/1/opacity") == 0.25);

    RawPeer second(rig, 0x0a000012u);
    CHECK(second.login(rig, rig.ada));
    CHECK(first.closedByHost());
    CHECK(hasEvent(*rig.host, Event::Kind::Replaced));
    second.link->send(captured);
    rig.step(2);
    CHECK(second.closedByHost());
    CHECK(rig.host->seq() == 1);
    CHECK(rig.host->stats().malformed >= 1);

    RawPeer third(rig, 0x0a000013u);
    CHECK(third.login(rig, rig.cy));
    third.link->send(captured);
    rig.step(2);
    CHECK(third.closedByHost());
    CHECK(rig.host->seq() == 1);
}

void testSameInvitationInTwoConnections() {
    Rig rig;
    RawPeer first(rig, 0x0a000021u);
    RawPeer second(rig, 0x0a000022u);
    CHECK(first.login(rig, rig.ada));
    CHECK(rig.host->onlineCount() == 1);
    CHECK(second.login(rig, rig.ada));
    Json bye;
    CHECK(first.readType("bye", bye) && bye["why"] == "replaced");
    CHECK(first.closedByHost());
    CHECK(!second.closedByHost());
    CHECK(rig.host->onlineCount() == 1);
    CHECK(hasEvent(*rig.host, Event::Kind::Replaced));
    size_t adaOnline = 0;
    for (const Member& member : rig.host->members()) {
        adaOnline += member.name == "Ada" && member.online ? 1 : 0;
    }
    CHECK(adaOnline == 1);
    second.sendSecure(submitMessage(7, 0.3));
    rig.step(2);
    Json result;
    CHECK(second.readType("result", result) && result["id"] == 7);
    CHECK(*rig.host->project().find("decks/0/layers/1/opacity") == 0.3);
}

void testAbortInHandshake() {
    Rig rig;
    {
        RawPeer peer(rig, 0x0a000031u);
        peer.link->send(peer.channel.sealPlain(peer.hello(rig.ada.id).dump()));
        rig.step(1);
        peer.link->close();
        rig.step(2);
        CHECK(rig.host->linkCount() == 0);
    }
    {
        RawPeer peer(rig, 0x0a000032u);
        CHECK(peer.challenge(rig, rig.ada.id));
        peer.link->close();
        rig.step(2);
        CHECK(rig.host->linkCount() == 0);
    }
    CHECK(rig.host->stats().authFailures == 0);
    CHECK(rig.host->stats().accepted == 0);
    CHECK(rig.host->onlineCount() == 0);
    CHECK(!hasEvent(*rig.host, Event::Kind::AuthFailed));
    for (int i = 0; i < 12; ++i) {
        RawPeer peer(rig, 0x0a000033u);
        CHECK(peer.challenge(rig, rig.ada.id));
        peer.link->close();
        rig.step(2);
    }
    RawPeer fine(rig, 0x0a000033u);
    CHECK(fine.login(rig, rig.ada));
    {
        RawPeer peer(rig, 0x0a000034u);
        CHECK(peer.challenge(rig, rig.bo.id));
        Json auth = message("auth");
        auth["proof"] = "zz";
        peer.sendPlain(auth);
        rig.step(2);
        Json reject;
        bool plain = false;
        CHECK(peer.read(reject, plain) && reject["t"] == "reject" && reject["code"] == "auth");
        CHECK(peer.closedByHost());
        CHECK(rig.host->stats().authFailures == 1);
    }
    {
        RawPeer peer(rig, 0x0a000035u);
        CHECK(peer.challenge(rig, rig.cy.id));
        rig.step(130);
        CHECK(peer.closedByHost());
        CHECK(rig.host->stats().authFailures == 1);
    }
    {
        RawPeer peer(rig, 0x0a000036u);
        CHECK(peer.login(rig, rig.cy));
        peer.sendPlain(Json{{"t", "auth"}, {"proof", std::string(64, '0')}});
        rig.step(2);
        CHECK(peer.closedByHost());
    }
    {
        RawPeer peer(rig, 0x0a000037u);
        CHECK(peer.login(rig, rig.bo));
        peer.link->close();
        rig.step(2);
        CHECK(!hasEvent(*rig.host, Event::Kind::Locked));
        bool bobOnline = false;
        for (const Member& member : rig.host->members()) {
            bobOnline = bobOnline || (member.name == "Bo" && member.online);
        }
        CHECK(!bobOnline);
    }
}

void testRemovedInvitationIsRefusedLikeAWrongKey() {
    Rig rig;
    RawPeer online(rig, 0x0a000041u);
    CHECK(online.login(rig, rig.ada));
    const UserRecord removed = rig.ada;
    CHECK(rig.users.remove(removed.id));
    rig.host->kick(removed.id, rig.now);
    rig.step(2);
    CHECK(online.closedByHost());

    RawPeer old(rig, 0x0a000042u);
    CHECK(!old.login(rig, removed));
    CHECK(old.lastReply["t"] == "reject" && old.lastReply["code"] == "auth");
    CHECK(old.closedByHost());

    Key wrong = rig.cy.key;
    wrong[0] ^= 1;
    RawPeer wrongKey(rig, 0x0a000043u);
    CHECK(!wrongKey.login(rig, rig.cy, &wrong));
    CHECK(wrongKey.lastReply["text"] == old.lastReply["text"]);
    CHECK(wrongKey.lastReply["code"] == old.lastReply["code"]);

    UserRecord again;
    std::string error;
    CHECK(rig.users.add("Ada", Role::Editor, seeded(77), again, error));
    CHECK(again.id != removed.id);
    RawPeer fresh(rig, 0x0a000044u);
    CHECK(fresh.login(rig, again));
    RawPeer stale(rig, 0x0a000045u);
    CHECK(!stale.login(rig, removed));
    CHECK(rig.host->onlineCount() == 1);
}

void testOpsLimitSurvivesReconnect() {
    HostConfig tight;
    tight.opsPerSecond = 10.0;
    tight.opsBurst = 20.0;
    Rig rig(tight);
    RawPeer first(rig, 0x0a000051u);
    CHECK(first.login(rig, rig.ada));
    int limited = 0;
    const int applied = submitMany(rig, first, 30, 1, limited);
    CHECK(applied == 20);
    CHECK(limited == 10);

    RawPeer second(rig, 0x0a000052u);
    CHECK(second.login(rig, rig.ada));
    int limitedAgain = 0;
    const int appliedAgain = submitMany(rig, second, 15, 100, limitedAgain);
    CHECK(appliedAgain <= 6);
    CHECK(limitedAgain >= 9);
    CHECK(appliedAgain + limitedAgain == 15);
    CHECK(rig.host->stats().rateLimited >= 19);

    RawPeer other(rig, 0x0a000053u);
    CHECK(other.login(rig, rig.cy));
    int otherLimited = 0;
    const int otherApplied = submitMany(rig, other, 15, 200, otherLimited);
    CHECK(otherApplied == 15 && otherLimited == 0);

    rig.step(1, 3.0);
    int later = 0;
    CHECK(submitMany(rig, second, 15, 300, later) == 15);
    CHECK(later == 0);
}

void testSignInsPerUser() {
    HostConfig tight;
    tight.maxSignInsPerUser = 5;
    Rig rig(tight);
    std::vector<std::unique_ptr<RawPeer>> keep;
    for (int i = 0; i < 5; ++i) {
        keep.push_back(std::make_unique<RawPeer>(rig, 0x0a000061u + static_cast<std::uint32_t>(i)));
        CHECK(keep.back()->login(rig, rig.ada));
    }
    RawPeer sixth(rig, 0x0a000070u);
    CHECK(!sixth.login(rig, rig.ada));
    CHECK(sixth.lastReply["t"] == "reject" && sixth.lastReply["code"] == "locked");
    CHECK(sixth.closedByHost());
    CHECK(hasEvent(*rig.host, Event::Kind::Rejected, "signins"));
    CHECK(rig.host->onlineCount() == 1);
    CHECK(!keep.back()->closedByHost());

    RawPeer cy(rig, 0x0a000071u);
    CHECK(cy.login(rig, rig.cy));
    RawPeer bo(rig, 0x0a000072u);
    CHECK(bo.login(rig, rig.bo));
    CHECK(rig.host->onlineCount() == 3);

    rig.step(1, 61.0);
    RawPeer later(rig, 0x0a000073u);
    CHECK(later.login(rig, rig.ada));
}

void testWrongKeysDoNotUseUpTheUsersSignIns() {
    HostConfig tight;
    tight.maxSignInsPerUser = 5;
    Rig rig(tight);
    Key wrong = rig.ada.key;
    wrong[5] ^= 0x10;
    for (int i = 0; i < 40; ++i) {
        RawPeer attacker(rig, 0x0b000001u + static_cast<std::uint32_t>(i));
        CHECK(!attacker.login(rig, rig.ada, &wrong));
        CHECK(attacker.lastReply["code"] == "auth");
    }
    CHECK(rig.host->stats().authFailures == 40);
    std::vector<std::unique_ptr<RawPeer>> keep;
    for (int i = 0; i < 5; ++i) {
        keep.push_back(std::make_unique<RawPeer>(rig, 0x0a000081u + static_cast<std::uint32_t>(i)));
        CHECK(keep.back()->login(rig, rig.ada));
    }
}

void testLimitsPerAddressStillHoldBesidesPerUser() {
    Rig rig;
    Key wrong = rig.bo.key;
    wrong[1] ^= 1;
    const std::uint32_t attacker = 0xc0a80010u;
    for (int i = 0; i < 5; ++i) {
        RawPeer peer(rig, attacker);
        CHECK(!peer.login(rig, rig.bo, &wrong));
    }
    RawPeer locked(rig, attacker);
    locked.link->send(locked.channel.sealPlain(locked.hello(rig.ada.id).dump()));
    rig.step(2);
    Json reply;
    bool plain = false;
    CHECK(locked.read(reply, plain) && reply["t"] == "reject" && reply["code"] == "locked");
    RawPeer other(rig, 0xc0a80011u);
    CHECK(other.login(rig, rig.ada));
}

void testDefaults() {
    const HostConfig config;
    CHECK(config.maxSignInsPerUser == 30);
    CHECK(config.userSignInWindow == 60.0);
    CHECK(config.maxUnfinishedPerAddress == 4);
    CHECK(config.maxLinks == 16);
    CHECK(config.failureLimit == 5);
    CHECK(config.opsPerSecond == 400.0 && config.opsBurst == 800.0);
}

}

int main() {
    testDefaults();
    testAuthReplayAcrossConnections();
    testSessionFrameReplayOnAnotherConnection();
    testSameInvitationInTwoConnections();
    testAbortInHandshake();
    testRemovedInvitationIsRefusedLikeAWrongKey();
    testOpsLimitSurvivesReconnect();
    testSignInsPerUser();
    testWrongKeysDoNotUseUpTheUsersSignIns();
    testLimitsPerAddressStillHoldBesidesPerUser();
    return testing::finish();
}
