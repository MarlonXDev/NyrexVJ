#include "check.hpp"

#include "audio/audio_input.hpp"
#include "audio/wasapi_util.hpp"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#define CHECK(expr) testing::check((expr), #expr, __LINE__)

namespace {

using Clock = std::chrono::steady_clock;
using nvj::wasapi::ComPtr;

constexpr double kTone = 440.0;
constexpr int kMissingEndCode = 3;

double secondsSince(Clock::time_point start) {
    return std::chrono::duration<double>(Clock::now() - start).count();
}

void sleepMs(int milliseconds) {
    std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
}

class Watchdog {
public:
    Watchdog() : thread_([this]() { watch(); }) {}
    ~Watchdog() {
        done_.store(true);
        thread_.join();
    }
    void step(const char* name) {
        std::printf("- %s\n", name);
        std::fflush(stdout);
        name_.store(name);
        began_.store(GetTickCount64());
    }

private:
    void watch() {
        while (!done_.load()) {
            sleepMs(200);
            const ULONGLONG began = began_.load();
            if (began != 0 && GetTickCount64() - began > 150000) {
                std::fprintf(stderr, "FAILED: \"%s\" did not end within 150 seconds\n", name_.load());
                std::fflush(stderr);
                TerminateProcess(GetCurrentProcess(), kMissingEndCode);
            }
        }
    }

    std::atomic<const char*> name_{""};
    std::atomic<ULONGLONG> began_{0};
    std::atomic<bool> done_{false};
    std::thread thread_;
};

class Tone {
public:
    Tone() {
        std::atomic<int> state{0};
        thread_ = std::thread([this, &state]() { play(state); });
        while (state.load() == 0) {
            sleepMs(5);
        }
        playing_ = state.load() == 1;
    }
    ~Tone() {
        stop_.store(true);
        thread_.join();
    }
    bool playing() const { return playing_; }

private:
    void play(std::atomic<int>& state) {
        const nvj::wasapi::ComScope com;
        ComPtr<IMMDeviceEnumerator> enumerator;
        ComPtr<IMMDevice> device;
        ComPtr<IAudioClient> client;
        ComPtr<IAudioRenderClient> render;
        WAVEFORMATEX* format = nullptr;
        UINT32 size = 0;
        const bool opened = SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), enumerator.putVoid()))
            && SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, device.put()))
            && SUCCEEDED(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, client.putVoid()))
            && SUCCEEDED(client->GetMixFormat(&format)) && format != nullptr;
        if (!opened) {
            state.store(2);
            return;
        }
        const nvj::wasapi::WaveLayout layout = nvj::wasapi::layoutOf(*format);
        const bool ready = layout.isFloat && layout.bytesPerSample == 4
            && SUCCEEDED(client->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 2000000, 0, format, nullptr))
            && SUCCEEDED(client->GetBufferSize(&size))
            && SUCCEEDED(client->GetService(__uuidof(IAudioRenderClient), render.putVoid()));
        CoTaskMemFree(format);
        if (!ready) {
            state.store(2);
            return;
        }
        double phase = 0.0;
        fill(*client.get(), *render.get(), size, layout, phase);
        if (FAILED(client->Start())) {
            state.store(2);
            return;
        }
        state.store(1);
        while (!stop_.load()) {
            sleepMs(10);
            fill(*client.get(), *render.get(), size, layout, phase);
        }
        client->Stop();
    }

    static void fill(IAudioClient& client, IAudioRenderClient& render, UINT32 size, const nvj::wasapi::WaveLayout& layout, double& phase) {
        UINT32 queued = 0;
        BYTE* data = nullptr;
        if (FAILED(client.GetCurrentPadding(&queued)) || queued >= size || FAILED(render.GetBuffer(size - queued, &data)) || data == nullptr) {
            return;
        }
        float* samples = reinterpret_cast<float*>(data);
        for (UINT32 frame = 0; frame < size - queued; ++frame) {
            const float value = static_cast<float>(0.25 * std::sin(phase));
            phase += 2.0 * 3.14159265358979323846 * kTone / layout.rate;
            for (int channel = 0; channel < layout.channels; ++channel) {
                *samples++ = value;
            }
        }
        render.ReleaseBuffer(size - queued, 0);
    }

    std::atomic<bool> stop_{false};
    bool playing_ = false;
    std::thread thread_;
};

