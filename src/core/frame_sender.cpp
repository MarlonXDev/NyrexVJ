#include "core/frame_sender.hpp"
#include "core/guarded.hpp"

#include "core/log.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <exception>
#include <mutex>
#include <thread>
#include <vector>

namespace nvj {

namespace {

using Clock = std::chrono::steady_clock;

constexpr auto kReceiverPollInterval = std::chrono::milliseconds(100);
constexpr auto kLongestWaitForOlder = std::chrono::seconds(3);
constexpr auto kOlderPollInterval = std::chrono::milliseconds(20);
std::mutex stoppedMutex;

}

struct FrameSender::State {
    mutable std::mutex mutex;
    std::condition_variable wake;
    std::condition_variable ended;
    std::shared_ptr<FrameSink> sink;
    std::shared_ptr<FrameLease> waiting;
    std::vector<std::shared_ptr<State>> older;
    std::atomic<int> receivers{0};
    std::atomic<bool> stopping{false};
    bool finished = false;
    FrameSenderStatus status;
    std::thread thread;

    ~State() {
        if (thread.joinable()) {
            thread.detach();
        }
    }
};

std::vector<std::shared_ptr<FrameSender::State>>& FrameSender::stoppedSenders() {
    static std::vector<std::shared_ptr<State>> list;
    return list;
}

void FrameSender::joinFinished() {
    std::lock_guard<std::mutex> lock(stoppedMutex);
    std::vector<std::shared_ptr<State>>& list = stoppedSenders();
    for (size_t i = 0; i < list.size();) {
        bool finished = false;
        {
            std::lock_guard<std::mutex> stateLock(list[i]->mutex);
            finished = list[i]->finished;
        }
        if (finished) {
            list[i]->thread.join();
            list.erase(list.begin() + static_cast<std::ptrdiff_t>(i));
        } else {
            ++i;
        }
    }
}

FrameSender::FrameSender() = default;

FrameSender::~FrameSender() {
    stop();
}

void FrameSender::waitForOlder(State& state) {
    const Clock::time_point deadline = Clock::now() + kLongestWaitForOlder;
    for (const std::shared_ptr<State>& older : state.older) {
        std::unique_lock<std::mutex> lock(older->mutex);
        while (!older->finished && !state.stopping.load() && Clock::now() < deadline) {
            older->ended.wait_for(lock, kOlderPollInterval);
        }
    }
    state.older.clear();
}

void FrameSender::run(const std::shared_ptr<State>& state) {
    struct AtEnd {
        State& state;
        ~AtEnd() {
            state.receivers.store(0);
            {
                std::lock_guard<std::mutex> lock(state.mutex);
                if (state.waiting) {
                    state.waiting->drop();
                    state.waiting.reset();
                }
                state.finished = true;
            }
            state.ended.notify_all();
        }
    } atEnd{*state};
    waitForOlder(*state);
    FrameSink& sink = *state->sink;
    std::string error;
    bool open = false;
    try {
        open = !state->stopping.load() && sink.open(error);
    } catch (const std::exception& problem) {
        error = problem.what();
    }
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        state->status.state = open ? FrameSenderState::Running : FrameSenderState::Failed;
        state->status.error = error;
    }
    bool loadFailed = false;
    Clock::time_point pollAt = Clock::now();
    while (open && !state->stopping.load()) {
        if (Clock::now() >= pollAt) {
            pollAt = Clock::now() + kReceiverPollInterval;
            const int receivers = sink.receivers();
            const std::string address = sink.address();
            state->receivers.store(receivers);
            std::lock_guard<std::mutex> lock(state->mutex);
            state->status.address = address;
        }
        std::shared_ptr<FrameLease> lease;
        {
            std::unique_lock<std::mutex> lock(state->mutex);
            state->wake.wait_until(lock, pollAt, [&state]() { return state->stopping.load() || state->waiting != nullptr; });
            lease = std::move(state->waiting);
            state->waiting.reset();
        }
        if (!lease) {
            continue;
        }
        if (!lease->beginRead()) {
            continue;
        }
        bool loaded = false;
        try {
            loaded = sink.load(lease->view());
        } catch (const std::exception& problem) {
            if (!loadFailed) {
                loadFailed = true;
                logLine(std::string("Output sender: a picture could not be prepared: ") + problem.what());
            }
        }
        lease->endRead();
        lease.reset();
        if (!loaded || state->stopping.load()) {
            continue;
        }
        const Clock::time_point began = Clock::now();
        sink.transmit();
        const double ms = std::chrono::duration<double, std::milli>(Clock::now() - began).count();
        std::lock_guard<std::mutex> lock(state->mutex);
        ++state->status.sent;
        state->status.transmitMs = state->status.sent == 1 ? ms : state->status.transmitMs * 0.95 + ms * 0.05;
    }
    sink.close();
}

bool FrameSender::start(std::shared_ptr<FrameSink> sink) {
    stop();
    joinFinished();
    if (!sink) {
        return false;
    }
    const std::shared_ptr<State> state = std::make_shared<State>();
    state->sink = std::move(sink);
    state->status.state = FrameSenderState::Opening;
    {
        std::lock_guard<std::mutex> lock(stoppedMutex);
        state->older = stoppedSenders();
    }
    state->thread = std::thread(guarded("Output sender", [state]() { run(state); }));
    state_ = state;
    return true;
}

void FrameSender::stop() {
    if (!state_) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(state_->mutex);
        state_->stopping.store(true);
        if (state_->waiting) {
            state_->waiting->drop();
            state_->waiting.reset();
        }
    }
    state_->wake.notify_all();
    {
        std::lock_guard<std::mutex> lock(stoppedMutex);
        stoppedSenders().push_back(std::move(state_));
    }
    state_.reset();
}

bool FrameSender::active() const {
    if (!state_) {
        return false;
    }
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->status.state == FrameSenderState::Opening || state_->status.state == FrameSenderState::Running;
}

int FrameSender::receivers() const {
    return state_ ? state_->receivers.load() : 0;
}

bool FrameSender::offer(const std::shared_ptr<FrameLease>& lease) {
    if (!state_ || !lease) {
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(state_->mutex);
        if (state_->finished || state_->stopping.load() || state_->status.state != FrameSenderState::Running) {
            return false;
        }
        if (state_->waiting) {
            state_->waiting->drop();
            ++state_->status.replaced;
        }
        lease->offer();
        state_->waiting = lease;
    }
    state_->wake.notify_one();
    return true;
}

FrameSenderStatus FrameSender::status() const {
    if (!state_) {
        return FrameSenderStatus{};
    }
    std::lock_guard<std::mutex> lock(state_->mutex);
    FrameSenderStatus status = state_->status;
    status.receivers = state_->receivers.load();
    return status;
}

bool FrameSender::finishStopped(double timeoutSeconds) {
    const Clock::time_point deadline = Clock::now() + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(std::max(timeoutSeconds, 0.0)));
    std::vector<std::shared_ptr<State>> list;
    {
        std::lock_guard<std::mutex> lock(stoppedMutex);
        list.swap(stoppedSenders());
    }
    bool all = true;
    for (const std::shared_ptr<State>& state : list) {
        bool finished = false;
        {
            std::unique_lock<std::mutex> lock(state->mutex);
            finished = state->ended.wait_until(lock, deadline, [&state]() { return state->finished; });
        }
        if (finished) {
            state->thread.join();
        } else {
            state->thread.detach();
            all = false;
        }
    }
    if (!all) {
        logLine("Output sender: a sender did not stop in time and is left behind");
    }
    return all;
}

}
