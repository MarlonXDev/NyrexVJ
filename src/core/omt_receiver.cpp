#include "core/omt_receiver.hpp"

#include "core/guarded.hpp"
#include "core/omt_runtime.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <thread>

namespace nvj {

bool omtFrameToLive(int codec, int width, int height, int stride, const void* data, int dataLength, LiveFrame& out, double now) {
    if (width <= 0 || height <= 0 || width > 16384 || height > 16384 || data == nullptr || stride <= 0) {
        return false;
    }
    const uint8_t* bytes = static_cast<const uint8_t*>(data);
    const size_t need = static_cast<size_t>(stride) * static_cast<size_t>(height);
    if (dataLength > 0 && static_cast<size_t>(dataLength) < need) {
        return false;
    }
    if (codec == omt::kCodecUyvy || codec == omt::kCodecUyva) {
        if ((width & 1) != 0 || static_cast<size_t>(stride) < static_cast<size_t>(width) * 2u) {
            return false;
        }
        const size_t row = static_cast<size_t>(width) * 2u;
        out.format = LiveFormat::Uyvy;
        out.width = width;
        out.height = height;
        out.stride = static_cast<int>(row);
        out.capturedAt = now;
        out.data.resize(row * static_cast<size_t>(height));
        for (int y = 0; y < height; ++y) {
            std::memcpy(out.data.data() + static_cast<size_t>(y) * row, bytes + static_cast<size_t>(y) * static_cast<size_t>(stride), row);
        }
        return true;
    }
    if (codec == omt::kCodecBgra) {
        if (static_cast<size_t>(stride) < static_cast<size_t>(width) * 4u) {
            return false;
        }
        const size_t row = static_cast<size_t>(width) * 4u;
        out.format = LiveFormat::Rgba;
        out.width = width;
        out.height = height;
        out.stride = static_cast<int>(row);
        out.capturedAt = now;
        out.data.resize(row * static_cast<size_t>(height));
        for (int y = 0; y < height; ++y) {
            const uint8_t* source = bytes + static_cast<size_t>(y) * static_cast<size_t>(stride);
            uint8_t* target = out.data.data() + static_cast<size_t>(y) * row;
            for (int x = 0; x < width; ++x) {
                target[4 * x] = source[4 * x + 2];
                target[4 * x + 1] = source[4 * x + 1];
                target[4 * x + 2] = source[4 * x];
                target[4 * x + 3] = source[4 * x + 3];
            }
        }
        return true;
    }
    return false;
}

struct OmtReceiver::Impl {
    omt::Api api;
    ReconnectPolicy policy;
    std::string source;
    std::string address;
    std::string error;
    std::thread thread;
    std::mutex wakeMutex;
    std::condition_variable wake;
    std::atomic<bool> stop{false};
    LiveFrameBox box;
    mutable std::mutex statusMutex;
    LiveStatus status;

    void publish(const LiveStateMachine& machine, double fps, unsigned long long frames, unsigned long long unsupported, const std::string& problem, int width, int height, bool connected) {
        std::lock_guard<std::mutex> lock(statusMutex);
        status.state = machine.state();
        status.source = address;
        status.error = problem;
        status.width = width;
        status.height = height;
        status.connections = connected ? 1 : 0;
        status.fps = fps;
        status.frames = frames;
        status.dropped = box.dropped();
        status.unsupported = unsupported;
        status.attempts = machine.attempts();
        status.detail = "OMT";
    }

    void run() {
        LiveStateMachine machine(policy);
        machine.start(steadySeconds());
        long long* receiver = nullptr;
        LiveFrame frame;
        std::string problem;
        double fps = 0.0;
        double previous = 0.0;
        unsigned long long frames = 0;
        unsigned long long unsupported = 0;
        unsigned long long serial = 0;
        int width = 0;
        int height = 0;
        const auto drop = [&]() {
            if (receiver != nullptr) {
                api.receiveDestroy(receiver);
                receiver = nullptr;
            }
        };
        while (!stop.load()) {
            const double now = steadySeconds();
            if (machine.update(now) == LiveStateMachine::Action::Reset) {
                drop();
            }
            publish(machine, fps, frames, unsupported, problem, width, height, receiver != nullptr);
            if (receiver == nullptr) {
                if (machine.attemptDue(now)) {
                    machine.beginAttempt(now);
                    receiver = api.receiveCreate(address.c_str(), omt::kFrameVideo, omt::kPreferUyvyOrBgra, omt::kReceiveNone);
                    if (receiver == nullptr) {
                        problem = "OMT receiver could not be created";
                        machine.attemptFailed(now);
                    } else {
                        problem.clear();
                        machine.attemptSucceeded(now);
                    }
                } else {
                    std::unique_lock<std::mutex> lock(wakeMutex);
                    wake.wait_for(lock, std::chrono::milliseconds(20), [this]() { return stop.load(); });
                }
                continue;
            }
            const omt::MediaFrame* video = api.receive(receiver, omt::kFrameVideo, 100);
            if (video == nullptr || video->type != omt::kFrameVideo) {
                continue;
            }
            const double arrived = steadySeconds();
            if (omtFrameToLive(video->codec, video->width, video->height, video->stride, video->data, video->dataLength, frame, arrived)) {
                frame.id = ++serial;
                width = frame.width;
                height = frame.height;
                box.publish(frame);
                ++frames;
                if (previous > 0.0 && arrived > previous) {
                    const double instant = 1.0 / (arrived - previous);
                    fps = fps <= 0.0 ? instant : fps * 0.9 + instant * 0.1;
                }
                previous = arrived;
                machine.frame(arrived);
                problem.clear();
            } else {
                ++unsupported;
                problem = "Unsupported OMT video format";
            }
        }
        drop();
        std::lock_guard<std::mutex> lock(statusMutex);
        status.state = LiveState::Idle;
    }
};

OmtReceiver::OmtReceiver() : impl_(std::make_unique<Impl>()) {}

OmtReceiver::~OmtReceiver() {
    stop();
}

bool OmtReceiver::start(const std::string& source, const ReconnectPolicy& policy) {
    stop();
    impl_->error.clear();
    impl_->source = source;
    impl_->address = omt::omtAddress(source);
    if (impl_->address.empty() || impl_->address.size() > 512) {
        impl_->error = "No OMT source chosen";
        return false;
    }
    if (!omt::load(impl_->api, impl_->error)) {
        return false;
    }
    if (!impl_->api.canReceive()) {
        impl_->error = "This OMT library cannot receive";
        return false;
    }
    impl_->policy = policy;
    impl_->stop = false;
    impl_->thread = std::thread(guarded("OMT receiver", [this]() { impl_->run(); }));
    return true;
}

void OmtReceiver::stop() {
    impl_->stop = true;
    impl_->wake.notify_all();
    if (impl_->thread.joinable()) {
        impl_->thread.join();
    }
}

bool OmtReceiver::running() const {
    return impl_->thread.joinable() && !impl_->stop.load();
}

bool OmtReceiver::take(LiveFrame& out) {
    return impl_->box.take(out);
}

LiveStatus OmtReceiver::status() const {
    std::lock_guard<std::mutex> lock(impl_->statusMutex);
    return impl_->status;
}

const std::string& OmtReceiver::error() const {
    return impl_->error;
}

}
