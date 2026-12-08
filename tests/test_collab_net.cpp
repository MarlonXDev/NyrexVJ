#include "check.hpp"

#include "control/collab_net.hpp"
#include "control/tcp_socket.hpp"
#include "control/tls_session.hpp"
#include "core/collab_session.hpp"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>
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

double clockSeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

Json sampleRoot(size_t padding = 0) {
    Json root = Document::emptyRoot();
    root["meta"] = Json{{"beatsPerBar", 4}};
    root["decks"] = Json::object();
    root["decks"]["0"] = Json{{"name", "Main"}, {"layers", Json::array({Json{{"opacity", 1.0}}, Json{{"opacity", 0.5}}})}};
    for (size_t i = 0; i < padding; ++i) {
        Json values = Json::array();
        for (int k = 0; k < 1000; ++k) {
            values.push_back(0.123456789 * static_cast<double>(k + static_cast<int>(i)));
        }
        root["decks"][std::to_string(i + 1 < 16 ? i + 1 : 15)]["pad" + std::to_string(i)] = values;
    }
    return root;
}

struct Session {
    UserTable users;
    UserRecord ada;
    UserRecord bo;
    std::unique_ptr<Host> host;
    Net hostNet;
    int port = 0;

    explicit Session(size_t padding = 0, const HostConfig& config = HostConfig(), std::shared_ptr<nvj::tls::Context> tls = nullptr) {
        std::string error;
        const RandomSource random = seeded(3);
        users.add("Ada", Role::Editor, random, ada, error);
        users.add("Bo", Role::Viewer, random, bo, error);
        host = std::make_unique<Host>(config, users, seeded(8));
        host->start(sampleRoot(padding), error);
        CHECK(hostNet.listen(0, false, tls, error));
        port = hostNet.port();
    }

    void pumpHost() {
        const double now = clockSeconds();
        for (std::unique_ptr<Link>& link : hostNet.takeAccepted()) {
            host->addLink(std::move(link), now);
        }
        host->update(now);
    }
};

std::unique_ptr<Client> makeClient(const UserRecord& user, std::uint64_t seed) {
    ClientConfig config;
    config.userId = user.id;
    config.key = user.key;
    return std::make_unique<Client>(config, seeded(seed));
}

