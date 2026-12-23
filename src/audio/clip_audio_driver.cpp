#include "audio/clip_audio_driver.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

namespace nvj {

namespace {

bool openOn(AudioOutput* output, ClipAudioMixer& mixer, const OutputWish& wish, std::string& error) {
    if (output == nullptr) {
        error = "this platform has no sound output";
        return false;
    }
    output->setChannelLayout(wish.channels, wish.first);
    return output->start(mixer, wish.device, error);
}

}

ClipAudioDriver::ClipAudioDriver(OutputFactory factory) : feeder_(mixer_), factory_(std::move(factory)) {}

ClipAudioDriver::~ClipAudioDriver() {
    stopOutput();
    stopThread();
}

void ClipAudioDriver::configureFollow(const FollowSettings& settings) {
    for (Lane& lane : lanes_) {
        lane.follower.configure(settings);
    }
}

bool ClipAudioDriver::startOutput(const std::string& deviceId, std::string& error, int channels, int first) {
    stopOutput();
    std::unique_ptr<AudioOutput> output = factory_();
    if (!openOn(output.get(), mixer_, {deviceId, channels, first}, error)) {
        return false;
    }
    output_ = std::move(output);
    return true;
}

void ClipAudioDriver::startOutputSimulated(double skew) {
    stopOutput();
    std::unique_ptr<AudioOutput> output = createSimulatedOutput(skew);
    std::string error;
    output->start(mixer_, std::string(), error);
    output_ = std::move(output);
}

void ClipAudioDriver::startOutputManual(double latencySeconds) {
    stopOutput();
    mixer_.prepare(kClipAudioRate);
    manual_ = true;
    manualLatency_ = std::clamp(latencySeconds, 0.0, 1.0);
    manualCarry_ = 0.0;
    manualBuffer_.assign(ClipAudioMixer::kMaxBlock * 2, 0.0f);
}

void ClipAudioDriver::renderManual(double seconds) {
    if (!manual_ || !(seconds > 0.0)) {
        return;
    }
    double frames = manualCarry_ + std::min(seconds, 0.5) * static_cast<double>(kClipAudioRate);
    constexpr size_t block = 480;
    while (frames >= static_cast<double>(block)) {
        mixer_.render(manualBuffer_.data(), block);
        frames -= static_cast<double>(block);
    }
    manualCarry_ = frames;
}

void ClipAudioDriver::stopOutput() {
    manual_ = false;
    if (job_) {
        takeJob();
    }
    if (output_) {
        output_->stop();
        output_.reset();
    }
    discard_ = false;
    tried_ = false;
    outputMessage_.clear();
}

void ClipAudioDriver::startJob(bool open) {
    std::shared_ptr<OutputJob> job = std::make_shared<OutputJob>();
    job->old = std::move(output_);
    job_ = job;
    worker_ = std::thread([job, open, wish = wish_, factory = factory_, &mixer = mixer_]() {
        try {
            if (job->old) {
                job->old->stop();
                job->old.reset();
            }
            if (open) {
                std::unique_ptr<AudioOutput> output = factory();
                if (openOn(output.get(), mixer, wish, job->error)) {
                    job->output = std::move(output);
                }
            }
        } catch (...) {
            job->error = "The audio device could not be opened";
        }
        job->done.store(true);
    });
}

void ClipAudioDriver::takeJob() {
    if (worker_.joinable()) {
        worker_.join();
    }
    const std::shared_ptr<OutputJob> job = std::exchange(job_, nullptr);
    output_ = std::move(job->output);
    outputError_ = job->error;
}

bool ClipAudioDriver::outputBusy() {
    if (!job_) {
        return false;
    }
    if (!job_->done.load()) {
        return true;
    }
    takeJob();
    if (std::exchange(discard_, false) && output_) {
        startJob(false);
        return true;
    }
    return false;
}

bool ClipAudioDriver::waitForOutput(double seconds) {
    const auto began = std::chrono::steady_clock::now();
    while (outputBusy()) {
        if (std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count() >= seconds) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return true;
}

void ClipAudioDriver::closeOutput() {
    manual_ = false;
    retryAt_ = 0.0;
    tried_ = false;
    outputMessage_.clear();
    if (outputBusy()) {
        discard_ = true;
    } else if (output_) {
        startJob(false);
    }
}

void ClipAudioDriver::keepOutput(const OutputWish& wish, double now) {
    if (outputBusy()) {
        return;
    }
    const bool changed = !(wish == wish_);
    if (!changed && outputRunning()) {
        tried_ = false;
        outputMessage_.clear();
        return;
    }
    if (changed) {
        wish_ = wish;
        retryAt_ = now;
        outputMessage_.clear();
    } else if (tried_) {
        outputMessage_ = outputError_;
        retryAt_ = now + kRetrySeconds;
    }
    tried_ = false;
    if (now >= retryAt_) {
        tried_ = true;
        retryAt_ = now + kReopenSeconds;
        startJob(true);
    }
}

void ClipAudioDriver::startThread() {
    feeder_.start();
}

void ClipAudioDriver::stopThread() {
    feeder_.stop();
}

void ClipAudioDriver::setTransition(const LayerAudioRequest& request, float gainDb) {
    transition_ = request;
    AudioStrip strip;
    strip.gainDb = gainDb;
    transitionStrip_ = sanitisedStrip(strip);
}

void ClipAudioDriver::send(int layer, Lane& lane, const FeedCommand& command, double wall) {
    feeder_.command(layer, command);
    lane.commanded = true;
    lane.commandedAt = wall;
}

bool ClipAudioDriver::failedShortlyBefore(int layer, const Lane& lane, double wall) const {
    return std::fabs(wall - lane.commandedAt) < kFailedFileSeconds && feeder_.failed(layer);
}

void ClipAudioDriver::update(double wall, const std::array<LayerAudioRequest, kClipAudioLayers>& layers) {
    MixerControl control;
    control.mix = mix_;
    control.transition = transitionStrip_;
    const double latency = (useFixedLatency_ ? fixedLatency_ : (output_ ? output_->latencySeconds() : 0.0)) + offset_ + static_cast<double>(ClipAudioMixer::latencyFramesFor(mix_)) / static_cast<double>(mixer_.rate());
    for (int i = 0; i < kSoundLanes; ++i) {
        const size_t index = static_cast<size_t>(i);
        Lane& lane = lanes_[index];
        const LayerAudioRequest& request = i == kTransitionLane ? transition_ : layers[index];
        AudioVoice& voice = mixer_.voice(i);
        const bool hasPath = !request.path.empty();
        lane.wanted = request.wanted && hasPath;
        if (hasPath && !request.wanted) {
            const bool again = std::fabs(wall - lane.commandedAt) >= kFailedFileSeconds && feeder_.failed(i);
            if (lane.path != request.path || !lane.commanded || again) {
                FeedCommand preload;
                preload.serial = ++serialCounter_;
                preload.path = request.path;
                lane.path = request.path;
                send(i, lane, preload, wall);
            }
            lane.follower.reset();
            lane.last = FollowOutput{};
            continue;
        }
        if (!lane.wanted) {
            if (lane.commanded) {
                FeedCommand stop;
                stop.serial = ++serialCounter_;
                feeder_.command(i, stop);
                lane.commanded = false;
                lane.path.clear();
            }
            lane.follower.reset();
            lane.last = FollowOutput{};
            continue;
        }
        if (lane.path != request.path) {
            lane.follower.reset();
            lane.path = request.path;
            lane.commanded = false;
        }
        FollowInput in;
        in.wall = wall;
        in.position = request.position;
        in.rangeIn = request.rangeIn;
        in.rangeOut = request.rangeOut;
        in.nominalSpeed = request.nominalSpeed;
        in.reverse = request.reverse;
        in.paused = request.paused;
        in.finished = request.finished;
        in.loops = request.loops;
        in.passes = request.passes;
        in.latency = latency;
        in.audioTimeline = voice.timeline();
        in.audioPrimed = voice.active();
        const FollowOutput out = lane.follower.update(in);
        lane.last = out;
        if (out.restart || !lane.commanded) {
            FeedCommand command;
            command.serial = ++serialCounter_;
            command.path = request.path;
            command.startSeconds = out.audible ? out.restartAt : request.position;
            command.loop = request.loops;
            command.loopIn = request.rangeIn;
            command.loopOut = request.rangeOut;
            command.endAt = request.loops ? 0.0 : request.rangeOut;
            const bool pointless = lane.commanded && out.reason == FollowStalled && failedShortlyBefore(i, lane, wall);
            if ((out.audible || !lane.commanded) && !pointless) {
                send(i, lane, command, wall);
            }
        }
        VoiceControl& vc = control.voices[index];
        vc.active = out.audible;
        vc.group = std::clamp(request.group, 0, kClipAudioGroups);
        vc.rate = out.rate;
        lane.rate = out.rate;
    }
    mixer_.publish(control);
}

double ClipAudioDriver::heardDelaySeconds() const {
    const double device = useFixedLatency_ ? fixedLatency_ : outputLatency();
    const double total = device + offset_ + static_cast<double>(ClipAudioMixer::latencyFramesFor(mix_)) / static_cast<double>(mixer_.rate());
    return std::isfinite(total) ? std::max(0.0, total) : 0.0;
}

bool ClipAudioDriver::scheduleFx(int bus, AudioFxParam param, float unit, std::uint64_t frame) {
    AudioFxEvent event;
    if (!audioFxEventFromUnit(bus, param, unit, frame, event)) {
        return false;
    }
    return mixer_.scheduleFx(event);
}

bool ClipAudioDriver::scheduleFxAfter(int bus, AudioFxParam param, float unit, double seconds) {
    const double ahead = std::isfinite(seconds) ? std::max(0.0, seconds) : 0.0;
    const std::uint64_t frames = static_cast<std::uint64_t>(std::llround(ahead * static_cast<double>(mixer_.rate())));
    return scheduleFx(bus, param, unit, mixer_.audioClockFrames() + frames);
}

LayerAudioStatus ClipAudioDriver::status(int layer) const {
    LayerAudioStatus s;
    if (layer < 0 || layer >= kSoundLanes) {
        return s;
    }
    const Lane& lane = lanes_[static_cast<size_t>(layer)];
    const AudioVoice& voice = mixer_.voice(layer);
    s.wanted = lane.wanted;
    s.audible = lane.last.audible;
    s.primed = voice.active();
    s.path = lane.path;
    s.feed = feeder_.status(layer);
    s.drift = lane.last.drift;
    s.rate = lane.rate;
    s.timeline = voice.timeline();
    s.restarts = lane.follower.restarts();
    s.corrections = lane.follower.corrections();
    s.underruns = voice.underruns();
    s.underrunFrames = voice.underrunFrames();
    s.lastReason = lane.last.reason;
    s.peak = layer < kClipAudioLayers ? mixer_.stats().layerPeak[static_cast<size_t>(layer)] : 0.0f;
    return s;
}

}
