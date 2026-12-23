#include "render/engine.hpp"

#include "core/log.hpp"
#include "core/utf.hpp"
#include "render/clip_library.hpp"
#include "render/transition_shader.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

namespace nvj {

namespace {

constexpr const char* kPassHead = R"glsl(#version 330 core
in vec2 vUv;
out vec4 fragColor;
)glsl";

constexpr unsigned long long kScanFrames = 30;
constexpr unsigned long long kKeepFrames = 1800;
constexpr unsigned long long kKeepStillFrames = 600;
constexpr size_t kKeptPrograms = 24;
constexpr size_t kMaxVideoWipes = 8;
constexpr int kPreviewWidth = 320;
constexpr int kPreviewHeight = 180;
constexpr int kStillWidth = 160;
constexpr int kStillHeight = 90;

void bindPicture(GLuint unit, GLuint texture, GLint location) {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, texture);
    glUniform1i(location, static_cast<GLint>(unit));
}

void unbindPictures(GLuint count) {
    for (GLuint unit = count; unit > 0; --unit) {
        glActiveTexture(GL_TEXTURE0 + unit - 1);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
}

}

bool Engine::buildTransitionPrograms(std::string& error) {
    transition_program_.id = buildProgram(clipVertexSource(), std::string(kPassHead) + transitionBody(), &error);
    wipe_.id = buildProgram(clipVertexSource(), std::string(kPassHead) + wipeBody(), &error);
    sampleProgram_ = buildProgram(clipVertexSource(), std::string(kPassHead) + samplePictureBody(), &error);
    if (!transition_program_.id || !wipe_.id || !sampleProgram_) {
        return false;
    }
    transition_program_.a = glGetUniformLocation(transition_program_.id, "uA");
    transition_program_.b = glGetUniformLocation(transition_program_.id, "uB");
    transition_program_.progress = glGetUniformLocation(transition_program_.id, "uP");
    transition_program_.type = glGetUniformLocation(transition_program_.id, "uType");
    transition_program_.aspect = glGetUniformLocation(transition_program_.id, "uAspect");
    transition_program_.time = glGetUniformLocation(transition_program_.id, "uTime");
    transition_program_.opaque = glGetUniformLocation(transition_program_.id, "uOpaque");
    wipe_.a = glGetUniformLocation(wipe_.id, "uA");
    wipe_.b = glGetUniformLocation(wipe_.id, "uB");
    wipe_.video = glGetUniformLocation(wipe_.id, "uVideo");
    wipe_.kind = glGetUniformLocation(wipe_.id, "uKind");
    wipe_.progress = glGetUniformLocation(wipe_.id, "uP");
    wipe_.share = glGetUniformLocation(wipe_.id, "uShare");
    wipe_.edge = glGetUniformLocation(wipe_.id, "uEdge");
    wipe_.invert = glGetUniformLocation(wipe_.id, "uInvert");
    wipe_.blackClear = glGetUniformLocation(wipe_.id, "uBlackClear");
    wipe_.opaque = glGetUniformLocation(wipe_.id, "uOpaque");
    return true;
}

void Engine::destroyTransitionPrograms() {
    for (const GLuint program : {transition_program_.id, wipe_.id, sampleProgram_}) {
        if (program) {
            glDeleteProgram(program);
        }
    }
    transition_program_ = TransitionProgram{};
    wipe_ = WipeProgram{};
    sampleProgram_ = 0;
    for (RenderTarget& picture : samplePictures_) {
        picture.destroy();
    }
    for (auto& [name, still] : transitionStills_) {
        still.picture.destroy();
    }
    transitionStills_.clear();
    for (const std::unique_ptr<VideoWipe>& wipe : videoWipes_) {
        wipe->picture.destroy();
    }
    videoWipes_.clear();
}

void Engine::transitionPass(const RenderTarget& a, const RenderTarget& b, float progress, int type, bool opaque, const RenderTarget& destination) {
    profiler_.mark(PassKind::Transition, 0, 0, 0, "");
    destination.bind();
    glDisable(GL_BLEND);
    glUseProgram(transition_program_.id);
    bindPicture(0, a.texture, transition_program_.a);
    bindPicture(1, b.texture, transition_program_.b);
    glUniform1f(transition_program_.progress, progress);
    glUniform1i(transition_program_.type, type);
    glUniform1f(transition_program_.aspect, static_cast<float>(destination.width) / static_cast<float>(destination.height));
    glUniform1f(transition_program_.time, static_cast<float>(time_));
    glUniform1f(transition_program_.opaque, opaque ? 1.0f : 0.0f);
    triangle_.draw();
    unbindPictures(2);
}

