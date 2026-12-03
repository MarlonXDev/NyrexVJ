#include "check.hpp"

#include "control/plugin_sync_session.hpp"
#include "control/sync_system.hpp"
#include "core/beat_clock.hpp"
#include "core/plugin_config.hpp"
#include "core/plugin_host.hpp"
#include "core/plugin_manifest.hpp"
#include "core/plugin_worker.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

namespace {

using namespace nvj;
namespace fs = std::filesystem;

constexpr double kFrame = 1.0 / 60.0;
constexpr double kQuantum = 4.0;
constexpr double kPhaseLimit = 0.01;
constexpr double kStepPhaseLimit = 0.02;
constexpr double kFallbackLimit = 2.0;
constexpr int kSkipCode = 77;

int gSkipped = 0;
int gRan = 0;

double mono() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void sleepFor(double seconds) {
    std::this_thread::sleep_for(std::chrono::duration<double>(seconds));
}

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

double circular(double a, double b, double modulus) {
    double d = std::fmod(a - b, modulus);
    if (d < 0.0) {
        d += modulus;
    }
    return std::min(d, modulus - d);
}

double percentile(std::vector<double> values, double fraction) {
    if (values.empty()) {
        return 0.0;
    }
    std::sort(values.begin(), values.end());
    return values[std::min(values.size() - 1, static_cast<size_t>(fraction * static_cast<double>(values.size())))];
}

struct Calm {
    bool ok = false;
    double p95 = 0.0;
    double worst = 0.0;
};

Calm probeScheduler() {
    std::vector<double> late;
    for (int i = 0; i < 120; ++i) {
        const double begin = mono();
        sleepFor(0.005);
        late.push_back(mono() - begin - 0.005);
    }
    Calm calm;
    calm.p95 = percentile(late, 0.95);
    calm.worst = percentile(late, 1.0);
    calm.ok = calm.p95 < 0.004 && calm.worst < 0.040 && std::getenv("NVJ_PEER_TEST_SKIP") == nullptr;
    return calm;
}

fs::path freshDir(const std::string& name) {
    const fs::path dir = fs::temp_directory_path() / ("nvj_plugin_peer_" + std::to_string(static_cast<long>(getpid())) + "_" + name);
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    return dir;
}

bool copyText(const fs::path& from, const fs::path& to) {
    std::ifstream in(from, std::ios::binary);
    if (!in) {
        return false;
    }
    std::ostringstream buffer;
    buffer << in.rdbuf();
    std::ofstream out(to, std::ios::binary | std::ios::trunc);
    out << buffer.str();
    return static_cast<bool>(out);
}

bool waitHost(PluginHost& host, const std::function<bool()>& done, double seconds) {
    const double end = mono() + seconds;
    while (mono() < end) {
        host.update();
        if (done()) {
            return true;
        }
        sleepFor(0.002);
    }
    host.update();
    return done();
}

struct Timeline {
    bool valid = false;
    double ref = 0.0;
    double beat = 0.0;
    double bpm = 0.0;
    double rate = 1.0;
    bool playing = true;

    double truth(double t) const {
        return beat + (t - ref) * bpm * rate / 60.0;
    }
};

class PeerProcess {
public:
    PeerProcess() = default;
    PeerProcess(const PeerProcess&) = delete;
    PeerProcess& operator=(const PeerProcess&) = delete;
    ~PeerProcess() { terminate(); }

