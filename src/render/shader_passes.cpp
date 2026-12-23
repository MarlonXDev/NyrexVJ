#include "render/shader_passes.hpp"

namespace nvj {

ShaderPassState::ShaderPassState() {
    latest.fill(0);
    scale.fill(1.0f);
    used.fill(false);
    mediaClip.fill(-1);
}

size_t ShaderPassState::bytes() const {
    size_t total = 0;
    for (const std::array<RenderTarget, 2>& pair : buffers) {
        total += pair[0].bytes() + pair[1].bytes();
    }
    for (const RenderTarget& target : media) {
        total += target.bytes();
    }
    return total + memory[0].bytes() + memory[1].bytes() + previous.bytes();
}

void ShaderPassState::destroy() {
    for (std::array<RenderTarget, 2>& pair : buffers) {
        pair[0].destroy();
        pair[1].destroy();
    }
    for (RenderTarget& target : media) {
        target.destroy();
    }
    memory[0].destroy();
    memory[1].destroy();
    memoryLatest = 0;
    previous.destroy();
    startsKnown = false;
    started = false;
    latest.fill(0);
    scale.fill(1.0f);
    used.fill(false);
    mediaClip.fill(-1);
    clipIndex = -1;
    width = 0;
    height = 0;
    frame = 0;
    allocated = false;
    restart = false;
    eventsKnown = false;
}

void ShaderPassState::clear() {
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    for (std::array<RenderTarget, 2>& pair : buffers) {
        for (RenderTarget& target : pair) {
            if (target.fbo) {
                target.bind();
                glClear(GL_COLOR_BUFFER_BIT);
            }
        }
    }
    for (RenderTarget& target : media) {
        if (target.fbo) {
            target.bind();
            glClear(GL_COLOR_BUFFER_BIT);
        }
    }
    for (RenderTarget* target : {&memory[0], &memory[1], &previous}) {
        if (target->fbo) {
            target->bind();
            glClear(GL_COLOR_BUFFER_BIT);
        }
    }
    memoryLatest = 0;
    latest.fill(0);
    frame = 0;
    restart = false;
}

bool ShaderPassState::ensureMemory(int slots) {
    if (memory[0].fbo != 0 && memory[1].fbo != 0 && memory[0].width == slots) {
        return true;
    }
    memory[0].destroy();
    memory[1].destroy();
    memoryLatest = 0;
    if (slots <= 0 || !memory[0].createExact(slots, 1) || !memory[1].createExact(slots, 1)) {
        memory[0].destroy();
        memory[1].destroy();
        return false;
    }
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    for (RenderTarget& target : memory) {
        glBindTexture(GL_TEXTURE_2D, target.texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glBindTexture(GL_TEXTURE_2D, 0);
        target.bind();
        glClear(GL_COLOR_BUFFER_BIT);
    }
    return true;
}

bool ShaderPassState::ensurePrevious() {
    if (previous.fbo != 0 && previous.width == width && previous.height == height) {
        return true;
    }
    previous.destroy();
    if (!previous.create(width, height)) {
        previous.destroy();
        return false;
    }
    previous.bind();
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    return true;
}

ShaderValues ShaderPassState::pulseEvents(const ShaderPlan& plan, const ShaderValues& values) {
    ShaderValues pulsed = values;
    for (const ShaderParam& param : plan.params) {
        if (!param.event) {
            continue;
        }
        const size_t slot = static_cast<size_t>(param.slot);
        const bool high = values[slot] >= 0.5f;
        pulsed[slot] = eventsKnown && high && !eventHigh[slot] ? 1.0f : 0.0f;
        eventHigh[slot] = high;
    }
    eventsKnown = true;
    return pulsed;
}

bool ShaderPassState::matches(size_t clip, int w, int h) const {
    return allocated && clipIndex == static_cast<int>(clip) && width == w && height == h;
}

}
