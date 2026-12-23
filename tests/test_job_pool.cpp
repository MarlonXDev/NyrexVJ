#include "check.hpp"

#include "core/job_pool.hpp"

#include <atomic>
#include <chrono>
#include <future>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <vector>

using nvj::JobPool;

namespace {

using Clock = std::chrono::steady_clock;

double millisecondsSince(Clock::time_point began) {
    return std::chrono::duration<double, std::milli>(Clock::now() - began).count();
}

void testLimit() {
    JobPool pool("test limit", 2, 3);
    std::promise<void> gate;
    std::shared_future<void> open = gate.get_future().share();
    std::atomic<int> ran{0};
    const auto blocked = [open, &ran]() {
        open.wait();
        ++ran;
    };
    CHECK(pool.threads() == 0);
    int accepted = 0;
    const Clock::time_point began = Clock::now();
    while (pool.running() < 2 && millisecondsSince(began) < 3000.0) {
        accepted += accepted < 2 && pool.tryPost(blocked) ? 1 : 0;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    CHECK(accepted == 2);
    int queued = 0;
    for (int i = 0; i < 10; ++i) {
        queued += pool.tryPost(blocked) ? 1 : 0;
    }
    CHECK(queued == 3);
    CHECK(pool.waiting() == 3);
    CHECK(pool.tryPost(blocked, true));
    CHECK(pool.waiting() == 4);
    CHECK(!pool.waitIdle(0.02));
    gate.set_value();
    CHECK(pool.waitIdle(3.0));
    CHECK(ran == 6);
    CHECK(pool.threads() == 2);
    CHECK(pool.stop(3.0));
    CHECK(pool.threads() == 0);
    CHECK(!pool.tryPost(blocked));
}

void testUrgentFirst() {
    JobPool pool("test order", 1, 8);
    std::promise<void> gate;
    std::shared_future<void> open = gate.get_future().share();
    std::mutex mutex;
    std::vector<int> order;
    const auto note = [&](int value) {
        return [&, value]() {
            std::lock_guard<std::mutex> lock(mutex);
            order.push_back(value);
        };
    };
    pool.post([open]() { open.wait(); });
    pool.post(note(1));
    pool.post(note(2));
    CHECK(pool.tryPost(note(3), true));
    gate.set_value();
    CHECK(pool.waitIdle(3.0));
    CHECK(order.size() == 3 && order[0] == 3 && order[1] == 1 && order[2] == 2);
}

void testFailingJobs() {
    JobPool pool("test failures", 1, 8);
    std::atomic<int> ran{0};
    pool.post([]() { throw std::runtime_error("broken job"); });
    pool.post([]() { throw 7; });
    pool.post([&ran]() { ++ran; });
    CHECK(pool.waitIdle(3.0));
    CHECK(ran == 1);
}

void testStopLeavesHangingJobBehind() {
    const std::shared_ptr<std::atomic<bool>> ended = std::make_shared<std::atomic<bool>>(false);
    {
        JobPool pool("test hang", 1, 8);
        pool.post([ended]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(400));
            *ended = true;
        });
        const Clock::time_point began = Clock::now();
        while (pool.running() == 0 && millisecondsSince(began) < 3000.0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        const Clock::time_point stopping = Clock::now();
        CHECK(!pool.stop(0.05));
        CHECK(millisecondsSince(stopping) < 300.0);
    }
    const Clock::time_point began = Clock::now();
    while (!*ended && millisecondsSince(began) < 3000.0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    CHECK(*ended);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
}

template <typename Condition>
bool waitFor(Condition condition) {
    const Clock::time_point began = Clock::now();
    while (!condition()) {
        if (millisecondsSince(began) > 5000.0) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

struct Counted {
    explicit Counted(std::atomic<int>& counter) : copies(&counter) {}
    Counted(const Counted& other) : copies(other.copies) { ++*copies; }
    Counted(Counted&&) noexcept = default;
    Counted& operator=(const Counted&) = delete;
    Counted& operator=(Counted&&) = delete;
    std::atomic<int>* copies;
};

struct NotesItsEnd {
    NotesItsEnd(std::thread::id forbidden, std::atomic<int>& here, std::atomic<int>& all) : thread(forbidden), onThread(here), ended(all) {}
    ~NotesItsEnd() {
        onThread += std::this_thread::get_id() == thread ? 1 : 0;
        ++ended;
    }
    std::thread::id thread;
    std::atomic<int>& onThread;
    std::atomic<int>& ended;
};

void testPostKeepsNothingOnTheCallingThread() {
    std::atomic<int> copies{0};
    std::atomic<int> onThread{0};
    std::atomic<int> ended{0};
    constexpr int kJobs = 2000;
    {
        JobPool pool("test handing over", 4, 8);
        for (int i = 0; i < kJobs; ++i) {
            std::shared_ptr<NotesItsEnd> held = std::make_shared<NotesItsEnd>(std::this_thread::get_id(), onThread, ended);
            pool.post([held = std::move(held), counted = Counted(copies)]() mutable { held.reset(); });
        }
        CHECK(pool.waitIdle(5.0));
    }
    CHECK(copies == 0);
    CHECK(ended == kJobs);
    CHECK(onThread == 0);
}

void testStopDoesNotEndWaitingJobsItself() {
    std::atomic<int> onThread{0};
    std::atomic<int> ended{0};
    std::promise<void> gate;
    std::shared_future<void> open = gate.get_future().share();
    JobPool pool("test left waiting", 1, 8);
    pool.post([open]() { open.wait(); });
    CHECK(waitFor([&pool]() { return pool.running() == 1; }));
    pool.post([held = std::make_shared<NotesItsEnd>(std::this_thread::get_id(), onThread, ended)]() {});
    CHECK(!pool.stop(0.02));
    CHECK(ended == 0);
    gate.set_value();
    CHECK(waitFor([&ended]() { return ended == 1; }));
    CHECK(onThread == 0);
}

void testStuckJobsDoNotHoldUpOthers() {
    JobPool pool("test stuck", 1, 1, 0.05);
    std::promise<void> gate;
    std::shared_future<void> open = gate.get_future().share();
    std::atomic<int> ran{0};
    pool.post([open]() { open.wait(); });
    CHECK(waitFor([&pool]() { return pool.running() == 1; }));
    pool.post([&ran]() { ++ran; });
    CHECK(waitFor([&pool, &ran]() {
        pool.relieve();
        return ran == 1;
    }));
    CHECK(pool.running() == 1);
    CHECK(waitFor([&pool, &ran]() { return pool.tryPost([&ran]() { ++ran; }); }));
    CHECK(waitFor([&ran]() { return ran == 2; }));
    gate.set_value();
    CHECK(pool.waitIdle(5.0));
    CHECK(pool.stop(5.0));
}

void testNoMoreThreadsThanAllowedAfterwards() {
    JobPool pool("test shrinking", 1, 64, 0.5);
    std::promise<void> gate;
    std::shared_future<void> open = gate.get_future().share();
    std::atomic<bool> second{false};
    pool.post([open]() { open.wait(); });
    pool.post([open, &second]() {
        second = true;
        open.wait();
    });
    CHECK(waitFor([&pool, &second]() {
        pool.relieve();
        return second.load();
    }));
    CHECK(pool.running() == 2);
    gate.set_value();
    CHECK(pool.waitIdle(5.0));
    std::atomic<int> together{0};
    std::atomic<int> most{0};
    for (int i = 0; i < 20; ++i) {
        pool.post([&together, &most]() {
            const int now = ++together;
            int before = most.load();
            while (before < now && !most.compare_exchange_weak(before, now)) {
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            --together;
        });
    }
    CHECK(pool.waitIdle(5.0));
    CHECK(most == 1);
    CHECK(pool.stop(5.0));
}

void testNoEndlessThreads() {
    JobPool pool("test ceiling", 1, 64, 0.0);
    std::promise<void> gate;
    std::shared_future<void> open = gate.get_future().share();
    std::atomic<int> started{0};
    for (int i = 0; i < 12; ++i) {
        pool.post([open, &started]() {
            ++started;
            open.wait();
        });
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    for (int i = 0; i < 40; ++i) {
        pool.relieve();
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    CHECK(started == 4);
    gate.set_value();
    CHECK(pool.waitIdle(5.0));
    CHECK(started == 12);
}

void testPostAfterStopRunsAtOnce() {
    JobPool pool("test after stop", 1, 1);
    CHECK(pool.stop(1.0));
    bool ran = false;
    pool.post([&ran]() { ran = true; });
    CHECK(ran);
}

}

int main() {
    testLimit();
    testUrgentFirst();
    testFailingJobs();
    testStopLeavesHangingJobBehind();
    testPostKeepsNothingOnTheCallingThread();
    testStopDoesNotEndWaitingJobsItself();
    testStuckJobsDoNotHoldUpOthers();
    testNoMoreThreadsThanAllowedAfterwards();
    testNoEndlessThreads();
    testPostAfterStopRunsAtOnce();
    return testing::finish();
}
