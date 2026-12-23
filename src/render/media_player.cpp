#include "render/media_player.hpp"

#include "core/log.hpp"
#include "media/media_image.hpp"
#include "media/media_jobs.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>

namespace nvj {

MediaPlayer::MediaPlayer(std::string label, std::string path, bool video, VideoGpu* gpu, const VideoOptions& options) : label_(std::move(label)), path_(std::move(path)), video_(video), gpu_(gpu), options_(options) {
    if (video_ && gpu_ != nullptr) {
        uploader_ = std::make_unique<VideoUploader>(*gpu_);
    }
}

void MediaPlayer::forgetFrames() {
    lastFrame_ = 0;
    flowTexture_ = 0;
    if (flow_) {
        flow_->reset();
    }
}

void MediaPlayer::setFlowSettings(const flow::Settings& settings) {
    const flow::Settings next = flow::sanitised(settings);
    if (next == flowSettings_) {
        return;
    }
    flowSettings_ = next;
    if (decoder_) {
        decoder_->setGpuFramesAllowed(next.mode == flow::Mode::Off);
    }
    if (next.mode == flow::Mode::Off) {
        flowTexture_ = 0;
        lastFrame_ = 0;
        flow_.reset();
        return;
    }
    if (flow_) {
        flow_->configure(next);
    }
}

FlowStatus MediaPlayer::flowStatus() const {
    if (flow_) {
        return flow_->status();
    }
    FlowStatus status;
    status.mode = flowSettings_.mode;
    status.requested = flowSettings_.tier;
    status.current = flowSettings_.tier;
    status.state = flowSettings_.mode == flow::Mode::Off ? "off" : "waiting for the first picture";
    status.budgetBytes = flow::globalBudget().limit();
    status.budgetUsed = flow::globalBudget().used();
    return status;
}

bool MediaPlayer::presentFlow(const std::shared_ptr<const VideoFrame>& frame, double seconds) {
    if (!flow_) {
        flow_ = std::make_unique<FlowSession>(*gpu_);
        flow_->configure(flowSettings_);
    }
    const GLuint texture = flow_->step(*decoder_, *uploader_, frame, seconds, PlaybackDriver::periodOf(info_));
    if (flow_->uploaderFrame() != 0) {
        lastFrame_ = flow_->uploaderFrame();
    }
    flowTexture_ = texture;
    return texture != 0;
}

MediaPlayer::~MediaPlayer() {
    dropLoads();
    dropDecoder();
    uploader_.reset();
    destroyTexture();
}

void MediaPlayer::dropLoads() {
    imageLoad_.drop(mediajobs::closing());
    videoLoad_.drop(mediajobs::closing());
    upgradeLoad_.drop(mediajobs::closing());
    upgradePath_.clear();
    upload_.cancel();
}

void MediaPlayer::dropDecoder() {
    mediajobs::closeLater(std::move(decoder_));
    decoder_.reset();
}

bool MediaPlayer::hasPicture() const {
    return uploader_ ? uploader_->hasPicture() : hasPicture_;
}

int MediaPlayer::width() const {
    if (uploader_) {
        return uploader_->hasPicture() ? uploader_->width() : info_.decodedWidth;
    }
    return width_;
}

int MediaPlayer::height() const {
    if (uploader_) {
        return uploader_->hasPicture() ? uploader_->height() : info_.decodedHeight;
    }
    return height_;
}

void MediaPlayer::setVideoOptions(const VideoOptions& options) {
    options_ = options;
    hardwareRetired_ = false;
    hardwareFailure_.clear();
}

void MediaPlayer::destroyTexture() {
    if (texture_ != 0) {
        glDeleteTextures(1, &texture_);
        texture_ = 0;
    }
    width_ = 0;
    height_ = 0;
    hasPicture_ = false;
}

VideoOptions MediaPlayer::effectiveOptions() const {
    VideoOptions options = options_;
    if (hardwareRetired_) {
        options.mode = VideoDecodeMode::ForceSoftware;
        options.hardwareFailure = hardwareFailure_;
    }
    if (safeUpload_ || gpu_ == nullptr || !gpu_->caps().conversion) {
        options.gpuConversion = false;
    }
    if (safeUpload_ || gpu_ == nullptr || !gpu_->caps().compressedTextures) {
        options.hapDirect = false;
        options.compressedTextures = false;
    }
    return options;
}

void MediaPlayer::retireConverted(const std::string& reason) {
    if (convertedRetired_) {
        return;
    }
    convertedRetired_ = true;
    logLine("Video clip '" + label_ + "': the converted HAP copy is not used (" + reason + "), the original plays instead");
    redirect::markBad(path_, reason);
}

void MediaPlayer::installDecoder(std::unique_ptr<VideoDecoder> decoder) {
    dropDecoder();
    decoder_ = std::move(decoder);
    if (decoder_) {
        decoder_->setGpuFramesAllowed(flowSettings_.mode == flow::Mode::Off);
    }
    if (uploader_) {
        uploader_->resetStats();
    }
}

bool MediaPlayer::noteShown(bool shown) {
    if (shown && openPending_) {
        openPending_ = false;
        if (memoryProbe_) {
            openMemory_ = openMemoryDelta(openBefore_, memoryProbe_());
        }
    }
    return shown;
}

void MediaPlayer::start(bool urgent) {
    if (state_ != MediaState::Loading) {
        state_ = MediaState::Loading;
        error_.clear();
        openPending_ = false;
        openMemory_ = OpenMemory{};
    }
    if (!video_) {
        const std::string path = path_;
        imageLoad_.start(mediajobs::pictures(), [path](const std::atomic<bool>& cancelled) {
            ImageLoad load;
            load.ok = loadMediaFrames(std::filesystem::path(std::u8string(path.begin(), path.end())), load.frames, load.delays, load.error, &cancelled);
            if (load.ok && !load.frames.empty()) {
                if (load.frames.size() == 1) {
                    load.image = std::move(load.frames.front());
                    load.frames.clear();
                    load.delays.clear();
                } else {
                    load.image = load.frames.front();
                }
            }
            return load;
        }, urgent);
        return;
    }
    if (!uploader_) {
        error_ = "Video playback is not available because the video renderer is missing";
        state_ = MediaState::Failed;
        return;
    }
    std::string path = path_;
    bool converted = false;
    if (!convertedRetired_ && redirect::installed()) {
        const std::string copy = redirect::lookup(path_);
        if (!copy.empty()) {
            path = copy;
            converted = true;
        }
    }
    const VideoOptions options = effectiveOptions();
    const bool posted = videoLoad_.start(mediajobs::videos(), [path, options](const std::atomic<bool>&) {
        VideoLoad load;
        load.decoder = std::make_unique<VideoDecoder>();
        load.ok = load.decoder->open(path, load.error, options);
        return load;
    }, urgent);
    if (!posted) {
        return;
    }
    openPath_ = path;
    convertedActive_ = converted;
    redirectGeneration_ = redirect::generation();
    if (memoryProbe_) {
        openBefore_ = memoryProbe_();
        openPending_ = openBefore_.measured();
    }
}

void MediaPlayer::fail(const std::string& reason, const char* what) {
    error_ = reason;
    state_ = MediaState::Failed;
    logLine(std::string(what) + " clip '" + label_ + "' failed: " + error_);
}

MediaState MediaPlayer::poll(bool urgent) {
    if (state_ == MediaState::Idle) {
        start(urgent);
    }
    if (state_ != MediaState::Loading) {
        return state_;
    }
    touch();
    if (video_) {
        pollVideo();
    } else {
        pollImage();
    }
    if (state_ == MediaState::Loading && !videoLoad_.valid() && !imageLoad_.valid() && !upload_.active()) {
        start(urgent);
    }
    return state_;
}

void MediaPlayer::pollVideo() {
    if (!videoLoad_.ready()) {
        return;
    }
    VideoLoad load = videoLoad_.take();
    if (!load.ok && convertedActive_) {
        mediajobs::closeLater(std::move(load.decoder));
        retireConverted("it cannot be opened: " + load.error);
        return;
    }
    if (!load.ok) {
        mediajobs::closeLater(std::move(load.decoder));
        fail(load.error, "Video");
        return;
    }
    installDecoder(std::move(load.decoder));
    info_ = decoder_->info();
    forgetFrames();
    driver_.reset();
    state_ = MediaState::Ready;
}

void MediaPlayer::pollImage() {
    if (imageLoad_.ready()) {
        ImageLoad load = imageLoad_.take();
        if (!load.ok) {
            fail(load.error, "Image");
            return;
        }
        gifFrames_ = std::move(load.frames);
        gifDelays_ = std::move(load.delays);
        gifTotalMs_ = 0;
        for (const int delay : gifDelays_) {
            gifTotalMs_ += delay;
        }
        gifShown_ = gifFrames_.empty() ? -1 : 0;
        uploadMipmaps_ = gifFrames_.empty();
        std::string problem;
        if (!upload_.begin(std::move(load.image), uploadMipmaps_, GL_CLAMP_TO_EDGE, problem)) {
            std::vector<SceneImage>().swap(gifFrames_);
            fail(problem, "Image");
            return;
        }
    }
    if (!upload_.active() || !upload_.step(UploadBudget::instance())) {
        return;
    }
    destroyTexture();
    width_ = upload_.width();
    height_ = upload_.height();
    mipmaps_ = uploadMipmaps_;
    texture_ = upload_.take();
    hasPicture_ = true;
    state_ = MediaState::Ready;
    lastGpuBytes_ = gpuBytes();
}

bool MediaPlayer::update(double clock) {
    return update(clock, lastBeat_);
}

double MediaPlayer::framePeriod() const {
    return PlaybackDriver::periodOf(info_);
}

double MediaPlayer::position() const {
    return driver_.position();
}

void MediaPlayer::setPlayback(const ClipPlayback& playback) {
    driver_.setPlayback(playback);
}

void MediaPlayer::scrubTo(double position) {
    driver_.scrubTo(position);
}

void MediaPlayer::jumpTo(double clock, double beats, double beat) {
    driver_.jumpTo(clock, beats, beat);
    clock_ = clock;
    lastBeat_ = beat;
}

void MediaPlayer::rebase(double beat) {
    driver_.rebase(beat);
    lastBeat_ = beat;
}

void MediaPlayer::stepFrames(int frames) {
    driver_.stepFrames(frames);
}

bool MediaPlayer::present(double seconds) {
    const std::shared_ptr<const VideoFrame> frame = decoder_->frameAt(seconds);
    flowTexture_ = 0;
    if (flowSettings_.mode != flow::Mode::Off && gpu_ != nullptr && !safeUpload_) {
        if (presentFlow(frame, seconds)) {
            return noteShown(true);
        }
    }
    if (frame && frame->id != lastFrame_) {
        if (uploader_->present(*frame)) {
            lastFrame_ = frame->id;
        } else if (!safeUpload_) {
            logLine("Video clip '" + label_ + "': the GPU upload failed, switching to the safe CPU path");
            safeUpload_ = true;
            uploader_->release();
            dropDecoder();
            driver_.reset();
            state_ = MediaState::Idle;
            forgetFrames();
            return false;
        } else {
            error_ = "The picture could not be uploaded to the graphics card";
            state_ = MediaState::Failed;
            logLine("Video clip '" + label_ + "' stopped: " + error_);
            return false;
        }
    }
    return noteShown(uploader_->hasPicture());
}

bool MediaPlayer::prepare(const ClipPlayback& playback) {
    if (state_ != MediaState::Ready || !video_ || !decoder_ || decoder_->failed() || info_.duration <= 0.0) {
        return false;
    }
    if (!(driver_.playback() == clampedPlayback(playback))) {
        driver_.setPlayback(playback);
        driver_.reset();
    }
    double seconds = 0.0;
    return driver_.prepare(*decoder_, info_, seconds) && present(seconds);
}

bool MediaPlayer::update(double clock, double beat) {
    clock_ = clock;
    lastBeat_ = beat;
    if (state_ != MediaState::Ready) {
        return false;
    }
    if (!video_) {
        if (gifFrames_.size() > 1 && gifTotalMs_ > 0 && texture_ != 0) {
            const double wrapped = std::fmod(std::max(clock, 0.0) * 1000.0, static_cast<double>(gifTotalMs_));
            int at = 0;
            double edge = 0.0;
            for (size_t i = 0; i < gifDelays_.size(); ++i) {
                edge += gifDelays_[i];
                if (wrapped < edge) {
                    at = static_cast<int>(i);
                    break;
                }
            }
            if (at != gifShown_ && at < static_cast<int>(gifFrames_.size())) {
                const SceneImage& frame = gifFrames_[static_cast<size_t>(at)];
                glBindTexture(GL_TEXTURE_2D, texture_);
                glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
                glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, frame.width, frame.height, GL_RGBA, GL_UNSIGNED_BYTE, frame.rgba.data());
                glBindTexture(GL_TEXTURE_2D, 0);
                gifShown_ = at;
            }
        }
        return true;
    }
    if (decoder_->failed()) {
        if (convertedActive_) {
            retireConverted(decoder_->failure());
            uploader_->release();
            dropDecoder();
            driver_.reset();
            state_ = MediaState::Idle;
            forgetFrames();
            return false;
        }
        if (!hardwareRetired_ && decoder_->status().path == DecodePath::Hardware) {
            hardwareRetired_ = true;
            hardwareFailure_ = decoder_->failure();
            logLine("Video clip '" + label_ + "': the hardware decoder stopped (" + hardwareFailure_ + "), switching to the CPU decoder");
            uploader_->release();
            dropDecoder();
            driver_.reset();
            state_ = MediaState::Idle;
            forgetFrames();
            return false;
        }
        error_ = decoder_->failure();
        state_ = MediaState::Failed;
        logLine("Video clip '" + label_ + "' stopped: " + error_);
        return false;
    }
    serviceUpgrade();
    decoder_->setExact(exactFrames_);
    double seconds = clock;
    if (!driver_.drive(*decoder_, info_, clock, beat, seconds)) {
        return false;
    }
    return present(seconds);
}

