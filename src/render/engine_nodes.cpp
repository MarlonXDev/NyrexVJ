#include "render/engine.hpp"

#include "audio/audio_rows.hpp"
#include "core/log.hpp"
#include "core/param_animation.hpp"
#include "core/text_doc.hpp"
#include "render/clip_library.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <unordered_map>
#include <vector>

namespace nvj {

std::chrono::system_clock::time_point Engine::wallNow() const {
    if (!offline_) {
        return std::chrono::system_clock::now();
    }
    const std::chrono::duration<double> rendered(std::max(time_ - offlineStart_, 0.0));
    return offlineWallStart_ + std::chrono::duration_cast<std::chrono::system_clock::duration>(rendered);
}

const WallClock& Engine::frameWallClock() {
    if (wallClockFrame_ != frameId_) {
        wallClockFrame_ = frameId_;
        wallClock_ = wallClockAt(wallNow());
    }
    return wallClock_;
}

void Engine::setClockUniforms(GLint wallClock, GLint date) {
    if (wallClock >= 0) {
        const std::array<float, 4> value = wallClockTime(frameWallClock());
        glUniform4f(wallClock, value[0], value[1], value[2], value[3]);
    }
    if (date >= 0) {
        const std::array<float, 4> value = wallClockDate(frameWallClock());
        glUniform4f(date, value[0], value[1], value[2], value[3]);
    }
}

const Engine::AudioRow& Engine::audioRow(bool wave, int columns) {
    const int wanted = columns > 0 && columns < kSpectrumBins ? columns : kSpectrumBins;
    AudioRow& row = audioRows_[{wave, wanted}];
    if (row.texture != 0 && row.frame == frameId_) {
        return row;
    }
    std::vector<float> texels(static_cast<size_t>(wanted) * 4u, 0.0f);
    for (int c = 0; c < wanted; ++c) {
        const float value = wave ? waveColumn(audio_, c, wanted) : spectrumColumn(audio_, c, wanted);
        std::fill_n(texels.begin() + static_cast<std::ptrdiff_t>(c) * 4, 4, value);
    }
    const bool fresh = row.texture == 0;
    if (fresh) {
        glGenTextures(1, &row.texture);
    }
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, row.texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    if (fresh) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, wanted, 1, 0, GL_RGBA, GL_FLOAT, texels.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        row.columns = wanted;
    } else {
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, wanted, 1, GL_RGBA, GL_FLOAT, texels.data());
    }
    glBindTexture(GL_TEXTURE_2D, audioTexture_);
    glActiveTexture(GL_TEXTURE0);
    row.frame = frameId_;
    return row;
}

void Engine::releaseAudioRows() {
    for (auto& entry : audioRows_) {
        if (entry.second.texture != 0) {
            glDeleteTextures(1, &entry.second.texture);
        }
    }
    audioRows_.clear();
}

std::uint32_t Engine::chainAnimationSeed(const FeedbackTarget* feedback, int slot, size_t param) const {
    const int key = chainSlotKey(feedback, slot);
    const int perSet = kChainsPerSet * kMaxEffectSlots;
    const int mainCount = static_cast<int>(feedback_.size());
    const int place = key < mainCount ? key % perSet : perSet + key - mainCount;
    return animationSeed(static_cast<std::uint32_t>(place / kMaxEffectSlots), static_cast<std::uint32_t>(place % kMaxEffectSlots), static_cast<std::uint32_t>(param));
}

NodeSignalValue Engine::nodeSignal(const NodeSignal& signal) {
    switch (signal.kind) {
    case NodeSignalKind::Macro: {
        const size_t index = static_cast<size_t>(std::max(signal.number - 1, 0));
        return {index < comp.modulators.macros.size() ? comp.modulators.macros[index] : 0.0f, 0.0f, 0.0f, 0.0f};
    }
    case NodeSignalKind::Program: {
        static std::unordered_map<std::string, int> known;
        auto found = known.find(signal.name);
        if (found == known.end()) {
            if (known.size() > 256) {
                known.clear();
            }
            found = known.emplace(signal.name, signal.name.empty() ? static_cast<int>(BandOff) : audioBandFromName(signal.name)).first;
        }
        const float value = found->second > BandOff ? sourceValue(found->second) : 0.0f;
        return {std::isfinite(value) ? value : 0.0f, 0.0f, 0.0f, 0.0f};
    }
    case NodeSignalKind::Clock:
        return wallClockTime(frameWallClock());
    case NodeSignalKind::Date:
        return wallClockDate(frameWallClock());
    default:
        return nodeSignals_ != nullptr ? nodeSignals_->nodeSignal(signal) : NodeSignalValue{};
    }
}

