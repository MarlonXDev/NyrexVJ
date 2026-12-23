#include "render/recorder.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <thread>
#include <utility>

namespace nvj {

double steadyNowSeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

Recorder::Recorder() : schedule_(60), clock_(&steadyNowSeconds) {}

Recorder::~Recorder() {
    shutdown(10.0);
}

void Recorder::setNow(double (*clock)()) {
    clock_ = clock != nullptr ? clock : &steadyNowSeconds;
}

void Recorder::setTestHooks(const RecorderTestHooks& hooks) {
    hooks_ = hooks;
}

bool Recorder::active() const {
    if (!video_) {
        return false;
    }
    const RecordState state = video_->state();
    return state == RecordState::Starting || state == RecordState::Recording || state == RecordState::Finishing;
}

bool Recorder::recording() const {
    return video_ && !stopping_ && video_->state() == RecordState::Recording;
}

bool Recorder::start(const RecordSettings& requested, int sourceWidth, int sourceHeight, int audioRate, const std::string& pathUtf8, std::string& error, std::string& detail) {
    return begin(requested, {}, sourceWidth, sourceHeight, audioRate, pathUtf8, error, detail);
}

bool Recorder::startNetwork(const RecordSettings& requested, const std::vector<streamout::Target>& targets, int sourceWidth, int sourceHeight, std::string& error, std::string& detail) {
    if (targets.empty()) {
        error = "No address is entered";
        return false;
    }
    std::string shown;
    for (const streamout::Target& target : targets) {
        shown += (shown.empty() ? "" : ", ") + target.display;
    }
    pump_.reset();
    return begin(requested, targets, sourceWidth, sourceHeight, streamout::kSoundRate, shown, error, detail);
}

bool Recorder::startTarget(const streamout::Target& target) {
    return video_ && video_->startTarget(target);
}

void Recorder::stopTarget(int slot) {
    if (video_) {
        video_->stopTarget(slot);
    }
}

void Recorder::setSoundOffset(double seconds) {
    if (video_) {
        video_->setSoundOffset(seconds);
    }
}

void Recorder::pullSound(StereoSource* source) {
    if (!video_ || firstFrame_ || !video_->hasSound() || video_->suspended()) {
        return;
    }
    const double wall = clock_() - origin_;
    const std::vector<float>& chunk = pump_.pull(source, wall, streamout::kSoundRate);
    if (!chunk.empty()) {
        video_->submitAudio(chunk.data(), chunk.size() / 2u, wall);
    }
}

bool Recorder::begin(const RecordSettings& requested, const std::vector<streamout::Target>& targets, int sourceWidth, int sourceHeight, int audioRate, const std::string& pathUtf8, std::string& error, std::string& detail) {
    if (active() || !reported_) {
        error = "A recording is already running";
        return false;
    }
    const RecordCheck check = checkRecordSettings(requested, sourceWidth, sourceHeight);
    if (!check.valid) {
        error = check.problem;
        return false;
    }
    video_ = std::make_unique<VideoRecorder>();
    video_->setTestHooks(hooks_);
    if (!targets.empty()) {
        video_->setNetworkTargets(targets);
    }
    const int rate = check.settings.audio && audioRate > 0 ? audioRate : 0;
    const bool opened = backgroundStart_ ? video_->openInBackground(check.settings, pathUtf8, rate) : video_->open(check.settings, pathUtf8, rate, error, detail);
    if (!opened) {
        video_.reset();
        return false;
    }
    settings_ = check.settings;
    path_ = pathUtf8;
    network_ = !targets.empty();
    schedule_ = FrameSchedule(settings_.fps);
    oldest_ = 0;
    next_ = 0;
    busy_ = 0;
    droppedPool_ = 0;
    droppedReadback_ = 0;
    sizeChanges_ = 0;
    captured_ = 0;
    captureMs_ = 0.0;
    captureMsMax_ = 0.0;
    lastSourceWidth_ = sourceWidth;
    lastSourceHeight_ = sourceHeight;
    firstFrame_ = true;
    origin_ = 0.0;
    reported_ = false;
    exact_ = false;
    stopping_ = false;
    away_ = false;
    awaySlots_ = 0;
    return true;
}

bool Recorder::startExact(const RecordSettings& requested, int sourceWidth, int sourceHeight, int audioRate, const std::string& pathUtf8, std::string& error, std::string& detail) {
    const bool background = std::exchange(backgroundStart_, false);
    const bool started = start(requested, sourceWidth, sourceHeight, audioRate, pathUtf8, error, detail);
    backgroundStart_ = background;
    if (!started) {
        return false;
    }
    exact_ = true;
    firstFrame_ = false;
    origin_ = 0.0;
    return true;
}

bool Recorder::captureExact(GLuint texture, int sourceWidth, int sourceHeight, int64_t index, double timeoutSeconds, std::string& error) {
    if (!video_ || !exact_ || texture == 0 || sourceWidth <= 0 || sourceHeight <= 0) {
        error = "No exact recording is running";
        return false;
    }
    const auto began = std::chrono::steady_clock::now();
    const auto expired = [&]() {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count() >= timeoutSeconds;
    };
    if (!ensureGl()) {
        video_->cancel();
        error = "The graphics card could not prepare the capture buffers";
        return false;
    }
    while (busy_ >= kSlots) {
        harvest(true);
        if (video_->stats().state != RecordState::Recording) {
            error = video_->stats().error.empty() ? std::string("The encoder stopped") : video_->stats().error;
            return false;
        }
        if (busy_ >= kSlots && expired()) {
            error = "The picture readback did not finish in time";
            return false;
        }
    }
    uint8_t* frame = nullptr;
    while (frame == nullptr) {
        harvest(false);
        frame = video_->acquireFrame();
        if (frame != nullptr) {
            break;
        }
        if (video_->stats().state != RecordState::Recording) {
            error = video_->stats().error.empty() ? std::string("The encoder stopped") : video_->stats().error;
            return false;
        }
        if (expired()) {
            error = "The encoder did not take pictures in time";
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    if (sourceWidth != lastSourceWidth_ || sourceHeight != lastSourceHeight_) {
        ++sizeChanges_;
        lastSourceWidth_ = sourceWidth;
        lastSourceHeight_ = sourceHeight;
    }

    readBack(texture, sourceWidth, sourceHeight, frame, index);
    harvest(false);
    const double elapsed = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
    captureMs_ = captured_ == 1 ? elapsed : captureMs_ * 0.95 + elapsed * 0.05;
    captureMsMax_ = std::max(captureMsMax_, elapsed);
    return true;
}

bool Recorder::pushSamplesExact(const float* samples, size_t count, double mediaSeconds, double timeoutSeconds) {
    if (!video_ || !exact_ || samples == nullptr || count == 0) {
        return true;
    }
    return video_->submitAudioWaiting(samples, count, mediaSeconds, timeoutSeconds);
}

bool Recorder::finishExact(double mediaSeconds, std::string& error) {
    if (!video_ || !exact_) {
        error = "No exact recording is running";
        return false;
    }
    if (video_->stats().state != RecordState::Recording) {
        error = video_->stats().error.empty() ? std::string("The encoder stopped") : video_->stats().error;
        return false;
    }
    harvest(true);
    video_->finish(std::max(mediaSeconds, 0.0));
    return true;
}

bool Recorder::ensureGl() {
    if (glReady_) {
        return true;
    }
    const size_t bytes = recordFrameBytes(settings_);
    GLint previousRead = 0;
    GLint previousDraw = 0;
    GLint previousTexture = 0;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &previousRead);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &previousDraw);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
    const bool created = target_.create(settings_.width, settings_.height);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(previousRead));
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(previousDraw));
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previousTexture));
    if (!created) {
        return false;
    }
    glGenFramebuffers(1, &readFramebuffer_);
    GLint previousPack = 0;
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &previousPack);
    for (Slot& slot : slots_) {
        glGenBuffers(1, &slot.buffer);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, slot.buffer);
        glBufferData(GL_PIXEL_PACK_BUFFER, static_cast<GLsizeiptr>(bytes), nullptr, GL_STREAM_READ);
        slot.fence = nullptr;
        slot.frame = nullptr;
        slot.busy = false;
    }
    glBindBuffer(GL_PIXEL_PACK_BUFFER, static_cast<GLuint>(previousPack));
    glReady_ = true;
    return true;
}

