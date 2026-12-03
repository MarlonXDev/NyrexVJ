#include "ableton_backend.hpp"
#include "bridge_server.hpp"
#include "test_support.hpp"

#include <ableton/Link.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>

using namespace support;
using namespace linkbridge;

namespace {

constexpr int kSkip = 77;

bool latestState(TestClient& client, NvjLinkIpcState& out, double seconds) {
    bool got = false;
    const double end = now() + seconds;
    while (now() < end) {
        std::vector<Received> frames;
        client.pump(5, frames);
        for (const Received& frame : frames) {
            NvjLinkIpcState state;
            if (decodeState(frame, state)) {
                out = state;
                got = true;
            }
        }
        if (got && !frames.empty()) {
            return true;
        }
    }
    return got;
}

template <typename Predicate>
bool stateReaches(TestClient& client, Predicate done, double seconds, double* after = nullptr) {
    const double start = now();
    while (now() - start < seconds) {
        NvjLinkIpcState state;
        if (latestState(client, state, 0.05) && done(state)) {
            if (after != nullptr) {
                *after = now() - start;
            }
            return true;
        }
    }
    return false;
}

double peerTempo(ableton::Link& peer) {
    return peer.captureAppSessionState().tempo();
}

void setPeerTempo(ableton::Link& peer, double bpm) {
    ableton::Link::SessionState state = peer.captureAppSessionState();
    state.setTempo(bpm, peer.clock().micros());
    peer.commitAppSessionState(state);
}

void setPeerPlaying(ableton::Link& peer, bool playing) {
    ableton::Link::SessionState state = peer.captureAppSessionState();
    state.setIsPlaying(playing, peer.clock().micros());
    peer.commitAppSessionState(state);
}

}

