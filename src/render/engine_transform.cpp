#include "render/engine.hpp"

#include "core/transform_control.hpp"
#include "render/effect_library.hpp"

#include <algorithm>
#include <utility>

namespace nvj {

void Engine::placeEffect(const EffectSlot& slot, const FeedbackTarget* feedback, int index, const std::array<float, kParamCount>& still, const std::array<float, kParamCount>& values, float amount, RenderTarget*& in, RenderTarget*& out) {
    const int kind = transformEffectKind(slot);
    const int blend = std::clamp(slot.blend, 0, BlendModeCount - 1);
    const Transform wanted = movedTransform(slot.transform, kind, still, values);
    const RenderTarget* before = in;
    if (kind == kSliceTransformEffect) {
        applySliceTransform(slot, wanted, in, out);
    } else if (kind == kSmoothTransformEffect) {
        applyTransform(smoothedTransform(feedback, index, wanted, values[0]), in, out);
    } else {
        applyTransform(wanted, in, out);
    }
    const bool placed = in != before;
    if (blend != BlendNormal || (placed && amount < 0.999f)) {
        mixPlaced(placed ? *out : *in, amount, blend, in, out);
    }
}

void Engine::mixPlaced(const RenderTarget& original, float amount, int blend, RenderTarget*& in, RenderTarget*& out) {
    if (!rack_.id) {
        return;
    }
    RenderTarget& saved = rackTargets_[{rackDepth_, in->bytesPerPixel > 4 ? -in->width : in->width}];
    if (saved.fbo && (saved.width != in->width || saved.height != in->height)) {
        saved.destroy();
    }
    if (!saved.fbo && !(in->bytesPerPixel > 4 ? saved.createFloat(in->width, in->height) : saved.create(in->width, in->height))) {
        return;
    }
    noteSpareUse(saved);
    blit(original, saved);
    out->bind();
    glDisable(GL_BLEND);
    glUseProgram(rack_.id);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, in->texture);
    glUniform1i(rack_.tex, 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, saved.texture);
    glUniform1i(rack_.back, 1);
    glUniform1f(rack_.opacity, amount);
    glUniform1i(rack_.mode, blend);
    glUniform1f(glGetUniformLocation(rack_.id, "uTopAlpha"), blend == BlendNormal ? 0.0f : 1.0f);
    triangle_.draw();
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    std::swap(in, out);
}

}
