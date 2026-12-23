#include "audio/audio_system.hpp"

#include "audio/live_sound.hpp"
#include "audio/sample_math.hpp"
#include "core/guarded.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace nvj {

namespace {

constexpr double kDelaySettleSeconds = 0.25;
constexpr double kStuckSeconds = 1.5;
constexpr size_t kMaxStuck = 4;

class ClosedInput final : public AudioInput {
public:
    std::vector<AudioDevice> listDevices() override { return {}; }
    bool start(const std::string&, std::string& error) override {
        error = "The audio device could not be opened";
        return false;
    }
    void stop() override {}
    bool running() const override { return false; }
    int sampleRate() const override { return 48000; }
    void drain(std::vector<float>& stereo) override { stereo.clear(); }
};

bool isLiveSound(const std::string& id) {
    return liveSoundFromId(id) >= 0;
}

}

AudioSystem::AudioSystem(InputFactory factory) : factory_(std::move(factory)), input_(std::make_unique<ClosedInput>()) {}

AudioSystem::~AudioSystem() {
    cancelAttempt();
    if (worker_.joinable()) {
        worker_.join();
    }
    for (StuckWorker& stuck : stuck_) {
        if (stuck.thread.joinable()) {
            stuck.thread.join();
        }
    }
    input_->stop();
}

const char* AudioSystem::demoId() {
    return "demo";
}

void AudioSystem::refreshDevices() {
    if (const std::unique_ptr<AudioInput> probe = factory_()) {
        devices_ = probe->listDevices();
    }
}

void AudioSystem::forget() {
    cancelAttempt();
    error_.clear();
    analyzer_.reset();
    gaps_.reset();
    delay_.reset();
    demoCarry_ = 0.0;
    silentFor_ = 0.0;
    lostFor_ = 0.0;
    attempts_ = 0;
    retryDelay_ = 1.0;
    retryIn_ = retryDelay_;
    opening_ = false;
}

void AudioSystem::beginDevice(const std::string& id) {
    mode_ = Mode::Device;
    selected_ = id;
}

void AudioSystem::retireInput() {
    if (dynamic_cast<ClosedInput*>(input_.get()) == nullptr) {
        retired_.push_back(std::exchange(input_, std::make_unique<ClosedInput>()));
    }
}

bool AudioSystem::select(const std::string& id) {
    if (id.empty() || id == demoId()) {
        choose(id);
        return true;
    }
    forget();
    input_->stop();
    if (isLiveSound(id)) {
        input_ = createLiveSoundInput();
    } else if (isLiveSound(selected_) || dynamic_cast<ClosedInput*>(input_.get()) != nullptr) {
        input_ = factory_();
    }
    std::string message;
    if (!input_->start(id, message)) {
        error_ = message;
        analyzer_.setActive(false);
        if (reconnect_) {
            beginDevice(id);
        } else {
            mode_ = Mode::Off;
            selected_.clear();
        }
        return false;
    }
    beginDevice(id);
    analyzer_.configure(input_->sampleRate());
    analyzer_.setActive(true);
    return true;
}

void AudioSystem::choose(const std::string& id) {
    forget();
    retireInput();
    if (id.empty()) {
        mode_ = Mode::Off;
        selected_.clear();
        analyzer_.setActive(false);
    } else if (id == demoId()) {
        mode_ = Mode::Demo;
        selected_ = id;
        demo_.reset();
        analyzer_.configure(SyntheticSource::kSampleRate);
        analyzer_.setActive(true);
    } else {
        beginDevice(id);
        analyzer_.setActive(false);
        opening_ = true;
    }
    startNeededAttempt();
}

bool AudioSystem::lost() const {
    return mode_ == Mode::Device && !opening_ && !input_->running();
}

void AudioSystem::setDelay(double seconds) {
    const double clean = std::isfinite(seconds) ? std::clamp(seconds, 0.0, SoundDelay::kMaxSeconds) : 0.0;
    if (clean != delayWanted_) {
        delayWanted_ = clean;
        delaySettled_ = 0.0;
    }
}

void AudioSystem::applyDelay(double dt, int rate) {
    delaySettled_ += dt;
    const double wanted = delaySettled_ >= kDelaySettleSeconds ? delayWanted_ : delay_.seconds();
    delay_.configure(rate, wanted);
    delay_.process(stereo_);
}

void AudioSystem::deliver(int rate) {
    const size_t frames = stereo_.size() / 2;
    if (frames == 0) {
        return;
    }
    stereoToMono(stereo_.data(), frames, channel_, mono_);
    analyzer_.push(mono_.data(), mono_.size());
    if (sink_ != nullptr && mode_ == Mode::Device) {
        sink_->pushStereo(stereo_.data(), frames, rate);
    }
    if (tap_ != nullptr) {
        tap_->pushStereo(stereo_.data(), frames, rate);
    }
}