    bool start(const std::vector<std::string>& options) {
        terminate();
        timeline = Timeline();
        line_.clear();
        int toPeer[2];
        int fromPeer[2];
        if (pipe(toPeer) != 0 || pipe(fromPeer) != 0) {
            return false;
        }
        posix_spawn_file_actions_t actions;
        posix_spawn_file_actions_init(&actions);
        posix_spawn_file_actions_adddup2(&actions, toPeer[0], STDIN_FILENO);
        posix_spawn_file_actions_adddup2(&actions, fromPeer[1], STDOUT_FILENO);
        posix_spawn_file_actions_addclose(&actions, toPeer[0]);
        posix_spawn_file_actions_addclose(&actions, toPeer[1]);
        posix_spawn_file_actions_addclose(&actions, fromPeer[0]);
        posix_spawn_file_actions_addclose(&actions, fromPeer[1]);
        std::vector<std::string> storage;
        storage.push_back(NVJ_PEER_SIM);
        for (const std::string& option : options) {
            storage.push_back(option);
        }
        std::vector<char*> argv;
        for (std::string& item : storage) {
            argv.push_back(item.data());
        }
        argv.push_back(nullptr);
        pid_t child = 0;
        const int rc = posix_spawn(&child, NVJ_PEER_SIM, &actions, nullptr, argv.data(), environ);
        posix_spawn_file_actions_destroy(&actions);
        close(toPeer[0]);
        close(fromPeer[1]);
        if (rc != 0) {
            close(toPeer[1]);
            close(fromPeer[0]);
            return false;
        }
        pid = child;
        in_ = toPeer[1];
        out_ = fromPeer[0];
        fcntl(in_, F_SETFD, FD_CLOEXEC);
        fcntl(out_, F_SETFD, FD_CLOEXEC);
        fcntl(out_, F_SETFL, fcntl(out_, F_GETFL) | O_NONBLOCK);
        const double end = mono() + 3.0;
        while (mono() < end && (port == 0 || !timeline.valid)) {
            pump();
            sleepFor(0.002);
        }
        return port != 0 && timeline.valid;
    }

    void pump() {
        if (out_ < 0) {
            return;
        }
        char buffer[512];
        for (;;) {
            const ssize_t n = read(out_, buffer, sizeof(buffer));
            if (n <= 0) {
                break;
            }
            line_.append(buffer, static_cast<size_t>(n));
        }
        size_t newline = 0;
        while ((newline = line_.find('\n')) != std::string::npos) {
            parse(line_.substr(0, newline));
            line_.erase(0, newline + 1);
        }
    }

    void command(const std::string& text) {
        if (in_ >= 0) {
            const std::string line = text + "\n";
            const ssize_t ignored = write(in_, line.data(), line.size());
            (void)ignored;
        }
    }

    void signalPeer(int number) {
        if (pid > 0) {
            kill(pid, number);
        }
    }

    void terminate() {
        if (pid > 0) {
            kill(pid, SIGCONT);
            kill(pid, SIGKILL);
            int status = 0;
            waitpid(pid, &status, 0);
            pid = 0;
        }
        if (in_ >= 0) {
            close(in_);
            in_ = -1;
        }
        if (out_ >= 0) {
            close(out_);
            out_ = -1;
        }
        port = 0;
    }

    pid_t pid = 0;
    int port = 0;
    Timeline timeline;
    unsigned long long updates = 0;

private:
    void parse(const std::string& text) {
        std::istringstream words(text);
        std::string head;
        words >> head;
        if (head == "ready") {
            int pidValue = 0;
            words >> port >> pidValue;
        } else if (head == "timeline") {
            unsigned long long refNs = 0;
            int playing = 1;
            Timeline next;
            words >> refNs >> next.beat >> next.bpm >> next.rate >> playing;
            if (words) {
                next.ref = static_cast<double>(refNs) * 1.0e-9;
                next.playing = playing != 0;
                next.valid = true;
                timeline = next;
                ++updates;
            }
        }
    }

    int in_ = -1;
    int out_ = -1;
    std::string line_;
};

struct Rig {
    PluginHost& host;
    PeerProcess& peer;
    std::shared_ptr<SyncProvider> provider;
    SyncSystem system;
    BeatClock clock;
    SyncConfig config;
    double last = mono();
    double nextFrame = mono();
    bool paused = false;
    bool everPaused = false;
    bool collecting = false;
    double largestStep = 0.0;
    unsigned long long collectedFrames = 0;
    unsigned long long dropouts = 0;
    std::vector<double> errors;