void MediaPlayer::serviceUpgrade() {
    if (upgradeLoad_.valid()) {
        if (!upgradeLoad_.ready()) {
            return;
        }
        VideoLoad load = upgradeLoad_.take();
        const std::string path = upgradePath_;
        upgradePath_.clear();
        if (!load.ok) {
            mediajobs::closeLater(std::move(load.decoder));
            retireConverted("it cannot be opened: " + load.error);
            return;
        }
        const VideoInfo next = load.decoder->info();
        const double tolerance = std::max(0.1, framePeriod() * 2.0);
        if (next.width != info_.width || next.height != info_.height || std::abs(next.duration - info_.duration) > tolerance) {
            mediajobs::closeLater(std::move(load.decoder));
            retireConverted("its size or length differs from the original");
            return;
        }
        installDecoder(std::move(load.decoder));
        info_ = next;
        forgetFrames();
        openPath_ = path;
        convertedActive_ = true;
        logLine("Video clip '" + label_ + "': switched to the converted HAP copy");
        return;
    }
    if (convertedRetired_ || !redirect::installed() || !uploader_) {
        return;
    }
    const std::uint64_t generation = redirect::generation();
    if (generation == redirectGeneration_) {
        return;
    }
    const std::string converted = redirect::lookup(path_);
    if (converted.empty() || converted == openPath_) {
        redirectGeneration_ = generation;
        return;
    }
    const VideoOptions options = effectiveOptions();
    const bool posted = upgradeLoad_.start(mediajobs::videos(), [converted, options](const std::atomic<bool>&) {
        VideoLoad load;
        load.decoder = std::make_unique<VideoDecoder>();
        load.ok = load.decoder->open(converted, load.error, options);
        return load;
    }, false);
    if (posted) {
        upgradePath_ = converted;
        redirectGeneration_ = generation;
    }
}

