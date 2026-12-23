#include "check.hpp"

#include "core/settings.hpp"
#include "core/settings_saver.hpp"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <thread>

namespace {

using namespace nvj;

void sleepMs(int ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

struct Counted {
    std::atomic<int> writes{0};
    std::atomic<int> lastBudget{-1};
    std::atomic<int> delayMs{0};
    std::atomic<bool> fail{false};

    SettingsSaver::Write write() {
        return [this](const Settings& settings) {
            sleepMs(delayMs.load());
            if (fail.load()) {
                throw std::runtime_error("the drive is gone");
            }
            lastBudget.store(settings.gpuMemoryBudgetMb);
            writes.fetch_add(1);
            return true;
        };
    }
};

void testManyChangesOneWrite() {
    Counted counted;
    SettingsSaver saver(counted.write());
    Settings settings;
    CHECK(!saver.accept(settings));
    saver.start();
    saver.start();
    for (int i = 0; i < 40; ++i) {
        settings.gpuMemoryBudgetMb = 1000 + i;
        CHECK(saver.accept(settings));
        sleepMs(2);
    }
    CHECK(counted.writes.load() == 0);
    for (int i = 0; i < 400 && counted.writes.load() == 0; ++i) {
        sleepMs(10);
    }
    CHECK(counted.writes.load() == 1);
    CHECK(counted.lastBudget.load() == 1039);
    CHECK(saver.finish(5.0));
    CHECK(counted.writes.load() == 1);
    CHECK(!saver.accept(settings));
}

void testNoChangeWaitsForever() {
    Counted counted;
    SettingsSaver saver(counted.write());
    saver.start();
    Settings settings;
    const auto began = std::chrono::steady_clock::now();
    while (counted.writes.load() == 0 && std::chrono::steady_clock::now() - began < std::chrono::seconds(10)) {
        saver.accept(settings);
        sleepMs(20);
    }
    CHECK(counted.writes.load() >= 1);
}

void testFlushDirectAndFinish() {
    Counted counted;
    SettingsSaver saver(counted.write());
    saver.start();
    Settings settings;
    settings.gpuMemoryBudgetMb = 500;
    saver.accept(settings);
    CHECK(saver.flush());
    CHECK(counted.writes.load() == 1 && counted.lastBudget.load() == 500);
    settings.gpuMemoryBudgetMb = 600;
    saver.accept(settings);
    {
        const auto writing = saver.beginDirectWrite();
        CHECK(writing.owns_lock());
    }
    CHECK(saver.finish(5.0));
    CHECK(counted.writes.load() == 1);
    saver.start();
    settings.gpuMemoryBudgetMb = 700;
    CHECK(saver.accept(settings));
    CHECK(saver.finish(5.0));
    CHECK(counted.writes.load() == 2 && counted.lastBudget.load() == 700);
}

void testSlowAndFailingDrive() {
    Counted counted;
    counted.delayMs.store(400);
    SettingsSaver saver(counted.write());
    saver.start();
    Settings settings;
    saver.accept(settings);
    sleepMs(350);
    const auto began = std::chrono::steady_clock::now();
    for (int i = 0; i < 20; ++i) {
        saver.accept(settings);
    }
    CHECK(std::chrono::steady_clock::now() - began < std::chrono::milliseconds(200));
    counted.fail.store(true);
    CHECK(!saver.flush());
    counted.fail.store(false);
    counted.delayMs.store(0);
    settings.gpuMemoryBudgetMb = 900;
    saver.accept(settings);
    CHECK(saver.finish(5.0));
    CHECK(counted.lastBudget.load() == 900);
}

void testRealFile() {
    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / "nyrexvj_settings_saver_test";
    std::error_code ec;
    fs::remove_all(folder, ec);
    fs::create_directories(folder, ec);
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", folder.string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", folder.string().c_str(), 1);
#endif
    settingsSaver().start();
    Settings settings;
    settings.gpuMemoryBudgetMb = 3000;
    CHECK(saveSettings(settings));
    Settings back;
    CHECK(loadSettings(back));
    CHECK(back.gpuMemoryBudgetMb == 3000);
    settings.gpuMemoryBudgetMb = 4000;
    CHECK(saveSettings(settings));
    settings.gpuMemoryBudgetMb = 5000;
    std::string problem;
    CHECK(saveSettings(settings, &problem));
    CHECK(settingsSaver().finish(5.0));
    CHECK(loadSettings(back));
    CHECK(back.gpuMemoryBudgetMb == 5000);
    settings.gpuMemoryBudgetMb = 6000;
    CHECK(saveSettings(settings));
    CHECK(loadSettings(back));
    CHECK(back.gpuMemoryBudgetMb == 6000);
    fs::remove_all(folder, ec);
}

}

int main() {
    testManyChangesOneWrite();
    testNoChangeWaitsForever();
    testFlushDirectAndFinish();
    testSlowAndFailingDrive();
    testRealFile();
    return testing::finish();
}