bool Engine::ensureCustomTransition(const std::string& name) {
    const int index = customTransitionIndex(name);
    CustomTransitionProgram& program = customTransitions_[name];
    program.wanted = frameId_;
    if (index < 0) {
        for (const PassProgram& pass : program.passes) {
            glDeleteProgram(pass.id);
        }
        program.passes.clear();
        program.plan.reset();
        program.error = "The transition file is gone";
        program.tried = true;
        return false;
    }
    const TransitionDef& def = transitionLibrary()[static_cast<size_t>(index)];
    if (program.tried && program.version == def.version) {
        return !program.passes.empty() && program.error.empty();
    }
    const bool loaded = loadTransitionPlan(static_cast<size_t>(index));
    if (loaded && !transitionPrepared(name)) {
        return program.tried && !program.passes.empty() && program.error.empty();
    }
    forgetPrepared(ProgramKind::Transition, name);
    for (const PassProgram& pass : program.passes) {
        glDeleteProgram(pass.id);
    }
    program.passes.clear();
    program.plan.reset();
    program.error.clear();
    program.tried = true;
    program.version = def.version;
    if (!loaded || !def.usable()) {
        program.error = def.error.empty() ? "The transition cannot be used" : def.error;
        return false;
    }
    std::string errors;
    std::vector<PassProgram> passes;
    const auto began = std::chrono::steady_clock::now();
    if (!buildPlanPasses(*def.plan, def.shadertoy, def.name, passes, errors)) {
        program.error = errors;
        logLine("Transition '" + def.name + "' did not compile: " + utf::cut(errors, 300));
        return false;
    }
    program.passes = std::move(passes);
    program.plan = def.plan;
    const RenderTarget* first = samplePicture(0);
    const RenderTarget* second = samplePicture(1);
    RenderTarget warm;
    if (first && second && makeTarget(warm, kPreviewWidth, kPreviewHeight)) {
        customTransitionPass(program, *first, *second, 0.5f, resolveShaderValues(*program.plan, unsetShaderValues()), true, warm);
    }
    warm.destroy();
    logLine("Transition '" + def.name + "' compiled in " + std::to_string(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count()) + " ms");
    return true;
}

std::string Engine::customTransitionError(const std::string& name) {
    const int index = customTransitionIndex(name);
    if (index < 0) {
        return "The transition file is gone";
    }
    const TransitionDef& def = transitionLibrary()[static_cast<size_t>(index)];
    if (!def.error.empty()) {
        return def.error;
    }
    if (def.video) {
        const auto loaded = std::find_if(videoWipes_.begin(), videoWipes_.end(), [&name](const std::unique_ptr<VideoWipe>& wipe) { return wipe->name == name && wipe->clip != -1; });
        const int clip = loaded == videoWipes_.end() ? clipIndexByName(def.video->clip) : (*loaded)->clip;
        if (clip < 0) {
            return "Missing media files: " + def.video->clip;
        }
        const auto failed = std::find_if(videoWipes_.begin(), videoWipes_.end(), [&name](const std::unique_ptr<VideoWipe>& wipe) { return wipe->name == name && wipe->player && wipe->player->state() == MediaState::Failed; });
        return failed == videoWipes_.end() ? std::string() : (*failed)->player->error();
    }
    const auto found = customTransitions_.find(name);
    return found != customTransitions_.end() && found->second.tried && found->second.version == def.version ? found->second.error : std::string();
}

void Engine::destroyCustomTransitions() {
    for (auto& entry : customTransitions_) {
        for (const PassProgram& pass : entry.second.passes) {
            glDeleteProgram(pass.id);
        }
    }
    customTransitions_.clear();
    customTransitionState_ = ShaderPassState{};
}

void Engine::customTransitionPass(const CustomTransitionProgram& program, const RenderTarget& a, const RenderTarget& b, float progress, const ShaderValues& values, bool opaque, const RenderTarget& destination) {
    profiler_.mark(PassKind::Transition, 0, 0, 0, "");
    transitionOpaque_ = opaque;
    runShaderPasses(*program.plan, program.passes, customTransitionState_, {0.9f, 0.4f, 0.2f}, {0.2f, 0.5f, 0.9f}, false, 1.0f, time_, static_cast<float>(beat_), comp.bpm, destination, false, values, &a, 0.0f, &b, progress);
    transitionOpaque_ = true;
}