void Recorder::releaseGl() {
    if (!glReady_) {
        return;
    }
    abandonSlots();
    for (Slot& slot : slots_) {
        if (slot.buffer != 0) {
            glDeleteBuffers(1, &slot.buffer);
            slot.buffer = 0;
        }
    }
    if (readFramebuffer_ != 0) {
        glDeleteFramebuffers(1, &readFramebuffer_);
        readFramebuffer_ = 0;
    }
    target_.destroy();
    glReady_ = false;
}

void Recorder::abandonSlots() {
    for (Slot& slot : slots_) {
        if (slot.busy) {
            if (slot.fence != nullptr) {
                glDeleteSync(slot.fence);
                slot.fence = nullptr;
            }
            if (slot.frame != nullptr && video_) {
                video_->discardFrame(slot.frame);
            }
            slot.frame = nullptr;
            slot.busy = false;
        }
    }
    busy_ = 0;
    oldest_ = 0;
    next_ = 0;
}

void Recorder::harvest(bool wait) {
    if (!glReady_ || !video_) {
        return;
    }
    const size_t bytes = recordFrameBytes(settings_);
    GLint previousPack = 0;
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &previousPack);
    while (busy_ > 0) {
        Slot& slot = slots_[oldest_];
        const GLuint64 timeout = wait ? 200000000ull : 0ull;
        const GLenum result = glClientWaitSync(slot.fence, GL_SYNC_FLUSH_COMMANDS_BIT, timeout);
        if (result == GL_TIMEOUT_EXPIRED) {
            break;
        }
        glDeleteSync(slot.fence);
        slot.fence = nullptr;
        bool copied = false;
        if (result != GL_WAIT_FAILED) {
            glBindBuffer(GL_PIXEL_PACK_BUFFER, slot.buffer);
            const void* mapped = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, static_cast<GLsizeiptr>(bytes), GL_MAP_READ_BIT);
            if (mapped != nullptr) {
                std::memcpy(slot.frame, mapped, bytes);
                glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
                copied = true;
            }
        }
        if (copied) {
            video_->submitFrame(slot.frame, slot.index);
        } else {
            video_->discardFrame(slot.frame);
            ++droppedReadback_;
        }
        slot.frame = nullptr;
        slot.busy = false;
        oldest_ = (oldest_ + 1) % kSlots;
        --busy_;
    }
    glBindBuffer(GL_PIXEL_PACK_BUFFER, static_cast<GLuint>(previousPack));
}

