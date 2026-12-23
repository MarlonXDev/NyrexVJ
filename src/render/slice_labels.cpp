#include "render/slice_labels.hpp"

#include "core/text_bitmap.hpp"
#include "core/utf.hpp"
#include "render/clip_library.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace nvj {

namespace {

constexpr float kLinesPerOutput = 22.0f;
constexpr float kSmallestText = 13.0f;
constexpr float kLargestText = 72.0f;
constexpr size_t kLongestName = 60;

const char* kLabelFragment = R"glsl(#version 330 core
out vec4 fragColor;
uniform sampler2D uSheet;
uniform vec2 uCorner;
uniform vec2 uSize;
uniform float uRow;
void main() {
    vec2 at = floor(gl_FragCoord.xy - uCorner);
    float ink = texelFetch(uSheet, ivec2(at.x, uRow + uSize.y - 1.0 - at.y), 0).r;
    fragColor = vec4(vec3(ink), 0.75 + 0.25 * ink);
}
)glsl";

float between(const Vec2f& a, const Vec2f& b) {
    return std::hypot(b.x - a.x, b.y - a.y);
}

}

SliceLabel sliceLabel(const OutputSpec& spec, int slice, const float* view, int width, int height) {
    const OutputMapping& map = sliceMapping(spec, slice);
    SliceLabel label;
    label.text = utf::cut(sliceName(spec, slice), kLongestName);
    const auto pixels = [&](const Vec2f& point) { return Vec2f{(view[0] + point.x * view[2]) * static_cast<float>(width), (view[1] + point.y * view[3]) * static_cast<float>(height)}; };
    if (map.spatial.enabled) {
        label.x = static_cast<float>(width) * 0.5f;
        label.y = static_cast<float>(height) * 0.5f;
        label.room = static_cast<float>(width);
        return label;
    }
    float wide = 0.0f;
    float high = 0.0f;
    if (isPolySlice(map)) {
        Vec2f low{1.0e9f, 1.0e9f};
        Vec2f top{-1.0e9f, -1.0e9f};
        for (const Vec2f& point : sliceOutline(map)) {
            const Vec2f at = pixels(point);
            low = {std::min(low.x, at.x), std::min(low.y, at.y)};
            top = {std::max(top.x, at.x), std::max(top.y, at.y)};
        }
        wide = top.x - low.x;
        high = top.y - low.y;
        label.x = (low.x + top.x) * 0.5f;
        label.y = (low.y + top.y) * 0.5f;
    } else {
        const Vec2f corners[] = {pixels(mapPoint(map, 0.0f, 0.0f)), pixels(mapPoint(map, 1.0f, 0.0f)), pixels(mapPoint(map, 1.0f, 1.0f)), pixels(mapPoint(map, 0.0f, 1.0f))};
        const Vec2f middle = pixels(mapPoint(map, 0.5f, 0.5f));
        wide = (between(corners[0], corners[1]) + between(corners[3], corners[2])) * 0.5f;
        high = (between(corners[0], corners[3]) + between(corners[1], corners[2])) * 0.5f;
        label.x = middle.x;
        label.y = middle.y;
    }
    label.text += "\n" + std::to_string(std::lround(wide)) + " x " + std::to_string(std::lround(high));
    label.room = std::max(wide, 1.0f);
    return label;
}

