#pragma once

#include "render/shader_source.hpp"

#include <string>
#include <vector>

namespace nvj {

constexpr size_t kMaxGlTransitionTags = 12;

struct GlTransitionResult {
    bool ok = false;
    std::string error;
    std::string text;
    ShaderInfo info;
};

bool looksLikeGlTransition(const std::string& text);
ShaderInfo readGlTransitionInfo(const std::string& text);
GlTransitionResult translateGlTransition(const std::string& text);
std::string spacedName(const std::string& identifier);

}