void Recorder::readBack(GLuint texture, int sourceWidth, int sourceHeight, uint8_t* frame, int64_t index) {
    GLint previousRead = 0;
    GLint previousDraw = 0;
    GLint previousPack = 0;
    GLint previousAlignment = 4;
    const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &previousRead);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &previousDraw);
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &previousPack);
    glGetIntegerv(GL_PACK_ALIGNMENT, &previousAlignment);
    if (scissor) {
        glDisable(GL_SCISSOR_TEST);
    }

    const FitRect fit = fitPicture(sourceWidth, sourceHeight, settings_.width, settings_.height);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, readFramebuffer_);
    glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, target_.fbo);
    if (fit.width != settings_.width || fit.height != settings_.height) {
        const GLfloat black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        glClearBufferfv(GL_COLOR, 0, black);
    }
    const bool same = sourceWidth == fit.width && sourceHeight == fit.height;
    glBlitFramebuffer(0, 0, sourceWidth, sourceHeight, fit.x, fit.y + fit.height, fit.x + fit.width, fit.y, GL_COLOR_BUFFER_BIT, same ? GL_NEAREST : GL_LINEAR);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, target_.fbo);
    glReadBuffer(GL_COLOR_ATTACHMENT0);

    Slot& slot = slots_[next_];
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, slot.buffer);
    glReadPixels(0, 0, settings_.width, settings_.height, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    slot.fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    slot.frame = frame;
    slot.index = index;
    slot.busy = true;
    next_ = (next_ + 1) % kSlots;
    ++busy_;
    ++captured_;

    glPixelStorei(GL_PACK_ALIGNMENT, previousAlignment);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, static_cast<GLuint>(previousPack));
    glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(previousRead));
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(previousDraw));
    if (scissor) {
        glEnable(GL_SCISSOR_TEST);
    }
}