std::shared_ptr<const SliceLabels::Sheet> SliceLabels::build(const std::vector<SliceLabel>& labels, int outputHeight) {
    auto sheet = std::make_shared<Sheet>();
    sheet->labels = labels;
    sheet->outputHeight = outputHeight;
    sheet->cells.resize(labels.size());
    text::FontEntry entry;
    text::FontFace face;
    std::string error;
    if (!(text::resolveFont("Sans Bold", entry) || text::resolveFont(std::string(), entry)) || !text::loadFontFile(entry.path, face, error)) {
        return sheet;
    }
    const float size = std::clamp(static_cast<float>(outputHeight) / kLinesPerOutput, kSmallestText, kLargestText);
    std::vector<text::TextBitmap> pictures(labels.size());
    for (size_t i = 0; i < labels.size(); ++i) {
        text::TextBitmap& picture = pictures[i];
        text::renderTextBitmap(labels[i].text, face, size, picture, error);
        if (static_cast<float>(picture.width) > labels[i].room && size > kSmallestText) {
            text::renderTextBitmap(labels[i].text, face, std::max(size * labels[i].room / static_cast<float>(picture.width), kSmallestText), picture, error);
        }
        sheet->cells[i] = {sheet->height, picture.width, picture.height};
        sheet->width = std::max(sheet->width, picture.width);
        sheet->height += picture.height;
    }
    sheet->ink.assign(static_cast<size_t>(sheet->width) * static_cast<size_t>(sheet->height), 0);
    for (size_t i = 0; i < pictures.size(); ++i) {
        for (int y = 0; y < pictures[i].height; ++y) {
            std::memcpy(&sheet->ink[static_cast<size_t>(sheet->cells[i].row + y) * static_cast<size_t>(sheet->width)], &pictures[i].alpha[static_cast<size_t>(y) * static_cast<size_t>(pictures[i].width)], static_cast<size_t>(pictures[i].width));
        }
    }
    return sheet;
}

bool SliceLabels::prepare(int height, const std::vector<SliceLabel>& labels) {
    if (!sheet_ || sheet_->labels != labels || sheet_->outputHeight != height) {
        const std::shared_ptr<const Sheet> built = load_.known() ? load_.value() : nullptr;
        if (!built || built->labels != labels || built->outputHeight != height) {
            load_.refresh(0.0, 0.0, [labels, height]() { return build(labels, height); });
            return false;
        }
        sheet_ = built;
        if (sheet_->ink.empty()) {
            return false;
        }
        if (!texture_) {
            glGenTextures(1, &texture_);
        }
        glBindTexture(GL_TEXTURE_2D, texture_);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, sheet_->width, sheet_->height, 0, GL_RED, GL_UNSIGNED_BYTE, sheet_->ink.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    if (sheet_->ink.empty()) {
        return false;
    }
    if (!program_) {
        program_ = buildProgram(clipVertexSource(), kLabelFragment);
        corner_ = glGetUniformLocation(program_, "uCorner");
        size_ = glGetUniformLocation(program_, "uSize");
        row_ = glGetUniformLocation(program_, "uRow");
    }
    return program_ != 0;
}

void SliceLabels::draw(GLuint framebuffer, int width, int height, const std::vector<SliceLabel>& labels, const FullscreenTriangle& triangle) {
    if (labels.empty() || !prepare(height, labels)) {
        return;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    glUseProgram(program_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture_);
    glUniform1i(glGetUniformLocation(program_, "uSheet"), 0);
    std::vector<std::array<int, 4>> taken;
    for (size_t i = 0; i < labels.size(); ++i) {
        const Cell& cell = sheet_->cells[i];
        if (cell.width <= 0) {
            continue;
        }
        std::array<int, 4> box{static_cast<int>(std::lround(labels[i].x)) - cell.width / 2, static_cast<int>(std::lround(labels[i].y)) - cell.height / 2, cell.width, cell.height};
        for (const std::array<int, 4>& other : taken) {
            const bool apart = box[0] >= other[0] + other[2] || other[0] >= box[0] + box[2] || box[1] >= other[1] + other[3] || other[1] >= box[1] + box[3];
            if (!apart) {
                box[1] = other[1] + other[3];
            }
        }
        taken.push_back(box);
        const int bottom = height - box[1] - box[3];
        glViewport(box[0], bottom, box[2], box[3]);
        glUniform2f(corner_, static_cast<float>(box[0]), static_cast<float>(bottom));
        glUniform2f(size_, static_cast<float>(box[2]), static_cast<float>(box[3]));
        glUniform1f(row_, static_cast<float>(cell.row));
        triangle.draw();
    }
    glViewport(0, 0, width, height);
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
    glDisable(GL_BLEND);
}

void SliceLabels::release() {
    if (program_) {
        glDeleteProgram(program_);
        program_ = 0;
    }
    if (texture_) {
        glDeleteTextures(1, &texture_);
        texture_ = 0;
    }
    sheet_.reset();
}

}