void AudioSystem::update(double dt, float demoBpm) {
    if (job_ && job_->done.load()) {
        finishAttempt();
    }
    setAsideStuck(dt);
    startNeededAttempt();
    if (mode_ == Mode::Demo) {
        demo_.setBpm(demoBpm);
        demoCarry_ += dt * static_cast<double>(SyntheticSource::kSampleRate);
        size_t frames = static_cast<size_t>(demoCarry_);
        demoCarry_ -= static_cast<double>(frames);
        frames = std::min<size_t>(frames, 8192);
        mono_.resize(frames);
        demo_.generate(mono_.data(), frames);
        monoToStereo(mono_.data(), frames, stereo_);
        applyDelay(dt, SyntheticSource::kSampleRate);
        deliver(SyntheticSource::kSampleRate);
    } else if (mode_ == Mode::Device && !opening_) {
        input_->drain(stereo_);
        const bool running = input_->running();
        const int rate = input_->sampleRate();
        const float peak = cleanSamples(stereo_.data(), stereo_.data(), stereo_.size());
        if (running) {
            if (lostFor_ > 0.5 || waiting() == analyzer_.features().active) {
                analyzer_.setActive(!waiting());
            }
            silentFor_ = peak > 0.0005f ? 0.0 : silentFor_ + dt;
            lostFor_ = 0.0;
        } else {
            silentFor_ = 0.0;
        }
        const size_t silent = gaps_.advance(dt, stereo_.size() / 2, rate);
        if (silent > 0) {
            stereo_.resize(stereo_.size() + silent * 2, 0.0f);
        }
        applyDelay(dt, rate);
        deliver(rate);
        if (!running) {
            handleLost(dt);
        }
    }
    if (mode_ == Mode::Off && analyzer_.settled()) {
        return;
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
        startAttempt(true);
    }
}

void AudioSystem::startNeededAttempt() {
    if (job_ == nullptr && (opening_ || !retired_.empty())) {
        startAttempt(opening_);
    }
}

void AudioSystem::setAsideStuck(double dt) {
    for (size_t i = 0; i < stuck_.size();) {
        if (!stuck_[i].job->done.load()) {
            ++i;
            continue;
        }
        stuck_[i].thread.join();
        if (stuck_[i].job->input) {
            retired_.push_back(std::move(stuck_[i].job->input));
        }
        stuck_.erase(stuck_.begin() + static_cast<std::ptrdiff_t>(i));
    }
    if (job_ == nullptr) {
        return;
    }
    jobFor_ += dt;
    const bool inTheWay = job_->cancelled.load() || (job_->closing.load() && (opening_ || lost()));
    if (inTheWay && jobFor_ > kStuckSeconds && stuck_.size() < kMaxStuck) {
        cancelAttempt();
        stuck_.push_back({std::move(job_), std::move(worker_)});
        job_.reset();
    }
}

void AudioSystem::startAttempt(bool open) {
    if (worker_.joinable()) {
        worker_.join();
    }
    std::shared_ptr<Attempt> job = std::make_shared<Attempt>();
    job->retired = std::exchange(retired_, {});
    job->closing.store(!job->retired.empty());
    job->opens = open;
    job->chosen = opening_;
    const std::string id = open ? selected_ : std::string();
    if (open && !opening_) {
        ++attempts_;
        retryDelay_ = std::min(retryDelay_ * 2.0, 15.0);
        retryIn_ = retryDelay_;
    }
    jobFor_ = 0.0;
    job_ = job;
    const InputFactory factory = factory_;
    worker_ = std::thread(guarded("Audio device change", [job, id, factory]() {
        try {
            for (std::unique_ptr<AudioInput>& old : job->retired) {
                old->stop();
                old.reset();
            }
            job->closing.store(false);
            if (!id.empty() && !job->cancelled.load()) {
                const bool live = isLiveSound(id);
                std::unique_ptr<AudioInput> input = live ? createLiveSoundInput() : factory();
                if (!job->chosen) {
                    job->devices = input->listDevices();
                }
                const bool listed = std::any_of(job->devices.begin(), job->devices.end(), [&id](const AudioDevice& device) { return device.id == id; });
                std::string message;
                if ((job->chosen || listed || live || programSourceFromId(id).valid()) && !job->cancelled.load()) {
                    if (!input->start(id, message)) {
                        job->error = message;
                    } else if (job->cancelled.load()) {
                        input->stop();
                    } else {
                        job->input = std::move(input);
                    }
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
    if (!job) {
        return;
    }
    if (job->cancelled.load()) {
        if (job->input) {
            retired_.push_back(std::move(job->input));
        }
        return;
    }
    if (!job->opens) {
        return;
    }
    if (!job->devices.empty()) {
        devices_ = std::move(job->devices);
    }
    if (mode_ != Mode::Device) {
        return;
    }
    opening_ = false;
    if (job->input) {
        adopt(std::move(job->input));
        if (!job->chosen) {
            ++reconnects_;
        }
        return;
    }
    if (!job->error.empty()) {
        error_ = job->error;
    }
    if (job->chosen && !reconnect_) {
        mode_ = Mode::Off;
        selected_.clear();
        analyzer_.setActive(false);
    }
}

void AudioSystem::adopt(std::unique_ptr<AudioInput> input) {
    retireInput();
    input_ = std::move(input);
    analyzer_.reset();
    analyzer_.configure(input_->sampleRate());
    analyzer_.setActive(!input_->waiting());
    gaps_.reset();
    error_.clear();
    silentFor_ = 0.0;
    lostFor_ = 0.0;
    attempts_ = 0;
    retryDelay_ = 1.0;
    retryIn_ = retryDelay_;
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

}
