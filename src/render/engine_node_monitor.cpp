#include "render/engine.hpp"

#include "core/log.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace nvj {

namespace {

const char* kMonitorView = R"glsl(#version 330 core
in vec2 vUv;
out vec4 fragColor;
uniform sampler2D uTex;
uniform float uOpaque;
void main() {
    vec4 c = texture(uTex, vUv);
    if (any(isnan(c)) || any(isinf(c))) {
        c = vec4(1.0, 0.0, 1.0, 1.0);
    }
    vec2 cell = floor(gl_FragCoord.xy / 12.0);
    vec3 back = vec3(mod(cell.x + cell.y, 2.0) < 0.5 ? 0.10 : 0.16);
    float alpha = uOpaque > 0.5 ? 1.0 : clamp(c.a, 0.0, 1.0);
    fragColor = vec4(mix(back, clamp(c.rgb, 0.0, 1.0), alpha), 1.0);
}
)glsl";

void clearBlack(const RenderTarget& target) {
    target.bind();
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
}

}

void NodeProbe::start(const RenderTarget& target, int x, int y, unsigned long long hash) {
    Slot& slot = slots_[next_];
    if (slot.fence != nullptr || target.fbo == 0) {
        return;
    }
    if (slot.buffer == 0) {
        glGenBuffers(1, &slot.buffer);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, slot.buffer);
        glBufferData(GL_PIXEL_PACK_BUFFER, 4 * sizeof(float), nullptr, GL_STREAM_READ);
    } else {
        glBindBuffer(GL_PIXEL_PACK_BUFFER, slot.buffer);
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, target.fbo);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(std::clamp(x, 0, target.width - 1), std::clamp(y, 0, target.height - 1), 1, 1, GL_RGBA, GL_FLOAT, nullptr);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    slot.fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    slot.hash = hash;
    next_ = (next_ + 1) % slots_.size();
}

bool NodeProbe::collect(std::array<float, 4>& value, unsigned long long& hash) {
    bool found = false;
    for (size_t round = 0; round < slots_.size(); ++round) {
        Slot& slot = slots_[oldest_];
        if (slot.fence == nullptr) {
            break;
        }
        const GLenum state = glClientWaitSync(slot.fence, 0, 0);
        if (state != GL_ALREADY_SIGNALED && state != GL_CONDITION_SATISFIED && state != GL_WAIT_FAILED) {
            break;
        }
        glDeleteSync(slot.fence);
        slot.fence = nullptr;
        if (state != GL_WAIT_FAILED) {
            glBindBuffer(GL_PIXEL_PACK_BUFFER, slot.buffer);
            const void* mapped = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, 4 * sizeof(float), GL_MAP_READ_BIT);
            if (mapped != nullptr) {
                std::memcpy(value.data(), mapped, 4 * sizeof(float));
                glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
                hash = slot.hash;
                found = true;
            }
            glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        }
        oldest_ = (oldest_ + 1) % slots_.size();
    }
    return found;
}

void NodeProbe::release() {
    for (Slot& slot : slots_) {
        if (slot.fence != nullptr) {
            glDeleteSync(slot.fence);
        }
        if (slot.buffer != 0) {
            glDeleteBuffers(1, &slot.buffer);
        }
        slot = Slot{};
    }
    next_ = 0;
    oldest_ = 0;
}

void Engine::requestNodeMonitor(const NodeMonitorRequest& request) {
    nodeMonitorRequest_ = request;
    nodeMonitorRequest_.frame = frameId_;
}

void Engine::releaseNodeMonitor() {
    NodeMonitorState& monitor = nodeMonitor_;
    for (RenderTarget* target : {&monitor.first, &monitor.second, &monitor.raw, &monitor.view, &monitor.source}) {
        target->destroy();
    }
    monitor.probe.release();
    if (monitor.program != 0) {
        glDeleteProgram(monitor.program);
    }
    monitor = NodeMonitorState{};
    const auto state = shaderStates_.find(kNodeMonitorKey);
    if (state != shaderStates_.end()) {
        state->second.destroy();
        shaderStates_.erase(state);
    }
}

