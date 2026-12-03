#include <ableton/Link.hpp>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>

int main(int argc, char** argv) {
    double tempo = 120.0;
    double seconds = 20.0;
    double changeTempo = 0.0;
    double changeAfter = 0.0;
    double quantum = 4.0;
    bool startStop = false;
    bool play = false;
    double stopAfter = 0.0;
    for (int i = 1; i < argc; ++i) {
        const std::string name = argv[i];
        const bool hasValue = i + 1 < argc;
        if (name == "--tempo" && hasValue) {
            tempo = std::atof(argv[++i]);
        } else if (name == "--seconds" && hasValue) {
            seconds = std::atof(argv[++i]);
        } else if (name == "--change-tempo" && hasValue) {
            changeTempo = std::atof(argv[++i]);
        } else if (name == "--change-after" && hasValue) {
            changeAfter = std::atof(argv[++i]);
        } else if (name == "--stop-after" && hasValue) {
            stopAfter = std::atof(argv[++i]);
        } else if (name == "--quantum" && hasValue) {
            quantum = std::atof(argv[++i]);
        } else if (name == "--start-stop") {
            startStop = true;
        } else if (name == "--play") {
            play = true;
        } else {
            std::fprintf(stderr, "usage: link_peer_probe [--tempo BPM] [--seconds S] [--quantum Q] [--start-stop] [--play] [--change-tempo BPM --change-after S] [--stop-after S]\n");
            return 2;
        }
    }
    ableton::Link link(tempo);
    link.enableStartStopSync(startStop);
    link.enable(true);
    const auto start = std::chrono::steady_clock::now();
    bool changed = false;
    bool stopped = false;
    bool started = false;
    for (;;) {
        const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        if (elapsed >= seconds) {
            break;
        }
        ableton::Link::SessionState state = link.captureAppSessionState();
        const auto time = link.clock().micros();
        if (play && startStop && !started && link.numPeers() > 0) {
            state.setIsPlaying(true, time);
            link.commitAppSessionState(state);
            started = true;
        }
        if (changeTempo > 0.0 && !changed && elapsed >= changeAfter) {
            state.setTempo(changeTempo, time);
            link.commitAppSessionState(state);
            changed = true;
        }
        if (stopAfter > 0.0 && startStop && !stopped && elapsed >= stopAfter) {
            state.setIsPlaying(false, time);
            link.commitAppSessionState(state);
            stopped = true;
        }
        state = link.captureAppSessionState();
        const long long epoch = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
        std::printf("peer t=%lld elapsed=%.1f peers=%zu tempo=%.3f phase=%.4f playing=%d\n", epoch, elapsed, link.numPeers(), state.tempo(), state.phaseAtTime(time, quantum), state.isPlaying() ? 1 : 0);
        std::fflush(stdout);
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
    return 0;
}