void MediaPlayer::touch() {
    lastUse_ = std::chrono::steady_clock::now();
}

double MediaPlayer::idleSeconds() const {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - lastUse_).count();
}

void MediaPlayer::release() {
    dropLoads();
    dropDecoder();
    if (uploader_) {
        uploader_->release();
    }
    destroyTexture();
    std::vector<SceneImage>().swap(gifFrames_);
    gifShown_ = -1;
    state_ = MediaState::Idle;
    forgetFrames();
    driver_.reset();
}

void MediaPlayer::retry() {
    release();
    thumbnailDone = false;
    safeUpload_ = false;
    convertedRetired_ = false;
    error_.clear();
}

VideoMemory MediaPlayer::videoMemory() const {
    return uploader_ ? uploader_->memory() : VideoMemory{};
}

VideoStatus MediaPlayer::status() const {
    VideoStatus status;
    if (decoder_) {
        status = decoder_->status();
    }
    if (uploader_) {
        applyUploadStats(status, uploader_->stats());
    }
    applyOpenMemory(status, openMemory_);
    if (safeUpload_ && status.fallbackReason.empty()) {
        status.fallbackReason = "GPU upload failed, using the CPU path";
    }
    status.convertedCopy = convertedActive_;
    return status;
}

UploadStats MediaPlayer::uploadStats() const {
    return uploader_ ? uploader_->stats() : UploadStats{};
}

UploadRoute MediaPlayer::uploadRoute() const {
    return uploader_ ? uploader_->route() : UploadRoute::None;
}

unsigned long long MediaPlayer::gpuBytes() const {
    if (uploader_) {
        return uploader_->memory().total() + (flow_ ? flow_->gpuBytes() : 0ull);
    }
    if (texture_ == 0) {
        return static_cast<unsigned long long>(upload_.width()) * static_cast<unsigned long long>(upload_.height()) * 4ull;
    }
    const unsigned long long base = static_cast<unsigned long long>(width_) * static_cast<unsigned long long>(height_) * 4ull;
    return mipmaps_ ? base + base / 3ull : base;
}

}
