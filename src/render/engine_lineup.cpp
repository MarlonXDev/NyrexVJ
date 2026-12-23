#include "render/engine.hpp"

#include <algorithm>

namespace nvj {

namespace {

constexpr double kLineUpFadeSeconds = 1.0;
constexpr int kLineUpInstanceBase = 1 << 24;
constexpr int kLineUpInstanceStride = 64;
constexpr unsigned long long kLineUpCheckFrames = 300;
constexpr unsigned long long kLineUpThumbFrames = 30;

bool usableAsLineUpPicture(const ClipDef& def) {
    return !def.isLineUp() && !def.isRoute() && !def.isClipList() && !def.isAudio();
}

}

bool Engine::livePictureArrives(const ClipDef& def) const {
    if (def.kind == ClipKind::SpoutSource) {
        return spoutStatus(def.sceneIndex).hasFrame;
    }
    if (!def.isLive()) {
        return true;
    }
    const LiveKind kind = def.kind == ClipKind::NdiSource ? LiveKind::Ndi : def.kind == ClipKind::StreamSource ? LiveKind::Stream : def.kind == ClipKind::PluginSource ? LiveKind::Plugin : LiveKind::Camera;
    return liveInfo(kind, def.sceneIndex).status.state == LiveState::Live;
}

int Engine::lineUpClip(const std::string& name) const {
    const int clip = name.empty() ? -1 : clipIndexByName(name);
    return clip >= 0 && usableAsLineUpPicture(clipLibrary()[static_cast<size_t>(clip)]) ? clip : -1;
}

void Engine::applyLineUpPicture(LineUpPicture& picture, const LineUpShown& shown, bool soft) {
    if (picture.shown == shown) {
        return;
    }
    for (size_t i = 0; i < picture.clips.size(); ++i) {
        if (picture.shown.clips[i] == shown.clips[i]) {
            continue;
        }
        picture.from[i] = soft ? picture.clips[i] : -1;
        picture.since[i] = soft ? clock_ : -1.0;
        picture.clips[i] = lineUpClip(shown.clips[i]);
    }
    if (picture.shown.waitingSource != shown.waitingSource) {
        picture.waiting = lineUpClip(shown.waitingSource);
    }
    picture.shown = shown;
}

void Engine::setLineUpShown(const LineUpShown& shown, bool soft) {
    applyLineUpPicture(lineUpAir_, shown, soft);
}

void Engine::setPreparedLineUp(const LineUpShown& shown) {
    applyLineUpPicture(lineUpPrepared_, shown, false);
}

void Engine::serviceLineUpPictures() {
    if (offline_) {
        return;
    }
    if (frameId_ % kLineUpCheckFrames == 0) {
        for (LineUpPicture* picture : {&lineUpAir_, &lineUpPrepared_}) {
            for (size_t i = 0; i < picture->clips.size(); ++i) {
                picture->clips[i] = lineUpClip(picture->shown.clips[i]);
            }
            picture->waiting = lineUpClip(picture->shown.waitingSource);
        }
    }
    const std::vector<ClipDef>& library = clipLibrary();
    const auto usable = [this](int clip) { return clip >= 0 && static_cast<size_t>(clip) < clips_.size(); };
    for (size_t i = 0; i < 2; ++i) {
        const int logo = lineUpAir_.clips[i];
        if (usable(logo) && !library[static_cast<size_t>(logo)].isLive()) {
            ensureClip(static_cast<size_t>(logo));
        }
    }
    if (usable(lineUpAir_.waiting)) {
        const ClipDef& def = library[static_cast<size_t>(lineUpAir_.waiting)];
        if (def.isLive()) {
            prepareLive(def);
        } else if (def.kind == ClipKind::SpoutSource) {
            prepareSpout(def.sceneIndex);
        }
    }
    if (frameId_ % kLineUpThumbFrames != 0) {
        return;
    }
    for (size_t i = 0; i < library.size() && i < clipThumbs_.size(); ++i) {
        if (!library[i].isLineUp() || !clipThumbs_[i].fbo || library[i].sceneIndex < 0 || library[i].sceneIndex >= kLineUpPictures) {
            continue;
        }
        const int shown = lineUpAir_.clips[static_cast<size_t>(library[i].sceneIndex)];
        if (usable(shown) && static_cast<size_t>(shown) < clipThumbs_.size() && clipThumbs_[static_cast<size_t>(shown)].fbo) {
            blit(clipThumbs_[static_cast<size_t>(shown)], clipThumbs_[i]);
        } else {
            clipThumbs_[i].bind();
            glDisable(GL_BLEND);
            glClearColor(0.05f, 0.07f, 0.10f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
        }
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Engine::drawLineUpPicture(int which, int instance, const Layer& source, float scale, double clock, const RenderTarget& target, FitMode fit) {
    const auto clear = [](const RenderTarget& into) {
        into.bind();
        glDisable(GL_BLEND);
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glClear(GL_COLOR_BUFFER_BIT);
    };
    clear(target);
    if (lineUpDepth_ > 0 || which < 0 || which >= kLineUpPictures) {
        return;
    }
    const size_t slot = static_cast<size_t>(which);
    const LineUpPicture& picture = *lineUpPass_;
    const int now = picture.clips[slot];
    const int before = picture.from[slot];
    const double share = picture.since[slot] >= 0.0 ? std::clamp((clock_ - picture.since[slot]) / kLineUpFadeSeconds, 0.0, 1.0) : 1.0;
    ++lineUpDepth_;
    const auto draw = [&](int clip, const RenderTarget& into) {
        if (clip < 0 || static_cast<size_t>(clip) >= clips_.size() || !ensureClip(static_cast<size_t>(clip))) {
            return false;
        }
        static const ClipPlayback plain;
        const int nested = kLineUpInstanceBase + std::max(instance, 0) * kLineUpInstanceStride + clip % kLineUpInstanceStride;
        drawLayerSource(clip, nested, source, plain, scale, clock, into, false, false, fit);
        return true;
    };
    RenderTarget* scratch = nullptr;
    if (share < 1.0 && before != now && ensureCoverProgram()) {
        scratch = &clipListTargets_[{3, target.width * 100000 + target.height}];
        noteSpareUse(*scratch);
        if (scratch->fbo && (scratch->width != target.width || scratch->height != target.height)) {
            scratch->destroy();
        }
        if (!scratch->fbo && !scratch->create(target.width, target.height)) {
            scratch = nullptr;
        }
    }
    if (scratch == nullptr) {
        draw(now, target);
    } else {
        for (const auto& [clip, level] : {std::pair<int, float>{before, static_cast<float>(1.0 - share)}, std::pair<int, float>{now, static_cast<float>(share)}}) {
            clear(*scratch);
            if (level > 0.0f && draw(clip, *scratch)) {
                drawWithLevel(scratch->texture, target, level, false, true);
            }
        }
    }
    --lineUpDepth_;
    target.bind();
}

}