std::uint32_t Engine::clipStartStamp(int owner) const {
    if (owner >= 1 && owner <= kLayerCount) {
        return triggerCounts_[static_cast<size_t>(owner - 1)];
    }
    const std::array<Layer, kLayerCount>& layers = pass_.layers != nullptr ? *pass_.layers : comp.layers;
    std::uint32_t total = 0;
    for (int l = 0; l < kLayerCount; ++l) {
        if (owner <= kLayerCount || layers[static_cast<size_t>(l)].group == owner - kLayerCount) {
            total += triggerCounts_[static_cast<size_t>(l)];
        }
    }
    return total;
}

void Engine::updateNodeImage(const NodePicture& picture, NodePictureState& state) {
    constexpr unsigned long long kCheckFrames = 120;
    if (state.job && state.job->done.load()) {
        const std::shared_ptr<NodeImageJob> job = std::move(state.job);
        state.job.reset();
        if (!job->unchanged) {
            if (state.image != 0) {
                glDeleteTextures(1, &state.image);
                state.image = 0;
            }
            state.stamp = job->stamp;
            if (job->error.empty() && job->image.width > 0) {
                glGenTextures(1, &state.image);
                glBindTexture(GL_TEXTURE_2D, state.image);
                glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, job->image.width, job->image.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, job->image.rgba.data());
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glBindTexture(GL_TEXTURE_2D, 0);
            } else {
                logLine("Image File node: could not read '" + picture.name + "': " + job->error);
            }
        }
        state.checked = frameId_;
    }
    if (picture.name.empty() || state.job) {
        state.ok = state.image != 0;
        return;
    }
    if (state.stamp == 0 || frameId_ - state.checked > kCheckFrames) {
        state.job = nodeImageLoader_.request(picture.name, state.stamp, offline_);
        state.checked = frameId_;
        if (offline_) {
            updateNodeImage(picture, state);
            return;
        }
    }
    state.ok = state.image != 0;
}

void Engine::drawNodeText(const NodePicture& picture, NodePictureState& state, bool wait) {
    std::string error;
    if (!generatorGl_.ensure(error)) {
        state.ok = false;
        return;
    }
    if (!state.text) {
        text::TextDoc doc;
        doc.text = picture.name;
        if (!picture.font.empty()) {
            doc.font = picture.font;
        }
        doc.size = picture.size;
        doc.hAlign = picture.align == 0 ? text::HAlign::Left : (picture.align == 2 ? text::HAlign::Right : text::HAlign::Center);
        doc.posX = 0.0f;
        const bool white = picture.colour[0] >= 0.999f && picture.colour[1] >= 0.999f && picture.colour[2] >= 0.999f;
        doc.color = white ? text::ColorMode::White : text::ColorMode::Layer;
        text::clampDoc(doc);
        state.text = std::make_unique<TextPlayer>("nodetext", std::string());
        state.text->setDocument(doc);
    }
    state.text->setExact(wait || offline_);
    state.text->touch();
    const auto baked = [&]() { return state.text->poll(airPicture().height) == GeneratorState::Ready; };
    const bool ready = offline_ ? offlineAwait(baked, [&]() { return state.text->state() == GeneratorState::Failed; }) : baked();
    state.target.bind();
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    if (!ready) {
        state.ok = false;
        return;
    }
    Layer colours;
    colours.colorA = picture.colour;
    colours.colorB = picture.colour;
    colours.rainbow = false;
    GeneratorFrame frame = generatorFrame(colours, 1.0f, time_, state.target.width, state.target.height);
    state.ok = state.text->draw(generatorGl_, frame, 0);
}

void Engine::drawNodeVideo(const NodePicture& picture, NodePictureState& state) {
    constexpr unsigned long long kLookupFrames = 60;
    const auto known = [&]() { return state.clip >= 0 && static_cast<size_t>(state.clip) < clipLibrary().size() && clipLibrary()[static_cast<size_t>(state.clip)].name == picture.name; };
    if (!known() && (state.clipChecked == 0 || frameId_ - state.clipChecked > kLookupFrames)) {
        state.clip = clipIndexByName(picture.name);
        state.clipChecked = frameId_;
    }
    state.ok = false;
    if (!known()) {
        state.target.bind();
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        return;
    }
    MediaPlayer* player = mediaPlayer(state.clip);
    if (player == nullptr || !ensureClip(static_cast<size_t>(state.clip))) {
        return;
    }
    playShared(state.clip, *player, time_);
    state.target.bind();
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    if (player->texture() != 0 && player->width() > 0 && player->height() > 0) {
        drawMediaQuad(*player, 1.0f, false, FitMode::Fill);
        state.ok = true;
    }
}