void Recorder::capture(GLuint texture, int sourceWidth, int sourceHeight, double nowSeconds) {
    if (!video_ || texture == 0 || sourceWidth <= 0 || sourceHeight <= 0) {
        return;
    }
    if (stopping_ || video_->state() != RecordState::Recording) {
        if (glReady_ && busy_ > 0) {
            harvest(false);
        }
        return;
    }
    const auto began = std::chrono::steady_clock::now();
    if (video_->suspended()) {
        away_ = true;
        if (glReady_ && busy_ > 0) {
            harvest(false);
        }
        return;
    }
    if (!ensureGl()) {
        video_->cancel();
        return;
    }
    harvest(false);
    if (!schedule_.wouldAccept(nowSeconds)) {
        schedule_.consider(nowSeconds);
        return;
    }
    if (busy_ >= kSlots) {
        ++droppedReadback_;
        return;
    }
    uint8_t* frame = video_->acquireFrame();
    if (frame == nullptr) {
        ++droppedPool_;
        return;
    }
    const FrameDecision decision = schedule_.consider(nowSeconds);
    if (!decision.accept) {
        video_->discardFrame(frame);
        return;
    }
    if (away_) {
        away_ = false;
        awaySlots_ += static_cast<uint64_t>(std::max<int64_t>(decision.missed, 0));
    }
    if (firstFrame_) {
        firstFrame_ = false;
        origin_ = nowSeconds;
    }
    if (sourceWidth != lastSourceWidth_ || sourceHeight != lastSourceHeight_) {
        ++sizeChanges_;
        lastSourceWidth_ = sourceWidth;
        lastSourceHeight_ = sourceHeight;
    }

    readBack(texture, sourceWidth, sourceHeight, frame, decision.index);

    const double elapsed = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
    captureMs_ = captured_ == 1 ? elapsed : captureMs_ * 0.95 + elapsed * 0.05;
    captureMsMax_ = std::max(captureMsMax_, elapsed);
}

void Recorder::pushSamples(const float* samples, size_t count, int sampleRate) {
    (void)sampleRate;
    if (!video_ || firstFrame_ || samples == nullptr || count == 0) {
        return;
    }
    if (video_->soundChannels() < 2) {
        video_->submitAudio(samples, count, clock_() - origin_);
        return;
    }
    mixed_.resize(count * 2u);
    for (size_t i = 0; i < count; ++i) {
        mixed_[i * 2u] = samples[i];
        mixed_[i * 2u + 1u] = samples[i];
    }
    video_->submitAudio(mixed_.data(), count, clock_() - origin_);
}

void Recorder::pushStereo(const float* stereo, size_t frames, int sampleRate) {
    (void)sampleRate;
    if (!video_ || firstFrame_ || stereo == nullptr || frames == 0) {
        return;
    }
    if (video_->soundChannels() >= 2) {
        video_->submitAudio(stereo, frames, clock_() - origin_);
        return;
    }
    mixed_.resize(frames);
    for (size_t i = 0; i < frames; ++i) {
        mixed_[i] = (stereo[i * 2u] + stereo[i * 2u + 1u]) * 0.5f;
    }
    video_->submitAudio(mixed_.data(), frames, clock_() - origin_);
}

void Recorder::stop(double nowSeconds) {
    if (!video_) {
        return;
    }
    const RecordState state = video_->state();
    if (state == RecordState::Starting) {
        video_->cancel();
        return;
    }
    if (state != RecordState::Recording || stopping_) {
        return;
    }
    stopping_ = true;
    stopWall_ = firstFrame_ ? 0.0 : std::max(nowSeconds - origin_, 0.0);
    finishWhenHarvested();
}

