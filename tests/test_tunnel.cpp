#include "check.hpp"

#include "control/collab_net.hpp"
#include "control/tcp_socket.hpp"
#include "control/tunnel_logic.hpp"
#include "control/tunnel_setup.hpp"
#include "control/tunnel_system.hpp"
#include "control/ws_bridge.hpp"
#include "core/child_process.hpp"
#include "core/collab_session.hpp"
#include "core/plugin_worker_process.hpp"
#include "core/sha256.hpp"
#include "core/ws_codec.hpp"
#include "platform/platform.hpp"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace nvj;

double clockSeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void sleepMs(int ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

void setEnvironment(const char* name, const std::string& value) {
#ifdef _WIN32
    _putenv_s(name, value.c_str());
#else
    if (value.empty()) {
        unsetenv(name);
    } else {
        setenv(name, value.c_str(), 1);
    }
#endif
}

std::string environmentValue(const char* name) {
    const char* value = std::getenv(name);
    return value != nullptr ? value : "";
}

struct Relay {
    std::unique_ptr<TcpConnection> local;
    std::unique_ptr<TcpConnection> remote;
    ws::FrameParser parser{1u << 20, false};
    std::string head;
    std::string toLocal;
    std::string toRemote;
    bool upgraded = false;
    bool dead = false;
};

bool flushTo(TcpConnection& connection, std::string& data) {
    while (!data.empty()) {
        const int sent = connection.send(data.data(), static_cast<int>(std::min<size_t>(data.size(), 32768)));
        if (sent < 0) {
            return false;
        }
        if (sent == 0) {
            return true;
        }
        data.erase(0, static_cast<size_t>(sent));
    }
    return true;
}

void runFakeAccess(int localPort, int bridgePort, std::atomic<bool>& stop) {
    TcpListener listener;
    std::string error;
    if (!listener.open(localPort, false, error)) {
        return;
    }
    std::vector<std::unique_ptr<Relay>> relays;
    const unsigned char mask[4] = {0x12, 0x34, 0x56, 0x78};
    while (!stop.load()) {
        std::vector<TcpPollEntry> entries;
        TcpPollEntry first;
        first.listener = &listener;
        entries.push_back(first);
        for (const std::unique_ptr<Relay>& relay : relays) {
            TcpPollEntry a;
            a.connection = relay->local.get();
            a.wantWrite = !relay->toLocal.empty();
            entries.push_back(a);
            TcpPollEntry b;
            b.connection = relay->remote.get();
            b.wantWrite = !relay->toRemote.empty();
            entries.push_back(b);
        }
        tcpPoll(entries, 20);
        const size_t existing = relays.size();
        if (entries[0].readable) {
            while (std::unique_ptr<TcpConnection> local = listener.accept()) {
                std::unique_ptr<Relay> relay = std::make_unique<Relay>();
                relay->local = std::move(local);
                relay->remote = tcpConnectLoopback(bridgePort, error);
                if (!relay->remote) {
                    continue;
                }
                relay->toRemote = "GET / HTTP/1.1\r\nHost: fake.trycloudflare.com\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n\r\n";
                relays.push_back(std::move(relay));
            }
        }
        for (size_t i = 0; i < existing; ++i) {
            Relay& relay = *relays[i];
            char buffer[16384];
            if (entries[1 + i * 2].readable && relay.upgraded) {
                const int got = relay.local->receive(buffer, sizeof(buffer));
                if (got < 0) {
                    relay.dead = true;
                } else if (got > 0) {
                    relay.toRemote += ws::maskFrame(ws::Opcode::Binary, std::string(buffer, static_cast<size_t>(got)), mask);
                }
            }
            if (entries[2 + i * 2].readable) {
                const int got = relay.remote->receive(buffer, sizeof(buffer));
                if (got < 0) {
                    relay.dead = true;
                } else if (got > 0) {
                    if (!relay.upgraded) {
                        relay.head.append(buffer, static_cast<size_t>(got));
                        const size_t end = relay.head.find("\r\n\r\n");
                        if (end != std::string::npos) {
                            if (relay.head.compare(0, 12, "HTTP/1.1 101") != 0) {
                                relay.dead = true;
                            } else {
                                relay.upgraded = true;
                                const std::string rest = relay.head.substr(end + 4);
                                if (!rest.empty()) {
                                    relay.parser.feed(rest.data(), rest.size());
                                }
                            }
                        }
                    } else {
                        relay.parser.feed(buffer, static_cast<size_t>(got));
                    }
                    ws::Message message;
                    while (relay.parser.next(message)) {
                        if (message.opcode == ws::Opcode::Binary) {
                            relay.toLocal += message.payload;
                        } else if (message.opcode == ws::Opcode::Close) {
                            relay.dead = true;
                        }
                    }
                }
            }
        }
        for (std::unique_ptr<Relay>& relay : relays) {
            if (!relay->dead && (!flushTo(*relay->local, relay->toLocal) || !flushTo(*relay->remote, relay->toRemote))) {
                relay->dead = true;
            }
        }
        relays.erase(std::remove_if(relays.begin(), relays.end(), [](const std::unique_ptr<Relay>& relay) { return relay->dead; }), relays.end());
    }
}

int fakeCloudflared(int argc, char** argv) {
    const std::string mode = environmentValue("NVJ_FAKE_MODE");
    const std::string command = argc > 1 ? argv[1] : "";
    if (mode == "exit3") {
        std::fprintf(stderr, "ERR something failed in the fake program\n");
        return 3;
    }
    if (command == "tunnel") {
        std::fprintf(stderr, "2026-12-05T20:00:00Z INF Thank you for trying Cloudflare Tunnel.\n");
        std::fprintf(stderr, "2026-12-05T20:00:01Z INF Requesting new quick Tunnel on trycloudflare.com...\n");
        std::fflush(stderr);
        if (mode != "silent") {
            std::fprintf(stderr, "2026-12-05T20:00:02Z INF |  https://fake-words-here-now.trycloudflare.com                                       |\n");
            std::fflush(stderr);
        }
        sleepMs(600000);
        return 0;
    }
    if (command == "access") {
        std::string hostname;
        int port = 0;
        for (int i = 2; i + 1 < argc; ++i) {
            const std::string name = argv[i];
            if (name == "--hostname") {
                hostname = argv[i + 1];
            } else if (name == "--url") {
                const std::string value = argv[i + 1];
                port = std::atoi(value.substr(value.find(':') + 1).c_str());
            }
        }
        std::fprintf(stderr, "INF Start Websocket listener host=127.0.0.1:%d for %s\n", port, hostname.c_str());
        std::fflush(stderr);
        std::atomic<bool> stop{false};
        runFakeAccess(port, std::atoi(environmentValue("NVJ_FAKE_BRIDGE_PORT").c_str()), stop);
        return 0;
    }
    return 2;
}

void testHostNames() {
    CHECK(tunnel::validHost("some-words-here.trycloudflare.com"));
    CHECK(tunnel::validHost("a.trycloudflare.com"));
    CHECK(tunnel::validHost("one.two-three.trycloudflare.com"));
    CHECK(!tunnel::validHost("trycloudflare.com"));
    CHECK(!tunnel::validHost(".trycloudflare.com"));
    CHECK(!tunnel::validHost("api.trycloudflare.com"));
    CHECK(!tunnel::validHost("www.trycloudflare.com"));
    CHECK(!tunnel::validHost("evil.example.com"));
    CHECK(!tunnel::validHost("x.trycloudflare.com.evil.com"));
    CHECK(!tunnel::validHost("-x.trycloudflare.com"));
    CHECK(!tunnel::validHost("x-.trycloudflare.com"));
    CHECK(!tunnel::validHost("x..y.trycloudflare.com"));
    CHECK(!tunnel::validHost("x y.trycloudflare.com"));
    CHECK(!tunnel::validHost("x;rm.trycloudflare.com"));
    CHECK(!tunnel::validHost("UPPER.trycloudflare.com"));
    CHECK(!tunnel::validHost(std::string(70, 'a') + ".trycloudflare.com"));
    CHECK(!tunnel::validHost(""));

    std::string host;
    CHECK(tunnel::normalizeHost("https://Some-Words.trycloudflare.com/", host) && host == "some-words.trycloudflare.com");
    CHECK(tunnel::normalizeHost("  some-words.trycloudflare.com  ", host) && host == "some-words.trycloudflare.com");
    CHECK(tunnel::normalizeHost("https://some-words.trycloudflare.com", host) && host == "some-words.trycloudflare.com");
    CHECK(!tunnel::normalizeHost("https://some-words.trycloudflare.com/path", host));
    CHECK(!tunnel::normalizeHost("https://user@some-words.trycloudflare.com", host));
    CHECK(!tunnel::normalizeHost("https://some-words.trycloudflare.com:8443", host));
    CHECK(!tunnel::normalizeHost("http://some-words.trycloudflare.com", host));
    CHECK(!tunnel::normalizeHost("https://example.com", host));
    CHECK(!tunnel::normalizeHost("", host));
    CHECK(!tunnel::normalizeHost("127.0.0.1", host));
}

void testOutputParsing() {
    std::string url;
    CHECK(tunnel::parseQuickTunnelUrl("2026-12-05T20:00:02Z INF |  https://fake-words-here-now.trycloudflare.com                     |", url) && url == "https://fake-words-here-now.trycloudflare.com");
    CHECK(tunnel::parseQuickTunnelUrl("Visit it at (it may take some time to be reachable): https://abc-def.trycloudflare.com", url) && url == "https://abc-def.trycloudflare.com");
    CHECK(tunnel::parseQuickTunnelUrl("see https://abc-def.trycloudflare.com.", url) && url == "https://abc-def.trycloudflare.com");
    CHECK(!tunnel::parseQuickTunnelUrl("failed to request quick Tunnel: Post \"https://api.trycloudflare.com/tunnel\": EOF", url));
    CHECK(!tunnel::parseQuickTunnelUrl("INF Requesting new quick Tunnel on trycloudflare.com...", url));
    CHECK(!tunnel::parseQuickTunnelUrl("https://example.com/x", url));
    CHECK(!tunnel::parseQuickTunnelUrl("http://abc-def.trycloudflare.com", url));
    CHECK(!tunnel::parseQuickTunnelUrl("", url));
    CHECK(tunnel::parseQuickTunnelUrl("https://example.com https://ok-one.trycloudflare.com", url) && url == "https://ok-one.trycloudflare.com");

    const std::vector<std::string> host = tunnel::hostArguments(4711);
    CHECK(host.size() == 4 && host[0] == "tunnel" && host[1] == "--no-autoupdate" && host[2] == "--url" && host[3] == "http://127.0.0.1:4711");
    const std::vector<std::string> guest = tunnel::guestArguments("abc.trycloudflare.com", 23456);
    CHECK(guest.size() == 6 && guest[0] == "access" && guest[1] == "tcp" && guest[3] == "abc.trycloudflare.com" && guest[5] == "127.0.0.1:23456");

    CHECK(tunnel::describeExit("a\nlast line here\n", "ended with exit code 3") == "ended with exit code 3: last line here");
    CHECK(tunnel::describeExit("", "ended with exit code 3") == "ended with exit code 3");
    CHECK(tunnel::describeExit(std::string(500, 'x'), "e").size() < 220);
}

void testPackages() {
    tunnel::Package package;
    std::string reason;
    CHECK(tunnel::choosePackage("windows-amd64", package, reason));
    CHECK(package.assetName == "cloudflared-windows-amd64.exe" && package.sha256.size() == 64);
    CHECK(package.url == std::string("https://github.com/cloudflare/cloudflared/releases/download/") + tunnel::kPackVersion + "/cloudflared-windows-amd64.exe");
    CHECK(tunnel::trustedUrl(package.url));
    CHECK(tunnel::choosePackage("linux-amd64", package, reason));
    CHECK(package.assetName == "cloudflared-linux-amd64" && package.sha256.size() == 64);
    CHECK(tunnel::trustedUrl(package.url));
    CHECK(!tunnel::choosePackage("macos-arm64", package, reason) && !reason.empty());
    CHECK(!tunnel::choosePackage("", package, reason));

    const std::string base = "https://github.com/cloudflare/cloudflared/releases/download/2026.10.7/";
    CHECK(tunnel::trustedUrl(base + "cloudflared-linux-amd64"));
    CHECK(!tunnel::trustedUrl(base));
    CHECK(!tunnel::trustedUrl(base + "a/b"));
    CHECK(!tunnel::trustedUrl(base + "a?x=1"));
    CHECK(!tunnel::trustedUrl(base + "a%2e%2e"));
    CHECK(!tunnel::trustedUrl("http://github.com/cloudflare/cloudflared/releases/download/2026.10.7/a"));
    CHECK(!tunnel::trustedUrl("https://github.com/other/cloudflared/releases/download/2026.10.7/a"));
    CHECK(!tunnel::trustedUrl("https://github.com/cloudflare/cloudflared/releases/download/../a"));
    CHECK(!tunnel::trustedUrl("https://evil.example/https://github.com/cloudflare/cloudflared/releases/download/2026.10.7/a"));
}

std::filesystem::path scratchFolder(const std::string& name) {
    std::filesystem::path folder = std::filesystem::temp_directory_path() / ("nvj-tunnel-test-" + name + "-" + std::to_string(platform::currentProcessId()));
    std::error_code ec;
    std::filesystem::remove_all(folder, ec);
    std::filesystem::create_directories(folder, ec);
    return folder;
}

void testLocate() {
    const std::string before = environmentValue("NYREXVJ_CLOUDFLARED");
    const std::filesystem::path folder = scratchFolder("locate");
    const std::filesystem::path file = folder / "cloudflared-test";
    {
        std::ofstream out(file, std::ios::binary);
        out << "x";
    }
    setEnvironment("NYREXVJ_CLOUDFLARED", file.string());
    std::string source;
    CHECK(tunnel::locate(source) == file && !source.empty());
    setEnvironment("NYREXVJ_CLOUDFLARED", (folder / "missing").string());
    CHECK(tunnel::locate(source).empty());
    setEnvironment("NYREXVJ_CLOUDFLARED", before);
    std::error_code ec;
    std::filesystem::remove_all(folder, ec);
}

struct FakeFetch {
    std::string content;
    bool succeed = true;
    bool cancelOnProgress = false;
    int calls = 0;
    std::string lastUrl;
    unsigned long long lastMax = 0;

    tunnel::Fetcher fetcher() {
        return [this](const std::string& url, const std::string& destination, unsigned long long maxBytes, const platform::DownloadProgressFn& progress, platform::DownloadResult& result) {
            ++calls;
            lastUrl = url;
            lastMax = maxBytes;
            if (!succeed) {
                result.error = "no connection";
                return false;
            }
            std::ofstream out(destination, std::ios::binary);
            out.write(content.data(), static_cast<std::streamsize>(content.size()));
            out.close();
            if (!progress(content.size() / 2, content.size())) {
                result.cancelled = true;
                return false;
            }
            result.bytes = content.size();
            return true;
        };
    }
};

tunnel::Package packageFor(const std::string& content) {
    tunnel::Package package;
    package.version = "test";
    package.platform = "linux-amd64";
    package.assetName = "cloudflared-linux-amd64";
    package.url = "https://github.com/cloudflare/cloudflared/releases/download/test/cloudflared-linux-amd64";
    package.sha256 = sha256Hex(content);
    return package;
}

void testSetup() {
    const std::filesystem::path folder = scratchFolder("setup");
    const std::filesystem::path target = folder / "tunnel" / "cloudflared";
    const std::string content(2 * 1024 * 1024, 'a');

    {
        FakeFetch fetch;
        fetch.content = content;
        tunnel::Setup setup(fetch.fetcher(), packageFor(content), target);
        CHECK(setup.state().stage == tunnel::SetupStage::Idle);
        CHECK(setup.start());
        CHECK(setup.waitUntilFinished(10000));
        CHECK(setup.state().stage == tunnel::SetupStage::Done);
        CHECK(std::filesystem::is_regular_file(target));
        CHECK(std::filesystem::file_size(target) == content.size());
        CHECK(!std::filesystem::exists(std::filesystem::path(target).concat(".part")));
        CHECK(fetch.calls == 1 && fetch.lastUrl.find("cloudflared-linux-amd64") != std::string::npos && fetch.lastMax == tunnel::kMaxPackBytes);
        CHECK(setup.state().total == content.size());
#ifndef _WIN32
        CHECK((std::filesystem::status(target).permissions() & std::filesystem::perms::owner_exec) != std::filesystem::perms::none);
#endif
    }
    std::error_code ec;
    std::filesystem::remove(target, ec);
    {
        FakeFetch fetch;
        fetch.content = content + "b";
        tunnel::Setup setup(fetch.fetcher(), packageFor(content), target);
        CHECK(setup.start());
        CHECK(setup.waitUntilFinished(10000));
        CHECK(setup.state().stage == tunnel::SetupStage::Failed);
        CHECK(!std::filesystem::exists(target));
        CHECK(!std::filesystem::exists(std::filesystem::path(target).concat(".part")));
    }
    {
        const std::string tiny(1000, 'a');
        FakeFetch fetch;
        fetch.content = tiny;
        tunnel::Setup setup(fetch.fetcher(), packageFor(tiny), target);
        CHECK(setup.start());
        CHECK(setup.waitUntilFinished(10000));
        CHECK(setup.state().stage == tunnel::SetupStage::Failed && !std::filesystem::exists(target));
    }
    {
        FakeFetch fetch;
        fetch.succeed = false;
        tunnel::Setup setup(fetch.fetcher(), packageFor(content), target);
        CHECK(setup.start());
        CHECK(setup.waitUntilFinished(10000));
        CHECK(setup.state().stage == tunnel::SetupStage::Failed && setup.state().detail == "no connection");
    }
    {
        FakeFetch fetch;
        fetch.content = content;
        tunnel::Package package = packageFor(content);
        package.url = "https://evil.example/cloudflared";
        tunnel::Setup setup(fetch.fetcher(), package, target);
        CHECK(setup.start());
        CHECK(setup.waitUntilFinished(10000));
        CHECK(setup.state().stage == tunnel::SetupStage::Failed && fetch.calls == 0);
    }
    {
        FakeFetch fetch;
        fetch.content = content;
        tunnel::Setup setup(fetch.fetcher(), packageFor(content), target);
        CHECK(setup.start());
        setup.cancel();
        CHECK(setup.waitUntilFinished(10000));
        const tunnel::SetupStage stage = setup.state().stage;
        CHECK(stage == tunnel::SetupStage::Cancelled || stage == tunnel::SetupStage::Done);
        CHECK(!setup.running());
    }
    std::filesystem::remove_all(folder, ec);
}

struct Probe {
    std::unique_ptr<TcpConnection> connection;
    std::string buffer;
    ws::FrameParser parser{1u << 20, false};
    bool closed = false;

    bool open(int port) {
        std::string error;
        connection = tcpConnectLoopback(port, error);
        return connection != nullptr;
    }

    void send(const std::string& data) {
        size_t done = 0;
        const double end = clockSeconds() + 5.0;
        while (done < data.size() && clockSeconds() < end) {
            const int sent = connection->send(data.data() + done, static_cast<int>(std::min<size_t>(data.size() - done, 32768)));
            if (sent < 0) {
                closed = true;
                return;
            }
            if (sent == 0) {
                sleepMs(1);
            }
            done += static_cast<size_t>(sent);
        }
    }

    void pump(int ms) {
        std::vector<TcpPollEntry> entries(1);
        entries[0].connection = connection.get();
        tcpPoll(entries, ms);
        if (entries[0].readable) {
            char chunk[16384];
            const int got = connection->receive(chunk, sizeof(chunk));
            if (got < 0) {
                closed = true;
            } else if (got > 0) {
                buffer.append(chunk, static_cast<size_t>(got));
            }
        } else if (entries[0].broken) {
            closed = true;
        }
    }

    bool waitFor(const std::string& text, double seconds = 5.0) {
        const double end = clockSeconds() + seconds;
        while (clockSeconds() < end) {
            if (buffer.find(text) != std::string::npos) {
                return true;
            }
            if (closed) {
                return false;
            }
            pump(20);
        }
        return buffer.find(text) != std::string::npos;
    }

    bool waitClosed(double seconds = 5.0) {
        const double end = clockSeconds() + seconds;
        while (clockSeconds() < end && !closed) {
            pump(20);
        }
        return closed;
    }

    bool upgrade(const std::string& key = "dGhlIHNhbXBsZSBub25jZQ==") {
        send("GET /anything HTTP/1.1\r\nHost: x.trycloudflare.com\r\nUpgrade: websocket\r\nConnection: keep-alive, Upgrade\r\nSec-WebSocket-Key: " + key + "\r\nSec-WebSocket-Version: 13\r\n\r\n");
        if (!waitFor("\r\n\r\n")) {
            return false;
        }
        const size_t end = buffer.find("\r\n\r\n");
        const std::string head = buffer.substr(0, end);
        buffer.erase(0, end + 4);
        if (head.compare(0, 12, "HTTP/1.1 101") != 0 || head.find("s3pPLMBiTxaQ9kYGzzhZRbK+xOo=") == std::string::npos) {
            return false;
        }
        if (!buffer.empty()) {
            parser.feed(buffer.data(), buffer.size());
            buffer.clear();
        }
        return true;
    }

    void sendBinary(const std::string& payload) {
        const unsigned char mask[4] = {1, 2, 3, 4};
        send(ws::maskFrame(ws::Opcode::Binary, payload, mask));
    }

    bool nextMessage(ws::Message& message, double seconds = 5.0) {
        const double end = clockSeconds() + seconds;
        while (clockSeconds() < end) {
            if (parser.next(message)) {
                return true;
            }
            if (closed) {
                return false;
            }
            std::vector<TcpPollEntry> entries(1);
            entries[0].connection = connection.get();
            tcpPoll(entries, 20);
            if (entries[0].readable) {
                char chunk[16384];
                const int got = connection->receive(chunk, sizeof(chunk));
                if (got < 0) {
                    closed = true;
                } else if (got > 0) {
                    parser.feed(chunk, static_cast<size_t>(got));
                }
            }
        }
        return parser.next(message);
    }
};

struct EchoServer {
    TcpListener listener;
    std::thread thread;
    std::atomic<bool> stop{false};
    std::atomic<int> accepted{0};
    std::mutex mutex;
    std::string received;
    std::atomic<bool> closeNext{false};

    bool start() {
        std::string error;
        if (!listener.open(0, false, error)) {
            return false;
        }
        thread = std::thread([this]() {
            std::vector<std::unique_ptr<TcpConnection>> connections;
            while (!stop.load()) {
                std::vector<TcpPollEntry> entries(1 + connections.size());
                entries[0].listener = &listener;
                for (size_t i = 0; i < connections.size(); ++i) {
                    entries[1 + i].connection = connections[i].get();
                }
                tcpPoll(entries, 20);
                if (entries[0].readable) {
                    while (std::unique_ptr<TcpConnection> connection = listener.accept()) {
                        ++accepted;
                        connections.push_back(std::move(connection));
                    }
                }
                std::vector<size_t> drop;
                for (size_t i = 0; i < connections.size() && 1 + i < entries.size(); ++i) {
                    if (closeNext.load()) {
                        drop.push_back(i);
                        continue;
                    }
                    if (entries[1 + i].readable) {
                        char buffer[16384];
                        const int got = connections[i]->receive(buffer, sizeof(buffer));
                        if (got < 0) {
                            drop.push_back(i);
                        } else if (got > 0) {
                            {
                                std::lock_guard<std::mutex> lock(mutex);
                                received.append(buffer, static_cast<size_t>(got));
                            }
                            std::string data(buffer, static_cast<size_t>(got));
                            while (!data.empty()) {
                                const int sent = connections[i]->send(data.data(), static_cast<int>(data.size()));
                                if (sent < 0) {
                                    break;
                                }
                                data.erase(0, static_cast<size_t>(sent));
                                if (sent == 0) {
                                    sleepMs(1);
                                }
                            }
                        }
                    }
                }
                for (size_t k = drop.size(); k > 0; --k) {
                    connections.erase(connections.begin() + static_cast<long>(drop[k - 1]));
                }
                if (closeNext.load()) {
                    closeNext = false;
                }
            }
        });
        return true;
    }

    int port() const { return listener.port(); }

    std::string seen() {
        std::lock_guard<std::mutex> lock(mutex);
        return received;
    }

    ~EchoServer() {
        stop = true;
        if (thread.joinable()) {
            thread.join();
        }
    }
};

void testBridgeHttp() {
    EchoServer echo;
    CHECK(echo.start());
    tunnel::WsBridge bridge;
    std::string error;
    CHECK(!bridge.start(0, 0, error) && !error.empty());
    CHECK(bridge.start(0, echo.port(), error));
    CHECK(bridge.running() && bridge.port() > 0 && bridge.targetPort() == echo.port());

    Probe page;
    CHECK(page.open(bridge.port()));
    page.send("GET / HTTP/1.1\r\nHost: x.trycloudflare.com\r\n\r\n");
    CHECK(page.waitFor("NyrexVJ collaboration"));
    CHECK(page.buffer.compare(0, 15, "HTTP/1.1 200 OK") == 0);
    CHECK(page.waitClosed());

    Probe post;
    CHECK(post.open(bridge.port()));
    post.send("POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 0\r\n\r\n");
    CHECK(post.waitFor("405"));

    Probe badKey;
    CHECK(badKey.open(bridge.port()));
    badKey.send("GET / HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: not-a-key\r\nSec-WebSocket-Version: 13\r\n\r\n");
    CHECK(badKey.waitFor("400"));

    Probe badVersion;
    CHECK(badVersion.open(bridge.port()));
    badVersion.send("GET / HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 8\r\n\r\n");
    CHECK(badVersion.waitFor("400"));

    Probe garbage;
    CHECK(garbage.open(bridge.port()));
    garbage.send(std::string("\x16\x03\x01\x02\x00\x01\x00\x01\xfc\x03\x03", 11) + std::string(200, 'A') + "\r\n\r\n");
    CHECK(garbage.waitFor("HTTP/1.1 4") || garbage.waitClosed());

    sleepMs(100);
    const tunnel::BridgeStats stats = bridge.stats();
    CHECK(stats.pages == 1 && stats.refused >= 3 && stats.relayed == 0);
    CHECK(echo.accepted.load() == 0);

    bridge.stop();
    CHECK(!bridge.running() && bridge.port() == 0);
    Probe after;
    CHECK(!after.open(stats.accepted > 0 ? 1 : 1));
}

void testBridgeRelay() {
    EchoServer echo;
    CHECK(echo.start());
    tunnel::WsBridge bridge;
    std::string error;
    CHECK(bridge.start(0, echo.port(), error));

    Probe one;
    CHECK(one.open(bridge.port()));
    CHECK(one.upgrade());
    one.sendBinary("hello host");
    ws::Message message;
    std::string got;
    while (got.size() < 10 && one.nextMessage(message)) {
        CHECK(message.opcode == ws::Opcode::Binary);
        got += message.payload;
    }
    CHECK(got == "hello host");
    CHECK(echo.seen() == "hello host");

    std::string big;
    for (int i = 0; i < 100000; ++i) {
        big.push_back(static_cast<char>('a' + i % 26));
    }
    one.sendBinary(big.substr(0, 60000));
    one.sendBinary(big.substr(60000));
    got.clear();
    while (got.size() < big.size() && one.nextMessage(message)) {
        got += message.payload;
    }
    CHECK(got == big);

    const unsigned char mask[4] = {9, 8, 7, 6};
    one.send(ws::maskFrame(ws::Opcode::Ping, "are you there", mask));
    CHECK(one.nextMessage(message) && message.opcode == ws::Opcode::Pong && message.payload == "are you there");

    Probe two;
    CHECK(two.open(bridge.port()));
    CHECK(two.upgrade());
    two.sendBinary("second");
    got.clear();
    while (got.size() < 6 && two.nextMessage(message)) {
        got += message.payload;
    }
    CHECK(got == "second");
    CHECK(bridge.stats().active == 2 && bridge.stats().relayed == 2);
    CHECK(bridge.stats().bytesToHost >= 100000 && bridge.stats().bytesFromHost >= 100000);

    one.send(ws::maskFrame(ws::Opcode::Close, ws::encodeClose(ws::kCloseNormal, "").substr(2), mask));
    bool sawClose = false;
    while (one.nextMessage(message, 3.0)) {
        if (message.opcode == ws::Opcode::Close) {
            sawClose = true;
            break;
        }
    }
    CHECK(sawClose);
    CHECK(one.waitClosed());
    sleepMs(200);
    CHECK(bridge.stats().active == 1);

    echo.closeNext = true;
    two.sendBinary("trigger");
    bool hostClosed = false;
    while (two.nextMessage(message, 3.0)) {
        if (message.opcode == ws::Opcode::Close) {
            hostClosed = true;
            break;
        }
    }
    CHECK(hostClosed);
    bridge.stop();
}

void testBridgeProtocolErrors() {
    EchoServer echo;
    CHECK(echo.start());
    tunnel::WsBridge bridge;
    std::string error;
    CHECK(bridge.start(0, echo.port(), error));
    ws::Message message;
    const unsigned char mask[4] = {5, 5, 5, 5};

    Probe text;
    CHECK(text.open(bridge.port()) && text.upgrade());
    text.send(ws::maskFrame(ws::Opcode::Text, "text is not allowed", mask));
    CHECK(text.nextMessage(message) && message.opcode == ws::Opcode::Close);
    std::uint16_t code = 0;
    std::string reason;
    CHECK(ws::decodeClose(message.payload, code, reason) && code == ws::kCloseUnsupported);

    Probe unmasked;
    CHECK(unmasked.open(bridge.port()) && unmasked.upgrade());
    unmasked.send(ws::encodeFrame(ws::Opcode::Binary, "no mask"));
    CHECK(unmasked.nextMessage(message) && message.opcode == ws::Opcode::Close);
    CHECK(ws::decodeClose(message.payload, code, reason) && code == ws::kCloseProtocol);

    Probe huge;
    CHECK(huge.open(bridge.port()) && huge.upgrade());
    huge.send(ws::maskFrame(ws::Opcode::Binary, std::string(tunnel::kBridgeMaxMessageBytes + 10, 'z'), mask));
    CHECK(huge.nextMessage(message) && message.opcode == ws::Opcode::Close);
    CHECK(ws::decodeClose(message.payload, code, reason) && code == ws::kCloseTooBig);
    CHECK(echo.seen().find("zzzz") == std::string::npos);

    bridge.stop();
}

void testBridgeLimitsAndClosedHost() {
    EchoServer echo;
    CHECK(echo.start());
    tunnel::WsBridge bridge;
    std::string error;
    CHECK(bridge.start(0, echo.port(), error));
    std::vector<std::unique_ptr<Probe>> probes;
    for (size_t i = 0; i < tunnel::kBridgeMaxConnections; ++i) {
        std::unique_ptr<Probe> probe = std::make_unique<Probe>();
        CHECK(probe->open(bridge.port()) && probe->upgrade());
        probes.push_back(std::move(probe));
    }
    Probe extra;
    CHECK(extra.open(bridge.port()));
    extra.send("GET / HTTP/1.1\r\nHost: x\r\n\r\n");
    CHECK(extra.waitFor("503"));
    CHECK(extra.waitFor("All places are taken."));
    CHECK(extra.waitClosed());
    std::vector<std::unique_ptr<Probe>> turnedAway;
    for (int i = 0; i < 3; ++i) {
        std::unique_ptr<Probe> probe = std::make_unique<Probe>();
        CHECK(probe->open(bridge.port()));
        probe->send("GET / HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n\r\n" + std::string(4096, 'x'));
        turnedAway.push_back(std::move(probe));
    }
    for (std::unique_ptr<Probe>& probe : turnedAway) {
        CHECK(probe->waitFor("503"));
        CHECK(probe->waitClosed());
    }
    CHECK(bridge.stats().active == tunnel::kBridgeMaxConnections);
    probes.clear();
    sleepMs(300);
    CHECK(bridge.stats().active == 0);
    bridge.stop();

    EchoServer gone;
    CHECK(gone.start());
    const int closedPort = gone.port();
    gone.stop = true;
    gone.thread.join();
    gone.listener.close();
    tunnel::WsBridge orphan;
    CHECK(orphan.start(0, closedPort, error));
    Probe refused;
    CHECK(refused.open(orphan.port()));
    refused.send("GET / HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n\r\n");
    CHECK(refused.waitFor("503"));
    orphan.stop();
}

void testBridgeLocalOnly() {
    EchoServer echo;
    CHECK(echo.start());
    tunnel::WsBridge bridge;
    std::string error;
    CHECK(bridge.start(0, echo.port(), error));
    tunnel::WsBridge clash;
    CHECK(!clash.start(bridge.port(), echo.port(), error) && !error.empty());
    CHECK(bridge.start(0, echo.port(), error));
    bridge.stop();
    bridge.stop();
}

void testChildProcess() {
    const std::filesystem::path self = worker::currentExecutablePath();
    CHECK(!self.empty());
    std::string error;
    CHECK(startChildProcess(std::filesystem::path("/no/such/program"), {}, error) == nullptr && !error.empty());

    setEnvironment("NVJ_FAKE_MODE", "exit3");
    std::unique_ptr<ChildProcess> quick = startChildProcess(self, {"tunnel"}, error);
    CHECK(quick != nullptr);
    if (quick) {
        std::string output;
        char buffer[512];
        long got;
        while ((got = quick->read(buffer, sizeof(buffer))) > 0) {
            output.append(buffer, static_cast<size_t>(got));
        }
        std::string text;
        CHECK(quick->waitExit(5.0, text) && text == "ended with exit code 3");
        CHECK(output.find("something failed in the fake program") != std::string::npos);
    }
    setEnvironment("NVJ_FAKE_MODE", "");

    std::unique_ptr<ChildProcess> slow = startChildProcess(self, {"tunnel", "--url", "with space \"and quote\""}, error);
    CHECK(slow != nullptr);
    if (slow) {
        const unsigned long pid = slow->pid();
        CHECK(pid != 0 && platform::processAlive(pid));
        std::string output;
        char buffer[512];
        while (output.find("https://fake-words-here-now.trycloudflare.com") == std::string::npos) {
            const long got = slow->read(buffer, sizeof(buffer));
            if (got <= 0) {
                break;
            }
            output.append(buffer, static_cast<size_t>(got));
        }
        CHECK(output.find("https://fake-words-here-now.trycloudflare.com") != std::string::npos);
        std::string text;
        CHECK(!slow->waitExit(0.05, text));
        const double start = clockSeconds();
        slow->terminate();
        CHECK(slow->waitExit(5.0, text));
        CHECK(clockSeconds() - start < 4.0);
        CHECK(slow->read(buffer, sizeof(buffer)) <= 0);
    }
}

collab::RandomSource seeded(std::uint64_t seed) {
    auto state = std::make_shared<std::uint64_t>(seed * 2862933555777941757ull + 3037000493ull);
    return [state](unsigned char* out, size_t size) {
        for (size_t i = 0; i < size; ++i) {
            *state = *state * 6364136223846793005ull + 1442695040888963407ull;
            out[i] = static_cast<unsigned char>((*state >> 33) & 0xff);
        }
        return true;
    };
}

void testSystemErrors() {
    const std::string before = environmentValue("NYREXVJ_CLOUDFLARED");
    setEnvironment("NYREXVJ_CLOUDFLARED", "");
    {
        TunnelSystem system;
        std::string error;
        int port = 0;
        CHECK(!system.openGuest("example.com", 0.0, port, error) && error.find("Type the address") != std::string::npos);
        CHECK(!system.openGuest("https://api.trycloudflare.com", 0.0, port, error));
        CHECK(!system.active() && system.state() == TunnelState::Off);
        const std::filesystem::path install = tunnel::installFile(tunnel::platformKey().empty() ? "linux-amd64" : tunnel::platformKey());
        std::error_code ec;
        if (!std::filesystem::exists(install, ec)) {
            CHECK(!system.openGuest("https://abc-def.trycloudflare.com", 0.0, port, error) && error.find("Download it first") != std::string::npos);
            CHECK(!system.openHost(9040, 0.0, error) && error.find("Download it first") != std::string::npos);
            CHECK(!system.active());
        }
    }
    setEnvironment("NYREXVJ_CLOUDFLARED", before);
}

void testSystemFailures() {
    const std::string before = environmentValue("NYREXVJ_CLOUDFLARED");
    setEnvironment("NYREXVJ_CLOUDFLARED", worker::currentExecutablePath().string());
    {
        setEnvironment("NVJ_FAKE_MODE", "exit3");
        TunnelSystem system;
        std::string error;
        CHECK(system.openHost(9040, 0.0, error));
        const double end = clockSeconds() + 8.0;
        while (system.state() != TunnelState::Failed && clockSeconds() < end) {
            system.update(0.0);
            sleepMs(10);
        }
        CHECK(system.state() == TunnelState::Failed);
        CHECK(system.problem().find("exit code 3") != std::string::npos && system.problem().find("something failed") != std::string::npos);
        CHECK(system.bridgeStats().active == 0);
        system.close();
        CHECK(system.state() == TunnelState::Off && !system.active());
    }
    {
        setEnvironment("NVJ_FAKE_MODE", "silent");
        TunnelSystem system;
        std::string error;
        CHECK(system.openHost(9040, 100.0, error));
        system.update(100.5);
        CHECK(system.state() == TunnelState::Starting && system.address().empty());
        sleepMs(200);
        system.update(100.0 + kTunnelAddressSeconds + 1.0);
        CHECK(system.state() == TunnelState::Failed && system.problem().find("no public address") != std::string::npos);
    }
    setEnvironment("NVJ_FAKE_MODE", "");
    setEnvironment("NYREXVJ_CLOUDFLARED", before);
}

void testWholeChain() {
    const std::string before = environmentValue("NYREXVJ_CLOUDFLARED");
    setEnvironment("NYREXVJ_CLOUDFLARED", worker::currentExecutablePath().string());
    setEnvironment("NVJ_FAKE_MODE", "");

    collab::UserTable users;
    collab::UserRecord ada;
    std::string error;
    users.add("Ada", collab::Role::Editor, seeded(3), ada, error);
    collab::Json root = collab::Document::emptyRoot();
    root["meta"] = collab::Json{{"beatsPerBar", 4}};
    root["decks"] = collab::Json::object();
    root["decks"]["0"] = collab::Json{{"name", "Main"}, {"layers", collab::Json::array({collab::Json{{"opacity", 1.0}}})}};
    collab::Host host(collab::HostConfig(), users, seeded(8));
    host.start(root, error);
    collab::Net hostNet;
    CHECK(hostNet.listen(0, false, error));

    TunnelSystem hostTunnel;
    CHECK(hostTunnel.openHost(hostNet.port(), clockSeconds(), error));
    const double end = clockSeconds() + 8.0;
    while (hostTunnel.state() != TunnelState::Running && clockSeconds() < end) {
        hostTunnel.update(clockSeconds());
        sleepMs(10);
    }
    CHECK(hostTunnel.state() == TunnelState::Running);
    CHECK(hostTunnel.address() == "https://fake-words-here-now.trycloudflare.com");
    CHECK(hostTunnel.role() == TunnelRole::Host && hostTunnel.localPort() > 0);

    setEnvironment("NVJ_FAKE_BRIDGE_PORT", std::to_string(hostTunnel.localPort()));
    TunnelSystem guestTunnel;
    int localPort = 0;
    CHECK(guestTunnel.openGuest(hostTunnel.address(), clockSeconds(), localPort, error));
    CHECK(localPort >= tunnel::kMinLocalPort && localPort <= tunnel::kMaxLocalPort);
    CHECK(guestTunnel.role() == TunnelRole::Guest && guestTunnel.state() == TunnelState::Running);

    const double listenEnd = clockSeconds() + 8.0;
    bool listening = false;
    while (!listening && clockSeconds() < listenEnd) {
        guestTunnel.update(clockSeconds());
        for (const std::string& line : guestTunnel.recentLines()) {
            listening = listening || line.find("Start Websocket listener") != std::string::npos;
        }
        sleepMs(10);
    }
    CHECK(listening);

    collab::ClientConfig config;
    config.userId = ada.id;
    config.key = ada.key;
    collab::Client client(config, seeded(1));
    collab::Net clientNet;
    const double joinEnd = clockSeconds() + 15.0;
    bool linked = false;
    while (clockSeconds() < joinEnd && !client.online()) {
        if (!linked) {
            std::unique_ptr<collab::Link> link = clientNet.connect("127.0.0.1", localPort);
            if (link) {
                client.connect(std::move(link), clockSeconds());
                linked = true;
            }
        }
        for (std::unique_ptr<collab::Link>& link : hostNet.takeAccepted()) {
            host.addLink(std::move(link), clockSeconds());
        }
        host.update(clockSeconds());
        client.update(clockSeconds());
        guestTunnel.update(clockSeconds());
        hostTunnel.update(clockSeconds());
        sleepMs(2);
    }
    CHECK(client.online());
    CHECK(client.project().root() == host.project().root());
    CHECK(client.role() == collab::Role::Editor);

    collab::Op op;
    op.path = "decks/0/layers/0/opacity";
    op.value = 0.25;
    CHECK(client.submit({op}, collab::Policy::Force, clockSeconds()));
    const double changeEnd = clockSeconds() + 8.0;
    bool arrived = false;
    while (clockSeconds() < changeEnd && !arrived) {
        for (std::unique_ptr<collab::Link>& link : hostNet.takeAccepted()) {
            host.addLink(std::move(link), clockSeconds());
        }
        host.update(clockSeconds());
        client.update(clockSeconds());
        const collab::Json* value = host.project().find("decks/0/layers/0/opacity");
        arrived = value != nullptr && *value == 0.25;
        sleepMs(2);
    }
    CHECK(arrived);
    CHECK(hostTunnel.bridgeStats().relayed >= 1 && hostTunnel.bridgeStats().bytesToHost > 0 && hostTunnel.bridgeStats().bytesFromHost > 0);

    const unsigned long guestPid = 0;
    (void)guestPid;
    guestTunnel.close();
    hostTunnel.close();
    CHECK(!guestTunnel.active() && !hostTunnel.active());
    setEnvironment("NVJ_FAKE_BRIDGE_PORT", "");
    setEnvironment("NYREXVJ_CLOUDFLARED", before);
}

}

int main(int argc, char** argv) {
    if (argc > 1 && (std::string(argv[1]) == "tunnel" || std::string(argv[1]) == "access")) {
        return fakeCloudflared(argc, argv);
    }
    testHostNames();
    testOutputParsing();
    testPackages();
    testLocate();
    testSetup();
    testBridgeHttp();
    testBridgeRelay();
    testBridgeProtocolErrors();
    testBridgeLimitsAndClosedHost();
    testBridgeLocalOnly();
    testChildProcess();
    testSystemErrors();
    testSystemFailures();
    testWholeChain();
    return testing::finish();
}