const videotrans::Doc* Engine::videoTransitionDoc(const std::string& name) const {
    const int index = name.empty() ? -1 : customTransitionIndex(name);
    return index >= 0 ? transitionLibrary()[static_cast<size_t>(index)].video.get() : nullptr;
}

bool Engine::transitionReady(const std::string& name) {
    const videotrans::Doc* doc = videoTransitionDoc(name);
    if (!doc) {
        return ensureCustomTransition(name);
    }
    if (!offline_) {
        return primedWipe(name) != nullptr;
    }
    auto idle = std::find_if(videoWipes_.begin(), videoWipes_.end(), [&name](const std::unique_ptr<VideoWipe>& wipe) { return wipe->name == name && !wipe->running; });
    if (idle == videoWipes_.end()) {
        videoWipes_.push_back(std::make_unique<VideoWipe>());
        videoWipes_.back()->name = name;
        idle = videoWipes_.end() - 1;
    }
    VideoWipe& wipe = **idle;
    return offlineAwait([&]() { return primeWipe(wipe, *doc); }, [&]() { return wipe.clip < 0 || (wipe.player && wipe.player->state() == MediaState::Failed); });
}

void Engine::mixPictures(const RenderTarget& a, const RenderTarget& b, const PictureMix& mix, const RenderTarget& destination) {
    if (!mix.name.empty()) {
        if (const videotrans::Doc* doc = videoTransitionDoc(mix.name)) {
            if (videoWipePass(a, b, *doc, mix, destination)) {
                return;
            }
        } else if (ensureCustomTransition(mix.name)) {
            const CustomTransitionProgram& program = customTransitions_[mix.name];
            customTransitionPass(program, a, b, mix.progress, resolveShaderValues(*program.plan, mix.values ? *mix.values : unsetShaderValues()), mix.opaque, destination);
            return;
        }
    }
    transitionPass(a, b, mix.progress, isNamedTransition(mix.type) ? static_cast<int>(TransitionFade) : mix.type, mix.opaque, destination);
}

bool Engine::primeWipe(VideoWipe& wipe, const videotrans::Doc& doc) {
    const std::vector<ClipDef>& library = clipLibrary();
    const bool known = wipe.clip >= 0 && static_cast<size_t>(wipe.clip) < library.size() && library[static_cast<size_t>(wipe.clip)].name == doc.clip;
    if (!known) {
        if (wipe.clip >= -1 || frameId_ % kScanFrames == 0) {
            const int found = clipIndexByName(doc.clip);
            wipe.clip = found >= 0 ? found : -2;
        }
        if (wipe.clip < 0) {
            return false;
        }
    }
    const ClipDef& def = library[static_cast<size_t>(wipe.clip)];
    if (def.kind != ClipKind::VideoFile && def.kind != ClipKind::ImageFile) {
        return false;
    }
    if (!wipe.player || wipe.path != def.path) {
        wipe.player = makeMedia(def);
        wipe.path = def.path;
        if (!wipe.player) {
            return false;
        }
    }
    MediaPlayer& player = *wipe.player;
    player.touch();
    player.setExactFrames(offline_);
    if (player.poll(false) != MediaState::Ready) {
        return false;
    }
    if (wipe.picture.fbo && (wipe.picture.width != out_.width || wipe.picture.height != out_.height)) {
        wipe.picture.destroy();
    }
    if (!wipe.picture.fbo && !makeTarget(wipe.picture, out_.width, out_.height)) {
        return false;
    }
    ClipPlayback playback;
    playback.loop = LoopMode::OnceHold;
    player.setPlayback(playback);
    return player.update(0.0, beat_) && player.ready();
}

Engine::VideoWipe* Engine::primedWipe(const std::string& name) {
    for (const std::unique_ptr<VideoWipe>& wipe : videoWipes_) {
        if (wipe->name == name && !wipe->running && wipe->player && wipe->player->ready() && wipe->picture.fbo) {
            return wipe.get();
        }
    }
    return nullptr;
}

Engine::VideoWipe* Engine::runningWipe(const std::string& name, const videotrans::Doc&, double start) {
    for (const std::unique_ptr<VideoWipe>& wipe : videoWipes_) {
        if (wipe->running && wipe->name == name && std::fabs(wipe->start - start) < 1.0e-6) {
            return wipe.get();
        }
    }
    VideoWipe* wipe = transitionReady(name) ? primedWipe(name) : nullptr;
    if (wipe) {
        wipe->running = true;
        wipe->start = start;
    }
    return wipe;
}

