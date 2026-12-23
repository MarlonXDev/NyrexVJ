#include "control/streamdeck_system.hpp"

#include "core/guarded.hpp"

#include <algorithm>
#include <chrono>

namespace nvj {

namespace {

constexpr double kScanSeconds = 2.0;

}

StreamDeckSystem::StreamDeckSystem()
    : enumerate_([]() { return hidEnumerate(streamdeck::kVendor); }),
      open_([](const std::string& path, std::string& error) { return hidOpen(path, error); }) {}

StreamDeckSystem::~StreamDeckSystem() {
    stop();
}

void StreamDeckSystem::setBackend(Enumerator enumerate, Opener open) {
    stop();
    std::lock_guard<std::mutex> lock(mutex_);
    enumerate_ = std::move(enumerate);
    open_ = std::move(open);
    scanAt_ = -1.0;
}

void StreamDeckSystem::setMessage(const std::string& text) {
    std::lock_guard<std::mutex> lock(mutex_);
    message_ = text;
}

void StreamDeckSystem::rescan(double now) {
    std::vector<HidInfo> found = enumerate_ ? enumerate_() : std::vector<HidInfo>();
    found.erase(std::remove_if(found.begin(), found.end(), [](const HidInfo& info) { return info.vendor != streamdeck::kVendor || streamdeck::modelFor(info.product) == nullptr; }), found.end());
    std::lock_guard<std::mutex> lock(mutex_);
    devices_ = std::move(found);
    scanAt_ = now;
}

void StreamDeckSystem::update(bool enabled, const std::string& serial, int brightness, double now) {
    bool lost = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        lost = lost_;
    }
    if (!enabled || lost) {
        const bool wasRunning = connected();
        stop();
        if (lost) {
            setMessage("The Stream Deck was disconnected");
            scanAt_ = now;
        } else if (wasRunning) {
            setMessage(std::string());
        }
        if (!enabled) {
            return;
        }
    }
    if (connected() && !serial.empty() && serial != deviceSerial()) {
        stop();
        scanAt_ = -1.0;
    }
    wantSerial_ = serial;
    if (connected()) {
        std::lock_guard<std::mutex> lock(mutex_);
        const int clamped = std::clamp(brightness, 0, 100);
        if (clamped != brightness_) {
            brightness_ = clamped;
            brightnessPending_ = true;
            wake_.notify_all();
        }
        return;
    }
    if (scanAt_ >= 0.0 && now - scanAt_ < kScanSeconds) {
        return;
    }
    rescan(now);
    HidInfo choice;
    bool found = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const HidInfo& info : devices_) {
            if (serial.empty() || info.serial == serial) {
                choice = info;
                found = true;
                break;
            }
        }
        brightness_ = std::clamp(brightness, 0, 100);
        if (!found) {
            message_ = devices_.empty() ? "No Stream Deck found" : "The chosen Stream Deck is not connected";
        }
    }
    if (found) {
        open(choice);
    }
}

void StreamDeckSystem::open(const HidInfo& info) {
    std::string error;
    std::unique_ptr<HidTransport> transport = open_ ? open_(info.path, error) : nullptr;
    if (!transport) {
        setMessage(error.empty() ? "The Stream Deck could not be opened" : error);
        return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    transport_ = std::move(transport);
    model_ = streamdeck::modelFor(info.product);
    info_ = info;
    events_.clear();
    pendingKeys_.clear();
    clearPending_ = true;
    brightnessPending_ = true;
    running_ = true;
    lost_ = false;
    message_.clear();
    thread_ = std::thread(guarded("Stream Deck", [this]() { run(); }));
}

void StreamDeckSystem::stop() {
    std::thread thread;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        running_ = false;
        wake_.notify_all();
        thread = std::move(thread_);
    }
    if (thread.joinable()) {
        thread.join();
    }
    std::lock_guard<std::mutex> lock(mutex_);
    if (transport_ && model_ != nullptr && !lost_) {
        transport_->sendFeature(streamdeck::brightnessReport(*model_, 0));
    }
    transport_.reset();
    model_ = nullptr;
    lost_ = false;
    pendingKeys_.clear();
    events_.clear();
}

void StreamDeckSystem::run() {
    std::vector<std::uint8_t> buffer(512, 0);
    streamdeck::InputState state;
    while (true) {
        std::map<int, std::vector<std::uint8_t>> keys;
        bool clear = false;
        int brightness = -1;
        HidTransport* transport = nullptr;
        const streamdeck::Model* model = nullptr;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!running_) {
                return;
            }
            transport = transport_.get();
            model = model_;
            keys.swap(pendingKeys_);
            clear = clearPending_;
            clearPending_ = false;
            if (brightnessPending_) {
                brightness = brightness_;
                brightnessPending_ = false;
            }
        }
        bool failed = transport == nullptr || model == nullptr;
        if (!failed && clear) {
            transport->write(streamdeck::resetStreamReport(*model));
        }
        if (!failed && brightness >= 0) {
            transport->sendFeature(streamdeck::brightnessReport(*model, brightness));
        }
        for (const auto& [key, image] : keys) {
            if (failed) {
                break;
            }
            for (const std::vector<std::uint8_t>& report : streamdeck::keyImageReports(*model, key, image)) {
                if (!transport->write(report)) {
                    failed = true;
                    break;
                }
            }
            if (!failed) {
                ++imagesSent_;
            }
        }
        if (!failed) {
            const int n = transport->read(buffer.data(), static_cast<int>(buffer.size()), 15);
            if (n < 0) {
                failed = true;
            } else if (n > 0) {
                ++reportsRead_;
                std::vector<streamdeck::InputEvent> parsed = streamdeck::parseInput(*model, buffer.data(), static_cast<size_t>(n), state);
                if (!parsed.empty()) {
                    std::lock_guard<std::mutex> lock(mutex_);
                    events_.insert(events_.end(), parsed.begin(), parsed.end());
                    if (events_.size() > 256) {
                        events_.erase(events_.begin(), events_.begin() + static_cast<std::ptrdiff_t>(events_.size() - 256));
                    }
                }
            }
        }
        if (failed) {
            std::lock_guard<std::mutex> lock(mutex_);
            lost_ = true;
            running_ = false;
            return;
        }
    }
}

bool StreamDeckSystem::connected() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return running_ && model_ != nullptr;
}

const streamdeck::Model* StreamDeckSystem::model() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return running_ ? model_ : nullptr;
}

std::string StreamDeckSystem::deviceName() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return model_ != nullptr ? model_->name : std::string();
}

std::string StreamDeckSystem::deviceSerial() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return model_ != nullptr ? info_.serial : std::string();
}

std::string StreamDeckSystem::message() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return message_;
}

std::vector<HidInfo> StreamDeckSystem::devices() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return devices_;
}

void StreamDeckSystem::takeEvents(std::vector<streamdeck::InputEvent>& out) {
    std::lock_guard<std::mutex> lock(mutex_);
    out.insert(out.end(), events_.begin(), events_.end());
    events_.clear();
}

void StreamDeckSystem::setKey(int key, std::vector<std::uint8_t> native) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!running_ || model_ == nullptr || key < 0 || key >= model_->keys) {
        return;
    }
    pendingKeys_[key] = std::move(native);
}

void StreamDeckSystem::clearKeys() {
    std::lock_guard<std::mutex> lock(mutex_);
    pendingKeys_.clear();
    clearPending_ = true;
}

}
