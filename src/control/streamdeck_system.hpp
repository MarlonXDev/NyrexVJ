#pragma once

#include "core/hid_device.hpp"
#include "core/streamdeck.hpp"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace nvj {

class StreamDeckSystem {
public:
    using Enumerator = std::function<std::vector<HidInfo>()>;
    using Opener = std::function<std::unique_ptr<HidTransport>(const std::string&, std::string&)>;

    StreamDeckSystem();
    ~StreamDeckSystem();
    StreamDeckSystem(const StreamDeckSystem&) = delete;
    StreamDeckSystem& operator=(const StreamDeckSystem&) = delete;

    void setBackend(Enumerator enumerate, Opener open);
    void update(bool enabled, const std::string& serial, int brightness, double now);
    void rescan(double now);
    void stop();

    bool connected() const;
    const streamdeck::Model* model() const;
    std::string deviceName() const;
    std::string deviceSerial() const;
    std::string message() const;
    std::vector<HidInfo> devices() const;

    void takeEvents(std::vector<streamdeck::InputEvent>& out);
    void setKey(int key, std::vector<std::uint8_t> native);
    void clearKeys();
    unsigned long long imagesSent() const { return imagesSent_.load(); }
    unsigned long long reportsRead() const { return reportsRead_.load(); }

private:
    void open(const HidInfo& info);
    void run();
    void setMessage(const std::string& text);

    Enumerator enumerate_;
    Opener open_;
    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::thread thread_;
    std::unique_ptr<HidTransport> transport_;
    const streamdeck::Model* model_ = nullptr;
    HidInfo info_;
    std::vector<HidInfo> devices_;
    std::vector<streamdeck::InputEvent> events_;
    std::map<int, std::vector<std::uint8_t>> pendingKeys_;
    bool clearPending_ = false;
    int brightness_ = -1;
    bool brightnessPending_ = false;
    bool running_ = false;
    bool lost_ = false;
    std::string message_;
    std::string wantSerial_;
    double scanAt_ = -1.0;
    std::atomic<unsigned long long> imagesSent_{0};
    std::atomic<unsigned long long> reportsRead_{0};
};

}