bool Engine::videoWipePass(const RenderTarget& a, const RenderTarget& b, const videotrans::Doc& doc, const PictureMix& mix, const RenderTarget& destination) {
    VideoWipe* wipe = runningWipe(mix.name, doc, mix.start);
    if (!wipe) {
        return false;
    }
    profiler_.mark(PassKind::Transition, 0, 0, 0, "");
    wipe->wanted = frameId_;
    wipe->progress = mix.progress;
    wipe->seconds = mix.seconds;
    if (wipe->drawn != frameId_) {
        ClipPlayback playback;
        playback.loop = LoopMode::OnceHold;
        playback.speed = static_cast<float>(videotrans::playSpeed(doc, wipe->player->videoInfo().duration, mix.seconds));
        wipe->player->touch();
        wipe->picture.bind();
        glDisable(GL_BLEND);
        drawMedia(*wipe->player, 1.0f, false, static_cast<double>(mix.progress) * mix.seconds, &playback, doc.fit);
        wipe->drawn = frameId_;
    }
    destination.bind();
    glDisable(GL_BLEND);
    glUseProgram(wipe_.id);
    bindPicture(0, a.texture, wipe_.a);
    bindPicture(1, b.texture, wipe_.b);
    bindPicture(2, wipe->picture.texture, wipe_.video);
    glUniform1i(wipe_.kind, doc.kind == videotrans::Kind::Stinger ? 0 : (doc.reveal == videotrans::Reveal::Brightness ? 1 : 2));
    glUniform1f(wipe_.progress, mix.progress);
    glUniform1f(wipe_.share, videotrans::shareOfNew(doc, mix.progress));
    glUniform1f(wipe_.edge, doc.edge);
    glUniform1f(wipe_.invert, doc.invert ? 1.0f : 0.0f);
    glUniform1f(wipe_.blackClear, doc.blackIsClear ? 1.0f : 0.0f);
    glUniform1f(wipe_.opaque, mix.opaque ? 1.0f : 0.0f);
    triangle_.draw();
    unbindPictures(3);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, audioTexture_);
    glActiveTexture(GL_TEXTURE0);
    return true;
}

double Engine::transitionOwnSeconds(const std::string& name) const {
    const videotrans::Doc* doc = videoTransitionDoc(name);
    if (!doc || !doc->ownLength) {
        return 0.0;
    }
    for (const std::unique_ptr<VideoWipe>& wipe : videoWipes_) {
        const bool ready = wipe->name == name && wipe->player && wipe->player->state() == MediaState::Ready;
        const double clipSeconds = ready ? wipe->player->videoInfo().duration : 0.0;
        if (clipSeconds > 0.0) {
            return videotrans::lengthOf(*doc, clipSeconds, clipSeconds);
        }
    }
    return 0.0;
}

TransitionSound Engine::transitionSound() const {
    TransitionSound sound;
    const VideoWipe* newest = nullptr;
    for (const std::unique_ptr<VideoWipe>& wipe : videoWipes_) {
        const videotrans::Doc* doc = videoTransitionDoc(wipe->name);
        const bool heard = wipe->running && wipe->start >= 0.0 && doc && doc->sound && wipe->player && wipe->player->isVideo();
        if (heard && (!newest || wipe->start > newest->start)) {
            newest = wipe.get();
        }
    }
    const std::string& name = newest ? newest->name : comp.deckSettings.customTransition;
    const videotrans::Doc* doc = videoTransitionDoc(name);
    if (!doc || !doc->sound) {
        return sound;
    }
    sound.gainDb = doc->soundDb;
    if (!newest) {
        for (const std::unique_ptr<VideoWipe>& wipe : videoWipes_) {
            if (wipe->name == name && wipe->player && wipe->player->isVideo()) {
                sound.path = wipe->path;
            }
        }
        return sound;
    }
    sound.path = newest->path;
    sound.running = true;
    sound.length = newest->player->videoInfo().duration;
    sound.speed = videotrans::playSpeed(*doc, sound.length, newest->seconds);
    sound.position = std::min(static_cast<double>(newest->progress) * newest->seconds * sound.speed, sound.length);
    return sound;
}

