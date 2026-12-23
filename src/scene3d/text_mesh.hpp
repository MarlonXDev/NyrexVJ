#pragma once

#include "core/text_font.hpp"
#include "scene3d/scene_model.hpp"
#include "scene3d/text_style.hpp"

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace nvj {

struct FlatShape {
    std::vector<text::OutlinePoint> points;
    std::vector<uint32_t> triangles;
};

std::vector<text::OutlineContour> cleanContours(const std::vector<text::OutlineContour>& contours);
FlatShape fillContours(const std::vector<text::OutlineContour>& contours);

struct Text3dMesh {
    SceneMesh mesh;
    float width = 0.0f;
    float height = 0.0f;
    int lines = 0;
    size_t letters = 0;
    bool shortened = false;
    bool missing = false;
};

class Text3dBuilder {
public:
    bool open(const Text3dStyle& style, std::string& error);
    bool openFile(const Text3dStyle& style, const std::filesystem::path& font, std::string& error);
    const Text3dStyle& style() const { return style_; }
    bool otherFont() const { return otherFont_; }
    Text3dMesh build(const std::u32string& text, size_t triangleLimit = kText3dMaxTriangles);

private:
    struct Letter {
        std::vector<Vec3> positions;
        std::vector<Vec3> normals;
        std::vector<uint32_t> indices;
        float advance = 0.0f;
        bool present = false;
    };
    const Letter& letterFor(char32_t codepoint);
    Letter extrude(const text::GlyphOutline& outline) const;
    bool outline(const text::FontFace& face, char32_t codepoint, text::GlyphOutline& result) const;

    Text3dStyle style_;
    text::FontFace primary_;
    text::FontFace fallback_;
    bool fallbackTried_ = false;
    bool otherFont_ = false;
    int detail_ = 0;
    float ascent_ = 0.8f;
    float descent_ = -0.2f;
    float lineGap_ = 0.0f;
    std::map<char32_t, Letter> letters_;
};

}