    Rig(PluginHost& owner, PeerProcess& other, std::shared_ptr<SyncProvider> source) : host(owner), peer(other), provider(std::move(source)) {
        system.setPluginSession(std::make_unique<PluginSyncSession>(provider));
        config.mode = SyncMode::Auto;
        config.plugin = true;
        config.pluginQuantum = static_cast<int>(kQuantum);
    }

    bool following() const {
        return clock.active() == SyncSource::Plugin;
    }

    void step() {
        std::this_thread::sleep_until(std::chrono::steady_clock::time_point(std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(nextFrame))));
        const double t = mono();
        const double dt = std::min(t - last, 0.1);
        last = t;
        nextFrame += kFrame;
        if (nextFrame < t - 0.1) {
            nextFrame = t + kFrame;
        }
        host.update();
        peer.pump();
        system.configure(config);
        system.update(dt, {}, clock, t);
        bool playing = !paused;
        if (system.syncTransport(playing)) {
            paused = !playing;
        }
        everPaused = everPaused || paused;
        const double before = clock.beat();
        clock.advance(dt, !paused);
        if (collecting) {
            ++collectedFrames;
            if (!following()) {
                ++dropouts;
            } else if (peer.timeline.valid) {
                errors.push_back(circular(clock.beat(), peer.timeline.truth(t + dt), kQuantum));
            }
            largestStep = std::max(largestStep, std::fabs(clock.beat() - before - dt * clock.bpm() / 60.0));
        }
    }

    double until(const std::function<bool()>& done, double seconds) {
        const double begin = mono();
        const double end = begin + seconds;
        while (mono() < end) {
            step();
            if (done()) {
                return mono() - begin;
            }
        }
        return done() ? mono() - begin : -1.0;
    }

    void run(double seconds) {
        until([]() { return false; }, seconds);
    }

    void measure(double seconds) {
        errors.clear();
        largestStep = 0.0;
        collectedFrames = 0;
        dropouts = 0;
        collecting = true;
        run(seconds);
        collecting = false;
    }

    double p95() const {
        return percentile(errors, 0.95);
    }
};

struct Env {
    fs::path dir;
    std::unique_ptr<PluginHost> host;
    std::shared_ptr<SyncProvider> provider;
    PeerProcess peer;
    bool boxed = false;
    std::unique_ptr<Rig> rig;
    std::string problem;

    bool open(const std::string& name, bool isolatedMode, const std::vector<std::string>& peerOptions) {
        boxed = isolatedMode;
        dir = freshDir(name);
        const fs::path folder = pluginsFolder(dir) / "net";
        std::error_code ec;
        fs::create_directories(folder, ec);
        fs::copy_file(NVJ_PLUGIN_NET_SYNC, folder / "nyrexvj_net_sync.so", fs::copy_options::overwrite_existing, ec);
        if (ec || !copyText(NVJ_PLUGIN_NET_SYNC_MANIFEST, folder / "plugin.json")) {
            problem = "could not install the plugin";
            return false;
        }
        PluginConfig config = readPluginConfig(dir);
        config.setEnabled("test-net-sync", true);
        if (boxed) {
            config.setIsolated("test-net-sync", true);
        }
        writePluginConfig(dir, config);
        PluginLimits limits;
        limits.workerBackoff = 0.01;
        host = std::make_unique<PluginHost>(dir, true, limits);
        const bool loaded = waitHost(*host, [&]() {
            const PluginInfo* info = host->find("test-net-sync");
            return info != nullptr && info->state == PluginState::Loaded;
        }, 6.0);
        if (!loaded) {
            const PluginInfo* info = host->find("test-net-sync");
            problem = "the plugin did not load: " + (info != nullptr ? info->message : std::string("not found"));
            return false;
        }
        std::string error;
        provider = host->openSyncProvider("test-net-sync/peer", error);
        if (!provider) {
            problem = "no sync provider: " + error;
            return false;
        }
        if (!peer.start(peerOptions)) {
            problem = "the peer did not start";
            return false;
        }
        rig = std::make_unique<Rig>(*host, peer, provider);
        return pointAtPeer();
    }

