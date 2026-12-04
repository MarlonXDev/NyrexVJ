#include <ableton/Link.hpp>

#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>

namespace {

long long epochMicros() {
    return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

struct Commands {
    std::mutex mutex;
    std::deque<std::string> lines;
    std::atomic<bool> closed{false};

    void push(std::string line) {
        std::lock_guard<std::mutex> lock(mutex);
        lines.push_back(std::move(line));
    }

    bool pop(std::string& line) {
        std::lock_guard<std::mutex> lock(mutex);
        if (lines.empty()) {
            return false;
        }
        line = lines.front();
        lines.pop_front();
        return true;
    }
};

struct Events {
    std::atomic<long long> tempoAt{0};
    std::atomic<double> tempo{0.0};
    std::atomic<int> tempoEvents{0};
    std::atomic<int> playingEvents{0};
    std::atomic<int> peers{0};
};

}

int main(int argc, char** argv) {
    double tempo = 120.0;
    double quantum = 4.0;
    int intervalMs = 20;
    bool startStop = false;
    int fightLimit = 0;
    double fightStep = 1.0;
    int fightDelayMs = 100;
    for (int i = 1; i < argc; ++i) {
        const std::string name = argv[i];
        const bool hasValue = i + 1 < argc;
        if (name == "--tempo" && hasValue) {
            tempo = std::atof(argv[++i]);
        } else if (name == "--quantum" && hasValue) {
            quantum = std::atof(argv[++i]);
        } else if (name == "--interval-ms" && hasValue) {
            intervalMs = std::atoi(argv[++i]);
        } else if (name == "--start-stop") {
            startStop = true;
        } else if (name == "--fight" && hasValue) {
            fightLimit = std::atoi(argv[++i]);
        } else if (name == "--fight-step" && hasValue) {
            fightStep = std::atof(argv[++i]);
        } else if (name == "--fight-delay-ms" && hasValue) {
            fightDelayMs = std::atoi(argv[++i]);
        } else {
            std::fprintf(stderr, "usage: link_peer_script [--tempo BPM] [--quantum Q] [--interval-ms N] [--start-stop] [--fight COUNT [--fight-step BPM] [--fight-delay-ms N]]\ncommands on stdin: tempo BPM, play 0|1, quit\n");
            return 2;
        }
    }
    ableton::Link link(tempo);
    link.enableStartStopSync(startStop);
    Events events;
    std::atomic<double> ownTempo{tempo};
    std::atomic<bool> ownPlaying{false};
    link.setTempoCallback([&](double value) {
        events.tempo = value;
        events.tempoAt = epochMicros();
        ++events.tempoEvents;
        std::printf("peer-event t_us=%lld tempo=%.3f\n", epochMicros(), value);
        std::fflush(stdout);
    });
    link.setStartStopCallback([&](bool playing) {
        ++events.playingEvents;
        std::printf("peer-event t_us=%lld playing=%d\n", epochMicros(), playing ? 1 : 0);
        std::fflush(stdout);
    });
    link.setNumPeersCallback([&](std::size_t peers) {
        events.peers = static_cast<int>(peers);
        std::printf("peer-event t_us=%lld peers=%zu\n", epochMicros(), peers);
        std::fflush(stdout);
    });
    link.enable(true);

    Commands commands;
    std::thread reader([&]() {
        std::string line;
        while (std::getline(std::cin, line)) {
            commands.push(line);
        }
        commands.closed = true;
    });
    reader.detach();

    int fights = 0;
    double lastSeenTempo = tempo;
    long long fightDueUs = 0;
    double fightTarget = 0.0;
    bool quit = false;
    while (!quit) {
        std::string line;
        while (commands.pop(line)) {
            std::istringstream words(line);
            std::string verb;
            double value = 0.0;
            words >> verb >> value;
            ableton::Link::SessionState state = link.captureAppSessionState();
            const auto time = link.clock().micros();
            if (verb == "tempo" && value > 0.0) {
                state.setTempo(value, time);
                link.commitAppSessionState(state);
                ownTempo = value;
                lastSeenTempo = value;
                std::printf("peer-cmd t_us=%lld tempo=%.3f\n", epochMicros(), value);
            } else if (verb == "play") {
                state.setIsPlaying(value != 0.0, time);
                link.commitAppSessionState(state);
                ownPlaying = value != 0.0;
                std::printf("peer-cmd t_us=%lld play=%d\n", epochMicros(), value != 0.0 ? 1 : 0);
            } else if (verb == "quit") {
                quit = true;
            }
            std::fflush(stdout);
        }
        if (commands.closed && !quit) {
            quit = true;
        }
        const double seen = events.tempo.load();
        if (fightLimit > 0 && fights < fightLimit && seen > 0.0 && std::abs(seen - lastSeenTempo) > 0.001 && std::abs(seen - ownTempo.load()) > 0.001) {
            lastSeenTempo = seen;
            fightTarget = seen + fightStep;
            fightDueUs = epochMicros() + static_cast<long long>(fightDelayMs) * 1000;
        }
        if (fightDueUs != 0 && epochMicros() >= fightDueUs) {
            ableton::Link::SessionState state = link.captureAppSessionState();
            state.setTempo(fightTarget, link.clock().micros());
            link.commitAppSessionState(state);
            ownTempo = fightTarget;
            lastSeenTempo = fightTarget;
            ++fights;
            fightDueUs = 0;
            std::printf("peer-cmd t_us=%lld fight=%d tempo=%.3f\n", epochMicros(), fights, fightTarget);
            std::fflush(stdout);
        }
        ableton::Link::SessionState state = link.captureAppSessionState();
        const auto time = link.clock().micros();
        const long long epoch = epochMicros();
        std::printf("peer t_us=%lld peers=%zu tempo=%.3f phase=%.4f playing=%d beat=%.4f\n", epoch, link.numPeers(), state.tempo(), state.phaseAtTime(time, quantum), state.isPlaying() ? 1 : 0, state.beatAtTime(time, quantum));
        std::fflush(stdout);
        std::this_thread::sleep_for(std::chrono::milliseconds(intervalMs));
    }
    std::printf("peer-end tempoEvents=%d playingEvents=%d fights=%d\n", events.tempoEvents.load(), events.playingEvents.load(), fights);
    std::fflush(stdout);
    return 0;
}
