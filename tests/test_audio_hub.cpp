#include "audio/audio_hub.hpp"
#include "audio/audio_mixer.hpp"
#include "audio/audio_system.hpp"
#include "audio/rate_matcher.hpp"
#include "core/composition.hpp"
#include "core/modulation.hpp"
#include "check.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <ctime>
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {

constexpr double kPi = 3.14159265358979323846;

struct Bus {
    std::mutex mutex;
    std::map<std::string, int> present;
    std::map<std::string, std::vector<float>> queue;
    std::atomic<int> startDelayMs{0};
    std::atomic<int> enumerations{0};
    std::atomic<int> starts{0};
    std::atomic<bool> latch{true};

    void plug(const std::string& id, int rate) {
        std::lock_guard<std::mutex> lock(mutex);
        present[id] = rate;
    }

    void unplug(const std::string& id) {
        std::lock_guard<std::mutex> lock(mutex);
        present.erase(id);
        queue.erase(id);
    }

    void push(const std::string& id, const std::vector<float>& samples) {
        std::lock_guard<std::mutex> lock(mutex);
        std::vector<float>& target = queue[id];
        target.insert(target.end(), samples.begin(), samples.end());
    }
};

class FakeInput final : public nvj::AudioInput {
public:
    explicit FakeInput(std::shared_ptr<Bus> bus) : bus_(std::move(bus)) {}

    std::vector<nvj::AudioDevice> listDevices() override {
        ++bus_->enumerations;
        std::lock_guard<std::mutex> lock(bus_->mutex);
        std::vector<nvj::AudioDevice> result;
        for (const auto& entry : bus_->present) {
            nvj::AudioDevice device;
            device.id = entry.first;
            device.name = entry.first;
            result.push_back(device);
        }
        return result;
    }

    bool start(const std::string& id, std::string& error) override {
        std::this_thread::sleep_for(std::chrono::milliseconds(bus_->startDelayMs.load()));
        std::lock_guard<std::mutex> lock(bus_->mutex);
        const auto it = bus_->present.find(id);
        if (it == bus_->present.end()) {
            error = "The audio device could not be opened";
            return false;
        }
        id_ = id;
        rate_ = it->second;
        running_ = true;
        ++bus_->starts;
        return true;
    }

    void stop() override { running_ = false; }

    bool running() const override {
        if (!running_) {
            return false;
        }
        std::lock_guard<std::mutex> lock(bus_->mutex);
        if (bus_->present.count(id_) == 0) {
            if (bus_->latch.load()) {
                running_ = false;
            }
            return false;
        }
        return true;
    }

    int sampleRate() const override { return rate_; }

    void drain(std::vector<float>& stereo) override {
        stereo.clear();
        if (id_.empty()) {
            return;
        }
        std::lock_guard<std::mutex> lock(bus_->mutex);
        auto it = bus_->queue.find(id_);
        if (it != bus_->queue.end()) {
            stereo.swap(it->second);
            it->second.clear();
        }
    }

private:
    std::shared_ptr<Bus> bus_;
    std::string id_;
    int rate_ = 48000;
    mutable bool running_ = false;
};

nvj::AudioSystem::InputFactory factoryFor(const std::shared_ptr<Bus>& bus) {
    return [bus]() { return std::unique_ptr<nvj::AudioInput>(new FakeInput(bus)); };
}

struct Tone {
    std::shared_ptr<Bus> bus;
    std::string id;
    int rate = 48000;
    double frequency = 80.0;
    double amplitude = 0.5;
    double drift = 0.0;
    double left = 1.0;
    double right = 1.0;
    double phase = 0.0;
    double carry = 0.0;

    void tick(double dt) {
        carry += static_cast<double>(rate) * (1.0 + drift) * dt;
        const size_t frames = static_cast<size_t>(carry);
        carry -= static_cast<double>(frames);
        std::vector<float> block(frames * 2);
        for (size_t i = 0; i < frames; ++i) {
            const double value = amplitude * std::sin(phase);
            block[2 * i] = static_cast<float>(value * left);
            block[2 * i + 1] = static_cast<float>(value * right);
            phase += 2.0 * kPi * frequency / static_cast<double>(rate);
        }
        bus->push(id, block);
    }
};

int crossings(const std::vector<float>& samples) {
    int count = 0;
    for (size_t i = 1; i < samples.size(); ++i) {
        if (samples[i - 1] < 0.0f && samples[i] >= 0.0f) {
            ++count;
        }
    }
    return count;
}

bool waitFor(const std::function<bool()>& done, const std::function<void()>& step, int milliseconds) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(milliseconds);
    while (std::chrono::steady_clock::now() < end) {
        step();
        if (done()) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return done();
}

struct CountingSink final : nvj::AudioSink {
    size_t samples = 0;
    int lastRate = 0;
    int calls = 0;

    void pushStereo(const float*, size_t frames, int sampleRate) override {
        samples += frames;
        lastRate = sampleRate;
        ++calls;
    }
};

struct Run {
    std::vector<float> output;
    double minFill = 1.0;
    double maxFill = 0.0;
};

Run runMatcher(int sourceRate, double drift, int ticks, bool bursty) {
    nvj::RateMatcher matcher;
    matcher.configure(sourceRate, 48000);
    Run run;
    double phase = 0.0;
    double carry = 0.0;
    std::vector<float> piece;
    for (int tick = 0; tick < ticks; ++tick) {
        carry += static_cast<double>(sourceRate) * (1.0 + drift) / 60.0;
        size_t frames = static_cast<size_t>(carry);
        carry -= static_cast<double>(frames);
        if (bursty) {
            frames = tick % 2 == 0 ? 0 : frames * 2;
        }
        std::vector<float> block(frames);
        for (size_t i = 0; i < frames; ++i) {
            block[i] = static_cast<float>(0.5 * std::sin(phase));
            phase += 2.0 * kPi * 1000.0 / static_cast<double>(sourceRate);
        }
        matcher.push(block.data(), block.size());
        matcher.pull(800, piece);
        if (tick >= 20) {
            run.output.insert(run.output.end(), piece.begin(), piece.end());
            run.minFill = std::min(run.minFill, matcher.stats().fillSeconds);
            run.maxFill = std::max(run.maxFill, matcher.stats().fillSeconds);
        }
    }
    return run;
}

void testRateMatcher() {
    {
        nvj::RateMatcher matcher;
        matcher.configure(44100, 48000);
        const Run run = runMatcher(44100, 0.0, 200, false);
        const double seconds = static_cast<double>(run.output.size()) / 48000.0;
        CHECK(std::fabs(crossings(run.output) / seconds - 1000.0) < 3.0);
        const float peak = *std::max_element(run.output.begin(), run.output.end());
        CHECK(peak > 0.45f && peak < 0.51f);
    }
    {
        const Run run = runMatcher(48000, 0.0, 200, false);
        const double seconds = static_cast<double>(run.output.size()) / 48000.0;
        CHECK(std::fabs(crossings(run.output) / seconds - 1000.0) < 2.0);
    }
    {
        const Run run = runMatcher(96000, 0.0, 200, false);
        const double seconds = static_cast<double>(run.output.size()) / 48000.0;
        CHECK(std::fabs(crossings(run.output) / seconds - 1000.0) < 3.0);
    }
    {
        const Run fast = runMatcher(44100, 1.0e-4, 1500, false);
        CHECK(fast.minFill > 0.03 && fast.maxFill < 0.1);
        const Run slow = runMatcher(44100, -3.0e-4, 1500, false);
        CHECK(slow.minFill > 0.03 && slow.maxFill < 0.1);
        const Run quick = runMatcher(48000, 2.0e-3, 1500, false);
        CHECK(quick.minFill > 0.03 && quick.maxFill < 0.12);
        std::printf("fill of the rate matcher over 25 s: +100 ppm %.1f to %.1f ms, -300 ppm %.1f to %.1f ms, +2000 ppm %.1f to %.1f ms\n", fast.minFill * 1000.0, fast.maxFill * 1000.0, slow.minFill * 1000.0, slow.maxFill * 1000.0, quick.minFill * 1000.0, quick.maxFill * 1000.0);
    }
    {
        const Run run = runMatcher(44100, 0.0, 600, true);
        CHECK(run.minFill > 0.02 && run.maxFill < 0.1);
        const double seconds = static_cast<double>(run.output.size()) / 48000.0;
        CHECK(std::fabs(crossings(run.output) / seconds - 1000.0) < 6.0);
    }
    {
        nvj::RateMatcher matcher;
        matcher.configure(44100, 48000);
        std::vector<float> piece;
        std::vector<float> block(735, 0.25f);
        for (int i = 0; i < 10; ++i) {
            matcher.push(block.data(), block.size());
            matcher.pull(800, piece);
        }
        CHECK(matcher.primed());
        CHECK(matcher.stats().underrunFrames == 0);
        size_t silent = 0;
        for (int i = 0; i < 40; ++i) {
            matcher.pull(800, piece);
            if (std::all_of(piece.begin(), piece.end(), [](float v) { return v == 0.0f; })) {
                ++silent;
            }
        }
        CHECK(silent >= 20);
        CHECK(!matcher.primed());
        CHECK(matcher.stats().underrunFrames > 0);
        for (int i = 0; i < 20; ++i) {
            matcher.push(block.data(), block.size());
            matcher.pull(800, piece);
        }
        CHECK(matcher.primed());
        CHECK(std::any_of(piece.begin(), piece.end(), [](float v) { return v > 0.2f; }));
    }
    {
        nvj::RateMatcher matcher;
        matcher.configure(48000, 48000);
        std::vector<float> huge(96000, 0.1f);
        matcher.push(huge.data(), huge.size());
        CHECK(matcher.stats().droppedFrames >= 70000);
        std::vector<float> piece;
        matcher.pull(800, piece);
        CHECK(matcher.stats().fillSeconds <= nvj::RateMatcher::kTargetFillSeconds + 0.001);
        matcher.push(huge.data(), 19200);
        matcher.pull(19200, piece);
        CHECK(std::count(piece.begin(), piece.end(), 0.0f) == 0);
        CHECK(matcher.stats().fillSeconds > 0.03 && matcher.stats().fillSeconds < 0.1);
        matcher.configure(44100, 48000);
        CHECK(!matcher.primed());
        CHECK(matcher.stats().droppedFrames == 0);
        matcher.pull(800, piece);
        CHECK(std::all_of(piece.begin(), piece.end(), [](float v) { return v == 0.0f; }));
    }
}

void testSystemLifecycle() {
    {
        auto bus = std::make_shared<Bus>();
        bus->plug("mic", 44100);
        nvj::AudioSystem system(factoryFor(bus));
        system.refreshDevices();
        CHECK(system.devices().size() == 1);
        CHECK(system.select("mic"));
        CHECK(system.deviceActive());
        CHECK(system.sampleRate() == 44100);
        Tone tone{bus, "mic", 44100, 80.0, 0.5};
        for (int i = 0; i < 90; ++i) {
            tone.tick(1.0 / 60.0);
            system.update(1.0 / 60.0, 120.0f);
        }
        CHECK(system.features().active);
        CHECK(system.features().bass > 0.5f);
        CHECK(!system.lost());
        CHECK(system.attempts() == 0);
    }
    {
        auto bus = std::make_shared<Bus>();
        nvj::AudioSystem system(factoryFor(bus));
        CHECK(!system.select("later"));
        CHECK(system.selected() == "later");
        CHECK(system.lost());
        CHECK(!system.error().empty());
        bus->plug("later", 48000);
        Tone tone{bus, "later", 48000, 80.0, 0.5};
        const bool connected = waitFor([&] { return system.deviceActive(); }, [&] { system.update(0.1, 120.0f); }, 5000);
        CHECK(connected);
        CHECK(system.reconnects() == 1);
        CHECK(system.error().empty());
        CHECK(system.devices().size() == 1);
        for (int i = 0; i < 90; ++i) {
            tone.tick(1.0 / 60.0);
            system.update(1.0 / 60.0, 120.0f);
        }
        CHECK(system.features().active && system.features().bass > 0.5f);
    }
    {
        auto bus = std::make_shared<Bus>();
        bus->plug("usb", 48000);
        nvj::AudioSystem system(factoryFor(bus));
        CHECK(system.select("usb"));
        Tone tone{bus, "usb", 48000, 80.0, 0.5};
        for (int i = 0; i < 60; ++i) {
            tone.tick(1.0 / 60.0);
            system.update(1.0 / 60.0, 120.0f);
        }
        CHECK(system.features().active);
        bus->unplug("usb");
        system.update(0.1, 120.0f);
        CHECK(system.lost());
        for (int i = 0; i < 8; ++i) {
            system.update(0.1, 120.0f);
        }
        CHECK(!system.features().active);
        CHECK(!system.noSignal());
        bus->plug("usb", 48000);
        const bool back = waitFor([&] { return system.deviceActive(); }, [&] { system.update(0.25, 120.0f); }, 8000);
        CHECK(back);
        CHECK(system.reconnects() == 1);
        for (int i = 0; i < 90; ++i) {
            tone.tick(1.0 / 60.0);
            system.update(1.0 / 60.0, 120.0f);
        }
        CHECK(system.features().active && system.features().bass > 0.5f);
        CHECK(!system.lost());
    }
    {
        auto bus = std::make_shared<Bus>();
        bus->latch = false;
        bus->plug("usb", 48000);
        nvj::AudioSystem system(factoryFor(bus));
        CHECK(system.select("usb"));
        Tone tone{bus, "usb", 48000, 80.0, 0.5};
        for (int i = 0; i < 60; ++i) {
            tone.tick(1.0 / 60.0);
            system.update(1.0 / 60.0, 120.0f);
        }
        bus->unplug("usb");
        for (int i = 0; i < 9; ++i) {
            system.update(0.1, 120.0f);
        }
        CHECK(!system.features().active);
        bus->plug("usb", 48000);
        for (int i = 0; i < 90; ++i) {
            tone.tick(1.0 / 60.0);
            system.update(1.0 / 60.0, 120.0f);
        }
        CHECK(system.reconnects() == 0);
        CHECK(system.features().active && system.features().bass > 0.5f);
    }
    {
        auto bus = std::make_shared<Bus>();
        nvj::AudioSystem system(factoryFor(bus));
        system.setReconnect(false);
        CHECK(!system.select("never"));
        CHECK(system.selected().empty());
        CHECK(!system.active());
        const int before = bus->enumerations.load();
        for (int i = 0; i < 100; ++i) {
            system.update(0.2, 120.0f);
        }
        CHECK(bus->enumerations.load() == before);
        CHECK(system.attempts() == 0);
    }
    {
        auto bus = std::make_shared<Bus>();
        nvj::AudioSystem system(factoryFor(bus));
        system.setReconnect(false);
        bus->plug("usb", 48000);
        CHECK(system.select("usb"));
        bus->unplug("usb");
        for (int i = 0; i < 100; ++i) {
            system.update(0.2, 120.0f);
        }
        CHECK(system.lost());
        CHECK(system.attempts() == 0);
        CHECK(!system.reconnecting());
    }
}

void testNoRenderBlock() {
    auto bus = std::make_shared<Bus>();
    nvj::AudioSystem system(factoryFor(bus));
    CHECK(!system.select("slow"));
    bus->startDelayMs = 400;
    bus->plug("slow", 48000);
    double worst = 0.0;
    int updates = 0;
    const auto begin = std::chrono::steady_clock::now();
    bool connected = false;
    while (!connected && std::chrono::steady_clock::now() - begin < std::chrono::seconds(6)) {
        const auto start = std::chrono::steady_clock::now();
        system.update(0.1, 120.0f);
        const double took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        worst = std::max(worst, took);
        ++updates;
        connected = system.deviceActive();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    CHECK(connected);
    CHECK(updates > 20);
    CHECK(worst < 150.0);
    std::printf("slowest update while a device took 400 ms to open: %.3f ms over %d updates\n", worst, updates);
}

void testCancelAndShutdown() {
    {
        auto bus = std::make_shared<Bus>();
        nvj::AudioSystem system(factoryFor(bus));
        CHECK(!system.select("slow"));
        bus->startDelayMs = 300;
        bus->plug("slow", 48000);
        waitFor([&] { return system.reconnecting(); }, [&] { system.update(0.1, 120.0f); }, 3000);
        CHECK(system.reconnecting());
        CHECK(system.select(""));
        CHECK(!system.reconnecting());
        for (int i = 0; i < 700; ++i) {
            system.update(0.01, 120.0f);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        CHECK(!system.active());
        CHECK(!system.deviceActive());
        CHECK(!system.reconnecting());
        CHECK(system.reconnects() == 0);
        CHECK(system.selected().empty());
    }
    {
        auto bus = std::make_shared<Bus>();
        auto system = std::make_unique<nvj::AudioSystem>(factoryFor(bus));
        CHECK(!system->select("slow"));
        bus->startDelayMs = 250;
        bus->plug("slow", 48000);
        waitFor([&] { return system->reconnecting(); }, [&] { system->update(0.1, 120.0f); }, 3000);
        const auto begin = std::chrono::steady_clock::now();
        system.reset();
        const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
        CHECK(took < 2.0);
    }
}

double processorMicros(std::clock_t since) {
    return static_cast<double>(std::clock() - since) * 1e6 / static_cast<double>(CLOCKS_PER_SEC);
}

void reportCost() {
    for (int inputs : {1, 4, 8}) {
        nvj::AudioHub hub;
        for (int i = 0; i < inputs; ++i) {
            hub.input(i).select(nvj::AudioSystem::demoId());
        }
        for (int i = 0; i < 120; ++i) {
            hub.update(1.0 / 60.0, 120.0f);
        }
        const int steps = 3000;
        const std::clock_t start = std::clock();
        for (int i = 0; i < steps; ++i) {
            hub.update(1.0 / 60.0, 120.0f);
        }
        const double micros = processorMicros(start) / steps;
        std::printf("hub update with %d demo input%s: %.1f us of processor time per frame\n", inputs, inputs == 1 ? "" : "s", micros);
        CHECK(micros < (inputs > 4 ? 8000.0 : 4000.0));
        if (inputs == 8) {
            const nvj::AudioInputBands bands = hub.bands();
            CHECK(bands.active[7] && bands.value[7][3] > 0.0f);
        }
    }
    nvj::AudioHub idle;
    const std::clock_t start = std::clock();
    for (int i = 0; i < 20000; ++i) {
        idle.update(1.0 / 60.0, 120.0f);
    }
    const double micros = processorMicros(start) / 20000.0;
    std::printf("hub update with every input off: %.3f us of processor time per frame\n", micros);
    CHECK(micros < 1000.0);
}

void testHubAnalysis() {
    auto bus = std::make_shared<Bus>();
    bus->plug("low", 48000);
    bus->plug("high", 44100);
    nvj::AudioHub hub(factoryFor(bus));
    hub.refreshDevices();
    CHECK(hub.input(1).devices().size() == 2);
    CHECK(hub.input(0).select("low"));
    CHECK(hub.input(1).select("high"));
    Tone low{bus, "low", 48000, 80.0, 0.5};
    Tone high{bus, "high", 44100, 5000.0, 0.5};
    for (int i = 0; i < 150; ++i) {
        low.tick(1.0 / 60.0);
        high.tick(1.0 / 60.0);
        hub.update(1.0 / 60.0, 120.0f);
    }
    const nvj::AudioFeatures& first = hub.input(0).features();
    const nvj::AudioFeatures& second = hub.input(1).features();
    CHECK(first.active && second.active);
    CHECK(first.bass > 2.0f * first.high);
    CHECK(second.high > 2.0f * second.bass);
    CHECK(!hub.input(2).features().active);
    const nvj::AudioInputBands bands = hub.bands();
    CHECK(bands.active[0] && bands.active[1] && !bands.active[2] && !bands.active[3]);
    CHECK(bands.band(0, 1) == first.bass && bands.band(0, 2) == first.mid && bands.band(0, 3) == first.high);
    CHECK(bands.band(0, 4) == first.level && bands.band(0, 5) == first.kick);
    CHECK(bands.band(1, 3) == second.high && bands.band(1, 1) == second.bass);
    CHECK(bands.band(2, 1) == 0.0f && bands.band(3, 5) == 0.0f);
    CHECK(bands.band(0, 0) == 0.0f && bands.band(0, 6) == 0.0f && bands.band(-1, 1) == 0.0f && bands.band(4, 1) == 0.0f);
    CHECK(hub.activeInputs() == 2);
    CHECK(hub.anyLiveDevice());
    CHECK(hub.mixActive());
    CHECK(hub.mixFeatures().active);
    CHECK(hub.mixFeatures().bass > 0.0f && hub.mixFeatures().high > 0.0f);

    hub.setMainRoute(0);
    CHECK(&hub.mainFeatures() == &hub.input(0).features());
    hub.setMainRoute(1);
    CHECK(&hub.mainFeatures() == &hub.input(1).features());
    hub.setMainRoute(nvj::kAudioRouteMix);
    CHECK(&hub.mainFeatures() == &hub.mixFeatures());
    hub.setMainRoute(99);
    CHECK(hub.mainRoute() == nvj::kAudioRouteMix);
    hub.setMainRoute(-3);
    CHECK(hub.mainRoute() == 0);

    CHECK(hub.input(1).select(""));
    for (int i = 0; i < 120; ++i) {
        low.tick(1.0 / 60.0);
        hub.update(1.0 / 60.0, 120.0f);
    }
    CHECK(!hub.input(1).features().active);
    CHECK(!hub.bands().active[1]);
    CHECK(hub.bands().band(1, 3) == 0.0f);
    CHECK(hub.activeInputs() == 1);
    CHECK(hub.mixFeatures().high < hub.input(0).features().bass);
}

void testHubIndependentFromMixSwitch() {
    auto bus = std::make_shared<Bus>();
    bus->plug("a", 48000);
    bus->plug("b", 48000);
    nvj::AudioHub hub(factoryFor(bus));
    hub.refreshDevices();
    CHECK(hub.input(0).select("a"));
    CHECK(hub.input(1).select("b"));
    hub.setInMix(0, false);
    Tone a{bus, "a", 48000, 80.0, 0.5};
    Tone b{bus, "b", 48000, 80.0, 0.5};
    for (int i = 0; i < 120; ++i) {
        a.tick(1.0 / 60.0);
        b.tick(1.0 / 60.0);
        hub.update(1.0 / 60.0, 120.0f);
    }
    CHECK(hub.input(0).features().active);
    CHECK(hub.input(0).features().bass > 0.0f);
    CHECK(hub.mixer().contributing() == 1);
    hub.setInMix(0, true);
    for (int i = 0; i < 120; ++i) {
        a.tick(1.0 / 60.0);
        b.tick(1.0 / 60.0);
        hub.update(1.0 / 60.0, 120.0f);
    }
    CHECK(hub.mixer().contributing() == 2);
}

struct CaptureSink final : nvj::AudioSink {
    std::vector<float> samples;
    int rate = 0;

    void pushStereo(const float* data, size_t frames, int sampleRate) override {
        samples.insert(samples.end(), data, data + frames * 2);
        rate = sampleRate;
    }
};

void feedConstant(nvj::AudioMixer& mixer, int input, float value, int rate, double dt) {
    static std::map<std::pair<const void*, int>, double> carry;
    double& stored = carry[{&mixer, input}];
    stored += static_cast<double>(rate) * dt;
    const size_t frames = static_cast<size_t>(stored);
    stored -= static_cast<double>(frames);
    std::vector<float> block(frames * 2, value);
    mixer.feed(input, block.data(), frames, rate);
}

bool tailNear(const std::vector<float>& samples, size_t count, float expected, float tolerance) {
    if (samples.size() < count) {
        return false;
    }
    for (size_t i = samples.size() - count; i < samples.size(); ++i) {
        if (std::fabs(samples[i] - expected) > tolerance) {
            return false;
        }
    }
    return true;
}

void testMixOnlyWhenUsed() {
    constexpr double dt = 1.0 / 60.0;
    auto bus = std::make_shared<Bus>();
    bus->plug("a", 48000);
    bus->plug("b", 44100);
    nvj::AudioHub hub(factoryFor(bus));
    hub.analyseMixOnlyWhenUsed();
    CHECK(hub.input(0).select("a") && hub.input(1).select("b"));
    Tone a{bus, "a", 48000, 80.0, 0.5};
    Tone b{bus, "b", 44100, 440.0, 0.3};
    const auto run = [&](int frames) {
        for (int i = 0; i < frames; ++i) {
            a.tick(dt);
            b.tick(dt);
            hub.update(dt, 120.0f);
        }
    };
    run(60);
    CHECK(hub.mixActive() && hub.mixer().contributing() == 2);
    CHECK(!hub.mixFeatures().active && hub.mixFeatures().level == 0.0f);
    CHECK(hub.input(1).features().active && hub.input(1).features().level > 0.3f && hub.input(1).features().pitchClarity == 0.0f);

    CaptureSink sink;
    hub.setRecorderRoute(nvj::kAudioRouteMix);
    hub.setRecorder(&sink);
    run(30);
    CHECK(sink.samples.size() > 40000 && sink.rate == 48000 && crossings(sink.samples) > 10);
    CHECK(hub.mixActive() && !hub.mixFeatures().active);
    hub.setRecorder(nullptr);
    run(5);
    CHECK(hub.mixActive());

    hub.keepMixReady();
    run(30);
    CHECK(hub.mainRoute() == 0 && hub.mixFeatures().active && hub.mixFeatures().level > 0.3f);

    hub.setMainRoute(nvj::kAudioRouteMix);
    run(30 * 60 + 10);
    CHECK(hub.mainFeatures().active && hub.mainFeatures().bass > 0.0f && hub.mainFeatures().level > 0.3f);
    hub.setMainRoute(1);
    run(20);
    CHECK(!hub.mixFeatures().active && hub.mixActive() && hub.mainFeatures().pitchClarity > 0.8f);

    CHECK(hub.input(0).select("") && hub.input(1).select(""));
    run(90);
    CHECK(!hub.mixActive() && hub.mixer().contributing() == 0);
}

void testMixer() {
    constexpr double dt = 1.0 / 60.0;
    {
        nvj::AudioMixer mixer;
        CaptureSink sink;
        mixer.setSink(&sink);
        for (int i = 0; i < 30; ++i) {
            mixer.update(dt);
        }
        CHECK(!mixer.active());
        CHECK(sink.samples.empty());
        CHECK(!mixer.features().active);
    }
    {
        nvj::AudioMixer mixer;
        CaptureSink sink;
        mixer.setSink(&sink);
        for (int i = 0; i < 90; ++i) {
            feedConstant(mixer, 0, 0.2f, 48000, dt);
            feedConstant(mixer, 1, 0.1f, 44100, dt);
            mixer.update(dt);
        }
        CHECK(mixer.active());
        CHECK(mixer.contributing() == 2);
        CHECK(mixer.features().active);
        CHECK(sink.rate == nvj::AudioMixer::kRate);
        CHECK(tailNear(sink.samples, 4000, 0.3f, 0.002f));
        CHECK(mixer.stats(1).ratio > 0.90 && mixer.stats(1).ratio < 0.94);
    }
    {
        nvj::AudioMixer mixer;
        CaptureSink sink;
        mixer.setSink(&sink);
        mixer.setInput(0, true, 1.0f);
        mixer.setInput(1, true, 2.0f);
        mixer.setInput(2, false, 1.0f);
        for (int i = 0; i < 90; ++i) {
            feedConstant(mixer, 0, 0.2f, 48000, dt);
            feedConstant(mixer, 1, 0.1f, 48000, dt);
            feedConstant(mixer, 2, 0.5f, 48000, dt);
            mixer.update(dt);
        }
        CHECK(mixer.contributing() == 2);
        CHECK(tailNear(sink.samples, 4000, 0.4f, 0.002f));
    }
    {
        nvj::AudioMixer mixer;
        CaptureSink sink;
        mixer.setSink(&sink);
        for (int i = 0; i < 90; ++i) {
            feedConstant(mixer, 0, 0.8f, 48000, dt);
            feedConstant(mixer, 1, 0.8f, 48000, dt);
            mixer.update(dt);
        }
        CHECK(tailNear(sink.samples, 4000, 1.0f, 0.0001f));
        float peak = 0.0f;
        for (float sample : sink.samples) {
            peak = std::max(peak, std::fabs(sample));
        }
        CHECK(peak <= 1.0f);
    }
    {
        nvj::AudioMixer mixer;
        for (int i = 0; i < 90; ++i) {
            feedConstant(mixer, 0, 0.2f, 48000, dt);
            feedConstant(mixer, 1, 0.1f, 48000, dt);
            mixer.update(dt);
        }
        CHECK(mixer.contributing() == 2);
        for (int i = 0; i < 90; ++i) {
            feedConstant(mixer, 0, 0.2f, 48000, dt);
            mixer.update(dt);
        }
        CHECK(mixer.contributing() == 1);
        for (int i = 0; i < 120; ++i) {
            mixer.update(dt);
        }
        CHECK(!mixer.active());
        CHECK(!mixer.features().active);
        mixer.setInput(-1, true, 1.0f);
        mixer.setInput(9, true, 1.0f);
        mixer.feed(-1, nullptr, 0, 48000);
        mixer.feed(9, nullptr, 10, 48000);
        mixer.reset();
        CHECK(!mixer.active());
    }
}

void testRecorderRouting() {
    auto bus = std::make_shared<Bus>();
    bus->plug("a", 48000);
    bus->plug("b", 44100);
    nvj::AudioHub hub(factoryFor(bus));
    hub.refreshDevices();
    CHECK(hub.input(0).select("a"));
    CHECK(hub.input(1).select("b"));
    CountingSink recorder;
    hub.setRecorder(&recorder);
    Tone a{bus, "a", 48000, 80.0, 0.3};
    Tone b{bus, "b", 44100, 440.0, 0.3};
    auto run = [&](int steps) {
        for (int i = 0; i < steps; ++i) {
            a.tick(1.0 / 60.0);
            b.tick(1.0 / 60.0);
            hub.update(1.0 / 60.0, 120.0f);
        }
    };

    CHECK(hub.recorderRoute() == 0);
    CHECK(hub.recorderRate() == 48000);
    run(60);
    CHECK(recorder.calls > 0 && recorder.lastRate == 48000);
    const size_t afterFirst = recorder.samples;

    hub.setRecorderRoute(1);
    CHECK(hub.recorderRoute() == 1);
    CHECK(hub.recorderRate() == 44100);
    run(60);
    CHECK(recorder.lastRate == 44100);
    CHECK(recorder.samples > afterFirst);
    const size_t afterSecond = recorder.samples;
    const double expected = 44100.0;
    CHECK(std::fabs(static_cast<double>(recorder.samples - afterFirst) - expected) < expected * 0.05);

    hub.setRecorderRoute(nvj::kAudioRouteMix);
    CHECK(hub.recorderRate() == nvj::AudioMixer::kRate);
    run(60);
    CHECK(recorder.lastRate == nvj::AudioMixer::kRate);
    CHECK(std::fabs(static_cast<double>(recorder.samples - afterSecond) - 48000.0) < 48000.0 * 0.1);
    const size_t afterMix = recorder.samples;

    hub.lockRecorderRoute(true);
    hub.setRecorderRoute(0);
    CHECK(hub.recorderRoute() == nvj::kAudioRouteMix);
    run(30);
    CHECK(recorder.lastRate == nvj::AudioMixer::kRate);
    CHECK(recorder.samples > afterMix);
    hub.lockRecorderRoute(false);
    hub.setRecorderRoute(2);
    CHECK(hub.recorderRoute() == 2);
    CHECK(hub.recorderRate() == 0);
    const size_t beforeSilence = recorder.samples;
    run(30);
    CHECK(recorder.samples == beforeSilence);

    hub.setRecorder(nullptr);
    hub.setRecorderRoute(0);
    run(30);
    CHECK(recorder.samples == beforeSilence);
    hub.setRecorderRoute(77);
    CHECK(hub.recorderRoute() == nvj::kAudioRouteMix);
}

void testRouteNames() {
    CHECK(nvj::audioRouteFromName("1") == 0);
    CHECK(nvj::audioRouteFromName("2") == 1);
    CHECK(nvj::audioRouteFromName("3") == 2);
    CHECK(nvj::audioRouteFromName("4") == 3);
    CHECK(nvj::audioRouteFromName("mix") == nvj::kAudioRouteMix);
    CHECK(nvj::audioRouteFromName("") == 0);
    CHECK(nvj::audioRouteFromName("5") == 4);
    CHECK(nvj::audioRouteFromName("8") == 7);
    CHECK(nvj::audioRouteFromName("9") == 0);
    CHECK(nvj::audioRouteFromName("0") == 0);
    CHECK(nvj::audioRouteFromName("garbage") == 0);
    for (int route = 0; route <= nvj::kAudioRouteMix; ++route) {
        CHECK(nvj::audioRouteFromName(nvj::audioRouteName(route)) == route);
    }
    CHECK(std::string(nvj::audioRouteName(-4)) == "1");
    CHECK(std::string(nvj::audioRouteName(40)) == "mix");
}

void testModulationSources() {
    CHECK(nvj::BandAudio1Kick == nvj::BandAudio1Bass + 4);
    CHECK(nvj::BandAudio4Kick + 1 == nvj::BandMixxxCrossfader);
    CHECK(nvj::BandMixxxCue + 1 == nvj::BandGroupSound1);
    CHECK(nvj::BandPitch == nvj::BandGroupSound8 + 1 && nvj::BandNote + 1 == nvj::BandAudio5Bass && nvj::BandAudio8Kick + 1 == nvj::BandBodyTopX && nvj::BandCrossfader == nvj::BandBodyRightY + 1 && nvj::BandRemote1 == nvj::BandCrossfader + 1 && nvj::BandSnare == nvj::BandRemote8 + 1 && nvj::BandDrop + 1 == nvj::AudioBandCount);
    CHECK(nvj::kAudioInputMax * nvj::kInputBandCount == (nvj::BandAudio4Kick + 1 - nvj::BandAudio1Bass) + (nvj::BandAudio8Kick + 1 - nvj::BandAudio5Bass));
    CHECK(nvj::audioInputBandOffset(nvj::BandAudio5Bass) == 20 && nvj::audioInputBandOffset(nvj::BandAudio8Kick) == 39 && nvj::audioInputBandOffset(nvj::BandNote) == -1);
    CHECK(std::string(nvj::audioBandName(nvj::BandAudio8Kick)) == "Audio 8 Kick" && nvj::audioBandFromName("Audio 6 Mid") == nvj::BandAudio6Bass + 1);
    CHECK(nvj::isAudioInputBandStart(nvj::BandAudio7Bass) && !nvj::isAudioInputBandStart(nvj::BandAudio7Bass + 1));
    CHECK(!nvj::isAudioInputSource(nvj::BandOff));
    CHECK(!nvj::isAudioInputSource(nvj::BandKick));
    CHECK(!nvj::isAudioInputSource(nvj::BandPersonCount));
    CHECK(!nvj::isAudioInputSource(nvj::BandAudio1Bass - 1));
    CHECK(nvj::isAudioInputSource(nvj::BandAudio1Bass));
    CHECK(nvj::isAudioInputSource(nvj::BandAudio4Kick));
    CHECK(!nvj::isAudioInputSource(nvj::BandAudio4Kick + 1));
    CHECK(nvj::isAudioInputSource(nvj::BandAudio5Bass) && nvj::isAudioInputSource(nvj::BandAudio8Kick));

    nvj::AudioInputBands inputs;
    for (int i = 0; i < nvj::kAudioInputMax; ++i) {
        inputs.active[static_cast<size_t>(i)] = i != 2;
        for (int band = 0; band < nvj::kInputBandCount; ++band) {
            inputs.value[static_cast<size_t>(i)][static_cast<size_t>(band)] = 0.1f * static_cast<float>(i + 1) + 0.01f * static_cast<float>(band);
        }
    }
    nvj::AudioFeatures features;
    nvj::Modulators modulators;
    for (int i = 0; i < nvj::kAudioInputMax; ++i) {
        for (int band = 0; band < nvj::kInputBandCount; ++band) {
            const int source = i < 4 ? nvj::BandAudio1Bass + i * nvj::kInputBandCount + band : nvj::BandAudio5Bass + (i - 4) * nvj::kInputBandCount + band;
            const float value = nvj::modulationSource(source, features, modulators, 0.0, 4, -1.0, &inputs);
            if (i == 2) {
                CHECK(value == 0.0f);
            } else {
                CHECK(std::fabs(value - (0.1f * static_cast<float>(i + 1) + 0.01f * static_cast<float>(band))) < 1.0e-6f);
            }
            CHECK(nvj::modulationSource(source, features, modulators, 0.0, 4) == 0.0f);
        }
    }
    CHECK(nvj::modulationSource(nvj::BandAudio1Bass, features, modulators, 0.0, 4, -1.0, &inputs) > 0.0f);

    for (int source = nvj::BandAudio1Bass; source <= nvj::BandAudio4Kick; ++source) {
        const char* name = nvj::audioBandName(source);
        CHECK(name != nullptr && name[0] == 'A');
        CHECK(nvj::audioBandFromName(name) == source);
    }
    CHECK(std::string(nvj::audioBandName(nvj::BandAudio1Bass)) == "Audio 1 Bass");
    CHECK(std::string(nvj::audioBandName(nvj::BandAudio3Bass + 3)) == "Audio 3 Level");
    CHECK(std::string(nvj::audioBandName(nvj::BandAudio4Kick)) == "Audio 4 Kick");
    CHECK(nvj::audioBandFromName("Audio 5 Bass") == nvj::BandAudio5Bass);
    CHECK(nvj::audioBandFromName("Audio 8 Kick") == nvj::BandAudio8Kick);
    CHECK(nvj::audioBandFromName("Audio 9 Bass") == nvj::BandOff);
}

void testInputBandsEdges() {
    nvj::AudioInputBands bands;
    CHECK(bands.band(0, 1) == 0.0f);
    bands.active[1] = true;
    bands.value[1] = {0.1f, 0.2f, 0.3f, 0.4f, 0.5f};
    CHECK(bands.band(1, 1) == 0.1f);
    CHECK(bands.band(1, 5) == 0.5f);
    CHECK(bands.band(1, 0) == 0.0f);
    CHECK(bands.band(1, 6) == 0.0f);
    CHECK(bands.band(1, -1) == 0.0f);
    CHECK(bands.band(-1, 1) == 0.0f);
    CHECK(bands.band(4, 1) == 0.0f);
    CHECK(bands.band(0, 1) == 0.0f);
}

}

int main() {
    testMixOnlyWhenUsed();
    testRateMatcher();
    testSystemLifecycle();
    testNoRenderBlock();
    testCancelAndShutdown();
    testHubAnalysis();
    reportCost();
    testHubIndependentFromMixSwitch();
    testMixer();
    testRecorderRouting();
    testRouteNames();
    testModulationSources();
    testInputBandsEdges();
    return testing::finish();
}