void Recorder::finishWhenHarvested() {
    if (!stopping_) {
        return;
    }
    harvest(false);
    if (busy_ == 0) {
        stopping_ = false;
        video_->finish(stopWall_);
    }
}

void Recorder::cancel() {
    if (!video_) {
        return;
    }
    abandonSlots();
    video_->cancel();
}

RecordEvent Recorder::service() {
    if (!video_ || reported_) {
        return RecordEvent::None;
    }
    const RecordState state = video_->state();
    if (state == RecordState::Starting) {
        return RecordEvent::None;
    }
    if (state == RecordState::Recording) {
        finishWhenHarvested();
        return RecordEvent::None;
    }
    stopping_ = false;
    if (state == RecordState::Finishing) {
        harvest(false);
        return RecordEvent::None;
    }
    if (!video_->settled()) {
        return RecordEvent::None;
    }
    video_->waitUntilDone(5.0);
    releaseGl();
    reported_ = true;
    if (state == RecordState::Finished) {
        return RecordEvent::Finished;
    }
    return state == RecordState::Failed ? RecordEvent::Failed : RecordEvent::Cancelled;
}

void Recorder::shutdown(double timeoutSeconds) {
    if (!video_) {
        return;
    }
    if (video_->state() == RecordState::Recording) {
        harvest(!network_);
        stop(clock_());
        if (stopping_) {
            abandonSlots();
            finishWhenHarvested();
        }
    }
    if (!video_->waitUntilDone(timeoutSeconds)) {
        video_->cancel();
        video_->waitUntilDone(5.0);
    }
    releaseGl();
    video_.reset();
    reported_ = true;
}

RecordStatus Recorder::status() const {
    RecordStatus status;
    if (!video_) {
        return status;
    }
    const RecordStats stats = video_->stats();
    status.state = stats.state;
    status.stop = stats.stop;
    status.path = stats.path;
    status.error = stats.error;
    status.detail = stats.detail;
    status.encoder = stats.encoder;
    status.audioNote = stats.audioNote;
    status.width = settings_.width;
    status.height = settings_.height;
    status.fps = settings_.fps;
    status.frames = stats.framesEncoded;
    status.bytes = stats.bytes;
    status.droppedPool = droppedPool_;
    status.droppedReadback = droppedReadback_;
    status.missedSlots = static_cast<uint64_t>(schedule_.missedTotal()) > awaySlots_ ? static_cast<uint64_t>(schedule_.missedTotal()) - awaySlots_ : 0;
    status.surplusFrames = static_cast<uint64_t>(schedule_.surplusTotal());
    status.sizeChanges = sizeChanges_;
    status.seconds = stats.videoSeconds;
    status.audioSeconds = stats.audioSeconds;
    status.audioInsertedSeconds = stats.audioInsertedSeconds;
    status.audioDroppedSeconds = stats.audioDroppedSeconds;
    status.audioOverruns = stats.audioOverruns;
    status.encodeMs = stats.encodeMsAverage;
    status.encodeMsMax = stats.encodeMsMax;
    status.captureMs = captureMs_;
    status.captureMsMax = captureMsMax_;
    status.queue = stats.queueDepth;
    status.queueMax = stats.queueDepthMax;
    status.pool = stats.poolSize;
    status.audio = stats.audioActive;
    status.network = stats.network;
    status.connected = stats.connected;
    status.link = stats.link;
    status.lastError = stats.lastError;
    status.reconnects = stats.reconnects;
    status.connectAttempts = stats.connectAttempts;
    status.framesAway = stats.framesAway;
    status.framesStale = stats.framesStale;
    status.sendTimeouts = stats.sendTimeouts;
    status.connectedSeconds = stats.connectedSeconds;
    status.retryInSeconds = stats.retryInSeconds;
    status.sendMs = stats.sendMsAverage;
    status.sendMsMax = stats.sendMsMax;
    status.targets = stats.targets;
    return status;
}

}