    bool pointAtPeer() {
        PluginValue value;
        value.number = static_cast<double>(peer.port);
        return host->setTypedParameter("test-net-sync/peer", "port", value);
    }

    bool restartPeer(const std::vector<std::string>& options) {
        if (!peer.start(options)) {
            problem = "the peer did not restart";
            return false;
        }
        return pointAtPeer();
    }

    void close() {
        if (rig) {
            rig->system.setPluginSession(nullptr);
        }
        if (provider) {
            provider->stop();
        }
        if (host) {
            host->stopAll();
        }
        peer.terminate();
        std::error_code ec;
        fs::remove_all(dir, ec);
    }
};

std::vector<pid_t> workerProcesses() {
    std::vector<pid_t> found;
    const long me = static_cast<long>(getpid());
    std::error_code ec;
    for (const fs::directory_entry& entry : fs::directory_iterator("/proc", ec)) {
        const std::string name = entry.path().filename().string();
        if (name.empty() || !std::all_of(name.begin(), name.end(), [](char c) { return c >= '0' && c <= '9'; })) {
            continue;
        }
        std::ifstream stat(entry.path() / "stat");
        std::string text;
        std::getline(stat, text);
        const size_t close = text.rfind(')');
        if (close == std::string::npos) {
            continue;
        }
        std::istringstream rest(text.substr(close + 2));
        std::string state;
        long parent = 0;
        rest >> state >> parent;
        if (parent != me || state == "Z") {
            continue;
        }
        std::ifstream cmdline(entry.path() / "cmdline", std::ios::binary);
        std::ostringstream all;
        all << cmdline.rdbuf();
        if (contains(all.str(), "--plugin-worker")) {
            found.push_back(static_cast<pid_t>(std::strtol(name.c_str(), nullptr, 10)));
        }
    }
    return found;
}

std::vector<std::string> steadyPeer() {
    return {"--bpm", "120", "--beat0", "0.37", "--seed", "3", "--ack-ms", "150"};
}

void report(const char* mode, const char* what, const std::string& text) {
    std::printf("[%s] %s: %s\n", mode, what, text.c_str());
}

std::string number(double value, int digits = 3) {
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%.*f", digits, value);
    return buffer;
}

void lockAndAccuracy(Env& env, const char* mode) {
    Rig& rig = *env.rig;
    const double toLock = rig.until([&]() { return rig.following() && rig.clock.locked(); }, 8.0);
    report(mode, "P1 time to lock", toLock < 0.0 ? "not locked" : number(toLock) + " s");
    CHECK(toLock >= 0.0);
    CHECK(std::fabs(rig.clock.bpm() - 120.0) < 0.3);
    rig.run(1.5);
    rig.measure(4.0);
    const double p95 = rig.p95();
    report(mode, "P1 phase error against the peer", "p95 " + number(p95, 4) + " beats, largest " + number(percentile(rig.errors, 1.0), 4) + ", " + std::to_string(rig.errors.size()) + " frames");
    CHECK(rig.errors.size() > 150);
    CHECK(p95 < kPhaseLimit);
    CHECK(rig.dropouts == 0);
    CHECK(rig.system.pluginTracker().jumps() == 0);
}

void tempoSteps(Env& env, const char* mode) {
    Rig& rig = *env.rig;
    for (double target : {90.0, 140.0, 120.0}) {
        env.peer.command("tempo " + number(target, 1));
        const double took = rig.until([&]() { return std::fabs(rig.clock.bpm() - target) < 0.5 && rig.following(); }, 3.0);
        report(mode, ("P2 tempo to " + number(target, 0) + " BPM").c_str(), took < 0.0 ? "not followed" : number(took) + " s");
        CHECK(took >= 0.0 && took < 1.0);
        rig.run(0.5);
        rig.measure(1.0);
        report(mode, "P2 phase error after the step", "p95 " + number(rig.p95(), 4) + " beats");
        CHECK(rig.p95() < kStepPhaseLimit);
    }
}