struct Heard {
    size_t frames = 0;
    double level = 0.0;
    double hertz = 0.0;
    bool finite = true;
};

Heard listen(nvj::AudioInput& input, double seconds) {
    std::vector<float> all;
    std::vector<float> block;
    const auto start = Clock::now();
    while (secondsSince(start) < seconds) {
        input.drain(block);
        for (size_t i = 0; i + 1 < block.size(); i += 2) {
            all.push_back(block[i]);
        }
        sleepMs(10);
    }
    Heard heard;
    heard.frames = all.size();
    int crossings = 0;
    double sum = 0.0;
    for (size_t i = 0; i < all.size(); ++i) {
        heard.finite = heard.finite && std::isfinite(all[i]);
        sum += static_cast<double>(all[i]) * all[i];
        if (i > 0 && (all[i - 1] < 0.0f) != (all[i] < 0.0f)) {
            ++crossings;
        }
    }
    if (!all.empty()) {
        heard.level = std::sqrt(sum / static_cast<double>(all.size()));
        heard.hertz = crossings / 2.0 / (static_cast<double>(all.size()) / input.sampleRate());
    }
    std::printf("  %zu frames, level %.4f, %.1f Hz\n", heard.frames, heard.level, heard.hertz);
    return heard;
}

std::string ownProgram() {
    std::wstring path(32768, L'\0');
    const DWORD size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    path.resize(size);
    const size_t slash = path.find_last_of(L"\\/");
    return nvj::wasapi::narrow(slash == std::wstring::npos ? path : path.substr(slash + 1));
}

bool startIn(nvj::AudioInput& input, const std::string& id, std::string& error, double limit) {
    const auto begin = Clock::now();
    const bool started = input.start(id, error);
    const double took = secondsSince(begin);
    std::printf("  start %s: %s after %.2f s %s\n", id.c_str(), started ? "runs" : "refused", took, error.c_str());
    CHECK(took < limit);
    CHECK(started == input.running());
    CHECK(started || !error.empty());
    return started;
}

void stopIn(nvj::AudioInput& input, double limit) {
    const auto begin = Clock::now();
    input.stop();
    const double took = secondsSince(begin);
    if (took >= limit) {
        std::printf("  stop took %.2f s\n", took);
    }
    CHECK(took < limit);
    CHECK(!input.running());
    CHECK(!input.waiting());
}

void testTheList() {
    const std::unique_ptr<nvj::AudioInput> input = nvj::createAudioInput();
    std::vector<nvj::AudioDevice> devices;
    for (int round = 0; round < 10; ++round) {
        devices = input->listDevices();
    }
    for (const nvj::AudioDevice& device : devices) {
        std::printf("  %s = %s%s\n", device.id.c_str(), device.name.c_str(), device.playing ? " (playing)" : "");
        CHECK(!device.id.empty());
        CHECK(!device.name.empty());
        CHECK((device.kind == nvj::AudioDeviceKind::Program) == nvj::programSourceFromId(device.id).valid());
    }
}

void testEveryDevice() {
    const std::unique_ptr<nvj::AudioInput> input = nvj::createAudioInput();
    for (const nvj::AudioDevice& device : input->listDevices()) {
        std::string error;
        if (device.kind != nvj::AudioDeviceKind::Program && startIn(*input, device.id, error, 20.0)) {
            CHECK(listen(*input, 0.3).finite);
        }
        stopIn(*input, 10.0);
    }
    std::string error;
    CHECK(!input->start("nothing like this", error));
    CHECK(!error.empty());
    CHECK(!input->start("out:{0.0.0.00000000}.{00000000-0000-0000-0000-000000000000}", error));
    CHECK(!error.empty());
}

void testAProgramThatDoesNotRun() {
    const std::unique_ptr<nvj::AudioInput> input = nvj::createAudioInput();
    std::string error;
    if (startIn(*input, nvj::programSourceId("nyrexvj-is-not-there.exe", false), error, 10.0)) {
        CHECK(input->waiting());
        sleepMs(1000);
        CHECK(input->running());
        CHECK(input->waiting());
        CHECK(listen(*input, 0.2).level == 0.0);
    }
    stopIn(*input, 3.0);
}

