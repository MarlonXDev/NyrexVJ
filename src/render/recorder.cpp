#include "render/recorder.hpp"

#include "audio/audio_channels.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <thread>
#include <utility>

namespace nvj {

namespace {

constexpr size_t kMostPartsClosing = 3;

}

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
    if (!video_ || !video_->hasSound()) {
        return;
    }
    const double now = clock_();
    const std::vector<float>& chunk = pump_.pull(source, now, streamout::kSoundRate);
    if (!chunk.empty() && !firstFrame_ && !video_->suspended()) {
        video_->submitAudio(chunk.data(), chunk.size() / 2u, now - origin_);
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
    audioRate_ = audioRate;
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

bool Recorder::pushStereoExact(const float* stereo, size_t frames, double mediaSeconds, double timeoutSeconds) {
    if (!video_ || !exact_ || stereo == nullptr || frames == 0) {
        return true;
    }
    return video_->submitAudioWaiting(soundForFile(stereo, frames), frames, mediaSeconds, timeoutSeconds);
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
    if (following_ && following_->recording()) {
        following_->capture(texture, sourceWidth, sourceHeight, nowSeconds);
        if (!following_->firstFrame_) {
            overlapUntil_ = overlapUntil_ < 0.0 ? nowSeconds + kSplitOverlapSeconds : overlapUntil_;
            if (nowSeconds >= overlapUntil_) {
                passOn(nowSeconds);
                return;
            }
        }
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

const float* Recorder::soundForFile(const float* stereo, size_t frames) {
    if (video_->soundChannels() >= 2) {
        return stereo;
    }
    stereoToMono(stereo, frames, AudioChannel::Mix, mixed_);
    return mixed_.data();
}

void Recorder::pushStereo(const float* stereo, size_t frames, int sampleRate) {
    if (following_) {
        following_->pushStereo(stereo, frames, sampleRate);
    }
    if (!video_ || firstFrame_ || stereo == nullptr || frames == 0) {
        return;
    }
    video_->submitAudio(soundForFile(stereo, frames), frames, clock_() - origin_);
}

bool Recorder::split(const std::string& pathUtf8, std::string& error, std::string& detail) {
    if (!recording() || network_ || exact_) {
        error = "No recording is running";
        return false;
    }
    if (following_ || closing_.size() >= kMostPartsClosing) {
        error = "The last file is still being closed";
        return false;
    }
    std::unique_ptr<Recorder> following = std::make_unique<Recorder>();
    following->clock_ = clock_;
    following->hooks_ = hooks_;
    following->backgroundStart_ = backgroundStart_;
    if (!following->begin(settings_, {}, lastSourceWidth_, lastSourceHeight_, audioRate_, pathUtf8, error, detail)) {
        return false;
    }
    following_ = std::move(following);
    overlapUntil_ = -1.0;
    return true;
}

void Recorder::swapTake(Recorder& other) {
    std::swap(video_, other.video_);
    std::swap(settings_, other.settings_);
    std::swap(schedule_, other.schedule_);
    std::swap(slots_, other.slots_);
    std::swap(readFramebuffer_, other.readFramebuffer_);
    std::swap(target_, other.target_);
    std::swap(oldest_, other.oldest_);
    std::swap(next_, other.next_);
    std::swap(busy_, other.busy_);
    std::swap(lastSourceWidth_, other.lastSourceWidth_);
    std::swap(lastSourceHeight_, other.lastSourceHeight_);
    std::swap(glReady_, other.glReady_);
    std::swap(reported_, other.reported_);
    std::swap(firstFrame_, other.firstFrame_);
    std::swap(stopping_, other.stopping_);
    std::swap(stopWall_, other.stopWall_);
    std::swap(away_, other.away_);
    std::swap(awaySlots_, other.awaySlots_);
    std::swap(origin_, other.origin_);
    std::swap(droppedPool_, other.droppedPool_);
    std::swap(droppedReadback_, other.droppedReadback_);
    std::swap(sizeChanges_, other.sizeChanges_);
    std::swap(captured_, other.captured_);
    std::swap(captureMs_, other.captureMs_);
    std::swap(captureMsMax_, other.captureMsMax_);
    std::swap(path_, other.path_);
    std::swap(audioRate_, other.audioRate_);
}

void Recorder::passOn(double nowSeconds) {
    swapTake(*following_);
    following_->stop(nowSeconds);
    closing_.push_back(std::move(following_));
    overlapUntil_ = -1.0;
}

void Recorder::dropFollowing() {
    if (following_) {
        following_->cancel();
        closing_.push_back(std::move(following_));
        overlapUntil_ = -1.0;
    }
}

void Recorder::serviceParts() {
    if (following_ && !following_->active()) {
        closing_.push_back(std::move(following_));
        overlapUntil_ = -1.0;
    }
    if (following_ && !recording()) {
        passOn(clock_());
    }
    for (auto it = closing_.begin(); it != closing_.end();) {
        const RecordEvent event = (*it)->service();
        if (event == RecordEvent::None) {
            ++it;
            continue;
        }
        parts_.push_back({event, (*it)->captured_ == 0, (*it)->status()});
        it = closing_.erase(it);
    }
}

bool Recorder::takePart(RecordPart& part) {
    if (parts_.empty()) {
        return false;
    }
    part = std::move(parts_.front());
    parts_.erase(parts_.begin());
    return true;
}

void Recorder::stop(double nowSeconds) {
    if (!video_) {
        return;
    }
    if (following_ && following_->recording() && !following_->firstFrame_) {
        passOn(nowSeconds);
    } else {
        dropFollowing();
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
    dropFollowing();
    abandonSlots();
    video_->cancel();
}

RecordEvent Recorder::service() {
    serviceParts();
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
    if (following_) {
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
    dropFollowing();
    for (const std::unique_ptr<Recorder>& part : closing_) {
        part->shutdown(timeoutSeconds);
    }
    closing_.clear();
    if (!video_) {
        return;
    }
    const RecordState state = video_->state();
    if (state == RecordState::Starting) {
        video_->cancel();
    } else if (state == RecordState::Recording) {
        harvest(!network_);
        stop(clock_());
        if (stopping_) {
            abandonSlots();
            finishWhenHarvested();
        }
    }
    if (!video_->waitUntilDone(timeoutSeconds)) {
        if (network_) {
            video_->cancel();
        } else {
            video_->skipQueued();
        }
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
