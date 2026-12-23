#include "check.hpp"

#include "core/job_pool.hpp"

#include <atomic>
#include <chrono>
#include <future>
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
    CHECK(pool.stop(3.0));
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
    testPostAfterStopRunsAtOnce();
    return testing::finish();
}