void testTheOwnProgram(bool tone) {
    const std::unique_ptr<nvj::AudioInput> input = nvj::createAudioInput();
    std::string error;
    if (startIn(*input, nvj::programSourceId(ownProgram(), false), error, 15.0)) {
        sleepMs(500);
        CHECK(!input->waiting());
        std::vector<float> early;
        input->drain(early);
        const Heard heard = listen(*input, 2.0);
        CHECK(heard.finite);
        if (tone) {
            CHECK(heard.frames > 48000);
            CHECK(heard.level > 0.05);
            CHECK(std::fabs(heard.hertz - kTone) < 25.0);
        }
    }
    stopIn(*input, 3.0);
}

void testEverythingElse(bool tone) {
    const std::unique_ptr<nvj::AudioInput> input = nvj::createAudioInput();
    std::string error;
    if (startIn(*input, nvj::programSourceId(ownProgram(), true), error, 15.0)) {
        sleepMs(500);
        std::vector<float> early;
        input->drain(early);
        const Heard heard = listen(*input, 1.0);
        CHECK(heard.finite);
        if (tone) {
            CHECK(heard.level < 0.01);
        }
    }
    stopIn(*input, 3.0);
}

void testQuickChanges() {
    const std::unique_ptr<nvj::AudioInput> input = nvj::createAudioInput();
    const std::string own = nvj::programSourceId(ownProgram(), false);
    const std::string others = nvj::programSourceId(ownProgram(), true);
    const std::string missing = nvj::programSourceId("nyrexvj-is-not-there.exe", false);
    std::string error;
    for (int round = 0; round < 12; ++round) {
        startIn(*input, round % 3 == 0 ? own : (round % 3 == 1 ? others : missing), error, 15.0);
        if (round % 4 == 3) {
            stopIn(*input, 3.0);
        }
    }
    stopIn(*input, 3.0);
    for (int round = 0; round < 6; ++round) {
        const std::unique_ptr<nvj::AudioInput> dropped = nvj::createAudioInput();
        dropped->start(round % 2 == 0 ? own : missing, error);
    }
}

void testTwoInputsAtOnce() {
    const std::unique_ptr<nvj::AudioInput> first = nvj::createAudioInput();
    const std::unique_ptr<nvj::AudioInput> second = nvj::createAudioInput();
    std::string error;
    const bool a = startIn(*first, nvj::programSourceId(ownProgram(), false), error, 15.0);
    const bool b = startIn(*second, nvj::programSourceId(ownProgram(), true), error, 15.0);
    sleepMs(500);
    CHECK(first->running() == a);
    CHECK(second->running() == b);
    stopIn(*first, 3.0);
    CHECK(second->running() == b);
    stopIn(*second, 3.0);
}

void testFromAWindowThread() {
    std::thread worker([]() {
        const HRESULT result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        {
            const std::unique_ptr<nvj::AudioInput> input = nvj::createAudioInput();
            input->listDevices();
            std::string error;
            startIn(*input, nvj::programSourceId(ownProgram(), false), error, 15.0);
            stopIn(*input, 3.0);
        }
        if (SUCCEEDED(result)) {
            CoUninitialize();
        }
    });
    worker.join();
}

}

int main() {
    Watchdog watchdog;
    watchdog.step("list the devices and programs");
    testTheList();
    watchdog.step("start every device once");
    testEveryDevice();
    const nvj::ProgramSoundSupport support = nvj::createAudioInput()->programSupport();
    std::printf("sound of one program: %s\n", support == nvj::ProgramSoundSupport::Available ? "available" : nvj::programSoundNote(support));
    watchdog.step("a program that does not run");
    testAProgramThatDoesNotRun();
    watchdog.step("the own program without sound");
    testTheOwnProgram(false);
    watchdog.step("open the tone");
    {
        const Tone tone;
        std::printf("tone: %s\n", tone.playing() ? "plays" : "no output device here, the sound itself is not compared");
        watchdog.step("the own program with a tone");
        testTheOwnProgram(tone.playing());
        watchdog.step("everything except the own program");
        testEverythingElse(tone.playing());
        watchdog.step("two inputs at once");
        testTwoInputsAtOnce();
        watchdog.step("close the tone");
    }
    watchdog.step("quick changes");
    testQuickChanges();
    watchdog.step("from a thread with a window apartment");
    testFromAWindowThread();
    watchdog.step("end");
    return testing::finish();
}
