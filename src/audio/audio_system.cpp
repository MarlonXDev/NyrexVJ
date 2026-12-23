#include "audio/audio_system.hpp"

#include "core/guarded.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace nvj {

AudioSystem::AudioSystem(InputFactory factory) : factory_(std::move(factory)), input_(factory_()) {}

AudioSystem::~AudioSystem() {
    cancelAttempt();
    if (worker_.joinable()) {
        worker_.join();
    }
    if (input_) {
        input_->stop();
    }
}

const char* AudioSystem::demoId() {
    return "demo";
}

void AudioSystem::refreshDevices() {
    devices_ = input_->listDevices();
}

bool AudioSystem::select(const std::string& id) {
    cancelAttempt();
    input_->stop();
    error_.clear();
    analyzer_.reset();
    demoCarry_ = 0.0;
    silentFor_ = 0.0;
    lostFor_ = 0.0;
    attempts_ = 0;
    retryDelay_ = 1.0;
    retryIn_ = retryDelay_;
    if (id.empty()) {
        mode_ = Mode::Off;
        selected_.clear();
        analyzer_.setActive(false);
        return true;
    }
    if (id == demoId()) {
        mode_ = Mode::Demo;
        selected_ = id;
        demo_.reset();
        analyzer_.configure(SyntheticSource::kSampleRate);
        analyzer_.setActive(true);
        return true;
    }
    std::string message;
    input_->setChannel(channel_);
    if (!input_->start(id, message)) {
        error_ = message;
        analyzer_.setActive(false);
        if (reconnect_) {
            mode_ = Mode::Device;
            selected_ = id;
        } else {
            mode_ = Mode::Off;
            selected_.clear();
        }
        return false;
    }
    mode_ = Mode::Device;
    selected_ = id;
    analyzer_.configure(input_->sampleRate());
    analyzer_.setActive(true);
    return true;
}

bool AudioSystem::lost() const {
    return mode_ == Mode::Device && !input_->running();
}

void AudioSystem::update(double dt, float demoBpm) {
    if (job_ && job_->done.load()) {
        finishAttempt();
    }
    if (mode_ == Mode::Demo) {
        demo_.setBpm(demoBpm);
        demoCarry_ += dt * static_cast<double>(SyntheticSource::kSampleRate);
        size_t frames = static_cast<size_t>(demoCarry_);
        demoCarry_ -= static_cast<double>(frames);
        frames = std::min<size_t>(frames, 8192);
        scratch_.resize(frames);
        demo_.generate(scratch_.data(), frames);
        analyzer_.push(scratch_.data(), frames);
        if (tap_ != nullptr && frames > 0) {
            tap_->pushSamples(scratch_.data(), frames, SyntheticSource::kSampleRate);
        }
    } else if (mode_ == Mode::Device) {
        input_->drain(scratch_);
        const bool running = input_->running();
        float peak = 0.0f;
        for (float sample : scratch_) {
            peak = std::max(peak, std::fabs(sample));
        }
        if (running) {
            if (lostFor_ > 0.5) {
                analyzer_.setActive(true);
            }
            silentFor_ = peak > 0.0005f ? 0.0 : silentFor_ + dt;
            lostFor_ = 0.0;
        } else {
            silentFor_ = 0.0;
        }
        if (!scratch_.empty()) {
            analyzer_.push(scratch_.data(), scratch_.size());
            if (sink_ != nullptr) {
                sink_->pushSamples(scratch_.data(), scratch_.size(), input_->sampleRate());
            }
            if (tap_ != nullptr) {
                tap_->pushSamples(scratch_.data(), scratch_.size(), input_->sampleRate());
            }
        }
        if (!running) {
            handleLost(dt);
        }
    }
    analyzer_.advance(dt);
}

void AudioSystem::handleLost(double dt) {
    lostFor_ += dt;
    if (lostFor_ > 0.5) {
        analyzer_.setActive(false);
    }
    if (!reconnect_ || job_ != nullptr) {
        return;
    }
    retryIn_ -= dt;
    if (retryIn_ <= 0.0) {
        startAttempt();
    }
}

void AudioSystem::startAttempt() {
    ++attempts_;
    retryDelay_ = std::min(retryDelay_ * 2.0, 15.0);
    retryIn_ = retryDelay_;
    std::shared_ptr<Attempt> job = std::make_shared<Attempt>();
    job_ = job;
    const std::string id = selected_;
    const AudioChannel channel = channel_;
    const InputFactory factory = factory_;
    worker_ = std::thread(guarded("Audio device change", [job, id, channel, factory]() {
        try {
            std::unique_ptr<AudioInput> input = factory();
            job->devices = input->listDevices();
            for (const AudioDevice& device : job->devices) {
                if (device.id == id) {
                    job->found = true;
                }
            }
            if (job->found && !job->cancelled.load()) {
                input->setChannel(channel);
                std::string message;
                if (input->start(id, message)) {
                    job->input = std::move(input);
                } else {
                    job->error = message;
                }
            }
        } catch (...) {
            job->input.reset();
        }
        job->done.store(true);
    }));
}

void AudioSystem::finishAttempt() {
    if (worker_.joinable()) {
        worker_.join();
    }
    std::shared_ptr<Attempt> job = std::move(job_);
    job_.reset();
    if (!job || job->cancelled.load()) {
        return;
    }
    if (!job->devices.empty()) {
        devices_ = std::move(job->devices);
    }
    if (mode_ != Mode::Device) {
        return;
    }
    if (job->input) {
        input_->stop();
        input_ = std::move(job->input);
        analyzer_.reset();
        analyzer_.configure(input_->sampleRate());
        analyzer_.setActive(true);
        error_.clear();
        silentFor_ = 0.0;
        lostFor_ = 0.0;
        attempts_ = 0;
        retryDelay_ = 1.0;
        ++reconnects_;
    } else if (!job->error.empty()) {
        error_ = job->error;
    }
}

void AudioSystem::cancelAttempt() {
    if (job_) {
        job_->cancelled.store(true);
    }
}

void AudioSystem::setReconnect(bool enabled) {
    reconnect_ = enabled;
}

void AudioSystem::setGain(float gain) {
    analyzer_.setGain(gain);
}

void AudioSystem::setSmoothing(float smoothing) {
    analyzer_.setSmoothing(smoothing);
}

void AudioSystem::setBeatSensitivity(float sensitivity) {
    analyzer_.setBeatSensitivity(sensitivity);
}

void AudioSystem::setImprovedTracking(bool improved) {
    analyzer_.setImproved(improved);
}

void AudioSystem::setSpectrumScale(int scale) {
    analyzer_.setScale(scale);
}

void AudioSystem::setCrossovers(float low, float high) {
    analyzer_.setCrossovers(low, high);
}

void AudioSystem::setLatency(double seconds) {
    analyzer_.setLatency(seconds);
}

void AudioSystem::setChannel(AudioChannel channel) {
    if (channel == channel_) {
        return;
    }
    channel_ = channel;
    if (mode_ == Mode::Device && input_->supportsChannel()) {
        const std::string id = selected_;
        select(id);
    }
}

}