void transportBothWays(Env& env, const char* mode) {
    Rig& rig = *env.rig;
    rig.config.pluginStartStop = true;
    rig.run(0.3);
    CHECK(!rig.paused);
    env.peer.command("play 0");
    CHECK(rig.until([&]() { return rig.paused; }, 2.0) >= 0.0);
    env.peer.command("play 1");
    CHECK(rig.until([&]() { return !rig.paused; }, 2.0) >= 0.0);

    rig.paused = true;
    const double pauseTook = rig.until([&]() { return !env.peer.timeline.playing; }, 3.0);
    report(mode, "P3 pause reaches the peer", pauseTook < 0.0 ? "never" : number(pauseTook) + " s (the peer answers after 150 ms)");
    CHECK(pauseTook >= 0.0);
    CHECK(rig.paused);
    rig.paused = false;
    CHECK(rig.until([&]() { return env.peer.timeline.playing; }, 3.0) >= 0.0);

    rig.paused = true;
    rig.run(0.1);
    rig.paused = false;
    rig.run(2.0);
    report(mode, "P3 pause and play within 100 ms", std::string("host ") + (rig.paused ? "paused" : "playing") + ", peer " + (env.peer.timeline.playing ? "playing" : "paused"));
    CHECK(!rig.paused);
    CHECK(env.peer.timeline.playing);

    rig.config.pluginStartStop = false;
    rig.config.mode = SyncMode::Manual;
    rig.config.pluginSendTempo = true;
    rig.clock.setTempo(111.0);
    const double sent = rig.until([&]() { return std::fabs(env.peer.timeline.bpm - 111.0) < 0.001; }, 4.0);
    report(mode, "P3 host tempo reaches the peer", sent < 0.0 ? "never" : number(sent) + " s");
    CHECK(sent >= 0.0);
    rig.config.pluginSendTempo = false;
    rig.config.mode = SyncMode::Auto;
    CHECK(rig.until([&]() { return rig.following() && std::fabs(rig.clock.bpm() - 111.0) < 0.5; }, 4.0) >= 0.0);
}

void stopAndContinue(Env& env, const char* mode) {
    Rig& rig = *env.rig;
    env.peer.command("tempo 120");
    rig.until([&]() { return rig.following() && std::fabs(rig.clock.bpm() - 120.0) < 0.5; }, 3.0);
    rig.run(1.0);
    env.peer.signalPeer(SIGSTOP);
    const double stopped = mono();
    const double fell = rig.until([&]() { return !rig.following(); }, 4.0);
    report(mode, "P4 fallback after the peer stopped", fell < 0.0 ? "no fallback" : number(mono() - stopped) + " s");
    CHECK(fell >= 0.0 && mono() - stopped <= kFallbackLimit);
    const double tempoInFallback = rig.clock.bpm();
    CHECK(tempoInFallback > 119.0 && tempoInFallback < 121.0);
    while (mono() - stopped < 3.0) {
        rig.step();
    }
    env.peer.signalPeer(SIGCONT);
    const double resumed = mono();
    rig.errors.clear();
    rig.largestStep = 0.0;
    rig.collecting = true;
    const double back = rig.until([&]() { return rig.following(); }, 4.0);
    report(mode, "P4 return after the peer continued", back < 0.0 ? "not back" : number(mono() - resumed) + " s");
    CHECK(back >= 0.0 && mono() - resumed <= kFallbackLimit);
    rig.run(1.0);
    rig.collecting = false;
    report(mode, "P4 largest clock step around the return", number(rig.largestStep, 4) + " beats");
    CHECK(rig.largestStep < 0.05);
    rig.measure(1.5);
    report(mode, "P4 phase error after the return", "p95 " + number(rig.p95(), 4) + " beats");
    CHECK(rig.p95() < kPhaseLimit);
}

