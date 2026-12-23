#pragma once

#include "app/clip_sound_heads.hpp"
#include "audio/audio_analyzer.hpp"
#include "audio/clip_audio_driver.hpp"
#include "audio/offline_audio.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nvj {

WavData wavAtRate(const WavData& source, int rate);

class OfflineSound {
public:
    static constexpr int kRate = kClipAudioRate;

    void begin(int fps, double startSeconds, const WavData* backing);
    void render(Engine& engine, int64_t frame);

    const std::vector<float>& stereo() const { return stereo_; }
    const std::vector<float>& mono() const { return mono_; }
    const AudioFeatures& features() const { return analyzer_.features(); }
    std::array<float, 8> groupLevels() const;
    unsigned long long underruns() const;
    bool heard() const { return heard_; }

private:
    void follow(Engine& engine, double seconds);

    std::unique_ptr<ClipAudioDriver> driver_;
    ClipSoundHeads heads_;
    ClipSoundInfo info_;
    std::array<std::string, kSoundLanes> open_;
    AudioAnalyzer analyzer_;
    Limiter limiter_;
    const WavData* backing_ = nullptr;
    int fps_ = 30;
    int64_t origin_ = 0;
    std::vector<float> stereo_;
    std::vector<float> mono_;
    bool heard_ = false;
};

}