void Engine::prepareNodePicture(const NodePicture& picture, NodePictureState& state, bool thumbnail) {
    if (picture.kind == NodePictureKind::File) {
        updateNodeImage(picture, state);
        return;
    }
    const int width = std::max(airPicture().width, 1);
    const int height = std::max(airPicture().height, 1);
    if ((state.target.fbo == 0 || state.target.width != width || state.target.height != height) && !makeTarget(state.target, width, height)) {
        state.ok = false;
        return;
    }
    glDisable(GL_BLEND);
    if (picture.kind == NodePictureKind::Text) {
        drawNodeText(picture, state, thumbnail);
        return;
    }
    if (picture.kind == NodePictureKind::Video) {
        drawNodeVideo(picture, state);
        return;
    }
    const int slot = std::clamp(picture.number - 1, 0, 3);
    if (offline_) {
        ++offlineSkippedLive_;
        state.ok = false;
    } else if (picture.kind == NodePictureKind::Spout) {
        prepareSpout(slot);
        state.target.bind();
        state.ok = drawSpout(slot, 1.0f, FitMode::Fill);
    } else {
        const bool camera = picture.kind == NodePictureKind::Camera;
        prepareLiveSlot(camera ? LiveKind::Camera : LiveKind::Ndi, slot);
        ClipDef def;
        def.kind = camera ? ClipKind::CameraSource : ClipKind::NdiSource;
        def.sceneIndex = slot;
        state.target.bind();
        state.ok = drawLive(def, 1.0f, FitMode::Fill);
    }
    if (!state.ok) {
        state.target.bind();
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glClear(GL_COLOR_BUFFER_BIT);
    }
}

void Engine::prepareNodeInputs(const NodeInputs& inputs, bool thumbnail) {
    for (const NodePicture& picture : inputs.pictures) {
        const std::string key = picture.key();
        auto found = nodePictures_.find(key);
        if (found == nodePictures_.end()) {
            if (nodePictures_.size() >= kMaxOpenNodePictures) {
                releaseNodePictures(false);
            }
            if (nodePictures_.size() >= kMaxOpenNodePictures) {
                continue;
            }
            found = nodePictures_.try_emplace(key).first;
        }
        NodePictureState& state = found->second;
        state.used = frameId_;
        const bool still = picture.kind == NodePictureKind::Text || picture.kind == NodePictureKind::File;
        if (state.drawn == frameId_ || (thumbnail && !still)) {
            continue;
        }
        state.drawn = frameId_;
        prepareNodePicture(picture, state, thumbnail);
    }
}

bool Engine::nodeInputsLoaded(const NodeInputs& inputs) {
    prepareNodeInputs(inputs);
    return std::none_of(inputs.pictures.begin(), inputs.pictures.end(), [this](const NodePicture& picture) {
        const auto found = nodePictures_.find(picture.key());
        return found != nodePictures_.end() && !found->second.ok && found->second.loading();
    });
}

void Engine::releaseNodePictures(bool all) {
    constexpr size_t kDrawnBudget = 256u * 1024u * 1024u;
    size_t drawn = 0;
    for (const auto& entry : nodePictures_) {
        drawn += entry.second.target.bytes();
    }
    const bool heavy = nodePictures_.size() > kManyNodePictures && drawn > kDrawnBudget;
    for (auto it = nodePictures_.begin(); it != nodePictures_.end();) {
        const unsigned long long usual = heavy && it->second.target.fbo != 0 ? kNodePictureShortIdle : kNodePictureIdleFrames;
        const unsigned long long idle = nodePictures_.size() >= kMaxOpenNodePictures ? 2 : usual;
        if (all || (frameId_ > it->second.used && frameId_ - it->second.used > idle)) {
            it->second.release();
            it = nodePictures_.erase(it);
        } else {
            ++it;
        }
    }
    if (all) {
        nodeImageLoader_.stop();
    }
}

