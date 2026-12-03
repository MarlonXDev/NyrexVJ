#include "bridge_options.hpp"
#include "bridge_server.hpp"
#include "test_support.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>
#include <memory>
#include <mutex>

using namespace support;
using namespace linkbridge;

namespace {

class FakeBackend : public LinkBackend {
public:
    BackendSample sample(double quantum) override {
        std::lock_guard<std::mutex> guard(mutex_);
        BackendSample out;
        out.enabled = enabled_;
        out.peers = peers_;
        out.tempo = tempo_;
        out.beat = 100.0 + quantum;
        out.playing = playing_;
        lastQuantum_ = quantum;
        ++samples_;
        return out;
    }

    void requestTempo(double bpm) override {
        std::lock_guard<std::mutex> guard(mutex_);
        tempo_ = bpm;
        ++tempoCalls_;
    }

    void requestPlaying(bool playing) override {
        std::lock_guard<std::mutex> guard(mutex_);
        playing_ = playing;
        ++playingCalls_;
    }

    void setPeers(std::size_t peers) {
        std::lock_guard<std::mutex> guard(mutex_);
        peers_ = peers;
    }

    void setTempo(double bpm) {
        std::lock_guard<std::mutex> guard(mutex_);
        tempo_ = bpm;
    }

    void setPlaying(bool playing) {
        std::lock_guard<std::mutex> guard(mutex_);
        playing_ = playing;
    }

    void setEnabled(bool enabled) {
        std::lock_guard<std::mutex> guard(mutex_);
        enabled_ = enabled;
    }

    double tempo() {
        std::lock_guard<std::mutex> guard(mutex_);
        return tempo_;
    }

    bool playing() {
        std::lock_guard<std::mutex> guard(mutex_);
        return playing_;
    }

    int tempoCalls() {
        std::lock_guard<std::mutex> guard(mutex_);
        return tempoCalls_;
    }

    int playingCalls() {
        std::lock_guard<std::mutex> guard(mutex_);
        return playingCalls_;
    }

    double lastQuantum() {
        std::lock_guard<std::mutex> guard(mutex_);
        return lastQuantum_;
    }

private:
    std::mutex mutex_;
    bool enabled_ = true;
    std::size_t peers_ = 1;
    double tempo_ = 120.0;
    bool playing_ = false;
    double lastQuantum_ = 0.0;
    int tempoCalls_ = 0;
    int playingCalls_ = 0;
    unsigned long long samples_ = 0;
};

struct Rig {
    FakeBackend backend;
    std::unique_ptr<BridgeServer> server;

    explicit Rig(ServerOptions options = ServerOptions()) {
        options.port = 0;
        server = std::make_unique<BridgeServer>(backend, options);
        std::string error;
        CHECK(server->start(error));
    }

