#include "core/job_pool.hpp"

#include "core/log.hpp"
#include "platform/platform.hpp"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <exception>
#include <mutex>
#include <system_error>
#include <thread>
#include <vector>

namespace nvj {

namespace {

using Clock = std::chrono::steady_clock;

constexpr std::size_t kMostTimesThreads = 4;

Clock::duration spanOf(double seconds) {
    return std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(std::max(seconds, 0.0)));
}

Clock::time_point deadlineAfter(double seconds) {
    return Clock::now() + spanOf(seconds);
}

}

struct JobPool::State {
    struct Worker {
        std::thread thread;
        Clock::time_point since;
        bool busy = false;
        bool finished = false;
    };

    mutable std::mutex mutex;
    std::condition_variable wake;
    mutable std::condition_variable changed;
    std::string name;
    std::size_t maxThreads = 1;
    std::size_t waitingLimit = 1;
    Clock::duration stuckAfter{};
    std::deque<Job> jobs;
    std::deque<Job> abandoned;
    std::vector<Worker> workers;
    int running = 0;
    bool stopping = false;
    bool stopped = false;

    std::size_t alive() const {
        return static_cast<std::size_t>(std::count_if(workers.begin(), workers.end(), [](const Worker& worker) { return !worker.finished; }));
    }

    std::size_t threadsAllowed() const {
        const Clock::time_point limit = Clock::now() - stuckAfter;
        const auto stuck = std::count_if(workers.begin(), workers.end(), [limit](const Worker& worker) { return worker.busy && worker.since < limit; });
        return std::min(maxThreads + static_cast<std::size_t>(stuck), maxThreads * kMostTimesThreads);
    }

    ~State() {
        for (Worker& worker : workers) {
            if (worker.thread.joinable()) {
                worker.thread.detach();
            }
        }
    }
};

JobPool::JobPool(std::string name, int threads, std::size_t waitingLimit, double stuckSeconds) : state_(std::make_shared<State>()) {
    state_->name = std::move(name);
    state_->maxThreads = static_cast<std::size_t>(std::max(threads, 1));
    state_->waitingLimit = std::max<std::size_t>(waitingLimit, 1);
    state_->stuckAfter = spanOf(stuckSeconds);
}

JobPool::~JobPool() {
    stop(3.0);
}

void JobPool::run(const std::shared_ptr<State>& state, std::size_t index) {
    platform::setCurrentThreadBackground(true);
    std::unique_lock<std::mutex> lock(state->mutex);
    for (;;) {
        state->wake.wait(lock, [&state]() { return state->stopping || !state->jobs.empty(); });
        if (state->stopping) {
            break;
        }
        Job job = std::move(state->jobs.front());
        state->jobs.pop_front();
        ++state->running;
        state->workers[index].busy = true;
        state->workers[index].since = Clock::now();
        lock.unlock();
        try {
            job();
        } catch (const std::exception& problem) {
            logLine(state->name + ": " + problem.what());
        } catch (...) {
            logLine(state->name + ": a job failed without a message");
        }
        job = nullptr;
        lock.lock();
        --state->running;
        state->workers[index].busy = false;
        state->changed.notify_all();
        if (state->alive() > state->threadsAllowed()) {
            break;
        }
    }
    state->workers[index].finished = true;
    std::deque<Job> abandoned;
    abandoned.swap(state->abandoned);
    state->changed.notify_all();
    lock.unlock();
}

bool JobPool::grow(const std::shared_ptr<State>& state, std::size_t incoming) {
    const std::size_t alive = state->alive();
    if (static_cast<std::size_t>(state->running) + state->jobs.size() + incoming <= alive || alive >= state->threadsAllowed()) {
        return alive > 0;
    }
    std::vector<State::Worker>& workers = state->workers;
    std::size_t index = 0;
    while (index < workers.size() && !workers[index].finished) {
        ++index;
    }
    if (index == workers.size()) {
        workers.emplace_back();
    } else if (workers[index].thread.joinable()) {
        workers[index].thread.detach();
    }
    workers[index].finished = true;
    try {
        workers[index].thread = std::thread([state, index]() { run(state, index); });
        workers[index].finished = false;
    } catch (const std::system_error& problem) {
        logLine(state->name + ": no further thread could be started: " + problem.what());
        return alive > 0;
    }
    return true;
}

bool JobPool::add(Job& job, bool urgent, bool limited) {
    {
        std::lock_guard<std::mutex> lock(state_->mutex);
        State& state = *state_;
        if (state.stopping || !job) {
            return false;
        }
        const bool full = limited && !urgent && state.jobs.size() >= state.waitingLimit;
        if (!grow(state_, full ? 0 : 1) || full) {
            return false;
        }
        if (urgent) {
            state.jobs.push_front(std::move(job));
        } else {
            state.jobs.push_back(std::move(job));
        }
    }
    state_->wake.notify_one();
    return true;
}

bool JobPool::tryPost(Job job, bool urgent) {
    return add(job, urgent, true);
}

void JobPool::post(Job job) {
    if (!add(job, false, false)) {
        job();
    }
}

void JobPool::relieve() {
    std::lock_guard<std::mutex> lock(state_->mutex);
    if (!state_->stopping && !state_->jobs.empty()) {
        grow(state_, 0);
    }
}

std::size_t JobPool::waiting() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->jobs.size();
}

int JobPool::running() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->running;
}

int JobPool::threads() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return static_cast<int>(state_->alive());
}

bool JobPool::waitIdle(double timeoutSeconds) const {
    std::unique_lock<std::mutex> lock(state_->mutex);
    return state_->changed.wait_until(lock, deadlineAfter(timeoutSeconds), [this]() { return state_->running == 0 && state_->jobs.empty(); });
}

bool JobPool::stop(double timeoutSeconds) {
    std::unique_lock<std::mutex> lock(state_->mutex);
    if (state_->stopped) {
        return true;
    }
    state_->stopping = true;
    std::deque<Job> dropped;
    dropped.swap(state_->jobs);
    state_->wake.notify_all();
    const auto allFinished = [this]() { return std::all_of(state_->workers.begin(), state_->workers.end(), [](const State::Worker& worker) { return worker.finished; }); };
    const bool finished = state_->changed.wait_until(lock, deadlineAfter(timeoutSeconds), allFinished);
    state_->stopped = true;
    if (!finished) {
        state_->abandoned.swap(dropped);
    }
    std::vector<std::thread> joinable;
    std::size_t left = 0;
    for (State::Worker& worker : state_->workers) {
        if (!worker.thread.joinable()) {
            continue;
        }
        if (worker.finished) {
            joinable.push_back(std::move(worker.thread));
        } else {
            worker.thread.detach();
            ++left;
        }
    }
    lock.unlock();
    for (std::thread& thread : joinable) {
        thread.join();
    }
    if (left > 0) {
        logLine(state_->name + ": " + std::to_string(left) + " job(s) did not end in time and are left behind");
    }
    return finished;
}

}