void Engine::bindNodeInputs(const NodeLocations& at, const NodeInputs& inputs, const ShaderPassState* memory, float aspect, bool person) {
    if (!at.any) {
        return;
    }
    if (at.signals >= 0 && !inputs.signals.empty()) {
        std::array<float, kMaxNodeSignals * 4> values{};
        const size_t count = std::min(inputs.signals.size(), kMaxNodeSignals);
        for (size_t i = 0; i < count; ++i) {
            const NodeSignalValue value = nodeSignal(inputs.signals[i]);
            std::copy(value.begin(), value.end(), values.begin() + static_cast<std::ptrdiff_t>(i * 4));
        }
        glUniform4fv(at.signals, static_cast<GLsizei>(count), values.data());
    }
    if (at.macros >= 0) {
        std::copy(comp.modulators.macros.begin(), comp.modulators.macros.end(), nodeInputs_.begin());
        glUniform1fv(at.macros, kNodeInputCount, nodeInputs_.data());
    }
    if (at.flux >= 0) {
        glUniform1f(at.flux, flux_);
    }
    const auto bind = [](GLenum target, GLuint unit, GLuint texture, GLint location) {
        glActiveTexture(GL_TEXTURE0 + unit);
        glBindTexture(target, texture);
        glUniform1i(location, static_cast<GLint>(unit));
    };
    for (size_t i = 0; i < kMaxNodePictures; ++i) {
        if (at.picture[i] < 0 && at.pictureOn[i] < 0) {
            continue;
        }
        const auto found = i < inputs.pictures.size() ? nodePictures_.find(inputs.pictures[i].key()) : nodePictures_.end();
        const bool ok = found != nodePictures_.end() && found->second.ok && found->second.texture() != 0;
        bind(GL_TEXTURE_2D, kNodePictureUnit + static_cast<GLuint>(i), ok ? found->second.texture() : blackTexture_, at.picture[i]);
        glUniform1f(at.pictureOn[i], ok ? 1.0f : 0.0f);
    }
    for (size_t i = 0; i < kMaxNodeLuts; ++i) {
        if (at.lut[i] < 0 && at.lutOn[i] < 0) {
            continue;
        }
        const NodeLut lut = i < inputs.luts.size() ? nodeLut(inputs.luts[i]) : NodeLut{};
        bind(GL_TEXTURE_3D, kNodeLutUnit + static_cast<GLuint>(i), lut.texture, at.lut[i]);
        glUniform1f(at.lutOn[i], lut.texture != 0 ? 1.0f : 0.0f);
        glUniform3f(at.lutScale[i], lut.scale[0], lut.scale[1], lut.scale[2]);
        glUniform3f(at.lutOffset[i], lut.offset[0], lut.offset[1], lut.offset[2]);
    }
    if (at.depth >= 0 || at.depthOn >= 0) {
        const GLuint depth = nodeDepthTexture();
        bind(GL_TEXTURE_2D, kNodeDepthUnit, depth != 0 ? depth : blackTexture_, at.depth);
        glUniform1f(at.depthOn, depth != 0 ? 1.0f : 0.0f);
    }
    if (memory != nullptr) {
        if (at.memory >= 0) {
            const GLuint texture = memory->memory[static_cast<size_t>(memory->memoryLatest)].texture;
            bind(GL_TEXTURE_2D, kNodeMemoryUnit, texture != 0 ? texture : blackTexture_, at.memory);
        }
        if (at.start >= 0) {
            glUniform1f(at.start, memory->started ? 1.0f : 0.0f);
        }
        if (at.previous >= 0) {
            bind(GL_TEXTURE_2D, kNodePreviousUnit, memory->previous.texture != 0 ? memory->previous.texture : blackTexture_, at.previous);
        }
    }
    if (person && (at.person >= 0 || at.personOn >= 0)) {
        const bool ready = person_ && person_->maskReady();
        glUniform1f(at.personOn, ready ? 1.0f : 0.0f);
        bind(GL_TEXTURE_2D, kNodePersonUnit, ready ? person_->texture() : blackTexture_, at.person);
        const float shown = ready ? std::max(person_->sourceAspect(), 0.01f) : 1.0f;
        const float wanted = std::max(aspect, 0.01f);
        glUniform2f(at.personFit, std::max(wanted / shown, 1.0f), std::max(shown / wanted, 1.0f));
    }
    glActiveTexture(GL_TEXTURE0);
}

void Engine::unbindNodeInputs(const NodeLocations& at) {
    if (!at.textures) {
        return;
    }
    for (GLuint unit = kNodePictureUnit; unit < kNodeUnitEnd; ++unit) {
        glActiveTexture(GL_TEXTURE0 + unit);
        glBindTexture(unit == kNodeLutUnit || unit == kNodeLutUnit + 1 ? GL_TEXTURE_3D : GL_TEXTURE_2D, 0);
    }
    glActiveTexture(GL_TEXTURE0);
}

}