template <typename Check>
bool waitFor(Session& session, std::vector<Client*> clients, Check check, double seconds = 8.0) {
    const double end = clockSeconds() + seconds;
    while (clockSeconds() < end) {
        session.pumpHost();
        for (Client* client : clients) {
            client->update(clockSeconds());
        }
        if (check()) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return false;
}

Op setOp(const std::string& path, const Json& value) {
    Op op;
    op.path = path;
    op.value = value;
    return op;
}

void testListenAndHandshake() {
    Session session;
    CHECK(session.port > 0 && session.hostNet.listening());
    Net clientNet;
    auto client = makeClient(session.ada, 1);
    client->connect(clientNet.connect("127.0.0.1", session.port), clockSeconds());
    CHECK(waitFor(session, {client.get()}, [&]() { return client->online(); }));
    CHECK(client->project().root() == session.host->project().root());
    CHECK(client->role() == Role::Editor);

    CHECK(client->submit({setOp("decks/0/layers/1/opacity", 0.9)}, Policy::Force, clockSeconds()));
    SubmitReport report;
    bool got = false;
    CHECK(waitFor(session, {client.get()}, [&]() { got = got || client->takeReport(report); return got; }));
    CHECK(!report.outcomes.empty() && report.outcomes[0] == Outcome::Overwrote);
    CHECK(*session.host->project().find("decks/0/layers/1/opacity") == 0.9);
    CHECK(clientNet.stats().framesOut > 0 && session.hostNet.stats().framesIn > 0);
    CHECK(session.hostNet.stats().accepted == 1);
}

void testTwoClientsAndBroadcast() {
    Session session;
    Net netA;
    Net netB;
    auto ada = makeClient(session.ada, 1);
    auto bo = makeClient(session.bo, 2);
    ada->connect(netA.connect("127.0.0.1", session.port), clockSeconds());
    bo->connect(netB.connect("127.0.0.1", session.port), clockSeconds());
    CHECK(waitFor(session, {ada.get(), bo.get()}, [&]() { return ada->online() && bo->online(); }));
    CHECK(ada->submit({setOp("decks/0/name", "Changed")}, Policy::Force, clockSeconds()));
    CHECK(waitFor(session, {ada.get(), bo.get()}, [&]() { const Json* name = bo->project().find("decks/0/name"); return name != nullptr && *name == "Changed"; }));
    CHECK(session.host->onlineCount() == 2);
    CHECK(!bo->submit({setOp("decks/0/name", "Nope")}, Policy::Force, clockSeconds()));
}

void testLargeSnapshot() {
    Session session(12);
    CHECK(session.host->project().bytes() > 150000);
    Net clientNet;
    auto client = makeClient(session.ada, 4);
    client->connect(clientNet.connect("127.0.0.1", session.port), clockSeconds());
    CHECK(waitFor(session, {client.get()}, [&]() { return client->online(); }, 15.0));
    CHECK(client->project().root() == session.host->project().root());
    CHECK(session.hostNet.stats().bytesOut > 150000);
}

void testDisconnectAndResume() {
    Session session;
    auto client = makeClient(session.ada, 5);
    {
        Net clientNet;
        client->connect(clientNet.connect("127.0.0.1", session.port), clockSeconds());
        CHECK(waitFor(session, {client.get()}, [&]() { return client->online(); }));
        CHECK(client->submit({setOp("decks/0/name", "First")}, Policy::Force, clockSeconds()));
        SubmitReport report;
        bool got = false;
        CHECK(waitFor(session, {client.get()}, [&]() { got = got || client->takeReport(report); return got; }));
        clientNet.stop();
    }
    CHECK(waitFor(session, {client.get()}, [&]() { return !client->online() && session.host->onlineCount() == 0; }, 12.0));
    SubmitReport ignored;
    CHECK(session.host->submit({setOp("decks/0/name", "Second")}, Policy::Force, clockSeconds()));
    session.host->takeReport(ignored);
    Net again;
    client->connect(again.connect("127.0.0.1", session.port), clockSeconds());
    CHECK(waitFor(session, {client.get()}, [&]() { return client->online() && client->seq() == session.host->seq(); }));
    CHECK(client->project().root() == session.host->project().root());
    CHECK(!client->takeResynced());
}

void testHostStopFlushesKick() {
    Session session;
    Net clientNet;
    auto client = makeClient(session.ada, 6);
    client->connect(clientNet.connect("127.0.0.1", session.port), clockSeconds());
    CHECK(waitFor(session, {client.get()}, [&]() { return client->online(); }));
    session.host->kick(session.ada.id, clockSeconds());
    session.host->update(clockSeconds());
    session.hostNet.stop();
    CHECK(waitFor(session, {client.get()}, [&]() { return !client->online(); }, 10.0));
    bool kicked = false;
    for (const Event& event : client->takeEvents()) {
        kicked = kicked || event.kind == Event::Kind::Kicked;
    }
    CHECK(kicked || client->state() == Client::State::Lost);
}

void testConnectFailures() {
    Net net;
    auto link = net.connect("127.0.0.1", 1);
    const double end = clockSeconds() + 6.0;
    while (link->open() && clockSeconds() < end) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    CHECK(!link->open());
    CHECK(net.stats().connectFailures == 1);
    CHECK(!net.lastError().empty());
    auto bad = net.connect("not a host name!", 9);
    const double end2 = clockSeconds() + 6.0;
    while (bad->open() && clockSeconds() < end2) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    CHECK(!bad->open());
    CHECK(!bad->send("x"));
    std::string payload;
    CHECK(!bad->receive(payload));
}

std::string frameBytes(const std::string& payload) {
    std::string bytes;
    const std::uint32_t length = static_cast<std::uint32_t>(payload.size());
    bytes.push_back(static_cast<char>((length >> 24) & 0xff));
    bytes.push_back(static_cast<char>((length >> 16) & 0xff));
    bytes.push_back(static_cast<char>((length >> 8) & 0xff));
    bytes.push_back(static_cast<char>(length & 0xff));
    return bytes + payload;
}

void rawSend(nvj::TcpConnection& connection, const std::string& bytes) {
    size_t sent = 0;
    const double end = clockSeconds() + 2.0;
    while (sent < bytes.size() && clockSeconds() < end) {
        const int step = connection.send(bytes.data() + sent, static_cast<int>(std::min<size_t>(bytes.size() - sent, 4096)));
        if (step < 0) {
            return;
        }
        sent += static_cast<size_t>(step);
        if (step == 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
}

void testHostileBytes() {
    Session session;
    std::string error;
    {
        auto raw = nvj::tcpConnectLoopback(session.port, error);
        CHECK(raw != nullptr);
        rawSend(*raw, std::string("\xff\xff\xff\xff", 4) + "garbage");
        CHECK(waitFor(session, {}, [&]() { return session.hostNet.connections() == 0 && session.hostNet.stats().accepted == 1; }, 4.0));
        CHECK(session.hostNet.stats().dropped >= 1);
    }
    {
        auto raw = nvj::tcpConnectLoopback(session.port, error);
        rawSend(*raw, std::string("\x00\x00", 2));
        std::this_thread::sleep_for(std::chrono::milliseconds(60));
        session.pumpHost();
        CHECK(session.hostNet.connections() == 1);
        raw->close();
        CHECK(waitFor(session, {}, [&]() { return session.hostNet.connections() == 0; }, 4.0));
    }
    {
        auto raw = nvj::tcpConnectLoopback(session.port, error);
        std::string noise;
        for (int i = 0; i < 4000; ++i) {
            noise.push_back(static_cast<char>((i * 31 + 7) & 0xff));
        }
        rawSend(*raw, frameBytes(noise));
        rawSend(*raw, frameBytes(std::string()));
        rawSend(*raw, frameBytes("not a handshake"));
        CHECK(waitFor(session, {}, [&]() { return session.hostNet.connections() == 0; }, 6.0));
        CHECK(session.host->onlineCount() == 0);
    }
    Net clientNet;
    auto client = makeClient(session.ada, 8);
    client->connect(clientNet.connect("127.0.0.1", session.port), clockSeconds());
    CHECK(waitFor(session, {client.get()}, [&]() { return client->online(); }));
}

void testFragmentedHandshake() {
    Session session;
    Net clientNet;
    auto link = clientNet.connect("127.0.0.1", session.port);
    CHECK(link != nullptr);
    Channel channel(false);
    Json hello = message("hello");
    hello["v"] = 1;
    hello["minV"] = 1;
    hello["user"] = session.ada.id;
    hello["cn"] = "00112233445566778899aabbccddeeff";
    std::string error;
    auto raw = nvj::tcpConnectLoopback(session.port, error);
    CHECK(raw != nullptr);
    const std::string bytes = frameBytes(channel.sealPlain(jsonText(hello)));
    for (char c : bytes) {
        rawSend(*raw, std::string(1, c));
        std::this_thread::sleep_for(std::chrono::microseconds(300));
    }
    std::string received;
    CHECK(waitFor(session, {}, [&]() {
        char buffer[4096];
        const int got = raw->receive(buffer, sizeof(buffer));
        if (got > 0) {
            received.append(buffer, static_cast<size_t>(got));
        }
        return received.size() > 8;
    }, 4.0));
    CHECK(received.find("challenge") != std::string::npos);
}

void testNetLimits() {
    Net net;
    std::string error;
    CHECK(net.listen(0, false, error));
    CHECK(!net.listen(0, false, error));
    const int port = net.port();
    std::vector<std::unique_ptr<nvj::TcpConnection>> raws;
    for (size_t i = 0; i < kMaxConnections + 6; ++i) {
        raws.push_back(nvj::tcpConnectLoopback(port, error));
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    CHECK(net.connections() <= kMaxConnections);
    CHECK(net.stats().refused >= 1);
    net.stop();
    CHECK(!net.listening() && net.port() == 0);
    CHECK(net.listen(0, false, error));
    CHECK(net.listening());
    net.stop();
}

void testInboxLimit() {
    const std::string big(1 << 20, 'x');
    std::string error;
    {
        Net net;
        CHECK(net.listen(0, false, error));
        auto raw = nvj::tcpConnectLoopback(net.port(), error);
        CHECK(raw != nullptr);
        for (int i = 0; i < 4; ++i) {
            rawSend(*raw, frameBytes(big));
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        CHECK(net.connections() == 1);
        std::vector<std::unique_ptr<Link>> links = net.takeAccepted();
        CHECK(links.size() == 1);
        size_t frames = 0;
        std::string payload;
        for (int i = 0; i < 200 && frames < 4 && links.size() == 1; ++i) {
            while (links[0]->receive(payload)) {
                ++frames;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        CHECK(frames == 4);
    }
    {
        Net net;
        CHECK(net.listen(0, false, error));
        auto raw = nvj::tcpConnectLoopback(net.port(), error);
        CHECK(raw != nullptr);
        for (int i = 0; i < 12; ++i) {
            rawSend(*raw, frameBytes(big));
        }
        for (int i = 0; i < 500 && net.connections() != 0; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        CHECK(net.connections() == 0);
        CHECK(net.stats().dropped >= 1);
    }
}

void testOutboxLimit() {
    Net net;
    std::string error;
    CHECK(net.listen(0, false, error));
    auto raw = nvj::tcpConnectLoopback(net.port(), error);
    CHECK(raw != nullptr);
    std::vector<std::unique_ptr<Link>> links;
    for (int i = 0; i < 200 && links.empty(); ++i) {
        links = net.takeAccepted();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    CHECK(links.size() == 1);
    if (links.size() != 1) {
        return;
    }
    const std::string chunk(1 << 20, 'y');
    int queued = 0;
    bool refused = false;
    for (int i = 0; i < 160 && !refused; ++i) {
        if (links[0]->send(chunk)) {
            ++queued;
        } else {
            refused = true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    CHECK(refused);
    CHECK(queued >= 1 && queued < 160);
    CHECK(!links[0]->send("more"));
    CHECK(!links[0]->open());
}

}

void testTls() {
    CHECK(plainAllowed(false, 0x0a000001u));
    CHECK(plainAllowed(true, 0x7f000001u));
    CHECK(plainAllowed(true, 0x7f123456u));
    CHECK(!plainAllowed(true, 0x0a000001u));
    CHECK(!plainAllowed(true, 0xc0a80105u));
    CHECK(nvj::tls::looksLikeTlsHello("\x16\x03\x01", 3));
    CHECK(!nvj::tls::looksLikeTlsHello("\x00\x00\x01", 3));
    CHECK(nvj::tls::fingerprintHex("AB:cd") .empty());
    const std::string hex(64, 'a');
    CHECK(nvj::tls::fingerprintHex(nvj::tls::fingerprintText(hex)) == hex);
    CHECK(nvj::tls::fingerprintText(hex).size() == 95);
    CHECK(nvj::tls::fingerprintsEqual(hex, nvj::tls::fingerprintText(hex)));
    CHECK(!nvj::tls::fingerprintsEqual(hex, std::string(64, 'b')));
    std::string reason;
    if (!nvj::tls::available(&reason)) {
        std::printf("TLS part not run: %s\n", reason.c_str());
        return;
    }
    std::printf("TLS with %s\n", nvj::tls::libraryVersion().c_str());
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path dir = fs::temp_directory_path() / "nvj_collab_tls_test";
    fs::remove_all(dir, ec);
    std::string error;
    nvj::tls::Identity identity;
    CHECK(nvj::tls::ownIdentity(dir, "NyrexVJ test", identity, error));
    CHECK(identity.fingerprint.size() == 64 && identity.generated);
    CHECK(fs::is_regular_file(dir / "cert.pem") && fs::is_regular_file(dir / "key.pem"));
#ifndef _WIN32
    CHECK((fs::status(dir / "key.pem").permissions() & (fs::perms::group_all | fs::perms::others_all)) == fs::perms::none);
#endif
    nvj::tls::Identity again;
    CHECK(nvj::tls::ownIdentity(dir, "NyrexVJ test", again, error) && again.fingerprint == identity.fingerprint);
    nvj::tls::Identity broken;
    CHECK(!nvj::tls::loadIdentity(dir / "cert.pem", dir / "missing.pem", broken, error) && !error.empty());
    const std::shared_ptr<nvj::tls::Context> server = nvj::tls::serverContext(identity, error);
    CHECK(server != nullptr);
    if (!server) {
        return;
    }
    Session session(0, HostConfig(), server);
    CHECK(session.hostNet.tlsListening());

    Net pinnedNet;
    const std::shared_ptr<nvj::tls::Context> pinned = nvj::tls::clientContext(nvj::tls::fingerprintText(identity.fingerprint), error);
    CHECK(pinned != nullptr);
    auto client = makeClient(session.ada, 21);
    client->connect(pinnedNet.connect("127.0.0.1", session.port, pinned), clockSeconds());
    CHECK(waitFor(session, {client.get()}, [&]() { return client->online(); }));
    CHECK(client->project().root() == session.host->project().root());
    CHECK(client->submit({setOp("decks/0/layers/1/opacity", 0.25)}, Policy::Force, clockSeconds()));
    CHECK(waitFor(session, {client.get()}, [&]() { const Json* value = session.host->project().find("decks/0/layers/1/opacity"); return value != nullptr && *value == 0.25; }));
    const Security secure = pinnedNet.clientSecurity();
    CHECK(secure.tls && secure.established && !secure.failed);
    CHECK(nvj::tls::fingerprintsEqual(secure.fingerprint, identity.fingerprint));
    CHECK(secure.protocol == "TLSv1.3" || secure.protocol == "TLSv1.2");
    CHECK(!secure.cipher.empty());
    CHECK(session.hostNet.stats().tlsSessions >= 1);

    Net wrongNet;
    const std::shared_ptr<nvj::tls::Context> wrongPin = nvj::tls::clientContext(std::string(64, 'c'), error);
    auto wrong = makeClient(session.bo, 22);
    wrong->connect(wrongNet.connect("127.0.0.1", session.port, wrongPin), clockSeconds());
    CHECK(waitFor(session, {wrong.get()}, [&]() { return wrongNet.clientSecurity().failed; }, 6.0));
    CHECK(!wrong->online());
    CHECK(wrongNet.clientSecurity().error.find("does not match the invitation") != std::string::npos);

    Net trustNet;
    const std::shared_ptr<nvj::tls::Context> trusting = nvj::tls::clientContext(std::string(), error);
    CHECK(trusting != nullptr);
    auto trust = makeClient(session.bo, 23);
    trust->connect(trustNet.connect("127.0.0.1", session.port, trusting), clockSeconds());
    CHECK(waitFor(session, {trust.get()}, [&]() { return trustNet.clientSecurity().failed; }, 6.0));
    CHECK(!trust->online());
    CHECK(trustNet.clientSecurity().error.find("not trusted") != std::string::npos);

    Net plainNet;
    auto plain = makeClient(session.bo, 24);
    plain->connect(plainNet.connect("127.0.0.1", session.port), clockSeconds());
    CHECK(waitFor(session, {plain.get()}, [&]() { return plain->online(); }));
    CHECK(!plainNet.clientSecurity().tls);
    CHECK(session.hostNet.stats().plainLocal >= 1);
    CHECK(session.hostNet.stats().plainRefused == 0);

    Session plainHost;
    Net mismatchNet;
    auto mismatch = makeClient(plainHost.ada, 25);
    mismatch->connect(mismatchNet.connect("127.0.0.1", plainHost.port, pinned), clockSeconds());
    CHECK(waitFor(plainHost, {mismatch.get()}, [&]() { return mismatchNet.clientSecurity().failed || mismatch->state() == Client::State::Lost; }, 6.0));
    CHECK(!mismatch->online());
    fs::remove_all(dir, ec);
}

int main() {
    testListenAndHandshake();
    testTwoClientsAndBroadcast();
    testLargeSnapshot();
    testDisconnectAndResume();
    testHostStopFlushesKick();
    testConnectFailures();
    testHostileBytes();
    testFragmentedHandshake();
    testNetLimits();
    testInboxLimit();
    testOutboxLimit();
    testTls();
    return testing::finish();
}