    bool join(TestClient& client, double quantum = 4.0) {
        if (!client.connect(server->port())) {
            return false;
        }
        Received hello;
        if (!client.waitForFrame(NVJ_LINK_IPC_HELLO, 2.0, hello)) {
            return false;
        }
        return client.sendHello(quantum);
    }
};

void testOptions() {
    BridgeOptions options;
    std::string error;
    CHECK(parseOptions({}, options, error));
    CHECK(options.port == 20812 && options.quantum == 4 && !options.allowTempo && !options.startStop && options.tempo == 120.0);
    CHECK(parseOptions({"--port", "9100", "--quantum=8", "--allow-tempo", "--start-stop", "--tempo", "98.5", "--quiet"}, options, error));
    CHECK(options.port == 9100 && options.quantum == 8 && options.allowTempo && options.startStop && options.quiet && std::fabs(options.tempo - 98.5) < 1e-9);
    CHECK(parseOptions({"--help"}, options, error) && options.help);
    CHECK(parseOptions({"--version"}, options, error) && options.version);
    CHECK(parseOptions({"--license"}, options, error) && options.license);
    CHECK(!parseOptions({"--port"}, options, error));
    CHECK(!parseOptions({"--port", "80"}, options, error));
    CHECK(!parseOptions({"--port", "70000"}, options, error));
    CHECK(!parseOptions({"--port", "abc"}, options, error));
    CHECK(!parseOptions({"--port", "9000x"}, options, error));
    CHECK(!parseOptions({"--quantum", "0"}, options, error));
    CHECK(!parseOptions({"--quantum", "17"}, options, error));
    CHECK(!parseOptions({"--tempo", "nan"}, options, error));
    CHECK(!parseOptions({"--tempo", "5"}, options, error));
    CHECK(!parseOptions({"--tempo", "1000"}, options, error));
    CHECK(!parseOptions({"--allow-tempo=yes"}, options, error));
    CHECK(!parseOptions({"--bind", "0.0.0.0"}, options, error));
    CHECK(!usageText().empty());
}

void testHandshakeAndStream() {
    Rig rig;
    TestClient client;
    CHECK(client.connect(rig.server->port()));
    Received hello;
    CHECK(client.waitForFrame(NVJ_LINK_IPC_HELLO, 2.0, hello));
    NvjLinkIpcHello decoded;
    CHECK(nvj_link_ipc_decode_hello(hello.payload.data(), hello.payload.size(), &decoded));
    CHECK(decoded.protocol == NVJ_LINK_IPC_VERSION && decoded.caps == 0u);
    CHECK(std::strncmp(decoded.name, "nyrexvj-link-bridge", 19) == 0);
    std::vector<Received> early = client.collect(0.15);
    for (const Received& frame : early) {
        CHECK(frame.type != NVJ_LINK_IPC_STATE);
    }
    CHECK(client.sendHello(8.0));
    std::vector<Received> frames = client.collect(1.0);
    int states = 0;
    double lastSequence = 0.0;
    double minGap = 1e9;
    double maxGap = 0.0;
    double previousAt = 0.0;
    for (const Received& frame : frames) {
        NvjLinkIpcState state;
        if (!decodeState(frame, state)) {
            continue;
        }
        ++states;
        CHECK(state.status == NVJ_LINK_IPC_STATUS_ACTIVE);
        CHECK(state.peers == 1 && std::fabs(state.tempo - 120.0) < 1e-9 && std::fabs(state.beat - 108.0) < 1e-9 && std::fabs(state.quantum - 8.0) < 1e-9);
        CHECK((state.flags & (NVJ_LINK_IPC_FLAG_TEMPO | NVJ_LINK_IPC_FLAG_BEAT)) == (NVJ_LINK_IPC_FLAG_TEMPO | NVJ_LINK_IPC_FLAG_BEAT));
        CHECK((state.flags & (NVJ_LINK_IPC_FLAG_TRANSPORT | NVJ_LINK_IPC_FLAG_CAN_SET_TEMPO | NVJ_LINK_IPC_FLAG_CAN_SET_TRANSPORT)) == 0);
        CHECK(state.age >= 0.0 && state.age < 0.05 && state.playing == 0);
        CHECK(frame.sequence > lastSequence);
        lastSequence = frame.sequence;
        if (previousAt > 0.0) {
            minGap = std::min(minGap, frame.at - previousAt);
            maxGap = std::max(maxGap, frame.at - previousAt);
        }
        previousAt = frame.at;
    }
    std::printf("server stream: %d states in 1 s, largest gap %.1f ms\n", states, maxGap * 1000.0);
    CHECK(states >= 50 && states <= 130);
    CHECK(maxGap < 0.25);
    CHECK(rig.server->stats().handshakes.load() == 1);

    rig.backend.setPeers(0);
    rig.backend.setTempo(97.25);
    CHECK(client.sendDouble(NVJ_LINK_IPC_SET_QUANTUM, 3.0));
    NvjLinkIpcState seen;
    bool changed = false;
    const double end = now() + 2.0;
    while (now() < end && !changed) {
        std::vector<Received> more;
        client.pump(10, more);
        for (const Received& frame : more) {
            NvjLinkIpcState state;
            if (decodeState(frame, state) && state.status == NVJ_LINK_IPC_STATUS_ALONE && std::fabs(state.quantum - 3.0) < 1e-9 && std::fabs(state.beat - 103.0) < 1e-9) {
                seen = state;
                changed = true;
            }
        }
    }
    CHECK(changed);
    CHECK(std::fabs(seen.tempo - 97.25) < 1e-9 && seen.peers == 0);
    CHECK(rig.server->stats().quantumChanges.load() == 1);
    CHECK(client.sendDouble(NVJ_LINK_IPC_SET_QUANTUM, 0.0));
    CHECK(client.sendDouble(NVJ_LINK_IPC_SET_QUANTUM, 99.0));
    CHECK(client.sendDouble(NVJ_LINK_IPC_SET_QUANTUM, std::nan("")));
    client.collect(0.1);
    CHECK(std::fabs(rig.backend.lastQuantum() - 3.0) < 1e-9);
    CHECK(rig.server->stats().quantumChanges.load() == 1);

    rig.backend.setEnabled(false);
    bool offline = false;
    const double offlineEnd = now() + 1.0;
    while (now() < offlineEnd && !offline) {
        std::vector<Received> more;
        client.pump(10, more);
        for (const Received& frame : more) {
            NvjLinkIpcState state;
            if (decodeState(frame, state) && state.status == NVJ_LINK_IPC_STATUS_OFFLINE) {
                CHECK(state.flags == 0);
                offline = true;
            }
        }
    }
    CHECK(offline);
}

void testFlagsAndGating() {
    for (int mask = 0; mask < 4; ++mask) {
        ServerOptions options;
        options.allowTempo = (mask & 1) != 0;
        options.startStop = (mask & 2) != 0;
        Rig rig(options);
        TestClient client;
        CHECK(client.connect(rig.server->port()));
        Received hello;
        CHECK(client.waitForFrame(NVJ_LINK_IPC_HELLO, 2.0, hello));
        NvjLinkIpcHello decoded;
        CHECK(nvj_link_ipc_decode_hello(hello.payload.data(), hello.payload.size(), &decoded));
        CHECK(decoded.caps == ((options.allowTempo ? NVJ_LINK_IPC_CAP_TEMPO : 0u) | (options.startStop ? NVJ_LINK_IPC_CAP_TRANSPORT : 0u)));
        CHECK(client.sendHello(4.0));
        rig.backend.setPlaying(true);
        Received stateFrame;
        CHECK(client.waitForFrame(NVJ_LINK_IPC_STATE, 2.0, stateFrame));
        NvjLinkIpcState state;
        CHECK(decodeState(stateFrame, state));
        CHECK(((state.flags & NVJ_LINK_IPC_FLAG_CAN_SET_TEMPO) != 0) == options.allowTempo);
        CHECK(((state.flags & NVJ_LINK_IPC_FLAG_CAN_SET_TRANSPORT) != 0) == options.startStop);
        CHECK(((state.flags & NVJ_LINK_IPC_FLAG_TRANSPORT) != 0) == options.startStop);
        bool playingSeen = false;
        const double end = now() + 1.0;
        while (now() < end && options.startStop && !playingSeen) {
            std::vector<Received> more;
            client.pump(10, more);
            for (const Received& frame : more) {
                NvjLinkIpcState next;
                if (decodeState(frame, next) && next.playing == 1) {
                    playingSeen = true;
                }
            }
        }
        CHECK(playingSeen == options.startStop);
        if (!options.startStop) {
            std::vector<Received> more = client.collect(0.1);
            for (const Received& frame : more) {
                NvjLinkIpcState next;
                if (decodeState(frame, next)) {
                    CHECK(next.playing == 0);
                }
            }
        }

        CHECK(client.sendDouble(NVJ_LINK_IPC_REQUEST_TEMPO, 133.0));
        CHECK(client.sendPlaying(0));
        client.collect(0.2);
        CHECK(rig.backend.tempoCalls() == (options.allowTempo ? 1 : 0));
        CHECK(options.allowTempo ? std::fabs(rig.backend.tempo() - 133.0) < 1e-9 : std::fabs(rig.backend.tempo() - 120.0) < 1e-9);
        CHECK(rig.backend.playingCalls() == (options.startStop ? 1 : 0));
        CHECK(rig.backend.playing() == !options.startStop);
        CHECK(rig.server->stats().tempoApplied.load() == (options.allowTempo ? 1u : 0u));
        CHECK(rig.server->stats().tempoRejected.load() == (options.allowTempo ? 0u : 1u));
        CHECK(rig.server->stats().transportApplied.load() == (options.startStop ? 1u : 0u));
        CHECK(rig.server->stats().transportRejected.load() == (options.startStop ? 0u : 1u));
    }
}

void testRequestValidation() {
    ServerOptions options;
    options.allowTempo = true;
    options.startStop = true;
    Rig rig(options);
    TestClient client;
    CHECK(rig.join(client));
    client.collect(0.1);
    const double bad[] = {std::nan(""), std::numeric_limits<double>::infinity(), -120.0, 0.0, 5.0, 19.9, 999.5, 5000.0};
    for (double value : bad) {
        CHECK(client.sendDouble(NVJ_LINK_IPC_REQUEST_TEMPO, value));
    }
    std::uint8_t twoBytes[2] = {1, 1};
    CHECK(client.send(NVJ_LINK_IPC_REQUEST_TEMPO, twoBytes, 2));
    std::uint8_t tooBig = 7;
    CHECK(client.send(NVJ_LINK_IPC_REQUEST_PLAYING, &tooBig, 1));
    CHECK(client.send(NVJ_LINK_IPC_REQUEST_PLAYING, nullptr, 0));
    client.collect(0.3);
    CHECK(rig.backend.tempoCalls() == 0);
    CHECK(rig.backend.playingCalls() == 0);
    CHECK(rig.server->stats().tempoRejected.load() == 9);
    CHECK(rig.server->stats().transportRejected.load() == 2);
    CHECK(client.sendDouble(NVJ_LINK_IPC_REQUEST_TEMPO, 20.0));
    CHECK(client.sendDouble(NVJ_LINK_IPC_REQUEST_TEMPO, 999.0));
    client.collect(0.2);
    CHECK(rig.backend.tempoCalls() == 2);
    for (int i = 0; i < 100; ++i) {
        CHECK(client.sendDouble(NVJ_LINK_IPC_REQUEST_TEMPO, 100.0 + i % 10));
    }
    client.collect(0.3);
    CHECK(rig.backend.tempoCalls() <= 24);
    CHECK(rig.server->stats().tempoRejected.load() >= 80);
    std::vector<Received> alive = client.collect(0.1);
    CHECK(!client.closedByPeer());
    int states = 0;
    for (const Received& frame : alive) {
        states += frame.type == NVJ_LINK_IPC_STATE ? 1 : 0;
    }
    CHECK(states > 0);
}

void testRequestsBeforeHello() {
    ServerOptions options;
    options.allowTempo = true;
    options.startStop = true;
    Rig rig(options);
    TestClient client;
    CHECK(client.connect(rig.server->port()));
    Received hello;
    CHECK(client.waitForFrame(NVJ_LINK_IPC_HELLO, 2.0, hello));
    CHECK(client.sendDouble(NVJ_LINK_IPC_REQUEST_TEMPO, 140.0));
    CHECK(client.sendPlaying(1));
    CHECK(client.sendDouble(NVJ_LINK_IPC_SET_QUANTUM, 7.0));
    std::vector<Received> frames = client.collect(0.3);
    for (const Received& frame : frames) {
        CHECK(frame.type != NVJ_LINK_IPC_STATE);
    }
    CHECK(rig.backend.tempoCalls() == 0 && rig.backend.playingCalls() == 0);
    CHECK(rig.server->stats().quantumChanges.load() == 0);
}

void testBusy() {
    Rig rig;
    TestClient first;
    CHECK(rig.join(first));
    CHECK(waitUntil([&]() { return rig.server->clientConnected(); }, 1.0));
    TestClient second;
    CHECK(second.connect(rig.server->port()));
    Received goodbye;
    CHECK(second.waitForFrame(NVJ_LINK_IPC_GOODBYE, 2.0, goodbye));
    CHECK(goodbye.payload.size() == 2 && nvj_link_ipc_get_u16(goodbye.payload.data()) == NVJ_LINK_IPC_GOODBYE_BUSY);
    CHECK(second.waitForClose(1.0));
    CHECK(rig.server->stats().refusedBusy.load() == 1);
    Received state;
    CHECK(first.waitForFrame(NVJ_LINK_IPC_STATE, 1.0, state));
    first.close();
    CHECK(waitUntil([&]() { return !rig.server->clientConnected(); }, 1.0));
    TestClient third;
    CHECK(rig.join(third));
    CHECK(third.waitForFrame(NVJ_LINK_IPC_STATE, 1.0, state));
}

void expectDropped(const char* name, const std::vector<std::uint8_t>& bytes, bool afterHello) {
    Rig rig;
    TestClient client;
    CHECK(client.connect(rig.server->port()));
    Received hello;
    CHECK(client.waitForFrame(NVJ_LINK_IPC_HELLO, 2.0, hello));
    if (afterHello) {
        CHECK(client.sendHello(4.0));
    }
    CHECK(client.sendRaw(bytes.data(), bytes.size()));
    const bool closed = client.waitForClose(2.0);
    if (!closed) {
        std::fprintf(stderr, "case %s: not dropped\n", name);
    }
    CHECK(closed);
    CHECK(rig.server->stats().protocolDrops.load() >= 1);
    TestClient again;
    CHECK(rig.join(again));
    Received state;
    CHECK(again.waitForFrame(NVJ_LINK_IPC_STATE, 1.0, state));
}

void testBadData() {
    std::vector<std::uint8_t> garbage(64, 0xAB);
    expectDropped("garbage", garbage, false);
    expectDropped("garbage after hello", garbage, true);

    std::uint8_t frame[NVJ_LINK_IPC_HEADER_BYTES];
    nvj_link_ipc_frame(frame, sizeof(frame), NVJ_LINK_IPC_HEARTBEAT, 1, nullptr, 0);
    std::vector<std::uint8_t> wrongVersion(frame, frame + sizeof(frame));
    nvj_link_ipc_put_u16(wrongVersion.data() + 4, 2);
    expectDropped("wrong version", wrongVersion, true);

    std::vector<std::uint8_t> oversize(frame, frame + sizeof(frame));
    nvj_link_ipc_put_u32(oversize.data() + 8, NVJ_LINK_IPC_MAX_PAYLOAD + 1);
    expectDropped("oversize", oversize, true);

    std::vector<std::uint8_t> huge(frame, frame + sizeof(frame));
    nvj_link_ipc_put_u32(huge.data() + 8, 0xFFFFFFFFu);
    expectDropped("huge length", huge, false);

    std::vector<std::uint8_t> badMagic(frame, frame + sizeof(frame));
    badMagic[0] = 'X';
    expectDropped("bad magic", badMagic, true);

    NvjLinkIpcHello hello;
    std::memset(&hello, 0, sizeof(hello));
    hello.protocol = 2;
    hello.quantum = 4.0;
    std::uint8_t payload[NVJ_LINK_IPC_HELLO_BYTES];
    nvj_link_ipc_encode_hello(payload, &hello);
    std::uint8_t helloFrame[NVJ_LINK_IPC_HEADER_BYTES + NVJ_LINK_IPC_HELLO_BYTES];
    const std::size_t size = nvj_link_ipc_frame(helloFrame, sizeof(helloFrame), NVJ_LINK_IPC_HELLO, 1, payload, NVJ_LINK_IPC_HELLO_BYTES);
    expectDropped("hello with protocol 2", std::vector<std::uint8_t>(helloFrame, helloFrame + size), false);
}

void testTruncatedAndSplit() {
    Rig rig;
    {
        TestClient client;
        CHECK(client.connect(rig.server->port()));
        Received hello;
        CHECK(client.waitForFrame(NVJ_LINK_IPC_HELLO, 2.0, hello));
        std::uint8_t frame[NVJ_LINK_IPC_HEADER_BYTES + NVJ_LINK_IPC_HELLO_BYTES];
        NvjLinkIpcHello body;
        std::memset(&body, 0, sizeof(body));
        body.protocol = NVJ_LINK_IPC_VERSION;
        body.quantum = 4.0;
        std::uint8_t payload[NVJ_LINK_IPC_HELLO_BYTES];
        nvj_link_ipc_encode_hello(payload, &body);
        const std::size_t size = nvj_link_ipc_frame(frame, sizeof(frame), NVJ_LINK_IPC_HELLO, 1, payload, NVJ_LINK_IPC_HELLO_BYTES);
        for (std::size_t i = 0; i < size; ++i) {
            CHECK(client.sendRaw(frame + i, 1));
            pause(1);
        }
        Received state;
        CHECK(client.waitForFrame(NVJ_LINK_IPC_STATE, 2.0, state));
    }
    CHECK(waitUntil([&]() { return !rig.server->clientConnected(); }, 1.0));
    {
        TestClient client;
        CHECK(client.connect(rig.server->port()));
        Received hello;
        CHECK(client.waitForFrame(NVJ_LINK_IPC_HELLO, 2.0, hello));
        std::uint8_t frame[NVJ_LINK_IPC_HEADER_BYTES + 8];
        std::uint8_t payload[8];
        nvj_link_ipc_put_f64(payload, 150.0);
        const std::size_t size = nvj_link_ipc_frame(frame, sizeof(frame), NVJ_LINK_IPC_REQUEST_TEMPO, 1, payload, 8);
        CHECK(client.sendRaw(frame, size - 3));
        client.close();
    }
    CHECK(waitUntil([&]() { return !rig.server->clientConnected(); }, 1.0));
    CHECK(rig.backend.tempoCalls() == 0);
    TestClient again;
    CHECK(rig.join(again));
    Received state;
    CHECK(again.waitForFrame(NVJ_LINK_IPC_STATE, 1.0, state));
}

void testTimeouts() {
    ServerOptions options;
    options.clientSilenceSeconds = 0.5;
    options.helloSeconds = 0.3;
    Rig rig(options);
    {
        TestClient client;
        CHECK(client.connect(rig.server->port()));
        CHECK(client.waitForClose(2.0));
        CHECK(rig.server->stats().timeoutDrops.load() == 1);
    }
    {
        TestClient client;
        CHECK(rig.join(client));
        const double start = now();
        for (int i = 0; i < 12; ++i) {
            pause(100);
            CHECK(client.send(NVJ_LINK_IPC_HEARTBEAT, nullptr, 0));
            std::vector<Received> sink;
            client.pump(0, sink);
        }
        CHECK(now() - start > 1.1);
        CHECK(!client.closedByPeer());
        CHECK(rig.server->clientConnected());
    }
    CHECK(waitUntil([&]() { return !rig.server->clientConnected(); }, 1.0));
    {
        TestClient client;
        CHECK(rig.join(client));
        CHECK(client.waitForClose(3.0));
        CHECK(rig.server->stats().timeoutDrops.load() == 2);
    }
    TestClient fresh;
    CHECK(rig.join(fresh));
    Received state;
    CHECK(fresh.waitForFrame(NVJ_LINK_IPC_STATE, 1.0, state));
}

void testClientFlood() {
    Rig rig;
    TestClient client;
    CHECK(rig.join(client));
    std::vector<std::uint8_t> burst;
    std::uint8_t frame[NVJ_LINK_IPC_HEADER_BYTES];
    for (int i = 0; i < 5000; ++i) {
        const std::size_t size = nvj_link_ipc_frame(frame, sizeof(frame), NVJ_LINK_IPC_HEARTBEAT, static_cast<std::uint32_t>(i + 2), nullptr, 0);
        burst.insert(burst.end(), frame, frame + size);
    }
    client.sendRaw(burst.data(), burst.size());
    CHECK(client.waitForClose(3.0));
    CHECK(rig.server->stats().floodDrops.load() == 1);
    TestClient again;
    CHECK(rig.join(again));
    Received state;
    CHECK(again.waitForFrame(NVJ_LINK_IPC_STATE, 1.0, state));
}

void testStopAndRestart() {
    ServerOptions options;
    options.port = 0;
    FakeBackend backend;
    BridgeServer server(backend, options);
    std::string error;
    CHECK(server.start(error));
    const int port = server.port();
    CHECK(port > 0);
    TestClient client;
    CHECK(client.connect(port));
    Received hello;
    CHECK(client.waitForFrame(NVJ_LINK_IPC_HELLO, 2.0, hello));
    CHECK(client.sendHello(4.0));
    Received state;
    CHECK(client.waitForFrame(NVJ_LINK_IPC_STATE, 2.0, state));
    const double begin = now();
    server.stop();
    CHECK(now() - begin < 0.5);
    Received goodbye;
    CHECK(client.waitForFrame(NVJ_LINK_IPC_GOODBYE, 1.0, goodbye));
    CHECK(goodbye.payload.size() == 2 && nvj_link_ipc_get_u16(goodbye.payload.data()) == NVJ_LINK_IPC_GOODBYE_SHUTDOWN);
    CHECK(client.waitForClose(1.0));
    TestClient refused;
    CHECK(!refused.connect(port));
    CHECK(server.start(error));
    TestClient after;
    CHECK(after.connect(server.port()));
    CHECK(after.waitForFrame(NVJ_LINK_IPC_HELLO, 2.0, hello));
}

void testPortInUse() {
    FakeBackend backend;
    ServerOptions options;
    options.port = 0;
    BridgeServer first(backend, options);
    std::string error;
    CHECK(first.start(error));
    ServerOptions same;
    same.port = first.port();
    BridgeServer second(backend, same);
    CHECK(!second.start(error));
    CHECK(!error.empty());
    ServerOptions invalid;
    invalid.port = 70000;
    BridgeServer third(backend, invalid);
    CHECK(!third.start(error));
}

void testLoopbackOnly() {
    Rig rig;
    std::string where;
#if defined(__linux__)
    FILE* file = std::fopen("/proc/net/tcp", "r");
    if (file != nullptr) {
        char line[512];
        char wanted[16];
        std::snprintf(wanted, sizeof(wanted), ":%04X", rig.server->port());
        bool found = false;
        bool loopback = false;
        while (std::fgets(line, sizeof(line), file) != nullptr) {
            char local[64] = {0};
            char state[8] = {0};
            if (std::sscanf(line, " %*d: %63s %*s %7s", local, state) == 2 && std::strstr(local, wanted) != nullptr && std::strcmp(state, "0A") == 0) {
                found = true;
                loopback = std::strncmp(local, "0100007F", 8) == 0;
            }
        }
        std::fclose(file);
        CHECK(found);
        CHECK(loopback);
    }
#endif
}

}

int main() {
    Sockets sockets;
    testOptions();
    testHandshakeAndStream();
    testFlagsAndGating();
    testRequestValidation();
    testRequestsBeforeHello();
    testBusy();
    testBadData();
    testTruncatedAndSplit();
    testTimeouts();
    testClientFlood();
    testStopAndRestart();
    testPortInUse();
    testLoopbackOnly();
    std::printf("link_bridge_server_test: %d checks, %d failed\n", gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
}