void killAndRestartPeer(Env& env, const char* mode) {
    Rig& rig = *env.rig;
    env.peer.terminate();
    const double killed = mono();
    const double fell = rig.until([&]() { return !rig.following(); }, 4.0);
    report(mode, "P5 fallback after the peer was killed", fell < 0.0 ? "no fallback" : number(mono() - killed) + " s");
    CHECK(fell >= 0.0 && mono() - killed <= kFallbackLimit);
    CHECK(rig.clock.bpm() > 119.0 && rig.clock.bpm() < 121.0);
    CHECK(env.restartPeer({"--bpm", "100", "--beat0", "2.2", "--seed", "4"}));
    const double begin = mono();
    const double back = rig.until([&]() { return rig.following() && std::fabs(rig.clock.bpm() - 100.0) < 0.5 && rig.clock.locked(); }, 8.0);
    report(mode, "P5 new peer followed and locked", back < 0.0 ? "not followed" : number(mono() - begin) + " s");
    CHECK(back >= 0.0);
    rig.measure(1.5);
    report(mode, "P5 phase error against the new peer", "p95 " + number(rig.p95(), 4) + " beats");
    CHECK(rig.p95() < kPhaseLimit);
}

void lossJitterDuplicates(Env& env, const char* mode) {
    Rig& rig = *env.rig;
    CHECK(env.restartPeer({"--bpm", "128", "--beat0", "1.1", "--seed", "7", "--loss", "0.2", "--jitter-ms", "20", "--dup", "0.2"}));
    const double took = rig.until([&]() { return rig.following() && std::fabs(rig.clock.bpm() - 128.0) < 0.5 && rig.clock.locked(); }, 8.0);
    report(mode, "P6 lock with 20 percent loss, 20 ms jitter and duplicates", took < 0.0 ? "not locked" : number(took) + " s");
    CHECK(took >= 0.0);
    rig.run(1.0);
    rig.measure(5.0);
    report(mode, "P6 phase error", "p95 " + number(rig.p95(), 4) + " beats, largest " + number(percentile(rig.errors, 1.0), 4) + ", dropouts " + std::to_string(rig.dropouts));
    CHECK(rig.errors.size() > 150);
    CHECK(rig.p95() < kPhaseLimit);
    CHECK(rig.dropouts == 0);
}

void workerKilled(Env& env, const char* mode) {
    Rig& rig = *env.rig;
    CHECK(env.restartPeer({"--bpm", "120", "--beat0", "0.37", "--seed", "5", "--ack-ms", "100"}));
    CHECK(rig.until([&]() { return rig.following() && rig.clock.locked(); }, 8.0) >= 0.0);
    const std::vector<pid_t> workers = workerProcesses();
    CHECK(!workers.empty());
    if (workers.empty()) {
        return;
    }
    const unsigned before = rig.provider->restarts();
    for (pid_t pid : workers) {
        kill(pid, SIGKILL);
    }
    const double killed = mono();
    CHECK(rig.until([&]() { return rig.provider->restarts() > before; }, 4.0) >= 0.0);
    const double back = rig.until([&]() { return rig.following() && rig.clock.locked(); }, 8.0);
    report(mode, "P7 the plugin process was killed, source back after", back < 0.0 ? "never" : number(mono() - killed) + " s, restarts " + std::to_string(rig.provider->restarts()));
    CHECK(back >= 0.0);
    CHECK(rig.provider->running() && !rig.provider->failed());
    rig.run(1.0);
    rig.measure(2.0);
    report(mode, "P7 phase error after the restart", "p95 " + number(rig.p95(), 4) + " beats");
    CHECK(rig.p95() < kPhaseLimit);

    rig.config.mode = SyncMode::Manual;
    rig.config.pluginSendTempo = true;
    rig.config.pluginStartStop = true;
    rig.clock.setTempo(97.0);
    const double sent = rig.until([&]() { return std::fabs(env.peer.timeline.bpm - 97.0) < 0.001; }, 4.0);
    report(mode, "P7 tempo request after the restart", sent < 0.0 ? "lost" : number(sent) + " s");
    CHECK(sent >= 0.0);
    rig.paused = true;
    CHECK(rig.until([&]() { return !env.peer.timeline.playing; }, 4.0) >= 0.0);
    rig.paused = false;
    CHECK(rig.until([&]() { return env.peer.timeline.playing; }, 4.0) >= 0.0);
}

