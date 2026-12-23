#pragma once

#ifdef NYREXVJ_HAVE_FFMPEG

#include "media/ffmpeg_api.hpp"

#include <vector>

namespace nvj {

bool stereoFromFrame(const AVFrame& frame, std::vector<float>& planes, std::vector<float>& stereo);

}

#endif