void Engine::captureNodeMonitorSource(int layer, const RenderTarget& picture) {
    NodeMonitorState& monitor = nodeMonitor_;
    if (layer != nodeMonitorRequest_.layer || nodeMonitorRequest_.frame == ~0ull || frameId_ - nodeMonitorRequest_.frame > 2 || picture.fbo == 0) {
        return;
    }
    if (monitor.source.fbo == 0 && !monitor.source.create(kNodeMonitorWidth, kNodeMonitorHeight)) {
        return;
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, picture.fbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, monitor.source.fbo);
    glBlitFramebuffer(0, 0, picture.width, picture.height, 0, 0, monitor.source.width, monitor.source.height, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    monitor.sourceLayer = layer;
    monitor.sourceFrame = frameId_;
}

void Engine::renderNodeMonitor() {
    NodeMonitorState& monitor = nodeMonitor_;
    const NodeMonitorRequest& request = nodeMonitorRequest_;
    if (request.frame == ~0ull || frameId_ - request.frame > 2) {
        if (monitor.raw.fbo != 0 && (request.frame == ~0ull || frameId_ - request.frame > kNodeMonitorIdleFrames)) {
            releaseNodeMonitor();
        }
        return;
    }
    unsigned long long hash = 0;
    std::array<float, 4> value{};
    if (monitor.probe.collect(value, hash)) {
        monitor.sample = value;
        monitor.sampleHash = hash;
        monitor.sampled = true;
    }
    const size_t index = static_cast<size_t>(std::max(request.effect, 0));
    monitor.error.clear();
    if (request.effect < 0 || index >= effects_.size() || !effectLibrary()[index].plan) {
        monitor.ready = false;
        return;
    }
    if (!ensureEffect(index) || effects_[index].stale) {
        monitor.waiting = effects_[index].stale || !effects_[index].tried;
        monitor.error = effects_[index].error;
        monitor.ready = monitor.ready && monitor.waiting;
        return;
    }
    monitor.waiting = false;
    EffectProgram& effect = effects_[index];
    if (!effect.plan) {
        monitor.ready = false;
        return;
    }
    const bool targets = (monitor.raw.fbo != 0 || monitor.raw.createExact(kNodeMonitorWidth, kNodeMonitorHeight)) && (monitor.view.fbo != 0 || monitor.view.create(kNodeMonitorWidth, kNodeMonitorHeight)) && (monitor.first.fbo != 0 || monitor.first.create(kNodeMonitorWidth, kNodeMonitorHeight));
    if (!targets) {
        monitor.error = "There is not enough video memory for the monitor";
        monitor.ready = false;
        return;
    }
    if (!monitor.programTried) {
        monitor.programTried = true;
        std::string error;
        monitor.program = buildProgram(clipVertexSource(), kMonitorView, &error);
        if (monitor.program == 0) {
            logLine("Node monitor: " + error);
        } else {
            monitor.programTex = glGetUniformLocation(monitor.program, "uTex");
            monitor.programOpaque = glGetUniformLocation(monitor.program, "uOpaque");
        }
    }
    const ShaderPlan& plan = *effect.plan;
    const bool pair = request.mode == GraphMode::Transition || request.mode == GraphMode::Mixer;
    const auto drawClipNamed = [this](const char* name, RenderTarget& target) {
        const int clip = clipIndexByName(name);
        if (clip < 0 || !ensureClip(static_cast<size_t>(clip))) {
            clearBlack(target);
            return;
        }
        const Layer defaults;
        drawLayerSource(clip, kLayerCount * 2 + 2, defaults, ClipPlayback{}, 1.0f, time_, target);
    };
    const bool captured = request.layer >= 0 && monitor.source.fbo != 0 && monitor.sourceLayer == request.layer && frameId_ - monitor.sourceFrame < 30;
    const RenderTarget* own = &monitor.source;
    if (!captured && (request.mode != GraphMode::Source)) {
        drawClipNamed("Plasma", monitor.first);
        own = &monitor.first;
    } else if (!captured) {
        clearBlack(monitor.first);
        own = &monitor.first;
    }
    const RenderTarget* from = own;
    const RenderTarget* to = own;
    if (pair) {
        if (monitor.second.fbo == 0 && !monitor.second.create(kNodeMonitorWidth, kNodeMonitorHeight)) {
            monitor.ready = false;
            return;
        }
        drawClipNamed("Tunnel", monitor.second);
        from = request.mode == GraphMode::Mixer ? &monitor.second : own;
        to = request.mode == GraphMode::Mixer ? own : &monitor.second;
    }
    ShaderPassState& state = shaderStates_[kNodeMonitorKey];
    const size_t owner = static_cast<size_t>(kEffectStateBase) + index;
    if (!state.matches(owner, monitor.raw.width, monitor.raw.height)) {
        std::string error;
        std::string note;
        if (!allocateShaderState(state, owner, plan, monitor.raw.width, monitor.raw.height, error, note)) {
            monitor.error = error;
            monitor.ready = false;
            state.destroy();
            return;
        }
    }
    ShaderValues values = resolveShaderValues(plan, unsetShaderValues());
    const std::vector<int> controls = shaderFilterParams(plan);
    for (size_t k = 0; k < controls.size() && k < request.controls.size(); ++k) {
        const ShaderParam& param = plan.params[static_cast<size_t>(controls[k])];
        values[static_cast<size_t>(param.slot)] = shaderParamFromControl(param, request.controls[k]);
    }
    if (plan.node.depth) {
        captureNodeDepth(*own);
    }
    const std::uint32_t starts = clipStartStamp(request.layer >= 0 ? request.layer + 1 : 0);
    state.started = state.startsKnown && state.starts != starts;
    state.starts = starts;
    state.startsKnown = true;
    const std::array<float, 3> white{1.0f, 1.0f, 1.0f};
    runShaderPasses(plan, effect.passes, state, white, white, false, 1.0f, time_, static_cast<float>(beat_), comp.bpm, monitor.raw, false, values, from, 1.0f, to, request.progress);
    state.lastDrawn = frameId_;
    state.lastClock = time_;
    monitor.probe.start(monitor.raw, static_cast<int>(request.probeX * static_cast<float>(monitor.raw.width)), static_cast<int>(request.probeY * static_cast<float>(monitor.raw.height)), request.hash);
    if (monitor.program != 0) {
        monitor.view.bind();
        glDisable(GL_BLEND);
        glUseProgram(monitor.program);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, monitor.raw.texture);
        glUniform1i(monitor.programTex, 0);
        glUniform1f(monitor.programOpaque, request.type == PortType::Vec4 ? 0.0f : 1.0f);
        triangle_.draw();
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    monitor.shownHash = request.hash;
    monitor.ready = monitor.program != 0;
}

}
