#pragma once

#include "audio/stereo_tap.hpp"
#include "core/stream_output.hpp"
#include "media/stream_sound.hpp"
#include "media/stream_status.hpp"

#include <glad/gl.h>

#include <array>
#include <string>

namespace nvj {

struct PictureFrom {
    GLuint texture = 0;
    int width = 0;
    int height = 0;
    bool missing = false;
};

struct StreamSoundChoice {
    std::string id;
    std::string label;
    bool systemSound = false;
};

struct StreamTargetEdit {
    std::array<char, streamout::kMaxTargetNameBytes + 1> name{};
    std::array<char, stream::kMaxUrlBytes + 1> url{};
    std::array<char, streamout::kMaxKeyBytes + 1> key{};
    bool typing = false;
    bool showKey = false;
    std::string problem;
};

struct StreamOutUi {
    std::array<StreamTargetEdit, streamout::kMaxTargets> edits;
    std::array<LinkState, streamout::kMaxTargets> lastLink{};
    std::string note;
    bool failed = false;
    ToneSource tone;
    StereoTap tap;
    bool tapped = false;
    StereoPeaks level;
    double quietSeconds = 0.0;
    std::array<double, 4> reopenAt{};
};

}
