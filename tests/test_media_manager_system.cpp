#include "check.hpp"

#include "app/media_manager_system.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

class DeadDrive {
public:
    void answer(bool on) {
        std::lock_guard<std::mutex> lock(mutex_);
        answers_ = on;
        changed_.notify_all();
    }

    void wait() {
        std::unique_lock<std::mutex> lock(mutex_);
        ++asked_;
        changed_.wait(lock, [this]() { return answers_; });
    }

    int asked() {
        std::lock_guard<std::mutex> lock(mutex_);
        return asked_;
    }

private:
    std::mutex mutex_;
    std::condition_variable changed_;
    bool answers_ = false;
    int asked_ = 0;
};

DeadDrive drive;

double millisecondsSince(Clock::time_point began) {
    return std::chrono::duration<double, std::milli>(Clock::now() - began).count();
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

nvj::MediaFileRef file(size_t index, const std::string& path) {
    nvj::MediaFileRef ref;
    ref.index = index;
    ref.path = path;
    return ref;
}

bool checkDelivers(nvj::MediaManagerSystem& manager, size_t index) {
    if (!manager.startPresence({file(index, "here"), file(index + 1, "gone")})) {
        return false;
    }
    std::optional<std::vector<nvj::MediaPresence>> found;
    return waitFor([&]() {
        found = manager.takePresence();
        return found.has_value();
    }) && found->size() == 2 && (*found)[0].index == index && (*found)[0].state.present && (*found)[1].index == index + 1 && !(*found)[1].state.present;
}

void testDelivers() {
    nvj::MediaManagerSystem manager;
    CHECK(checkDelivers(manager, 4));
    CHECK(!manager.takePresence().has_value());
    CHECK(checkDelivers(manager, 9));
    CHECK(manager.idle());
}

void testDeadDriveHoldsUpNothing() {
    nvj::MediaManagerSystem manager;
    drive.answer(false);
    const int before = drive.asked();
    CHECK(manager.startPresence({file(1, "dead"), file(2, "here")}));
    CHECK(waitFor([before]() { return drive.asked() == before + 1; }));
    std::thread later([]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(1500));
        drive.answer(true);
    });
    const Clock::time_point began = Clock::now();
    CHECK(!manager.busy());
    CHECK(manager.idle());
    CHECK(!manager.startPresence({file(3, "here")}));
    CHECK(manager.startExternals({}));
    CHECK(millisecondsSince(began) < 700.0);
    CHECK(waitFor([&manager]() { return manager.takeExternals().has_value(); }));
    CHECK(waitFor([&manager]() { return manager.idle(); }));
    later.join();
    CHECK(checkDelivers(manager, 5));
}

void testErrorDoesNotStopTheChecks() {
    nvj::MediaManagerSystem manager;
    CHECK(manager.startPresence({file(1, "broken")}));
    CHECK(waitFor([&manager]() { return !manager.takePresence().has_value() && checkDelivers(manager, 7); }));
    CHECK(manager.startExternals({}));
    CHECK(waitFor([&manager]() { return manager.takeExternals().has_value(); }));
}

}

namespace nvj {

MediaFileState readMediaFileState(const std::string& path) {
    if (path == "dead") {
        drive.wait();
    }
    if (path == "broken") {
        throw std::runtime_error("broken drive");
    }
    MediaFileState state;
    state.present = path == "here";
    return state;
}

bool mediaFileComplete(const std::string&, const MediaFileState& state) {
    return state.present;
}

}

int main() {
    testDelivers();
    testDeadDriveHoldsUpNothing();
    testErrorDoesNotStopTheChecks();
    return testing::finish();
}