int main() {
    Sockets sockets;
    std::unique_ptr<LinkBackend> backend = createAbletonBackend(120.0, true);
    auto peer = std::make_unique<ableton::Link>(100.0);
    peer->enableStartStopSync(true);
    peer->enable(true);

    bool found = false;
    const double discoveryStart = now();
    while (now() - discoveryStart < 12.0) {
        if (peer->numPeers() >= 1 && backend->sample(4.0).peers >= 1) {
            found = true;
            break;
        }
        pause(20);
    }
    if (!found) {
        const char* require = std::getenv("NYREXVJ_LINK_REQUIRE_DISCOVERY");
        const bool strict = require != nullptr && require[0] == '1';
        std::printf("link_bridge_peer_test: the two Link instances did not find each other in 12 s (no multicast on the loopback interface?), %s\n", strict ? "failing because NYREXVJ_LINK_REQUIRE_DISCOVERY=1" : "skipped");
        return strict ? 1 : kSkip;
    }
    std::printf("link_bridge_peer_test: the two instances found each other after %.2f s\n", now() - discoveryStart);

    {
        ServerOptions options;
        options.port = 0;
        BridgeServer server(*backend, options);
        std::string error;
        CHECK(server.start(error));
        TestClient client;
        CHECK(client.connect(server.port()));
        Received hello;
        CHECK(client.waitForFrame(NVJ_LINK_IPC_HELLO, 2.0, hello));
        CHECK(client.sendHello(4.0));
        NvjLinkIpcState state;
        CHECK(latestState(client, state, 2.0));
        CHECK(state.status == NVJ_LINK_IPC_STATUS_ACTIVE && state.peers == 1);
        CHECK((state.flags & (NVJ_LINK_IPC_FLAG_TRANSPORT | NVJ_LINK_IPC_FLAG_CAN_SET_TEMPO | NVJ_LINK_IPC_FLAG_CAN_SET_TRANSPORT)) == 0);

        setPeerTempo(*peer, 133.0);
        double took = 0.0;
        CHECK(stateReaches(client, [](const NvjLinkIpcState& s) { return std::fabs(s.tempo - 133.0) < 0.01; }, 4.0, &took));
        std::printf("link_bridge_peer_test: tempo 133 seen on the bridge socket after %.3f s\n", took);

        double worst = 0.0;
        int samples = 0;
        for (int i = 0; i < 60; ++i) {
            NvjLinkIpcState latest;
            if (!latestState(client, latest, 0.1)) {
                continue;
            }
            const std::chrono::microseconds at = peer->clock().micros();
            const double peerPhase = peer->captureAppSessionState().phaseAtTime(at, 4.0);
            double bridgePhase = std::fmod(latest.beat, 4.0);
            if (bridgePhase < 0.0) {
                bridgePhase += 4.0;
            }
            double difference = std::fabs(bridgePhase - peerPhase);
            difference = std::min(difference, 4.0 - difference);
            worst = std::max(worst, difference);
            ++samples;
            pause(20);
        }
        std::printf("link_bridge_peer_test: phase difference to the peer, worst of %d samples %.4f beats (frame age and 10 ms publish period included)\n", samples, worst);
        CHECK(samples > 30);
        CHECK(worst < 0.1);

        CHECK(client.sendDouble(NVJ_LINK_IPC_REQUEST_TEMPO, 90.0));
        CHECK(client.sendPlaying(1));
        client.collect(0.5);
        CHECK(std::fabs(peerTempo(*peer) - 133.0) < 0.01);
        CHECK(!peer->captureAppSessionState().isPlaying());
        CHECK(server.stats().tempoApplied.load() == 0 && server.stats().tempoRejected.load() == 1);
        CHECK(server.stats().transportApplied.load() == 0 && server.stats().transportRejected.load() == 1);
    }

    {
        ServerOptions options;
        options.port = 0;
        options.allowTempo = true;
        options.startStop = true;
        BridgeServer server(*backend, options);
        std::string error;
        CHECK(server.start(error));
        TestClient client;
        CHECK(client.connect(server.port()));
        Received hello;
        CHECK(client.waitForFrame(NVJ_LINK_IPC_HELLO, 2.0, hello));
        CHECK(client.sendHello(4.0));
        NvjLinkIpcState state;
        CHECK(latestState(client, state, 2.0));
        CHECK((state.flags & (NVJ_LINK_IPC_FLAG_TRANSPORT | NVJ_LINK_IPC_FLAG_CAN_SET_TEMPO | NVJ_LINK_IPC_FLAG_CAN_SET_TRANSPORT)) == (NVJ_LINK_IPC_FLAG_TRANSPORT | NVJ_LINK_IPC_FLAG_CAN_SET_TEMPO | NVJ_LINK_IPC_FLAG_CAN_SET_TRANSPORT));

        CHECK(client.sendDouble(NVJ_LINK_IPC_REQUEST_TEMPO, 90.0));
        CHECK(waitUntil([&]() { return std::fabs(peerTempo(*peer) - 90.0) < 0.01; }, 4.0));
        CHECK(stateReaches(client, [](const NvjLinkIpcState& s) { return std::fabs(s.tempo - 90.0) < 0.01; }, 3.0));

        CHECK(client.sendPlaying(1));
        CHECK(waitUntil([&]() { return peer->captureAppSessionState().isPlaying(); }, 4.0));
        CHECK(stateReaches(client, [](const NvjLinkIpcState& s) { return s.playing == 1; }, 3.0));
        setPeerPlaying(*peer, false);
        CHECK(stateReaches(client, [](const NvjLinkIpcState& s) { return s.playing == 0; }, 4.0));
        setPeerPlaying(*peer, true);
        CHECK(stateReaches(client, [](const NvjLinkIpcState& s) { return s.playing == 1; }, 4.0));
        CHECK(client.sendPlaying(0));
        CHECK(waitUntil([&]() { return !peer->captureAppSessionState().isPlaying(); }, 4.0));

        setPeerTempo(*peer, 140.0);
        CHECK(stateReaches(client, [](const NvjLinkIpcState& s) { return std::fabs(s.tempo - 140.0) < 0.01; }, 4.0));

        CHECK(client.sendDouble(NVJ_LINK_IPC_SET_QUANTUM, 8.0));
        CHECK(stateReaches(client, [](const NvjLinkIpcState& s) { return std::fabs(s.quantum - 8.0) < 1e-9; }, 2.0));

        peer.reset();
        double gone = 0.0;
        CHECK(stateReaches(client, [](const NvjLinkIpcState& s) { return s.status == NVJ_LINK_IPC_STATUS_ALONE && s.peers == 0; }, 8.0, &gone));
        std::printf("link_bridge_peer_test: the bridge showed no peers %.2f s after the peer was destroyed\n", gone);

        peer = std::make_unique<ableton::Link>(110.0);
        peer->enableStartStopSync(true);
        peer->enable(true);
        double back = 0.0;
        CHECK(stateReaches(client, [](const NvjLinkIpcState& s) { return s.status == NVJ_LINK_IPC_STATUS_ACTIVE && s.peers == 1; }, 12.0, &back));
        std::printf("link_bridge_peer_test: the bridge saw the returning peer after %.2f s\n", back);
    }

    std::printf("link_bridge_peer_test: %d checks, %d failed\n", gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
}