std::vector<std::string> Engine::usedTransitions() const {
    std::vector<std::string> names;
    const auto add = [&names](const std::string& name) {
        if (!name.empty() && std::find(names.begin(), names.end(), name) == names.end()) {
            names.push_back(name);
        }
    };
    const auto addLayers = [&add](const std::array<Layer, kLayerCount>& layers) {
        for (const Layer& layer : layers) {
            if (layer.transitionSeconds > 0.0f && isNamedTransition(layer.transitionType)) {
                add(namedTransitionName(layer.transitionType));
            }
            for (const ClipTransport& cell : layer.transport) {
                if (cell.transition >= kNamedTransitionBase) {
                    add(namedTransitionName(cell.transition));
                }
            }
        }
    };
    add(comp.deckSettings.customTransition);
    addLayers(comp.layers);
    for (size_t d = 0; d < comp.decks.size(); ++d) {
        if (comp.deckUsed[d] && static_cast<int>(d) != comp.activeDeck) {
            addLayers(comp.decks[d].layers);
        }
    }
    return names;
}

void Engine::releaseUnusedTransitions() {
    const auto used = [this](const std::string& name) { return std::find(usedTransitions_.begin(), usedTransitions_.end(), name) != usedTransitions_.end(); };
    while (customTransitions_.size() > kKeptPrograms) {
        auto oldest = customTransitions_.end();
        for (auto it = customTransitions_.begin(); it != customTransitions_.end(); ++it) {
            const bool idle = !used(it->first) && it->first != transition_.custom && frameId_ - it->second.wanted > kKeepFrames;
            if (idle && (oldest == customTransitions_.end() || it->second.wanted < oldest->second.wanted)) {
                oldest = it;
            }
        }
        if (oldest == customTransitions_.end()) {
            break;
        }
        for (const PassProgram& pass : oldest->second.passes) {
            glDeleteProgram(pass.id);
        }
        customTransitions_.erase(oldest);
    }
    for (auto it = transitionStills_.begin(); it != transitionStills_.end();) {
        if (frameId_ - it->second.asked > kKeepStillFrames) {
            it->second.picture.destroy();
            it = transitionStills_.erase(it);
        } else {
            ++it;
        }
    }
}

void Engine::serviceVideoWipes() {
    std::vector<std::string> names;
    for (const std::string& name : usedTransitions_) {
        if (videoTransitionDoc(name)) {
            names.push_back(name);
        }
    }
    if (previewWanted_ && videoTransitionDoc(previewCustom_) && std::find(names.begin(), names.end(), previewCustom_) == names.end()) {
        names.push_back(previewCustom_);
    }
    const auto readier = [](const VideoWipe& a, const VideoWipe& b) {
        const bool first = a.player && a.player->ready();
        const bool second = b.player && b.player->ready();
        return first == second ? a.drawn < b.drawn : first;
    };
    std::vector<const VideoWipe*> kept;
    for (const std::string& name : names) {
        const videotrans::Doc& doc = *videoTransitionDoc(name);
        VideoWipe* idle = nullptr;
        for (const std::unique_ptr<VideoWipe>& wipe : videoWipes_) {
            if (wipe->name == name && !wipe->running && (!idle || readier(*wipe, *idle))) {
                idle = wipe.get();
            }
        }
        if (!idle && videoWipes_.size() < kMaxVideoWipes) {
            videoWipes_.push_back(std::make_unique<VideoWipe>());
            idle = videoWipes_.back().get();
            idle->name = name;
        }
        if (idle) {
            primeWipe(*idle, doc);
            kept.push_back(idle);
        }
    }
    std::erase_if(videoWipes_, [&kept](const std::unique_ptr<VideoWipe>& wipe) {
        if (wipe->running || std::find(kept.begin(), kept.end(), wipe.get()) != kept.end()) {
            return false;
        }
        wipe->picture.destroy();
        return true;
    });
}

void Engine::serviceTransitions() {
    if (usedTransitions_.empty() || frameId_ % kScanFrames == 1) {
        usedTransitions_ = usedTransitions();
        releaseUnusedTransitions();
    }
    for (const std::unique_ptr<VideoWipe>& wipe : videoWipes_) {
        wipe->running = wipe->running && wipe->wanted + 1 >= frameId_;
    }
    if (offline_) {
        return;
    }
    if (!transitionPreview_.fbo) {
        transitionPreview_.create(kPreviewWidth, kPreviewHeight);
    }
    serviceVideoWipes();
    if (!asyncPrograms_) {
        return;
    }
    for (const std::string& name : usedTransitions_) {
        const int index = customTransitionIndex(name);
        if (index < 0 || transitionLibrary()[static_cast<size_t>(index)].video) {
            continue;
        }
        const auto found = customTransitions_.find(name);
        if (found == customTransitions_.end() || !found->second.tried || found->second.version != transitionLibrary()[static_cast<size_t>(index)].version) {
            ensureCustomTransition(name);
            return;
        }
    }
}

