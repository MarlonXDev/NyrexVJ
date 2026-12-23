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

std::chrono::steady_clock::time_point deadlineAfter(double seconds) {
    return std::chrono::steady_clock::now() + std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(std::max(seconds, 0.0)));
}

}

struct JobPool::State {
    struct Worker {
        std::thread thread;
        bool finished = false;
    };

    mutable std::mutex mutex;
    std::condition_variable wake;
    mutable std::condition_variable changed;
    std::string name;
    std::size_t maxThreads = 1;
    std::size_t waitingLimit = 1;
    std::deque<Job> jobs;
    std::vector<Worker> workers;
    int running = 0;
    bool stopping = false;
    bool stopped = false;

    ~State() {
        for (Worker& worker : workers) {
            if (worker.thread.joinable()) {
                worker.thread.detach();
            }
        }
    }
};

JobPool::JobPool(std::string name, int threads, std::size_t waitingLimit) : state_(std::make_shared<State>()) {
    state_->name = std::move(name);
    state_->maxThreads = static_cast<std::size_t>(std::max(threads, 1));
    state_->waitingLimit = std::max<std::size_t>(waitingLimit, 1);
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
        state->changed.notify_all();
    }
    state->workers[index].finished = true;
    state->changed.notify_all();
}

bool JobPool::add(Job job, bool urgent, bool limited) {
    {
        std::lock_guard<std::mutex> lock(state_->mutex);
        State& state = *state_;
        if (state.stopping || !job || (limited && !urgent && state.jobs.size() >= state.waitingLimit)) {
            return false;
        }
        const std::size_t busy = static_cast<std::size_t>(state.running) + state.jobs.size();
        if (busy >= state.workers.size() && state.workers.size() < state.maxThreads) {
            state.workers.reserve(state.maxThreads);
            state.workers.emplace_back();
            const std::size_t index = state.workers.size() - 1;
            try {
                state.workers.back().thread = std::thread([shared = state_, index]() { run(shared, index); });
            } catch (const std::system_error& problem) {
                state.workers.pop_back();
                logLine(state.name + ": no further thread could be started: " + problem.what());
                if (state.workers.empty()) {
                    return false;
                }
            }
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
    return add(std::move(job), urgent, true);
}

void JobPool::post(Job job) {
    if (!add(job, false, false)) {
        job();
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
