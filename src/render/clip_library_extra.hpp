#pragma once

#include "render/clip_library.hpp"

#include <vector>

namespace nvj {

void appendExtraClips(std::vector<ClipDef>& clips);
void appendFootageClips(std::vector<ClipDef>& clips);

}
