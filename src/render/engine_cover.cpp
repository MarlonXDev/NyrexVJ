#include "render/engine.hpp"

#include "core/at_exit.hpp"
#include "core/log.hpp"

#include <algorithm>
#include <chrono>
#include <utility>

namespace nvj {

namespace {

constexpr int kWayOut = 0;
constexpr int kWaySender = 1;
constexpr int kWayBus = 10;
constexpr int kWaySlice = 100;
constexpr int kCoverInstance = kLayerCount * 3;
constexpr unsigned long long kCoverIdleFrames = 300;
constexpr unsigned long long kClipCheckFrames = 300;
constexpr double kSlowFrameSeconds = 0.12;
constexpr double kRestShare = 8.0;
constexpr double kLongestRest = 20.0;

bool sameShape(const RenderTarget& a, const RenderTarget& b) {
    return a.fbo && a.width == b.width && a.height == b.height && a.bytesPerPixel == b.bytesPerPixel;
}

void fillTarget(const RenderTarget& target, const std::array<float, 3>& color) {
    target.bind();
    glDisable(GL_BLEND);
    glClearColor(color[0], color[1], color[2], 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
}

double secondsNow() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

float faded(float level, double step, double seconds) {
    return seconds > 0.01 ? std::max(level - static_cast<float>(step / seconds), 0.0f) : 0.0f;
}

}

void Engine::setCover(const CoverSettings& settings) {
    if (settings == cover_.settings) {
        return;
    }
    if (settings.clip != cover_.settings.clip || settings.color != cover_.settings.color) {
        cover_.clipKnown = false;
        cover_.pictureDrawn = false;
    }
    cover_.settings = settings;
}

void Engine::setStillPicture(bool on) {
    if (on && holdingForNewShow()) {
        cover_.newShow = false;
        return;
    }
    if (on == cover_.still) {
        return;
    }
    cover_.still = on;
    cover_.newShow = false;
    cover_.grab = on;
}

void Engine::setEmergencyPicture(bool on) {
    if (on == cover_.emergency) {
        return;
    }
    cover_.emergency = on;
    if (on) {
        cover_.overBlack = blackout;
        if (cover_.emergencyLevel <= 0.0f) {
            cover_.clock = 0.0;
        }
        cover_.emergencyLevel = 1.0f;
    }
}

GLuint Engine::stillTexture() const {
    const auto found = cover_.ways.find(kWayOut);
    return found != cover_.ways.end() && found->second.held ? found->second.frozen.texture : 0;
}

bool Engine::holdForNewShow() {
    if (holdingForNewShow()) {
        return true;
    }
    if (offline_ || !out_.fbo || cover_.still) {
        return false;
    }
    CoverWay& main = cover_.ways[kWayOut];
    const RenderTarget& shown = cover_.emergencyLevel > 0.0f && cover_.behind.fbo ? cover_.behind : out_;
    const auto keep = [this](CoverWay& way, const RenderTarget& picture) {
        way.usedFrame = frameId_;
        way.held = sameShape(way.frozen, picture) || makeTarget(way.frozen, picture.width, picture.height);
        if (way.held) {
            blit(picture, way.frozen);
        }
    };
    keep(main, shown);
    if (!main.held) {
        return false;
    }
    for (size_t k = 0; k < senderTargets_.size(); ++k) {
        if (senderTargets_[k].fbo) {
            keep(cover_.ways[kWaySender + static_cast<int>(k)], senderTargets_[k]);
        }
    }
    cover_.still = true;
    cover_.grab = false;
    cover_.newShow = true;
    cover_.newShowTransition = -1;
    cover_.newShowSeconds = 0.0;
    cover_.stillLevel = 1.0f;
    return true;
}

void Engine::showNewShow(int transition, double seconds) {
    if (!cover_.newShow || !cover_.still) {
        return;
    }
    cover_.newShowTransition = transition;
    cover_.newShowSeconds = std::clamp(seconds, 0.0, 10.0);
    cover_.still = false;
}

void Engine::stepCover(double dt) {
    if (blackout && !cover_.sawBlackout) {
        cover_.overBlack = false;
    }
    cover_.sawBlackout = blackout;
    const double step = std::clamp(dt, 0.0, 1.0);
    if (cover_.emergency || cover_.emergencyLevel > 0.0f) {
        cover_.clock += step;
        cover_.emergencyLevel = cover_.emergency ? 1.0f : faded(cover_.emergencyLevel, step, static_cast<double>(cover_.settings.fade));
    }
    if (!cover_.still && cover_.stillLevel > 0.0f) {
        cover_.stillLevel = faded(cover_.stillLevel, step, cover_.newShow ? cover_.newShowSeconds : static_cast<double>(cover_.settings.stillFade));
        if (cover_.stillLevel <= 0.0f) {
            cover_.newShow = false;
            for (auto& [id, way] : cover_.ways) {
                way.held = false;
            }
        }
    }
}

bool Engine::ensureCoverProgram() {
    if (coverProgram_ != 0) {
        return true;
    }
    static const char* kCoverFragment = R"glsl(#version 330 core
in vec2 vUv;
out vec4 fragColor;
uniform sampler2D uTex;
uniform float uLevel;
uniform float uOpaque;
void main() {
    vec4 c = texture(uTex, vUv);
    fragColor = vec4(c.rgb, max(c.a, uOpaque)) * uLevel;
}
)glsl";
    std::string error;
    coverProgram_ = buildProgram(clipVertexSource(), kCoverFragment, &error);
    if (coverProgram_ == 0) {
        logLine("The still picture and the emergency picture are off, their shader failed: " + error);
        coverProgram_ = 0;
        return false;
    }
    coverTex_ = glGetUniformLocation(coverProgram_, "uTex");
    coverLevel_ = glGetUniformLocation(coverProgram_, "uLevel");
    coverOpaque_ = glGetUniformLocation(coverProgram_, "uOpaque");
    return true;
}

void Engine::drawWithLevel(GLuint texture, const RenderTarget& target, float level, bool opaque, bool add) {
    target.bind();
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, add ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(coverProgram_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glUniform1i(coverTex_, 0);
    glUniform1f(coverLevel_, std::clamp(level, 0.0f, 1.0f));
    glUniform1f(coverOpaque_, opaque ? 1.0f : 0.0f);
    triangle_.draw();
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_BLEND);
}

void Engine::serviceCoverPicture() {
    if (offline_ || !ensureCoverProgram()) {
        return;
    }
    if (!sameShape(cover_.picture, out_)) {
        if (!makeTarget(cover_.picture, out_.width, out_.height)) {
            cover_.picture.destroy();
            return;
        }
        fillTarget(cover_.picture, cover_.settings.color);
        cover_.pictureDrawn = false;
    }
    if (!cover_.clipKnown || frameId_ % kClipCheckFrames == 0) {
        const int clip = lineUpClip(cover_.settings.clip);
        if (!cover_.clipKnown || clip != cover_.clip) {
            fillTarget(cover_.picture, cover_.settings.color);
            cover_.pictureDrawn = false;
            cover_.clip = clip;
        }
        cover_.clipKnown = true;
    }
    if (cover_.clip < 0 || cover_.clip >= static_cast<int>(clipLibrary().size())) {
        cover_.player.reset();
        cover_.pictureDrawn = cover_.settings.clip.empty();
        return;
    }
    const bool shown = cover_.emergency || cover_.emergencyLevel > 0.0f;
    const ClipDef& def = clipLibrary()[static_cast<size_t>(cover_.clip)];
    if (!def.isMedia()) {
        cover_.player.reset();
        if (ensureClip(static_cast<size_t>(cover_.clip)) && (shown || !cover_.pictureDrawn)) {
            drawCoverPicture();
        }
        return;
    }
    if (!cover_.player || cover_.playerPath != def.path) {
        cover_.player = def.isFilePlaceholder() ? nullptr : makeMedia(def);
        cover_.playerPath = def.path;
        cover_.pictureDrawn = false;
    }
    if (!cover_.player || cover_.player->poll() != MediaState::Ready) {
        return;
    }
    static const ClipPlayback plain;
    MediaPlayer& player = *cover_.player;
    if (shown) {
        player.setPlayback(plain);
        player.update(cover_.clock, beat_);
        drawCoverPicture();
    } else if (!cover_.pictureDrawn) {
        const bool ready = player.isVideo() ? player.prepare(plain) : player.update(0.0, beat_);
        if (ready && player.texture() != 0) {
            drawCoverPicture();
        }
    } else if (player.isVideo()) {
        player.prepare(plain);
    }
}

void Engine::drawCoverPicture() {
    RenderTarget& scratch = compB_;
    if (!scratch.fbo) {
        return;
    }
    scratch.bind();
    glDisable(GL_BLEND);
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    if (cover_.player) {
        if (cover_.player->texture() == 0 || cover_.player->width() <= 0 || cover_.player->height() <= 0) {
            return;
        }
        drawMediaQuad(*cover_.player, 1.0f, false, FitMode::Fit);
    } else {
        static const Layer plain;
        sparePlayers_ = true;
        const AtExit back([this]() { sparePlayers_ = false; });
        drawLayerSource(cover_.clip, kCoverInstance, plain, plain.playback[0], 1.0f, cover_.clock, scratch, false, false, FitMode::Fit);
    }
    fillTarget(cover_.picture, cover_.settings.color);
    drawWithLevel(scratch.texture, cover_.picture, 1.0f, false, false);
    cover_.pictureDrawn = true;
}

bool Engine::restUnderCover() {
    const double now = secondsNow();
    const double lasted = cover_.frameAt >= 0.0 ? now - cover_.frameAt : 0.0;
    cover_.frameAt = now;
    const bool emergencyShown = cover_.emergencyLevel >= 1.0f && cover_.picture.fbo && (!blackout || cover_.overBlack);
    const bool hidden = !offline_ && !cover_.grab && !holdingForNewShow() && coverProgram_ != 0 && (emergencyShown || (cover_.still && cover_.stillLevel >= 1.0f));
    if (hidden && cover_.deckDrawn && lasted > kSlowFrameSeconds) {
        cover_.restUntil = now + std::min(lasted * kRestShare, kLongestRest);
    }
    cover_.resting = hidden && now < cover_.restUntil;
    cover_.deckDrawn = !cover_.resting;
    if (cover_.resting) {
        for (const LiveKind kind : {LiveKind::Ndi, LiveKind::Camera, LiveKind::Plugin, LiveKind::Stream}) {
            for (int slot = 0; slot < kLiveInputSlots; ++slot) {
                if (liveInput(kind, slot) != nullptr && clock_ - liveLastUse_[liveIndex(kind, slot)] <= kLiveIdleSeconds) {
                    prepareLiveSlot(kind, slot);
                }
            }
        }
        for (int slot = 0; slot < kSpoutInputSlots; ++slot) {
            if (clock_ - spoutLastUse_[static_cast<size_t>(slot)] <= kLiveIdleSeconds) {
                prepareSpout(slot);
            }
        }
    }
    return cover_.resting;
}

void Engine::coverInPlace(int id, RenderTarget& target) {
    CoverWay& way = cover_.ways[id];
    way.usedFrame = frameId_;
    const bool dark = blackout || holdOutput;
    if (way.held && cover_.stillLevel > 0.0f && !dark) {
        if (id == kWayOut && cover_.newShow && !cover_.still && cover_.newShowTransition >= 0 && cover_.behind.fbo) {
            transitionPass(way.frozen, cover_.behind, 1.0f - cover_.stillLevel, cover_.newShowTransition, true, target);
        } else {
            drawWithLevel(way.frozen.texture, target, cover_.stillLevel, true, false);
        }
    }
    if (cover_.grab && (sameShape(way.frozen, target) || makeTarget(way.frozen, target.width, target.height))) {
        blit(target, way.frozen);
        way.held = true;
    }
    if (cover_.emergencyLevel > 0.0f && cover_.picture.fbo && !holdOutput && (!blackout || cover_.overBlack)) {
        drawWithLevel(cover_.picture.texture, target, cover_.emergencyLevel, true, false);
    }
}

void Engine::coverBeside(int id, const RenderTarget* live) {
    CoverWay& way = cover_.ways[id];
    way.usedFrame = frameId_;
    const RenderTarget& like = live != nullptr ? *live : (way.frozen.fbo ? way.frozen : out_);
    if (!sameShape(way.shown, like) && !makeTarget(way.shown, like.width, like.height)) {
        way.shown.destroy();
        return;
    }
    if (live != nullptr && !blackout && !holdOutput) {
        blit(*live, way.shown);
    } else {
        fillTarget(way.shown, {0.0f, 0.0f, 0.0f});
    }
    coverInPlace(id, way.shown);
}

void Engine::applyCover() {
    const bool active = !offline_ && (cover_.still || cover_.stillLevel > 0.0f || cover_.emergencyLevel > 0.0f);
    if (!active) {
        if (++cover_.idleFrames == kCoverIdleFrames) {
            releaseCoverWays();
        }
        return;
    }
    cover_.idleFrames = 0;
    if (!ensureCoverProgram()) {
        return;
    }
    if (!cover_.resting) {
        if (!sameShape(cover_.behind, out_) && !makeTarget(cover_.behind, out_.width, out_.height)) {
            cover_.behind.destroy();
        }
        if (cover_.behind.fbo) {
            blit(out_, cover_.behind);
        }
    }
    coverInPlace(kWayOut, out_);
    for (size_t k = 0; k < senderTargets_.size(); ++k) {
        const bool recording = k == static_cast<size_t>(routing::SenderKind::Recording);
        if (senderTargets_[k].fbo && (!recording || cover_.settings.inRecording)) {
            coverInPlace(kWaySender + static_cast<int>(k), senderTargets_[k]);
        }
    }
    for (size_t k = 0; k < busCapture_.size() && busCaptureWanted_; ++k) {
        coverBeside(kWayBus + static_cast<int>(k), busCapture_[k].fbo && busCaptureFrame_[k] == frameId_ ? &busCapture_[k] : nullptr);
    }
    for (size_t k = 0; k < sliceSources_.size(); ++k) {
        const int slot = routing::slotOf(sliceSources_[k]);
        const int id = kWaySlice + slot;
        if (sliceSources_[k].kind == routing::SourceKind::Master || slot < 0 || slot >= routing::kSlotCount || (cover_.ways.count(id) != 0 && cover_.ways[id].usedFrame == frameId_)) {
            continue;
        }
        const RouteCapture& capture = routeCaptures_[0][static_cast<size_t>(slot)];
        const RenderTarget& current = capture.target[static_cast<size_t>(capture.current)];
        coverBeside(id, current.fbo && capture.frame[static_cast<size_t>(capture.current)] == frameId_ ? &current : nullptr);
    }
    if (cover_.still) {
        cover_.stillLevel = 1.0f;
    }
    cover_.grab = false;
}

GLuint Engine::coveredTexture(int id) const {
    if (!pictureCovered()) {
        return 0;
    }
    const auto found = cover_.ways.find(id);
    return found != cover_.ways.end() && found->second.shown.fbo && found->second.usedFrame + 1 >= frameId_ ? found->second.shown.texture : 0;
}

GLuint Engine::coveredBus(int which) const {
    return coveredTexture(kWayBus + which);
}

GLuint Engine::coveredSlice(int slot) const {
    return coveredTexture(kWaySlice + slot);
}

void Engine::drawStrip() {
    if (!stripEnabled_ || !stripOnPicture_) {
        return;
    }
    profiler_.mark(PassKind::Other, 0, 0, 0, "strip");
    strip_.draw(out_, stripShape_, triangle_);
    if (pictureCovered() && !cover_.settings.inRecording && cover_.behind.fbo) {
        strip_.draw(cover_.behind, stripShape_, triangle_);
    }
}

void Engine::releaseCoverWays() {
    for (auto& [id, way] : cover_.ways) {
        way.frozen.destroy();
        way.shown.destroy();
    }
    cover_.ways.clear();
    cover_.behind.destroy();
}

void Engine::destroyCover() {
    releaseCoverWays();
    cover_.picture.destroy();
    cover_.player.reset();
    cover_ = Cover{};
    if (coverProgram_ != 0) {
        glDeleteProgram(coverProgram_);
        coverProgram_ = 0;
    }
}

std::uint64_t Engine::coverBytes() const {
    std::uint64_t total = static_cast<std::uint64_t>(cover_.picture.bytes()) + static_cast<std::uint64_t>(cover_.behind.bytes());
    for (const auto& [id, way] : cover_.ways) {
        total += static_cast<std::uint64_t>(way.frozen.bytes()) + static_cast<std::uint64_t>(way.shown.bytes());
    }
    return total + (cover_.player ? static_cast<std::uint64_t>(cover_.player->gpuBytes()) : 0ull);
}

}