const RenderTarget* Engine::samplePicture(int which) {
    RenderTarget& picture = samplePictures_[which > 0 ? 1u : 0u];
    if (picture.fbo) {
        return &picture;
    }
    if (!sampleProgram_ || !picture.create(kPreviewWidth, kPreviewHeight)) {
        return nullptr;
    }
    picture.bind();
    glDisable(GL_BLEND);
    glUseProgram(sampleProgram_);
    glUniform1f(glGetUniformLocation(sampleProgram_, "uSecond"), which > 0 ? 1.0f : 0.0f);
    triangle_.draw();
    return &picture;
}

bool Engine::drawTransition(const std::string& name, int builtin, float progress, const ShaderValues& values, const RenderTarget& target, std::string& error) {
    const RenderTarget* first = samplePicture(0);
    const RenderTarget* second = samplePicture(1);
    if (!first || !second) {
        error = "The sample pictures could not be drawn";
        return false;
    }
    if (!name.empty() && !videoTransitionDoc(name) && !ensureCustomTransition(name)) {
        error = customTransitionError(name);
        return false;
    }
    PictureMix mix;
    mix.name = name;
    mix.type = builtin;
    mix.progress = progress;
    mix.values = &values;
    mix.start = -1.0;
    mix.seconds = std::max(transitionOwnSeconds(name), 1.0);
    mixPictures(*first, *second, mix, target);
    return true;
}

void Engine::requestTransitionPreview(const std::string& custom, int builtin, float progress, const ShaderValues& values) {
    if (custom != previewCustom_ || progress < previewProgress_) {
        previewStart_ -= 1.0;
    }
    previewWanted_ = true;
    previewCustom_ = custom;
    previewBuiltin_ = builtin;
    previewProgress_ = std::clamp(progress, 0.0f, 1.0f);
    previewValues_ = values;
}

void Engine::renderTransitionPreview() {
    if (!previewWanted_) {
        return;
    }
    previewWanted_ = false;
    const RenderTarget* first = samplePicture(0);
    const RenderTarget* second = samplePicture(1);
    if (!transition_program_.id || !first || !second || (!transitionPreview_.fbo && !transitionPreview_.create(kPreviewWidth, kPreviewHeight))) {
        return;
    }
    PictureMix mix;
    mix.name = previewCustom_;
    mix.type = previewBuiltin_;
    mix.progress = previewProgress_;
    mix.values = &previewValues_;
    mix.start = previewStart_;
    mix.seconds = std::max(transitionOwnSeconds(previewCustom_), 1.0);
    mixPictures(*first, *second, mix, transitionPreview_);
}

void Engine::requestTransitionStill(const std::string& name) {
    transitionStills_[name].asked = frameId_;
}

GLuint Engine::transitionStillTexture(const std::string& name) const {
    const auto found = transitionStills_.find(name);
    return found != transitionStills_.end() && found->second.drawn ? found->second.picture.texture : 0;
}

void Engine::renderTransitionStill() {
    for (auto& [name, still] : transitionStills_) {
        const int index = customTransitionIndex(name);
        if (index < 0 || still.asked + 1 < frameId_) {
            continue;
        }
        const TransitionDef& def = transitionLibrary()[static_cast<size_t>(index)];
        if (def.video || still.version == def.version) {
            continue;
        }
        const bool ready = ensureCustomTransition(name);
        const CustomTransitionProgram& program = customTransitions_[name];
        if (!ready || program.version != def.version) {
            if (program.tried && program.version == def.version) {
                still.version = def.version;
                still.drawn = false;
            }
            return;
        }
        std::string error;
        if (still.picture.fbo || still.picture.create(kStillWidth, kStillHeight)) {
            still.drawn = drawTransition(name, 0, def.about.still, unsetShaderValues(), still.picture, error);
        }
        still.version = def.version;
        return;
    }
}

std::uint64_t Engine::transitionBytes() const {
    std::uint64_t total = transitionPreview_.bytes() + samplePictures_[0].bytes() + samplePictures_[1].bytes();
    for (const auto& [name, still] : transitionStills_) {
        total += still.picture.bytes();
    }
    for (const std::unique_ptr<VideoWipe>& wipe : videoWipes_) {
        total += wipe->picture.bytes() + (wipe->player ? wipe->player->gpuBytes() : 0ull);
    }
    return total;
}

}