void requestSurvivesACrash(const char* mode) {
    Env env;
    const fs::path mark = fs::temp_directory_path() / ("nvj_plugin_peer_mark_" + std::to_string(static_cast<long>(getpid())));
    std::error_code ec;
    fs::remove(mark, ec);
    setenv("NVJ_NET_SYNC_CRASH_MARK", mark.string().c_str(), 1);
    const bool opened = env.open("crash_request", true, {"--bpm", "120", "--seed", "6"});
    CHECK(opened);
    if (opened) {
        Rig& rig = *env.rig;
        CHECK(rig.until([&]() { return rig.following(); }, 8.0) >= 0.0);
        env.provider->requestTempo(99.0);
        const double took = rig.until([&]() { return std::fabs(env.peer.timeline.bpm - 99.0) < 0.001; }, 6.0);
        report(mode, "P7 tempo request that was in the call when the process crashed", took < 0.0 ? "lost" : "arrived after " + number(took) + " s, restarts " + std::to_string(env.provider->restarts()));
        CHECK(took >= 0.0);
        CHECK(env.provider->restarts() >= 1);
        CHECK(fs::exists(mark));
    } else {
        std::fprintf(stderr, "%s\n", env.problem.c_str());
    }
    unsetenv("NVJ_NET_SYNC_CRASH_MARK");
    env.close();
    fs::remove(mark, ec);
}

bool runMode(bool boxed, bool withCrashRequest) {
    const char* mode = boxed ? "isolated" : "in process";
    const Calm calm = probeScheduler();
    std::printf("[%s] scheduler probe: p95 lateness %.2f ms, worst %.2f ms\n", mode, calm.p95 * 1000.0, calm.worst * 1000.0);
    if (!calm.ok) {
        std::printf("[%s] SKIPPED: the scheduler is too busy for timing checks (needs p95 below 4 ms and worst below 40 ms)\n", mode);
        ++gSkipped;
        return false;
    }
    ++gRan;
    if (withCrashRequest) {
        requestSurvivesACrash(mode);
        return true;
    }
    Env env;
    const bool opened = env.open(boxed ? "boxed" : "plain", boxed, steadyPeer());
    CHECK(opened);
    if (!opened) {
        std::fprintf(stderr, "[%s] %s\n", mode, env.problem.c_str());
        env.close();
        return true;
    }
    lockAndAccuracy(env, mode);
    tempoSteps(env, mode);
    transportBothWays(env, mode);
    stopAndContinue(env, mode);
    killAndRestartPeer(env, mode);
    lossJitterDuplicates(env, mode);
    if (boxed) {
        workerKilled(env, mode);
    }
    env.close();
    if (boxed) {
        requestSurvivesACrash(mode);
    }
    return true;
}

}

int main(int argc, char** argv) {
    if (nvj::worker::isWorkerCommand(argc, argv)) {
        return nvj::worker::runPluginWorker(argc, argv);
    }
    signal(SIGPIPE, SIG_IGN);
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    bool plain = true;
    bool isolated = true;
    bool crashRequestOnly = false;
    for (int i = 1; i < argc; ++i) {
        const std::string option = argv[i];
        if (option == "--plain") {
            isolated = false;
        } else if (option == "--isolated") {
            plain = false;
        } else if (option == "--crash-request") {
            plain = false;
            crashRequestOnly = true;
        }
    }
    if (plain) {
        runMode(false, false);
    }
    if (isolated) {
        runMode(true, crashRequestOnly);
    }
    if (gRan == 0) {
        std::printf("all peer checks skipped\n");
        return kSkipCode;
    }
    return testing::finish();
}
