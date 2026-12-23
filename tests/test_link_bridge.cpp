#include "check.hpp"
#include "timer_probe.hpp"

#include "control/plugin_sync_session.hpp"
#include "control/sync_system.hpp"
#include "control/tcp_socket.hpp"
#include "core/beat_clock.hpp"
#include "core/plugin_config.hpp"
#include "core/plugin_host.hpp"
#include "core/plugin_manifest.hpp"
#include "core/plugin_worker.hpp"
#include "platform/platform.hpp"

#include "nyrexvj_link_ipc.h"
#include "nyrexvj_plugin.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_set>
#include <vector>

namespace {

using namespace nvj;
namespace fs = std::filesystem;

constexpr const char* kPluginId = "nyrexvj-link-bridge";
constexpr const char* kSourceKey = "nyrexvj-link-bridge/bridge";

double now() {
    return pluginSyncClockSeconds();
}

void pause(int milliseconds) {
    std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
}

bool timersFine() {
    return nvj_test::timingTrusted("the link bridge");
}

int minSamples(double seconds) {
    return timersFine() ? static_cast<int>(seconds * 40.0) : 0;
}

double patience(double seconds) {
    return timersFine() ? seconds : seconds * 3.0;
}

fs::path freshDir(const std::string& name) {
    const fs::path dir = fs::temp_directory_path() / ("nvj_link_bridge_test_" + name);
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    return dir;
}

std::uint64_t bitsOf(double value) {
    std::uint64_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

class Random {
public:
    explicit Random(std::uint64_t seed) : state_(seed) {}

    std::uint32_t next() {
        state_ = state_ * 6364136223846793005ull + 1442695040888963407ull;
        return static_cast<std::uint32_t>(state_ >> 33);
    }

    double unit() { return static_cast<double>(next() % 1000000u) / 1000000.0; }

private:
    std::uint64_t state_;
};

struct Script {
    double tempo = 120.0;
    std::uint32_t peers = 1;
    int status = -1;
    bool playing = false;
    std::uint32_t caps = 0;
    std::uint16_t flags = NVJ_LINK_IPC_FLAG_TEMPO | NVJ_LINK_IPC_FLAG_BEAT;
    double stateQuantum = 0.0;
    double age = 0.0;
    double lossRate = 0.0;
    double jitterMs = 0.0;
    double rate = 100.0;
    bool blackout = false;
    bool silentHello = false;
    bool busy = false;
    bool nanTempo = false;
    bool badStatusByte = false;
    bool fragment = false;
    bool flood = false;
    bool garbageOnce = false;
    bool truncateOnce = false;
    bool oversizeOnce = false;
    int duplicateEvery = 0;
    std::uint16_t headerVersion = NVJ_LINK_IPC_VERSION;
    std::uint16_t helloProtocol = NVJ_LINK_IPC_VERSION;
    bool applyRequests = true;
};

constexpr double kReplayBeat = 777777.25;

class FakeBridge {
public:
    FakeBridge() : random_(12345) { reset(); }

    ~FakeBridge() { stop(); }

    bool start(int port = 0) {
        std::string error;
        if (!listener_.open(port, false, error)) {
            return false;
        }
        port_ = listener_.port();
        stopping_.store(false);
        thread_ = std::thread([this]() { run(); });
        return true;
    }

    void stop() {
        stopping_.store(true);
        if (thread_.joinable()) {
            thread_.join();
        }
        listener_.close();
    }

    int port() const { return port_; }

    void edit(const std::function<void(Script&)>& change) {
        std::lock_guard<std::mutex> guard(mutex_);
        change(script_);
    }

    Script script() const {
        std::lock_guard<std::mutex> guard(mutex_);
        return script_;
    }

    void dropClient() { dropRequested_.store(true); }

    void closeListener() {
        std::lock_guard<std::mutex> guard(listenerMutex_);
        listener_.close();
        dropRequested_.store(true);
    }

    bool reopenListener() {
        std::lock_guard<std::mutex> guard(listenerMutex_);
        std::string error;
        return listener_.open(port_, false, error);
    }

    int accepts() const { return accepts_.load(); }
    int adapterHellos() const { return adapterHellos_.load(); }
    int heartbeats() const { return heartbeats_.load(); }
    int authFrames() const { return authFrames_.load(); }
    std::string lastAuth() const {
        std::lock_guard<std::mutex> guard(mutex_);
        return lastAuth_;
    }
    int tempoRequests() const { return tempoRequests_.load(); }
    int transportRequests() const { return transportRequests_.load(); }
    int quantumRequests() const { return quantumRequests_.load(); }
    int clientDrops() const { return clientDrops_.load(); }
    unsigned long long floodSent() const { return floodSent_.load(); }

    double lastTempoRequest() const {
        std::lock_guard<std::mutex> guard(mutex_);
        return lastTempoRequest_;
    }

    double lastQuantumRequest() const {
        std::lock_guard<std::mutex> guard(mutex_);
        return lastQuantumRequest_;
    }

    double helloQuantum() const {
        std::lock_guard<std::mutex> guard(mutex_);
        return helloQuantum_;
    }

    bool wasSent(double beat) const {
        std::lock_guard<std::mutex> guard(mutex_);
        return sent_.count(bitsOf(beat)) != 0;
    }

    double trueBeat(double at) const {
        std::lock_guard<std::mutex> guard(mutex_);
        return baseBeat_ + (at - baseTime_) * script_.tempo / 60.0;
    }

    double lastBeatSent() const {
        std::lock_guard<std::mutex> guard(mutex_);
        return lastBeat_;
    }

    void resetCounters() {
        accepts_.store(0);
        adapterHellos_.store(0);
        heartbeats_.store(0);
        tempoRequests_.store(0);
        transportRequests_.store(0);
        quantumRequests_.store(0);
        clientDrops_.store(0);
    }

private:
    void reset() {
        baseTime_ = now();
        baseBeat_ = 0.0;
    }

    void run() {
        std::unique_ptr<TcpConnection> client;
        NvjLinkIpcReader reader;
        std::uint32_t sequence = 0;
        bool helloSent = false;
        bool adapterReady = false;
        double nextEmit = now();
        double lastTempo = script().tempo;
        bool truncated = false;
        while (!stopping_.load()) {
            if (!client) {
                {
                    std::lock_guard<std::mutex> guard(listenerMutex_);
                    if (listener_.isOpen()) {
                        client = listener_.accept();
                    }
                }
                if (!client) {
                    pause(2);
                    continue;
                }
                accepts_.fetch_add(1);
                nvj_link_ipc_reader_init(&reader);
                sequence = 0;
                helloSent = false;
                adapterReady = false;
                truncated = false;
                nextEmit = now();
                dropRequested_.store(false);
            }
            if (dropRequested_.exchange(false)) {
                client.reset();
                continue;
            }
            const Script s = script();
            if (s.tempo != lastTempo) {
                std::lock_guard<std::mutex> guard(mutex_);
                const double at = now();
                baseBeat_ += (at - baseTime_) * lastTempo / 60.0;
                baseTime_ = at;
                lastTempo = s.tempo;
            }
            if (s.busy) {
                std::uint8_t payload[2];
                nvj_link_ipc_put_u16(payload, NVJ_LINK_IPC_GOODBYE_BUSY);
                writeFrame(*client, NVJ_LINK_IPC_GOODBYE, ++sequence, payload, 2, s.headerVersion, false);
                client.reset();
                pause(5);
                continue;
            }
            if (!helloSent && !s.silentHello) {
                NvjLinkIpcHello hello;
                std::memset(&hello, 0, sizeof(hello));
                hello.protocol = s.helloProtocol;
                hello.caps = s.caps;
                hello.quantum = 4.0;
                std::strcpy(hello.name, "fake-bridge");
                std::uint8_t payload[NVJ_LINK_IPC_HELLO_BYTES];
                nvj_link_ipc_encode_hello(payload, &hello);
                if (!writeFrame(*client, NVJ_LINK_IPC_HELLO, ++sequence, payload, NVJ_LINK_IPC_HELLO_BYTES, s.headerVersion, false)) {
                    client.reset();
                    continue;
                }
                helloSent = true;
            }
            if (!readFrom(*client, reader, adapterReady)) {
                client.reset();
                clientDrops_.fetch_add(1);
                continue;
            }
            if (s.garbageOnce) {
                edit([](Script& x) { x.garbageOnce = false; });
                std::uint8_t junk[64];
                for (std::size_t i = 0; i < sizeof(junk); ++i) {
                    junk[i] = static_cast<std::uint8_t>(random_.next());
                }
                junk[0] = 'X';
                writeRaw(*client, junk, sizeof(junk), false);
                continue;
            }
            if (s.oversizeOnce) {
                edit([](Script& x) { x.oversizeOnce = false; });
                std::uint8_t header[NVJ_LINK_IPC_HEADER_BYTES];
                nvj_link_ipc_frame(header, sizeof(header), NVJ_LINK_IPC_STATE, ++sequence, nullptr, 0);
                nvj_link_ipc_put_u32(header + 8, 4000u);
                writeRaw(*client, header, sizeof(header), false);
                continue;
            }
            if (s.truncateOnce && adapterReady) {
                edit([](Script& x) { x.truncateOnce = false; });
                std::uint8_t payload[NVJ_LINK_IPC_STATE_BYTES];
                NvjLinkIpcState state = makeState(s, now());
                nvj_link_ipc_encode_state(payload, &state);
                std::uint8_t frame[NVJ_LINK_IPC_HEADER_BYTES + NVJ_LINK_IPC_STATE_BYTES];
                const std::size_t size = nvj_link_ipc_frame(frame, sizeof(frame), NVJ_LINK_IPC_STATE, ++sequence, payload, NVJ_LINK_IPC_STATE_BYTES);
                writeRaw(*client, frame, size / 2, false);
                truncated = true;
                continue;
            }
            if (truncated) {
                pause(2);
                continue;
            }
            if (s.flood && adapterReady) {
                for (int i = 0; i < 400; ++i) {
                    std::uint8_t payload[NVJ_LINK_IPC_STATE_BYTES];
                    NvjLinkIpcState state = makeState(s, now());
                    nvj_link_ipc_encode_state(payload, &state);
                    if (!writeFrame(*client, NVJ_LINK_IPC_STATE, ++sequence, payload, NVJ_LINK_IPC_STATE_BYTES, s.headerVersion, false)) {
                        client.reset();
                        clientDrops_.fetch_add(1);
                        break;
                    }
                    floodSent_.fetch_add(1);
                }
                continue;
            }
            const double t = now();
            if (adapterReady && !s.blackout && t >= nextEmit) {
                ++sequence;
                const bool lost = random_.unit() < s.lossRate;
                if (!lost) {
                    NvjLinkIpcState state = makeState(s, t);
                    std::uint8_t payload[NVJ_LINK_IPC_STATE_BYTES];
                    nvj_link_ipc_encode_state(payload, &state);
                    if (s.jitterMs > 0.0) {
                        pause(static_cast<int>(random_.unit() * s.jitterMs));
                    }
                    if (!writeFrame(*client, NVJ_LINK_IPC_STATE, sequence, payload, NVJ_LINK_IPC_STATE_BYTES, s.headerVersion, s.fragment)) {
                        client.reset();
                        clientDrops_.fetch_add(1);
                        continue;
                    }
                    {
                        std::lock_guard<std::mutex> guard(mutex_);
                        sent_.insert(bitsOf(state.beat));
                        lastBeat_ = state.beat;
                    }
                    if (s.duplicateEvery > 0 && sequence % static_cast<std::uint32_t>(s.duplicateEvery) == 0) {
                        writeFrame(*client, NVJ_LINK_IPC_STATE, sequence, payload, NVJ_LINK_IPC_STATE_BYTES, s.headerVersion, false);
                        NvjLinkIpcState old = state;
                        old.beat = kReplayBeat;
                        std::uint8_t oldPayload[NVJ_LINK_IPC_STATE_BYTES];
                        nvj_link_ipc_encode_state(oldPayload, &old);
                        writeFrame(*client, NVJ_LINK_IPC_STATE, sequence > 4 ? sequence - 4 : 1, oldPayload, NVJ_LINK_IPC_STATE_BYTES, s.headerVersion, false);
                    }
                }
                nextEmit += 1.0 / (s.rate > 1.0 ? s.rate : 100.0);
                if (nextEmit < t - 0.1) {
                    nextEmit = t;
                }
            }
            pause(1);
        }
    }

    NvjLinkIpcState makeState(const Script& s, double at) {
        NvjLinkIpcState state;
        std::memset(&state, 0, sizeof(state));
        state.status = s.badStatusByte ? 9 : static_cast<std::uint8_t>(s.status >= 0 ? s.status : (s.peers > 0 ? NVJ_LINK_IPC_STATUS_ACTIVE : NVJ_LINK_IPC_STATUS_ALONE));
        state.playing = s.playing ? 1 : 0;
        state.flags = s.flags;
        state.peers = s.peers;
        state.tempo = s.nanTempo ? std::nan("") : s.tempo;
        double beat;
        {
            std::lock_guard<std::mutex> guard(mutex_);
            beat = baseBeat_ + (at - baseTime_) * s.tempo / 60.0;
        }
        state.beat = beat;
        state.quantum = s.stateQuantum > 0.0 ? s.stateQuantum : adapterQuantum_.load();
        state.age = s.age;
        return state;
    }

    bool writeRaw(TcpConnection& connection, const std::uint8_t* data, std::size_t size, bool bytewise) {
        std::size_t done = 0;
        const double deadline = now() + 0.5;
        while (done < size) {
            const int chunk = bytewise ? 1 : static_cast<int>(size - done);
            const int sent = connection.send(data + done, chunk);
            if (sent < 0) {
                return false;
            }
            if (sent == 0) {
                if (now() > deadline) {
                    return false;
                }
                pause(1);
                continue;
            }
            done += static_cast<std::size_t>(sent);
        }
        return true;
    }

    bool writeFrame(TcpConnection& connection, std::uint16_t type, std::uint32_t sequence, const std::uint8_t* payload, std::uint32_t length, std::uint16_t version, bool bytewise) {
        std::uint8_t frame[NVJ_LINK_IPC_HEADER_BYTES + NVJ_LINK_IPC_MAX_PAYLOAD];
        const std::size_t size = nvj_link_ipc_frame(frame, sizeof(frame), type, sequence, payload, length);
        if (size == 0) {
            return false;
        }
        nvj_link_ipc_put_u16(frame + 4, version);
        return writeRaw(connection, frame, size, bytewise);
    }

    bool readFrom(TcpConnection& connection, NvjLinkIpcReader& reader, bool& adapterReady) {
        std::uint8_t buffer[512];
        const int received = connection.receive(buffer, sizeof(buffer));
        if (received < 0) {
            return false;
        }
        if (received == 0) {
            return true;
        }
        std::size_t used = 0;
        while (used < static_cast<std::size_t>(received)) {
            used += nvj_link_ipc_reader_append(&reader, buffer + used, static_cast<std::size_t>(received) - used);
            NvjLinkIpcFrame frame;
            while (nvj_link_ipc_reader_next(&reader, &frame) == NVJ_LINK_IPC_OK) {
                handle(frame, adapterReady);
            }
            if (reader.error != 0) {
                return false;
            }
        }
        return true;
    }

    void handle(const NvjLinkIpcFrame& frame, bool& adapterReady) {
        switch (frame.type) {
        case NVJ_LINK_IPC_HELLO: {
            NvjLinkIpcHello hello;
            if (nvj_link_ipc_decode_hello(frame.payload, frame.length, &hello)) {
                adapterHellos_.fetch_add(1);
                adapterQuantum_.store(hello.quantum);
                {
                    std::lock_guard<std::mutex> guard(mutex_);
                    helloQuantum_ = hello.quantum;
                }
                adapterReady = true;
            }
            break;
        }
        case NVJ_LINK_IPC_HEARTBEAT:
            heartbeats_.fetch_add(1);
            break;
        case NVJ_LINK_IPC_AUTH: {
            authFrames_.fetch_add(1);
            std::lock_guard<std::mutex> guard(mutex_);
            lastAuth_.assign(reinterpret_cast<const char*>(frame.payload), frame.length);
            break;
        }
        case NVJ_LINK_IPC_SET_QUANTUM:
            if (frame.length >= 8) {
                const double quantum = nvj_link_ipc_get_f64(frame.payload);
                adapterQuantum_.store(quantum);
                quantumRequests_.fetch_add(1);
                std::lock_guard<std::mutex> guard(mutex_);
                lastQuantumRequest_ = quantum;
            }
            break;
        case NVJ_LINK_IPC_REQUEST_TEMPO:
            if (frame.length >= 8) {
                const double bpm = nvj_link_ipc_get_f64(frame.payload);
                tempoRequests_.fetch_add(1);
                std::lock_guard<std::mutex> guard(mutex_);
                lastTempoRequest_ = bpm;
                if (script_.applyRequests) {
                    script_.tempo = bpm;
                }
            }
            break;
        case NVJ_LINK_IPC_REQUEST_PLAYING:
            if (frame.length >= 1) {
                transportRequests_.fetch_add(1);
                std::lock_guard<std::mutex> guard(mutex_);
                if (script_.applyRequests) {
                    script_.playing = frame.payload[0] != 0;
                }
            }
            break;
        default:
            break;
        }
    }

    mutable std::mutex mutex_;
    std::mutex listenerMutex_;
    Script script_;
    TcpListener listener_;
    int port_ = 0;
    std::thread thread_;
    std::atomic<bool> stopping_{true};
    std::atomic<bool> dropRequested_{false};
    std::atomic<int> accepts_{0};
    std::atomic<int> adapterHellos_{0};
    std::atomic<int> heartbeats_{0};
    std::atomic<int> authFrames_{0};
    std::string lastAuth_;
    std::atomic<int> tempoRequests_{0};
    std::atomic<int> transportRequests_{0};
    std::atomic<int> quantumRequests_{0};
    std::atomic<int> clientDrops_{0};
    std::atomic<unsigned long long> floodSent_{0};
    std::atomic<double> adapterQuantum_{4.0};
    double lastTempoRequest_ = 0.0;
    double lastQuantumRequest_ = 0.0;
    double helloQuantum_ = 0.0;
    double lastBeat_ = 0.0;
    double baseTime_ = 0.0;
    double baseBeat_ = 0.0;
    std::unordered_set<std::uint64_t> sent_;
    Random random_;
};

PluginLimits workerLimits() {
    PluginLimits limits;
    limits.workerBackoff = 0.01;
    return limits;
}

bool waitFor(PluginHost& host, const std::function<bool()>& done, double seconds) {
    const double end = now() + seconds;
    while (now() < end) {
        host.update();
        if (done()) {
            return true;
        }
        pause(2);
    }
    return done();
}

struct Rig {
    fs::path dir;
    bool boxed = false;
    std::unique_ptr<PluginHost> host;
    std::shared_ptr<SyncProvider> provider;

    Rig(const std::string& name, bool isolated, int port, bool open = true) : boxed(isolated) {
        dir = freshDir(name + (isolated ? "_isolated" : "_plain"));
        const fs::path target = pluginsFolder(dir) / kPluginId;
        std::error_code ec;
        fs::create_directories(target, ec);
        fs::copy_file(NVJ_LINK_ADAPTER_MANIFEST, target / "plugin.json", fs::copy_options::overwrite_existing, ec);
        fs::copy_file(NVJ_LINK_ADAPTER, target / fs::path(NVJ_LINK_ADAPTER).filename(), fs::copy_options::overwrite_existing, ec);
        PluginConfig config = readPluginConfig(dir);
        config.setEnabled(kPluginId, true);
        if (isolated) {
            config.setIsolated(kPluginId, true);
        }
        writePluginConfig(dir, config);
        host = std::make_unique<PluginHost>(dir, true, workerLimits());
        const bool loaded = waitFor(*host, [&]() { return stateOfPlugin() == PluginState::Loaded; }, 8.0);
        CHECK(loaded);
        if (loaded && port > 0) {
            setPort(port);
        }
        if (loaded && open) {
            openProvider();
        }
    }

    ~Rig() {
        if (provider) {
            provider->stop();
        }
        host->stopAll();
    }

    PluginState stateOfPlugin() const {
        const PluginInfo* info = host->find(kPluginId);
        return info != nullptr ? info->state : PluginState::Failed;
    }

    bool setPort(int port) {
        PluginValue value;
        value.number = port;
        return host->setTypedParameter(kSourceKey, "port", value);
    }

    bool openProvider() {
        std::string error;
        provider = host->openSyncProvider(kSourceKey, error);
        CHECK(provider != nullptr);
        if (!provider) {
            std::fprintf(stderr, "openSyncProvider: %s\n", error.c_str());
        } else {
            CHECK(provider->isolated() == boxed);
        }
        return provider != nullptr;
    }

    bool state(PluginSyncState& out) const {
        double at = 0.0;
        unsigned long long sequence = 0;
        return provider && provider->latest(out, at, sequence);
    }

    bool reaches(const std::function<bool(const PluginSyncState&)>& wanted, double seconds) {
        return waitFor(*host, [&]() {
            PluginSyncState s;
            return state(s) && wanted(s);
        }, patience(seconds));
    }

    bool active(double seconds) {
        return reaches([](const PluginSyncState& s) { return s.status == NVJ_SYNC_ACTIVE; }, seconds);
    }

    bool notActive(double seconds) {
        return reaches([](const PluginSyncState& s) { return s.status != NVJ_SYNC_ACTIVE && s.status != NVJ_SYNC_ALONE; }, seconds);
    }

    int samplesNotActive(double seconds) {
        int bad = 0;
        const double end = now() + seconds;
        while (now() < end) {
            host->update();
            PluginSyncState s;
            if (!state(s) || s.status != NVJ_SYNC_ACTIVE) {
                ++bad;
            }
            pause(3);
        }
        return bad;
    }
};

void testCodec() {
    std::uint8_t frame[NVJ_LINK_IPC_HEADER_BYTES + NVJ_LINK_IPC_MAX_PAYLOAD];
    std::uint8_t payload[NVJ_LINK_IPC_STATE_BYTES];
    NvjLinkIpcState state;
    std::memset(&state, 0, sizeof(state));
    state.status = NVJ_LINK_IPC_STATUS_ACTIVE;
    state.playing = 1;
    state.flags = NVJ_LINK_IPC_FLAG_TEMPO | NVJ_LINK_IPC_FLAG_BEAT | NVJ_LINK_IPC_FLAG_TRANSPORT;
    state.peers = 3;
    state.tempo = 127.5;
    state.beat = -12.25;
    state.quantum = 4.0;
    state.age = 0.004;
    CHECK(nvj_link_ipc_encode_state(payload, &state) == NVJ_LINK_IPC_STATE_BYTES);
    const std::size_t size = nvj_link_ipc_frame(frame, sizeof(frame), NVJ_LINK_IPC_STATE, 77, payload, NVJ_LINK_IPC_STATE_BYTES);
    CHECK(size == NVJ_LINK_IPC_HEADER_BYTES + NVJ_LINK_IPC_STATE_BYTES);
    CHECK(frame[0] == 'N' && frame[1] == 'V' && frame[2] == 'L' && frame[3] == 'B');
    CHECK(frame[4] == NVJ_LINK_IPC_VERSION && frame[5] == 0);
    NvjLinkIpcReader reader;
    nvj_link_ipc_reader_init(&reader);
    NvjLinkIpcFrame out;
    for (std::size_t i = 0; i + 1 < size; ++i) {
        CHECK(nvj_link_ipc_reader_append(&reader, frame + i, 1) == 1);
        CHECK(nvj_link_ipc_reader_next(&reader, &out) == NVJ_LINK_IPC_NEED_MORE);
    }
    CHECK(nvj_link_ipc_reader_append(&reader, frame + size - 1, 1) == 1);
    CHECK(nvj_link_ipc_reader_next(&reader, &out) == NVJ_LINK_IPC_OK);
    CHECK(out.type == NVJ_LINK_IPC_STATE && out.sequence == 77 && out.length == NVJ_LINK_IPC_STATE_BYTES);
    NvjLinkIpcState decoded;
    CHECK(nvj_link_ipc_decode_state(out.payload, out.length, &decoded));
    CHECK(decoded.status == state.status && decoded.playing == 1 && decoded.flags == state.flags && decoded.peers == 3);
    CHECK(decoded.tempo == 127.5 && decoded.beat == -12.25 && decoded.quantum == 4.0 && decoded.age == 0.004);
    CHECK(reader.fill == 0 && nvj_link_ipc_reader_next(&reader, &out) == NVJ_LINK_IPC_NEED_MORE);

    std::uint8_t two[2 * (NVJ_LINK_IPC_HEADER_BYTES + NVJ_LINK_IPC_STATE_BYTES)];
    std::memcpy(two, frame, size);
    std::memcpy(two + size, frame, size);
    nvj_link_ipc_put_u32(two + size + 12, 78);
    nvj_link_ipc_reader_init(&reader);
    CHECK(nvj_link_ipc_reader_append(&reader, two, 2 * size) == 2 * size);
    CHECK(nvj_link_ipc_reader_next(&reader, &out) == NVJ_LINK_IPC_OK && out.sequence == 77);
    CHECK(nvj_link_ipc_reader_next(&reader, &out) == NVJ_LINK_IPC_OK && out.sequence == 78);
    CHECK(nvj_link_ipc_reader_next(&reader, &out) == NVJ_LINK_IPC_NEED_MORE);

    std::uint8_t bad[NVJ_LINK_IPC_HEADER_BYTES];
    std::memcpy(bad, frame, sizeof(bad));
    bad[2] = 'X';
    nvj_link_ipc_reader_init(&reader);
    nvj_link_ipc_reader_append(&reader, bad, 4);
    CHECK(nvj_link_ipc_reader_next(&reader, &out) == NVJ_LINK_IPC_BAD_MAGIC);
    CHECK(nvj_link_ipc_reader_next(&reader, &out) == NVJ_LINK_IPC_BAD_MAGIC);
    std::memcpy(bad, frame, sizeof(bad));
    nvj_link_ipc_put_u16(bad + 4, 2);
    nvj_link_ipc_reader_init(&reader);
    nvj_link_ipc_reader_append(&reader, bad, 6);
    CHECK(nvj_link_ipc_reader_next(&reader, &out) == NVJ_LINK_IPC_BAD_VERSION && reader.found_version == 2);
    std::memcpy(bad, frame, sizeof(bad));
    nvj_link_ipc_put_u32(bad + 8, NVJ_LINK_IPC_MAX_PAYLOAD + 1);
    nvj_link_ipc_reader_init(&reader);
    nvj_link_ipc_reader_append(&reader, bad, 12);
    CHECK(nvj_link_ipc_reader_next(&reader, &out) == NVJ_LINK_IPC_TOO_LARGE);
    nvj_link_ipc_put_u32(bad + 8, NVJ_LINK_IPC_MAX_PAYLOAD);
    nvj_link_ipc_reader_init(&reader);
    nvj_link_ipc_reader_append(&reader, bad, sizeof(bad));
    CHECK(nvj_link_ipc_reader_next(&reader, &out) == NVJ_LINK_IPC_NEED_MORE);

    CHECK(nvj_link_ipc_frame(frame, 8, NVJ_LINK_IPC_HEARTBEAT, 1, nullptr, 0) == 0);
    CHECK(nvj_link_ipc_frame(frame, sizeof(frame), NVJ_LINK_IPC_HEARTBEAT, 1, nullptr, NVJ_LINK_IPC_MAX_PAYLOAD + 1) == 0);
    CHECK(nvj_link_ipc_frame(frame, sizeof(frame), NVJ_LINK_IPC_STATE, 1, nullptr, 4) == 0);

    NvjLinkIpcState rejected;
    std::uint8_t shortPayload[NVJ_LINK_IPC_STATE_BYTES - 1];
    std::memcpy(shortPayload, payload, sizeof(shortPayload));
    CHECK(!nvj_link_ipc_decode_state(shortPayload, sizeof(shortPayload), &rejected));
    std::uint8_t wrong[NVJ_LINK_IPC_STATE_BYTES];
    std::memcpy(wrong, payload, sizeof(wrong));
    wrong[0] = 4;
    CHECK(!nvj_link_ipc_decode_state(wrong, sizeof(wrong), &rejected));
    std::memcpy(wrong, payload, sizeof(wrong));
    wrong[1] = 2;
    CHECK(!nvj_link_ipc_decode_state(wrong, sizeof(wrong), &rejected));
    std::memcpy(wrong, payload, sizeof(wrong));
    nvj_link_ipc_put_u16(wrong + 2, 0xFFFFu);
    CHECK(nvj_link_ipc_decode_state(wrong, sizeof(wrong), &rejected) && rejected.flags == NVJ_LINK_IPC_FLAG_MASK);

    NvjLinkIpcHello hello;
    std::memset(&hello, 0, sizeof(hello));
    hello.protocol = 1;
    hello.caps = NVJ_LINK_IPC_CAP_TEMPO | NVJ_LINK_IPC_CAP_TRANSPORT;
    hello.quantum = 6.0;
    std::memset(hello.name, 'n', sizeof(hello.name) - 1);
    std::uint8_t helloPayload[NVJ_LINK_IPC_HELLO_BYTES];
    CHECK(nvj_link_ipc_encode_hello(helloPayload, &hello) == NVJ_LINK_IPC_HELLO_BYTES);
    helloPayload[16 + 3] = 0x07;
    NvjLinkIpcHello back;
    CHECK(nvj_link_ipc_decode_hello(helloPayload, sizeof(helloPayload), &back));
    CHECK(back.protocol == 1 && back.caps == 3 && back.quantum == 6.0 && back.name[3] == '?' && back.name[NVJ_LINK_IPC_NAME_BYTES - 1] == '\0');
    CHECK(!nvj_link_ipc_decode_hello(helloPayload, NVJ_LINK_IPC_HELLO_BYTES - 1, &back));

    Random random(99);
    int framesSeen = 0;
    for (int round = 0; round < 20000; ++round) {
        nvj_link_ipc_reader_init(&reader);
        std::uint8_t noise[300];
        const std::size_t length = random.next() % sizeof(noise);
        for (std::size_t i = 0; i < length; ++i) {
            noise[i] = static_cast<std::uint8_t>(random.next());
        }
        if (round % 3 == 0 && length >= 16) {
            std::memcpy(noise, frame, 8);
        }
        std::size_t used = 0;
        while (used < length) {
            used += nvj_link_ipc_reader_append(&reader, noise + used, std::min<std::size_t>(length - used, 1 + random.next() % 40));
            int status;
            while ((status = nvj_link_ipc_reader_next(&reader, &out)) == NVJ_LINK_IPC_OK) {
                ++framesSeen;
                CHECK(out.length <= NVJ_LINK_IPC_MAX_PAYLOAD);
            }
            CHECK(reader.fill <= NVJ_LINK_IPC_READER_BYTES);
            if (status < 0) {
                break;
            }
        }
    }
    CHECK(framesSeen >= 0);
}

void testNormalStream(bool boxed) {
    FakeBridge bridge;
    CHECK(bridge.start());
    Rig rig("normal", boxed, bridge.port());
    if (!rig.provider) {
        return;
    }
    CHECK(rig.provider != nullptr);
    CHECK(rig.active(5.0));
    PluginSyncState s;
    CHECK(rig.state(s));
    CHECK(s.status == NVJ_SYNC_ACTIVE && s.participants == 2);
    CHECK((s.flags & (NVJ_SYNC_HAS_TEMPO | NVJ_SYNC_HAS_BEAT)) == (NVJ_SYNC_HAS_TEMPO | NVJ_SYNC_HAS_BEAT));
    CHECK((s.flags & (NVJ_SYNC_HAS_TRANSPORT | NVJ_SYNC_CAN_SET_TEMPO | NVJ_SYNC_CAN_SET_TRANSPORT)) == 0);
    CHECK(std::fabs(s.bpm - 120.0) < 1e-9 && std::fabs(s.quantum - 4.0) < 1e-9 && s.playing == 0);
    CHECK(bridge.adapterHellos() == 1 && bridge.accepts() == 1);
    CHECK(std::fabs(bridge.helloQuantum() - 4.0) < 1e-9);

    int samples = 0;
    int unknown = 0;
    int backwards = 0;
    double previous = -1.0;
    double largestAge = 0.0;
    const double end = now() + 1.5;
    while (now() < end) {
        rig.host->update();
        PluginSyncState x;
        if (rig.state(x) && x.status == NVJ_SYNC_ACTIVE) {
            ++samples;
            unknown += bridge.wasSent(x.beat) ? 0 : 1;
            backwards += x.beat < previous ? 1 : 0;
            previous = x.beat;
            largestAge = std::max(largestAge, x.age);
        }
        pause(2);
    }
    std::printf("link bridge adapter %s: %d samples, %d beats that the bridge never sent, %d backwards, largest age %.1f ms\n", boxed ? "isolated" : "in process", samples, unknown, backwards, largestAge * 1000.0);
    CHECK(samples > (timersFine() ? 100 : 0));
    CHECK(unknown == 0);
    CHECK(backwards == 0);
    CHECK(largestAge < 0.2 || !timersFine());
    CHECK(!rig.provider->failed());

    bridge.edit([](Script& x) { x.peers = 0; });
    CHECK(rig.reaches([](const PluginSyncState& x) { return x.status == NVJ_SYNC_ALONE && x.participants == 1; }, 3.0));
    bridge.edit([](Script& x) { x.peers = 5; x.tempo = 98.5; });
    CHECK(rig.reaches([](const PluginSyncState& x) { return x.status == NVJ_SYNC_ACTIVE && x.participants == 6 && std::fabs(x.bpm - 98.5) < 1e-9; }, 3.0));
    bridge.edit([](Script& x) { x.status = NVJ_LINK_IPC_STATUS_ACTIVE; x.peers = 0; });
    CHECK(rig.reaches([](const PluginSyncState& x) { return x.status == NVJ_SYNC_ALONE; }, 3.0));
    bridge.edit([](Script& x) { x.status = NVJ_LINK_IPC_STATUS_CONNECTING; });
    CHECK(rig.reaches([](const PluginSyncState& x) { return x.status == NVJ_SYNC_CONNECTING && x.flags == 0 && x.participants == 0; }, 3.0));
    bridge.edit([](Script& x) { x.status = -1; x.peers = 1; x.tempo = 120.0; });
    CHECK(rig.active(3.0));
    bridge.edit([](Script& x) { x.stateQuantum = 6.0; });
    CHECK(rig.reaches([](const PluginSyncState& x) { return std::fabs(x.quantum - 6.0) < 1e-9; }, 3.0));
    bridge.edit([](Script& x) { x.stateQuantum = 99.0; });
    CHECK(rig.reaches([](const PluginSyncState& x) { return std::fabs(x.quantum - 4.0) < 1e-9 && x.status == NVJ_SYNC_ACTIVE; }, 3.0));
}

void testAccessToken(bool boxed) {
    const char* hex = "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f";
    CHECK(platform::setEnvironmentVariable(NVJ_LINK_IPC_TOKEN_ENV, hex));
    {
        FakeBridge bridge;
        bridge.edit([](Script& x) { x.caps = NVJ_LINK_IPC_CAP_AUTH; });
        CHECK(bridge.start());
        Rig rig("token", boxed, bridge.port());
        if (!rig.provider) {
            return;
        }
        CHECK(rig.provider != nullptr);
        CHECK(rig.active(5.0));
        const std::string auth = bridge.lastAuth();
        CHECK(bridge.authFrames() == 1 && auth.size() == NVJ_LINK_IPC_AUTH_BYTES);
        bool same = auth.size() == NVJ_LINK_IPC_AUTH_BYTES;
        for (std::size_t i = 0; same && i < auth.size(); ++i) {
            same = static_cast<unsigned char>(auth[i]) == i;
        }
        CHECK(same);
    }
    {
        FakeBridge bridge;
        CHECK(bridge.start());
        Rig rig("token-old-bridge", boxed, bridge.port());
        if (!rig.provider) {
            return;
        }
        CHECK(rig.active(5.0));
        CHECK(bridge.authFrames() == 0);
    }
    CHECK(platform::setEnvironmentVariable(NVJ_LINK_IPC_TOKEN_ENV, nullptr));
    {
        FakeBridge bridge;
        bridge.edit([](Script& x) { x.caps = NVJ_LINK_IPC_CAP_AUTH; });
        CHECK(bridge.start());
        Rig rig("token-missing", boxed, bridge.port());
        if (!rig.provider) {
            return;
        }
        CHECK(!rig.active(2.0));
        CHECK(bridge.authFrames() == 0);
    }
    std::printf("link bridge adapter %s: access token sent when the bridge asks, nothing sent to a bridge of revision 1, no state without a token\n", boxed ? "isolated" : "in process");
}

void testCapabilityMasks(bool boxed) {
    FakeBridge bridge;
    CHECK(bridge.start());
    Rig rig("caps", boxed, bridge.port());
    if (!rig.provider) {
        return;
    }
    bridge.edit([](Script& x) {
        x.caps = 0;
        x.flags = NVJ_LINK_IPC_FLAG_TEMPO | NVJ_LINK_IPC_FLAG_BEAT | NVJ_LINK_IPC_FLAG_TRANSPORT | NVJ_LINK_IPC_FLAG_CAN_SET_TEMPO | NVJ_LINK_IPC_FLAG_CAN_SET_TRANSPORT;
        x.playing = true;
    });
    bridge.dropClient();
    CHECK(rig.reaches([](const PluginSyncState& x) { return x.status == NVJ_SYNC_ACTIVE && (x.flags & NVJ_SYNC_HAS_TRANSPORT) != 0u; }, 5.0));
    PluginSyncState s;
    CHECK(rig.state(s));
    CHECK((s.flags & (NVJ_SYNC_CAN_SET_TEMPO | NVJ_SYNC_CAN_SET_TRANSPORT)) == 0);
    CHECK(s.playing == 1);
    bridge.edit([](Script& x) { x.caps = NVJ_LINK_IPC_CAP_TEMPO; });
    bridge.dropClient();
    CHECK(rig.reaches([](const PluginSyncState& x) { return x.status == NVJ_SYNC_ACTIVE && (x.flags & NVJ_SYNC_CAN_SET_TEMPO) != 0u && (x.flags & NVJ_SYNC_CAN_SET_TRANSPORT) == 0u; }, 5.0));
    bridge.edit([](Script& x) { x.caps = NVJ_LINK_IPC_CAP_TEMPO | NVJ_LINK_IPC_CAP_TRANSPORT; });
    bridge.dropClient();
    CHECK(rig.reaches([](const PluginSyncState& x) { return x.status == NVJ_SYNC_ACTIVE && (x.flags & NVJ_SYNC_CAN_SET_TEMPO) != 0u && (x.flags & NVJ_SYNC_CAN_SET_TRANSPORT) != 0u; }, 5.0));
    bridge.edit([](Script& x) { x.nanTempo = true; });
    CHECK(rig.reaches([](const PluginSyncState& x) { return x.status == NVJ_SYNC_ACTIVE && (x.flags & NVJ_SYNC_HAS_TEMPO) == 0u && x.bpm == 0.0 && (x.flags & NVJ_SYNC_HAS_BEAT) != 0u; }, 3.0));
    bridge.edit([](Script& x) { x.nanTempo = false; });
    CHECK(rig.reaches([](const PluginSyncState& x) { return (x.flags & NVJ_SYNC_HAS_TEMPO) != 0u && std::fabs(x.bpm - 120.0) < 1e-9; }, 3.0));
    bridge.edit([](Script& x) { x.tempo = 0.0; });
    CHECK(rig.reaches([](const PluginSyncState& x) { return (x.flags & NVJ_SYNC_HAS_TEMPO) == 0u; }, 3.0));
    bridge.edit([](Script& x) { x.tempo = 120.0; });
    CHECK(rig.active(3.0));
}

struct LiveRig {
    Rig& rig;
    SyncSystem system;
    BeatClock clock;
    SyncConfig config;
    double last = now();
    bool paused = false;

    explicit LiveRig(Rig& owner) : rig(owner) {
        system.setPluginSession(std::make_unique<PluginSyncSession>(rig.provider));
        config.mode = SyncMode::Auto;
        config.plugin = true;
        config.pluginQuantum = 4;
        clock.setTempo(100.0);
    }

    void step() {
        const double t = now();
        const double dt = std::min(t - last, 0.1);
        last = t;
        rig.host->update();
        system.configure(config);
        system.update(dt, {}, clock, t);
        bool playing = !paused;
        if (system.syncTransport(playing)) {
            paused = !playing;
        }
        clock.advance(dt, !paused);
        pause(8);
    }

    bool until(const std::function<bool()>& done, double seconds) {
        const double end = now() + seconds;
        while (now() < end) {
            step();
            if (done()) {
                return true;
            }
        }
        return done();
    }

    void run(double seconds) {
        until([]() { return false; }, seconds);
    }
};

double beatDistance(double a, double b, double modulus) {
    double d = std::fmod(a - b, modulus);
    if (d < 0.0) {
        d += modulus;
    }
    return std::min(d, modulus - d);
}

void testClockEndToEnd(bool boxed) {
    FakeBridge bridge;
    bridge.edit([](Script& x) { x.caps = NVJ_LINK_IPC_CAP_TEMPO | NVJ_LINK_IPC_CAP_TRANSPORT; x.flags = NVJ_LINK_IPC_FLAG_TEMPO | NVJ_LINK_IPC_FLAG_BEAT | NVJ_LINK_IPC_FLAG_TRANSPORT | NVJ_LINK_IPC_FLAG_CAN_SET_TEMPO | NVJ_LINK_IPC_FLAG_CAN_SET_TRANSPORT; x.tempo = 126.0; });
    CHECK(bridge.start());
    Rig rig("clock", boxed, bridge.port());
    if (!rig.provider) {
        return;
    }
    CHECK(rig.provider != nullptr);
    LiveRig live(rig);

    CHECK(live.until([&]() { return live.clock.active() == SyncSource::Plugin && live.clock.locked(); }, 8.0));
    CHECK(std::fabs(live.clock.bpm() - 126.0) < 0.3);
    CHECK(live.system.pluginStatus() == LinkStatus::Connected);
    double best = 99.0;
    for (int i = 0; i < 80; ++i) {
        live.step();
        best = std::min(best, beatDistance(live.clock.beat(), bridge.trueBeat(now()), 4.0));
    }
    std::printf("link bridge adapter %s: clock %.2f BPM, best phase error against the bridge timeline %.3f beats\n", boxed ? "isolated" : "in process", live.clock.bpm(), best);
    CHECK(best < 0.25);
    CHECK(bridge.tempoRequests() == 0 && bridge.transportRequests() == 0);
    CHECK(std::fabs(bridge.helloQuantum() - 4.0) < 1e-9);

    bridge.edit([](Script& x) { x.tempo = 150.0; });
    CHECK(live.until([&]() { return std::fabs(live.clock.bpm() - 150.0) < 0.5; }, 8.0));
    CHECK(live.clock.active() == SyncSource::Plugin);

    live.config.pluginQuantum = 8;
    CHECK(live.until([&]() { return bridge.quantumRequests() >= 1; }, 3.0));
    CHECK(std::fabs(bridge.lastQuantumRequest() - 8.0) < 1e-9);
    live.config.pluginQuantum = 4;

    live.config.mode = SyncMode::Manual;
    live.config.pluginSendTempo = true;
    live.run(0.5);
    live.clock.setTempo(111.0);
    CHECK(live.until([&]() { return bridge.tempoRequests() >= 1; }, 6.0));
    CHECK(std::fabs(bridge.lastTempoRequest() - 111.0) < 0.2);
    live.config.mode = SyncMode::Auto;
    live.config.pluginSendTempo = false;
    live.config.pluginStartStop = true;
    CHECK(live.until([&]() { return live.clock.active() == SyncSource::Plugin; }, 8.0));
    bridge.edit([](Script& x) { x.playing = true; });
    live.run(1.0);
    CHECK(!live.paused);
    bridge.edit([](Script& x) { x.playing = false; });
    CHECK(live.until([&]() { return live.paused; }, 4.0));
    bridge.edit([](Script& x) { x.playing = true; });
    CHECK(live.until([&]() { return !live.paused; }, 4.0));
    const int transportBefore = bridge.transportRequests();
    live.paused = true;
    CHECK(live.until([&]() { return bridge.transportRequests() > transportBefore && !bridge.script().playing; }, 4.0));

    const double tempoBefore = live.clock.bpm();
    bridge.closeListener();
    CHECK(live.until([&]() { return live.clock.active() != SyncSource::Plugin; }, 6.0));
    CHECK(live.clock.bpm() > 40.0 && live.clock.bpm() < 240.0);
    CHECK(std::fabs(live.clock.bpm() - tempoBefore) < 5.0);
    CHECK(live.system.pluginSessionPresent());
    CHECK(bridge.reopenListener());
    live.paused = false;
    CHECK(live.until([&]() { return live.clock.active() == SyncSource::Plugin; }, 10.0));
    CHECK(!rig.provider->failed());
    live.system.setPluginSession(nullptr);
}

void testDefaultsSendNothing(bool boxed) {
    FakeBridge bridge;
    bridge.edit([](Script& x) { x.caps = NVJ_LINK_IPC_CAP_TEMPO | NVJ_LINK_IPC_CAP_TRANSPORT; x.flags = NVJ_LINK_IPC_FLAG_TEMPO | NVJ_LINK_IPC_FLAG_BEAT | NVJ_LINK_IPC_FLAG_TRANSPORT | NVJ_LINK_IPC_FLAG_CAN_SET_TEMPO | NVJ_LINK_IPC_FLAG_CAN_SET_TRANSPORT; x.playing = true; });
    CHECK(bridge.start());
    Rig rig("defaults", boxed, bridge.port());
    if (!rig.provider) {
        return;
    }
    LiveRig live(rig);
    live.run(3.0);
    CHECK(live.clock.active() == SyncSource::Plugin);
    live.clock.setTempo(90.0);
    live.paused = true;
    live.run(1.5);
    CHECK(bridge.tempoRequests() == 0);
    CHECK(bridge.transportRequests() == 0);
    CHECK(bridge.heartbeats() >= 1);
    live.config.mode = SyncMode::Manual;
    live.config.pluginSendTempo = true;
    live.run(0.5);
    live.clock.setTempo(101.0);
    live.run(1.5);
    CHECK(bridge.tempoRequests() >= 1);
    CHECK(bridge.transportRequests() == 0);
    live.system.setPluginSession(nullptr);

    FakeBridge silent;
    CHECK(silent.start());
    Rig idle("idle", boxed, silent.port(), false);
    waitFor(*idle.host, []() { return false; }, 1.2);
    CHECK(silent.accepts() == 0);
}

void testLossAndJitter(bool boxed) {
    FakeBridge bridge;
    CHECK(bridge.start());
    Rig rig("loss", boxed, bridge.port());
    if (!rig.provider) {
        return;
    }
    CHECK(rig.active(5.0));

    bridge.edit([](Script& x) { x.lossRate = 0.5; });
    int bad = rig.samplesNotActive(2.5);
    std::printf("link bridge adapter %s: half of the frames lost, %d samples that were not active\n", boxed ? "isolated" : "in process", bad);
    CHECK(bad == 0);
    PluginSyncState s;
    CHECK(rig.state(s) && bridge.wasSent(s.beat));

    bridge.edit([](Script& x) { x.lossRate = 0.0; x.jitterMs = 25.0; });
    bad = rig.samplesNotActive(2.5);
    CHECK(bad == 0);
    double worst = 0.0;
    int samples = 0;
    const double end = now() + 2.0;
    while (now() < end) {
        rig.host->update();
        PluginSyncState x;
        double at = 0.0;
        unsigned long long sequence = 0;
        if (rig.provider->latest(x, at, sequence) && x.status == NVJ_SYNC_ACTIVE) {
            const double estimate = x.beat + x.age * x.bpm / 60.0;
            worst = std::max(worst, std::fabs(estimate - bridge.trueBeat(at)));
            ++samples;
        }
        pause(3);
    }
    std::printf("link bridge adapter %s: 25 ms jitter, worst difference to the bridge timeline %.3f beats over %d samples\n", boxed ? "isolated" : "in process", worst, samples);
    CHECK(samples > (timersFine() ? 100 : 0));
    CHECK(worst < 0.2 || !timersFine());

    bridge.edit([](Script& x) { x.jitterMs = 0.0; x.lossRate = 0.9; });
    rig.host->update();
    waitFor(*rig.host, []() { return false; }, 2.0);
    CHECK(!rig.provider->failed());
    bridge.edit([](Script& x) { x.lossRate = 0.0; x.duplicateEvery = 2; });
    CHECK(rig.active(3.0));
    int replays = 0;
    int backwards = 0;
    double previous = -1e18;
    const double replayEnd = now() + 2.0;
    while (now() < replayEnd) {
        rig.host->update();
        PluginSyncState x;
        if (rig.state(x) && x.status == NVJ_SYNC_ACTIVE) {
            replays += std::fabs(x.beat - kReplayBeat) < 1e-6 ? 1 : 0;
            backwards += x.beat < previous ? 1 : 0;
            previous = x.beat;
        }
        pause(2);
    }
    CHECK(replays == 0);
    CHECK(backwards == 0);
    bridge.edit([](Script& x) { x.duplicateEvery = 0; x.fragment = true; });
    CHECK(rig.samplesNotActive(1.5) <= 40);
    CHECK(rig.state(s) && s.status == NVJ_SYNC_ACTIVE && bridge.wasSent(s.beat));
    bridge.edit([](Script& x) { x.fragment = false; });
}

void testStall(bool boxed) {
    FakeBridge bridge;
    CHECK(bridge.start());
    Rig rig("stall", boxed, bridge.port());
    if (!rig.provider) {
        return;
    }
    CHECK(rig.active(5.0));
    PluginSyncState s;

    const double began = now();
    bridge.edit([](Script& x) { x.blackout = true; });
    double leftAt = 0.0;
    int extrapolated = 0;
    const double end = now() + 1.2;
    while (now() < end) {
        rig.host->update();
        if (rig.state(s)) {
            if (s.status == NVJ_SYNC_ACTIVE) {
                extrapolated += bridge.wasSent(s.beat) ? 0 : 1;
            } else if (leftAt == 0.0) {
                leftAt = now() - began;
                CHECK(s.status == NVJ_SYNC_CONNECTING);
                CHECK(s.flags == 0 && s.beat == 0.0 && s.bpm == 0.0 && s.participants == 0);
            }
        }
        pause(2);
    }
    std::printf("link bridge adapter %s: frames stopped, the state left ACTIVE after %.2f s\n", boxed ? "isolated" : "in process", leftAt);
    CHECK(leftAt > 0.3 && leftAt < 0.8);
    CHECK(extrapolated == 0);
    CHECK(bridge.accepts() == 1);
    bridge.edit([](Script& x) { x.blackout = false; });
    CHECK(rig.active(3.0));
    CHECK(bridge.accepts() == 1);

    bridge.edit([](Script& x) { x.blackout = true; });
    CHECK(rig.notActive(2.0));
    const int hellos = bridge.adapterHellos();
    CHECK(waitFor(*rig.host, [&]() { return bridge.accepts() >= 2; }, 5.0));
    bridge.edit([](Script& x) { x.blackout = false; });
    CHECK(rig.active(5.0));
    CHECK(bridge.adapterHellos() > hellos);
    CHECK(!rig.provider->failed());
}

void testAbortAndReconnect(bool boxed) {
    FakeBridge bridge;
    CHECK(bridge.start());
    Rig rig("abort", boxed, bridge.port());
    if (!rig.provider) {
        return;
    }
    CHECK(rig.active(5.0));

    bridge.dropClient();
    const double began = now();
    CHECK(rig.reaches([](const PluginSyncState& x) { return x.status == NVJ_SYNC_OFFLINE || x.status == NVJ_SYNC_CONNECTING; }, 1.0));
    std::printf("link bridge adapter %s: connection cut, state left ACTIVE after %.3f s\n", boxed ? "isolated" : "in process", now() - began);
    CHECK(rig.active(4.0));
    CHECK(bridge.accepts() == 2);

    for (int i = 0; i < 4; ++i) {
        bridge.dropClient();
        CHECK(rig.notActive(2.0));
        CHECK(rig.active(6.0));
    }
    CHECK(bridge.accepts() == 6);
    CHECK(!rig.provider->failed());

    bridge.closeListener();
    CHECK(rig.notActive(1.5));
    PluginSyncState s;
    CHECK(rig.state(s) && s.status == NVJ_SYNC_OFFLINE);
    CHECK(rig.samplesNotActive(1.5) > minSamples(1.5));
    const double reopened = now();
    CHECK(bridge.reopenListener());
    CHECK(rig.active(6.0));
    std::printf("link bridge adapter %s: bridge came back, ACTIVE again after %.2f s\n", boxed ? "isolated" : "in process", now() - reopened);

    FakeBridge other;
    other.edit([](Script& x) { x.tempo = 141.0; });
    CHECK(other.start());
    CHECK(rig.setPort(other.port()));
    CHECK(rig.reaches([](const PluginSyncState& x) { return x.status == NVJ_SYNC_ACTIVE && std::fabs(x.bpm - 141.0) < 1e-9; }, 6.0));
    CHECK(waitFor(*rig.host, [&]() { return other.accepts() == 1; }, 1.0));
    CHECK(rig.setPort(bridge.port()));
    CHECK(rig.reaches([](const PluginSyncState& x) { return x.status == NVJ_SYNC_ACTIVE && std::fabs(x.bpm - 120.0) < 1e-9; }, 6.0));
    CHECK(!rig.provider->failed());
}

void testProtocolFaults(bool boxed) {
    FakeBridge bridge;
    CHECK(bridge.start());
    Rig rig("faults", boxed, bridge.port());
    if (!rig.provider) {
        return;
    }
    CHECK(rig.active(5.0));

    bridge.edit([](Script& x) { x.headerVersion = 2; });
    bridge.dropClient();
    CHECK(rig.notActive(2.0));
    CHECK(rig.samplesNotActive(1.2) > minSamples(1.2));
    bridge.edit([](Script& x) { x.headerVersion = NVJ_LINK_IPC_VERSION; });
    const double fixedAt = now();
    CHECK(rig.active(8.0));
    std::printf("link bridge adapter %s: protocol version 2 refused, the right version accepted again after %.1f s\n", boxed ? "isolated" : "in process", now() - fixedAt);

    bridge.edit([](Script& x) { x.helloProtocol = 2; });
    bridge.dropClient();
    CHECK(rig.notActive(2.0));
    bridge.edit([](Script& x) { x.helloProtocol = NVJ_LINK_IPC_VERSION; });
    CHECK(rig.active(8.0));

    bridge.edit([](Script& x) { x.silentHello = true; });
    bridge.dropClient();
    CHECK(rig.notActive(2.0));
    const int before = bridge.accepts();
    CHECK(waitFor(*rig.host, [&]() { return bridge.accepts() >= before + 1; }, 4.0));
    bridge.edit([](Script& x) { x.silentHello = false; });
    CHECK(rig.active(8.0));

    bridge.edit([](Script& x) { x.busy = true; });
    bridge.dropClient();
    CHECK(rig.notActive(2.0));
    CHECK(rig.samplesNotActive(1.0) > minSamples(1.0));
    bridge.edit([](Script& x) { x.busy = false; });
    CHECK(rig.active(8.0));

    const int dropsBefore = bridge.accepts();
    bridge.edit([](Script& x) { x.garbageOnce = true; });
    CHECK(rig.notActive(2.0));
    CHECK(rig.active(6.0));
    CHECK(bridge.accepts() > dropsBefore);

    const int oversizeBefore = bridge.accepts();
    bridge.edit([](Script& x) { x.oversizeOnce = true; });
    CHECK(rig.notActive(2.0));
    CHECK(rig.active(6.0));
    CHECK(bridge.accepts() > oversizeBefore);

    bridge.edit([](Script& x) { x.truncateOnce = true; });
    CHECK(rig.notActive(2.0));
    CHECK(!rig.provider->failed());
    bridge.dropClient();
    CHECK(rig.active(8.0));

    bridge.edit([](Script& x) { x.badStatusByte = true; });
    CHECK(rig.notActive(2.0));
    CHECK(!rig.provider->failed());
    bridge.edit([](Script& x) { x.badStatusByte = false; });
    CHECK(rig.active(4.0));
}

void testFlood(bool boxed) {
    FakeBridge bridge;
    CHECK(bridge.start());
    Rig rig("flood", boxed, bridge.port());
    if (!rig.provider) {
        return;
    }
    CHECK(rig.active(5.0));
    const int before = bridge.accepts();
    bridge.edit([](Script& x) { x.flood = true; });
    double worstCall = 0.0;
    bool dropped = false;
    const double end = now() + 3.0;
    while (now() < end) {
        rig.host->update();
        worstCall = std::max(worstCall, rig.provider->lastCallMs());
        if (bridge.clientDrops() >= 1) {
            dropped = true;
        }
        pause(2);
    }
    std::printf("link bridge adapter %s: flood of %llu frames, disconnected: %s, slowest sync call %.2f ms\n", boxed ? "isolated" : "in process", bridge.floodSent(), dropped ? "yes" : "no", worstCall);
    CHECK(dropped);
    CHECK(worstCall < 20.0);
    CHECK(!rig.provider->failed());
    CHECK(rig.provider->running());
    bridge.edit([](Script& x) { x.flood = false; });
    CHECK(rig.active(10.0));
    CHECK(bridge.accepts() > before);
}

void testShutdown(bool boxed) {
    FakeBridge bridge;
    CHECK(bridge.start());
    {
        Rig rig("shutdown", boxed, bridge.port());
        if (!rig.provider) {
            return;
        }
        CHECK(rig.active(5.0));
        bridge.edit([](Script& x) { x.blackout = true; });
        const double begin = now();
        rig.provider->stop();
        rig.host->stopAll();
        const double took = now() - begin;
        std::printf("link bridge adapter %s: stopped with a bridge that does not answer in %.3f s\n", boxed ? "isolated" : "in process", took);
        CHECK(took < 2.0);
        CHECK(!rig.provider->running());
    }
    bridge.edit([](Script& x) { x.blackout = false; });
    const int accepts = bridge.accepts();
    pause(400);
    CHECK(bridge.accepts() == accepts);
}

void testNoBridgeAtAll(bool boxed) {
    int port = 0;
    {
        FakeBridge probe;
        CHECK(probe.start());
        port = probe.port();
    }
    Rig rig("nobridge", boxed, port);
    if (!rig.provider) {
        return;
    }
    CHECK(rig.provider != nullptr);
    CHECK(rig.reaches([](const PluginSyncState& x) { return x.status == NVJ_SYNC_OFFLINE; }, 3.0));
    CHECK(rig.samplesNotActive(1.5) > minSamples(1.5));
    PluginSyncState s;
    CHECK(rig.state(s) && s.flags == 0 && s.participants == 0 && s.bpm == 0.0 && s.beat == 0.0);
    FakeBridge late;
    CHECK(late.start(port));
    CHECK(rig.active(8.0));
    CHECK(!rig.provider->failed());
}

class RecordingSession : public LinkSession {
public:
    void setEnabled(bool enabled) override { enabled_ = enabled; }
    void setStartStopSync(bool enabled) override { startStop_ = enabled; }
    LinkSample sample(double quantum) override {
        LinkSample out;
        out.valid = enabled_;
        out.peers = 1;
        out.time = now_;
        out.bpm = bpm;
        out.phase = std::fmod(beat, quantum);
        out.playing = playing;
        return out;
    }
    void requestTempo(double) override { ++tempoRequests; }
    void requestPlaying(bool) override { ++transportRequests; }

    double now_ = 0.0;
    double bpm = 120.0;
    double beat = 0.0;
    bool playing = true;
    int tempoRequests = 0;
    int transportRequests = 0;

private:
    bool enabled_ = false;
    bool startStop_ = false;
};

void runLinkAndPlugin(SyncSystem& system, BeatClock& clock, RecordingSession& link, RecordingSession& plugin, SyncConfig config, double seconds, double& t) {
    system.configure(config);
    const int steps = static_cast<int>(seconds / 0.01);
    for (int i = 0; i < steps; ++i) {
        t += 0.01;
        link.now_ = t;
        plugin.now_ = t;
        link.beat += 0.01 * link.bpm / 60.0;
        plugin.beat += 0.01 * plugin.bpm / 60.0;
        system.configure(config);
        system.update(0.01, {}, clock, t);
        clock.advance(0.01, true);
    }
}

void testLinkAndPluginExclusion() {
    SyncConfig sending;
    sending.mode = SyncMode::Manual;
    sending.link = true;
    sending.plugin = true;
    sending.linkSendTempo = true;
    sending.linkStartStop = true;
    sending.pluginSendTempo = true;
    sending.pluginStartStop = true;
    {
        SyncSystem system;
        BeatClock clock;
        auto link = std::make_unique<RecordingSession>();
        auto plugin = std::make_unique<RecordingSession>();
        RecordingSession* linkRaw = link.get();
        RecordingSession* pluginRaw = plugin.get();
        system.setLinkSession(std::move(link));
        system.setPluginSession(std::move(plugin));
        double t = 1.0;
        clock.setTempo(100.0);
        runLinkAndPlugin(system, clock, *linkRaw, *pluginRaw, sending, 1.0, t);
        CHECK(system.sendingLocked());
        clock.setTempo(111.0);
        runLinkAndPlugin(system, clock, *linkRaw, *pluginRaw, sending, 2.0, t);
        clock.setTempo(93.0);
        runLinkAndPlugin(system, clock, *linkRaw, *pluginRaw, sending, 2.0, t);
        CHECK(linkRaw->tempoRequests == 0 && pluginRaw->tempoRequests == 0);
        CHECK(linkRaw->transportRequests == 0 && pluginRaw->transportRequests == 0);

        SyncConfig linkOnly = sending;
        linkOnly.plugin = false;
        clock.setTempo(101.0);
        runLinkAndPlugin(system, clock, *linkRaw, *pluginRaw, linkOnly, 2.0, t);
        CHECK(!system.sendingLocked());
        CHECK(linkRaw->tempoRequests >= 1);
        CHECK(pluginRaw->tempoRequests == 0);

        SyncConfig both = sending;
        const int linkBefore = linkRaw->tempoRequests;
        clock.setTempo(88.0);
        runLinkAndPlugin(system, clock, *linkRaw, *pluginRaw, both, 2.0, t);
        CHECK(system.sendingLocked());
        CHECK(linkRaw->tempoRequests == linkBefore);
        CHECK(pluginRaw->tempoRequests == 0);

        SyncConfig pluginOnly = sending;
        pluginOnly.link = false;
        clock.setTempo(131.0);
        runLinkAndPlugin(system, clock, *linkRaw, *pluginRaw, pluginOnly, 2.0, t);
        CHECK(!system.sendingLocked());
        CHECK(pluginRaw->tempoRequests >= 1);
        CHECK(linkRaw->tempoRequests == linkBefore);
    }
    {
        SyncSystem system;
        BeatClock clock;
        auto link = std::make_unique<RecordingSession>();
        RecordingSession* linkRaw = link.get();
        RecordingSession pluginUnused;
        system.setLinkSession(std::move(link));
        double t = 1.0;
        clock.setTempo(100.0);
        runLinkAndPlugin(system, clock, *linkRaw, pluginUnused, sending, 1.0, t);
        CHECK(!system.sendingLocked());
        clock.setTempo(115.0);
        runLinkAndPlugin(system, clock, *linkRaw, pluginUnused, sending, 2.0, t);
        CHECK(linkRaw->tempoRequests >= 1);
    }
    {
        SyncSystem system;
        BeatClock clock;
        auto plugin = std::make_unique<RecordingSession>();
        RecordingSession* pluginRaw = plugin.get();
        RecordingSession linkUnused;
        system.setPluginSession(std::move(plugin));
        SyncConfig pluginOnly = sending;
        pluginOnly.link = false;
        double t = 1.0;
        clock.setTempo(100.0);
        runLinkAndPlugin(system, clock, linkUnused, *pluginRaw, pluginOnly, 1.0, t);
        CHECK(!system.sendingLocked());
        clock.setTempo(115.0);
        runLinkAndPlugin(system, clock, linkUnused, *pluginRaw, pluginOnly, 2.0, t);
        CHECK(pluginRaw->tempoRequests >= 1);
    }
    {
        SyncSystem system;
        BeatClock clock;
        auto link = std::make_unique<RecordingSession>();
        auto plugin = std::make_unique<RecordingSession>();
        RecordingSession* linkRaw = link.get();
        RecordingSession* pluginRaw = plugin.get();
        system.setLinkSession(std::move(link));
        system.setPluginSession(std::move(plugin));
        SyncConfig readOnly;
        readOnly.mode = SyncMode::Auto;
        readOnly.link = true;
        readOnly.plugin = true;
        double t = 1.0;
        clock.setTempo(100.0);
        linkRaw->bpm = 120.0;
        pluginRaw->bpm = 120.0;
        runLinkAndPlugin(system, clock, *linkRaw, *pluginRaw, readOnly, 6.0, t);
        CHECK(system.sendingLocked());
        CHECK(clock.active() == SyncSource::Plugin);
        CHECK(std::fabs(clock.bpm() - 120.0) < 0.5);
        CHECK(linkRaw->tempoRequests == 0 && pluginRaw->tempoRequests == 0);
    }
}

void testManifestFile() {
    std::ifstream file(NVJ_LINK_ADAPTER_MANIFEST, std::ios::binary);
    CHECK(file.good());
    std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    const PluginEntry entry = parseManifest(text, fs::path(NVJ_LINK_ADAPTER).parent_path(), 1, kPluginApiMinor, pluginPlatformKey());
    if (entry.problem != PluginProblem::None) {
        std::fprintf(stderr, "manifest: %s\n", entry.detail.c_str());
    }
    CHECK(entry.problem == PluginProblem::None);
    CHECK(entry.manifest.id == kPluginId);
    CHECK(entry.manifest.category == "sync.provider");
    CHECK(!entry.manifest.library.empty());
    bool hasSync = false;
    for (const std::string& name : entry.manifest.requiredCapabilities) {
        hasSync = hasSync || name == "source.sync";
    }
    CHECK(hasSync);
    CHECK(NVJ_LINK_IPC_DEFAULT_PORT >= 1024 && NVJ_LINK_IPC_DEFAULT_PORT <= 65535);
}

long long epochMilliseconds() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

int runLive(int port, double followSeconds, double changedTempo, double sendTempo, bool boxed) {
    Rig rig("live", boxed, port);
    if (rig.provider == nullptr) {
        return 1;
    }
    LiveRig live(rig);
    live.config.pluginStartStop = true;
    bool ok = true;
    const double start = now();
    auto report = [&](const char* tag) {
        PluginSyncState s;
        rig.state(s);
        std::printf("live %s t=%lld phase=%.4f bpm=%.3f source=%d status=%u participants=%u playing=%d paused=%d flags=%u\n", tag, epochMilliseconds(), std::fmod(std::max(0.0, live.clock.beat()), 4.0), live.clock.bpm(), static_cast<int>(live.clock.active()), s.status, s.participants, s.playing != 0u ? 1 : 0, live.paused ? 1 : 0, s.flags);
        std::fflush(stdout);
    };
    const bool locked = live.until([&]() { return live.clock.active() == SyncSource::Plugin && live.clock.locked(); }, 25.0);
    std::printf("live locked=%d after %.2f s\n", locked ? 1 : 0, now() - start);
    ok = ok && locked;
    double nextReport = now();
    bool sawChange = changedTempo <= 0.0;
    const double followEnd = now() + followSeconds;
    while (now() < followEnd) {
        live.step();
        if (now() >= nextReport) {
            report("follow");
            nextReport += 0.5;
        }
        if (!sawChange && std::fabs(live.clock.bpm() - changedTempo) < 0.5) {
            sawChange = true;
            std::printf("live tempo change followed to %.3f at t=%lld\n", live.clock.bpm(), epochMilliseconds());
        }
    }
    ok = ok && sawChange;
    if (sendTempo > 0.0) {
        live.config.mode = SyncMode::Manual;
        live.config.pluginSendTempo = true;
        live.run(0.6);
        live.clock.setTempo(sendTempo);
        std::printf("live tempo %.1f requested at t=%lld\n", sendTempo, epochMilliseconds());
        const double sendEnd = now() + 6.0;
        while (now() < sendEnd) {
            live.step();
            if (now() >= nextReport) {
                report("sent");
                nextReport += 0.5;
            }
        }
    }
    std::printf("live result %s\n", ok ? "ok" : "failed");
    live.system.setPluginSession(nullptr);
    return ok ? 0 : 1;
}

long long epochMicroseconds() {
    return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

struct ScriptedInput {
    std::mutex mutex;
    std::vector<std::string> lines;
    std::atomic<bool> closed{false};

    bool pop(std::string& line) {
        std::lock_guard<std::mutex> lock(mutex);
        if (lines.empty()) {
            return false;
        }
        line = lines.front();
        lines.erase(lines.begin());
        return true;
    }
};

int runScripted(int port, bool boxed) {
    Rig rig("scripted", boxed, port);
    if (rig.provider == nullptr) {
        return 1;
    }
    LiveRig live(rig);
    ScriptedInput input;
    std::thread reader([&]() {
        char buffer[256];
        while (std::fgets(buffer, sizeof(buffer), stdin) != nullptr) {
            std::lock_guard<std::mutex> lock(input.mutex);
            input.lines.push_back(buffer);
        }
        input.closed = true;
    });
    reader.detach();
    bool quit = false;
    long long nextPrint = 0;
    while (!quit) {
        live.step();
        std::string line;
        while (input.pop(line)) {
            char verb[32] = {0};
            char word[32] = {0};
            double value = 0.0;
            const int parts = std::sscanf(line.c_str(), "%31s %31s", verb, word);
            std::sscanf(line.c_str(), "%*s %lf", &value);
            const std::string command = verb;
            const std::string argument = parts >= 2 ? word : "";
            if (command == "mode") {
                live.config.mode = argument == "manual" ? SyncMode::Manual : argument == "plugin" ? SyncMode::Plugin : SyncMode::Auto;
            } else if (command == "sendtempo") {
                live.config.pluginSendTempo = value != 0.0;
            } else if (command == "startstop") {
                live.config.pluginStartStop = value != 0.0;
            } else if (command == "tempo") {
                live.clock.setTempo(value);
            } else if (command == "play") {
                live.paused = value == 0.0;
            } else if (command == "quantum") {
                live.config.pluginQuantum = static_cast<int>(value);
            } else if (command == "quit") {
                quit = true;
            }
            std::printf("nvj-cmd t_us=%lld %s", epochMicroseconds(), line.c_str());
            if (line.empty() || line.back() != '\n') {
                std::printf("\n");
            }
            std::fflush(stdout);
        }
        if (input.closed.load()) {
            quit = true;
        }
        const long long t = epochMicroseconds();
        if (t >= nextPrint) {
            nextPrint = t + 20000;
            PluginSyncState s;
            const bool have = rig.state(s);
            std::printf("nvj t_us=%lld phase=%.4f bpm=%.3f src=%d locked=%d status=%u have=%d flags=%u participants=%u pluginBpm=%.3f pluginBeat=%.4f age=%.4f playing=%d paused=%d\n", t,
                std::fmod(std::max(0.0, live.clock.beat()), 4.0), live.clock.bpm(), static_cast<int>(live.clock.active()), live.clock.locked() ? 1 : 0, have ? s.status : 99u, have ? 1 : 0, have ? s.flags : 0u,
                have ? s.participants : 0u, have ? s.bpm : 0.0, have ? s.beat : 0.0, have ? s.age : 0.0, have && s.playing != 0u ? 1 : 0, live.paused ? 1 : 0);
            std::fflush(stdout);
        }
    }
    live.system.setPluginSession(nullptr);
    std::printf("nvj-end\n");
    return 0;
}

void runMode(bool boxed) {
    testNormalStream(boxed);
    testAccessToken(boxed);
    testCapabilityMasks(boxed);
    testClockEndToEnd(boxed);
    testDefaultsSendNothing(boxed);
    testLossAndJitter(boxed);
    testStall(boxed);
    testAbortAndReconnect(boxed);
    testProtocolFaults(boxed);
    testFlood(boxed);
    testShutdown(boxed);
    testNoBridgeAtAll(boxed);
}

}

int main(int argc, char** argv) {
    if (nvj::worker::isWorkerCommand(argc, argv)) {
        return nvj::worker::runPluginWorker(argc, argv);
    }
    const std::string mode = argc >= 2 ? argv[1] : "--plain";
    if (mode == "--live" && argc >= 5) {
        const bool boxed = argc >= 7 && std::string(argv[6]) == "isolated";
        return runLive(std::atoi(argv[2]), std::atof(argv[3]), std::atof(argv[4]), argc >= 6 ? std::atof(argv[5]) : 0.0, boxed);
    }
    if (mode == "--real" && argc >= 3) {
        const bool boxed = argc >= 4 && std::string(argv[3]) == "isolated";
        return runScripted(std::atoi(argv[2]), boxed);
    }
    if (mode == "--plain") {
        testCodec();
        testManifestFile();
        testLinkAndPluginExclusion();
        runMode(false);
    } else if (mode == "--isolated") {
        runMode(true);
    } else if (mode == "--fast") {
        testCodec();
        testManifestFile();
        testLinkAndPluginExclusion();
    } else {
        std::fprintf(stderr, "usage: nvj_link_bridge_tests [--plain|--isolated|--fast|--live PORT FOLLOW_SECONDS CHANGED_TEMPO [SEND_TEMPO [plain|isolated]]|--real PORT [plain|isolated]]\n");
        return 2;
    }
    return testing::finish();
}
