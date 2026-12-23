#include "core/settings_saver.hpp"

#include "core/guarded.hpp"
#include "platform/platform.hpp"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <optional>
#include <thread>
#include <utility>

namespace nvj {

namespace {

using Clock = std::chrono::steady_clock;

constexpr auto kQuietTime = std::chrono::milliseconds(300);
constexpr auto kLongestWait = std::chrono::milliseconds(1500);

}

struct SettingsSaver::State {
    std::mutex writing;
    std::mutex mutex;
    std::condition_variable wake;
    std::condition_variable ended;
    std::optional<Settings> waiting;
    Clock::time_point firstRequest;
    Clock::time_point lastRequest;
    bool running = false;
    bool finished = true;
    bool lastWritten = true;
    Write write;
    std::thread thread;
};

SettingsSaver::SettingsSaver(Write write) : state_(std::make_shared<State>()) {
    state_->write = std::move(write);
}

SettingsSaver::~SettingsSaver() {
    finish(5.0);
}

bool SettingsSaver::writeWaiting(State& state) {
    const std::lock_guard<std::mutex> writing(state.writing);
    std::optional<Settings> settings;
    {
        const std::lock_guard<std::mutex> lock(state.mutex);
        settings.swap(state.waiting);
    }
    if (settings) {
        state.lastWritten = false;
        runGuarded("Saving the settings", [&]() { state.lastWritten = state.write(*settings); });
    }
    return state.lastWritten;
}

void SettingsSaver::run(const std::shared_ptr<State>& state) {
    platform::setCurrentThreadBackground(true);
    std::unique_lock<std::mutex> lock(state->mutex);
    while (state->running || state->waiting) {
        state->wake.wait(lock, [&state]() { return !state->running || state->waiting; });
        while (state->running && state->waiting) {
            const Clock::time_point due = std::min(state->lastRequest + kQuietTime, state->firstRequest + kLongestWait);
            if (Clock::now() >= due) {
                break;
            }
            state->wake.wait_until(lock, due);
        }
        lock.unlock();
        writeWaiting(*state);
        lock.lock();
    }
    state->finished = true;
    state->ended.notify_all();
}

void SettingsSaver::start() {
    const std::lock_guard<std::mutex> lock(state_->mutex);
    if (state_->running || !state_->finished) {
        return;
    }
    if (state_->thread.joinable()) {
        state_->thread.join();
    }
    state_->running = true;
    state_->finished = false;
    state_->thread = std::thread([state = state_]() { run(state); });
}

bool SettingsSaver::accept(const Settings& settings) {
    {
        const std::lock_guard<std::mutex> lock(state_->mutex);
        if (!state_->running) {
            return false;
        }
        state_->lastRequest = Clock::now();
        if (!state_->waiting) {
            state_->firstRequest = state_->lastRequest;
        }
        state_->waiting = settings;
    }
    state_->wake.notify_all();
    return true;
}

std::unique_lock<std::mutex> SettingsSaver::beginDirectWrite() {
    std::unique_lock<std::mutex> writing(state_->writing);
    const std::lock_guard<std::mutex> lock(state_->mutex);
    state_->waiting.reset();
    return writing;
}

bool SettingsSaver::flush() {
    return writeWaiting(*state_);
}

bool SettingsSaver::finish(double timeoutSeconds) {
    std::unique_lock<std::mutex> lock(state_->mutex);
    state_->running = false;
    state_->wake.notify_all();
    if (!state_->thread.joinable()) {
        return true;
    }
    const auto timeout = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(std::max(timeoutSeconds, 0.0)));
    const bool finished = state_->ended.wait_for(lock, timeout, [this]() { return state_->finished; });
    std::thread thread = std::move(state_->thread);
    lock.unlock();
    if (finished) {
        thread.join();
    } else {
        thread.detach();
        logLine("The settings could not be written in time");
    }
    return finished;
}

}
