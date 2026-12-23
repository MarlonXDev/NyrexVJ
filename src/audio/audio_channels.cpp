#include "audio/audio_channels.hpp"

#include "audio/lanes.hpp"

#include <algorithm>
#include <array>
#include <cstring>

namespace nvj {

namespace {

constexpr float kFoldWeight = 0.7071f;
constexpr float kSubWeight = 0.5f;

template <class Pick>
void eachSide(const float* stereo, size_t frames, float* mono, Pick pick) {
    const auto four = [&pick](const float* from, float* to) {
        const Lanes4 first = Lanes4::load(from);
        const Lanes4 second = Lanes4::load(from + 4);
        pick(evens(first, second), odds(first, second)).store(to);
    };
    size_t f = 0;
    for (; f + 4 <= frames; f += 4) {
        four(stereo + 2 * f, mono + f);
    }
    if (f < frames) {
        std::array<float, 8> last{};
        std::array<float, 4> picked{};
        std::copy(stereo + 2 * f, stereo + 2 * frames, last.begin());
        four(last.data(), picked.data());
        std::copy_n(picked.begin(), frames - f, mono + f);
    }
}

}

const char* audioChannelName(AudioChannel channel) {
    switch (channel) {
    case AudioChannel::Left:
        return "left";
    case AudioChannel::Right:
        return "right";
    default:
        return "mix";
    }
}

AudioChannel audioChannelFromName(const char* name) {
    if (name != nullptr && std::strcmp(name, "left") == 0) {
        return AudioChannel::Left;
    }
    if (name != nullptr && std::strcmp(name, "right") == 0) {
        return AudioChannel::Right;
    }
    return AudioChannel::Mix;
}

void appendChannel(const float* interleaved, size_t frames, int channels, AudioChannel mode, std::vector<float>& out) {
    const size_t count = channels < 1 ? 1 : static_cast<size_t>(channels);
    out.reserve(out.size() + frames);
    for (size_t f = 0; f < frames; ++f) {
        const float* frame = interleaved + f * count;
        if (count == 1) {
            out.push_back(frame[0]);
        } else if (mode == AudioChannel::Left) {
            out.push_back(frame[0]);
        } else if (mode == AudioChannel::Right) {
            out.push_back(frame[1]);
        } else {
            float sum = 0.0f;
            for (size_t c = 0; c < count; ++c) {
                sum += frame[c];
            }
            out.push_back(sum / static_cast<float>(count));
        }
    }
}

void appendStereo(const float* interleaved, size_t frames, int channels, bool speakers, std::vector<float>& stereo) {
    const size_t count = channels < 1 ? 1 : static_cast<size_t>(channels);
    const size_t start = stereo.size();
    stereo.resize(start + frames * 2);
    float* out = stereo.data() + start;
    for (size_t f = 0; f < frames; ++f) {
        const float* frame = interleaved + f * count;
        if (count == 1) {
            out[2 * f] = frame[0];
            out[2 * f + 1] = frame[0];
            continue;
        }
        float left = frame[0];
        float right = frame[1];
        if (count > 2 && speakers) {
            const bool centre = count == 3 || count > 4;
            size_t next = 2;
            if (centre) {
                left += kFoldWeight * frame[next];
                right += kFoldWeight * frame[next];
                ++next;
            }
            if (count > 5) {
                left += kSubWeight * frame[next];
                right += kSubWeight * frame[next];
                ++next;
            }
            for (; next + 1 < count; next += 2) {
                left += kFoldWeight * frame[next];
                right += kFoldWeight * frame[next + 1];
            }
        } else if (count > 2) {
            for (size_t c = 2; c < count; ++c) {
                (c % 2 == 0 ? left : right) += frame[c];
            }
        }
        out[2 * f] = left;
        out[2 * f + 1] = right;
    }
}

void monoToStereo(const float* mono, size_t frames, std::vector<float>& stereo) {
    stereo.resize(frames * 2);
    for (size_t f = 0; f < frames; ++f) {
        stereo[2 * f] = mono[f];
        stereo[2 * f + 1] = mono[f];
    }
}

void stereoToMono(const float* stereo, size_t frames, AudioChannel mode, std::vector<float>& mono) {
    mono.resize(frames);
    switch (mode) {
    case AudioChannel::Left:
        eachSide(stereo, frames, mono.data(), [](Lanes4 left, Lanes4) { return left; });
        break;
    case AudioChannel::Right:
        eachSide(stereo, frames, mono.data(), [](Lanes4, Lanes4 right) { return right; });
        break;
    default:
        eachSide(stereo, frames, mono.data(), [](Lanes4 left, Lanes4 right) { return (left + right) * Lanes4::all(0.5f); });
        break;
    }
}

}
