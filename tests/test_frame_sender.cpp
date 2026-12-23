#include "check.hpp"

#include "core/frame_sender.hpp"

#include <atomic>
#include <chrono>
#include <memory>
#include <new>
#include <string>
#include <thread>
#include <vector>

using namespace nvj;

namespace {

using Clock = std::chrono::steady_clock;

double millisecondsSince(Clock::time_point began) {
    return std::chrono::duration<double, std::milli>(Clock::now() - began).count();
}

template <typename Condition>
bool waitFor(Condition condition, int milliseconds = 3000) {
    const Clock::time_point began = Clock::now();
    while (!condition()) {
        if (millisecondsSince(began) > milliseconds) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

struct Recording {
    std::atomic<int> opened{0};
    std::atomic<int> closed{0};
    std::atomic<int> loaded{0};
    std::atomic<int> sent{0};
    std::atomic<int> lastValue{-1};
    std::atomic<bool> loading{false};
    std::atomic<int> loadMs{0};
    std::atomic<int> sendMs{0};
    std::atomic<bool> refuseOpen{false};
    std::atomic<bool> outOfMemory{false};
    std::thread::id thread;
};

class RecordingSink : public FrameSink {
public:
    explicit RecordingSink(std::shared_ptr<Recording> record) : record_(std::move(record)) {}
    bool open(std::string& error) override {
        record_->thread = std::this_thread::get_id();
        if (record_->refuseOpen) {
            error = "refused";
            return false;
        }
        ++record_->opened;
        return true;
    }
    void close() override { ++record_->closed; }
    int receivers() override { return 2; }
    std::string address() override { return "here"; }
    bool load(const FrameView& view) override {
        if (record_->outOfMemory) {
            throw std::bad_alloc();
        }
        record_->loading = true;
        std::this_thread::sleep_for(std::chrono::milliseconds(record_->loadMs.load()));
        record_->lastValue = view.pixels[0];
        ++record_->loaded;
        record_->loading = false;
        return true;
    }
    void transmit() override {
        std::this_thread::sleep_for(std::chrono::milliseconds(record_->sendMs.load()));
        ++record_->sent;
    }

private:
    std::shared_ptr<Recording> record_;
};

std::shared_ptr<FrameLease> leaseOf(const std::vector<std::uint8_t>& pixels) {
    return std::make_shared<FrameLease>(FrameView{pixels.data(), 1, 1, false, false});
}

void testSending() {
    const std::shared_ptr<Recording> record = std::make_shared<Recording>();
    FrameSender sender;
    CHECK(!sender.active() && sender.receivers() == 0);
    CHECK(!sender.start(nullptr));
    CHECK(sender.start(std::make_shared<RecordingSink>(record)));
    CHECK(sender.active());
    CHECK(waitFor([&]() { return sender.receivers() == 2; }));
    CHECK(waitFor([&]() { return sender.status().address == "here"; }));
    CHECK(record->thread != std::this_thread::get_id());
    const std::vector<std::uint8_t> pixels = {7, 0, 0, 0};
    const std::shared_ptr<FrameLease> lease = leaseOf(pixels);
    CHECK(lease->idle());
    CHECK(sender.offer(lease));
    CHECK(waitFor([&]() { return record->sent == 1; }));
    CHECK(record->lastValue == 7);
    CHECK(waitFor([&]() { return lease->idle(); }));
    CHECK(waitFor([&]() { return sender.status().sent == 1; }));
    sender.stop();
    CHECK(!sender.active() && sender.receivers() == 0);
    CHECK(FrameSender::finishStopped(3.0));
    CHECK(record->opened == 1 && record->closed == 1);
}

void testSlowReceiverNeverBlocksTheCaller() {
    const std::shared_ptr<Recording> record = std::make_shared<Recording>();
    record->sendMs = 60;
    FrameSender sender;
    sender.start(std::make_shared<RecordingSink>(record));
    CHECK(waitFor([&]() { return sender.status().state == FrameSenderState::Running; }));
    std::vector<std::vector<std::uint8_t>> pictures;
    for (int i = 0; i < 20; ++i) {
        pictures.push_back({static_cast<std::uint8_t>(i), 0, 0, 0});
    }
    std::vector<std::shared_ptr<FrameLease>> leases;
    const Clock::time_point began = Clock::now();
    for (const std::vector<std::uint8_t>& picture : pictures) {
        leases.push_back(leaseOf(picture));
        CHECK(sender.offer(leases.back()));
    }
    CHECK(millisecondsSince(began) < 40.0);
    CHECK(waitFor([&]() { return record->lastValue == 19; }));
    CHECK(record->loaded < 5);
    CHECK(sender.status().replaced >= 15);
    for (const std::shared_ptr<FrameLease>& lease : leases) {
        CHECK(waitFor([&]() { return lease->idle(); }));
    }
    record->sendMs = 400;
    const std::shared_ptr<FrameLease> last = leaseOf(pictures[3]);
    CHECK(sender.offer(last));
    CHECK(waitFor([&]() { return record->lastValue == 3; }));
    const Clock::time_point stopping = Clock::now();
    sender.stop();
    CHECK(millisecondsSince(stopping) < 100.0);
    CHECK(FrameSender::finishStopped(3.0));
    CHECK(record->closed == 1);
}

void testRevoke() {
    const std::shared_ptr<Recording> record = std::make_shared<Recording>();
    record->loadMs = 50;
    record->sendMs = 150;
    FrameSender sender;
    sender.start(std::make_shared<RecordingSink>(record));
    CHECK(waitFor([&]() { return sender.status().state == FrameSenderState::Running; }));
    std::vector<std::uint8_t> first = {1, 0, 0, 0};
    std::vector<std::uint8_t> second = {2, 0, 0, 0};
    const std::shared_ptr<FrameLease> reading = leaseOf(first);
    const std::shared_ptr<FrameLease> waiting = leaseOf(second);
    CHECK(sender.offer(reading));
    CHECK(waitFor([&]() { return record->loading.load(); }));
    CHECK(sender.offer(waiting));
    reading->revoke();
    CHECK(!record->loading && record->lastValue == 1);
    const Clock::time_point began = Clock::now();
    waiting->revoke();
    CHECK(millisecondsSince(began) < 40.0);
    second[0] = 99;
    CHECK(waitFor([&]() { return waiting->idle(); }));
    CHECK(record->loaded == 1 && record->lastValue == 1);
    sender.stop();
    CHECK(FrameSender::finishStopped(3.0));
}

void testFailures() {
    const std::shared_ptr<Recording> refused = std::make_shared<Recording>();
    refused->refuseOpen = true;
    FrameSender sender;
    sender.start(std::make_shared<RecordingSink>(refused));
    CHECK(waitFor([&]() { return sender.status().state == FrameSenderState::Failed; }));
    CHECK(!sender.active() && sender.status().error == "refused");
    const std::vector<std::uint8_t> pixels = {5, 0, 0, 0};
    const std::shared_ptr<FrameLease> lease = leaseOf(pixels);
    CHECK(!sender.offer(lease) && lease->idle());

    const std::shared_ptr<Recording> starved = std::make_shared<Recording>();
    starved->outOfMemory = true;
    sender.start(std::make_shared<RecordingSink>(starved));
    CHECK(waitFor([&]() { return sender.status().state == FrameSenderState::Running; }));
    CHECK(sender.offer(lease));
    CHECK(waitFor([&]() { return lease->idle(); }));
    CHECK(starved->sent == 0);
    starved->outOfMemory = false;
    CHECK(sender.offer(lease));
    CHECK(waitFor([&]() { return starved->sent == 1; }));
    sender.stop();
    CHECK(FrameSender::finishStopped(3.0));
}

void testHangingSenderIsLeftBehind() {
    const std::shared_ptr<Recording> record = std::make_shared<Recording>();
    record->sendMs = 500;
    {
        FrameSender sender;
        sender.start(std::make_shared<RecordingSink>(record));
        CHECK(waitFor([&]() { return sender.status().state == FrameSenderState::Running; }));
        const std::vector<std::uint8_t> pixels = {5, 0, 0, 0};
        const std::shared_ptr<FrameLease> lease = leaseOf(pixels);
        CHECK(sender.offer(lease));
        CHECK(waitFor([&]() { return record->loaded == 1; }));
    }
    CHECK(!FrameSender::finishStopped(0.05));
    CHECK(waitFor([&]() { return record->closed == 1; }));
}

}

int main() {
    testSending();
    testSlowReceiverNeverBlocksTheCaller();
    testRevoke();
    testFailures();
    testHangingSenderIsLeftBehind();
    return testing::finish();
}
