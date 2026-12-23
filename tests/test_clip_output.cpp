#include "check.hpp"

#include "audio/clip_audio_driver.hpp"
#include "audio/clip_audio_source.hpp"
#include "audio/output_scanner.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using namespace nvj;

namespace {

struct Socket {
    std::atomic<int> openMs{0};
    std::atomic<int> refusals{0};
    std::atomic<int> epoch{0};
    std::atomic<bool> hangOnStop{false};
    std::atomic<bool> letGo{false};
    std::atomic<int> opened{0};
    std::atomic<int> closed{0};
    std::atomic<int> playing{0};
    std::atomic<int> mostPlaying{0};
    std::mutex mutex;
    std::vector<std::string> devices;
};

class PluggedOutput final : public AudioOutput {
public:
    explicit PluggedOutput(std::shared_ptr<Socket> socket) : socket_(std::move(socket)), sound_(createSimulatedOutput()) {}
    ~PluggedOutput() override { stop(); }

    bool start(ClipAudioMixer& mixer, const std::string& device, std::string& error) override {
        std::this_thread::sleep_for(std::chrono::milliseconds(socket_->openMs.load()));
        if (socket_->refusals.load() > 0) {
            --socket_->refusals;
            error = "Audio output device not found";
            return false;
        }
        {
            const std::lock_guard<std::mutex> lock(socket_->mutex);
            socket_->devices.push_back(device);
        }
        const int now = ++socket_->playing;
        socket_->mostPlaying = std::max(socket_->mostPlaying.load(), now);
        epoch_ = socket_->epoch.load();
        open_ = sound_->start(mixer, device, error);
        ++socket_->opened;
        return open_;
    }

    void stop() override {
        if (!open_) {
            return;
        }
        while (socket_->hangOnStop.load() && !socket_->letGo.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        sound_->stop();
        open_ = false;
        --socket_->playing;
        ++socket_->closed;
    }

    bool running() const override { return open_ && epoch_ == socket_->epoch.load(); }
    double latencySeconds() const override { return sound_->latencySeconds(); }
    std::string description() const override { return "Test output"; }

private:
    std::shared_ptr<Socket> socket_;
    std::unique_ptr<AudioOutput> sound_;
    int epoch_ = 0;
    std::atomic<bool> open_{false};
};

struct Rig {
    std::shared_ptr<Socket> socket = std::make_shared<Socket>();
    std::unique_ptr<ClipAudioDriver> driver;
    OutputWish wish{"speakers", 2, 0};
    double now = 100.0;
    double worst = 0.0;

    Rig() {
        const std::shared_ptr<Socket> shared = socket;
        driver = std::make_unique<ClipAudioDriver>([shared]() { return std::unique_ptr<AudioOutput>(new PluggedOutput(shared)); });
    }

    template <class Work>
    void time(const Work& work) {
        const auto begin = std::chrono::steady_clock::now();
        work();
        worst = std::max(worst, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count());
    }

    void frame(double seconds) {
        now += seconds;
        time([&] { driver->keepOutput(wish, now); });
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }

    template <class Done>
    bool until(double seconds, const Done& done) {
        for (int i = 0; i < 1500 && !done(); ++i) {
            frame(seconds);
        }
        return done();
    }
};

void testOpensInTheBackground() {
    Rig rig;
    rig.socket->openMs = 250;
    rig.frame(0.016);
    CHECK(!rig.driver->outputRunning() && rig.driver->outputBusy());
    CHECK(rig.until(0.016, [&] { return rig.driver->outputRunning(); }));
    CHECK(rig.driver->outputMessage().empty() && rig.driver->outputDescription() == "Test output");
    rig.socket->openMs = 0;
    rig.wish.device = "headphones";
    rig.frame(0.016);
    CHECK(rig.until(0.016, [&] { return rig.driver->outputRunning(); }));
    CHECK(rig.socket->opened.load() == 2 && rig.socket->closed.load() == 1 && rig.socket->mostPlaying.load() == 1);
    CHECK((rig.socket->devices == std::vector<std::string>{"speakers", "headphones"}));
    rig.time([&] { rig.driver->closeOutput(); });
    CHECK(!rig.driver->outputRunning());
    for (int i = 0; i < 500 && rig.driver->outputBusy(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    CHECK(rig.socket->playing.load() == 0 && rig.socket->closed.load() == 2);
    std::printf("slowest call while an output took 250 ms to open: %.2f ms\n", rig.worst);
    CHECK(rig.worst < 60.0);
}

void testRefusedOutputIsTriedAgain() {
    Rig rig;
    rig.socket->refusals = 3;
    const double began = rig.now;
    CHECK(rig.until(0.05, [&] { return !rig.driver->outputMessage().empty(); }));
    CHECK(rig.driver->outputMessage() == "Audio output device not found");
    CHECK(rig.until(0.05, [&] { return rig.driver->outputRunning(); }));
    const double waited = rig.now - began;
    std::printf("an output that refused three times plays after %.1f s\n", waited);
    CHECK(waited > 14.5 && waited < 18.0);
    rig.frame(0.016);
    CHECK(rig.driver->outputMessage().empty());
}

void testLostOutputComesBack() {
    Rig rig;
    rig.driver->feeder().setSourceFactory([](const std::string&, std::string&) { return std::make_unique<AudioFileSource>(std::make_unique<ToneReader>(48000, 440.0, 3600.0)); });
    rig.driver->startThread();
    std::array<LayerAudioRequest, kClipAudioLayers> layers;
    layers[0].wanted = true;
    layers[0].path = "tone";
    layers[0].rangeOut = 3600.0;
    const auto begin = std::chrono::steady_clock::now();
    const auto play = [&](double seconds) {
        const auto start = std::chrono::steady_clock::now();
        while (std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() < seconds) {
            const double wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
            layers[0].position = wall;
            rig.time([&] {
                rig.driver->keepOutput(rig.wish, wall);
                rig.driver->update(wall, layers);
            });
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    };
    play(1.5);
    CHECK(rig.driver->outputRunning() && rig.driver->status(0).audible && rig.driver->status(0).primed);
    rig.socket->openMs = 300;
    ++rig.socket->epoch;
    CHECK(!rig.driver->outputRunning());
    play(2.5);
    const LayerAudioStatus status = rig.driver->status(0);
    CHECK(rig.driver->outputRunning() && status.audible && status.primed);
    CHECK(rig.socket->opened.load() == 2 && rig.socket->closed.load() == 1 && rig.socket->mostPlaying.load() == 1);
    std::printf("lost output: back with the sound %.0f ms off the picture\n", status.drift * 1000.0);
    CHECK(std::abs(status.drift) < 0.08);
    rig.driver->stopThread();
}

void testUnsteadyOutputIsNotHammered() {
    Rig rig;
    for (int i = 0; i < 600; ++i) {
        if (rig.driver->outputRunning()) {
            ++rig.socket->epoch;
        }
        rig.frame(0.01);
    }
    std::printf("an output that dies at once was opened %d times in 6 s\n", rig.socket->opened.load());
    CHECK(rig.socket->opened.load() >= 4 && rig.socket->opened.load() <= 7);
}

void testClosingNeverWaits() {
    Rig rig;
    CHECK(rig.until(0.016, [&] { return rig.driver->outputRunning(); }));
    rig.socket->hangOnStop = true;
    rig.worst = 0.0;
    rig.time([&] { rig.driver->closeOutput(); });
    for (int i = 0; i < 50; ++i) {
        rig.frame(0.1);
    }
    CHECK(rig.driver->outputBusy() && !rig.driver->outputRunning());
    CHECK(rig.worst < 60.0);
    rig.socket->letGo = true;
    CHECK(rig.until(0.1, [&] { return rig.driver->outputRunning(); }));
    CHECK(rig.socket->mostPlaying.load() == 1);

    rig.socket->openMs = 200;
    rig.wish.device = "other";
    rig.frame(0.016);
    rig.time([&] { rig.driver->closeOutput(); });
    for (int i = 0; i < 1000 && rig.driver->outputBusy(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    CHECK(!rig.driver->outputBusy() && !rig.driver->outputRunning());
    CHECK(rig.socket->playing.load() == 0 && rig.socket->opened.load() == rig.socket->closed.load());
    std::string error;
    rig.socket->openMs = 0;
    CHECK(rig.driver->startOutput("direct", error) && rig.driver->outputRunning());
    rig.driver.reset();
    CHECK(rig.socket->playing.load() == 0);
}

void testEndWaitsOnlySoLong() {
    Rig rig;
    CHECK(rig.until(0.016, [&] { return rig.driver->outputRunning(); }));
    rig.socket->hangOnStop = true;
    rig.driver->closeOutput();
    rig.worst = 0.0;
    rig.time([&] { CHECK(!rig.driver->waitForOutput(0.3)); });
    CHECK(rig.worst >= 300.0 && rig.worst < 1500.0);
    rig.socket->letGo = true;
    CHECK(rig.driver->waitForOutput(10.0) && rig.driver->waitForOutput(0.0));
    CHECK(rig.socket->playing.load() == 0 && !rig.driver->outputRunning());
}

void testScan() {
    std::atomic<int> looks{0};
    std::atomic<bool> broken{false};
    BackgroundScan<int> scan([&](int& found) {
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        if (broken.load()) {
            throw 1;
        }
        found = ++looks;
        return true;
    });
    int found = 0;
    CHECK(!scan.take(found) && !scan.busy());
    scan.request();
    scan.request();
    const auto wait = [&] {
        for (int i = 0; i < 1000 && scan.busy(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    };
    wait();
    CHECK(scan.take(found) && found == 1 && !scan.take(found));
    broken = true;
    scan.request();
    wait();
    CHECK(!scan.take(found) && !scan.busy());
    broken = false;
    scan.request();
    wait();
    CHECK(scan.take(found) && found == 2);
    scan.request();
}

}

int main() {
    testOpensInTheBackground();
    testRefusedOutputIsTriedAgain();
    testLostOutputComesBack();
    testUnsteadyOutputIsNotHammered();
    testClosingNeverWaits();
    testEndWaitsOnlySoLong();
    testScan();
    return testing::finish();
}
