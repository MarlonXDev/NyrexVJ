#pragma once

#include "core/background_value.hpp"
#include "core/output_map.hpp"
#include "render/gl_util.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nvj {

struct SliceLabel {
    std::string text;
    float x = 0.0f;
    float y = 0.0f;
    float room = 0.0f;
    bool operator==(const SliceLabel&) const = default;
};

SliceLabel sliceLabel(const OutputSpec& spec, int slice, const float* view, int width, int height);

class SliceLabels {
public:
    void draw(GLuint framebuffer, int width, int height, const std::vector<SliceLabel>& labels, const FullscreenTriangle& triangle);
    void release();

private:
    struct Cell {
        int row = 0;
        int width = 0;
        int height = 0;
    };

    struct Sheet {
        std::vector<SliceLabel> labels;
        int outputHeight = 0;
        int width = 0;
        int height = 0;
        std::vector<std::uint8_t> ink;
        std::vector<Cell> cells;
    };

    static std::shared_ptr<const Sheet> build(const std::vector<SliceLabel>& labels, int outputHeight);
    bool prepare(int height, const std::vector<SliceLabel>& labels);

    BackgroundValue<std::shared_ptr<const Sheet>> load_;
    std::shared_ptr<const Sheet> sheet_;
    GLuint program_ = 0;
    GLuint texture_ = 0;
    GLint corner_ = -1;
    GLint size_ = -1;
    GLint row_ = -1;
};

}
